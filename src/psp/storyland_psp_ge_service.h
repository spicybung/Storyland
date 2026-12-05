#pragma once

#include "storyland_psp_ge.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <string>

// Bounded GE queue and interrupt callbacks. Timing is cooperative, not cycle exact.
// SIGNAL CONTINUE currently waits for its handler like SIGNAL SUSPEND.
class StorylandPspGeService {
public:
    enum class Result { Unhandled, Completed, Failed };
    enum class InterruptResult { None, Started, Completed, Failed };
    static constexpr std::uint32_t InterruptReturnAddress=0x01000040u;
    bool inInterrupt() const {return interruptActive_;}
    std::uint32_t currentListPc() const {return active_ ? ge_.pc() : 0;}
    bool hasRunnableWork() const {
        return !queue_.empty() && !pending_ && (!active_ || entries_[queue_.front()].state != 3);
    }
    void reset() { *this=StorylandPspGeService{}; }

    bool advance(StorylandPspBus& bus,unsigned budget,std::string& error,bool interruptsEnabled=true) {
        while(budget && !queue_.empty()) {
            if(pending_) {
                if(interruptsEnabled && !interruptActive_ && pendingFunction()==0)completeInterrupt();
                else {error.clear();return true;}
                continue;
            }
            auto& entry=entries_[queue_.front()];
            if(!active_) {
                if(!ge_.begin(entry.address,entry.stall,error))return false;
                active_=true;
            }
            // Running one command at a time keeps the requested budget exact.
            const auto result=ge_.run(bus,1,error);--budget;
            if(result==StorylandPspGe::Result::Failed)return false;
            if(result==StorylandPspGe::Result::Stalled){entry.state=3;return true;}
            if(result==StorylandPspGe::Result::Finished || result==StorylandPspGe::Result::Signal) {
                pending_=true;pendingFinish_=result==StorylandPspGe::Result::Finished;
                pendingArgument_=(pendingFinish_?ge_.finishValue():ge_.signalValue())&0xffffu;
                pendingBehavior_=pendingFinish_?0u:(ge_.signalValue()>>16)&255u;
                pendingPc_=ge_.pc();entry.state=2;
                if(interruptsEnabled && pendingFunction()==0)completeInterrupt();
                else return true;
            } else entry.state=2;
        }
        error.clear();return true;
    }

    InterruptResult returned(StorylandPspCpu& cpu,std::uint32_t thread,bool& interruptsEnabled,std::string& error) {
        if(cpu.pc!=InterruptReturnAddress)return InterruptResult::None;
        if(!interruptActive_ || thread!=interruptThread_) {
            error="PSP GE interrupt returned on an unexpected thread.";return InterruptResult::Failed;
        }
        savedCpu_.instructions=cpu.instructions;cpu=savedCpu_;
        interruptsEnabled=savedInterruptsEnabled_;interruptActive_=false;interruptThread_=0;
        completeInterrupt();error.clear();return InterruptResult::Completed;
    }

    InterruptResult dispatchInterrupt(StorylandPspCpu& cpu,const StorylandPspBus& bus,
        std::uint32_t thread,bool& interruptsEnabled,bool anotherCallbackActive,
        std::uint32_t sdkVersion,std::string& error) {
        if(!pending_ || interruptActive_ || !interruptsEnabled || anotherCallbackActive)return InterruptResult::None;
        const auto function=pendingFunction();
        if(!function){completeInterrupt();error.clear();return InterruptResult::Completed;}
        if(!thread || (function&3u) || !bus.canAccessRamRange(function,4)) {
            error="Invalid PSP GE interrupt handler.";return InterruptResult::Failed;
        }
        const auto callbackId=entries_[queue_.front()].callback;
        const auto callback=callbacks_[callbackId];
        if(pendingFinish_)entries_[queue_.front()].state=0;
        else if(pendingBehavior_==1 && sdkVersion<=0x02000010u)entries_[queue_.front()].state=4;
        savedCpu_=cpu;interruptThread_=thread;interruptActive_=true;
        savedInterruptsEnabled_=interruptsEnabled;interruptsEnabled=false;
        cpu.gpr[31]=function;cpu.returnFromHostFunction(cpu.gpr[2]);cpu.gpr[4]=pendingArgument_;
        cpu.gpr[5]=pendingFinish_?callback.finishArg:callback.signalArg;
        cpu.gpr[6]=sdkVersion>0x02000010u?pendingPc_:0;
        cpu.gpr[25]=function;cpu.gpr[28]=callback.gp;cpu.gpr[31]=InterruptReturnAddress;
        error.clear();return InterruptResult::Started;
    }

    Result call(const StorylandPspImport& imported,StorylandPspCpu& cpu,
                StorylandPspBus& bus,std::string& error) {
        if(imported.library!="sceGe_user")return Result::Unhandled;
        switch(imported.nid) {
        case 0x1f6752ad: cpu.gpr[2]=StorylandPspBus::VramSize;break;
        case 0xe47e40e4: cpu.gpr[2]=StorylandPspBus::VramBase;break;
        case 0xb77905ea: {
            const auto previous=bus.geEdramTranslation();
            cpu.gpr[2]=bus.setGeEdramTranslation(cpu.gpr[4]) ? previous : 0x800001feu;
            break;
        }
        case 0xab49e76a: {
            if(cpu.gpr[7]!=0) {
                const auto address=cpu.gpr[7];
                std::uint32_t size=0,context=0,stackCount=0,stack=0;
                if((address&3u) || !bus.canAccessRamRange(address,16) ||
                   !bus.read32(address,size) || !bus.read32(address+4,context) ||
                   !bus.read32(address+8,stackCount) || !bus.read32(address+12,stack)) {
                    error="Invalid PSP GE list argument structure.";return Result::Failed;
                }
                if(size!=16) {error="Unsupported PSP GE list argument size.";return Result::Failed;}
                if(context || stackCount || stack) {
                    error="PSP GE list context and signal-call stacks are not implemented.";return Result::Failed;
                }
            }
            if(cpu.gpr[6]!=0xffffffffu && (cpu.gpr[6]>=callbacks_.size() || !callbacks_[cpu.gpr[6]].used)) {
                error="Invalid PSP GE list callback ID.";return Result::Failed;
            }
            if((cpu.gpr[4]&15u) || (cpu.gpr[5]&3u)) {
                error="Unaligned PSP GE list or stall address.";return Result::Failed;
            }
            unsigned slot=64;
            for(unsigned i=0;i<64;++i)if((!entries_[i].used || entries_[i].state==0) &&
                std::find(queue_.begin(),queue_.end(),i)==queue_.end()){slot=i;break;}
            if(slot==64) {cpu.gpr[2]=0x80000022u;break;}
            entries_[slot]={cpu.gpr[4],cpu.gpr[5],1,cpu.gpr[6],true};queue_.push_back(slot);cpu.gpr[2]=slot;break;
        }
        case 0xe0d68148: {
            const auto id=cpu.gpr[4];
            if(id>=64 || !entries_[id].used || entries_[id].state==0 || (cpu.gpr[5]&3u)) {
                error="Invalid PSP GE list or stall address.";return Result::Failed;
            }
            entries_[id].stall=cpu.gpr[5];
            if(active_ && !queue_.empty() && queue_.front()==id && (entries_[id].state==2 || entries_[id].state==3)){ge_.setStall(cpu.gpr[5]);entries_[id].state=2;}
            cpu.gpr[2]=0;break;
        }
        case 0x03444eb4: {
            const auto id=cpu.gpr[4],mode=cpu.gpr[5];
            if(id>=64 || !entries_[id].used || mode>1){error="Invalid PSP GE list sync.";return Result::Failed;}
            if(!mode && entries_[id].state!=0){error="Blocking PSP GE list sync is not implemented.";return Result::Failed;}
            cpu.gpr[2]=entries_[id].state;break;
        }
        case 0xb287bd61: {
            const auto mode=cpu.gpr[4];
            if(mode>1){error="Invalid PSP GE draw sync.";return Result::Failed;}
            if(!mode && !queue_.empty()){error="Blocking PSP GE draw sync is not implemented.";return Result::Failed;}
            cpu.gpr[2]=queue_.empty()?0:entries_[queue_.front()].state;break;
        }
        case 0xa4fc06a4: {
            const auto address=cpu.gpr[4];
            if((address&3u) || !bus.canAccessRamRange(address,16)) {
                error="Invalid PSP GE callback structure.";return Result::Failed;
            }
            Callback callback;
            if(!bus.read32(address,callback.signal) || !bus.read32(address+4,callback.signalArg) ||
               !bus.read32(address+8,callback.finish) || !bus.read32(address+12,callback.finishArg)) {
                error="Cannot read PSP GE callback structure.";return Result::Failed;
            }
            if((callback.signal && ((callback.signal&3u)||!bus.canAccessRamRange(callback.signal,4))) ||
               (callback.finish && ((callback.finish&3u)||!bus.canAccessRamRange(callback.finish,4)))) {
                error="Invalid PSP GE callback handler.";return Result::Failed;
            }
            unsigned id=0;while(id<callbacks_.size() && callbacks_[id].used)++id;
            if(id==callbacks_.size()){cpu.gpr[2]=0x80000022u;break;}
            callback.gp=cpu.gpr[28];callback.used=true;callbacks_[id]=callback;cpu.gpr[2]=id;break;
        }
        case 0x05db22ce:
            if(cpu.gpr[4]>=callbacks_.size()){cpu.gpr[2]=0x80000100u;break;}
            callbacks_[cpu.gpr[4]]=Callback{};cpu.gpr[2]=0;break;
        default:return Result::Unhandled;
        }
        cpu.returnFromHostFunction(cpu.gpr[2]);
        error.clear();return Result::Completed;
    }
private:
    struct Entry {std::uint32_t address=0,stall=0,state=0,callback=0xffffffffu;bool used=false;};
    struct Callback {std::uint32_t signal=0,signalArg=0,finish=0,finishArg=0,gp=0;bool used=false;};
    std::uint32_t pendingFunction() const {
        if(!pending_ || queue_.empty())return 0;
        const auto id=entries_[queue_.front()].callback;
        if(id>=callbacks_.size() || !callbacks_[id].used)return 0;
        return pendingFinish_?callbacks_[id].finish:callbacks_[id].signal;
    }
    void completeInterrupt() {
        if(!pending_)return;
        if(!queue_.empty()) {
            if(pendingFinish_) {entries_[queue_.front()].state=0;queue_.pop_front();active_=false;}
            else entries_[queue_.front()].state=2;
        }
        pending_=false;
    }
    StorylandPspGe ge_;
    std::array<Entry,64> entries_{};
    std::array<Callback,16> callbacks_{};
    StorylandPspCpu savedCpu_;
    std::uint32_t interruptThread_=0,pendingArgument_=0,pendingPc_=0,pendingBehavior_=0;
    bool pending_=false,pendingFinish_=false,interruptActive_=false,savedInterruptsEnabled_=true;
    std::deque<unsigned> queue_;
    bool active_=false;
};
