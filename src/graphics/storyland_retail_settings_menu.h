#pragma once

#include "src/graphics/storyland_frontend_widgets.h"
#include "src/leeds/storyland_frontend_settings.h"
#include "src/storyland/storyland_ui_glow.h"
#include "imgui_internal.h"
#include <array>
#include <functional>

struct StorylandRetailSettingsServices {
    std::vector<StorylandFrontendSettingsSection> sections;
    std::vector<std::filesystem::path> sourcePaths;
    const StorylandFrontend* authoredFrontend=nullptr;
    std::function<int(const StorylandFrontendElement&)> value;
    std::function<void(const StorylandFrontendAction&,const StorylandFrontendElement&)> action;
    std::function<std::string()> status;
    bool inputEnabled=true;
};

inline bool storylandRetailSettingsNextValue(const StorylandFrontendAction& action,
        const StorylandFrontendElement& element,int current,int& next) {
    if(action.name!="ACTION_NEXT_MENU_STATE"&&action.name!="ACTION_PREV_MENU_STATE")return false;
    const int direction=action.name=="ACTION_PREV_MENU_STATE"?-1:1;
    if(element.type=="SLIDER_MENU_ITEM")
        next=std::clamp(current+direction*std::max(1,element.step),element.minimum,element.maximum);
    else {
        const int count=int(element.states.size());
        if(count<2)return false;
        next=(std::clamp(current,0,count-1)+direction+count)%count;
    }
    return true;
}

inline std::vector<StorylandFrontendSettingsSection> storylandPortableSettingsSections(
        const std::vector<std::string>& shaderNames,bool touchControls) {
    auto sections=storylandVcsSettingsSections(shaderNames);
    const std::vector<std::string> toggle={"OFF","ON"};
    auto& controls=sections[0];
    controls.rows.clear();
    controls.help=touchControls?
        "TOUCH, KEYBOARD AND GAMEPAD CONTROLS ARE AVAILABLE.\nLEFT STICK: MOVE   RIGHT STICK: CAMERA":
        "WASD: MOVE / DRIVE   ENTER: ENTER / EXIT   ESC: PAUSE\nLEFT STICK: MOVE   RIGHT STICK: CAMERA";
    if(!touchControls)controls.rows.push_back({"StorylandCoopSetup_MI","CO-OP SETUP",{},
        {},0,0,1,false,"ACTION_STORYLAND_COOP_SETUP"});
    auto& audio=sections[1];
    audio.rows.erase(audio.rows.begin()+1,audio.rows.end());
    if(!touchControls)audio.rows.insert(audio.rows.begin(),
        {"StorylandGameAudio_MI","GAME AUDIO","HOOK_STORYLAND_GAME_AUDIO",toggle});
    auto& display=sections[2].rows;
    display.erase(std::remove_if(display.begin(),display.end(),[](const auto& row) {
        return row.hook=="HOOK_RADAR_MODE";
    }),display.end());
    auto& advanced=sections[3];
    advanced.rows.insert(advanced.rows.end()-1,{"StorylandFrameRate_MI","FRAME RATE",
        "HOOK_STORYLAND_FRAME_MODE",{"30 FPS","60 FPS","60 FPS + 120 HZ"}});
    advanced.help="SMOOTH EDGES AND FILTERING: PS2, PC, NEO AND AERO.";
    return sections;
}

class StorylandRetailSettingsMenu {
public:
    void reset() {
        frontendState={};sourceIdentity.clear();authoredIdentity=nullptr;
        initialized=false;closing=false;
    }
    const StorylandFrontend& frontend() const { return frontendState; }

    bool back() {
        if(!initialized||storylandIsVcsSettingsRoot(frontendState.activePage))return false;
        const auto page=frontendState.pages.find(frontendState.activePage);
        if(page==frontendState.pages.end())return false;
        for(const auto& element:page->second.elements) {
            const auto trigger=element.triggers.find("TRIGGER_CANCEL_PRESSED");
            if(trigger==element.triggers.end())continue;
            for(const auto& action:trigger->second)
                if(storylandVcsSettingsAction(frontendState,action))return true;
        }
        return false;
    }

    bool draw(const StorylandRetailSettingsServices& services,
            const StorylandRetailHudAssets* artwork,
            const std::function<void(uint16_t)>& sound={}) {
        if(!initialized||sourceIdentity!=services.sourcePaths||authoredIdentity!=services.authoredFrontend) {
            frontendState={};
            sourceIdentity=services.sourcePaths;
            authoredIdentity=services.authoredFrontend;
            if(services.authoredFrontend)frontendState=*services.authoredFrontend;
            else if(!services.sourcePaths.empty())frontendState.loadFromGamePaths(services.sourcePaths);
            const bool prepared=storylandPrepareVcsSettingsPages(frontendState,services.sections);
            frontendState.activePage="STORYLAND_SETTINGS_PAGE";
            const auto page=frontendState.pages.find(frontendState.activePage);
            frontendState.highlighted=page==frontendState.pages.end()?std::string{}:page->second.initial;
            frontendState.masterFocus=false;
            if(prepared)frontendState.error.clear();
            initialized=true;
        }
        closing=false;
        const auto dispatch=[&](const StorylandFrontendAction& action,const StorylandFrontendElement& element) {
            if(action.name=="ACTION_STORYLAND_SETTINGS_CLOSE")closing=true;
            else if(storylandVcsSettingsAction(frontendState,action)) {}
            else if(services.action)services.action(action,element);
        };
        const auto trigger=[&](const char* event,uint16_t eventSound) {
            if(frontendState.trigger(event,dispatch)&&sound)sound(eventSound);
        };
        const bool modal=!services.inputEnabled||ImGui::GetIO().WantTextInput||
            (ImGui::GetCurrentContext()->CurrentItemFlags&ImGuiItemFlags_Disabled)!=0||
            ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
        if(!modal) {
            struct Key { ImGuiKey keyboard,controller;const char* event;bool repeat; };
            const std::array<Key,5> keys={{
                {ImGuiKey_UpArrow,ImGuiKey_GamepadDpadUp,"TRIGGER_UP_PRESSED",true},
                {ImGuiKey_DownArrow,ImGuiKey_GamepadDpadDown,"TRIGGER_DOWN_PRESSED",true},
                {ImGuiKey_LeftArrow,ImGuiKey_GamepadDpadLeft,"TRIGGER_LEFT_PRESSED",true},
                {ImGuiKey_RightArrow,ImGuiKey_GamepadDpadRight,"TRIGGER_RIGHT_PRESSED",true},
                {ImGuiKey_Enter,ImGuiKey_GamepadFaceDown,"TRIGGER_OK_PRESSED",false}
            }};
            for(size_t index=0;index<keys.size();++index) {
                const auto& key=keys[index];
                if(ImGui::IsKeyPressed(key.keyboard,key.repeat)||ImGui::IsKeyPressed(key.controller,key.repeat)) {
                    trigger(key.event,index==4?198:197);
                    break;
                }
            }
            if(ImGui::IsKeyPressed(ImGuiKey_Backspace,false))trigger("TRIGGER_CANCEL_PRESSED",196);
        }
        const ImVec2 screen=ImGui::GetIO().DisplaySize;
        auto* draw=ImGui::GetBackgroundDrawList();
        draw->AddRectFilled(ImVec2(0,0),screen,IM_COL32_BLACK);
        const float scale=std::min(screen.x/480.0f,screen.y/272.0f);
        if(scale<=0)return closing;
        const ImVec2 origin((screen.x-480.0f*scale)*.5f,(screen.y-272.0f*scale)*.5f);
        const ImVec2 limit(origin.x+480.0f*scale,origin.y+272.0f*scale);
        draw->PushClipRect(origin,limit,true);
        const bool backgroundReady=storylandDrawRetailFrontendBackground(draw,artwork,origin,limit);
        const auto position=[&](float x,float y) {return ImVec2(origin.x+x*scale,origin.y+y*scale);};
        const auto text=[&](const StorylandFrontendElement& element,const std::string& caption,
                float x,float y,ImU32 color,bool selected=false) {
            static constexpr const char* fonts[]={"fancytext","gametext","bigtext","pagertext"};
            const auto* font=storylandRetailFrontendFont(artwork,fonts[std::clamp(element.font,0,3)]);
            float lineHeight=32.0f;
            if(artwork) {
                const auto metrics=artwork->fonts.find(font);
                if(metrics!=artwork->fonts.end())lineHeight=float(metrics->second.height);
            }
            StorylandTextLayout layout;
            layout.horizontalScale=element.scaleX/std::max(.01f,element.scaleY);
            layout.rightAligned=element.horizontal==2;
            const float height=lineHeight*element.scaleY*scale;
            const float width=std::max(1.0f,element.width*scale);
            const auto measured=storylandMeasurePlayTestText(artwork,caption.c_str(),height,0,font,&layout);
            if(measured.x>width)layout.horizontalScale*=width/measured.x;
            const bool centered=element.horizontal==1;
            const float anchor=x+(centered?element.width*.5f:element.horizontal==2?element.width:0);
            const auto at=position(anchor,y);
            if(selected)storylandDrawUiGlow(at,ImVec2(scale,scale),color,[&](ImVec2 point,ImU32 tint) {
                storylandDrawPlayTestText(draw,artwork,point,tint,caption.c_str(),height,0,font,centered,&layout);
            });
            storylandDrawPlayTestText(draw,artwork,at,color,caption.c_str(),height,0,font,centered,&layout);
        };
        const auto found=frontendState.pages.find(frontendState.activePage);
        if(found!=frontendState.pages.end()) {
            const auto page=found->second;
            for(const auto& element:page.elements) {
                if(element.custom=="STORYLAND_SETTINGS_HELP")continue;
                if(element.type=="IMAGE_MENU_ITEM") {
                    auto name=element.texture;
                    std::transform(name.begin(),name.end(),name.begin(),[](unsigned char value) {
                        return char(std::tolower(value));
                    });
                    auto texture=storylandRetailSpriteTexture(artwork,"retail:"+name);
                    if(!texture)texture=storylandRetailSpriteTexture(artwork,name);
                    if(texture)draw->AddImage(texture,position(element.x,element.y),
                        position(element.x+element.width,element.y+element.height));
                    continue;
                }
                const bool interactive=!element.triggers.empty();
                const float left=element.x+std::min(0.0f,element.labelX);
                const float right=element.x+element.width;
                const float bottom=element.y+std::max(18.0f,element.height);
                const bool hovered=interactive&&!modal&&ImGui::IsMouseHoveringRect(
                    position(left,element.y-2),position(right,bottom),false);
                if(hovered) {
                    const auto& io=ImGui::GetIO();
                    if((io.MouseDelta.x!=0||io.MouseDelta.y!=0)&&frontendState.highlighted!=element.name) {
                        frontendState.highlighted=element.name;
                        if(sound)sound(197);
                    }
                    if(ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        frontendState.highlighted=element.name;
                        const float mouseX=(io.MousePos.x-origin.x)/scale;
                        const bool decrease=!element.label.empty()&&mouseX>=element.x&&
                            mouseX<element.x+element.width*.35f;
                        trigger(decrease?"TRIGGER_LEFT_PRESSED":"TRIGGER_OK_PRESSED",198);
                    }else if(ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                        frontendState.highlighted=element.name;
                        trigger("TRIGGER_LEFT_PRESSED",197);
                    }
                }
                const bool selected=interactive&&frontendState.highlighted==element.name;
                const ImU32 color=selected?element.highlightColor:element.color;
                if(element.type=="SLIDER_MENU_ITEM") {
                    const int value=services.value?services.value(element):element.minimum;
                    const int count=std::max(1,(element.maximum-element.minimum)/std::max(1,element.step));
                    const float fraction=std::clamp(float(value-element.minimum)/
                        float(std::max(1,element.maximum-element.minimum)),0.0f,1.0f);
                    for(int segment=0;segment<count;++segment) {
                        const float x=element.x+float(segment)*element.width/count;
                        const float height=4+8*float(segment+1)/count;
                        draw->AddRectFilled(position(x,element.y+12-height),
                            position(x+element.width/count-2,element.y+12),
                            float(segment)/count<fraction?color:IM_COL32(65,65,65,255));
                    }
                }else if(!element.states.empty()) {
                    const int value=element.states.size()>1&&services.value?services.value(element):0;
                    const auto& caption=element.states[size_t(std::clamp(value,0,int(element.states.size())-1))];
                    text(element,caption,element.x,element.y,color,selected);
                }
                if(!element.label.empty()) {
                    auto label=element;
                    label.horizontal=0;
                    label.width=element.labelX<0?-element.labelX-12:element.width;
                    text(label,element.label,element.x+element.labelX,element.y+element.labelY,color,selected);
                }
            }
        }
        std::string help=services.status?services.status():std::string{};
        if(help.empty())help=frontendState.error;
        if(help.empty())for(const auto& section:services.sections)
            if(frontendState.activePage==storylandVcsSettingsPageName(section.name))help=section.help;
        if(help.empty()&&!backgroundReady)help="The original game menu artwork is unavailable.";
        const auto* bodyFont=storylandRetailFrontendFont(artwork);
        if(!artwork||!artwork->fonts.count(bodyFont)||!artwork->sprites.count(bodyFont))
            help="The original game menu font is unavailable.";
        StorylandFrontendElement footer;
        footer.font=1;footer.width=408;footer.scaleX=.26f;footer.scaleY=.28f;
        if(!help.empty())text(footer,help,36,233,IM_COL32_WHITE);
        footer.scaleX=.25f;footer.scaleY=.29f;
        text(footer,"ARROWS / D-PAD: MOVE   ENTER / A: SELECT   ESC / B: BACK",36,258,IM_COL32_WHITE);
        draw->PopClipRect();
        return closing;
    }

private:
    StorylandFrontend frontendState;
    std::vector<std::filesystem::path> sourceIdentity;
    const StorylandFrontend* authoredIdentity=nullptr;
    bool initialized=false,closing=false;
};
