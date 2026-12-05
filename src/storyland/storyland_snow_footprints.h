#pragma once

#include "src/leeds/leeds_native_world.h"
#include "src/storyland/storyland_play_test_camera.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

struct StorylandSnowFootstepState {
    StorylandNativePoint previous{};
    float distance=0;
    bool valid=false,left=true;
};

struct StorylandSnowFootprint {
    StorylandNativePoint position{},normal{0,0,1};
    float heading=0,remaining=0;
    bool left=false;
};

struct StorylandSnowFootprints {
    static constexpr size_t Maximum=512;
    static constexpr float Lifetime=22,FadeSeconds=6;
    std::array<StorylandSnowFootprint,Maximum> marks{};
    size_t next=0;

    void clear() {
        for(auto& mark:marks)mark.remaining=0;
        next=0;
    }

    void advance(float seconds,bool enabled) {
        if(!enabled) {clear();return;}
        if(!std::isfinite(seconds)||seconds<=0)return;
        for(auto& mark:marks)mark.remaining=std::max(0.0f,mark.remaining-seconds);
    }

    void add(StorylandSnowFootprint mark) {
        mark.remaining=Lifetime;
        marks[next]=mark;
        next=(next+1)%Maximum;
    }

    size_t activeCount() const {
        return size_t(std::count_if(marks.begin(),marks.end(),
            [](const auto& mark){return mark.remaining>0;}));
    }
};

inline bool storylandSnowFootprintSurface(const StorylandNativeWorld& world,
    StorylandNativePoint point,StorylandNativePoint& contact,StorylandNativePoint& normal) {
    if(!std::isfinite(point.x)||!std::isfinite(point.y)||!std::isfinite(point.z))return false;
    const StorylandNativePoint top{point.x,point.y,point.z+.3f};
    const StorylandNativePoint bottom{point.x,point.y,point.z-.45f};
    uint8_t surface=0;
    const float hit=storylandTraceNativeGround(world,top,bottom,surface,&normal);
    if(!std::isfinite(hit)||hit<0||hit>=1||!std::isfinite(normal.z)||normal.z<.8f)return false;
    contact={point.x,point.y,top.z+(bottom.z-top.z)*hit};
    float water=0;
    if(storylandNativeWaterHeight(world,point.x,point.y,water)&&water>contact.z+.02f)return false;
    const StorylandNativePoint roofStart{point.x,point.y,contact.z+.2f};
    const StorylandNativePoint roofEnd{point.x,point.y,contact.z+30};
    if(storylandTraceNativeSegment(world,roofStart,roofEnd)<1.0f)return false;
    return true;
}

inline void storylandUpdateSnowFootsteps(StorylandSnowFootprints& footprints,
    StorylandSnowFootstepState& state,const StorylandNativeWorld& world,
    const StorylandNativePoint& position,float heading,bool walkingOnSnow) {
    if(!walkingOnSnow||!std::isfinite(heading)||!std::isfinite(position.x)||
        !std::isfinite(position.y)||!std::isfinite(position.z)) {
        state={};return;
    }
    if(!state.valid) {state.previous=position;state.valid=true;return;}
    const auto previous=state.previous;
    state.previous=position;
    const float distance=std::hypot(position.x-previous.x,position.y-previous.y);
    if(!std::isfinite(distance)||distance>3||std::fabs(position.z-previous.z)>.65f) {
        state.distance=0;return;
    }
    if(distance<.0001f)return;
    constexpr float stepLength=.58f;
    const float pending=state.distance+distance;
    const unsigned steps=std::min(2u,unsigned(pending/stepLength));
    const float radians=heading*.0174532925199433f;
    for(unsigned step=0;step<steps;++step) {
        const float progress=std::clamp((stepLength-state.distance+step*stepLength)/distance,0.0f,1.0f);
        const float side=state.left?.105f:-.105f;
        StorylandNativePoint foot{previous.x+(position.x-previous.x)*progress-std::sin(radians)*side,
            previous.y+(position.y-previous.y)*progress+std::cos(radians)*side,
            previous.z+(position.z-previous.z)*progress};
        StorylandSnowFootprint mark;
        if(storylandSnowFootprintSurface(world,foot,mark.position,mark.normal)) {
            mark.heading=heading;mark.left=state.left;
            footprints.add(mark);
        }
        state.left=!state.left;
    }
    state.distance=std::fmod(pending,stepLength);
}

template<class Emit>
void storylandVisitSnowFootprint(const StorylandSnowFootprint& mark,Emit emit) {
    if(mark.remaining<=0||mark.normal.z<.8f)return;
    const float angle=mark.heading*.0174532925199433f;
    StorylandNativePoint forward{std::cos(angle),std::sin(angle),0};
    forward.z=-(mark.normal.x*forward.x+mark.normal.y*forward.y)/mark.normal.z;
    const float length=std::hypot(forward.x,forward.y,forward.z);
    forward.x/=length;forward.y/=length;forward.z/=length;
    StorylandNativePoint side{mark.normal.y*forward.z-mark.normal.z*forward.y,
        mark.normal.z*forward.x-mark.normal.x*forward.z,
        mark.normal.x*forward.y-mark.normal.y*forward.x};
    const float sideLength=std::hypot(side.x,side.y,side.z);
    if(!std::isfinite(sideLength)||sideLength<.001f)return;
    side.x/=sideLength;side.y/=sideLength;side.z/=sideLength;
    const float mirror=mark.left?1.0f:-1.0f;
    const auto point=[&](float along,float across) {
        return StorylandNativePoint{
            mark.position.x+forward.x*along+side.x*across*mirror+mark.normal.x*.012f,
            mark.position.y+forward.y*along+side.y*across*mirror+mark.normal.y*.012f,
            mark.position.z+forward.z*along+side.z*across*mirror+mark.normal.z*.012f};
    };
    const std::array<float,4> color{.16f,.18f,.20f,
        .46f*std::clamp(mark.remaining/StorylandSnowFootprints::FadeSeconds,0.0f,1.0f)};
    constexpr std::array<std::array<float,2>,6> sole{{
        {-.025f,-.055f},{.12f,-.06f},{.17f,-.025f},
        {.155f,.05f},{.06f,.065f},{-.025f,.035f}}};
    const auto triangle=[&](const auto& first,const auto& second,const auto& third) {
        emit(point(first[0],first[1]),color);
        emit(point(second[0],second[1]),color);
        emit(point(third[0],third[1]),color);
    };
    for(size_t index=1;index+1<sole.size();++index)triangle(sole[0],sole[index],sole[index+1]);
    constexpr std::array<std::array<float,2>,4> heel{{
        {-.14f,-.05f},{-.05f,-.05f},{-.05f,.035f},{-.14f,.035f}}};
    triangle(heel[0],heel[1],heel[2]);triangle(heel[0],heel[2],heel[3]);
}
