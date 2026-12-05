#pragma once

#include "src/storyland/storyland_clock.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// VCS PSP module: CClouds 0x8905c, CalcScreenCoors 0x2a42d4,
// RenderBufferedOneXLUSprite 0x2a5b20. Coordinates use the native 480x272 target.
struct StorylandVcsPspProjection {
    bool projected=false;
    float x=0,y=0,depth=0,widthScale=0,heightScale=0;
};

struct StorylandVcsPspSprite {
    bool projected=false,visible=false;
    float left=0,right=0,top=0,bottom=0;
    float u0=0,u1=1,v0=0,v1=1;
    float depth=0;
};

inline StorylandVcsPspProjection storylandVcsPspProjectPoint(const float* view,
    const float* projection,const std::array<float,3>& relative,float fieldOfView=0,
    bool checkFarClip=false) {
    StorylandVcsPspProjection result;
    const float eyeX=view[0]*relative[0]+view[4]*relative[1]+view[8]*relative[2];
    const float eyeY=view[1]*relative[0]+view[5]*relative[1]+view[9]*relative[2];
    const float eyeZ=view[2]*relative[0]+view[6]*relative[1]+view[10]*relative[2];
    const float depth=-eyeZ;
    const float nearDenominator=projection[10]-1.0f;
    const float nearClip=std::fabs(nearDenominator)>.000001f?
        projection[14]/nearDenominator:0.0f;
    if(!std::isfinite(depth)||!std::isfinite(nearClip)||depth<=nearClip+1.0f)return result;
    if(checkFarClip) {
        const float farDenominator=projection[10]+1.0f;
        if(std::fabs(farDenominator)>.000001f&&depth>=projection[14]/farDenominator)return result;
    }
    if(!std::isfinite(fieldOfView)||fieldOfView<=0||fieldOfView>=180) {
        if(!std::isfinite(projection[0])||std::fabs(projection[0])<.000001f)return result;
        fieldOfView=2.0f*std::atan(1.0f/std::fabs(projection[0]))*57.29577951308232f;
    }
    const float clipX=projection[0]*eyeX+projection[4]*eyeY+projection[8]*eyeZ+projection[12];
    const float clipY=projection[1]*eyeX+projection[5]*eyeY+projection[9]*eyeZ+projection[13];
    const float clipW=projection[3]*eyeX+projection[7]*eyeY+projection[11]*eyeZ+projection[15];
    if(!std::isfinite(clipW)||clipW<=0)return result;
    result.x=(clipX/clipW+1.0f)*240.0f;
    result.y=(1.0f-clipY/clipW)*136.0f;
    result.depth=depth;
    const float reciprocalDepth=1.0f/depth;
    result.widthScale=(reciprocalDepth*272.0f)*(70.0f/fieldOfView);
    result.heightScale=result.widthScale;
    result.projected=std::isfinite(result.x)&&std::isfinite(result.y)&&
        std::isfinite(result.widthScale);
    return result;
}

inline float storylandVcsPspTextureCoordinate(float value) {
    return float(int(std::clamp(value,0.0f,1.0f)*32768.0f+.5f))*(1.0f/32768.0f);
}

inline StorylandVcsPspSprite storylandVcsPspSpriteRectangle(
    const StorylandVcsPspProjection& point,float radius) {
    StorylandVcsPspSprite result;
    result.projected=point.projected;
    result.depth=point.depth;
    if(!point.projected||!std::isfinite(radius)||radius<=0)return result;
    const float halfWidth=radius*point.widthScale,halfHeight=radius*point.heightScale;
    const float left=point.x-halfWidth,right=point.x+halfWidth;
    const float top=point.y-halfHeight,bottom=point.y+halfHeight;
    if(!std::isfinite(left)||!std::isfinite(right)||!std::isfinite(top)||!std::isfinite(bottom)||
        right<=0||left>=480||bottom<=0||top>=272)return result;
    const float clippedLeft=std::max(0.0f,left),clippedRight=std::min(480.0f,right);
    const float clippedTop=std::max(0.0f,top),clippedBottom=std::min(272.0f,bottom);
    result.u0=storylandVcsPspTextureCoordinate((clippedLeft-left)/(2.0f*halfWidth));
    result.u1=storylandVcsPspTextureCoordinate(1.0f-(right-clippedRight)/(2.0f*halfWidth));
    result.v0=storylandVcsPspTextureCoordinate((clippedTop-top)/(2.0f*halfHeight));
    result.v1=storylandVcsPspTextureCoordinate(1.0f-(bottom-clippedBottom)/(2.0f*halfHeight));
    const int x0=int(clippedLeft),x1=int(clippedRight),y0=int(clippedTop),y1=int(clippedBottom);
    result.left=float(x0)/240.0f-1.0f;
    result.right=float(x1)/240.0f-1.0f;
    result.top=1.0f-float(y0)/136.0f;
    result.bottom=1.0f-float(y1)/136.0f;
    result.visible=x1>x0&&y1>y0;
    return result;
}

inline StorylandVcsPspSprite storylandVcsPspProjectSprite(const float* view,
    const float* projection,const std::array<float,3>& relative,float radius,
    float fieldOfView=0,bool checkFarClip=false) {
    return storylandVcsPspSpriteRectangle(storylandVcsPspProjectPoint(view,projection,
        relative,fieldOfView,checkFarClip),radius);
}

inline uint32_t storylandVcsPspNextRandom(uint32_t& state) {
    // Native 0x31c934 uses signed quotient/remainder, with seeds in 1..2147483646.
    if(state==0||state>=2147483647u)state=1;
    const int32_t quotient=int32_t(state/127773u),remainder=int32_t(state%127773u);
    int32_t next=16807*remainder-2836*quotient;
    if(next<=0)next+=2147483647;
    state=uint32_t(next);
    return state;
}

struct StorylandVcsPspSkyWeather {
    float cloudCoverage=0,fogginess=0,extraSunnyness=0,wind=0;
};

inline StorylandVcsPspSkyWeather storylandVcsPspSkyWeather(unsigned previousWeather,unsigned weather,
    float interpolation) {
    StorylandVcsPspSkyWeather result;
    const float amount=std::isfinite(interpolation)?std::clamp(interpolation,0.0f,1.0f):0;
    const auto clear=[](unsigned index) {return index==0||index==4||index==7;};
    const auto extraSunny=[](unsigned index) {return index==4||index==7;};
    result.cloudCoverage=clear(previousWeather)?0.0f:1.0f-amount;
    if(!clear(weather))result.cloudCoverage+=amount;
    // Both fog terms test the old weather at 0x2f8bb0 and 0x2f8bcc.
    result.fogginess=previousWeather==3?1.0f-amount:0.0f;
    if(previousWeather==3)result.fogginess+=amount;
    result.extraSunnyness=extraSunny(previousWeather)?1.0f-amount:0.0f;
    if(extraSunny(weather))result.extraSunnyness+=amount;
    constexpr std::array<float,8> wind{.25f,.7f,1.0f,0.0f,0.0f,2.0f,0.0f,0.0f};
    const volatile float oldWind=(1.0f-amount)*wind[std::min(previousWeather,7u)];
    const volatile float newWind=amount*wind[std::min(weather,7u)];
    result.wind=oldWind+newWind;
    return result;
}

inline float storylandVcsPspSkyObscuration(unsigned previousWeather,unsigned weather,
    float interpolation) {
    const auto native=storylandVcsPspSkyWeather(previousWeather,weather,interpolation);
    return std::max(native.cloudCoverage,native.fogginess);
}

inline unsigned storylandVcsPspStarNightBrightness(float time) {
    const auto clock=storylandClockParts(time);
    if(clock.hour>=6&&clock.hour<22)return 0;
    if(clock.hour>=23||clock.hour<5)return 255;
    if(clock.hour==22)return clock.minute*255u/60u;
    return (60u-clock.minute)*255u/60u;
}

inline uint8_t storylandVcsPspStarBrightness(float time,unsigned previousWeather,
    unsigned weather,float interpolation) {
    const float brightness=float(storylandVcsPspStarNightBrightness(time))*
        (1.0f-storylandVcsPspSkyObscuration(previousWeather,weather,interpolation));
    return uint8_t(std::clamp(int(brightness),0,255));
}

inline constexpr std::array<float,9> StorylandVcsPspStarX{
    0.0f,0.05f,0.13f,0.4f,0.7f,0.6f,0.27f,0.55f,0.75f};
inline constexpr std::array<float,9> StorylandVcsPspStarY{
    0.0f,0.45f,0.9f,1.0f,0.85f,0.52f,0.48f,0.35f,0.2f};
inline constexpr std::array<float,9> StorylandVcsPspStarSize{
    1.0f,1.4f,0.9f,1.0f,0.6f,1.5f,1.3f,1.0f,0.8f};

struct StorylandVcsPspStar {
    std::array<float,3> relative{};
    float radius=0;
    bool large=false;
};

inline StorylandVcsPspStar storylandVcsPspStar(unsigned index) {
    if(index>=12)return {};
    if(index==11)return {{100.0f,-90.0f,10.0f},5.0f,true};
    const unsigned entry=index%9u;
    return {{index<9?100.0f:-100.0f,-90.0f*StorylandVcsPspStarX[entry],
        10.0f+80.0f*StorylandVcsPspStarY[entry]},.8f*StorylandVcsPspStarSize[entry],false};
}

inline uint8_t storylandVcsPspStarTint(uint8_t brightness,uint32_t random,bool large) {
    const float twinkle=large?float(random&127u)*.0015625f+.5f:
        1.0f-float(random&31u)*.015f;
    const unsigned raw=unsigned(float(brightness)*twinkle);
    return uint8_t((raw*255u)>>8u);
}

struct StorylandVcsPspHorizon {
    float left=143.0f,right=143.0f;
    bool lookingDown=false;
};

inline float storylandVcsPspCameraRoll(const float* view) {
    // 0x89fc0 crosses camera up with forward, giving negative camera right.
    const float length=std::hypot(view[0],view[4],view[8]);
    if(!std::isfinite(length)||length<.000001f)return 0;
    const float x=-view[0]/length,y=-view[4]/length,z=-view[8]/length;
    const float horizontal=std::min(1.0f,std::sqrt(x*x+y*y));
    const float angle=std::acos(horizontal);
    return z<0?-angle:angle;
}

inline float storylandVcsPspCameraHeading(const float* view) {
    // Camera::Process 0x219d2c passes forward X,Y to atan2 at 0x160540.
    const float x=-view[2],y=-view[6];
    if(!std::isfinite(x)||!std::isfinite(y)||(x==0&&y==0))return 0;
    return std::atan2(x,y);
}

inline StorylandVcsPspHorizon storylandVcsPspHorizon(const float* view,
    const float* projection,float cameraHeight) {
    StorylandVcsPspHorizon result;
    result.lookingDown=-view[10]<-.9f;
    const float relativeX=-view[2]*3000.0f,relativeY=-view[6]*3000.0f;
    const float eyeX=view[0]*relativeX+view[4]*relativeY-view[8]*cameraHeight;
    const float eyeY=view[1]*relativeX+view[5]*relativeY-view[9]*cameraHeight;
    const float eyeZ=view[2]*relativeX+view[6]*relativeY-view[10]*cameraHeight;
    const float clipY=projection[1]*eyeX+projection[5]*eyeY+projection[9]*eyeZ+projection[13];
    const float clipW=projection[3]*eyeX+projection[7]*eyeY+projection[11]*eyeZ+projection[15];
    float center=143.0f;
    if(std::isfinite(clipW)&&std::fabs(clipW)>.000001f)
        center=(1.0f-clipY/clipW)*136.0f+7.0f;
    const float tilt=240.0f*std::tan(storylandVcsPspCameraRoll(view));
    if(std::isfinite(center)&&std::isfinite(tilt)) {
        result.left=center+tilt;
        result.right=center-tilt;
    }
    return result;
}

inline std::array<uint8_t,3> storylandVcsPspHorizonColor(
    const std::array<uint8_t,3>& top,const std::array<uint8_t,3>& bottom) {
    return {uint8_t((unsigned(top[0])+2u*bottom[0])/3u),
        uint8_t((unsigned(top[1])+2u*bottom[1])/3u),
        uint8_t((unsigned(top[2])+2u*bottom[2])/3u)};
}

inline float storylandVcsPspTimecycleValue(const std::array<uint8_t,4>& corners,
    float time,float interpolation) {
    // 0xda338 divides by 60 twice; 0xda240 adds old-hour/old-weather,
    // next-hour/old-weather, old-hour/new-weather, then next-hour/new-weather.
    const auto clock=storylandClockParts(time);
    const float weather=std::isfinite(interpolation)?std::clamp(interpolation,0.0f,1.0f):0;
    volatile float seconds=float(clock.second)/60.0f;
    volatile float minutes=float(clock.minute)+seconds;
    volatile float fraction=minutes/60.0f;
    const volatile float weights[]{(1.0f-fraction)*(1.0f-weather),
        (1.0f-fraction)*weather,fraction*(1.0f-weather),fraction*weather};
    const volatile float products[]{weights[0]*float(corners[0]),weights[1]*float(corners[1]),
        weights[2]*float(corners[2]),weights[3]*float(corners[3])};
    volatile float value=products[0]+products[2];
    value=value+products[1];
    value=value+products[3];
    return value;
}

inline uint8_t storylandVcsPspSkyByte(const std::array<uint8_t,4>& corners,
    float time,float interpolation,uint8_t extra=0,float extraWeight=0) {
    const uint8_t base=uint8_t(std::clamp(int(storylandVcsPspTimecycleValue(
        corners,time,interpolation)),0,255));
    if(!std::isfinite(extraWeight)||extraWeight<=0)return base;
    const float amount=std::min(1.0f,extraWeight);
    const volatile float nativePart=float(base)*(1.0f-amount),extraPart=float(extra)*amount;
    const volatile float value=nativePart+extraPart;
    return uint8_t(std::clamp(int(value),0,255));
}
