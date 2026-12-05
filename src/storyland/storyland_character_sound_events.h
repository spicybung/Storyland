#pragma once
#include "src/storyland/storyland_character_audio.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_mission_vm.h"

inline void storylandEnsureCharacterSpeechIdentities(StorylandPlayTestRuntime& runtime,StorylandMissionEnvironment& world) {
    for(auto& ped:runtime.pedestrians)
        if(!ped.speechIdentity)ped.speechIdentity=storylandNewCharacterSpeechIdentity();
    for(auto& entry:world.missionCharacters)
        if(!entry.second.speechIdentity)entry.second.speechIdentity=storylandNewCharacterSpeechIdentity();
}
inline void storylandStampCharacterSoundEvent(StorylandPlayTestRuntime& runtime,StorylandPlayTestSoundEvent& event) {
    if(event.speaker<0)event.speakerIdentity=StorylandPlayerSpeechIdentity;
    else if(size_t(event.speaker)<runtime.pedestrians.size()) {
        auto& ped=runtime.pedestrians[size_t(event.speaker)];
        if(!ped.speechIdentity)ped.speechIdentity=storylandNewCharacterSpeechIdentity();
        event.speakerIdentity=ped.speechIdentity;
    } else if(runtime.missionEnvironment) {
        const auto found=runtime.missionEnvironment->missionCharacters.find(event.speaker-int(runtime.pedestrians.size()));
        if(found!=runtime.missionEnvironment->missionCharacters.end()) {
            auto& ped=found->second;
            if(!ped.speechIdentity)ped.speechIdentity=storylandNewCharacterSpeechIdentity();
            event.speakerIdentity=ped.speechIdentity;
        }
    }
}
inline void storylandRequestWeaponHitSpeech(StorylandPlayTestRuntime& runtime,int speaker,
    const StorylandNativePoint& position,int32_t weapon) {
    if(!runtime.crime.vcs&&speaker>=0)return;
    StorylandPlayTestSoundEvent impact(StorylandPlayTestSound::Damage);
    impact.speaker=speaker;impact.position=position;impact.positioned=true;
    impact.weapon=weapon;impact.nativeSpeech=runtime.crime.vcs?int(StorylandSpeechEvent::Pain):0x6B;
    storylandStampCharacterSoundEvent(runtime,impact);
    runtime.soundEvents.push_back(impact);
}

inline bool storylandQueueDismembermentScream(StorylandPlayTestRuntime& runtime,int speaker,
    const StorylandNativePoint& position,int32_t weapon=-1,uint64_t speakerIdentity=0) {
    StorylandPlayTestSoundEvent scream(StorylandPlayTestSound::DismembermentScream);
    scream.speaker=speaker;scream.position=position;scream.positioned=true;
    scream.weapon=weapon;scream.fatal=true;
    storylandStampCharacterSoundEvent(runtime,scream);
    if(speakerIdentity)scream.speakerIdentity=speakerIdentity;
    else if(speaker < -1)scream.speakerIdentity=UINT64_MAX;
    uint16_t model=0;
    unsigned variant=0;
    int32_t profile=-1;
    if(speaker==-1&&runtime.missionEnvironment&&!runtime.missionEnvironment->playerSpeechEnabled)return false;
    if(speaker>=0&&size_t(speaker)<runtime.pedestrians.size()) {
        const auto& ped=runtime.pedestrians[size_t(speaker)];
        model=uint16_t(ped.stats.modelId);
        variant=unsigned(scream.speakerIdentity%5);
        scream.femaleVoice=ped.stats.valid&&(ped.stats.pedType==5||ped.stats.pedType==20);
    } else if(speaker>=0&&runtime.missionEnvironment) {
        const auto found=runtime.missionEnvironment->missionCharacters.find(
            speaker-int(runtime.pedestrians.size()));
        if(found!=runtime.missionEnvironment->missionCharacters.end()) {
            const auto& ped=found->second;
            if(!ped.speechEnabled)return false;
            model=uint16_t(ped.model);
            scream.femaleVoice=ped.type==5||ped.type==20;
            if(ped.type==0&&runtime.missionEnvironment->resolvePedStats) {
                StorylandPedStats stats;
                if(runtime.missionEnvironment->resolvePedStats(ped.model,-1,stats)&&stats.valid)
                    scream.femaleVoice=stats.pedType==5||stats.pedType==20;
            }
            if(ped.creationSource==2&&ped.type!=0)profile=ped.speechProfile;
        }
    }
    const StorylandSpeechRange* range=nullptr;
    if(runtime.crime.vcs) {
        const auto nativeRange=[&](StorylandSpeechEvent event) {
            return profile>0?storylandVcsSpeechProfileRange(profile,uint16_t(event)):
                storylandVcsSpeechRange(model,uint16_t(event),variant);
        };
        range=nativeRange(StorylandSpeechEvent::Burning);
        if(!range||!range->count)range=nativeRange(StorylandSpeechEvent::Death);
    } else if(speaker<0) {
        // Toni's death event has no sample; his intense-pain group contains native screams.
        range=storylandLcsPlayerSpeechRange(0x6C);
    }
    if(range) {scream.nativeVoiceFirst=range->first;scream.nativeVoiceCount=range->count;}
    runtime.soundEvents.erase(std::remove_if(runtime.soundEvents.begin(),runtime.soundEvents.end(),
        [&](const auto& event) {
            const bool sameSpeaker=scream.speakerIdentity?event.speakerIdentity==scream.speakerIdentity:
                event.speaker==speaker;
            return sameSpeaker&&event.type==StorylandPlayTestSound::Damage&&event.nativePedAudioEvent<0;
        }),runtime.soundEvents.end());
    runtime.soundEvents.push_back(scream);
    return true;
}

inline void storylandQueuePlayerDeathSounds(StorylandPlayTestRuntime& runtime) {
    if(runtime.playerDismemberment.removedMask)return;
    const bool vcs=runtime.crime.vcs;
    if(runtime.occupiedVehicle>=0&&size_t(runtime.occupiedVehicle)<runtime.vehicles.size()&&
        !runtime.playerWater.drowning&&!runtime.vehicles[size_t(runtime.occupiedVehicle)].water.engineFlooded) {
        StorylandPlayTestSoundEvent crunch(StorylandPlayTestSound::Damage);
        crunch.nativePedAudioEvent=vcs?205:204;
        crunch.position=runtime.playerPosition;crunch.positioned=true;crunch.fatal=true;
        storylandStampCharacterSoundEvent(runtime,crunch);
        runtime.soundEvents.push_back(crunch);
    }
    StorylandPlayTestSoundEvent speech(StorylandPlayTestSound::Damage);
    speech.nativeSpeech=vcs?0x67:0x68;
    speech.fatal=true;
    storylandStampCharacterSoundEvent(runtime,speech);
    runtime.soundEvents.push_back(speech);
    uint16_t flags=0;
    const bool suppressed=vcs&&runtime.reactionBindings.associationFlags&&
        runtime.reactionBindings.associationFlags(runtime.playerDeath.animation,0,flags)&&(flags&0x800u);
    if(!suppressed) {
        speech.nativeSpeech=vcs?0x66:0x67;
        runtime.soundEvents.push_back(speech);
    }
}

inline int storylandLcsPlayerDamageSpeech(int32_t weapon,uint8_t kind) {
    if(weapon==storylandNativeDrowningWeapon(false))return -1;
    if(weapon==storylandNativeFallWeapon(false))return 0x6A;
    if(weapon==15||weapon==31)return 0x6C;
    switch(storylandNativePedDamageProof(false,weapon,kind)) {
    case 1:return 0x6B;
    case 2:return 0x6C;
    case 16:return 0x8B;
    default:return 0x68;
    }
}

inline void storylandQueuePedLandingSound(StorylandPlayTestRuntime& runtime,int speaker,
    const StorylandNativePoint& position,uint8_t surface,int nativeEvent=35,
    bool requestSpeech=false) {
    StorylandPlayTestSoundEvent landing(StorylandPlayTestSound::Land);
    landing.speaker=speaker;
    landing.position=position;
    landing.positioned=true;
    landing.surface=surface;
    if(runtime.crime.vcs) {
        landing.nativePedAudioEvent=nativeEvent==36?36:35;
        if(speaker<0)landing.nativePedMoveState=uint8_t(runtime.playerSprint.movementState);
        else if(runtime.missionEnvironment&&size_t(speaker)>=runtime.pedestrians.size()) {
            const auto character=runtime.missionEnvironment->missionCharacters.find(
                speaker-int(runtime.pedestrians.size()));
            if(character!=runtime.missionEnvironment->missionCharacters.end())
                landing.nativePedMoveState=character->second.movementState;
        }
    }
    storylandStampCharacterSoundEvent(runtime,landing);
    runtime.soundEvents.push_back(landing);
    if(requestSpeech&&(runtime.crime.vcs||speaker<0)) {
        StorylandPlayTestSoundEvent speech=landing;
        speech.nativeSpeech=runtime.crime.vcs?0x69:0x6A;
        speech.nativePedAudioEvent=-1;
        runtime.soundEvents.push_back(speech);
    }
}

inline void storylandQueuePedFootstepSound(StorylandPlayTestRuntime& runtime,int speaker,
    const StorylandNativePoint& position,uint8_t surface,unsigned foot,uint8_t movementState) {
    if(foot<1||foot>2)return;
    StorylandPlayTestSoundEvent step(StorylandPlayTestSound::Footstep);
    step.speaker=speaker;
    step.position=position;
    step.positioned=true;
    step.surface=surface;
    if(runtime.crime.vcs)step.nativePedAudioEvent=32+int(foot);
    step.nativePedMoveState=movementState;
    storylandStampCharacterSoundEvent(runtime,step);
    runtime.soundEvents.push_back(step);
}

inline bool storylandPlayerLocomotionSoundAllowed(const StorylandPlayTestRuntime& runtime) {
    return runtime.health>0&&runtime.grounded&&!runtime.jumpLaunching&&runtime.landingTime<=0&&
        !runtime.playerWater.active&&runtime.debugMovement==StorylandDebugMovement::Walking&&
        runtime.occupiedVehicle<0&&
        (runtime.vehicleAction==StorylandPlayTestRuntime::VehicleAction::None||
         storylandVehicleApproachLocomotion(runtime.vehicleAction,
             runtime.vehicleTransitionPrepared,runtime.vehiclePhase.phase));
}

inline unsigned storylandQueuePlayerLocomotionSound(StorylandPlayTestRuntime& runtime,
    const StorylandNativePoint& position,float phase,float phaseAdvance,float duration) {
    if(!runtime.crime.vcs||!storylandPlayerLocomotionSoundAllowed(runtime)||
        runtime.playerStats.statIndex==39)return 0;
    const unsigned foot=storylandVcsFootstepCrossing(phase*duration,phaseAdvance*duration,duration);
    storylandQueuePedFootstepSound(runtime,-1,position,runtime.groundSurface,foot,
        uint8_t(runtime.playerSprint.movementState));
    return foot;
}
