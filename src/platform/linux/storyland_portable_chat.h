#pragma once

#include "src/storyland/storyland_multiplayer.h"
#include "src/storyland/storyland_chat_overlay.h"
#include "src/storyland/storyland_chat_effects.h"
#include "imgui.h"
#include <SDL.h>
#include <algorithm>
#include <string>

class StorylandPortableChat {
public:
    bool open = false;

    void show(SDL_Scancode key = SDL_SCANCODE_UNKNOWN) {
        open = true;
        focusInput = true;
        activationKey = key;
        error.clear();
        ImGui::GetIO().ClearInputCharacters();
    }

    void close(SDL_Scancode key = SDL_SCANCODE_UNKNOWN) {
        if (open && ImGui::GetCurrentContext()) ImGui::SetWindowFocus(nullptr);
        open = false;
        activationKey = SDL_SCANCODE_UNKNOWN;
        suppressedKey = key;
    }

    bool blocksGameInput() {
        if (suppressedKey != SDL_SCANCODE_UNKNOWN && !SDL_GetKeyboardState(nullptr)[suppressedKey])
            suppressedKey = SDL_SCANCODE_UNKNOWN;
        return open || suppressedKey != SDL_SCANCODE_UNKNOWN;
    }
    void pageUp() { historyScroll.pageUp(); }
    void pageDown() { historyScroll.pageDown(); }
    void newest() { historyScroll.newest(); }

    void draw(StorylandMultiplayer& network, float scale = 1.f,
        const StorylandChatOverlayArea& area = {}) {
        if (!network.connected()) {
            if (open) close();
            return;
        }
        StorylandChatOverlay overlay(open, scale, area);
        if (overlay.visible) {
            const float inputHeight = open ? ImGui::GetFrameHeightWithSpacing() * 2.0f : 0.0f;
            const ImGuiWindowFlags historyFlags = ImGuiWindowFlags_NoBackground |
                ImGuiWindowFlags_NoScrollbar | (open ? 0 : ImGuiWindowFlags_NoInputs);
            ImGui::BeginChild("Messages", {0, -inputHeight}, ImGuiChildFlags_None,
                historyFlags);
            const auto& history = network.chat();
            for (const auto& message : history) {
                const std::string body = storylandChatMessageBody(message.text);
                ImGui::TextColored(message.local ? ImVec4(.65f, .85f, 1.f, 1.f) : ImVec4(1.f, .9f, .65f, 1.f),
                    "%s", message.local ? "You" : network.isHost() ? "Guest" : "Host");
                ImGui::SameLine();
                ImGui::PushTextWrapPos();
                ImGui::TextUnformatted(body.c_str());
                ImGui::PopTextWrapPos();
                if (message.delivery == StorylandMultiplayer::Delivery::Pending) ImGui::TextDisabled("Sending...");
                if (message.delivery == StorylandMultiplayer::Delivery::Failed) ImGui::TextDisabled("Not delivered");
            }
            historyScroll.apply();
            ImGui::EndChild();
            if (!open) return;
            if (focusInput) {
                ImGui::GetIO().ClearInputCharacters();
                if (activationKey == SDL_SCANCODE_UNKNOWN || !SDL_GetKeyboardState(nullptr)[activationKey]) {
                    ImGui::SetKeyboardFocusHere();
                    focusInput = false;
                    activationKey = SDL_SCANCODE_UNKNOWN;
                }
            }
            const float sendWidth = std::max(52.0f * scale, ImGui::CalcTextSize("Send").x);
            ImGui::SetNextItemWidth(std::max(1.0f,
                ImGui::GetContentRegionAvail().x - sendWidth - ImGui::GetStyle().ItemSpacing.x));
            const bool submitted = ImGui::InputTextWithHint("##Message", "Message", message,
                sizeof(message), ImGuiInputTextFlags_EnterReturnsTrue);
            if (ImGui::IsItemActive() && !SDL_IsTextInputActive()) SDL_StartTextInput();
            ImGui::SameLine();
            if ((ImGui::Button("Send", {sendWidth, 0}) || submitted) && !focusInput) {
                if (network.sendChat(message)) {
                    message[0] = 0;
                    error.clear();
                    close(SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_KP_ENTER]
                        ? SDL_SCANCODE_KP_ENTER : SDL_SCANCODE_RETURN);
                } else {
                    error = "Message not sent.";
                    focusInput = true;
                }
            }
            if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
        }
    }

private:
    bool focusInput = false;
    SDL_Scancode suppressedKey = SDL_SCANCODE_UNKNOWN;
    SDL_Scancode activationKey = SDL_SCANCODE_UNKNOWN;
    StorylandChatHistoryScroll historyScroll;
    char message[769]{};
    std::string error;
};
