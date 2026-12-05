#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_guest_reservations.h"
#include "storyland_psp_audiocodec_decoder.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Bounded fallback for a PSP firmware service which is not present in the
// supplied game files. The work-area layout comes from uOFW's public
// avcodec_audiocodec.h. The ATRAC3/ATRAC3plus defaults follow JPCSP's explicitly
// incomplete CheckNeedMem implementation; they have not been verified on PSP
// hardware. This is a memory requirement query, not decoder initialization.
// The EDRAM fallback reserves bounded kernel-partition RAM; it is not a model
// of Media Engine memory or hardware protection. Decoder state is maintained
// per work area. The currently supported packet format is raw 44.1 kHz stereo
// ATRAC3plus with a frame length encoded in the guest work area. Firmware
// decode latency, Media Engine execution and other formats remain unmodeled.
class StorylandPspAudiocodec {
public:
    enum class Result { Unhandled, Completed, Failed };

    void reset() { decoders_.clear(); allocations_.clear(); }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspElfImage& image,
                const StorylandPspExperimentalKernel& kernel,
                StorylandPspGuestReservations& reservations, std::string& error) {
        if (imported.library != "sceAudiocodec") return Result::Unhandled;
        if (imported.nid == 0x5b37eb1du)
            return initialize(cpu, bus, error);
        if (imported.nid == 0x70a703f8u)
            return decode(cpu, bus, error);
        if (imported.nid == 0x3a20a200u)
            return allocate(cpu, bus, image, kernel, reservations, error);
        if (imported.nid == 0x29681260u)
            return release(cpu, bus, image, reservations, error);
        if (imported.nid != 0x9d3f790cu) return Result::Unhandled;
        const auto codecType = cpu.gpr[5];
        if (codecType != 0x1000u && codecType != 0x1001u) {
            error = "PSP audio codec memory query supports ATRAC3 and ATRAC3plus only.";
            return Result::Failed;
        }
        const auto address = cpu.gpr[4];
        if ((address & 3u) != 0 || !bus.canAccessRamRange(address, 108)) {
            error = "Invalid PSP audio codec work area.";
            return Result::Failed;
        }
        if (!bus.write32(address, 0x05100601u) ||
            !bus.write32(address + 16u, codecType == 0x1000u ? 0x7bc0u : 0x3de0u) ||
            (codecType == 0x1000u && (!bus.write32(address + 52u, 44100u) ||
             !bus.write32(address + 60u, 2u) || !bus.write32(address + 64u, 0x2e8u)))) {
            error = "Cannot write PSP audio codec work area.";
            return Result::Failed;
        }
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

private:
    struct DecoderState {
        std::uint32_t codecType = 0;
        std::uint32_t frameBytes = 0;
        std::uint32_t format = 0;
        bool priming = true;
        std::unique_ptr<StorylandPspAudiocodecDecoder> decoder;
    };

    Result initialize(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        const auto area = cpu.gpr[4];
        const auto codecType = cpu.gpr[5];
        if ((area & 3u) || !bus.canAccessRamRange(area, 108)) {
            error = "Invalid PSP audio codec work area."; return Result::Failed;
        }
        if (codecType != 0x1000u) {
            error = "PSP audio codec initialization supports ATRAC3plus only."; return Result::Failed;
        }
        const auto key = area & 0x1fffffffu;
        const auto allocation = allocations_.find(key);
        std::uint32_t edram = 0, initialized = 0, headerMode = 0;
        if (allocation == allocations_.end() || !bus.read32(area + 12u, edram) ||
            (edram & 0x1fffffffu) != allocation->second) {
            error = "PSP audio codec initialization needs its EDRAM reservation.";
            return Result::Failed;
        }
        if (!bus.read32(area + 20u, initialized) || initialized != 1u ||
            !bus.read32(area + 48u, headerMode) || headerMode != 0u) {
            error = "Unsupported PSP ATRAC3plus initialization or packet header mode.";
            return Result::Failed;
        }
        // The first two format bytes are a big-endian ATRAC3plus stream
        // descriptor even though the surrounding work area is little-endian.
        std::uint8_t formatHigh = 0, formatLow = 0;
        if (!bus.read8(area + 40u, formatHigh) || !bus.read8(area + 41u, formatLow)) {
            error = "Cannot read PSP ATRAC3plus format."; return Result::Failed;
        }
        const unsigned format = (unsigned(formatHigh) << 8u) | formatLow;
        const unsigned rateIndex = format >> 13u;
        const unsigned channels = (format >> 10u) & 7u;
        const unsigned frameBytes = ((format & 0x3ffu) + 1u) * 8u;
        if (rateIndex != 1u || channels != 2u || frameBytes > 4096u) {
            error = "Unsupported PSP ATRAC3plus rate, channels or frame length.";
            return Result::Failed;
        }
        DecoderState state;
        state.codecType = codecType;
        state.frameBytes = frameBytes;
        state.format = format;
        state.decoder = std::make_unique<StorylandPspAudiocodecDecoder>();
        if (!state.decoder->open(codecType, channels, frameBytes, 0, error))
            return Result::Failed;
        constexpr unsigned sampleRate = 44100u;
        const auto bitrate = std::uint32_t((std::uint64_t(frameBytes) * 8u * sampleRate) / 2048u / 1000u);
        if (!bus.write32(area + 8u, 0) || !bus.write32(area + 52u, sampleRate) ||
            !bus.write32(area + 60u, channels) || !bus.write32(area + 64u, frameBytes) ||
            !bus.write32(area + 68u, bitrate) || !bus.write32(area + 72u, 2u)) {
            error = "Cannot write PSP audio codec format fields."; return Result::Failed;
        }
        decoders_.insert_or_assign(key, std::move(state));
        cpu.returnFromHostFunction(0);
        error.clear(); return Result::Completed;
    }

    static bool overlaps(std::uint32_t first, std::size_t firstSize,
                         std::uint32_t second, std::size_t secondSize) {
        const auto a = std::uint64_t(first & 0x1fffffffu);
        const auto b = std::uint64_t(second & 0x1fffffffu);
        return a < b + secondSize && b < a + firstSize;
    }

    Result decode(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        const auto area = cpu.gpr[4];
        if ((area & 3u) || !bus.canAccessRamRange(area, 108)) {
            error = "Invalid PSP audio codec work area."; return Result::Failed;
        }
        const auto key = area & 0x1fffffffu;
        const auto found = decoders_.find(key);
        if (found == decoders_.end() || cpu.gpr[5] != found->second.codecType) {
            error = "PSP audio decoder is not initialized for this work area.";
            return Result::Failed;
        }
        auto& state = found->second;
        std::uint32_t input = 0, output = 0, headerMode = 0, length = 0, initialized = 0;
        std::uint32_t outputChannels = 0, edram = 0;
        std::uint8_t formatHigh = 0, formatLow = 0;
        if (!bus.read32(area + 12u, edram) || !bus.read32(area + 20u, initialized) ||
            !bus.read32(area + 24u, input) ||
            !bus.read32(area + 32u, output) || !bus.read32(area + 48u, headerMode) ||
            !bus.read32(area + 64u, length) || !bus.read32(area + 72u, outputChannels) ||
            !bus.read8(area + 40u, formatHigh) ||
            !bus.read8(area + 41u, formatLow)) {
            error = "Cannot read PSP audio codec packet fields."; return Result::Failed;
        }
        const auto allocation = allocations_.find(key);
        if (allocation == allocations_.end() || (edram & 0x1fffffffu) != allocation->second ||
            initialized != 1u || headerMode != 0u || outputChannels != 2u ||
            length != state.frameBytes ||
            ((unsigned(formatHigh) << 8u) | formatLow) != state.format) {
            error = "PSP ATRAC3plus format changed without reinitialization.";
            return Result::Failed;
        }
        constexpr std::size_t outputBytes = 2048u * 2u * sizeof(std::int16_t);
        if (!bus.canAccessRamRange(input, state.frameBytes) ||
            !bus.canAccessRamRange(output, outputBytes) ||
            overlaps(input, state.frameBytes, output, outputBytes) ||
            overlaps(input, state.frameBytes, area, 108) ||
            overlaps(output, outputBytes, area, 108)) {
            error = "Invalid or overlapping PSP audio codec buffers."; return Result::Failed;
        }
        std::vector<std::uint8_t> packet(state.frameBytes);
        for (std::size_t i = 0; i < packet.size(); ++i) {
            if (!bus.read8(input + std::uint32_t(i), packet[i])) {
                error = "Cannot read PSP audio codec frame."; return Result::Failed;
            }
        }
        std::vector<std::int16_t> samples;
        if (!state.decoder->decode(packet.data(), packet.size(), samples, error)) {
            decoders_.erase(found);
            return Result::Failed;
        }
        if (samples.size() != outputBytes / sizeof(std::int16_t)) {
            decoders_.erase(found);
            error = "Unexpected PSP ATRAC3plus output size."; return Result::Failed;
        }
        const auto written = state.priming ? 0u : std::uint32_t(outputBytes);
        if (!state.priming) {
            std::vector<std::uint8_t> pcm(outputBytes);
            for (std::size_t i = 0; i < samples.size(); ++i) {
                const auto sample = static_cast<std::uint16_t>(samples[i]);
                pcm[i * 2u] = std::uint8_t(sample);
                pcm[i * 2u + 1u] = std::uint8_t(sample >> 8u);
            }
            if (!bus.loadBytes(output, pcm.data(), pcm.size())) {
                decoders_.erase(found);
                error = "Cannot write PSP audio codec output."; return Result::Failed;
            }
        }
        if (!bus.write32(area + 8u, 0) || !bus.write32(area + 28u, state.frameBytes) ||
            !bus.write32(area + 36u, written)) {
            decoders_.erase(found);
            error = "Cannot write PSP audio codec result fields."; return Result::Failed;
        }
        state.priming = false;
        cpu.returnFromHostFunction(0);
        error.clear(); return Result::Completed;
    }

    Result allocate(StorylandPspCpu& cpu, StorylandPspBus& bus,
                    StorylandPspElfImage& image, const StorylandPspExperimentalKernel& kernel,
                    StorylandPspGuestReservations& reservations, std::string& error) {
        const auto area = cpu.gpr[4];
        const auto codecType = cpu.gpr[5];
        if ((area & 3u) || !bus.canAccessRamRange(area, 108)) {
            error = "Invalid PSP audio codec work area."; return Result::Failed;
        }
        if (codecType != 0x1000u && codecType != 0x1001u) {
            error = "Unsupported PSP audio codec EDRAM type."; return Result::Failed;
        }
        const auto key = area & 0x1fffffffu;
        if (key < 0x08300000u && std::uint64_t(key) + 108u > 0x08010000u) {
            error = "PSP audio codec work area overlaps the reserved kernel allocation pool.";
            return Result::Failed;
        }
        if (allocations_.count(key)) {
            error = "PSP audio codec work area already owns EDRAM."; return Result::Failed;
        }
        std::uint32_t required = 0;
        if (!bus.read32(area + 16u, required) || !required || required > 2u * 1024u * 1024u) {
            error = "Unsupported PSP audio codec EDRAM requirement."; return Result::Failed;
        }
        std::uint32_t reserved = 0;
        if (!reservations.reserve(bus, image, kernel, required, 64u,
                                  0x08010000u, 0x08300000u, reserved, error))
            return Result::Failed;
        if (!bus.write32(area + 12u, reserved)) {
            std::string rollbackError;
            reservations.release(bus, image, reserved, rollbackError);
            error = "Cannot write PSP audio codec EDRAM address."; return Result::Failed;
        }
        allocations_.emplace(key, reserved);
        cpu.returnFromHostFunction(0);
        error.clear(); return Result::Completed;
    }

    Result release(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspElfImage& image,
                   StorylandPspGuestReservations& reservations, std::string& error) {
        const auto area = cpu.gpr[4];
        if ((area & 3u) || !bus.canAccessRamRange(area, 108)) {
            error = "Invalid PSP audio codec work area."; return Result::Failed;
        }
        const auto allocation = allocations_.find(area & 0x1fffffffu);
        if (allocation == allocations_.end()) {
            error = "PSP audio codec work area has no EDRAM reservation."; return Result::Failed;
        }
        if (!reservations.release(bus, image, allocation->second, error)) return Result::Failed;
        decoders_.erase(area & 0x1fffffffu);
        allocations_.erase(allocation);
        if (!bus.write32(area + 12u, 0)) {
            error = "Cannot clear PSP audio codec EDRAM address."; return Result::Failed;
        }
        cpu.returnFromHostFunction(0);
        error.clear(); return Result::Completed;
    }

    std::unordered_map<std::uint32_t, std::uint32_t> allocations_;
    std::unordered_map<std::uint32_t, DecoderState> decoders_;
};
