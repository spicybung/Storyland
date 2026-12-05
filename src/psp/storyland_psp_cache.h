#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

#include <cstdint>
#include <string>

// CPU cached and uncached aliases share one backing store in StorylandPspBus.
// GE texture fetches are synchronous and read the same store. Thus writeback
// has no pending data to copy; this does not emulate dirty lines, invalidation
// side effects, cache timing, or the PSP hardware's cache coherence hazards.
// The SDK declares these maintenance functions void. Successful calls retain
// the guest return register; actual hardware v0 behavior is not established.
class StorylandPspCache {
public:
    enum class Result { Unhandled, Completed, Failed };
    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                const StorylandPspBus& bus, std::string& error) const {
        if (imported.library != "UtilsForUser") return Result::Unhandled;
        switch (imported.nid) {
        case 0x79d1c3fau: // sceKernelDcacheWritebackAll
        case 0xb435dec5u: // sceKernelDcacheWritebackInvalidateAll
            return done(cpu, cpu.gpr[2], error);
        case 0x3ee30821u: // sceKernelDcacheWritebackRange
        case 0x34b9fa9eu: // sceKernelDcacheWritebackInvalidateRange
        case 0xbfa98062u: // sceKernelDcacheInvalidateRange
            break;
        default: return Result::Unhandled;
        }
        const auto address = cpu.gpr[4], length = cpu.gpr[5];
        const bool invalidate = imported.nid == 0xbfa98062u;
        if (length & 0x80000000u)
            return done(cpu, invalidate ? 0x800200d3u : 0x80000104u, error);
        if (!length) return done(cpu, cpu.gpr[2], error);
        if (invalidate && ((address & 63u) || (length & 63u)))
            return done(cpu, 0x8002044cu, error);
        const std::uint64_t end = std::uint64_t(address) + length;
        if (end > 0x100000000ull) {
            error = "PSP cache range wraps the address space."; return Result::Failed;
        }
        const std::uint64_t physical = address & 0x1fffffffu;
        const auto within = [physical, length](std::uint32_t base, std::size_t capacity) {
            return physical >= base && physical - base <= capacity &&
                   length <= capacity - (physical - base);
        };
        if (!within(StorylandPspBus::RamBase, StorylandPspBus::RamSize) &&
            !within(StorylandPspBus::VramBase, StorylandPspBus::VramSize) &&
            !within(StorylandPspBus::ScratchBase, StorylandPspBus::ScratchSize)) {
            error = "PSP cache range crosses or leaves modeled memory."; return Result::Failed;
        }
        std::uint8_t first = 0, last = 0;
        if (!bus.read8(address, first) || !bus.read8(static_cast<std::uint32_t>(end - 1), last)) {
            error = "PSP cache range is outside modeled memory."; return Result::Failed;
        }
        return done(cpu, cpu.gpr[2], error);
    }
private:
    static Result done(StorylandPspCpu& cpu, std::uint32_t result, std::string& error) {
        cpu.returnFromHostFunction(result); error.clear(); return Result::Completed;
    }
};
