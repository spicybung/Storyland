#include "src/leeds/storyland_frontend_psp_savedata.h"
#include "src/graphics/storyland_psp_frontend_draw.h"
#include "src/storyland/storyland_stats_menu.h"
#include "src/storyland/storyland_ui_glow.h"
#include "src/re/shared/frontend/PauseMap.h"
#include "src/re/reVCS/frontend/PauseFooter.h"
#include "src/leeds/storyland_frontend_main_page.h"
#include "src/leeds/storyland_frontend_main_actions.h"
#include "src/leeds/storyland_frontend_exit_page.h"
#include "src/leeds/storyland_frontend_mission_routes.h"
#include "src/leeds/storyland_frontend_settings.h"
// VCS frontend definitions are supplied by the game's FRONTEND tree (beside PS2 and AUDIO).
// Missing authored pages use the shared host menu; they never leave a blank screen.
static void storylandLcsMenuSound(uint16_t event);
static bool storylandPlayMenuSound(uint16_t id);
static bool storylandLcsInputReady();
static void storylandOpenPauseMenu();
static void storylandResumeFromPauseMenu();
static StorylandFrontend gStorylandRetailFrontend;
static bool gStorylandRetailFrontendWasOpen=false;
static bool gStorylandRetailMainOverlay=false;
static int gStorylandRetailFrontendSlot=1;
static StorylandPspSavedataState gStorylandPspSavedata;
static StorylandGameMenuServices storylandWindowsMenuServices();
static void storylandResetPspFrontendSettings();
static bool gStorylandFrontendHasAuthoredSound=false;
static float gStorylandRetailFrontendScroll=0;
static std::string gStorylandDisplaySettingsError;

static bool storylandQueueGameStart(int slot) {
    if(slot<0||slot>8)return false;
    if(gPlayTestLoading||gStorylandGameStartQueued)return true;
    const auto missingWorld=storylandWindowsMissingWorldFiles();
    if(!missingWorld.empty()) {
        gPlayTestStatus=missingWorld;
        setStatus(widen(missingWorld));
        return false;
    }
    if(!PostMessageW(gMainWindow,WM_COMMAND,ID_VIEW_PLAY_TEST,4+slot)) {
        gPlayTestStatus="Could not start loading the game.";
        storylandRecordGameStartFailure("Opening the loading screen");
        return false;
    }
    gStorylandGameStartQueued=true;
    return true;
}

static std::vector<StorylandFrontendSettingsSection> storylandWindowsSettingsSections() {
    return storylandVcsSettingsSections(std::vector<std::string>(
        StorylandWindowsShaderNames.begin(),StorylandWindowsShaderNames.end()));
}

// Unlike ImGui's key events, these states do not depend on which child HWND
// happened to own focus when Play Game transitioned to the retail frontend.
static void storylandRetailFrontendAction(const StorylandFrontendAction& action,
    const StorylandFrontendElement& element);
static bool storylandRetailFrontendTrigger(const std::string& event,
    const StorylandFrontend::Handler& handler);
static std::array<bool,7> gStorylandFrontendKeyHeld{};
static std::array<ULONGLONG,7> gStorylandFrontendKeyNextRepeat{};
static void storylandResetFrontendKeyboard() {
    gStorylandFrontendKeyHeld.fill(false);
    gStorylandFrontendKeyNextRepeat.fill(0);
}
static bool storylandUpdateFrontendKeyboard() {
    if(gStorylandCoopPanelOpen){storylandResetFrontendKeyboard();return false;}
    if(!storylandLcsInputReady())return false;
    if(!gMainWindow||!IsWindow(gMainWindow))return false;
    const HWND foreground=GetForegroundWindow();
    const bool active=foreground==gMainWindow||
        (foreground&&GetAncestor(foreground,GA_ROOT)==gMainWindow);
    if(!active){storylandResetFrontendKeyboard();return false;}
    const std::array<int,7> keys={VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN,VK_BACK,VK_ESCAPE};
    const std::array<const char*,7> events={
        "TRIGGER_UP_PRESSED","TRIGGER_DOWN_PRESSED",
        "TRIGGER_LEFT_PRESSED","TRIGGER_RIGHT_PRESSED",
        "TRIGGER_OK_PRESSED","TRIGGER_CANCEL_PRESSED","TRIGGER_CANCEL_PRESSED"};
    const ULONGLONG now=GetTickCount64();
    bool handled=false;
    for(size_t index=0;index<keys.size();++index) {
        const bool down=(GetAsyncKeyState(keys[index])&0x8000)!=0;
        if(!down) {
            gStorylandFrontendKeyHeld[index]=false;
            gStorylandFrontendKeyNextRepeat[index]=0;
            continue;
        }
        const bool initial=!gStorylandFrontendKeyHeld[index];
        const bool repeat=index<4&&now>=gStorylandFrontendKeyNextRepeat[index];
        gStorylandFrontendKeyHeld[index]=true;
        if(!initial&&!repeat)continue;
        handled=true;
        gStorylandFrontendKeyNextRepeat[index]=now+(initial?280ull:105ull);
        if(index<4&&!gStorylandRetailFrontend.masterFocus&&
           gStorylandRetailFrontend.activePage=="MAP_PAGE")continue;
        if(index<2&&!gStorylandRetailFrontend.masterFocus&&
           (gStorylandRetailFrontend.activePage=="STATS_PAGE"||
            gStorylandRetailFrontend.activePage=="BRIEF_PAGE")) {
            const bool stats=gStorylandRetailFrontend.activePage=="STATS_PAGE";
            const size_t count=stats?storylandStatsMenuRows(gPlayTestMissionEnvironment,true).size():
                gPlayTestMissionEnvironment.briefMessages.size();
            const float step=stats?20.0f:24.0f;
            const float limit=std::max(0.0f,float(count)*step-150.0f);
            const float previous=gStorylandRetailFrontendScroll;
            gStorylandRetailFrontendScroll=std::clamp(previous+(index==0?-step:step),0.0f,limit);
            if(previous!=gStorylandRetailFrontendScroll)storylandPlayMenuSound(197);
            continue;
        }
        const auto previousPage=gStorylandRetailFrontend.activePage;
        const bool previousMasterFocus=gStorylandRetailFrontend.masterFocus;
        storylandRetailFrontendTrigger(events[index],storylandRetailFrontendAction);
        if(index>=4||!gPlayTestRuntime.pauseMenu||gStorylandRetailMainOverlay||
            gStorylandGameStartQueued||previousPage!=gStorylandRetailFrontend.activePage||
            previousMasterFocus!=gStorylandRetailFrontend.masterFocus)break;
    }
    return handled;
}

#include "src/re/reVCS/frontend/PSPMenuSettings.inc"

static void storylandRetailFrontendPreferences(bool save) {
    const auto directory=storylandUserFilesDirectory(gPlayTestMissionVm.vcs);
    if(directory.empty())return;
    const bool psp = storylandPspFrontendActive();
    auto path = directory / (psp ? L"frontend-psp.cfg" : L"frontend.cfg");
    if (!save && psp) storylandApplyPspFrontendDefaults();
    if (!save && !std::filesystem::exists(path)) {
        if (psp) path = directory / L"frontend.cfg";
        if (!std::filesystem::exists(path))
            path = storylandOldUserFilesDirectory(gPlayTestMissionVm.vcs) / L"frontend.cfg";
    }
    if(save) {
        std::ofstream file(path,std::ios::trunc);
        if(file)file<<"music "<<gStorylandMusicVolume<<"\nsfx "<<gStorylandSfxVolume
            <<"\nvibration "<<gStorylandController.vibrationEnabled<<"\ninvert "<<gStorylandInvertLook<<"\nhud "<<gPlayTestRuntime.hud
            <<"\nsubtitles "<<gPlayTestMissionEnvironment.missionAudioSubtitleEnabled
            <<"\nradar "<<gPlayTestMissionEnvironment.radarDisplayMode<<"\n";
        if (psp && file) file << "brightness " << gStorylandPspMenuSettings.brightness
            << "\npad_setup " << gStorylandPspMenuSettings.padSetup
            << "\nswap_stick " << gStorylandPspMenuSettings.swapAnalogueAndDpad
            << "\nview_on_foot " << gStorylandPspMenuSettings.viewOnFoot
            << "\nradio_station " << gPlayTestRadioStation << '\n';
    }else {
        std::ifstream file(path);std::string key;float value=0;
        while(file>>key>>value) {
            if(!std::isfinite(value))continue;
            if(key=="music")gStorylandMusicVolume=std::clamp(value,0.0f,1.0f);
            else if(key=="sfx")gStorylandSfxVolume=std::clamp(value,0.0f,1.0f);
            else if(key=="vibration")gStorylandController.setVibration(value!=0);
            else if(key=="invert")gStorylandInvertLook=value!=0;
            else if(key=="hud")gPlayTestRuntime.hud=value!=0;
            else if(key=="subtitles")gPlayTestMissionEnvironment.missionAudioSubtitleEnabled=value!=0;
            else if(key=="radar")gPlayTestMissionEnvironment.radarDisplayMode=int(std::clamp(value,0.0f,psp?3.0f:2.0f));
            else if(psp && key=="brightness")gStorylandPspMenuSettings.brightness=int(std::clamp(value,128.0f,384.0f));
            else if(psp && key=="pad_setup")gStorylandPspMenuSettings.padSetup=int(value!=0);
            else if(psp && key=="swap_stick")gStorylandPspMenuSettings.swapAnalogueAndDpad=value!=0;
            else if(psp && key=="view_on_foot")gStorylandPspMenuSettings.viewOnFoot=value!=0;
            else if(psp && key=="radio_station" && value>=0 && value<=gPlayTestRadioStations.size()) {
                gPlayTestRadioStation=size_t(value);
                gPlayTestRuntime.radioEnabled=gPlayTestRadioStation<gPlayTestRadioStations.size();
            }
        }
        if(psp)gPlayTestMissionEnvironment.controllerMode=gStorylandPspMenuSettings.controllerMode();
    }
}
static int storylandRetailFrontendValue(const StorylandFrontendElement& element) {
    const auto& hook=element.hook;
    if (storylandPspFrontendActive()) {
        const int value = storylandPspFrontendValue(hook);
        if (value >= 0) return value;
    }
    if(hook=="HOOK_SHOW_SUBTITLES")return gPlayTestMissionEnvironment.missionAudioSubtitleEnabled;
    if(hook=="HOOK_HUD_MODE")return gPlayTestRuntime.hud;
    if(hook=="HOOK_RADAR_MODE")return gPlayTestMissionEnvironment.radarDisplayMode;
    if(hook=="HOOK_MUSIC_VOLUME")return int(std::lround(gStorylandMusicVolume*element.maximum));
    if(hook=="HOOK_SFX_VOLUME")return int(std::lround(gStorylandSfxVolume*element.maximum));
    if(hook=="HOOK_VIBRATION_MODE")return gStorylandController.vibrationEnabled;
    if(hook=="HOOK_PAD_INVERT_LOOK")return gStorylandInvertLook;
    if(hook=="HOOK_RADIO_STATION")return int(gPlayTestRadioStation);
    if(hook=="HOOK_TRAILS")return gStorylandDisplaySettings.trails;
    if(hook=="HOOK_STORYLAND_MISSION_ROUTES")return gStorylandDisplaySettings.missionRoutes;
    if(hook=="HOOK_STORYLAND_AUDIO_STYLE")return int(StorylandAudioMixer::currentAudioMode());
    if(hook=="HOOK_STORYLAND_ASPECT_RATIO")return int(gStorylandDisplaySettings.aspectRatio);
    if(hook=="HOOK_STORYLAND_SHADER")return storylandWindowsShaderIndex();
    if(hook=="HOOK_STORYLAND_FXAA")return gStorylandDisplaySettings.graphicsQuality.fxaa;
    if(hook=="HOOK_STORYLAND_ANISOTROPY")return gStorylandDisplaySettings.graphicsQuality.anisotropic16x;
    if(hook=="HOOK_STORYLAND_FRAME_LIMITER")return gStorylandDisplaySettings.disableFrameLimiter;
    return 0;
}
static bool storylandRetailFrontendSetting(const std::string& hook) {
    if (storylandPspFrontendActive() && storylandPspFrontendValue(hook) >= 0) return true;
    return hook=="HOOK_NONE"||hook.empty()||hook=="HOOK_SHOW_SUBTITLES"||hook=="HOOK_HUD_MODE"||
        hook=="HOOK_RADAR_MODE"||hook=="HOOK_MUSIC_VOLUME"||hook=="HOOK_SFX_VOLUME"||
        hook=="HOOK_PAD_INVERT_LOOK"||hook=="HOOK_RADIO_STATION"||hook=="HOOK_VIBRATION_MODE"||
        hook=="HOOK_TRAILS"||hook=="HOOK_STORYLAND_MISSION_ROUTES"||
        hook=="HOOK_STORYLAND_AUDIO_STYLE"||hook=="HOOK_STORYLAND_ASPECT_RATIO"||
        hook=="HOOK_STORYLAND_SHADER"||hook=="HOOK_STORYLAND_FXAA"||
        hook=="HOOK_STORYLAND_ANISOTROPY"||hook=="HOOK_STORYLAND_FRAME_LIMITER";
}
static void storylandRetailFrontendPage(const std::string& name) {
    auto& frontend=gStorylandRetailFrontend;
    const auto page=frontend.pages.find(name);
    if(page==frontend.pages.end()){frontend.error="Menu page not found: "+name;return;}
    frontend.activePage=name;frontend.highlighted=page->second.initial;frontend.masterFocus=false;
    gStorylandRetailFrontendScroll=0;frontend.error.clear();
}
static bool storylandRetailFrontendSlotExists(int slot) {
    std::error_code error;
    return std::filesystem::is_regular_file(storylandSaveSlotPath(slot),error)||
        std::filesystem::is_regular_file(storylandPreviousSaveSlotPath(slot),error)||
        std::filesystem::is_regular_file(storylandLegacySaveSlotPath(slot),error);
}
static std::string storylandWindowsPspSlotCaption(const StorylandFrontendElement& element) {
    const auto translate=[](const std::string& key) {
        std::u16string value;
        if(gPlayTestMissionGxt.lookup(key,"",value))
            return narrow(std::wstring(value.begin(),value.end()));
        return key;
    };
    auto& frontend=gStorylandRetailFrontend;
    if(element.name=="ErrorMsg"&&!element.states.empty()&&
        (frontend.activePage=="PSP_DELETE_CONFIRM"||frontend.activePage=="PSP_OVERWRITE_CONFIRM"))
        return storylandPspConfirmationCaption(frontend.activePage,element,gStorylandPspSavedata,
            translate(element.states.front()));
    if(element.custom.rfind("CUSTOM_ITEM_SAVESLOT",0)!=0)return {};
    StorylandGameMenuServices slots;
    slots.slotExists=storylandRetailFrontendSlotExists;
    slots.slotLabel=[](int){return std::string("Saved game");};
    return storylandPspSavedataSlotCaption(element,slots,translate,frontend.activePage=="PSP_SAVE_SLOTS");
}
static bool storylandPlayMenuSound(uint16_t id) {
    if(!gPlayTestRuntime.sounds||!gPlayTestMissionEnvironment.frontendAudioEnabled)return false;
    const bool vcs=gDtzArchive.gameVariant()==StorylandDtzGameVariant::Vcs;
    const auto definition=storylandMissionEventSound(vcs,id,true);
    if(definition.nativeSilent)return false;
    const auto* sample=definition.sampleName?
        gPlayTestNativeAudio.namedVehicleSample(definition.sampleName):
        definition.sample>=0?gPlayTestNativeAudio.vcsSharedSample(definition.bank,size_t(definition.sample),gDtzArchive.isPsp()):nullptr;
    if(!sample)return false;
    auto ticket=gPlayTestGameAudio.submit(sample->bankPath,sample->slot,true,
        gStorylandSfxVolume,true,false,true,StorylandFrontendAmbience::Menu);
    if(ticket) {
        gStorylandFrontendHasAuthoredSound=true;
        if(definition.frequency>0&&sample->frequency)
            ticket->pitch=definition.frequency/float(sample->frequency);
        return true;
    }
    return false;
}

static void storylandRetailFrontendAction(const StorylandFrontendAction& action,const StorylandFrontendElement& element) {
    auto& frontend=gStorylandRetailFrontend;
    if(frontend.pspLayout) {
        if(action.name=="ACTION_PSP_RESTORE_DEFAULTS") {
            storylandResetPspFrontendSettings();
            storylandPspSelectPage(frontend,"GAME_PAGE");
            return;
        }
        if(action.name.rfind("ACTION_PSP_",0)==0||action.name=="ACTION_DELETE_GAME"||
            action.name=="ACTION_SAVE_GAME") {
            if(storylandHandlePspSavedataAction(frontend,action,gStorylandPspSavedata,
                storylandWindowsMenuServices()))return;
        }
    }
    const auto mainAction=storylandHandleVcsMainAction(frontend,action,storylandWindowsSettingsSections());
    if(mainAction.handled) {
        gStorylandRetailMainOverlay=false;
        gStorylandGameMenu.close();
        gStorylandRetailFrontendScroll=0;
        if(mainAction.openedExitConfirmation) {
            gStorylandLcsWaitForInputRelease=true;
            gStorylandLcsInputEnabledAt=GetTickCount64();
        }
        if(mainAction.exitGame)PostMessageW(gMainWindow,WM_COMMAND,ID_VIEW_PLAY_TEST,3);
        return;
    }
    if(action.name=="ACTION_PLAY_SOUND") {
        try {
            size_t end=0;const unsigned id=unsigned(std::stoul(action.parameter,&end,0));
            if(end==action.parameter.size()&&id<=UINT16_MAX) {
                const auto definition=storylandMissionEventSound(
                    gDtzArchive.gameVariant()==StorylandDtzGameVariant::Vcs,uint16_t(id),true);
                // A retail silent event stays silent; an unresolved bank does
                // not suppress the selected/moved fallback event.
                if(definition.nativeSilent||storylandPlayMenuSound(uint16_t(id)))
                    gStorylandFrontendHasAuthoredSound=true;
            }
        } catch(const std::exception&) {}
    }else if(action.name=="ACTION_NEW_GAME") {
        // Dispatch after the ImGui frame; the loading screen owns the viewport.
        if(!storylandQueueGameStart(0))frontend.error=gPlayTestStatus;
    }else if(action.name=="ACTION_PRE_LOAD_SLOT_CHECK")storylandRetailFrontendPage("LOAD_GAME_SLOT_PAGE");
    else if(action.name=="ACTION_PRE_SAVE_SLOT_CHECK")storylandRetailFrontendPage("SAVE_GAME_SLOT_PAGE");
    else if(action.name=="ACTION_PRE_DELETE_SLOT_CHECK")storylandRetailFrontendPage("DELETE_GAME_SLOT_PAGE");
    else if(action.name=="ACTION_SET_ACTIVE_PAGE_IF_SLOT_VALID") {
        if(element.custom.rfind("CUSTOM_ITEM_SAVESLOT",0)==0) {
            const auto number=element.custom.substr(sizeof("CUSTOM_ITEM_SAVESLOT")-1);
            if(number.size()==1&&number[0]>='1'&&number[0]<='8') {
                const int slot=number[0]-'0';
                if(frontend.activePage=="SAVE_GAME_SLOT_PAGE"||storylandRetailFrontendSlotExists(slot)) {
                    gStorylandRetailFrontendSlot=slot;storylandRetailFrontendPage(action.parameter);
                }
            }
        }
    }else if(action.name=="ACTION_LOAD_GAME_CONFIRM_YES") {
        if(gStorylandFrontendBootPending||gStorylandFrontend) {
            if(!storylandQueueGameStart(gStorylandRetailFrontendSlot))frontend.error=gPlayTestStatus;
        } else {
            storylandGameSaveSlot(gStorylandRetailFrontendSlot,true);
            frontend.error=gStorylandSaveStatus;
        }
    }else if(action.name=="ACTION_SAVE_GAME") {
        if(storylandCanSaveGame())storylandGameSaveSlot(gStorylandRetailFrontendSlot,false);
        else gStorylandSaveStatus="Saving is unavailable during this mission or player state.";
        const auto status=gStorylandSaveStatus;
        storylandRetailFrontendPage("SAVE_RESULT");frontend.error=status;
    }else if(action.name=="ACTION_DELETE_GAME") {
        std::error_code error;
        std::filesystem::remove(storylandSaveSlotPath(gStorylandRetailFrontendSlot),error);
        if(!error)std::filesystem::remove(storylandPreviousSaveSlotPath(gStorylandRetailFrontendSlot),error);
        if(!error)std::filesystem::remove(storylandLegacySaveSlotPath(gStorylandRetailFrontendSlot),error);
        storylandRetailFrontendPage(error?"DELETE_FAILED":"DELETE_SUCCESS");
    }else if(action.name=="ACTION_NEXT_MENU_STATE"||action.name=="ACTION_PREV_MENU_STATE") {
        const int direction=action.name=="ACTION_NEXT_MENU_STATE"?1:-1;
        if(!storylandRetailFrontendSetting(element.hook))return;
        int current=storylandRetailFrontendValue(element);
        const int count=element.hook=="HOOK_RADIO_STATION"?int(gPlayTestRadioStations.size()+1):int(element.states.size());
        if(element.type=="SLIDER_MENU_ITEM")current=std::clamp(current+direction*element.step,element.minimum,element.maximum);
        else if(count>0)current=(current+direction+count)%count;
        if (storylandPspFrontendActive() && storylandSetPspFrontendValue(element.hook,current)) {
            storylandRetailFrontendPreferences(true);
            return;
        }
        if(element.hook=="HOOK_SHOW_SUBTITLES")gPlayTestMissionEnvironment.missionAudioSubtitleEnabled=current!=0;
        if(element.hook=="HOOK_HUD_MODE")gPlayTestRuntime.hud=current!=0;
        if(element.hook=="HOOK_RADAR_MODE")gPlayTestMissionEnvironment.radarDisplayMode=current;
        if(element.hook=="HOOK_MUSIC_VOLUME")gStorylandMusicVolume=float(current)/std::max(1,element.maximum);
        if(element.hook=="HOOK_SFX_VOLUME")gStorylandSfxVolume=float(current)/std::max(1,element.maximum);
        if(element.hook=="HOOK_VIBRATION_MODE")gStorylandController.setVibration(current!=0);
        if(element.hook=="HOOK_PAD_INVERT_LOOK")gStorylandInvertLook=current!=0;
        if(element.hook=="HOOK_TRAILS") {
            gStorylandDisplaySettings.trails=current!=0;
            gStorylandDisplaySettings.save(storylandUserFilesDirectory(gPlayTestMissionVm.vcs),gStorylandDisplaySettingsError);
        }
        if(element.hook=="HOOK_STORYLAND_MISSION_ROUTES") {
            gStorylandDisplaySettings.missionRoutes=current!=0;
            gPlayTestRuntime.missionRoutesEnabled=gStorylandDisplaySettings.missionRoutes;
            gStorylandDisplaySettings.save(storylandUserFilesDirectory(gPlayTestMissionVm.vcs),gStorylandDisplaySettingsError);
        }
        if(element.hook=="HOOK_STORYLAND_AUDIO_STYLE")
            storylandSelectAudioMode(storylandAudioModeFromInt(current));
        if(element.hook=="HOOK_STORYLAND_SHADER"&&current>=0&&
            size_t(current)<StorylandWindowsShaderCommands.size())
            PostMessageW(gMainWindow,WM_COMMAND,StorylandWindowsShaderCommands[size_t(current)],0);
        bool displayChanged=false;
        if(element.hook=="HOOK_STORYLAND_ASPECT_RATIO") {
            gStorylandDisplaySettings.aspectRatio=StorylandAspectRatio(std::clamp(current,0,4));
            displayChanged=true;
        }
        if(element.hook=="HOOK_STORYLAND_FXAA") {
            gStorylandDisplaySettings.graphicsQuality.fxaa=current!=0;
            displayChanged=true;
        }
        if(element.hook=="HOOK_STORYLAND_ANISOTROPY") {
            gStorylandDisplaySettings.graphicsQuality.anisotropic16x=current!=0;
            displayChanged=true;
        }
        if(element.hook=="HOOK_STORYLAND_FRAME_LIMITER") {
            gStorylandDisplaySettings.disableFrameLimiter=current!=0;
            displayChanged=true;
        }
        if(displayChanged)
            gStorylandDisplaySettings.save(storylandUserFilesDirectory(gPlayTestMissionVm.vcs),
                gStorylandDisplaySettingsError);
        if(element.hook=="HOOK_RADIO_STATION") {
            gPlayTestRadioStation=size_t(current);
            gPlayTestRuntime.radioEnabled=current<int(gPlayTestRadioStations.size());
            startStorylandPlayTestRadio();
        }
        storylandRetailFrontendPreferences(true);
    }else if(action.name=="ACTION_RETURN_TO_GAME") {
        if(!gStorylandFrontend) {
            storylandResumeFromPauseMenu();
            gPlayTestMissionEnvironment.saveGameFinished=true;
        }
    }else if(action.name=="ACTION_MEM_CARD_RECHECK"||action.name=="ACTION_MEM_CARD_PROCEED") {
        storylandRetailFrontendPage(gPlayTestMissionEnvironment.saveMenuRequested?"SAVE_GAME_SLOT_PAGE":"LOAD_GAME_SLOT_PAGE");
    }else if(action.name=="ACTION_RESET_SCROLLING_TEXT")gStorylandRetailFrontendScroll=0;
    else if(action.name=="ACTION_VIBRATE_PAD")gStorylandController.vibrate(.5f,200);
    else if(action.name!="ACTION_REFRESH_PAGE") {
        frontend.error="This menu action is not supported yet: "+action.name;
    }
}
static bool storylandRetailFrontendTrigger(const std::string& event,const StorylandFrontend::Handler& handler) {
    auto& frontend=gStorylandRetailFrontend;
    const std::string previousPage=frontend.activePage;
    const std::string previousHighlight=frontend.masterFocus?frontend.masterHighlight:frontend.highlighted;
    const bool previousMasterFocus=frontend.masterFocus;
    gStorylandFrontendHasAuthoredSound=false;
    if(frontend.pspLayout&&frontend.masterFocus&&event=="TRIGGER_CANCEL_PRESSED") {
        if(!gStorylandFrontend)storylandResumeFromPauseMenu();
        else handler({"ACTION_STORYLAND_EXIT_GAME",{}},{});
        return true;
    }
    const bool handled=frontend.trigger(event,handler,0,
        storylandShouldConfirmNewGame(gPlayTestActive&&gPlayTestGameMode&&!gStorylandFrontend,
            storylandHasAnyGameSave(storylandRetailFrontendSlotExists)));
    storylandRestoreVcsMainPage(frontend,gStorylandFrontend);
    const bool changed=previousPage!=frontend.activePage||previousMasterFocus!=frontend.masterFocus||
        previousHighlight!=(frontend.masterFocus?frontend.masterHighlight:frontend.highlighted);
    const int direction=event=="TRIGGER_UP_PRESSED"?-1:event=="TRIGGER_DOWN_PRESSED"?1:0;
    bool moved=false;
    if(direction&&!changed) {
        const auto* page=frontend.focusedPage();
        if(page) {
            std::vector<const StorylandFrontendElement*> choices;
            for(const auto& element:page->elements) {
                if(element.name.empty()||element.triggers.empty()||
                    element.type=="IMAGE_MENU_ITEM"||
                    !storylandRetailFrontendSetting(element.hook))continue;
                const bool actionable=element.triggers.count("TRIGGER_OK_PRESSED")||
                    element.triggers.count("TRIGGER_ON_HIGHLIGHT")||
                    element.triggers.count("TRIGGER_LEFT_PRESSED")||
                    element.triggers.count("TRIGGER_RIGHT_PRESSED");
                if(actionable)choices.push_back(&element);
            }
            std::stable_sort(choices.begin(),choices.end(),[](const auto* a,const auto* b) {
                return a->y==b->y?a->x<b->x:a->y<b->y;
            });
            if(choices.size()>1) {
                const auto selected=frontend.masterFocus?frontend.masterHighlight:frontend.highlighted;
                auto current=std::find_if(choices.begin(),choices.end(),[&](const auto* choice) {
                    return choice->name==selected;
                });
                const size_t index=current==choices.end()?0:
                    size_t(current-choices.begin());
                const size_t next=(index+choices.size()+size_t(direction>0?1:choices.size()-1))%choices.size();
                const std::string& name=choices[next]->name;
                (frontend.masterFocus?frontend.masterHighlight:frontend.highlighted)=name;
                moved=name!=selected;
                if(moved)frontend.trigger("TRIGGER_ON_HIGHLIGHT",handler,0,true);
            }
        }
    }
    if((handled||moved||changed)&&event!="TRIGGER_ON_HIGHLIGHT"&&
       !gStorylandFrontendHasAuthoredSound)
        storylandPlayMenuSound(event=="TRIGGER_CANCEL_PRESSED"?196:
            event=="TRIGGER_OK_PRESSED"?198:197);
    return handled||moved||changed;
}

static bool storylandDrawRetailFrontend(float gameTop) {
    auto& frontend=gStorylandRetailFrontend;
    if(gPlayTestActive&&gPlayTestMissionEnvironment.saveMenuRequested)gPlayTestRuntime.pauseMenu=true;
    const bool open=(gPlayTestActive||gStorylandFrontendBootPending)&&
        gPlayTestRuntime.pauseMenu&&!gPlayTestOpeningMovies.active();
    if(!open){gStorylandRetailFrontendWasOpen=false;gStorylandRetailMainOverlay=false;storylandResetFrontendKeyboard();return false;}
    if(!gStorylandRetailFrontendWasOpen) {
        gStorylandPspSavedata={};
        ImGui::SetWindowFocus(nullptr);
        if(gPreview)SetFocus(gPreview);
        if (!storylandPspFrontendActive()) storylandRetailFrontendPreferences(false);
        const std::string menuLanguage=gStorylandUiLanguage==StorylandUiLanguage::FrenchQuebec?"FR":
            gStorylandUiLanguage==StorylandUiLanguage::Italian?"IT":"";
        const bool sameLanguage=!frontend.pspLayout||frontend.pspLanguage==menuLanguage;
        const bool loaded=(!frontend.pages.empty()&&sameLanguage)||frontend.loadFromGamePaths({
            std::filesystem::path(gDtzArchive.sourcePath()),
            std::filesystem::path(gArchiveBrowser.lvzPath()),
            std::filesystem::path(gPlayTestScmPath)},false,menuLanguage);
        if(!loaded)gPlayTestStatus=frontend.error;
        else if(frontend.pspLayout) {
            storylandPreparePspSavedataPages(frontend,!gStorylandFrontend);
            frontend.resetPsp(gStorylandFrontend);
            if(gStorylandFrontend) {
                storylandPrepareVcsMainPage(frontend);
                storylandRestoreVcsMainPage(frontend,true);
            }
        }else {
            storylandPrepareVcsMissionRoutes(frontend);
            frontend.reset();frontend.masterHighlight=gStorylandFrontend?"Game_t":"Map_t";
            storylandRetailFrontendTrigger("TRIGGER_ON_HIGHLIGHT",storylandRetailFrontendAction);
            if(gStorylandFrontend) {
                storylandPrepareVcsMainPage(frontend);
                storylandRetailFrontendPage("STORYLAND_MAIN_PAGE");
            }
        }
    }
    gStorylandRetailFrontendWasOpen=true;
    if(frontend.pages.empty())return false;
    if(gPlayTestMissionEnvironment.saveMenuRequested) {
        gPlayTestMissionEnvironment.saveMenuRequested=false;
        if(frontend.pspLayout)storylandOpenPspSaveDialog(frontend,gStorylandPspSavedata,true);
        else storylandRetailFrontendPage("SAVE_GAME_SLOT_PAGE");
    }
    const auto windowSize=ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0,gameTop),windowSize,IM_COL32_BLACK);
    const float scale=std::min(windowSize.x/480.0f,std::max(1.0f,windowSize.y-gameTop)/272.0f);
    const int canvasWidth=std::max(1,int(std::lround(480.0f*scale)));
    const int canvasHeight=std::max(1,int(std::lround(272.0f*scale)));
    const auto size=ImGui::GetIO().DisplaySize;
    auto* draw=ImGui::GetBackgroundDrawList();
    draw->PushClipRect(ImVec2(0,gameTop),size,true);
    draw->AddRectFilled(ImVec2(0,gameTop),size,IM_COL32_BLACK);
    const float sx=float(canvasWidth)/480.0f,sy=float(canvasHeight)/272.0f;
    const float originX=float((windowSize.x-canvasWidth)*.5f);
    const float originY=gameTop+float((windowSize.y-gameTop-canvasHeight)*.5f);
    draw->PushClipRect(ImVec2(originX,originY),
        ImVec2(originX+canvasWidth,originY+canvasHeight),true);
    storylandDrawRetailFrontendBackground(draw,&gPlayTestHudAssets,ImVec2(originX,originY),
        ImVec2(originX+canvasWidth,originY+canvasHeight));
    const auto translate=[](const std::string& key) {
        if(const auto* mainLabel=storylandVcsMainMenuLabel(key))return std::string(mainLabel);
        std::u16string text;
        if(gPlayTestMissionGxt.lookup(key,"",text))
            return narrow(std::wstring(text.begin(),text.end()));
        static const std::map<std::string,std::string> fallback={
            {"FES_LOA","Load Game"},{"FES_NGA","New Game"},
            {"FES_DGM","Delete Game"},{"FEM_SEL","Select"},
            {"FEM_NAV","Navigate"},{"FEM_MOV","Move"},{"FEM_BAK","Back"}
        };
        const auto found=fallback.find(key);
        return found!=fallback.end()?found->second:key;
    };
    const bool settingsPage=storylandIsVcsSettingsPage(frontend.activePage);
    const bool inputReady=storylandLcsInputReady();
    const bool inputEnabled=inputReady&&!gStorylandRetailMainOverlay&&!gStorylandCoopPanelOpen&&
        !ImGui::GetIO().WantTextInput&&!ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
    bool inputHandled=false;
    const auto text=[&](const StorylandFrontendElement& element,const std::string& caption,float x,float y,ImU32 color,bool glow=false) {
        static constexpr const char* fonts[]={"fancytext","gametext","bigtext","pagertext"};
        const char* nativeFont=fonts[std::clamp(element.font,0,3)];
        const char* font=storylandRetailFrontendFont(&gPlayTestHudAssets,nativeFont);
        StorylandTextLayout layout;layout.horizontalScale=element.scaleX/std::max(.01f,element.scaleY)*sx/sy;
        const auto metrics=gPlayTestHudAssets.fonts.find(font);
        const float lineHeight=metrics==gPlayTestHudAssets.fonts.end()?32.0f:float(metrics->second.height);
        float height=lineHeight*element.scaleY*sy;
        if(settingsPage&&element.width>0&&element.custom!="STORYLAND_SETTINGS_HELP") {
            const float measured=storylandMeasurePlayTestText(&gPlayTestHudAssets,caption.c_str(),
                height,0,font,&layout).x;
            const float available=element.width*sx;
            if(measured>available)height*=available/measured;
        }
        const bool centered=element.horizontal==1;
        const float anchor=x+(centered?element.width*.5f:element.horizontal==2?element.width:0);
        layout.rightAligned=element.horizontal==2;
        const ImVec2 position(originX+anchor*sx,originY+y*sy);
        if(glow)storylandDrawUiGlow(position,ImVec2(sx*1.25f,sy*1.25f),color,
            [&](ImVec2 point,ImU32 tint) {
                storylandDrawPlayTestText(draw,&gPlayTestHudAssets,point,tint,
                    caption.c_str(),height,element.width*sx,font,centered,&layout);
            });
        storylandDrawPlayTestText(draw,&gPlayTestHudAssets,position,color,
            caption.c_str(),height,element.width*sx,font,centered,&layout);
    };
    const auto render=[&](const std::string& name,bool master) {
        const auto page=frontend.pages.find(name);if(page==frontend.pages.end())return;
        for(const auto& element:page->second.elements) {
            if(settingsPage&&element.custom=="STORYLAND_SETTINGS_HELP"&&
                !gStorylandDisplaySettingsError.empty())continue;
            const bool selected=master?element.name==frontend.masterHighlight:
                !frontend.masterFocus&&element.name==frontend.highlighted;
            const bool enabled=storylandRetailFrontendSetting(element.hook);
            const auto color=enabled?(selected?element.highlightColor:element.color):IM_COL32(110,110,110,255);
            if(element.type=="IMAGE_MENU_ITEM") {
                std::string textureName=element.texture;
                std::transform(textureName.begin(),textureName.end(),textureName.begin(),
                    [](unsigned char character){return char(std::tolower(character));});
                auto texture=storylandRetailSpriteTexture(&gPlayTestHudAssets,"retail:"+textureName);
                if(!texture)texture=storylandRetailSpriteTexture(&gPlayTestHudAssets,textureName);
                if(!texture)texture=storylandRetailSpriteTexture(&gPlayTestHudAssets,"frontend:"+textureName);
                if(texture)draw->AddImage(texture,ImVec2(originX+element.x*sx,originY+element.y*sy),
                    ImVec2(originX+(element.x+element.width)*sx,originY+(element.y+element.height)*sy));
            }else if(!element.states.empty()) {
                int value=storylandRetailFrontendValue(element);
                value=std::clamp(value,0,int(element.states.size())-1);
                const auto caption=element.hook=="HOOK_RADIO_STATION"?
                    (gPlayTestRadioStation<gPlayTestRadioStations.size()?gPlayTestRadioStations[gPlayTestRadioStation].label:translate("FEA_NON")):
                    translate(element.states[size_t(value)]);
                // Some authored buttons repeat the same GXT key for their
                // label and sole state. Draw the label once, not as a value too.
                if(element.label.empty()||element.states.size()!=1||
                    element.states.front()!=element.label)
                    text(element,frontend.pspLayout?storylandPspConfirmationCaption(name,element,
                        gStorylandPspSavedata,caption):caption,element.x,element.y,color,selected&&enabled);
            }else if(element.type=="SLIDER_MENU_ITEM") {
                const float range=float(std::max(1,element.maximum-element.minimum));
                const float fraction=std::clamp((storylandRetailFrontendValue(element)-element.minimum)/range,0.0f,1.0f);
                const int segments=std::max(1,(element.maximum-element.minimum+element.step-1)/element.step);
                for(int segment=0;segment<segments;++segment) {
                    const float left=element.x+float(segment)*element.width/segments;
                    const float height=4+float(segment+1)*8/segments;
                    draw->AddRectFilled(ImVec2(originX+left*sx,originY+(element.y+12-height)*sy),
                        ImVec2(originX+(left+element.width/segments-2)*sx,originY+(element.y+12)*sy),
                        float(segment)/segments<fraction?color:IM_COL32(70,70,70,255));
                }
            }else if(element.custom.rfind("CUSTOM_ITEM_SAVESLOT",0)==0) {
                const auto number=element.custom.substr(sizeof("CUSTOM_ITEM_SAVESLOT")-1);
                if(number.size()==1&&number[0]>='1'&&number[0]<='8') {
                    const bool exists=storylandRetailFrontendSlotExists(number[0]-'0');
                    std::string caption="Slot "+number+(exists?"":" - "+translate("FESZ_EF"));
                    if(frontend.pspLayout)
                        caption=storylandPspSlotCaption(number,exists,"Saved game",
                            frontend.activePage=="PSP_SAVE_SLOTS",translate);
                    text(element,caption,element.x,element.y,color,selected);
                }
            }
            if(inputEnabled&&!inputHandled&&!element.triggers.empty()&&enabled) {
                const float left=element.label.empty()?element.x:std::min(element.x,element.x+element.labelX);
                const ImVec2 minimum(originX+left*sx,originY+element.y*sy);
                const ImVec2 maximum(originX+(element.x+element.width)*sx,originY+(element.y+std::min(element.height,22.0f))*sy);
                const bool click=ImGui::IsMouseClicked(ImGuiMouseButton_Left);
                const bool previous=settingsPage&&ImGui::IsMouseClicked(ImGuiMouseButton_Right);
                if(!ImGui::GetIO().WantCaptureMouse&&(click||previous)&&ImGui::IsMouseHoveringRect(minimum,maximum)&&
                    !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)) {
                    inputHandled=true;
                    ImGui::SetWindowFocus(nullptr);
                    frontend.masterFocus=master;
                    (master?frontend.masterHighlight:frontend.highlighted)=element.name;
                    storylandRetailFrontendTrigger("TRIGGER_ON_HIGHLIGHT",storylandRetailFrontendAction);
                    const float mouseX=(ImGui::GetIO().MousePos.x-originX)/sx;
                    const bool decrease=previous||(settingsPage&&!element.label.empty()&&
                        mouseX>=element.x&&mouseX<element.x+element.width*.35f);
                    storylandRetailFrontendTrigger(decrease?"TRIGGER_LEFT_PRESSED":"TRIGGER_OK_PRESSED",
                        storylandRetailFrontendAction);
                }
            }
            if(!element.label.empty()) {
                auto label=element;
                label.width=settingsPage?std::max(0.0f,-element.labelX-12.0f):0;
                label.horizontal=element.labelAlignment==1?2:0;
                text(label,translate(element.label),element.x+element.labelX,element.y+element.labelY,color,selected&&enabled);
            }
        }
    };
    gPlayTestRuntime.pauseMap=!frontend.pspLayout&&frontend.activePage=="MAP_PAGE";
    if(frontend.pspLayout) {
        StorylandPspFrontendDrawServices services;
        services.artwork=&gPlayTestHudAssets;
        services.translate=translate;
        services.value=storylandRetailFrontendValue;
        services.enabled=[](const StorylandFrontendElement& element) {
            return storylandRetailFrontendSetting(element.hook);
        };
        services.map=[](ImVec2 first,ImVec2 last,bool acceptsPointer) {
            storylandDrawPauseMap(ImGui::GetBackgroundDrawList(),gPlayTestRuntime,gDtzArchive.nativeWorld().paths,gNativePedestrians,
                {gPlayerWorldX,gPlayerWorldY,gPlayerWorldZ},gPlayTestPlayerHeading,true,&gPlayTestHudAssets,
                &gPlayTestMissionEnvironment,gPlayTestMissionEnvironment.invertedMap,first,last,
                gPlayTestActive&&!gStorylandFrontend,acceptsPointer,true);
        };
        services.custom=[&](const StorylandFrontendElement& element,ImVec2 first,ImVec2 last) {
            if(element.type!="SCROLLING_ITEM")return;
            draw->PushClipRect(first,last,true);
            float y=element.y-gStorylandRetailFrontendScroll;
            if(element.textSource=="TEXT_SOURCE_BRIEF") {
                for(auto it=gPlayTestMissionEnvironment.briefMessages.rbegin();
                    it!=gPlayTestMissionEnvironment.briefMessages.rend()&&y<element.y+element.height;++it) {
                    const auto units=storylandMissionFormattedText(gPlayTestMissionEnvironment,it->key,it->numbers,it->stringKey);
                    const auto caption=narrow(std::wstring(units.begin(),units.end()));
                    text(element,caption,element.x,y,element.color);
                    const float height=32*element.scaleY*sy;
                    y+=std::max(24.0f,storylandMeasurePlayTestText(&gPlayTestHudAssets,caption.c_str(),height,
                        element.width*sx,storylandRetailFrontendFont(&gPlayTestHudAssets)).y/sy+3);
                }
            }else if(element.textSource=="TEXT_SOURCE_STATS_TITLES"||element.textSource=="TEXT_SOURCE_STATS_VALUES") {
                for(const auto& row:storylandStatsMenuRows(gPlayTestMissionEnvironment,true)) {
                    if(y>=element.y+element.height)break;
                    const auto label=translate(row.labelKey);
                    text(element,element.textSource=="TEXT_SOURCE_STATS_VALUES"?row.value:
                        (label==row.labelKey?std::string(row.fallback):label),element.x,y,element.color);
                    y+=20;
                }
            }
            draw->PopClipRect();
        };
        services.caption=storylandWindowsPspSlotCaption;
        services.status=frontend.error.empty()?gStorylandGameStartError:frontend.error;
        const auto press=storylandDrawPspFrontend(frontend,services,ImVec2(originX,originY),
            ImVec2(originX+canvasWidth,originY+canvasHeight),inputEnabled);
        if(!press.event.empty()) {
            if(!press.element.empty()) {
                frontend.masterFocus=press.master;
                (press.master?frontend.masterHighlight:frontend.highlighted)=press.element;
                storylandRetailFrontendTrigger("TRIGGER_ON_HIGHLIGHT",storylandRetailFrontendAction);
            }
            storylandRetailFrontendTrigger(press.event,storylandRetailFrontendAction);
            inputHandled=true;
        }
    }else {
        render(frontend.activePage,false);
        if(frontend.masterFocus) render("MASTER",true);
        // The original button pages use two different rows. Keep the PC controls
        // together on one baseline, with measured text instead of fixed-width boxes.
        const bool mapControls=!frontend.masterFocus&&frontend.activePage=="MAP_PAGE";
        std::vector<std::string> footerLabels;
        if(mapControls) {
            footerLabels={"Arrows: Pan", "+/-: Zoom", "C: Collectibles", "Esc: "+translate("FEM_BAK")};
        } else {
            footerLabels={"Arrows: "+translate("FEM_MOV"), "Enter: "+translate("FEM_SEL"),
                "Esc: "+translate("FEM_BAK")};
        }
        const char* footerFont=storylandRetailFrontendFont(&gPlayTestHudAssets);
        const float footerHeight=12.0f*sy;
        const float footerLeft=originX+18.0f*sx;
        const float footerWidth=444.0f*sx;
        std::vector<float> footerWidths;
        footerWidths.reserve(footerLabels.size());
        for(const auto& caption:footerLabels)
            footerWidths.push_back(storylandMeasurePlayTestText(&gPlayTestHudAssets,caption.c_str(),
                footerHeight,0,footerFont).x);
        const auto footer=storylandVcsPauseFooterLayout(footerWidth,footerWidths,12.0f*sx);
        for(size_t index=0;index<footerLabels.size();++index)
            storylandDrawPlayTestText(draw,&gPlayTestHudAssets,
                ImVec2(footerLeft+footer.offsets[index],originY+250.0f*sy),IM_COL32_WHITE,
                footerLabels[index].c_str(),footerHeight*footer.scale,0,footerFont);
    }
    if(!frontend.pspLayout&&frontend.activePage=="BRIEF_PAGE") {
        StorylandFrontendElement e;e.width=430;e.scaleX=.4f;e.scaleY=.5f;
        float y=50-gStorylandRetailFrontendScroll;
        draw->PushClipRect(ImVec2(originX+20*sx,originY+45*sy),ImVec2(originX+460*sx,originY+205*sy),true);
        for(auto it=gPlayTestMissionEnvironment.briefMessages.rbegin();it!=gPlayTestMissionEnvironment.briefMessages.rend()&&y<200;++it) {
            const auto units=storylandMissionFormattedText(gPlayTestMissionEnvironment,it->key,it->numbers,it->stringKey);
            const auto caption=narrow(std::wstring(units.begin(),units.end()));
            text(e,caption,25,y,IM_COL32_WHITE);
            y+=std::max(24.0f,storylandMeasurePlayTestText(&gPlayTestHudAssets,caption.c_str(),16*sy,430*sx,
                storylandRetailFrontendFont(&gPlayTestHudAssets)).y/sy+5);
        }
        draw->PopClipRect();
    }
    if(!frontend.pspLayout&&frontend.activePage=="STATS_PAGE") {
        StorylandFrontendElement label;label.width=325;label.scaleX=.35f;label.scaleY=.45f;
        StorylandFrontendElement value=label;value.width=430;value.horizontal=2;
        float y=50-gStorylandRetailFrontendScroll;
        draw->PushClipRect(ImVec2(originX+20*sx,originY+45*sy),ImVec2(originX+460*sx,originY+205*sy),true);
        for(const auto& row:storylandStatsMenuRows(gPlayTestMissionEnvironment,true)) {
            const auto translated=translate(row.labelKey);
            draw->PushClipRect(ImVec2(originX+20*sx,originY+45*sy),ImVec2(originX+350*sx,originY+205*sy),true);
            text(label,translated==row.labelKey?row.fallback:translated,25,y,IM_COL32_WHITE);
            draw->PopClipRect();
            text(value,row.value,25,y,IM_COL32_WHITE);
            y+=20;
        }
        draw->PopClipRect();
    }
    const auto& menuError=frontend.error.empty()?gStorylandGameStartError:frontend.error;
    if(!frontend.pspLayout&&!menuError.empty()) {
        StorylandFrontendElement e;e.width=440;e.scaleX=.3f;e.scaleY=.4f;
        text(e,menuError,20,180,IM_COL32(255,190,160,255));
    }
    if(settingsPage&&!gStorylandDisplaySettingsError.empty()) {
        StorylandFrontendElement e;e.width=440;e.scaleX=.3f;e.scaleY=.4f;
        e.custom="STORYLAND_SETTINGS_HELP";
        text(e,gStorylandDisplaySettingsError,20,224,IM_COL32(255,190,160,255));
    }
    draw->PopClipRect();
    draw->PopClipRect();
    // Poll at the frame boundary, even when ImGui considers the preview or
    // a docked panel to be the keyboard owner.
    if(!gPlayTestRuntime.pauseMenu)return true;
    if(inputEnabled&&!inputHandled)
        inputHandled=storylandUpdateFrontendKeyboard();
    // Use ImGui only for the input event stream, not widgets, focus, or layout.
    if(inputEnabled&&!inputHandled&&!gStorylandGameStartQueued) {
        if(frontend.activePage=="BRIEF_PAGE"||frontend.activePage=="STATS_PAGE") {
            const size_t lines=frontend.activePage=="BRIEF_PAGE"?gPlayTestMissionEnvironment.briefMessages.size():storylandStatsMenuRows(gPlayTestMissionEnvironment,true).size();
            gStorylandRetailFrontendScroll=std::clamp(gStorylandRetailFrontendScroll-ImGui::GetIO().MouseWheel*24.0f,
                0.0f,std::max(0.0f,float(lines)*(frontend.activePage=="STATS_PAGE"?20.0f:24.0f)-150.0f));
        }
        const auto pressed=[](ImGuiKey key,ImGuiKey pad) {
            const bool repeat=key==ImGuiKey_LeftArrow||key==ImGuiKey_RightArrow||
                key==ImGuiKey_UpArrow||key==ImGuiKey_DownArrow;
            return ImGui::IsKeyPressed(pad,repeat);
        };
        const bool mapFocused=!frontend.masterFocus&&frontend.activePage=="MAP_PAGE";
        if(mapFocused) {
            storylandGameMenuUpdateMap(gPlayTestRuntime.pauseMapZoom,gPlayTestRuntime.pauseMapPanX,
                gPlayTestRuntime.pauseMapPanY,gPlayTestRuntime.mapCollectibleLayer,gPlayTestRuntime.pauseMapWaypoint,
                gPlayTestHudAssets.radarWorldMinimum,gPlayTestHudAssets.radarTileSize*gPlayTestHudAssets.radarGrid,
                gPlayTestMissionEnvironment.invertedMap);
        }else {
            if(pressed(ImGuiKey_LeftArrow,ImGuiKey_GamepadDpadLeft)) {
                storylandRetailFrontendTrigger("TRIGGER_LEFT_PRESSED",storylandRetailFrontendAction);
                return true;
            }
            if(pressed(ImGuiKey_RightArrow,ImGuiKey_GamepadDpadRight)) {
                storylandRetailFrontendTrigger("TRIGGER_RIGHT_PRESSED",storylandRetailFrontendAction);
                return true;
            }
        }
        const bool scrolling=!frontend.masterFocus&&(frontend.activePage=="BRIEF_PAGE"||frontend.activePage=="STATS_PAGE");
        if(!mapFocused&&pressed(ImGuiKey_UpArrow,ImGuiKey_GamepadDpadUp)) {
            if(scrolling)gStorylandRetailFrontendScroll=std::max(0.0f,gStorylandRetailFrontendScroll-
                (frontend.activePage=="STATS_PAGE"?20.0f:24.0f));
            else storylandRetailFrontendTrigger("TRIGGER_UP_PRESSED",storylandRetailFrontendAction);
            return true;
        }
        if(!mapFocused&&pressed(ImGuiKey_DownArrow,ImGuiKey_GamepadDpadDown)) {
            if(scrolling) {
                const size_t lines=frontend.activePage=="BRIEF_PAGE" ? gPlayTestMissionEnvironment.briefMessages.size() :
                    storylandStatsMenuRows(gPlayTestMissionEnvironment,true).size();
                const float step=frontend.activePage=="STATS_PAGE"?20.0f:24.0f;
                gStorylandRetailFrontendScroll=std::min(gStorylandRetailFrontendScroll+step,
                    std::max(0.0f,float(lines)*step-150.0f));
            }
            else storylandRetailFrontendTrigger("TRIGGER_DOWN_PRESSED",storylandRetailFrontendAction);
            return true;
        }
        if(pressed(ImGuiKey_Enter,ImGuiKey_GamepadFaceDown))
            storylandRetailFrontendTrigger("TRIGGER_OK_PRESSED",storylandRetailFrontendAction);
        else if(pressed(ImGuiKey_Backspace,ImGuiKey_GamepadFaceRight))
            storylandRetailFrontendTrigger("TRIGGER_CANCEL_PRESSED",storylandRetailFrontendAction);
    }
    return true;
}

static StorylandGameMenuServices storylandWindowsMenuServices() {
    StorylandGameMenuServices services;
    services.artwork=&gPlayTestHudAssets;
    services.loaded=gPlayTestActive||gStorylandFrontendBootPending;
    services.vcsVisualGlow=services.loaded&&gPlayTestMissionVm.vcs;
    services.active=gPlayTestActive&&gPlayTestGameMode&&!gStorylandFrontend;
    if(gStorylandFrontend)services.startError=gStorylandGameStartError;
    services.title=gPlayTestMissionVm.vcs?"Grand Theft Auto: Vice City Stories":"Grand Theft Auto: Liberty City Stories";
    services.frontendSound=[](uint16_t event) {
        if(gPlayTestMissionVm.vcs)storylandPlayMenuSound(event);
        else storylandLcsMenuSound(event);
    };
    if(services.vcsVisualGlow) {
        services.retailSettings.inputEnabled=storylandLcsInputReady()&&!gStorylandCoopPanelOpen;
        services.retailSettings.sections=storylandWindowsSettingsSections();
        services.retailSettings.authoredFrontend=&gStorylandRetailFrontend;
        services.retailSettings.value=storylandRetailFrontendValue;
        services.retailSettings.action=storylandRetailFrontendAction;
        services.retailSettings.status=[]() {return gStorylandDisplaySettingsError;};
    }
    services.canSave=storylandCanSaveGame();
    services.saveRestriction="Save in free roam, on foot, outside missions and without a wanted level.";
    services.newGame=[](std::string& error) {
        if(!gPlayTestActive&&!gStorylandFrontendBootPending) {
            error="Open the game files, then choose Play > Game.";
            return false;
        }
        if(!storylandQueueGameStart(0)) {
            error=gPlayTestStatus;
            return false;
        }
        error.clear();
        return true;
    };
    services.resume=[]() {
        storylandResumeFromPauseMenu();
    };
    if(gPlayTestActive&&gPlayTestMissionVm.vcs) {
        services.setMapActive=[](bool active) {gPlayTestRuntime.pauseMap=active;};
        services.updateMap=[]() {
            storylandGameMenuUpdateMap(gPlayTestRuntime.pauseMapZoom,gPlayTestRuntime.pauseMapPanX,
                gPlayTestRuntime.pauseMapPanY,gPlayTestRuntime.mapCollectibleLayer,gPlayTestRuntime.pauseMapWaypoint,
                gPlayTestHudAssets.radarWorldMinimum,
                gPlayTestHudAssets.radarTileSize*gPlayTestHudAssets.radarGrid,
                gPlayTestMissionEnvironment.invertedMap);
        };
    }
    services.returnToMain=[]() {
        PostMessageW(gMainWindow,WM_COMMAND,ID_VIEW_PLAY_TEST,2);
    };
    services.exitGame=[]() {PostMessageW(gMainWindow,WM_COMMAND,ID_VIEW_PLAY_TEST,3);};
    services.gallery=[]() {storylandOpenGallery();};
    services.debug=[]() {
        if(gStorylandFrontend) {
            PostMessageW(gMainWindow,WM_COMMAND,ID_VIEW_PLAY_TEST,3);
            gStorylandGameMenu.close();return;
        }
        storylandSetPlayTestPanelsHidden(false);
        gPlayTestDebugMenuOpen=true;gPlayTestRuntime.pauseMenu=false;
        gStorylandGameMenu.close();
    };
    services.slotExists=[](int slot) {return storylandRetailFrontendSlotExists(slot);};
    services.slotLabel=[](int) {return std::string("Saved game");};
    services.loadGame=[](int slot,std::string& error) {
        if(gStorylandFrontendBootPending||gStorylandFrontend) {
            if(slot<1||slot>8||!storylandQueueGameStart(slot)) {
                error=slot<1||slot>8?"Select a saved game.":gPlayTestStatus;
                return false;
            }
            error.clear();
            return true;
        }
        const bool loaded=storylandGameSaveSlot(slot,true);
        error=loaded?std::string{}:gStorylandSaveStatus;
        return loaded;
    };
    services.saveGame=[](int slot,std::string& error) {
        const bool saved=storylandGameSaveSlot(slot,false);
        error=saved?std::string{}:gStorylandSaveStatus;return saved;
    };
    services.deleteGame=[](int slot,std::string& error) {
        if(slot<1||slot>8) {
            error="Select a save slot from one to eight.";
            return false;
        }
        bool removed=false;
        for(const auto& path:{storylandSaveSlotPath(slot),storylandPreviousSaveSlotPath(slot),
            storylandLegacySaveSlotPath(slot)}) {
            std::error_code fileError;
            const bool exists=std::filesystem::exists(path,fileError);
            if(!fileError&&!exists)continue;
            if(!fileError&&!std::filesystem::is_regular_file(path,fileError)) {
                error="The selected saved game is not a file.";
                return false;
            }
            if(fileError) {
                error="Cannot inspect the saved game: "+fileError.message();
                return false;
            }
            if(std::filesystem::remove(path,fileError))removed=true;
            if(fileError) {
                error="Cannot delete the saved game: "+fileError.message();
                return false;
            }
        }
        error=removed?std::string{}:"The selected save slot is already empty.";
        return removed;
    };
    services.finishSaveMenu=[]() {
        gPlayTestMissionEnvironment.saveMenuRequested=false;
        gPlayTestMissionEnvironment.saveGameFinished=true;
    };
    if(!services.vcsVisualGlow)services.drawSettings=[]() {
        bool changed=false,graphicsChanged=false;
        if(ImGui::CollapsingHeader("Controller settings",ImGuiTreeNodeFlags_DefaultOpen)) {
            changed|=ImGui::Checkbox("Invert look",&gStorylandInvertLook);
            bool vibration=gStorylandController.vibrationEnabled;
            if(ImGui::Checkbox("Vibration",&vibration)) {
                gStorylandController.setVibration(vibration);changed=true;
            }
        }
        if(ImGui::CollapsingHeader("Audio settings",ImGuiTreeNodeFlags_DefaultOpen)) {
            int audioMode=int(StorylandAudioMixer::currentAudioMode());
            if(ImGui::Combo("Audio style",&audioMode,"PC (Enhanced)\0PS2\0PSP\0"))
                storylandSelectAudioMode(storylandAudioModeFromInt(audioMode));
            changed|=ImGui::SliderFloat("Music volume",&gStorylandMusicVolume,0,1,"%.2f");
            changed|=ImGui::SliderFloat("Sound volume",&gStorylandSfxVolume,0,1,"%.2f");
        }
        if(ImGui::CollapsingHeader("Display settings",ImGuiTreeNodeFlags_DefaultOpen)) {
            int aspect=int(gStorylandDisplaySettings.aspectRatio);
            if(ImGui::Combo("Aspect ratio",&aspect,StorylandAspectRatioNames,5)) {
                gStorylandDisplaySettings.aspectRatio=StorylandAspectRatio(aspect);
                graphicsChanged=true;
            }
            changed|=ImGui::Checkbox("HUD",&gPlayTestRuntime.hud);
            changed|=ImGui::Checkbox("Subtitles",&gPlayTestMissionEnvironment.missionAudioSubtitleEnabled);
            int radar=gPlayTestMissionEnvironment.radarDisplayMode;
            if(ImGui::Combo("Minimap",&radar,"Map and markers\0Markers only\0Off\0")) {
                gPlayTestMissionEnvironment.radarDisplayMode=radar;changed=true;
            }
            graphicsChanged|=ImGui::Checkbox("Trails",&gStorylandDisplaySettings.trails);
            if(ImGui::Checkbox("Mission Routes",&gStorylandDisplaySettings.missionRoutes)) {
                gPlayTestRuntime.missionRoutesEnabled=gStorylandDisplaySettings.missionRoutes;
                graphicsChanged=true;
            }
        }
        if(ImGui::CollapsingHeader("Advanced")) {
            drawStorylandShaderSelection();
            graphicsChanged|=drawStorylandAdvancedGraphicsOptions();
            graphicsChanged|=ImGui::Checkbox("Disable frame limiter",&gStorylandDisplaySettings.disableFrameLimiter);
        }
        if(graphicsChanged)gStorylandDisplaySettings.save(storylandUserFilesDirectory(gPlayTestMissionVm.vcs),
            gStorylandDisplaySettingsError);
        if(changed)storylandRetailFrontendPreferences(true);
        if(!gStorylandDisplaySettingsError.empty())ImGui::TextWrapped("%s",gStorylandDisplaySettingsError.c_str());
    };
    return services;
}

static void storylandDrawHostGameMenu() {
    if(gPlayTestActive&&gPlayTestMissionEnvironment.saveMenuRequested)gPlayTestRuntime.pauseMenu=true;
    if((!gPlayTestActive&&!gStorylandFrontendBootPending)||
        !gPlayTestRuntime.pauseMenu||gPlayTestOpeningMovies.active()) {
        gStorylandGameMenu.close();
        return;
    }
    if(gPlayTestMissionEnvironment.saveMenuRequested) {
        gPlayTestMissionEnvironment.saveMenuRequested=false;
        gStorylandGameMenu.showSave(true);
    } else if(!gStorylandGameMenu.open()) {
        if (!storylandPspFrontendActive()) storylandRetailFrontendPreferences(false);
        if(gStorylandFrontend||(gStorylandFrontendBootPending&&!gPlayTestActive))gStorylandGameMenu.showMain();
        else gStorylandGameMenu.showPause();
    }
    ImGui::BeginDisabled(!storylandLcsInputReady());
    gStorylandGameMenu.draw(storylandWindowsMenuServices());
    ImGui::EndDisabled();
}
