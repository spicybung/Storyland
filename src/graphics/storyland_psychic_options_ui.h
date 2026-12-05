#pragma once

#include "src/graphics/storyland_play_options_ui.h"
#include "src/storyland/storyland_display_settings.h"
#include <string>

inline bool storylandDrawPsychicOptions(StorylandDisplaySettings& settings, bool menu, bool touch = false) {
    bool changed = storylandPlayOptionToggle("Ragdoll",&settings.ragdollEnabled,menu);
    if (ImGui::IsItemHovered())
        storylandPlayOptionTooltip("Use physical ragdolls for ordinary deaths. Turning this off prevents new death ragdolls; existing bodies finish settling. Telekinetic lifts always use physics.");
    const StorylandPsychicMode modes[] = {StorylandPsychicMode::Pyrokinesis,
        StorylandPsychicMode::Telekinesis,StorylandPsychicMode::Akira};
    const char* labels[] = {"Pyrokinesis","Telekinesis","Akira"};
    const char* descriptions[] = {
        "Aim at a pedestrian or vehicle and press Fire to set it alight.",
        "Aim at a target and press Fire to lift it. Move the view to move it; adjust its distance to move it in three dimensions. Press Fire again or release Aim to drop it.",
        "Choose Blood explosion, Ignite or Lift, then aim and press Fire. Lifted pedestrians use ragdolls even with Ragdoll off; faster movements stretch the body more."
    };
    for (size_t index=0; index<3; ++index) {
        bool enabled = settings.psychicMode == modes[index];
        if (storylandPlayOptionToggle(labels[index],&enabled,menu)) {
            settings.psychicMode = enabled ? modes[index] : StorylandPsychicMode::None;
            changed = true;
        }
        if (ImGui::IsItemHovered()) storylandPlayOptionTooltip(descriptions[index]);
    }
    if (settings.psychicMode == StorylandPsychicMode::Akira) {
        int action = int(settings.psychicAction);
        const char* actions[] = {"Blood explosion","Ignite","Lift"};
        if (ImGui::Combo("Akira action",&action,actions,3)) {
            settings.psychicAction = StorylandPsychicAction(action);
            changed = true;
        }
    }
    if (settings.psychicMode != StorylandPsychicMode::None) {
        ImGui::TextWrapped("Hold Aim and press Fire. Mouse or right stick moves the target; mouse wheel or D-pad up/down changes distance.");
        ImGui::TextWrapped("Keyboard: E or right mouse to aim, G or left mouse to act. [ and ] select Akira's action; X cancels.");
        if (touch) ImGui::TextWrapped("Touch: hold Aim, tap Fire, and drag the view. Near/Far changes distance; Action selects Akira's action.");
        ImGui::TextWrapped("Only one power can be enabled at a time. Powers work with Extended + SA off.");
    }
    return changed;
}

inline void storylandDrawPsychicAim(StorylandPsychicMode mode, StorylandPsychicAction action,
    bool holding, const std::string& status, bool touch = false) {
    if (mode == StorylandPsychicMode::None) return;
    auto* draw = ImGui::GetForegroundDrawList();
    const auto display = ImGui::GetIO().DisplaySize;
    const float unit = std::max(1.0f,ImGui::GetFontSize()/16.0f);
    const ImVec2 center{display.x*.5f,display.y*.5f};
    const ImU32 colour = holding ? IM_COL32(255,125,190,255) : IM_COL32(255,245,225,255);
    draw->AddCircle(center,5.0f*unit,colour,24,1.5f*unit);
    draw->AddLine({center.x-11.0f*unit,center.y},{center.x-7.0f*unit,center.y},colour,1.5f*unit);
    draw->AddLine({center.x+7.0f*unit,center.y},{center.x+11.0f*unit,center.y},colour,1.5f*unit);
    draw->AddLine({center.x,center.y-11.0f*unit},{center.x,center.y-7.0f*unit},colour,1.5f*unit);
    draw->AddLine({center.x,center.y+7.0f*unit},{center.x,center.y+11.0f*unit},colour,1.5f*unit);
    std::string label = mode == StorylandPsychicMode::Pyrokinesis ? "Pyrokinesis: Ignite" :
        mode == StorylandPsychicMode::Telekinesis ? "Telekinesis: Lift" :
        std::string("Akira: ")+storylandPsychicActionName(action);
    const bool dropping = holding && (mode == StorylandPsychicMode::Telekinesis ||
        (mode == StorylandPsychicMode::Akira && action == StorylandPsychicAction::Lift));
    label += dropping ? "  |  Fire: drop" : "  |  Fire: act";
    if (mode == StorylandPsychicMode::Akira)
        label += touch ? "  |  Action: choose" : "  |  [ ] / D-pad left-right: choose";
    if (holding) label += touch ? "  |  Near / Far" : "  |  Wheel / D-pad up-down: distance";
    const float wrap = std::max(100.0f,display.x-32.0f*unit);
    const auto labelSize = ImGui::CalcTextSize(label.c_str(),nullptr,false,wrap);
    const auto statusSize = status.empty() ? ImVec2{} : ImGui::CalcTextSize(status.c_str(),nullptr,false,wrap);
    const float width = std::max(labelSize.x,statusSize.x);
    const ImVec2 origin{std::max(8.0f*unit,(display.x-width)*.5f),48.0f*unit};
    draw->AddRectFilled({origin.x-7.0f*unit,origin.y-5.0f*unit},
        {origin.x+width+7.0f*unit,origin.y+labelSize.y+statusSize.y+9.0f*unit},
        IM_COL32(12,9,16,190),4.0f*unit);
    draw->AddText(nullptr,0,origin,colour,label.c_str(),nullptr,wrap);
    if (!status.empty()) draw->AddText(nullptr,0,{origin.x,origin.y+labelSize.y+3.0f*unit},
        IM_COL32_WHITE,status.c_str(),nullptr,wrap);
}
