#pragma once

#include "storyland_ps2_bus.h"

#include <cstdint>

// R5900 little-endian partial-word loads/stores. These instructions access
// an aligned word or doubleword and merge only the selected bytes.
inline bool storylandPs2LoadUnaligned(const StorylandPs2Bus& bus,std::uint32_t address,
    std::uint64_t previous,int width,bool left,std::uint64_t& result) {
    if(width!=4&&width!=8)return false;
    const unsigned offset=address&std::uint32_t(width-1);
    const std::uint32_t aligned=address&~std::uint32_t(width-1);
    std::uint64_t memory=0;
    if(width==4) {
        std::uint32_t word=0;
        if(!bus.read32(aligned,word))return false;
        memory=word;
    } else if(!bus.read64(aligned,memory))return false;
    std::uint64_t merged=width==4?std::uint32_t(previous):previous;
    const unsigned count=left?offset+1:unsigned(width)-offset;
    for(unsigned i=0;i<count;++i) {
        const unsigned source=left?i:offset+i;
        const unsigned destination=left?unsigned(width)-count+i:i;
        const std::uint64_t byte=(memory>>(source*8))&0xffu;
        const std::uint64_t mask=std::uint64_t(0xffu)<<(destination*8);
        merged=(merged&~mask)|(byte<<(destination*8));
    }
    if(width==4) {
        // LWL always loads the sign bit. LWR only loads it at offset zero;
        // partial right loads preserve the old upper word of the GPR.
        if(left||offset==0) {
            if((merged&UINT64_C(0x80000000))!=0)merged|=UINT64_C(0xffffffff00000000);
        } else merged|=previous&UINT64_C(0xffffffff00000000);
    }
    result=merged;
    return true;
}

inline bool storylandPs2StoreUnaligned(StorylandPs2Bus& bus,std::uint32_t address,
    std::uint64_t value,int width,bool left) {
    if(width!=4&&width!=8)return false;
    const unsigned offset=address&std::uint32_t(width-1);
    const std::uint32_t aligned=address&~std::uint32_t(width-1);
    std::uint64_t merged=0;
    if(width==4) {
        std::uint32_t word=0;
        if(!bus.read32(aligned,word))return false;
        merged=word;
    } else if(!bus.read64(aligned,merged))return false;
    const unsigned count=left?offset+1:unsigned(width)-offset;
    for(unsigned i=0;i<count;++i) {
        const unsigned source=left?unsigned(width)-count+i:i;
        const unsigned destination=left?i:offset+i;
        const std::uint64_t byte=(value>>(source*8))&0xffu;
        const std::uint64_t mask=std::uint64_t(0xffu)<<(destination*8);
        merged=(merged&~mask)|(byte<<(destination*8));
    }
    return width==4?bus.write32(aligned,std::uint32_t(merged)):bus.write64(aligned,merged);
}
