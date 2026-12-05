#pragma once

#include "src/storyland/storyland_pmf_audio.h"
#include "src/storyland/storyland_audio_edit.h"
#include "src/storyland/storyland_video_export.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

inline bool storylandExtractPmfAudioWave(const std::wstring& sourcePath,
                                        const std::wstring& outputPath,
                                        std::string& error,
                                        double* audioStartSeconds = nullptr) {
    try {
        const auto source = StorylandVideoExport::pathFromWide(sourcePath);
        const auto output = StorylandVideoExport::pathFromWide(outputPath);
        std::error_code ec;
        if (source.empty() || output.empty() || std::filesystem::exists(output, ec) || ec) {
            error = "Choose a new WAV output path.";
            return false;
        }
        StorylandPmfAudio audio;
        if (!audio.open(source, error)) return false;
        if (audioStartSeconds) *audioStartSeconds = audio.startSeconds();
        StorylandMediaClip clip;
        clip.name = "PMF audio";
        clip.sampleRate = audio.rate();
        clip.channels = audio.channelCount();
        std::vector<int16_t> block;
        bool eof = false;
        constexpr size_t maximumSamples = 64u * 1024u * 1024u;
        while (!eof) {
            if (!audio.read(block, eof, error)) return false;
            if (block.size() > maximumSamples - std::min(maximumSamples, clip.pcm.size())) {
                error = "The PMF audio exceeds the decoded-audio size limit.";
                return false;
            }
            clip.pcm.insert(clip.pcm.end(), block.begin(), block.end());
        }
        if (clip.pcm.empty() || !clip.channels || !clip.sampleRate) {
            error = "The PMF contains no decodable audio.";
            return false;
        }
        clip.durationSeconds = double(clip.pcm.size() / clip.channels) / clip.sampleRate;
        return storylandAudioWriteWave(output, clip, error);
    } catch (const std::exception& exception) {
        error = std::string("PMF audio extraction failed: ") + exception.what();
        return false;
    }
}
