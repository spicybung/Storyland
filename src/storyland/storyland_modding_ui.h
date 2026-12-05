#pragma once

#include "src/audio/storyland_mission_voice_profiles.h"
#include "src/audio/storyland_mission_voice_neural_backend.h"
#include "src/re/reVCS/control/OpcodePlatform.h"
#include "src/storyland/storyland_dyom.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

struct StorylandDyomProject;

enum class StorylandModdingFileKind { Scm, ScmPatch, Dyom, DyomVcs = Dyom, Disassembly, VoiceReference };

struct StorylandModdingServices {
    std::filesystem::path scmPath;
    std::filesystem::path gameDirectory;
    std::filesystem::path userDirectory;
    bool gameLoaded = false;
    bool vcs = false;
    StorylandVcsOpcodePlatform vcsOpcodePlatform = StorylandVcsOpcodePlatform::Ps2;
    bool playerAvailable = false;
    std::array<float, 4> playerPlacement{};
    bool selectedMapModelAvailable = false;
    int32_t selectedMapModel = -1;
    std::array<float, 4> selectedMapPlacement{};
    std::function<void(const std::array<float, 4>&)> focusMapPosition;
    std::function<std::vector<StorylandDyomModelChoice>(StorylandDyomEntityKind,
        const std::string&)> findDyomModels;
    std::function<bool(int32_t, StorylandDyomEntityKind)> dyomModelMatchesKind;
    bool canStartDyom = false;
    std::string playRestriction;
    bool dyomActive = false;
    bool dyomFinished = false;
    bool dyomFailed = false;
    size_t dyomPc = 0;
    int dyomObjective = -1;
    size_t dyomObjectiveCount = 0;
    std::string dyomObjectiveText;
    std::string dyomStatus;
    std::function<bool(const StorylandDyomProject&, std::string&)> playDyom;
    std::function<void()> stopDyom;
    StorylandMissionVoiceBackend previewMissionVoice;
    std::string missionVoiceBackendName;
    std::string missionVoicePlaybackStatus;
    bool missionVoiceBusy = false;
    bool missionVoiceFailed = false;
    std::function<void()> stopMissionVoice;
    std::function<StorylandMissionVoiceSetupInfo(std::string_view, std::string_view)> missionVoiceSetupInfo;
    std::function<bool(std::string_view, std::string_view)> checkMissionVoiceSetup;
    std::function<bool(std::string_view, std::string_view,
        const std::filesystem::path&, std::string&)> bindMissionVoiceReference;
    std::function<bool(std::string&)> openMissionVoiceSetup;
    std::function<std::string(int32_t)> modelName;
    std::function<std::filesystem::path(StorylandModdingFileKind, bool)> chooseFile;
};

class StorylandModdingUi {
public:
    StorylandModdingUi();
    ~StorylandModdingUi();
    StorylandModdingUi(const StorylandModdingUi&) = delete;
    StorylandModdingUi& operator=(const StorylandModdingUi&) = delete;

    void showScm(const std::filesystem::path& path = {});
    void showDyom(const std::filesystem::path& path = {});
    bool requestOpen(const std::filesystem::path& path);
    void draw(const StorylandModdingServices& services);
    bool visible() const;
    bool trackingDyomPreview() const;
    bool hasUnsavedChanges() const;

private:
    struct Workspace;
    std::unique_ptr<Workspace> workspace;
};
