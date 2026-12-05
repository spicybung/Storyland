#include "src/storyland/storyland_stats_menu.h"
#include "src/storyland/storyland_halloween_appearance.h"
#include "src/storyland/storyland_gps_overlay.h"
#include "src/storyland/storyland_mission_gps.h"
#include "src/re/reLCS2/core/Frontend.h"

// Liberty City Stories uses native FONT1/FONT2/FONT3 atlases in GAME.DTZ.
// Its PS2 release does not supply VCS-style FRONTEND/DEFAULT/*.psp pages.
static StorylandLcsFrontendNavigation gStorylandLcsFrontend;
static std::array<bool, 11> gStorylandLcsHeld{};
static std::array<ULONGLONG, 11> gStorylandLcsRepeat{};
static ULONGLONG gStorylandLcsLastNativeKey=0;

static bool storylandLcsInputReady() {
    if(gStorylandGameStartQueued||gPlayTestLoading)return false;
    if(!gStorylandLcsWaitForInputRelease)return true;
    if(GetTickCount64()<gStorylandLcsInputEnabledAt)return false;
    // Wait for BOTH the keyboard and the controller to release the sting-skip
    // button. A long keypress must not queue an implicit New Game request.
    const std::array<int,9> keys={
        VK_RETURN,VK_SPACE,VK_ESCAPE,VK_BACK,VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_PRIOR
    };
    for(int key:keys)if((GetAsyncKeyState(key)&0x8000)!=0)return false;
    if((GetAsyncKeyState(VK_NEXT)&0x8000)!=0)return false;
    if(gStorylandController.state.down(12)||gStorylandController.state.down(16)||
        gStorylandController.state.down(17))return false;
    gStorylandLcsWaitForInputRelease=false;
    gStorylandLcsHeld.fill(false);
    gStorylandLcsRepeat.fill(0);
    gStorylandLcsLastNativeKey=GetTickCount64();
    return false;
}

static std::filesystem::path storylandLcsRetailSoundBankPath() {
    // Prefer the actual game's AUDIO bank. The original retail bank is also
    // included in the installed assets/ directory for separately supplied DTZs.
    for (const auto& asset : gPlayTestRetailAssets.files) {
        if (asset.group != "Audio") continue;
        auto filename=std::filesystem::path(asset.path).filename().wstring();
        std::transform(filename.begin(),filename.end(),filename.begin(),
            [](wchar_t character){return wchar_t(std::towlower(character));});
        if (filename != L"sfx3_ps.sdt") continue;
        std::error_code error;
        if (std::filesystem::is_regular_file(asset.path,error))
            return std::filesystem::path(asset.path);
    }

    auto folder=std::filesystem::path(executableDirectory());
    for(unsigned level=0;level<8&&!folder.empty();++level) {
        const auto bank=folder/L"assets"/L"lcs_frontend"/L"SFX3_PS.SDT";
        std::error_code error;
        if (std::filesystem::is_regular_file(bank,error)) {
            auto raw=bank;
            raw.replace_extension(L".RAW");
            if(std::filesystem::is_regular_file(raw,error))return bank;
        }
        const auto parent=folder.parent_path();
        if(parent==folder)break;
        folder=parent;
    }
    return {};
}

static void storylandLcsMenuSound(uint16_t event) {
    if(!gPlayTestRuntime.sounds || gStorylandSfxVolume<=0.0f)return;
    if(gPlayTestActive&&!gPlayTestMissionEnvironment.frontendAudioEnabled)return;
    // Original LCS PS2 SET0/SFX3_PS.SDT bank: 0=FE_BACK,
    // 3=FE_HIGHLIGHT, 7=FE_SELECT. No generated WAV substitutes.
    const size_t sample=event==196?0u:event==198?7u:3u;
    const auto bank=storylandLcsRetailSoundBankPath();
    if(bank.empty()) {
        gPlayTestSoundStatus="Original LCS menu audio SET0/SFX3_PS.SDT/RAW is missing.";
        return;
    }
    auto ticket=gPlayTestGameAudio.submit(bank.wstring(),sample,true,
        gStorylandSfxVolume,true,false,true,StorylandFrontendAmbience::Menu);
    if(ticket&&ticket->failed)gPlayTestSoundStatus=ticket->diagnostic;
}

static std::string storylandLcsMenuText(const char* key, const char* fallback) {
    std::u16string units;
    if (gPlayTestMissionGxt.lookup(key, "", units) && !units.empty()) {
        std::wstring wide;
        wide.reserve(units.size());
        for (char16_t unit : units) wide.push_back(wchar_t(unit));
        return narrow(wide);
    }
    return fallback;
}

static const char* storylandLcsMenuTabKey(StorylandLcsFrontendTab tab) {
    switch (tab) {
    case StorylandLcsFrontendTab::Map: return "FEH_MAP";
    case StorylandLcsFrontendTab::Brief: return "FEH_BRI";
    case StorylandLcsFrontendTab::Game: return "FEH_LOA";
    case StorylandLcsFrontendTab::Stats: return "FEH_STA";
    case StorylandLcsFrontendTab::Controls: return "FEH_CON";
    case StorylandLcsFrontendTab::Audio: return "FEH_AUD";
    case StorylandLcsFrontendTab::Display: return "FEH_DIS";
    }
    return "FEH_LOA";
}

static const char* storylandLcsMenuTabName(StorylandLcsFrontendTab tab) {
    switch (tab) {
    case StorylandLcsFrontendTab::Map: return "Map";
    case StorylandLcsFrontendTab::Brief: return "Brief";
    case StorylandLcsFrontendTab::Game: return "Game";
    case StorylandLcsFrontendTab::Stats: return "Stats";
    case StorylandLcsFrontendTab::Controls: return "Controls";
    case StorylandLcsFrontendTab::Audio: return "Audio";
    case StorylandLcsFrontendTab::Display: return "Display";
    }
    return "Game";
}

static int storylandLcsMenuItemCount() {
    const auto& menu = gStorylandLcsFrontend;
    if (menu.page == StorylandLcsFrontendPage::LoadSlots ||
        menu.page == StorylandLcsFrontendPage::SaveSlots ||
        menu.page == StorylandLcsFrontendPage::DeleteSlots) return 8;
    if (menu.page == StorylandLcsFrontendPage::ConfirmLoad ||
        menu.page == StorylandLcsFrontendPage::ConfirmSave ||
        menu.page == StorylandLcsFrontendPage::ConfirmDelete ||
        menu.page == StorylandLcsFrontendPage::ConfirmNew) return 2;
    if (menu.page == StorylandLcsFrontendPage::Language) return int(storylandLcsPspLanguages.size());
    if (menu.page == StorylandLcsFrontendPage::Notice) return 1;
    switch (menu.tab) {
    case StorylandLcsFrontendTab::Game: {
        const auto* screen=storylandLcsRetailFindScreen("FEH_LOA");
        return (screen?int(screen->count):3)+(menu.gameplay?2:0)+(gDtzArchive.isPsp()?1:0);
    }
    case StorylandLcsFrontendTab::Audio: return 3;
    case StorylandLcsFrontendTab::Display: return gDtzArchive.isPsp()?6:7;
    case StorylandLcsFrontendTab::Controls: return 4;
    case StorylandLcsFrontendTab::Stats:
        return std::max(1, int(storylandStatsMenuRows(gPlayTestMissionEnvironment, false).size()));
    case StorylandLcsFrontendTab::Brief:
        return std::max(1, int(gPlayTestMissionEnvironment.lcsPreviousBriefs.size()));
    default: return 1;
    }
}

static void storylandLcsMenuAdjust(int direction) {
    auto& menu=gStorylandLcsFrontend;
    if(menu.page!=StorylandLcsFrontendPage::Main)return;
    const int selected=menu.selected();
    if(menu.tab==StorylandLcsFrontendTab::Audio) {
        if(selected==0)gStorylandMusicVolume=std::clamp(
            gStorylandMusicVolume+direction*.05f,0.0f,1.0f);
        else if(selected==1)gStorylandSfxVolume=std::clamp(
            gStorylandSfxVolume+direction*.05f,0.0f,1.0f);
        else if(selected==2&&!gPlayTestRadioStations.empty()) {
            const int count=int(gPlayTestRadioStations.size());
            gPlayTestRadioStation=size_t((int(gPlayTestRadioStation)+direction+count)%count);
            if(gPlayTestActive)startStorylandPlayTestRadio();
        }
        storylandRetailFrontendPreferences(true);
        return;
    }
    if(menu.tab==StorylandLcsFrontendTab::Display) {
        if(selected==1)gPlayTestMissionEnvironment.missionAudioSubtitleEnabled=direction>0;
        else if(selected==2)gStorylandDisplaySettings.aspectRatio=
            StorylandAspectRatio(direction>0?2:1);
        else if(selected==3)gPlayTestMissionEnvironment.radarDisplayMode=
            std::clamp(gPlayTestMissionEnvironment.radarDisplayMode+direction,0,2);
        else if(selected==4)gPlayTestRuntime.hud=direction>0;
        else if(selected==(gDtzArchive.isPsp()?5:6)) {
            gStorylandDisplaySettings.missionRoutes=direction>0;
            gPlayTestRuntime.missionRoutesEnabled=gStorylandDisplaySettings.missionRoutes;
        }
        gStorylandDisplaySettings.save(storylandUserFilesDirectory(false),gStorylandDisplaySettingsError);
        storylandRetailFrontendPreferences(true);
        return;
    }
    if(menu.tab==StorylandLcsFrontendTab::Controls) {
        if(selected==2)gStorylandInvertLook=direction>0;
        else if(selected==3)gStorylandController.setVibration(direction>0);
        storylandRetailFrontendPreferences(true);
    }
}

static void storylandLcsMenuBack();

static void storylandLcsMenuAccept() {
    auto& menu = gStorylandLcsFrontend;
    const int selected = menu.selected();
    const auto page = menu.page;
    if(page==StorylandLcsFrontendPage::Language) {
        if(storylandSelectWindowsLcsPspLanguage(selected,true,menu.notice))menu.back();
        return;
    }
    if (page == StorylandLcsFrontendPage::Notice) {
        menu.back();
        return;
    }
    if (page == StorylandLcsFrontendPage::ConfirmNew ||
        page == StorylandLcsFrontendPage::ConfirmLoad ||
        page == StorylandLcsFrontendPage::ConfirmSave ||
        page == StorylandLcsFrontendPage::ConfirmDelete) {
        if (selected == 0) { storylandLcsMenuBack(); return; }
        if (page == StorylandLcsFrontendPage::ConfirmNew) {
            if(!storylandQueueGameStart(0))menu.notice=gPlayTestStatus;
            return;
        }
        if (page == StorylandLcsFrontendPage::ConfirmLoad) {
            if (menu.gameplay && !gStorylandFrontendBootPending && !gStorylandFrontend) {
                if (!storylandGameSaveSlot(menu.selectedSlot, true)) menu.notice = gStorylandSaveStatus;
                else storylandResumeFromPauseMenu();
            } else {
                if(!storylandQueueGameStart(menu.selectedSlot))menu.notice=gPlayTestStatus;
            }
            return;
        }
        if (page == StorylandLcsFrontendPage::ConfirmSave) {
            if (storylandCanSaveGame() && storylandGameSaveSlot(menu.selectedSlot, false)) {
                menu.notice = gStorylandSaveStatus;
                gPlayTestMissionEnvironment.saveGameFinished = true;
            } else menu.notice = gStorylandSaveStatus.empty() ?
                "Saving is not available here." : gStorylandSaveStatus;
            menu.show(StorylandLcsFrontendPage::Notice);
            return;
        }
        std::error_code error;
        const auto remove = [&](const std::filesystem::path& path) {
            if (path.empty() || error) return;
            std::filesystem::remove(path, error);
        };
        remove(storylandSaveSlotPath(menu.selectedSlot));
        remove(storylandPreviousSaveSlotPath(menu.selectedSlot));
        remove(storylandLegacySaveSlotPath(menu.selectedSlot));
        const std::string result = error ? "Failed to delete the selected save." :
            "Selected save deleted.";
        menu.show(StorylandLcsFrontendPage::Notice);
        menu.notice = result;
        return;
    }
    if (page == StorylandLcsFrontendPage::LoadSlots ||
        page == StorylandLcsFrontendPage::SaveSlots ||
        page == StorylandLcsFrontendPage::DeleteSlots) {
        menu.selectedSlot = selected + 1;
        const bool exists = storylandRetailFrontendSlotExists(menu.selectedSlot);
        if (page != StorylandLcsFrontendPage::SaveSlots && !exists) {
            menu.notice = "This save slot is empty.";
            return;
        }
        if (page == StorylandLcsFrontendPage::SaveSlots && !storylandCanSaveGame()) {
            menu.notice = "Saving is unavailable during a mission or restricted player state.";
            return;
        }
        if (page == StorylandLcsFrontendPage::LoadSlots)
            menu.show(StorylandLcsFrontendPage::ConfirmLoad);
        else if (page == StorylandLcsFrontendPage::DeleteSlots)
            menu.show(StorylandLcsFrontendPage::ConfirmDelete);
        else if (exists)
            menu.show(StorylandLcsFrontendPage::ConfirmSave);
        else {
            if (storylandGameSaveSlot(menu.selectedSlot, false)) {
                menu.show(StorylandLcsFrontendPage::Notice);
                menu.notice = gStorylandSaveStatus;
                gPlayTestMissionEnvironment.saveGameFinished = true;
            } else menu.notice = gStorylandSaveStatus;
        }
        return;
    }
    if (menu.tab == StorylandLcsFrontendTab::Game) {
        if(gDtzArchive.isPsp()&&selected==(menu.gameplay?5:3)) {
            int current=0;
            const auto file=std::filesystem::path(gPlayTestMissionGxt.sourcePath()).filename().string();
            for(size_t i=0;i<storylandLcsPspLanguages.size();++i)
                if(_stricmp(file.c_str(),storylandLcsPspLanguages[i].filename)==0)current=int(i);
            menu.show(StorylandLcsFrontendPage::Language,current);
        } else if (selected == 0) menu.show(StorylandLcsFrontendPage::LoadSlots);
        else if (selected == 1) {
            if (storylandShouldConfirmNewGame(menu.gameplay,
                storylandHasAnyGameSave(storylandRetailFrontendSlotExists)))
                menu.show(StorylandLcsFrontendPage::ConfirmNew);
            else if(!storylandQueueGameStart(0))menu.notice=gPlayTestStatus;
        } else if (selected == 2) menu.show(StorylandLcsFrontendPage::DeleteSlots);
        else if (selected == 3 && menu.gameplay) {
            if (storylandCanSaveGame()) menu.show(StorylandLcsFrontendPage::SaveSlots);
            else menu.notice = "Saving is unavailable in the current player state.";
        } else if (selected == 4 && menu.gameplay) {
            storylandResumeFromPauseMenu();
        }
    } else if (menu.tab == StorylandLcsFrontendTab::Audio ||
        menu.tab == StorylandLcsFrontendTab::Display ||
        menu.tab == StorylandLcsFrontendTab::Controls) {
        if (menu.tab == StorylandLcsFrontendTab::Controls && selected < 2)
            gStorylandRemapOpen = true;
        else storylandLcsMenuAdjust(1);
    }
}

static void storylandLcsMenuBack() {
    auto& menu = gStorylandLcsFrontend;
    if (menu.page != StorylandLcsFrontendPage::Main) {
        const auto current = menu.page;
        if (current == StorylandLcsFrontendPage::ConfirmLoad) {
            menu.show(StorylandLcsFrontendPage::LoadSlots, menu.selectedSlot - 1);
        } else if (current == StorylandLcsFrontendPage::ConfirmSave) {
            menu.show(StorylandLcsFrontendPage::SaveSlots, menu.selectedSlot - 1);
        } else if (current == StorylandLcsFrontendPage::ConfirmDelete) {
            menu.show(StorylandLcsFrontendPage::DeleteSlots, menu.selectedSlot - 1);
        } else {
            if (current == StorylandLcsFrontendPage::SaveSlots && menu.scriptSave) {
                gPlayTestMissionEnvironment.saveGameFinished = true;
                menu.scriptSave = false;
            }
            menu.back();
        }
        return;
    }
    if (menu.gameplay) {
        storylandResumeFromPauseMenu();
    } else if (menu.tab != StorylandLcsFrontendTab::Game) {
        menu.tab = StorylandLcsFrontendTab::Game;
    }
}

static void storylandLcsMenuInput(int action) {
    if(gStorylandGameStartQueued||gPlayTestLoading)return;
    auto& menu = gStorylandLcsFrontend;
    const int originalTab = menu.tabIndex();
    const int originalSelection = menu.selected();
    const auto originalPage = menu.page;
    if (action == 0 || action == 1) {
        menu.move(action == 0 ? -1 : 1, storylandLcsMenuItemCount());
        if (menu.selected() != originalSelection) storylandLcsMenuSound(197);
    } else if (action == 2 || action == 3) {
        if (menu.page == StorylandLcsFrontendPage::Main &&
            (menu.tab == StorylandLcsFrontendTab::Audio ||
             menu.tab == StorylandLcsFrontendTab::Display ||
             menu.tab == StorylandLcsFrontendTab::Controls)) {
            storylandLcsMenuAdjust(action == 2 ? -1 : 1);
            storylandLcsMenuSound(197);
        } else {
            menu.changeTab(action == 2 ? -1 : 1);
            if (menu.tabIndex() != originalTab) storylandLcsMenuSound(197);
        }
    } else if (action == 4) {
        storylandLcsMenuSound(198);
        storylandLcsMenuAccept();
    } else if (action == 5) {
        storylandLcsMenuSound(196);
        storylandLcsMenuBack();
    } else if (action == 6 || action == 7) {
        menu.changeTab(action == 6 ? -1 : 1);
        if (menu.tabIndex() != originalTab) storylandLcsMenuSound(197);
    }
    if (menu.page != originalPage) menu.subpageSelection = 0;
}

// Win32 sends the active menu its keyboard input before child controls and
// ImGui can consume it. Asynchronous keyboard sampling remains a fallback
// when focus is on another child HWND; both paths share the same selection.
static bool storylandLcsHandleNativeKey(HWND hwnd,UINT message,WPARAM key,LPARAM metadata) {
    if(message!=WM_KEYDOWN || gStorylandRemapOpen || gPlayTestLoading ||
        gPlayTestOpeningMovies.active() || gPlayTestMissionVm.vcs ||
        !(gStorylandFrontendBootPending || gPlayTestActive) ||
        !gPlayTestRuntime.pauseMenu) return false;
    if(gDearImGuiReady&&(ImGui::GetIO().WantTextInput||
        ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)))return false;
    int action=-1;
    switch(key) {
    case VK_UP:action=0;break;
    case VK_DOWN:action=1;break;
    case VK_LEFT:action=2;break;
    case VK_RIGHT:action=3;break;
    case VK_RETURN:action=4;break;
    case VK_ESCAPE:case VK_BACK:action=5;break;
    case VK_PRIOR:case 'Q':action=6;break;
    case VK_NEXT:case 'E':action=7;break;
    default:return false;
    }
    if(!storylandLcsInputReady())return true;
    if(!(metadata & (1LL<<30)) || action<=3) {
        storylandLcsMenuInput(action);
        if(gPreview)InvalidateRect(gPreview,nullptr,FALSE);
    }
    gStorylandLcsLastNativeKey=GetTickCount64();
    return true;
}

static void storylandLcsPollKeyboard() {
    if(!storylandLcsInputReady())return;
    if (!gMainWindow || !IsWindow(gMainWindow)) return;
    const HWND foreground = GetForegroundWindow();
    const bool foregroundActive = foreground == gMainWindow ||
        (foreground && GetAncestor(foreground, GA_ROOT) == gMainWindow);
    if (!foregroundActive) {
        gStorylandLcsHeld.fill(false);
        gStorylandLcsRepeat.fill(0);
        return;
    }
    const std::array<int, 11> keys = {
        VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN,
        VK_ESCAPE, VK_PRIOR, VK_NEXT, 'Q', 'E', VK_BACK
    };
    const std::array<int, 11> actions = {0,1,2,3,4,5,6,7,6,7,5};
    const ULONGLONG now = GetTickCount64();
    // If the focused HWND delivers WM_KEYDOWN normally, do not fire a second
    // selection event when this frame subsequently polls GetAsyncKeyState.
    const bool nativeKeysActive = now >= gStorylandLcsLastNativeKey &&
        now - gStorylandLcsLastNativeKey < 400ull;
    for (size_t index = 0; index < keys.size(); ++index) {
        const bool down = (GetAsyncKeyState(keys[index]) & 0x8000) != 0;
        if (!down || nativeKeysActive) {
            gStorylandLcsHeld[index] = false;
            gStorylandLcsRepeat[index] = 0;
            continue;
        }
        const bool first = !gStorylandLcsHeld[index];
        const bool repeat = index < 4 && now >= gStorylandLcsRepeat[index];
        gStorylandLcsHeld[index] = true;
        if (!first && !repeat) continue;
        gStorylandLcsRepeat[index] = now + (first ? 270ull : 105ull);
        storylandLcsMenuInput(actions[index]);
        if(gPreview)InvalidateRect(gPreview,nullptr,FALSE);
        if(gStorylandGameStartQueued||!gPlayTestRuntime.pauseMenu||actions[index]>=4)return;
    }
    if (!ImGui::GetIO().WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp)) storylandLcsMenuInput(0);
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown)) storylandLcsMenuInput(1);
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft)) storylandLcsMenuInput(2);
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight)) storylandLcsMenuInput(3);
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown,false)) {
            storylandLcsMenuInput(4);
            return;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false)) {
            storylandLcsMenuInput(5);
            return;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1)) storylandLcsMenuInput(6);
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1)) storylandLcsMenuInput(7);
    }
}

static bool storylandDrawLcsFrontend(float gameTop) {
    const bool active=(gStorylandFrontendBootPending||gPlayTestActive)&&
        (gPlayTestRuntime.pauseMenu||gStorylandFrontend)&&
        !gPlayTestOpeningMovies.active()&&!gPlayTestMissionVm.vcs;
    if (!active) {
        gStorylandLcsFrontend.close();
        gStorylandLcsHeld.fill(false);
        gStorylandLcsRepeat.fill(0);
        return false;
    }
    gStorylandGameMenu.close();
    gStorylandRetailMainOverlay=false;
    const bool gameplay = gPlayTestActive && !gStorylandFrontend;
    gStorylandLcsFrontend.open(gameplay);
    if (gPlayTestMissionEnvironment.saveMenuRequested) {
        gPlayTestMissionEnvironment.saveMenuRequested = false;
        gStorylandLcsFrontend.show(StorylandLcsFrontendPage::SaveSlots);
        gStorylandLcsFrontend.scriptSave = true;
    }
    storylandLcsPollKeyboard();
    if(!gPlayTestRuntime.pauseMenu&&!gStorylandFrontend)return false;

    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    if (screen.x <= 1.0f || screen.y <= gameTop) return true;
    auto* draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(ImVec2(0, gameTop), screen, IM_COL32_BLACK);
    const float scale = std::max(.01f, std::min(screen.x / 480.0f,
        (screen.y - gameTop) / 272.0f));
    const float x = (screen.x - 480.0f * scale) * .5f;
    const float y = gameTop + (screen.y - gameTop - 272.0f * scale) * .5f;
    const ImVec2 first(x,y), last(x+480.0f*scale,y+272.0f*scale);
    draw->PushClipRect(first,last,true);

    if(!storylandDrawRetailFrontendBackground(draw,&gPlayTestHudAssets,first,last))
        gPlayTestStatus="The LCS menu background is missing from the game files.";
    const auto text=[&](const std::string& label,float px,float py,float height,
        ImU32 color,const char* font,bool centered=false) {
        if(label.empty())return;
        font=storylandRetailFrontendFont(&gPlayTestHudAssets,font);
        storylandDrawPlayTestText(draw,&gPlayTestHudAssets,
            ImVec2(x+px*scale,y+py*scale),color,label.c_str(),
            height*scale,460*scale,font,centered);
    };
    const auto& menu = gStorylandLcsFrontend;
    static constexpr std::array<const char*,7> names={"Map","Brief","Game","Stats","Controls","Audio","Display"};
    float tabLeft = 8;
    for (int index=0;index<7;++index) {
        const auto tab=StorylandLcsFrontendTab(index);
        const bool selected=tab==menu.tab;
        const float width=index==4?73.0f:64.0f;
        const std::string caption=storylandLcsMenuText(storylandLcsMenuTabKey(tab),names[size_t(index)]);
        text(caption,tabLeft+width*.5f,7,15,selected?IM_COL32(223,241,255,255):
            IM_COL32(150,168,191,255),"gametext",true);
        if (!gStorylandLcsWaitForInputRelease&&ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            ImGui::IsMouseHoveringRect(ImVec2(x+tabLeft*scale,y+2*scale),
                ImVec2(x+(tabLeft+width)*scale,y+29*scale)) &&
            menu.page==StorylandLcsFrontendPage::Main) {
            gStorylandLcsFrontend.tab=tab;
            storylandLcsMenuSound(197);
        }
        tabLeft+=width+2;
    }
    if(menu.page==StorylandLcsFrontendPage::Main)text(storylandLcsMenuText(storylandLcsMenuTabKey(menu.tab),
        storylandLcsMenuTabName(menu.tab)),21,50,30,IM_COL32(239,243,255,255),"fancytext");

    const auto toggleText=[&](bool enabled) {
        return storylandLcsMenuText(enabled?"FEM_ON":"FEM_OFF",enabled?"ON":"OFF");
    };
    std::vector<std::string> items;
    std::vector<StorylandStatsMenuRow> statsRows;
    switch(menu.page) {
    case StorylandLcsFrontendPage::Language:
        for(const auto& language:storylandLcsPspLanguages)
            items.push_back(storylandLcsMenuText(language.menuKey,language.filename));
        break;
    case StorylandLcsFrontendPage::LoadSlots:
    case StorylandLcsFrontendPage::SaveSlots:
    case StorylandLcsFrontendPage::DeleteSlots:
        for (int slot=1;slot<=8;++slot) {
            const bool exists=storylandRetailFrontendSlotExists(slot);
            if(gDtzArchive.isPsp()) {
                auto label=storylandLcsMenuText("FES_SLO","Save File")+" "+std::to_string(slot);
                if(!exists)label+=" - "+storylandLcsMenuText("FEM_NON","None");
                items.push_back(std::move(label));
            }else items.push_back(exists ? "Save File " + std::to_string(slot) :
                storylandLcsMenuText(("FEM_SL"+std::to_string(slot)).c_str(),
                    ("Save File "+std::to_string(slot)+" Not Present").c_str()));
        }
        break;
    case StorylandLcsFrontendPage::ConfirmNew:
    case StorylandLcsFrontendPage::ConfirmLoad:
    case StorylandLcsFrontendPage::ConfirmSave:
    case StorylandLcsFrontendPage::ConfirmDelete:
        items={storylandLcsMenuText("FEM_NO","NO"),storylandLcsMenuText("FEM_YES","YES")};
        break;
    case StorylandLcsFrontendPage::Notice:
        items={storylandLcsMenuText("FEM_OK","OK")};
        break;
    case StorylandLcsFrontendPage::Main:
        switch(menu.tab) {
        case StorylandLcsFrontendTab::Game:
            if(const auto* retail=storylandLcsRetailFindScreen("FEH_LOA"))
                for(size_t i=0;i<retail->count;++i) {
                    const char* key=gDtzArchive.isPsp()&&i==2?"FES_DGA":retail->rows[i].gxtKey;
                    items.push_back(storylandLcsMenuText(key,key));
                }
            if(menu.gameplay) {
                items.push_back(storylandLcsMenuText(gDtzArchive.isPsp()?"FESZ_SA":"FES_SAV","SAVE GAME"));
                items.push_back(storylandLcsMenuText("FEI_RES","RESUME"));
            }
            if(gDtzArchive.isPsp())items.push_back(storylandLcsMenuText("FEH_LAN","Language"));
            break;
        case StorylandLcsFrontendTab::Audio:
            if(const auto* retail=storylandLcsRetailFindScreen("FEH_AUD"))
                for(size_t i=0;i<retail->count;++i) {
                    std::string value=storylandLcsMenuText(retail->rows[i].gxtKey,retail->rows[i].gxtKey);
                    if(i==0)value+="  "+std::to_string(int(std::lround(gStorylandMusicVolume*100)))+"%";
                    if(i==1)value+="  "+std::to_string(int(std::lround(gStorylandSfxVolume*100)))+"%";
                    if(i==2)value+="  "+(gPlayTestRadioStation<gPlayTestRadioStations.size()? 
                        gPlayTestRadioStations[gPlayTestRadioStation].label:storylandLcsMenuText("FEA_NON","NONE"));
                    items.push_back(std::move(value));
                }
            break;
        case StorylandLcsFrontendTab::Display:
            if(const auto* retail=storylandLcsRetailFindScreen("FEH_DIS"))
                for(size_t i=0;i<retail->count;++i) {
                    if(gDtzArchive.isPsp()&&i==5)continue;
                    std::string value=storylandLcsMenuText(retail->rows[i].gxtKey,retail->rows[i].gxtKey);
                    if(i==1)value+=std::string("  ")+toggleText(gPlayTestMissionEnvironment.missionAudioSubtitleEnabled);
                    if(i==2)value+=std::string("  ")+toggleText(int(gStorylandDisplaySettings.aspectRatio)==2);
                    if(i==3)value+="  "+std::to_string(gPlayTestMissionEnvironment.radarDisplayMode);
                    if(i==4)value+=std::string("  ")+toggleText(gPlayTestRuntime.hud);
                    items.push_back(std::move(value));
                }
            items.push_back(std::string("Mission Routes  ")+
                toggleText(gStorylandDisplaySettings.missionRoutes));
            break;
        case StorylandLcsFrontendTab::Controls:
            if(const auto* retail=storylandLcsRetailFindScreen("FEH_CON"))
                for(size_t i=0;i<retail->count;++i) {
                    std::string value=storylandLcsMenuText(retail->rows[i].gxtKey,retail->rows[i].gxtKey);
                    if(i==2)value+=std::string("  ")+toggleText(gStorylandInvertLook);
                    if(i==3)value+=std::string("  ")+toggleText(gStorylandController.vibrationEnabled);
                    items.push_back(std::move(value));
                }
            break;
        case StorylandLcsFrontendTab::Map:items={""};break;
        case StorylandLcsFrontendTab::Brief: {
            const auto translate=[](const std::string& key,const std::string& table) {
                std::u16string units;
                if(!gPlayTestMissionGxt.lookup(key,table,units))return key;
                return narrow(std::wstring(units.begin(),units.end()));
            };
            for(const auto& entry:gPlayTestMissionEnvironment.lcsPreviousBriefs)
                items.push_back(storylandFormatLcsMessage(entry,translate));
            if(items.empty())items={storylandLcsMenuText("FEM_NON","None")};
            break;
        }
        case StorylandLcsFrontendTab::Stats: {
            statsRows=storylandStatsMenuRows(gPlayTestMissionEnvironment,false);
            for(const auto& row:statsRows)
                items.push_back(storylandLcsMenuText(row.labelKey,row.fallback));
            break;
        }
        }
    }
    if(menu.page!=StorylandLcsFrontendPage::Main) {
        const char* heading="GAME";
        if(menu.page==StorylandLcsFrontendPage::LoadSlots)heading="LOAD GAME";
        else if(menu.page==StorylandLcsFrontendPage::SaveSlots)heading="SAVE GAME";
        else if(menu.page==StorylandLcsFrontendPage::DeleteSlots)heading="DELETE GAME";
        else if(menu.page==StorylandLcsFrontendPage::ConfirmNew)heading="NEW GAME";
        else if(menu.page==StorylandLcsFrontendPage::ConfirmLoad)heading="LOAD GAME";
        else if(menu.page==StorylandLcsFrontendPage::ConfirmSave)heading="SAVE GAME";
        else if(menu.page==StorylandLcsFrontendPage::ConfirmDelete)heading="DELETE GAME";
        if(menu.page==StorylandLcsFrontendPage::Language)heading="LANGUAGE";
        const char* key=storylandLcsPspMenuKey(heading);
        if(menu.page==StorylandLcsFrontendPage::ConfirmNew)key="FES_NGA";
        text(gDtzArchive.isPsp()&&key?storylandLcsMenuText(key,heading):std::string(heading),
            21,50,30,IM_COL32(245,247,255,255),"fancytext");
    }
    if(menu.page==StorylandLcsFrontendPage::Main && menu.tab==StorylandLcsFrontendTab::Map) {
        const int tiles=gPlayTestHudAssets.radarGrid;
        if(tiles>0&&tiles<=16&&!gPlayTestHudAssets.radarTiles.empty()) {
            const bool gps = gameplay && gPlayTestRuntime.extendedAndSaFeatures &&
                gPlayTestHudAssets.radarTileSize > 0.0f;
            const float mapSide=190.0f*scale;
            const ImVec2 mapTop(x+147.0f*scale,y+44.0f*scale);
            const ImVec2 mapBottom(mapTop.x+mapSide,mapTop.y+mapSide);
            const float span=float(tiles)*gPlayTestHudAssets.radarTileSize;
            const float minimum=gPlayTestHudAssets.radarWorldMinimum;
            auto& waypoint=gPlayTestRuntime.pauseMapWaypoint;
            if(gps && storylandLcsInputReady() && !gStorylandCoopPanelOpen &&
                !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)) {
                const auto& input=ImGui::GetIO();
                storylandUpdatePauseMap(gPlayTestRuntime.pauseMapZoom,gPlayTestRuntime.pauseMapPanX,
                    gPlayTestRuntime.pauseMapPanY,span,0,0,0,input.MouseWheel,gPlayTestMissionEnvironment.invertedMap);
                const float horizontal=float(ImGui::IsKeyDown(ImGuiKey_D)||ImGui::IsKeyDown(ImGuiKey_GamepadRStickRight))-
                    float(ImGui::IsKeyDown(ImGuiKey_A)||ImGui::IsKeyDown(ImGuiKey_GamepadRStickLeft));
                const float vertical=float(ImGui::IsKeyDown(ImGuiKey_S)||ImGui::IsKeyDown(ImGuiKey_GamepadRStickDown))-
                    float(ImGui::IsKeyDown(ImGuiKey_W)||ImGui::IsKeyDown(ImGuiKey_GamepadRStickUp));
                storylandMovePauseMapCursor(waypoint,horizontal,vertical,input.DeltaTime);
                if(ImGui::IsKeyPressed(ImGuiKey_P)||ImGui::IsKeyPressed(ImGuiKey_GamepadFaceLeft))
                    storylandTogglePauseMapWaypoint(waypoint,minimum,span,gPlayTestRuntime.pauseMapZoom,
                        gPlayTestRuntime.pauseMapPanX,gPlayTestRuntime.pauseMapPanY,gPlayTestMissionEnvironment.invertedMap);
                if(ImGui::IsMouseClicked(ImGuiMouseButton_Left) && input.MousePos.x>=mapTop.x &&
                    input.MousePos.x<=mapBottom.x && input.MousePos.y>=mapTop.y && input.MousePos.y<=mapBottom.y) {
                    waypoint.cursorX=std::clamp((input.MousePos.x-mapTop.x)*2.0f/mapSide-1.0f,-1.0f,1.0f);
                    waypoint.cursorY=std::clamp((input.MousePos.y-mapTop.y)*2.0f/mapSide-1.0f,-1.0f,1.0f);
                    storylandTogglePauseMapWaypoint(waypoint,minimum,span,gPlayTestRuntime.pauseMapZoom,
                        gPlayTestRuntime.pauseMapPanX,gPlayTestRuntime.pauseMapPanY,gPlayTestMissionEnvironment.invertedMap);
                }
            }
            const float zoom=gps?std::clamp(gPlayTestRuntime.pauseMapZoom,1.0f,8.0f):1.0f;
            const bool inverted=gps&&gPlayTestMissionEnvironment.invertedMap;
            const float panX=gps?gPlayTestRuntime.pauseMapPanX:0.0f,panY=gps?gPlayTestRuntime.pauseMapPanY:0.0f;
            const auto project=[&](float worldX,float worldY) {
                const float horizontal=(worldX-minimum-span*.5f-panX)/span*mapSide*zoom*(inverted?-1.0f:1.0f);
                const float vertical=(worldY-minimum-span*.5f-panY)/span*mapSide*zoom;
                return ImVec2(mapTop.x+mapSide*.5f+horizontal,mapTop.y+mapSide*.5f-vertical);
            };
            draw->PushClipRect(mapTop,mapBottom,true);
            const float side=mapSide/tiles*zoom;
            for(const auto& entry:gPlayTestHudAssets.radarTiles) {
                const int tile=entry.first;
                if(tile<0||tile>=tiles*tiles)continue;
                const ImTextureID texture=storylandRetailSpriteTexture(&gPlayTestHudAssets,entry.second);
                if(!texture)continue;
                const int tx=tile%tiles,ty=tile/tiles;
                if(!gps) {
                    draw->AddImage(texture,ImVec2(mapTop.x+tx*side,mapTop.y+ty*side),
                        ImVec2(mapTop.x+(tx+1)*side,mapTop.y+(ty+1)*side));
                } else {
                    auto corner=project(minimum+tx*gPlayTestHudAssets.radarTileSize,
                        minimum+(tiles-ty)*gPlayTestHudAssets.radarTileSize);
                    if(inverted)corner.x-=side;
                    draw->AddImage(texture,corner,ImVec2(corner.x+side,corner.y+side),
                        inverted?ImVec2(1,0):ImVec2(0,0),inverted?ImVec2(0,1):ImVec2(1,1));
                }
            }
            if(gameplay&&!gPlayTestMissionEnvironment.lcsExtendedWorld.playerInStadium&&span>0) {
                const size_t count=std::min(gNativePedestrians.size(),gPlayTestRuntime.pedestrians.size());
                for(size_t index=0;index<count;++index) {
                    if(!storylandShowInfectedBlip(gPlayTestRuntime.pedestrians[index]))continue;
                    const auto& actor=gNativePedestrians[index].position;
                    const auto at=project(actor.x,actor.y);
                    if(at.x>=mapTop.x&&at.x<=mapBottom.x&&at.y>=mapTop.y&&at.y<=mapBottom.y)
                        draw->AddCircleFilled(at,std::clamp(mapSide*.006f,2.0f,4.0f),storylandInfectedBlipColor);
                }
            }
            const StorylandNativePoint gpsPlayer{gPlayerWorldX,gPlayerWorldY,gPlayerWorldZ};
            const auto gpsDestination=storylandResolveMissionGpsDestination(waypoint,
                &gPlayTestMissionEnvironment,gpsPlayer,gPlayTestRuntime.missionRoutesEnabled,false);
            const bool routeVisible=storylandGpsVehicleVisible(gPlayTestRuntime.occupiedVehicle,
                gPlayTestRuntime.vehicleAction,gPlayTestRuntime.transitionVehicle,
                gPlayTestRuntime.vehicleTransitionPrepared,gPlayTestRuntime.vehiclePhase.phase);
            if(gps) {
                gPlayTestRuntime.gpsRoute.update(gDtzArchive.nativeWorld().paths,
                    gpsPlayer,gpsDestination,true,
                    &gPlayTestMissionEnvironment.roadChanges);
                const auto& route=gPlayTestRuntime.gpsRoute.points();
                const float routeWidth=std::max(1.0f,1.5f*scale);
                for(size_t index=1;routeVisible && index<route.size();++index) {
                    const auto first=project(route[index-1].x,route[index-1].y);
                    const auto second=project(route[index].x,route[index].y);
                    if(!std::isfinite(first.x)||!std::isfinite(first.y)||
                       !std::isfinite(second.x)||!std::isfinite(second.y))continue;
                    draw->AddLine(first,second,storylandGpsOutlineColor(false),routeWidth+2.0f);
                    draw->AddLine(first,second,storylandGpsRouteColor(false),routeWidth);
                }
                if(waypoint.active) {
                    const auto position=project(waypoint.x,waypoint.y);
                    draw->AddCircleFilled(position,std::max(3.0f,4.0f*scale),IM_COL32(255,199,55,255),12);
                }
                const ImVec2 cursor(mapTop.x+(waypoint.cursorX+1.0f)*mapSide*.5f,
                    mapTop.y+(waypoint.cursorY+1.0f)*mapSide*.5f);
                const float arm=std::max(3.0f,4.0f*scale);
                draw->AddLine(ImVec2(cursor.x-arm,cursor.y),ImVec2(cursor.x+arm,cursor.y),IM_COL32_WHITE,scale);
                draw->AddLine(ImVec2(cursor.x,cursor.y-arm),ImVec2(cursor.x,cursor.y+arm),IM_COL32_WHITE,scale);
            }
            draw->PopClipRect();
            if(gps && gpsDestination.active && routeVisible && !gPlayTestRuntime.gpsRoute.status().empty())
                text(gPlayTestRuntime.gpsRoute.status(),240,220,12,IM_COL32(255,185,210,255),"gametext",true);
            if(gps)
                text("WASD Cursor   P Target   Wheel Zoom",10,239,10,IM_COL32(227,237,255,255),"gametext");
        } else {
            text(menu.gameplay?"LIBERTY CITY":"START A GAME TO VIEW THE MAP",240,145,20,
                IM_COL32(188,204,230,255),"gametext",true);
        }
    } else {
        float startY=menu.page==StorylandLcsFrontendPage::Main?93.0f:91.0f;
        float spacing=27.0f;
        float lineHeight=22.0f;
        if(items.size()>=6) {startY=83;spacing=19;lineHeight=17;}
        if(menu.page==StorylandLcsFrontendPage::ConfirmNew) {
            const auto question=storylandLcsMenuText("FESZ_QR","Start a new game?");
            text(question,240,70,15,IM_COL32(216,225,243,255),"gametext",true);
            startY=136;
        } else if(menu.page==StorylandLcsFrontendPage::ConfirmLoad ||
            menu.page==StorylandLcsFrontendPage::ConfirmSave ||
            menu.page==StorylandLcsFrontendPage::ConfirmDelete) {
            const char* key=menu.page==StorylandLcsFrontendPage::ConfirmLoad?"FESZ_QL":
                menu.page==StorylandLcsFrontendPage::ConfirmDelete?"FESZ_QD":"FESZ_QO";
            text(storylandLcsMenuText(key,"Proceed?"),240,70,15,
                IM_COL32(216,225,243,255),"gametext",true);
            startY=136;
        } else if(menu.page==StorylandLcsFrontendPage::Notice) {
            text(menu.notice,240,98,18,IM_COL32(212,232,255,255),"gametext",true);
            startY=148;
        }
        const int selected=menu.selected();
        const int firstItem=items.size()>7?std::clamp(selected-4,0,int(items.size())-7):0;
        const int shown=std::min<int>(7,int(items.size())-firstItem);
        for(int row=0;row<shown;++row) {
            const int index=firstItem+row;
            float centerY=startY+row*spacing;
            if(menu.page==StorylandLcsFrontendPage::Main&&!menu.gameplay) {
                const auto* retail=storylandLcsRetailFindScreen(storylandLcsMenuTabKey(menu.tab));
                if(retail&&size_t(index)<retail->count&&retail->rows[index].y>0&&
                   retail->rows[index].y<200)centerY=float(retail->rows[index].y)+23.0f;
            }
            const bool current=index==selected;
            const bool unavailable=(menu.page==StorylandLcsFrontendPage::LoadSlots ||
                menu.page==StorylandLcsFrontendPage::DeleteSlots) &&
                !storylandRetailFrontendSlotExists(index+1);
            const unsigned pulse=unsigned((GetTickCount64()/380u)%2u);
            const ImU32 color=unavailable?IM_COL32(112,123,143,255):
                current?(pulse?IM_COL32(255,255,255,255):IM_COL32(173,226,255,255)):
                    IM_COL32(141,155,177,255);
            const bool statsRow=menu.page==StorylandLcsFrontendPage::Main&&menu.tab==StorylandLcsFrontendTab::Stats;
            if(statsRow)draw->PushClipRect(ImVec2(x+130*scale,y+(centerY-2)*scale),
                ImVec2(x+354*scale,y+(centerY+lineHeight+2)*scale),true);
            text(items[size_t(index)],145,centerY,lineHeight,color,
                menu.page==StorylandLcsFrontendPage::Main&&
                menu.tab==StorylandLcsFrontendTab::Game?"fancytext":"gametext");
            if(statsRow) {
                draw->PopClipRect();
                if(size_t(index)<statsRows.size()) {
                    const auto& value=statsRows[size_t(index)].value;
                    const float valueWidth=storylandMeasurePlayTestText(&gPlayTestHudAssets,
                        value.c_str(),lineHeight*scale,100*scale,
                        storylandRetailFrontendFont(&gPlayTestHudAssets)).x;
                    text(value,462-valueWidth/scale,centerY,lineHeight,color,"gametext");
                }
            }
            if(!gStorylandLcsWaitForInputRelease&&ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                ImGui::IsMouseHoveringRect(
                    ImVec2(x+127*scale,y+(centerY-6)*scale),
                    ImVec2(x+475*scale,y+(centerY+spacing-1)*scale))) {
                gStorylandLcsFrontend.setSelected(index,storylandLcsMenuItemCount());
                if(index==selected)storylandLcsMenuInput(4);
                else storylandLcsMenuSound(197);
            }
        }
    }
    const auto& menuNotice=menu.notice.empty()?gStorylandGameStartError:menu.notice;
    if(!menuNotice.empty()&&menu.page!=StorylandLcsFrontendPage::Notice) {
        const char* font=storylandRetailFrontendFont(&gPlayTestHudAssets,"gametext");
        const float width=448*scale;
        float height=15*scale;
        auto bounds=storylandMeasurePlayTestText(&gPlayTestHudAssets,menuNotice.c_str(),height,width,font);
        if(bounds.y>52*scale) {
            height=std::max(10*scale,height*52*scale/bounds.y);
            bounds=storylandMeasurePlayTestText(&gPlayTestHudAssets,menuNotice.c_str(),height,width,font);
        }
        const float bottom=y+241*scale;
        draw->AddRectFilled(ImVec2(x+10*scale,bottom-bounds.y-2*scale),
            ImVec2(x+470*scale,bottom+2*scale),IM_COL32(12,17,25,230));
        storylandDrawPlayTestText(draw,&gPlayTestHudAssets,ImVec2(x+240*scale,bottom-bounds.y),
            IM_COL32(239,207,156,255),menuNotice.c_str(),height,width,font,true);
    }
    text(storylandLcsMenuText("FEI_SEL","Select"),360,248,14,
        IM_COL32(227,237,255,255),"gametext");
    text(storylandLcsMenuText("FEI_BAC","Back"),420,248,14,
        IM_COL32(227,237,255,255),"gametext");
    draw->PopClipRect();
    return true;
}
