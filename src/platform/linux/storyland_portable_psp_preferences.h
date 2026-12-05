#pragma once

#include "src/re/reVCS/frontend/PSPMenuSettings.h"
#include <filesystem>
#include <fstream>
#include <string>

struct StorylandPortablePspPreferences : StorylandVcsPspMenuSettings {
    int music=musicVolume, effects=sfxVolume, radar=0, station=0;
    bool invertLook=true, customTracks=false;
    std::filesystem::path file;

    void load(const std::filesystem::path& directory) {
        const auto path=directory/"psp_frontend.cfg";
        if(file==path)return;
        *this={};
        file=path;
        std::ifstream input(path);
        std::string key;
        int value=0;
        while(input>>key>>value) {
            if(key=="brightness")brightness=std::clamp(value,128,384);
            else if(key=="music")music=std::clamp(value,0,127);
            else if(key=="effects")effects=std::clamp(value,0,127);
            else if(key=="radar")radar=std::clamp(value,0,2);
            else if(key=="station")station=std::clamp(value,0,9);
            else if(key=="padSetup")padSetup=std::clamp(value,0,1);
            else if(key=="viewOnFoot")viewOnFoot=value!=0;
            else if(key=="swapDirections")swapAnalogueAndDpad=value!=0;
            else if(key=="invertLook")invertLook=value!=0;
            else if(key=="customTracks")customTracks=value!=0;
        }
    }
    bool save() const {
        if(file.empty())return false;
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(),ec);
        if(ec)return false;
        std::ofstream out(file);
        out<<"brightness "<<brightness<<"\nmusic "<<music<<"\neffects "<<effects
           <<"\nradar "<<radar<<"\nstation "<<station<<"\npadSetup "<<padSetup
           <<"\nviewOnFoot "<<viewOnFoot<<"\nswapDirections "<<swapAnalogueAndDpad
           <<"\ninvertLook "<<invertLook<<"\ncustomTracks "<<customTracks<<'\n';
        out.close();
        return bool(out);
    }
};
