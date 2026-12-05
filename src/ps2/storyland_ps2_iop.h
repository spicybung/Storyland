#pragma once

#include "storyland_ps2_iop_bus.h"

#include <array>
#include <cstdint>
#include <limits>

// Experimental R3000A interpreter. Hardware timing and unimplemented IOP
// devices are intentionally not synthesized. Unsupported opcodes stop.
class StorylandPs2Iop {
public:
    enum class Result { Executed, Exception, UnsupportedInstruction, UnsupportedDevice };
    struct State {
        std::array<std::uint32_t, 32> registers{};
        std::array<std::uint32_t, 32> cop0{};
        std::uint32_t pc = 0xbfc00000u;
        std::uint32_t nextPc = 0xbfc00004u;
        std::uint32_t hi = 0, lo = 0;
        std::uint32_t lastInstruction = 0;
        std::uint32_t faultAddress = 0;
        std::uint64_t instructions = 0;
        bool delaySlot = false;
    };

    StorylandPs2Iop() { reset(); }
    void reset() {
        state_ = {};
        state_.pc = 0xbfc00000u;
        state_.nextPc = 0xbfc00004u;
        state_.cop0[12] = 0x00400000u; // BEV: bootstrap exception vectors.
        state_.cop0[15] = 0x0000001fu; // IOP processor revision identifier (read-only).
        pendingRegister_ = 0;
        pendingValue_ = 0;
    }
    State& state() { return state_; }
    const State& state() const { return state_; }
    void setPc(std::uint32_t pc) {
        state_.pc = pc;
        state_.nextPc = pc + 4u;
        state_.delaySlot = false;
        pendingRegister_ = 0;
    }
    Result step(StorylandPs2IopBus& bus) {
        const std::uint32_t pc = state_.pc;
        const bool inDelaySlot = state_.delaySlot;
        const auto input = state_.registers;
        const unsigned previousLoadRegister = pendingRegister_;
        const std::uint32_t previousLoadValue = pendingValue_;
        if (pendingRegister_ != 0) state_.registers[pendingRegister_] = pendingValue_;
        pendingRegister_ = 0;
        state_.registers[0] = 0;
        // Hardware IRQ2 is level-sensitive; software interrupt bits remain independent.
        if (bus.intc().interruptPending()) state_.cop0[13] |= 0x400u;
        else state_.cop0[13] &= ~0x400u;
        if ((state_.cop0[12] & 1u) && (state_.cop0[12] & state_.cop0[13] & 0xff00u))
            return exception(0, 0, false);
        if ((pc & 3u) != 0) return exception(4, pc, true);
        std::uint32_t instruction = 0;
        if (bus.cache().useInstructionCache(pc)) {
            if (state_.cop0[12] & 0x00010000u) {
                state_.faultAddress = pc;
                return Result::UnsupportedDevice;
            }
            if (!bus.cache().fetchWord(pc, [&bus](std::uint32_t address, std::uint32_t& value) {
                    return bus.read32(address, value);
                }, instruction)) return memoryFailure(bus, pc, 6, false);
        } else if (!bus.read32(pc, instruction)) return memoryFailure(bus, pc, 6, false);
        state_.lastInstruction = instruction;
        const unsigned op = instruction >> 26;
        const unsigned rs = (instruction >> 21) & 31u;
        const unsigned rt = (instruction >> 16) & 31u;
        const unsigned rd = (instruction >> 11) & 31u;
        const unsigned sa = (instruction >> 6) & 31u;
        const unsigned fn = instruction & 63u;
        const std::int32_t imm = static_cast<std::int16_t>(instruction & 0xffffu);
        const std::uint32_t unsignedImm = instruction & 0xffffu;
        bool isBranch = false;
        std::uint32_t branchTarget = state_.nextPc + 4u;
        auto set = [&](unsigned index, std::uint32_t value) { if (index) state_.registers[index] = value; };
        auto queueLoad = [&](unsigned index, std::uint32_t value) { if (index) { pendingRegister_ = index; pendingValue_ = value; } };
        auto branch = [&](bool taken) {
            isBranch = true;
            if (taken) branchTarget = pc + 4u + (std::uint32_t(imm) << 2u);
        };
        auto overflowAdd = [&](std::int64_t value, unsigned dest) -> bool {
            if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max()) return false;
            set(dest, static_cast<std::uint32_t>(value));
            return true;
        };
        if (inDelaySlot && (op == 1 || (op >= 2 && op <= 7) ||
            (op == 0 && (fn == 8 || fn == 9)))) return Result::UnsupportedInstruction;
        if (op == 0) {
            switch (fn) {
            case 0x00: set(rd, input[rt] << sa); break;
            case 0x02: set(rd, input[rt] >> sa); break;
            case 0x03: set(rd, static_cast<std::uint32_t>(static_cast<std::int32_t>(input[rt]) >> sa)); break;
            case 0x04: set(rd, input[rt] << (input[rs] & 31u)); break;
            case 0x06: set(rd, input[rt] >> (input[rs] & 31u)); break;
            case 0x07: set(rd, static_cast<std::uint32_t>(static_cast<std::int32_t>(input[rt]) >> (input[rs] & 31u))); break;
            case 0x08: isBranch = true; branchTarget = input[rs]; break;
            case 0x09: isBranch = true; branchTarget = input[rs]; set(rd, pc + 8u); break;
            case 0x0c: return exception(8, 0, false);
            case 0x0d: return exception(9, 0, false);
            case 0x10: set(rd, state_.hi); break;
            case 0x11: state_.hi = input[rs]; break;
            case 0x12: set(rd, state_.lo); break;
            case 0x13: state_.lo = input[rs]; break;
            case 0x18: {
                const std::int64_t product = std::int64_t(std::int32_t(input[rs])) * std::int64_t(std::int32_t(input[rt]));
                const std::uint64_t bits = static_cast<std::uint64_t>(product);
                state_.lo = std::uint32_t(bits); state_.hi = std::uint32_t(bits >> 32); break;
            }
            case 0x19: {
                const std::uint64_t product = std::uint64_t(input[rs]) * input[rt];
                state_.lo = std::uint32_t(product); state_.hi = std::uint32_t(product >> 32); break;
            }
            case 0x1a: {
                const auto dividend = std::int32_t(input[rs]); const auto divisor = std::int32_t(input[rt]);
                if (!divisor) { state_.lo = dividend < 0 ? 1u : 0xffffffffu; state_.hi = input[rs]; }
                else if (dividend == std::numeric_limits<std::int32_t>::min() && divisor == -1) { state_.lo = input[rs]; state_.hi = 0; }
                else { state_.lo = std::uint32_t(dividend / divisor); state_.hi = std::uint32_t(dividend % divisor); }
                break;
            }
            case 0x1b: if (!input[rt]) { state_.lo = 0xffffffffu; state_.hi = input[rs]; }
                else { state_.lo = input[rs] / input[rt]; state_.hi = input[rs] % input[rt]; } break;
            case 0x20: if (!overflowAdd(std::int64_t(std::int32_t(input[rs])) + std::int32_t(input[rt]), rd)) return exception(12, 0, false); break;
            case 0x21: set(rd, input[rs] + input[rt]); break;
            case 0x22: if (!overflowAdd(std::int64_t(std::int32_t(input[rs])) - std::int32_t(input[rt]), rd)) return exception(12, 0, false); break;
            case 0x23: set(rd, input[rs] - input[rt]); break;
            case 0x24: set(rd, input[rs] & input[rt]); break;
            case 0x25: set(rd, input[rs] | input[rt]); break;
            case 0x26: set(rd, input[rs] ^ input[rt]); break;
            case 0x27: set(rd, ~(input[rs] | input[rt])); break;
            case 0x2a: set(rd, std::int32_t(input[rs]) < std::int32_t(input[rt])); break;
            case 0x2b: set(rd, input[rs] < input[rt]); break;
            default: return Result::UnsupportedInstruction;
            }
        } else switch (op) {
        case 0x01:
            if (rt != 0 && rt != 1 && rt != 16 && rt != 17) return Result::UnsupportedInstruction;
            if (rt & 16u) set(31, pc + 8u);
            branch((rt & 1u) ? std::int32_t(input[rs]) >= 0 : std::int32_t(input[rs]) < 0);
            break;
        case 0x02: isBranch = true; branchTarget = ((pc + 4u) & 0xf0000000u) | ((instruction & 0x03ffffffu) << 2u); break;
        case 0x03: set(31, pc + 8u); isBranch = true; branchTarget = ((pc + 4u) & 0xf0000000u) | ((instruction & 0x03ffffffu) << 2u); break;
        case 0x04: branch(input[rs] == input[rt]); break;
        case 0x05: branch(input[rs] != input[rt]); break;
        case 0x06: if (rt) return Result::UnsupportedInstruction; branch(std::int32_t(input[rs]) <= 0); break;
        case 0x07: if (rt) return Result::UnsupportedInstruction; branch(std::int32_t(input[rs]) > 0); break;
        case 0x08: if (!overflowAdd(std::int64_t(std::int32_t(input[rs])) + imm, rt)) return exception(12, 0, false); break;
        case 0x09: set(rt, input[rs] + std::uint32_t(imm)); break;
        case 0x0a: set(rt, std::int32_t(input[rs]) < imm); break;
        case 0x0b: set(rt, input[rs] < std::uint32_t(imm)); break;
        case 0x0c: set(rt, input[rs] & unsignedImm); break;
        case 0x0d: set(rt, input[rs] | unsignedImm); break;
        case 0x0e: set(rt, input[rs] ^ unsignedImm); break;
        case 0x0f: if (rs) return Result::UnsupportedInstruction; set(rt, unsignedImm << 16u); break;
        case 0x10:
            if ((state_.cop0[12] & 2u) && !(state_.cop0[12] & 0x10000000u)) {
                state_.cop0[13] &= ~0x30000000u; // Coprocessor 0.
                return exception(11, 0, false);
            }
            if (rs == 0 && (instruction & 0x7ffu) == 0) {
                if (rd != 3 && rd != 5 && rd != 7 && rd != 8 && rd != 9 && rd != 11 &&
                    rd != 12 && rd != 13 && rd != 14 && rd != 15) return Result::UnsupportedInstruction;
                queueLoad(rt, state_.cop0[rd]);
            }
            else if (rs == 4 && (instruction & 0x7ffu) == 0) {
                if (rd != 3 && rd != 5 && rd != 6 && rd != 7 && rd != 9 && rd != 11 && rd != 12 && rd != 13)
                    return Result::UnsupportedInstruction;
                // DCIC zero disables hardware debug functions. Breakpoint and
                // cache-invalidation modes are not implemented yet.
                if (rd == 6) {
                    // TAR is read-only. Its changes on jump redirection are
                    // not emulated, so reading it remains unsupported.
                }
                else if (rd == 7) {
                    if (input[rt] != 0) return Result::UnsupportedInstruction;
                    state_.cop0[7] = 0;
                }
                else if (rd == 13) state_.cop0[13] = (state_.cop0[13] & ~0x300u) | (input[rt] & 0x300u);
                else state_.cop0[rd] = input[rt];
            } else if (instruction == 0x42000010u) {
                state_.cop0[12] = (state_.cop0[12] & 0xfffffff0u) | ((state_.cop0[12] & 0x3cu) >> 2u);
            } else return Result::UnsupportedInstruction;
            break;
        case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26:
        case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2e: {
            const std::uint32_t address = input[rs] + std::uint32_t(imm);
            const bool store = op >= 0x28;
            const bool partial = op==0x22 || op==0x26 || op==0x2a || op==0x2e;
            const unsigned alignment = (op == 0x21 || op == 0x25 || op == 0x29) ? 2 :
                ((op == 0x23 || op == 0x2b) ? 4 : 1);
            if (address & (alignment - 1u)) return exception(store ? 5 : 4, address, true);
            if ((state_.cop0[12] & 0x00010000u) && address < 0xa0000000u) {
                // Isolated stores target cache arrays, never main RAM. Only
                // the BIOS's aligned word initialization is implemented.
                if (op != 0x2b || !bus.cache().writeIsolatedWord(address, input[rt])) {
                    state_.faultAddress = address;
                    return Result::UnsupportedDevice;
                }
                break;
            }
            bool ok = false;
            if (partial) {
                std::uint32_t memory=0;
                ok=bus.read32(address&~3u,memory);
                if(ok) {
                    const unsigned byte=address&3u;
                    if(!store) {
                        // Back-to-back LWL/LWR merge with the preceding pending load.
                        const std::uint32_t old=rt!=0&&rt==previousLoadRegister?previousLoadValue:input[rt];
                        const std::uint32_t value=op==0x22?
                            ((old&(0x00ffffffu>>(byte*8u)))|(memory<<((3u-byte)*8u))):
                            ((old&(0xffffff00u<<((3u-byte)*8u)))|(memory>>(byte*8u)));
                        queueLoad(rt,value);
                    } else {
                        const std::uint32_t value=op==0x2a?
                            ((memory&(0xffffff00u<<(byte*8u)))|(input[rt]>>((3u-byte)*8u))):
                            ((memory&(0x00ffffffu>>((3u-byte)*8u)))|(input[rt]<<(byte*8u)));
                        ok=bus.write32(address&~3u,value);
                    }
                }
            }
            else if (op == 0x20 || op == 0x24) { std::uint8_t value=0; ok=bus.read8(address,value); if(ok) queueLoad(rt,op==0x20?std::uint32_t(std::int32_t(std::int8_t(value))):std::uint32_t(value)); }
            else if (op == 0x21 || op == 0x25) { std::uint16_t value=0; ok=bus.read16(address,value); if(ok) queueLoad(rt,op==0x21?std::uint32_t(std::int32_t(std::int16_t(value))):std::uint32_t(value)); }
            else if (op == 0x23) { std::uint32_t value=0; ok=bus.read32(address,value); if(ok) queueLoad(rt,value); }
            else if (op == 0x28) ok=bus.write8(address,std::uint8_t(input[rt]));
            else if (op == 0x29) ok=bus.write16(address,std::uint16_t(input[rt]));
            else ok=bus.write32(address,input[rt]);
            if (!ok) return memoryFailure(bus,address,7,store);
            break;
        }
        default: return Result::UnsupportedInstruction;
        }
        state_.pc = state_.nextPc;
        state_.nextPc = isBranch ? branchTarget : state_.nextPc + 4u;
        state_.delaySlot = isBranch;
        state_.registers[0] = 0;
        ++state_.instructions;
        bus.tickTimersForDiagnostics(1);
        return Result::Executed;
    }
private:
    Result exception(unsigned code, std::uint32_t badAddress, bool setBadAddress) {
        if (setBadAddress) state_.cop0[8] = badAddress;
        state_.cop0[13] = (state_.cop0[13] & ~0x8000007cu) | (std::uint32_t(code) << 2u) |
            (state_.delaySlot ? 0x80000000u : 0u);
        state_.cop0[14] = state_.delaySlot ? state_.pc - 4u : state_.pc;
        state_.cop0[12] = (state_.cop0[12] & ~0x3fu) | ((state_.cop0[12] << 2u) & 0x3fu);
        state_.pc = (state_.cop0[12] & 0x00400000u) ? 0xbfc00180u : 0x80000080u;
        state_.nextPc = state_.pc + 4u;
        state_.delaySlot = false;
        pendingRegister_ = 0;
        return Result::Exception;
    }
    Result memoryFailure(const StorylandPs2IopBus& bus, std::uint32_t address, unsigned code, bool) {
        state_.faultAddress = address;
        if (bus.isUnsupportedDeviceAddress(address)) return Result::UnsupportedDevice;
        return exception(code, address, true);
    }
    State state_{};
    unsigned pendingRegister_ = 0;
    std::uint32_t pendingValue_ = 0;
};
