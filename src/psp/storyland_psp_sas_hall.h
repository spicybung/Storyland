#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

// Approximate stereo hall reverb at the SAS sample rate. This is not a
// reconstruction of the PSP effect processor or its preset coefficients.
class StorylandPspSasHall {
public:
    std::array<std::int32_t, 2> process(std::int32_t left, std::int32_t right) {
        const std::array<std::int32_t, 2> input{{left, right}};
        std::array<std::int32_t, 2> output{};
        for (unsigned channel = 0; channel < 2; ++channel) {
            std::int64_t sum = 0;
            for (unsigned i = 0; i < 4; ++i) {
                auto& delay = combs_[channel][i];
                const auto length = combLengths_[i] + channel * 23u;
                const auto delayed = delay.samples[delay.position];
                delay.samples[delay.position] = clampSample(
                    std::int64_t(input[channel]) / 4 + std::int64_t(delayed) * 3 / 4);
                delay.position = (delay.position + 1) % length;
                sum += delayed;
            }
            std::int32_t value = clampSample(sum / 4);
            for (unsigned i = 0; i < 2; ++i) {
                auto& delay = diffusers_[channel][i];
                const auto length = diffuserLengths_[i] + channel * 13u;
                const auto delayed = delay.samples[delay.position];
                const auto next = clampSample(std::int64_t(value) + std::int64_t(delayed) / 2);
                value = clampSample(std::int64_t(delayed) - std::int64_t(value) / 2);
                delay.samples[delay.position] = next;
                delay.position = (delay.position + 1) % length;
            }
            output[channel] = value;
        }
        return output;
    }

private:
    static std::int32_t clampSample(std::int64_t value) {
        return static_cast<std::int32_t>(std::max<std::int64_t>(-32768, std::min<std::int64_t>(32767, value)));
    }
    struct Delay {
        std::array<std::int16_t, 2048> samples{};
        std::uint32_t position = 0;
    };
    static constexpr std::array<std::uint32_t, 4> combLengths_{{1423, 1531, 1613, 1747}};
    static constexpr std::array<std::uint32_t, 2> diffuserLengths_{{225, 556}};
    std::array<std::array<Delay, 4>, 2> combs_{};
    std::array<std::array<Delay, 2>, 2> diffusers_{};
};
