#pragma once

#include "storyland_psp_vram_layout.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// PSP-1000 memory foundation. Cache aliases share a backing store; cache
// timing, protection, MMIO and the Media Engine are not emulated. VRAM depth
// mirrors use the hardware-derived PSP-1000 mappings; mirror write behavior
// has not yet been verified on real hardware.
class StorylandPspBus {
public:
    static constexpr std::uint32_t RamBase=0x08000000u;
    static constexpr std::size_t RamSize=32u*1024u*1024u;
    static constexpr std::uint32_t VramBase=0x04000000u;
    static constexpr std::size_t VramSize=2u*1024u*1024u;
    static constexpr std::uint32_t ScratchBase=0x00010000u;
    static constexpr std::size_t ScratchSize=16u*1024u;

    StorylandPspBus():ram_(RamSize),vram_(VramSize) {}
    void reset() {
        std::fill(ram_.begin(),ram_.end(),0);
        std::fill(vram_.begin(),vram_.end(),0);
        scratch_.fill(0);
        geEdramTranslation_=0;
    }
    std::uint32_t geEdramTranslation() const { return geEdramTranslation_; }
    bool setGeEdramTranslation(std::uint32_t width) {
        if (!StorylandPspVramLayout::validTranslation(width)) return false;
        geEdramTranslation_=width;
        return true;
    }
    bool canAccessRamRange(std::uint32_t address,std::size_t size) const {
        std::uint32_t physical=0;
        return physicalAddress(address,physical) && range(physical,RamBase,RamSize,size);
    }
    bool loadBytes(std::uint32_t address,const std::uint8_t* bytes,std::size_t size) {
        if(!canAccessRamRange(address,size) || (size && !bytes))return false;
        if(size)std::memcpy(ram_.data()+(physicalValue(address)-RamBase),bytes,size);
        return true;
    }
    bool read8(std::uint32_t address,std::uint8_t& value) const {return read(address,value);}
    bool read16(std::uint32_t address,std::uint16_t& value) const {return read(address,value);}
    bool read32(std::uint32_t address,std::uint32_t& value) const {return read(address,value);}
    bool write8(std::uint32_t address,std::uint8_t value) {return write(address,value);}
    bool write16(std::uint32_t address,std::uint16_t value) {return write(address,value);}
    bool write32(std::uint32_t address,std::uint32_t value) {return write(address,value);}
private:
    static bool physicalAddress(std::uint32_t address,std::uint32_t& physical) {
        const auto segment=address&0xe0000000u;
        if(segment!=0 && segment!=0x40000000u && segment!=0x80000000u && segment!=0xa0000000u)return false;
        physical=address&0x1fffffffu;return true;
    }
    static std::uint32_t physicalValue(std::uint32_t address) {return address&0x1fffffffu;}
    static bool range(std::uint32_t address,std::uint32_t base,std::size_t capacity,std::size_t count) {
        if(address<base)return false;
        const std::size_t offset=std::size_t(address-base);
        return offset<=capacity && count<=capacity-offset;
    }
    const std::uint8_t* data(std::uint32_t address,std::size_t count) const {
        std::uint32_t physical=0;
        if(!physicalAddress(address,physical))return nullptr;
        if(range(physical,RamBase,RamSize,count))return ram_.data()+(physical-RamBase);
        if(range(physical,VramBase,VramSize*StorylandPspVramLayout::MirrorCount,count)) {
            if (count && (std::uint64_t(physical)+count-1u > 0xffffffffu)) return nullptr;
            std::uint32_t first=0,last=0;
            if (!StorylandPspVramLayout::address(physical,geEdramTranslation_,first)) return nullptr;
            if (count && (!StorylandPspVramLayout::address(
                    physical+static_cast<std::uint32_t>(count-1u),geEdramTranslation_,last) ||
                    std::uint64_t(first)+count-1u!=last)) return nullptr;
            return vram_.data()+(first-VramBase);
        }
        if(range(physical,ScratchBase,ScratchSize,count))return scratch_.data()+(physical-ScratchBase);
        return nullptr;
    }
    std::uint8_t* data(std::uint32_t address,std::size_t count) {
        return const_cast<std::uint8_t*>(static_cast<const StorylandPspBus*>(this)->data(address,count));
    }
    template<class T> bool read(std::uint32_t address,T& value) const {
        if(address&(sizeof(T)-1u))return false;
        const auto* bytes=data(address,sizeof(T));if(!bytes)return false;
        T result=0;for(std::size_t i=0;i<sizeof(T);++i)result|=T(bytes[i])<<(8u*i);
        value=result;return true;
    }
    template<class T> bool write(std::uint32_t address,T value) {
        if(address&(sizeof(T)-1u))return false;
        auto* bytes=data(address,sizeof(T));if(!bytes)return false;
        for(std::size_t i=0;i<sizeof(T);++i)bytes[i]=std::uint8_t(value>>(8u*i));
        return true;
    }
    std::vector<std::uint8_t> ram_,vram_;
    std::array<std::uint8_t,ScratchSize> scratch_{};
    // Initial firmware state has not yet been verified on hardware.
    std::uint32_t geEdramTranslation_=0;
};
