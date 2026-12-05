#pragma once
#include "src/leeds/leeds_anim.h"
#include "src/storyland/storyland_vehicle_entry.h"
#include "src/storyland/storyland_vehicle_occupants.h"

inline bool storylandVehicleAnimationEndRoot(const std::vector<StorylandAnimTrack>& tracks,
    std::array<float,3>& result) {
    if(tracks.empty())return false;
    const auto& sequence=tracks.front();
    if(sequence.channelIndex!=0||sequence.keyStride==0||sequence.keys.empty()||
        (sequence.channelFlags&7u)==0)return false;
    std::array<float,3> root{};
    if(sequence.channelFlags&2u) {
        const auto& last=sequence.keys.back();
        root={last.tx,last.ty,last.tz};
        if(!std::all_of(root.begin(),root.end(),[](float value){return std::isfinite(value);}))return false;
    }
    result=root;
    return true;
}

struct StorylandVehicleCloseClipSample {
    bool shuffle=false;
    float fraction=0;
};

inline StorylandVehicleCloseClipSample storylandSampleVehicleCloseClip(float fraction,
    float closeSeconds,float shuffleSeconds) {
    const float elapsed=std::clamp(fraction,0.0f,1.0f)*(closeSeconds+shuffleSeconds);
    if(closeSeconds>0&&elapsed<closeSeconds)return {false,elapsed/closeSeconds};
    return {true,shuffleSeconds>0?std::clamp((elapsed-closeSeconds)/shuffleSeconds,0.0f,1.0f):1.0f};
}

inline void storylandOrientVehicleEntryFrame(const StorylandVehicleDefinition& definition,
    StorylandVehicleEntryVariant variant,StorylandVehiclePhase phase,StorylandVehicleMatrix& frame) {
    if(!definition.twoWheels()||variant!=StorylandVehicleEntryVariant::BikeFront||
        phase==StorylandVehiclePhase::Approach||phase==StorylandVehiclePhase::Done)return;
    for(size_t axis=0;axis<3;++axis) {
        frame[axis]=-frame[axis];
        frame[4+axis]=-frame[4+axis];
    }
}

inline std::array<float,3> storylandVehicleEntryPoseAnchor(const StorylandVehicleDefinition& definition,
    StorylandVehicleEntryVariant variant,StorylandVehiclePhase phase,float fraction,bool doorMissing,
    const StorylandModelPoint& start,const StorylandModelPoint& current,const StorylandModelPoint& end,
    const std::array<float,3>& door,float modelRotationDegrees) {
    using Phase=StorylandVehiclePhase;
    const auto passenger=storylandVehicleEntrySeatTarget(definition,variant,Phase::GetIn,0,doorMissing);
    if(phase==Phase::GetIn)
        return storylandVehicleWarpMotion(start,current,end,door,passenger,fraction,modelRotationDegrees);
    if(phase==Phase::GetOut)
        return storylandVehicleWarpMotion(start,current,end,{0,0,0},door,fraction,modelRotationDegrees);
    if(phase==Phase::CloseInside) {
        if(variant==StorylandVehicleEntryVariant::PassengerSideDriver) {
            const float close=doorMissing?0:
                definition.sideTransitionTiming[1].seconds[unsigned(Phase::CloseInside)];
            const auto sample=storylandSampleVehicleCloseClip(fraction,close,definition.shuffleSeconds);
            return storylandVehicleWarpMotion(start,current,end,passenger,
                sample.shuffle?std::array<float,3>{}:passenger,sample.fraction,modelRotationDegrees);
        }
        return storylandVehicleWarpMotion(start,current,end,{0,0,0},{0,0,0},fraction,modelRotationDegrees);
    }
    return storylandVehicleWarpMotion(start,current,end,door,door,fraction,modelRotationDegrees);
}
