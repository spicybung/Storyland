#pragma once

#include "src/storyland/storyland_c2d_lights.h"
#include "src/storyland/storyland_halloween_pumpkin.h"
#include "src/storyland/storyland_pumpkin_palette.h"
#include "src/storyland/storyland_script_object.h"
#include "src/re/reVCS/world/ObjectVisibility.h"

inline StorylandPumpkinPalette storylandPumpkinObjectPalette(const StorylandHalloweenPumpkin& pumpkin,
    const StorylandNativeWorld& native, const StorylandMissionEnvironment& env, int32_t handle) {
    std::vector<StorylandPumpkinColorPoint> points;
    std::vector<StorylandPumpkinPalette> colors;
    for(size_t index:pumpkin.nativeHydrants) {
        if(index>=native.instances.size())continue;
        const auto& instance=native.instances[index];
        const uint64_t key=(uint64_t(instance.poolHeader)<<32)|instance.poolIndex;
        if(env.invisibleNativeObjects.count(key))continue;
        const auto& matrix=native.instances[index].originalMatrix;
        points.push_back({matrix[12],matrix[13],matrix[14],StorylandPumpkinPalette::Blue});
        colors.push_back(storylandPumpkinNativePalette(pumpkin,index,matrix[12],matrix[13],matrix[14]));
    }
    std::vector<const StorylandMissionEnvironment::Object*> objects;
    for(const auto& object:env.objects) {
        if(!object.damage.visible||env.invisibleScriptObjects.count(object.handle))continue;
        const int32_t model=object.model<0&&env.resolveObjectModel?env.resolveObjectModel(object.model):object.model;
        if(pumpkin.replaces(model))objects.push_back(&object);
    }
    std::sort(objects.begin(),objects.end(),[](const auto* a,const auto* b){return a->handle<b->handle;});
    for(const auto* object:objects) {
        auto preferred=storylandPumpkinScriptPalette(object->handle);
        if(object->nativeSourceInstance>=0 && size_t(object->nativeSourceInstance)<native.instances.size()) {
            const size_t index=size_t(object->nativeSourceInstance);
            const auto& origin=native.instances[index].originalMatrix;
            preferred=storylandPumpkinNativePalette(pumpkin,index,origin[12],origin[13],origin[14]);
        }
        const StorylandPumpkinColorPoint point{object->x,object->y,object->z,preferred};
        const auto color=storylandChoosePumpkinColor(point,points,colors);
        if(object->handle==handle)return color;
        points.push_back(point);
        colors.push_back(color);
    }
    return storylandPumpkinScriptPalette(handle);
}

template<class Visit>
inline void storylandVisitPumpkinEffects(const StorylandHalloweenPumpkin* pumpkin,
    const StorylandNativeWorld& native, const StorylandMissionEnvironment& env, bool vcs, Visit visit) {
    if (!pumpkin) return;
    std::vector<uint32_t> scriptOwners;
    for (const auto& object : env.objects) {
        if (!object.damage.visible || env.invisibleScriptObjects.count(object.handle) ||
            (vcs && !storylandVcsScriptObjectAreaVisible(object.area,env.area))) continue;
        const int32_t model = object.model < 0 && env.resolveObjectModel ?
            env.resolveObjectModel(object.model) : object.model;
        if (!pumpkin->replaces(model)) continue;
        if (object.nativeSourceInstance < 0 && object.nativePoolIndex >= 0)
            scriptOwners.push_back(uint32_t(object.nativePoolIndex));
        visit(storylandScriptObjectMatrix(object.x,object.y,object.z,
            object.rotationX,object.rotationY,object.heading),
            storylandPumpkinObjectPalette(*pumpkin,native,env,object.handle));
    }
    if (vcs ? !storylandVcsScriptObjectAreaVisible(0,env.area) : env.area != 0) return;
    for (size_t index : pumpkin->nativeHydrants) {
        if (index >= native.instances.size()) continue;
        const auto& instance = native.instances[index];
        if (!pumpkin->replaces(int32_t(instance.modelId))) continue;
        const uint64_t key = (uint64_t(instance.poolHeader) << 32) | instance.poolIndex;
        if (env.invisibleNativeObjects.count(key) ||
            std::find(scriptOwners.begin(),scriptOwners.end(),instance.poolIndex) != scriptOwners.end()) continue;
        const auto& original = instance.originalMatrix;
        visit(instance.matrix,storylandPumpkinNativePalette(*pumpkin,index,
            original[12],original[13],original[14]));
    }
}

inline bool storylandPumpkinEffectPosition(const StorylandHalloweenPumpkin& pumpkin,
    const std::array<float,16>& matrix, StorylandNativePoint& position,
    std::array<float,3>& outward) {
    constexpr std::array<float,3> normal{-0.15101f,-0.97305f,-0.17428f};
    const auto& face = pumpkin.pinkFaceCenter;
    std::array<float,3> center{};
    for (size_t axis = 0; axis < 3; ++axis) {
        outward[axis] = matrix[axis]*normal[0] + matrix[4+axis]*normal[1] + matrix[8+axis]*normal[2];
        center[axis] = matrix[12+axis] + matrix[axis]*face[0] + matrix[4+axis]*face[1] +
            matrix[8+axis]*face[2] + 0.025f*outward[axis];
        if (!std::isfinite(center[axis]) || !std::isfinite(outward[axis])) return false;
    }
    position = {center[0], center[1], center[2]};
    return true;
}

template<class Visit>
inline void storylandVisitPumpkinPointLights(const StorylandHalloweenPumpkin* pumpkin,
    const StorylandNativeWorld& native, const StorylandMissionEnvironment& env,
    const StorylandNativePoint& focus, bool vcs, Visit visit) {
    if (!pumpkin) return;
    storylandVisitPumpkinEffects(pumpkin,native,env,vcs,[&](const auto& matrix,auto palette) {
        StorylandNativePoint position;
        std::array<float,3> outward{};
        if (!storylandPumpkinEffectPosition(*pumpkin,matrix,position,outward)) return;
        const float dx=focus.x-position.x,dy=focus.y-position.y,dz=focus.z-position.z;
        if (dx*dx+dy*dy+dz*dz>32.0f*32.0f) return;
        const auto color=storylandPumpkinLightColor(palette);
        StorylandC2dPointLight light;
        light.position=position;
        light.color={color[0]/255.0f,color[1]/255.0f,color[2]/255.0f};
        light.radius=2.5f;
        visit(light);
    });
}

inline void storylandCollectPumpkinCoronas(StorylandC2dLightFrame& frame,
    const StorylandHalloweenPumpkin* pumpkin, const StorylandNativeWorld& native,
    const StorylandMissionEnvironment& env, const StorylandNativePoint& eye,
    bool vcs) {
    frame.propSprites.clear();
    if (!pumpkin) return;
    storylandVisitPumpkinEffects(pumpkin,native,env,vcs,[&](const auto& matrix,auto palette) {
        StorylandNativePoint position;
        std::array<float,3> outward{};
        if (!storylandPumpkinEffectPosition(*pumpkin,matrix,position,outward)) return;
        const float dx = eye.x-position.x, dy = eye.y-position.y, dz = eye.z-position.z;
        const float distanceSquared = dx*dx + dy*dy + dz*dz;
        constexpr float range = 32.0f;
        if (!(distanceSquared > 0 && distanceSquared < range*range)) return;
        const float facing = (dx*outward[0] + dy*outward[1] + dz*outward[2]) / std::sqrt(distanceSquared);
        if (!(facing > 0)) return;
        if (env.sphereOnScreen && !env.sphereOnScreen({position.x,position.y,position.z}, 0.16f)) return;
        StorylandC2dCorona corona;
        corona.identity = frame.propSprites.size()+1;
        corona.position = position;
        corona.radius = 0.16f;
        corona.farClip = range;
        corona.color = storylandPumpkinLightColor(palette);
        corona.alpha = uint8_t(168.0f * std::min(1.0f, facing*2.0f));
        corona.texture = "coronastar";
        frame.propSprites.push_back(std::move(corona));
    });
}
