#include "src/re/shared/peds/DismembermentRender.h"
#include "src/storyland/storyland_rubbish_runtime.h"
#include "src/storyland/storyland_winter_pedestrian.h"
#include "src/storyland/storyland_vcs_world_cheats.h"
#include "src/storyland/storyland_blood_effects.h"
#include "src/storyland/storyland_screen_droplets.h"
#include "src/re/reVCS/camera/CameraFOV.h"
#include "src/re/reVCS/runtime/Opcode039A.h"
#include "src/storyland/storyland_vehicle_route.h"
#include "src/storyland/storyland_vehicle_road_follow.h"
#include "src/storyland/storyland_road_traffic_controls.h"
#include "src/storyland/storyland_traffic_signals.h"
#include "src/storyland/storyland_debug_road_probes.h"
#include "src/storyland/storyland_vehicle_lamp_clock.h"
#include "src/re/reVCS/runtime/RetailQuirks.h"
#include "src/re/reVCS/vehicles/VehicleSteering.h"
#include "src/re/reVCS/vehicles/VehicleIntercept.h"
#include "src/re/reVCS/vehicles/Helicopter.h"
#include "src/re/reVCS/vehicles/ScriptedHelicopterRotor.h"
#include "src/re/reVCS/vehicles/HelicopterCoordinates.h"
#include "src/re/reVCS/vehicles/HovercraftWater.h"
#include "src/re/reVCS/vehicles/VehicleWaterOccupants.h"
#include "src/re/reVCS/vehicles/HelicopterExit.h"
#include "src/re/reVCS/vehicles/HelicopterEntryHeight.h"
#include "src/re/reVCS/runtime/Pad.h"
#include "src/re/reVCS/vehicles/TaxiBoost.h"
#include "src/re/reVCS/vehicles/JetskiKnockoff.h"
#include "src/re/reVCS/vehicles/JetskiPlacement.h"
#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_service_vehicle.h"
#include "src/re/reVCS/services/ViceCrew.h"
#include "src/storyland/storyland_police_crew.h"
#include "src/re/reVCS/peds/WaitState.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_ambient_routines.h"
#include "src/storyland/storyland_infected_behavior.h"
#include "src/storyland/storyland_extended_sprint_jump.h"
#include "src/re/reVCS/vehicles/VehicleContactTimers.h"
#include "src/re/reVCS/vehicles/TrafficSupport.h"
#include "src/re/reVCS/vehicles/VehicleExhaust.h"
#include "src/storyland/storyland_retail_ground_effects.h"
#include "src/storyland/storyland_weather_wet_roads.h"
#include "src/storyland/storyland_swimming_runtime.h"
#include "src/storyland/storyland_ped_water_motion.h"
#include "src/storyland/storyland_character_sound_events.h"
#include "src/re/reVCS/runtime/SeekRadius.h"
#include "src/storyland/storyland_play_test_script.h"
#include "src/storyland/storyland_time.h"
#include "src/storyland/storyland_mission_marker_priority.h"
#include "src/storyland/storyland_mission_gps.h"
#include "src/re/reVCS/services/MilitaryPopulation.h"
#include "src/re/reVCS/services/ArmyTolerance.h"
#include "src/storyland/storyland_gang_response.h"
#include "src/storyland/storyland_weapon_animation_policy.h"
#include "src/storyland/storyland_play_test_weapons.h"
#include "src/storyland/storyland_vehicle_suspension.h"
#include "src/storyland/storyland_vehicle_passive_controls.h"
#include "src/storyland/storyland_bike_dynamics.h"
#include "src/storyland/storyland_vehicle_ground_support.h"
#include "src/storyland/storyland_vehicle_occupants.h"
#include "src/storyland/storyland_vehicle_forklift.h"
#include "src/storyland/storyland_vehicle_entry.h"
#include "src/storyland/storyland_vehicle_entry_audio_events.h"
#include "src/storyland/storyland_carjack_impact_audio.h"
#include "src/re/reLCS2/peds/Population.h"
#include "src/storyland/storyland_population.h"
#include "src/storyland/storyland_population_variation.h"
#include "src/storyland/storyland_ped_navigation.h"
#include "src/storyland/storyland_pedestrian_route.h"
#include "src/storyland/storyland_population_lifecycle.h"
#include "src/re/reVCS/services/EmergencyMedic.h"
#include "src/re/reVCS/services/ServiceCrew.h"
#include "src/re/reVCS/services/FirefighterResponse.h"
#include "src/re/reVCS/services/FiretruckHandoff.h"
#include "src/re/reVCS/services/AmbulanceHandoff.h"
#include "src/storyland/storyland_water_cannon_math.h"
#include "src/re/reVCS/runtime/AmbientSelection.h"
#include "src/re/reLCS2/vehicles/VehicleAccess.h"
#include "src/re/reLCS2/vehicles/QuickJack.h"
#include "src/re/reLCS2/vehicles/CarjackReaction.h"
#include "src/re/reLCS2/vehicles/VehicleDamage.h"
#include "src/re/reLCS2/vehicles/Boat.h"
#include "src/re/reVCS/vehicles/BoatWater.h"
#include "src/re/reVCS/vehicles/BoatPropulsion.h"
#include "src/re/reVCS/vehicles/BoatEntry.h"
#include "src/re/reVCS/world/WaterDepth.h"
#include "src/re/reVCS/peds/PedDamageContact.h"
#include "src/re/reVCS/peds/PedMotionRuntime.h"
#include "src/storyland/storyland_script_object.h"
#include "src/storyland/storyland_script_vehicle_capacity.h"
#include "src/storyland/storyland_vehicle_systems.h"
#include "src/storyland/storyland_vehicle_destruction.h"
#include "src/storyland/storyland_pickups.h"
#include "src/storyland/storyland_service_population.h"
#include "src/storyland/storyland_vehicle_victim_recovery.h"
#include "src/storyland/storyland_vehicle_bailout.h"
#include "src/storyland/storyland_vehicle_population.h"
#include "src/storyland/storyland_traffic_population.h"
#include "src/storyland/storyland_police.h"
#include "src/re/reLCS2/peds/PoliceResponse.h"
#include "src/re/reVCS/services/PoliceResponse.h"
#include "src/storyland/storyland_falling_safety.h"
#include "src/storyland/storyland_sa_crouch_motion.h"
#include "src/storyland/storyland_native_body.h"
#include "src/storyland/storyland_pumpkin_player_contact.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <cfloat>

static constexpr int32_t StorylandVcsPoliceHelicopterHandle = -261;
static constexpr int32_t StorylandVcsAmbientHelicopterHandle = -1000261;

void storylandResetPlayerSprint(StorylandPlayTestRuntime& runtime) {
    runtime.playerSprint = {};
    runtime.playerAnimationMoveDelta={};
    runtime.playerAnimationMoveDeltaValid=false;
    runtime.playerSprintActive = false;
    runtime.playerSprintBlend = 0;
    runtime.playerSprintFading = false;
    runtime.playerMoveBlend = 0;
    runtime.playerStopVariant = -1;
    runtime.playerStopTime = 0;
}

bool storylandGangPlayerProtected(const StorylandPlayTestRuntime& runtime,int32_t pedestrianType) {
    if(!runtime.crime.vcs)return false;
    if(runtime.missionEnvironment) {
        const auto flags=runtime.missionEnvironment->characterFlags.find(0);
        if(flags!=runtime.missionEnvironment->characterFlags.end())
            return storylandNativeGangProtectsPlayer(pedestrianType,flags->second);
    }
    return pedestrianType==7+StorylandFortBaxterRetailResponse::GangId &&
        StorylandFortBaxterRetailResponse::uniformProtects(runtime.fortBaxterHeat,
            runtime.armyFatigues,runtime.fortBaxterAlarm,runtime.fortBaxterScriptStateObserved);
}

static bool storylandIsAdditionalFortBaxterPatrol(const StorylandRuntimePed& pedestrian) {
    // Only the additional Play Test spawner assigns a patrol anchor.
    const auto& anchor=pedestrian.militaryPatrolAnchor;
    return pedestrian.fortBaxterSoldier&&(anchor.x!=0||anchor.y!=0||anchor.z!=0);
}

static bool storylandIsLivingArmyPedestrian(const StorylandRuntimePed& pedestrian,bool vcs) {
    const auto& stats=pedestrian.zombie.active?pedestrian.zombie.originalStats:pedestrian.stats;
    return pedestrian.health>0&&(pedestrian.fortBaxterSoldier||
        pedestrian.serviceRole==StorylandServiceRole::Army||(vcs&&stats.valid&&stats.pedType==10));
}

void storylandUpdateMilitaryResponse(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld* world,
    const StorylandNativePoint& player) {
    if(!runtime.crime.vcs)return;
    bool insideScriptZone=false;
    if(world)for(const auto& zone:world->zones.information) {
        if((zone.name=="ARMYBAS"||zone.name=="AIRPORT")&&zone.contains(player)) {
            insideScriptZone=true;
            break;
        }
    }
    StorylandFortBaxterRetailResponse::tick(runtime.elapsed,runtime.fortBaxterHeat,
        runtime.fortBaxterLastUpdate,runtime.fortBaxterPendingDeaths,insideScriptZone,
        StorylandFortBaxterRetailResponse::inHostilityRectangle(player.x,player.y),
        runtime.fortBaxterWasInScriptZone);
    if(runtime.missionEnvironment) {
        const auto& mission=*runtime.missionEnvironment;
        runtime.armyFatigues=mission.playerOutfit=="PLR"||mission.playerOutfit=="plr";
        const auto flags=mission.characterFlags.find(0);
        runtime.fortBaxterScriptStateObserved=flags!=mission.characterFlags.end();
        runtime.militaryScriptControlled=runtime.fortBaxterScriptStateObserved;
        runtime.militaryScriptHostile=runtime.militaryScriptControlled &&
            StorylandFortBaxterRetailResponse::hostileFromRetailScript(
                mission.gangs[StorylandFortBaxterRetailResponse::GangId].attackWithPolice,flags->second);
    } else {
        runtime.fortBaxterScriptStateObserved=false;
        runtime.militaryScriptControlled=false;
        runtime.militaryScriptHostile=false;
    }
    runtime.fortBaxterAlarm=runtime.fortBaxterScriptStateObserved?runtime.militaryScriptHostile:
        StorylandFortBaxterRetailResponse::alarmFromMissionHeat(runtime.fortBaxterHeat);
    for(auto& pedestrian:runtime.pedestrians) {
        if(pedestrian.scriptHandle>=0||pedestrian.health<=0||pedestrian.zombie.active)continue;
        const bool protectedPlayer=storylandGangPlayerProtected(runtime,pedestrian.stats.pedType);
        if(protectedPlayer) {
            pedestrian.hostile=false;
            pedestrian.personallyProvoked=false;
            pedestrian.playOptionHostile=false;
            pedestrian.melee={};
            pedestrian.ranged={};
            pedestrian.fireFlash=0;
            if(pedestrian.state==StorylandPedState::Combat)pedestrian.state=StorylandPedState::Walk;
        } else if(pedestrian.fortBaxterSoldier) {
            pedestrian.hostile=runtime.fortBaxterAlarm||!runtime.armyFatigues||
                runtime.militaryScriptHostile;
            if(pedestrian.hostile)pedestrian.state=StorylandPedState::Combat;
            else if(pedestrian.state==StorylandPedState::Combat)pedestrian.state=StorylandPedState::Walk;
        }
    }
}

static bool storylandReadStoppedVehicleSlot(const StorylandPlayTestRuntime& runtime,
    int32_t slot,bool& stopped) {
    stopped=false;
    if(!runtime.missionEnvironment||slot<0||size_t(slot)>=runtime.vehicles.size())return false;
    const auto& travel=runtime.vehicles[size_t(slot)].scriptTravel;
    if(!travel.measured)return false;
    stopped=storylandLcsVehicleStopped(travel.distance,runtime.missionEnvironment->nativeScriptTimeStep);
    return true;
}

static bool storylandReadStoppedMissionVehicle(const StorylandPlayTestRuntime& runtime,
    int32_t handle,bool& stopped) {
    stopped=false;
    if(!runtime.missionEnvironment)return false;
    const auto& vehicles=runtime.missionEnvironment->missionVehicles;
    const auto found=vehicles.find(handle);
    if(found==vehicles.end()||found->second.deleted)return false;
    const int32_t slot=found->second.spawnedSlot;
    if(slot<0||size_t(slot)>=runtime.vehicles.size()||
        runtime.vehicles[size_t(slot)].scriptHandle!=handle)return false;
    return storylandReadStoppedVehicleSlot(runtime,slot,stopped);
}

static bool storylandReadStoppedCharacter(const StorylandPlayTestRuntime& runtime,
    int32_t handle,bool& stopped) {
    stopped=false;
    if(!runtime.missionEnvironment)return false;
    const auto& world=*runtime.missionEnvironment;
    StorylandLcsStoppedPedState state;
    if(handle==0) {
        if(runtime.occupiedVehicle>=0)
            return storylandReadStoppedVehicleSlot(runtime,runtime.occupiedVehicle,stopped);
        state.movementState=runtime.playerSprint.movementState;
        state.airborne=!runtime.grounded;
        state.landing=runtime.landingTime>0;
        state.standing=runtime.grounded;
        state.animationMoveDelta=runtime.playerAnimationMoveDelta;
        state.runStop=runtime.playerStopVariant>=0;
        state.jumpLaunch=runtime.jumpLaunching;
        state.jumpGlide=!runtime.grounded&&runtime.airborneTime>0;
        if(!storylandLcsPlayerStopped(state))return true;
        const int32_t playerHandle=runtime.crime.vcs?0:1;
        if(!runtime.playerAnimationMoveDeltaValid||runtime.health<=0||runtime.playerWater.active||
            runtime.vehicleAction!=StorylandVehicleAction::None||runtime.playerReaction.active()||
            runtime.playerMelee.active||storylandPlayerBulletReactionActive(runtime)||
            runtime.extendedMovement.busy()||world.cutscene.playing||world.playerAttachedVehicle>=0||
            world.activeVcsCharacterAttachment(playerHandle)||
            world.scriptedCharacterAnimations.count(playerHandle)||
            world.pedAnimationRequests.count(playerHandle))return false;
        stopped=true;
        return true;
    }
    const auto found=world.missionCharacters.find(handle);
    if(found==world.missionCharacters.end())return false;
    const auto& character=found->second;
    if(character.vehicle>=0&&!character.attached)
        return storylandReadStoppedMissionVehicle(runtime,character.vehicle,stopped);
    state.movementState=character.movementState;
    if(state.movementState!=0&&state.movementState!=1)return true;
    const auto physical=runtime.missionCombat.find(handle);
    if(physical==runtime.missionCombat.end())return false;
    const auto& combat=physical->second;
    state.airborne=combat.airborneTime>0;
    state.landing=combat.landingTime>0;
    if(state.airborne||state.landing)return true;
    // Ordinary LCS mission peds do not yet publish native standing/root state.
    if(!combat.gravityPositionValid||!character.alive||character.health<=0||character.attached||character.animationId>=0||
        world.scriptedCharacterAnimations.count(handle)||world.pedAnimationRequests.count(handle)||
        storylandMissionBulletReactionActive(runtime,handle)||combat.melee.active||combat.water.active||
        world.cutscene.playing)return false;
    state.standing=combat.grounded;
    stopped=storylandLcsPedStopped(state);
    return true;
}

void storylandBindAmbientCharacterCallbacks(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& pedestrians) {
    if (!runtime.missionEnvironment) return;
    auto& world = *runtime.missionEnvironment;
    world.nativeVehicleStopped=[&runtime](int32_t handle,bool& stopped) {
        return storylandReadStoppedMissionVehicle(runtime,handle,stopped);
    };
    world.nativeCharacterStopped=[&runtime](int32_t handle,bool& stopped) {
        return storylandReadStoppedCharacter(runtime,handle,stopped);
    };
    const auto charactersInArea = [&runtime, &pedestrians](const std::array<float,6>& bounds, bool includeDead) {
        std::vector<StorylandMissionEnvironment::AmbientCharacter> result;
        for (size_t count = std::min(pedestrians.size(), runtime.pedestrians.size()); count > 0; --count) {
            const size_t slot = count - 1;
            const auto& ped = runtime.pedestrians[slot];
            const auto& stats=ped.zombie.active?ped.zombie.originalStats:ped.stats;
            const auto& point = pedestrians[slot].position;
            if (ped.scriptHandle >= 0 || ped.serviceVehicleIdentity || (!includeDead && ped.health <= 0) || !ped.stats.valid ||
                point.x < bounds[0] || point.x > bounds[3] ||
                point.y < bounds[1] || point.y > bounds[4] ||
                point.z < bounds[2] || point.z > bounds[5]) continue;
            result.push_back({int32_t(slot), int32_t(stats.modelId), stats.pedType,
                {point.x, point.y, point.z}, ped.health, !ped.serviceVehicleIdentity, true});
        }
        return result;
    };
    world.ambientCharactersInArea = [charactersInArea](const std::array<float,6>& bounds) {
        return charactersInArea(bounds, false);
    };
    world.allAmbientCharactersInArea = [charactersInArea](const std::array<float,6>& bounds) {
        return charactersInArea(bounds, true);
    };
    world.nativePlayerState = [&runtime]() -> int32_t {
        return runtime.wastedActive ? 1 : runtime.busted ? 2 : 0;
    };
    world.acquireAmbientCharacters = [&runtime, &pedestrians](const std::vector<int32_t>& slots,
        bool missionOwned, std::vector<int32_t>& handles) {
        auto& live = *runtime.missionEnvironment;
        if (slots.size() > 128 || live.missionCharacters.size() + slots.size() > 128 ||
            live.nextMissionCharacterHandle < 1 ||
            uint64_t(live.nextMissionCharacterHandle) + slots.size() > uint64_t(INT32_MAX)) return false;
        for (size_t index = 0; index < slots.size(); ++index)
            if (live.missionCharacters.count(live.nextMissionCharacterHandle + int32_t(index))) return false;
        std::set<int32_t> distinct;
        for (int32_t slot : slots) {
            if (slot < 0 || size_t(slot) >= runtime.pedestrians.size() ||
                size_t(slot) >= pedestrians.size() || !distinct.insert(slot).second) return false;
            const auto& ped = runtime.pedestrians[size_t(slot)];
            if (ped.scriptHandle >= 0 || !ped.stats.valid) return false;
        }
        std::vector<int32_t> acquired;
        acquired.reserve(slots.size());
        for (int32_t slot : slots) {
            auto& ambient = runtime.pedestrians[size_t(slot)];
            storylandRestoreZombiePedestrian(ambient);
            storylandClearHalloweenDefense(ambient);
            ambient.halloweenPopulationSpawn=false;
            ambient.halloweenBaxterCivilian=false;
            ambient.halloweenViolenceUntil=0;
            const auto& actor = pedestrians[size_t(slot)];
            StorylandMissionEnvironment::Character ped;
            if(!ambient.speechIdentity)ambient.speechIdentity=storylandNewCharacterSpeechIdentity();
            ped.speechIdentity=ambient.speechIdentity;
            ped.canBeShotInVehicle=true;
            ped.pedStats=ambient.stats;
            ped.model = int32_t(ambient.stats.modelId);
            ped.type = ambient.stats.pedType;
            ped.pedStat = ambient.stats.statIndex;
            ped.animationGroup = ambient.stats.animationGroup;
            ped.x = actor.position.x; ped.y = actor.position.y; ped.z = actor.position.z;
            ped.heading = actor.yaw - 90.0f;
            ped.health = ambient.health; ped.armour = ambient.armour;
            ped.alive = ambient.health > 0;
            ped.persistent = missionOwned; ped.creationSource = missionOwned ? 2 : 1;
            ped.provokedByPlayer = ambient.playerDamaged &&
                !storylandGangPlayerProtected(runtime,ped.type);
            ped.playerKillCounted = ambient.playerKillCounted;
            if(runtime.crime.vcs) {
                ped.nativePedRandomSeed=uint8_t(live.nextNativeRandom());
                ped.nativePedRandomSeedInitialized=true;
            }
            const uint16_t draw = uint16_t(live.nextNativeRandom()) % 25;
            ped.walletMoney = draw == 23 ? 400 : draw; ped.walletInitialized = true;
            ped.speechProfile = live.nativePedSpeechProfile ? live.nativePedSpeechProfile(ped.model) : -1;
            const auto threats = live.pedTypeThreats.find(ped.type);
            if (threats != live.pedTypeThreats.end()) ped.fearFlags = threats->second;
            if (ambient.weapon < runtime.weapons.size()) {
                const auto& weapon = runtime.weapons[ambient.weapon];
                ped.currentWeapon = std::max(0, weapon.nativeId);
                ped.weapons[ped.currentWeapon] = {weapon.slot, weapon.modelId, ambient.ammunition, true};
            }
            const int32_t handle = live.nextMissionCharacterHandle++;
            live.missionCharacters.emplace(handle, std::move(ped));
            if (!runtime.crime.vcs) {
                const auto& promoted = live.missionCharacters.at(handle);
                live.characterCurrentWeapons[handle] = promoted.currentWeapon;
                for (const auto& entry : promoted.weapons) {
                    const auto& weapon = entry.second;
                    live.characterWeapons[handle][entry.first] =
                        {weapon.slot, weapon.model, weapon.ammunition, weapon.owned};
                }
            }
            auto& combat = runtime.missionCombat[handle];
            combat.weapon = ambient.weapon; combat.nativeWeapon = live.missionCharacters.at(handle).currentWeapon;
            combat.magazine = ambient.magazine; combat.cooldown = ambient.weaponCooldown;
            combat.reloading = ambient.reloading; combat.shotSerial = ambient.shotSerial;
            combat.melee = ambient.melee; combat.water = ambient.water;
            ambient.scriptHandle = handle;
            // The promoted actor has one simulation owner. The dormant pool
            // record cannot collide, fire, render a duplicate, or be recycled.
            ambient.health = 0; ambient.state = StorylandPedState::Dead; ambient.deathTime = 15;
            ambient.hostile = false; ambient.melee = {}; ambient.water = {};
            if (runtime.targetedPed == slot) runtime.targetedPed = -1;
            acquired.push_back(handle);
        }
        handles = std::move(acquired);
        return true;
    };
    world.acquireAmbientVehiclePassenger=[&runtime,&pedestrians](int32_t vehicleHandle,int32_t seat)->int32_t {
        if(seat<0||!runtime.missionEnvironment)return -1;
        auto& live=*runtime.missionEnvironment;
        const auto car=live.missionVehicles.find(vehicleHandle);
        if(car==live.missionVehicles.end()||car->second.deleted||car->second.spawnedSlot<0)return -1;
        const size_t vehicleSlot=size_t(car->second.spawnedSlot);
        if(vehicleSlot>=runtime.vehicles.size())return -1;
        const auto& vehicle=runtime.vehicles[vehicleSlot];
        if(vehicle.scriptHandle!=vehicleHandle||!vehicle.serviceCrewIdentity)return -1;
        for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
            auto& ped=runtime.pedestrians[index];
            if(ped.serviceVehicleIdentity!=vehicle.serviceCrewIdentity||int(ped.servicePassengerSeat)!=seat||ped.scriptHandle>=0)continue;
            std::vector<int32_t> handles;
            if(!live.acquireAmbientCharacters||!live.acquireAmbientCharacters({int32_t(index)},false,handles)||handles.size()!=1)return -2;
            auto& character=live.missionCharacters.at(handles[0]);
            character.vehicle=vehicleHandle;character.passengerSeat=seat;character.attached=false;
            character.canBeShotInVehicle=true;
            ped.serviceVehicleIdentity=0;
            return handles[0];
        }
        return -1;
    };
    world.ambientVehiclePassengerPresent=[&runtime,&pedestrians](int32_t handle,int32_t seat) {
        if(seat<0||!runtime.missionEnvironment)return false;
        const auto found=runtime.missionEnvironment->missionVehicles.find(handle);
        if(found==runtime.missionEnvironment->missionVehicles.end()||found->second.deleted||found->second.spawnedSlot<0)return false;
        const size_t slot=size_t(found->second.spawnedSlot);
        if(slot>=runtime.vehicles.size()||runtime.vehicles[slot].scriptHandle!=handle)return false;
        const auto identity=runtime.vehicles[slot].serviceCrewIdentity;
        if(!identity)return false;
        for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
            const auto& ped=runtime.pedestrians[index];
            if(ped.serviceVehicleIdentity==identity&&int(ped.servicePassengerSeat)==seat&&ped.scriptHandle<0)return true;
        }
        return false;
    };
    world.characterInWater = [&runtime](int32_t handle) {
        if(handle==0)return runtime.playerWater.active;
        if(!runtime.missionEnvironment||!runtime.missionEnvironment->missionCharacters.count(handle))return false;
        const auto found=runtime.missionCombat.find(handle);
        return found!=runtime.missionCombat.end()&&found->second.water.active;
    };
    world.characterDrowning = [&runtime](int32_t handle) {
        if (handle == 0) return runtime.playerWater.drowning;
        const auto found = runtime.missionCombat.find(handle);
        return found != runtime.missionCombat.end() && found->second.water.drowning;
    };
    world.characterFighting = [&runtime](int32_t handle) {
        if (handle == 0) return runtime.playerMelee.active;
        const auto found = runtime.missionCombat.find(handle);
        return found != runtime.missionCombat.end() && found->second.melee.active;
    };
    world.characterInControl = [&runtime](int32_t handle) {
        if (!runtime.missionEnvironment) return false;
        const auto& world = *runtime.missionEnvironment;
        if (handle == 0) {
            // Native IsPedInControl tests ped state, airborne/landing flags and
            // health. SET_PLAYER_CONTROL and position freezing are independent.
            const bool supported = runtime.playerWater.active?
                runtime.crime.vcs&&!runtime.playerWater.drowning:runtime.grounded;
            return runtime.health > 0 && world.health > 0 && !runtime.wastedActive &&
                !runtime.busted && runtime.occupiedVehicle < 0 && !world.inVehicle &&
                runtime.vehicleAction == StorylandVehicleAction::None &&
                !runtime.vehicleExitPose.active && !runtime.playerJetSkiFallActive &&
                !runtime.playerBulletReaction.knockdown &&
                runtime.playerReaction.action != StorylandPlayerReaction::EvadeDive &&
                supported && !runtime.jumpLaunching && runtime.landingTime <= 0;
        }
        const auto found = world.missionCharacters.find(handle);
        if (found == world.missionCharacters.end()) return false;
        const auto& character = found->second;
        if (!character.alive || !(character.health > 0) || character.vehicle >= 0 ||
            world.vcsPedFalls.count(handle)) return false;
        const auto vehicleTask = world.characterVehicleTasks.find(handle);
        if (vehicleTask != world.characterVehicleTasks.end() && vehicleTask->second.animating) return false;
        if (character.behavior.diveDeadline && character.animationId == 146) return false;
        const auto physical = runtime.missionCombat.find(handle);
        if (physical != runtime.missionCombat.end()) {
            const auto& state = physical->second;
            if (storylandMissionBulletReactionActive(runtime,handle)) return false;
            if (state.gravityPositionValid && (!state.grounded || state.landingTime > 0)) return false;
        }
        return true;
    };
    world.playerEvasiveDive = [&runtime](int32_t vehicle, std::string& error) {
        return storylandRequestScriptedPlayerEvasiveDive(runtime, vehicle, error);
    };
    world.characterShooting = [&runtime](int32_t handle) {
        if (handle == 0) return runtime.elapsed >= runtime.playerLastShotTime &&
            runtime.elapsed - runtime.playerLastShotTime <= .1f;
        const auto& world = *runtime.missionEnvironment;
        const auto found = world.missionCharacters.find(handle);
        return found != world.missionCharacters.end() && found->second.hasShot &&
            world.gameMilliseconds - found->second.shotAt <= 100;
    };
    world.explodeCharacterHead = [&runtime](int32_t handle) {
        return storylandExplodeMissionCharacterHead(runtime, handle);
    };
    world.countReturnableWeapons = [&runtime]() { return storylandCountReturnableWeapons(runtime); };
    world.returnPlayerWeapons = [&runtime]() { return storylandReturnPlayerWeapons(runtime); };
}

bool storylandScriptLineOfSightHit(const StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world, const std::vector<StorylandNativeTrafficActor>& cars,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    const StorylandNativePoint& start, const StorylandNativePoint& end, uint32_t mask,
    int32_t ignoredCharacter) {
    const auto insideWorld = [](const StorylandNativePoint& point) {
        return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z) &&
            point.x > -2400 && point.x < 1600 && point.y > -2000 && point.y < 2000;
    };
    // ProcessLineOfSight(0x190950) rejects either endpoint outside the world.
    if (!insideWorld(start) || !insideWorld(end)) {
        return false;
    }
    if ((mask & 17u) && storylandTraceNativeSegmentCategories(world, start, end,
        (mask & 1u) != 0, (mask & 16u) != 0) < 1) {
        return true;
    }
    const auto hits = [&](const StorylandNativeCollisionModel& model,
        const std::array<float, 16>& matrix) {
        float fraction = 1;
        StorylandNativePoint normal;
        return storylandTraceCollisionModel(model, matrix, start, end, fraction, normal);
    };
    if (mask & 2u) {
        for (size_t index = 0; index < runtime.vehicles.size() && index < cars.size(); ++index) {
            const auto& vehicle = runtime.vehicles[index];
            if (!vehicle.collisionEnabled || !vehicle.nativeDefinition.collision) {
                continue;
            }
            const auto& actor = cars[index];
            const auto matrix = index < runtime.vehicleWorldMatrices.size() ? runtime.vehicleWorldMatrices[index] :
                storylandScriptObjectMatrix(actor.position.x, actor.position.y, actor.position.z,
                    vehicle.bodyPitch + vehicle.roadPitch, vehicle.bodyRoll - vehicle.roadRoll, actor.yaw - 90);
            if (hits(*vehicle.nativeDefinition.collision, matrix)) {
                return true;
            }
        }
    }
    const auto pedHit = [&](int32_t model, const StorylandNativePoint& point, float heading) {
        const auto found = world.collisionModels.find(uint32_t(model));
        const auto matrix = storylandScriptObjectMatrix(point.x, point.y, point.z, 0, 0, heading);
        if (found != world.collisionModels.end()) {
            return hits(found->second, matrix);
        }
        // The host's on-foot collision body is the same capsule-sized box
        // used by movement and object contacts when no ped COL is resident.
        StorylandNativeCollisionModel body;
        body.minimum = {-.35f, -.35f, 0};
        body.maximum = {.35f, .35f, 1.8f};
        body.boxes.push_back({body.minimum, body.maximum, 0, 0});
        return hits(body, matrix);
    };
    if (mask & 4u) {
        if (ignoredCharacter!=0&&runtime.occupiedVehicle < 0 && pedHit(-1, runtime.playerPosition, 0)) {
            return true;
        }
        for (size_t index = 0; index < pedestrians.size() && index < runtime.pedestrians.size(); ++index) {
            const auto& actor = pedestrians[index];
            const auto& pedestrian = runtime.pedestrians[index];
            if (pedestrian.scriptHandle >= 0 || pedestrian.renderAlpha==0) {
                continue;
            }
            if (pedHit(-1, actor.position, actor.yaw - 90)) {
                return true;
            }
        }
    }
    if (!runtime.missionEnvironment) {
        return false;
    }
    const auto& mission = *runtime.missionEnvironment;
    if (mask & 2u) {
        for (const auto& entry : mission.missionVehicles) {
            const auto& vehicle = entry.second;
            if (vehicle.deleted || !vehicle.collisionEnabled || vehicle.spawnedSlot >= 0) {
                continue;
            }
            const auto model = world.collisionModels.find(uint32_t(vehicle.model));
            if (model != world.collisionModels.end() && hits(model->second,
                storylandScriptObjectMatrix(vehicle.x, vehicle.y, vehicle.z, 0, 0, vehicle.heading))) {
                return true;
            }
        }
    }
    if (mask & 4u) {
        for (const auto& entry : mission.missionCharacters) {
            const auto& pedestrian = entry.second;
            if (entry.first!=ignoredCharacter&&pedestrian.vehicle < 0 && pedHit(pedestrian.model,
                {pedestrian.x, pedestrian.y, pedestrian.z}, pedestrian.heading)) {
                return true;
            }
        }
    }
    if (mask & 8u) {
        for (const auto& object : mission.objects) {
            float fraction = 1;
            StorylandNativePoint normal;
            if (storylandTraceScriptObject(world, object, start, end, fraction, normal)) {
                return true;
            }
        }
    }
    return false;
}

bool storylandPhotographLineClear(const StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const std::vector<StorylandNativeTrafficActor>& cars,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,int32_t character,
    const StorylandNativePoint& start,const StorylandNativePoint& end) {
    if(!runtime.missionEnvironment)return false;
    const auto found=runtime.missionEnvironment->missionCharacters.find(character);
    if(found==runtime.missionEnvironment->missionCharacters.end())return false;
    const auto& target=found->second;
    auto matrix=storylandScriptObjectMatrix(target.x,target.y,target.z,0,0,target.heading);
    StorylandNativeCollisionModel fallback;
    fallback.minimum={-.35f,-.35f,0};fallback.maximum={.35f,.35f,1.8f};
    fallback.boxes.push_back({fallback.minimum,fallback.maximum,0,0});
    const auto native=world.collisionModels.find(uint32_t(target.model));
    if(world.paths.vcs&&native!=world.collisionModels.end()) {
        const auto& frame=runtime.missionEnvironment->characterWorldMatrix;
        if(!frame||!frame(character,matrix)||
            !std::all_of(matrix.begin(),matrix.end(),[](float value){return std::isfinite(value);}))return false;
    }
    float fraction=1;StorylandNativePoint normal;
    storylandTraceCollisionModel(native==world.collisionModels.end()?fallback:native->second,
        matrix,start,end,fraction,normal);
    // Native accepts the target itself as the nearest hit. Test all other
    // categories only up to its front surface, preserving nearer occluders.
    fraction=std::max(0.0f,fraction-.00001f);
    const StorylandNativePoint limit{start.x+(end.x-start.x)*fraction,
        start.y+(end.y-start.y)*fraction,start.z+(end.z-start.z)*fraction};
    return !storylandScriptLineOfSightHit(runtime,world,cars,pedestrians,start,limit,31,character);
}

bool storylandPhotographVehicleLineClear(const StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const std::vector<StorylandNativeTrafficActor>& cars,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,int32_t vehicle,
    const StorylandNativePoint& start,const StorylandNativePoint& end) {
    if(!runtime.missionEnvironment)return false;
    const auto& mission=*runtime.missionEnvironment;
    const auto found=mission.missionVehicles.find(vehicle);
    if(found==mission.missionVehicles.end()||found->second.deleted||!mission.vehicleWorldMatrix)return false;
    std::array<float,16> matrix{};
    if(!mission.vehicleWorldMatrix(vehicle,matrix)||
        !std::all_of(matrix.begin(),matrix.end(),[](float value){return std::isfinite(value);}))return false;
    const auto collision=world.collisionModels.find(uint32_t(found->second.model));
    if(collision==world.collisionModels.end())return false;
    float fraction=1;
    if(found->second.collisionEnabled) {
        StorylandNativePoint normal;
        storylandTraceCollisionModel(collision->second,matrix,start,end,fraction,normal);
        // Only a colliding photographed subject can be the nearest hit.
        fraction=std::max(0.0f,fraction-.00001f);
    }
    const StorylandNativePoint limit{start.x+(end.x-start.x)*fraction,
        start.y+(end.y-start.y)*fraction,start.z+(end.z-start.z)*fraction};
    return !storylandScriptLineOfSightHit(runtime,world,cars,pedestrians,start,limit,31);
}

float storylandVehicleTyreGrip(const StorylandRuntimeVehicle& vehicle) {
    const size_t count = vehicle.nativeDefinition.twoWheels() ? 2 : 4;
    float grip = 0;
    for (size_t wheel = 0; wheel < count; ++wheel) {
        grip += StorylandVehicleTyres::grip(vehicle.nativeDefinition.vcsModelLayout,
            vehicle.nativeDefinition.twoWheels(),vehicle.tyreStatus[wheel]);
    }
    return grip / float(count);
}

float storylandVehicleCollisionDamage(const StorylandRuntimeVehicle& vehicle,
    float damage, bool occupied) {
    if (!vehicle.canBeDamaged || (vehicle.damageProofs & 8u) || !(damage > 0)) {
        return 0;
    }
    constexpr float radians = 0.0174532925199433f;
    const float up = std::cos((vehicle.bodyRoll - vehicle.roadRoll) * radians) *
        std::cos((vehicle.bodyPitch + vehicle.roadPitch) * radians);
    // 0x136DB0 skips the upside-down guard for the player's current car.
    if (!occupied && vehicle.upsideDownDamageDisabled && up < 0) {
        return 0;
    }
    // 0x13787C..0x137914: strong cars receive one third of normal impact
    // health loss, for both player (1/6 vs 1/2) and ambient (1/12 vs 1/4).
    return vehicle.strong ? damage / 3.0f : damage;
}

void storylandApplyMissionVehicleOverrides(StorylandRuntimeVehicle& vehicle,
    StorylandNativeTrafficActor& actor, StorylandMissionEnvironment& world, int32_t handle) {
    const auto found = world.missionVehicles.find(handle);
    if (found == world.missionVehicles.end()) {
        return;
    }
    auto& scripted = found->second;
    if(scripted.spawnedSlot<0&&!scripted.doorsChangedByScript&&
        vehicle.nativeDefinition.vcsHovercraft()&&(vehicle.nativeDefinition.modelFlags&0x100u)!=0)
        for(size_t door=2;door<scripted.doorDamage.size();++door)scripted.doorDamage[door]=3;
    if (scripted.alarmChangedByScript || scripted.spawnedSlot < 0) {
        vehicle.alarmMilliseconds = scripted.alarmMilliseconds;
        scripted.alarmChangedByScript = false;
    }
    if (scripted.doorsChangedByScript || scripted.spawnedSlot < 0) {
        vehicle.doorDamage = scripted.doorDamage;
        vehicle.bonnetOpenRatio = scripted.doorOpenRatios[0];
        vehicle.bootOpenRatio = scripted.doorOpenRatios[1];
        for (size_t door = 0; door < vehicle.doorOpenRatios.size(); ++door) {
            vehicle.doorOpenRatios[door] = scripted.doorOpenRatios[door + 2];
        }
        vehicle.bootAngularVelocity = scripted.bootAngularVelocity;
        vehicle.visiblyDamaged = vehicle.visiblyDamaged || scripted.visiblyDamaged;
        scripted.doorsChangedByScript = false;
    }
    if (scripted.angularVelocityChangedByScript || scripted.spawnedSlot < 0) {
        vehicle.angularVelocity = scripted.angularVelocity;
        scripted.angularVelocityChangedByScript = false;
    }
    const bool changedMission = vehicle.aiActive != scripted.aiActive ||
        vehicle.aiMission != scripted.aiMission || vehicle.aiMissionStartedAt != scripted.aiMissionStartedAt;
    vehicle.aiActive = scripted.aiActive;
    vehicle.aiMission = scripted.aiMission;
    vehicle.aiMissionStartedAt = scripted.aiMissionStartedAt;
    vehicle.aiTargetVehicle = scripted.aiTargetVehicle;
    if (!vehicle.nativeDefinition.vcsModelLayout) {
        vehicle.explicitComponents = world.lcsExtendedWorld.explicitVehicleComponents.count(handle) != 0;
        vehicle.components = scripted.components;
    }
    vehicle.drivingStyle = scripted.drivingStyle;
    vehicle.avoidLevelTransitions = scripted.avoidLevelTransitions;
    vehicle.fastLane = scripted.fastLane;
    vehicle.lanePolicySet = scripted.lanePolicySet;
    vehicle.convoy = scripted.convoy;
    vehicle.straightLineDistance = scripted.straightLineDistance;
    if (scripted.driver >= 0 || (vehicle.nativeDefinition.vcsModelLayout && !scripted.ambientOrigin))
        vehicle.hasDriver = scripted.driver >= 0 && vehicle.aiActive;
    if (scripted.routeSeedChanged || scripted.spawnedSlot < 0) {
        vehicle.routeSeed = scripted.routeSeed;
        actor.routeSeed = scripted.routeSeed;
        scripted.routeSeedChanged = false;
    }
    if (vehicle.aiActive) {
        vehicle.parked = false;
        if ((!vehicle.nativeDefinition.vcsModelLayout || !scripted.drivingToTarget) && world.pedestrianPaths &&
            vehicle.nativeDefinition.domain == StorylandVehicleDomain::Road &&
            (changedMission || scripted.spawnedSlot < 0 ||
             (vehicle.nativeDefinition.vcsModelLayout && (vehicle.aiMission == 16 || vehicle.aiMission == 18 || vehicle.aiMission == 19) &&
              scripted.autoPilotRoutePending))) {
            if (vehicle.nativeDefinition.vcsModelLayout && (vehicle.aiMission == 16 || vehicle.aiMission == 18 || vehicle.aiMission == 19)) {
                storylandJoinMissionCarWithRoad(*world.pedestrianPaths, actor);
                scripted.autoPilotRoutePending = false;
            } else storylandJoinNativeVehicleRoute(*world.pedestrianPaths, actor, world.zones,
                vehicle.avoidLevelTransitions);
        }
    }
    vehicle.massMultiplier = scripted.massMultiplier;
    vehicle.turnMassMultiplier = scripted.turnMassMultiplier;
    vehicle.heavy = scripted.heavy;
    vehicle.mass = vehicle.nativeDefinition.mass * vehicle.massMultiplier * (scripted.heavy ? 3.0f : 1.0f);
    vehicle.panelDamage = scripted.panelDamage;
    vehicle.lightDamage = scripted.lightDamage;
    vehicle.heliOrientation = scripted.heliOrientation;
    vehicle.heliStabiliser = scripted.heliStabiliser;
    vehicle.heliCrashing = scripted.heliCrashing;
    if (scripted.rotorChangedByScript || scripted.spawnedSlot < 0) {
        vehicle.rotorSpeed = scripted.rotorSpeed;
        scripted.rotorChangedByScript = false;
    }
    if (scripted.primaryColor < 0 && scripted.secondaryColor < 0 &&
        scripted.colorSet < 0 && scripted.scriptColorSet < 0 && vehicle.colorSet >= 0) {
        scripted.primaryColor = vehicle.primaryColor;
        scripted.secondaryColor = vehicle.secondaryColor;
        scripted.colorSet = vehicle.colorSet;
    }
    vehicle.watertight = scripted.watertight;
    vehicle.taxiLight = scripted.taxiLight;
    if(scripted.bikeStandingChangedByScript||scripted.spawnedSlot<0) {
        vehicle.bikeStandingOverride=scripted.bikeStandingOverride;
        scripted.bikeStandingChangedByScript=false;
    }
    vehicle.strong = scripted.strong;
    vehicle.upsideDownDamageDisabled = scripted.upsideDownDamageDisabled;
    vehicle.canBurstTyres = scripted.canBurstTyres;
    vehicle.visiblyDamaged = scripted.visiblyDamaged;
    vehicle.boatAnchored = scripted.boatAnchored;
    vehicle.tractionMultiplier = scripted.tractionMultiplier;
    if(scripted.tyresChangedByScript||scripted.spawnedSlot<0) {
        for(size_t wheel=0;wheel<vehicle.tyreStatus.size();++wheel) {
            const uint8_t bit=uint8_t(1u<<wheel);
            if(scripted.tyreStatus[wheel]==StorylandVehicleTyres::Burst&&
                vehicle.tyreStatus[wheel]==StorylandVehicleTyres::Healthy&&
                scripted.tyresChangedByScript) {
                vehicle.tyres.pendingBursts|=bit;
                vehicle.tyres.pendingForces|=scripted.burstTyreForcesMask&bit;
            } else if(scripted.tyreStatus[wheel]!=StorylandVehicleTyres::Burst) {
                vehicle.tyres.pendingBursts&=uint8_t(~bit);
                vehicle.tyres.pendingForces&=uint8_t(~bit);
            }
        }
        vehicle.tyreStatus=scripted.tyreStatus;
        vehicle.tyres.suspensionInitialized=vehicle.tyres.lateralInitialized=false;
        vehicle.nativeRest={};
        scripted.tyresChangedByScript=false;
        scripted.burstTyreForcesMask=0;
    }
    vehicle.traction = std::max(0.0f, vehicle.nativeDefinition.traction * vehicle.tractionMultiplier) *
        storylandVehicleTyreGrip(vehicle);
    vehicle.colorSet = scripted.colorSet;
    vehicle.scriptColorSet = scripted.scriptColorSet;
    vehicle.visible = scripted.visible;
    vehicle.clumpVisible = scripted.clumpVisible;
    if (scripted.rotationChangedByScript || scripted.spawnedSlot < 0) {
        vehicle.bodyRoll = scripted.rotation[0] + vehicle.roadRoll;
        vehicle.bodyPitch = scripted.rotation[1] - vehicle.roadPitch;
        actor.yaw = scripted.heading + 90.0f;
        scripted.rotationChangedByScript = false;
    }
    if (vehicle.boatAnchored&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Water) {
        vehicle.speed = 0;
        vehicle.lateralSpeed = 0;
        vehicle.throttle = 0;
    }
}

void storylandCaptureMissionVehicleOverrides(const StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor, StorylandMissionEnvironment& world, int32_t handle) {
    const auto found = world.missionVehicles.find(handle);
    if (found == world.missionVehicles.end()) {
        return;
    }
    auto& scripted = found->second;
    if(!scripted.bikeStandingChangedByScript)
        scripted.bikeStandingOverride=vehicle.bikeStandingOverride;
    if (!scripted.alarmChangedByScript) scripted.alarmMilliseconds = vehicle.alarmMilliseconds;
    if (!scripted.doorsChangedByScript) {
        scripted.doorDamage = vehicle.doorDamage;
        scripted.doorOpenRatios[0] = vehicle.bonnetOpenRatio;
        scripted.doorOpenRatios[1] = vehicle.bootOpenRatio;
        for (size_t door = 0; door < vehicle.doorOpenRatios.size(); ++door) {
            scripted.doorOpenRatios[door + 2] = vehicle.doorOpenRatios[door];
        }
        scripted.bootAngularVelocity = vehicle.bootAngularVelocity;
    }
    if (!scripted.angularVelocityChangedByScript) scripted.angularVelocity = vehicle.angularVelocity;
    if (!scripted.rotorChangedByScript) scripted.rotorSpeed = vehicle.rotorSpeed;
    scripted.visiblyDamaged = scripted.visiblyDamaged || vehicle.visiblyDamaged;
    scripted.primaryColor = vehicle.primaryColor;
    scripted.secondaryColor = vehicle.secondaryColor;
    scripted.colorSet = vehicle.colorSet;
    scripted.scriptColorSet = vehicle.scriptColorSet;
    scripted.clumpVisible = vehicle.clumpVisible;
    if(!scripted.tyresChangedByScript)scripted.tyreStatus=vehicle.tyreStatus;
    if (!scripted.rotationChangedByScript) {
        scripted.rotation = {vehicle.bodyRoll - vehicle.roadRoll,
            vehicle.bodyPitch + vehicle.roadPitch, actor.yaw - 90.0f};
    }
}

namespace {
StorylandVehicleAccessState vehicleAccessState(const StorylandRuntimeVehicle& vehicle);
std::array<float,3> vehicleCenterOfMass(const StorylandRuntimeVehicle& vehicle);

bool vcs039aTurnForce(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& actors,int32_t car,int32_t character,uint32_t random);
bool vcsHelicopterHeightAboveSurface(const StorylandNativeWorld& world,
    const StorylandNativeTrafficActor& actor,StorylandRuntimeVehicle& vehicle,float& height) {
    const auto& definition=vehicle.nativeDefinition;
    const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch),definition.previewRoot);
    if(!std::all_of(frame.begin(),frame.end(),[](float value){return std::isfinite(value);}))return false;
    const StorylandNativePoint from{frame[12],frame[13],frame[14]},to{frame[12],frame[13],-1000.0f};
    const float fraction=storylandTraceNativeBuildings(world,from,to);
    if(!std::isfinite(fraction)||fraction<0||fraction>1)return false;
    float surface=fraction<1?from.z+(to.z-from.z)*fraction:0.0f;
    float water=0;
    if(storylandNativeWaterHeight(world,from.x,from.y,water)&&
        storylandVcsWaterDepthAllowsContact(from.z,water))surface=std::max(surface,water);
    height=from.z-surface;
    if(!std::isfinite(height))return false;
    if(height>2.0f)vehicle.wheelContacts={};
    return true;
}
}

void storylandBindVehicleAutopilotCallbacks(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& actors, const StorylandNativeWorld& nativeWorld) {
    if (!runtime.missionEnvironment) return;
    auto& world = *runtime.missionEnvironment;
    world.vcsCharacterVehicleTurnForce=[&runtime,&actors](int32_t vehicle,int32_t character,uint32_t random) {
        return vcs039aTurnForce(runtime,actors,vehicle,character,random);
    };
    world.vehicleCanExit = [&runtime,&actors,&nativeWorld](int32_t handle) {
        const auto& live = *runtime.missionEnvironment;
        const auto found = live.missionVehicles.find(handle);
        if (found == live.missionVehicles.end() || found->second.deleted) return false;
        const int32_t slot = found->second.spawnedSlot;
        if (slot < 0 || size_t(slot) >= runtime.vehicles.size() ||
            runtime.vehicles[size_t(slot)].scriptHandle != handle) return false;
        auto& vehicle=runtime.vehicles[size_t(slot)];
        auto access = vehicleAccessState(vehicle);
        if(access.vcs&&(access.helicopter||access.hovercraft)&&(size_t(slot)>=actors.size()||
            !vcsHelicopterHeightAboveSurface(nativeWorld,actors[size_t(slot)],vehicle,access.heightAboveGround)))return false;
        access.doorLock = found->second.doorLock;
        return storylandRetailVehicleCanExit(access);
    };
    world.vehicleBoatBuoyant = [&runtime](int32_t handle) {
        const auto found = runtime.missionEnvironment->missionVehicles.find(handle);
        if (found == runtime.missionEnvironment->missionVehicles.end() || found->second.deleted) return false;
        const int32_t slot = found->second.spawnedSlot;
        return slot >= 0 && size_t(slot) < runtime.vehicles.size() &&
            runtime.vehicles[size_t(slot)].scriptHandle == handle && runtime.vehicles[size_t(slot)].water.buoyant;
    };
    world.vehicleInWater = [&runtime](int32_t handle) {
        const auto found=runtime.missionEnvironment->missionVehicles.find(handle);
        if(found==runtime.missionEnvironment->missionVehicles.end()||found->second.deleted)return false;
        const int32_t slot=found->second.spawnedSlot;
        if(slot<0||size_t(slot)>=runtime.vehicles.size())return false;
        const auto& vehicle=runtime.vehicles[size_t(slot)];
        if(vehicle.scriptHandle!=handle)return false;
        return vehicle.nativeDefinition.domain==StorylandVehicleDomain::Water||vehicle.nativeDefinition.vcsHovercraft()?
            vehicle.water.buoyant:vehicle.water.immersion>0;
    };
    world.vehicleWorldCorners = [&runtime,&nativeWorld](int32_t handle,
        std::array<std::array<float,3>,8>& output) {
        const auto& live=*runtime.missionEnvironment;
        const auto found=live.missionVehicles.find(handle);
        if(found==live.missionVehicles.end()||found->second.deleted||!live.vehicleWorldMatrix)return false;
        const auto model=nativeWorld.collisionModels.find(uint32_t(found->second.model));
        std::array<float,16> matrix{};
        if(model==nativeWorld.collisionModels.end()||!live.vehicleWorldMatrix(handle,matrix))return false;
        for(size_t corner=0;corner<8;++corner) {
            const std::array<float,3> local{corner&1?model->second.maximum.x:model->second.minimum.x,
                corner&2?model->second.maximum.y:model->second.minimum.y,
                corner&4?model->second.maximum.z:model->second.minimum.z};
            for(size_t axis=0;axis<3;++axis)
                output[corner][axis]=matrix[12+axis]+matrix[axis]*local[0]+matrix[4+axis]*local[1]+matrix[8+axis]*local[2];
        }
        return true;
    };
    world.unlockVehicleDoorsInArea = [&runtime, &actors](const std::array<float,4>& bounds) {
        for (size_t slot = 0; slot < actors.size() && slot < runtime.vehicles.size(); ++slot) {
            const auto& position = actors[slot].position;
            if (position.x >= bounds[0] && position.x <= bounds[2] &&
                position.y >= bounds[1] && position.y <= bounds[3]) runtime.vehicles[slot].doorLock = 1;
        }
    };
    world.vehicleEntryInProgress = [&runtime](int32_t handle) {
        const int32_t slot = runtime.transitionVehicle;
        return slot >= 0 && size_t(slot) < runtime.vehicles.size() &&
            runtime.vehicles[size_t(slot)].scriptHandle == handle &&
            (runtime.vehicleAction == StorylandVehicleAction::Enter ||
                runtime.vehicleAction == StorylandVehicleAction::Hijack) &&
            runtime.vehiclePhase.phase != StorylandVehiclePhase::Approach;
    };
    world.vehiclePathCoordinate = [&runtime, &actors, &nativeWorld](int32_t handle, int32_t index,
        std::array<float,3>& output) {
        const auto& live = *runtime.missionEnvironment;
        const auto found = live.missionVehicles.find(handle);
        if (found == live.missionVehicles.end()) return false;
        const int32_t slot = found->second.spawnedSlot;
        if (slot < 0 || size_t(slot) >= actors.size() || size_t(slot) >= runtime.vehicles.size() ||
            runtime.vehicles[size_t(slot)].scriptHandle != handle) return false;
        StorylandNativePoint point;
        if (!storylandNativeVehiclePathCoordinate(nativeWorld.paths, actors[size_t(slot)], index, point,
            &nativeWorld.zones, found->second.avoidLevelTransitions)) return false;
        output = {point.x, point.y, point.z};
        return true;
    };
    world.consumeVehicleCollision = [&runtime, &actors](int32_t handle) -> int32_t {
        auto& live = *runtime.missionEnvironment;
        const auto found = live.missionVehicles.find(handle);
        if (found == live.missionVehicles.end()) return -1;
        const int32_t slot = found->second.spawnedSlot;
        if (slot < 0 || size_t(slot) >= actors.size() || size_t(slot) >= runtime.vehicles.size() ||
            runtime.vehicles[size_t(slot)].scriptHandle != handle) return -1;
        auto& source = runtime.vehicles[size_t(slot)];
        const int32_t contact = source.lastCollidedSlot;
        source.lastCollidedSlot = -1;
        if (contact < 0 || size_t(contact) >= actors.size() || size_t(contact) >= runtime.vehicles.size()) return -1;
        auto& vehicle = runtime.vehicles[size_t(contact)];
        if (vehicle.scriptHandle >= 0) {
            const auto existing = live.missionVehicles.find(vehicle.scriptHandle);
            return existing != live.missionVehicles.end() && !existing->second.deleted ? vehicle.scriptHandle : -1;
        }
        const bool available = vehicle.nativeDefinition.vcsModelLayout ?
            storylandScriptVehicleCapacityAvailable(live.missionVehicles, 128) :
            live.missionVehicles.size() < 128;
        if (!available || live.nextMissionVehicleHandle == INT32_MAX) return -1;
        const auto& actor = actors[size_t(contact)];
        StorylandMissionEnvironment::VehicleScriptState state;
        if(!vehicle.nativeDefinition.vcsModelLayout) {
            state.doorLock=1;
            state.boatAnchored=vehicle.boatAnchored;
        }
        state.model = int32_t(vehicle.nativeDefinition.modelId);
        state.spawnedSlot = contact;
        state.x = actor.position.x;
        state.y = actor.position.y;
        state.z = actor.position.z;
        state.heading = actor.yaw - 90;
        state.health = vehicle.health;
        state.alive = vehicle.health > 0;
        state.speed = vehicle.speed;
        state.ambientOrigin = true;
        state.persistent = false;
        state.scriptStatus = vehicle.parked ? 4 : 3;
        const int32_t result = live.nextMissionVehicleHandle++;
        live.missionVehicles.emplace(result, state);
        vehicle.scriptHandle = result;
        storylandCaptureMissionVehicleOverrides(vehicle, actor, live, result);
        return result;
    };
    world.createRandomParkedVehicle = [&runtime, &actors, &nativeWorld](const std::array<float,3>& point,
        float heading) {
        size_t parked = 0;
        for (size_t slot = 0; slot < actors.size() && slot < runtime.vehicles.size(); ++slot) {
            if (runtime.vehicles[slot].parked && runtime.vehicles[slot].health > 0) ++parked;
        }
        if (parked >= 30 || actors.size() >= runtime.vehicles.size()) return false;
        // Retail3D41B8..3D4488 whitelist, recovered by executing every model ID
        // through the actual branch tree. The host resident model list supplies
        // the native streaming pool's twenty candidate slots.
        constexpr std::array<uint16_t,24> allowed{172,175,176,180,192,195,196,199,201,203,206,210,
            211,212,223,224,226,229,253,254,270,271,272,276};
        // LCS 229BE4..229E00 has a different model whitelist and skips the
        // first resident bike before considering the remaining twenty slots.
        constexpr std::array<uint16_t,19> lcsAllowed{132,133,135,136,141,142,144,146,
            149,150,151,153,160,167,168,205,206,207,210};
        auto& live = *runtime.missionEnvironment;
        const size_t start = live.nextNativeRandom() % 20;
        const size_t count = std::min(size_t(20), runtime.modelDefinitions.size());
        size_t chosen = SIZE_MAX;
        bool skipFirstBike = !runtime.crime.vcs;
        for (size_t step = 0; step < 20; ++step) {
            const size_t candidate = (start + step) % 20;
            if (candidate >= count) continue;
            const auto& definition = runtime.modelDefinitions[candidate];
            if (skipFirstBike && definition.twoWheels()) {
                skipFirstBike = false;
                continue;
            }
            const bool eligible = runtime.crime.vcs ?
                std::find(allowed.begin(), allowed.end(), definition.modelId) != allowed.end() :
                std::find(lcsAllowed.begin(), lcsAllowed.end(), definition.modelId) != lcsAllowed.end();
            if (definition.domain == StorylandVehicleDomain::Road &&
                eligible) {
                chosen = candidate;
                break;
            }
        }
        if (chosen == SIZE_MAX) return false;
        StorylandNativeTrafficActor actor;
        actor.vehicle = true;
        actor.position = {point[0], point[1], point[2]};
        actor.yaw = heading + 90;
        StorylandRuntimeVehicle vehicle;
        vehicle.model = chosen;
        vehicle.parked = true;
        vehicle.hasDriver = false;
        storylandApplyVehicleDefinition(vehicle, runtime.modelDefinitions[chosen]);
        if (chosen < runtime.modelExtents.size()) {
            vehicle.halfWidth = runtime.modelExtents[chosen][0];
            vehicle.halfLength = runtime.modelExtents[chosen][1];
            vehicle.bodyHeight = runtime.modelExtents[chosen][2];
        }
        if (!vehicle.nativeDefinition.colors.empty()) {
            vehicle.colorSet = int32_t(live.nextNativeRandom() % vehicle.nativeDefinition.colors.size());
            vehicle.primaryColor = vehicle.nativeDefinition.colors[size_t(vehicle.colorSet)][0];
            vehicle.secondaryColor = vehicle.nativeDefinition.colors[size_t(vehicle.colorSet)][1];
        }
        storylandJoinNativeVehicleRoute(nativeWorld.paths, actor, &nativeWorld.zones);
        runtime.vehicles[actors.size()] = vehicle;
        actors.push_back(actor);
        return true;
    };
}

void storylandInitializeVcsVehicleComponents(StorylandRuntimeVehicle& vehicle,
    StorylandMissionEnvironment& world) {
    const auto& definition = vehicle.nativeDefinition;
    if (vehicle.explicitComponents || !definition.vcsModelLayout || !definition.pspCollision ||
        definition.extraComponentCount <= 0) return;

    if (definition.skipExtraComponentSelection) {
        vehicle.explicitComponents = true;
        vehicle.components = {-1, -1};
        return;
    }

    std::array<int8_t, 2> requested{-2, -2};
    const auto pending = world.vehicleModelComponents.find(-1);
    if (pending != world.vehicleModelComponents.end()) {
        requested = {int8_t(pending->second[0]), int8_t(pending->second[1])};
        world.vehicleModelComponents.erase(pending);
    }
    vehicle.components = storylandChooseLcsVehicleComponents(definition.extraComponentCount,
        definition.extraComponentRules, requested, world.weatherState.previous,
        world.weatherState.current, [&world] { return world.nextNativeRandom(); });
    vehicle.explicitComponents = true;
}

void storylandStepVehicleScriptPhysics(StorylandRuntimeVehicle& vehicle,
    StorylandNativeTrafficActor& actor, float seconds) {
    if (!std::isfinite(seconds) || seconds <= 0 || vehicle.positionFrozen) {
        return;
    }
    if (vehicle.bootAngularVelocity != 0 && vehicle.doorDamage[1] != 3) {
        // Native POP_CAR_BOOT_USING_PHYSICS starts the boot hinge at -2.
        vehicle.bootOpenRatio = std::clamp(vehicle.bootOpenRatio - vehicle.bootAngularVelocity * seconds,
            0.0f, 1.0f);
        vehicle.bootAngularVelocity *= std::exp(-2.0f * seconds);
        if (vehicle.bootOpenRatio >= 1) {
            vehicle.bootAngularVelocity = 0;
        }
    }
    const auto& omega = vehicle.angularVelocity;
    const double magnitude = std::hypot(double(omega[0]), double(omega[1]), double(omega[2]));
    if (!(magnitude > 0) || !std::isfinite(magnitude)) {
        return;
    }
    constexpr double radians = 0.01745329251994329577;
    const double angle = std::remainder(magnitude * seconds, 6.283185307179586);
    const double cosine = std::cos(angle);
    const double sine = std::sin(angle);
    const std::array<double,3> axis{omega[0] / magnitude, omega[1] / magnitude, omega[2] / magnitude};
    const auto frame = storylandVehicleMeshFrame(vehicle.nativeDefinition,
        {actor.position.x, actor.position.y, actor.position.z}, actor.yaw, 0, 0,
        vehicle.bodyRoll - vehicle.roadRoll, vehicle.bodyPitch + vehicle.roadPitch, false);
    const auto rotate = [&](size_t offset) {
        const std::array<double,3> vector{frame[offset], frame[offset + 1], frame[offset + 2]};
        const double dot = axis[0] * vector[0] + axis[1] * vector[1] + axis[2] * vector[2];
        const std::array<double,3> cross{axis[1] * vector[2] - axis[2] * vector[1],
            axis[2] * vector[0] - axis[0] * vector[2], axis[0] * vector[1] - axis[1] * vector[0]};
        std::array<double,3> result{};
        for (size_t component = 0; component < result.size(); ++component) {
            result[component] = vector[component] * cosine + cross[component] * sine +
                axis[component] * dot * (1 - cosine);
        }
        return result;
    };
    const auto right = rotate(0);
    const auto forward = rotate(4);
    const auto up = rotate(8);
    vehicle.bodyRoll = float(std::atan2(-right[2], up[2]) / radians) + vehicle.roadRoll;
    vehicle.bodyPitch = float(std::asin(std::clamp(forward[2], -1.0, 1.0)) / radians) - vehicle.roadPitch;
    const float yaw=float(std::atan2(-forward[0],forward[1])/radians)+90.0f;
    const float c=float(std::cos((yaw-actor.yaw)*radians)),s=float(std::sin((yaw-actor.yaw)*radians));
    const float speed=vehicle.speed,lateral=vehicle.lateralSpeed;
    vehicle.speed=c*speed+s*lateral;
    vehicle.lateralSpeed=c*lateral-s*speed;
    actor.yaw=yaw;
}

int32_t storylandFindAmbientVehicleNoSave(StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& actors, StorylandMissionEnvironment& world,
    const std::array<float,4>& bounds, int32_t model, bool aliveOnly) {
    for (size_t count = std::min(actors.size(), runtime.vehicles.size()); count > 0; --count) {
        const size_t slot = count - 1;
        auto& vehicle = runtime.vehicles[slot];
        const auto& actor = actors[slot];
        const int handlingClass = vehicle.nativeDefinition.appearanceClass();
        if (!vehicle.nativeDefinition.hasNativeHandling || (handlingClass != 1 && handlingClass != 2) ||
            (aliveOnly && vehicle.health == 0) || (model >= 0 && uint32_t(model) != vehicle.nativeDefinition.modelId)) {
            continue;
        }
        if (actor.position.x < std::min(bounds[0], bounds[2]) || actor.position.x > std::max(bounds[0], bounds[2]) ||
            actor.position.y < std::min(bounds[1], bounds[3]) || actor.position.y > std::max(bounds[1], bounds[3])) {
            continue;
        }
        if (vehicle.scriptHandle >= 0) {
            const auto existing = world.missionVehicles.find(vehicle.scriptHandle);
            if (existing != world.missionVehicles.end() && existing->second.ambientOrigin && !existing->second.deleted) {
                return vehicle.scriptHandle;
            }
            continue;
        }
        if (world.nextMissionVehicleHandle == INT32_MAX) {
            return -1;
        }
        const int32_t handle = world.nextMissionVehicleHandle++;
        StorylandMissionEnvironment::VehicleScriptState state;
        if(!vehicle.nativeDefinition.vcsModelLayout) {
            state.doorLock=1;
            state.boatAnchored=vehicle.boatAnchored;
        }
        state.model = int32_t(vehicle.nativeDefinition.modelId);
        state.spawnedSlot = int32_t(slot);
        state.x = actor.position.x;
        state.y = actor.position.y;
        state.z = actor.position.z;
        state.heading = actor.yaw - 90.0f;
        state.health = vehicle.health;
        state.alive = vehicle.health > 0;
        state.speed = vehicle.speed;
        state.ambientOrigin = true;
        state.persistent = false;
        state.primaryColor = vehicle.primaryColor;
        state.secondaryColor = vehicle.secondaryColor;
        state.colorSet = vehicle.colorSet;
        state.scriptColorSet = vehicle.scriptColorSet;
        world.missionVehicles.emplace(handle, state);
        vehicle.scriptHandle = handle;
        storylandCaptureMissionVehicleOverrides(vehicle, actor, world, handle);
        return handle;
    }
    return -1;
}

namespace {
constexpr float radians=0.01745329251994329577f;
float distance(StorylandNativePoint a,StorylandNativePoint b) { return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z); }
float approach(float value,float target,float step) { return value<target?std::min(target,value+step):std::max(target,value-step); }
bool storylandMissionDriverProtected(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle) {
    if (!runtime.missionEnvironment || vehicle.scriptHandle < 0) {
        return false;
    }
    const auto& world = *runtime.missionEnvironment;
    const auto car = world.missionVehicles.find(vehicle.scriptHandle);
    if (car == world.missionVehicles.end()) {
        return false;
    }
    auto driver = world.missionCharacters.find(car->second.driver);
    if (driver == world.missionCharacters.end())
        driver = std::find_if(world.missionCharacters.begin(), world.missionCharacters.end(),
            [&](const auto& entry) {
                return entry.second.vehicle == vehicle.scriptHandle && entry.second.passengerSideCarjack;
            });
    return driver != world.missionCharacters.end() &&
        (driver->second.cannotBeDraggedOut || driver->second.cantBeDraggedOut);
}

int32_t storylandEnsureCarjackDriver(StorylandPlayTestRuntime& runtime,
    StorylandRuntimeVehicle& vehicle, const StorylandNativeTrafficActor& actor,
    const StorylandNativePoint& position) {
    if (!runtime.missionEnvironment || vehicle.coopControlled) return -1;
    auto& environment = *runtime.missionEnvironment;
    auto car = environment.missionVehicles.find(vehicle.scriptHandle);
    if (car != environment.missionVehicles.end()) {
        if (car->second.deleted || !car->second.alive ||
            car->second.model != int32_t(vehicle.nativeDefinition.modelId) ||
            car->second.spawnedSlot != int32_t(&vehicle - runtime.vehicles.data())) return -1;
        const auto driver = environment.missionCharacters.find(car->second.driver);
        if (driver != environment.missionCharacters.end() && driver->second.vehicle == vehicle.scriptHandle)
            return driver->first;
        for (const auto& entry : environment.missionCharacters)
            if (entry.second.vehicle == vehicle.scriptHandle && entry.second.passengerSideCarjack)
                return entry.first;
    } else if (vehicle.scriptHandle >= 0) return -1;
    if (!vehicle.hasDriver || vehicle.missionDriver ||
        (vehicle.nativeDefinition.nativeType != 0 && !vehicle.nativeDefinition.motorcycle())) return -1;
    const size_t slot = size_t(&vehicle - runtime.vehicles.data());
    const int32_t handle = storylandPromoteCarjackDriver(runtime, slot, actor,
        {position.x, position.y, position.z});
    car = environment.missionVehicles.find(vehicle.scriptHandle);
    if (handle < 0 || car == environment.missionVehicles.end()) return -1;
    car->second.driver = handle;
    vehicle.hasDriver = false;
    vehicle.missionDriver = true;
    return handle;
}
void storylandShiftPassengerSideCarjackDriver(StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle) {
    if(storylandVcsServiceSeatOccupied(runtime,vehicle,0))return;
    if (!vehicle.nativeDefinition.vcsModelLayout || !runtime.missionEnvironment ||
        vehicle.scriptHandle < 0) return;
    auto& world = *runtime.missionEnvironment;
    const auto car = world.missionVehicles.find(vehicle.scriptHandle);
    if (car == world.missionVehicles.end()) return;
    const auto driver = world.missionCharacters.find(car->second.driver);
    if (driver == world.missionCharacters.end() || !driver->second.alive ||
        !driver->second.canBeDraggedFromPassengerSide || driver->second.passengerSideCarjack) return;
    if (world.inVehicle && world.occupiedMissionVehicle == vehicle.scriptHandle &&
        world.playerPassengerSeat == 0) return;
    for (const auto& entry : world.missionCharacters)
        if (entry.second.alive && entry.second.vehicle == vehicle.scriptHandle &&
            !entry.second.attached && entry.second.passengerSeat == 0) return;
    // Retail20BDBC: door8, ENTER_CAR_AS_DRIVER and an empty passenger0.
    // State51 is deliberately distinct from the sitting-query state55.
    driver->second.passengerSeat = 0;
    driver->second.passengerSideCarjack = true;
    car->second.driver = -1;
}
void storylandCancelPassengerSideCarjack(StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle) {
    if (!runtime.missionEnvironment || vehicle.scriptHandle < 0) return;
    auto& world = *runtime.missionEnvironment;
    const auto car = world.missionVehicles.find(vehicle.scriptHandle);
    if (car == world.missionVehicles.end()) return;
    for (auto& entry : world.missionCharacters) {
        auto& character = entry.second;
        if (character.vehicle != vehicle.scriptHandle || !character.passengerSideCarjack) continue;
        character.passengerSideCarjack = false;
        if (car->second.driver < 0 && character.alive) {
            character.passengerSeat = -1;
            car->second.driver = entry.first;
        }
    }
}
bool storylandDisplaceScriptDriver(StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle, const StorylandNativeTrafficActor& actor,
    const StorylandNativePoint& position) {
    if (!runtime.missionEnvironment || vehicle.scriptHandle < 0) {
        return true;
    }
    auto& world = *runtime.missionEnvironment;
    const auto car = world.missionVehicles.find(vehicle.scriptHandle);
    if (car == world.missionVehicles.end()) {
        return true;
    }
    auto driver = world.missionCharacters.find(car->second.driver);
    if (driver == world.missionCharacters.end()) {
        driver = std::find_if(world.missionCharacters.begin(), world.missionCharacters.end(),
            [&](const auto& entry) {
                return entry.second.vehicle == vehicle.scriptHandle && entry.second.passengerSideCarjack;
            });
    }
    if (driver != world.missionCharacters.end()) {
        auto& character = driver->second;
        const float elapsed = std::max(0.0f, runtime.vehicleActionTime -
            runtime.vehicleTiming.seconds[unsigned(StorylandVehiclePhase::Approach)] -
            runtime.vehicleTiming.seconds[unsigned(StorylandVehiclePhase::Align)] -
            runtime.vehicleTiming.seconds[unsigned(StorylandVehiclePhase::Open)]);
        StorylandVcsPedFallState recovery;
        const bool alive = character.alive && character.health > 0;
        const bool automobile = vehicle.nativeDefinition.nativeType == 0;
        const bool motorcycle = vehicle.nativeDefinition.motorcycle();
        if (alive && automobile && !storylandPrepareCarjackedRecovery(world, vehicle.scriptHandle,
            vehicle.nativeDefinition.lowVehicle(), runtime.vehicleExitRight,
            vehicle.nativeDefinition.vcsModelLayout, elapsed, recovery,
            runtime.vehicleEntryVariant == StorylandVehicleEntryVariant::QuickJack)) return false;
        if (!character.nativePedRandomSeedInitialized) {
            character.nativePedRandomSeed = uint8_t(world.nextNativeRandom());
            character.nativePedRandomSeedInitialized = true;
        }
        if (alive && motorcycle) {
            const float cosine = std::cos(actor.yaw * radians), sine = std::sin(actor.yaw * radians);
            const std::array<float,3> velocity{cosine * vehicle.speed - sine * vehicle.lateralSpeed,
                sine * vehicle.speed + cosine * vehicle.lateralSpeed, vehicle.verticalSpeed};
            const float hitDuration = vehicle.nativeDefinition.carjackVictimHitSeconds;
            if (!std::isfinite(hitDuration) || hitDuration <= 0 ||
                !storylandCarjackBikeFall(world,
                    character.nativePedRandomSeed, velocity, vehicle.scriptHandle,
                    std::max(0.0f, elapsed - hitDuration), recovery)) return false;
        }
        character.x = position.x;
        character.y = position.y;
        character.z = position.z;
        character.heading = actor.yaw - 90;
        character.vehicle = -1;
        character.passengerSeat = -1;
        character.passengerSideCarjack = false;
        character.attached = false;
        character.attachment = {};
        character.animationId = -1;
        character.movementSpeed = 0;
        character.walkingToTarget = false;
        character.seekRoute.clear();
        character.seekRouteCursor = 0;
        world.characterVehicleTasks.erase(driver->first);
        world.scriptedCharacterAnimations.erase(driver->first);
        world.characterWanderTasks.erase(driver->first);
        world.characterTargets.erase(driver->first);
        world.pedAnimationRequests.erase(driver->first);
        world.pedWaitStateMilliseconds.erase(driver->first);
        world.lcsWaitAnimations.erase(driver->first);
        storylandClearCrouch(character.crouch, world.gameMilliseconds);
        if (runtime.crime.vcs) {
            character.objective = 0x00E0;
            character.objectiveTarget = 0;
            character.objectiveCompleted = false;
        }
        if (alive && (automobile || motorcycle)) {
            world.vcsPedFalls[driver->first] = recovery;
            auto& combat = runtime.missionCombat[driver->first];
            combat.contact.clear();
            combat.melee = {};
            combat.crouchPose = {};
            combat.verticalSpeed = recovery.velocity[2];
            combat.grounded = recovery.grounded;
            combat.gravityPositionValid = false;
            combat.airborneTime = combat.landingTime = 0;
        }
        if (!runtime.crime.vcs) {
            storylandApplyLcsOrdinaryCarjackReaction(world, driver->first, vehicle.scriptHandle, true, elapsed);
        }
    }
    car->second.driver = -1;
    if (world.inVehicle && world.occupiedMissionVehicle == vehicle.scriptHandle &&
        world.playerPassengerSeat >= 0 && !world.playerStayInCarWhenJacked) {
        world.playerExitVehicleRequested = true;
        world.playerVehicleTransition = true;
    }
    for (auto& entry : world.missionCharacters) {
        auto& passenger = entry.second;
        if (passenger.vehicle == vehicle.scriptHandle && !passenger.attached &&
            !passenger.stayInCarWhenJacked && (runtime.crime.vcs || !passenger.behavior.frightenedWhenJacked)) {
            passenger.objective = runtime.crime.vcs ? 0x00F1 : 0x03E7;
            passenger.objectiveTarget = vehicle.scriptHandle;
            passenger.objectiveCompleted = false;
            if (!runtime.crime.vcs) {
                StorylandLcsEntityExtensionState::Task task;
                task.objective = 16; task.target = vehicle.scriptHandle;
                world.lcsEntityExtension.tasks[entry.first] = task;
            }
        }
    }
    return true;
}
unsigned pedestrianPathDirection(float x,float y) {
    constexpr float pi=3.14159265358979323846f;
    x=-x;y=-y;
    if(y==0)y=.0001f;
    float angle=x>0?(y>0?pi-std::atan2(x/y,1.0f):-std::atan2(x/y,1.0f)):
        (y>0?-(pi+std::atan2(x/y,1.0f)):-std::atan2(x/y,1.0f));
    if(angle<0)angle+=2*pi;
    angle=pi/8+2*pi-angle;
    if(angle>=2*pi)angle-=2*pi;
    return unsigned(std::floor(angle/(pi/4)))&7u;
}
StorylandNativePoint pedestrianFleeDestination(StorylandRuntimePed& ped,
    const StorylandNativeTrafficActor& actor,const StorylandNativePaths& paths,
    const StorylandNativeWorld* world,float seconds) {
    constexpr float quarterTurn=.78539816339744830962f;
    const float awayX=actor.position.x-ped.fleePosition.x;
    const float awayY=actor.position.y-ped.fleePosition.y;
    const unsigned direction=pedestrianPathDirection(awayX,awayY);
    const float desiredX=std::sin(float(direction)*quarterTurn);
    const float desiredY=std::cos(float(direction)*quarterTurn);
    ped.fleeRouteTime=std::max(0.0f,ped.fleeRouteTime-seconds);
    if(ped.fleeNextNode<paths.nodes.size()) {
        const auto& target=paths.nodes[ped.fleeNextNode].position;
        const unsigned toward=pedestrianPathDirection(target.x-actor.position.x,target.y-actor.position.y);
        const unsigned difference=(toward+8-direction)&7u;
        if(std::hypot(target.x-actor.position.x,target.y-actor.position.y)<.5f||
            (ped.fleeRouteTime==0&&difference>2&&difference<6)) {
            ped.fleeLastNode=ped.fleeNextNode;
            ped.fleeNextNode=UINT32_MAX;
            ped.fleeRouteTime=0.0f;
        }
    }
    if(ped.fleeNextNode>=paths.nodes.size()&&ped.fleeRouteTime==0) {
        ped.fleeRouteTime=2;
        uint32_t node=ped.fleeLastNode;
        const float reuseDistanceSquared=paths.vcs?49.0f:7.0f;
        if(node>=paths.nodes.size()||distance(actor.position,paths.nodes[node].position)*
            distance(actor.position,paths.nodes[node].position)>reuseDistanceSquared) {
            float nearest=std::numeric_limits<float>::max();node=UINT32_MAX;
            for(size_t index=0;index<paths.nodes.size();++index) {
                const auto& candidate=paths.nodes[index];
                if(candidate.vehicle||candidate.water)continue;
                const float separation=distance(actor.position,candidate.position);
                if(separation<nearest) {nearest=separation;node=uint32_t(index);}
            }
        }
        if(node<paths.nodes.size()) {
            const auto& from=paths.nodes[node];
            float best=-std::numeric_limits<float>::max();uint32_t selected=UINT32_MAX;
            for(const auto& link:from.links) {
                if(link.target>=paths.nodes.size())continue;
                const auto& candidate=paths.nodes[link.target];
                if(candidate.vehicle||candidate.water||(!from.disabled&&candidate.disabled))continue;
                if(world&&storylandTraceNativeSegment(*world,
                    {actor.position.x,actor.position.y,actor.position.z+1},
                    {candidate.position.x,candidate.position.y,candidate.position.z+1})<1)continue;
                const float x=candidate.position.x-from.position.x,y=candidate.position.y-from.position.y;
                const float length=std::hypot(x,y);
                if(length<=.0001f)continue;
                const float alignment=(x*desiredX+y*desiredY)/length;
                if(alignment>=best) {best=alignment;selected=link.target;}
            }
            if(selected<paths.nodes.size()) {
                const auto& target=paths.nodes[selected].position;
                const unsigned toward=pedestrianPathDirection(target.x-from.position.x,target.y-from.position.y);
                if(((direction+8-toward)&7u)!=4&&selected!=ped.fleeLastNode) {
                    ped.fleeLastNode=node;ped.fleeNextNode=selected;ped.fleeRouteTime=2;
                }
            }
        }
    }
    if(ped.fleeNextNode<paths.nodes.size())return paths.nodes[ped.fleeNextNode].position;
    const float length=std::hypot(awayX,awayY);
    return {actor.position.x+(length>.0001f?awayX/length:desiredX)*10,
        actor.position.y+(length>.0001f?awayY/length:desiredY)*10,actor.position.z};
}
bool scriptVehicleFrozen(const StorylandPlayTestRuntime& runtime,const StorylandRuntimeVehicle& vehicle) {
    return vehicle.psychicControlled||vehicle.coopControlled||vehicle.coopSeatReserved||vehicle.positionFrozen||vehicle.craneCarried||storylandLcsVehiclePositionFrozen(runtime.missionEnvironment,vehicle.scriptHandle);
}
bool craneOwnsVehicle(const StorylandPlayTestRuntime& runtime,const StorylandRuntimeVehicle& vehicle) {
    if(vehicle.craneCarried)return true;
    if(vehicle.scriptHandle<0||!runtime.missionEnvironment)return false;
    const auto& cranes=runtime.missionEnvironment->lcsCranes.cranes;
    return std::any_of(cranes.begin(),cranes.end(),[&](const auto& crane) {
        // Native IsThisCarBeingTargettedByAnyCrane protects the reference
        // throughout approach, carrying and deactivation until it is cleared.
        return crane.vehicle==vehicle.scriptHandle;
    });
}
bool lcsBoatPhysicsAvailable(const StorylandRuntimeVehicle& vehicle) {
    return vehicle.nativeDefinition.nativeType==1&&
        !vehicle.nativeDefinition.vcsModelLayout&&vehicle.nativeDefinition.hasNativeHandling&&
        vehicle.nativeDefinition.hasNativeBoatHandling&&vehicle.nativeDefinition.collision;
}
bool lcsScriptBoatPhysics(const StorylandRuntimeVehicle& vehicle,
    const StorylandMissionEnvironment::VehicleScriptState* state) {
    return state&&state->scriptStatus==3&&lcsBoatPhysicsAvailable(vehicle)&&
        (state->autoPilotMission==14||state->autoPilotMission==0);
}
void stopFrozenVehicle(StorylandRuntimeVehicle& vehicle) {
    // CPhysical::ApplyMoveSpeed/ApplyTurnSpeed zero all velocity on a frozen body.
    vehicle.speed=0;vehicle.lateralSpeed=0;vehicle.verticalSpeed=0;vehicle.yawVelocity=0;
    vehicle.suspensionVelocity=0;vehicle.springPitchVelocity=0;vehicle.springRollVelocity=0;
    vehicle.nativeVerticalDrift=0;
}
bool scriptVehicleHasDriver(const StorylandPlayTestRuntime& runtime,const StorylandRuntimeVehicle& vehicle) {
    if(vehicle.coopControlled||vehicle.hasDriver||vehicle.missionDriver)return true;
    if(!runtime.missionEnvironment)return false;
    const auto& world=*runtime.missionEnvironment;
    const auto car=world.missionVehicles.find(vehicle.scriptHandle);
    if(car!=world.missionVehicles.end()&&car->second.driver>=2&&
        world.missionCharacters.count(car->second.driver)>0)return true;
    return std::any_of(world.missionCharacters.begin(),world.missionCharacters.end(),
        [&](const auto& entry) {
            return entry.second.vehicle==vehicle.scriptHandle&&entry.second.passengerSideCarjack;
        });
}
StorylandVehicleAccessState vehicleAccessState(const StorylandRuntimeVehicle& vehicle) {
    StorylandVehicleAccessState state;
    state.vcs=vehicle.nativeDefinition.vcsModelLayout;
    state.twoWheels=vehicle.nativeDefinition.twoWheels();
    state.boat=vehicle.nativeDefinition.domain==StorylandVehicleDomain::Water;
    state.helicopter=state.vcs&&vehicle.nativeDefinition.nativeType==4;
    state.hovercraft=vehicle.nativeDefinition.vcsHovercraft();
    state.jetSki=vehicle.nativeDefinition.vcsJetSki();
    state.wrecked=vehicle.wrecked||vehicle.health<=0;
    state.carried=vehicle.craneCarried;
    state.visible=vehicle.visible&&vehicle.clumpVisible;
    state.doorLock=vehicle.doorLock;
    const float roll=(vehicle.bodyRoll-vehicle.roadRoll)*radians;
    const float pitch=(vehicle.bodyPitch+vehicle.roadPitch)*radians;
    state.upZ=std::cos(roll)*std::cos(pitch);
    state.rightZ=-std::sin(roll)*std::cos(pitch);
    state.velocity={vehicle.speed,vehicle.lateralSpeed,vehicle.verticalSpeed};
    state.angularVelocity={vehicle.angularVelocity[0]+vehicle.springRollVelocity,
        vehicle.angularVelocity[1]+vehicle.springPitchVelocity,vehicle.yawVelocity*radians};
    if(state.hovercraft)state.angularVelocity[2]+=vehicle.angularVelocity[2];
    return state;
}
bool scriptVehicleAccessBlocked(const StorylandPlayTestRuntime& runtime,const StorylandRuntimeVehicle& vehicle,bool exiting) {
    if(vehicle.craneCarried)return true;
    if(!exiting&&!storylandRetailVehicleLocksOpen(vehicle.nativeDefinition.vcsModelLayout,vehicle.doorLock))return true;
    if(exiting&&vehicle.doorLock==4)return true;
    if(!runtime.missionEnvironment)return false;
    const auto& world=*runtime.missionEnvironment;
    const auto car=world.missionVehicles.find(vehicle.scriptHandle);
    if(car==world.missionVehicles.end())return false;
    if(!exiting&&(car->second.deleted||!car->second.alive))return true;
    if(!exiting&&!storylandRetailVehicleLocksOpen(vehicle.nativeDefinition.vcsModelLayout,car->second.doorLock))return true;
    return exiting?car->second.doorLock==4:
        !vehicle.nativeDefinition.vcsModelLayout&&storylandLcsVehicleEntryBlocked(world,vehicle.scriptHandle,-1,1);
}
bool displaceScriptVehicleDriver(StorylandPlayTestRuntime& runtime,StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,const StorylandNativePoint& door) {
    if (vehicle.coopControlled) {
        if (!runtime.coopDisplaceDriver || !runtime.coopDisplaceDriver(vehicle.coopIdentity, door)) return false;
        vehicle.coopControlled = false; vehicle.garageOwner = runtime.coopPlayerIndex;
        vehicle.hasDriver = vehicle.missionDriver = false;
        return true;
    }
    if (vehicle.hasDriver && !vehicle.missionDriver && runtime.missionEnvironment &&
        (vehicle.nativeDefinition.nativeType == 0 || vehicle.nativeDefinition.motorcycle()) &&
        storylandEnsureCarjackDriver(runtime, vehicle, actor, door) < 0) return false;
    if(vehicle.hasDriver&&!vehicle.missionDriver) {vehicle.displacedDriverTime=4;vehicle.displacedDriverPosition=door;}
    if (!storylandDisplaceScriptDriver(runtime, vehicle, actor, door)) return false;
    vehicle.hasDriver=false;vehicle.missionDriver=false;
    return true;
}
void releaseVehicleDriverInput(StorylandRuntimeVehicle& vehicle) {
    vehicle.throttle=0;
    vehicle.steeringInput=0;
    vehicle.steeringInputValid=true;
    vehicle.bikeLeanInput=0;
}
void scriptPlayerLeavesVehicle(StorylandPlayTestRuntime& runtime,StorylandRuntimeVehicle& vehicle) {
    if(runtime.playerVehicleSeat<0) {
        vehicle.nativeRest={};
        releaseVehicleDriverInput(vehicle);
        vehicle.hasDriver=false;
        vehicle.missionDriver=false;
        vehicle.vcsTrafficRail.active=false;
    }
    const bool boat=!vehicle.nativeDefinition.vcsModelLayout&&vehicle.nativeDefinition.nativeType==1;
    if(boat)vehicle.parked=true;
    if(!runtime.missionEnvironment)return;
    if(vehicle.nativeDefinition.vcsModelLayout) {
        runtime.missionEnvironment->manualAim.seatedActive=false;
        runtime.missionEnvironment->manualAim.initialized=false;
    }
    const auto car=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
    if(car!=runtime.missionEnvironment->missionVehicles.end()) {
        if(car->second.doorLock==5)car->second.doorLock=1;
        if(!vehicle.nativeDefinition.vcsModelLayout&&runtime.playerVehicleSeat<0) {
            car->second.scriptStatus=4;
            if(car->second.driver==1)car->second.driver=-1;
        } else if(runtime.playerVehicleSeat<0&&car->second.driver==0) {
            // 1FE72C..1FE764 / 3E8F50: only the departing driver abandons it.
            car->second.scriptStatus=4;
            car->second.driver=-1;
        }
        if(boat)car->second.drivingToTarget=false;
    }
    runtime.missionEnvironment->inVehicle=false;
    runtime.missionEnvironment->occupiedMissionVehicle=-1;
    runtime.missionEnvironment->playerPassengerSeat=-1;
}
void scriptPlayerEntersVehicle(StorylandPlayTestRuntime& runtime,StorylandRuntimeVehicle& vehicle) {
    vehicle.nativeVerticalDrift=0;
    if(runtime.playerVehicleSeat<0) {
        vehicle.vcsTrafficRail.active=false;
        vehicle.nativeRest={};
        vehicle.abandonedBody=false;
    }
    vehicle.engineOn=true;
    if(vehicle.alarmMilliseconds==UINT16_MAX)vehicle.alarmMilliseconds=15000;
    if(vehicle.nativeDefinition.vcsModelLayout) {
        if(runtime.missionEnvironment) {
            const auto car=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
            if(car!=runtime.missionEnvironment->missionVehicles.end()) {
                auto& state=car->second;
                state.engineOn=true;
                if(runtime.playerVehicleSeat<0) {
                    // 1FF2E4..1FF380: player driver takes STATUS_PLAYER. Only
                    // the old STATUS_SIMPLE body has its native speeds reset.
                    if(state.scriptStatus==2) {
                        vehicle.speed=0;vehicle.lateralSpeed=0;vehicle.verticalSpeed=0;
                        vehicle.angularVelocity={};vehicle.yawVelocity=0;
                        vehicle.springRollVelocity=0;vehicle.springPitchVelocity=0;
                        vehicle.suspensionVelocity=0;
                        state.speed=0;state.velocity={};state.angularVelocity={};
                        state.velocityChangedByScript=true;
                        state.angularVelocityChangedByScript=true;
                    }
                    state.scriptStatus=0;state.driver=0;
                }
            }
        }
        return;
    }
    if(!runtime.missionEnvironment)return;
    const auto car=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
    if(car!=runtime.missionEnvironment->missionVehicles.end()) {
        if(runtime.playerVehicleSeat<0)car->second.scriptStatus=0; // CPed::SetInCar: STATUS_PLAYER.
        car->second.engineOn=true;
    }
}
bool storylandPedSupportContinuity(bool grounded,bool launching,float verticalSpeed,
    float position,float floor) {
    if(!grounded||launching||!std::isfinite(verticalSpeed)||verticalSpeed>0||
        !std::isfinite(position)||!std::isfinite(floor))return false;
    const float clearance=position-floor;
    return clearance>=-.005f&&clearance<=.05f;
}
bool deepCharacterWater(const StorylandNativeWorld& world,const StorylandNativePoint& feet,float& height) {
    if(!storylandNativeWaterHeight(world,feet.x,feet.y,height))return false;
    if(world.paths.vcs&&!storylandVcsWaterDepthAllowsContact(feet.z,height))return false;
    uint8_t surface=0;
    const StorylandNativePoint top{feet.x,feet.y,height+.1f},bottom{feet.x,feet.y,height-3};
    const float hit=storylandTraceNativeGround(world,top,bottom,surface);
    const float floor=top.z+(bottom.z-top.z)*hit;
    return storylandWaterIsDeep(feet.z,height,hit<1,floor);
}
bool applyVehicleWater(StorylandRuntimeVehicle& vehicle,StorylandNativePoint& position,
    const StorylandNativeWorld& world,float seconds,float gravity,bool boat,float yaw,
    bool preserveHorizontal=false,float integratedVerticalDistance=0,bool honorCollisionDisabled=false) {
    float height=0;
    const bool water=storylandNativeWaterHeight(world,position.x,position.y,height)&&
        (!world.paths.vcs||boat||storylandVcsWaterDepthAllowsContact(position.z,height));
    const auto previous=position;
    float unusedSpeed=0,unusedLateral=0;
    if(!storylandStepWaterVehicle(vehicle.water,position.z,vehicle.verticalSpeed,
        preserveHorizontal?unusedSpeed:vehicle.speed,preserveHorizontal?unusedLateral:vehicle.lateralSpeed,
        vehicle.bodyHeight,height,water,boat,vehicle.health<=0,gravity,seconds,
        !boat||!vehicle.nativeDefinition.vcsModelLayout,integratedVerticalDistance))return false;
    if(!honorCollisionDisabled||vehicle.collisionEnabled) {
        const StorylandNativeBody body{vehicle.halfLength,vehicle.halfWidth,.2f,vehicle.bodyHeight,yaw};
        const auto movement=storylandMoveNativeBody(world,previous,position,body);
        position=movement.clear?movement.position:previous;
        if(movement.blocked)vehicle.verticalSpeed=0;
    }
    vehicle.grounded=false;vehicle.burning=false;vehicle.engineFireSpent=true;
    if(vehicle.water.engineFlooded)vehicle.throttle=0;
    return true;
}
bool vehicleGroundHeight(const StorylandNativeWorld& world,float x,float y,float reference,float& height,
    StorylandNativePoint* normal=nullptr) {
    const StorylandNativePoint top{x,y,reference+0.85f};
    const StorylandNativePoint bottom{x,y,reference-5.0f};
    uint8_t surface=0;
    const float fraction=storylandTraceNativeGround(world,top,bottom,surface,normal);
    storylandDebugRoadProbes().record(top,bottom,fraction);
    if(fraction>=1.0f)return false;
    height=top.z+(bottom.z-top.z)*fraction;
    return std::isfinite(height);
}
namespace VehicleContact=StorylandVehicleContact;

float vehicleVerticalVelocity(const StorylandRuntimeVehicle& vehicle) {
    return vehicle.nativeDefinition.hasNativeSuspension&&vehicle.grounded?
        vehicle.suspensionVelocity:vehicle.verticalSpeed;
}

float& vehicleVerticalVelocity(StorylandRuntimeVehicle& vehicle) {
    return vehicle.nativeDefinition.hasNativeSuspension&&vehicle.grounded?
        vehicle.suspensionVelocity:vehicle.verticalSpeed;
}

float roadVehicleForwardSpeed(const StorylandRuntimeVehicle& vehicle) {
    // Both PS2 games project linear velocity onto the chassis forward axis.
    // Heading already defines vehicle.speed, and local roll leaves forward unchanged.
    const float pitch=(vehicle.bodyPitch+vehicle.roadPitch)*radians;
    return vehicle.speed*std::cos(pitch)+vehicleVerticalVelocity(vehicle)*std::sin(pitch);
}

StorylandNativePoint vehicleAngularVelocity(const StorylandRuntimeVehicle& vehicle,float yaw) {
    const auto physical=VehicleContact::angularVelocityFromEulerRates(
        {vehicle.springPitchVelocity,vehicle.springRollVelocity,vehicle.yawVelocity*radians},
        yaw*radians,(vehicle.bodyPitch+vehicle.roadPitch)*radians);
    return {physical.x+vehicle.angularVelocity[0],physical.y+vehicle.angularVelocity[1],
        physical.z+vehicle.angularVelocity[2]};
}

void applyVehicleAngularDelta(StorylandRuntimeVehicle& vehicle,float yaw,StorylandNativePoint delta) {
    if(vehicle.nativeRest.sleeping&&(delta.x!=0||delta.y!=0||delta.z!=0))vehicle.nativeRest={};
    const auto rates=VehicleContact::eulerRatesFromAngularVelocity(delta,
        yaw*radians,(vehicle.bodyPitch+vehicle.roadPitch)*radians);
    vehicle.springPitchVelocity+=rates.x;
    vehicle.springRollVelocity+=rates.y;
    vehicle.yawVelocity+=rates.z/radians;
}

void rebaseVehicleMotionHeading(StorylandRuntimeVehicle& vehicle,float oldYaw,float newYaw) {
    const float rotation=(oldYaw-newYaw)*radians;
    const float c=std::cos(rotation),s=std::sin(rotation);
    const float speed=vehicle.speed,lateral=vehicle.lateralSpeed;
    vehicle.speed=c*speed-s*lateral;
    vehicle.lateralSpeed=s*speed+c*lateral;
    const float pitch=(vehicle.bodyPitch+vehicle.roadPitch)*radians;
    const auto angular=VehicleContact::angularVelocityFromEulerRates(
        {vehicle.springPitchVelocity,vehicle.springRollVelocity,vehicle.yawVelocity*radians},
        oldYaw*radians,pitch);
    const auto rates=VehicleContact::eulerRatesFromAngularVelocity(angular,newYaw*radians,pitch);
    vehicle.springPitchVelocity=rates.x;
    vehicle.springRollVelocity=rates.y;
    vehicle.yawVelocity=rates.z/radians;
}

bool vcs039aTurnForce(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& actors,int32_t car,int32_t character,uint32_t random) {
    auto& world=*runtime.missionEnvironment;
    const auto found=world.missionVehicles.find(car);
    if(found==world.missionVehicles.end()||found->second.deleted||!world.vehicleWorldMatrix||
        (runtime.crime.vcs&&!world.characterWorldMatrix))return false;
    const int32_t slot=found->second.spawnedSlot;
    if(slot<0||size_t(slot)>=runtime.vehicles.size()||size_t(slot)>=actors.size())return false;
    auto& vehicle=runtime.vehicles[size_t(slot)];
    if(vehicle.scriptHandle!=car)return false;
    std::array<float,16> vehicleMatrix{},characterMatrix{};
    if(!world.vehicleWorldMatrix(car,vehicleMatrix))return false;
    if(runtime.crime.vcs) {
        if(!world.characterWorldMatrix(character,characterMatrix))return false;
    } else if(character==1) {
        characterMatrix[12]=world.x;characterMatrix[13]=world.y;characterMatrix[14]=world.z;
    } else {
        const auto pedestrian=world.missionCharacters.find(character);
        if(pedestrian==world.missionCharacters.end())return false;
        characterMatrix[12]=pedestrian->second.x;characterMatrix[13]=pedestrian->second.y;
        characterMatrix[14]=pedestrian->second.z;
    }
    const auto& actor=actors[size_t(slot)];
    const auto old=vehicleAngularVelocity(vehicle,actor.yaw);
    std::array<float,3> angular{old.x/StorylandNativePhysicsRate,
        old.y/StorylandNativePhysicsRate,old.z/StorylandNativePhysicsRate};
    const auto before=angular;
    const float turnMass=vehicle.nativeDefinition.turnMass*vehicle.turnMassMultiplier*(vehicle.heavy?5.0f:1.0f);
    const bool playerCharacter=runtime.crime.vcs?character==0:character==1;
    const float characterMass=playerCharacter?runtime.playerMass:StorylandNativePedMass;
    if(!storylandVcs039aTurnVelocity(vehicleMatrix,vehicleCenterOfMass(vehicle),
        {characterMatrix[12],characterMatrix[13],characterMatrix[14]},characterMass,turnMass,random,angular))return false;
    applyVehicleAngularDelta(vehicle,actor.yaw,{(angular[0]-before[0])*StorylandNativePhysicsRate,
        (angular[1]-before[1])*StorylandNativePhysicsRate,(angular[2]-before[2])*StorylandNativePhysicsRate});
    return true;
}

std::array<float,3> vehicleCenterOfMass(const StorylandRuntimeVehicle& vehicle) {
    const bool unbalanced=vehicle.abandonedBody&&!vehicle.hasDriver&&!vehicle.missionDriver&&
        !vehicle.bikeStandingOverride&&!vehicle.bikeBeingPickedUp;
    return StorylandBikeDynamics::centerOfMass(vehicle.nativeDefinition,vehicle.bikeLeanInput,unbalanced);
}

VehicleContact::Body vehicleContactBody(const StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,StorylandNativePoint point,bool fixed=false,
    bool originRelativeSpeed=false) {
    if(fixed)return {};
    const auto& definition=vehicle.nativeDefinition;
    const auto frame=storylandVehicleMeshFrame(definition,{actor.position.x,actor.position.y,actor.position.z},
        actor.yaw,definition.previewMinimumZ,vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,
        vehicle.bodyPitch+vehicle.roadPitch,actor.water);
    const auto nativeFrame=storylandVehicleMatrixProduct(frame,definition.previewRoot);
    const auto center=storylandVehicleTransformPoint(nativeFrame,vehicleCenterOfMass(vehicle));
    const float c=std::cos(actor.yaw*radians),s=std::sin(actor.yaw*radians);
    VehicleContact::Body body{{c*vehicle.speed-s*vehicle.lateralSpeed,s*vehicle.speed+c*vehicle.lateralSpeed,
            vehicleVerticalVelocity(vehicle)},vehicleAngularVelocity(vehicle,actor.yaw),
        {point.x-center[0],point.y-center[1],point.z-center[2]},
        1/std::max(1.0f,vehicle.mass),definition.turnMass>0?
            1/std::max(1.0f,definition.turnMass*vehicle.turnMassMultiplier*(vehicle.heavy?5.0f:1.0f)):0};
    // Native CPhysical point speed uses the model origin; effective mass and
    // turn force use the rotated center of mass.
    body.originArm={point.x-nativeFrame[12],point.y-nativeFrame[13],point.z-nativeFrame[14]};
    body.useOriginArm=originRelativeSpeed;
    return body;
}

void applyVehicleVelocityDelta(StorylandRuntimeVehicle& vehicle,float yaw,
    StorylandNativePoint linear,StorylandNativePoint angular) {
    if(vehicle.nativeRest.sleeping&&StorylandVehicleRest::hasMotion(linear,angular))vehicle.nativeRest={};
    const float c=std::cos(yaw*radians),s=std::sin(yaw*radians);
    vehicle.speed+=c*linear.x+s*linear.y;
    vehicle.lateralSpeed+=c*linear.y-s*linear.x;
    vehicleVerticalVelocity(vehicle)+=linear.z;
    applyVehicleAngularDelta(vehicle,yaw,angular);
}

void applyVehicleImpulse(StorylandRuntimeVehicle& vehicle,float yaw,const VehicleContact::Body& body,
    StorylandNativePoint linear,StorylandNativePoint turn) {
    applyVehicleVelocityDelta(vehicle,yaw,VehicleContact::scale(linear,body.inverseMass),
        VehicleContact::scale(VehicleContact::cross(body.arm,turn),body.inverseTurnMass));
}

void flushVehicleTyreBursts(StorylandPlayTestRuntime& runtime,
    StorylandRuntimeVehicle& vehicle,const StorylandNativeTrafficActor& actor,size_t slot) {
    const uint8_t pending=vehicle.tyres.pendingBursts;
    if(!pending)return;
    const auto& definition=vehicle.nativeDefinition;
    const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,
        vehicle.bodyPitch+vehicle.roadPitch),definition.previewRoot);
    const StorylandNativePoint right{frame[0],frame[1],frame[2]};
    const StorylandNativePoint forward{frame[4],frame[5],frame[6]};
    const auto center=vehicleCenterOfMass(vehicle);
    const StorylandNativePoint centerOffset{
        frame[0]*center[0]+frame[4]*center[1]+frame[8]*center[2],
        frame[1]*center[0]+frame[5]*center[1]+frame[9]*center[2],
        frame[2]*center[0]+frame[6]*center[1]+frame[10]*center[2]};
    const auto arm=VehicleContact::subtract(forward,centerOffset);
    for(size_t wheel=0;wheel<StorylandVehicleTyres::count(definition);++wheel) {
        const uint8_t bit=uint8_t(1u<<wheel);
        if(!(pending&bit)||vehicle.tyreStatus[wheel]!=StorylandVehicleTyres::Burst)continue;
        if(!definition.twoWheels())runtime.statistics["TyresPopped"]+=1;
        StorylandPlayTestSoundEvent sound(StorylandPlayTestSound::VehicleTyrePop);
        sound.vehicle=int(slot);sound.position=actor.position;sound.positioned=true;
        runtime.soundEvents.push_back(sound);
        vehicle.nativeRest={};
        vehicle.vcsTrafficRail.active=false;
        if(runtime.missionEnvironment) {
            const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
            if(found!=runtime.missionEnvironment->missionVehicles.end()&&found->second.scriptStatus==2)
                found->second.scriptStatus=3;
        }
        if(vehicle.tyres.pendingForces&bit) {
            const float multiplier=(definition.twoWheels()?.02f:.03f)*StorylandVehicleStepsPerSecond;
            const float linear=(2.0f*storylandNativeRandomUnit(vehicle.tyres.random)-1.0f)*multiplier;
            const float turn=(2.0f*storylandNativeRandomUnit(vehicle.tyres.random)-1.0f)*multiplier;
            applyVehicleVelocityDelta(vehicle,actor.yaw,VehicleContact::scale(right,linear),
                VehicleContact::scale(VehicleContact::cross(arm,right),turn));
        }
    }
    vehicle.tyres.pendingBursts=vehicle.tyres.pendingForces=0;
}

void recordVehicleContactImpulse(StorylandRuntimeVehicle& vehicle,float impulse,
    const StorylandNativePoint& normal,bool genuine=true) {
    if(vehicle.nativeRest.sleeping&&std::isfinite(impulse)&&impulse>0)vehicle.nativeRest={};
    const auto& definition=vehicle.nativeDefinition;
    if(definition.domain==StorylandVehicleDomain::Road&&std::isfinite(impulse)&&impulse>0)
        vehicle.roadContactDeltaSpeed=std::max(vehicle.roadContactDeltaSpeed,
            impulse/std::max(1.0f,vehicle.mass));
    if(definition.twoWheels()&&vehicle.canBeDamaged&&
        impulse>20.0f*StorylandNativePhysicsRate)vehicle.bikeStandingOverride=false;
    const bool riderVehicle=genuine&&(definition.vcsJetSki()||definition.twoWheels());
    if(!riderVehicle||!std::isfinite(impulse)||impulse<=0||
        !std::isfinite(normal.x)||!std::isfinite(normal.y)||!std::isfinite(normal.z))return;
    const float nativeImpulse=impulse/StorylandNativePhysicsRate;
    if(nativeImpulse>vehicle.vcsJetSkiContactImpulse) {
        vehicle.vcsJetSkiContactImpulse=nativeImpulse;
        vehicle.vcsJetSkiContactNormal={normal.x,normal.y,normal.z};
    }
}

VehicleContact::Body vehicleBodyAtContact(const StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,const StorylandNativeContact& contact) {
    const auto current=vehicleContactBody(vehicle,actor,contact.point,false,true);
    if(!contact.bodyPositionValid&&!contact.bodyYawValid)return current;
    auto contactActor=actor;
    if(contact.bodyPositionValid)contactActor.position=contact.bodyPosition;
    if(contact.bodyYawValid)contactActor.yaw=contact.bodyYaw;
    auto body=vehicleContactBody(vehicle,contactActor,contact.point,false,true);
    body.velocity=current.velocity;
    body.angularVelocity=current.angularVelocity;
    return body;
}

VehicleContact::Impact applyVehicleWorldImpulse(StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,const StorylandNativeContact& contact,float seconds=0) {
    if(!contact.valid)return {};
    const auto normal=VehicleContact::unit(contact.normal);
    if(VehicleContact::dot(normal,normal)<.5f)return {};
    auto body=vehicleBodyAtContact(vehicle,actor,contact);
    if(contact.approximate) {body.arm={};body.originArm={};}
    const auto& definition=vehicle.nativeDefinition;
    const float up=std::cos((vehicle.bodyRoll-vehicle.roadRoll)*radians)*
        std::cos((vehicle.bodyPitch+vehicle.roadPitch)*radians);
    VehicleContact::Impact hit;
    if(definition.domain==StorylandVehicleDomain::Road) {
        VehicleContact::StaticRoadImpactParameters parameters;
        parameters.seconds=seconds;
        parameters.upZ=up;
        parameters.twoWheels=definition.twoWheels();
        parameters.abandonedOrWrecked=vehicle.abandonedBody||vehicle.wrecked;
        parameters.inWater=vehicle.water.immersion>0;
        parameters.staticBuildingOrInfinite=contact.staticBuildingOrInfinite;
        vehicle.hitStaticWallThisFrame=vehicle.hitStaticWallThisFrame||contact.staticBuildingOrInfinite;
        parameters.hasHitWall=vehicle.hitStaticWallThisFrame;
        VehicleContact::RoadImpactAccumulator accumulator;
        StorylandNativePoint frictionVelocity{},frictionAngular{};
        const size_t contactCount=std::max<size_t>(1,contact.roadContacts.size());
        const auto accumulate=[&](const StorylandNativeContactPoint& point) {
            const auto direction=VehicleContact::unit(point.normal);
            if(VehicleContact::dot(direction,direction)<.5f)return;
            auto atPoint=body;
            const auto offset=VehicleContact::subtract(point.point,contact.point);
            atPoint.arm=VehicleContact::add(body.arm,offset);
            atPoint.originArm=VehicleContact::add(body.originArm,offset);
            auto response=VehicleContact::staticRoadImpact(atPoint,direction,parameters);
            response.hit.point=point.point;
            accumulator.addContact(atPoint,direction,response);
            if(response.hit.impulse<=0)return;
            const float adhesion=definition.hasNativeSurfaceAdhesion?
                VehicleContact::roadBodyAdhesiveLimit(definition.surfaceAdhesion,
                    point.surfaceA,point.surfaceB,up,vehicle.wrecked,response.hit.impulse,
                    !definition.vcsModelLayout&&definition.modelId==169)/float(contactCount):0.0f;
            // The normal response is accumulated separately from the friction
            // response. Later friction contacts see preceding friction deltas.
            atPoint.velocity=VehicleContact::add(atPoint.velocity,frictionVelocity);
            atPoint.angularVelocity=VehicleContact::add(atPoint.angularVelocity,frictionAngular);
            const auto friction=VehicleContact::staticBodyFriction(atPoint,direction,adhesion,
                seconds,point.surfaceA,point.surfaceB);
            frictionVelocity=VehicleContact::add(frictionVelocity,
                VehicleContact::scale(friction.impulse,atPoint.inverseMass));
            frictionAngular=VehicleContact::add(frictionAngular,VehicleContact::scale(
                VehicleContact::cross(atPoint.arm,friction.impulse),atPoint.inverseTurnMass));
            if(friction.sparkCount&&friction.tangentialSpeed>vehicle.bodyScrapeSpeed) {
                vehicle.bodyScrapeSpeed=friction.tangentialSpeed;
                vehicle.bodyScrapePosition=point.point;
                vehicle.bodyScrapeVelocity=friction.sparkVelocity;
            }
        };
        if(contact.roadContacts.empty())accumulate({contact.point,normal,contact.penetration,
            contact.surfaceA,contact.surfaceB});
        else for(const auto& point:contact.roadContacts)accumulate(point);
        hit=accumulator.strongest;
        applyVehicleVelocityDelta(vehicle,actor.yaw,
            VehicleContact::add(accumulator.averageLinear(),frictionVelocity),
            VehicleContact::add(accumulator.averageAngular(),frictionAngular));
        // Damage/ejection retain the strongest real collision, not a summed
        // impulse from every overlapping sphere.
        recordVehicleContactImpulse(vehicle,hit.impulse,accumulator.strongestNormal,!contact.approximate);
    } else {
        hit=VehicleContact::impact(body,{},normal);
        hit.point=contact.point;
        const auto impulse=VehicleContact::scale(normal,hit.impulse);
        applyVehicleImpulse(vehicle,actor.yaw,body,impulse,impulse);
    }
    if(definition.domain!=StorylandVehicleDomain::Road)
        recordVehicleContactImpulse(vehicle,hit.impulse,normal,!contact.approximate);
    vehicle.bodyContact=true;
    vehicle.pendingBodyImpact=true;
    return hit;
}

VehicleContact::Impact applyVehicleNativeObjectImpulse(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,const StorylandNativeContact& contact,int32_t vehicleSlot,
    float seconds=0) {
    if(!runtime.missionEnvironment||world.scriptEnvironment!=runtime.missionEnvironment)
        return applyVehicleWorldImpulse(vehicle,actor,contact,seconds);
    if(!contact.valid)return {};
    const auto normal=VehicleContact::unit(contact.normal);
    if(VehicleContact::dot(normal,normal)<.5f)return {};
    const auto first=vehicleBodyAtContact(vehicle,actor,contact);
    const auto impactIdentity=[&]() -> uint64_t {
        if(vehicleSlot<0||size_t(vehicleSlot)>=runtime.vehicles.size()||
            &runtime.vehicles[size_t(vehicleSlot)]!=&vehicle)return 0;
        auto& sweep=vehicle.pedestrianSweep;
        if(!sweep.identity||sweep.model!=vehicle.nativeDefinition.modelId) {
            if(!runtime.nextVehiclePedContactIdentity)++runtime.nextVehiclePedContactIdentity;
            sweep.identity=runtime.nextVehiclePedContactIdentity++;
            if(!runtime.nextVehiclePedContactIdentity)++runtime.nextVehiclePedContactIdentity;
            sweep.model=vehicle.nativeDefinition.modelId;
        }
        return sweep.identity;
    };
    if(contact.scriptObjectHandle>=0) {
        auto& objects=runtime.missionEnvironment->objects;
        const auto found=std::find_if(objects.begin(),objects.end(),[&](const auto& object) {
            return object.handle==contact.scriptObjectHandle;
        });
        if(found!=objects.end()&&found->dynamic&&found->collisionEnabled&&!found->positionFrozen&&
            !found->damage.disableMoveForce&&found->attachedCharacter<0&&found->attachedVehicle<0&&
            std::isfinite(found->damage.mass)&&found->damage.mass>0&&
            std::isfinite(found->damage.turnMass)&&found->damage.turnMass>0&&
            std::all_of(found->velocity.begin(),found->velocity.end(),[](float value){return std::isfinite(value);})&&
            std::all_of(found->rotationVelocity.begin(),found->rotationVelocity.end(),[](float value){return std::isfinite(value);})) {
            VehicleContact::Body second;
            second.velocity={found->velocity[0],found->velocity[1],found->velocity[2]};
            second.angularVelocity={found->rotationVelocity[0],found->rotationVelocity[1],found->rotationVelocity[2]};
            second.arm={contact.point.x-found->x,contact.point.y-found->y,contact.point.z-found->z};
            second.inverseMass=1.0f/found->damage.mass;
            second.inverseTurnMass=found->damage.disableTurnForce?0.0f:1.0f/found->damage.turnMass;
            second.elasticity=std::clamp(found->damage.elasticity,0.0f,1.0f);
            auto hit=VehicleContact::impact(first,second,normal);
            hit.point=contact.point;
            // The prop can still be overlapping while moving away. Let it
            // separate from this vehicle even when no new impulse is needed.
            found->nativeImpactVehicleSlot=vehicleSlot;
            found->nativeImpactVehicleIdentity=impactIdentity();
            vehicle.bodyContact=true;
            vehicle.pendingBodyImpact=true;
            if(found->recordsCollisions) {
                found->collided=true;
                if(vehicle.scriptHandle>=0&&found->collidedVehicles.size()<6&&
                    std::find(found->collidedVehicles.begin(),found->collidedVehicles.end(),vehicle.scriptHandle)==found->collidedVehicles.end())
                    found->collidedVehicles.push_back(vehicle.scriptHandle);
            }
            if(hit.impulse>0&&std::isfinite(hit.impulse)) {
                const auto impulse=VehicleContact::scale(normal,hit.impulse);
                applyVehicleImpulse(vehicle,actor.yaw,first,impulse,impulse);
                const auto linear=VehicleContact::subtract(second.velocity,
                    VehicleContact::scale(impulse,second.inverseMass));
                const auto angular=VehicleContact::subtract(second.angularVelocity,
                    VehicleContact::scale(VehicleContact::cross(second.arm,impulse),second.inverseTurnMass));
                found->velocity={linear.x,linear.y,linear.z};
                found->rotationVelocity={angular.x,angular.y,angular.z};
                recordVehicleContactImpulse(vehicle,hit.impulse,normal,!contact.approximate);
            }
            return hit;
        }
    }
    if(contact.nativeInstance>=world.instances.size())return applyVehicleWorldImpulse(vehicle,actor,contact,seconds);
    const auto staticHit=VehicleContact::impact(first,{},normal);
    auto* object=storylandUprootNativeObject(*runtime.missionEnvironment,world,contact.nativeInstance,
        staticHit.impulse/StorylandNativePhysicsRate,vehicleSlot,runtime.cheats.halloween);
    if(!object)return applyVehicleWorldImpulse(vehicle,actor,contact,seconds);
    object->nativeImpactVehicleIdentity=impactIdentity();
    VehicleContact::Body second;
    second.arm={contact.point.x-object->x,contact.point.y-object->y,contact.point.z-object->z};
    second.inverseMass=1.0f/object->damage.mass;
    second.inverseTurnMass=object->damage.disableTurnForce?0.0f:1.0f/object->damage.turnMass;
    second.elasticity=object->damage.elasticity;
    auto hit=VehicleContact::impact(first,second,normal);
    hit.point=contact.point;
    const auto impulse=VehicleContact::scale(normal,hit.impulse);
    applyVehicleImpulse(vehicle,actor.yaw,first,impulse,impulse);
    const auto linear=VehicleContact::scale(impulse,-second.inverseMass);
    const auto angular=VehicleContact::scale(VehicleContact::cross(second.arm,impulse),-second.inverseTurnMass);
    object->velocity={linear.x,linear.y,linear.z};
    object->rotationVelocity={angular.x,angular.y,angular.z};
    recordVehicleContactImpulse(vehicle,hit.impulse,normal,!contact.approximate);
    return hit;
}

void resolveVehicleBodyMovement(StorylandRuntimeVehicle& vehicle, StorylandNativeTrafficActor& actor,
    const StorylandNativePoint& previous, const StorylandNativeMoveResult& movement,float seconds=0,
    StorylandPlayTestRuntime* runtime=nullptr,const StorylandNativeWorld* world=nullptr,int32_t vehicleSlot=-1) {
    actor.position=movement.clear?movement.position:previous;
    if(!movement.contact.valid)return;
    if(runtime&&world)
        applyVehicleNativeObjectImpulse(*runtime,*world,vehicle,actor,movement.contact,vehicleSlot,seconds);
    else
        applyVehicleWorldImpulse(vehicle,actor,movement.contact,seconds);
}

StorylandNativeBody vehicleBody(const StorylandRuntimeVehicle& vehicle,float yaw);
void settleAbandonedBikeMotion(StorylandRuntimeVehicle& vehicle,const StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld& world);

bool usesNativeVehicleSuspension(const StorylandVehicleDefinition& definition) {
    return definition.domain==StorylandVehicleDomain::Road&&definition.hasNativeHandling&&
        definition.hasNativeSuspension&&definition.suspensionForce>0&&
        definition.physicalWheels().size()==4;
}

void advanceVehicleVerticalDrift(StorylandRuntimeVehicle& vehicle,StorylandNativePoint& position,
    float seconds) {
    vehicle.nativeVerticalDrift=0;
    if(vehicle.positionFrozen||!usesNativeVehicleSuspension(vehicle.nativeDefinition)||
        !(seconds>0)||!std::isfinite(seconds))return;
    const float distance=vehicleVerticalVelocity(vehicle)*seconds;
    if(!std::isfinite(distance))return;
    position.z+=distance;
    vehicle.nativeVerticalDrift=distance;
}

void retainVehicleVerticalDrift(StorylandRuntimeVehicle& vehicle,
    const StorylandNativePoint& previous,const StorylandNativePoint& resolved) {
    const float drift=vehicle.nativeVerticalDrift;
    const float travelled=resolved.z-previous.z;
    if(!std::isfinite(travelled)) {vehicle.nativeVerticalDrift=0;return;}
    vehicle.nativeVerticalDrift=drift>=0?std::clamp(travelled,0.0f,drift):
        std::clamp(travelled,drift,0.0f);
}

bool vehicleHasDrivenWheelContact(const StorylandRuntimeVehicle& vehicle) {
    const auto& definition=vehicle.nativeDefinition;
    if(vehicle.contactsValid&&definition.nativeType==0)
        return StorylandVcsVehicleContactTimers::contactCounts(
            vehicle.wheelContactTimers,definition.driveType).driven>0;
    if(vehicle.contactsValid&&definition.twoWheels())
        return StorylandVcsVehicleContactTimers::bikeRearWheelContact(vehicle.wheelContactTimers);
    return storylandVehicleDriveGrip(definition,vehicle.wheelContacts,
        vehicle.grounded,vehicle.contactsValid)>0;
}

bool vehicleAttachedToRope(const StorylandPlayTestRuntime& runtime,const StorylandRuntimeVehicle& vehicle) {
    if(!runtime.missionEnvironment||vehicle.scriptHandle<0)return false;
    const auto& ropes=runtime.missionEnvironment->vehicleRopes;
    return std::any_of(ropes.begin(),ropes.end(),
        [&](const auto& entry){return entry.second.attachedVehicle==vehicle.scriptHandle;});
}

void updateVehicleRoadReference(StorylandRuntimeVehicle& vehicle,float pitch,float roll) {
    if(usesNativeVehicleSuspension(vehicle.nativeDefinition)) {
        if(!vehicle.grounded)return;
        vehicle.bodyPitch+=vehicle.roadPitch-pitch;
        vehicle.bodyRoll+=roll-vehicle.roadRoll;
    }
    vehicle.roadPitch=pitch;
    vehicle.roadRoll=roll;
}

void updateVehicleWheelContacts(StorylandRuntimeVehicle& vehicle,StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld& world,float seconds,bool playerControlled=false,
    float gravity=StorylandGravityPerSecond,bool riderBalancing=false,
    StorylandPlayTestRuntime* runtime=nullptr,int32_t vehicleSlot=-1) {
    const auto& definition=vehicle.nativeDefinition;
    vehicle.contactsValid=false;
    if(!std::isfinite(seconds)||seconds<0)return;
    // A floor/ceiling response can remove the predicted vertical velocity.
    // Only its surviving component was already integrated; subtracting a
    // stopped component would reverse the accepted landing/ceiling contact.
    const float continuedDrift=seconds>0?vehicleVerticalVelocity(vehicle)*seconds:0;
    const float integratedVerticalDistance=vehicle.nativeVerticalDrift>0&&continuedDrift>0?
        std::min(vehicle.nativeVerticalDrift,continuedDrift):
        vehicle.nativeVerticalDrift<0&&continuedDrift<0?
            std::max(vehicle.nativeVerticalDrift,continuedDrift):0;
    if(seconds>0||vehicle.positionFrozen)vehicle.nativeVerticalDrift=0;
    if(seconds>0&&!playerControlled)
        vehicle.bikeLeanInput=StorylandBikeDynamics::leanInput(vehicle.bikeLeanInput,0,seconds);
    const auto& wheels=definition.physicalWheels();
    if(!definition.hasNativeSuspension||wheels.size()!=4||actor.water) {
        vehicle.nativeVerticalDrift=0;
        vehicle.wheelContactHistoryValid={};
        return;
    }
    vehicle.contactsValid=true;
    const bool retainNativeContact=definition.twoWheels()||definition.nativeType==0;
    const bool physical=usesNativeVehicleSuspension(definition);
    bool waterStep=false;
    if(physical&&seconds>0&&!vehicle.positionFrozen) {
        const float velocity=vehicleVerticalVelocity(vehicle);
        vehicle.suspensionVelocity=velocity;
        vehicle.verticalSpeed=velocity;
        waterStep=applyVehicleWater(vehicle,actor.position,world,seconds,gravity,false,actor.yaw,
            false,integratedVerticalDistance);
        if(waterStep)vehicle.suspensionVelocity=vehicle.verticalSpeed;
    }
    vehicle.suspensionAnchorZ=actor.position.z;vehicle.suspensionAnchorValid=true;
    const unsigned steps=std::max(1u,unsigned(std::ceil(seconds/.02f)));
    const float dt=seconds/steps,mass=std::max(1.0f,definition.mass*vehicle.massMultiplier*(vehicle.heavy?3.0f:1.0f)),inertia=std::max(1.0f,definition.turnMass*vehicle.turnMassMultiplier*(vehicle.heavy?5.0f:1.0f));
    StorylandVehicleTyres::advanceSuspension(vehicle.tyres,vehicle.tyreStatus,
        definition.twoWheels(),roadVehicleForwardSpeed(vehicle),seconds);
    for(unsigned step=0;step<steps;++step) {
        const auto frame=storylandVehicleMeshFrame(definition,{actor.position.x,actor.position.y,actor.position.z},
            actor.yaw,definition.previewMinimumZ,vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,
            vehicle.bodyPitch+vehicle.roadPitch);
        const auto nativeFrame=storylandVehicleMatrixProduct(frame,definition.previewRoot);
        const StorylandNativePoint forward{nativeFrame[4],nativeFrame[5],nativeFrame[6]};
        const StorylandNativePoint right{nativeFrame[0],nativeFrame[1],nativeFrame[2]};
        const StorylandNativePoint up{nativeFrame[8],nativeFrame[9],nativeFrame[10]};
        if(definition.twoWheels()&&vehicle.bikeStandingOverride&&
            (playerControlled||riderBalancing||vehicle.hasDriver||vehicle.missionDriver||
             std::fabs(right.z)>.35f||std::fabs(forward.z)>.5f))
            vehicle.bikeStandingOverride=false;
        std::array<StorylandNativePoint,4> normals{},axes{},dampingAxes{},arms{},originArms{};
        std::array<float,4> speeds{};
        const auto center=storylandVehicleTransformPoint(nativeFrame,vehicleCenterOfMass(vehicle));
        bool contact=false;
        const float headingCosine=std::cos(actor.yaw*radians);
        const float headingSine=std::sin(actor.yaw*radians);
        const auto pointSpeed=[&](size_t i) {
            const auto& r=originArms[i];
            const auto omega=vehicleAngularVelocity(vehicle,actor.yaw);
            return StorylandNativePoint{
                headingCosine*vehicle.speed-headingSine*vehicle.lateralSpeed+omega.y*r.z-omega.z*r.y,
                headingSine*vehicle.speed+headingCosine*vehicle.lateralSpeed+omega.z*r.x-omega.x*r.z,
                vehicle.suspensionVelocity+omega.x*r.y-omega.y*r.x};
        };
        const auto projection=[](StorylandNativePoint a,StorylandNativePoint b) {return a.x*b.x+a.y*b.y+a.z*b.z;};
        const auto apply=[&](size_t i,StorylandNativePoint direction,float impulse) {
            const auto& r=arms[i];
            const StorylandNativePoint force{direction.x*impulse,direction.y*impulse,direction.z*impulse};
            const StorylandNativePoint torque{r.y*force.z-r.z*force.y,r.z*force.x-r.x*force.z,r.x*force.y-r.y*force.x};
            vehicle.speed+=(headingCosine*force.x+headingSine*force.y)/mass;
            vehicle.lateralSpeed+=(headingCosine*force.y-headingSine*force.x)/mass;
            vehicle.suspensionVelocity+=force.z/mass;
            applyVehicleAngularDelta(vehicle,actor.yaw,VehicleContact::scale(torque,1/inertia));
        };
        for(size_t i=0;i<wheels.size()&&i<4;++i) {
            const auto& wheel=wheels[i];auto top=wheel.previewPivot,bottom=wheel.previewPivot;
            top[2]=wheel.upperZ+definition.previewRoot[14];bottom[2]=wheel.lowerZ+definition.previewRoot[14];
            const auto from=storylandVehicleTransformPoint(frame,top),to=storylandVehicleTransformPoint(frame,bottom);
            axes[i]=VehicleContact::unit({to[0]-from[0],to[1]-from[1],to[2]-from[2]});
            const size_t tyre=definition.twoWheels()?i/2:i;
            const bool missing=vehicle.tyreStatus[tyre]==StorylandVehicleTyres::Missing;
            uint8_t surface=0;const float fraction=missing?1.0f:
                storylandTraceNativeVehicleGround(world,{from[0],from[1],from[2]},
                    {to[0],to[1],to[2]},surface,&normals[i]);
            if(missing) {
                vehicle.wheelContactHistoryValid[i]=false;
                vehicle.wheelContactTimers[i]=0;
            }
            storylandDebugRoadProbes().record({from[0],from[1],from[2]},{to[0],to[1],to[2]},fraction);
            vehicle.wheelLineFractions[i]=fraction;
            vehicle.wheelContacts[i]=fraction<1;contact|=vehicle.wheelContacts[i];
            if(vehicle.wheelContacts[i]||!retainNativeContact) {
                vehicle.wheelContactPoints[i]={from[0]+(to[0]-from[0])*fraction,
                    from[1]+(to[1]-from[1])*fraction,from[2]+(to[2]-from[2])*fraction};
                vehicle.wheelContactNormals[i]=normals[i];vehicle.wheelSurfaces[i]=surface;
                vehicle.wheelContactHistoryValid[i]=vehicle.wheelContacts[i]&&
                    std::isfinite(normals[i].x)&&std::isfinite(normals[i].y)&&
                    std::isfinite(normals[i].z)&&VehicleContact::dot(normals[i],normals[i])>0.25f;
            } else if(vehicle.wheelContactHistoryValid[i]) {
                const StorylandNativePoint rayStart{from[0],from[1],from[2]};
                const StorylandNativePoint rayEnd{to[0],to[1],to[2]};
                const float speed=std::hypot(vehicle.speed,vehicle.lateralSpeed,
                    vehicleVerticalVelocity(vehicle));
                if(!StorylandVcsVehicleContactTimers::retainedContactNearby(
                    vehicle.wheelContactPoints[i],rayStart,rayEnd,speed))
                    vehicle.wheelContactHistoryValid[i]=false;
            }
            vehicle.wheelSpringRatios[i]=StorylandVehicleTyres::springRatio(
                storylandVehicleSpringRatio(wheel,fraction),wheel,vehicle.tyreStatus[tyre],
                vehicle.tyres.reducedRadius[tyre]);
            dampingAxes[i]=storylandVehicleDampingDirection(axes[i],normals[i],
                vehicle.wheelSpringRatios[i]);
            arms[i]={from[0]+(to[0]-from[0])*fraction-center[0],from[1]+(to[1]-from[1])*fraction-center[1],
                from[2]+(to[2]-from[2])*fraction-center[2]};
            originArms[i]={from[0]+(to[0]-from[0])*fraction-nativeFrame[12],
                from[1]+(to[1]-from[1])*fraction-nativeFrame[13],
                from[2]+(to[2]-from[2])*fraction-nativeFrame[14]};
            vehicle.wheelSpringImpulses[i]=vehicle.wheelDampingImpulses[i]=0;
        }
        if(retainNativeContact) {
            StorylandVcsVehicleContactTimers::advanceAll(vehicle.wheelContactTimers,
                vehicle.wheelLineFractions,dt*StorylandVehicleStepsPerSecond);
            for(size_t i=0;i<4;++i) {
                if(!vehicle.wheelContacts[i]&&!vehicle.wheelContactHistoryValid[i])
                    vehicle.wheelContactTimers[i]=0;
                if(vehicle.wheelContactTimers[i]<=0)
                    vehicle.wheelContactHistoryValid[i]=false;
            }
        }
        if(vehicle.positionFrozen||seconds<=0)continue;
        const auto averageNormal=StorylandBikeDynamics::averageContactNormal(
            vehicle.wheelContactNormals,vehicle.wheelContactTimers,up);
        // Player entry clears the ambient driver flags; the seated rider still balances the bike.
        const bool balancedBike=playerControlled||riderBalancing||vehicle.hasDriver||vehicle.missionDriver;
        if(physical&&!waterStep) {
            vehicle.grounded=contact;
            vehicle.verticalSpeed=vehicle.suspensionVelocity;
        }
        if(definition.twoWheels()&&definition.hasNativeBikeDynamics&&
            (balancedBike||vehicle.bikeBeingPickedUp||vehicle.bikeStandingOverride)) {
            const bool front=vehicle.wheelContactTimers[0]>0||vehicle.wheelContactTimers[1]>0;
            const bool rear=vehicle.wheelContactTimers[2]>0||vehicle.wheelContactTimers[3]>0;
            const auto angularDamping=StorylandBikeDynamics::angularDampingDelta(definition,
                vehicleAngularVelocity(vehicle,actor.yaw),forward,right,front,rear,dt);
            applyVehicleAngularDelta(vehicle,actor.yaw,angularDamping);
            if(playerControlled&&!vehicle.bodyContact) {
                const auto balance=StorylandBikeDynamics::balance(definition,forward.z,
                    std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)),
                    vehicle.steeringAngle*radians,
                    vehicle.bikeLeanInput,vehicle.throttle,vehicle.braking,vehicle.handbrake,front,rear,dt);
                const auto lateBalance=StorylandBikeDynamics::balance(definition,forward.z,
                    std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)),
                    vehicle.steeringAngle*radians,0,vehicle.throttle,
                    vehicle.braking,vehicle.handbrake,front,rear,dt);
                applyVehicleAngularDelta(vehicle,actor.yaw,VehicleContact::add(
                    VehicleContact::scale(right,balance.pitch-lateBalance.pitch),
                    VehicleContact::scale(up,balance.yaw-lateBalance.yaw)));
            }
        }
        for(size_t visual=0;visual<definition.wheels.size()&&visual<4;++visual) {
            const size_t line=definition.twoWheels()?
                StorylandVcsVehicleContactTimers::bikeSelectedContactLine(vehicle.wheelLineFractions,visual):visual;
            const float ratio=vehicle.wheelSpringRatios[line];
            const float target=storylandVehicleWheelTarget(wheels[line],ratio);
            vehicle.wheelPositions[visual]=storylandVehicleWheelFollow(vehicle.wheelPositions[visual],
                target,dt);
        }
        if(!physical)continue;
        if(waterStep) {
            vehicle.bodyPitch=std::remainder(vehicle.bodyPitch+vehicle.springPitchVelocity*dt/radians,360.0f);
            vehicle.bodyRoll=std::remainder(vehicle.bodyRoll+vehicle.springRollVelocity*dt/radians,360.0f);
            continue;
        }
        vehicle.suspensionVelocity-=gravity*dt;
        for(size_t i=0;i<wheels.size()&&i<4;++i)if(vehicle.wheelContacts[i]) {
            const auto& wheel=wheels[i];
            vehicle.wheelSpringImpulses[i]=storylandNativeSpringImpulse(mass,definition.suspensionForce,
                vehicle.wheelSpringRatios[i],wheel.front?definition.suspensionBias:1-definition.suspensionBias,dt);
            const auto direction=storylandVehicleSpringDirection(axes[i],normals[i],
                definition.twoWheels());
            apply(i,direction,vehicle.wheelSpringImpulses[i]);
        }
        // Native damping snapshots contact speeds after all spring impulses.
        for(size_t i=0;i<wheels.size()&&i<4;++i)
            speeds[i]=projection(pointSpeed(i),dampingAxes[i]);
        for(size_t i=0;i<wheels.size()&&i<4;++i)if(vehicle.wheelContacts[i]) {
            const auto& r=arms[i];const auto& n=dampingAxes[i];
            const float crossX=r.y*n.z-r.z*n.y,crossY=r.z*n.x-r.x*n.z,crossZ=r.x*n.y-r.y*n.x;
            const float effective=1/(1/mass+(crossX*crossX+crossY*crossY+crossZ*crossZ)/inertia);
            const float impulse=storylandNativeSpringDamping(definition.suspensionDamping,vehicle.wheelSpringImpulses[i],
                speeds[i],projection(pointSpeed(i),n),effective,dt);
            vehicle.wheelDampingImpulses[i]=impulse;apply(i,n,impulse);
        }
        if(definition.twoWheels()&&definition.hasNativeBikeDynamics) {
            StorylandBikeDynamics::VisualLeanInput lean;
            lean.current=vehicle.bikeVisualLean;
            lean.tyreAcceleration={vehicle.bikeTyreAccelerationWorld[0],
                vehicle.bikeTyreAccelerationWorld[1],vehicle.bikeTyreAccelerationWorld[2]};
            lean.forward=forward;lean.right=right;lean.averageNormal=averageNormal;
            lean.steeringRadians=vehicle.bikeRawSteeringAngle*radians;
            lean.hasContact=std::any_of(vehicle.wheelContactTimers.begin(),vehicle.wheelContactTimers.end(),
                [](float timer){return timer>0;});
            lean.balancedByRider=balancedBike;lean.beingPickedUp=vehicle.bikeBeingPickedUp;
            lean.standing=vehicle.bikeStandingOverride;lean.frontTyreBurst=vehicle.tyreStatus[0]==1;
            vehicle.bikeVisualLean=StorylandBikeDynamics::visualLean(definition,lean,dt);
            const auto upright=StorylandBikeDynamics::uprightAngularDelta(right,forward,averageNormal,
                balancedBike,vehicle.bikeBeingPickedUp,vehicle.bikeStandingOverride,dt);
            applyVehicleAngularDelta(vehicle,actor.yaw,upright);
            if(playerControlled&&!vehicle.bodyContact&&
                (balancedBike||vehicle.bikeBeingPickedUp||vehicle.bikeStandingOverride)) {
                const bool front=vehicle.wheelContactTimers[0]>0||vehicle.wheelContactTimers[1]>0;
                const bool rear=vehicle.wheelContactTimers[2]>0||vehicle.wheelContactTimers[3]>0;
                const auto lateBalance=StorylandBikeDynamics::balance(definition,forward.z,
                    std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)),
                    vehicle.steeringAngle*radians,0,vehicle.throttle,
                    vehicle.braking,vehicle.handbrake,front,rear,dt);
                applyVehicleAngularDelta(vehicle,actor.yaw,VehicleContact::add(
                    VehicleContact::scale(right,lateBalance.pitch),VehicleContact::scale(up,lateBalance.yaw)));
            }
        }
        vehicle.bodyPitch=std::remainder(vehicle.bodyPitch+vehicle.springPitchVelocity*dt/radians,360.0f);
        vehicle.bodyRoll=std::remainder(vehicle.bodyRoll+vehicle.springRollVelocity*dt/radians,360.0f);
        // The chassis has one vertical velocity in contact and in flight.
        // Road-anchor rebasing below changes its representation, not its motion.
        vehicle.verticalSpeed=vehicle.suspensionVelocity;
        const auto previous=actor.position;
        auto next=previous;
        // Native road motion sweeps the complete XYZ velocity. The host keeps
        // force substeps here, so consume only drift already accepted by that
        // sweep; new spring, gravity and collision velocity still moves the body.
        next.z+=vehicle.suspensionVelocity*dt-integratedVerticalDistance/float(steps);
        if(vehicle.collisionEnabled) {
            const auto movement=storylandMoveNativeBody(world,previous,next,vehicleBody(vehicle,actor.yaw));
            resolveVehicleBodyMovement(vehicle,actor,previous,movement,dt,runtime,&world,vehicleSlot);
            vehicle.suspensionVelocity=vehicleVerticalVelocity(vehicle);
        } else actor.position=next;
        vehicle.verticalSpeed=vehicle.suspensionVelocity;
        if(contact)storylandUpdateVehicleWheelContactPose(vehicle,actor);
        // Keep the physical orientation through wheelies, stoppies and rolls.
        vehicle.bodyPitch=std::remainder(vehicle.bodyPitch,360.0f);
        vehicle.bodyRoll=std::remainder(vehicle.bodyRoll,360.0f);
    }
    if(physical&&seconds>0&&!vehicle.positionFrozen&&!waterStep) {
        const auto springImpulses=vehicle.wheelSpringImpulses;
        const auto dampingImpulses=vehicle.wheelDampingImpulses;
        // Publish contacts at the integrated pose without a second force step.
        updateVehicleWheelContacts(vehicle,actor,world,0,playerControlled,gravity,riderBalancing,runtime,vehicleSlot);
        vehicle.wheelSpringImpulses=springImpulses;
        vehicle.wheelDampingImpulses=dampingImpulses;
        vehicle.grounded=std::any_of(vehicle.wheelContacts.begin(),vehicle.wheelContacts.end(),
            [](bool contact){return contact;});
        if(vehicle.grounded) {
            const auto support=storylandMeasureWheelGround(definition,
                {actor.position.x,actor.position.y,actor.position.z},actor.yaw,vehicle.suspension,
                vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
                vehicle.wheelPositions,
                [&](float x,float y,float centerZ,float radius,float& height,std::array<float,3>& planeNormal) {
                    const StorylandNativePoint top{x,y,centerZ+radius+.65f};
                    const StorylandNativePoint bottom{x,y,centerZ-radius-1.65f};
                    uint8_t surface=0;StorylandNativePoint normal{};
                    const float fraction=storylandTraceNativeVehicleGround(world,top,bottom,surface,&normal);
                    if(!(fraction>=0&&fraction<1))return false;
                    height=top.z+(bottom.z-top.z)*fraction;
                    planeNormal={normal.x,normal.y,normal.z};
                    return true;
                },vehicle.wheelRotation,vehicle.rearWheelRotation,vehicle.steeringAngle,
                vehicle.tyreStatus,vehicle.handbrake,vehicle.bikeVisualLean);
            if(support.valid) {
                vehicle.suspension+=actor.position.z-support.targetPositionZ;
                actor.position.z=support.targetPositionZ;
            }
        }
        vehicle.verticalSpeed=vehicle.suspensionVelocity;
        vehicle.suspensionAnchorZ=actor.position.z;
        settleAbandonedBikeMotion(vehicle,actor,world);
    }
}

void applyVehicleTyreForces(StorylandRuntimeVehicle& vehicle,const StorylandNativeTrafficActor& actor,
    float thrust,float brake,float wetRoads,float dt,bool burnout=false,bool playerControlled=false,
    unsigned controllerMode=0,bool christmas=false,float gripScale=1.0f) {
    if(!(dt>0)||!std::isfinite(dt))return;
    const auto& definition=vehicle.nativeDefinition;
    const bool bike=definition.twoWheels();
    const bool vcs=definition.vcsModelLayout;
    const bool automobile=definition.nativeType==0;
    const bool wheelSupport=vehicle.grounded||((bike||automobile)&&vehicle.contactsValid&&
        definition.hasNativeSuspension&&definition.physicalWheels().size()==4);
    const size_t count=std::min(definition.wheels.size(),bike?size_t(2):size_t(4));
    StorylandVehicleTyres::advanceLateral(vehicle.tyres,vehicle.tyreStatus,bike,dt);
    const unsigned steps=std::max(1u,unsigned(std::ceil(dt/.02f)));
    const float nativeStep=dt/steps*StorylandVehicleStepsPerSecond;
    const float priorLateral=vehicle.lateralSpeed;
    const float headingCosine=std::cos(actor.yaw*radians),headingSine=std::sin(actor.yaw*radians);
    const StorylandNativePoint priorVelocity{
        headingCosine*vehicle.speed-headingSine*vehicle.lateralSpeed,
        headingSine*vehicle.speed+headingCosine*vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)};
    const auto physicalFrame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch),
        definition.previewRoot);
    const StorylandNativePoint origin{physicalFrame[12],physicalFrame[13],physicalFrame[14]};
    const auto bikeForward=VehicleContact::unit({physicalFrame[4],physicalFrame[5],physicalFrame[6]});
    const auto bikeRight=VehicleContact::unit({physicalFrame[0],physicalFrame[1],physicalFrame[2]});
    const auto center=vehicleCenterOfMass(vehicle);
    const StorylandNativePoint bikeCenterOffset{
        physicalFrame[0]*center[0]+physicalFrame[4]*center[1]+physicalFrame[8]*center[2],
        physicalFrame[1]*center[0]+physicalFrame[5]*center[1]+physicalFrame[9]*center[2],
        physicalFrame[2]*center[0]+physicalFrame[6]*center[1]+physicalFrame[10]*center[2]};
    const bool rearBikeContact=StorylandVcsVehicleContactTimers::bikeRearWheelContact(vehicle.wheelContactTimers);
    if(bike)vehicle.bikeRawSteeringAngle=vehicle.steeringAngle;
    if(bike&&playerControlled) {
        const size_t rearLine=StorylandVcsVehicleContactTimers::bikeSelectedContactLine(vehicle.wheelLineFractions,1);
        const unsigned surface=VehicleContact::adhesionGroup(vehicle.wheelSurfaces[rearLine]);
        const bool frontContact=definition.twoWheels()?
            (vehicle.wheelContactTimers[0]>0||vehicle.wheelContactTimers[1]>0):
            (vehicle.wheelContacts[0]||vehicle.wheelContacts[1]);
        vehicle.steeringAngle=StorylandBikeDynamics::steeringAngle(definition,vehicle.steeringAngle,
            vehicle.speed,vehicle.bikeVisualLean,vehicle.tractionMultiplier,
            definition.tyreAdhesion[VehicleContact::adhesionGroup(1)],surface,
            frontContact);
    }
    const float brakeBias=std::clamp(definition.brakeBias,0.0f,1.0f);
    const float tractionBias=std::clamp(definition.tractionBias,0.0f,1.0f);
    vehicle.tyreForcesApplied=true;
    vehicle.wheelTyreSlip={};
    std::array<size_t,4> contactLines{};
    unsigned groundedTyres=0;
    for(size_t wheel=0;wheel<count;++wheel) {
        size_t line=bike?wheel*2:wheel;
        if(bike&&definition.twoWheels())
            line=StorylandVcsVehicleContactTimers::bikeSelectedContactLine(vehicle.wheelLineFractions,wheel);
        else if(bike&&vehicle.wheelLineFractions[line+1]<vehicle.wheelLineFractions[line])++line;
        contactLines[wheel]=line;
        if(wheelSupport&&vehicle.wheelContacts[line])++groundedTyres;
    }
    for(unsigned step=0;step<steps;++step) {
        std::array<VehicleContact::Body,4> bodies{};
        if(!bike)for(size_t wheel=0;wheel<count;++wheel) {
            const size_t line=contactLines[wheel];
            // A fully extended automobile spring keeps its last surface and normal,
            // but its model-relative force point is zero (LCS 12B2CC, VCS 13D604).
            const auto point=automobile&&!vehicle.wheelContacts[line]?origin:vehicle.wheelContactPoints[line];
            bodies[wheel]=vehicleContactBody(vehicle,actor,point,false,automobile);
        }
        for(size_t order=0;order<count;++order) {
            const size_t wheel=bike&&StorylandBikeDynamics::rearTyreFirst(definition)?count-1-order:order;
            const size_t line=contactLines[wheel];
            const bool retainedBikeContact=definition.twoWheels()&&
                StorylandVcsVehicleContactTimers::bikeTyreContactAvailable(
                    vehicle.wheelContactTimers,vehicle.wheelContactHistoryValid,wheel,line)&&
                StorylandVcsVehicleContactTimers::retainedContactNearVehicle(
                    vehicle.wheelContactPoints[line],actor.position,vehicle.halfLength,
                    std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)));
            const bool retainedCarContact=automobile&&
                StorylandVcsVehicleContactTimers::automobileTyreContactAvailable(
                    vehicle.wheelContactTimers,vehicle.wheelContactHistoryValid,line)&&
                StorylandVcsVehicleContactTimers::retainedContactNearVehicle(
                    vehicle.wheelContactPoints[line],actor.position,vehicle.halfLength,
                    std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)));
            if(vehicle.tyreStatus[wheel]==StorylandVehicleTyres::Missing||
                !wheelSupport||(!vehicle.wheelContacts[line]&&!retainedBikeContact&&!retainedCarContact)) {
                vehicle.wheelTyreStates[wheel]=VehicleContact::TyreState::Rolling;
                continue;
            }
            const bool front=definition.wheels[wheel].front;
            const bool driven=bike?!front:definition.driveType=='4'||(front==(definition.driveType=='F'));
            const auto normal=vehicle.wheelContactNormals[line];
            const float wheelSteer=StorylandVcsRetailQuirks::wheelSteerDegrees(
                vcs,definition.handlingFlags,front,vehicle.steeringAngle,vehicle.handbrake);
            const float heading=(actor.yaw+wheelSteer)*radians;
            auto forward=StorylandNativePoint{std::cos(heading),std::sin(heading),0};
            if(bike)forward=VehicleContact::subtract(
                VehicleContact::scale(bikeForward,std::cos(wheelSteer*radians)),
                VehicleContact::scale(bikeRight,std::sin(wheelSteer*radians)));
            forward=VehicleContact::unit(VehicleContact::subtract(forward,
                VehicleContact::scale(normal,VehicleContact::dot(forward,normal))));
            auto left=VehicleContact::unit(VehicleContact::cross(normal,forward));
            if(!bike) {
                const auto basis=VehicleContact::wheelBasis(bikeForward,normal,wheelSteer*radians);
                if(!basis.valid)continue;
                forward=basis.forward;
                left=basis.left;
            }
            auto body=bike?vehicleContactBody(vehicle,actor,vehicle.wheelContactPoints[line]):bodies[wheel];
            if(bike) {
                std::array<float,3> localPoint{};
                if(!storylandNativeBikeTyreContactPoint(definition,vehicle.wheelSpringRatios,wheel,localPoint))continue;
                body.arm={
                    physicalFrame[0]*localPoint[0]+physicalFrame[4]*localPoint[1]+physicalFrame[8]*localPoint[2],
                    physicalFrame[1]*localPoint[0]+physicalFrame[5]*localPoint[1]+physicalFrame[9]*localPoint[2],
                    physicalFrame[2]*localPoint[0]+physicalFrame[6]*localPoint[1]+physicalFrame[10]*localPoint[2]};
            }
            const auto velocity=body.pointVelocity();
            const float forwardSpeed=VehicleContact::dot(velocity,forward);
            const float lateralSpeed=bike?StorylandBikeDynamics::tyreLateralSpeed(
                velocity,left,front,rearBikeContact):VehicleContact::dot(velocity,left);
            const auto group=VehicleContact::adhesionGroup(vehicle.wheelSurfaces[line]);
            const float bias=2*(front?tractionBias:1-tractionBias);
            const float burst=StorylandVehicleTyres::grip(vcs,bike,vehicle.tyreStatus[wheel]);
            const float wet=VehicleContact::wetGrip(vehicle.wheelSurfaces[line],wetRoads)*
                VehicleContact::christmasRoadGrip(vehicle.wheelSurfaces[line],christmas);
            float adhesion=.004f*.25f*StorylandVehicleStepsPerSecond*nativeStep*
                definition.traction*vehicle.tractionMultiplier*definition.tyreAdhesion[group]*bias*burst*wet*gripScale;
            if(!bike&&playerControlled) {
                const float suspensionBias=2*(front?definition.suspensionBias:1-definition.suspensionBias);
                adhesion*=VehicleContact::retailTyreLoad(vehicle.wheelSpringRatios[line],
                    definition.suspensionForce,suspensionBias);
            }
            if(vcs&&!bike&&group>=4) {
                if(definition.handlingFlags&0x200000u)adhesion*=2.5f;
                else if(definition.handlingFlags&0x100000u)adhesion*=1.15f;
            }
            const float wheelThrust=!driven?0:(vcs||!bike)?storylandVehicleNativeTyreThrust(thrust,steps):
                storylandVehicleDriveThrustPerWheel(definition,thrust,steps);
            const float coast=vcs?VehicleContact::retailCoastingBrake(definition.mass,bike):
                bike?.54f/(definition.mass+200):(definition.mass<500?.09f:.9f)/definition.mass;
            const bool handbrake=(playerControlled?vehicle.handbrake:
                StorylandVcsRetailQuirks::handbrakeEnabled(
                    vcs,definition.handlingFlags,vehicle.handbrake))&&!front&&
                (!vcs||VehicleContact::retailHandbrakeActive(vehicle.speed,bike,controllerMode));
            float wheelBrake=handbrake?20000.0f*((vcs||bike)?2*(1-brakeBias):1):
                brake>0?brake/steps*2*(front?brakeBias:1-brakeBias):0;
            if(vcs&&burnout&&!front&&driven&&!handbrake) {
                wheelBrake=0;
                adhesion=0;
            }
            const bool braking=wheelBrake>0;
            const bool driving=!braking&&wheelThrust!=0;
            if(!braking&&!driving&&(vcs?std::fabs(vehicle.throttle)<.01f:wheelThrust==0))
                wheelBrake=coast*StorylandVehicleStepsPerSecond*nativeStep;
            VehicleContact::RetailTyreParameters parameters;
            parameters.automobile=!bike;
            parameters.front=front;
            parameters.playerControlled=playerControlled;
            parameters.throttle=vehicle.throttle;
            parameters.modelId=int32_t(definition.modelId);
            parameters.lateralDisturbance=StorylandVehicleTyres::lateralDisturbance(bike,
                vehicle.tyreStatus[wheel],forwardSpeed,lateralSpeed,vehicle.tyres.lateralNoise[wheel]);
            const unsigned forceWheelCount=StorylandVcsVehicleContactTimers::tyreForceWheelCount(
                vehicle.wheelContactTimers,!bike?groundedTyres:unsigned(count),automobile);
            const auto force=(vcs||!bike)?VehicleContact::retailTyre(forwardSpeed,
                lateralSpeed,wheelThrust,wheelBrake,adhesion,
                vehicle.handlingTractionLoss,forceWheelCount,vehicle.wheelTyreStates[wheel],parameters):
                VehicleContact::tyre(forwardSpeed,lateralSpeed,
                wheelThrust,wheelBrake,adhesion,vehicle.handlingTractionLoss,
                forceWheelCount,vehicle.wheelTyreStates[wheel],parameters.lateralDisturbance);
            vehicle.wheelTyreStates[wheel]=force.state;
            vehicle.wheelTyreSlip[wheel]=std::max(vehicle.wheelTyreSlip[wheel],force.slip);
            const auto delta=VehicleContact::add(VehicleContact::scale(forward,force.forward),
                VehicleContact::scale(left,force.lateral));
            const auto turnDelta=!bike?VehicleContact::retailTyreTurnDelta(force,forward,left,
                definition.suspensionAntiDive,braking,driving):delta;
            const auto direction=VehicleContact::unit(turnDelta);
            const float turnMass=body.inverseContactMass(direction);
            if(!(body.inverseMass>0)||!(turnMass>0))continue;
            const auto impulse=VehicleContact::scale(delta,1/body.inverseMass);
            const auto turnImpulse=VehicleContact::scale(turnDelta,1/turnMass);
            if(bike) {
                const auto linearVelocity=StorylandBikeDynamics::tyreLinearVelocity(body.velocity,delta);
                const auto limitedImpulse=VehicleContact::scale(
                    VehicleContact::subtract(linearVelocity,body.velocity),1/body.inverseMass);
                applyVehicleImpulse(vehicle,actor.yaw,body,limitedImpulse,{});
                const auto angular=StorylandBikeDynamics::tyreAngularVelocity(body.angularVelocity,body.arm,turnImpulse,
                    bikeForward,bikeRight,body.inverseTurnMass,front,braking,vehicle.throttle<0,
                    bikeCenterOffset);
                applyVehicleAngularDelta(vehicle,actor.yaw,VehicleContact::subtract(angular,body.angularVelocity));
            } else applyVehicleImpulse(vehicle,actor.yaw,body,impulse,turnImpulse);
        }
    }
    vehicle.bikeTyreAcceleration=(vehicle.lateralSpeed-priorLateral)/dt;
    vehicle.bikeTyreAccelerationWorld={
        (headingCosine*vehicle.speed-headingSine*vehicle.lateralSpeed-priorVelocity.x)/dt,
        (headingSine*vehicle.speed+headingCosine*vehicle.lateralSpeed-priorVelocity.y)/dt,
        (vehicleVerticalVelocity(vehicle)-priorVelocity.z)/dt};
}

void applyVehicleGravity(StorylandRuntimeVehicle& vehicle, StorylandNativePoint& position,
    const StorylandNativeWorld& world, float seconds, float gravity,float yaw) {
    // Native suspension integrates gravity, contact forces and flight together.
    if(usesNativeVehicleSuspension(vehicle.nativeDefinition))return;
    if(applyVehicleWater(vehicle,position,world,seconds,gravity,false,yaw))return;
    float speed=vehicleVerticalVelocity(vehicle)-gravity*seconds;
    float floor=0;
    bool contact=false;
    if(vehicle.nativeDefinition.hasNativeSuspension &&
       !vehicle.nativeDefinition.wheels.empty()) {
        const auto support=storylandMeasureWheelGround(vehicle.nativeDefinition,
            {position.x,position.y,position.z},yaw,vehicle.suspension,
            vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
            vehicle.wheelPositions,
            [&](float x,float y,float centerZ,float radius,float& height,std::array<float,3>& planeNormal) {
                const StorylandNativePoint top{x,y,centerZ+radius+0.65f};
                const StorylandNativePoint bottom{x,y,centerZ-radius-1.65f};
                uint8_t surface=0;StorylandNativePoint normal{};
                const float fraction=storylandTraceNativeGround(world,top,bottom,surface,&normal);
                if(!(fraction>=0.0f&&fraction<1.0f))return false;
                height=top.z+(bottom.z-top.z)*fraction;
                planeNormal={normal.x,normal.y,normal.z};
                return true;
            },vehicle.wheelRotation,vehicle.rearWheelRotation,vehicle.steeringAngle,
            vehicle.tyreStatus,vehicle.handbrake,vehicle.bikeVisualLean);
        contact=support.valid;
        floor=support.targetPositionZ;
    } else {
        contact=vehicleGroundHeight(world,position.x,position.y,position.z,floor);
    }
    const float nextHeight=position.z+speed*seconds;
    // Support is measured under actual tyre contact points, never at the
    // centre of the chassis. Do not mount a wall or bridge roof as a step.
    const bool canContactSupport=!vehicle.nativeDefinition.vcsModelLayout ||
        vehicle.grounded || speed<=0 || (contact&&floor>=nextHeight);
    if(canContactSupport && contact && floor-position.z<=0.85f &&
        (nextHeight<=floor+0.12f || (vehicle.grounded && floor>=position.z-0.30f))) {
        position.z=floor;
        if(vehicle.nativeDefinition.hasNativeSuspension&&!vehicle.grounded)
            vehicle.suspensionVelocity=vehicle.verticalSpeed;
        vehicle.verticalSpeed=0.0f;
        vehicle.grounded=true;
        return;
    }
    position.z=nextHeight;
    vehicle.verticalSpeed=speed;
    vehicle.grounded=false;
}
float vehicleRandom(StorylandPlayTestRuntime& runtime) {
    runtime.combatRandom=runtime.combatRandom*1664525u+1013904223u;
    return float(runtime.combatRandom>>8)/16777216.0f;
}
void vehicleParticle(StorylandPlayTestRuntime& runtime,StorylandParticleKind kind,StorylandNativePoint position,
    StorylandNativePoint velocity,float size,float lifetime,int32_t preferredNativeType=-1,
    bool nativeDefaults=false,std::array<uint8_t,4> color={}) {
    if(runtime.particles.size()>=2048)return;
    const int32_t nativeType=preferredNativeType>=0?preferredNativeType:storylandRetailParticleType(kind);
    if(nativeType>=0&&runtime.missionEnvironment&&runtime.missionEnvironment->createScriptParticles) {
        StorylandMissionEnvironment::ScriptParticle request;
        request.type=nativeType;
        request.position={position.x,position.y,position.z};
        request.velocity={velocity.x/50.0f,velocity.y/50.0f,velocity.z/50.0f};
        request.size=nativeDefaults?0.0f:size;
        request.color=color;
        std::string error;
        const size_t before=runtime.particles.size();
        if(runtime.missionEnvironment->createScriptParticles({request},error)) {
            if(runtime.particles.size()>before) {
                auto& created=runtime.particles.back();
                if(runtime.crime.vcs&&(nativeType==76||nativeType==77))created.nativeGravity=0;
                if(!nativeDefaults&&lifetime>0)created.remaining=created.lifetime=lifetime;
            }
            return;
        }
    }
    const float fallbackLifetime=lifetime>0?lifetime:kind==StorylandParticleKind::Flame?.65f:1.5f;
    const float fallbackSize=size>0?size:kind==StorylandParticleKind::Exhaust?.03f:.35f;
    runtime.particles.push_back({position,velocity,kind,fallbackLifetime,fallbackLifetime,fallbackSize});
}
void vehicleImpact(StorylandPlayTestRuntime& runtime,const StorylandNativeTrafficActor& actor,
    StorylandRuntimeVehicle& vehicle,float speed,const StorylandNativePoint* collisionPoint=nullptr) {
    vehicle.bodyContact=true;vehicle.pendingBodyImpact=true;
    if(speed<1.0f||vehicle.impactCooldown>0)return;
    vehicle.impactCooldown=0.2f;
    const float forwardX=std::cos(actor.yaw*radians),forwardY=std::sin(actor.yaw*radians);
    const float end=vehicle.speed>=0?vehicle.halfLength:-vehicle.halfLength;
    const StorylandNativePoint contact=collisionPoint?*collisionPoint:StorylandNativePoint{actor.position.x+forwardX*end,
        actor.position.y+forwardY*end,actor.position.z+0.45f};
    const int count=std::clamp(int(speed*2.0f),4,30);
    for(int index=0;index<count;++index) {
        if(!actor.water&&index%4)continue;
        const float angle=vehicleRandom(runtime)*6.28318530718f;
        const float impulse=1.0f+vehicleRandom(runtime)*std::min(8.0f,speed);
        vehicleParticle(runtime,actor.water?StorylandParticleKind::Water:
            StorylandParticleKind::Debris,contact,
            {-forwardX*speed*0.15f+std::cos(angle)*impulse,-forwardY*speed*0.15f+std::sin(angle)*impulse,
                1.0f+vehicleRandom(runtime)*3},index%4?0.045f:0.10f,0.25f+vehicleRandom(runtime)*0.7f);
    }
    if(!actor.water && speed>5)vehicleParticle(runtime,StorylandParticleKind::Smoke,contact,{0,0,0.8f},0.45f,1.2f,61);
    StorylandPlayTestSoundEvent event(StorylandPlayTestSound::VehicleImpact);
    event.position=contact;
    event.positioned=true;
    event.volume=std::clamp(speed/12.0f,0.1f,1.0f);
    runtime.soundEvents.push_back(event);

}
void vehicleBodyScrapeEffects(StorylandPlayTestRuntime& runtime,
    StorylandRuntimeVehicle& vehicle,float seconds) {
    if(vehicle.bodyScrapeSpeed<=0) {
        vehicle.bodyScraping=false;
        vehicle.bodyScrapeTime=0;
        return;
    }
    vehicle.bodyScrapeTime+=vehicle.bodyScraping?seconds*StorylandNativePhysicsRate:1.0f;
    const unsigned ticks=std::min(5u,unsigned(vehicle.bodyScrapeTime+.00001f));
    vehicle.bodyScrapeTime=std::max(0.0f,vehicle.bodyScrapeTime-float(ticks));
    for(unsigned tick=0;tick<ticks;++tick)
        for(unsigned particle=0;particle<4;++particle)
            vehicleParticle(runtime,StorylandParticleKind::Spark,vehicle.bodyScrapePosition,
                vehicle.bodyScrapeVelocity,.035f,.25f,1,true);
    vehicle.bodyScraping=true;
    vehicle.bodyScrapeSpeed=0;
}
bool vehicleWheelDirtAndWater(StorylandPlayTestRuntime& runtime,const StorylandRuntimeVehicle& vehicle,
    const StorylandNativePoint& contact,const StorylandNativePoint& velocity,uint8_t surface,uint32_t phase) {
    const bool bike=vehicle.nativeDefinition.twoWheels();
    if(std::fabs(vehicle.speed)*3.6f>=90&&surface!=18&&surface!=33)return false;
    const float wetRoads=runtime.missionEnvironment?
        storylandNativeWetRoads(runtime.missionEnvironment->weatherState):0;
    if(surface==2||surface==3||surface==4) {
        const std::array<uint8_t,4> color=surface==2?
            (vehicle.nativeDefinition.vcsModelLayout&&!bike?std::array<uint8_t,4>{110,138,50,255}:
                std::array<uint8_t,4>{8,24,8,255}):
            surface==3?std::array<uint8_t,4>{64,64,64,255}:std::array<uint8_t,4>{64,32,16,255};
        const float minimum=bike?.02f:surface==3?.05f:.02f;
        const float maximum=bike?.04f:surface==2?.1f:surface==3?.09f:.06f;
        for(unsigned index=0;index<4;++index) {
            const float size=minimum+(maximum-minimum)*vehicleRandom(runtime);
            const float upward=1.5f+vehicleRandom(runtime)*(bike?.5f:1.5f);
            vehicleParticle(runtime,StorylandParticleKind::WheelDirt,contact,
                {-velocity.x*.05f,-velocity.y*.05f,upward},size,0,3,false,color);
        }
        return surface==3;
    }
    if(surface==18||surface==33) {
        if((phase&2u)!=0)return false;
        if(!bike&&wetRoads>0&&wetRoads+vehicleRandom(runtime)*(1.01f-wetRoads)>.5f)return false;
        const float scale=bike?.75f:.5f;
        const float size=(bike?.8f:2.0f)*std::hypot(velocity.x,velocity.y,velocity.z)*.02f;
        vehicleParticle(runtime,StorylandParticleKind::WheelDirt,contact,
            {velocity.x*scale,velocity.y*scale,1.0f+vehicleRandom(runtime)*1.75f},
            size,0,4,false,{170,165,140,255});
        return false;
    }
    if(wetRoads>.01f) {
        if(bike||(phase&1u)!=0) {
            const float upward=.25f+vehicleRandom(runtime)*1.75f;
            const float size=.1f+vehicleRandom(runtime)*.4f;
            vehicleParticle(runtime,StorylandParticleKind::Water,{contact.x,contact.y,contact.z+.5f},
                {0,0,upward},size,0,39,false,{48,48,64,0});
        }
        return false;
    }
    return true;
}

void vehicleRoadEffects(StorylandPlayTestRuntime& runtime,const StorylandNativeTrafficActor& actor,
    StorylandRuntimeVehicle& vehicle,const StorylandNativeWorld* world,float dt) {
    const auto& definition=vehicle.nativeDefinition;
    vehicle.skidRoadContact=false;
    const bool valid=world&&vehicle.visible&&!actor.water&&vehicle.water.immersion<.1f&&vehicle.grounded&&!vehicle.craneCarried&&
        !vehicle.positionFrozen&&vehicle.collisionEnabled&&definition.domain==StorylandVehicleDomain::Road;
    const bool physicalSlip=vehicle.tyreForcesApplied&&!vehicle.vcsTrafficRail.active;
    const auto tyreSmoke=[&](size_t wheel) {
        if(!valid||!physicalSlip)return false;
        if(definition.twoWheels())return wheel==1&&
            (!definition.hasNativeSuspension||vehicle.wheelContactTimers[3]>0)&&
            vehicle.wheelTyreStates[wheel]!=VehicleContact::TyreState::Rolling;
        return storylandVcsAutomobileRubberSmoke(vehicle.wheelTyreStates,wheel,vehicle.speed);
    };
    if(physicalSlip)vehicle.tyreSlip=valid?*std::max_element(vehicle.wheelTyreSlip.begin(),vehicle.wheelTyreSlip.end()):0;
    else if(definition.hasNativeSuspension)vehicle.tyreSlip=0;
    else vehicle.tyreSlip=storylandVehicleTyreSlip(vehicle.speed,vehicle.lateralSpeed,vehicle.steeringAngle,
        vehicle.yawVelocity,storylandVehicleWheelbase(definition,vehicle.halfLength*1.6f),
        vehicle.handbrake,vehicle.braking,valid);
    const size_t count=definition.twoWheels()?2:4;
    if(!valid||dt<=0) {
        vehicle.skidContactValid={};vehicle.skidSmokeTime=0;return;
    }
    const float c=std::cos(actor.yaw*radians),s=std::sin(actor.yaw*radians);
    const auto frame=storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch);
    const unsigned smokeTicks=storylandVehicleEffectTicks(vehicle.skidSmokeTime,dt);
    const StorylandNativePoint velocity{c*vehicle.speed-s*vehicle.lateralSpeed,
        s*vehicle.speed+c*vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)};
    const uint32_t phase=uint32_t(runtime.elapsed*30.0);
    if(!vehicle.roadSkidIdentity)vehicle.roadSkidIdentity=++runtime.nextRoadSkidIdentity;
    for(size_t index=0;index<count;++index) {
        if(vehicle.tyreStatus[index]==StorylandVehicleTyres::Missing) {
            vehicle.skidContactValid[index]=false;
            continue;
        }
        const bool rubberSmoke=tyreSmoke(index);
        const float slip=std::max(physicalSlip?vehicle.wheelTyreSlip[index]:vehicle.tyreSlip,
            rubberSmoke?.25f:0.0f);
        const bool front=definition.wheels.size()==count?definition.wheels[index].front:index%2==0;
        const size_t line=definition.twoWheels()?index*2:index;
        if((vehicle.contactsValid&&!vehicle.wheelContacts[line]&&
            (!definition.twoWheels()||!vehicle.wheelContacts[line+1]))) {
            vehicle.skidContactValid[index]=false;continue;
        }
        StorylandNativePoint point;
        if(definition.wheels.size()==count) {
            const auto local=definition.wheels[index].previewPivot;
            const auto at=storylandVehicleTransformPoint(frame,local);
            point={at[0],at[1],at[2]};
        } else {
            const float along=(front?1:-1)*vehicle.halfLength*.7f;
            const float left=definition.twoWheels()?0:(index<2?1:-1)*vehicle.halfWidth*.8f;
            point={actor.position.x+c*along-s*left,actor.position.y+s*along+c*left,actor.position.z};
        }
        uint8_t surface=0;
        StorylandNativePoint normal{0,0,1};
        bool tyreContact=false;
        if(definition.hasNativeSuspension&&vehicle.contactsValid) {
            // Use the actual suspension collision points for smoke, sparks and
            // skid marks. A motorcycle has two longitudinal probes per tyre.
            const size_t physicalLines=definition.twoWheels()?2u:1u;
            unsigned hits=0;
            point={};normal={};
            for(size_t contact=0;contact<physicalLines;++contact) {
                const size_t physical=line+contact;
                if(!vehicle.wheelContacts[physical])continue;
                const auto& at=vehicle.wheelContactPoints[physical];
                const auto& n=vehicle.wheelContactNormals[physical];
                point.x+=at.x;point.y+=at.y;point.z+=at.z;
                normal.x+=n.x;normal.y+=n.y;normal.z+=n.z;
                surface=vehicle.wheelSurfaces[physical];
                ++hits;
            }
            if(hits) {
                const float scale=1.0f/float(hits);
                point.x*=scale;point.y*=scale;point.z*=scale;
                normal.x*=scale;normal.y*=scale;normal.z*=scale;
                if(normal.z<.35f) {
                    vehicle.skidContactValid[index]=false;
                    continue;
                }
                tyreContact=true;
            }
        }
        if(!tyreContact) {
            const StorylandNativePoint top{point.x,point.y,point.z+.45f};
            const StorylandNativePoint bottom{point.x,point.y,point.z-1.1f};
            const float hit=storylandTraceNativeGround(*world,top,bottom,surface,&normal);
            if(hit>=1||normal.z<.35f) {vehicle.skidContactValid[index]=false;continue;}
            point.z=top.z+(bottom.z-top.z)*hit;
        }
        StorylandNativePoint dirtPoint=point;
        uint8_t dirtSurface=surface;
        if(definition.twoWheels()&&definition.hasNativeSuspension&&vehicle.contactsValid&&vehicle.wheelContacts[line]) {
            dirtPoint=vehicle.wheelContactPoints[line];
            dirtSurface=vehicle.wheelSurfaces[line];
        }
        if(definition.twoWheels()&&index==1&&definition.collision&&
            std::isfinite(vehicle.bikeVisualLean)&&std::isfinite(definition.collision->minimum.z)) {
            const auto nativeFrame=storylandVehicleMatrixProduct(frame,definition.previewRoot);
            const float offset=std::sin(vehicle.bikeVisualLean)*.8f*definition.collision->minimum.z;
            point.x+=offset*nativeFrame[0];point.y+=offset*nativeFrame[1];point.z+=offset*nativeFrame[2];
        }
        const bool road=storylandTyreLeavesRoadMark(surface);
        const bool skidState=physicalSlip?(definition.twoWheels()?index==1&&rubberSmoke:
            storylandAutomobileSkidState(vehicle.wheelTyreStates,index)):!definition.hasNativeSuspension&&slip>.03f;
        const auto markType=storylandRoadSkidType(surface);
        const bool sandTrack=markType==StorylandRoadSkidType::Sand&&(!definition.twoWheels()||index==1);
        const bool contactTimer=!definition.hasNativeSuspension||
            vehicle.wheelContactTimers[definition.twoWheels()?line+1:line]>0;
        const bool bloody=vehicle.bloodyTyres[index].bloodSamplesRemaining>0||
            vehicle.bloodyTyres[index].distanceRemaining>0;
        const bool leaveMark=surface!=19&&contactTimer&&!bloody&&(skidState||sandTrack)&&
            StorylandVcsRetailQuirks::skidmarksEnabled(definition.vcsModelLayout,
                definition.hasVcsModelInfoFlags,definition.vcsModelInfoFlags);
        vehicle.skidRoadContact=vehicle.skidRoadContact||(road&&(rubberSmoke||slip>.03f));
        const uint64_t identity=vehicle.roadSkidIdentity*4+index;
        const float connection=std::hypot(point.x-vehicle.skidContacts[index].x,
            point.y-vehicle.skidContacts[index].y,point.z-vehicle.skidContacts[index].z);
        const bool continuous=vehicle.skidContactValid[index]&&
            connection<=std::max(.8f,std::hypot(vehicle.speed,vehicle.lateralSpeed)*dt*3+.4f);
        if(!leaveMark||!continuous)
            storylandFinishRoadSkidTrail(runtime.roadSkidTrails,identity,runtime.trafficClockMilliseconds);
        if(leaveMark)
            storylandRegisterRoadSkidTrail(runtime.roadSkidTrails,identity,point,c,s,markType,
                runtime.visibleArea,runtime.trafficClockMilliseconds,definition.vcsModelLayout);
        vehicle.skidContacts[index]=point;
        vehicle.skidContactValid[index]=leaveMark;
        const bool tyreParticles=StorylandVcsRetailQuirks::automobileTyreParticlesEnabled(
            definition.vcsModelLayout,definition.twoWheels(),
            definition.hasVcsModelInfoFlags,definition.vcsModelInfoFlags);
        const unsigned sparkCount=StorylandVehicleTyres::sparks(definition.twoWheels(),
            vehicle.tyreStatus[index],vehicle.wheelSpringRatios[line],dirtSurface,
            VehicleContact::dot(velocity,velocity));
        if(smokeTicks&&sparkCount&&tyreParticles) {
            const auto contactNormal=vehicle.wheelContactNormals[line];
            auto tangent=VehicleContact::subtract(velocity,VehicleContact::scale(contactNormal,
                VehicleContact::dot(contactNormal,velocity)));
            if(!definition.twoWheels()) {
                const auto nativeFrame=storylandVehicleMatrixProduct(frame,definition.previewRoot);
                const float side=(index<2?-1.0f:1.0f)*.05f*StorylandVehicleStepsPerSecond;
                tangent=VehicleContact::add(tangent,{nativeFrame[0]*side,nativeFrame[1]*side,nativeFrame[2]*side});
            }
            const auto direction=VehicleContact::scale(tangent,.25f);
            for(unsigned tick=0;tick<smokeTicks;++tick)
                for(unsigned spark=0;spark<sparkCount;++spark)
                    vehicleParticle(runtime,StorylandParticleKind::Spark,
                        vehicle.wheelContactPoints[line],direction,0,0,1,true);
        }
        if(smokeTicks&&surface!=19&&tyreParticles) {
            auto smokePoint=point;smokePoint.z+=.25f;
            const unsigned adhesion=VehicleContact::adhesionGroup(surface);
            for(unsigned tick=0;tick<smokeTicks;++tick) {
                const bool dirtEligible=definition.twoWheels()?sparkCount==0&&
                    (vehicle.speed*3.6f>.2f||vehicle.wheelTyreStates[index]==VehicleContact::TyreState::Spinning)&&
                        (!definition.hasNativeSuspension||vehicle.wheelContacts[line])&&
                        (dirtSurface==2||dirtSurface==4||dirtSurface==18||dirtSurface==33):
                    (rubberSmoke||std::fabs(vehicle.speed)*3.6f>5)&&
                        (!physicalSlip||vehicle.wheelTyreStates[index]!=VehicleContact::TyreState::Sliding||skidState);
                const bool hardSurface=dirtEligible&&vehicleWheelDirtAndWater(runtime,vehicle,dirtPoint,
                    velocity,dirtSurface,phase+tick);
                const bool burningRubber=rubberSmoke&&
                    vehicle.wheelTyreStates[index]==VehicleContact::TyreState::Spinning&&
                    (definition.twoWheels()?(adhesion==1||adhesion==2):hardSurface);
                if(rubberSmoke) {
                    if(definition.twoWheels())
                        vehicleParticle(runtime,StorylandParticleKind::Smoke,smokePoint,{},.2f,0,66);
                    if(burningRubber) {
                        vehicleParticle(runtime,StorylandParticleKind::Smoke,smokePoint,{},0,0,67,true);
                        vehicleParticle(runtime,StorylandParticleKind::Smoke,smokePoint,{0,0,2.5f},0,0,67,true);
                    }
                    if(!definition.twoWheels())
                        vehicleParticle(runtime,StorylandParticleKind::Smoke,smokePoint,{},0,0,66,true);
                }
            }
        }
    }
}

void vehicleSuspensionBumpSounds(StorylandPlayTestRuntime& runtime,
    const StorylandNativeTrafficActor& actor,StorylandRuntimeVehicle& vehicle,float dt) {
    if(!storylandVehicleEffectTicks(vehicle.tyres.soundSeconds,dt))return;
    const auto previous=vehicle.tyres.previousSpring;
    vehicle.tyres.previousSpring=vehicle.wheelSpringRatios;
    const auto& definition=vehicle.nativeDefinition;
    if(!StorylandVehicleTyres::supported(definition)||!vehicle.contactsValid||
        vehicle.vcsTrafficRail.active||vehicle.positionFrozen||!vehicle.collisionEnabled)return;
    const auto foundVehicle=std::find_if(runtime.vehicles.begin(),runtime.vehicles.end(),
        [&](const auto& candidate){return &candidate==&vehicle;});
    const int slot=foundVehicle==runtime.vehicles.end()?-1:int(foundVehicle-runtime.vehicles.begin());
    const bool player=slot>=0&&(slot==runtime.occupiedVehicle||slot==storylandRemoteVehicleSlot(runtime));
    int32_t status=player?0:vehicle.parked||(!vehicle.hasDriver&&!vehicle.missionDriver)?4:3;
    if(!player&&runtime.missionEnvironment) {
        const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
        if(found!=runtime.missionEnvironment->missionVehicles.end()&&found->second.scriptStatus>=0)
            status=found->second.scriptStatus;
    }
    const bool sand=std::any_of(vehicle.wheelSurfaces.begin(),vehicle.wheelSurfaces.end(),
        [](uint8_t surface){return surface==18||surface==33;});
    const float speedSquared=vehicle.speed*vehicle.speed+vehicle.lateralSpeed*vehicle.lateralSpeed+
        vehicleVerticalVelocity(vehicle)*vehicleVerticalVelocity(vehicle);
    for(size_t ray=0;ray<4;++ray) {
        if(!StorylandVehicleTyres::suspensionBump(definition.vcsModelLayout,definition.twoWheels(),
            ray,previous[ray],vehicle.wheelSpringRatios[ray],speedSquared,sand,status))continue;
        StorylandPlayTestSoundEvent sound(StorylandPlayTestSound::VehicleTyreBump);
        sound.position=vehicle.wheelContactPoints[ray];sound.positioned=true;sound.vehicle=slot;
        sound.nativeTyreSuspensionChange=(previous[ray]-vehicle.wheelSpringRatios[ray])*
            (definition.vcsModelLayout&&definition.twoWheels()?.5f:1.0f);
        // Retail bikes index this byte by suspension ray, including the rear
        // ray2 padding byte. They do not substitute physical tyre index1.
        sound.nativeTyreFlatBump=vehicle.tyreStatus[ray]==StorylandVehicleTyres::Burst;
        runtime.soundEvents.push_back(sound);
    }
}

StorylandNativePoint vehicleDamageParticlePosition(const StorylandPlayTestRuntime& runtime,
    const StorylandNativeTrafficActor& actor,const StorylandRuntimeVehicle& vehicle,
    const StorylandVehicleMatrix& frame,bool fire,bool occupied) {
    const auto& definition=vehicle.nativeDefinition;
    if(!definition.hasNativeDummies)return {actor.position.x+frame[4]*vehicle.halfLength*.6f,
        actor.position.y+frame[5]*vehicle.halfLength*.6f,actor.position.z+.9f};
    std::array<float,3> local;
    if(definition.twoWheels()) {
        local=definition.seatPosition(fire?1:0);
        local[2]-=fire?.3f:.4f;
        if(fire&&occupied&&runtime.vehicleEffectsFirstPerson&&runtime.vehicleEffectsLookingForward)
            local={0,1.2f,-.4f};
    } else {
        local=definition.dummyPositions[0];
        const bool openBonnet=vehicle.doorDamage[0]>=2;
        local[0]-=openBonnet?.5f:.1f;
        local[1]-=openBonnet?.3f:.1f;
        if(!fire&&!definition.vcsModelLayout&&definition.modelId==155u) {
            local={.3f,-1.5f,-.1f};
        } else if(!fire&&definition.collision) {
            if(definition.appearanceClass()==3) {
                if(!definition.vcsModelLayout||definition.modelId!=173) {
                    local[0]=.4f*definition.collision->maximum.x;
                    local[1]=.2f*definition.collision->minimum.y;
                }
                local[2]=.3f*definition.collision->maximum.z;
            } else local[2]+=.4f*(definition.collision->maximum.z-local[2])*vehicle.speed*.02f;
        }
        if(fire&&occupied&&runtime.vehicleEffectsFirstPerson&&runtime.vehicleEffectsLookingForward) {
            const bool firetruck=definition.modelId==(definition.vcsModelLayout?194u:138u);
            local[1]+=firetruck?3.0f:1.2f;local[2]-=firetruck?.2f:.8f;
        }
    }
    const auto position=storylandVehicleTransformPoint(frame,local);
    return {position[0],position[1],position[2]+(definition.twoWheels()?0:.15f)};
}

void vehicleDamageSmoke(StorylandPlayTestRuntime& runtime,const StorylandNativeTrafficActor& actor,
    const StorylandRuntimeVehicle& vehicle,const StorylandVehicleMatrix& frame,
    const StorylandNativePoint& velocity,bool occupied,uint32_t phase) {
    if(!vehicle.visible||vehicle.health>=650||vehicle.health<=0||vehicle.wrecked||
        (occupied&&runtime.vehicleEffectsFirstPerson&&runtime.vehicleEffectsLookingForward)||
        (!occupied&&(phase&1u)))return;
    const auto& definition=vehicle.nativeDefinition;
    const bool bike=definition.twoWheels(),vcs=definition.vcsModelLayout;
    const auto position=vehicleDamageParticlePosition(runtime,actor,vehicle,frame,false,occupied);
    const auto scaled=[&](float amount) {
        return StorylandNativePoint{velocity.x*amount,velocity.y*amount,velocity.z*amount};
    };
    const auto emit=[&](int32_t type,StorylandNativePoint direction,unsigned count=1,
        float size=0,float lifetime=0,StorylandNativePoint offset={}) {
        for(unsigned index=0;index<count;++index)
            vehicleParticle(runtime,type==33?StorylandParticleKind::Steam:StorylandParticleKind::EngineSmoke,
                {position.x+offset.x,position.y+offset.y,position.z+offset.z},direction,size,lifetime,type);
    };
    const auto smokeFrame=bike?storylandVehicleMatrixProduct(storylandVehicleRenderFrame(definition,
        {},0,definition.previewMinimumZ,0,0,0,false,&frame,vehicle.bikeVisualLean),definition.previewRoot):frame;
    const auto rightOffset=[&](float amount) {
        return StorylandNativePoint{smokeFrame[0]*amount,smokeFrame[1]*amount,smokeFrame[2]*amount};
    };
    const auto withRight=[&](StorylandNativePoint direction,float amount) {
        const auto right=rightOffset(amount);
        return StorylandNativePoint{direction.x+right.x,direction.y+right.y,direction.z+right.z};
    };
    const bool electric=definition.engineType=='E'&&!bike;
    const auto electricSparks=[&](unsigned mask,unsigned minimum) {
        auto direction=scaled(.85f);
        const float movement=std::hypot(velocity.x,velocity.y,velocity.z)*.02f;
        direction=withRight(direction,vehicleRandom(runtime)*2.0f*(1-2*movement));
        direction.z+=.05f;
        const unsigned count=(uint32_t(vehicleRandom(runtime)*65536.0f)&mask)+minimum;
        for(unsigned index=0;index<count;++index)
            vehicleParticle(runtime,StorylandParticleKind::Spark,position,direction,0,0,1,true);
    };
    if(electric&&vehicle.health<320&&vehicle.health>1) {
        electricSparks(7,2);
        if((phase&7u)==0)emit(56,scaled(.8f),1,.1f,1);
        return;
    }
    if(electric&&vehicle.health<460) {
        electricSparks(3,1);
        if((phase&15u)==0)emit(55,scaled(.8f),1,.1f,1);
        return;
    }
    if(vehicle.health<250)return;
    if(vehicle.health<320) {
        emit(56,bike?withRight(scaled(.1f),1.0f):scaled(.68f),vcs&&!bike?2u:1u);
    } else if(vehicle.health<390) {
        if(bike) {
            if((phase&1u)==0)emit(33,withRight(scaled(.5f),2.5f));
            emit(55,withRight(scaled(.15f),2.0f));
        } else {
            emit(33,scaled(.6375f),vcs?2u:1u);
            emit(55,scaled(.7225f),vcs?2u:1u);
        }
    } else if(vehicle.health<460&&!bike) {
        if((phase&1u)==0)emit(33,scaled(.765f),vcs?2u:1u);
        if(vcs)emit(33,scaled(.765f),2);
    } else if(bike&&vehicle.health<460) {
        if((phase&1u)==0)emit(33,scaled(.5f),1,0,0,rightOffset(.06f));
    } else {
        const unsigned cycle=phase&255u;
        if(cycle<10||(cycle>25&&cycle<70)||(cycle>100&&cycle<160)||
            (cycle>175&&cycle<200)||cycle>235)return;
        if(electric) {
            electricSparks(2,2);
            if((phase&15u)==0)emit(55,scaled(.8f),1,.1f,1);
            return;
        }
        if(runtime.vehicleEffectsLookingForward&&(phase&1u))return;
        auto direction=scaled(bike?(runtime.vehicleEffectsLookingForward?.8f:.5f):.85f);
        if(!runtime.vehicleEffectsLookingForward)
            direction.z+=bike?2.5f:
                2.5f*std::max(1.0f-1.6f*std::hypot(velocity.x,velocity.y,velocity.z)*.02f,0.0f);
        if(bike)direction=withRight(direction,runtime.vehicleEffectsLookingForward?3.5f:4.0f);
        emit(33,direction,vcs&&!bike&&!runtime.vehicleEffectsLookingForward?2u:1u,.1f,1.0f);
    }
}

void vehicleEngineFireParticles(StorylandPlayTestRuntime& runtime,const StorylandNativeTrafficActor& actor,
    const StorylandRuntimeVehicle& vehicle,const StorylandVehicleMatrix& frame,bool occupied,
    const StorylandNativeWorld* world) {
    if(!vehicle.burning||vehicle.wrecked||vehicle.health>=250||vehicle.health<=0)return;
    const bool bike=vehicle.nativeDefinition.twoWheels();
    const bool vcsPsp=world&&world->nativePsp&&vehicle.nativeDefinition.vcsModelLayout;
    const bool boat=vehicle.nativeDefinition.domain==StorylandVehicleDomain::Water;
    const bool vcsCar=vehicle.nativeDefinition.vcsModelLayout&&!bike&&!boat;
    const auto position=vehicleDamageParticlePosition(runtime,actor,vehicle,frame,true,occupied);
    const bool firstPerson=occupied&&runtime.vehicleEffectsFirstPerson&&runtime.vehicleEffectsLookingForward;
    const float minimumUp=vcsPsp&&firstPerson?.9f:.5625f;
    StorylandNativePoint direction{0,0,minimumUp+vehicleRandom(runtime)*(4.5f-minimumUp)};
    if(bike&&!(occupied&&runtime.vehicleEffectsFirstPerson&&runtime.vehicleEffectsLookingForward)) {
        const float right=1.0125f+vehicleRandom(runtime)*3.4875f;
        const float backward=1.0125f+vehicleRandom(runtime)*7.9875f;
        direction={frame[0]*right-frame[4]*backward,frame[1]*right-frame[5]*backward,
            .1125f+vehicleRandom(runtime)*.7875f};
    }
    const size_t firstFlame=runtime.particles.size();
    vehicleParticle(runtime,StorylandParticleKind::Flame,position,direction,bike?.9f:.63f,0,27);
    const float heading=actor.yaw*radians,cosine=std::cos(heading),sine=std::sin(heading);
    for(size_t index=firstFlame;index<runtime.particles.size();++index) {
        auto& flame=runtime.particles[index];
        flame.fireSourceVelocity={cosine*vehicle.speed-sine*vehicle.lateralSpeed,
            sine*vehicle.speed+cosine*vehicle.lateralSpeed,vehicle.verticalSpeed};
        flame.fireVortex=.35f;
    }
    if(!vcsCar)
        vehicleParticle(runtime,StorylandParticleKind::EngineSmoke,position,{},.5f,0,56);
    if(!vcsPsp||!boat) {
        const StorylandNativePoint smoke{position.x+(vehicleRandom(runtime)-.5f)*1.125f,
            position.y+(vehicleRandom(runtime)-.5f)*1.125f,
            position.z+.5625f+vehicleRandom(runtime)*1.6875f};
        vehicleParticle(runtime,StorylandParticleKind::Smoke,smoke,{},0,0,57,true);
    }
    if(vcsCar)
        vehicleParticle(runtime,StorylandParticleKind::EngineSmoke,position,{},.5f,0,56);
}

void vehicleExhaustParticles(StorylandPlayTestRuntime& runtime,const StorylandNativeTrafficActor& actor,
    const StorylandRuntimeVehicle& vehicle,const StorylandVehicleMatrix& frame,
    const StorylandNativePoint& velocity) {
    const auto& definition=vehicle.nativeDefinition;
    if(!vehicle.visible||!vehicle.engineOn||vehicle.health<=0||vehicle.wrecked||vehicle.speed*3.6f>=130||
        (definition.vcsModelLayout?!StorylandVcsRetailQuirks::exhaustEnabled(true,definition.modelFlags):
            (definition.modelFlags&0x100000u)!=0))return;
    const bool twin=definition.vcsModelLayout?
        StorylandVcsRetailQuirks::doubleExhaust(true,definition.modelFlags):(definition.modelFlags&0x100u)!=0;
    std::array<StorylandNativePoint,2> nozzles;
    if(definition.vcsModelLayout) {
        const auto native=storylandVcsExhaustPositions(definition,frame,twin);
        if(!native.nativePlacement||!native.count)return;
        for(size_t index=0;index<native.count;++index)
            nozzles[index]={native.positions[index][0],native.positions[index][1],native.positions[index][2]};
    } else if(definition.hasNativeDummies) {
        auto local=definition.dummyPositions[definition.vcsModelLayout?6u:4u];
        if(local[0]==0&&local[1]==0&&local[2]==0)return;
        const auto first=storylandVehicleTransformPoint(frame,local);
        nozzles[0]={first[0],first[1],first[2]};
        local[0]=-local[0];
        const auto second=storylandVehicleTransformPoint(frame,local);
        nozzles[1]={second[0],second[1],second[2]};
    } else {
        nozzles[0]={actor.position.x-frame[4]*vehicle.halfLength,
            actor.position.y-frame[5]*vehicle.halfLength,actor.position.z+.2f};
        nozzles[1]=nozzles[0];
    }
    StorylandNativePoint direction{velocity.x,velocity.y,0};
    if(vehicle.speed*3.6f<10) {
        const float steer=vehicle.steeringAngle*radians;
        const float movement=-1.5f-vehicleRandom(runtime)*1.5f;
        direction={(frame[4]*std::cos(steer)-frame[0]*std::sin(steer))*movement,
            (frame[5]*std::cos(steer)-frame[1]*std::sin(steer))*movement,0};
    }
    if((1.0f+vehicleRandom(runtime)*2.0f)*(vehicle.throttle+1.1f)<=2.0f)return;
    vehicleParticle(runtime,StorylandParticleKind::Exhaust,nozzles[0],direction,0,0,65,true);
    if(twin)vehicleParticle(runtime,StorylandParticleKind::Exhaust,nozzles[1],direction,0,0,65,true);
    if(!definition.twoWheels()&&vehicle.throttle>.5f&&vehicle.transmission.gear<3) {
        const bool second=vehicleRandom(runtime)>=.5f;
        if(!second||twin)
            vehicleParticle(runtime,StorylandParticleKind::Exhaust,nozzles[second?1:0],direction,0,0,65,true);
    }
}

void vehicleRunningEffectsImpl(StorylandPlayTestRuntime& runtime,const StorylandNativeTrafficActor& actor,
    StorylandRuntimeVehicle& vehicle,float dt,const StorylandNativeWorld* world=nullptr) {
    vehicleSuspensionBumpSounds(runtime,actor,vehicle,dt);
    vehicleBodyScrapeEffects(runtime,vehicle,dt);
    vehicleRoadEffects(runtime,actor,vehicle,world,dt);
    vehicle.impactCooldown=std::max(0.0f,vehicle.impactCooldown-dt);
    const bool occupied = runtime.occupiedVehicle >= 0 &&
        size_t(runtime.occupiedVehicle) < runtime.vehicles.size() &&
        &runtime.vehicles[size_t(runtime.occupiedVehicle)] == &vehicle;
    const float up = std::cos((vehicle.bodyRoll - vehicle.roadRoll) * radians) *
        std::cos((vehicle.bodyPitch + vehicle.roadPitch) * radians);
    if (!occupied && !actor.water && up < 0 && !vehicle.upsideDownDamageDisabled &&
        vehicle.canBeDamaged && !vehicle.onlyDamagedByPlayer && vehicle.health > 0 && !(vehicle.damageProofs & 8u)) {
        // 0x136E04: four health units per native 50-Hz step while overturned.
        const float previousHealth=vehicle.health;
        vehicle.health = std::max(0.0f, vehicle.health - 200.0f * dt);
        const size_t slot=size_t(&vehicle-runtime.vehicles.data());
        storylandCaptureVehicleFireSource(runtime,slot,{},true);
        if(previousHealth>0&&vehicle.health<=0)
            storylandArmVehicleLethalExplosion(runtime,slot,{},false);
    }
    const float speed=std::fabs(vehicle.speed);
    bool scriptFire=false;
    if(runtime.missionEnvironment&&vehicle.scriptHandle>=0)
        for(auto& entry:runtime.missionEnvironment->scriptFires)
            if(entry.second.active&&entry.second.attachedKind==2&&entry.second.attachedHandle==vehicle.scriptHandle) {
                if(vehicle.water.immersion>.1f&&!actor.water)entry.second.active=false;
                else scriptFire=true;
            }
    const bool nativeBoat=actor.water&&vehicle.nativeDefinition.vcsModelLayout;
    if(nativeBoat&&world&&dt>0) {
        const auto& definition=vehicle.nativeDefinition;
        const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
            {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
            vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,true),
            definition.previewRoot);
        const float c=std::cos(actor.yaw*radians),s=std::sin(actor.yaw*radians);
        const auto angular=vehicleAngularVelocity(vehicle,actor.yaw);
        const float nativeStep=runtime.missionEnvironment?
            runtime.missionEnvironment->nativeScriptTimeStep:dt*StorylandNativePhysicsRate;
        const auto contact=storylandEvaluateVcsBoatWater(definition,frame,
            std::array<float,3>{(c*vehicle.speed-s*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
                (s*vehicle.speed+c*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
                vehicleVerticalVelocity(vehicle)/StorylandNativePhysicsRate},
            std::array<float,3>{angular.x/StorylandNativePhysicsRate,
                angular.y/StorylandNativePhysicsRate,angular.z/StorylandNativePhysicsRate},
            vehicle.mass,nativeStep,[&](float x,float y) {
                StorylandBoatWaterSample sample;
                sample.available=storylandNativeWaterHeight(*world,x,y,sample.height);
                sample.normal=storylandNativeWaterNormal(*world,x,y);
                return sample;
            });
        vehicle.water.buoyant=contact.strongContact;
        if(occupied)storylandStepWaterCharacter(runtime.playerWater,0,0,false,true,false,false,dt,true);
        if(contact.drowningDriver) {
            if(occupied&&runtime.playerVehicleSeat<0) {
                runtime.inflictDamage(nativeStep,0,46,false);
            } else if(runtime.missionEnvironment&&vehicle.scriptHandle>=0) {
                auto& environment=*runtime.missionEnvironment;
                const auto scripted=environment.missionVehicles.find(vehicle.scriptHandle);
                if(scripted!=environment.missionVehicles.end()&&scripted->second.driver>0) {
                    const auto found=environment.missionCharacters.find(scripted->second.driver);
                    if(found!=environment.missionCharacters.end()) {
                        const auto& driver=found->second;
                        if(driver.vehicle==vehicle.scriptHandle&&!driver.attached&&driver.drownsInWater) {
                            const StorylandMissionCharacterDamage damage{
                                found->first,driver.model,nativeStep,false,0,46};
                            storylandApplyMissionCharacterDamage(runtime,damage,false);
                        }
                    }
                }
            }
        }
    } else if(world&&runtime.crime.vcs&&!actor.water&&
        !vehicle.nativeDefinition.vcsHovercraft()&&runtime.missionEnvironment) {
        namespace H=StorylandVcsHovercraft;
        const auto& definition=vehicle.nativeDefinition;
        if(definition.collision&&definition.hasNativeBuoyancyCoefficient&&vehicle.mass>0&&dt>0) {
            const auto matrix=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
                {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
                vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,false),
                definition.previewRoot);
            const H::Frame frame{{matrix[0],matrix[1],matrix[2]},
                {matrix[4],matrix[5],matrix[6]},{matrix[8],matrix[9],matrix[10]}};
            const auto& collision=*definition.collision;
            H::WaterResult water;
            const float nativeStep=dt*StorylandNativePhysicsRate;
            const float c=std::cos(actor.yaw*radians),sine=std::sin(actor.yaw*radians);
            const bool valid=H::waterForces({collision.minimum.x,collision.minimum.y,collision.minimum.z},
                {collision.maximum.x,collision.maximum.y,collision.maximum.z},frame,
                {matrix[12],matrix[13],matrix[14]},
                {(c*vehicle.speed-sine*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
                    (sine*vehicle.speed+c*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
                    vehicleVerticalVelocity(vehicle)/StorylandNativePhysicsRate},vehicle.mass,
                definition.nativeBuoyancyCoefficient,nativeStep,[&](float x,float y,float z) {
                    H::WaterSample sample;
                    sample.available=storylandNativeWaterHeight(*world,x,y,sample.height)&&
                        storylandVcsWaterDepthAllowsContact(z,sample.height);
                    return sample;
                },water);
            const float denominator=vehicle.mass*(std::max(nativeStep,.5f)*.00800000037997961f);
            const auto occupants=storylandVcsVehicleWaterOccupants(definition.twoWheels(),
                valid&&water.hasBuoyancy?water.force[2]/denominator:0,vehicle.wheelLineFractions);
            vehicle.water.engineFlooded=occupants.drowning;
            if(occupants.releaseRiders) {
                StorylandBikeFallDecision release;
                release.eject=true;release.animation=139;release.nativeWaterFall=true;
                storylandEjectVcsMissionBikeRiders(runtime,actor,vehicle,release);
            }
            auto& environment=*runtime.missionEnvironment;
            if(occupied&&!occupants.releaseRiders) {
                storylandStepWaterCharacter(runtime.playerWater,0,0,false,true,false,false,dt,true);
                if(occupants.drowning&&runtime.vehicleAction!=StorylandVehicleAction::Exit)
                    runtime.inflictDamage(nativeStep,0,46,false);
            }
            if(occupants.drowning&&!occupants.releaseRiders&&vehicle.scriptHandle>=0)
                for(auto& entry:environment.missionCharacters) {
                    const auto& character=entry.second;
                    if(character.vehicle!=vehicle.scriptHandle||character.attached||!character.alive||
                        !character.drownsInWater||(vehicle.watertight&&character.type!=0)||
                        environment.vcsCharacterExitingVehicle(entry.first))continue;
                    const StorylandMissionCharacterDamage damage{entry.first,character.model,nativeStep,false,0,46};
                    storylandApplyMissionCharacterDamage(runtime,damage,false);
                }
        }
    } else if(!nativeBoat&&!vehicle.nativeDefinition.vcsHovercraft()&&
        vehicle.water.immersion>=1&&runtime.missionEnvironment) {
        for(auto& entry:runtime.missionEnvironment->missionCharacters) {
            auto& character=entry.second;
            if(character.vehicle==vehicle.scriptHandle&&vehicle.scriptHandle>=0&&!character.attached&&
                character.alive&&(!vehicle.watertight||character.type==0)) {
                character.health=std::max(0.0f,character.health-50.0f*dt);
                character.alive=character.health>0;
            }
        }
    }
    if(vehicle.water.immersion>.1f&&!actor.water&&!(runtime.waterIsLava&&world&&world->waterEnabled)) {
        vehicle.burning=false;vehicle.engineFireSpent=true;
        for(auto& effect:runtime.effects)
            if(effect.kind==StorylandParticleKind::Flame&&effect.vehicle==int(&vehicle-runtime.vehicles.data()))
                effect.remaining=0;
        return;
    }
    const bool ignitionDamage=vehicle.health<250.0f&&vehicle.health>0;
    if(!scriptFire&&vehicle.engineFireSpent&&!vehicle.wrecked)vehicle.burning=false;
    if(!ignitionDamage&&!vehicle.wrecked&&vehicle.health>0) {
        vehicle.engineFireSpent=false;
        vehicle.burning=false;
        for(auto& effect:runtime.effects)
            if(effect.vehicle==int(&vehicle-runtime.vehicles.data())&&effect.kind==StorylandParticleKind::Flame)
                effect.remaining=0;
    }
    const size_t vehicleSlot=size_t(&vehicle-runtime.vehicles.data());
    const float fireForwardX=std::cos(actor.yaw*radians),fireForwardY=std::sin(actor.yaw*radians);
    const StorylandNativePoint initialFirePosition{
        actor.position.x+fireForwardX*vehicle.halfLength*0.65f,
        actor.position.y+fireForwardY*vehicle.halfLength*0.65f,actor.position.z+0.4f};
    storylandStartVehicleEngineFire(runtime,vehicleSlot,initialFirePosition,actor.water,
        runtime.waterIsLava&&world&&world->waterEnabled,scriptFire);
    if(actor.water&&vehicle.burning&&!vehicle.wrecked) {
        const auto& definition=vehicle.nativeDefinition;
        const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
            {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
            vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,true),
            definition.previewRoot);
        const auto firePosition=vehicleDamageParticlePosition(runtime,actor,vehicle,frame,true,occupied);
        for(auto& effect:runtime.effects)
            if(effect.vehicle==int(vehicleSlot)&&effect.kind==StorylandParticleKind::Flame&&
                effect.scriptFireHandle<0)effect.position=firePosition;
        const unsigned fireTicks=storylandVehicleEffectTicks(vehicle.engineFireParticleTime,dt);
        for(unsigned tick=0;tick<fireTicks;++tick)
            vehicleEngineFireParticles(runtime,actor,vehicle,frame,occupied,world);
    }
    if(!actor.water) {
        const auto& definition=vehicle.nativeDefinition;
        const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
            {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
            vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch),
            definition.previewRoot);
        if(vehicle.burning&&!vehicle.wrecked) {
            const auto firePosition=vehicleDamageParticlePosition(runtime,actor,vehicle,frame,true,occupied);
            const int slot=int(&vehicle-runtime.vehicles.data());
            for(auto& effect:runtime.effects)
                if(effect.vehicle==slot&&effect.kind==StorylandParticleKind::Flame&&effect.scriptFireHandle<0)
                    effect.position=firePosition;
        }
        const float cosine=std::cos(actor.yaw*radians),sine=std::sin(actor.yaw*radians);
        const StorylandNativePoint velocity{cosine*vehicle.speed-sine*vehicle.lateralSpeed,
            sine*vehicle.speed+cosine*vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)};
        const unsigned ticks=storylandVehicleEffectTicks(vehicle.particleTime,dt);
        for(unsigned tick=0;tick<ticks;++tick) {
            const uint32_t phase=++vehicle.particleFrame+vehicle.routeSeed;
            vehicleEngineFireParticles(runtime,actor,vehicle,frame,occupied,world);
            vehicleDamageSmoke(runtime,actor,vehicle,frame,velocity,occupied,phase);
            vehicleExhaustParticles(runtime,actor,vehicle,frame,velocity);
        }
        return;
    }
    vehicle.particleTime+=dt*std::min(24.0f,speed*2.0f);
    const int count=std::min(5,int(vehicle.particleTime));vehicle.particleTime-=count;
    const float x=std::cos(actor.yaw*radians),y=std::sin(actor.yaw*radians);
    for(int index=0;index<count;++index) {
        if(speed<1)continue;
        const StorylandNativePoint position{actor.position.x-x*vehicle.halfLength,
            actor.position.y-y*vehicle.halfLength,actor.position.z+.2f};
        vehicleParticle(runtime,StorylandParticleKind::Water,position,
            {-x*speed*.08f+(vehicleRandom(runtime)-.5f),-y*speed*.08f+(vehicleRandom(runtime)-.5f),
                .5f+vehicleRandom(runtime)},.2f,.8f,45);
    }
}

StorylandNativeBody vehicleBody(const StorylandRuntimeVehicle& vehicle,float yaw) {
    StorylandNativeBody body{std::max(0.3f,vehicle.halfLength),std::max(0.25f,vehicle.halfWidth),
        0.20f,std::max(.5f,vehicle.bodyHeight),yaw};
    const auto& definition=vehicle.nativeDefinition;
    if(vehicle.pedestrianSweep.model==definition.modelId)
        body.impactVehicleIdentity=vehicle.pedestrianSweep.identity;
    body.collectRoadContacts=definition.domain==StorylandVehicleDomain::Road;
    body.vcsCollision=definition.vcsModelLayout;
    body.pspCollision=definition.pspCollision;
    if(vehicle.vcsTrafficRail.active)body.sectorLists=0x198;
    if(definition.collision) {
        body.collision=definition.collision.get();
        body.collisionTransform=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,{0,0,0},yaw,
            definition.previewMinimumZ,vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,
            vehicle.bodyPitch+vehicle.roadPitch,definition.domain==StorylandVehicleDomain::Water),definition.previewRoot);
    }
    return body;
}
StorylandNativeBody supportedVehicleBody(const StorylandNativeWorld& world,
    const StorylandRuntimeVehicle& vehicle,const StorylandNativeTrafficActor& actor,
    bool placeOnGround=false) {
    auto body=vehicleBody(vehicle,actor.yaw);
    if(actor.water)return body;
    const float c=std::cos(actor.yaw*radians),s=std::sin(actor.yaw*radians);
    const auto& definition=vehicle.nativeDefinition;
    const auto sample=[&](float x,float y,float& z,StorylandNativePoint* normal=nullptr) {
        return vehicleGroundHeight(world,actor.position.x+c*x-s*y,actor.position.y+s*x+c*y,actor.position.z,z,normal);
    };
    if(definition.hasNativeSuspension&&!definition.wheels.empty()) {
        struct Support {
            float offset=0,height=0;
            unsigned count=0;
            void add(float position,float z) {offset+=position;height+=z;++count;}
        } front,rear,left,right;
        StorylandNativePoint tyreNormal{};
        for(const auto& wheel:definition.wheels) {
            const float longitudinal=wheel.previewPivot[1]-definition.previewRoot[13];
            const float lateral=definition.previewRoot[12]-wheel.previewPivot[0];
            StorylandNativePoint normal;
            float height=0;
            if(!sample(longitudinal,lateral,height,&normal)||normal.z<.8f)continue;
            (wheel.front?front:rear).add(longitudinal,height);
            (lateral>=0?left:right).add(lateral,height);
            tyreNormal.x+=normal.x;tyreNormal.y+=normal.y;tyreNormal.z+=normal.z;
        }
        const auto slope=[](const Support& a,const Support& b) {
            if(!a.count||!b.count)return 0.0f;
            const float span=a.offset/a.count-b.offset/b.count;
            const float rise=a.height/a.count-b.height/b.count;
            return span>.1f&&std::fabs(rise)<span*.7f?std::atan2(rise,span)/radians:0.0f;
        };
        body.pitch=slope(front,rear);
        if(definition.twoWheels()&&tyreNormal.z>0)
            body.roll=std::atan2(tyreNormal.x*s-tyreNormal.y*c,tyreNormal.z)/radians;
        else body.roll=slope(left,right);
    } else {
        float front=0,back=0,left=0,right=0;
        const float l=std::max(0.5f,vehicle.halfLength*0.8f),w=std::max(0.3f,vehicle.halfWidth*0.8f);
        if(sample(l,0,front)&&sample(-l,0,back)&&std::fabs(front-back)<l*1.4f)
            body.pitch=std::atan2(front-back,2*l)/radians;
        if(sample(0,w,left)&&sample(0,-w,right)&&std::fabs(left-right)<w*1.4f)
            body.roll=std::atan2(left-right,2*w)/radians;
    }
    if(definition.collision) {
        const bool dynamic=usesNativeVehicleSuspension(definition)&&!placeOnGround;
        body.collision=vehicle.nativeDefinition.collision.get();
        body.collisionTransform=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,{0,0,0},
            actor.yaw,definition.previewMinimumZ,vehicle.suspension,
            dynamic?vehicle.bodyRoll-vehicle.roadRoll:vehicle.bodyRoll+body.roll,
            dynamic?vehicle.bodyPitch+vehicle.roadPitch:vehicle.bodyPitch+body.pitch),definition.previewRoot);
    }
    return body;
}
void moveRoadVehicle(StorylandRuntimeVehicle& vehicle,StorylandNativeTrafficActor& actor,float seconds) {
    advanceVehicleVerticalDrift(vehicle,actor.position,seconds);
    if(!vehicle.positionFrozen&&seconds>0) {
        const float angle=actor.yaw*radians;
        actor.position.x+=(std::cos(angle)*vehicle.speed-std::sin(angle)*vehicle.lateralSpeed)*seconds;
        actor.position.y+=(std::sin(angle)*vehicle.speed+std::cos(angle)*vehicle.lateralSpeed)*seconds;
        const float rotation=vehicle.yawVelocity*seconds;
        const float c=std::cos(rotation*radians),s=std::sin(rotation*radians);
        const float speed=vehicle.speed,lateral=vehicle.lateralSpeed;
        vehicle.speed=c*speed+s*lateral;vehicle.lateralSpeed=c*lateral-s*speed;
        actor.yaw+=rotation;
    }
}
StorylandNativeMoveResult moveNativeVehicleBody(const StorylandNativeWorld& world,
    const StorylandNativeTrafficActor& from,const StorylandNativeTrafficActor& desired,
    const StorylandRuntimeVehicle& vehicle);

void resolveRoadVehicleSupport(StorylandRuntimeVehicle& vehicle,StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld& world,const StorylandNativePaths& paths,
    const StorylandNativeTrafficActor& previous,float seconds,float gravity) {
    applyVehicleGravity(vehicle,actor.position,world,seconds,gravity,actor.yaw);
    const bool nativeRoad=vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&
        bool(vehicle.nativeDefinition.collision);
    const auto moved=nativeRoad?moveNativeVehicleBody(world,previous,actor,vehicle):
        storylandMoveNativeBody(world,previous.position,actor.position,supportedVehicleBody(world,vehicle,actor));
    resolveVehicleBodyMovement(vehicle,actor,previous.position,moved,seconds);
    retainVehicleVerticalDrift(vehicle,previous.position,actor.position);
    if(nativeRoad&&!moved.clear) {
        const float rotation=(actor.yaw-previous.yaw)*radians;
        const float cosine=std::cos(rotation),sine=std::sin(rotation);
        const float speed=vehicle.speed,lateral=vehicle.lateralSpeed;
        vehicle.speed=cosine*speed-sine*lateral;
        vehicle.lateralSpeed=sine*speed+cosine*lateral;
        actor.yaw=previous.yaw;
    }
    const auto support=supportedVehicleBody(world,vehicle,actor);
    updateVehicleRoadReference(vehicle,support.pitch,-support.roll);
    if(actor.node<paths.nodes.size()&&actor.nextNode<paths.nodes.size()) {
        const auto& from=paths.nodes[actor.node].position;
        const auto& to=paths.nodes[actor.nextNode].position;
        const float length=distance(from,to);
        const float ratio=length>.001f?std::clamp(actor.distance/length,0.0f,1.0f):0.0f;
        actor.groundOffset=actor.position.z-(from.z+(to.z-from.z)*ratio);
    }
}
void settleRoadVehicle(StorylandRuntimeVehicle& vehicle,StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld& world,const StorylandNativePaths& paths,float seconds,float gravity,
    bool applyCoastingResistance=true) {
    const auto previous=actor;
    moveRoadVehicle(vehicle,actor,seconds);
    if(!vehicle.positionFrozen&&seconds>0) {
        vehicle.yawVelocity*=std::pow(vehicle.grounded?.92f:.99f,seconds*StorylandVehicleStepsPerSecond);
        const float resistance=vehicle.grounded&&applyCoastingResistance?
            (vehicle.handbrake?vehicle.handlingBrake:.7f):0;
        vehicle.speed=approach(vehicle.speed,0,resistance*seconds);
        vehicle.lateralSpeed*=std::exp(-seconds*(vehicle.grounded?5.0f:.05f));
    }
    resolveRoadVehicleSupport(vehicle,actor,world,paths,previous,seconds,gravity);
}
bool settleParkedRoadMotion(StorylandRuntimeVehicle& vehicle) {
    const auto& definition=vehicle.nativeDefinition;
    if(definition.domain!=StorylandVehicleDomain::Road||!vehicle.grounded||!vehicle.contactsValid||
        vehicle.positionFrozen||vehicle.water.immersion>0||vehicle.wrecked||
        !usesNativeVehicleSuspension(definition))return false;
    const auto& wheels=definition.physicalWheels();
    unsigned front=0,rear=0;
    bool gentle=true;
    for(size_t line=0;line<wheels.size()&&line<vehicle.wheelContacts.size();++line) {
        if(!vehicle.wheelContacts[line])continue;
        (wheels[line].front?front:rear)++;
        const auto normal=VehicleContact::unit(vehicle.wheelContactNormals[line]);
        gentle=gentle&&normal.z>=.98f;
    }
    const bool supported=front>0&&rear>0&&(definition.twoWheels()||front+rear>=3);
    const float radius=std::hypot(vehicle.halfLength,vehicle.halfWidth);
    const float yawEdgeSpeed=vehicle.yawVelocity*radians*radius;
    if(!VehicleContact::parkedRoadAngularRest({vehicle.angularVelocity[0],vehicle.angularVelocity[1],
        vehicle.angularVelocity[2]},vehicle.springPitchVelocity,vehicle.springRollVelocity,radius))return false;
    if(!VehicleContact::parkedRoadRest({vehicle.speed,vehicle.lateralSpeed,
        vehicleVerticalVelocity(vehicle)},yawEdgeSpeed,vehicle.roadContactDeltaSpeed,supported,gentle))return false;
    vehicle.speed=0;
    vehicle.lateralSpeed=0;
    vehicle.yawVelocity=0;
    vehicle.angularVelocity={};
    return true;
}

StorylandNativePoint vehiclePhysicalOrigin(const StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor) {
    const auto& definition=vehicle.nativeDefinition;
    const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch),
        definition.previewRoot);
    return {frame[12],frame[13],frame[14]};
}

bool vehicleHasStaticRestSupport(const StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,const StorylandNativeWorld& world) {
    bool supported=false;
    for(size_t line=0;line<vehicle.wheelContacts.size();++line)if(vehicle.wheelContacts[line]) {
        supported=true;
        const auto point=vehicle.wheelContactPoints[line];
        uint8_t surface=0;StorylandNativePoint normal;
        // A wheel resting on a moving script object must keep running physics.
        const float fraction=storylandTraceNativeTrafficSurface(world,
            {point.x,point.y,point.z+.02f},{point.x,point.y,point.z-.02f},surface,normal);
        if(!(fraction>=0&&fraction<1)||
            VehicleContact::dot(normal,vehicle.wheelContactNormals[line])<.99f)return false;
    }
    if(supported)return true;
    // Separation leaves a tangent body just outside the penetration query.
    // Probe one millimetre below it without moving or accelerating the body.
    auto probe=actor.position;probe.z-=.001f;
    StorylandNativeContact contact;
    storylandNativeBodyClear(world,probe,vehicleBody(vehicle,actor.yaw),&contact);
    return contact.valid&&contact.staticBuildingOrInfinite&&contact.normal.z>.1f;
}

void settleAbandonedBikeMotion(StorylandRuntimeVehicle& vehicle,const StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld& world) {
    if(!vehicle.nativeDefinition.twoWheels()||!vehicle.abandonedBody||vehicle.water.immersion>0||
        vehicle.positionFrozen||!vehicle.collisionEnabled||vehicle.craneCarried||vehicle.coopControlled||
        vehicle.bikeBeingPickedUp||vehicle.throttle!=0||(vehicle.braking&&!vehicle.wrecked)||
        !vehicleHasStaticRestSupport(vehicle,actor,world))return;
    const float cosine=std::cos(actor.yaw*radians),sine=std::sin(actor.yaw*radians);
    const StorylandNativePoint velocity{cosine*vehicle.speed-sine*vehicle.lateralSpeed,
        sine*vehicle.speed+cosine*vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)};
    // CBike::ProcessControl, VCS PS2 0x33CB3C-0x33CBF8 and reLCS Bike.cpp.
    // The host additionally requires current static support before stopping.
    constexpr float limit=.005f*StorylandNativePhysicsRate;
    if(!StorylandVehicleRest::finite(velocity)||std::fabs(velocity.x)>=limit||
        std::fabs(velocity.y)>=limit||std::fabs(velocity.z)>=limit)return;
    vehicle.speed=0;vehicle.lateralSpeed=0;vehicle.verticalSpeed=0;vehicle.suspensionVelocity=0;
    applyVehicleAngularDelta(vehicle,actor.yaw,{0,0,-vehicleAngularVelocity(vehicle,actor.yaw).z});
}

bool vehicleCanRest(const StorylandRuntimeVehicle& vehicle) {
    return vehicle.abandonedBody&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&
        usesNativeVehicleSuspension(vehicle.nativeDefinition)&&!vehicle.positionFrozen&&
        !vehicle.craneCarried&&!vehicle.coopControlled&&!vehicle.bikeBeingPickedUp&&
        vehicle.collisionEnabled&&vehicle.water.immersion<=0;
}

bool refreshSleepingVehicle(StorylandRuntimeVehicle& vehicle,StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld& world) {
    if(!vehicle.nativeRest.sleeping)return false;
    const auto origin=vehiclePhysicalOrigin(vehicle,actor);
    const StorylandNativePoint rotation{actor.yaw,vehicle.bodyPitch+vehicle.roadPitch,
        vehicle.bodyRoll-vehicle.roadRoll};
    const auto displacement=VehicleContact::subtract(origin,vehicle.nativeRest.previousOrigin);
    const auto turn=VehicleContact::subtract(rotation,vehicle.nativeRest.previousRotation);
    if(!vehicleCanRest(vehicle)||StorylandVehicleRest::hasMotion(
        {vehicle.speed,vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)},
        vehicleAngularVelocity(vehicle,actor.yaw))||!vehicle.nativeRest.poseValid||
        VehicleContact::dot(displacement,displacement)>1.0e-8f||
        VehicleContact::dot(turn,turn)>1.0e-8f) {
        vehicle.nativeRest={};
        return false;
    }
    const auto oldContacts=vehicle.wheelContacts;
    const auto oldPoints=vehicle.wheelContactPoints;
    const auto oldNormals=vehicle.wheelContactNormals;
    updateVehicleWheelContacts(vehicle,actor,world,0);
    bool unchanged=vehicleHasStaticRestSupport(vehicle,actor,world);
    for(size_t line=0;line<oldContacts.size()&&unchanged;++line) {
        unchanged=oldContacts[line]==vehicle.wheelContacts[line];
        if(!unchanged||!oldContacts[line])continue;
        const auto point=VehicleContact::subtract(oldPoints[line],vehicle.wheelContactPoints[line]);
        const auto normal=VehicleContact::subtract(oldNormals[line],vehicle.wheelContactNormals[line]);
        unchanged=VehicleContact::dot(point,point)<=1.0e-8f&&
            VehicleContact::dot(normal,normal)<=1.0e-8f;
    }
    if(!unchanged)vehicle.nativeRest={};
    return unchanged;
}

void updateVehicleRest(StorylandRuntimeVehicle& vehicle,const StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld& world,float seconds,bool scriptedWrecked=false) {
    if(vehicle.nativeRest.sleeping)return;
    if(!vehicleCanRest(vehicle)||!vehicleHasStaticRestSupport(vehicle,actor,world)) {
        vehicle.nativeRest={};
        return;
    }
    auto& rest=vehicle.nativeRest;
    const auto origin=vehiclePhysicalOrigin(vehicle,actor);
    const StorylandNativePoint rotation{actor.yaw,vehicle.bodyPitch+vehicle.roadPitch,
        vehicle.bodyRoll-vehicle.roadRoll};
    const auto travel=rest.poseValid?VehicleContact::subtract(origin,rest.previousOrigin):StorylandNativePoint{};
    const float cosine=std::cos(actor.yaw*radians),sine=std::sin(actor.yaw*radians);
    const StorylandNativePoint move{cosine*vehicle.speed-sine*vehicle.lateralSpeed,
        sine*vehicle.speed+cosine*vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)};
    rest.previousOrigin=origin;rest.previousRotation=rotation;rest.poseValid=true;
    if(!StorylandVehicleRest::advance(rest,move,vehicleAngularVelocity(vehicle,actor.yaw),
        travel,seconds,vehicle.wrecked||scriptedWrecked))return;
    vehicle.speed=0;vehicle.lateralSpeed=0;vehicle.verticalSpeed=0;vehicle.suspensionVelocity=0;
    vehicle.yawVelocity=0;vehicle.springPitchVelocity=0;vehicle.springRollVelocity=0;
    vehicle.nativeVerticalDrift=0;
    vehicle.angularVelocity={};vehicle.longitudinalAcceleration=0;
    vehicle.wheelSpringImpulses={};vehicle.wheelDampingImpulses={};
    vehicle.wheelTyreSlip={};vehicle.wheelTyreStates={};
}

void advancePassiveRoadVehicle(StorylandPlayTestRuntime& runtime,StorylandRuntimeVehicle& vehicle,
    StorylandNativeTrafficActor& actor,const StorylandNativeWorld& world,const StorylandNativePaths& paths,
    StorylandPassiveVehicleStatus status,bool driverMustBrake,float seconds) {
    vehicle.abandonedBody=status==StorylandPassiveVehicleStatus::Abandoned||
        status==StorylandPassiveVehicleStatus::Wrecked;
    if(!vehicle.abandonedBody)vehicle.nativeRest={};
    const auto& definition=vehicle.nativeDefinition;
    const float nativeForward=vehicle.speed/StorylandVehicleStepsPerSecond;
    const float nativeLateral=vehicle.lateralSpeed/StorylandVehicleStepsPerSecond;
    const float nativeVertical=vehicleVerticalVelocity(vehicle)/StorylandVehicleStepsPerSecond;
    const auto controls=storylandPassiveVehicleControls(paths.vcs,definition.twoWheels(),status,
        nativeForward*nativeForward+nativeLateral*nativeLateral+nativeVertical*nativeVertical,
        vehicle.steeringAngle,vehicle.bikeStandingOverride,false,driverMustBrake,definition.handlingFlags);
    vehicle.throttle=controls.throttle;
    vehicle.steeringAngle=controls.steering;
    vehicle.steeringInput=0;
    vehicle.steeringInputValid=true;
    vehicle.handbrake=controls.handbrake;
    const bool unattendedParked=status==StorylandPassiveVehicleStatus::Abandoned&&vehicle.parked&&
        !vehicle.hasDriver&&!vehicle.missionDriver;
    const bool holdAtRest=driverMustBrake||unattendedParked;
    // A normal driver exit requests the service brake. The abandoned handbrake
    // can release below its native cutoff, so retain service braking at rest.
    const float brakePedal=driverMustBrake||(unattendedParked&&!definition.twoWheels()&&
        std::hypot(vehicle.speed,vehicle.lateralSpeed)<.01f*StorylandVehicleStepsPerSecond)?
        std::max(1.0f,float(controls.brake)):float(controls.brake);
    vehicle.braking=brakePedal>0;
    if(controls.clearBikeLean)vehicle.bikeLeanInput=0;
    if(!vehicle.nativeRest.sleeping&&(holdAtRest||vehicle.abandonedBody||!vehicle.contactsValid))
        updateVehicleWheelContacts(vehicle,actor,world,0);
    // ProcessControl tests the motion left by collision processing before
    // another gravity/spring step; newly accumulated forces are not rest input.
    updateVehicleRest(vehicle,actor,world,seconds,status==StorylandPassiveVehicleStatus::Wrecked);
    if(refreshSleepingVehicle(vehicle,actor,world)) {
        if(definition.twoWheels()&&vehicle.bikeStandingOverride) {
            StorylandBikeDynamics::VisualLeanInput lean;
            lean.current=vehicle.bikeVisualLean;lean.standing=true;
            const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
                {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
                vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch),
                definition.previewRoot);
            lean.right={frame[0],frame[1],frame[2]};
            vehicle.bikeVisualLean=StorylandBikeDynamics::visualLean(definition,lean,seconds);
        }
        return;
    }
    const float previousSpeed=vehicle.speed;
    const float wetRoads=runtime.missionEnvironment?
        storylandNativeWetRoads(runtime.missionEnvironment->weatherState):0;
    const float brake=storylandRetailVehicleBrakeDelta(definition,brakePedal,seconds);
    applyVehicleTyreForces(vehicle,actor,0,brake,wetRoads,seconds,false,false,
        runtime.missionEnvironment?runtime.missionEnvironment->controllerMode:0,runtime.cheats.christmas);
    float& vertical=vehicleVerticalVelocity(vehicle);
    const float resistance=storylandRetailVehicleAirResistance(definition.dragMultiplier,
        std::hypot(vehicle.speed,vehicle.lateralSpeed,vertical),seconds);
    vehicle.speed*=resistance;
    vehicle.lateralSpeed*=resistance;
    vertical*=resistance;
    const float angularResistance=storylandNativeVehicleAngularResistance(definition.dragMultiplier,seconds);
    vehicle.yawVelocity*=angularResistance;
    vehicle.springPitchVelocity*=angularResistance;
    vehicle.springRollVelocity*=angularResistance;
    for(float& angularSpeed:vehicle.angularVelocity)angularSpeed*=angularResistance;
    if(holdAtRest)settleParkedRoadMotion(vehicle);
    vehicle.longitudinalAcceleration=(vehicle.speed-previousSpeed)/seconds;
    const auto previous=actor;
    moveRoadVehicle(vehicle,actor,seconds);
    resolveRoadVehicleSupport(vehicle,actor,world,paths,previous,seconds,runtime.gravity);
}
void recoverVehicle(const StorylandNativeWorld& world,StorylandNativeTrafficActor& actor,
    StorylandRuntimeVehicle& vehicle,float seconds,StorylandPlayTestRuntime* runtime=nullptr,int32_t vehicleSlot=-1) {
    if(!vehicle.collisionEnabled&&vehicle.nativeDefinition.vcsModelLayout&&
        vehicle.nativeDefinition.domain==StorylandVehicleDomain::Water)return;
    const auto body=supportedVehicleBody(world,vehicle,actor);
    StorylandNativeContact contact;
    if(storylandNativeBodyClear(world,actor.position,body,&contact))return;
    const auto move=storylandMoveNativeBody(world,actor.position,actor.position,body);
    if(move.clear)actor.position=move.position;
    // Separation fixes penetration, but does not replace a closing impulse.
    if(vehicle.collisionEnabled&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&contact.valid) {
        if(runtime)applyVehicleNativeObjectImpulse(*runtime,world,vehicle,actor,contact,vehicleSlot,seconds);
        else applyVehicleWorldImpulse(vehicle,actor,contact,seconds);
    }
}
bool characterCarClear(StorylandNativePoint point,const std::vector<StorylandNativeTrafficActor>& cars,
    const StorylandPlayTestRuntime& runtime) {
    for(size_t i=0;i<cars.size()&&i<runtime.vehicles.size();++i) {
        const auto& car=cars[i];const auto& v=runtime.vehicles[i];
        if(v.craneCarried||!v.collisionEnabled)continue;
        if(std::fabs(point.z-car.position.z)>1.6f)continue;
        const float x=point.x-car.position.x,y=point.y-car.position.y,c=std::cos(car.yaw*radians),s=std::sin(car.yaw*radians);
        const float dx=std::max(0.0f,std::fabs(x*c+y*s)-v.halfLength);
        const float dy=std::max(0.0f,std::fabs(-x*s+y*c)-v.halfWidth);
        if(dx*dx+dy*dy<0.33f*0.33f)return false;
    }
    return true;
}
bool overlapVehicles(const StorylandNativeTrafficActor& a,const StorylandRuntimeVehicle& av,
    const StorylandNativeTrafficActor& b,const StorylandRuntimeVehicle& bv,StorylandNativeContact* contact=nullptr) {
    if(av.craneCarried||bv.craneCarried||!av.collisionEnabled||!bv.collisionEnabled)return false;
    if(av.nativeDefinition.collision&&bv.nativeDefinition.collision)
        return storylandNativeVehicleBodiesOverlap(a.position,vehicleBody(av,a.yaw),b.position,vehicleBody(bv,b.yaw),contact);
    if(std::fabs(a.position.z-b.position.z)>2.0f) return false;
    const float ax=std::cos(a.yaw*radians),ay=std::sin(a.yaw*radians);
    const float bx=std::cos(b.yaw*radians),by=std::sin(b.yaw*radians);
    const float dx=b.position.x-a.position.x,dy=b.position.y-a.position.y;
    float smallestOverlap=std::numeric_limits<float>::infinity();
    StorylandNativePoint contactNormal{};
    for(const auto axis: {std::array<float,2>{ax,ay},std::array<float,2>{-ay,ax},
        std::array<float,2>{bx,by},std::array<float,2>{-by,bx}}) {
        const float ar=av.halfLength*std::fabs(ax*axis[0]+ay*axis[1])+av.halfWidth*std::fabs(-ay*axis[0]+ax*axis[1]);
        const float br=bv.halfLength*std::fabs(bx*axis[0]+by*axis[1])+bv.halfWidth*std::fabs(-by*axis[0]+bx*axis[1]);
        const float projected=dx*axis[0]+dy*axis[1];
        const float penetration=ar+br-std::fabs(projected);
        if(penetration<=-0.05f) return false;
        if(penetration<smallestOverlap) {
            smallestOverlap=penetration;
            contactNormal=VehicleContact::contactAxisAwayFromSecond(
                {axis[0],axis[1],0.0f},projected);
        }
    }
    if(contact) {
        contact->valid=true;
        contact->approximate=true;
        contact->normal=contactNormal;
        contact->penetration=std::max(0.0f,smallestOverlap);
        contact->point={(a.position.x+b.position.x)*0.5f,
            (a.position.y+b.position.y)*0.5f,
            (a.position.z+b.position.z)*0.5f+0.5f};
    }
    return true;
}
StorylandBikeFallDecision vehicleBikeImpact(const StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,const StorylandNativeContact& contact,float deltaSpeed,
    bool playerDriven) {
    if(!contact.valid||contact.approximate||!vehicle.nativeDefinition.twoWheels()||!vehicle.canBeDamaged||
        (vehicle.damageProofs&8u))return {};
    const auto body=vehicleBody(vehicle,contact.bodyYawValid?contact.bodyYaw:actor.yaw);
    const auto& frame=body.collisionTransform;
    const auto normal=VehicleContact::unit(contact.normal);
    const auto projection=[&](size_t axis) {
        return frame[axis]*normal.x+frame[axis+1]*normal.y+frame[axis+2]*normal.z;
    };
    const uint8_t direction=storylandNativeHitDirection(actor.yaw,-normal.x,-normal.y);
    return storylandBikeCollisionFall(vehicle.nativeDefinition.vcsModelLayout,
        vehicle.nativeDefinition.modelId,deltaSpeed/StorylandNativePhysicsRate,playerDriven,
        vehicle.scriptHandle>=0,projection(4),projection(0),projection(8),normal.z,
        direction,{normal.x,normal.y,normal.z});
}

uint32_t bikePhysicsTime(const StorylandPlayTestRuntime& runtime) {
    return runtime.missionEnvironment?runtime.missionEnvironment->gameMilliseconds:
        uint32_t(std::max(0.0f,runtime.elapsed)*1000.0f);
}

StorylandBikeFallDecision vehicleBikeRecordedImpact(const StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,bool playerDriven) {
    if(vehicle.vcsJetSkiContactImpulse<=0||vehicle.mass<=0)return {};
    StorylandNativeContact contact;
    contact.valid=true;
    const auto& normal=vehicle.vcsJetSkiContactNormal;
    contact.normal={normal[0],normal[1],normal[2]};
    return vehicleBikeImpact(vehicle,actor,contact,
        vehicle.vcsJetSkiContactImpulse*StorylandNativePhysicsRate/vehicle.mass,playerDriven);
}

StorylandBikeFallDecision vehicleBikeSpin(StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor,uint32_t now) {
    const auto& definition=vehicle.nativeDefinition;
    if(!definition.twoWheels()||!definition.collision)return {};
    if(vehicle.vcsJetSkiContactImpulse>0) {
        vehicle.bikeLastCollisionAt=now;
        vehicle.bikeCollisionTimeValid=true;
    }
    const auto angular=vehicleAngularVelocity(vehicle,actor.yaw);
    const auto body=vehicleBody(vehicle,actor.yaw);
    const auto& frame=body.collisionTransform;
    const float angle=actor.yaw*radians,c=std::cos(angle),sine=std::sin(angle);
    const StorylandNativePoint linear{c*vehicle.speed-sine*vehicle.lateralSpeed,
        sine*vehicle.speed+c*vehicle.lateralSpeed,vehicleVerticalVelocity(vehicle)};
    const float forward=(frame[4]*linear.x+frame[5]*linear.y+frame[6]*linear.z)/StorylandNativePhysicsRate;
    const bool wheelsOnGround=std::any_of(vehicle.wheelContactTimers.begin(),vehicle.wheelContactTimers.end(),
        [](float timer){return timer>0;});
    auto result=storylandBikeMotionFall(definition.vcsModelLayout,
        {angular.x/StorylandNativePhysicsRate,angular.y/StorylandNativePhysicsRate,
            angular.z/StorylandNativePhysicsRate},forward,definition.reverseVelocity,frame[10],
        wheelsOnGround,now,vehicle.bikeLastCollisionAt,vehicle.bikeCollisionTimeValid);
    if(result.eject&&vehicle.mass>0) {
        result.nativeImpulsePerMass=vehicle.vcsJetSkiContactImpulse/vehicle.mass;
        result.contactNormal=vehicle.vcsJetSkiContactNormal;
    }
    return result;
}

float transferVehicleContact(StorylandPlayTestRuntime& runtime,
    const StorylandNativeTrafficActor& firstActor,StorylandRuntimeVehicle& firstVehicle,
    const StorylandNativeTrafficActor& secondActor,StorylandRuntimeVehicle& secondVehicle,
    StorylandNativeContact& contact,float seconds,float* firstDeltaSpeed=nullptr) {
    const bool firstFixed=scriptVehicleFrozen(runtime,firstVehicle);
    const bool secondFixed=scriptVehicleFrozen(runtime,secondVehicle);
    if(firstDeltaSpeed)*firstDeltaSpeed=0;
    if(!contact.valid)return 0.0f;
    const auto firstSlot=size_t(&firstVehicle-runtime.vehicles.data());
    const auto secondSlot=size_t(&secondVehicle-runtime.vehicles.data());
    const uint64_t pairKey=(uint64_t(std::min(firstSlot,secondSlot))<<32)|
        uint64_t(std::max(firstSlot,secondSlot));
    if(runtime.vehicleContactPairsThisFrame.count(pairKey))return 0;
    const auto* playerVehicle=runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<runtime.vehicles.size()?
        &runtime.vehicles[size_t(runtime.occupiedVehicle)]:nullptr;
    const bool firstPlayer=&firstVehicle==playerVehicle&&runtime.playerVehicleSeat<0;
    const bool secondPlayer=&secondVehicle==playerVehicle&&runtime.playerVehicleSeat<0;
    const bool roadPair=firstVehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&
        secondVehicle.nativeDefinition.domain==StorylandVehicleDomain::Road;
    const bool nativePair=roadPair&&!contact.approximate&&!firstFixed&&!secondFixed;
    float strongestFirst=0,strongestSecond=0,strongestClosing=0,da=0,db=0;
    StorylandNativeContactPoint firstResolved{},secondResolved{};
    StorylandNativePoint frictionVelocityA{},frictionVelocityB{},frictionAngularA{},frictionAngularB{};
    const size_t contactCount=std::max<size_t>(1,contact.roadContacts.size());
    // Native moving-body processing applies each contact before calculating
    // the next contact's point velocity. Keep each body's damage contact apart.
    const auto applyContact=[&](const StorylandNativeContactPoint& point) {
        const auto normal=VehicleContact::unit(point.normal);
        if(VehicleContact::dot(normal,normal)<.5f)return;
        auto atPoint=contact;atPoint.point=point.point;
        auto first=firstFixed?VehicleContact::Body{}:vehicleBodyAtContact(firstVehicle,firstActor,atPoint);
        auto second=vehicleContactBody(secondVehicle,secondActor,point.point,secondFixed,true);
        if(contact.approximate) {
            first.arm=second.arm={};first.originArm=second.originArm={};
        }
        float impulseA=0,impulseB=0,closing=0;
        StorylandNativePoint forceA{},forceB{};
        if(nativePair) {
            const auto response=VehicleContact::dynamicRoadResponse(first,second,normal,
                firstVehicle.hitStaticWallThisFrame,secondVehicle.hitStaticWallThisFrame,firstPlayer,secondPlayer);
            impulseA=response.firstImpulse;impulseB=response.secondImpulse;closing=response.closingSpeed;
            forceA=response.firstForce;forceB=response.secondForce;
            first.arm=response.firstArm;second.arm=response.secondArm;
        } else {
            const auto hit=VehicleContact::impact(first,second,normal);
            impulseA=impulseB=hit.impulse;closing=hit.closingSpeed;
            forceA=VehicleContact::scale(normal,impulseA);forceB=VehicleContact::scale(normal,-impulseB);
        }
        if(impulseA<=0&&impulseB<=0)return;
        recordVehicleContactImpulse(firstVehicle,impulseA,normal,!contact.approximate);
        recordVehicleContactImpulse(secondVehicle,impulseB,VehicleContact::scale(normal,-1),!contact.approximate);
        applyVehicleImpulse(firstVehicle,firstActor.yaw,first,forceA,forceA);
        applyVehicleImpulse(secondVehicle,secondActor.yaw,second,forceB,forceB);
        if(nativePair&&!firstVehicle.nativeDefinition.vcsModelLayout&&firstVehicle.nativeDefinition.hasNativeSurfaceAdhesion) {
            auto frictionA=vehicleBodyAtContact(firstVehicle,firstActor,atPoint);
            auto frictionB=vehicleContactBody(secondVehicle,secondActor,point.point,false,true);
            frictionA.velocity=VehicleContact::add(frictionA.velocity,frictionVelocityA);
            frictionB.velocity=VehicleContact::add(frictionB.velocity,frictionVelocityB);
            frictionA.angularVelocity=VehicleContact::add(frictionA.angularVelocity,frictionAngularA);
            frictionB.angularVelocity=VehicleContact::add(frictionB.angularVelocity,frictionAngularB);
            const float coefficient=firstVehicle.nativeDefinition.surfaceAdhesion[
                VehicleContact::adhesionGroup(point.surfaceB)*6+VehicleContact::adhesionGroup(point.surfaceA)];
            const auto friction=VehicleContact::dynamicBodyFriction(frictionA,frictionB,normal,
                coefficient/float(contactCount),seconds);
            frictionVelocityA=VehicleContact::add(frictionVelocityA,VehicleContact::scale(friction.firstImpulse,frictionA.inverseMass));
            frictionVelocityB=VehicleContact::add(frictionVelocityB,VehicleContact::scale(friction.secondImpulse,frictionB.inverseMass));
            frictionAngularA=VehicleContact::add(frictionAngularA,VehicleContact::scale(
                VehicleContact::cross(frictionA.arm,friction.firstImpulse),frictionA.inverseTurnMass));
            frictionAngularB=VehicleContact::add(frictionAngularB,VehicleContact::scale(
                VehicleContact::cross(frictionB.arm,friction.secondImpulse),frictionB.inverseTurnMass));
        }
        if(impulseA>strongestFirst) {
            strongestFirst=impulseA;firstResolved=point;da=impulseA*first.inverseMass;
        }
        if(impulseB>strongestSecond) {
            strongestSecond=impulseB;secondResolved=point;db=impulseB*second.inverseMass;
        }
        strongestClosing=std::max(strongestClosing,closing);
    };
    if(roadPair&&!contact.approximate&&!contact.roadContacts.empty()) {
        for(const auto& point:contact.roadContacts)applyContact(point);
    } else applyContact({contact.point,contact.normal,contact.penetration,contact.surfaceA,
        contact.surfaceB,contact.pieceA,contact.pieceB});
    if(strongestFirst<=0&&strongestSecond<=0)return 0;
    applyVehicleVelocityDelta(firstVehicle,firstActor.yaw,frictionVelocityA,frictionAngularA);
    applyVehicleVelocityDelta(secondVehicle,secondActor.yaw,frictionVelocityB,frictionAngularB);
    runtime.vehicleContactPairsThisFrame.insert(pairKey);
    contact.point=firstResolved.point;contact.normal=firstResolved.normal;
    contact.penetration=firstResolved.penetration;contact.surfaceA=firstResolved.surfaceA;
    contact.surfaceB=firstResolved.surfaceB;contact.pieceA=firstResolved.pieceA;contact.pieceB=firstResolved.pieceB;
    if(firstDeltaSpeed)*firstDeltaSpeed=da;
    auto reverse=contact;
    reverse.bodyPositionValid=false;reverse.bodyYawValid=false;
    reverse.point=secondResolved.point;
    reverse.normal=VehicleContact::scale(secondResolved.normal,-1);
    reverse.penetration=secondResolved.penetration;
    reverse.surfaceA=secondResolved.surfaceB;reverse.surfaceB=secondResolved.surfaceA;
    reverse.pieceA=secondResolved.pieceB;reverse.pieceB=secondResolved.pieceA;
    if (runtime.coopConnected && !runtime.coopFriendlyFire &&
        ((firstVehicle.coopControlled && &secondVehicle == playerVehicle) ||
         (secondVehicle.coopControlled && &firstVehicle == playerVehicle))) {
        if (firstDeltaSpeed) *firstDeltaSpeed = 0;
        return 0;
    }
    if(!contact.approximate&&runtime.crime.vcs) {
        storylandEjectVcsMissionBikeRiders(runtime,firstActor,firstVehicle,
            vehicleBikeImpact(firstVehicle,firstActor,contact,std::fabs(da),firstPlayer));
        storylandEjectVcsMissionBikeRiders(runtime,secondActor,secondVehicle,
            vehicleBikeImpact(secondVehicle,secondActor,reverse,std::fabs(db),secondPlayer));
    }
    if(&secondVehicle==playerVehicle) {
        const auto fall=vehicleBikeImpact(secondVehicle,secondActor,reverse,std::fabs(db),secondPlayer);
        if(fall.eject&&(runtime.pendingBikeImpactVehicle!=runtime.occupiedVehicle||
            fall.damage>runtime.pendingBikeImpact.damage)) {
            runtime.pendingBikeImpactVehicle=runtime.occupiedVehicle;
            runtime.pendingBikeImpact=fall;
        }
    }
    const float impact=strongestClosing;
    if(impact>1&&secondVehicle.impactCooldown<=0) {
        const bool sourcePlayer=&firstVehicle==
            (runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<runtime.vehicles.size()?
                &runtime.vehicles[size_t(runtime.occupiedVehicle)]:nullptr);
        const size_t other=size_t(&secondVehicle-runtime.vehicles.data());
        const float damage=secondVehicle.nativeDefinition.vcsModelLayout?
            storylandVehicleCollisionDamage(secondVehicle,impact*5,sourcePlayer):
            (secondVehicle.canBeDamaged&&!(secondVehicle.damageProofs&8u)&&
                storylandLcsVehicleDamageSourceAllowed(runtime,other,sourcePlayer)?impact*5:0);
        secondVehicle.health=std::max(0.0f,secondVehicle.health-damage);
        if(damage>0)secondVehicle.visiblyDamaged=true;
        vehicleImpact(runtime,secondActor,secondVehicle,impact);
    }
    return impact;
}

void separateVehiclePairs(StorylandPlayTestRuntime& runtime,std::vector<StorylandNativeTrafficActor>& cars,
    const StorylandNativeWorld* world,float seconds,int32_t exitSeparationSlot=-1,
    float* exitSeparationRemaining=nullptr) {
    for(int pass=0;pass<4;++pass) {
        bool moved=false;
        for(size_t i=0;i<cars.size()&&i<runtime.vehicles.size();++i)
            for(size_t j=i+1;j<cars.size()&&j<runtime.vehicles.size();++j) {
                const auto& a=cars[i];const auto& b=cars[j];const auto& av=runtime.vehicles[i];const auto& bv=runtime.vehicles[j];
                const float separationX=a.position.x-b.position.x;
                const float separationY=a.position.y-b.position.y;
                const float pairReach=av.halfLength+av.halfWidth+bv.halfLength+bv.halfWidth+8.0f;
                if(separationX*separationX+separationY*separationY>pairReach*pairReach)continue;
                const bool frozenA=scriptVehicleFrozen(runtime,av),frozenB=scriptVehicleFrozen(runtime,bv);
                if(frozenA&&frozenB)continue;
                StorylandNativeContact contact;
                if(!av.collisionEnabled||!bv.collisionEnabled||!overlapVehicles(a,av,b,bv,&contact))continue;
                runtime.vehicles[i].bodyContact=runtime.vehicles[j].bodyContact=true;
                runtime.vehicles[i].lastCollidedSlot = int32_t(j);
                runtime.vehicles[j].lastCollidedSlot = int32_t(i);
                runtime.vehicles[i].pendingContactSlot=int32_t(j);
                runtime.vehicles[j].pendingContactSlot=int32_t(i);
                runtime.vehicles[i].pendingBodyImpact=runtime.vehicles[j].pendingBodyImpact=true;
                const float ac=std::cos(a.yaw*radians),as=std::sin(a.yaw*radians),bc=std::cos(b.yaw*radians),bs=std::sin(b.yaw*radians);
                StorylandNativePoint push{};
                if(contact.valid&&std::isfinite(contact.penetration)&&contact.penetration>0.0f) {
                    // Use the actual sphere contact depth when available. The
                    // visual extents can be smaller than the collision shape.
                    const float planar=contact.normal.x*contact.normal.x+contact.normal.y*contact.normal.y;
                    if(std::isfinite(planar)&&planar>=0.01f) {
                        const float correction=contact.penetration/planar;
                        push={contact.normal.x*correction,contact.normal.y*correction,0};
                    }
                } else {
                    float best=1e30f;
                    for(const auto axis:{std::array<float,2>{ac,as},std::array<float,2>{-as,ac},
                        std::array<float,2>{bc,bs},std::array<float,2>{-bs,bc}}) {
                        const float ar=av.halfLength*std::fabs(ac*axis[0]+as*axis[1])+av.halfWidth*std::fabs(-as*axis[0]+ac*axis[1]);
                        const float br=bv.halfLength*std::fabs(bc*axis[0]+bs*axis[1])+bv.halfWidth*std::fabs(-bs*axis[0]+bc*axis[1]);
                        const float d=(a.position.x-b.position.x)*axis[0]+(a.position.y-b.position.y)*axis[1];
                        const float penetration=ar+br+0.06f-std::fabs(d);
                        if(penetration<best) {
                            best=penetration;
                            const float correction=std::copysign(std::max(0.0f,penetration),d);
                            push={axis[0]*correction,axis[1]*correction,0};
                        }
                    }
                }
                const float pushLength=std::hypot(push.x,push.y);
                if(pushLength>0.5f) {push.x*=0.5f/pushLength;push.y*=0.5f/pushLength;}
                float deltaSpeed=0;
                transferVehicleContact(runtime,a,runtime.vehicles[i],b,runtime.vehicles[j],contact,seconds,&deltaSpeed);
                if(int(i)==runtime.occupiedVehicle) {
                    const auto fall=vehicleBikeImpact(av,a,contact,deltaSpeed,runtime.playerVehicleSeat<0);
                    if(fall.eject&&(runtime.pendingBikeImpactVehicle!=runtime.occupiedVehicle||
                        fall.damage>runtime.pendingBikeImpact.damage)) {
                        runtime.pendingBikeImpactVehicle=runtime.occupiedVehicle;
                        runtime.pendingBikeImpact=fall;
                    }
                }
                const bool exitingPair=exitSeparationRemaining&&
                    (int32_t(i)==exitSeparationSlot||int32_t(j)==exitSeparationSlot);
                float correctionLength=std::hypot(push.x,push.y);
                if(exitingPair&&correctionLength>0) {
                    // Recovery is a positional correction, not a velocity. A
                    // pair can be visited in several passes and twice per
                    // frame; spending one shared time-based budget prevents
                    // teleporting the car (and its occupant) out of an overlap.
                    const float available=std::max(0.0f,*exitSeparationRemaining);
                    if(available<=0)continue;
                    if(correctionLength>available) {
                        const float scale=available/correctionLength;
                        push.x*=scale;push.y*=scale;
                        correctionLength=available;
                    }
                }
                const auto attempt=[&](float share) {
                    auto pa=a.position,pb=b.position;pa.x+=push.x*share;pa.y+=push.y*share;
                    pb.x-=push.x*(1-share);pb.y-=push.y*(1-share);
                    if(world) {
                        if(share>0) {
                            const auto ma=storylandMoveNativeBody(*world,a.position,pa,supportedVehicleBody(*world,av,a));
                            if(!ma.clear||distance(ma.position,pa)>.01f)return false;
                        }
                        if(share<1) {
                            const auto mb=storylandMoveNativeBody(*world,b.position,pb,supportedVehicleBody(*world,bv,b));
                            if(!mb.clear||distance(mb.position,pb)>.01f)return false;
                        }
                    }
                    moved=moved||pa.x!=a.position.x||pa.y!=a.position.y||pb.x!=b.position.x||pb.y!=b.position.y;
                    cars[i].position=pa;cars[j].position=pb;
                    if(exitingPair&&correctionLength>0)
                        *exitSeparationRemaining=std::max(0.0f,*exitSeparationRemaining-correctionLength);
                    return true;
                };
                if(frozenA)attempt(0);
                else if(frozenB)attempt(1);
                else {
                    const float firstInverseMass=1.0f/std::max(1.0f,av.mass);
                    const float secondInverseMass=1.0f/std::max(1.0f,bv.mass);
                    const float firstShare=firstInverseMass/(firstInverseMass+secondInverseMass);
                    if(!attempt(firstShare)&&!attempt(1.0f))attempt(0.0f);
                }
            }
        // Contact flags and pair order are unchanged on another pass unless a
        // vehicle moved. Keep all four passes available for dense pileups.
        if(!moved)break;
    }
}
bool storylandBikeWheelStepSupport(const StorylandNativeWorld& world,
    const StorylandRuntimeVehicle& vehicle,const StorylandNativePoint& movement,
    const StorylandNativeContact& contact,StorylandNativeBody& body) {
    const auto& definition=vehicle.nativeDefinition;
    if(!definition.motorcycle()||!definition.hasNativeSuspension||!definition.collision||
        !contact.valid||contact.approximate||contact.scriptObjectHandle>=0||
        contact.nativeInstance>=world.instances.size()||
        (!vehicle.grounded&&!std::any_of(vehicle.wheelContacts.begin(),vehicle.wheelContacts.end(),
            [](bool value){return value;})))return false;
    const float distance=std::hypot(movement.x,movement.y);
    if(!std::isfinite(distance)||distance<.00001f)return false;
    const float x=movement.x/distance,y=movement.y/distance;
    if(contact.normal.x*x+contact.normal.y*y>=-.05f||contact.normal.z<=.05f)return false;
    const float radius=definition.wheelRadius(false,vehicle.wheelRadius);
    if(!std::isfinite(radius)||radius<=.05f)return false;
    const auto& instance=world.instances[contact.nativeInstance];
    const auto collision=world.collisionModels.find(instance.modelId);
    if(collision==world.collisionModels.end())return false;
    const auto ground=[&](float forward,float lateral,float& height) {
        const float px=contact.point.x+x*forward-y*lateral;
        const float py=contact.point.y+y*forward+x*lateral;
        const StorylandNativePoint top{px,py,contact.point.z+radius};
        const StorylandNativePoint bottom{px,py,contact.point.z-radius*2};
        StorylandNativePoint normal;uint8_t surface=0;
        const float fraction=storylandTraceNativeVehicleGround(world,top,bottom,surface,&normal);
        if(!(fraction<1)||!std::isfinite(fraction)||normal.z<.8f)return false;
        height=top.z+(bottom.z-top.z)*fraction;
        return std::isfinite(height);
    };
    float before=0,after=0,far=0,left=0,right=0;
    if(!ground(-radius*.5f,0,before)||!ground(radius*.5f,0,after)||
        !ground(radius*2,0,far)||!ground(radius, radius*.5f,left)||
        !ground(radius,-radius*.5f,right))return false;
    const float rise=after-before;
    const float tolerance=std::max(.015f,radius*.15f);
    if(rise<=.005f||rise>radius||std::fabs(contact.point.z-after)>tolerance||
        std::fabs(far-after)>tolerance||std::fabs(left-after)>tolerance||
        std::fabs(right-after)>tolerance)return false;
    // Spread the measured rise across the wheel diameter. The resulting
    // support impulse follows the tyre's approach instead of a vertical wall.
    const float slope=rise/(2*radius);
    const float unit=1/std::sqrt(1+slope*slope);
    body.wheelStepModel=&collision->second;
    body.wheelStepInstance=contact.nativeInstance;
    body.wheelStepTop=after;
    body.wheelStepTolerance=tolerance;
    body.wheelStepMaximumLift=rise;
    body.wheelStepNormal={-x*slope*unit,-y*slope*unit,unit};
    return true;
}

StorylandNativeMoveResult moveNativeVehicleBody(const StorylandNativeWorld& world,
    const StorylandNativeTrafficActor& from,const StorylandNativeTrafficActor& desired,
    const StorylandRuntimeVehicle& vehicle) {
    StorylandNativeMoveResult result;
    result.position=from.position;
    const float travel=distance(from.position,desired.position);
    const float turn=std::remainder(desired.yaw-from.yaw,360.0f);
    const float radius=std::hypot(vehicle.halfLength,vehicle.halfWidth);
    const float rotation=std::fabs(turn)*radians*radius;
    if(!std::isfinite(travel)||travel>50||!std::isfinite(rotation))return result;
    const unsigned steps=std::max(1u,unsigned(std::ceil((travel+rotation)/.08f)));
    const StorylandNativePoint increment{(desired.position.x-from.position.x)/steps,
        (desired.position.y-from.position.y)/steps,(desired.position.z-from.position.z)/steps};
    auto pose=desired;
    pose.position=from.position;
    pose.yaw=from.yaw;
    for(unsigned step=0;step<steps;++step) {
        auto candidate=pose;
        candidate.position={pose.position.x+increment.x,pose.position.y+increment.y,
            pose.position.z+increment.z};
        candidate.yaw=step+1==steps?desired.yaw:from.yaw+turn*float(step+1)/steps;
        auto body=supportedVehicleBody(world,vehicle,candidate);
        auto moved=storylandMoveNativeBody(world,pose.position,candidate.position,body);
        if((moved.blocked||(moved.contact.valid&&moved.contact.normal.z<.85f))&&
            storylandBikeWheelStepSupport(world,vehicle,increment,moved.contact,body)) {
            const auto supported=storylandMoveNativeBody(world,pose.position,candidate.position,body);
            // Other contacts, walls, ceilings and invalid/recovered poses still
            // use the original full collision response.
            if(supported.clear&&!supported.blocked&&!supported.recovered)moved=supported;
        }
        if(moved.contact.valid) {
            const auto direction=VehicleContact::unit(VehicleContact::subtract(desired.position,from.position));
            const float opposition=-VehicleContact::dot(moved.contact.normal,direction);
            const float previousOpposition=-VehicleContact::dot(result.contact.normal,direction);
            const bool stronger=!result.contact.valid||opposition>previousOpposition+.0001f||
                (std::fabs(opposition-previousOpposition)<=.0001f&&
                    moved.contact.penetration>result.contact.penetration);
            if((moved.blocked&&!result.blocked)||
                (moved.blocked==result.blocked&&stronger))result.contact=moved.contact;
        }
        result.blocked=result.blocked||moved.blocked;
        result.recovered=result.recovered||moved.recovered;
        if(!moved.clear) {
            result.blocked=true;
            return result;
        }
        candidate.position=moved.position;
        pose=candidate;
    }
    result.position=pose.position;
    result.clear=true;
    return result;
}

bool vehicleWorldBlocked(const StorylandNativeWorld& world,const StorylandNativeTrafficActor& from,
    const StorylandNativeTrafficActor& to,const StorylandRuntimeVehicle& vehicle,StorylandNativePoint* collisionPoint=nullptr,
    StorylandNativeContact* contact=nullptr) {
    if(vehicle.nativeDefinition.collision) {
        const float travel=distance(from.position,to.position);
        const float turn=std::remainder(to.yaw-from.yaw,360.0f);
        const float rotation=std::fabs(turn)*radians*vehicle.halfLength;
        const int steps=std::max(1,int(std::ceil((travel+rotation)/.08f)));
        auto body=supportedVehicleBody(world,vehicle,to);
        std::vector<StorylandNativeBodySample> samples;
        samples.reserve(size_t(steps));
        const auto& definition=vehicle.nativeDefinition;
        for(int step=1;step<=steps;++step) {
            const float t=float(step)/steps;
            const StorylandNativePoint position{
                from.position.x+(to.position.x-from.position.x)*t,
                from.position.y+(to.position.y-from.position.y)*t,
                from.position.z+(to.position.z-from.position.z)*t};
            const float yaw=from.yaw+turn*t;
            body.yaw=yaw;
            body.collisionTransform=storylandVehicleMatrixProduct(
                storylandVehicleMeshFrame(definition,{0,0,0},yaw,definition.previewMinimumZ,
                    vehicle.suspension,usesNativeVehicleSuspension(definition)?
                        vehicle.bodyRoll-vehicle.roadRoll:vehicle.bodyRoll+body.roll,
                    usesNativeVehicleSuspension(definition)?
                        vehicle.bodyPitch+vehicle.roadPitch:vehicle.bodyPitch+body.pitch),
                definition.previewRoot);
            samples.push_back({position,body});
        }
        StorylandNativeContact hit;
        size_t blockedSample=0;
        const bool clear=steps==1?
            storylandNativeBodyClear(world,samples.front().position,samples.front().body,&hit):
            storylandNativeBodySweepClear(world,samples,&hit,&blockedSample);
        if(!clear) {
            if(contact&&hit.valid)*contact=hit;
            if(collisionPoint)*collisionPoint=hit.valid?hit.point:samples[blockedSample].position;
            return true;
        }
        return false;
    }
    const float length=std::hypot(to.position.x-from.position.x,to.position.y-from.position.y);
    const float rotation=std::fabs(std::remainder(to.yaw-from.yaw,360.0f))*radians*vehicle.halfLength;
    const int steps=std::clamp(int(std::ceil((length+rotation)/0.2f)),1,64);
    auto previous=from;
    const auto oldBody=supportedVehicleBody(world,vehicle,previous);
    const auto components=[&](const StorylandNativeTrafficActor& actor,const StorylandNativeBody& body) {
        return std::array<float,4>{std::cos(actor.yaw*radians),std::sin(actor.yaw*radians),
            std::tan(body.pitch*radians),std::tan(body.roll*radians)};
    };
    auto oldComponents=components(previous,oldBody);
    for(int step=1;step<=steps;++step) {
        auto current=to;
        const float t=float(step)/steps;
        current.position={from.position.x+(to.position.x-from.position.x)*t,
            from.position.y+(to.position.y-from.position.y)*t,from.position.z+(to.position.z-from.position.z)*t};
        current.yaw=from.yaw+std::remainder(to.yaw-from.yaw,360.0f)*t;
        const auto newBody=supportedVehicleBody(world,vehicle,current);
        const auto newComponents=components(current,newBody);
        for(float height:{0.4f,1.0f}) for(float side:{-vehicle.halfWidth,0.0f,vehicle.halfWidth})
            for(float longitudinal:{-vehicle.halfLength,0.0f,vehicle.halfLength}) {
                const auto point=[&](const StorylandNativeTrafficActor& actor,const std::array<float,4>& frame) {
                    const float x=frame[0],y=frame[1];
                    return StorylandNativePoint{actor.position.x+x*longitudinal-y*side,
                        actor.position.y+y*longitudinal+x*side,actor.position.z+height+
                            frame[2]*longitudinal+frame[3]*side};
                };
                const auto start=point(previous,oldComponents),end=point(current,newComponents);
                const float hit=storylandTraceNativeSegment(world,start,end);
                if(hit<1) {
                    if(collisionPoint)*collisionPoint={start.x+(end.x-start.x)*hit,start.y+(end.y-start.y)*hit,start.z+(end.z-start.z)*hit};
                    return true;
                }
            }
        previous=current;oldComponents=newComponents;
    }
    return false;
}

void advanceLcsScriptBoat(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    StorylandNativeTrafficActor& actor,StorylandRuntimeVehicle& vehicle,
    StorylandMissionEnvironment::VehicleScriptState& state,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t slot,float seconds,
    const StorylandPlayTestInput* playerInput=nullptr) {
    const auto& definition=vehicle.nativeDefinition;
    const auto& bounds=*definition.collision;
    const float mass=std::max(1.0f,definition.mass);
    // CBoat halves the general handling turn mass at construction.
    const float turnMass=std::max(1.0f,definition.turnMass*.5f);
    const float initialSpeed=vehicle.speed;
    const unsigned steps=std::max(1u,unsigned(std::ceil(seconds/.02f)));
    const float dt=seconds/steps,nativeStep=dt*StorylandVehicleStepsPerSecond;
    vehicle.parked=false;vehicle.handbrake=playerInput?playerInput->handbrake:state.autoPilotMission==0;
    vehicle.braking=playerInput?playerInput->backward:state.autoPilotMission==0;
    vehicle.boatAnchored=false;vehicle.boatAnchorHeading=10000;
    state.boatAnchored=false;state.boatAnchorHeading=10000;
    vehicle.engineOn=state.engineOn&&vehicle.health>0;
    for(unsigned step=0;step<steps;++step) {
        const auto previous=actor;
        const float angle=actor.yaw*radians,c=std::cos(angle),s=std::sin(angle);
        auto controls=StorylandLcsBoatControls{};
        if(playerInput&&vehicle.engineOn) {
            // CBoat::ProcessControlInputs filters the native brake and gas
            // separately. Reverse is 30% brake, not a car transmission gear.
            const float pedalBlend=1-std::pow(.9f,nativeStep),steerBlend=1-std::pow(.8f,nativeStep);
            vehicle.boatBrakeInput+=(float(playerInput->backward)-vehicle.boatBrakeInput)*pedalBlend;
            vehicle.boatBrakeInput=std::clamp(vehicle.boatBrakeInput,0.0f,1.0f);
            if(vehicle.boatBrakeInput<.05f) {
                vehicle.boatBrakeInput=0;
                vehicle.boatAcceleratorInput+=(float(playerInput->forward)-vehicle.boatAcceleratorInput)*pedalBlend;
                vehicle.boatAcceleratorInput=std::clamp(vehicle.boatAcceleratorInput,0.0f,1.0f);
            } else vehicle.boatAcceleratorInput=-vehicle.boatBrakeInput*.3f;
            vehicle.boatSteeringInput+=(float(playerInput->left)-float(playerInput->right)-
                vehicle.boatSteeringInput)*steerBlend;
            vehicle.boatSteeringInput=std::clamp(vehicle.boatSteeringInput,-1.0f,1.0f);
            controls.throttle=vehicle.boatAcceleratorInput;
            controls.steering=definition.steeringLock*radians*vehicle.boatSteeringInput*
                std::fabs(vehicle.boatSteeringInput);
        } else if(vehicle.engineOn&&state.autoPilotMission==14)
            controls=storylandLcsBoatControls(angle,state.targetX-actor.position.x,state.targetY-actor.position.y,
                std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicle.verticalSpeed),state.cruiseSpeed);
        vehicle.throttle=controls.throttle;vehicle.steeringAngle=controls.steering/radians;
        const float steerFactor=playerInput?std::clamp(1-vehicle.speed/StorylandVehicleStepsPerSecond*
            definition.tractionBias*(playerInput->handbrake?.5f:1.0f),0.0f,1.0f):1.0f;
        const float propellerSteering=controls.steering*steerFactor;
        const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
            {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
            0,0,0,true),definition.previewRoot);
        const auto propeller=storylandVehicleTransformPoint(frame,
            {0,bounds.minimum.y*definition.boatThrustY,bounds.minimum.z*definition.boatThrustZ});
        float propellerWater=0;
        if(storylandNativeWaterHeight(world,propeller[0],propeller[1],propellerWater)&&
            propeller[2]-.5f<propellerWater&&
            (std::fabs(controls.throttle)>.05f||std::hypot(vehicle.speed,vehicle.lateralSpeed)>.5f)) {
            float depth=propellerWater-(propeller[2]-.5f);
            depth=depth>1?1:depth*depth;
            const float armX=-definition.centerOfMass[0];
            const float armY=bounds.minimum.y*definition.boatThrustY-definition.centerOfMass[1];
            const float unitAcceleration=StorylandVehicleStepsPerSecond*StorylandVehicleStepsPerSecond;
            // Native velocity is metres per 1/50-second step. Convert the
            // propeller force once to SI before integrating the physical body.
            if(std::fabs(controls.throttle)>.01f) {
                const float acceleration=depth*controls.throttle*40*definition.engineAcceleration*unitAcceleration;
                const float rightAcceleration=std::sin(propellerSteering)*acceleration;
                const float forwardAcceleration=std::cos(propellerSteering)*acceleration;
                vehicle.speed+=forwardAcceleration*dt;
                vehicle.lateralSpeed-=rightAcceleration*dt;
                // CBoat also applies a right-force couple at GetUp(). With an
                // authored longitudinal centre of mass this contributes yaw.
                const float rightCouple=-rightAcceleration*definition.traction;
                vehicle.yawVelocity+=mass*(armX*forwardAcceleration-armY*rightAcceleration+
                    definition.centerOfMass[1]*rightCouple)/turnMass*dt/radians;
            }
            if(std::fabs(controls.throttle)<.05f) {
                // The native slow-ahead rudder remains effective when cruise
                // control reduces gas near the target speed.
                float force=std::min(definition.tractionLoss*vehicle.speed/StorylandVehicleStepsPerSecond,
                    .01f*turnMass);
                if(controls.throttle>.01f)force*= (.55f-std::fabs(controls.throttle))*(playerInput?1.3f:2.5f);
                if((controls.throttle<0&&force>0)||(controls.throttle>0&&force<0))force=-force;
                const float rightForce=depth*std::sin(propellerSteering)*force;
                vehicle.lateralSpeed-=rightForce/mass*unitAcceleration*dt;
                const float rightCouple=steerFactor>0?std::sin(propellerSteering)*force*.75f/steerFactor:0;
                vehicle.yawVelocity+=(-armY*rightForce+definition.centerOfMass[1]*rightCouple)/
                    turnMass*unitAcceleration*dt/radians;
            }
        }
        float surface=0;
        const bool inWater=storylandNativeWaterHeight(world,actor.position.x,actor.position.y,surface);
        if(inWater) {
            const float volume=storylandLcsBoatSubmergedVolume(definition,bounds.minimum.z,bounds.maximum.z,
                surface-frame[14]);
            if(volume>0) {
                if(playerInput&&playerInput->handbrake&&vehicle.speed>0)
                    vehicle.speed-=.1f*definition.suspensionLower*volume*vehicle.speed*nativeStep;
                const float nativeForward=vehicle.speed/StorylandVehicleStepsPerSecond;
                const float resistance=.001f*definition.suspensionForce*volume*volume*mass;
                const float magic=std::fabs((nativeForward*nativeForward+.05f)*resistance+1);
                vehicle.speed*=std::pow(definition.boatMoveResistance[1]/magic,.5f*nativeStep);
                vehicle.lateralSpeed*=std::pow(definition.boatMoveResistance[0]/magic,.5f*nativeStep);
            }
        }
        vehicle.yawVelocity*=std::pow(definition.boatTurnResistance[2],nativeStep);
        const float velocityX=c*vehicle.speed-s*vehicle.lateralSpeed;
        const float velocityY=s*vehicle.speed+c*vehicle.lateralSpeed;
        actor.position.x+=velocityX*dt;actor.position.y+=velocityY*dt;
        actor.yaw=std::remainder(actor.yaw+vehicle.yawVelocity*dt,360.0f);
        // Turning changes the local velocity components, not world momentum.
        const float nextC=std::cos(actor.yaw*radians),nextS=std::sin(actor.yaw*radians);
        vehicle.speed=nextC*velocityX+nextS*velocityY;
        vehicle.lateralSpeed=-nextS*velocityX+nextC*velocityY;
        float unusedForward=0,unusedSide=0;
        // Keep the existing vertical water body integration; horizontal drag
        // above is the native CBoat resistance and must not be applied twice.
        if(!storylandStepWaterVehicle(vehicle.water,actor.position.z,vehicle.verticalSpeed,
            unusedForward,unusedSide,vehicle.bodyHeight,surface,inWater,true,vehicle.health<=0,
            runtime.gravity,dt)) {
            vehicle.verticalSpeed-=runtime.gravity*dt;
            actor.position.z+=vehicle.verticalSpeed*dt;
        }
        const auto movement=storylandMoveNativeBody(world,previous.position,actor.position,vehicleBody(vehicle,actor.yaw));
        StorylandNativePoint collisionPoint=movement.position;
        const bool worldBlocked=!movement.clear||movement.blocked||
            vehicleWorldBlocked(world,previous,actor,vehicle,&collisionPoint);
        bool blocked=worldBlocked,playerCollision=false;
        const float travel=distance(previous.position,actor.position)+
            std::fabs(std::remainder(actor.yaw-previous.yaw,360.0f))*radians*vehicle.halfLength;
        const unsigned collisionSteps=std::max(1u,unsigned(std::ceil(travel/.1f)));
        for(unsigned collisionStep=1;collisionStep<=collisionSteps&&!blocked;++collisionStep) {
            auto sample=actor;const float fraction=float(collisionStep)/collisionSteps;
            sample.position={previous.position.x+(actor.position.x-previous.position.x)*fraction,
                previous.position.y+(actor.position.y-previous.position.y)*fraction,
                previous.position.z+(actor.position.z-previous.position.z)*fraction};
            sample.yaw=previous.yaw+std::remainder(actor.yaw-previous.yaw,360.0f)*fraction;
            for(size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other)
                if(other!=slot&&overlapVehicles(sample,vehicle,cars[other],runtime.vehicles[other])) {
                    blocked=true;playerCollision=int(other)==runtime.occupiedVehicle;break;
                }
        }
        if(blocked) {
            const float impact=std::hypot(vehicle.speed,vehicle.lateralSpeed);
            actor=previous;vehicleImpact(runtime,actor,vehicle,impact,worldBlocked?&collisionPoint:nullptr);
            if(vehicle.canBeDamaged&&storylandLcsVehicleDamageSourceAllowed(runtime,slot,playerCollision)&&
                !(vehicle.damageProofs&8u)) {
                const float previousHealth=vehicle.health;
                vehicle.health=std::max(0.0f,vehicle.health-impact*5);
                storylandCaptureVehicleFireSource(runtime,slot,{},true);
                if(previousHealth>0&&vehicle.health<=0)
                    storylandArmVehicleLethalExplosion(runtime,slot,{},false);
            }
            vehicle.speed=vehicle.lateralSpeed=vehicle.verticalSpeed=vehicle.yawVelocity=0;
            break;
        }
        actor.position=movement.position;
    }
    vehicle.longitudinalAcceleration=(vehicle.speed-initialSpeed)/seconds;
    vehicle.stoppedSeconds=std::fabs(vehicle.speed)<.2f?vehicle.stoppedSeconds+seconds:0;
    state.x=actor.position.x;state.y=actor.position.y;state.z=actor.position.z;
    state.heading=actor.yaw-90;state.speed=vehicle.speed;
}

void advanceVcsScriptBoat(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    StorylandNativeTrafficActor& actor,StorylandRuntimeVehicle& vehicle,
    StorylandMissionEnvironment::VehicleScriptState& state,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t slot,float seconds) {
    const auto& definition=vehicle.nativeDefinition;
    const float initialSpeed=vehicle.speed;
    const unsigned steps=std::max(1u,unsigned(std::ceil(seconds/.02f)));
    const float dt=seconds/float(steps),nativeStep=dt*StorylandNativePhysicsRate;
    vehicle.parked=false;
    vehicle.engineOn=state.engineOn&&vehicle.health>0;
    for(unsigned step=0;step<steps;++step) {
        const auto previous=actor;
        const float deltaX=state.targetX-actor.position.x;
        const float deltaY=state.targetY-actor.position.y;
        const float distanceToTarget=std::hypot(deltaX,deltaY);
        const bool arrived=distanceToTarget<=1.0f&&
            std::hypot(vehicle.speed,vehicle.lateralSpeed)<=.5f&&std::fabs(vehicle.yawVelocity)<=5.0f;
        if(arrived)vehicle.speed=vehicle.lateralSpeed=vehicle.yawVelocity=0.0f;
        // Use the existing target-speed steering controller until the VCS boat
        // AI steering routine has been verified independently.
        const float signedHeadingError=std::remainder(
            std::atan2(deltaY,deltaX)-actor.yaw*radians,2.0f*3.14159265358979323846f);
        const float headingError=std::fabs(signedHeadingError);
        const float headingScale=std::clamp(1.0f-headingError/3.14159265358979323846f,.25f,1.0f);
        const float requestedSpeed=std::min(std::max(0.0f,state.cruiseSpeed)*headingScale,
            distanceToTarget*.25f);
        const auto controls=arrived?StorylandLcsBoatControls{}:
            storylandLcsBoatControls(actor.yaw*radians,deltaX,deltaY,
                std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicle.verticalSpeed),requestedSpeed);
        vehicle.throttle=vehicle.engineOn?controls.throttle:0.0f;
        vehicle.steeringAngle=controls.steering/radians;
        const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
            {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
            vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,true),
            definition.previewRoot);
        const float c=std::cos(actor.yaw*radians),s=std::sin(actor.yaw*radians);
        std::array<float,3> velocity{(c*vehicle.speed-s*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
            (s*vehicle.speed+c*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
            vehicleVerticalVelocity(vehicle)/StorylandNativePhysicsRate};
        const auto angular=vehicleAngularVelocity(vehicle,actor.yaw);
        const auto contact=storylandEvaluateVcsBoatWater(definition,frame,velocity,
            std::array<float,3>{angular.x/StorylandNativePhysicsRate,angular.y/StorylandNativePhysicsRate,
                angular.z/StorylandNativePhysicsRate},vehicle.mass,nativeStep,[&](float x,float y) {
                StorylandBoatWaterSample water;
                water.available=storylandNativeWaterHeight(world,x,y,water.height);
                water.normal=storylandNativeWaterNormal(world,x,y);
                return water;
            });
        const auto propeller=storylandVcsBoatPropellerPoint(definition,frame);
        float propellerHeight=0,centerHeight=0;
        const bool propellerWater=storylandNativeWaterHeight(world,propeller[0],propeller[1],propellerHeight);
        const bool centerWater=storylandNativeWaterHeight(world,frame[12],frame[13],centerHeight);
        float yawImpulse=0;
        const auto force=storylandVcsBoatPropellerForce(definition,frame,velocity,
            contact.drowningDriver?0.0f:vehicle.throttle,controls.steering,false,
            vehicle.mass,nativeStep,propellerWater,propellerHeight,centerWater,centerHeight,&yawImpulse);
        const float inertia=std::max(1.0f,.5f*definition.turnMass*vehicle.turnMassMultiplier*
            (vehicle.heavy?5.0f:1.0f));
        float yawChange=storylandVcsBoatYawStep(vehicle.yawVelocity,
            yawImpulse/inertia*StorylandNativePhysicsRate/radians,
            contact.hasBuoyancy?definition.boatTurnResistance[2]:1.0f,nativeStep,dt);
        if(vehicle.engineOn&&contact.hasBuoyancy&&!contact.drowningDriver&&propellerWater&&
            propeller[2]-.5f<propellerHeight&&std::fabs(vehicle.throttle)>.05f&&!arrived) {
            // Approximate heading control until the VCS AI rudder routine is
            // recovered. Limit angular acceleration and preserve hull motion.
            const float targetYawRate=std::clamp(signedHeadingError/radians*1.5f,-30.0f,30.0f);
            const float rateCorrection=std::clamp(targetYawRate-vehicle.yawVelocity,-45.0f*dt,45.0f*dt);
            vehicle.yawVelocity+=rateCorrection;
            yawChange+=rateCorrection*dt*.5f;
        }
        for(size_t axis=0;axis<2;++axis)velocity[axis]+=force[axis]/vehicle.mass;
        if(contact.strongContact)velocity=storylandVcsBoatResistedVelocity(definition,frame,velocity,
            contact.submergedVolume,vehicle.mass,vehicle.vcsJetSkiAxes[0],false,nativeStep);
        const float velocityX=velocity[0]*StorylandNativePhysicsRate;
        const float velocityY=velocity[1]*StorylandNativePhysicsRate;
        actor.position.x+=velocityX*dt;actor.position.y+=velocityY*dt;
        actor.yaw=std::remainder(actor.yaw+yawChange,360.0f);
        const float nextC=std::cos(actor.yaw*radians),nextS=std::sin(actor.yaw*radians);
        vehicle.speed=nextC*velocityX+nextS*velocityY;
        vehicle.lateralSpeed=-nextS*velocityX+nextC*velocityY;
        const float horizontalTravel=std::hypot(actor.position.x-previous.position.x,
            actor.position.y-previous.position.y)+
            std::fabs(std::remainder(actor.yaw-previous.yaw,360.0f))*radians*vehicle.halfLength;
        if(!std::isfinite(horizontalTravel)||horizontalTravel>6.4f) {
            actor=previous;
            vehicle.speed=vehicle.lateralSpeed=vehicle.yawVelocity=0;
            runtime.vehiclePhysicsError="The scripted boat exceeded its collision movement limit.";
            return;
        }
        if(!applyVehicleWater(vehicle,actor.position,world,dt,runtime.gravity,true,actor.yaw,true,0,true)) {
            vehicle.verticalSpeed-=runtime.gravity*dt;
            actor.position.z+=vehicle.verticalSpeed*dt;
        }
        if(!std::isfinite(actor.position.x)||!std::isfinite(actor.position.y)||
            !std::isfinite(actor.position.z)||std::fabs(actor.position.z-previous.position.z)>6.4f) {
            actor=previous;
            vehicle.speed=vehicle.lateralSpeed=vehicle.verticalSpeed=vehicle.yawVelocity=0;
            runtime.vehiclePhysicsError="The scripted boat exceeded its collision movement limit.";
            return;
        }
        StorylandNativeMoveResult movement;
        if(vehicle.collisionEnabled)movement=storylandMoveNativeBody(world,previous.position,actor.position,
            vehicleBody(vehicle,actor.yaw));
        else {movement.position=actor.position;movement.clear=true;}
        StorylandNativePoint collisionPoint=movement.position;
        const bool worldBlocked=vehicle.collisionEnabled&&(!movement.clear||movement.blocked||
            vehicleWorldBlocked(world,previous,actor,vehicle,&collisionPoint));
        bool blocked=worldBlocked;
        const float travel=distance(previous.position,actor.position)+
            std::fabs(std::remainder(actor.yaw-previous.yaw,360.0f))*radians*vehicle.halfLength;
        if(!std::isfinite(travel)||travel>6.4f) {
            actor=previous;
            vehicle.speed=vehicle.lateralSpeed=vehicle.yawVelocity=0;
            runtime.vehiclePhysicsError="The scripted boat exceeded its collision movement limit.";
            return;
        }
        const unsigned collisionSteps=std::max(1u,unsigned(std::ceil(travel/.1f)));
        for(unsigned collisionStep=1;collisionStep<=collisionSteps&&!blocked;++collisionStep) {
            auto sample=actor;
            const float fraction=float(collisionStep)/float(collisionSteps);
            sample.position={previous.position.x+(actor.position.x-previous.position.x)*fraction,
                previous.position.y+(actor.position.y-previous.position.y)*fraction,
                previous.position.z+(actor.position.z-previous.position.z)*fraction};
            sample.yaw=previous.yaw+std::remainder(actor.yaw-previous.yaw,360.0f)*fraction;
            for(size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other)
                if(other!=slot&&overlapVehicles(sample,vehicle,cars[other],runtime.vehicles[other])) {
                    blocked=true;break;
                }
        }
        if(blocked) {
            const float impact=std::hypot(vehicle.speed,vehicle.lateralSpeed);
            actor=previous;
            vehicleImpact(runtime,actor,vehicle,impact,worldBlocked?&collisionPoint:nullptr);
            vehicle.speed=vehicle.lateralSpeed=vehicle.yawVelocity=0;
            break;
        }
        actor.position=movement.position;
    }
    vehicle.longitudinalAcceleration=(vehicle.speed-initialSpeed)/seconds;
    vehicle.stoppedSeconds=std::fabs(vehicle.speed)<.2f?vehicle.stoppedSeconds+seconds:0;
    state.x=actor.position.x;state.y=actor.position.y;state.z=actor.position.z;
    state.heading=actor.yaw-90;state.speed=vehicle.speed;state.movedByScript=false;
}

}
int storylandRemoteVehicleSlot(const StorylandPlayTestRuntime& runtime) {
    if(!runtime.missionEnvironment)return -1;
    const auto& environment=*runtime.missionEnvironment;
    const auto car=environment.missionVehicles.find(environment.remoteControl.vehicle);
    if(car==environment.missionVehicles.end()||car->second.deleted)return -1;
    const int32_t slot=car->second.spawnedSlot;
    return slot>=0&&size_t(slot)<runtime.vehicles.size()&&
        runtime.vehicles[size_t(slot)].scriptHandle==car->first?slot:-1;
}

bool storylandBurstPlayTestTyre(StorylandPlayTestRuntime& runtime,size_t slot,size_t wheel,
    bool applyForces) {
    if(slot>=runtime.vehicles.size())return false;
    auto& vehicle=runtime.vehicles[slot];
    if(!StorylandVehicleTyres::burst(vehicle.tyreStatus,vehicle.tyres,vehicle.nativeDefinition,
        vehicle.canBurstTyres,wheel,applyForces))return false;
    vehicle.nativeRest={};
    vehicle.vcsTrafficRail.active=false;
    if(runtime.missionEnvironment) {
        const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
        if(found!=runtime.missionEnvironment->missionVehicles.end()) {
            auto& scripted=found->second;
            scripted.tyreStatus[wheel]=StorylandVehicleTyres::Burst;
            if(scripted.scriptStatus==2)scripted.scriptStatus=3;
        }
    }
    vehicle.traction=std::max(0.0f,vehicle.nativeDefinition.traction*vehicle.tractionMultiplier)*
        storylandVehicleTyreGrip(vehicle);
    return true;
}

bool storylandHitPlayTestTyre(StorylandPlayTestRuntime& runtime,size_t slot,size_t wheel,
    const StorylandNativePoint& point,const StorylandNativePoint& normal) {
    if(slot>=runtime.vehicles.size()||wheel>=StorylandVehicleTyres::count(
        runtime.vehicles[slot].nativeDefinition))return false;
    const bool changed=storylandBurstPlayTestTyre(runtime,slot,wheel,true);
    for(unsigned particle=0;particle<4;++particle)
        vehicleParticle(runtime,StorylandParticleKind::Smoke,point,
            VehicleContact::scale(normal,.05f*StorylandVehicleStepsPerSecond),0,0,68,true);
    return changed;
}

unsigned storylandApplySpikeStripTyres(StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& cars,
    const std::array<StorylandNativePoint,12>& segments) {
    for(const auto& segment:segments)
        if(!std::isfinite(segment.x)||!std::isfinite(segment.y)||!std::isfinite(segment.z))return 0;
    const auto first=segments.front(),last=segments.back();
    const float range=distance(first,last);
    if(range<.1f)return 0;
    const float centerX=(first.x+last.x)*.5f,centerY=(first.y+last.y)*.5f;
    unsigned candidates=0,changed=0;
    for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size()&&candidates<15;++slot) {
        const auto& actor=cars[slot];
        if(std::hypot(actor.position.x-centerX,actor.position.y-centerY)>=range)continue;
        ++candidates;
        auto& vehicle=runtime.vehicles[slot];const auto& definition=vehicle.nativeDefinition;
        if(definition.nativeType!=0&&!definition.motorcycle())continue;
        const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
            {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
            vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,
            vehicle.bodyPitch+vehicle.roadPitch),definition.previewRoot);
        const StorylandNativePoint direction{frame[0]*2,frame[1]*2,frame[2]*2};
        for(size_t ray=0;ray<4;++ray) {
            const auto contact=vehicle.wheelContactPoints[ray];
            for(const auto& segment:segments)
                if(StorylandVehicleTyres::spikeContact(definition.wheelScale,
                    vehicle.wheelSpringRatios[ray],contact,segment)) {
                    const size_t tyre=definition.twoWheels()?ray/2:ray;
                    if(storylandHitPlayTestTyre(runtime,slot,tyre,
                        {contact.x,contact.y,contact.z+.15f},direction))++changed;
                }
        }
    }
    return changed;
}

int storylandVcsRemoteVehicleSlot(const StorylandPlayTestRuntime& runtime) {
    if(!runtime.missionEnvironment)return -1;
    const auto& environment=*runtime.missionEnvironment;
    const auto car=environment.missionVehicles.find(environment.remoteVehicle);
    if(car==environment.missionVehicles.end()||car->second.deleted||car->second.wrecked)return -1;
    const int32_t slot=car->second.spawnedSlot;
    return slot>=0&&size_t(slot)<runtime.vehicles.size()&&
        runtime.vehicles[size_t(slot)].scriptHandle==car->first?slot:-1;
}

bool storylandDetonateRemoteVehicle(StorylandPlayTestRuntime& runtime,bool contact) {
    if(!runtime.missionEnvironment)return false;
    auto& environment=*runtime.missionEnvironment;auto& remote=environment.remoteControl;
    const auto car=environment.missionVehicles.find(remote.vehicle);
    if(remote.ending||(!contact&&(remote.detonationDisabled||!environment.remoteDetonationEnabled))||
        car==environment.missionVehicles.end()||car->second.deleted||
        !environment.explodeMissionVehicle)return false;
    environment.explodeMissionVehicle(remote.vehicle);
    car->second.persistent=false;remote.ending=true;remote.restoreCamera=true;remote.lostAt=environment.gameMilliseconds;
    return true;
}

static bool storylandRcBanditHitsWheels(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t slot) {
    const auto& rc=runtime.vehicles[slot];const auto& definition=rc.nativeDefinition;
    if(rc.craneCarried||definition.modelId!=169||!definition.collision)return false;
    const auto& actor=cars[slot];
    const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        rc.suspension,rc.bodyRoll-rc.roadRoll,rc.bodyPitch+rc.roadPitch),definition.previewRoot);
    const auto& bounds=*definition.collision;
    for(size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other) {
        if(other==slot)continue;
        const auto& car=runtime.vehicles[other];const auto& model=car.nativeDefinition;
        if(car.craneCarried||model.nativeType!=0||model.modelId==169||std::fabs(cars[other].position.x-actor.position.x)>=10||
            std::fabs(cars[other].position.y-actor.position.y)>=10)continue;
        const auto carFrame=storylandVehicleMeshFrame(model,
            {cars[other].position.x,cars[other].position.y,cars[other].position.z},cars[other].yaw,model.previewMinimumZ,
            car.suspension,car.bodyRoll-car.roadRoll,car.bodyPitch+car.roadPitch);
        for(size_t wheel=0;wheel<model.wheels.size()&&wheel<4;++wheel) {
            if(car.wheelSpringRatios[wheel]>=1.0f&&(!car.hasDriver||car.parked))continue;
            const auto center=storylandVehicleInversePoint(frame,
                storylandVehicleTransformPoint(carFrame,model.wheels[wheel].previewPivot));
            const float radius=model.wheelScale*.25f;
            const float x=center[0]-std::clamp(center[0],bounds.minimum.x,bounds.maximum.x);
            const float y=center[1]-std::clamp(center[1],bounds.minimum.y,bounds.maximum.y);
            const float z=center[2]-std::clamp(center[2],bounds.minimum.z,bounds.maximum.z);
            if(x*x+y*y+z*z<radius*radius)return true;
        }
    }
    return false;
}

StorylandNativeMoveResult storylandMovePlayTestCharacter(const StorylandNativeWorld& world,
    const StorylandPlayTestRuntime& runtime,const StorylandNativePoint& from,const StorylandNativePoint& desired,
    int pedestrian,bool avoidPlayer,bool followGround,bool collideWithPedestrians,int ignoredVehicle) {
    if(pedestrian<0&&!avoidPlayer&&runtime.missionEnvironment&&
        !runtime.missionEnvironment->playerCollisionEnabled) {
        StorylandNativeMoveResult result{desired};
        if(runtime.missionEnvironment->playerDisableVerticalMovement) {
            result.position.z=from.z;
        }
        result.clear=true;
        return result;
    }
    const auto* environment=runtime.missionEnvironment;
    const StorylandNativeCollisionModel* playerCollision=nullptr;
    StorylandVehicleMatrix playerCollisionFrame{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    if(world.paths.vcs&&pedestrian<0&&!avoidPlayer&&environment&&environment->modelIdByName&&
        environment->characterOriginOffset&&std::isfinite(environment->heading)) {
        const int32_t model=environment->modelIdByName(environment->playerOutfit);
        const auto found=world.collisionModels.find(uint32_t(model));
        float originOffset=0;
        if(model>=0&&found!=world.collisionModels.end()&&!found->second.spheres.empty()&&
            found->second.boxes.empty()&&found->second.triangles.empty()&&
            environment->characterOriginOffset(0,originOffset)&&std::isfinite(originOffset)) {
            playerCollision=&found->second;
            const float angle=environment->heading*radians;
            playerCollisionFrame[0]=playerCollisionFrame[5]=std::cos(angle);
            playerCollisionFrame[1]=std::sin(angle);playerCollisionFrame[4]=-playerCollisionFrame[1];
            playerCollisionFrame[14]=originOffset;
        }
    }
    auto separated=from;
    const auto sweep=[&](const StorylandNativePoint& a,const StorylandNativePoint& b) {
        return followGround?storylandMoveNativeCharacter(world,a,b):
            storylandMoveNativeBody(world,a,b,storylandNativeCharacterBody());
    };
    const auto constrain=[&](StorylandNativePoint p) {
        for(size_t carIndex=0;carIndex<runtime.movementCars.size();++carIndex) {
            const auto& car=runtime.movementCars[carIndex];
            if(!car.collisionEnabled||int32_t(carIndex)==ignoredVehicle||
                (pedestrian<0&&!avoidPlayer&&int32_t(carIndex)==runtime.exitedVehicleSlot&&
                 runtime.exitedVehicleIdentity&&carIndex<runtime.vehicles.size()&&
                 runtime.vehicles[carIndex].pedestrianSweep.identity==runtime.exitedVehicleIdentity)||
                (pedestrian<0&&runtime.vehicleExitPose.active&&(!runtime.vehicleExitPose.nativeBailout||runtime.vehicleExitPose.nativeBikeFall)&&
                 int32_t(carIndex)==runtime.vehicleExitPose.sourceVehicle))continue;
            if(p.z>=car.position.z+car.height-.02f||p.z+1.8f<car.position.z+.2f)continue;
            const float c=std::cos(car.yaw*radians),s=std::sin(car.yaw*radians);
            float x=(p.x-car.position.x)*c+(p.y-car.position.y)*s,y=-(p.x-car.position.x)*s+(p.y-car.position.y)*c;
            const float l=car.halfLength+0.33f,w=car.halfWidth+0.33f;
            if(std::fabs(x)>=l||std::fabs(y)>=w)continue;
            if(carIndex<runtime.vehicles.size()) {
                const auto& vehicle=runtime.vehicles[carIndex];
                if(vehicle.nativeDefinition.vcsModelLayout&&vehicle.nativeDefinition.collision) {
                    const auto body=vehicleBody(vehicle,car.yaw);
                    auto matrix=body.collisionTransform;
                    matrix[12]+=car.position.x;matrix[13]+=car.position.y;matrix[14]+=car.position.z;
                    bool clear=false;
                    if(playerCollision&&storylandVcsOrdinaryBoat(vehicle.nativeDefinition)) {
                        // VCS 1FA018..1FA058 collides the actual ped and vehicle model COLs.
                        clear=true;
                        for(const auto& sphere:playerCollision->spheres) {
                            const auto center=storylandVehicleTransformPoint(playerCollisionFrame,
                                {sphere.center.x,sphere.center.y,sphere.center.z});
                            bool hit=false;
                            if(!storylandNativeSphereModelContact({p.x+center[0],p.y+center[1],p.z+center[2]},
                                sphere.radius,*body.collision,matrix,hit)||hit) {clear=false;break;}
                        }
                    } else clear=storylandNativeCharacterModelClear(p,*body.collision,matrix);
                    if(clear)continue;
                }
            }
            if(l-std::fabs(x)<w-std::fabs(y))x=std::copysign(l+0.002f,x==0?1:x);
            else y=std::copysign(w+0.002f,y==0?1:y);
            p.x=car.position.x+c*x-s*y;p.y=car.position.y+s*x+c*y;
        }
        const auto avoid=[&](StorylandNativePoint other,float radius,unsigned tie) {
            if(std::fabs(p.z-other.z)>1.4f)return;
            float x=p.x-other.x,y=p.y-other.y,l=std::hypot(x,y);
            if(l>=radius)return;
            if(l<1e-5f) {const float angle=float(tie%8)*0.78539816339f;x=std::cos(angle);y=std::sin(angle);l=1;}
            p.x=other.x+x/l*(radius+0.002f);p.y=other.y+y/l*(radius+0.002f);
        };
        if(collideWithPedestrians) {
            for(size_t i=0;i<runtime.movementPedestrians.size()&&i<runtime.pedestrians.size();++i) {
                const auto& other=runtime.pedestrians[i];
                if(int(i)==pedestrian||other.health<=0||other.renderAlpha==0||other.serviceVehicleIdentity)continue;
                if(other.scriptHandle>=0&&runtime.missionEnvironment&&
                    runtime.missionEnvironment->missionCharacters.count(other.scriptHandle))continue;
                avoid(runtime.movementPedestrians[i],0.62f,unsigned(i+pedestrian+2));
            }
            if(!avoidPlayer&&runtime.missionEnvironment)for(const auto& item:runtime.missionEnvironment->missionCharacters) {
                const auto& other=item.second;
                if(!other.alive||other.health<=0||!other.visible||other.renderAlpha==0||
                    other.removeFromWorld||!other.collisionEnabled||other.vehicle>=0||other.attached)continue;
                if(storylandPlayerReactionHoldsTarget(runtime.playerReaction,StorylandReactionTargetKind::Mission,
                    item.first,uint32_t(other.model)))continue;
                avoid({other.x,other.y,other.z},0.62f,uint32_t(item.first));
            }
            if(avoidPlayer&&runtime.occupiedVehicle<0)avoid(runtime.playerPosition,0.64f,unsigned(pedestrian+3));
        }
        return p;
    };
    StorylandNativeMoveResult result{from};
    // Resolve pre-existing dynamic overlap before sweeping normal motion.
    for(int iteration=0;iteration<8;++iteration) {
        const auto target=constrain(separated);
        if(distance(target,separated)<0.0001f)break;
        const auto move=sweep(separated,target);
        if(!move.clear)break;
        separated=move.position;result.recovered=true;
    }
    const StorylandNativePoint travel{desired.x-from.x,desired.y-from.y,desired.z-from.z};
    const float l=distance(desired,from);if(!std::isfinite(l)||l>50) {result.clear=false;result.blocked=true;return result;}
    const int steps=std::max(1,int(std::ceil(l/.1f)));
    auto position=separated;
    for(int step=0;step<steps;++step) {
        auto target=position;target.x+=travel.x/steps;target.y+=travel.y/steps;target.z+=travel.z/steps;
        const auto constrained=constrain(target);
        if(distance(target,constrained)>0.0001f) {
            result.blocked=true;
            if(distance(position,constrained)>l/steps+0.02f)continue;
        }
        const auto move=sweep(position,constrained);
        result.blocked|=move.blocked;result.recovered|=move.recovered;
        if(move.clear)position=move.position;
    }
    result.position=position;
    result.clear=storylandNativeBodyClear(world,position,storylandNativeCharacterBody())&&distance(position,constrain(position))<0.001f;
    return result;
}

static bool storylandAmbientPedContactMovable(const StorylandPlayTestRuntime& runtime,size_t index) {
    if(index>=runtime.pedestrians.size())return false;
    const auto& ped=runtime.pedestrians[index];
    return ped.health>0&&ped.renderAlpha>0&&ped.scriptHandle<0&&!ped.serviceVehicleIdentity&&!ped.water.active&&
        ped.coughTime<=0&&!ped.threatWaiting&&ped.threatAnimation<0&&!ped.bulletReaction.active(runtime.elapsed)&&
        !storylandPlayerReactionHoldsTarget(runtime.playerReaction,StorylandReactionTargetKind::Ambient,
            int32_t(index),ped.stats.modelId)&&
        (!runtime.missionEnvironment||!runtime.missionEnvironment->cutscene.playing);
}

static bool storylandAmbientPedContactAnimationAllowed(const StorylandRuntimePed& ped) {
    return !ped.melee.active&&!ped.ranged.active&&ped.fireFlash<=0&&
        ped.weaponCooldown<=0&&ped.reloading<=0;
}

static uint8_t storylandAmbientPedContactMoveState(const StorylandRuntimePed& ped,
    float requestedSpeed = 0) {
    if (ped.state == StorylandPedState::Walk) return 2;
    if (ped.state == StorylandPedState::Flee) return ped.fleeWalking ? 2 : 4;
    if (ped.state == StorylandPedState::Combat) {
        const float speed = std::max(ped.combatSpeed, requestedSpeed);
        return speed > 2.0f ? 4 : speed > .01f ? 2 : 1;
    }
    return 1;
}

static uint8_t storylandMissionPedContactMoveState(
    const StorylandMissionEnvironment::Character& character) {
    if (!character.walkingToTarget) return 1;
    return character.walkSpeed > 4 ? 5 : character.walkSpeed > 2 ? 4 : 2;
}

static bool storylandMissionPedContactBody(const StorylandMissionEnvironment::Character& character) {
    return character.alive&&character.health>0&&character.visible&&character.renderAlpha>0&&
        !character.removeFromWorld&&character.collisionEnabled&&character.vehicle<0&&!character.attached;
}

static bool storylandMissionPedContactMovable(const StorylandPlayTestRuntime& runtime,int32_t handle,
    const StorylandMissionEnvironment::Character& character) {
    if(!storylandMissionPedContactBody(character)||!runtime.missionEnvironment)return false;
    const auto& environment=*runtime.missionEnvironment;
    if(environment.cutscene.playing||character.networkControlled||character.positionFrozen||
        character.stayInSamePlace||character.disableVerticalMovement||character.animationId>=0||
        character.waitState!=0||character.crouch.active||character.crouch.poseFade.present||
        environment.characterVehicleTasks.count(handle)||environment.characterAttachments.count(handle)||
        environment.pedAnimationRequests.count(handle)||environment.scriptedCharacterAnimations.count(handle)||
        environment.mobilePhones.count(handle)||environment.vcsPedFalls.count(handle)||
        (environment.characterReactionOwned&&environment.characterReactionOwned(handle))||
        storylandPlayerReactionHoldsTarget(runtime.playerReaction,StorylandReactionTargetKind::Mission,
            handle,uint32_t(character.model)))return false;
    const auto combat=runtime.missionCombat.find(handle);
    return combat==runtime.missionCombat.end()||(!combat->second.water.active&&combat->second.coughTime<=0&&
        !storylandMissionBulletReactionActive(runtime,handle)&&
        (!combat->second.gravityPositionValid||(combat->second.grounded&&combat->second.landingTime<=0)));
}

static bool storylandMissionPedContactAnimationAllowed(const StorylandMissionCombatState& combat) {
    return !combat.melee.active&&combat.cooldown<=0&&combat.reloading<=0;
}

std::vector<StorylandPedContactObstacle> storylandPedContactObstacles(
    const StorylandPlayTestRuntime& runtime) {
    std::vector<StorylandPedContactObstacle> obstacles;
    obstacles.reserve(runtime.movementPedestrians.size()+
        (runtime.missionEnvironment?runtime.missionEnvironment->missionCharacters.size():0)+1);
    for(size_t index=0;index<runtime.movementPedestrians.size()&&index<runtime.pedestrians.size();++index) {
        const auto& ped=runtime.pedestrians[index];
        if(ped.health<=0||ped.renderAlpha==0||ped.water.active||ped.serviceVehicleIdentity)continue;
        if(ped.scriptHandle>=0&&runtime.missionEnvironment&&
            runtime.missionEnvironment->missionCharacters.count(ped.scriptHandle))continue;
        const auto& point=runtime.movementPedestrians[index];
        if(!std::isfinite(point.x)||!std::isfinite(point.y)||!std::isfinite(point.z))continue;
        const auto velocity=storylandFinitePedContactPoint(ped.contact.velocity)?
            ped.contact.velocity:StorylandNativePoint{};
        const uint8_t movement = storylandAmbientPedContactMoveState(ped);
        obstacles.push_back({uint64_t(index)+1,point,velocity,.31f,ped.contact.waitCredit,
            storylandAmbientPedContactMovable(runtime,index), movement == 4 || movement == 5, false});
    }
    if(runtime.missionEnvironment)for(const auto& item:runtime.missionEnvironment->missionCharacters) {
        const auto& character=item.second;
        if(!storylandMissionPedContactBody(character))continue;
        const StorylandNativePoint point{character.x,character.y,character.z};
        if(!std::isfinite(point.x)||!std::isfinite(point.y)||!std::isfinite(point.z))continue;
        const auto combat=runtime.missionCombat.find(item.first);
        const float credit=combat==runtime.missionCombat.end()?0:combat->second.contact.waitCredit;
        const bool movable=storylandMissionPedContactMovable(runtime,item.first,character);
        const float speed=movable&&character.walkingToTarget&&std::isfinite(character.walkSpeed)?
            std::max(0.0f,character.walkSpeed):0;
        const float heading=(character.heading+90)*radians;
        const StorylandNativePoint velocity=std::isfinite(heading)&&speed>0?
            StorylandNativePoint{std::cos(heading)*speed,std::sin(heading)*speed,0}:StorylandNativePoint{};
        const uint8_t movement = storylandMissionPedContactMoveState(character);
        obstacles.push_back({UINT64_C(0x100000000)|uint32_t(item.first),point,
            velocity,.31f,credit,movable, movement == 4 || movement == 5, character.creationSource == 2});
    }
    if(runtime.occupiedVehicle<0&&runtime.health>0&&runtime.vehicleAction==StorylandVehicleAction::None&&
        (!runtime.missionEnvironment||(runtime.missionEnvironment->playerCollisionEnabled&&
            !runtime.missionEnvironment->cutscene.playing))) {
        const auto point=runtime.missionEnvironment?StorylandNativePoint{runtime.missionEnvironment->x,
            runtime.missionEnvironment->y,runtime.missionEnvironment->z}:runtime.playerPosition;
        if(std::isfinite(point.x)&&std::isfinite(point.y)&&std::isfinite(point.z))
            obstacles.push_back({UINT64_MAX,point,runtime.pedestrianContactPlayerVelocity,.33f,0,false,
                runtime.playerMoveBlend > 1.8f, false});
    }
    return obstacles;
}

static void storylandStartPedContactAnimation(StorylandPlayTestRuntime& runtime,
    StorylandPedContactState& state,const StorylandPedContactPlan& plan,float heading,uint8_t movement) {
    if(!plan.contact||!plan.incomingBump||state.cooldown>0||state.active())return;
    const int32_t animation=storylandPedContactAnimation(runtime.crime.vcs,movement,heading,plan.normal);
    if(animation<0)return;
    const float duration=runtime.missionEnvironment&&runtime.missionEnvironment->animationDuration?
        runtime.missionEnvironment->animationDuration(0,animation):
        runtime.reactionBindings.duration?runtime.reactionBindings.duration(animation,0):0;
    if(!std::isfinite(duration)||duration<=0)return;
    state.animation=animation;
    state.animationTime=0;
    state.animationMotionTime=0;
    state.animationDuration=duration;
    state.cooldown=1.0f;
    state.contactNormal=plan.normal;
}

static void storylandCancelPedContactAnimation(StorylandPedContactState& state) {
    state.animation=-1;
    state.animationTime=0;
    state.animationDuration=0;
    state.animationMotionTime=0;
}

static bool storylandPedContactAreaContains(const StorylandMissionEnvironment::Character& character,
    const StorylandNativePoint& point) {
    const auto& area=character.behavior.area;
    return std::all_of(area.begin(),area.end(),[](float value){return std::isfinite(value);})&&
        point.x>=area[0]&&point.x<=area[2]&&point.y>=area[1]&&point.y<=area[3];
}

static StorylandNativeMoveResult storylandSweepPedContact(const StorylandNativeWorld& world,
    const StorylandPlayTestRuntime& runtime,const StorylandNativePoint& from,StorylandNativePoint desired,
    const StorylandMissionEnvironment::Character* character=nullptr) {
    const bool constrained=character&&character->behavior.areaEnabled&&
        storylandPedContactAreaContains(*character,from);
    const auto limit=[&](StorylandNativePoint point) {
        if(constrained) {
            const auto& area=character->behavior.area;
            point.x=std::clamp(point.x,area[0],area[2]);
            point.y=std::clamp(point.y,area[1],area[3]);
        }
        return point;
    };
    auto moved=storylandMovePlayTestCharacter(world,runtime,from,limit(desired),INT32_MAX,false,true,false);
    if(constrained&&moved.clear&&!storylandPedContactAreaContains(*character,moved.position)) {
        moved=storylandMovePlayTestCharacter(world,runtime,from,limit(moved.position),INT32_MAX,false,true,false);
        if(!moved.clear||!storylandPedContactAreaContains(*character,moved.position)) {
            moved={from};
            moved.clear=storylandNativeBodyClear(world,from,storylandNativeCharacterBody());
            moved.blocked=true;
        }
    }
    return moved;
}

static StorylandNativeMoveResult storylandMovePedContact(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,uint64_t identity,StorylandPedContactState& state,
    const StorylandNativePoint& from,const StorylandNativePoint& desired,float heading,float seconds,
    const std::vector<StorylandPedContactObstacle>& obstacles,bool animationAllowed,uint8_t movement,
    bool missionCharacter,const StorylandMissionEnvironment::Character* character=nullptr,
    const StorylandPedContactGoal* goal=nullptr) {
    const float step=std::clamp(seconds,0.0f,.1f);
    if(step<=0)return {from};
    if(!animationAllowed)storylandCancelPedContactAnimation(state);
    auto plan=storylandPlanPedContact(identity,state,from,desired,obstacles,step,.31f,goal,missionCharacter);
    if(animationAllowed)storylandStartPedContactAnimation(runtime,state,plan,heading,movement);
    if(state.active()||(state.animation>=0&&state.animationMotionTime<state.animationTime)) {
        if (storylandPedContactOwnsRoot(runtime.crime.vcs,state.animation)) {
            const float weight = state.weight();
            plan.destination.x = from.x + (plan.destination.x - from.x) * (1 - weight);
            plan.destination.y = from.y + (plan.destination.y - from.y) * (1 - weight);
            uint16_t flags = storylandPedContactAssociationFlags(runtime.crime.vcs,state.animation);
            if (runtime.missionEnvironment && runtime.missionEnvironment->animationAssociationFlags)
                runtime.missionEnvironment->animationAssociationFlags(0,state.animation,flags);
            if ((flags & 0x40u) && runtime.reactionBindings.rootDelta &&
                state.animationMotionTime < state.animationTime) {
                const auto root=runtime.reactionBindings.rootDelta(state.animation,0,
                    std::min(state.animationMotionTime,state.animationDuration),
                    std::min(state.animationTime,state.animationDuration));
                if(std::isfinite(root.x)&&std::isfinite(root.y)&&std::hypot(root.x,root.y)<2.0f) {
                    const float angle=heading*radians,c=std::cos(angle),s=std::sin(angle);
                    plan.destination.x+=(c*root.x+s*root.y)*weight;
                    plan.destination.y+=(s*root.x-c*root.y)*weight;
                }
            }
        }
        state.animationMotionTime=state.animationTime;
        if(!state.active())state.animation=-1;
    }
    const auto candidate=storylandClipPedContactMotion(identity,from,plan.destination,obstacles);
    auto result=storylandSweepPedContact(world,runtime,from,candidate,character);
    if(result.clear)state.velocity={(result.position.x-from.x)/step,(result.position.y-from.y)/step,0};
    else state.velocity={};
    return result;
}

StorylandNativeMoveResult storylandMoveAmbientPedestrian(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,size_t index,const StorylandNativePoint& from,
    const StorylandNativePoint& desired,float heading,float seconds,
    const std::vector<StorylandPedContactObstacle>& obstacles) {
    if(index>=runtime.pedestrians.size())return {from};
    auto& ped=runtime.pedestrians[index];
    if(ped.health>0&&!ped.water.active&&ped.bulletReaction.active(runtime.elapsed)) {
        ped.contact.clear();ped.combatSpeed=0;
        return {from};
    }
    if(!storylandAmbientPedContactMovable(runtime,index)) {
        ped.contact.clear();
        return storylandMovePlayTestCharacter(world,runtime,from,desired,int(index),true);
    }
    return storylandMovePedContact(runtime,world,uint64_t(index)+1,ped.contact,from,desired,
        heading,seconds,obstacles,storylandAmbientPedContactAnimationAllowed(ped),
        storylandAmbientPedContactMoveState(ped,seconds>0?
            std::hypot(desired.x-from.x,desired.y-from.y)/seconds:0),false);
}

bool storylandMoveMissionPedestrian(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,int32_t handle,
    const std::array<float,3>& desired,std::array<float,3>& result) {
    if(!runtime.missionEnvironment)return false;
    auto& environment=*runtime.missionEnvironment;
    const auto found=environment.missionCharacters.find(handle);
    if(found==environment.missionCharacters.end())return false;
    auto& character=found->second;
    const StorylandNativePoint from{character.x,character.y,character.z};
    const StorylandNativePoint destination{desired[0],desired[1],desired[2]};
    if(!std::isfinite(destination.x)||!std::isfinite(destination.y)||!std::isfinite(destination.z))return false;
    if(storylandMissionBulletReactionActive(runtime,handle)) {
        character.movementSpeed=0;
        result={from.x,from.y,from.z};
        return true;
    }
    auto& combat=runtime.missionCombat[handle];
    if(world.paths.vcs&&!combat.water.active) {
        float originOffset=0;
        if(character.avoidUnsupportedForwardStep&&(!environment.characterOriginOffset||
            !environment.characterOriginOffset(handle,originOffset)||!std::isfinite(originOffset)))return false;
        const auto support=storylandVcsPedForwardSupportProbe(world,
            character.avoidUnsupportedForwardStep,character.alive&&character.health>0,
            character.vehicle>=0,from,destination,character.heading,originOffset);
        if(environment.vcsPedFalls.count(handle)||!support.supported) {
            result={from.x,from.y,from.z};return true;
        }
    }
    auto& state=combat.contact;
    if(world.paths.vcs&&combat.water.active) {
        state.clear();
        result={from.x,from.y,from.z};
        if(combat.water.drowning||!character.alive||character.health<=0||
            character.positionFrozen||character.networkControlled||character.stayInSamePlace||
            character.attached||character.vehicle>=0||!character.collisionEnabled||
            character.disableVerticalMovement||environment.cutscene.playing)return true;
        const float seconds=std::min(.1f,float(environment.nativeFrameMilliseconds)*.001f);
        const float requested=std::hypot(destination.x-from.x,destination.y-from.y);
        const uint8_t movement=character.walkSpeed>4?5:character.walkSpeed>2?4:2;
        const float swimDistance=storylandStepPedSurfaceSwimming(combat.water,
            requested>0?movement:1,seconds,runtime.reactionBindings);
        auto target=from;
        if(requested>0) {
            const float scale=std::min(requested,swimDistance)/requested;
            target.x+=(destination.x-from.x)*scale;
            target.y+=(destination.y-from.y)*scale;
        }
        const auto moved=storylandMovePlayTestCharacter(world,runtime,from,target,
            INT32_MAX,false,false,false);
        if(moved.clear)result={moved.position.x,moved.position.y,moved.position.z};
        return true;
    }
    if(!character.collisionEnabled) {
        state.clear();
        if(world.paths.vcs) {
            result=character.disableVerticalMovement?desired:std::array<float,3>{from.x,from.y,from.z};
            return true;
        }
        const auto moved=storylandMovePlayTestCharacter(world,runtime,from,destination,-1,true);
        if(!moved.clear||!std::isfinite(moved.position.x)||!std::isfinite(moved.position.y)||
            !std::isfinite(moved.position.z))return false;
        result={moved.position.x,moved.position.y,moved.position.z};
        return true;
    }
    const float step=std::min(.1f,float(environment.nativeFrameMilliseconds)*.001f);
    StorylandNativeMoveResult moved;
    if(!storylandMissionPedContactMovable(runtime,handle,character)) {
        state.clear();
        if(!storylandMissionPedContactBody(character)||environment.cutscene.playing||
            character.networkControlled||character.positionFrozen||character.stayInSamePlace) {
            result={from.x,from.y,from.z};
            return true;
        }
        moved=storylandMovePlayTestCharacter(world,runtime,from,destination,INT32_MAX,false,true,false);
    } else {
        const auto obstacles=storylandPedContactObstacles(runtime);
        StorylandPedContactGoal seekGoal;
        const StorylandPedContactGoal* goal=nullptr;
        if(world.paths.vcs&&character.objective==0x0119&&character.walkingToTarget&&
            character.leader>=0&&character.objectiveTarget==character.leader) {
            seekGoal.position={character.targetX,character.targetY,character.objectiveHeight};
            seekGoal.radius=character.targetRadius;
            goal=&seekGoal;
        }
        moved=storylandMovePedContact(runtime,world,UINT64_C(0x100000000)|uint32_t(handle),state,
            from,destination,character.heading+90,step,obstacles,
            storylandMissionPedContactAnimationAllowed(combat),
            storylandMissionPedContactMoveState(character),character.creationSource==2,&character,goal);
        storylandRecordPedContactFrame(state,std::hypot(destination.x-from.x,destination.y-from.y),
            std::hypot(moved.position.x-from.x,moved.position.y-from.y),step,environment.nativeFrameCounter);
        if(state.blockedSeconds>.8f) {
            character.seekRoute.clear();
            character.seekRouteCursor=0;
            character.seekNode=UINT32_MAX;
        }
    }
    if(!moved.clear||!std::isfinite(moved.position.x)||!std::isfinite(moved.position.y)||
        !std::isfinite(moved.position.z))return false;
    result={moved.position.x,moved.position.y,moved.position.z};
    return true;
}

static void storylandResolvePedestrianContacts(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,std::vector<StorylandNativeTrafficActor>& pedestrians,float seconds,
    std::vector<StorylandPedContactObstacle>& obstacles) {
    if(runtime.missionEnvironment&&runtime.missionEnvironment->cutscene.playing)return;
    const float correction=std::clamp(seconds,0.0f,.1f)*1.25f;
    const auto resolve=[&](uint64_t identity,StorylandPedContactState& state,
        StorylandNativePoint position,float heading,bool animationAllowed,uint8_t movement,
        bool missionCharacter,const StorylandMissionEnvironment::Character* character) {
        if(!animationAllowed)storylandCancelPedContactAnimation(state);
        const auto plan=storylandPlanPedContact(identity,state,position,position,obstacles,seconds,
            .31f,nullptr,missionCharacter);
        if(animationAllowed)storylandStartPedContactAnimation(runtime,state,plan,heading,movement);
        if(state.animation>=0&&state.animationMotionTime<state.animationTime) {
            const auto moved=storylandMovePedContact(runtime,world,identity,state,position,position,
                heading,seconds,obstacles,animationAllowed,movement,missionCharacter,character);
            if(moved.clear)position=moved.position;
        }
        const auto target=storylandSeparatePedContact(identity,position,obstacles,correction);
        if(std::hypot(target.x-position.x,target.y-position.y)<.00001f)return position;
        const auto moved=storylandSweepPedContact(world,runtime,position,target,character);
        return moved.clear?moved.position:position;
    };
    for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
        auto& ped=runtime.pedestrians[index];
        if(!storylandAmbientPedContactMovable(runtime,index)) {
            ped.contact.clear();
            continue;
        }
        pedestrians[index].position=resolve(uint64_t(index)+1,ped.contact,pedestrians[index].position,
            pedestrians[index].yaw,storylandAmbientPedContactAnimationAllowed(ped),
            storylandAmbientPedContactMoveState(ped),false,nullptr);
        if(index<runtime.movementPedestrians.size())runtime.movementPedestrians[index]=pedestrians[index].position;
        storylandPublishPedContact(obstacles,uint64_t(index)+1,pedestrians[index].position,ped.contact);
    }
    if(runtime.missionEnvironment)for(auto& item:runtime.missionEnvironment->missionCharacters) {
        auto& character=item.second;
        auto& combat=runtime.missionCombat[item.first];
        auto& state=combat.contact;
        if(!storylandMissionPedContactMovable(runtime,item.first,character)) {
            state.clear();
            continue;
        }
        const auto position=resolve(UINT64_C(0x100000000)|uint32_t(item.first),state,
            {character.x,character.y,character.z},character.heading+90,
            storylandMissionPedContactAnimationAllowed(combat),
            storylandMissionPedContactMoveState(character),character.creationSource==2,&character);
        character.x=position.x;character.y=position.y;character.z=position.z;
        storylandPublishPedContact(obstacles,UINT64_C(0x100000000)|uint32_t(item.first),position,state);
    }
}

static void refreshMovementCars(StorylandPlayTestRuntime& runtime,const std::vector<StorylandNativeTrafficActor>& cars) {
    runtime.movementCars.clear();
    for(size_t i=0;i<cars.size()&&i<runtime.vehicles.size();++i)
        runtime.movementCars.push_back({cars[i].position,cars[i].yaw,runtime.vehicles[i].halfLength,
            runtime.vehicles[i].halfWidth,runtime.vehicles[i].bodyHeight,
            runtime.vehicles[i].collisionEnabled&&!runtime.vehicles[i].craneCarried});
}
#include "src/re/reVCS/vehicles/JetskiRuntime.inl"

static bool updateDetachedVehicleExit(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    StorylandNativePoint& player,float heading,float seconds,
    const std::vector<StorylandNativeTrafficActor>& cars) {
    if(runtime.playerJetSkiFallActive)
        return updateVcsJetSkiPlayerFall(runtime,world,player,heading,seconds);
    auto& pose=runtime.vehicleExitPose;
    if(!pose.active)return false;
    float waterSurface=0;
    if((pose.nativeBailout||(runtime.crime.vcs&&pose.animation==139))&&
        deepCharacterWater(world,player,waterSurface)) {
        runtime.jumpHorizontalVelocity={pose.velocity[0],pose.velocity[1]};
        runtime.jumpHorizontalValid=true;
        runtime.verticalSpeed=pose.velocity[2];
        pose={};return false;
    }
    if(runtime.missionEnvironment&&(runtime.missionEnvironment->cutscene.playing||
        runtime.missionEnvironment->playerWarped||runtime.missionEnvironment->activeVcsCharacterAttachment(0))) {
        pose={};return false;
    }
    if(!std::isfinite(seconds)||seconds<=0)return true;
    const float step=std::min(seconds,.1f);
    const uint32_t now=runtime.missionEnvironment?runtime.missionEnvironment->gameMilliseconds:
        uint32_t(std::max(0.0f,runtime.elapsed)*1000.0f);
    if(storylandVehicleExitCanGetUp(pose,now,runtime.grounded,runtime.health>0)) {
        const bool clear=cars.empty()?storylandNativeBodyClear(world,player,storylandNativeCharacterBody()):
            storylandVehicleExitPositionClear(runtime,world,cars,0,player,true);
        if(clear) {
            pose.recovery=StorylandVehicleExitRecovery::GetUp;
            pose.animation=pose.getUpAnimation;pose.group=0;
            pose.elapsed=0;pose.duration=pose.getUpDuration;
            pose.velocity={};pose.sourceVehicle=-1;
        }
    }
    const float duration=std::max(0.0f,pose.duration);
    const float elapsed=std::min(duration,pose.elapsed+step);
    const auto authored=runtime.vehicleExitRootDelta?
        runtime.vehicleExitRootDelta(pose.animation,pose.group,pose.elapsed,elapsed):StorylandNativePoint{};
    const float angle=heading*radians,c=std::cos(angle),sine=std::sin(angle);
    const bool wasGrounded=runtime.grounded;
    const float previousVerticalSpeed=pose.velocity[2];
    auto vertical=storylandPedVerticalStep(previousVerticalSpeed,runtime.gravity,step);
    if(pose.nativeBikeFall) {
        const auto motion=storylandPedFallMotion(pose.velocity,wasGrounded,runtime.gravity,step);
        pose.velocity=motion.velocity;
        vertical={motion.displacement[2],motion.velocity[2]};
    }
    StorylandNativePoint horizontal{pose.velocity[0]*step,pose.velocity[1]*step,0};
    if(pose.nativeBailout) {
        // Both native UpdatePosition functions replace supported velocity with
        // the association's motion. Airborne peds retain inherited velocity.
        if(runtime.grounded) {
            horizontal={c*authored.x+sine*authored.y,sine*authored.x-c*authored.y,0};
            pose.velocity[0]=horizontal.x/step;pose.velocity[1]=horizontal.y/step;
        }
    } else {
        horizontal.x+=c*authored.x+sine*authored.y;
        horizontal.y+=sine*authored.x-c*authored.y;
    }
    StorylandNativePoint target{player.x+horizontal.x,player.y+horizontal.y,
        player.z+vertical.displacement};
    pose.velocity[2]=vertical.velocity;
    float floor=0;
    uint8_t surface=runtime.groundSurface;
    bool hasFloor=world.collisionModels.empty();
    if(!hasFloor) {
        const float reference=std::max(player.z,target.z);
        const StorylandNativePoint top{target.x,target.y,reference+.85f};
        const StorylandNativePoint bottom{target.x,target.y,reference-5.0f};
        const float fraction=storylandTraceNativeGround(world,top,bottom,surface);
        if(fraction<1.0f) {
            floor=top.z+(bottom.z-top.z)*fraction;
            hasFloor=std::isfinite(floor);
        }
    }
    const bool landed=hasFloor&&target.z<=floor+.005f&&pose.velocity[2]<=0;
    if(landed) {target.z=floor;pose.velocity[2]=0;}
    const auto before=player;
    const auto moved=storylandMovePlayTestCharacter(world,runtime,player,target,-1,false,false);
    if(moved.clear)player=moved.position;
    if(moved.blocked&&std::hypot(player.x-before.x,player.y-before.y)<
        .15f*std::hypot(target.x-before.x,target.y-before.y)) {
        pose.velocity[0]=0;pose.velocity[1]=0;
    }
    runtime.grounded=landed&&std::fabs(player.z-floor)<.05f;
    if(runtime.grounded) {
        runtime.groundSurface=surface;
        if(pose.nativeBailout&&world.paths.vcs&&!wasGrounded) {
            const float contactSeconds=storylandVcsFallContactSeconds(
                before.z-floor,previousVerticalSpeed,runtime.gravity,step);
            const float impactVelocity=pose.nativeBikeFall?vertical.velocity:
                previousVerticalSpeed-runtime.gravity*contactSeconds;
            const float impact=storylandVcsFallImpactDamage(
                std::hypot(pose.velocity[0],pose.velocity[1]),impactVelocity,surface);
            const uint8_t direction=std::fabs(pose.velocity[0])>.5f||std::fabs(pose.velocity[1])>.5f?
                storylandNativeHitDirection(heading,-pose.velocity[0],-pose.velocity[1]):2;
            if(impact>0)runtime.inflictDamage(impact,8,storylandNativeFallWeapon(true),false,0,direction);
        }
    }
    runtime.verticalSpeed=pose.velocity[2];
    runtime.movementSpeed=step>0?std::hypot(player.x-before.x,player.y-before.y)/step:0;
    runtime.playerPosition=player;
    if(runtime.grounded)runtime.airborneTime=0;
    else runtime.airborneTime+=step;
    pose.elapsed=elapsed;
    if(elapsed>=duration&&pose.recovery!=StorylandVehicleExitRecovery::Fallen&&
        (!pose.nativeBikeFall||runtime.grounded)) {
        runtime.jumpHorizontalVelocity={pose.velocity[0],pose.velocity[1]};
        runtime.jumpHorizontalValid=!runtime.grounded;
        runtime.jumpFromLaunch=false;
        pose={};
    }
    return true;
}
static bool ejectBikeRider(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    StorylandNativePoint& player,float& heading,std::vector<StorylandNativeTrafficActor>& cars,
    size_t slot,const StorylandBikeFallDecision& decision) {
    if(!decision.eject)return false;
    auto& bike=runtime.vehicles[slot];
    const auto& actor=cars[slot];
    const auto& definition=bike.nativeDefinition;
    const bool vcs=definition.vcsModelLayout;
    const float angle=actor.yaw*radians,c=std::cos(angle),sine=std::sin(angle);
    StorylandVehicleExitPose pose;
    pose.animation=decision.animation;pose.group=0;pose.sourceVehicle=int32_t(slot);
    const float duration=runtime.reactionBindings.duration?runtime.reactionBindings.duration(pose.animation,0):0;
    if(!std::isfinite(duration)||duration<=0) {
        runtime.vehiclePhysicsError="Missing native bike fall association "+std::to_string(pose.animation)+".";
        return false;
    }
    pose.duration=duration;
    const std::array<float,3> inherited{(c*bike.speed-sine*bike.lateralSpeed)/StorylandNativePhysicsRate,
        (sine*bike.speed+c*bike.lateralSpeed)/StorylandNativePhysicsRate,
        vehicleVerticalVelocity(bike)/StorylandNativePhysicsRate};
    const uint32_t draw=decision.nativeWaterFall?0u:runtime.missionEnvironment?
        runtime.missionEnvironment->nextNativeRandom():storylandNativeRandom(runtime.populationRandom);
    if(!storylandBikeRiderVelocity(vcs,decision,runtime.playerMass,inherited,
        float(draw)/2147483648.0f,pose.velocity)) {
        runtime.vehiclePhysicsError="Invalid native bike fall force.";
        return false;
    }
    for(float& velocity:pose.velocity)velocity*=StorylandNativePhysicsRate;
    const auto chassis=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        bike.suspension,bike.bodyRoll-bike.roadRoll,bike.bodyPitch+bike.roadPitch),definition.previewRoot);
    const auto seat=storylandVehicleOccupantFrame(definition,{actor.position.x,actor.position.y,actor.position.z},
        actor.yaw,definition.previewMinimumZ,bike.suspension,bike.bodyRoll-bike.roadRoll,
        bike.bodyPitch+bike.roadPitch,runtime.playerVehicleSeat<0?0u:unsigned(runtime.playerVehicleSeat+1),
        actor.water,nullptr,0,bike.bikeVisualLean);
    float originOffset=0;
    auto* environment=runtime.missionEnvironment;
    if(environment&&environment->characterOriginOffset)
        environment->characterOriginOffset(vcs?0:1,originOffset);
    StorylandNativePoint exitPosition{seat[12],seat[13],seat[14]-originOffset};
    if(!std::isfinite(exitPosition.x)||!std::isfinite(exitPosition.y)||!std::isfinite(exitPosition.z)) {
        runtime.vehiclePhysicsError="Invalid native bike rider position.";
        return false;
    }
    // LCS limits this lift to rammed falls; VCS also raises motion falls.
    if(!decision.nativeWaterFall) {
        if(vcs||(!decision.nativeAngularFall&&!decision.nativeReverseFall)) {
            bool obstructed=true;
            if(storylandNativeBuildingSphereContact(world,{seat[12],seat[13],seat[14]+1.3f},.6f,obstructed)&&!obstructed)
                exitPosition.z+=.5f;
        }
        uint16_t flags=0;
        if(environment&&environment->animationAssociationFlags&&
            environment->animationAssociationFlags(0,pose.animation,flags)) {
            pose.getUpAnimation=storylandVehicleExitGetUpAnimation(flags);
            pose.getUpDuration=runtime.reactionBindings.duration(pose.getUpAnimation,0);
            if(std::isfinite(pose.getUpDuration)&&pose.getUpDuration>0) {
                pose.recovery=StorylandVehicleExitRecovery::Fallen;
                pose.getUpAfter=storylandVehiclePlayerFallDeadline(bikePhysicsTime(runtime),duration,0,false);
            }
        }
        pose.nativeBailout=true;
        pose.nativeBikeFall=true;
    }
    pose.active=true;
    runtime.vehicleExitPose=pose;
    player=exitPosition;
    heading=actor.yaw+(chassis[10]<0?180.0f:0.0f);
    const bool passenger=runtime.playerVehicleSeat>=0;
    scriptPlayerLeavesVehicle(runtime,bike);
    runtime.occupiedVehicle=-1;runtime.playerVehicleSeat=-1;
    runtime.vehicleAction=StorylandVehicleAction::None;runtime.transitionVehicle=-1;
    runtime.vehicleTransitionPrepared=false;runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
    if(!passenger) {bike.hasDriver=false;bike.missionDriver=false;bike.parked=false;}
    runtime.grounded=false;runtime.verticalSpeed=pose.velocity[2];runtime.airborneTime=0;
    runtime.jumpLaunching=false;runtime.jumpFromLaunch=false;runtime.jumpHorizontalValid=false;
    runtime.playerPosition=player;
    if(environment)environment->playerVehicleTransition=false;
    if(decision.damage>0)runtime.inflictDamage(decision.damage,8,vcs?42:39,false,0,decision.direction);
    refreshMovementCars(runtime,cars);
    return true;
}

static bool updateVcsHelicopterBailout(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    StorylandNativePoint& player,float& heading,std::vector<StorylandNativeTrafficActor>& cars,size_t target,float dt) {
    using Phase=StorylandVehiclePhase;
    auto& vehicle=runtime.vehicles[target];const auto& car=cars[target];
    auto* environment=runtime.missionEnvironment;
    const auto fail=[&](const std::string& reason) {
        runtime.vehiclePhysicsError="Could not jump from the helicopter: "+reason;
        return false;
    };
    float originOffset=0;
    if(!environment||!environment->characterOriginOffset||
        !environment->characterOriginOffset(0,originOffset)||!std::isfinite(originOffset)||
        !environment->characterBoneMatrix)return fail("original player origin/bone binding is unavailable.");
    if(!runtime.vehicleTransitionPrepared) {
        std::string error;
        if(!environment->ensureAnimationGroup||
            !environment->ensureAnimationGroup(StorylandVcsHelicopterBailoutGroup,error))
            return fail(error.empty()?"original heli animation bank is unavailable.":error);
        const float duration=environment->animationDuration?
            environment->animationDuration(StorylandVcsHelicopterBailoutGroup,StorylandVcsHelicopterBailoutAnimation):0;
        if(!std::isfinite(duration)||duration<=0||duration>=10)
            return fail("original heli_bail association has no valid duration.");
        vehicle.nativeDefinition.movingExitSeconds={duration,duration};
        vehicle.nativeDefinition.movingExitAssociations={StorylandVcsHelicopterBailoutAnimation,
            StorylandVcsHelicopterBailoutAnimation};
        vehicle.nativeDefinition.movingExitGroups={StorylandVcsHelicopterBailoutGroup,StorylandVcsHelicopterBailoutGroup};
        runtime.vehicleTiming.seconds.fill(0);
        runtime.vehicleTiming.seconds[unsigned(Phase::GetOut)]=duration;
        runtime.vehicleActionDuration=duration;runtime.vehicleActionTime=0;
        runtime.vehicleExitRight=false;runtime.vehicleExitRear=false;runtime.vehicleApproach.clear();
        runtime.vehicleTransitionPrepared=true;
        vehicle.parked=runtime.vehicleWasParked;
    }
    StorylandVehicleMatrix frame;
    if(!storylandVcsHelicopterBailoutFrame(vehicle.nativeDefinition,
        {car.position.x,car.position.y,car.position.z},car.yaw,vehicle.suspension,
        vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,frame))
        return fail("original vehicle frame or front-seat dummy is unavailable.");
    runtime.vehicleActionTime+=dt;
    runtime.vehiclePhase=storylandSampleVehicleTransition(runtime.vehicleAction,runtime.vehicleTiming,
        runtime.vehicleActionTime);
    player={frame[12],frame[13],frame[14]-originOffset};
    heading=std::atan2(frame[1],frame[0])/radians+90.0f;
    runtime.playerPosition=player;
    environment->x=player.x;environment->y=player.y;environment->z=player.z;environment->heading=heading-90;
    runtime.movementSpeed=0;runtime.playerMoveBlend=0;runtime.playerSprintBlend=0;
    storylandResetPlayerSprint(runtime);
    StorylandVehicleMatrix bone;
    if(!environment->characterBoneMatrix(0,StorylandVcsHelicopterBailoutCompletionBone,bone)||
        !std::all_of(bone.begin(),bone.end(),[](float value){return std::isfinite(value);}))
        return fail("actual heli_bail spine pose is unavailable.");
    if(runtime.vehiclePhase.phase!=Phase::Done)return true;

    // 2FE298/406EF8: the type-4 finish retains entity Z, except for water
    // below an unsupported exit. 219DD8 then takes bone-tag-3 world X/Y.
    std::array<float,2> ground{-100.0f,-100.0f};
    for(size_t index=0;index<ground.size();++index) {
        const float offset=index==0?0.0f:.1f;
        const StorylandNativePoint from{frame[12]+offset,frame[13]+offset,frame[14]+1};
        const StorylandNativePoint to{from.x,from.y,frame[14]-100};
        uint8_t surface=0;
        const float fraction=storylandTraceNativeGround(world,from,to,surface);
        if(std::isfinite(fraction)&&fraction>=0&&fraction<1)
            ground[index]=from.z+(to.z-from.z)*fraction;
    }
    const bool supported=storylandVcsHelicopterBailoutGroundAvailable(ground[0],ground[1]);
    float entityZ=frame[14],water=0;
    if(!supported&&storylandNativeWaterHeight(world,frame[12],frame[13],water)&&
        storylandVcsWaterDepthAllowsContact(frame[14],water)&&entityZ<water)entityZ=water-1;
    player={bone[12],bone[13],entityZ-originOffset};runtime.playerPosition=player;
    const bool passenger=runtime.playerVehicleSeat>=0;
    scriptPlayerLeavesVehicle(runtime,vehicle);
    runtime.occupiedVehicle=-1;runtime.playerVehicleSeat=-1;
    runtime.vehicleAction=StorylandVehicleAction::None;runtime.transitionVehicle=-1;
    runtime.vehicleTransitionPrepared=false;runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
    runtime.vehicleExitPose={};runtime.grounded=false;runtime.verticalSpeed=0;runtime.airborneTime=0;
    runtime.jumpLaunching=false;runtime.jumpFromLaunch=false;runtime.jumpHorizontalValid=false;
    runtime.jumpHorizontalVelocity={};runtime.jumpLaunchTime=0;
    if(!passenger) {vehicle.hasDriver=false;vehicle.missionDriver=false;vehicle.parked=false;}
    environment->playerVehicleTransition=false;
    environment->x=player.x;environment->y=player.y;environment->z=player.z;
    refreshMovementCars(runtime,cars);
    return true;
}

enum class StorylandVcsRoomSupport { Ground,RequiredWater,WaterOrGround,NativeWaterOutput };

static bool storylandVcsVehicleRoomClear(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,
    const StorylandVcsVehicleRoomQuery& query,StorylandVcsRoomSupport support) {
    if(target>=cars.size()||target>=runtime.vehicles.size())return false;
    const auto point=[](const std::array<float,3>& value) {
        return StorylandNativePoint{value[0],value[1],value[2]};
    };
    const auto trace=[&](StorylandNativePoint start,StorylandNativePoint end) {
        float fraction=storylandTraceNativeSectorSegment(world,start,end,0x7Bu);
        if(runtime.missionEnvironment)for(const auto& object:runtime.missionEnvironment->objects) {
            if(!object.collisionEnabled||object.area!=runtime.missionEnvironment->area||object.model<0)continue;
            const auto found=world.collisionModels.find(uint32_t(object.model));
            if(found==world.collisionModels.end()||!world.collisionModelEnabled(found->second))continue;
            StorylandNativePoint normal;
            storylandTraceCollisionModel(found->second,storylandScriptObjectMatrix(object.x,object.y,object.z,
                object.rotationX,object.rotationY,object.heading),start,end,fraction,normal);
        }
        return fraction;
    };
    if(trace(point(query.lineStart),point(query.lineEnd))<1)return false;
    const auto center=point(query.sphereCenter);
    bool hit=false;
    if(!storylandNativeWorldSphereContact(world,center,query.radius,0x7Bu,true,hit,
        runtime.vehicles[target].scriptHandle)||hit)return false;
    for(size_t index=0;index<cars.size()&&index<runtime.vehicles.size();++index) {
        const auto& vehicle=runtime.vehicles[index];
        if(index==target||!vehicle.collisionEnabled||vehicle.craneCarried)continue;
        const auto& actor=cars[index];
        const auto body=vehicleBody(vehicle,actor.yaw);
        if(body.collision) {
            auto matrix=body.collisionTransform;
            matrix[12]+=actor.position.x;matrix[13]+=actor.position.y;matrix[14]+=actor.position.z;
            if(!storylandNativeSphereModelContact(center,query.radius,*body.collision,matrix,hit)||hit)return false;
        } else {
            StorylandNativeCollisionModel bounds;
            bounds.minimum={-body.halfLength,-body.halfWidth,body.lower};
            bounds.maximum={body.halfLength,body.halfWidth,body.height};
            bounds.boxes.push_back({bounds.minimum,bounds.maximum,0,0});
            const auto matrix=storylandScriptObjectMatrix(actor.position.x,actor.position.y,actor.position.z,
                body.pitch,body.roll,actor.yaw);
            if(!storylandNativeSphereModelContact(center,query.radius,bounds,matrix,hit)||hit)return false;
        }
    }
    if(runtime.missionEnvironment)for(const auto& item:runtime.missionEnvironment->missionVehicles) {
        const auto& vehicle=item.second;
        if(item.first==runtime.vehicles[target].scriptHandle||vehicle.deleted||!vehicle.collisionEnabled||
            vehicle.spawnedSlot>=0)continue;
        const auto found=world.collisionModels.find(uint32_t(vehicle.model));
        if(found==world.collisionModels.end())continue;
        const auto matrix=storylandScriptObjectMatrix(vehicle.x,vehicle.y,vehicle.z,0,0,vehicle.heading);
        if(!storylandNativeSphereModelContact(center,query.radius,found->second,matrix,hit)||hit)return false;
    }
    const StorylandNativePoint top{center.x,center.y,1000};
    const float ceilingFraction=trace(center,top);
    const float ceiling=ceilingFraction<1?center.z+(top.z-center.z)*ceilingFraction:0;
    if(ceilingFraction<1&&center.z<ceiling&&ceiling<center.z+query.radius)return false;
    // Original 26EE50 initializes height to 6; the helicopter strong-contact
    // branch at 14EBC8 consumes that output without testing the return value.
    float ground=support==StorylandVcsRoomSupport::NativeWaterOutput?6.0f:0.0f;
    const bool water=support!=StorylandVcsRoomSupport::Ground&&
        storylandNativeWaterHeight(world,center.x,center.y,ground);
    if(support==StorylandVcsRoomSupport::RequiredWater&&!water)return false;
    if(support==StorylandVcsRoomSupport::Ground||(support==StorylandVcsRoomSupport::WaterOrGround&&!water)) {
        const StorylandNativePoint bottom{center.x,center.y,-1000};
        const float floorFraction=trace(center,bottom);
        if(floorFraction>=1)return false;
        ground=center.z+(bottom.z-center.z)*floorFraction;
    }
    return storylandVcsVehicleRoomSupport(ceiling,ground);
}

bool storylandVcsJetSkiRoomClear(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,
    const StorylandVcsJetSkiRoomQuery& query,bool strongWaterContact) {
    return storylandVcsVehicleRoomClear(runtime,world,cars,target,query,strongWaterContact?
        StorylandVcsRoomSupport::RequiredWater:StorylandVcsRoomSupport::Ground);
}

bool storylandVcsAutomobileRoomClear(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,
    const StorylandVcsVehicleRoomQuery& query) {
    if(target>=runtime.vehicles.size())return false;
    const auto& vehicle=runtime.vehicles[target];
    const auto& native=vehicle.nativeDefinition;
    if(!native.vcsModelLayout||(native.nativeType!=0&&!storylandVcsHelicopter(native)))return false;
    const bool amphibious=native.hasVcsModelInfoFlags&&(native.vcsModelInfoFlags&0x40u);
    const auto support=amphibious?StorylandVcsRoomSupport::WaterOrGround:
        vehicle.water.buoyant?StorylandVcsRoomSupport::NativeWaterOutput:StorylandVcsRoomSupport::Ground;
    return storylandVcsVehicleRoomClear(runtime,world,cars,target,query,support);
}

bool storylandVcsHelicopterRoomClear(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,
    const StorylandVcsVehicleRoomQuery& query) {
    return target<runtime.vehicles.size()&&storylandVcsHelicopter(runtime.vehicles[target].nativeDefinition)&&
        storylandVcsAutomobileRoomClear(runtime,world,cars,target,query);
}

bool storylandAutomobileRoomClear(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,
    const StorylandVcsVehicleRoomQuery& query) {
    if(target>=runtime.vehicles.size())return false;
    const auto& native=runtime.vehicles[target].nativeDefinition;
    if(native.vcsModelLayout)return storylandVcsAutomobileRoomClear(runtime,world,cars,target,query);
    return native.nativeType==0&&storylandVcsVehicleRoomClear(runtime,world,cars,target,query,
        StorylandVcsRoomSupport::Ground);
}

bool storylandVehicleExitDoorReserved(const StorylandPlayTestRuntime& runtime,size_t target,
    unsigned nativeSeat,bool rightHandSide,int32_t character) {
    if(target>=runtime.vehicles.size())return true;
    const bool twoWheels=runtime.vehicles[target].nativeDefinition.twoWheels();
    const unsigned reservation=storylandVehicleDoorReservation(nativeSeat,rightHandSide,twoWheels);
    if(character!=0&&runtime.transitionVehicle==int(target)&&runtime.vehicleTransitionPrepared&&
        runtime.vehicleAction!=StorylandVehicleAction::None&&
        (storylandVehicleDoorReservation(runtime.playerVehicleSeat<0?0u:unsigned(runtime.playerVehicleSeat+1),
            runtime.vehicleExitRight,twoWheels)&reservation)!=0)return true;
    if(!runtime.missionEnvironment)return false;
    for(const auto& entry:runtime.missionEnvironment->characterVehicleTasks) {
        const auto& task=entry.second;
        if(entry.first==character||task.vehicle!=runtime.vehicles[target].scriptHandle||!task.animating)continue;
        if((storylandVehicleDoorReservation(task.seat<0?0u:unsigned(task.seat+1),
            task.rightHandSide,twoWheels)&reservation)!=0)return true;
    }
    return false;
}

bool storylandVehicleExitSeatOccupied(const StorylandPlayTestRuntime& runtime,size_t target,
    unsigned nativeSeat,int32_t character) {
    if(target>=runtime.vehicles.size())return true;
    const auto& vehicle=runtime.vehicles[target];
    if(character!=0&&runtime.occupiedVehicle==int(target)&&
        (runtime.playerVehicleSeat<0?0u:unsigned(runtime.playerVehicleSeat+1))==nativeSeat)return true;
    if(runtime.missionEnvironment)for(const auto& entry:runtime.missionEnvironment->missionCharacters) {
        const auto& ped=entry.second;
        if(entry.first!=character&&ped.alive&&ped.vehicle==vehicle.scriptHandle&&
            (ped.passengerSeat<0?0u:unsigned(ped.passengerSeat+1))==nativeSeat)return true;
    }
    return nativeSeat==0&&vehicle.hasDriver;
}

static bool vehicleExitPositionClear(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,const StorylandNativePoint& position,
    bool allowMotorcycleOverlap,bool ignoreSourceVehicle) {
    if(target>=runtime.vehicles.size()||target>=cars.size()||
        !storylandNativeBodyClear(world,position,storylandNativeCharacterBody()))return false;
    for(size_t index=0;index<cars.size()&&index<runtime.vehicles.size();++index) {
        const auto& vehicle=runtime.vehicles[index];
        if(ignoreSourceVehicle&&index==target)continue;
        if(allowMotorcycleOverlap&&vehicle.nativeDefinition.motorcycle())continue;
        if(!vehicle.collisionEnabled||vehicle.craneCarried)continue;
        const auto& actor=cars[index];
        if(position.z>=actor.position.z+vehicle.bodyHeight-.02f||
            position.z+1.8f<actor.position.z+.2f)continue;
        if(vehicle.nativeDefinition.collision) {
            const auto body=vehicleBody(vehicle,actor.yaw);
            auto matrix=body.collisionTransform;
            matrix[12]+=actor.position.x;matrix[13]+=actor.position.y;matrix[14]+=actor.position.z;
            if(!storylandNativeCharacterModelClear(position,*body.collision,matrix))return false;
        } else {
            const float cosine=std::cos(actor.yaw*radians),sine=std::sin(actor.yaw*radians);
            const float dx=position.x-actor.position.x,dy=position.y-actor.position.y;
            if(std::fabs(dx*cosine+dy*sine)<vehicle.halfLength+.33f&&
                std::fabs(-dx*sine+dy*cosine)<vehicle.halfWidth+.33f)return false;
        }
    }
    return true;
}

bool storylandVehicleExitPositionClear(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,const StorylandNativePoint& position,
    bool allowMotorcycleOverlap) {
    return vehicleExitPositionClear(runtime,world,cars,target,position,allowMotorcycleOverlap,false);
}

bool storylandVehicleExitDestinationClear(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,const StorylandNativePoint& position) {
    return vehicleExitPositionClear(runtime,world,cars,target,position,false,true);
}

static bool storylandFindVehicleExitPositionWithSourceCheck(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,bool rightHandSide,
    const StorylandNativePoint& originalDoor,StorylandNativePoint& result,bool requireSourceClear) {
    if(target>=cars.size()||target>=runtime.vehicles.size())return false;
    const auto& actor=cars[target];const auto& vehicle=runtime.vehicles[target];
    const auto& native=vehicle.nativeDefinition;
    auto frame=vehicleBody(vehicle,actor.yaw).collisionTransform;
    frame[12]+=actor.position.x;frame[13]+=actor.position.y;frame[14]+=actor.position.z;
    const auto accept=[&](StorylandNativePoint point,bool roof=false) {
        float ground=0;
        if(!roof&&vehicleGroundHeight(world,point.x,point.y,actor.position.z,ground)&&
            std::fabs(ground-actor.position.z)<1.5f)point.z=ground;
        const bool clear=requireSourceClear?
            storylandVehicleExitPositionClear(runtime,world,cars,target,point,false):
            storylandVehicleExitDestinationClear(runtime,world,cars,target,point);
        if(!clear)return false;
        const StorylandNativePoint start{actor.position.x,actor.position.y,actor.position.z+.65f};
        const StorylandNativePoint end{point.x,point.y,point.z+.65f};
        if(storylandTraceNativeSectorSegment(world,start,end,0x7Bu)<1)return false;
        result=point;return true;
    };
    if(accept(originalDoor))return true;
    const auto minimum=native.collision?native.collision->minimum:
        StorylandNativePoint{-vehicle.halfWidth,-vehicle.halfLength,0};
    const auto maximum=native.collision?native.collision->maximum:
        StorylandNativePoint{vehicle.halfWidth,vehicle.halfLength,vehicle.bodyHeight};
    const auto local=[&](float x,float y,float z) {
        if(native.collision) {
            const auto point=storylandVehicleTransformPoint(frame,{x,y,z});
            return StorylandNativePoint{point[0],point[1],point[2]};
        }
        const float cosine=std::cos(actor.yaw*radians),sine=std::sin(actor.yaw*radians);
        return StorylandNativePoint{actor.position.x+cosine*y+sine*x,
            actor.position.y+sine*y-cosine*x,actor.position.z+z};
    };
    const float side=rightHandSide?maximum.x+.355f:minimum.x-.355f;
    for(unsigned section=0;section<4;++section)
        if(accept(local(side,minimum.y+(maximum.y-minimum.y)*float(section)/3,0)))return true;
    if(accept(local(0,minimum.y-.355f,0))||accept(local(0,maximum.y+.355f,0)))return true;
    if(accept(local(-side,minimum.y,0))||accept(local(-side,maximum.y,0)))return true;
    if(native.nativeType==0) {
        auto roof=local(0,0,maximum.z);
        roof.z+=.02f;
        if(accept(roof,true))return true;
    }
    return false;
}

bool storylandFindVehicleExitPosition(const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& cars,size_t target,bool rightHandSide,
    const StorylandNativePoint& originalDoor,StorylandNativePoint& result) {
    return storylandFindVehicleExitPositionWithSourceCheck(runtime,world,cars,target,rightHandSide,
        originalDoor,result,false);
}

static bool exitVcsOrdinaryBoat(StorylandPlayTestRuntime& runtime,StorylandNativePoint& player,
    float& heading,const std::vector<StorylandNativeTrafficActor>& cars,size_t target) {
    const auto& car=cars[target];auto& vehicle=runtime.vehicles[target];
    const auto& definition=vehicle.nativeDefinition;
    float originOffset=0;
    if(!runtime.missionEnvironment||!runtime.missionEnvironment->characterOriginOffset||
        !runtime.missionEnvironment->characterOriginOffset(0,originOffset)||!std::isfinite(originOffset)||
        !storylandVcsBoatEntryAvailable(definition)) {
        runtime.vehicleTransitionError="VCS boat exit requires the original player origin, seat and collision model.";
        vehicle.parked=runtime.vehicleWasParked;
        runtime.vehicleAction=StorylandVehicleAction::None;runtime.transitionVehicle=-1;
        runtime.vehicleTransitionPrepared=false;
        if(runtime.missionEnvironment)runtime.missionEnvironment->playerVehicleTransition=false;
        return false;
    }
    auto frame=vehicleBody(vehicle,car.yaw).collisionTransform;
    frame[12]+=car.position.x;frame[13]+=car.position.y;frame[14]+=car.position.z;
    const auto seat=storylandVehicleTransformPoint(frame,definition.dummyPositions[0]);
    auto origin=storylandVcsBoatExitOrigin(frame,seat,definition.collision->minimum.z);
    if(frame[10]>-.9f) {
        const StorylandNativePoint start{origin[0],origin[1],origin[2]},end{origin[0],origin[1],origin[2]-2.4f};
        float fraction=1;StorylandNativePoint normal;
        for(size_t index=0;index<cars.size()&&index<runtime.vehicles.size();++index) {
            const auto& other=runtime.vehicles[index];
            if(!other.collisionEnabled||other.craneCarried||!other.nativeDefinition.collision)continue;
            auto otherFrame=vehicleBody(other,cars[index].yaw).collisionTransform;
            otherFrame[12]+=cars[index].position.x;otherFrame[13]+=cars[index].position.y;
            otherFrame[14]+=cars[index].position.z;
            storylandTraceCollisionModel(*other.nativeDefinition.collision,otherFrame,start,end,fraction,normal);
        }
        if(fraction<1)origin[2]=start.z+(end.z-start.z)*fraction+1.04f;
    }
    const float cosine=std::cos(car.yaw*radians),sine=std::sin(car.yaw*radians);
    runtime.jumpHorizontalVelocity={cosine*vehicle.speed-sine*vehicle.lateralSpeed,
        sine*vehicle.speed+cosine*vehicle.lateralSpeed};
    runtime.jumpHorizontalValid=true;runtime.jumpLaunching=false;runtime.jumpFromLaunch=false;
    runtime.verticalSpeed=vehicle.verticalSpeed;runtime.grounded=true;runtime.airborneTime=0;
    player={origin[0],origin[1],origin[2]-originOffset};heading=car.yaw;
    scriptPlayerLeavesVehicle(runtime,vehicle);
    runtime.occupiedVehicle=-1;runtime.playerVehicleSeat=-1;
    vehicle.hasDriver=false;vehicle.missionDriver=false;vehicle.parked=false;
    runtime.vehicleAction=StorylandVehicleAction::None;runtime.transitionVehicle=-1;
    runtime.vehicleTransitionPrepared=false;runtime.vehiclePhase={};
    runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
    runtime.missionEnvironment->playerVehicleTransition=false;
    runtime.playerPosition=player;refreshMovementCars(runtime,cars);
    return true;
}

void storylandUpdatePlayTestVehicleDoor(StorylandPlayTestRuntime& runtime,size_t slot,
    const StorylandNativePoint& position,unsigned nativeSeat,bool rightHandSide,
    StorylandVehiclePhase phase,float seconds,bool quickJack) {
    if(slot>=runtime.vehicles.size())return;
    auto& vehicle=runtime.vehicles[slot];
    const auto& definition=vehicle.nativeDefinition;
    if(definition.twoWheels()||definition.vcsJetSki()||storylandVcsOrdinaryBoat(definition)||
        (definition.vcsModelLayout&&definition.nativeType==9))return;
    const unsigned door=storylandVehicleSeatDoor(nativeSeat,rightHandSide);
    const bool rearVan=definition.vanVehicle()&&nativeSeat>=2;
    const auto update=[&](unsigned selected) {
        if(selected>=vehicle.doorOpenRatios.size()||selected+2>=vehicle.doorDamage.size())return;
        if(vehicle.doorDamage[selected+2]==3)return;
        auto& ratio=vehicle.doorOpenRatios[selected];
        const float previous=std::clamp(ratio,0.0f,1.0f);
        ratio=quickJack&&!definition.vcsModelLayout&&phase==StorylandVehiclePhase::GetIn?
            storylandRetailDoorAnimation(previous,67,seconds,false):
            storylandVehicleDoorPhaseRatio(previous,phase,seconds,definition.busVehicle(),rearVan);
        const bool opened=previous==0&&ratio>0;
        const bool closed=previous>0&&ratio==0;
        if(!opened&&!closed)return;
        StorylandPlayTestSoundEvent sound(opened?StorylandPlayTestSound::VehicleDoorOpen:
            StorylandPlayTestSound::VehicleDoorClose);
        sound.vehicle=int32_t(slot);sound.position=position;sound.positioned=true;
        runtime.soundEvents.push_back(sound);
    };
    update(door);
    if(rearVan&&(phase==StorylandVehiclePhase::Open||phase==StorylandVehiclePhase::CloseInside))
        update(door^1u);
}

static bool storylandPlayerSeekingVehicle(const StorylandPlayTestRuntime& runtime,size_t target) {
    return int(target)==runtime.transitionVehicle&&
        (runtime.vehicleAction==StorylandVehicleAction::Enter||runtime.vehicleAction==StorylandVehicleAction::Hijack)&&
        (!runtime.vehicleTransitionPrepared||runtime.vehiclePhase.phase==StorylandVehiclePhase::Approach);
}

static void clearPlayerVehicleTransitionRequest(StorylandPlayTestRuntime& runtime,bool completed=false) {
    auto* environment=runtime.missionEnvironment;
    const bool entering=runtime.vehicleAction==StorylandVehicleAction::Enter||
        runtime.vehicleAction==StorylandVehicleAction::Hijack;
    if(environment) {
        environment->playerVehicleTransition=false;
        const bool sameTarget=runtime.transitionVehicle<0||
            size_t(runtime.transitionVehicle)>=runtime.vehicles.size()||
            environment->playerVehicleEntryTarget==runtime.vehicles[size_t(runtime.transitionVehicle)].scriptHandle;
        if(entering&&sameTarget&&(completed||!runtime.vehicleEntryScripted)) {
            environment->playerVehicleEntryTarget=-1;
            environment->playerVehicleEntryAsPassenger=false;
            environment->playerWalkTask.clear();
        }
    }
    runtime.vehicleEntryDoorSelected=false;runtime.vehicleEntryScripted=false;
    runtime.vehicleApproach.clear();runtime.vehicleApproachTimeline={};
    runtime.vehicleApproachMoveRatio=0;
}

static uint64_t storylandVehicleContactIdentity(StorylandPlayTestRuntime& runtime,size_t slot) {
    if(slot>=runtime.vehicles.size())return 0;
    auto& vehicle=runtime.vehicles[slot];
    auto& sweep=vehicle.pedestrianSweep;
    if(!sweep.identity||sweep.model!=vehicle.nativeDefinition.modelId) {
        sweep.initialized=false;
        if(!runtime.nextVehiclePedContactIdentity)++runtime.nextVehiclePedContactIdentity;
        sweep.identity=runtime.nextVehiclePedContactIdentity++;
        if(!runtime.nextVehiclePedContactIdentity)++runtime.nextVehiclePedContactIdentity;
        sweep.model=vehicle.nativeDefinition.modelId;
    }
    return sweep.identity;
}

static void storylandRememberExitedVehicle(StorylandPlayTestRuntime& runtime,size_t slot) {
    const auto identity=storylandVehicleContactIdentity(runtime,slot);
    if(!identity)return;
    runtime.exitedVehicleSlot=int32_t(slot);
    runtime.exitedVehicleIdentity=identity;
}

static bool updateRetailVehicleTransition(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    StorylandNativePoint& player,float& heading,std::vector<StorylandNativeTrafficActor>& cars,size_t target,float dt) {
    using A=StorylandVehicleAction;using P=StorylandVehiclePhase;
    if (!std::isfinite(dt) || dt < 0 || target >= cars.size() || target >= runtime.vehicles.size()) return false;
    auto& car=cars[target];auto& vehicle=runtime.vehicles[target];
    const bool ordinaryBoat=storylandVcsOrdinaryBoat(vehicle.nativeDefinition);
    if(ordinaryBoat&&runtime.vehicleAction==A::Exit)
        return exitVcsOrdinaryBoat(runtime,player,heading,cars,target);
    if(runtime.vehicleAction==A::Exit&&storylandVcsHelicopterBailout(vehicle.nativeDefinition,runtime.vehicleEntryVariant))
        return updateVcsHelicopterBailout(runtime,world,player,heading,cars,target,dt);
    const bool bike=vehicle.nativeDefinition.twoWheels();
    const bool quad=vehicle.nativeDefinition.vcsModelLayout&&vehicle.nativeDefinition.nativeType==9;
    const bool saddle=bike||quad;
    const bool jetSki=vehicle.nativeDefinition.vcsJetSki();
    const bool helicopterEntry=storylandVcsHelicopter(vehicle.nativeDefinition)&&runtime.vehicleAction!=A::Exit;
    const bool automobileDoor=vehicle.nativeDefinition.nativeType==0&&vehicle.nativeDefinition.hasNativeDoorRoots;
    const bool nativeDoorTransition=helicopterEntry||automobileDoor;
    const bool motorcycleDoor=vehicle.nativeDefinition.motorcycle()&&
        vehicle.nativeDefinition.hasNativeMotorcycleEntryRoot;
    const bool motorcycleEntry=motorcycleDoor&&runtime.vehicleAction!=A::Exit;
    const float motorcycleSeekRadius=.5f;
    const bool nativeSeek=ordinaryBoat||jetSki||nativeDoorTransition||motorcycleEntry;
    const auto seekReached=[&](float x,float y,float targetX,float targetY) {
        if(ordinaryBoat)return storylandVcsBoatSeekReached(x,y,targetX,targetY);
        if(motorcycleEntry)return std::hypot(x-targetX,y-targetY)<motorcycleSeekRadius;
        return nativeDoorTransition?storylandVcsHelicopterSeekReached(x,y,targetX,targetY):
            storylandVcsJetSkiSeekReached(x,y,targetX,targetY);
    };
    const bool noDoors=saddle||jetSki||ordinaryBoat;
    const auto cancel=[&]() {
        storylandCancelPassengerSideCarjack(runtime, vehicle);
        vehicle.parked=runtime.vehicleWasParked;
        if(runtime.occupiedVehicle>=0)player=car.position;
        else {
            const auto recover=storylandMovePlayTestCharacter(world,runtime,player,player);
            if(recover.clear)player=recover.position;
        }
        clearPlayerVehicleTransitionRequest(runtime);
        runtime.vehicleAction=A::None;
        if(runtime.occupiedVehicle<0)runtime.playerVehicleSeat=-1;
        runtime.transitionVehicle=-1;runtime.vehicleTransitionPrepared=false;
        runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
    };
    if(runtime.vehicleAction!=A::Exit) {
        auto access=vehicleAccessState(vehicle);
        access.driverProtected=runtime.playerVehicleSeat<0&&storylandMissionDriverProtected(runtime,vehicle);
        const bool unavailable=runtime.health<=0||access.wrecked||access.carried||!access.visible||
            access.driverProtected||scriptVehicleAccessBlocked(runtime,vehicle,false);
        const bool occupied=runtime.playerVehicleSeat>=0&&
            storylandVehicleExitSeatOccupied(runtime,target,unsigned(runtime.playerVehicleSeat+1));
        if(unavailable||occupied) {
            runtime.vehicleTransitionError=occupied?"The selected vehicle seat is occupied.":
                "The vehicle is no longer available for entry.";
            cancel();return false;
        }
    }
    const float c=std::cos(car.yaw*radians),s=std::sin(car.yaw*radians);
    const auto localPoint=[&](float along,float left) {
        return StorylandNativePoint{car.position.x+c*along-s*left,car.position.y+s*along+c*left,car.position.z};
    };
    if(ordinaryBoat&&runtime.vehicleTransitionPrepared) {
        auto frame=vehicleBody(vehicle,car.yaw).collisionTransform;
        frame[12]+=car.position.x;frame[13]+=car.position.y;frame[14]+=car.position.z;
        const auto goal=storylandVcsBoatSeekPosition(frame,vehicle.nativeDefinition.dummyPositions[0]);
        if(std::hypot(goal[0]-runtime.vehicleActionDoor.x,goal[1]-runtime.vehicleActionDoor.y)>.0001f)
            runtime.vehicleTransitionPrepared=false;
        if(scriptVehicleHasDriver(runtime,vehicle)) {cancel();return false;}
    }
    if(!ordinaryBoat&&storylandPlayerSeekingVehicle(runtime,target)&&runtime.vehicleTransitionPrepared) {
        if(distance(player,car.position)>30.0f) {cancel();return false;}
        const float moved=std::hypot(car.position.x-runtime.vehicleApproachVehiclePosition.x,
            car.position.y-runtime.vehicleApproachVehiclePosition.y);
        const float turned=std::fabs(std::remainder(car.yaw-runtime.vehicleApproachVehicleHeading,360.0f));
        if(moved>.05f||turned>1.0f)runtime.vehicleTransitionPrepared=false;
    }
    if(!runtime.vehicleTransitionPrepared) {
        runtime.vehicleApproachVehiclePosition=car.position;
        runtime.vehicleApproachVehicleHeading=car.yaw;
        runtime.vehicleTiming=vehicle.nativeDefinition.vehicleTimings();
        runtime.vehicleActionTime=0;runtime.vehicleApproach.clear();
        runtime.vehicleApproachTimeline={};runtime.vehicleApproachMoveRatio=0;
        runtime.vehicleExitRight=false;runtime.vehicleExitRear=false;
        runtime.vehicleJetSkiWaterContact=jetSki&&vehicle.water.buoyant;
        runtime.vehicleJetSkiHighAlign=false;
        float playerOriginOffset=0;
        if((ordinaryBoat||jetSki||nativeDoorTransition||motorcycleDoor)&&(!runtime.missionEnvironment||!runtime.missionEnvironment->characterOriginOffset||
            !runtime.missionEnvironment->characterOriginOffset(vehicle.nativeDefinition.vcsModelLayout?0:1,playerOriginOffset)||
            !std::isfinite(playerOriginOffset))) {
            runtime.vehicleTransitionError="Could not determine the player's position for entering or leaving this vehicle.";
            cancel();return false;
        }
        const unsigned nativeSeat=runtime.playerVehicleSeat<0?0u:unsigned(runtime.playerVehicleSeat+1);
        StorylandVehicleMatrix helicopterFrame{};
        std::array<std::array<float,3>,2> helicopterDoors{};
        if(nativeDoorTransition) {
            const auto& native=vehicle.nativeDefinition;
            if(!native.hasNativeDummies||!native.hasNativeDoorRoots||!native.collision) {
                runtime.vehicleTransitionError="Entering or leaving this vehicle needs its seat positions, model position, and collision shape.";
                cancel();return false;
            }
            const bool rear=nativeSeat>=2;
            const bool omitSeatOffset=native.vanVehicle()&&rear;
            helicopterFrame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(native,
                {car.position.x,car.position.y,car.position.z},car.yaw,native.previewMinimumZ,
                vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
                car.water,vehicle.craneCarried?&vehicle.craneFrame:nullptr),native.previewRoot);
            for(size_t right=0;right<helicopterDoors.size();++right)
                if(!storylandVcsHelicopterDoorPosition(helicopterFrame,native.nativeDoorRoots[rear?1u:0u],
                    native.dummyPositions[native.vcsModelLayout?(rear?5u:4u):(rear?3u:2u)],omitSeatOffset?0:native.seatOffset,right!=0,
                    helicopterDoors[right])) {
                    runtime.vehicleTransitionError="The original vehicle door frame is invalid.";
                    cancel();return false;
                }
        }
        const float along=vehicle.nativeDefinition.seatPosition(nativeSeat)[1]-.45f;
        bool found=false;
        bool repositioned=false;
        StorylandNativePoint originalExitDoor{};
        const float playerSide=-(player.x-car.position.x)*s+(player.y-car.position.y)*c;
        float preferredSide=runtime.vehicleAction!=A::Exit&&runtime.playerVehicleSeat<0?(playerSide<0?-1.0f:1.0f):
            runtime.playerVehicleSeat>=0&&runtime.playerVehicleSeat%2==0?-1.0f:1.0f;
        if(nativeDoorTransition&&runtime.vehicleAction!=A::Exit&&runtime.playerVehicleSeat<0)
            preferredSide=storylandVcsHelicopterPreferLeft(player.x,player.y,helicopterDoors[0],helicopterDoors[1])?1.0f:-1.0f;
        if(bike&&runtime.vehicleAction!=A::Exit) {
            preferredSide=playerSide<0?-1.0f:1.0f;
            const auto& native=vehicle.nativeDefinition;
            if(motorcycleDoor&&native.hasNativeDummies&&native.collision) {
                const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(native,
                    {car.position.x,car.position.y,car.position.z},car.yaw,native.previewMinimumZ,
                    vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
                    car.water,vehicle.craneCarried?&vehicle.craneFrame:nullptr),native.previewRoot);
                const auto& maximum=native.collision->maximum;
                std::array<std::array<float,3>,2> doors{};
                if(storylandMotorcycleDoorPosition(frame,native.nativeMotorcycleEntryRoot,native.seatPosition(nativeSeat),
                    {maximum.x,maximum.y,maximum.z},false,doors[0])&&
                    storylandMotorcycleDoorPosition(frame,native.nativeMotorcycleEntryRoot,native.seatPosition(nativeSeat),
                    {maximum.x,maximum.y,maximum.z},true,doors[1]))
                    preferredSide=storylandVcsHelicopterPreferLeft(player.x,player.y,doors[0],doors[1])?1.0f:-1.0f;
            }
        }
        const auto access=vehicleAccessState(vehicle);
        const bool exiting=runtime.vehicleAction==A::Exit;
        bool abandoned=!scriptVehicleHasDriver(runtime,vehicle);
        if(abandoned&&runtime.missionEnvironment) {
            const auto scripted=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
            if(scripted!=runtime.missionEnvironment->missionVehicles.end())
                abandoned=scripted->second.scriptStatus==4;
        }
        if(!exiting&&!storylandRetailVehicleCanEnter(access)) {cancel();return false;}
        const bool movingExit=exiting&&runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::MovingExit;
        if(exiting&&storylandVehicleExitDoorReserved(runtime,target,nativeSeat,preferredSide<0)) {
            cancel();return false;
        }
        const bool mayCross=storylandVehicleExitMayCrossSeats(vehicle.nativeDefinition.vcsModelLayout,saddle,true,
            storylandVehicleExitSeatOccupied(runtime,target,
                storylandVehicleExitOppositeSeat(nativeSeat,preferredSide<0)),
            storylandVehicleExitDoorReserved(runtime,target,nativeSeat,preferredSide>=0));
        if(exiting&&access.upZ<=-.8f&&!bike&&!jetSki)runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::CrawlOut;
        const auto prepareApproach=[&](StorylandNativePoint& door,bool right) {
            const auto clear=[&](StorylandNativePoint a,StorylandNativePoint b) {
                const auto move=storylandMovePlayTestCharacter(world,runtime,a,b);
                return move.clear&&!move.blocked&&distance(move.position,b)<.04f;
            };
            float best=std::numeric_limits<float>::infinity();
            std::vector<StorylandNativePoint> chosen;
            const auto consider=[&](std::vector<StorylandNativePoint> route) {
                float length=0;auto previous=player;
                for(size_t index=0;index<route.size();++index) {
                    auto& point=route[index];
                    if(nativeSeek&&index+1==route.size()) {
                        const auto door=point;
                        const float dx=previous.x-door.x,dy=previous.y-door.y;
                        const float separation=std::hypot(dx,dy);
                        if(seekReached(previous.x,previous.y,door.x,door.y))point=previous;
                        else if(std::isfinite(separation)&&separation>0) {
                            const float radius=std::nextafter(motorcycleEntry?motorcycleSeekRadius:.5f,0.0f);
                            point={door.x+dx*(radius/separation),door.y+dy*(radius/separation),previous.z};
                            for(unsigned attempt=0;attempt<4&&!seekReached(point.x,point.y,door.x,door.y);++attempt) {
                                point.x=std::nextafter(point.x,door.x);point.y=std::nextafter(point.y,door.y);
                            }
                        } else return;
                        if(!seekReached(point.x,point.y,door.x,door.y))return;
                    }
                    float floor=0;if(!ordinaryBoat&&!jetSki&&vehicleGroundHeight(world,point.x,point.y,car.position.z,floor)&&std::fabs(floor-car.position.z)<1.2f)point.z=floor;
                    if(!clear(previous,point))return;
                    length+=distance(previous,point);previous=point;
                }
                if(length<best) {best=length;chosen=std::move(route);}
            };
            consider({door});
            const float dx=player.x-car.position.x,dy=player.y-car.position.y;
            const float playerSide=(-dx*s+dy*c)>=0?1.0f:-1.0f;
            const float doorSide=right?-1.0f:1.0f;
            for(float end:{1.0f,-1.0f})consider({localPoint(end*(vehicle.halfLength+.7f),playerSide*(vehicle.halfWidth+.7f)),
                localPoint(end*(vehicle.halfLength+.7f),doorSide*(vehicle.halfWidth+.7f)),door});
            if(chosen.empty())return false;
            runtime.vehicleApproach.clear();
            runtime.vehicleApproach.push_back(player);
            runtime.vehicleApproach.insert(runtime.vehicleApproach.end(),chosen.begin(),chosen.end());
            std::size_t ignoreTargetSegment=std::numeric_limits<std::size_t>::max();
            // Native seek stops a short distance from the door. The following
            // alignment must cover that distance over time, not teleport the
            // player from the seek radius to the door in one frame. Ignore
            // only the vehicle being entered; still test the world and other
            // vehicles and pedestrians along this final segment.
            if((nativeDoorTransition||motorcycleEntry)&&!runtime.vehicleApproach.empty()) {
                auto alignedDoor=door;
                if(!car.water)alignedDoor.z=runtime.vehicleApproach.back().z;
                const auto alignment=storylandMovePlayTestCharacter(world,runtime,
                    runtime.vehicleApproach.back(),alignedDoor,-1,false,true,true,int(target));
                if(!alignment.clear||alignment.blocked||distance(alignment.position,alignedDoor)>.04f) {
                    return false;
                }
                ignoreTargetSegment=runtime.vehicleApproach.size();
                runtime.vehicleApproach.push_back(alignedDoor);
                door.z=alignedDoor.z;
            }
            if(!storylandBuildVehicleApproachTimeline(runtime.vehicleApproach,
                door,std::max(.5f,runtime.walkSpeed),
                std::max(.5f,runtime.runSpeed),ordinaryBoat,ignoreTargetSegment,
                runtime.vehicleApproachTimeline)) {
                return false;
            }
            runtime.vehicleApproachMoveRatio=ordinaryBoat?1.0f:std::max(1.0f,
                storylandVehicleSeekMoveRatio(std::hypot(player.x-door.x,
                    player.y-door.y)));
            runtime.vehicleApproachSpeed=runtime.walkSpeed+(runtime.runSpeed-runtime.walkSpeed)*
                (runtime.vehicleApproachMoveRatio-1.0f);
            return true;
        };
        for(float side:{preferredSide,-preferredSide}) {
            if(exiting&&side!=preferredSide&&(movingExit||!mayCross))continue;
            if (!exiting && vehicle.coopControlled && runtime.playerVehicleSeat < 0 && side < 0) continue;
            if(!exiting&&!bike&&runtime.playerVehicleSeat>=0&&side!=preferredSide)continue;
            if(!exiting&&runtime.missionEnvironment) {
                const unsigned reservation=storylandVehicleDoorReservation(nativeSeat,side<0,bike);
                const auto& tasks=runtime.missionEnvironment->characterVehicleTasks;
                if(std::any_of(tasks.begin(),tasks.end(),[&](const auto& entry) {
                    const auto& task=entry.second;
                    return task.vehicle==vehicle.scriptHandle&&
                        (!task.exiting||task.animating)&&
                        (storylandVehicleDoorReservation(unsigned(task.seat+1),task.rightHandSide,bike)&reservation)!=0;
                }))continue;
            }
            if(!exiting&&runtime.playerVehicleSeat<0&&side<0&&!noDoors&&runtime.missionEnvironment) {
                const auto& world=*runtime.missionEnvironment;
                const bool occupied=std::any_of(world.missionCharacters.begin(),world.missionCharacters.end(),
                    [&](const auto& entry){return entry.second.alive&&entry.second.vehicle==vehicle.scriptHandle&&
                        entry.second.passengerSeat==0;});
                if(occupied)continue;
            }
            auto variant=runtime.vehicleEntryVariant;
            if(!exiting&&variant==StorylandVehicleEntryVariant::QuickJack)
                variant=StorylandVehicleEntryVariant::Normal;
            if(!exiting&&bike) {
                StorylandBikeMountState mount;
                mount.rightZ=access.rightZ;mount.upZ=access.upZ;
                mount.localForward=(player.x-car.position.x)*c+(player.y-car.position.y)*s;
                mount.localLeft=playerSide;mount.moveRatio=runtime.playerMoveBlend;
                mount.rightHandSide=side<0;mount.passenger=runtime.playerVehicleSeat>=0;
                mount.abandoned=abandoned;mount.doorSelected=runtime.vehicleEntryDoorSelected;
                mount.frontSelected=runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::BikeFront;
                mount.frontAvailable=vehicle.nativeDefinition.hasNativeMotorcycleFrontEntryRoot&&
                    vehicle.nativeDefinition.frontEntrySeconds>0;
                variant=storylandRetailBikeMountVariant(mount);
            }
            float doorAlong=along,doorLeft=side*(vehicle.halfWidth+.5f);
            if(exiting&&variant==StorylandVehicleEntryVariant::MovingExit&&bike) {
                doorAlong=-vehicle.halfLength-.7f;doorLeft=0;
                runtime.vehicleExitRear=true;
            }
            if(variant==StorylandVehicleEntryVariant::BikeFront) {
                if(vehicle.nativeDefinition.frontEntrySeconds<=0)continue;
                doorAlong=vehicle.halfLength+.5f;doorLeft=0;
            }
            if(variant==StorylandVehicleEntryVariant::BikePickup&&
                vehicle.nativeDefinition.pickupSeconds[side<0?1u:0u]<=0)continue;
            if(variant==StorylandVehicleEntryVariant::BikePullup&&
                vehicle.nativeDefinition.pullupSeconds[side<0?1u:0u]<=0)continue;
            if(!exiting&&!noDoors&&runtime.playerVehicleSeat<0&&side<0&&
                vehicle.nativeDefinition.shuffleSeconds<=0)continue;
            auto point=localPoint(doorAlong,doorLeft);float floor=0;
            if(exiting&&side==preferredSide)originalExitDoor=point;
            bool highAlign=false;
            if(ordinaryBoat) {
                if(!storylandVcsBoatEntryAvailable(vehicle.nativeDefinition)||scriptVehicleHasDriver(runtime,vehicle)) {
                    runtime.vehicleTransitionError="Cannot enter this boat: it must be available and have an empty driver's seat.";
                    cancel();return false;
                }
                auto frame=vehicleBody(vehicle,car.yaw).collisionTransform;
                frame[12]+=car.position.x;frame[13]+=car.position.y;frame[14]+=car.position.z;
                const auto anchor=storylandVcsBoatSeekPosition(frame,vehicle.nativeDefinition.dummyPositions[0]);
                point={anchor[0],anchor[1],anchor[2]-playerOriginOffset};
            } else if(jetSki) {
                const auto& native=vehicle.nativeDefinition;
                if(!native.hasNativeDummies||!native.hasVcsJetSkiEntryRoots||!native.collision) {
                    runtime.vehicleTransitionError="VCS JetSki requires original seat, root and collision metadata.";
                    cancel();return false;
                }
                const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(native,
                    {car.position.x,car.position.y,car.position.z},car.yaw,native.previewMinimumZ,
                    vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
                    car.water,vehicle.craneCarried?&vehicle.craneFrame:nullptr),native.previewRoot);
                std::array<float,3> anchor{};
                if(!storylandVcsJetSkiDoorPosition(frame,
                    native.vcsJetSkiEntryRoots[runtime.vehicleJetSkiWaterContact?1u:0u],
                    native.dummyPositions[nativeSeat==0?0u:5u],
                    {native.collision->maximum.x,native.collision->maximum.y,native.collision->maximum.z},
                    side<0,anchor)) {
                    runtime.vehicleTransitionError="The JetSki's entry position is invalid.";
                    cancel();return false;
                }
                highAlign=storylandVcsJetSkiHighAlign(anchor[2],player.z+playerOriginOffset);
                point={anchor[0],anchor[1],anchor[2]-playerOriginOffset};
                StorylandVcsJetSkiRoomQuery query;
                if(!storylandVcsJetSkiRoomQuery(frame,native.dummyPositions[nativeSeat==0?0u:5u],
                    anchor,side<0,query)||!storylandVcsJetSkiRoomClear(runtime,world,cars,target,query,
                    runtime.vehicleJetSkiWaterContact))continue;
            } else if(nativeDoorTransition) {
                const auto& native=vehicle.nativeDefinition;
                const auto& anchor=helicopterDoors[side<0?1u:0u];
                point={anchor[0],anchor[1],anchor[2]-playerOriginOffset};
                if(exiting&&side==preferredSide)originalExitDoor=point;
                StorylandVcsVehicleRoomQuery query;
                if(!movingExit&&(!storylandVcsVehicleRoomQuery(helicopterFrame,native.dummyPositions[native.vcsModelLayout?(nativeSeat>=2?5u:4u):(nativeSeat>=2?3u:2u)],anchor,side<0,query)||
                    !storylandAutomobileRoomClear(runtime,world,cars,target,query)))continue;
            } else if(motorcycleDoor) {
                const auto& native=vehicle.nativeDefinition;
                if(!native.hasNativeDummies||!native.collision) {
                    runtime.vehicleTransitionError="Motorcycle transition requires original seat and collision metadata.";
                    cancel();return false;
                }
                const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(native,
                    {car.position.x,car.position.y,car.position.z},car.yaw,native.previewMinimumZ,
                    vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
                    car.water,vehicle.craneCarried?&vehicle.craneFrame:nullptr),native.previewRoot);
                std::array<float,3> anchor{};
                const auto& maximum=native.collision->maximum;
                const bool available=variant==StorylandVehicleEntryVariant::BikeFront?
                    storylandMotorcycleFrontDoorPosition(native.vcsModelLayout,frame,
                        native.nativeMotorcycleFrontEntryRoot,native.seatPosition(0),anchor):
                    storylandMotorcycleDoorPosition(frame,native.nativeMotorcycleEntryRoot,
                        native.seatPosition(nativeSeat),{maximum.x,maximum.y,maximum.z},side<0,anchor);
                if(!available) {
                    runtime.vehicleTransitionError="The original motorcycle door frame is invalid.";
                    cancel();return false;
                }
                point={anchor[0],anchor[1],anchor[2]-playerOriginOffset};
                if(exiting&&side==preferredSide)originalExitDoor=point;
            }
            if(!movingExit&&!ordinaryBoat&&!jetSki&&!nativeDoorTransition) {
                const bool ground=vehicleGroundHeight(world,point.x,point.y,car.position.z,floor);
                if(ground&&std::fabs(floor-car.position.z)<1.2f)point.z=floor;
                else if(!world.collisionModels.empty()&&!car.water) {
                    float surface=0;
                    if(!exiting||!storylandNativeWaterHeight(world,point.x,point.y,surface)||point.z>=surface)continue;
                }
            }
            if(!movingExit&&!ordinaryBoat&&!jetSki&&!nativeDoorTransition) {
                if(!storylandNativeBodyClear(world,point,storylandNativeCharacterBody()))continue;
                if(motorcycleDoor) {
                    if(!exiting) {
                        const auto approach=storylandMovePlayTestCharacter(world,runtime,point,point);
                        if(!approach.clear||approach.blocked||distance(approach.position,point)>.3f)continue;
                    }
                } else if(!characterCarClear(point,cars,runtime))continue;
            }
            if(exiting&&!movingExit&&!jetSki&&
                !storylandVehicleExitDestinationClear(runtime,world,cars,target,point))continue;
            const bool right=side<0;
            const auto& native=vehicle.nativeDefinition;
            const bool quickJack=!exiting&&runtime.vehicleAction==A::Hijack&&
                storylandLcsQuickJackEligible(runtime,vehicle,runtime.playerVehicleSeat,right);
            if(quickJack)variant=StorylandVehicleEntryVariant::QuickJack;
            const float actionSeconds=exiting?
                (jetSki&&runtime.vehicleJetSkiWaterContact?native.vcsJetSkiWetExitSeconds[right?1u:0u]:
                    (right?native.rightExitSeconds:native.exitSeconds)):
                quickJack?storylandLcsQuickJackDuration(*runtime.missionEnvironment):
                variant==StorylandVehicleEntryVariant::BikeFront?native.frontEntrySeconds:
                    (right?native.rightEntrySeconds:native.entrySeconds);
            const float jackSeconds=native.sideTransitionTiming[right?1u:0u].seconds[unsigned(P::PullOut)];
            const bool pullOutRequired=!exiting&&runtime.vehicleAction==A::Hijack&&
                variant!=StorylandVehicleEntryVariant::BikeFront&&!quickJack;
            if((!ordinaryBoat&&actionSeconds<=0)||(pullOutRequired&&jackSeconds<=0))continue;
            if(!exiting&&!prepareApproach(point,right))continue;
            runtime.vehicleActionDoor=point;runtime.vehicleExitRight=right;
            runtime.vehicleJetSkiHighAlign=jetSki&&highAlign;
            runtime.vehicleEntryVariant=variant;
            if(!exiting)runtime.vehicleEntryDoorSelected=true;
            found=true;break;
        }
        if(!found&&exiting&&!movingExit&&!jetSki&&mayCross&&
            storylandFindVehicleExitPosition(runtime,world,cars,target,preferredSide<0,
                originalExitDoor,runtime.vehicleActionDoor)) {
            runtime.vehicleExitRight=preferredSide<0;found=true;repositioned=true;
        }
        if(!found) {
            runtime.vehicleTransitionError="No reachable door has a usable entry or exit animation for vehicle model "+
                std::to_string(vehicle.nativeDefinition.modelId);
            cancel();return false;
        }
        const unsigned side=runtime.vehicleExitRight?1u:0u;
        if(!saddle)runtime.vehicleTiming=vehicle.nativeDefinition.sideTransitionTiming[side];
        runtime.vehicleTiming.seconds[unsigned(P::GetIn)]=runtime.vehicleExitRight?
            vehicle.nativeDefinition.rightEntrySeconds:vehicle.nativeDefinition.entrySeconds;
        runtime.vehicleTiming.seconds[unsigned(P::GetOut)]=runtime.vehicleExitRight?
            vehicle.nativeDefinition.rightExitSeconds:vehicle.nativeDefinition.exitSeconds;
        runtime.vehicleTiming.seconds[unsigned(P::PullOut)]=
            vehicle.nativeDefinition.sideTransitionTiming[side].seconds[unsigned(P::PullOut)];
        if(jetSki) {
            if(runtime.vehicleJetSkiHighAlign)runtime.vehicleTiming.seconds[unsigned(P::Align)]=
                vehicle.nativeDefinition.vcsJetSkiHighAlignSeconds[side];
            if(runtime.vehicleJetSkiWaterContact)runtime.vehicleTiming.seconds[unsigned(P::GetOut)]=
                vehicle.nativeDefinition.vcsJetSkiWetExitSeconds[side];
        }
        using Variant=StorylandVehicleEntryVariant;
        if(!exiting&&runtime.vehicleEntryVariant==Variant::QuickJack) {
            runtime.vehicleTiming.seconds[unsigned(P::Open)]=0;
            runtime.vehicleTiming.seconds[unsigned(P::PullOut)]=0;
            runtime.vehicleTiming.seconds[unsigned(P::GetIn)]=
                storylandLcsQuickJackDuration(*runtime.missionEnvironment);
        } else if(!exiting&&bike) {
            if(runtime.vehicleEntryVariant==Variant::BikePickup)
                runtime.vehicleTiming.seconds[unsigned(P::Open)]=vehicle.nativeDefinition.pickupSeconds[side];
            else if(runtime.vehicleEntryVariant==Variant::BikePullup)
                runtime.vehicleTiming.seconds[unsigned(P::Open)]=vehicle.nativeDefinition.pullupSeconds[side];
            else if(runtime.vehicleEntryVariant==Variant::BikeFront) {
                runtime.vehicleTiming.seconds[unsigned(P::GetIn)]=vehicle.nativeDefinition.frontEntrySeconds;
                runtime.vehicleTiming.seconds[unsigned(P::PullOut)]=0;
            }
            runtime.vehicleTransitionInitialRoll=vehicle.bodyRoll-vehicle.roadRoll;
            runtime.vehicleTransitionInitialPitch=vehicle.bodyPitch+vehicle.roadPitch;
        } else if(!exiting&&!ordinaryBoat&&!jetSki&&runtime.vehicleExitRight&&runtime.playerVehicleSeat<0&&
            !vehicle.nativeDefinition.busVehicle()&&vehicle.nativeDefinition.shuffleSeconds>0) {
            runtime.vehicleEntryVariant=Variant::PassengerSideDriver;
            runtime.vehicleTiming.seconds[unsigned(P::CloseInside)]+=vehicle.nativeDefinition.shuffleSeconds;
        } else if(exiting&&runtime.vehicleEntryVariant==Variant::MovingExit) {
            const float seconds=vehicle.nativeDefinition.movingExitSeconds[side];
            if(seconds<=0||vehicle.nativeDefinition.movingExitAssociations[side]<0) {cancel();return false;}
            runtime.vehicleTiming.seconds[unsigned(P::GetOut)]=seconds;
            runtime.vehicleTiming.seconds[unsigned(P::CloseOutside)]=0;
        } else if(exiting&&runtime.vehicleEntryVariant==Variant::CrawlOut) {
            const float seconds=vehicle.nativeDefinition.crawlExitSeconds[side];
            if(seconds<=0) {cancel();return false;}
            runtime.vehicleTiming.seconds[unsigned(P::GetOut)]=seconds;
            runtime.vehicleTiming.seconds[unsigned(P::CloseOutside)]=0;
        }
        if(!noDoors) {
            const unsigned door=storylandVehicleSeatDoor(nativeSeat,runtime.vehicleExitRight);
            const bool missing=door+2<vehicle.doorDamage.size()&&vehicle.doorDamage[door+2]==3;
            if(missing||vehicle.doorOpenRatios[door]>=.99f)
                runtime.vehicleTiming.seconds[unsigned(P::Open)]=0;
            if(missing) {
                runtime.vehicleTiming.seconds[unsigned(P::CloseOutside)]=0;
                runtime.vehicleTiming.seconds[unsigned(P::CloseInside)]=
                    runtime.vehicleEntryVariant==Variant::PassengerSideDriver?vehicle.nativeDefinition.shuffleSeconds:0;
            }
        }
        if(!exiting)runtime.vehicleTiming.seconds[unsigned(P::Approach)]=
            runtime.vehicleApproachTimeline.seconds.empty()?0.0f:runtime.vehicleApproachTimeline.seconds.back();
        if(repositioned)runtime.vehicleTiming.seconds.fill(0);
        runtime.vehicleActionDuration=storylandSampleVehicleTransition(runtime.vehicleAction,runtime.vehicleTiming,0).total;
        runtime.vehicleTransitionPrepared=true;
    }
    const float previousActionTime=runtime.vehicleActionTime;
    const auto previousPhase=runtime.vehiclePhase.phase;
    runtime.vehicleActionTime+=dt;
    runtime.vehiclePhase=storylandSampleVehicleTransition(runtime.vehicleAction,runtime.vehicleTiming,runtime.vehicleActionTime);
    const auto phase=runtime.vehiclePhase.phase;
    const float fraction=runtime.vehiclePhase.fraction;
    if(nativeSeek&&runtime.vehicleAction!=A::Exit&&phase!=P::Approach&&
        (previousPhase==P::Approach||previousActionTime==0)) {
        if(runtime.vehicleApproach.empty()) {cancel();return false;}
        if(!storylandRetailVehicleCanEnter(vehicleAccessState(vehicle))) {
            runtime.vehicleTransitionError="The vehicle moved beyond the entry speed or tilt limit.";
            cancel();return false;
        }
        const int ignored=runtime.vehicleApproachTimeline.ignoreTargetFrom>=0.0f?int(target):-1;
        const auto movement=storylandMovePlayTestCharacter(world,runtime,player,runtime.vehicleApproach.back(),
            -1,false,true,true,ignored);
        if(!movement.clear||movement.blocked||!seekReached(movement.position.x,
            movement.position.y,runtime.vehicleActionDoor.x,runtime.vehicleActionDoor.y)) {cancel();return false;}
        player=movement.position;
    }
    if(vehicle.nativeDefinition.twoWheels()&&
        (runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::BikePickup||
         runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::BikePullup)) {
        const float lift=phase==P::Open?std::clamp((runtime.vehiclePhase.elapsed-.4667f)/
            std::max(.001f,runtime.vehiclePhase.duration-.4667f),0.0f,1.0f):
            phase==P::GetIn||phase==P::CloseInside||phase==P::Done?1.0f:0.0f;
        vehicle.bodyRoll=vehicle.roadRoll+runtime.vehicleTransitionInitialRoll*(1-lift);
        vehicle.bodyPitch=-vehicle.roadPitch+runtime.vehicleTransitionInitialPitch*(1-lift);
    }
    const bool liveEntryDoor=runtime.vehicleAction!=A::Exit&&phase!=P::Approach;
    if(((runtime.vehicleAction==A::Exit&&runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::Normal)||
        liveEntryDoor)&&runtime.vehicleActionDuration>0&&(automobileDoor||motorcycleDoor)) {
        const auto& native=vehicle.nativeDefinition;
        float originOffset=0;
        if(!runtime.missionEnvironment||!runtime.missionEnvironment->characterOriginOffset||
            !runtime.missionEnvironment->characterOriginOffset(native.vcsModelLayout?0:1,originOffset)||
            !std::isfinite(originOffset)) {
            runtime.vehicleTransitionError="Could not determine the player's position during the vehicle transition.";
            cancel();return false;
        }
        const unsigned seat=runtime.playerVehicleSeat<0?0u:unsigned(runtime.playerVehicleSeat+1);
        const bool rear=seat>=2;
        const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(native,
            {car.position.x,car.position.y,car.position.z},car.yaw,native.previewMinimumZ,
            vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
            car.water,vehicle.craneCarried?&vehicle.craneFrame:nullptr),native.previewRoot);
        std::array<float,3> anchor{};
        bool available=false;
        if(automobileDoor)
            available=storylandVcsHelicopterDoorPosition(frame,native.nativeDoorRoots[rear?1u:0u],
                native.dummyPositions[native.vcsModelLayout?(rear?5u:4u):(rear?3u:2u)],
                native.vanVehicle()&&rear?0:native.seatOffset,runtime.vehicleExitRight,anchor);
        else if(runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::BikeFront)
            available=storylandMotorcycleFrontDoorPosition(native.vcsModelLayout,frame,
                native.nativeMotorcycleFrontEntryRoot,native.seatPosition(0),anchor);
        else if(native.collision) {
            const auto& maximum=native.collision->maximum;
            available=storylandMotorcycleDoorPosition(frame,native.nativeMotorcycleEntryRoot,
                native.seatPosition(seat),{maximum.x,maximum.y,maximum.z},runtime.vehicleExitRight,anchor);
        }
        if(!available) {
            runtime.vehicleTransitionError="The live vehicle transition door frame is invalid.";
            cancel();return false;
        }
        runtime.vehicleActionDoor={anchor[0],anchor[1],anchor[2]-originOffset};
        if(motorcycleDoor) {
            float floor=0;
            if(vehicleGroundHeight(world,anchor[0],anchor[1],car.position.z,floor)&&
                std::fabs(floor-car.position.z)<1.2f)runtime.vehicleActionDoor.z=floor;
        }
    }
    const float pullOutStart = runtime.vehicleTiming.seconds[unsigned(P::Approach)] +
        runtime.vehicleTiming.seconds[unsigned(P::Align)] + runtime.vehicleTiming.seconds[unsigned(P::Open)];
    const auto crossedTime = [&](float time) {
        return runtime.vehicleActionTime > previousActionTime &&
            ((previousActionTime < time && runtime.vehicleActionTime >= time) ||
             (time == 0 && previousActionTime == 0));
    };
    const bool quickJack=runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::QuickJack;
    if(quickJack&&crossedTime(pullOutStart)&&
        !storylandLcsQuickJackEligible(runtime,vehicle,runtime.playerVehicleSeat,runtime.vehicleExitRight)) {
        runtime.vehicleTransitionError="The driver is no longer available for quick carjacking.";
        cancel();return false;
    }
    int32_t victimHandle = -1;
    if (runtime.vehicleAction == A::Hijack && runtime.vehicleActionTime >= pullOutStart &&
        scriptVehicleHasDriver(runtime, vehicle) && !vehicle.coopControlled && runtime.missionEnvironment &&
        (vehicle.nativeDefinition.nativeType == 0 || vehicle.nativeDefinition.motorcycle())) {
        victimHandle = storylandEnsureCarjackDriver(runtime, vehicle, car, runtime.vehicleActionDoor);
        if (victimHandle < 0) {
            runtime.vehicleTransitionError = "The driver could not leave the vehicle.";
            cancel();
            return false;
        }
    }
    if (runtime.vehicleAction == A::Hijack && !noDoors && runtime.vehicleExitRight &&
        runtime.playerVehicleSeat < 0 && phase != P::Approach && phase != P::Align)
        storylandShiftPassengerSideCarjackDriver(runtime, vehicle);
    bool shiftedDriver = false;
    if (runtime.missionEnvironment && victimHandle >= 0) {
        const auto victim = runtime.missionEnvironment->missionCharacters.find(victimHandle);
        shiftedDriver = victim != runtime.missionEnvironment->missionCharacters.end() &&
            victim->second.passengerSideCarjack;
    }
    const bool pairedPullOut = runtime.vehicleAction == A::Hijack && !shiftedDriver &&
        vehicle.nativeDefinition.nativeType == 0 &&
        (runtime.vehicleTiming.seconds[unsigned(P::PullOut)] > 0 || quickJack);
    if (pairedPullOut && crossedTime(pullOutStart) && victimHandle >= 0)
        storylandQueueCarjackSpeech(runtime, int(runtime.pedestrians.size()) + victimHandle,
            runtime.vehicleActionDoor, true);
    int32_t nativeDoorLock=vehicle.doorLock;
    if(runtime.missionEnvironment) {
        const auto scripted=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
        if(scripted!=runtime.missionEnvironment->missionVehicles.end())nativeDoorLock=scripted->second.doorLock;
    }
    if (pairedPullOut && nativeDoorLock==1 && crossedTime(pullOutStart + 1.0f))
        storylandQueueCarjackSpeech(runtime, -1, player, false);
    const bool frontBikeJack = runtime.vehicleEntryVariant == StorylandVehicleEntryVariant::BikeFront;
    const float bikeImpactTime = pullOutStart + .4f;
    const float bikeContactAnimationDuration = runtime.vehicleTiming.seconds[
        unsigned(frontBikeJack ? P::GetIn : P::PullOut)];
    if (runtime.vehicleAction == A::Hijack && vehicle.nativeDefinition.motorcycle() &&
        bikeContactAnimationDuration > .4f && previousActionTime <= bikeImpactTime &&
        runtime.vehicleActionTime > bikeImpactTime)
        storylandQueueVehicleCarjackImpact(runtime, runtime.vehicleActionDoor, frontBikeJack);
    const auto lerp=[&](StorylandNativePoint a,StorylandNativePoint b,float t) {
        return StorylandNativePoint{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
    };
    auto next=runtime.vehicleActionDoor;
    if(phase==P::Approach) {
        next=storylandVehicleApproachPosition(runtime.vehicleApproachTimeline,
            runtime.vehiclePhase.elapsed,runtime.vehicleApproachSpeed);
        runtime.vehicleApproachMoveRatio=ordinaryBoat?1.0f:std::max(1.0f,
            storylandVehicleSeekMoveRatio(std::hypot(next.x-runtime.vehicleActionDoor.x,
                next.y-runtime.vehicleActionDoor.y)));
        runtime.playerMoveBlend=runtime.vehicleApproachMoveRatio;
        runtime.movementSpeed=runtime.vehicleApproachSpeed;
        const int ignored=runtime.vehicleApproachTimeline.ignoreTargetFrom>=0.0f&&
            runtime.vehiclePhase.elapsed>=runtime.vehicleApproachTimeline.ignoreTargetFrom?int(target):-1;
        const auto movement=storylandMovePlayTestCharacter(world,runtime,player,next,
            -1,false,true,true,ignored);
        if(!movement.clear||movement.blocked) {cancel();return false;}
        if(distance(player,next)>.001f)heading=std::atan2(next.y-player.y,next.x-player.x)/radians;
        player=movement.position;
    } else {
        heading=car.yaw;
        if(runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::BikeFront&&phase!=P::Done)
            heading=std::remainder(heading+180.0f,360.0f);
        if(phase==P::GetIn)next=lerp(runtime.vehicleActionDoor,car.position,fraction);
        else if(phase==P::CloseInside)next=car.position;
        else if(phase==P::GetOut)next=lerp(car.position,runtime.vehicleActionDoor,fraction);
        if(runtime.vehicleAction==A::Exit&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&
            runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit&&
            (phase==P::GetOut||phase==P::CloseOutside)&&runtime.sampleVehicleExitPosition) {
            StorylandNativePoint sampled;
            if(runtime.sampleVehicleExitPosition(runtime,cars,sampled)&&std::isfinite(sampled.x)&&
                std::isfinite(sampled.y)&&std::isfinite(sampled.z))next=sampled;
        }
        if(phase==P::Done)next=runtime.vehicleAction==A::Exit?runtime.vehicleActionDoor:car.position;
        if(phase==P::GetIn||phase==P::CloseInside||phase==P::Done)
            next.z=storylandVcsHelicopterEntryHeight(next.z,runtime.vehicleActionDoor.z,
                helicopterEntry,vehicle.grounded);
        if(runtime.vehicleAction==A::Exit&&!jetSki) {
            if(phase==P::Done) {
                // Prefer a destination outside the vehicle's collision.  The
                // exit animation may overlap the vehicle, but normal walking
                // will otherwise immediately push the detached player away.
                if(!storylandVehicleExitPositionClear(runtime,world,cars,target,next,false)) {
                    StorylandNativePoint clearPosition;
                    if(storylandFindVehicleExitPositionWithSourceCheck(runtime,world,cars,target,
                        runtime.vehicleExitRight,next,clearPosition,true))next=clearPosition;
                    else if(!storylandVehicleExitDestinationClear(runtime,world,cars,target,next)&&
                        !storylandFindVehicleExitPosition(runtime,world,cars,target,
                            runtime.vehicleExitRight,next,next)) {
                        cancel();return false;
                    }
                }
            }
            player=next;
        } else if(runtime.vehicleAction!=A::Exit) {
            // The validated approach has reached the door; the native entry
            // association controls the attached character with collision off.
            player=next;
        } else {
            const auto movement=storylandMoveNativeBody(world,player,next,storylandNativeCharacterBody());
            if(!movement.clear||movement.blocked) {cancel();return false;}
            player=movement.position;
        }
    }
    if(runtime.vehicleAction==A::Exit&&runtime.vehicleEntryVariant==StorylandVehicleEntryVariant::MovingExit&&phase==P::GetOut) {
        const auto& definition=vehicle.nativeDefinition;
        if(storylandVehicleBailoutDetaches(definition.vcsModelLayout,saddle,
            definition.modelId,runtime.vehiclePhase.elapsed)) {
            const unsigned side=runtime.vehicleExitRight?1u:0u;
            auto& pose=runtime.vehicleExitPose;
            pose={};pose.animation=definition.movingExitAssociations[side];
            pose.group=definition.movingExitGroups[side];pose.sourceVehicle=int32_t(target);
            pose.elapsed=std::min(runtime.vehiclePhase.elapsed,runtime.vehiclePhase.duration);
            pose.duration=runtime.vehiclePhase.duration;
            if(pose.animation==130||pose.animation==131) {
                uint16_t flags=0;
                auto* environment=runtime.missionEnvironment;
                if(!environment||!environment->animationAssociationFlags||
                    !environment->animationAssociationFlags(pose.group,pose.animation,flags)||
                    !runtime.reactionBindings.duration) {
                    pose={};runtime.vehicleTransitionError="Rolling out of the vehicle needs its rolling and standing-up animations.";
                    cancel();return false;
                }
                pose.getUpAnimation=storylandVehicleExitGetUpAnimation(flags);
                pose.getUpDuration=runtime.reactionBindings.duration(pose.getUpAnimation,0);
                if(!std::isfinite(pose.getUpDuration)||pose.getUpDuration<=0) {
                    pose={};runtime.vehicleTransitionError="The animation for standing up after rolling out of the vehicle has no readable duration.";
                    cancel();return false;
                }
                pose.getUpAfter=storylandVehiclePlayerFallDeadline(environment->gameMilliseconds,
                    pose.duration,pose.elapsed,true);
                pose.recovery=StorylandVehicleExitRecovery::Fallen;
            }
            pose.active=true;pose.nativeBailout=true;
            pose.velocity={c*vehicle.speed-s*vehicle.lateralSpeed,s*vehicle.speed+c*vehicle.lateralSpeed,
                vehicleVerticalVelocity(vehicle)};
            const bool passenger=runtime.playerVehicleSeat>=0;
            storylandRememberExitedVehicle(runtime,target);
            scriptPlayerLeavesVehicle(runtime,vehicle);
            runtime.occupiedVehicle=-1;runtime.playerVehicleSeat=-1;
            runtime.vehicleAction=A::None;runtime.transitionVehicle=-1;runtime.vehicleTransitionPrepared=false;
            runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
            if(!passenger) {vehicle.hasDriver=false;vehicle.missionDriver=false;vehicle.parked=false;}
            runtime.grounded=false;runtime.verticalSpeed=pose.velocity[2];runtime.jumpLaunching=false;
            runtime.jumpFromLaunch=false;runtime.jumpHorizontalValid=false;
            runtime.airborneTime=0;runtime.playerPosition=player;
            if(runtime.missionEnvironment)runtime.missionEnvironment->playerVehicleTransition=false;
            refreshMovementCars(runtime,cars);
            return true;
        }
    }
    const unsigned door=storylandVehicleSeatDoor(runtime.playerVehicleSeat<0?0u:
        unsigned(runtime.playerVehicleSeat+1),runtime.vehicleExitRight);
    if(!noDoors&&runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit&&
        runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::CrawlOut)
        storylandVisitVehicleTransitionInterval(runtime.vehicleAction,runtime.vehicleTiming,
            previousActionTime,runtime.vehicleActionTime,[&](P crossedPhase,float seconds) {
                storylandUpdatePlayTestVehicleDoor(runtime,target,car.position,
                    runtime.playerVehicleSeat<0?0u:unsigned(runtime.playerVehicleSeat+1),runtime.vehicleExitRight,
                    crossedPhase,seconds,quickJack);
            });
    const float victimHitDuration = vehicle.nativeDefinition.carjackVictimHitSeconds;
    const bool motorcycleContact = vehicle.nativeDefinition.motorcycle() &&
        std::isfinite(victimHitDuration) && victimHitDuration > 0 &&
        runtime.vehicleActionTime >= pullOutStart + victimHitDuration;
    const bool automobileContact = !vehicle.nativeDefinition.motorcycle() &&
        (phase == P::CloseInside || phase == P::Done || (!shiftedDriver && !quickJack && phase == P::GetIn));
    if(runtime.vehicleAction==A::Hijack&&scriptVehicleHasDriver(runtime,vehicle)&&
        (motorcycleContact || automobileContact)) {
        if (shiftedDriver && victimHandle >= 0) {
            storylandQueueCarjackSpeech(runtime, int(runtime.pedestrians.size()) + victimHandle,
                runtime.vehicleActionDoor, true);
            storylandQueueCarjackSpeech(runtime, -1, player, false);
        }
        if (!displaceScriptVehicleDriver(runtime,vehicle,car,runtime.vehicleActionDoor)) {
            if (vehicle.coopControlled) return true;
            runtime.vehicleTransitionError = "The driver's recovery animation is unavailable.";
            cancel();
            return false;
        }
        runtime.crime.report(StorylandCrime::VehicleTheft,player,runtime.elapsed,false,0x80000000u|uint32_t(target));
    }
    if (phase == P::Done && runtime.vehicleAction == A::Hijack && scriptVehicleHasDriver(runtime, vehicle)) {
        runtime.vehicleTransitionError = "The driver has not finished leaving the vehicle.";
        cancel();
        return false;
    }
    if(phase==P::Done) {
        const bool exiting=runtime.vehicleAction==A::Exit;
        const bool engineWasOn=vehicle.engineOn;
        if(exiting)storylandRememberExitedVehicle(runtime,target);
        else {runtime.exitedVehicleSlot=-1;runtime.exitedVehicleIdentity=0;}
        if(exiting)scriptPlayerLeavesVehicle(runtime,vehicle);
        else scriptPlayerEntersVehicle(runtime,vehicle);
        const bool passenger=runtime.playerVehicleSeat>=0;
        runtime.occupiedVehicle=exiting?-1:int(target);
        if(exiting)runtime.playerVehicleSeat=-1;
        if(!passenger)vehicle.hasDriver=false;
        if(passenger)vehicle.parked=runtime.vehicleWasParked;
        if(exiting&&!passenger&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&
            runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit) {
            vehicle.parked=true;
            settleParkedRoadMotion(vehicle);
        }
        if(exiting&&!passenger&&bike&&vehicle.grounded&&
            runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit&&
            std::fabs(c*vehicle.speed-s*vehicle.lateralSpeed)<.1f*StorylandNativePhysicsRate&&
            std::fabs(s*vehicle.speed+c*vehicle.lateralSpeed)<.1f*StorylandNativePhysicsRate)
            vehicle.bikeStandingOverride=true;
        vehicle.doorOpenRatios[door]=0;
        if(!exiting&&!passenger&&!engineWasOn) {
            StorylandPlayTestSoundEvent starter(StorylandPlayTestSound::VehicleStarter);
            starter.vehicle=int(target);starter.position=car.position;starter.positioned=true;
            runtime.soundEvents.push_back(starter);
        }
        clearPlayerVehicleTransitionRequest(runtime,true);
        runtime.vehicleAction=A::None;runtime.transitionVehicle=-1;runtime.vehicleTransitionPrepared=false;runtime.verticalSpeed=0;
        runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
        if(runtime.missionEnvironment)runtime.missionEnvironment->playerVehicleTransition=false;
    }
    return true;
}
bool storylandBeginPlayTestVehicleEntry(StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& cars,const StorylandNativePoint& player,
    int32_t slot,int32_t passengerSeat) {
    using A=StorylandVehicleAction;
    const bool retarget=passengerSeat>=0&&runtime.playerVehicleSeat<0&&runtime.transitionVehicle==slot&&
        (runtime.vehicleAction==A::Enter||runtime.vehicleAction==A::Hijack)&&
        (!runtime.vehicleTransitionPrepared||runtime.vehiclePhase.phase==StorylandVehiclePhase::Approach||
         runtime.vehiclePhase.phase==StorylandVehiclePhase::Align||runtime.vehiclePhase.phase==StorylandVehiclePhase::Open||
         runtime.vehiclePhase.phase==StorylandVehiclePhase::PullOut);
    if(slot<0||size_t(slot)>=cars.size()||size_t(slot)>=runtime.vehicles.size()||
        runtime.health<=0||runtime.occupiedVehicle>=0||(runtime.vehicleAction!=A::None&&!retarget)||
        runtime.vehicleExitPose.active||passengerSeat< -1||passengerSeat>2)return false;
    auto& vehicle=runtime.vehicles[size_t(slot)];
    if(passengerSeat>=0&&storylandVcsServiceSeatOccupied(runtime,vehicle,passengerSeat))return false;
    bool shortcutEntry=false;
    if(runtime.missionEnvironment&&!vehicle.nativeDefinition.vcsModelLayout&&passengerSeat<0) {
        const auto& shortcut=runtime.missionEnvironment->lcsExtendedWorld.taxiShortcut;
        if(shortcut.state==2&&shortcut.vehicle==vehicle.scriptHandle) {
            passengerSeat=runtime.missionEnvironment->playerAllowFrontPassenger?0:1;
            shortcutEntry=true;
        }
    }
    if(!vehicle.nativeDefinition.retailTransitions) {
        runtime.vehicleTransitionError="Entry and exit animations are not loaded for vehicle model "+
            std::to_string(vehicle.nativeDefinition.modelId);
        return false;
    }
    if(storylandVcsOrdinaryBoat(vehicle.nativeDefinition)&&
        (passengerSeat>=0||scriptVehicleHasDriver(runtime,vehicle)))return false;
    auto access=vehicleAccessState(vehicle);
    access.driverProtected=passengerSeat<0&&storylandMissionDriverProtected(runtime,vehicle);
    if(!storylandRetailVehicleCanEnter(access)||scriptVehicleAccessBlocked(runtime,vehicle,false)||
        distance(player,cars[size_t(slot)].position)>4.0f||
        (access.twoWheels&&passengerSeat>0))return false;
    if (runtime.coopVehicleEntryAllowed && !runtime.coopVehicleEntryAllowed(slot, passengerSeat, player)) return false;
    if(passengerSeat>=0&&runtime.missionEnvironment) {
        if(!vehicle.nativeDefinition.vcsModelLayout&&
            ((!runtime.missionEnvironment->playerAllowFrontPassenger&&passengerSeat==0)||
             (runtime.missionEnvironment->lcsExtendedWorld.frontSeatOnlyCharacters.count(1)&&passengerSeat>0)))
            return false;
        for(const auto& entry:runtime.missionEnvironment->missionCharacters)
            if(entry.second.alive&&entry.second.vehicle==vehicle.scriptHandle&&
                entry.second.passengerSeat==passengerSeat)return false;
    }
    if(runtime.missionEnvironment)
        for(const auto& entry:runtime.missionEnvironment->characterVehicleTasks)
            if(!entry.second.exiting&&entry.second.vehicle==vehicle.scriptHandle&&
                entry.second.seat==passengerSeat)return false;
    if(shortcutEntry) {
        auto& environment=*runtime.missionEnvironment;
        auto& shortcut=environment.lcsExtendedWorld.taxiShortcut;
        shortcut.previousControl=environment.control;
        environment.control=false;
        environment.playerVehicleEntryAsPassenger=true;
        shortcut.state=3;
    }
    if(retarget)storylandCancelPassengerSideCarjack(runtime,vehicle);
    if(!retarget)runtime.vehicleEntryScripted=runtime.missionEnvironment&&
        runtime.missionEnvironment->playerVehicleEntryTarget==vehicle.scriptHandle&&vehicle.scriptHandle>=0;
    runtime.playerVehicleSeat=passengerSeat;
    runtime.vehicleAction=passengerSeat<0&&scriptVehicleHasDriver(runtime,vehicle)?A::Hijack:A::Enter;
    runtime.transitionVehicle=slot;runtime.vehicleActionTime=0;
    runtime.vehicleTransitionPrepared=false;runtime.vehiclePhase={};
    runtime.vehicleEntryDoorSelected=false;
    runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
    runtime.vehicleActionDuration=vehicle.nativeDefinition.entrySeconds+
        (runtime.vehicleAction==A::Hijack?vehicle.nativeDefinition.jackSeconds:0);
    runtime.vehicleActionStart=player;runtime.vehicleExitRight=false;
    if(!retarget)runtime.vehicleWasParked=vehicle.parked;
    if(!storylandVcsOrdinaryBoat(vehicle.nativeDefinition)&&!scriptVehicleHasDriver(runtime,vehicle)) {
        vehicle.parked=true;
        if(passengerSeat<0&&!vehicle.positionFrozen)vehicle.speed=0;
    }
    if(runtime.missionEnvironment) {
        runtime.missionEnvironment->playerVehicleTransition=true;
        runtime.missionEnvironment->playerVehicleEntryTarget=vehicle.scriptHandle;
        runtime.missionEnvironment->playerVehicleEntryAsPassenger=passengerSeat>=0;
    }
    return true;
}
void storylandExtinguishPlayTestVehicle(StorylandPlayTestRuntime& runtime,size_t slot) {
    if(slot>=runtime.vehicles.size())return;
    auto& vehicle=runtime.vehicles[slot];
    vehicle.health=std::max(300.0f,vehicle.health);vehicle.burning=false;vehicle.engineFireSpent=true;
    for(auto& effect:runtime.effects)
        if(effect.vehicle==int(slot)&&effect.kind==StorylandParticleKind::Flame)effect.remaining=0;
    if(runtime.missionEnvironment&&vehicle.scriptHandle>=0)
        for(auto& entry:runtime.missionEnvironment->scriptFires)
            if(entry.second.attachedKind==2&&entry.second.attachedHandle==vehicle.scriptHandle)
                entry.second.active=false;
}

bool storylandFindDeadCharacterPickupPosition(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world, const std::vector<StorylandNativeTrafficActor>& cars,
    int32_t handle, std::array<float,3>& result) {
    if (!runtime.missionEnvironment) {
        return false;
    }
    auto& environment = *runtime.missionEnvironment;
    StorylandNativePoint origin{environment.x, environment.y, environment.z};
    if (handle != 0) {
        const auto character = environment.missionCharacters.find(handle);
        if (character == environment.missionCharacters.end()) {
            return false;
        }
        origin = {character->second.x, character->second.y, character->second.z};
    }
    StorylandNativeCollisionModel clearance;
    clearance.minimum = {-1.2f, -1.2f, -1.2f};
    clearance.maximum = {1.2f, 1.2f, 1.2f};
    clearance.boundingRadius = 1.2f;
    clearance.spheres.push_back({{}, 1.2f, 0, 0});
    StorylandNativeBody sphere;
    sphere.collision = &clearance;
    const auto closePickup = [&](const StorylandNativePoint& point) {
        for (const auto& pickup : environment.pickups) {
            if (!pickup.removed && pickup.type != 0 &&
                distance(point, {pickup.x, pickup.y, pickup.z}) < 1.3f) {
                return true;
            }
        }
        for (const auto& pickup : runtime.pickups) {
            if (pickup.ammunition > 0 && distance(point, pickup.position) < 1.3f) {
                return true;
            }
        }
        return false;
    };
    const auto vehicleOverlap = [&](const StorylandNativePoint& point) {
        for (size_t index = 0; index < runtime.vehicles.size() && index < cars.size(); ++index) {
            if (!runtime.vehicles[index].collisionEnabled) {
                continue;
            }
            if (storylandNativeVehicleBodiesOverlap(point, sphere, cars[index].position,
                vehicleBody(runtime.vehicles[index], cars[index].yaw))) {
                return true;
            }
        }
        for (const auto& entry : environment.missionVehicles) {
            const auto& vehicle = entry.second;
            if (vehicle.deleted || !vehicle.collisionEnabled || vehicle.spawnedSlot >= 0) {
                continue;
            }
            const auto model = world.collisionModels.find(uint32_t(vehicle.model));
            if (model == world.collisionModels.end()) {
                continue;
            }
            StorylandNativeBody body;
            body.collision = &model->second;
            body.collisionTransform = storylandScriptObjectMatrix(0, 0, 0, 0, 0, vehicle.heading);
            if (storylandNativeVehicleBodiesOverlap(point, sphere,
                {vehicle.x, vehicle.y, vehicle.z}, body)) {
                return true;
            }
        }
        return false;
    };
    // Retail 0x1E1AF0 consumes two independent byte angles per attempt and
    // progressively relaxes pickup/vehicle avoidance before the final fallback.
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        const float xAngle = float(environment.nextNativeRandom() & 255u) * 0.024543693289f;
        const float yAngle = float(environment.nextNativeRandom() & 255u) * 0.024543693289f;
        StorylandNativePoint point{origin.x + std::sin(xAngle) * 1.5f,
            origin.y + std::cos(yAngle) * 1.5f, origin.z};
        const StorylandNativePoint bottom{point.x, point.y, -1000.0f};
        const float ground = storylandTraceNativeSegmentCategories(world, point, bottom, true, false);
        if (ground >= 1) {
            continue;
        }
        point.z += (bottom.z - point.z) * ground + 0.5f;
        const StorylandNativePoint start{origin.x, origin.y, origin.z + 0.3f};
        const float length = distance(start, point);
        if (!std::isfinite(length) || length <= 0.0001f) {
            continue;
        }
        const float extension = (length + 0.4f) / length;
        const StorylandNativePoint end{start.x + (point.x - start.x) * extension,
            start.y + (point.y - start.y) * extension,
            start.z + (point.z - start.z) * extension};
        StorylandNativePoint player{environment.x, environment.y, environment.z};
        if (runtime.occupiedVehicle >= 0 && size_t(runtime.occupiedVehicle) < cars.size()) {
            player = cars[size_t(runtime.occupiedVehicle)].position;
        }
        if (attempt < 17 && (std::hypot(point.x - player.x, point.y - player.y) <= 2.0f ||
            closePickup(point) || vehicleOverlap(point))) {
            continue;
        }
        if (storylandScriptLineOfSightHit(runtime, world, cars, {}, start, end,
            attempt < 16 ? 11u : 1u)) {
            continue;
        }
        result = {point.x, point.y, point.z};
        return true;
    }
    result = {origin.x, origin.y, origin.z + 0.4f};
    return true;
}

uint32_t storylandAdrenalineRemainingMilliseconds(const StorylandPlayTestRuntime& runtime) {
    const auto& state=runtime.adrenaline;
    const auto* world=runtime.missionEnvironment;
    if(!state.enabled||!state.active||!world||runtime.health<=0||world->health<=0||
        runtime.wastedActive||runtime.busted)return 0;
    const uint32_t remaining=state.expiresAt-world->gameMilliseconds;
    // The native deadline is game time + 20000, including uint32 clock wrap.
    // Values beyond that interval have expired or belong to another timeline.
    return remaining<=StorylandAdrenalineState::durationMilliseconds?remaining:0;
}

void storylandClearAdrenaline(StorylandPlayTestRuntime& runtime) {
    runtime.adrenaline.active=false;
    runtime.adrenaline.expiresAt=0;
}

void storylandUpdateAdrenaline(StorylandPlayTestRuntime& runtime) {
    if(!storylandAdrenalineRemainingMilliseconds(runtime))storylandClearAdrenaline(runtime);
}

bool storylandSetAdrenalineEnabled(StorylandPlayTestRuntime& runtime,bool enabled,bool vcs,std::string& error) {
    error.clear();
    if(enabled&&!vcs) {error="Adrenaline requires Vice City Stories.";return false;}
    runtime.adrenaline.enabled=enabled;
    if(!enabled) {
        storylandClearAdrenaline(runtime);
        storylandRemoveAdrenalinePickup(runtime);
    }
    return true;
}

bool storylandActivateAdrenaline(StorylandPlayTestRuntime& runtime,bool vcs,std::string& error) {
    error.clear();
    if(vcs&&!runtime.adrenaline.enabled) {error="Enable adrenaline before collecting the pickup.";return false;}
    auto* world=runtime.missionEnvironment;
    if(!world||runtime.health<=0||world->health<=0||runtime.wastedActive||runtime.busted) {
        error="Adrenaline requires a living player in Test mode.";return false;
    }
    // VCS 1E1FA8 and LCS 1CB7E8 refill stamina for twenty game seconds.
    // LCS 348CDC applies one-third time and double locomotion animation rate.
    if(!vcs)runtime.adrenaline.enabled=true;
    world->playerSprintEnergy=world->playerSprintMaximum;
    runtime.adrenaline.expiresAt=world->gameMilliseconds+StorylandAdrenalineState::durationMilliseconds;
    runtime.adrenaline.active=true;
    return true;
}

float storylandAdrenalineTimeScale(const StorylandPlayTestRuntime& runtime,float scriptTimeScale) {
    // Keep the script's own scale intact so its latest value resumes on expiry.
    return storylandAdrenalineRemainingMilliseconds(runtime)?1.0f/3.0f:scriptTimeScale;
}

float storylandAdrenalineAnimationRate(const StorylandPlayTestRuntime& runtime) {
    return storylandAdrenalineRemainingMilliseconds(runtime)?2.0f:1.0f;
}

void storylandRestoreZombiePedestrian(StorylandRuntimePed& ped) {
    if(!ped.zombie.active)return;
    const auto saved=std::move(ped.zombie);
    ped.zombie={};
    ped.model=saved.originalModel;ped.stats=saved.originalStats;
    ped.weapon=saved.originalWeapon;
    ped.ammunition=saved.originalAmmunition;ped.magazine=saved.originalMagazine;
    if(ped.health>0) {
        const float damage=std::max(0.0f,saved.initialHealth-ped.health);
        ped.health=std::max(0.0f,saved.originalHealth-damage);
        if(!saved.halloween)ped.armour=saved.originalArmour;
    }
    ped.hostile=ped.health>0&&saved.originalHostile;
    ped.playOptionHostile=false;ped.melee={};ped.ranged={};
    ped.weaponCooldown=0;ped.reloading=0;ped.fireFlash=0;ped.combatSpeed=0;
    ped.clearFlee();ped.clearGunThreat();
    ped.state=ped.health<=0?StorylandPedState::Dead:
        ped.hostile?StorylandPedState::Combat:StorylandPedState::Walk;
    ped.headValid=false;ped.torsoValid=false;ped.nativeRootValid=false;ped.weaponMuzzleValid=false;
}

void storylandUpdateZombiePedestrian(StorylandPlayTestRuntime& runtime,StorylandRuntimePed& ped) {
    {
        if(!runtime.cheats.halloween||!storylandHalloweenControlAllowed(runtime)||ped.scriptHandle>=0) {
            storylandClearHalloweenDefense(ped);
            ped.halloweenViolenceUntil=0;
        }
        if(ped.halloweenPopulationSpawn&&(!runtime.cheats.halloween||ped.scriptHandle>=0)) {
            if(ped.scriptHandle<0)ped.populationFadeOut=true;
            ped.halloweenPopulationSpawn=false;
            ped.halloweenBaxterCivilian=false;
        }
        if(!runtime.cheats.halloween&&ped.halloweenFear) {
            ped.halloweenFear=false;
            if(ped.fleeActive&&!ped.fleeFromPlayer)ped.clearFlee();
            if(ped.state==StorylandPedState::Flee&&!ped.fleeActive)
                ped.state=ped.hostile?StorylandPedState::Combat:StorylandPedState::Walk;
        }
    }
    if(!runtime.zombiePedestrians&&!runtime.cheats.halloween&&!ped.zombie.active)return;
    const auto& original=ped.zombie.active?ped.zombie.originalStats:ped.stats;
    const bool civilian=storylandHalloweenCivilian(ped,original)&&
        (!ped.serviceVehicleIdentity&&!ped.turfWarActorId&&!ped.populationFadeOut);
    const bool available=runtime.zombiePedestrianModel<runtime.pedestrianModelStats.size()&&
        runtime.zombiePedestrianWeapon<runtime.weapons.size();
    const bool brawn=runtime.zombiePedestrians&&runtime.crime.vcs&&civilian&&available;
    const bool gang=storylandHalloweenStreetGang(runtime.crime.vcs,ped,original);
    const bool military=storylandHalloweenMilitary(runtime.crime.vcs,ped,original);
    const bool eligible=runtime.cheats.halloween&&!brawn&&!ped.emergencyScriptOwned&&
        (military||(!ped.isPolice(runtime.crime.vcs)&&original.name!="STAT_COP"&&(gang||civilian)));
    if(eligible&&!ped.speechIdentity)ped.speechIdentity=storylandNewCharacterSpeechIdentity();
    const bool infected=eligible&&storylandHalloweenSelected(ped.speechIdentity,gang||military);
    const bool chainsaw=infected&&storylandHalloweenChainsawSelected(ped.speechIdentity,gang||military);
    const bool runner=infected&&!chainsaw&&storylandHalloweenRunnerSelected(ped.speechIdentity);
    if(ped.zombie.active&&((!brawn&&!infected)||ped.zombie.halloween!=infected||
        ped.zombie.chainsaw!=chainsaw||ped.zombie.runner!=runner)) {
        storylandRestoreZombiePedestrian(ped);
    }
    if(!brawn&&!infected)return;
    if(ped.zombie.active||ped.health<=0||ped.renderAlpha==0||ped.water.active||
        (infected&&!storylandHalloweenControlAllowed(runtime)))return;
    size_t weapon=runtime.zombiePedestrianWeapon;
    if(infected) {
        const int32_t wanted=chainsaw?11:0;
        const auto found=std::find_if(runtime.weapons.begin(),runtime.weapons.end(),
            [&](const auto& value){return value.nativeId==wanted&&value.fireType==0;});
        if(found==runtime.weapons.end())return;
        weapon=size_t(found-runtime.weapons.begin());
    }
    auto& saved=ped.zombie;
    saved.originalModel=ped.model;saved.originalStats=ped.stats;saved.originalWeapon=ped.weapon;
    saved.originalAmmunition=ped.ammunition;saved.originalMagazine=ped.magazine;
    saved.originalHealth=ped.health;saved.originalArmour=ped.armour;
    saved.originalHostile=ped.hostile&&!ped.playOptionHostile;
    saved.initialHealth=brawn?std::min(ped.health,StorylandBrawnZombie::shootingHealth):ped.health;
    saved.active=true;saved.halloween=infected;saved.chainsaw=chainsaw;saved.runner=runner;
    if(infected&&!runner&&runtime.crime.vcs)
        ped.stats.animationGroup=StorylandBrawnZombie::animationGroup;
    if(runner&&ped.stats.animationGroup!=0&&runtime.missionEnvironment&&
        runtime.missionEnvironment->animationMovementSpeed) {
        const auto& speed=runtime.missionEnvironment->animationMovementSpeed;
        const float sprint=speed(ped.stats.animationGroup,2),run=speed(ped.stats.animationGroup,1);
        if(!std::isfinite(sprint)||sprint<=std::max(0.0f,run))
            ped.stats.animationGroup=0;
    }
    if(brawn) {
        ped.model=runtime.zombiePedestrianModel;
        ped.stats=runtime.pedestrianModelStats[ped.model];
        ped.stats.animationGroup=StorylandBrawnZombie::animationGroup;
        ped.stats.pedType=StorylandBrawnZombie::pedestrianType;
    }
    ped.weapon=weapon;ped.ammunition=0;ped.magazine=0;
    ped.health=saved.initialHealth;
    if(brawn)ped.armour=0;
    ped.hostile=true;ped.playOptionHostile=false;ped.melee={};ped.ranged={};
    ped.weaponCooldown=0;ped.reloading=0;ped.fireFlash=0;ped.combatSpeed=0;ped.timer=0;
    ped.clearFlee();ped.clearGunThreat();ped.state=StorylandPedState::Walk;
    ped.headValid=false;ped.torsoValid=false;ped.nativeRootValid=false;ped.weaponMuzzleValid=false;
}

void StorylandPlayTestRuntime::reset(size_t pedModels,size_t vehicleModels,float hour) {
    const bool extended=extendedAndSaFeatures;
    const bool missionRoutes=missionRoutesEnabled;
    const bool lcsCrouch=extendedLcsCrouch;
    const bool radioEnabled=radioCarouselEnabled;
    const auto savedCheats=cheats;
    *this={};clockHour=hour;
    lcsHud.resetMoney(money);
    extendedAndSaFeatures=extended;extendedLcsCrouch=lcsCrouch;
    missionRoutesEnabled=missionRoutes;
    radioCarouselEnabled=radioEnabled;cheats=savedCheats;
    for(size_t index=0;index<pedestrians.size();++index) pedestrians[index].model=pedModels?index%pedModels:0;
    for(size_t index=0;index<vehicles.size();++index) vehicles[index].model=vehicleModels?index%vehicleModels:0;
}
bool storylandPlayerBulletReactionAllowed(const StorylandPlayTestRuntime& runtime) {
    if(runtime.playerBulletReaction.vehicleImpact&&runtime.playerBulletReaction.knockdown) {
        if(runtime.health<=0||runtime.occupiedVehicle>=0||runtime.playerWater.active||
            runtime.vehicleAction!=StorylandVehicleAction::None)return false;
        return !runtime.missionEnvironment||(!runtime.missionEnvironment->cutscene.playing&&
            !runtime.missionEnvironment->playerWarped&&!runtime.missionEnvironment->playerPositionFrozen&&
            runtime.missionEnvironment->playerCollisionEnabled&&
            !runtime.missionEnvironment->activeVcsCharacterAttachment(runtime.crime.vcs?0:1)&&
            runtime.missionEnvironment->playerAttachedVehicle<0);
    }
    if(runtime.health<=0||!runtime.playerControl||runtime.occupiedVehicle>=0||
        runtime.vehicleAction!=StorylandVehicleAction::None||runtime.entryTransition>=0||
        runtime.playerWater.active||(!runtime.grounded&&!runtime.playerBulletReaction.knockdown)||runtime.jumpLaunching||
        runtime.playerJetSkiFallActive||runtime.vehicleExitPose.active||runtime.extendedMovement.busy()||
        runtime.debugMovement!=StorylandDebugMovement::Walking||
        runtime.playerReaction.action==StorylandPlayerReaction::EvadeDive)return false;
    if(!runtime.missionEnvironment)return true;
    const auto& environment=*runtime.missionEnvironment;
    const int32_t handle=runtime.crime.vcs?0:1;
    return environment.control&&!environment.cutscene.playing&&!environment.playerCutsceneSafe&&!environment.playerWarped&&
        !environment.playerPositionFrozen&&!environment.playerWalkTask.active&&
        !environment.activeVcsCharacterAttachment(handle)&&environment.playerAttachedVehicle<0&&
        !environment.scriptedCharacterAnimations.count(handle)&&
        !environment.pedAnimationRequests.count(handle)&&!environment.mobilePhones.count(handle);
}

bool storylandPlayerBulletReactionActive(const StorylandPlayTestRuntime& runtime) {
    return (runtime.playerBulletReaction.active(runtime.elapsed)||
        (runtime.playerBulletReaction.vehicleImpact&&runtime.playerBulletReaction.knockdown))&&
        storylandPlayerBulletReactionAllowed(runtime);
}

bool storylandMissionBulletReactionAllowed(const StorylandPlayTestRuntime& runtime,int32_t handle) {
    if(!runtime.missionEnvironment)return false;
    const auto& environment=*runtime.missionEnvironment;
    const auto found=environment.missionCharacters.find(handle);
    if(found==environment.missionCharacters.end())return false;
    const auto& character=found->second;
    const auto combat=runtime.missionCombat.find(handle);
    if(combat!=runtime.missionCombat.end()&&combat->second.bulletReaction.vehicleImpact&&
        combat->second.bulletReaction.knockdown) {
        return character.alive&&character.health>0&&!character.networkControlled&&!character.removeFromWorld&&
            character.vehicle<0&&!character.attached&&!character.positionFrozen&&character.collisionEnabled&&
            !environment.cutscene.playing&&!environment.vcsPedFalls.count(handle)&&
            !environment.characterVehicleTasks.count(handle)&&!combat->second.water.active;
    }
    if(!character.alive||character.health<=0||character.networkControlled||character.removeFromWorld||
        character.vehicle>=0||character.attached||character.positionFrozen||character.animationId>=0||
        character.waitState!=0||environment.cutscene.playing||environment.vcsPedFalls.count(handle)||
        environment.characterVehicleTasks.count(handle)||environment.scriptedCharacterAnimations.count(handle)||
        environment.pedAnimationRequests.count(handle)||environment.mobilePhones.count(handle)||
        storylandPlayerReactionHoldsTarget(runtime.playerReaction,StorylandReactionTargetKind::Mission,
            handle,uint32_t(character.model)))return false;
    return combat==runtime.missionCombat.end()||(!combat->second.water.active&&
        (combat->second.bulletReaction.knockdown||!combat->second.gravityPositionValid||combat->second.grounded));
}

bool storylandMissionBulletReactionActive(const StorylandPlayTestRuntime& runtime,int32_t handle) {
    const auto combat=runtime.missionCombat.find(handle);
    return combat!=runtime.missionCombat.end()&&(combat->second.bulletReaction.active(runtime.elapsed)||
        (combat->second.bulletReaction.vehicleImpact&&combat->second.bulletReaction.knockdown))&&
        storylandMissionBulletReactionAllowed(runtime,handle);
}

bool storylandBeginPlayerDeath(StorylandPlayTestRuntime& runtime,
    StorylandDeathAssociation association,bool force) {
    if(runtime.health>0||(!force&&runtime.playerDeath.animation>=0))return false;
    if(association.animation<0)association=storylandNativeDeathAssociation(runtime.crime.vcs,0,-1);
    const bool fallen=runtime.playerJetSkiFallActive||runtime.playerBulletReaction.knockdown||
        (runtime.vehicleExitPose.active&&runtime.vehicleExitPose.recovery!=StorylandVehicleExitRecovery::None);
    if(fallen)association.blendRate*=.5f;
    runtime.playerDeath=association;
    runtime.playerDeathTime=0;
    storylandRetireBulletReaction(runtime.playerBulletReaction);
    storylandQueuePlayerDeathSounds(runtime);
    runtime.movementSpeed=0;
    runtime.playerMelee={};
    runtime.playerReaction.reset();
    runtime.equalizerScope=false;runtime.equalizerScopeHeld=false;
    runtime.pcGrabHeld=false;runtime.pcCancelAim=false;
    runtime.pcGrabCharge=false;runtime.pcGrabQuickStrike=false;runtime.pcGrabBodyStrike=false;
    runtime.playerCrouchPose={};
    runtime.vehicleExitPose={};
    runtime.playerJetSkiFallActive=false;
    runtime.playerJetSkiFall={};
    runtime.playerFall={};
    runtime.jumpLaunching=false;
    runtime.manualAimActive=false;
    runtime.freeAimActive=false;
    storylandClearPlayTestTarget(runtime);
    storylandClearAdrenaline(runtime);
    if(runtime.vehicleAction!=StorylandVehicleAction::None) {
        if(runtime.occupiedVehicle<0&&runtime.transitionVehicle>=0&&
            size_t(runtime.transitionVehicle)<runtime.vehicles.size()) {
            auto& vehicle=runtime.vehicles[size_t(runtime.transitionVehicle)];
            storylandCancelPassengerSideCarjack(runtime,vehicle);
            vehicle.parked=runtime.vehicleWasParked;
        }
        runtime.vehicleAction=StorylandVehicleAction::None;
        runtime.transitionVehicle=-1;
        runtime.vehicleTransitionPrepared=false;
        runtime.vehiclePhase={};
        runtime.vehicleApproach.clear();
        runtime.vehicleActionTime=runtime.vehicleActionDuration=0;
        runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
        if(runtime.occupiedVehicle<0)runtime.playerVehicleSeat=-1;
    }
    if(runtime.missionEnvironment) {
        auto& world=*runtime.missionEnvironment;
        world.playerWalkTask.clear();
        world.playerVehicleTransition=false;
        world.playerVehicleEntryTarget=-1;
        world.playerVehicleEntryAsPassenger=false;
    }
    return true;
}

static void storylandFinishPlayerDamage(StorylandPlayTestRuntime& runtime,float previousHealth,bool bleed,
    int32_t weapon=-1,const StorylandDeathAssociation* death=nullptr,uint8_t kind=0) {
    const float lost=std::max(0.0f,previousHealth-runtime.health);
    if (runtime.health<=0 && previousHealth>0) {
        storylandBeginPlayerDeath(runtime,death?*death:
            storylandNativeDeathAssociation(runtime.crime.vcs,0,-1),true);
    }
    const bool bleeding = !runtime.missionEnvironment || runtime.missionEnvironment->playerBleeding;
    const bool bloodAllowed=bleed&&bleeding&&storylandBloodDamageAllowed(runtime.crime.vcs,kind,weapon);
    if(runtime.health<=0&&previousHealth>0)runtime.playerCorpseBlood.suppressPool=!bloodAllowed;
    if(bloodAllowed&&lost>0) {
        storylandMarkBloodRunover(runtime,runtime.playerPosition,weapon);
        const StorylandNativePoint impact=runtime.playerTorsoValid?runtime.playerTorso:
            StorylandNativePoint{runtime.playerPosition.x,runtime.playerPosition.y,runtime.playerPosition.z+1.05f};
        storylandEmitBloodImpact(runtime,impact,lost);
    }
    const int nativeReaction=runtime.crime.vcs?
        (weapon==storylandNativeFallWeapon(true)?0x69:-1):storylandLcsPlayerDamageSpeech(weapon,kind);
    if(lost>0&&runtime.health>0&&nativeReaction>=0) {
        StorylandPlayTestSoundEvent reaction(StorylandPlayTestSound::Damage);
        reaction.weapon=weapon;
        reaction.nativeSpeech=nativeReaction;
        storylandStampCharacterSoundEvent(runtime,reaction);
        runtime.soundEvents.push_back(reaction);
    }
}
void StorylandPlayTestRuntime::damage(float amount,bool bleed,bool bypassArmour) {
    if(!std::isfinite(amount)||amount<=0||health<=0) return;
    const float previousHealth=health;
    const float absorbed=bypassArmour?0.0f:std::min(armour,amount);
    if(absorbed>0&&!crime.vcs)
        lcsHud.armourLostAt=missionEnvironment?missionEnvironment->gameMilliseconds:trafficClockMilliseconds;
    armour-=absorbed;
    if(!cheats.unlimitedHealth)health=std::max(0.0f,health-(amount-absorbed));
    storylandFinishPlayerDamage(*this,previousHealth,bleed);
}
bool StorylandPlayTestRuntime::inflictDamage(float amount,uint8_t kind,int32_t weapon,bool bleed,
    uint8_t piece,uint8_t direction,bool playerAttack,const StorylandNativePoint* source) {
    if((kind!=0&&kind!=1&&kind!=2&&kind!=4&&kind!=8&&kind!=16)||piece>6||direction>3)return false;
    if(missionEnvironment) {
        const auto& world=*missionEnvironment;
        if(world.playerCutsceneSafe||(world.playerDamageProofs&storylandNativePedDamageProof(crime.vcs,weapon,kind)))
            return false;
        if(crime.vcs) {
            const bool residentSeated=world.inVehicle&&occupiedVehicle>=0&&
                size_t(occupiedVehicle)<vehicles.size()&&vehicles[size_t(occupiedVehicle)].nativeDefinition.domain!=StorylandVehicleDomain::Unknown;
            if(!storylandVcsPedDamageContactAllowed(world.playerCollisionEnabled&&!world.inVehicle,
                residentSeated,world.playerDrownsInWater,weapon))return false;
        } else if(kind==1&&occupiedVehicle>=0&&!world.playerCanBeShotInVehicle)return false;
        if(world.playerFireproofReward&&(weapon==(crime.vcs?17:15)||weapon==(crime.vcs?33:31)))return false;
        if(world.playerOnlyDamagedByPlayer&&!playerAttack&&
            weapon!=storylandNativeDrowningWeapon(crime.vcs)&&
            weapon!=storylandNativeExplosionWeapon(crime.vcs))return false;
    }
    auto result=storylandApplyNativePedDamage(health,armour,amount,true,1,
        storylandNativeDamageBypassesArmour(crime.vcs,weapon));
    if(!result.accepted)return false;
    StorylandDismemberment::AttackScope dismembermentEvent(dismembermentAttack, dismembermentSequence);
    const uint8_t removed = StorylandDismemberment::damageMask(extendedAndSaFeatures,
        crime.vcs, true, cheats.unlimitedHealth, occupiedVehicle >= 0 ||
        (missionEnvironment && (missionEnvironment->inVehicle || missionEnvironment->playerAttachedVehicle >= 0 ||
            (crime.vcs && missionEnvironment->activeVcsCharacterAttachment(0)))),
        kind, weapon, piece, false, result.fatal, dismembermentAttack,
        dismembermentRandom, playerDismemberment);
    if (removed) {
        result.health = 0;
        result.fatal = true;
        StorylandDismemberment::record(playerDismemberment, removed, elapsed, playerPosition, source);
        storylandQueueDismembermentScream(*this,-1,playerPosition,weapon);
    }
    const float previousHealth=health;
    if(result.armour<armour&&!crime.vcs)
        lcsHud.armourLostAt=missionEnvironment?missionEnvironment->gameMilliseconds:trafficClockMilliseconds;
    if(!cheats.unlimitedHealth)health=result.health;
    armour=result.armour;
    const bool meleeImpact=kind==16&&result.applied>0&&storylandIsNativeMeleeWeapon(weapons,weapon);
    if(meleeImpact) {
        storylandCancelMelee(playerMelee);movementSpeed=0;playerMoveBlend=0;
    }
    const auto death=storylandNativeDeathAssociation(crime.vcs,kind,weapon,piece,direction,removed != 0);
    storylandFinishPlayerDamage(*this,previousHealth,bleed,weapon,result.fatal?&death:nullptr,kind);
    StorylandBulletImpact impact;
    impact.weapon=weapon;impact.player=true;
    impact.canKnockDown=!meleeImpact&&(!missionEnvironment||missionEnvironment->playerCanBeShotInVehicle);
    impact.heading=missionEnvironment?missionEnvironment->heading+90.0f:0.0f;
    impact.speed=movementSpeed;impact.verticalSpeed=verticalSpeed;
    if(source)impact.sourceDirection={source->x-playerPosition.x,source->y-playerPosition.y,0};
    if((kind==1||meleeImpact)&&storylandPlayerBulletReactionAllowed(*this)&&
        storylandBeginBulletReaction(*this,playerBulletReaction,direction,impact)) {
        if(!playerBulletReaction.knockdown) {
            if(!meleeImpact)playerBulletReaction.nextAllowedAt=elapsed+storylandPlayerBulletReactionInterval(crime.vcs,weapon);
        } else {grounded=false;verticalSpeed=playerBulletReaction.fall.velocity[2];}
        playerMelee={};playerReaction.clearAction();playerCrouchPose={};
        movementSpeed=0;playerMoveBlend=0;playerStopVariant=-1;playerStopTime=0;
        storylandResetPlayerSprint(*this);
    }
    if(storylandCriticalPlayerScreenBlood(extendedAndSaFeatures||aeroLowScreenDroplets,
        crime.vcs||aeroLowScreenDroplets,kind,bleed,
        previousHealth,health,maximumHealth(),piece)) {
        playerCameraBloodDroplets=std::min(1.0f,playerCameraBloodDroplets+0.60f);
        ++playerCameraBloodSerial;
    }
    if(missionEnvironment) {
        missionEnvironment->health=health;missionEnvironment->armour=armour;
        if(result.applied>0)missionEnvironment->playerLastWeaponDamage=weapon;
    }
    return true;
}
void StorylandPlayTestRuntime::recordCloseExecutionBlood(const StorylandNativePoint& victim,
    uint8_t kind,bool headHit,bool localPlayer) {
    const std::array<float,3> impact{victim.x,victim.y,victim.z+1.1f};
    if(!storylandCloseExecutionScreenBlood(extendedAndSaFeatures||aeroLowScreenDroplets,
        crime.vcs||aeroLowScreenDroplets,localPlayer,
        kind,headHit,screenBloodView,{playerPosition.x,playerPosition.y,playerPosition.z},impact))return;
    if(missionEnvironment&&missionEnvironment->sphereOnScreen&&
        !missionEnvironment->sphereOnScreen(impact,.35f))return;
    playerCameraBloodDroplets=.80f;
    ++playerCameraBloodSerial;
}

float storylandZonePopulationScale(const StorylandMissionEnvironment& world,
    const StorylandNativePoint& point,bool vehicles) {
    const auto population=storylandNativePopulationAt(world,point,world.hour);
    if(!population.available)return 0;
    const int32_t density=vehicles?population.values.cars[0]:population.values.pedestrians[0];
    return density>0?1.0f:0.0f;
}

size_t storylandAmbientPedestrianTarget(const StorylandPlayTestRuntime& runtime,
    const StorylandNativePoint& point) {
    if(!runtime.missionEnvironment||runtime.visibleArea!=0)return 0;
    const auto& world=*runtime.missionEnvironment;
    const auto population=storylandNativePopulationAt(world,point,runtime.clockHour);
    size_t scripted=0;
    for(const auto& vehicle:runtime.vehicles)
        if(vehicle.nativeDefinition.modelId!=UINT32_MAX&&vehicle.hasDriver&&vehicle.health>0&&
            vehicle.scriptHandle<0&&vehicle.generator<0)++scripted;
    for(const auto& entry:world.missionCharacters)
        if(!entry.second.removeFromWorld)++scripted;
    const size_t occupied=scripted+1; // The player occupies a pool slot, but is not an ambient count.
    const size_t available=runtime.pedestrians.size()>occupied?runtime.pedestrians.size()-occupied:0;
    if(population.vcs) {
        const size_t normal=storylandVcsPedestrianTarget(population,world.pedDensityMultiplier,
            world.weatherState.rain,scripted,available);
        const StorylandNativeZone* armyBase=nullptr;
        if(world.zones) {
            for(const auto& zone:world.zones->information)
                if(zone.name=="ARMYBAS") {armyBase=&zone;break;}
            if(!armyBase)armyBase=world.zones->named("ARMYB");
        }
        return storylandHalloweenPedestrianTarget(normal,available,
            runtime.cheats.halloween&&storylandHalloweenControlAllowed(runtime)&&armyBase,true,
            armyBase&&armyBase->contains(point));
    }
    return storylandPopulationDensityTarget(population.available,population.values.pedestrians[0],
        world.pedDensityMultiplier,available);
}

void storylandRefreshPlayTestVehicles(StorylandPlayTestRuntime& runtime,const StorylandNativePaths& paths,
    std::vector<StorylandNativeTrafficActor>& cars,const StorylandNativePoint& player,size_t maximum,
    const StorylandNativeWorld* world,std::vector<StorylandNativeTrafficActor>* pedestrians) {
    if(maximum==0||paths.nodes.empty()||runtime.paused||runtime.pauseMenu||runtime.visibleArea!=0||
        (!paths.vcs&&runtime.elapsed<runtime.nextVehicleRefresh))return;
    runtime.nextVehicleRefresh=runtime.elapsed+0.8f;
    StorylandNativePoint focus=player;
    if(runtime.missionEnvironment&&runtime.missionEnvironment->generateCarsAroundCamera&&
        runtime.missionEnvironment->activeCameraVectors) {
        std::array<float,3> eye{},target{};
        if(runtime.missionEnvironment->activeCameraVectors(eye,target)&&
            std::all_of(eye.begin(),eye.end(),[](float value){return std::isfinite(value);}))focus={eye[0],eye[1],eye[2]};
    }
    float fieldOfView=70;
    StorylandNativePoint cameraDirection{};
    bool cameraDirectionValid=false,steepDownwardCamera=false;
    if(runtime.missionEnvironment) {
        const auto& mission=*runtime.missionEnvironment;
        if(mission.camera.active)fieldOfView=mission.camera.fieldOfView;
        else if(runtime.manualAimActive)fieldOfView=mission.manualAim.fieldOfView;
        if(runtime.crime.vcs)fieldOfView=storylandVcsCameraFieldOfView(fieldOfView,
            mission.camera.vcsFieldOfViewOverride);
        std::array<float,3> eye{},target{};
        if(mission.activeCameraVectors&&mission.activeCameraVectors(eye,target)) {
            cameraDirection={target[0]-eye[0],target[1]-eye[1],target[2]-eye[2]};
            const float length=std::sqrt(cameraDirection.x*cameraDirection.x+
                cameraDirection.y*cameraDirection.y+cameraDirection.z*cameraDirection.z);
            cameraDirectionValid=std::isfinite(length)&&length>0;
            steepDownwardCamera=cameraDirectionValid&&cameraDirection.z/length<-.9f;
        }
    }
    const float generationDistance=storylandVcsCameraGenerationDistance(fieldOfView);
    bool playerVehicle=false;
    float nativeSpeed=0;
    StorylandNativePoint vehicleDirection{};
    if(runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<cars.size()&&
        size_t(runtime.occupiedVehicle)<runtime.vehicles.size()) {
        playerVehicle=true;
        const auto& vehicle=runtime.vehicles[size_t(runtime.occupiedVehicle)];
        const float angle=cars[size_t(runtime.occupiedVehicle)].yaw*radians;
        vehicleDirection={std::cos(angle)*vehicle.speed-std::sin(angle)*vehicle.lateralSpeed,
            std::sin(angle)*vehicle.speed+std::cos(angle)*vehicle.lateralSpeed,0};
        nativeSpeed=std::hypot(vehicleDirection.x,vehicleDirection.y)/StorylandVehicleStepsPerSecond;
    }
    const uint32_t frame=runtime.missionEnvironment?runtime.missionEnvironment->nativeFrameCounter:runtime.fallenWorldFrame;
    const auto generation=storylandVcsTrafficGenerationProfile(playerVehicle,nativeSpeed,frame,
        generationDistance,steepDownwardCamera);
    const auto direction=steepDownwardCamera?StorylandNativePoint{.707f,.707f,0}:
        generation.velocityDirection?vehicleDirection:cameraDirection;
    const float removalDistance=storylandVcsTrafficRemovalDistance(generationDistance,false,steepDownwardCamera,false);
    const auto population=runtime.missionEnvironment?
        storylandNativePopulationAt(*runtime.missionEnvironment,focus,runtime.clockHour):StorylandLcsPopulation{};
    const float densityMultiplier=runtime.missionEnvironment&&std::isfinite(runtime.missionEnvironment->carDensityMultiplier)?
        std::max(0.0f,runtime.missionEnvironment->carDensityMultiplier):0.0f;
    size_t protectedCount=0;
    for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
        const auto& car=runtime.vehicles[slot];
        if(car.serviceAutopilot||car.coopControlled||car.scriptHandle>=0||car.scriptHandle==StorylandVcsPoliceHelicopterHandle||car.scriptHandle==StorylandVcsAmbientHelicopterHandle||car.generator>=0||car.savedGarage>=0||car.craneCarried||
            int(slot)==runtime.occupiedVehicle||int(slot)==runtime.transitionVehicle)++protectedCount;
    }
    const size_t available=runtime.vehicles.size()>protectedCount?runtime.vehicles.size()-protectedCount:0;
    size_t densityLimit=population.vcs?storylandVcsVehicleTarget(population,densityMultiplier,
        protectedCount,std::min(maximum,available)):
        storylandPopulationDensityTarget(population.available,population.values.cars[0],
            densityMultiplier,std::min(maximum,available));
    const bool policeResponse=runtime.wanted>0&&!runtime.policeIgnorePlayer&&runtime.playerControl&&runtime.visibleArea==0;
    const auto responseBudget=storylandPoliceBudget(policeResponse?runtime.wanted:0,paths.vcs);
    const size_t responseCapacity=population.vcs?std::min(available,protectedCount<16?16-protectedCount:0):available;
    densityLimit=std::max(densityLimit,std::min(responseCapacity,size_t(responseBudget.cars)));
    if(population.vcs) {
        size_t ambient=0;
        bool replacement=false;
        for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
            const auto& vehicle=runtime.vehicles[slot];
            if(vehicle.serviceAutopilot||vehicle.coopControlled||vehicle.scriptHandle>=0||vehicle.scriptHandle==StorylandVcsPoliceHelicopterHandle||vehicle.scriptHandle==StorylandVcsAmbientHelicopterHandle||vehicle.generator>=0||vehicle.savedGarage>=0||vehicle.craneCarried||
                int(slot)==runtime.occupiedVehicle||int(slot)==runtime.transitionVehicle||
                int(slot)==storylandRemoteVehicleSlot(runtime))continue;
            ++ambient;
            const bool onScreen=runtime.missionEnvironment&&runtime.missionEnvironment->sphereOnScreen&&
                runtime.missionEnvironment->sphereOnScreen({cars[slot].position.x,cars[slot].position.y,
                    cars[slot].position.z+1},2.0f);
            const float range=std::hypot(cars[slot].position.x-focus.x,cars[slot].position.y-focus.y);
            if(!onScreen&&(!std::isfinite(range)||range>removalDistance))replacement=true;
        }
        if(!replacement&&(ambient>=densityLimit||cars.size()>=runtime.vehicles.size()))return;
    }
    if(population.vcs&&!generation.velocityDirection&&!cameraDirectionValid)return;
    const auto road=population.vcs?storylandVcsTrafficCreationCandidates(paths,focus,direction,generation,false,
        runtime.vehicles.size()*2):storylandCreateNativeTraffic(paths,focus,true,runtime.vehicles.size()*2,20.0f,160.0f,false);
    const auto water=population.vcs?storylandVcsTrafficCreationCandidates(paths,focus,direction,generation,true,
        runtime.vehicles.size()*2):storylandCreateNativeTraffic(paths,focus,true,runtime.vehicles.size()*2,25.0f,160.0f,true);
    uint64_t roadWeight=0,waterWeight=0;
    if(!road.empty())for(size_t model:runtime.roadModels)
        if(model<runtime.modelDefinitions.size())roadWeight+=runtime.modelDefinitions[model].frequency;
    if(!water.empty())for(size_t model:runtime.waterModels)
        if(model<runtime.modelDefinitions.size())waterWeight+=runtime.modelDefinitions[model].frequency;
    // VCS chooses the vehicle class after the path domain is known. Resident
    // boat frequencies must not take away slots from the road population.
    if(population.vcs) {roadWeight=road.size();waterWeight=water.size();}
    const uint64_t totalWeight=roadWeight+waterWeight;
    const size_t waterTarget=totalWeight?size_t(uint64_t(densityLimit)*waterWeight/totalWeight):0;
    const size_t roadTarget=roadWeight?densityLimit-waterTarget:0;
    unsigned creationAttempts=0;
    bool viceCreationUnavailable=pedestrians==nullptr;
    const auto place=[&](size_t index,bool boat) {
        if(population.vcs&&creationAttempts++>=6)return false;
        // Native430988..4309A0 rejects only an ambient water-node creation attempt.
        if(paths.vcs&&boat&&runtime.missionEnvironment&&
            !runtime.missionEnvironment->vcsRandomBoatsEnabled)return false;
        const auto& candidates=boat?water:road;
        const auto& models=boat?runtime.waterModels:runtime.roadModels;
        if(models.empty()||index>=runtime.vehicles.size()||
            (population.vcs?densityLimit==0:(boat?waterTarget:roadTarget)==0))return false;
        size_t selectedModel=models[index%models.size()];
        int nativeClass=-1;
        if(population.available&&!paths.vcs) {
            size_t nearby=0;
            for(size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other)
                if(other!=index&&cars[other].water==boat&&runtime.vehicles[other].scriptHandle<0&&
                    runtime.vehicles[other].generator<0&&distance(cars[other].position,player)<=160.0f)++nearby;
            if(nearby>=(boat?waterTarget:roadTarget))return false;
            const auto random=[&] {return storylandNativeRandom(runtime.populationRandom);};
            selectedModel=SIZE_MAX;
            int attempts=10;
            for(;attempts>0&&selectedModel==SIZE_MAX;--attempts) {
                const int kind=boat?-1:storylandLcsPopulationKind(population.values.cars,random());
                int civilianClass=-1;
                if(kind<0)civilianClass=boat?9+storylandLcsPopulationClass(population.values.boats,random()):
                    storylandLcsPopulationClass(population.values.civilianCars,random());
                const int32_t gangModel=kind>=0&&kind<9?runtime.missionEnvironment->gangs[size_t(kind)].carModel:0;
                const bool configuredGang=kind>=0&&kind<9&&gangModel>0;
                std::vector<size_t> choices;
                uint64_t totalWeight=0;
                for(size_t model:models)if(model<runtime.modelDefinitions.size()) {
                    const auto& definition=runtime.modelDefinitions[model];
                    const bool matches=kind==9?definition.vehicleClass==11:
                        kind>=0?(gangModel>0?definition.modelId==uint32_t(gangModel):definition.vehicleClass==12+kind):
                        definition.vehicleClass==civilianClass;
                    const uint16_t weight=configuredGang?1:definition.frequency;
                    if(matches&&weight>0) {choices.push_back(model);totalWeight+=weight;}
                }
                if(choices.empty())continue;
                uint64_t choice=random()%totalWeight;
                for(size_t model:choices) {
                    const uint16_t frequency=configuredGang?1:runtime.modelDefinitions[model].frequency;
                    if(choice<frequency) {selectedModel=model;break;}
                    choice-=frequency;
                }
            }
            if(selectedModel==SIZE_MAX)return false;
        }
        if(paths.vcs) {
            const bool canCreateViceCrew=!viceCreationUnavailable&&pedestrians&&runtime.missionEnvironment&&
                pedestrians->size()+runtime.missionEnvironment->missionCharacters.size()<runtime.pedestrians.size();
            const auto choice=storylandChooseVcsPopulationVehicle(runtime,population,boat,
                runtime.populationRandom,world,canCreateViceCrew);
            if(choice.model==SIZE_MAX)return false;
            selectedModel=choice.model;nativeClass=choice.nativeClass;
        }
        if(policeResponse&&!boat) {
            size_t officersInCars=0;
            for(size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other) {
                if(other==index)continue;
                const auto& present=runtime.vehicles[other];
                if(present.health>0&&present.hasDriver&&present.scriptHandle<0&&
                    present.scriptHandle!=StorylandVcsPoliceHelicopterHandle&&
                    present.scriptHandle!=StorylandVcsAmbientHelicopterHandle&&
                    storylandLawEnforcementRole(storylandVehicleServiceRole(runtime,present)))++officersInCars;
            }
            if(officersInCars<responseBudget.cars) {
                if(paths.vcs) {
                    const bool canCreateViceCrew=!viceCreationUnavailable&&pedestrians&&runtime.missionEnvironment&&
                        pedestrians->size()+runtime.missionEnvironment->missionCharacters.size()<runtime.pedestrians.size();
                    const uint32_t model=storylandVcsPopulationPoliceModel(runtime,runtime.populationRandom,canCreateViceCrew);
                    const size_t resident=storylandResidentPopulationVehicle(runtime,model);
                    if(resident!=SIZE_MAX) {selectedModel=resident;nativeClass=model==191?24:13;}
                } else {
                    const auto wantedRole=storylandWantedPoliceRole(runtime.wanted);
                    std::vector<size_t> responseModels;
                    for(size_t model:models)if(model<runtime.modelServiceRoles.size()&&
                        runtime.modelServiceRoles[model]==wantedRole&&model<runtime.modelDefinitions.size()&&
                        storylandChooseVehicleDriver(wantedRole,runtime.modelDefinitions[model].vehicleClass,
                            runtime.pedestrianModelStats,runtime.pedestrianModelRoles,runtime.populationRandom)!=SIZE_MAX)
                        responseModels.push_back(model);
                    if(!responseModels.empty())selectedModel=responseModels[(runtime.vehicleRespawns+index)%responseModels.size()];
                }
            }
        }
        const size_t candidateCount=population.vcs?std::min(size_t(1),candidates.size()):candidates.size();
        for(size_t attempt=0;attempt<candidateCount;++attempt) {
            const size_t ordinal=population.vcs?(uint64_t(frame)*6+creationAttempts-1)%candidates.size():attempt;
            const auto& candidate=candidates[ordinal];
            if(population.vcs&&candidate.node<paths.nodes.size()&&candidate.nextNode<paths.nodes.size()&&
                (storylandNativeRandom(runtime.populationRandom)&15u)>
                    storylandVcsTrafficSpawnRate(paths.nodes[candidate.node].flags,paths.nodes[candidate.nextNode].flags))continue;
            if(runtime.missionEnvironment) {
                if(!population.vcs&&runtime.missionEnvironment->sphereOnScreen&&runtime.missionEnvironment->sphereOnScreen(
                    {candidate.position.x,candidate.position.y,candidate.position.z+1},2.0f))continue;
                const float rate=storylandZonePopulationScale(*runtime.missionEnvironment,candidate.position,true);
                if(float((candidate.node*2654435761u+uint32_t(index)*2246822519u)%65536u)/65536.0f>=rate)continue;
            }
            bool occupied=false;
            const float clearance=population.vcs?storylandVcsTrafficCreationClearance(boat):18.0f;
            const auto within=[&](const StorylandNativePoint& point) {
                return population.vcs?std::hypot(point.x-candidate.position.x,point.y-candidate.position.y)<clearance:
                    distance(point,candidate.position)<clearance;
            };
            for(size_t other=0;other<cars.size();++other) {
                if(other!=index&&within(cars[other].position)) {occupied=true;break;}
            }
            if(population.vcs&&!occupied) {
                occupied=runtime.occupiedVehicle<0&&within(player);
                for(size_t other=0;!occupied&&other<runtime.movementPedestrians.size()&&other<runtime.pedestrians.size();++other)
                    if(runtime.pedestrians[other].scriptHandle<0&&!runtime.pedestrians[other].serviceVehicleIdentity&&runtime.pedestrians[other].renderAlpha>0&&
                        within(runtime.movementPedestrians[other]))occupied=true;
                if(runtime.missionEnvironment)for(const auto& entry:runtime.missionEnvironment->missionCharacters)
                    if(!entry.second.removeFromWorld&&within({entry.second.x,entry.second.y,entry.second.z}))occupied=true;
            }
            if(occupied)continue;
            auto placed=candidate;
            StorylandRuntimeVehicle spawnedVehicle;
            spawnedVehicle.model=selectedModel;spawnedVehicle.speed=4.0f;
            if(selectedModel<runtime.modelDefinitions.size())
                storylandApplyVehicleDefinition(spawnedVehicle,runtime.modelDefinitions[selectedModel]);
            if(world&&!boat) {
                if(population.vcs) {
                    if(!storylandPlaceVcsTrafficVehicle(spawnedVehicle,placed,*world))continue;
                } else {
                    const StorylandNativePoint top{placed.position.x,placed.position.y,placed.position.z+1.25f};
                    const StorylandNativePoint bottom{top.x,top.y,placed.position.z-2.0f};
                    uint8_t surface=0;
                    const float hit=storylandTraceNativeGround(*world,top,bottom,surface);
                    if(hit>=1)continue;
                    const float ground=top.z+(bottom.z-top.z)*hit;
                    placed.groundOffset+=ground-placed.position.z;
                    placed.position.z=ground;
                }
            }
            if(population.vcs&&runtime.missionEnvironment&&runtime.missionEnvironment->sphereOnScreen&&
                runtime.missionEnvironment->sphereOnScreen(
                    {placed.position.x,placed.position.y,placed.position.z+1},2.0f))continue;
            const bool vice=paths.vcs&&nativeClass==13&&runtime.missionEnvironment&&
                selectedModel<runtime.modelDefinitions.size()&&runtime.modelDefinitions[selectedModel].modelId==204;
            const bool replacing=index<cars.size();
            StorylandNativeTrafficActor previousActor;
            StorylandRuntimeVehicle previousVehicle;
            if(vice&&replacing) {previousActor=cars[index];previousVehicle=runtime.vehicles[index];}
            if(index==cars.size()) cars.push_back(placed);
            else if(index<cars.size()) cars[index]=placed;
            else return false;
            auto& vehicle=runtime.vehicles[index];
            vehicle=std::move(spawnedVehicle);
            if(vehicle.model<runtime.modelDefinitions.size()) {
                const auto& definition=runtime.modelDefinitions[vehicle.model];
                if(nativeClass>=0)vehicle.nativeDefinition.vehicleClass=int8_t(nativeClass);
                if(vice) {
                    vehicle.vcsViceUnit=true;
                    vehicle.vcsViceCrewSequence=uint8_t(runtime.missionEnvironment->vcsViceDispatch.crewSequence);
                }
                if(!storylandAssignVehicleDriver(runtime,vehicle,runtime.vehicleRespawns+uint32_t(index))) {
                    vehicle.hasDriver=false;
                    vehicle.parked=true;
                    vehicle.speed=0;
                }
                if(vehicle.vcsTrafficRail.active) {
                    const int rating=nativeClass>=0?nativeClass:definition.vehicleClass;
                    const bool simple=StorylandVcsTrafficSupport::simpleSpawn(rating,boat,policeResponse?3:1);
                    const bool mad=StorylandVcsTrafficSupport::madDriver(definition.motorcycle()?2:1,
                        storylandNativeRandom(runtime.populationRandom),false);
                    vehicle.vcsTrafficRail.active=simple&&!mad&&vehicle.hasDriver;
                }
                if(!definition.colors.empty()) {
                    const size_t selected = (runtime.vehicleRespawns+index)%definition.colors.size();
                    const auto& pair=definition.colors[selected];
                    vehicle.colorSet = int32_t(selected);
                    vehicle.primaryColor=pair[0];vehicle.secondaryColor=pair[1];
                }
            }
            if(!vehicle.nativeDefinition.hasNativeWheelDimensions&&vehicle.model<runtime.modelWheelRadii.size()&&runtime.modelWheelRadii[vehicle.model]>0)
                vehicle.wheelRadius=runtime.modelWheelRadii[vehicle.model];
            if(vehicle.model<runtime.modelExtents.size()) {
                vehicle.halfWidth=runtime.modelExtents[vehicle.model][0];
                vehicle.halfLength=runtime.modelExtents[vehicle.model][1];
                if(runtime.modelExtents[vehicle.model][2]>.3f)vehicle.bodyHeight=runtime.modelExtents[vehicle.model][2];
            }
            if(vice) {
                if(!pedestrians||!storylandCompleteVcsViceCrew(runtime,*pedestrians,cars,index)) {
                    if(replacing) {cars[index]=previousActor;runtime.vehicles[index]=previousVehicle;}
                    else {cars.pop_back();runtime.vehicles[index]=StorylandRuntimeVehicle{};}
                    viceCreationUnavailable=true;
                    return false;
                }
            }
            for (auto& contact : runtime.vehicles) {
                if (contact.lastCollidedSlot == int32_t(index)) contact.lastCollidedSlot = -1;
                if (contact.pendingContactSlot == int32_t(index)) {
                    contact.pendingContactSlot = -1;contact.pendingBodyImpact = false;
                }
            }
            ++runtime.vehicleRespawns;
            return true;
        }
        return false;
    };
    size_t roadCount=0,waterCount=0;
    for(size_t index=0;index<cars.size()&&index<runtime.vehicles.size();++index) {
        const bool boat=cars[index].water;
        const int32_t scriptHandle=runtime.vehicles[index].scriptHandle;
        const auto& live=runtime.vehicles[index];
        if(scriptHandle<0&&scriptHandle!=StorylandVcsPoliceHelicopterHandle&&scriptHandle!=StorylandVcsAmbientHelicopterHandle&&
            live.generator<0&&live.savedGarage<0&&!live.craneCarried&&
            int(index)!=runtime.occupiedVehicle&&int(index)!=runtime.transitionVehicle) {
            if(boat)++waterCount;else ++roadCount;
        }
        bool missionOwned=scriptHandle>=0;
        if(missionOwned&&runtime.missionEnvironment) {
            const auto found=runtime.missionEnvironment->missionVehicles.find(scriptHandle);
            if(found!=runtime.missionEnvironment->missionVehicles.end())missionOwned=found->second.persistent&&!found->second.deleted;
            for(const auto& character:runtime.missionEnvironment->missionCharacters)
                if(character.second.persistent&&character.second.alive&&character.second.vehicle==scriptHandle)missionOwned=true;
        }
        if(runtime.vehicles[index].serviceAutopilot||int(index)==runtime.occupiedVehicle||int(index)==runtime.transitionVehicle||
            int(index)==storylandRemoteVehicleSlot(runtime)||scriptHandle==StorylandVcsPoliceHelicopterHandle||scriptHandle==StorylandVcsAmbientHelicopterHandle||runtime.vehicles[index].generator>=0||
            missionOwned||runtime.vehicles[index].savedGarage>=0||craneOwnsVehicle(runtime,runtime.vehicles[index]))continue;
        const bool onScreen=runtime.missionEnvironment&&runtime.missionEnvironment->sphereOnScreen&&
            runtime.missionEnvironment->sphereOnScreen({cars[index].position.x,cars[index].position.y,
                cars[index].position.z+1},2.0f);
        const float range=population.vcs?std::hypot(cars[index].position.x-focus.x,cars[index].position.y-focus.y):
            distance(cars[index].position,focus);
        const bool expired=population.vcs?range>removalDistance:
            range>160.0f||(runtime.vehicles[index].stoppedSeconds>12.0f&&
                !runtime.vehicles[index].waitingForSignal&&
                !runtime.vehicles[index].editorTrafficAhead&&range>35.0f);
        if(!onScreen&&(!std::isfinite(range)||expired)) {
            if(place(index,boat)&&scriptHandle>=0&&runtime.missionEnvironment) {
                const auto found=runtime.missionEnvironment->missionVehicles.find(scriptHandle);
                if(found!=runtime.missionEnvironment->missionVehicles.end()) {
                    found->second.deleted=true;found->second.alive=false;found->second.spawnedSlot=-1;
                }
            }
        }
    }
    if(population.vcs) {
        size_t count=roadCount+waterCount;
        while(count<densityLimit&&cars.size()<runtime.vehicles.size()&&creationAttempts<6) {
            if(road.empty()&&water.empty())break;
            const bool boat=road.empty()||(!water.empty()&&
                storylandNativeRandomRange(runtime.populationRandom,uint32_t(road.size()+water.size()))>=road.size());
            if(place(cars.size(),boat))++count;
        }
        return;
    }
    while(roadCount<roadTarget&&cars.size()<runtime.vehicles.size()) {
        if(!place(cars.size(),false)) break;
        ++roadCount;
    }
    while(waterCount<waterTarget&&cars.size()<runtime.vehicles.size()) {
        if(!place(cars.size(),true)) break;
        ++waterCount;
    }
}
static int storylandPatrolFaction(const StorylandRuntimePed& ped) {
    if (ped.scriptHandle >= 0 || ped.serviceVehicleIdentity || ped.turfWarActorId ||
        ped.serviceRole != StorylandServiceRole::Civilian || ped.policePursuing ||
        ped.health <= 0 || ped.renderAlpha == 0 || ped.populationFadeOut || ped.water.active ||
        ped.hostile || ped.fleeActive || ped.zombie.active) return -1;
    if (ped.extendedGangIdentity >= 0) return 100 + ped.extendedGangIdentity;
    return ped.stats.valid && ped.stats.pedType >= 7 && ped.stats.pedType <= 15 ?
        ped.stats.pedType - 7 : -1;
}

static uint64_t storylandAllocatePatrolGroup(StorylandPlayTestRuntime& runtime) {
    for (;;) {
        const uint64_t group = runtime.nextPatrolGroup++;
        if (!group) continue;
        const bool used = std::any_of(runtime.pedestrians.begin(), runtime.pedestrians.end(),
            [&](const auto& ped) { return ped.patrol.group == group; });
        if (!used) return group;
    }
}

void storylandUpdateAmbientPatrols(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld* world, const std::vector<StorylandNativeTrafficActor>& actors) {
    if (!runtime.crime.vcs) {
        for (auto& ped : runtime.pedestrians) ped.patrol.clear();
        return;
    }
    const size_t count = std::min(actors.size(), runtime.pedestrians.size());
    for (size_t index = 0; index < count; ++index) {
        auto& ped = runtime.pedestrians[index];
        if(ped.patrol.role==0) {
            ped.patrol.running=false;
            ped.patrol.waiting=false;
            ped.patrol.seekNode=UINT32_MAX;
        }
        if (storylandPatrolFaction(ped) < 0 || actors[index].vehicle || actors[index].water ||
            storylandPlayerReactionHoldsTarget(runtime.playerReaction,
                StorylandReactionTargetKind::Ambient, int32_t(index), ped.stats.modelId)) ped.patrol.clear();
    }
    for (size_t index = 0; index < count; ++index) {
        const uint64_t group = runtime.pedestrians[index].patrol.group;
        if (!group) continue;
        bool processed = false;
        for (size_t before = 0; before < index; ++before)
            if (runtime.pedestrians[before].patrol.group == group) { processed = true; break; }
        if (processed) continue;
        std::vector<size_t> members;
        for (size_t other = index; other < count; ++other)
            if (runtime.pedestrians[other].patrol.group == group) members.push_back(other);
        if (members.size() < 2) { runtime.pedestrians[index].patrol.clear(); continue; }
        const auto leader = std::find_if(members.begin(), members.end(),
            [&](size_t slot) { return runtime.pedestrians[slot].patrol.role == 0; });
        const size_t leaderSlot = leader == members.end() ? members.front() : *leader;
        const int faction = storylandPatrolFaction(runtime.pedestrians[leaderSlot]);
        uint8_t role = 1;
        for (const size_t slot : members) {
            auto& member = runtime.pedestrians[slot];
            if (storylandPatrolFaction(member) != faction ||
                distance(actors[slot].position, actors[leaderSlot].position) > 25.0f) {
                member.patrol.clear(); continue;
            }
            member.patrol.role = slot == leaderSlot ? 0 : role++;
        }
    }
    if (!world || runtime.elapsed < runtime.patrolRecruitAt ||
        (runtime.missionEnvironment && runtime.missionEnvironment->cutscene.playing)) return;
    runtime.patrolRecruitAt = runtime.elapsed + 1.0f;
    for (size_t leader = 0; leader < count; ++leader) {
        auto& first = runtime.pedestrians[leader];
        const int faction = storylandPatrolFaction(first);
        if (faction < 0 || first.patrol.group || actors[leader].vehicle || actors[leader].water) continue;
        std::array<size_t,3> members{leader, SIZE_MAX, SIZE_MAX};
        size_t found = 1;
        for (size_t slot = leader + 1; slot < count && found < members.size(); ++slot) {
            const auto& ped = runtime.pedestrians[slot];
            if (ped.patrol.group || storylandPatrolFaction(ped) != faction ||
                actors[slot].vehicle || actors[slot].water ||
                distance(actors[leader].position, actors[slot].position) > 12.0f ||
                std::fabs(actors[leader].position.z - actors[slot].position.z) > 1.0f) continue;
            auto from = actors[leader].position, to = actors[slot].position;
            from.z += 1.0f; to.z += 1.0f;
            if (storylandTraceNativeSegment(*world, from, to) < .99f) continue;
            members[found++] = slot;
        }
        if (found != members.size()) continue;
        const uint64_t group = storylandAllocatePatrolGroup(runtime);
        for (size_t role = 0; role < members.size(); ++role) {
            auto& member = runtime.pedestrians[members[role]];
            member.patrol = {group, uint8_t(role), storylandNativeRandom(runtime.populationRandom), 0, false};
        }
    }
}

struct StorylandHalloweenBaxterPool {
    const StorylandNativeZone* base=nullptr;
    size_t ambient=0;
    size_t free=0;
};

static StorylandHalloweenBaxterPool storylandHalloweenBaxterPool(
    const StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& actors) {
    StorylandHalloweenBaxterPool pool;
    for(const auto& zone:world.zones.information)
        if(zone.name=="ARMYBAS") {pool.base=&zone;break;}
    if(!pool.base)pool.base=world.zones.named("ARMYB");
    const size_t occupied=std::min(actors.size(),runtime.pedestrians.size());
    pool.free=runtime.pedestrians.size()-occupied;
    for(size_t index=0;index<occupied;++index) {
        const auto& ped=runtime.pedestrians[index];
        if(pool.base&&ped.scriptHandle<0&&ped.health>0&&ped.renderAlpha>0&&
            pool.base->contains(actors[index].position))++pool.ambient;
        if(ped.scriptHandle<0&&!ped.renderAlpha&&!ped.serviceVehicleIdentity&&
            !ped.turfWarActorId&&int(index)!=runtime.targetedPed&&
            !storylandIsLivingArmyPedestrian(ped,world.paths.vcs))++pool.free;
    }
    return pool;
}

void storylandRefreshLcsPedestrians(StorylandPlayTestRuntime& runtime,const StorylandNativePaths& paths,
    const StorylandNativeWorld& world,std::vector<StorylandNativeTrafficActor>& pedestrians,
    const StorylandNativePoint& player,float cameraYaw) {
    if(runtime.paused||runtime.pauseMenu||runtime.health<=0||runtime.visibleArea!=0||
        !runtime.missionEnvironment||runtime.pedestrianModelStats.empty()||
        (!paths.vcs&&runtime.elapsed<runtime.nextLcsPedestrianRefresh))return;
    runtime.nextLcsPedestrianRefresh=runtime.elapsed+0.8f;
    const auto population=storylandNativePopulationAt(*runtime.missionEnvironment,player,runtime.clockHour);
    if(!population.available)return;
    const size_t target=storylandAmbientPedestrianTarget(runtime,player);
    const bool halloween=runtime.cheats.halloween&&storylandHalloweenControlAllowed(runtime);
    StorylandHalloweenBaxterPool baxter;
    if(paths.vcs&&halloween)baxter=storylandHalloweenBaxterPool(runtime,world,pedestrians);
    const StorylandNativeZone* armyBase=baxter.base;
    if(paths.vcs&&!armyBase) {
        for(const auto& zone:world.zones.information)
            if(zone.name=="ARMYBAS") {armyBase=&zone;break;}
        if(!armyBase)armyBase=world.zones.named("ARMYB");
    }
    const bool playerInBaxter=halloween&&armyBase&&armyBase->contains(player);
    std::array<bool,9> availableGangs{};
    if(halloween)for(size_t gang=0;gang<availableGangs.size();++gang) {
        if(paths.vcs&&gang==size_t(StorylandFortBaxterRetailResponse::GangId))continue;
        for(int32_t model:runtime.missionEnvironment->gangs[gang].pedModels)
            if(model>0&&std::any_of(runtime.pedestrianModelStats.begin(),runtime.pedestrianModelStats.end(),
                [model](const auto& stats){return stats.valid&&stats.modelId==uint32_t(model);}))
                availableGangs[gang]=true;
    }
    const bool policeAvailable=halloween&&std::any_of(runtime.pedestrianModelStats.begin(),
        runtime.pedestrianModelStats.end(),[&](const auto& stats){
            const size_t index=size_t(&stats-runtime.pedestrianModelStats.data());
            return stats.valid&&(paths.vcs?index<runtime.pedestrianModelRoles.size()&&
                runtime.pedestrianModelRoles[index]==StorylandServiceRole::Police:stats.pedType==6);
        });
    size_t nearby=0,nearbyGangs=0,nearbyPolice=0,slot=SIZE_MAX,populationReplacement=SIZE_MAX;
    for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
        const auto& ped=runtime.pedestrians[index];
        const float range=distance(pedestrians[index].position,player);
        // Keep the base population from consuming the public-street target
        // when Victor crosses the gate, and vice versa.
        const bool samePopulationArea=!halloween||!armyBase||
            armyBase->contains(pedestrians[index].position)==playerInBaxter;
        if(samePopulationArea&&ped.scriptHandle<0&&!ped.serviceVehicleIdentity&&ped.renderAlpha>0&&range<115.0f)++nearby;
        if(samePopulationArea&&halloween&&ped.health>0&&ped.renderAlpha>0&&!ped.populationFadeOut&&range<115.0f&&
            storylandHalloweenStreetGang(paths.vcs,ped,ped.zombie.active?ped.zombie.originalStats:ped.stats))
            ++nearbyGangs;
        if(samePopulationArea&&halloween&&ped.health>0&&ped.renderAlpha>0&&!ped.populationFadeOut&&range<115.0f&&
            ped.scriptHandle<0&&!ped.serviceVehicleIdentity&&ped.isPolice(paths.vcs))++nearbyPolice;
        const bool onScreen=runtime.missionEnvironment->sphereOnScreen&&
            runtime.missionEnvironment->sphereOnScreen({pedestrians[index].position.x,pedestrians[index].position.y,
                pedestrians[index].position.z+.9f},.9f);
        if(ped.scriptHandle<0&&!ped.serviceVehicleIdentity&&ped.turfWarActorId==0&&int(index)!=runtime.targetedPed&&
            !storylandIsLivingArmyPedestrian(ped,paths.vcs)&&
            (ped.renderAlpha==0||(!ped.policePursuing&&!ped.hostile&&!storylandIsAdditionalFortBaxterPatrol(ped)&&
                range>120.0f&&!onScreen)))slot=index;
        const float angle=std::atan2(pedestrians[index].position.y-player.y,
            pedestrians[index].position.x-player.x)/radians;
        const bool ahead=std::fabs(std::remainder(angle-cameraYaw,360.0f))<100.0f;
        if(samePopulationArea&&halloween&&!onScreen&&!ahead&&range>40.0f&&range<115.0f&&ped.health>0&&ped.renderAlpha>0&&
            !ped.populationFadeOut&&!ped.hostile&&!ped.fleeActive&&!ped.zombie.active&&
            !ped.serviceVehicleIdentity&&!ped.turfWarActorId&&int(index)!=runtime.targetedPed&&
            storylandHalloweenCivilian(ped,ped.stats))populationReplacement=index;
    }
    const bool replenishGangs=halloween&&target>=6&&nearbyGangs<std::max(size_t(1),target/6)&&
        std::any_of(availableGangs.begin(),availableGangs.end(),[](bool available){return available;});
    const bool replenishPolice=policeAvailable&&target>=6&&nearbyPolice<std::max(size_t(1),target/8);
    const bool forcePolice=nearby>=target&&replenishPolice&&populationReplacement!=SIZE_MAX;
    const bool forceGang=nearby>=target&&!forcePolice&&replenishGangs&&populationReplacement!=SIZE_MAX;
    if(nearby>=target&&!forceGang&&!forcePolice)return;
    if(forceGang||forcePolice)slot=populationReplacement;
    if(slot==SIZE_MAX&&pedestrians.size()<runtime.pedestrians.size())slot=pedestrians.size();
    if(slot==SIZE_MAX)return;
    const auto random=[&] {return storylandNativeRandom(runtime.populationRandom);};
    const auto range=[&](uint32_t limit) {
        return paths.vcs?storylandNativeRandomRange(runtime.populationRandom,limit):random()%limit;
    };
    const auto candidates=storylandCreateNativeTraffic(paths,player,false,runtime.pedestrians.size(),40.0f,100.0f);
    // Choose the population table and PEDGRP for the actual spawn point. The
    // player's zone can be Fort Baxter while the candidate is on a public
    // pavement on the opposite side of the base wall.
    const auto selectPedForPosition=[&](const StorylandNativePoint& position,
        StorylandRuntimePed& spawned)->bool {
        const auto localPopulation=storylandNativePopulationAt(*runtime.missionEnvironment,
            position,runtime.clockHour);
        if(!localPopulation.available)return false;
        const uint32_t choice=random();
        const int ordinaryKind=storylandPopulationKind(localPopulation,false,choice);
        int kind=ordinaryKind;
        if(halloween)kind=forceGang?
            storylandHalloweenGangKind(localPopulation.values.pedestrians,availableGangs,choice):
            forcePolice?9:storylandHalloweenPopulationKind(localPopulation.values.pedestrians,availableGangs,choice);
        if(halloween&&kind==9&&!policeAvailable)kind=-1;
        const bool halloweenBase=runtime.cheats.halloween&&paths.vcs&&armyBase&&armyBase->contains(position);
        if(halloweenBase)kind=StorylandFortBaxterRetailResponse::GangId;
        if(!halloweenBase&&paths.vcs&&runtime.extendedAndSaFeatures&&runtime.extendedGangSlotAt&&kind>=0&&kind<9) {
            const int32_t replacement=runtime.extendedGangSlotAt(position,kind);
            if((replacement>=0&&replacement<9)||
                (replacement==StorylandExtendedHaitianGang::populationKind&&runtime.extendedHaitianGang.available))
                kind=replacement;
        }
        if(!storylandArmyPopulationPositionAllowed(paths.vcs,kind,armyBase,position))
            kind=-1;
        if(!storylandPedestrianPopulationPositionAllowed(paths.vcs,runtime.cheats.halloween,kind,armyBase,position))
            return false;

        const auto& mission=*runtime.missionEnvironment;
        const bool customGang=paths.vcs&&runtime.extendedAndSaFeatures&&
            kind==StorylandExtendedHaitianGang::populationKind&&runtime.extendedHaitianGang.available;
        const bool nativeGang=kind>=0&&kind<9;
        std::vector<size_t> models;
        const auto addModel=[&](uint32_t modelId) {
            for(size_t index=0;index<runtime.pedestrianModelStats.size();++index) {
                const auto& stats=runtime.pedestrianModelStats[index];
                if(stats.valid&&stats.modelId==modelId)models.push_back(index);
            }
        };
        if(nativeGang||customGang) {
            const auto& gangModels=customGang?runtime.extendedHaitianGang.pedModels:
                mission.gangs[size_t(kind)].pedModels;
            for(int32_t modelId:gangModels)
                if(modelId>0)addModel(uint32_t(modelId));
        } else if(kind==9) {
            for(size_t index=0;index<runtime.pedestrianModelStats.size();++index) {
                const auto& stats=runtime.pedestrianModelStats[index];
                const bool ordinaryVcsPolice=index<runtime.pedestrianModelRoles.size()&&
                    runtime.pedestrianModelRoles[index]==StorylandServiceRole::Police;
                if(stats.valid&&(paths.vcs?ordinaryVcsPolice:stats.pedType==6))
                    models.push_back(index);
            }
        } else {
            const size_t group=localPopulation.values.pedestrianGroup;
            if(group<runtime.lcsPedestrianGroups.size()) {
                // Repeated entries in the retail group are selection weights.
                // Consider all *resident* models before choosing, instead of
                // choosing one unloaded ID and repeatedly failing to spawn.
                for(uint32_t modelId:runtime.lcsPedestrianGroups[group]) {
                    for(size_t index=0;index<runtime.pedestrianModelStats.size();++index) {
                        const auto& stats=runtime.pedestrianModelStats[index];
                        const bool civilianRole=!paths.vcs||
                            (index<runtime.pedestrianModelRoles.size()&&
                             runtime.pedestrianModelRoles[index]==StorylandServiceRole::Civilian);
                        if(stats.valid&&stats.modelId==modelId&&civilianRole&&
                            (stats.pedType==4||stats.pedType==5||
                             stats.pedType==18||stats.pedType==20))
                            models.push_back(index);
                    }
                }
            } else if(!paths.vcs) {
                for(size_t index=0;index<runtime.pedestrianModelStats.size();++index) {
                    const auto& stats=runtime.pedestrianModelStats[index];
                    if(stats.valid&&(stats.pedType==4||stats.pedType==5||
                                    stats.pedType==18||stats.pedType==20))
                        models.push_back(index);
                }
            }
        }
        if(models.empty())return false;

        const auto presentModels=storylandPresentPedestrianModels(runtime,pedestrians.size(),slot);
        size_t selected=SIZE_MAX;
        if(paths.vcs&&kind<0) {
            selected=storylandChooseVcsAmbientCivilian(
                runtime.lcsPedestrianGroups[localPopulation.values.pedestrianGroup],
                runtime.pedestrianModelStats,runtime.pedestrianModelRoles,presentModels,random());
        } else {
            const auto occurrences=storylandResidentPedestrianOccurrences(runtime.pedestrianModelStats,presentModels);
            selected=storylandSelectVariedPedestrianModel(models,occurrences,random(),
                storylandAmbientPedestrianModelLimit(paths.vcs,kind));
        }
        if(selected==SIZE_MAX)return false;
        spawned={};
        spawned.model=selected;
        spawned.stats=runtime.pedestrianModelStats[selected];
        spawned.halloweenPopulationSpawn=halloween&&kind>=0&&(forceGang||forcePolice||kind!=ordinaryKind);
        if(nativeGang||customGang) {
            spawned.stats.pedType=customGang?StorylandExtendedHaitianGang::pedestrianType:7+kind;
            spawned.extendedGangIdentity=customGang?StorylandExtendedHaitianGang::populationKind:-1;
            spawned.fortBaxterSoldier=paths.vcs&&!customGang&&
                kind==StorylandFortBaxterRetailResponse::GangId;
            spawned.health=float(customGang?runtime.extendedHaitianGang.health:
                mission.gangs[size_t(kind)].health);
            spawned.armour=float(customGang?runtime.extendedHaitianGang.armour:
                mission.gangs[size_t(kind)].armour);
            const auto& weapons=customGang?runtime.extendedHaitianGang.weapons:
                mission.gangs[size_t(kind)].weapons;
            const int32_t nativeWeapon=weapons[range(2)];
            bool weaponAvailable=false;
            for(size_t weapon=0;weapon<runtime.weapons.size();++weapon)
                if(runtime.weapons[weapon].nativeId==nativeWeapon) {
                    spawned.weapon=weapon;
                    spawned.magazine=runtime.weapons[weapon].clipSize;
                    weaponAvailable=true;
                    break;
                }
            if(!weaponAvailable)return false;
        } else if(kind==9) {
            spawned.serviceRole=selected<runtime.pedestrianModelRoles.size()?
                runtime.pedestrianModelRoles[selected]:StorylandServiceRole::Police;
            storylandInitializePoliceLoadout(runtime,spawned);
        }
        return true;
    };
    for(auto candidate:candidates) {
        const bool candidateInBaxter=armyBase&&armyBase->contains(candidate.position);
        if(!storylandHalloweenBaxterSpawnAllowed(halloween&&paths.vcs,playerInBaxter,candidateInBaxter,
            baxter.ambient,target,baxter.free,runtime.pedestrians.size()))continue;
        const float angle=std::atan2(candidate.position.y-player.y,candidate.position.x-player.x)/radians;
        if(std::fabs(std::remainder(angle-cameraYaw,360.0f))<100.0f&&
            storylandTraceNativeSegment(world,{player.x,player.y,player.z+1},
                {candidate.position.x,candidate.position.y,candidate.position.z+1})>=0.99f)continue;
        bool occupied=false;
        for(size_t index=0;index<pedestrians.size();++index)
            if(index!=slot&&index<runtime.pedestrians.size()&&runtime.pedestrians[index].renderAlpha>0&&
                distance(pedestrians[index].position,candidate.position)<3.0f) {occupied=true;break;}
        if(occupied)continue;
        uint8_t surface=0;
        const StorylandNativePoint top{candidate.position.x,candidate.position.y,candidate.position.z+1},
            bottom{candidate.position.x,candidate.position.y,candidate.position.z-2};
        const float hit=storylandTraceNativeGround(world,top,bottom,surface);
        if(hit>=1)continue;
        candidate.position.z=top.z+(bottom.z-top.z)*hit;
        const auto placement=storylandMoveNativeBody(world,candidate.position,candidate.position,storylandNativeCharacterBody());
        if(!placement.clear)continue;
        candidate.position=placement.position;
        StorylandRuntimePed spawned;
        if(!selectPedForPosition(candidate.position,spawned))continue;
        std::array<size_t,3> squadSlots{slot,SIZE_MAX,SIZE_MAX};
        std::array<StorylandNativeTrafficActor,3> squadActors{candidate,candidate,candidate};
        std::array<StorylandRuntimePed,3> squadPeds{spawned,spawned,spawned};
        bool squad = paths.vcs && storylandPatrolFaction(spawned) >= 0 && nearby + 3 <= target &&
            !runtime.missionEnvironment->introMissionProtected &&
            storylandHalloweenBaxterSpawnAllowed(halloween,playerInBaxter,candidateInBaxter,
                baxter.ambient,target,baxter.free,runtime.pedestrians.size(),3);
        size_t appendSlot = pedestrians.size() + (slot == pedestrians.size() ? 1 : 0);
        for (size_t role = 1; role < 3 && squad; ++role) {
            if (appendSlot < runtime.pedestrians.size()) squadSlots[role] = appendSlot++;
            else {
                for (size_t other = 0; other < pedestrians.size(); ++other) {
                    const auto& ped = runtime.pedestrians[other];
                    if (other == slot || other == squadSlots[1] || ped.scriptHandle >= 0 ||
                        ped.serviceVehicleIdentity || ped.turfWarActorId || int(other) == runtime.targetedPed ||
                        storylandIsLivingArmyPedestrian(ped,paths.vcs) ||
                        ped.renderAlpha != 0) continue;
                    squadSlots[role] = other; break;
                }
            }
            if (squadSlots[role] == SIZE_MAX) { squad = false; break; }
            const uint32_t variation = random();
            const auto formation = storylandVcsFormationTarget(int32_t(role),
                {candidate.position.x,candidate.position.y,candidate.position.z},candidate.yaw-90,variation);
            auto& follower = squadActors[role];
            follower.position = {formation[0],formation[1],formation[2]};
            uint8_t followerSurface = 0;
            StorylandNativePoint normal{};
            const StorylandNativePoint high{formation[0],formation[1],candidate.position.z+1},
                low{formation[0],formation[1],candidate.position.z-1};
            const float floor = storylandTraceNativeGround(world,high,low,followerSurface,&normal);
            if (floor >= 1 || floor < 0 || !std::isfinite(floor) || normal.z < .65f) { squad=false; break; }
            follower.position.z = high.z + (low.z-high.z)*floor;
            if(!storylandPedestrianPopulationPositionAllowed(paths.vcs,runtime.cheats.halloween,
                spawned.fortBaxterSoldier?StorylandFortBaxterRetailResponse::GangId:
                    storylandPatrolFaction(spawned),armyBase,follower.position)) {
                squad=false;break;
            }
            if (std::fabs(follower.position.z-candidate.position.z)>1 ||
                !storylandNativeBodyClear(world,follower.position,storylandNativeCharacterBody()) ||
                storylandTraceNativeSegment(world,{candidate.position.x,candidate.position.y,candidate.position.z+1},
                    {follower.position.x,follower.position.y,follower.position.z+1}) < .99f) { squad=false; break; }
            for(size_t other=0;other<pedestrians.size();++other)
                if(other!=slot&&runtime.pedestrians[other].renderAlpha>0&&
                    distance(follower.position,pedestrians[other].position)<1.0f) {squad=false;break;}
            if (distance(follower.position, player) < 2.0f) squad=false;
            for (size_t previous=0;previous<role&&squad;++previous)
                if (distance(follower.position,squadActors[previous].position)<1.0f) squad=false;
            for (const auto& entry:runtime.missionEnvironment->missionCharacters) {
                const auto& character=entry.second;
                if (character.visible&&!character.removeFromWorld&&character.vehicle<0&&
                    distance(follower.position,{character.x,character.y,character.z})<1.0f) squad=false;
            }
            for (size_t car=0;car<runtime.vehiclePositions.size()&&car<runtime.vehicles.size();++car) {
                if (!runtime.vehicles[car].visible) continue;
                if (distance(follower.position,runtime.vehiclePositions[car])<
                    runtime.vehicles[car].halfLength+0.4f) squad=false;
            }
            if (!squad) break;
            follower.groundOffset += follower.position.z-candidate.position.z;
            follower.routeSeed ^= uint32_t(role)*0x9E3779B9u;
            auto& member = squadPeds[role];
            member.patrol.spacingRandom = variation;
            const int kind=storylandPatrolFaction(spawned);
            const auto& gangModels=kind>=0&&kind<9?runtime.missionEnvironment->gangs[size_t(kind)].pedModels:
                runtime.extendedHaitianGang.pedModels;
            std::vector<size_t> choices;
            for(int32_t model:gangModels)
                for(size_t resident=0;resident<runtime.pedestrianModelStats.size();++resident)
                    if(model>0&&runtime.pedestrianModelStats[resident].valid&&
                        runtime.pedestrianModelStats[resident].modelId==uint32_t(model))choices.push_back(resident);
            auto present=storylandPresentPedestrianModels(runtime,pedestrians.size(),slot);
            for(size_t previous=0;previous<role;++previous)present.push_back(squadPeds[previous].stats.modelId);
            const auto occurrences=storylandResidentPedestrianOccurrences(runtime.pedestrianModelStats,present);
            const size_t selected=storylandSelectVariedPedestrianModel(choices,occurrences,random(),
                storylandAmbientPedestrianModelLimit(paths.vcs,kind));
            if(selected==SIZE_MAX) {squad=false;break;}
            member.model=selected;member.stats=runtime.pedestrianModelStats[selected];
            member.stats.pedType=spawned.stats.pedType;
        }
        if (squad) {
            const uint64_t group=storylandAllocatePatrolGroup(runtime);
            for(size_t role=0;role<3;++role) {
                auto& member=squadPeds[role];
                member.patrol.group=group;member.patrol.role=uint8_t(role);
                if(squadSlots[role]>=pedestrians.size())pedestrians.resize(squadSlots[role]+1);
                pedestrians[squadSlots[role]]=squadActors[role];
                runtime.pedestrians[squadSlots[role]]=std::move(member);
            }
        } else {
            if(slot==pedestrians.size())pedestrians.push_back(candidate);else pedestrians[slot]=candidate;
            runtime.pedestrians[slot]=std::move(spawned);
        }
        return;
    }
}

void storylandAdvancePlayTestClock(StorylandPlayTestRuntime& runtime, float hours) {
    storylandAdvancePlayTestClockSeconds(runtime,double(hours)*3600.0);
}

void storylandAdvancePlayTestClockSeconds(StorylandPlayTestRuntime& runtime, double seconds) {
    const double passed=runtime.clockProgress.advance(runtime.clockHour,seconds);
    if (passed > 0) {
        auto& days = runtime.statistics["DaysPassed"];
        if (std::isfinite(days) && days >= 0 && days <= UINT32_MAX && std::floor(days) == days) {
            // Both the ordinary clock (0x228954) and skipped-time helper
            // (0x24D610) increment the same wrapping unsigned word.
            days = std::fmod(days + passed, 4294967296.0);
        } else {
            days += passed;
        }
    }
}

void storylandAdvanceVehicleAlarm(StorylandPlayTestRuntime& runtime,
    StorylandRuntimeVehicle& vehicle, const StorylandNativeTrafficActor& actor, size_t slot,
    uint32_t milliseconds) {
    if (vehicle.alarmMilliseconds == UINT16_MAX && int32_t(slot) == runtime.transitionVehicle &&
        (runtime.vehicleAction == StorylandVehicleAction::Enter || runtime.vehicleAction == StorylandVehicleAction::Hijack) &&
        runtime.vehiclePhase.phase != StorylandVehiclePhase::Approach) {
        vehicle.alarmMilliseconds = 15000;
    }
    if (!vehicle.alarmMilliseconds || vehicle.alarmMilliseconds == UINT16_MAX) return;
    const uint16_t before = vehicle.alarmMilliseconds;
    vehicle.alarmMilliseconds = uint16_t(milliseconds >= before ? 0 : before - milliseconds);
    if (before == 15000 || before / 1000 != vehicle.alarmMilliseconds / 1000) {
        StorylandPlayTestSoundEvent event(StorylandPlayTestSound::VehicleAlarm);
        event.position = actor.position;
        event.positioned = true;
        event.vehicle = int(slot);
        runtime.soundEvents.push_back(event);
    }
    vehicle.headlightsOn = vehicle.health > 0 && (vehicle.alarmMilliseconds / 500) % 2 != 0;
}

static bool storylandVcsPlayerHelicopter(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle, size_t slot) {
    const auto& definition=vehicle.nativeDefinition;
    if(!definition.vcsModelLayout||definition.nativeType!=4||
        definition.domain!=StorylandVehicleDomain::Air||int32_t(slot)!=runtime.occupiedVehicle||
        runtime.playerVehicleSeat>=0||vehicle.heliCrashing)return false;
    if(runtime.missionEnvironment) {
        const auto& environment=*runtime.missionEnvironment;
        if(vehicle.scriptHandle>=0&&environment.remoteVehicle==vehicle.scriptHandle)return false;
        const auto found=environment.missionVehicles.find(vehicle.scriptHandle);
        if(found!=environment.missionVehicles.end())
            return found->second.scriptStatus!=3&&(found->second.scriptStatus==0||!vehicle.aiActive);
    }
    return !vehicle.aiActive;
}

static bool storylandAdvanceVcsPlayerHelicopter(StorylandPlayTestRuntime& runtime,
    StorylandRuntimeVehicle& vehicle, StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld& world, float seconds, std::string& error) {
    namespace H=StorylandVcsHelicopter;
    const auto& definition=vehicle.nativeDefinition;
    const auto fail=[&](const char* reason) {
        error="Player helicopter "+std::to_string(definition.modelId)+": "+reason;
        return false;
    };
    if(!runtime.missionEnvironment||!definition.hasNativeHandling||
        !definition.hasNativeFlyingHandling||!definition.collision)
        return fail("original handling, collision or mission input is unavailable");
    auto& environment=*runtime.missionEnvironment;
    const float nativeStep=environment.nativeScriptTimeStep;
    if(!std::isfinite(nativeStep)||nativeStep<0||!std::isfinite(seconds)||seconds<0)
        return fail("the elapsed time is invalid or less than zero");
    if(!std::isfinite(vehicle.rotorSpeed)||!std::isfinite(vehicle.rotorAngle)||
        !std::isfinite(vehicle.health))return fail("the rotor speed or vehicle health is invalid");
    if(nativeStep==0||vehicle.positionFrozen)return true;
    const float physicalSeconds=nativeStep/StorylandNativePhysicsRate;
    const auto matrix=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch),
        definition.previewRoot);
    if(!std::all_of(matrix.begin(),matrix.end(),[](float value){return std::isfinite(value);}))
        return fail("the vehicle position or rotation is invalid");
    const H::Frame frame{{matrix[0],matrix[1],matrix[2]},
        {matrix[4],matrix[5],matrix[6]},{matrix[8],matrix[9],matrix[10]}};
    const float angle=actor.yaw*radians,c=std::cos(angle),s=std::sin(angle);
    const auto angular=vehicleAngularVelocity(vehicle,actor.yaw);
    H::State state{{(c*vehicle.speed-s*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
        (s*vehicle.speed+c*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
        vehicleVerticalVelocity(vehicle)/StorylandNativePhysicsRate},
        {angular.x/StorylandNativePhysicsRate,angular.y/StorylandNativePhysicsRate,
            angular.z/StorylandNativePhysicsRate}};
    H::Pad pad;
    if(runtime.playerControl&&runtime.health>0) {
        pad.horizontal=int16_t(storylandVcsPadState(environment,2));
        pad.vertical=int16_t(storylandVcsPadState(environment,3));
        pad.accelerator=uint8_t(std::clamp(storylandVcsPadState(environment,22),0,255));
        pad.brake=uint8_t(std::clamp(storylandVcsPadState(environment,1),0,255));
        pad.lookLeft=storylandVcsPadState(environment,8)!=0;
        pad.lookRight=storylandVcsPadState(environment,9)!=0;
        pad.stabilise=storylandVcsPadState(environment,12)!=0;
    }
    const auto input=H::controls(pad,frame,state.velocity,definition.flyingHandling,vehicle.health);
    updateVehicleWheelContacts(vehicle,actor,world,0);
    const unsigned contactCount=unsigned(std::count(vehicle.wheelContacts.begin(),
        vehicle.wheelContacts.end(),true));
    const bool holdingGroundRotor=vehicle.grounded&&
        (definition.handlingFlags&0x80000u)!=0&&input.thrust<=0;
    const bool rotorDisabled=vehicle.health<=0||vehicle.wrecked||vehicle.water.engineFlooded;
    if(holdingGroundRotor)vehicle.rotorSpeed=.15f;
    else if(!rotorDisabled)vehicle.rotorSpeed=H::occupiedRotor(vehicle.rotorSpeed);
    vehicle.rotorAngle=std::fmod(vehicle.rotorAngle+vehicle.rotorSpeed*nativeStep,
        6.283185307179586f);
    bool missionCreated=false;
    const auto scripted=environment.missionVehicles.find(vehicle.scriptHandle);
    if(scripted!=environment.missionVehicles.end())missionCreated=scripted->second.persistent;
    const bool powered=H::flightEnabled(vehicle.rotorSpeed,contactCount,input.thrust,state.velocity,
        rotorDisabled,holdingGroundRotor);
    if(!H::flyingForces(definition.flyingHandling,frame,
            definition.centerOfMass,vehicle.mass,
            definition.turnMass*vehicle.turnMassMultiplier*(vehicle.heavy?5.0f:1.0f),
            {runtime.windVelocity.x,runtime.windVelocity.y,runtime.windVelocity.z},
            missionCreated,matrix[14],input,powered?nativeStep:0,state))
        return fail("the flight controls or calculated forces are invalid (mode 6)");

    const auto previous=actor;
    const float previousSpeed=vehicle.speed;
    vehicle.speed=(c*state.velocity[0]+s*state.velocity[1])*StorylandNativePhysicsRate;
    vehicle.lateralSpeed=(c*state.velocity[1]-s*state.velocity[0])*StorylandNativePhysicsRate;
    vehicle.verticalSpeed=state.velocity[2]*StorylandNativePhysicsRate;
    for(size_t axis=0;axis<3;++axis)
        vehicle.angularVelocity[axis]=state.angularVelocity[axis]*StorylandNativePhysicsRate;
    // These fields represent the same world angular velocity on other host
    // vehicle paths. Transfer their contribution once, without applying it twice.
    vehicle.springRollVelocity=0;vehicle.springPitchVelocity=0;vehicle.yawVelocity=0;
    vehicle.grounded=false;
    storylandStepVehicleScriptPhysics(vehicle,actor,physicalSeconds);
    actor.position.x+=state.velocity[0]*nativeStep;
    actor.position.y+=state.velocity[1]*nativeStep;
    if(!applyVehicleWater(vehicle,actor.position,world,physicalSeconds,runtime.gravity,false,actor.yaw)) {
        vehicle.verticalSpeed-=runtime.gravity*physicalSeconds;
        actor.position.z+=vehicle.verticalSpeed*physicalSeconds;
    }
    if(vehicle.collisionEnabled) {
        const auto movement=storylandMoveNativeBody(world,previous.position,actor.position,
            vehicleBody(vehicle,actor.yaw));
        resolveVehicleBodyMovement(vehicle,actor,previous.position,movement,physicalSeconds);
        if(movement.contact.valid&&movement.contact.normal.z>.35f&&vehicle.verticalSpeed<=0) {
            vehicle.suspensionVelocity=vehicle.verticalSpeed;
            vehicle.verticalSpeed=0;
            vehicle.grounded=true;
        }
    }
    vehicle.throttle=input.thrust;
    vehicle.longitudinalAcceleration=(vehicle.speed-previousSpeed)/physicalSeconds;
    updateVehicleWheelContacts(vehicle,actor,world,0);
    return true;
}

#include "src/re/reVCS/vehicles/HovercraftRuntime.inl"

bool storylandAdvanceVehicleFlight(StorylandPlayTestRuntime& runtime,
    StorylandRuntimeVehicle& vehicle, StorylandNativeTrafficActor& actor,
    const StorylandNativeWorld* world, float seconds) {
    const auto& definition = vehicle.nativeDefinition;
    if (definition.domain != StorylandVehicleDomain::Air || !definition.hasNativeFlyingHandling) return false;
    const bool helicopter = definition.vcsModelLayout ? definition.nativeType == 4 :
        definition.appearanceClass() == 3;
    const auto& profile = definition.flyingHandling;
    const bool policeHelicopter = definition.vcsModelLayout && definition.nativeType == 4 &&
        definition.modelId == 261 && vehicle.scriptHandle == StorylandVcsPoliceHelicopterHandle &&
        (vehicle.aiMission == 27 || vehicle.aiMission == 30);
    const bool navigating = vehicle.aiActive && (vehicle.aiMission == 20 || vehicle.aiMission == 22 ||
        (policeHelicopter && (vehicle.aiMission == 27 || vehicle.aiMission == 30)));
    StorylandMissionEnvironment::VehicleScriptState policeTask;
    const StorylandMissionEnvironment::VehicleScriptState* flightTask = nullptr;
    if (navigating && runtime.missionEnvironment) {
        if (vehicle.ambientHelicopter && vehicle.scriptHandle==StorylandVcsAmbientHelicopterHandle) {
            policeTask.targetX=vehicle.ambientHelicopterTarget[0];
            policeTask.targetY=vehicle.ambientHelicopterTarget[1];
            policeTask.targetZ=vehicle.ambientHelicopterTarget[2];
            policeTask.cruiseSpeed=24.0f;
            flightTask=&policeTask;
        } else if (policeHelicopter) {
            auto target = StorylandNativePoint{runtime.playerPosition.x, runtime.playerPosition.y,
                runtime.playerPosition.z + 50};
            if (vehicle.aiMission == 30) {
                float dx = actor.position.x - runtime.playerPosition.x;
                float dy = actor.position.y - runtime.playerPosition.y;
                const float length = std::hypot(dx, dy);
                if (length > .001f) {dx /= length; dy /= length;} else {dx = 1; dy = 0;}
                target = {actor.position.x + dx * 250, actor.position.y + dy * 250, actor.position.z + 100};
            }
            policeTask.targetX = target.x; policeTask.targetY = target.y; policeTask.targetZ = target.z;
            policeTask.cruiseSpeed = 25.0f;
            flightTask = &policeTask;
        } else {
            const auto found = runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
            if (found != runtime.missionEnvironment->missionVehicles.end()) flightTask = &found->second;
        }
    }
    const bool nativeScriptedHelicopter = [&]() {
        if (!helicopter || !definition.vcsModelLayout || !navigating || vehicle.heliCrashing ||
            vehicle.health <= 0 || !runtime.missionEnvironment ||
            runtime.missionEnvironment->remoteVehicle == vehicle.scriptHandle) return false;
        const auto& vehicles = runtime.missionEnvironment->missionVehicles;
        const auto found = vehicles.find(vehicle.scriptHandle);
        return found != vehicles.end() && found->second.scriptStatus == 3;
    }();
    const float rotorTarget = (navigating || vehicle.heliCrashing) && vehicle.health > 0 ? .22f : 0;
    if (nativeScriptedHelicopter)
        vehicle.rotorSpeed = StorylandVcsScriptedHelicopterRotor::advance(vehicle.rotorSpeed);
    else
        vehicle.rotorSpeed = approach(vehicle.rotorSpeed, rotorTarget, seconds * .11f);
    vehicle.rotorAngle = std::fmod(vehicle.rotorAngle + vehicle.rotorSpeed * StorylandVehicleStepsPerSecond * seconds,
        6.283185307179586f);
    if (vehicle.positionFrozen || vehicle.health <= 0) return false;
    if (nativeScriptedHelicopter && !StorylandVcsScriptedHelicopterRotor::flightReady(vehicle.rotorSpeed))
        return false;
    if (!navigating && !vehicle.heliCrashing &&
        (!helicopter || vehicle.rotorSpeed <= 0) && vehicle.verticalSpeed == 0) return false;
    const auto previous = actor;
    const auto targetOrigin=[&](const StorylandMissionEnvironment::VehicleScriptState& task,
        std::array<float,3>& origin) {
        // Original43A6A0 consumes the native entity origin. The remote input
        // producer retains its separate actor-space destination contract.
        const bool nativeDestination=definition.vcsModelLayout&&helicopter&&task.scriptStatus==3&&
            runtime.missionEnvironment&&runtime.missionEnvironment->remoteVehicle!=vehicle.scriptHandle;
        if(storylandVcsHelicopterTargetOrigin(definition,
            {actor.position.x,actor.position.y,actor.position.z},actor.yaw,vehicle.suspension,
            vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,nativeDestination,origin))return true;
        runtime.vehiclePhysicsError="The helicopter needs a valid position and rotation before a destination can be set.";
        return false;
    };
    float desiredRoll = 0;
    float desiredPitch = 0;
    if (vehicle.heliCrashing) {
        vehicle.verticalSpeed -= runtime.gravity * seconds;
        vehicle.yawVelocity = approach(vehicle.yawVelocity, 90, seconds * 30);
        actor.yaw += vehicle.yawVelocity * seconds;
        desiredRoll = 35;
        desiredPitch = -25;
    } else if (navigating && runtime.missionEnvironment) {
        if (flightTask) {
            const auto& task = *flightTask;
            std::array<float,3> origin{};
            if(!targetOrigin(task,origin))return false;
            const float dx = task.targetX - origin[0];
            const float dy = task.targetY - origin[1];
            const float dz = task.targetZ - origin[2];
            const float horizontal = std::hypot(dx, dy);
            const float wantedSpeed = std::max(0.0f, task.cruiseSpeed);
            float targetSpeed = helicopter ? std::min(wantedSpeed, horizontal) : wantedSpeed;
            const float acceleration = std::max(.1f, profile[0] * 20 / vehicle.massMultiplier);
            float desiredYaw = horizontal > .1f ? std::atan2(dy, dx) / radians : actor.yaw;
            if (helicopter && vehicle.heliOrientation >= 0) desiredYaw = vehicle.heliOrientation / radians + 180;
            const float yawError = std::remainder(desiredYaw - actor.yaw, 360.0f);
            if (policeHelicopter && vehicle.aiMission == 27) {
                // Turn toward the target and brake before reaching it. Without
                // this, forward thrust carries the helicopter into a wide
                // orbit outside its gunner's horizontal range.
                const float alignment = std::max(0.0f, std::cos(yawError * radians));
                const float distanceToSlow = std::max(0.0f, horizontal - 5.0f);
                targetSpeed = std::min(targetSpeed, std::sqrt(2.0f * acceleration * distanceToSlow));
                targetSpeed *= alignment;
            }
            vehicle.speed = approach(vehicle.speed, targetSpeed, acceleration * seconds);
            const float turnRate = std::clamp(std::fabs(profile[2]) * 50000 / vehicle.turnMassMultiplier, 5.0f, 90.0f);
            const float turn = std::clamp(yawError, -turnRate * seconds, turnRate * seconds);
            actor.yaw += turn;
            vehicle.yawVelocity = turn / seconds;
            const float climbTarget = std::clamp(dz, -12.0f, 12.0f);
            const float lift = helicopter ? std::clamp(vehicle.rotorSpeed / .22f, 0.0f, 1.0f) :
                std::clamp(vehicle.speed / std::max(8.0f, wantedSpeed * .5f), 0.0f, 1.0f);
            vehicle.verticalSpeed = approach(vehicle.verticalSpeed, climbTarget,
                acceleration * lift * seconds);
            vehicle.verticalSpeed -= runtime.gravity * (1 - lift) * seconds;
            // Retail43ABEC uses .5 for stabilized helicopter attitude feedback
            // and3 otherwise. Native flight rows supply thrust/yaw and damping.
            const float attitude = vehicle.heliStabiliser ? .5f : 3.0f;
            desiredRoll = std::clamp(-vehicle.yawVelocity * (helicopter ? attitude * .15f : .6f), -35.0f, 35.0f);
            desiredPitch = helicopter ? -std::clamp(vehicle.speed * attitude * .35f, 0.0f, 25.0f) :
                std::atan2(vehicle.verticalSpeed, std::max(1.0f, vehicle.speed)) / radians;
            if (helicopter && horizontal < .1f) vehicle.speed = 0;
        }
    } else {
        vehicle.verticalSpeed -= runtime.gravity * seconds;
    }
    const float response = std::clamp(std::fabs(profile[5]) * 1000 / vehicle.turnMassMultiplier, .5f, 12.0f);
    const float damping = 1 - std::exp(-response * seconds);
    vehicle.bodyRoll += (desiredRoll - vehicle.bodyRoll) * damping;
    vehicle.bodyPitch += (desiredPitch - vehicle.bodyPitch) * damping;
    vehicle.angularVelocity[2] = vehicle.yawVelocity * radians;
    const float angle = actor.yaw * radians;
    if (helicopter && navigating && vehicle.heliOrientation >= 0 && runtime.missionEnvironment) {
        if (flightTask) {
            std::array<float,3> origin{};
            if(!targetOrigin(*flightTask,origin))return false;
            const float dx = flightTask->targetX - origin[0];
            const float dy = flightTask->targetY - origin[1];
            const float length = std::hypot(dx, dy);
            if (length > .001f) {
                const float travel = std::min(length, vehicle.speed * seconds);
                actor.position.x += dx / length * travel;
                actor.position.y += dy / length * travel;
            }
        }
    } else {
        actor.position.x += std::cos(angle) * vehicle.speed * seconds;
        actor.position.y += std::sin(angle) * vehicle.speed * seconds;
    }
    actor.position.z += vehicle.verticalSpeed * seconds;
    vehicle.grounded = false;
    vehicle.roadRoll = 0;
    vehicle.roadPitch = 0;
    if (world && vehicle.collisionEnabled) {
        const float fraction = storylandTraceNativeSegment(*world, previous.position, actor.position);
        const auto movement = storylandMoveNativeBody(*world, previous.position, actor.position,
            vehicleBody(vehicle, actor.yaw));
        if (fraction < 1 || !movement.clear || movement.blocked) {
            actor.position = {previous.position.x + (actor.position.x - previous.position.x) * fraction,
                previous.position.y + (actor.position.y - previous.position.y) * fraction,
                previous.position.z + (actor.position.z - previous.position.z) * fraction};
            if (movement.clear) actor.position = movement.position;
            else actor.position = previous.position;
            vehicle.bodyContact = true;
            vehicle.pendingBodyImpact = true;
            vehicle.speed = 0;
            vehicle.verticalSpeed = 0;
            vehicle.grounded = true;
            return vehicle.heliCrashing;
        }
    }
    return false;
}

void storylandUpdateScriptVehicleSystems(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& cars,float seconds) {
    if(!runtime.missionEnvironment||seconds<=0||!std::isfinite(seconds))return;
    auto& world=*runtime.missionEnvironment;
    const bool bombDown=world.padState[17]!=0;
    const bool bombPressed=bombDown&&!runtime.vehicleBombButtonWasDown;
    runtime.vehicleBombButtonWasDown=bombDown;
    if(runtime.crime.vcs)storylandAdvanceForklift(runtime,cars,seconds);
    std::vector<int32_t> detonate;
    for(auto& entry:world.missionVehicles) {
        auto& car=entry.second;
        if(car.deleted||car.wrecked)continue;
        if(storylandAdvanceVehicleBomb(world,entry.first,car,bombPressed))
            detonate.push_back(entry.first);
        const int slot=car.spawnedSlot;
        if(slot<0||size_t(slot)>=runtime.vehicles.size()||size_t(slot)>=cars.size())continue;
        auto& live=runtime.vehicles[size_t(slot)];
        if(live.scriptHandle!=entry.first)continue;
        if(car.contactExplosion&&live.pendingContactSlot>=0&&size_t(live.pendingContactSlot)<runtime.vehicles.size()&&
            size_t(live.pendingContactSlot)<cars.size()) {
            auto& target=runtime.vehicles[size_t(live.pendingContactSlot)];
            if(target.scriptHandle<0&&world.acquireAmbientVehicle) {
                const auto& point=cars[size_t(live.pendingContactSlot)].position;
                world.acquireAmbientVehicle({point.x-.1f,point.y-.1f,point.x+.1f,point.y+.1f},int32_t(target.nativeDefinition.modelId));
            }
            if(target.scriptHandle>=0)detonate.push_back(target.scriptHandle);
        }
        const bool remoteButton=bombPressed&&(!runtime.crime.vcs||world.control);
        const bool remoteContactModel=!runtime.crime.vcs||
            int16_t(uint16_t(live.nativeDefinition.modelId))==-943;
        if(world.remoteVehicle==entry.first&&
            ((world.remoteDetonationEnabled&&remoteButton)||
             (world.remoteContactDetonation&&remoteContactModel&&live.pendingBodyImpact)))
            detonate.push_back(entry.first);
    }
    for(auto& car:runtime.vehicles) {car.pendingContactSlot=-1;car.pendingBodyImpact=false;}
    std::sort(detonate.begin(),detonate.end());detonate.erase(std::unique(detonate.begin(),detonate.end()),detonate.end());
    for(int32_t handle:detonate) {std::string error;storylandExplodeScriptVehicle(world,handle,error,runtime.crime.vcs);}
    std::vector<int32_t> remoteBombServices;
    for(const auto& garage:world.garages)
        if(garage.type==4&&garage.serviceUntil&&garage.serviceVehicle>=0)
            remoteBombServices.push_back(garage.serviceVehicle);
    std::string garageError;
    if(!storylandAdvanceGarages(world,seconds,runtime.crime.vcs,&garageError)) {
        runtime.vehiclePhysicsError=std::move(garageError);
        return;
    }
    const int32_t detonatorId=runtime.crime.vcs?36:34;
    for(int32_t handle:remoteBombServices) {
        const auto car=world.missionVehicles.find(handle);
        if(car==world.missionVehicles.end()||car->second.bombType!=3)continue;
        const auto detonator=std::find_if(runtime.weapons.begin(),runtime.weapons.end(),
            [&](const auto& weapon){return weapon.nativeId==detonatorId && weapon.fireType!=4;});
        if(detonator==runtime.weapons.end())continue;
        const size_t index=size_t(detonator-runtime.weapons.begin());
        if(storylandGiveWeapon(runtime,index,1,true)) {
            auto& weapon=world.playerWeapons[detonatorId];weapon.slot=detonator->slot;weapon.model=detonator->modelId;
            weapon.owned=true;weapon.ammunition=runtime.inventory[index].ammunition;world.currentWeapon=detonatorId;
        }
    }
    runtime.money=world.money;runtime.wanted=world.wanted;runtime.crime.synchronize(world.wanted);
    storylandAdvanceVehicleRopes(world,seconds,runtime.crime.vcs);
    // Services run after the normal SCM-to-actor publication in the frame.
    // Publish their repairs now so the next capture cannot restore old damage.
    for(auto& entry:world.missionVehicles) {
        auto& scripted=entry.second;const int slot=scripted.spawnedSlot;
        if(slot<0||size_t(slot)>=runtime.vehicles.size()||size_t(slot)>=cars.size())continue;
        auto& vehicle=runtime.vehicles[size_t(slot)];auto& actor=cars[size_t(slot)];
        if(vehicle.scriptHandle!=entry.first)continue;
        storylandApplyMissionVehicleOverrides(vehicle,actor,world,entry.first);
        if(scripted.healthChangedByScript)vehicle.health=scripted.health;
        if(scripted.primaryColor>=0)vehicle.primaryColor=scripted.primaryColor;
        if(scripted.secondaryColor>=0)vehicle.secondaryColor=scripted.secondaryColor;
        if(scripted.extinguishRequested) {
            vehicle.burning=false;vehicle.engineFireSpent=true;
            for(auto& effect:runtime.effects)
                if(effect.vehicle==slot&&effect.kind==StorylandParticleKind::Flame)effect.remaining=0;
        }
        if(scripted.deleted) {vehicle.visible=false;vehicle.collisionEnabled=false;vehicle.health=0;}
        if(scripted.movedByScript) {
            actor.position={scripted.x,scripted.y,scripted.z};
            vehicle.nativeVerticalDrift=0;
            vehicle.pedestrianSweep={};
            vehicle.wheelContactHistoryValid={};
            vehicle.wheelContactTimers={};
            vehicle.contactsValid=false;
        }
    }
}

static void advanceMissionCharacterGravity(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,float seconds) {
    if(!runtime.missionEnvironment)return;
    auto& environment=*runtime.missionEnvironment;
    for(auto& entry:environment.missionCharacters) {
        auto& character=entry.second;
        auto& state=runtime.missionCombat[entry.first];
        if(character.psychicControlled||state.psychicControlled||state.ragdoll.active||
            (state.ragdoll.requested&&!state.ragdoll.failed))continue;
        const auto task=environment.characterVehicleTasks.find(entry.first);
        const bool vehicleAnimation=task!=environment.characterVehicleTasks.end()&&task->second.animating;
        const bool vehicleFall=environment.vcsPedFalls.count(entry.first)!=0;
        const bool falling=vehicleFall||state.bulletReaction.knockdown;
        const bool diving=character.behavior.diveDeadline&&character.animationId==146;
        if(world.paths.vcs&&character.alive&&character.health>0&&!character.networkControlled&&!character.removeFromWorld&&
            !vehicleAnimation&&!falling&&!diving)
            storylandAdvanceVcsFootstepMarkCounter(character.vcsFootstepMarks);
        if(vehicleFall)continue;
        if(state.bulletReaction.knockdown) {
            const bool owned=state.bulletReaction.dying?
                (!character.removeFromWorld&&character.vehicle<0&&!character.attached&&
                    !character.positionFrozen&&!character.networkControlled&&!environment.cutscene.playing):
                storylandMissionBulletReactionAllowed(runtime,entry.first);
            if(!owned)state.bulletReaction={};
            else {
                StorylandNativePoint position{character.x,character.y,character.z};
                if(storylandAdvanceBulletKnockdown(runtime,world,state.bulletReaction,position,
                    character.heading+90,seconds,INT32_MAX,&state.water)) {
                    character.x=position.x;character.y=position.y;character.z=position.z;
                    character.movementSpeed=0;
                    state.verticalSpeed=state.bulletReaction.fall.velocity[2];
                    state.grounded=state.bulletReaction.fall.grounded;
                    state.gravityPosition=position;state.gravityPositionValid=true;
                    state.fall={};state.landingTime=0;
                    state.airborneTime=state.grounded||state.water.active?0:state.airborneTime+seconds;
                    continue;
                }
            }
        }
        if(!world.paths.vcs)continue;
        const bool scriptedAnimation=character.animationId>=0||
            environment.scriptedCharacterAnimations.count(entry.first)>0;
        // Attachments, root-motion animations and frozen actors own their
        // transforms. Free characters use the same feet/body convention and
        // swept collision as the player; a dismount is not an instant Z snap.
        float waterHeight=0;
        const bool swimming=deepCharacterWater(world,{character.x,character.y,character.z},waterHeight);
        if(swimming&&!state.water.active)state.water.verticalSpeed=state.verticalSpeed;
        if(!character.alive||character.health<=0||character.removeFromWorld||
            character.vehicle>=0||character.attached||character.positionFrozen||
            !character.loadCollision||!character.collisionEnabled||vehicleAnimation||scriptedAnimation||environment.cutscene.playing||
            swimming) {
            state.verticalSpeed=0;state.grounded=false;state.gravityPositionValid=false;
            state.airborneTime=state.landingTime=0;
            state.fall={};
            continue;
        }
        if(state.fall.landingAnimationId>=0) {
            auto& fall=state.fall;
            fall.landingAnimationTime=std::min(fall.landingAnimationDuration,
                fall.landingAnimationTime+seconds);
            state.landingTime=std::max(0.0f,fall.landingAnimationDuration-fall.landingAnimationTime);
            if(state.landingTime<=0)fall={};
        }
        const StorylandNativePoint before{character.x,character.y,character.z};
        if(!state.gravityPositionValid||std::fabs(before.z-state.gravityPosition.z)>.25f)
            state.verticalSpeed=0;
        const auto vertical=storylandPedVerticalStep(state.verticalSpeed,runtime.gravity,seconds);
        const float velocity=vertical.velocity;
        StorylandNativePoint desired=before;desired.z+=vertical.displacement;
        const StorylandNativePoint top{before.x,before.y,before.z+.08f};
        const StorylandNativePoint bottom{before.x,before.y,std::min(before.z-3.0f,desired.z-.15f)};
        uint8_t material=0;
        const float fraction=storylandTraceNativeGround(world,top,bottom,material);
        bool hasFloor=fraction<1;
        float floor=top.z+(bottom.z-top.z)*fraction;
        for(const auto& car:runtime.movementCars) {
            if(!car.collisionEnabled)continue;
            const float roof=car.position.z+car.height;
            if(before.z<roof-.15f||roof<bottom.z||roof>top.z)continue;
            const float c=std::cos(car.yaw*radians),s=std::sin(car.yaw*radians);
            const float dx=before.x-car.position.x,dy=before.y-car.position.y;
            if(std::fabs(dx*c+dy*s)>car.halfLength||std::fabs(-dx*s+dy*c)>car.halfWidth)continue;
            if(!hasFloor||roof>floor) {floor=roof;hasFloor=true;}
        }
        const bool landing=hasFloor&&velocity<=0&&(desired.z<=floor+.005f||
            storylandPedSupportContinuity(state.grounded,false,state.verticalSpeed,before.z,floor));
        if(!landing||state.airborneTime>0) {
            auto& fall=state.fall;
            if(!fall.active)storylandBeginVcsFall(fall,false);
            const auto& previous=state.gravityPositionValid?state.gravityPosition:before;
            storylandAdvanceVcsFall(fall,std::hypot(before.x-previous.x,before.y-previous.y,
                vertical.displacement),velocity<0,hasFloor,seconds);
            float originOffset=1.04f;
            if(environment.characterOriginOffset) {
                float decoded=0;
                if(environment.characterOriginOffset(entry.first,decoded)&&std::isfinite(decoded))
                    originOffset=decoded;
            }
            const bool nearFloor=hasFloor&&velocity<=0&&before.z+originOffset-floor<1.3f;
            if(fall.landingAnimationId<0&&(nearFloor||landing)) {
                fall.landingAnimationId=storylandVcsFallLandingAnimation(fall,0,false);
                const float duration=environment.animationDuration?
                    environment.animationDuration(fall.landingAnimationId,0):
                    runtime.reactionBindings.duration?runtime.reactionBindings.duration(fall.landingAnimationId,0):0;
                fall.landingAnimationDuration=std::isfinite(duration)?std::max(0.0f,duration):0;
                fall.landingAnimationTime=0;
                state.landingTime=fall.landingAnimationDuration;
                if(fall.landingAnimationId!=139)
                    storylandQueuePedLandingSound(runtime,int(runtime.pedestrians.size())+entry.first,
                        {before.x,before.y,floor},material);
            }
        }
        if(landing)desired.z=floor;
        const auto move=storylandMoveNativeBody(world,before,desired,storylandNativeCharacterBody());
        character.z=move.position.z;
        state.grounded=landing&&std::fabs(character.z-floor)<.05f;
        if(state.grounded) {
            if(state.airborneTime>0) {
                storylandConsumeVcsFootstepMarks(character.vcsFootstepMarks,40);
            }
            state.airborneTime=0;
        } else state.airborneTime+=seconds;
        state.verticalSpeed=state.grounded?0:velocity;
        if(move.blocked&&desired.z>before.z)state.verticalSpeed=std::min(0.0f,state.verticalSpeed);
        state.gravityPosition={character.x,character.y,character.z};state.gravityPositionValid=true;
    }
}

void storylandUpdateVehicleWheelContactPose(StorylandRuntimeVehicle& vehicle,
    const StorylandNativeTrafficActor& actor) {
    const auto& definition=vehicle.nativeDefinition;
    const auto& wheels=definition.physicalWheels();
    if(!vehicle.grounded||!vehicle.contactsValid||vehicle.positionFrozen||vehicle.coopControlled||
        actor.water||vehicle.craneCarried||
        !definition.hasNativeSuspension||wheels.size()!=4)return;
    const auto physicalPose=storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,
        definition.previewMinimumZ,vehicle.suspension,
        vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch);
    const auto pose=storylandVehicleRenderFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,
        definition.previewMinimumZ,vehicle.suspension,
        vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,false,nullptr,vehicle.bikeVisualLean);
    if(pose[10]<.35f)return;
    for(size_t index=0;index<definition.wheels.size()&&index<4;++index) {
        const size_t physical=definition.twoWheels()?
            StorylandVcsVehicleContactTimers::bikeSelectedContactLine(vehicle.wheelLineFractions,index):index;
        if(!vehicle.wheelContacts[physical])continue;
        const auto& contactPoint=vehicle.wheelContactPoints[physical];
        const auto& contactNormal=vehicle.wheelContactNormals[physical];
        const auto& wheel=definition.wheels[index];
        const size_t tyre=storylandVehicleTyreIndex(definition.twoWheels(),wheel.front,
            wheel.previewPivot[0]<definition.previewRoot[12]);
        if(vehicle.tyreStatus[tyre]==StorylandVehicleTyres::Missing)continue;
        const float steer=StorylandVcsRetailQuirks::wheelSteerDegrees(definition.vcsModelLayout,
            definition.handlingFlags,wheel.front,vehicle.steeringAngle,vehicle.handbrake)+
            StorylandVehicleTyres::steeringWobble(definition.twoWheels(),wheel.front,
                vehicle.tyreStatus[tyre],wheel.front?vehicle.wheelRotation:vehicle.rearWheelRotation);
        vehicle.wheelPositions[index]=storylandWheelPlaneCorrection(wheel,wheels[physical].radius,
            vehicle.wheelPositions[index],pose,
            {contactPoint.x,contactPoint.y,contactPoint.z},
            {contactNormal.x,contactNormal.y,contactNormal.z},
            wheel.front?vehicle.wheelRotation:vehicle.rearWheelRotation,steer,
            vehicle.tyreStatus[tyre]!=0,&physicalPose,&wheels[physical]);
    }
}

bool storylandPlaceVcsTrafficVehicle(StorylandRuntimeVehicle& vehicle,
    StorylandNativeTrafficActor& actor,const StorylandNativeWorld& world) {
    const auto& definition=vehicle.nativeDefinition;
    if(!world.paths.vcs||!definition.vcsModelLayout||actor.water||
        definition.domain!=StorylandVehicleDomain::Road||!definition.collision||
        !std::isfinite(actor.position.x)||!std::isfinite(actor.position.y)||
        !std::isfinite(actor.position.z)||!std::isfinite(actor.yaw))return false;
    const auto start=StorylandVcsTrafficSupport::queryStart(actor.position);
    const auto query=[&](float endZ) {
        StorylandVcsTrafficSupport::Hit hit;
        const StorylandNativePoint end{start.x,start.y,endZ};
        const float fraction=storylandTraceNativeTrafficSurface(world,start,end,hit.surface,hit.normal);
        hit.found=fraction>=0&&fraction<1;
        hit.point={start.x,start.y,start.z+(end.z-start.z)*fraction};
        return hit;
    };
    const float yaw=(actor.yaw-90)*radians;
    const auto upward=query(1000);
    const auto downward=query(-1000);
    float collisionMinimum=definition.collision->minimum.z;
    if(definition.hasNativeSuspension&&!definition.physicalWheels().empty())
        collisionMinimum=std::min(collisionMinimum,definition.physicalWheels().front().lowerZ);
    const auto placement=StorylandVcsTrafficSupport::resolve(actor.position,upward,downward,
        {std::cos(yaw),std::sin(yaw),0},collisionMinimum);
    if(!placement.valid)return false;

    // The free-body solver stores a rigid pose. Preserve the selected surface
    // and native origin height while making its up axis orthogonal to right.
    auto frame=placement.matrix;
    const auto up=VehicleContact::unit({frame[8],frame[9],frame[10]});
    const StorylandNativePoint nativeRight{frame[0],frame[1],frame[2]};
    const auto right=VehicleContact::unit(VehicleContact::subtract(nativeRight,
        VehicleContact::scale(up,VehicleContact::dot(nativeRight,up))));
    if(VehicleContact::dot(up,up)<.5f||VehicleContact::dot(right,right)<.5f)return false;
    const auto forward=VehicleContact::cross(up,right);
    frame[0]=right.x;frame[1]=right.y;frame[2]=right.z;
    frame[4]=forward.x;frame[5]=forward.y;frame[6]=forward.z;
    frame[8]=up.x;frame[9]=up.y;frame[10]=up.z;
    StorylandVehiclePose pose;
    if(!storylandVehiclePoseFromNativeFrame(definition,frame,vehicle.suspension,pose))return false;
    actor.groundOffset+=pose.position[2]-actor.position.z;
    actor.position={pose.position[0],pose.position[1],pose.position[2]};
    actor.yaw=pose.heading;
    vehicle.bodyPitch=pose.pitch;vehicle.bodyRoll=pose.roll;
    vehicle.roadPitch=0;vehicle.roadRoll=0;
    vehicle.grounded=true;vehicle.verticalSpeed=0;vehicle.suspensionVelocity=0;
    vehicle.nativeVerticalDrift=0;
    vehicle.contactsValid=false;vehicle.suspensionAnchorValid=false;
    vehicle.vcsTrafficRail={placement.upward,0,0};
    return true;
}

bool storylandUpdateVcsTrafficSurface(StorylandRuntimeVehicle& vehicle,
    StorylandNativeTrafficActor& actor,const StorylandNativeWorld& world,uint32_t frameNumber) {
    auto& rail=vehicle.vcsTrafficRail;
    if(!rail.active)return false;
    const auto& definition=vehicle.nativeDefinition;
    if(!world.paths.vcs||!definition.vcsModelLayout||actor.water||!vehicle.hasDriver||
        vehicle.parked||vehicle.health<=0||vehicle.scriptHandle>=0||vehicle.generator>=0||
        vehicle.savedGarage>=0||vehicle.serviceAutopilot||vehicle.coopControlled||
        vehicle.craneCarried||vehicle.policePursuing||vehicle.aiActive||
        vehicle.pendingContactSlot>=0||vehicle.bodyContact) {
        rail.active=false;return false;
    }
    const auto nativeFrame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch),
        definition.previewRoot);
    const StorylandNativePoint origin{nativeFrame[12],nativeFrame[13],nativeFrame[14]};
    if(StorylandVcsTrafficSupport::groundCheckDue(uint16_t(actor.routeSeed),frameNumber)&&
        storylandTraceNativeMapGround(world,origin,{origin.x,origin.y,-2})>=1) {
        rail.active=false;return false;
    }
    const StorylandNativePoint forward{nativeFrame[4],nativeFrame[5],nativeFrame[6]};
    const StorylandNativePoint target{origin.x+1.5f*forward.x,origin.y+1.5f*forward.y,origin.z};
    const auto footprint=StorylandVcsTrafficSupport::railFootprint(origin,forward,target);
    if(!footprint.valid) {rail.active=false;return false;}
    const auto query=[&](const StorylandNativePoint& point,bool retry) {
        StorylandVcsTrafficSupport::Hit hit;
        const auto ray=StorylandVcsTrafficSupport::railRay(point,origin.z,retry);
        const float fraction=storylandTraceNativeBuildings(world,ray.start,ray.end);
        hit.found=fraction>=0&&fraction<1;
        hit.point={point.x,point.y,ray.start.z+(ray.end.z-ray.start.z)*fraction};
        return hit;
    };
    const auto height=[&](const StorylandNativePoint& point,float previous) {
        const auto first=query(point,false);
        const auto retry=first.found?StorylandVcsTrafficSupport::Hit{}:query(point,true);
        return StorylandVcsTrafficSupport::railHeight(first,retry,previous);
    };
    rail.frontHeight=height(footprint.front,rail.frontHeight);
    rail.rearHeight=height(footprint.rear,rail.rearHeight);
    const float rideHeight=definition.hasNativeSuspension?definition.nativeRideHeight:
        definition.collision?-definition.collision->minimum.z:0;
    const auto supported=StorylandVcsTrafficSupport::railMatrix(footprint,
        rail.frontHeight,rail.rearHeight,rideHeight);
    StorylandVehiclePose pose;
    if(!storylandVehiclePoseFromNativeFrame(definition,supported,0,pose)) {
        rail.active=false;return false;
    }
    // Only an upward-selected ambient spawn enters this compatibility path.
    // Its ordinary horizontal route solver remains responsible for road position.
    actor.groundOffset+=pose.position[2]-actor.position.z;
    actor.position.z=pose.position[2];
    vehicle.suspension=0;vehicle.suspensionVelocity=0;vehicle.verticalSpeed=0;
    vehicle.nativeVerticalDrift=0;
    vehicle.bodyPitch=pose.pitch;vehicle.bodyRoll=pose.roll;
    vehicle.roadPitch=0;vehicle.roadRoll=0;
    vehicle.springPitchVelocity=0;vehicle.springRollVelocity=0;
    vehicle.grounded=true;vehicle.contactsValid=false;vehicle.suspensionAnchorValid=false;
    return true;
}

bool storylandPlaceParkedRoadVehicle(StorylandRuntimeVehicle& vehicle,
    StorylandNativeTrafficActor& actor,const StorylandNativeWorld& world) {
    if(!std::isfinite(actor.position.x)||!std::isfinite(actor.position.y)||
        !std::isfinite(actor.position.z)||!std::isfinite(actor.yaw))return false;
    const StorylandNativePoint top{actor.position.x,actor.position.y,actor.position.z+1.25f};
    const StorylandNativePoint bottom{top.x,top.y,actor.position.z-2.0f};
    uint8_t surface=0;
    const float hit=storylandTraceNativeGround(world,top,bottom,surface);
    if(!(hit>=0&&hit<1))return false;
    auto candidate=actor;
    candidate.position.z=top.z+(bottom.z-top.z)*hit;
    auto body=supportedVehicleBody(world,vehicle,candidate,true);
    if(vehicle.nativeDefinition.hasNativeSuspension &&
       !vehicle.nativeDefinition.wheels.empty()) {
        const auto support=storylandMeasureWheelGround(vehicle.nativeDefinition,
            {candidate.position.x,candidate.position.y,candidate.position.z},candidate.yaw,
            vehicle.suspension,vehicle.bodyRoll+body.roll,vehicle.bodyPitch+body.pitch,
            vehicle.wheelPositions,
            [&](float x,float y,float centerZ,float radius,float& height,std::array<float,3>& planeNormal) {
                const StorylandNativePoint from{x,y,centerZ+radius+.65f};
                const StorylandNativePoint to{x,y,centerZ-radius-1.65f};
                uint8_t surface=0;StorylandNativePoint normal{};
                const float fraction=storylandTraceNativeGround(world,from,to,surface,&normal);
                if(!(fraction>=0.0f&&fraction<1.0f))return false;
                height=from.z+(to.z-from.z)*fraction;
                planeNormal={normal.x,normal.y,normal.z};
                return true;
            },vehicle.wheelRotation,vehicle.rearWheelRotation,vehicle.steeringAngle,
            vehicle.tyreStatus,vehicle.handbrake,vehicle.bikeVisualLean);
        if(support.valid && std::fabs(support.targetPositionZ-candidate.position.z)<0.65f) {
            candidate.position.z=support.targetPositionZ;
            body=supportedVehicleBody(world,vehicle,candidate,true);
        }
    }
    if(!storylandNativeBodyClear(world,candidate.position,body))return false;
    actor=candidate;
    vehicle.roadPitch=body.pitch;vehicle.roadRoll=-body.roll;
    vehicle.grounded=true;vehicle.verticalSpeed=0;
    vehicle.nativeVerticalDrift=0;
    vehicle.suspensionAnchorValid=false;
    return true;
}

static bool storylandFallenRecoveryDestination(StorylandPlayTestRuntime& runtime,
    const StorylandNativePaths& paths,const StorylandNativeWorld& world,
    const StorylandNativePoint& from,bool vehicle,const StorylandNativeBody& body,
    StorylandNativePoint& destination,uint32_t& node,bool settleOnGround=false) {
    const auto* environment=runtime.missionEnvironment;
    const auto* marked=environment&&paths.vcs?&environment->pathSearchMarkedNodes[vehicle?0:1]:nullptr;
    const float lift=vehicle?3.0f:2.0f;
    const auto supported=[&](const StorylandNativePoint& top,const StorylandNativePoint& bottom,
        StorylandNativePoint& target) {
        if(environment) {
            const std::array<float,3> point{top.x,top.y,top.z};
            std::string error;
            if(environment->requestCollision&&!environment->requestCollision(point,error))return false;
            if(environment->loadSceneCollision&&!environment->loadSceneCollision(point,error))return false;
        }
        const float fraction=storylandTraceNativeMapGround(world,top,bottom);
        if(!std::isfinite(fraction)||fraction<0||fraction>=1)return false;
        const float ground=top.z+(bottom.z-top.z)*fraction;
        float water=0;
        if(storylandNativeWaterHeight(world,top.x,top.y,water)&&water>ground+.05f)return false;
        target={top.x,top.y,ground+(settleOnGround?0.0f:lift)};
        if(storylandNativeBodyClear(world,target,body))return true;
        target.z=ground;
        return storylandNativeBodyClear(world,target,body);
    };
    std::set<uint32_t> rejected;
    for(unsigned attempt=0;attempt<8;++attempt) {
        node=storylandFindNativeFallenNode(paths,from,vehicle,marked,&rejected);
        if(node>=paths.nodes.size())break;
        const auto& position=paths.nodes[node].position;
        if(supported({position.x,position.y,position.z+lift},
            {position.x,position.y,position.z-6.0f},destination))return true;
        rejected.insert(node);
    }
    node=UINT32_MAX;
    if(!std::isfinite(from.x)||!std::isfinite(from.y))return false;
    // A partial map may have collision but no pedestrian path at this location.
    return supported({from.x,from.y,1000.0f},{from.x,from.y,paths.vcs?-250.0f:-100.0f},destination);
}
static void storylandResetFallenActorRoute(const StorylandNativePaths& paths,
    StorylandNativeTrafficActor& actor,const StorylandNativePoint& destination,uint32_t node) {
    actor.position=destination;actor.node=node;actor.nextNode=node;
    actor.previousNode=UINT32_MAX;actor.distance=0;actor.blockedSeconds=0;
    actor.groundOffset=node<paths.nodes.size()?destination.z-paths.nodes[node].position.z:0;
    actor.crossingCommitted=false;actor.water=false;
    actor.destinationRoute.clear();actor.destinationRouteCursor=0;
    actor.destinationRouteValid=false;actor.destinationRouteFinished=false;
    actor.destinationRetryAfter=0;
    if(!actor.vehicle)storylandRejoinPedestrianRoute(paths,actor);
}
static void storylandResetRecoveredPedMotion(StorylandRuntimePed& ped) {
    ped.water={};ped.bulletReaction={};ped.vehicleContact={};ped.contact.clear();
    ped.nativeRootValid=false;ped.headValid=false;ped.torsoValid=false;ped.weaponMuzzleValid=false;
    ped.combatSpeed=0;ped.melee={};ped.ranged={};
    ped.lawSeekNode=UINT32_MAX;ped.lawBlockedNode=UINT32_MAX;ped.lawSeekBlockedSeconds=0;
    ped.lawCover={};ped.lawCoverDuck=false;
    ped.fleeLastNode=UINT32_MAX;ped.fleeNextNode=UINT32_MAX;ped.fleeRouteTime=0;
    ped.patrol.seekNode=UINT32_MAX;ped.patrol.blockedSeconds=0;
    ped.patrol.running=false;ped.patrol.waiting=false;
}
static void storylandRemapFallenSlot(int& reference,size_t removed) {
    if(reference==int(removed))reference=-1;
    else if(reference>int(removed)&&reference!=INT32_MAX)--reference;
}
static void storylandRemoveFallenPed(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& actors,size_t slot) {
    actors.erase(actors.begin()+slot);
    for(size_t index=slot;index<actors.size();++index)runtime.pedestrians[index]=std::move(runtime.pedestrians[index+1]);
    runtime.pedestrians[actors.size()]={};
    storylandRemapFallenSlot(runtime.targetedPed,slot);
    storylandRemapFallenSlot(runtime.arrestOfficer,slot);
    storylandRemapFallenSlot(runtime.targetIndicator.ambient,slot);
    storylandRemapFallenSlot(runtime.playerMelee.target,slot);
    if(runtime.playerReaction.target.kind==StorylandReactionTargetKind::Ambient) {
        storylandRemapFallenSlot(runtime.playerReaction.target.handle,slot);
        if(runtime.playerReaction.target.handle<0)runtime.playerReaction.clearAction();
    }
    const auto owner=[&](int& reference) {
        if(reference==int(slot))reference=INT32_MAX;
        else if(reference>int(slot)&&size_t(reference)<runtime.pedestrians.size())--reference;
    };
    for(auto& ped:runtime.pedestrians) {
        storylandRemapFallenSlot(ped.melee.target,slot);
        storylandRemapFallenSlot(ped.halloweenTarget,slot);
    }
    for(auto& effect:runtime.effects)owner(effect.owner);
    for(auto& effect:runtime.worldEffects)owner(effect.owner);
    for(auto& projectile:runtime.projectiles)owner(projectile.owner);
    runtime.movementPedestrians.clear();
}
static void storylandRemoveFallenCar(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& actors,size_t slot) {
    auto* environment=runtime.missionEnvironment;
    const int32_t handle=runtime.vehicles[slot].scriptHandle;
    if(environment&&handle>=0) {
        auto found=environment->missionVehicles.find(handle);
        if(found!=environment->missionVehicles.end()) {
            found->second.deleted=true;found->second.alive=false;found->second.spawnedSlot=-1;
        }
    }
    actors.erase(actors.begin()+slot);
    for(size_t index=slot;index<actors.size();++index)runtime.vehicles[index]=std::move(runtime.vehicles[index+1]);
    runtime.vehicles[actors.size()]={};
    storylandRemapFallenSlot(runtime.occupiedVehicle,slot);
    storylandRemapFallenSlot(runtime.exitSeparationVehicleSlot,slot);
    if(runtime.exitSeparationVehicleSlot<0)runtime.exitSeparationVehicleIdentity=0;
    storylandRemapFallenSlot(runtime.coopRemoteVehicle,slot);
    storylandRemapFallenSlot(runtime.pendingBikeImpactVehicle,slot);
    if(runtime.pendingBikeImpactVehicle<0)runtime.pendingBikeImpact={};
    storylandRemapFallenSlot(runtime.transitionVehicle,slot);
    storylandRemapFallenSlot(runtime.playerReaction.evadingVehicle.slot,slot);
    for(auto& ped:runtime.pedestrians) {
        storylandRemapFallenSlot(ped.lawCover.vehicle,slot);
        if(ped.lawCover.vehicle<0)ped.lawCover.holding=false;
    }
    for(auto& vehicle:runtime.vehicles) {
        storylandRemapFallenSlot(vehicle.lastCollidedSlot,slot);
        if(vehicle.pendingContactSlot==int(slot))vehicle.pendingBodyImpact=false;
        storylandRemapFallenSlot(vehicle.pendingContactSlot,slot);
    }
    const auto remapEffect=[&](StorylandRuntimeEffect& effect) {
        if(effect.vehicle==int(slot))effect.remaining=0;
        storylandRemapFallenSlot(effect.vehicle,slot);
    };
    for(auto& effect:runtime.effects)remapEffect(effect);
    for(auto& effect:runtime.worldEffects)remapEffect(effect);
    runtime.soundEvents.erase(std::remove_if(runtime.soundEvents.begin(),runtime.soundEvents.end(),
        [&](const auto& event){return event.vehicle==int(slot);}),runtime.soundEvents.end());
    for(auto& event:runtime.soundEvents)storylandRemapFallenSlot(event.vehicle,slot);
    for(auto& cannon:runtime.waterCannons) {
        if(cannon.ownerSlot==int(slot))cannon={};
        else storylandRemapFallenSlot(cannon.ownerSlot,slot);
    }
    runtime.vehiclePositions.clear();runtime.vehicleWorldMatrices.clear();runtime.movementCars.clear();
    if(environment) {
        for(auto& entry:environment->missionVehicles)storylandRemapFallenSlot(entry.second.spawnedSlot,slot);
        for(auto& entry:environment->carGenerators)storylandRemapFallenSlot(entry.spawnedSlot,slot);
    }
}
void storylandUpdateFallenWorld(StorylandPlayTestRuntime& runtime,const StorylandNativePaths& paths,
    const StorylandNativeWorld& world,std::vector<StorylandNativeTrafficActor>& pedestrians,
    std::vector<StorylandNativeTrafficActor>& cars) {
    auto* environment=runtime.missionEnvironment;
    if(environment&&(environment->cutscene.playing||environment->criticalMissionRestartRequested||
        environment->introMissionRestartQueued))return;
    if(storylandNativeFallenScanDue(runtime.fallenWorldFrame,false)) {
        for(size_t count=std::min(pedestrians.size(),runtime.pedestrians.size());count>0;--count) {
            const size_t slot=count-1;auto& ped=runtime.pedestrians[slot];auto& actor=pedestrians[slot];
            if(ped.scriptHandle>=0||ped.serviceVehicleIdentity||!storylandNativeEntityHasFallen(paths.vcs,actor.position.z))continue;
            if(ped.health<=0&& !storylandIsAdditionalFortBaxterPatrol(ped)) {
                storylandRemoveFallenPed(runtime,pedestrians,slot);continue;
            }
            StorylandNativePoint destination;uint32_t node=UINT32_MAX;
            if(storylandFallenRecoveryDestination(runtime,paths,world,actor.position,false,
                storylandNativeCharacterBody(),destination,node,true)) {
                storylandResetFallenActorRoute(paths,actor,destination,node);
                storylandResetRecoveredPedMotion(ped);
                if(slot<runtime.movementPedestrians.size())runtime.movementPedestrians[slot]=destination;
            }
        }
        if(environment)for(auto& entry:environment->missionCharacters) {
            auto& ped=entry.second;
            if(ped.removeFromWorld||ped.vehicle>=0||ped.attached||ped.positionFrozen||ped.networkControlled||
                !ped.collisionEnabled||ped.disableVerticalMovement||
                !storylandNativeEntityHasFallen(paths.vcs,ped.z))continue;
            StorylandNativePoint destination;uint32_t node=UINT32_MAX;
            if(!storylandFallenRecoveryDestination(runtime,paths,world,{ped.x,ped.y,ped.z},false,
                storylandNativeCharacterBody(),destination,node))continue;
            ped.x=destination.x;ped.y=destination.y;ped.z=destination.z;ped.movementSpeed=0;
            ped.seekNode=UINT32_MAX;ped.seekRoute.clear();ped.seekRouteCursor=0;ped.seekWaitUntil=0;
            environment->vcsPedFalls.erase(entry.first);
            const auto state=runtime.missionCombat.find(entry.first);
            if(state!=runtime.missionCombat.end()) {
                state->second.verticalSpeed=0;state->second.airborneTime=0;
                state->second.grounded=false;state->second.gravityPositionValid=false;state->second.water={};
                state->second.landingTime=0;state->second.fall={};state->second.bulletReaction={};
                state->second.vehicleContact={};state->second.contact.clear();
                state->second.nativeRootValid=false;state->second.anchorsValid=false;state->second.muzzleValid=false;
            }
            for(size_t slot=0;slot<pedestrians.size()&&slot<runtime.pedestrians.size();++slot) {
                auto& mirror=runtime.pedestrians[slot];
                if(mirror.scriptHandle!=entry.first)continue;
                storylandResetFallenActorRoute(paths,pedestrians[slot],destination,node);
                storylandResetRecoveredPedMotion(mirror);
                if(slot<runtime.movementPedestrians.size())runtime.movementPedestrians[slot]=destination;
            }
        }
    }
    if(!storylandNativeFallenScanDue(runtime.fallenWorldFrame,true))return;
    for(size_t count=std::min(cars.size(),runtime.vehicles.size());count>0;--count) {
        const size_t slot=count-1;auto& vehicle=runtime.vehicles[slot];auto& actor=cars[slot];
        if(!storylandNativeEntityHasFallen(paths.vcs,actor.position.z)||vehicle.craneCarried||
            vehicle.positionFrozen||!vehicle.collisionEnabled||vehicle.coopControlled)continue;
        StorylandMissionEnvironment::VehicleScriptState* scripted=nullptr;
        if(environment) {
            const auto found=environment->missionVehicles.find(vehicle.scriptHandle);
            if(found!=environment->missionVehicles.end())scripted=&found->second;
        }
        if(scripted&&(scripted->deleted||scripted->movedByScript||scripted->positionFrozen))continue;
        const bool occupied=int(slot)==runtime.occupiedVehicle;
        const bool missionOwned=vehicle.scriptHandle>=0&&(!scripted||scripted->persistent||
            (scripted->alive&&!scripted->deleted&&
                (scripted->drivingToTarget||scripted->aiActive||
                (environment&&environment->introMissionProtected))));
        const bool retained=occupied||missionOwned||vehicle.generator>=0||vehicle.savedGarage>=0||
            int(slot)==runtime.transitionVehicle||int(slot)==storylandRemoteVehicleSlot(runtime);
        if(!retained) {storylandRemoveFallenCar(runtime,cars,slot);continue;}
        StorylandNativePoint destination;uint32_t node=UINT32_MAX;
        if(!storylandFallenRecoveryDestination(runtime,paths,world,actor.position,true,
            vehicleBody(vehicle,actor.yaw),destination,node))continue;
        storylandResetFallenActorRoute(paths,actor,destination,node);
        vehicle.scriptTravel.begin({destination.x,destination.y,destination.z});
        vehicle.speed=0;vehicle.lateralSpeed=0;vehicle.verticalSpeed=0;vehicle.grounded=false;
        vehicle.angularVelocity={};vehicle.yawVelocity=0;
        vehicle.suspensionVelocity=0;vehicle.springRollVelocity=0;vehicle.springPitchVelocity=0;
        vehicle.nativeRest={};
        vehicle.nativeVerticalDrift=0;
        vehicle.pedestrianSweep={};vehicle.pendingContactSlot=-1;
        vehicle.lastCollidedSlot=-1;vehicle.bodyContact=false;
        vehicle.contactsValid=false;vehicle.wheelContacts={};vehicle.wheelContactTimers={};
        vehicle.wheelContactHistoryValid={};
        vehicle.suspensionAnchorValid=false;
        vehicle.wheelTravelInitialized=false;vehicle.skidContactValid={};vehicle.skidRoadContact=false;
        vehicle.bloodyTyres={};
        runtime.vehiclePositions.clear();runtime.vehicleWorldMatrices.clear();runtime.movementCars.clear();
        if(scripted) {
            scripted->x=destination.x;scripted->y=destination.y;scripted->z=destination.z;
            scripted->speed=0;scripted->velocity={0,0,0};scripted->velocityChangedByScript=false;
        }
        if(environment&&vehicle.scriptHandle>=0)for(auto& entry:environment->missionCharacters)
            if(entry.second.vehicle==vehicle.scriptHandle) {
                entry.second.x=destination.x;entry.second.y=destination.y;entry.second.z=destination.z;
            }
        if(occupied)runtime.fallenPlayerVehicleRepositioned=true;
    }
}
bool storylandRecoverFallenPlayer(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    StorylandNativePoint& player,std::vector<StorylandNativeTrafficActor>& cars) {
    auto* environment=runtime.missionEnvironment;
    if(runtime.paused||runtime.pauseMenu||runtime.health<=0||runtime.wastedActive||runtime.busted||
        runtime.entryTransition>=0||runtime.debugMovement!=StorylandDebugMovement::Walking||
        (environment&&(environment->cutscene.playing||environment->playerWarped||
            environment->playerPositionFrozen||environment->activeVcsCharacterAttachment(0)||
            environment->criticalMissionRestartRequested||environment->introMissionRestartQueued)))return false;
    StorylandNativePoint destination;
    if(runtime.occupiedVehicle>=0) {
        if(!runtime.fallenPlayerVehicleRepositioned||size_t(runtime.occupiedVehicle)>=cars.size())return false;
        destination=cars[size_t(runtime.occupiedVehicle)].position;
    } else {
        if(!storylandNativeFallenScanDue(runtime.fallenWorldFrame,false)||
            !storylandNativeEntityHasFallen(world.paths.vcs,player.z))return false;
        uint32_t node=UINT32_MAX;
        const auto& paths=runtime.livePaths.nodes.empty()?world.paths:runtime.livePaths;
        if(!storylandFallenRecoveryDestination(runtime,paths,world,player,false,
            storylandNativeCharacterBody(),destination,node))return false;
    }
    player=destination;runtime.playerPosition=destination;runtime.fallenPlayerVehicleRepositioned=false;
    runtime.verticalSpeed=0;runtime.grounded=false;runtime.airborneTime=0;runtime.landingTime=0;
    runtime.playerFall={};
    runtime.jumpLaunching=false;runtime.jumpHorizontalValid=false;runtime.jumpFromLaunch=false;
    runtime.jumpHorizontalVelocity={0,0};runtime.jumpLaunchTime=0;runtime.playerWater={};
    runtime.playerBulletReaction={};runtime.playerVehicleContact={};
    runtime.playerReaction.reset();runtime.playerJetSkiFall={};runtime.playerJetSkiFallActive=false;
    runtime.vehicleExitPose={};runtime.pendingBikeImpact={};runtime.pendingBikeImpactVehicle=-1;
    if(runtime.occupiedVehicle<0) {
        runtime.vehicleAction=StorylandVehicleAction::None;runtime.transitionVehicle=-1;
        runtime.vehicleTransitionPrepared=false;runtime.vehicleActionTime=0;
    }
    runtime.extendedMovement.cancel();runtime.extendedMovement.highestFallZ=destination.z;
    runtime.playerAnimationMoveDelta={};runtime.playerAnimationMoveDeltaValid=false;
    runtime.statisticsPosition=destination;runtime.statisticsPositionValid=true;
    if(environment) {
        environment->x=destination.x;environment->y=destination.y;environment->z=destination.z;
        environment->cameraBehindPlayerRequested=true;
    }
    return true;
}

void storylandCarryEscalatorActors(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    std::vector<StorylandNativeTrafficActor>& pedestrians,StorylandNativePoint& player) {
    const auto carry=[&](StorylandNativePoint& position,bool grounded,StorylandNativePoint* anchor) {
        StorylandNativePoint delta,velocity;
        if(!storylandEscalatorCarry(runtime.escalators,world,position,grounded,delta,velocity))return;
        position={position.x+delta.x,position.y+delta.y,position.z+delta.z};
        if(anchor)*anchor={anchor->x+delta.x,anchor->y+delta.y,anchor->z+delta.z};
    };
    if(runtime.occupiedVehicle<0&&runtime.vehicleAction==StorylandVehicleAction::None&&!runtime.playerWater.active) {
        carry(player,runtime.grounded&&!runtime.jumpLaunching,nullptr);
        runtime.playerPosition=player;
        if(runtime.missionEnvironment) {
            runtime.missionEnvironment->x=player.x;runtime.missionEnvironment->y=player.y;
            runtime.missionEnvironment->z=player.z;
        }
    }
    for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
        auto& ped=runtime.pedestrians[index];
        if(ped.scriptHandle>=0||ped.water.active||ped.renderAlpha==0||ped.serviceVehicleIdentity)continue;
        carry(pedestrians[index].position,true,ped.nativeRootValid?&ped.nativeRoot:nullptr);
    }
    if(!runtime.missionEnvironment)return;
    for(auto& entry:runtime.missionEnvironment->missionCharacters) {
        auto& character=entry.second;
        if(character.vehicle>=0||character.attached||character.positionFrozen)continue;
        auto& combat=runtime.missionCombat[entry.first];
        if(combat.water.active)continue;
        StorylandNativePoint position{character.x,character.y,character.z};
        carry(position,!combat.gravityPositionValid||combat.grounded,
            combat.nativeRootValid?&combat.nativeRoot:nullptr);
        character.x=position.x;character.y=position.y;character.z=position.z;
        if(combat.gravityPositionValid)combat.gravityPosition=position;
    }
}

static bool storylandVcsRoadSteeringLinks(const StorylandNativePaths& paths,
    StorylandNativeTrafficActor& actor, const StorylandNativeZones* zones,
    bool avoidLevelTransitions, const std::vector<StorylandRoadChange>* roadChanges,
    uint8_t straightLineDistance, bool ignoreDisabledRoads,
    StorylandVcsVehicleSteering::RoadLink& current,
    StorylandVcsVehicleSteering::RoadLink& next) {
    namespace Steering = StorylandVcsVehicleSteering;
    if (!actor.destinationRouteValid || actor.destinationRouteFinished ||
        actor.destinationRouteCursor >= actor.destinationRoute.size()) return false;
    if (!Steering::roadLink(paths, actor.node, actor.nextNode, actor.lane, current)) return false;
    if (actor.destinationRouteCursor + 1 >= actor.destinationRoute.size()) {
        auto continuation = actor;
        continuation.node = continuation.nextNode;
        continuation.destinationRouteFinished = true;
        if (!storylandPrepareVehicleDestinationRoute(paths, continuation, actor.destinationRouteTarget,
            zones, avoidLevelTransitions, roadChanges, straightLineDistance, ignoreDisabledRoads) ||
            continuation.destinationRouteFinished || continuation.destinationRoute.empty()) {
            actor.previousNode = actor.node;
            actor.node = actor.nextNode;
            actor.destinationRouteCursor = uint32_t(actor.destinationRoute.size());
            actor.destinationRouteFinished = true;
            actor.distance = 0;
            return false;
        }
        actor.destinationRoute.assign(1, actor.nextNode);
        actor.destinationRoute.insert(actor.destinationRoute.end(),
            continuation.destinationRoute.begin(), continuation.destinationRoute.end());
        actor.destinationRouteCursor = 0;
    }
    const uint32_t following = actor.destinationRoute[actor.destinationRouteCursor + 1];
    if (!Steering::roadLink(paths, actor.nextNode, following, actor.lane, next)) return false;
    if (Steering::passedRoadLink(actor.position, current, next)) {
        actor.previousNode = actor.node;
        actor.node = actor.nextNode;
        actor.nextNode = following;
        ++actor.destinationRouteCursor;
        actor.routeSeed = actor.routeSeed * 1664525u + 1013904223u + actor.node;
        actor.crossingCommitted = false;
    }
    const auto& from = paths.nodes[actor.node].position;
    const auto& to = paths.nodes[actor.nextNode].position;
    const float x = to.x - from.x, y = to.y - from.y, z = to.z - from.z;
    const float length = std::hypot(x, y, z);
    actor.distance = length > 0.0f ? std::clamp(((actor.position.x - from.x) * x +
        (actor.position.y - from.y) * y + (actor.position.z - from.z) * z) / length, 0.0f, length) : 0.0f;
    return true;
}

static StorylandVcsVehicleSteering::Controls storylandVcsTrafficControls(
    const StorylandPlayTestRuntime& runtime, const StorylandNativeTrafficActor& actor,
    StorylandRuntimeVehicle& vehicle, StorylandMissionEnvironment::VehicleScriptState& scripted,
    size_t index, const std::vector<StorylandNativeTrafficActor>& cars,
    const std::vector<StorylandNativeTrafficActor>& pedestrians, const StorylandNativePoint& player,
    const StorylandVcsVehicleSteering::RoadLink* road = nullptr,
    const StorylandVcsVehicleSteering::RoadLink* followingRoad = nullptr, float trafficSpeedFactor = 1.0f) {
    namespace Steering = StorylandVcsVehicleSteering;
    const auto nativeFrame = [](const StorylandRuntimeVehicle& state,
        const StorylandNativeTrafficActor& traffic) {
        const auto& definition = state.nativeDefinition;
        return storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
            {traffic.position.x, traffic.position.y, traffic.position.z}, traffic.yaw,
            definition.previewMinimumZ, state.suspension, state.bodyRoll - state.roadRoll,
            state.bodyPitch + state.roadPitch), definition.previewRoot);
    };
    const auto nativeVelocity = [](const StorylandRuntimeVehicle& state,
        const StorylandNativeTrafficActor& traffic) {
        const float angle = traffic.yaw * radians;
        return StorylandNativePoint{
            (std::cos(angle) * state.speed - std::sin(angle) * state.lateralSpeed) / StorylandVehicleStepsPerSecond,
            (std::sin(angle) * state.speed + std::cos(angle) * state.lateralSpeed) / StorylandVehicleStepsPerSecond,
            vehicleVerticalVelocity(state) / StorylandVehicleStepsPerSecond};
    };
    const auto velocity = nativeVelocity(vehicle, actor);
    const auto frame = nativeFrame(vehicle, actor);
    const bool targetedRam = scripted.aiMission == 16;
    const bool targetedIntercept = scripted.aiMission == 18;
    const bool targetedHold = scripted.aiMission == 19;
    const bool targeted = targetedRam || targetedIntercept || targetedHold;
    const StorylandNativePoint origin{targeted ? frame[12] : actor.position.x,
        targeted ? frame[13] : actor.position.y, frame[14]};
    const float heading = frame[4] == 0.0f && frame[5] == 0.0f ? 0.0f : Steering::bearing(frame[4], frame[5]);
    const float forward = velocity.x * frame[4] + velocity.y * frame[5] + velocity.z * frame[6];
    const auto finish = [&](Steering::Controls result) {
        return scripted.temporaryAction == 2 ? Steering::reverseControls(result, forward) : result;
    };
    StorylandNativePoint target = road ? Steering::roadTarget(actor.position, *road) :
        StorylandNativePoint{scripted.targetX, scripted.targetY, scripted.targetZ};
    int32_t excludedVehicle = -1;
    if (targeted) {
        if (!runtime.missionEnvironment) return finish({});
        const auto& missionVehicles = runtime.missionEnvironment->missionVehicles;
        const auto found = missionVehicles.find(scripted.aiTargetVehicle);
        if (found == missionVehicles.end() || found->second.deleted) return finish({});
        const int32_t slot = found->second.spawnedSlot;
        if (slot < 0 || size_t(slot) >= cars.size() || size_t(slot) >= runtime.vehicles.size() ||
            runtime.vehicles[size_t(slot)].scriptHandle != found->first || size_t(slot) == index)
            return finish({});
        const auto targetFrame = nativeFrame(runtime.vehicles[size_t(slot)], cars[size_t(slot)]);
        target = {targetFrame[12], targetFrame[13], targetFrame[14]};
        if (targetedRam) excludedVehicle = slot;
        if (targetedHold) {
            if (StorylandVcsVehicleIntercept::targetEscaped(origin, target))
                vehicle.aiMission = scripted.aiMission = 18;
            return finish({0, 0, 1, true});
        }
        if (targetedIntercept) {
            target = StorylandVcsVehicleIntercept::predictedTarget(target,
                nativeVelocity(runtime.vehicles[size_t(slot)], cars[size_t(slot)]));
            vehicle.drivingStyle = scripted.drivingStyle = 2;
            if (StorylandVcsVehicleIntercept::reachedIntercept(origin, target))
                vehicle.aiMission = scripted.aiMission = 19;
        }
    }
    const float destination = Steering::bearing(target.x - origin.x, target.y - origin.y);
    const auto controls = [&](float avoidedBearing) {
        const int8_t cruise = int8_t(std::clamp(std::lround(scripted.cruiseSpeed * (6.0f / 5.0f)), -128l, 127l));
        Steering::Controls result;
        if (road && followingRoad) {
            const float original = Steering::bearing(road->position.x - actor.position.x,
                road->position.y - actor.position.y);
            const float turn = Steering::bearing(road->direction.x, road->direction.y) -
                Steering::bearing(followingRoad->direction.x, followingRoad->direction.y);
            result = Steering::roadControls(heading, original, avoidedBearing,
                std::hypot(velocity.x, velocity.y, velocity.z), forward, cruise,
                vehicle.nativeDefinition.modelId,
                std::hypot(road->position.x - actor.position.x, road->position.y - actor.position.y),
                turn, trafficSpeedFactor);
        } else result = Steering::directControls(heading, destination, avoidedBearing,
            std::hypot(velocity.x, velocity.y, velocity.z), cruise, vehicle.nativeDefinition.modelId);
        return finish(result);
    };
    if (vehicle.drivingStyle != 2) return controls(destination);
    Steering::Bearings bearings(destination);
    const auto& collision = *vehicle.nativeDefinition.collision;
    const float radius = Steering::searchRadius(std::hypot(velocity.x, velocity.y));
    for (size_t other = 0; other < cars.size() && other < runtime.vehicles.size(); ++other) {
        if (other == index || int32_t(other) == excludedVehicle) continue;
        const auto& obstacle = runtime.vehicles[other];
        if (!obstacle.collisionEnabled || !obstacle.nativeDefinition.collision ||
            (vehicle.convoy && obstacle.convoy)) continue;
        const auto& bounds = *obstacle.nativeDefinition.collision;
        const auto obstacleFrame = nativeFrame(obstacle, cars[other]);
        const auto center = storylandVehicleTransformPoint(obstacleFrame,
            {bounds.boundingCenter.x, bounds.boundingCenter.y, bounds.boundingCenter.z});
        if (std::fabs(center[0] - origin.x) >= radius ||
            std::fabs(center[1] - origin.y) >= radius ||
            std::fabs(obstacleFrame[14] - origin.z) >= 4.0f) continue;
        const StorylandNativePoint obstacleOrigin = targetedRam ?
            StorylandNativePoint{obstacleFrame[12], obstacleFrame[13], obstacleFrame[14]} : cars[other].position;
        Steering::avoidVehicle(bearings, origin, heading, velocity,
            collision.boundingRadius, collision.maximum.x, obstacleOrigin,
            nativeVelocity(obstacle, cars[other]), bounds);
    }
    const auto pedestrian = [&](StorylandNativePoint position) {
        if (Steering::inSearchSquare(origin, position, radius))
            Steering::avoidPedestrian(bearings, origin, collision.maximum.x, position);
    };
    for (size_t slot = 0; slot < pedestrians.size() && slot < runtime.pedestrians.size(); ++slot) {
        const auto& state = runtime.pedestrians[slot];
        if (state.scriptHandle >= 0 || state.renderAlpha == 0 || state.serviceVehicleIdentity) continue;
        auto position = pedestrians[slot].position;
        position.z += 1.0f;
        pedestrian(position);
    }
    if (runtime.missionEnvironment) {
        const auto& environment = *runtime.missionEnvironment;
        for (const auto& entry : environment.missionCharacters) {
            const auto& character = entry.second;
            const auto entering = environment.characterVehicleTasks.find(entry.first);
            if (!character.collisionEnabled || character.removeFromWorld ||
                (targetedRam && character.vehicle >= 0 && !character.attached) ||
                character.vehicle == vehicle.scriptHandle ||
                (entering != environment.characterVehicleTasks.end() && entering->second.vehicle == vehicle.scriptHandle))
                continue;
            const bool onFoot = character.vehicle < 0 && !character.attached;
            pedestrian({character.x, character.y, character.z + (onFoot ? 1.0f : 0.0f)});
        }
        const bool playerEntering = runtime.transitionVehicle == int32_t(index) &&
            (runtime.vehicleAction == StorylandVehicleAction::Enter ||
             runtime.vehicleAction == StorylandVehicleAction::Hijack);
        if (environment.playerCollisionEnabled && runtime.occupiedVehicle != int32_t(index) && !playerEntering &&
            (!targetedRam || (!environment.inVehicle && runtime.occupiedVehicle < 0))) {
            auto position = player;
            if (runtime.occupiedVehicle < 0) position.z += 1.0f;
            pedestrian(position);
        }
    }
    return controls(bearings.select(destination, heading));
}

int storylandSpawnVcsServiceVehicle(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const StorylandNativePaths& paths,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    std::vector<StorylandNativeTrafficActor>& cars,const StorylandNativePoint& player,
    const StorylandNativePoint& destination,StorylandServiceRole role,
    uint32_t modelId,uint32_t driverModelId,float arrivalRadius) {
    auto* environment=runtime.missionEnvironment;
    if(!paths.vcs||!environment||!environment->emergencyServicesEnabled||runtime.visibleArea!=0||
        runtime.paused||runtime.pauseMenu||environment->cutscene.playing||
        ((role==StorylandServiceRole::Firefighter||role==StorylandServiceRole::Paramedic)&&runtime.wanted>=4)||
        !std::isfinite(destination.x)||!std::isfinite(destination.y)||!std::isfinite(destination.z)||
        !std::isfinite(arrivalRadius)||arrivalRadius<=0||arrivalRadius>50||
        // Native service admission compares a shared vehicle count to a limit
        // initialized to 16, allowing equality. Host slots approximate the
        // original source counters and can undercount law-random vehicles.
        cars.size()>16||cars.size()>=runtime.vehicles.size()||!environment->residentModels.count(int32_t(modelId))||
        !environment->residentModels.count(int32_t(driverModelId)))return -1;
    size_t model=SIZE_MAX,driver=SIZE_MAX;
    for(size_t i=0;i<runtime.modelDefinitions.size();++i)
        if(runtime.modelDefinitions[i].modelId==modelId&&i<runtime.modelServiceRoles.size()&&
            runtime.modelServiceRoles[i]==role) {model=i;break;}
    for(size_t i=0;i<runtime.pedestrianModelStats.size()&&i<runtime.pedestrianModelRoles.size();++i)
        if(runtime.pedestrianModelStats[i].valid&&runtime.pedestrianModelStats[i].modelId==driverModelId&&
            runtime.pedestrianModelRoles[i]==role) {driver=i;break;}
    if(model==SIZE_MAX||driver==SIZE_MAX)return -1;
    StorylandRuntimeVehicle vehicle;
    vehicle.model=model;vehicle.serviceRole=role;vehicle.driverModel=driver;vehicle.hasDriver=true;
    storylandApplyVehicleDefinition(vehicle,runtime.modelDefinitions[model]);
    if(model<runtime.modelExtents.size()) {
        vehicle.halfWidth=runtime.modelExtents[model][0];
        vehicle.halfLength=runtime.modelExtents[model][1];
        if(runtime.modelExtents[model][2]>.3f)vehicle.bodyHeight=runtime.modelExtents[model][2];
    }
    if(!vehicle.nativeDefinition.hasNativeWheelDimensions&&model<runtime.modelWheelRadii.size()&&
        runtime.modelWheelRadii[model]>0)vehicle.wheelRadius=runtime.modelWheelRadii[model];
    const auto candidates=storylandCreateNativeTraffic(paths,player,true,5,30.0f,110.0f,false);
    for(auto candidate:candidates) {
        if(candidate.node>=paths.nodes.size()||paths.nodes[candidate.node].flags&0x100u)continue;
        const auto blocked=[&](const StorylandNativePoint& point) {
            return std::hypot(point.x-candidate.position.x,point.y-candidate.position.y)<10.0f;
        };
        if(blocked(player)||std::any_of(cars.begin(),cars.end(),[&](const auto& other){return blocked(other.position);})||
            std::any_of(pedestrians.begin(),pedestrians.end(),[&](const auto& other){return blocked(other.position);}))continue;
        if(environment->sphereOnScreen&&environment->sphereOnScreen(
            {candidate.position.x,candidate.position.y,candidate.position.z+1},2.0f))continue;
        const StorylandNativePoint top{candidate.position.x,candidate.position.y,candidate.position.z+1.25f};
        const StorylandNativePoint bottom{top.x,top.y,candidate.position.z-2.0f};
        uint8_t surface=0;
        const float hit=storylandTraceNativeGround(world,top,bottom,surface);
        if(hit>=1)continue;
        const float ground=top.z+(bottom.z-top.z)*hit;
        candidate.groundOffset+=ground-candidate.position.z;
        candidate.position.z=ground;
        if(!storylandNativeBodyClear(world,candidate.position,vehicleBody(vehicle,candidate.yaw)))continue;
        // Never commit a partially initialized vehicle into the traffic pool.
        if(!storylandPrepareVehicleDestinationRoute(paths,candidate,destination,&world.zones,false,
            &environment->roadChanges,0,false))continue;
        auto autopilot=std::make_shared<StorylandServiceVehicleAutopilot>();
        autopilot->role=role;autopilot->arrivalRadius=arrivalRadius;
        auto& task=autopilot->task;
        task.persistent=false;task.ambientOrigin=true;task.scriptStatus=3;
        task.aiMission=8;task.aiActive=true;task.drivingToTarget=true;
        task.targetX=destination.x;task.targetY=destination.y;task.targetZ=destination.z;
        task.cruiseSpeed=25.0f*5.0f/6.0f;task.aiMissionStartedAt=environment->gameMilliseconds;
        vehicle.serviceAutopilot=std::move(autopilot);vehicle.aiActive=true;vehicle.aiMission=8;
        vehicle.aiMissionStartedAt=environment->gameMilliseconds;
        vehicle.siren=true;vehicle.parked=false;vehicle.speed=0;
        const size_t slot=cars.size();
        runtime.vehicles[slot]=std::move(vehicle);
        cars.push_back(std::move(candidate));
        ++runtime.vehicleRespawns;
        return int(slot);
    }
    return -1;
}

bool storylandRetargetVcsServiceVehicle(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& cars,size_t slot,const StorylandNativePoint& destination) {
    if(slot>=cars.size()||slot>=runtime.vehicles.size()||!runtime.vehicles[slot].serviceAutopilot||
        !std::isfinite(destination.x)||!std::isfinite(destination.y)||!std::isfinite(destination.z))return false;
    auto& vehicle=runtime.vehicles[slot];
    auto& route=*vehicle.serviceAutopilot;
    if(route.arrived) {
        const float range=std::hypot(destination.x-cars[slot].position.x,
            destination.y-cars[slot].position.y);
        if(range<=route.arrivalRadius+1.0f)return true;
        if(!vehicle.hasDriver) {
            // The crew is already on foot. Release a stale vehicle if its
            // incident has moved far away so later responses are not blocked.
            if(range>30.0f) {storylandCancelVcsServiceVehicle(runtime,cars,slot);return false;}
            return true;
        }
        route.arrived=false;route.task.drivingToTarget=true;
        vehicle.parked=false;vehicle.siren=true;
    }
    auto& task=route.task;
    if(std::hypot(destination.x-task.targetX,destination.y-task.targetY)>.25f||
        std::fabs(destination.z-task.targetZ)>.25f) {
        task.targetX=destination.x;task.targetY=destination.y;task.targetZ=destination.z;
        task.drivingToTarget=true;task.autoPilotRoutePending=true;
        storylandInvalidateVehicleDestinationRoute(cars[slot]);
    }
    return true;
}

void storylandCancelVcsServiceVehicle(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& cars,size_t slot) {
    if(slot>=cars.size()||slot>=runtime.vehicles.size()||!runtime.vehicles[slot].serviceAutopilot)return;
    auto& vehicle=runtime.vehicles[slot];
    const bool transferred=vehicle.scriptHandle>=0||vehicle.coopControlled||
        int(slot)==runtime.occupiedVehicle||int(slot)==runtime.transitionVehicle;
    vehicle.serviceAutopilot.reset();
    if(!transferred) {vehicle.siren=false;vehicle.aiActive=false;vehicle.aiMission=0;}
    storylandInvalidateVehicleDestinationRoute(cars[slot]);
}

static bool storylandVcsAmbientVehicleFire(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle,size_t slot) {
    // 2BD7C8 creates an unreserved entity-fire below 225 health. The host
    // does not own the native record, so only adapt a live ambient engine fire.
    // Preserve script/generator/garage, player, coop and already-wrecked cars.
    if(!vehicle.nativeDefinition.vcsModelLayout||!vehicle.burning||vehicle.health<=0||vehicle.health>=225||
        vehicle.wrecked||vehicle.charred||vehicle.water.engineFlooded||vehicle.water.immersion>.1f||
        vehicle.scriptHandle>=0||vehicle.missionDriver||vehicle.generator>=0||vehicle.savedGarage>=0||
        vehicle.coopControlled||vehicle.craneCarried||int(slot)==runtime.occupiedVehicle||
        int(slot)==runtime.transitionVehicle||!vehicle.canBeDamaged||(vehicle.damageProofs&2u))return false;
    const auto protectedEffect=[&](const StorylandRuntimeEffect& effect) {
        return effect.vehicle==int(slot)&&(effect.permanent||effect.scriptFireHandle>=0);
    };
    return !std::any_of(runtime.effects.begin(),runtime.effects.end(),protectedEffect)&&
        !std::any_of(runtime.worldEffects.begin(),runtime.worldEffects.end(),protectedEffect);
}

void storylandDispatchVcsFireEngine(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const StorylandNativePaths& paths,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    std::vector<StorylandNativeTrafficActor>& cars,const StorylandNativePoint& player) {
    auto* environment=runtime.missionEnvironment;
    if(!paths.vcs||!environment)return;
    if(!environment->emergencyServicesEnabled||runtime.visibleArea!=0) {
        for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
            const auto& route=runtime.vehicles[slot].serviceAutopilot;
            if(route&&route->role==StorylandServiceRole::Firefighter)
                storylandCancelVcsServiceVehicle(runtime,cars,slot);
        }
        return;
    }
    if(environment->cutscene.playing)return;
    unsigned engines=0;
    for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot)
        if(runtime.vehicles[slot].nativeDefinition.modelId==194) {
            ++engines;
            auto& route=runtime.vehicles[slot].serviceAutopilot;
            if(route&&route->role==StorylandServiceRole::Firefighter&&
                (route->incidentHandle>=0||route->incidentVehicleIdentity)) {
                StorylandNativePoint position{};
                bool available=false;
                if(route->incidentVehicleIdentity) {
                    for(size_t target=0;target<cars.size()&&target<runtime.vehicles.size();++target) {
                        const auto& candidate=runtime.vehicles[target];
                        if(candidate.emergencyFireIdentity==route->incidentVehicleIdentity&&
                            storylandVcsAmbientVehicleFire(runtime,candidate,target)) {
                            position=cars[target].position;available=true;break;
                        }
                    }
                } else {
                    const auto incident=environment->scriptFires.find(route->incidentHandle);
                    if(incident!=environment->scriptFires.end()&&incident->second.active&&
                        !incident->second.scriptOwned&&(incident->second.attachedKind==1||incident->second.attachedKind==2)&&
                        int32_t(environment->gameMilliseconds-incident->second.endsAt)<0) {
                        available=storylandVcsFireTargetPosition(*environment,incident->second,position);
                    }
                }
                if(!available)storylandCancelVcsServiceVehicle(runtime,cars,slot);
                else {
                    storylandRetargetVcsServiceVehicle(runtime,cars,slot,position);
                    return;
                }
            }
        }
    if(engines>=2||environment->vcsLastFireDispatch+35000u>=environment->gameMilliseconds)return;
    unsigned active=0;int32_t target=-1;uint64_t targetVehicle=0;
    StorylandNativePoint destination{};float best=999999.0f;
    for(const auto& entry:environment->scriptFires) {
        const auto& fire=entry.second;
        if(entry.first<0||entry.first>=40||!fire.active||fire.scriptOwned||
            int32_t(environment->gameMilliseconds-fire.endsAt)>=0)continue;
        ++active;
        // The original flag-1 query selects fires linked to a physical entity.
        // `attachedKind` is the host representation of an entity attachment.
        if(fire.scriptOwned||(fire.attachedKind!=1&&fire.attachedKind!=2))continue;
        StorylandNativePoint position{};
        if(!storylandVcsFireTargetPosition(*environment,fire,position))continue;
        const float d=std::hypot(position.x-player.x,position.y-player.y);
        if(std::isfinite(d)&&d<best) {
            best=d;target=entry.first;targetVehicle=0;destination=position;
        }
    }
    for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
        auto& vehicle=runtime.vehicles[slot];
        if(!storylandVcsAmbientVehicleFire(runtime,vehicle,slot))continue;
        if(!vehicle.emergencyFireIdentity) {
            if(!runtime.nextEmergencyIdentity)++runtime.nextEmergencyIdentity;
            vehicle.emergencyFireIdentity=runtime.nextEmergencyIdentity++;
        }
        ++active;
        const float d=std::hypot(cars[slot].position.x-player.x,cars[slot].position.y-player.y);
        if(std::isfinite(d)&&d<best) {
            best=d;target=-1;targetVehicle=vehicle.emergencyFireIdentity;destination=cars[slot].position;
        }
    }
    if(active<3||(target<0&&!targetVehicle))return;
    const int slot=storylandSpawnVcsServiceVehicle(runtime,world,paths,pedestrians,cars,player,destination,
        StorylandServiceRole::Firefighter,194,13,10.0f);
    if(slot>=0) {
        runtime.vehicles[size_t(slot)].serviceAutopilot->incidentHandle=target;
        runtime.vehicles[size_t(slot)].serviceAutopilot->incidentVehicleIdentity=targetVehicle;
        environment->vcsLastFireDispatch=environment->gameMilliseconds;
    }
}

void storylandDispatchVcsAmbulance(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const StorylandNativePaths& paths,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    std::vector<StorylandNativeTrafficActor>& cars,const StorylandNativePoint& player) {
    auto* environment=runtime.missionEnvironment;
    if(!paths.vcs||!environment)return;
    if(!environment->emergencyServicesEnabled||runtime.visibleArea!=0) {
        for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
            const auto& route=runtime.vehicles[slot].serviceAutopilot;
            if(route&&route->role==StorylandServiceRole::Paramedic)
                storylandCancelVcsServiceVehicle(runtime,cars,slot);
        }
        return;
    }
    if(environment->cutscene.playing)return;
    const auto supported=[&](const StorylandNativePoint& position) {
        uint8_t surface=0;
        return storylandTraceNativeGround(world,{position.x,position.y,position.z+.36f},
            {position.x,position.y,position.z-1.64f},surface)<1.0f;
    };
    unsigned ambulances=0;
    for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
        auto& vehicle=runtime.vehicles[slot];
        if(vehicle.nativeDefinition.modelId!=227)continue;
        ++ambulances;
        auto& route=vehicle.serviceAutopilot;
        if(!route||route->role!=StorylandServiceRole::Paramedic||!route->incidentPedIdentity)continue;
        bool found=false;
        for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
            const auto& ped=runtime.pedestrians[index];
            if(ped.emergencyIdentity==route->incidentPedIdentity&&
                storylandVcsAmbientMedicCasualty(ped)&&supported(pedestrians[index].position)) {
                storylandRetargetVcsServiceVehicle(runtime,cars,slot,pedestrians[index].position);
                found=true;break;
            }
        }
        if(found)return;
        storylandCancelVcsServiceVehicle(runtime,cars,slot);
    }
    if(ambulances>=2||environment->vcsLastAmbulanceDispatch+30000u>=environment->gameMilliseconds)return;
    // The host has not decoded all native casualty admission flags; restrict
    // dispatch to the same grounded ambient casualty adapter as the medic.
    std::array<StorylandVcsMedicCasualty,20> casualties{};
    std::array<size_t,20> slots{};
    size_t used=0;
    for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size()&&used<casualties.size();++index) {
        auto& ped=runtime.pedestrians[index];
        if(!storylandVcsAmbientMedicCasualty(ped)||!supported(pedestrians[index].position))continue;
        auto& entry=casualties[used];entry.occupied=true;entry.health=ped.health;
        const auto& p=pedestrians[index].position;
        entry.nativePosition={p.x,p.y,p.z};
        if(ped.emergencyIdentity)for(const auto& medic:runtime.pedestrians)
            if(medic.health>0&&medic.scriptHandle<0&&medic.emergencyTreating&&
                medic.emergencyTarget==ped.emergencyIdentity)++entry.assignedResponders;
        slots[used++]=index;
    }
    if(used<2)return;
    const auto selected=storylandSelectVcsMedicCasualty(casualties,{player.x,player.y,player.z});
    if(selected.index<0)return;
    const size_t casualty=slots[size_t(selected.index)];
    auto& ped=runtime.pedestrians[casualty];
    if(!ped.emergencyIdentity) {
        if(!runtime.nextEmergencyIdentity)++runtime.nextEmergencyIdentity;
        ped.emergencyIdentity=runtime.nextEmergencyIdentity++;
    }
    const int slot=storylandSpawnVcsServiceVehicle(runtime,world,paths,pedestrians,cars,player,
        pedestrians[casualty].position,StorylandServiceRole::Paramedic,227,12,24.5f);
    if(slot>=0) {
        runtime.vehicles[size_t(slot)].serviceAutopilot->incidentPedIdentity=ped.emergencyIdentity;
        environment->vcsLastAmbulanceDispatch=environment->gameMilliseconds;
    }
}

// Optional traffic flyovers are separate from the wanted helicopter manager.
// The available PSP executable establishes the wanted manager, but not the
// timing or source of no-wanted flyovers, so these intervals are host policy.
static void storylandUpdateVcsAmbientHelicopter(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& cars,const StorylandNativePoint& player,
    const StorylandNativeWorld& world) {
    auto* environment=runtime.missionEnvironment;
    if (!environment || !runtime.crime.vcs || runtime.paused || runtime.pauseMenu) return;
    const bool exterior=runtime.visibleArea==0 && !environment->cutscene.playing &&
        !environment->camera.active && runtime.health>0 && !runtime.busted && !runtime.wastedActive;
    bool active=false;
    for (size_t count=std::min(cars.size(),runtime.vehicles.size());count>0;--count) {
        const size_t index=count-1;
        auto& vehicle=runtime.vehicles[index];
        if (vehicle.scriptHandle!=StorylandVcsAmbientHelicopterHandle) continue;
        if (int(index)==runtime.occupiedVehicle || int(index)==runtime.transitionVehicle ||
            int(index)==storylandRemoteVehicleSlot(runtime) || vehicle.coopControlled || vehicle.coopSeatReserved) {
            vehicle.ambientHelicopter=false;
            vehicle.scriptHandle=-1;
            vehicle.aiActive=false;
            vehicle.aiMission=0;
            continue;
        }
        if (!vehicle.ambientHelicopter && vehicle.aiActive && vehicle.aiMission==20 &&
            vehicle.nativeDefinition.vcsModelLayout && vehicle.nativeDefinition.nativeType==4) {
            // Save files retain mission 20 and the owner tag but not the
            // transient target. Continue along the saved heading after load.
            const float heading=cars[index].yaw*radians;
            vehicle.ambientHelicopter=true;
            vehicle.ambientHelicopterTarget={cars[index].position.x+std::cos(heading)*425.0f,
                cars[index].position.y+std::sin(heading)*425.0f,cars[index].position.z};
        }
        if (!vehicle.ambientHelicopter || vehicle.health<=0 || vehicle.wrecked || !vehicle.visible) {
            vehicle.ambientHelicopter=false;
            vehicle.scriptHandle=-1;
            vehicle.aiActive=false;
            vehicle.aiMission=0;
            continue;
        }
        const auto& position=cars[index].position;
        const float range=std::hypot(position.x-player.x,position.y-player.y);
        const float destination=std::hypot(position.x-vehicle.ambientHelicopterTarget[0],
            position.y-vehicle.ambientHelicopterTarget[1]);
        const float rawRadius=vehicle.nativeDefinition.collision ?
            vehicle.nativeDefinition.collision->boundingRadius : 1.0f;
        const float radius=std::isfinite(rawRadius)?std::max(1.0f,rawRadius):1.0f;
        const bool onScreen=environment->sphereOnScreen &&
            environment->sphereOnScreen({position.x,position.y,position.z},radius);
        if ((!exterior || destination<35.0f || range>700.0f) && !onScreen) {
            storylandRemoveFallenCar(runtime,cars,index);
            continue;
        }
        active=true;
    }
    if (!exterior || active || runtime.wanted>0 || !environment->sphereOnScreen ||
        !environment->groundHeightAt || cars.size()+2>=runtime.vehicles.size() ||
        !std::isfinite(player.x) || !std::isfinite(player.y) || !std::isfinite(player.z)) return;
    const uint32_t now=environment->gameMilliseconds;
    if (!runtime.ambientHelicopterNextDispatch) {
        runtime.ambientHelicopterNextDispatch=now+20000u;
        return;
    }
    if (int32_t(now-runtime.ambientHelicopterNextDispatch)<0) return;
    runtime.ambientHelicopterNextDispatch=now+75000u;
    // Alternate between a civilian Maverick and a non-pursuit police Maverick.
    // Each is drawn and simulated as its real native vehicle model.
    const bool police=(environment->nextNativeRandom()&1u)!=0;
    const uint32_t modelId=police?261u:213u;
    const size_t model=storylandResidentPopulationVehicle(runtime,modelId);
    if (model==SIZE_MAX || model>=runtime.modelDefinitions.size()) return;
    const auto& definition=runtime.modelDefinitions[model];
    if (!definition.vcsModelLayout || definition.nativeType!=4 ||
        definition.domain!=StorylandVehicleDomain::Air || !definition.hasNativeFlyingHandling ||
        !definition.collision) return;
    StorylandRuntimeVehicle vehicle;
    vehicle.model=model;
    storylandApplyVehicleDefinition(vehicle,definition);
    if (!storylandAssignVehicleDriver(runtime,vehicle,environment->nextNativeRandom())) return;
    if (model<runtime.modelExtents.size()) {
        vehicle.halfWidth=runtime.modelExtents[model][0];
        vehicle.halfLength=runtime.modelExtents[model][1];
        vehicle.bodyHeight=runtime.modelExtents[model][2];
    }
    const float rawRadius=definition.collision->boundingRadius;
    if (!std::isfinite(rawRadius) || rawRadius<=0.0f || rawRadius>35.0f) return;
    for (unsigned attempt=0;attempt<8;++attempt) {
        const float angle=float(environment->nextNativeRandom()&65535u)*(6.28318530718f/65536.0f);
        const StorylandNativePoint direction{std::cos(angle),std::sin(angle),0};
        const StorylandNativePoint normal{-direction.y,direction.x,0};
        const float side=(float(environment->nextNativeRandom()&255u)/255.0f-.5f)*140.0f;
        StorylandNativePoint center{player.x+normal.x*side,player.y+normal.y*side,player.z};
        if (!StorylandAmbientPlanes::routeAvoidsFortBaxter(world,center,direction,rawRadius)) continue;
        float altitude=0;
        if (!StorylandAmbientPlanes::routeAltitude(world,center,direction,rawRadius,altitude) ||
            altitude>player.z+StorylandAmbientPlanes::maximumHeightAboveFocus) continue;
        StorylandNativePoint origin{center.x-direction.x*325.0f,center.y-direction.y*325.0f,altitude};
        StorylandNativePoint target{center.x+direction.x*425.0f,center.y+direction.y*425.0f,altitude};
        if (environment->sphereOnScreen({origin.x,origin.y,origin.z},rawRadius+5.0f)) continue;
        StorylandNativeTrafficActor actor;
        actor.vehicle=true;
        actor.node=actor.nextNode=UINT32_MAX;
        actor.position=origin;
        actor.yaw=std::atan2(direction.y,direction.x)/radians;
        const auto body=vehicleBody(vehicle,actor.yaw);
        if (!storylandMoveNativeBody(world,origin,origin,body).clear) continue;
        bool occupied=false;
        for (size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other) {
            const auto& existing=runtime.vehicles[other];
            if (existing.collisionEnabled&&existing.visible&&
                storylandNativeVehicleBodiesOverlap(origin,body,cars[other].position,
                    vehicleBody(existing,cars[other].yaw))) {occupied=true;break;}
        }
        if (occupied) continue;
        vehicle.scriptHandle=StorylandVcsAmbientHelicopterHandle;
        vehicle.ambientHelicopter=true;
        vehicle.ambientHelicopterTarget={target.x,target.y,target.z};
        vehicle.aiActive=true;
        vehicle.aiMission=20;
        vehicle.parked=false;
        vehicle.hasDriver=true;
        vehicle.rotorSpeed=.22f;
        vehicle.grounded=false;
        const size_t slot=cars.size();
        cars.push_back(actor);
        runtime.vehicles[slot]=std::move(vehicle);
        return;
    }
}

// POLMAV spawn admission follows the native wanted budget and manager timer.
// Pursuit and departure use Storyland's existing flight integrator pending a
// native mission-27 controller; they are not a retail flight-parity claim.
static void storylandUpdateVcsPoliceHelicopter(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& cars,const StorylandNativePoint& player,
    const StorylandNativeWorld& world,float seconds) {
    auto* environment = runtime.missionEnvironment;
    if (!environment || !runtime.crime.vcs || runtime.paused || runtime.pauseMenu ||
        environment->cutscene.playing || runtime.visibleArea != 0) return;
    const bool wanted = runtime.wanted >= 3 && runtime.wanted <= 6 && !runtime.policeIgnorePlayer &&
        runtime.health > 0 && !runtime.busted && !runtime.wastedActive;
    size_t active = 0;
    for (size_t count = std::min(cars.size(), runtime.vehicles.size()); count > 0; --count) {
        const size_t index = count - 1;
        auto& vehicle = runtime.vehicles[index];
        if (vehicle.nativeDefinition.modelId != 261 ||
            vehicle.scriptHandle != StorylandVcsPoliceHelicopterHandle) continue;
        if (int(index) == runtime.occupiedVehicle) {
            vehicle.scriptHandle = -1;
            vehicle.aiActive = false;
            vehicle.aiMission = 0;
            continue;
        }
        if (int(index) == runtime.transitionVehicle || int(index) == storylandRemoteVehicleSlot(runtime) ||
            int(index) == storylandVcsRemoteVehicleSlot(runtime) ||
            vehicle.coopControlled || vehicle.coopSeatReserved) {
            ++active;
            continue;
        }
        if (!vehicle.aiActive || vehicle.health <= 0 || vehicle.wrecked || !vehicle.visible) {
            vehicle.scriptHandle = -1;
            continue;
        }
        if (vehicle.aiMission != 27 && vehicle.aiMission != 30) continue;
        if (!wanted && vehicle.aiMission != 30) {
            vehicle.aiMission = 30;
            cars[index].blockedSeconds = 0;
        }
        if (vehicle.aiMission == 30) {
            // PSP 1ED178 counts tracked helicopters before retiring those
            // already flying away, so they still occupy the dispatch budget.
            ++active;
            // Keep the departure visible for at least a second before applying
            // the native 170-unit retirement distance.
            cars[index].blockedSeconds += std::min(seconds, .1f);
            const auto& position = cars[index].position;
            const float rawRadius = vehicle.nativeDefinition.collision ?
                vehicle.nativeDefinition.collision->boundingRadius : 1.0f;
            const float radius = std::isfinite(rawRadius) ? std::max(1.0f, rawRadius) : 1.0f;
            const bool onScreen = environment->sphereOnScreen &&
                environment->sphereOnScreen({position.x, position.y, position.z}, radius);
            if (cars[index].blockedSeconds >= 1.0f && !onScreen &&
                std::hypot(position.x - player.x, position.y - player.y, position.z - player.z) > 170.0f)
                storylandRemoveFallenCar(runtime, cars, index);
            continue;
        }
        ++active;
    }
    if (!wanted && storylandResidentPopulationVehicle(runtime, 261) == SIZE_MAX) return;
    std::array<float,3> originOffset{};
    if (!environment->nativeModelOriginOffset ||
        !environment->nativeModelOriginOffset(261, originOffset) ||
        !std::isfinite(originOffset[0]) || !std::isfinite(originOffset[1]) ||
        !std::isfinite(originOffset[2]) || std::fabs(originOffset[0]) > .001f ||
        std::fabs(originOffset[1]) > .001f) return;
    const size_t model = storylandResidentPopulationVehicle(runtime, 261);
    if (model == SIZE_MAX || model >= runtime.modelDefinitions.size()) return;
    const auto& definition = runtime.modelDefinitions[model];
    if (definition.modelId != 261 || !definition.vcsModelLayout || definition.nativeType != 4 ||
        definition.domain != StorylandVehicleDomain::Air || !definition.hasNativeFlyingHandling ||
        !definition.collision) return;
    const uint32_t now = environment->gameMilliseconds;
    if (now <= runtime.policeHelicopterNextDispatch) return;
    runtime.policeHelicopterNextDispatch = now + 15000;
    if (!wanted || active || cars.size() >= runtime.vehicles.size()) return;
    StorylandRuntimeVehicle vehicle;
    vehicle.model = model;
    storylandApplyVehicleDefinition(vehicle, definition);
    if (!storylandAssignVehicleDriver(runtime, vehicle, runtime.vehicleRespawns)) return;
    vehicle.scriptHandle = StorylandVcsPoliceHelicopterHandle;
    vehicle.aiActive = true;
    vehicle.aiMission = 27;
    vehicle.parked = false;
    vehicle.rotorSpeed = .165f;
    vehicle.hasDriver = true;
    if (model < runtime.modelExtents.size()) {
        vehicle.halfWidth = runtime.modelExtents[model][0];
        vehicle.halfLength = runtime.modelExtents[model][1];
        vehicle.bodyHeight = runtime.modelExtents[model][2];
    }
    float angle = float(environment->nextNativeRandom() & 255u) * 0.02453125f;
    StorylandNativePoint position{player.x + std::cos(angle) * 250.0f,
        player.y + std::sin(angle) * 250.0f, player.z + 50.0f};
    if (position.x < -2400 || position.x > 1600 || position.y < -2000 || position.y > 2000) {
        angle += 3.14159265358979323846f;
        position.x = player.x + std::cos(angle) * 250.0f;
        position.y = player.y + std::sin(angle) * 250.0f;
    }
    float ground = 0;
    if (!environment->groundHeightAt ||
        !environment->groundHeightAt({position.x, position.y, 1000.0f}, ground) || !std::isfinite(ground)) return;
    position.z = std::max(position.z, ground + 20.0f) - originOffset[2];
    StorylandNativeTrafficActor actor;
    actor.vehicle = true;
    actor.node = actor.nextNode = UINT32_MAX;
    actor.position = position;
    actor.yaw = std::atan2(player.y - position.y, player.x - position.x) / radians;
    const auto placement = storylandMoveNativeBody(world, position, position, vehicleBody(vehicle, actor.yaw));
    if (!placement.clear) return;
    const auto body = vehicleBody(vehicle, actor.yaw);
    for (size_t other = 0; other < cars.size() && other < runtime.vehicles.size(); ++other) {
        const auto& existing = runtime.vehicles[other];
        if (existing.collisionEnabled && existing.visible &&
            storylandNativeVehicleBodiesOverlap(position, body, cars[other].position,
                vehicleBody(existing, cars[other].yaw))) return;
    }
    const size_t slot = cars.size();
    cars.push_back(actor);
    runtime.vehicles[slot] = std::move(vehicle);
    ++runtime.vehicleRespawns;
}

void storylandUpdatePlayTestVehicleEffects(StorylandPlayTestRuntime& runtime,
    const StorylandNativeTrafficActor& actor,StorylandRuntimeVehicle& vehicle,float seconds,
    const StorylandNativeWorld* world) {
    if(runtime.paused||runtime.pauseMenu||!std::isfinite(seconds)||seconds<=0)return;
    vehicleRunningEffectsImpl(runtime,actor,vehicle,std::min(seconds,.1f),world);
}

bool storylandVehicleBodyWrecked(const StorylandPlayTestRuntime& runtime,size_t index) {
    const auto& vehicle=runtime.vehicles[index];
    if(vehicle.wrecked)return true;
    if(!runtime.missionEnvironment)return false;
    const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
    return found!=runtime.missionEnvironment->missionVehicles.end()&&found->second.scriptStatus==5;
}

bool storylandVehicleBodyAbandoned(const StorylandPlayTestRuntime& runtime,size_t index) {
    const auto& vehicle=runtime.vehicles[index];
    if(vehicle.wrecked)return true;
    const bool passengerExit=runtime.vehicleAction==StorylandVehicleAction::Exit&&
        runtime.playerVehicleSeat>=0&&int(index)==runtime.transitionVehicle;
    const bool movingEntry=storylandPlayerSeekingVehicle(runtime,index)&&
        scriptVehicleHasDriver(runtime,vehicle);
    if((int(index)==runtime.occupiedVehicle&&runtime.playerVehicleSeat<0)||
        (int(index)==runtime.transitionVehicle&&!passengerExit&&!movingEntry)||
        int(index)==storylandRemoteVehicleSlot(runtime)||vehicle.coopControlled)return false;
    if(runtime.missionEnvironment) {
        const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
        if(found!=runtime.missionEnvironment->missionVehicles.end()) {
            const auto status=found->second.scriptStatus;
            if(status==4||status==5)return true;
            if(status==0||status==2||status==3||status==13)return false;
        }
    }
    return vehicle.parked||(!vehicle.hasDriver&&!vehicle.missionDriver);
}

static void updatePedestrianSnowFootprints(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const std::vector<StorylandNativeTrafficActor>& actors,
    const StorylandNativePoint& player) {
    const bool exterior=runtime.cheats.christmas&&runtime.visibleArea==0&&
        (!runtime.missionEnvironment||!runtime.missionEnvironment->cutscene.playing);
    for(size_t index=0;index<actors.size()&&index<runtime.pedestrians.size();++index) {
        auto& ped=runtime.pedestrians[index];
        const auto& actor=actors[index];
        const bool walking=exterior&&ped.scriptHandle<0&&ped.health>0&&
            ped.state!=StorylandPedState::Dead&&!ped.water.active&&!ped.bulletReaction.knockdown&&
            !ped.serviceVehicleIdentity&&std::hypot(actor.position.x-player.x,actor.position.y-player.y)<70;
        storylandUpdateSnowFootsteps(runtime.snowFootprints,ped.snowFootsteps,world,
            actor.position,actor.yaw,walking);
    }
    if(!runtime.missionEnvironment)return;
    for(const auto& entry:runtime.missionEnvironment->missionCharacters) {
        const auto found=runtime.missionCombat.find(entry.first);
        if(found==runtime.missionCombat.end())continue;
        const auto& character=entry.second;
        auto& state=found->second;
        const bool walking=exterior&&character.alive&&character.health>0&&character.visible&&
            !character.removeFromWorld&&!character.attached&&!character.positionFrozen&&
            character.collisionEnabled&&character.vehicle<0&&(!runtime.crime.vcs||state.grounded)&&!state.water.active&&
            !state.bulletReaction.knockdown&&
            std::hypot(character.x-player.x,character.y-player.y)<70;
        storylandUpdateSnowFootsteps(runtime.snowFootprints,state.snowFootsteps,world,
            {character.x,character.y,character.z},character.heading+90,walking);
    }
}

void storylandUpdatePlayTestTraffic(StorylandPlayTestRuntime& runtime,const StorylandNativePaths& paths,
    std::vector<StorylandNativeTrafficActor>& pedestrians,std::vector<StorylandNativeTrafficActor>& cars,
    const StorylandNativePoint& player,float seconds,const StorylandNativeWorld* world) {
    if(!runtime.vehiclePhysicsError.empty()||runtime.paused||runtime.pauseMenu||
        !std::isfinite(seconds)||seconds<=0)return;
    for(auto& vehicle:runtime.vehicles)storylandUpdateIvHandling(vehicle,runtime.cheats.ivHandling);
    for(size_t index=0;index<cars.size()&&index<runtime.vehicles.size();++index) {
        const auto& position=cars[index].position;
        runtime.vehicles[index].scriptTravel.begin({position.x,position.y,position.z});
    }
    if(!world||!paths.vcs)for(auto& ped:runtime.pedestrians) {
        storylandClearVcsMedicTask(ped);
        storylandClearVcsFirefighterTask(ped);
    }
    const bool rubbishAllowed=world && runtime.visibleArea==0 && !runtime.playerWater.active &&
        (!runtime.missionEnvironment || (runtime.missionEnvironment->rubbishEnabled &&
                                          !runtime.missionEnvironment->cutscene.playing));
    const auto rubbishGround=[&](const StorylandNativePoint& position,float& height) {
        if(!world)return false;
        uint8_t surface=0;
        StorylandNativePoint normal{};
        const StorylandNativePoint top{position.x,position.y,position.z+5.0f};
        const StorylandNativePoint bottom{position.x,position.y,position.z-5.0f};
        const float hit=storylandTraceNativeGround(*world,top,bottom,surface,&normal);
        if(!std::isfinite(hit)||hit<0.0f||hit>=1.0f||!std::isfinite(normal.z)||normal.z<.75f)return false;
        height=top.z+(bottom.z-top.z)*hit;
        float waterHeight=0.0f;
        if(storylandNativeWaterHeight(*world,position.x,position.y,waterHeight)&&
           waterHeight>height+.02f)return false;
        return std::isfinite(height);
    };
    storylandUpdateRubbishRuntime(runtime,cars,player,seconds,rubbishAllowed,rubbishGround);
    ++runtime.fallenWorldFrame;
    if(world)storylandUpdateFallenWorld(runtime,paths,*world,pedestrians,cars);
    for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
        const auto& vehicle=runtime.vehicles[slot];
        if(vehicle.pendingCrewModel>=0||std::any_of(vehicle.pendingAdditionalCrew.begin(),
            vehicle.pendingAdditionalCrew.end(),[](const auto& crew){return crew.model>=0;}))
            storylandRestorePendingVcsCrew(runtime,pedestrians,cars,slot);
    }
    if(world&&paths.vcs) {
        storylandUpdateVcsAmbientHelicopter(runtime,cars,player,*world);
        storylandUpdateVcsPoliceHelicopter(runtime,cars,player,*world,seconds);
        storylandDispatchVcsFireEngine(runtime,*world,paths,pedestrians,cars,player);
        storylandDispatchVcsAmbulance(runtime,*world,paths,pedestrians,cars,player);
        for(size_t slot=0;slot<cars.size()&&slot<runtime.vehicles.size();++slot) {
            auto& vehicle=runtime.vehicles[slot];
            if(vehicle.pendingCrewModel>=0)continue;
            if(!vehicle.serviceAutopilot||!vehicle.hasDriver||vehicle.serviceCrewIdentity)continue;
            const auto model=vehicle.nativeDefinition.modelId;
            if(model==194||model==227)
                storylandCreateVcsAmbientPassenger(runtime,pedestrians,cars,slot,vehicle.driverModel,model==194?0:1);
        }
    }
    const float dt=std::min(seconds,0.1f);
    const bool cinematic=runtime.missionEnvironment&&runtime.missionEnvironment->cutscene.playing;
    for(auto& ped:runtime.pedestrians) {
        if(cinematic)ped.contact.clear();
        else storylandAdvancePedContact(ped.contact,dt);
    }
    for(auto& item:runtime.missionCombat) {
        if(cinematic)item.second.contact.clear();
        else storylandAdvancePedContact(item.second.contact,dt);
    }
    runtime.pedestrianContactPlayerVelocity={};
    if(runtime.statisticsPositionValid&&runtime.occupiedVehicle<0) {
        const float x=player.x-runtime.statisticsPosition.x,y=player.y-runtime.statisticsPosition.y;
        if(std::hypot(x,y)<=dt*15.0f)
            runtime.pedestrianContactPlayerVelocity={x/dt,y/dt,0};
    }
    storylandUpdateScriptVehicleSystems(runtime,cars,dt);
    if(!runtime.vehiclePhysicsError.empty())return;
    if(runtime.statisticsPositionValid&&runtime.health>0&&runtime.debugMovement==StorylandDebugMovement::Walking) {
        const float travelled=distance(player,runtime.statisticsPosition);
        // Ignore teleports and script warps rather than crediting them as travel.
        const char* statistic="DistanceTravelledOnFoot";
        if(runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<runtime.vehicles.size()) {
            const auto& definition=runtime.vehicles[size_t(runtime.occupiedVehicle)].nativeDefinition;
            statistic=definition.domain==StorylandVehicleDomain::Water?"DistanceTravelledByBoat":
                definition.twoWheels()?"DistanceTravelledByBike":"DistanceTravelledByCar";
        }
        if(travelled<100.0f*dt+1.0f)runtime.statistics[statistic]+=travelled;
    }
    runtime.statisticsPosition=player;runtime.statisticsPositionValid=true;
    runtime.radioPopupTime=std::max(0.0f,runtime.radioPopupTime-dt);
    runtime.radioCarousel.advance(dt);
    const double clockSeconds=runtime.missionEnvironment?
        double(runtime.missionEnvironment->nativeFrameMilliseconds)*.001:double(dt);
    runtime.trafficClockRemainder+=double(std::llround(double(clockSeconds)*1000000))*.001;
    const auto clockAdvance=uint32_t(runtime.trafficClockRemainder);
    runtime.trafficClockMilliseconds+=clockAdvance;runtime.trafficClockRemainder-=clockAdvance;
    runtime.elapsed+=clockSeconds;
    const auto* planeEnvironment = runtime.missionEnvironment;
    const bool planeExterior = runtime.extendedAndSaFeatures && runtime.visibleArea == 0 &&
        (!planeEnvironment || (!planeEnvironment->cutscene.playing && !planeEnvironment->camera.active));
    StorylandAmbientPlanes::Visibility planeVisibility;
    if (planeEnvironment && planeEnvironment->sphereOnScreen) {
        planeVisibility = [planeEnvironment](const StorylandNativePoint& point, float radius) {
            return planeEnvironment->sphereOnScreen({point.x, point.y, point.z}, radius);
        };
    }
    StorylandAmbientPlanes::advance(runtime.ambientPlanes, world, player, clockSeconds,
        planeExterior, planeVisibility);
    StorylandDismemberment::advance(runtime, world, dt);
    runtime.snowFootprints.advance(float(clockSeconds),runtime.cheats.christmas);
    if(!runtime.crime.vcs&&clockSeconds>0)runtime.lcsHud.advanceMoney(runtime.money);
    storylandUpdateMilitaryResponse(runtime,world,player);
    for(auto& skid:runtime.roadSkids)skid.remaining-=dt;
    runtime.roadSkids.erase(std::remove_if(runtime.roadSkids.begin(),runtime.roadSkids.end(),
        [](const auto& skid){return skid.remaining<=0;}),runtime.roadSkids.end());
    storylandUpdateRoadSkidTrails(runtime.roadSkidTrails,runtime.trafficClockMilliseconds);
    storylandAdvanceClockSeconds(runtime,clockSeconds);
    runtime.respawnFade=std::max(0.0f,runtime.respawnFade-dt);
    if(runtime.weaponBuybackAvailable&&std::hypot(player.x-runtime.weaponBuybackPosition.x,
        player.y-runtime.weaponBuybackPosition.y,player.z-runtime.weaponBuybackPosition.z)>30.0f) {
        runtime.weaponBuybackAvailable=false;
        runtime.confiscatedWeapons.clear();
    }
    if (runtime.health<=0) runtime.playerDeathTime+=dt;
    else {
        runtime.playerDeathTime=0;runtime.playerDeath={};
        if (runtime.playerDismemberment.removedMask) runtime.playerDismemberment = {};
    }
    runtime.vehicleContactPairsThisFrame.clear();
    for(size_t index=0;index<runtime.vehicles.size();++index) {
        auto& vehicle=runtime.vehicles[index];
        vehicle.nativeVerticalDrift=0;
        if(index<cars.size())flushVehicleTyreBursts(runtime,vehicle,cars[index],index);
        // Static collision runs before passive driving. Establish its native
        // status now so an unattended bike receives abandoned-body restitution.
        vehicle.abandonedBody=storylandVehicleBodyAbandoned(runtime,index);
        if(!vehicle.abandonedBody)vehicle.nativeRest={};
        if(runtime.missionEnvironment) {
            const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
            if(found!=runtime.missionEnvironment->missionVehicles.end()&&found->second.movedByScript)
                vehicle.nativeRest={};
        }
        vehicle.roadContactDeltaSpeed=0;
        vehicle.hitStaticWallThisFrame=false;
        vehicle.vcsJetSkiContactImpulse=0;vehicle.vcsJetSkiContactNormal={};
        vehicle.bikeTyreAcceleration=0;vehicle.bikeTyreAccelerationWorld={};
        vehicle.bikeBeingPickedUp=false;
    }
    if(runtime.transitionVehicle>=0&&size_t(runtime.transitionVehicle)<runtime.vehicles.size()&&
        (runtime.vehicleAction==StorylandVehicleAction::Enter||runtime.vehicleAction==StorylandVehicleAction::Hijack))
        runtime.vehicles[size_t(runtime.transitionVehicle)].bikeBeingPickedUp=true;
    // Exit anchors are attached to the vehicle, including movement caused by
    // the penetration and vehicle-pair recovery that runs at the start of a
    // traffic tick.  Snapshot before those corrections, not after them.
    const int32_t exitTrackedSlot=runtime.vehicleAction==StorylandVehicleAction::Exit?
        runtime.transitionVehicle:-1;
    const bool trackExitActor=exitTrackedSlot>=0&&size_t(exitTrackedSlot)<cars.size()&&
        size_t(exitTrackedSlot)<runtime.vehicles.size();
    const StorylandNativePoint exitPositionBefore=trackExitActor?
        cars[size_t(exitTrackedSlot)].position:StorylandNativePoint{};
    const float exitYawBefore=trackExitActor?cars[size_t(exitTrackedSlot)].yaw:0.0f;
    const bool trackExitSuspension=trackExitActor&&!cars[size_t(exitTrackedSlot)].water&&
        runtime.vehicles[size_t(exitTrackedSlot)].nativeDefinition.domain==StorylandVehicleDomain::Road&&
        runtime.vehicles[size_t(exitTrackedSlot)].nativeDefinition.hasNativeSuspension;
    const float exitSuspensionBefore=trackExitSuspension?
        runtime.vehicles[size_t(exitTrackedSlot)].suspension:0.0f;
    if(trackExitActor&&runtime.vehicles[size_t(exitTrackedSlot)].nativeDefinition.domain==
        StorylandVehicleDomain::Road) {
        runtime.exitSeparationVehicleSlot=exitTrackedSlot;
        runtime.exitSeparationVehicleIdentity=storylandVehicleContactIdentity(runtime,size_t(exitTrackedSlot));
    }
    int32_t exitSeparationSlot=runtime.exitSeparationVehicleSlot;
    if(exitSeparationSlot<0||size_t(exitSeparationSlot)>=cars.size()||
        size_t(exitSeparationSlot)>=runtime.vehicles.size()||
        !runtime.exitSeparationVehicleIdentity||
        runtime.vehicles[size_t(exitSeparationSlot)].pedestrianSweep.identity!=runtime.exitSeparationVehicleIdentity||
        runtime.vehicles[size_t(exitSeparationSlot)].pedestrianSweep.model!=
            runtime.vehicles[size_t(exitSeparationSlot)].nativeDefinition.modelId) {
        exitSeparationSlot=-1;
        runtime.exitSeparationVehicleSlot=-1;
        runtime.exitSeparationVehicleIdentity=0;
    }
    // Both pair-recovery passes draw from the same budget for this tick.
    float exitSeparationRemaining=exitSeparationSlot>=0?dt:0.0f;
    if(world)for(size_t i=0;i<cars.size()&&i<runtime.vehicles.size();++i) {
        runtime.vehicles[i].bodyContact=false;
        if(!scriptVehicleFrozen(runtime,runtime.vehicles[i]) && runtime.vehicles[i].nativeDefinition.domain != StorylandVehicleDomain::Air)
            recoverVehicle(*world,cars[i],runtime.vehicles[i],dt,&runtime,int32_t(i));
    }
    separateVehiclePairs(runtime,cars,world,dt,exitSeparationSlot,
        exitSeparationSlot>=0?&exitSeparationRemaining:nullptr);
    const auto carPositions=cars;
    std::vector<StorylandRoadTraffic::FollowingVehicle> trafficObservations;
    trafficObservations.reserve(std::min(carPositions.size(),runtime.vehicles.size()));
    for(size_t index=0;index<carPositions.size()&&index<runtime.vehicles.size();++index) {
        const auto& actor=carPositions[index];
        const auto& vehicle=runtime.vehicles[index];
        trafficObservations.push_back({actor.position.x,actor.position.y,actor.position.z,
            actor.yaw*radians,vehicle.speed,vehicle.lateralSpeed,vehicle.halfLength,vehicle.halfWidth,
            actor.water,vehicle.craneCarried,vehicle.convoy,vehicle.collisionEnabled});
    }
    for(size_t index=0;index<cars.size()&&index<runtime.vehicles.size();++index) {
        auto& actor=cars[index];auto& vehicle=runtime.vehicles[index];
        vehicle.editorAiTargetSpeedValid=false;
        vehicle.editorSteeringSupported=false;
        vehicle.editorTrafficAhead=false;
        vehicle.editorPedestrianAhead=false;
        if((int(index)==runtime.occupiedVehicle&&runtime.playerVehicleSeat<0)||
            int(index)==storylandRemoteVehicleSlot(runtime))vehicle.vcsTrafficRail.active=false;
        if(!vehicle.coopControlled&&storylandVehicleExplosionDue(vehicle,actor.water,dt,
            storylandVehicleHasAttachedScriptFire(runtime,vehicle),
            runtime.waterIsLava&&world&&world->waterEnabled))
            storylandDetonatePlayTestVehicle(runtime,world,cars,pedestrians,player,index);
        if (vehicle.coopControlled||vehicle.psychicControlled) {
            storylandUpdatePlayTestVehicleEffects(runtime, actor, vehicle, dt, world);
            continue;
        }
        if(runtime.missionEnvironment) {
            const auto& mission=*runtime.missionEnvironment;
            if(vehicleAttachedToRope(runtime,vehicle))continue;
            if(vehicle.scriptHandle>=0&&mission.remoteVehicle==vehicle.scriptHandle)continue;
        }
        const bool playerHelicopter=storylandVcsPlayerHelicopter(runtime,vehicle,index);
        const bool nativeHovercraft=storylandVcsHovercraftPhysical(runtime,vehicle,index);
        if (!playerHelicopter&&!nativeHovercraft&&(vehicle.nativeDefinition.domain != StorylandVehicleDomain::Air ||
            (!vehicle.aiActive && !vehicle.heliCrashing))) storylandStepVehicleScriptPhysics(vehicle, actor, dt);
        vehicle.traction = std::max(0.0f, vehicle.nativeDefinition.traction * vehicle.tractionMultiplier) *
            storylandVehicleTyreGrip(vehicle);
        vehicle.displacedDriverTime = std::max(0.0f,vehicle.displacedDriverTime-dt);
        vehicle.headlightsOn=!vehicle.craneCarried&&storylandVehicleLampsRequired(runtime,vehicle)&&vehicle.health>0&&
            (!vehicle.parked||int(index)==runtime.occupiedVehicle);
        storylandAdvanceVehicleAlarm(runtime, vehicle, actor, index, clockAdvance);
        vehicle.waitingForSignal=false;
        const bool hasDriver=vehicle.hasDriver||vehicle.missionDriver;
        StorylandMissionEnvironment::VehicleScriptState* scripted=nullptr;
        if(runtime.missionEnvironment) {
            const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
            if(found!=runtime.missionEnvironment->missionVehicles.end())scripted=&found->second;
        }
        // Service cars remain ambient, but use the same physical destination
        // solver as other routed vehicles. Drop the task on ownership changes.
        if(vehicle.serviceAutopilot) {
            const bool transferred=vehicle.scriptHandle>=0||vehicle.coopControlled||
                int(index)==runtime.occupiedVehicle||int(index)==runtime.transitionVehicle;
            if(transferred) {
                // The new owner may already have installed a task or siren.
                vehicle.serviceAutopilot.reset();
                storylandInvalidateVehicleDestinationRoute(actor);
            } else if(!paths.vcs||(!vehicle.hasDriver&&!vehicle.serviceAutopilot->arrived)||
                vehicle.health<=0||vehicle.wrecked) {
                storylandCancelVcsServiceVehicle(runtime,cars,index);
            } else if(!scripted&&!vehicle.serviceAutopilot->arrived)
                scripted=&vehicle.serviceAutopilot->task;
        }
        const bool ignoreDisabledRoads=paths.vcs&&runtime.missionEnvironment&&
            runtime.missionEnvironment->vcsVehicleFlag28.count(vehicle.scriptHandle)!=0;
        if(scriptVehicleFrozen(runtime,vehicle)) {
            stopFrozenVehicle(vehicle);
            if(scripted)scripted->speed=0;
            if(vehicle.craneCarried) {
                vehicle.throttle=0;vehicle.longitudinalAcceleration=0;
                vehicle.wheelContacts={};vehicle.suspensionAnchorValid=false;vehicle.grounded=false;
            }
            storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);continue;
        }
        if(!paths.vcs&&world&&actor.water&&lcsScriptBoatPhysics(vehicle,scripted)&&
            int(index)!=runtime.transitionVehicle&&int(index)!=storylandRemoteVehicleSlot(runtime)) {
            advanceLcsScriptBoat(runtime,*world,actor,vehicle,*scripted,carPositions,index,dt);
            storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);continue;
        }
        if(!paths.vcs&&world&&actor.water&&lcsBoatPhysicsAvailable(vehicle)&&!vehicle.boatAnchored&&
            (vehicle.parked||!hasDriver||vehicle.health<=0)&&int(index)!=runtime.occupiedVehicle&&
            int(index)!=runtime.transitionVehicle&&int(index)!=storylandRemoteVehicleSlot(runtime)) {
            const bool parked=vehicle.parked;
            auto control=scripted?*scripted:StorylandMissionEnvironment::VehicleScriptState{};
            control.autoPilotMission=0;control.engineOn=vehicle.engineOn;
            advanceLcsScriptBoat(runtime,*world,actor,vehicle,control,carPositions,index,dt);
            vehicle.parked=parked;
            if(scripted) {
                scripted->x=actor.position.x;scripted->y=actor.position.y;scripted->z=actor.position.z;
                scripted->heading=actor.yaw-90;scripted->speed=vehicle.speed;
                scripted->boatAnchored=false;scripted->boatAnchorHeading=10000;
            }
            storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);continue;
        }
        if(!paths.vcs&&actor.water) {
            // CBoat::ProcessControl clears anchoring for player/simple/physics
            // boats. Abandoned and wrecked boats retain the authored anchor.
            if(int(index)==runtime.occupiedVehicle||!vehicle.parked) {
                vehicle.boatAnchored=false;vehicle.boatAnchorHeading=10000.0f;
            }
            if(vehicle.boatAnchored) {
                vehicle.speed=0;vehicle.lateralSpeed=0;
                if(vehicle.boatAnchorHeading==10000.0f)vehicle.boatAnchorHeading=actor.yaw;
                else actor.yaw=vehicle.boatAnchorHeading;
            } else if(vehicle.parked&&int(index)!=runtime.occupiedVehicle) {
                // Released boats retain their horizontal momentum; the water
                // integrator supplies buoyancy and resistance independently.
                auto next=actor.position;
                const float angle=actor.yaw*radians;
                next.x+=(std::cos(angle)*vehicle.speed-std::sin(angle)*vehicle.lateralSpeed)*dt;
                next.y+=(std::sin(angle)*vehicle.speed+std::cos(angle)*vehicle.lateralSpeed)*dt;
                if(!world||storylandNativeWaterSegment(*world,actor.position,next)) {
                    const auto moved=world?storylandMoveNativeBody(*world,actor.position,next,vehicleBody(vehicle,actor.yaw)):
                        StorylandNativeMoveResult{};
                    if(!world)actor.position=next;
                    else if(moved.clear)actor.position=moved.position;
                    else {vehicle.speed=0;vehicle.lateralSpeed=0;}
                    actor.yaw+=vehicle.yawVelocity*dt;
                } else {vehicle.speed=0;vehicle.lateralSpeed=0;}
            }
            if(scripted) {
                scripted->boatAnchored=vehicle.boatAnchored;
                scripted->boatAnchorHeading=vehicle.boatAnchorHeading;
            }
        }
        if (vehicle.nativeDefinition.domain == StorylandVehicleDomain::Air) {
            if(nativeHovercraft) {
                if(!world) {
                    runtime.vehiclePhysicsError="The hovercraft needs the loaded map collision shapes.";
                    return;
                }
                if(!storylandAdvanceVcsHovercraft(runtime,vehicle,actor,*world,index,dt,
                    runtime.vehiclePhysicsError))return;
                storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);
                continue;
            }
            if(playerHelicopter) {
                if(!world) {
                    runtime.vehiclePhysicsError="The helicopter needs the loaded map collision shapes.";
                    return;
                }
                if(!storylandAdvanceVcsPlayerHelicopter(runtime,vehicle,actor,*world,dt,
                    runtime.vehiclePhysicsError))return;
                storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);
                continue;
            }
            const bool crashed = storylandAdvanceVehicleFlight(runtime, vehicle, actor, world, dt);
            if (crashed) {
                storylandDetonatePlayTestVehicle(runtime,world,cars,pedestrians,player,index);
            }
            continue;
        }
        if (vehicle.boatAnchored&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Water) {
            vehicle.speed = 0;
            vehicle.lateralSpeed = 0;
            vehicle.throttle = 0;
        }
        const bool passengerExit=runtime.vehicleAction==StorylandVehicleAction::Exit&&
            runtime.playerVehicleSeat>=0&&int(index)==runtime.transitionVehicle;
        const bool movingEntryTarget=storylandPlayerSeekingVehicle(runtime,index)&&scriptVehicleHasDriver(runtime,vehicle);
        const bool controlled=(int(index)==runtime.occupiedVehicle&&runtime.playerVehicleSeat<0)||
            (int(index)==runtime.transitionVehicle&&!passengerExit&&!movingEntryTarget)||
            int(index)==storylandRemoteVehicleSlot(runtime);
        storylandUpdatePoliceVehicleRoutine(runtime,world,cars,pedestrians,index,player,dt,controlled);
        const bool driverExiting=runtime.vehicleAction==StorylandVehicleAction::Exit&&
            int(index)==runtime.transitionVehicle&&runtime.playerVehicleSeat<0;
        const bool scriptedPassive=scripted&&(scripted->scriptStatus==4||scripted->scriptStatus==5||
            scripted->scriptStatus==13);
        const bool scriptedPhysics=scripted&&(scripted->scriptStatus==2||scripted->scriptStatus==3);
        const bool passiveRoad=world&&!actor.water&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&
            vehicle.nativeHandling&&vehicle.nativeDefinition.hasNativeSuspension&&
            (driverExiting||(!controlled&&(scriptedPassive||
                (!scriptedPhysics&&(vehicle.parked||!hasDriver||vehicle.wrecked)))));
        if(passiveRoad) {
            const auto status=driverExiting||(scripted&&scripted->scriptStatus==13)?
                StorylandPassiveVehicleStatus::PlayerDisabled:
                vehicle.wrecked||(scripted&&scripted->scriptStatus==5)?
                    StorylandPassiveVehicleStatus::Wrecked:StorylandPassiveVehicleStatus::Abandoned;
            const bool driverMustBrake=driverExiting&&
                runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit;
            advancePassiveRoadVehicle(runtime,vehicle,actor,*world,paths,status,driverMustBrake,dt);
            if(scripted) {
                scripted->x=actor.position.x;scripted->y=actor.position.y;scripted->z=actor.position.z;
                scripted->heading=actor.yaw-90.0f;scripted->speed=vehicle.speed;
                scripted->movedByScript=false;
            }
            storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);
            continue;
        }
        if(world&&driverExiting&&!actor.water&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road) {
            const bool normal=runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit;
            releaseVehicleDriverInput(vehicle);
            vehicle.braking=normal;vehicle.handbrake=normal;
            settleRoadVehicle(vehicle,actor,*world,paths,dt,runtime.gravity);
            if(scripted) {
                scripted->x=actor.position.x;scripted->y=actor.position.y;scripted->z=actor.position.z;
                scripted->heading=actor.yaw-90.0f;scripted->speed=vehicle.speed;
                scripted->movedByScript=false;
            }
            storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);
            continue;
        }
        const bool nativeTargetedMission=paths.vcs&&scripted&&vehicle.aiActive&&
            (vehicle.aiMission==16||vehicle.aiMission==18||vehicle.aiMission==19);
        const bool physicalReverseFrame=paths.vcs&&scripted&&scripted->temporaryAction==2&&
            (scripted->drivingToTarget||nativeTargetedMission)&&!controlled&&world&&!actor.water&&vehicle.health>0&&
            !vehicle.water.engineFlooded&&vehicle.nativeHandling&&vehicle.nativeDefinition.hasNativeSuspension&&
            vehicle.nativeDefinition.collision&&(nativeTargetedMission||vehicle.aiMission==8||vehicle.aiMission==12||
                ((vehicle.aiMission==9||vehicle.aiMission==13)&&
                    (vehicle.drivingStyle==2||vehicle.drivingStyle==3)));
        if(scripted&&scripted->temporaryAction!=0&&!physicalReverseFrame&&runtime.missionEnvironment&&
            int32_t(runtime.missionEnvironment->gameMilliseconds-scripted->temporaryActionUntil)>0) {
            if(paths.vcs&&scripted->temporaryAction==5)vehicle.handbrake=false;
            scripted->temporaryAction=0;
        }
        const bool temporaryHandbrake=paths.vcs&&scripted&&scripted->temporaryAction==5;
        if(temporaryHandbrake&&!controlled&&world&&!actor.water&&
            vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road) {
            vehicle.steeringAngle=0;vehicle.steeringInput=0;vehicle.steeringInputValid=true;
            vehicle.handbrake=true;vehicle.throttle=0;vehicle.braking=false;
            const bool nativeTyres=vehicle.nativeHandling&&vehicle.nativeDefinition.hasNativeSuspension;
            if(nativeTyres) {
                if(!vehicle.contactsValid)updateVehicleWheelContacts(vehicle,actor,*world,0);
                const float wetRoads=storylandNativeWetRoads(runtime.missionEnvironment->weatherState);
                applyVehicleTyreForces(vehicle,actor,0,0,wetRoads,dt,false,false,
                    runtime.missionEnvironment->controllerMode,runtime.cheats.christmas);
            }
            settleRoadVehicle(vehicle,actor,*world,paths,dt,runtime.gravity,!nativeTyres);
            scripted->x=actor.position.x;scripted->y=actor.position.y;scripted->z=actor.position.z;
            scripted->heading=actor.yaw-90;scripted->speed=vehicle.speed;
            scripted->movedByScript=false;
            storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);
            continue;
        }
        const bool temporaryForward=scripted&&scripted->temporaryAction==8;
        const bool scriptDriven=scripted&&scripted->drivingToTarget&&!temporaryForward;
        if(paths.vcs&&scriptDriven&&scripted->boatAutopilot&&actor.water&&!controlled&&
            !vehicle.boatAnchored&&vehicle.health>0&&!vehicle.water.engineFlooded&&world) {
            if(!storylandVcsBoatPropulsionAvailable(vehicle.nativeDefinition)||
                !std::isfinite(vehicle.mass)||vehicle.mass<=0||
                !std::isfinite(vehicle.turnMassMultiplier)||vehicle.turnMassMultiplier<=0||
                !std::isfinite(vehicle.nativeDefinition.turnMass)||vehicle.nativeDefinition.turnMass<=0) {
                runtime.vehiclePhysicsError="The scripted boat needs its native handling and collision model.";
                return;
            }
            advanceVcsScriptBoat(runtime,*world,actor,vehicle,*scripted,carPositions,index,dt);
            if(!runtime.vehiclePhysicsError.empty())return;
            storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);
            continue;
        }
        const bool routeDriven=scriptDriven&&!controlled&&!actor.water&&
            vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&vehicle.health>0&&
            !vehicle.water.engineFlooded;
        const bool accurateRoute=paths.vcs&&scriptDriven&&
            (scripted->aiMission==12||scripted->aiMission==13);
        const float destinationRadius=vehicle.serviceAutopilot?
            vehicle.serviceAutopilot->arrivalRadius:(accurateRoute?1.0f:3.0f);
        if (!routeDriven&&!vehicle.policePursuing&&actor.destinationRouteValid) {
            actor.destinationRouteValid=false;
            actor.destinationRouteFinished=false;
            actor.destinationRoute.clear();
        }
        if(world&&!controlled&&!scriptDriven&&!temporaryForward&&
            (vehicle.parked||!hasDriver||vehicle.health<=0||vehicle.water.engineFlooded)) {
            if(actor.water)applyVehicleWater(vehicle,actor.position,*world,dt,runtime.gravity,true,actor.yaw);
            else settleRoadVehicle(vehicle,actor,*world,paths,dt,runtime.gravity);
        }
        storylandUpdatePlayTestVehicleEffects(runtime,actor,vehicle,dt,world);
        if (routeDriven) {
            const StorylandNativePoint destination{scripted->targetX,scripted->targetY,scripted->targetZ};
            if(paths.vcs&&scripted->autoPilotRoutePending) {
                storylandInvalidateVehicleDestinationRoute(actor);
                scripted->autoPilotRoutePending=false;
            }
            const bool reached=paths.vcs?
                std::hypot(actor.position.x-destination.x,actor.position.y-destination.y)<destinationRadius:
                storylandVehicleDestinationReached(actor.position,destination);
            if (reached) {
                scripted->drivingToTarget=false;
                scripted->movedByScript=false;
                scripted->speed=0;
                if(paths.vcs) {
                    vehicle.aiMission=scripted->aiMission=0;
                    scripted->temporaryAction=0;
                }
                vehicle.speed=0;
                vehicle.parked=true;
                vehicle.braking=true;
                vehicle.throttle=0;
                if(vehicle.serviceAutopilot) {
                    vehicle.siren=false;
                    vehicle.serviceAutopilot->arrived=true;
                }
                continue;
            }
            const auto* roadChanges=runtime.missionEnvironment?&runtime.missionEnvironment->roadChanges:nullptr;
            const uint64_t roadRevision=storylandVehicleRoadRevision(roadChanges,ignoreDisabledRoads);
            if(paths.vcs&&actor.destinationRouteValid&&actor.destinationRouteFinished&&
                actor.destinationRoute.empty()&&(runtime.fallenWorldFrame&7u)==0&&
                std::hypot(destination.x-actor.position.x,destination.y-actor.position.y)>
                    float(vehicle.straightLineDistance)+5.0f)
                actor.destinationRouteValid=false;
            const bool sameRequest=actor.destinationRouteValid==false &&
                storylandVehicleRouteDistance(destination,actor.destinationRouteTarget)<=0.25f &&
                actor.destinationRoadRevision==roadRevision &&
                actor.destinationAvoidLevelTransitions==vehicle.avoidLevelTransitions;
            const bool retryLater=sameRequest&&actor.destinationRetryAfter>runtime.elapsed;
            if (retryLater || !storylandPrepareVehicleDestinationRoute(paths,actor,destination,
                world?&world->zones:nullptr,vehicle.avoidLevelTransitions,roadChanges,
                vehicle.straightLineDistance,ignoreDisabledRoads)) {
                actor.destinationRouteTarget=destination;
                actor.destinationRoadRevision=roadRevision;
                actor.destinationAvoidLevelTransitions=vehicle.avoidLevelTransitions;
                if (!retryLater) actor.destinationRetryAfter=runtime.elapsed+1.0f;
                vehicle.speed=0;
                vehicle.braking=true;
                vehicle.throttle=0;
                continue;
            }
            actor.destinationRetryAfter=0;
            if(paths.vcs)vehicle.aiMission=scripted->aiMission=
                int8_t((accurateRoute?12:8)+(actor.destinationRouteFinished?1:0));
            vehicle.parked=false;
        } else if (scriptDriven) {
            if(!controlled&&!actor.water) {
                if(world)settleRoadVehicle(vehicle,actor,*world,paths,dt,runtime.gravity);
                scripted->z=actor.position.z;
            }
            continue;
        }
        if(controlled||(vehicle.parked&&!routeDriven&&!temporaryForward)||
            (!hasDriver&&!routeDriven&&!temporaryForward)||vehicle.health<=0||
            vehicle.water.engineFlooded||(actor.water&&vehicle.boatAnchored))continue;
        const bool missionStop=!temporaryForward&&!paths.vcs&&
            (vehicle.autoPilotMission==0||vehicle.autoPilotMission==10||vehicle.autoPilotMission==11);
        if(!paths.vcs&&vehicle.autoPilotMission>=0)vehicle.handbrake=missionStop;
        const int8_t drivingStyle=scripted?scripted->drivingStyle:vehicle.drivingStyle;
        const bool obeyLights=!vehicle.policePursuing&&!nativeTargetedMission&&
            (paths.vcs?vehicle.drivingStyle<=1&&vehicle.aiMission!=5:StorylandRoadTraffic::lcsObeysLights(drivingStyle));
        if (vehicle.aiActive &&
            (vehicle.aiMission == 0 || vehicle.aiMission == 10 || vehicle.aiMission == 11) &&
            !temporaryForward && !routeDriven) {
            vehicle.speed = approach(vehicle.speed, 0, vehicle.handlingBrake * dt);
            vehicle.braking = vehicle.speed > 0;
            if(world&&!actor.water)settleRoadVehicle(vehicle,actor,*world,paths,dt,runtime.gravity);
            continue;
        }
        float signalSpeedLimit=std::numeric_limits<float>::infinity();
        float hazardSpeedLimit=std::numeric_limits<float>::infinity();
        float target=routeDriven?std::max(0.0f,scripted->cruiseSpeed):8.0f;
        if(vehicle.editorSpeedOverride&&std::isfinite(vehicle.editorDesiredSpeed))
            target=std::max(0.0f,vehicle.editorDesiredSpeed);
        if(vehicle.policePursuing&&!actor.water)target=vehicle.policeRoutine.cruiseSpeed;
        float cruiseTarget=target;
        StorylandVcsVehicleSteering::RoadLink currentRoad, followingRoad;
        bool nativeRoadTyres=paths.vcs&&world&&routeDriven&&
            (vehicle.aiMission==8||vehicle.aiMission==12)&&vehicle.nativeHandling&&
            vehicle.nativeDefinition.hasNativeSuspension&&vehicle.nativeDefinition.collision;
        if(nativeRoadTyres) {
            nativeRoadTyres=storylandVcsRoadSteeringLinks(paths,actor,&world->zones,
                vehicle.avoidLevelTransitions,&runtime.missionEnvironment->roadChanges,
                vehicle.straightLineDistance,ignoreDisabledRoads,currentRoad,followingRoad);
            if(actor.destinationRouteFinished)
                vehicle.aiMission=scripted->aiMission=int8_t(accurateRoute?13:9);
        }
        const bool nativeDirectTyres=paths.vcs&&world&&
            (nativeTargetedMission||(routeDriven&&(vehicle.aiMission==9||vehicle.aiMission==13)&&
                (vehicle.drivingStyle==2||vehicle.drivingStyle==3)))&&
            vehicle.nativeHandling&&vehicle.nativeDefinition.hasNativeSuspension&&vehicle.nativeDefinition.collision;
        if(nativeTargetedMission&&!nativeDirectTyres) {
            runtime.vehiclePhysicsError="Vehicle driving controls need the handling settings, suspension, and collision shape.";
            return;
        }
        const bool nativeTyres=nativeDirectTyres||nativeRoadTyres;
        const bool physicalRoadVehicle=!actor.water&&
            vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road;
        const bool nativeRoadPhysics=world&&physicalRoadVehicle&&vehicle.nativeHandling&&
            usesNativeVehicleSuspension(vehicle.nativeDefinition)&&vehicle.nativeDefinition.collision;
        const bool physicalTyres=nativeTyres||nativeRoadPhysics;
        if(nativeRoadPhysics)vehicle.vcsTrafficRail.active=false;
        const StorylandMissionEnvironment::VehicleScriptState* scriptTask = nullptr;
        if (vehicle.aiActive && runtime.missionEnvironment) {
            const auto task = runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
            if (task != runtime.missionEnvironment->missionVehicles.end()) scriptTask = &task->second;
        }
        StorylandNativePoint blockTarget{};
        bool blockingVehicle = false;
        bool directBlock = false;
        const bool ramPlayer=paths.vcs&&scriptTask&&vehicle.aiMission==3;
        const bool interceptPlayer=paths.vcs&&scriptTask&&vehicle.aiMission==5;
        const bool holdPlayer=paths.vcs&&scriptTask&&vehicle.aiMission==6;
        const bool nativePlayerPursuit=ramPlayer||interceptPlayer||holdPlayer;
        if(nativePlayerPursuit) {
            blockTarget=player;
            auto velocity=runtime.pedestrianContactPlayerVelocity;
            if(runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<carPositions.size()&&
                size_t(runtime.occupiedVehicle)<runtime.vehicles.size()) {
                const size_t playerSlot=size_t(runtime.occupiedVehicle);
                const auto& playerCar=carPositions[playerSlot];
                const auto& playerVehicle=runtime.vehicles[playerSlot];
                const float angle=playerCar.yaw*radians;
                blockTarget=playerCar.position;
                velocity={std::cos(angle)*playerVehicle.speed-std::sin(angle)*playerVehicle.lateralSpeed,
                    std::sin(angle)*playerVehicle.speed+std::cos(angle)*playerVehicle.lateralSpeed,0};
            }
            if(interceptPlayer) {
                // Native 0x439928 leads by 60 simulation steps, with planar
                // velocity capped at 0.13 world units per native step.
                const float speed=std::hypot(velocity.x,velocity.y);
                const float scale=std::min(1.0f,.13f*StorylandVehicleStepsPerSecond/
                    std::max(.0001f,speed))*60.0f/StorylandVehicleStepsPerSecond;
                blockTarget.x+=velocity.x*scale;
                blockTarget.y+=velocity.y*scale;
                vehicle.drivingStyle=scripted->drivingStyle=2;
            }
            const float dx=blockTarget.x-actor.position.x,dy=blockTarget.y-actor.position.y;
            const float separationSquared=dx*dx+dy*dy;
            if(holdPlayer&&separationSquared>100.0f)
                vehicle.aiMission=scripted->aiMission=5;
            else if(interceptPlayer&&separationSquared<25.0f)
                vehicle.aiMission=scripted->aiMission=6;
            vehicle.handbrake=holdPlayer;
            blockingVehicle=true;
            directBlock=!holdPlayer;
            target=cruiseTarget=std::max(0.0f,scriptTask->cruiseSpeed);
        }
        if(vehicle.policePursuing&&vehicle.policeRoutine.target.valid) {
            blockTarget=vehicle.policeRoutine.target.position;
            blockingVehicle=true;
            const bool roadClear=world&&storylandTraceNativeSegment(*world,
                {actor.position.x,actor.position.y,actor.position.z+1.0f},
                {blockTarget.x,blockTarget.y,blockTarget.z+1.0f})>=.99f;
            directBlock=StorylandPoliceVehicle::closeMission(vehicle.policeRoutine.mission)&&roadClear;
            if(vehicle.policeRoutine.targetVisible&&
                vehicle.policeRoutine.mission==StorylandPoliceVehicle::Mission::BlockClose) {
                auto velocity=runtime.pedestrianContactPlayerVelocity;
                if(runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<cars.size()&&
                    size_t(runtime.occupiedVehicle)<runtime.vehicles.size()) {
                    const auto& other=runtime.vehicles[size_t(runtime.occupiedVehicle)];
                    const float yaw=cars[size_t(runtime.occupiedVehicle)].yaw*radians;
                    velocity={std::cos(yaw)*other.speed-std::sin(yaw)*other.lateralSpeed,
                        std::sin(yaw)*other.speed+std::cos(yaw)*other.lateralSpeed,0};
                }
                const float speed=std::hypot(velocity.x,velocity.y);
                const float scale=std::min(1.0f,.13f*StorylandVehicleStepsPerSecond/
                    std::max(.0001f,speed))*60.0f/StorylandVehicleStepsPerSecond;
                blockTarget.x+=velocity.x*scale;blockTarget.y+=velocity.y*scale;
            }
        }
        if (scriptTask && (vehicle.aiMission == 15 || (!paths.vcs && vehicle.aiMission == 16))) {
            const auto victim = runtime.missionEnvironment->missionVehicles.find(vehicle.aiTargetVehicle);
            if (victim != runtime.missionEnvironment->missionVehicles.end() && victim->second.alive && !victim->second.deleted) {
                const auto& other = victim->second;
                const float forward = (other.heading + 90) * radians;
                const float anticipation = vehicle.halfLength + 3 + std::max(0.0f, other.speed) * .8f;
                blockTarget = {other.x + std::cos(forward) * anticipation,
                    other.y + std::sin(forward) * anticipation, other.z};
                blockingVehicle = true;
                directBlock = vehicle.aiMission == 16 ||
                    distance(actor.position, blockTarget) <= float(vehicle.straightLineDistance);
            }
        }
        if (!paths.vcs && scriptTask && (vehicle.aiMission == 5 || vehicle.aiMission == 26)) {
            blockTarget = player; blockingVehicle = true; directBlock = true;
        }
        if(actor.node<paths.nodes.size()) {
            const auto& node=paths.nodes[actor.node];
            target=node.speedLimit==1?5.0f:node.speedLimit>=3?8.0f:6.5f;
            if (scriptTask) target = std::max(0.0f, scriptTask->cruiseSpeed);
            if (routeDriven) target=paths.vcs?std::max(0.0f,scripted->cruiseSpeed):
                scripted->cruiseSpeed>0?scripted->cruiseSpeed:5.0f;
            if(vehicle.editorSpeedOverride&&std::isfinite(vehicle.editorDesiredSpeed))
                target=std::max(0.0f,vehicle.editorDesiredSpeed);
            cruiseTarget=target;
            if(vehicle.policePursuing&&!actor.water)target=cruiseTarget=vehicle.policeRoutine.cruiseSpeed;
            for(const auto& link:node.links)if(obeyLights&&!actor.water&&!link.nativeLanes&&link.target==actor.nextNode&&link.trafficLight&&
                std::fmod(runtime.elapsed+float(actor.node%2)*12,24.0f)<10)hazardSpeedLimit=0;
            if (obeyLights && !actor.water) StorylandTrafficSignals::forApproachingLinks(paths, actor,
                [&](const StorylandNativePathLink& link, float remaining) {
                    if (!std::isfinite(remaining) || remaining <= 0.0f || remaining >= 8.0f ||
                        storylandRetailTrafficLight(link.signalGroup, runtime.trafficClockMilliseconds,
                            std::hypot(runtime.windVelocity.x, runtime.windVelocity.y),
                            runtime.trafficLightsForcedGreen, paths.vcs) == StorylandTrafficLight::Green)
                        return;
                    vehicle.waitingForSignal = true;
                    const float clearance = std::max(0.0f, remaining - vehicle.halfLength - .25f);
                    signalSpeedLimit = std::min(signalSpeedLimit, clearance / dt);
                    hazardSpeedLimit = std::min(hazardSpeedLimit, std::min(clearance / dt,
                        std::sqrt(2 * std::max(1.0f, vehicle.handlingBrake) * clearance)));
                });
        }
        const float forwardX=std::cos(actor.yaw*radians),forwardY=std::sin(actor.yaw*radians);
        const auto ahead=[&](StorylandNativePoint point,float limit) {
            const float dx=point.x-actor.position.x,dy=point.y-actor.position.y;
            return std::fabs(point.z-actor.position.z)<2.5f&&dx*forwardX+dy*forwardY>0&&
                std::fabs(-dx*forwardY+dy*forwardX)<vehicle.halfWidth+.9f&&distance(point,actor.position)<limit;
        };
        const float brakingDistance=vehicle.speed*vehicle.speed/std::max(2.0f,vehicle.handlingBrake*1.6f);
        const bool playerAhead = !ramPlayer&&runtime.occupiedVehicle<0&&
            ahead(player,vehicle.halfLength+1.0f+brakingDistance);
        bool trafficAhead = false;
        float followingSpeedLimit = std::numeric_limits<float>::infinity();
        const StorylandRoadTraffic::FollowingVehicle follower{actor.position.x,actor.position.y,
            actor.position.z,actor.yaw*radians,vehicle.speed,vehicle.lateralSpeed,
            vehicle.halfLength,vehicle.halfWidth,actor.water,vehicle.craneCarried,vehicle.convoy};
        for(size_t other=0;other<trafficObservations.size();++other) {
            const auto& lead=trafficObservations[other];
            if(other==index||(ramPlayer&&int(other)==runtime.occupiedVehicle)||lead.craneCarried||
                lead.water!=actor.water||(vehicle.convoy&&lead.convoy))continue;
            const auto limit=StorylandRoadTraffic::followingLimit(follower,lead,brakingDistance,
                vehicle.handlingBrake);
            if(!limit.ahead)continue;
            trafficAhead=true;
            followingSpeedLimit=std::min(followingSpeedLimit,limit.speed);
        }
        bool pedestrianAhead=playerAhead;
        for(size_t ped=0;ped<pedestrians.size()&&ped<runtime.pedestrians.size();++ped) {
            if(runtime.pedestrians[ped].serviceVehicleIdentity||runtime.pedestrians[ped].renderAlpha==0)continue;
            if(ahead(pedestrians[ped].position,vehicle.halfLength+1.0f+brakingDistance)) {pedestrianAhead=true;break;}
        }
        if(!paths.vcs) {
            if(vehicle.autoPilotMission==1&&scripted)cruiseTarget=std::max(0.0f,scripted->cruiseSpeed);
            if(actor.water) {
                target=scripted&&scripted->autoPilotMission>=0?std::max(0.0f,scripted->cruiseSpeed):5.0f;
                if(trafficAhead||pedestrianAhead)target=0.0f;
            } else if(trafficAhead||pedestrianAhead) {
                hazardSpeedLimit=std::min(hazardSpeedLimit,StorylandRoadTraffic::lcsTrafficSpeedLimit(drivingStyle,cruiseTarget,
                    followingSpeedLimit,pedestrianAhead));
            }
        } else if(!nativeTyres||(nativeRoadTyres&&vehicle.drivingStyle!=2&&vehicle.drivingStyle!=3)) {
            if(actor.water) target=5.0f;
            if (playerAhead && vehicle.drivingStyle != 3) hazardSpeedLimit=0;
            else if (vehicle.drivingStyle != 3) {
                if(trafficAhead)hazardSpeedLimit=std::min(hazardSpeedLimit,actor.water?
                    (vehicle.drivingStyle==2?1.0f:vehicle.drivingStyle==1?2.0f:0.0f):
                    followingSpeedLimit);
                if(pedestrianAhead)hazardSpeedLimit=std::min(hazardSpeedLimit,vehicle.drivingStyle==2?1.0f:
                    vehicle.drivingStyle==1?2.0f:0.0f);
            }
        }
        target=std::min(target,hazardSpeedLimit);
        vehicle.editorTrafficAhead=trafficAhead;
        vehicle.editorPedestrianAhead=pedestrianAhead;
        if(vehicle.editorSpeedOverride&&std::isfinite(vehicle.editorDesiredSpeed))
            target=std::min(target,std::max(0.0f,vehicle.editorDesiredSpeed));
        if (blockingVehicle&&!nativePlayerPursuit)
            target = std::min(target, std::max(0.0f, distance(actor.position, blockTarget) - 1));
        float cornerDistance=0;
        const float corner=storylandNativeTrafficTurn(paths,actor,cornerDistance,ignoreDisabledRoads);
        if(!nativeTyres&&!nativePlayerPursuit&&!actor.water&&corner>.15f&&cornerDistance<5.0f+brakingDistance) {
            const float radius=std::max(1.0f,3.0f/std::max(.2f,std::tan(std::min(corner*.5f,1.4f))));
            const float cornerSpeed=std::sqrt(std::max(.5f,vehicle.traction)*6.0f*radius);
            target=std::min(target,cornerSpeed);
        }
        if(vehicle.autoPilotMission==1&&scripted&&!routeDriven)target=std::min(target,std::max(0.0f,scripted->cruiseSpeed));
        if (!nativeTyres&&routeDriven&&actor.destinationRouteFinished&&!actor.destinationRoute.empty()) {
            const float dx=scripted->targetX-actor.position.x;
            const float dy=scripted->targetY-actor.position.y;
            const float desired=std::atan2(dy,dx)*57.295779513f;
            const float angle=std::fabs(std::remainder(desired-actor.yaw,360.0f));
            target=std::min(target,std::clamp(6.0f-angle*0.065f,0.0f,3.5f));
        }
        if (!nativeTyres&&routeDriven&&actor.destinationRouteCursor+1>=actor.destinationRoute.size()) {
            const float remaining=std::hypot(actor.position.x-scripted->targetX,
                actor.position.y-scripted->targetY);
            const float braking=std::max(1.0f,vehicle.handlingBrake);
            target=std::min(target,std::sqrt(2.0f*braking*std::max(0.0f,remaining-1.5f)));
        }
        if((missionStop&&!routeDriven)||holdPlayer||vehicle.policeRoutine.leaveRequested) {target=0;vehicle.throttle=0;}
        if(temporaryForward) {
            target=std::max(0.0f,vehicle.handlingTopSpeed);
            signalSpeedLimit=std::numeric_limits<float>::infinity();
            vehicle.throttle=1;vehicle.braking=false;vehicle.handbrake=false;
        }
        if(!paths.vcs&&world&&actor.water&&lcsBoatPhysicsAvailable(vehicle)) {
            // Retain the existing traffic route sampler for ambient boats,
            // but let CBoat propulsion move their hull. A signed boat torque
            // coefficient must never enter the automobile tyre-grip clamp.
            const auto advanceRoute=[&](StorylandNativeTrafficActor& route,float metres) {
                for(unsigned step=0;step<32&&metres>0;++step) {
                    const float distance=std::min(2.4f,metres);
                    storylandAdvanceNativeTraffic(paths,route,distance/8);metres-=distance;
                }
            };
            auto targetRoute=actor,progress=actor;
            advanceRoute(targetRoute,std::max(6.0f,std::fabs(vehicle.speed)*.8f+2));
            auto control=scripted?*scripted:StorylandMissionEnvironment::VehicleScriptState{};
            control.scriptStatus=3;control.engineOn=vehicle.engineOn;
            control.autoPilotMission=target>0&&distance(targetRoute.position,actor.position)>.01f?14:0;
            control.cruiseSpeed=target;control.targetX=targetRoute.position.x;
            control.targetY=targetRoute.position.y;control.targetZ=targetRoute.position.z;
            const auto previousPosition=actor.position;
            advanceLcsScriptBoat(runtime,*world,actor,vehicle,control,carPositions,index,dt);
            if(vehicle.speed>=0)advanceRoute(progress,std::hypot(actor.position.x-previousPosition.x,
                actor.position.y-previousPosition.y));
            actor.node=progress.node;actor.nextNode=progress.nextNode;actor.previousNode=progress.previousNode;
            actor.routeSeed=progress.routeSeed;actor.distance=progress.distance;
            actor.crossingCommitted=progress.crossingCommitted;
            if(scripted) {
                scripted->x=actor.position.x;scripted->y=actor.position.y;scripted->z=actor.position.z;
                scripted->heading=actor.yaw-90;scripted->speed=vehicle.speed;
                scripted->boatAnchored=false;scripted->boatAnchorHeading=10000;
            }
            continue;
        }
        if(routeDriven&&vehicle.serviceAutopilot) {
            // Service destinations are incidents, often a physical car or
            // casualty. Brake before the standoff radius instead of driving
            // through the target and only stopping at its centre.
            const float remaining=std::hypot(actor.position.x-scripted->targetX,
                actor.position.y-scripted->targetY)-vehicle.serviceAutopilot->arrivalRadius;
            const float brake=std::max(.5f,std::min(vehicle.handlingBrake*.2f,2.0f));
            target=std::min(target,std::sqrt(2.0f*brake*std::max(0.0f,remaining)));
        }
        if(vehicle.policePursuing&&physicalRoadVehicle&&!directBlock&&!routeDriven&&
            (!actor.destinationRouteValid||actor.destinationRouteFinished||
                storylandVehicleRouteDistance(blockTarget,actor.destinationRouteTarget)>
                    float(vehicle.straightLineDistance))) {
            storylandPrepareVehicleDestinationRoute(paths,actor,blockTarget,
                world?&world->zones:nullptr,vehicle.avoidLevelTransitions,
                runtime.missionEnvironment?&runtime.missionEnvironment->roadChanges:nullptr,
                vehicle.straightLineDistance,ignoreDisabledRoads);
        }
        const bool followRoadRoute=physicalRoadVehicle&&!nativeTyres&&!missionStop&&
            !holdPlayer&&!temporaryForward&&!directBlock&&
            !(routeDriven&&actor.destinationRouteFinished)&&
            actor.node<paths.nodes.size()&&actor.nextNode<paths.nodes.size()&&actor.node!=actor.nextNode;
        StorylandNativePoint roadFollowTarget{};
        bool roadSteeringTargetValid=false;
        bool physicalCornerBraking=false;
        if(physicalRoadVehicle&&!nativeTyres&&!missionStop&&!holdPlayer&&!temporaryForward) {
            if(directBlock) {
                roadFollowTarget=blockTarget;
                roadSteeringTargetValid=true;
            } else if(routeDriven&&actor.destinationRouteFinished) {
                roadFollowTarget={scripted->targetX,scripted->targetY,scripted->targetZ};
                roadSteeringTargetValid=true;
            } else if(followRoadRoute) {
                const float lookAhead=std::clamp(3.5f+std::fabs(vehicle.speed)*.55f,4.0f,17.0f);
                if(!StorylandVehicleRoadFollow::lookAhead(paths,actor,lookAhead,
                    world?&world->zones:nullptr,vehicle.avoidLevelTransitions,
                    vehicle.lanePolicySet&&vehicle.fastLane,ignoreDisabledRoads,roadFollowTarget))
                    roadFollowTarget=paths.nodes[actor.nextNode].position;
                roadSteeringTargetValid=true;
            }
        }
        if(roadSteeringTargetValid) {
            const float wheelbase=storylandVehicleWheelbase(vehicle.nativeDefinition,vehicle.halfLength*1.6f);
            const float turnLimit=StorylandVehicleRoadFollow::cornerSpeedLimit(target,
                actor.yaw,actor.position,roadFollowTarget,std::max(.2f,vehicle.traction),wheelbase);
            physicalCornerBraking=vehicle.speed>turnLimit;
            target=std::min(target,turnLimit);
        }
        if(nativeRoadPhysics&&!nativeTyres) {
            const float steeringOverride=vehicle.editorSteeringOverride?vehicle.editorSteeringAngle:
                roadSteeringTargetValid?std::numeric_limits<float>::quiet_NaN():0.0f;
            StorylandVehicleRoadFollow::updateSteering(vehicle.steeringAngle,actor.yaw,actor.position,
                roadFollowTarget,vehicle.speed,
                storylandVehicleWheelbase(vehicle.nativeDefinition,vehicle.halfLength*1.6f),
                std::max(1.0f,vehicle.handlingSteerLock),dt,vehicle.nativeDefinition.twoWheels(),steeringOverride);
            vehicle.steeringInputValid=false;
        }
        vehicle.editorAiTargetSpeed=target;
        vehicle.editorAiTargetSpeedValid=std::isfinite(target);
        vehicle.editorSteeringSupported=physicalTyres||roadSteeringTargetValid;
        const float previousSpeed=vehicle.speed;
        const float transmissionSpeed=vehicle.nativeHandling&&!actor.water&&
            vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road?
            roadVehicleForwardSpeed(vehicle):vehicle.speed;
        const float engine=std::clamp(vehicle.handlingEngine*0.72f*
            std::sqrt(1500.0f/std::max(100.0f,vehicle.mass)),1.5f,14.0f);
        const bool nativeTraffic=paths.vcs&&vehicle.nativeHandling&&!actor.water&&
            vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road;
        StorylandVcsVehicleSteering::ReverseState recovery;
        const uint8_t creationSource=scripted&&scripted->persistent?2:1;
        if(nativeTyres) {
            const uint32_t now=runtime.missionEnvironment->gameMilliseconds;
            if(!vehicle.contactsValid) {
                updateVehicleWheelContacts(vehicle,actor,*world,0);
                if(vehicle.bodyContact||std::any_of(vehicle.wheelContacts.begin(),vehicle.wheelContacts.end(),
                    [](bool contact){return contact;}))vehicle.lastNativeVehicleContactAt=now;
            }
            recovery={scripted->aiMissionStartedAt,vehicle.lastNativeTrafficMovementAt,
                vehicle.lastNativeVehicleContactAt,scripted->temporaryActionUntil,
                scripted->temporaryAction,vehicle.drivingStyle};
            const float nativeForward=vehicle.speed/StorylandVehicleStepsPerSecond;
            const float nativeLateral=vehicle.lateralSpeed/StorylandVehicleStepsPerSecond;
            const int8_t cruise=int8_t(std::clamp(std::lround(scripted->cruiseSpeed*(6.0f/5.0f)),-128l,127l));
            StorylandVcsVehicleSteering::requestReverse(recovery,now,
                nativeForward*nativeForward+nativeLateral*nativeLateral,scripted->scriptStatus,
                vehicle.aiMission,cruise,creationSource);
            vehicle.aiMissionStartedAt=scripted->aiMissionStartedAt=recovery.missionStartedAt;
            vehicle.lastNativeTrafficMovementAt=recovery.lastMovingAt;
            vehicle.drivingStyle=scripted->drivingStyle=recovery.drivingStyle;
            scripted->temporaryAction=recovery.action;
            scripted->temporaryActionUntil=recovery.deadline;
        }
        const float originalScriptCruise=nativeTyres?scripted->cruiseSpeed:0.0f;
        if(nativeTyres&&vehicle.editorSpeedOverride&&std::isfinite(vehicle.editorDesiredSpeed))
            scripted->cruiseSpeed=std::max(0.0f,vehicle.editorDesiredSpeed);
        const auto nativeControls=nativeTyres?
            storylandVcsTrafficControls(runtime,actor,vehicle,*scripted,index,carPositions,pedestrians,player,
                nativeRoadTyres?&currentRoad:nullptr,nativeRoadTyres?&followingRoad:nullptr,
                cruiseTarget>0?std::clamp(target/cruiseTarget,0.0f,1.0f):0.0f):
            StorylandVcsVehicleSteering::Controls{};
        if(nativeTyres)scripted->cruiseSpeed=originalScriptCruise;
        if(nativeTyres) {
            recovery.drivingStyle=vehicle.drivingStyle;
            vehicle.steeringAngle=nativeControls.steering/radians;
            if(vehicle.editorSteeringOverride&&std::isfinite(vehicle.editorSteeringAngle))
                vehicle.steeringAngle=std::clamp(vehicle.editorSteeringAngle,
                    -std::fabs(vehicle.handlingSteerLock),std::fabs(vehicle.handlingSteerLock));
            vehicle.steeringInputValid=false;
            vehicle.handbrake=nativeControls.handbrake;
            vehicle.throttle=vehicle.engineOn&&vehicle.health>0&&!vehicle.water.engineFlooded?
                nativeControls.accelerator:0.0f;
            vehicle.braking=nativeControls.brake>0.0f;
            if(!vehicle.contactsValid)updateVehicleWheelContacts(vehicle,actor,*world,0);
            const bool drivenWheelsOnGround=vehicleHasDrivenWheelContact(vehicle);
            const float drive=storylandVehicleTransmissionDrive(vehicle.nativeDefinition,vehicle.transmission,
                transmissionSpeed,vehicle.throttle,dt,drivenWheelsOnGround)/vehicle.massMultiplier;
            const float brake=storylandRetailVehicleBrakeDelta(vehicle.nativeDefinition,nativeControls.brake,dt);
            const float wetRoads=runtime.missionEnvironment?
                storylandNativeWetRoads(runtime.missionEnvironment->weatherState):0;
            applyVehicleTyreForces(vehicle,actor,drive*dt,brake,wetRoads,dt,false,false,
                runtime.missionEnvironment?runtime.missionEnvironment->controllerMode:0,runtime.cheats.christmas);
            StorylandVcsVehicleSteering::expireReverse(recovery,
                runtime.missionEnvironment->gameMilliseconds,creationSource);
            scripted->temporaryAction=recovery.action;
            vehicle.drivingStyle=scripted->drivingStyle=recovery.drivingStyle;
        } else if(nativeRoadPhysics) {
            if(!vehicle.policePursuing&&vehicle.nativeDefinition.maximumAiVelocity>0)
                target=std::min(target,vehicle.nativeDefinition.maximumAiVelocity*StorylandVehicleStepsPerSecond);
            if(missionStop||holdPlayer)target=0;
            vehicle.handbrake=missionStop||holdPlayer;
            float accelerator=target>vehicle.speed+.05f?1.0f:0.0f;
            float brakePressure=vehicle.speed>target+.05f?1.0f:0.0f;
            if(followRoadRoute) {
                constexpr float worldSpeedToAiSpeed=60.0f/StorylandVehicleStepsPerSecond;
                const auto pedals=StorylandRoadTraffic::roadPedals(target*worldSpeedToAiSpeed,
                    vehicle.speed*worldSpeedToAiSpeed);
                accelerator=pedals.accelerator;
                // The bumper and stop-line speed envelopes above use the full service brake.
                // Keep that brake available once either envelope calls for deceleration.
                brakePressure=hazardSpeedLimit<=target?std::max(pedals.brake,brakePressure):pedals.brake;
            }
            vehicle.throttle=vehicle.engineOn&&vehicle.health>0&&!vehicle.water.engineFlooded?accelerator:0.0f;
            vehicle.braking=brakePressure>0.0f;
            if(!vehicle.contactsValid)updateVehicleWheelContacts(vehicle,actor,*world,0);
            const bool drivenWheelsOnGround=vehicleHasDrivenWheelContact(vehicle);
            const float drive=storylandVehicleTransmissionDrive(vehicle.nativeDefinition,vehicle.transmission,
                transmissionSpeed,vehicle.throttle,dt,drivenWheelsOnGround)/vehicle.massMultiplier;
            const float brake=storylandRetailVehicleBrakeDelta(vehicle.nativeDefinition,brakePressure,dt);
            const float wetRoads=runtime.missionEnvironment?
                storylandNativeWetRoads(runtime.missionEnvironment->weatherState):0;
            applyVehicleTyreForces(vehicle,actor,drive*dt,brake,wetRoads,dt,false,false,
                runtime.missionEnvironment?runtime.missionEnvironment->controllerMode:0,runtime.cheats.christmas);
        } else if(nativeTraffic) {
            if(!vehicle.policePursuing&&vehicle.nativeDefinition.maximumAiVelocity>0)
                target=std::min(target,vehicle.nativeDefinition.maximumAiVelocity*StorylandVehicleStepsPerSecond);
            vehicle.throttle=vehicle.engineOn&&vehicle.health>0&&!vehicle.water.engineFlooded&&
                target>vehicle.speed?1.0f:0.0f;
        }
        float trafficEngine=nativeTraffic?engine*vehicle.throttle:engine;
        if(!physicalTyres&&nativeTraffic&&world&&vehicle.nativeDefinition.hasNativeSuspension&&
            !vehicle.contactsValid)
            updateVehicleWheelContacts(vehicle,actor,*world,0);
        if(!physicalTyres&&vehicle.nativeHandling&&(paths.vcs||!actor.water||vehicle.nativeDefinition.nativeType!=1)) {
            const float grip=vehicle.traction*9.81f*(actor.water?(vehicle.nativeDefinition.driveType=='4'?1.0f:.5f):storylandVehicleDriveGrip(vehicle.nativeDefinition,vehicle.wheelContacts,
                vehicle.grounded,paths.vcs?vehicle.contactsValid:vehicle.suspensionAnchorValid));
            const float nativeDrive=storylandVehicleTransmissionDrive(vehicle.nativeDefinition,vehicle.transmission,
                transmissionSpeed,nativeTraffic?vehicle.throttle:1.0f,dt,grip>0);
            trafficEngine=std::clamp(nativeDrive/vehicle.massMultiplier,0.0f,grip);
            if(!actor.water&&vehicle.grounded&&!vehicle.nativeDefinition.hasNativeSuspension)
                trafficEngine=std::max(0.0f,trafficEngine-runtime.gravity*std::sin(vehicle.roadPitch*radians));
            if(!vehicle.policePursuing&&vehicle.nativeDefinition.maximumAiVelocity>0)target=std::min(target,vehicle.nativeDefinition.maximumAiVelocity*StorylandVehicleStepsPerSecond);
        }
        if(!physicalTyres) {
            if(nativeTraffic && target < vehicle.speed) {
                // An AI target-speed reduction requests the native brake rate.
                // The approach operation itself limits braking to the target;
                // scaling pedal pressure by relative speed error causes traffic
                // to coast into stopped cars instead of yielding.
                const float nativeBrake=storylandRetailVehicleBrakeDelta(vehicle.nativeDefinition,1.0f,dt);
                const float availableGrip=std::max(0.0f,vehicle.traction*9.81f)*dt;
                vehicle.speed=approach(vehicle.speed,target,std::min(nativeBrake,availableGrip));
            } else vehicle.speed=approach(vehicle.speed,target,trafficEngine*dt);
        }
        if(!physicalTyres&&nativeTraffic&&world&&routeDriven&&(vehicle.aiMission==8||vehicle.aiMission==12)&&
            vehicle.nativeDefinition.hasNativeSuspension) {
            vehicle.handbrake=false;
            if(!vehicle.contactsValid)updateVehicleWheelContacts(vehicle,actor,*world,0);
            const float wetRoads=runtime.missionEnvironment?
                storylandNativeWetRoads(runtime.missionEnvironment->weatherState):0;
            applyVehicleTyreForces(vehicle,actor,0,0,wetRoads,dt,false,false,
                runtime.missionEnvironment?runtime.missionEnvironment->controllerMode:0,runtime.cheats.christmas);
        }
        if(vehicle.nativeHandling&&!actor.water) {
            float& vertical=vehicleVerticalVelocity(vehicle);
            const float resistance=storylandRetailVehicleAirResistance(vehicle.nativeDefinition.dragMultiplier,
                std::hypot(vehicle.speed,vehicle.lateralSpeed,vertical),dt);
            vehicle.speed*=resistance;vehicle.lateralSpeed*=resistance;vertical*=resistance;
            const float angularResistance=storylandNativeVehicleAngularResistance(
                vehicle.nativeDefinition.dragMultiplier,dt);
            vehicle.yawVelocity*=angularResistance;
            vehicle.springPitchVelocity*=angularResistance;
            vehicle.springRollVelocity*=angularResistance;
            for(float& angularSpeed:vehicle.angularVelocity)angularSpeed*=angularResistance;
        }
        if(!physicalTyres)vehicle.speed=std::min(vehicle.speed,signalSpeedLimit);
        const bool physicalRoadFollow=physicalRoadVehicle&&!physicalTyres&&roadSteeringTargetValid;
        vehicle.longitudinalAcceleration=(vehicle.speed-previousSpeed)/dt;
        if(!physicalTyres && !physicalRoadFollow)
            vehicle.steeringAngle=approach(vehicle.steeringAngle,0,dt*80);
        if(!vehicle.nativeDefinition.hasNativeSuspension) {
        vehicle.suspensionVelocity+=(-vehicle.suspension*(25.0f*vehicle.handlingSuspensionForce)-
            vehicle.suspensionVelocity*(18.0f*vehicle.handlingSuspensionDamping))*dt;
        vehicle.suspension+=vehicle.suspensionVelocity*dt;
        }
        if(!vehicle.nativeDefinition.hasNativeSuspension)vehicle.bodyRoll=approach(vehicle.bodyRoll,0,dt*9);
        if(!vehicle.nativeDefinition.hasNativeSuspension)vehicle.bodyPitch=approach(vehicle.bodyPitch,0,dt*9);
        if(vehicle.speed<0.2f) vehicle.stoppedSeconds+=dt;
        else vehicle.stoppedSeconds=0;
        if(actor.blockedSeconds>0.0f)actor.blockedSeconds=std::max(0.0f,actor.blockedSeconds-dt);
        const auto previousActor=actor;
        const bool advancePhysicalBody=physicalRoadVehicle||nativeTyres||vehicle.speed<0||
            missionStop||holdPlayer||temporaryForward;
        if(physicalRoadFollow) {
            const float contactGrip=storylandVehicleContactGrip(vehicle.nativeDefinition,vehicle.wheelContacts,
                vehicle.grounded,vehicle.contactsValid);
            StorylandVehicleRoadFollow::integrate(actor,vehicle.steeringAngle,
                vehicle.yawVelocity,vehicle.speed,vehicle.lateralSpeed,
                storylandVehicleWheelbase(vehicle.nativeDefinition,vehicle.halfLength*1.6f),
                std::max(1.0f,vehicle.handlingSteerLock),dt,roadFollowTarget,
                vehicle.nativeDefinition.twoWheels(),
                vehicle.editorSteeringOverride?vehicle.editorSteeringAngle:
                    std::numeric_limits<float>::quiet_NaN(),
                vehicle.traction,contactGrip,vehicle.turnMassMultiplier);
        } else if(advancePhysicalBody) {
            StorylandVehicleRoadFollow::advanceBody(actor,vehicle.speed,vehicle.lateralSpeed,vehicle.yawVelocity,dt);
        } else if (routeDriven && actor.destinationRouteFinished) {
            const float response=std::clamp(vehicle.handlingSteerLock*2.0f /
                std::max(0.5f,vehicle.turnMassMultiplier),12.0f,90.0f);
            storylandAdvanceVehicleTerminalApproach(actor,
                {scripted->targetX,scripted->targetY,scripted->targetZ},response,vehicle.speed,dt);
        } else if (directBlock) {
            const float dx = blockTarget.x - actor.position.x;
            const float dy = blockTarget.y - actor.position.y;
            const float desired = std::atan2(dy, dx) / radians;
            const float response = std::max(5.0f, vehicle.handlingSteerLock * 2 / vehicle.turnMassMultiplier);
            actor.yaw += std::clamp(std::remainder(desired - actor.yaw, 360.0f), -response * dt, response * dt);
            actor.position.x += std::cos(actor.yaw * radians) * vehicle.speed * dt;
            actor.position.y += std::sin(actor.yaw * radians) * vehicle.speed * dt;
        } else {
            if (blockingVehicle && actor.node < paths.nodes.size() && actor.nextNode < paths.nodes.size()) {
                float nearest = std::numeric_limits<float>::infinity();
                for (const auto& link : paths.nodes[actor.node].links) {
                    if (link.target >= paths.nodes.size() || !link.lanes ||
                        paths.nodes[link.target].water != actor.water || paths.nodes[link.target].disabled) continue;
                    if (vehicle.avoidLevelTransitions && world) {
                        const auto* first = world->zones.at(paths.nodes[actor.node].position, false);
                        const auto* second = world->zones.at(paths.nodes[link.target].position, false);
                        if (first && second && first->level != second->level) continue;
                    }
                    const float remaining = distance(paths.nodes[link.target].position, blockTarget);
                    if (remaining < nearest && actor.distance < .01f) {
                        nearest = remaining;
                        actor.nextNode = link.target;
                    }
                }
            }
            storylandAdvanceNativeTraffic(paths,actor,dt*vehicle.speed/8,world ? &world->zones : nullptr,
                vehicle.avoidLevelTransitions,vehicle.lanePolicySet && vehicle.fastLane,ignoreDisabledRoads);
        }
        if(!advancePhysicalBody&&!physicalRoadFollow) {
            actor.position.x-=std::sin(actor.yaw*radians)*vehicle.lateralSpeed*dt;
            actor.position.y+=std::cos(actor.yaw*radians)*vehicle.lateralSpeed*dt;
        }
        if(!actor.water)advanceVehicleVerticalDrift(vehicle,actor.position,dt);
        const float turn=std::remainder(actor.yaw-previousActor.yaw,360.0f)*radians;
        if(!advancePhysicalBody)vehicle.yawVelocity=turn/(dt*radians);
        const float steer=std::atan(turn*storylandVehicleWheelbase(vehicle.nativeDefinition,vehicle.halfLength*1.6f)/
            std::max(0.01f,std::fabs(vehicle.speed)*dt))/radians;
        if(!advancePhysicalBody&&!physicalRoadFollow)vehicle.steeringAngle=approach(vehicle.steeringAngle,
            std::clamp(steer,-vehicle.handlingSteerLock,vehicle.handlingSteerLock),dt*180);
        if(holdPlayer)vehicle.steeringAngle=0;
        if(!nativeTyres&&!(nativeRoadPhysics&&followRoadRoute))
            vehicle.braking=missionStop||holdPlayer||vehicle.longitudinalAcceleration<-1||
                (nativeTraffic&&target<previousSpeed-0.01f);
        vehicle.braking=vehicle.braking||physicalCornerBraking;
        if (!vehicle.alarmMilliseconds || vehicle.alarmMilliseconds == UINT16_MAX)
            vehicle.headlightsOn=storylandVehicleLampsRequired(runtime,vehicle)&&vehicle.health>0;
        StorylandNativePoint collisionPoint;
        bool volumeBlocked=false;
        StorylandNativeContact worldContact;
        if(world) {
            float floor=0;
            if(!actor.water && !vehicle.nativeDefinition.hasNativeSuspension &&
               vehicleGroundHeight(*world,actor.position.x,actor.position.y,previousActor.position.z,floor) &&
               std::fabs(floor-previousActor.position.z)<0.85f)actor.position.z=floor;
            const auto move=physicalTyres?moveNativeVehicleBody(*world,previousActor,actor,vehicle):
                storylandMoveNativeBody(*world,previousActor.position,actor.position,
                    supportedVehicleBody(*world,vehicle,actor));
            const float wanted=distance(actor.position,previousActor.position);
            const float made=distance(move.position,previousActor.position);
            volumeBlocked=!move.clear||(!physicalTyres&&move.blocked&&made<wanted*0.15f);
            worldContact=move.contact;
            if(move.blocked&&!worldContact.valid)vehicle.speed=std::min(vehicle.speed,2.0f);
            if(move.clear)actor.position=move.position;
        }
        StorylandNativeContact obstructionContact;
        const bool worldBlocked=volumeBlocked||(world&&!physicalTyres&&
            vehicleWorldBlocked(*world,previousActor,actor,vehicle,&collisionPoint,&obstructionContact));
        if(obstructionContact.valid)worldContact=obstructionContact;
        bool blocked=worldBlocked,playerCollision=false;
        int32_t collidedVehicle=-1;
        StorylandNativeContact pairContact;
        StorylandNativeTrafficActor lastSafeActor=previousActor;
        const float planarTravel=std::hypot(actor.position.x-previousActor.position.x,
            actor.position.y-previousActor.position.y);
        const unsigned sweepSteps=std::clamp(unsigned(std::ceil(planarTravel/0.30f)),1u,100u);
        for(unsigned sweep=1;sweep<=sweepSteps;++sweep) {
            const float fraction=float(sweep)/sweepSteps;
            auto candidate=previousActor;
            candidate.position={
                previousActor.position.x+(actor.position.x-previousActor.position.x)*fraction,
                previousActor.position.y+(actor.position.y-previousActor.position.y)*fraction,
                previousActor.position.z+(actor.position.z-previousActor.position.z)*fraction};
            candidate.yaw=previousActor.yaw+
                std::remainder(actor.yaw-previousActor.yaw,360.0f)*fraction;
            bool pairBlocked=false;
            for(size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other) {
                if(other==index||!vehicle.collisionEnabled||!runtime.vehicles[other].collisionEnabled)continue;
                const auto& obstacle=cars[other];
                const auto& otherVehicle=runtime.vehicles[other];
                const float dx=candidate.position.x-obstacle.position.x;
                const float dy=candidate.position.y-obstacle.position.y;
                const float reach=vehicle.halfLength+vehicle.halfWidth+
                    otherVehicle.halfLength+otherVehicle.halfWidth+2.0f;
                if(dx*dx+dy*dy>reach*reach)continue;
                StorylandNativeContact sampledContact;
                if(!overlapVehicles(candidate,vehicle,obstacle,otherVehicle,&sampledContact))continue;
                pairBlocked=true;blocked=true;
                playerCollision=playerCollision||int(other)==runtime.occupiedVehicle;
                if(collidedVehicle<0) {
                    collidedVehicle=int32_t(other);
                    pairContact=sampledContact;
                    pairContact.bodyPosition=candidate.position;
                    pairContact.bodyPositionValid=true;
                    pairContact.bodyYaw=candidate.yaw;
                    pairContact.bodyYawValid=true;
                }
                vehicle.lastCollidedSlot=int32_t(other);
                runtime.vehicles[other].lastCollidedSlot=int32_t(index);
                vehicle.pendingContactSlot=int32_t(other);
                runtime.vehicles[other].pendingContactSlot=int32_t(index);
            }
            if(pairBlocked)break;
            lastSafeActor=candidate;
        }
        if(vehicle.vcsTrafficRail.active&&(worldContact.valid||collidedVehicle>=0))
            vehicle.vcsTrafficRail.active=false;
        if(blocked||worldContact.valid) {
            float impact=vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road?0.0f:std::fabs(vehicle.speed);
            if(collidedVehicle>=0&&!worldBlocked)
                impact=transferVehicleContact(runtime,actor,vehicle,cars[size_t(collidedVehicle)],
                    runtime.vehicles[size_t(collidedVehicle)],pairContact,dt);
            else if(worldContact.valid) {
                const auto hit=world?applyVehicleNativeObjectImpulse(runtime,*world,vehicle,actor,
                    worldContact,int32_t(index),dt):applyVehicleWorldImpulse(vehicle,actor,worldContact,dt);
                impact=hit.closingSpeed;
                if(hit.impulse>0) {worldContact.normal=hit.normal;worldContact.point=hit.point;}
                storylandEjectVcsMissionBikeRiders(runtime,actor,vehicle,
                    vehicleBikeImpact(vehicle,actor,worldContact,
                        hit.impulse/std::max(1.0f,vehicle.mass),false));
            }
            const bool damagingImpact=impact>1.0f&&vehicle.impactCooldown<=0;
            if(blocked) {
                const float movingYaw=actor.yaw;
                actor=worldBlocked?previousActor:lastSafeActor;
                rebaseVehicleMotionHeading(vehicle,movingYaw,actor.yaw);
                if(collidedVehicle>=0)actor.blockedSeconds=std::max(actor.blockedSeconds,0.65f);
            }
            if(worldContact.valid||pairContact.valid||vehicle.nativeDefinition.domain!=StorylandVehicleDomain::Road)
                vehicleImpact(runtime,actor,vehicle,impact,worldContact.valid?&worldContact.point:
                    pairContact.valid?&pairContact.point:worldBlocked?&collisionPoint:nullptr);
            const float damage=!damagingImpact?0.0f:paths.vcs?
                (vehicle.onlyDamagedByPlayer?0:storylandVehicleCollisionDamage(vehicle,impact*5,false)):
                (vehicle.canBeDamaged&&!(vehicle.damageProofs&8u)&&
                    storylandLcsVehicleDamageSourceAllowed(runtime,index,playerCollision)?impact*5:0);
            const float previousHealth=vehicle.health;
            vehicle.health = std::max(0.0f, vehicle.health - damage);
            if(damage>0) {
                StorylandMissionEnvironment::DamageSource source;
                if(!worldBlocked&&collidedVehicle>=0&&size_t(collidedVehicle)<runtime.vehicles.size()&&
                    runtime.vehicles[size_t(collidedVehicle)].scriptHandle>=0)
                    source={StorylandMissionEnvironment::DamageSourceKind::Vehicle,
                        runtime.vehicles[size_t(collidedVehicle)].scriptHandle};
                storylandCaptureVehicleFireSource(runtime,index,source,true);
                if(previousHealth>0&&vehicle.health<=0)
                    storylandArmVehicleLethalExplosion(runtime,index,source,false);
            }
            if (damage > 0) {
                vehicle.visiblyDamaged = true;
                if (vehicle.doorDamage[0] == 0) vehicle.doorDamage[0] = 1;
            }
            if(vehicle.nativeDefinition.domain!=StorylandVehicleDomain::Road&&
                !worldContact.valid&&!pairContact.valid)vehicle.suspensionVelocity+=std::min(2.0f,impact*0.16f);
            if(worldBlocked&&!worldContact.valid) {vehicle.speed=0;vehicle.lateralSpeed=0;}
        }

        if(world&&!actor.water) {
            retainVehicleVerticalDrift(vehicle,previousActor.position,actor.position);
            const auto supportedPosition=actor.position;
            if(!usesNativeVehicleSuspension(vehicle.nativeDefinition))
                actor.position.z=previousActor.position.z;
            applyVehicleGravity(vehicle,actor.position,*world,dt,runtime.gravity,actor.yaw);
            const auto settled=storylandMoveNativeBody(*world,supportedPosition,actor.position,supportedVehicleBody(*world,vehicle,actor));
            resolveVehicleBodyMovement(vehicle,actor,supportedPosition,settled,dt,&runtime,world,int32_t(index));
            const auto support=supportedVehicleBody(*world,vehicle,actor);
            updateVehicleRoadReference(vehicle,support.pitch,-support.roll);
        } else if(world&&actor.water) {
            actor.position.z=previousActor.position.z;
            applyVehicleWater(vehicle,actor.position,*world,dt,runtime.gravity,true,actor.yaw);
        }
        if(physicalRoadVehicle&&!nativeTyres&&!actor.destinationRouteFinished) {
            StorylandVehicleRoadFollow::updateProgress(paths,actor,
                world?&world->zones:nullptr,vehicle.avoidLevelTransitions,
                vehicle.lanePolicySet&&vehicle.fastLane,ignoreDisabledRoads);
        }
        if(world&&!actor.water&&actor.node<paths.nodes.size()&&actor.nextNode<paths.nodes.size()) {
            const auto& from=paths.nodes[actor.node].position;
            const auto& to=paths.nodes[actor.nextNode].position;
            const float length=distance(from,to);
            const float ratio=length>.001f?std::clamp(actor.distance/length,0.0f,1.0f):0.0f;
            actor.groundOffset=actor.position.z-(from.z+(to.z-from.z)*ratio);
        }
        if (routeDriven) {
            scripted->x=actor.position.x;
            scripted->y=actor.position.y;
            scripted->z=actor.position.z;
            scripted->heading=actor.yaw-90.0f;
            scripted->speed=vehicle.speed;
            scripted->movedByScript=false;
            const bool reached=paths.vcs?
                std::hypot(actor.position.x-scripted->targetX,actor.position.y-scripted->targetY)<destinationRadius:
                storylandVehicleDestinationReached(actor.position,
                    {scripted->targetX,scripted->targetY,scripted->targetZ});
            if (reached) {
                scripted->drivingToTarget=false;
                if(paths.vcs) {
                    vehicle.aiMission=scripted->aiMission=0;
                    scripted->temporaryAction=0;
                }
                vehicle.speed=0;
                scripted->speed=0;
                vehicle.parked=true;
                vehicle.braking=true;
                if(vehicle.serviceAutopilot) {
                    vehicle.siren=false;
                    vehicle.serviceAutopilot->arrived=true;
                }
            }
        }
    }
    separateVehiclePairs(runtime,cars,world,dt,exitSeparationSlot,
        exitSeparationSlot>=0?&exitSeparationRemaining:nullptr);
    if(exitSeparationSlot>=0&&(!trackExitActor||exitTrackedSlot!=exitSeparationSlot)) {
        const size_t slot=size_t(exitSeparationSlot);
        bool overlapping=false;
        for(size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other) {
            if(other==slot)continue;
            const float x=cars[slot].position.x-cars[other].position.x;
            const float y=cars[slot].position.y-cars[other].position.y;
            const float reach=runtime.vehicles[slot].halfLength+runtime.vehicles[slot].halfWidth+
                runtime.vehicles[other].halfLength+runtime.vehicles[other].halfWidth+8.0f;
            if(x*x+y*y>reach*reach)continue;
            if(overlapVehicles(cars[slot],runtime.vehicles[slot],
                cars[other],runtime.vehicles[other])) {overlapping=true;break;}
        }
        if(!overlapping) {
            runtime.exitSeparationVehicleSlot=-1;
            runtime.exitSeparationVehicleIdentity=0;
        }
    }
    if(world)for(size_t i=0;i<cars.size()&&i<runtime.vehicles.size();++i)
        if(runtime.vehicles[i].nativeDefinition.domain!=StorylandVehicleDomain::Air&&
            !scriptVehicleFrozen(runtime,runtime.vehicles[i])&&
            (((int(i)!=runtime.occupiedVehicle||(paths.vcs&&runtime.playerVehicleSeat>=0))&&
                int(i)!=storylandRemoteVehicleSlot(runtime))||runtime.vehicleAction!=StorylandVehicleAction::None))
            {
                auto& vehicle=runtime.vehicles[i];
                const bool retailTrafficSurface=storylandUpdateVcsTrafficSurface(vehicle,cars[i],*world,
                    runtime.missionEnvironment?runtime.missionEnvironment->nativeFrameCounter:runtime.fallenWorldFrame);
                const bool sleeping=refreshSleepingVehicle(vehicle,cars[i],*world);
                const float physicsSeconds=retailTrafficSurface||sleeping||
                    vehicleAttachedToRope(runtime,vehicle)?0.0f:dt;
                const bool playerDriver=int(i)==runtime.occupiedVehicle&&runtime.playerVehicleSeat<0&&
                    int(i)!=storylandRemoteVehicleSlot(runtime);
                const bool driverInput=playerDriver&&runtime.vehicleAction!=StorylandVehicleAction::Exit;
                updateVehicleWheelContacts(vehicle,cars[i],*world,physicsSeconds,driverInput,
                    runtime.gravity,playerDriver,&runtime,int32_t(i));
                const bool normalDriverExit=playerDriver&&runtime.vehicleAction==StorylandVehicleAction::Exit&&
                    runtime.transitionVehicle==int(i)&&runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit;
                const bool unattendedParked=vehicle.abandonedBody&&vehicle.parked&&
                    !vehicle.hasDriver&&!vehicle.missionDriver&&!vehicle.coopControlled;
                if(physicsSeconds>0&&(normalDriverExit||unattendedParked))settleParkedRoadMotion(vehicle);
                if(paths.vcs&&runtime.missionEnvironment&&(vehicle.bodyContact||
                    std::any_of(vehicle.wheelContacts.begin(),vehicle.wheelContacts.end(),
                        [](bool contact){return contact;})))
                    vehicle.lastNativeVehicleContactAt=runtime.missionEnvironment->gameMilliseconds;
            }
    if(trackExitActor&&runtime.vehicleAction==StorylandVehicleAction::Exit&&
        runtime.transitionVehicle==exitTrackedSlot&&runtime.transitionVehicle>=0&&
        size_t(runtime.transitionVehicle)<cars.size()&&
        size_t(runtime.transitionVehicle)<runtime.vehicles.size()) {
        const size_t slot=size_t(runtime.transitionVehicle);
        const auto& current=cars[slot];
        const float angle=(current.yaw-exitYawBefore)*radians;
        const float cosine=std::cos(angle),sine=std::sin(angle);
        const float x=runtime.vehicleActionDoor.x-exitPositionBefore.x;
        const float y=runtime.vehicleActionDoor.y-exitPositionBefore.y;
        runtime.vehicleActionDoor.x=current.position.x+cosine*x-sine*y;
        runtime.vehicleActionDoor.y=current.position.y+sine*x+cosine*y;
        float verticalTravel=current.position.z-exitPositionBefore.z;
        if(trackExitSuspension&&int32_t(slot)==exitTrackedSlot&&
            slot<runtime.vehicles.size()&&!current.water&&
            runtime.vehicles[slot].nativeDefinition.hasNativeSuspension)
            verticalTravel+=runtime.vehicles[slot].suspension-exitSuspensionBefore;
        runtime.vehicleActionDoor.z+=verticalTravel;
    }
    runtime.playerPosition=player;
    refreshMovementCars(runtime,cars);
    storylandAdvanceBoatScreenSpray(runtime.boatScreenSpray,
        paths.vcs&&(runtime.extendedAndSaFeatures||runtime.aeroUltraHighScreenDroplets)&&world&&!cinematic&&runtime.health>0&&
            runtime.occupiedVehicle<0&&runtime.visibleArea==0,
        storylandBoatSprayPlayerAtSurface(runtime.playerWater.active,runtime.playerWater.underwater),
        player,dt,carPositions,cars,runtime.vehicles,
        [&](float x,float y,float& surface) {
            return world&&storylandNativeWaterHeight(*world,x,y,surface);
        });
    if(world)storylandUpdateVehiclePedestrianImpacts(runtime,*world,pedestrians,cars,carPositions,player,dt);
    for(size_t index=0;index<cars.size()&&index<runtime.vehicles.size();++index) {
        auto& vehicle=runtime.vehicles[index];
        storylandUpdateBloodyTyres(runtime,cars[index],vehicle,world,dt);
        if(!scriptVehicleFrozen(runtime,vehicle)&&vehicle.nativeDefinition.twoWheels()) {
            const auto motion=vehicleBikeSpin(vehicle,cars[index],bikePhysicsTime(runtime));
            const bool playerDriver=int32_t(index)==runtime.occupiedVehicle&&runtime.playerVehicleSeat<0;
            const auto impact=vehicleBikeRecordedImpact(vehicle,cars[index],playerDriver);
            if(paths.vcs)storylandEjectVcsMissionBikeRiders(runtime,cars[index],vehicle,impact.eject?impact:motion);
            if(int32_t(index)==runtime.occupiedVehicle&&impact.eject&&
                (runtime.pendingBikeImpactVehicle!=runtime.occupiedVehicle||impact.damage>runtime.pendingBikeImpact.damage)) {
                runtime.pendingBikeImpactVehicle=runtime.occupiedVehicle;
                runtime.pendingBikeImpact=impact;
            }
        }
        const bool eligible=runtime.occupiedVehicle<0&&runtime.vehicleAction==StorylandVehicleAction::None&&
            runtime.health>0&&runtime.playerControl&&vehicle.hasDriver&&vehicle.health>0;
        const bool contact=eligible&&index<carPositions.size()&&storylandSweptVehicleTouchesPlayer(
            storylandPlayerReactionVehicle(runtime,carPositions,index),
            storylandPlayerReactionVehicle(runtime,cars,index),player,player);
        if(contact&&!vehicle.playerBodyContact) {
            ++runtime.playerVehicleAnnoyanceSerial;
            if(!runtime.playerVehicleAnnoyanceSerial)++runtime.playerVehicleAnnoyanceSerial;
            storylandNotifyPlayerVehicleAnnoyance(runtime,runtime.playerReaction,cars,index,
                runtime.playerVehicleAnnoyanceSerial);
        }
        vehicle.playerBodyContact=contact;
    }
    refreshMovementCars(runtime,cars);
    if(world) {
        storylandAdvanceVcsMissionPedFalls(runtime,*world,dt);
        advanceMissionCharacterGravity(runtime,*world,dt);
    }
    storylandSyncVcsServicePassengers(runtime,pedestrians,cars);
    runtime.movementPedestrians.clear();for(const auto& actor:pedestrians)runtime.movementPedestrians.push_back(actor.position);
    if (world && runtime.missionEnvironment && !cinematic) {
        const auto placeServiceOccupant = [&](size_t truckSlot, size_t pedSlot, StorylandNativePoint& position,int seat) {
                const auto& truck = runtime.vehicles[truckSlot];
                const auto& actor = cars[truckSlot];
                if (int(truckSlot) == storylandRemoteVehicleSlot(runtime)) return false;
                const float angle = actor.yaw * radians;
                const float side=(seat>=0&&seat%2==0?-1.0f:1.0f)*(truck.halfWidth+0.65f);
                const float along=seat<0?0.0f:truck.nativeDefinition.seatPosition(unsigned(seat+1))[1];
                const StorylandNativePoint top{actor.position.x - std::sin(angle) * side+std::cos(angle)*along,
                    actor.position.y + std::cos(angle) * side+std::sin(angle)*along, actor.position.z + 1.0f};
                const StorylandNativePoint bottom{top.x, top.y, actor.position.z - 2.0f};
                uint8_t surface = 0;
                const float hit = storylandTraceNativeGround(*world, top, bottom, surface);
                if (!std::isfinite(hit) || hit < 0 || hit >= 1) return false;
                position = {top.x, top.y, top.z + (bottom.z - top.z) * hit};
                if (!storylandNativeBodyClear(*world, position, storylandNativeCharacterBody())) return false;
                const auto tooClose = [&](const StorylandNativePoint& other) {
                    return std::hypot(position.x - other.x, position.y - other.y, position.z - other.z) < 1.0f;
                };
                if (runtime.occupiedVehicle < 0 && tooClose(player)) return false;
                for (size_t i=0;i<pedestrians.size();++i)if(i!=pedSlot&&tooClose(pedestrians[i].position))return false;
                for (const auto& entry : runtime.missionEnvironment->missionCharacters) {
                    const auto& existing = entry.second;
                    if (!existing.removeFromWorld && tooClose({existing.x, existing.y, existing.z})) return false;
                }
                const auto dynamic = storylandMovePlayTestCharacter(*world, runtime, position, position,
                    int(pedSlot), true, false, true);
                if (!dynamic.clear || distance(position, dynamic.position) > 0.001f) return false;
                return true;
            };
        const auto placeServiceDriver=[&](size_t vehicle,size_t pedestrian,StorylandNativePoint& position) {
            return placeServiceOccupant(vehicle,pedestrian,position,-1);
        };
        storylandHandoffVcsFiretruckDrivers(runtime, pedestrians, cars,placeServiceDriver);
        const size_t beforeMedicHandoff=pedestrians.size();
        storylandHandoffVcsAmbulanceDrivers(runtime,pedestrians,cars,
            [&](const StorylandNativePoint& position) {
                uint8_t surface=0;
                return storylandTraceNativeGround(*world,{position.x,position.y,position.z+.36f},
                    {position.x,position.y,position.z-1.64f},surface)<1.0f;
            },placeServiceDriver);
        for(size_t index=beforeMedicHandoff;index<pedestrians.size();++index) {
            StorylandPlayTestSoundEvent speech(StorylandPlayTestSound::Damage);
            speech.speaker=int(index);speech.position=pedestrians[index].position;speech.positioned=true;
            speech.nativeSpeech=0x8c;
            storylandStampCharacterSoundEvent(runtime,speech);
            runtime.soundEvents.push_back(speech);
        }
        storylandHandoffPoliceDrivers(runtime,pedestrians,cars,placeServiceDriver);
        std::vector<uint64_t> seatedCrew;
        seatedCrew.reserve(pedestrians.size());
        for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index)
            seatedCrew.push_back(runtime.pedestrians[index].serviceVehicleIdentity);
        storylandReleaseVcsServicePassengers(runtime,pedestrians,cars,
            [&](size_t vehicle,size_t pedestrian,StorylandNativePoint& position) {
                return placeServiceOccupant(vehicle,pedestrian,position,int(runtime.pedestrians[pedestrian].servicePassengerSeat));
            });
        for(size_t index=0;index<seatedCrew.size()&&index<pedestrians.size();++index) {
            const auto& ped=runtime.pedestrians[index];
            if(!seatedCrew[index]||ped.serviceVehicleIdentity||ped.health<=0||
                ped.serviceRole!=StorylandServiceRole::Paramedic)continue;
            StorylandPlayTestSoundEvent speech(StorylandPlayTestSound::Damage);
            speech.speaker=int(index);speech.position=pedestrians[index].position;speech.positioned=true;
            speech.nativeSpeech=0x8c;storylandStampCharacterSoundEvent(runtime,speech);
            runtime.soundEvents.push_back(speech);
        }
    }
    runtime.movementPedestrians.clear();
    for (const auto& actor : pedestrians) runtime.movementPedestrians.push_back(actor.position);

    storylandUpdateAmbientPatrols(runtime,world,pedestrians);
    auto contactObstacles=storylandPedContactObstacles(runtime);
    for(size_t index=0;index<pedestrians.size()&&index<runtime.pedestrians.size();++index) {
        auto& actor=pedestrians[index];auto& ped=runtime.pedestrians[index];
        if(!runtime.cheats.christmas)ped.winterSlipWait=-1.0f;
        ped.zombie.sprinting=false;
        if(ped.serviceVehicleIdentity) {
            storylandInterruptAmbientRoutine(runtime,index);
            if(ped.zombie.active)storylandRestoreZombiePedestrian(ped);
            continue;
        }
        if (ped.naturalPedType < 0) ped.naturalPedType = ped.stats.pedType;
        storylandUpdateZombiePedestrian(runtime,ped);
        if(ped.scriptHandle>=0) {
            ped.emergencyScriptOwned=true;
            storylandClearVcsMedicTask(ped);
            storylandClearVcsFirefighterTask(ped);
        }
        if (ped.scriptHandle >= 0 && runtime.missionEnvironment &&
            runtime.missionEnvironment->missionCharacters.count(ped.scriptHandle)) {
            storylandInterruptAmbientRoutine(runtime,index);continue;
        }
        if (ped.scriptHandle >= 0) ped.scriptHandle = -1;
        storylandAdvancePopulationPedestrian(ped,runtime.missionEnvironment&&
            runtime.missionEnvironment->killFrenzyStatus==1);
        if(ped.renderAlpha==0) {
            storylandInterruptAmbientRoutine(runtime,index);
            storylandClearVcsFirefighterTask(ped);
            continue;
        }
        if(ped.psychicControlled||ped.ragdoll.active||(ped.ragdoll.requested&&!ped.ragdoll.failed)) {
            ped.combatSpeed=0;
            if(ped.health<=0) {
                ped.state=StorylandPedState::Dead;ped.deathTime+=dt;
                ped.clearFlee();ped.clearGunThreat();
                storylandInterruptAmbientRoutine(runtime,index);
                storylandClearVcsMedicTask(ped);storylandClearVcsFirefighterTask(ped);
            }
            continue;
        }
        if(cinematic&&ped.health>0) {ped.combatSpeed=0;continue;}
        if(!ped.routine.random)ped.routine.random=actor.routeSeed%2147483646u+1u;
        float waterHeight=0;
        if(world&&deepCharacterWater(*world,actor.position,waterHeight)) {
            storylandInterruptAmbientRoutine(runtime,index);
            if(cinematic) {ped.combatSpeed=0;continue;}
            const float entryVelocity=ped.water.active?ped.water.verticalSpeed:
                ped.bulletReaction.knockdown?ped.bulletReaction.fall.velocity[2]:0;
            if(!ped.water.active)ped.water.verticalSpeed=entryVelocity;
            if(ped.bulletReaction.knockdown)ped.bulletReaction={};
            storylandClearVcsFirefighterTask(ped);
            const float origin=ped.nativeRootValid?ped.nativeRoot.z-actor.position.z:1.04f;
            const auto body=storylandSamplePedWaterBody(*world,ped.stats.modelId,
                actor.position,actor.yaw,origin,waterHeight);
            const auto water=storylandStepWaterCharacter(ped.water,actor.position.z,waterHeight,true,
                false,false,true,dt,runtime.crime.vcs,ped.combatSpeed,
                ped.naturalPedType>=0?ped.naturalPedType:ped.stats.pedType,
                true,false,false,&body,ped.health>0);
            const auto previous=actor.position;
            auto next=previous;next.z=water.height;
            if(runtime.crime.vcs&&ped.health>0&&!ped.water.drowning) {
                StorylandNativePoint target{previous.x+std::cos(actor.yaw*radians),
                    previous.y+std::sin(actor.yaw*radians),previous.z};
                uint8_t moveState=storylandAmbientPedContactMoveState(ped);
                if(ped.fleeActive) {
                    if(ped.fleeFromPlayer)ped.fleePosition=player;
                    target={previous.x+(previous.x-ped.fleePosition.x),
                        previous.y+(previous.y-ped.fleePosition.y),previous.z};
                    moveState=ped.fleeWalking?2:4;
                    ped.timer=std::max(0.0f,ped.timer-dt);
                } else if(ped.policePursuing&&ped.policeLastKnownPositionValid) {
                    target=ped.policeCanSeePlayer?player:ped.policeLastKnownPosition;
                    moveState=std::hypot(target.x-previous.x,target.y-previous.y)>1.0f?4:1;
                } else if(ped.state==StorylandPedState::Walk&&actor.nextNode<paths.nodes.size()) {
                    target=paths.nodes[actor.nextNode].position;
                    if(std::hypot(target.x-previous.x,target.y-previous.y)<.1f)moveState=1;
                }
                if(ped.patrol.group&&ped.patrol.role&&!ped.fleeActive&&!ped.policePursuing)
                    for(size_t other=0;other<pedestrians.size()&&other<runtime.pedestrians.size();++other)
                        if(runtime.pedestrians[other].patrol.group==ped.patrol.group&&
                            runtime.pedestrians[other].patrol.role==0) {
                            const auto& leader=pedestrians[other];
                            const auto formation=storylandVcsFormationTarget(ped.patrol.role,
                                {leader.position.x,leader.position.y,leader.position.z},
                                leader.yaw-90,ped.patrol.spacingRandom);
                            target={formation[0],formation[1],previous.z};
                            moveState=std::hypot(target.x-previous.x,target.y-previous.y)>.5f?2:1;
                            break;
                        }
                const float travel=storylandStepPedSurfaceSwimming(ped.water,moveState,dt,
                    runtime.reactionBindings);
                const float rate=ped.stats.valid?ped.stats.headingChangeRate:15.0f;
                const auto swim=StorylandPedNavigation::step({previous.x,previous.y,previous.z},
                    actor.yaw,{target.x,target.y,previous.z},dt>0?travel/dt:0,
                    rate*50.0f,dt,.05f);
                next.x=swim.position[0];next.y=swim.position[1];actor.yaw=swim.heading;
            } else if(runtime.crime.vcs)
                storylandStepPedSurfaceSwimming(ped.water,1,dt,runtime.reactionBindings);
            const auto movement=storylandMovePlayTestCharacter(*world,runtime,previous,next,
                int(index),true,false);
            if(movement.clear)actor.position=movement.position;
            if(movement.blocked)ped.water.verticalSpeed=0;
            ped.combatSpeed=dt>0?std::hypot(actor.position.x-previous.x,
                actor.position.y-previous.y)/dt:0;
            const auto damage=storylandApplyNativePedDamage(ped.health,ped.armour,water.damage,false,
                ped.stats.valid?ped.stats.defendWeakness:1.0f,true);
            if(damage.accepted) {
                if(damage.fatal) {
                    ped.deathTime=0;
                    ped.death=storylandNativeDeathAssociation(runtime.crime.vcs,0,
                        storylandNativeDrowningWeapon(runtime.crime.vcs));
                    StorylandPlayTestSoundEvent death(StorylandPlayTestSound::Damage);
                    death.speaker=int(index);death.position=actor.position;death.positioned=true;
                    death.weapon=storylandNativeDrowningWeapon(runtime.crime.vcs);death.fatal=true;
                    if(runtime.crime.vcs)death.nativeSpeech=int(StorylandSpeechEvent::Death);
                    storylandStampCharacterSoundEvent(runtime,death);
                    runtime.soundEvents.push_back(death);
                }
                ped.health=damage.health;ped.armour=damage.armour;
            }
            if(ped.health<=0) {
                ped.state=StorylandPedState::Dead;ped.combatSpeed=0;
                ped.hostile=false;ped.clearFlee();
            } else if(!runtime.crime.vcs) {
                ped.state=StorylandPedState::Idle;ped.combatSpeed=0;
                ped.hostile=false;ped.clearFlee();
            }
            ped.melee={};ped.ranged={};ped.contact.clear();ped.clearGunThreat();
            if(ped.health<=0)ped.deathTime+=dt;
            if(water.entered)runtime.soundEvents.emplace_back(StorylandPlayTestSound::WaterSplash);
            storylandUpdateSwimmingParticles(runtime,ped.water,actor.position,waterHeight,
                actor.yaw,ped.combatSpeed,entryVelocity,dt,water.entered,ped.health>0);
            runtime.movementPedestrians[index]=actor.position;
            continue;
        }
        storylandStepWaterCharacter(ped.water,actor.position.z,0,false,false,false,true,dt,runtime.crime.vcs);
        if(ped.health<=0) {
            storylandInterruptAmbientRoutine(runtime,index);
            if(world&&ped.bulletReaction.knockdown)
                storylandAdvanceBulletKnockdown(runtime,*world,ped.bulletReaction,
                    actor.position,actor.yaw,dt,int32_t(index));
            runtime.movementPedestrians[index]=actor.position;
            storylandClearVcsFirefighterTask(ped);
            ped.state=StorylandPedState::Dead;
            ped.deathTime+=dt;
            ped.combatSpeed=0;ped.clearFlee();ped.clearGunThreat();
            continue;
        }
        if(world) {
            const auto recovery=storylandMoveNativeBody(*world,actor.position,actor.position,storylandNativeCharacterBody());
            if(recovery.clear)actor.position=recovery.position;
            runtime.movementPedestrians[index]=actor.position;
        }
        if(world&&ped.bulletReaction.knockdown&&
            storylandAdvanceBulletKnockdown(runtime,*world,ped.bulletReaction,
                actor.position,actor.yaw,dt,int32_t(index))) {
            storylandInterruptAmbientRoutine(runtime,index);
            runtime.movementPedestrians[index]=actor.position;
            ped.melee={};ped.ranged={};ped.contact.clear();ped.combatSpeed=0;
            storylandClearVcsMedicTask(ped);storylandClearVcsFirefighterTask(ped);
            continue;
        }
        if(ped.bulletReaction.active(runtime.elapsed)) {
            storylandInterruptAmbientRoutine(runtime,index);
            ped.melee={};ped.ranged={};ped.contact.clear();ped.combatSpeed=0;
            storylandClearVcsMedicTask(ped);
            storylandClearVcsFirefighterTask(ped);
            continue;
        }
        if(storylandPlayerReactionHoldsTarget(runtime.playerReaction,StorylandReactionTargetKind::Ambient,
            int32_t(index),ped.stats.modelId)) {
            storylandInterruptAmbientRoutine(runtime,index);
            ped.melee={};ped.ranged={};ped.combatSpeed=0;
            storylandClearVcsMedicTask(ped);
            storylandClearVcsFirefighterTask(ped);
            continue;
        }
        ped.routine.advance(dt);
        const bool fleeTimerExpired=ped.fleeActive&&ped.timer<=dt;
        ped.timer=std::max(0.0f,ped.timer-dt);
        const bool civilian=ped.scriptHandle<0&&!ped.fortBaxterSoldier&&!ped.policePursuing&&
            ped.serviceRole==StorylandServiceRole::Civilian&&ped.stats.valid&&
            (ped.stats.pedType==4||ped.stats.pedType==5||
             ped.stats.pedType==18||ped.stats.pedType==20);
        const bool aggressiveTarget=runtime.aggressivePedestrians&&civilian&&ped.health>0&&
            runtime.health>0&&!runtime.wastedActive&&
            (!runtime.missionEnvironment||!runtime.missionEnvironment->cutscene.playing)&&
            distance(actor.position,player)<28.0f&&
            std::fabs(actor.position.z-player.z)<3.0f;
        if(ped.playOptionHostile&&!aggressiveTarget) {
            ped.playOptionHostile=false;
            if(!ped.playerDamaged) {
                ped.hostile=false;ped.melee={};ped.ranged={};ped.combatSpeed=0.0f;
                ped.state=StorylandPedState::Walk;
            }
        } else if(aggressiveTarget&&!ped.playOptionHostile&&!ped.hostile) {
            ped.playOptionHostile=true;
            ped.hostile=true;ped.clearFlee();ped.clearGunThreat();
            ped.weaponCooldown=std::max(ped.weaponCooldown,.25f);
        }
        const bool zombieControl=storylandHalloweenControlAllowed(runtime);
        const bool directZombiePursuit=ped.zombie.active&&!storylandLcsHalloweenAggressor(runtime,ped);
        const int zombieTargetIndex=zombieControl?storylandZombieSelectTarget(runtime,index,pedestrians,player):-2;
        const bool zombieTarget=zombieTargetIndex!=-2;
        const StorylandNativePoint zombieTargetPosition=zombieTargetIndex>=0?
            pedestrians[size_t(zombieTargetIndex)].position:player;
        if(ped.zombie.active) {
            ped.hostile=zombieTarget;ped.playOptionHostile=false;ped.ranged={};
            ped.clearFlee();ped.clearGunThreat();
            if(!zombieControl&&!runtime.crime.vcs)ped.melee={};
        }
        const int halloweenThreat=zombieControl?storylandHalloweenFindThreat(runtime,index,pedestrians):-1;
        if(halloweenThreat>=0&&!ped.zombie.active) {
            if(!ped.fleeActive||ped.halloweenFear) {
                ped.startFlee(pedestrians[size_t(halloweenThreat)].position,2.0f);
                ped.halloweenFear=true;
            }
        } else if(ped.halloweenFear) {
            ped.halloweenFear=false;
            if(ped.fleeActive&&!ped.fleeFromPlayer)ped.clearFlee();
        }
        bool danger=false;
        StorylandNativePoint dangerPosition;
        // Running is not an attack. Only an approaching vehicle on a collision
        // course causes an automatic flee response.
        if(!directZombiePursuit)for(size_t car=0;car<cars.size()&&car<runtime.vehicles.size();++car) {
            if(runtime.vehicles[car].craneCarried||!runtime.vehicles[car].collisionEnabled||
                !runtime.vehicles[car].visible)continue;
            const float signedSpeed=runtime.vehicles[car].speed;
            const float speed=std::fabs(signedSpeed);
            if(speed<4.0f) continue;
            if(std::fabs(actor.position.z-cars[car].position.z)>1.5f)continue;
            const float angle=cars[car].yaw*radians;
            const float dx=actor.position.x-cars[car].position.x;
            const float dy=actor.position.y-cars[car].position.y;
            const float along=(dx*std::cos(angle)+dy*std::sin(angle))*
                (signedSpeed<0?-1.0f:1.0f);
            const float lateral=std::fabs(-dx*std::sin(angle)+dy*std::cos(angle));
            if(along>0&&along<std::max(4.0f,speed*1.2f)&&lateral<2.1f) {
                danger=true;
                dangerPosition=cars[car].position;
                break;
            }
        }
        if(danger||cinematic) {
            storylandClearVcsMedicTask(ped);
            storylandClearVcsFirefighterTask(ped);
        }
        const bool medicWasTreating=ped.emergencyTreating;
        if(!danger&&!cinematic&&world&&paths.vcs&&storylandAdvanceVcsEmergencyMedic(runtime,pedestrians,index,dt,
            [&](const StorylandNativePoint& position) {
                uint8_t surface=0;
                return storylandTraceNativeGround(*world,
                    {position.x,position.y,position.z+.36f},
                    {position.x,position.y,position.z-1.64f},surface)<1.0f;
            },
            [&](const StorylandNativePoint& from,const StorylandNativePoint& desired) {
                const auto movement=storylandMoveAmbientPedestrian(runtime,*world,index,
                    from,desired,actor.yaw,dt,contactObstacles);
                if(movement.clear)actor.position=movement.position;
                runtime.movementPedestrians[index]=actor.position;
            })) {
            storylandInterruptAmbientRoutine(runtime,index);
            if(!medicWasTreating&&ped.emergencyTreating) {
                StorylandPlayTestSoundEvent speech(StorylandPlayTestSound::Damage);
                speech.speaker=int(index);speech.position=actor.position;speech.positioned=true;
                speech.nativeSpeech=0x8b;
                storylandStampCharacterSoundEvent(runtime,speech);
                runtime.soundEvents.push_back(speech);
            }
            continue;
        }
        if(!danger&&!cinematic&&world&&paths.vcs&&storylandAdvanceVcsFirefighter(
            runtime,pedestrians,cars,index,dt,
            [&](const StorylandNativePoint& from,const StorylandNativePoint& desired) {
                const auto movement=storylandMoveAmbientPedestrian(runtime,*world,index,
                    from,desired,actor.yaw,dt,contactObstacles);
                if(movement.clear)actor.position=movement.position;
                runtime.movementPedestrians[index]=actor.position;
            },
            [&](const StorylandNativePoint& from,const StorylandNativePoint& target) {
                return storylandTraceNativeSegment(*world,{from.x,from.y,from.z+1.0f},
                    {target.x,target.y,target.z+.35f})>=.99f;
            },
            [&](int32_t fireHandle,int32_t vehicleSlot) {
                auto& environment=*runtime.missionEnvironment;
                // The producer for a retail firefighter's spray is not yet mapped.
                // Use the native water-hit strength update as a bounded approximation.
                if(vehicleSlot>=0&&size_t(vehicleSlot)<runtime.vehicles.size()) {
                    auto& vehicle=runtime.vehicles[size_t(vehicleSlot)];
                    StorylandMissionEnvironment::ScriptFire waterTarget;
                    const auto& position=cars[size_t(vehicleSlot)].position;
                    waterTarget.position={position.x,position.y,position.z+.4f};
                    waterTarget.strength=vehicle.emergencyFireStrength;
                    storylandApplyWaterToFire(environment,waterTarget);
                    vehicle.emergencyFireStrength=waterTarget.strength;
                    if(waterTarget.suppressionPending)
                        vehicleParticle(runtime,StorylandParticleKind::Steam,
                            {position.x,position.y,position.z+.4f},{0,0,.15f},.8f,1.0f);
                    if(vehicle.emergencyFireStrength<0) {
                        storylandExtinguishPlayTestVehicle(runtime,size_t(vehicleSlot));
                        vehicle.emergencyFireIdentity=0;vehicle.emergencyFireStrength=1;
                    }
                } else {
                    const auto fire=environment.scriptFires.find(fireHandle);
                    if(fire!=environment.scriptFires.end()&&fire->second.active&&!fire->second.scriptOwned) {
                        StorylandNativePoint target{};
                        if(storylandVcsFireTargetPosition(environment,fire->second,target)) {
                            fire->second.position={target.x,target.y,target.z};
                            storylandApplyWaterToFire(environment,fire->second);
                        }
                    }
                }
            })) {storylandInterruptAmbientRoutine(runtime,index);continue;}
        if(ped.fleeActive) {
            if(ped.fleeFromPlayer)ped.fleePosition=player;
            if(fleeTimerExpired) {
                const float range=std::hypot(actor.position.x-ped.fleePosition.x,
                    actor.position.y-ped.fleePosition.y);
                if(ped.fleeFromPlayer&&range<30.0f)ped.timer=5;
                else {
                    const bool walking=ped.fleeWalking;
                    ped.clearFlee();ped.routine.rejoinRoute=true;
                    if(!ped.hostile&&!ped.policePursuing&&(ped.routine.nextRandom()&1u)) {
                        const float duration=walking?ped.routine.roadLookSeconds():2.5f;
                        ped.routine.begin(StorylandPedRoutinePhase::FinishFlee,duration);
                        ped.routine.fleeRecoveryWalking=walking;
                    }
                }
            }
        }
        if(directZombiePursuit) {
            ped.state=zombieTarget&&ped.coughTime<=0&&
                std::hypot(actor.position.x-zombieTargetPosition.x,actor.position.y-zombieTargetPosition.y)>StorylandBrawnZombie::arrivalRadius?
                StorylandPedState::Walk:StorylandPedState::Idle;
        } else if(danger)ped.startFlee(dangerPosition,2);
        else if(ped.coughTime>0||ped.threatWaiting)ped.state=StorylandPedState::Idle;
        else if(ped.fleeActive)ped.state=StorylandPedState::Flee;
        else if(ped.hostile) ped.state=StorylandPedState::Combat;
        else if(ped.timer==0)ped.state=StorylandPedState::Walk;
        if(!storylandAmbientRoutineAvailable(ped))storylandInterruptAmbientRoutine(runtime,index);
        else {
            auto& routine=ped.routine;
            const auto* currentLink=storylandAmbientPedestrianLink(paths,actor);
            if(routine.active()&&!routine.chatting()&&routine.remaining<=0&&
                (!routine.crossing()||!currentLink||!currentLink->crossesRoad))routine.clear();
            if((routine.rejoinRoute||!storylandAmbientPedestrianLink(paths,actor))&&
                routine.phase!=StorylandPedRoutinePhase::NoRoute) {
                const auto route=storylandRejoinPedestrianRoute(paths,actor);
                if(route.found) {
                    routine.rejoinRoute=false;
                    routine.routeNode=routine.routeNext=UINT32_MAX;
                } else if(!routine.active())routine.begin(StorylandPedRoutinePhase::NoRoute,1.0f);
            }
            storylandAdvanceAmbientChat(runtime,paths,world,pedestrians,index,dt);
            if(routine.active()) {ped.state=StorylandPedState::Idle;ped.combatSpeed=0;}
        }
        float speed=ped.state==StorylandPedState::Flee?
            (ped.fleeWalking?runtime.pedestrianWalkSpeed:runtime.pedestrianRunSpeed):
            ped.state==StorylandPedState::Walk?runtime.pedestrianWalkSpeed:0;
        const bool sprinting=directZombiePursuit&&ped.zombie.runner&&zombieTarget&&
            !ped.melee.active&&speed>0&&std::hypot(actor.position.x-zombieTargetPosition.x,
                actor.position.y-zombieTargetPosition.y)>3.0f;
        if(sprinting)speed=runtime.sprintSpeed;
        if(ped.melee.active) {speed=0;actor.yaw=ped.melee.heading;}
        if(speed>0&&ped.stats.valid&&runtime.missionEnvironment&&
            runtime.missionEnvironment->animationMovementSpeed) {
            const int32_t movement=sprinting?2:ped.state==StorylandPedState::Flee&&!ped.fleeWalking?1:0;
            const int32_t weapon=ped.weapon<runtime.weapons.size()?runtime.weapons[ped.weapon].nativeId:0;
            const int32_t group=storylandNativePedWeaponLocomotionGroup(paths.vcs,weapon,ped.stats.animationGroup);
            const float nativeSpeed=runtime.missionEnvironment->animationMovementSpeed(group,movement);
            if(std::isfinite(nativeSpeed)&&nativeSpeed>0)speed=nativeSpeed;
        }
        bool nearbyCrossingRoute=true;
        if(ped.patrol.group&&ped.patrol.role) {
            const auto projection=storylandRejoinPedestrianRoute(paths,actor);
            nearbyCrossingRoute=projection.found&&projection.separation<=2.0f;
        }
        bool crossingRoute=false;
        if(!directZombiePursuit&&nearbyCrossingRoute&&
            actor.node<paths.nodes.size()&&actor.nextNode<paths.nodes.size()) {
            const auto* crossing=storylandAmbientPedestrianLink(paths,actor);
            crossingRoute=crossing&&crossing->crossesRoad;
            bool approaching=false;
            if(crossingRoute&&!actor.crossingCommitted)for(size_t car=0;car<cars.size()&&car<runtime.vehicles.size();++car) {
                if(runtime.vehicles[car].craneCarried||!runtime.vehicles[car].collisionEnabled||
                    !runtime.vehicles[car].visible)continue;
                const auto& end=paths.nodes[actor.nextNode].position;
                if(storylandPedCrossingVehicleApproaches(actor.position,end,cars[car].position,
                    cars[car].yaw,runtime.vehicles[car].speed,runtime.vehicles[car].halfLength,
                    runtime.vehicles[car].halfWidth)) {approaching=true;break;}
            }
            if(storylandAmbientRoutineAvailable(ped)) {
                auto& routine=ped.routine;
                const bool newEdge=routine.routeNode!=actor.node||routine.routeNext!=actor.nextNode;
                if(newEdge) {
                    routine.routeNode=actor.node;routine.routeNext=actor.nextNode;routine.crossingReady=false;
                    if(routine.crossing())routine.clear();
                    if(crossingRoute&&actor.distance>.5f)actor.crossingCommitted=true;
                    else if(!crossingRoute&&actor.nextNode==actor.previousNode&&!routine.active())
                        routine.begin(StorylandPedRoutinePhase::DoubleBack,3.5f);
                }
                if(crossingRoute&&!actor.crossingCommitted) {
                    if(!routine.active()&&!routine.crossingReady)
                        routine.begin(crossing->trafficLight?StorylandPedRoutinePhase::TrafficLight:
                            StorylandPedRoutinePhase::CrossRoad,crossing->trafficLight?.5f:1.0f);
                    const bool green=storylandRetailPedestrianLight(runtime.trafficClockMilliseconds,paths.vcs)==
                        StorylandTrafficLight::Green;
                    if(storylandAdvancePedCrossingWait(routine,green,approaching)) {
                        speed=0;ped.state=StorylandPedState::Idle;
                    } else if(!routine.active())ped.state=StorylandPedState::Walk;
                }
                if(routine.active()) {speed=0;ped.state=StorylandPedState::Idle;}
            }
        }
        const bool winterWalking=world&&runtime.visibleArea==0&&!cinematic&&
            ped.state==StorylandPedState::Walk&&speed>.1f&&civilian&&
            storylandWinterElderly(ped.stats)&&!ped.hostile&&!ped.zombie.active&&
            !ped.fleeActive&&!ped.extendedCrouch&&!ped.melee.active&&!ped.ranged.active&&
            !ped.emergencyScriptOwned&&!ped.turfWarActorId&&!ped.patrol.group&&
            !ped.contact.active()&&!ped.populationFadeOut&&ped.renderAlpha==255;
        if(storylandWinterSlipDue(ped.winterSlipWait,runtime.winterSlipRandom,
            runtime.cheats.christmas,winterWalking,dt)) {
            const auto& position=actor.position;
            uint8_t surface=0;
            StorylandNativePoint normal{};
            const float ground=storylandTraceNativeGround(*world,
                {position.x,position.y,position.z+.20f},
                {position.x,position.y,position.z-.25f},surface,&normal);
            float water=0;
            const bool wet=storylandNativeWaterHeight(*world,position.x,position.y,water)&&
                water>position.z+.02f;
            const bool exposed=storylandTraceNativeBuildings(*world,
                {position.x,position.y,position.z+1.8f},
                {position.x,position.y,position.z+50.0f})>=.999f;
            const auto duration=[&](int32_t id) {
                if(runtime.missionEnvironment&&runtime.missionEnvironment->animationDuration) {
                    const float value=runtime.missionEnvironment->animationDuration(0,id);
                    if(std::isfinite(value)&&value>0.0f)return value;
                }
                return runtime.reactionBindings.duration?runtime.reactionBindings.duration(id,0):0.0f;
            };
            const auto flags=[&](int32_t id,uint16_t& value) {
                if(runtime.missionEnvironment&&runtime.missionEnvironment->animationAssociationFlags&&
                    runtime.missionEnvironment->animationAssociationFlags(0,id,value))return true;
                return runtime.reactionBindings.associationFlags&&
                    runtime.reactionBindings.associationFlags(id,0,value);
            };
            const uint32_t now=runtime.missionEnvironment?runtime.missionEnvironment->gameMilliseconds:
                runtime.trafficClockMilliseconds;
            if(std::isfinite(ground)&&ground>=0.0f&&ground<1.0f&&normal.z>.65f&&!wet&&exposed&&
                storylandBeginWinterSlip(ped.bulletReaction,paths.vcs,
                    storylandWinterRandom(runtime.winterSlipRandom)<.25f,runtime.elapsed,now,duration,flags)) {
                ped.state=StorylandPedState::Idle;ped.timer=0;ped.combatSpeed=0;
                ped.clearGunThreat();ped.contact.clear();
                runtime.movementPedestrians[index]=actor.position;
                continue;
            }
            // A sheltered or unsupported pedestrian can try again later.
            ped.winterSlipWait=10.0f;
        }
        const auto previous=actor;
        const bool fleeing=ped.state==StorylandPedState::Flee&&ped.fleeActive;
        const float headingRate=ped.stats.valid&&std::isfinite(ped.stats.headingChangeRate)?
            std::max(0.0f,ped.stats.headingChangeRate)*StorylandNativePhysicsRate:375.0f;
        bool followingAmbientRoute=false;
        if(directZombiePursuit&&zombieTarget&&speed>0) {
            const auto next=StorylandPedNavigation::step(
                {actor.position.x,actor.position.y,actor.position.z},actor.yaw,
                {zombieTargetPosition.x,zombieTargetPosition.y,zombieTargetPosition.z},
                speed,headingRate,dt,StorylandBrawnZombie::arrivalRadius);
            actor.position={next.position[0],next.position[1],next.position[2]};
            actor.yaw=next.heading;
            speed=dt>0?next.travelled/dt:0;
            if(speed<=.00001f)ped.state=StorylandPedState::Idle;
        } else if(fleeing&&speed>0) {
            const auto target=pedestrianFleeDestination(ped,actor,paths,world,dt);
            const auto next=StorylandPedNavigation::step(
                {actor.position.x,actor.position.y,actor.position.z},actor.yaw,
                {target.x,target.y,target.z},speed,headingRate,dt);
            actor.position={next.position[0],next.position[1],next.position[2]};
            actor.yaw=next.heading;
            speed=dt>0?next.travelled/dt:0;
        } else if(!directZombiePursuit) {
            size_t leader=SIZE_MAX;
            if(ped.patrol.group&&ped.patrol.role&&storylandPatrolFaction(ped)>=0)
                for(size_t other=0;other<pedestrians.size()&&other<runtime.pedestrians.size();++other)
                    if(runtime.pedestrians[other].patrol.group==ped.patrol.group&&
                        runtime.pedestrians[other].patrol.role==0&&storylandPatrolFaction(runtime.pedestrians[other])==storylandPatrolFaction(ped)) {
                        leader=other;break;
                    }
            if(leader!=SIZE_MAX) {
                const auto& lead=pedestrians[leader];
                auto target=storylandVcsFormationTarget(ped.patrol.role,
                    {lead.position.x,lead.position.y,lead.position.z},lead.yaw-90,ped.patrol.spacingRandom);
                bool followingNode=false;
                if(world) {
                    const auto clear=storylandTraceNativeSegment(*world,
                        {actor.position.x,actor.position.y,actor.position.z+1.0f},
                        {target[0],target[1],target[2]+1.0f})>=.99f;
                    if(clear)ped.patrol.seekNode=UINT32_MAX;
                    else {
                        const auto node=ped.patrol.seekNode;
                        if(node>=paths.nodes.size()||paths.nodes[node].disabled||
                            distance(actor.position,paths.nodes[node].position)<1.25f) {
                            ped.patrol.seekNode=StorylandLawNavigation::seekNode(paths,actor.position,
                                {target[0],target[1],target[2]},uint16_t(actor.routeSeed));
                        }
                        if(ped.patrol.seekNode<paths.nodes.size()) {
                            const auto& point=paths.nodes[ped.patrol.seekNode].position;
                            target={point.x,point.y,point.z};
                            followingNode=true;
                        }
                    }
                }
                float runSpeed=runtime.pedestrianRunSpeed;
                if(runtime.missionEnvironment&&runtime.missionEnvironment->animationMovementSpeed) {
                    const int32_t weapon=ped.weapon<runtime.weapons.size()?runtime.weapons[ped.weapon].nativeId:0;
                    const int32_t group=storylandNativePedWeaponLocomotionGroup(paths.vcs,weapon,ped.stats.animationGroup);
                    const float nativeRun=runtime.missionEnvironment->animationMovementSpeed(group,1);
                    if(std::isfinite(nativeRun)&&nativeRun>0)runSpeed=nativeRun;
                }
                const auto next=storylandStepPatrolFollower({actor.position.x,actor.position.y,actor.position.z},
                    actor.yaw,target,speed,speed>0?runSpeed:0,dt,ped.patrol.running,
                    !followingNode&&ped.patrol.waiting,headingRate);
                actor.position={next.position[0],next.position[1],next.position[2]};
                actor.yaw=next.heading;
                const float requestedDistance=std::hypot(actor.position.x-previous.position.x,
                    actor.position.y-previous.position.y);
                // Arrival and turning in place are not failed movement attempts.
                speed=dt>0?requestedDistance/dt:0;
                ped.patrol.running=next.running&&requestedDistance>.00001f;
                ped.patrol.waiting=!followingNode&&next.waiting;
                if(requestedDistance<.00001f)ped.state=StorylandPedState::Idle;
            } else if(speed>0) {
                const auto route=storylandPreviewPedestrianRoute(paths,actor,dt*speed);
                const auto next=StorylandPedNavigation::step(
                    {actor.position.x,actor.position.y,actor.position.z},actor.yaw,
                    {route.position.x,route.position.y,route.position.z},speed,headingRate,dt);
                actor.position={next.position[0],next.position[1],next.position[2]};
                actor.yaw=next.heading;
                speed=dt>0?next.travelled/dt:0;
                if(speed<=.00001f)ped.state=StorylandPedState::Idle;
                followingAmbientRoute=true;
            }
        }
        if(paths.vcs&&ped.fortBaxterSoldier&&world) {
            const StorylandNativeZone* base=nullptr;
            for(const auto& zone:world->zones.information)
                if(zone.name=="ARMYBAS") {base=&zone;break;}
            if(!base)base=world->zones.named("ARMYB");
            if(base&&!base->contains(actor.position)) {
                // Turn back on the same retail path; never let a generated
                // base patrol wander onto the streets outside the fence.
                actor=previous;
                followingAmbientRoute=false;
                if(previous.node<paths.nodes.size()&&previous.nextNode<paths.nodes.size()) {
                    const auto& backlinks=paths.nodes[previous.nextNode].links;
                    if(std::any_of(backlinks.begin(),backlinks.end(),[&](const auto& link) {
                        return link.target==previous.node;
                    })) {
                        const float edge=distance(paths.nodes[previous.node].position,
                            paths.nodes[previous.nextNode].position);
                        std::swap(actor.node,actor.nextNode);
                        actor.distance=std::max(0.0f,edge-previous.distance);
                        actor.yaw=std::remainder(actor.yaw+180.0f,360.0f);
                    }
                }
            }
        }
        if(world) {
            auto candidate=actor.position;
            uint8_t surface=0;
            const StorylandNativePoint top{candidate.x,candidate.y,previous.position.z+0.36f},bottom{candidate.x,candidate.y,previous.position.z-0.75f};
            const float hit=storylandTraceNativeGround(*world,top,bottom,surface);
            bool supported=true;
            if(hit<1)candidate.z=top.z+(bottom.z-top.z)*hit;
            else if(!world->collisionModels.empty()) {
                const StorylandNativePoint oldTop{previous.position.x,previous.position.y,previous.position.z+0.36f},
                    oldBottom{previous.position.x,previous.position.y,previous.position.z-0.75f};
                supported=storylandTraceNativeGround(*world,oldTop,oldBottom,surface)>=1;
                if(!supported)candidate=previous.position;
            }
            auto move=storylandMoveAmbientPedestrian(runtime,*world,index,
                previous.position,candidate,previous.yaw,dt,contactObstacles);
            if(speed>0&&(move.blocked||!supported)) {
                const float angle=std::atan2(candidate.y-previous.position.y,candidate.x-previous.position.x);
                for(float turn:{0.7f,-0.7f,1.4f,-1.4f}) {
                    const auto next=StorylandPedNavigation::step(
                        {previous.position.x,previous.position.y,previous.position.z},previous.yaw,
                        {previous.position.x+std::cos(angle+turn),previous.position.y+std::sin(angle+turn),
                            previous.position.z},speed,headingRate,dt);
                    StorylandNativePoint side{next.position[0],next.position[1],next.position[2]};
                    const StorylandNativePoint sideTop{side.x,side.y,side.z+0.36f},sideBottom{side.x,side.y,side.z-0.75f};
                    const float sideFloor=storylandTraceNativeGround(*world,sideTop,sideBottom,surface);
                    if(sideFloor>=1&&!world->collisionModels.empty())continue;
                    if(sideFloor<1)side.z=sideTop.z+(sideBottom.z-sideTop.z)*sideFloor;
                    const auto detour=storylandMoveAmbientPedestrian(runtime,*world,index,
                        previous.position,side,previous.yaw,dt,contactObstacles);
                    if(detour.clear&&!detour.blocked) {move=detour;actor.yaw=next.heading;break;}
                }
            }
            const float progress=std::hypot(move.position.x-previous.position.x,move.position.y-previous.position.y);
            if(ped.patrol.group&&ped.patrol.role) {
                if(speed>0&&(!move.clear||progress<speed*dt*.2f))ped.patrol.blockedSeconds+=dt;
                else ped.patrol.blockedSeconds=0;
                if(ped.patrol.blockedSeconds>3.0f)ped.patrol.clear();
            }
            if(ped.state!=StorylandPedState::Combat)
                storylandRecordPedContactFrame(ped.contact,speed*dt,progress,dt,
                    runtime.missionEnvironment?runtime.missionEnvironment->nativeFrameCounter:runtime.fallenWorldFrame);
            if(!move.clear || (speed>0&&!ped.contact.active()&&progress<speed*dt*0.2f)) {
                const float facing=actor.yaw;
                actor=previous;actor.blockedSeconds+=dt;
                actor.yaw=facing;
                if(ped.state==StorylandPedState::Walk&&!ped.contact.obstructed&&!ped.contact.active()) {
                    ped.state=StorylandPedState::Idle;ped.timer=.2f;
                }
                // Backtrack the same pedestrian edge without jumping to a node.
                if(fleeing&&actor.blockedSeconds>1.0f) {
                    ped.fleeNextNode=UINT32_MAX;ped.fleeRouteTime=0;
                } else if(actor.blockedSeconds>1.0f&&!ped.contact.active()&&actor.node<paths.nodes.size()&&actor.nextNode<paths.nodes.size()) {
                    const auto& links=paths.nodes[actor.nextNode].links;
                    if(std::any_of(links.begin(),links.end(),[&](const auto& l){return l.target==actor.node;})) {
                        const float edge=distance(paths.nodes[actor.node].position,paths.nodes[actor.nextNode].position);
                        std::swap(actor.node,actor.nextNode);actor.distance=std::max(0.0f,edge-actor.distance);
                        actor.previousNode=UINT32_MAX;actor.blockedSeconds=0;
                    }
                }
            } else {
                actor.position=move.position;actor.blockedSeconds=0;
                if(followingAmbientRoute) {
                    actor=storylandCommitPedestrianRoute(paths,previous,move.position,actor.yaw);
                    actor.blockedSeconds=0;
                }
                if(fleeing&&ped.fleeLastNode<paths.nodes.size()&&ped.fleeNextNode<paths.nodes.size()) {
                    actor.node=ped.fleeLastNode;actor.nextNode=ped.fleeNextNode;
                    actor.previousNode=UINT32_MAX;actor.crossingCommitted=false;
                    const auto& from=paths.nodes[actor.node].position;
                    const auto& to=paths.nodes[actor.nextNode].position;
                    const float length=distance(from,to);
                    actor.distance=length>.0001f?std::clamp(((actor.position.x-from.x)*(to.x-from.x)+
                        (actor.position.y-from.y)*(to.y-from.y)+(actor.position.z-from.z)*(to.z-from.z))/length,0.0f,length):0;
                }
                if(actor.node<paths.nodes.size()&&actor.nextNode<paths.nodes.size()) {
                    const auto& a=paths.nodes[actor.node].position;const auto& b=paths.nodes[actor.nextNode].position;
                    const float edge=distance(a,b),t=edge>0?std::clamp(actor.distance/edge,0.0f,1.0f):0;
                    actor.groundOffset=actor.position.z-(a.z+(b.z-a.z)*t);
                }
            }
            runtime.movementPedestrians[index]=actor.position;
            storylandPublishPedContact(contactObstacles,uint64_t(index)+1,actor.position,ped.contact);
        } else if(followingAmbientRoute)
            actor=storylandCommitPedestrianRoute(paths,previous,actor.position,actor.yaw);
        if(crossingRoute&&actor.node==previous.node&&speed>0&&!ped.routine.active()&&
            std::hypot(actor.position.x-previous.position.x,actor.position.y-previous.position.y)>.001f)
            actor.crossingCommitted=true;
        ped.zombie.sprinting=sprinting&&std::hypot(actor.position.x-previous.position.x,
            actor.position.y-previous.position.y)>.001f;
    }
    if(world)storylandResolvePedestrianContacts(runtime,*world,pedestrians,dt,contactObstacles);
    if(world)updatePedestrianSnowFootprints(runtime,*world,pedestrians,player);
    for(size_t index=0;index<cars.size()&&index<runtime.vehicles.size();++index) {
        const auto& position=cars[index].position;
        runtime.vehicles[index].scriptTravel.finish({position.x,position.y,position.z});
    }
    storylandRefreshPlayTestVehicles(runtime, paths, cars, player, runtime.vehicles.size(),world,&pedestrians);
    if (runtime.missionEnvironment) {
        for (size_t index = 0; index < cars.size() && index < runtime.vehicles.size(); ++index)
            storylandInitializeVcsVehicleComponents(runtime.vehicles[index], *runtime.missionEnvironment);
    }
    refreshMovementCars(runtime,cars);
}
static bool storylandUpdateEntryExitTransition(StorylandPlayTestRuntime& runtime,StorylandNativePoint& player,
    float& heading,float dt) {
    runtime.entryCooldown=std::max(0.0f,runtime.entryCooldown-dt);
    if(runtime.entryTransition>=0) {
        if(size_t(runtime.entryTransition)>=runtime.entryExits.size()) {
            runtime.entryTransition=-1;runtime.entryFade=0;return false;
        }
        runtime.entryTime+=dt;
        const auto& entry=runtime.entryExits[size_t(runtime.entryTransition)];
        if(runtime.entryTime<0.3f)runtime.entryFade=runtime.entryTime/0.3f;
        else {
            if(!runtime.entryWarped) {
                StorylandEntryExitWarp warp;
                if(!storylandResolveEntryExitWarp(entry,runtime.entryReverse,warp)) {
                    runtime.entryError="ENEX contains invalid destination coordinates or an area ID.";
                    runtime.entryErrorUntil=runtime.elapsed+5.0f;
                    runtime.entryTransition=-1;runtime.entryFade=0;runtime.entryCooldown=.5f;
                    return false;
                }
                const auto& destination=warp.position;
                const int area=warp.area;
                const bool needsStreaming = area!=runtime.visibleArea ||
                    std::hypot(destination.x-player.x,destination.y-player.y,
                        destination.z-player.z)>12.0f;
                if(needsStreaming) {
                    auto* environment=runtime.missionEnvironment;
                    if(!environment||!environment->loadScene) {
                        runtime.entryError="Interior scene streaming is unavailable.";
                        runtime.entryErrorUntil=runtime.elapsed+5.0f;
                        runtime.entryTransition=-1;runtime.entryFade=0;runtime.entryCooldown=.5f;
                        return false;
                    }
                    std::string error;
                    const int previousArea=environment->area;
                    environment->area=area;
                    if(!environment->loadScene({destination.x,destination.y,destination.z},error)) {
                        environment->area=previousArea;
                        runtime.entryError=error.empty()?"Interior scene could not be loaded.":error;
                        runtime.entryErrorUntil=runtime.elapsed+5.0f;
                        runtime.entryTransition=-1;runtime.entryFade=0;runtime.entryCooldown=.5f;
                        return false;
                    }
                }
                player=destination;
                heading=warp.heading;
                runtime.visibleArea=area;
                runtime.verticalSpeed=0;runtime.movementSpeed=0;runtime.grounded=true;
                runtime.entryWarped=true;runtime.entryNeedsLeave=true;
                runtime.entryCooldown=1;runtime.entryCameraResetPending=true;
                runtime.entryError.clear();
                if(runtime.missionEnvironment) {
                    auto& environment=*runtime.missionEnvironment;
                    environment.x=player.x;environment.y=player.y;environment.z=player.z;
                    environment.heading=heading-90.0f;environment.area=area;
                    environment.playerWalkTask.clear();
                }
            }
            runtime.entryFade=std::clamp(1.0f-(runtime.entryTime-0.3f)/0.3f,0.0f,1.0f);
        }
        if(runtime.entryTime>=0.6f) {runtime.entryTransition=-1;runtime.entryFade=0;}
        return true;
    }
    if(runtime.entryNeedsLeave) {
        bool withinMarker=false;
        for(const auto& entry:runtime.entryExits) {
            const bool forward=runtime.visibleArea==entry.sourceArea&&
                storylandEntryExitContains(entry,player);
            const bool reverse=runtime.visibleArea==entry.destinationArea&&
                storylandEntryExitContains(entry,player,true);
            if(forward||reverse) {withinMarker=true;break;}
        }
        if(!withinMarker)runtime.entryNeedsLeave=false;
        return false;
    }
    if(!runtime.playerControl||runtime.entryCooldown>0||runtime.occupiedVehicle>=0||
        runtime.vehicleAction!=StorylandPlayTestRuntime::VehicleAction::None)return false;
    for(size_t index=0;index<runtime.entryExits.size();++index) {
        const auto& entry=runtime.entryExits[index];
        const bool forward=runtime.visibleArea==entry.sourceArea&&
            storylandEntryExitOpen(entry,runtime.clockHour)&&storylandEntryExitContains(entry,player);
        const bool reverse=runtime.visibleArea==entry.destinationArea&&
            storylandEntryExitOpen(entry,runtime.clockHour,true)&&storylandEntryExitContains(entry,player,true);
        if(!forward&&!reverse)continue;
        runtime.entryTransition=int(index);runtime.entryReverse=!forward;
        runtime.entryTime=0;runtime.entryFade=0;runtime.entryWarped=false;
        return true;
    }
    return false;
}

StorylandPlayTestInput storylandDelayedMovementInput(StorylandPlayTestRuntime& runtime,
    const StorylandPlayTestInput& input,uint8_t delay) {
    auto& samples=runtime.drunkMovementHistory;
    for(size_t index=samples.size()-1;index>0;--index)samples[index]=samples[index-1];
    samples[0]={input.horizontal(),input.forwardAmount(),input.analogMovement};
    auto result=input;
    const auto& selected=samples[std::min(size_t(delay),samples.size()-1)];
    result.left=selected.horizontal<0;result.right=selected.horizontal>0;
    result.analogHorizontal=selected.horizontal;
    // CPad delays movement/steering, not accelerator, brake, fire or buttons.
    if(runtime.occupiedVehicle<0) {
        result.forward=selected.forward>0;result.backward=selected.forward<0;
        result.analogMovement=selected.analogMovement;
        result.analogForward=selected.forward;
    } else {
        result.analogMovement=selected.analogMovement||input.analogMovement;
        result.analogForward=input.forwardAmount();
    }
    return result;
}

bool storylandConsumeRestartOverride(StorylandMissionEnvironment& world,StorylandNativePoint& position,float& heading) {
    if(!world.nextRestartOverrideActive)return false;
    const auto& restart=world.nextRestartOverride;
    position={restart.x,restart.y,restart.z};heading=restart.heading+90.0f;
    world.nextRestartOverrideActive=false;return true;
}

bool storylandSniperBulletInArea(const StorylandPlayTestRuntime& runtime,const std::array<float,6>& bounds) {
    if(!runtime.sniperTraceActive)return false;
    const std::array<float,3> from{runtime.sniperTraceFrom.x,runtime.sniperTraceFrom.y,runtime.sniperTraceFrom.z};
    const std::array<float,3> to{runtime.sniperTraceTo.x,runtime.sniperTraceTo.y,runtime.sniperTraceTo.z};
    float lower=0,upper=1;
    // Preserve retail3C20F8's sorted-axis fractions (including its unusual
    // upper fraction and the Y-axis bypass), rather than replacing the test.
    for(size_t axis=0;axis<3;++axis) {
        const float minimum=std::min(from[axis],to[axis]),maximum=std::max(from[axis],to[axis]);
        if(!(minimum<bounds[axis+3]||bounds[axis]<maximum)) {
            if(axis==1)continue;
            return false;
        }
        const float extent=maximum-minimum;
        if(minimum<bounds[axis])lower=std::max(lower,extent>0?(bounds[axis]-minimum)/extent:FLT_MAX);
        if(bounds[axis+3]<maximum)upper=std::min(upper,extent>0?(maximum-bounds[axis+3])/extent:FLT_MAX);
    }
    return lower<=upper;
}

static bool updateScriptedPlayerVehicleEntry(StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& cars,const StorylandNativePoint& player) {
    auto* environment=runtime.missionEnvironment;
    if(!environment||environment->playerVehicleEntryTarget<0)return false;
    const int32_t handle=environment->playerVehicleEntryTarget;
    const auto found=environment->missionVehicles.find(handle);
    const auto cancel=[&]() {
        environment->playerVehicleEntryTarget=-1;
        environment->playerVehicleEntryAsPassenger=false;
        environment->playerWalkTask.clear();
    };
    if(found==environment->missionVehicles.end()||found->second.deleted||!found->second.alive||
        found->second.wrecked||runtime.busted||runtime.wastedActive) {cancel();return false;}
    const auto& scripted=found->second;
    const int32_t slot=scripted.spawnedSlot;
    if(slot<0||size_t(slot)>=cars.size()||size_t(slot)>=runtime.vehicles.size()||
        runtime.vehicles[size_t(slot)].scriptHandle!=handle) {
        environment->requestedModels.insert(scripted.model);
        return true;
    }
    const bool passenger=environment->playerVehicleEntryAsPassenger;
    if(runtime.occupiedVehicle==slot&&((runtime.playerVehicleSeat>=0)==passenger)) {
        cancel();return false;
    }
    if(runtime.occupiedVehicle>=0) {
        environment->playerWalkTask.clear();
        environment->playerExitVehicleRequested=true;
        return true;
    }
    auto& vehicle=runtime.vehicles[size_t(slot)];
    const auto& actor=cars[size_t(slot)];
    int32_t seat=-1;
    if(passenger) {
        const int32_t seats=vehicle.nativeDefinition.twoWheels()?1:
            vehicle.nativeDefinition.numberOfDoors>2?3:1;
        for(int32_t candidate=environment->playerAllowFrontPassenger?0:1;candidate<seats;++candidate) {
            if(!vehicle.nativeDefinition.vcsModelLayout&&
                environment->lcsExtendedWorld.frontSeatOnlyCharacters.count(1)&&candidate>0)continue;
            const bool occupied=storylandVcsServiceSeatOccupied(runtime,vehicle,candidate)||
                std::any_of(environment->missionCharacters.begin(),environment->missionCharacters.end(),
                [&](const auto& entry){return entry.second.alive&&entry.second.vehicle==handle&&
                    entry.second.passengerSeat==candidate;});
            if(!occupied) {seat=candidate;break;}
        }
        if(seat<0) {environment->playerWalkTask.clear();return true;}
    }
    if(runtime.vehicleAction!=StorylandVehicleAction::None) {
        environment->playerWalkTask.clear();
        if(passenger&&runtime.transitionVehicle==slot&&runtime.playerVehicleSeat<0)
            storylandBeginPlayTestVehicleEntry(runtime,cars,player,slot,seat);
        return true;
    }
    if(distance(player,actor.position)<=4.0f) {
        environment->playerWalkTask.clear();
        storylandBeginPlayTestVehicleEntry(runtime,cars,player,slot,seat);
        return true;
    }
    if(environment->cutscene.playing||environment->playerWarped||environment->playerPositionFrozen||
        environment->activeVcsCharacterAttachment(0)||runtime.playerWater.active)return true;
    const float c=std::cos(actor.yaw*radians),s=std::sin(actor.yaw*radians);
    const float dx=player.x-actor.position.x,dy=player.y-actor.position.y;
    const float along=dx*c+dy*s,left=-dx*s+dy*c;
    const float side=passenger?(seat%2==0?-1.0f:1.0f):(left<0?-1.0f:1.0f);
    const unsigned nativeSeat=seat<0?0u:unsigned(seat+1);
    float goalAlong=vehicle.nativeDefinition.seatPosition(nativeSeat)[1]-.45f;
    float goalLeft=side*(vehicle.halfWidth+.7f);
    if(left*side<0) {
        const float end=along<0?-1.0f:1.0f;
        goalAlong=end*(vehicle.halfLength+1.3f);
        goalLeft=(std::fabs(along)<vehicle.halfLength+.7f?(left<0?-1.0f:1.0f):side)*(vehicle.halfWidth+1.3f);
    } else if(std::fabs(along)>vehicle.halfLength+.7f&&std::fabs(left)<vehicle.halfWidth+.7f) {
        goalAlong=(along<0?-1.0f:1.0f)*(vehicle.halfLength+1.3f);
        goalLeft=side*(vehicle.halfWidth+1.3f);
    }
    auto& walk=environment->playerWalkTask;
    walk.active=true;walk.completed=false;walk.radius=.5f;
    walk.moveMode=vehicle.nativeDefinition.vcsModelLayout&&environment->playerScriptRunning?
        StorylandScriptPlayerMoveMode::Run:StorylandScriptPlayerMoveMode::Walk;
    walk.targetX=actor.position.x+c*goalAlong-s*goalLeft;
    walk.targetY=actor.position.y+s*goalAlong+c*goalLeft;
    walk.targetZ=actor.position.z;
    return true;
}

static bool storylandPlayerNavigationNodeUsable(const StorylandMissionEnvironment& environment,
    const StorylandNativePaths& paths, uint32_t index) {
    if (index >= paths.nodes.size()) return false;
    const auto& node = paths.nodes[index];
    if (node.vehicle || node.water) return false;
    bool enabled = !node.disabled;
    for (const auto& change : environment.roadChanges) {
        if (!change.vehicle && node.position.x >= change.bounds[0] && node.position.x <= change.bounds[3] &&
            node.position.y >= change.bounds[1] && node.position.y <= change.bounds[4] &&
            node.position.z >= change.bounds[2] && node.position.z <= change.bounds[5]) {
            enabled = change.enabled;
        }
    }
    return enabled;
}

static void storylandWaitForPlayerNavigation(StorylandMissionEnvironment& environment) {
    auto& navigation = environment.playerNavigation;
    navigation.clearRoute();
    navigation.seekWaitUntil = environment.gameMilliseconds + 500;
    if (!navigation.alternateObstructionHandling) return;
    environment.playerWaitState = 1;
    environment.playerWaitDeadline = navigation.seekWaitUntil;
    environment.playerWaitVersionB = false;
    environment.pedWaitStateMilliseconds[0] = 500;
}

static bool storylandResolvePlayerWalkSteering(StorylandMissionEnvironment& environment,
    const StorylandNativeWorld& world, const StorylandNativePoint& player,
    StorylandNativePoint& steering) {
    auto& navigation = environment.playerNavigation;
    const auto& task = environment.playerWalkTask;
    steering = {task.targetX, task.targetY, task.targetZ};
    if (!world.paths.vcs || !environment.playerCollisionEnabled) return true;
    const bool skipNodeSearch=navigation.seekNodes&&storylandVcsWithinSeekRadius(
        environment.playerVcsSeekNodeRadius,steering.x-player.x,steering.y-player.y);
    if (!skipNodeSearch && navigation.seekWaitUntil &&
        int32_t(environment.gameMilliseconds - navigation.seekWaitUntil) < 0) return false;
    if(!skipNodeSearch)navigation.seekWaitUntil = 0;
    const auto clear = [&](const StorylandNativePoint& from, const StorylandNativePoint& to) {
        return storylandTraceNativeSegment(world, {from.x, from.y, from.z + 1.0f},
            {to.x, to.y, to.z + 1.0f}) >= 1.0f;
    };
    const auto blocked = [&]() {
        storylandWaitForPlayerNavigation(environment);
        return false;
    };
    if (navigation.seekNodes && !skipNodeSearch) {
        const auto* paths = environment.pedestrianPaths;
        if (!paths) return blocked();
        if (clear(player, steering)) {
            navigation.clearRoute();
        } else {
            const auto& nodes = paths->nodes;
            if (navigation.seekRoute.empty() ||
                std::hypot(navigation.seekDestination[0] - steering.x,
                    navigation.seekDestination[1] - steering.y) > 1.0f) {
                navigation.clearRoute();
                navigation.seekDestination = {steering.x, steering.y};
                uint32_t start = UINT32_MAX, finish = UINT32_MAX;
                float startDistance = std::numeric_limits<float>::max();
                float finishDistance = startDistance;
                for (size_t index = 0; index < nodes.size(); ++index) {
                    if (!storylandPlayerNavigationNodeUsable(environment, *paths, uint32_t(index))) continue;
                    const auto& point = nodes[index].position;
                    const float from = std::hypot(player.x - point.x, player.y - point.y, player.z - point.z);
                    const float to = std::hypot(steering.x - point.x, steering.y - point.y, steering.z - point.z);
                    if (from < startDistance && clear(player, point)) {
                        start = uint32_t(index);
                        startDistance = from;
                    }
                    if (to < finishDistance && clear(point, steering)) {
                        finish = uint32_t(index);
                        finishDistance = to;
                    }
                }
                if (start == UINT32_MAX || finish == UINT32_MAX) return blocked();
                std::vector<float> distances(nodes.size(), std::numeric_limits<float>::max());
                std::vector<uint32_t> previous(nodes.size(), UINT32_MAX);
                std::set<std::pair<float,uint32_t>> pending;
                distances[start] = 0;
                pending.emplace(0.0f, start);
                while (!pending.empty()) {
                    const uint32_t node = pending.begin()->second;
                    pending.erase(pending.begin());
                    if (node == finish) break;
                    for (const auto& link : nodes[node].links) {
                        if (!storylandPlayerNavigationNodeUsable(environment, *paths, link.target)) continue;
                        const auto& from = nodes[node].position;
                        const auto& to = nodes[link.target].position;
                        if (!clear(from, to)) continue;
                        const float next = distances[node] +
                            std::hypot(from.x - to.x, from.y - to.y, from.z - to.z);
                        if (next >= distances[link.target]) continue;
                        pending.erase({distances[link.target], link.target});
                        distances[link.target] = next;
                        previous[link.target] = node;
                        pending.emplace(next, link.target);
                    }
                }
                if (start != finish && previous[finish] == UINT32_MAX) return blocked();
                for (uint32_t node = finish; node != UINT32_MAX; node = previous[node]) {
                    navigation.seekRoute.push_back(node);
                    if (node == start) break;
                }
                std::reverse(navigation.seekRoute.begin(), navigation.seekRoute.end());
            }
            while (navigation.seekRouteCursor < navigation.seekRoute.size()) {
                const uint32_t node = navigation.seekRoute[navigation.seekRouteCursor];
                if (!storylandPlayerNavigationNodeUsable(environment, *paths, node)) return blocked();
                const auto& point = nodes[node].position;
                if (std::hypot(player.x - point.x, player.y - point.y) < .35f) {
                    ++navigation.seekRouteCursor;
                    continue;
                }
                navigation.seekNode = node;
                steering = point;
                break;
            }
            if (navigation.seekRouteCursor == navigation.seekRoute.size()) {
                navigation.clearRoute();
                if (!clear(player, steering)) return blocked();
            }
        }
    }
    if (!navigation.localAvoidanceSolver || clear(player, steering)) return true;
    const float dx = steering.x - player.x, dy = steering.y - player.y;
    const float distance = std::hypot(dx, dy);
    if (distance <= .05f) return blocked();
    const float heading = std::atan2(dy, dx);
    const float radius = std::min(2.0f, distance);
    float shortest = std::numeric_limits<float>::max();
    StorylandNativePoint detour = steering;
    // The host uses the same collision-tested local alternatives as its NPC
    // consumer; the retail navigation flags do not disable body collision.
    for (float turn : {.785398163f, -.785398163f, 1.570796327f, -1.570796327f,
        2.356194490f, -2.356194490f, 3.141592654f}) {
        const StorylandNativePoint candidate{player.x + std::cos(heading + turn) * radius,
            player.y + std::sin(heading + turn) * radius, player.z};
        if (!clear(player, candidate) || !clear(candidate, steering)) continue;
        const float length = radius + std::hypot(steering.x - candidate.x, steering.y - candidate.y);
        if (length < shortest) {
            shortest = length;
            detour = candidate;
        }
    }
    if (shortest == std::numeric_limits<float>::max()) return blocked();
    steering = detour;
    return true;
}

static StorylandLcsEntityExtensionState::Task* storylandRefreshLcsPlayerWalkTarget(
    StorylandMissionEnvironment& environment) {
    auto found=environment.lcsEntityExtension.tasks.find(1);
    if(found==environment.lcsEntityExtension.tasks.end()||found->second.objective!=13)return nullptr;
    auto& walk=environment.playerWalkTask;
    const auto target=environment.missionCharacters.find(found->second.target);
    if((!walk.active&&!walk.completed)||target==environment.missionCharacters.end()) {
        walk.clear();environment.playerNavigation.clearRoute();
        environment.lcsEntityExtension.tasks.erase(found);
        return nullptr;
    }
    const auto& character=target->second;
    auto& task=found->second;
    task.destination={character.x,character.y,character.z};
    task.radius=character.vehicle>=0&&!character.attached?3.0f:2.0f;
    if(character.vehicle>=0&&!character.attached) {
        const auto vehicle=environment.missionVehicles.find(character.vehicle);
        if(vehicle!=environment.missionVehicles.end()&&!vehicle->second.deleted)
            task.destination={vehicle->second.x,vehicle->second.y,vehicle->second.z};
    }
    walk.targetX=task.destination[0];walk.targetY=task.destination[1];walk.targetZ=task.destination[2];
    return &task;
}

void storylandUpdatePlayTestPlayer(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    StorylandNativePoint& player,float& heading,float cameraYaw,const StorylandPlayTestInput& rawInput,
    bool jump,bool interact,std::vector<StorylandNativeTrafficActor>& cars,float seconds) {
    for(auto& vehicle:runtime.vehicles)storylandUpdateIvHandling(vehicle,runtime.cheats.ivHandling);
    if(!runtime.paused&&!runtime.pauseMenu&&std::isfinite(seconds)&&seconds>0) {
        const bool walking=runtime.cheats.christmas&&runtime.visibleArea==0&&runtime.health>0&&
            runtime.grounded&&!runtime.jumpLaunching&&!runtime.playerWater.active&&
            !runtime.playerBulletReaction.knockdown&&runtime.occupiedVehicle<0&&
            runtime.vehicleAction==StorylandVehicleAction::None&&
            runtime.debugMovement==StorylandDebugMovement::Walking&&
            (!runtime.missionEnvironment||(!runtime.missionEnvironment->cutscene.playing&&
                !runtime.missionEnvironment->playerPositionFrozen&&
                runtime.missionEnvironment->playerAttachedVehicle<0&&
                !runtime.missionEnvironment->activeVcsCharacterAttachment(runtime.crime.vcs?0:1)));
        storylandUpdateSnowFootsteps(runtime.snowFootprints,runtime.playerSnowFootsteps,
            world,player,heading,walking);
    }
    if(!runtime.paused&&!runtime.pauseMenu&&std::isfinite(seconds)&&seconds>0) {
        const auto* roadChanges=runtime.missionEnvironment?&runtime.missionEnvironment->roadChanges:nullptr;
        const auto destination=storylandResolveMissionGpsDestination(runtime.pauseMapWaypoint,
            runtime.missionEnvironment,player,runtime.missionRoutesEnabled,world.paths.vcs);
        runtime.gpsRoute.update(world.paths,player,destination,
            runtime.extendedAndSaFeatures,roadChanges);
    }
    if(!runtime.paused&&!runtime.pauseMenu&&std::isfinite(seconds)&&seconds>0) {
        runtime.playerAnimationMoveDelta={};
        runtime.playerAnimationMoveDeltaValid=false;
    }
    if(!runtime.paused&&!runtime.pauseMenu&&std::isfinite(seconds)&&seconds>0)
        storylandApplyPlayerVehicleDisplacement(runtime,world,player);
    runtime.playerSprintActive = false;
    storylandUpdateAdrenaline(runtime);
    if(world.paths.vcs&&runtime.missionEnvironment&&!runtime.paused&&!runtime.pauseMenu&&
        runtime.health>0&&std::isfinite(seconds)&&seconds>0&&!runtime.playerJetSkiFallActive&&
        !runtime.playerBulletReaction.knockdown&&
        runtime.vehicleAction==StorylandVehicleAction::None&&
        runtime.playerReaction.action!=StorylandPlayerReaction::EvadeDive)
        storylandAdvanceVcsFootstepMarkCounter(runtime.missionEnvironment->playerVcsFootstepMarks);
    if(runtime.playerRagdoll.active||(runtime.playerRagdoll.requested&&!runtime.playerRagdoll.failed)) {
        player=runtime.playerPosition;
        runtime.playerBulletReaction={};runtime.playerJetSkiFallActive=false;
        return;
    }
    if(runtime.playerBulletReaction.knockdown&&!runtime.paused&&!runtime.pauseMenu&&
        std::isfinite(seconds)&&seconds>0) {
        auto* environment=runtime.missionEnvironment;
        const bool owned=runtime.playerBulletReaction.dying?
            (runtime.occupiedVehicle<0&&(!environment||(!environment->cutscene.playing&&
                !environment->playerWarped&&!environment->activeVcsCharacterAttachment(0)))):
            storylandPlayerBulletReactionAllowed(runtime);
        if(!owned)runtime.playerBulletReaction={};
        else {
            refreshMovementCars(runtime,cars);
            if(storylandAdvanceBulletKnockdown(runtime,world,runtime.playerBulletReaction,
                player,heading,seconds,-1,&runtime.playerWater)) {
                runtime.grounded=runtime.playerBulletReaction.fall.grounded;
                runtime.verticalSpeed=runtime.playerBulletReaction.fall.velocity[2];
                runtime.airborneTime=runtime.grounded||runtime.playerWater.active?0:
                    runtime.airborneTime+std::min(seconds,.1f);
                runtime.playerPosition=player;runtime.movementSpeed=0;runtime.playerMoveBlend=0;
                runtime.playerFall={};runtime.landingTime=0;runtime.jumpButtonHeld=jump;
                return;
            }
        }
    }
    if(runtime.playerJetSkiFallActive&&!runtime.paused&&!runtime.pauseMenu&&
        std::isfinite(seconds)&&seconds>0) {
        refreshMovementCars(runtime,cars);
        if(updateVcsJetSkiPlayerFall(runtime,world,player,heading,seconds))return;
    }
    if(runtime.paused||runtime.pauseMenu||runtime.health<=0||!std::isfinite(seconds)||seconds<=0) return;
    const float dt=std::min(seconds,0.1f);
    const bool jumpPressed=jump&&!runtime.jumpButtonHeld;
    runtime.jumpButtonHeld=jump;
    runtime.playerPosition=player;
    auto* environment=runtime.missionEnvironment;
    auto& sprintState=runtime.playerSprint;
    if(environment&&runtime.cheats.unlimitedSprint&&environment->playerSprintEnergy<environment->playerSprintMaximum)
        environment->playerSprintEnergy=environment->playerSprintMaximum;
    if(!sprintState.association&&runtime.playerSprintBlend>0) {
        sprintState.association=true;
        sprintState.blendDelta=runtime.playerSprintFading?-1.0f:2.0f;
    }
    runtime.playerSprintBlend=StorylandSprint::advanceBlend(sprintState,runtime.playerSprintBlend,dt);
    runtime.playerSprintFading=sprintState.blendDelta<0;
    if(environment&&sprintState.movementState!=5) {
        StorylandSprint::recover(environment->playerSprintEnergy,environment->playerSprintMaximum,
            dt*StorylandNativePhysicsRate,sprintState.movementState==4?.3f:1.0f,
            world.paths.vcs?environment->drunkVisualIntensity:0);
    }
    sprintState.movementState=1;
    const bool ordinaryFootPose=runtime.occupiedVehicle<0&&
        runtime.vehicleAction==StorylandVehicleAction::None&&runtime.grounded&&
        !runtime.jumpLaunching&&!runtime.playerWater.active&&!runtime.extendedMovement.busy()&&
        runtime.debugMovement==StorylandDebugMovement::Walking;
    if(!ordinaryFootPose) {
        sprintState.walkStartTime=-1;
        sprintState.tiredBlend=0;
        sprintState.tiredTime=-1;
        sprintState.tiredBlendDelta=0;
    } else if(sprintState.walkStartRunning()) {
        sprintState.walkStartTime+=dt;
        if(!sprintState.walkStartRunning())sprintState.walkStartTime=-1;
    }
    StorylandSprint::advanceTired(sprintState,dt);
    if(world.paths.vcs&&environment&&!environment->playerWalkTask.active)
        environment->playerNavigation.clearRoute();
    int32_t remoteSlot=-1;
    bool vcsRemote=false;
    if(world.paths.vcs&&environment&&environment->remoteVehicle>=0) {
        const auto owner=environment->missionVehicles.find(environment->remoteVehicle);
        if(owner==environment->missionVehicles.end()||owner->second.deleted||owner->second.wrecked)
            environment->remoteVehicle=-1;
        else remoteSlot=storylandVcsRemoteVehicleSlot(runtime);
        if(remoteSlot<0||size_t(remoteSlot)>=cars.size()) {runtime.movementSpeed=0;return;}
        vcsRemote=true;
    }
    if(world.paths.vcs&&environment&&!vcsRemote&&
        (environment->playerPositionFrozen||environment->cutscene.playing||
            environment->activeVcsCharacterAttachment(0))) {
        environment->playerWalkTask.clear();
        environment->playerNavigation.clearRoute();
        runtime.movementSpeed=0;
        return;
    }
    if(!vcsRemote)storylandRecoverFallenPlayer(runtime,world,player,cars);
    if (world.paths.vcs && environment && !vcsRemote) {
        float waterHeight = 0;
        const bool inWater = runtime.occupiedVehicle < 0 &&
            deepCharacterWater(world, player, waterHeight);
        auto& boundary = environment->vcsSwimmingBoundary;
        const float force = boundary.advance(player.x, player.y, inWater, dt);
        if (inWater) {
            boundary.advanceCurrent(force, runtime.playerMass, dt, StorylandNativePhysicsRate);
        }
    }
    auto input=storylandDelayedMovementInput(runtime,rawInput,environment?environment->drunkInputDelay:0);
    if(!storylandPlayerBulletReactionAllowed(runtime)) {
        runtime.playerBulletReaction.animation=-1;
        runtime.playerBulletReaction.duration=0;
    }
    if(storylandPlayerBulletReactionActive(runtime)) {
        input={};jump=false;interact=false;
        runtime.movementSpeed=0;runtime.playerMoveBlend=0;
        runtime.playerStopVariant=-1;runtime.playerStopTime=0;
        runtime.extendedMovement.crouchMoveBlend=0;
    }
    if(!runtime.playerControl||(!world.paths.vcs&&environment&&environment->lcsExtendedWorld.scriptInputPause)) {
        input={};jump=false;interact=false;
    }
    if(!world.paths.vcs)remoteSlot=storylandRemoteVehicleSlot(runtime);
    const bool remote=remoteSlot>=0&&size_t(remoteSlot)<cars.size();
    if(!world.paths.vcs&&runtime.missionEnvironment&&runtime.missionEnvironment->remoteControl.vehicle>=0&&
        (!remote||runtime.missionEnvironment->remoteControl.ending))return;
    if(!world.paths.vcs&&remote&&runtime.vehicles[size_t(remoteSlot)].nativeDefinition.modelId==169&&
        (runtime.vehicles[size_t(remoteSlot)].water.immersion>0||
            storylandRcBanditHitsWheels(runtime,cars,size_t(remoteSlot)))) {
        if(storylandDetonateRemoteVehicle(runtime,true))return;
    }
    const int controlledVehicle=remote?remoteSlot:runtime.occupiedVehicle;
    if(runtime.pendingBikeImpactVehicle>=0&&runtime.pendingBikeImpactVehicle!=runtime.occupiedVehicle) {
        runtime.pendingBikeImpactVehicle=-1;
        runtime.pendingBikeImpact={};
    }
    const bool scriptedVehicleEntry=!remote&&updateScriptedPlayerVehicleEntry(runtime,cars,player);
    if(scriptedVehicleEntry) {input={};jump=false;interact=false;}
    const bool scriptedExit=environment&&environment->playerExitVehicleRequested&&runtime.occupiedVehicle>=0;
    if(scriptedExit)interact=true;
    if(environment&&environment->inVehicle&&std::any_of(environment->garages.begin(),environment->garages.end(),
        [&](const auto& garage){return garage.serviceVehicle==environment->occupiedMissionVehicle&&garage.serviceUntil!=0;})) {
        input={};input.handbrake=true;interact=false;jump=false;
    }
    const bool manualMovementLock=remoteSlot<0&&environment&&environment->manualAim.forced&&
        !environment->camera.active&&!environment->cutscene.playing&&
        runtime.occupiedVehicle<0&&!environment->activeVcsCharacterAttachment(0)&&
        !runtime.playerWater.active&&runtime.entryTransition<0&&
        runtime.vehicleAction==StorylandPlayTestRuntime::VehicleAction::None;
    const bool scriptedWait=!remote&&environment&&
        storylandVcsWaitBlocksMovement(environment->playerWaitState);
    if(manualMovementLock||scriptedWait) {input={};jump=false;interact=false;}
    bool scriptedWalk=false,scriptedWalkSteering=false;
    StorylandNativePoint scriptedWalkTarget;
    auto* trackedWalk=!world.paths.vcs&&environment?storylandRefreshLcsPlayerWalkTarget(*environment):nullptr;
    const auto walkArrived=[&]() {
        const auto& task=environment->playerWalkTask;
        return trackedWalk?environment->gameMilliseconds>0&&
            std::hypot(task.targetX-player.x,task.targetY-player.y,task.targetZ-player.z)<=trackedWalk->radius:
            storylandScriptPlayerWalkArrived(task,player.x,player.y);
    };
    if(environment&&(environment->playerWalkTask.active||trackedWalk)) {
        auto& task=environment->playerWalkTask;
        const bool invalid=!storylandValidScriptPlayerWalkTask(task)||runtime.busted||runtime.wastedActive||
            environment->playerWarped||environment->playerPositionFrozen||environment->cutscene.playing||
            (world.paths.vcs?environment->activeVcsCharacterAttachment(0):
                environment->playerAttachedVehicle>=0)||runtime.playerWater.active||remote||
            runtime.vehicleAction==StorylandVehicleAction::Enter||runtime.vehicleAction==StorylandVehicleAction::Hijack;
        if(invalid) {
            task.clear();
            if(trackedWalk) {
                environment->lcsEntityExtension.tasks.erase(1);
                trackedWalk=nullptr;
                environment->playerNavigation.clearRoute();
            }
            if(world.paths.vcs)environment->playerNavigation.clearRoute();
        }
        else if(controlledVehicle<0&&runtime.vehicleAction==StorylandVehicleAction::None&&
            runtime.entryTransition<0&&!scriptedWait&&!manualMovementLock) {
            scriptedWalk=true;
            input={};
            const auto running=environment->lcsEntityExtension.runningOverrides.find(1);
            input.running=world.paths.vcs?task.moveMode!=StorylandScriptPlayerMoveMode::Walk:
                !trackedWalk&&running!=environment->lcsEntityExtension.runningOverrides.end()&&running->second;
            input.sprinting=world.paths.vcs&&task.moveMode==StorylandScriptPlayerMoveMode::Sprint;
            jump=false;interact=false;
            runtime.playerStopVariant=-1;runtime.playerStopTime=0;
            runtime.playerAiming=false;runtime.manualAimActive=false;runtime.freeAimActive=false;
            storylandClearPlayTestTarget(runtime);
            if(walkArrived()) {
                task.active=false;task.completed=true;
                if(trackedWalk&&std::hypot(task.targetX-player.x,task.targetY-player.y)>.001f) {
                    const float desired=std::atan2(task.targetY-player.y,task.targetX-player.x)/radians;
                    heading+=std::clamp(std::remainder(desired-heading,360.0f),-420.0f*dt,420.0f*dt);
                }
                if(world.paths.vcs)environment->playerNavigation.clearRoute();
            } else if((!trackedWalk||environment->gameMilliseconds>0)&&
                storylandResolvePlayerWalkSteering(*environment,world,player,scriptedWalkTarget)) {
                scriptedWalkSteering=true;
                input.forward=true;
                if(world.paths.vcs&&environment->playerAvoidUnsupportedForwardStep) {
                    float originOffset=0;
                    const bool metadata=environment->characterOriginOffset&&
                        environment->characterOriginOffset(0,originOffset)&&std::isfinite(originOffset);
                    const bool supported=metadata&&storylandVcsPedForwardSupportProbe(world,true,
                        runtime.health>0,false,player,scriptedWalkTarget,heading-90.0f,originOffset).supported;
                    if(!supported) {input.forward=false;scriptedWalkSteering=false;}
                }
                cameraYaw=std::atan2(scriptedWalkTarget.y-player.y,scriptedWalkTarget.x-player.x)/radians;
            }
        }
    }
    if(!scriptedWalk&&remoteSlot<0&&runtime.debugMovement!=StorylandDebugMovement::Walking && runtime.playerControl &&
        runtime.occupiedVehicle<0 && runtime.entryTransition<0 &&
        runtime.vehicleAction==StorylandPlayTestRuntime::VehicleAction::None) {
        const auto previous=player;
        player=storylandMoveDebugPlayer(world,player,cameraYaw,input,runtime.debugMovement,
            runtime.debugMoveSpeed,dt);
        runtime.movementSpeed=std::hypot(player.x-previous.x,player.y-previous.y,player.z-previous.z)/dt;
        runtime.playerPosition=player;
        runtime.verticalSpeed=0;
        runtime.airborneTime=0;
        runtime.landingTime=0;
        runtime.playerFall={};
        runtime.grounded=false;
        runtime.jumpLaunching=false;runtime.jumpFromLaunch=false;runtime.jumpHorizontalValid=false;
        runtime.jumpLaunchTime=0;
        runtime.playerStopVariant=-1;runtime.playerStopTime=0;
        storylandStepWaterCharacter(runtime.playerWater,player.z,0,false,true,false,false,dt,world.paths.vcs);
        if(std::hypot(player.x-previous.x,player.y-previous.y)>0.001f)
            heading=std::atan2(player.y-previous.y,player.x-previous.x)/radians;
        return;
    }
    refreshMovementCars(runtime,cars);
    if(!remote&&updateDetachedVehicleExit(runtime,world,player,heading,dt,cars))return;
    if(!remote&&storylandUpdateEntryExitTransition(runtime,player,heading,dt))return;
    if(!world.paths.vcs&&!runtime.playerControl&&!scriptedWalk&&!scriptedVehicleEntry&&
        !scriptedExit&&runtime.vehicleAction!=StorylandVehicleAction::Exit) {
        if(runtime.missionEnvironment&&(runtime.missionEnvironment->applyPlayerCarBrakes||runtime.missionEnvironment->playerCarBrakes)&&controlledVehicle>=0&&
            size_t(controlledVehicle)<runtime.vehicles.size()) {
            auto& vehicle=runtime.vehicles[size_t(controlledVehicle)];
            vehicle.handbrake=true;vehicle.braking=true;vehicle.throttle=0;
            const float speed=std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicle.verticalSpeed);
            if(speed>14.0f) {
                const float scale=14.0f/speed;
                vehicle.speed*=scale;vehicle.lateralSpeed*=scale;vehicle.verticalSpeed*=scale;
            }
            vehicle.speed=approach(vehicle.speed,0,dt*vehicle.handlingBrake*1.4f*std::max(0.5f,vehicle.traction));
        }
        if(!remote&&controlledVehicle>=0&&size_t(controlledVehicle)<cars.size()&&
            size_t(controlledVehicle)<runtime.vehicles.size()&&runtime.missionEnvironment) {
            const auto& vehicle=runtime.vehicles[size_t(controlledVehicle)];
            const auto state=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
            if(state!=runtime.missionEnvironment->missionVehicles.end()&&lcsScriptBoatPhysics(vehicle,&state->second)) {
                // Input suppression does not detach a seated player from the
                // STATUS_PHYSICS boat already advanced by the traffic tick.
                player=cars[size_t(controlledVehicle)].position;
                heading=cars[size_t(controlledVehicle)].yaw;
                runtime.playerPosition=player;
            }
        }
        return;
    }
    if(!remote) {
        using VehicleAction = StorylandPlayTestRuntime::VehicleAction;
        if(runtime.missionEnvironment&&runtime.occupiedVehicle<0&&
            runtime.vehicleAction==VehicleAction::None&&
            !runtime.missionEnvironment->activeVcsCharacterAttachment(0)&&!runtime.playerWater.active&&
            !runtime.missionEnvironment->cutscene.playing&&!runtime.missionEnvironment->camera.active&&
            !manualMovementLock&&!scriptedWait&&(jump||interact||input.sprinting)) {
            auto& crouch=runtime.missionEnvironment->playerCrouch;
            if(crouch.requested||crouch.active) {
                storylandClearCrouch(crouch,runtime.missionEnvironment->gameMilliseconds);
                crouch.requested=false;
            }
        }
        if (interact && runtime.vehicleAction == VehicleAction::None &&
            !runtime.extendedMovement.climbing()) {
            int target = runtime.occupiedVehicle;
            if (target < 0) {
                float nearest = 4.0f;
                for (size_t index = 0; index < cars.size() && index < runtime.vehicles.size(); ++index) {
                    const float separation = distance(cars[index].position, player);
                    const auto& candidate=runtime.vehicles[index];
                    auto access=vehicleAccessState(candidate);
                    access.driverProtected=storylandMissionDriverProtected(runtime,candidate);
                    if (separation < nearest&&storylandRetailVehicleCanEnter(access)&&
                        !scriptVehicleAccessBlocked(runtime,candidate,false)) {
                        nearest = separation;
                        target = int(index);
                    }
                }
            }
            if (target >= 0 && size_t(target) < cars.size() && size_t(target) < runtime.vehicles.size()) {
                auto& vehicle = runtime.vehicles[size_t(target)];
                if(!vehicle.nativeDefinition.retailTransitions) {
                    runtime.vehicleTransitionError="Entry and exit animation links are missing for vehicle model "+
                        std::to_string(vehicle.nativeDefinition.modelId);
                    return;
                }
                runtime.vehicleTransitionError.clear();
                if(scriptVehicleAccessBlocked(runtime,vehicle,runtime.occupiedVehicle>=0))return;
                runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::Normal;
                if(runtime.occupiedVehicle>=0) {
                    auto access=vehicleAccessState(vehicle);
                    float floor=0;
                    if(access.vcs&&(access.helicopter||access.hovercraft)) {
                        if(!vcsHelicopterHeightAboveSurface(world,cars[size_t(target)],vehicle,access.heightAboveGround)) {
                            runtime.vehiclePhysicsError="Could not check for a clear place to leave the helicopter.";
                            return;
                        }
                    } else if(vehicleGroundHeight(world,cars[size_t(target)].position.x,cars[size_t(target)].position.y,
                        cars[size_t(target)].position.z,floor))
                        access.heightAboveGround=std::max(0.0f,cars[size_t(target)].position.z-floor);
                    if(!storylandRetailVehicleCanExit(access)) {
                        bool passenger=runtime.playerVehicleSeat>=0;
                        if(environment)passenger=passenger||std::any_of(environment->missionCharacters.begin(),environment->missionCharacters.end(),
                            [&](const auto& entry){return entry.second.alive&&entry.second.vehicle==vehicle.scriptHandle&&entry.second.passengerSeat==0;});
                        if(!storylandRetailVehicleCanJumpOut(access,passenger))return;
                        runtime.vehicleEntryVariant=StorylandVehicleEntryVariant::MovingExit;
                    }
                }
                if (runtime.occupiedVehicle < 0) {
                    const int32_t seat = runtime.coopPreferredVehicleSeat ? runtime.coopPreferredVehicleSeat(target, player) : -1;
                    if (!storylandBeginPlayTestVehicleEntry(runtime, cars, player, target, seat)) return;
                } else {
                runtime.vehicleAction = VehicleAction::Exit;
                runtime.transitionVehicle = target;
                if(runtime.playerVehicleSeat<0)releaseVehicleDriverInput(vehicle);
                runtime.vehicleActionTime = 0;
                runtime.vehicleTransitionPrepared=false;runtime.vehiclePhase={};
                const auto& definition=vehicle.nativeDefinition;
                runtime.vehicleActionDuration=runtime.vehicleAction==VehicleAction::Exit?definition.exitSeconds:
                    definition.entrySeconds+(runtime.vehicleAction==VehicleAction::Hijack?definition.jackSeconds:0);
                runtime.vehicleActionStart = player;
                runtime.vehicleExitRight=false;
                runtime.vehicleWasParked=vehicle.parked;
                if(environment) {environment->playerExitVehicleRequested=false;environment->playerVehicleTransition=true;}
                const bool road=vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road;
                if(runtime.playerVehicleSeat<0&&!storylandVcsOrdinaryBoat(vehicle.nativeDefinition)&&
                    runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit)
                    vehicle.parked = true;
                if(!vehicle.positionFrozen&&runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit&&
                    runtime.playerVehicleSeat<0&&!storylandVcsOrdinaryBoat(vehicle.nativeDefinition)&&
                    !road)vehicle.speed=0;
                }
            }
        }
        if (!remote&&runtime.vehicleAction != VehicleAction::None) {
            const size_t target = size_t(runtime.transitionVehicle);
            if (target >= cars.size() || target >= runtime.vehicles.size()) {
                clearPlayerVehicleTransitionRequest(runtime);
                runtime.vehicleAction = VehicleAction::None;
                runtime.transitionVehicle = -1;
                runtime.vehicleTransitionPrepared=false;
                if(runtime.occupiedVehicle<0)runtime.playerVehicleSeat=-1;
                return;
            }
            auto& car = cars[target];
            auto& vehicle = runtime.vehicles[target];
            if(scriptVehicleAccessBlocked(runtime,vehicle,runtime.vehicleAction==VehicleAction::Exit)) {
                storylandCancelPassengerSideCarjack(runtime,vehicle);
                clearPlayerVehicleTransitionRequest(runtime);
                vehicle.parked=runtime.vehicleWasParked;runtime.vehicleAction=VehicleAction::None;
                if(runtime.occupiedVehicle<0)runtime.playerVehicleSeat=-1;
                runtime.transitionVehicle=-1;runtime.vehicleTransitionPrepared=false;return;
            }
            if (runtime.vehicleAction == VehicleAction::Hijack &&
                storylandMissionDriverProtected(runtime, vehicle)) {
                storylandCancelPassengerSideCarjack(runtime, vehicle);
                vehicle.parked = runtime.vehicleWasParked;
                clearPlayerVehicleTransitionRequest(runtime);
                runtime.vehicleAction = VehicleAction::None;
                runtime.transitionVehicle = -1;
                runtime.vehicleTransitionPrepared=false;
                if(runtime.occupiedVehicle<0)runtime.playerVehicleSeat=-1;
                return;
            }
            const bool passiveRoadExit=runtime.vehicleAction==VehicleAction::Exit&&
                vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road;
            if(!passiveRoadExit&&!storylandPlayerSeekingVehicle(runtime,target)&&!vehicle.positionFrozen&&
                runtime.vehicleEntryVariant!=StorylandVehicleEntryVariant::MovingExit&&
                runtime.playerVehicleSeat<0&&!storylandVcsOrdinaryBoat(vehicle.nativeDefinition))vehicle.speed=0;
            if(!vehicle.nativeDefinition.retailTransitions) {
                runtime.vehicleTransitionError="Entry and exit animations are not loaded for vehicle model "+
                    std::to_string(vehicle.nativeDefinition.modelId);
                vehicle.parked=runtime.vehicleWasParked;
                storylandCancelPassengerSideCarjack(runtime, vehicle);
                clearPlayerVehicleTransitionRequest(runtime);
                runtime.vehicleAction=VehicleAction::None;runtime.transitionVehicle=-1;
                runtime.vehicleTransitionPrepared=false;
                if(environment)environment->playerVehicleTransition=false;
                return;
            }
            updateRetailVehicleTransition(runtime,world,player,heading,cars,target,dt);
            if(runtime.vehicleAction!=VehicleAction::None&&!storylandPlayerSeekingVehicle(runtime,target)&&
                !storylandVcsOrdinaryBoat(vehicle.nativeDefinition)&&runtime.vehicleAction!=VehicleAction::Exit) {
                vehicle.parked=true;
                if(runtime.playerVehicleSeat<0&&!vehicle.positionFrozen)vehicle.speed=0;
            }
            return;
        }
    }
    if(controlledVehicle>=0&&size_t(controlledVehicle)<cars.size()&&size_t(controlledVehicle)<runtime.vehicles.size()) {
        runtime.jumpLaunching=false;runtime.jumpHorizontalValid=false;runtime.jumpFromLaunch=false;runtime.jumpLaunchTime=0;
        if(!remote) {runtime.playerFall={};runtime.landingTime=0;}
        runtime.playerStopVariant=-1;runtime.playerStopTime=0;
        auto& car=cars[size_t(controlledVehicle)];auto& vehicle=runtime.vehicles[size_t(controlledVehicle)];
        if(remote||runtime.playerVehicleSeat<0)vehicle.vcsTrafficRail.active=false;
        if(!remote&&runtime.pendingBikeImpactVehicle==controlledVehicle) {
            const auto impact=runtime.pendingBikeImpact;
            runtime.pendingBikeImpactVehicle=-1;
            runtime.pendingBikeImpact={};
            if(ejectBikeRider(runtime,world,player,heading,cars,size_t(controlledVehicle),impact))return;
        }
        if(remote&&!runtime.playerControl&&!world.paths.vcs) {runtime.movementSpeed=0;return;}
        if (vehicle.coopControlled) {
            player = car.position; heading = car.yaw; runtime.playerPosition = player;
            runtime.movementSpeed = 0;
            return;
        }
        if(scriptVehicleFrozen(runtime,vehicle)) {
            stopFrozenVehicle(vehicle);
            if(vehicle.craneCarried)vehicle.headlightsOn=false;
            refreshMovementCars(runtime,cars);
            if(!remote) {player=car.position;heading=car.yaw;runtime.playerPosition=player;}
            return;
        }
        if(!remote&&vehicle.nativeDefinition.vcsModelLayout&&
            (vehicle.nativeDefinition.nativeType==4||vehicle.nativeDefinition.vcsHovercraft())&&
            vehicle.nativeDefinition.domain==StorylandVehicleDomain::Air) {
            // Traffic advances the actual player body once, including control-
            // off frames. Later scripted STATUS_PHYSICS retains its own AI.
            player=car.position;heading=car.yaw;runtime.playerPosition=player;
            runtime.movementSpeed=0;
            return;
        }
        if(remote&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Air) {
            auto& task=environment->missionVehicles.at(vehicle.scriptHandle);
            const auto oldTask=task;
            const bool oldAi=vehicle.aiActive;const int8_t oldMission=vehicle.aiMission;
            const float turn=-input.horizontal();
            const float angle=(car.yaw+turn*90*dt)*radians;
            const bool helicopter=vehicle.nativeDefinition.nativeType==4;
            const float command=helicopter?float(input.forward)-float(input.backward):1.0f;
            task.targetX=car.position.x+std::cos(angle)*command*40;
            task.targetY=car.position.y+std::sin(angle)*command*40;
            task.targetZ=car.position.z+(float(input.ascend)-float(input.descend))*12;
            if(helicopter)task.targetZ=std::min(environment->rcHeliHeightLimit,task.targetZ);
            task.cruiseSpeed=helicopter?12.0f:input.forward?28.0f:18.0f;
            vehicle.aiActive=true;vehicle.aiMission=20;
            const bool crashed=storylandAdvanceVehicleFlight(runtime,vehicle,car,&world,dt);
            if(helicopter&&car.position.z>environment->rcHeliHeightLimit) {
                car.position.z=environment->rcHeliHeightLimit;
                vehicle.verticalSpeed=std::min(0.0f,vehicle.verticalSpeed);
            }
            task=oldTask;vehicle.aiActive=oldAi;vehicle.aiMission=oldMission;
            if(crashed) {
                task.x=car.position.x;task.y=car.position.y;task.z=car.position.z;
                std::string error;storylandExplodeScriptVehicle(*environment,vehicle.scriptHandle,error,runtime.crime.vcs);
            }
            runtime.movementSpeed=0;return;
        }
        if(!remote) {
            auto fall=vehicleBikeSpin(vehicle,car,bikePhysicsTime(runtime));
            const auto recorded=vehicleBikeRecordedImpact(vehicle,car,runtime.playerVehicleSeat<0);
            if(recorded.eject)fall=recorded;
            if(runtime.crime.vcs&&vehicle.nativeDefinition.twoWheels()&&vehicle.water.engineFlooded&&
                std::all_of(vehicle.wheelLineFractions.begin(),vehicle.wheelLineFractions.end(),
                    [](float fraction){return fraction==1.0f;})) {
                fall={};fall.eject=true;fall.animation=139;fall.nativeWaterFall=true;
            }
            if(fall.eject) {
                storylandEjectVcsMissionBikeRiders(runtime,car,vehicle,fall);
                if(ejectBikeRider(runtime,world,player,heading,cars,size_t(controlledVehicle),fall))return;
            }
        }
        if(!remote&&runtime.playerVehicleSeat>=0) {
            float headWater = 0;
            if (!vehicle.nativeDefinition.vcsModelLayout&&
                storylandNativeWaterHeight(world, car.position.x, car.position.y, headWater) &&
                headWater > car.position.z + vehicle.bodyHeight) {
                runtime.playerWater.air = std::max(0.0f, runtime.playerWater.air - dt);
                if (runtime.playerWater.air <= 0) runtime.inflictDamage(20*dt,0,
                    storylandNativeDrowningWeapon(runtime.crime.vcs),false);
            } else if(!runtime.crime.vcs)runtime.playerWater = {};
            player=car.position;heading=car.yaw;runtime.playerPosition=player;
            return;
        }
        if(!remote&&car.water&&lcsBoatPhysicsAvailable(vehicle)) {
            StorylandMissionEnvironment::VehicleScriptState local;
            auto* state=&local;local.engineOn=vehicle.engineOn;
            if(runtime.missionEnvironment) {
                const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
                if(found!=runtime.missionEnvironment->missionVehicles.end())state=&found->second;
            }
            // Script STATUS_PHYSICS takes control even with a seated player.
            // Otherwise native boat input drives the same propeller body.
            if(!lcsScriptBoatPhysics(vehicle,state)) {
                state->scriptStatus=0;state->drivingToTarget=false;
                advanceLcsScriptBoat(runtime,world,car,vehicle,*state,cars,size_t(controlledVehicle),dt,&input);
                refreshMovementCars(runtime,cars);
            }
            float headWater=0;
            if(storylandNativeWaterHeight(world,car.position.x,car.position.y,headWater)&&
                headWater>car.position.z+vehicle.bodyHeight) {
                runtime.playerWater.air=std::max(0.0f,runtime.playerWater.air-dt);
                if(runtime.playerWater.air<=0)runtime.inflictDamage(20*dt,0,
                    storylandNativeDrowningWeapon(runtime.crime.vcs),false);
            } else runtime.playerWater={};
            player=car.position;heading=car.yaw;runtime.playerPosition=player;
            return;
        }
        bool releaseBoatAnchor=!vehicle.nativeDefinition.vcsModelLayout;
        if(!remote&&car.water&&vehicle.nativeDefinition.vcsModelLayout&&
            (vehicle.nativeDefinition.nativeType==1||vehicle.nativeDefinition.nativeType==2)) {
            releaseBoatAnchor=true;
            if(environment&&vehicle.scriptHandle>=0) {
                const auto owner=environment->missionVehicles.find(vehicle.scriptHandle);
                releaseBoatAnchor=owner!=environment->missionVehicles.end()&&
                    owner->second.scriptStatus==0&&owner->second.driver==0;
            }
        }
        // Original CBoat status 0, 19FFC8..1A0008, releases the player driver's anchor.
        if(releaseBoatAnchor&&car.water) {
            vehicle.boatAnchored=false;vehicle.boatAnchorHeading=10000.0f;
            if(runtime.missionEnvironment) {
                const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
                if(found!=runtime.missionEnvironment->missionVehicles.end()) {
                    found->second.boatAnchored=false;found->second.boatAnchorHeading=10000.0f;
                }
            }
        }
        bool temporaryHandbrake=false;
        if(world.paths.vcs&&environment&&vehicle.scriptHandle>=0) {
            const auto scripted=environment->missionVehicles.find(vehicle.scriptHandle);
            temporaryHandbrake=scripted!=environment->missionVehicles.end()&&
                scripted->second.scriptStatus==3&&scripted->second.temporaryAction==5&&
                int32_t(environment->gameMilliseconds-scripted->second.temporaryActionUntil)<=0;
            if(temporaryHandbrake) {input={};input.handbrake=true;}
        }
        const bool scriptBrakes=runtime.missionEnvironment&&(runtime.missionEnvironment->applyPlayerCarBrakes||runtime.missionEnvironment->playerCarBrakes);
        const bool handbrake=StorylandVcsRetailQuirks::playerVehicleHandbrake(
            vehicle.nativeDefinition.vcsModelLayout,vehicle.nativeDefinition.handlingFlags,
            input.handbrake&&!temporaryHandbrake,temporaryHandbrake||scriptBrakes)||
            (car.water&&vehicle.boatAnchored);
        if(scriptBrakes) {
            const float speed=std::hypot(vehicle.speed,vehicle.lateralSpeed,vehicle.verticalSpeed);
            if(speed>14.0f) {
                const float scale=14.0f/speed;
                vehicle.speed*=scale;vehicle.lateralSpeed*=scale;vehicle.verticalSpeed*=scale;
            }
        }
        vehicle.handbrake=handbrake;
        const bool taxiDown=runtime.playerControl&&environment&&environment->padState[18]!=0;
        const bool oldTaxiPressed=taxiDown&&!runtime.vehicleTaxiButtonWasDown;
        runtime.vehicleTaxiButtonWasDown=taxiDown;
        bool taxiPressed=oldTaxiPressed;
        bool taxiMotion=vehicle.grounded&&std::fabs(vehicle.speed)>10;
        if(world.paths.vcs&&environment) {
            taxiPressed=runtime.playerControl&&storylandVcsPadState(*environment,13)!=0;
            // Preserve the legacy contact fallback where no native wheel trace is available.
            const float firstWheel=vehicle.contactsValid?vehicle.wheelLineFractions[0]:
                (vehicle.grounded?0.0f:1.0f);
            taxiMotion=storylandVcsTaxiBoostGate(vehicle.speed,vehicle.lateralSpeed,
                vehicleVerticalVelocity(vehicle),firstWheel,taxiPressed);
        }
        if(!remote&&environment&&environment->taxiBoost&&taxiPressed&&taxiMotion) {
            const int32_t model=int32_t(vehicle.nativeDefinition.modelId);
            const auto resolve=[&](int32_t alias){return environment->resolveObjectModel?environment->resolveObjectModel(alias):alias;};
            if(model==226||model==183||model==resolve(-959)||model==resolve(-937)) {
                // SLUS 0x13C550 queues event 20 for the taxi jump.
                if(world.paths.vcs&&environment->audioSubsystemEnabled&&environment->scriptSounds.size()<4096) {
                    StorylandMissionEnvironment::ScriptSound sound;
                    sound.id=20;
                    sound.position={car.position.x,car.position.y,car.position.z};
                    sound.vcsVehicleAudioEvent=20;
                    environment->scriptSounds.push_back(sound);
                }
                vehicle.verticalSpeed+=12.5f;vehicle.grounded=false;
                vehicle.angularVelocity[1]+=.5f;
            }
        }
        vehicle.headlightsOn=storylandVehicleLampsRequired(runtime,vehicle)&&vehicle.health>0;
        const bool engineRunning=!vehicle.water.engineFlooded&&vehicle.health>0&&vehicle.engineOn;
        const auto dragRacing=storylandDragRacingTuning(runtime.cheats.dragRacing,vehicle.nativeDefinition,
            !remote&&runtime.playerControl&&runtime.playerVehicleSeat<0&&!scriptBrakes,car.water);
        const bool nativeBoatPropulsion=!remote&&car.water&&
            storylandVcsBoatPropulsionAvailable(vehicle.nativeDefinition);
        const bool nativeBoatSteering=nativeBoatPropulsion&&vehicle.nativeDefinition.nativeType==1&&
            std::isfinite(vehicle.nativeDefinition.turnMass)&&vehicle.nativeDefinition.turnMass>0;
        float boatYawChange=0;
        const bool nativePedals=vehicle.nativeHandling&&
            !car.water&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road;
        const float transmissionSpeed=nativePedals?roadVehicleForwardSpeed(vehicle):vehicle.speed;
        const float command=engineRunning?float(input.forward)-float(input.backward):0.0f;
        StorylandVehiclePedals pedals;
        if(nativePedals) {
            const auto pressure=input.vehiclePedalPressures();
            pedals=storylandRetailVehiclePedals(transmissionSpeed,pressure[0],pressure[1]);
            if(!engineRunning)pedals.throttle=0;
            if(scriptBrakes)pedals={0,1,false};
            if(temporaryHandbrake)pedals={0,0,false};
            vehicle.throttle=pedals.throttle;
        } else if(nativeBoatPropulsion) {
            const auto pressure=input.vehiclePedalPressures();
            vehicle.boatAcceleratorInput=storylandVcsBoatThrottle(pressure[0],pressure[1],
                input.handbrake,vehicle.boatBrakeInput,dt*StorylandNativePhysicsRate);
            vehicle.throttle=engineRunning&&runtime.playerControl&&!scriptBrakes&&!vehicle.boatAnchored?
                vehicle.boatAcceleratorInput:0;
        } else vehicle.throttle=approach(vehicle.throttle,command,dt*4.0f);
        const float previousSpeed=vehicle.speed;
        const float traction=std::clamp(vehicle.traction,0.0f,5.0f)*dragRacing.grip;
        const float engine=std::clamp(vehicle.handlingEngine*
            std::sqrt(1500.0f/std::max(100.0f,vehicle.mass)),2.0f,28.0f)*
            (car.water?0.6f:1.0f);
        const float maximum=car.water?std::min(18.0f,vehicle.handlingTopSpeed):vehicle.handlingTopSpeed*dragRacing.forwardSpeed;
        const float reverseMaximum=car.water?std::min(5.0f,vehicle.handlingReverse):vehicle.handlingReverse;
        const bool braking=nativePedals?pedals.brake>0:
            command*vehicle.speed<0&&std::fabs(vehicle.speed)>0.3f;
        vehicle.braking=!temporaryHandbrake&&(braking||handbrake);
        const bool nativeTyres=vehicle.nativeHandling&&vehicle.nativeDefinition.hasNativeSuspension&&
            !car.water&&vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road;
        vehicle.tyreForcesApplied=false;
        vehicle.bikeTyreAcceleration=0;vehicle.bikeTyreAccelerationWorld={};
        vehicle.bikeLeanInput=vehicle.nativeDefinition.twoWheels()?
            StorylandBikeDynamics::leanInput(vehicle.bikeLeanInput,input.bikeLean,dt):0;
        float turn=-input.horizontal();
        if(world.paths.vcs&&environment) {
            const int16_t rawAxis=int16_t(std::lround(rawInput.horizontal()*128.0f));
            const int16_t drift=StorylandVcsIntoxication::advanceSteeringDrift(
                environment->drunkSteeringDrift,environment->drunkVisualIntensity,rawAxis);
            if(runtime.playerControl)turn-=float(drift)/128.0f;
        }
        if(temporaryHandbrake) {
            vehicle.steeringAngle=0;vehicle.steeringInput=0;vehicle.steeringInputValid=true;
        } else if(nativePedals) {
            const auto& definition=vehicle.nativeDefinition;
            if(!vehicle.steeringInputValid) {
                vehicle.steeringInput=storylandVehicleSteeringInputFromAngle(
                    vehicle.steeringAngle,definition.steeringLock);
                vehicle.steeringInputValid=true;
            }
            vehicle.steeringAngle=storylandVehicleSteeringAngle(vehicle.steeringInput,
                turn,definition.steeringLock,dt*dragRacing.steeringResponse);
        } else {
            const float steeringLimit=vehicle.handlingSteerLock/(1+std::fabs(vehicle.speed)*0.06f);
            vehicle.steeringAngle=approach(vehicle.steeringAngle,turn*steeringLimit,dt*120*dragRacing.steeringResponse);
            vehicle.steeringInputValid=false;
        }
        if(nativeBoatPropulsion) {
            const auto& definition=vehicle.nativeDefinition;
            const auto frame=storylandVehicleMatrixProduct(storylandVehicleMeshFrame(definition,
                {car.position.x,car.position.y,car.position.z},car.yaw,definition.previewMinimumZ,
                vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,true),
                definition.previewRoot);
            const float c=std::cos(car.yaw*radians),s=std::sin(car.yaw*radians);
            std::array<float,3> velocity{(c*vehicle.speed-s*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
                (s*vehicle.speed+c*vehicle.lateralSpeed)/StorylandNativePhysicsRate,
                vehicleVerticalVelocity(vehicle)/StorylandNativePhysicsRate};
            const auto angular=vehicleAngularVelocity(vehicle,car.yaw);
            const float nativeStep=environment?environment->nativeScriptTimeStep:dt*StorylandNativePhysicsRate;
            const auto contact=storylandEvaluateVcsBoatWater(definition,frame,velocity,
                std::array<float,3>{angular.x/StorylandNativePhysicsRate,angular.y/StorylandNativePhysicsRate,
                    angular.z/StorylandNativePhysicsRate},vehicle.mass,nativeStep,[&](float x,float y) {
                    StorylandBoatWaterSample water;
                    water.available=storylandNativeWaterHeight(world,x,y,water.height);
                    water.normal=storylandNativeWaterNormal(world,x,y);
                    return water;
                });
            const auto propeller=storylandVcsBoatPropellerPoint(definition,frame);
            float propellerHeight=0,centerHeight=0;
            const bool propellerWater=storylandNativeWaterHeight(world,propeller[0],propeller[1],propellerHeight);
            const bool centerWater=storylandNativeWaterHeight(world,frame[12],frame[13],centerHeight);
            float yawImpulse=0;
            const auto force=storylandVcsBoatPropellerForce(definition,frame,velocity,
                contact.drowningDriver?0:vehicle.throttle,vehicle.steeringAngle*radians,input.handbrake,
                vehicle.mass,nativeStep,propellerWater,propellerHeight,centerWater,centerHeight,
                nativeBoatSteering&&!contact.drowningDriver?&yawImpulse:nullptr);
            if(nativeBoatSteering) {
                // CBoat halves handling turn mass at 19C338 and damps turn speed at 1A2998.
                const float inertia=std::max(1.0f,.5f*definition.turnMass*vehicle.turnMassMultiplier*
                    (vehicle.heavy?5.0f:1.0f));
                const float rateChange=yawImpulse/inertia*StorylandNativePhysicsRate/radians;
                boatYawChange=storylandVcsBoatYawStep(vehicle.yawVelocity,rateChange,
                    contact.hasBuoyancy?definition.boatTurnResistance[2]:1.0f,nativeStep,dt);
            }
            for(size_t axis=0;axis<2;++axis)velocity[axis]+=force[axis]/vehicle.mass;
            if(contact.strongContact)velocity=storylandVcsBoatResistedVelocity(definition,frame,velocity,
                contact.submergedVolume,vehicle.mass,vehicle.vcsJetSkiAxes[0],input.handbrake,nativeStep);
            // Preserve the existing vertical body and collision integration.
            vehicle.speed=(c*velocity[0]+s*velocity[1])*StorylandNativePhysicsRate;
            vehicle.lateralSpeed=(-s*velocity[0]+c*velocity[1])*StorylandNativePhysicsRate;
        } else if(nativeTyres) {
            if(!vehicle.contactsValid)updateVehicleWheelContacts(vehicle,car,world,0);
            if(nativePedals&&!vehicle.nativeDefinition.twoWheels()) {
                const auto& definition=vehicle.nativeDefinition;
                const float nativeTraction=definition.traction*.001f*vehicle.tractionMultiplier*dragRacing.grip/vehicle.massMultiplier;
                const bool rearSteering=StorylandVcsRetailQuirks::rearSteeringEnabled(
                    definition.vcsModelLayout,definition.handlingFlags,handbrake);
                const bool steeringContact=vehicle.contactsValid&&
                    (definition.vcsModelLayout||definition.nativeType==0?
                        StorylandVcsVehicleContactTimers::steeringContact(
                            vehicle.wheelContactTimers,rearSteering):
                        (vehicle.wheelContacts[0]||vehicle.wheelContacts[2]));
                vehicle.steeringAngle=storylandRetailAutomobileSteeringLimit(vehicle.steeringAngle,
                    vehicle.speed,vehicle.lateralSpeed,definition.steeringLock,nativeTraction,
                    definition.tyreAdhesion[VehicleContact::adhesionGroup(1)],steeringContact,handbrake);
            }
            const bool drivenWheelsOnGround=vehicleHasDrivenWheelContact(vehicle);
            if(!nativePedals&&(handbrake||braking))vehicle.throttle=0;
            const float drive=storylandVehicleTransmissionDrive(vehicle.nativeDefinition,vehicle.transmission,
                storylandDragTransmissionSpeed(transmissionSpeed,dragRacing.forwardSpeed),vehicle.throttle,dt,
                drivenWheelsOnGround)/vehicle.massMultiplier*storylandDragDriveScale(vehicle.throttle,dragRacing);
            const float brake=storylandRetailVehicleBrakeDelta(vehicle.nativeDefinition,
                nativePedals?pedals.brake:float(braking),dt)*dragRacing.brakes;
            const float wetRoads=environment?storylandNativeWetRoads(environment->weatherState):0;
            applyVehicleTyreForces(vehicle,car,drive*dt,brake,wetRoads,dt,
                nativePedals&&pedals.burnout,true,environment?environment->controllerMode:0,runtime.cheats.christmas,dragRacing.grip);
            if(!nativePedals)vehicle.speed=std::clamp(vehicle.speed,-reverseMaximum,maximum);
        } else if(handbrake||braking) {
            const float deceleration=handbrake?(car.water?6.0f+std::fabs(vehicle.speed)*0.7f:
                vehicle.handlingBrake*1.4f*std::max(0.5f,traction)):
                (car.water?3.5f:vehicle.handlingBrake*std::max(0.5f,traction));
            const float brakeGrip=car.water?1.0f:storylandVehicleBrakeGrip(vehicle.nativeDefinition,
                vehicle.wheelContacts,vehicle.grounded,vehicle.suspensionAnchorValid,handbrake);
            const float brakeDelta=nativePedals&&!handbrake?std::min(
                storylandRetailVehicleBrakeDelta(vehicle.nativeDefinition,pedals.brake,dt)*dragRacing.brakes,
                traction*9.81f*dt):deceleration*dt*dragRacing.brakes;
            vehicle.speed=approach(vehicle.speed,0,brakeDelta*brakeGrip);
            vehicle.throttle=0;
        } else {
            const float speed=std::fabs(vehicle.speed);
            const float limit=vehicle.throttle>=0?maximum:reverseMaximum;
            const float torque=std::clamp(1.0f-speed/std::max(1.0f,limit)*0.8f,0.12f,1.0f);
            float drive=vehicle.throttle*engine*torque*std::min(1.3f,traction)*storylandDragDriveScale(vehicle.throttle,dragRacing);
            if(vehicle.nativeHandling) {
                const float driveGrip=car.water?(vehicle.nativeDefinition.driveType=='4'?1.0f:.5f):storylandVehicleDriveGrip(vehicle.nativeDefinition,
                    vehicle.wheelContacts,vehicle.grounded,vehicle.nativeDefinition.vcsModelLayout?
                        vehicle.contactsValid:vehicle.suspensionAnchorValid);
                drive=storylandVehicleTransmissionDrive(vehicle.nativeDefinition,vehicle.transmission,
                    storylandDragTransmissionSpeed(transmissionSpeed,dragRacing.forwardSpeed),vehicle.throttle,dt,driveGrip>0)/
                    vehicle.massMultiplier*storylandDragDriveScale(vehicle.throttle,dragRacing);
                drive=std::clamp(drive,-traction*9.81f*driveGrip,traction*9.81f*driveGrip);
            }
            if(!car.water) {
                if(!vehicle.grounded)drive=0;
                else if(!vehicle.nativeDefinition.hasNativeSuspension)
                    drive-=runtime.gravity*std::sin(vehicle.roadPitch*radians);
            }
            const float drag=((car.water?0.28f:0.12f)*speed+
                (car.water?0.012f:0.002f)*speed*speed)*vehicle.handlingDrag*dragRacing.airResistance;
            const float rolling=car.water?0.15f:0.35f;
            vehicle.speed+=drive*dt;
            if(!vehicle.nativeHandling||car.water)vehicle.speed=approach(vehicle.speed,0,(drag+rolling)*dt);
            if(!nativePedals)vehicle.speed=std::clamp(vehicle.speed,-reverseMaximum,maximum);
        }
        if(vehicle.nativeHandling&&!car.water) {
            float& vertical=vehicleVerticalVelocity(vehicle);
            const float factor=storylandRetailVehicleAirResistance(vehicle.nativeDefinition.dragMultiplier*dragRacing.airResistance,
                std::hypot(vehicle.speed,vehicle.lateralSpeed,vertical),dt);
            vehicle.speed*=factor;vehicle.lateralSpeed*=factor;vertical*=factor;
            const float angularResistance=storylandNativeVehicleAngularResistance(
                vehicle.nativeDefinition.dragMultiplier,dt);
            vehicle.yawVelocity*=angularResistance;
            vehicle.springPitchVelocity*=angularResistance;
            vehicle.springRollVelocity*=angularResistance;
            for(float& angularSpeed:vehicle.angularVelocity)angularSpeed*=angularResistance;
        }
        vehicle.longitudinalAcceleration=(vehicle.speed-previousSpeed)/dt;
        if(!vehicle.nativeDefinition.hasNativeSuspension) {
        vehicle.suspensionVelocity+=(-vehicle.suspension*(25.0f*vehicle.handlingSuspensionForce)-
            vehicle.suspensionVelocity*(18.0f*vehicle.handlingSuspensionDamping))*dt;
        vehicle.suspension+=vehicle.suspensionVelocity*dt;
        }
        if(!vehicle.nativeDefinition.hasNativeSuspension)vehicle.bodyPitch=approach(vehicle.bodyPitch,std::clamp(-vehicle.longitudinalAcceleration*0.35f,-4.0f,4.0f),dt*10);
        if(!vehicle.nativeDefinition.hasNativeSuspension)vehicle.bodyRoll=approach(vehicle.bodyRoll,-turn*std::min(5.0f,std::fabs(vehicle.speed)*0.22f),dt*12);
        const float steer=vehicle.steeringAngle;
        const float wheelbase=storylandVehicleWheelbase(vehicle.nativeDefinition,vehicle.halfLength*1.6f);
        const float yawRate=vehicle.speed/wheelbase*std::tan(steer*radians)/radians;
        recoverVehicle(world,car,vehicle,dt,&runtime,controlledVehicle);
        const auto previousCar=car;
        float desiredYawRate=std::clamp(yawRate,-75.0f,75.0f)*(handbrake&&!car.water?1.2f:1.0f);
        const float contactGrip=car.water?1.0f:storylandVehicleContactGrip(vehicle.nativeDefinition,
            vehicle.wheelContacts,vehicle.grounded,vehicle.suspensionAnchorValid);
        if(!nativeTyres&&!nativeBoatSteering&&vehicle.nativeHandling) {
            const float gripRate=traction*9.81f*contactGrip/std::max(1.0f,std::fabs(vehicle.speed))/radians;
            desiredYawRate=contactGrip>0?std::clamp(desiredYawRate,-gripRate,gripRate):vehicle.yawVelocity;
            const float inertia=std::max(100.0f,vehicle.nativeDefinition.turnMass*vehicle.turnMassMultiplier*(vehicle.heavy?5.0f:1.0f));
            const float response=std::clamp(vehicle.mass*wheelbase*wheelbase/inertia,1.0f,20.0f);
            vehicle.yawVelocity+=(desiredYawRate-vehicle.yawVelocity)*(1-std::exp(-dt*response*contactGrip));
        } else if(!nativeTyres&&!nativeBoatSteering&&contactGrip>0)vehicle.yawVelocity=desiredYawRate;
        const float yawChange=nativeBoatSteering?boatYawChange:vehicle.yawVelocity*dt;
        car.yaw+=yawChange;
        if(!car.water||nativeBoatSteering) {
            const float c=std::cos(yawChange*radians),s=std::sin(yawChange*radians);
            const float forward=vehicle.speed,lateral=vehicle.lateralSpeed;
            vehicle.speed=forward*c+lateral*s;
            vehicle.lateralSpeed=-forward*s+lateral*c;
        }
        if(!nativeTyres&&handbrake&&!car.water&&contactGrip>0&&std::fabs(vehicle.speed)>3)
            vehicle.lateralSpeed+=turn*vehicle.speed*0.45f*dt;
        if(!nativeTyres&&!nativeBoatPropulsion&&(car.water||vehicle.grounded)) {
            if(vehicle.nativeHandling&&!car.water) {
                const float lateralGrip=traction*9.81f*contactGrip*vehicle.handlingTractionLoss*(handbrake?.35f:1.0f);
                vehicle.lateralSpeed=approach(vehicle.lateralSpeed,0,dt*lateralGrip);
            } else vehicle.lateralSpeed*=std::exp(-dt*traction*contactGrip*vehicle.handlingTractionLoss*
                (handbrake?0.8f:4.5f));
        }
        StorylandNativePoint candidate{car.position.x+(std::cos(car.yaw*radians)*vehicle.speed-
            std::sin(car.yaw*radians)*vehicle.lateralSpeed)*dt,
            car.position.y+(std::sin(car.yaw*radians)*vehicle.speed+
            std::cos(car.yaw*radians)*vehicle.lateralSpeed)*dt,car.position.z};
        if(!car.water)advanceVehicleVerticalDrift(vehicle,candidate,dt);
        float support=0;
        if(!car.water&&!vehicle.nativeDefinition.hasNativeSuspension&&
            vehicleGroundHeight(world,candidate.x,candidate.y,car.position.z,support)&&
            std::fabs(support-car.position.z)<0.85f)candidate.z=support;
        auto candidateCar=car;candidateCar.position=candidate;
        const bool nativeRoadSweep=vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road&&
            bool(vehicle.nativeDefinition.collision);
        const auto volumeMove=nativeRoadSweep?moveNativeVehicleBody(world,previousCar,candidateCar,vehicle):
            storylandMoveNativeBody(world,previousCar.position,candidate,supportedVehicleBody(world,vehicle,car));
        if(volumeMove.clear)candidate=volumeMove.position;
        candidateCar.position=candidate;
        StorylandNativePoint collisionPoint;
        auto worldContact=volumeMove.contact;
        StorylandNativeContact obstructionContact;
        StorylandNativeContact pairContact;
        const float requestedTravel=std::hypot(vehicle.speed,vehicle.lateralSpeed)*dt;
        const float resolvedTravel=std::hypot(candidate.x-previousCar.position.x,candidate.y-previousCar.position.y);
        const bool worldBlocked=!volumeMove.clear||
            (nativeRoadSweep&&volumeMove.blocked&&!worldContact.valid)||
            (!nativeRoadSweep&&((volumeMove.blocked&&resolvedTravel<requestedTravel*0.15f)||
                vehicleWorldBlocked(world,previousCar,candidateCar,vehicle,&collisionPoint,&obstructionContact)));
        if(obstructionContact.valid)worldContact=obstructionContact;
        bool blocked=worldBlocked,playerCollision=false;
        int32_t collidedVehicle=-1;
        const float forwardX=std::cos(car.yaw*radians),forwardY=std::sin(car.yaw*radians);
        const float nose=vehicle.speed>=0?vehicle.halfLength:-vehicle.halfLength;
        const int steps=std::max(1,int(std::ceil(distance(previousCar.position,candidate)/0.2f)));
        float lastSafeFraction=0.0f;
        auto impactCar=car;
        for(int step=1;step<=steps;++step) {
            auto sample=candidateCar;const float t=float(step)/steps;
            sample.position.x=previousCar.position.x+(candidate.x-previousCar.position.x)*t;
            sample.position.y=previousCar.position.y+(candidate.y-previousCar.position.y)*t;
            sample.position.z=previousCar.position.z+(candidate.z-previousCar.position.z)*t;
            sample.yaw=previousCar.yaw+std::remainder(car.yaw-previousCar.yaw,360.0f)*t;
            bool collision=false;
            for(size_t other=0;other<cars.size()&&other<runtime.vehicles.size();++other) {
                if(int(other)==controlledVehicle||!runtime.vehicles[other].collisionEnabled||
                    !vehicle.collisionEnabled)continue;
                if(!overlapVehicles(sample,vehicle,cars[other],runtime.vehicles[other],&pairContact))continue;
                pairContact.bodyPosition=sample.position;
                pairContact.bodyPositionValid=true;
                pairContact.bodyYaw=sample.yaw;
                pairContact.bodyYawValid=true;
                blocked=true;
                collision=true;
                collidedVehicle=int32_t(other);
                playerCollision=int(other)==runtime.occupiedVehicle;
                vehicle.lastCollidedSlot=int32_t(other);
                runtime.vehicles[other].lastCollidedSlot=controlledVehicle;
                vehicle.pendingContactSlot=int32_t(other);
                runtime.vehicles[other].pendingContactSlot=controlledVehicle;
                impactCar=sample;
                break;
            }
            if(collision)break;
            lastSafeFraction=t;
        }
        float waterHeight=car.position.z;
        if(car.water && (!storylandNativeWaterHeight(world,candidate.x,candidate.y,waterHeight)||
            !storylandNativeWaterSegment(world,car.position,{candidate.x,candidate.y,waterHeight}))) blocked=true;
        if(car.water && !blocked) {
            for(float side:{-vehicle.halfWidth,0.0f,vehicle.halfWidth}) {
                const StorylandNativePoint start{car.position.x-forwardY*side,
                    car.position.y+forwardX*side,car.position.z};
                const StorylandNativePoint end{candidate.x-forwardY*side+forwardX*nose,
                    candidate.y+forwardX*side+forwardY*nose,waterHeight};
                if(!storylandNativeWaterSegment(world,start,end)) {blocked=true;break;}
                if(storylandTraceNativeSegment(world,{end.x,end.y,waterHeight+0.3f},
                    {end.x,end.y,waterHeight-0.5f})<1) {blocked=true;break;}
            }
        }
        const bool hitWorld=worldBlocked||(worldContact.valid&&collidedVehicle<0);
        if(blocked||hitWorld) {
            const auto movingCar=car;
            float bikeDeltaSpeed=0;
            float impact=vehicle.nativeDefinition.domain==StorylandVehicleDomain::Road?0.0f:std::fabs(vehicle.speed);
            if(hitWorld&&worldContact.valid) {
                const auto hit=applyVehicleNativeObjectImpulse(runtime,world,vehicle,movingCar,
                    worldContact,controlledVehicle,dt);
                impact=hit.closingSpeed;
                bikeDeltaSpeed=hit.impulse/std::max(1.0f,vehicle.mass);
                if(hit.impulse>0) {worldContact.normal=hit.normal;worldContact.point=hit.point;}
            } else if(collidedVehicle>=0&&!hitWorld) {
                impact=transferVehicleContact(runtime,car,vehicle,cars[size_t(collidedVehicle)],
                    runtime.vehicles[size_t(collidedVehicle)],pairContact,dt,&bikeDeltaSpeed);
            }
            if(blocked) {
                auto safeCar=previousCar;
                if(!worldBlocked&&collidedVehicle>=0&&lastSafeFraction>0.0f) {
                    safeCar.position.x+=(candidate.x-previousCar.position.x)*lastSafeFraction;
                    safeCar.position.y+=(candidate.y-previousCar.position.y)*lastSafeFraction;
                    safeCar.position.z+=(candidate.z-previousCar.position.z)*lastSafeFraction;
                    safeCar.yaw+=std::remainder(movingCar.yaw-previousCar.yaw,360.0f)*lastSafeFraction;
                    const auto clip=storylandMoveNativeBody(world,previousCar.position,safeCar.position,
                        supportedVehicleBody(world,vehicle,safeCar));
                    if(!clip.clear||clip.blocked||distance(clip.position,safeCar.position)>.03f)
                        safeCar=previousCar;
                }
                rebaseVehicleMotionHeading(vehicle,movingCar.yaw,safeCar.yaw);
                car=safeCar;
            }
            const bool damagingImpact=impact>1.0f&&vehicle.impactCooldown<=0;
            const auto& contact=hitWorld?worldContact:pairContact;
            if(contact.valid||vehicle.nativeDefinition.domain!=StorylandVehicleDomain::Road)
                vehicleImpact(runtime,previousCar,vehicle,impact,contact.valid?&contact.point:
                    hitWorld?&collisionPoint:nullptr);
            if(vehicle.nativeDefinition.domain!=StorylandVehicleDomain::Road&&!contact.valid)
                vehicle.suspensionVelocity+=std::min(3.5f,impact*0.23f);
            const float damage=!damagingImpact?0.0f:vehicle.nativeDefinition.vcsModelLayout?
                storylandVehicleCollisionDamage(vehicle,impact*5,true):
                (vehicle.canBeDamaged&&!(vehicle.damageProofs&8u)&&
                    storylandLcsVehicleDamageSourceAllowed(runtime,size_t(controlledVehicle),playerCollision)?impact*5:0);
            const float previousHealth=vehicle.health;
            vehicle.health = std::max(0.0f, vehicle.health - damage);
            if(damage>0) {
                StorylandMissionEnvironment::DamageSource source;
                if(!hitWorld&&collidedVehicle>=0&&size_t(collidedVehicle)<runtime.vehicles.size()&&
                    runtime.vehicles[size_t(collidedVehicle)].scriptHandle>=0)
                    source={StorylandMissionEnvironment::DamageSourceKind::Vehicle,
                        runtime.vehicles[size_t(collidedVehicle)].scriptHandle};
                storylandCaptureVehicleFireSource(runtime,size_t(controlledVehicle),source,true);
                if(previousHealth>0&&vehicle.health<=0)
                    storylandArmVehicleLethalExplosion(runtime,size_t(controlledVehicle),source,false);
            }
            if (damage > 0) {
                vehicle.visiblyDamaged = true;
                if (vehicle.doorDamage[0] == 0) vehicle.doorDamage[0] = 1;
            }
            const auto bikeFall=remote?StorylandBikeFallDecision{}:vehicleBikeImpact(vehicle,movingCar,
                hitWorld?worldContact:pairContact,bikeDeltaSpeed,runtime.playerVehicleSeat<0);
            storylandEjectVcsMissionBikeRiders(runtime,movingCar,vehicle,bikeFall);
            if(bikeFall.eject&&ejectBikeRider(runtime,world,player,heading,cars,size_t(controlledVehicle),bikeFall)) {
                vehicle.nativeVerticalDrift=0;
                if(worldBlocked&&!worldContact.valid) {vehicle.speed=0;vehicle.lateralSpeed=0;vehicle.yawVelocity=0;}
                return;
            }
            if(runtime.collisionOccupantDamage&&damagingImpact&&!remote&&impact>8&&(!runtime.missionEnvironment||!(runtime.missionEnvironment->playerDamageProofs&8))) runtime.damage((impact-8)*2);
            if(worldBlocked&&!worldContact.valid) {vehicle.speed=0;vehicle.lateralSpeed=0;vehicle.yawVelocity=0;}
        }
        if(!blocked) {
            if(car.water)applyVehicleWater(vehicle,candidate,world,dt,runtime.gravity,true,car.yaw,nativeBoatPropulsion);
            else {
                const auto beforeGravity=candidate;
                applyVehicleGravity(vehicle,candidate,world,dt,runtime.gravity,car.yaw);
                auto groundedCar=car;groundedCar.position=candidate;
                const auto settled=storylandMoveNativeBody(world,beforeGravity,candidate,supportedVehicleBody(world,vehicle,groundedCar));
                resolveVehicleBodyMovement(vehicle,groundedCar,beforeGravity,settled,dt,&runtime,&world,controlledVehicle);
                candidate=groundedCar.position;
            }
            car.position=candidate;
        }
        retainVehicleVerticalDrift(vehicle,previousCar.position,car.position);
        const auto road=supportedVehicleBody(world,vehicle,car);
        updateVehicleRoadReference(vehicle,road.pitch,-road.roll);
        updateVehicleWheelContacts(vehicle,car,world,dt,!remote,runtime.gravity,false,&runtime,controlledVehicle);
        if(!remote) {
            auto fall=vehicleBikeSpin(vehicle,car,bikePhysicsTime(runtime));
            const auto recorded=vehicleBikeRecordedImpact(vehicle,car,runtime.playerVehicleSeat<0);
            if(recorded.eject)fall=recorded;
            if(runtime.crime.vcs&&vehicle.nativeDefinition.twoWheels()&&vehicle.water.engineFlooded&&
                std::all_of(vehicle.wheelLineFractions.begin(),vehicle.wheelLineFractions.end(),
                    [](float fraction){return fraction==1.0f;})) {
                fall={};fall.eject=true;fall.animation=139;fall.nativeWaterFall=true;
            }
            if(fall.eject) {
                storylandEjectVcsMissionBikeRiders(runtime,car,vehicle,fall);
                if(ejectBikeRider(runtime,world,player,heading,cars,size_t(controlledVehicle),fall))return;
            }
        }
        refreshMovementCars(runtime,cars);
        if(remote) {runtime.movementSpeed=0;return;}
        float headWater=0;
        if(!vehicle.nativeDefinition.vcsModelLayout&&
            storylandNativeWaterHeight(world,car.position.x,car.position.y,headWater)&&
            headWater>car.position.z+vehicle.bodyHeight) {
            runtime.playerWater.air=std::max(0.0f,runtime.playerWater.air-dt);
            if(runtime.playerWater.air<=0)runtime.inflictDamage(20*dt,0,
                storylandNativeDrowningWeapon(runtime.crime.vcs),false);
        } else if(!runtime.crime.vcs)runtime.playerWater={};
        player=car.position;heading=car.yaw;return;
    }
    float surface=0;
    if(!runtime.extendedMovement.climbing() && deepCharacterWater(world,player,surface)) {
        runtime.jumpLaunching=false;runtime.jumpHorizontalValid=false;runtime.jumpFromLaunch=false;runtime.jumpLaunchTime=0;
        runtime.playerFall={};runtime.landingTime=0;
        runtime.extendedMovement.cancel();
        runtime.playerStopVariant=-1;runtime.playerStopTime=0;
        const bool playerCanSwim=storylandPlayerSwimmingAllowed(world.paths.vcs,runtime.playerCanSwim);
        if(!world.paths.vcs) {
            runtime.playerWater.diving=false;runtime.playerWater.underwater=false;
            runtime.playerWater.diveStroke=false;runtime.playerWater.diveTime=0;
            runtime.playerWater.divePitch=0;runtime.playerWater.diveAnimationTime=0;
        }
        const float moveAmount=std::clamp(std::hypot(input.horizontal(),input.forwardAmount()),0.0f,1.0f);
        const bool moving=moveAmount>0;
        const float waterEntryVelocity=runtime.playerWater.active?
            runtime.playerWater.verticalSpeed:runtime.verticalSpeed;
        if(!runtime.playerWater.active)runtime.playerWater.verticalSpeed=waterEntryVelocity;
        const float previousVertical=runtime.playerWater.verticalSpeed;
        float originOffset=1.04f;
        if(environment&&environment->characterOriginOffset) {
            float decoded=0;
            if(environment->characterOriginOffset(0,decoded)&&std::isfinite(decoded))originOffset=decoded;
        }
        int32_t model=int32_t(runtime.playerStats.modelId);
        if(environment&&environment->modelIdByName)model=environment->modelIdByName(environment->playerOutfit);
        const auto waterBody=storylandSamplePedWaterBody(world,uint32_t(model),player,
            heading,originOffset,surface);
        const bool divingAllowed=world.paths.vcs&&runtime.extendedAndSaFeatures&&
            runtime.playerDivingAvailable&&bool(runtime.playerDiveRootDistance);
        if(divingAllowed&&runtime.playerDiveDown&&!runtime.playerWater.diving) {
            runtime.playerWater.diving=true;runtime.playerWater.diveTime=0;
            runtime.playerWater.diveStroke=false;runtime.playerWater.diveAnimationTime=0;
            runtime.playerWater.divePitch=-35*radians;
        }
        const auto water=storylandStepWaterCharacter(runtime.playerWater,player.z,surface,true,
            playerCanSwim,input.sprinting,false,dt,world.paths.vcs,
            runtime.movementSpeed,0,
            !environment||environment->playerDrownsInWater,
            environment&&environment->playerInfiniteSwim,runtime.cheats.unlimitedSprint,
            &waterBody,runtime.health>0);
        if(water.entered) {
            runtime.soundEvents.emplace_back(StorylandPlayTestSound::WaterSplash);
            if(storylandScreenDropletFeatureEnabled(world.paths.vcs,runtime.extendedAndSaFeatures,
                runtime.aeroLowScreenDroplets,runtime.aeroUltraHighScreenDroplets)) {
                runtime.playerCameraWaterDroplets=0.85f;
                ++runtime.playerCameraWaterSerial;
            }
        }
        storylandClearPlayTestTarget(runtime);runtime.playerMelee={};
        runtime.inflictDamage(water.damage,0,storylandNativeDrowningWeapon(runtime.crime.vcs),false);
        const auto direction=storylandMovePlayTestPlayer(player.x,player.y,heading,cameraYaw,input,dt);
        float nextHeight=water.height;
        if(runtime.playerWater.diving&&!runtime.playerWater.drowning) {
            auto& state=runtime.playerWater;
            const float nativeStep=dt*StorylandNativePhysicsRate;
            const float retention=std::pow(.9f,nativeStep);
            const float previousDiveTime=state.diveTime;
            state.diveTime+=dt;
            const auto stroke=storylandAdvanceDiveStrokeClock(state,previousDiveTime,state.diveTime,
                runtime.playerDiveEntryDuration,divingAllowed&&input.sprinting);
            const float distance=stroke.active&&runtime.playerDiveRootDistance?
                runtime.playerDiveRootDistance(stroke.begin,stroke.end):0;
            const float strokeSpeed=state.diveStroke&&std::isfinite(distance)&&distance>=0?distance/dt:0;
            if(divingAllowed) {
                state.divePitch+=dt*(float(runtime.playerDiveUp)-float(runtime.playerDiveDown));
                state.divePitch+=nativeStep/1000.0f;
                state.divePitch=std::clamp(state.divePitch,-80*radians,80*radians);
            }
            float targetVertical=std::sin(state.divePitch)*strokeSpeed+.01f*StorylandNativePhysicsRate;
            if(state.diveTime<64.0f/60.0f&&divingAllowed)
                targetVertical=-.1f*StorylandNativePhysicsRate*(state.diveTime/(64.0f/60.0f));
            if(!divingAllowed)targetVertical=.05f*StorylandNativePhysicsRate;
            state.verticalSpeed=previousVertical*retention+targetVertical*(1-retention);
            runtime.movementSpeed=runtime.movementSpeed*retention+
                std::cos(state.divePitch)*strokeSpeed*(1-retention);
            nextHeight=player.z+state.verticalSpeed*dt;
            state.underwater=nextHeight<surface-1.15f;
            if(nextHeight>=surface-1.0f&&state.verticalSpeed>=0&&
                (!divingAllowed||runtime.playerDiveUp||state.diveTime>=64.0f/60.0f)) {
                nextHeight=surface-1.0f;state.diving=false;state.underwater=false;
                state.diveStroke=false;state.diveTime=0;state.diveAnimationTime=0;
                state.divePitch=0;state.verticalSpeed=0;
            }
            if(state.underwater)runtime.boatScreenSpray.reset();
        } else {
            const uint8_t moveState=playerCanSwim&&moving&&runtime.health>0?
                (input.sprinting?5:input.running?4:2):1;
            const float travel=world.paths.vcs?storylandStepPedSurfaceSwimming(runtime.playerWater,
                moveState,dt,runtime.reactionBindings,moveAmount):0;
            runtime.movementSpeed=dt>0?travel/dt:0;
            runtime.playerWater.underwater=nextHeight+
                (waterBody.valid?waterBody.originOffset+waterBody.maximumZ:1.7f)<surface;
        }
        if(moving)heading=direction.heading;
        const float current = world.paths.vcs && environment ? environment->vcsSwimmingBoundary.velocity : 0;
        const StorylandNativePoint next{player.x+(std::cos(heading*radians)*runtime.movementSpeed+current)*dt,
            player.y+std::sin(heading*radians)*runtime.movementSpeed*dt,nextHeight};
        const auto previous=player;
        const auto movement=storylandMovePlayTestCharacter(world,runtime,player,next,-1,false,false);
        if(movement.clear)player=movement.position;
        runtime.movementSpeed=dt>0?std::hypot(player.x-previous.x,player.y-previous.y)/dt:0;
        if(movement.blocked)runtime.playerWater.verticalSpeed=0;
        storylandUpdateSwimmingParticles(runtime,runtime.playerWater,player,surface,heading,
            runtime.movementSpeed,waterEntryVelocity,dt,water.entered,runtime.health>0);
        runtime.verticalSpeed=0;runtime.grounded=false;runtime.airborneTime=0;
        if(jump&&!runtime.playerWater.drowning&&!runtime.playerWater.diving) {
            StorylandNativePoint bank{player.x+std::cos(heading*radians)*.8f,
                player.y+std::sin(heading*radians)*.8f,surface+.6f};
            uint8_t floorSurface=0;
            const StorylandNativePoint bottom{bank.x,bank.y,surface-.7f};
            const float hit=storylandTraceNativeGround(world,bank,bottom,floorSurface);
            if(hit<1) {
                bank.z=bank.z+(bottom.z-bank.z)*hit;
                const StorylandNativePoint raised{player.x,player.y,bank.z};
                const auto lift=storylandMoveNativeBody(world,player,raised,{});
                const auto climb=storylandMovePlayTestCharacter(world,runtime,raised,bank);
                if(lift.clear&&!lift.blocked&&climb.clear&&!climb.blocked) {
                    player=climb.position;runtime.playerWater={};runtime.grounded=true;
                    runtime.landingTime=.35f;runtime.groundSurface=floorSurface;
                }
            }
        }
        runtime.playerPosition=player;
        return;
    }
    storylandStepWaterCharacter(runtime.playerWater,player.z,0,false,true,false,false,dt,world.paths.vcs);
    auto& extended = runtime.extendedMovement;
    const bool climbAllowed = runtime.extendedAndSaFeatures && runtime.extendedClimbRootProgress;
    const bool crouchAllowed = world.paths.vcs ? runtime.extendedAndSaFeatures : runtime.extendedLcsCrouch;
    const bool extendedAllowed = (climbAllowed || crouchAllowed) &&
        !vcsRemote && !remote && !scriptedWalk && !scriptedWait &&
        !manualMovementLock && runtime.playerControl &&
        runtime.vehicleAction == StorylandVehicleAction::None &&
        runtime.entryTransition < 0 && !runtime.busted &&
        !runtime.wastedActive && runtime.playerReaction.action == StorylandPlayerReaction::None;
    if (!extendedAllowed || (!climbAllowed && extended.climbing())) {
        if (extended.busy()) {
            if(extended.climbing()) {
                extended.climbDropRequested=true;
                storylandStepExtendedMovement(extended,runtime,world,player,heading,dt);
            } else extended.cancel();
        }
        // Turning the master feature off must never stand Victor up through a
        // low roof. Keep the crouched collision/pose until there is headroom.
        if (!crouchAllowed && extended.crouched &&
            storylandNativeBodyClear(world, player, storylandNativeCharacterBody()))
            extended.crouched = false;
    } else {
        const bool crouchDown = crouchAllowed && extended.crouchPressed;
        if (crouchDown && !extended.crouchHeld && !extended.busy() &&
            runtime.grounded && !runtime.jumpLaunching && runtime.landingTime <= 0) {
            if (extended.crouched || storylandNativeBodyClear(world, player,
                    storylandNativeCharacterBody()))
                extended.crouched = !extended.crouched;
            extended.crouchMoveAmount = 0.0f;
            extended.crouchMoveCommand = 0.0f;
            extended.crouchMoveBlend = 0.0f;
            extended.crouchAnimationTime = 0.0f;
            extended.crouchTravelDistance = 0.0f;
            extended.crouchMotionDirection = 0;
        }
        extended.crouchHeld = crouchDown;
        if (extended.crouched && (jump || input.sprinting)) {
            if (storylandNativeBodyClear(world, player, storylandNativeCharacterBody()))
                extended.crouched = false;
            else jump = false;
        }
        extended.leftHeld = input.left;
        extended.rightHeld = input.right;
        const bool crouchRollRequested=std::fabs(input.forwardAmount())<.1f&&
            std::fabs(input.horizontal())>=.9f;
        if (world.paths.vcs && extended.crouched && runtime.playerAiming && runtime.grounded &&
            runtime.landingTime <= 0 && !extended.busy() && crouchRollRequested && runtime.extendedRollRootDelta) {
            extended.action = input.horizontal()<0 ? StorylandExtendedAction::CrouchRollLeft :
                StorylandExtendedAction::CrouchRollRight;
            extended.elapsed = 0.0f;
            extended.crouchMoveCommand=extended.crouchMoveAmount=extended.crouchMoveBlend=0;
            // SA sideways rolls return to a crouch, not an unrequested stand.
            extended.crouched = true;
        }
        // SA's jump-glide scan remains active while vertical speed is above
        // -0.2 native units and horizontal speed exceeds 0.05 (50 Hz units).
        // It does not stop after an arbitrary elapsed-jump time or require
        // forward to remain held once the launch momentum is established.
        const bool airborneGrab=runtime.jumpFromLaunch && !runtime.grounded &&
            runtime.verticalSpeed > -10.0f && runtime.jumpHorizontalValid &&
            std::hypot(runtime.jumpHorizontalVelocity[0],runtime.jumpHorizontalVelocity[1])>2.5f;
        const bool groundedGrab=jump && runtime.grounded &&
            !runtime.jumpLaunching;
        if (climbAllowed && (airborneGrab || groundedGrab) && !extended.busy() &&
            !extended.crouched && runtime.landingTime <= 0 &&
            storylandTryStartClimb(extended,world,player,heading,!runtime.grounded)) {
            jump=false;
            runtime.jumpLaunching=false;
            runtime.jumpHorizontalValid=false;
            runtime.jumpFromLaunch=false;
            runtime.playerFall={};
        }
        if (extended.busy()) {
            if(extended.climbing()) {
                extended.climbPullRequested=jump;
                extended.climbDropRequested=interact;
                heading=extended.climbHeading;
            }
            if (storylandStepExtendedMovement(extended, runtime, world, player, heading, dt)) {
                runtime.jumpLaunching = false;
                runtime.jumpHorizontalValid = false;
                runtime.jumpFromLaunch = false;
                runtime.playerPosition = player;
                return;
            }
        }
        if (extended.crouched) {
            input.running = false;
            input.sprinting = false;
        } else {
            extended.crouchMoveAmount = 0.0f;
            extended.crouchMoveCommand = 0.0f;
            extended.crouchMoveBlend = 0.0f;
            extended.crouchAnimationTime = 0.0f;
            extended.crouchTravelDistance = 0.0f;
            extended.crouchMotionDirection = 0;
        }
    }
    extended.crouchStanceBlend=storylandSaCrouchAssociationWeight(
        extended.crouchStanceBlend,extended.crouched,dt,4.0f,4.0f);
    const bool aimLocomotion = storylandPlayTestAimKeepsHeading(runtime);
    if(aimLocomotion) {
        // PC free aim can use the ordinary run gait while keeping the camera
        // heading. A native target or manual aim still uses aimed walking.
        if(!runtime.freeAimActive)input.running=false;
        input.sprinting=false;
        runtime.playerStopVariant=-1;runtime.playerStopTime=0;
    }
    bool moving=input.forward||input.backward||input.left||input.right;
    if(storylandPlayTestAimBlocksMovement(runtime,input.weaponFireHeld,input.weaponAimHeld)) {
        input.forward=input.backward=input.left=input.right=false;
        input.analogHorizontal=input.analogForward=0;
        input.running=input.sprinting=false;
        jump=false;
        moving=false;runtime.movementSpeed=0;
    }
    const bool sprintWeaponAllowed=runtime.equippedWeapon>=runtime.weapons.size()||
        (runtime.weapons[runtime.equippedWeapon].nativeFlags&0x200u)==0;
    if(moving&&input.sprinting&&runtime.equippedWeapon<runtime.weapons.size()&&
        runtime.weapons[runtime.equippedWeapon].fireType!=0&&sprintWeaponAllowed) {
        // Retail releases a firearm lock on entering sprint (VCS0x2364A8,
        // LCS0x34B598), without fabricating a fresh target press afterward.
        const bool held=runtime.targetLockRequested;
        storylandClearPlayTestTarget(runtime);runtime.targetLockRequested=held;
    }
    if(runtime.playerMelee.active) {
        heading=runtime.playerMelee.heading;input.sprinting=false;
    }
    if(runtime.playerMelee.active&&!runtime.playerMelee.moving) {
        input.forward=input.backward=input.left=input.right=input.sprinting=false;
        input.analogHorizontal=input.analogForward=0;
        moving=false;runtime.movementSpeed=0;runtime.playerMoveBlend=0;
        runtime.playerSprintBlend=0;runtime.playerStopVariant=-1;runtime.playerStopTime=0;
        heading=runtime.playerMelee.heading;
    }
    if(environment) {
        const float minimumEnergy=world.paths.vcs?-100.0f:-150.0f;
        const bool enoughStick=!input.analogMovement||
            (std::fabs(input.horizontal())+std::fabs(input.forwardAmount()))*128.0f>=65.0f;
        int requested=moving&&input.sprinting&&enoughStick&&sprintWeaponAllowed?5:1;
        bool startedWalk=false;
        if(ordinaryFootPose&&moving&&!aimLocomotion&&!extended.crouched&&
            runtime.playerMoveBlend<=0&&runtime.playerSprintBlend<=0&&
            runtime.playerStopVariant<0&&!sprintState.walkStartRunning()&&environment->animationDuration) {
            const float duration=environment->animationDuration(0,world.paths.vcs?7:4);
            if(std::isfinite(duration)&&duration>0) {
                sprintState.walkStartTime=0;
                sprintState.walkStartDuration=duration;
                startedWalk=true;
            }
        }
        if(!moving)sprintState.walkStartTime=-1;
        if(startedWalk) {
            requested=2;
            sprintState.tiredTime=-1;
            sprintState.tiredBlend=0;
            sprintState.tiredBlendDelta=0;
        }
        sprintState.movementState=StorylandSprint::moveState(requested,
            environment->playerSprintEnergy,sprintState.association,
            sprintState.blendDelta<0,sprintState.walkStartRunning(),minimumEnergy);
        const float gaitTarget=moving&&runtime.playerCoughTime<=0?storylandPedMoveTarget(
            input.movementAmount(),input.running||sprintState.movementState==5,input.analogMovement):0;
        const float gaitRatio=storylandStepPedMoveBlend(runtime.playerMoveBlend,gaitTarget,dt);
        sprintState.movementState=StorylandSprint::finishMoveState(sprintState.movementState,
            sprintState.association,sprintState.walkStartRunning(),gaitRatio);
        input.sprinting=sprintState.movementState==5;
        const bool drain=StorylandSprint::controlBlend(sprintState,runtime.playerSprintBlend,gaitRatio);
        runtime.playerSprintFading=sprintState.blendDelta<0;
        if(drain)StorylandSprint::drain(environment->playerSprintEnergy,
            environment->playerSprintMaximum,environment->playerSprintTraining,
            dt*StorylandNativePhysicsRate,environment->playerNeverTired||runtime.cheats.unlimitedSprint,
            storylandAdrenalineRemainingMilliseconds(runtime)>0,minimumEnergy);
        bool tired=ordinaryFootPose&&!moving&&runtime.playerMoveBlend<=0&&
            !aimLocomotion&&!extended.crouched&&!scriptedWait&&
            (environment->playerSprintEnergy<0||
                (environment->playerSprintEnergy==0&&sprintState.tiredTime>=0));
        if(tired) {
            float origin=1.04f;
            if(environment->characterOriginOffset) {
                float decoded=0;
                if(environment->characterOriginOffset(0,decoded)&&std::isfinite(decoded))origin=decoded;
            }
            bool blocked=false;
            storylandNativeBuildingSphereContact(world,{player.x,player.y,player.z+origin},.5f,blocked);
            tired=!blocked;
        }
        StorylandSprint::controlTired(sprintState,tired,runtime.playerStopVariant>=0?8.0f:4.0f);
    }
    runtime.playerSprintActive = moving && input.sprinting;
    if(runtime.missionEnvironment&&!runtime.missionEnvironment->activeVcsCharacterAttachment(0)&&
        !runtime.missionEnvironment->camera.active&&!runtime.missionEnvironment->cutscene.playing) {
        const int moveState=moving?(input.sprinting?5:input.running?4:2):1;
        storylandObserveCrouchMovement(runtime.missionEnvironment->playerCrouch,
            runtime.missionEnvironment->gameMilliseconds,moveState,
            storylandCrouchWeaponAnimation(runtime,0));
    }
    const bool landingMotion=world.paths.vcs&&runtime.playerFall.landingAnimationId>=0&&
        runtime.landingTime>0;
    StorylandNativePoint landingRootDelta;
    runtime.landingTime=std::max(0.0f,runtime.landingTime-dt);
    if(landingMotion) {
        auto& fall=runtime.playerFall;
        const float begin=fall.landingAnimationTime;
        fall.landingAnimationTime=std::min(fall.landingAnimationDuration,begin+dt);
        runtime.landingTime=std::max(0.0f,fall.landingAnimationDuration-fall.landingAnimationTime);
        if(runtime.reactionBindings.rootDelta)
            landingRootDelta=runtime.reactionBindings.rootDelta(fall.landingAnimationId,0,
                begin,fall.landingAnimationTime);
    } else if(world.paths.vcs&&runtime.playerFall.landingAnimationId>=0&&runtime.landingTime<=0) {
        runtime.playerFall={};
    }
    const auto movement=storylandMovePlayTestPlayer(player.x,player.y,heading,cameraYaw,input,dt);
    const float horizontalHeading=aimLocomotion&&moving?movement.heading:heading;
    if(jumpPressed&&jump&&runtime.grounded&&!runtime.playerMelee.active&&
        !runtime.jumpLaunching&&runtime.landingTime<=0&&!landingMotion) {
        // Capture a real sprint at launch. Releasing the sprint button during
        // the launch animation must not remove the earned airborne impulse.
        extended.sprintJumpBoost=storylandExtendedSprintJumpEligible(world.paths.vcs,
            extendedAllowed,runtime.playerSprintActive,runtime.playerSprintBlend,
            runtime.movementSpeed,runtime.runSpeed);
        runtime.jumpLaunching=true;runtime.jumpFromLaunch=true;runtime.jumpLaunchTime=0;
        runtime.playerFall={};
        runtime.playerStopVariant=-1;runtime.playerStopTime=0;
        runtime.jumpHorizontalVelocity={std::cos(horizontalHeading*radians)*runtime.movementSpeed,
            std::sin(horizontalHeading*radians)*runtime.movementSpeed};
        runtime.jumpHorizontalValid=true;
    }
    const bool launchMotion=runtime.jumpLaunching;
    float verticalSeconds=dt,launchSeconds=0;
    StorylandNativePoint launchRootDelta;
    if(launchMotion) {
        const float begin=runtime.jumpLaunchTime;
        verticalSeconds=storylandAdvanceJumpLaunch(runtime.jumpLaunchTime,runtime.jumpLaunchDuration,
            dt,runtime.jumpLaunching);
        launchSeconds=dt-verticalSeconds;
        if(world.paths.vcs&&runtime.reactionBindings.rootDelta&&launchSeconds>0) {
            launchRootDelta=runtime.reactionBindings.rootDelta(136,0,begin,
                std::min(runtime.jumpLaunchTime,runtime.jumpLaunchDuration));
            const float forward=heading*radians;
            runtime.jumpHorizontalVelocity={
                (std::cos(forward)*launchRootDelta.x+std::sin(forward)*launchRootDelta.y)/launchSeconds,
                (std::sin(forward)*launchRootDelta.x-std::cos(forward)*launchRootDelta.y)/launchSeconds};
        } else {
            launchRootDelta={runtime.jumpHorizontalVelocity[0]*launchSeconds,
                runtime.jumpHorizontalVelocity[1]*launchSeconds,0};
        }
        if(!runtime.jumpLaunching) {
            const float run=runtime.jumpRunBlend>=0?runtime.jumpRunBlend:
                std::clamp(runtime.playerMoveBlend-1,0.0f,1.0f)*(1-runtime.playerSprintBlend);
            const float sprint=runtime.jumpSprintBlend>=0?runtime.jumpSprintBlend:runtime.playerSprintBlend;
            const auto& horizontal=runtime.jumpHorizontalVelocity;
            const float jumpHeading=!world.paths.vcs&&std::hypot(horizontal[0],horizontal[1])>0.0001f?
                std::atan2(horizontal[1],horizontal[0])/radians:heading;
            runtime.jumpHorizontalVelocity=storylandPedJumpHorizontal(runtime.jumpHorizontalVelocity[0],
                runtime.jumpHorizontalVelocity[1],jumpHeading,run,sprint);
            runtime.jumpHorizontalValid=true;
            const float nativeJump=storylandPedJumpImpulse(true,runtime.playerMass);
            runtime.verticalSpeed+=storylandExtendedSprintJumpImpulse(nativeJump,
                extended.sprintJumpBoost&&runtime.extendedAndSaFeatures&&world.paths.vcs);
            runtime.grounded=false;runtime.airborneTime=0;
            runtime.soundEvents.emplace_back(StorylandPlayTestSound::Jump);
        }
    }
    const bool airborne=!runtime.grounded;
    StorylandNativePoint candidate=player;
    bool crouchAdvance=false;
    if(landingMotion) {
        heading=runtime.playerFall.landingHeading;
        const float facing=heading*radians;
        if(std::isfinite(landingRootDelta.x)&&std::isfinite(landingRootDelta.y)) {
            candidate.x+=std::cos(facing)*landingRootDelta.x+std::sin(facing)*landingRootDelta.y;
            candidate.y+=std::sin(facing)*landingRootDelta.x-std::cos(facing)*landingRootDelta.y;
        }
        runtime.movementSpeed=std::hypot(candidate.x-player.x,candidate.y-player.y)/dt;
        runtime.playerSprintActive=false;
        if(airborne)runtime.jumpHorizontalVelocity={(candidate.x-player.x)/dt,(candidate.y-player.y)/dt};
    } else if(launchMotion) {
        if(world.paths.vcs&&runtime.reactionBindings.rootDelta) {
            const float facing=heading*radians;
            candidate.x+=std::cos(facing)*launchRootDelta.x+std::sin(facing)*launchRootDelta.y;
            candidate.y+=std::sin(facing)*launchRootDelta.x-std::cos(facing)*launchRootDelta.y;
        } else {
            candidate.x+=launchRootDelta.x;
            candidate.y+=launchRootDelta.y;
        }
        candidate.x+=runtime.jumpHorizontalVelocity[0]*verticalSeconds;
        candidate.y+=runtime.jumpHorizontalVelocity[1]*verticalSeconds;
        runtime.movementSpeed=std::hypot(candidate.x-player.x,candidate.y-player.y)/dt;
    } else if(airborne) {
        // Input release must not cancel the horizontal velocity of an airborne ped.
        if(!runtime.jumpHorizontalValid) {
            runtime.jumpHorizontalVelocity={std::cos(horizontalHeading*radians)*runtime.movementSpeed,
                std::sin(horizontalHeading*radians)*runtime.movementSpeed};
            runtime.jumpHorizontalValid=true;
        }
        candidate.x+=runtime.jumpHorizontalVelocity[0]*dt;
        candidate.y+=runtime.jumpHorizontalVelocity[1]*dt;
        runtime.movementSpeed=std::hypot(runtime.jumpHorizontalVelocity[0],runtime.jumpHorizontalVelocity[1]);
    } else {
        const float target=moving&&runtime.playerCoughTime<=0?storylandPedMoveTarget(
            input.movementAmount(),input.running||input.sprinting,input.analogMovement):0;
        if(runtime.playerStopVariant>=0&&(runtime.playerStopVariant>1||
            runtime.playerStopTime>=runtime.playerRunStopDuration[size_t(runtime.playerStopVariant)])) {
            runtime.playerStopVariant=-1;runtime.playerStopTime=0;
        }
        if(!runtime.jumpLaunching) {
            runtime.playerMoveBlend=storylandStepPedMoveBlend(runtime.playerMoveBlend,target,dt);
            const int stop=storylandNativeSprintStopVariant(runtime.playerSprintBlend,
                runtime.playerSprintFading,runtime.playerMoveBlend,runtime.playerLocomotionPhase,moving&&input.sprinting);
            if(runtime.playerStopVariant<0&&stop>=0&&runtime.playerRunStopDistance&&
                runtime.playerRunStopDuration[size_t(stop)]>0) {
                runtime.playerStopVariant=stop;runtime.playerStopTime=0;
            }
            if(runtime.playerStopVariant>=0) {
                // The native run-stop association replaces walk/run/sprint.
                // Its finish callback restores turning; translation comes
                // from decoded root keys, without a second deceleration law.
                runtime.playerMoveBlend=runtime.playerSprintBlend=0;runtime.playerSprintFading=false;
                sprintState.association=false;sprintState.blendDelta=0;
            } else {
                runtime.playerSprintFading=sprintState.blendDelta<0;
            }
            runtime.movementSpeed=storylandPedGaitSpeed(runtime.playerMoveBlend,runtime.playerSprintBlend,
                runtime.walkSpeed,runtime.runSpeed,runtime.sprintSpeed);
            if (aimLocomotion && !extended.crouched && runtime.equippedWeapon < runtime.weapons.size() &&
                storylandNativeWeaponUsesTwoHands(world.paths.vcs,runtime.weapons[runtime.equippedWeapon].nativeId))
                runtime.movementSpeed *= 1.05f;
            if (extendedAllowed && extended.crouched) {
                const float requested = moving ? input.movementAmount() : 0.0f;
                const float forwardAlignment=std::cos(std::remainder(movement.heading-heading,360.0f)*radians);
                const int requestedDirection=aimLocomotion&&forwardAlignment<-.08f?-1:1;
                extended.crouchMoveCommand=storylandSaCrouchMoveCommand(
                    extended.crouchMoveCommand,requested*requestedDirection,dt);
                extended.crouchMoveAmount=std::fabs(extended.crouchMoveCommand);
                const bool moveAssociation=extended.crouchMoveAmount>0.0f&&
                    extended.crouchStanceBlend>.99f;
                const int direction=extended.crouchMoveCommand<0?-1:1;
                if(moving) {
                    extended.crouchMoveHeading=movement.heading+
                        (requestedDirection==direction?0.0f:180.0f);
                }
                if(moveAssociation&&extended.crouchMotionDirection!=direction) {
                    extended.crouchAnimationTime=0;
                    extended.crouchMoveBlend=0;
                    extended.crouchMotionDirection=direction;
                }
                extended.crouchMoveBlend=storylandSaCrouchAssociationWeight(
                    extended.crouchMoveBlend,moveAssociation,dt);
                runtime.playerMoveBlend = extended.crouchMoveAmount;
                runtime.playerSprintBlend = 0.0f;
                runtime.playerSprintFading = false;
                sprintState.association=false;sprintState.blendDelta=0;
                runtime.playerStopVariant = -1;
                runtime.playerStopTime = 0.0f;
                runtime.movementSpeed=0;
                if(moveAssociation) {
                    const float begin=extended.crouchAnimationTime;
                    extended.crouchAnimationTime+=storylandSaCrouchAnimationStep(dt,extended.crouchMoveAmount);
                    const float distance=runtime.playerCrouchRootDistance?
                        runtime.playerCrouchRootDistance(extended.crouchMotionDirection<0,
                            begin,extended.crouchAnimationTime):
                        runtime.walkSpeed*(extended.crouchAnimationTime-begin);
                    if(std::isfinite(distance)&&distance>0)
                        runtime.movementSpeed=distance*extended.crouchMoveBlend/dt;
                    crouchAdvance=runtime.movementSpeed>0;
                }
            }
        }
        if(runtime.playerStopVariant>=0&&!runtime.jumpLaunching) {
            const unsigned variant=unsigned(runtime.playerStopVariant);
            const float until=std::min(runtime.playerStopTime+dt,runtime.playerRunStopDuration[variant]);
            const float authored=runtime.playerRunStopDistance?
                runtime.playerRunStopDistance(variant,runtime.playerStopTime,until):0;
            const float travel=std::isfinite(authored)?authored:0;
            candidate.x+=std::cos(heading*radians)*travel;candidate.y+=std::sin(heading*radians)*travel;
            runtime.movementSpeed=std::fabs(travel)/dt;runtime.playerStopTime=until;
            runtime.playerSprintActive=false;
        } else if((moving||crouchAdvance)&&!runtime.jumpLaunching) {
            const float desiredHeading=crouchAdvance?extended.crouchMoveHeading:movement.heading;
            if(runtime.playerMelee.active) {
                const float alignment=std::max(0.0f,std::cos(std::remainder(desiredHeading-heading,360.0f)*radians));
                candidate.x+=std::cos(heading*radians)*runtime.movementSpeed*dt*alignment;
                candidate.y+=std::sin(heading*radians)*runtime.movementSpeed*dt*alignment;
            } else if(aimLocomotion) {
                candidate.x+=std::cos(desiredHeading*radians)*runtime.movementSpeed*dt;
                candidate.y+=std::sin(desiredHeading*radians)*runtime.movementSpeed*dt;
            } else {
                const float turn=std::remainder(desiredHeading-heading,360.0f);
                heading+=std::clamp(turn,-420.0f*dt,420.0f*dt);
                const float alignment=std::max(0.0f,std::cos(std::remainder(desiredHeading-heading,360.0f)*radians));
                candidate.x+=std::cos(heading*radians)*runtime.movementSpeed*dt*alignment;
                candidate.y+=std::sin(heading*radians)*runtime.movementSpeed*dt*alignment;
            }
        } else if(runtime.jumpLaunching) {
            candidate.x+=runtime.jumpHorizontalVelocity[0]*dt;
            candidate.y+=runtime.jumpHorizontalVelocity[1]*dt;
        } else runtime.movementSpeed=0;
    }
    if(scriptedWalk&&scriptedWalkSteering&&environment&&(environment->playerWalkTask.active||trackedWalk)) {
        const float remaining=std::hypot(scriptedWalkTarget.x-player.x,scriptedWalkTarget.y-player.y);
        const float travel=std::hypot(candidate.x-player.x,candidate.y-player.y);
        if(travel>remaining&&travel>0) {
            const float fraction=remaining/travel;
            candidate.x=player.x+(candidate.x-player.x)*fraction;
            candidate.y=player.y+(candidate.y-player.y)*fraction;
        }
    }
    const auto beforeHorizontal=player;
    runtime.playerAnimationMoveDelta={candidate.x-player.x,candidate.y-player.y};
    runtime.playerAnimationMoveDeltaValid=true;
    // Stair support belongs to grounded locomotion. Applying it during ascent
    // repeatedly snaps the first jump step back down into its support probe.
    const auto bodyMove=storylandMovePlayTestCharacter(world,runtime,player,candidate,-1,false,runtime.grounded);
    if(bodyMove.blocked&&runtime.grounded)
        storylandPlayerKnockHalloweenPumpkin(runtime,world,player,candidate,dt);
    if(bodyMove.clear)player=bodyMove.position;
    if (extendedAllowed && extended.crouched && runtime.grounded && !extended.busy()) {
        const float travelled = std::hypot(player.x - beforeHorizontal.x,
            player.y - beforeHorizontal.y);
        if (travelled > 0.0001f) {
            extended.crouchTravelDistance += travelled;
            if (!std::isfinite(extended.crouchTravelDistance) ||
                extended.crouchTravelDistance > 100000.0f)
                extended.crouchTravelDistance = std::fmod(extended.crouchTravelDistance, 1000.0f);
        } else if (!moving&&extended.crouchMoveAmount<=0&&extended.crouchMoveBlend<=0) {
            extended.crouchMotionDirection = 0;
            extended.crouchTravelDistance = 0.0f;
        }
    }
    if(bodyMove.blocked&&distance(player,candidate)>0.04f) {
        runtime.movementSpeed=std::hypot(player.x-beforeHorizontal.x,player.y-beforeHorizontal.y)/dt;
        if(airborne)runtime.jumpHorizontalVelocity={(player.x-beforeHorizontal.x)/dt,(player.y-beforeHorizontal.y)/dt};
        if(world.paths.vcs&&scriptedWalk&&environment&&environment->playerWalkTask.active&&
            (environment->playerNavigation.seekNodes||environment->playerNavigation.localAvoidanceSolver||
             environment->playerNavigation.alternateObstructionHandling))
            storylandWaitForPlayerNavigation(*environment);
    }
    const auto beforeVertical=player;
    if(runtime.grounded) {
        extended.highestFallZ=player.z;
        extended.fallingDistance=0;
    }
    const bool characterCollision=!environment||environment->playerCollisionEnabled;
    // Disabling collision skips ground and body contact, not gravity. Scripted
    // actors may be released above water before collision is restored.
    const auto vertical=!characterCollision&&environment&&environment->playerDisableVerticalMovement?
        StorylandPedVerticalStep{}:storylandPedVerticalStep(runtime.verticalSpeed,runtime.gravity,verticalSeconds);
    const float nextZ=player.z+vertical.displacement;
    const StorylandNativePoint top{player.x,player.y,player.z+0.08f},
        bottom{player.x,player.y,std::min(player.z-3.0f,nextZ-.08f)};
    const float fraction=characterCollision?storylandTraceNativeGround(world,top,bottom,runtime.groundSurface):1.0f;
    bool hasFloor=fraction<1;
    float floor=top.z+(bottom.z-top.z)*fraction;
    for(size_t index=0;index<runtime.movementCars.size();++index) {
        const auto& car=runtime.movementCars[index];
        if(!characterCollision||!car.collisionEnabled)continue;
        if(index<runtime.vehicles.size()&&storylandVcsOrdinaryBoat(runtime.vehicles[index].nativeDefinition)) {
            const auto& vehicle=runtime.vehicles[index];
            if(!vehicle.nativeDefinition.collision)continue;
            auto matrix=vehicleBody(vehicle,car.yaw).collisionTransform;
            matrix[12]+=car.position.x;matrix[13]+=car.position.y;matrix[14]+=car.position.z;
            float hit=1;StorylandNativePoint normal;
            if(storylandTraceCollisionModel(*vehicle.nativeDefinition.collision,matrix,top,bottom,hit,normal)&&normal.z>.01f) {
                float originOffset=1.04f;
                if(environment&&environment->characterOriginOffset) {
                    float originalOffset=0;
                    if(environment->characterOriginOffset(0,originalOffset)&&std::isfinite(originalOffset))
                        originOffset=originalOffset;
                }
                // VCS 1F9C4C..1F9C74 retains the support hit plus1.04 at the native entity origin.
                const float deck=top.z+(bottom.z-top.z)*hit+1.04f-originOffset;
                if(!hasFloor||deck>floor) {floor=deck;hasFloor=true;runtime.groundSurface=0;}
            }
            continue;
        }
        const float roof=car.position.z+car.height;
        if(player.z<roof-.15f||roof<bottom.z||roof>top.z)continue;
        const float c=std::cos(car.yaw*radians),s=std::sin(car.yaw*radians);
        const float dx=player.x-car.position.x,dy=player.y-car.position.y;
        if(std::fabs(dx*c+dy*s)>car.halfLength||std::fabs(-dx*s+dy*c)>car.halfWidth)continue;
        if(!hasFloor||roof>floor) {floor=roof;hasFloor=true;runtime.groundSurface=0;}
    }
    if(world.paths.vcs&&characterCollision&&!hasFloor&&!runtime.jumpLaunching&&
        vertical.velocity<0&&nextZ<player.z) {
        const auto body=storylandNativeCharacterBody();
        const auto downward=storylandMoveNativeBody(world,player,
            {player.x,player.y,nextZ},body);
        if(downward.clear&&downward.blocked&&!downward.recovered) {
            const StorylandNativePoint raisedTop{player.x,player.y,player.z+.36f};
            const StorylandNativePoint raisedBottom{player.x,player.y,player.z};
            StorylandNativePoint normal;
            uint8_t raisedSurface=0;
            const float raisedFraction=storylandTraceNativeGround(world,raisedTop,raisedBottom,
                raisedSurface,&normal);
            const float raisedFloor=raisedTop.z+(raisedBottom.z-raisedTop.z)*raisedFraction;
            if(raisedFraction<1&&std::fabs(normal.z)>=.5f&&raisedFloor>=player.z&&
                raisedFloor<=player.z+.36f) {
                const auto upward=storylandMoveNativeBody(world,player,
                    {player.x,player.y,raisedFloor},body);
                if(upward.clear&&!upward.blocked&&!upward.recovered) {
                    floor=raisedFloor;hasFloor=true;runtime.groundSurface=raisedSurface;
                }
            }
        }
    }
    // The downward body sweep covers the character's width, while the ground
    // ray above only checks its centre. At a ledge the body can catch on the
    // surface even after that ray misses it. Probe within the foot box before
    // contact so the position and downward speed agree about support.
    if(characterCollision&&!runtime.jumpLaunching&&vertical.velocity<=0&&
        (!hasFloor||floor<nextZ-.005f)) {
        const auto body=storylandNativeCharacterBody();
        const float x=body.halfLength*.9f,y=body.halfWidth*.9f;
        const std::array<StorylandNativePoint,12> offsets{{
            {x,0,0},{-x,0,0},{0,y,0},{0,-y,0},
            {x*.5f,0,0},{-x*.5f,0,0},{0,y*.5f,0},{0,-y*.5f,0},
            {x,y,0},{x,-y,0},{-x,y,0},{-x,-y,0}
        }};
        const float minimumUp=world.paths.vcs?.5f:.70710678f;
        for(const auto& offset:offsets) {
            const StorylandNativePoint probeTop{top.x+offset.x,top.y+offset.y,top.z};
            const StorylandNativePoint probeBottom{bottom.x+offset.x,bottom.y+offset.y,bottom.z};
            StorylandNativePoint normal;
            uint8_t surface=0;
            const float hit=storylandTraceNativeGround(world,probeTop,probeBottom,surface,&normal);
            if(hit>=1||std::fabs(normal.z)<minimumUp)continue;
            const float support=probeTop.z+(probeBottom.z-probeTop.z)*hit;
            if(support<nextZ-.005f||support>player.z+.051f)continue;
            if(!hasFloor||support>floor) {
                floor=support;hasFloor=true;runtime.groundSurface=surface;
            }
        }
    }
    const bool landing=hasFloor&&vertical.velocity<=0&&(nextZ<=floor+.005f||
        (world.paths.vcs&&storylandPedSupportContinuity(runtime.grounded,runtime.jumpLaunching,
            runtime.verticalSpeed,player.z,floor)));
    if(world.paths.vcs&&(!runtime.grounded||(!landing&&!runtime.jumpLaunching))) {
        auto& fall=runtime.playerFall;
        if(!fall.active)storylandBeginVcsFall(fall,runtime.jumpFromLaunch);
        // The native ray starts at the entity origin. Storyland stores feet
        // support positions, so preserve the model's decoded origin datum.
        float originOffset=1.04f;
        if(environment&&environment->characterOriginOffset) {
            float decodedOffset=0;
            if(environment->characterOriginOffset(0,decodedOffset)&&std::isfinite(decodedOffset))
                originOffset=decodedOffset;
        }
        const float verticalTravel=nextZ-beforeVertical.z;
        storylandAdvanceVcsFall(fall,std::hypot(player.x-beforeHorizontal.x,
            player.y-beforeHorizontal.y,verticalTravel),vertical.velocity<0,hasFloor,verticalSeconds);
        if(!hasFloor&&vertical.velocity < -5.0f)fall.relcsRollCandidate=true;
        const bool nearFloor=hasFloor&&vertical.velocity<=0&&
            player.z+originOffset-floor<1.3f;
        if(fall.landingAnimationId<0&&(nearFloor||landing)) {
            fall.landingAnimationId=storylandVcsFallLandingAnimation(fall,runtime.playerMoveBlend,moving);
            const float horizontalSpeed=std::hypot(runtime.jumpHorizontalVelocity[0],
                runtime.jumpHorizontalVelocity[1]);
            if(storylandRelcsLandingRollAllowed(fall,extendedAllowed&&!extended.crouched,
                horizontalSpeed,vertical.velocity,runtime.grounded,runtime.groundSurface,runtime.health)&&
                runtime.reactionBindings.duration&&runtime.reactionBindings.rootDelta&&
                runtime.reactionBindings.duration(147,0)>0) {
                fall.landingAnimationId=147;
                heading=std::atan2(runtime.jumpHorizontalVelocity[1],runtime.jumpHorizontalVelocity[0])/radians;
            }
            const float duration=runtime.reactionBindings.duration?
                runtime.reactionBindings.duration(fall.landingAnimationId,0):
                fall.landingAnimationId==138?runtime.jumpLandingDuration:0;
            fall.landingAnimationDuration=std::isfinite(duration)?std::max(0.0f,duration):0;
            fall.landingAnimationTime=0;
            fall.landingHeading=heading;
            runtime.landingTime=fall.landingAnimationDuration;
            storylandQueuePedLandingSound(runtime,-1,{player.x,player.y,floor},runtime.groundSurface,
                35,fall.landingAnimationId==139);
        }
    }
    if(landing) {
        if(!runtime.grounded) {
            if(world.paths.vcs) {
                const float contactSeconds=storylandVcsFallContactSeconds(
                    beforeVertical.z-floor,runtime.verticalSpeed,runtime.gravity,verticalSeconds);
                const float impactVelocity=runtime.verticalSpeed-runtime.gravity*contactSeconds;
                const float horizontalSpeed=std::hypot(runtime.jumpHorizontalVelocity[0],
                    runtime.jumpHorizontalVelocity[1]);
                const float impact=storylandVcsFallImpactDamage(horizontalSpeed,impactVelocity,
                    runtime.groundSurface);
                const auto& horizontal=runtime.jumpHorizontalVelocity;
                const uint8_t direction=std::fabs(horizontal[0])>.5f||std::fabs(horizontal[1])>.5f?
                    storylandNativeHitDirection(heading,-horizontal[0],-horizontal[1]):2;
                if(impact>0)runtime.inflictDamage(impact,8,storylandNativeFallWeapon(true),false,0,direction);
            } else {
                runtime.landingTime=std::max(0.0f,runtime.jumpLandingDuration);
                storylandQueuePedLandingSound(runtime,-1,{player.x,player.y,floor},runtime.groundSurface);
            }
            if(world.paths.vcs&&environment)
                storylandConsumeVcsFootstepMarks(environment->playerVcsFootstepMarks,40);
        }
        player.z=floor;runtime.verticalSpeed=0;runtime.grounded=true;runtime.airborneTime=0;
        extended.fallingDistance=0;
        extended.highestFallZ=player.z;
        if(!runtime.jumpLaunching) {runtime.jumpHorizontalValid=false;runtime.jumpFromLaunch=false;extended.sprintJumpBoost=false;}
    } else if(runtime.jumpLaunching&&hasFloor&&std::fabs(player.z-floor)<.1f) {
        player.z=floor;runtime.verticalSpeed=0;runtime.grounded=true;
    } else {
        runtime.grounded=false;runtime.verticalSpeed=vertical.velocity;player.z=nextZ;
        if (runtime.verticalSpeed<0) {
            extended.fallingDistance=std::max(extended.fallingDistance,
                extended.highestFallZ-player.z);
        } else extended.highestFallZ=std::max(extended.highestFallZ,player.z);
    }
    const auto verticalMove=characterCollision?
        storylandMoveNativeBody(world,beforeVertical,player,storylandNativeCharacterBody()):
        StorylandNativeMoveResult{player,true};
    if(verticalMove.blocked&&player.z>beforeVertical.z)runtime.verticalSpeed=std::min(0.0f,runtime.verticalSpeed);
    // A thin surface can lie between all foot probes. If it stops the actual
    // downward sweep, do not keep accumulating imaginary falling velocity.
    // Leave grounded false so moving clear of the obstacle resumes real fall.
    if(verticalMove.clear&&verticalMove.blocked&&player.z<beforeVertical.z&&
        verticalMove.position.z>player.z+.0001f)
        runtime.verticalSpeed=0;
    player=verticalMove.position;
    if(!runtime.grounded)runtime.airborneTime+=verticalSeconds;
    if(landingMotion&&runtime.landingTime<=0)runtime.playerFall={};
    runtime.playerPosition=player;
    if(scriptedWalk&&environment&&(environment->playerWalkTask.active||trackedWalk)&&walkArrived()) {
        environment->playerWalkTask.active=false;
        environment->playerWalkTask.completed=true;
        if(world.paths.vcs)environment->playerNavigation.clearRoute();
    }
}


int storylandDispatchFootPolice(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const StorylandNativePaths& paths,std::vector<StorylandNativeTrafficActor>& actors,
    const StorylandRuntimePed& officer,const StorylandNativePoint& player,float cameraYaw,float seconds) {
    if(runtime.paused||runtime.pauseMenu||runtime.health<=0||!runtime.playerControl||
        runtime.policeIgnorePlayer||runtime.wanted<=0||runtime.visibleArea!=0||
        !officer.isPolice(paths.vcs)||!std::isfinite(seconds)||seconds<=0)return -1;
    runtime.policeDispatchTime=std::max(0.0f,runtime.policeDispatchTime-std::min(seconds,0.1f));
    if(runtime.policeDispatchTime>0)return -1;
    runtime.policeDispatchTime=0.75f;
    const auto distance=[&](const StorylandNativePoint& point) {
        return std::hypot(point.x-player.x,point.y-player.y,point.z-player.z);
    };
    const auto offscreen=[&](const StorylandNativePoint& point) {
        const float angle=std::atan2(point.y-player.y,point.x-player.x)*57.2957795f;
        if(std::fabs(std::remainder(angle-cameraYaw,360.0f))>110.0f)return true;
        return storylandTraceNativeSegment(world,{player.x,player.y,player.z+1.0f},
            {point.x,point.y,point.z+1.0f})<0.99f;
    };
    int nearbyOfficers=0;
    size_t slot=SIZE_MAX;
    for(size_t index=0;index<actors.size()&&index<runtime.pedestrians.size();++index) {
        const auto& ped=runtime.pedestrians[index];
        if (ped.scriptHandle >= 0) continue;
        const float range=distance(actors[index].position);
        if(ped.health>0&&ped.renderAlpha>0&&ped.state!=StorylandPedState::Dead&&!ped.zombie.active&&
            !ped.serviceVehicleIdentity&&ped.isPolice(paths.vcs)&&range<100.0f&&ped.policePursuing)
            ++nearbyOfficers;
        if(!ped.serviceVehicleIdentity&&ped.turfWarActorId==0&&!ped.policePursuing&&!ped.hostile&&
            !storylandIsLivingArmyPedestrian(ped,paths.vcs)&&
            (ped.health>0||ped.deathTime>=10.0f)&&range>110.0f&&
            offscreen(actors[index].position)&&int(index)!=runtime.targetedPed)
            slot=index;
    }
    if(nearbyOfficers>=storylandPoliceBudget(runtime.wanted,paths.vcs).officers)return -1;
    const size_t missionCount=runtime.missionEnvironment?runtime.missionEnvironment->missionCharacters.size():0;
    if(slot==SIZE_MAX&&actors.size()+missionCount<runtime.pedestrians.size())slot=actors.size();
    if(slot==SIZE_MAX)return -1;
    if(paths.nodes.empty())return -1;
    const size_t firstNode=size_t(storylandNativeRandom(runtime.populationRandom))%paths.nodes.size();
    for(size_t offset=0;offset<paths.nodes.size();++offset) {
        const size_t nodeIndex=(firstNode+offset)%paths.nodes.size();
        const auto& node=paths.nodes[nodeIndex];
        const float range=distance(node.position);
        if(node.vehicle||node.water||node.disabled||node.links.empty()||range<40.0f||range>80.0f||
            !offscreen(node.position))continue;
        bool occupied=false;
        for(const auto& actor:actors)
            if(std::hypot(actor.position.x-node.position.x,actor.position.y-node.position.y,
                actor.position.z-node.position.z)<3.0f) {occupied=true;break;}
        if(occupied)continue;
        const StorylandNativePoint top{node.position.x,node.position.y,node.position.z+1.0f};
        const StorylandNativePoint bottom{node.position.x,node.position.y,node.position.z-2.0f};
        const float ground=storylandTraceNativeSegment(world,top,bottom);
        if(ground>=1.0f)continue;
        StorylandNativePoint position{node.position.x,node.position.y,top.z+(bottom.z-top.z)*ground};
        const auto movement=storylandMoveNativeBody(world,position,position,storylandNativeCharacterBody());
        if(!movement.clear)continue;
        if(slot==actors.size())actors.emplace_back();
        auto& actor=actors[slot];actor={};
        actor.node=uint32_t(nodeIndex);actor.nextNode=uint32_t(nodeIndex);
        actor.position=movement.position;
        actor.yaw=std::atan2(player.y-position.y,player.x-position.x)*57.2957795f;
        runtime.pedestrians[slot]=officer;
        runtime.pedestrians[slot].policePursuing=true;
        runtime.pedestrians[slot].policeLastSeenAt=runtime.elapsed;
        runtime.pedestrians[slot].policeLastKnownPosition=player;
        runtime.pedestrians[slot].policeLastKnownPositionValid=true;
        runtime.pedestrians[slot].hostile=true;
        runtime.pedestrians[slot].state=StorylandPedState::Combat;
        runtime.policeDispatchTime=3.0f;
        return int(slot);
    }
    return -1;
}


float StorylandPlayTestRuntime::maximumHealth() const {
    return missionEnvironment ? float(missionEnvironment->playerHealthLimit) : 100.0f;
}

float StorylandPlayTestRuntime::maximumArmour() const {
    return missionEnvironment ? float(missionEnvironment->playerArmourLimit) : 100.0f;
}

static std::pair<const std::pair<int32_t,int>*,size_t> storylandCheatWeaponSet(StorylandCheatAction action) {
    using Grant=std::pair<int32_t,int>;
    static constexpr Grant first[]={{1,1},{5,1},{17,10},{19,100},{21,50},{24,150},{29,120},{30,25},{33,250}};
    static constexpr Grant second[]={{10,0},{13,10},{20,40},{23,25},{26,100},{28,150},{31,21},{32,5}};
    static constexpr Grant third[]={{11,0},{12,10},{20,40},{22,30},{27,100},{28,150},{31,21},{35,500}};
    switch(action) {
    case StorylandCheatAction::WeaponSet1:return {first,std::size(first)};
    case StorylandCheatAction::WeaponSet2:return {second,std::size(second)};
    case StorylandCheatAction::WeaponSet3:return {third,std::size(third)};
    default:return {nullptr,0};
    }
}

bool storylandCheatAvailable(const StorylandPlayTestRuntime& runtime,StorylandCheatAction action) {
    if(!runtime.crime.vcs||!runtime.missionEnvironment||runtime.health<=0)return false;
    if(action==StorylandCheatAction::RaiseWanted&&runtime.cheats.neverWanted)return false;
    const auto grants=storylandCheatWeaponSet(action);
    if(grants.first) {
        for(size_t i=0;i<grants.second;++i)
            if(std::none_of(runtime.weapons.begin(),runtime.weapons.end(),
                [&](const auto& weapon){return weapon.nativeId==grants.first[i].first;}))return false;
        return true;
    }
    switch(action) {
    case StorylandCheatAction::RestoreHealth:case StorylandCheatAction::RestoreArmour:
    case StorylandCheatAction::AddMoney:case StorylandCheatAction::RaiseWanted:
    case StorylandCheatAction::ClearWanted:case StorylandCheatAction::WeatherSunny:
    case StorylandCheatAction::WeatherClear:case StorylandCheatAction::WeatherOvercast:
    case StorylandCheatAction::WeatherRainy:case StorylandCheatAction::WeatherFoggy:return true;
    default:return false;
    }
}

bool storylandApplyCheat(StorylandPlayTestRuntime& runtime,StorylandCheatAction action) {
    if(!storylandCheatAvailable(runtime,action))return false;
    auto& world=*runtime.missionEnvironment;
    switch(action) {
    case StorylandCheatAction::RestoreHealth:
        runtime.health=runtime.maximumHealth();world.health=runtime.health;
        if(runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<runtime.vehicles.size()) {
            const size_t slot=size_t(runtime.occupiedVehicle);
            auto& vehicle=runtime.vehicles[slot];
            if(!vehicle.wrecked&&!vehicle.charred) {
                storylandExtinguishPlayTestVehicle(runtime,slot);
                vehicle.health=1000;vehicle.engineFireTime=0;vehicle.engineFireSpent=false;
                vehicle.tyreStatus.fill(0);
                vehicle.tyres={};
                vehicle.nativeRest={};
                vehicle.wheelTyreStates.fill(StorylandVehicleContact::TyreState::Rolling);
                if(vehicle.scriptHandle>=0) {
                    const auto found=world.missionVehicles.find(vehicle.scriptHandle);
                    if(found!=world.missionVehicles.end()) {
                        found->second.health=vehicle.health;found->second.healthChangedByScript=true;
                        found->second.tyreStatus=vehicle.tyreStatus;
                        found->second.tyresChangedByScript=false;
                        found->second.burstTyreForcesMask=0;
                    }
                }
            }
        }
        return true;
    case StorylandCheatAction::RestoreArmour:
        runtime.armour=runtime.maximumArmour();world.armour=runtime.armour;return true;
    case StorylandCheatAction::AddMoney:
        runtime.money=int(std::min<int64_t>(INT32_MAX,int64_t(runtime.money)+250000));
        world.money=runtime.money;return true;
    case StorylandCheatAction::WeaponSet1:
    case StorylandCheatAction::WeaponSet2:
    case StorylandCheatAction::WeaponSet3: {
        const auto set=storylandCheatWeaponSet(action);
        const auto* grants=set.first;
        const size_t count=set.second;
        std::vector<size_t> indices;
        for(size_t grant=0;grant<count;++grant) {
            const auto found=std::find_if(runtime.weapons.begin(),runtime.weapons.end(),
                [&](const auto& weapon){return weapon.nativeId==grants[grant].first;});
            if(found==runtime.weapons.end())return false;
            indices.push_back(size_t(found-runtime.weapons.begin()));
        }
        runtime.inventory.resize(runtime.weapons.size());
        for(size_t grant=0;grant<count;++grant) {
            const size_t index=indices[grant];
            const int slot=runtime.weapons[index].slot;
            for(size_t other=0;other<runtime.inventory.size();++other)
                if(other!=index&&runtime.weapons[other].slot==slot)runtime.inventory[other]={};
            if(!storylandGiveWeapon(runtime,index,grants[grant].second,false))return false;
        }
        if(runtime.equippedWeapon>=runtime.inventory.size()||!runtime.inventory[runtime.equippedWeapon].owned)
            runtime.equippedWeapon=0;
        storylandCaptureMissionWeapons(runtime,world);
        return true;
    }
    default:return storylandApplyVcsWorldCheat(runtime,action);
    }
}

bool StorylandPlayTestRuntime::buyBackWeapons() {
    if(!weaponBuybackAvailable||health<=0||!playerControl||paused||pauseMenu||money<2000||
        occupiedVehicle>=0||std::hypot(playerPosition.x-weaponBuybackPosition.x,
            playerPosition.y-weaponBuybackPosition.y,playerPosition.z-weaponBuybackPosition.z)>=4.0f)return false;
    bool restored=false;
    for(size_t index=1;index<inventory.size()&&index<confiscatedWeapons.size();++index) {
        const auto& saved=confiscatedWeapons[index];
        if(!saved.owned)continue;
        auto& current=inventory[index];
        current.owned=true;
        current.ammunition=std::max(current.ammunition,saved.ammunition);
        current.magazine=std::max(current.magazine,saved.magazine);
        current.cooldown=0;current.reloading=0;
        restored=true;
    }
    if(!restored)return false;
    money-=2000;weaponBuybackAvailable=false;confiscatedWeapons.clear();
    return true;
}


int storylandPopulateFortBaxter(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    std::vector<StorylandNativeTrafficActor>& actors,const StorylandRuntimePed& soldier,
    const StorylandNativePoint& player,float cameraYaw) {
    if(!runtime.crime.vcs||runtime.paused||runtime.pauseMenu||runtime.visibleArea!=0)return -1;
    const StorylandNativeZone* base=nullptr;
    for(const auto& zone:world.zones.information)if(zone.name=="ARMYBAS") {base=&zone;break;}
    if(!base)base=world.zones.named("ARMYB");
    if(!base)return -1;
    storylandUpdateMilitaryResponse(runtime,&world,player);
    unsigned population=0;
    for(size_t index=0;index<actors.size()&&index<runtime.pedestrians.size();++index) {
        auto& ped=runtime.pedestrians[index];
        if(!ped.fortBaxterSoldier)continue;
        if(ped.health<=0)continue;
        // The authored path network can cross the ARMYBAS boundary. Remove
        // only our ambient patrols when they leave it; never touch a mission
        // soldier with a valid script handle.
        if(ped.scriptHandle<0&&storylandIsAdditionalFortBaxterPatrol(ped)&&
            !base->contains(actors[index].position)) {
            ped.health=0;
            ped.state=StorylandPedState::Dead;
            ped.renderAlpha=0;
            ped.populationFadeOut=true;
            continue;
        }
        ++population;
    }
    // Script-owned Army characters already populate the opening mission.
    // Ambient patrols are restricted to a small number of on-base actors;
    // player coordinates outside the authored ARMYBAS zone never qualify.
    const size_t ambientTarget=storylandAmbientPedestrianTarget(runtime,player);
    const size_t target=std::min<size_t>(3u,ambientTarget);
    if(runtime.cheats.halloween) {
        const auto pool=storylandHalloweenBaxterPool(runtime,world,actors);
        if(!storylandHalloweenBaxterSpawnAllowed(true,base->contains(player),true,
            pool.ambient,ambientTarget,pool.free,runtime.pedestrians.size()))return -1;
    }
    if(!storylandAllowAdditionalFortBaxterPatrol(runtime.crime.vcs,false,
        runtime.missionEnvironment && runtime.missionEnvironment->introMissionProtected,
        base->contains(player),runtime.militaryPopulationEnabled,population,target)||
       runtime.health<=0)return -1;
    if(runtime.elapsed<runtime.fortBaxterPopulationAt)return -1;
    runtime.fortBaxterPopulationAt=runtime.elapsed+1.0f;
    // Populate from the shipped pedestrian network, not from whichever civilian
    // happened to wander through the zone. Exact retail population timing is separate.
    const auto offscreen=[&](const StorylandNativePoint& point) {
        const float angle=std::atan2(point.y-player.y,point.x-player.x)*57.2957795f;
        return std::fabs(std::remainder(angle-cameraYaw,360.0f))>110.0f ||
            storylandTraceNativeSegment(world,{player.x,player.y,player.z+1.0f},
                {point.x,point.y,point.z+1.0f})<0.99f;
    };
    size_t slot=actors.size()<runtime.pedestrians.size()?actors.size():SIZE_MAX;
    for(size_t index=0;slot==SIZE_MAX&&index<actors.size()&&index<runtime.pedestrians.size();++index) {
        const auto& ped=runtime.pedestrians[index];
        if(ped.scriptHandle>=0||storylandIsLivingArmyPedestrian(ped,runtime.crime.vcs)||
            ped.policePursuing||ped.stats.name=="STAT_COP"||
            (ped.health<=0&&ped.deathTime<10.0f)||int(index)==runtime.targetedPed)continue;
        const auto& point=actors[index].position;
        const float range=std::hypot(point.x-player.x,point.y-player.y,point.z-player.z);
        if((range>80.0f||(range>30.0f&&base->contains(point)))&&offscreen(point)) {
            slot=index;break;
        }
    }
    if(slot==SIZE_MAX)return -1;
    for(size_t nodeIndex=0;nodeIndex<world.paths.nodes.size();++nodeIndex) {
        const auto& node=world.paths.nodes[nodeIndex];
        const float range=std::hypot(node.position.x-player.x,node.position.y-player.y,node.position.z-player.z);
        if(node.vehicle||node.water||node.disabled||!base->contains(node.position)||
            range<30.0f||range>100.0f||!offscreen(node.position))continue;
        uint32_t next=UINT32_MAX;
        for(const auto& link:node.links)if(link.target<world.paths.nodes.size()) {
            const auto& target=world.paths.nodes[link.target];
            if(!target.vehicle&&!target.water&&!target.disabled&&base->contains(target.position)) {
                next=link.target;break;
            }
        }
        if(next==UINT32_MAX)continue;
        bool occupied=false;
        for(size_t other=0;other<actors.size();++other) {
            if(other==slot)continue;
            const auto& position=actors[other].position;
            if(std::hypot(position.x-node.position.x,position.y-node.position.y,
                position.z-node.position.z)<3.0f) {occupied=true;break;}
        }
        if(occupied)continue;
        uint8_t surface=0;
        const StorylandNativePoint top{node.position.x,node.position.y,node.position.z+1.0f};
        const StorylandNativePoint bottom{node.position.x,node.position.y,node.position.z-3.0f};
        const float ground=storylandTraceNativeGround(world,top,bottom,surface);
        if(ground>=1.0f)continue;
        const StorylandNativePoint position{node.position.x,node.position.y,top.z+(bottom.z-top.z)*ground};
        if(!base->contains(position)||!storylandMoveNativeBody(world,position,position,
            storylandNativeCharacterBody()).clear)continue;
        if(slot==actors.size())actors.emplace_back();
        auto& actor=actors[slot];actor={};
        actor.node=uint32_t(nodeIndex);actor.nextNode=next;
        actor.routeSeed=uint32_t(slot+1)*0x9E3779B9u^actor.node;
        actor.position=position;actor.groundOffset=position.z-node.position.z;
        const auto& target=world.paths.nodes[next].position;
        actor.yaw=std::atan2(target.y-position.y,target.x-position.x)*57.2957795f;
        auto& ped=runtime.pedestrians[slot];
        ped=soldier;ped.fortBaxterSoldier=true;ped.militaryPatrolAnchor=position;
        ped.hostile=!storylandGangPlayerProtected(runtime,ped.stats.pedType)&&
            (runtime.fortBaxterAlarm||!runtime.armyFatigues||runtime.militaryScriptHostile);
        ped.state=ped.hostile?StorylandPedState::Combat:StorylandPedState::Walk;
        return int(slot);
    }
    return -1;
}

int storylandPopulateHalloweenBaxterCivilians(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,std::vector<StorylandNativeTrafficActor>& actors,
    const StorylandNativePoint& player,float cameraYaw) {
    if(!runtime.crime.vcs||!runtime.cheats.halloween||runtime.paused||runtime.pauseMenu||
        runtime.visibleArea!=0||runtime.health<=0||!runtime.missionEnvironment||
        runtime.missionEnvironment->cutscene.playing||runtime.missionEnvironment->introMissionProtected||
        runtime.missionEnvironment->pedDensityMultiplier<=0||
        runtime.elapsed<runtime.halloweenBaxterCivilianAt)return -1;
    const StorylandNativeZone* base=nullptr;
    for(const auto& zone:world.zones.information)
        if(zone.name=="ARMYBAS") {base=&zone;break;}
    if(!base)base=world.zones.named("ARMYB");
    if(!base||!base->contains(player))return -1;
    const auto baxter=storylandHalloweenBaxterPool(runtime,world,actors);
    const size_t target=storylandAmbientPedestrianTarget(runtime,player);
    if(!storylandHalloweenBaxterSpawnAllowed(true,true,true,baxter.ambient,target,
        baxter.free,runtime.pedestrians.size()))return -1;
    // The base contains soldiers and at most one infected civilian; the
    // normal civilian population is kept on public streets.
    const auto unarmed=std::find_if(runtime.weapons.begin(),runtime.weapons.end(),
        [](const auto& weapon){return weapon.nativeId==0&&weapon.fireType==0;});
    if(unarmed==runtime.weapons.end())return -1;
    const bool chainsawAvailable=std::any_of(runtime.weapons.begin(),runtime.weapons.end(),
        [](const auto& weapon){return weapon.nativeId==11&&weapon.fireType==0;});

    size_t civilians=0,freeSlots=0,slot=SIZE_MAX;
    std::vector<size_t> presentModels;
    const size_t occupied=std::min(actors.size(),runtime.pedestrians.size());
    for(size_t index=0;index<occupied;++index) {
        const auto& ped=runtime.pedestrians[index];
        const auto& stats=ped.zombie.active?ped.zombie.originalStats:ped.stats;
        const bool soldier=ped.fortBaxterSoldier||ped.serviceRole==StorylandServiceRole::Army||
            (stats.valid&&stats.pedType==10);
        if(ped.renderAlpha&&ped.health>0&&!ped.populationFadeOut&&
            (ped.halloweenBaxterCivilian||base->contains(actors[index].position))&&
            storylandHalloweenCivilian(ped,stats)) {
            ++civilians;
            presentModels.push_back(ped.zombie.active?ped.zombie.originalModel:ped.model);
        }
        if(!ped.renderAlpha&&ped.scriptHandle<0&&!soldier&&
            !ped.serviceVehicleIdentity&&!ped.turfWarActorId&&int(index)!=runtime.targetedPed) {
            ++freeSlots;
            if(slot==SIZE_MAX)slot=index;
        }
    }
    if(civilians>=1)return -1;
    if(actors.size()<runtime.pedestrians.size()) {
        freeSlots+=runtime.pedestrians.size()-actors.size();
        if(slot==SIZE_MAX)slot=actors.size();
    }
    // Reserve the same city headroom enforced by the other base spawners.
    if(slot==SIZE_MAX||freeSlots<=storylandHalloweenBaxterCityReserve(runtime.pedestrians.size()))return -1;
    runtime.halloweenBaxterCivilianAt=runtime.elapsed+1.0f;

    const auto offscreen=[&](const StorylandNativePoint& point) {
        const float angle=std::atan2(point.y-player.y,point.x-player.x)*57.2957795f;
        return std::fabs(std::remainder(angle-cameraYaw,360.0f))>110.0f||
            storylandTraceNativeSegment(world,{player.x,player.y,player.z+1.0f},
                {point.x,point.y,point.z+1.0f})<0.99f;
    };
    const auto civilianModel=[&](size_t index) {
        if(index>=runtime.pedestrianModelStats.size()||index>=runtime.pedestrianModelRoles.size()||
            runtime.pedestrianModelRoles[index]!=StorylandServiceRole::Civilian)return false;
        const auto& stats=runtime.pedestrianModelStats[index];
        return stats.valid&&(stats.pedType==4||stats.pedType==5||stats.pedType==18||stats.pedType==20);
    };
    if(world.paths.nodes.empty())return -1;
    const size_t start=storylandNativeRandom(runtime.populationRandom)%world.paths.nodes.size();
    for(size_t offset=0;offset<world.paths.nodes.size();++offset) {
        const size_t nodeIndex=(start+offset)%world.paths.nodes.size();
        const auto& node=world.paths.nodes[nodeIndex];
        const float range=std::hypot(node.position.x-player.x,node.position.y-player.y,node.position.z-player.z);
        if(node.vehicle||node.water||node.disabled||!base->contains(node.position)||
            range<30.0f||range>100.0f||!offscreen(node.position))continue;
        uint32_t next=UINT32_MAX;
        for(const auto& link:node.links)if(link.target<world.paths.nodes.size()) {
            const auto& target=world.paths.nodes[link.target];
            if(!target.vehicle&&!target.water&&!target.disabled&&base->contains(target.position)) {
                next=link.target;break;
            }
        }
        if(next==UINT32_MAX)continue;
        bool occupiedPoint=false;
        for(size_t index=0;index<occupied;++index) {
            if(index==slot||!runtime.pedestrians[index].renderAlpha)continue;
            if(distance(actors[index].position,node.position)<3.0f) {occupiedPoint=true;break;}
        }
        if(occupiedPoint)continue;
        uint8_t surface=0;
        const StorylandNativePoint top{node.position.x,node.position.y,node.position.z+1.0f};
        const StorylandNativePoint bottom{node.position.x,node.position.y,node.position.z-3.0f};
        const float ground=storylandTraceNativeGround(world,top,bottom,surface);
        if(ground>=1.0f)continue;
        const StorylandNativePoint position{node.position.x,node.position.y,top.z+(bottom.z-top.z)*ground};
        if(!base->contains(position)||!storylandMoveNativeBody(world,position,position,
            storylandNativeCharacterBody()).clear)continue;

        std::vector<size_t> models;
        const auto local=storylandNativePopulationAt(*runtime.missionEnvironment,position,runtime.clockHour);
        const bool nativeGroup=local.available&&local.values.pedestrianGroup<runtime.lcsPedestrianGroups.size();
        if(nativeGroup)
            for(uint32_t model:runtime.lcsPedestrianGroups[local.values.pedestrianGroup])
                for(size_t index=0;index<runtime.pedestrianModelStats.size();++index)
                    if(civilianModel(index)&&runtime.pedestrianModelStats[index].modelId==model)
                        models.push_back(index);
        // Fall back only when the native population group itself is unavailable.
        if(!nativeGroup)for(size_t index=0;index<runtime.pedestrianModelStats.size();++index)
            if(civilianModel(index))models.push_back(index);
        if(models.empty())return -1;
        size_t minimum=SIZE_MAX;
        std::vector<size_t> choices;
        for(size_t model:models) {
            const size_t count=size_t(std::count(presentModels.begin(),presentModels.end(),model));
            if(count<minimum) {minimum=count;choices.clear();}
            if(count==minimum)choices.push_back(model);
        }
        const size_t model=choices[storylandNativeRandom(runtime.populationRandom)%choices.size()];
        if(slot==actors.size())actors.emplace_back();
        auto& actor=actors[slot];actor={};
        actor.node=uint32_t(nodeIndex);actor.nextNode=next;
        actor.routeSeed=storylandNativeRandom(runtime.populationRandom);
        actor.position=position;actor.groundOffset=position.z-node.position.z;
        const auto& target=world.paths.nodes[next].position;
        actor.yaw=std::atan2(target.y-position.y,target.x-position.x)*57.2957795f;
        auto& ped=runtime.pedestrians[slot];ped={};
        ped.model=model;ped.stats=runtime.pedestrianModelStats[model];
        ped.halloweenPopulationSpawn=true;ped.halloweenBaxterCivilian=true;
        // Do not create an ordinary civilian inside the military base.
        do {ped.speechIdentity=storylandNewCharacterSpeechIdentity();}
        while(!storylandHalloweenSelected(ped.speechIdentity)||
            (!chainsawAvailable&&storylandHalloweenChainsawSelected(ped.speechIdentity)));
        storylandUpdateZombiePedestrian(runtime,ped);
        if(!ped.zombie.active) {
            ped.renderAlpha=0;ped.populationFadeOut=true;
            return -1;
        }
        return int(slot);
    }
    return -1;
}

bool storylandCharacterTouchesVehicle(const StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world, const std::vector<StorylandNativeTrafficActor>& cars,
    int32_t character, int32_t vehicle) {
    if (!runtime.missionEnvironment) return false;
    const auto& mission = *runtime.missionEnvironment;
    const auto target = mission.missionVehicles.find(vehicle);
    if (target == mission.missionVehicles.end() || target->second.deleted || !target->second.collisionEnabled) return false;
    const auto carBody = [&](int32_t handle, StorylandNativePoint& position, StorylandNativeBody& body) {
        const auto found = mission.missionVehicles.find(handle);
        if (found == mission.missionVehicles.end() || found->second.deleted || !found->second.collisionEnabled) return false;
        const auto& car = found->second;
        if (car.spawnedSlot >= 0 && size_t(car.spawnedSlot) < cars.size() &&
            size_t(car.spawnedSlot) < runtime.vehicles.size()) {
            const auto& actor = cars[size_t(car.spawnedSlot)];
            const auto& live = runtime.vehicles[size_t(car.spawnedSlot)];
            if (live.scriptHandle != handle || !live.collisionEnabled) return false;
            position = actor.position; body = vehicleBody(live, actor.yaw); return true;
        }
        const auto model = world.collisionModels.find(uint32_t(car.model));
        if (model == world.collisionModels.end()) return false;
        position = {car.x, car.y, car.z};
        body.collision = &model->second;
        body.collisionTransform = storylandScriptObjectMatrix(0, 0, 0, 0, 0, car.heading);
        return true;
    };
    StorylandNativePoint sourcePosition, targetPosition;
    StorylandNativeBody sourceBody = storylandNativeCharacterBody(), targetBody;
    if (!carBody(vehicle, targetPosition, targetBody) || !targetBody.collision) return false;
    int32_t sourceVehicle = -1;
    if (character == 0) {
        sourcePosition = runtime.playerPosition;
        if (mission.inVehicle) sourceVehicle = mission.occupiedMissionVehicle;
        else if (!mission.playerCollisionEnabled) return false;
    } else {
        const auto found = mission.missionCharacters.find(character);
        if (found == mission.missionCharacters.end() || found->second.removeFromWorld) return false;
        const auto& ped = found->second;
        sourcePosition = {ped.x, ped.y, ped.z};
        if (!ped.attached) sourceVehicle = ped.vehicle;
        if (sourceVehicle < 0 && !ped.collisionEnabled) return false;
    }
    if (sourceVehicle >= 0 && (sourceVehicle == vehicle || !carBody(sourceVehicle, sourcePosition, sourceBody))) return false;
    // Seated actors use their vehicle's native COL spheres. On foot, the
    // movement controller uses a box envelope without a COL pointer, so it
    // must use the pedestrian box/triangle/sphere narrow phase instead.
    if (sourceVehicle >= 0)
        return storylandNativeVehicleBodiesOverlap(sourcePosition, sourceBody, targetPosition, targetBody);
    if (!std::isfinite(sourcePosition.x) || !std::isfinite(sourcePosition.y) ||
        !std::isfinite(sourcePosition.z) ||
        std::max({std::fabs(sourcePosition.x), std::fabs(sourcePosition.y), std::fabs(sourcePosition.z)}) > 1e7f)
        return false;
    StorylandNativeWorld contactWorld;
    contactWorld.collisionModels.emplace(0, *targetBody.collision);
    StorylandNativeCollisionInstance instance;
    instance.modelId = 0;
    instance.matrix = targetBody.collisionTransform;
    instance.matrix[12] += targetPosition.x;
    instance.matrix[13] += targetPosition.y;
    instance.matrix[14] += targetPosition.z;
    contactWorld.instances.push_back(instance);
    return !storylandNativeBodyClear(contactWorld, sourcePosition, sourceBody);
}

void storylandUpdatePlayerVehicleStunts(StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& vehicles) {
    if(!runtime.missionEnvironment||runtime.paused||runtime.pauseMenu)return;
    auto& environment=*runtime.missionEnvironment;
    auto& stunt=environment.playerVehicleStunt;
    const int slot=runtime.occupiedVehicle;
    const auto clearActive=[&] {
        stunt.kind=0;stunt.activeMilliseconds={};stunt.activeDistances={};
        stunt.distance=0;stunt.graceMilliseconds=0;
        stunt.vehicle=-1;stunt.previousPositionValid=false;
    };
    if(slot<0||runtime.playerVehicleSeat>=0||size_t(slot)>=runtime.vehicles.size()||size_t(slot)>=vehicles.size()||runtime.health<=0) {
        clearActive();return;
    }
    const auto& vehicle=runtime.vehicles[size_t(slot)];
    const auto& actor=vehicles[size_t(slot)];
    const int type=vehicle.nativeDefinition.nativeType;
    if(!vehicle.contactsValid||(type!=0&&type!=6&&type!=8)||vehicle.health<=0) {clearActive();return;}
    const int32_t vehicleIdentity=vehicle.scriptHandle>=0?vehicle.scriptHandle:-2-slot;
    if(stunt.vehicle!=vehicleIdentity) {
        if(stunt.vehicle!=-2-slot||vehicle.scriptHandle<0)clearActive();
        stunt.vehicle=vehicleIdentity;
    }
    float travelled=0;
    if(stunt.previousPositionValid)travelled=std::hypot(actor.position.x-stunt.previousPosition[0],
        actor.position.y-stunt.previousPosition[1],actor.position.z-stunt.previousPosition[2]);
    stunt.previousPosition={actor.position.x,actor.position.y,actor.position.z};stunt.previousPositionValid=true;
    const float frameMilliseconds=environment.nativeScriptTimeStep*20.0f;
    if(!std::isfinite(frameMilliseconds)||frameMilliseconds<0||frameMilliseconds>1000)return;
    const uint32_t elapsed=uint32_t(frameMilliseconds);
    const auto complete=[&](size_t index,uint32_t threshold) {
        const uint32_t duration=stunt.activeMilliseconds[index];
        if(duration>=threshold) {
            stunt.milliseconds[index]=int32_t(duration);stunt.distances[index]=stunt.activeDistances[index];
            static const char* timeNames[]={"Longest2WheelTime","LongestWheelieTime","LongestStoppieTime"};
            static const char* distanceNames[]={"Longest2WheelDistance","LongestWheelieDistance","LongestStoppieDistance"};
            runtime.statistics[timeNames[index]]=std::max(runtime.statistics[timeNames[index]],double(duration/1000));
            runtime.statistics[distanceNames[index]]=std::max(runtime.statistics[distanceNames[index]],double(stunt.activeDistances[index]));
        }
        stunt.activeMilliseconds[index]=0;stunt.activeDistances[index]=0;
        stunt.graceMilliseconds=0;stunt.kind=0;stunt.distance=0;
    };
    const auto advance=[&](size_t index,float recovery) {
        if(!stunt.activeMilliseconds[index])stunt.startedAt=environment.gameMilliseconds;
        stunt.kind=int32_t(index)+1;stunt.activeMilliseconds[index]+=elapsed;
        stunt.activeDistances[index]+=travelled;stunt.distance=stunt.activeDistances[index];
        stunt.graceMilliseconds=uint32_t(std::max(0.0f,float(stunt.graceMilliseconds)-float(elapsed)*recovery));
    };
    const auto grace=[&](size_t index,uint32_t threshold,bool allowed) {
        if(stunt.activeMilliseconds[index]&&allowed&&stunt.graceMilliseconds<500)
            stunt.graceMilliseconds+=elapsed;
        else complete(index,threshold);
    };
    const auto& contact=vehicle.wheelContacts;
    // VCS PS2 CPlayerInfo::Process, 0x247520..0x247BFC. Physical contacts retain
    // the native ordering; a bike has four longitudinal suspension lines.
    if(type==0) {
        stunt.activeMilliseconds[1]=stunt.activeMilliseconds[2]=0;
        if(!contact[2]&&!contact[3]&&contact[0]&&contact[1]&&vehicle.roadContactDeltaSpeed==0)
            advance(0,.5f);
        else grace(0,2000,(!contact[2]&&!contact[3])||(!contact[0]&&!contact[1]));
        return;
    }
    stunt.activeMilliseconds[0]=0;
    const uint32_t wheelieThreshold=runtime.crime.vcs?3000:5000;
    if(!contact[0]&&!contact[1]) {
        if(contact[2]||(contact[3]&&vehicle.roadContactDeltaSpeed==0))advance(1,.2f);
        else grace(1,wheelieThreshold,true);
        return;
    }
    if(stunt.activeMilliseconds[1]) {complete(1,wheelieThreshold);return;}
    if(!contact[2]&&!contact[3]&&vehicle.roadContactDeltaSpeed==0)advance(2,.2f);
    else grace(2,2000,true);
}
