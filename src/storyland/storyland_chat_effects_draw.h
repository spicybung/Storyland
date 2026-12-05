#pragma once

#include "src/storyland/storyland_chat_effects.h"
#include "imgui.h"
#include <cfloat>
#include <vector>

struct StorylandChatGlyph {
    size_t beginning = 0u;
    size_t end = 0u;
    size_t character = 0u;
    ImVec2 position{};
};

struct StorylandChatTextLayout {
    std::vector<StorylandChatGlyph> glyphs;
    ImVec2 size{};
    float contentWidth = 0.0f;
};

inline StorylandChatTextLayout storylandLayoutChatEffectText(ImFont* font, float fontSize,
    const std::string& text, StorylandChatMotion motion, float maximumWidth, float scale = 1.0f) {
    StorylandChatTextLayout layout;
    if (!font || text.empty() || !std::isfinite(fontSize) || fontSize <= 0.0f ||
        font->FontSize <= 0.0f || !std::isfinite(maximumWidth) || maximumWidth <= 0.0f) return layout;
    if (!std::isfinite(scale) || scale <= 0.0f) scale = 1.0f;
    const float paddingX = motion == StorylandChatMotion::Wave2 ? 5.0f * scale : 0.0f;
    const float paddingY = motion == StorylandChatMotion::Wave1 || motion == StorylandChatMotion::Wave2
        ? 6.0f * scale : motion == StorylandChatMotion::Shake ? 8.0f * scale : 0.0f;
    const float wrapWidth = std::max(1.0f, maximumWidth - paddingX * 2.0f);
    const bool scrolling = motion == StorylandChatMotion::Scroll;
    size_t cursor = 0u;
    size_t character = 0u;
    size_t lines = 0u;
    while (cursor < text.size()) {
        const size_t newline = text.find_first_of("\r\n", cursor);
        const size_t paragraphEnd = newline == std::string::npos ? text.size() : newline;
        size_t lineEnd = paragraphEnd;
        if (!scrolling && cursor < paragraphEnd) {
            const char* end = font->CalcWordWrapPositionA(fontSize / font->FontSize,
                text.data() + cursor, text.data() + paragraphEnd, wrapWidth);
            lineEnd = size_t(end - text.data());
            if (lineEnd <= cursor) lineEnd = storylandChatNextCharacter(text, cursor);
            while (lineEnd < paragraphEnd && (uint8_t(text[lineEnd]) & 0xC0u) == 0x80u) ++lineEnd;
        }
        float x = 0.0f;
        while (cursor < lineEnd) {
            const size_t end = storylandChatNextCharacter(text, cursor);
            layout.glyphs.push_back({cursor, end, character++,
                {paddingX + x, paddingY + float(lines) * fontSize}});
            x += font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f,
                text.data() + cursor, text.data() + end).x;
            cursor = end;
        }
        layout.contentWidth = std::max(layout.contentWidth, x);
        ++lines;
        if (cursor == paragraphEnd && newline != std::string::npos) {
            const char separator = text[cursor++];
            if (separator == '\r' && cursor < text.size() && text[cursor] == '\n') ++cursor;
            ++character;
        } else {
            while (cursor < paragraphEnd && storylandChatPrefixSpace(text[cursor])) {
                ++cursor;
                ++character;
            }
        }
    }
    layout.size = {layout.contentWidth + paddingX * 2.0f, float(lines) * fontSize + paddingY * 2.0f};
    if (scrolling)
        layout.size.x = std::min(maximumWidth, std::max(layout.contentWidth, 150.0f * scale));
    return layout;
}

inline void storylandDrawChatEffectText(ImDrawList* draw, ImFont* font, float fontSize,
    ImVec2 position, const std::string& text, const StorylandChatEffects& effects,
    const StorylandChatTextLayout& layout, double elapsed, double lifetime,
    ImU32 defaultColor, float scale = 1.0f) {
    if (!draw || !font || text.empty() || layout.glyphs.empty() ||
        !std::isfinite(fontSize) || fontSize <= 0.0f) return;
    if (!std::isfinite(scale) || scale <= 0.0f) scale = 1.0f;
    elapsed = storylandChatEffectTime(elapsed);
    if (!std::isfinite(lifetime) || lifetime <= 0.0) lifetime = 6.0;
    const int alpha = int((defaultColor >> IM_COL32_A_SHIFT) & 255u);
    const StorylandChatRgb fallback{
        uint8_t((defaultColor >> IM_COL32_R_SHIFT) & 255u),
        uint8_t((defaultColor >> IM_COL32_G_SHIFT) & 255u),
        uint8_t((defaultColor >> IM_COL32_B_SHIFT) & 255u)
    };
    const auto color = storylandChatAnimatedColor(effects, elapsed, fallback);
    const ImU32 foreground = IM_COL32(color.red, color.green, color.blue, alpha);
    const ImU32 shadow = IM_COL32(0, 0, 0, alpha);
    float shiftX = 0.0f;
    float shiftY = 0.0f;
    const bool clipped = effects.motion == StorylandChatMotion::Scroll || effects.motion == StorylandChatMotion::Slide;
    if (clipped) {
        draw->PushClipRect(position,
            {position.x + layout.size.x, position.y + layout.size.y + scale}, true);
        if (effects.motion == StorylandChatMotion::Scroll) {
            const float progress = float(std::clamp(elapsed / lifetime, 0.0, 1.0));
            shiftX = layout.size.x - progress * (layout.size.x + layout.contentWidth);
        } else {
            const double transition = std::min(0.6, lifetime * 0.2);
            if (elapsed < transition)
                shiftY = -layout.size.y * float(1.0 - elapsed / transition);
            else if (elapsed > lifetime - transition)
                shiftY = layout.size.y * float(std::clamp((elapsed - lifetime + transition) / transition, 0.0, 1.0));
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        const float shadowOffset = pass == 0 ? scale : 0.0f;
        for (const StorylandChatGlyph& glyph : layout.glyphs) {
            if (glyph.beginning >= text.size() || glyph.end > text.size() || glyph.end <= glyph.beginning) continue;
            const auto motion = storylandChatGlyphMotion(effects.motion, glyph.character, elapsed, scale);
            draw->AddText(font, fontSize,
                {position.x + glyph.position.x + shiftX + motion.x + shadowOffset,
                 position.y + glyph.position.y + shiftY + motion.y + shadowOffset},
                pass == 0 ? shadow : foreground, text.data() + glyph.beginning, text.data() + glyph.end);
        }
    }
    if (clipped) draw->PopClipRect();
}
