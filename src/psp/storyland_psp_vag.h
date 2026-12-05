#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

struct StorylandPspVagDecoder {
    std::int32_t previous = 0;
    std::int32_t previous2 = 0;
};

// Decode one raw 16-byte PlayStation ADPCM block into 28 signed PCM samples.
// The integer predictor follows the documented SPU-ADPCM format; PSP SAS
// resampling, envelope and hardware rounding are separate and not modeled here.
inline bool storylandPspDecodeVagBlock(StorylandPspVagDecoder& decoder,
                                      const std::array<std::uint8_t,16>& block,
                                      std::array<std::int16_t,28>& samples,
                                      std::uint8_t& flags, std::string& error) {
    constexpr std::int32_t first[5] = {0, 60, 115, 98, 122};
    constexpr std::int32_t second[5] = {0, 0, -52, -55, -60};
    const unsigned shift = block[0] & 15u;
    const unsigned filter = block[0] >> 4;
    if (shift > 12 || filter >= 5 || (block[1] & 0xf8u) ||
        decoder.previous < -32768 || decoder.previous > 32767 ||
        decoder.previous2 < -32768 || decoder.previous2 > 32767) {
        error = "Unsupported PSP VAG predictor, shift, flags, or history.";
        return false;
    }
    const auto divideFloor = [](std::int32_t value, std::int32_t denominator) {
        return value >= 0 ? value / denominator : -((-value + denominator - 1) / denominator);
    };
    auto previous = decoder.previous;
    auto previous2 = decoder.previous2;
    std::array<std::int16_t,28> candidate{};
    for (unsigned i=0; i<candidate.size(); ++i) {
        const auto byte = block[2 + i / 2];
        const unsigned nibble = (i & 1u) ? byte >> 4 : byte & 15u;
        const auto signedNibble = nibble < 8 ? std::int32_t(nibble) : std::int32_t(nibble) - 16;
        const auto delta = divideFloor(signedNibble * 4096, 1 << shift);
        const auto prediction = divideFloor(previous * first[filter] + previous2 * second[filter] + 32, 64);
        const auto decoded = std::max(-32768, std::min(32767, delta + prediction));
        candidate[i] = static_cast<std::int16_t>(decoded);
        previous2 = previous;
        previous = decoded;
    }
    decoder.previous = previous;
    decoder.previous2 = previous2;
    samples = candidate;
    flags = block[1];
    error.clear();
    return true;
}
