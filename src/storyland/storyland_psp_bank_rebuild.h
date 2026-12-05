#pragma once

#include "src/storyland/storyland_atomic_io.h"
#include "src/storyland/storyland_media.h"
#include "src/storyland/storyland_vag_bank.h"
#include "src/storyland/storyland_vag_encoder.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

// Rebuild a PSP SFXnn_PSP.RAW VAG bank. Unedited records are copied exactly;
// replacements retain the source record header and slot order.
inline bool storylandRebuildPspVagBank(const std::filesystem::path& source,
    const std::filesystem::path& destination,
    const std::map<uint32_t, StorylandMediaClip>& changes, std::string& error) {
    if (source.empty() || destination.empty()) {
        error = "Choose both an original PSP sound bank and a destination."; return false;
    }
    if (storylandPspVagBankNumber(source) < 0) {
        error = "Open a PSP SFXnn_PSP.RAW sound bank."; return false;
    }
    std::vector<StorylandVagBankSample> samples;
    if (!storylandReadVagBankIndex(source, samples, error)) return false;
    for (const auto& entry : changes) {
        if (entry.first >= samples.size()) {
            error = "A replacement sound refers to a slot outside this PSP bank."; return false;
        }
    }
    std::vector<uint8_t> input;
    if (!storyland_sdt_detail::readFileBounded(source, input, error)) return false;
    constexpr uint64_t maxBank = 512ull * 1024ull * 1024ull;
    std::vector<uint8_t> output;
    output.reserve(input.size());
    for (size_t slot = 0; slot < samples.size(); ++slot) {
        const auto& sample = samples[slot];
        const auto replacement = changes.find(uint32_t(slot));
        if (replacement == changes.end()) {
            if (uint64_t(output.size()) + sample.length > maxBank) {
                error = "The rebuilt PSP sound bank exceeds its size limit."; return false;
            }
            output.insert(output.end(), input.begin() + size_t(sample.offset),
                input.begin() + size_t(sample.offset + sample.length));
            continue;
        }
        const auto& clip = replacement->second;
        if (clip.channels != 1u || clip.sampleRate != sample.frequency || clip.pcm.empty()) {
            error = "PSP replacement sound " + std::to_string(slot) +
                " must be nonempty mono audio at " + std::to_string(sample.frequency) + " Hz.";
            return false;
        }
        const size_t header = size_t(sample.offset);
        const size_t payload = header + 48u;
        const size_t payloadSize = sample.length - 48u;
        StorylandMediaClip original;
        const size_t sourceOffset = sample.headerPresent ? header : payload;
        const size_t sourceSize = sample.headerPresent ? sample.length : payloadSize;
        if (!storylandDecodeVagPcm(input, sourceOffset, sourceSize, sample.frequency, original, error)) return false;
        int64_t loopStart = clip.loopStartFrame;
        int64_t loopEnd = clip.loopEndFrame;
        const uint64_t paddedFrames = ((uint64_t(clip.pcm.size()) + 27u) / 28u) * 28u;
        if (paddedFrames > uint64_t(INT64_MAX)) { error = "Replacement sound is too long."; return false; }
        if (loopStart < 0 && loopEnd < 0 && original.loopStartFrame >= 0 && original.loopEndFrame > original.loopStartFrame) {
            error = "This original PSP sound loops, but the edited audio has no loop markers. Preserve a valid loop when editing it.";
            return false;
        }
        if (loopStart >= 0 && loopEnd == int64_t(clip.pcm.size())) loopEnd = int64_t(paddedFrames);
        if (loopStart >= 0 && (uint64_t(loopStart) >= clip.pcm.size() || loopStart % 28 != 0)) {
            error = "The replacement's loop start must be inside the sound and aligned to 28 samples.";
            return false;
        }
        std::vector<uint8_t> encoded;
        if (!storylandEncodeVagAdpcm(clip.pcm, loopStart, loopEnd, encoded, error)) return false;
        // Preserve every native slot allocation and offset. Native game-side
        // indexing and fixed memory budgets may depend on these byte ranges.
        // Leave the original terminal packet intact after the new end flag.
        size_t trailerBytes = 0;
        if (original.loopStartFrame < 0 && payloadSize >= 32u) {
            const uint8_t* preceding = input.data() + payload + payloadSize - 32u;
            if ((preceding[1] & 1u) != 0u) trailerBytes = 16u;
        }
        if (encoded.size() > payloadSize - trailerBytes) {
            error = "Replacement sound " + std::to_string(slot) +
                " is too long for its original PSP bank slot. Shorten it before rebuilding.";
            return false;
        }
        if (uint64_t(output.size()) + sample.length > maxBank) {
            error = "The rebuilt PSP sound bank exceeds its size limit."; return false;
        }
        output.insert(output.end(), input.begin() + header, input.begin() + header + 48u);
        output.insert(output.end(), encoded.begin(), encoded.end());
        output.insert(output.end(), payloadSize - trailerBytes - encoded.size(), 0u);
        if (trailerBytes != 0u)
            output.insert(output.end(), input.begin() + payload + payloadSize - trailerBytes,
                          input.begin() + payload + payloadSize);
    }
    return storylandWriteFilesTransaction({{destination, &output}}, error);
}
