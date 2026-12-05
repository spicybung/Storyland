#pragma once

#include <cstdint>

// GS PSMCT16 stores pixels in 64x64 pages, 16x8 blocks and 16x2 columns.
// base is measured in 256-byte GS blocks; width is measured in 64-pixel pages.
namespace StorylandPs2GsPsmct16 {
constexpr std::uint32_t address(std::uint32_t base, std::uint32_t width,
                                std::uint32_t x, std::uint32_t y) {
    const std::uint32_t blockX = (x >> 4) & 3u;
    const std::uint32_t blockY = (y >> 3) & 7u;
    const std::uint32_t block = (blockY & 1u) | ((blockX & 1u) << 1) |
        ((blockY & 2u) << 1) | ((blockX & 2u) << 2) | ((blockY & 4u) << 2);
    const std::uint32_t localX = x & 15u;
    const std::uint32_t halfword = ((localX & 1u) << 1) | ((localX & 2u) << 2) |
        ((localX & 4u) << 2) | ((localX & 8u) >> 3) | ((y & 1u) << 2);
    const std::uint32_t page = (base >> 5) + (y >> 6) * width + (x >> 6);
    const std::uint32_t pageBlock = (base & 31u) + block;
    return (((page + (pageBlock >> 5)) << 13) + ((pageBlock & 31u) << 8) +
            (((y >> 1) & 3u) << 6) + (halfword << 1)) & 0x3fffffu;
}

constexpr std::uint16_t imagePixel(std::uint64_t low, std::uint64_t high, unsigned index) {
    return std::uint16_t((index < 4 ? low : high) >> ((index & 3u) * 16));
}
}
