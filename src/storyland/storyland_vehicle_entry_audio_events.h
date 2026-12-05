#pragma once

#include "src/storyland/storyland_character_sound_events.h"

inline bool storylandQueueCarjackSpeech(StorylandPlayTestRuntime& runtime, int speaker,
    const StorylandNativePoint& position, bool victim) {
    if (runtime.missionEnvironment && (!runtime.missionEnvironment->audioSubsystemEnabled ||
        (runtime.crime.vcs && runtime.missionEnvironment->vcsAudioServiceSuppressed))) return false;
    if (speaker < 0) {
        if (runtime.health <= 0 || (runtime.missionEnvironment &&
            !runtime.missionEnvironment->playerSpeechEnabled)) return false;
    } else if (size_t(speaker) < runtime.pedestrians.size()) {
        const auto& ped = runtime.pedestrians[size_t(speaker)];
        if (ped.health <= 0 || ped.bloodBurst) return false;
    } else {
        if (!runtime.missionEnvironment) return false;
        const auto found = runtime.missionEnvironment->missionCharacters.find(
            speaker - int32_t(runtime.pedestrians.size()));
        if (found == runtime.missionEnvironment->missionCharacters.end() ||
            !found->second.alive || found->second.health <= 0 || !found->second.speechEnabled) return false;
    }
    StorylandPlayTestSoundEvent event(StorylandPlayTestSound::VehicleEnter);
    event.speaker = speaker;
    event.position = position;
    event.positioned = true;
    event.nativeSpeech = (runtime.crime.vcs ? 0x78 : 0x79) + (victim ? 2 : 0);
    storylandStampCharacterSoundEvent(runtime, event);
    if (!event.speakerIdentity) return false;
    const auto duplicate = std::find_if(runtime.soundEvents.begin(), runtime.soundEvents.end(),
        [&](const auto& pending) {
            return pending.type == event.type && pending.nativeSpeech == event.nativeSpeech &&
                pending.speakerIdentity == event.speakerIdentity;
        });
    if (duplicate != runtime.soundEvents.end()) return false;
    runtime.soundEvents.push_back(event);
    return true;
}
