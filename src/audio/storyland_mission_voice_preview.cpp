#include "src/audio/storyland_mission_voice_preview.h"

#include <exception>
#include <utility>

StorylandMissionVoicePreview::StorylandMissionVoicePreview(
    StartPlayback start, PlaybackActive active, StopPlayback stop)
    : startPlayback(std::move(start)), playbackActive(std::move(active)),
      stopPlayback(std::move(stop)) {}

StorylandMissionVoicePreview::~StorylandMissionVoicePreview() {
    shutdown();
}

void StorylandMissionVoicePreview::shutdown() {
    stop();
    if (worker.joinable()) worker.join();
    backend.shutdown();
    generating = false;
    verifying = false;
    generatedPcm = {};
}

StorylandMissionVoiceSetupInfo StorylandMissionVoicePreview::setupInfo(
    std::string_view profileId, std::string_view language) const {
    return storylandMissionVoiceSetupInfo(profileId, language);
}

bool StorylandMissionVoicePreview::checkSetup(std::string_view profileId, std::string_view language) {
    update();
    if (busy()) return false;
    cancelled.store(false, std::memory_order_relaxed);
    generationFinished.store(false, std::memory_order_relaxed);
    generatedPcm = {};
    generationError.clear();
    verificationMessage.clear();
    generated = false;
    failure = false;
    verifying = true;
    generating = true;
    message = "Checking Chatterbox and the selected reference recording...";
    try {
        worker = std::thread([this, profile = std::string(profileId), languageCode = std::string(language)] {
            try {
                generated = backend.verify(profile, languageCode, verificationMessage, generationError, &cancelled);
            } catch (const std::exception& exception) {
                generationError = "The Chatterbox setup check failed: " + std::string(exception.what());
                generated = false;
            } catch (...) {
                generationError = "The Chatterbox setup check stopped unexpectedly.";
                generated = false;
            }
            generationFinished.store(true, std::memory_order_release);
        });
    } catch (const std::exception& exception) {
        generating = false;
        verifying = false;
        failure = true;
        message = "Could not start the Chatterbox setup check: " + std::string(exception.what());
        return false;
    }
    return true;
}

bool StorylandMissionVoicePreview::bindReference(std::string_view profileId, std::string_view language,
                                                const std::filesystem::path& wavePath, std::string& error) {
    update();
    if (busy()) {
        error = "Stop the current voice task before changing its reference recording.";
        return false;
    }
    const bool saved = storylandBindMissionVoiceReference(profileId, language, wavePath, error);
    failure = !saved;
    message = saved ? "Reference recording saved. Choose Check setup to verify it." : error;
    return saved;
}

bool StorylandMissionVoicePreview::request(const StorylandPreparedMissionVoice& prepared) {
    update();
    if (busy()) return false;
    if (!startPlayback || !playbackActive || !stopPlayback) {
        failure = true;
        message = "Voice playback has no audio output connected.";
        return false;
    }
    if (!prepared.profile || !prepared.line || !prepared.emotion) {
        failure = true;
        message = "The voice request is incomplete.";
        return false;
    }
    const StorylandMissionVoiceRequest request{
        prepared.profile->id, prepared.line->id, prepared.text, prepared.emotion->id};
    StorylandPreparedMissionVoice verified;
    const auto check = storylandPrepareMissionVoice(request, verified);
    if (!check.accepted()) {
        failure = true;
        message = check.message;
        return false;
    }
    cancelled.store(false, std::memory_order_relaxed);
    generationFinished.store(false, std::memory_order_relaxed);
    generatedPcm = {};
    generationError.clear();
    generated = false;
    verifying = false;
    failure = false;
    message = "Synthesizing " + std::string(verified.profile->displayName) + "...";
    generating = true;
    try {
        worker = std::thread([this, verified] {
            try {
                generated = backend.synthesize(verified, generatedPcm, generationError, &cancelled);
            } catch (const std::exception& error) {
                generationError = "Speech synthesis failed: " + std::string(error.what());
                generated = false;
            } catch (...) {
                generationError = "Speech synthesis failed with an unknown error.";
                generated = false;
            }
            generationFinished.store(true, std::memory_order_release);
        });
    } catch (const std::exception& error) {
        generating = false;
        failure = true;
        message = "Could not start speech synthesis: " + std::string(error.what());
        return false;
    }
    return true;
}

void StorylandMissionVoicePreview::update() {
    if (generating && generationFinished.load(std::memory_order_acquire)) {
        if (worker.joinable()) worker.join();
        generating = false;
        if (cancelled.load(std::memory_order_relaxed)) {
            verifying = false;
            generatedPcm = {};
            return;
        }
        if (verifying) {
            verifying = false;
            failure = !generated;
            message = generated ? verificationMessage :
                generationError.empty() ? "The Chatterbox setup check failed." : generationError;
            generatedPcm = {};
            return;
        }
        if (!generated) {
            failure = true;
            message = generationError.empty() ? "Speech synthesis produced no audio." : generationError;
            generatedPcm = {};
            return;
        }
        playingPcm = std::move(generatedPcm);
        std::string error;
        try {
            playing = startPlayback(playingPcm, error);
            if (playing && !playbackActive()) {
                playing = false;
                error = "The audio output did not start playing the generated voice.";
            }
        } catch (const std::exception& exception) {
            error = exception.what();
            playing = false;
        } catch (...) {
            error = "Audio output failed with an unknown error.";
            playing = false;
        }
        failure = !playing;
        if (!playing) {
            try { stopPlayback(); } catch (...) {}
            playingPcm = {};
            message = "Voice playback failed: " + (error.empty() ? std::string("audio output rejected PCM.") : error);
            return;
        }
        message = "Playing synthesized voice.";
    }
    if (playing) {
        try {
            if (playbackActive()) return;
            stopPlayback();
            playing = false;
            playingPcm = {};
            message = "Voice playback finished.";
        } catch (const std::exception& exception) {
            try { stopPlayback(); } catch (...) {}
            playing = false;
            failure = true;
            playingPcm = {};
            message = "Voice playback failed: " + std::string(exception.what());
        } catch (...) {
            try { stopPlayback(); } catch (...) {}
            playing = false;
            failure = true;
            playingPcm = {};
            message = "Voice playback stopped because the audio output failed.";
        }
    }
}

void StorylandMissionVoicePreview::stop() {
    cancelled.store(true, std::memory_order_relaxed);
    try {
        if (stopPlayback) stopPlayback();
        failure = false;
        message = "Voice stopped.";
    } catch (...) {
        failure = true;
        message = "The voice playback output could not be stopped cleanly.";
    }
    playing = false;
    playingPcm = {};
}
