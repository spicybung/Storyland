#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct StorylandPspElfSegment {
    std::uint32_t address = 0;
    std::uint32_t fileSize = 0;
    std::uint32_t memorySize = 0;
    std::uint32_t flags = 0;
    std::size_t fileOffset = 0;
};

struct StorylandPspImport {
    std::string library;
    std::uint32_t nid = 0;
    std::uint32_t address = 0;
};

struct StorylandPspElfImage {
    std::uint32_t entryPoint = 0;
    bool fromPbp = false;
    std::uint32_t initialGp = 0;
    std::uint32_t moduleInfoAddress = 0;
    std::vector<StorylandPspImport> imports;
    std::vector<StorylandPspElfSegment> segments;
};

namespace StorylandPspElfDetail {
inline bool fits(std::size_t offset, std::size_t length, std::size_t size) {
    return offset <= size && length <= size - offset;
}
inline std::uint16_t u16(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return std::uint16_t(bytes[offset]) | (std::uint16_t(bytes[offset + 1]) << 8u);
}
inline std::uint32_t u32(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return std::uint32_t(bytes[offset]) | (std::uint32_t(bytes[offset + 1]) << 8u) |
           (std::uint32_t(bytes[offset + 2]) << 16u) | (std::uint32_t(bytes[offset + 3]) << 24u);
}
inline bool magic(const std::vector<std::uint8_t>& bytes, std::size_t offset,
                  std::size_t end, std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d) {
    return offset <= end && end <= bytes.size() && end - offset >= 4 &&
           bytes[offset] == a && bytes[offset + 1] == b &&
           bytes[offset + 2] == c && bytes[offset + 3] == d;
}
} // namespace StorylandPspElfDetail

// Load only fixed-address 32-bit little-endian MIPS executables. PRX
// relocation, PSP encryption/compression and firmware imports are not yet
// implemented. The bus validates all target ranges before any memory writes.
template<typename Bus>
inline bool storylandPspInspectExecutable(const std::vector<std::uint8_t>& bytes,
                                          const Bus& bus, StorylandPspElfImage& image,
                                          std::string& error) {
    using namespace StorylandPspElfDetail;
    StorylandPspElfImage candidate;
    std::size_t start = 0, end = bytes.size();
    if (magic(bytes, 0, end, 0, 'P', 'B', 'P')) {
        if (!fits(0, 40, end)) { error = "PBP header is truncated."; return false; }
        std::array<std::uint32_t, 8> offsets{};
        for (unsigned i = 0; i < offsets.size(); ++i) {
            offsets[i] = u32(bytes, 8u + 4u * i);
            if (offsets[i] < 40u || offsets[i] > end || (i && offsets[i] < offsets[i - 1])) {
                error = "PBP section offsets are invalid."; return false;
            }
        }
        start = offsets[6];
        end = offsets[7];
        candidate.fromPbp = true;
        if (start == end) { error = "PBP DATA.PSP is empty."; return false; }
    }
    if (magic(bytes, start, end, '~', 'P', 'S', 'P') ||
        magic(bytes, start, end, '~', 'S', 'C', 'E')) {
        error = "Encrypted or packaged PSP modules are not supported; a decrypted ELF is required.";
        return false;
    }
    if (end - start >= 2 && bytes[start] == 0x1fu && bytes[start + 1] == 0x8bu) {
        error = "Compressed PSP executables are not supported."; return false;
    }
    if (!magic(bytes, start, end, 0x7f, 'E', 'L', 'F') || end - start < 52) {
        error = "Expected a complete ELF or PBP containing an ELF."; return false;
    }
    if (bytes[start + 4] != 1 || bytes[start + 5] != 1 || bytes[start + 6] != 1 ||
        u32(bytes, start + 20) != 1 || u16(bytes, start + 18) != 8) {
        error = "Expected a 32-bit little-endian MIPS ELF."; return false;
    }
    const auto type = u16(bytes, start + 16);
    if (type != 2) {
        error = type == 0xffa0u || type == 3u
            ? "Relocatable PSP ELF/PRX modules are not yet supported."
            : "ELF is not a fixed-address executable.";
        return false;
    }
    if (u16(bytes, start + 40) < 52) { error = "ELF header size is invalid."; return false; }
    const std::uint32_t programOffset = u32(bytes, start + 28);
    const std::uint16_t programSize = u16(bytes, start + 42);
    const std::uint16_t programCount = u16(bytes, start + 44);
    if (!programCount || programCount > 128 || programSize < 32 ||
        !fits(programOffset, std::size_t(programSize) * programCount, end - start)) {
        error = "ELF program header table is invalid."; return false;
    }

    const auto sectionOffset = u32(bytes, start + 32);
    const auto sectionSize = u16(bytes, start + 46);
    const auto sectionCount = u16(bytes, start + 48);
    if (sectionCount) {
        if (sectionSize < 40 || !fits(sectionOffset, std::size_t(sectionSize) * sectionCount, end - start)) {
            error = "ELF section header table is invalid."; return false;
        }
        for (unsigned i = 0; i < sectionCount; ++i) {
            const auto section = start + sectionOffset + std::size_t(i) * sectionSize;
            const auto sectionType = u32(bytes, section + 4);
            const auto sectionBytes = u32(bytes, section + 20);
            if (sectionBytes && (sectionType == 4u || sectionType == 9u ||
                                 sectionType == 0x700000a0u || sectionType == 0x700000a1u)) {
                error = "ELF relocation sections are not yet supported."; return false;
            }
        }
    }

    candidate.entryPoint = u32(bytes, start + 24);
    bool executableEntry = false;
    for (unsigned index = 0; index < programCount; ++index) {
        const std::size_t program = start + programOffset + std::size_t(index) * programSize;
        const auto kind = u32(bytes, program);
        if (kind == 2u || kind == 0x700000a0u || kind == 0x700000a1u) {
            error = "Dynamic or PSP relocation segments are not yet supported."; return false;
        }
        if (kind != 1u) continue;
        const auto offset = u32(bytes, program + 4);
        const auto address = u32(bytes, program + 8);
        const auto fileSize = u32(bytes, program + 16);
        const auto memorySize = u32(bytes, program + 20);
        const auto flags = u32(bytes, program + 24);
        const auto alignment = u32(bytes, program + 28);
        if (fileSize > memorySize || !fits(offset, fileSize, end - start) ||
            std::uint64_t(address) + memorySize > (std::uint64_t(1) << 32) ||
            (alignment > 1 && ((alignment & (alignment - 1u)) != 0 ||
                                ((address - offset) & (alignment - 1u)) != 0))) {
            error = "ELF load segment is malformed."; return false;
        }
        if (!memorySize) continue;
        if (!bus.canAccessRamRange(address, memorySize)) {
            error = "ELF load segment lies outside PSP RAM."; return false;
        }
        const std::uint32_t physical = address & 0x1fffffffu;
        for (const auto& previous : candidate.segments) {
            const std::uint32_t other = previous.address & 0x1fffffffu;
            if (std::uint64_t(physical) < std::uint64_t(other) + previous.memorySize &&
                std::uint64_t(other) < std::uint64_t(physical) + memorySize) {
                error = "Overlapping ELF load segments are not supported."; return false;
            }
        }
        if ((flags & 1u) && candidate.entryPoint >= address &&
            std::uint64_t(candidate.entryPoint) < std::uint64_t(address) + fileSize)
            executableEntry = true;
        candidate.segments.push_back({address, fileSize, memorySize, flags, start + offset});
    }
    if (candidate.segments.empty() || !executableEntry || (candidate.entryPoint & 3u)) {
        error = "ELF entry point is not in an executable, file-backed segment."; return false;
    }
    image = std::move(candidate);
    error.clear();
    return true;
}

template<typename Bus>
inline bool storylandPspLoadExecutable(const std::vector<std::uint8_t>& bytes,
                                       Bus& bus, StorylandPspElfImage& image,
                                       std::string& error) {
    StorylandPspElfImage validated;
    if (!storylandPspInspectExecutable(bytes, bus, validated, error)) return false;
    constexpr std::array<std::uint8_t, 4096> zeros{};
    for (const auto& segment : validated.segments) {
        if (segment.fileSize &&
            !bus.loadBytes(segment.address, bytes.data() + segment.fileOffset, segment.fileSize)) {
            error = "Failed to write PSP executable segment."; return false;
        }
        std::uint32_t offset = segment.fileSize;
        while (offset < segment.memorySize) {
            const auto count = std::min<std::size_t>(zeros.size(), segment.memorySize - offset);
            if (!bus.loadBytes(segment.address + offset, zeros.data(), count)) {
                error = "Failed to clear PSP executable memory."; return false;
            }
            offset += std::uint32_t(count);
        }
    }
    image = std::move(validated);
    error.clear();
    return true;
}
