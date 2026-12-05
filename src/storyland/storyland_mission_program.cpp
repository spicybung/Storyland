#include "src/storyland/storyland_mission_program.h"
#include "src/storyland/storyland_mission_globals.h"
#include "src/storyland/storyland_scm.h"
#include "src/storyland/storyland_scm_debugger.h"
#include "src/storyland/storyland_script_object.h"
#include "src/re/reLCS2/core/Messages.h"
#include "src/re/reVCS/runtime/Attachment.h"
#include <algorithm>
#include <cstdio>
#include <new>

namespace {
class MissionAllocationError : public std::exception {
    char text[256]{};
public:
    MissionAllocationError(const char* phase,const StorylandMissionVm& vm) noexcept {
        std::snprintf(text,sizeof(text),"Mission memory allocation failed during %s; script %.24s, PC 0x%zX, instructions %zu.",
            phase,vm.scriptName.c_str(),vm.pc,vm.instructions);
    }
    const char* what() const noexcept override {return text;}
};
}


bool StorylandMissionProgram::start(const std::vector<uint8_t>& scm,uint32_t mainOffset,
    const std::vector<uint32_t>& missionOffsets,StorylandMissionVm& mission,
    StorylandMissionEnvironment& environment,bool vcs,StorylandVcsOpcodePlatform platform) {
    stop();mission.stop();
    if(scm.empty()||mainOffset>=scm.size()||missionOffsets.empty()) {
        diagnostic="Retail program has no valid MAIN entry or mission table.";return false;
    }
    main.environment=&environment;mission.environment=&environment;
    main.vcsOpcodePlatform=platform;mission.vcsOpcodePlatform=platform;
    if(!vcs)environment.lcsScriptDebugEnabled=false;
    environment.scriptTerminationRequests.clear();
    mission.vcs=vcs; // The idle foreground VM still owns the shared frame clock.
    main.startRetail(scm,mainOffset,vcs);main.isMissionThread=false;
    mission.sharedRetailScript=main.sharedRetailScript;
    mission.opcodeDefinitions=main.opcodeDefinitions;
    mission.provisionalOpcodes=main.provisionalOpcodes;
    main.isInternalMission=false;
    background.reserve(96);
    offsets=missionOffsets;globals=main.globals;strings=main.globalStrings;
    running=true;diagnostic="Retail MAIN is initializing the world.";
    return true;
}

bool StorylandMissionProgram::startWorldServices(const StorylandScmFile& script,
    StorylandMissionVm& mission,StorylandMissionEnvironment& environment,bool vcs,
    const std::vector<int32_t>& initialGlobals,const std::map<size_t,std::string>& initialStrings,
    StorylandVcsOpcodePlatform platform) {
    if(running) {
        diagnostic="A retail program is already running; world services were not restarted.";
        return false;
    }
    const auto& bytes=script.rawBytes();
    const size_t begin=script.header().mainScriptOffset,end=script.header().mainScriptSize;
    if(begin>=end||end>bytes.size()) {
        diagnostic="World services need the original MAIN script range.";return false;
    }
    const std::vector<const char*> names=vcs?
        std::vector<const char*>{"GLOBMON","99RED","SAFEHOU","GAMHELP","AUDIMON","JANDW","FACEPLA","USJ"}:
        std::vector<const char*>{"CARM","INSAFEW","COSAFEW","SUSAFEW","H_PACKS","STUNTJ","BIKEF","USJ"};
    struct Entry {uint32_t offset=0;bool mission=false;};
    std::vector<Entry> entries;
    const std::vector<uint8_t> nameOpcode=vcs?std::vector<uint8_t>{0x38,0x02,0x0A}:
        std::vector<uint8_t>{0xA9,0x03};
    for(const char* name:names) {
        std::vector<uint8_t> marker=nameOpcode;
        marker.insert(marker.end(),name,name+std::char_traits<char>::length(name));
        marker.push_back(0);
        Entry entry;
        for(size_t cursor=begin;cursor+marker.size()<=end;++cursor) {
            if(!std::equal(marker.begin(),marker.end(),bytes.begin()+cursor))continue;
            for(size_t launch=begin;launch+8<=end;++launch) {
                if(bytes[launch+1]!=0||bytes[launch+2]!=6)continue;
                const bool ordinary=bytes[launch]==(vcs?0x24:0x4F)&&bytes[launch+7]==0;
                const bool missionThread=bytes[launch]==(vcs?0x79:0xDC);
                if(!ordinary&&!missionThread)continue;
                uint32_t label=0;
                for(size_t byte=0;byte<4;++byte)label|=uint32_t(bytes[launch+3+byte])<<(8*byte);
                const uint64_t target=uint64_t(label)+8;
                if(target<begin||target>cursor||cursor-target>256)continue;
                // Some retail workers initialize locals or death/arrest before SCRIPT_NAME.
                const auto firstName=std::search(bytes.begin()+size_t(target),bytes.begin()+cursor+nameOpcode.size(),
                    nameOpcode.begin(),nameOpcode.end());
                if(firstName!=bytes.begin()+cursor)continue;
                if(entry.offset&&entry.offset!=target) {
                    diagnostic=std::string("MAIN contains ambiguous world service entries for ")+name+".";
                    return false;
                }
                entry={uint32_t(target),missionThread};
            }
        }
        if(!entry.offset) {
            diagnostic=std::string("MAIN does not contain its original ")+name+" world service.";
            return false;
        }
        entries.push_back(entry);
    }
    std::vector<uint32_t> missionOffsets;
    for(const auto& row:script.missions())missionOffsets.push_back(row.binaryOffset);
    if(!start(bytes,script.header().mainScriptOffset,missionOffsets,mission,environment,vcs,platform))return false;
    if(initialGlobals.size()!=globals.size()) {
        diagnostic="World initializer globals do not match MAIN.";running=false;return false;
    }
    globals=initialGlobals;strings=initialStrings;
    for(size_t cursor=begin;cursor+4<=end;++cursor) {
        const uint16_t opcode=uint16_t(bytes[cursor])|(uint16_t(bytes[cursor+1])<<8);
        const uint8_t globalBase=vcs?205:204;
        if(opcode!=(vcs?0x00D6:0x0185)||bytes[cursor+2]<globalBase||bytes[cursor+2]>=230)continue;
        const size_t flag=(size_t(bytes[cursor+2]-globalBase)<<8)|bytes[cursor+3];
        if(flag>=globals.size())continue;
        environment.declaredMissionFlag=int32_t(flag);
        break;
    }
    if(!vcs) {
        // Retain the native player/character variable addresses from GET_PLAYER_CHAR.
        // The host already owns the player, so CREATE_PLAYER must not move it again.
        size_t nativePlayer=globals.size();
        for(size_t cursor=entries.front().offset;cursor+4<=std::min(end,size_t(entries.front().offset)+256);++cursor) {
            if(bytes[cursor]!=0x5B||bytes[cursor+1]!=0x02||
                bytes[cursor+2]<204||bytes[cursor+2]>=230)continue;
            nativePlayer=(size_t(bytes[cursor+2]-204)<<8)|bytes[cursor+3];
            break;
        }
        size_t character=globals.size();
        for(size_t cursor=begin;cursor+6<=end;++cursor) {
            if(bytes[cursor]!=0xFA||bytes[cursor+1]!=0x01||
                bytes[cursor+2]<204||bytes[cursor+2]>=230||
                bytes[cursor+4]<204||bytes[cursor+4]>=230)continue;
            const size_t player=(size_t(bytes[cursor+2]-204)<<8)|bytes[cursor+3];
            const size_t output=(size_t(bytes[cursor+4]-204)<<8)|bytes[cursor+5];
            if(player!=nativePlayer||player>=globals.size()||output>=globals.size())continue;
            globals[player]=0;character=output;
            break;
        }
        if(character==globals.size()) {
            diagnostic="MAIN has no native player character binding.";running=false;return false;
        }
        globals[character]=1;
    }
    main.state=StorylandMissionState::Finished;main.scriptName="FREEPLAY";
    main.globals=globals;main.globalStrings=strings;
    mission.globals=globals;mission.globalStrings=strings;
    if(!bindWorldServices()) {
        diagnostic="MAIN's native world-area bindings could not be restored.";running=false;return false;
    }
    synchronizeWorldArea();
    for(const auto& entry:entries) {
        StorylandMissionVm service;
        service.environment=&environment;service.vcsOpcodePlatform=platform;
        service.startRetailShared(main.sharedRetailScript,entry.offset,vcs,false);
        service.isMissionThread=entry.mission;service.isInternalMission=false;
        service.missionBase=0;service.globals=globals;service.globalStrings=strings;
        background.push_back(std::move(service));
    }
    diagnostic="Native collectable, reward, vehicle and stunt world services are running.";
    return true;
}

namespace {
bool worldServiceInteger(const std::vector<uint8_t>& bytes,size_t& cursor,int32_t& value) {
    if(cursor>=bytes.size())return false;
    const uint8_t kind=bytes[cursor++];
    if(kind==1||kind==2) {value=0;return true;}
    const size_t count=kind==7?1:kind==8?2:(kind==6||kind==9)?4:0;
    if(!count||count>bytes.size()-cursor)return false;
    uint32_t bits=0;
    for(size_t index=0;index<count;++index)bits|=uint32_t(bytes[cursor++])<<(8*index);
    value=count==1?int8_t(bits):count==2?int16_t(bits):int32_t(bits);
    return true;
}
}

bool StorylandMissionProgram::bindWorldServices() {
    worldAreaGlobal=-1;worldDefaultArea=-1;worldAreaModes.clear();
    if(main.scriptName!="FREEPLAY"||!main.vcs)return true;
    const auto& bytes=main.scriptBytes();
    if(bytes.size()<8)return false;
    uint32_t mainEnd=0;
    for(size_t index=0;index<4;++index)mainEnd|=uint32_t(bytes[index])<<(8*index);
    const size_t end=std::min(bytes.size(),size_t(mainEnd)+8);
    for(size_t cursor=8;cursor+5<end;++cursor) {
        // The native area function first publishes its local0 selector to a global.
        if(bytes[cursor]!=0x35||bytes[cursor+1]!=0||bytes[cursor+2]<205||
            bytes[cursor+2]>=230||bytes[cursor+4]!=13)continue;
        std::vector<std::pair<int32_t,int32_t>> modes;
        int32_t defaultArea=-1;
        const size_t limit=std::min(end,cursor+256);
        for(size_t compare=cursor+5;compare+4<limit;++compare) {
            if(bytes[compare]!=0x1B||bytes[compare+1]!=0||bytes[compare+2]!=13)continue;
            size_t argument=compare+3;int32_t mode=0;
            if(!worldServiceInteger(bytes,argument,mode)||argument+7>limit||
                bytes[argument]!=0x22||bytes[argument+1]!=0||bytes[argument+2]!=6)continue;
            uint32_t alternate=0;
            for(size_t byte=0;byte<4;++byte)alternate|=uint32_t(bytes[argument+3+byte])<<(8*byte);
            const size_t branch=size_t(alternate)+8;
            if(branch<=argument+7||branch>limit)continue;
            for(size_t instruction=argument+7;instruction+2<branch;++instruction) {
                if(bytes[instruction]!=0xEA||bytes[instruction+1]!=0x02)continue;
                size_t valueAt=instruction+2;int32_t area=0;
                if(worldServiceInteger(bytes,valueAt,area)&&valueAt<=branch) {
                    modes.emplace_back(mode,area);break;
                }
            }
            if(branch+2<limit&&bytes[branch]==0xEA&&bytes[branch+1]==0x02) {
                size_t valueAt=branch+2;
                worldServiceInteger(bytes,valueAt,defaultArea);
            }
        }
        if(modes.size()<3||defaultArea<0)continue;
        if(worldAreaGlobal>=0)return false;
        worldAreaGlobal=(int32_t(bytes[cursor+2]-205)<<8)|bytes[cursor+3];
        worldDefaultArea=defaultArea;worldAreaModes=std::move(modes);
    }
    return worldAreaGlobal>=0&&size_t(worldAreaGlobal)<globals.size();
}

void StorylandMissionProgram::synchronizeWorldArea() {
    if(worldAreaGlobal<0||!main.environment)return;
    int32_t& mode=globals[size_t(worldAreaGlobal)];
    int32_t currentArea=worldDefaultArea;
    for(const auto& entry:worldAreaModes)if(entry.first==mode)currentArea=entry.second;
    const int32_t visibleArea=main.environment->area;
    if(currentArea==visibleArea)return;
    for(const auto& entry:worldAreaModes)if(entry.second==visibleArea) {mode=entry.first;return;}
    // An externally selected interior uses the native function's default branch.
    mode=0;
    while(std::any_of(worldAreaModes.begin(),worldAreaModes.end(),
        [mode](const auto& entry){return entry.first==mode;}))++mode;
}

int32_t StorylandMissionProgram::stuntSuppressionGlobal() const {
    const auto& bytes=main.scriptBytes();
    const std::array<const char*,2> names=main.vcs?std::array<const char*,2>{"JANDW","FACEPLA"}:
        std::array<const char*,2>{"STUNTJ","BIKEF"};
    std::set<size_t> candidates;
    for(size_t worker=0;worker<names.size();++worker) {
        std::vector<uint8_t> marker=main.vcs?std::vector<uint8_t>{0x38,0x02,0x0A}:
            std::vector<uint8_t>{0xA9,0x03};
        const std::string name=names[worker];
        marker.insert(marker.end(),name.begin(),name.end());marker.push_back(0);
        const auto found=std::search(bytes.begin(),bytes.end(),marker.begin(),marker.end());
        if(found==bytes.end())return -1;
        const size_t start=size_t(found-bytes.begin());
        const size_t end=std::min(bytes.size(),start+512);
        const uint8_t globalBase=main.vcs?205:204;
        std::set<size_t> referenced;
        for(size_t cursor=start+marker.size();cursor+5<end;++cursor) {
            if(bytes[cursor]!=(main.vcs?0x1B:0x38)||bytes[cursor+1]!=0||
                bytes[cursor+2]<globalBase||bytes[cursor+2]>=230)continue;
            size_t argument=cursor+4;int32_t value=0;
            if(!worldServiceInteger(bytes,argument,value)||value!=1)continue;
            const size_t index=(size_t(bytes[cursor+2]-globalBase)<<8)|bytes[cursor+3];
            if(index<globals.size()&&(!worker||candidates.count(index)))referenced.insert(index);
        }
        candidates=std::move(referenced);
    }
    return candidates.size()==1?int32_t(*candidates.begin()):-1;
}

int32_t StorylandMissionProgram::selectedUniqueStuntSuppressionGlobal(const StorylandMissionVm& mission) const {
    if(main.vcs||!mission.isInternalMission||mission.missionBase==0)return -1;
    const auto& bytes=main.scriptBytes();
    const std::array<uint8_t,6> marker{0xA9,0x03,'U','S','J',0};
    const auto found=std::search(bytes.begin(),bytes.end(),marker.begin(),marker.end());
    if(found==bytes.end())return -1;
    const size_t start=size_t(found-bytes.begin()),limit=std::min(bytes.size(),start+256);
    int32_t guard=-1;
    for(size_t cursor=start+marker.size();cursor+5<limit;++cursor) {
        if(bytes[cursor]!=0x38||bytes[cursor+1]!=0||bytes[cursor+2]<204||bytes[cursor+2]>=230)continue;
        size_t argument=cursor+4;int32_t value=0;
        if(!worldServiceInteger(bytes,argument,value)||value!=1)continue;
        guard=(int32_t(bytes[cursor+2]-204)<<8)|bytes[cursor+3];
        break;
    }
    if(guard<0||size_t(guard)>=globals.size())return -1;
    const auto row=std::find(offsets.begin(),offsets.end(),mission.missionBase);
    if(row==offsets.end())return -1;
    const size_t end=std::next(row)==offsets.end()?bytes.size():size_t(*std::next(row));
    if(end>bytes.size()||end<=mission.missionBase)return -1;
    bool enables=false,disables=false;
    for(size_t cursor=mission.missionBase;cursor+4<end;++cursor) {
        if(bytes[cursor]!=4||bytes[cursor+1]!=0||bytes[cursor+2]<204||bytes[cursor+2]>=230)continue;
        const int32_t target=(int32_t(bytes[cursor+2]-204)<<8)|bytes[cursor+3];
        if(target!=guard)continue;
        size_t argument=cursor+4;int32_t value=0;
        if(!worldServiceInteger(bytes,argument,value)||argument>end)continue;
        disables=disables||value==1;enables=enables||value==0;
    }
    return enables&&disables?guard:-1;
}

void StorylandMissionProgram::stop() {
    storylandScmDebugger.resetSession();
    running=false;missionIndex=-1;main.stop();background.clear();
    main.isMissionThread=false;main.isInternalMission=false;
    offsets.clear();globals.clear();strings.clear();diagnostic.clear();backgroundErrors.clear();
    worldAreaGlobal=-1;worldDefaultArea=-1;worldAreaModes.clear();
}

void StorylandMissionProgram::stopSelectedMission(StorylandMissionVm& mission) {
    storylandScmDebugger.resetSession();
    auto* environment=mission.environment?mission.environment:main.environment;
    const size_t completedBase=mission.missionBase;
    const bool selected=mission.isInternalMission&&completedBase!=0;
    if(environment) {
        auto& world=*environment;
        if(mission.vcs) {
            storylandCleanupVcsMissionActors(world);
            const auto objects=world.missionCleanupObjects;
            for(int32_t handle:objects)storylandDeleteScriptObject(world,handle);
            world.missionCleanupObjects.clear();
            storylandReleaseVcsCharacterAttachmentState(world,0);
        } else mission.cleanupLcsMission();
        const int32_t flag=world.declaredMissionFlag;
        if(flag>=0&&size_t(flag)<globals.size())globals[size_t(flag)]=0;
        const int32_t stuntGuard=stuntSuppressionGlobal();
        if(stuntGuard>=0)globals[size_t(stuntGuard)]=0;
        const int32_t uniqueGuard=selectedUniqueStuntSuppressionGlobal(mission);
        if(uniqueGuard>=0)globals[size_t(uniqueGuard)]=0;
        storylandResetMissionPresentation(world);
        world.control=true;world.cameraControlEnabled=true;
        world.playerPositionFrozen=false;world.applyPlayerCarBrakes=false;
        world.playerCollisionEnabled=true;world.playerVisible=true;
        world.playerSuffersCriticalHits=true;world.playerCanBeShotInVehicle=true;
        world.playerCantBeDraggedOut=false;world.playerAttachedVehicle=-1;
        world.camera.active=false;world.camera.restoreRequested=true;world.camera.cutsceneOwned=false;
        world.camera.transitioning=false;world.camera.transitionPending=false;
        world.fadeAlpha=0;world.fading=false;world.widescreen=false;world.timeFrozen=false;
        world.nativeTimeScale=1;world.statistics["TimeScale"]=1;
        world.introMissionProtected=false;world.introMissionRestartQueued=false;
        world.carDensityMultiplier=1;world.pedDensityMultiplier=1;
        for(size_t index=0;index<5;++index) {
            world.audioSlots[index]={};world.audioSlots[index].serial=world.nextAudioSerial++;
        }
    }
    if(selected) {
        // Children of a selected mission inherit its binary base. World services
        // have MAIN's base, including label-launched stunt mission threads.
        background.erase(std::remove_if(background.begin(),background.end(),
            [completedBase](const auto& thread){return thread.missionBase==completedBase;}),background.end());
    }
    const bool hasProgram=!main.scriptBytes().empty();
    const auto source=hasProgram?main.sharedRetailScript:mission.sharedRetailScript;
    const auto script=hasProgram?main.script:mission.script;
    const auto definitions=hasProgram?main.opcodeDefinitions:mission.opcodeDefinitions;
    const auto provisional=hasProgram?main.provisionalOpcodes:mission.provisionalOpcodes;
    const bool vcs=hasProgram?main.vcs:mission.vcs;
    const auto platform=hasProgram?main.vcsOpcodePlatform:mission.vcsOpcodePlatform;
    const auto discardSelectedLaunch=[&](StorylandMissionVm& thread) {
        auto& pending=thread.pendingLaunches;
        pending.erase(std::remove_if(pending.begin(),pending.end(),[&](const auto& request) {
            return request.internalMission&&request.target==missionIndex;
        }),pending.end());
    };
    discardSelectedLaunch(main);
    for(auto& thread:background)discardSelectedLaunch(thread);
    mission.stop();missionIndex=-1;
    mission.environment=environment;mission.vcs=vcs;mission.vcsOpcodePlatform=platform;
    mission.sharedRetailScript=source;mission.script=script;
    mission.opcodeDefinitions=definitions;mission.provisionalOpcodes=provisional;
    mission.isMissionThread=false;mission.isInternalMission=false;
    mission.globals=globals;mission.globalStrings=strings;
    main.globals=globals;main.globalStrings=strings;
    for(auto& thread:background) {thread.globals=globals;thread.globalStrings=strings;}
    if(!main.scriptBytes().empty()&&!main.scriptStoppedWithError())running=true;
    diagnostic="The selected mission stopped; native world services continue.";
}

bool StorylandMissionProgram::debuggerStep(StorylandMissionVm& mission,const StorylandMissionVm* target) {
    if(!running||!storylandScmDebugger.paused||!target)return false;
    StorylandMissionVm* selected=nullptr;
    if(target==&mission)selected=&mission;
    else if(target==&main)selected=&main;
    else for(auto& thread:background)if(target==&thread) {selected=&thread;break;}
    if(!selected)return false;
    storylandScmDebugger.stoppedThread=selected;
    storylandScmDebugger.stepPending=true;
    const size_t before=selected->instructions;
    run(*selected,0,false);
    storylandScmDebugger.stepPending=false;
    storylandScmDebugger.stoppedOffset=selected->wholeScm?selected->pc:
        size_t(selected->fileOffset)+selected->pc;
    return selected->instructions==before+1;
}

bool StorylandMissionProgram::startCoopMission(int32_t index, StorylandMissionVm& mission) {
    if (!running || index < 0 || size_t(index) >= offsets.size() || !main.environment) return false;
    if (missionIndex == index && (mission.state == StorylandMissionState::Running ||
        mission.state == StorylandMissionState::Waiting)) return true;
    if (missionIndex >= 0) {
        if (mission.vcs) storylandCleanupVcsMissionActors(*main.environment);
        else mission.cleanupLcsMission();
    }
    mission.stop();
    StorylandMissionVm caller;
    StorylandMissionVm::ScriptLaunch request;
    request.internalMission = true; request.missionThread = true; request.target = index;
    caller.pendingLaunches.push_back(std::move(request));
    return launch(caller, mission);
}

bool StorylandMissionProgram::restartMission(int32_t index, StorylandMissionVm& mission) {
    if (!running || index < 0 || size_t(index) >= offsets.size() || !main.environment) return false;
    if (mission.vcs) storylandCleanupVcsMissionActors(*main.environment);
    else mission.cleanupLcsMission();
    const auto discardDuplicate = [index](StorylandMissionVm& thread) {
        auto& requests = thread.pendingLaunches;
        requests.erase(std::remove_if(requests.begin(), requests.end(), [index](const auto& request) {
            return request.internalMission && request.target == index;
        }), requests.end());
    };
    discardDuplicate(main);
    for (auto& thread : background) discardDuplicate(thread);
    mission.stop();
    missionIndex = -1;
    return startCoopMission(index, mission);
}

bool StorylandMissionProgram::startSelectedMission(const StorylandScmFile& script, int32_t index,
    StorylandMissionVm& mission, StorylandMissionEnvironment& environment, bool vcs,
    StorylandVcsOpcodePlatform platform) {
    if (index < 0 || size_t(index) >= script.missions().size() ||
        !script.missions()[size_t(index)].hasBinaryRange) {
        diagnostic = "The selected mission has no native script.";
        return false;
    }
    if (running) return restartMission(index, mission);

    uint32_t audioMonitor = 0;
    if (vcs) {
        const auto& bytes = script.rawBytes();
        const size_t begin = script.header().mainScriptOffset;
        const size_t end = script.header().mainScriptSize;
        const std::array<uint8_t,11> name{0x38,0x02,0x0A,'A','U','D','I','M','O','N',0};
        if (begin >= end || end > bytes.size()) {
            diagnostic = "The selected mission has an invalid native MAIN range.";
            return false;
        }
        for (size_t cursor = begin; cursor + name.size() <= end; ++cursor) {
            if (!std::equal(name.begin(), name.end(), bytes.begin() + cursor)) continue;
            bool launched = false;
            for (size_t launch = begin; launch + 8 <= end; ++launch) {
                if (bytes[launch] != 0x24 || bytes[launch + 1] != 0 ||
                    bytes[launch + 2] != 6 || bytes[launch + 7] != 0) continue;
                uint32_t label = 0;
                for (size_t byte = 0; byte < 4; ++byte)
                    label |= uint32_t(bytes[launch + 3 + byte]) << (8 * byte);
                if (uint64_t(label) + 8 == cursor) { launched = true; break; }
            }
            if (!launched) continue;
            if (audioMonitor) {
                diagnostic = "MAIN contains more than one native AUDIMON entry.";
                return false;
            }
            audioMonitor = uint32_t(cursor);
        }
        if (!audioMonitor) {
            diagnostic = "The selected VCS mission needs MAIN's native AUDIMON thread.";
            return false;
        }
    }

    const auto savedGlobals = mission.globals;
    const auto savedStrings = mission.globalStrings;
    std::vector<uint32_t> missionOffsets;
    for (const auto& entry : script.missions()) missionOffsets.push_back(entry.binaryOffset);
    if (!start(script.rawBytes(), script.header().mainScriptOffset, missionOffsets,
        mission, environment, vcs, platform)) return false;
    if (savedGlobals.size() == globals.size()) {
        globals = savedGlobals;
        strings = savedStrings;
    }
    // Test mode keeps its existing world; only the original service thread runs.
    main.state = StorylandMissionState::Finished;
    main.globals = globals;
    main.globalStrings = strings;
    if (vcs) {
        StorylandMissionVm service;
        service.environment = &environment;
        service.vcsOpcodePlatform = platform;
        service.startRetailShared(main.sharedRetailScript, audioMonitor, true, false);
        service.isMissionThread = service.isInternalMission = false;
        service.missionBase = 0;
        service.globals = globals;
        service.globalStrings = strings;
        service.tick(0, false);
        if (service.scriptStoppedWithError()) {
            diagnostic = "Native mission audio service: " + service.diagnostic;
            running = false;
            return false;
        }
        publish(service);
        background.push_back(std::move(service));
    }
    return startCoopMission(index, mission);
}

void StorylandMissionProgram::publish(const StorylandMissionVm& vm) {
    globals=vm.globals;strings=vm.globalStrings;
}

void StorylandMissionProgram::processScriptTerminations(StorylandMissionVm& mission) {
    if(!main.environment)return;
    auto requests=std::move(main.environment->scriptTerminationRequests);
    main.environment->scriptTerminationRequests.clear();
    for(const auto& name:requests) {
        const auto terminate=[&](StorylandMissionVm& vm) {
            if(vm.state!=StorylandMissionState::Running&&vm.state!=StorylandMissionState::Waiting)return;
            std::string normalized=vm.scriptName;
            for(char& character:normalized)if(character>='A'&&character<='Z')character+=char('a'-'A');
            if(normalized!=name)return;
            vm.state=StorylandMissionState::Finished;
            vm.pendingLaunches.clear();vm.delayMilliseconds=0;vm.vcsAbsoluteWait=false;
            if(vm.isMissionThread) {
                vm.missionCleanupRequested=true;
                if(vm.vcs&&vm.environment)storylandCleanupVcsMissionActors(*vm.environment);
            }
            vm.diagnostic="SCM thread terminated by script name.";
        };
        terminate(main);terminate(mission);
        for(auto& vm:background)terminate(vm);
    }
}

void StorylandMissionProgram::run(StorylandMissionVm& vm,uint32_t elapsedMilliseconds,bool advanceEnvironment) {
    if(vm.globals.size()!=globals.size())return;
    vm.globals.swap(globals);vm.globalStrings.swap(strings);
    try {vm.tick(elapsedMilliseconds,advanceEnvironment);}
    catch(...) {vm.globals.swap(globals);vm.globalStrings.swap(strings);throw;}
    vm.globals.swap(globals);vm.globalStrings.swap(strings);
}

bool StorylandMissionProgram::launch(StorylandMissionVm& caller,StorylandMissionVm& mission) {
    while(!caller.pendingLaunches.empty()) {
        if(caller.pendingLaunches.front().internalMission&&
            (mission.state==StorylandMissionState::Running||mission.state==StorylandMissionState::Waiting))return true;
        auto request=std::move(caller.pendingLaunches.front());caller.pendingLaunches.pop_front();
        uint32_t offset=0;
        if(request.internalMission) {
            if(request.target<0||size_t(request.target)>=offsets.size()) {
                diagnostic="Retail mission launch index is outside MAIN.SCM's mission table.";return false;
            }
            offset=offsets[size_t(request.target)];
        } else {
            const int64_t address=request.target<0?int64_t(caller.missionBase)-request.target:int64_t(request.target)+8;
            if(address<0||address>=int64_t(main.scriptBytes().size())) {
                diagnostic="Retail thread launch label is outside MAIN.SCM.";return false;
            }
            offset=uint32_t(address);
        }
        if(!request.internalMission&&background.size()>=96) {
            diagnostic="Native background script pool is full.";return false;
        }
        if(request.arguments.size()>128) {diagnostic="Script launch has too many arguments.";return false;}
        StorylandMissionVm child;
        child.environment=main.environment;
        child.vcsOpcodePlatform=main.vcsOpcodePlatform;
        child.startRetailShared(main.sharedRetailScript,offset,main.vcs,false);
        child.isMissionThread=request.missionThread;
        child.isInternalMission=request.internalMission;
        child.missionSlot=request.internalMission?request.target:-1;
        if(!request.internalMission)child.missionBase=caller.missionBase;
        if (request.internalMission &&
            !storylandClearRetailMissionGlobals(main.scriptBytes(), main.vcs, globals, strings, diagnostic)) return false;
        child.globals=globals;child.globalStrings=strings;
        for(size_t index=0;index<request.arguments.size();++index)child.locals[index]=request.arguments[index];
        child.localStrings=std::move(request.strings);
        if(request.internalMission) {
            for(unsigned pass=0;pass<64&&child.state==StorylandMissionState::Running&&
                !storylandScmDebugger.paused;++pass)child.tick(0,false);
            publish(child);
            const bool stoppedChild=storylandScmDebugger.stoppedThread==&child;
            mission=std::move(child);missionIndex=request.target;
            if(stoppedChild)storylandScmDebugger.stoppedThread=&mission;
            diagnostic="Retail mission "+std::to_string(missionIndex)+" launched by MAIN.";
            if(mission.state==StorylandMissionState::Unsupported||mission.state==StorylandMissionState::Fault) {
                diagnostic="Startup/mission slot "+std::to_string(missionIndex)+" ("+mission.scriptName+"): "+mission.diagnostic;
                return false;
            }
            if(mission.state==StorylandMissionState::Finished) {
                missionIndex=-1;
                diagnostic=mission.diagnostic;
            }
        } else {
            if(background.size()>=96) {diagnostic="Native background script pool is full.";return false;}
            background.push_back(std::move(child));
        }
    }
    return true;
}

void StorylandMissionProgram::tick(uint32_t elapsedMilliseconds,StorylandMissionVm& mission) {
    if(!running||storylandScmDebugger.paused)return;
    const char* phase="foreground script";
    const StorylandMissionVm* activeVm=&mission;
    try {
    if(mission.globals.empty()) {mission.globals=globals;mission.globalStrings=strings;}
    run(mission,elapsedMilliseconds,true);
    if(storylandScmDebugger.paused)return;
    if(mission.state==StorylandMissionState::Unsupported||mission.state==StorylandMissionState::Fault) {
        diagnostic="Mission "+mission.scriptName+": "+mission.diagnostic;
        running=false;
        mission.globals=globals;mission.globalStrings=strings;
        return;
    }
    if(mission.environment)elapsedMilliseconds=mission.environment->nativeFrameMilliseconds;
    processScriptTerminations(mission);
    phase="foreground launch";
    if(!launch(mission,mission)) {running=false;return;}
    if(storylandScmDebugger.paused)return;
    if(mission.state==StorylandMissionState::Finished&&missionIndex>=0) {
        missionIndex=-1;
        diagnostic=mission.diagnostic;
    }
    processScriptTerminations(mission);
    phase="MAIN script";activeVm=&main;
    if(main.pendingLaunches.empty())run(main,elapsedMilliseconds,false);
    if(storylandScmDebugger.paused)return;
    processScriptTerminations(mission);
    phase="MAIN launch";
    if(!launch(main,mission)) {running=false;return;}
    if(storylandScmDebugger.paused)return;
    processScriptTerminations(mission);
    synchronizeWorldArea();
    const size_t count=background.size();
    for(size_t index=0;index<count;++index) {
        phase="background script";activeVm=&background[index];
        if(background[index].pendingLaunches.empty())
            run(background[index],elapsedMilliseconds,false);
        if(storylandScmDebugger.paused)return;
        processScriptTerminations(mission);
    }
    phase="background launch";
    for(size_t index=0;index<count;++index) {
        if(background[index].pendingLaunches.empty())continue;
        activeVm=&background[index];
        StorylandMissionVm caller=std::move(background[index]);
        const bool valid=launch(caller,mission);
        background[index]=std::move(caller);
        processScriptTerminations(mission);
        if(!valid) {running=false;return;}
        if(storylandScmDebugger.paused)return;
    }
    phase="finished thread cleanup";activeVm=&main;
    for(const auto& thread:background)
        if(thread.state==StorylandMissionState::Finished&&thread.missionCleanupRequested)
            main.missionCleanupRequested=true;
    background.erase(std::remove_if(background.begin(),background.end(),[](const auto& vm) {
        return vm.state==StorylandMissionState::Finished;
    }),background.end());
    if(main.state==StorylandMissionState::Unsupported||main.state==StorylandMissionState::Fault) {
        diagnostic="MAIN: "+main.diagnostic;running=false;
        mission.state=main.state;mission.diagnostic=diagnostic;
    }
    for(const auto& vm:background)if(vm.scriptStoppedWithError()) {
        const std::string reason="Background "+vm.scriptName+": "+vm.diagnostic;
        backgroundErrors.insert(reason);
        if(vm.vcs&&(vm.scriptName=="audimon"||vm.scriptName=="AUDIMON")) {
            diagnostic=reason;running=false;
            mission.recordRuntimeFault(reason);
        }
    }
    phase="foreground globals";activeVm=&mission;
    mission.globals=globals;mission.globalStrings=strings;
    } catch(const std::bad_alloc&) {throw MissionAllocationError(phase,*activeVm);}
}

void StorylandMissionProgram::failMission(StorylandMissionVm& mission,const std::string& reason) {
    if(!running)return;
    const bool arrested=(mission.environment&&mission.environment->playerArrested)||
        reason.find("Busted")!=std::string::npos;
    const auto failure=arrested?
        StorylandMissionFailure::Arrest:StorylandMissionFailure::Death;
    const auto unwind=[&](StorylandMissionVm& thread) {
        if(!thread.isMissionThread||(thread.state!=StorylandMissionState::Running&&
            thread.state!=StorylandMissionState::Waiting))return;
        thread.globals=globals;
        thread.globalStrings=strings;
        if(thread.handleDeathArrest(failure)) {
            publish(thread);
            diagnostic=thread.diagnostic;
        } else if(thread.state==StorylandMissionState::Unsupported||
            thread.state==StorylandMissionState::Fault) {
            diagnostic=thread.diagnostic;
        }
    };
    unwind(mission);
    if(mission.state==StorylandMissionState::Unsupported||mission.state==StorylandMissionState::Fault)return;
    // Label-launched missions share this check with the foreground. A successful
    // unwind clears the shared mission flag before the next thread inspects it.
    for(auto& thread:background)unwind(thread);
    mission.globals=globals;
    mission.globalStrings=strings;
}

bool StorylandMissionProgram::applyCoopOutcome(StorylandMissionVm& mission,
    StorylandMissionOutcome outcome, StorylandMissionFailure failure, const std::string& key) {
    if (!mission.environment || (outcome != StorylandMissionOutcome::Passed &&
        outcome != StorylandMissionOutcome::Failed) || key.size() > 64 || unsigned(failure) > 3) return false;
    auto& world = *mission.environment;
    failure = outcome == StorylandMissionOutcome::Passed ? StorylandMissionFailure::None :
        failure == StorylandMissionFailure::None ? StorylandMissionFailure::Script : failure;
    const bool alreadyPassed = world.missionResult.outcome == StorylandMissionOutcome::Passed &&
        world.missionResult.key == key;
    if (outcome == StorylandMissionOutcome::Passed && !alreadyPassed && !key.empty() &&
        !world.passedMissions.count(key)) mission.registerMissionPassed(key, false);
    if (mission.missionResultSequence != world.missionResult.sequence || mission.missionResultKey != key)
        mission.missionResultSequence = 0;
    mission.recordMissionOutcome(outcome, failure, key,
        outcome == StorylandMissionOutcome::Passed ? "Mission passed." : "Mission failed.");
    const auto finish = [&](StorylandMissionVm& thread) {
        if (!thread.isMissionThread) return;
        thread.missionOutcome = outcome; thread.missionFailure = failure;
        thread.missionResultKey = key; thread.missionResultSequence = world.missionResult.sequence;
        thread.state = StorylandMissionState::Finished;
        thread.delayMilliseconds = 0; thread.vcsAbsoluteWait=false; thread.pendingLaunches.clear();
        thread.missionCleanupRequested = true;
    };
    const int32_t uniqueGuard=selectedUniqueStuntSuppressionGlobal(mission);
    const size_t completedBase=mission.missionBase;
    const bool selected=mission.isInternalMission&&completedBase!=0;
    finish(mission);
    if(selected)for(auto& thread:background)
        if(thread.missionBase==completedBase)finish(thread);
    const int32_t flag = world.declaredMissionFlag;
    const auto clearFlag = [flag](auto& values) {
        if (flag >= 0 && size_t(flag) < values.size()) values[size_t(flag)] = 0;
    };
    clearFlag(globals); clearFlag(main.globals); clearFlag(mission.globals);
    for (auto& thread : background) clearFlag(thread.globals);
    const int32_t stuntGuard=stuntSuppressionGlobal();
    if(stuntGuard>=0) {
        globals[size_t(stuntGuard)]=0;main.globals[size_t(stuntGuard)]=0;
        mission.globals[size_t(stuntGuard)]=0;
        for(auto& thread:background)thread.globals[size_t(stuntGuard)]=0;
    }
    if(uniqueGuard>=0) {
        globals[size_t(uniqueGuard)]=0;main.globals[size_t(uniqueGuard)]=0;
        mission.globals[size_t(uniqueGuard)]=0;
        for(auto& thread:background)thread.globals[size_t(uniqueGuard)]=0;
    }
    if (mission.vcs) {
        storylandCleanupVcsMissionActors(world);
        storylandReleaseVcsCharacterAttachmentState(world, 0);
    }
    else mission.cleanupLcsMission();
    world.control = true; world.cameraControlEnabled = true;
    world.camera.active = false; world.camera.cutsceneOwned = false; world.camera.restoreRequested = true;
    world.widescreen = false; world.timeFrozen = false; world.playerPositionFrozen = false;
    world.playerAttachedVehicle = -1; world.applyPlayerCarBrakes = false; world.playerVisible = true;
    world.playerCollisionEnabled = true;
    storylandClearScreenFade(world); world.failCurrentMission = 0;
    world.messageKey = outcome == StorylandMissionOutcome::Passed ? "M_PASS" : "M_FAIL";
    world.messageStyle = 1; world.messageMilliseconds = 5000;
    world.messageNumbers.clear(); world.messageStringKey.clear();
    if (!mission.vcs) {
        StorylandMissionEnvironment::LcsMessage message;
        message.key = world.messageKey; message.durationMilliseconds = 5000;
        storylandQueueLcsMessage(world, std::move(message), 1);
    }
    missionIndex = -1;
    diagnostic = outcome == StorylandMissionOutcome::Passed ? "Mission passed." : "Mission failed.";
    return true;
}
