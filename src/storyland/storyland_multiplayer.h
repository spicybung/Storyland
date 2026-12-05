#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#ifdef STORYLAND_USE_AV_HMAC
#include <cstdio>
extern "C" {
#include <libavutil/hmac.h>
}
#else
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <openssl/crypto.h>
#endif
#endif
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <deque>
#include "src/storyland/storyland_chat_channel.h"
#include "src/storyland/storyland_game_channel.h"
#include "src/storyland/storyland_coop_character.h"
#include "src/storyland/storyland_nat_traversal.h"
#include "src/storyland/storyland_coop_model_identity.h"
#include "src/storyland/storyland_coop_animation_identity.h"

struct StorylandNetworkPlayer {
    float x = 0, y = 0, z = 0, heading = 0, animationTime = 0;
    uint32_t motion = 0;
    float health = 100, armour = 0, recoveryTime = 0;
    float maximumHealth = 100, maximumArmour = 100;
    int32_t model = -1, area = 0;
    uint32_t vehicleIdentity = 0, vehiclePhase = 0;
    int32_t vehicleHandle = -1;
    uint32_t sessionFlags = 0, guestStage = 0;
    float gameHour = 12;
    uint32_t gameMilliseconds = 0;
    int32_t weather = -1;
    uint32_t flags = 4;
    uint32_t wanted = 0;
    int32_t weapon = -1;
    uint32_t shotSerial = 0;
    uint32_t life = 1;
    uint8_t dismemberedParts = 0;
    uint32_t actionFlags = 0;
    float elapsed = 0;
    float phase = 0;
    float moveForward = 0;
    float moveRight = 0;
    float aimX = 0;
    float aimY = 0;
    float aimZ = 0;
    float actionTime = 0;
    int32_t animation = -1;
    int32_t animationGroup = 0;
    float scriptTime = 0;
    int32_t vehicleModel = -1;
    int32_t seat = -1;
    uint32_t vehicleAction = 0;
    float vehicleFraction = 0;
    float carX = 0;
    float carY = 0;
    float carZ = 0;
    float carHeading = 0;
    float wheel = 0;
    float rearWheel = 0;
    float steering = 0;
    float suspension = 0;
    float roll = 0;
    float pitch = 0;
    float speed = 0;
    float carHealth = 1000;
    int32_t primaryColor = -1;
    int32_t secondaryColor = -1;
    uint32_t carFlags = 0;
    float wheelPosition0 = 0;
    float wheelPosition1 = 0;
    float wheelPosition2 = 0;
    float wheelPosition3 = 0;
    float door0 = 0;
    float door1 = 0;
    float door2 = 0;
    float door3 = 0;
    float motionTime = 0;
    float torsoX = 0, torsoY = 0, torsoZ = 0;
    float deathBlendRate = 4, deathSpeed = 1;
    std::string radioStation;
    uint32_t radioPosition = UINT32_MAX;
    bool seated() const { return vehicleModel >= 0 && (actionFlags & 8); }
    bool aiming() const { return (actionFlags & 1) != 0; }
    bool reloading() const { return (actionFlags & 2) != 0; }
    bool dead() const { return (flags & 1) != 0; }
    bool busted() const { return (flags & 2) != 0; }
    bool visible() const { return (flags & 4) != 0; }
    bool policeIgnore() const { return (flags & 8) != 0; }
};

class StorylandMultiplayer {
public:
    static constexpr uint32_t ProtocolVersion = 16;
    using Delivery = StorylandChatChannel::Delivery;
    using ChatMessage = StorylandChatChannel::Message;
    const std::deque<ChatMessage>& chat() const { return chatChannel.history(); }
    bool sendChat(const std::string& text) {
        return paired && chatChannel.send(text);
    }
    StorylandMultiplayer() = default;
    StorylandMultiplayer(const StorylandMultiplayer&) = delete;
    StorylandMultiplayer& operator=(const StorylandMultiplayer&) = delete;
    ~StorylandMultiplayer() { disconnect(); }
    std::string status = "Disconnected";
    std::string invitation;
    std::string natStatus() const { return nat.status(); }
    std::string publicAddress() const { return nat.publicAddress(); }
    uint16_t publicPort() const { return nat.publicPort(); }
    bool publicEndpoint(std::string& address,uint16_t& port) const { return nat.publicEndpoint(address,port); }
    StorylandNetworkPlayer remote;
    bool connected() const { return paired; }
    bool setModelLayoutFingerprint(uint64_t value) {
        if(active())return false;
        modelIdentity.clear();modelLayoutFingerprint=value;return true;
    }
    bool setModelTable(const std::vector<uint8_t>& data) {
        if(active())return false;
        StorylandCoopModelIdentity table;
        const uint64_t fingerprint=storylandCoopModelLayoutFingerprint(data);
        if(!fingerprint||!table.load(data))return false;
        modelIdentity=std::move(table);
        modelLayoutFingerprint=fingerprint;
        return true;
    }
    bool setAnimationTable(const std::vector<uint8_t>& data,bool vcs) {
        if(active())return false;
        StorylandCoopAnimationIdentity table;
        if(!table.load(data,vcs)) {animationIdentity=StorylandCoopAnimationIdentity{};return false;}
        animationIdentity=std::move(table);
        return true;
    }
    bool setAnimationGroups(const StorylandAnimationGroups& groups) {
        if(active())return false;
        StorylandCoopAnimationIdentity table;
        if(!table.load(groups)) {animationIdentity=StorylandCoopAnimationIdentity{};return false;}
        animationIdentity=std::move(table);
        return true;
    }
    bool encodeAnimation(int32_t group,int32_t animation,int32_t& wireGroup,int32_t& wireAnimation) const {
        if(paired && peerUsesAnimationNames)
            return animationIdentity.encode(group,animation,wireGroup,wireAnimation);
        wireGroup=group;wireAnimation=animation;return true;
    }
    bool decodeAnimation(int32_t wireGroup,int32_t wireAnimation,int32_t& group,int32_t& animation) const {
        if(paired && peerUsesAnimationNames)
            return animationIdentity.decode(wireGroup,wireAnimation,group,animation);
        group=wireGroup;animation=wireAnimation;return true;
    }
    bool encodeModel(int32_t local,int32_t& wire) const {
        if(modelIdentity.available())return modelIdentity.encode(local,wire);
        wire=local;return true;
    }
    bool decodeModel(int32_t wire,int32_t& local) const {
        if(modelIdentity.available())return modelIdentity.decode(wire,local);
        local=wire;return true;
    }
    bool encodeModel(int32_t local,int32_t& wire,uint32_t& type) const {
        if(modelIdentity.available())return modelIdentity.encode(local,wire,type);
        // Permit a capability-only first snapshot; a peer without a verified
        // model table is rejected before its model fields can be consumed.
        wire=local;type=UINT32_MAX;return !paired;
    }
    bool decodeModel(int32_t wire,uint32_t type,int32_t& local) const {
        return modelIdentity.available() && modelIdentity.decode(wire,type,local);
    }
    bool isHost() const { return hosting; }
    // Different layouts are safe only when both sides translate model names.
    // A different layout does not, by itself, identify a PSP or PS2 release.
    bool crossLayoutPeer() const {
        return paired && modelIdentity.available() && peerUsesModelNames &&
            peerModelLayoutFingerprint != modelLayoutFingerprint;
    }
    bool friendlyFire() const { return paired && !hosting ? (remote.sessionFlags & 1u) != 0 : configuredFriendlyFire; }
    bool setFriendlyFire(bool enabled) {
        if (active() && !hosting) return false;
        configuredFriendlyFire = enabled;
        return true;
    }
    uint32_t guestStage() const { return paired && !hosting ? remote.guestStage : configuredGuestStage; }
    void setGuestStage(uint32_t stage) { if (hosting) configuredGuestStage = std::min(stage, 2u); }
    const char* guestModelName(bool vcs) const { return storylandCoopGuestModelName(vcs, guestStage()); }
    bool sendGameMessage(const std::vector<uint8_t>& bytes) { return paired && gameChannel.send(bytes); }
    bool takeGameMessage(std::vector<uint8_t>& bytes) { return gameChannel.take(bytes); }
    size_t pendingGameMessages() const { return gameChannel.pending(); }
    uint16_t localPort() const {
        sockaddr_in address{};
        AddressLength length = sizeof(address);
        return active() && getsockname(socketHandle, reinterpret_cast<sockaddr*>(&address), &length) == 0
            ? ntohs(address.sin_port) : 0;
    }
    // Interpolate presentation only. Collision and authority consume the newest state.
    StorylandNetworkPlayer display(double now) const {
        auto result = remote;
        const float t = float(std::clamp((now-lastReceived)/snapshotInterval, 0.0, 1.0));
        const auto blend = [t](float a,float b) { return a+(b-a)*t; };
        const auto angle = [t](float a,float b) { return a+std::remainder(b-a,360.0f)*t; };
        if(previousRemote.life == remote.life && previousRemote.area == remote.area &&
            previousRemote.model == remote.model && std::hypot(remote.x-previousRemote.x,remote.y-previousRemote.y,remote.z-previousRemote.z)<25) {
            result.x=blend(previousRemote.x,remote.x); result.y=blend(previousRemote.y,remote.y); result.z=blend(previousRemote.z,remote.z);
            result.heading=angle(previousRemote.heading,remote.heading);
            if(previousRemote.motion==remote.motion)
                result.phase=std::fmod(previousRemote.phase+std::remainder(remote.phase-previousRemote.phase,1.0f)*t+1.0f,1.0f);
        }
        if(previousRemote.life == remote.life && previousRemote.area == remote.area &&
            previousRemote.vehicleIdentity == remote.vehicleIdentity && previousRemote.vehicleModel == remote.vehicleModel &&
            std::hypot(remote.carX-previousRemote.carX,remote.carY-previousRemote.carY,remote.carZ-previousRemote.carZ)<25) {
            result.carX=blend(previousRemote.carX,remote.carX); result.carY=blend(previousRemote.carY,remote.carY); result.carZ=blend(previousRemote.carZ,remote.carZ);
            result.carHeading=angle(previousRemote.carHeading,remote.carHeading);
        }
        const float age=float(std::clamp(now-lastReceived,0.0,0.1));
        result.animationTime+=age;result.motionTime+=age;result.actionTime+=age;result.scriptTime+=age;
        if(remote.dead())result.recoveryTime+=age;
        return result;
    }
    uint32_t remoteSequence() const { return receivedSequence; }
    bool active() const { return socketHandle != InvalidSocket; }

    void disconnect() {
        if (paired && hasPeer) sendDisconnectPacket();
        nat.stop();
        if (socketHandle != InvalidSocket) {
#ifdef _WIN32
            closesocket(socketHandle);
#else
            ::close(socketHandle);
#endif
        }
        socketHandle = InvalidSocket;
#ifdef _WIN32
        if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
        algorithm = nullptr;
        if (winsockReady) WSACleanup();
        winsockReady = false;
#endif
        paired = false;
        hasPeer = false;
        peerModelLayoutFingerprint = 0;
        peerUsesModelNames = false;
        peerAnimationFingerprint = 0;
        peerAnimationKnown = false;
        peerUsesAnimationNames = false;
        blockedPeer = {};
        blockedPeerUntil = 0;
        sentSequence = receivedSequence = 0;
        lastReceived = lastSent = startedAt = 0;
        snapshotInterval = 0.05; configuredGuestStage = 0;
#ifdef _WIN32
        SecureZeroMemory(key.data(), key.size());
#elif defined(STORYLAND_USE_AV_HMAC)
        if (hmac) av_hmac_free(hmac);
        hmac = nullptr;
        volatile unsigned char* secret = key.data();
        for (size_t index = 0; index < key.size(); ++index) secret[index] = 0;
#else
        OPENSSL_cleanse(key.data(), key.size());
#endif
        chatChannel.disconnect();
        gameChannel.reset();
        remote = {}; previousRemote = {};
        invitation.clear();
        status = "Disconnected";
    }

    bool host(uint16_t port, uint32_t game,
        const StorylandNatTraversal::Options& natOptions=StorylandNatTraversal::Options{}) {
        disconnect();
        hosting = true;
        if (!open(game)) return false;
        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_port = htons(port);
        local.sin_addr.s_addr = INADDR_ANY;
        if (bind(socketHandle, reinterpret_cast<sockaddr*>(&local), sizeof(local)) == -1)
            return fail("Could not host on that port. Choose a different port and try again.");
#ifdef _WIN32
        if (BCryptGenRandom(nullptr, key.data(), ULONG(key.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
#elif defined(STORYLAND_USE_AV_HMAC)
        std::FILE* random = std::fopen("/dev/urandom", "rb");
        if (!random) return fail("Could not create a join code. Restart Storyland and try again.");
        const size_t randomBytes = std::fread(key.data(), 1, key.size(), random);
        std::fclose(random);
        if (randomBytes != key.size())
#else
        if (RAND_bytes(key.data(), int(key.size())) != 1)
#endif
            return fail("Could not create a join code. Restart Storyland and try again.");
        const char* digits = "0123456789abcdef";
        for (const auto value : key) {
            invitation += digits[value >> 4];
            invitation += digits[value & 15];
        }
        std::array<unsigned char,12> transaction{};
        bool randomReady=false;
#ifdef _WIN32
        randomReady=BCryptGenRandom(nullptr,transaction.data(),ULONG(transaction.size()),
            BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0;
#elif defined(STORYLAND_USE_AV_HMAC)
        if (std::FILE* random=std::fopen("/dev/urandom", "rb")) {
            randomReady=std::fread(transaction.data(),1,transaction.size(),random)==transaction.size();
            std::fclose(random);
        }
#else
        randomReady=RAND_bytes(transaction.data(),int(transaction.size()))==1;
#endif
        if(randomReady)nat.start(localPort(),transaction,natOptions);
        status = "Hosting: waiting for player 2";
        return true;
    }

    bool join(const char* address, uint16_t port, const char* code, uint32_t game) {
        disconnect();
        hosting = false;
        if (!address || !code || !port) return fail("Paste the host's invitation, or enter their address, port, and join code.");
        if (std::strlen(code) != 32) return fail("That join code is not valid. Ask the host to copy a new invitation.");
        std::array<unsigned char, 16> parsed{};
        for (size_t index = 0; index < 32; ++index) {
            const char c = code[index];
            const int digit = c >= '0' && c <= '9' ? c - '0' :
                c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) return fail("That join code is not valid. Ask the host to copy a new invitation.");
            parsed[index / 2] = static_cast<unsigned char>(parsed[index / 2] * 16 + digit);
        }
        peer = {};
        peer.sin_family = AF_INET;
        peer.sin_port = htons(port);
#ifdef _WIN32
        if (InetPtonA(AF_INET, address, &peer.sin_addr) != 1)
#else
        if (inet_pton(AF_INET, address, &peer.sin_addr) != 1)
#endif
            return fail("Enter the host's address as four numbers separated by dots, such as 192.168.1.10.");
        if (!open(game)) return false;
        key = parsed;
        hasPeer = true;
        status = "Connecting to host";
        return true;
    }

    void update(const StorylandNetworkPlayer& local, double now) {
        if (!active()) return;
        if (hosting) nat.pump(socketHandle,now);
        if (startedAt == 0) startedAt = now;
        // Fixed packet and per-frame limits bound work even on a public socket.
        for (int count = 0; count < 16; ++count) {
            ChatPacket buffer{};
            sockaddr_in sender{};
            AddressLength senderBytes = sizeof(sender);
            const int bytes = int(recvfrom(socketHandle, reinterpret_cast<char*>(buffer.data()),
                int(buffer.size()), ReceiveFlags, reinterpret_cast<sockaddr*>(&sender), &senderBytes));
            if (bytes == -1) {
                const int error = socketError();
                if (wouldBlock(error)) break;
                if (ignorableReceiveError(error)) continue;
                fail("Could not receive updates from the other player. Reconnect and try again.");
                return;
            }
            if(bytes>0 && bytes<=int(buffer.size()) &&
                nat.receive(buffer.data(),size_t(bytes),sender)) continue;
            if (hasPeer && (sender.sin_addr.s_addr != peer.sin_addr.s_addr || sender.sin_port != peer.sin_port)) continue;
            if (!hasPeer && now < blockedPeerUntil && sender.sin_addr.s_addr == blockedPeer.sin_addr.s_addr &&
                sender.sin_port == blockedPeer.sin_port) continue;
            if (bytes == int(buffer.size())) {
                if (!hosting && get(buffer, 0) == 0x534c524au && authenticated(buffer)) {
                    const uint32_t reason=get(buffer,12);
                    if(reason>=1 && reason<=5) { fail(rejectionMessage(reason)); return; }
                }
                if (paired) {
                    if (get(buffer, 0) == 0x534c4259u && receiveDisconnectPacket(buffer)) {
                        if (hosting) resetHostPeer(now, "Player disconnected. Waiting for player 2");
                        else fail("Host disconnected. Host or join again.");
                        return;
                    }
                    if (get(buffer, 0) == 0x534c474du) receiveGameMessage(buffer);
                    else receiveChat(buffer);
                }
                continue;
            }
            Packet packet{};
            if (bytes == 380) {
                std::array<unsigned char,380> legacy{};
                std::memcpy(legacy.data(),buffer.data(),legacy.size());
                if (get(legacy,0)==0x53544C32u && get(legacy,8)==gameId &&
                    get(legacy,4)!=ProtocolVersion && authenticated(legacy)) {
                    rejectMismatch(sender,now,1);
                    return;
                }
                continue;
            }
            if (bytes == 372) {
                std::array<unsigned char,372> legacy{};
                std::memcpy(legacy.data(),buffer.data(),legacy.size());
                if (get(legacy,0)==0x53544C32u && get(legacy,8)==gameId &&
                    get(legacy,4)!=ProtocolVersion && authenticated(legacy)) {
                    rejectMismatch(sender,now,1);
                    return;
                }
                continue;
            }
            if (bytes == 368) {
                std::array<unsigned char,368> legacy{};
                std::memcpy(legacy.data(),buffer.data(),legacy.size());
                if (get(legacy,0)==0x53544C32u && get(legacy,8)==gameId &&
                    get(legacy,4)!=ProtocolVersion && authenticated(legacy)) {
                    rejectMismatch(sender,now,1);
                    return;
                }
                continue;
            }
            if (bytes == 360) {
                std::array<unsigned char,360> legacy{};
                std::memcpy(legacy.data(),buffer.data(),legacy.size());
                if (get(legacy,0)==0x53544C32u && get(legacy,8)==gameId &&
                    get(legacy,4)!=ProtocolVersion && authenticated(legacy)) {
                    rejectMismatch(sender,now,1);
                    return;
                }
                continue;
            }
            if (bytes == 312) {
                std::array<unsigned char,312> legacy{};
                std::memcpy(legacy.data(),buffer.data(),legacy.size());
                if (get(legacy,0)==0x53544C32u && get(legacy,8)==gameId &&
                    get(legacy,4)!=ProtocolVersion && authenticated(legacy)) {
                    rejectMismatch(sender,now,1);
                    return;
                }
                continue;
            }
            if (bytes == 284) {
                std::array<unsigned char,284> legacy{};
                std::memcpy(legacy.data(),buffer.data(),legacy.size());
                if (get(legacy,0)==0x53544C32u && get(legacy,8)==gameId &&
                    get(legacy,4)!=ProtocolVersion && authenticated(legacy)) {
                    rejectMismatch(sender,now,1);
                    return;
                }
                continue;
            }
            if (bytes == 276 && bytes != int(packet.size())) {
                std::array<unsigned char,276> legacy{};
                std::memcpy(legacy.data(),buffer.data(),legacy.size());
                if (get(legacy,0)==0x53544C32u && get(legacy,8)==gameId &&
                    get(legacy,4)!=ProtocolVersion && authenticated(legacy)) {
                    rejectMismatch(sender,now,1);
                    return;
                }
                continue;
            }
            if (bytes != int(packet.size())) continue;
            std::memcpy(packet.data(), buffer.data(), packet.size());
            if (get(packet, 0) != 0x53544C32u) continue;
            std::array<unsigned char, 32> signature{};
            if (!sign(packet, signature)) { fail("Could not check the co-op connection. Reconnect and try again."); return; }
            unsigned char difference = 0;
            for (size_t i = 0; i < signature.size(); ++i) difference |= signature[i] ^ packet[packet.size() - 32 + i];
            if (difference) continue;
            if (get(packet, 4) != ProtocolVersion) {
                rejectMismatch(sender,now,1);
                return;
            }
            if (get(packet, 8) != gameId) {
                rejectMismatch(sender,now,2);
                return;
            }
            const uint64_t peerModelLayout=uint64_t(get(packet,328))|(uint64_t(get(packet,332))<<32);
            const uint32_t identityFlags=get(packet,336);
            const bool peerModelIdentity=(identityFlags&1u)!=0;
            const bool peerHasAnimationIdentity=(identityFlags&2u)!=0;
            const bool peerSendsAnimationNames=(identityFlags&4u)!=0;
            const uint64_t animationLayout=uint64_t(get(packet,340))|(uint64_t(get(packet,344))<<32);
            if(identityFlags&~7u || !peerModelIdentity || !modelIdentity.available() || !peerModelLayout) {
                rejectMismatch(sender,now,3);
                return;
            }
            // A 32-bit name hash can collide across two independent catalogs,
            // even when each catalog has no internal collisions. Until the
            // peers exchange and verify the full names, only identical
            // animation layouts can safely exchange their local numeric IDs.
            if(!animationIdentity.available() || !peerHasAnimationIdentity ||
                !animationLayout || animationLayout!=animationIdentity.layoutFingerprint() ||
                peerSendsAnimationNames) {
                rejectMismatch(sender,now,5);
                return;
            }
            const bool needsAnimationNames=false;
            if(paired && (peerModelLayout != peerModelLayoutFingerprint ||
                peerModelIdentity != peerUsesModelNames || animationLayout!=peerAnimationFingerprint)) {
                rejectMismatch(sender,now,4);
                return;
            }
            const uint32_t sequence = get(packet, 12);
            if (paired && int32_t(sequence - receivedSequence) <= 0) continue;
            StorylandNetworkPlayer state;
            state.x = getFloat(packet, 16); state.y = getFloat(packet, 20); state.z = getFloat(packet, 24);
            state.heading = getFloat(packet, 28); state.animationTime = getFloat(packet, 32);
            state.motion = get(packet, 36);
            state.health = getFloat(packet, 40); state.armour = getFloat(packet, 44);
            state.recoveryTime = getFloat(packet, 48); state.flags = get(packet, 52);
            state.wanted = get(packet, 56);
            state.weapon = int32_t(get(packet, 60));
            state.shotSerial = uint32_t(get(packet, 64));
            state.life = uint32_t(get(packet, 68));
            state.actionFlags = uint32_t(get(packet, 72));
            state.elapsed = getFloat(packet, 76);
            state.phase = getFloat(packet, 80);
            state.moveForward = getFloat(packet, 84);
            state.moveRight = getFloat(packet, 88);
            state.aimX = getFloat(packet, 92);
            state.aimY = getFloat(packet, 96);
            state.aimZ = getFloat(packet, 100);
            state.actionTime = getFloat(packet, 104);
            state.animation = int32_t(get(packet, 108));
            state.animationGroup = int32_t(get(packet, 112));
            if(peerSendsAnimationNames &&
                !animationIdentity.decode(state.animationGroup,state.animation,state.animationGroup,state.animation)) {
                rejectMismatch(sender,now,5);
                return;
            }
            state.scriptTime = getFloat(packet, 116);
            state.vehicleModel = int32_t(get(packet, 120));
            state.seat = int32_t(get(packet, 124));
            state.vehicleAction = uint32_t(get(packet, 128));
            state.vehicleFraction = getFloat(packet, 132);
            state.carX = getFloat(packet, 136);
            state.carY = getFloat(packet, 140);
            state.carZ = getFloat(packet, 144);
            state.carHeading = getFloat(packet, 148);
            state.wheel = getFloat(packet, 152);
            state.rearWheel = getFloat(packet, 156);
            state.steering = getFloat(packet, 160);
            state.suspension = getFloat(packet, 164);
            state.roll = getFloat(packet, 168);
            state.pitch = getFloat(packet, 172);
            state.speed = getFloat(packet, 176);
            state.carHealth = getFloat(packet, 180);
            state.primaryColor = int32_t(get(packet, 184));
            state.secondaryColor = int32_t(get(packet, 188));
            state.carFlags = uint32_t(get(packet, 192));
            state.wheelPosition0 = getFloat(packet, 196);
            state.wheelPosition1 = getFloat(packet, 200);
            state.wheelPosition2 = getFloat(packet, 204);
            state.wheelPosition3 = getFloat(packet, 208);
            state.door0 = getFloat(packet, 212);
            state.door1 = getFloat(packet, 216);
            state.door2 = getFloat(packet, 220);
            state.door3 = getFloat(packet, 224);
            state.motionTime = getFloat(packet, 228);
            state.torsoX=getFloat(packet,232);state.torsoY=getFloat(packet,236);state.torsoZ=getFloat(packet,240);
            state.deathBlendRate=getFloat(packet,244);state.deathSpeed=getFloat(packet,248);
            for (size_t index=0; index<24 && packet[252+index]; ++index)
                state.radioStation.push_back(char(packet[252+index]));
            state.radioPosition=uint32_t(get(packet,276));
            state.maximumHealth=getFloat(packet,280); state.maximumArmour=getFloat(packet,284);
            state.model=int32_t(get(packet,288)); state.area=int32_t(get(packet,292));
            if((state.model!=-1 && get(packet,348)!=7u) ||
               (state.vehicleModel!=-1 && get(packet,352)!=6u) ||
               !decodeModel(state.model,get(packet,348),state.model)||
               !decodeModel(state.vehicleModel,get(packet,352),state.vehicleModel)) {
                if(hosting)rejectMismatch(sender,now,3);
                else fail("Co-op could not find the other player's character or vehicle in your game files.");
                return;
            }
            state.vehicleIdentity=get(packet,296); state.vehicleHandle=int32_t(get(packet,300));
            state.vehiclePhase=get(packet,304);
            const uint32_t sessionBits=get(packet,308);
            if (sessionBits & ~0x1F01u) continue;
            state.sessionFlags=sessionBits & 1u;
            state.dismemberedParts=uint8_t((sessionBits >> 8u) & 31u);
            state.guestStage=get(packet,312); state.gameHour=getFloat(packet,316);
            state.gameMilliseconds=get(packet,320); state.weather=int32_t(get(packet,324));
            if (!std::isfinite(state.maximumHealth) || state.maximumHealth <= 0 || state.maximumHealth > 100000 ||
                !std::isfinite(state.maximumArmour) || state.maximumArmour < 0 || state.maximumArmour > 100000 ||
                state.model < -1 || state.model > 100000 || state.area < 0 || state.area > 255 ||
                state.vehicleHandle < -1 || state.vehicleHandle > 1000000 || state.vehiclePhase > 16 ||
                state.sessionFlags > 1 || state.guestStage > 2 || !std::isfinite(state.gameHour) ||
                state.gameHour < 0 || state.gameHour >= 24 || state.weather < -1 || state.weather > 255) continue;
            if (state.radioPosition!=UINT32_MAX && state.radioPosition>86400000u) continue;
            if (!std::all_of(state.radioStation.begin(),state.radioStation.end(),[](unsigned char c) {
                return (c>='a'&&c<='z') || (c>='0'&&c<='9') || c=='_' || c=='-';
            })) continue;
            if (!std::isfinite(state.x) || !std::isfinite(state.y) || !std::isfinite(state.z) ||
                !std::isfinite(state.heading) || !std::isfinite(state.animationTime) ||
                std::fabs(state.x) > 100000 || std::fabs(state.y) > 100000 || std::fabs(state.z) > 100000 ||
                std::fabs(state.heading) > 36000 || state.animationTime < 0 || state.animationTime > 1e8f || state.motion > 12 ||
                !std::isfinite(state.health) || state.health < 0 || state.health > 100000 ||
                !std::isfinite(state.armour) || state.armour < 0 || state.armour > 100000 ||
                !std::isfinite(state.recoveryTime) || state.recoveryTime < 0 || state.recoveryTime > 3600 ||
                state.flags > 15 || state.wanted > 6 || (state.dead() && state.busted())) continue;
            if (!std::isfinite(state.elapsed) || std::fabs(state.elapsed) > 100000000.0f ||
                !std::isfinite(state.phase) || std::fabs(state.phase) > 100000000.0f ||
                !std::isfinite(state.moveForward) || std::fabs(state.moveForward) > 1000000.0f ||
                !std::isfinite(state.moveRight) || std::fabs(state.moveRight) > 1000000.0f ||
                !std::isfinite(state.aimX) || std::fabs(state.aimX) > 1000000.0f ||
                !std::isfinite(state.aimY) || std::fabs(state.aimY) > 1000000.0f ||
                !std::isfinite(state.aimZ) || std::fabs(state.aimZ) > 1000000.0f ||
                !std::isfinite(state.actionTime) || std::fabs(state.actionTime) > 1000000.0f ||
                !std::isfinite(state.scriptTime) || std::fabs(state.scriptTime) > 100000000.0f ||
                !std::isfinite(state.vehicleFraction) || std::fabs(state.vehicleFraction) > 1000000.0f ||
                !std::isfinite(state.carX) || std::fabs(state.carX) > 1000000.0f ||
                !std::isfinite(state.carY) || std::fabs(state.carY) > 1000000.0f ||
                !std::isfinite(state.carZ) || std::fabs(state.carZ) > 1000000.0f ||
                !std::isfinite(state.carHeading) || std::fabs(state.carHeading) > 1000000.0f ||
                !std::isfinite(state.wheel) || std::fabs(state.wheel) > 1000000.0f ||
                !std::isfinite(state.rearWheel) || std::fabs(state.rearWheel) > 1000000.0f ||
                !std::isfinite(state.steering) || std::fabs(state.steering) > 1000000.0f ||
                !std::isfinite(state.suspension) || std::fabs(state.suspension) > 1000000.0f ||
                !std::isfinite(state.roll) || std::fabs(state.roll) > 1000000.0f ||
                !std::isfinite(state.pitch) || std::fabs(state.pitch) > 1000000.0f ||
                !std::isfinite(state.speed) || std::fabs(state.speed) > 1000000.0f ||
                !std::isfinite(state.carHealth) || std::fabs(state.carHealth) > 1000000.0f ||
                !std::isfinite(state.wheelPosition0) || std::fabs(state.wheelPosition0) > 1000000.0f ||
                !std::isfinite(state.wheelPosition1) || std::fabs(state.wheelPosition1) > 1000000.0f ||
                !std::isfinite(state.wheelPosition2) || std::fabs(state.wheelPosition2) > 1000000.0f ||
                !std::isfinite(state.wheelPosition3) || std::fabs(state.wheelPosition3) > 1000000.0f ||
                !std::isfinite(state.door0) || std::fabs(state.door0) > 1000000.0f ||
                !std::isfinite(state.door1) || std::fabs(state.door1) > 1000000.0f ||
                !std::isfinite(state.door2) || std::fabs(state.door2) > 1000000.0f ||
                !std::isfinite(state.door3) || std::fabs(state.door3) > 1000000.0f ||
                state.weapon < -1 || state.weapon > 255 ||
                !state.life ||
                state.actionFlags > 63 ||
                !std::isfinite(state.torsoX) || !std::isfinite(state.torsoY) || !std::isfinite(state.torsoZ) ||
                ((state.actionFlags&32) && std::hypot(state.torsoX-state.x,state.torsoY-state.y,state.torsoZ-state.z)>10) ||
                state.carFlags > 127 ||
                state.vehicleModel < -1 || state.vehicleModel > 100000 ||
                state.seat < -1 || state.seat > 7 ||
                state.vehicleAction > 3 ||
                state.vehicleFraction < 0 || state.vehicleFraction > 1 ||
                state.animation < -1 || state.animation > 4096 ||
                state.animationGroup < -1 || state.animationGroup > 4096 ||
                !std::isfinite(state.motionTime) || state.motionTime < 0 || state.motionTime > 1e8f ||
                !std::isfinite(state.deathBlendRate) || state.deathBlendRate < 0 || state.deathBlendRate > 1000 ||
                !std::isfinite(state.deathSpeed) || state.deathSpeed < 0 || state.deathSpeed > 1000 ||
                state.primaryColor < -1 || state.primaryColor > 255 ||
                state.secondaryColor < -1 || state.secondaryColor > 255) continue;
            previousRemote = paired ? display(now) : state;
            if (paired && now > lastReceived)
                snapshotInterval = std::clamp(snapshotInterval * .75 + (now-lastReceived) * .25, .025, .2);
            peer = sender;
            hasPeer = paired = true;
            peerModelLayoutFingerprint=peerModelLayout;
            peerUsesModelNames=peerModelIdentity;
            peerAnimationKnown=true;
            peerAnimationFingerprint=animationLayout;
            peerUsesAnimationNames=needsAnimationNames;
            remote = state;
            receivedSequence = sequence;
            lastReceived = now;
            status = "Connected: 2 players";
        }
        if (paired && now - lastReceived > 10) {
            if (hosting) resetHostPeer(now, "Player timed out. Waiting for player 2");
            else fail("Connection timed out. Host or join again.");
            return;
        }
        if(hosting && hasPeer && !paired && peerAnimationKnown && now-lastReceived>15) {
            resetHostPeer(now,"The other player stopped responding during setup. Waiting for a player to join.");
            return;
        }
        if (!hosting && !paired && now - startedAt > 15) {
            fail("Connection timed out. Host or join again.");
            return;
        }
        if (paired) {
            bool timedOut = false;
            const auto* message = chatChannel.next(now, timedOut);
            if (timedOut) { fail("Could not confirm that your chat message arrived. Reconnect to continue."); return; }
            if (message) sendChatPacket(2, message->sequence, message->text);
            for (unsigned count = 0; count < 8; ++count) {
                const auto* gameMessage = gameChannel.next(now, timedOut);
                if (timedOut) { fail("Co-op stopped responding. Reconnect to continue."); return; }
                if (!gameMessage) break;
                sendGamePacket(1, gameMessage->sequence, gameMessage->bytes);
            }
        }
        if (!hasPeer || now - lastSent < 0.05) return;
        int32_t modelWire=-1,vehicleModelWire=-1;
        uint32_t modelType=UINT32_MAX,vehicleModelType=UINT32_MAX;
        if(!encodeModel(local.model,modelWire,modelType)||!encodeModel(local.vehicleModel,vehicleModelWire,vehicleModelType)) {
            fail("Co-op could not recognize your character or vehicle. Check your game files and try again.");
            return;
        }
        if(modelIdentity.available() && ((local.model!=-1 && modelType!=7u) ||
            (local.vehicleModel!=-1 && vehicleModelType!=6u))) {
            fail("Your character or vehicle files cannot be used for co-op.");
            return;
        }
        const bool sendAnimationNames=peerAnimationKnown && animationIdentity.available() &&
            peerAnimationFingerprint!=animationIdentity.layoutFingerprint();
        int32_t animationWire=local.animation,groupWire=local.animationGroup;
        if(sendAnimationNames && !animationIdentity.encode(local.animationGroup,local.animation,groupWire,animationWire)) {
            fail("Co-op could not recognize your character's movement. Check your game files and try again.");
            return;
        }
        Packet packet{};
        put(packet, 0, 0x53544C32u); put(packet, 4, ProtocolVersion); put(packet, 8, gameId);
        put(packet, 12, ++sentSequence);
        putFloat(packet, 16, local.x); putFloat(packet, 20, local.y); putFloat(packet, 24, local.z);
        putFloat(packet, 28, local.heading); putFloat(packet, 32, local.animationTime);
        put(packet, 36, local.motion);
        putFloat(packet, 40, local.health); putFloat(packet, 44, local.armour);
        putFloat(packet, 48, local.recoveryTime); put(packet, 52, local.flags);
        put(packet, 56, local.wanted);
        put(packet, 60, local.weapon);
        put(packet, 64, local.shotSerial);
        put(packet, 68, local.life);
        put(packet, 72, local.actionFlags);
        putFloat(packet, 76, local.elapsed);
        putFloat(packet, 80, local.phase);
        putFloat(packet, 84, local.moveForward);
        putFloat(packet, 88, local.moveRight);
        putFloat(packet, 92, local.aimX);
        putFloat(packet, 96, local.aimY);
        putFloat(packet, 100, local.aimZ);
        putFloat(packet, 104, local.actionTime);
        put(packet, 108, uint32_t(animationWire));
        put(packet, 112, uint32_t(groupWire));
        putFloat(packet, 116, local.scriptTime);
        put(packet, 120, uint32_t(vehicleModelWire));
        put(packet, 124, local.seat);
        put(packet, 128, local.vehicleAction);
        putFloat(packet, 132, local.vehicleFraction);
        putFloat(packet, 136, local.carX);
        putFloat(packet, 140, local.carY);
        putFloat(packet, 144, local.carZ);
        putFloat(packet, 148, local.carHeading);
        putFloat(packet, 152, local.wheel);
        putFloat(packet, 156, local.rearWheel);
        putFloat(packet, 160, local.steering);
        putFloat(packet, 164, local.suspension);
        putFloat(packet, 168, local.roll);
        putFloat(packet, 172, local.pitch);
        putFloat(packet, 176, local.speed);
        putFloat(packet, 180, local.carHealth);
        put(packet, 184, local.primaryColor);
        put(packet, 188, local.secondaryColor);
        put(packet, 192, local.carFlags);
        putFloat(packet, 196, local.wheelPosition0);
        putFloat(packet, 200, local.wheelPosition1);
        putFloat(packet, 204, local.wheelPosition2);
        putFloat(packet, 208, local.wheelPosition3);
        putFloat(packet, 212, local.door0);
        putFloat(packet, 216, local.door1);
        putFloat(packet, 220, local.door2);
        putFloat(packet, 224, local.door3);
        putFloat(packet, 228, local.motionTime);
        putFloat(packet,232,local.torsoX);putFloat(packet,236,local.torsoY);putFloat(packet,240,local.torsoZ);
        putFloat(packet,244,local.deathBlendRate);putFloat(packet,248,local.deathSpeed);
        if (local.radioStation.size()<=24 && std::all_of(local.radioStation.begin(),local.radioStation.end(),[](unsigned char c) {
            return (c>='a'&&c<='z') || (c>='0'&&c<='9') || c=='_' || c=='-';
        })) std::memcpy(packet.data()+252,local.radioStation.data(),local.radioStation.size());
        put(packet,276,local.radioPosition<=86400000u ? local.radioPosition : UINT32_MAX);
        putFloat(packet,280,local.maximumHealth); putFloat(packet,284,local.maximumArmour);
        put(packet,288,uint32_t(modelWire)); put(packet,292,uint32_t(local.area));
        put(packet,296,local.vehicleIdentity); put(packet,300,uint32_t(local.vehicleHandle));
        put(packet,304,local.vehiclePhase);
        put(packet,308,(friendlyFire() ? 1u : 0u) | (uint32_t(local.dismemberedParts & 31u) << 8u));
        put(packet,312,guestStage()); putFloat(packet,316,local.gameHour);
        put(packet,320,local.gameMilliseconds); put(packet,324,uint32_t(local.weather));
        put(packet,328,uint32_t(modelLayoutFingerprint));put(packet,332,uint32_t(modelLayoutFingerprint>>32));
        const uint32_t identityFlags=(modelIdentity.available()?1u:0u) |
            (animationIdentity.available()?2u:0u) | (sendAnimationNames?4u:0u);
        put(packet,336,identityFlags);
        const uint64_t animationLayout=animationIdentity.layoutFingerprint();
        put(packet,340,uint32_t(animationLayout));put(packet,344,uint32_t(animationLayout>>32));
        put(packet,348,modelType);put(packet,352,vehicleModelType);
        std::array<unsigned char, 32> signature{};
        if (!sign(packet, signature)) { fail("Could not prepare a co-op update. Reconnect and try again."); return; }
        std::memcpy(packet.data() + packet.size() - 32, signature.data(), signature.size());
        const int sent = sendto(socketHandle, reinterpret_cast<const char*>(packet.data()), int(packet.size()),
            0, reinterpret_cast<const sockaddr*>(&peer), sizeof(peer));
        if (sent == -1 && !wouldBlock(socketError())) { fail("Could not send updates to the other player. Reconnect and try again."); return; }
        lastSent = now;
    }

private:
    StorylandNetworkPlayer previousRemote;
    using Packet = std::array<unsigned char, 388>;
    uint64_t modelLayoutFingerprint=0;
    uint64_t peerModelLayoutFingerprint=0;
    bool peerUsesModelNames=false;
    StorylandCoopModelIdentity modelIdentity;
    StorylandCoopAnimationIdentity animationIdentity;
    uint64_t peerAnimationFingerprint=0;
    bool peerAnimationKnown=false;
    bool peerUsesAnimationNames=false;
    using ChatPacket = std::array<unsigned char, 1024>;
    StorylandChatChannel chatChannel;
    StorylandGameChannel gameChannel;
    static const char* rejectionMessage(uint32_t reason) {
        switch(reason) {
        case 1: return "Co-op versions differ. Both players need the same Storyland update.";
        case 2: return "Both players must choose the same game: Liberty City Stories or Vice City Stories.";
        case 3: return "Co-op could not match the characters, vehicles, or objects in the two games.";
        case 4: return "The other player's game files changed while you were connected. Reconnect to continue.";
        case 5: return "Co-op could not match the character movements in the two games.";
        default: return "Could not join this co-op game.";
        }
    }
    // Authenticated rejections let the host stay available for another guest.
    // A guest accepts these only from its selected host and with its invitation.
    void rejectMismatch(const sockaddr_in& sender,double now,uint32_t reason) {
        const char* message=rejectionMessage(reason);
        if(!hosting) { fail(message); return; }
        ChatPacket packet{};
        put(packet,0,0x534c524au); put(packet,4,ProtocolVersion); put(packet,8,gameId); put(packet,12,reason);
        std::array<unsigned char,32> signature{};
        if(sign(packet,signature)) {
            std::memcpy(packet.data()+packet.size()-signature.size(),signature.data(),signature.size());
            sendto(socketHandle,reinterpret_cast<const char*>(packet.data()),int(packet.size()),0,
                reinterpret_cast<const sockaddr*>(&sender),sizeof(sender));
        }
        peer=sender;
        resetHostPeer(now,message);
    }
    void sendDisconnectPacket() {
        ChatPacket packet{};
        put(packet, 0, 0x534c4259u);
        put(packet, 4, ProtocolVersion);
        put(packet, 8, gameId);
        std::array<unsigned char, 32> signature{};
        if (!sign(packet, signature)) return;
        std::memcpy(packet.data() + packet.size() - signature.size(), signature.data(), signature.size());
        sendto(socketHandle, reinterpret_cast<const char*>(packet.data()), int(packet.size()), 0,
            reinterpret_cast<const sockaddr*>(&peer), sizeof(peer));
    }
    bool receiveDisconnectPacket(const ChatPacket& packet) {
        return get(packet, 4) == ProtocolVersion && get(packet, 8) == gameId && authenticated(packet);
    }
    void resetHostPeer(double now, const char* message) {
        blockedPeer = peer;
        blockedPeerUntil = now + 1.0;
        paired = hasPeer = false;
        peerModelLayoutFingerprint = 0;
        peerUsesModelNames = false;
        peerAnimationFingerprint = 0;
        peerAnimationKnown = false;
        peerUsesAnimationNames = false;
        sentSequence = receivedSequence = 0;
        lastReceived = lastSent = 0;
        snapshotInterval = .05;
        remote = {};
        previousRemote = {};
        chatChannel.disconnect();
        gameChannel.reset();
        status = message;
    }
    void sendGamePacket(uint32_t kind, uint32_t sequence, const std::vector<uint8_t>& bytes) {
        ChatPacket packet{};
        put(packet, 0, 0x534c474du); put(packet, 4, ProtocolVersion); put(packet, 8, gameId);
        put(packet, 12, sequence); put(packet, 16, kind); put(packet, 20, uint32_t(bytes.size()));
        if (!bytes.empty()) std::memcpy(packet.data() + 24, bytes.data(), bytes.size());
        std::array<unsigned char, 32> signature{};
        if (!sign(packet, signature)) return;
        std::memcpy(packet.data() + packet.size() - 32, signature.data(), signature.size());
        sendto(socketHandle, reinterpret_cast<const char*>(packet.data()), int(packet.size()), 0,
            reinterpret_cast<const sockaddr*>(&peer), sizeof(peer));
    }
    void receiveGameMessage(const ChatPacket& packet) {
        if (get(packet, 4) != ProtocolVersion || get(packet, 8) != gameId) return;
        std::array<unsigned char, 32> signature{};
        if (!sign(packet, signature)) return;
        unsigned char difference = 0;
        for (size_t i = 0; i < signature.size(); ++i) difference |= signature[i] ^ packet[packet.size() - 32 + i];
        if (difference) return;
        const uint32_t sequence = get(packet, 12), kind = get(packet, 16), length = get(packet, 20);
        if (kind == 2 && length == 0) gameChannel.acknowledge(sequence);
        else if (kind == 1 && length <= StorylandGameChannel::MaximumPayload &&
            gameChannel.receive(sequence, packet.data() + 24, length)) sendGamePacket(2, sequence, {});
    }
    void sendChatPacket(uint32_t kind, uint32_t sequence, const std::string& text) {
        ChatPacket packet{};
        put(packet, 0, 0x534c4348u); put(packet, 4, ProtocolVersion); put(packet, 8, gameId);
        put(packet, 12, sequence); put(packet, 16, kind); put(packet, 20, uint32_t(text.size()));
        std::memcpy(packet.data() + 24, text.data(), text.size());
        std::array<unsigned char, 32> signature{};
        if (!sign(packet, signature)) return;
        std::memcpy(packet.data() + packet.size() - 32, signature.data(), signature.size());
        sendto(socketHandle, reinterpret_cast<const char*>(packet.data()), int(packet.size()), 0,
            reinterpret_cast<const sockaddr*>(&peer), sizeof(peer));
    }
    void receiveChat(const ChatPacket& packet) {
        if (get(packet, 0) != 0x534c4348u || get(packet, 4) != ProtocolVersion || get(packet, 8) != gameId) return;
        std::array<unsigned char, 32> signature{};
        if (!sign(packet, signature)) return;
        unsigned char difference = 0;
        for (size_t i = 0; i < signature.size(); ++i) difference |= signature[i] ^ packet[packet.size() - 32 + i];
        if (difference) return;
        const uint32_t sequence = get(packet, 12), kind = get(packet, 16), length = get(packet, 20);
        if (kind == 3 && length == 0) {
            chatChannel.acknowledge(sequence);
        } else if (kind == 2 && length > 0 && length <= 768) {
            const std::string text(reinterpret_cast<const char*>(packet.data() + 24), length);
            if (chatChannel.receive(sequence, text)) sendChatPacket(3, sequence, {});
        }
    }
#ifdef _WIN32
    using Socket = SOCKET;
    using AddressLength = int;
    static constexpr Socket InvalidSocket = INVALID_SOCKET;
    static constexpr int ReceiveFlags = 0;
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    bool winsockReady = false;
    static int socketError() { return WSAGetLastError(); }
    static bool wouldBlock(int error) { return error == WSAEWOULDBLOCK; }
    static bool ignorableReceiveError(int error) { return error == WSAEMSGSIZE || error == WSAECONNRESET; }
#else
    using Socket = int;
    using AddressLength = socklen_t;
    static constexpr Socket InvalidSocket = -1;
    static constexpr int ReceiveFlags = MSG_TRUNC;
    static int socketError() { return errno; }
    static bool wouldBlock(int error) { return error == EAGAIN || error == EWOULDBLOCK; }
    static bool ignorableReceiveError(int error) { return error == EMSGSIZE || error == ECONNRESET || error == EINTR; }
#endif
#ifdef STORYLAND_USE_AV_HMAC
    AVHMAC* hmac = nullptr;
#endif
    Socket socketHandle = InvalidSocket;
    StorylandNatTraversal nat;
    bool hosting = false, paired = false, hasPeer = false;
    bool configuredFriendlyFire = false;
    uint32_t configuredGuestStage = 0;
    double snapshotInterval = .05;
    sockaddr_in peer{};
    sockaddr_in blockedPeer{};
    double blockedPeerUntil = 0;
    std::array<unsigned char, 16> key{};
    uint32_t gameId = 0, sentSequence = 0, receivedSequence = 0;
    double lastReceived = 0, lastSent = 0, startedAt = 0;
    bool fail(const char* text) { disconnect(); status = text; return false; }
    bool open(uint32_t game) {
#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data)) return fail("Could not start a co-op connection. Restart Storyland and try again.");
        winsockReady = true;
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0)
            return fail("Could not prepare your co-op connection. Restart Storyland and try again.");
#elif defined(STORYLAND_USE_AV_HMAC)
        hmac = av_hmac_alloc(AV_HMAC_SHA256);
        if (!hmac) return fail("Could not prepare your co-op connection. Restart Storyland and try again.");
#endif
        socketHandle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (socketHandle == InvalidSocket) return fail("Could not open a co-op connection. Try again.");
#ifdef _WIN32
        u_long nonblocking = 1;
        if (ioctlsocket(socketHandle, FIONBIO, &nonblocking)) return fail("Could not prepare the co-op connection. Try again.");
#else
        const int flags = fcntl(socketHandle, F_GETFL, 0);
        if (flags < 0 || fcntl(socketHandle, F_SETFL, flags | O_NONBLOCK) < 0)
            return fail("Could not prepare the co-op connection. Try again.");
#endif
        gameId = game;
        chatChannel.reset();
        return true;
    }
    template<size_t N> bool sign(const std::array<unsigned char, N>& packet, std::array<unsigned char, 32>& signature) {
#ifdef _WIN32
        BCRYPT_HASH_HANDLE hash = nullptr;
        if (BCryptCreateHash(algorithm, &hash, nullptr, 0, key.data(), ULONG(key.size()), 0) < 0) return false;
        const bool success = BCryptHashData(hash, const_cast<PUCHAR>(packet.data()), ULONG(N - 32), 0) >= 0 &&
            BCryptFinishHash(hash, signature.data(), ULONG(signature.size()), 0) >= 0;
        BCryptDestroyHash(hash);
        return success;
#elif defined(STORYLAND_USE_AV_HMAC)
        return av_hmac_calc(hmac, packet.data(), N - 32, key.data(), key.size(),
            signature.data(), signature.size()) == int(signature.size());
#else
        unsigned int length = 0;
        return HMAC(EVP_sha256(), key.data(), int(key.size()), packet.data(), N - 32,
            signature.data(), &length) != nullptr && length == signature.size();
#endif
    }
    template<size_t N> bool authenticated(const std::array<unsigned char,N>& packet) {
        std::array<unsigned char,32> signature{};
        if(!sign(packet,signature))return false;
        unsigned char difference=0;
        for(size_t index=0;index<signature.size();++index)
            difference|=signature[index]^packet[N-signature.size()+index];
        return difference==0;
    }
    template<size_t N> static void put(std::array<unsigned char, N>& packet, size_t offset, uint32_t value) {
        for (size_t i = 0; i < 4; ++i) packet[offset + i] = static_cast<unsigned char>(value >> (24 - i * 8));
    }
    template<size_t N> static uint32_t get(const std::array<unsigned char, N>& packet, size_t offset) {
        uint32_t value = 0;
        for (size_t i = 0; i < 4; ++i) value = (value << 8) | packet[offset + i];
        return value;
    }
    static void putFloat(Packet& packet, size_t offset, float value) {
        uint32_t bits; std::memcpy(&bits, &value, 4); put(packet, offset, bits);
    }
    static float getFloat(const Packet& packet, size_t offset) {
        const uint32_t bits = get(packet, offset); float value; std::memcpy(&value, &bits, 4); return value;
    }
};
