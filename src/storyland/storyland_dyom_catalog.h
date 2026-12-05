#pragma once

#include "src/storyland/storyland_dyom.h"
#include "src/leeds/leeds_dtz.h"
#include "src/leeds/leeds_ped_stats.h"
#include "src/leeds/leeds_vehicle.h"
#include "src/storyland/storyland_play_test.h"
#include <algorithm>
#include <cctype>
#include <set>

inline bool storylandDyomModelMatchesKind(const StorylandDtzArchive& archive,
    int32_t model, StorylandDyomEntityKind kind) {
    if (archive.gameVariant() != StorylandDtzGameVariant::Vcs ||
        !storylandNativeModelAvailable(archive, model)) return false;
    const auto& bytes = archive.unpackedBytes();
    const auto word = [&](size_t offset) {
        return uint32_t(bytes[offset]) | (uint32_t(bytes[offset + 1]) << 8) |
            (uint32_t(bytes[offset + 2]) << 16) | (uint32_t(bytes[offset + 3]) << 24);
    };
    const auto record = word(size_t(word(0x3C)) + size_t(model) * 4);
    const uint8_t type = bytes[size_t(record) + 0x10];
    const bool actor = storylandDecodePedStats(bytes, uint32_t(model), true).valid;
    const bool vehicle = storylandVehicleDomain(bytes, uint32_t(model), true) != StorylandVehicleDomain::Unknown;
    switch (kind) {
    case StorylandDyomEntityKind::Actor: return actor;
    case StorylandDyomEntityKind::Vehicle: return vehicle;
    case StorylandDyomEntityKind::Object:
    case StorylandDyomEntityKind::Pickup: return type != 6 && type != 7;
    }
    return false;
}

inline std::vector<StorylandDyomModelChoice> storylandFindDyomModels(
    const StorylandDtzArchive& archive, StorylandDyomEntityKind kind,
    const std::string& query, size_t limit = 256) {
    std::vector<StorylandDyomModelChoice> result;
    if (!limit || archive.gameVariant() != StorylandDtzGameVariant::Vcs) return result;
    const auto lower = [](std::string value) {
        for (char& letter : value) letter = char(std::tolower(static_cast<unsigned char>(letter)));
        return value;
    };
    const auto needle = lower(query);
    std::set<uint32_t> seen;
    for (const auto& entry : archive.dirEntries()) {
        if (entry.detectedExtension != ".mdl" && entry.detectedExtension != ".dff") continue;
        uint32_t model = entry.streamingIndex;
        if (model == UINT32_MAX && !archive.findModelIdByName(entry.name, model)) continue;
        if (!model || model > 65535 || !seen.insert(model).second ||
            !storylandDyomModelMatchesKind(archive, int32_t(model), kind)) continue;
        if (!needle.empty() && lower(entry.name).find(needle) == std::string::npos &&
            std::to_string(model).find(needle) == std::string::npos) continue;
        result.push_back({int32_t(model), entry.name, kind});
        if (result.size() == limit) break;
    }
    std::sort(result.begin(), result.end(), [](const auto& first, const auto& second) {
        return first.name == second.name ? first.model < second.model : first.name < second.name;
    });
    return result;
}
