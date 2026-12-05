#pragma once

#include "src/storyland/storyland_native_audio.h"

inline const StorylandNativeSoundSample* storylandResolveDismembermentScream(
    const StorylandNativeAudioCatalog& catalog,const StorylandPlayTestSoundEvent& event,
    bool vcs,bool psp,uint32_t variation) {
    if(event.type!=StorylandPlayTestSound::DismembermentScream)return nullptr;
    const auto compatible=[&](const StorylandNativeSoundSample* sample) {
        return sample&&sample->frequency&&sample->psp==psp&&
            (vcs?sample->nativeLcsBank<0:sample->nativeVcsBank<0);
    };
    for(uint32_t offset=0;offset<event.nativeVoiceCount;++offset) {
        const uint32_t sample=event.nativeVoiceFirst+(variation+offset)%event.nativeVoiceCount;
        const auto* native=vcs?catalog.vcsSample(2,sample,psp):catalog.lcsSample(sample);
        if(compatible(native))return native;
    }
    const auto available=[&](std::vector<const StorylandNativeSoundSample*> samples) {
        samples.erase(std::remove_if(samples.begin(),samples.end(),
            [&](const auto* sample) {return !compatible(sample);}),samples.end());
        return samples;
    };
    const std::string gender=event.femaleVoice?"female":"male";
    auto reactions=available(catalog.matching({gender+"painonf",gender+"onfire",gender+"burn",
        gender+"scream",gender+"intensepain"},int(psp)));
    if(reactions.empty())reactions=available(catalog.characterReaction(event.femaleVoice,true,int(psp)));
    if(reactions.empty())reactions=available(catalog.characterReaction(event.femaleVoice,false,int(psp)));
    if(reactions.empty())return nullptr;
    return reactions[variation%reactions.size()];
}

inline float storylandDismembermentScreamGain(float distance) {
    return std::clamp(1.0f-distance/60.0f,0.0f,1.0f);
}
