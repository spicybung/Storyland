#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

// A shared, approximate hall for native VCS world effects. The game does not
// yet expose its retail room presets, so this is not console effect parity.
class StorylandNativeHallReverb {
public:
    explicit StorylandNativeHallReverb(unsigned sampleRate) {
        const unsigned rate = std::max(sampleRate, 8000u);
        constexpr std::array<unsigned, 4> combMilliseconds{{31, 37, 41, 47}};
        constexpr std::array<unsigned, 2> diffusionMilliseconds{{5, 12}};
        for (unsigned channel = 0; channel < 2; ++channel) {
            for (unsigned index = 0; index < combMilliseconds.size(); ++index) {
                const unsigned milliseconds = combMilliseconds[index] + channel;
                combs[channel][index].samples.resize(std::max(1u, rate * milliseconds / 1000u));
            }
            for (unsigned index = 0; index < diffusionMilliseconds.size(); ++index) {
                const unsigned milliseconds = diffusionMilliseconds[index] + channel;
                diffusers[channel][index].samples.resize(std::max(1u, rate * milliseconds / 1000u));
            }
        }
    }

    std::array<float, 2> process(float left, float right) {
        const std::array<float, 2> input{{left, right}};
        std::array<float, 2> output{};
        for (unsigned channel = 0; channel < 2; ++channel) {
            float sum = 0.0f;
            for (auto& delay : combs[channel]) {
                const float delayed = delay.samples[delay.position];
                delay.samples[delay.position] = input[channel] * 0.25f + delayed * 0.74f;
                delay.position = (delay.position + 1) % delay.samples.size();
                sum += delayed;
            }
            float value = sum * 0.25f;
            for (auto& delay : diffusers[channel]) {
                const float delayed = delay.samples[delay.position];
                delay.samples[delay.position] = value + delayed * 0.5f;
                value = delayed - value * 0.5f;
                delay.position = (delay.position + 1) % delay.samples.size();
            }
            output[channel] = value;
        }
        return output;
    }

    void reset() {
        for (auto& channel : combs) for (auto& delay : channel) delay.clear();
        for (auto& channel : diffusers) for (auto& delay : channel) delay.clear();
    }

private:
    struct Delay {
        std::vector<float> samples;
        std::size_t position = 0;
        void clear() {
            std::fill(samples.begin(), samples.end(), 0.0f);
            position = 0;
        }
    };
    std::array<std::array<Delay, 4>, 2> combs;
    std::array<std::array<Delay, 2>, 2> diffusers;
};
