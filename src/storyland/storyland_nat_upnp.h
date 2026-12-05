#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>

struct StorylandUpnpLease {
    std::string routerAddress;
    uint16_t routerPort=0;
    std::string controlPath;
    std::string serviceType;
    std::string localAddress;
    std::string externalAddress;
    uint16_t port=0;
    uint32_t seconds=0;
    bool active=false;
    std::string description;
};

struct StorylandUpnpDiscovery {
    std::string address="239.255.255.250";
    uint16_t port=1900;
    unsigned timeoutMs=1800;
};

class StorylandUpnp {
#ifdef _WIN32
    using Socket=SOCKET;
    static constexpr Socket Invalid=INVALID_SOCKET;
    using SocketLength=int;
#else
    using Socket=int;
    static constexpr Socket Invalid=-1;
    using SocketLength=socklen_t;
#endif
    using Clock=std::chrono::steady_clock;
    struct SocketOwner {
        Socket value=Invalid;
        explicit SocketOwner(Socket socket):value(socket) {}
        ~SocketOwner() {
            if(value!=Invalid) {
#ifdef _WIN32
                closesocket(value);
#else
                close(value);
#endif
            }
        }
        SocketOwner(const SocketOwner&)=delete;
        SocketOwner& operator=(const SocketOwner&)=delete;
    };
    struct Url {
        std::string address;
        uint16_t port=80;
        std::string path;
    };
    struct HttpReply {
        int status=0;
        std::string body;
    };
    static bool nonblocking(Socket socket) {
#ifdef _WIN32
        u_long value=1;
        return ioctlsocket(socket,FIONBIO,&value)==0;
#else
        const int old=fcntl(socket,F_GETFL,0);
        return old>=0&&fcntl(socket,F_SETFL,old|O_NONBLOCK)==0;
#endif
    }
    static bool inProgress() {
#ifdef _WIN32
        const int code=WSAGetLastError();
        return code==WSAEWOULDBLOCK||code==WSAEINPROGRESS||code==WSAEALREADY;
#else
        return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINPROGRESS||errno==EALREADY;
#endif
    }
    static bool wait(Socket socket,bool write,Clock::time_point deadline,const std::atomic<bool>& cancel) {
        while(!cancel.load(std::memory_order_relaxed)) {
            const auto now=Clock::now();
            if(now>=deadline)return false;
            const auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-now).count();
            const long interval=long(std::max<int64_t>(1,std::min<int64_t>(remaining,100)));
            timeval timeout{interval/1000,(interval%1000)*1000};
            fd_set set;FD_ZERO(&set);FD_SET(socket,&set);
            const int result=select(int(socket)+1,write?nullptr:&set,write?&set:nullptr,nullptr,&timeout);
            if(result>0)return true;
            if(result<0&&!inProgress())return false;
        }
        return false;
    }
    static std::string lower(std::string value) {
        for(char& c:value)c=char(std::tolower(static_cast<unsigned char>(c)));
        return value;
    }
    static std::string trim(const std::string& value) {
        const auto first=value.find_first_not_of(" \t\r\n");
        if(first==std::string::npos)return {};
        return value.substr(first,value.find_last_not_of(" \t\r\n")-first+1);
    }
    static bool safePath(const std::string& value) {
        if(value.empty()||value[0]!='/'||value.size()>2048)return false;
        for(unsigned char c:value)if(c<32||c==127||c=='\\'||c=='#')return false;
        return true;
    }
    static bool parseUrl(const std::string& text,const std::string& expectedAddress,Url& url) {
        if(text.compare(0,7,"http://")!=0)return false;
        const auto slash=text.find('/',7);
        const std::string host=text.substr(7,slash==std::string::npos?std::string::npos:slash-7);
        if(host.empty()||host.find('@')!=std::string::npos||host.find('[')!=std::string::npos)return false;
        const auto colon=host.find(':');
        url.address=host.substr(0,colon);
        in_addr parsed{};
        if(inet_pton(AF_INET,url.address.c_str(),&parsed)!=1||url.address!=expectedAddress)return false;
        url.port=80;
        if(colon!=std::string::npos) {
            const std::string number=host.substr(colon+1);
            if(number.empty()||number.size()>5)return false;
            unsigned port=0;
            for(char c:number) { if(c<'0'||c>'9')return false;port=port*10+unsigned(c-'0'); }
            if(!port||port>65535)return false;
            url.port=uint16_t(port);
        }
        url.path=slash==std::string::npos?"/":text.substr(slash);
        return safePath(url.path);
    }
    static bool sendAll(Socket socket,const std::string& text,Clock::time_point deadline,const std::atomic<bool>& cancel) {
        size_t sent=0;
        while(sent<text.size()&&!cancel.load(std::memory_order_relaxed)) {
            if(!wait(socket,true,deadline,cancel))return false;
#ifdef _WIN32
            const int count=send(socket,text.data()+sent,int(text.size()-sent),0);
#else
#ifdef MSG_NOSIGNAL
            const int count=int(send(socket,text.data()+sent,text.size()-sent,MSG_NOSIGNAL));
#else
            const int count=int(send(socket,text.data()+sent,text.size()-sent,0));
#endif
#endif
            if(count<=0) { if(count<0&&inProgress())continue;return false; }
            sent+=size_t(count);
        }
        return sent==text.size();
    }
    static std::string header(const std::string& source,const std::string& name) {
        const auto end=source.find("\r\n\r\n");
        const std::string target=lower(name);
        size_t line=source.find("\r\n");
        if(line==std::string::npos)return {};
        line+=2;
        while(line<end) {
            const auto next=source.find("\r\n",line);
            if(next==std::string::npos||next>end)break;
            const auto colon=source.find(':',line);
            if(colon<next&&lower(source.substr(line,colon-line))==target)
                return trim(source.substr(colon+1,next-colon-1));
            line=next+2;
        }
        return {};
    }
    static bool chunked(const std::string& input,std::string& output) {
        size_t cursor=0;
        while(cursor<input.size()) {
            const auto end=input.find("\r\n",cursor);
            if(end==std::string::npos||end-cursor>16)return false;
            const auto semicolon=input.find(';',cursor);
            const auto sizeEnd=semicolon<end?semicolon:end;
            size_t count=0;
            if(sizeEnd==cursor)return false;
            for(size_t index=cursor;index<sizeEnd;++index) {
                const char c=input[index];
                const int digit=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;
                if(digit<0||count>(131072u-unsigned(digit))/16)return false;
                count=count*16+unsigned(digit);
            }
            cursor=end+2;
            if(!count)return true;
            if(count>input.size()-cursor||cursor+count+2>input.size()||input.compare(cursor+count,2,"\r\n"))return false;
            output.append(input,cursor,count);cursor+=count+2;
        }
        return false;
    }
    static bool request(const Url& url,const std::string& requestText,HttpReply& reply,const std::atomic<bool>& cancel) {
        SocketOwner socket(::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
        if(socket.value==Invalid||!nonblocking(socket.value))return false;
        sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(url.port);
        if(inet_pton(AF_INET,url.address.c_str(),&address.sin_addr)!=1)return false;
        const auto deadline=Clock::now()+std::chrono::milliseconds(1600);
        if(connect(socket.value,reinterpret_cast<sockaddr*>(&address),sizeof(address))!=0) {
            if(!inProgress()||!wait(socket.value,true,deadline,cancel))return false;
            int error=0;SocketLength size=sizeof(error);
            if(getsockopt(socket.value,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&size)!=0||error)return false;
        }
        if(!sendAll(socket.value,requestText,deadline,cancel))return false;
        std::string data;data.reserve(8192);
        std::array<char,4096> buffer{};
        while(data.size()<131072&&!cancel.load(std::memory_order_relaxed)) {
            if(!wait(socket.value,false,deadline,cancel))break;
            const int count=int(recv(socket.value,buffer.data(),int(buffer.size()),0));
            if(count==0)break;
            if(count<0) { if(inProgress())continue;return false; }
            data.append(buffer.data(),size_t(count));
            const auto separator=data.find("\r\n\r\n");
            if(separator!=std::string::npos) {
                const auto length=header(data,"content-length");
                if(!length.empty()) {
                    size_t needed=0;
                    if(length.size()>6)return false;
                    for(char c:length) { if(c<'0'||c>'9')return false;needed=needed*10+size_t(c-'0'); }
                    if(needed>131072)return false;
                    if(data.size()-separator-4>=needed)break;
                }
            }
        }
        const auto separator=data.find("\r\n\r\n");
        if(cancel.load(std::memory_order_relaxed)||separator==std::string::npos||data.size()<12||data.compare(0,5,"HTTP/")!=0)return false;
        const auto space=data.find(' ');
        if(space==std::string::npos||space+4>data.size())return false;
        for(size_t i=space+1;i<space+4;++i)if(!std::isdigit(static_cast<unsigned char>(data[i])))return false;
        reply.status=(data[space+1]-'0')*100+(data[space+2]-'0')*10+data[space+3]-'0';
        std::string body=data.substr(separator+4);
        if(lower(header(data,"transfer-encoding")).find("chunked")!=std::string::npos) {
            reply.body.clear();return chunked(body,reply.body);
        }
        const auto length=header(data,"content-length");
        if(!length.empty()) {
            size_t required=0;for(char c:length)required=required*10+size_t(c-'0');
            if(body.size()<required)return false;
            body.resize(required);
        }
        reply.body=std::move(body);return true;
    }
    static std::string tag(const std::string& xml,const std::string& name,size_t start=0,size_t* after=nullptr) {
        size_t cursor=start;
        while((cursor=xml.find('<',cursor))!=std::string::npos) {
            const size_t close=xml.find('>',cursor+1);
            if(close==std::string::npos)return {};
            const std::string opening=trim(xml.substr(cursor+1,close-cursor-1));
            if(opening.empty()||opening[0]=='/'||opening[0]=='!'||opening[0]=='?') {cursor=close+1;continue;}
            const auto space=opening.find_first_of(" \t\r\n");
            const std::string qualified=opening.substr(0,space);
            const auto colon=qualified.rfind(':');
            if((colon==std::string::npos?qualified:qualified.substr(colon+1))!=name) {cursor=close+1;continue;}
            const auto end=xml.find("</"+qualified+">",close+1);
            if(end==std::string::npos)return {};
            if(after)*after=end+qualified.size()+3;
            return trim(xml.substr(close+1,end-close-1));
        }
        return {};
    }
    static bool soap(const StorylandUpnpLease& lease,const std::string& action,const std::string& arguments,
        HttpReply& reply,const std::atomic<bool>& cancel) {
        Url url{lease.routerAddress,lease.routerPort,lease.controlPath};
        const std::string body="<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:"+action+" xmlns:u=\""+lease.serviceType+"\">"+arguments+"</u:"+action+"></s:Body></s:Envelope>";
        const std::string requestText="POST "+url.path+" HTTP/1.1\r\nHost: "+url.address+":"+std::to_string(url.port)+"\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \""+lease.serviceType+"#"+action+"\"\r\nConnection: close\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
        return request(url,requestText,reply,cancel);
    }
    static std::string mappingArguments(uint16_t port) {
        return "<NewRemoteHost></NewRemoteHost><NewExternalPort>"+std::to_string(port)+"</NewExternalPort><NewProtocol>UDP</NewProtocol>";
    }
    static bool localAddress(const std::string& router,std::string& result) {
        SocketOwner socket(::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP));
        if(socket.value==Invalid)return false;
        sockaddr_in target{};target.sin_family=AF_INET;target.sin_port=htons(1900);
        if(inet_pton(AF_INET,router.c_str(),&target.sin_addr)!=1||connect(socket.value,reinterpret_cast<sockaddr*>(&target),sizeof(target))!=0)return false;
        sockaddr_in local{};SocketLength size=sizeof(local);
        if(getsockname(socket.value,reinterpret_cast<sockaddr*>(&local),&size)!=0)return false;
        std::array<char,INET_ADDRSTRLEN> text{};
        if(!inet_ntop(AF_INET,&local.sin_addr,text.data(),SocketLength(text.size())))return false;
        result=text.data();return result!="0.0.0.0";
    }
    static bool privateAddress(uint32_t address) {
        const uint32_t a=ntohl(address);
        return (a>>24)==10||(a>>20)==0xac1||(a>>16)==0xc0a8||(a>>16)==0xa9fe||(a>>24)==127;
    }
    static bool service(const Url& base,const std::string& xml,StorylandUpnpLease& lease) {
        size_t cursor=0;
        std::string fallbackType,fallbackPath;
        while(cursor<xml.size()) {
            size_t after=0;const auto body=tag(xml,"service",cursor,&after);
            if(body.empty()||after<=cursor)break;
            cursor=after;
            const auto type=tag(body,"serviceType");
            if(type!="urn:schemas-upnp-org:service:WANIPConnection:1"&&
               type!="urn:schemas-upnp-org:service:WANIPConnection:2"&&
               type!="urn:schemas-upnp-org:service:WANPPPConnection:1")continue;
            auto path=tag(body,"controlURL");
            for(size_t i=0;(i=path.find("&amp;",i))!=std::string::npos;)path.replace(i,5,"&");
            Url control=base;
            if(path.compare(0,7,"http://")==0) {
                if(!parseUrl(path,base.address,control))continue;
            } else {
                if(path.empty())continue;
                if(path[0]=='/')control.path=path;
                else {const auto slash=base.path.rfind('/');control.path=base.path.substr(0,slash+1)+path;}
                if(!safePath(control.path))continue;
            }
            if(type=="urn:schemas-upnp-org:service:WANIPConnection:2") {
                lease.routerAddress=control.address;lease.routerPort=control.port;lease.controlPath=control.path;lease.serviceType=type;return true;
            }
            if(fallbackType.empty()) {fallbackType=type;fallbackPath=control.path;lease.routerAddress=control.address;lease.routerPort=control.port;}
        }
        if(fallbackType.empty())return false;
        lease.controlPath=fallbackPath;lease.serviceType=fallbackType;return true;
    }
public:
    static bool map(uint16_t port,const std::atomic<bool>& cancel,StorylandUpnpLease& result,
                    const StorylandUpnpDiscovery& discovery={}) {
        result={};if(!port||cancel.load(std::memory_order_relaxed))return false;
        SocketOwner socket(::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP));
        if(socket.value==Invalid||!nonblocking(socket.value))return false;
        sockaddr_in destination{};destination.sin_family=AF_INET;destination.sin_port=htons(discovery.port);
        if(!discovery.port||inet_pton(AF_INET,discovery.address.c_str(),&destination.sin_addr)!=1)return false;
        for(const auto* target:{"urn:schemas-upnp-org:device:InternetGatewayDevice:1","urn:schemas-upnp-org:device:InternetGatewayDevice:2","upnp:rootdevice"}) {
            const std::string message=std::string("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: ")+target+"\r\n\r\n";
            sendto(socket.value,message.data(),int(message.size()),0,reinterpret_cast<sockaddr*>(&destination),sizeof(destination));
        }
        const auto deadline=Clock::now()+std::chrono::milliseconds(std::min(discovery.timeoutMs,5000u));
        std::vector<std::string> seen;
        while(wait(socket.value,false,deadline,cancel)) {
            std::array<char,8192> bytes{};sockaddr_in sender{};SocketLength size=sizeof(sender);
            const int count=int(recvfrom(socket.value,bytes.data(),int(bytes.size()-1),0,reinterpret_cast<sockaddr*>(&sender),&size));
            if(count<=0||sender.sin_family!=AF_INET||!privateAddress(sender.sin_addr.s_addr))continue;
            std::array<char,INET_ADDRSTRLEN> senderText{};
            if(!inet_ntop(AF_INET,&sender.sin_addr,senderText.data(),SocketLength(senderText.size())))continue;
            const auto location=header(std::string(bytes.data(),size_t(count)),"location");
            Url url;
            if(!parseUrl(location,senderText.data(),url)||std::find(seen.begin(),seen.end(),location)!=seen.end())continue;
            seen.push_back(location);
            HttpReply description;
            const std::string get="GET "+url.path+" HTTP/1.1\r\nHost: "+url.address+":"+std::to_string(url.port)+"\r\nConnection: close\r\n\r\n";
            if(!request(url,get,description,cancel)||description.status!=200)continue;
            Url serviceBase=url;
            const std::string advertisedBase=tag(description.body,"URLBase");
            if(!advertisedBase.empty()&&!parseUrl(advertisedBase,url.address,serviceBase))continue;
            StorylandUpnpLease lease;
            if(!service(serviceBase,description.body,lease)||!localAddress(lease.routerAddress,lease.localAddress))continue;
            lease.port=port;
            const auto marker=uint64_t(Clock::now().time_since_epoch().count());
            char descriptionText[32];
            std::snprintf(descriptionText,sizeof(descriptionText),"SL-%08x%08x",unsigned(marker>>32),unsigned(marker));
            lease.description=descriptionText;
            HttpReply existing;
            if(!soap(lease,"GetSpecificPortMappingEntry",mappingArguments(port),existing,cancel))continue;
            // Never modify or take ownership of a mapping that existed before this session.
            if(existing.status==200||tag(existing.body,"errorCode")!="714")continue;
            HttpReply response;
            const auto makeArguments=[&](uint32_t seconds) {
                return mappingArguments(port)+"<NewInternalPort>"+std::to_string(port)+"</NewInternalPort><NewInternalClient>"+lease.localAddress+"</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>"+lease.description+"</NewPortMappingDescription><NewLeaseDuration>"+std::to_string(seconds)+"</NewLeaseDuration>";
            };
            uint32_t duration=3600;
            if(!soap(lease,"AddPortMapping",makeArguments(duration),response,cancel)) {
                lease.active=true;std::atomic<bool> cleanup{false};unmap(lease,cleanup);continue;
            }
            if(response.status!=200&&tag(response.body,"errorCode")=="725") {
                duration=0;
                if(!soap(lease,"AddPortMapping",makeArguments(duration),response,cancel)) {
                    lease.active=true;std::atomic<bool> cleanup{false};unmap(lease,cleanup);continue;
                }
            }
            if(response.status!=200)continue;
            lease.seconds=duration;lease.active=true;
            HttpReply external;
            if(soap(lease,"GetExternalIPAddress","",external,cancel)&&external.status==200) {
                const auto ip=tag(external.body,"NewExternalIPAddress");in_addr parsed{};
                if(inet_pton(AF_INET,ip.c_str(),&parsed)==1)lease.externalAddress=ip;
            }
            if(cancel.load(std::memory_order_relaxed)) {std::atomic<bool> cleanup{false};unmap(lease,cleanup);return false;}
            result=std::move(lease);return true;
        }
        return false;
    }
    static bool renew(StorylandUpnpLease& lease,const std::atomic<bool>& cancel) {
        if(!lease.active||!lease.seconds)return lease.active;
        HttpReply existing;
        if(!soap(lease,"GetSpecificPortMappingEntry",mappingArguments(lease.port),existing,cancel))return false;
        if(existing.status==200) {
            if(tag(existing.body,"NewInternalClient")!=lease.localAddress||
               tag(existing.body,"NewInternalPort")!=std::to_string(lease.port)||
               tag(existing.body,"NewPortMappingDescription")!=lease.description)return false;
        } else if(tag(existing.body,"errorCode")!="714")return false;
        const std::string args=mappingArguments(lease.port)+"<NewInternalPort>"+std::to_string(lease.port)+"</NewInternalPort><NewInternalClient>"+lease.localAddress+"</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>"+lease.description+"</NewPortMappingDescription><NewLeaseDuration>"+std::to_string(lease.seconds)+"</NewLeaseDuration>";
        HttpReply response;
        return soap(lease,"AddPortMapping",args,response,cancel)&&response.status==200;
    }
    static void unmap(const StorylandUpnpLease& lease,const std::atomic<bool>& cancel) {
        if(!lease.active)return;
        HttpReply existing;
        if(!soap(lease,"GetSpecificPortMappingEntry",mappingArguments(lease.port),existing,cancel)||existing.status!=200)return;
        // Delete only the mapping still pointing at this session's endpoint.
        if(tag(existing.body,"NewInternalClient")!=lease.localAddress||tag(existing.body,"NewInternalPort")!=std::to_string(lease.port)||
           tag(existing.body,"NewPortMappingDescription")!=lease.description)return;
        HttpReply ignored;soap(lease,"DeletePortMapping",mappingArguments(lease.port),ignored,cancel);
    }
};
