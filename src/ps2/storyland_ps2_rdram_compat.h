#pragma once

#include <array>
#include <cstdint>

// Opt-in retail two-chip compatibility profile for early BIOS experiments.
// This is not an electrical or timing model of the EE memory controller.
// F410 and other unknown-register side effects are not established; generic
// register backing and command results follow existing emulator conventions.
// See https://psi-rockin.github.io/ps2tek/#eerdraminit and
// https://sources.debian.org/src/pcsx2/1.6.0%2Bdfsg-2/pcsx2/HwRead.cpp
class StorylandPs2RdramCompat {
public:
    static constexpr std::uint32_t Base = 0x1000f400u;
    static constexpr std::uint32_t Command = 0x1000f430u;
    static constexpr std::uint32_t Data = 0x1000f440u;

    void reset() { registers_ = {}; deviceIndex_ = 0; }

    bool write32(std::uint32_t address, std::uint32_t value) {
        if (!supported(address)) return false;
        const auto index = (address - Base) >> 4;
        if (address == Command) {
            const auto selector = (value >> 16) & 0xfffu;
            const auto operation = (value >> 6) & 0xfu;
            if (selector == 0x21u && operation == 1u && !(registers_[4] & 0x80u)) deviceIndex_ = 0;
            registers_[index] = value & 0x7fffffffu;
        } else registers_[index] = value;
        return true;
    }

    bool read32(std::uint32_t address, std::uint32_t& value) const {
        if (!supported(address)) return false;
        if (address == 0x1000f410u || address == Command) { value = 0; return true; }
        if (address == Data) {
            const auto command = registers_[3];
            const auto operation = (command >> 6) & 0xfu;
            const auto selector = (command >> 16) & 0xfffu;
            if (operation != 0) { value = 0; return true; }
            switch (selector) {
            case 0x21:
                value = deviceIndex_ < 2 ? 0x1fu : 0;
                if (deviceIndex_ < 2) ++deviceIndex_;
                return true;
            case 0x23: value = 0x0d0du; return true;
            case 0x24: value = 0x0090u; return true;
            case 0x40: value = command & 0x1fu; return true;
            default: value = 0; return true;
            }
        }
        value = registers_[(address - Base) >> 4];
        return true;
    }

private:
    static bool supported(std::uint32_t address) {
        return address >= Base && address <= 0x1000f4f0u && (address & 15u) == 0;
    }
    std::array<std::uint32_t, 16> registers_{};
    mutable unsigned deviceIndex_ = 0;
};
