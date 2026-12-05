#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include <array>
#include <cstdint>
#include <string>

// VBlank subinterrupts use the display's VBlank counter; this does not model
// the hardware interrupt controller or cycle-exact interrupt latency. Multiple
// edges while delivery is masked are coalesced into one pending notification.
class StorylandPspSubinterrupts {
public:
    enum class Result { Unhandled, Completed, Failed };
    enum class InterruptResult { None, Started, Completed, Failed };
    static constexpr std::uint32_t InterruptReturnAddress=0x01000050u;
    static_assert(InterruptReturnAddress!=0x01000000u && InterruptReturnAddress!=0x01000010u &&
                  InterruptReturnAddress!=0x01000020u && InterruptReturnAddress!=0x01000030u &&
                  InterruptReturnAddress!=0x01000040u, "PSP interrupt return addresses overlap");

    void reset() { *this=StorylandPspSubinterrupts{}; }
    bool inInterrupt() const { return interruptActive_; }
    bool hasEnabledHandler() const {
        for(const auto& handler:handlers_)if(handler.registered && handler.enabled)return true;
        return false;
    }

    Result call(const StorylandPspImport& imported,StorylandPspCpu& cpu,
                const StorylandPspBus& bus,std::string& error) {
        if(imported.library!="InterruptManager")return Result::Unhandled;
        const auto nid=imported.nid;
        if(nid!=0xca04a2b9u && nid!=0xd61e6961u && nid!=0xfb8e22ecu && nid!=0x8a389411u)
            return Result::Unhandled;
        const auto irq=cpu.gpr[4], number=cpu.gpr[5];
        if(irq!=30 || number>=handlers_.size()) {
            error="Unsupported PSP interrupt or subinterrupt number.";return Result::Failed;
        }
        auto& handler=handlers_[number];
        const auto bit=std::uint16_t(1u<<number);
        if(nid==0xca04a2b9u) {
            const auto address=cpu.gpr[6];
            if(handler.registered || (address&3u) || !bus.canAccessRamRange(address,4)) {
                error="Invalid or already registered PSP subinterrupt handler.";return Result::Failed;
            }
            handler={address,cpu.gpr[7],cpu.gpr[28],true,false};
        } else {
            if(!handler.registered) {
                error="PSP subinterrupt handler is not registered.";return Result::Failed;
            }
            if(nid==0xd61e6961u) {handler=Handler{};pending_&=std::uint16_t(~bit);}
            else if(nid==0xfb8e22ecu) handler.enabled=true;
            else {handler.enabled=false;pending_&=std::uint16_t(~bit);}
        }
        cpu.returnFromHostFunction(0);error.clear();return Result::Completed;
    }

    void observeVblank(std::uint32_t count) {
        if(count==observedVblank_)return;
        observedVblank_=count;
        for(unsigned index=0;index<handlers_.size();++index)
            if(handlers_[index].registered && handlers_[index].enabled)
                pending_|=std::uint16_t(1u<<index);
    }

    InterruptResult dispatchInterrupt(StorylandPspCpu& cpu,const StorylandPspBus& bus,
        std::uint32_t thread,bool& interruptsEnabled,bool anotherCallbackActive,std::string& error) {
        if(!pending_ || interruptActive_ || !interruptsEnabled || anotherCallbackActive)
            return InterruptResult::None;
        unsigned number=0;
        while((pending_&(1u<<number))==0)++number;
        const auto handler=handlers_[number];
        if(!thread || !handler.registered || !handler.enabled ||
           (handler.address&3u) || !bus.canAccessRamRange(handler.address,4)) {
            error="Invalid PSP VBlank subinterrupt dispatch state.";return InterruptResult::Failed;
        }
        pending_&=std::uint16_t(~(1u<<number));
        savedCpu_=cpu;savedInterruptsEnabled_=interruptsEnabled;interruptThread_=thread;
        interruptActive_=true;interruptsEnabled=false;
        cpu.gpr[31]=handler.address;cpu.returnFromHostFunction(cpu.gpr[2]);
        cpu.gpr[4]=number;cpu.gpr[5]=handler.argument;cpu.gpr[25]=handler.address;
        cpu.gpr[28]=handler.gp;cpu.gpr[31]=InterruptReturnAddress;
        error.clear();return InterruptResult::Started;
    }

    InterruptResult returned(StorylandPspCpu& cpu,std::uint32_t thread,
                             bool& interruptsEnabled,std::string& error) {
        if(cpu.pc!=InterruptReturnAddress)return InterruptResult::None;
        if(!interruptActive_ || thread!=interruptThread_) {
            error="PSP VBlank subinterrupt returned on an unexpected thread.";return InterruptResult::Failed;
        }
        savedCpu_.instructions=cpu.instructions;cpu=savedCpu_;
        interruptsEnabled=savedInterruptsEnabled_;interruptActive_=false;interruptThread_=0;
        error.clear();return InterruptResult::Completed;
    }
private:
    struct Handler {
        std::uint32_t address=0,argument=0,gp=0;
        bool registered=false,enabled=false;
    };
    std::array<Handler,16> handlers_{};
    std::uint16_t pending_=0;
    std::uint32_t observedVblank_=0,interruptThread_=0;
    bool interruptActive_=false,savedInterruptsEnabled_=false;
    StorylandPspCpu savedCpu_{};
};
