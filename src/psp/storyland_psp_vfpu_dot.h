#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

// Hardware-derived four-term VFPU dot product.
// Copyright (c) 2012- PPSSPP Project.
// SPDX-License-Identifier: GPL-2.0-or-later
// Adapted from PPSSPP Core/MIPS/MIPSVFPUUtils.cpp, vfpu_dot_reference:
// https://github.com/hrydgard/ppsspp/issues/21070#issuecomment-4640382516
// Distributed under GNU GPL version 2 or later; this project uses GPL v3.
namespace storylandPspVfpuDot {

inline std::uint32_t evaluate(const std::array<std::uint32_t, 4>& left,
                              const std::array<std::uint32_t, 4>& right) {
    constexpr std::uint32_t hiddenBit = 1u << 23u;
    std::array<int, 4> exponents{};
    std::array<std::uint32_t, 4> products{};
    std::array<bool, 4> negative{};
    int maximumExponent = -254;
    int infinitySign = 0;
    for (unsigned lane = 0; lane < 4; ++lane) {
        const auto x = left[lane], y = right[lane];
        const unsigned xe = (x >> 23u) & 255u, ye = (y >> 23u) & 255u;
        const std::uint32_t xm = x & (hiddenBit - 1u), ym = y & (hiddenBit - 1u);
        negative[lane] = ((x ^ y) >> 31u) != 0;
        if (xe == 255u || ye == 255u) {
            if ((xe == 255u && (xm || ye == 0u)) || (ye == 255u && (ym || xe == 0u)))
                return 0x7f800001u;
            const int currentSign = negative[lane] ? -1 : 1;
            if (infinitySign && infinitySign != currentSign) return 0x7f800001u;
            infinitySign = currentSign;
        }
        exponents[lane] = int(xe + ye) - 254;
        const std::uint64_t wide = std::uint64_t(hiddenBit + xm) * (hiddenBit + ym);
        products[lane] = std::uint32_t(wide >> 21u);
        if (wide & ((std::uint64_t(1) << 21u) - 1u)) products[lane] |= 1u;
        if (!xe || !ye) { exponents[lane] = -254; products[lane] = 0; }
        maximumExponent = std::max(maximumExponent, exponents[lane]);
    }
    if (infinitySign) return infinitySign < 0 ? 0xff800000u : 0x7f800000u;

    std::int64_t sum = 0;
    for (unsigned lane = 0; lane < 4; ++lane) {
        const unsigned shift = unsigned(std::min(28, maximumExponent - exponents[lane]));
        const std::int64_t aligned = products[lane] >> shift;
        sum += negative[lane] ? -aligned : aligned;
    }
    std::uint32_t magnitude = std::uint32_t(sum < 0 ? -sum : sum) >> 2u;
    if (magnitude) {
        unsigned topBit = 0;
        for (std::uint32_t remainder = magnitude; remainder > 1; remainder >>= 1u) ++topBit;
        const int shift = int(topBit) - 23;
        maximumExponent += shift;
        if (shift > 0) {
            const auto discardedMask = (1u << unsigned(shift)) - 1u;
            const auto discarded = magnitude & discardedMask;
            const auto midpoint = 1u << unsigned(shift - 1);
            magnitude >>= unsigned(shift);
            if (discarded > midpoint || (discarded == midpoint && (magnitude & 1u))) ++magnitude;
            if (magnitude >= 2u * hiddenBit) { magnitude >>= 1u; ++maximumExponent; }
        } else if (shift < 0) {
            magnitude <<= unsigned(-shift);
        }
    } else {
        maximumExponent = -128;
    }
    if (maximumExponent <= -127) { maximumExponent = -127; magnitude = 0; }
    if (maximumExponent >= 128) { maximumExponent = 128; magnitude = 0; }
    return (sum < 0 ? 0x80000000u : 0u) |
        (std::uint32_t(maximumExponent + 127) << 23u) | (magnitude & 0x007fffffu);
}
}
