#pragma once

#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include <cstdint>
#include <limits>
#include <string>

// Records modeled idle-timer refreshes in the interpreter's virtual cycles.
// Host and PSP automatic display-off/suspend behavior are not implemented.
class StorylandPspPowerTick {
public:
    enum class Result { Unhandled, Completed, Failed };
    void reset() { *this=StorylandPspPowerTick{}; }
    std::uint64_t lastSuspendTick() const { return suspendCycle_; }
    std::uint64_t lastDisplayTick() const { return displayCycle_; }
    bool hasSuspendTick() const { return hasSuspend_; }
    bool hasDisplayTick() const { return hasDisplay_; }
    std::uint32_t powerLockDepth() const { return powerLockDepth_; }
    Result call(const StorylandPspImport& imported,StorylandPspCpu& cpu,
                std::uint64_t virtualCycles,std::string& error) {
        if(imported.library!="sceSuspendForUser")
            return Result::Unhandled;
        if(imported.nid==0xeadb1bd7u || imported.nid==0x3aee7261u) {
            if(cpu.gpr[4]!=0) {
                error="Unsupported PSP power lock type.";return Result::Failed;
            }
            if(imported.nid==0xeadb1bd7u) {
                if(powerLockDepth_==std::numeric_limits<std::uint32_t>::max()) {
                    error="PSP power lock nesting limit is not implemented.";return Result::Failed;
                }
                ++powerLockDepth_;
            } else {
                if(!powerLockDepth_) {
                    error="Unmatched PSP power unlock is not implemented.";return Result::Failed;
                }
                --powerLockDepth_;
            }
            cpu.returnFromHostFunction(0);error.clear();return Result::Completed;
        }
        if(imported.nid!=0x090ccb3fu) return Result::Unhandled;
        const auto type=cpu.gpr[4];
        if(type!=0 && type!=1 && type!=6) {
            error="Unsupported PSP power tick type.";return Result::Failed;
        }
        if(type==0 || type==1) {suspendCycle_=virtualCycles;hasSuspend_=true;}
        if(type==0 || type==6) {displayCycle_=virtualCycles;hasDisplay_=true;}
        cpu.returnFromHostFunction(0);error.clear();return Result::Completed;
    }
private:
    std::uint64_t suspendCycle_=0,displayCycle_=0;
    std::uint32_t powerLockDepth_=0;
    bool hasSuspend_=false,hasDisplay_=false;
};
