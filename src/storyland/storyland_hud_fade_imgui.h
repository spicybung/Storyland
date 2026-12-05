#pragma once

#include "src/storyland/storyland_hud_mission_fade.h"
#include "imgui.h"

// Preserve each primitive's own alpha (including font anti-aliasing) while
// scaling only the HUD vertices appended within this scope.
class StorylandHudFadeVertices {
public:
    StorylandHudFadeVertices(ImDrawList* draw,float opacity)
        : draw_(draw),begin_(draw?draw->VtxBuffer.Size:0),opacity_(opacity) {}
    ~StorylandHudFadeVertices() {
        if(!draw_||opacity_>=1.0f)return;
        for(int i=begin_;i<draw_->VtxBuffer.Size;++i)
            draw_->VtxBuffer[i].col=storylandMissionHudFadeColor(draw_->VtxBuffer[i].col,opacity_,IM_COL32_A_SHIFT);
    }
    StorylandHudFadeVertices(const StorylandHudFadeVertices&)=delete;
    StorylandHudFadeVertices& operator=(const StorylandHudFadeVertices&)=delete;
private:
    ImDrawList* draw_;
    int begin_;
    float opacity_;
};
