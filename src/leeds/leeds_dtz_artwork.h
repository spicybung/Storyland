#pragma once

#include "src/leeds/leeds_dtz.h"

struct StorylandDtzArtworkHeaders {
    uint32_t menu;
    uint32_t fontSize;
    uint32_t fonts;
};

inline StorylandDtzArtworkHeaders storylandDtzArtworkHeaders(const StorylandDtzArchive& archive) {
    if (archive.gameVariant() == StorylandDtzGameVariant::Vcs) return {0xE0, 0xF8, 0xFC};
    if (archive.isPsp()) return {0xD8, 0xDC, 0xE0};
    return {0xD4, 0xD8, 0xDC};
}
