#pragma once

#include "src/platform/linux/storyland_linux_session.h"
#include "src/storyland/storyland_multiplayer.h"
#include "src/storyland/storyland_coop_menu.h"
#include "src/platform/linux/storyland_portable_chat.h"
#include "imgui.h"

struct StorylandCoopPanel {
    bool open = false;
    StorylandCoopSetupState setup;
    char address[64] = "127.0.0.1";
    char code[33]{};
    int port = 28731;

    void draw(StorylandLinuxSession& session, StorylandPortableChat& chat, float scale = 1.f) {
        if (!open) return;
        auto& network = session.coopNetwork();
        const auto display = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowSize({std::min(430.f * scale, display.x * .9f),
            std::min(410.f * scale, display.y * .85f)}, ImGuiCond_Appearing);
        if (ImGui::Begin("Co-op", &open)) {
            storylandDrawCoopSetup(setup, network, session.environment.coopFriendlyFire,
                address, sizeof(address), port, code, sizeof(code), session.canPlayCoop(),
                session.vcs() ? 2u : 1u,session.archive.unpackedBytes());
            const auto& sessionStatus = session.coopStatus();
            if (!sessionStatus.empty() && sessionStatus != network.status)
                ImGui::TextWrapped("%s", sessionStatus.c_str());
            if (network.connected()) {
                ImGui::Separator();
                ImGui::Text("Other player %.0f m away", std::hypot(network.remote.x - session.playerPosition.x,
                    network.remote.y - session.playerPosition.y));
                if (ImGui::Button("Chat", {0, 34 * scale})) {
                    chat.show();
                    open = false;
                }
            }
        }
        ImGui::End();
    }
};
