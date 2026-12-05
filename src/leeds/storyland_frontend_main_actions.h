#pragma once

#include "src/leeds/storyland_frontend_main_page.h"
#include "src/leeds/storyland_frontend_exit_page.h"
#include "src/leeds/storyland_frontend_settings.h"

struct StorylandVcsMainActionResult {
    bool handled=false;
    bool exitGame=false;
    bool openedExitConfirmation=false;
};

inline StorylandVcsMainActionResult storylandHandleVcsMainAction(StorylandFrontend& frontend,
    const StorylandFrontendAction& action,const std::vector<StorylandFrontendSettingsSection>& sections) {
    if(storylandVcsSettingsAction(frontend,action))return {true,false,false};
    const auto select=[&](const std::string& name,const std::string& highlighted={}) {
        const auto page=frontend.pages.find(name);
        if(page==frontend.pages.end()) {
            frontend.error="Menu page not found: "+name;
            return;
        }
        frontend.activePage=name;
        frontend.highlighted=highlighted.empty()?page->second.initial:highlighted;
        frontend.masterFocus=false;
        if(frontend.pspLayout)frontend.buttonConfig=2;
        frontend.error.clear();
    };
    if(action.name=="ACTION_STORYLAND_MAIN_SETTINGS") {
        if(storylandPrepareVcsSettingsPages(frontend,sections))select("STORYLAND_SETTINGS_PAGE");
        return {true,false,false};
    }
    if(action.name=="ACTION_STORYLAND_SETTINGS_CLOSE") {
        select("STORYLAND_MAIN_PAGE","StorylandSettings_MI");
        return {true,false,false};
    }
    if(action.name=="ACTION_STORYLAND_EXIT_GAME") {
        storylandPrepareVcsExitPage(frontend);
        select("STORYLAND_EXIT_PAGE");
        return {true,false,true};
    }
    if(action.name=="ACTION_STORYLAND_EXIT_GAME_CANCELLED") {
        select("STORYLAND_MAIN_PAGE","StorylandExit_MI");
        return {true,false,false};
    }
    if(action.name=="ACTION_STORYLAND_EXIT_GAME_CONFIRMED")return {true,true,false};
    return {};
}
