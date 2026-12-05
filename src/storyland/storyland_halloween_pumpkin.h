#pragma once

#include "src/storyland/storyland_play_test.h"
#include "src/storyland/storyland_pumpkin_palette.h"
#include <chrono>

struct StorylandHalloweenPumpkin {
    int32_t hydrantModel = -1;
    std::array<int32_t,3> boxModels{{-1,-1,-1}};
    uint64_t sourceRevision = 0;
    StorylandPlayTestAsset asset;
    std::vector<StorylandModelPoint> points;
    std::array<float,3> pinkFaceCenter{};
    std::vector<size_t> nativeHydrants;
    std::vector<uint8_t> nativePalettes;

    bool replaces(int32_t model) const {
        return model >= 0 && (model == hydrantModel ||
            std::find(boxModels.begin(),boxModels.end(),model) != boxModels.end());
    }
};

bool storylandLoadHalloweenPumpkin(const StorylandDtzArchive& archive, StorylandHalloweenPumpkin& pumpkin,
    std::string& error, const std::filesystem::path& directory = {});

struct StorylandHalloweenHydrants {
    bool requested = false;
    const StorylandDtzArchive* source = nullptr;
    uint64_t sourceRevision = 0;
    std::chrono::steady_clock::time_point retryAfter{};
    StorylandHalloweenPumpkin pumpkin;

    bool update(bool enabled, const StorylandDtzArchive& archive, std::string& error,
        const std::filesystem::path& directory = {}) {
        if (!enabled) {
            if (requested) *this = {};
            return true;
        }
        const auto now = std::chrono::steady_clock::now();
        if (requested && source == &archive && sourceRevision == archive.contentRevision() &&
            (pumpkin.hydrantModel >= 0 || now < retryAfter)) return true;
        requested = true;
        source = &archive;
        sourceRevision = archive.contentRevision();
        pumpkin = {};
        if (storylandLoadHalloweenPumpkin(archive, pumpkin, error, directory)) return true;
        retryAfter = now + std::chrono::seconds(5);
        return false;
    }
    const StorylandHalloweenPumpkin* active() const {
        return requested && pumpkin.hydrantModel >= 0 ? &pumpkin : nullptr;
    }
    bool replaces(int32_t model) const {
        return active() && pumpkin.replaces(model);
    }
};

inline StorylandPumpkinPalette storylandPumpkinNativePalette(const StorylandHalloweenPumpkin& pumpkin,
    size_t index, float x, float y, float z) {
    if(index<pumpkin.nativePalettes.size()&&pumpkin.nativePalettes[index]<StorylandPumpkinPaletteCount)
        return StorylandPumpkinPalette(pumpkin.nativePalettes[index]);
    return storylandPumpkinPlacementPalette(x,y,z);
}
