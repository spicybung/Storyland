#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <bcrypt.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#if defined(__linux__)
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#endif
#endif

#include "src/storyland/storyland_nat_upnp.h"

class StorylandNatTraversal {
public:
#ifdef _WIN32
    using Socket = SOCKET;
    using SockLength = int;
    static constexpr Socket InvalidSocket = INVALID_SOCKET;
#else
    using Socket = int;
    using SockLength = socklen_t;
    static constexpr Socket InvalidSocket = -1;
#endif
    struct Options {
        // A nonzero override supports a controlled local gateway in integration tests.
        uint32_t gatewayAddress = 0;
        uint16_t gatewayPort = 5351;
        uint32_t stunAddress = 0;
        uint16_t stunPort = 0;
        bool disableUpnp = false;
        bool disableStun = false;
        bool allowNonPublicForTests = false;
    };

    StorylandNatTraversal() = default;
    StorylandNatTraversal(const StorylandNatTraversal&) = delete;
    StorylandNatTraversal& operator=(const StorylandNatTraversal&) = delete;
    ~StorylandNatTraversal() { stop(); }

    void start(uint16_t port, const std::array<unsigned char,12>& token) {
        start(port, token, Options{});
    }
    void start(uint16_t port, const std::array<unsigned char,12>& token, const Options& options) {
        stop();
        if (!port) return;
        state = std::make_shared<State>();
        state->localPort = port;
        state->token = token;
        state->haveMappingToken = randomBytes(state->mappingToken);
        state->options = options;
        state->status = "Preparing your hosting connection...";
        if (!options.disableStun) {
            if (options.stunAddress && options.stunPort) {
                state->stunAddress = options.stunAddress;
                state->stunPort = options.stunPort;
                state->stunResolved = true;
            } else {
                // Resolver owns no socket or object pointer. Shutdown never waits on DNS.
                std::weak_ptr<State> weak = state;
                try { std::thread([weak]() {
#ifdef _WIN32
                    WSADATA winsock{};
                    if (WSAStartup(MAKEWORD(2,2), &winsock)) return;
#endif
                    addrinfo hints{}; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_DGRAM;
                    addrinfo* found = nullptr;
                    if (getaddrinfo("stun.l.google.com", "19302", &hints, &found) == 0) {
                        if (found && found->ai_addrlen >= sizeof(sockaddr_in)) {
                            const auto address = *reinterpret_cast<const sockaddr_in*>(found->ai_addr);
                            if (auto shared = weak.lock()) {
                                std::lock_guard<std::mutex> lock(shared->mutex);
                                shared->stunAddress = address.sin_addr.s_addr;
                                shared->stunPort = ntohs(address.sin_port);
                                shared->stunResolved = true;
                            }
                        }
                        if (found) freeaddrinfo(found);
                    }
#ifdef _WIN32
                    WSACleanup();
#endif
                }).detach(); } catch (...) {
                    // Router discovery still works when the resolver cannot start.
                }
            }
        }
        const auto shared = state;
#ifdef _WIN32
        WSADATA workerWinsock{};
        if (WSAStartup(MAKEWORD(2,2), &workerWinsock)) {
            std::lock_guard<std::mutex> lock(shared->mutex);
            shared->mappingDone=true;
            shared->status="Could not prepare the connection. Restart Storyland and try again.";
            return;
        }
#endif
        // The worker owns its sockets and state. It can finish bounded router
        // cleanup without stalling the render/UI thread when co-op closes.
        try { std::thread([shared]() {
            try { run(shared); } catch (...) {
                std::lock_guard<std::mutex> lock(shared->mutex);
                shared->mappingDone=true;
                shared->status="Could not set up hosting automatically. Ask your friend to try hosting instead.";
            }
#ifdef _WIN32
            WSACleanup();
#endif
        }).detach(); } catch (...) {
#ifdef _WIN32
            WSACleanup();
#endif
            std::lock_guard<std::mutex> lock(shared->mutex);
            shared->mappingDone=true;
            shared->status="Could not start connection setup. Restart Storyland and try again.";
        }
    }
    void stop() {
        if (!state) return;
        state->cancel.store(true);
        state->wake.notify_all();
        state.reset();
    }
    std::string status() const {
        if (!state) return "Internet hosting is not active.";
        std::lock_guard<std::mutex> lock(state->mutex);
        return state->status;
    }
    std::string publicAddress() const {
        if (!state) return {};
        std::lock_guard<std::mutex> lock(state->mutex);
        if(state->observedAddress.empty() && !usableMapped(*state)) return {};
        return preferObserved(*state) ? state->observedAddress : state->mappedAddress;
    }
    uint16_t publicPort() const {
        if (!state) return 0;
        std::lock_guard<std::mutex> lock(state->mutex);
        if(state->observedAddress.empty() && !usableMapped(*state)) return 0;
        return preferObserved(*state) ? state->observedPort : state->mappedPort;
    }
    bool publicEndpoint(std::string& address,uint16_t& port) const {
        address.clear();port=0;
        if(!state)return false;
        std::lock_guard<std::mutex> lock(state->mutex);
        if(state->observedAddress.empty() && !usableMapped(*state))return false;
        const bool observed=preferObserved(*state);
        address=observed?state->observedAddress:state->mappedAddress;
        port=observed?state->observedPort:state->mappedPort;
        return !address.empty() && port!=0;
    }
    void pump(Socket gameSocket, double now) {
        const auto shared = state;
        if (!shared || shared->cancel.load() || gameSocket == InvalidSocket) return;
        sockaddr_in destination{};
        std::array<unsigned char,20> request{};
        {
            std::lock_guard<std::mutex> lock(shared->mutex);
            if (!shared->stunResolved || shared->stunComplete ||
                (shared->stunAttempts && now-shared->lastStun < 1.0) || shared->stunAttempts>=4) return;
            destination.sin_family = AF_INET;
            destination.sin_addr.s_addr = shared->stunAddress;
            destination.sin_port = htons(shared->stunPort);
            request[1] = 1; request[4] = 0x21; request[5] = 0x12; request[6] = 0xa4; request[7] = 0x42;
            std::copy(shared->token.begin(), shared->token.end(), request.begin()+8);
            shared->lastStun=now; ++shared->stunAttempts;
        }
        sendto(gameSocket, reinterpret_cast<const char*>(request.data()), int(request.size()), 0,
            reinterpret_cast<const sockaddr*>(&destination), sizeof(destination));
    }
    bool receive(const unsigned char* packet, size_t length, const sockaddr_in& sender) {
        const auto shared = state;
        if (!shared || length < 20 || !packet || packet[0] != 1 || packet[1] != 1 ||
            packet[4] != 0x21 || packet[5] != 0x12 || packet[6] != 0xa4 || packet[7] != 0x42) return false;
        std::lock_guard<std::mutex> lock(shared->mutex);
        if (!shared->stunResolved || sender.sin_addr.s_addr != shared->stunAddress ||
            ntohs(sender.sin_port) != shared->stunPort ||
            !std::equal(shared->token.begin(),shared->token.end(),packet+8)) return false;
        const size_t messageLength = read16(packet+2);
        if ((messageLength & 3u) || messageLength > length-20) return true;
        for (size_t offset=20; offset+4<=20+messageLength;) {
            const auto type=read16(packet+offset), size=read16(packet+offset+2);
            offset+=4;
            if (offset+size > 20+messageLength) break;
            if ((type==0x0020 || type==0x0001) && size>=8 && packet[offset+1]==1) {
                uint16_t port=read16(packet+offset+2);
                uint32_t address=read32(packet+offset+4);
                if(type==0x0020) {port^=0x2112;address^=0x2112a442u;}
                in_addr binary{}; binary.s_addr=htonl(address);
                char text[INET_ADDRSTRLEN]{};
                if (port && inet_ntop(AF_INET,&binary,text,sizeof(text)) &&
                    (shared->options.allowNonPublicForTests || publicIpv4(text))) {
                    shared->observedAddress=text;shared->observedPort=port;shared->stunComplete=true;
                    if(shared->mappingDone) updateStatus(*shared);
                }
                break;
            }
            offset+=(size+3u)&~size_t(3u);
        }
        return true;
    }

private:
    struct State {
        mutable std::mutex mutex;
        std::condition_variable wake;
        std::atomic<bool> cancel{false};
        Options options;
        uint16_t localPort=0;
        std::array<unsigned char,12> token{},mappingToken{};
        bool haveMappingToken=false;
        std::string status, mappedAddress, observedAddress, mappingMethod;
        uint16_t mappedPort=0, observedPort=0;
        uint32_t stunAddress=0;
        uint16_t stunPort=0;
        bool stunResolved=false, stunComplete=false, mappingDone=false;
        int stunAttempts=0;
        double lastStun=0;
    };
    std::shared_ptr<State> state;
    static bool publicIpv4(const std::string& address) {
        in_addr binary{};
        if(inet_pton(AF_INET,address.c_str(),&binary)!=1)return false;
        const uint32_t value=ntohl(binary.s_addr);
        const unsigned a=value>>24,b=(value>>16)&255u,c=(value>>8)&255u;
        return a!=0 && a!=10 && a!=127 && a<224 && !(a==100 && b>=64 && b<=127) &&
            !(a==169 && b==254) && !(a==172 && b>=16 && b<=31) && !(a==192 && b==168) &&
            !(a==192 && b==0 && (c==0 || c==2)) && !(a==198 && (b==18 || b==19)) &&
            !(a==198 && b==51 && c==100) && !(a==203 && b==0 && c==113);
    }
    static bool usableMapped(const State& s) {
        return !s.mappedAddress.empty() && (s.options.allowNonPublicForTests || publicIpv4(s.mappedAddress));
    }
    // Caller holds State::mutex for these helpers.
    static bool preferObserved(const State& s) {
        return !s.observedAddress.empty() && (s.mappedAddress.empty() || !usableMapped(s) ||
            s.mappedAddress!=s.observedAddress || s.mappedPort!=s.observedPort);
    }
    static void updateStatus(State& s) {
        if(s.mappedAddress.empty()) {
            s.status=s.observedAddress.empty()?"Could not set up internet hosting automatically. Try playing on the same network or ask your friend to host.":
                "Your internet address was found, but hosting setup failed. Your friend may be unable to join.";
        } else if(!usableMapped(s)) {
            s.status="Your network may block hosting over the internet. Try joining your friend's game instead.";
        } else if(!s.observedAddress.empty() &&
            (s.mappedAddress!=s.observedAddress || s.mappedPort!=s.observedPort)) {
            s.status="Your network reports conflicting connection details. Your friend may be unable to join.";
        } else {
            s.status="Hosting setup is complete. Ask your friend to try joining.";
        }
    }
    static bool randomBytes(std::array<unsigned char,12>& bytes) {
#ifdef _WIN32
        return BCryptGenRandom(nullptr,bytes.data(),ULONG(bytes.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0;
#else
        std::FILE* file=std::fopen("/dev/urandom","rb");
        if(!file)return false;
        const size_t count=std::fread(bytes.data(),1,bytes.size(),file);
        std::fclose(file);return count==bytes.size();
#endif
    }
    static std::shared_ptr<std::mutex> portMutex(uint16_t port) {
        // Detached cleanup workers can still be completing during C++ static
        // destruction. These process-lifetime coordination objects must outlive them.
        static auto* guard=new std::mutex;
        static auto* locks=new std::map<uint16_t,std::weak_ptr<std::mutex>>;
        std::lock_guard<std::mutex> lock(*guard);
        auto& entry=(*locks)[port];
        auto result=entry.lock();
        if(!result) {result=std::make_shared<std::mutex>();entry=result;}
        for(auto it=locks->begin();it!=locks->end();) {
            if(it->first!=port && it->second.expired())it=locks->erase(it);else ++it;
        }
        return result;
    }
    static uint16_t read16(const unsigned char* p) { return uint16_t(uint16_t(p[0])<<8|p[1]); }
    static uint32_t read32(const unsigned char* p) {return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
    static void write16(unsigned char* p,uint16_t n) {p[0]=static_cast<unsigned char>(n>>8);p[1]=static_cast<unsigned char>(n);}
    static void write32(unsigned char* p,uint32_t n) {p[0]=static_cast<unsigned char>(n>>24);p[1]=static_cast<unsigned char>(n>>16);p[2]=static_cast<unsigned char>(n>>8);p[3]=static_cast<unsigned char>(n);}
    static void closeSocket(Socket s) {
#ifdef _WIN32
        closesocket(s);
#else
        ::close(s);
#endif
    }
    static uint32_t defaultGateway() {
#ifdef _WIN32
        HMODULE library=LoadLibraryA("iphlpapi.dll");
        if (!library) return 0;
        using GetTable = DWORD (WINAPI*)(PMIB_IPFORWARDTABLE,PULONG,BOOL);
        auto get=reinterpret_cast<GetTable>(GetProcAddress(library,"GetIpForwardTable"));
        uint32_t gateway=0; ULONG size=0;
        if(get && get(nullptr,&size,FALSE)==ERROR_INSUFFICIENT_BUFFER && size && size<1024*1024) {
            std::vector<unsigned char> bytes(size);
            auto* table=reinterpret_cast<PMIB_IPFORWARDTABLE>(bytes.data());
            if(get(table,&size,FALSE)==NO_ERROR) {
                DWORD best=0xffffffffu;
                for(DWORD i=0;i<table->dwNumEntries;++i) { const auto& row=table->table[i];
                    if(!row.dwForwardDest && !row.dwForwardMask && row.dwForwardNextHop && row.dwForwardMetric1<best) {
                        best=row.dwForwardMetric1;gateway=row.dwForwardNextHop;
                    }
                }
            }
        }
        FreeLibrary(library);return gateway;
#elif defined(__linux__)
        // Netlink remains available to Android versions that restrict /proc/net/route.
        Socket fd=socket(AF_NETLINK,SOCK_RAW,NETLINK_ROUTE);
        if(fd<0)return 0;
        struct { nlmsghdr header; rtmsg route; } request{};
        request.header.nlmsg_len=NLMSG_LENGTH(sizeof(rtmsg));request.header.nlmsg_type=RTM_GETROUTE;
        request.header.nlmsg_flags=NLM_F_REQUEST|NLM_F_DUMP;request.header.nlmsg_seq=1;
        request.route.rtm_family=AF_INET;
        sockaddr_nl kernel{};kernel.nl_family=AF_NETLINK;
        if(sendto(fd,&request,request.header.nlmsg_len,0,reinterpret_cast<sockaddr*>(&kernel),sizeof(kernel))<0) {closeSocket(fd);return 0;}
        uint32_t gateway=0,best=0xffffffffu;bool done=false;
        while(!done) {
            fd_set readfds;FD_ZERO(&readfds);FD_SET(fd,&readfds);timeval timeout{0,250000};
            if(select(fd+1,&readfds,nullptr,nullptr,&timeout)<=0)break;
            alignas(nlmsghdr) std::array<unsigned char,16384> buffer{};
            int count=int(recv(fd,buffer.data(),buffer.size(),0));if(count<=0)break;
            for(auto* message=reinterpret_cast<nlmsghdr*>(buffer.data());NLMSG_OK(message,count);message=NLMSG_NEXT(message,count)) {
                if(message->nlmsg_type==NLMSG_DONE || message->nlmsg_type==NLMSG_ERROR){done=true;break;}
                if(message->nlmsg_type!=RTM_NEWROUTE)continue;
                auto* route=reinterpret_cast<rtmsg*>(NLMSG_DATA(message));
                if(route->rtm_family!=AF_INET || route->rtm_dst_len || route->rtm_table!=RT_TABLE_MAIN || route->rtm_type!=RTN_UNICAST)continue;
                int size=RTM_PAYLOAD(message);uint32_t next=0,metric=0;
                for(auto* attribute=RTM_RTA(route);RTA_OK(attribute,size);attribute=RTA_NEXT(attribute,size)) {
                    if(attribute->rta_type==RTA_GATEWAY && RTA_PAYLOAD(attribute)>=4)std::memcpy(&next,RTA_DATA(attribute),4);
                    if(attribute->rta_type==RTA_PRIORITY && RTA_PAYLOAD(attribute)>=4)std::memcpy(&metric,RTA_DATA(attribute),4);
                }
                if(next && metric<best){best=metric;gateway=next;}
            }
        }
        closeSocket(fd);return gateway;
#else
        return 0;
#endif
    }
    template<class Validator>
    static bool exchange(Socket fd,const sockaddr_in& gateway,const unsigned char* request,size_t requestSize,
        unsigned char* response,size_t responseCapacity,size_t& responseSize,const std::atomic<bool>& cancel,
        unsigned char expectedVersion,unsigned char expectedOpcode,Validator validate) {
        const int delays[]={250,500,1000};
        for(int delay:delays) {
            if(cancel.load())return false;
            if(sendto(fd,reinterpret_cast<const char*>(request),int(requestSize),0,
                reinterpret_cast<const sockaddr*>(&gateway),sizeof(gateway))<0) return false;
            auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(delay);
            while(!cancel.load() && std::chrono::steady_clock::now()<until) {
                fd_set reads;FD_ZERO(&reads);FD_SET(fd,&reads);timeval wait{0,50000};
                if(select(int(fd)+1,&reads,nullptr,nullptr,&wait)<=0)continue;
                sockaddr_in source{};SockLength sourceLength=sizeof(source);
                int bytes=int(recvfrom(fd,reinterpret_cast<char*>(response),int(responseCapacity),0,
                    reinterpret_cast<sockaddr*>(&source),&sourceLength));
                if(bytes<4 || source.sin_addr.s_addr!=gateway.sin_addr.s_addr || source.sin_port!=gateway.sin_port ||
                    response[0]!=expectedVersion || response[1]!=expectedOpcode || !validate(response,size_t(bytes)))continue;
                responseSize=size_t(bytes);return true;
            }
        }
        return false;
    }
    static bool endpointText(const unsigned char* bytes, std::string& result) {
        in_addr address{};std::memcpy(&address.s_addr,bytes,4);char text[INET_ADDRSTRLEN]{};
        if(!address.s_addr || !inet_ntop(AF_INET,&address,text,sizeof(text)))return false;
        result=text;return true;
    }
    static bool pmp(Socket fd,const sockaddr_in& gateway,const std::shared_ptr<State>& state,
        uint32_t lifetime,std::string& external,uint16_t& port,uint32_t& granted) {
        std::array<unsigned char,32> response{};size_t size=0;
        const unsigned char addressRequest[]={0,0};
        if(lifetime && (!exchange(fd,gateway,addressRequest,2,response.data(),response.size(),size,state->cancel,0,128,
            [](const unsigned char*,size_t n){return n>=12;}) ||
            size<12 || read16(response.data()+2)!=0 || !endpointText(response.data()+8,external))) return false;
        std::array<unsigned char,12> request{};request[1]=1;write16(request.data()+4,state->localPort);
        write16(request.data()+6,port?port:state->localPort);write32(request.data()+8,lifetime);
        if(!exchange(fd,gateway,request.data(),request.size(),response.data(),response.size(),size,state->cancel,0,129,
            [&](const unsigned char* p,size_t n){return n>=16 && read16(p+8)==state->localPort;}) ||
            size<16 || read16(response.data()+2)!=0 || read16(response.data()+8)!=state->localPort)return false;
        port=read16(response.data()+10);granted=read32(response.data()+12);
        return lifetime==0 || (port && granted);
    }
    static bool pcp(Socket fd,const sockaddr_in& gateway,const std::shared_ptr<State>& state,
        uint32_t lifetime,std::string& external,uint16_t& port,uint32_t& granted,
        const std::atomic<bool>* overrideCancel=nullptr) {
        sockaddr_in client{};SockLength length=sizeof(client);
        // Determine the routed client address without connecting the control
        // socket; Winsock does not consistently permit sendto on connected UDP.
        Socket probe=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(probe==InvalidSocket)return false;
        const bool routed=connect(probe,reinterpret_cast<const sockaddr*>(&gateway),sizeof(gateway))==0 &&
            getsockname(probe,reinterpret_cast<sockaddr*>(&client),&length)==0;
        closeSocket(probe);
        if(!routed)return false;
        std::array<unsigned char,60> request{}, response{};
        request[0]=2;request[1]=1;write32(request.data()+4,lifetime);
        request[18]=0xff;request[19]=0xff;std::memcpy(request.data()+20,&client.sin_addr.s_addr,4);
        std::copy(state->mappingToken.begin(),state->mappingToken.end(),request.begin()+24);request[36]=17;
        write16(request.data()+40,state->localPort);write16(request.data()+42,port?port:state->localPort);
        size_t size=0;
        const auto& cancel=overrideCancel?*overrideCancel:state->cancel;
        if(!exchange(fd,gateway,request.data(),request.size(),response.data(),response.size(),size,cancel,2,0x81,
            [&](const unsigned char* p,size_t n) {
                if(n<24)return false;
                if(p[3]!=0)return true;
                return n>=60 && std::equal(state->mappingToken.begin(),state->mappingToken.end(),p+24) &&
                    p[36]==17 && read16(p+40)==state->localPort;
            }) ||
            size<60 || response[3]!=0 || !std::equal(state->mappingToken.begin(),state->mappingToken.end(),response.begin()+24) ||
            response[36]!=17 || read16(response.data()+40)!=state->localPort)return false;
        port=read16(response.data()+42);granted=read32(response.data()+4);
        const std::array<unsigned char,12> v4prefix{0,0,0,0,0,0,0,0,0,0,0xff,0xff};
        return lifetime==0 || (port && granted && std::equal(v4prefix.begin(),v4prefix.end(),response.begin()+44) && endpointText(response.data()+56,external));
    }
    static void publish(const std::shared_ptr<State>& state,const std::string& address,uint16_t port,const char* method) {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->mappedAddress=address;state->mappedPort=port;state->mappingDone=true;state->mappingMethod=method;
        updateStatus(*state);
    }
    static void run(std::shared_ptr<State> state) {
        auto portLock=portMutex(state->localPort);
        std::unique_lock<std::mutex> sessionLock(*portLock);
        if(state->cancel.load())return;
        const auto& options=state->options;
        const uint32_t address=options.gatewayAddress?options.gatewayAddress:defaultGateway();
        sockaddr_in gateway{};gateway.sin_family=AF_INET;gateway.sin_addr.s_addr=address;gateway.sin_port=htons(options.gatewayPort);
        Socket fd=address?socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP):InvalidSocket;
        std::string external;uint16_t port=state->localPort;uint32_t lease=0;
        enum class Method {None,Pmp,Pcp,Upnp};Method method=Method::None;
        if(fd!=InvalidSocket) {
            if(state->haveMappingToken && pcp(fd,gateway,state,120,external,port,lease))method=Method::Pcp;
            else {
                // A successful MAP reply may have been lost or cancelled. PCP's
                // nonce makes a best-effort delete specific to our own request.
                if(state->haveMappingToken) {
                    const std::atomic<bool> cleanup{false};std::string ignored;uint32_t granted=0;
                    pcp(fd,gateway,state,0,ignored,port,granted,&cleanup);
                }
                closeSocket(fd);fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);port=state->localPort;
                if(fd!=InvalidSocket && !state->cancel.load() && pmp(fd,gateway,state,120,external,port,lease))method=Method::Pmp;
            }
        }
        StorylandUpnpLease upnp{};
        if(method==Method::None && !state->cancel.load() && !options.disableUpnp &&
            StorylandUpnp::map(state->localPort,state->cancel,upnp)) {
            external=upnp.externalAddress;port=upnp.port;lease=upnp.seconds;method=Method::Upnp;
        }
        if(method!=Method::None && !state->cancel.load())publish(state,external,port,
            method==Method::Pcp?"PCP":method==Method::Pmp?"NAT-PMP":"UPnP");
        else {std::lock_guard<std::mutex> lock(state->mutex);state->mappingDone=true;updateStatus(*state);}
        while(method!=Method::None && !state->cancel.load()) {
            const auto delay=std::chrono::seconds(std::max<uint32_t>(5,lease?lease/2:900));
            std::unique_lock<std::mutex> lock(state->mutex);
            if(state->wake.wait_for(lock,delay,[&](){return state->cancel.load();}))break;
            lock.unlock();std::string next=external;uint32_t granted=0;
            bool ok=method==Method::Pcp?pcp(fd,gateway,state,120,next,port,granted):
                method==Method::Pmp?pmp(fd,gateway,state,120,next,port,granted):
                StorylandUpnp::renew(upnp,state->cancel);
            if(method==Method::Upnp){next=upnp.externalAddress;port=upnp.port;granted=upnp.seconds;}
            if(ok){external=next;lease=granted;publish(state,external,port,method==Method::Pcp?"PCP":method==Method::Pmp?"NAT-PMP":"UPnP");}
            else if(!state->cancel.load()) {std::lock_guard<std::mutex> guard(state->mutex);state->mappedAddress.clear();state->mappedPort=0;state->status="Your router could not keep the connection open. Your friend may disconnect.";break;}
        }
        if(method==Method::Upnp) {
            // Cleanup must remain possible after the cancellation signal.
            const std::atomic<bool> cleanup{false};StorylandUpnp::unmap(upnp,cleanup);
        } else if(fd!=InvalidSocket && method!=Method::None) {
            std::string ignored=external;uint32_t granted=0;
            if(method==Method::Pcp) {
                const std::atomic<bool> cleanup{false};pcp(fd,gateway,state,0,ignored,port,granted,&cleanup);
            } else {
                const bool wasCancelled=state->cancel.exchange(false);
                pmp(fd,gateway,state,0,ignored,port,granted);
                state->cancel.store(wasCancelled);
            }
        }
        if(fd!=InvalidSocket)closeSocket(fd);
    }
};
