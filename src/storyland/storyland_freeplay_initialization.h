#pragma once
#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_mission_program.h"
#include "src/storyland/storyland_mission_globals.h"
#include "src/storyland/storyland_scm.h"
#include <algorithm>
#include <cctype>
#include <memory>
#include <string>

inline bool storylandLcsFreeplayPlacementOpcode(uint16_t opcode) {
    switch(opcode) {
    case 0x0002: case 0x0004: case 0x0005: case 0x0006: case 0x0008: case 0x000A:
    case 0x0018: case 0x0029: case 0x0030: case 0x0038: case 0x0039:
    case 0x004D: case 0x004E: case 0x0051: case 0x00DB:
    case 0x0150: case 0x0151: case 0x0218: case 0x0319: case 0x0330: case 0x03A9:
    case 0x0591: case 0x05AE: case 0x05EF: case 0x05F0: case 0x0618: case 0x0635:
        return true;
    default:
        return false;
    }
}

// Execute the authored world-placement scripts in an isolated VM.
// The optional program runs the original world services without MAIN's story startup.
inline bool storylandInitializeFreeplayScm(const StorylandScmFile& script,bool vcs,
    StorylandMissionEnvironment& world,std::string& error,
    StorylandVcsOpcodePlatform platform=StorylandVcsOpcodePlatform::Ps2,
    StorylandMissionProgram* program=nullptr,StorylandMissionVm* foreground=nullptr) {
    error.clear();
    if(!world.pickups.empty() || !world.carGenerators.empty()) {
        error="Freeplay world placements are already initialized.";
        return false;
    }
    auto candidate=std::make_unique<StorylandMissionEnvironment>();
    candidate->area=world.area;
    candidate->gameMilliseconds=world.gameMilliseconds;
    candidate->nextPickupHandle=world.nextPickupHandle;
    candidate->nextCarGeneratorHandle=world.nextCarGeneratorHandle;
    candidate->progressMade=world.progressMade;
    candidate->progressTotal=world.progressTotal;
    auto bytes=std::make_shared<const std::vector<uint8_t>>(script.rawBytes());
    std::vector<int32_t> globals;
    std::map<size_t,std::string> strings;
    const std::vector<const char*> requiredScripts=vcs?std::vector<const char*>{"INITPU","INITCG"}:
        std::vector<const char*>{"INITHP","INITCG","INITPU","INITUSJ"};
    for(const char* required:requiredScripts) {
        const auto row=std::find_if(script.missions().begin(),script.missions().end(),
            [required](const auto& entry) {
                auto name=entry.scriptName;
                for(char& character:name)character=char(std::toupper(static_cast<unsigned char>(character)));
                return name==required;
            });
        if(row==script.missions().end() || !row->hasBinaryRange || row->binarySize==0 ||
            uint64_t(row->binaryOffset)+row->binarySize>bytes->size()) {
            error=std::string("The native ")+required+" initializer was not found.";
            return false;
        }
        StorylandMissionVm initializer;
        initializer.environment=candidate.get();
        initializer.vcsOpcodePlatform=platform;
        initializer.startRetailShared(bytes,row->binaryOffset,vcs,false);
        initializer.isMissionThread=false;
        if(!globals.empty()) {
            initializer.globals=globals;
            initializer.globalStrings=strings;
            if(!storylandClearRetailMissionGlobals(*bytes,vcs,initializer.globals,initializer.globalStrings,error))return false;
        }
        for(unsigned frame=0;frame<32&&initializer.state==StorylandMissionState::Running;++frame) {
            const size_t previousInstructions=initializer.instructions;
            initializer.executionTrace.clear();
            initializer.tick(0,false);
            if(initializer.instructions-previousInstructions!=initializer.executionTrace.size()) {
                error=std::string("The native ")+required+" initializer exceeded the auditable instruction limit.";
                return false;
            }
            for(const auto& instruction:initializer.executionTrace) {
                const auto opcode=instruction.opcode&0x7fff;
                const bool allowed=vcs?opcode==0x0238||opcode==0x0023||opcode==0x0004||
                    opcode==0x013f||opcode==0x01f9||opcode==0x00a9||opcode==0x00aa:
                    storylandLcsFreeplayPlacementOpcode(opcode);
                const bool insideInitializer=instruction.offset>=row->binaryOffset&&
                    instruction.offset<uint64_t(row->binaryOffset)+row->binarySize;
                // INITPU calls a shared MAIN routine selecting its pickup building state.
                const bool insidePickupSubroutine=!vcs&&row->scriptName=="INITPU"&&
                    instruction.offset>=script.header().mainScriptOffset&&instruction.offset<script.header().mainScriptSize&&
                    (opcode==0x0038||opcode==0x0039||opcode==0x004D||opcode==0x0051||opcode==0x0635);
                if(!allowed||(!insideInitializer&&!insidePickupSubroutine)) {
                    error=std::string("The native ")+required+" initializer has an unsupported instruction.";
                    return false;
                }
            }
        }
        if(initializer.state!=StorylandMissionState::Finished) {
            error=std::string("The native ")+required+" initializer could not finish: "+initializer.diagnostic;
            return false;
        }
        globals=initializer.globals;
        strings=initializer.globalStrings;
    }
    if(!vcs) {
        for(const char* key:{"CollectedPackages","TotalNumberOfUniqueJumps","NumberOfUniqueJumpsFound"}) {
            const auto count=candidate->statistics.find(key);
            if(count!=candidate->statistics.end())world.statistics[count->first]=count->second;
        }
        world.totalUniqueJumps=candidate->totalUniqueJumps;
        world.uniqueJumpsFound=candidate->uniqueJumpsFound;
        world.statistics["TotalPackages"]=double(std::count_if(candidate->pickups.begin(),candidate->pickups.end(),
            [&script](const auto& pickup) {
                auto name=script.scriptObjectName(pickup.model);
                for(char& character:name)character=char(std::tolower(static_cast<unsigned char>(character)));
                return pickup.type==3&&(name=="package1"||name=="package1izzy");
            }));
        for(const auto& entry:candidate->lcsBuildingSwapGroups)
            world.lcsBuildingSwapGroups[entry.first]=entry.second;
        world.buildingSwapCommands.insert(world.buildingSwapCommands.end(),candidate->buildingSwapCommands.begin(),
            candidate->buildingSwapCommands.end());
        world.buildingSwapRevision+=candidate->buildingSwapRevision;
    }
    world.pickups=std::move(candidate->pickups);
    world.nextPickupHandle=candidate->nextPickupHandle;
    world.carGenerators=std::move(candidate->carGenerators);
    world.nextCarGeneratorHandle=candidate->nextCarGeneratorHandle;
    if(program&&foreground&&!program->startWorldServices(script,*foreground,world,vcs,globals,strings,platform)) {
        error=program->status();return false;
    }
    return true;
}
