#pragma once

#include "src/re/reVCS/render/PSPSky.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

inline constexpr std::array<float,12> StorylandVcsPspLowCloudX{
    1.0f,.7f,0.0f,-.7f,-1.0f,-.7f,0.0f,.7f,.8f,-.8f,.4f,-.4f};
inline constexpr std::array<float,12> StorylandVcsPspLowCloudY{
    0.0f,-.7f,-1.0f,-.7f,0.0f,.7f,1.0f,.7f,.4f,.4f,-.8f,-.8f};
inline constexpr std::array<float,12> StorylandVcsPspLowCloudZ{
    0.0f,1.0f,.5f,0.0f,1.0f,.3f,.9f,.4f,1.3f,1.4f,1.2f,1.7f};

struct StorylandVcsPspCloudRotation {
    bool valid=false;
    uint16_t index=0;
    float sine=0,cosine=1;
};

inline StorylandVcsPspCloudRotation storylandVcsPspCloudRotation(float angle) {
    StorylandVcsPspCloudRotation result;
    if(!std::isfinite(angle))return result;
    const volatile float scaled=angle*1024.0f;
    const volatile float indexValue=scaled/6.283185482025146484375f;
    if(!std::isfinite(indexValue)||double(indexValue)<double(std::numeric_limits<int32_t>::min())||
        double(indexValue)>double(std::numeric_limits<int32_t>::max()))return result;
    result.index=uint16_t(uint32_t(int32_t(indexValue))&1023u);
    // 0xfb990 builds the native table from degrees, with a float store at each operation.
    const volatile float degrees=float(result.index)*.3515625f;
    const volatile float product=degrees*3.1415927410125732421875f;
    const volatile float radians=product/180.0f;
    result.sine=std::sin(float(radians));
    result.cosine=std::cos(float(radians));
    result.valid=true;
    return result;
}

struct StorylandVcsPspLowCloudVertex {
    float x=0,y=0,u=0,v=0;
};

struct StorylandVcsPspLowCloudSprite {
    std::array<StorylandVcsPspLowCloudVertex,4> vertices{};
    std::array<uint8_t,3> color{};
    float depth=0;
    unsigned texture=0,index=0;
};

inline std::array<float,3> storylandVcsPspLowCloudRelative(unsigned index,float cameraHeight) {
    if(index>=StorylandVcsPspLowCloudX.size()||!std::isfinite(cameraHeight))return {};
    const volatile float height=StorylandVcsPspLowCloudZ[index]*60.0f;
    const volatile float worldHeight=height+40.0f;
    return {StorylandVcsPspLowCloudX[index]*800.0f,
        StorylandVcsPspLowCloudY[index]*800.0f,worldHeight-cameraHeight};
}

inline std::array<uint8_t,3> storylandVcsPspLowCloudColor(
    const std::array<uint8_t,3>& color,float obscuration) {
    std::array<uint8_t,3> result{};
    if(!std::isfinite(obscuration))return result;
    const float brightness=1.0f-std::clamp(obscuration,0.0f,1.0f);
    for(size_t channel=0;channel<result.size();++channel) {
        const unsigned native=unsigned(float(color[channel])*brightness);
        result[channel]=uint8_t((native*255u)>>8u);
    }
    return result;
}

inline bool storylandVcsPspCloudScreenCoordinate(float value,int& result) {
    if(!std::isfinite(value)||double(value)<double(std::numeric_limits<int32_t>::min())||
        double(value)>double(std::numeric_limits<int32_t>::max()))return false;
    const uint16_t native=uint16_t(int32_t(value));
    result=native<32768u?int(native):int(native)-65536;
    return true;
}

inline bool storylandVcsPspLowCloudQuad(const StorylandVcsPspProjection& point,
    const StorylandVcsPspCloudRotation& rotation,StorylandVcsPspLowCloudSprite& result) {
    if(!point.projected||!rotation.valid||!std::isfinite(point.widthScale)||
        !std::isfinite(point.heightScale)||point.widthScale<=0||point.heightScale<=0)return false;
    const float halfWidth=point.widthScale*320.0f,halfHeight=point.heightScale*40.0f;
    const volatile float cosineWidth=rotation.cosine*halfWidth;
    const volatile float sineHeight=rotation.sine*halfHeight;
    const volatile float cosineHeight=rotation.cosine*halfHeight;
    const volatile float sineWidth=rotation.sine*halfWidth;
    const volatile float left=point.x-cosineWidth,right=point.x+cosineWidth;
    const volatile float top=point.y-cosineHeight,bottom=point.y+cosineHeight;
    const std::array<float,4> x{left-sineHeight,left+sineHeight,right+sineHeight,right-sineHeight};
    const std::array<float,4> y{top+sineWidth,bottom+sineWidth,bottom-sineWidth,top-sineWidth};
    for(size_t index=0;index<4;++index)
        if(!std::isfinite(x[index])||!std::isfinite(y[index]))return false;
    if(*std::max_element(x.begin(),x.end())<0||*std::max_element(y.begin(),y.end())<0||
        *std::min_element(x.begin(),x.end())>480||*std::min_element(y.begin(),y.end())>272)return false;
    constexpr std::array<float,4> u{0,0,1,1},v{0,1,1,0};
    for(size_t index=0;index<4;++index) {
        int nativeX=0,nativeY=0;
        if(!storylandVcsPspCloudScreenCoordinate(x[index],nativeX)||
            !storylandVcsPspCloudScreenCoordinate(y[index],nativeY))return false;
        result.vertices[index]={float(nativeX)/240.0f-1.0f,
            1.0f-float(nativeY)/136.0f,u[index],v[index]};
    }
    result.depth=point.depth;
    return true;
}

inline std::array<StorylandVcsPspLowCloudSprite,12> storylandVcsPspLowCloudSprites(
    const float* view,const float* projection,float cameraHeight,
    const std::array<uint8_t,3>& lowCloudColor,float obscuration,float cameraRoll,
    float fieldOfView,size_t& count) {
    std::array<StorylandVcsPspLowCloudSprite,12> result{};
    count=0;
    if(!view||!projection||!std::isfinite(cameraHeight)||!std::isfinite(obscuration))return result;
    for(size_t index=0;index<16;++index)
        if(!std::isfinite(view[index])||!std::isfinite(projection[index]))return result;
    const auto rotation=storylandVcsPspCloudRotation(cameraRoll);
    if(!rotation.valid)return result;
    const auto color=storylandVcsPspLowCloudColor(lowCloudColor,obscuration);
    for(unsigned texture=0;texture<3;++texture) {
        for(unsigned index=texture;index<12;index+=3) {
            const auto relative=storylandVcsPspLowCloudRelative(index,cameraHeight);
            const auto point=storylandVcsPspProjectPoint(view,projection,relative,fieldOfView,false);
            StorylandVcsPspLowCloudSprite sprite;
            if(!storylandVcsPspLowCloudQuad(point,rotation,sprite))continue;
            sprite.color=color;
            sprite.texture=texture;
            sprite.index=index;
            result[count++]=sprite;
        }
    }
    return result;
}
