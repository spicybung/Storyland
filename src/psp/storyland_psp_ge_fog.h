#pragma once

#include <cmath>
#include <cstdint>
#include <string>

// Fog coordinates and fragment interpolation currently use host floating
// point; GE float24 arithmetic and its fixed-point planes are not bit exact.
inline bool storylandPspGeFogFactor(float viewZ, float end, float slope,
                                    float& output, std::string& error) {
    if (!std::isfinite(viewZ) || !std::isfinite(end) || !std::isfinite(slope)) {
        error = "Non-finite PSP GE fog input is not implemented.";
        return false;
    }
    const float factor = (viewZ + end) * slope;
    if (std::isnan(factor)) {
        error = "Indeterminate PSP GE fog factor is not implemented.";
        return false;
    }
    if (factor <= 0.0f) output = 0.0f;
    else if (factor >= 1.0f) output = 255.0f;
    else output = std::floor(factor * 256.0f);
    error.clear();
    return true;
}

// The integer mix follows the reference software renderer's fog rounding.
// Exact per-channel rounding has not been verified against PSP hardware.
inline std::uint32_t storylandPspGeFogBlend(std::uint32_t source,
                                            std::uint32_t fogColor,
                                            std::uint8_t factor) {
    std::uint32_t result = source & 0xff000000u;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        const unsigned foreground = (source >> shift) & 255u;
        const unsigned background = (fogColor >> shift) & 255u;
        const unsigned mixed = (foreground * factor +
                                background * (255u - factor) + 255u) >> 8;
        result |= mixed << shift;
    }
    return result;
}
