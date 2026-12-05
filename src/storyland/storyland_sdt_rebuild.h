#pragma once

#include "src/storyland/storyland_atomic_io.h"
#include "src/storyland/storyland_media.h"
#include "src/storyland/storyland_sdt.h"
#include "src/storyland/storyland_vag_encoder.h"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <limits>
#include <map>
#include <string>
#include <vector>

inline void storylandSdtWriteLe32(std::vector<uint8_t>& bytes, size_t offset, uint32_t value) {
    for (unsigned index = 0; index < 4; ++index) bytes[offset + index] = uint8_t(value >> (index * 8u));
}

inline void storylandSdtWriteBe32(std::vector<uint8_t>& bytes, size_t offset, uint32_t value) {
    for (unsigned index = 0; index < 4; ++index) bytes[offset + index] = uint8_t(value >> ((3u - index) * 8u));
}

inline bool storylandRebuildSdtBank(const std::filesystem::path& sourceSdt,
    const std::filesystem::path& outputSdt, const std::filesystem::path& outputRaw,
    const std::map<size_t, StorylandMediaClip>& replacements, std::string& error) {
    try {
    std::vector<uint8_t> descriptors;
    std::vector<uint8_t> sourceRaw;
    if (!storyland_sdt_detail::readFileBounded(sourceSdt, descriptors, error)) return false;
    auto sourceRawPath = sourceSdt;
    sourceRawPath.replace_extension(L".RAW");
    if (!std::filesystem::is_regular_file(sourceRawPath)) sourceRawPath.replace_extension(L".raw");
    if (!storyland_sdt_detail::readFileBounded(sourceRawPath, sourceRaw, error)) {
        error = "Could not read the matching RAW bank: " + error;
        return false;
    }
    StorylandSdtIndex index;
    if (!storylandDecodeSdtIndex(descriptors, sourceRaw.size(), index, error)) return false;
    std::vector<uint8_t> rebuiltRaw = sourceRaw;
    constexpr uint64_t maxBytes = 512ull * 1024ull * 1024ull;
    for (const auto& entry : replacements) {
        const size_t row = entry.first;
        const auto& clip = entry.second;
        if (row >= index.samples.size() || index.samples[row].length == 0u) {
            error = "An edited sound does not identify an occupied SDT entry.";
            return false;
        }
        if (clip.channels != 1u || clip.sampleRate < 2000u || clip.sampleRate > 192000u || clip.pcm.empty()) {
            error = "Each bank replacement must contain mono PCM at 2,000 to 192,000 Hz.";
            return false;
        }
        if ((clip.loopStartFrame < 0) != (clip.loopEndFrame < 0)) {
            error = "The replacement sound has an incomplete loop range.";
            return false;
        }
        const auto& original = index.samples[row];
        std::vector<uint8_t> encoded;
        if (index.stride == 12u) {
            const size_t start = size_t(original.offset);
            const size_t length = size_t(original.length);
            const bool hasHeader = length >= 48u && std::memcmp(sourceRaw.data() + start, "VAGp", 4u) == 0;
            const size_t headerBytes = hasHeader ? 48u : 0u;
            if (length < headerBytes + 16u || (length - headerBytes) % 16u != 0u) {
                error = "The original sound does not have complete native ADPCM blocks.";
                return false;
            }
            bool loopStarted = false;
            bool originalLoop = false;
            size_t tailStart = length;
            for (size_t offset = headerBytes; offset + 16u <= length; offset += 16u) {
                const uint8_t flags = sourceRaw[start + offset + 1u];
                if ((flags & 4u) != 0u && (flags & 1u) == 0u) loopStarted = true;
                if ((flags & 3u) == 3u && loopStarted) originalLoop = true;
                if ((flags & 1u) != 0u) { tailStart = offset + 16u; break; }
            }
            if (originalLoop && clip.loopStartFrame < 0) {
                error = "The original sound loops, but the edited sound has no loop markers; the bank was not changed.";
                return false;
            }
            std::vector<uint8_t> adpcm;
            if (!storylandEncodeVagAdpcm(clip.pcm, clip.loopStartFrame, clip.loopEndFrame, adpcm, error)) return false;
            if (hasHeader) encoded.insert(encoded.end(), sourceRaw.begin() + start, sourceRaw.begin() + start + headerBytes);
            encoded.insert(encoded.end(), adpcm.begin(), adpcm.end());
            encoded.insert(encoded.end(), sourceRaw.begin() + start + tailStart, sourceRaw.begin() + start + length);
            if (encoded.size() > UINT32_MAX || (hasHeader && encoded.size() - headerBytes > UINT32_MAX)) {
                error = "The replacement sound is too large for the native bank.";
                return false;
            }
            if (hasHeader) {
                storylandSdtWriteBe32(encoded, 12u, uint32_t(encoded.size() - headerBytes));
                storylandSdtWriteBe32(encoded, 16u, clip.sampleRate);
            }
        } else {
            if (original.loopEnd >= 0 || clip.loopStartFrame >= 0) {
                error = "Rebuilding looped 20-byte SDT PCM rows is not yet supported; the bank was not changed.";
                return false;
            }
            if (clip.pcm.size() > UINT32_MAX / 2u) {
                error = "The replacement sound is too large for the native bank.";
                return false;
            }
            encoded.reserve(clip.pcm.size() * 2u);
            for (const int16_t sample : clip.pcm) {
                const uint16_t value = uint16_t(sample);
                encoded.push_back(uint8_t(value));
                encoded.push_back(uint8_t(value >> 8u));
            }
        }
        const size_t alignment = index.stride == 12u ? 16u : 2u;
        const size_t padding = (alignment - rebuiltRaw.size() % alignment) % alignment;
        const uint64_t finalSize = uint64_t(rebuiltRaw.size()) + padding + encoded.size();
        if (finalSize > maxBytes || finalSize > UINT32_MAX) {
            error = "The rebuilt RAW bank would exceed Storyland's supported size.";
            return false;
        }
        rebuiltRaw.insert(rebuiltRaw.end(), padding, 0u);
        const uint32_t newOffset = uint32_t(rebuiltRaw.size());
        rebuiltRaw.insert(rebuiltRaw.end(), encoded.begin(), encoded.end());
        const size_t descriptor = row * index.stride;
        storylandSdtWriteLe32(descriptors, descriptor, newOffset);
        storylandSdtWriteLe32(descriptors, descriptor + 4u, uint32_t(encoded.size()));
        storylandSdtWriteLe32(descriptors, descriptor + 8u, clip.sampleRate);
    }
    StorylandSdtIndex rebuiltIndex;
    if (!storylandDecodeSdtIndex(descriptors, rebuiltRaw.size(), rebuiltIndex, error) ||
        rebuiltIndex.stride != index.stride || rebuiltIndex.samples.size() != index.samples.size()) {
        if (error.empty()) error = "The rebuilt SDT and RAW pair did not validate.";
        return false;
    }
    return storylandWriteFilesTransaction({{outputSdt, &descriptors}, {outputRaw, &rebuiltRaw}}, error);
    } catch (const std::exception& exception) {
        error = std::string("Could not rebuild the SDT/RAW bank: ") + exception.what();
        return false;
    }
}
