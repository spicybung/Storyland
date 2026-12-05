#pragma once

#include "storyland_psp_bus.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

// Level-zero PSP textures. The palette is a snapshot of GE CLUT
// RAM already converted to little-endian RGBA8888; this class does not perform
// the GE CLUT load command or emulate its texture cache.
class StorylandPspGeTexture {
public:
    std::uint32_t address = 0;
    std::uint32_t bufferWidth = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t format = 0;
    bool swizzled = false;
    bool linear = false;
    bool clampU = false;
    bool clampV = false;
    std::array<std::uint32_t, 512> palette{};
    std::uint32_t paletteSize = 0;
    std::uint32_t clutShift = 0;
    std::uint32_t clutMask = 255;
    std::uint32_t clutStart = 0;

    bool sample(const StorylandPspBus& bus, float u, float v,
                std::uint32_t& rgba, std::string& error) const {
        return sampleWithFilter(bus, u, v, linear, rgba, error);
    }

    bool sampleWithFilter(const StorylandPspBus& bus, float u, float v, bool filtered,
                          std::uint32_t& rgba, std::string& error) const {
        if (!filtered) return sampleNearest(bus, u, v, rgba, error);
        if (!std::isfinite(u) || !std::isfinite(v)) {
            error = "Unsupported PSP texture coordinates.";
            return false;
        }
        // The GE uses four fractional bits and truncates both lerp stages.
        // The preceding float-based coordinate interpolation is approximate.
        const double texelU = std::trunc(double(u) * 16.0) / 16.0 - 0.5;
        const double texelV = std::trunc(double(v) * 16.0) / 16.0 - 0.5;
        const double left = std::floor(texelU), top = std::floor(texelV);
        const unsigned weightU = unsigned((texelU - left) * 16.0);
        const unsigned weightV = unsigned((texelV - top) * 16.0);
        std::uint32_t samples[4]{};
        if (!sampleNearest(bus, float(left), float(top), samples[0], error) ||
            !sampleNearest(bus, float(left + 1), float(top), samples[1], error) ||
            !sampleNearest(bus, float(left), float(top + 1), samples[2], error) ||
            !sampleNearest(bus, float(left + 1), float(top + 1), samples[3], error)) return false;
        std::uint32_t result = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) {
            const auto a = (((samples[0] >> shift) & 255u) * (16u - weightU) +
                            ((samples[1] >> shift) & 255u) * weightU) >> 4u;
            const auto b = (((samples[2] >> shift) & 255u) * (16u - weightU) +
                            ((samples[3] >> shift) & 255u) * weightU) >> 4u;
            result |= ((a * (16u - weightV) + b * weightV) >> 4u) << shift;
        }
        rgba = result;
        error.clear();
        return true;
    }

private:
    bool sampleNearest(const StorylandPspBus& bus, float u, float v,
                       std::uint32_t& rgba, std::string& error) const {
        if (format > 5 || !powerOfTwo(width) || !powerOfTwo(height) ||
            width > 512 || height > 512 || bufferWidth < width ||
            bufferWidth > 2048 || !std::isfinite(u) || !std::isfinite(v)) {
            error = "Unsupported PSP texture format, dimensions or coordinates.";
            return false;
        }
        const std::uint32_t bitsPerPixel = format == 5 ? 8u : format == 4 ? 4u : format == 3 ? 32u : 16u;
        const std::uint64_t rowBits = std::uint64_t(bufferWidth) * bitsPerPixel;
        if ((rowBits & 7u) || (swizzled && ((rowBits / 8u) & 15u))) {
            error = "Unsupported PSP texture stride for selected layout.";
            return false;
        }
        const std::uint32_t x = coordinate(u, width, clampU);
        const std::uint32_t y = coordinate(v, height, clampV);
        const std::uint64_t xByte = std::uint64_t(x) * bitsPerPixel / 8u;
        const std::uint64_t rowBytes = rowBits / 8u;
        const std::uint64_t offset = swizzled
            ? ((std::uint64_t(y / 8u) * (rowBytes / 16u) + xByte / 16u) * 128u
               + std::uint64_t(y % 8u) * 16u + xByte % 16u)
            : std::uint64_t(y) * rowBytes + xByte;
        const unsigned byteCount = bitsPerPixel >= 8 ? bitsPerPixel / 8u : 1u;
        if (offset + byteCount - 1u > std::numeric_limits<std::uint32_t>::max() - std::uint64_t(address)) {
            error = "PSP texture address overflow.";
            return false;
        }
        std::uint32_t value = 0;
        for (unsigned i = 0; i < byteCount; ++i) {
            std::uint8_t byte = 0;
            if (!bus.read8(address + std::uint32_t(offset) + i, byte)) {
                error = "Cannot read PSP texture memory.";
                return false;
            }
            value |= std::uint32_t(byte) << (8u * i);
        }
        if (format == 4 || format == 5) {
            if (format == 4) value = (value >> ((x & 1u) * 4u)) & 15u;
            if (clutShift > 31 || clutMask > 255 || clutStart > 31 || paletteSize > palette.size()) {
                error = "Unsupported PSP CLUT configuration.";
                return false;
            }
            const std::uint32_t index = ((value >> clutShift) & clutMask) | (clutStart << 4u);
            if (index >= paletteSize) {
                error = "PSP texture references a CLUT entry that has not been loaded.";
                return false;
            }
            rgba = palette[index];
        } else if (format == 3) {
            rgba = value;
        } else {
            const auto expand4 = [](std::uint32_t channel) { return (channel << 4u) | channel; };
            const auto expand5 = [](std::uint32_t channel) { return (channel << 3u) | (channel >> 2u); };
            const auto expand6 = [](std::uint32_t channel) { return (channel << 2u) | (channel >> 4u); };
            std::uint32_t red = 0, green = 0, blue = 0, alpha = 255;
            if (format == 0) {
                red = expand5(value & 31u);
                green = expand6((value >> 5u) & 63u);
                blue = expand5((value >> 11u) & 31u);
            } else if (format == 1) {
                red = expand5(value & 31u);
                green = expand5((value >> 5u) & 31u);
                blue = expand5((value >> 10u) & 31u);
                alpha = (value & 0x8000u) ? 255u : 0u;
            } else {
                red = expand4(value & 15u);
                green = expand4((value >> 4u) & 15u);
                blue = expand4((value >> 8u) & 15u);
                alpha = expand4((value >> 12u) & 15u);
            }
            rgba = red | (green << 8u) | (blue << 16u) | (alpha << 24u);
        }
        error.clear();
        return true;
    }

    static bool powerOfTwo(std::uint32_t value) {
        return value && !(value & (value - 1u));
    }
    static std::uint32_t coordinate(float value, std::uint32_t size, bool clamp) {
        const double floored = std::floor(static_cast<double>(value));
        if (clamp) {
            if (floored < 0) return 0;
            if (floored >= size) return size - 1u;
            return static_cast<std::uint32_t>(floored);
        }
        double wrapped = std::fmod(floored, static_cast<double>(size));
        if (wrapped < 0) wrapped += size;
        return static_cast<std::uint32_t>(wrapped);
    }
};
