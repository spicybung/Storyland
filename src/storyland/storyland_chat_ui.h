#pragma once
#include <imgui.h>
#include <algorithm>
#include <map>
#include "src/storyland/storyland_multiplayer.h"
#include "src/storyland/storyland_chat_translation.h"
#include "src/storyland/storyland_chat_overlay.h"
#include "src/storyland/storyland_chat_effects.h"

class StorylandChatUi {
public:
    bool open = false;
    ImFont* font = nullptr;
    void show(int key = 0) {
        open = true;
        focusInput = true;
        activationKey = key;
        error.clear();
        ImGui::GetIO().ClearInputCharacters();
    }
    void close(int key = 0) {
        if (open && ImGui::GetCurrentContext()) ImGui::SetWindowFocus(nullptr);
        open = false;
        activationKey = 0;
        suppressedKey = key;
    }
    bool blocksGameInput() {
        if (suppressedKey && !(GetAsyncKeyState(suppressedKey) & 0x8000)) suppressedKey = 0;
        return open || suppressedKey != 0 || (ImGui::GetCurrentContext() && ImGui::GetIO().WantTextInput);
    }
    void pageUp() { historyScroll.pageUp(); }
    void pageDown() { historyScroll.pageDown(); }
    void newest() { historyScroll.newest(); }
    void settings() {
        translationControls();
        if (ImGui::CollapsingHeader("Use another translator")) {
            bool changed = ImGui::InputText("Translator address", endpoint, sizeof(endpoint));
            changed |= ImGui::InputText("Service key", apiKey, sizeof(apiKey), ImGuiInputTextFlags_Password);
            if (changed) { translator.cancelQueued(); translated.clear(); }
            ImGui::TextWrapped("Leave the address empty to use the built-in online translator. Other services must support LibreTranslate. The service key is forgotten when you close Storyland.");
        }
        if (ImGui::Button("Retry translations")) { translator.cancelQueued(); translated.clear(); }
    }
    void draw(StorylandMultiplayer& network, float scale = 1.0f,
        const StorylandChatOverlayArea& area = {}) {
        for (auto& result : translator.collect()) {
            const auto found = translated.find(result.ticket);
            if (found != translated.end()) {
                found->second = std::move(result);
            }
        }
        const auto& messages = network.chat();
        if (!messages.empty()) {
            const uint64_t oldest = messages.front().ticket * 2;
            while (!translated.empty() && translated.begin()->first < oldest) translated.erase(translated.begin());
        } else translated.clear();
        if (enabled) {
            for (const auto& message : messages) {
                if (message.local) continue;
                const uint64_t ticket = message.ticket * 2 + uint64_t(language);
                if (translated.count(ticket)) continue;
                if (translator.submit(ticket, storylandChatMessageBody(message.text),
                    language == 0 ? "en" : "ru", endpoint, apiKey))
                    translated.emplace(ticket, StorylandChatTranslation::Result{ticket, {}, "Translating..."});
                else break;
            }
        }
        if (!network.connected()) {
            if (open) close();
            return;
        }
        if (font) ImGui::PushFont(font);
        {
            StorylandChatOverlay overlay(open, scale, area);
            if (overlay.visible) {
                const float inputHeight = open ? ImGui::GetFrameHeightWithSpacing() * 2.0f : 0.0f;
                const ImGuiWindowFlags historyFlags = ImGuiWindowFlags_NoBackground |
                    ImGuiWindowFlags_NoScrollbar | (open ? 0 : ImGuiWindowFlags_NoInputs);
                ImGui::BeginChild("Messages", ImVec2(0, -inputHeight), ImGuiChildFlags_None,
                    historyFlags);
                for (const auto& message : messages) {
                    const std::string body = storylandChatMessageBody(message.text);
                    ImGui::PushID(int(message.ticket));
                    ImGui::TextColored(message.local ? ImVec4(0.5f, 0.85f, 1, 1) : ImVec4(1, 0.8f, 0.4f, 1),
                        "%s", message.local ? "You" : network.isHost() ? "Guest" : "Host");
                    ImGui::SameLine();
                    ImGui::PushTextWrapPos(); ImGui::TextUnformatted(body.c_str()); ImGui::PopTextWrapPos();
                    if (message.local && message.delivery != StorylandMultiplayer::Delivery::Delivered)
                        ImGui::TextDisabled("%s", message.delivery == StorylandMultiplayer::Delivery::Pending ? "Sending..." : "Not delivered");
                    const auto found = translated.find(message.ticket * 2 + uint64_t(language));
                    if (enabled && !message.local && found != translated.end()) {
                        if (!found->second.text.empty() && found->second.text != body) {
                            ImGui::PushTextWrapPos();
                            ImGui::TextColored(ImVec4(0.65f, 1, 0.65f, 1), "%s", found->second.text.c_str());
                            ImGui::PopTextWrapPos();
                        } else if (!found->second.error.empty()) ImGui::TextWrapped("%s", found->second.error.c_str());
                    }
                    ImGui::PopID();
                }
                historyScroll.apply();
                ImGui::EndChild();
                if (open) {
                    if (focusInput) {
                        ImGui::GetIO().ClearInputCharacters();
                        if (!activationKey || !(GetAsyncKeyState(activationKey) & 0x8000)) {
                            ImGui::SetKeyboardFocusHere();
                            focusInput = false;
                            activationKey = 0;
                        }
                    }
                    const float sendWidth = std::max(52.0f * scale, ImGui::CalcTextSize("Send").x);
                    ImGui::SetNextItemWidth(std::max(1.0f,
                        ImGui::GetContentRegionAvail().x - sendWidth - ImGui::GetStyle().ItemSpacing.x));
                    const bool submitted = ImGui::InputTextWithHint("##Message", "Message", input,
                        sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue);
                    ImGui::SameLine();
                    if ((ImGui::Button("Send", ImVec2(sendWidth, 0)) || submitted) && !focusInput) {
                        if (network.sendChat(input)) { input[0] = 0; error.clear(); close(VK_RETURN); }
                        else { error = "Message not sent."; focusInput = true; }
                    }
                    if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
                }
            }
        }
        if (font) ImGui::PopFont();
    }
private:
    void translationControls() {
        bool changed = ImGui::Checkbox("Translate chat", &enabled);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(125.0f);
        changed |= ImGui::Combo("Read in", &language, "English\0Russian\0");
        if (changed) { translator.cancelQueued(); translated.clear(); }
        if (enabled) ImGui::TextWrapped(endpoint[0]
            ? "Incoming messages are sent to your translator; translations appear below the originals."
            : "Online translation by MyMemory: incoming messages are sent to the service. Daily limits apply.");
    }
    StorylandChatTranslation translator;
    bool enabled = true, focusInput = false;
    int language = 0;
    int suppressedKey = 0;
    int activationKey = 0;
    char endpoint[512]{}, apiKey[256]{}, input[769]{};
    std::string error;
    StorylandChatHistoryScroll historyScroll;
    std::map<uint64_t, StorylandChatTranslation::Result> translated;
};
