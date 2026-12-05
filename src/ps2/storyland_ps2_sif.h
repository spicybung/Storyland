#pragma once

#include <cstdint>

// Shared EE/IOP SIF mailboxes. DMA, interrupts and the less well understood
// control registers remain unsupported and must not be mistaken for a boot.
class StorylandPs2Sif {
public:
    static constexpr std::uint32_t EeBase = 0x1000f200u;
    static constexpr std::uint32_t IopBase = 0x1d000000u;

    void reset() { mscom_ = smcom_ = msflag_ = smflag_ = 0; }

    bool readEe32(std::uint32_t address, std::uint32_t& value) const {
        return read(address, EeBase, value);
    }
    bool readIop32(std::uint32_t address, std::uint32_t& value) const {
        return read(address, IopBase, value);
    }
    bool writeEe32(std::uint32_t address, std::uint32_t value) {
        return write(address, EeBase, value, true);
    }
    bool writeIop32(std::uint32_t address, std::uint32_t value) {
        return write(address, IopBase, value, false);
    }

private:
    bool read(std::uint32_t address, std::uint32_t base, std::uint32_t& value) const {
        switch (address - base) {
        case 0x00: value = mscom_; return true;
        case 0x10: value = smcom_; return true;
        case 0x20: value = msflag_; return true;
        case 0x30: value = smflag_; return true;
        default: return false;
        }
    }
    bool write(std::uint32_t address, std::uint32_t base, std::uint32_t value, bool ee) {
        switch (address - base) {
        case 0x00: if (ee) mscom_ = value; return true;
        case 0x10: if (!ee) smcom_ = value; return true;
        case 0x20: if (ee) msflag_ |= value; else msflag_ &= ~value; return true;
        case 0x30: if (ee) smflag_ &= ~value; else smflag_ |= value; return true;
        default: return false;
        }
    }
    std::uint32_t mscom_ = 0;
    std::uint32_t smcom_ = 0;
    std::uint32_t msflag_ = 0;
    std::uint32_t smflag_ = 0;
};
