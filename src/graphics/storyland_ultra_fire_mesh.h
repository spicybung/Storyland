#pragma once

#include "src/graphics/storyland_particle_render.h"
#include "src/graphics/storyland_flow_deformation.h"
#include "src/graphics/storyland_flame_fractal.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

struct StorylandUltraFireMotion {
    bool enabled = false;
    float seconds = 0;
    StorylandNativePoint wind{};
    StorylandNativePoint sourceVelocity{};
    uint32_t seed = 0;
    float vortex = 0;
};

inline StorylandNativePoint storylandFireMix(const StorylandNativePoint& first,
    const StorylandNativePoint& second, float amount) {
    return {first.x+(second.x-first.x)*amount, first.y+(second.y-first.y)*amount,
        first.z+(second.z-first.z)*amount};
}

inline StorylandNativePoint storylandFireDifference(const StorylandNativePoint& first,
    const StorylandNativePoint& second) {
    return {first.x-second.x, first.y-second.y, first.z-second.z};
}

inline StorylandNativePoint storylandFireCross(const StorylandNativePoint& first,
    const StorylandNativePoint& second) {
    return {first.y*second.z-first.z*second.y, first.z*second.x-first.x*second.z,
        first.x*second.y-first.y*second.x};
}

inline float storylandFireLength(const StorylandNativePoint& point) {
    return std::hypot(point.x,point.y,point.z);
}

// The quad follows the native particle layout: upper left, lower left,
// lower right, upper right. Subdivision changes rendering only.
template<class Emit>
inline void storylandVisitUltraFireMesh(const StorylandNativeParticleQuad& quad,
    const StorylandUltraFireMotion& motion, const Emit& emit) {
    constexpr int segments=8;
    const auto bottom=storylandFireMix(quad.vertices[1],quad.vertices[2],.5f);
    const auto top=storylandFireMix(quad.vertices[0],quad.vertices[3],.5f);
    const auto heightAxis=storylandFireDifference(top,bottom);
    const float height=storylandFireLength(heightAxis);
    const auto widthAxis=storylandFireDifference(quad.vertices[2],quad.vertices[1]);
    const float width=storylandFireLength(widthAxis);
    if (!std::isfinite(height)||!std::isfinite(width)||height<1.0e-5f||width<1.0e-5f) return;
    auto depthAxis=storylandFireCross(widthAxis,heightAxis);
    const float depthLength=storylandFireLength(depthAxis);
    if (depthLength>1.0e-6f) {
        const float scale=width/depthLength;
        depthAxis.x*=scale;depthAxis.y*=scale;depthAxis.z*=scale;
    } else depthAxis={};
    const float seconds=std::isfinite(motion.seconds)?motion.seconds:0.0f;
    const float phase=float(motion.seed%997u)*.117f;
    const float vortex=std::isfinite(motion.vortex)?std::clamp(motion.vortex,0.0f,1.0f):0.0f;
    auto horizontal=[](float value) {return std::isfinite(value)?std::clamp(value,-25.0f,25.0f):0.0f;};
    const float windX=horizontal(motion.wind.x)-horizontal(motion.sourceVelocity.x);
    const float windY=horizontal(motion.wind.y)-horizontal(motion.sourceVelocity.y);
    const float bendScale=std::min(height*.035f,.09f);
    for(int row=0;row<=segments;++row) {
        const float rise=float(row)/float(segments);
        const float fade=rise*rise;
        const float angle=fade*(.38f*std::sin(seconds*1.3f+phase+rise*2.2f)+
            vortex*1.1f*std::sin(seconds*.9f+phase+rise*3.1f));
        const float cosine=std::cos(angle),sine=std::sin(angle);
        const float taper=1.0f-.38f*rise;
        const float irregular=1.0f+storylandFlameFractalEdge(rise,seconds,motion.seed)*fade;
        const auto left=storylandFireMix(quad.vertices[1],quad.vertices[0],rise);
        const auto right=storylandFireMix(quad.vertices[2],quad.vertices[3],rise);
        const auto center=storylandFireMix(left,right,.5f);
        const auto breadth=storylandFireDifference(right,left);
        const auto curl=storylandFireCurlOffset(center.x,center.y,center.z,rise,seconds,motion.seed);
        const float size=std::min(std::max(width,height)*.5f,2.5f);
        const float swirl=vortex*fade*std::min(width*.18f,.35f);
        const float swirlX=swirl*std::cos(seconds*1.5f+phase+rise*4.0f);
        const float swirlY=swirl*std::sin(seconds*1.5f+phase+rise*4.0f);
        for(int side=0;side<2;++side) {
            const float sign=side?.5f:-.5f;
            const float across=sign*taper*irregular;
            const StorylandNativePoint point{
                center.x+across*(breadth.x*cosine+depthAxis.x*sine)+curl.x*size+windX*bendScale*fade+swirlX,
                center.y+across*(breadth.y*cosine+depthAxis.y*sine)+curl.y*size+windY*bendScale*fade+swirlY,
                center.z+across*(breadth.z*cosine+depthAxis.z*sine)+curl.z*size};
            const auto& uvBottom=quad.uv[side?2:1];
            const auto& uvTop=quad.uv[side?3:0];
            const std::array<float,2> uv{uvBottom[0]+(uvTop[0]-uvBottom[0])*rise,
                uvBottom[1]+(uvTop[1]-uvBottom[1])*rise};
            emit(point,uv);
        }
    }
}
