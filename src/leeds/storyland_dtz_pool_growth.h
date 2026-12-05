#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <set>
#include <string>
#include <vector>

struct StorylandDtzPoolGrowth {
    uint32_t entityOffset=0;
    uint32_t poolIndex=0;
    uint32_t nodePointerOffset=0;
};

// This is a byte-level pool growth primitive. It does not create the native
// sector membership needed for a usable world object. A caller must allocate
// and attach the appropriate native sector nodes before saving the result.
inline bool storylandGrowDtzWorldPool(std::vector<uint8_t>& data,bool vcs,uint32_t poolHeader,uint32_t sourceIndex,
    StorylandDtzPoolGrowth& result,std::string& error) {
    const auto fail=[&](const char* message) {error=message;return false;};
    const auto fits=[&](uint64_t offset,uint64_t size) {return offset<=data.size()&&size<=data.size()-offset;};
    const auto read=[&](size_t offset) {
        return uint32_t(data[offset])|(uint32_t(data[offset+1])<<8)|
            (uint32_t(data[offset+2])<<16)|(uint32_t(data[offset+3])<<24);
    };
    if(!fits(0,0x40)||read(0)!=0x47544147u||read(8)!=data.size())
        return fail("Invalid GTAG image header.");
    const uint32_t dataEnd=read(0x0c),relocations=read(0x10),relocationCount=read(0x14);
    if(dataEnd<0x40||relocations<dataEnd||(relocations-dataEnd)%4||read(0x18)!=dataEnd||
        uint64_t(relocations)+uint64_t(relocationCount)*4!=data.size())
        return fail("Unsupported GTAG relocation table layout.");
    if(poolHeader!=0x24u&&poolHeader!=0x2cu)return fail("Unsupported world pool.");
    const bool dummy=poolHeader==0x2cu;
    const uint32_t pool=read(poolHeader);
    if(!fits(pool,16))return fail("World pool header is unavailable.");
    const uint32_t rows=read(pool),flags=read(pool+4),count=read(pool+8);
    if(!count||count>=200000||sourceIndex>=count||!fits(rows,uint64_t(count)*96)||
        !fits(flags,count)||uint64_t(rows)+uint64_t(count)*96>dataEnd||uint64_t(flags)+count>dataEnd||
        (data[flags+sourceIndex]&0x80))return fail("Dummy pool or source slot is invalid.");
    const uint32_t nodeOffset=vcs?0x44u:0x4cu;
    const uint64_t newRows64=(uint64_t(dataEnd)+15u)&~uint64_t(15u);
    const uint64_t newFlags64=(newRows64+uint64_t(count+1)*96u+15u)&~uint64_t(15u);
    const uint64_t newDataEnd64=(newFlags64+count+1u+3u)&~uint64_t(3u);
    const uint64_t newLocalBytes=uint64_t(relocations-dataEnd)+4u;
    const uint64_t newRelocations64=newDataEnd64+newLocalBytes;
    const uint64_t newLength64=newRelocations64+uint64_t(relocationCount+1u)*4u;
    if(newLength64>std::numeric_limits<uint32_t>::max())return fail("Expanded GTAG exceeds the 32-bit format.");
    const uint32_t newRows=uint32_t(newRows64),newFlags=uint32_t(newFlags64);
    const uint32_t newDataEnd=uint32_t(newDataEnd64),newRelocations=uint32_t(newRelocations64);
    const uint32_t rowEnd=rows+count*96u;
    std::vector<uint32_t> local,global;
    local.reserve((relocations-dataEnd)/4u+1u);
    global.reserve(size_t(relocationCount)+1u);
    std::set<uint32_t> globalFields;
    for(uint32_t offset=dataEnd;offset<relocations;offset+=4) {
        const auto field=read(offset);
        if(field>=dataEnd||!fits(field,4))return fail("Invalid GTAG class fixup field.");
        local.push_back(field);
    }
    for(uint32_t index=0;index<relocationCount;++index) {
        const uint32_t field=read(size_t(relocations)+size_t(index)*4);
        if(!fits(field,4)||field>=relocations||!globalFields.insert(field).second)
            return fail("Invalid or duplicate GTAG pointer relocation.");
        global.push_back(field);
    }
    if(!globalFields.count(pool)||!globalFields.count(pool+4))return fail("Pool pointers are not relocatable.");
    for(uint32_t offset=dataEnd;offset<relocations;offset+=4)
        if(!globalFields.count(offset))return fail("GTAG class table is missing a relocation.");
    const uint32_t source=rows+sourceIndex*96u;
    if(std::count(local.begin(),local.end(),source+0x5cu)!=1||
        (dummy&&!globalFields.count(source+nodeOffset)))
        return fail("World source lacks expected class or sector-node fixups.");
    for(uint32_t field:local)
        if(field>=source&&field<source+96u&&field!=source+0x5cu)
            return fail("Dummy source contains an unsupported class fixup.");
    for(uint32_t field:global)
        if(field>=source&&field<source+96u&&(!dummy||field!=source+nodeOffset))
            return fail("World source contains an unsupported pointer field.");
    std::vector<uint8_t> output(size_t(newLength64),0);
    std::copy(data.begin(),data.begin()+dataEnd,output.begin());
    std::copy(data.begin()+rows,data.begin()+rowEnd,output.begin()+newRows);
    std::copy(data.begin()+source,data.begin()+source+96u,output.begin()+newRows+count*96u);
    std::copy(data.begin()+flags,data.begin()+flags+count,output.begin()+newFlags);
    output[newFlags+count]=1; // An occupied CPool slot with generation 1.
    const auto write=[&](size_t offset,uint32_t value) {
        for(unsigned byte=0;byte<4;++byte)output[offset+byte]=uint8_t(value>>(byte*8));
    };
    const auto remap=[&](uint32_t value) {
        if(value>=flags&&uint64_t(value)<uint64_t(flags)+count)return newFlags+(value-flags);
        if(value>=rows&&value<rowEnd)return newRows+(value-rows);
        return value;
    };
    for(size_t index=0;index<local.size();++index)
        write(size_t(newDataEnd)+index*4,remap(local[index]));
    const uint32_t newEntity=newRows+count*96u;
    write(size_t(newDataEnd)+local.size()*4u,newEntity+0x5cu);
    for(size_t index=0;index<global.size();++index) {
        const uint32_t oldField=global[index];
        uint32_t newField=oldField;
        if(oldField>=dataEnd&&oldField<relocations)newField=newDataEnd+(oldField-dataEnd);
        else if(oldField>=rows&&oldField<rowEnd)newField=newRows+(oldField-rows);
        if(oldField<dataEnd)write(newField,remap(read(oldField)));
        write(size_t(newRelocations)+index*4,newField);
    }
    // A duplicate must not share the original object's EntryInfoNode chain.
    // The sector insertion stage assigns and registers its own pointer.
    if(dummy)write(newEntity+nodeOffset,0);
    write(size_t(newRelocations)+global.size()*4u,newDataEnd+uint32_t(local.size()*4u));
    write(pool,newRows);write(pool+4,newFlags);write(pool+8,count+1u);
    write(8,uint32_t(newLength64));write(0x0c,newDataEnd);write(0x10,newRelocations);
    write(0x14,relocationCount+1u);write(0x18,newDataEnd);
    data.swap(output);
    result={newEntity,count,dummy?newEntity+nodeOffset:UINT32_MAX};error.clear();return true;
}

inline bool storylandGrowDtzDummyPool(std::vector<uint8_t>& data,bool vcs,uint32_t sourceIndex,
    StorylandDtzPoolGrowth& result,std::string& error) {
    return storylandGrowDtzWorldPool(data,vcs,0x2cu,sourceIndex,result,error);
}
