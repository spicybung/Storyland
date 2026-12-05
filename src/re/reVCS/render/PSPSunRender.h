#pragma once

#include "src/re/reVCS/render/PSPSky.h"
#include "src/storyland/storyland_script_corona.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

struct StorylandVcsPspSunVertex {
    float x=0,y=0,u=0,v=0;
};

struct StorylandVcsPspSunSprite {
    std::array<StorylandVcsPspSunVertex,4> vertices{};
    std::array<float,3> color{};
    float depth=0;
    uint16_t nativeDepth=0;
    unsigned texture=0;
    bool depthTest=false;
};

inline StorylandVcsPspProjection storylandVcsPspProjectSun(
    const std::array<float,3>& position,const float* view,const float* projection,
    float fieldOfView=0) {
    if(!view||!projection)return {};
    for(size_t index=0;index<16;++index)
        if(!std::isfinite(view[index])||!std::isfinite(projection[index]))return {};
    for(float value:position)if(!std::isfinite(value))return {};
    std::array<float,3> eye{};
    for(size_t row=0;row<eye.size();++row)
        eye[row]=view[row]*position[0]+view[4+row]*position[1]+
            view[8+row]*position[2]+view[12+row];
    constexpr std::array<float,16> identity{{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}};
    return storylandVcsPspProjectPoint(identity.data(),projection,eye,fieldOfView,true);
}

inline uint8_t storylandVcsPspSunDistanceAlpha(uint8_t alpha,float depth,float range) {
    if(!std::isfinite(depth)||!std::isfinite(range)||depth<=0||range<=0||depth>=range)return 0;
    const float halfRange=range*.5f;
    const float fade=depth<halfRange?1.0f:1.0f-(depth-halfRange)/halfRange;
    return uint8_t(std::clamp(int(float(alpha)*fade),0,255));
}

inline std::array<float,3> storylandVcsPspSunColor(const std::array<uint8_t,3>& color,
    unsigned intensity,float depth,bool rotated) {
    unsigned fade=256;
    if(rotated&&depth<2.3f)fade=unsigned(std::max(0.0f,(depth-1.3f)*255.0f));
    intensity=(intensity*fade)>>8u;
    std::array<float,3> result{};
    for(size_t channel=0;channel<result.size();++channel) {
        const unsigned component=(unsigned(color[channel])*fade)>>8u;
        result[channel]=float((component*intensity)>>8u)/255.0f;
    }
    return result;
}

inline bool storylandVcsPspSunDepth(float drawDepth,const float* projection,
    StorylandVcsPspSunSprite& sprite) {
    const float nearDenominator=projection[10]-1.0f,farDenominator=projection[10]+1.0f;
    if(!std::isfinite(drawDepth)||drawDepth<=0||std::fabs(nearDenominator)<.00000001f||
        std::fabs(farDenominator)<.00000001f)return false;
    const float nearClip=projection[14]/nearDenominator,farClip=projection[14]/farDenominator;
    if(!std::isfinite(nearClip)||!std::isfinite(farClip)||nearClip<=0||farClip<=nearClip)return false;
    const float numerator=((drawDepth-nearClip)*-65530.0f)*farClip;
    const float denominator=(farClip-nearClip)*drawDepth;
    const float native=65530.0f+numerator/denominator;
    if(!std::isfinite(native)||native<0||native>65535)return false;
    sprite.nativeDepth=uint16_t(native);
    sprite.depth=(-projection[10]*drawDepth+projection[14])/drawDepth;
    return true;
}

inline bool storylandVcsPspRotatedSunQuad(const StorylandVcsPspProjection& point,
    float halfWidth,float halfHeight,float angle,StorylandVcsPspSunSprite& sprite) {
    if(!point.projected||!std::isfinite(halfWidth)||!std::isfinite(halfHeight)||
        !std::isfinite(angle)||halfWidth<=0||halfHeight<=0)return false;
    const float sine=std::sin(angle),cosine=std::cos(angle);
    const std::array<float,4> horizontal{{-cosine-sine,sine-cosine,cosine+sine,cosine-sine}};
    const std::array<float,4> vertical{{sine-cosine,cosine+sine,cosine-sine,-cosine-sine}};
    std::array<float,4> x{},y{};
    for(size_t index=0;index<4;++index) {
        x[index]=point.x+halfWidth*horizontal[index];
        y[index]=point.y+halfHeight*vertical[index];
        if(!std::isfinite(x[index])||!std::isfinite(y[index])||
            std::fabs(x[index])>32767.0f||std::fabs(y[index])>32767.0f)return false;
    }
    if(*std::max_element(x.begin(),x.end())<0||*std::min_element(x.begin(),x.end())>480||
        *std::max_element(y.begin(),y.end())<0||*std::min_element(y.begin(),y.end())>272)return false;
    constexpr std::array<float,4> u{{0,0,1,1}},v{{0,1,1,0}};
    for(size_t index=0;index<4;++index)
        sprite.vertices[index]={float(int(x[index]))/240.0f-1.0f,
            1.0f-float(int(y[index]))/136.0f,u[index],v[index]};
    return true;
}

inline void storylandVcsPspSunRectangle(const StorylandVcsPspSprite& rectangle,
    StorylandVcsPspSunSprite& sprite) {
    sprite.vertices={{{rectangle.left,rectangle.top,rectangle.u0,rectangle.v0},
        {rectangle.left,rectangle.bottom,rectangle.u0,rectangle.v1},
        {rectangle.right,rectangle.bottom,rectangle.u1,rectangle.v1},
        {rectangle.right,rectangle.top,rectangle.u1,rectangle.v0}}};
}

inline std::array<StorylandVcsPspSunSprite,9> storylandVcsPspSunSprites(
    const std::array<StorylandVcsSunRegistration,2>& registrations,size_t registrationCount,
    const std::array<uint8_t,2>& alpha,const float* view,const float* projection,size_t& count,
    float fogginess=0,float fieldOfView=0) {
    std::array<StorylandVcsPspSunSprite,9> result{};
    count=0;
    if(!view||!projection||!std::isfinite(fogginess))return result;
    for(size_t index=0;index<std::min(registrationCount,registrations.size());++index) {
        const auto& registration=registrations[index];
        if(!alpha[index]||!std::isfinite(registration.size)||registration.size<=0||
            !std::isfinite(registration.pullAway))continue;
        const auto point=storylandVcsPspProjectSun(registration.position,view,projection,fieldOfView);
        if(!point.projected)continue;
        const unsigned intensity=storylandVcsPspSunDistanceAlpha(alpha[index],point.depth,registration.range);
        if(!intensity)continue;
        float drawDepth=point.depth;
        if(registration.id==1) {
            const float farDenominator=projection[10]+1.0f;
            if(std::fabs(farDenominator)<.00000001f)continue;
            drawDepth=(projection[14]/farDenominator)*.95f;
        }
        drawDepth-=registration.pullAway;
        StorylandVcsPspSunSprite sprite;
        if(!storylandVcsPspSunDepth(drawDepth,projection,sprite))continue;
        sprite.texture=registration.texture;
        sprite.depthTest=!registration.checkObstacles;
        const float fogScale=1.0f+(std::clamp(fogginess,0.0f,1.0f)*std::min(point.depth,40.0f))/40.0f;
        std::array<uint8_t,3> fogColor{};
        for(size_t channel=0;channel<fogColor.size();++channel)
            fogColor[channel]=uint8_t(float(registration.color[channel])/fogScale);
        sprite.color=storylandVcsPspSunColor(fogColor,intensity,drawDepth,true);
        const float width=(registration.size*point.widthScale)*fogScale;
        const float height=(registration.size*point.heightScale)*fogScale;
        if(count<result.size()&&drawDepth>=1.3f&&
            storylandVcsPspRotatedSunQuad(point,width,height,20.0f/point.depth,sprite))
            result[count++]=sprite;
        if(!registration.flare)continue;
        size_t flareCount=0;
        const auto& flares=storylandCoronaFlares(registration.flare,flareCount,true);
        for(size_t flareIndex=0;flareIndex<flareCount&&count<result.size();++flareIndex) {
            const auto& flare=flares[flareIndex];
            StorylandVcsPspProjection ghost=point;
            ghost.x=240.0f+flare.position*(point.x-240.0f);
            ghost.y=136.0f+flare.position*(point.y-136.0f);
            ghost.heightScale=flare.size*4.0f;
            ghost.widthScale=(ghost.heightScale*point.widthScale)/point.heightScale;
            const auto rectangle=storylandVcsPspSpriteRectangle(ghost,1.0f);
            if(!rectangle.visible)continue;
            auto& output=result[count++];
            output.depth=sprite.depth;output.nativeDepth=sprite.nativeDepth;
            output.texture=unsigned(flare.texture);output.depthTest=sprite.depthTest;
            std::array<uint8_t,3> color{};
            for(size_t channel=0;channel<color.size();++channel)
                color[channel]=uint8_t((unsigned(registration.color[channel])*unsigned(flare.color[channel]))>>8u);
            output.color=storylandVcsPspSunColor(color,(intensity*unsigned(flare.alpha))>>8u,drawDepth,false);
            storylandVcsPspSunRectangle(rectangle,output);
        }
    }
    return result;
}
