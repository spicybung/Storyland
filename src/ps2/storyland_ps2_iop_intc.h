#pragma once

#include <cstdint>

// IOP interrupt controller. Devices latch their IRQ with raise(); no device
// interrupt is generated solely by reading or writing these registers.
class StorylandPs2IopIntc {
public:
    static constexpr std::uint32_t StatusAddress = 0x1f801070u;
    static constexpr std::uint32_t MaskAddress = 0x1f801074u;
    static constexpr std::uint32_t ControlAddress = 0x1f801078u;

    void reset() { status_ = mask_ = control_ = 0; }
    void raise(unsigned interrupt) {
        if (interrupt < 32) status_ |= std::uint32_t(1) << interrupt;
    }
    bool interruptPending() const { return control_ && (status_ & mask_); }

    bool read32(std::uint32_t address, std::uint32_t& value) {
        switch (address) {
        case StatusAddress: value = status_; return true;
        case MaskAddress: value = mask_; return true;
        case ControlAddress:
            value = control_;
            control_ = 0;
            return true;
        default: return false;
        }
    }
    bool write32(std::uint32_t address, std::uint32_t value) {
        switch (address) {
        case StatusAddress: status_ &= value; return true;
        case MaskAddress: mask_ = value; return true;
        case ControlAddress: control_ = value & 1u; return true;
        default: return false;
        }
    }

private:
    std::uint32_t status_ = 0;
    std::uint32_t mask_ = 0;
    std::uint32_t control_ = 0;
};
