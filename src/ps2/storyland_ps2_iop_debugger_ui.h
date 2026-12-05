#pragma once

#include "storyland_ps2_experimental.h"
#include "imgui.h"

inline void storylandDrawPs2IopDebugger(bool& open,StorylandPs2Experimental& runtime) {
    if(!open)return;
    ImGui::SetNextWindowSize(ImVec2(780,520),ImGuiCond_FirstUseEver);
    if(ImGui::Begin("PS2 input/output processor debugger###StorylandPs2IopDebugger",&open)) {
        auto& cpu=runtime.iop;
        auto& bus=runtime.iopBus;
        auto& debugger=runtime.iopDebugger;
        ImGui::TextWrapped("Pause emulation to run this processor one step at a time. Running both processors together is still in development. Hardware support and loading IRX programs are incomplete.");
        ImGui::BeginDisabled(!bus.biosLoaded() || runtime.running);
        if(ImGui::Button("Reset processor")) {
            bus.reset();cpu.reset();debugger.reset();
        }
        ImGui::SameLine();
        if(ImGui::Button("Run one instruction")) {
            debugger.requestStep();debugger.runInstruction(cpu,bus);
        }
        ImGui::SameLine();
        if(ImGui::Button("Run up to 1,024 instructions")) {
            debugger.resume();
            for(unsigned i=0;i<1024;++i) {
                const auto result=debugger.runInstruction(cpu,bus);
                if(result!=StorylandPs2IopDebugger::Result::Executed) {
                    if(result==StorylandPs2IopDebugger::Result::Exception)debugger.pause(cpu.state().pc);
                    break;
                }
            }
        }
        ImGui::EndDisabled();
        if(!bus.biosLoaded())ImGui::TextUnformatted("Load a BIOS in the PS2 EE window before resetting the IOP.");
        ImGui::Checkbox("Record instruction history",&debugger.recordTrace);
        ImGui::SameLine();ImGui::Checkbox("Send instruction history to Log",&debugger.sendTraceToLog);
        ImGui::Text("PC %08X  Next %08X  Instructions %llu  HI %08X  LO %08X",
            cpu.state().pc,cpu.state().nextPc,static_cast<unsigned long long>(cpu.state().instructions),
            cpu.state().hi,cpu.state().lo);
        if(cpu.state().faultAddress)ImGui::Text("Last unavailable address: %08X",cpu.state().faultAddress);
        if(ImGui::TreeNode("Registers")) {
            for(int row=0;row<8;++row)ImGui::Text("r%02d %08X   r%02d %08X   r%02d %08X   r%02d %08X",
                row,cpu.state().registers[std::size_t(row)],row+8,cpu.state().registers[std::size_t(row+8)],
                row+16,cpu.state().registers[std::size_t(row+16)],row+24,cpu.state().registers[std::size_t(row+24)]);
            ImGui::TreePop();
        }
        static std::uint32_t address=0xbfc00000u;
        ImGui::InputScalar("Breakpoint address",ImGuiDataType_U32,&address,nullptr,nullptr,"%08X",ImGuiInputTextFlags_CharsHexadecimal);
        if(ImGui::Button("Add pause point"))debugger.breakpoints[address]=true;
        ImGui::SameLine();if(ImGui::Button("Remove pause point"))debugger.breakpoints.erase(address);
        ImGui::SameLine();if(ImGui::Button("Clear history"))debugger.trace.clear();
        ImGui::Columns(2,"iop_debug_columns",true);
        ImGui::TextUnformatted("Executed instructions");
        ImGui::BeginChild("iop_trace",ImVec2(0,0),true);
        for(const auto& entry:debugger.trace) {
            if(!entry.fetched) {ImGui::Text("%08X  [fetch unavailable]",entry.pc);continue;}
            const auto text=entry.result==StorylandPs2Iop::Result::UnsupportedInstruction?std::string("[unsupported]"):
                (entry.instruction==0x42000010u?std::string("rfe"):storylandPs2InstructionText(entry.pc,entry.instruction));
            ImGui::Text("%08X  %08X  %s",entry.pc,entry.instruction,text.c_str());
        }
        ImGui::EndChild();
        ImGui::NextColumn();
        ImGui::TextUnformatted("Pause points");
        for(auto& entry:debugger.breakpoints) {
            ImGui::PushID(static_cast<int>(entry.first));
            ImGui::Checkbox("##enabled",&entry.second);ImGui::SameLine();ImGui::Text("%08X",entry.first);
            ImGui::PopID();
        }
        ImGui::Columns(1);
    }
    ImGui::End();
}
