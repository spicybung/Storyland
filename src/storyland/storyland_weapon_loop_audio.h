#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

struct StorylandWeaponLoopAudioState {
    uint64_t identity=0;
    int speaker=-2;
    float updated=-1.0f,expires=-1.0f;

    bool matches(uint64_t otherIdentity,int otherSpeaker) const {
        if(updated<0.0f)return false;
        return identity||otherIdentity?identity&&identity==otherIdentity:speaker==otherSpeaker;
    }

    void refresh(uint64_t otherIdentity,int otherSpeaker,float now,float interval) {
        if(!std::isfinite(now)||!std::isfinite(interval)) {*this={};return;}
        identity=otherIdentity;speaker=otherSpeaker;updated=now;
        expires=now+std::clamp(interval*1.5f,0.12f,0.5f);
    }

    bool live(float now) const {
        return std::isfinite(now)&&updated>=0.0f&&now>=updated&&now<=expires;
    }
};
