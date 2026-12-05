#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

struct StorylandNativeModelTime {
    bool timed = false;
    uint8_t on = 0;
    uint8_t off = 0;
};

inline StorylandNativeModelTime storylandReadNativeModelTime(
    const std::vector<uint8_t>& data, size_t modelOffset, bool vcs) {
    StorylandNativeModelTime time;
    const size_t clockOffset = vcs ? 0x40u : 0x3cu;
    if (modelOffset > data.size() || data.size() - modelOffset <= 0x10u ||
        data[modelOffset + 0x10u] != 3u || data.size() - modelOffset < clockOffset + 8u)
        return time;
    const auto readWord = [&](size_t offset) {
        return uint32_t(data[offset]) | (uint32_t(data[offset + 1]) << 8u) |
            (uint32_t(data[offset + 2]) << 16u) | (uint32_t(data[offset + 3]) << 24u);
    };
    const uint32_t on = readWord(modelOffset + clockOffset);
    const uint32_t off = readWord(modelOffset + clockOffset + 4u);
    if (on > 24u || off > 24u) return time;
    time.timed = true;
    time.on = uint8_t(on);
    time.off = uint8_t(off);
    return time;
}

inline bool storylandNativeModelTimeVisible(const StorylandNativeModelTime& time, float hour) {
    if (!time.timed || !std::isfinite(hour)) return true;
    float current = hour;
    if (current < 0.0f || current >= 24.0f) {
        current = std::fmod(current, 24.0f);
        if (current < 0.0f) current += 24.0f;
    }
    const int currentHour = int(current);
    if (time.on > time.off) return currentHour >= time.on || currentHour < time.off;
    return currentHour >= time.on && currentHour < time.off;
}
