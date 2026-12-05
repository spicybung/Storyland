#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

// reLCS CPlayerPed::ProcessControl computes the seek locomotion blend from
// the distance to the door, independently of the length of the chosen path.
inline float storylandVehicleSeekMoveRatio(float distance) {
    if(!std::isfinite(distance))return 0.0f;
    return std::clamp(2.0f*distance,0.0f,2.0f);
}

template<class Point>
struct StorylandVehicleApproachTimeline {
    std::vector<Point> points;
    std::vector<float> seconds;
    float ignoreTargetFrom=-1.0f;
};

// Time-parametrize the collision-checked route once. Changing the current
// speed must not move the player backwards by recomputing elapsed*speed.
template<class Point>
inline bool storylandBuildVehicleApproachTimeline(const std::vector<Point>& route,
    const Point& door,float walkSpeed,float runSpeed,bool walkOnly,
    std::size_t ignoreTargetSegment,StorylandVehicleApproachTimeline<Point>& result) {
    result={};
    if(route.empty()||!std::isfinite(walkSpeed)||!std::isfinite(runSpeed)||
       walkSpeed<=0.0f||runSpeed<=0.0f||!std::isfinite(door.x)||!std::isfinite(door.y))return false;
    result.points.push_back(route.front());result.seconds.push_back(0.0f);
    float total=0.0f;
    for(std::size_t segment=1;segment<route.size();++segment) {
        const auto& start=route[segment-1];const auto& end=route[segment];
        const float dx=end.x-start.x,dy=end.y-start.y,dz=end.z-start.z;
        const float length=std::hypot(dx,dy,dz);
        if(!std::isfinite(length)||length>50.0f)return false;
        if(segment==ignoreTargetSegment)result.ignoreTargetFrom=total;
        if(length<=0.00001f)continue;
        const unsigned count=std::max(1u,unsigned(std::ceil(length/.05f)));
        for(unsigned step=1;step<=count;++step) {
            const float fraction=float(step)/float(count);
            const float middle=(float(step)-.5f)/float(count);
            const float x=start.x+dx*middle,y=start.y+dy*middle;
            const float ratio=walkOnly?1.0f:std::max(1.0f,
                storylandVehicleSeekMoveRatio(std::hypot(x-door.x,y-door.y)));
            const float speed=walkSpeed+(runSpeed-walkSpeed)*(ratio-1.0f);
            if(!std::isfinite(speed)||speed<=0.0f)return false;
            total+=length/float(count)/speed;
            result.points.push_back({start.x+dx*fraction,start.y+dy*fraction,start.z+dz*fraction});
            result.seconds.push_back(total);
        }
    }
    return std::isfinite(total);
}

template<class Point>
inline Point storylandVehicleApproachPosition(const StorylandVehicleApproachTimeline<Point>& route,
    float seconds,float& speed) {
    speed=0.0f;
    if(route.points.empty()||route.points.size()!=route.seconds.size())return {};
    if(!std::isfinite(seconds)||seconds<=0.0f)return route.points.front();
    const auto next=std::upper_bound(route.seconds.begin(),route.seconds.end(),seconds);
    if(next==route.seconds.end())return route.points.back();
    const std::size_t right=std::size_t(next-route.seconds.begin()),left=right-1;
    const float span=route.seconds[right]-route.seconds[left];
    if(span<=0.0f)return route.points[right];
    const auto& a=route.points[left];const auto& b=route.points[right];
    const float amount=std::clamp((seconds-route.seconds[left])/span,0.0f,1.0f);
    speed=std::hypot(b.x-a.x,b.y-a.y,b.z-a.z)/span;
    return {a.x+(b.x-a.x)*amount,a.y+(b.y-a.y)*amount,a.z+(b.z-a.z)*amount};
}
