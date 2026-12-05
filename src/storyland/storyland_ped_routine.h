#pragma once

#include "src/storyland/storyland_native_random.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

enum class StorylandPedRoutinePhase : uint8_t {
    None, TrafficLight, CrossRoad, CrossRoadLook, DoubleBack, FinishFlee, Chat, NoRoute
};

struct StorylandPedRoutineState {
    StorylandPedRoutinePhase phase=StorylandPedRoutinePhase::None;
    float remaining=0,animationTime=0,chatCooldown=0,chatCheck=0,speechDelay=0;
    int32_t chatPartner=-1;
    uint64_t chatPartnerIdentity=0;
    uint32_t routeNode=UINT32_MAX,routeNext=UINT32_MAX,random=0;
    bool crossingReady=false,rejoinRoute=false,fleeRecoveryWalking=false;
    bool chatTalking=false,chatScratching=false;

    bool active() const {return phase!=StorylandPedRoutinePhase::None;}
    bool chatting() const {return phase==StorylandPedRoutinePhase::Chat;}
    bool crossing() const {
        return phase==StorylandPedRoutinePhase::TrafficLight||
            phase==StorylandPedRoutinePhase::CrossRoad||phase==StorylandPedRoutinePhase::CrossRoadLook;
    }
    void clear() {
        if(chatting())chatCooldown=30.0f;
        phase=StorylandPedRoutinePhase::None;remaining=0;animationTime=0;
        chatPartner=-1;chatPartnerIdentity=0;speechDelay=0;
        fleeRecoveryWalking=false;
        chatTalking=false;chatScratching=false;
    }
    void begin(StorylandPedRoutinePhase next,float seconds) {
        clear();phase=next;remaining=std::max(0.0f,seconds);
    }
    void advance(float seconds) {
        if(!std::isfinite(seconds)||seconds<=0)return;
        const float dt=std::min(seconds,.1f);
        remaining=std::max(0.0f,remaining-dt);
        chatCooldown=std::max(0.0f,chatCooldown-dt);
        chatCheck=std::max(0.0f,chatCheck-dt);
        speechDelay=chatting()?speechDelay-dt:std::max(0.0f,speechDelay-dt);
        if(active()) {
            const float previous=animationTime;
            animationTime+=dt;
            if(phase==StorylandPedRoutinePhase::DoubleBack&&previous<1.0f&&animationTime>=1.0f)
                remaining=std::max(0.0f,remaining-.5f);
        }
    }
    uint32_t nextRandom() {
        if(!random)random=1;
        return storylandNativeRandom(random);
    }
    float roadLookSeconds() {
        if(!random)random=1;
        return 2.0f+float(storylandNativeRandomRange(random,3000))*.001f;
    }
};

// VCS PSP 0x12B140 / table 0x379280 and reLCS CPed::SetWaitState.
inline int32_t storylandPedRoutineAnimation(const StorylandPedRoutineState& routine,bool vcs) {
    switch(routine.phase) {
    case StorylandPedRoutinePhase::CrossRoad:return vcs?11:8;
    case StorylandPedRoutinePhase::DoubleBack:return routine.animationTime>=1.0f?148:(vcs?11:8);
    case StorylandPedRoutinePhase::CrossRoadLook:return 149;
    case StorylandPedRoutinePhase::FinishFlee:return routine.fleeRecoveryWalking?149:(vcs?12:9);
    case StorylandPedRoutinePhase::Chat:return routine.chatScratching?148:
        routine.chatTalking?(vcs?14:11):-1;
    default:return -1;
    }
}

inline float storylandPedRoutineAnimationTime(const StorylandPedRoutineState& routine) {
    return routine.phase==StorylandPedRoutinePhase::DoubleBack&&routine.animationTime>=1.0f?
        routine.animationTime-1.0f:routine.animationTime;
}

inline bool storylandPedRoutineChatTypes(int32_t first,int32_t second) {
    if(first<4||second<4||first>22||second>22)return false;
    if(first==second)return true;
    if(first==18||second==6)return false;
    return !(first>=7&&first<=15)&&!(second>=7&&second<=15);
}

inline bool storylandAdvancePedCrossingWait(StorylandPedRoutineState& routine,bool green,
    bool vehicleApproaching) {
    using Phase=StorylandPedRoutinePhase;
    if(routine.phase==Phase::TrafficLight) {
        if(routine.remaining>0||!green||vehicleApproaching)return true;
        routine.clear();routine.crossingReady=true;return false;
    }
    if(routine.phase==Phase::CrossRoad&&routine.remaining<=0) {
        if((routine.nextRandom()&1u)==0) {
            const float duration=routine.roadLookSeconds();
            routine.begin(Phase::CrossRoadLook,duration);
        } else {routine.clear();routine.crossingReady=true;}
    } else if(routine.phase==Phase::CrossRoadLook&&routine.remaining<=0) {
        routine.clear();routine.crossingReady=true;
    }
    return routine.crossing()||vehicleApproaching;
}
