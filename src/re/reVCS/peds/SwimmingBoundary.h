#pragma once
#include <algorithm>
#include <array>
#include <cmath>

struct StorylandVcsSwimmingBoundary {
    float strength = 0;
    float waveStrength = 0;
    float velocity = 0;

    void setEnabled(bool enabled) {
        strength = enabled ? 0.0f : -1.0f;
    }

    float advance(float x, float y, bool inWater, float seconds) {
        if (strength <= -1.0f) {
            strength = -1.0f;
            waveStrength = 0;
            velocity = 0;
            return 0;
        }
        // SLUS-21590 0x1AAA90, 0x1AAB38 and globals 0x48651C..0x48652C.
        constexpr std::array<std::array<float,2>,7> points{{
            {-500, -2000}, {-500, -1010}, {-108, -600}, {-108, -300},
            {-380, 380}, {-70, 1515}, {-70, 2000}
        }};
        float force = 0;
        strength = 0;
        if (!inWater) {
            velocity = 0;
        } else {
            for (size_t index = 0; index + 1 < points.size(); ++index) {
                const auto& begin = points[index];
                const auto& end = points[index + 1];
                if (y < begin[1] || y > end[1]) continue;
                const float fraction = (y - begin[1]) / (end[1] - begin[1]);
                const float boundary = begin[0] + fraction * (end[0] - begin[0]);
                if (x > boundary - 40.0f) {
                    strength = std::min(1.0f, (x - boundary + 40.0f) / 40.0f);
                    force = -8.0f * strength;
                }
                // Adjacent segments share endpoints; process a vertex only once.
                break;
            }
        }
        // Preserve the existing blend at 50 Hz and scale it by elapsed time
        // so waves decay at the same rate at any frame rate.
        if (std::isfinite(seconds) && seconds > 0) {
            const float blend = -std::expm1(std::log(0.9f) * seconds * 50.0f);
            waveStrength += (strength - waveStrength) * blend;
        }
        return force;
    }

    void advanceCurrent(float force, float playerMass, float seconds, float nativeRate) {
        if (!std::isfinite(seconds) || seconds <= 0 ||
            !std::isfinite(nativeRate) || nativeRate <= 0) return;
        // Preserve the existing 50 Hz impulse and damping while integrating
        // over elapsed time, so the current does not depend on frame rate.
        const float damping = std::exp(-4.0f * seconds);
        const float nativeDamping = std::exp(-4.0f / nativeRate);
        const float impulseSteps = -std::expm1(-4.0f * seconds) /
            -std::expm1(-4.0f / nativeRate);
        const float impulse = force * nativeRate / std::max(1.0f, playerMass);
        velocity = velocity * damping + impulse * nativeDamping * impulseSteps;
        velocity = std::clamp(velocity, -4.0f * nativeRate, 4.0f * nativeRate);
    }

    float waterWind(float weatherWind) const {
        return std::clamp(weatherWind + waveStrength, 0.0f, 1.0f);
    }

    template<class Archive> void saveState(Archive& archive) {
        archive(strength, waveStrength, velocity);
    }
};
