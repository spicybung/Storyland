#pragma once

#include "imgui.h"
#include "src/storyland/storyland_ui_utf8.h"
#include <algorithm>

class StorylandPlayOptionsSection {
public:
    StorylandPlayOptionsSection(const char* label, bool menu, bool defaultOpen = false)
        : menu(menu) {
        const auto translated=storylandUiUtf8Id(label);
        opened=menu ? ImGui::BeginMenu(translated.c_str()) :
            ImGui::CollapsingHeader(translated.c_str(), defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : 0);
        if(!opened)return;
        ImGui::PushID(label);
        const float scale=ImGui::GetFontSize()/13.0f;
        const float width=menu?360.0f*scale:std::max(1.0f,ImGui::GetContentRegionAvail().x);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+width);
        ImGui::PushItemWidth(std::min(220.0f*scale,width*.6f));
        if(!menu)ImGui::Indent();
    }

    ~StorylandPlayOptionsSection() {
        if(!opened)return;
        if(!menu)ImGui::Unindent();
        ImGui::PopItemWidth();
        ImGui::PopTextWrapPos();
        ImGui::PopID();
        if(menu)ImGui::EndMenu();
    }

    explicit operator bool() const {return opened;}
    StorylandPlayOptionsSection(const StorylandPlayOptionsSection&)=delete;
    StorylandPlayOptionsSection& operator=(const StorylandPlayOptionsSection&)=delete;

private:
    bool menu=false;
    bool opened=false;
};

inline bool storylandPlayOptionToggle(const char* label, bool* value, bool menu, bool enabled = true) {
    const auto translated=storylandUiUtf8Id(label);
    if(menu)return ImGui::MenuItem(translated.c_str(),nullptr,value,enabled);
    ImGui::BeginDisabled(!enabled);
    const bool changed=ImGui::Checkbox(translated.c_str(),value);
    ImGui::EndDisabled();
    return changed;
}

inline void storylandPlayOptionTooltip(const char* text) {
    const float width=std::max(1.0f,std::min(420.0f*ImGui::GetFontSize()/13.0f,
        ImGui::GetIO().DisplaySize.x-32.0f));
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+width);
    const auto translated=storylandUiUtf8(text);
    ImGui::TextUnformatted(translated.c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}
