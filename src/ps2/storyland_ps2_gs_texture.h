#pragma once

#include <cstdint>

// Fixed-coordinate direct-colour texture addressing and filtering.
// Indexed formats and inverted region clamp bounds are unsupported.
class StorylandPs2GsTexture32 {
public:
    bool configure(std::uint64_t tex0, std::uint64_t clamp, bool linearFilter) {
        const auto psm = (tex0 >> 20) & 63u;
        const auto widthExponent = (tex0 >> 26) & 15u;
        const auto heightExponent = (tex0 >> 30) & 15u;
        const auto clampU = clamp & 3u;
        const auto clampV = (clamp >> 2) & 3u;
        const auto bufferWidth = (tex0 >> 14) & 63u;
        const auto minU = std::uint32_t((clamp >> 4) & 0x3ffu);
        const auto maxU = std::uint32_t((clamp >> 14) & 0x3ffu);
        const auto minV = std::uint32_t((clamp >> 24) & 0x3ffu);
        const auto maxV = std::uint32_t((clamp >> 34) & 0x3ffu);
        if (psm > 2 || !bufferWidth || widthExponent > 10 || heightExponent > 10 ||
            (clampU == 2 && minU > maxU) || (clampV == 2 && minV > maxV)) {
            valid_ = false;
            return false;
        }
        base_ = std::uint32_t(tex0 & 0x3fffu);
        format_ = std::uint8_t(psm);
        bufferWidth_ = std::uint32_t(bufferWidth);
        width_ = 1u << widthExponent;
        height_ = 1u << heightExponent;
        modeU_ = std::uint8_t(clampU);
        modeV_ = std::uint8_t(clampV);
        linearFilter_ = linearFilter;
        minU_ = minU; maxU_ = maxU;
        minV_ = minV; maxV_ = maxV;
        valid_ = true;
        return true;
    }

    std::uint8_t format() const { return format_; }

    template<typename ReadPixel>
    bool sample(std::int32_t u16, std::int32_t v16, ReadPixel readPixel,
                std::uint32_t& value) const {
        if (!valid_) return false;
        if (!linearFilter_) {
            const auto u = coordinate(u16, width_, modeU_, minU_, maxU_);
            const auto v = coordinate(v16, height_, modeV_, minV_, maxV_);
            value = readPixel(base_, bufferWidth_, u, v);
            return true;
        }
        // Texel centers are at n + 0.5. Resolve each of the four taps
        // independently so filtering also respects repeat and region modes.
        const std::int64_t x = std::int64_t(u16) - 8;
        const std::int64_t y = std::int64_t(v16) - 8;
        const auto left = coordinate(x, width_, modeU_, minU_, maxU_);
        const auto right = coordinate(x + 16, width_, modeU_, minU_, maxU_);
        const auto top = coordinate(y, height_, modeV_, minV_, maxV_);
        const auto bottom = coordinate(y + 16, height_, modeV_, minV_, maxV_);
        const unsigned fx = unsigned((x % 16 + 16) % 16);
        const unsigned fy = unsigned((y % 16 + 16) % 16);
        const std::uint32_t samples[] = {
            readPixel(base_, bufferWidth_, left, top),
            readPixel(base_, bufferWidth_, right, top),
            readPixel(base_, bufferWidth_, left, bottom),
            readPixel(base_, bufferWidth_, right, bottom)
        };
        const unsigned weights[] = {(16 - fx) * (16 - fy), fx * (16 - fy),
                                    (16 - fx) * fy, fx * fy};
        value = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) {
            unsigned component = 0;
            for (unsigned i = 0; i < 4; ++i)
                component += ((samples[i] >> shift) & 255u) * weights[i];
            value |= (component / 256u) << shift;
        }
        return true;
    }

private:
    static std::uint32_t coordinate(std::int64_t fixed, std::uint32_t size,
                                    std::uint8_t mode, std::uint32_t minimum,
                                    std::uint32_t maximum) {
        // Division in C++ truncates toward zero; GS coordinates need floor for negatives.
        std::int64_t pixel = fixed / 16;
        if (fixed < 0 && fixed % 16) --pixel;
        if (mode == 0) return std::uint32_t(pixel) & (size - 1u);
        if (mode == 3) return (std::uint32_t(pixel) & minimum) | maximum;
        const auto low = mode == 2 ? minimum : 0u;
        const auto high = mode == 2 ? maximum : size - 1u;
        if (pixel < std::int32_t(low)) return low;
        if (std::uint32_t(pixel) > high) return high;
        return std::uint32_t(pixel);
    }
    std::uint32_t base_ = 0, bufferWidth_ = 0, width_ = 0, height_ = 0;
    std::uint32_t minU_ = 0, maxU_ = 0, minV_ = 0, maxV_ = 0;
    std::uint8_t modeU_ = 0, modeV_ = 0, format_ = 0;
    bool valid_ = false;
    bool linearFilter_ = false;
};
