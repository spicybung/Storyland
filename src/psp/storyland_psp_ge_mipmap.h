#pragma once

#include "storyland_psp_ge_texture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

// Bounded GE mip selection. The caller supplies q=1/w; using the current
// pixel's q instead of the GE's four-pixel-span q is an approximation.
class StorylandPspGeMipTexture {
public:
    std::array<StorylandPspGeTexture, 8> levels{};
    unsigned maxLevel = 0;
    std::uint32_t filter = 0;
    std::uint32_t levelMode = 0;
    float slope = 1.0f;

    bool sample(const StorylandPspBus& bus, float u, float v, float q,
                std::uint32_t& rgba, std::string& error) const {
        const unsigned minFilter = filter & 7u;
        const unsigned magFilter = (filter >> 8) & 7u;
        const unsigned mode = levelMode & 3u;
        if (maxLevel >= levels.size() || (filter & ~0x107u) ||
            (minFilter > 1u && minFilter < 4u) || magFilter > 1u ||
            (levelMode & ~0xff0003u) || (mode != 1u && mode != 2u) ||
            !std::isfinite(u) || !std::isfinite(v) ||
            !levels[0].width || !levels[0].height) {
            error = "Unsupported PSP mipmap state or coordinates.";
            return false;
        }
        const unsigned rawBias = (levelMode >> 16) & 255u;
        const int bias = rawBias < 128u ? int(rawBias) : int(rawBias) - 256;
        int detail = bias;
        if (mode == 2u) {
            if (!std::isfinite(q) || q <= 0.0f || !std::isfinite(slope) || slope <= 0.0f ||
                std::fpclassify(q) == FP_SUBNORMAL || std::fpclassify(slope) == FP_SUBNORMAL) {
                error = "Unsupported PSP mipmap reciprocal W or slope.";
                return false;
            }
            const auto log16 = [](float value) {
                std::uint32_t bits = 0;
                std::memcpy(&bits, &value, sizeof(bits));
                return int((bits >> 19) & 0xfffu) - 127 * 16;
            };
            detail = 16 + log16(slope) - log16(q) + bias;
        }
        const bool magnified = detail <= 0;
        const int clamped = std::max(0, std::min(detail, int(maxLevel * 16u)));
        unsigned first = 0, second = 0, weight = 0;
        bool linear = magnified ? magFilter != 0 : (minFilter & 1u) != 0;
        if (!magnified && minFilter >= 4u) {
            if (minFilter & 2u) {
                first = unsigned(clamped) >> 4;
                weight = unsigned(clamped) & 15u;
                second = weight ? std::min(first + 1u, maxLevel) : first;
            } else {
                first = std::min((unsigned(clamped) + 8u) >> 4, maxLevel);
                second = first;
            }
        }
        const auto sampleLevel = [&](unsigned index, std::uint32_t& pixel) {
            const auto& level = levels[index];
            const float su = u * (float(level.width) / float(levels[0].width));
            const float sv = v * (float(level.height) / float(levels[0].height));
            return level.sampleWithFilter(bus, su, sv, linear, pixel, error);
        };
        std::uint32_t a = 0;
        if (!sampleLevel(first, a)) return false;
        if (second == first) { rgba = a; error.clear(); return true; }
        std::uint32_t b = 0;
        if (!sampleLevel(second, b)) return false;
        std::uint32_t mixed = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) {
            const unsigned av = (a >> shift) & 255u, bv = (b >> shift) & 255u;
            mixed |= ((av * (16u - weight) + bv * weight) >> 4) << shift;
        }
        rgba = mixed;
        error.clear();
        return true;
    }
};
