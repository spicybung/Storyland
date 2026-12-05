#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#ifdef STORYLAND_PSP_AV_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/pixfmt.h>
}
#endif

// PSMF program-stream demultiplexing and host H.264 decoding primitives.
// These do not implement sceMpeg, the ME scheduler, audio, or PSP display.
class StorylandPspPmfDemux {
public:
    static constexpr std::int64_t NoTimestamp = -1;
    struct Header {
        std::uint32_t version = 0;
        std::uint32_t streamOffset = 0;
        std::uint32_t streamSize = 0;
    };
    struct Packet {
        std::uint8_t streamId = 0;
        std::int64_t pts90k = NoTimestamp;
        std::int64_t dts90k = NoTimestamp;
        std::vector<std::uint8_t> payload;
    };
    enum class Result { Packet, End, Error };

    // Header inspection only requires the first 16 bytes; the caller can
    // validate that the declared stream exists when the rest is available.
    static bool inspect(const std::uint8_t* data, std::size_t size,
                        Header& header, std::string& error) {
        if (!data || size < 16 || std::memcmp(data, "PSMF", 4) != 0) {
            error = "Invalid PSP PSMF header."; return false;
        }
        Header next;
        next.version = read32(data + 4);
        next.streamOffset = read32(data + 8);
        next.streamSize = read32(data + 12);
        if (next.streamOffset < 16 || !next.streamSize ||
            std::uint64_t(next.streamOffset) + next.streamSize > std::numeric_limits<std::uint32_t>::max()) {
            error = "Invalid PSP PSMF program-stream range."; return false;
        }
        header = next;
        error.clear(); return true;
    }

    // Caller keeps input alive until close(), open(), or destruction.
    bool open(const std::uint8_t* data, std::size_t size, std::string& error) {
        close();
        Header header;
        if (!inspect(data, size, header, error)) return false;
        const auto offset = header.streamOffset;
        const auto length = header.streamSize;
        if (offset > size || length > size - offset) {
            error = "Invalid PSP PSMF program-stream range."; return false;
        }
        data_ = data; position_ = offset; end_ = std::size_t(offset) + length;
        error.clear(); return true;
    }
    void close() { data_ = nullptr; position_ = end_ = 0; }

    Result next(Packet& packet, std::string& error) {
        if (!data_) { error = "PSP PSMF is not open."; return Result::Error; }
        while (position_ < end_) {
            const auto p = position_;
            if (end_ - p < 4 || data_[p] || data_[p + 1] || data_[p + 2] != 1) {
                error = "Invalid PSP PSMF packet start code."; return Result::Error;
            }
            const std::uint8_t id = data_[p + 3];
            if (id == 0xba) {
                if (end_ - p < 14 || (data_[p + 4] & 0xc0) != 0x40) {
                    error = "Unsupported PSP PSMF pack header."; return Result::Error;
                }
                const auto bytes = std::size_t(14 + (data_[p + 13] & 7));
                if (bytes > end_ - p) { error = "Truncated PSP PSMF pack."; return Result::Error; }
                position_ += bytes;
                continue;
            }
            if (id == 0xb9) { position_ += 4; continue; }
            if (end_ - p < 6) { error = "Truncated PSP PSMF packet header."; return Result::Error; }
            const auto length = std::size_t((std::uint16_t(data_[p + 4]) << 8) | data_[p + 5]);
            if (length > end_ - p - 6 || !length) {
                error = "Unsupported or truncated PSP PSMF packet length."; return Result::Error;
            }
            const auto next = p + 6 + length;
            if ((id < 0xe0 || id > 0xef) && id != 0xbd) {
                position_ = next; continue;
            }
            if (length < 3 || (data_[p + 6] & 0xc0) != 0x80) {
                error = "Unsupported PSP PSMF PES header."; return Result::Error;
            }
            const auto flags = data_[p + 7];
            const auto headerLength = std::size_t(data_[p + 8]);
            if (headerLength > length - 3) { error = "Truncated PSP PSMF PES header."; return Result::Error; }
            Packet result;
            result.streamId = id;
            const auto timestampFlags = flags & 0xc0;
            if (timestampFlags == 0x40 || (timestampFlags && headerLength < 5) ||
                (timestampFlags == 0xc0 && headerLength < 10)) {
                error = "Invalid PSP PSMF PES timestamps."; return Result::Error;
            }
            if (timestampFlags) {
                if (!readTimestamp(data_ + p + 9, timestampFlags == 0x80 ? 2 : 3, result.pts90k)) {
                    error = "Invalid PSP PSMF presentation timestamp."; return Result::Error;
                }
                result.dts90k = result.pts90k;
                if (timestampFlags == 0xc0 && !readTimestamp(data_ + p + 14, 1, result.dts90k)) {
                    error = "Invalid PSP PSMF decoding timestamp."; return Result::Error;
                }
            }
            result.payload.assign(data_ + p + 9 + headerLength, data_ + next);
            position_ = next;
            packet = std::move(result);
            error.clear(); return Result::Packet;
        }
        error.clear(); return Result::End;
    }
private:
    static std::uint32_t read32(const std::uint8_t* p) {
        return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) |
               (std::uint32_t(p[2]) << 8) | p[3];
    }
    static bool readTimestamp(const std::uint8_t* p, unsigned prefix, std::int64_t& value) {
        if ((p[0] >> 4) != prefix || !(p[0] & 1) || !(p[2] & 1) || !(p[4] & 1)) return false;
        value = (std::int64_t((p[0] >> 1) & 7) << 30) | (std::int64_t(p[1]) << 22) |
                (std::int64_t(p[2] >> 1) << 15) | (std::int64_t(p[3]) << 7) | (p[4] >> 1);
        return true;
    }
    const std::uint8_t* data_ = nullptr;
    std::size_t position_ = 0, end_ = 0;
};

class StorylandPspPmfH264Decoder {
public:
    struct Frame {
        int width = 0, height = 0;
        std::int64_t pts90k = StorylandPspPmfDemux::NoTimestamp;
        bool fullRange = false;
        // Contiguous Y, U, V planes, each without host stride padding.
        std::vector<std::uint8_t> yuv420;
    };
    StorylandPspPmfH264Decoder() = default;
    StorylandPspPmfH264Decoder(const StorylandPspPmfH264Decoder&) = delete;
    StorylandPspPmfH264Decoder& operator=(const StorylandPspPmfH264Decoder&) = delete;
    ~StorylandPspPmfH264Decoder() { close(); }

    bool open(std::string& error) {
        close();
#ifdef STORYLAND_PSP_AV_FFMPEG
        const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_H264);
        if (!codec) { error = "FFmpeg H.264 decoder is unavailable."; return false; }
        parser_ = av_parser_init(AV_CODEC_ID_H264);
        context_ = avcodec_alloc_context3(codec);
        frame_ = av_frame_alloc();
        if (context_) {
            context_->pkt_timebase = AVRational{1, 90000};
            context_->max_pixels = 4096 * 2160;
        }
        if (!parser_ || !context_ || !frame_ || avcodec_open2(context_, codec, nullptr) < 0) {
            close(); error = "FFmpeg H.264 parser or decoder is unavailable."; return false;
        }
        error.clear(); return true;
#else
        error = "This build does not include the PSP FFmpeg codec backend."; return false;
#endif
    }
    void close() {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (parser_) av_parser_close(parser_);
        parser_ = nullptr;
        av_frame_free(&frame_);
        avcodec_free_context(&context_);
        flushed_ = false;
        inputOffset_ = 0;
#endif
    }
    bool submit(const std::uint8_t* data, std::size_t size, std::int64_t pts90k,
                std::int64_t dts90k, std::vector<Frame>& frames, std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (!context_ || flushed_ || (!data && size) || size > 65535 ||
            size > std::uint64_t(std::numeric_limits<std::int64_t>::max() - inputOffset_)) {
            error = "Invalid PSP PSMF H.264 input."; return false;
        }
        std::vector<std::uint8_t> padded(size + AV_INPUT_BUFFER_PADDING_SIZE, 0);
        if (size) std::memcpy(padded.data(), data, size);
        const std::uint8_t* cursor = padded.data();
        int remaining = int(size);
        while (remaining > 0) {
            std::uint8_t* accessUnit = nullptr;
            int accessSize = 0;
            const int used = av_parser_parse2(parser_, context_, &accessUnit, &accessSize,
                cursor, remaining, pts90k < 0 ? AV_NOPTS_VALUE : pts90k,
                dts90k < 0 ? AV_NOPTS_VALUE : dts90k, inputOffset_ + (std::int64_t(size) - remaining));
            if (used < 0 || (!used && !accessSize)) { error = "Invalid PSP H.264 bitstream."; return false; }
            cursor += used; remaining -= used;
            pts90k = dts90k = StorylandPspPmfDemux::NoTimestamp;
            if (accessSize && !send(accessUnit, accessSize, parser_->pts, parser_->dts, frames, error)) return false;
        }
        inputOffset_ += std::int64_t(size);
        error.clear(); return true;
#else
        (void)data; (void)size; (void)pts90k; (void)dts90k; (void)frames;
        error = "This build does not include the PSP FFmpeg codec backend."; return false;
#endif
    }
    bool finish(std::vector<Frame>& frames, std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (!context_ || flushed_) { error = "PSP H.264 decoder is not active."; return false; }
        std::uint8_t* accessUnit = nullptr;
        int accessSize = 0;
        if (av_parser_parse2(parser_, context_, &accessUnit, &accessSize, nullptr, 0,
                            AV_NOPTS_VALUE, AV_NOPTS_VALUE, AV_NOPTS_VALUE) < 0 ||
            (accessSize && !send(accessUnit, accessSize, parser_->pts, parser_->dts, frames, error))) {
            if (error.empty()) error = "Could not finish PSP H.264 parsing.";
            return false;
        }
        if (avcodec_send_packet(context_, nullptr) < 0) {
            error = "Could not flush the PSP H.264 decoder."; return false;
        }
        if (!receive(frames, error)) return false;
        flushed_ = true; error.clear(); return true;
#else
        (void)frames; error = "This build does not include the PSP FFmpeg codec backend."; return false;
#endif
    }
private:
#ifdef STORYLAND_PSP_AV_FFMPEG
    bool send(const std::uint8_t* data, int size, std::int64_t pts, std::int64_t dts,
              std::vector<Frame>& frames, std::string& error) {
        AVPacket* packet = av_packet_alloc();
        if (!packet || av_new_packet(packet, size) < 0) {
            av_packet_free(&packet); error = "Could not allocate a PSP H.264 packet."; return false;
        }
        std::memcpy(packet->data, data, std::size_t(size));
        packet->pts = pts; packet->dts = dts;
        const int status = avcodec_send_packet(context_, packet);
        av_packet_free(&packet);
        if (status < 0) { error = "Could not submit a PSP H.264 access unit."; return false; }
        return receive(frames, error);
    }
    bool receive(std::vector<Frame>& frames, std::string& error) {
        for (;;) {
            const int status = avcodec_receive_frame(context_, frame_);
            if (status == AVERROR(EAGAIN) || status == AVERROR_EOF) return true;
            if (status < 0) { error = "Could not decode a PSP H.264 frame."; return false; }
            const int width = frame_->width, height = frame_->height;
            if (width <= 0 || height <= 0 || width > 4096 || height > 2160 ||
                (width & 1) || (height & 1) ||
                (frame_->format != AV_PIX_FMT_YUV420P && frame_->format != AV_PIX_FMT_YUVJ420P)) {
                error = "Unsupported PSP H.264 frame layout."; return false;
            }
            if (frames.size() >= 32) { error = "Too many PSP H.264 frames in one call."; return false; }
            Frame result;
            result.width = width; result.height = height;
            result.pts90k = frame_->best_effort_timestamp == AV_NOPTS_VALUE ?
                StorylandPspPmfDemux::NoTimestamp : frame_->best_effort_timestamp;
            result.fullRange = frame_->color_range == AVCOL_RANGE_JPEG || frame_->format == AV_PIX_FMT_YUVJ420P;
            result.yuv420.resize(std::size_t(width) * std::size_t(height) * 3 / 2);
            std::size_t offset = 0;
            for (int plane = 0; plane < 3; ++plane) {
                const int planeWidth = plane ? width / 2 : width;
                const int planeHeight = plane ? height / 2 : height;
                for (int row = 0; row < planeHeight; ++row) {
                    std::memcpy(result.yuv420.data() + offset,
                                frame_->data[plane] + std::ptrdiff_t(row) * frame_->linesize[plane],
                                std::size_t(planeWidth));
                    offset += std::size_t(planeWidth);
                }
            }
            frames.push_back(std::move(result));
            av_frame_unref(frame_);
        }
    }
    AVCodecParserContext* parser_ = nullptr;
    AVCodecContext* context_ = nullptr;
    AVFrame* frame_ = nullptr;
    bool flushed_ = false;
    std::int64_t inputOffset_ = 0;
#endif
};
