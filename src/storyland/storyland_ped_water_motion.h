#pragma once

#include "src/storyland/storyland_play_test.h"
#include "src/storyland/storyland_player_reactions.h"
#include "src/storyland/storyland_water.h"
#include <cmath>

// VCS has a separate surface-swimming bank. LCS keeps its existing
// drowning motion. Death is selected before this helper is called.
inline StorylandPlayTestMotion storylandPedWaterMotion(bool vcs,
    const StorylandCharacterWaterState& water, float movementSpeed) {
    if (!vcs || water.drowning) return StorylandPlayTestMotion::Drown;
    if (std::isfinite(movementSpeed) && movementSpeed > 0.01f)
        return water.surfaceAnimationId==253?StorylandPlayTestMotion::SwimFast:
            StorylandPlayTestMotion::Swim;
    return StorylandPlayTestMotion::SwimIdle;
}

inline float storylandStepPedSurfaceSwimming(StorylandCharacterWaterState& water,
    uint8_t movementState,float seconds,const StorylandPlayerReactionBindings& animation,
    float movementAmount=1.0f) {
    if(!std::isfinite(seconds)||seconds<=0)return 0;
    const float duration=std::min(seconds,.1f);
    if(!std::isfinite(movementAmount))movementAmount=0;
    movementAmount=std::clamp(movementAmount,0.0f,1.0f);
    const bool moving=!water.drowning&&movementState>1&&movementAmount>0;
    const int32_t id=water.drowning?152:!moving?250:movementState>=5?253:
        movementState>=4?252:251;
    const int32_t group=id==152?0:60;
    const float clipDuration=animation.duration?animation.duration(id,group):0;
    if(water.surfaceAnimationId!=id) {
        const int32_t previous=water.surfaceAnimationId;
        const float previousDuration=previous>=0&&animation.duration?
            animation.duration(previous,previous==152?0:60):0;
        const bool sharedPhase=previous>=251&&previous<=253&&id>=251&&id<=253;
        water.surfaceAnimationTime=sharedPhase&&previousDuration>0&&clipDuration>0?
            std::fmod(std::max(0.0f,water.surfaceAnimationTime),previousDuration)*
                clipDuration/previousDuration:0;
        water.surfaceAnimationId=id;
    }
    if(!std::isfinite(water.surfaceAnimationTime)||water.surfaceAnimationTime<0)
        water.surfaceAnimationTime=0;
    const float advance=duration*(moving?movementAmount:1.0f);
    if(!std::isfinite(clipDuration)||clipDuration<=0||!animation.rootDelta) {
        water.surfaceAnimationTime+=advance;
        return moving?advance*(id==253?1.8f:.9f):0;
    }
    const float begin=std::fmod(water.surfaceAnimationTime,clipDuration);
    const float first=std::min(advance,clipDuration-begin);
    float distance=0;
    const auto segment=[&](float from,float to) {
        const auto root=animation.rootDelta(id,group,from,to);
        return std::isfinite(root.x)?std::max(0.0f,root.x):0.0f;
    };
    if(moving) {
        distance=segment(begin,begin+first);
        const float remaining=std::max(0.0f,advance-first);
        const float cycles=std::floor(remaining/clipDuration);
        if(cycles>0)distance+=cycles*segment(0,clipDuration);
        const float final=remaining-cycles*clipDuration;
        if(final>0)distance+=segment(0,final);
    }
    water.surfaceAnimationTime=id==152?std::min(water.surfaceAnimationTime+advance,clipDuration):
        std::fmod(begin+advance,clipDuration);
    return distance;
}

inline StorylandCharacterWaterBody storylandSamplePedWaterBody(
    const StorylandNativeWorld& world,uint32_t model,const StorylandNativePoint& feet,
    float heading,float originOffset,float centerSurface) {
    StorylandCharacterWaterBody body;
    const auto found=world.collisionModels.find(model);
    if(found==world.collisionModels.end()||!std::isfinite(originOffset)||
        !std::isfinite(centerSurface)||!std::isfinite(heading))return body;
    const auto& collision=found->second;
    const auto minimum=collision.minimum,maximum=collision.maximum;
    if(!std::isfinite(minimum.x)||!std::isfinite(minimum.y)||!std::isfinite(minimum.z)||
        !std::isfinite(maximum.x)||!std::isfinite(maximum.y)||!std::isfinite(maximum.z)||
        maximum.x<=minimum.x||maximum.y<=minimum.y||maximum.z<=minimum.z)return body;
    body.originOffset=originOffset;body.minimumZ=minimum.z;body.maximumZ=maximum.z;
    const float angle=(heading-90.0f)*.01745329251994329577f;
    const float cosine=std::cos(angle),sine=std::sin(angle);
    for(unsigned row=0;row<3;++row)for(unsigned column=0;column<3;++column) {
        const float x=minimum.x+(maximum.x-minimum.x)*float(column)*.5f;
        const float y=minimum.y+(maximum.y-minimum.y)*float(row)*.5f;
        float surface=centerSurface;
        if(!storylandNativeWaterHeight(world,feet.x+x*cosine-y*sine,feet.y+x*sine+y*cosine,surface))
            surface=centerSurface;
        body.surfaces[row*3+column]=surface;
    }
    body.valid=true;
    return body;
}
