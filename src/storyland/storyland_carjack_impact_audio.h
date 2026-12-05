#pragma once

#include "src/storyland/storyland_character_sound_events.h"
#include "src/storyland/storyland_native_audio.h"
#include "src/re/reVCS/audio/AudioRandom.h"

inline bool storylandIsVehicleCarjackImpactSound(const StorylandPlayTestSoundEvent& event, bool vcs) {
    const int elbow = vcs ? 0xBB : 0xBA;
    return event.type == StorylandPlayTestSound::Melee && event.nativeSpeech < 0 &&
        (event.nativePedAudioEvent == elbow || event.nativePedAudioEvent == elbow + 1);
}

inline bool storylandQueueVehicleCarjackImpact(StorylandPlayTestRuntime& runtime,
    const StorylandNativePoint& position, bool kick, int32_t speaker = -1, uint64_t identity = 0) {
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) return false;
    if (runtime.missionEnvironment && (!runtime.missionEnvironment->audioSubsystemEnabled ||
        (runtime.crime.vcs && runtime.missionEnvironment->vcsAudioServiceSuppressed))) return false;
    StorylandPlayTestSoundEvent event(StorylandPlayTestSound::Melee);
    event.position = position;
    event.positioned = true;
    event.speaker = speaker;
    event.nativePedAudioEvent = (runtime.crime.vcs ? 0xBB : 0xBA) + (kick ? 1 : 0);
    storylandStampCharacterSoundEvent(runtime, event);
    if (identity) event.speakerIdentity = identity;
    if (!event.speakerIdentity) return false;
    for (const auto& pending : runtime.soundEvents) {
        if (pending.type == event.type && pending.nativePedAudioEvent == event.nativePedAudioEvent &&
            pending.nativeSpeech < 0 && pending.speakerIdentity == event.speakerIdentity) return false;
    }
    runtime.soundEvents.push_back(event);
    return true;
}

struct StorylandCarjackImpactAudio {
    const StorylandNativeSoundSample* sample = nullptr;
    uint32_t frequency = 0;
    uint8_t volume = 0;
    float pitch = 1;
};

inline StorylandCarjackImpactAudio storylandResolveVehicleCarjackImpactAudio(
    const StorylandNativeAudioCatalog& catalog, const StorylandPlayTestSoundEvent& event,
    bool vcs, bool psp, const StorylandVcsAudioRandom& random) {
    StorylandCarjackImpactAudio sound;
    if (!storylandIsVehicleCarjackImpactSound(event, vcs)) return sound;
    const bool kick = event.nativePedAudioEvent == (vcs ? 0xBC : 0xBB);
    // Native bike callbacks pass parameter 3. The other parameter values select
    // car-panel impacts and must not be used for this contact marker.
    // LCS PS2: 0x1A7F24/0x1A7F64. VCS PS2: 0x1C166C/0x1C16AC.
    // VCS PSP: 0xD2B8C/0xD2BEC, with the same 18000Hz rate and 30m range.
    if (vcs) sound.sample = catalog.vcsSharedSample(0, kick ? 151 : 149, psp);
    else if (!psp) sound.sample = catalog.lcsSample(kick ? 172 : 170);
    if (!sound.sample || !sound.sample->frequency) return {};
    sound.frequency = 18000;
    sound.volume = uint8_t(100u + random.words[3] % 26u);
    sound.pitch = float(sound.frequency) / float(sound.sample->frequency);
    return sound;
}

inline float storylandVehicleCarjackImpactGain(const StorylandCarjackImpactAudio& sound, float distance) {
    return sound.sample ? float(storylandRetailSoundVolume(sound.volume, 30, distance)) / 127.0f : 0;
}
