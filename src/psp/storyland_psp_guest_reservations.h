#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_thread.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

// Experimental reservations in emulated RAM. The range is chosen by the
// caller; this is not the PSP kernel partition allocator or memory protection.
class StorylandPspGuestReservations {
public:
    // Call only when the corresponding bus and image are also being reset.
    void reset() { allocations_.clear(); }

    bool reserve(StorylandPspBus& bus, StorylandPspElfImage& image,
                 const StorylandPspExperimentalKernel& kernel, std::uint32_t size,
                 std::uint32_t alignment, std::uint32_t rangeBegin, std::uint32_t rangeEnd,
                 std::uint32_t& address, std::string& error) {
        if (!size || size > 16u * 1024u * 1024u || !alignment || (alignment & (alignment - 1u)) ||
            alignment > 4096 || rangeEnd <= rangeBegin || allocations_.size() >= 1024 ||
            rangeEnd > 0x20000000u ||
            !bus.canAccessRamRange(rangeBegin, std::size_t(rangeEnd - rangeBegin))) {
            error = "Invalid PSP guest reservation request."; return false;
        }
        const auto align = [alignment](std::uint64_t value) {
            return (value + alignment - 1u) & ~std::uint64_t(alignment - 1u);
        };
        const auto skipOverlap = [](std::uint64_t begin, std::uint64_t end,
                                    std::uint64_t usedBegin, std::uint64_t usedEnd,
                                    std::uint64_t& next) {
            if (begin < usedEnd && usedBegin < end) {
                next = std::max(next, usedEnd);
                return true;
            }
            return false;
        };
        std::uint64_t candidate = align(rangeBegin);
        while (candidate + size <= rangeEnd) {
            const std::uint64_t end = candidate + size;
            std::uint64_t next = candidate;
            bool occupied = false;
            for (const auto& segment : image.segments) {
                const auto begin = std::uint64_t(segment.address & 0x1fffffffu);
                occupied |= skipOverlap(candidate, end, begin, begin + segment.memorySize, next);
            }
            if (kernel.rootStackTop > kernel.rootStackBottom)
                occupied |= skipOverlap(candidate, end, kernel.rootStackBottom & 0x1fffffffu,
                                        kernel.rootStackTop & 0x1fffffffu, next);
            for (const auto& thread : kernel.threads) {
                if (!thread.deleted && thread.stackTop > thread.stackBottom)
                    occupied |= skipOverlap(candidate, end, thread.stackBottom & 0x1fffffffu,
                                            thread.stackTop & 0x1fffffffu, next);
            }
            if (occupied) { candidate = align(next); continue; }
            for (std::uint64_t current = candidate; current < end; ++current) {
                std::uint8_t byte = 0;
                if (!bus.read8(std::uint32_t(current), byte)) {
                    error = "Cannot inspect PSP reservation memory."; return false;
                }
                if (byte) { next = current + 1u; occupied = true; break; }
            }
            if (occupied) { candidate = align(next); continue; }
            const auto selected = std::uint32_t(candidate);
            image.segments.push_back({selected, 0, size, 0, 0});
            allocations_.push_back({selected, size});
            address = selected;
            error.clear();
            return true;
        }
        error = "No known-unused PSP RAM is available for this reservation.";
        return false;
    }

    bool release(StorylandPspBus& bus, StorylandPspElfImage& image,
                 std::uint32_t address, std::string& error) {
        const auto allocation = std::find_if(allocations_.begin(), allocations_.end(),
            [address](const Allocation& item) { return item.address == address; });
        if (allocation == allocations_.end() || !bus.canAccessRamRange(address, allocation->size)) {
            error = "Unknown PSP guest reservation."; return false;
        }
        const auto segment = std::find_if(image.segments.begin(), image.segments.end(),
            [allocation](const StorylandPspElfSegment& item) {
                return item.address == allocation->address && item.memorySize == allocation->size &&
                       item.fileSize == 0 && item.flags == 0 && item.fileOffset == 0;
            });
        if (segment == image.segments.end()) { error = "PSP guest reservation is not recorded."; return false; }
        // Wipe only the explicitly owned extent, so later safe scans can reuse it.
        std::vector<std::uint8_t> zero(allocation->size, 0);
        if (!bus.loadBytes(address, zero.data(), zero.size())) {
            error = "Cannot clear PSP guest reservation."; return false;
        }
        image.segments.erase(segment);
        allocations_.erase(allocation);
        error.clear();
        return true;
    }

private:
    struct Allocation { std::uint32_t address = 0, size = 0; };
    std::vector<Allocation> allocations_;
};
