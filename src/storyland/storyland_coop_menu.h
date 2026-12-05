#pragma once

#include "src/storyland/storyland_coop_invitation.h"
#include "src/storyland/storyland_multiplayer.h"
#include "src/storyland/storyland_coop_model_identity.h"
#include "imgui.h"
#include <cstring>

inline void storylandCoopFriendlyFireMenu(StorylandMultiplayer& network, bool& savedFriendlyFire,
    bool menu = true) {
    if (menu && !ImGui::BeginMenu("Friendly Fire")) return;
    const bool guest = network.active() && !network.isHost();
    ImGui::BeginDisabled(guest);
    if (menu) {
        if (ImGui::MenuItem("On", nullptr, network.friendlyFire()) && network.setFriendlyFire(true))
            savedFriendlyFire = true;
        if (ImGui::MenuItem("Off", nullptr, !network.friendlyFire()) && network.setFriendlyFire(false))
            savedFriendlyFire = false;
    } else {
        bool enabled = network.friendlyFire();
        if (ImGui::Checkbox("Friendly fire", &enabled) && network.setFriendlyFire(enabled))
            savedFriendlyFire = enabled;
    }
    ImGui::EndDisabled();
    if (menu) ImGui::EndMenu();
}

struct StorylandCoopSetupState {
    bool enabled = true;
    char fullInvitation[128]{};
    char hostLanAddress[64]{};
    std::string invitationError;

    std::string lanInvitation(uint16_t port, const std::string& secret) const {
        return storylandCoopMakeInvitation(hostLanAddress, port, secret);
    }

    bool useInvitation(char* address, size_t addressSize, int& port, char* code, size_t codeSize) {
        StorylandCoopInvitation parsed;
        if (!storylandCoopParseInvitation(fullInvitation, parsed)) {
            invitationError = "Invalid invitation.";
            return false;
        }
        if (!address || !code || parsed.address.size() + 1 > addressSize || parsed.secret.size() + 1 > codeSize) {
            invitationError = "Invitation could not be used.";
            return false;
        }
        std::memcpy(address, parsed.address.c_str(), parsed.address.size() + 1);
        std::memcpy(code, parsed.secret.c_str(), parsed.secret.size() + 1);
        port = parsed.port;
        invitationError.clear();
        return true;
    }

    void setEnabled(bool value, StorylandMultiplayer& network) {
        enabled = value;
        if (!enabled && network.active()) network.disconnect();
    }
};

inline void storylandDrawCoopSetup(StorylandCoopSetupState& setup, StorylandMultiplayer& network,
    bool& savedFriendlyFire, char* address, size_t addressSize, int& port,
    char* code, size_t codeSize, bool gameReady, uint32_t game,const std::vector<uint8_t>& modelData) {
    bool enabled = setup.enabled;
    if (ImGui::Checkbox("Enable co-op", &enabled)) setup.setEnabled(enabled, network);
    if (!setup.enabled) return;
    storylandCoopFriendlyFireMenu(network, savedFriendlyFire, false);
    if (!network.active()) {
        if (ImGui::InputText("Invitation", setup.fullInvitation, sizeof(setup.fullInvitation)))
            setup.invitationError.clear();
        if (ImGui::Button("Use invitation") &&
            setup.useInvitation(address, addressSize, port, code, codeSize))
            network.status = "Invitation ready.";
        if (!setup.invitationError.empty()) ImGui::TextWrapped("%s", setup.invitationError.c_str());
        if (ImGui::TreeNode("Connection settings")) {
            ImGui::InputText("Host address", address, addressSize);
            ImGui::InputInt("Port", &port);
            ImGui::InputText("Join code", code, codeSize, ImGuiInputTextFlags_CharsHexadecimal);
            ImGui::TreePop();
        }
        port = std::clamp(port, 1, 65535);
        ImGui::BeginDisabled(!gameReady);
        if (ImGui::Button("Host game")) {
            if (!network.setModelTable(modelData))
                network.status="Storyland could not read this game's characters and vehicles.";
            else if (!network.setAnimationTable(modelData, game == 2u))
                network.status="Storyland could not read this game's character movements.";
            else
                network.host(uint16_t(port), game);
        }
        ImGui::SameLine();
        if (ImGui::Button("Join game")) {
            if (!network.setModelTable(modelData))
                network.status="Storyland could not read this game's characters and vehicles.";
            else if (!network.setAnimationTable(modelData, game == 2u))
                network.status="Storyland could not read this game's character movements.";
            else
                network.join(address, uint16_t(port), code, game);
        }
        ImGui::EndDisabled();
    } else {
        if (network.isHost() && !network.invitation.empty()) {
            std::string publicAddress;
            uint16_t publicPort = 0;
            const bool havePublicEndpoint = network.publicEndpoint(publicAddress, publicPort);
            const std::string full = havePublicEndpoint ?
                storylandCoopMakeInvitation(publicAddress, publicPort, network.invitation) : std::string{};
            if (!full.empty()) {
                if (ImGui::Button("Copy invitation")) ImGui::SetClipboardText(full.c_str());
            }
            if (ImGui::TreeNode("Connection settings")) {
                if (havePublicEndpoint) {
                    ImGui::TextWrapped("Internet address: %s", publicAddress.c_str());
                    ImGui::Text("Internet port: %u", unsigned(publicPort));
                }
                ImGui::TextWrapped("Join code: %s", network.invitation.c_str());
                if (ImGui::Button("Copy join code")) ImGui::SetClipboardText(network.invitation.c_str());
                ImGui::Separator();
                ImGui::InputText("This device's address", setup.hostLanAddress, sizeof(setup.hostLanAddress));
                ImGui::Text("Port for this network: %u", unsigned(network.localPort()));
                const std::string lan = setup.lanInvitation(network.localPort(), network.invitation);
                ImGui::BeginDisabled(lan.empty());
                if (ImGui::Button("Copy network invitation")) ImGui::SetClipboardText(lan.c_str());
                ImGui::EndDisabled();
                if (setup.hostLanAddress[0] && lan.empty())
                    ImGui::TextWrapped("Invalid address.");
                ImGui::TreePop();
            }
        }
        if (ImGui::Button("Disconnect")) network.disconnect();
    }
    ImGui::TextWrapped("%s", network.status.c_str());
    if (network.active() && network.isHost() && !network.connected()) {
        const std::string connectionStatus = network.natStatus();
        if (!connectionStatus.empty()) ImGui::TextWrapped("%s", connectionStatus.c_str());
    }
}
