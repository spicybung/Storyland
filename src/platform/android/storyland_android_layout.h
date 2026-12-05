#pragma once
#include "imgui.h"
#include "src/storyland/storyland_renderware.h"
#include <algorithm>
#include <cmath>
#include <array>
#include <cctype>
#include <string>


enum class StorylandAndroidTheme { Default, Lcs, Vcs, Gta3, ViceCity, SanAndreas, Ctw, Manhunt };

inline StorylandAndroidTheme storylandAndroidThemeFromName(std::string name) {
    for(char& value:name)value=char(std::tolower(static_cast<unsigned char>(value)));
    const auto ends=[&](const char* extension) {
        const std::string suffix=extension;
        return name.size()>=suffix.size() && name.compare(name.size()-suffix.size(),suffix.size(),suffix)==0;
    };
    if(name.find("manhunt")!=std::string::npos || name.find("mh2")!=std::string::npos)return StorylandAndroidTheme::Manhunt;
    if(ends(".chk"))return StorylandAndroidTheme::Lcs;
    if(ends(".xtx") || ends(".scm"))return StorylandAndroidTheme::Vcs;
    if(ends(".wbl") || ends(".tex") || ends(".pak") || ends(".wad") || ends(".toc"))return StorylandAndroidTheme::Ctw;
    if(name.find("chinatown")!=std::string::npos || name.find("ctw")!=std::string::npos)return StorylandAndroidTheme::Ctw;
    if(name.find("vice city stories")!=std::string::npos || name.find("vcs")!=std::string::npos)return StorylandAndroidTheme::Vcs;
    if(name.find("vice city")!=std::string::npos || name.find("gtavc")!=std::string::npos)return StorylandAndroidTheme::ViceCity;
    if(name.find("san andreas")!=std::string::npos || name.find("gta sa")!=std::string::npos || name.find("gtasa")!=std::string::npos)return StorylandAndroidTheme::SanAndreas;
    if(name.find("liberty city stories")!=std::string::npos || name.find("lcs")!=std::string::npos)return StorylandAndroidTheme::Lcs;
    if(name.find("gta3")!=std::string::npos || name.find("gta iii")!=std::string::npos || name.find("grand theft auto iii")!=std::string::npos)return StorylandAndroidTheme::Gta3;
    return StorylandAndroidTheme::Default;
}

inline StorylandAndroidTheme storylandAndroidRenderWareTheme(
    const std::string& name, const std::vector<uint8_t>& data) {
    const auto explicitTheme=storylandAndroidThemeFromName(name);
    if(explicitTheme==StorylandAndroidTheme::Gta3 || explicitTheme==StorylandAndroidTheme::ViceCity ||
       explicitTheme==StorylandAndroidTheme::SanAndreas)return explicitTheme;
    switch(storylandRwGame(storylandRwStamp(data))) {
    case StorylandRwGame::GTA3: return StorylandAndroidTheme::Gta3;
    case StorylandRwGame::ViceCity: return StorylandAndroidTheme::ViceCity;
    case StorylandRwGame::SanAndreas: return StorylandAndroidTheme::SanAndreas;
    default: return StorylandAndroidTheme::Default;
    }
}

inline void storylandAndroidApplyGameTabColors(ImGuiStyle& style, StorylandAndroidTheme theme) {
    std::array<int,3> accent{};
    switch(theme) {
    case StorylandAndroidTheme::Lcs: accent={0,32,96};break;
    case StorylandAndroidTheme::Vcs: accent={238,48,145};break;
    case StorylandAndroidTheme::Gta3: accent={181,221,242};break;
    case StorylandAndroidTheme::ViceCity: accent={255,188,218};break;
    case StorylandAndroidTheme::SanAndreas: accent={255,132,36};break;
    case StorylandAndroidTheme::Ctw: accent={255,56,68};break;
    case StorylandAndroidTheme::Manhunt: accent={116,0,10};break;
    case StorylandAndroidTheme::Default: return;
    }
    const auto color=[&](int percentage) {
        const auto mix=[&](int base,int component) {
            return float((base*(100-percentage)+component*percentage)/100)/255.0f;
        };
        return ImVec4(mix(23,accent[0]),mix(23,accent[1]),mix(27,accent[2]),1.0f);
    };
    style.Colors[ImGuiCol_Tab]=color(30);
    style.Colors[ImGuiCol_TabHovered]=color(80);
    style.Colors[ImGuiCol_TabSelected]=color(65);
    style.Colors[ImGuiCol_TabDimmed]=color(15);
    style.Colors[ImGuiCol_TabDimmedSelected]=color(40);
}

struct StorylandAndroidLayout {
    ImVec2 origin, size;
    float unit = 1, toolbarHeight = 0, rowHeight = 0;
    bool splitResources = false;
    float resourceWidth = 0;
    ImVec2 resourceOrigin{}, resourceSize{}, viewerOrigin{}, viewerSize{};
};

inline StorylandAndroidLayout storylandAndroidLayout(ImVec2 display, float density,
    float zoom, ImVec4 safe) {
    StorylandAndroidLayout layout;
    layout.unit = std::clamp((std::isfinite(density) ? density : 1.f) * .80f, .9f, 3.2f) * std::clamp(zoom, .8f, 1.3f);
    layout.origin = {std::max(0.f,safe.x), std::max(0.f,safe.y)};
    layout.size = {std::max(1.f,display.x-layout.origin.x-std::max(0.f,safe.z)),
                   std::max(1.f,display.y-layout.origin.y-std::max(0.f,safe.w))};
    // The first row contains desktop-style menus; the second keeps the
    // touch-sized Play and Stop controls visible even on a narrow phone.
    layout.toolbarHeight = std::min(layout.size.y,81*layout.unit);
    layout.rowHeight = 38*layout.unit;
    layout.splitResources = layout.size.x/layout.unit >= 330 && layout.size.y/layout.unit >= 220;
    layout.resourceWidth = std::clamp(layout.size.x*.31f,110*layout.unit,270*layout.unit);
    if (layout.splitResources)
        layout.resourceWidth = std::min(layout.resourceWidth,layout.size.x-150*layout.unit);
    else layout.resourceWidth = layout.size.x;
    layout.resourceOrigin = {layout.origin.x,layout.origin.y+layout.toolbarHeight};
    layout.resourceSize = {layout.resourceWidth,std::max(0.0f,layout.size.y-layout.toolbarHeight)};
    layout.viewerOrigin = {layout.origin.x+(layout.splitResources?layout.resourceWidth:0.0f),
        layout.origin.y+layout.toolbarHeight};
    layout.viewerSize = {layout.splitResources?std::max(0.0f,layout.size.x-layout.resourceWidth):layout.size.x,
        std::max(0.0f,layout.size.y-layout.toolbarHeight)};
    return layout;
}

inline ImGuiStyle storylandAndroidStyle(float unit, StorylandAndroidTheme theme=StorylandAndroidTheme::Default) {
    ImGuiStyle style;
    ImGui::StyleColorsDark(&style);
    style.WindowPadding = {9,7};
    style.FramePadding = {9,6};
    style.ItemSpacing = {7,5};
    style.ItemInnerSpacing = {6,4};
    style.TouchExtraPadding = {2,2};
    style.ScrollbarSize = 12;
    style.GrabMinSize = 20;
    style.WindowRounding = 10;
    style.ChildRounding = 8;
    style.FrameRounding = 7;
    style.PopupRounding = 8;
    style.TabRounding = 6;
    style.WindowBorderSize = 0;
    style.ChildBorderSize = 1;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(.075f,.065f,.085f,1);
    style.Colors[ImGuiCol_ChildBg] = ImVec4(.105f,.09f,.115f,1);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(.17f,.14f,.19f,1);
    style.Colors[ImGuiCol_Button] = ImVec4(.42f,.10f,.27f,1);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(.62f,.16f,.39f,1);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(.75f,.20f,.46f,1);
    style.Colors[ImGuiCol_Header] = ImVec4(.42f,.10f,.27f,1);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(.55f,.15f,.34f,1);
    style.Colors[ImGuiCol_HeaderActive] = ImVec4(.65f,.18f,.40f,1);
    style.Colors[ImGuiCol_TabSelected] = ImVec4(.42f,.10f,.27f,1);
    style.Colors[ImGuiCol_Tab] = ImVec4(.18f,.14f,.21f,1);
    style.Colors[ImGuiCol_TabHovered] = ImVec4(.55f,.15f,.34f,1);
    style.Colors[ImGuiCol_Text] = ImVec4(.94f,.93f,.96f,1);
    style.Colors[ImGuiCol_TextDisabled] = ImVec4(.65f,.60f,.69f,1);
    storylandAndroidApplyGameTabColors(style,theme);
    style.ScaleAllSizes(unit);
    return style;
}

inline bool storylandTouchButton(const char* label, float unit, float width = 0) {
    return ImGui::Button(label,{width > 0 ? width*unit : 0,38*unit});
}
