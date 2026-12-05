#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <limits>
#include <string>
#include <vector>

struct StorylandPmfAudioSegment {
    size_t offset = 0;
    size_t size = 0;
    std::vector<uint8_t> timing;
};

struct StorylandPmfAudioStream {
    uint8_t channel = 0;
    uint8_t channels = 0;
    uint16_t frameFormat = 0;
    size_t frameStride = 0;
    std::vector<StorylandPmfAudioSegment> segments;
    std::vector<uint8_t> encoded;
};

inline uint16_t storylandPmfReadBig16(const uint8_t* p) {
    return uint16_t(uint16_t(p[0]) << 8u) | uint16_t(p[1]);
}

inline uint32_t storylandPmfReadBig32(const uint8_t* p) {
    return uint32_t(storylandPmfReadBig16(p)) << 16u | storylandPmfReadBig16(p + 2);
}

inline bool storylandPmfParseNativeAudio(const std::vector<uint8_t>& bytes,
                                         StorylandPmfAudioStream& output,
                                         std::string& error) {
    StorylandPmfAudioStream parsed;
    if (bytes.size() < 0x82u || bytes[0] != 'P' || bytes[1] != 'S' ||
        bytes[2] != 'M' || bytes[3] != 'F' || bytes[4] != '0' ||
        bytes[5] != '0' || bytes[6] != '1' || bytes[7] != '4') {
        error = "This is not a supported PSMF0014 movie.";
        return false;
    }
    const uint64_t start = storylandPmfReadBig32(bytes.data() + 8);
    const uint64_t length = storylandPmfReadBig32(bytes.data() + 12);
    const uint64_t entries = storylandPmfReadBig16(bytes.data() + 0x80);
    if (!entries || start < 0x82u || entries > (start - 0x82u) / 16u ||
        start > bytes.size() || length == 0u || length > bytes.size() - start) {
        error = "The PMF stream table or movie data is truncated.";
        return false;
    }
    bool foundAudio = false;
    for (uint64_t index = 0; index < entries; ++index) {
        const auto* entry = bytes.data() + 0x82u + size_t(index) * 16u;
        if (entry[0] != 0xBDu || entry[1] >= 0x10u ||
            (entry[14] != 1u && entry[14] != 2u) || entry[15] != 2u) continue;
        if (foundAudio) {
            error = "This PMF contains multiple ATRAC3plus tracks; choose a single-track movie.";
            return false;
        }
        parsed.channel = entry[1];
        parsed.channels = entry[14];
        foundAudio = true;
    }
    if (!foundAudio) {
        error = "The PMF has no supported ATRAC3plus audio track.";
        return false;
    }
    const uint64_t end = start + length;
    uint64_t position = start;
    constexpr size_t maxEncodedAudio = 512u * 1024u * 1024u;
    while (position < end) {
        const size_t offset = size_t(position);
        if (end - position < 4u || bytes[offset] != 0u || bytes[offset + 1] != 0u || bytes[offset + 2] != 1u) {
            error = "A PMF program-stream start code is invalid or truncated.";
            return false;
        }
        const uint8_t id = bytes[offset + 3];
        if (id == 0xB9u) break;
        if (id == 0xBAu) {
            if (end - position < 14u || (bytes[offset + 4] & 0xC0u) != 0x40u) {
                error = "A PMF MPEG pack header is invalid or truncated.";
                return false;
            }
            const uint64_t packSize = 14u + (bytes[offset + 13] & 7u);
            if (packSize > end - position) {
                error = "A PMF MPEG pack header exceeds the movie data.";
                return false;
            }
            position += packSize;
            continue;
        }
        if (end - position < 6u || id < 0xBBu) {
            error = "A PMF program-stream packet is invalid or truncated.";
            return false;
        }
        const uint64_t packetSize = 6u + storylandPmfReadBig16(bytes.data() + offset + 4u);
        if (packetSize > end - position) {
            error = "A PMF program-stream packet exceeds the movie data.";
            return false;
        }
        const uint64_t packetEnd = position + packetSize;
        if (id == 0xBDu) {
            if (packetSize < 9u || (bytes[offset + 6u] & 0xC0u) != 0x80u) {
                error = "A PMF private audio packet has an invalid PES header.";
                return false;
            }
            const uint64_t substream = position + 9u + bytes[offset + 8u];
            if (substream > packetEnd || packetEnd - substream < 4u) {
                error = "A PMF private audio packet has a truncated channel header.";
                return false;
            }
            if (bytes[size_t(substream)] == parsed.channel) {
                const uint64_t payload = substream + 4u;
                const size_t payloadSize = size_t(packetEnd - payload);
                if (payloadSize > maxEncodedAudio || parsed.encoded.size() > maxEncodedAudio - payloadSize) {
                    error = "The PMF audio track exceeds the supported size.";
                    return false;
                }
                StorylandPmfAudioSegment segment;
                segment.offset = size_t(payload);
                segment.size = payloadSize;
                segment.timing.insert(segment.timing.end(), bytes.begin() + offset + 6u,
                                      bytes.begin() + size_t(payload));
                parsed.segments.push_back(std::move(segment));
                parsed.encoded.insert(parsed.encoded.end(), bytes.begin() + size_t(payload),
                                      bytes.begin() + size_t(packetEnd));
            }
        }
        position = packetEnd;
    }
    if (parsed.encoded.size() < 8u || storylandPmfReadBig16(parsed.encoded.data()) != 0x0FD0u) {
        error = "The PMF does not contain complete ATRAC3plus frames.";
        return false;
    }
    parsed.frameFormat = storylandPmfReadBig16(parsed.encoded.data() + 2u);
    if ((parsed.frameFormat >> 13u) != 1u || ((parsed.frameFormat >> 10u) & 7u) != parsed.channels) {
        error = "The PMF ATRAC3plus format does not match its stream descriptor.";
        return false;
    }
    parsed.frameStride = 8u + size_t((parsed.frameFormat & 0x3FFu) + 1u) * 8u;
    if (parsed.encoded.size() % parsed.frameStride != 0u) {
        error = "The PMF ATRAC3plus stream ends in an incomplete frame.";
        return false;
    }
    for (size_t offset = 0; offset < parsed.encoded.size(); offset += parsed.frameStride) {
        if (storylandPmfReadBig16(parsed.encoded.data() + offset) != 0x0FD0u ||
            storylandPmfReadBig16(parsed.encoded.data() + offset + 2u) != parsed.frameFormat) {
            error = "The PMF ATRAC3plus frames have inconsistent headers.";
            return false;
        }
    }
    output = std::move(parsed);
    error.clear();
    return true;
}

inline bool storylandPmfReplaceNativeAudio(const std::vector<uint8_t>& original,
                                           const std::vector<uint8_t>& replacementFrames,
                                           std::vector<uint8_t>& result,
                                           std::string& error) {
    StorylandPmfAudioStream originalAudio;
    if (!storylandPmfParseNativeAudio(original, originalAudio, error)) return false;
    if (replacementFrames.size() != originalAudio.encoded.size()) {
        error = "Replacement ATRAC3plus audio must have the same encoded frame count and format as the original PMF.";
        return false;
    }
    for (size_t offset = 0; offset < replacementFrames.size(); offset += originalAudio.frameStride) {
        if (storylandPmfReadBig16(replacementFrames.data() + offset) != 0x0FD0u ||
            storylandPmfReadBig16(replacementFrames.data() + offset + 2u) != originalAudio.frameFormat) {
            error = "Replacement ATRAC3plus frames do not match the original PMF format.";
            return false;
        }
    }
    std::vector<uint8_t> rebuilt = original;
    size_t source = 0;
    for (const auto& segment : originalAudio.segments) {
        std::copy_n(replacementFrames.begin() + source, segment.size, rebuilt.begin() + segment.offset);
        source += segment.size;
    }
    result.swap(rebuilt);
    error.clear();
    return true;
}

inline uint16_t storylandPmfReadLittle16(const uint8_t* p) {
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8u);
}

inline uint32_t storylandPmfReadLittle32(const uint8_t* p) {
    return uint32_t(storylandPmfReadLittle16(p)) | (uint32_t(storylandPmfReadLittle16(p + 2u)) << 16u);
}

inline bool storylandPmfPrepareReplacementAudio(const StorylandPmfAudioStream& original,
                                                 const std::vector<uint8_t>& input,
                                                 std::vector<uint8_t>& frames,
                                                 std::string& error) {
    if (input.size() >= 8u && std::memcmp(input.data(), "PSMF0014", 8u) == 0) {
        StorylandPmfAudioStream donor;
        if (!storylandPmfParseNativeAudio(input, donor, error)) return false;
        if (donor.frameFormat != original.frameFormat || donor.channels != original.channels ||
            donor.encoded.size() != original.encoded.size()) {
            error = "The donor PMF must have matching ATRAC3plus format and frame count.";
            return false;
        }
        frames = std::move(donor.encoded);
        error.clear();
        return true;
    }
    if (input.size() < 12u || std::memcmp(input.data(), "RIFF", 4u) != 0 ||
        std::memcmp(input.data() + 8u, "WAVE", 4u) != 0) {
        error = "Choose a compatible PMF or an ATRAC3plus RIFF .at3 file.";
        return false;
    }
    const uint64_t riffEnd = uint64_t(storylandPmfReadLittle32(input.data() + 4u)) + 8u;
    if (riffEnd < 12u || riffEnd > input.size()) {
        error = "The ATRAC3plus RIFF file is truncated.";
        return false;
    }
    const uint8_t atracGuid[16] = {0xBF,0xAA,0x23,0xE9,0x58,0xCB,0x71,0x44,
                                   0xA1,0x19,0xFF,0xFA,0x01,0xE4,0xCE,0x62};
    const uint8_t* format = nullptr;
    const uint8_t* payload = nullptr;
    size_t formatSize = 0u, payloadSize = 0u;
    for (uint64_t position = 12u; position < riffEnd;) {
        if (riffEnd - position < 8u) {
            error = "The ATRAC3plus RIFF contains a truncated chunk header.";
            return false;
        }
        const auto* chunk = input.data() + size_t(position);
        const uint64_t length = storylandPmfReadLittle32(chunk + 4u);
        const uint64_t dataStart = position + 8u;
        if (length > riffEnd - dataStart || (length & 1u && length == riffEnd - dataStart)) {
            error = "The ATRAC3plus RIFF contains a truncated chunk.";
            return false;
        }
        if (std::memcmp(chunk, "fmt ", 4u) == 0) {
            if (format) { error = "The ATRAC3plus RIFF contains duplicate format chunks."; return false; }
            format = input.data() + size_t(dataStart); formatSize = size_t(length);
        } else if (std::memcmp(chunk, "data", 4u) == 0) {
            if (payload) { error = "The ATRAC3plus RIFF contains multiple data chunks."; return false; }
            payload = input.data() + size_t(dataStart); payloadSize = size_t(length);
        }
        position = dataStart + length + (length & 1u);
    }
    if (!format || formatSize < 44u || !payload ||
        storylandPmfReadLittle16(format) != 0xFFFEu ||
        !std::equal(atracGuid, atracGuid + sizeof(atracGuid), format + 24u)) {
        error = "The selected RIFF file is not a supported ATRAC3plus stream.";
        return false;
    }
    if (original.frameStride <= 8u || original.encoded.empty() ||
        original.encoded.size() % original.frameStride != 0u ||
        storylandPmfReadLittle16(format + 2u) != original.channels ||
        storylandPmfReadLittle32(format + 4u) != 44100u ||
        storylandPmfReadLittle16(format + 12u) != original.frameStride - 8u ||
        storylandPmfReadBig16(format + 42u) != original.frameFormat) {
        error = "The ATRAC3plus sample rate, channels or frame format differ from the original PMF.";
        return false;
    }
    const size_t count = original.encoded.size() / original.frameStride;
    const size_t rawStride = original.frameStride - 8u;
    if (count > std::numeric_limits<size_t>::max() / rawStride || payloadSize != count * rawStride) {
        error = "The ATRAC3plus file must contain the same number of frames as the original PMF.";
        return false;
    }
    std::vector<uint8_t> prepared;
    prepared.reserve(original.encoded.size());
    for (size_t index = 0; index < count; ++index) {
        const auto originalHeader = original.encoded.begin() + index * original.frameStride;
        prepared.insert(prepared.end(), originalHeader, originalHeader + 8u);
        prepared.insert(prepared.end(), payload + index * rawStride, payload + (index + 1u) * rawStride);
    }
    frames = std::move(prepared);
    error.clear();
    return true;
}

inline bool storylandPmfReplaceNativeVideo(const std::vector<uint8_t>& original,
                                           const std::vector<uint8_t>& donor,
                                           std::vector<uint8_t>& result,
                                           std::string& error) {
    StorylandPmfAudioStream originalAudio, donorAudio;
    if (!storylandPmfParseNativeAudio(original, originalAudio, error) ||
        !storylandPmfParseNativeAudio(donor, donorAudio, error)) return false;
    if (!std::equal(original.begin() + 0x54u, original.begin() + 0x60u, donor.begin() + 0x54u) ||
        originalAudio.channels != donorAudio.channels ||
        originalAudio.frameFormat != donorAudio.frameFormat ||
        originalAudio.encoded.size() != donorAudio.encoded.size() ||
        originalAudio.segments.size() != donorAudio.segments.size()) {
        error = "The donor PMF must have the same movie timeline and compatible audio frame layout.";
        return false;
    }
    for (size_t index = 0; index < originalAudio.segments.size(); ++index) {
        if (originalAudio.segments[index].size != donorAudio.segments[index].size ||
            originalAudio.segments[index].timing != donorAudio.segments[index].timing) {
            error = "The donor PMF audio packet timing differs from the original movie.";
            return false;
        }
    }
    const auto findVideoDescriptor = [](const std::vector<uint8_t>& bytes) -> const uint8_t* {
        const size_t count = storylandPmfReadBig16(bytes.data() + 0x80u);
        const uint8_t* video = nullptr;
        for (size_t index = 0; index < count; ++index) {
            const uint8_t* entry = bytes.data() + 0x82u + index * 16u;
            if (entry[0] == 0xE0u) {
                if (video) return nullptr;
                video = entry;
            }
        }
        return video;
    };
    const uint8_t* originalVideo = findVideoDescriptor(original);
    const uint8_t* donorVideo = findVideoDescriptor(donor);
    if (!originalVideo || !donorVideo || originalVideo[12] != donorVideo[12] ||
        originalVideo[13] != donorVideo[13]) {
        error = "The donor PMF must have one video stream with the original frame dimensions.";
        return false;
    }
    return storylandPmfReplaceNativeAudio(donor, originalAudio.encoded, result, error);
}
