#pragma once

#include "src/storyland/storyland_play_test_runtime.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <vector>

// Zombie vocals: artisticdude, Zombies Sound Pack, CC0 1.0.
// https://opengameart.org/content/zombies-sound-pack
inline constexpr std::array<const char*, 6> StorylandZombieVoiceFiles{{
    "zombie-1.wav", "zombie-4.wav", "zombie-8.wav",
    "zombie-12.wav", "zombie-17.wav", "zombie-18.wav"
}};

inline bool storylandHalloweenZombieSpeaker(const StorylandPlayTestRuntime& runtime, int speaker) {
    if (!runtime.crime.vcs || !runtime.cheats.halloween || speaker < 0 ||
        size_t(speaker) >= runtime.pedestrians.size()) return false;
    const auto& ped = runtime.pedestrians[size_t(speaker)];
    return ped.scriptHandle < 0 && ped.zombie.active && ped.zombie.halloween;
}

struct StorylandZombieSoundState {
    uint32_t nextAt = 0;
    uint32_t lastClock = 0;
    size_t nextPedestrian = 0;
    uint32_t sequence = 0;
    bool armed = false;
};

struct StorylandZombieSound {
    size_t pedestrian = SIZE_MAX;
    size_t sample = 0;
    float gain = 0.0f;
    explicit operator bool() const { return pedestrian != SIZE_MAX; }
};

inline StorylandZombieSound storylandNextZombieSound(StorylandZombieSoundState& state,
    const StorylandPlayTestRuntime& runtime, const std::vector<StorylandNativeTrafficActor>& actors,
    const StorylandNativePoint& listener, uint32_t now, bool allowed) {
    if (!runtime.crime.vcs || !runtime.cheats.halloween) {
        state = {};
        return {};
    }
    if (!allowed) return {};
    if (!state.armed || (now < state.lastClock && state.lastClock - now < 0x80000000u)) {
        state = {};
        state.armed = true;
        state.lastClock = now;
        state.nextAt = now + 1000u;
        return {};
    }
    state.lastClock = now;
    if (int32_t(now - state.nextAt) < 0) return {};
    const size_t count = std::min(runtime.pedestrians.size(), actors.size());
    for (size_t offset = 0; offset < count; ++offset) {
        const size_t index = (state.nextPedestrian + offset) % count;
        const auto& ped = runtime.pedestrians[index];
        if (!storylandHalloweenZombieSpeaker(runtime, int(index)) || ped.health <= 0 ||
            ped.renderAlpha == 0 || ped.water.active) continue;
        const auto& point = actors[index].position;
        const float distance = std::hypot(point.x-listener.x, point.y-listener.y, point.z-listener.z);
        if (!std::isfinite(distance) || distance >= 45.0f) continue;
        state.nextPedestrian = (index + 1) % count;
        const uint32_t pick = state.sequence++;
        state.nextAt = now + 2000u + (pick % 4u) * 350u;
        return {index, size_t(pick % StorylandZombieVoiceFiles.size()),
            std::clamp(1.0f-distance/45.0f, 0.0f, 1.0f) * .85f};
    }
    state.nextAt = now + 500u;
    return {};
}

inline std::filesystem::path storylandZombieVoicePath(const std::filesystem::path& executableDirectory,
    size_t sample) {
    if (sample >= StorylandZombieVoiceFiles.size()) return {};
#if defined(__ANDROID__)
    (void)executableDirectory;
    return std::filesystem::path("halloween") / "zombie" / StorylandZombieVoiceFiles[sample];
#else
    if (executableDirectory.empty()) return {};
    return executableDirectory / "assets" / "halloween" / "zombie" / StorylandZombieVoiceFiles[sample];
#endif
}
