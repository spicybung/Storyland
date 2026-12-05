#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

struct StorylandNativeFightMove {
    bool valid=false;
    uint16_t association=0;
    uint8_t group=0,damage=0;
    float minimumSpeed=1,maximumSpeed=1;
    float contactWindowStart=0,contactWindowEnd=1;
    float blendRate=8;
};

inline StorylandNativeFightMove storylandVcsFightMoveEntry(const std::vector<uint8_t>& bytes,
    int32_t weapon,uint32_t entry) {
    if(weapon<0||weapon>=64)return {};
    const auto valid=[&](uint64_t offset,uint64_t length) {
        return offset<=bytes.size()&&length<=bytes.size()-offset;
    };
    const auto word=[&](uint64_t offset) {
        uint32_t value=0;
        if(valid(offset,4))for(unsigned i=0;i<4;++i)value|=uint32_t(bytes[offset+i])<<(i*8);
        return value;
    };
    const uint64_t manager=word(0xE4);
    if(!manager||!valid(manager,16))return {};
    const uint64_t table=word(manager+8);
    const uint32_t count=word(manager+12);
    if(!table||entry>=count||!valid(table+uint64_t(entry)*64,64))return {};
    const uint64_t record=table+uint64_t(entry)*64;
    const uint64_t rows=word(record+0x20);
    const uint8_t rowCount=bytes[record+0x30];
    if(!rows||!rowCount||!valid(rows,uint64_t(rowCount)*32))return {};
    uint64_t selected=rows;
    for(unsigned i=0;i<rowCount;++i) {
        const uint64_t row=rows+uint64_t(i)*32;
        if(!(bytes[row+8+unsigned(weapon)/8]&(1u<<(unsigned(weapon)%8))))continue;
        selected=row;
        break;
    }
    const uint64_t descriptor=word(selected);
    if(!bytes[selected+0x17]||!descriptor||!valid(descriptor,8))return {};
    const uint8_t minimumSpeed=bytes[descriptor+3],maximumSpeed=bytes[descriptor+4];
    const uint8_t contactStart=bytes[descriptor+5],contactEnd=bytes[descriptor+6];
    if(!minimumSpeed||maximumSpeed<minimumSpeed||contactStart>contactEnd||contactEnd>100)return {};
    StorylandNativeFightMove result;
    result.valid=true;
    result.association=uint16_t(bytes[descriptor])|(uint16_t(bytes[descriptor+1])<<8);
    result.group=bytes[descriptor+2];
    result.damage=bytes[selected+0x14];
    result.minimumSpeed=float(minimumSpeed)/127.0f;
    result.maximumSpeed=float(maximumSpeed)/127.0f;
    result.contactWindowStart=float(contactStart)/100.0f;
    result.contactWindowEnd=float(contactEnd)/100.0f;
    result.blendRate=float(uint16_t(bytes[record+0x28])|(uint16_t(bytes[record+0x29])<<8));
    return result;
}

inline StorylandNativeFightMove storylandVcsFightMove(const std::vector<uint8_t>& bytes,
    int32_t weapon,uint32_t sequence,bool moving) {
    static constexpr std::array<uint32_t,3> entries{14,17,18};
    const uint32_t entry=moving?16:entries[(sequence?sequence-1:0)%entries.size()];
    return storylandVcsFightMoveEntry(bytes,weapon,entry);
}

struct StorylandMeleeClockStep {bool contact=false,finished=false;};
inline StorylandMeleeClockStep storylandStepMeleeClock(float& elapsed,float duration,float contactTime,
    bool& contactApplied,float seconds) {
    if(!std::isfinite(elapsed)||!std::isfinite(duration)||duration<=0||
        !std::isfinite(contactTime)||!std::isfinite(seconds)||seconds<0)return {false,true};
    elapsed=std::clamp(elapsed+seconds,0.0f,duration);
    const bool contact=!contactApplied&&elapsed>=std::clamp(contactTime,0.0f,duration);
    if(contact)contactApplied=true;
    return {contact,elapsed>=duration};
}

inline bool storylandMeleeForwardContact(float dx,float dy,float dz,float heading,float reach) {
    if(!std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(dz)||!std::isfinite(heading)||
        !std::isfinite(reach)||reach<=0)return false;
    const float angle=heading*.01745329251994329577f;
    const float forward=dx*std::cos(angle)+dy*std::sin(angle);
    return forward>0&&std::hypot(dx,dy,dz)<=reach;
}
