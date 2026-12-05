#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifdef STORYLAND_PSP_AV_FFMPEG
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
#include <libavutil/mem.h>
#include <libavutil/samplefmt.h>
}
#endif

// Raw ATRAC frame decoding backend. This deliberately does not infer PSP
// work-area fields, scheduling, error codes or Media Engine state; callers
// must supply format parameters established by the guest codec configuration.
class StorylandPspAudiocodecDecoder {
public:
    StorylandPspAudiocodecDecoder() = default;
    StorylandPspAudiocodecDecoder(const StorylandPspAudiocodecDecoder&) = delete;
    StorylandPspAudiocodecDecoder& operator=(const StorylandPspAudiocodecDecoder&) = delete;
    ~StorylandPspAudiocodecDecoder() { close(); }

    bool open(std::uint32_t codecType, unsigned channels, unsigned blockSize,
              unsigned codingMode, std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if ((codecType != 0x1000u && codecType != 0x1001u) ||
            (channels != 1 && channels != 2) || !blockSize || blockSize > 4096 ||
            (codecType == 0x1001u && (codingMode > 1 || (codingMode && channels != 2) ||
             (blockSize != channels*96 && blockSize != channels*152 && blockSize != channels*192)))) {
            error = "Unsupported PSP raw ATRAC codec parameters."; return false;
        }
        const auto id = codecType == 0x1000u ? AV_CODEC_ID_ATRAC3P : AV_CODEC_ID_ATRAC3;
        const AVCodec* codec = avcodec_find_decoder(id);
        if (!codec) { error = "The requested FFmpeg ATRAC decoder is unavailable."; return false; }
        AVCodecContext* context = avcodec_alloc_context3(codec);
        AVFrame* frame = av_frame_alloc();
        AVPacket* packet = av_packet_alloc();
        if (!context || !frame || !packet) {
            avcodec_free_context(&context);av_frame_free(&frame);av_packet_free(&packet);
            error = "Cannot allocate the PSP audio decoder."; return false;
        }
        context->sample_rate = 44100;
        context->block_align = int(blockSize);
        av_channel_layout_default(&context->ch_layout, int(channels));
        if (codecType == 0x1001u) {
            // FFmpeg's ATRAC3 decoder requires the 14-byte WAVE-format extra
            // data: coding mode at +6/+8 and frame factor at +10.
            context->extradata = static_cast<std::uint8_t*>(av_mallocz(14 + AV_INPUT_BUFFER_PADDING_SIZE));
            if (!context->extradata) {
                avcodec_free_context(&context);av_frame_free(&frame);av_packet_free(&packet);
                error = "Cannot allocate ATRAC3 codec parameters."; return false;
            }
            context->extradata_size = 14;
            context->extradata[0] = 1;
            context->extradata[6] = static_cast<std::uint8_t>(codingMode);
            context->extradata[8] = static_cast<std::uint8_t>(codingMode);
            context->extradata[10] = 1;
        }
        if (avcodec_open2(context, codec, nullptr) < 0) {
            avcodec_free_context(&context);av_frame_free(&frame);av_packet_free(&packet);
            error = "Cannot initialize the PSP ATRAC decoder."; return false;
        }
        close();context_=context;frame_=frame;packet_=packet;
        codecType_=codecType;channels_=channels;blockSize_=blockSize;
        error.clear();return true;
#else
        (void)codecType;(void)channels;(void)blockSize;(void)codingMode;
        error = "This build does not include the PSP FFmpeg codec backend.";return false;
#endif
    }

    bool decode(const std::uint8_t* data, std::size_t bytes,
                std::vector<std::int16_t>& samples, std::string& error) {
#ifdef STORYLAND_PSP_AV_FFMPEG
        if (!context_ || !data || bytes != blockSize_) {
            error = "Invalid PSP raw ATRAC packet.";return false;
        }
        av_packet_unref(packet_);av_frame_unref(frame_);
        if (av_new_packet(packet_, int(bytes)) < 0) {
            error = "Cannot allocate the PSP audio packet.";return false;
        }
        std::memcpy(packet_->data, data, bytes);
        if (avcodec_send_packet(context_, packet_) < 0 || avcodec_receive_frame(context_, frame_) < 0) {
            error = "Cannot decode the PSP ATRAC packet.";return false;
        }
        const int channels = frame_->ch_layout.nb_channels;
        const int expectedSamples = codecType_ == 0x1000u ? 2048 : 1024;
        const auto format = AVSampleFormat(frame_->format);
        if (channels != int(channels_) || frame_->nb_samples != expectedSamples || !frame_->extended_data ||
            !frame_->extended_data[0] || ((format==AV_SAMPLE_FMT_FLTP || format==AV_SAMPLE_FMT_S16P) &&
            channels==2 && !frame_->extended_data[1]) ||
            (format!=AV_SAMPLE_FMT_FLTP && format!=AV_SAMPLE_FMT_S16P && format!=AV_SAMPLE_FMT_S16)) {
            error = "Unsupported PSP ATRAC decoder output format.";return false;
        }
        std::vector<std::int16_t> output(std::size_t(expectedSamples)*channels_);
        for(int i=0;i<expectedSamples;++i)for(int channel=0;channel<channels;++channel) {
            std::int16_t sample = 0;
            if(format==AV_SAMPLE_FMT_FLTP) {
                auto value=reinterpret_cast<const float*>(frame_->extended_data[channel])[i];
                if(!std::isfinite(value))value=0;
                value=std::clamp(value,-1.0f,1.0f);
                sample=std::int16_t(std::clamp(std::lrint(value*32768.0f),-32768L,32767L));
            } else if(format==AV_SAMPLE_FMT_S16P)
                sample=reinterpret_cast<const std::int16_t*>(frame_->extended_data[channel])[i];
            else sample=reinterpret_cast<const std::int16_t*>(frame_->extended_data[0])[i*channels+channel];
            output[std::size_t(i)*channels_+std::size_t(channel)]=sample;
        }
        samples=std::move(output);error.clear();return true;
#else
        (void)data;(void)bytes;(void)samples;
        error = "This build does not include the PSP FFmpeg codec backend.";return false;
#endif
    }

    void close() {
#ifdef STORYLAND_PSP_AV_FFMPEG
        av_packet_free(&packet_);av_frame_free(&frame_);avcodec_free_context(&context_);
        codecType_=channels_=blockSize_=0;
#endif
    }
private:
#ifdef STORYLAND_PSP_AV_FFMPEG
    AVCodecContext* context_ = nullptr;
    AVFrame* frame_ = nullptr;
    AVPacket* packet_ = nullptr;
    unsigned codecType_=0,channels_=0,blockSize_=0;
#endif
};
