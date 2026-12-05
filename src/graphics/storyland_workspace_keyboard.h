#pragma once

#include "imgui.h"

// Call inside the menu bar, where BeginMenu uses the same ID stack.
inline void storylandWorkspaceMenuShortcuts(bool enabled, const char* file, const char* options,
    const char* view, const char* panels, const char* help) {
    const ImGuiIO& io = ImGui::GetIO();
    if (!enabled || io.WantTextInput || io.KeyCtrl || io.KeyAlt || io.KeySuper ||
        ImGui::IsAnyItemActive() || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId)) return;
    if (ImGui::IsKeyPressed(ImGuiKey_F, false)) ImGui::OpenPopup(file);
    else if (ImGui::IsKeyPressed(ImGuiKey_O, false)) ImGui::OpenPopup(options);
    else if (ImGui::IsKeyPressed(ImGuiKey_V, false)) ImGui::OpenPopup(view);
    else if (ImGui::IsKeyPressed(ImGuiKey_M, false)) ImGui::OpenPopup("Modding");
    else if (ImGui::IsKeyPressed(ImGuiKey_P, false)) ImGui::OpenPopup(panels);
    else if (ImGui::IsKeyPressed(ImGuiKey_H, false)) ImGui::OpenPopup(help);
}

inline bool storylandWorkspaceEditPressed(bool enabled, bool resourcesFocused) {
    const ImGuiIO& io = ImGui::GetIO();
    if (!enabled || !resourcesFocused || io.WantTextInput || io.KeyCtrl || io.KeyAlt || io.KeySuper ||
        ImGui::IsAnyItemActive() || ImGui::IsPopupOpen(nullptr,
            ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) return false;
    return ImGui::IsKeyPressed(ImGuiKey_E, false);
}

struct StorylandWorkspaceTreeKeyboard {
    bool pending = false;
    bool move = false;
    bool activate = false;

    void beginFrame(bool enabled) {
        const bool pressed = enabled &&
            (ImGui::IsKeyPressed(ImGuiKey_UpArrow, true) || ImGui::IsKeyPressed(ImGuiKey_DownArrow, true));
        // ImGui applies a keyboard navigation request on the next frame.
        move = enabled && (pressed || pending);
        pending = pressed;
        activate = enabled && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
            ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) || ImGui::IsKeyPressed(ImGuiKey_Space, false));
    }

    bool manuallyToggle(bool selected, bool focused) const {
        return activate && selected && focused && !ImGui::GetIO().NavVisible;
    }
};
