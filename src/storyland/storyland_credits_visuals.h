#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

struct StorylandCreditsPcmView {
    const uint8_t* bytes = nullptr;
    size_t byteCount = 0;
    uint32_t sampleRate = 0;
    uint16_t channels = 0;
    uint16_t bitsPerSample = 0;
};

inline constexpr double storylandCreditsNameMilliseconds = 5400.0;
inline constexpr double storylandCreditsFinaleMilliseconds = 8000.0;

struct StorylandCreditsTimeline {
    size_t creditIndex = 0;
    float seconds = 0;
    double sequenceMilliseconds = 0;
    bool finale = false;
};

inline StorylandCreditsTimeline storylandCreditsTimeline(double elapsedMilliseconds, size_t namedCredits) {
    StorylandCreditsTimeline result;
    if (!std::isfinite(elapsedMilliseconds) || elapsedMilliseconds < 0 || namedCredits == 0) return result;
    const double namesDuration = double(namedCredits) * storylandCreditsNameMilliseconds;
    const double sequenceDuration = namesDuration + storylandCreditsFinaleMilliseconds;
    result.sequenceMilliseconds = std::fmod(elapsedMilliseconds, sequenceDuration);
    result.finale = result.sequenceMilliseconds >= namesDuration;
    result.creditIndex = result.finale ? namedCredits :
        size_t(result.sequenceMilliseconds / storylandCreditsNameMilliseconds);
    result.seconds = float((result.sequenceMilliseconds -
        double(result.creditIndex) * storylandCreditsNameMilliseconds) * .001);
    return result;
}

inline float storylandCreditsMusicPulse(const StorylandCreditsPcmView& audio,
    uint32_t playbackMilliseconds, bool loop = true) {
    if (!audio.bytes || audio.sampleRate < 8000 || audio.sampleRate > 192000 ||
        (audio.channels != 1 && audio.channels != 2) ||
        (audio.bitsPerSample != 8 && audio.bitsPerSample != 16)) return 0;
    const size_t sampleBytes = audio.bitsPerSample / 8;
    const size_t frameBytes = sampleBytes * audio.channels;
    const size_t frameCount = audio.byteCount / frameBytes;
    if (!frameCount) return 0;
    const uint64_t playbackFrame = uint64_t(playbackMilliseconds) * audio.sampleRate / 1000;
    if (!loop && playbackFrame >= frameCount) return 0;

    const size_t step = std::max<size_t>(1, (audio.sampleRate + 23999u) / 24000u);
    const size_t windowFrames = size_t(audio.sampleRate) * 22 / 100;
    const size_t contextFrames = size_t(audio.sampleRate) * 18 / 100;
    const size_t recentFrames = size_t(audio.sampleRate) * 35 / 1000;
    const double filter = 1.0 - std::exp(-6.283185307179586 * 180.0 *
        double(step) / double(audio.sampleRate));
    std::array<double, 2> bass{};
    double recentBassEnergy = 0, contextBassEnergy = 0, recentFullEnergy = 0;
    size_t recentSamples = 0, contextSamples = 0;
    for (size_t behind = windowFrames; behind; behind -= std::min(step, behind)) {
        const bool available = playbackFrame >= behind;
        const size_t frame = available ? size_t((playbackFrame - behind) % frameCount) : 0;
        for (size_t channel = 0; channel < audio.channels; ++channel) {
            double sample = 0;
            if (available) {
                const size_t offset = frame * frameBytes + channel * sampleBytes;
                if (audio.bitsPerSample == 8) sample = (int(audio.bytes[offset]) - 128) / 128.0;
                else {
                    const unsigned raw = unsigned(audio.bytes[offset]) |
                        (unsigned(audio.bytes[offset + 1]) << 8);
                    sample = (raw < 32768u ? int(raw) : int(raw) - 65536) / 32768.0;
                }
            }
            bass[channel] += filter * (sample - bass[channel]);
            if (behind <= recentFrames) {
                recentBassEnergy += bass[channel] * bass[channel];
                recentFullEnergy += sample * sample;
                ++recentSamples;
            } else if (behind <= contextFrames) {
                contextBassEnergy += bass[channel] * bass[channel];
                ++contextSamples;
            }
        }
    }
    if (!recentSamples || !contextSamples) return 0;
    const double recent = std::sqrt(recentBassEnergy / double(recentSamples));
    const double context = std::sqrt(contextBassEnergy / double(contextSamples));
    const double full = std::sqrt(recentFullEnergy / double(recentSamples));
    const double level = std::clamp((recent - .003) * 9.0, 0.0, 1.0);
    const double accent = std::clamp((recent - context * .80) / (context + .025), 0.0, 1.0);
    const double audible = std::clamp((full - .0015) * 12.0, 0.0, 1.0);
    return float(std::clamp((level * .40 + accent * .60) * audible, 0.0, 1.0));
}

inline float storylandCreditsOpacity(float creditSeconds) {
    if (!std::isfinite(creditSeconds) || creditSeconds < 0) return 0;
    const auto smooth = [](float value) {
        value = std::clamp(value, 0.0f, 1.0f);
        return value * value * (3.0f - 2.0f * value);
    };
    return smooth(creditSeconds / .55f) * (1.0f - smooth((creditSeconds - 3.05f) / 1.10f));
}

inline float storylandCreditsFinaleOpacity(float seconds) {
    if (!std::isfinite(seconds) || seconds < 0) return 0;
    const auto smooth = [](float value) {
        value = std::clamp(value, 0.0f, 1.0f);
        return value * value * (3.0f - 2.0f * value);
    };
    return smooth(seconds / .60f) * (1.0f - smooth((seconds - 6.75f) / 1.0f));
}

enum class StorylandCreditsShape { Circles, Hearts, Stars };

inline bool storylandCreditsShapeContains(StorylandCreditsShape shape, float x, float y, float radius) {
    if (radius <= 0) return false;
    if (shape == StorylandCreditsShape::Circles) return x * x + y * y <= radius * radius;
    x /= radius;
    y /= radius;
    if (shape == StorylandCreditsShape::Hearts) {
        y = -y;
        const float base = x * x + y * y - 1.0f;
        return base * base * base - x * x * y * y * y <= 0.0f;
    }
    if (x * x + y * y > 1.0f) return false;
    constexpr std::array<std::array<float, 2>, 10> vertices{{
        {{0.0f, -1.0f}}, {{.264503f, -.364058f}}, {{.951057f, -.309017f}},
        {{.427975f, .139058f}}, {{.587785f, .809017f}}, {{0.0f, .45f}},
        {{-.587785f, .809017f}}, {{-.427975f, .139058f}},
        {{-.951057f, -.309017f}}, {{-.264503f, -.364058f}}
    }};
    bool inside = false;
    size_t previous = vertices.size() - 1;
    for (size_t index = 0; index < vertices.size(); ++index) {
        const auto& a = vertices[index];
        const auto& b = vertices[previous];
        if ((a[1] > y) != (b[1] > y) &&
            x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0])
            inside = !inside;
        previous = index;
    }
    return inside;
}

template<class DrawRect>
void storylandDrawCreditsBeatShapes(float centerX, float centerY, float radius,
    int pixelSize, float creditSeconds, float beat, size_t creditIndex,
    StorylandCreditsShape shape, DrawRect&& drawRect) {
    if (!std::isfinite(centerX) || !std::isfinite(centerY) || !std::isfinite(radius) || radius <= 0)
        return;
    const float opacity = storylandCreditsOpacity(creditSeconds);
    if (opacity <= 0) return;
    pixelSize = std::clamp(pixelSize, 1, 128);
    const double coordinateMargin = 350.0 * pixelSize;
    const double minimumCoordinate = double(std::numeric_limits<int>::min()) + coordinateMargin;
    const double maximumCoordinate = double(std::numeric_limits<int>::max()) - coordinateMargin;
    if (double(centerX) < minimumCoordinate || double(centerX) > maximumCoordinate ||
        double(centerY) < minimumCoordinate || double(centerY) > maximumCoordinate) return;
    beat = std::isfinite(beat) ? std::clamp(beat, 0.0f, 1.0f) : 0.0f;
    const float departure = std::clamp((creditSeconds - 3.05f) / 1.10f, 0.0f, 1.0f);
    const float arrival = std::clamp(creditSeconds / .55f, 0.0f, 1.0f);
    const float expansion = .84f + .34f * beat + .06f * departure - .06f * (1.0f - arrival);
    const int originX = int(std::round(centerX / pixelSize)) * pixelSize;
    const int originY = int(std::round(centerY / pixelSize)) * pixelSize;
    const bool hearts = shape == StorylandCreditsShape::Hearts;
    constexpr std::array<std::array<int, 3>, 6> palette{{
        {{232, 56, 136}}, {{40, 176, 216}}, {{144, 80, 232}},
        {{224, 160, 48}}, {{64, 192, 144}}, {{176, 80, 208}}
    }};
    constexpr std::array<std::array<int, 3>, 5> rubyPalette{{
        {{192, 8, 32}}, {{248, 24, 56}}, {{224, 8, 24}},
        {{248, 64, 96}}, {{208, 16, 48}}
    }};
    constexpr std::array<float, 5> nestedRadii{{1.0f, .80f, .60f, .40f, .20f}};
    constexpr std::array<int, 3> background{{8, 8, 24}};
    const float outerRadius = std::min(radius * expansion / float(pixelSize), 128.0f);
    if (outerRadius < 3.0f) return;
    const float colorPhase = creditSeconds * .65f + beat * .75f;
    const size_t colorStep = size_t(colorPhase);
    const float colorBlend = colorPhase - float(colorStep);
    for (size_t layer = 0; layer < nestedRadii.size(); ++layer) {
        const float gridRadius = outerRadius * nestedRadii[layer];
        if (gridRadius < 2.5f) break;
        const float innerRadius = std::max(1.0f, gridRadius - 1.0f);
        const int extent = int(std::ceil(gridRadius * (hearts ? 1.35f : 1.0f))) + 1;
        const auto& firstColor = hearts ? rubyPalette[(colorStep + layer) % rubyPalette.size()] :
            palette[(creditIndex + colorStep + layer) % palette.size()];
        const auto& nextColor = hearts ? rubyPalette[(colorStep + layer + 1) % rubyPalette.size()] :
            palette[(creditIndex + colorStep + layer + 1) % palette.size()];
        const float strength = opacity * (.36f + .56f * beat) * (1.0f - .045f * float(layer));
        std::array<uint8_t, 3> rgb{};
        for (size_t channel = 0; channel < rgb.size(); ++channel) {
            const float colour = float(firstColor[channel]) +
                float(nextColor[channel] - firstColor[channel]) * colorBlend;
            const int value = std::clamp(int(std::round(background[channel] +
                (colour - background[channel]) * strength)), 0, 255);
            const int shift = channel == 1 ? 2 : 3;
            rgb[channel] = uint8_t((value >> shift) << shift);
        }
        const auto contains = [shape](float x, float y, float size) {
            return storylandCreditsShapeContains(shape, x, y, size);
        };
        for (int y = -extent; y <= extent; ++y) {
            int runStart = -extent;
            bool running = false;
            for (int x = -extent; x <= extent + 1; ++x) {
                const bool inside = x <= extent && contains(float(x), float(y), gridRadius);
                const bool interior = shape != StorylandCreditsShape::Circles ?
                    contains(float(x - 1), float(y), gridRadius) &&
                    contains(float(x + 1), float(y), gridRadius) &&
                    contains(float(x), float(y - 1), gridRadius) &&
                    contains(float(x), float(y + 1), gridRadius) :
                    contains(float(x), float(y), innerRadius);
                const bool outline = inside && !interior;
                if (outline && !running) { runStart = x; running = true; }
                if (!outline && running) {
                    drawRect(originX + runStart * pixelSize, originY + y * pixelSize,
                        (x - runStart) * pixelSize, pixelSize, rgb[0], rgb[1], rgb[2]);
                    running = false;
                }
            }
        }
    }
}

enum class StorylandCreditsFireworkStyle {
    Orange, Yellow, Green, Blue, Purple, Pink, Red, Rainbow, Sparkly
};

inline uint32_t storylandCreditsParticleSeed(uint32_t value) {
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    return value ^ (value >> 16);
}

inline StorylandCreditsFireworkStyle storylandCreditsFireworkStyleFor(
    size_t creditIndex, unsigned burst, StorylandCreditsShape shape) {
    if (shape == StorylandCreditsShape::Stars) return burst % 2 == 0 ? StorylandCreditsFireworkStyle::Yellow :
        StorylandCreditsFireworkStyle::Sparkly;
    return static_cast<StorylandCreditsFireworkStyle>(((creditIndex % 3) * 3 + burst) % 9);
}

inline std::array<int, 3> storylandCreditsFireworkColor(
    StorylandCreditsFireworkStyle style, unsigned particle, unsigned shimmer) {
    constexpr std::array<std::array<int, 3>, 7> palette{{
        {{255, 128, 24}}, {{255, 224, 48}}, {{72, 255, 112}}, {{64, 144, 255}},
        {{168, 80, 255}}, {{255, 80, 176}}, {{255, 56, 64}}
    }};
    if (style == StorylandCreditsFireworkStyle::Rainbow)
        return palette[(particle + shimmer) % palette.size()];
    if (style == StorylandCreditsFireworkStyle::Sparkly) {
        if ((particle + shimmer) % 4 == 0) return {{255, 252, 240}};
        auto color = palette[particle % palette.size()];
        for (int& channel : color) channel = (channel + 255) / 2;
        return color;
    }
    return palette[size_t(style) % palette.size()];
}

inline std::array<uint8_t, 3> storylandCreditsPixelColor(
    const std::array<int, 3>& color, float opacity) {
    constexpr std::array<int, 3> background{{8, 8, 24}};
    opacity = std::isfinite(opacity) ? std::clamp(opacity, 0.0f, 1.0f) : 0.0f;
    std::array<uint8_t, 3> result{};
    for (size_t channel = 0; channel < result.size(); ++channel) {
        const int value = std::clamp(int(std::round(background[channel] +
            (color[channel] - background[channel]) * opacity)), 0, 255);
        const int shift = channel == 1 ? 2 : 3;
        result[channel] = uint8_t((value >> shift) << shift);
    }
    return result;
}

template<class DrawRect>
void storylandDrawCreditsPixelShape(StorylandCreditsShape shape, float centerX, float centerY,
    float radius, int pixelSize, bool hollow, const std::array<uint8_t, 3>& color, DrawRect&& drawRect) {
    if (!std::isfinite(centerX) || !std::isfinite(centerY) || !std::isfinite(radius) ||
        std::abs(centerX) > 10000000.0f || std::abs(centerY) > 10000000.0f || radius <= 0) return;
    pixelSize = std::clamp(pixelSize, 1, 128);
    const int originX = int(std::round(centerX / pixelSize)) * pixelSize;
    const int originY = int(std::round(centerY / pixelSize)) * pixelSize;
    const float gridRadius = std::clamp(radius / pixelSize, 2.0f, 128.0f);
    const int extent = int(std::ceil(gridRadius * (shape == StorylandCreditsShape::Hearts ? 1.35f : 1.0f))) + 1;
    const auto contains = [shape, gridRadius](int x, int y) {
        return storylandCreditsShapeContains(shape, float(x), float(y), gridRadius);
    };
    for (int y = -extent; y <= extent; ++y) {
        int runStart = -extent;
        bool running = false;
        for (int x = -extent; x <= extent + 1; ++x) {
            const bool inside = x <= extent && contains(x, y);
            const bool interior = hollow && contains(x - 1, y) && contains(x + 1, y) &&
                contains(x, y - 1) && contains(x, y + 1);
            const bool drawn = inside && !interior;
            if (drawn && !running) { runStart = x; running = true; }
            if (!drawn && running) {
                drawRect(originX + runStart * pixelSize, originY + y * pixelSize,
                    (x - runStart) * pixelSize, pixelSize, color[0], color[1], color[2]);
                running = false;
            }
        }
    }
}

template<class DrawRect>
void storylandDrawCreditsFireworks(float left, float top, float width, float height,
    float creditSeconds, size_t creditIndex, StorylandCreditsShape shape, DrawRect&& drawRect,
    bool finale = false) {
    if (!std::isfinite(left) || !std::isfinite(top) || !std::isfinite(width) ||
        !std::isfinite(height) || !std::isfinite(creditSeconds) || width <= 0 || height <= 0 ||
        std::abs(left) > 1000000 || std::abs(top) > 1000000 ||
        width > 1000000 || height > 1000000 ||
        creditSeconds < (finale ? .20f : 2.20f) || creditSeconds >= (finale ? 7.0f : 5.44f)) return;
    if (finale) shape = StorylandCreditsShape::Circles;
    const float scale = std::min(width / 480.0f, height / 270.0f) * (finale ? 1.30f : 1.0f);
    const int pixelSize = std::clamp(int(std::round(scale)), 1, 128);
    const auto pixel = [&](float x, float y, int size, const std::array<uint8_t, 3>& color) {
        const int px = int(std::round(x / pixelSize)) * pixelSize;
        const int py = int(std::round(y / pixelSize)) * pixelSize;
        drawRect(px - size / 2, py - size / 2, size, size, color[0], color[1], color[2]);
    };
    constexpr float fullCircle = 6.283185307f;
    constexpr std::array<std::array<float, 3>, 12> finaleBursts{{
        {{.90f, .16f, .28f}}, {{1.15f, .50f, .38f}}, {{1.40f, .84f, .28f}},
        {{1.85f, .28f, .48f}}, {{2.10f, .72f, .48f}}, {{2.35f, .50f, .22f}},
        {{2.90f, .14f, .58f}}, {{3.15f, .86f, .58f}}, {{3.40f, .50f, .36f}},
        {{4.10f, .30f, .26f}}, {{4.40f, .70f, .26f}}, {{4.70f, .50f, .48f}}
    }};
    const unsigned burstCount = finale ? unsigned(finaleBursts.size()) : 3;
    const float burstDuration = finale ? 2.30f : 2.10f;
    for (unsigned burst = 0; burst < burstCount; ++burst) {
        const float launchTime = finale ? finaleBursts[burst][0] : 2.84f + float(burst) * .25f;
        const float burstTime = creditSeconds - launchTime;
        if (burstTime < -.64f || burstTime >= burstDuration) continue;
        const auto style = finale ? (burst < 9 ? static_cast<StorylandCreditsFireworkStyle>(burst) :
            burst % 2 == 0 ? StorylandCreditsFireworkStyle::Sparkly : StorylandCreditsFireworkStyle::Rainbow) :
            storylandCreditsFireworkStyleFor(creditIndex, burst, shape);
        const float originX = left + width * (finale ? finaleBursts[burst][1] : .30f + float(burst) * .19f);
        const float originY = top + height * (finale ? finaleBursts[burst][2] : .35f + float(burst % 2) * .11f);
        if (burstTime < 0) {
            const float ascent = std::clamp((burstTime + .64f) / .46f, 0.0f, 1.0f);
            const float rocketY = top + height * .82f +
                (originY - top - height * .82f) * ascent * ascent;
            const float charge = std::clamp((burstTime + .18f) / .18f, 0.0f, 1.0f);
            const auto launchStyle = shape == StorylandCreditsShape::Hearts ?
                (burst % 2 == 0 ? StorylandCreditsFireworkStyle::Red : StorylandCreditsFireworkStyle::Pink) : style;
            const auto color = storylandCreditsFireworkColor(launchStyle, burst, unsigned(creditSeconds * 10));
            if (ascent < 1.0f) {
                for (unsigned tail = 0; tail < 6; ++tail) {
                    const auto tailColor = storylandCreditsPixelColor(color, .65f - float(tail) * .09f);
                    pixel(originX, rocketY + (10.0f + float(tail) * 4.0f) * scale,
                        pixelSize * (tail < 2 ? 2 : 1), tailColor);
                }
            }
            const bool ordinary = shape == StorylandCreditsShape::Circles;
            const float rocketRadius = ordinary ? 2.5f + charge * 2.0f : 8.0f + charge * 5.0f;
            const float coreRadius = ordinary ? 1.0f + charge : 2.5f + charge * 2.0f;
            storylandDrawCreditsPixelShape(shape, originX, rocketY, rocketRadius * scale,
                pixelSize, false, storylandCreditsPixelColor(color, .75f + .25f * charge), drawRect);
            storylandDrawCreditsPixelShape(shape, originX, rocketY, coreRadius * scale,
                pixelSize, false, storylandCreditsPixelColor({{255, 252, 240}}, .75f + .25f * charge), drawRect);
            continue;
        }

        const bool sparkling = style == StorylandCreditsFireworkStyle::Sparkly;
        const unsigned particleCount = finale ? (sparkling ? 128 : 96) : sparkling ? 96 : 64;
        const float fade = 1.0f - burstTime / burstDuration;
        const unsigned shimmer = unsigned(burstTime * (sparkling ? 24.0f : 16.0f));
        for (unsigned particleIndex = 0; particleIndex < particleCount; ++particleIndex) {
            const uint32_t seed = storylandCreditsParticleSeed((particleIndex + 1) * 0x9E3779B9u +
                uint32_t(creditIndex) * 131u + burst * 317u);
            const bool twinkle = ((seed >> 24) + shimmer) % (sparkling ? 3u : 9u) == 0;
            if (fade < float((seed >> 19) & 0xFFu) / 255.0f && !twinkle) continue;
            const float angle = fullCircle * (float(particleIndex) + float(seed & 0xFFu) / 1024.0f) /
                float(particleCount);
            const float speed = 31.0f + float((seed >> 16) % 49u);
            const float ring = particleIndex % 4 == 0 ? .70f : 1.0f;
            const float distance = speed * burstTime * ring * (1.0f - std::min(burstTime * .12f, .23f));
            const float x = originX + std::cos(angle) * distance * scale;
            const float y = originY + (std::sin(angle) * distance + 12.0f * burstTime * burstTime) * scale;
            const auto color = storylandCreditsFireworkColor(style, particleIndex, shimmer / 3);
            const float strength = fade * (.72f + float((seed >> 8) & 0xFFu) * .28f / 255.0f);
            const auto fadedColor = storylandCreditsPixelColor(color, strength);
            const int particleSize = pixelSize * (fade > .75f && particleIndex % 8 == 0 ? 3 : fade > .30f ? 2 : 1);
            pixel(x, y, particleSize, fadedColor);
            if (twinkle) {
                const auto gleam = storylandCreditsPixelColor({{255, 252, 240}},
                    std::min(1.0f, finale ? fade * 1.6f : fade + .35f));
                const int arm = pixelSize * (sparkling ? 3 : 1);
                const int px = int(std::round(x / pixelSize)) * pixelSize;
                const int py = int(std::round(y / pixelSize)) * pixelSize;
                drawRect(px - arm, py, arm * 2 + pixelSize, pixelSize, gleam[0], gleam[1], gleam[2]);
                drawRect(px, py - arm, pixelSize, arm * 2 + pixelSize, gleam[0], gleam[1], gleam[2]);
            }
        }
    }
}
