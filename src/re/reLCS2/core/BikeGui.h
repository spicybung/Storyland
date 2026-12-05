#pragma once

#include "imgui.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace StorylandLcsBikeGui {

enum class Motion { Driving, Braking, Waiting, Away };
enum class Stunt { None, Raising, Wheelie, Lowering, FrontTip, FrontHold, Settling };

struct ExhaustPuff {
    ImVec2 position{},velocity{};
    float age=0,lifetime=0,radius=0;
};

struct AnimationState {
    Motion motion=Motion::Driving;
    Stunt stunt=Stunt::None;
    float width=0,position=-160,speed=0,cruiseSpeed=150;
    float stopPosition=0,stopDuration=0,waitTime=0,returnDelay=0;
    float stuntPosition=0,stuntTime=0,wheelieDuration=0,frontHoldDuration=0,angle=0;
    float exhaustTime=0;
    int direction=1;
    bool initialized=false,stopPlanned=false,wheeliePlanned=false,frontTipPlanned=false;
    uint32_t passCount=0,randomSeed=0x54F163B9u,exhaustSeed=0x684CED31u;
    std::array<ExhaustPuff,24> exhaust{};
    size_t nextExhaust=0;
};

inline float Random01(AnimationState& state) {
    state.randomSeed=state.randomSeed*1664525u+1013904223u;
    return float(state.randomSeed>>8)/16777216.0f;
}

inline float ExhaustRandom01(AnimationState& state) {
    state.exhaustSeed=state.exhaustSeed*1664525u+1013904223u;
    return float(state.exhaustSeed>>8)/16777216.0f;
}

inline float Ease(float fraction) {
    const float value=std::clamp(fraction,0.0f,1.0f);
    return value*value*value*(value*(value*6.0f-15.0f)+10.0f);
}

inline void BeginPass(AnimationState& state) {
    state.motion=Motion::Driving;state.stunt=Stunt::None;
    state.speed=0;state.angle=0;state.waitTime=0;state.stuntTime=0;
    state.cruiseSpeed=135+Random01(state)*45;
    state.stopPlanned=state.width>260&&Random01(state)<.58f;
    state.stopPosition=state.width*(.32f+Random01(state)*.36f);
    state.stopDuration=1.1f+Random01(state)*2.4f;
    state.wheeliePlanned=state.width>300&&(state.passCount==0||Random01(state)<.72f);
    const float stuntProgress=.24f+Random01(state)*.18f;
    state.stuntPosition=state.width*(state.direction>0?stuntProgress:1.0f-stuntProgress);
    state.wheelieDuration=1.15f+Random01(state)*.9f;
    state.frontHoldDuration=.65f+Random01(state)*.55f;
    state.frontTipPlanned=state.width>300&&(state.passCount==0||Random01(state)<.68f);
    ++state.passCount;
}

inline void AdvanceStunt(AnimationState& state,float seconds) {
    if(state.stunt==Stunt::None)return;
    state.stuntTime+=seconds;
    float duration=0;
    Stunt following=Stunt::None;
    const auto balance=[&](float length,float amplitude,float frequency) {
        const float envelope=Ease(state.stuntTime/.2f)*Ease((length-state.stuntTime)/.2f);
        return std::sin(state.stuntTime*frequency)*amplitude*envelope;
    };
    switch(state.stunt) {
    case Stunt::Raising:
        duration=.55f;state.angle=-.55f*Ease(state.stuntTime/duration);following=Stunt::Wheelie;break;
    case Stunt::Wheelie:
        duration=state.wheelieDuration;
        state.angle=-.55f+balance(duration,.018f,7.0f);following=Stunt::Lowering;break;
    case Stunt::Lowering:
        duration=.65f;state.angle=-.55f*(1-Ease(state.stuntTime/duration));
        following=state.frontTipPlanned?Stunt::FrontTip:Stunt::None;break;
    case Stunt::FrontTip:
        duration=.45f;state.angle=.44f*Ease(state.stuntTime/duration);following=Stunt::FrontHold;break;
    case Stunt::FrontHold:
        duration=state.frontHoldDuration;
        state.angle=.44f+balance(duration,.012f,8.0f);following=Stunt::Settling;break;
    case Stunt::Settling:
        duration=.55f;state.angle=.44f*(1-Ease(state.stuntTime/duration));break;
    default:break;
    }
    if(state.stuntTime>=duration) {
        state.stunt=following;state.stuntTime=0;
        if(following==Stunt::None||following==Stunt::FrontTip)state.angle=0;
        if(following==Stunt::FrontTip)state.frontTipPlanned=false;
    }
}

struct SpritePose {
    std::array<ImVec2,4> corners{};
    ImVec2 rearContact{},frontContact{},exhaustPosition{},exhaustDirection{};
};

inline SpritePose BuildPose(const AnimationState& state,float x,float baseline,float scale) {
    constexpr float cropLeft=55,cropTop=185,cropRight=1214,cropBottom=1172;
    constexpr float rearX=240,rearY=1111,frontX=1042,frontY=1169;
    constexpr float headX=584,headY=188;
    const float neutral=-std::atan2(frontY-rearY,frontX-rearX);
    const float neutralCosine=std::cos(neutral),neutralSine=std::sin(neutral);
    const float standingHeight=-((headX-rearX)*neutralSine+(headY-rearY)*neutralCosine);
    const float pixelScale=67.0f*scale/standingHeight;
    const float wheelbase=std::hypot(frontX-rearX,frontY-rearY)*pixelScale;
    const float pivot=state.angle>0?wheelbase:0;
    const float cosine=std::cos(state.angle),sine=std::sin(state.angle);
    const auto point=[&](float sourceX,float sourceY) {
        const float dx=(sourceX-rearX)*pixelScale,dy=(sourceY-rearY)*pixelScale;
        const float localX=dx*neutralCosine-dy*neutralSine;
        const float localY=dx*neutralSine+dy*neutralCosine;
        const float rotatedX=pivot+(localX-pivot)*cosine-localY*sine;
        const float rotatedY=(localX-pivot)*sine+localY*cosine;
        return ImVec2(x+float(state.direction)*(rotatedX-wheelbase*.5f),baseline+rotatedY);
    };
    const ImVec2 exhaustPosition=point(184,682);
    const ImVec2 exhaustEnd=point(104,666);
    const float exhaustLength=std::hypot(exhaustEnd.x-exhaustPosition.x,exhaustEnd.y-exhaustPosition.y);
    return {{{point(cropLeft,cropTop),point(cropRight,cropTop),
        point(cropRight,cropBottom),point(cropLeft,cropBottom)}},
        point(rearX,rearY),point(frontX,frontY),exhaustPosition,
        {(exhaustEnd.x-exhaustPosition.x)/exhaustLength,(exhaustEnd.y-exhaustPosition.y)/exhaustLength}};
}

inline void AdvanceExhaust(AnimationState& state,float seconds) {
    for(auto& puff:state.exhaust) {
        if(puff.age>=puff.lifetime)continue;
        puff.age+=seconds;
        puff.position.x+=puff.velocity.x*seconds;
        puff.position.y+=puff.velocity.y*seconds;
        puff.velocity.x*=std::max(0.0f,1.0f-seconds*.65f);
        puff.velocity.y-=seconds*3.0f;
    }
    if(state.motion==Motion::Away)return;
    state.exhaustTime+=seconds;
    const float moving=std::clamp(state.speed/state.cruiseSpeed,0.0f,1.0f);
    const float interval=.14f-moving*.065f;
    if(state.exhaustTime<interval)return;
    state.exhaustTime-=interval;
    const auto pose=BuildPose(state,state.position,0,1);
    auto& puff=state.exhaust[state.nextExhaust];
    state.nextExhaust=(state.nextExhaust+1)%state.exhaust.size();
    const float impulse=24.0f+moving*18.0f+ExhaustRandom01(state)*8.0f;
    puff.position=pose.exhaustPosition;
    puff.velocity={pose.exhaustDirection.x*impulse+float(state.direction)*state.speed*.12f,
        pose.exhaustDirection.y*impulse-7.0f-ExhaustRandom01(state)*4.0f};
    puff.age=0;puff.lifetime=1.1f+ExhaustRandom01(state)*.5f;
    puff.radius=1.4f+ExhaustRandom01(state)*1.1f;
}

inline void Advance(AnimationState& state,float deltaTime,float width) {
    if(!std::isfinite(width)||width<=0)return;
    if(!state.initialized) {
        state.initialized=true;state.width=width;BeginPass(state);
    } else if(state.width!=width) {
        const float progress=(state.position+160)/(state.width+320);
        state.position=progress*(width+320)-160;
        const float ratio=width/state.width;
        state.stopPosition*=ratio;state.stuntPosition*=ratio;
        for(auto& puff:state.exhaust)puff.position.x*=ratio;
        state.width=width;
    }
    if(!std::isfinite(deltaTime)||deltaTime<=0)return;
    float remaining=std::min(deltaTime,.25f);
    while(remaining>0) {
        const float step=std::min(remaining,1.0f/120.0f);remaining-=step;
        if(state.motion==Motion::Away) {
            state.waitTime+=step;
            if(state.waitTime>=state.returnDelay) {
                state.direction=-state.direction;
                BeginPass(state);
            }
            AdvanceExhaust(state,step);
            continue;
        }
        if(state.motion==Motion::Waiting) {
            state.waitTime+=step;
            if(state.waitTime>=state.stopDuration) {
                state.motion=Motion::Driving;state.waitTime=0;
            }
            AdvanceExhaust(state,step);
            continue;
        }
        if(state.motion==Motion::Driving&&state.stunt==Stunt::None&&
            (state.wheeliePlanned||state.frontTipPlanned)&&
            (state.position-state.stuntPosition)*state.direction>=0&&
            state.position>65&&state.position<width-65) {
            state.stunt=state.wheeliePlanned?Stunt::Raising:Stunt::FrontTip;
            state.wheeliePlanned=false;state.stuntTime=0;
            if(state.stunt==Stunt::FrontTip)state.frontTipPlanned=false;
        }
        AdvanceStunt(state,step);
        const float distanceToStop=(state.stopPosition-state.position)*state.direction;
        if(state.stopPlanned&&state.stunt==Stunt::None&&
            distanceToStop<=state.speed*state.speed/300+state.speed*step) {
            state.stopPlanned=false;state.motion=Motion::Braking;
        }
        const bool frontWheelBalance=state.stunt==Stunt::FrontTip||state.stunt==Stunt::FrontHold||
            state.stunt==Stunt::Settling;
        const float previous=state.speed;
        if(state.motion==Motion::Braking||frontWheelBalance)state.speed=std::max(0.0f,state.speed-150*step);
        else {
            const float target=state.stunt==Stunt::None?state.cruiseSpeed:state.cruiseSpeed*.78f;
            if(state.speed<target)state.speed=std::min(target,state.speed+175*step);
            else state.speed=std::max(target,state.speed-90*step);
        }
        state.position+=float(state.direction)*(previous+state.speed)*.5f*step;
        if(state.motion==Motion::Braking&&state.speed==0) {
            state.motion=Motion::Waiting;state.waitTime=0;
        }
        if((state.direction>0&&state.position>width+160)||(state.direction<0&&state.position<-160)) {
            state.position=state.direction>0?width+160:-160;
            state.motion=Motion::Away;state.stunt=Stunt::None;state.angle=0;state.speed=0;
            state.waitTime=0;state.returnDelay=.9f+Random01(state)*2.1f;
        }
        AdvanceExhaust(state,step);
    }
}

inline void DrawExhaust(ImDrawList* draw,const AnimationState& state,const ImVec2& origin,float scale) {
    for(const auto& puff:state.exhaust) {
        if(puff.lifetime<=0||puff.age>=puff.lifetime)continue;
        const float progress=puff.age/puff.lifetime;
        const float opacity=Ease(puff.age/.08f)*(1.0f-progress)*(1.0f-progress);
        const ImVec2 center(origin.x+puff.position.x*scale,origin.y+puff.position.y*scale);
        const float radius=(puff.radius+progress*4.0f)*scale;
        draw->AddCircleFilled(center,radius,IM_COL32(154,158,163,int(opacity*28)),10);
        draw->AddCircleFilled(center,radius*.62f,IM_COL32(130,134,140,int(opacity*50)),10);
    }
}

inline AnimationState& GetState() {
    static AnimationState state;
    return state;
}

inline void Render(bool lcsFormatSelected,bool enabled=true,float uiScale=1,
    ImTextureID riderTexture=ImTextureID(0),float bottomUiHeight=0) {
    auto& state=GetState();
    if(!lcsFormatSelected||!enabled||!ImGui::GetCurrentContext()) {state=AnimationState{};return;}
    auto* viewport=ImGui::GetMainViewport();
    if(viewport->Size.x<=0||viewport->Size.y<=0)return;
    const float scale=std::isfinite(uiScale)?std::clamp(uiScale,.5f,3.0f):1.0f;
    const float width=viewport->Size.x/scale;
    Advance(state,ImGui::GetIO().DeltaTime,width);
    const ImVec2 bottomRight(viewport->Pos.x+viewport->Size.x,viewport->Pos.y+viewport->Size.y);
    const float visibleBottom=bottomRight.y-
        (std::isfinite(bottomUiHeight)?std::clamp(bottomUiHeight,0.0f,viewport->Size.y):0.0f);
    const float baseline=visibleBottom;
    const ImVec2 clipBottom(bottomRight.x,visibleBottom);
    if(riderTexture) {
        auto* riderDraw=ImGui::GetForegroundDrawList(viewport);
        riderDraw->PushClipRect(viewport->Pos,clipBottom,true);
        DrawExhaust(riderDraw,state,ImVec2(viewport->Pos.x,baseline),scale);
        if(state.motion!=Motion::Away) {
            const auto pose=BuildPose(state,viewport->Pos.x+state.position*scale,baseline,scale);
            constexpr float imageSize=1254;
            riderDraw->AddImageQuad(riderTexture,pose.corners[0],pose.corners[1],pose.corners[2],pose.corners[3],
                ImVec2(55/imageSize,185/imageSize),ImVec2(1214/imageSize,185/imageSize),
                ImVec2(1214/imageSize,1172/imageSize),ImVec2(55/imageSize,1172/imageSize));
        }
        riderDraw->PopClipRect();
    }
}

}
