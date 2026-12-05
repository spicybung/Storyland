#pragma once

#include "src/graphics/storyland_game_menu.h"
#include "src/platform/linux/storyland_linux_session.h"
#include "src/platform/linux/storyland_linux_audio.h"
#include "src/storyland/storyland_display_settings.h"
#include "src/storyland/storyland_stats_menu.h"

#include <cmath>

inline void storylandLoadPortablePspPreferences(StorylandLinuxSession& session,
        StorylandDisplaySettings& display,const std::filesystem::path& directory) {
    if(!session.archive.isPsp())return;
    if(!session.vcs()) {
        const int language=storylandLcsPspStoredLanguage(directory);
        if(language>=0) {
            std::string error;
            session.selectLcsPspLanguage(language,directory,false,error);
        }
        return;
    }
    session.pspPreferences.load(directory);
    std::error_code ec;
    if(!std::filesystem::exists(directory/"display.cfg",ec)&&!ec)display.subtitles=false;
}

inline void storylandBindPortablePspMenu(StorylandGameMenuServices& services,
        StorylandLinuxSession& session,StorylandLinuxAudio& audio,StorylandDisplaySettings& display,
        const std::filesystem::path& directory,std::string& error) {
    services.vcsPsp=services.loaded&&session.vcs()&&session.archive.isPsp();
    if(!services.vcsPsp) {
        if(services.loaded&&!session.vcs()&&session.archive.isPsp()) {
            services.lcsPspText=[&session](const char* key) {
                return session.translateMissionText(key,"MAIN");
            };
            services.lcsPspBriefs=[&session]() {
                std::vector<std::string> rows;
                const auto translate=[&session](const std::string& key,const std::string& table) {
                    return session.translateMissionText(key,table);
                };
                for(const auto& message:session.environment.lcsPreviousBriefs)
                    rows.push_back(storylandFormatLcsMessage(message,translate));
                return rows;
            };
            services.chooseLcsPspLanguage=[&session,directory](int index,std::string& message) {
                return session.selectLcsPspLanguage(index,directory,true,message);
            };
        }
        return;
    }
    auto& prefs=session.pspPreferences;
    prefs.load(directory);
    const auto textFile=std::filesystem::path(session.missionGxt.sourcePath()).stem().string();
    std::string language=textFile;
    std::transform(language.begin(),language.end(),language.begin(),[](unsigned char c){return char(std::toupper(c));});
    services.pspLanguage=language=="FRENCH"?"FR":language=="ITALIAN"?"IT":
        language=="GERMAN"?"GE":language=="SPANISH"?"SP":"";
    services.pspDisplay.translate=[&session](const std::string& key) {
        return session.translateMissionText(key,"MAIN");
    };
    const auto hostValue=services.retailSettings.value;
    const auto hostAction=services.retailSettings.action;
    const auto nativeHook=[](const std::string& hook) {
        return hook=="HOOK_MUSIC_VOLUME"||hook=="HOOK_SFX_VOLUME"||hook=="HOOK_BRIGHTNESS"||
            hook=="HOOK_HUD_MODE"||hook=="HOOK_SHOW_SUBTITLES"||hook=="HOOK_RADAR_MODE"||
            hook=="HOOK_RADIO_STATION"||hook=="HOOK_USE_CUSTOM_TRACKS"||hook=="HOOK_PAD_SETUP"||
            hook=="HOOK_PAD_VIEW_ONFOOT"||hook=="HOOK_PAD_INVERT_LOOK"||
            hook=="HOOK_PAD_SWAP_ANALOGUE_AND_DPAD";
    };
    services.pspDisplay.value=[&session,&audio,&prefs,&display,hostValue](const StorylandFrontendElement& e) {
        const auto& hook=e.hook;
        if(hook=="HOOK_MUSIC_VOLUME"||hook=="HOOK_SFX_VOLUME") {
            const int volume=hook=="HOOK_MUSIC_VOLUME"?prefs.music:prefs.effects;
            return int(std::lround(double(volume)*std::max(1,e.maximum)/127.0));
        }
        if(hook=="HOOK_BRIGHTNESS")return prefs.brightness;
        if(hook=="HOOK_HUD_MODE")return int(display.showHud);
        if(hook=="HOOK_SHOW_SUBTITLES")return int(display.subtitles);
        if(hook=="HOOK_RADAR_MODE")return prefs.radar;
        if(hook=="HOOK_RADIO_STATION")return prefs.station;
        if(hook=="HOOK_USE_CUSTOM_TRACKS")return audio.hasFrontendUserTracks(session)?int(prefs.customTracks):2;
        if(hook=="HOOK_PAD_SETUP")return prefs.padSetup;
        if(hook=="HOOK_PAD_VIEW_ONFOOT")return int(prefs.viewOnFoot);
        if(hook=="HOOK_PAD_INVERT_LOOK")return int(!prefs.invertLook);
        if(hook=="HOOK_PAD_SWAP_ANALOGUE_AND_DPAD")return int(prefs.swapAnalogueAndDpad);
        return hostValue?hostValue(e):0;
    };
    services.pspDisplay.enabled=[&audio,&session](const StorylandFrontendElement& e) {
        return (e.hook!="HOOK_USE_CUSTOM_TRACKS"&&e.custom!="CUSTOM_ITEM_TRACKS")||
            audio.hasFrontendUserTracks(session);
    };
    const auto value=services.pspDisplay.value;
    services.retailSettings.value=value;
    services.retailSettings.action=[&session,&prefs,&audio,&display,&error,value,hostAction,nativeHook,directory](
            const StorylandFrontendAction& action,const StorylandFrontendElement& e) {
        if(!nativeHook(e.hook)) {
            if(hostAction)hostAction(action,e);
            return;
        }
        int next=0;
        if(!storylandRetailSettingsNextValue(action,e,value(e),next))return;
        const auto& hook=e.hook;
        if(hook=="HOOK_MUSIC_VOLUME"||hook=="HOOK_SFX_VOLUME") {
            const int volume=std::clamp(int(std::lround(double(next)*127/std::max(1,e.maximum))),0,127);
            if(hook=="HOOK_MUSIC_VOLUME")prefs.music=volume;
            else prefs.effects=volume;
        }
        else if(hook=="HOOK_BRIGHTNESS")prefs.brightness=next;
        else if(hook=="HOOK_HUD_MODE"||hook=="HOOK_SHOW_SUBTITLES") {
            if(hook=="HOOK_HUD_MODE")session.runtime.hud=display.showHud=next!=0;
            else session.environment.missionAudioSubtitleEnabled=display.subtitles=next!=0;
            display.save(directory,error);
            return;
        } else if(hook=="HOOK_RADAR_MODE")prefs.radar=next;
        else if(hook=="HOOK_RADIO_STATION"||hook=="HOOK_USE_CUSTOM_TRACKS") {
            if(hook=="HOOK_RADIO_STATION")prefs.station=next;
            else prefs.customTracks=!prefs.customTracks;
            audio.selectFrontendStation(session,prefs.station,prefs.customTracks);
        } else if(hook=="HOOK_PAD_SETUP")prefs.padSetup=next;
        else if(hook=="HOOK_PAD_VIEW_ONFOOT")prefs.viewOnFoot=next!=0;
        else if(hook=="HOOK_PAD_INVERT_LOOK")prefs.invertLook=next==0;
        else if(hook=="HOOK_PAD_SWAP_ANALOGUE_AND_DPAD")prefs.swapAnalogueAndDpad=next!=0;
        else return;
        audio.setFrontendVolumes(prefs.music,prefs.effects);
        if(!prefs.save())error="Could not write PSP menu preferences.";
    };
    services.restorePspDefaults=[&session,&prefs,&audio,&display,&error,directory]() {
        const auto path=prefs.file;
        prefs={};
        prefs.file=path;
        audio.setFrontendVolumes(prefs.music,prefs.effects);
        audio.selectFrontendStation(session,prefs.station,false);
        session.environment.missionAudioSubtitleEnabled=display.subtitles=false;
        session.runtime.hud=display.showHud=true;
        if(!display.save(directory,error))return;
        if(!prefs.save())error="Could not write PSP menu preferences.";
    };
    const auto artwork=services.artwork;
    if(artwork&&artwork->radarGrid>0&&artwork->radarTileSize>0)
        services.toggleMapWaypoint=[artwork,&session]() {
            auto& rt=session.runtime;
            storylandTogglePauseMapWaypoint(rt.pauseMapWaypoint,artwork->radarWorldMinimum,
                artwork->radarTileSize*artwork->radarGrid,rt.pauseMapZoom,rt.pauseMapPanX,
                rt.pauseMapPanY,session.environment.invertedMap);
        };
    services.pspDisplay.map=[&session,artwork](ImVec2 first,ImVec2 last,bool acceptsPointer) {
        storylandDrawPauseMap(ImGui::GetBackgroundDrawList(),session.runtime,session.archive.nativeWorld().paths,session.pedestrians,
            session.playerPosition,session.playerHeading,true,artwork,&session.environment,
            session.environment.invertedMap,first,last,session.active(),acceptsPointer,true);
    };
    services.pspScrollingRows=[&session](const StorylandFrontendElement& e) {
        std::vector<std::string> rows;
        if(e.textSource=="TEXT_SOURCE_BRIEF") {
            for(auto it=session.environment.briefMessages.rbegin();it!=session.environment.briefMessages.rend();++it)
                rows.push_back(session.briefMessageText(*it));
        }else if(e.textSource=="TEXT_SOURCE_STATS_TITLES"||e.textSource=="TEXT_SOURCE_STATS_VALUES") {
            for(const auto& row:storylandStatsMenuRows(session.environment,true)) {
                if(e.textSource=="TEXT_SOURCE_STATS_VALUES")rows.push_back(row.value);
                else {
                    auto label=session.translateMissionText(row.labelKey,"MAIN");
                    rows.push_back(label==row.labelKey?std::string(row.fallback):std::move(label));
                }
            }
        }
        return rows;
    };
    if(!services.active&&services.loadGame) {
        const auto load=services.loadGame;
        const auto resume=services.resume;
        services.loadGame=[load,resume](int slot,std::string& error) {
            if(!load(slot,error))return false;
            if(resume)resume();
            return true;
        };
    }
}
