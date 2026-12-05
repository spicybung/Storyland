#pragma once

#include "src/ps2/storyland_ps2_debugger.h"
#include "src/ps2/storyland_ps2_elf.h"
#include "src/ps2/storyland_ps2_gs_vram.h"
#include "src/ps2/storyland_ps2_iop_debugger.h"
#include "src/ps2/storyland_ps2_bios_files.h"
#include <algorithm>
#include <string>
#include <vector>

// An experimental instruction-execution harness, not a complete PS2.
class StorylandPs2Experimental {
public:
    StorylandPs2Sif sif;
    StorylandPs2Bus bus;
    StorylandPs2GsVram gsVram;
    StorylandPs2Ee cpu;
    StorylandPs2Debugger debugger;
    StorylandPs2IopBus iopBus;
    StorylandPs2Iop iop;
    StorylandPs2IopDebugger iopDebugger;
    StorylandPs2ElfImage image;
    StorylandPs2BiosFiles biosFiles;
    std::string status;
    bool loaded=false;
    bool running=false;
    bool coScheduleIop=false;
    bool biosBootActive=false;
    bool directElfStartupEnabled=false;
    bool cxd9611Enabled=false;
    bool rdramCompatEnabled=false;
    bool dveCompatEnabled=false;
    unsigned eeSinceIop=0;
    bool iopInstructionDue=false;
    unsigned eeCyclesForGs=0;

    StorylandPs2Experimental() {
        bus.attachSif(&sif);
        bus.attachIopBus(&iopBus);
        iopBus.attachSif(&sif);
        bus.gifFifo().setConsumer([this](const auto& events) {return gsVram.consume(events);});
        bus.setGsResetHandler([this]() {gsVram.resetStatePreservingVram();});
    }
    StorylandPs2Experimental(const StorylandPs2Experimental&)=delete;
    StorylandPs2Experimental& operator=(const StorylandPs2Experimental&)=delete;

    bool loadBios(const std::vector<std::uint8_t>& bytes,std::string& error) {
        if(!bus.loadBios(bytes)) {
            error="A PS2 BIOS image must be exactly 4 MiB.";
            return false;
        }
        // Both processors see the same boot ROM, but keep separate RAM.
        if(!iopBus.loadBios(bytes)) {error="Could not load the startup software for the input/output processor.";return false;}
        biosFiles={};
        error.clear();
        status="BIOS loaded. Console startup is not fully supported yet.";
        return true;
    }

    bool loadBiosFiles(const std::filesystem::path& path,const std::filesystem::path& workingNvm,
                       std::string& error) {
        StorylandPs2BiosFiles candidate;
        if(!StorylandPs2BiosLoader::load(path,workingNvm,candidate,error))return false;
        if(!loadBios(candidate.bios,error))return false;
        candidate.bios.clear();
        biosFiles=std::move(candidate);
        return true;
    }

    bool resetToBios(std::string& error) {
        if(!bus.biosLoaded()) {error="Load a PS2 BIOS image first.";return false;}
        eeCyclesForGs=0;
        sif.reset();bus.reset();gsVram.reset();cpu.reset();cpu.virtualMemoryEnabled=true;
        cpu.setCop0ExternalClockEnabled(true);debugger.reset();
        iopBus.reset();iop.reset();iopDebugger.reset();iopDebugger.breakpoints.clear();
        biosBootActive=true;coScheduleIop=false;eeSinceIop=0;iopInstructionDue=false;
        debugger.breakpoints.clear();
        image={};loaded=true;running=false;
        status="Main processor reset to the start of the BIOS. PS2 hardware support is incomplete.";
        error.clear();
        return true;
    }

    bool loadElf(const std::vector<std::uint8_t>& bytes,std::string& error) {
        StorylandPs2ElfImage validated;
        if(!storylandPs2InspectElf(bytes,bus,validated,error))return false;
        biosBootActive=false;coScheduleIop=false;eeSinceIop=0;iopInstructionDue=false;
        eeCyclesForGs=0;
        sif.reset();bus.reset();gsVram.reset();
        // Direct loading starts a fresh EE session. Clear the attached IOP
        // as well, since the EE can read its RAM even when it is not running.
        iopBus.reset();iop.reset();iopDebugger.reset();iopDebugger.breakpoints.clear();
        if(!storylandPs2LoadElf(bytes,bus,image,error)) {
            loaded=running=false;
            status=error;
            return false;
        }
        cpu.reset(image.entryPoint);
        cpu.elfStartup.enabled=directElfStartupEnabled;
        cpu.setCop0ExternalClockEnabled(true);
        debugger.reset();
        debugger.breakpoints.clear();
        loaded=true;running=false;
        status="Program loaded. PS2 emulation is still in development and cannot start a playable game yet.";
        return true;
    }

    void resume() {
        if(!loaded||cpu.halted)return;
        debugger.resume();
        if(coScheduleIop)iopDebugger.resume();
        running=true;
        status=coScheduleIop?"Running both processors with approximate timing.":"Running the main processor.";
    }

    bool setRdramCompatEnabled(bool enabled) {
        if(running)return false;
        rdramCompatEnabled=enabled;
        bus.setRdramCompatEnabled(enabled);
        return true;
    }

    bool setCxd9611Enabled(bool enabled) {
        if(running)return false;
        cxd9611Enabled=enabled;
        bus.setCxd9611Enabled(enabled);
        iopBus.setCxd9611Enabled(enabled);
        return true;
    }

    bool setDveCompatEnabled(bool enabled) {
        if(running)return false;
        dveCompatEnabled=enabled;
        bus.setDveCompatEnabled(enabled);
        return true;
    }

    bool setCoScheduleIop(bool enabled) {
        if(running)return false;
        if(enabled && (!biosBootActive || !bus.biosLoaded() || !iopBus.biosLoaded()))return false;
        coScheduleIop=enabled;
        eeSinceIop=0;
        iopInstructionDue=false;
        return true;
    }

    void pause() {
        running=false;
        debugger.pause(cpu.pc);
        status="Main processor paused.";
    }

    bool setDirectElfStartupEnabled(bool enabled) {
        if (running || biosBootActive || (loaded && cpu.cycles != 0)) return false;
        directElfStartupEnabled=enabled;
        cpu.elfStartup.enabled=enabled;
        return true;
    }

    StorylandPs2Debugger::Result step() {
        if(!loaded||cpu.halted)return StorylandPs2Debugger::Result::Fault;
        running=false;
        debugger.requestStep();
        const auto result=debugger.runInstruction(cpu,bus);
        if(result==StorylandPs2Debugger::Result::Fault)status=cpu.error;
        else if(result==StorylandPs2Debugger::Result::Executed) {advanceExperimentalClocks();status="Ran one main processor instruction.";}
        return result;
    }

    void advanceExperimentalClocks() {
        // Until an instruction timing model exists, use one estimated EE
        // clock per executed instruction for COP0 and the other schedulers.
        // Count keeps advancing even when the GS timing profile is disabled.
        cpu.advanceCop0Timer(1);
        bus.sio().advanceTransmit(1);
        if(bus.gsTimingMode()==StorylandPs2GsTiming::Mode::Disabled)return;
        if(++eeCyclesForGs==2) {bus.advanceBusCycles(1);eeCyclesForGs=0;}
    }

    // Bound work per frame so debugging cannot freeze the host application.
    unsigned run(unsigned instructionBudget) {
        if(!running||!loaded)return 0;
        const unsigned limit=std::min(instructionBudget,100000u);
        unsigned completed=0;
        while(completed<limit || (coScheduleIop && iopInstructionDue)) {
            if(coScheduleIop && iopInstructionDue) {
                const auto result=iopDebugger.runInstruction(iop,iopBus);
                if(result==StorylandPs2IopDebugger::Result::Paused || result==StorylandPs2IopDebugger::Result::Fault) {
                    running=false;
                    status=result==StorylandPs2IopDebugger::Result::Paused?
                        "Paused at an IOP breakpoint.":"IOP stopped at an unsupported instruction or device.";
                    break;
                }
                iopInstructionDue=false;
                eeSinceIop=0;
                continue;
            }
            const auto result=debugger.runInstruction(cpu,bus);
            if(result!=StorylandPs2Debugger::Result::Executed) {
                running=false;
                status=result==StorylandPs2Debugger::Result::Paused?
                    "Paused at an EE breakpoint.":cpu.error;
                break;
            }
            ++completed;
            advanceExperimentalClocks();
            // The EE clock is eight times the IOP clock, but instructions do
            // not all take one cycle. This is deterministic, not cycle timing.
            if(coScheduleIop && ++eeSinceIop==8)iopInstructionDue=true;
        }
        return completed;
    }
};
