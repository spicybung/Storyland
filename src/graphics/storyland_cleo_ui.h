#pragma once

#include "imgui.h"
#include "src/storyland/storyland_cleo.h"
#include "src/storyland/storyland_ui_utf8.h"

inline void storylandDrawCleoScripts(StorylandCleoRuntime& runtime) {
    if(!runtime.initialized()) {
        ImGui::TextUnformatted(storylandUiUtf8("Start a game or test to load CLEO scripts.").c_str());
        return;
    }
    if(runtime.scripts().empty())ImGui::TextUnformatted(storylandUiUtf8("No CLEO scripts found.").c_str());
    for(size_t index=0;index<runtime.scripts().size();++index) {
        const auto& script=runtime.scripts()[index];
        ImGui::PushID(int(index));
        if(script.automatic)ImGui::Text("%s",script.name.c_str());
        else if(ImGui::MenuItem(script.name.c_str()))runtime.start(index);
        if(!script.diagnostic.empty())ImGui::TextWrapped("%s",script.diagnostic.c_str());
        ImGui::PopID();
    }
}

inline void storylandDrawCleoMenu(StorylandCleoRuntime& runtime,
    const std::function<std::string(const std::string&)>& resolveText={}) {
    auto* menu=runtime.menu();
    if(!menu||!menu->open)return;
    const auto text=[&](const std::string& key) {
        if((menu->flags&1u)&&resolveText) {
            const auto translated=resolveText(key);
            if(!translated.empty())return translated;
        }
        return key;
    };
    ImGui::SetNextWindowSize(ImVec2(360,420),ImGuiCond_FirstUseEver);
    const auto title=text(menu->title);
    const std::string window=(title.empty()?"CLEO":title)+"###StorylandCleoMenu";
    if(ImGui::Begin(window.c_str(),nullptr,ImGuiWindowFlags_NoCollapse)) {
        if(ImGui::BeginChild("CleoMenuItems",ImVec2(0,-ImGui::GetFrameHeightWithSpacing()),true)) {
            for(size_t index=0;index<menu->items.size();++index) {
                ImGui::PushID(int(index));
                const auto label=text(menu->items[index]);
                if(ImGui::Selectable(label.c_str(),int32_t(index)==menu->active)) {
                    menu->active=int32_t(index);menu->pending=int32_t(index);
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        const auto close=text(menu->closeLabel);
        if(ImGui::Button((close.empty()?storylandUiUtf8("Close"):close).c_str()))menu->pending=-2;
    }
    ImGui::End();
}
