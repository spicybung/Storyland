#pragma once

#include "storyland_psp_av_codec.h"
#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

// Stereo ATRAC3plus RIFF playback with full buffers and a bounded guest ring.
// ATRAC3, second buffers and firmware scheduling remain unsupported.
class StorylandPspAtrac {
public:
    enum class Result { Unhandled, Completed, Failed };

    void reset() { for (auto& slot : slots_) slot.reset(); }
    bool active() const { for (const auto& slot : slots_) if (slot) return true; return false; }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, bool avCodecLoaded, std::string& error) {
        if (imported.library != "sceAtrac3plus") return Result::Unhandled;
        if (!avCodecLoaded) { error = "PSP AVCODEC must be loaded before ATRAC3plus."; return Result::Failed; }
        switch (imported.nid) {
        case 0x7a20e7afu: return setData(cpu, bus, error, false);
        case 0x0fae370eu: return setData(cpu, bus, error, true);
        case 0x6a8c3cd5u: return decode(cpu, bus, error);
        case 0x61eb33f5u: return release(cpu, error);
        case 0x5d268707u: return streamInfo(cpu, bus, error);
        case 0x7db31251u: return addStream(cpu, bus, error);
        case 0x868120b5u: return setLoop(cpu, error);
        case 0x644e5607u: return seek(cpu, error);
        case 0x2dd3e298u: return seekInfo(cpu, bus, error);
        case 0x31668baau: return query(cpu, bus, error, 0);
        case 0xd6a5f2f7u: return query(cpu, bus, error, 1);
        case 0x36faabfbu: return query(cpu, bus, error, 2);
        case 0x9ae849a7u: return query(cpu, bus, error, 3);
        case 0xa2bba8beu: return soundSamples(cpu, bus, error);
        case 0xa554a158u: return query(cpu, bus, error, 4);
        case 0xfaa4f89bu: return loopStatus(cpu, bus, error);
        default: return Result::Unhandled;
        }
    }

private:
    static constexpr std::uint32_t FrameSamples = 2048;
    static constexpr std::uint32_t DecoderDelay = 368;
    static constexpr std::uint32_t InvalidId = 0x80630005u;
    static constexpr std::uint32_t NoId = 0x80630003u;
    static constexpr std::uint32_t AllDecoded = 0x80630024u;
    static constexpr std::uint32_t BufferEmpty = 0x80630023u;
    static constexpr std::uint32_t NoLoop = 0x80630021u;

    struct Slot {
        StorylandPspAvCodec decoder;
        std::uint32_t dataAddress = 0, dataSize = 0, blockSize = 0;
        std::uint32_t sampleCount = 0, delay = 0, position = 0, nextFrame = 0;
        std::uint32_t bufferAddress = 0, capacity = 0, fileSize = 0, dataOffset = 0, sourceNext = 0;
        std::uint32_t ringRead = 0, ringWrite = 0, ringUsed = 0, initialWrapAt = 0;
        std::uint32_t nextPassBytes = 0;
        std::int32_t loopStart = -1, loopEnd = -1, loops = 0;
        bool circular = false, prefetching = false;
        std::vector<std::int16_t> decoded;
    };

    static bool readBytes(const StorylandPspBus& bus, std::uint32_t address, std::uint8_t* result, std::size_t count) {
        if (!bus.canAccessRamRange(address, count)) return false;
        for (std::size_t i = 0; i < count; ++i)
            if (!bus.read8(address + std::uint32_t(i), result[i])) return false;
        return true;
    }
    static std::uint16_t le16(const std::uint8_t* p) { return std::uint16_t(p[0] | (std::uint16_t(p[1]) << 8)); }
    static std::uint32_t le32(const std::uint8_t* p) {
        return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
    }
    static bool same(const std::uint8_t* p, const char* tag) {
        return p[0] == std::uint8_t(tag[0]) && p[1] == std::uint8_t(tag[1]) &&
               p[2] == std::uint8_t(tag[2]) && p[3] == std::uint8_t(tag[3]);
    }
    static bool store32(StorylandPspBus& bus, std::uint32_t address, std::uint32_t value) {
        return !(address & 3u) && bus.write32(address, value);
    }
    static bool validWord(const StorylandPspBus& bus, std::uint32_t address) {
        return !(address & 3u) && bus.canAccessRamRange(address, 4);
    }
    static bool overlap(std::uint32_t left, std::size_t leftSize,
                        std::uint32_t right, std::size_t rightSize) {
        const auto leftStart = std::uint64_t(left & 0x1fffffffu);
        const auto rightStart = std::uint64_t(right & 0x1fffffffu);
        return leftStart < rightStart + rightSize && rightStart < leftStart + leftSize;
    }
    Slot* get(std::uint32_t id) { return id < slots_.size() ? slots_[id].get() : nullptr; }
    static Result returnValue(StorylandPspCpu& cpu, std::uint32_t value, std::string& error) {
        cpu.returnFromHostFunction(value); error.clear(); return Result::Completed;
    }

    Result setData(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error, bool halfway) {
        const auto address = cpu.gpr[4], size = cpu.gpr[5];
        const auto capacity = halfway ? cpu.gpr[6] : size;
        if (size < 12 || size > capacity || !bus.canAccessRamRange(address, capacity)) {
            error = "Invalid PSP ATRAC3plus input buffer."; return Result::Failed;
        }
        std::array<std::uint8_t, 12> header{};
        if (!readBytes(bus, address, header.data(), header.size()) || !same(header.data(), "RIFF") ||
            !same(header.data() + 8, "WAVE") || le32(header.data() + 4) > 0xfffffff7u) {
            error = "Unsupported or incomplete PSP ATRAC RIFF buffer."; return Result::Failed;
        }
        const std::uint32_t riffSize = le32(header.data() + 4) + 8;
        std::uint32_t channels = 0, rate = 0, block = 0, totalSamples = 0, firstOffset = 0;
        std::uint32_t dataOffset = 0, dataSize = 0, loopBegin = 0, loopFinish = 0;
        bool hasLoop = false;
        bool haveFormat = false, haveFact = false;
        constexpr std::array<std::uint8_t, 16> plusGuid = {
            0xbf, 0xaa, 0x23, 0xe9, 0x58, 0xcb, 0x71, 0x44,
            0xa1, 0x19, 0xff, 0xfa, 0x01, 0xe4, 0xce, 0x62
        };
        for (std::uint32_t offset = 12; offset <= riffSize && riffSize - offset >= 8;) {
            std::array<std::uint8_t, 8> chunk{};
            if (offset > size || size - offset < chunk.size() ||
                !readBytes(bus, address + offset, chunk.data(), chunk.size())) {
                error = "Cannot read the PSP ATRAC chunk."; return Result::Failed;
            }
            const auto length = le32(chunk.data() + 4);
            const std::uint32_t payload = offset + 8;
            if (length > riffSize - payload) { error = "Truncated PSP ATRAC chunk."; return Result::Failed; }
            if (!same(chunk.data(), "data") && (payload > size || length > size - payload)) {
                error = "The PSP ATRAC header is not fully buffered."; return Result::Failed;
            }
            if (same(chunk.data(), "fmt ")) {
                std::array<std::uint8_t, 40> format{};
                if (length < format.size() || !readBytes(bus, address + payload, format.data(), format.size()) ||
                    le16(format.data()) != 0xfffeu || !std::equal(plusGuid.begin(), plusGuid.end(), format.begin() + 24)) {
                    error = "Only PSP ATRAC3plus WAVE extensible data is supported."; return Result::Failed;
                }
                channels = le16(format.data() + 2);
                rate = le32(format.data() + 4);
                block = le16(format.data() + 12);
                haveFormat = true;
            } else if (same(chunk.data(), "fact")) {
                std::array<std::uint8_t, 8> fact{};
                if (length != fact.size() || !readBytes(bus, address + payload, fact.data(), fact.size())) {
                    error = "Unsupported PSP ATRAC fact chunk."; return Result::Failed;
                }
                totalSamples = le32(fact.data());
                firstOffset = le32(fact.data() + 4);
                haveFact = true;
            } else if (same(chunk.data(), "smpl")) {
                std::array<std::uint8_t, 60> sampler{};
                if (length >= sampler.size() && readBytes(bus, address + payload, sampler.data(), sampler.size()) && le32(sampler.data() + 28)) {
                    loopBegin = le32(sampler.data() + 44);
                    loopFinish = le32(sampler.data() + 48);
                    hasLoop = true;
                }
            } else if (same(chunk.data(), "data")) {
                dataOffset = payload;
                dataSize = length;
                break;
            }
            const std::uint64_t next = std::uint64_t(payload) + length + (length & 1u);
            if (next > riffSize) { error = "Invalid PSP ATRAC chunk padding."; return Result::Failed; }
            offset = std::uint32_t(next);
        }
        if (!haveFormat || !haveFact || channels != 2 || rate != 44100 || !block ||
            !dataOffset || dataOffset > size || !dataSize || dataSize % block || !totalSamples || capacity < block ||
            std::uint64_t(dataOffset) + dataSize != riffSize ||
            std::uint64_t(firstOffset) + DecoderDelay + totalSamples > std::numeric_limits<std::uint32_t>::max() ||
            std::uint64_t(firstOffset) + DecoderDelay + totalSamples > std::uint64_t(dataSize / block) * FrameSamples) {
            error = "Unsupported PSP ATRAC3plus buffer layout."; return Result::Failed;
        }
        std::size_t index = 0;
        while (index < slots_.size() && slots_[index]) ++index;
        if (index == slots_.size()) return returnValue(cpu, NoId, error);
        auto slot = std::make_unique<Slot>();
        if (!slot->decoder.openAtrac3Plus(rate, channels, block, error)) return Result::Failed;
        slot->dataAddress = address + dataOffset;
        slot->dataSize = dataSize;
        slot->blockSize = block;
        slot->sampleCount = totalSamples;
        slot->delay = firstOffset + DecoderDelay;
        slot->bufferAddress = address;
        slot->capacity = capacity;
        slot->fileSize = riffSize;
        slot->dataOffset = dataOffset;
        slot->sourceNext = std::min(size, riffSize);
        slot->circular = capacity < riffSize;
        if (slot->circular) {
            slot->ringRead = dataOffset % capacity;
            slot->ringWrite = slot->sourceNext % capacity;
            slot->ringUsed = slot->sourceNext - dataOffset;
            // If the initial fill reaches the end of the guest buffer, the
            // PSP reuses consumed header space to keep a split frame together.
            const auto partial = slot->ringUsed % block;
            if (size == capacity && partial && partial <= dataOffset) {
                std::vector<std::uint8_t> saved(partial);
                if (!readBytes(bus, address + capacity - partial, saved.data(), saved.size()) ||
                    !bus.loadBytes(address, saved.data(), saved.size())) {
                    error = "Cannot relocate the first split PSP ATRAC frame."; return Result::Failed;
                }
                slot->initialWrapAt = capacity - partial;
                slot->ringWrite = partial;
            }
        }
        if (hasLoop && loopBegin >= firstOffset && loopFinish >= loopBegin &&
            std::uint64_t(loopFinish - firstOffset) < totalSamples) {
            slot->loopStart = std::int32_t(loopBegin - firstOffset);
            slot->loopEnd = std::int32_t(loopFinish - firstOffset);
        }
        slots_[index] = std::move(slot);
        return returnValue(cpu, std::uint32_t(index), error);
    }

    Result release(StorylandPspCpu& cpu, std::string& error) {
        const auto id = cpu.gpr[4];
        if (!get(id)) return returnValue(cpu, InvalidId, error);
        slots_[id].reset();
        return returnValue(cpu, 0, error);
    }

    void refillSpace(const Slot& slot, std::uint32_t& address, std::uint32_t& available) const {
        if (!slot.circular) {
            address = slot.bufferAddress + slot.sourceNext;
            available = slot.fileSize - slot.sourceNext;
            return;
        }
        address = slot.bufferAddress + slot.ringWrite;
        auto freeBytes = slot.capacity - slot.ringUsed;
        // The old copy of the relocated fragment is unavailable until the
        // reader crosses the initial wrap point.
        if (slot.initialWrapAt) freeBytes -= slot.capacity - slot.initialWrapAt;
        available = std::min(freeBytes, slot.capacity - slot.ringWrite);
        if (slot.ringWrite < slot.ringRead) available = std::min(available, slot.ringRead - slot.ringWrite);
        available = std::min(available, slot.fileSize - slot.sourceNext);
    }

    Result streamInfo(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        if (!validWord(bus, cpu.gpr[5]) || !validWord(bus, cpu.gpr[6]) || !validWord(bus, cpu.gpr[7]) ||
            overlap(cpu.gpr[5], 4, cpu.gpr[6], 4) || overlap(cpu.gpr[5], 4, cpu.gpr[7], 4) ||
            overlap(cpu.gpr[6], 4, cpu.gpr[7], 4) ||
            overlap(cpu.gpr[5], 4, slot->bufferAddress, slot->capacity) ||
            overlap(cpu.gpr[6], 4, slot->bufferAddress, slot->capacity) ||
            overlap(cpu.gpr[7], 4, slot->bufferAddress, slot->capacity)) {
            error = "Invalid PSP ATRAC stream information pointers."; return Result::Failed;
        }
        if (slot->circular && slot->loops && slot->sourceNext == slot->fileSize && !slot->prefetching) {
            slot->sourceNext = slot->dataOffset;
            slot->prefetching = true;
            slot->nextPassBytes = 0;
        }
        std::uint32_t address = 0, available = 0;
        refillSpace(*slot, address, available);
        store32(bus, cpu.gpr[5], address);
        store32(bus, cpu.gpr[6], available);
        store32(bus, cpu.gpr[7], slot->sourceNext);
        return returnValue(cpu, 0, error);
    }

    Result addStream(StorylandPspCpu& cpu, StorylandPspBus&, std::string& error) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        std::uint32_t address = 0, available = 0;
        refillSpace(*slot, address, available);
        const auto count = cpu.gpr[5];
        if (count > available) return returnValue(cpu, 0x80630018u, error);
        slot->sourceNext += count;
        if (slot->circular) {
            slot->ringWrite = (slot->ringWrite + count) % slot->capacity;
            slot->ringUsed += count;
            if (slot->prefetching) slot->nextPassBytes += count;
        }
        return returnValue(cpu, 0, error);
    }

    Result setLoop(StorylandPspCpu& cpu, std::string& error) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        if (slot->loopStart < 0) return returnValue(cpu, NoLoop, error);
        if (cpu.gpr[5] > 0x7fffffffu && cpu.gpr[5] != 0xffffffffu) {
            error = "Unsupported PSP ATRAC loop count."; return Result::Failed;
        }
        if (slot->circular && slot->loopEnd + 1 != std::int64_t(slot->sampleCount) && cpu.gpr[5] != 0) {
            error = "PSP ATRAC streaming loops with a separate tail buffer are not implemented."; return Result::Failed;
        }
        if (cpu.gpr[5] == 0 && slot->prefetching) {
            slot->ringWrite = (slot->ringWrite + slot->capacity - slot->nextPassBytes % slot->capacity) % slot->capacity;
            slot->ringUsed -= slot->nextPassBytes;
            slot->sourceNext = slot->fileSize;
            slot->prefetching = false;
            slot->nextPassBytes = 0;
        }
        slot->loops = cpu.gpr[5] == 0xffffffffu ? -1 : std::int32_t(cpu.gpr[5]);
        return returnValue(cpu, 0, error);
    }

    Result seek(StorylandPspCpu& cpu, std::string& error) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        if (cpu.gpr[5] >= slot->sampleCount) return returnValue(cpu, 0x80630015u, error);
        if (slot->circular || slot->sourceNext != slot->fileSize || cpu.gpr[6] || cpu.gpr[7]) {
            error = "This PSP ATRAC seek requires a fully buffered file and no refill bytes.";
            return Result::Failed;
        }
        if (!slot->decoder.openAtrac3Plus(44100, 2, slot->blockSize, error)) return Result::Failed;
        slot->position = cpu.gpr[5];
        slot->nextFrame = 0;
        slot->decoded.clear();
        return returnValue(cpu, 0, error);
    }

    Result seekInfo(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        if (slot->circular || slot->sourceNext != slot->fileSize) {
            error = "PSP ATRAC stream seek buffer planning is not implemented."; return Result::Failed;
        }
        if (cpu.gpr[5] >= slot->sampleCount) return returnValue(cpu, 0x80630015u, error);
        const auto address = cpu.gpr[6];
        if ((address & 3u) || !bus.canAccessRamRange(address, 32) ||
            overlap(address, 32, slot->bufferAddress, slot->capacity)) {
            error = "Invalid PSP ATRAC seek information pointer."; return Result::Failed;
        }
        for (unsigned i = 0; i < 8; ++i) store32(bus, address + i * 4u, i == 0 ? slot->bufferAddress : 0u);
        return returnValue(cpu, 0, error);
    }

    Result query(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error, unsigned kind) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        if (!validWord(bus, cpu.gpr[5])) { error = "Invalid PSP ATRAC output pointer."; return Result::Failed; }
        std::uint32_t value = 0;
        if (kind == 0) value = 2;
        else if (kind == 1) value = FrameSamples;
        else if (kind == 2 && slot->position < slot->sampleCount) {
            value = std::min(FrameSamples - ((slot->position + slot->delay) % FrameSamples), slot->sampleCount - slot->position);
            if (slot->loops && slot->loopEnd >= 0 && slot->position <= std::uint32_t(slot->loopEnd))
                value = std::min(value, std::uint32_t(slot->loopEnd) + 1u - slot->position);
        } else if (kind == 3) value = remainFrames(*slot);
        else if (kind == 4) {
            const auto kbps = std::uint64_t(slot->blockSize) * 352800u / 1000u;
            value = std::uint32_t(((kbps >> 11u) + 8u) & ~std::uint64_t(15u));
        }
        if (!store32(bus, cpu.gpr[5], value)) { error = "Cannot write the PSP ATRAC result."; return Result::Failed; }
        return returnValue(cpu, 0, error);
    }

    Result soundSamples(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        for (unsigned i = 5; i <= 7; ++i) {
            if (cpu.gpr[i] && !validWord(bus, cpu.gpr[i])) {
                error = "Invalid PSP ATRAC sample information pointer."; return Result::Failed;
            }
        }
        const std::uint32_t values[] = {slot->sampleCount - 1u,
            std::uint32_t(slot->loopStart), std::uint32_t(slot->loopEnd)};
        for (unsigned i = 0; i < 3; ++i)
            if (cpu.gpr[5 + i] && !store32(bus, cpu.gpr[5 + i], values[i])) {
                error = "Cannot write PSP ATRAC sample information."; return Result::Failed;
            }
        return returnValue(cpu, 0, error);
    }

    Result loopStatus(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        for (unsigned i = 5; i <= 6; ++i) {
            if (cpu.gpr[i] && !validWord(bus, cpu.gpr[i])) {
                error = "Invalid PSP ATRAC loop information pointer."; return Result::Failed;
            }
        }
        if (cpu.gpr[5] && !store32(bus, cpu.gpr[5], std::uint32_t(slot->loops))) {
            error = "Cannot write PSP ATRAC loop count."; return Result::Failed;
        }
        if (cpu.gpr[6] && !store32(bus, cpu.gpr[6], slot->loopStart >= 0 ? 1u : 0u)) {
            error = "Cannot write PSP ATRAC loop status."; return Result::Failed;
        }
        return returnValue(cpu, 0, error);
    }

    std::uint32_t remainFrames(const Slot& slot) const {
        if (!slot.circular && slot.sourceNext == slot.fileSize) return 0xffffffffu;
        if (slot.circular && !slot.loops && slot.sourceNext == slot.fileSize) return 0xfffffffeu;
        if (slot.circular) return slot.ringUsed / slot.blockSize;
        const auto nextByte = std::uint64_t(slot.dataOffset) + std::uint64_t(slot.nextFrame) * slot.blockSize;
        return nextByte >= slot.sourceNext ? 0u : std::uint32_t((slot.sourceNext - nextByte) / slot.blockSize);
    }

    Result decode(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        Slot* slot = get(cpu.gpr[4]);
        if (!slot) return returnValue(cpu, InvalidId, error);
        const std::uint32_t remainAddress = cpu.gpr[8];
        if (!validWord(bus, cpu.gpr[6]) || !validWord(bus, cpu.gpr[7]) || !validWord(bus, remainAddress)) {
            error = "Invalid PSP ATRAC decode result pointers."; return Result::Failed;
        }
        if (slot->position >= slot->sampleCount) {
            store32(bus, cpu.gpr[6], 0); store32(bus, cpu.gpr[7], 1); store32(bus, remainAddress, 0xffffffffu);
            return returnValue(cpu, AllDecoded, error);
        }
        const auto absolute = slot->position + slot->delay;
        const auto frameIndex = absolute / FrameSamples;
        const auto within = absolute % FrameSamples;
        auto count = std::min(FrameSamples - within, slot->sampleCount - slot->position);
        if (slot->loops && slot->loopEnd >= 0 && slot->position <= std::uint32_t(slot->loopEnd))
            count = std::min(count, std::uint32_t(slot->loopEnd) + 1u - slot->position);
        const auto sampleBytes = std::size_t(count) * 4u;
        if (cpu.gpr[5] && !bus.canAccessRamRange(cpu.gpr[5], sampleBytes)) {
            error = "PSP ATRAC output samples are outside RAM."; return Result::Failed;
        }
        if ((cpu.gpr[5] && (overlap(cpu.gpr[5], sampleBytes, slot->bufferAddress, slot->capacity) ||
            overlap(cpu.gpr[5], sampleBytes, cpu.gpr[6], 4) ||
            overlap(cpu.gpr[5], sampleBytes, cpu.gpr[7], 4) ||
            overlap(cpu.gpr[5], sampleBytes, remainAddress, 4))) ||
            overlap(cpu.gpr[6], 4, cpu.gpr[7], 4) ||
            overlap(cpu.gpr[6], 4, remainAddress, 4) ||
            overlap(cpu.gpr[7], 4, remainAddress, 4) ||
            overlap(cpu.gpr[6], 4, slot->bufferAddress, slot->capacity) ||
            overlap(cpu.gpr[7], 4, slot->bufferAddress, slot->capacity) ||
            overlap(remainAddress, 4, slot->bufferAddress, slot->capacity)) {
            error = "Overlapping PSP ATRAC input and output buffers are not supported.";
            return Result::Failed;
        }
        while (slot->nextFrame <= frameIndex) {
            if (slot->nextFrame >= slot->dataSize / slot->blockSize) {
                error = "PSP ATRAC frame is outside the file."; return Result::Failed;
            }
            std::vector<std::uint8_t> packet(slot->blockSize);
            if (slot->circular) {
                if (slot->initialWrapAt && slot->ringRead == slot->initialWrapAt) {
                    slot->ringRead = 0;
                    slot->initialWrapAt = 0;
                }
                if (slot->ringUsed < slot->blockSize) {
                    store32(bus, cpu.gpr[6], 0); store32(bus, cpu.gpr[7], 0); store32(bus, remainAddress, remainFrames(*slot));
                    return returnValue(cpu, BufferEmpty, error);
                }
                const auto first = std::min(slot->blockSize, slot->capacity - slot->ringRead);
                if (!readBytes(bus, slot->bufferAddress + slot->ringRead, packet.data(), first) ||
                    (first < slot->blockSize && !readBytes(bus, slot->bufferAddress, packet.data() + first, slot->blockSize - first))) {
                    error = "Cannot read the PSP ATRAC ring buffer."; return Result::Failed;
                }
            } else {
                const auto frameEnd = std::uint64_t(slot->dataOffset) + std::uint64_t(slot->nextFrame + 1u) * slot->blockSize;
                if (frameEnd > slot->sourceNext) {
                    store32(bus, cpu.gpr[6], 0); store32(bus, cpu.gpr[7], 0); store32(bus, remainAddress, remainFrames(*slot));
                    return returnValue(cpu, BufferEmpty, error);
                }
                if (!readBytes(bus, slot->dataAddress + slot->nextFrame * slot->blockSize, packet.data(), packet.size())) {
                    error = "Cannot read the PSP ATRAC frame."; return Result::Failed;
                }
            }
            if (!slot->decoder.decodeAtrac3Plus(packet.data(), packet.size(), slot->decoded, error)) return Result::Failed;
            if (slot->decoded.size() != FrameSamples * 2u) {
                error = "PSP ATRAC decoder returned an unexpected sample count."; return Result::Failed;
            }
            ++slot->nextFrame;
            if (slot->circular) {
                slot->ringRead = (slot->ringRead + slot->blockSize) % slot->capacity;
                if (slot->initialWrapAt && slot->ringRead == slot->initialWrapAt) {
                    slot->ringRead = 0;
                    slot->initialWrapAt = 0;
                }
                slot->ringUsed -= slot->blockSize;
            }
        }
        std::vector<std::uint8_t> output(std::size_t(count) * 4u);
        for (std::size_t i = 0; i < std::size_t(count) * 2u; ++i) {
            const auto bits = std::uint16_t(slot->decoded[std::size_t(within) * 2u + i]);
            output[i * 2] = std::uint8_t(bits);
            output[i * 2 + 1] = std::uint8_t(bits >> 8);
        }
        if (cpu.gpr[5] && !bus.loadBytes(cpu.gpr[5], output.data(), output.size())) {
            error = "Cannot write the PSP ATRAC output."; return Result::Failed;
        }
        const bool repeat = slot->loops && slot->loopEnd >= 0 &&
                            slot->position + count == std::uint32_t(slot->loopEnd) + 1u;
        if (repeat && !slot->decoder.openAtrac3Plus(44100, 2, slot->blockSize, error)) return Result::Failed;
        slot->position += count;
        if (repeat) {
            if (slot->loops > 0) --slot->loops;
            slot->position = std::uint32_t(slot->loopStart);
            slot->nextFrame = 0;
            slot->decoded.clear();
            if (slot->circular) {
                if (slot->prefetching) {
                    // The playable end can precede the end of the encoded
                    // data. Remove the unread old-pass tail before decoding
                    // the already-prefetched start of the next pass.
                    auto discard = slot->ringUsed - slot->nextPassBytes;
                    while (discard) {
                        const auto boundary = slot->initialWrapAt ? slot->initialWrapAt : slot->capacity;
                        const auto step = std::min(discard, boundary - slot->ringRead);
                        slot->ringRead += step;
                        discard -= step;
                        if (slot->ringRead == boundary) {
                            slot->ringRead = 0;
                            slot->initialWrapAt = 0;
                        }
                    }
                    slot->ringUsed = slot->nextPassBytes;
                    slot->prefetching = false;
                    slot->nextPassBytes = 0;
                } else {
                    slot->ringRead = slot->ringWrite = slot->ringUsed = 0;
                    slot->initialWrapAt = 0;
                    slot->sourceNext = slot->dataOffset;
                }
            }
        }
        store32(bus, cpu.gpr[6], count);
        store32(bus, cpu.gpr[7], !repeat && slot->position == slot->sampleCount ? 1u : 0u);
        store32(bus, remainAddress, remainFrames(*slot));
        return returnValue(cpu, 0, error);
    }

    std::array<std::unique_ptr<Slot>, 6> slots_{};
};
