static bool storylandPspFrontendActive() {
    return gDtzArchive.isPsp() && gDtzArchive.gameVariant() == StorylandDtzGameVariant::Vcs;
}

static void storylandApplyPspFrontendDefaults() {
    gStorylandPspMenuSettings = {};
    gPlayTestMissionEnvironment.controllerMode = gStorylandPspMenuSettings.controllerMode();
    gStorylandMusicVolume = StorylandVcsPspMenuSettings::musicVolume / 127.0f;
    gStorylandSfxVolume = StorylandVcsPspMenuSettings::sfxVolume / 127.0f;
    gStorylandInvertLook = true;
    gPlayTestRuntime.hud = true;
    gPlayTestMissionEnvironment.missionAudioSubtitleEnabled = false;
    gPlayTestMissionEnvironment.radarDisplayMode = 0;
    gPlayTestRadioStation = 0;
    gPlayTestRuntime.radioEnabled = !gPlayTestRadioStations.empty();
}

static void storylandResetPspFrontendSettings() {
    storylandApplyPspFrontendDefaults();
    storylandRetailFrontendPreferences(true);
    startStorylandPlayTestRadio();
}

static int storylandPspCustomTrackState() {
    if (gStorylandUserTracks.empty()) return 2;
    return gPlayTestRadioStation < gPlayTestRadioStations.size() &&
        gPlayTestRadioStations[gPlayTestRadioStation].key == "usertracks" ? 1 : 0;
}

static int storylandPspFrontendValue(const std::string& hook) {
    if (hook == "HOOK_BRIGHTNESS") return gStorylandPspMenuSettings.brightness;
    if (hook == "HOOK_PAD_SETUP") return gStorylandPspMenuSettings.padSetup;
    if (hook == "HOOK_PAD_VIEW_ONFOOT") return gStorylandPspMenuSettings.viewOnFoot;
    if (hook == "HOOK_PAD_SWAP_ANALOGUE_AND_DPAD") return gStorylandPspMenuSettings.swapAnalogueAndDpad;
    if (hook == "HOOK_PAD_INVERT_LOOK") return !gStorylandInvertLook;
    if (hook == "HOOK_RADAR_MODE") return gPlayTestMissionEnvironment.radarDisplayMode == 3 ? 2 :
        int(gPlayTestMissionEnvironment.radarDisplayMode == 1);
    if (hook == "HOOK_USE_CUSTOM_TRACKS") return storylandPspCustomTrackState();
    return -1;
}

static bool storylandSetPspFrontendValue(const std::string& hook, int value) {
    if (hook == "HOOK_BRIGHTNESS") gStorylandPspMenuSettings.brightness = std::clamp(value,128,384);
    else if (hook == "HOOK_PAD_SETUP") gStorylandPspMenuSettings.padSetup = int(value != 0);
    else if (hook == "HOOK_PAD_VIEW_ONFOOT") gStorylandPspMenuSettings.viewOnFoot = value != 0;
    else if (hook == "HOOK_PAD_SWAP_ANALOGUE_AND_DPAD") gStorylandPspMenuSettings.swapAnalogueAndDpad = value != 0;
    else if (hook == "HOOK_PAD_INVERT_LOOK") gStorylandInvertLook = value == 0;
    else if (hook == "HOOK_RADAR_MODE") gPlayTestMissionEnvironment.radarDisplayMode = value == 2 ? 3 : value;
    else if (hook == "HOOK_USE_CUSTOM_TRACKS") {
        if (gStorylandUserTracks.empty()) return true;
        const bool enable = storylandPspCustomTrackState() == 0;
        const auto found = std::find_if(gPlayTestRadioStations.begin(),gPlayTestRadioStations.end(),
            [](const auto& station) { return station.key == "usertracks"; });
        if (found == gPlayTestRadioStations.end()) return true;
        gPlayTestRadioStation = enable ? size_t(found - gPlayTestRadioStations.begin()) : 0;
        gPlayTestRuntime.radioEnabled = true;
        startStorylandPlayTestRadio();
    } else return false;
    if (hook == "HOOK_PAD_SETUP" || hook == "HOOK_PAD_SWAP_ANALOGUE_AND_DPAD")
        gPlayTestMissionEnvironment.controllerMode = gStorylandPspMenuSettings.controllerMode();
    return true;
}
