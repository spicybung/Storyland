#pragma once
#include "src/storyland/storyland_script_report.h"
#include <imgui.h>

class StorylandScriptLogPopup {
public:
    void request() {manual=true;}
    bool isOpen() const {return showing;}
    void draw(const StorylandMissionVm& mission,const StorylandMissionProgram& program,
        const StorylandMissionEnvironment& world,const std::filesystem::path& directory) {
        const auto failure=storylandScriptFailureKey(mission,program);
        const bool newFailure=!failure.empty() && failure!=lastFailure;
        lastFailure=failure;
        if(newFailure||manual) {
            failedSnapshot=newFailure;
            snapshot=storylandScriptReport(mission,program,world);
            saved.clear();error.clear();
            ImGui::OpenPopup("Script report###StorylandScriptLog");
            showing=true;
            manual=false;
        }
        if(ImGui::BeginPopupModal("Script report###StorylandScriptLog",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("%s",failedSnapshot?"The game script stopped. Save a report to help find the cause?":
                "Save a report of what the game scripts are doing?");
            if(!failure.empty()&&!mission.diagnostic.empty()&&ImGui::TreeNode("Details")) {
                ImGui::TextWrapped("%s",mission.diagnostic.c_str());
                ImGui::TreePop();
            }
            if(ImGui::Button("Save report"))storylandWriteScriptReport(directory,snapshot,saved,error);
            ImGui::SameLine();
            if(ImGui::Button("Close")) {showing=false;ImGui::CloseCurrentPopup();}
            if(!saved.empty())ImGui::TextWrapped("Saved: %s",saved.u8string().c_str());
            if(!error.empty())ImGui::TextWrapped("%s",error.c_str());
            ImGui::EndPopup();
        }
    }
private:
    bool manual=false,showing=false,failedSnapshot=false;
    std::string lastFailure,snapshot,error;
    std::filesystem::path saved;
};
