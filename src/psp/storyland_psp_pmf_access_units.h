#pragma once

#include "storyland_psp_pmf_video.h"

#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

// Splits Annex-B H.264 PES payloads into encoded access units without decoding
// video. Timestamps absent from the MPEG stream remain explicitly unknown.
class StorylandPspPmfH264AccessUnits {
public:
    struct AccessUnit {
        std::vector<std::uint8_t> bytes;
        std::int64_t pts90k = StorylandPspPmfDemux::NoTimestamp;
        std::int64_t dts90k = StorylandPspPmfDemux::NoTimestamp;
    };
    StorylandPspPmfH264AccessUnits() = default;
    StorylandPspPmfH264AccessUnits(const StorylandPspPmfH264AccessUnits&) = delete;
    StorylandPspPmfH264AccessUnits& operator=(const StorylandPspPmfH264AccessUnits&) = delete;
    ~StorylandPspPmfH264AccessUnits() { close(); }

    bool open(std::string& error) {
        close();
#ifdef STORYLAND_PSP_AV_FFMPEG
        parser_ = av_parser_init(AV_CODEC_ID_H264);
        context_ = avcodec_alloc_context3(avcodec_find_decoder(AV_CODEC_ID_H264));
        if (!parser_ || !context_) { close(); error = "PSP H.264 parser is unavailable."; return false; }
        context_->codec_id = AV_CODEC_ID_H264;
        error.clear(); return true;
#else
        error = "This build does not include the PSP FFmpeg codec backend."; return false;
#endif
    }
    void close() {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (parser_) av_parser_close(parser_);
        parser_ = nullptr;
        avcodec_free_context(&context_);
        offset_ = 0; unframed_ = 0;
#endif
    }
    bool feed(const std::uint8_t* bytes, std::size_t size, std::int64_t pts90k,
              std::int64_t dts90k, std::vector<AccessUnit>& out, std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (!context_ || (!bytes && size) || size > 65535 ||
            size > std::uint64_t(std::numeric_limits<std::int64_t>::max() - offset_)) {
            error = "Invalid PSP H.264 access-unit input."; return false;
        }
        std::vector<std::uint8_t> padded(size + AV_INPUT_BUFFER_PADDING_SIZE, 0);
        if (size) std::memcpy(padded.data(), bytes, size);
        const std::uint8_t* cursor = padded.data();
        int remaining = static_cast<int>(size);
        while (remaining > 0) {
            std::uint8_t* unit = nullptr;
            int unitSize = 0;
            const int used = av_parser_parse2(parser_, context_, &unit, &unitSize, cursor, remaining,
                pts90k < 0 ? AV_NOPTS_VALUE : pts90k, dts90k < 0 ? AV_NOPTS_VALUE : dts90k,
                offset_ + (std::int64_t(size) - remaining));
            if (used < 0 || (!used && !unitSize)) { error = "Invalid PSP H.264 access unit."; return false; }
            cursor += used; remaining -= used;
            unframed_ += std::size_t(used);
            if (unframed_ > 1024u * 1024u || unitSize < 0 || unitSize > 1024 * 1024 || out.size() >= 128) {
                error = "PSP H.264 access-unit limit exceeded."; return false;
            }
            if (unitSize) {
                AccessUnit result;
                result.bytes.assign(unit, unit + unitSize);
                result.pts90k = parser_->pts == AV_NOPTS_VALUE ? StorylandPspPmfDemux::NoTimestamp : parser_->pts;
                result.dts90k = parser_->dts == AV_NOPTS_VALUE ? StorylandPspPmfDemux::NoTimestamp : parser_->dts;
                out.push_back(std::move(result));
                unframed_ = 0;
            }
            pts90k = dts90k = StorylandPspPmfDemux::NoTimestamp;
        }
        offset_ += std::int64_t(size);
        error.clear(); return true;
#else
        (void)bytes; (void)size; (void)pts90k; (void)dts90k; (void)out;
        error = "This build does not include the PSP FFmpeg codec backend."; return false;
#endif
    }
    bool finish(std::vector<AccessUnit>& out, std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (!context_ || out.size() >= 128) { error = "PSP H.264 access-unit parser is not active."; return false; }
        std::uint8_t* unit = nullptr;
        int size = 0;
        if (av_parser_parse2(parser_, context_, &unit, &size, nullptr, 0,
                            AV_NOPTS_VALUE, AV_NOPTS_VALUE, offset_) < 0 || size < 0 || size > 1024 * 1024) {
            error = "Could not finish PSP H.264 access-unit parsing."; return false;
        }
        if (size) {
            AccessUnit result;
            result.bytes.assign(unit, unit + size);
            result.pts90k = parser_->pts == AV_NOPTS_VALUE ? StorylandPspPmfDemux::NoTimestamp : parser_->pts;
            result.dts90k = parser_->dts == AV_NOPTS_VALUE ? StorylandPspPmfDemux::NoTimestamp : parser_->dts;
            out.push_back(std::move(result));
        }
        unframed_ = 0;
        error.clear(); return true;
#else
        (void)out; error = "This build does not include the PSP FFmpeg codec backend."; return false;
#endif
    }
private:
#ifdef STORYLAND_PSP_AV_FFMPEG
    AVCodecParserContext* parser_ = nullptr;
    AVCodecContext* context_ = nullptr;
    std::int64_t offset_ = 0;
    std::size_t unframed_ = 0;
#endif
};
