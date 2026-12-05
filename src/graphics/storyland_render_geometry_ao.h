#pragma once

#include "src/graphics/storyland_render_geometry_bvh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Diffuse ambient visibility estimated by cosine-weighted hemisphere rays.
// Rays intersect actual decoded render triangles, not the screen depth buffer.
// The caller controls sample count, maximum distance and surface bias.
template<class Accept>
inline float storylandGeometryAmbientVisibilityFiltered(const StorylandRenderSceneBvh& scene,
    const std::array<float,3>& position,const std::array<float,3>& normal,
    float radius,unsigned samples,float bias,uint32_t rotation,Accept accept) {
    using namespace storyland_render_bvh;
    if (!finite(position) || !finite(normal) || !std::isfinite(radius) || radius<=0 ||
        !std::isfinite(bias) || bias<0 || bias>=radius || !samples) return 1.0f;
    const float normalSquared=dot(normal,normal);
    if (!std::isfinite(normalSquared) || normalSquared<1.e-12f) return 1.0f;
    const float invNormal=1.0f/std::sqrt(normalSquared);
    const Point n{normal[0]*invNormal,normal[1]*invNormal,normal[2]*invNormal};
    const Point reference=std::abs(n[2])<.9f?Point{0,0,1}:Point{0,1,0};
    auto tangent=cross(reference,n);
    const float inverseTangent=1.0f/std::sqrt(dot(tangent,tangent));
    for(float& component:tangent)component*=inverseTangent;
    const auto bitangent=cross(n,tangent);
    const Point origin{position[0]+n[0]*bias,position[1]+n[1]*bias,position[2]+n[2]*bias};
    const auto reverseBits=[](uint32_t bits) {
        bits=(bits<<16)|(bits>>16);
        bits=((bits&0x55555555u)<<1)|((bits&0xaaaaaaaau)>>1);
        bits=((bits&0x33333333u)<<2)|((bits&0xccccccccu)>>2);
        bits=((bits&0x0f0f0f0fu)<<4)|((bits&0xf0f0f0f0u)>>4);
        return ((bits&0x00ff00ffu)<<8)|((bits&0xff00ff00u)>>8);
    };
    constexpr float twoPi=6.2831853071795864769f;
    unsigned visible=0;
    for (unsigned index=0;index<samples;++index) {
        const float radial=std::sqrt((float(index)+.5f)/float(samples));
        const float height=std::sqrt(std::max(0.0f,1.0f-radial*radial));
        const float phase=twoPi*float(double(reverseBits(index)^rotation)/4294967296.0);
        const float x=radial*std::cos(phase),y=radial*std::sin(phase);
        StorylandRenderRay ray;
        ray.origin=origin;
        ray.direction={tangent[0]*x+bitangent[0]*y+n[0]*height,
            tangent[1]*x+bitangent[1]*y+n[1]*height,
            tangent[2]*x+bitangent[2]*y+n[2]*height};
        ray.minimum=0.0f;ray.maximum=radius-bias;
        StorylandRenderHit hit;
        if(!scene.traceFiltered(ray,hit,accept))++visible;
    }
    return float(visible)/float(samples);
}

inline float storylandGeometryAmbientVisibility(const StorylandRenderSceneBvh& scene,
    const std::array<float,3>& position,const std::array<float,3>& normal,
    float radius,unsigned samples,float bias=0.01f,uint32_t rotation=0) {
    return storylandGeometryAmbientVisibilityFiltered(scene,position,normal,radius,samples,bias,rotation,
        [](uint32_t,uint32_t,float,float){return true;});
}

// Normals need the inverse transpose under nonuniform scale or shear.
inline bool storylandGeometryWorldNormal(const std::array<float,16>& inverse,
    const std::array<float,3>& local,std::array<float,3>& world) {
    if (!storyland_render_bvh::finite(local)) return false;
    world={inverse[0]*local[0]+inverse[1]*local[1]+inverse[2]*local[2],
        inverse[4]*local[0]+inverse[5]*local[1]+inverse[6]*local[2],
        inverse[8]*local[0]+inverse[9]*local[1]+inverse[10]*local[2]};
    const float square=storyland_render_bvh::dot(world,world);
    if(!std::isfinite(square)||square<1.e-12f)return false;
    const float scale=1.0f/std::sqrt(square);
    for(float& value:world)value*=scale;
    return true;
}
