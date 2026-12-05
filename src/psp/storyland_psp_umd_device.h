#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_callback.h"

#include <cstdint>
#include <string>

// Minimal drive state for an already mounted ISO. Activation becomes ready
// immediately; mechanical timing and drive interrupts are not emulated.
class StorylandPspUmdDevice {
public:
    enum class Result { Unhandled, Completed, Failed };
    static constexpr std::uint32_t NotPresent = 0x01;
    static constexpr std::uint32_t Present = 0x02;
    static constexpr std::uint32_t Changed = 0x04;
    static constexpr std::uint32_t Initialized = 0x10;
    static constexpr std::uint32_t Ready = 0x20;

    void reset(bool present = false) { present_ = present; active_ = false; callbackId_ = 0; }
    bool canChangeMedia(const StorylandPspCallbacks& callbacks, std::string& error) const {
        if (callbackId_ && callbacks.exists(callbackId_) && !callbacks.canNotifyCallback(callbackId_, 1)) {
            error = "Cannot queue the PSP UMD notification.";
            return false;
        }
        error.clear();
        return true;
    }
    bool insert(StorylandPspCallbacks& callbacks, std::string& error) {
        if (!notify(callbacks, Present | Changed, error)) return false;
        present_ = true; active_ = false; return true;
    }
    bool remove(StorylandPspCallbacks& callbacks, std::string& error) {
        if (!notify(callbacks, NotPresent | Changed, error)) return false;
        present_ = false; active_ = false; return true;
    }
    bool active() const { return present_ && active_; }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                const StorylandPspBus& bus, StorylandPspCallbacks& callbacks, std::string& error) {
        if (imported.library != "sceUmdUser") return Result::Unhandled;
        switch (imported.nid) {
        case 0xaee7404du: // sceUmdRegisterUMDCallBack
            if (!callbacks.exists(cpu.gpr[4])) { error = "Invalid PSP UMD callback ID."; return Result::Failed; }
            if (callbackId_ && callbacks.exists(callbackId_)) { error = "A PSP UMD callback is already registered."; return Result::Failed; }
            callbackId_ = cpu.gpr[4];
            cpu.returnFromHostFunction(0);
            error.clear();
            return Result::Completed;
        case 0xbd2bde07u: // sceUmdUnRegisterUMDCallBack
            if (!callbackId_ || callbackId_ != cpu.gpr[4] || !callbacks.exists(callbackId_)) {
                error = "PSP UMD callback is not registered."; return Result::Failed;
            }
            callbackId_ = 0;
            cpu.returnFromHostFunction(0);
            error.clear();
            return Result::Completed;
        case 0x46ebb729u: // sceUmdCheckMedium
            cpu.returnFromHostFunction(present_ ? 1u : 0u);
            error.clear();
            return Result::Completed;
        case 0xc6183d47u: // sceUmdActivate
        case 0xe83742bau: { // sceUmdDeactivate
            std::string drive;
            for (std::uint32_t i = 0; i < 16; ++i) {
                if (cpu.gpr[5] > 0xffffffffu - i) break;
                std::uint8_t ch = 0;
                if (!bus.read8(cpu.gpr[5] + i, ch)) break;
                if (!ch) {
                    if (cpu.gpr[4] != 1 || drive != "disc0:") {
                        error = "Unsupported PSP UMD activation arguments.";
                        return Result::Failed;
                    }
                    if (!present_) {
                        error = "No UMD image is mounted. Mount an ISO and restart the program.";
                        return Result::Failed;
                    }
                    const bool activate = imported.nid == 0xc6183d47u;
                    if (active_ != activate && !notify(callbacks,
                        Present | (activate ? Initialized | Ready : 0u), error)) return Result::Failed;
                    active_ = activate;
                    cpu.returnFromHostFunction(0);
                    error.clear();
                    return Result::Completed;
                }
                drive.push_back(char(ch));
            }
            error = "Cannot read the PSP UMD drive name.";
            return Result::Failed;
        }
        case 0x6b4a146cu: // sceUmdGetDriveStat
            cpu.returnFromHostFunction(state());
            error.clear();
            return Result::Completed;
        case 0x8ef08fceu: // sceUmdWaitDriveStat
            if (!cpu.gpr[4] || (cpu.gpr[4] & ~0x3fu)) {
                error = "Unsupported PSP UMD state mask.";
                return Result::Failed;
            }
            if (!(cpu.gpr[4] & state())) {
                error = "Waiting for a PSP UMD state change is not implemented.";
                return Result::Failed;
            }
            cpu.returnFromHostFunction(0);
            error.clear();
            return Result::Completed;
        default:
            return Result::Unhandled;
        }
    }

private:
    bool notify(StorylandPspCallbacks& callbacks, std::uint32_t value, std::string& error) {
        if (!canChangeMedia(callbacks, error)) return false;
        if (callbackId_ && !callbacks.exists(callbackId_)) callbackId_ = 0;
        if (callbackId_ && !callbacks.notifyCallback(callbackId_, value, error)) return false;
        error.clear();
        return true;
    }
    std::uint32_t state() const {
        if (!present_) return NotPresent;
        return Present | (active_ ? Initialized | Ready : 0u);
    }

    bool present_ = false;
    bool active_ = false;
    std::uint32_t callbackId_ = 0;
};
