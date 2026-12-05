#pragma once

#include "src/ps2/storyland_ps2_bus.h"
#include "src/ps2/storyland_ps2_unaligned.h"
#include "src/ps2/storyland_ps2_cop0.h"
#include "src/ps2/storyland_ps2_tlb.h"
#include "src/ps2/storyland_ps2_mmi.h"
#include "src/ps2/storyland_ps2_fpu.h"
#include "src/ps2/storyland_ps2_elf_startup.h"
#include <array>
#include <cstdint>
#include <limits>
#include <string>

// An interpreter foundation for the EE's scalar instruction subset. The
// counter measures instructions, not accurately timed EE hardware cycles.
// Unsupported instructions halt with a diagnostic instead of being skipped.
class StorylandPs2Ee {
public:
    struct Register { uint64_t lo = 0, hi = 0; };
    std::array<Register, 32> gpr{};
    uint64_t hi = 0, lo = 0, hi1 = 0, lo1 = 0;
    uint64_t shiftAmount = 0;
    StorylandPs2FpuState fpu{};
    StorylandPs2Tlb tlb{};
    StorylandPs2ElfStartup elfStartup{};
    bool virtualMemoryEnabled = false;
    uint32_t pc = 0;
    uint64_t cycles = 0;
    bool halted = false;
    std::string error;
    uint32_t cop0Status = 0x70400004u;
    uint32_t cop0Cause = 0, cop0Epc = 0, cop0BadVAddr = 0, cop0ErrorEpc = 0;
    uint32_t cop0Config = 0x00000440u;
    uint32_t cop0Count = 0, cop0Compare = 0;

    void reset(uint32_t address = 0xBFC00000u) {
        gpr = {}; hi = lo = hi1 = lo1 = 0; shiftAmount=0; fpu={}; pc = address; nextPc_ = address + 4;
        cycles = 0; halted = false; error.clear(); delay_ = false;
        cop0Status = 0x70400004u; cop0Cause = cop0Epc = cop0BadVAddr = cop0ErrorEpc = 0;
        cop0Config = 0x00000440u;
        cop0Count = cop0Compare = 0;
        cop0ExternalClockEnabled_ = false;
        tlb.reset(); virtualMemoryEnabled = false; elfStartup = {};
        elfHandlerActive_ = false; elfHandlerInstructions_ = 0;
    }

    // The caller must explicitly enable external clocking and supply elapsed
    // EE cycles. The interpreter's instruction count is not a hardware clock.
    void setCop0ExternalClockEnabled(bool enabled) { cop0ExternalClockEnabled_ = enabled; }
    bool directElfHandlerActive() const { return elfStartup.enabled && elfHandlerActive_; }
    std::uint64_t directElfHandlerInstructions() const { return elfHandlerInstructions_; }
    bool returningDirectElfHandler() const {
        return elfStartup.enabled && elfHandlerActive_ && pc == ElfHandlerReturnAddress;
    }
    bool advanceCop0Timer(uint64_t clocks) {
        if (!cop0ExternalClockEnabled_) return false;
        const uint32_t distance = cop0Compare - cop0Count;
        const uint64_t untilMatch = distance ? distance : (uint64_t(1) << 32);
        if (clocks >= untilMatch) cop0Cause |= 0x8000u;
        cop0Count += uint32_t(clocks);
        return true;
    }

    bool willTakeHardwareInterrupt(const StorylandPs2Bus& bus) const {
        constexpr uint32_t enabled = 0x00010001u;
        constexpr uint32_t exceptionLevels = 0x00000006u;
        const bool maskedRequest = (bus.intcInterruptPending() && (cop0Status & 0x400u)) ||
            (bus.dmacInterruptPending() && (cop0Status & 0x800u)) ||
            ((cop0Cause & cop0Status & 0x8000u) != 0);
        return maskedRequest && (cop0Status & enabled) == enabled &&
            (cop0Status & exceptionLevels) == 0;
    }

    // Inspect the instruction at a virtual address without changing exception
    // registers, TLB state or the execution position.
    bool inspectInstruction(const StorylandPs2Bus& bus,uint32_t virtualAddress,
                            uint32_t& instruction) const {
        if(virtualAddress&3u)return false;
        uint32_t resolvedAddress=virtualAddress;
        if(virtualMemoryEnabled) {
            const auto result=tlb.translate(virtualAddress,cop0Status,cop0Config,false);
            if(result.result==StorylandPs2Tlb::Result::Memory) {
                if(result.address>=StorylandPs2Bus::ScratchpadBase &&
                   result.address<StorylandPs2Bus::ScratchpadBase+StorylandPs2Bus::ScratchpadSize)
                    return false;
                resolvedAddress=result.address;
            } else if(result.result==StorylandPs2Tlb::Result::Scratchpad) {
                resolvedAddress=StorylandPs2Bus::ScratchpadBase+result.address;
            } else return false;
        }
        return bus.fetch32(resolvedAddress,instruction);
    }

    bool step(StorylandPs2Bus& bus) {
        if (halted) return false;
        if (returningDirectElfHandler()) {
            const auto result = gpr[2];
            gpr = elfSavedRegisters_;
            gpr[2] = result;
            hi = elfSavedHi_; lo = elfSavedLo_; hi1 = elfSavedHi1_; lo1 = elfSavedLo1_;
            shiftAmount = elfSavedShift_;
            cop0Status = elfSavedStatus_;
            pc = elfReturnPc_; nextPc_ = elfReturnNextPc_;
            delay_ = false; elfHandlerActive_ = false;
            return true;
        }
        if (elfHandlerActive_ && elfHandlerInstructions_ != (std::numeric_limits<std::uint64_t>::max)()) {
            ++elfHandlerInstructions_;
        }
        gpr[0] = {};
        const uint32_t address = pc;
        const bool wasDelay = delay_;
        // The INTC and DMAC lines are sampled at interpreter instruction boundaries;
        // no cycle-accurate device scheduling is implied by this check.
        if (bus.intcInterruptPending()) cop0Cause |= 0x400u;
        else cop0Cause &= ~0x400u;
        if (bus.dmacInterruptPending()) cop0Cause |= 0x800u;
        else cop0Cause &= ~0x800u;
        if (willTakeHardwareInterrupt(bus)) {
            raise(0, address, wasDelay, 0);
            return !halted;
        }
        if (address & 3u) { raise(4, address, wasDelay, address); ++cycles; return !halted; }
        uint32_t instruction = 0, fetchAddress = address;
        if (virtualMemoryEnabled && !translateAccess(address, false, address, wasDelay, fetchAddress)) {
            ++cycles; return !halted;
        }
        if (!bus.fetch32(fetchAddress, instruction)) {
            if (bus.isUnsupportedDeviceAddress(fetchAddress))
                fail(address, 0, "instruction fetch from PS2 device address");
            else raise(6, address, wasDelay, address);
            ++cycles; return !halted;
        }
        pc = nextPc_; nextPc_ += 4; delay_ = false;
        const uint32_t op = instruction >> 26, rs = (instruction >> 21) & 31u;
        const uint32_t rt = (instruction >> 16) & 31u, rd = (instruction >> 11) & 31u;
        const uint32_t sa = (instruction >> 6) & 31u, fn = instruction & 63u;
        const int32_t imm = int16_t(instruction & 0xFFFFu);
        const uint32_t offsetAddress = uint32_t(gpr[rs].lo + uint64_t(int64_t(imm)));
        uint32_t dataAddress = offsetAddress;
        const bool memoryInstruction = op == 0x1a || op == 0x1b || op == 0x1e || op == 0x1f ||
            (op >= 0x20 && op <= 0x2e) || op == 0x31 || op == 0x39 || op == 0x37 || op == 0x3f;
        if (elfHandlerActive_) {
            // A BIOS syscall normally switches to the kernel stack and runs
            // with privileged context. Only execute the integer instructions
            // whose register/stack usage is known until that context exists.
            bool allowed = false, stackRegister = false;
            if (op == 0) {
                switch (fn) {
                case 0x00: case 0x02: case 0x03: case 0x04: case 0x06: case 0x07:
                case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x0c:
                case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x16: case 0x17:
                case 0x18: case 0x19: case 0x1a: case 0x1b:
                case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25:
                case 0x26: case 0x27: case 0x2a: case 0x2b: case 0x2c: case 0x2d:
                case 0x2e: case 0x2f: case 0x38: case 0x3a: case 0x3b:
                case 0x3c: case 0x3e: case 0x3f:
                    allowed = true; break;
                default: break;
                }
                stackRegister = rs == 29 || rt == 29 || rd == 29;
            } else if (op == 0x01) {
                allowed = true; stackRegister = rs == 29;
            } else if (op == 0x02 || op == 0x03) {
                allowed = true;
            } else if ((op >= 0x04 && op <= 0x07) || (op >= 0x14 && op <= 0x17) ||
                       (op >= 0x08 && op <= 0x0e) || op == 0x18 || op == 0x19 ||
                       (memoryInstruction && op != 0x31 && op != 0x39)) {
                allowed = true; stackRegister = rs == 29 || rt == 29;
            } else if (op == 0x0f) {
                allowed = true; stackRegister = rt == 29;
            }
            if (!allowed || stackRegister) {
                fail(address, instruction, "Direct ELF guest syscall requires unsupported kernel stack or instruction context");
                ++cycles; return false;
            }
        }
        const bool storeInstruction = op == 0x1f || (op >= 0x28 && op <= 0x2e) || op == 0x39 || op == 0x3f;
        const uint32_t alignmentMask = (op == 0x21 || op == 0x25 || op == 0x29) ? 1u :
            ((op == 0x23 || op == 0x27 || op == 0x2b || op == 0x31 || op == 0x39) ? 3u :
            ((op == 0x37 || op == 0x3f) ? 7u : 0u));
        const bool cop1Blocked = (op == 0x31 || op == 0x39) && !(cop0Status & 0x20000000u);
        if (virtualMemoryEnabled && memoryInstruction && !(offsetAddress & alignmentMask) && !cop1Blocked &&
            !translateAccess(offsetAddress, storeInstruction, address, wasDelay, dataAddress)) {
            ++cycles; return !halted;
        }
        auto put = [&](uint32_t reg, uint64_t value) { if (reg) gpr[reg].lo = value; };
        auto put32 = [&](uint32_t reg, uint32_t value) { put(reg, uint64_t(int64_t(int32_t(value)))); };
        auto branch = [&](bool taken, bool likely = false) {
            if (wasDelay) { fail(address, instruction, "branch in delay slot"); return; }
            if (likely && !taken) { pc = nextPc_; nextPc_ += 4; return; }
            delay_ = true;
            if (taken) nextPc_ = address + 4u + (uint32_t(imm) << 2);
        };
        auto jump = [&](uint32_t target) {
            if (wasDelay) { fail(address, instruction, "jump in delay slot"); return; }
            delay_ = true; nextPc_ = target;
        };
        auto aligned = [&](uint32_t mask, bool store) {
            if (!(offsetAddress & mask)) return true;
            raise(store ? 5 : 4, address, wasDelay, offsetAddress); return false;
        };
        auto fault = [&](bool) {
            if (bus.isUnsupportedDeviceAddress(dataAddress)) {
                fail(address,instruction,"access to unimplemented PS2 device");
                error += " (device address " + std::to_string(dataAddress) + ")";
            } else raise(7, address, wasDelay, offsetAddress);
        };
        auto fpuUsable = [&]() {
            if(cop0Status & 0x20000000u)return true;
            cop0Cause=(cop0Cause&~0x30000000u)|0x10000000u;
            raise(11,address,wasDelay,0);return false;
        };
        if (op == 0) {
            switch (fn) {
            case 0x00: put32(rd, uint32_t(gpr[rt].lo) << sa); break;
            case 0x02: put32(rd, uint32_t(gpr[rt].lo) >> sa); break;
            case 0x03: put32(rd, uint32_t(int32_t(gpr[rt].lo) >> sa)); break;
            case 0x04: put32(rd, uint32_t(gpr[rt].lo) << (gpr[rs].lo & 31u)); break;
            case 0x06: put32(rd, uint32_t(gpr[rt].lo) >> (gpr[rs].lo & 31u)); break;
            case 0x07: put32(rd, uint32_t(int32_t(gpr[rt].lo) >> (gpr[rs].lo & 31u))); break;
            case 0x08: jump(uint32_t(gpr[rs].lo)); break;
            case 0x09: { const auto target = uint32_t(gpr[rs].lo); put(rd, uint64_t(address + 8u)); jump(target); break; }
            case 0x0A: if(gpr[rt].lo==0)put(rd,gpr[rs].lo); break;
            case 0x0B: if(gpr[rt].lo!=0)put(rd,gpr[rs].lo); break;
            case 0x0C:
                if (!elfStartup.enabled) raise(8, address, wasDelay, 0);
                else if (virtualMemoryEnabled) fail(address, instruction, "Direct ELF startup does not support virtual-memory syscalls");
                else if (wasDelay) fail(address, instruction, "Direct ELF startup cannot handle a delay-slot syscall");
                else if (elfHandlerActive_) fail(address, instruction, "Nested direct ELF guest syscalls are not supported");
                else {
                    std::string startupError;
                    std::uint32_t handler = 0;
                    if (!elfStartup.call(gpr, bus, startupError, &handler)) fail(address, instruction, startupError.c_str());
                    else if (handler) {
                        // The guest handler returns through JR $ra. Keep the
                        // branch delay slot and restore the caller after it.
                        elfSavedRegisters_ = gpr;
                        elfSavedHi_ = hi; elfSavedLo_ = lo; elfSavedHi1_ = hi1; elfSavedLo1_ = lo1;
                        elfSavedShift_ = shiftAmount; elfSavedStatus_ = cop0Status;
                        cop0Status |= 2u;
                        elfReturnPc_ = pc; elfReturnNextPc_ = nextPc_;
                        gpr[31].lo = std::uint64_t(std::int64_t(std::int32_t(ElfHandlerReturnAddress)));
                        pc = handler; nextPc_ = handler + 4u; delay_ = false; elfHandlerActive_ = true;
                        elfHandlerInstructions_ = 0;
                    }
                }
                break;
            case 0x0D: raise(9, address, wasDelay, 0); break;
            case 0x0F: break; // SYNC has no outstanding device transactions here.
            case 0x10: put(rd, hi); break;
            case 0x11: hi = gpr[rs].lo; break;
            case 0x12: put(rd, lo); break;
            case 0x13: lo = gpr[rs].lo; break;
            case 0x14: put(rd,gpr[rt].lo << (gpr[rs].lo & 63u)); break;
            case 0x16: put(rd,gpr[rt].lo >> (gpr[rs].lo & 63u)); break;
            case 0x17: put(rd,uint64_t(int64_t(gpr[rt].lo) >> (gpr[rs].lo & 63u))); break;
            case 0x18: { const int64_t product = int64_t(int32_t(gpr[rs].lo)) * int64_t(int32_t(gpr[rt].lo)); lo = uint64_t(int64_t(int32_t(uint32_t(product)))); hi = uint64_t(int64_t(int32_t(uint32_t(uint64_t(product) >> 32)))); put(rd,lo); break; }
            case 0x19: { const uint64_t product = uint64_t(uint32_t(gpr[rs].lo)) * uint64_t(uint32_t(gpr[rt].lo)); lo = uint64_t(int64_t(int32_t(uint32_t(product)))); hi = uint64_t(int64_t(int32_t(uint32_t(product >> 32)))); put(rd,lo); break; }
            case 0x1A: { const int32_t a=int32_t(gpr[rs].lo), b=int32_t(gpr[rt].lo); if(b==0) {lo=uint64_t(int64_t(a<0?1:-1));hi=uint64_t(int64_t(a));} else if(a==INT32_MIN&&b==-1) {lo=uint64_t(int64_t(INT32_MIN));hi=0;} else {lo=uint64_t(int64_t(a/b));hi=uint64_t(int64_t(a%b));} break; }
            case 0x1B: { const uint32_t a=uint32_t(gpr[rs].lo),b=uint32_t(gpr[rt].lo); if(b==0) {lo=UINT64_MAX;hi=uint64_t(int64_t(int32_t(a)));} else {lo=uint64_t(int64_t(int32_t(a/b)));hi=uint64_t(int64_t(int32_t(a%b)));} break; }
            case 0x20: case 0x21: { const int64_t sum = int64_t(int32_t(gpr[rs].lo)) + int64_t(int32_t(gpr[rt].lo)); if (fn == 0x20 && (sum > INT32_MAX || sum < INT32_MIN)) raise(12,address,wasDelay,0); else put32(rd,uint32_t(sum)); break; }
            case 0x22: case 0x23: { const int64_t diff = int64_t(int32_t(gpr[rs].lo)) - int64_t(int32_t(gpr[rt].lo)); if (fn == 0x22 && (diff > INT32_MAX || diff < INT32_MIN)) raise(12,address,wasDelay,0); else put32(rd,uint32_t(diff)); break; }
            case 0x24: put(rd,gpr[rs].lo & gpr[rt].lo); break;
            case 0x25: put(rd,gpr[rs].lo | gpr[rt].lo); break;
            case 0x26: put(rd,gpr[rs].lo ^ gpr[rt].lo); break;
            case 0x27: put(rd,~(gpr[rs].lo | gpr[rt].lo)); break;
            case 0x28: put(rd,shiftAmount); break;
            case 0x29: shiftAmount=gpr[rs].lo; break;
            case 0x2A: put(rd,int64_t(gpr[rs].lo) < int64_t(gpr[rt].lo)); break;
            case 0x2B: put(rd,gpr[rs].lo < gpr[rt].lo); break;
            case 0x2C: case 0x2D: {const uint64_t a=gpr[rs].lo,b=gpr[rt].lo,sum=a+b; if(fn==0x2C&&((~(a^b)&(a^sum))>>63))raise(12,address,wasDelay,0);else put(rd,sum);break;}
            case 0x2E: case 0x2F: {const uint64_t a=gpr[rs].lo,b=gpr[rt].lo,diff=a-b; if(fn==0x2E&&(((a^b)&(a^diff))>>63))raise(12,address,wasDelay,0);else put(rd,diff);break;}
            case 0x30: if(int64_t(gpr[rs].lo)>=int64_t(gpr[rt].lo))raise(13,address,wasDelay,0);break;
            case 0x31: if(gpr[rs].lo>=gpr[rt].lo)raise(13,address,wasDelay,0);break;
            case 0x32: if(int64_t(gpr[rs].lo)<int64_t(gpr[rt].lo))raise(13,address,wasDelay,0);break;
            case 0x33: if(gpr[rs].lo<gpr[rt].lo)raise(13,address,wasDelay,0);break;
            case 0x34: if(gpr[rs].lo==gpr[rt].lo)raise(13,address,wasDelay,0);break;
            case 0x36: if(gpr[rs].lo!=gpr[rt].lo)raise(13,address,wasDelay,0);break;
            case 0x38: put(rd,gpr[rt].lo << sa); break;
            case 0x3A: put(rd,gpr[rt].lo >> sa); break;
            case 0x3B: put(rd,uint64_t(int64_t(gpr[rt].lo) >> sa)); break;
            case 0x3C: put(rd,gpr[rt].lo << (sa + 32)); break;
            case 0x3E: put(rd,gpr[rt].lo >> (sa + 32)); break;
            case 0x3F: put(rd,uint64_t(int64_t(gpr[rt].lo) >> (sa + 32))); break;
            default: fail(address,instruction,"unsupported SPECIAL instruction"); break;
            }
        } else switch (op) {
        case 0x01: switch (rt) {
            case 0x00: branch(int64_t(gpr[rs].lo)<0); break;
            case 0x01: branch(int64_t(gpr[rs].lo)>=0); break;
            case 0x02: branch(int64_t(gpr[rs].lo)<0,true); break;
            case 0x03: branch(int64_t(gpr[rs].lo)>=0,true); break;
            case 0x08: if(int64_t(gpr[rs].lo)>=int64_t(imm))raise(13,address,wasDelay,0);break;
            case 0x09: if(gpr[rs].lo>=uint64_t(int64_t(imm)))raise(13,address,wasDelay,0);break;
            case 0x0A: if(int64_t(gpr[rs].lo)<int64_t(imm))raise(13,address,wasDelay,0);break;
            case 0x0B: if(gpr[rs].lo<uint64_t(int64_t(imm)))raise(13,address,wasDelay,0);break;
            case 0x0C: if(gpr[rs].lo==uint64_t(int64_t(imm)))raise(13,address,wasDelay,0);break;
            case 0x0E: if(gpr[rs].lo!=uint64_t(int64_t(imm)))raise(13,address,wasDelay,0);break;
            case 0x10: put(31,uint64_t(address+8u)); branch(int64_t(gpr[rs].lo)<0); break;
            case 0x11: put(31,uint64_t(address+8u)); branch(int64_t(gpr[rs].lo)>=0); break;
            case 0x12: put(31,uint64_t(address+8u)); branch(int64_t(gpr[rs].lo)<0,true); break;
            case 0x13: put(31,uint64_t(address+8u)); branch(int64_t(gpr[rs].lo)>=0,true); break;
            case 0x18: shiftAmount=((uint32_t(gpr[rs].lo)^uint32_t(imm))&15u)*8u;break;
            case 0x19: shiftAmount=((uint32_t(gpr[rs].lo)^uint32_t(imm))&7u)*16u;break;
            default: fail(address,instruction,"unsupported REGIMM instruction"); break; } break;
        case 0x02: jump(((address + 4u) & 0xF0000000u) | ((instruction & 0x03FFFFFFu) << 2)); break;
        case 0x03: put(31,uint64_t(address+8u)); jump(((address + 4u) & 0xF0000000u) | ((instruction & 0x03FFFFFFu) << 2)); break;
        case 0x04: branch(gpr[rs].lo == gpr[rt].lo); break;
        case 0x05: branch(gpr[rs].lo != gpr[rt].lo); break;
        case 0x06: branch(int64_t(gpr[rs].lo) <= 0); break;
        case 0x07: branch(int64_t(gpr[rs].lo) > 0); break;
        case 0x08: case 0x09: { const int64_t sum=int64_t(int32_t(gpr[rs].lo))+imm; if(op==0x08&&(sum>INT32_MAX||sum<INT32_MIN))raise(12,address,wasDelay,0);else put32(rt,uint32_t(sum)); break; }
        case 0x0A: put(rt,int64_t(gpr[rs].lo)<int64_t(imm)); break;
        case 0x0B: put(rt,gpr[rs].lo<uint64_t(int64_t(imm))); break;
        case 0x0C: put(rt,gpr[rs].lo & uint16_t(instruction)); break;
        case 0x0D: put(rt,gpr[rs].lo | uint16_t(instruction)); break;
        case 0x0E: put(rt,gpr[rs].lo ^ uint16_t(instruction)); break;
        case 0x0F: put32(rt,uint32_t(uint16_t(instruction))<<16); break;
        case 0x10: {
            if (rs == 0 && rd == 9 && (instruction & 0x7ffu) == 0 &&
                storylandPs2Cop0Usable(cop0Status) && !cop0ExternalClockEnabled_) {
                fail(address, instruction, "COP0 Count read requires an external EE clock");
                break;
            }
            const bool tlbMove = (rs == 0 || rs == 4) && (instruction & 0x7ffu) == 0 &&
                (rd == 0 || rd == 1 || rd == 2 || rd == 3 || rd == 4 || rd == 5 || rd == 6 || rd == 10);
            const bool tlbOperation = instruction == 0x42000001u || instruction == 0x42000002u || instruction == 0x42000006u;
            if (virtualMemoryEnabled && (tlbMove || tlbOperation)) {
                if (!storylandPs2Cop0Usable(cop0Status)) {
                    cop0Cause &= ~0x30000000u; raise(11, address, wasDelay, 0); break;
                }
                if (tlbOperation && wasDelay) { fail(address, instruction, "TLB operation in delay slot"); break; }
                bool ok = false;
                if (tlbMove && rs == 0) {
                    uint32_t value = 0;
                    ok = tlb.readRegister(rd, value);
                    if (ok) put32(rt, value);
                } else if (tlbMove) ok = tlb.writeRegister(rd, uint32_t(gpr[rt].lo));
                else if (instruction == 0x42000001u) ok = tlb.readIndexed();
                else if (instruction == 0x42000002u) ok = tlb.writeIndexed();
                else { fail(address, instruction, "TLBWR requires a synchronized EE cycle source"); break; }
                if (!ok) fail(address, instruction, "unsupported TLB operation or entry");
                break;
            }
            const auto result=storylandPs2ExecuteCop0({cop0Status,cop0Cause,cop0Epc,cop0BadVAddr,cop0ErrorEpc,cop0Config,cop0Count,cop0Compare},instruction,gpr[rt].lo,wasDelay);
            switch(result.action) {
            case StorylandPs2Cop0Action::Completed: break;
            case StorylandPs2Cop0Action::WriteGpr: put(result.gpr,result.value); break;
            case StorylandPs2Cop0Action::Return: pc=uint32_t(result.value);nextPc_=pc+4;delay_=false;break;
            case StorylandPs2Cop0Action::Unusable: cop0Cause&=~0x30000000u;raise(11,address,wasDelay,0);break;
            case StorylandPs2Cop0Action::DelaySlot: fail(address,instruction,"ERET in delay slot");break;
            case StorylandPs2Cop0Action::Unsupported: fail(address,instruction,"unsupported COP0 instruction");break;
            }
            break;
        }
        case 0x11: {
            if(!fpuUsable())break;
            const auto result=storylandPs2ExecuteCop1(fpu,instruction,gpr[rt].lo);
            switch(result.action) {
            case StorylandPs2FpuAction::Completed:break;
            case StorylandPs2FpuAction::WriteGpr:put(result.gpr,result.value);break;
            case StorylandPs2FpuAction::Branch:branch(result.taken,result.likely);break;
            case StorylandPs2FpuAction::Unsupported:fail(address,instruction,"unsupported COP1 instruction");break;
            }
            break;
        }
        case 0x14: branch(gpr[rs].lo == gpr[rt].lo,true); break;
        case 0x15: branch(gpr[rs].lo != gpr[rt].lo,true); break;
        case 0x16: branch(int64_t(gpr[rs].lo)<=0,true); break;
        case 0x17: branch(int64_t(gpr[rs].lo)>0,true); break;
        case 0x18: case 0x19: {const uint64_t a=gpr[rs].lo,b=uint64_t(int64_t(imm)),sum=a+b; if(op==0x18&&((~(a^b)&(a^sum))>>63))raise(12,address,wasDelay,0);else put(rt,sum);break;}
        case 0x1A: case 0x1B: {uint64_t value=0; if(!storylandPs2LoadUnaligned(bus,dataAddress,gpr[rt].lo,8,op==0x1A,value))fault(false);else put(rt,value);break;}
        case 0x1C:
            switch(fn) {
            case 0x10: put(rd,hi1);break;
            case 0x11: hi1=gpr[rs].lo;break;
            case 0x12: put(rd,lo1);break;
            case 0x13: lo1=gpr[rs].lo;break;
            case 0x18: case 0x19: {
                if (sa != 0) {fail(address,instruction,"unsupported MMI instruction");break;}
                // Both halves of the 32x32 product are sign-extended to 64
                // bits, including MULTU1. Capture both inputs before writing rd.
                const uint64_t product = fn == 0x18
                    ? uint64_t(int64_t(int32_t(gpr[rs].lo)) * int64_t(int32_t(gpr[rt].lo)))
                    : uint64_t(uint32_t(gpr[rs].lo)) * uint64_t(uint32_t(gpr[rt].lo));
                lo1 = uint64_t(int64_t(int32_t(uint32_t(product))));
                hi1 = uint64_t(int64_t(int32_t(uint32_t(product >> 32))));
                put(rd,lo1);
                break;
            }
            case 0x1a: {
                if(instruction&0xffc0u) {fail(address,instruction,"unsupported MMI instruction");break;}
                const int32_t dividend=int32_t(gpr[rs].lo);
                const int32_t divisor=int32_t(gpr[rt].lo);
                if(divisor==0) {
                    // The EE manual leaves division by zero undefined. Match
                    // the established PCSX2 compatibility result.
                    lo1=uint64_t(int64_t(dividend<0?1:-1));
                    hi1=uint64_t(int64_t(dividend));
                } else if(dividend==INT32_MIN && divisor==-1) {
                    lo1=uint64_t(int64_t(INT32_MIN));hi1=0;
                } else {
                    lo1=uint64_t(int64_t(dividend/divisor));
                    hi1=uint64_t(int64_t(dividend%divisor));
                }
                break;
            }
            case 0x1b: {
                if(instruction&0xffc0u) {fail(address,instruction,"unsupported MMI instruction");break;}
                const uint32_t dividend=uint32_t(gpr[rs].lo);
                const uint32_t divisor=uint32_t(gpr[rt].lo);
                if(divisor==0) {
                    // Undefined by the EE manual; use PCSX2's behavior.
                    lo1=UINT64_MAX;hi1=uint64_t(int64_t(int32_t(dividend)));
                } else {
                    lo1=uint64_t(int64_t(int32_t(dividend/divisor)));
                    hi1=uint64_t(int64_t(int32_t(dividend%divisor)));
                }
                break;
            }
            default: if(!storylandPs2ExecuteMmi(instruction,gpr,hi,lo))fail(address,instruction,"unsupported MMI instruction");break;
            }
            break;
        case 0x1E: {uint64_t low=0,high=0; if(!bus.read128(dataAddress&~15u,low,high))fault(false);else if(rt)gpr[rt]={low,high};break;}
        case 0x1F: if(!bus.write128(dataAddress&~15u,gpr[rt].lo,gpr[rt].hi))fault(true);break;
        case 0x20: { uint8_t v=0; if(!bus.read8(dataAddress,v))fault(false);else put(rt,uint64_t(int64_t(int8_t(v)))); break; }
        case 0x21: { uint16_t v=0; if(aligned(1,false)) {if(!bus.read16(dataAddress,v))fault(false);else put(rt,uint64_t(int64_t(int16_t(v))));} break; }
        case 0x22: case 0x26: {uint64_t value=0; if(!storylandPs2LoadUnaligned(bus,dataAddress,gpr[rt].lo,4,op==0x22,value))fault(false);else put(rt,value);break;}
        case 0x23: { uint32_t v=0; if(aligned(3,false)) {if(!bus.read32(dataAddress,v))fault(false);else put32(rt,v);} break; }
        case 0x24: { uint8_t v=0; if(!bus.read8(dataAddress,v))fault(false);else put(rt,v); break; }
        case 0x25: { uint16_t v=0; if(aligned(1,false)) {if(!bus.read16(dataAddress,v))fault(false);else put(rt,v);} break; }
        case 0x27: { uint32_t v=0; if(aligned(3,false)) {if(!bus.read32(dataAddress,v))fault(false);else put(rt,v);} break; }
        case 0x28: if(!bus.write8(dataAddress,uint8_t(gpr[rt].lo)))fault(true); break;
        case 0x29: if(aligned(1,true)&&!bus.write16(dataAddress,uint16_t(gpr[rt].lo)))fault(true); break;
        case 0x2A: case 0x2E: if(!storylandPs2StoreUnaligned(bus,dataAddress,gpr[rt].lo,4,op==0x2A))fault(true); break;
        case 0x2B: if(aligned(3,true)&&!bus.write32(dataAddress,uint32_t(gpr[rt].lo)))fault(true); break;
        case 0x2C: case 0x2D: if(!storylandPs2StoreUnaligned(bus,dataAddress,gpr[rt].lo,8,op==0x2C))fault(true); break;
        case 0x2F:
            if (!storylandPs2Cop0Usable(cop0Status)) {
                cop0Cause &= ~0x30000000u;
                raise(11, address, wasDelay, 0);
            } else if (rt != 0x07u && rt != 0x16u) {
                fail(address, instruction, "unsupported CACHE operation");
            }
            // IXIN and DXIN invalidate instruction and data cache lines. The
            // interpreter fetches from and writes directly to memory and has
            // neither cache. Dirty-line behavior is consequently approximate.
            // Tag/data accesses and other operations remain unsupported.
            break;
        case 0x31: if(fpuUsable()&&aligned(3,false)&&!storylandPs2FpuLoad(fpu,bus,dataAddress,rt))fault(false);break;
        case 0x39: if(fpuUsable()&&aligned(3,true)&&!storylandPs2FpuStore(fpu,bus,dataAddress,rt))fault(true);break;
        case 0x37: { uint64_t v=0; if(aligned(7,false)) {if(!bus.read64(dataAddress,v))fault(false);else put(rt,v);} break; }
        case 0x3F: if(aligned(7,true)&&!bus.write64(dataAddress,gpr[rt].lo))fault(true); break;
        default: fail(address,instruction,"unsupported opcode"); break;
        }
        gpr[0] = {}; ++cycles; return !halted;
    }

private:
    static constexpr std::uint32_t ElfHandlerReturnAddress = 0xfffffffcu;
    bool elfHandlerActive_ = false;
    std::uint64_t elfHandlerInstructions_ = 0;
    std::array<Register, 32> elfSavedRegisters_{};
    std::uint64_t elfSavedHi_ = 0, elfSavedLo_ = 0, elfSavedHi1_ = 0, elfSavedLo1_ = 0, elfSavedShift_ = 0;
    std::uint32_t elfSavedStatus_ = 0;
    std::uint32_t elfReturnPc_ = 0, elfReturnNextPc_ = 0;
    uint32_t nextPc_ = 4;
    bool delay_ = false;
    bool cop0ExternalClockEnabled_ = false;
    bool translateAccess(uint32_t virtualAddress, bool store, uint32_t instructionAddress,
                         bool wasDelay, uint32_t& resolvedAddress) {
        const auto result = tlb.translate(virtualAddress, cop0Status, cop0Config, store);
        if (result.result == StorylandPs2Tlb::Result::Memory) {
            // The legacy bus uses this range as a scratchpad sentinel. Do not
            // alias a TLB physical address to scratchpad by accident.
            if (result.address >= StorylandPs2Bus::ScratchpadBase &&
                result.address < StorylandPs2Bus::ScratchpadBase + StorylandPs2Bus::ScratchpadSize) {
                fail(instructionAddress, 0, "physical address overlaps scratchpad bus alias"); return false;
            }
            resolvedAddress = result.address; return true;
        }
        if (result.result == StorylandPs2Tlb::Result::Scratchpad) {
            resolvedAddress = StorylandPs2Bus::ScratchpadBase + result.address; return true;
        }
        if (result.result == StorylandPs2Tlb::Result::AddressError) {
            raise(store ? 5 : 4, instructionAddress, wasDelay, virtualAddress); return false;
        }
        uint32_t vector = 0;
        if (tlb.enterFault(result.result, virtualAddress, store, instructionAddress, wasDelay,
                           cop0Status, cop0Cause, cop0Epc, cop0BadVAddr, vector)) {
            pc = vector; nextPc_ = vector + 4; delay_ = false; return false;
        }
        fail(instructionAddress, 0, "unsupported TLB mapping");
        return false;
    }
    void fail(uint32_t address, uint32_t instruction, const char* reason) {
        pc = address; nextPc_ = address + 4; halted = true;
        error = std::string(reason) + " at PC " + std::to_string(address) + " (instruction " + std::to_string(instruction) + ")";
    }
    void raise(uint32_t code, uint32_t address, bool wasDelay, uint32_t badAddress) {
        if (elfHandlerActive_) {
            // The direct-ELF helper has no real kernel exception context. Do
            // not jump into a missing or unrelated BIOS exception handler.
            pc = address; nextPc_ = address + 4u; delay_ = false; halted = true;
            error = "Direct ELF guest syscall raised EE exception " + std::to_string(code) +
                " at PC " + std::to_string(address) + " (address " + std::to_string(badAddress) + ")";
            return;
        }
        if ((code == 6u || code == 7u) && (cop0Status & 6u)) {
            // Bus errors are masked while either exception level is active.
            // The interpreter cannot retry the inaccessible access without
            // a bus scheduler, so stop instead of entering a false handler.
            pc=address; nextPc_=address+4; delay_=false; halted=true;
            error="EE bus error masked during exception handling at address " +
                std::to_string(badAddress);
            return;
        }
        // An internal level-1 exception can occur with ERL set. It still
        // records EPC/BD and sets EXL; ERL and ErrorEPC remain untouched.
        // EE Core User's Manual, sections 4.1.2 and 4.1.3.
        const bool nested=(cop0Status & 2u)!=0;
        if (!nested) {
            cop0Epc = wasDelay ? address - 4u : address;
            cop0Cause = (cop0Cause & ~0x8000007Cu) | (code << 2) | (wasDelay ? 0x80000000u : 0u);
        } else cop0Cause = (cop0Cause & ~0x7Cu) | (code << 2);
        if (code == 4 || code == 5) cop0BadVAddr = badAddress;
        cop0Status |= 2u;
        const bool bootstrap=(cop0Status & 0x00400000u)!=0;
        pc = code==0 && !nested ? (bootstrap?0xBFC00400u:0x80000200u) :
            (bootstrap?0xBFC00380u:0x80000180u);
        nextPc_ = pc + 4u; delay_ = false;
    }
};
