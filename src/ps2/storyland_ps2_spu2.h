#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// Partial SPU2: voice parameter registers, sample RAM and block decoding.
// Key on/off, DMA, address registers, envelopes, mixing and audio output are
// deliberately unsupported; successful parameter writes do not play a sound.
class StorylandPs2Spu2 {
public:
    static constexpr std::uint32_t RegisterBase = 0x1f900000u;
    static constexpr std::size_t RamWords = 1024u * 1024u;
    static constexpr std::size_t SamplesPerBlock = 28;

    struct DecodeState {
        std::int32_t previous = 0;
        std::int32_t previousPrevious = 0;
    };

    StorylandPs2Spu2() : ram_(RamWords, 0) {}

    void reset() {
        registers_ = {};
        std::fill(ram_.begin(), ram_.end(), std::uint16_t(0));
    }

    bool read16(std::uint32_t address, std::uint16_t& value) const {
        unsigned core = 0, voice = 0, field = 0;
        if (!decodeVoiceParameter(address, core, voice, field)) return false;
        value = registers_[core][voice][field];
        return true;
    }
    bool write16(std::uint32_t address, std::uint16_t value) {
        unsigned core = 0, voice = 0, field = 0;
        if (!decodeVoiceParameter(address, core, voice, field)) return false;
        registers_[core][voice][field] = value;
        return true;
    }

    bool readRamWord(std::uint32_t address, std::uint16_t& value) const {
        if (address >= RamWords) return false;
        value = ram_[address];
        return true;
    }
    bool writeRamWord(std::uint32_t address, std::uint16_t value) {
        if (address >= RamWords) return false;
        ram_[address] = value;
        return true;
    }

    bool decodeRamBlock(std::uint32_t wordAddress, DecodeState& state,
                        std::array<std::int16_t, SamplesPerBlock>& samples,
                        std::uint8_t& flags) const {
        if ((wordAddress & 7u) != 0 || wordAddress > RamWords - 8u) return false;
        std::array<std::uint8_t, 16> block{};
        for (std::size_t index = 0; index < 8; ++index) {
            const std::uint16_t word = ram_[wordAddress + index];
            block[index * 2u] = std::uint8_t(word);
            block[index * 2u + 1u] = std::uint8_t(word >> 8u);
        }
        return decodeBlock(block, state, samples, flags);
    }

    // Decode a 16-byte SPU ADPCM block. Loop flags are returned to the caller;
    // deciding when to loop or stop belongs to the voice state machine.
    static bool decodeBlock(const std::array<std::uint8_t, 16>& block,
                            DecodeState& state,
                            std::array<std::int16_t, SamplesPerBlock>& samples,
                            std::uint8_t& flags) {
        constexpr int coefficients[5][2] = {
            {0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}
        };
        const unsigned filter = block[0] >> 4u;
        const unsigned shift = block[0] & 15u;
        if (filter >= 5u || state.previous < -32768 || state.previous > 32767 ||
            state.previousPrevious < -32768 || state.previousPrevious > 32767) return false;
        std::int32_t previous = state.previous;
        std::int32_t previousPrevious = state.previousPrevious;
        for (std::size_t index = 0; index < SamplesPerBlock; ++index) {
            const unsigned encoded = (block[2u + index / 2u] >> ((index & 1u) * 4u)) & 15u;
            const int signedNibble = encoded < 8u ? int(encoded) : int(encoded) - 16;
            const int residual = floorDivide(signedNibble * 4096, 1 << shift);
            const int prediction = floorDivide(coefficients[filter][0] * previous +
                coefficients[filter][1] * previousPrevious + 32, 64);
            const int sample = std::clamp(residual + prediction, -32768, 32767);
            samples[index] = std::int16_t(sample);
            previousPrevious = previous;
            previous = sample;
        }
        state.previous = previous;
        state.previousPrevious = previousPrevious;
        flags = block[1];
        return true;
    }

private:
    static int floorDivide(int value, int divisor) {
        return value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor);
    }
    static bool decodeVoiceParameter(std::uint32_t address, unsigned& core,
                                     unsigned& voice, unsigned& field) {
        if (address < RegisterBase || address >= RegisterBase + 0x800u || (address & 1u)) return false;
        const std::uint32_t offset = address - RegisterBase;
        core = offset / 0x400u;
        const std::uint32_t coreOffset = offset % 0x400u;
        if (coreOffset >= 0x180u || (coreOffset & 15u) > 8u) return false;
        voice = coreOffset / 16u;
        field = (coreOffset & 15u) / 2u;
        return true;
    }
    std::array<std::array<std::array<std::uint16_t, 5>, 24>, 2> registers_{};
    std::vector<std::uint16_t> ram_;
};
