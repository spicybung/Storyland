#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace StorylandActorTextureNames {

inline std::string normalize(std::string name) {
    for (char& c : name) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    const auto separator = name.find_last_of("/\\");
    if (separator != std::string::npos) name.erase(0, separator + 1);
    bool removedExtension = false;
    for (const char* suffix : {".png", ".bmp", ".tga", ".dds", ".jpg", ".xtx", ".chk", ".txd"}) {
        if (name.size() >= 4 && name.compare(name.size() - 4, 4, suffix) == 0) {
            name.resize(name.size() - 4);
            removedExtension = true;
            break;
        }
    }
    if (!removedExtension && name.size() >= 5 && name.compare(name.size() - 5, 5, ".jpeg") == 0)
        name.resize(name.size() - 5);
    return name;
}

inline bool matches(std::string_view source, const std::string& normalized) {
    const auto separator = source.find_last_of("/\\");
    if (separator != std::string_view::npos) source.remove_prefix(separator + 1);
    const auto lower = [](char value) {
        return value >= 'A' && value <= 'Z' ? char(value - 'A' + 'a') : value;
    };
    bool removedExtension = false;
    if (source.size() >= 4 && source[source.size() - 4] == '.') {
        const auto suffix = source.substr(source.size() - 4);
        for (const std::string_view extension : {".png", ".bmp", ".tga", ".dds", ".jpg", ".xtx", ".chk", ".txd"}) {
            if (std::equal(suffix.begin(), suffix.end(), extension.begin(),
                [&](char a, char b) { return lower(a) == b; })) {
                source.remove_suffix(4);
                removedExtension = true;
                break;
            }
        }
    }
    if (!removedExtension && source.size() >= 5) {
        const auto suffix = source.substr(source.size() - 5);
        constexpr std::string_view jpeg = ".jpeg";
        if (std::equal(suffix.begin(), suffix.end(), jpeg.begin(),
            [&](char a, char b) { return lower(a) == b; })) source.remove_suffix(5);
    }
    return source.size() == normalized.size() && std::equal(source.begin(), source.end(),
        normalized.begin(), [&](char a, char b) { return lower(a) == b; });
}

class ImageLookup {
public:
    ImageLookup(const std::vector<std::string>& names, size_t imageCount, size_t materialCount)
        : names(names), count(std::min(names.size(), imageCount)), indexed(count >= 12 && materialCount >= 12) {
        if (!indexed) return;
        indices.reserve(count);
        for (size_t index = 0; index < count; ++index)
            indices.emplace(normalize(names[index]), index);
    }

    size_t find(const std::string& normalized) const {
        if (indexed) {
            const auto found = indices.find(normalized);
            return found == indices.end() ? SIZE_MAX : found->second;
        }
        for (size_t index = 0; index < count; ++index)
            if (matches(names[index], normalized)) return index;
        return SIZE_MAX;
    }

private:
    const std::vector<std::string>& names;
    size_t count;
    bool indexed;
    std::unordered_map<std::string, size_t> indices;
};

}
