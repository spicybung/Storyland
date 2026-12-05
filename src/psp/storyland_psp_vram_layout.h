#pragma once

#include <cstdint>

// PSP-1000 2 MiB EDRAM address mappings measured on hardware by PPSSPP:
// https://www.ppsspp.org/docs/psp-hardware/gpu/image-formats/
// This helper maps addresses only; it does not model caches, access permissions,
// 4 MiB EDRAM on later PSP models, or memory contents.
struct StorylandPspVramLayout {
    static constexpr std::uint32_t Base = 0x04000000u;
    static constexpr std::uint32_t Size = 0x00200000u;
    static constexpr std::uint32_t MirrorCount = 4u;

    static bool validTranslation(std::uint32_t translation) {
        return translation == 0 || translation == 512 || translation == 1024 ||
               translation == 2048 || translation == 4096;
    }

    // Map a byte offset in the linear depth view to the raw EDRAM offset.
    // The transform uses the absolute EDRAM offset, not an offset relative to
    // the start of a particular depth buffer.
    static bool depthOffset(std::uint32_t offset, bool color32,
                            std::uint32_t translation, std::uint32_t& result) {
        if (offset >= Size || !validTranslation(translation)) return false;
        std::uint32_t mapped = offset;
        if (translation == 0) {
            if (color32) {
                const std::uint32_t low = (mapped & 0x200u) << 1u;
                const std::uint32_t high = (mapped & 0x400u) >> 1u;
                mapped = (mapped & ~0x600u) | low | high;
            }
            mapped ^= 0x600u;
        } else {
            if (color32) {
                const std::uint32_t fieldMask = translation - 32u;
                const std::uint32_t top = (mapped & (translation >> 1u)) != 0 ? 32u : 0u;
                const std::uint32_t shifted = ((mapped & fieldMask) << 1u) & fieldMask;
                mapped = (mapped & ~fieldMask) | shifted | top;
            }
            mapped ^= (translation << 3u) | 0x40u;
        }
        if (mapped >= Size) return false;
        result = mapped;
        return true;
    }

    static bool depthPixel(std::uint32_t bufferOffset, std::uint32_t stride,
                           std::uint32_t x, std::uint32_t y, bool color32,
                           std::uint32_t translation, std::uint32_t& result) {
        if ((bufferOffset & 1u) || bufferOffset >= Size - 1u) return false;
        const std::uint64_t pixels = std::uint64_t(y) * stride + x;
        if (pixels > (Size - 2u - bufferOffset) / 2u) return false;
        const std::uint64_t offset = std::uint64_t(bufferOffset) + pixels * 2u;
        return depthOffset(static_cast<std::uint32_t>(offset), color32, translation, result);
    }

    // Mirrors 1 and 3 expose the 16-bit- and 32-bit-color depth layouts as
    // linear views. Mirrors 0 and 2 expose the raw EDRAM bytes.
    static bool address(std::uint32_t guestAddress, std::uint32_t translation,
                        std::uint32_t& result) {
        const std::uint32_t segment = guestAddress & 0xe0000000u;
        if (segment != 0 && segment != 0x40000000u && segment != 0x80000000u &&
            segment != 0xa0000000u) return false;
        const std::uint32_t physical = guestAddress & 0x1fffffffu;
        if (physical < Base || physical >= Base + Size * MirrorCount ||
            !validTranslation(translation)) return false;
        const std::uint32_t relative = physical - Base;
        const std::uint32_t mirror = relative / Size;
        const std::uint32_t offset = relative % Size;
        if (mirror == 0 || mirror == 2) {
            result = Base + offset;
            return true;
        }
        std::uint32_t mapped = 0;
        if (!depthOffset(offset, mirror == 3, translation, mapped)) return false;
        result = Base + mapped;
        return true;
    }
};
