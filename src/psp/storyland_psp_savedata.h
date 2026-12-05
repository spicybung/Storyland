#pragma once

#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_volatile_memory.h"
#include "storyland_psp_savedata_storage.h"

#include <cstdint>
#include <limits>
#include <string>

class StorylandPspMemoryStick;

// Automatic local saves use Storyland's own format, not PSP save encryption.
// Dialog timing uses coarse estimates rather than measured hardware timing.
class StorylandPspSavedata {
public:
    enum class Result { Unhandled, Completed, Failed };
    enum class WorkerResult { Idle, Worked, Failed };
    static constexpr std::uint32_t ShutdownWorkerAddress = 0x01000060u;
    void reset() { auto* stick = memoryStick_; *this = StorylandPspSavedata{}; memoryStick_ = stick; }
    bool active() const { return state_ != 0; }
    bool hasCompletedSave() const { return hasCompletedSave_; }
    bool lastSaveDirectoryDurable() const { return lastSaveDirectoryDurable_; }
    void setMemoryStick(StorylandPspMemoryStick* stick) { memoryStick_ = stick; }
    void setMemoryStickPresent(bool present) { stickPresent_ = present; }
    bool tick(std::uint64_t cycles, StorylandPspBus& bus, StorylandPspElfImage& image,
              StorylandPspExperimentalKernel& kernel, StorylandPspVolatileMemory& memory,
              std::string& error) {
        return advance(cycles, bus, image, kernel, memory, error);
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspElfImage& image,
                StorylandPspExperimentalKernel& kernel, StorylandPspVolatileMemory& memory,
                std::uint64_t cycles, std::string& error) {
        if (imported.library != "sceUtility") return Result::Unhandled;
        const auto nid = imported.nid;
        if (nid != 0x50c4cd57u && nid != 0x8874dbe0u &&
            nid != 0xd4b95ffbu && nid != 0x9790b33cu) return Result::Unhandled;
        if (!advance(cycles, bus, image, kernel, memory, error)) return Result::Failed;
        if (nid == 0x50c4cd57u) {
            if (state_ != 0) return complete(cpu, 0x80110001u, error);
            const auto address = cpu.gpr[4];
            if ((address & 3u) || !bus.canAccessRamRange(address, 4))
                return complete(cpu, 0x80110002u, error);
            std::uint32_t size = 0, mode = 0;
            if (!bus.read32(address, size)) return complete(cpu, 0x80110002u, error);
            if (size != 0x5c8u && size != 0x5dcu && size != 0x600u)
                return complete(cpu, 0x80110004u, error);
            if (!bus.canAccessRamRange(address, size) || !bus.read32(address + 0x30u, mode))
                return complete(cpu, 0x80110002u, error);
            if (mode != 0 && mode != 1 && mode != 8) {
                error = "This PSP savedata operation is not implemented.";
                return Result::Failed;
            }
            request_ = address; requestSize_ = size; requestMode_ = mode;
            state_ = 1;
            waitingForMemory_ = true;
            if (!advance(cycles, bus, image, kernel, memory, error)) {
                state_ = 0; request_ = requestSize_ = 0; waitingForMemory_ = false;
                return Result::Failed;
            }
            return complete(cpu, 0, error);
        }
        if (nid == 0x8874dbe0u) return complete(cpu, state_, error);
        if (nid == 0xd4b95ffbu) {
            if (state_ != 2) return complete(cpu, 0x80110001u, error);
            std::uint32_t size = 0, mode = 0;
            if (!bus.canAccessRamRange(request_, requestSize_) || !bus.read32(request_, size) ||
                !bus.read32(request_+0x30u, mode) || size != requestSize_ || mode != requestMode_) {
                error = "PSP savedata request changed or became inaccessible.";
                return Result::Failed;
            }
            std::uint32_t operationResult = 0;
            if (mode == 8) {
                if (!stickPresent_ || !memoryStick_ || !memoryStick_->mounted()) operationResult = 0x801103c1u;
                else if (!sizesOperation(bus, operationResult, error)) return Result::Failed;
            } else if (!stickPresent_ || !memoryStick_ || !memoryStick_->mounted()) {
                operationResult = mode == 0 ? 0x80110301u : 0x80110381u;
            } else {
                operationResult = automaticOperation(bus, mode == 1);
            }
            if (!bus.write32(request_+0x1cu, operationResult)) {
                error = "Cannot write PSP savedata result.";
                return Result::Failed;
            }
            state_ = 3;
            return complete(cpu, 0, error);
        }
        if (state_ != 3) return complete(cpu, 0x80110001u, error);
        std::uint32_t graphics = 0, access = 0;
        if (!bus.read32(request_ + 0x0cu, graphics) || !bus.read32(request_ + 0x10u, access) ||
            graphics < 8 || graphics > 119 || access < 8 || access > 119) {
            error = "Unsupported PSP savedata shutdown worker priorities.";
            return Result::Failed;
        }
        if (!kernel.createUtilityWorker(ShutdownWorkerAddress, access, bus, image, workerId_)) {
            error = kernel.error; return Result::Failed;
        }
        workerPriorities_[0] = graphics; workerPriorities_[1] = graphics;
        workerPriorities_[2] = access; workerPriorities_[3] = access;
        workerPhase_ = 0; workerCycles_ = 0; workerStarted_ = false;
        state_ = 4;
        return complete(cpu, 0, error);
    }

    // The utility shutdown worker consumes CPU time rather than a passive
    // timer: lower-priority threads must not run until the worker yields.
    WorkerResult serviceShutdownWorker(StorylandPspCpu& cpu, StorylandPspBus& bus,
                                       StorylandPspElfImage& image,
                                       StorylandPspExperimentalKernel& kernel,
                                       StorylandPspVolatileMemory& memory,
                                       bool interruptActive, std::string& error) {
        if (state_ != 4 || !workerId_) return WorkerResult::Idle;
        StorylandPspExperimentalKernel::Thread* worker = nullptr;
        for (auto& thread : kernel.threads) if (thread.id == workerId_) { worker = &thread; break; }
        if (!worker || worker->finished || worker->deleted) {
            error = "PSP savedata shutdown worker disappeared."; return WorkerResult::Failed;
        }
        if (interruptActive) return WorkerResult::Idle;
        if (!kernel.interruptsEnabled) {
            if (kernel.currentThreadId == workerId_ && cpu.pc == ShutdownWorkerAddress) {
                error = "PSP utility worker cannot run with interrupts disabled."; return WorkerResult::Failed;
            }
            return WorkerResult::Idle;
        }
        if (kernel.currentThreadId != workerId_) {
            if (cpu.pc == StorylandPspExperimentalKernel::TimedWaitIdleAddress) {
                if (!kernel.schedule(cpu)) { error = kernel.error; return WorkerResult::Failed; }
                return WorkerResult::Worked;
            }
            if (worker->priority < kernel.currentPriority()) {
                if (!kernel.saveCurrentAndSchedule(cpu)) { error = kernel.error; return WorkerResult::Failed; }
                return WorkerResult::Worked;
            }
            return WorkerResult::Idle;
        }
        if (cpu.pc != ShutdownWorkerAddress) return WorkerResult::Idle;
        if (worker->priority && kernel.runnableAtOrAbove(worker->priority - 1, workerId_)) {
            if (!kernel.saveCurrentAndSchedule(cpu)) { error = kernel.error; return WorkerResult::Failed; }
            return WorkerResult::Worked;
        }
        if (!workerStarted_) {
            workerStarted_ = true;
            worker->priority = workerPriorities_[0];
            if (kernel.runnableAtOrAbove(worker->priority, workerId_) && !kernel.saveCurrentAndSchedule(cpu)) {
                error = kernel.error; return WorkerResult::Failed;
            }
            return WorkerResult::Worked;
        }
        if (workerPhase_ == 4) {
            if (ownsMemory_ && !memory.releaseForUtility(bus, image, kernel, error)) return WorkerResult::Failed;
            ownsMemory_ = false; state_ = 0; request_ = requestSize_ = requestMode_ = 0;
            worker->finished = true; worker->deleted = true; workerId_ = 0;
            if (!kernel.schedule(cpu) || cpu.halted) { error = kernel.error; return WorkerResult::Failed; }
            return WorkerResult::Worked;
        }
        if (kernel.virtualCycles == std::numeric_limits<std::uint64_t>::max()) {
            error = "PSP utility worker cycle counter overflow."; return WorkerResult::Failed;
        }
        ++kernel.virtualCycles;
        if (++workerCycles_ < 500u * 222u) return WorkerResult::Worked;
        workerCycles_ = 0;
        ++workerPhase_;
        worker->priority = workerPhase_ < 4 ? workerPriorities_[workerPhase_] : 32;
        if (kernel.runnableAtOrAbove(worker->priority, workerId_)) {
            if (!kernel.saveCurrentAndSchedule(cpu)) { error = kernel.error; return WorkerResult::Failed; }
        }
        return WorkerResult::Worked;
    }

private:
    bool sizesOperation(StorylandPspBus& bus, std::uint32_t& result, std::string& error) {
        if (requestSize_ < 0x5dcu) { error = "PSP savedata SIZES request is too short."; return false; }
        std::uint32_t freePointer = 0, dataPointer = 0, usedPointer = 0;
        if (!bus.read32(request_ + 0x5d0u, freePointer) || !bus.read32(request_ + 0x5d4u, dataPointer) ||
            !bus.read32(request_ + 0x5d8u, usedPointer)) {
            error = "Cannot read PSP savedata SIZES outputs."; return false;
        }
        // Per-slot SIZES requires interpreting imported PSP savedata metadata.
        if (dataPointer) { error = "PSP per-slot savedata SIZES is not implemented."; return false; }
        const auto validOutput = [&](std::uint32_t address, std::size_t length) {
            if (!address) return true;
            const auto start = std::uint64_t(address & 0x1fffffffu);
            const auto requestStart = std::uint64_t(request_ & 0x1fffffffu);
            return !(address & 3u) && bus.canAccessRamRange(address, length) &&
                !(start < requestStart + requestSize_ && requestStart < start + length);
        };
        if (!validOutput(freePointer, 20) || !validOutput(usedPointer, 28)) {
            error = "Invalid PSP savedata SIZES output range."; return false;
        }
        if (freePointer && usedPointer) {
            const auto first = std::uint64_t(freePointer & 0x1fffffffu);
            const auto second = std::uint64_t(usedPointer & 0x1fffffffu);
            if (first < second + 28 && second < first + 20) {
                error = "Overlapping PSP savedata SIZES outputs are unsupported."; return false;
            }
        }
        std::uint64_t freeBytes = 0;
        if (!memoryStick_->freeBytes(freeBytes)) { result = 0x801103c5u; return true; }
        constexpr std::uint64_t clusterSize = 32768u;
        std::uint64_t requiredClusters = 1; // PARAM.SFO allocation.
        for (const auto offset : {0x7cu, 0x58cu, 0x59cu, 0x5acu, 0x5bcu}) {
            std::uint32_t size = 0;
            if (!bus.read32(request_ + offset, size)) { error = "Cannot read PSP savedata sizes."; return false; }
            if (size) requiredClusters += (std::uint64_t(size) + clusterSize - 1) / clusterSize;
        }
        const auto cap = std::uint64_t(std::numeric_limits<std::int32_t>::max());
        const auto freeClusters = std::min(freeBytes / clusterSize, cap / 32u);
        const auto usedClusters = std::min(requiredClusters, cap / 32u);
        const auto writeText = [&](std::uint32_t address, std::uint64_t kb) {
            char text[8]{};
            if (kb >= 1024u) std::snprintf(text, sizeof(text), "%u MB", unsigned(std::min(kb / 1024u, std::uint64_t(9999))));
            else std::snprintf(text, sizeof(text), "%u KB", unsigned(kb));
            for (unsigned i = 0; i < 8; ++i) if (!bus.write8(address + i, std::uint8_t(text[i]))) return false;
            return true;
        };
        if (freePointer && (!bus.write32(freePointer, std::uint32_t(clusterSize)) ||
            !bus.write32(freePointer + 4, std::uint32_t(freeClusters)) ||
            !bus.write32(freePointer + 8, std::uint32_t(freeClusters * 32u)) ||
            !writeText(freePointer + 12, freeClusters * 32u))) {
            error = "Cannot write PSP savedata free space."; return false;
        }
        if (usedPointer && (!bus.write32(usedPointer, std::uint32_t(usedClusters)) ||
            !bus.write32(usedPointer + 4, std::uint32_t(usedClusters * 32u)) ||
            !writeText(usedPointer + 8, usedClusters * 32u) ||
            !bus.write32(usedPointer + 16, std::uint32_t(usedClusters * 32u)) ||
            !writeText(usedPointer + 20, usedClusters * 32u))) {
            error = "Cannot write PSP savedata required space."; return false;
        }
        result = 0;
        return true;
    }

    static bool readName(const StorylandPspBus& bus, std::uint32_t address, unsigned length,
                         std::string& value) {
        value.clear();
        for (unsigned i = 0; i < length; ++i) {
            std::uint8_t byte = 0;
            if (!bus.read8(address + i, byte)) return false;
            if (!byte) return true;
            value.push_back(char(byte));
        }
        return false;
    }

    std::uint32_t automaticOperation(StorylandPspBus& bus, bool save) {
        const std::uint32_t invalid = save ? 0x80110388u : 0x80110308u;
        const std::uint32_t access = save ? 0x80110385u : 0x80110305u;
        std::string game, slot, file;
        std::uint32_t address = 0, capacity = 0, size = 0;
        if (!readName(bus, request_ + 0x3cu, 13, game) ||
            !readName(bus, request_ + 0x4cu, 20, slot) ||
            !readName(bus, request_ + 0x64u, 13, file) ||
            !bus.read32(request_ + 0x74u, address) ||
            !bus.read32(request_ + 0x78u, capacity) ||
            !bus.read32(request_ + 0x7cu, size) ||
            !StorylandPspSavedataFormat::validComponent(game, 12) ||
            !StorylandPspSavedataFormat::validComponent(slot, 19, true) ||
            !StorylandPspSavedataFormat::validComponent(file, 12) ||
            capacity > StorylandPspSavedataFormat::MaximumDataSize ||
            (capacity && !bus.canAccessRamRange(address, capacity)) || (save && size > capacity)) return invalid;
        const auto physical = std::uint64_t(address & 0x1fffffffu);
        const auto requestPhysical = std::uint64_t(request_ & 0x1fffffffu);
        if (capacity && physical < requestPhysical + requestSize_ && requestPhysical < physical + capacity)
            return invalid;
        std::vector<std::uint8_t> data;
        if (save) {
            data.resize(size);
            for (std::uint32_t i = 0; i < size; ++i) if (!bus.read8(address + i, data[i])) return invalid;
            bool durable = false;
            const auto result = StorylandPspSavedataStorage::save(*memoryStick_, game, slot, file, data, &durable);
            if (result == StorylandPspSavedataStorage::Result::Ok) {
                hasCompletedSave_ = true;
                lastSaveDirectoryDurable_ = durable;
            }
            return result == StorylandPspSavedataStorage::Result::Ok ? 0u : access;
        }
        const auto result = StorylandPspSavedataStorage::load(*memoryStick_, game, slot, file, data);
        if (result == StorylandPspSavedataStorage::Result::Missing) return 0x80110307u;
        if (result == StorylandPspSavedataStorage::Result::Foreign) return 0x80110306u;
        if (result != StorylandPspSavedataStorage::Result::Ok) return access;
        if (data.size() > capacity || (data.size() && !bus.loadBytes(address, data.data(), data.size())) ||
            !bus.write32(request_ + 0x7cu, static_cast<std::uint32_t>(data.size()))) return invalid;
        return 0;
    }

    static std::uint64_t deadline(std::uint64_t start, std::uint64_t duration) {
        return start > std::numeric_limits<std::uint64_t>::max()-duration
            ? std::numeric_limits<std::uint64_t>::max() : start+duration;
    }
    bool advance(std::uint64_t cycles, StorylandPspBus& bus, StorylandPspElfImage& image,
                 StorylandPspExperimentalKernel& kernel, StorylandPspVolatileMemory& memory,
                 std::string& error) {
        if (state_ == 1 && waitingForMemory_) {
            const auto reservation = memory.reserveForUtility(bus, image, kernel, error);
            if (reservation == StorylandPspVolatileMemory::Reservation::Failed) return false;
            if (reservation == StorylandPspVolatileMemory::Reservation::Busy) return true;
            waitingForMemory_ = false;
            ownsMemory_ = true;
            deadline_ = deadline(cycles, 200000u * 222u);
        }
        if (cycles < deadline_) return true;
        if (state_ == 1) state_ = 2;
        return true;
    }
    static Result complete(StorylandPspCpu& cpu, std::uint32_t value, std::string& error) {
        cpu.returnFromHostFunction(value); error.clear(); return Result::Completed;
    }
    bool stickPresent_ = false, waitingForMemory_ = false, ownsMemory_ = false;
    bool hasCompletedSave_ = false, lastSaveDirectoryDurable_ = false;
    StorylandPspMemoryStick* memoryStick_ = nullptr;
    std::uint32_t state_ = 0, request_ = 0, requestSize_ = 0, requestMode_ = 0;
    std::uint32_t workerId_ = 0, workerPhase_ = 0, workerCycles_ = 0;
    bool workerStarted_ = false;
    std::uint32_t workerPriorities_[4]{};
    std::uint64_t deadline_ = 0;
};
