#pragma once

#include "storyland_psp_mpeg.h"
#include "storyland_psp_mpeg_audio.h"
#include "storyland_psp_pmf_access_units.h"
#include "storyland_psp_pmf_stream.h"

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>

// Partial high-level sceMpeg context management. This models guest-owned
// buffers, opaque stream IDs and access-unit descriptors; it is not the PSP
// media-engine firmware. Operations without a verified implementation fail.
class StorylandPspMpegContexts {
public:
    enum class Result { Unhandled, Completed, Failed };
    static constexpr std::uint32_t WorkSize = 0x10000;
    bool isIdle() const { return contexts_.empty(); }

    void reset(StorylandPspMpeg& rings) {
        for (const auto& context : contexts_) {
            std::string ignored;
            rings.releaseRing(context.second->ring, context.first, ignored);
        }
        contexts_.clear();
        nextStreamId_ = 1;
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspMpeg& rings, std::string& error) {
        if (imported.library != "sceMpeg") return Result::Unhandled;
        const auto a0 = cpu.gpr[4], a1 = cpu.gpr[5], a2 = cpu.gpr[6], a3 = cpu.gpr[7];
        auto done = [&](std::uint32_t value) { cpu.returnFromHostFunction(value); error.clear(); return Result::Completed; };
        auto fail = [&](const char* message) { error = message; return Result::Failed; };
        if (imported.nid == 0xc132e22fu) {
            if (a0 != 0) return fail("Unsupported PSP MPEG memory-size mode.");
            return done(WorkSize);
        }
        if (imported.nid == 0xd8c5f121u) {
            const auto width = cpu.gpr[8], mode = cpu.gpr[9], ddrTop = cpu.gpr[10];
            if ((a0 & 3u) || !bus.canAccessRamRange(a0, 4) || !bus.canAccessRamRange(a1, WorkSize) ||
                a2 < WorkSize || !rings.hasRing(a3) || !width || width > 2048 || mode || ddrTop ||
                contexts_.count(a0) || overlap(a0, 4, a1, WorkSize) || rings.ringOverlaps(a3, a1, WorkSize) ||
                rings.ringOverlaps(a3, a0, 4)) return fail("Invalid or unsupported PSP MPEG context arguments.");
            for (const auto& existing : contexts_) {
                if (overlap(a1, WorkSize, existing.second->work, WorkSize) ||
                    overlap(a0, 4, existing.second->work, WorkSize) ||
                    overlap(a1, WorkSize, existing.first, 4) || overlap(a0, 4, existing.first, 4))
                    return fail("Overlapping PSP MPEG contexts are unsupported.");
            }
            auto context = std::make_unique<Context>();
            context->ring = a3; context->work = a1; context->width = width;
            if (!rings.claimRing(a3, a0, error)) return Result::Failed;
            const std::array<std::uint8_t, 12> marker{'L','I','B','M','P','E','G',0,'0','0','1',0};
            if (!bus.loadBytes(a1 + 0x30, marker.data(), marker.size()) ||
                !bus.write32(a0, a1 + 0x30) || !bus.write32(a3 + 40, a0)) {
                std::string ignored;
                rings.releaseRing(a3, a0, ignored);
                return fail("Cannot initialize PSP MPEG context memory.");
            }
            contexts_.emplace(a0, std::move(context));
            return done(0);
        }
        auto it = contexts_.find(a0);
        const auto needsContext = imported.nid == 0x606a4649u || imported.nid == 0x42560f23u ||
            imported.nid == 0x591a4aa2u || imported.nid == 0xa780cf7eu || imported.nid == 0xceb870b1u ||
            imported.nid == 0x167afd9eu || imported.nid == 0xf8dcb679u || imported.nid == 0x21ff80e4u ||
            imported.nid == 0xfe246728u || imported.nid == 0xe1ce83a7u || imported.nid == 0x800c44dfu ||
            imported.nid == 0x0e3c2e9du || imported.nid == 0x740fccd1u;
        if (!needsContext) return Result::Unhandled;
        std::uint32_t handle = 0;
        if (it == contexts_.end() || !bus.read32(a0, handle) || handle != it->second->work + 0x30)
            return fail("Invalid PSP MPEG context handle.");
        Context& context = *it->second;
        switch (imported.nid) {
        case 0x606a4649u:
            if (!rings.releaseRing(context.ring, a0, error)) return Result::Failed;
            bus.write32(context.ring + 40, 0);
            contexts_.erase(it);
            return done(0);
        case 0x21ff80e4u: {
            if (!bus.canAccessRamRange(a1, 16) || !validWord(bus, a2))
                return fail("Invalid PSP MPEG stream-offset pointers.");
            std::array<std::uint8_t, 16> bytes{};
            for (unsigned i = 0; i < bytes.size(); ++i) bus.read8(a1 + i, bytes[i]);
            StorylandPspPmfDemux::Header header;
            if (!StorylandPspPmfDemux::inspect(bytes.data(), bytes.size(), header, error)) return Result::Failed;
            if (header.streamOffset & 2047u) return fail("Unsupported PSP MPEG stream alignment.");
            if (context.sourceConfigured) {
                bool acquired = false;
                for (const auto& au : context.accessUnits) acquired |= au.second.acquired;
                const bool inactive = context.streams.empty() && !acquired && rings.isRingEmpty(context.ring) &&
                    (!context.videoDecoderOpen || context.videoDecoderFinished);
                const bool complete = !context.streamBytes ||
                    (context.streamSize && context.streamBytes == context.streamSize && context.endFlushed);
                if ((!inactive || !complete) && bytes == context.sourceHeader) {
                    // Matching headers are only enough to answer a repeat query;
                    // they do not establish the identity of the underlying file.
                    bus.write32(a2, header.streamOffset);
                    return done(0);
                }
                if (!inactive || !complete)
                    return fail("Changing PSP MPEG source while reading is unsupported.");
                context.demux.reset();
                context.videoParser.close();
                context.audioParser.reset();
                context.videoQueue.clear();
                context.audioQueue.clear();
                context.audio.reset();
                context.videoDecoder.close();
                context.streamBytes = 0;
                context.videoParserOpen = false;
                context.endFlushed = false;
                context.videoDecoderOpen = false;
                context.videoDecoderFinished = false;
            } else if (context.streamBytes) {
                return fail("Querying a PSP MPEG source after reading has begun is unsupported.");
            }
            context.streamSize = header.streamSize;
            context.sourceHeader = bytes;
            context.sourceConfigured = true;
            bus.write32(a2, header.streamOffset);
            return done(0);
        }
        case 0x42560f23u:
            if ((a1 != 0 && a1 != 1) || a2 != 0 || !nextStreamId_ || context.streams.size() >= 2)
                return fail("Unsupported PSP MPEG stream type, channel or registration count.");
            for (const auto& stream : context.streams)
                if (stream.second == a1) return fail("A PSP MPEG stream of this type is already registered.");
            context.streams.emplace(nextStreamId_, a1);
            return done(nextStreamId_++);
        case 0x591a4aa2u:
            if (!context.streams.erase(a1)) return fail("Unknown PSP MPEG stream ID.");
            return done(0);
        case 0xa780cf7eu:
            for (std::uint32_t index = 0; index < context.videoBuffers.size(); ++index) {
                if (!context.videoBuffers[index]) { context.videoBuffers[index] = true; return done(index + 1); }
            }
            return done(0);
        case 0xceb870b1u:
            if (a1 < 1 || a1 > context.videoBuffers.size() || !context.videoBuffers[a1 - 1])
                return fail("Invalid PSP MPEG AVC buffer ID.");
            context.videoBuffers[a1 - 1] = false;
            return done(0);
        case 0xf8dcb679u:
            if ((a1 && !validWord(bus, a1)) || (a2 && !validWord(bus, a2)) ||
                (a1 && a2 && overlap(a1, 4, a2, 4))) return fail("Invalid PSP MPEG ATRAC size pointers.");
            if (a1) bus.write32(a1, 2112);
            if (a2) bus.write32(a2, 8192);
            return done(0);
        case 0x167afd9eu: {
            if ((a2 & 3u) || !bus.canAccessRamRange(a2, 24) || overlap(a2, 24, a0, 4) ||
                overlap(a2, 24, context.work, WorkSize) || rings.ringOverlaps(context.ring, a2, 24))
                return fail("Invalid PSP MPEG access-unit pointer.");
            const bool video = a1 >= 1 && a1 <= context.videoBuffers.size() && context.videoBuffers[a1 - 1];
            if (!video && (!a1 || !bus.canAccessRamRange(a1, 2112) || overlap(a1, 2112, a2, 24) ||
                overlap(a1, 2112, a0, 4) || overlap(a1, 2112, context.work, WorkSize) ||
                rings.ringOverlaps(context.ring, a1, 2112))) return fail("Invalid PSP MPEG ATRAC ES buffer.");
            const std::uint32_t words[] = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, a1, 0};
            for (unsigned i = 0; i < 6; ++i) bus.write32(a2 + i * 4, words[i]);
            context.accessUnits[a2] = Au{};
            context.accessUnits[a2].buffer = a1;
            context.accessUnits[a2].video = video;
            return done(0);
        }
        case 0xfe246728u:
        case 0xe1ce83a7u: {
            const bool video = imported.nid == 0xfe246728u;
            auto stream = context.streams.find(a1);
            auto au = context.accessUnits.find(a2);
            if (stream == context.streams.end() || stream->second != (video ? 0u : 1u) ||
                au == context.accessUnits.end() || au->second.video != video || au->second.acquired ||
                !bus.canAccessRamRange(a2, 24) || (a3 && !validWord(bus, a3)) ||
                (a3 && (overlap(a3, 4, a2, 24) || overlap(a3, 4, a0, 4) ||
                        overlap(a3, 4, context.work, WorkSize) || rings.ringOverlaps(context.ring, a3, 4))))
                return fail("Invalid PSP MPEG stream or access-unit state.");
            std::uint32_t guestBuffer = 0;
            if (!bus.read32(a2 + 16, guestBuffer) || guestBuffer != au->second.buffer)
                return fail("Modified PSP MPEG access-unit buffers are unsupported.");
            if (!pump(context, video, bus, rings, error)) return Result::Failed;
            if ((video && context.videoQueue.empty()) || (!video && context.audioQueue.empty()))
                return done(0x80618001u);
            std::int64_t pts = -1, dts = -1;
            std::uint32_t size = 0;
            if (video) {
                au->second.videoData = std::move(context.videoQueue.front());
                context.videoQueue.pop_front();
                pts = au->second.videoData.pts90k; dts = au->second.videoData.dts90k;
                size = static_cast<std::uint32_t>(au->second.videoData.bytes.size());
            } else {
                const auto& frame = context.audioQueue.front();
                if (frame.header.size() + frame.data.size() > 2112 ||
                    !bus.canAccessRamRange(au->second.buffer, frame.header.size() + frame.data.size()))
                    return fail("Unsupported PSP MPEG ATRAC access-unit size.");
                if (!bus.loadBytes(au->second.buffer, frame.header.data(), frame.header.size()) ||
                    !bus.loadBytes(au->second.buffer + std::uint32_t(frame.header.size()), frame.data.data(), frame.data.size()))
                    return fail("Cannot write PSP MPEG ATRAC access unit.");
                au->second.audioData = std::move(context.audioQueue.front());
                context.audioQueue.pop_front();
                pts = au->second.audioData.pts90k;
                size = static_cast<std::uint32_t>(au->second.audioData.header.size() + au->second.audioData.data.size());
            }
            writeTimestamp(bus, a2, pts);
            writeTimestamp(bus, a2 + 8, dts);
            bus.write32(a2 + 20, size);
            if (a3) bus.write32(a3, video ? 1u : 0u);
            au->second.acquired = true;
            return done(0);
        }
        case 0x800c44dfu: {
            auto au = context.accessUnits.find(a1);
            if (au == context.accessUnits.end() || au->second.video || !au->second.acquired || a3 > 1 ||
                !bus.canAccessRamRange(a2, StorylandPspMpegAudioDecoder::PcmBytesPerFrame) ||
                overlap(a2, StorylandPspMpegAudioDecoder::PcmBytesPerFrame, a1, 24) ||
                overlap(a2, StorylandPspMpegAudioDecoder::PcmBytesPerFrame, au->second.buffer, 2112) ||
                overlap(a2, StorylandPspMpegAudioDecoder::PcmBytesPerFrame, context.work, WorkSize) ||
                rings.ringOverlaps(context.ring, a2, StorylandPspMpegAudioDecoder::PcmBytesPerFrame))
                return fail("Invalid PSP MPEG ATRAC decode arguments.");
            const auto& frame = au->second.audioData;
            std::uint32_t buffer = 0, size = 0;
            if (!bus.read32(a1 + 16, buffer) || !bus.read32(a1 + 20, size) ||
                buffer != au->second.buffer || size != frame.header.size() + frame.data.size())
                return fail("Modified PSP MPEG ATRAC access-unit descriptors are unsupported.");
            for (std::size_t i = 0; i < frame.header.size() + frame.data.size(); ++i) {
                std::uint8_t value = 0;
                const auto expected = i < frame.header.size() ? frame.header[i] : frame.data[i - frame.header.size()];
                if (!bus.read8(au->second.buffer + static_cast<std::uint32_t>(i), value) || value != expected)
                    return fail("Modified PSP MPEG ATRAC ES data is unsupported.");
            }
            if (!context.audio.decode(frame, a3 != 0, bus, a2, error)) return Result::Failed;
            au->second.acquired = false;
            au->second.audioData = {};
            bus.write32(a1 + 20, 0);
            return done(0);
        }
        case 0x0e3c2e9du: {
            auto au = context.accessUnits.find(a1);
            std::uint32_t output = 0;
            const auto statusAddress = cpu.gpr[8];
            if (!validWord(bus, statusAddress) || (a3 && (!validWord(bus, a3) || !bus.read32(a3, output))) ||
                au == context.accessUnits.end() || !au->second.video || !au->second.acquired ||
                a2 < 480 || a2 > 2048 || !validVideoOutput(context, rings, bus, a0, a1, a2, output, statusAddress))
                return fail("Invalid or unsupported PSP MPEG AVC decode arguments.");
            if (!context.videoDecoderOpen) {
                if (!context.videoDecoder.open(error)) return Result::Failed;
                context.videoDecoderOpen = true;
            }
            std::vector<StorylandPspPmfH264Decoder::Frame> frames;
            const auto& unit = au->second.videoData;
            std::uint32_t buffer = 0, size = 0;
            if (!bus.read32(a1 + 16, buffer) || !bus.read32(a1 + 20, size) ||
                buffer != au->second.buffer || size != unit.bytes.size())
                return fail("Modified PSP MPEG AVC access-unit descriptors are unsupported.");
            if (!context.videoDecoder.submit(unit.bytes.data(), unit.bytes.size(), unit.pts90k, unit.dts90k, frames, error))
                return Result::Failed;
            if (frames.size() > 1) return fail("Multiple PSP MPEG AVC frames in one decode are unsupported.");
            if (!frames.empty() && output && !writeVideoFrame(bus, output, a2, frames.front(), error)) return Result::Failed;
            bus.write32(statusAddress, frames.empty() ? 0u : 1u);
            bus.write32(a1 + 20, 0);
            au->second.acquired = false;
            au->second.videoData = {};
            return done(0);
        }
        case 0x740fccd1u: {
            std::uint32_t output = 0;
            if (!context.videoDecoderOpen || context.videoDecoderFinished || a1 < 480 || a1 > 2048 ||
                !validWord(bus, a3) || (a2 && (!validWord(bus, a2) || !bus.read32(a2, output))) ||
                !validVideoOutput(context, rings, bus, a0, 0, a1, output, a3))
                return fail("Invalid or unsupported PSP MPEG AVC stop arguments.");
            std::vector<StorylandPspPmfH264Decoder::Frame> frames;
            if (!context.videoDecoder.finish(frames, error)) return Result::Failed;
            if (frames.size() > 1) return fail("Multiple delayed PSP MPEG AVC frames are unsupported.");
            if (!frames.empty() && output && !writeVideoFrame(bus, output, a1, frames.front(), error)) return Result::Failed;
            bus.write32(a3, frames.empty() ? 0u : 1u);
            context.videoDecoderFinished = true;
            return done(0);
        }
        default:
            return fail("PSP MPEG access-unit extraction or decoding is not yet implemented.");
        }
    }
private:
    struct Au {
        std::uint32_t buffer = 0;
        bool video = false, acquired = false;
        StorylandPspPmfAudioFrames::Frame audioData;
        StorylandPspPmfH264AccessUnits::AccessUnit videoData;
    };
    struct Context {
        std::uint32_t ring = 0, work = 0, width = 0;
        std::array<bool, 2> videoBuffers{};
        std::map<std::uint32_t, std::uint32_t> streams;
        std::map<std::uint32_t, Au> accessUnits;
        StorylandPspPmfStream demux;
        StorylandPspPmfH264AccessUnits videoParser;
        StorylandPspPmfAudioFrames audioParser;
        std::deque<StorylandPspPmfH264AccessUnits::AccessUnit> videoQueue;
        std::deque<StorylandPspPmfAudioFrames::Frame> audioQueue;
        StorylandPspMpegAudioDecoder audio;
        StorylandPspPmfH264Decoder videoDecoder;
        std::uint64_t streamBytes = 0;
        std::uint32_t streamSize = 0;
        std::array<std::uint8_t, 16> sourceHeader{};
        bool sourceConfigured = false;
        bool videoParserOpen = false, endFlushed = false, videoDecoderOpen = false, videoDecoderFinished = false;
    };
    static bool registered(const Context& context, std::uint32_t type) {
        for (const auto& stream : context.streams) if (stream.second == type) return true;
        return false;
    }
    static bool pump(Context& context, bool video, StorylandPspBus& bus,
                     StorylandPspMpeg& rings, std::string& error) {
        if (registered(context, 0) && !context.videoParserOpen) {
            if (!context.videoParser.open(error)) return false;
            context.videoParserOpen = true;
        }
        while ((video ? context.videoQueue.empty() : context.audioQueue.empty()) && !context.endFlushed) {
            if (context.videoQueue.size() >= 128 || context.audioQueue.size() >= 128) {
                error = "PSP MPEG stream queues require the guest to drain both streams."; return false;
            }
            std::array<std::uint8_t, 2048> sector{};
            bool available = false;
            if (!rings.takePacket(context.ring, bus, sector, available, error)) return false;
            if (!available) {
                if (!context.streamSize || context.streamBytes != context.streamSize) return true;
                if (!context.demux.finish(error)) return false;
                if (context.videoParserOpen) {
                    std::vector<StorylandPspPmfH264AccessUnits::AccessUnit> frames;
                    if (!context.videoParser.finish(frames, error)) return false;
                    for (auto& frame : frames) context.videoQueue.push_back(std::move(frame));
                }
                if (registered(context, 1) && !context.audioParser.finish(error)) return false;
                context.endFlushed = true;
                break;
            }
            context.streamBytes += sector.size();
            if (context.streamSize && context.streamBytes > context.streamSize) {
                error = "PSP MPEG ring contains data beyond the declared stream."; return false;
            }
            std::vector<StorylandPspPmfDemux::Packet> packets;
            if (!context.demux.feed(sector.data(), sector.size(), packets, error)) return false;
            for (const auto& packet : packets) {
                if (packet.streamId == 0xe0 && registered(context, 0)) {
                    std::vector<StorylandPspPmfH264AccessUnits::AccessUnit> frames;
                    if (!context.videoParser.feed(packet.payload.data(), packet.payload.size(), packet.pts90k,
                                                  packet.dts90k, frames, error)) return false;
                    for (auto& frame : frames) context.videoQueue.push_back(std::move(frame));
                } else if (packet.streamId == 0xbd && registered(context, 1)) {
                    std::vector<StorylandPspPmfAudioFrames::Frame> frames;
                    if (!context.audioParser.push(packet.payload.data(), packet.payload.size(), frames, error, packet.pts90k)) return false;
                    for (auto& frame : frames) context.audioQueue.push_back(std::move(frame));
                }
                if (context.videoQueue.size() > 128 || context.audioQueue.size() > 128) {
                    error = "PSP MPEG stream queue capacity exceeded."; return false;
                }
            }
        }
        return true;
    }
    static void writeTimestamp(StorylandPspBus& bus, std::uint32_t address, std::int64_t timestamp) {
        const auto value = timestamp < 0 ? UINT64_MAX : static_cast<std::uint64_t>(timestamp);
        bus.write32(address, static_cast<std::uint32_t>(value >> 32));
        bus.write32(address + 4, static_cast<std::uint32_t>(value));
    }
    static bool validVideoOutput(const Context& context, const StorylandPspMpeg& rings,
                                 const StorylandPspBus& bus, std::uint32_t handle, std::uint32_t au,
                                 std::uint32_t width, std::uint32_t output, std::uint32_t status) {
        if (overlap(status, 4, handle, 4) || (au && overlap(status, 4, au, 24)) ||
            overlap(status, 4, context.work, WorkSize) || rings.ringOverlaps(context.ring, status, 4)) return false;
        if (!output) return true;
        const auto bytes = std::size_t(width) * 271u * 4u + 480u * 4u;
        return !(output & 3u) && writableVideoRange(bus, output, bytes) &&
            !overlap(output, bytes, handle, 4) && (!au || !overlap(output, bytes, au, 24)) &&
            !overlap(output, bytes, status, 4) && !overlap(output, bytes, context.work, WorkSize) &&
            !rings.ringOverlaps(context.ring, output, bytes);
    }
    static bool writableVideoRange(const StorylandPspBus& bus, std::uint32_t address, std::size_t bytes) {
        if (bus.canAccessRamRange(address, bytes)) return true;
        const auto segment = address & 0xe0000000u;
        if (segment != 0 && segment != 0x40000000u && segment != 0x80000000u && segment != 0xa0000000u)
            return false;
        const auto physical = address & 0x1fffffffu;
        return physical >= StorylandPspBus::VramBase &&
            std::uint64_t(physical - StorylandPspBus::VramBase) + bytes <= StorylandPspBus::VramSize;
    }
    // Integer YUV conversion is genuine decoded video; exact PSP color rounding
    // and range conversion require comparison with hardware.
    static bool writeVideoFrame(StorylandPspBus& bus, std::uint32_t address, std::uint32_t stride,
                                const StorylandPspPmfH264Decoder::Frame& frame, std::string& error) {
        if (frame.width != 480 || frame.height != 272 || frame.yuv420.size() != 480u * 272u * 3u / 2u) {
            error = "Unsupported PSP MPEG video dimensions."; return false;
        }
        constexpr int width = 480, height = 272;
        constexpr std::size_t lumaSize = width * height, chromaSize = lumaSize / 4;
        std::vector<std::uint8_t> row(width * 4);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const int luminance = frame.yuv420[std::size_t(y) * width + x];
                const auto chroma = std::size_t(y / 2) * (width / 2) + x / 2;
                const int u = int(frame.yuv420[lumaSize + chroma]) - 128;
                const int v = int(frame.yuv420[lumaSize + chromaSize + chroma]) - 128;
                int r = 0, g = 0, b = 0;
                if (frame.fullRange) {
                    r = luminance + ((359 * v + 128) >> 8);
                    g = luminance - ((88 * u + 183 * v + 128) >> 8);
                    b = luminance + ((454 * u + 128) >> 8);
                } else {
                    const int c = std::max(0, luminance - 16);
                    r = (298 * c + 409 * v + 128) >> 8;
                    g = (298 * c - 100 * u - 208 * v + 128) >> 8;
                    b = (298 * c + 516 * u + 128) >> 8;
                }
                row[std::size_t(x) * 4] = static_cast<std::uint8_t>(std::clamp(r, 0, 255));
                row[std::size_t(x) * 4 + 1] = static_cast<std::uint8_t>(std::clamp(g, 0, 255));
                row[std::size_t(x) * 4 + 2] = static_cast<std::uint8_t>(std::clamp(b, 0, 255));
                row[std::size_t(x) * 4 + 3] = 255;
            }
            const auto rowAddress = address + std::uint32_t(y) * stride * 4u;
            if (bus.canAccessRamRange(rowAddress, row.size())) {
                if (!bus.loadBytes(rowAddress, row.data(), row.size())) {
                    error = "Cannot write PSP MPEG AVC output."; return false;
                }
            } else {
                for (int x = 0; x < width; ++x) {
                    const auto offset = std::size_t(x) * 4;
                    const auto pixel = std::uint32_t(row[offset]) | (std::uint32_t(row[offset + 1]) << 8) |
                                       (std::uint32_t(row[offset + 2]) << 16) | (std::uint32_t(row[offset + 3]) << 24);
                    if (!bus.write32(rowAddress + std::uint32_t(offset), pixel)) {
                        error = "Cannot write PSP MPEG AVC output."; return false;
                    }
                }
            }
        }
        return true;
    }
    static bool validWord(const StorylandPspBus& bus, std::uint32_t address) {
        return !(address & 3u) && bus.canAccessRamRange(address, 4);
    }
    static bool overlap(std::uint32_t a, std::size_t as, std::uint32_t b, std::size_t bs) {
        const std::uint64_t x = a & 0x1fffffffu, y = b & 0x1fffffffu;
        return x < y + bs && y < x + as;
    }
    std::map<std::uint32_t, std::unique_ptr<Context>> contexts_;
    std::uint32_t nextStreamId_ = 1;
};
