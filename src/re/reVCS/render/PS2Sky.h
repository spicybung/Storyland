#pragma once

#include "src/re/reVCS/render/Timecycle.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

struct StorylandVcsPs2Projection {
    bool projected=false;
    float x=0,y=0,depth=0,widthScale=0,heightScale=0;
};

inline StorylandVcsPs2Projection storylandVcsPs2ProjectPoint(const float* view,
    const float* projection,const std::array<float,3>& relative,bool checkFarClip=false) {
    StorylandVcsPs2Projection result;
    if(!view||!projection)return result;
    for(size_t index=0;index<16;++index)
        if(!std::isfinite(view[index])||!std::isfinite(projection[index]))return result;
    if(std::fabs(projection[0])<.000001f||std::fabs(projection[5])<.000001f)return result;
    const float eyeX=view[0]*relative[0]+view[4]*relative[1]+view[8]*relative[2];
    const float eyeY=view[1]*relative[0]+view[5]*relative[1]+view[9]*relative[2];
    const float eyeZ=view[2]*relative[0]+view[6]*relative[1]+view[10]*relative[2];
    const float depth=-eyeZ;
    const float nearDenominator=projection[10]-1.0f;
    if(std::fabs(nearDenominator)<.000001f||!std::isfinite(depth))return result;
    const float nearClip=projection[14]/nearDenominator;
    if(depth<=0||depth<nearClip)return result;
    if(checkFarClip) {
        const float farDenominator=projection[10]+1.0f;
        if(std::fabs(farDenominator)>.000001f&&depth>=projection[14]/farDenominator)return result;
    }
    const float clipX=projection[0]*eyeX+projection[4]*eyeY+projection[8]*eyeZ+projection[12];
    const float clipY=projection[1]*eyeX+projection[5]*eyeY+projection[9]*eyeZ+projection[13];
    const float clipW=projection[3]*eyeX+projection[7]*eyeY+projection[11]*eyeZ+projection[15];
    if(!std::isfinite(clipW)||clipW<=0)return result;
    result.x=(clipX/clipW+1.0f)*320.0f;
    result.y=(1.0f-clipY/clipW)*224.0f;
    result.depth=depth;
    const float aspect=std::fabs(projection[5]/projection[0]);
    // 0x39fd10..0x39fd3c: no PSP near safety offset or 70/FOV multiplier.
    const volatile float reciprocal=1.0f/depth;
    const volatile float vertical=reciprocal*448.0f;
    const volatile float horizontal=vertical*1.4285714626312255859375f;
    result.heightScale=vertical;
    result.widthScale=horizontal/aspect;
    result.projected=std::isfinite(result.x)&&std::isfinite(result.y)&&
        std::isfinite(result.widthScale)&&std::isfinite(result.heightScale);
    return result;
}

struct StorylandVcsPs2Sprite {
    bool projected=false,visible=false;
    float left=0,right=0,top=0,bottom=0;
    float u0=0,u1=1,v0=0,v1=1;
    float depth=0;
};

inline float storylandVcsPs2TextureCoordinate(float value) {
    return float(int(std::clamp(value,0.0f,1.0f)*32768.0f+.5f))*(1.0f/32768.0f);
}

inline StorylandVcsPs2Sprite storylandVcsPs2SpriteRectangle(
    const StorylandVcsPs2Projection& point,float halfWidth,float halfHeight) {
    StorylandVcsPs2Sprite result;
    result.projected=point.projected;result.depth=point.depth;
    if(!point.projected||!std::isfinite(halfWidth)||!std::isfinite(halfHeight)||
        halfWidth<=0||halfHeight<=0)return result;
    const float left=point.x-halfWidth,right=point.x+halfWidth;
    const float top=point.y-halfHeight,bottom=point.y+halfHeight;
    if(!std::isfinite(left)||!std::isfinite(right)||!std::isfinite(top)||!std::isfinite(bottom)||
        right<=0||left>=640||bottom<=0||top>=448)return result;
    // 0x39ff48 and 0x3a03a8 retain different division order at opposite edges.
    result.u0=storylandVcsPs2TextureCoordinate(left<0?(left/halfWidth)*-.5f:0);
    result.u1=storylandVcsPs2TextureCoordinate(right>640?1.0f-((right-640.0f)*.5f)/halfWidth:1);
    result.v0=storylandVcsPs2TextureCoordinate(top<0?(top/halfHeight)*-.5f:0);
    result.v1=storylandVcsPs2TextureCoordinate(bottom>448?1.0f-((bottom-448.0f)*.5f)/halfHeight:1);
    const int x0=int(std::clamp(left,0.0f,640.0f)),x1=int(std::clamp(right,0.0f,640.0f));
    const int y0=int(std::clamp(top,0.0f,448.0f)),y1=int(std::clamp(bottom,0.0f,448.0f));
    result.left=float(x0)/320.0f-1.0f;result.right=float(x1)/320.0f-1.0f;
    result.top=1.0f-float(y0)/224.0f;result.bottom=1.0f-float(y1)/224.0f;
    result.visible=x1>x0&&y1>y0;
    return result;
}

inline uint32_t storylandVcsPs2NextRandom(uint32_t& state) {
    // Original PS2 0x408058; the host cannot reproduce other retail RNG consumers.
    if(state==0||state>=2147483647u)state=1;
    const int32_t quotient=int32_t(state/127773u),remainder=int32_t(state%127773u);
    int32_t next=16807*remainder-2836*quotient;
    if(next<=0)next+=2147483647;
    state=uint32_t(next);
    return state;
}

inline constexpr std::array<float,9> StorylandVcsPs2StarX{
    0,.05f,.13f,.4f,.7f,.6f,.27f,.55f,.75f};
inline constexpr std::array<float,9> StorylandVcsPs2StarY{
    0,.45f,.9f,1,.85f,.52f,.48f,.35f,.2f};
inline constexpr std::array<float,9> StorylandVcsPs2StarSize{
    1,1.4f,.9f,1,.6f,1.5f,1.3f,1,.8f};

struct StorylandVcsPs2Star {
    std::array<float,3> relative{};
    float radius=0;
    bool large=false;
};

inline StorylandVcsPs2Star storylandVcsPs2Star(unsigned index) {
    if(index>=12)return {};
    if(index==11)return {{100,-90,10},5,true};
    const unsigned entry=index%9u;
    return {{index<9?100.0f:-100.0f,-90.0f*StorylandVcsPs2StarX[entry],
        10.0f+80.0f*StorylandVcsPs2StarY[entry]},.8f*StorylandVcsPs2StarSize[entry],false};
}

inline StorylandVcsPs2Sprite storylandVcsPs2StarSprite(
    const StorylandVcsPs2Projection& point,unsigned index) {
    if(index>=12)return {};
    if(index==11)return storylandVcsPs2SpriteRectangle(point,point.widthScale*5.0f,point.heightScale*5.0f);
    const volatile float width=point.widthScale*.8f,height=point.heightScale*.8f;
    const float size=StorylandVcsPs2StarSize[index%9u];
    return storylandVcsPs2SpriteRectangle(point,size*width,size*height);
}

inline unsigned storylandVcsPs2StarNightBrightness(float time) {
    const auto clock=storylandClockParts(time);
    if(clock.hour>=6&&clock.hour<22)return 0;
    if(clock.hour>=23||clock.hour<5)return 255;
    if(clock.hour==22)return clock.minute*255u/60u;
    return (60u-clock.minute)*255u/60u;
}

inline uint8_t storylandVcsPs2StarBrightness(float time,float obscuration) {
    if(!std::isfinite(obscuration))return 0;
    const float value=float(storylandVcsPs2StarNightBrightness(time))*
        (1.0f-std::clamp(obscuration,0.0f,1.0f));
    return uint8_t(std::clamp(int(value),0,255));
}

inline uint8_t storylandVcsPs2StarTint(uint8_t brightness,uint32_t random,bool large) {
    const float twinkle=large?float(random&127u)*.0015625f+.5f:
        1.0f-float(random&31u)*.015f;
    const unsigned raw=unsigned(float(brightness)*twinkle);
    return uint8_t((raw*255u)>>8u);
}

inline uint8_t storylandVcsPs2SkyByte(const std::array<uint8_t,4>& corners,
    const StorylandVcsTimecycleBlend& blend,uint8_t extra=0,float extraWeight=0) {
    const uint8_t base=storylandVcsTimecycleByte(corners,blend);
    if(!std::isfinite(extraWeight)||extraWeight<=0)return base;
    const float amount=std::min(1.0f,extraWeight);
    const volatile float nativePart=float(base)*(1.0f-amount),extraPart=float(extra)*amount;
    const volatile float value=nativePart+extraPart;
    return uint8_t(std::clamp(int(value),0,255));
}

struct StorylandVcsPs2Horizon {
    float left=231,right=231;
    bool lookingDown=false;
};

inline float storylandVcsPs2CameraRoll(const float* view) {
    if(!view)return 0;
    const float length=std::hypot(view[0],view[4],view[8]);
    if(!std::isfinite(length)||length<.000001f)return 0;
    const float x=-view[0]/length,y=-view[4]/length,z=-view[8]/length;
    const float angle=std::acos(std::min(1.0f,std::sqrt(x*x+y*y)));
    return z<0?-angle:angle;
}

inline StorylandVcsPs2Horizon storylandVcsPs2Horizon(const float* view,
    const float* projection,float cameraHeight) {
    StorylandVcsPs2Horizon result;
    if(!view||!projection||!std::isfinite(cameraHeight))return result;
    result.lookingDown=-view[10]<-.9f;
    const float relativeX=-view[2]*3000.0f,relativeY=-view[6]*3000.0f;
    const float eyeX=view[0]*relativeX+view[4]*relativeY-view[8]*cameraHeight;
    const float eyeY=view[1]*relativeX+view[5]*relativeY-view[9]*cameraHeight;
    const float eyeZ=view[2]*relativeX+view[6]*relativeY-view[10]*cameraHeight;
    const float clipY=projection[1]*eyeX+projection[5]*eyeY+projection[9]*eyeZ+projection[13];
    const float clipW=projection[3]*eyeX+projection[7]*eyeY+projection[11]*eyeZ+projection[15];
    float center=231;
    if(std::isfinite(clipW)&&std::fabs(clipW)>.000001f)
        center=(1.0f-clipY/clipW)*224.0f+7.0f;
    const float tilt=320.0f*std::tan(storylandVcsPs2CameraRoll(view));
    if(std::isfinite(center)&&std::isfinite(tilt)) {
        result.left=center+tilt;result.right=center-tilt;
    }
    return result;
}

inline std::array<uint8_t,3> storylandVcsPs2HorizonColor(
    const std::array<uint8_t,3>& top,const std::array<uint8_t,3>& bottom) {
    return {uint8_t((unsigned(top[0])+2u*bottom[0])/3u),
        uint8_t((unsigned(top[1])+2u*bottom[1])/3u),
        uint8_t((unsigned(top[2])+2u*bottom[2])/3u)};
}

struct StorylandVcsPs2SkyVertex {
    float x=0,y=0;
    std::array<uint8_t,4> color{};
};

struct StorylandVcsPs2SkyQuad {
    std::array<StorylandVcsPs2SkyVertex,4> vertices{};
};

struct StorylandVcsPs2SkyQuads {
    std::array<StorylandVcsPs2SkyQuad,4> quads{};
    size_t count=0;
};

inline StorylandVcsPs2SkyQuad storylandVcsPs2SkyQuad(float upperLeft,float upperRight,
    float lowerLeft,float lowerRight,const std::array<uint8_t,3>& upper,
    const std::array<uint8_t,3>& lower,uint8_t upperAlpha=255,uint8_t lowerAlpha=255) {
    const auto ndc=[](float y) {return 1.0f-float(int(std::clamp(y,-32768.0f,32767.0f)))/224.0f;};
    const std::array<uint8_t,4> top{upper[0],upper[1],upper[2],upperAlpha};
    const std::array<uint8_t,4> bottom{lower[0],lower[1],lower[2],lowerAlpha};
    return {{{{-1,ndc(upperLeft),top},{-1,ndc(lowerLeft),bottom},
        {1,ndc(lowerRight),bottom},{1,ndc(upperRight),top}}}};
}

inline StorylandVcsPs2SkyQuads storylandVcsPs2SkyGradient(const StorylandVcsPs2Horizon& horizon,
    const std::array<uint8_t,3>& top,const std::array<uint8_t,3>& bottom) {
    StorylandVcsPs2SkyQuads result;
    if(horizon.lookingDown) {
        result.quads[result.count++]=storylandVcsPs2SkyQuad(0,0,448,448,{50,50,50},{50,50,50});
        return result;
    }
    // PS2 0x18e064 clears the full background to 32 before the gradient.
    result.quads[result.count++]=storylandVcsPs2SkyQuad(0,0,448,448,{32,32,32},{32,32,32});
    const float leftTop=horizon.left-224.0f,rightTop=horizon.right-224.0f;
    result.quads[result.count++]=storylandVcsPs2SkyQuad(leftTop,rightTop,horizon.left,horizon.right,top,bottom);
    const auto average=storylandVcsPs2HorizonColor(top,bottom);
    result.quads[result.count++]=storylandVcsPs2SkyQuad(horizon.left,horizon.right,
        horizon.left+4.0f,horizon.right+4.0f,average,average);
    if(leftTop>0||rightTop>0) {
        if(std::min(leftTop,rightTop)>448)
            result.quads[result.count++]=storylandVcsPs2SkyQuad(0,0,448,448,top,top);
        else result.quads[result.count++]=storylandVcsPs2SkyQuad(
            std::min(horizon.left-896.0f,0.0f),std::min(horizon.right-896.0f,0.0f),
            leftTop,rightTop,top,top);
    }
    return result;
}

inline StorylandVcsPs2SkyQuads storylandVcsPs2HorizonFade(const StorylandVcsPs2Horizon& horizon,
    const std::array<uint8_t,3>& top,const std::array<uint8_t,3>& bottom) {
    StorylandVcsPs2SkyQuads result;
    if(horizon.lookingDown)return result;
    const auto average=storylandVcsPs2HorizonColor(top,bottom);
    result.quads[result.count++]=storylandVcsPs2SkyQuad(horizon.left,horizon.right,
        horizon.left+4.0f,horizon.right+4.0f,average,average,80,230);
    result.quads[result.count++]=storylandVcsPs2SkyQuad(horizon.left+4.0f,horizon.right+4.0f,
        horizon.left+36.0f,horizon.right+36.0f,average,{100,100,100},230,0);
    return result;
}
