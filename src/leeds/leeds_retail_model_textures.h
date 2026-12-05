#pragma once
#include "src/leeds/leeds_model.h"
#include "src/leeds/leeds_texture.h"
#include "src/leeds/leeds_model_materials.h"
#include "src/validation/storyland_psp_validator.h"
#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace StorylandRetailModelTextures {
inline bool isNativeMdl(const StorylandModelFile& model) {
    const auto& bytes = model.rawBytes();
    return bytes.size() >= 0x20 && bytes[0] == 'l' && bytes[1] == 'd' &&
        bytes[2] == 'm' && bytes[3] == 0 && !model.isManhuntModel();
}
inline std::string key(std::string name) {
    for (char& c : name) if (c >= 'A' && c <= 'Z') c = char(c + ('a' - 'A'));
    return name;
}
inline std::string materialName(const StorylandModelFile& model, size_t index) {
    const auto& names = model.previewMaterialTextureNames();
    if (index >= names.size()) return {};
    const auto& name = names[index];
    if (name.empty() || name.front() == '<') return {};
    return name;
}
inline bool usesNativeVehicleMaterials(const StorylandModelFile& model) {
    return model.modelKind() == StorylandModelKind::VehicleModel && isNativeMdl(model);
}
inline std::set<std::string> references(const StorylandModelFile& model) {
    std::set<std::string> names;
    for (size_t index = 0; index < model.previewMaterialTextureNames().size(); ++index) {
        auto name = materialName(model, index);
        if (!name.empty()) names.insert(key(name));
    }
    return names;
}
inline bool compatible(const LeedsTextureArchive& archive, bool psp) {
    const auto& bytes = archive.rawBytes();
    if (bytes.size() < 0x24 || bytes[0] != 'x' || bytes[1] != 'e' ||
        bytes[2] != 't' || bytes[3] != 0 || archive.textures().empty()) return false;
    const uint32_t marker = uint32_t(bytes[0x20]) | uint32_t(bytes[0x21]) << 8u |
        uint32_t(bytes[0x22]) << 16u | uint32_t(bytes[0x23]) << 24u;
    if (psp ? marker != 0x106u : (marker != 0xCC06u && marker != 0x8606u)) return false;
    return std::all_of(archive.textures().begin(), archive.textures().end(), [psp](const LeedsTextureEntry& entry) {
        return entry.kind == (psp ? TextureKind::Psp : TextureKind::Ps2);
    });
}
template<class Regions>
inline int find(const std::string& name, const Regions& regions) {
    if (name.empty() || name.front() == '<') return -1;
    const auto wanted = key(name);
    int found = -1;
    for (size_t index = 0; index < regions.size(); ++index) {
        if (key(regions[index].name) != wanted) continue;
        if (found >= 0) return -1;
        found = int(index);
    }
    return found;
}
}
