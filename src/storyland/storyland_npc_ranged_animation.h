#pragma once

#include "src/storyland/storyland_weapon_types.h"
#include <cmath>
#include <cstdint>

struct StorylandNpcRangedTiming {
    int32_t fireId=201,reloadId=203;
    float duration=0,loopStart=0,loopEnd=0,fireTime=0;
    float reloadDuration=0,reloadSoundTime=0;
};

inline bool storylandNpcFireMarkerCrossed(float previous,float current,float marker) {
    return std::isfinite(previous)&&std::isfinite(current)&&std::isfinite(marker)&&
        previous<=marker&&current>marker;
}

template<class Duration>
bool storylandNpcRangedAnimation(bool vcs,bool police,const StorylandWeaponDefinition& weapon,
    Duration duration,StorylandNpcRangedTiming& result) {
    result={};
    if(weapon.fireType!=1||weapon.animationGroup<0||(weapon.nativeFlags&(0x1000u|0x200000u)))return false;
    const bool thirdAction=police&&(weapon.nativeFlags&0x40000u);
    result.fireId=(vcs?214:201)+(thirdAction?4:0);
    result.reloadId=vcs?216:203;
    result.loopStart=thirdAction?11.0f/30.0f:weapon.animationLoopStart;
    result.loopEnd=thirdAction?19.0f/30.0f:weapon.animationLoopEnd;
    result.fireTime=thirdAction?14.0f/30.0f:weapon.animationFireTime;
    if(vcs&&thirdAction) {
        // SLUS_215.90 CPed::Attack 0x1D2888..0x1D28A8.
        result.loopStart=0.36666667461395264f;
        result.loopEnd=0.63333338499069214f;
        result.fireTime=0.46666669845581055f;
    }
    result.duration=duration(weapon.animationGroup,result.fireId);
    if(!std::isfinite(result.duration)||!std::isfinite(result.loopStart)||
        !std::isfinite(result.loopEnd)||!std::isfinite(result.fireTime)||
        result.duration<=0||result.loopStart<0||result.loopEnd<=result.loopStart||
        result.loopEnd>result.duration||result.fireTime<result.loopStart||
        result.fireTime>result.loopEnd||result.fireTime>=result.duration)return false;
    if(weapon.nativeFlags&0x8000u) {
        const float reload=duration(weapon.animationGroup,result.reloadId);
        if(std::isfinite(reload)&&reload>0) {
            result.reloadDuration=reload;
            const float fraction=weapon.animationGroup==13?.5f:
                weapon.animationGroup==14||weapon.animationGroup==17||weapon.animationGroup==20?.7f:.75f;
            result.reloadSoundTime=reload*fraction;
        }
    }
    return true;
}
