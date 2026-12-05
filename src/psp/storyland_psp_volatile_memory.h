#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_thread.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>

// PSP volatile partition is shared per process, not a thread-owned mutex.
// The lock excludes other modeled reservations. Suspend, utilities, hardware
// eviction and waiting for a held lock are not emulated yet.
class StorylandPspVolatileMemory {
public:
    enum class Result { Unhandled, Completed, Failed };
    enum class Reservation { Acquired, Busy, Failed };
    static constexpr std::uint32_t Base = 0x08400000u;
    static constexpr std::uint32_t Size = 0x00400000u;

    // Call only when discarding/resetting the associated ELF image and bus.
    void reset() { locked_ = false; utilityOwned_ = false; }
    bool locked() const { return locked_; }

    Reservation reserveForUtility(StorylandPspBus& bus, StorylandPspElfImage& image,
                                  const StorylandPspExperimentalKernel& kernel, std::string& error) {
        if (locked_) return Reservation::Busy;
        StorylandPspCpu caller;
        caller.gpr[4] = 0; caller.gpr[5] = 0; caller.gpr[6] = 0;
        if (call({"sceSuspendForUser", 0x3e0271d3u, 0}, caller, bus, image, kernel, error) != Result::Completed ||
            caller.gpr[2] != 0) return Reservation::Failed;
        utilityOwned_ = true;
        return Reservation::Acquired;
    }
    bool releaseForUtility(StorylandPspBus& bus, StorylandPspElfImage& image,
                           const StorylandPspExperimentalKernel& kernel, std::string& error) {
        if (!utilityOwned_ || !locked_) { error = "PSP utility volatile reservation is missing."; return false; }
        utilityOwned_ = false;
        StorylandPspCpu caller;
        caller.gpr[4] = 0;
        const auto result = call({"sceSuspendForUser", 0xa569e425u, 0}, caller, bus, image, kernel, error);
        if (result != Result::Completed || caller.gpr[2] != 0) { utilityOwned_ = true; return false; }
        return true;
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspElfImage& image,
                const StorylandPspExperimentalKernel& kernel, std::string& error) {
        if (imported.library != "sceSuspendForUser") return Result::Unhandled;
        const bool lock = imported.nid == 0x3e0271d3u;
        const bool tryLock = imported.nid == 0xa14f40b2u;
        const bool unlock = imported.nid == 0xa569e425u;
        if (!lock && !tryLock && !unlock) return Result::Unhandled;
        if (cpu.gpr[4] != 0) return done(cpu, 0x80000107u, error);
        if (unlock) {
            if (utilityOwned_) { error = "Unlocking PSP volatile memory held by a utility is not implemented."; return Result::Failed; }
            if (!locked_) return done(cpu, 0x800201aeu, error);
            const auto it = std::find_if(image.segments.begin(), image.segments.end(),
                [](const StorylandPspElfSegment& segment) {
                    return segment.address == Base && segment.memorySize == Size &&
                           segment.fileSize == 0 && segment.flags == 0 &&
                           segment.fileOffset == std::numeric_limits<std::size_t>::max();
                });
            if (it == image.segments.end()) {
                error = "The PSP volatile memory reservation is missing."; return Result::Failed;
            }
            image.segments.erase(it);
            locked_ = false;
            return done(cpu, 0, error);
        }
        const auto outAddress = cpu.gpr[5], outSize = cpu.gpr[6];
        if ((outAddress && ((outAddress & 3u) || !bus.canAccessRamRange(outAddress, 4))) ||
            (outSize && ((outSize & 3u) || !bus.canAccessRamRange(outSize, 4)))) {
            error = "Invalid PSP volatile memory output pointer."; return Result::Failed;
        }
        if (locked_) {
            if (tryLock) return done(cpu, 0x802b0200u, error);
            error = "Waiting for PSP volatile memory is not implemented."; return Result::Failed;
        }
        const auto overlaps = [](std::uint64_t begin, std::uint64_t end) {
            return begin < std::uint64_t(Base) + Size && Base < end;
        };
        for (const auto& segment : image.segments) {
            const auto begin = std::uint64_t(segment.address & 0x1fffffffu);
            if (overlaps(begin, begin + segment.memorySize)) {
                error = "PSP volatile memory overlaps an existing guest allocation."; return Result::Failed;
            }
        }
        if (kernel.rootStackTop > kernel.rootStackBottom &&
            overlaps(kernel.rootStackBottom & 0x1fffffffu, kernel.rootStackTop & 0x1fffffffu)) {
            error = "PSP volatile memory overlaps the root thread stack."; return Result::Failed;
        }
        for (const auto& thread : kernel.threads) {
            if (!thread.deleted && thread.stackTop > thread.stackBottom &&
                overlaps(thread.stackBottom & 0x1fffffffu, thread.stackTop & 0x1fffffffu)) {
                error = "PSP volatile memory overlaps a thread stack."; return Result::Failed;
            }
        }
        image.segments.push_back({Base, 0, Size, 0, std::numeric_limits<std::size_t>::max()});
        if ((outAddress && !bus.write32(outAddress, Base)) || (outSize && !bus.write32(outSize, Size))) {
            image.segments.pop_back();
            error = "Cannot write PSP volatile memory outputs."; return Result::Failed;
        }
        locked_ = true;
        return done(cpu, 0, error);
    }
private:
    static Result done(StorylandPspCpu& cpu, std::uint32_t result, std::string& error) {
        cpu.returnFromHostFunction(result); error.clear(); return Result::Completed;
    }
    bool locked_ = false, utilityOwned_ = false;
};
