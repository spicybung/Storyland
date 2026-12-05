#pragma once

#include "src/re/reVCS/render/PS2Sky.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

// SLUS_215.90: low tables 0x486180, fluffy tables 0x486210, wind 0x48a0f8.
inline constexpr std::array<float,12> StorylandVcsPs2LowCloudX{
    1,.7f,0,-.7f,-1,-.7f,0,.7f,.8f,-.8f,.4f,-.4f};
inline constexpr std::array<float,12> StorylandVcsPs2LowCloudY{
    0,-.7f,-1,-.7f,0,.7f,1,.7f,.4f,.4f,-.8f,-.8f};
inline constexpr std::array<float,12> StorylandVcsPs2LowCloudZ{
    0,1,.5f,0,1,.3f,.9f,.4f,1.3f,1.4f,1.2f,1.7f};
inline constexpr std::array<float,37> StorylandVcsPs2FluffyCloudX{
    0,60,72,48,21,12,9,-3,-8.4f,-18,-15,-36,-40,-48,-60,-24,
    100,100,100,100,100,100,100,100,100,100,-30,-20,10,30,0,
    -100,-100,-100,-100,-100,-100};
inline constexpr std::array<float,37> StorylandVcsPs2FluffyCloudY{
    100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,100,
    -30,10,-25,-5,28,-10,10,0,15,40,-100,-100,-100,-100,-100,
    -40,-20,0,10,30,35};
inline constexpr std::array<float,37> StorylandVcsPs2FluffyCloudZ{
    2,1,0,.3f,.7f,1.4f,1.7f,.24f,.7f,1.3f,1.6f,1,1.2f,.3f,.7f,1.4f,
    0,.1f,.5f,.4f,.55f,.75f,1,1.4f,1.7f,2,2,2.3f,1.9f,2.4f,2,
    2,1.5f,1.2f,1.7f,1.5f,2.1f};
inline constexpr std::array<float,8> StorylandVcsPs2CloudWind{
    .25f,.7f,1,0,0,2,0,0};

struct StorylandVcsPs2SkyWeather {
    float fogginess=0,cloudCoverage=0,extraSunnyness=0,wind=0;
};

inline StorylandVcsPs2SkyWeather storylandVcsPs2SkyWeather(
    int previous,int current,float interpolation) {
    StorylandVcsPs2SkyWeather result;
    if(previous<0||previous>=8||current<0||current>=8||
        !std::isfinite(interpolation))return result;
    const float blend=std::clamp(interpolation,0.0f,1.0f),remaining=1.0f-blend;
    const auto covered=[](int weather) {return weather!=0&&weather!=4&&weather!=7;};
    const auto sunny=[](int weather) {return weather==4||weather==7;};
    result.cloudCoverage=(covered(previous)?remaining:0.0f)+(covered(current)?blend:0.0f);
    // 0x3e3d44 tests the old weather again, including during a transition.
    result.fogginess=(previous==3?remaining:0.0f)+(previous==3?blend:0.0f);
    result.extraSunnyness=(sunny(previous)?remaining:0.0f)+(sunny(current)?blend:0.0f);
    const volatile float oldWind=remaining*StorylandVcsPs2CloudWind[size_t(previous)];
    const volatile float newWind=blend*StorylandVcsPs2CloudWind[size_t(current)];
    result.wind=oldWind+newWind;
    return result;
}

struct StorylandVcsPs2CloudMotion {
    float rotation=0;
    uint32_t spriteRotation=0;
};

inline bool storylandVcsPs2AdvanceCloudMotion(StorylandVcsPs2CloudMotion& motion,
    float previousHeading,float wind,float nativeStep) {
    if(!std::isfinite(motion.rotation)||!std::isfinite(previousHeading)||
        !std::isfinite(wind)||!std::isfinite(nativeStep)||nativeStep<0)return false;
    const float sine=std::sin(previousHeading-.85f);
    const volatile float windScale=wind*.001f;
    const volatile float turn=sine*windScale;
    const float rotation=motion.rotation+turn;
    float oldPhase=0;
    if(motion.spriteRotation&0x80000000u) {
        const uint32_t folded=(motion.spriteRotation>>1u)|(motion.spriteRotation&1u);
        oldPhase=float(int32_t(folded))*2.0f;
    } else oldPhase=float(int32_t(motion.spriteRotation));
    const volatile float stepWind=nativeStep*wind;
    const volatile float halfStep=stepWind*.5f;
    const volatile float minimumStep=halfStep+.3f;
    const volatile float spin=minimumStep*60.0f;
    const float next=oldPhase+spin;
    if(!std::isfinite(rotation)||!std::isfinite(next))return false;
    motion.rotation=rotation;
    // 0x30c984 is a signed EE CVT.W.S, not the PSP unsigned conversion helper.
    if(next>=2147483648.0f)motion.spriteRotation=0x7fffffffu;
    else if(next<=-2147483648.0f)motion.spriteRotation=0x80000000u;
    else motion.spriteRotation=uint32_t(int32_t(next));
    return true;
}

inline bool storylandVcsPs2CloudAreaVisible(int area) {
    return area==0||area==1||area==2||area==4;
}

struct StorylandVcsPs2CloudInputs {
    float cameraHeight=0,rotation=0;
    uint32_t spin=0;
    float cameraRoll=0,fogginess=0,cloudCoverage=0,extraSunnyness=0;
    std::array<uint8_t,3> low{},top{},bottom{};
    std::array<float,2> sunScreen{{-10000,-10000}};
};

struct StorylandVcsPs2CloudVertex {
    float x=0,y=0,u=0,v=0;
    std::array<uint8_t,4> color{};
};

struct StorylandVcsPs2CloudSprite {
    std::array<StorylandVcsPs2CloudVertex,4> vertices{};
    float depth=0;
    unsigned texture=0,cloudIndex=0;
    bool additive=false;
};

struct StorylandVcsPs2CloudResult {
    std::array<StorylandVcsPs2CloudSprite,86> sprites{};
    size_t count=0,lowCount=0,maskedCount=0;
    bool sunBlocked=false;
};

struct StorylandVcsPs2CloudRotation {
    bool valid=false;
    uint16_t index=0;
    float sine=0,cosine=1;
};

inline StorylandVcsPs2CloudRotation storylandVcsPs2CloudRotation(float angle) {
    StorylandVcsPs2CloudRotation result;
    const float scaled=angle*162.9746551513671875f;
    if(!std::isfinite(scaled)||double(scaled)<double(std::numeric_limits<int32_t>::min())||
        double(scaled)>double(std::numeric_limits<int32_t>::max()))return result;
    result.index=uint16_t(uint32_t(int32_t(scaled))&1023u);
    // 0x1e8290..0x1e82a8 builds the native sine/cosine table from degrees.
    const volatile float degrees=float(result.index)*.3515625f;
    const volatile float radians=degrees*.0174532942473888397216796875f;
    result.sine=std::sin(float(radians));result.cosine=std::cos(float(radians));
    result.valid=true;
    return result;
}

inline bool storylandVcsPs2CloudScreenCoordinate(float value,int& result) {
    if(!std::isfinite(value)||double(value)<double(std::numeric_limits<int32_t>::min())||
        double(value)>double(std::numeric_limits<int32_t>::max()))return false;
    const uint16_t native=uint16_t(int32_t(value));
    result=native<32768u?int(native):int(native)-65536;
    return true;
}

inline bool storylandVcsPs2CloudCorners(const StorylandVcsPs2Projection& point,
    const std::array<float,4>& x,const std::array<float,4>& y,const float* projection,
    StorylandVcsPs2CloudSprite& sprite) {
    if(!point.projected||!projection||point.depth<=0)return false;
    for(size_t index=0;index<4;++index)
        if(!std::isfinite(x[index])||!std::isfinite(y[index]))return false;
    if(*std::max_element(x.begin(),x.end())<0||*std::max_element(y.begin(),y.end())<0||
        *std::min_element(x.begin(),x.end())>640||*std::min_element(y.begin(),y.end())>448)return false;
    constexpr std::array<float,4> u{0,0,1,1},v{0,1,1,0};
    for(size_t index=0;index<4;++index) {
        int nativeX=0,nativeY=0;
        if(!storylandVcsPs2CloudScreenCoordinate(x[index],nativeX)||
            !storylandVcsPs2CloudScreenCoordinate(y[index],nativeY))return false;
        auto& vertex=sprite.vertices[index];
        vertex.x=float(nativeX)/320.0f-1.0f;vertex.y=1.0f-float(nativeY)/224.0f;
        vertex.u=u[index];vertex.v=v[index];
    }
    sprite.depth=(-projection[10]*point.depth+projection[14])/point.depth;
    return std::isfinite(sprite.depth);
}

inline bool storylandVcsPs2LowCloudQuad(const StorylandVcsPs2Projection& point,
    const StorylandVcsPs2CloudRotation& rotation,const float* projection,
    const std::array<uint8_t,3>& color,StorylandVcsPs2CloudSprite& sprite) {
    if(!point.projected||!rotation.valid)return false;
    const float halfWidth=point.widthScale*320.0f,halfHeight=point.heightScale*40.0f;
    const volatile float cosineWidth=rotation.cosine*halfWidth,sineHeight=rotation.sine*halfHeight;
    const volatile float cosineHeight=rotation.cosine*halfHeight,sineWidth=rotation.sine*halfWidth;
    const volatile float left=point.x-cosineWidth,right=point.x+cosineWidth;
    const volatile float top=point.y-cosineHeight,bottom=point.y+cosineHeight;
    const std::array<float,4> x{left-sineHeight,left+sineHeight,right+sineHeight,right-sineHeight};
    const std::array<float,4> y{top+sineWidth,bottom+sineWidth,bottom-sineWidth,top-sineWidth};
    if(!storylandVcsPs2CloudCorners(point,x,y,projection,sprite))return false;
    for(auto& vertex:sprite.vertices)vertex.color={color[0],color[1],color[2],255};
    sprite.additive=true;
    return true;
}

inline bool storylandVcsPs2FluffyCloudQuad(const StorylandVcsPs2Projection& point,
    float radius,float sine,float cosine,const std::array<uint8_t,3>& top,
    const std::array<uint8_t,3>& bottom,uint8_t alpha,const float* projection,
    StorylandVcsPs2CloudSprite& sprite) {
    if(!point.projected||!std::isfinite(radius)||radius<=0||
        !std::isfinite(sine)||!std::isfinite(cosine))return false;
    const float halfWidth=point.widthScale*radius,halfHeight=point.heightScale*radius;
    const std::array<float,4> horizontal{-cosine-sine,sine-cosine,cosine+sine,cosine-sine};
    const std::array<float,4> vertical{sine-cosine,cosine+sine,cosine-sine,-cosine-sine};
    std::array<float,4> x{},y{};
    for(size_t index=0;index<4;++index) {
        const volatile float offsetX=halfWidth*horizontal[index],offsetY=halfHeight*vertical[index];
        x[index]=point.x+offsetX;y[index]=point.y+offsetY;
    }
    if(!storylandVcsPs2CloudCorners(point,x,y,projection,sprite))return false;
    for(size_t index=0;index<4;++index) {
        auto& vertex=sprite.vertices[index];
        const float weight=std::clamp((-vertical[index])*.5f+.5f,0.0f,1.0f);
        const float remaining=1.0f-weight;
        for(size_t channel=0;channel<3;++channel) {
            const volatile float upper=float(top[channel])*weight;
            const volatile float lower=float(bottom[channel])*remaining;
            vertex.color[channel]=uint8_t(upper+lower);
        }
        vertex.color[3]=alpha;
    }
    return true;
}

inline std::array<float,3> storylandVcsPs2FluffyCloudRelative(unsigned index,
    float sine,float cosine,float cameraHeight) {
    if(index>=StorylandVcsPs2FluffyCloudX.size())return {};
    const float x=StorylandVcsPs2FluffyCloudX[index]*2.0f;
    const float y=StorylandVcsPs2FluffyCloudY[index]*2.0f;
    const volatile float cosineX=cosine*x,sineY=sine*y,sineX=sine*x,cosineY=cosine*y;
    const volatile float height=StorylandVcsPs2FluffyCloudZ[index]*40.0f;
    return {cosineX+sineY,sineX-cosineY,(height+40.0f)-cameraHeight};
}

inline std::array<uint8_t,3> storylandVcsPs2FluffyCloudTint(
    const std::array<uint8_t,3>& color,float highlight) {
    constexpr std::array<float,3> sun{255,190,190};
    std::array<uint8_t,3> result{};
    const float remaining=1.0f-highlight;
    for(size_t channel=0;channel<3;++channel) {
        const volatile float cloud=float(color[channel])*remaining;
        const volatile float glow=highlight*sun[channel];
        result[channel]=uint8_t(cloud+glow);
    }
    return result;
}

inline StorylandVcsPs2CloudResult storylandVcsPs2Clouds(const float* view,
    const float* projection,const StorylandVcsPs2CloudInputs& input) {
    StorylandVcsPs2CloudResult result;
    if(!view||!projection||!std::isfinite(input.cameraHeight)||!std::isfinite(input.rotation)||
        !std::isfinite(input.cameraRoll)||!std::isfinite(input.fogginess)||
        !std::isfinite(input.cloudCoverage)||!std::isfinite(input.extraSunnyness))return result;
    for(size_t index=0;index<16;++index)
        if(!std::isfinite(view[index])||!std::isfinite(projection[index]))return result;
    const auto lowRotation=storylandVcsPs2CloudRotation(input.cameraRoll);
    if(!lowRotation.valid)return result;
    const float fog=std::clamp(input.fogginess,0.0f,1.0f);
    const float coverage=std::clamp(input.cloudCoverage,0.0f,1.0f);
    const float sunny=std::clamp(input.extraSunnyness,0.0f,1.0f);
    const float lowBrightness=1.0f-std::max({fog,coverage,sunny});
    std::array<uint8_t,3> low{};
    for(size_t channel=0;channel<3;++channel) {
        const unsigned native=unsigned(float(input.low[channel])*lowBrightness);
        low[channel]=uint8_t((native*255u)>>8u);
    }
    for(unsigned texture=0;texture<3;++texture) {
        for(unsigned index=texture;index<12;index+=3) {
            const volatile float height=StorylandVcsPs2LowCloudZ[index]*60.0f;
            const std::array<float,3> relative{StorylandVcsPs2LowCloudX[index]*800.0f,
                StorylandVcsPs2LowCloudY[index]*800.0f,(height+40.0f)-input.cameraHeight};
            const auto point=storylandVcsPs2ProjectPoint(view,projection,relative,false);
            auto& sprite=result.sprites[result.count];
            if(storylandVcsPs2LowCloudQuad(point,lowRotation,projection,low,sprite)) {
                sprite.texture=texture;sprite.cloudIndex=index;
                ++result.count;
            }
        }
    }
    result.lowCount=result.count;
    const uint8_t alpha=uint8_t(160.0f-160.0f*std::max(fog,sunny));
    if(!alpha)return result;
    const float visibility=1.0f-std::max(fog,coverage);
    const float sine=std::sin(input.rotation),cosine=std::cos(input.rotation);
    const volatile float phase=float(input.spin&0xffffu)*9.582519851392135e-05f;
    const float maskAngle=phase+input.cameraRoll;
    if(!std::isfinite(maskAngle))return result;
    const float maskSine=std::sin(maskAngle),maskCosine=std::cos(maskAngle);
    std::array<bool,37> projected{};
    float lastHighlight=0,lastDistance=0,lastX=0,lastY=0;
    for(unsigned index=0;index<37;++index) {
        const auto relative=storylandVcsPs2FluffyCloudRelative(index,sine,cosine,input.cameraHeight);
        const auto point=storylandVcsPs2ProjectPoint(view,projection,relative,false);
        if(!point.projected)continue;
        projected[index]=true;
        lastX=point.x-input.sunScreen[0];lastY=point.y-input.sunScreen[1];
        const volatile float dxSquared=lastX*lastX,dySquared=lastY*lastY;
        lastDistance=std::sqrt(dxSquared+dySquared);
        const volatile float scaledDistance=lastDistance*.00208333344198763370513916015625f;
        lastHighlight=lastDistance<480.0f?(1.0f-scaledDistance)*visibility:0.0f;
        if(lastDistance<64.0f)result.sunBlocked=true;
        const auto top=storylandVcsPs2FluffyCloudTint(input.top,lastHighlight);
        const auto bottom=storylandVcsPs2FluffyCloudTint(input.bottom,lastHighlight);
        auto& sprite=result.sprites[result.count];
        if(storylandVcsPs2FluffyCloudQuad(point,55.0f,maskSine,maskCosine,
            top,bottom,alpha,projection,sprite)) {
            sprite.texture=4;sprite.cloudIndex=index;sprite.additive=false;
            ++result.count;
        }
    }
    result.maskedCount=result.count-result.lowCount;
    // 0x18db10 retains the last projected cloud's highlight, distance, dx and dy.
    if(lastHighlight<=0||lastDistance>=213.0f)return result;
    float sunAngle=std::atan2(lastY,lastX);
    if(sunAngle<0)sunAngle+=6.283185482025146484375f;
    const float highlightAngle=(1.7f-sunAngle)+input.cameraRoll;
    if(!std::isfinite(highlightAngle))return result;
    const float highlightSine=std::sin(highlightAngle),highlightCosine=std::cos(highlightAngle);
    const uint8_t red=uint8_t(lastHighlight*200.0f);
    const std::array<uint8_t,3> color{uint8_t((unsigned(red)*255u)>>8u),0,0};
    for(unsigned index=0;index<37;++index) {
        if(!projected[index])continue;
        const auto relative=storylandVcsPs2FluffyCloudRelative(index,sine,cosine,input.cameraHeight);
        const auto point=storylandVcsPs2ProjectPoint(view,projection,relative,false);
        auto& sprite=result.sprites[result.count];
        if(storylandVcsPs2FluffyCloudQuad(point,30.0f,highlightSine,highlightCosine,
            color,color,255,projection,sprite)) {
            for(auto& vertex:sprite.vertices)vertex.color={color[0],0,0,255};
            sprite.texture=3;sprite.cloudIndex=index;sprite.additive=true;
            ++result.count;
        }
    }
    return result;
}
