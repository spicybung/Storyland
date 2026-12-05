#pragma once

#include "src/storyland/storyland_compressed_audio.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <functional>

class StorylandPmfAudio {
public:
    using Reader = std::function<bool(uint64_t, uint8_t*, size_t)>;

    StorylandPmfAudio() = default;
    StorylandPmfAudio(const StorylandPmfAudio&) = delete;
    StorylandPmfAudio& operator=(const StorylandPmfAudio&) = delete;
    ~StorylandPmfAudio() { closeDecoder(); }

    bool open(const std::filesystem::path& path, std::string& error,
              const std::atomic<bool>* cancelled = nullptr) {
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        const auto end = input.tellg();
        if (!input || end < 0) {
            reset();
            return fail(error, "Could not open PMF audio source.");
        }
        const bool opened = openStreaming(uint64_t(end),
            [&input](uint64_t offset, uint8_t* bytes, size_t count) {
                input.seekg(std::streamoff(offset));
                return bool(input.read(reinterpret_cast<char*>(bytes), std::streamsize(count)));
            }, error, cancelled);
        cancellation = nullptr;
        return opened;
    }

    // The reader is consumed during preparation. An optional cancellation
    // token remains active during playback and seek until the next open.
    bool openStreaming(uint64_t size, const Reader& reader, std::string& error,
                       const std::atomic<bool>* cancelled = nullptr) {
        reset();
        if (cancelled && cancelled->load(std::memory_order_acquire))
            return fail(error, "PMF audio preparation cancelled.");
        cancellation = cancelled;
        if (!demux(size, reader, error) || !validateFrames(error) || !openDecoder(error)) {
            reset();
            return false;
        }
        error.clear();
        return true;
    }

    bool read(std::vector<int16_t>& samples, bool& eof, std::string& error) {
        samples.clear();
        error.clear();
        eof = false;
        if (!codec) return fail(error, "PMF audio is not open.");
        if (isCancelled()) return fail(error, "PMF audio decoding cancelled.");
        if (frameIndex == frameCount()) {
            eof = true;
            return true;
        }
        if (!decodeNext(error) || !storylandAppendAudioFrameS16(frame, samples, error)) {
            samples.clear();
            return false;
        }
        return true;
    }

    bool seek(double seconds, std::vector<int16_t>& primed, std::string& error,
              const std::function<bool()>& cancelled = {}) {
        primed.clear();
        if (!codec || !std::isfinite(seconds) || seconds < 0)
            return fail(error, "Invalid PMF audio seek.");
        if (isCancelled() || (cancelled && cancelled())) return fail(error, "PMF audio seek cancelled.");
        if (seconds >= duration()) {
            frameIndex = frameCount();
            error.clear();
            return true;
        }
        const uint64_t sample = uint64_t(seconds * sampleRate);
        const size_t targetFrame = size_t(sample / frameSamples);
        // ATRAC3plus carries transform overlap, gain and synthesis filter state
        // across packets. Re-open on rewind to reproduce uninterrupted playback.
        if (targetFrame < frameIndex && !openDecoder(error)) return false;
        while (frameIndex < targetFrame) {
            if (isCancelled() || (cancelled && cancelled())) return fail(error, "PMF audio seek cancelled.");
            if (!decodeNext(error)) return false;
        }
        bool eof = false;
        if (!read(primed, eof, error)) return false;
        if (!eof) primed.erase(primed.begin(), primed.begin() + size_t(sample % frameSamples) * channels);
        return true;
    }

    uint32_t rate() const { return sampleRate; }
    uint16_t channelCount() const { return channels; }
    double startSeconds() const { return firstTimestamp; }
    double duration() const { return sampleRate ? double(frameCount()) * frameSamples / sampleRate : 0; }

private:
    static constexpr unsigned frameSamples = 2048;
    static constexpr size_t maxCompressedBytes = 256u * 1024 * 1024;
    std::vector<uint8_t> audio;
    size_t frameIndex = 0, stride = 0;
    uint32_t sampleRate = 0;
    uint16_t channels = 0;
    double firstTimestamp = -1;
    const std::atomic<bool>* cancellation = nullptr;
    AVCodecContext* codec = nullptr;
    AVFrame* frame = nullptr;
    AVPacket* packet = nullptr;

    static bool fail(std::string& error, const char* reason) { error = reason; return false; }
    static uint16_t big16(const uint8_t* p) { return uint16_t((unsigned(p[0]) << 8) | p[1]); }
    static uint32_t big32(const uint8_t* p) { return (uint32_t(big16(p)) << 16) | big16(p + 2); }
    size_t frameCount() const { return stride ? audio.size() / stride : 0; }
    bool isCancelled() const { return cancellation && cancellation->load(std::memory_order_acquire); }

    bool demux(uint64_t size, const Reader& reader, std::string& error) {
        std::array<uint8_t, 0x82> header{};
        if (!reader || size < header.size() || !reader(0, header.data(), header.size()) ||
            std::memcmp(header.data(), "PSMF0014", 8) != 0)
            return fail(error, "Invalid PSP movie header.");
        const uint64_t streamStart = big32(header.data() + 8);
        const uint64_t streamBytes = big32(header.data() + 12);
        const unsigned entries = big16(header.data() + 0x80);
        if (!entries || header.size() + uint64_t(entries) * 16 > streamStart ||
            streamStart > size || !streamBytes || streamBytes > size - streamStart)
            return fail(error, "Invalid PMF stream table or program stream bounds.");
        int channelId = -1;
        for (unsigned index = 0; index < entries; ++index) {
            if (isCancelled()) return fail(error, "PMF audio preparation cancelled.");
            std::array<uint8_t, 16> entry{};
            if (!reader(header.size() + uint64_t(index) * entry.size(), entry.data(), entry.size()))
                return fail(error, "Truncated PMF stream descriptor.");
            if (entry[0] != 0xbd || entry[1] >= 0x10) continue;
            if ((entry[14] != 1 && entry[14] != 2) || entry[15] != 2) continue;
            channelId = entry[1];
            channels = entry[14];
            sampleRate = 44100;
            break;
        }
        if (channelId < 0) return fail(error, "No supported ATRAC3plus track in this PMF.");

        const uint64_t end = streamStart + streamBytes;
        uint64_t position = streamStart;
        while (position < end) {
            if (isCancelled()) return fail(error, "PMF audio preparation cancelled.");
            std::array<uint8_t, 14> head{};
            const size_t available = size_t(std::min<uint64_t>(head.size(), end - position));
            if (available < 4 || !reader(position, head.data(), available) ||
                head[0] != 0 || head[1] != 0 || head[2] != 1)
                return fail(error, "Invalid PMF program stream start code.");
            const uint8_t id = head[3];
            if (id == 0xb9) break;
            if (id == 0xba) {
                if (available < 14 || (head[4] & 0xc0) != 0x40)
                    return fail(error, "Invalid PMF MPEG-2 pack header.");
                const size_t length = 14 + (head[13] & 7);
                if (length > end - position) return fail(error, "Truncated PMF pack header.");
                position += length;
                continue;
            }
            if (available < 6 || id < 0xbb)
                return fail(error, "Invalid PMF program stream packet.");
            const uint64_t packetEnd = position + 6 + big16(head.data() + 4);
            if (packetEnd > end) return fail(error, "Truncated PMF program stream packet.");
            if (id == 0xbd) {
                if (packetEnd - position < 9 || (head[6] & 0xc0) != 0x80)
                    return fail(error, "Invalid PMF private PES header.");
                const uint64_t payload = position + 9 + head[8];
                std::array<uint8_t, 4> substream{};
                if (payload + substream.size() > packetEnd ||
                    !reader(payload, substream.data(), substream.size()))
                    return fail(error, "Truncated PMF private channel header.");
                if (substream[0] == channelId) {
                    if (audio.empty() && (head[7] & 0x80)) {
                        const uint8_t* pts = head.data() + 9;
                        if (head[8] < 5 || (pts[0] >> 4) != (head[7] >> 6) ||
                            !(pts[0] & 1) || !(pts[2] & 1) || !(pts[4] & 1))
                            return fail(error, "Invalid PMF audio presentation timestamp.");
                        const uint64_t ticks = (uint64_t((pts[0] >> 1) & 7) << 30) |
                            (uint64_t(pts[1]) << 22) | (uint64_t(pts[2] >> 1) << 15) |
                            (uint64_t(pts[3]) << 7) | (pts[4] >> 1);
                        firstTimestamp = double(ticks) / 90000.0;
                    }
                    const uint64_t data = payload + substream.size();
                    const size_t count = size_t(packetEnd - data);
                    if (count > maxCompressedBytes - audio.size())
                        return fail(error, "PMF compressed audio exceeds the supported size.");
                    if (count) {
                        const size_t start = audio.size();
                        audio.resize(start + count);
                        if (!reader(data, audio.data() + start, count))
                            return fail(error, "Truncated PMF ATRAC3plus packet.");
                    }
                }
            }
            position = packetEnd;
        }
        return true;
    }

    bool validateFrames(std::string& error) {
        if (audio.size() < 8) return fail(error, "PMF contains no ATRAC3plus frame.");
        const uint16_t format = big16(audio.data() + 2);
        if ((format >> 13) != 1 || ((format >> 10) & 7) != channels)
            return fail(error, "PMF stream descriptor and ATRAC3plus frame format disagree.");
        stride = 8 + size_t((format & 0x3ff) + 1) * 8;
        if (audio.size() % stride) return fail(error, "Incomplete ATRAC3plus frame in PMF.");
        for (size_t offset = 0; offset < audio.size(); offset += stride) {
            if (isCancelled()) return fail(error, "PMF audio preparation cancelled.");
            if (big16(audio.data() + offset) != 0x0fd0 || big16(audio.data() + offset + 2) != format)
                return fail(error, "Invalid or changing ATRAC3plus frame header in PMF.");
        }
        return true;
    }

    bool openDecoder(std::string& error) {
        closeDecoder();
        const AVCodec* decoder = avcodec_find_decoder(AV_CODEC_ID_ATRAC3P);
        if (!decoder) return fail(error, "FFmpeg ATRAC3plus decoder is unavailable.");
        codec = avcodec_alloc_context3(decoder);
        frame = av_frame_alloc();
        packet = av_packet_alloc();
        if (!codec || !frame || !packet) {
            closeDecoder();
            return fail(error, "Could not allocate the PMF ATRAC3plus decoder.");
        }
        codec->block_align = int(stride - 8);
        codec->sample_rate = int(sampleRate);
        av_channel_layout_default(&codec->ch_layout, channels);
        const int result = avcodec_open2(codec, decoder, nullptr);
        if (result < 0) {
            error = "Could not open the PMF ATRAC3plus decoder: " + storylandAudioCodecError(result);
            closeDecoder();
            return false;
        }
        frameIndex = 0;
        return true;
    }

    bool decodeNext(std::string& error) {
        av_packet_unref(packet);
        av_frame_unref(frame);
        int result = av_new_packet(packet, codec->block_align);
        if (result >= 0) {
            std::memcpy(packet->data, audio.data() + frameIndex * stride + 8, size_t(packet->size));
            result = avcodec_send_packet(codec, packet);
        }
        if (result >= 0) result = avcodec_receive_frame(codec, frame);
        if (result < 0) {
            error = "Could not decode PMF ATRAC3plus frame: " + storylandAudioCodecError(result);
            return false;
        }
        if (frame->nb_samples != frameSamples || frame->sample_rate != int(sampleRate) ||
            frame->ch_layout.nb_channels != channels)
            return fail(error, "Unexpected sample count or format in PMF ATRAC3plus frame.");
        ++frameIndex;
        return true;
    }

    void closeDecoder() {
        av_packet_free(&packet);
        av_frame_free(&frame);
        avcodec_free_context(&codec);
    }
    void reset() {
        closeDecoder();
        audio.clear();
        frameIndex = stride = 0;
        channels = 0;
        sampleRate = 0;
        firstTimestamp = -1;
        cancellation = nullptr;
    }
};
