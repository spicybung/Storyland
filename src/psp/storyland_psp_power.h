#pragma once

#include "storyland_psp_callback.h"

#include <array>
#include <cstdint>
#include <string>

// Partial PSP power-service model. The initial AC-connected flag is a
// simulated input, not a measurement of the host or an emulated battery.
// Real suspend/resume, power timers and callback-enabled waits need separate
// scheduling support. Unsupported error cases stop with a diagnostic.
class StorylandPspPower {
public:
    enum class Result { Unhandled, Completed, Failed };
    static constexpr std::size_t SlotCount = 16;
    static constexpr std::uint32_t AcConnected = 0x00001000u;

    void reset() {
        slots_.fill(0);
        powerFlags_ = AcConnected;
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspCallbacks& callbacks, std::string& error) {
        if (imported.library != "scePower") return Result::Unhandled;
        switch (imported.nid) {
        case 0x04b7766eu: return registerCallback(cpu, callbacks, error);
        case 0xdfa8baf8u: return unregisterCallback(cpu, callbacks, error);
        default: return Result::Unhandled;
        }
    }

    bool notifyPowerFlags(std::uint32_t flags, StorylandPspCallbacks& callbacks,
                          std::string& error) {
        prune(callbacks);
        if (flags == powerFlags_) { error.clear(); return true; }
        for (std::size_t i = 0; i < slots_.size(); ++i) {
            if (!slots_[i]) continue;
            std::uint32_t count = 0;
            for (std::size_t j = 0; j < slots_.size(); ++j)
                if (slots_[j] == slots_[i]) ++count;
            if (!callbacks.canNotifyCallback(slots_[i], count)) {
                error = "Cannot queue the PSP power notification.";
                return false;
            }
        }
        for (const auto id : slots_) {
            if (id && !callbacks.notifyCallback(id, flags, error)) return false;
        }
        powerFlags_ = flags;
        error.clear();
        return true;
    }

private:
    Result registerCallback(StorylandPspCpu& cpu, StorylandPspCallbacks& callbacks,
                            std::string& error) {
        const auto requested = cpu.gpr[4];
        const auto id = cpu.gpr[5];
        if (!callbacks.exists(id)) {
            error = "PSP power callback ID is invalid.";
            return Result::Failed;
        }
        prune(callbacks);
        std::size_t slot = SlotCount;
        if (requested == 0xffffffffu) {
            for (std::size_t i = 0; i < SlotCount; ++i) {
                if (!slots_[i]) { slot = i; break; }
            }
        } else if (requested < SlotCount) {
            slot = requested;
        }
        if (slot >= SlotCount || slots_[slot]) {
            error = "PSP power callback slot is unavailable.";
            return Result::Failed;
        }
        if (!callbacks.canNotifyCallback(id, 1)) {
            error = "Cannot queue the initial PSP power notification.";
            return Result::Failed;
        }
        if (!callbacks.notifyCallback(id, powerFlags_, error)) return Result::Failed;
        slots_[slot] = id;
        cpu.returnFromHostFunction(requested == 0xffffffffu ? std::uint32_t(slot) : 0);
        error.clear();
        return Result::Completed;
    }

    Result unregisterCallback(StorylandPspCpu& cpu, StorylandPspCallbacks& callbacks,
                              std::string& error) {
        prune(callbacks);
        if (cpu.gpr[4] >= SlotCount || !slots_[cpu.gpr[4]]) {
            error = "PSP power callback slot is invalid or unused.";
            return Result::Failed;
        }
        slots_[cpu.gpr[4]] = 0;
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    void prune(const StorylandPspCallbacks& callbacks) {
        for (auto& id : slots_) if (id && !callbacks.exists(id)) id = 0;
    }

    std::array<std::uint32_t, SlotCount> slots_{};
    std::uint32_t powerFlags_ = AcConnected;
};
