#pragma once

#include <array>
#include <cstdint>

inline uint8_t storylandPspExpandFiveBits(unsigned value) {
    value &= 31u;
    return uint8_t((value << 3u) | (value >> 2u));
}

inline uint8_t storylandPspExpandSixBits(unsigned value) {
    value &= 63u;
    return uint8_t((value << 2u) | (value >> 4u));
}

inline std::array<uint8_t, 4> storylandPspDecodeColor(uint32_t value, unsigned format) {
    switch (format) {
    case 0u:
        return {storylandPspExpandFiveBits(value), storylandPspExpandSixBits(value >> 5u),
            storylandPspExpandFiveBits(value >> 11u), 255u};
    case 1u:
        return {storylandPspExpandFiveBits(value), storylandPspExpandFiveBits(value >> 5u),
            storylandPspExpandFiveBits(value >> 10u), uint8_t(value & 0x8000u ? 255u : 0u)};
    case 2u:
        return {uint8_t((value & 15u) * 17u), uint8_t(((value >> 4u) & 15u) * 17u),
            uint8_t(((value >> 8u) & 15u) * 17u), uint8_t(((value >> 12u) & 15u) * 17u)};
    case 3u:
        return {uint8_t(value), uint8_t(value >> 8u), uint8_t(value >> 16u), uint8_t(value >> 24u)};
    default:
        return {};
    }
}
