#pragma once

#include "src/audio/storyland_mission_voice_backend.h"
#include <filesystem>
#include <memory>

struct StorylandMissionVoiceSetupInfo {
    std::filesystem::path runtimeDirectory;
    std::filesystem::path setupScriptPath;
    std::filesystem::path pythonPath;
    std::filesystem::path workerPath;
    std::filesystem::path configurationPath;
    std::filesystem::path cataloguePath;
    std::filesystem::path referencePath;
    bool filesPresent = false;
    std::string message;
};

StorylandMissionVoiceSetupInfo storylandMissionVoiceSetupInfo(
    std::string_view profileId = {}, std::string_view language = {});
bool storylandBindMissionVoiceReference(
    std::string_view profileId, std::string_view language,
    const std::filesystem::path& wavePath, std::string& error);

namespace storylandNeuralVoiceDetail {
class Worker;
}

class StorylandNeuralMissionVoiceBackend {
public:
    StorylandNeuralMissionVoiceBackend();
    bool available(std::string& error);
    bool verify(std::string_view profileId, std::string_view language,
        std::string& message, std::string& error,
        const std::atomic_bool* cancelled = nullptr);
    bool synthesize(
        const StorylandPreparedMissionVoice& prepared,
        StorylandMissionVoicePcm& pcm,
        std::string& error,
        const std::atomic_bool* cancelled = nullptr);
    void shutdown();

private:
    std::shared_ptr<storylandNeuralVoiceDetail::Worker> runtime;
};

class StorylandMissionVoiceSynthesisBackend {
public:
    std::string name() const;
    bool available(std::string& error);
    bool verify(std::string_view profileId, std::string_view language,
        std::string& message, std::string& error,
        const std::atomic_bool* cancelled = nullptr);
    bool synthesize(
        const StorylandPreparedMissionVoice& prepared,
        StorylandMissionVoicePcm& pcm,
        std::string& error,
        const std::atomic_bool* cancelled = nullptr);
    void shutdown();

private:
    StorylandNeuralMissionVoiceBackend neural;
    StorylandEspeakMissionVoiceBackend formant;
};
