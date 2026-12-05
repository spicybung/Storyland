#pragma once

#include <SDL.h>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

inline bool storylandReadHalloweenAsset(const std::string& filename, std::vector<uint8_t>& bytes,
    std::string& error, const std::filesystem::path& directory = {}) {
    bytes.clear();
    if (filename != "pump.mdl" && filename != "pump.xtx") {
        error = "Unknown bundled Halloween asset: " + filename;
        return false;
    }

    std::vector<std::filesystem::path> directories;
    if (!directory.empty()) {
        directories.push_back(directory);
    } else {
#if defined(__ANDROID__)
        directories.emplace_back("halloween");
#else
        if (char* base = SDL_GetBasePath()) {
            directories.push_back(std::filesystem::u8path(base) / "assets" / "halloween");
            SDL_free(base);
        }
        directories.emplace_back(std::filesystem::path("assets") / "halloween");
#endif
    }
    for (const auto& folder : directories) {
        const auto path = (folder / filename).u8string();
        std::unique_ptr<SDL_RWops, decltype(&SDL_RWclose)> source(SDL_RWFromFile(path.c_str(), "rb"), SDL_RWclose);
        if (!source) continue;
        const Sint64 size = SDL_RWsize(source.get());
        if (size <= 0 || size > 32 * 1024 * 1024) {
            error = "Invalid bundled Halloween asset size: " + filename;
            return false;
        }
        bytes.resize(size_t(size));
        if (SDL_RWread(source.get(), bytes.data(), 1, bytes.size()) != bytes.size()) {
            bytes.clear();
            error = "Could not read the complete bundled Halloween asset: " + filename;
            return false;
        }
        error.clear();
        return true;
    }
    error = "Bundled Halloween asset is missing: " + filename;
    return false;
}
