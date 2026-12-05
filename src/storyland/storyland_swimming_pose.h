#pragma once

#include "src/storyland/storyland_water.h"
#include "src/storyland/storyland_play_test.h"
#include "src/storyland/storyland_weapon_attachment.h"

inline float storylandSurfaceSwimmingPoseTime(const StorylandCharacterWaterState& water,
    bool alive,float presentationSeconds,float duration,StorylandAnimationBlendState& blend) {
    float time=water.surfaceAnimationTime;
    if(alive)blend.waterDeathStartedAt=-1;
    else if(water.drowning&&std::isfinite(presentationSeconds)) {
        if(blend.waterDeathStartedAt<0||presentationSeconds<blend.waterDeathStartedAt) {
            blend.waterDeathStartedAt=presentationSeconds;
            blend.waterDeathAnimationTime=std::clamp(water.surfaceAnimationTime,0.0f,duration);
        }
        time=std::min(duration,blend.waterDeathAnimationTime+
            std::max(0.0f,presentationSeconds-blend.waterDeathStartedAt));
    } else time=duration*.95f;
    return time;
}

inline bool storylandSampleSurfaceSwimmingPose(StorylandPlayTestAnimation& animation,
    const StorylandModelFile& model,const StorylandCharacterWaterState& water,
    bool alive,float presentationSeconds,StorylandAnimationBlendState& blend,
    std::vector<StorylandModelPoint>& points,std::string& error,bool skinGeometry=true) {
    if(!water.active||(water.diving&&alive&&!water.drowning)) {
        blend.waterDeathStartedAt=-1;
        return false;
    }
    const int32_t id=!alive||water.drowning?152:
        water.surfaceAnimationId>=250&&water.surfaceAnimationId<=253?water.surfaceAnimationId:250;
    const int32_t group=id<250?0:60;
    const float duration=animation.retailAnimationDuration(id,group);
    if(!std::isfinite(duration)||duration<=0)return false;
    const float time=storylandSurfaceSwimmingPoseTime(water,alive,presentationSeconds,duration,blend);
    blend.upperActive=false;blend.weaponAiming=false;blend.weaponAimBlend=0;
    blend.weaponAimDirectionValid=false;
    return animation.sampleRetailAnimationId(model,id,time,points,error,group,
        &blend.boneFrames,StorylandPlayTestMotion::Idle,-1,alive?1.0f:.99f,
        skinGeometry,&blend.poseTransition,alive?4.0f:1000.0f,-1,presentationSeconds);
}

inline void storylandCaptureSwimmingLimbs(StorylandCharacterWaterState& water,
    const StorylandModelFile& model,const std::vector<std::array<float,16>>& frames,
    const std::array<float,16>& worldFrame) {
    auto& state=water.particles;
    state.limbSampleMask=0;
    if(!water.active||water.diving||water.underwater)return;
    // SLUS-21590 0x1F4078 uses CPed nodes 5,6,9,10. Native 0x3A8270
    // maps those nodes to these hand/foot skin identifiers.
    constexpr std::array<uint32_t,4> bones{34,24,43,53};
    for(unsigned index=0;index<bones.size();++index) {
        StorylandNativePoint point;
        if(!storylandPoseBoneWorldPoint(model,frames,bones[index],worldFrame,point))continue;
        state.limbPositions[index]={point.x,point.y,point.z};
        state.limbSampleMask|=uint8_t(1u<<index);
    }
}
