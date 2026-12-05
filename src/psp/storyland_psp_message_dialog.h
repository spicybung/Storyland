#pragma once

#include "storyland_psp_controller.h"
#include "storyland_psp_volatile_memory.h"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>

// PSP message dialog using guest parameters and host controller input. The
// initialization and shutdown delays use the same coarse clock as savedata.
class StorylandPspMessageDialog {
public:
    enum class Result { Unhandled, Completed, Failed };

    void reset() { *this = StorylandPspMessageDialog{}; }
    bool active() const { return state_ != 0; }
    bool visible() const { return state_ == 2; }
    bool timedMessage() const { return mode_ == 1 && (options_ & 1u) && (options_ & 0x30u) == 0; }
    bool yesNo() const { return (options_ & 0x10u) != 0; }
    bool selectedYes() const { return selectedYes_; }
    bool crossConfirms() const { return crossConfirms_; }
    bool cancelAllowed() const { return (options_ & 0x80u) == 0; }
    const std::string& message() const { return message_; }

    bool tick(std::uint64_t cycles, StorylandPspBus& bus, StorylandPspElfImage& image,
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
        if (state_ == 1) {
            state_ = 2;
            // Normal messages with no buttons close by themselves on PSP. The
            // duration is a coarse estimate until hardware timing is measured.
            visibleDeadline_ = deadline(cycles, 3000000ull * 222u);
        }
        else if (state_ == 4) {
            if (ownsMemory_ && !memory.releaseForUtility(bus, image, kernel, error)) return false;
            ownsMemory_ = false;
            state_ = 0;
            request_ = 0;
            message_.clear();
        }
        return true;
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspElfImage& image,
                StorylandPspExperimentalKernel& kernel, StorylandPspVolatileMemory& memory,
                const StorylandPspController& controller, std::uint64_t cycles,
                bool otherDialogActive, std::string& error) {
        if (imported.library != "sceUtility") return Result::Unhandled;
        const auto nid = imported.nid;
        if (nid != 0x2ad8e239u && nid != 0x9a1c91d7u &&
            nid != 0x95fc253bu && nid != 0x67af3428u) return Result::Unhandled;
        if (!tick(cycles, bus, image, kernel, memory, error)) return Result::Failed;
        if (nid == 0x2ad8e239u) {
            if (active() || otherDialogActive) return complete(cpu, 0x80110001u, error);
            const auto address = cpu.gpr[4];
            if ((address & 3u) || !bus.canAccessRamRange(address, 4))
                return complete(cpu, 0x80110002u, error);
            std::uint32_t size = 0, mode = 0, errorValue = 0, swap = 0, options = 0;
            if (!bus.read32(address, size)) return complete(cpu, 0x80110002u, error);
            if (size != 0x244u) return complete(cpu, 0x80110004u, error);
            if (!bus.canAccessRamRange(address, size) || !bus.read32(address + 8u, swap) ||
                !bus.read32(address + 0x34u, mode) || !bus.read32(address + 0x38u, errorValue) ||
                !bus.read32(address + 0x23cu, options)) return complete(cpu, 0x80110002u, error);
            if (mode > 1 || swap > 1 || (options & ~0x1b3u) != 0 ||
                (options & 0x30u) == 0x30u ||
                ((options & 0x100u) && !(options & 0x10u))) {
                error = "Unsupported PSP message dialog mode or options.";
                return Result::Failed;
            }
            std::string text;
            if (mode == 1) {
                for (std::uint32_t i = 0; i < 512; ++i) {
                    std::uint8_t value = 0;
                    if (!bus.read8(address + 0x3cu + i, value)) return complete(cpu, 0x80110002u, error);
                    if (!value) break;
                    text.push_back(static_cast<char>(value));
                }
            } else {
                char buffer[32];
                std::snprintf(buffer, sizeof(buffer), "Error 0x%08X", unsigned(errorValue));
                text = buffer;
            }
            request_ = address;
            options_ = options;
            mode_ = mode;
            crossConfirms_ = swap == 1;
            selectedYes_ = (options & 0x100u) == 0;
            previousButtons_ = controller.hostButtons();
            message_ = std::move(text);
            state_ = 1;
            waitingForMemory_ = true;
            if (!tick(cycles, bus, image, kernel, memory, error)) {
                state_ = 0; request_ = 0; waitingForMemory_ = false;
                return Result::Failed;
            }
            return complete(cpu, 0, error);
        }
        if (nid == 0x9a1c91d7u) return complete(cpu, state_, error);
        if (nid == 0x95fc253bu) {
            if (state_ != 2) return complete(cpu, 0x80110001u, error);
            std::uint32_t size = 0;
            if (!bus.canAccessRamRange(request_, 0x244u) || !bus.read32(request_, size) || size != 0x244u) {
                error = "PSP message dialog request changed or became inaccessible.";
                return Result::Failed;
            }
            const auto buttons = controller.hostButtons();
            const auto pressed = buttons & ~previousButtons_;
            previousButtons_ = buttons;
            if (yesNo()) {
                if (pressed & 0x80u) selectedYes_ = true;
                if (pressed & 0x20u) selectedYes_ = false;
            }
            const auto confirm = crossConfirms_ ? 0x4000u : 0x2000u;
            const auto cancel = crossConfirms_ ? 0x2000u : 0x4000u;
            std::uint32_t result = 0;
            if (timedMessage()) {
                if (cycles >= visibleDeadline_) result = 1u;
            } else if (pressed & confirm) result = yesNo() && !selectedYes_ ? 2u : 1u;
            else if ((pressed & cancel) && cancelAllowed()) result = 3u;
            if (result) {
                if (mode_ == 0) result = 3u;
                if (!bus.write32(request_ + 0x1cu, 0) || !bus.write32(request_ + 0x240u, result)) {
                    error = "Cannot write PSP message dialog result.";
                    return Result::Failed;
                }
                state_ = 3;
            }
            return complete(cpu, 0, error);
        }
        if (state_ != 3) return complete(cpu, 0x80110001u, error);
        state_ = 4;
        deadline_ = deadline(cycles, 2000u * 222u);
        return complete(cpu, 0, error);
    }

private:
    static std::uint64_t deadline(std::uint64_t start, std::uint64_t duration) {
        return start > std::numeric_limits<std::uint64_t>::max() - duration
            ? std::numeric_limits<std::uint64_t>::max() : start + duration;
    }
    static Result complete(StorylandPspCpu& cpu, std::uint32_t result, std::string& error) {
        cpu.returnFromHostFunction(result);
        error.clear();
        return Result::Completed;
    }
    bool waitingForMemory_ = false, ownsMemory_ = false, crossConfirms_ = true, selectedYes_ = true;
    std::uint32_t state_ = 0, request_ = 0, options_ = 0, mode_ = 0, previousButtons_ = 0;
    std::uint64_t deadline_ = 0, visibleDeadline_ = 0;
    std::string message_;
};
