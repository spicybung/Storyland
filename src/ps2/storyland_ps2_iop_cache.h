#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// The IOP's BIOS initializes the instruction cache while COP0 SR.IsC is set.
// This handles the observed word stores to the isolated tag/data arrays and
// the direct-mapped instruction cache. Bus timing and other modes remain
// unsupported.
class StorylandPs2IopCache {
public:
    void reset() {
        tags_.fill(0);
        words_.fill(0);
        control_ = 0;
        configured_ = false;
    }

    bool configure(std::uint32_t value, bool psxDiagnostics = false) {
        // SCPH-39001 BIOS: tag clear, data clear, normal cached operation.
        // Other settings, readback behavior and timing need further study.
        if (value != 0x00000cc4u && value != 0x00000cc0u && value != 0x0001edd8u &&
            !(psxDiagnostics && (value == 0x00000c04u || value == 0x00000c00u || value == 0x0001e998u))) return false;
        control_ = value;
        configured_ = true;
        return true;
    }

    // PSX hardware tests report write-only bits 6 and 10 as zero on readback.
    // The PS2 IOP's readback has not been measured; this is diagnostic only.
    bool psxStyleControlReadForDiagnostics(std::uint32_t& value) const {
        if (!configured_) return false;
        value = control_ & ~0x440u;
        return true;
    }

    bool writeIsolatedWord(std::uint32_t address, std::uint32_t value) {
        if (!configured_ || address >= 0xa0000000u || (address & 3u)) return false;
        const std::uint32_t physical = address & 0x1fffffffu;
        if (physical >= 0x1000u) return false;
        if (control_ == 0x00000cc4u || control_ == 0x00000c04u) {
            const auto line = (physical & 0xfffu) >> 4u;
            tags_[line] = (physical & 0xfffff000u) | (value & 15u);
            return true;
        }
        if (control_ == 0x00000cc0u || control_ == 0x00000c00u) {
            words_[(physical & 0xfffu) >> 2u] = value;
            return true;
        }
        return false;
    }

    bool useInstructionCache(std::uint32_t address) const {
        const bool cachedSegment = address < 0x20000000u ||
            (address >= 0x80000000u && address < 0xa0000000u);
        return configured_ && (control_ & 0x800u) && cachedSegment;
    }

    bool scratchpadModeEnabled() const {
        return configured_ && (control_ & 0x88u) == 0x88u;
    }

    template<class Reader>
    bool fetchWord(std::uint32_t address, Reader readMemory, std::uint32_t& output) {
        if (!useInstructionCache(address) || (address & 3u)) return false;
        const std::uint32_t physical = address & 0x1fffffffu;
        const std::size_t line = (physical & 0xfffu) >> 4u;
        const unsigned wordInLine = (physical >> 2u) & 3u;
        const std::uint32_t addressTag = physical & 0xfffff000u;
        std::uint32_t& tag = tags_[line];
        if ((tag & 0xfffff000u) != addressTag || !(tag & (1u << wordInLine))) {
            std::uint32_t requested = 0;
            if (!readMemory(address, requested)) return false;
            if ((tag & 0xfffff000u) != addressTag) tag = addressTag;
            words_[line * 4u + wordInLine] = requested;
            tag |= 1u << wordInLine;
            // A refill starts at the requested word and ends at the end of
            // its 16-byte line. In the observed normal mode IBLKSZ is four.
            const unsigned limit = ((control_ >> 8u) & 3u) == 0 && wordInLine == 0 ? 2u : 4u;
            for (unsigned word = wordInLine + 1u; word < limit; ++word) {
                std::uint32_t next = 0;
                if (!readMemory(address + 4u * (word - wordInLine), next)) break;
                words_[line * 4u + word] = next;
                tag |= 1u << word;
            }
        }
        output = words_[line * 4u + wordInLine];
        return true;
    }

    std::uint32_t tag(std::size_t line) const { return tags_.at(line); }
    std::uint32_t word(std::size_t index) const { return words_.at(index); }

private:
    std::array<std::uint32_t, 256> tags_{};
    std::array<std::uint32_t, 1024> words_{};
    std::uint32_t control_ = 0;
    bool configured_ = false;
};
