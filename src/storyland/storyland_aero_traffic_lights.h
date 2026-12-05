#pragma once

#include "src/storyland/storyland_c2d_lights.h"
#include "src/storyland/storyland_traffic_lights.h"
#include <array>
#include <cmath>
#include <cstdint>

constexpr uint32_t storylandAeroTrafficModelHash(const char* name) {
    uint32_t crc=0xFFFFFFFFu;
    for(;*name;++name) {
        char character=*name;
        if(character>='a'&&character<='z')character=char(character-'a'+'A');
        crc^=uint8_t(character);
        for(unsigned bit=0;bit<8;++bit)
            crc=(crc>>1)^((crc&1u)?0xEDB88320u:0u);
    }
    return crc;
}

inline unsigned storylandAeroTrafficGroup(float forwardX,float forwardY) {
    float angle=std::atan2(forwardY,forwardX)*57.29577951308232f;
    if(angle<0)angle+=360.0f;
    return ((angle>60.0f&&angle<150.0f)||(angle>240.0f&&angle<330.0f))?1u:2u;
}

inline bool storylandAeroTrafficSlot(unsigned modelKind,unsigned slot,StorylandTrafficLight phase) {
    if(phase==StorylandTrafficLight::Off)return false;
    const unsigned color=phase==StorylandTrafficLight::Red?0u:
        phase==StorylandTrafficLight::Amber?1u:2u;
    if(modelKind==0)return slot==color*2||slot==color*2+1;
    if(modelKind==1)return slot==color||slot==color+3;
    if(modelKind==2)return slot==color;
    // LCS trafficlight1 stores two bulbs at each of three heights.
    const unsigned lcsSlot=phase==StorylandTrafficLight::Red?2u:
        phase==StorylandTrafficLight::Amber?0u:1u;
    return slot==lcsSlot||slot==lcsSlot+3;
}

template<class Archive,class Visit>
void storylandForEachAeroTrafficLight(const Archive& archive,const StorylandC2dLightClock& clock,
    const StorylandNativePoint& camera,float wind,bool forcedGreen,Visit visit) {
    // Match the model-info hashes already attached to decoded 2DFX rows.
    // This avoids four full model-table scans on every rendered frame.
    constexpr std::array<uint32_t,4> models{
        storylandAeroTrafficModelHash("MTraffic1"),storylandAeroTrafficModelHash("MTraffic2"),
        storylandAeroTrafficModelHash("MTraffic4"),storylandAeroTrafficModelHash("trafficlight1")};
    const auto& effects=archive.leeds2dfxEffects();
    const auto& world=archive.nativeWorld();
    for(const auto& source:archive.leeds2dfxWorldInstances()) {
        if(!source.valid||!source.nativeProcessLights||source.effectIndex>=effects.size()||source.atZ<.96f||
            !storylandC2dSourceVisible(source,world))continue;
        const auto& effect=effects[source.effectIndex];
        if(!effect.valid||!effect.isLight||effect.lightType!=12)continue;
        size_t kind=0;
        while(kind<models.size()&&effect.modelHash!=models[kind])++kind;
        if(kind==models.size())continue;
        const float dx=source.worldX-camera.x,dy=source.worldY-camera.y;
        if(dx*dx+dy*dy>88.0f*88.0f)continue;
        const auto phase=storylandRetailTrafficLightDisplay(storylandAeroTrafficGroup(source.upX,source.upY),
            clock.milliseconds,wind,forcedGreen,clock.vcs);
        if(!storylandAeroTrafficSlot(unsigned(kind),effect.modelEffectIndex,phase))continue;
        StorylandNativePoint position;
        if(!storylandC2dResolveLightPosition(effect,source,world,position))continue;
        StorylandC2dPointLight light;
        light.position=position;light.radius=8.0f;
        const float strength=clock.hour<7||clock.hour>=19?.8f:.18f;
        light.color=phase==StorylandTrafficLight::Green?std::array<float,3>{0.0f,strength,0.0f}:
            phase==StorylandTrafficLight::Amber?std::array<float,3>{strength,strength*.5f,0.0f}:
            std::array<float,3>{strength,0.0f,0.0f};
        light.wetReflection=true;
        visit(light);
    }
}
