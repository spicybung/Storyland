#pragma once

#include "src/storyland/storyland_vehicle_lights.h"
#include "src/storyland/storyland_cheat_visuals.h"
#include "src/storyland/storyland_muzzle_flash.h"
#include "src/storyland/storyland_weapon_visuals.h"
#include "src/storyland/storyland_muzzle_emission.h"

template<class Emit>
void storylandVisitMuzzleEmissionLights(const StorylandPlayTestRuntime& runtime,Emit emit) {
    for(const auto& particle:runtime.particles) {
        if(particle.kind!=StorylandParticleKind::MuzzleFlash)continue;
        const auto position=storylandMuzzleFlashPosition(particle,runtime);
        StorylandPs2PointLight light;
        if(storylandMakeMuzzleEmission(particle.remaining,particle.lifetime,
            {position.x,position.y,position.z},light))emit(light);
    }
}

template<class Emit>
void storylandVisitAeroEmergencyLights(const StorylandVehicleLightFrame& frame,Emit emit) {
    std::array<StorylandPs2PointLight,2> groups{};
    std::array<unsigned,2> counts{};
    for(size_t index=0;index<frame.emergency.coronaCount&&index<frame.emergency.coronas.size();++index) {
        const auto& corona=frame.emergency.coronas[index];
        const size_t group=corona.color[2]>corona.color[0]?1u:0u;
        auto& light=groups[group];
        for(size_t axis=0;axis<3;++axis) {
            light.position[axis]+=corona.position[axis];
            light.color[axis]+=float(corona.color[axis])/255.0f;
        }
        ++counts[group];
    }
    for(size_t index=0;index<groups.size();++index) {
        if(!counts[index])continue;
        auto& light=groups[index];
        const float reciprocal=1.0f/float(counts[index]);
        for(size_t axis=0;axis<3;++axis) {
            light.position[axis]*=reciprocal;
            light.color[axis]*=reciprocal*1.35f;
        }
        // Eight metres radius keeps the flashing spill local to the vehicle.
        light.radius=8.0f;
        light.emergencySiren=true;
        emit(light);
    }
}

template<class Actors,class Emit>
void storylandVisitAeroEmissionLights(const StorylandPlayTestRuntime& runtime,
    const Actors& actors,const std::array<float,3>& camera,float clockSeconds,
    float trafficDensity,Emit emit,bool includeVehicleLamps=false) {
    const auto submit=[&](const StorylandPs2PointLight& light) {
        if(!(light.radius>0)||!std::isfinite(light.radius))return;
        for(float component:light.position)if(!std::isfinite(component))return;
        for(float component:light.color)if(!std::isfinite(component))return;
        const float distance=std::hypot(light.position[0]-camera[0],
            light.position[1]-camera[1],light.position[2]-camera[2]);
        if(distance>60.0f+light.radius)return;
        if(light.color[0]>0||light.color[1]>0||light.color[2]>0)emit(light);
    };
    for(size_t index=0;index<runtime.vehicles.size()&&index<actors.size();++index) {
        const auto& vehicle=runtime.vehicles[index];
        if(storylandCheatHideVehicle(runtime,vehicle,index))continue;
        const auto& actor=actors[index];
        const bool activeLamps=includeVehicleLamps&&(vehicle.headlightsOn||vehicle.braking||
            storylandVehicleReversing(vehicle)||vehicle.taxiLight);
        if((!vehicle.siren&&!activeLamps)||actor.water||vehicle.health<=0||vehicle.charred||
            !vehicle.visible||!vehicle.clumpVisible||!vehicle.renderAlpha)continue;
        if(trafficDensity<=0&&vehicle.scriptHandle<0&&vehicle.generator<0&&vehicle.savedGarage<0&&
            !vehicle.coopControlled&&int(index)!=runtime.occupiedVehicle)continue;
        const auto& definition=vehicle.nativeDefinition;
        const auto mesh=storylandVehicleRenderFrame(definition,
            {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
            vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
            false,vehicle.craneCarried?&vehicle.craneFrame:nullptr,vehicle.bikeVisualLean);
        StorylandVehicleLampState state;
        state.siren=vehicle.siren;state.serviceRole=storylandVehicleSirenRole(runtime,vehicle);
        state.headlights=vehicle.headlightsOn;state.braking=vehicle.braking;
        state.reversing=storylandVehicleReversing(vehicle);state.engine=vehicle.engineOn||
            (vehicle.alarmMilliseconds!=0&&vehicle.alarmMilliseconds!=UINT16_MAX);
        state.damage=vehicle.lightDamage;
        state.clockSeconds=clockSeconds;state.steeringAngle=vehicle.steeringAngle;
        const auto vehicleFrame=storylandVehicleMatrixProduct(mesh,definition.previewRoot);
        // Strobe illumination must not disappear merely because the camera is
        // behind an unmarked car's front-facing dashboard corona.
        const std::array<float,3> lampView{vehicleFrame[12]+vehicleFrame[4]*15.0f,
            vehicleFrame[13]+vehicleFrame[5]*15.0f,vehicleFrame[14]+vehicleFrame[6]*15.0f};
        const auto frame=storylandVehicleLights(definition,vehicleFrame,state,lampView);
        if(includeVehicleLamps) {
            for(size_t light=0;light<frame.emergencyPointLightBegin;++light)
                submit(frame.pointLights[light]);
            if(vehicle.taxiLight) {
                StorylandPs2PointLight sign;
                sign.position={vehicleFrame[12],vehicleFrame[13],vehicleFrame[14]+vehicle.bodyHeight};
                sign.color={1.0f,.65f,.18f};sign.radius=4.0f;submit(sign);
            }
        }
        storylandVisitAeroEmergencyLights(frame,submit);
    }
    storylandVisitMuzzleEmissionLights(runtime,submit);
    for(const auto& trace:runtime.shotTraces) {
        if(!std::isfinite(trace.remaining)||!std::isfinite(trace.lifetime)||
            trace.remaining<=0||trace.lifetime<=0||trace.remaining>=trace.lifetime)continue;
        auto from=trace.from,to=trace.to;
        float fade=std::clamp(trace.remaining/trace.lifetime,0.0f,1.0f);
        if(!trace.vcs) {
            const auto segment=storylandWeaponTraceSegment(trace);
            if(!segment.visible)continue;
            from=segment.tail;to=segment.head;fade=segment.alpha;
        }
        for(float fraction:{.125f,.5f,.875f}) {
            StorylandPs2PointLight light;
            light.position={from.x+(to.x-from.x)*fraction,from.y+(to.y-from.y)*fraction,
                from.z+(to.z-from.z)*fraction};
            light.color={.85f*fade,.42f*fade,.10f*fade};light.radius=2.5f;
            submit(light);
        }
    }
}
