#pragma once

#include "src/storyland/storyland_screen_droplets.h"
#include <algorithm>
#include <array>
#include <cmath>

// A tapered surface streak extends behind a moving water droplet. Coordinates
// and scene UVs are relative to the current viewport, with Y pointing down.
inline bool storylandUltraDropletTrailQuad(const StorylandScreenDroplet& drop,
    int width,int height,std::array<StorylandScreenDropletVertex,4>& vertices) {
    if(drop.blood || drop.trickleTrail || width<=0 || height<=0 ||
        !std::isfinite(drop.x) || !std::isfinite(drop.y) ||
        !std::isfinite(drop.size) || !std::isfinite(drop.trailLength) ||
        !std::isfinite(drop.velocityX) || !std::isfinite(drop.velocityY))return false;
    const float speed=std::hypot(drop.velocityX,drop.velocityY);
    if(speed<.1f || drop.trailLength<1.0f || drop.size<=0.0f)return false;
    const float scale=float(height)/480.0f;
    const float directionX=drop.velocityX/speed,directionY=drop.velocityY/speed;
    const float normalX=-directionY,normalY=directionX;
    const float trail=std::clamp(drop.trailLength,0.0f,80.0f)*scale;
    const float half=std::clamp(drop.size*.20f,.30f,6.0f)*scale;
    const float endX=drop.x-directionX*trail,endY=drop.y-directionY*trail;
    const auto make=[&](float x,float y,float u,float v) {
        return StorylandScreenDropletVertex{x,y,u,v,x/float(width),1.0f-y/float(height)};
    };
    vertices={make(endX-normalX*half*.25f,endY-normalY*half*.25f,0.0f,0.0f),
              make(endX+normalX*half*.25f,endY+normalY*half*.25f,0.0f,1.0f),
              make(drop.x+normalX*half,drop.y+normalY*half,1.0f,1.0f),
              make(drop.x-normalX*half,drop.y-normalY*half,1.0f,0.0f)};
    return true;
}
