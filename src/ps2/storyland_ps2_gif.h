#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Incremental GIF packet framing for the native PS2 backend. This decodes
// transfer boundaries and register descriptors; it does not rasterize or
// emulate GS video memory. Raw PACKED payloads are retained for the GS
// consumer, since their bit layout differs from a normal 64-bit GS register.
struct StorylandPs2GifEvent {
    enum class Kind { TagStart, Primitive, Packed, Register, Image, PacketEnd };
    Kind kind=Kind::PacketEnd;
    std::uint8_t descriptor=0;
    std::uint64_t low=0;
    std::uint64_t high=0;
};

class StorylandPs2Gif {
public:
    void reset() {
        active_=false;
        remaining_=0;
        registerIndex_=0;
        count_=0;
        endOfPacket_=false;
        format_=0;
        registers_=0;
    }

    // A tag starts with TagStart so consumers reset their GIF Q latch.
    // A payload can generate at most three events.
    bool feed(std::uint64_t low,std::uint64_t high,
              std::vector<StorylandPs2GifEvent>& events,std::string& error) {
        error.clear();
        if(!active_) {
            const std::uint32_t loops=std::uint32_t(low&0x7fffu);
            endOfPacket_=((low>>15)&1u)!=0;
            if(loops==0) {
                if(endOfPacket_)events.push_back({StorylandPs2GifEvent::Kind::PacketEnd,0,0,0});
                return true;
            }
            events.push_back({StorylandPs2GifEvent::Kind::TagStart,0,0,0});
            format_=std::uint8_t((low>>58)&3u);
            count_=std::uint8_t((low>>60)&15u);
            if(count_==0)count_=16;
            registers_=high;
            registerIndex_=0;
            remaining_=(format_>=2)?loops:loops*count_;
            active_=true;
            if(((low>>46)&1u)!=0 && format_==0)
                events.push_back({StorylandPs2GifEvent::Kind::Primitive,0,(low>>47)&0x7ffu,0});
            return true;
        }

        if(format_==0) {
            events.push_back({StorylandPs2GifEvent::Kind::Packed,descriptor(),low,high});
            advance();
        } else if(format_==1) {
            events.push_back({StorylandPs2GifEvent::Kind::Register,descriptor(),low,0});
            advance();
            if(remaining_!=0) {
                events.push_back({StorylandPs2GifEvent::Kind::Register,descriptor(),high,0});
                advance();
            }
        } else {
            events.push_back({StorylandPs2GifEvent::Kind::Image,0,low,high});
            --remaining_;
        }

        if(remaining_==0) {
            active_=false;
            if(endOfPacket_)events.push_back({StorylandPs2GifEvent::Kind::PacketEnd,0,0,0});
        }
        return true;
    }

    bool active() const {return active_;}
    std::uint32_t remaining() const {return remaining_;}

private:
    std::uint8_t descriptor() const {
        return std::uint8_t((registers_>>(4u*registerIndex_))&15u);
    }
    void advance() {
        --remaining_;
        registerIndex_=std::uint8_t((registerIndex_+1u)%count_);
    }
    bool active_=false;
    bool endOfPacket_=false;
    std::uint8_t format_=0;
    std::uint8_t count_=0;
    std::uint8_t registerIndex_=0;
    std::uint32_t remaining_=0;
    std::uint64_t registers_=0;
};
