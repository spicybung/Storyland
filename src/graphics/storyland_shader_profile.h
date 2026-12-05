#pragma once

#include <array>
#include <cstddef>

inline constexpr int StorylandPcShaderProfile = 16;
inline constexpr unsigned StorylandPcShaderCommand = 50191;
inline constexpr int StorylandUltraHighShaderProfile = 19;
inline constexpr int StorylandIvShaderProfile = 20;
inline constexpr unsigned StorylandIvShaderCommand = 50193;
inline constexpr unsigned StorylandUltraHighShaderCommand = 50192;
inline constexpr int StorylandAeroQualityCount = 5;

inline constexpr unsigned storylandAeroShaderCommand(int quality) {
    return quality >= 4 ? StorylandUltraHighShaderCommand :
        49994u + unsigned(quality < 0 ? 0 : quality);
}

inline constexpr int storylandAeroQualityFromCommand(unsigned command) {
    return command == StorylandUltraHighShaderCommand ? 4 :
        command >= 49994u && command <= 49997u ? int(command - 49994u) : 2;
}

// Stop returns Play Game to the lightweight PS2 viewer.  Play Test and
// transitions that do not stop a game keep the current shader selection.
inline constexpr int storylandShaderAfterPlayStop(int currentProfile, bool wasPlayGame, bool vcs) {
    return wasPlayGame ? (vcs ? 2 : 0) : currentProfile;
}

inline constexpr unsigned storylandPs2ShaderCommand(bool vcs) {
    return vcs ? 49992u : 49986u;
}

inline constexpr bool storylandStoriesPspShaderProfile(int profile) {
    return profile == 1 || profile == 3;
}

inline constexpr bool storylandPcShaderProfile(int profile) {
    return profile == StorylandPcShaderProfile;
}

inline constexpr int storylandShaderRenderProfile(int profile) {
    return storylandPcShaderProfile(profile) ? 2 : profile;
}

inline constexpr bool storylandSelectableShaderProfile(int profile) {
    return profile == StorylandUltraHighShaderProfile || profile == StorylandIvShaderProfile ||
        (profile >= -1 && profile <= StorylandPcShaderProfile &&
         profile != 8 && profile != 13);
}

inline constexpr std::array<int, 18> StorylandPortableShaderProfiles{{
    9, -1, 0, 1, 2, StorylandPcShaderProfile, 3, 4, 14, 15, 5, 12, 11, 6, 7,
    StorylandUltraHighShaderProfile, 10, StorylandIvShaderProfile
}};

inline constexpr std::array<const char*, 18> StorylandPortableShaderNames{{
    "San Andreas", "Default", "LCS PS2", "LCS PSP", "VCS PS2", "PC", "VCS PSP",
    "Neo (SkyGFX)", "Cel", "Budokai 1", "CTW PSP", "Aero Low", "Aero Medium (Phong)",
    "Aero High (Blinn-Phong)", "Aero Ultra(Low) (Blinn-Phong)",
    "Aero Ultra(High) (Blinn-Phong)", "Mafia 2", "IV"
}};

inline int storylandShaderSelectionIndex(int profile) {
    for (std::size_t index = 0; index < StorylandPortableShaderProfiles.size(); ++index)
        if (StorylandPortableShaderProfiles[index] == profile) return int(index);
    return 1;
}
