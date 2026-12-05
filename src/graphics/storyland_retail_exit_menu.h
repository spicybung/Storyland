#pragma once

#include "src/graphics/storyland_frontend_widgets.h"
#include "src/leeds/storyland_frontend_exit_page.h"
#include "src/storyland/storyland_ui_glow.h"
#include "imgui_internal.h"
#include <array>
#include <functional>

enum class StorylandRetailExitResult { None, Cancel, Exit };

class StorylandRetailExitMenu {
public:
    void reset() { frontend={};initialized=false;inputArmed=false; }

    StorylandRetailExitResult draw(const StorylandRetailHudAssets* artwork,
            const StorylandFrontend* authored,const std::vector<std::filesystem::path>& sources,
            bool inputEnabled,const std::function<void(uint16_t)>& sound) {
        if(!initialized) {
            if(authored)frontend=*authored;
            else if(!sources.empty())frontend.loadFromGamePaths(sources);
            storylandPrepareVcsExitPage(frontend);
            frontend.activePage="STORYLAND_EXIT_PAGE";
            frontend.highlighted="No";frontend.masterFocus=false;
            initialized=true;
        }
        StorylandRetailExitResult result=StorylandRetailExitResult::None;
        const auto dispatch=[&](const StorylandFrontendAction& action,const StorylandFrontendElement&) {
            if(action.name=="ACTION_STORYLAND_EXIT_GAME_CONFIRMED")result=StorylandRetailExitResult::Exit;
            if(action.name=="ACTION_STORYLAND_EXIT_GAME_CANCELLED")result=StorylandRetailExitResult::Cancel;
        };
        const auto trigger=[&](const char* event,uint16_t eventSound) {
            if(frontend.trigger(event,dispatch)&&sound)sound(eventSound);
        };
        const bool modal=!inputEnabled||ImGui::GetIO().WantTextInput||
            (ImGui::GetCurrentContext()->CurrentItemFlags&ImGuiItemFlags_Disabled)!=0||
            ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId);
        const bool held=ImGui::IsKeyDown(ImGuiKey_Enter)||ImGui::IsKeyDown(ImGuiKey_KeypadEnter)||
            ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown)||ImGui::IsKeyDown(ImGuiKey_Backspace)||
            ImGui::IsMouseDown(ImGuiMouseButton_Left);
        if(modal)inputArmed=false;
        else if(!inputArmed&&!held)inputArmed=true;
        if(inputArmed&&!modal) {
            struct Key {ImGuiKey keyboard,controller;const char* event;};
            const std::array<Key,4> directions={{
                {ImGuiKey_UpArrow,ImGuiKey_GamepadDpadUp,"TRIGGER_UP_PRESSED"},
                {ImGuiKey_DownArrow,ImGuiKey_GamepadDpadDown,"TRIGGER_DOWN_PRESSED"},
                {ImGuiKey_LeftArrow,ImGuiKey_GamepadDpadLeft,"TRIGGER_LEFT_PRESSED"},
                {ImGuiKey_RightArrow,ImGuiKey_GamepadDpadRight,"TRIGGER_RIGHT_PRESSED"}
            }};
            for(const auto& key:directions)
                if(ImGui::IsKeyPressed(key.keyboard,true)||ImGui::IsKeyPressed(key.controller,true)) {
                    trigger(key.event,197);break;
                }
            if(ImGui::IsKeyPressed(ImGuiKey_Backspace,false))trigger("TRIGGER_CANCEL_PRESSED",196);
            else if(ImGui::IsKeyPressed(ImGuiKey_Enter,false)||
                    ImGui::IsKeyPressed(ImGuiKey_KeypadEnter,false)||
                    ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown,false))trigger("TRIGGER_OK_PRESSED",198);
        }
        const ImVec2 screen=ImGui::GetIO().DisplaySize;
        auto* draw=ImGui::GetBackgroundDrawList();
        draw->AddRectFilled(ImVec2(0,0),screen,IM_COL32_BLACK);
        const float scale=std::min(screen.x/480.0f,screen.y/272.0f);
        if(scale<=0)return result;
        const ImVec2 origin((screen.x-480.0f*scale)*.5f,(screen.y-272.0f*scale)*.5f);
        const auto position=[&](float x,float y) {return ImVec2(origin.x+x*scale,origin.y+y*scale);};
        draw->PushClipRect(origin,position(480,272),true);
        storylandDrawRetailFrontendBackground(draw,artwork,origin,position(480,272));
        for(const auto& element:frontend.pages.at("STORYLAND_EXIT_PAGE").elements) {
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
            if(element.states.empty())continue;
            const bool interactive=!element.triggers.empty();
            const bool hovered=inputArmed&&!modal&&interactive&&ImGui::IsMouseHoveringRect(
                position(element.x,element.y),position(element.x+element.width,
                    element.y+std::min(element.height,22.0f)),false);
            if(hovered) {
                const auto& io=ImGui::GetIO();
                if((io.MouseDelta.x!=0||io.MouseDelta.y!=0)&&frontend.highlighted!=element.name) {
                    frontend.highlighted=element.name;
                    if(sound)sound(197);
                }
                if(result==StorylandRetailExitResult::None&&ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    frontend.highlighted=element.name;
                    trigger("TRIGGER_OK_PRESSED",198);
                }
            }
            static constexpr const char* fonts[]={"fancytext","gametext","bigtext","pagertext"};
            const char* font=storylandRetailFrontendFont(artwork,fonts[std::clamp(element.font,0,3)]);
            float lineHeight=32.0f;
            if(artwork) {
                const auto metrics=artwork->fonts.find(font);
                if(metrics!=artwork->fonts.end())lineHeight=float(metrics->second.height);
            }
            StorylandTextLayout layout;
            layout.horizontalScale=element.scaleX/std::max(.01f,element.scaleY);
            layout.rightAligned=element.horizontal==2;
            const bool centered=element.horizontal==1;
            const float anchor=element.x+(centered?element.width*.5f:element.horizontal==2?element.width:0);
            const ImVec2 at=position(anchor,element.y);
            const float height=lineHeight*element.scaleY*scale;
            const bool selected=interactive&&frontend.highlighted==element.name;
            const ImU32 color=selected?element.highlightColor:element.color;
            const char* caption=element.states.front().c_str();
            if(selected)storylandDrawUiGlow(at,ImVec2(scale,scale),color,[&](ImVec2 point,ImU32 tint) {
                storylandDrawPlayTestText(draw,artwork,point,tint,caption,height,
                    element.width*scale,font,centered,&layout);
            });
            storylandDrawPlayTestText(draw,artwork,at,color,caption,height,
                element.width*scale,font,centered,&layout);
        }
        draw->PopClipRect();
        return result;
    }

private:
    StorylandFrontend frontend;
    bool initialized=false,inputArmed=false;
};
