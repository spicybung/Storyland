#pragma once

#include "storyland_ps2_bus.h"

#include <array>
#include <cstdint>

// Initial R5900 COP1 support: exact register transfers, bitwise sign changes,
// condition-false and conditional branches. EE arithmetic is not IEEE 754;
// unimplemented arithmetic deliberately reports Unsupported.
struct StorylandPs2FpuState {
    static constexpr std::uint32_t Revision=0x00002e30u;
    static constexpr std::uint32_t Condition=0x00800000u;
    std::array<std::uint32_t,32> fpr{};
    std::uint32_t control31=0x01000001u;
    std::uint32_t accumulator=0;
};

enum class StorylandPs2FpuAction {Completed,WriteGpr,Branch,Unsupported};

struct StorylandPs2FpuResult {
    StorylandPs2FpuAction action=StorylandPs2FpuAction::Unsupported;
    std::uint32_t gpr=0;
    std::uint64_t value=0;
    bool taken=false;
    bool likely=false;
};

// Compute only additions whose exact mathematical result is representable by
// an ordinary EE normal number or exact zero. Harder rounding, denormals and
// extended exponent 255 are not silently approximated with the host FPU.
inline bool storylandPs2FpuExactAdd(std::uint32_t a,std::uint32_t b,bool subtract,
    std::uint32_t& result) {
    if(subtract)b^=0x80000000u;
    const unsigned exponentA=(a>>23)&255u,exponentB=(b>>23)&255u;
    if(exponentA==255||exponentB==255)return false;
    if((exponentA==0&&(a&0x7fffffu))||(exponentB==0&&(b&0x7fffffu)))return false;
    if(exponentA==0&&exponentB==0) {
        result=(a&b)&0x80000000u;
        return true;
    }
    if(exponentA==0){result=b;return true;}
    if(exponentB==0){result=a;return true;}
    const unsigned smaller=exponentA<exponentB?exponentA:exponentB;
    const unsigned shiftA=exponentA-smaller,shiftB=exponentB-smaller;
    if(shiftA>38||shiftB>38)return false;
    const std::uint64_t magnitudeA=std::uint64_t(0x800000u|(a&0x7fffffu))<<shiftA;
    const std::uint64_t magnitudeB=std::uint64_t(0x800000u|(b&0x7fffffu))<<shiftB;
    const bool signA=(a&0x80000000u)!=0,signB=(b&0x80000000u)!=0;
    std::uint64_t magnitude=0;
    bool negative=false;
    if(signA==signB){magnitude=magnitudeA+magnitudeB;negative=signA;}
    else if(magnitudeA>=magnitudeB){magnitude=magnitudeA-magnitudeB;negative=signA;}
    else {magnitude=magnitudeB-magnitudeA;negative=signB;}
    if(magnitude==0){result=0;return true;}
    unsigned highest=0;
    for(std::uint64_t probe=magnitude;probe>1;probe>>=1)++highest;
    const int exponent=int(smaller)+int(highest)-23;
    if(exponent<1||exponent>254)return false;
    std::uint64_t significand=0;
    if(highest>23) {
        const unsigned shift=highest-23;
        const std::uint64_t discarded=(UINT64_C(1)<<shift)-1;
        if((magnitude&discarded)!=0)return false;
        significand=magnitude>>shift;
    } else significand=magnitude<<(23-highest);
    result=(negative?0x80000000u:0u)|(std::uint32_t(exponent)<<23)|
        (std::uint32_t(significand)&0x7fffffu);
    return true;
}

inline bool storylandPs2FpuExactMultiply(std::uint32_t a,std::uint32_t b,std::uint32_t& result) {
    const unsigned exponentA=(a>>23)&255u,exponentB=(b>>23)&255u;
    if(exponentA==255||exponentB==255)return false;
    if((exponentA==0&&(a&0x7fffffu))||(exponentB==0&&(b&0x7fffffu)))return false;
    const std::uint32_t sign=(a^b)&0x80000000u;
    if(exponentA==0||exponentB==0){result=sign;return true;}
    const std::uint64_t product=std::uint64_t(0x800000u|(a&0x7fffffu))*
        std::uint64_t(0x800000u|(b&0x7fffffu));
    const unsigned highest=(product&(UINT64_C(1)<<47))?47:46;
    const int exponent=int(exponentA)+int(exponentB)+int(highest)-173;
    if(exponent<1||exponent>254)return false;
    const unsigned shift=highest-23;
    if((product&((UINT64_C(1)<<shift)-1))!=0)return false;
    result=sign|(std::uint32_t(exponent)<<23)|(std::uint32_t(product>>shift)&0x7fffffu);
    return true;
}

inline StorylandPs2FpuResult storylandPs2ExecuteCop1(StorylandPs2FpuState& state,
    std::uint32_t instruction,std::uint64_t sourceGpr) {
    StorylandPs2FpuResult result;
    if((instruction>>26)!=0x11u)return result;
    const auto format=(instruction>>21)&31u;
    const auto target=(instruction>>16)&31u;
    const auto source=(instruction>>11)&31u;
    const auto destination=(instruction>>6)&31u;
    const auto function=instruction&63u;
    switch(format) {
    case 0: // MFC1
    case 2: { // CFC1: low/high control-register aliases
        const std::uint32_t value=format==0?state.fpr[source]:
            (source<16?StorylandPs2FpuState::Revision:state.control31);
        result.action=StorylandPs2FpuAction::WriteGpr;
        result.gpr=target;
        result.value=(value&0x80000000u)?(UINT64_C(0xffffffff00000000)|value):value;
        return result;
    }
    case 4: // MTC1
        state.fpr[source]=std::uint32_t(sourceGpr);
        result.action=StorylandPs2FpuAction::Completed;return result;
    case 6: // CTC1: revision register is read-only
        if(source==31)state.control31=std::uint32_t(sourceGpr);
        result.action=StorylandPs2FpuAction::Completed;return result;
    case 8: // BC1F / BC1T and their likely forms
        if(target>3)return result;
        result.action=StorylandPs2FpuAction::Branch;
        result.taken=((state.control31&StorylandPs2FpuState::Condition)!=0)==((target&1u)!=0);
        result.likely=(target&2u)!=0;
        return result;
    case 16: // S format
        switch(function) {
        case 0x00: case 0x01: case 0x18: case 0x19: {
            std::uint32_t value=0;
            if(!storylandPs2FpuExactAdd(state.fpr[source],state.fpr[target],
                function==0x01||function==0x19,value))return result;
            if(function==0x18||function==0x19)state.accumulator=value;
            else state.fpr[destination]=value;
            state.control31&=~0x0000c000u;
            break;
        }
        case 0x02: case 0x1a: {
            std::uint32_t value=0;
            if(!storylandPs2FpuExactMultiply(state.fpr[source],state.fpr[target],value))return result;
            if(function==0x1a)state.accumulator=value;
            else state.fpr[destination]=value;
            state.control31&=~0x0000c000u;
            break;
        }
        case 0x05: // ABS.S
            state.fpr[destination]=state.fpr[source]&0x7fffffffu;
            state.control31&=~0x0000c000u;
            break;
        case 0x06: // MOV.S
            state.fpr[destination]=state.fpr[source];
            break;
        case 0x07: // NEG.S
            state.fpr[destination]=state.fpr[source]^0x80000000u;
            state.control31&=~0x0000c000u;
            break;
        case 0x30: // C.F.S
            state.control31&=~StorylandPs2FpuState::Condition;
            break;
        default:return result;
        }
        result.action=StorylandPs2FpuAction::Completed;return result;
    default:return result;
    }
}

inline bool storylandPs2FpuLoad(StorylandPs2FpuState& state,const StorylandPs2Bus& bus,
    std::uint32_t address,std::uint32_t target) {
    if(target>=state.fpr.size())return false;
    std::uint32_t value=0;
    if(!bus.read32(address,value))return false;
    state.fpr[target]=value;
    return true;
}

inline bool storylandPs2FpuStore(const StorylandPs2FpuState& state,StorylandPs2Bus& bus,
    std::uint32_t address,std::uint32_t source) {
    return source<state.fpr.size()&&bus.write32(address,state.fpr[source]);
}
