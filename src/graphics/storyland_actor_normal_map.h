#pragma once

#include "src/leeds/leeds_model.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

// CUT is also used for rigid cutscene props. Only a CUT with skin weights
// and a skeleton should use the character shading and tessellation path.
inline bool storylandActorIsSkinnedCutscene(const StorylandModelFile& model) {
    if (model.modelKind() != StorylandModelKind::CutsceneModel || model.armatureBones().empty())
        return false;
    const auto& weights = model.previewSkinWeights();
    return std::any_of(weights.begin(), weights.end(), [](const StorylandModelSkinWeights& value) {
        return value.valid && value.influenceCount != 0;
    });
}

inline std::string storylandActorTextureName(std::string name) {
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char value) {
        return value >= 'A' && value <= 'Z' ? char(value + ('a' - 'A')) : char(value);
    });
    const auto separator = name.find_last_of("/\\");
    if (separator != std::string::npos) name.erase(0, separator + 1);
    const auto dot = name.find_last_of('.');
    if (dot != std::string::npos) {
        const auto extension = name.substr(dot);
        if (extension == ".png" || extension == ".bmp" || extension == ".tga" || extension == ".dds" ||
            extension == ".jpg" || extension == ".jpeg" || extension == ".xtx" ||
            extension == ".chk" || extension == ".txd")
            name.resize(dot);
    }
    return name;
}

inline bool storylandIsActorNormalTexture(const std::string& name) {
    const auto normalized = storylandActorTextureName(name);
    return normalized.size() > 2 && normalized.compare(normalized.size() - 2, 2, "_n") == 0;
}

inline bool storylandActorDiffuseTextureAllowed(const std::string& name, bool character) {
    return !character || !storylandIsActorNormalTexture(name);
}

inline size_t storylandActorNormalTextureIndex(const std::vector<std::string>& names, size_t diffuse) {
    if (diffuse >= names.size()) return names.size();
    const auto base = storylandActorTextureName(names[diffuse]);
    if (base.empty() || base.front() == '<' || storylandIsActorNormalTexture(base)) return names.size();
    const auto wanted = base + "_n";
    for (size_t index = 0; index < names.size(); ++index) {
        if (storylandActorTextureName(names[index]) == wanted) return index;
    }
    return names.size();
}


enum class StorylandAeroCharacterMaterial : int {
    Unknown = 0,
    Skin = 1,
    Ear = 2,
    Hair = 3,
    Eye = 4,
    Clothing = 5
};

inline StorylandAeroCharacterMaterial storylandAeroCharacterMaterial(const std::string& textureName) {
    const auto name = storylandActorTextureName(textureName);
    std::vector<std::string> words;
    std::string word;
    for (unsigned char character : name) {
        if (character >= 'a' && character <= 'z') word.push_back(char(character));
        else if (!word.empty()) { words.push_back(word); word.clear(); }
    }
    if (!word.empty()) words.push_back(word);
    const auto has = [&](const char* token) {
        return std::find(words.begin(), words.end(), token) != words.end();
    };
    if (has("cornea") || has("corneal") || has("eye") || has("eyes") || has("iris") || has("pupil"))
        return StorylandAeroCharacterMaterial::Eye;
    if (has("ear") || has("ears")) return StorylandAeroCharacterMaterial::Ear;
    if (has("hair") || has("beard") || has("moustache") || has("mustache"))
        return StorylandAeroCharacterMaterial::Hair;
    if (has("skin") || has("flesh") || has("arm") || has("arms") || has("hand") || has("hands") ||
        has("limb") || has("limbs") || has("leg") || has("legs") || has("foot") || has("feet") ||
        has("cleavage")) return StorylandAeroCharacterMaterial::Skin;
    if (has("clothing") || has("cloth") || has("shirt") || has("jacket") || has("pants") ||
        has("trousers") || has("jeans") || has("dress") || has("uniform") || has("shoe") || has("shoes") ||
        has("boot") || has("boots") || has("blouse") || has("skirt") || has("shorts"))
        return StorylandAeroCharacterMaterial::Clothing;
    return StorylandAeroCharacterMaterial::Unknown;
}

inline size_t storylandActorMicroNormalTextureIndex(const std::vector<std::string>& names, size_t diffuse) {
    if (diffuse >= names.size()) return names.size();
    const auto base = storylandActorTextureName(names[diffuse]);
    if (base.empty() || base.front() == '<' || storylandIsActorNormalTexture(base)) return names.size();
    const auto wanted = base + "_micro_n";
    for (size_t index = 0; index < names.size(); ++index)
        if (storylandActorTextureName(names[index]) == wanted) return index;
    return names.size();
}
