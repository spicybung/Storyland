#pragma once
#include "src/storyland/storyland_gxt.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <string_view>

struct StorylandLcsPspLanguage {
    const char* filename;
    const char* menuKey;
};

inline constexpr std::array<StorylandLcsPspLanguage,5> storylandLcsPspLanguages={{
    {"ENGLISH.GXT","FEL_ENG"},{"FRENCH.GXT","FEL_FRE"},{"GERMAN.GXT","FEL_GER"},
    {"ITALIAN.GXT","FEL_ITA"},{"SPANISH.GXT","FEL_SPA"}
}};

inline int storylandLcsPspStoredLanguage(const std::filesystem::path& directory) {
    std::ifstream input(directory/"lcs_psp_game_language.cfg");
    std::string file;
    if(input>>file)for(size_t i=0;i<storylandLcsPspLanguages.size();++i)
        if(file==storylandLcsPspLanguages[i].filename)return int(i);
    return -1;
}

inline bool storylandLcsPspLoadLanguage(int index,const std::filesystem::path& file,
        const std::filesystem::path& directory,bool remember,StorylandGxtFile& text,std::string& error) {
    if(index<0||size_t(index)>=storylandLcsPspLanguages.size())return false;
    StorylandGxtFile next;
    if(file.empty()||!next.loadFromFile(file.wstring(),error)||next.family()!="LCS") {
        error=std::string("Could not load the LCS text file ")+storylandLcsPspLanguages[size_t(index)].filename+".";
        return false;
    }
    if(remember) {
        std::error_code ec;
        std::filesystem::create_directories(directory,ec);
        std::ofstream output(directory/"lcs_psp_game_language.cfg");
        output<<storylandLcsPspLanguages[size_t(index)].filename<<'\n';
        output.close();
        if(ec||!output){error="Could not save the LCS game language.";return false;}
    }
    text=std::move(next);
    error.clear();
    return true;
}

// These keys are present in MAIN on the LCS PSP disc.
inline const char* storylandLcsPspMenuKey(std::string_view caption) {
    static constexpr std::pair<std::string_view,const char*> keys[]={
        {"MAIN MENU","FEH_LOA"},{"PAUSED","PAUSED"},{"New Game","FES_NGA"},
        {"Load Game","FES_LOA"},{"LOAD GAME","FES_LOA"},{"Delete Game","FES_DGA"},
        {"DELETE GAME","FES_DGA"},{"Save Game","FESZ_SA"},{"SAVE GAME","FESZ_SA"},
        {"Resume","FEI_RES"},{"Map","FEB_MAP"},{"MAP","FEH_MAP"},{"Stats","FEB_STA"},
        {"STATS","FEH_STA"},{"Briefs","FEB_BRI"},{"BRIEFS","FEH_BRI"},{"Back","FEI_BAC"},{"Cancel","FES_CAN"},{"Confirm","FEM_YES"},
        {"CONFIRM","FEI_SEL"},{"Settings","GAMSET"},{"SETTINGS","GAMSET"},{"Exit Game","FESZ_QU"},
        {"Language","FEB_LAN"},{"LANGUAGE","FEH_LAN"},
        {"Arrows/D-pad: Move","FEI_NAV"},{"Enter/A: Select","FEI_SEL"},{"Esc/B: Back","FEI_BAC"},
        {"Start a new game? Unsaved progress will be lost.","FESZ_QR"},
        {"Load this save? Unsaved progress will be lost.","FESZ_QL"},
        {"Replace the saved game in this slot?","FESZ_QO"},
        {"Delete this saved game? This cannot be undone.","FESZ_QD"}
    };
    for(const auto& entry:keys)if(entry.first==caption)return entry.second;
    return nullptr;
}
