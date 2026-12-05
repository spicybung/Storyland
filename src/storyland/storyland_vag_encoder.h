#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

// Sony VAG / SPU ADPCM uses one 16-byte packet per 28 mono samples.
// Loop points must lie on packet boundaries; the final loop endpoint is the
// end of the encoded sample. Non-looping audio may have a padded final packet.
inline bool storylandEncodeVagAdpcm(const std::vector<int16_t>& pcm,
    int64_t loopStartFrame, int64_t loopEndFrame,
    std::vector<uint8_t>& result, std::string& error) {
    result.clear();
    if (pcm.empty()) { error = "The replacement sound contains no samples."; return false; }
    if (pcm.size() > (size_t(UINT32_MAX) / 16u) * 28u) {
        error = "The replacement sound is too long for a VAG stream."; return false;
    }
    const size_t blocks = (pcm.size() + 27u) / 28u;
    const uint64_t encodedFrames = uint64_t(blocks) * 28u;
    const bool loop = loopStartFrame >= 0 || loopEndFrame >= 0;
    if (loop && (loopStartFrame < 0 || loopEndFrame <= loopStartFrame ||
                 loopStartFrame % 28 != 0 || uint64_t(loopEndFrame) != encodedFrames)) {
        error = "VAG loop start must be packet-aligned and loop end must be the padded end of the sound.";
        return false;
    }
    static constexpr int coefficients[5][2] = {{0,0},{60,0},{115,-52},{98,-55},{122,-60}};
    result.reserve(blocks * 16u);
    int history1 = 0, history2 = 0;
    for (size_t block = 0; block < blocks; ++block) {
        uint64_t bestError = std::numeric_limits<uint64_t>::max();
        unsigned bestPredictor = 0, bestShift = 0;
        std::array<int8_t, 28> bestNibbles{};
        int bestHistory1 = 0, bestHistory2 = 0;
        for (unsigned predictor = 0; predictor < 5u; ++predictor) {
            for (unsigned shift = 0; shift <= 12u; ++shift) {
                int h1 = history1, h2 = history2;
                uint64_t squaredError = 0;
                std::array<int8_t, 28> nibbles{};
                const int step = 1 << (12u - shift);
                for (unsigned index = 0; index < 28u; ++index) {
                    const size_t position = block * 28u + index;
                    const int original = position < pcm.size() ? int(pcm[position]) : 0;
                    const int prediction = (h1 * coefficients[predictor][0] + h2 * coefficients[predictor][1] + 32) >> 6;
                    const int residual = original - prediction;
                    const int rounded = residual >= 0 ? (residual + step / 2) / step : -((-residual + step / 2) / step);
                    const int nibble = std::clamp(rounded, -8, 7);
                    const int decoded = std::clamp(prediction + nibble * step, -32768, 32767);
                    const int delta = original - decoded;
                    squaredError += uint64_t(int64_t(delta) * delta);
                    nibbles[index] = int8_t(nibble);
                    h2 = h1; h1 = decoded;
                }
                if (squaredError < bestError) {
                    bestError = squaredError; bestPredictor = predictor; bestShift = shift;
                    bestNibbles = nibbles; bestHistory1 = h1; bestHistory2 = h2;
                }
            }
        }
        result.push_back(uint8_t((bestPredictor << 4u) | bestShift));
        uint8_t flags = 0u;
        if (loop) {
            const size_t loopBlock = size_t(loopStartFrame / 28);
            if (block >= loopBlock) flags = 2u;
            if (block == loopBlock) flags |= 4u;
            if (block + 1u == blocks) flags |= 1u;
        } else if (block + 1u == blocks) flags = 1u;
        result.push_back(flags);
        for (unsigned index = 0; index < 28u; index += 2u)
            result.push_back(uint8_t((uint8_t(bestNibbles[index]) & 15u) |
                                     ((uint8_t(bestNibbles[index + 1u]) & 15u) << 4u)));
        history1 = bestHistory1; history2 = bestHistory2;
    }
    error.clear();
    return true;
}
