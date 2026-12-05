#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

// Reconstruct ATRAC3plus access units from one PSP private PES channel.
// The caller supplies the four-byte private substream header and optional PES
// PTS. A PTS is attached only to its indicated access unit, never guessed for
// intervening frames. This class does not decode or play audio.
class StorylandPspPmfAudioFrames {
public:
    struct Frame {
        std::uint16_t format = 0;
        std::uint32_t sampleRate = 0;
        std::uint32_t channels = 0;
        std::int64_t pts90k = -1;
        std::array<std::uint8_t, 8> header{};
        std::vector<std::uint8_t> data;
    };

    explicit StorylandPspPmfAudioFrames(std::uint8_t channel = 0) : channel_(channel) {}

    void reset() {
        partial_.clear();
        expectedHeaderSize_ = 0;
        partialPts_ = -1;
        ended_ = false;
    }

    bool push(const std::uint8_t* payload, std::size_t size,
              std::vector<Frame>& frames, std::string& error, std::int64_t pts90k = -1) {
        if (!payload || size < 4 || size > 1024u * 1024u) {
            error = "Invalid PSP PMF audio packet size."; return false;
        }
        if (payload[0] != channel_) { error.clear(); return true; }
        if (payload[1] != 0) { error = "Unsupported PSP PMF audio substream header."; return false; }
        if (ended_) { error = "PSP PMF audio continued after its end marker."; return false; }
        const auto continuation = std::uint16_t((unsigned(payload[2]) << 8) | payload[3]);
        if (continuation == 0xffffu) {
            error = "PSP PMF audio packets without an access-unit start are not implemented.";
            return false;
        }
        const std::size_t prior = partial_.size();
        const std::size_t bytes = size - 4;
        if (!prior && continuation != 0) {
            error = "PSP PMF audio begins in the middle of an ATRAC frame."; return false;
        }
        if (prior && continuation == 0) {
            error = "Invalid PSP PMF audio frame continuation."; return false;
        }
        std::vector<std::uint8_t> input = partial_;
        input.insert(input.end(), payload + 4, payload + size);
        if (pts90k < -1 || (pts90k >= 0 && std::uint64_t(pts90k) >= (std::uint64_t(1) << 33))) {
            error = "Invalid PSP PMF audio presentation timestamp."; return false;
        }
        const std::size_t anchor = prior + continuation;
        if (pts90k >= 0 && anchor >= input.size()) {
            error = "PSP PMF audio timestamp refers to an unavailable access unit."; return false;
        }
        std::size_t expectedHeaderSize = expectedHeaderSize_;
        if (prior) {
            if (prior + continuation > 8208) {
                error = "PSP PMF audio continuation is too large."; return false;
            }
            if (expectedHeaderSize && expectedHeaderSize != prior + continuation) {
                error = "Inconsistent PSP PMF audio continuation."; return false;
            }
            expectedHeaderSize = prior + continuation;
            if (input.size() >= 4) {
                std::size_t length = 0;
                std::uint16_t format = 0;
                if (!frameLength(input.data(), input.size(), length, format, error)) return false;
                if (length != expectedHeaderSize) {
                    error = "PSP PMF audio continuation disagrees with its ATRAC header."; return false;
                }
            } else if (continuation < bytes) {
                error = "Invalid PSP PMF partial ATRAC header."; return false;
            }
        }
        std::vector<Frame> produced;
        std::size_t offset = 0;
        std::int64_t nextPartialPts = prior ? partialPts_ : -1;
        while (offset < input.size()) {
            const auto framePts = pts90k >= 0 && offset == anchor ? pts90k :
                                  (offset == 0 && prior ? partialPts_ : -1);
            const auto available = input.size() - offset;
            if (input[offset] != 0x0f || (available >= 2 && input[offset + 1] != 0xd0)) {
                error = "Invalid PSP PMF ATRAC sync word."; return false;
            }
            if (available < 4) { nextPartialPts = framePts; break; }
            std::size_t length = 0;
            std::uint16_t format = 0;
            if (!frameLength(input.data() + offset, available, length, format, error)) return false;
            if (available < length) { nextPartialPts = framePts; break; }
            Frame frame;
            frame.format = format;
            frame.sampleRate = 44100;
            frame.channels = (format >> 10) & 7u;
            frame.pts90k = framePts;
            std::copy_n(input.begin() + offset, frame.header.size(), frame.header.begin());
            frame.data.assign(input.begin() + offset + 8, input.begin() + offset + length);
            produced.push_back(std::move(frame));
            offset += length;
            expectedHeaderSize = 0;
            nextPartialPts = -1;
        }
        std::vector<std::uint8_t> next(input.begin() + offset, input.end());
        if (next.size() > 8208) { error = "PSP PMF ATRAC frame exceeds its limit."; return false; }
        partial_ = std::move(next);
        expectedHeaderSize_ = expectedHeaderSize;
        partialPts_ = nextPartialPts;
        frames.insert(frames.end(), std::make_move_iterator(produced.begin()),
                      std::make_move_iterator(produced.end()));
        error.clear();
        return true;
    }

    bool finish(std::string& error) {
        if (!partial_.empty()) { error = "PSP PMF audio ends with an incomplete ATRAC frame."; return false; }
        ended_ = true;
        error.clear();
        return true;
    }

private:
    static bool frameLength(const std::uint8_t* bytes, std::size_t size,
                            std::size_t& length, std::uint16_t& format, std::string& error) {
        if (size < 4 || bytes[0] != 0x0f || bytes[1] != 0xd0) {
            error = "Invalid PSP PMF ATRAC frame header."; return false;
        }
        format = std::uint16_t((unsigned(bytes[2]) << 8) | bytes[3]);
        const auto rate = (format >> 13) & 7u;
        const auto channels = (format >> 10) & 7u;
        if (rate != 1 || (channels != 1 && channels != 2)) {
            error = "Unsupported PSP PMF ATRAC format."; return false;
        }
        length = 8u + (std::size_t(format & 0x3ffu) + 1u) * 8u;
        return true;
    }

    std::uint8_t channel_ = 0;
    std::vector<std::uint8_t> partial_;
    std::size_t expectedHeaderSize_ = 0;
    std::int64_t partialPts_ = -1;
    bool ended_ = false;
};
