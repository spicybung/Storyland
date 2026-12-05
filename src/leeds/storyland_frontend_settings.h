#pragma once

#include "src/leeds/leeds_frontend.h"

#include <utility>

struct StorylandFrontendSettingsRow {
    std::string name,label,hook;
    std::vector<std::string> states;
    int minimum=0,maximum=0,step=1;
    bool slider=false;
    std::string action{};
};

struct StorylandFrontendSettingsSection {
    std::string name,label;
    std::vector<StorylandFrontendSettingsRow> rows;
    std::string help;
};

inline std::string storylandSettingsUppercase(std::string text) {
    for(char& character:text)
        if(character>='a'&&character<='z')character=char(character-'a'+'A');
    return text;
}

inline const char* storylandVcsMainMenuLabel(const std::string& key) {
    if(key=="STORYLAND_SETTINGS")return "SETTINGS";
    if(key=="STORYLAND_EXIT")return "EXIT GAME";
    return nullptr;
}

inline bool storylandIsVcsSettingsRoot(const std::string& page) {
    return page=="STORYLAND_SETTINGS_PAGE";
}

inline bool storylandIsVcsSettingsPage(const std::string& page) {
    const std::string prefix="STORYLAND_SETTINGS_";
    const std::string suffix="_PAGE";
    return storylandIsVcsSettingsRoot(page)||
        (page.size()>prefix.size()+suffix.size()&&page.compare(0,prefix.size(),prefix)==0&&
         page.compare(page.size()-suffix.size(),suffix.size(),suffix)==0);
}

inline std::string storylandVcsSettingsPageName(const std::string& section) {
    return "STORYLAND_SETTINGS_"+section+"_PAGE";
}

inline std::string storylandVcsSettingsSectionItem(const std::string& section) {
    return "StorylandSettingsSection_"+section+"_MI";
}

inline std::vector<StorylandFrontendSettingsSection> storylandVcsSettingsSections(
        const std::vector<std::string>& shaderNames) {
    const std::vector<std::string> toggle={"OFF","ON"};
    std::vector<StorylandFrontendSettingsSection> sections={
        {"CONTROLLER","CONTROLLER",{
            {"StorylandInvertLook_MI","INVERT LOOK","HOOK_PAD_INVERT_LOOK",toggle},
            {"StorylandVibration_MI","VIBRATION","HOOK_VIBRATION_MODE",toggle}
        },"LEFT / RIGHT: CHANGE     ENTER: SELECT"},
        {"AUDIO","AUDIO",{
            {"StorylandAudioStyle_MI","AUDIO STYLE","HOOK_STORYLAND_AUDIO_STYLE",{"PC (ENHANCED)","PS2","PSP"}},
            {"StorylandMusicVolume_MI","MUSIC VOLUME","HOOK_MUSIC_VOLUME",{},0,100,5,true},
            {"StorylandSoundVolume_MI","SOUND VOLUME","HOOK_SFX_VOLUME",{},0,100,5,true}
        },"LEFT / RIGHT: CHANGE     ENTER: SELECT"},
        {"DISPLAY","DISPLAY",{
            {"StorylandAspectRatio_MI","ASPECT RATIO","HOOK_STORYLAND_ASPECT_RATIO",{"AUTO","4:3","16:9","16:10","21:9"}},
            {"StorylandHud_MI","HUD","HOOK_HUD_MODE",toggle},
            {"StorylandSubtitles_MI","SUBTITLES","HOOK_SHOW_SUBTITLES",toggle},
            {"StorylandMinimap_MI","MINIMAP","HOOK_RADAR_MODE",{"MAP AND MARKERS","MARKERS ONLY","OFF"}},
            {"StorylandTrails_MI","TRAILS","HOOK_TRAILS",toggle},
            {"StorylandMissionRoutes_MI","MISSION ROUTES","HOOK_STORYLAND_MISSION_ROUTES",toggle}
        },{}},
        {"ADVANCED","ADVANCED",{
            {"StorylandShader_MI","SHADER","HOOK_STORYLAND_SHADER",shaderNames},
            {"StorylandSmoothEdges_MI","SMOOTH EDGES","HOOK_STORYLAND_FXAA",toggle},
            {"StorylandTextureFilter_MI","SHARPER ANGLED TEXTURES","HOOK_STORYLAND_ANISOTROPY",{"OFF","16X"}},
            {"StorylandFrameLimiter_MI","DISABLE FRAME LIMITER","HOOK_STORYLAND_FRAME_LIMITER",toggle}
        },"LEFT / RIGHT: CHANGE     ENTER: SELECT"}
    };
    if(shaderNames.empty())sections.back().rows.erase(sections.back().rows.begin());
    return sections;
}

inline bool storylandPrepareVcsSettingsPages(StorylandFrontend& frontend,
        const std::vector<StorylandFrontendSettingsSection>& sections) {
    if(sections.empty()||sections.size()>7) {
        frontend.error="Settings needs one to seven categories.";
        return false;
    }
    std::set<std::string> sectionNames;
    for(const auto& section:sections) {
        const bool validName=!section.name.empty()&&
            std::all_of(section.name.begin(),section.name.end(),[](unsigned char character) {
                return (character>='A'&&character<='Z')||
                    (character>='0'&&character<='9')||character=='_';
            });
        if(!validName||!sectionNames.insert(section.name).second||section.rows.size()>7) {
            frontend.error="Settings categories need unique names and at most seven options.";
            return false;
        }
        std::set<std::string> rowNames;
        for(const auto& row:section.rows) {
            if(row.name.empty()||row.name=="StorylandSettingsBack_MI"||
               row.name=="StorylandSettingsTitle_MI"||row.name=="StorylandSettingsHelp_MI"||
               !rowNames.insert(row.name).second||
               (row.slider&&(row.minimum>row.maximum||row.step<=0))) {
                frontend.error="A settings option has an invalid name or value range.";
                return false;
            }
        }
    }

    StorylandFrontendElement style;
    style.type="TEXT_MENU_ITEM";
    style.font=1;
    style.scaleX=.42f;style.scaleY=.55f;
    style.color=0xffffffffu;style.highlightColor=0xffd7b4ffu;
    StorylandFrontendPage source;
    const auto original=frontend.pages.find(frontend.pspLayout?"GAME_PAGE":"LOAD_PAGE");
    if(original!=frontend.pages.end()) {
        source=original->second;
        const StorylandFrontendElement* button=nullptr;
        for(const auto& element:source.elements) {
            if(element.name=="DeleteGame_MI") {button=&element;break;}
            if(!button&&element.type!="IMAGE_MENU_ITEM"&&!element.states.empty()&&
               !element.triggers.empty())button=&element;
        }
        if(button)style=*button;
    }
    style.type="TEXT_MENU_ITEM";
    style.name.clear();style.hook="HOOK_NONE";style.label.clear();
    style.textureDictionary.clear();style.texture.clear();style.custom.clear();
    style.states.clear();style.triggers.clear();
    style.minimum=0;style.maximum=0;style.step=1;
    style.labelX=0;style.labelY=0;style.labelAlignment=0;
    style.horizontal=0;style.vertical=1;
    style.width=408;style.height=22;

    const auto pageWithTitle=[&](const std::string& name,const std::string& title) {
        StorylandFrontendPage page;
        page.name=name;page.width=480;page.height=272;
        for(auto image:source.elements) {
            if(image.type!="IMAGE_MENU_ITEM")continue;
            image.triggers.clear();
            page.elements.push_back(std::move(image));
        }
        auto heading=style;
        heading.name="StorylandSettingsTitle_MI";
        heading.x=36;heading.y=25;
        heading.states={storylandSettingsUppercase(title)};
        page.elements.push_back(std::move(heading));
        return page;
    };
    const auto connect=[&](StorylandFrontendPage& page,
            const std::vector<std::string>& choices,const StorylandFrontendAction& back) {
        page.initial=choices.front();
        for(size_t index=0;index<choices.size();++index) {
            for(auto& element:page.elements) {
                if(element.name!=choices[index])continue;
                element.triggers["TRIGGER_UP_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME",
                    choices[(index+choices.size()-1)%choices.size()]}};
                element.triggers["TRIGGER_DOWN_PRESSED"]={{"ACTION_HIGHLIGHT_ELEMENT_BY_NAME",
                    choices[(index+1)%choices.size()]}};
                element.triggers["TRIGGER_CANCEL_PRESSED"]={back};
                break;
            }
        }
    };
    const auto addBack=[&](StorylandFrontendPage& page,size_t row,
            const StorylandFrontendAction& action,std::vector<std::string>& choices,float top=60) {
        auto element=style;
        element.name="StorylandSettingsBack_MI";
        element.x=36;element.y=top+float(row)*22;
        element.states={"BACK"};
        element.triggers["TRIGGER_OK_PRESSED"]={action};
        choices.push_back(element.name);
        page.elements.push_back(std::move(element));
    };
    std::map<std::string,StorylandFrontendPage> built;
    auto root=pageWithTitle("STORYLAND_SETTINGS_PAGE","SETTINGS");
    std::vector<std::string> rootChoices;
    for(size_t sectionIndex=0;sectionIndex<sections.size();++sectionIndex) {
        const auto& section=sections[sectionIndex];
        auto category=style;
        category.name=storylandVcsSettingsSectionItem(section.name);
        category.x=36;category.y=60+float(sectionIndex)*22;
        category.states={storylandSettingsUppercase(section.label)};
        category.triggers["TRIGGER_OK_PRESSED"]={{"ACTION_STORYLAND_SETTINGS_PAGE",section.name}};
        rootChoices.push_back(category.name);
        root.elements.push_back(std::move(category));

        auto page=pageWithTitle(storylandVcsSettingsPageName(section.name),section.label);
        std::vector<std::string> choices;
        const float rowTop=section.rows.size()>6?54.0f:60.0f;
        for(size_t rowIndex=0;rowIndex<section.rows.size();++rowIndex) {
            const auto& row=section.rows[rowIndex];
            auto element=style;
            element.name=row.name;
            element.y=rowTop+float(rowIndex)*22;
            element.hook=row.hook.empty()?"HOOK_NONE":row.hook;
            if(row.slider||!row.states.empty()) {
                element.type=row.slider?"SLIDER_MENU_ITEM":"TEXT_MENU_ITEM";
                element.x=270;element.width=174;element.horizontal=2;
                element.label=storylandSettingsUppercase(row.label);
                element.labelX=-234;
                element.states=row.states;
                for(auto& state:element.states)state=storylandSettingsUppercase(std::move(state));
                element.minimum=row.minimum;element.maximum=row.maximum;element.step=row.step;
                element.triggers["TRIGGER_LEFT_PRESSED"]={{"ACTION_PREV_MENU_STATE",element.name}};
                element.triggers["TRIGGER_RIGHT_PRESSED"]={{"ACTION_NEXT_MENU_STATE",element.name}};
                element.triggers["TRIGGER_OK_PRESSED"]={{"ACTION_NEXT_MENU_STATE",element.name}};
            } else {
                element.x=36;
                element.states={storylandSettingsUppercase(row.label)};
                if(!row.action.empty())element.triggers["TRIGGER_OK_PRESSED"]={{row.action,{}}};
            }
            choices.push_back(element.name);
            page.elements.push_back(std::move(element));
        }
        const StorylandFrontendAction back{"ACTION_STORYLAND_SETTINGS_BACK",section.name};
        addBack(page,section.rows.size(),back,choices,rowTop);
        connect(page,choices,back);
        if(!section.help.empty()) {
            auto help=style;
            help.name="StorylandSettingsHelp_MI";
            help.custom="STORYLAND_SETTINGS_HELP";
            help.x=36;help.y=section.rows.size()>6?234.0f:229.0f;help.height=14;
            help.scaleX=.25f;help.scaleY=.30f;
            help.states={storylandSettingsUppercase(section.help)};
            page.elements.push_back(std::move(help));
        }
        built.emplace(page.name,std::move(page));
    }
    const StorylandFrontendAction close{"ACTION_STORYLAND_SETTINGS_CLOSE",{}};
    addBack(root,sections.size(),close,rootChoices);
    connect(root,rootChoices,close);
    built.emplace(root.name,std::move(root));
    for(auto& entry:built)frontend.pages[entry.first]=std::move(entry.second);
    frontend.error.clear();
    return true;
}

inline bool storylandVcsSettingsAction(StorylandFrontend& frontend,
        const StorylandFrontendAction& action) {
    const bool enter=action.name=="ACTION_STORYLAND_SETTINGS_PAGE";
    const bool back=action.name=="ACTION_STORYLAND_SETTINGS_BACK";
    if(!enter&&!back)return false;
    const std::string target=enter?storylandVcsSettingsPageName(action.parameter):
        "STORYLAND_SETTINGS_PAGE";
    const auto page=frontend.pages.find(target);
    if(page==frontend.pages.end()) {
        frontend.error="Settings page not found: "+target;
        return true;
    }
    std::string selection=enter?page->second.initial:storylandVcsSettingsSectionItem(action.parameter);
    if(std::none_of(page->second.elements.begin(),page->second.elements.end(),
        [&](const StorylandFrontendElement& element){return element.name==selection;}))
        selection=page->second.initial;
    frontend.activePage=target;
    frontend.highlighted=std::move(selection);
    frontend.masterFocus=false;
    frontend.error.clear();
    return true;
}
