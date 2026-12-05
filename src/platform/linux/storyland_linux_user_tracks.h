#pragma once

#include "src/storyland/storyland_user_tracks.h"
#include "src/storyland/storyland_user_directories.h"
#include <cstdint>
#include <random>

// The portable decoder supports WAV and, when FFmpeg is available, these
// compressed formats. Do not advertise files the active decoder cannot open.
inline std::vector<std::filesystem::path> storylandPortableUserTracks(
    const std::filesystem::path& documents, bool vcs, bool compressedAudio) {
    auto tracks = storylandFindUserTracks(storylandGameUserDirectory(documents, vcs));
    const auto previous = storylandFindUserTracks(storylandPreviousGameUserDirectory(documents, vcs));
    tracks.insert(tracks.end(), previous.begin(), previous.end());
    tracks.erase(std::remove_if(tracks.begin(), tracks.end(), [&](const auto& path) {
        auto ext = path.extension().u8string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (ext == ".wav") {
            std::error_code error;
            const auto bytes = std::filesystem::file_size(path, error);
            return error || !bytes || bytes > 16u * 1024u * 1024u;
        }
        return !compressedAudio || (ext != ".mp3" && ext != ".ogg" && ext != ".flac");
    }), tracks.end());
    std::sort(tracks.begin(), tracks.end());
    tracks.erase(std::unique(tracks.begin(), tracks.end()), tracks.end());
    return tracks;
}

inline void storylandShuffleUserTracks(std::vector<std::filesystem::path>& tracks,
    const std::filesystem::path& previous, uint32_t seed) {
    if (tracks.size() < 2) return;
    std::mt19937 random(seed);
    std::shuffle(tracks.begin(), tracks.end(), random);
    if (!previous.empty() && tracks.front() == previous) std::swap(tracks.front(), tracks[1]);
}
