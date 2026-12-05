#pragma once

#include "imgui.h"
#include <algorithm>
#include <initializer_list>

struct StorylandChatOverlayArea {
    ImVec2 origin{};
    ImVec2 size{};
};

class StorylandChatHistoryScroll {
public:
    void pageUp() { --pendingPages; followLatest = false; }
    void pageDown() { ++pendingPages; }
    void newest() { returnToLatest = true; }

    void apply() {
        const float maximum = ImGui::GetScrollMaxY();
        if (ImGui::GetIO().MouseWheel != 0 &&
            ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
            followLatest = ImGui::GetScrollY() >= maximum - 1.0f;
        if (pendingPages != 0) {
            const float page = std::max(ImGui::GetTextLineHeightWithSpacing(),
                ImGui::GetWindowHeight() - ImGui::GetTextLineHeightWithSpacing());
            const float target = std::clamp(ImGui::GetScrollY() + float(pendingPages) * page,
                0.0f, maximum);
            ImGui::SetScrollY(target);
            followLatest = pendingPages > 0 && target >= maximum - 1.0f;
            pendingPages = 0;
            return;
        }
        if (returnToLatest) {
            followLatest = true;
            returnToLatest = false;
        }
        if (followLatest) ImGui::SetScrollHereY(1.0f);
    }

private:
    int pendingPages = 0;
    bool followLatest = true;
    bool returnToLatest = false;
};

class StorylandChatOverlay {
public:
    StorylandChatOverlay(bool composing, float scale,
        const StorylandChatOverlayArea& requestedArea = {}) {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        StorylandChatOverlayArea area = requestedArea;
        if (area.size.x <= 0 || area.size.y <= 0) {
            area.origin = viewport->WorkPos;
            area.size = viewport->WorkSize;
        }
        const float marginX = std::min(12.0f * scale, area.size.x * 0.05f);
        const float marginY = std::min(12.0f * scale, area.size.y * 0.05f);
        const ImVec2 position{area.origin.x + marginX, area.origin.y + marginY};
        const ImVec2 size{
            std::max(1.0f, std::min(520.0f * scale, area.size.x - marginX * 2.0f)),
            std::max(1.0f, std::min((composing ? 260.0f : 175.0f) * scale,
                area.size.y - marginY * 2.0f))
        };
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
        const ImVec4 transparent{0, 0, 0, 0};
        for (ImGuiCol color : {ImGuiCol_WindowBg, ImGuiCol_ChildBg,
            ImGuiCol_Border, ImGuiCol_BorderShadow, ImGuiCol_FrameBg,
            ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive, ImGuiCol_Button,
            ImGuiCol_ButtonHovered, ImGuiCol_ButtonActive})
            ImGui::PushStyleColor(color, transparent);
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGui::SetNextWindowPos(position, ImGuiCond_Always);
        ImGui::SetNextWindowSize(size, ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.0f);
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
            ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
        if (!composing) flags |= ImGuiWindowFlags_NoInputs;
        visible = ImGui::Begin("##StorylandChatOverlay", nullptr, flags);
    }

    ~StorylandChatOverlay() {
        ImGui::End();
        ImGui::PopStyleColor(10);
        ImGui::PopStyleVar(7);
    }

    StorylandChatOverlay(const StorylandChatOverlay&) = delete;
    StorylandChatOverlay& operator=(const StorylandChatOverlay&) = delete;

    bool visible = false;
};
