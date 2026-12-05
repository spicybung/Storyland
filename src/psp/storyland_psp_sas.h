#pragma once

#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_vag.h"
#include "storyland_psp_sas_hall.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

// Partial SAS core. Guest memory is treated as an opaque identity; the private
// firmware structure is not emulated. Voice mixing supports only explicitly
// configured linear/direct envelopes, variable pitch and VAG block loops.
// Pitch uses linear interpolation, an approximation of PSP hardware filtering.
class StorylandPspSas {
public:
    enum class Result { Unhandled, Completed, Failed };

    bool active() const { return initialized_; }
    void reset() { *this = StorylandPspSas{}; }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, std::string& error) {
        if (imported.library != "sceSasCore") return Result::Unhandled;
        const auto nid = imported.nid;
        if (nid == 0x42778a9fu) {
            const auto address = cpu.gpr[4];
            const auto grain = cpu.gpr[5];
            const auto voices = cpu.gpr[6];
            const auto mode = cpu.gpr[7];
            const auto sampleRate = cpu.gpr[8];
            if ((address & 63u) || !bus.canAccessRamRange(address, 0xe20u))
                return complete(cpu, 0x80420005u, error);
            if (grain < 64 || grain > 2048 || (grain & 63u) || voices != 32 ||
                mode > 1 || sampleRate != 44100) {
                error = "Unsupported or invalid PSP SAS initialization arguments.";
                return Result::Failed;
            }
            if (initialized_) {
                error = "Reinitializing a PSP SAS core is not implemented.";
                return Result::Failed;
            }
            initialized_ = true;
            core_ = address;
            grain_ = grain;
            mode_ = mode;
            return complete(cpu, 0, error);
        }
        switch (nid) {
        case 0xbd11b7c2u: case 0xe175ef66u: case 0x2c8e6ab3u:
        case 0x787d04d5u: case 0x74ae582au: case 0x99944089u:
        case 0x76f01acau: case 0xa3589d81u: case 0x50a14dfcu: case 0xad84d37fu:
        case 0x440ca7d8u: case 0x019b25ebu: case 0x9ec3676au:
        case 0x5f9529f6u: case 0xa0cf2fa4u: case 0x68a46b95u:
        case 0x33d4ab37u: case 0xf983b186u: case 0xd5a229c9u:
        case 0x267a6dd2u: break;
        default:
            error = "This PSP SAS core operation is not implemented.";
            return Result::Failed;
        }
        if (!initialized_ || cpu.gpr[4] != core_) return complete(cpu, 0x80420100u, error);
        switch (nid) {
        case 0x33d4ab37u:
            if (cpu.gpr[5] != 0xffffffffu && cpu.gpr[5] > 8u)
                return complete(cpu, 0x80420020u, error);
            if (effectType_ != cpu.gpr[5]) hall_ = StorylandPspSasHall{};
            effectType_ = cpu.gpr[5];
            return complete(cpu, 0, error);
        case 0xf983b186u:
            if (mode_ != 0) { error = "PSP SAS multichannel effects are not implemented."; return Result::Failed; }
            dryEnabled_ = cpu.gpr[5] != 0;
            wetEnabled_ = cpu.gpr[6] != 0;
            return complete(cpu, 0, error);
        case 0xd5a229c9u:
            if (mode_ != 0) { error = "PSP SAS multichannel effects are not implemented."; return Result::Failed; }
            if (cpu.gpr[5] > 0x1000u || cpu.gpr[6] > 0x1000u)
                return complete(cpu, 0x80420023u, error);
            effectVolume_[0] = cpu.gpr[5];
            effectVolume_[1] = cpu.gpr[6];
            return complete(cpu, 0, error);
        case 0x267a6dd2u:
            if (mode_ != 0) { error = "PSP SAS multichannel effects are not implemented."; return Result::Failed; }
            if (cpu.gpr[5] >= 128u) return complete(cpu, 0x80420022u, error);
            if (cpu.gpr[6] >= 128u) return complete(cpu, 0x80420021u, error);
            // Delay and feedback are retained for the unimplemented echo and
            // delay effects; the hall approximation uses its own fixed decay.
            effectDelay_ = cpu.gpr[5];
            effectFeedback_ = cpu.gpr[6];
            return complete(cpu, 0, error);
        case 0xbd11b7c2u: return complete(cpu, grain_, error);
        case 0xe175ef66u: return complete(cpu, mode_, error);
        case 0x2c8e6ab3u: return complete(cpu, pause_, error);
        case 0x787d04d5u:
            if (cpu.gpr[6]) pause_ |= cpu.gpr[5]; else pause_ &= ~cpu.gpr[5];
            return complete(cpu, 0, error);
        case 0x74ae582au:
            if (cpu.gpr[5] >= 32) return complete(cpu, 0x80420010u, error);
            return complete(cpu, voices_[cpu.gpr[5]].height, error);
        case 0x68a46b95u: return complete(cpu, endFlags_, error);
        case 0x99944089u: {
            const auto voice = cpu.gpr[5];
            const auto address = cpu.gpr[6];
            const auto size = cpu.gpr[7];
            const auto loop = cpu.gpr[8];
            if (voice >= 32) return complete(cpu, 0x80420010u, error);
            if (!size || (size & 15u)) return complete(cpu, 0x80420014u, error);
            if (loop > 1) return complete(cpu, 0x80420015u, error);
            if (!bus.canAccessRamRange(address, size)) return complete(cpu, 0x80420005u, error);
            if (voices_[voice].playing) { error = "Changing a playing PSP SAS voice is not implemented."; return Result::Failed; }
            voices_[voice].address = address;
            voices_[voice].size = size;
            voices_[voice].loop = loop != 0;
            return complete(cpu, 0, error);
        }
        case 0xad84d37fu:
            if (cpu.gpr[5] >= 32) return complete(cpu, 0x80420010u, error);
            if (cpu.gpr[6] < 1 || cpu.gpr[6] > 0x4000) return complete(cpu, 0x80420012u, error);
            voices_[cpu.gpr[5]].pitch = cpu.gpr[6];
            voices_[cpu.gpr[5]].pitchSet = true;
            return complete(cpu, 0, error);
        case 0x440ca7d8u: {
            if (cpu.gpr[5] >= 32) return complete(cpu, 0x80420010u, error);
            std::array<std::int32_t, 4> volume{};
            for (unsigned i=0; i<4; ++i) {
                const auto raw = cpu.gpr[6+i];
                const auto value = raw <= 0x7fffffffu ? std::int64_t(raw) : std::int64_t(raw) - 0x100000000ll;
                if (value < -0x1000 || value > 0x1000) return complete(cpu, 0x80420018u, error);
                volume[i] = static_cast<std::int32_t>(value);
            }
            voices_[cpu.gpr[5]].volume = volume;
            voices_[cpu.gpr[5]].volumeSet = true;
            return complete(cpu, 0, error);
        }
        case 0x019b25ebu: case 0x9ec3676au: {
            const auto voice = cpu.gpr[5], mask = cpu.gpr[6];
            if (voice >= 32) return complete(cpu, 0x80420010u, error);
            for (unsigned i=0; i<4; ++i) {
                if (!(mask & (1u<<i))) continue;
                const auto value = cpu.gpr[7+i];
                if (nid == 0x019b25ebu && value > 0x7fffffffu) return complete(cpu, 0x80420019u, error);
                if (nid == 0x9ec3676au && value > 5) return complete(cpu, 0x80420013u, error);
                if (nid == 0x9ec3676au && voices_[voice].playing && !supportedCurve(i, value)) {
                    error = "Changing a playing PSP SAS voice to this envelope curve is not implemented.";
                    return Result::Failed;
                }
            }
            for (unsigned i=0; i<4; ++i) if (mask & (1u<<i)) {
                if (nid == 0x019b25ebu) voices_[voice].rates[i] = cpu.gpr[7+i];
                else voices_[voice].curves[i] = cpu.gpr[7+i];
            }
            if (nid == 0x019b25ebu) voices_[voice].rateMask |= mask & 15u;
            else voices_[voice].curveMask |= mask & 15u;
            return complete(cpu, 0, error);
        }
        case 0x5f9529f6u:
            if (cpu.gpr[5] >= 32) return complete(cpu, 0x80420010u, error);
            if (cpu.gpr[6] > 0x40000000u) return complete(cpu, 0x80420019u, error);
            voices_[cpu.gpr[5]].sustain = cpu.gpr[6];
            voices_[cpu.gpr[5]].sustainSet = true;
            return complete(cpu, 0, error);
        case 0x76f01acau: {
            const auto index = cpu.gpr[5];
            if (index >= 32) return complete(cpu, 0x80420010u, error);
            auto& voice = voices_[index];
            if (voice.playing || (pause_ & (1u<<index))) return complete(cpu, 0x80420016u, error);
            if (!voice.size || !voice.pitchSet || !voice.volumeSet ||
                voice.rateMask != 15 ||
                voice.curves[0] != 0 || (voice.curves[1] != 1 && voice.curves[1] != 5) ||
                (voice.curves[2] != 0 && voice.curves[2] != 1 && voice.curves[2] != 5) ||
                (voice.curves[3] != 1 && voice.curves[3] != 5)) {
                error = "PSP SAS voice requires unsupported configuration: voice=" + std::to_string(index) +
                    " size=" + std::to_string(voice.size) +
                    " pitch=" + std::to_string(voice.pitch) +
                    " pitchSet=" + std::to_string(voice.pitchSet) +
                    " volumeSet=" + std::to_string(voice.volumeSet) +
                    " rateMask=" + std::to_string(voice.rateMask) +
                    " curveMask=" + std::to_string(voice.curveMask) +
                    " sustainSet=" + std::to_string(voice.sustainSet) +
                    " curves=" + std::to_string(voice.curves[0]) + "," +
                    std::to_string(voice.curves[1]) + "," +
                    std::to_string(voice.curves[2]) + "," +
                    std::to_string(voice.curves[3]);
                return Result::Failed;
            }
            voice.playing = true; voice.keyPressed = true; voice.stage = 0; voice.height = 0;
            voice.position = 0; voice.sampleIndex = 28; voice.endBlock = false;
            voice.loopPosition = 0; voice.loopPending = false;
            voice.pitchPhase = 0; voice.pitchPrimed = false; voice.pitchNextValid = false;
            voice.decoder = {};
            return complete(cpu, 0, error);
        }
        case 0xa0cf2fa4u: {
            const auto index = cpu.gpr[5];
            if (index >= 32) return complete(cpu, 0x80420010u, error);
            if (!voices_[index].playing || !voices_[index].keyPressed || (pause_ & (1u<<index)))
                return complete(cpu, 0x80420016u, error);
            voices_[index].keyPressed = false;
            voices_[index].stage = 3;
            return complete(cpu, 0, error);
        }
        case 0xa3589d81u: case 0x50a14dfcu: {
            if (mode_ != 0) {
                error = "PSP SAS multichannel output is not implemented.";
                return Result::Failed;
            }
            const auto destination = cpu.gpr[5];
            const auto bytes = grain_ * 4u;
            const bool mixExisting = nid == 0x50a14dfcu;
            if (mixExisting && (cpu.gpr[6] > 0x1000u || cpu.gpr[7] > 0x1000u))
                return complete(cpu, 0x80420018u, error);
            if (!bus.canAccessRamRange(destination, bytes)) return complete(cpu, 0x80420005u, error);
            const auto outputBegin = destination & 0x1fffffffu;
            const auto outputEnd = std::uint64_t(outputBegin) + bytes;
            for (const auto& voice : voices_) {
                if (!voice.playing) continue;
                if (wetEnabled_ && effectType_ != 4u && effectType_ != 0xffffffffu &&
                    (voice.volume[2] || voice.volume[3])) {
                    error = "This PSP SAS reverb effect is not implemented.";
                    return Result::Failed;
                }
                const auto sourceBegin = voice.address & 0x1fffffffu;
                const auto sourceEnd = std::uint64_t(sourceBegin) + voice.size;
                if (outputBegin < sourceEnd && sourceBegin < outputEnd) {
                    error = "Overlapping PSP SAS source and output is not implemented.";
                    return Result::Failed;
                }
            }
            auto staged = voices_;
            auto stagedHall = hall_;
            std::array<std::uint8_t, 8192> output{};
            for (std::uint32_t frame=0; frame<grain_; ++frame) {
                std::int64_t left = 0, right = 0, sendLeft = 0, sendRight = 0;
                if (mixExisting) {
                    std::uint32_t packed = 0;
                    if (!bus.read32(destination + frame * 4u, packed)) {
                        error = "Cannot read PSP SAS input buffer.";
                        return Result::Failed;
                    }
                    const auto signedSample = [](std::uint32_t value) {
                        return value < 0x8000u ? std::int32_t(value) : std::int32_t(value) - 0x10000;
                    };
                    left = std::int64_t(signedSample(packed & 0xffffu)) * cpu.gpr[6] / 4096;
                    right = std::int64_t(signedSample(packed >> 16)) * cpu.gpr[7] / 4096;
                }
                for (unsigned i=0; i<32; ++i) {
                    auto& voice = staged[i];
                    if (!voice.playing || (pause_ & (1u<<i))) continue;
                    std::int32_t sample = 0;
                    if (!nextSample(voice, bus, sample, error)) return Result::Failed;
                    if (dryEnabled_) {
                        left += std::int64_t(sample)*voice.volume[0]/4096;
                        right += std::int64_t(sample)*voice.volume[1]/4096;
                    }
                    sendLeft += std::int64_t(sample)*voice.volume[2]/4096;
                    sendRight += std::int64_t(sample)*voice.volume[3]/4096;
                }
                if (effectType_ == 4u) {
                    const auto clampSend = [](std::int64_t value) {
                        return static_cast<std::int32_t>(std::max<std::int64_t>(-32768, std::min<std::int64_t>(32767, value)));
                    };
                    const auto wet = stagedHall.process(clampSend(sendLeft), clampSend(sendRight));
                    if (wetEnabled_) {
                        left += std::int64_t(wet[0]) * effectVolume_[0] / 4096;
                        right += std::int64_t(wet[1]) * effectVolume_[1] / 4096;
                    }
                }
                const auto writeSample = [&output, frame](unsigned channel, std::int64_t value) {
                    const auto limited = std::max<std::int64_t>(-32768, std::min<std::int64_t>(32767, value));
                    const auto bits = static_cast<std::uint16_t>(static_cast<std::int16_t>(limited));
                    output[frame*4+channel*2] = std::uint8_t(bits);
                    output[frame*4+channel*2+1] = std::uint8_t(bits >> 8);
                };
                writeSample(0, left); writeSample(1, right);
            }
            if (!bus.loadBytes(destination, output.data(), bytes)) {
                error = "Cannot write PSP SAS output buffer.";
                return Result::Failed;
            }
            voices_ = std::move(staged);
            hall_ = std::move(stagedHall);
            endFlags_ = 0;
            for (unsigned i=0; i<32; ++i) if (!voices_[i].playing) endFlags_ |= 1u << i;
            return complete(cpu, 0, error);
        }
        default:
            error = "This PSP SAS core operation is not implemented.";
            return Result::Failed;
        }
    }

private:
    struct Voice {
        std::uint32_t address = 0, size = 0, pitch = 0x1000;
        bool loop = false, playing = false, keyPressed = false, sustainSet = false, endBlock = false;
        bool loopPending = false;
        bool pitchSet = false, volumeSet = false;
        std::array<std::int32_t,4> volume{};
        // PPSSPP's reference defaults; direct hardware verification is pending.
        std::array<std::uint32_t,4> rates{}, curves{{0, 1, 1, 1}};
        std::uint32_t rateMask = 0, curveMask = 0, sustain = 0, height = 0, stage = 0;
        std::uint32_t position = 0, sampleIndex = 28, loopPosition = 0;
        std::uint32_t pitchPhase = 0;
        std::int32_t pitchCurrent = 0, pitchNext = 0;
        bool pitchPrimed = false, pitchNextValid = false;
        StorylandPspVagDecoder decoder;
        std::array<std::int16_t,28> samples{};
    };
    static bool supportedCurve(unsigned stage, std::uint32_t curve) {
        if (stage == 0) return curve == 0;
        if (stage == 1 || stage == 3) return curve == 1 || curve == 5;
        return curve == 0 || curve == 1 || curve == 5;
    }
    static bool nextSourceSample(Voice& voice, StorylandPspBus& bus, std::int32_t& result, bool& valid, std::string& error) {
        result = 0;
        valid = false;
        if (voice.sampleIndex == 28) {
            if (voice.loopPending && voice.loop && voice.keyPressed) {
                voice.position = voice.loopPosition;
                voice.endBlock = false;
            }
            voice.loopPending = false;
            if (voice.endBlock || voice.position >= voice.size) return true;
            std::array<std::uint8_t,16> block{};
            for (unsigned i=0; i<16; ++i)
                if (!bus.read8(voice.address + voice.position + i, block[i])) {
                    error = "Cannot read PSP SAS VAG block."; return false;
                }
            std::uint8_t flags = 0;
            if (!storylandPspDecodeVagBlock(voice.decoder, block, voice.samples, flags, error)) return false;
            // VAG flag 6 marks the first loop block; flag 3 marks the final
            // loop block, which must finish before the read position wraps.
            if (flags == 6u) voice.loopPosition = voice.position;
            voice.loopPending = flags == 3u && voice.loop;
            voice.endBlock = (flags & 1u) != 0;
            voice.position += 16; voice.sampleIndex = 0;
        }
        result = voice.samples[voice.sampleIndex++];
        valid = true;
        return true;
    }
    static bool nextSample(Voice& voice, StorylandPspBus& bus, std::int32_t& result, std::string& error) {
        result = 0;
        if (!voice.pitchPrimed) {
            bool valid = false;
            if (!nextSourceSample(voice, bus, voice.pitchCurrent, valid, error)) return false;
            if (!valid) { voice.playing = false; voice.height = 0; return true; }
            if (!nextSourceSample(voice, bus, voice.pitchNext, voice.pitchNextValid, error)) return false;
            voice.pitchPrimed = true;
        }
        const std::int64_t interpolated = std::int64_t(voice.pitchCurrent) * (4096u - voice.pitchPhase) +
            std::int64_t(voice.pitchNextValid ? voice.pitchNext : 0) * voice.pitchPhase;
        result = static_cast<std::int32_t>((interpolated / 4096) * voice.height / 0x40000000ll);
        const auto stage = voice.stage;
        std::int64_t height = voice.height;
        if (voice.curves[stage] == 0) height += voice.rates[stage];
        else if (voice.curves[stage] == 1) height -= voice.rates[stage];
        else height = voice.rates[stage];
        const bool belowSustain = stage == 1 && height < std::int64_t(voice.sustain);
        height = std::max<std::int64_t>(0, std::min<std::int64_t>(0x40000000ll, height));
        voice.height = static_cast<std::uint32_t>(height);
        if (stage == 0 && height == 0x40000000ll) voice.stage = 1;
        else if (belowSustain) voice.stage = 2;
        else if (stage >= 2 && height == 0) voice.playing = false;
        voice.pitchPhase += voice.pitch;
        while (voice.playing && voice.pitchPhase >= 4096u) {
            voice.pitchPhase -= 4096u;
            if (!voice.pitchNextValid) { voice.playing = false; voice.height = 0; break; }
            voice.pitchCurrent = voice.pitchNext;
            if (!nextSourceSample(voice, bus, voice.pitchNext, voice.pitchNextValid, error)) return false;
        }
        return true;
    }
    static Result complete(StorylandPspCpu& cpu, std::uint32_t value, std::string& error) {
        cpu.returnFromHostFunction(value);
        error.clear();
        return Result::Completed;
    }
    bool initialized_ = false;
    std::uint32_t core_ = 0, grain_ = 0, mode_ = 0, pause_ = 0, endFlags_ = 0xffffffffu;
    std::uint32_t effectType_ = 0xffffffffu;
    std::uint32_t effectDelay_ = 0, effectFeedback_ = 0;
    std::array<std::uint32_t, 2> effectVolume_{};
    bool dryEnabled_ = true, wetEnabled_ = false;
    StorylandPspSasHall hall_;
    std::array<Voice, 32> voices_{};
};
