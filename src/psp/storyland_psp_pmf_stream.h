#pragma once

#include "storyland_psp_pmf_video.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

// Incrementally assembles MPEG-PS packets after the PSMF header. This class
// does not read guest RAM or implement the sceMpeg ringbuffer interface.
class StorylandPspPmfStream {
public:
    static constexpr std::size_t MaxChunkBytes = 2048;
    using Packet = StorylandPspPmfDemux::Packet;

    void reset() { pending_.clear(); failed_ = false; }

    bool feed(const std::uint8_t* data, std::size_t size,
              std::vector<Packet>& packets, std::string& error) {
        if (failed_ || (!data && size) || size > MaxChunkBytes) {
            error = "Invalid incremental PSP PSMF input."; return false;
        }
        if (size) pending_.insert(pending_.end(), data, data + size);
        std::size_t consumed = 0;
        while (pending_.size() - consumed >= 4) {
            const auto* p = pending_.data() + consumed;
            const auto remaining = pending_.size() - consumed;
            if (p[0] || p[1] || p[2] != 1) {
                failed_ = true; error = "Invalid PSP PSMF packet start code."; return false;
            }
            std::size_t packetSize = 0;
            if (p[3] == 0xba) {
                if (remaining < 14) break;
                packetSize = 14u + (p[13] & 7u);
            } else if (p[3] == 0xb9) {
                packetSize = 4;
            } else {
                if (remaining < 6) break;
                const auto payloadSize = std::size_t((std::uint16_t(p[4]) << 8) | p[5]);
                if (!payloadSize) {
                    failed_ = true; error = "Unsupported PSP PSMF packet length."; return false;
                }
                packetSize = payloadSize + 6;
            }
            if (remaining < packetSize) break;
            // Reuse exactly the same validated PES and timestamp handling as
            // the complete-file reader, without retaining a whole movie.
            std::vector<std::uint8_t> single(16 + packetSize, 0);
            single[0] = 'P'; single[1] = 'S'; single[2] = 'M'; single[3] = 'F';
            single[4] = '0'; single[5] = '0'; single[6] = '1'; single[7] = '4';
            single[11] = 16;
            const auto length = std::uint32_t(packetSize);
            single[12] = std::uint8_t(length >> 24); single[13] = std::uint8_t(length >> 16);
            single[14] = std::uint8_t(length >> 8); single[15] = std::uint8_t(length);
            std::copy(p, p + packetSize, single.begin() + 16);
            StorylandPspPmfDemux demux;
            Packet packet;
            if (!demux.open(single.data(), single.size(), error)) { failed_ = true; return false; }
            const auto result = demux.next(packet, error);
            if (result == StorylandPspPmfDemux::Result::Error) { failed_ = true; return false; }
            if (result == StorylandPspPmfDemux::Result::Packet) packets.push_back(std::move(packet));
            consumed += packetSize;
        }
        if (consumed) pending_.erase(pending_.begin(), pending_.begin() + std::ptrdiff_t(consumed));
        // A PES packet is at most its 16-bit length plus the six-byte header.
        if (pending_.size() > std::numeric_limits<std::uint16_t>::max() + 6u) {
            failed_ = true; error = "PSP PSMF packet exceeds its bounded buffer."; return false;
        }
        error.clear(); return true;
    }

    bool finish(std::string& error) const {
        if (failed_ || !pending_.empty()) {
            error = "Truncated incremental PSP PSMF stream."; return false;
        }
        error.clear(); return true;
    }
private:
    std::vector<std::uint8_t> pending_;
    bool failed_ = false;
};
