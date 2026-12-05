#pragma once

#include "src/storyland/storyland_native_audio.h"
#include "src/re/reVCS/audio/AudioRandom.h"

enum class StorylandTyreAudioKind : uint8_t { Bump, Pop, FlatBump, Rolling };

inline const StorylandNativeSoundSample* storylandTyreAudioSample(
    const StorylandNativeAudioCatalog& catalog,StorylandTyreAudioKind kind,bool vcs,bool psp) {
    const unsigned index=unsigned(kind);
    if(vcs) {
        if(const auto* sample=catalog.vcsSample(0,(psp?335u:280u)+index,psp))return sample;
    }
    if(!vcs) {
        if(const auto* sample=catalog.lcsSample(300u+index))return sample;
    }
    constexpr const char* names[]={"sfxtyrebump","sfxtyreburst","sfxtyreburstb","sfxtyreburstl"};
    const StorylandNativeSoundSample* selected=nullptr;
    for(const auto& sample:catalog.samples) {
        if((vcs&&sample.psp!=psp)||sample.key!=names[index])continue;
        if(selected)return nullptr;
        selected=&sample;
    }
    return selected;
}

struct StorylandVehicleTyreAudio {
    const StorylandNativeSoundSample* sample=nullptr;
    uint8_t volume=0;
    uint32_t frequency=0;
    float pitch=1,range=0;
};

inline bool storylandIsTyreSound(const StorylandPlayTestSoundEvent& event) {
    return event.type==StorylandPlayTestSound::VehicleTyrePop||
        event.type==StorylandPlayTestSound::VehicleTyreBump;
}

inline StorylandVehicleTyreAudio storylandResolveVehicleTyreAudio(
    const StorylandNativeAudioCatalog& catalog,const StorylandPlayTestSoundEvent& event,
    bool vcs,bool psp,bool bike,StorylandVcsAudioRandom& random) {
    StorylandVehicleTyreAudio sound;
    if(!storylandIsTyreSound(event))return sound;
    const bool pop=event.type==StorylandPlayTestSound::VehicleTyrePop;
    sound.sample=storylandTyreAudioSample(catalog,pop?StorylandTyreAudioKind::Pop:
        event.nativeTyreFlatBump?StorylandTyreAudioKind::FlatBump:StorylandTyreAudioKind::Bump,vcs,psp);
    if(!sound.sample)return sound;
    sound.range=vcs?(pop?45.0f:25.0f):(pop?60.0f:35.0f);
    if(pop) {
        sound.volume=uint8_t(117u+random.words[4]%10u);
        sound.frequency=uint32_t(std::max<int64_t>(0,
            int64_t(sound.sample->frequency)+random.displacement(2000)));
    } else {
        const float change=std::isfinite(event.nativeTyreSuspensionChange)?
            std::max(0.0f,event.nativeTyreSuspensionChange):0;
        if(vcs) {
            const float scaled=change*(event.nativeTyreFlatBump?60.0f:100.0f);
            const uint32_t converted=scaled>=2147483648.0f?0x7fffffffu:uint32_t(scaled);
            const uint8_t narrowed=uint8_t(converted*(event.nativeTyreFlatBump?2u:4u));
            sound.volume=std::min<uint8_t>(narrowed,event.nativeTyreFlatBump?50:40);
        } else {
            const float volume=event.nativeTyreFlatBump?std::max(50.0f,120.0f*change):
                std::max(80.0f,200.0f*change);
            sound.volume=uint8_t(std::min(127.0f,volume));
        }
        const auto* bump=storylandTyreAudioSample(catalog,StorylandTyreAudioKind::Bump,vcs,psp);
        if(!bump) {sound.sample=nullptr;return sound;}
        sound.frequency=uint32_t(std::max<int64_t>(0,
            int64_t(bump->frequency)+random.displacement(bump->frequency>>4)));
        if(bike)sound.frequency*=2;
    }
    if(sound.sample->frequency)sound.pitch=float(sound.frequency)/float(sound.sample->frequency);
    return sound;
}

inline float storylandVehicleTyreSoundGain(const StorylandVehicleTyreAudio& sound,float distance) {
    return float(storylandRetailSoundVolume(sound.volume,sound.range,distance))/127.0f;
}

inline bool storylandVehicleHasRollingFlatTyre(const StorylandRuntimeVehicle& vehicle) {
    const auto& definition=vehicle.nativeDefinition;
    if(!StorylandVehicleTyres::supported(definition)||!vehicle.collisionEnabled||vehicle.water.immersion>0)return false;
    const unsigned count=definition.twoWheels()?2u:4u;
    for(unsigned index=0;index<count;++index)
        if(vehicle.tyreStatus[index]==StorylandVehicleTyres::Burst&&vehicle.wheelContactTimers[index]>0)
            return true;
    return false;
}

inline StorylandVehicleTyreAudio storylandVehicleFlatTyreLoop(
    const StorylandNativeAudioCatalog& catalog,const StorylandRuntimeVehicle& vehicle,bool psp) {
    StorylandVehicleTyreAudio sound;
    if(!storylandVehicleHasRollingFlatTyre(vehicle))return sound;
    const auto& definition=vehicle.nativeDefinition;
    const float maximum=definition.maximumTransmissionVelocity;
    if(!std::isfinite(maximum)||maximum<=0)return sound;
    const float pitch=(vehicle.bodyPitch+vehicle.roadPitch)*.017453292519943295f;
    const float vertical=definition.hasNativeSuspension&&vehicle.grounded?
        vehicle.suspensionVelocity:vehicle.verticalSpeed;
    const float speed=std::fabs(vehicle.speed*std::cos(pitch)+vertical*std::sin(pitch));
    if(!std::isfinite(speed))return sound;
    const float modifier=std::min(1.0f,(speed/50.0f)/(.3f*maximum));
    if(modifier<=.01f)return sound;
    sound.sample=storylandTyreAudioSample(catalog,StorylandTyreAudioKind::Rolling,
        definition.vcsModelLayout,psp);
    if(!sound.sample)return sound;
    sound.volume=uint8_t(100.0f*modifier);sound.frequency=uint32_t(8000.0f+5500.0f*modifier);
    sound.range=definition.vcsModelLayout?30.0f:60.0f;
    if(sound.sample->frequency)sound.pitch=float(sound.frequency)/float(sound.sample->frequency);
    return sound;
}
