#pragma once

#include "src/leeds/leeds_frontend.h"

inline void storylandPrepareVcsExitPage(StorylandFrontend& frontend) {
    StorylandFrontendPage page;
    if(frontend.pspLayout) {
        const auto original=frontend.pages.find("CONFIRM_PAGE");
        if(original!=frontend.pages.end()) {
            page=original->second;
            page.name="STORYLAND_EXIT_PAGE";
            page.initial="BTN_SPECIAL_CANCEL";
            for(auto& element:page.elements) {
                if(element.name=="ErrorMsg")element.states={"EXIT GAME?"};
                if(element.name!="BTN_SPECIAL_CONFIRM"&&element.name!="BTN_SPECIAL_CANCEL")continue;
                const bool yes=element.name=="BTN_SPECIAL_CONFIRM";
                element.triggers["TRIGGER_OK_PRESSED"]={{yes?
                    "ACTION_STORYLAND_EXIT_GAME_CONFIRMED":"ACTION_STORYLAND_EXIT_GAME_CANCELLED",{}}};
                element.triggers["TRIGGER_CANCEL_PRESSED"]={{"ACTION_STORYLAND_EXIT_GAME_CANCELLED",{}}};
            }
            frontend.pages[page.name]=std::move(page);
            return;
        }
    }
    const auto original=frontend.pages.find("SURE_NEW_GAME_PAGE");
    if(original!=frontend.pages.end())page=original->second;
    const auto find=[&](const char* name)->StorylandFrontendElement* {
        for(auto& element:page.elements)if(element.name==name)return &element;
        return nullptr;
    };
    if(!find("Yes")||!find("No")||!find("AreSureNewGame")||!find("NewGameTitle")) {
        page={};
        const auto main=frontend.pages.find("LOAD_PAGE");
        if(main!=frontend.pages.end())
            for(auto element:main->second.elements)
                if(element.type=="IMAGE_MENU_ITEM") {
                    element.triggers.clear();
                    page.elements.push_back(std::move(element));
                }
        const auto text=[&](const char* name,float x,float y,float width,float height,int font,
                float scaleY,int alignment) {
            StorylandFrontendElement element;
            element.name=name;element.type="MULTISTATE_MENU_ITEM";
            element.x=x;element.y=y;element.width=width;element.height=height;
            element.font=font;element.scaleX=.5f;element.scaleY=scaleY;
            element.horizontal=alignment;element.highlightColor=0xffd7b4ffu;
            page.elements.push_back(std::move(element));
        };
        text("AreSureNewGame",63,68,350,50,1,.7f,1);
        text("Yes",159,124,150,50,1,.7f,1);
        text("No",159,151,150,50,1,.7f,1);
        text("NewGameTitle",20,10,300,60,0,1.2f,0);
    }
    page.name="STORYLAND_EXIT_PAGE";
    page.initial="No";
    for(auto& element:page.elements) {
        if(element.type=="IMAGE_MENU_ITEM")continue;
        element.hook="HOOK_NONE";element.label.clear();element.custom.clear();
        element.triggers.clear();
        if(element.name=="NewGameTitle")element.states={"EXIT GAME"};
        else if(element.name=="AreSureNewGame")element.states={"EXIT GAME?"};
        else if(element.name=="Yes"||element.name=="No") {
            const bool yes=element.name=="Yes";
            element.states={yes?"YES":"NO"};
            const StorylandFrontendAction other={"ACTION_HIGHLIGHT_ELEMENT_BY_NAME",yes?"No":"Yes"};
            for(const auto* event:{"TRIGGER_UP_PRESSED","TRIGGER_DOWN_PRESSED",
                    "TRIGGER_LEFT_PRESSED","TRIGGER_RIGHT_PRESSED"})
                element.triggers[event]={other};
            element.triggers["TRIGGER_OK_PRESSED"]={{yes?
                "ACTION_STORYLAND_EXIT_GAME_CONFIRMED":"ACTION_STORYLAND_EXIT_GAME_CANCELLED",{}}};
            element.triggers["TRIGGER_CANCEL_PRESSED"]={{"ACTION_STORYLAND_EXIT_GAME_CANCELLED",{}}};
        }
    }
    frontend.pages[page.name]=std::move(page);
}
