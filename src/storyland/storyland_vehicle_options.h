#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
#include <cmath>
#include "src/leeds/leeds_vehicle.h"

enum class StorylandTrafficPaint : uint8_t { Original, Rainbow, White, Black, Pink, Chrome };

inline constexpr std::array<StorylandTrafficPaint,6> StorylandTrafficPaintModes{
    StorylandTrafficPaint::Original, StorylandTrafficPaint::Rainbow, StorylandTrafficPaint::White,
    StorylandTrafficPaint::Black, StorylandTrafficPaint::Pink, StorylandTrafficPaint::Chrome};

inline const char* storylandTrafficPaintName(StorylandTrafficPaint paint) {
    switch(paint) {
    case StorylandTrafficPaint::Rainbow:return "Rainbow Traffic";
    case StorylandTrafficPaint::White:return "White Traffic";
    case StorylandTrafficPaint::Black:return "Black Traffic";
    case StorylandTrafficPaint::Pink:return "Pink Traffic";
    case StorylandTrafficPaint::Chrome:return "Chrome Traffic";
    default:return "Original Traffic Colours";
    }
}

inline std::array<uint8_t,3> storylandTrafficPaintColor(StorylandTrafficPaint paint,
    uint32_t milliseconds,size_t slot) {
    switch(paint) {
    case StorylandTrafficPaint::White:return {255,255,255};
    case StorylandTrafficPaint::Black:return {12,12,12};
    case StorylandTrafficPaint::Pink:return {255,89,165};
    case StorylandTrafficPaint::Chrome:return {181,188,194};
    case StorylandTrafficPaint::Rainbow: {
        const unsigned hue=(milliseconds%6000u+unsigned(slot%29u)*173u)%6000u;
        const uint8_t rise=uint8_t((hue%1000u)*255u/1000u),fall=uint8_t(255u-rise);
        switch(hue/1000u) {
        case 0:return {255,rise,0};case 1:return {fall,255,0};case 2:return {0,255,rise};
        case 3:return {0,fall,255};case 4:return {rise,0,255};default:return {255,0,fall};
        }
    }
    default:return {255,255,255};
    }
}

inline int storylandTrafficMaterialPaintSlot(const StorylandVehicleDefinition& definition,
    size_t material,uint32_t rgba) {
    if(material<definition.materialPaintSlots.size())return definition.materialPaintSlots[material];
    if(!definition.materialPaintSlots.empty())return -1;
    const uint32_t rgb=rgba&0xFFFFFFu;
    if(rgb==0x0000FF3Cu||rgb==0x00FF00FFu)return 0;
    if(rgb==0x00AF00FFu||rgb==0x0000FFFFu)return 1;
    return -1;
}

struct StorylandDragRacingTuning {
    float engine=1,forwardSpeed=1,grip=1,brakes=1,steeringResponse=1,airResistance=1;
};

inline StorylandDragRacingTuning storylandDragRacingTuning(bool enabled,
    const StorylandVehicleDefinition& definition,bool localDriver,bool water) {
    if(!enabled||!localDriver||water||definition.domain!=StorylandVehicleDomain::Road||
        definition.bicycle()||definition.nativeType<0)return {};
    if(definition.motorcycle())return {1.35f,1.15f,1.24f,1.20f,1.20f,.85f};
    return {1.60f,1.30f,1.45f,1.35f,1.35f,.72f};
}

inline float storylandDragTransmissionSpeed(float speed,float forwardSpeedScale) {
    return speed>0?speed/std::max(1.0f,forwardSpeedScale):speed;
}

inline float storylandDragDriveScale(float throttle,const StorylandDragRacingTuning& tuning) {
    return throttle>0?tuning.engine:1.0f;
}
