#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

#include <array>
#include <cstdint>
#include <string>

// A single guest function call made by a host service, such as a PSP MPEG
// ring-buffer fill callback. The scheduler may suspend its owner during an
// ordinary event-flag wait. Nested service calls are not yet supported.
class StorylandPspGuestCall {
public:
    enum class Result { Unhandled, Completed, Failed };
    static constexpr std::uint32_t ReturnAddress = 0x01000020u;

    bool active() const { return active_; }
    std::uint32_t owner() const { return owner_; }
    bool activeOn(std::uint32_t thread) const { return active_ && owner_ == thread; }

    void reset() { active_ = false; owner_ = 0; }

    bool start(StorylandPspCpu& cpu, const StorylandPspBus& bus,
               std::uint32_t ownerThread, std::uint32_t entry,
               const std::array<std::uint32_t, 3>& arguments, std::string& error) {
        if (active_) { error = "Nested PSP guest service callbacks are not implemented."; return false; }
        if (!ownerThread || (entry & 3u) || !bus.canAccessRamRange(entry, 4)) {
            error = "Invalid PSP guest service callback address or owner."; return false;
        }
        ownerContext_ = cpu;
        ownerContext_.returnFromHostFunction(0);
        owner_ = ownerThread;
        active_ = true;
        cpu.gpr[31] = entry;
        cpu.returnFromHostFunction(cpu.gpr[2]);
        cpu.gpr[4] = arguments[0];
        cpu.gpr[5] = arguments[1];
        cpu.gpr[6] = arguments[2];
        cpu.gpr[25] = entry;
        cpu.gpr[31] = ReturnAddress;
        error.clear();
        return true;
    }

    Result returned(StorylandPspCpu& cpu, std::uint32_t currentThread,
                    std::uint32_t& result, std::string& error) {
        if (cpu.pc != ReturnAddress) return Result::Unhandled;
        if (!active_ || currentThread != owner_) {
            error = "PSP guest service callback returned on an unexpected thread.";
            return Result::Failed;
        }
        const auto guestResult = cpu.gpr[2];
        ownerContext_.instructions = cpu.instructions;
        cpu = ownerContext_;
        cpu.gpr[2] = guestResult;
        result = guestResult;
        reset();
        error.clear();
        return Result::Completed;
    }

    bool forbids(const StorylandPspImport& imported) const {
        if (!active_) return false;
        if (imported.library == "ThreadManForUser") {
            switch (imported.nid) {
            case 0xceadeb47u: case 0x68da9e36u: // delay
            case 0x278c0df5u: case 0x840e8133u: // wait for thread
            case 0x9ace131eu: case 0x82826f70u: // sleep
            case 0x4e3a1105u: case 0x6d212bacu: // wait on semaphore
            case 0x402fcf22u: case 0x328c546au: // wait on event flags
            case 0xd979e9bfu: case 0xe7282cb6u: // wait for a fixed-pool block
            case 0xaa73c935u: case 0x809ce29bu: // exit thread
            case 0x349d6d6cu: // nested callback dispatch
                return true;
            default: return false;
            }
        }
        if (imported.library == "sceDisplay") {
            switch (imported.nid) {
            case 0x36cdfadeu: case 0x8eb9ec49u: // vblank wait
            case 0x984c27e7u: case 0x46f186c3u: // vblank start wait
                return true;
            default: return false;
            }
        }
        return false;
    }

private:
    StorylandPspCpu ownerContext_;
    std::uint32_t owner_ = 0;
    bool active_ = false;
};
