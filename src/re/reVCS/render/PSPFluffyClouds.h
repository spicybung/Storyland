#pragma once

#include "src/re/reVCS/render/PSPSky.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// CClouds::Render 0x89938: the three 37-float tables begin at 0x3877e8.
inline constexpr std::array<float,37> StorylandVcsPspFluffyX{{
    0,60,72,48,21,12,9,-3,-8.4f,-18,-15,-36,-40,-48,-60,-24,
    100,100,100,100,100,100,100,100,100,100,-30,-20,10,30,0,
    -100,-100,-100,-100,-100,-100}};
inline constexpr std::array<float,37> StorylandVcsPspFluffyY{{
    100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,
    -30,10,-25,-5,28,-10,10,0,15,40,-100,-100,-100,-100,-100,
    -40,-20,0,10,30,35}};
inline constexpr std::array<float,37> StorylandVcsPspFluffyZ{{
    2,1,0,.3f,.7f,1.4f,1.7f,.24f,.7f,1.3f,1.6f,1,1.2f,.3f,.7f,1.4f,
    0,.1f,.5f,.4f,.55f,.75f,1,1.4f,1.7f,2,2,2.3f,1.9f,2.4f,2,
    2,1.5f,1.2f,1.7f,1.5f,2.1f}};

struct StorylandVcsPspFluffyInputs {
    float cameraHeight=0;
    float rotation=0;
    uint32_t spin=0;
    float cameraRoll=0;
    float opacityObscuration=0;
    float highlightObscuration=0;
    std::array<uint8_t,3> top{};
    std::array<uint8_t,3> bottom{};
    std::array<float,2> sunScreen{{-10000,-10000}};
    float fieldOfView=0;
};

struct StorylandVcsPspFluffyVertex {
    float x=0,y=0,u=0,v=0;
    std::array<uint8_t,4> color{};
};

struct StorylandVcsPspFluffySprite {
    std::array<StorylandVcsPspFluffyVertex,4> vertices{};
    float depth=0;
    unsigned texture=4;
    unsigned cloudIndex=0;
    bool additive=false;
};

struct StorylandVcsPspFluffyResult {
    std::array<StorylandVcsPspFluffySprite,74> sprites{};
    size_t count=0;
    size_t maskedCount=0;
    bool sunBlocked=false;
};

inline std::array<float,3> storylandVcsPspFluffyRelative(unsigned index,
    float sine,float cosine,float cameraHeight) {
    if(index>=StorylandVcsPspFluffyX.size())return {};
    const float x=StorylandVcsPspFluffyX[index]*2.0f;
    const float y=StorylandVcsPspFluffyY[index]*2.0f;
    return {cosine*x+sine*y,sine*x-cosine*y,
        (StorylandVcsPspFluffyZ[index]*40.0f+40.0f)-cameraHeight};
}

inline uint8_t storylandVcsPspFluffyOpacity(float obscuration) {
    if(!std::isfinite(obscuration))return 0;
    const float product=160.0f*std::clamp(obscuration,0.0f,1.0f);
    return uint8_t(160.0f-product);
}

inline std::array<uint8_t,3> storylandVcsPspFluffyTint(
    const std::array<uint8_t,3>& color,float highlight) {
    constexpr std::array<float,3> sun{{255,190,190}};
    std::array<uint8_t,3> result{};
    const float remaining=1.0f-highlight;
    for(size_t channel=0;channel<result.size();++channel) {
        const float cloud=float(color[channel])*remaining;
        const float glow=highlight*sun[channel];
        result[channel]=uint8_t(cloud+glow);
    }
    return result;
}

inline bool storylandVcsPspFluffyQuad(const StorylandVcsPspProjection& point,
    float radius,float sine,float cosine,const std::array<uint8_t,3>& top,
    const std::array<uint8_t,3>& bottom,uint8_t alpha,const float* projection,
    StorylandVcsPspFluffySprite& sprite) {
    if(!point.projected||!projection||!std::isfinite(radius)||radius<=0||
        !std::isfinite(sine)||!std::isfinite(cosine))return false;
    const float halfWidth=point.widthScale*radius,halfHeight=point.heightScale*radius;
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
    for(size_t index=0;index<4;++index) {
        auto& vertex=sprite.vertices[index];
        vertex.x=float(int(x[index]))/240.0f-1.0f;
        vertex.y=1.0f-float(int(y[index]))/136.0f;
        vertex.u=u[index];vertex.v=v[index];
        const float weight=std::clamp((-vertical[index])*.5f+.5f,0.0f,1.0f);
        const float remaining=1.0f-weight;
        for(size_t channel=0;channel<3;++channel) {
            const float upper=float(top[channel])*weight;
            const float lower=float(bottom[channel])*remaining;
            vertex.color[channel]=uint8_t(upper+lower);
        }
        vertex.color[3]=alpha;
    }
    sprite.depth=(-projection[10]*point.depth+projection[14])/point.depth;
    return std::isfinite(sprite.depth);
}

inline StorylandVcsPspFluffyResult storylandVcsPspFluffyClouds(const float* view,
    const float* projection,const StorylandVcsPspFluffyInputs& input) {
    StorylandVcsPspFluffyResult result;
    if(!view||!projection||!std::isfinite(input.cameraHeight)||
        !std::isfinite(input.rotation)||!std::isfinite(input.cameraRoll)||
        !std::isfinite(input.highlightObscuration))return result;
    for(size_t index=0;index<16;++index)
        if(!std::isfinite(view[index])||!std::isfinite(projection[index]))return result;
    const uint8_t alpha=storylandVcsPspFluffyOpacity(input.opacityObscuration);
    if(!alpha)return result;
    const float visibility=1.0f-std::clamp(input.highlightObscuration,0.0f,1.0f);
    const float sine=std::sin(input.rotation),cosine=std::cos(input.rotation);
    const float phase=float(input.spin&0xFFFFu)*9.582519851392135e-05f;
    const float angle=phase+input.cameraRoll;
    if(!std::isfinite(angle))return result;
    const float maskSine=std::sin(angle),maskCosine=std::cos(angle);
    std::array<bool,37> projected{};
    float lastHighlight=0,lastDistance=0,lastX=0,lastY=0;
    for(unsigned index=0;index<37;++index) {
        const auto relative=storylandVcsPspFluffyRelative(index,sine,cosine,input.cameraHeight);
        const auto point=storylandVcsPspProjectPoint(view,projection,relative,input.fieldOfView,false);
        if(!point.projected)continue;
        projected[index]=true;
        lastX=point.x-input.sunScreen[0];
        lastY=point.y-input.sunScreen[1];
        lastDistance=std::sqrt(lastX*lastX+lastY*lastY);
        lastHighlight=lastDistance<360.0f?(1.0f-lastDistance/360.0f)*visibility:0.0f;
        if(lastDistance<48.0f)result.sunBlocked=true;
        const auto top=storylandVcsPspFluffyTint(input.top,lastHighlight);
        const auto bottom=storylandVcsPspFluffyTint(input.bottom,lastHighlight);
        auto& sprite=result.sprites[result.count];
        if(storylandVcsPspFluffyQuad(point,55.0f,maskSine,maskCosine,
            top,bottom,alpha,projection,sprite)) {
            sprite.cloudIndex=index;
            ++result.count;
        }
    }
    result.maskedCount=result.count;
    // 0x89d18..0x89e48 retain the final projected cloud's f20/f22/f30 and stack dx.
    if(lastHighlight<=0||lastDistance>=160.0f)return result;
    float sunAngle=std::atan2(lastY,lastX);
    if(sunAngle<0)sunAngle+=6.283185482025146484375f;
    const float highlightAngle=(1.7f-sunAngle)+input.cameraRoll;
    if(!std::isfinite(highlightAngle))return result;
    const float highlightSine=std::sin(highlightAngle),highlightCosine=std::cos(highlightAngle);
    const uint8_t red=uint8_t(lastHighlight*200.0f);
    const std::array<uint8_t,3> color{{uint8_t((unsigned(red)*255u)>>8u),0,0}};
    for(unsigned index=0;index<37;++index) {
        if(!projected[index])continue;
        const auto relative=storylandVcsPspFluffyRelative(index,sine,cosine,input.cameraHeight);
        const auto point=storylandVcsPspProjectPoint(view,projection,relative,input.fieldOfView,false);
        auto& sprite=result.sprites[result.count];
        if(storylandVcsPspFluffyQuad(point,30.0f,highlightSine,highlightCosine,
            color,color,255,projection,sprite)) {
            for(auto& vertex:sprite.vertices)vertex.color={color[0],color[1],color[2],255};
            sprite.texture=3;sprite.additive=true;sprite.cloudIndex=index;
            ++result.count;
        }
    }
    return result;
}
