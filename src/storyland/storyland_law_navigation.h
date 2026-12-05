#pragma once
#include "src/leeds/leeds_native_world.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace StorylandLawNavigation {
using Point=StorylandNativePoint;
inline float distanceSquared(Point a,Point b,bool vertical=true) {
    const float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return x*x+y*y+(vertical?z*z:0);
}
inline uint32_t closestPedestrianNode(const StorylandNativePaths& paths,Point position) {
    float nearest=10000.0f;
    uint32_t result=UINT32_MAX;
    const auto consider=[&](uint32_t index) {
        if(index>=paths.nodes.size())return false;
        const auto& node=paths.nodes[index];
        if(node.vehicle||node.water)return false;
        const float distance=std::fabs(node.position.x-position.x)+std::fabs(node.position.y-position.y)+
            3.0f*std::fabs(node.position.z-position.z);
        if(distance<nearest) {nearest=distance;result=index;}
        return paths.vcs&&distance<.010000000707805157f;
    };
    if(paths.vcs&&paths.vcsSearchGrid.size()==2500) {
        // VCS FindNodeClosestToCoors 0x268880, pedestrian list at index 1.
        const auto cell=[](float coordinate,float offset) {
            return int(std::clamp(coordinate*.0125f+offset,0.0f,49.0f));
        };
        for(int y=cell(position.y-100,25);y<=cell(position.y+100,25);++y)
            for(int x=cell(position.x-100,30);x<=cell(position.x+100,30);++x)
                for(uint16_t index:paths.vcsSearchGrid[size_t(x)*50+y][1])if(consider(index))return result;
    } else {
        for(uint32_t index=0;index<paths.nodes.size();++index)consider(index);
    }
    return result;
}
inline Point widthAdjusted(const StorylandNativePathNode& node,uint16_t seed) {
    const float width=node.width*(31.0f/(500.0f*8.0f));
    return {node.position.x+width*(int(seed%16)-7),node.position.y+width*(int((seed/16)%16)-7),node.position.z};
}
// LCS SelectClosestNodeForSeek passes both distances by value and decrements
// the recursion count for each eligible link, not merely each depth.
inline void selectSeekNode(const StorylandNativePaths& paths,Point target,uint32_t node,
    float closeDistance,float farDistance,uint32_t closest,uint32_t firstLink,int runCount,uint32_t& selected,
    uint32_t blocked=UINT32_MAX) {
    if(node>=paths.nodes.size())return;
    for(const auto& link:paths.nodes[node].links) {
        const uint32_t next=link.target;
        if(next>=paths.nodes.size()||next==closest||next==firstLink||next==blocked)continue;
        if(paths.nodes[next].vehicle||paths.nodes[next].water)continue;
        const float distance=distanceSquared(target,paths.nodes[next].position,false);
        if(farDistance>distance) {
            if(closeDistance>distance) {selected=firstLink==UINT32_MAX?next:firstLink;farDistance=distance;}
            else {selected=closest;closeDistance=distance;}
        }
        if(--runCount>0)selectSeekNode(paths,target,next,closeDistance,farDistance,closest,
            firstLink==UINT32_MAX?next:firstLink,runCount,selected,blocked);
    }
}
inline uint32_t seekNode(const StorylandNativePaths& paths,Point position,Point target,uint16_t seed,
    uint32_t blocked=UINT32_MAX) {
    const auto closest=closestPedestrianNode(paths,position);
    if(closest==UINT32_MAX)return closest;
    uint32_t selected=UINT32_MAX;
    const float direct=distanceSquared(target,position,false);
    selectSeekNode(paths,target,closest,distanceSquared(target,paths.nodes[closest].position,false),
        direct,closest,UINT32_MAX,3,selected,blocked);
    if(selected==UINT32_MAX||distanceSquared(widthAdjusted(paths.nodes[selected],seed),position,false)>=direct)
        return UINT32_MAX;
    return selected;
}
struct Cover {
    int vehicle=-1;
    Point position{};
    uint32_t model=UINT32_MAX,routeSeed=0;
    uint32_t searchAfter=0,leaveAt=0,duckUntil=0;
    bool permitted=false,holding=false;
};
inline bool coverVehicleEligible(float squaredDistance,float speed,bool car,bool bus,bool van,bool big,unsigned occupants) {
    return squaredDistance<225.0f&&speed<=.02f*50.0f&&car&&!bus&&!van&&!big&&occupants<3;
}
inline Point coverPosition(const std::array<float,16>& matrix,Point target,unsigned occupants) {
    const float y=occupants==2?-.5f:occupants==1?.5f:0;
    const auto transform=[&](float x) {return Point{matrix[12]+matrix[0]*x+matrix[4]*y,
        matrix[13]+matrix[1]*x+matrix[5]*y,matrix[14]+matrix[2]*x+matrix[6]*y};};
    const auto right=transform(1.5f),left=transform(-1.5f);
    return distanceSquared(target,right)<=distanceSquared(target,left)?left:right;
}
} // namespace StorylandLawNavigation
