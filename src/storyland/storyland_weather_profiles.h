#pragma once
#include "src/storyland/storyland_environment.h"
#include <array>
#include <cstdint>

enum class StorylandWeatherProfile : unsigned {
    LcsPs2, LcsPsp, VcsPs2, VcsPsp, Manhunt2
};

inline constexpr unsigned StorylandWeatherProfileCount = 5;
inline constexpr unsigned StorylandNativeWeatherProfileCount = 4;
inline constexpr unsigned StorylandWeatherCommandStride = 16;
inline constexpr unsigned StorylandWeatherLoadOffset = 8;

inline constexpr bool storylandValidWeatherProfile(StorylandWeatherProfile profile) {
    return unsigned(profile) < StorylandWeatherProfileCount;
}
inline constexpr bool storylandNativeWeatherProfile(StorylandWeatherProfile profile) {
    return unsigned(profile) < StorylandNativeWeatherProfileCount;
}
inline constexpr StorylandWeatherProfile storylandWeatherProfile(bool vcs, bool psp) {
    return StorylandWeatherProfile((vcs ? 2u : 0u) + (psp ? 1u : 0u));
}
inline constexpr bool storylandWeatherProfileVcs(StorylandWeatherProfile profile) {
    return profile == StorylandWeatherProfile::VcsPs2 || profile == StorylandWeatherProfile::VcsPsp;
}
inline constexpr bool storylandWeatherProfilePsp(StorylandWeatherProfile profile) {
    return profile == StorylandWeatherProfile::LcsPsp || profile == StorylandWeatherProfile::VcsPsp;
}
inline const char* storylandWeatherProfileName(StorylandWeatherProfile profile) {
    constexpr std::array<const char*, StorylandWeatherProfileCount> names{{
        "LCS PS2", "LCS PSP", "VCS PS2", "VCS PSP", "Manhunt 2"}};
    return storylandValidWeatherProfile(profile) ? names[unsigned(profile)] : "Unknown";
}
inline constexpr unsigned storylandWeatherCount(StorylandWeatherProfile profile) {
    return storylandNativeWeatherProfile(profile) ? 8u :
        profile == StorylandWeatherProfile::Manhunt2 ? 6u : 0u;
}
inline const char* storylandWeatherName(StorylandWeatherProfile profile, unsigned weather) {
    constexpr std::array<const char*, 6> manhunt{{
        "Clear", "Cloudy", "Rainy", "Foggy", "Windy", "Thunderstorm"}};
    if(weather >= storylandWeatherCount(profile)) return "Unknown";
    return profile == StorylandWeatherProfile::Manhunt2 ? manhunt[weather] :
        storylandNativeWeatherName(weather, storylandWeatherProfileVcs(profile));
}
inline constexpr bool storylandWeatherProfileAvailable(StorylandWeatherProfile profile,
    bool playing, StorylandWeatherProfile game) {
    return storylandValidWeatherProfile(profile) && (!playing || profile == game);
}
inline constexpr float storylandNativeWeatherRain(unsigned weather) {
    return weather == 2u || weather == 5u ? 1.0f : 0.0f;
}
