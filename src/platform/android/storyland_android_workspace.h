#pragma once

#include "imgui.h"
#include <algorithm>

// Commands emitted by the Android workspace's menu and transport controls.
enum class StorylandAndroidWorkspaceAction {
    None, OpenGame, OpenFile, Resources, PlayOptions, Movies, Settings,
    ToggleWorkspace, PlayTest, PlayGame, Stop, Resume, Pause, SkipScene,
    PauseMovie, SkipMovie, Coop, Chat, Log, ScriptDebugger, About, Thanks, Intro
};

struct StorylandAndroidWorkspaceState {
    bool workspace = false;
    bool loaded = false;
    bool hasGameData = false;
    bool busy = false;
    bool active = false;
    bool movie = false;
    bool moviePaused = false;
    bool menuOpen = false;
    bool canPause = false;
    bool cutscene = false;
    bool coopConnected = false;
};

// The menu bar uses standard ImGui widgets, with a separate touch-sized
// transport row so Play and Stop cannot be pushed off a narrow display.
inline StorylandAndroidWorkspaceAction storylandDrawAndroidWorkspaceToolbar(
    const StorylandAndroidWorkspaceState& state, float unit, float availableWidth) {
    using Action = StorylandAndroidWorkspaceAction;
    Action action = Action::None;
    const float logicalWidth=availableWidth / std::max(unit,.01f);
    const bool compact=logicalWidth<310.0f;
    const bool tiny=logicalWidth<220.0f;
    if (ImGui::BeginMenuBar()) {
        const bool showMenus=!tiny || ImGui::BeginMenu("Menu");
        if (showMenus) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Open game folder...", nullptr, false, !state.busy && !state.movie)) action=Action::OpenGame;
            if (ImGui::MenuItem("Open file...", nullptr, false, !state.busy && !state.movie)) action=Action::OpenFile;
            ImGui::EndMenu();
        }
        if (!compact && ImGui::BeginMenu("Modding")) {
            if (ImGui::MenuItem("Script Debugger")) action=Action::ScriptDebugger;
            if (ImGui::MenuItem("Log")) action=Action::Log;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Options")) {
            if (ImGui::MenuItem("Play options", nullptr, false, !state.movie)) action=Action::PlayOptions;
            if (ImGui::MenuItem("Settings", nullptr, false, !state.movie)) action=Action::Settings;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            if (ImGui::MenuItem("Resources", nullptr, false, !state.movie)) action=Action::Resources;
            if (ImGui::MenuItem("Movies", nullptr, false, !state.movie)) action=Action::Movies;
            if (ImGui::MenuItem(state.workspace ? "Hide workspace" : "Show workspace", nullptr, false, !state.movie)) action=Action::ToggleWorkspace;
            if (ImGui::MenuItem("Co-op", nullptr, false, !state.movie)) action=Action::Coop;
            if (state.movie && ImGui::MenuItem(state.moviePaused ? "Resume movie" : "Pause movie")) action=Action::PauseMovie;
            if (state.movie && ImGui::MenuItem("Skip movie")) action=Action::SkipMovie;
            if (state.cutscene && ImGui::MenuItem("Skip scene")) action=Action::SkipScene;
            if (ImGui::MenuItem("Chat", nullptr, false, !state.movie && state.coopConnected)) action=Action::Chat;
            if (compact) {
                ImGui::Separator();
                if (ImGui::MenuItem("Script Debugger")) action=Action::ScriptDebugger;
                if (ImGui::MenuItem("Log")) action=Action::Log;
                if (ImGui::MenuItem("About Storyland", nullptr, false, !state.movie)) action=Action::About;
                if (ImGui::MenuItem("Special Thanks", nullptr, false, !state.movie)) action=Action::Thanks;
                if (ImGui::MenuItem("Reigns Studio intro", nullptr, false, !state.movie)) action=Action::Intro;
            }
            ImGui::EndMenu();
        }
        if (!compact && ImGui::BeginMenu("Panels")) {
            if (ImGui::MenuItem("Resources", nullptr, false, !state.movie)) action=Action::Resources;
            if (ImGui::MenuItem("Play options", nullptr, false, !state.movie)) action=Action::PlayOptions;
            if (ImGui::MenuItem("Movies", nullptr, false, !state.movie)) action=Action::Movies;
            if (ImGui::MenuItem("Settings", nullptr, false, !state.movie)) action=Action::Settings;
            if (ImGui::MenuItem("Log")) action=Action::Log;
            ImGui::EndMenu();
        }
        if (!compact && ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("About Storyland", nullptr, false, !state.movie)) action=Action::About;
            if (ImGui::MenuItem("Special Thanks", nullptr, false, !state.movie)) action=Action::Thanks;
            if (ImGui::MenuItem("Reigns Studio intro", nullptr, false, !state.movie)) action=Action::Intro;
            ImGui::EndMenu();
        }
        if(tiny)ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    const float height=38.0f*unit;
    const float count=tiny?2.0f:3.0f;
    const float width=std::min(68.0f*unit, std::max(24.0f*unit,
        (availableWidth-(count+1.0f)*ImGui::GetStyle().ItemSpacing.x-2.0f*ImGui::GetStyle().WindowPadding.x)/count));
    ImGui::BeginDisabled(state.busy || state.movie);
    if (ImGui::Button("Play", {width,height})) ImGui::OpenPopup("Play actions");
    if (ImGui::BeginPopup("Play actions")) {
        ImGui::BeginDisabled(!state.loaded || !state.hasGameData);
        if (ImGui::Selectable("Test", false, 0, {180.0f*unit,40.0f*unit})) action=Action::PlayTest;
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!state.hasGameData);
        if (ImGui::Selectable("Game", false, 0, {180.0f*unit,40.0f*unit})) action=Action::PlayGame;
        ImGui::EndDisabled();
        ImGui::EndPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!state.active && !state.movie && !state.menuOpen);
    if (ImGui::Button("Stop", {width,height})) action=Action::Stop;
    ImGui::EndDisabled();
    if(!tiny) {
        ImGui::SameLine();
        if (ImGui::Button(state.workspace ? "Hide" : "Files", {width,height}) && !state.movie) action=Action::ToggleWorkspace;
    }
    if (state.active && !state.movie && availableWidth / std::max(unit,.01f) >= 330.0f) {
        ImGui::SameLine();
        if (ImGui::Button(state.workspace ? "Resume" : "Pause", {78.0f*unit,height}))
            action=state.workspace ? Action::Resume : state.canPause ? Action::Pause : Action::None;
    }
    if (state.movie && availableWidth / std::max(unit,.01f) >= 330.0f) {
        ImGui::SameLine();
        if (ImGui::Button(state.moviePaused ? "Resume" : "Pause", {78.0f*unit,height})) action=Action::PauseMovie;
    }
    return action;
}
