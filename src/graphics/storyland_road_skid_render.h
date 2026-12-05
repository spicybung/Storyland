#pragma once

#include "src/storyland/storyland_vehicle_effects.h"
#include "src/re/reVCS/runtime/Blood.h"

template<class Emit>
void storylandVisitRoadSkidTrail(const StorylandRoadSkidTrail& trail,int area,uint32_t now,
    Emit emit,std::array<float,3> lighting={1,1,1}) {
    if(trail.area!=area||trail.count<2||trail.count>trail.points.size())return;
    unsigned fade=trail.vcs?190:255;
    if(!trail.active&&int32_t(now-trail.fadeStart)>=0) {
        if(int32_t(now-trail.fadeEnd)>=0)return;
        fade=unsigned(uint64_t(fade)*uint32_t(trail.fadeEnd-now)/uint32_t(trail.fadeEnd-trail.fadeStart));
    }
    std::array<float,3> rgb{};
    switch(trail.type) {
    case StorylandRoadSkidType::Normal:break;
    case StorylandRoadSkidType::Mud:rgb=trail.vcs?std::array<float,3>{50,30,9}:std::array<float,3>{90,62,9};break;
    case StorylandRoadSkidType::Sand:rgb=trail.vcs?std::array<float,3>{45,45,30}:std::array<float,3>{108,108,96};break;
    case StorylandRoadSkidType::Blood:rgb=trail.vcs?std::array<float,3>{60,15,4}:std::array<float,3>{132,34,11};break;
    }
    const float alpha=float((trail.vcs?70u:128u)*fade/256u)/255.0f;
    const auto vertex=[&](unsigned index,float side) {
        const auto& point=trail.points[index];
        const auto& offset=trail.sides[index];
        const bool endpoint=index==0||(!trail.active&&index+1==trail.count);
        const std::array<float,4> color{std::clamp(rgb[0]*lighting[0]/255,0.0f,1.0f),
            std::clamp(rgb[1]*lighting[1]/255,0.0f,1.0f),
            std::clamp(rgb[2]*lighting[2]/255,0.0f,1.0f),endpoint?0.0f:alpha};
        emit(StorylandNativePoint{point.x+offset.x*side,point.y+offset.y*side,point.z+.1f},
            color,std::array<float,2>{side>0?0.0f:1.0f,float(index)*5.01f});
    };
    for(unsigned index=1;index<trail.count;++index) {
        vertex(index-1,1);vertex(index,1);vertex(index,-1);vertex(index-1,-1);
    }
}

template<class Emit>
void storylandVisitRoadSkid(const StorylandRoadSkid& skid,int area,Emit emit,bool textured=false) {
    if(skid.area!=area||skid.remaining<=0||!std::isfinite(skid.width)||skid.width<=0)return;
    const float dx=skid.end.x-skid.start.x,dy=skid.end.y-skid.start.y,dz=skid.end.z-skid.start.z;
    StorylandNativePoint side{dy*skid.normal.z-dz*skid.normal.y,
        dz*skid.normal.x-dx*skid.normal.z,dx*skid.normal.y-dy*skid.normal.x};
    const float length=std::hypot(side.x,side.y,side.z);
    if(!std::isfinite(length)||length<.0001f)return;
    const float scale=skid.width*.5f/length;
    side.x*=scale;side.y*=scale;side.z*=scale;
    const std::array<float,4> color{skid.blood?StorylandVcsBlood::SkidRed:.025f,
        skid.blood?StorylandVcsBlood::SkidGreen:.025f,skid.blood?StorylandVcsBlood::SkidBlue:.025f,
        (skid.blood?StorylandVcsBlood::SkidAlpha:.6f)*std::clamp(skid.opacity,0.0f,1.0f)*
            std::clamp(skid.remaining/std::max(.001f,skid.fadeSeconds),0.0f,1.0f)};
    const auto point=[&](const StorylandNativePoint& center,float amount) {
        return StorylandNativePoint{center.x+side.x*amount,center.y+side.y*amount,center.z+side.z*amount};
    };
    const auto strip=[&](float left,float right) {
        emit(point(skid.start,left),color,std::array<float,2>{(left+1)*.5f,skid.textureStart});
        emit(point(skid.end,left),color,std::array<float,2>{(left+1)*.5f,skid.textureEnd});
        emit(point(skid.end,right),color,std::array<float,2>{(right+1)*.5f,skid.textureEnd});
        emit(point(skid.start,right),color,std::array<float,2>{(right+1)*.5f,skid.textureStart});
    };
    if(skid.blood&&!textured) {
        strip(-1.0f,-.45f);strip(-.3f,.3f);strip(.45f,1.0f);
    } else strip(-1.0f,1.0f);
}
