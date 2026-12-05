#pragma once

#include "src/ps2/storyland_ps2_bus.h"
#include "src/ps2/storyland_ps2_ee.h"
#include "src/storyland/storyland_debug_log.h"
#include <cstdint>
#include <cstdio>
#include <deque>
#include <map>
#include <string>

// Disassembly is deliberately limited to instructions understood here. An
// unrecognized encoding is displayed as its exact word, never as a guess.
inline std::string storylandPs2InstructionText(uint32_t pc,uint32_t word) {
    if(word==0)return "nop";
    const unsigned op=word>>26,rs=(word>>21)&31,rt=(word>>16)&31;
    const unsigned rd=(word>>11)&31,shift=(word>>6)&31,fn=word&63;
    const int immediate=int(int16_t(word&0xffff));
    char text[128];
    if(op==0) {
        const char* name=fn==0x20?"add":fn==0x21?"addu":fn==0x22?"sub":
            fn==0x23?"subu":fn==0x24?"and":fn==0x25?"or":
            fn==0x26?"xor":fn==0x27?"nor":fn==0x2a?"slt":fn==0x2b?"sltu":
            fn==0x2d?"daddu":nullptr;
        if(name) {std::snprintf(text,sizeof(text),"%s r%u, r%u, r%u",name,rd,rs,rt);return text;}
        name=fn==0?"sll":fn==2?"srl":fn==3?"sra":nullptr;
        if(name) {std::snprintf(text,sizeof(text),"%s r%u, r%u, %u",name,rd,rt,shift);return text;}
        if(fn==8) {std::snprintf(text,sizeof(text),"jr r%u",rs);return text;}
        if(fn==0x0c) {std::snprintf(text,sizeof(text),"syscall 0x%05X",(word>>6)&0xfffff);return text;}
        if(fn==0x0d) {std::snprintf(text,sizeof(text),"break 0x%05X",(word>>6)&0xfffff);return text;}
        name=fn==0x30?"tge":fn==0x31?"tgeu":fn==0x32?"tlt":
            fn==0x33?"tltu":fn==0x34?"teq":fn==0x36?"tne":nullptr;
        if(name) {std::snprintf(text,sizeof(text),"%s r%u, r%u",name,rs,rt);return text;}
    }
    if(op==1) {
        const char* name=rt==8?"tgei":rt==9?"tgeiu":rt==10?"tlti":
            rt==11?"tltiu":rt==12?"teqi":rt==14?"tnei":nullptr;
        if(name) {std::snprintf(text,sizeof(text),"%s r%u, %d",name,rs,immediate);return text;}
    }
    if(op==0x1c && (fn==0x1a || fn==0x1b) && !(word&0xffc0u)) {
        std::snprintf(text,sizeof(text),"%s r%u, r%u",fn==0x1a?"div1":"divu1",rs,rt);
        return text;
    }
    if(op==0x10) {
        if(word==0x42000001u)return "tlbr";
        if(word==0x42000002u)return "tlbwi";
        if(word==0x42000006u)return "tlbwr";
        if(word==0x42000018u)return "eret";
        if(word==0x42000038u)return "ei";
        if(word==0x42000039u)return "di";
        if((rs==0||(rs==4&&(rd==0||rd==2||rd==3||rd==4||rd==5||rd==6||rd==9||rd==10||rd==11||rd==12||rd==14||rd==16||rd==30)))&&(word&0x7ffu)==0) {
            const char* reg=rd==0?"Index":rd==1?"Random":rd==2?"EntryLo0":rd==3?"EntryLo1":rd==4?"Context":rd==5?"PageMask":rd==6?"Wired":rd==8?"BadVAddr":rd==9?"Count":rd==10?"EntryHi":rd==11?"Compare":rd==12?"Status":rd==13?"Cause":
                rd==14?"EPC":rd==15?"PRId":rd==16?"Config":rd==30?"ErrorEPC":nullptr;
            if(reg) {
                std::snprintf(text,sizeof(text),"%s r%u, %s",rs==0?"mfc0":"mtc0",rt,reg);
                return text;
            }
        }
    }
    if(op==2||op==3) {
        std::snprintf(text,sizeof(text),"%s 0x%08X",op==2?"j":"jal",
            ((pc+4)&0xf0000000u)|((word&0x03ffffffu)<<2));return text;
    }
    if(op==4||op==5) {
        const uint32_t target=pc+4+uint32_t(int32_t(immediate)*4);
        std::snprintf(text,sizeof(text),"%s r%u, r%u, 0x%08X",op==4?"beq":"bne",rs,rt,target);return text;
    }
    if(op==0x0f) {std::snprintf(text,sizeof(text),"lui r%u, 0x%04X",rt,word&0xffff);return text;}
    const char* name=op==8?"addi":op==9?"addiu":op==0x0a?"slti":
        op==0x0b?"sltiu":op==0x0c?"andi":op==0x0d?"ori":op==0x0e?"xori":nullptr;
    if(name) {std::snprintf(text,sizeof(text),"%s r%u, r%u, 0x%04X",name,rt,rs,word&0xffff);return text;}
    name=op==0x1e?"lq":op==0x1f?"sq":op==0x20?"lb":op==0x21?"lh":op==0x23?"lw":op==0x24?"lbu":
        op==0x25?"lhu":op==0x28?"sb":op==0x29?"sh":op==0x2b?"sw":op==0x37?"ld":op==0x3f?"sd":nullptr;
    if(name) {std::snprintf(text,sizeof(text),"%s r%u, %d(r%u)",name,rt,immediate,rs);return text;}
    std::snprintf(text,sizeof(text),".word 0x%08X",word);return text;
}

struct StorylandPs2TraceEntry {
    uint32_t pc=0, instruction=0, nextPc=0;
    uint64_t instructionCount=0;
    bool fetched=false, completed=false;
};

// The owner must call runInstruction for every EE step, on the same thread as
// the debugger controls. This records only instructions actually executed by
// Storyland's interpreter; it does not attach to an external emulator.
class StorylandPs2Debugger {
public:
    static constexpr size_t MaximumTraceEntries=2048;
    enum class Result { Executed, Paused, Fault };
    std::map<uint32_t,bool> breakpoints;
    std::deque<StorylandPs2TraceEntry> trace;
    bool paused=false;
    bool recordTrace=false;
    bool sendTraceToLog=false;

    void pause(uint32_t pc) {paused=true;lastStopPc=pc;stepPending=false;skipOnce=false;}
    void resume() {skipOnce=paused;skipPc=lastStopPc;paused=false;stepPending=false;}
    void requestStep() {paused=true;stepPending=true;skipOnce=false;}
    void reset() {paused=stepPending=skipOnce=false;lastStopPc=skipPc=0;trace.clear();}

    Result runInstruction(StorylandPs2Ee& cpu,StorylandPs2Bus& bus) {
        if(paused&&!stepPending)return Result::Paused;
        // Returning from a direct-ELF guest syscall is a host continuation,
        // not an instruction fetch. Resolve it before breakpoints and tracing
        // so a single step stops at the real caller instruction.
        if(cpu.returningDirectElfHandler()) {
            if(!cpu.step(bus)) {
                stepPending=false;paused=true;lastStopPc=cpu.pc;
                return Result::Fault;
            }
        }
        const uint32_t address=cpu.pc;
        // An interrupt is delivered before the instruction at PC, so that
        // instruction must not be reported as executed or hit a breakpoint.
        // A pending single-step carries on to the first handler instruction.
        if(cpu.willTakeHardwareInterrupt(bus)) {
            if(!cpu.step(bus)) {
                stepPending=false;paused=true;lastStopPc=address;
                return Result::Fault;
            }
            if(sendTraceToLog) {
                char line[96];
                std::snprintf(line,sizeof(line),"Hardware interrupt at %08X -> %08X",address,cpu.pc);
                storylandDebugLog().add(StorylandLogLevel::Info,"PS2 EE",line);
            }
            return runInstruction(cpu,bus);
        }
        const bool singleStep=paused&&stepPending;
        if(!paused) {
            const bool skip=skipOnce&&address==skipPc;
            skipOnce=false;
            const auto found=breakpoints.find(address);
            if(!skip&&found!=breakpoints.end()&&found->second) {
                paused=true;lastStopPc=address;
                return Result::Paused;
            }
        }
        uint32_t instruction=0;
        const bool fetched=cpu.inspectInstruction(bus,address,instruction);
        const uint64_t cycle=cpu.cycles;
        const bool completed=cpu.step(bus);
        if(recordTrace) {
            if(trace.size()>=MaximumTraceEntries)trace.pop_front();
            trace.push_back({address,instruction,cpu.pc,cycle,fetched,completed});
        }
        if(sendTraceToLog) {
            char line[192];
            if(fetched)std::snprintf(line,sizeof(line),"%08X  %08X  %s%s",address,instruction,
                storylandPs2InstructionText(address,instruction).c_str(),completed?"":" [halted]");
            else std::snprintf(line,sizeof(line),"%08X  [instruction fetch exception]",address);
            storylandDebugLog().add(StorylandLogLevel::Info,"PS2 EE",line);
        }
        if(!completed) {stepPending=false;paused=true;lastStopPc=address;return Result::Fault;}
        if(singleStep) {stepPending=false;lastStopPc=cpu.pc;}
        return Result::Executed;
    }

private:
    bool stepPending=false,skipOnce=false;
    uint32_t lastStopPc=0,skipPc=0;
};
