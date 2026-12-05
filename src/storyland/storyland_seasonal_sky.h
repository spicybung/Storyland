#pragma once

#include "src/storyland/storyland_sky.h"

namespace StorylandSeasonalSky {

inline float SmoothStep(float start, float end, float value) {
    const float amount = std::clamp((value - start) / (end - start), 0.0f, 1.0f);
    return amount * amount * (3.0f - 2.0f * amount);
}

inline float NormalizeHour(float hour) {
    if (!std::isfinite(hour)) return 12.0f;
    hour = std::fmod(hour, 24.0f);
    return hour < 0.0f ? hour + 24.0f : hour;
}

inline StorylandSkyColor Blend(StorylandSkyColor from, StorylandSkyColor to, float amount) {
    amount = std::clamp(amount, 0.0f, 1.0f);
    return {from.r + (to.r - from.r) * amount,
        from.g + (to.g - from.g) * amount,
        from.b + (to.b - from.b) * amount, from.a};
}

inline StorylandSkyColor Shade(StorylandSkyColor color, float blackAmount) {
    const float brightness = 1.0f - std::clamp(blackAmount, 0.0f, 1.0f);
    return {color.r * brightness, color.g * brightness, color.b * brightness, color.a};
}

inline StorylandSkyColor HalloweenHue(float hour) {
    constexpr StorylandSkyColor purple{0.58f, 0.075f, 0.79f, 1.0f};
    constexpr StorylandSkyColor green{0.16f, 0.81f, 0.13f, 1.0f};
    constexpr StorylandSkyColor red{0.86f, 0.075f, 0.055f, 1.0f};
    constexpr std::array<StorylandSkyColor, 7> palette{
        purple, purple, green, purple, red, purple, purple
    };
    const float phase = NormalizeHour(hour) / 4.0f;
    const unsigned index = std::min(static_cast<unsigned>(phase), 5u);
    const float amount = phase - static_cast<float>(index);
    const auto from = palette[index];
    const auto to = palette[index + 1];
    const auto isGreen = [](StorylandSkyColor color) {
        return color.g > std::max(color.r, color.b);
    };
    // Fade green out completely before introducing red or purple, and vice versa.
    // The neutral midpoint is dark gray, not black, even during daytime.
    if (isGreen(from) != isGreen(to)) {
        constexpr StorylandSkyColor neutral{0.32f, 0.32f, 0.32f, 1.0f};
        if (amount < 0.5f)
            return Blend(from, neutral, SmoothStep(0.0f, 0.5f, amount));
        return Blend(neutral, to, SmoothStep(0.5f, 1.0f, amount));
    }
    return Blend(from, to, SmoothStep(0.0f, 1.0f, amount));
}

inline StorylandSkyColor MatchHalloweenHue(StorylandSkyColor original, StorylandSkyColor hue) {
    const float intensity = std::max({original.r, original.g, original.b});
    const float peak = std::max({hue.r, hue.g, hue.b});
    if (peak <= 0.0f) return {0.0f, 0.0f, 0.0f, original.a};
    const float scale = intensity / peak;
    return {hue.r * scale, hue.g * scale, hue.b * scale, original.a};
}

inline void ApplyHalloweenWind(StorylandSkyState& state, float directionDegrees) {
    const float base = std::isfinite(state.windStrength) ? std::max(0.0f, state.windStrength) : 0.0f;
    state.windStrength = std::max(base + 0.15f, std::clamp(base * 1.35f + 0.45f, 1.05f, 3.0f));
    const float angle = (std::isfinite(directionDegrees) ? directionDegrees : 0.0f) *
        (3.14159265358979323846f / 180.0f);
    state.windX = std::cos(angle) * state.windStrength;
    state.windY = std::sin(angle) * state.windStrength;
}

inline void ApplyHalloween(StorylandSkyState& state, float hour, bool tintWorld) {
    state.christmasGreyAmount = 0.0f;
    hour = NormalizeHour(hour);
    const auto hue = HalloweenHue(hour);
    const float night = std::max(1.0f - SmoothStep(3.0f, 6.0f, hour),
        SmoothStep(19.0f, 23.0f, hour));
    const auto dark = [&](float dayBlack, float nightBlack) {
        return Shade(hue, dayBlack + (nightBlack - dayBlack) * night);
    };

    state.zenith = dark(0.62f, 1.0f);
    state.upper = dark(0.36f, 0.91f);
    state.horizon = dark(0.0f, 0.72f);
    state.lower = dark(0.48f, 0.88f);
    state.fog = dark(0.54f, 0.83f);
    state.cloud = dark(0.58f, 0.90f);
    state.cloudOpacity = std::max(state.cloudOpacity, 0.42f);

    // Celestial sprites must follow the same hue as the sky, not the old timecycle.
    const auto celestial = [&](StorylandSkyColor original, float shade) {
        auto color = Shade(hue, shade);
        color.a = original.a;
        return color;
    };
    state.sunCore = celestial(state.sunCore, 0.0f);
    state.sunCorona = celestial(state.sunCorona, 0.10f);
    state.moon = celestial(state.moon, 0.20f);
    state.starIntensity *= 0.30f;
    const float filterLuminance = state.frameFilter.r * 0.2126f +
        state.frameFilter.g * 0.7152f + state.frameFilter.b * 0.0722f;
    state.frameFilter = {filterLuminance, filterLuminance, filterLuminance, state.frameFilter.a};

    if (tintWorld) {
        const auto tint = [&](StorylandSkyColor color, float strength) {
            const float luminance = color.r * 0.2126f + color.g * 0.7152f + color.b * 0.0722f;
            const float peak = std::max({hue.r, hue.g, hue.b});
            const auto channel = [&](float value) {
                return luminance * (0.25f + 0.75f * value / peak);
            };
            return Blend(color, {channel(hue.r), channel(hue.g), channel(hue.b), color.a}, strength);
        };
        state.ambient = tint(state.ambient, 0.30f);
        state.objectAmbient = tint(state.objectAmbient, 0.30f);
        state.ambientBlur = tint(state.ambientBlur, 0.30f);
        state.objectAmbientBlur = tint(state.objectAmbientBlur, 0.30f);
        state.directional = tint(state.directional, 0.65f);
        state.sunCorona.a *= 0.75f;
    }
}

inline float ChristmasGreyAmount(unsigned previousWeather, unsigned currentWeather,
    float interpolation) {
    const auto cover = [](unsigned weather) {
        return weather == 0u || weather == 4u ? 0.0f : 1.0f;
    };
    const float amount = std::isfinite(interpolation) ? std::clamp(interpolation, 0.0f, 1.0f) : 0.0f;
    const float previous = cover(previousWeather);
    return previous + (cover(currentWeather) - previous) * amount;
}

inline void ApplyLcsChristmasWinter(StorylandSkyState& state, float hour,
    unsigned previousWeather, unsigned currentWeather, float interpolation) {
    const float overcast = ChristmasGreyAmount(previousWeather, currentWeather, interpolation);
    state.christmasGreyAmount = overcast;
    hour = NormalizeHour(hour);
    const float daylight = SmoothStep(6.0f, 9.0f, hour) *
        (1.0f - SmoothStep(16.0f, 19.0f, hour));
    const auto grey = [&](float night, float day) {
        const float value = night + (day - night) * daylight;
        return StorylandSkyColor{value, value, value, 1.0f};
    };
    const auto neutral = [&](StorylandSkyColor color) {
        const float luminance = color.r * .2126f + color.g * .7152f + color.b * .0722f;
        return Blend(color, {luminance, luminance, luminance, color.a}, overcast);
    };
    state.zenith = Blend(state.zenith, grey(.040f, .42f), overcast);
    state.upper = Blend(state.upper, grey(.055f, .51f), overcast);
    state.horizon = Blend(state.horizon, grey(.090f, .68f), overcast);
    state.lower = Blend(state.lower, grey(.065f, .50f), overcast);
    state.fog = Blend(state.fog, grey(.080f, .64f), overcast);
    state.cloud = Blend(state.cloud, grey(.055f, .51f), overcast);
    state.cloudOpacity = std::max(state.cloudOpacity, .34f + .25f * overcast);
    state.ambient = neutral(state.ambient);
    state.objectAmbient = neutral(state.objectAmbient);
    state.ambientBlur = neutral(state.ambientBlur);
    state.objectAmbientBlur = neutral(state.objectAmbientBlur);
    state.directional = Shade(neutral(state.directional), .55f * overcast);
    state.sunCore = neutral(state.sunCore);
    state.sunCorona = neutral(state.sunCorona);
    state.moon = neutral(state.moon);
    state.frameFilter = neutral(state.frameFilter);
    state.sunCore.a *= 1.0f - .85f * overcast;
    state.sunCorona.a *= 1.0f - .90f * overcast;
    state.moon.a *= 1.0f - .70f * overcast;
    state.starIntensity *= 1.0f - .90f * overcast;
    state.shadowStrength *= 1.0f - .60f * overcast;
    state.rainIntensity = 0.0f;
    state.lightningIntensity = 0.0f;
    state.snowIntensity = 1.0f;
}

inline float ChristmasPinkAmount(float hour) {
    hour = NormalizeHour(hour);
    const float morning = SmoothStep(5.0f, 7.0f, hour) *
        (1.0f - SmoothStep(8.0f, 10.0f, hour));
    const float sunset = SmoothStep(16.0f, 18.0f, hour) *
        (1.0f - SmoothStep(19.0f, 21.0f, hour));
    return std::max(morning, sunset);
}

inline void ApplyChristmasPink(StorylandSkyState& state, float hour) {
    const float amount = ChristmasPinkAmount(hour) *
        (1.0f - std::clamp(state.christmasGreyAmount, 0.0f, 1.0f));
    if (amount == 0.0f) return;
    state.zenith = Blend(state.zenith, {0.53f, 0.36f, 0.64f, 1.0f}, amount * 0.30f);
    state.upper = Blend(state.upper, {0.87f, 0.55f, 0.76f, 1.0f}, amount * 0.48f);
    state.horizon = Blend(state.horizon, {1.0f, 0.64f, 0.77f, 1.0f}, amount * 0.64f);
    state.lower = Blend(state.lower, {0.79f, 0.52f, 0.67f, 1.0f}, amount * 0.35f);
    state.fog = Blend(state.fog, {0.86f, 0.66f, 0.76f, 1.0f}, amount * 0.32f);
    state.cloud = Blend(state.cloud, {0.92f, 0.67f, 0.82f, 1.0f}, amount * 0.42f);
    state.sunCore = Blend(state.sunCore, {1.0f, 0.82f, 0.89f, 1.0f}, amount * 0.35f);
    state.sunCorona = Blend(state.sunCorona, {1.0f, 0.58f, 0.73f, 1.0f}, amount * 0.55f);
}

} // namespace StorylandSeasonalSky
