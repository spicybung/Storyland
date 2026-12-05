#pragma once

#include "src/psp/storyland_psp_bus.h"
#include "src/psp/storyland_psp_elf.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

struct StorylandPspPrxRelocation {
    uint32_t address=0;
    uint32_t targetBase=0;
    uint32_t original=0;
    uint8_t type=0;
};

// Fixed placement is only a loader policy for this experimental debugger.
// Guest imports, kernel allocation and encrypted/compressed modules require
// additional PSP services and are not supplied by this loader.
inline bool storylandPspLoadRelocatable(const std::vector<uint8_t>& bytes,
    StorylandPspBus& bus,StorylandPspElfImage& image,std::string& error,
    uint32_t loadBase=0x08804000u,bool allowMissingEntry=false) {
    using namespace StorylandPspElfDetail;
    if(bytes.size()<52||!magic(bytes,0,bytes.size(),0x7f,'E','L','F')||
        bytes[4]!=1||bytes[5]!=1||bytes[6]!=1||u16(bytes,16)!=0xffa0u||
        u16(bytes,18)!=8||u32(bytes,20)!=1||u16(bytes,40)<52) {
        error="Expected a decrypted 32-bit PSP PRX ELF.";return false;
    }
    const uint32_t programOffset=u32(bytes,28),sectionOffset=u32(bytes,32);
    const uint16_t programSize=u16(bytes,42),programCount=u16(bytes,44);
    const uint16_t sectionSize=u16(bytes,46),sectionCount=u16(bytes,48);
    if(!programCount||programCount>128||programSize<32||
        !fits(programOffset,size_t(programSize)*programCount,bytes.size())||
        sectionCount>8192||(sectionCount&&(sectionSize<40||
        !fits(sectionOffset,size_t(sectionSize)*sectionCount,bytes.size())))||
        (!sectionCount&&sectionOffset)) {
        error="Invalid PRX program or section table.";return false;
    }
    if((loadBase&0xfffu)!=0) {error="PRX base must be page-aligned.";return false;}

    struct Segment {uint32_t address=0,fileSize=0,memorySize=0,flags=0;size_t offset=0;bool loaded=false;};
    std::vector<Segment> segments(programCount);
    struct RelocationRange {uint32_t offset=0,size=0;};
    std::vector<RelocationRange> programRelocations;
    StorylandPspElfImage candidate;
    StorylandPspBus staged;
    bool entryValid=false;
    uint32_t moduleGpAddress=0;
    const bool missingEntry=u32(bytes,24)==0xffffffffu;
    const uint64_t entry=missingEntry?0u:uint64_t(loadBase)+u32(bytes,24);
    if((missingEntry&&!allowMissingEntry)||entry>UINT32_MAX||(entry&3u)) {error="PRX entry address is invalid.";return false;}
    candidate.entryPoint=uint32_t(entry);
    for(unsigned index=0;index<programCount;++index) {
        const size_t at=programOffset+size_t(index)*programSize;
        const uint32_t kind=u32(bytes,at);
        if(kind==2u||kind==0x700000a1u) {
            error="Dynamic or compressed PRX relocations are not yet supported.";return false;
        }
        if(kind==0x700000a0u) {
            const uint32_t offset=u32(bytes,at+4),size=u32(bytes,at+16);
            if(size)programRelocations.push_back({offset,size});
            continue;
        }
        if(kind!=1)continue;
        const uint32_t offset=u32(bytes,at+4),relative=u32(bytes,at+8);
        const uint32_t fileSize=u32(bytes,at+16),memorySize=u32(bytes,at+20),flags=u32(bytes,at+24);
        const uint64_t address=uint64_t(loadBase)+relative;
        if(fileSize>memorySize||!fits(offset,fileSize,bytes.size())||address>UINT32_MAX||
            address+memorySize>(uint64_t(1)<<32)||!memorySize||
            !staged.canAccessRamRange(uint32_t(address),memorySize)) {
            error="PRX load segment is malformed or outside PSP RAM.";return false;
        }
        const uint32_t physical=uint32_t(address)&0x1fffffffu;
        for(const auto& previous:segments)if(previous.loaded&&
            uint64_t(physical)<uint64_t(previous.address&0x1fffffffu)+previous.memorySize&&
            uint64_t(previous.address&0x1fffffffu)<uint64_t(physical)+memorySize) {
            error="Overlapping PRX load segments are not supported.";return false;
        }
        const uint32_t moduleOffset=u32(bytes,at+12)&0x7fffffffu;
        if(!moduleGpAddress && moduleOffset>=offset &&
            uint64_t(moduleOffset)+36u<=uint64_t(offset)+fileSize)
            moduleGpAddress=uint32_t(address)+(moduleOffset-offset)+32u;
        segments[index]={uint32_t(address),fileSize,memorySize,flags,offset,true};
        candidate.segments.push_back({uint32_t(address),fileSize,memorySize,flags,offset});
        if(fileSize&&!staged.loadBytes(uint32_t(address),bytes.data()+offset,fileSize)) {
            error="Could not stage PRX load segment.";return false;
        }
        if((flags&1u)&&entry>=address&&entry<address+fileSize)entryValid=true;
    }
    if((!missingEntry&&!entryValid)||candidate.segments.empty()) {error="PRX entry point is not in executable code.";return false;}

    std::vector<RelocationRange> sectionRelocations;
    for(unsigned index=0;index<sectionCount;++index) {
        const size_t section=sectionOffset+size_t(index)*sectionSize;
        const uint32_t kind=u32(bytes,section+4),offset=u32(bytes,section+16),size=u32(bytes,section+20);
        if(!size)continue;
        if(kind==0x700000a1u||kind==4u||kind==9u) {
            error="Compressed or standard ELF relocations are not yet supported for PRX.";return false;
        }
        if(kind==0x700000a0u)sectionRelocations.push_back({offset,size});
    }
    // Retail images may retain relocation sections as well as a PSP relocation
    // segment. The segment is authoritative when present; applying both would
    // relocate the same words twice.
    const auto& ranges=programRelocations.empty()?sectionRelocations:programRelocations;
    size_t relocationCount=0;
    for(const auto& range:ranges) {
        const uint32_t offset=range.offset,size=range.size;
        if((size&7u)||!fits(offset,size,bytes.size())||size/8u>1000000u-relocationCount) {
            error="PRX relocation section is malformed or too large.";return false;
        }
        relocationCount+=size/8u;
        std::vector<StorylandPspPrxRelocation> records;
        records.reserve(size/8u);
        for(size_t row=offset;row<size_t(offset)+size;row+=8) {
            const uint32_t relative=u32(bytes,row),info=u32(bytes,row+4);
            const unsigned source=(info>>8)&255u,target=(info>>16)&255u,type=info&255u;
            if((info>>24)!=0||source>=segments.size()||target>=segments.size()||
                !segments[source].loaded||!segments[target].loaded||relative>segments[source].memorySize||
                segments[source].memorySize-relative<4||
                (type!=0&&type!=1&&type!=2&&type!=4&&type!=5&&type!=6)) {
                error="Unsupported or out-of-range PRX relocation.";return false;
            }
            StorylandPspPrxRelocation record;
            record.address=segments[source].address+relative;
            record.targetBase=segments[target].address;
            record.type=uint8_t(type);
            if ((record.address&3u) && type!=2) {
                error="Unaligned PRX instruction relocation is not supported.";return false;
            }
            for(unsigned byte=0;byte<4;++byte) {
                uint8_t part=0;
                if(!staged.read8(record.address+byte,part)) {error="PRX relocation address is unavailable.";return false;}
                record.original|=uint32_t(part)<<(8u*byte);
            }
            records.push_back(record);
        }
        std::vector<size_t> nextLow(records.size(),records.size());
        size_t low=records.size();
        for(size_t i=records.size();i>0;--i) {
            nextLow[i-1]=low;
            if(records[i-1].type==6||records[i-1].type==1)low=i-1;
        }
        for(size_t i=0;i<records.size();++i) {
            const auto& record=records[i];
            uint32_t word=record.original;
            switch(record.type) {
            case 0:break;
            case 1:case 6:
                word=(word&0xffff0000u)|((word+record.targetBase)&0xffffu);break;
            case 2:word+=record.targetBase;break;
            case 4:
                word=(word&0xfc000000u)|(((word&0x03ffffffu)+(record.targetBase>>2))&0x03ffffffu);break;
            case 5: {
                if(nextLow[i]>=records.size()) {error="PRX high-half relocation has no low-half partner.";return false;}
                const auto& paired=records[nextLow[i]];
                const uint32_t combined=(word&0xffffu)*0x10000u+
                    uint32_t(int32_t(int16_t(paired.original&0xffffu)))+record.targetBase;
                const uint32_t high=(combined+0x8000u)>>16;
                word=(word&0xffff0000u)|(high&0xffffu);break;
            }
            default:error="Unsupported PRX relocation type.";return false;
            }
            for(unsigned byte=0;byte<4;++byte) {
                if(!staged.write8(record.address+byte,uint8_t(word>>(8u*byte)))) {
                    error="Failed to stage PRX relocation.";return false;
                }
            }
        }
    }
    if(!relocationCount) {error="PRX contains no supported relocation records.";return false;}
    if(moduleGpAddress) {
        candidate.moduleInfoAddress=moduleGpAddress-32u;
        if(!staged.read32(moduleGpAddress,candidate.initialGp)) {
            error="Could not read the relocated PRX global pointer.";return false;
        }
        uint32_t importStart=0,importEnd=0;
        if(!staged.read32(moduleGpAddress+12,importStart)||
           !staged.read32(moduleGpAddress+16,importEnd)) {
            error="Could not read the PRX import range.";return false;
        }
        if(importStart||importEnd) {
            if(importEnd<importStart||importEnd-importStart>1024u*1024u) {
                error="Invalid PRX import table range.";return false;
            }
            for(uint32_t current=importStart;current<importEnd;) {
                uint32_t nameAddress=0,nids=0,stubs=0;
                uint8_t words=0;uint16_t count=0;
                if(importEnd-current<20||!staged.read32(current,nameAddress)||
                    !staged.read8(current+8,words)||!staged.read16(current+10,count)||
                    !staged.read32(current+12,nids)||!staged.read32(current+16,stubs)||
                    words<5||uint32_t(words)*4u>importEnd-current||
                    candidate.imports.size()+count>65536u) {
                    error="Malformed PRX import table.";return false;
                }
                std::string name;
                for(unsigned i=0;i<128;++i) {
                    uint8_t character=0;
                    if(!staged.read8(nameAddress+i,character)) {error="Invalid PRX import library name.";return false;}
                    if(!character)break;
                    name.push_back(char(character));
                }
                if(name.empty()||name.size()==128) {error="Invalid PRX import library name.";return false;}
                for(unsigned i=0;i<count;++i) {
                    uint32_t nid=0;
                    const uint64_t nidAddress=uint64_t(nids)+4u*i,stubAddress=uint64_t(stubs)+8u*i;
                    if(nidAddress>UINT32_MAX||stubAddress>UINT32_MAX||
                        !staged.read32(uint32_t(nidAddress),nid)||
                        !staged.canAccessRamRange(uint32_t(stubAddress),8)) {
                        error="Invalid PRX import addresses.";return false;
                    }
                    candidate.imports.push_back({name,nid,uint32_t(stubAddress)});
                }
                current+=uint32_t(words)*4u;
            }
        }
    }
    bus=std::move(staged);image=std::move(candidate);error.clear();return true;
}
