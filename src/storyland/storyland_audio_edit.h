#pragma once

#include "src/storyland/storyland_media.h"
#include "src/storyland/storyland_atomic_io.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

inline bool storylandAudioFrameAtSeconds(double seconds, uint32_t sampleRate,
                                        uint64_t& frame, std::string& error) {
    if (!std::isfinite(seconds) || seconds < 0.0 || sampleRate == 0u) {
        error = "Choose a non-negative time and a valid sample rate.";
        return false;
    }
    const long double position = static_cast<long double>(seconds) * sampleRate;
    if (position >= static_cast<long double>(std::numeric_limits<uint64_t>::max()) - 1.0L) {
        error = "The selected audio time is too large.";
        return false;
    }
    frame = static_cast<uint64_t>(std::floor(position + 0.5L));
    error.clear();
    return true;
}

inline bool storylandAudioSplice(const StorylandMediaClip& source,
                                 uint64_t startFrame, uint64_t endFrame,
                                 const StorylandMediaClip* replacement,
                                 StorylandMediaClip& output, std::string& error) {
    constexpr uint64_t maxSamples = 64ull * 1024ull * 1024ull;
    if (source.sampleRate == 0u || source.channels == 0u || source.channels > 32u ||
        source.pcm.size() % source.channels != 0u) {
        error = "The source audio has invalid sample data.";
        return false;
    }
    const uint64_t sourceFrames = source.pcm.size() / source.channels;
    if (startFrame > endFrame || endFrame > sourceFrames) {
        error = "The audio selection is outside the source clip.";
        return false;
    }
    uint64_t insertedSamples = 0;
    if (replacement) {
        if (replacement->sampleRate != source.sampleRate || replacement->channels != source.channels) {
            error = "Replacement audio must have the same sample rate and channel count as the source.";
            return false;
        }
        if (replacement->pcm.size() % source.channels != 0u) {
            error = "The replacement audio has incomplete sample frames.";
            return false;
        }
        insertedSamples = replacement->pcm.size();
    }
    const uint64_t firstSample = startFrame * source.channels;
    const uint64_t lastSample = endFrame * source.channels;
    const uint64_t remainingSamples = source.pcm.size() - (lastSample - firstSample);
    if (insertedSamples > maxSamples || remainingSamples > maxSamples - insertedSamples) {
        error = "The edited audio exceeds the supported decoded audio size.";
        return false;
    }
    StorylandMediaClip edited;
    edited.name = source.name;
    edited.sourceIndex = source.sourceIndex;
    edited.sampleRate = source.sampleRate;
    edited.channels = source.channels;
    edited.pcm.reserve(size_t(remainingSamples + insertedSamples));
    edited.pcm.insert(edited.pcm.end(), source.pcm.begin(), source.pcm.begin() + size_t(firstSample));
    if (replacement) edited.pcm.insert(edited.pcm.end(), replacement->pcm.begin(), replacement->pcm.end());
    edited.pcm.insert(edited.pcm.end(), source.pcm.begin() + size_t(lastSample), source.pcm.end());
    edited.sourceOffset = 0;
    edited.sourceSize = 0;
    edited.loopStartFrame = -1;
    edited.loopEndFrame = -1;
    if (source.loopStartFrame >= 0 && source.loopEndFrame > source.loopStartFrame &&
        uint64_t(source.loopEndFrame) <= sourceFrames) {
        const uint64_t insertedFrames = insertedSamples / source.channels;
        const auto mapStart = [&](uint64_t position) {
            if (position < startFrame) return position;
            if (position < endFrame || (startFrame == endFrame && position == startFrame)) return startFrame;
            return position - (endFrame - startFrame) + insertedFrames;
        };
        const auto mapEnd = [&](uint64_t position) {
            if (position <= startFrame) return position;
            if (position < endFrame) return startFrame + insertedFrames;
            return position - (endFrame - startFrame) + insertedFrames;
        };
        const uint64_t loopStart = mapStart(uint64_t(source.loopStartFrame));
        const uint64_t loopEnd = mapEnd(uint64_t(source.loopEndFrame));
        if (loopStart < loopEnd && loopEnd <= uint64_t(std::numeric_limits<int64_t>::max())) {
            edited.loopStartFrame = int64_t(loopStart);
            edited.loopEndFrame = int64_t(loopEnd);
        }
    }
    edited.durationSeconds = double(edited.pcm.size() / edited.channels) / edited.sampleRate;
    output = std::move(edited);
    error.clear();
    return true;
}

inline bool storylandAudioWriteWave(const std::filesystem::path& path,
                                    const StorylandMediaClip& clip, std::string& error) {
    if (path.empty() || clip.sampleRate == 0u || clip.channels == 0u || clip.channels > 32u ||
        clip.pcm.size() % clip.channels != 0u) {
        error = "Choose an output path and valid audio sample data.";
        return false;
    }
    const uint64_t dataSize = uint64_t(clip.pcm.size()) * 2u;
    const uint64_t byteRate = uint64_t(clip.sampleRate) * clip.channels * 2u;
    if (dataSize > uint64_t(UINT32_MAX) - 36u || byteRate > UINT32_MAX) {
        error = "The edited audio is too large for a standard WAV file.";
        return false;
    }
    std::vector<uint8_t> bytes;
    bytes.reserve(size_t(44u + dataSize));
    const auto text = [&](const char* value) { for (int index = 0; index < 4; ++index) bytes.push_back(uint8_t(value[index])); };
    const auto word = [&](uint16_t value) { bytes.push_back(uint8_t(value)); bytes.push_back(uint8_t(value >> 8u)); };
    const auto dword = [&](uint32_t value) { word(uint16_t(value)); word(uint16_t(value >> 16u)); };
    text("RIFF"); dword(uint32_t(dataSize + 36u)); text("WAVE");
    text("fmt "); dword(16u); word(1u); word(clip.channels); dword(clip.sampleRate);
    dword(uint32_t(byteRate)); word(uint16_t(clip.channels * 2u)); word(16u);
    text("data"); dword(uint32_t(dataSize));
    for (int16_t value : clip.pcm) word(uint16_t(value));
    return storylandWriteFilesTransaction({{path, &bytes}}, error);
}
