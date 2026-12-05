#pragma once
#include "src/leeds/leeds_native_world.h"
#include <algorithm>
#include <array>
#include <cmath>

// Sample nearby cells of actual water coverage; these lights illuminate
// geometry locally and are emitted only by the enhanced Aero profiles.
template<class Emit>
void storylandVisitLavaLights(const StorylandNativeWorld& world,const std::array<float,3>& focus,Emit emit) {
    if(!world.waterEnabled)return;
    const float gridX=std::floor(focus[0]/8.0f)*8.0f,gridY=std::floor(focus[1]/8.0f)*8.0f;
    unsigned emitted=0;
    for(int ring=0;ring<=1&&emitted<4;++ring)for(int y=-ring;y<=ring&&emitted<4;++y)
        for(int x=-ring;x<=ring&&emitted<4;++x) {
            if(ring&&std::abs(x)!=ring&&std::abs(y)!=ring)continue;
            const float px=gridX+x*8.0f,py=gridY+y*8.0f;
            float height=0;bool water=false;
            if(world.waterGrid.valid)water=world.waterGrid.heightAt(px,py,height);
            else for(const auto& region:world.water)if(px>=region.west&&px<=region.east&&
                py>=region.south&&py<=region.north) {height=region.height;water=true;break;}
            if(!water||!std::isfinite(height)||std::fabs(focus[2]-height)>14.0f)continue;
            emit(std::array<float,3>{px,py,height+.35f},std::array<float,3>{.24f,.055f,.008f},9.0f);
            ++emitted;
        }
}
