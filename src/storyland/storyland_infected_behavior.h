#pragma once

#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_mission_vm.h"

#include <algorithm>
#include <cmath>

inline uint64_t storylandHalloweenHash(uint64_t identity) {
    identity^=identity>>30;identity*=0xbf58476d1ce4e5b9ull;
    identity^=identity>>27;identity*=0x94d049bb133111ebull;
    identity^=identity>>31;
    return identity;
}

// Pick stable lifetime identities rather than changing living pedestrians as
// other actors enter and leave the population.
inline bool storylandHalloweenSelected(uint64_t identity,bool gang=false) {
    if(!identity)return false;
    const uint64_t cohort=gang?16:5;
    const uint64_t member=identity-1;
    const uint64_t salt=gang?0x9a2f86f72c7b8e15ull:0x4d3a971bc659e807ull;
    const uint64_t hash=storylandHalloweenHash((member/cohort)^salt);
    const uint64_t first=hash%cohort;
    if(gang)return member%cohort==first;
    // Outside the base, keep a small group of survivors among a larger
    // infected population. The choice stays fixed for each lifetime.
    return member%cohort!=first;
}

inline bool storylandHalloweenChainsawSelected(uint64_t identity,bool gang=false) {
    return storylandHalloweenSelected(identity,gang)&&
        storylandHalloweenHash(identity^0xd65f38a7b245910cull)%4==0;
}

inline bool storylandHalloweenRunnerSelected(uint64_t identity) {
    // Applied only to the three unarmed quarters of the infected population.
    return storylandHalloweenHash(identity^0xb9a73e265c14f08dull)%15==0;
}

inline bool storylandHalloweenStreetGang(bool vcs,const StorylandRuntimePed& ped,
        const StorylandPedStats& stats) {
    if(!stats.valid||ped.scriptHandle>=0||ped.serviceRole!=StorylandServiceRole::Civilian||
        ped.fortBaxterSoldier||ped.policePursuing||ped.serviceVehicleIdentity||ped.turfWarActorId||
        ped.emergencyScriptOwned||ped.populationFadeOut)return false;
    if(vcs&&(stats.pedType==10||stats.modelId==97||stats.modelId==98))return false;
    return ped.extendedGangIdentity>=0||(stats.pedType>=7&&stats.pedType<=15);
}

inline bool storylandHalloweenMilitary(bool vcs,const StorylandRuntimePed& ped,
    const StorylandPedStats& stats) {
    if(!vcs||!stats.valid||ped.scriptHandle>=0||ped.serviceVehicleIdentity||
        ped.turfWarActorId||ped.emergencyScriptOwned||ped.populationFadeOut)return false;
    if(ped.serviceRole!=StorylandServiceRole::Civilian&&
        ped.serviceRole!=StorylandServiceRole::Army)return false;
    return ped.fortBaxterSoldier||ped.serviceRole==StorylandServiceRole::Army||
        stats.pedType==10||stats.modelId==97||stats.modelId==98;
}

inline bool storylandHalloweenCivilian(const StorylandRuntimePed& ped,const StorylandPedStats& stats) {
    return ped.scriptHandle<0&&!ped.fortBaxterSoldier&&!ped.policePursuing&&
        ped.serviceRole==StorylandServiceRole::Civilian&&stats.valid&&
        (stats.pedType==4||stats.pedType==5||stats.pedType==18||stats.pedType==20);
}

inline bool storylandLcsHalloweenAggressor(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimePed& ped) {
    return !runtime.crime.vcs&&ped.zombie.active&&ped.zombie.halloween;
}

inline bool storylandHalloweenControlAllowed(const StorylandPlayTestRuntime& runtime) {
    return !runtime.missionEnvironment||!runtime.missionEnvironment->cutscene.playing;
}

inline bool storylandHalloweenAmbientActor(const StorylandRuntimePed& ped) {
    return ped.scriptHandle<0&&!ped.serviceVehicleIdentity&&!ped.turfWarActorId&&
        !ped.populationFadeOut&&ped.health>0&&ped.renderAlpha&&
        !ped.water.active;
}

inline int storylandHalloweenGangFaction(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimePed& ped) {
    if(ped.zombie.active||!storylandHalloweenAmbientActor(ped)||
        !storylandHalloweenStreetGang(runtime.crime.vcs,ped,ped.stats))return -1;
    return ped.extendedGangIdentity>=0?100+ped.extendedGangIdentity:ped.stats.pedType-7;
}

inline bool storylandHalloweenGang(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimePed& ped) {
    return storylandHalloweenGangFaction(runtime,ped)>=0;
}

inline bool storylandHalloweenViolentGang(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimePed& ped) {
    return storylandHalloweenGang(runtime,ped)&&(ped.melee.active||ped.fireFlash>0||
        (ped.ranged.active&&!ped.ranged.reloading)||ped.halloweenViolenceUntil>runtime.elapsed);
}

inline bool storylandHalloweenEnemy(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimePed& attacker,const StorylandRuntimePed& victim) {
    if(!storylandHalloweenAmbientActor(attacker)||!storylandHalloweenAmbientActor(victim))return false;
    if(victim.zombie.active)return true;
    if(attacker.isPolice(runtime.crime.vcs))return storylandHalloweenViolentGang(runtime,victim);
    const int faction=storylandHalloweenGangFaction(runtime,attacker);
    const int other=storylandHalloweenGangFaction(runtime,victim);
    return faction>=0&&other>=0&&faction!=other;
}

inline void storylandClearHalloweenDefense(StorylandRuntimePed& ped) {
    ped.halloweenTarget=-1;
    if(!ped.halloweenDefending)return;
    ped.halloweenDefending=false;
    ped.melee={};ped.ranged={};ped.fireFlash=0;ped.combatSpeed=0;ped.weaponCooldown=0;
    if(ped.state==StorylandPedState::Combat&&!ped.hostile&&!ped.policePursuing)
        ped.state=ped.fleeActive?StorylandPedState::Flee:StorylandPedState::Walk;
}

inline int storylandHalloweenGangKind(const std::array<int32_t,11>& population,
    const std::array<bool,9>& available,uint32_t decision) {
    uint64_t total=0;
    for(size_t gang=0;gang<available.size();++gang)
        if(available[gang])total+=uint64_t(std::max(0,population[gang+1]));
    const bool useLocalWeights=total>0&&storylandHalloweenHash(decision)%5!=0;
    if(!useLocalWeights)
        total=uint64_t(std::count(available.begin(),available.end(),true));
    if(total==0)return -1;
    uint64_t choice=uint64_t(decision)%total;
    for(size_t gang=0;gang<available.size();++gang) {
        if(!available[gang])continue;
        const uint64_t weight=useLocalWeights?uint64_t(std::max(0,population[gang+1])):1;
        if(choice<weight)return int(gang);
        choice-=weight;
    }
    return -1;
}

inline int storylandHalloweenPopulationKind(const std::array<int32_t,11>& population,
    const std::array<bool,9>& available,uint32_t decision) {
    int64_t nativeGangWeight=0;
    for(size_t gang=0;gang<available.size();++gang)
        if(available[gang])nativeGangWeight+=std::max(0,population[gang+1]);
    // Leave enough ordinary civilian candidates for infected to outnumber
    // survivors; police and gangs are mostly immune to infection.
    const int policeWeight=std::clamp(population[10],70,120);
    const int gangWeight=int(std::clamp<int64_t>(nativeGangWeight+80,150,230));
    const int choice=int(decision%1000);
    if(choice<policeWeight)return 9;
    if(choice<policeWeight+gangWeight)
        return storylandHalloweenGangKind(population,available,
            uint32_t(storylandHalloweenHash(decision)));
    return -1;
}

// Returns -1 for the player, a nonnegative pedestrian index, or -2 for none.
inline int storylandZombieSelectTarget(const StorylandPlayTestRuntime& runtime,size_t index,
    const std::vector<StorylandNativeTrafficActor>& actors,const StorylandNativePoint& player) {
    if(index>=actors.size()||index>=runtime.pedestrians.size())return -2;
    const auto& zombie=runtime.pedestrians[index];
    if(!zombie.zombie.active||zombie.health<=0||zombie.water.active)return -2;
    if(zombie.zombie.halloween&&
        (!runtime.cheats.halloween||!storylandHalloweenControlAllowed(runtime)||
         zombie.scriptHandle>=0||zombie.serviceVehicleIdentity))return -2;
    const auto& source=actors[index].position;
    int target=-2;float nearest=30.0f;
    if(runtime.health>0&&!runtime.wastedActive&&!runtime.busted&&runtime.occupiedVehicle<0&&
        std::fabs(source.z-player.z)<3.0f) {
        const float distance=std::hypot(source.x-player.x,source.y-player.y);
        if(distance<nearest){nearest=distance;target=-1;}
    }
    if(!zombie.zombie.halloween)return target;
    const size_t count=std::min(actors.size(),runtime.pedestrians.size());
    for(size_t other=0;other<count;++other) {
        const auto& victim=runtime.pedestrians[other];
        if(other==index||!storylandHalloweenAmbientActor(victim)||victim.zombie.active)continue;
        const auto& position=actors[other].position;
        if(std::fabs(source.z-position.z)>=3.0f)continue;
        const float distance=std::hypot(source.x-position.x,source.y-position.y);
        if(distance<nearest){nearest=distance;target=int(other);}
    }
    return target;
}

inline int storylandHalloweenFindThreat(const StorylandPlayTestRuntime& runtime,size_t index,
    const std::vector<StorylandNativeTrafficActor>& actors,float maximumDistance=14.0f) {
    if(!runtime.cheats.halloween||index>=runtime.pedestrians.size()||index>=actors.size())return -1;
    if(!storylandHalloweenControlAllowed(runtime))return -1;
    const auto& civilian=runtime.pedestrians[index];
    if(civilian.health<=0||civilian.zombie.active||civilian.isPolice(runtime.crime.vcs)||
        !storylandHalloweenCivilian(civilian,civilian.stats))return -1;
    int target=-1;float nearest=maximumDistance;
    for(size_t other=0;other<actors.size()&&other<runtime.pedestrians.size();++other) {
        const auto& infected=runtime.pedestrians[other];
        const bool threat=infected.zombie.active||storylandHalloweenViolentGang(runtime,infected);
        if(other==index||!threat||!storylandHalloweenAmbientActor(infected))continue;
        const auto& a=actors[index].position;const auto& b=actors[other].position;
        if(std::fabs(a.z-b.z)>3.0f)continue;
        const float distance=std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
        if(distance<maximumDistance&&distance<nearest){nearest=distance;target=int(other);}
    }
    return target;
}

inline int storylandHalloweenPoliceTarget(const StorylandPlayTestRuntime& runtime,size_t index,
    const std::vector<StorylandNativeTrafficActor>& actors,float maximumDistance=40.0f) {
    if(!runtime.cheats.halloween||index>=runtime.pedestrians.size()||index>=actors.size())return -1;
    if(!storylandHalloweenControlAllowed(runtime))return -1;
    const auto& officer=runtime.pedestrians[index];
    if(!storylandHalloweenAmbientActor(officer)||officer.zombie.active||
        !officer.isPolice(runtime.crime.vcs))return -1;
    int target=-1;float nearest=maximumDistance;
    for(size_t other=0;other<actors.size()&&other<runtime.pedestrians.size();++other) {
        const auto& infected=runtime.pedestrians[other];
        const bool threat=infected.zombie.active||storylandHalloweenViolentGang(runtime,infected);
        if(other==index||!threat||!storylandHalloweenAmbientActor(infected))continue;
        const auto& a=actors[index].position;const auto& b=actors[other].position;
        if(std::fabs(a.z-b.z)>3.0f)continue;
        const float distance=std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
        if(distance<maximumDistance&&distance<nearest){nearest=distance;target=int(other);}
    }
    return target;
}

inline int storylandHalloweenGangTarget(const StorylandPlayTestRuntime& runtime,size_t index,
    const std::vector<StorylandNativeTrafficActor>& actors,float maximumDistance=40.0f) {
    if(!runtime.cheats.halloween||!storylandHalloweenControlAllowed(runtime)||
        index>=runtime.pedestrians.size()||index>=actors.size())return -1;
    const auto& gang=runtime.pedestrians[index];
    if(!storylandHalloweenGang(runtime,gang)||gang.personallyProvoked||gang.policePursuing)return -1;
    int target=-1;float nearest=maximumDistance;
    for(size_t other=0;other<actors.size()&&other<runtime.pedestrians.size();++other) {
        if(other==index||!storylandHalloweenEnemy(runtime,gang,runtime.pedestrians[other]))continue;
        const auto& a=actors[index].position;const auto& b=actors[other].position;
        if(std::fabs(a.z-b.z)>3.0f)continue;
        const float distance=std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
        if(distance<nearest){nearest=distance;target=int(other);}
    }
    return target;
}

inline bool storylandHalloweenAimTarget(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& actors,size_t index,StorylandNativePoint& result) {
    if(!runtime.cheats.halloween||!storylandHalloweenControlAllowed(runtime)||
        index>=runtime.pedestrians.size()||index>=actors.size())return false;
    const auto& ped=runtime.pedestrians[index];
    int target=-1;
    if(ped.zombie.active&&ped.zombie.halloween)
        target=storylandZombieSelectTarget(runtime,index,actors,runtime.playerPosition);
    else if(ped.halloweenDefending) {
        target=ped.halloweenTarget;
    }
    if(target<0||size_t(target)>=actors.size()||size_t(target)>=runtime.pedestrians.size()||
        !storylandHalloweenAmbientActor(runtime.pedestrians[size_t(target)]))return false;
    const auto& victim=runtime.pedestrians[size_t(target)];
    result=victim.torsoValid?victim.torso:actors[size_t(target)].position;
    if(!victim.torsoValid)result.z+=1.05f;
    return true;
}
