#pragma once

#include <cstdint>

// EE COP0 status, exception, Config, Count and Compare registers. TLB, cache
// and performance-counter registers remain unsupported. Count advances only
// when the caller supplies EE clock cycles; instructions are not a clock.
// Register layout and access: EE Core User's Manual, section 3.2.
// https://docs.alexrp.com/mips/ee.pdf
struct StorylandPs2Cop0Registers {
    uint32_t& status;
    uint32_t& cause;
    uint32_t& epc;
    uint32_t& badVAddr;
    uint32_t& errorEpc;
    uint32_t& config;
    uint32_t& count;
    uint32_t& compare;
};

enum class StorylandPs2Cop0Action {
    Completed,
    WriteGpr,
    Return,
    Unusable,
    DelaySlot,
    Unsupported
};

struct StorylandPs2Cop0Result {
    StorylandPs2Cop0Action action = StorylandPs2Cop0Action::Unsupported;
    unsigned gpr = 0;
    uint64_t value = 0;
};

inline bool storylandPs2Cop0Usable(uint32_t status) {
    constexpr uint32_t exceptionLevel=0x2u,errorLevel=0x4u,cop0Enable=0x10000000u;
    const bool kernel=(status&(exceptionLevel|errorLevel))!=0||(status&0x18u)==0;
    return kernel||(status&cop0Enable)!=0;
}

inline StorylandPs2Cop0Result storylandPs2ExecuteCop0(StorylandPs2Cop0Registers registers,
    uint32_t instruction,uint64_t sourceGpr,bool inDelaySlot) {
    if((instruction>>26)!=0x10u)return {};
    // EE EI/DI do not raise a coprocessor-unusable exception. Outside
    // kernel mode, EDI permits them; otherwise they leave EIE unchanged.
    if(instruction==0x42000038u||instruction==0x42000039u) {
        const bool privileged=(registers.status&0x20006u)!=0||(registers.status&0x18u)==0;
        if(privileged) {
            if(instruction==0x42000038u)registers.status|=0x10000u;
            else registers.status&=~0x10000u;
        }
        return {StorylandPs2Cop0Action::Completed};
    }
    if(!storylandPs2Cop0Usable(registers.status))return {StorylandPs2Cop0Action::Unusable};

    if(instruction==0x42000018u) {
        if(inDelaySlot)return {StorylandPs2Cop0Action::DelaySlot};
        const bool errorLevel=(registers.status&0x4u)!=0;
        const uint32_t target=errorLevel?registers.errorEpc:registers.epc;
        registers.status&=~(errorLevel?0x4u:0x2u);
        return {StorylandPs2Cop0Action::Return,0,target};
    }

    const unsigned operation=(instruction>>21)&31u;
    const unsigned gpr=(instruction>>16)&31u;
    const unsigned reg=(instruction>>11)&31u;
    if((instruction&0x7ffu)!=0)return {};
    if(operation==0) {
        uint32_t value=0;
        switch(reg) {
        case 8:value=registers.badVAddr;break;
        case 9:value=registers.count;break;
        case 11:value=registers.compare;break;
        case 12:value=registers.status;break;
        case 13:value=registers.cause;break;
        case 14:value=registers.epc;break;
        case 15:value=0x00002e20u;break;
        case 16:value=registers.config;break;
        case 30:value=registers.errorEpc;break;
        default:return {};
        }
        return {StorylandPs2Cop0Action::WriteGpr,gpr,uint64_t(int64_t(int32_t(value)))};
    }
    if(operation==4) {
        const uint32_t value=uint32_t(sourceGpr);
        switch(reg) {
        case 9:registers.count=value;break;
        case 11:registers.compare=value;registers.cause&=~0x8000u;break;
        case 12: {
            // EIE is changed by EI/DI, not MTC0. Preserve it and reserved bits.
            constexpr uint32_t writable=0xf0c69c1fu;
            registers.status=(registers.status&~writable)|(value&writable);
            break;
        }
        case 14:registers.epc=value;break;
        case 16: {
            constexpr uint32_t writable=0x00073007u;
            registers.config=(registers.config&~writable)|(value&writable);
            break;
        }
        case 30:registers.errorEpc=value;break;
        default:return {};
        }
        return {StorylandPs2Cop0Action::Completed};
    }
    return {};
}
