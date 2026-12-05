#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

inline bool storylandDecodePedestrianGroups(const std::vector<uint8_t>& data,bool vcs,
    std::vector<std::array<uint32_t,16>>& result,std::string& error) {
    result.clear();error.clear();
    const auto word=[&](size_t offset)->uint32_t {
        return uint32_t(data[offset])|uint32_t(data[offset+1])<<8|
            uint32_t(data[offset+2])<<16|uint32_t(data[offset+3])<<24;
    };
    if(data.size()<(vcs?0xBCu:0xB8u)) {error="Truncated pedestrian group header.";return false;}
    const size_t count=vcs?71:37;
    const uint32_t table=word(vcs?0xB8:0xB4),models=word(0x3C),modelCount=word(0x38);
    if(!table||uint64_t(table)+count*16u*4u>data.size()||!models||models>=data.size()) {
        error="Invalid pedestrian group table.";return false;
    }
    std::vector<std::array<uint32_t,16>> groups(count);
    for(size_t group=0;group<groups.size();++group)for(size_t slot=0;slot<16;++slot) {
        const uint32_t id=word(size_t(table)+(group*16+slot)*4);
        if(id>=modelCount||uint64_t(models)+uint64_t(id)*4+4>data.size()) {
            error="Invalid pedestrian group model index.";return false;
        }
        const uint32_t model=word(size_t(models)+size_t(id)*4);
        if(!model||uint64_t(model)+0x38>data.size()||data[size_t(model)+0x10]!=7) {
            error="Pedestrian group references a non-pedestrian model.";return false;
        }
        groups[group][slot]=id;
    }
    result=std::move(groups);return true;
}

inline bool storylandDecodeLcsPedestrianGroups(const std::vector<uint8_t>& data,
    std::vector<std::array<uint32_t,16>>& result,std::string& error) {
    return storylandDecodePedestrianGroups(data,false,result,error);
}

