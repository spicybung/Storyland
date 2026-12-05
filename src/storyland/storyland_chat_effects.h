#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

enum class StorylandChatColor {
    Default, Yellow, White, Orange, Pink, Red, Blue, Cyan, Green, Purple
};

enum class StorylandChatColorEffect {
    None, Rainbow, Flash1, Flash2, Flash3, Glow1, Glow2, Glow3
};

enum class StorylandChatMotion {
    None, Wave1, Wave2, Shake, Scroll, Slide
};

struct StorylandChatEffects {
    StorylandChatColor color = StorylandChatColor::Default;
    StorylandChatColorEffect colorEffect = StorylandChatColorEffect::None;
    StorylandChatMotion motion = StorylandChatMotion::None;
    std::string body;
};

inline bool storylandChatPrefixSpace(char character) {
    return character == ' ' || character == '\t';
}

inline StorylandChatEffects storylandParseChatEffects(std::string_view text) {
    StorylandChatEffects result;
    if (text.empty()) return result;
    size_t cursor = 0u;
    bool recognized = false;
    while (cursor < text.size()) {
        size_t beginning = cursor;
        while (beginning < text.size() && storylandChatPrefixSpace(text[beginning])) ++beginning;
        const size_t colon = text.find(':', beginning);
        if (colon == std::string_view::npos || colon - beginning > 16u) break;
        size_t end = colon;
        while (end > beginning && storylandChatPrefixSpace(text[end - 1u])) --end;
        std::string prefix(text.substr(beginning, end - beginning));
        for (char& character : prefix)
            if (character >= 'A' && character <= 'Z') character = char(character - 'A' + 'a');

        if (prefix == "yellow") result.color = StorylandChatColor::Yellow;
        else if (prefix == "white") result.color = StorylandChatColor::White;
        else if (prefix == "orange") result.color = StorylandChatColor::Orange;
        else if (prefix == "pink") result.color = StorylandChatColor::Pink;
        else if (prefix == "red") result.color = StorylandChatColor::Red;
        else if (prefix == "blue") result.color = StorylandChatColor::Blue;
        else if (prefix == "cyan") result.color = StorylandChatColor::Cyan;
        else if (prefix == "green") result.color = StorylandChatColor::Green;
        else if (prefix == "purple") result.color = StorylandChatColor::Purple;
        else if (prefix == "glow" || prefix == "rainbow") result.colorEffect = StorylandChatColorEffect::Rainbow;
        else if (prefix == "flash" || prefix == "flash1") result.colorEffect = StorylandChatColorEffect::Flash1;
        else if (prefix == "flash2") result.colorEffect = StorylandChatColorEffect::Flash2;
        else if (prefix == "flash3") result.colorEffect = StorylandChatColorEffect::Flash3;
        else if (prefix == "glow1") result.colorEffect = StorylandChatColorEffect::Glow1;
        else if (prefix == "glow2") result.colorEffect = StorylandChatColorEffect::Glow2;
        else if (prefix == "glow3") result.colorEffect = StorylandChatColorEffect::Glow3;
        else if (prefix == "wave" || prefix == "wave1") result.motion = StorylandChatMotion::Wave1;
        else if (prefix == "wave2") result.motion = StorylandChatMotion::Wave2;
        else if (prefix == "shake") result.motion = StorylandChatMotion::Shake;
        else if (prefix == "scroll") result.motion = StorylandChatMotion::Scroll;
        else if (prefix == "slide") result.motion = StorylandChatMotion::Slide;
        else break;
        recognized = true;
        cursor = colon + 1u;
    }
    if (recognized) {
        while (cursor < text.size() && storylandChatPrefixSpace(text[cursor])) ++cursor;
    }
    if (!recognized || cursor == text.size()) {
        result = {};
        result.body.assign(text.data(), text.size());
    } else {
        result.body.assign(text.data() + cursor, text.size() - cursor);
    }
    return result;
}

inline std::string storylandChatMessageBody(std::string_view text) {
    return storylandParseChatEffects(text).body;
}

struct StorylandChatRgb {
    uint8_t red = 255u;
    uint8_t green = 255u;
    uint8_t blue = 255u;
};

inline StorylandChatRgb storylandChatSolidColor(StorylandChatColor color,
    StorylandChatRgb fallback = {}) {
    switch (color) {
        case StorylandChatColor::Yellow: return {255, 255, 0};
        case StorylandChatColor::White: return {255, 255, 255};
        case StorylandChatColor::Orange: return {255, 165, 0};
        case StorylandChatColor::Pink: return {255, 105, 180};
        case StorylandChatColor::Red: return {255, 0, 0};
        case StorylandChatColor::Blue: return {60, 120, 255};
        case StorylandChatColor::Cyan: return {0, 255, 255};
        case StorylandChatColor::Green: return {0, 255, 0};
        case StorylandChatColor::Purple: return {210, 80, 255};
        default: return fallback;
    }
}

inline StorylandChatRgb storylandChatMixColor(StorylandChatRgb first,
    StorylandChatRgb second, float amount) {
    amount = std::clamp(amount, 0.0f, 1.0f);
    const auto mix = [amount](uint8_t a, uint8_t b) {
        return uint8_t(std::lround(float(a) + (float(b) - float(a)) * amount));
    };
    return {mix(first.red, second.red), mix(first.green, second.green), mix(first.blue, second.blue)};
}

inline double storylandChatEffectTime(double elapsed) {
    return std::isfinite(elapsed) && elapsed > 0.0 ? elapsed : 0.0;
}

inline StorylandChatRgb storylandChatAnimatedColor(const StorylandChatEffects& effects,
    double elapsed, StorylandChatRgb fallback = {}) {
    const double time = storylandChatEffectTime(elapsed);
    const StorylandChatRgb base = storylandChatSolidColor(effects.color, fallback);
    const bool explicitColor = effects.color != StorylandChatColor::Default;
    const auto flash = [&](StorylandChatRgb first, StorylandChatRgb second) {
        if (explicitColor) {
            if (base.red == second.red && base.green == second.green && base.blue == second.blue)
                second = first;
            first = base;
        }
        return std::fmod(time, 0.8) < 0.4 ? first : second;
    };
    const auto gradient = [&](std::array<StorylandChatRgb, 4> colors) {
        if (explicitColor) colors[0] = base;
        const double phase = std::fmod(time, 4.0);
        const size_t segment = size_t(phase);
        return storylandChatMixColor(colors[segment], colors[(segment + 1u) % colors.size()],
            float(phase - double(segment)));
    };
    switch (effects.colorEffect) {
        case StorylandChatColorEffect::Flash1: return flash({255, 0, 0}, {255, 255, 0});
        case StorylandChatColorEffect::Flash2: return flash({0, 255, 255}, {0, 0, 255});
        case StorylandChatColorEffect::Flash3: return flash({128, 255, 128}, {0, 128, 0});
        case StorylandChatColorEffect::Glow1:
            return gradient({{{255, 0, 0}, {255, 255, 0}, {0, 255, 0}, {0, 255, 255}}});
        case StorylandChatColorEffect::Glow2:
            return gradient({{{255, 0, 0}, {255, 0, 255}, {0, 0, 255}, {255, 0, 0}}});
        case StorylandChatColorEffect::Glow3:
            return gradient({{{255, 255, 255}, {0, 255, 0}, {255, 255, 255}, {0, 255, 255}}});
        case StorylandChatColorEffect::Rainbow: {
            const std::array<StorylandChatRgb, 6> colors{{
                {255, 0, 0}, {255, 255, 0}, {0, 255, 0},
                {0, 255, 255}, {0, 0, 255}, {255, 0, 255}
            }};
            double offset = 0.0;
            if (explicitColor) {
                const float maximum = float(std::max({base.red, base.green, base.blue}));
                const float minimum = float(std::min({base.red, base.green, base.blue}));
                const float range = maximum - minimum;
                if (range > 0.0f) {
                    if (maximum == base.red) offset = (float(base.green) - base.blue) / range;
                    else if (maximum == base.green) offset = 2.0 + (float(base.blue) - base.red) / range;
                    else offset = 4.0 + (float(base.red) - base.green) / range;
                    if (offset < 0.0) offset += 6.0;
                }
            }
            const double phase = std::fmod(std::fmod(time, 4.0) * 1.5 + offset, 6.0);
            const size_t segment = size_t(phase);
            return storylandChatMixColor(colors[segment], colors[(segment + 1u) % colors.size()],
                float(phase - double(segment)));
        }
        default: return base;
    }
}

struct StorylandChatGlyphOffset {
    float x = 0.0f;
    float y = 0.0f;
};

inline StorylandChatGlyphOffset storylandChatGlyphMotion(StorylandChatMotion motion,
    size_t characterIndex, double elapsed, float scale = 1.0f) {
    const float time = float(std::fmod(storylandChatEffectTime(elapsed), 100.0));
    const float index = float(characterIndex);
    if (motion == StorylandChatMotion::Wave1)
        return {0.0f, std::sin(index * 0.6f + time * 6.0f) * 4.5f * scale};
    if (motion == StorylandChatMotion::Wave2)
        return {std::sin(index * 0.55f + time * 4.8f) * 3.5f * scale,
            std::sin(index * 0.7f + time * 6.0f) * 4.5f * scale};
    if (motion == StorylandChatMotion::Shake) {
        const float amplitude = std::max(0.0f, 7.0f - float(storylandChatEffectTime(elapsed)) * 1.75f) * scale;
        return {0.0f, std::sin(index * 1.2f + time * 30.0f) * amplitude};
    }
    return {};
}

inline size_t storylandChatNextCharacter(std::string_view text, size_t beginning) {
    if (beginning >= text.size()) return text.size();
    const uint8_t first = uint8_t(text[beginning]);
    size_t length = first < 0x80u ? 1u : first >= 0xC2u && first <= 0xDFu ? 2u :
        first >= 0xE0u && first <= 0xEFu ? 3u : first >= 0xF0u && first <= 0xF4u ? 4u : 1u;
    if (length > text.size() - beginning) return beginning + 1u;
    for (size_t index = 1u; index < length; ++index)
        if ((uint8_t(text[beginning + index]) & 0xC0u) != 0x80u) return beginning + 1u;
    return beginning + length;
}

inline size_t storylandChatCharacterCount(std::string_view text) {
    size_t count = 0u;
    for (size_t cursor = 0u; cursor < text.size(); ++count)
        cursor = storylandChatNextCharacter(text, cursor);
    return count;
}

inline std::string storylandChatTruncateBody(std::string_view text, size_t maximumCharacters = 180u) {
    size_t cursor = 0u;
    size_t count = 0u;
    while (cursor < text.size() && count < maximumCharacters) {
        cursor = storylandChatNextCharacter(text, cursor);
        ++count;
    }
    std::string body(text.substr(0u, cursor));
    if (cursor < text.size()) body += "...";
    return body;
}
