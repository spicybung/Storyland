#pragma once

#include <cstdint>

// An opt-in diagnostic model of the EE's video-encoder controller. Only the
// two controller registers exercised by BIOS initialization are modeled as
// storage. Their reset values and side effects have not been hardware verified.
// Unsupported registers deliberately return false.
class StorylandPs2DveCompat {
public:
    static constexpr std::uint32_t ConfigAddress = 0x1a000008u;
    static constexpr std::uint32_t AddressRegister = 0x1a000004u;

    void reset() { config_ = 0; configured_ = false; address_ = 0; addressSet_ = false; }

    bool write16(std::uint32_t address, std::uint16_t value) {
        if (address == ConfigAddress) { config_ = value; configured_ = true; return true; }
        if (address == AddressRegister) { address_ = value; addressSet_ = true; return true; }
        return false;
    }

    bool read16(std::uint32_t address, std::uint16_t& value) const {
        if (address == ConfigAddress && configured_) { value = config_; return true; }
        if (address == AddressRegister && addressSet_) { value = address_; return true; }
        return false;
    }

private:
    std::uint16_t config_ = 0;
    bool configured_ = false;
    std::uint16_t address_ = 0;
    bool addressSet_ = false;
};
