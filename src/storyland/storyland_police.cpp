#include "src/storyland/storyland_police.h"
#include "src/re/reVCS/services/ServiceCrew.h"
#include "src/storyland/storyland_vcs_world_cheats.h"
#include "src/re/reLCS2/peds/PoliceResponse.h"
#include "src/re/reVCS/services/PoliceResponse.h"
#include "src/re/reLCS2/core/HostQueries.h"
#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_service_population.h"
#include "src/storyland/storyland_native_npc_aim.h"
#include "src/storyland/storyland_native_random.h"
#include "src/storyland/storyland_police_tracking.h"
#include <cmath>

namespace {
bool selectPoliceWeapon(const StorylandPlayTestRuntime& runtime,StorylandRuntimePed& officer,int32_t nativeWeapon) {
    for(size_t index=0;index<runtime.weapons.size();++index) {
        const auto& weapon=runtime.weapons[index];
        if(weapon.nativeId!=nativeWeapon)continue;
        if(officer.weapon==index)return true;
        if(officer.weapon!=index) {
            officer.weapon=index;
            officer.melee={};officer.ranged={};officer.lawTask={};officer.fireFlash=0;officer.reloading=0;
            officer.weaponMuzzleValid=false;
        }
        officer.magazine=weapon.clipSize;
        officer.ammunition=1000;
        return true;
    }
    return false;
}

bool playerOnVehicleSurface(const StorylandPlayTestRuntime& runtime) {
    if(!runtime.grounded||runtime.occupiedVehicle>=0)return false;
    for(const auto& car:runtime.movementCars) {
        if(!car.collisionEnabled||std::fabs(runtime.playerPosition.z-car.position.z-car.height)>.2f)continue;
        const float angle=car.yaw*.01745329252f;
        const float cosine=std::cos(angle),sine=std::sin(angle);
        const float dx=runtime.playerPosition.x-car.position.x,dy=runtime.playerPosition.y-car.position.y;
        if(std::fabs(dx*cosine+dy*sine)<=car.halfLength&&
            std::fabs(-dx*sine+dy*cosine)<=car.halfWidth)return true;
    }
    return false;
}

bool playerCarAlarmActive(const StorylandPlayTestRuntime& runtime) {
    if(runtime.occupiedVehicle<0||size_t(runtime.occupiedVehicle)>=runtime.vehicles.size())return false;
    const auto& vehicle=runtime.vehicles[size_t(runtime.occupiedVehicle)];
    return vehicle.nativeDefinition.nativeType==0&&vehicle.health>0&&!vehicle.wrecked&&
        vehicle.alarmMilliseconds!=0&&vehicle.alarmMilliseconds!=UINT16_MAX;
}
}

StorylandNativePoint storylandPoliceInstantHitEnd(StorylandPlayTestRuntime& runtime,
    const StorylandRuntimePed& officer,const StorylandNativePoint& origin,
    const StorylandNativePoint& target,float range,bool playerTarget,float spreadScale) {
    float targetSpeed=0;
    if(playerTarget) {
        if(runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<runtime.vehicles.size()) {
            const auto& vehicle=runtime.vehicles[size_t(runtime.occupiedVehicle)];
            targetSpeed=std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicle.verticalSpeed);
        } else {
            const float vertical=runtime.playerWater.active?
                runtime.playerWater.verticalSpeed:runtime.verticalSpeed;
            targetSpeed=std::hypot(runtime.movementSpeed,vertical);
        }
    }
    return storylandNativeNpcInstantHitEnd(origin,target,range,
        storylandPoliceWeaponAccuracy(officer.serviceRole),playerTarget,
        targetSpeed/StorylandNativePhysicsRate,spreadScale,
        [&](){return storylandNativeRandomUnit(runtime.combatRandom);});
}

bool storylandPoliceOfficerInControl(const StorylandPlayTestRuntime& runtime,const StorylandRuntimePed& officer) {
    return std::isfinite(runtime.elapsed)&&officer.health>0&&officer.renderAlpha>0&&
        officer.state!=StorylandPedState::Dead&&!officer.zombie.active&&!officer.water.active&&
        !officer.bulletReaction.knockdown&&!officer.bulletReaction.active(runtime.elapsed)&&officer.coughTime<=0;
}

bool storylandPoliceReloadPose(const StorylandRuntimePed& officer) {
    return officer.health>0&&officer.state==StorylandPedState::Combat&&!officer.water.active&&
        !officer.fleeActive&&!officer.threatWaiting&&officer.coughTime<=0&&
        !officer.bulletReaction.knockdown&&officer.combatSpeed<=.12f&&
        (officer.reloading>0||(officer.ranged.active&&officer.ranged.reloading));
}

bool storylandPoliceLineOfSight(const StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const StorylandNativePoint& origin,
    const StorylandNativePoint& target,int ignoredVehicle,int targetVehicle) {
    if(!std::isfinite(origin.x)||!std::isfinite(origin.y)||!std::isfinite(origin.z)||
        !std::isfinite(target.x)||!std::isfinite(target.y)||!std::isfinite(target.z))return false;
    float nearest=storylandTraceNativeSegment(world,origin,target);
    if(nearest<.995f)return false;
    StorylandNativePoint normal{};
    for(size_t slot=0;slot<runtime.vehicles.size();++slot) {
        const auto& vehicle=runtime.vehicles[slot];
        if(int(slot)==ignoredVehicle||int(slot)==targetVehicle||!vehicle.collisionEnabled||!vehicle.nativeDefinition.collision)continue;
        std::array<float,16> matrix{};
        if(slot<runtime.vehicleWorldMatrices.size())matrix=runtime.vehicleWorldMatrices[slot];
        else if(!runtime.missionEnvironment||!runtime.missionEnvironment->vehicleWorldMatrix||
            !runtime.missionEnvironment->vehicleWorldMatrix(vehicle.scriptHandle,matrix))continue;
        if(storylandTraceCollisionModel(*vehicle.nativeDefinition.collision,matrix,
            origin,target,nearest,normal)&&nearest<.995f)return false;
    }
    return true;
}

bool storylandPoliceOfficerCanArrest(const StorylandPlayTestRuntime& runtime,size_t officerIndex) {
    if(officerIndex>=runtime.pedestrians.size())return false;
    const auto& officer=runtime.pedestrians[officerIndex];
    return storylandPoliceOfficerInControl(runtime,officer)&&officer.isPolice(runtime.crime.vcs)&&
        officer.policePursuing&&officer.scriptHandle<0&&!officer.serviceVehicleIdentity&&
        !officer.fortBaxterSoldier&&!officer.fleeActive&&!officer.threatWaiting&&
        !officer.melee.active&&!officer.ranged.active&&!officer.lawCombatAim&&officer.fireFlash<=0&&
        !storylandPlayerReactionHoldsTarget(runtime.playerReaction,
            StorylandReactionTargetKind::Ambient,int32_t(officerIndex),officer.stats.modelId);
}

void storylandInitializePoliceLoadout(const StorylandPlayTestRuntime& runtime,StorylandRuntimePed& officer) {
    if(!officer.isPolice(runtime.crime.vcs)||officer.scriptHandle>=0||officer.fortBaxterSoldier)return;
    const auto role=officer.serviceRole;
    const bool tactical=role==StorylandServiceRole::Swat||role==StorylandServiceRole::Vice;
    const bool federal=role==StorylandServiceRole::Fbi||role==StorylandServiceRole::Army;
    const int32_t nativeWeapon=tactical?(runtime.crime.vcs?25:23):
        federal?(runtime.crime.vcs?27:25):0;
    officer.armour=role==StorylandServiceRole::Swat?50.0f:
        federal||role==StorylandServiceRole::Vice?100.0f:0.0f;
    selectPoliceWeapon(runtime,officer,nativeWeapon);
}

void storylandChoosePolicePursuitWeapon(const StorylandPlayTestRuntime& runtime,StorylandRuntimePed& officer) {
    if(!officer.policePursuing||!storylandPoliceOfficerInControl(runtime,officer)||
        officer.weapon>=runtime.weapons.size()||runtime.weapons[officer.weapon].nativeId!=0)return;
    // CopAI changes an unarmed cop's selection; it does not demote an issued gun.
    if(runtime.wanted>1)selectPoliceWeapon(runtime,officer,runtime.crime.vcs?19:17);
    else if(runtime.wanted==1&&!playerOnVehicleSurface(runtime))selectPoliceWeapon(runtime,officer,4);
}

void storylandUpdatePoliceVehicleRoutine(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld* world,const std::vector<StorylandNativeTrafficActor>& cars,
    std::vector<StorylandNativeTrafficActor>& pedestrians,size_t index,
    const StorylandNativePoint& player,float seconds,bool controlled) {
    if(index>=cars.size()||index>=runtime.vehicles.size()||!std::isfinite(seconds)||seconds<=0)return;
    auto& vehicle=runtime.vehicles[index];
    auto& routine=vehicle.policeRoutine;
    const auto role=storylandVehicleServiceRole(runtime,vehicle);
    const bool lawVehicle=storylandLawEnforcementRole(role);
    const bool ambient=lawVehicle&&!controlled&&vehicle.scriptHandle<0&&!vehicle.missionDriver&&
        !vehicle.coopControlled&&!vehicle.coopSeatReserved&&vehicle.hasDriver&&vehicle.health>0&&
        !vehicle.wrecked&&vehicle.visible&&vehicle.clumpVisible&&vehicle.renderAlpha>0;
    if(ambient&&!routine.crewGenerated&&runtime.missionEnvironment&&vehicle.pendingCrewModel<0&&
        std::none_of(vehicle.pendingAdditionalCrew.begin(),vehicle.pendingAdditionalCrew.end(),
            [](const auto& crew){return crew.model>=0;})) {
        vehicle.serviceRole=role;
        const size_t model=storylandVehicleDriverModel(runtime,vehicle);
        const unsigned count=StorylandPoliceVehicle::passengers(runtime.crime.vcs,
            vehicle.nativeDefinition.modelId,role,runtime.wanted,vehicle.nativeDefinition.twoWheels(),cars[index].water);
        bool complete=true;
        for(unsigned seat=0;seat<count;++seat) {
            if(storylandVcsServiceSeatOccupied(runtime,vehicle,int32_t(seat)))continue;
            if(storylandCreateVcsAmbientPassenger(runtime,pedestrians,cars,index,model,uint8_t(seat))<0) {
                complete=false;break;
            }
        }
        routine.crewGenerated=complete;
    }
    const bool wasPursuing=vehicle.policePursuing;
    const bool canRespond=ambient&&runtime.wanted>0&&!runtime.policeIgnorePlayer&&runtime.health>0&&
        runtime.playerControl&&runtime.visibleArea==0;
    const auto& actor=cars[index];
    const float playerRange=std::hypot(actor.position.x-player.x,actor.position.y-player.y,actor.position.z-player.z);
    const float sightDistance=runtime.crime.vcs?storylandVcsPoliceResponse::VehicleSightDistance:
        storylandLcsPoliceResponse::VehicleSightDistance;
    const float dispatchDistance=runtime.crime.vcs?storylandVcsPoliceResponse::VehicleDispatchDistance:
        storylandLcsPoliceResponse::VehicleDispatchDistance;
    routine.targetVisible=canRespond&&world&&playerRange<sightDistance&&
        storylandPoliceLineOfSight(runtime,*world,
            {actor.position.x,actor.position.y,actor.position.z+1.2f},
            {player.x,player.y,player.z+1.2f},int(index),runtime.occupiedVehicle);
    const bool notified=canRespond&&!wasPursuing&&playerRange<dispatchDistance;
    if(routine.targetVisible||notified) {
        routine.target.select(StorylandPoliceTargetKind::Player,1);
        routine.target.observe(player,runtime.elapsed);
        vehicle.policeLastSeenAt=runtime.elapsed;
    }
    const float rememberedRange=storylandPoliceObservedDistance(actor.position,routine.target.position,routine.target.valid);
    const bool remembered=runtime.crime.vcs?
        storylandVcsPoliceResponse::continueVehicle(rememberedRange,runtime.elapsed,vehicle.policeLastSeenAt):
        storylandLcsPoliceResponse::continueVehicle(rememberedRange,runtime.elapsed,vehicle.policeLastSeenAt);
    vehicle.policePursuing=canRespond&&(routine.targetVisible||notified||(wasPursuing&&remembered));
    if(!vehicle.policePursuing) {
        if(wasPursuing&&!controlled)vehicle.siren=false;
        if(vehicle.hasDriver) {
            routine.target={};routine.mission=StorylandPoliceVehicle::Mission::Cruise;
            routine.cruiseSpeed=0;routine.stoppedCounter=0;routine.stoppedCounterFraction=0;
            routine.leaveRequested=false;
            vehicle.vcsViceExitRequested=false;
        }
        return;
    }
    if(!wasPursuing) {
        const uint32_t random=runtime.missionEnvironment?runtime.missionEnvironment->nextNativeRandom():
            storylandNativeRandom(runtime.populationRandom);
        routine.mission=StorylandPoliceVehicle::chooseMission(runtime.crime.vcs,runtime.wanted,random);
        routine.leaveRequested=false;
    }
    const bool targetDriving=runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<runtime.vehicles.size();
    const StorylandRuntimeVehicle* target=targetDriving?&runtime.vehicles[size_t(runtime.occupiedVehicle)]:nullptr;
    const float targetSpeed=target?std::hypot(target->speed,target->lateralSpeed,target->verticalSpeed)/
        StorylandVehicleStepsPerSecond:std::hypot(runtime.pedestrianContactPlayerVelocity.x,
            runtime.pedestrianContactPlayerVelocity.y,runtime.pedestrianContactPlayerVelocity.z)/StorylandVehicleStepsPerSecond;
    const float planarDistance=std::hypot(actor.position.x-routine.target.position.x,actor.position.y-routine.target.position.y);
    const bool avoidRamming=runtime.crime.vcs?vehicle.nativeDefinition.modelId==191:
        target&&target->nativeDefinition.twoWheels();
    const float closePursuitDistance=vehicle.straightLineDistance>0?
        float(vehicle.straightLineDistance):runtime.crime.vcs?
            storylandVcsPoliceResponse::DirectInterceptDistance:
            storylandLcsPoliceResponse::DirectVehicleInterceptDistance;
    routine.mission=StorylandPoliceVehicle::updateMission(routine.mission,planarDistance,
        closePursuitDistance,avoidRamming);
    const float handlingVelocity=runtime.crime.vcs?vehicle.nativeDefinition.maximumAiVelocity:
        vehicle.nativeDefinition.maximumTransmissionVelocity;
    int cruise=StorylandPoliceVehicle::wantedCruise(runtime.crime.vcs,runtime.wanted,handlingVelocity,0,
        world&&world->nativePsp);
    if(StorylandPoliceVehicle::closeMission(routine.mission))
        cruise=StorylandPoliceVehicle::mellowCruise(cruise,runtime.wanted,targetDriving,rememberedRange,targetSpeed);
    routine.cruiseSpeed=float(cruise)*StorylandVehicleStepsPerSecond/60.0f;
    if(routine.targetVisible&&targetDriving&&StorylandPoliceVehicle::closeMission(routine.mission)&&
        targetSpeed<StorylandPoliceVehicle::stopSpeed(routine.mission))
        StorylandPoliceVehicle::advanceStoppedCounter(routine,
            seconds*StorylandVehicleStepsPerSecond,world&&world->nativePsp);
    else {routine.stoppedCounter=0;routine.stoppedCounterFraction=0;}
    constexpr float radians=.01745329251994329577f;
    const bool upsideDown=target&&std::cos((target->bodyRoll-target->roadRoll)*radians)*
        std::cos((target->bodyPitch+target->roadPitch)*radians)<=-.9f;
    const bool tank=runtime.crime.vcs?vehicle.nativeDefinition.modelId==246:
        vehicle.model<runtime.modelNames.size()&&storylandServiceModelStem(runtime.modelNames[vehicle.model])=="rhino";
    // A pending exit must not hold a car indefinitely after the target has
    // moved away before the driver could get out. Resume the pursuit and
    // cancel exit times on passengers who are still seated in this car.
    const float exitCancelDistance=runtime.crime.vcs?28.0f:20.0f;
    if(routine.leaveRequested&&routine.targetVisible&&planarDistance>exitCancelDistance) {
        routine.leaveRequested=false;
        if(vehicle.serviceCrewIdentity)for(auto& ped:runtime.pedestrians)
            if(ped.serviceVehicleIdentity==vehicle.serviceCrewIdentity)ped.policeLeaveVehicleAt=-1;
    }
    if(!routine.leaveRequested&&routine.targetVisible&&StorylandPoliceVehicle::leaveCar(runtime.crime.vcs,
        routine.mission,planarDistance,targetDriving,upsideDown,targetSpeed,routine.stoppedCounter,tank,actor.routeSeed)) {
        routine.leaveRequested=true;
        float delay=.1f;
        for(unsigned seat=0;seat<3;++seat)for(auto& ped:runtime.pedestrians) {
            if(!vehicle.serviceCrewIdentity||ped.serviceVehicleIdentity!=vehicle.serviceCrewIdentity||
                ped.servicePassengerSeat!=seat)continue;
            ped.policeLeaveVehicleAt=runtime.elapsed+delay;
            const uint32_t random=runtime.missionEnvironment?runtime.missionEnvironment->nextNativeRandom():
                storylandNativeRandom(runtime.populationRandom);
            delay+=float(200u+random%200u)/1000.0f;
        }
    }
    vehicle.siren=storylandEmergencySirenRole(role)&&(!routine.leaveRequested||runtime.wanted>1);
    vehicle.vcsViceExitRequested=vehicle.vcsViceUnit&&routine.leaveRequested;
}

bool storylandPolicePresence(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,const StorylandNativePoint& position,float radius) {
    if(!std::isfinite(radius)||radius<0)return false;
    const auto inside=[&](const StorylandNativePoint& point) {
        return std::hypot(point.x-position.x,point.y-position.y,point.z-position.z)<radius;
    };
    for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
        const auto& ped=runtime.pedestrians[index];
        if(ped.health>0&&ped.renderAlpha>0&&ped.state!=StorylandPedState::Dead&&!ped.zombie.active&&
            !ped.fortBaxterSoldier&&ped.isPolice(runtime.crime.vcs)&&inside(pedestrians[index].position))return true;
    }
    for(size_t index=0;index<runtime.vehiclePositions.size()&&index<runtime.vehicles.size();++index) {
        const auto& vehicle=runtime.vehicles[index];
        if(int(index)!=runtime.occupiedVehicle&&vehicle.health>0&&!vehicle.wrecked&&!vehicle.parked&&
            vehicle.visible&&vehicle.clumpVisible&&vehicle.renderAlpha>0&&
            !vehicle.coopControlled&&vehicle.hasDriver&&storylandLawEnforcementRole(storylandVehicleServiceRole(runtime,vehicle))&&
            inside(runtime.vehiclePositions[index]))return true;
    }
    if(runtime.missionEnvironment)for(const auto& entry:runtime.missionEnvironment->missionCharacters) {
        const auto& ped=entry.second;
        if(ped.alive&&ped.health>0&&ped.visible&&!ped.removeFromWorld&&ped.type==6&&inside({ped.x,ped.y,ped.z}))return true;
    }
    return false;
}

void storylandUpdatePoliceCrime(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,const StorylandNativePoint& player,float seconds) {
    auto& crime=runtime.crime;
    crime.synchronize(runtime.wanted);
    crime.policePresence=[&](const StorylandNativePoint& position,float radius) {
        return storylandPolicePresence(runtime,pedestrians,position,radius);
    };
    crime.policeAtCrime=storylandPolicePresence(runtime,pedestrians,player,14.0f);
    crime.policeNearby=storylandPolicePresence(runtime,pedestrians,player,18.0f);
    crime.policeVisible=false;

    struct OfficerContact {
        size_t index=0;
        float distance=0;
        bool eligible=false;
        bool protectedPursuit=false;
    };
    std::vector<OfficerContact> contacts;
    contacts.reserve(std::min(pedestrians.size(),runtime.pedestrians.size()));
    const bool recentShot=runtime.elapsed>=runtime.playerLastGunshotTime&&
        runtime.elapsed-runtime.playerLastGunshotTime<2.0f;
    const bool alarmActive=playerCarAlarmActive(runtime);
    for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
        auto& ped=runtime.pedestrians[index];
        const auto& position=pedestrians[index].position;
        if(ped.fortBaxterSoldier||!ped.isPolice(crime.vcs))continue;
        ped.policeCanSeePlayer=false;
        if(ped.health<=0||ped.state==StorylandPedState::Dead||ped.renderAlpha==0||ped.zombie.active) {
            if(ped.scriptHandle<0) {
                ped.policePursuing=false;
                ped.policeLastKnownPositionValid=false;
            }
            continue;
        }
        const float range=std::hypot(position.x-player.x,position.y-player.y,position.z-player.z);
        if(!std::isfinite(range))continue;
        // ScanForCrimes hears an active car alarm within twenty units. It does
        // not require sight, and an armed-but-silent 0xFFFF alarm is not active.
        // LCS 0x354C18 / VCS 0x326E18.
        if(alarmActive&&range<20.0f&&storylandPoliceOfficerInControl(runtime,ped))
            crime.setLcsWantedNoDrop(1,runtime.maxWanted);
        const float sightDistance=crime.vcs?storylandVcsPoliceResponse::OfficerSightDistance:
            storylandLcsPoliceResponse::OfficerSightDistance;
        const bool seen=range<=sightDistance&&storylandPoliceOfficerInControl(runtime,ped)&&
            storylandPoliceLineOfSight(runtime,world,{position.x,position.y,position.z+1},
                {player.x,player.y,player.z+1},runtime.occupiedVehicle);
        if(seen)crime.policeVisible=true;
        if(ped.scriptHandle>=0||ped.serviceVehicleIdentity)continue;
        const auto& soundPosition=runtime.playerLastGunshotPosition;
        const float soundRange=std::hypot(position.x-soundPosition.x,
            position.y-soundPosition.y,position.z-soundPosition.z);
        const bool heard=recentShot&&runtime.playerLastGunshotTime>ped.policeLastHeardAt&&
            storylandPoliceOfficerInControl(runtime,ped)&&soundRange<=
                (crime.vcs?storylandVcsPoliceResponse::OfficerHearingDistance:
                    storylandLcsPoliceResponse::OfficerHearingDistance);
        ped.policeCanSeePlayer=seen;
        if(heard) {
            ped.policeLastHeardAt=runtime.playerLastGunshotTime;
            if(ped.policeLastHeardAt>ped.policeLastSeenAt) {
                ped.policeLastKnownPosition=soundPosition;
                ped.policeLastKnownPositionValid=true;
            }
        }
        if(seen) {
            ped.policeLastSeenAt=runtime.elapsed;
            ped.policeLastKnownPosition=player;
            ped.policeLastKnownPositionValid=true;
        }
        const float lastContact=std::max(ped.policeLastSeenAt,ped.policeLastHeardAt);
        const float observedRange=storylandPoliceObservedDistance(position,
            ped.policeLastKnownPosition,ped.policeLastKnownPositionValid);
        const bool remembered=ped.policePursuing&&ped.policeLastKnownPositionValid&&
            (crime.vcs?storylandVcsPoliceResponse::continueOfficer(observedRange,runtime.elapsed,lastContact):
                storylandLcsPoliceResponse::continueOfficer(observedRange,runtime.elapsed,lastContact));
        const bool eligible=(seen||heard||remembered)&&
            (ped.policePursuing||storylandPoliceOfficerInControl(runtime,ped));
        contacts.push_back({index,observedRange,eligible,ped.policePursuing&&observedRange<=10.0f});
    }
    if(alarmActive) {
        for(size_t index=0;index<runtime.vehicles.size()&&index<runtime.vehiclePositions.size();++index) {
            const auto& vehicle=runtime.vehicles[index];
            if(int(index)==runtime.occupiedVehicle||vehicle.coopControlled||vehicle.health<=0||
                vehicle.wrecked||vehicle.parked||!vehicle.visible||!vehicle.clumpVisible||
                vehicle.renderAlpha==0||!vehicle.hasDriver||
                !storylandLawEnforcementRole(storylandVehicleServiceRole(runtime,vehicle)))continue;
            const auto& position=runtime.vehiclePositions[index];
            if(std::hypot(position.x-player.x,position.y-player.y,position.z-player.z)<20.0f) {
                crime.setLcsWantedNoDrop(1,runtime.maxWanted);
                break;
            }
        }
    }
    runtime.wanted=crime.update(seconds,runtime.maxWanted,runtime.policeIgnorePlayer,runtime.wantedMultiplier);
    storylandMaintainNeverWanted(runtime);
    storylandUpdateLcsWantedSuspension(runtime);
    crime.policePresence={};

    const bool pursuing=runtime.wanted>0&&!runtime.policeIgnorePlayer&&runtime.health>0&&
        runtime.playerControl&&runtime.visibleArea==0;
    const unsigned available=storylandPoliceBudget(pursuing?runtime.wanted:0,crime.vcs).officers;
    // Retail keeps close incumbents, then replaces the farthest pursuer with a
    // nearer eligible officer. Police vehicles have their own wanted budget.
    std::stable_sort(contacts.begin(),contacts.end(),[&](const OfficerContact& a,const OfficerContact& b) {
        if(a.eligible!=b.eligible)return a.eligible;
        if(a.protectedPursuit!=b.protectedPursuit)return a.protectedPursuit;
        if(a.distance!=b.distance)return a.distance<b.distance;
        return runtime.pedestrians[a.index].policePursuing&&!runtime.pedestrians[b.index].policePursuing;
    });

    float nativeTargetSpeed=0.0f;
    const bool targetDriving=runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<runtime.vehicles.size();
    if(targetDriving) {
        const auto& vehicle=runtime.vehicles[size_t(runtime.occupiedVehicle)];
        nativeTargetSpeed=std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicle.verticalSpeed)/StorylandNativePhysicsRate;
    }
    unsigned activated=0;
    for(const auto& contact:contacts) {
        auto& officer=runtime.pedestrians[contact.index];
        const bool engage=pursuing&&contact.eligible&&
            (activated<available||contact.protectedPursuit)&&
            !(officer.policeCanSeePlayer&&targetDriving&&
                StorylandLawTask::releaseVehiclePursuit(contact.distance,nativeTargetSpeed));
        if(engage) {
            ++activated;
            officer.policePursuing=true;
            officer.hostile=true;
            if(officer.fleeActive&&officer.fleeFromPlayer&&storylandPoliceOfficerInControl(runtime,officer))
                officer.clearFlee();
            if(!officer.fleeActive&&storylandPoliceOfficerInControl(runtime,officer))
                officer.state=StorylandPedState::Combat;
            storylandChoosePolicePursuitWeapon(runtime,officer);
        } else if(officer.policePursuing) {
            officer.policePursuing=false;
            officer.lawTask={};
            officer.lawTarget={};
            officer.lawCombatAim=false;officer.lawCover={};officer.lawCoverDuck=false;
            officer.lawSeekNode=UINT32_MAX;officer.lawBlockedNode=UINT32_MAX;
            officer.lawSeekBlockedSeconds=0;officer.lawArrestTime=-1;
            officer.policeLastKnownPositionValid=false;
            officer.hostile=officer.personallyProvoked||officer.playOptionHostile;
            if(!officer.hostile) {
                officer.melee={};officer.ranged={};officer.fireFlash=0;
                if(officer.state==StorylandPedState::Combat)officer.state=StorylandPedState::Walk;
            }
        }
    }
}

void storylandDispatchPolice(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    std::vector<StorylandNativeTrafficActor>& pedestrians,const StorylandNativePoint& player,float cameraYaw,float seconds) {
    if(runtime.wanted<=0||runtime.policeIgnorePlayer||runtime.health<=0||!runtime.playerControl)return;
    const auto role=storylandWantedPoliceRole(runtime.wanted);
    size_t model=storylandChooseVehicleDriver(role,-1,runtime.pedestrianModelStats,runtime.pedestrianModelRoles,
        runtime.populationRandom);
    if(model==SIZE_MAX&&role!=StorylandServiceRole::Police)
        model=storylandChooseVehicleDriver(StorylandServiceRole::Police,-1,runtime.pedestrianModelStats,
            runtime.pedestrianModelRoles,runtime.populationRandom);
    if(model==SIZE_MAX)return;
    StorylandRuntimePed officer;officer.model=model;officer.stats=runtime.pedestrianModelStats[model];
    officer.serviceRole=runtime.pedestrianModelRoles[model];
    storylandInitializePoliceLoadout(runtime,officer);
    storylandDispatchFootPolice(runtime,world,runtime.livePaths,pedestrians,officer,player,cameraYaw,seconds);
}
