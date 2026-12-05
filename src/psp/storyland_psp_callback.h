#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <vector>

// Callback registration and explicit guest callback checks. Callback-enabled
// waits, nested dispatch and a shared PSP UID allocator are not yet modeled.
class StorylandPspCallbacks {
public:
    enum class Result { Unhandled, Completed, Failed };
    static constexpr std::uint32_t ReturnAddress = 0x01000010u;

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                const StorylandPspBus& bus, std::uint32_t currentThread,
                std::string& error) {
        if (imported.library != "ThreadManForUser") return Result::Unhandled;
        switch (imported.nid) {
        case 0xe81caf8fu: return create(cpu, bus, currentThread, error);
        case 0xedba5844u: return remove(cpu, error);
        case 0xc11ba8c4u: return notify(cpu, error);
        case 0xba4051d6u: return cancel(cpu, error);
        case 0x2a3d44ffu: return count(cpu, error);
        case 0x349d6d6cu: return check(cpu, currentThread, error);
        default: return Result::Unhandled;
        }
    }

    void reset() {
        callbacks_.clear(); nextId_ = 0x40000000u;
        pending_.clear(); pendingIndex_ = 0;
        active_ = false; activeOwner_ = 0; activeId_ = 0;
    }

    bool active() const { return active_; }

    bool exists(std::uint32_t id) const {
        return callbacks_.find(id) != callbacks_.end();
    }

    bool canNotifyCallback(std::uint32_t id, std::uint32_t additional) const {
        const auto callback = callbacks_.find(id);
        return callback != callbacks_.end() &&
            additional <= std::numeric_limits<std::uint32_t>::max() - callback->second.notifications;
    }

    bool notifyCallback(std::uint32_t id, std::uint32_t argument, std::string& error) {
        auto callback = callbacks_.find(id);
        if (callback == callbacks_.end()) {
            error = "Invalid PSP callback ID.";
            return false;
        }
        if (!canNotifyCallback(id, 1)) {
            error = "PSP callback notification count overflow is not implemented.";
            return false;
        }
        ++callback->second.notifications;
        callback->second.argument = argument;
        error.clear();
        return true;
    }

    bool hasOwner(std::uint32_t owner) const {
        for (const auto& callback : callbacks_) {
            if (callback.second.owner == owner) return true;
        }
        return false;
    }

    bool hasPending(std::uint32_t owner) const {
        for (const auto& callback : callbacks_) {
            if (callback.second.owner == owner && callback.second.notifications) return true;
        }
        return false;
    }

    // A callback-aware wait has already saved the guest's eventual return
    // context, so its return address and result must not be changed here.
    Result startForWait(StorylandPspCpu& cpu, std::uint32_t owner, std::string& error) {
        if (active_) { error = "Nested PSP callback dispatch is not implemented."; return Result::Failed; }
        pending_.clear();
        for (const auto& item : callbacks_) {
            if (item.second.owner == owner && item.second.notifications) pending_.push_back(item.first);
        }
        if (pending_.empty()) { error = "No PSP wait callback is pending."; return Result::Failed; }
        ownerContext_ = cpu;
        active_ = true;
        activeOwner_ = owner;
        pendingIndex_ = 0;
        if (!dispatchNext(cpu)) {
            active_ = false;
            activeOwner_ = 0;
            error = "The PSP wait callback notification disappeared.";
            return Result::Failed;
        }
        error.clear();
        return Result::Completed;
    }

    void retireOwner(std::uint32_t owner) {
        for (auto callback = callbacks_.begin(); callback != callbacks_.end();) {
            if (callback->second.owner == owner) callback = callbacks_.erase(callback);
            else ++callback;
        }
    }

    bool forbids(const StorylandPspImport& imported) const {
        if (!active_ || imported.library != "ThreadManForUser") return false;
        switch (imported.nid) {
        case 0xceadeb47u: // sceKernelDelayThread
        case 0x68da9e36u: // sceKernelDelayThreadCB
        case 0x278c0df5u: // sceKernelWaitThreadEnd
        case 0x840e8133u: // sceKernelWaitThreadEndCB
        case 0x9ace131eu: // sceKernelSleepThread
        case 0x82826f70u: // sceKernelSleepThreadCB
        case 0x4e3a1105u: // sceKernelWaitSema
        case 0x6d212bacu: // sceKernelWaitSemaCB
        case 0x402fcf22u: // sceKernelWaitEventFlag
        case 0x328c546au: // sceKernelWaitEventFlagCB
        case 0xd979e9bfu: // sceKernelAllocateFpl
        case 0xe7282cb6u: // sceKernelAllocateFplCB
        case 0xaa73c935u: // sceKernelExitThread
        case 0x809ce29bu: // sceKernelExitDeleteThread
            return true;
        default: return false;
        }
    }

    Result returned(StorylandPspCpu& cpu, std::uint32_t currentThread, std::string& error) {
        if (cpu.pc != ReturnAddress) return Result::Unhandled;
        if (!active_ || currentThread != activeOwner_) {
            error = "PSP callback returned on an unexpected thread.";
            return Result::Failed;
        }
        if (cpu.gpr[2] != 0) callbacks_.erase(activeId_);
        ownerContext_.instructions = cpu.instructions;
        cpu = ownerContext_;
        if (dispatchNext(cpu)) {
            error.clear();
            return Result::Completed;
        }
        active_ = false;
        activeOwner_ = activeId_ = 0;
        pending_.clear();
        pendingIndex_ = 0;
        error.clear();
        return Result::Completed;
    }

private:
    struct Callback {
        std::string name;
        std::uint32_t owner = 0;
        std::uint32_t function = 0;
        std::uint32_t common = 0;
        std::uint32_t notifications = 0;
        std::uint32_t argument = 0;
    };

    Result create(StorylandPspCpu& cpu, const StorylandPspBus& bus,
                  std::uint32_t currentThread, std::string& error) {
        if (!currentThread || callbacks_.size() >= 1024 || nextId_ > 0x7fffffffu ||
            (cpu.gpr[5] & 3u) || !bus.canAccessRamRange(cpu.gpr[5], 4)) {
            error = "Invalid or unsupported PSP callback creation arguments.";
            return Result::Failed;
        }
        std::string name;
        bool terminated = false;
        for (std::uint32_t i = 0; i < 32; ++i) {
            if (cpu.gpr[4] > 0xffffffffu - i) break;
            std::uint8_t value = 0;
            if (!bus.read8(cpu.gpr[4] + i, value)) break;
            if (!value) { terminated = true; break; }
            name.push_back(char(value));
        }
        if (!terminated) { error = "Cannot read the PSP callback name."; return Result::Failed; }
        const auto id = nextId_++;
        callbacks_.emplace(id, Callback{name, currentThread, cpu.gpr[5], cpu.gpr[6], 0, 0});
        cpu.returnFromHostFunction(id);
        error.clear();
        return Result::Completed;
    }

    Result remove(StorylandPspCpu& cpu, std::string& error) {
        if (!callbacks_.erase(cpu.gpr[4])) return missing(cpu, error);
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    Result notify(StorylandPspCpu& cpu, std::string& error) {
        if (!exists(cpu.gpr[4])) return missing(cpu, error);
        if (!notifyCallback(cpu.gpr[4], cpu.gpr[5], error)) return Result::Failed;
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    Result cancel(StorylandPspCpu& cpu, std::string& error) {
        auto callback = callbacks_.find(cpu.gpr[4]);
        if (callback == callbacks_.end()) return missing(cpu, error);
        callback->second.notifications = 0;
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    Result count(StorylandPspCpu& cpu, std::string& error) {
        const auto callback = callbacks_.find(cpu.gpr[4]);
        if (callback == callbacks_.end()) return missing(cpu, error);
        cpu.returnFromHostFunction(callback->second.notifications);
        error.clear();
        return Result::Completed;
    }

    Result check(StorylandPspCpu& cpu, std::uint32_t currentThread, std::string& error) {
        if (active_) {
            error = "Nested PSP callback checks are not implemented.";
            return Result::Failed;
        }
        pending_.clear();
        for (const auto& item : callbacks_) {
            if (item.second.owner == currentThread && item.second.notifications) {
                pending_.push_back(item.first);
            }
        }
        if (pending_.empty()) {
            cpu.returnFromHostFunction(0);
            error.clear();
            return Result::Completed;
        }
        cpu.returnFromHostFunction(1);
        ownerContext_ = cpu;
        active_ = true;
        activeOwner_ = currentThread;
        pendingIndex_ = 0;
        if (!dispatchNext(cpu)) {
            active_ = false;
            activeOwner_ = 0;
            error = "The PSP callback notification disappeared.";
            return Result::Failed;
        }
        error.clear();
        return Result::Completed;
    }

    bool dispatchNext(StorylandPspCpu& cpu) {
        while (pendingIndex_ < pending_.size()) {
            const auto id = pending_[pendingIndex_++];
            auto callback = callbacks_.find(id);
            if (callback == callbacks_.end() || !callback->second.notifications ||
                callback->second.owner != activeOwner_) continue;
            const auto count = callback->second.notifications;
            const auto argument = callback->second.argument;
            const auto common = callback->second.common;
            const auto function = callback->second.function;
            callback->second.notifications = 0;
            activeId_ = id;
            cpu.gpr[31] = function;
            cpu.returnFromHostFunction(cpu.gpr[2]);
            cpu.gpr[4] = count;
            cpu.gpr[5] = argument;
            cpu.gpr[6] = common;
            cpu.gpr[25] = function;
            cpu.gpr[31] = ReturnAddress;
            return true;
        }
        return false;
    }

    Result missing(StorylandPspCpu& cpu, std::string& error) const {
        if (cpu.gpr[4] < 0x40000000u || cpu.gpr[4] >= nextId_) {
            error = "Invalid or unsupported PSP callback ID.";
            return Result::Failed;
        }
        cpu.returnFromHostFunction(0x800201a1u);
        error.clear();
        return Result::Completed;
    }

    std::map<std::uint32_t, Callback> callbacks_;
    std::uint32_t nextId_ = 0x40000000u;
    StorylandPspCpu ownerContext_;
    std::vector<std::uint32_t> pending_;
    std::size_t pendingIndex_ = 0;
    std::uint32_t activeOwner_ = 0, activeId_ = 0;
    bool active_ = false;
};
