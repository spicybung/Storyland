#pragma once

#include "imgui.h"
#include "src/graphics/storyland_new_game_policy.h"
#include "src/graphics/storyland_psp_frontend_draw.h"
#include "src/re/reLCS2/core/FrontendPspText.h"
#include "src/leeds/storyland_frontend_psp_savedata.h"
#include "src/leeds/storyland_frontend_main_actions.h"
#include "src/graphics/storyland_frontend_widgets.h"
#include "src/graphics/storyland_retail_settings_menu.h"
#include "src/graphics/storyland_retail_exit_menu.h"
#include "src/storyland/storyland_ui_glow.h"
#include "src/re/shared/frontend/PauseMap.h"
#include <algorithm>
#include <array>
#include <functional>
#include <cstring>
#include <cstdint>
#include <string>

struct StorylandMenuFooterLayout {
    std::array<float, 3> offsets{};
    float fontSize = 0.0f;
    float height = 0.0f;
};

inline StorylandMenuFooterLayout storylandMenuFooterLayout(float availableWidth, float fontSize,
        const std::array<float, 3>& textWidths) {
    constexpr float spacing = 8.0f;
    const float contentWidth = textWidths[0] + textWidths[1] + textWidths[2] + spacing * 2.0f;
    const float scale = contentWidth > 0.0f ? std::clamp(availableWidth / contentWidth, 0.0f, 1.0f) : 1.0f;
    StorylandMenuFooterLayout layout;
    const float gap = spacing * scale + std::max(0.0f, availableWidth - contentWidth) * 0.5f;
    layout.offsets[1] = textWidths[0] * scale + gap;
    layout.offsets[2] = (textWidths[0] + textWidths[1]) * scale + gap * 2.0f;
    layout.fontSize = fontSize * scale;
    layout.height = layout.fontSize;
    return layout;
}

inline void storylandGameMenuUpdateMap(float& zoom, float& panX, float& panY,
    int32_t& layer, StorylandPauseMapWaypoint& waypoint, float worldMinimum,
    float worldSpan, bool invertedMap) {
    const float horizontal=float(ImGui::IsKeyDown(ImGuiKey_RightArrow)||ImGui::IsKeyDown(ImGuiKey_GamepadDpadRight))-
        float(ImGui::IsKeyDown(ImGuiKey_LeftArrow)||ImGui::IsKeyDown(ImGuiKey_GamepadDpadLeft));
    const float vertical=float(ImGui::IsKeyDown(ImGuiKey_UpArrow)||ImGui::IsKeyDown(ImGuiKey_GamepadDpadUp))-
        float(ImGui::IsKeyDown(ImGuiKey_DownArrow)||ImGui::IsKeyDown(ImGuiKey_GamepadDpadDown));
    float zoomSteps=ImGui::GetIO().MouseWheel;
    if(ImGui::IsKeyPressed(ImGuiKey_Equal,true)||ImGui::IsKeyPressed(ImGuiKey_GamepadR1,true)) zoomSteps+=1.0f;
    if(ImGui::IsKeyPressed(ImGuiKey_Minus,true)||ImGui::IsKeyPressed(ImGuiKey_GamepadL1,true)) zoomSteps-=1.0f;
    storylandUpdatePauseMap(zoom,panX,panY,worldSpan,ImGui::GetIO().DeltaTime,
        horizontal,vertical,zoomSteps,invertedMap);
    if(ImGui::IsKeyPressed(ImGuiKey_C)||ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp))
        storylandCyclePauseMapLayer(layer);
    const float cursorX=float(ImGui::IsKeyDown(ImGuiKey_D)||ImGui::IsKeyDown(ImGuiKey_GamepadRStickRight))-
        float(ImGui::IsKeyDown(ImGuiKey_A)||ImGui::IsKeyDown(ImGuiKey_GamepadRStickLeft));
    const float cursorY=float(ImGui::IsKeyDown(ImGuiKey_S)||ImGui::IsKeyDown(ImGuiKey_GamepadRStickDown))-
        float(ImGui::IsKeyDown(ImGuiKey_W)||ImGui::IsKeyDown(ImGuiKey_GamepadRStickUp));
    storylandMovePauseMapCursor(waypoint,cursorX,cursorY,ImGui::GetIO().DeltaTime);
    if(ImGui::IsKeyPressed(ImGuiKey_P)||ImGui::IsKeyPressed(ImGuiKey_GamepadFaceLeft))
        storylandTogglePauseMapWaypoint(waypoint,worldMinimum,worldSpan,zoom,panX,panY,invertedMap);
    if(ImGui::IsKeyPressed(ImGuiKey_L)||ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown))
        waypoint.legend=!waypoint.legend;
}

struct StorylandGameMenuServices {
    bool loaded = false;
    bool active = false;
    bool canSave = false;
    bool vcsVisualGlow = false;
    const StorylandRetailHudAssets* artwork = nullptr;
    std::string title = "Storyland";
    std::string saveRestriction;
    std::string startError;
    std::function<bool(std::string&)> newGame;
    std::function<bool(int, std::string&)> loadGame, saveGame, deleteGame;
    std::function<std::string(int)> slotLabel;
    std::function<bool(int)> slotExists;
    std::function<void()> resume, returnToMain, exitGame, gallery, debug;
    std::function<void()> finishSaveMenu;
    std::function<void()> drawSettings, drawGameSource, drawStats;
    std::function<void(bool)> setMapActive;
    std::function<void()> updateMap, toggleMapWaypoint;
    std::function<void(uint16_t)> frontendSound;
    StorylandRetailSettingsServices retailSettings;
    std::function<std::string(const char*)> lcsPspText;
    std::function<bool(int,std::string&)> chooseLcsPspLanguage;
    std::function<std::vector<std::string>()> lcsPspBriefs;
    bool vcsPsp = false;
    std::string pspLanguage;
    StorylandPspFrontendDrawServices pspDisplay;
    std::function<void()> restorePspDefaults;
    std::function<std::vector<std::string>(const StorylandFrontendElement&)> pspScrollingRows;
};

class StorylandGameMenu {
public:
    enum class Page { Closed, Main, Pause, Map, Settings, Stats, Load, Save, Delete, ConfirmNew, ConfirmLoad, ConfirmSave, ConfirmDelete, ConfirmMain, ConfirmExitGame, Language, Brief };

    Page page() const { return currentPage; }
    bool open() const { return currentPage != Page::Closed; }
    bool scriptedSave() const { return savingFromScript; }
    const std::string& status() const { return message; }

    void showMain() { savingFromScript = false; homePage = Page::Main; show(Page::Main); }
    void showMainSettings() { savingFromScript = false; homePage = Page::Main; show(Page::Settings); }
    void showMainExitConfirmation() { savingFromScript = false; homePage = Page::Main; show(Page::ConfirmExitGame); }
    void showPause() { homePage = Page::Pause; show(Page::Pause); }
    void showSave(bool fromScript) {
        savingFromScript = fromScript;
        homePage = Page::Pause;
        show(Page::Save);
    }
    void close() { currentPage = Page::Closed; savingFromScript=false; focusFirst = false; focusExit = false; retailSettingsMenu.reset(); retailExitMenu.reset(); }

    void back(const StorylandGameMenuServices& services) {
        if(open()&&services.frontendSound)services.frontendSound(196);
        message.clear();
        if (pspReady && services.vcsPsp && pspMenuPage()) {
            if (!services.retailSettings.inputEnabled) return;
            if (psp.masterFocus) leavePsp(services);
            else pspTrigger("TRIGGER_CANCEL_PRESSED",services,false);
            return;
        }
        switch (currentPage) {
        case Page::Closed: break;
        case Page::Main: show(Page::ConfirmExitGame); break;
        case Page::Pause: close(); if (services.resume) services.resume(); break;
        case Page::ConfirmLoad: show(Page::Load); break;
        case Page::ConfirmSave: show(Page::Save); break;
        case Page::ConfirmDelete: show(Page::Delete); break;
        case Page::ConfirmExitGame: show(homePage); focusExit=true; break;
        case Page::Settings:
            if(services.vcsVisualGlow&&retailSettingsMenu.back())break;
            show(homePage);
            break;
        case Page::Save:
            if (savingFromScript) {
                savingFromScript = false;
                if (services.finishSaveMenu) services.finishSaveMenu();
                close(); if (services.resume) services.resume();
            } else show(homePage);
            break;
        default: show(homePage); break;
        }
    }

    void requestNewGame(const StorylandGameMenuServices& services) {
        if (storylandShouldConfirmNewGame(services.active, storylandHasAnyGameSave(services.slotExists)))
            show(Page::ConfirmNew);
        else
            startNew(services);
    }

    void draw(const StorylandGameMenuServices& services) {
        if (!open()) {
            if(services.setMapActive)services.setMapActive(false);
            return;
        }
        if (services.vcsPsp && pspMenuPage() && drawPsp(services)) return;
        if (services.setMapActive) services.setMapActive(currentPage == Page::Map);
        if(currentPage==Page::ConfirmExitGame&&services.vcsVisualGlow) {
            const auto result=retailExitMenu.draw(services.artwork,
                services.retailSettings.authoredFrontend,services.retailSettings.sourcePaths,
                services.retailSettings.inputEnabled,services.frontendSound);
            if(result==StorylandRetailExitResult::Cancel)back(services);
            else if(result==StorylandRetailExitResult::Exit) {
                close();
                if(services.exitGame)services.exitGame();
            }
            return;
        }
        if(currentPage==Page::Settings&&services.vcsVisualGlow) {
            if(retailSettingsMenu.draw(services.retailSettings,services.artwork,services.frontendSound))
                back(services);
            return;
        }
        const auto localize=[&](const char* label) -> std::string {
            if(services.lcsPspText)if(const char* key=storylandLcsPspMenuKey(label)) {
                auto value=services.lcsPspText(key);
                if(!value.empty()&&value!=key)return value;
            }
            return label;
        };
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        auto* background = ImGui::GetBackgroundDrawList();
        if (currentPage == Page::Map) {
            background->AddRectFilled(ImVec2(0,0),screen,IM_COL32(7,10,18,255));
            if (services.updateMap) services.updateMap();
            ImGui::SetNextWindowPos(ImVec2(0,screen.y),ImGuiCond_Always,ImVec2(0,1));
            ImGui::SetNextWindowSize(ImVec2(screen.x,std::min(48.0f,screen.y*.15f)),ImGuiCond_Always);
            ImGui::SetNextWindowBgAlpha(0);
            const auto mapFlags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|
                ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoNav;
            if (ImGui::Begin("##PauseMapControls",nullptr,mapFlags)) {
                if (ImGui::Button(localize("Back").c_str())) back(services);
                ImGui::SameLine();
                const char* fullHelp="Arrows Pan  WASD Cursor  P Target  L Legend  +/- Zoom  C Layers";
                const char* shortHelp="WASD Cursor  P Target  L Legend  +/- Zoom";
                const float available=std::max(0.0f,ImGui::GetContentRegionAvail().x);
                const float fontSize=ImGui::GetFontSize();
                const char* help=ImGui::CalcTextSize(fullHelp).x<=available?fullHelp:shortHelp;
                const float naturalWidth=ImGui::CalcTextSize(help).x;
                const float fittedSize=naturalWidth>available&&naturalWidth>0.0f?
                    fontSize*available/naturalWidth:fontSize;
                if(fittedSize>0.0f)
                    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(),fittedSize,
                        ImGui::GetCursorScreenPos(),ImGui::GetColorU32(ImGuiCol_Text),help);
            }
            ImGui::End();
            return;
        }
        const bool artwork=storylandDrawFrontendBackground(background,services.artwork,ImVec2(0,0),screen,
            IM_COL32(255,255,255,currentPage==Page::Main?255:150));
        background->AddRectFilled(ImVec2(0, 0), screen, IM_COL32(7, 10, 18, artwork?75:currentPage == Page::Main ? 245 : 170));
        const float margin = std::min(20.0f, std::min(screen.x, screen.y) * .04f);
        const std::array<std::string,3> help=services.lcsPspText?
            std::array<std::string,3>{"D-pad: "+localize("Arrows/D-pad: Move"),
                "Enter/A: "+localize("Enter/A: Select"),"Esc/B: "+localize("Esc/B: Back")}:
            std::array<std::string,3>{"Arrows/D-pad: Move","Enter/A: Select","Esc/B: Back"};
        const char* helpFont = storylandFrontendFont(services.artwork);
        const float helpFontSize = storylandFrontendFontHeight(services.artwork);
        std::array<float, 3> helpWidths{};
        for (size_t index = 0; index < help.size(); ++index)
            helpWidths[index] = storylandMeasurePlayTestText(services.artwork,help[index].c_str(),helpFontSize,0,helpFont).x;
        const float requiredFooterWidth = helpWidths[0] + helpWidths[1] + helpWidths[2] + 56.0f;
        const float width = std::max(1.0f, std::min(std::max(460.0f, requiredFooterWidth), screen.x - margin * 2));
        const float height = std::max(1.0f, std::min(650.0f, screen.y - margin * 2));
        ImGui::SetNextWindowPos(ImVec2(screen.x * .5f, screen.y * .5f), ImGuiCond_Always, ImVec2(.5f, .5f));
        ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(artwork?.82f:.97f);
        const auto flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20, 18));
        if (ImGui::Begin("##StorylandGameMenu", nullptr, flags)) {
            const float titleHeight=storylandFrontendFontHeight(services.artwork)*1.5f;
            ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(.96f, .44f, .72f, 1));
            if(services.vcsVisualGlow) {
                auto* draw=ImGui::GetWindowDrawList();
                const auto position=ImGui::GetCursorScreenPos();
                const float radius=std::clamp(ImGui::GetFontSize()*.10f,1.0f,2.0f);
                const float wrap=ImGui::GetContentRegionAvail().x;
                storylandDrawUiGlow(position,ImVec2(radius,radius),IM_COL32(245,112,184,255),
                    [&](ImVec2 point,ImU32 tint) {
                        storylandDrawPlayTestText(draw,services.artwork,point,tint,services.title.c_str(),
                            titleHeight,wrap,storylandFrontendFont(services.artwork,"fancytext"));
                    });
            }
            storylandFrontendText(services.artwork,services.title.c_str(),titleHeight,"fancytext");
            ImGui::PopStyleColor();
            storylandFrontendText(services.artwork,localize(title()).c_str());
            ImGui::Separator();
            const auto footer = storylandMenuFooterLayout(ImGui::GetContentRegionAvail().x, helpFontSize, helpWidths);
            const float footerHeight = footer.height + ImGui::GetStyle().ItemSpacing.y * 3;
            ImGui::BeginChild("##MenuBody", ImVec2(0, -footerHeight), false);
            if (!services.startError.empty()) {
                const char* font=services.vcsVisualGlow?storylandRetailFrontendFont(services.artwork):
                    storylandFrontendFont(services.artwork);
                const float errorHeight=ImGui::GetFontSize();
                const float errorWidth=std::max(1.0f,ImGui::GetContentRegionAvail().x);
                const auto errorSize=storylandMeasurePlayTestText(services.artwork,
                    services.startError.c_str(),errorHeight,errorWidth,font);
                storylandDrawPlayTestText(ImGui::GetWindowDrawList(),services.artwork,
                    ImGui::GetCursorScreenPos(),IM_COL32(255,190,160,255),
                    services.startError.c_str(),errorHeight,errorWidth,font);
                ImGui::Dummy(errorSize);
                ImGui::Spacing();
            }
            bool firstButton = true;
            const auto button = [&](const char* text, bool enabled = true) {
                ImGui::BeginDisabled(!enabled);
                const bool clicked = storylandFrontendButton(services.artwork,localize(text).c_str(),ImVec2(-1,36));
                if(enabled&&ImGui::IsItemFocused()) {
                    const ImGuiID focused=ImGui::GetItemID();
                    if(lastFocused&&focused!=lastFocused&&!focusFirst&&services.frontendSound)
                        services.frontendSound(197);
                    lastFocused=focused;
                }
                if(clicked&&std::strcmp(text,"Back")!=0&&std::strcmp(text,"Cancel")!=0&&services.frontendSound)
                    services.frontendSound(198);
                if(services.vcsVisualGlow&&enabled&&(ImGui::IsItemFocused()||ImGui::IsItemHovered())) {
                    const auto first=ImGui::GetItemRectMin(),last=ImGui::GetItemRectMax();
                    auto* draw=ImGui::GetWindowDrawList();
                    draw->AddRect(ImVec2(first.x-1,first.y-1),ImVec2(last.x+1,last.y+1),
                        IM_COL32(245,112,184,34),0,0,1.0f);
                    draw->AddRect(ImVec2(first.x-2,first.y-2),ImVec2(last.x+2,last.y+2),
                        IM_COL32(245,112,184,16),0,0,1.0f);
                }
                const bool exitButton=std::strcmp(text,"EXIT GAME")==0||std::strcmp(text,"Exit Game")==0;
                if(enabled&&focusFirst&&((focusExit&&exitButton)||(!focusExit&&firstButton))) {
                    ImGui::SetKeyboardFocusHere(-1);
                    ImGui::SetNavCursorVisible(true);
                }
                if(firstButton&&enabled)firstButton=false;
                ImGui::EndDisabled();
                return enabled && clicked;
            };
            const Page drawnPage = currentPage;
            if (currentPage == Page::Main) {
                if (services.drawGameSource) services.drawGameSource();
                if (button("New Game", services.loaded)) {
                    requestNewGame(services);
                }
                if (button("Load Game", services.loaded)) show(Page::Load);
                if (button("Delete Game", services.loaded && bool(services.deleteGame))) show(Page::Delete);
                if (services.gallery && button("Gallery", services.loaded)) services.gallery();
                if (services.vcsVisualGlow && services.debug && button("Tools")) services.debug();
                if (services.chooseLcsPspLanguage && button("Language")) show(Page::Language);
                if (button(services.vcsVisualGlow?"SETTINGS":"Settings")) show(Page::Settings);
                if (button(services.vcsVisualGlow?"EXIT GAME":"Exit Game")) show(Page::ConfirmExitGame);
            } else if (currentPage == Page::Pause) {
                if (button("Resume")) { close(); if (services.resume) services.resume(); }
                if (services.setMapActive && button("Map")) show(Page::Map);
                if (button("Save Game", services.canSave)) show(Page::Save);
                if (!services.canSave && !services.saveRestriction.empty())
                    storylandFrontendText(services.artwork,services.saveRestriction.c_str());
                if (button("Load Game")) show(Page::Load);
                if (services.lcsPspText && services.deleteGame && button("Delete Game")) show(Page::Delete);
                if (services.lcsPspBriefs && button("Briefs")) show(Page::Brief);
                if (services.drawStats && button("Stats")) show(Page::Stats);
                if (services.chooseLcsPspLanguage && button("Language")) show(Page::Language);
                if (button(services.vcsVisualGlow?"SETTINGS":"Settings")) show(Page::Settings);
                if (services.gallery && button("Gallery")) services.gallery();
                if (services.debug && button("Debug tools")) services.debug();
                if (button("Return to main menu")) show(Page::ConfirmMain);
                if (button(services.vcsVisualGlow?"EXIT GAME":"Exit Game")) show(Page::ConfirmExitGame);
            } else if (currentPage == Page::Brief) {
                storylandFrontendText(services.artwork,services.lcsPspText("FEB_PMB").c_str());
                const auto rows=services.lcsPspBriefs();
                if(rows.empty())storylandFrontendText(services.artwork,services.lcsPspText("FEM_NON").c_str());
                for(const auto& row:rows)storylandFrontendText(services.artwork,row.c_str());
                if(button("Back"))back(services);
            } else if (currentPage == Page::Language) {
                for(size_t i=0;i<storylandLcsPspLanguages.size();++i) {
                    const auto caption=services.lcsPspText(storylandLcsPspLanguages[i].menuKey);
                    if(button(caption.c_str()) && services.chooseLcsPspLanguage(int(i),message)) {
                        show(homePage);
                        break;
                    }
                }
                if(button("Back"))back(services);
            } else if (currentPage == Page::Stats) {
                const float backHeight=36.0f+ImGui::GetStyle().ItemSpacing.y;
                const float rowsHeight=std::max(1.0f,ImGui::GetContentRegionAvail().y-backHeight);
                if(ImGui::BeginChild("##StatsRows",ImVec2(0,rowsHeight),false,ImGuiWindowFlags_NoNav)) {
                    if(focusFirst)ImGui::SetScrollY(0);
                    if(services.drawStats)services.drawStats();
                    const bool up=ImGui::IsKeyPressed(ImGuiKey_UpArrow,true)||
                        ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp,true);
                    const bool down=ImGui::IsKeyPressed(ImGuiKey_DownArrow,true)||
                        ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown,true);
                    if(up!=down)ImGui::SetScrollY(std::clamp(ImGui::GetScrollY()+(down?40.0f:-40.0f),
                        0.0f,ImGui::GetScrollMaxY()));
                }
                ImGui::EndChild();
                if (button("Back")) back(services);
            } else if (currentPage == Page::Settings) {
                if (services.drawSettings) {
                    if(focusFirst)ImGui::SetKeyboardFocusHere();
                    services.drawSettings();
                    firstButton=false;
                }
                ImGui::Spacing();
                if (button("Back")) back(services);
            } else if (currentPage == Page::Load || currentPage == Page::Save || currentPage == Page::Delete) {
                const bool saving = currentPage == Page::Save;
                const bool deleting = currentPage == Page::Delete;
                for (int slot = 1; slot <= 8; ++slot) {
                    const bool exists = services.slotExists && services.slotExists(slot);
                    std::string caption = "Slot " + std::to_string(slot) + " - ";
                    caption += exists ? (services.slotLabel ? services.slotLabel(slot) : "Saved game") : "Empty";
                    if(services.lcsPspText) {
                        caption=services.lcsPspText("FES_SLO")+" "+std::to_string(slot);
                        if(exists && services.slotLabel)caption+=" - "+services.slotLabel(slot);
                        else if(!exists)caption+=" - "+services.lcsPspText("FEM_NON");
                    }
                    ImGui::PushID(slot);
                    if (button(caption.c_str(), saving ? services.canSave : exists)) {
                        selectedSlot = slot;
                        if (saving && !exists) save(services);
                        else show(saving ? Page::ConfirmSave : deleting ? Page::ConfirmDelete : Page::ConfirmLoad);
                    }
                    ImGui::PopID();
                }
                if (saving && !services.canSave) storylandFrontendText(services.artwork,services.saveRestriction.c_str());
                if (button("Back")) back(services);
            } else {
                const char* question = currentPage == Page::ConfirmNew ? "Start a new game? Unsaved progress will be lost." :
                    currentPage == Page::ConfirmLoad ? "Load this save? Unsaved progress will be lost." :
                    currentPage == Page::ConfirmSave ? "Replace the saved game in this slot?" :
                    currentPage == Page::ConfirmDelete ? "Delete the saved game in this slot? This cannot be undone." :
                    currentPage == Page::ConfirmMain ? "Return to the main menu? Unsaved progress will be lost." :
                    "Exit game? Unsaved progress will be lost.";
                storylandFrontendText(services.artwork,localize(question).c_str());
                ImGui::Spacing();
                if (button("Cancel")) back(services);
                if (button("Confirm")) {
                    if (currentPage == Page::ConfirmNew) startNew(services);
                    else if (currentPage == Page::ConfirmLoad) load(services);
                    else if (currentPage == Page::ConfirmSave) save(services);
                    else if (currentPage == Page::ConfirmDelete) removeSave(services);
                    else if (currentPage == Page::ConfirmMain) {
                        if (services.returnToMain) services.returnToMain();
                        showMain();
                    } else if (currentPage == Page::ConfirmExitGame) {
                        close();
                        if(services.exitGame)services.exitGame();
                    }
                }
            }
            if (!message.empty()) {
                ImGui::Spacing();
                storylandFrontendText(services.artwork,message.c_str());
            }
            ImGui::EndChild();
            ImGui::Separator();
            const ImVec2 helpPosition = ImGui::GetCursorScreenPos();
            const ImU32 helpColor = ImGui::GetColorU32(ImGuiCol_Text);
            if (footer.fontSize > 0.0f) {
                for (size_t index = 0; index < help.size(); ++index)
                    storylandDrawPlayTestText(ImGui::GetWindowDrawList(),services.artwork,
                        ImVec2(helpPosition.x + footer.offsets[index],helpPosition.y),helpColor,
                        help[index].c_str(),footer.fontSize,0,helpFont);
            }
            ImGui::Dummy(ImVec2(0.0f, footer.height));
            if (drawnPage == currentPage) { focusFirst = false; focusExit = false; }
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }

private:
    Page currentPage = Page::Closed, homePage = Page::Main;
    int selectedSlot = 1;
    bool focusFirst = true, focusExit = false, savingFromScript = false;
    ImGuiID lastFocused=0;
    std::string message;
    StorylandRetailSettingsMenu retailSettingsMenu;
    StorylandRetailExitMenu retailExitMenu;

    StorylandFrontend psp;
    StorylandPspSavedataState pspSavedata;
    bool pspOpened=false, pspReady=false;
    std::vector<std::filesystem::path> pspPaths;
    std::string pspLanguage;
    int pspScroll=0;

    bool pspMenuPage() const {
        return currentPage==Page::Main || currentPage==Page::Pause || currentPage==Page::Save;
    }

    void leavePsp(const StorylandGameMenuServices& services) {
        if (services.setMapActive) services.setMapActive(false);
        if (currentPage==Page::Main) {
            storylandHandleVcsMainAction(psp,{"ACTION_STORYLAND_EXIT_GAME",{}},services.retailSettings.sections);
        } else {
            close();
            if (services.resume) services.resume();
        }
    }

    void pspTrigger(const std::string& event,const StorylandGameMenuServices& services,bool sound=true) {
        const auto previousPage=psp.activePage;
        const auto action=[&](const StorylandFrontendAction& a,const StorylandFrontendElement& e) {
            if (storylandHandlePspSavedataAction(psp,a,pspSavedata,services)) return;
            const auto mainAction=storylandHandleVcsMainAction(psp,a,services.retailSettings.sections);
            if(mainAction.handled) {
                if(mainAction.exitGame) {
                    close();
                    if(services.exitGame)services.exitGame();
                }
                return;
            }
            if (a.name=="ACTION_NEW_GAME") { startNew(services); return; }
            if (a.name=="ACTION_RETURN_TO_GAME") { leavePsp(services); return; }
            if (a.name=="ACTION_PSP_RESTORE_DEFAULTS") {
                if (services.restorePspDefaults) services.restorePspDefaults();
                storylandPspSelectPage(psp,"GAME_PAGE");
                return;
            }
            if (a.name=="ACTION_RESET_SCROLLING_TEXT") { pspScroll=0; return; }
            if (services.retailSettings.action && (!services.pspDisplay.enabled || services.pspDisplay.enabled(e)))
                services.retailSettings.action(a,e);
        };
        const bool confirmNewGame = storylandShouldConfirmNewGame(services.active,
            storylandHasAnyGameSave(services.slotExists));
        const bool handled=psp.trigger(event,action,0,confirmNewGame);
        storylandRestoreVcsMainPage(psp,currentPage==Page::Main);
        if(previousPage!=psp.activePage)pspScroll=0;
        if(!handled&&event=="TRIGGER_CANCEL_PRESSED"&&psp.masterFocus) {leavePsp(services);return;}
        if(sound&&handled&&services.frontendSound&&event!="TRIGGER_ON_HIGHLIGHT")
            services.frontendSound(event=="TRIGGER_OK_PRESSED"?198:event=="TRIGGER_CANCEL_PRESSED"?196:197);
    }

    bool drawPsp(const StorylandGameMenuServices& services) {
        const auto& sources=services.retailSettings.sourcePaths;
        if(!pspOpened || pspPaths!=sources || pspLanguage!=services.pspLanguage) {
            pspOpened=true;
            pspReady=false;
            pspPaths=sources;
            pspLanguage=services.pspLanguage;
            psp={};
            pspSavedata={};
            pspScroll=0;
            if(psp.loadFromGamePaths(sources,false,pspLanguage)&&psp.pspLayout&&
                    storylandPreparePspSavedataPages(psp,currentPage!=Page::Main)&&
                    (currentPage!=Page::Main||storylandPrepareVcsMainPage(psp))) {
                psp.resetPsp(currentPage==Page::Main);
                storylandRestoreVcsMainPage(psp,currentPage==Page::Main);
                if(currentPage==Page::Save)storylandOpenPspSaveDialog(psp,pspSavedata,savingFromScript);
                pspReady=true;
            } else message=psp.error;
        }
        if(!pspReady)return false;
        const bool input=services.retailSettings.inputEnabled&&!ImGui::GetIO().WantTextInput&&
            !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
        const bool map=psp.activePage=="MAP_PAGE";
        if(services.setMapActive)services.setMapActive(map&&!services.pspDisplay.map);
        if(input&&map&&!psp.masterFocus&&services.updateMap)services.updateMap();
        auto display=services.pspDisplay;
        display.artwork=services.artwork;
        display.status=message.empty()?services.startError:message;
        const auto translate=[&](const std::string& key) {return display.translate?display.translate(key):key;};
        const auto extraCaption=display.caption;
        display.caption=[&](const StorylandFrontendElement& e) {
            if(e.custom.rfind("CUSTOM_ITEM_SAVESLOT",0)==0)
                return storylandPspSavedataSlotCaption(e,services,translate,psp.activePage=="PSP_SAVE_SLOTS");
            if(e.name=="ErrorMsg"&&!e.states.empty())
                return storylandPspConfirmationCaption(psp.activePage,e,pspSavedata,translate(e.states.front()));
            return extraCaption?extraCaption(e):std::string{};
        };
        const auto custom=display.custom;
        int scrollLimit=0;
        display.custom=[&](const StorylandFrontendElement& e,ImVec2 first,ImVec2 last) {
            if(custom)custom(e,first,last);
            if(e.type!="SCROLLING_ITEM"||!services.pspScrollingRows||last.y<=first.y)return;
            const auto rows=services.pspScrollingRows(e);
            const float scale=(last.y-first.y)/std::max(1.0f,e.height);
            const float line=std::max(1.0f,32.0f*e.scaleY*scale);
            const int visible=std::max(1,int((last.y-first.y)/line));
            scrollLimit=std::max(scrollLimit,int(rows.size())-visible);
            auto* draw=ImGui::GetBackgroundDrawList();
            draw->PushClipRect(first,last,true);
            StorylandTextLayout layout;
            layout.rightAligned=e.horizontal==2;
            layout.horizontalScale=e.scaleX/std::max(.01f,e.scaleY);
            for(int i=pspScroll;i<int(rows.size())&&i<pspScroll+visible;++i)
                storylandDrawPlayTestText(draw,services.artwork,
                    ImVec2(layout.rightAligned?last.x:first.x,first.y+(i-pspScroll)*line),e.color,
                    rows[size_t(i)].c_str(),line,last.x-first.x,storylandRetailFrontendFont(services.artwork),
                    false,&layout);
            draw->PopClipRect();
        };
        const auto tap=storylandDrawPspFrontend(psp,display,ImVec2(0,0),ImGui::GetIO().DisplaySize,input);
        if(!input)return true;
        const bool scrolling=!psp.masterFocus&&(psp.activePage=="STATS_PAGE"||psp.activePage=="BRIEF_PAGE");
        const auto apply=[&](const std::string& event) {
            if(!psp.masterFocus&&map&&event=="TRIGGER_SQUARE_PRESSED"&&services.toggleMapWaypoint)
                services.toggleMapWaypoint();
            else if(scrolling&&(event=="TRIGGER_UP_PRESSED"||event=="TRIGGER_DOWN_PRESSED"))
                pspScroll=std::clamp(pspScroll+(event=="TRIGGER_DOWN_PRESSED"?1:-1),0,scrollLimit);
            else if(event=="TRIGGER_CANCEL_PRESSED"&&psp.masterFocus)leavePsp(services);
            else pspTrigger(event,services);
        };
        if(!tap.event.empty()) {
            if(!tap.element.empty()) {
                psp.masterFocus=tap.master;
                (tap.master?psp.masterHighlight:psp.highlighted)=tap.element;
                pspTrigger("TRIGGER_ON_HIGHLIGHT",services);
            }
            apply(tap.event);
        } else {
            struct Key {ImGuiKey keyboard,pad; const char* event; bool repeat;};
            static constexpr Key keys[]={
                {ImGuiKey_UpArrow,ImGuiKey_GamepadDpadUp,"TRIGGER_UP_PRESSED",true},
                {ImGuiKey_DownArrow,ImGuiKey_GamepadDpadDown,"TRIGGER_DOWN_PRESSED",true},
                {ImGuiKey_LeftArrow,ImGuiKey_GamepadDpadLeft,"TRIGGER_LEFT_PRESSED",true},
                {ImGuiKey_RightArrow,ImGuiKey_GamepadDpadRight,"TRIGGER_RIGHT_PRESSED",true},
                {ImGuiKey_Enter,ImGuiKey_GamepadFaceDown,"TRIGGER_OK_PRESSED",false},
                {ImGuiKey_Backspace,ImGuiKey_None,"TRIGGER_CANCEL_PRESSED",false}
            };
            for(const auto& key:keys) {
                if(ImGui::IsKeyPressed(key.keyboard,key.repeat)||
                    (key.pad!=ImGuiKey_None&&ImGui::IsKeyPressed(key.pad,key.repeat))) {
                    apply(key.event);
                    break;
                }
            }
            if(scrolling&&ImGui::GetIO().MouseWheel!=0)
                pspScroll=std::clamp(pspScroll-int(std::round(ImGui::GetIO().MouseWheel*3)),0,scrollLimit);
        }
        return true;
    }

    void show(Page page) {
        pspOpened=false;pspReady=false;
        currentPage=page;focusFirst=true;focusExit=false;lastFocused=0;message.clear();
        retailSettingsMenu.reset();
        retailExitMenu.reset();
    }
    const char* title() const {
        switch (currentPage) {
        case Page::Language: return "LANGUAGE";
        case Page::Brief: return "BRIEFS";
        case Page::Main: return "MAIN MENU";
        case Page::Pause: return "PAUSED";
        case Page::Map: return "MAP";
        case Page::Settings: return "SETTINGS";
        case Page::Stats: return "STATS";
        case Page::Load: return "LOAD GAME";
        case Page::Save: return "SAVE GAME";
        case Page::Delete: return "DELETE GAME";
        default: return "CONFIRM";
        }
    }
    void startNew(const StorylandGameMenuServices& services) {
        message.clear();
        if (services.newGame && services.newGame(message)) close();
    }
    void load(const StorylandGameMenuServices& services) {
        message.clear();
        if (services.loadGame && services.loadGame(selectedSlot, message)) {
            savingFromScript = false;
            close(); if (services.resume) services.resume();
        }
    }
    void save(const StorylandGameMenuServices& services) {
        message.clear();
        if (services.saveGame && services.saveGame(selectedSlot, message)) {
            if (savingFromScript && services.finishSaveMenu) services.finishSaveMenu();
            savingFromScript = false;
            show(Page::Pause);
            message = "Game saved in slot " + std::to_string(selectedSlot) + ".";
        }
    }
    void removeSave(const StorylandGameMenuServices& services) {
        message.clear();
        if (services.deleteGame && services.deleteGame(selectedSlot, message)) {
            show(Page::Delete);
            message = "Deleted saved game in slot " + std::to_string(selectedSlot) + ".";
        }
    }
};
