#pragma once

#include "src/storyland/storyland_mission_program.h"
#include "src/storyland/storyland_scm_debugger.h"
#include "src/storyland/storyland_scm_workbench.h"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

// This is an SCM interpreter view, not a PS2/PSP machine-code debugger.
inline void storylandDrawScmDebugger(bool& open, StorylandMissionProgram& program,
    StorylandMissionVm& foreground, const StorylandScmFile& source) {
    if(!open)return;
    static StorylandScmWorkbench workbench;
    static const void* lastBytes=nullptr;
    static size_t lastSize=0, selectedOffset=0;
    static StorylandVcsOpcodePlatform lastPlatform=StorylandVcsOpcodePlatform::Ps2;
    static int selectedThread=0;
    static bool focusCurrent=false;
    static char address[32]="";
    static std::string message;
    const auto& bytes=source.rawBytes();
    if(!bytes.empty()&&(lastBytes!=bytes.data()||lastSize!=bytes.size()||
        lastPlatform!=foreground.vcsOpcodePlatform)) {
        lastBytes=bytes.data();lastSize=bytes.size();
        lastPlatform=foreground.vcsOpcodePlatform;
        storylandScmDebugger.breakpoints.clear();
        if(!workbench.load(source,message,foreground.vcsOpcodePlatform))workbench.clear();
    }
    std::vector<const StorylandMissionVm*> threads;
    if(program.active())program.visitThreads(foreground,[&](const StorylandMissionVm& thread) {
        if(thread.state!=StorylandMissionState::Idle)threads.push_back(&thread);
    });
    else if(foreground.state!=StorylandMissionState::Idle)threads.push_back(&foreground);
    if(storylandScmDebugger.paused&&storylandScmDebugger.stoppedThread) {
        const auto stopped=std::find(threads.begin(),threads.end(),storylandScmDebugger.stoppedThread);
        if(stopped!=threads.end())selectedThread=int(stopped-threads.begin());
        else storylandScmDebugger.resetSession();
    }
    if(selectedThread<0||size_t(selectedThread)>=threads.size())selectedThread=0;
    const StorylandMissionVm* selected=threads.empty()?nullptr:threads[size_t(selectedThread)];
    ImGui::SetNextWindowSize(ImVec2(980,600),ImGuiCond_FirstUseEver);
    if(ImGui::Begin("Script debugger###StorylandScmDebugger",&open)) {
        ImGui::TextUnformatted("Game script commands and file positions");
        ImGui::Checkbox("Record script commands in Log",&storylandScmDebugger.trace);
        if(threads.empty())ImGui::TextDisabled("Start a game or mission to inspect its scripts.");
        if(selected&&ImGui::BeginCombo("Running script",selected->scriptName.empty()?"Unnamed script":selected->scriptName.c_str())) {
            for(size_t i=0;i<threads.size();++i) {
                const std::string label=(threads[i]->scriptName.empty()?"Unnamed script":threads[i]->scriptName)+
                    "##thread"+std::to_string(i);
                if(ImGui::Selectable(label.c_str(),int(i)==selectedThread))selectedThread=int(i);
            }
            ImGui::EndCombo();
        }
        selected=threads.empty()?nullptr:threads[size_t(selectedThread)];
        const size_t current=selected?(selected->wholeScm?selected->pc:size_t(selected->fileOffset)+selected->pc):0;
        ImGui::BeginDisabled(!selected);
        if(!storylandScmDebugger.paused) {
            if(ImGui::Button("Pause scripts"))storylandScmDebugger.pause(selected,current);
        } else {
            if(ImGui::Button("Continue"))storylandScmDebugger.resume();
            ImGui::SameLine();
            if(ImGui::Button("Next command")) {
                if(program.active()) {
                    if(!program.debuggerStep(foreground,selected))message="The selected thread cannot advance while waiting or stopped.";
                    else message.clear();
                } else if(selected==&foreground) {
                    storylandScmDebugger.stoppedThread=&foreground;
                    storylandScmDebugger.stepPending=true;
                    const size_t before=foreground.instructions;
                    foreground.tick(0,false);
                    storylandScmDebugger.stepPending=false;
                    storylandScmDebugger.stoppedOffset=foreground.wholeScm?foreground.pc:size_t(foreground.fileOffset)+foreground.pc;
                    if(foreground.instructions==before)message="The selected thread cannot advance while waiting or stopped.";
                    else message.clear();
                }
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextUnformatted(storylandScmDebugger.paused?"Paused":"Running");
        if(selected) {ImGui::SameLine();ImGui::Text("Current command: 0x%08zX",current);}
        if(!message.empty())ImGui::TextWrapped("%s",message.c_str());
        if(workbench.loaded()&&!workbench.scopes().empty()) {
            int scope=int(workbench.selectedScope());
            if(ImGui::BeginCombo("Script",workbench.scopes()[size_t(scope)].name.c_str())) {
                for(size_t i=0;i<workbench.scopes().size();++i) {
                    const auto label=workbench.scopes()[i].name+"##scope"+std::to_string(i);
                    if(ImGui::Selectable(label.c_str(),i==workbench.selectedScope()))workbench.selectScope(i,message);
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if(selected&&ImGui::Button("Go to current command")) {
                if(workbench.selectOffset(current,message)) {
                    selectedOffset=current;
                    focusCurrent=true;
                }
            }
            if(ImGui::BeginTable("Debugger columns",2,ImGuiTableFlags_BordersInnerV|ImGuiTableFlags_Resizable)) {
                ImGui::TableSetupColumn("Commands",ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Pause points",ImGuiTableColumnFlags_WidthFixed,210);
                ImGui::TableNextRow();ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("Commands",ImVec2(0,0),ImGuiChildFlags_Borders);
                const auto& rows=workbench.instructions();
                if(focusCurrent) {
                    const auto row=std::find_if(rows.begin(),rows.end(),[&](const auto& item) {
                        return item.offset==selectedOffset;
                    });
                    if(row!=rows.end())ImGui::SetScrollY(float(row-rows.begin())*ImGui::GetTextLineHeightWithSpacing());
                    focusCurrent=false;
                }
                ImGuiListClipper clipper;clipper.Begin(int(rows.size()));
                while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i) {
                    const auto& row=rows[size_t(i)];
                    char prefix[48];std::snprintf(prefix,sizeof(prefix),"%c %08zX  %04X  ",
                        row.offset==current&&selected?'>':' ',row.offset,row.opcode);
                    const std::string label=std::string(prefix)+row.hex+"  "+row.text+"##instruction"+std::to_string(row.offset);
                    if(ImGui::Selectable(label.c_str(),selectedOffset==row.offset))selectedOffset=row.offset;
                }
                ImGui::EndChild();ImGui::TableSetColumnIndex(1);
                ImGui::Text("Selected: 0x%08zX",selectedOffset);
                if(ImGui::Button("Pause here on/off")) {
                    if(!storylandScmDebugger.breakpoints.erase(selectedOffset))storylandScmDebugger.breakpoints.insert(selectedOffset);
                }
                ImGui::InputText("File position (hex)",address,sizeof(address),ImGuiInputTextFlags_CharsHexadecimal);
                if(ImGui::Button("Add pause point")&&address[0]) {
                    unsigned long long parsed=0;
                    if(std::sscanf(address,"%llx",&parsed)==1&&parsed<bytes.size())storylandScmDebugger.breakpoints.insert(size_t(parsed));
                    else message="Address is outside the loaded script.";
                }
                ImGui::SeparatorText("Pause at these commands");
                for(auto it=storylandScmDebugger.breakpoints.begin();it!=storylandScmDebugger.breakpoints.end();) {
                    const size_t offset=*it;char label[64];
                    std::snprintf(label,sizeof(label),"0x%08zX  remove##%zu",offset,offset);
                    if(ImGui::SmallButton(label))it=storylandScmDebugger.breakpoints.erase(it);else ++it;
                }
                ImGui::EndTable();
            }
        } else ImGui::TextDisabled("Open MAIN.SCM to inspect its commands.");
    }
    ImGui::End();
    // Do not leave the game frozen with no visible way to resume it.
    if(!open&&storylandScmDebugger.paused)storylandScmDebugger.resume();
}
