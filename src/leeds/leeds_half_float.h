#pragma once

#include <cstdint>
#include <cstring>

// Convert coordinates and bounds to the 16-bit floating point form used by IMG.
inline uint16_t storylandArchiveFloatToHalf(float value) {
    uint32_t bits = 0u;
    std::memcpy(&bits, &value, sizeof(bits));
    const uint32_t sign = (bits >> 16u) & 0x8000u;
    const int32_t exponent = int32_t((bits >> 23u) & 0xFFu) - 127 + 15;
    uint32_t mantissa = bits & 0x007FFFFFu;

    if (((bits >> 23u) & 0xFFu) == 0xFFu) {
        return uint16_t(sign | (mantissa != 0u ? 0x7E00u : 0x7C00u));
    }
    if (exponent <= 0) {
        if (exponent < -10) return uint16_t(sign);
        mantissa |= 0x00800000u;
        const uint32_t shift = uint32_t(14 - exponent);
        uint32_t halfMantissa = mantissa >> shift;
        if ((mantissa >> (shift - 1u)) & 1u) ++halfMantissa;
        // Rounding the largest subnormal can carry into the normal exponent.
        return uint16_t(sign | halfMantissa);
    }
    if (exponent >= 31) return uint16_t(sign | 0x7BFFu);
    uint32_t half = sign | (uint32_t(exponent) << 10u) | (mantissa >> 13u);
    if (mantissa & 0x00001000u) ++half;
    return uint16_t(half & 0xFFFFu);
}
