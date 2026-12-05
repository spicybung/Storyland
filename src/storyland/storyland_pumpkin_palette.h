#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

enum class StorylandPumpkinPalette : uint8_t { Blue, Pink, Red, Purple, Orange };
constexpr std::size_t StorylandPumpkinPaletteCount = 32;

template<class Lookup>
inline bool storylandHalloweenPumpkinModel(const Lookup& modelIdByName, int32_t model) {
    if (model < 0 || !modelIdByName) return false;
    for (const char* name : {"fire_hydrant","cardboardbox","cardboardbox2","cardboardbox4"})
        if (modelIdByName(std::string(name)) == model) return true;
    return false;
}

inline std::array<uint8_t,3> storylandPumpkinLightColor(StorylandPumpkinPalette palette) {
    constexpr std::array<std::array<uint8_t,3>,5> colors{{
        {{52,144,255}}, {{255,64,173}}, {{255,35,28}}, {{164,56,255}}, {{255,125,24}}
    }};
    const std::size_t index = std::size_t(palette);
    if (index < colors.size()) return colors[index];
    if (index >= StorylandPumpkinPaletteCount) return colors[0];
    // Keep the original five choices, then add distinct hues for dense groups.
    const float hue = float(index - colors.size()) / float(StorylandPumpkinPaletteCount - colors.size());
    const float scaled = hue * 6.0f;
    const int sector = int(scaled);
    const float fraction = scaled - float(sector);
    const float low = 0.22f, descending = 1.0f - 0.78f * fraction;
    const float ascending = low + 0.78f * fraction;
    std::array<float,3> rgb{};
    switch (sector) {
    case 0: rgb={1.0f,ascending,low}; break;
    case 1: rgb={descending,1.0f,low}; break;
    case 2: rgb={low,1.0f,ascending}; break;
    case 3: rgb={low,descending,1.0f}; break;
    case 4: rgb={ascending,low,1.0f}; break;
    default: rgb={1.0f,low,descending}; break;
    }
    return {uint8_t(rgb[0]*255.0f+0.5f),uint8_t(rgb[1]*255.0f+0.5f),
        uint8_t(rgb[2]*255.0f+0.5f)};
}

inline uint32_t storylandPumpkinHash(uint32_t bits) {
    bits ^= bits >> 16;
    bits *= 0x7feb352du;
    bits ^= bits >> 15;
    bits *= 0x846ca68bu;
    return bits ^ (bits >> 16);
}

inline StorylandPumpkinPalette storylandPumpkinPlacementPalette(float x, float y, float z) {
    uint32_t seed = 0x6f2d7c13u;
    for (const double value : {double(x), double(y), double(z)}) {
        const double cell = std::isfinite(value) ? std::round(value * 16.0) : 0.0;
        const auto coordinate = int32_t(std::clamp(cell, double(INT32_MIN), double(INT32_MAX)));
        seed = storylandPumpkinHash(seed ^ uint32_t(coordinate));
    }
    return StorylandPumpkinPalette(seed % StorylandPumpkinPaletteCount);
}

inline StorylandPumpkinPalette storylandPumpkinScriptPalette(int32_t handle) {
    return StorylandPumpkinPalette(storylandPumpkinHash(uint32_t(handle) ^ 0x831cf459u) % StorylandPumpkinPaletteCount);
}


struct StorylandPumpkinColorPoint {
    float x=0, y=0, z=0;
    StorylandPumpkinPalette preferred=StorylandPumpkinPalette::Blue;
};

inline constexpr float StorylandPumpkinNeighborDistance = 25.0f;

inline bool storylandPumpkinsNear(const StorylandPumpkinColorPoint& a,
    const StorylandPumpkinColorPoint& b) {
    const float x=a.x-b.x, y=a.y-b.y, z=a.z-b.z;
    return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z)&&
        x*x+y*y+z*z < StorylandPumpkinNeighborDistance*StorylandPumpkinNeighborDistance;
}

inline StorylandPumpkinPalette storylandChoosePumpkinColor(const StorylandPumpkinColorPoint& point,
    const std::vector<StorylandPumpkinColorPoint>& previous,
    const std::vector<StorylandPumpkinPalette>& colors) {
    std::array<unsigned, StorylandPumpkinPaletteCount> conflicts{};
    for(size_t index=0;index<previous.size()&&index<colors.size();++index)
        if(storylandPumpkinsNear(point,previous[index]))++conflicts[size_t(colors[index])];
    size_t best=size_t(point.preferred);
    for(size_t offset=1;offset<StorylandPumpkinPaletteCount;++offset) {
        const size_t color=(size_t(point.preferred)+offset)%StorylandPumpkinPaletteCount;
        if(conflicts[color]<conflicts[best])best=color;
    }
    return StorylandPumpkinPalette(best);
}

// The MDL uses the lower-right carved-face chart of the supplied atlas. The
// other faces are painted on unused islands. Preserve the rind on this chart
// by changing hue only where the companion emissive map actually contributes.
inline std::array<uint8_t,4> storylandPumpkinFacePixel(const uint8_t* base, const uint8_t* emission,
    StorylandPumpkinPalette palette) {
    std::array<uint8_t,4> result{0,0,0,base[3]};
    for (std::size_t channel = 0; channel < 3; ++channel)
        result[channel] = uint8_t(std::min(255, int(base[channel]) + int(emission[channel])));
    const int strength = std::max({emission[0], emission[1], emission[2]});
    const int weight = std::clamp(strength - 12, 0, 84);
    if (!weight) return result;
    const int high = std::max({result[0], result[1], result[2]});
    const int low = std::min({result[0], result[1], result[2]});
    const int brightness = (high * 3 + low) / 4;
    const int highlight = low / 5;
    const auto color = storylandPumpkinLightColor(palette);
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const int lit = highlight + ((brightness - highlight) * color[channel] + 127) / 255;
        result[channel] = uint8_t((result[channel] * (84 - weight) + lit * weight + 42) / 84);
    }
    return result;
}
