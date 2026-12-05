#pragma once

#include "storyland_psp_av_codec.h"
#include "storyland_psp_bus.h"
#include "storyland_psp_pmf_audio.h"

#include <cstdint>
#include <string>
#include <vector>

// Decodes one already assembled PMF ATRAC3plus access unit into guest RAM.
// The sceMpeg service owns stream registration, access units, timestamps and
// guest-visible return values. This helper does not play audio or consume a
// frame until the caller explicitly invokes it for sceMpegAtracDecode.
class StorylandPspMpegAudioDecoder {
public:
    static constexpr std::size_t SamplesPerFrame = 2048;
    static constexpr std::size_t PcmBytesPerFrame = SamplesPerFrame * 2u * sizeof(std::int16_t);

    void reset() {
        decoder_.close();
        initialized_ = false;
        failed_ = false;
        packetSize_ = 0;
    }

    bool decode(const StorylandPspPmfAudioFrames::Frame& frame, bool initialize,
                StorylandPspBus& bus, std::uint32_t destination, std::string& error) {
        if (failed_ && !initialize) {
            error = "PSP MPEG audio decoder requires reinitialization after a failure."; return false;
        }
        if (frame.sampleRate != 44100 || frame.channels != 2 || frame.data.empty() || frame.data.size() > 8192) {
            error = "Unsupported PSP MPEG ATRAC audio format."; return false;
        }
        if ((destination & 1u) || !bus.canAccessRamRange(destination, PcmBytesPerFrame)) {
            error = "PSP MPEG audio output is outside aligned guest RAM."; return false;
        }
        if (initialize) {
            if (!decoder_.openAtrac3Plus(frame.sampleRate, frame.channels,
                                         static_cast<unsigned>(frame.data.size()), error)) return false;
            initialized_ = true;
            failed_ = false;
            packetSize_ = frame.data.size();
        }
        if (!initialized_) { error = "PSP MPEG ATRAC decoder has not been initialized."; return false; }
        if (packetSize_ != frame.data.size()) {
            error = "PSP MPEG ATRAC packet size changed without decoder initialization."; return false;
        }
        std::vector<std::int16_t> samples;
        if (!decoder_.decodeAtrac3Plus(frame.data.data(), frame.data.size(), samples, error)) {
            failed_ = true; return false;
        }
        if (samples.size() != SamplesPerFrame * 2u) {
            failed_ = true; error = "PSP MPEG ATRAC decoder returned an unsupported frame size."; return false;
        }
        std::vector<std::uint8_t> bytes(PcmBytesPerFrame);
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const auto bits = static_cast<std::uint16_t>(samples[i]);
            bytes[i * 2u] = static_cast<std::uint8_t>(bits);
            bytes[i * 2u + 1u] = static_cast<std::uint8_t>(bits >> 8u);
        }
        if (!bus.loadBytes(destination, bytes.data(), bytes.size())) {
            failed_ = true; error = "Unable to write PSP MPEG audio samples to guest RAM."; return false;
        }
        error.clear();
        return true;
    }

private:
    StorylandPspAvCodec decoder_;
    std::size_t packetSize_ = 0;
    bool initialized_ = false;
    bool failed_ = false;
};
