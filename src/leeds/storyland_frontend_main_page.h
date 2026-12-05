#pragma once

#include "src/leeds/leeds_frontend.h"

// The authored game/pause page keeps its native navigation.
inline bool storylandPrepareVcsMainPage(StorylandFrontend& frontend) {
    const auto original=frontend.pages.find(frontend.pspLayout?"GAME_PAGE":"LOAD_PAGE");
    if(original==frontend.pages.end())return false;
    auto page=original->second;
    page.name="STORYLAND_MAIN_PAGE";
    if(frontend.pspLayout) {
        page.elements.erase(std::remove_if(page.elements.begin(),page.elements.end(),[](const auto& element) {
            return !element.triggers.empty()&&element.name!="LoadGame_MI"&&
                element.name!="NewGame_MI"&&element.name!="DeleteGame_MI";
        }),page.elements.end());
        for(auto& element:page.elements)
            if(element.name=="GameTitle")element.states={"MAIN MENU"};
    }
    auto findElement=[&](const std::string& name)->StorylandFrontendElement* {
        for(auto& element:page.elements)if(element.name==name)return &element;
        return nullptr;
    };
    auto* load=findElement("LoadGame_MI");
    auto* remove=findElement("DeleteGame_MI");
    if(!load||!remove)return false;
    page.initial="LoadGame_MI";
    float spacing=20;
    if(frontend.pspLayout) {
        const auto* start=findElement("NewGame_MI");
        if(start)spacing=std::clamp(remove->y-start->y,20.0f,28.0f);
    }
    StorylandFrontendElement settings=*remove;
    StorylandFrontendElement quit=*remove;
    settings.name="StorylandSettings_MI";
    settings.label.clear();settings.hook.clear();settings.custom.clear();
    settings.states={"STORYLAND_SETTINGS"};settings.y=remove->y+spacing;
    settings.triggers.clear();
    settings.triggers["TRIGGER_UP_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME","DeleteGame_MI"}};
    settings.triggers["TRIGGER_DOWN_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME","StorylandExit_MI"}};
    settings.triggers["TRIGGER_OK_PRESSED"]={{"ACTION_STORYLAND_MAIN_SETTINGS",{}}};
    quit.name="StorylandExit_MI";
    quit.label.clear();quit.hook.clear();quit.custom.clear();
    quit.states={"STORYLAND_EXIT"};quit.y=remove->y+2*spacing;
    quit.triggers.clear();
    quit.triggers["TRIGGER_UP_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME","StorylandSettings_MI"}};
    quit.triggers["TRIGGER_DOWN_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME","LoadGame_MI"}};
    quit.triggers["TRIGGER_OK_PRESSED"]={{"ACTION_STORYLAND_EXIT_GAME",{}}};
    remove->triggers["TRIGGER_DOWN_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME","StorylandSettings_MI"}};
    load->triggers["TRIGGER_UP_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME","StorylandExit_MI"}};
    for(auto& element:page.elements) {
        if(element.name=="LoadGame_MI"||element.name=="NewGame_MI"||element.name=="DeleteGame_MI")
            element.triggers["TRIGGER_CANCEL_PRESSED"]={{"ACTION_STORYLAND_EXIT_GAME",{}}};
    }
    settings.triggers["TRIGGER_CANCEL_PRESSED"]={{"ACTION_STORYLAND_EXIT_GAME",{}}};
    quit.triggers["TRIGGER_CANCEL_PRESSED"]={{"ACTION_STORYLAND_EXIT_GAME",{}}};
    page.elements.push_back(std::move(settings));
    page.elements.push_back(std::move(quit));
    frontend.pages[page.name]=std::move(page);
    return true;
}

inline bool storylandRestoreVcsMainPage(StorylandFrontend& frontend,bool bootMenu) {
    if(!bootMenu||!frontend.pages.count("STORYLAND_MAIN_PAGE"))return false;
    const bool authoredGame=frontend.activePage==(frontend.pspLayout?"GAME_PAGE":"LOAD_PAGE");
    if(!authoredGame&&!frontend.masterFocus)return false;
    frontend.activePage="STORYLAND_MAIN_PAGE";
    frontend.masterFocus=false;
    const auto& page=frontend.pages.at(frontend.activePage);
    if(std::none_of(page.elements.begin(),page.elements.end(),[&](const auto& element) {
        return element.name==frontend.highlighted;
    }))frontend.highlighted=page.initial;
    if(frontend.pspLayout)frontend.buttonConfig=2;
    return true;
}
