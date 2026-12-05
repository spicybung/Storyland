#pragma once

#include "src/ps2/storyland_ps2_experimental.h"
#include "src/ps2/storyland_ps2_disc.h"
#include "src/ps2/storyland_ps2_iso_builder.h"
#include "src/ps2/storyland_ps2_debugger_ui.h"
#include "src/ps2/storyland_ps2_iop_debugger_ui.h"
#include "src/ps2/storyland_ps2_gs_scanout.h"
#include "imgui.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>

inline void storylandDrawPs2Experimental(bool& open,const std::filesystem::path& selectedGameRoot={}) {
    static StorylandPs2Experimental runtime;
    static std::array<char,4096> path{};
    static std::array<char,4096> biosPath{};
    static std::array<char,4096> workingNvmPath{};
    static std::array<char,4096> discPath{};
    static std::array<char,4096> gameDirectory{},outputIso{};
    static std::future<std::string> buildIso;
    static std::filesystem::path completedIso;
    if(gameDirectory[0]=='\0'&&!selectedGameRoot.empty()) {
        const auto text=selectedGameRoot.u8string();
        if(text.size()<gameDirectory.size())std::copy(text.begin(),text.end(),gameDirectory.begin());
    }
    static bool debuggerOpen=false, iopDebuggerOpen=false, previouslyPaused=false;
    static std::string diagnostic;
    if(runtime.running&&(open||debuggerOpen||iopDebuggerOpen))runtime.run(4096);
    if(runtime.debugger.paused&&!previouslyPaused&&runtime.loaded)debuggerOpen=true;
    previouslyPaused=runtime.debugger.paused;
    if(open) {
        ImGui::SetNextWindowSize(ImVec2(620,300),ImGuiCond_FirstUseEver);
        if(ImGui::Begin("PS2 emulation (in development)###StorylandPs2Experimental",&open)) {
            ImGui::TextWrapped("PS2 emulation is still in development. You can inspect and run small parts of a program, but games are not playable yet.");
            bool directStartup = runtime.directElfStartupEnabled;
            ImGui::BeginDisabled(runtime.running || runtime.biosBootActive || (runtime.loaded && runtime.cpu.cycles != 0));
            if (ImGui::Checkbox("Direct ELF startup helpers", &directStartup))
                runtime.setDirectElfStartupEnabled(directStartup);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Models initial thread/heap setup and nonblocking semaphore operations for direct ELF execution. BIOS boot and most kernel services are not emulated by this option.");
            if(ImGui::CollapsingHeader("Disc image")) {
                if(buildIso.valid() && buildIso.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
                    const auto result=buildIso.get();
                    if(result.empty()) {
                        const auto text=completedIso.u8string();
                        std::fill(discPath.begin(),discPath.end(),'\0');
                        if(text.size()<discPath.size())std::copy(text.begin(),text.end(),discPath.begin());
                        StorylandPs2Disc disc;
                        std::vector<std::uint8_t> executable;
                        std::string bootPath,error;
                        if(disc.open(completedIso,error) && disc.bootExecutable(executable,bootPath,error) &&
                           runtime.loadElf(executable,error)) {
                            diagnostic="ISO created and its startup program loaded. Reading from the disc during play is not supported yet.";
                            runtime.status="Loaded "+bootPath+" from ISO. Reading from the disc during play is not supported yet.";
                            debuggerOpen=true;
                        } else diagnostic="ISO created, but its executable could not be loaded: "+error;
                    } else diagnostic=result;
                }
                ImGui::InputText("Game folder",gameDirectory.data(),gameDirectory.size());
                ImGui::InputText("Save new ISO as",outputIso.data(),outputIso.size());
                ImGui::BeginDisabled(buildIso.valid());
                if(ImGui::Button("Build ISO")) {
                    const auto source=std::filesystem::u8path(gameDirectory.data());
                    const auto output=std::filesystem::u8path(outputIso.data());
                    completedIso=output;
                    diagnostic="Building ISO...";
                    buildIso=std::async(std::launch::async,[source,output](){
                        std::string error;
                        try {if(!storylandPs2BuildIso(source,output,error))return error;}
                        catch(const std::exception& e) {return std::string("Could not build ISO: ")+e.what();}
                        return std::string();
                    });
                }
                ImGui::EndDisabled();
                ImGui::InputText("ISO file",discPath.data(),discPath.size());
                ImGui::TextWrapped("Open a standard PS2 ISO to load its startup program. This does not start a playable game.");
                if(ImGui::Button("Load startup program")) {
                    StorylandPs2Disc disc;
                    std::vector<std::uint8_t> executable;
                    std::string bootPath;
                    if(disc.open(std::filesystem::u8path(discPath.data()),diagnostic) &&
                       disc.bootExecutable(executable,bootPath,diagnostic) &&
                       runtime.loadElf(executable,diagnostic)) {
                        runtime.status="Loaded "+bootPath+" from ISO. Reading from the disc during play is not supported yet.";
                        debuggerOpen=true;
                    }
                }
            }
            ImGui::InputText("PS2 program file (ELF)",path.data(),path.size());
            if(ImGui::Button("Load ELF")) {
                std::error_code ec;
                const auto filePath=std::filesystem::u8path(path.data());
                const auto length=std::filesystem::file_size(filePath,ec);
                if(ec||length==0||length>128u*1024u*1024u)diagnostic="The ELF cannot be read or exceeds 128 MiB.";
                else {
                    std::ifstream input(filePath,std::ios::binary);
                    std::vector<std::uint8_t> bytes(size_t(length),0);
                    if(!input||!input.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())))
                        diagnostic="Could not read the ELF file.";
                    else if(runtime.loadElf(bytes,diagnostic))debuggerOpen=true;
                }
            }
            if(ImGui::CollapsingHeader("Console startup files (BIOS, optional)")) {
                ImGui::InputText("BIOS file",biosPath.data(),biosPath.size());
                ImGui::InputText("Settings file copy (NVM, optional)",workingNvmPath.data(),workingNvmPath.size());
                ImGui::TextWrapped("Keep the matching NVM and MEC files beside the BIOS. You can create a separate copy of the settings file. The console does not use these settings yet.");
                if(ImGui::Button("Load BIOS")) {
                    runtime.loadBiosFiles(std::filesystem::u8path(biosPath.data()),{},diagnostic);
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(!biosPath[0]||!workingNvmPath[0]);
                if(ImGui::Button("Load BIOS and settings copy"))
                    runtime.loadBiosFiles(std::filesystem::u8path(biosPath.data()),
                        std::filesystem::u8path(workingNvmPath.data()),diagnostic);
                ImGui::EndDisabled();
                if(runtime.bus.biosLoaded())ImGui::Text("NVM: %s  MEC: %s  ROM1: %s  ROM2: %s",
                    runtime.biosFiles.hasNvm?"loaded":"missing",runtime.biosFiles.hasMec?"loaded":"missing",
                    runtime.biosFiles.hasRom1?"found":"missing",runtime.biosFiles.hasRom2?"found":"missing");
                ImGui::SameLine();
                ImGui::BeginDisabled(!runtime.bus.biosLoaded());
                if(ImGui::Button("Reset to BIOS")&&runtime.resetToBios(diagnostic))debuggerOpen=true;
                ImGui::EndDisabled();
            }
            ImGui::BeginDisabled(!runtime.loaded||runtime.cpu.halted);
            ImGui::SameLine();
            if(runtime.running) {if(ImGui::Button("Pause"))runtime.pause();}
            else if(ImGui::Button("Run"))runtime.resume();
            if(runtime.cpu.directElfHandlerActive())
                ImGui::Text("Guest syscall handler: %llu instructions",
                    static_cast<unsigned long long>(runtime.cpu.directElfHandlerInstructions()));
            ImGui::SameLine();
            if(ImGui::Button("Step main processor"))runtime.step();
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!runtime.loaded);
            if(ImGui::Button("Main processor debugger"))debuggerOpen=true;
            ImGui::EndDisabled();
            if(ImGui::Button("Input/output processor debugger"))iopDebuggerOpen=true;
            ImGui::BeginDisabled(runtime.running || !runtime.biosBootActive);
            bool coScheduleIop=runtime.coScheduleIop;
            if(ImGui::Checkbox("Run both processors (in development)",&coScheduleIop))runtime.setCoScheduleIop(coScheduleIop);
            ImGui::EndDisabled();
            if(runtime.coScheduleIop)ImGui::TextWrapped("Runs both processors together with approximate timing. Step main processor advances only the main processor.");
            ImGui::BeginDisabled(runtime.running);
            int gsTiming=int(runtime.bus.gsTimingMode());
            const char* gsTimingOptions[]={"Disabled", "NTSC", "PAL"};
            if(ImGui::Combo("Video timing (in development)",&gsTiming,gsTimingOptions,3))
                runtime.bus.setGsTimingMode(StorylandPs2GsTiming::Mode(gsTiming));
            ImGui::EndDisabled();
            if(gsTiming!=0)ImGui::TextWrapped("Video timing is approximate. Custom video modes and exact hardware timing are not supported yet.");
            ImGui::BeginDisabled(runtime.running);
            bool cxd9611Enabled=runtime.cxd9611Enabled;
            if(ImGui::Checkbox("CXD9611 hardware support (in development)",&cxd9611Enabled))runtime.setCxd9611Enabled(cxd9611Enabled);
            ImGui::EndDisabled();
            if(cxd9611Enabled)ImGui::TextWrapped("Use only for programs that require CXD9611 hardware. Support is incomplete; the full device is not emulated.");
            ImGui::BeginDisabled(runtime.running);
            bool rdramCompatEnabled=runtime.rdramCompatEnabled;
            if(ImGui::Checkbox("Memory startup support (in development)",&rdramCompatEnabled))runtime.setRdramCompatEnabled(rdramCompatEnabled);
            ImGui::EndDisabled();
            if(rdramCompatEnabled)ImGui::TextWrapped("Provides basic memory startup behavior. Some hardware settings and exact timing are not supported yet.");
            ImGui::BeginDisabled(runtime.running);
            bool dveCompatEnabled=runtime.dveCompatEnabled;
            if(ImGui::Checkbox("Video encoder startup support (experimental)",&dveCompatEnabled))runtime.setDveCompatEnabled(dveCompatEnabled);
            ImGui::EndDisabled();
            if(dveCompatEnabled)ImGui::TextWrapped("Provides a limited video encoder controller model for startup experiments. Hardware behavior and timing are not verified.");
            if(ImGui::CollapsingHeader("Console text output (in development)")) {
                ImGui::TextWrapped("Shows text sent by the main processor. Transmission timing is approximate; receiving data is not supported yet.");
                if(ImGui::Button("Read pending output"))runtime.bus.sio().drainTransmit(StorylandPs2Sio::FifoCapacity);
                ImGui::SameLine();
                if(ImGui::Button("Clear output"))runtime.bus.sio().clearOutput();
                if(runtime.bus.sio().droppedOutputBytes())ImGui::Text("Additional serial output was dropped because the log is full.");
                const auto& serialOutput=runtime.bus.sio().output();
                if(!serialOutput.empty()) {
                    const auto* begin=reinterpret_cast<const char*>(serialOutput.data());
                    ImGui::TextUnformatted(begin,begin+serialOutput.size());
                }
            }
            if(ImGui::CollapsingHeader("Graphics preview (in development)")) {
                ImGui::TextWrapped("Shows the current picture from graphics memory. Some video modes show only alternate lines; full frame reconstruction is not supported yet.");
                if(ImGui::Button("Send graphics commands")) {
                    const auto result=runtime.bus.pumpGifDma(4096);
                    if(result==StorylandPs2GifDma::Result::Blocked ||
                       result==StorylandPs2GifDma::Result::Unsupported ||
                       result==StorylandPs2GifDma::Result::BusError) {
                        diagnostic=runtime.bus.gifDmaError();
                        if(!runtime.gsVram.error().empty())diagnostic+=" "+runtime.gsVram.error();
                    } else diagnostic.clear();
                }
                ImGui::SameLine();
                if(ImGui::Button("Send geometry commands")) {
                    const auto result=runtime.bus.pumpVif1Dma(4096);
                    if(result==StorylandPs2Vif1Dma::Result::Blocked ||
                       result==StorylandPs2Vif1Dma::Result::Unsupported ||
                       result==StorylandPs2Vif1Dma::Result::BusError) {
                        diagnostic=runtime.bus.vif1DmaError();
                        if(!runtime.bus.vif1().error().empty())diagnostic+=" "+runtime.bus.vif1().error();
                    } else diagnostic.clear();
                }
                static int frameWidth=64,frameHeight=64;
                ImGui::SliderInt("Preview width",&frameWidth,1,256);
                ImGui::SliderInt("Preview height",&frameHeight,1,256);
                std::vector<std::uint32_t> pixels;
                StorylandPs2GsScanout::Registers gsRegisters;
                std::string scanoutError;
                bool scanoutReady=StorylandPs2GsScanout::readRegisters(runtime.bus,gsRegisters);
                if(scanoutReady && (gsRegisters.smode2&1u) &&
                   runtime.bus.gsTimingMode()==StorylandPs2GsTiming::Mode::Disabled) {
                    scanoutReady=false;
                    scanoutError="Choose a video timing mode to preview a picture with alternate scan lines.";
                }
                if(scanoutReady) {
                    const std::uint64_t display=(gsRegisters.pmode&1u)?gsRegisters.display1:gsRegisters.display2;
                    const unsigned x=unsigned(display&4095u),y=unsigned((display>>12)&2047u);
                    scanoutReady=StorylandPs2GsScanout::render(runtime.gsVram,gsRegisters,
                        {x,y,unsigned(frameWidth),unsigned(frameHeight)},pixels,scanoutError);
                }
                if(scanoutReady) {
                    const ImVec2 origin=ImGui::GetCursorScreenPos();
                    constexpr float scale=2.0f;
                    auto* draw=ImGui::GetWindowDrawList();
                    for(int y=0;y<frameHeight;++y) {
                        int x=0;
                        while(x<frameWidth) {
                            const auto color=pixels[std::size_t(y)*frameWidth+x]|0xff000000u;
                            int end=x+1;
                            while(end<frameWidth && (pixels[std::size_t(y)*frameWidth+end]|0xff000000u)==color)++end;
                            draw->AddRectFilled(ImVec2(origin.x+x*scale,origin.y+y*scale),
                                ImVec2(origin.x+end*scale,origin.y+(y+1)*scale),color);
                            x=end;
                        }
                    }
                    ImGui::Dummy(ImVec2(frameWidth*scale,frameHeight*scale));
                } else if(!scanoutError.empty())ImGui::TextWrapped("%s",scanoutError.c_str());
                else ImGui::TextUnformatted("The graphics settings needed for this preview are not available.");
            }
            if(!runtime.status.empty())ImGui::TextWrapped("%s",runtime.status.c_str());
            if(!diagnostic.empty())ImGui::TextWrapped("%s",diagnostic.c_str());
            if(!runtime.bus.vif1().error().empty())ImGui::TextWrapped("VIF1: %s",runtime.bus.vif1().error().c_str());
            if(runtime.cpu.halted&&!runtime.cpu.error.empty())ImGui::TextWrapped("%s",runtime.cpu.error.c_str());
        }
        ImGui::End();
    }
    storylandDrawPs2CpuDebugger(debuggerOpen,runtime.cpu,runtime.bus,runtime.debugger,runtime.running);
    storylandDrawPs2IopDebugger(iopDebuggerOpen,runtime);
    if(!open&&!debuggerOpen&&!iopDebuggerOpen&&runtime.running) {
        runtime.pause();
        previouslyPaused=true;
        runtime.status="Emulation paused because its windows were closed.";
    }
}
