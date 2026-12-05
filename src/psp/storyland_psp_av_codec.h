#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#ifdef STORYLAND_PSP_AV_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
#include <libavutil/samplefmt.h>
}
#endif

// The host codec is only one part of PSP AVCODEC. PSP codec work areas,
// graphics output, timing and the sceAudiocodec/sceVideocodec calls still
// require their own guest implementations.
class StorylandPspAvCodec {
public:
    StorylandPspAvCodec() = default;
    StorylandPspAvCodec(const StorylandPspAvCodec&) = delete;
    StorylandPspAvCodec& operator=(const StorylandPspAvCodec&) = delete;
    ~StorylandPspAvCodec() { close(); }

    static bool available(std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (!avcodec_find_decoder(AV_CODEC_ID_ATRAC3P) || !avcodec_find_decoder(AV_CODEC_ID_H264)) {
            error = "The PSP AVCODEC backend needs FFmpeg ATRAC3plus and H.264 decoders.";
            return false;
        }
        error.clear();
        return true;
#else
        error = "This build does not include the PSP FFmpeg codec backend.";
        return false;
#endif
    }

    bool openAtrac3Plus(unsigned sampleRate, unsigned channels, unsigned packetSize, std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (sampleRate != 44100 || (channels != 1 && channels != 2) ||
            packetSize == 0 || packetSize > 65536) {
            error = "Unsupported PSP ATRAC3plus format.";
            return false;
        }
        const AVCodec* definition = avcodec_find_decoder(AV_CODEC_ID_ATRAC3P);
        if (!definition) { error = "FFmpeg ATRAC3plus decoder is unavailable."; return false; }
        AVCodecContext* next = avcodec_alloc_context3(definition);
        AVFrame* nextFrame = av_frame_alloc();
        AVPacket* nextPacket = av_packet_alloc();
        if (!next || !nextFrame || !nextPacket) {
            avcodec_free_context(&next);
            av_frame_free(&nextFrame);
            av_packet_free(&nextPacket);
            error = "Could not allocate the PSP ATRAC3plus decoder.";
            return false;
        }
        next->sample_rate = int(sampleRate);
        next->block_align = int(packetSize);
        av_channel_layout_default(&next->ch_layout, int(channels));
        if (avcodec_open2(next, definition, nullptr) < 0) {
            avcodec_free_context(&next);
            av_frame_free(&nextFrame);
            av_packet_free(&nextPacket);
            error = "Could not open the PSP ATRAC3plus decoder.";
            return false;
        }
        close();
        context_ = next;
        frame_ = nextFrame;
        packet_ = nextPacket;
        error.clear();
        return true;
#else
        (void)sampleRate; (void)channels; (void)packetSize;
        error = "This build does not include the PSP FFmpeg codec backend.";
        return false;
#endif
    }

    bool decodeAtrac3Plus(const std::uint8_t* input, std::size_t size,
                          std::vector<std::int16_t>& samples, std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (!context_ || !input || size != std::size_t(context_->block_align)) {
            error = "Invalid PSP ATRAC3plus packet.";
            return false;
        }
        av_packet_unref(packet_);
        av_frame_unref(frame_);
        if (av_new_packet(packet_, int(size)) < 0) { error = "Could not allocate an audio packet."; return false; }
        std::memcpy(packet_->data, input, size);
        if (avcodec_send_packet(context_, packet_) < 0 || avcodec_receive_frame(context_, frame_) < 0) {
            error = "Could not decode the PSP ATRAC3plus packet.";
            return false;
        }
        const int count = frame_->nb_samples;
        const int channels = frame_->ch_layout.nb_channels;
        const auto format = AVSampleFormat(frame_->format);
        if (count <= 0 || count > 8192 || (channels != 1 && channels != 2) ||
            !frame_->extended_data || !frame_->extended_data[0] ||
            ((format == AV_SAMPLE_FMT_FLTP || format == AV_SAMPLE_FMT_S16P) && channels == 2 && !frame_->extended_data[1]) ||
            (format != AV_SAMPLE_FMT_FLTP && format != AV_SAMPLE_FMT_S16P && format != AV_SAMPLE_FMT_S16)) {
            error = "The PSP ATRAC3plus decoder returned an unsupported sample format.";
            return false;
        }
        std::vector<std::int16_t> next(std::size_t(count) * std::size_t(channels));
        for (int i = 0; i < count; ++i) {
            for (int channel = 0; channel < channels; ++channel) {
                std::int16_t value = 0;
                if (format == AV_SAMPLE_FMT_FLTP) {
                    float sample = reinterpret_cast<const float*>(frame_->extended_data[channel])[i];
                    if (!std::isfinite(sample)) sample = 0;
                    sample = std::max(-1.0f, std::min(1.0f, sample));
                    const long scaled = std::lrint(sample * 32768.0f);
                    value = std::int16_t(std::max(-32768L, std::min(32767L, scaled)));
                } else if (format == AV_SAMPLE_FMT_S16P) {
                    value = reinterpret_cast<const std::int16_t*>(frame_->extended_data[channel])[i];
                } else {
                    value = reinterpret_cast<const std::int16_t*>(frame_->extended_data[0])[i * channels + channel];
                }
                next[std::size_t(i) * std::size_t(channels) + std::size_t(channel)] = value;
            }
        }
        samples = std::move(next);
        error.clear();
        return true;
#else
        (void)input; (void)size; (void)samples;
        error = "This build does not include the PSP FFmpeg codec backend.";
        return false;
#endif
    }

    void close() {
#ifdef STORYLAND_PSP_AV_FFMPEG
        av_packet_free(&packet_);
        av_frame_free(&frame_);
        avcodec_free_context(&context_);
#endif
    }

private:
#ifdef STORYLAND_PSP_AV_FFMPEG
    AVCodecContext* context_ = nullptr;
    AVFrame* frame_ = nullptr;
    AVPacket* packet_ = nullptr;
#endif
};
