#pragma once

#include "storyland_ps2_iop.h"
#include "storyland_ps2_debugger.h"

#include <cstdio>
#include <deque>
#include <map>

struct StorylandPs2IopTraceEntry {
    std::uint32_t pc=0, instruction=0, nextPc=0;
    std::uint64_t instructionCount=0;
    bool fetched=false;
    StorylandPs2Iop::Result result=StorylandPs2Iop::Result::Executed;
};

class StorylandPs2IopDebugger {
public:
    static constexpr std::size_t MaximumTraceEntries=2048;
    enum class Result { Executed, Exception, Paused, Fault };
    std::map<std::uint32_t,bool> breakpoints;
    std::deque<StorylandPs2IopTraceEntry> trace;
    bool paused=false;
    bool recordTrace=false;
    bool sendTraceToLog=false;

    void reset() { paused=stepPending_=skipOnce_=false; stopPc_=skipPc_=0; trace.clear(); }
    void pause(std::uint32_t pc) { paused=true;stopPc_=pc;stepPending_=skipOnce_=false; }
    void resume() { skipOnce_=paused;skipPc_=stopPc_;paused=stepPending_=false; }
    void requestStep() { paused=true;stepPending_=true;skipOnce_=false; }

    Result runInstruction(StorylandPs2Iop& cpu, StorylandPs2IopBus& bus) {
        const auto address=cpu.state().pc;
        if(paused&&!stepPending_)return Result::Paused;
        const bool stepping=paused&&stepPending_;
        if(!paused) {
            const bool skip=skipOnce_&&address==skipPc_;
            skipOnce_=false;
            const auto found=breakpoints.find(address);
            if(!skip&&found!=breakpoints.end()&&found->second) {
                paused=true;stopPc_=address;return Result::Paused;
            }
        }
        std::uint32_t word=0;
        const bool fetched=(address&3u)==0&&bus.read32(address,word);
        const auto count=cpu.state().instructions;
        const auto result=cpu.step(bus);
        if(recordTrace) {
            if(trace.size()>=MaximumTraceEntries)trace.pop_front();
            trace.push_back({address,word,cpu.state().pc,count,fetched,result});
        }
        if(sendTraceToLog) {
            char line[160];
            if(fetched)std::snprintf(line,sizeof(line),"%08X  %08X  %s",address,word,
                result==StorylandPs2Iop::Result::UnsupportedInstruction?"[unsupported]":
                (word==0x42000010u?"rfe":storylandPs2InstructionText(address,word).c_str()));
            else std::snprintf(line,sizeof(line),"%08X  [instruction fetch unavailable]",address);
            storylandDebugLog().add(StorylandLogLevel::Info,"PS2 IOP",line);
        }
        stepPending_=false;
        if(result==StorylandPs2Iop::Result::UnsupportedInstruction || result==StorylandPs2Iop::Result::UnsupportedDevice) {
            paused=true;stopPc_=address;return Result::Fault;
        }
        if(stepping)stopPc_=cpu.state().pc;
        return result==StorylandPs2Iop::Result::Exception?Result::Exception:Result::Executed;
    }
private:
    bool stepPending_=false,skipOnce_=false;
    std::uint32_t stopPc_=0,skipPc_=0;
};
