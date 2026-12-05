#pragma once

#include "storyland_psp_guest_reservations.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// Bounded FPL support backed by explicitly reserved guest RAM. Contention
// waits, callbacks during waits, high-address allocation and other partitions
// are not yet modeled. The allocator cannot discover a guest's private heap.
class StorylandPspFpl {
public:
    enum class Result { Unhandled, Completed, Failed };
    void reset() { pools_.clear(); nextId_ = 0x50000000u; }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspElfImage& image,
                const StorylandPspExperimentalKernel& kernel,
                StorylandPspGuestReservations& reservations, std::string& error) {
        if (imported.library != "ThreadManForUser") return Result::Unhandled;
        switch (imported.nid) {
        case 0xc07bb470u: return create(cpu, bus, image, kernel, reservations, error);
        case 0xed1410e0u: return remove(cpu, bus, image, reservations, error);
        case 0xd979e9bfu: case 0xe7282cb6u: return allocate(cpu, bus, true, error);
        case 0x623ae665u: return allocate(cpu, bus, false, error);
        case 0xf6414a71u: return free(cpu, bus, error);
        default: return Result::Unhandled;
        }
    }

private:
    struct Pool {
        std::uint32_t address = 0, stride = 0;
        std::vector<bool> allocated;
    };
    static Result done(StorylandPspCpu& cpu, std::uint32_t result, std::string& error) {
        cpu.returnFromHostFunction(result);
        error.clear();
        return Result::Completed;
    }
    Result create(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspElfImage& image,
                  const StorylandPspExperimentalKernel& kernel,
                  StorylandPspGuestReservations& reservations, std::string& error) {
        const std::uint32_t name = cpu.gpr[4], partition = cpu.gpr[5], attr = cpu.gpr[6];
        const std::uint32_t blockSize = cpu.gpr[7], blocks = cpu.gpr[8], options = cpu.gpr[9];
        if (!name) return done(cpu, 0x80020190u, error);
        bool terminated = false;
        for (std::uint32_t i = 0; i < 32; ++i) {
            std::uint8_t c = 0;
            if (std::uint64_t(name) + i > 0xffffffffu || !bus.read8(name + i, c)) {
                error = "Invalid PSP fixed pool name pointer."; return Result::Failed;
            }
            if (!c) { terminated = true; break; }
        }
        if (!terminated) { error = "PSP fixed pool name is not terminated within 32 bytes."; return Result::Failed; }
        if (partition != 2u) { error = "Unsupported PSP fixed pool memory partition."; return Result::Failed; }
        if (attr != 0 && attr != 0x100u) { error = "Unsupported PSP fixed pool attributes."; return Result::Failed; }
        std::uint32_t alignment = 4;
        if (options) {
            std::uint32_t size = 0;
            if ((options & 3u) || !bus.read32(options, size)) {
                error = "Invalid PSP fixed pool options pointer."; return Result::Failed;
            }
            if (size != 4u && size != 8u) { error = "Unsupported PSP fixed pool options size."; return Result::Failed; }
            if (size == 8u) {
                if (options > 0xfffffffbu || !bus.read32(options + 4u, alignment)) {
                    error = "Invalid PSP fixed pool alignment pointer."; return Result::Failed;
                }
                if (!alignment) alignment = 4;
                if (alignment < 4 || alignment > 4096 || (alignment & (alignment - 1u)))
                    return done(cpu, 0x800200d2u, error);
            }
        }
        if (!blockSize || !blocks) return done(cpu, 0x800201b7u, error);
        if (blocks > 65536u || pools_.size() >= 1024 || nextId_ >= 0x60000000u) {
            error = "PSP fixed pool exceeds supported object limits."; return Result::Failed;
        }
        const auto stride64 = (std::uint64_t(blockSize) + alignment - 1u) & ~std::uint64_t(alignment - 1u);
        const auto total = stride64 * blocks;
        if (stride64 > 0xffffffffu || total > 16u * 1024u * 1024u)
            return done(cpu, 0x80020190u, error);
        std::uint32_t address = 0;
        if (!reservations.reserve(bus, image, kernel, std::uint32_t(total), alignment,
                                  0x08800000u, 0x0a000000u, address, error)) {
            if (error == "No known-unused PSP RAM is available for this reservation.")
                return done(cpu, 0x80020190u, error);
            return Result::Failed;
        }
        Pool pool;
        pool.address = address;
        pool.stride = std::uint32_t(stride64);
        pool.allocated.resize(blocks, false);
        const auto id = nextId_++;
        pools_.emplace(id, std::move(pool));
        return done(cpu, id, error);
    }
    Result allocate(StorylandPspCpu& cpu, StorylandPspBus& bus, bool wait, std::string& error) {
        const auto it = pools_.find(cpu.gpr[4]);
        if (it == pools_.end()) return done(cpu, 0x8002019du, error);
        const auto output = cpu.gpr[5];
        if ((output & 3u) || !bus.canAccessRamRange(output, 4)) {
            error = "Invalid PSP fixed pool allocation output."; return Result::Failed;
        }
        if (wait && cpu.gpr[6] && ((cpu.gpr[6] & 3u) || !bus.canAccessRamRange(cpu.gpr[6], 4))) {
            error = "Invalid PSP fixed pool timeout pointer."; return Result::Failed;
        }
        auto& pool = it->second;
        const auto freeBlock = std::find(pool.allocated.begin(), pool.allocated.end(), false);
        if (freeBlock == pool.allocated.end()) {
            if (!wait) return done(cpu, 0x800201a7u, error);
            error = "Blocking PSP fixed pool allocation is not implemented."; return Result::Failed;
        }
        const auto index = std::size_t(freeBlock - pool.allocated.begin());
        const auto address = pool.address + std::uint32_t(index * pool.stride);
        if (!bus.write32(output, address)) { error = "Cannot write PSP fixed pool result."; return Result::Failed; }
        pool.allocated[index] = true;
        return done(cpu, 0, error);
    }
    Result free(StorylandPspCpu& cpu, const StorylandPspBus& bus, std::string& error) {
        const auto it = pools_.find(cpu.gpr[4]);
        if (it == pools_.end()) return done(cpu, 0x8002019du, error);
        auto& pool = it->second;
        if (!bus.canAccessRamRange(cpu.gpr[5], 1)) return done(cpu, 0x800201b6u, error);
        const auto address = cpu.gpr[5] & 0x1fffffffu;
        if (address < pool.address) return done(cpu, 0x800201b6u, error);
        const auto delta = address - pool.address;
        if (delta % pool.stride != 0 || delta / pool.stride >= pool.allocated.size() ||
            !pool.allocated[delta / pool.stride]) return done(cpu, 0x800201b6u, error);
        pool.allocated[delta / pool.stride] = false;
        return done(cpu, 0, error);
    }
    Result remove(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspElfImage& image,
                  StorylandPspGuestReservations& reservations, std::string& error) {
        const auto it = pools_.find(cpu.gpr[4]);
        if (it == pools_.end()) return done(cpu, 0x8002019du, error);
        if (!reservations.release(bus, image, it->second.address, error)) return Result::Failed;
        pools_.erase(it);
        return done(cpu, 0, error);
    }
    std::unordered_map<std::uint32_t, Pool> pools_;
    std::uint32_t nextId_ = 0x50000000u;
};
