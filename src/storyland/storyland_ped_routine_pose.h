#pragma once

#include "src/storyland/storyland_ped_routine.h"
#include "src/storyland/storyland_play_test.h"

inline bool storylandSamplePedRoutinePose(StorylandPlayTestAnimation& animation,
    const StorylandModelFile& model,const StorylandPedRoutineState& routine,bool vcs,
    float presentationSeconds,StorylandAnimationBlendState& blend,
    std::vector<StorylandModelPoint>& points,std::string& error,bool skinGeometry=true) {
    const int32_t id=storylandPedRoutineAnimation(routine,vcs);
    if(id<0)return false;
    const float duration=animation.retailAnimationDuration(id,0);
    if(!std::isfinite(duration)||duration<=0)return false;
    blend.upperActive=false;blend.weaponAiming=false;blend.weaponAimBlend=0;
    blend.weaponAimDirectionValid=false;
    return animation.sampleRetailAnimationId(model,id,storylandPedRoutineAnimationTime(routine),
        points,error,0,&blend.boneFrames,StorylandPlayTestMotion::Idle,-1,1,skinGeometry,
        &blend.poseTransition,routine.phase==StorylandPedRoutinePhase::CrossRoadLook||
            routine.fleeRecoveryWalking?8.0f:4.0f,
        -1,presentationSeconds);
}
