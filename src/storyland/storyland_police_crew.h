#pragma once

#include "src/re/reVCS/services/ServiceCrew.h"
#include "src/storyland/storyland_service_population.h"
#include "src/storyland/storyland_police.h"

template<class PlaceDriver>
size_t storylandHandoffPoliceDrivers(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& pedestrians,
    const std::vector<StorylandNativeTrafficActor>& cars,PlaceDriver placeDriver) {
    if(!runtime.missionEnvironment||runtime.paused||runtime.pauseMenu)return 0;
    size_t handedOff=0;
    for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
        auto& vehicle=runtime.vehicles[slot];
        const auto role=storylandVehicleServiceRole(runtime,vehicle);
        if(!storylandLawEnforcementRole(role)||!vehicle.policeRoutine.leaveRequested||!vehicle.hasDriver||
            vehicle.scriptHandle>=0||vehicle.missionDriver||vehicle.coopControlled||vehicle.coopSeatReserved||
            vehicle.health<=0||vehicle.wrecked||!vehicle.visible||!vehicle.clumpVisible||
            int(slot)==runtime.occupiedVehicle||int(slot)==runtime.transitionVehicle||
            !std::isfinite(vehicle.speed)||!std::isfinite(vehicle.lateralSpeed)||
            std::hypot(vehicle.speed,vehicle.lateralSpeed)>=.5f)continue;
        const size_t model=storylandVehicleDriverModel(runtime,vehicle);
        if(model>=runtime.pedestrianModelStats.size()||model>=runtime.pedestrianModelRoles.size()||
            !runtime.pedestrianModelStats[model].valid||
            !storylandLawEnforcementRole(runtime.pedestrianModelRoles[model]))continue;
        if(pedestrians.size()+runtime.missionEnvironment->missionCharacters.size()>=runtime.pedestrians.size())continue;
        const size_t index=pedestrians.size();
        if(runtime.pedestrians[index].scriptHandle>=0||runtime.pedestrians[index].turfWarActorId!=0)continue;
        StorylandNativePoint position{};
        if(!placeDriver(slot,index,position))continue;
        StorylandRuntimePed driver{};
        driver.model=model;driver.stats=runtime.pedestrianModelStats[model];driver.serviceRole=role;
        driver.policePursuing=runtime.wanted>0&&!runtime.policeIgnorePlayer&&runtime.health>0;
        driver.hostile=driver.policePursuing;
        driver.state=driver.policePursuing?StorylandPedState::Combat:StorylandPedState::Idle;
        driver.policeLastSeenAt=vehicle.policeRoutine.target.observedAt;
        driver.policeLastKnownPosition=vehicle.policeRoutine.target.position;
        driver.policeLastKnownPositionValid=vehicle.policeRoutine.target.valid;
        storylandInitializePoliceLoadout(runtime,driver);
        storylandChoosePolicePursuitWeapon(runtime,driver);
        StorylandNativeTrafficActor actor{};
        actor.node=actor.nextNode=UINT32_MAX;actor.position=position;actor.yaw=cars[slot].yaw;
        pedestrians.push_back(actor);runtime.pedestrians[index]=driver;
        vehicle.hasDriver=false;vehicle.parked=true;vehicle.speed=0;vehicle.lateralSpeed=0;
        vehicle.throttle=0;vehicle.braking=true;vehicle.policePursuing=false;
        vehicle.siren=storylandEmergencySirenRole(role)&&runtime.wanted>1;vehicle.vcsViceExitRequested=false;
        ++handedOff;
    }
    return handedOff;
}
