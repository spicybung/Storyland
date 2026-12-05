#pragma once
#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_mission_vm.h"
#include <cmath>
#include <algorithm>

inline bool storylandVehicleHasAttachedScriptFire(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle) {
    if(!runtime.missionEnvironment||vehicle.scriptHandle<0)return false;
    for(const auto& entry:runtime.missionEnvironment->scriptFires) {
        const auto& fire=entry.second;
        if(fire.active&&fire.attachedKind==2&&fire.attachedHandle==vehicle.scriptHandle)return true;
    }
    return false;
}

// Simulation time, independent of visible fire particles and their lifetime.
inline bool storylandVehicleExplosionDue(StorylandRuntimeVehicle& vehicle,bool boat,float seconds,
    bool attachedScriptFire=false,bool lava=false) {
    (void)attachedScriptFire;
    if(!std::isfinite(seconds)||seconds<=0)return false;
    if(vehicle.wrecked||vehicle.charred) {
        vehicle.engineFireTime=0;vehicle.delayedExplosionTime=-1;return false;
    }
    // LCS blast damage can arm a separate delayed explosion, independent of
    // the engine-fire timer and the vehicle's subsequent health.
    if(vehicle.delayedExplosionTime>=0) {
        vehicle.delayedExplosionTime=std::max(0.0f,vehicle.delayedExplosionTime-seconds);
        return vehicle.delayedExplosionTime<=0&&vehicle.canBeDamaged;
    }
    const bool ignitionDamage=vehicle.health<250.0f;
    if(!vehicle.wrecked&&!ignitionDamage) {
        vehicle.charred=false;vehicle.engineFireTime=0;vehicle.engineFireSpent=false;
        vehicle.fireSource={};
    }
    // Retail VCS bicycles take a separate damage path that skips the bike
    // engine-fire particles and its explosion countdown.
    if(ignitionDamage&&!vehicle.wrecked&&!vehicle.charred&&
        vehicle.nativeDefinition.vcsModelLayout&&vehicle.nativeDefinition.nativeType==8)
        return vehicle.health<=0&&vehicle.canBeDamaged;
    if(vehicle.water.immersion>.1f&&!boat&&!lava) {
        vehicle.engineFireTime=0;return false;
    }
    if(vehicle.health<=0)return vehicle.canBeDamaged;
    // A vehicle initialized below the threshold may have no identified
    // attacker. Capture that absence rather than crediting a later hit.
    if(ignitionDamage&&!vehicle.fireSource.captured)vehicle.fireSource.captured=true;
    if(ignitionDamage)
        vehicle.engineFireTime+=seconds;
    else vehicle.engineFireTime=0;
    return vehicle.engineFireTime>5.0f&&vehicle.canBeDamaged;
}

// Burning is gameplay state; the bounded visual-effects pool cannot control it.
inline void storylandStartVehicleEngineFire(StorylandPlayTestRuntime& runtime,size_t slot,
    const StorylandNativePoint& position,bool boat,bool lava,bool scriptFire) {
    if(slot>=runtime.vehicles.size())return;
    auto& vehicle=runtime.vehicles[slot];
    if(vehicle.nativeDefinition.vcsModelLayout&&vehicle.nativeDefinition.nativeType==8)return;
    if(scriptFire||vehicle.wrecked||!std::isfinite(vehicle.health)||
        vehicle.health<=0||vehicle.health>=250.0f||
        (!boat&&!lava&&vehicle.water.immersion>.1f))return;
    if(!vehicle.burning) {
        vehicle.burning=true;
        vehicle.emergencyFireIdentity=0;
        vehicle.emergencyFireStrength=1;
    }
    const auto existing=std::find_if(runtime.effects.begin(),runtime.effects.end(),[&](const auto& effect) {
        return effect.vehicle==int(slot)&&effect.kind==StorylandParticleKind::Flame&&
            effect.scriptFireHandle<0&&!effect.permanent&&effect.remaining>0;
    });
    if(existing!=runtime.effects.end())return;
    StorylandRuntimeEffect fire;
    fire.position=position;
    fire.kind=StorylandParticleKind::Flame;
    fire.remaining=10.0f;
    fire.radius=0.9f;
    fire.damage=7.0f;
    fire.vehicle=int(slot);
    fire.vehicleFireSource=vehicle.fireSource;
    fire.owner=INT32_MAX;
    runtime.effects.push_back(fire);
}

// One extinguished effect must not cancel another attached fire source.
inline void storylandFinishVehicleFireEffect(StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeEffect& ended) {
    if(ended.kind!=StorylandParticleKind::Flame||ended.vehicle<0||ended.scriptFireHandle>=0||
        ended.permanent||size_t(ended.vehicle)>=runtime.vehicles.size())return;
    bool otherEngineFire=false;
    bool otherAttachedFire=false;
    for(const auto& effect:runtime.effects) {
        if(&effect==&ended||effect.vehicle!=ended.vehicle||effect.kind!=StorylandParticleKind::Flame||
            (!effect.permanent&&effect.remaining<=0))continue;
        otherAttachedFire=true;
        if(effect.scriptFireHandle<0&&!effect.permanent)otherEngineFire=true;
    }
    if(otherEngineFire)return;
    auto& vehicle=runtime.vehicles[size_t(ended.vehicle)];
    if(storylandVehicleHasAttachedScriptFire(runtime,vehicle))otherAttachedFire=true;
    vehicle.engineFireSpent=true;
    if(!otherAttachedFire)vehicle.burning=false;
}
