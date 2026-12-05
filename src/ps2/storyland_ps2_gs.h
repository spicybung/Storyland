#pragma once

#include "storyland_ps2_gif.h"
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// Translates GIF PACKED vertex fields into GS register-write events. It does
// not draw primitives, execute transfers, signal interrupts, or emulate VRAM.
class StorylandPs2GsPacketDecoder {
public:
    void beginTag() {q_=0x3f800000u;}

    void decodePacked(std::uint8_t descriptor,std::uint64_t low,std::uint64_t high,
                      std::vector<StorylandPs2GifEvent>& output) {
        std::uint8_t target=descriptor;
        std::uint64_t value=low;
        switch(descriptor) {
        case 0x0:
            value=low&0x7ffu;
            break;
        case 0x1:
            value=(low&0xffu)|(((low>>32)&0xffu)<<8)|
                ((high&0xffu)<<16)|(((high>>32)&0xffu)<<24)|
                (std::uint64_t(q_)<<32);
            break;
        case 0x2:
            q_=std::uint32_t(high);
            break;
        case 0x3:
            value=(low&0x3fffu)|(((low>>32)&0x3fffu)<<16);
            break;
        case 0x4: case 0xc:
            value=(low&0xffffu)|(((low>>32)&0xffffu)<<16)|
                (((high>>4)&0xffffffu)<<32)|(((high>>36)&0xffu)<<56);
            if(descriptor==4 && ((high>>47)&1u))target=0xc;
            break;
        case 0x5: case 0xd:
            value=(low&0xffffu)|(((low>>32)&0xffffu)<<16)|
                ((high&0xffffffffu)<<32);
            if(descriptor==5 && ((high>>47)&1u))target=0xd;
            break;
        case 0xa:
            value=((high>>36)&0xffu)<<56;
            break;
        case 0xe:
            target=std::uint8_t(high&0xffu);
            break;
        case 0xf:
            return;
        default:
            break;
        }
        output.push_back({StorylandPs2GifEvent::Kind::Register,target,value,0});
    }
private:
    std::uint32_t q_=0x3f800000u;
};

// GS image transfer and rasterization are deliberately not emulated here.
// The caller must install a consumer that atomically handles every delivered
// event and leaves its own state unchanged on failure. If no consumer exists,
// a FIFO write fails rather than silently discarding graphics.
class StorylandPs2GifFifo {
public:
    using Consumer=std::function<bool(const std::vector<StorylandPs2GifEvent>&)>;
    enum class Path { None, Path2, Path3 };
    static constexpr std::uint32_t Address=0x10006000u;
    static constexpr std::uint32_t ControlAddress=0x10003000u;
    static constexpr std::uint32_t StatusAddress=0x10003020u;

    void setConsumer(Consumer consumer) {consumer_=std::move(consumer);}
    void reset() {framer_.reset();decoder_.beginTag();owner_=Path::None;paused_=false;lastError_.clear();}
    const std::string& error() const {return lastError_;}
    bool paused() const {return paused_;}
    // Transfers are synchronous here: there is no queued FIFO data or
    // timing model. Keep the active packet path and stop bit observable.
    std::uint32_t status() const {
        const auto path=owner_==Path::Path2?2u:owner_==Path::Path3?3u:0u;
        return (paused_?8u:0u)|(path<<10)|(path?1u<<9:0u);
    }

    // GIF_CTRL resets the GIF packet state or temporarily stops transfers.
    // The GS itself is separate and is not reset by this register.
    void writeControl(std::uint32_t value) {
        if(value&1u) {reset();return;}
        paused_=(value&8u)!=0;
    }

    bool write128(std::uint32_t address,std::uint64_t low,std::uint64_t high) {
        return writePath128(Path::Path3,address,low,high);
    }

    // The complete GIF arbiter is not implemented. Preserve the current
    // packet until EOP and reject competing paths rather than intermixing
    // their payloads inside the same GIF decoder.
    bool writePath128(Path path,std::uint32_t address,std::uint64_t low,std::uint64_t high) {
        if(address!=Address) {lastError_="Not the GIF FIFO address.";return false;}
        if(path==Path::None) {lastError_="Invalid GIF path.";return false;}
        if(paused_) {lastError_="GIF transfers are paused.";return false;}
        if(owner_!=Path::None&&owner_!=path) {
            lastError_="GIF path arbitration is not implemented; another path owns the packet.";return false;
        }
        if(!consumer_) {lastError_="GIF/GS consumer is not implemented.";return false;}
        auto nextFramer=framer_;
        auto nextDecoder=decoder_;
        std::vector<StorylandPs2GifEvent> raw,decoded;
        std::string failure;
        if(!nextFramer.feed(low,high,raw,failure)) {lastError_=failure;return false;}
        for(const auto& event:raw) {
            if(event.kind==StorylandPs2GifEvent::Kind::TagStart)nextDecoder.beginTag();
            else if(event.kind==StorylandPs2GifEvent::Kind::Packed)
                nextDecoder.decodePacked(event.descriptor,event.low,event.high,decoded);
            else if(event.kind==StorylandPs2GifEvent::Kind::Primitive)
                decoded.push_back({StorylandPs2GifEvent::Kind::Register,0,event.low,0});
            else decoded.push_back(event);
        }
        if(!consumer_(decoded)) {lastError_="GIF/GS consumer rejected the transfer.";return false;}
        framer_=nextFramer;
        decoder_=nextDecoder;
        owner_=path;
        for(const auto& event:raw)
            if(event.kind==StorylandPs2GifEvent::Kind::PacketEnd)owner_=Path::None;
        lastError_.clear();
        return true;
    }
private:
    StorylandPs2Gif framer_;
    StorylandPs2GsPacketDecoder decoder_;
    Consumer consumer_;
    Path owner_=Path::None;
    bool paused_=false;
    std::string lastError_;
};
