#pragma once

#include <cstdint>

// The EE interrupt controller has latched status bits and an XOR-on-write
// mask register. Raising an interrupt does not require that it be enabled;
// software can acknowledge a pending interrupt before enabling its source.
class StorylandPs2Intc {
public:
    static constexpr std::uint32_t StatusAddress = 0x1000f000u;
    static constexpr std::uint32_t MaskAddress = 0x1000f010u;
    static constexpr std::uint32_t SourceMask = 0x0000ffffu;

    void reset() {
        status_ = 0;
        mask_ = 0;
    }

    bool raise(unsigned source) {
        if (source >= 15) return false;
        status_ |= std::uint32_t(1) << source;
        return true;
    }

    bool pending() const { return (status_ & mask_) != 0; }

    bool read32(std::uint32_t address, std::uint32_t& value) const {
        if (address == StatusAddress) {
            value = status_;
            return true;
        }
        if (address == MaskAddress) {
            value = mask_;
            return true;
        }
        return false;
    }

    bool write32(std::uint32_t address, std::uint32_t value) {
        if (address == StatusAddress) {
            status_ &= ~(value & SourceMask);
            return true;
        }
        if (address == MaskAddress) {
            mask_ ^= value & SourceMask;
            return true;
        }
        return false;
    }

private:
    std::uint32_t status_ = 0;
    std::uint32_t mask_ = 0;
};
