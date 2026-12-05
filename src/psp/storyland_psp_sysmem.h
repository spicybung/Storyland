#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_thread.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// Bounded user-partition model for the experimental PSP interpreter. Free
// extents exclude all modeled images, reservations, stacks and nonzero RAM;
// firmware-owned and zero-filled guest-managed reservations are not known.
class StorylandPspSysMem {
public:
    enum class Result { Unhandled, Completed, Failed };
    static constexpr std::uint32_t UserBegin = 0x08800000u;
    static constexpr std::uint32_t UserEnd = 0x0a000000u;
    static constexpr std::uint32_t Alignment = 256u;

    explicit StorylandPspSysMem(std::uint32_t begin = UserBegin, std::uint32_t end = UserEnd)
        : begin_(begin), end_(end) {}

    void reset() { blocks_.clear(); nextId_ = 0x10000000u; }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu, StorylandPspBus& bus,
                StorylandPspElfImage& image, const StorylandPspExperimentalKernel& kernel,
                std::string& error) {
        if (imported.library != "SysMemUserForUser") return Result::Unhandled;
        switch (imported.nid) {
        case 0xa291f107u: return query(cpu, bus, image, kernel, false, error);
        case 0xf919f628u: return query(cpu, bus, image, kernel, true, error);
        case 0x237dbd4fu: return allocate(cpu, bus, image, kernel, error);
        case 0x9d9a5ba1u: return head(cpu, error);
        case 0xb6d61d02u: return release(cpu, bus, image, error);
        default: return Result::Unhandled;
        }
    }

private:
    struct Range { std::uint32_t begin = 0, end = 0; };
    struct Block { std::uint32_t id = 0, begin = 0, size = 0; };

    static Result done(StorylandPspCpu& cpu, std::uint32_t result, std::string& error) {
        cpu.returnFromHostFunction(result);
        error.clear();
        return Result::Completed;
    }

    bool freeRanges(const StorylandPspBus& bus, const StorylandPspElfImage& image,
                    const StorylandPspExperimentalKernel& kernel, std::vector<Range>& result,
                    std::string& error) const {
        if (begin_ < UserBegin || end_ > UserEnd || end_ <= begin_ ||
            (begin_ & (Alignment - 1u)) || (end_ & (Alignment - 1u)) ||
            !bus.canAccessRamRange(begin_, end_ - begin_)) {
            error = "Invalid PSP user partition range."; return false;
        }
        std::vector<Range> occupied;
        const auto add = [&](std::uint32_t address, std::uint64_t size) {
            const std::uint64_t start = address & 0x1fffffffu;
            const auto finish = start + size;
            if (start >= end_ || finish <= begin_ || !size) return;
            const auto lo = std::max<std::uint64_t>(begin_, start) & ~std::uint64_t(Alignment - 1u);
            const auto hi = std::min<std::uint64_t>(end_, (finish + Alignment - 1u) & ~std::uint64_t(Alignment - 1u));
            if (lo < hi) occupied.push_back({std::uint32_t(lo), std::uint32_t(hi)});
        };
        for (const auto& segment : image.segments) add(segment.address, segment.memorySize);
        if (kernel.rootStackTop > kernel.rootStackBottom)
            add(kernel.rootStackBottom, kernel.rootStackTop - kernel.rootStackBottom);
        for (const auto& thread : kernel.threads)
            if (!thread.deleted && thread.stackTop > thread.stackBottom)
                add(thread.stackBottom, thread.stackTop - thread.stackBottom);
        std::sort(occupied.begin(), occupied.end(), [](const Range& a, const Range& b) { return a.begin < b.begin; });
        std::vector<Range> merged;
        for (const auto& range : occupied) {
            if (merged.empty() || range.begin > merged.back().end) merged.push_back(range);
            else merged.back().end = std::max(merged.back().end, range.end);
        }
        result.clear();
        std::size_t interval = 0;
        bool open = false;
        for (std::uint32_t address = begin_; address < end_; address += Alignment) {
            while (interval < merged.size() && merged[interval].end <= address) ++interval;
            bool free = interval == merged.size() || merged[interval].begin >= address + Alignment;
            if (free) {
                for (unsigned offset = 0; offset < Alignment; offset += 4) {
                    std::uint32_t value = 0;
                    if (!bus.read32(address + offset, value)) { error = "Cannot inspect PSP partition RAM."; return false; }
                    if (value) { free = false; break; }
                }
            }
            if (free && !open) { result.push_back({address, address + Alignment}); open = true; }
            else if (free) result.back().end = address + Alignment;
            else open = false;
        }
        error.clear();
        return true;
    }

    Result query(StorylandPspCpu& cpu, const StorylandPspBus& bus, const StorylandPspElfImage& image,
                 const StorylandPspExperimentalKernel& kernel, bool total, std::string& error) const {
        std::vector<Range> ranges;
        if (!freeRanges(bus, image, kernel, ranges, error)) return Result::Failed;
        std::uint32_t value = 0;
        for (const auto& range : ranges) {
            const auto size = range.end - range.begin;
            value = total ? value + size : std::max(value, size);
        }
        return done(cpu, value, error);
    }

    Result allocate(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspElfImage& image,
                    const StorylandPspExperimentalKernel& kernel, std::string& error) {
        const auto partition = cpu.gpr[4], name = cpu.gpr[5], type = cpu.gpr[6], size = cpu.gpr[7];
        if (partition != 2 || type > 2 || !size || size > UserEnd - UserBegin ||
            blocks_.size() >= 1024 || nextId_ >= 0x20000000u) {
            error = "Unsupported PSP partition allocation request."; return Result::Failed;
        }
        bool terminated = false;
        for (std::uint32_t i = 0; i < 32; ++i) {
            std::uint8_t byte = 0;
            if (std::uint64_t(name) + i > 0xffffffffu || !bus.read8(name + i, byte)) break;
            if (!byte) { terminated = true; break; }
        }
        if (!terminated) { error = "Invalid PSP memory block name."; return Result::Failed; }
        const auto rounded = std::uint32_t((std::uint64_t(size) + Alignment - 1u) & ~std::uint64_t(Alignment - 1u));
        const auto rawAddress = cpu.gpr[8]; // PSP EABI fifth argument.
        const auto requested = rawAddress & 0x1fffffffu;
        const auto segment = rawAddress & 0xe0000000u;
        if (type == 2 && ((segment != 0 && segment != 0x40000000u && segment != 0x80000000u && segment != 0xa0000000u) ||
                          (requested & (Alignment - 1u)))) {
            error = "Unsupported PSP fixed memory block address."; return Result::Failed;
        }
        std::vector<Range> ranges;
        if (!freeRanges(bus, image, kernel, ranges, error)) return Result::Failed;
        std::uint32_t selected = 0;
        for (const auto& range : ranges) {
            if (range.end - range.begin < rounded) continue;
            if (type == 0) { selected = range.begin; break; }
            if (type == 1) selected = range.end - rounded;
            else if (requested >= range.begin && std::uint64_t(requested) + rounded <= range.end) {
                selected = requested; break;
            }
        }
        if (!selected) return done(cpu, 0x800200d9u, error);
        image.segments.push_back({selected, 0, rounded, 0, 0});
        blocks_.push_back({nextId_, selected, rounded});
        return done(cpu, nextId_++, error);
    }

    Result head(StorylandPspCpu& cpu, std::string& error) const {
        for (const auto& block : blocks_) if (block.id == cpu.gpr[4]) return done(cpu, block.begin, error);
        error = "Unknown PSP memory block ID."; return Result::Failed;
    }

    Result release(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspElfImage& image, std::string& error) {
        const auto block = std::find_if(blocks_.begin(), blocks_.end(), [&cpu](const Block& item) { return item.id == cpu.gpr[4]; });
        if (block == blocks_.end()) { error = "Unknown PSP memory block ID."; return Result::Failed; }
        const auto segment = std::find_if(image.segments.begin(), image.segments.end(), [block](const StorylandPspElfSegment& item) {
            return item.address == block->begin && item.memorySize == block->size &&
                   item.fileSize == 0 && item.flags == 0 && item.fileOffset == 0;
        });
        if (segment == image.segments.end() || !bus.canAccessRamRange(block->begin, block->size)) {
            error = "PSP memory block reservation is missing."; return Result::Failed;
        }
        const std::vector<std::uint8_t> zero(block->size, 0);
        if (!bus.loadBytes(block->begin, zero.data(), zero.size())) {
            error = "Cannot clear the released PSP memory block."; return Result::Failed;
        }
        image.segments.erase(segment);
        blocks_.erase(block);
        return done(cpu, 0, error);
    }

    std::uint32_t begin_, end_;
    std::vector<Block> blocks_;
    std::uint32_t nextId_ = 0x10000000u;
};
