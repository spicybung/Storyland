#pragma once

#include <cstdint>

// Opt-in startup diagnostics for an idle CDVD controller with no disc.
// Cold-start values, timing and tray events have not been measured on PS2.
// Command submission, disc access, interrupts and media detection remain
// unsupported; this is not a CDVD hardware emulator.
class StorylandPs2CdvdDiagnostic {
public:
    static constexpr std::uint32_t BaseAddress = 0x1f402000u;
    static constexpr std::uint32_t NStatusAddress = BaseAddress + 0x05u;
    static constexpr std::uint32_t ErrorAddress = BaseAddress + 0x06u;
    static constexpr std::uint32_t InterruptAddress = BaseAddress + 0x08u;
    static constexpr std::uint32_t DriveStatusAddress = BaseAddress + 0x0au;
    static constexpr std::uint32_t StickyStatusAddress = BaseAddress + 0x0bu;
    static constexpr std::uint32_t DiscTypeAddress = BaseAddress + 0x0fu;
    static constexpr std::uint32_t SStatusAddress = BaseAddress + 0x17u;

    void reset() { interruptStatus_ = 0; }

    bool read8(std::uint32_t address, std::uint8_t& value) const {
        switch (address) {
        case NStatusAddress: value = 0x40; return true; // Ready, not busy.
        case ErrorAddress: value = 0; return true;
        case InterruptAddress: value = interruptStatus_; return true;
        case DriveStatusAddress: value = 0; return true; // Closed, stopped.
        case StickyStatusAddress: value = 0; return true;
        case DiscTypeAddress: value = 0; return true; // No disc.
        case SStatusAddress: value = 0x40; return true; // No result available.
        default: return false;
        }
    }

    bool write8(std::uint32_t address, std::uint8_t value) {
        if (address != InterruptAddress) return false;
        interruptStatus_ &= static_cast<std::uint8_t>(~value);
        return true;
    }

private:
    std::uint8_t interruptStatus_ = 0;
};
