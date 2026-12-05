#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

// GE DITH0..DITH3 each contain four signed four-bit coefficients, with
// column zero in the least significant nibble. Pixel coordinates select a
// repeating 4x4 pattern; alpha/stencil is never adjusted.
struct StorylandPspGeDither {
    std::array<std::uint16_t, 4> rows{};

    void setRow(unsigned row, std::uint32_t commandArgument) {
        if (row < rows.size()) rows[row] = static_cast<std::uint16_t>(commandArgument);
    }

    int value(int x, int y) const {
        const unsigned column = static_cast<unsigned>(x) & 3u;
        const unsigned row = static_cast<unsigned>(y) & 3u;
        const unsigned nibble = (rows[row] >> (column * 4u)) & 15u;
        return nibble < 8u ? static_cast<int>(nibble) : static_cast<int>(nibble) - 16;
    }

    std::uint32_t apply(std::uint32_t color, int x, int y) const {
        const int adjustment = value(x, y);
        std::uint32_t result = color & 0xff000000u;
        for (unsigned shift = 0; shift < 24; shift += 8) {
            const int channel = static_cast<int>((color >> shift) & 0xffu);
            const auto adjusted = static_cast<std::uint32_t>(std::clamp(channel + adjustment, 0, 255));
            result |= adjusted << shift;
        }
        return result;
    }
};
