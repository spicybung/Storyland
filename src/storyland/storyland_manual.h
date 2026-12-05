#pragma once

#include <imgui.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

class StorylandManual {
public:
    using ImageLoader = std::function<bool(const std::filesystem::path&, int&, int&,
        std::vector<uint8_t>&, std::string&)>;

    void open(const std::filesystem::path& executableDirectory, bool viceCityStories) {
        visible = true;
        vcs = viceCityStories;
        selectedPage = 0;
        zoomMode = 0;
        pageChanged = true;
        focusRequested = true;
        status.clear();
        directory.clear();
        auto parent = executableDirectory;
        for (unsigned level = 0; level < 6 && !parent.empty(); ++level) {
            const auto candidate = parent / "assets" / "manuals" / (vcs ? "vcs" : "lcs");
            bool complete = true;
            for (int page = 0; page < pageCount; ++page) {
                std::error_code fileError;
                if (!std::filesystem::is_regular_file(candidate / pageName(page), fileError) || fileError) {
                    complete = false;
                    break;
                }
            }
            if (complete) {
                directory = candidate;
                break;
            }
            const auto next = parent.parent_path();
            if (next == parent) break;
            parent = next;
        }
        if (directory.empty()) {
            status = "The manual pages are missing. Rebuild Storyland from the complete source "
                "package, or restore the assets/manuals folder beside Storyland.";
        }
    }

    bool isOpen() const { return visible; }

    void close() { visible = false; }

    void draw(const ImageLoader& load) {
        if (!visible) {
            releaseTexture();
            return;
        }

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const ImVec2 availableSize = viewport->WorkSize;
        const ImVec2 initialSize(std::min(900.0f, std::max(280.0f, availableSize.x - 32.0f)),
            std::min(900.0f, std::max(220.0f, availableSize.y - 32.0f)));
        ImGui::SetNextWindowSize(initialSize, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(380.0f, availableSize.x),
            std::min(220.0f, availableSize.y)), availableSize);
        if (focusRequested) {
            ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + availableSize.x * 0.5f,
                viewport->WorkPos.y + availableSize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowFocus();
            focusRequested = false;
        }

        const char* title = vcs ? "Vice City Stories Manual###StorylandManual" :
            "Liberty City Stories Manual###StorylandManual";
        if (ImGui::Begin(title, &visible, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse)) {
            if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
                !ImGui::GetIO().WantTextInput) {
                if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) visible = false;
                if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_PageUp))
                    selectPage(selectedPage - 1);
                if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_PageDown))
                    selectPage(selectedPage + 1);
                if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) selectPage(0);
                if (ImGui::IsKeyPressed(ImGuiKey_End, false)) selectPage(pageCount - 1);
            }

            ImGui::BeginDisabled(selectedPage == 0);
            if (ImGui::Button("<##PreviousManualPage", ImVec2(36.0f, 0.0f))) selectPage(selectedPage - 1);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Previous page");
            ImGui::SameLine();
            ImGui::Text("%d / %d", selectedPage + 1, pageCount);
            ImGui::SameLine();
            ImGui::BeginDisabled(selectedPage + 1 == pageCount);
            if (ImGui::Button(">##NextManualPage", ImVec2(36.0f, 0.0f))) selectPage(selectedPage + 1);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Next page");
            ImGui::SameLine();
            const float closeWidth = ImGui::CalcTextSize("Close").x + ImGui::GetStyle().FramePadding.x * 2.0f;
            const float closePosition = ImGui::GetWindowContentRegionMax().x - closeWidth;
            if (closePosition > ImGui::GetCursorPosX()) ImGui::SetCursorPosX(closePosition);
            if (ImGui::Button("Close")) visible = false;

            ImGui::SetNextItemWidth(130.0f);
            if (ImGui::Combo("Zoom", &zoomMode, "Fit page\0Fit width\0Actual size\0" "150%\0" "200%\0"))
                resetScroll = true;
            ImGui::Separator();

            if (pageChanged) {
                releaseTexture();
                pageChanged = false;
                resetScroll = true;
                if (!directory.empty()) {
                    status.clear();
                    loadPage(load);
                }
            }
            if (!status.empty()) {
                ImGui::TextWrapped("%s", status.c_str());
                if (!directory.empty() && ImGui::Button("Retry")) pageChanged = true;
            }

            if (texture) {
                ImGui::BeginChild("Manual page", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders,
                    ImGuiWindowFlags_HorizontalScrollbar);
                if (resetScroll) {
                    ImGui::SetScrollX(0.0f);
                    ImGui::SetScrollY(0.0f);
                    resetScroll = false;
                }
                const ImVec2 space = ImGui::GetContentRegionAvail();
                const float fitWidth = std::max(1.0f, space.x - ImGui::GetStyle().ScrollbarSize) / float(imageWidth);
                const float fitHeight = std::max(1.0f, space.y) / float(imageHeight);
                const float scale = zoomMode == 0 ? std::min(fitWidth, fitHeight) :
                    zoomMode == 1 ? fitWidth : zoomMode == 2 ? 1.0f : zoomMode == 3 ? 1.5f : 2.0f;
                const ImVec2 size(float(imageWidth) * scale, float(imageHeight) * scale);
                if (size.x < space.x) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (space.x - size.x) * 0.5f);
                ImGui::Image(static_cast<ImTextureID>(texture), size);
                ImGui::EndChild();
            }
        }
        ImGui::End();
    }

    void releaseTexture() {
        if (texture) glDeleteTextures(1, &texture);
        texture = 0;
        imageWidth = 0;
        imageHeight = 0;
    }

private:
    static std::string pageName(int page) {
        char name[24]{};
        std::snprintf(name, sizeof(name), "page_%03d.png", page + 1);
        return name;
    }

    void selectPage(int next) {
        next = std::clamp(next, 0, pageCount - 1);
        if (next == selectedPage) return;
        selectedPage = next;
        pageChanged = true;
    }

    void loadPage(const ImageLoader& load) {
        int width = 0, height = 0;
        std::vector<uint8_t> pixels;
        if (!load(directory / pageName(selectedPage), width, height, pixels, status)) {
            if (status.empty()) status = "Could not read this manual page.";
            return;
        }
        if (width <= 0 || height <= 0 || uint64_t(width) * uint64_t(height) > 33554432 ||
            pixels.size() != size_t(width) * size_t(height) * 4) {
            status = "This manual page has invalid image dimensions.";
            return;
        }
        GLint maximumSize = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximumSize);
        if (width > maximumSize || height > maximumSize) {
            status = "This graphics device cannot display the full-size manual page.";
            return;
        }
        GLint previousTexture = 0, previousAlignment = 4;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);
        glGenTextures(1, &texture);
        if (!texture) {
            status = "Could not create the manual page image.";
            return;
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        constexpr GLint clampToEdge = 0x812F;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, clampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, clampToEdge);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
        imageWidth = width;
        imageHeight = height;
    }

    static constexpr int pageCount = 24;
    std::filesystem::path directory;
    std::string status;
    int selectedPage = 0;
    int zoomMode = 0;
    int imageWidth = 0;
    int imageHeight = 0;
    GLuint texture = 0;
    bool visible = false;
    bool vcs = true;
    bool pageChanged = false;
    bool focusRequested = false;
    bool resetScroll = false;
};
