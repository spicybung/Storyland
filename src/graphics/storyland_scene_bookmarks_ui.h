#pragma once

#include "src/storyland/storyland_atomic_io.h"
#include "src/storyland/storyland_mission_vm.h"
#include "vendors/nlohmann/json.hpp"
#include "imgui.h"
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

struct StorylandSceneBookmark {
    bool saved=false;
    std::array<float,3> eye{};
    std::array<float,3> target{};
};

class StorylandSceneBookmarksUi {
public:
    template<class View>
    void draw(const std::filesystem::path& directory,const std::array<float,3>& eye,
        const std::array<float,3>& target,View view) {
        if(directory!=directory_) load(directory);
        if(!ImGui::TreeNode("Scene bookmarks")) return;
        if(directory_.empty()) ImGui::TextDisabled("Open a game before saving a view.");
        for(size_t index=0;index<slots_.size();++index) {
            ImGui::PushID(static_cast<int>(index));
            ImGui::Text("%zu",index+1);
            ImGui::SameLine();
            ImGui::BeginDisabled(directory_.empty()||readOnly_);
            if(ImGui::Button("Save")) {
                auto old=slots_[index];
                slots_[index]={true,eye,target};
                if(!write()) slots_[index]=old;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!slots_[index].saved);
            if(ImGui::Button("View")) view(slots_[index].eye,slots_[index].target);
            ImGui::EndDisabled();
            if(slots_[index].saved) {
                ImGui::SameLine();
                ImGui::TextDisabled("%.1f, %.1f, %.1f",slots_[index].eye[0],slots_[index].eye[1],slots_[index].eye[2]);
            }
            ImGui::PopID();
        }
        if(!status_.empty()) ImGui::TextWrapped("%s",status_.c_str());
        ImGui::TreePop();
    }
private:
    void load(const std::filesystem::path& directory) {
        directory_=directory; slots_={}; status_.clear(); readOnly_=false;
        if(directory.empty()) return;
        const auto path=directory/"scene_bookmarks.json";
        std::error_code error;
        if(!std::filesystem::exists(path,error)) return;
        if(error||std::filesystem::file_size(path,error)>131072||error) {
            status_="Could not read scene bookmarks; existing file was preserved."; readOnly_=true; return;
        }
        try {
            std::ifstream input(path,std::ios::binary);
            if(!input) { status_="Could not open scene bookmarks; existing file was preserved."; readOnly_=true; return; }
            nlohmann::json json; input>>json;
            if(!json.is_object()||!json.contains("slots")||!json["slots"].is_array()) {
                status_="The scene bookmarks file has an invalid format and was preserved."; readOnly_=true; return;
            }
            for(size_t index=0;index<std::min(slots_.size(),json["slots"].size());++index) {
                const auto& row=json["slots"][index];
                if(row.is_null()) continue;
                if(!row.is_object()||!row.contains("eye")||!row.contains("target")) continue;
                const auto eye=row["eye"].get<std::array<float,3>>();
                const auto target=row["target"].get<std::array<float,3>>();
                bool finite=true;
                for(float value:eye) finite=finite&&std::isfinite(value);
                for(float value:target) finite=finite&&std::isfinite(value);
                if(finite) slots_[index]={true,eye,target};
            }
        } catch(const std::exception&) { slots_={}; readOnly_=true; status_="Could not read the saved views. The file has not been changed."; }
    }
    bool write() {
        try {
            std::error_code directoryError;
            std::filesystem::create_directories(directory_,directoryError);
            if(directoryError) { status_="Could not create the scene bookmarks directory."; return false; }
            nlohmann::json rows=nlohmann::json::array();
            for(const auto& slot:slots_) {
                if(!slot.saved) rows.push_back(nullptr);
                else rows.push_back({{"eye",slot.eye},{"target",slot.target}});
            }
            nlohmann::json root={{"version",1},{"slots",rows}};
            const auto text=root.dump(2);
            const std::vector<uint8_t> bytes(text.begin(),text.end());
            if(!storylandWriteFilesTransaction({{directory_/"scene_bookmarks.json",&bytes}},status_)) return false;
            status_="Bookmark saved."; return true;
        } catch(const std::exception& error) { status_=error.what(); return false; }
    }
    std::filesystem::path directory_;
    std::array<StorylandSceneBookmark,8> slots_{};
    std::string status_;
    bool readOnly_=false;
};

template<class Session>
void storylandDrawSessionSceneBookmarks(Session& session,const std::filesystem::path& directory) {
    static StorylandSceneBookmarksUi bookmarks;
    static const void* savedSession=nullptr;
    static bool viewing=false;
    static uint32_t lastGameMilliseconds=0;
    static StorylandMissionEnvironment::ScriptCamera savedCamera;
    if(savedSession!=&session||session.environment.gameMilliseconds<lastGameMilliseconds) {
        savedSession=&session; viewing=false;
    }
    lastGameMilliseconds=session.environment.gameMilliseconds;
    auto& camera=session.environment.camera;
    const std::array<float,3> eye=camera.active&&camera.positionSet?
        std::array<float,3>{camera.x,camera.y,camera.z}:
        std::array<float,3>{session.camera.eye.x,session.camera.eye.y,session.camera.eye.z};
    const std::array<float,3> target=camera.active&&camera.targetSet?
        std::array<float,3>{camera.targetX,camera.targetY,camera.targetZ}:
        std::array<float,3>{session.camera.target.x,session.camera.target.y,session.camera.target.z};
    bookmarks.draw(directory,eye,target,[&](const auto& newEye,const auto& newTarget) {
        if(!viewing) savedCamera=camera;
        viewing=true;
        camera={};camera.active=true;camera.positionSet=true;camera.targetSet=true;
        camera.x=newEye[0];camera.y=newEye[1];camera.z=newEye[2];
        camera.targetX=newTarget[0];camera.targetY=newTarget[1];camera.targetZ=newTarget[2];camera.upZ=1;
    });
    if(viewing&&ImGui::Button("Restore player camera")) {
        camera=savedCamera;
        if(!camera.active) camera.restoreRequested=true;
        viewing=false;
    }
}
