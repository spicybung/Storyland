#pragma once

#include "src/ps2/storyland_ps2_debugger.h"
#include "imgui.h"
#include <cstdio>
#include <string>

// Only pass an active Storyland EE interpreter here; external PCSX2 state is
// intentionally not represented by this window.
inline void storylandDrawPs2CpuDebugger(bool& open,StorylandPs2Ee& cpu,
    StorylandPs2Bus& bus,StorylandPs2Debugger& debugger,bool& running) {
    if(!open)return;
    static uint32_t selected=0;
    static bool haveSelection=false;
    static char addressText[16]="";
    ImGui::SetNextWindowSize(ImVec2(1000,650),ImGuiCond_FirstUseEver);
    if(ImGui::Begin("PS2 main processor debugger###StorylandPs2EeDebugger",&open)) {
        ImGui::Text("PC: %08X   Instructions: %llu   %s",cpu.pc,
            static_cast<unsigned long long>(cpu.cycles),cpu.halted?"Halted":running?"Running":"Paused");
        if(cpu.halted&&!cpu.error.empty())ImGui::TextWrapped("%s",cpu.error.c_str());
        if(!running) {
            ImGui::BeginDisabled(cpu.halted);
            if(ImGui::Button("Continue")) {debugger.resume();running=true;}
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(cpu.halted);
            if(ImGui::Button("Step instruction")) {
                debugger.requestStep();
                debugger.runInstruction(cpu,bus);
            }
            ImGui::EndDisabled();
        } else if(ImGui::Button("Pause")) {debugger.pause(cpu.pc);running=false;}
        ImGui::SameLine();
        ImGui::Checkbox("Record executed instructions",&debugger.recordTrace);
        ImGui::SameLine();
        ImGui::Checkbox("Send instruction history to Log",&debugger.sendTraceToLog);
        ImGui::TextDisabled("Shows instructions run by Storyland. PS2 emulation is still in development.");
        if(ImGui::BeginTable("EE debugger",2,ImGuiTableFlags_Resizable|ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("Instructions",ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Pause points and registers",ImGuiTableColumnFlags_WidthFixed,300);
            ImGui::TableNextRow();ImGui::TableSetColumnIndex(0);
            ImGui::BeginChild("EE instructions",ImVec2(0,270),ImGuiChildFlags_Borders);
            const uint32_t first=cpu.pc>=64?cpu.pc-64:0;
            for(unsigned index=0;index<48;++index) {
                const uint64_t candidate=uint64_t(first)+uint64_t(index)*4;
                if(candidate>UINT32_MAX)break;
                const uint32_t pc=uint32_t(candidate);
                uint32_t instruction=0;
                if(!cpu.inspectInstruction(bus,pc,instruction))continue;
                const auto found=debugger.breakpoints.find(pc);
                const char marker=found!=debugger.breakpoints.end()&&found->second?'*':' ';
                char line[80];std::snprintf(line,sizeof(line),"%c%c %08X  %08X  ",pc==cpu.pc?'>':' ',marker,pc,instruction);
                const std::string label=std::string(line)+storylandPs2InstructionText(pc,instruction)+"##ee"+std::to_string(pc);
                if(ImGui::Selectable(label.c_str(),haveSelection&&selected==pc)){selected=pc;haveSelection=true;}
            }
            ImGui::EndChild();
            if(ImGui::CollapsingHeader("Executed instruction log",ImGuiTreeNodeFlags_DefaultOpen)) {
                if(ImGui::Button("Clear history"))debugger.trace.clear();
                ImGui::BeginChild("EE trace",ImVec2(0,180),ImGuiChildFlags_Borders);
                for(const auto& entry:debugger.trace) {
                    if(entry.fetched)ImGui::Text("%08X  %08X  %s%s",entry.pc,entry.instruction,
                        storylandPs2InstructionText(entry.pc,entry.instruction).c_str(),entry.completed?"":"  [halted]");
                    else ImGui::Text("%08X  [instruction fetch exception]",entry.pc);
                }
                ImGui::EndChild();
            }
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("Selected: %s",haveSelection?"instruction":"none");
            ImGui::BeginDisabled(!haveSelection);
            if(ImGui::Button("Enable or disable selected")) {
                const auto found=debugger.breakpoints.find(selected);
                if(found==debugger.breakpoints.end())debugger.breakpoints[selected]=true;
                else debugger.breakpoints.erase(found);
            }
            ImGui::EndDisabled();
            ImGui::InputText("Hex address",addressText,sizeof(addressText),ImGuiInputTextFlags_CharsHexadecimal);
            if(ImGui::Button("Add pause point")&&addressText[0]) {
                unsigned address=0;
                if(std::sscanf(addressText,"%x",&address)==1&&(address&3)==0)
                    debugger.breakpoints[uint32_t(address)]=true;
            }
            ImGui::SeparatorText("Pause points");
            for(auto it=debugger.breakpoints.begin();it!=debugger.breakpoints.end();) {
                ImGui::PushID(int(it->first));
                char label[24];std::snprintf(label,sizeof(label),"%08X",it->first);
                ImGui::Checkbox(label,&it->second);ImGui::SameLine();
                const bool remove=ImGui::SmallButton("Remove");
                ImGui::PopID();
                if(remove)it=debugger.breakpoints.erase(it);else ++it;
            }
            if(ImGui::CollapsingHeader("Registers")) {
                for(size_t index=0;index<cpu.gpr.size();++index)
                    ImGui::Text("r%-2zu %016llX %016llX",index,
                        static_cast<unsigned long long>(cpu.gpr[index].hi),
                        static_cast<unsigned long long>(cpu.gpr[index].lo));
                ImGui::Text("HI %016llX",static_cast<unsigned long long>(cpu.hi));
                ImGui::Text("LO %016llX",static_cast<unsigned long long>(cpu.lo));
                ImGui::Text("HI1 %016llX",static_cast<unsigned long long>(cpu.hi1));
                ImGui::Text("LO1 %016llX",static_cast<unsigned long long>(cpu.lo1));
                ImGui::Text("SA %u",unsigned(cpu.shiftAmount));
            }
            if(ImGui::CollapsingHeader("System control registers (COP0)")) {
                ImGui::Text("Status   %08X",cpu.cop0Status);
                ImGui::Text("Cause    %08X",cpu.cop0Cause);
                ImGui::Text("EPC      %08X",cpu.cop0Epc);
                ImGui::Text("BadVAddr %08X",cpu.cop0BadVAddr);
            }
            if(ImGui::CollapsingHeader("Floating-point registers (COP1)")) {
                for(size_t index=0;index<cpu.fpu.fpr.size();++index)
                    ImGui::Text("f%-2zu %08X",index,cpu.fpu.fpr[index]);
                ImGui::Text("ACC   %08X",cpu.fpu.accumulator);
                ImGui::Text("FCR31 %08X",cpu.fpu.control31);
            }
            ImGui::EndTable();
        }
    }
    ImGui::End();
}
