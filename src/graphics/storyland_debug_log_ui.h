#pragma once

#include "src/storyland/storyland_atomic_io.h"
#include "src/storyland/storyland_debug_log.h"
#include "imgui.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <iomanip>
#include <utility>
#include <filesystem>
#include <string>
#include <vector>

struct StorylandGraphicsLogStats {
    std::string backend, device, shader, tessellation;
    double simulationMs=-1, renderMs=-1, budgetMs=-1;
    int width=0, height=0;
    std::vector<std::pair<std::string,double>> stages;
    std::vector<std::pair<std::string,std::uint64_t>> counts;
};

class StorylandDebugLogUi {
public:
    void open() { open_=true; }
    bool isOpen() const {return open_;}
    void setGraphics(const StorylandGraphicsLogStats& stats) { graphics_=stats; }

    void draw(const std::filesystem::path& directory) {
        if(!open_)return;
        const ImVec2 display=ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowSize(ImVec2(std::min(760.0f,display.x*.9f),
            std::min(480.0f,display.y*.8f)),ImGuiCond_FirstUseEver);
        if(ImGui::Begin("Debug Log###StorylandDebugLog",&open_)) {
          if(ImGui::BeginTabBar("Debug log tabs")) {
           if(ImGui::BeginTabItem("Log")) {
            if(ImGui::Button("Clear"))storylandDebugLog().clear();
            ImGui::SameLine();
            if(ImGui::Button("Copy all")) {
                const auto text=StorylandDebugLog::format(storylandDebugLog().entries());
                ImGui::SetClipboardText(text.c_str());
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(directory.empty());
            if(ImGui::Button("Save log"))save(directory);
            ImGui::EndDisabled();
            if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)&&directory.empty())
                ImGui::SetTooltip("Open a game first to choose its settings folder.");
            ImGui::SameLine();ImGui::Checkbox("Follow",&follow_);
            ImGui::Checkbox("Info",&info_);ImGui::SameLine();
            ImGui::Checkbox("Warnings",&warnings_);ImGui::SameLine();
            ImGui::Checkbox("Errors",&errors_);
            filter_.Draw("Search");
            if(!status_.empty())ImGui::TextWrapped("%s",status_.c_str());
            if(ImGui::BeginChild("Log entries",ImVec2(0,0),true,ImGuiWindowFlags_HorizontalScrollbar)) {
                const auto entries=storylandDebugLog().entries();
                const size_t revision=storylandDebugLog().revision();
                for(const auto& entry:entries) {
                    if((entry.level==StorylandLogLevel::Info&&!info_)||
                        (entry.level==StorylandLogLevel::Warning&&!warnings_)||
                        (entry.level==StorylandLogLevel::Error&&!errors_))continue;
                    const std::string line="["+entry.time+"] ["+StorylandDebugLog::levelName(entry.level)+
                        "] ["+entry.source+"] "+entry.message;
                    if(!filter_.PassFilter(line.c_str()))continue;
                    const ImVec4 color=entry.level==StorylandLogLevel::Error?ImVec4(1,.45f,.4f,1):
                        entry.level==StorylandLogLevel::Warning?ImVec4(1,.8f,.35f,1):ImGui::GetStyleColorVec4(ImGuiCol_Text);
                    ImGui::PushStyleColor(ImGuiCol_Text,color);
                    ImGui::TextUnformatted(line.c_str());
                    ImGui::PopStyleColor();
                }
                if(follow_&&revision!=lastRevision_)ImGui::SetScrollHereY(1.0f);
                lastRevision_=revision;
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
           }
           if(ImGui::BeginTabItem("Graphics")) {
            drawGraphics();
            ImGui::EndTabItem();
           }
           ImGui::EndTabBar();
          }
        }
        ImGui::End();
    }

private:
    std::string graphicsText() const {
        std::ostringstream out;
        out << std::fixed << std::setprecision(2) << "Graphics / FPS\n";
        out << "FPS: " << ImGui::GetIO().Framerate << "\n";
        if(!graphics_.backend.empty()) out << "Backend: " << graphics_.backend << "\n";
        if(!graphics_.device.empty()) out << "Device: " << graphics_.device << "\n";
        if(!graphics_.shader.empty()) out << "Shader: " << graphics_.shader << "\n";
        if(!graphics_.tessellation.empty()) out << "Tessellation: " << graphics_.tessellation << "\n";
        if(frameCount_>0) {
            std::vector<float> recent(frameTimes_.begin(),frameTimes_.begin()+frameCount_);
            std::sort(recent.begin(),recent.end());
            out << "Recent 95th percentile frame: " << recent[(recent.size()-1)*95/100] << " ms\n";
            out << "Worst recent frame: " << recent.back() << " ms\n";
        }
        if(graphics_.width>0 && graphics_.height>0) out << "Viewport: " << graphics_.width << " x " << graphics_.height << "\n";
        if(graphics_.simulationMs>=0) out << "Simulation CPU: " << graphics_.simulationMs << " ms\n";
        if(graphics_.renderMs>=0) out << "Render/present CPU: " << graphics_.renderMs << " ms\n";
        if(graphics_.budgetMs>0) out << "Frame budget: " << graphics_.budgetMs << " ms\n";
        out << "Render stages are CPU submission time, not GPU time. Stages may overlap.\n";
        for(const auto& stage:graphics_.stages) out << stage.first << ": " << stage.second << " ms\n";
        for(const auto& count:graphics_.counts) out << count.first << ": " << count.second << "\n";
        return out.str();
    }
    void drawGraphics() {
        const float ms=ImGui::GetIO().DeltaTime*1000.0f;
        if(std::isfinite(ms) && ms>0) { frameTimes_[frameCursor_]=ms;frameCursor_=(frameCursor_+1)%frameTimes_.size();frameCount_=std::min(frameCount_+1,frameTimes_.size()); }
        ImGui::Text("%.1f FPS  |  %.2f ms/frame",ImGui::GetIO().Framerate,ms);
        if(frameCount_>1) ImGui::PlotLines("Frame time (ms)",frameTimes_.data(),int(frameCount_),frameCount_==frameTimes_.size()?int(frameCursor_):0,nullptr,0,100,ImVec2(0,80));
        ImGui::TextWrapped("CPU timings show work submitted by the main thread and may overlap. GPU execution is asynchronous and is not measured here.");
        if(ImGui::Button("Copy graphics details")) { const auto text=graphicsText();ImGui::SetClipboardText(text.c_str()); }
        ImGui::Separator();
        const auto text=graphicsText();ImGui::TextUnformatted(text.c_str());
    }
    void save(const std::filesystem::path& directory) {
        std::error_code error;
        std::filesystem::create_directories(directory,error);
        if(error) {status_="Could not create the game settings folder: "+error.message();return;}
        const auto stamp=std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        std::filesystem::path path;
        for(unsigned suffix=0;suffix<1000;++suffix) {
            path=directory/("Storyland-debug-"+std::to_string(stamp)+
                (suffix?"-"+std::to_string(suffix):std::string{})+".log");
            if(!std::filesystem::exists(path,error)&&!error)break;
            if(error) {status_="Could not check the log destination: "+error.message();return;}
            path.clear();
        }
        if(path.empty()) {status_="Could not choose a unique log filename.";return;}
        const std::string text=StorylandDebugLog::format(storylandDebugLog().entries())+"\n"+graphicsText();
        const std::vector<uint8_t> bytes(text.begin(),text.end());
        std::string failure;
        if(storylandWriteFilesTransaction({{path,&bytes}},failure))status_="Saved: "+path.u8string();
        else status_="Could not save the log: "+failure;
    }
    StorylandGraphicsLogStats graphics_;
    std::array<float,240> frameTimes_{};
    size_t frameCursor_=0,frameCount_=0;
    bool open_=false,follow_=true,info_=true,warnings_=true,errors_=true;
    size_t lastRevision_=0;
    std::string status_;
    ImGuiTextFilter filter_;
};
