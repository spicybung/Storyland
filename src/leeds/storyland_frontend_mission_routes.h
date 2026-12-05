#pragma once

#include "src/leeds/leeds_frontend.h"

// Extend the authored VCS display page without changing its original file.
inline bool storylandPrepareVcsMissionRoutes(StorylandFrontend& frontend) {
    const auto page=frontend.pages.find("DISPLAY_PAGE");
    if(page==frontend.pages.end())return false;
    auto& elements=page->second.elements;
    for(const auto& element:elements)
        if(element.name=="StorylandMissionRoutes_MI")return true;
    StorylandFrontendElement* hud=nullptr;
    StorylandFrontendElement* brightness=nullptr;
    for(auto& element:elements) {
        if(element.name=="HUD_MODE_MI")hud=&element;
        else if(element.name=="Brightness_MI")brightness=&element;
    }
    if(!hud||!brightness)return false;
    StorylandFrontendElement routes=*hud;
    routes.name="StorylandMissionRoutes_MI";
    routes.hook="HOOK_STORYLAND_MISSION_ROUTES";
    routes.label="Mission Routes";
    routes.y=hud->y+30.0f;
    routes.states={"FEM_OFF","FEM_ON"};
    routes.triggers["TRIGGER_UP_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME",hud->name}};
    routes.triggers["TRIGGER_DOWN_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME",brightness->name}};
    routes.triggers["TRIGGER_LEFT_PRESSED"]={{"ACTION_PREV_MENU_STATE",routes.name}};
    routes.triggers["TRIGGER_RIGHT_PRESSED"]={{"ACTION_NEXT_MENU_STATE",routes.name}};
    routes.triggers["TRIGGER_OK_PRESSED"]={{"ACTION_NEXT_MENU_STATE",routes.name}};
    hud->triggers["TRIGGER_DOWN_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME",routes.name}};
    brightness->triggers["TRIGGER_UP_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME",routes.name}};
    elements.push_back(std::move(routes));
    return true;
}
