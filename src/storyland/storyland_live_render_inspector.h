#pragma once

#include "src/storyland/storyland_sky.h"
#include "imgui.h"

inline void storylandDrawLiveRenderProperties(StorylandSky& sky) {
    if(!ImGui::TreeNode("Lighting and view distance"))return;
    auto overrides=sky.liveOverrides();
    bool enabled=overrides.enabled;
    if(ImGui::Checkbox("Use custom lighting and view distance",&enabled)) {
        if(enabled) {
            const auto& current=sky.state();
            overrides.worldFarClip=current.worldFarClip;
            overrides.worldFogStart=current.worldFogStart;
            overrides.ambientScale=1.0f;
            overrides.directionalScale=1.0f;
            overrides.enabled=true;
            sky.setLiveOverrides(overrides);
        } else sky.clearLiveOverrides();
    }
    if(sky.liveOverrides().enabled) {
        overrides=sky.liveOverrides();
        bool changed=ImGui::SliderFloat("View distance",&overrides.worldFarClip,100.0f,2000.0f,"%.0f");
        changed=ImGui::SliderFloat("Fog starts at",&overrides.worldFogStart,0.0f,overrides.worldFarClip-1.0f,"%.0f")||changed;
        changed=ImGui::SliderFloat("Background light",&overrides.ambientScale,0.0f,2.0f,"%.2f")||changed;
        changed=ImGui::SliderFloat("Sun and moon brightness",&overrides.directionalScale,0.0f,2.0f,"%.2f")||changed;
        if(changed)sky.setLiveOverrides(overrides);
        ImGui::TextDisabled("Turn this off to restore the game's lighting and view distance.");
    }
    ImGui::TreePop();
}
