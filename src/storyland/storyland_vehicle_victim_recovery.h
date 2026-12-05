#pragma once
#include "src/re/reVCS/services/PoliceLoadout.h"

#include "src/storyland/storyland_vehicle_carjack_animation.h"
#include "src/storyland/storyland_character_audio.h"
#include "src/storyland/storyland_service_population.h"
#include "src/re/reVCS/peds/PedMotion.h"
#include "src/re/reVCS/vehicles/CarjackRecovery.h"
#include "src/storyland/storyland_weapon_attachment.h"

inline int32_t storylandPromoteCarjackDriver(StorylandPlayTestRuntime& runtime,size_t slot,
    const StorylandNativeTrafficActor& actor,const std::array<float,3>& position) {
    if(!runtime.missionEnvironment||slot>=runtime.vehicles.size()||
        !std::all_of(position.begin(),position.end(),[](float value){return std::isfinite(value);}))return -1;
    auto& world=*runtime.missionEnvironment;
    auto& vehicle=runtime.vehicles[slot];
    if(!vehicle.hasDriver||vehicle.health<=0||vehicle.coopControlled)return -1;
    if(vehicle.scriptHandle>=0) {
        const auto found=world.missionVehicles.find(vehicle.scriptHandle);
        if(found==world.missionVehicles.end()||found->second.deleted||!found->second.alive||
            found->second.spawnedSlot!=int32_t(slot)||
            found->second.model!=int32_t(vehicle.nativeDefinition.modelId))return -1;
        if(found->second.driver>=0) {
            const auto driver=world.missionCharacters.find(found->second.driver);
            return driver!=world.missionCharacters.end()&&driver->second.vehicle==vehicle.scriptHandle&&
                driver->second.passengerSeat<0&&!driver->second.attached&&!driver->second.removeFromWorld?
                driver->first:-1;
        }
    }
    if(world.missionCharacters.size()>=128||world.nextMissionCharacterHandle<1||
        world.nextMissionCharacterHandle==INT32_MAX||
        world.missionCharacters.count(world.nextMissionCharacterHandle))return -1;
    const auto model=storylandVehicleDriverModel(runtime,vehicle,uint32_t(slot));
    if(model>=runtime.pedestrianModelStats.size()||!runtime.pedestrianModelStats[model].valid)return -1;
    if(vehicle.scriptHandle<0) {
        if(world.nextMissionVehicleHandle<1||world.nextMissionVehicleHandle==INT32_MAX||
            world.missionVehicles.count(world.nextMissionVehicleHandle))return -1;
        StorylandMissionEnvironment::VehicleScriptState state;
        state.model=int32_t(vehicle.nativeDefinition.modelId);state.spawnedSlot=int32_t(slot);
        state.x=actor.position.x;state.y=actor.position.y;state.z=actor.position.z;
        state.heading=actor.yaw-90;state.health=vehicle.health;state.alive=vehicle.health>0;
        state.speed=vehicle.speed;state.ambientOrigin=true;state.persistent=false;
        state.primaryColor=vehicle.primaryColor;state.secondaryColor=vehicle.secondaryColor;
        state.colorSet=vehicle.colorSet;state.scriptColorSet=vehicle.scriptColorSet;
        vehicle.scriptHandle=world.nextMissionVehicleHandle++;
        world.missionVehicles.emplace(vehicle.scriptHandle,state);
    }
    StorylandMissionEnvironment::Character character;
    character.pedStats=runtime.pedestrianModelStats[model];
    character.model=int32_t(character.pedStats.modelId);character.type=character.pedStats.pedType;
    character.pedStat=character.pedStats.statIndex;character.animationGroup=character.pedStats.animationGroup;
    if(runtime.crime.vcs)storylandInitializeVcsPoliceLoadout(character,runtime.weapons);
    character.x=position[0];character.y=position[1];character.z=position[2];
    character.heading=actor.yaw-90;character.vehicle=vehicle.scriptHandle;
    character.persistent=false;character.creationSource=1;
    character.nativePedRandomSeed=uint8_t(world.nextNativeRandom());
    character.nativePedRandomSeedInitialized=true;
    if(runtime.crime.vcs)character.walletMoney=storylandInitialVcsWallet(world.nativeRandomState);
    else {
        const uint16_t draw=uint16_t(world.nextNativeRandom())%25u;
        character.walletMoney=draw==23?400:draw;
    }
    character.walletInitialized=true;
    character.speechProfile=world.nativePedSpeechProfile?world.nativePedSpeechProfile(character.model):-1;
    character.speechIdentity=storylandNewCharacterSpeechIdentity();
    const auto threats=world.pedTypeThreats.find(character.type);
    if(threats!=world.pedTypeThreats.end())character.fearFlags=threats->second;
    const int32_t handle=world.nextMissionCharacterHandle++;
    world.missionCharacters.emplace(handle,std::move(character));
    world.missionVehicles.at(vehicle.scriptHandle).driver=handle;
    vehicle.missionDriver=true;
    return handle;
}

inline bool storylandBeginVcsCarjackedPlayerGetUp(StorylandPlayTestRuntime& runtime,size_t slot,
    bool right,const std::array<float,3>& door,StorylandNativePoint& player) {
    if(!runtime.missionEnvironment||slot>=runtime.vehicles.size()||
        runtime.occupiedVehicle!=int32_t(slot)||runtime.playerVehicleSeat>=0||runtime.health<=0)return false;
    const auto& vehicle=runtime.vehicles[slot];auto& world=*runtime.missionEnvironment;
    if(vehicle.nativeDefinition.nativeType!=0||!world.animationDuration||!world.animationAssociationFlags)return false;
    StorylandVcsPedFallState recovery;
    float elapsed=std::numeric_limits<float>::infinity();
    bool quick=false;
    for(const auto& entry:world.characterVehicleTasks) {
        const auto& task=entry.second;
        if(task.vehicle!=vehicle.scriptHandle||!task.hijacking||!task.animating)continue;
        quick=task.quickJack;
        elapsed=std::max(0.0f,float(world.gameMilliseconds-task.startedAt)*.001f-
            task.phaseSeconds[0]-task.phaseSeconds[1]-task.phaseSeconds[2]);break;
    }
    if(!storylandPrepareCarjackedRecovery(world,vehicle.scriptHandle,
        vehicle.nativeDefinition.lowVehicle(),right,vehicle.nativeDefinition.vcsModelLayout,elapsed,recovery,quick))return false;
    runtime.playerJetSkiFall=recovery;runtime.playerJetSkiFallActive=true;
    auto& pose=runtime.vehicleExitPose;pose={};pose.active=true;
    pose.animation=recovery.animation();pose.elapsed=recovery.time;pose.group=0;
    pose.sourceVehicle=int32_t(slot);pose.duration=recovery.duration();
    player={door[0],door[1],door[2]};runtime.playerPosition=player;
    runtime.occupiedVehicle=-1;runtime.playerVehicleSeat=-1;
    runtime.grounded=false;runtime.verticalSpeed=0;runtime.jumpHorizontalValid=false;
    world.x=player.x;world.y=player.y;world.z=player.z;
    world.inVehicle=false;world.occupiedMissionVehicle=-1;world.playerPassengerSeat=-1;
    world.playerVehicleTransition=false;world.playerExitVehicleRequested=false;world.playerWarped=false;
    return true;
}

inline bool storylandRemoveScriptCarjackDriver(StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& actors,int32_t vehicleHandle,
    const std::array<float,3>& door,StorylandNativePoint& player,float& playerHeading) {
    if(!runtime.missionEnvironment||
        !std::all_of(door.begin(),door.end(),[](float value){return std::isfinite(value);}))return false;
    auto& world=*runtime.missionEnvironment;
    const auto car=world.missionVehicles.find(vehicleHandle);
    if(car==world.missionVehicles.end()||car->second.deleted||car->second.spawnedSlot<0)return false;
    const size_t slot=size_t(car->second.spawnedSlot);
    if(slot>=runtime.vehicles.size()||slot>=actors.size())return false;
    auto& vehicle=runtime.vehicles[slot];
    const auto& actor=actors[slot];
    const auto& definition=vehicle.nativeDefinition;
    if(vehicle.scriptHandle!=vehicleHandle||vehicle.coopControlled)return false;
    const bool motorcycle=definition.motorcycle();
    if(definition.nativeType!=0&&!motorcycle)return false;
    const StorylandMissionEnvironment::CharacterVehicleTask* task=nullptr;
    for(const auto& entry:world.characterVehicleTasks)
        if(entry.second.vehicle==vehicleHandle&&!entry.second.exiting&&entry.second.hijacking&&
            entry.second.animating&&!entry.second.driverRemoved) {task=&entry.second;break;}
    if(!task)return false;
    const float elapsed=std::max(0.0f,float(world.gameMilliseconds-task->startedAt)*.001f-
        task->phaseSeconds[0]-task->phaseSeconds[1]-task->phaseSeconds[2]);
    if(motorcycle&&(!std::isfinite(definition.carjackVictimHitSeconds)||
        definition.carjackVictimHitSeconds<=0||elapsed<definition.carjackVictimHitSeconds))return false;
    const bool playerVictim=runtime.occupiedVehicle==int32_t(slot)&&runtime.playerVehicleSeat<0&&
        world.inVehicle&&world.occupiedMissionVehicle==vehicleHandle&&world.playerPassengerSeat<0;
    if(playerVictim&&(world.playerCantBeDraggedOut||!world.control))return false;
    auto character=world.missionCharacters.find(car->second.driver);
    if(!playerVictim&&character==world.missionCharacters.end()&&vehicle.hasDriver&&!vehicle.missionDriver) {
        const int32_t promoted=storylandPromoteCarjackDriver(runtime,slot,actor,door);
        character=world.missionCharacters.find(promoted);
    }
    if(!playerVictim&&character==world.missionCharacters.end())return !vehicle.hasDriver;
    if(!playerVictim&&(character->second.cannotBeDraggedOut||character->second.cantBeDraggedOut))return false;
    const bool alive=playerVictim?runtime.health>0:character->second.alive&&character->second.health>0;
    uint8_t seed=uint8_t(runtime.combatRandom);
    if(!playerVictim) {
        auto& ped=character->second;
        if(!ped.nativePedRandomSeedInitialized) {
            ped.nativePedRandomSeed=uint8_t(world.nextNativeRandom());
            ped.nativePedRandomSeedInitialized=true;
        }
        seed=ped.nativePedRandomSeed;
    }
    StorylandVcsPedFallState recovery;
    if(alive) {
        if(motorcycle) {
            constexpr float radians=.01745329251994329577f;
            const float cosine=std::cos(actor.yaw*radians),sine=std::sin(actor.yaw*radians);
            const std::array<float,3> velocity{cosine*vehicle.speed-sine*vehicle.lateralSpeed,
                sine*vehicle.speed+cosine*vehicle.lateralSpeed,vehicle.verticalSpeed};
            if(!storylandCarjackBikeFall(world,seed,velocity,vehicleHandle,
                elapsed-definition.carjackVictimHitSeconds,recovery))return false;
        } else if(!storylandPrepareCarjackedRecovery(world,vehicleHandle,definition.lowVehicle(),
            task->rightHandSide,definition.vcsModelLayout,elapsed,recovery,task->quickJack))return false;
    }
    if(playerVictim) {
        if(alive) {
            runtime.playerJetSkiFall=recovery;runtime.playerJetSkiFallActive=true;
            auto& pose=runtime.vehicleExitPose;
            pose={};pose.active=true;pose.animation=recovery.animation();pose.group=0;
            pose.sourceVehicle=int32_t(slot);pose.elapsed=recovery.time;pose.duration=recovery.duration();
            pose.velocity=recovery.velocity;
        }
        player={door[0],door[1],door[2]};playerHeading=actor.yaw;
        runtime.playerPosition=player;runtime.occupiedVehicle=-1;runtime.playerVehicleSeat=-1;
        runtime.grounded=recovery.grounded;runtime.verticalSpeed=recovery.velocity[2];
        runtime.jumpHorizontalValid=false;
        world.x=player.x;world.y=player.y;world.z=player.z;world.heading=actor.yaw-90;
        world.inVehicle=false;world.occupiedMissionVehicle=-1;world.playerPassengerSeat=-1;
        world.playerVehicleTransition=false;world.playerExitVehicleRequested=false;world.playerWarped=false;
    } else {
        auto& ped=character->second;
        ped.vehicle=-1;ped.passengerSeat=-1;ped.passengerSideCarjack=false;
        ped.attached=false;ped.attachment={};
        ped.x=door[0];ped.y=door[1];ped.z=door[2];ped.heading=actor.yaw-90;
        ped.animationId=-1;ped.walkingToTarget=false;ped.movementSpeed=0;
        ped.seekRoute.clear();ped.seekRouteCursor=0;
        world.characterVehicleTasks.erase(character->first);
        world.scriptedCharacterAnimations.erase(character->first);
        world.characterWanderTasks.erase(character->first);world.characterTargets.erase(character->first);
        world.pedAnimationRequests.erase(character->first);world.pedWaitStateMilliseconds.erase(character->first);
        world.lcsWaitAnimations.erase(character->first);
        storylandClearCrouch(ped.crouch,world.gameMilliseconds);
        if(alive) {
            auto& combat=runtime.missionCombat[character->first];
            combat.contact.clear();combat.melee={};combat.crouchPose={};
            combat.verticalSpeed=recovery.velocity[2];combat.grounded=recovery.grounded;
            combat.gravityPositionValid=false;combat.airborneTime=combat.landingTime=0;
            world.vcsPedFalls[character->first]=recovery;
        }
    }
    car->second.driver=-1;
    vehicle.hasDriver=false;vehicle.missionDriver=false;vehicle.displacedDriverTime=0;
    vehicle.parked=true;vehicle.speed=0;
    return true;
}

inline bool storylandSampleVcsCarjackedContinuation(StorylandPlayTestAnimation& animation,
    const StorylandModelFile& model,const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& actors,const StorylandVcsPedFallState& state,
    const StorylandNativePoint& position,float heading,float now,StorylandAnimationBlendState& blend,
    std::vector<StorylandModelPoint>& points,std::string& error,bool skinGeometry=true) {
    if(!storylandCarjackedContinuation(state,runtime.crime.vcs)||!runtime.missionEnvironment)return false;
    const auto source=runtime.missionEnvironment->missionVehicles.find(state.sourceVehicle);
    if(source==runtime.missionEnvironment->missionVehicles.end()||source->second.deleted||source->second.spawnedSlot<0)return false;
    const auto slot=size_t(source->second.spawnedSlot);
    if(slot>=runtime.vehicles.size()||slot>=actors.size())return false;
    const auto& vehicle=runtime.vehicles[slot];const auto& actor=actors[slot];
    if(vehicle.scriptHandle!=state.sourceVehicle)return false;
    const auto& definition=vehicle.nativeDefinition;
    StorylandVehicleCarjackSample sample;
    sample.active=true;sample.rightHandSide=state.fallAnimation<=(runtime.crime.vcs?60:64);
    sample.quickJack=!runtime.crime.vcs&&state.fallAnimation==68;
    sample.elapsed=state.time;sample.fraction=state.time/state.fallDuration;
    sample.door={position.x,position.y,position.z};
    const auto seat=storylandVehicleOccupantFrame(definition,
        {actor.position.x,actor.position.y,actor.position.z},actor.yaw,definition.previewMinimumZ,
        vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,vehicle.bodyPitch+vehicle.roadPitch,
        0,actor.water,vehicle.craneCarried?&vehicle.craneFrame:nullptr);
    std::array<float,3> anchor{};
    if(!storylandSampleVehicleCarjackVictim(animation,model,definition,sample,seat,now,
        points,anchor,error,&blend.boneFrames,&blend.poseTransition,skinGeometry))return false;
    StorylandVehicleMatrix standing;
    if(!storylandStandingPedWorldFrame(model,position,heading,1.8f,standing))return false;
    const float squaredScale=standing[0]*standing[0]+standing[1]*standing[1]+standing[2]*standing[2];
    if(!std::isfinite(squaredScale)||squaredScale<=0)return false;
    StorylandVehicleMatrix inverse{};inverse[15]=1;
    for(size_t row=0;row<3;++row)for(size_t column=0;column<3;++column)
        inverse[column*4+row]=standing[row*4+column]/squaredScale;
    for(size_t row=0;row<3;++row)
        inverse[12+row]=-(inverse[row]*standing[12]+inverse[4+row]*standing[13]+inverse[8+row]*standing[14]);
    const auto orientation=storylandScriptObjectMatrix(0,0,0,0,0,90-storylandPedModelForwardAngle(model));
    const auto relative=storylandVehicleMatrixProduct(inverse,storylandVehicleMatrixProduct(seat,orientation));
    const float yaw=(90-storylandPedModelForwardAngle(model))*.01745329251994329577f;
    const std::array<float,3> localAnchor{std::cos(yaw)*anchor[0]+std::sin(yaw)*anchor[1],
        -std::sin(yaw)*anchor[0]+std::cos(yaw)*anchor[1],anchor[2]};
    const auto normal=[&](float& x,float& y,float& z) {
        const float a=relative[0]*x+relative[4]*y+relative[8]*z;
        const float b=relative[1]*x+relative[5]*y+relative[9]*z;
        const float c=relative[2]*x+relative[6]*y+relative[10]*z;
        const float length=std::hypot(a,b,c);
        if(length>0) {x=a/length;y=b/length;z=c/length;}
    };
    for(auto& point:points) {
        const auto transformed=storylandVehicleTransformPoint(relative,
            {point.x+localAnchor[0],point.y+localAnchor[1],point.z+localAnchor[2]});
        point.x=transformed[0];point.y=transformed[1];point.z=transformed[2];
        normal(point.nx,point.ny,point.nz);
        if(point.hasPs2Normal)normal(point.ps2Nx,point.ps2Ny,point.ps2Nz);
    }
    for(auto& frame:blend.boneFrames)frame=storylandVehicleMatrixProduct(relative,frame);
    const auto& bones=model.armatureBones();
    if(blend.poseTransition.previousLocal.size()==bones.size())
        for(size_t bone=0;bone<bones.size();++bone)if(bones[bone].parentIndex==UINT32_MAX)
            blend.poseTransition.previousLocal[bone]=blend.boneFrames[bone];
    return true;
}

