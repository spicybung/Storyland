#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

struct StorylandPs2ElfSegment {
    std::uint32_t address = 0;
    std::uint32_t fileOffset = 0;
    std::uint32_t fileSize = 0;
    std::uint32_t memorySize = 0;
    std::uint32_t flags = 0;
};

struct StorylandPs2ElfImage {
    std::uint32_t entryPoint = 0;
    std::vector<StorylandPs2ElfSegment> segments;
};

inline bool storylandPs2ElfFileRange(std::size_t offset, std::size_t size, std::size_t fileSize) {
    return offset <= fileSize && size <= fileSize - offset;
}

inline std::uint16_t storylandPs2ElfRead16(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return std::uint16_t(bytes[offset]) | (std::uint16_t(bytes[offset + 1]) << 8);
}

inline std::uint32_t storylandPs2ElfRead32(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return std::uint32_t(bytes[offset]) | (std::uint32_t(bytes[offset + 1]) << 8) |
        (std::uint32_t(bytes[offset + 2]) << 16) | (std::uint32_t(bytes[offset + 3]) << 24);
}

// Validate every loadable segment before changing emulated memory. The bus
// decides which address aliases point to EE RAM and rejects MMIO/scratchpad.
template <typename Bus>
bool storylandPs2InspectElf(const std::vector<std::uint8_t>& bytes, const Bus& bus,
    StorylandPs2ElfImage& result, std::string& error) {
    error.clear();
    StorylandPs2ElfImage image;
    if (bytes.size() < 52 || bytes[0] != 0x7f || bytes[1] != 'E' ||
        bytes[2] != 'L' || bytes[3] != 'F') {
        error = "The executable is not a complete ELF header.";
        return false;
    }
    if (bytes[4] != 1 || bytes[5] != 1 || bytes[6] != 1 ||
        storylandPs2ElfRead16(bytes, 16) != 2 || storylandPs2ElfRead16(bytes, 18) != 8 ||
        storylandPs2ElfRead32(bytes, 20) != 1) {
        error = "Expected a little-endian 32-bit MIPS executable.";
        return false;
    }
    const std::uint16_t headerSize = storylandPs2ElfRead16(bytes, 40);
    const std::uint16_t programSize = storylandPs2ElfRead16(bytes, 42);
    const std::uint16_t programCount = storylandPs2ElfRead16(bytes, 44);
    const std::uint32_t programOffset = storylandPs2ElfRead32(bytes, 28);
    image.entryPoint = storylandPs2ElfRead32(bytes, 24);
    if (headerSize < 52 || headerSize > bytes.size() || programSize < 32 || programCount == 0 ||
        !storylandPs2ElfFileRange(programOffset, std::size_t(programSize) * programCount, bytes.size())) {
        error = "The ELF program-header table is invalid or truncated.";
        return false;
    }
    if ((image.entryPoint & 3u) != 0 || !bus.canAccessRamRange(image.entryPoint, 4)) {
        error = "The ELF entry point is not an aligned EE RAM address.";
        return false;
    }
    bool entryInExecutableSegment = false;
    for (std::uint16_t index = 0; index < programCount; ++index) {
        const std::size_t base = std::size_t(programOffset) + std::size_t(index) * programSize;
        const std::uint32_t programType = storylandPs2ElfRead32(bytes, base);
        if (programType == 2 || programType == 3) {
            error = "ELF dynamic linking and interpreters are not supported by the PS2 backend.";
            return false;
        }
        if (programType != 1) continue;
        StorylandPs2ElfSegment segment;
        segment.fileOffset = storylandPs2ElfRead32(bytes, base + 4);
        segment.address = storylandPs2ElfRead32(bytes, base + 8);
        segment.fileSize = storylandPs2ElfRead32(bytes, base + 16);
        segment.memorySize = storylandPs2ElfRead32(bytes, base + 20);
        segment.flags = storylandPs2ElfRead32(bytes, base + 24);
        const std::uint32_t alignment = storylandPs2ElfRead32(bytes, base + 28);
        if (segment.fileSize > segment.memorySize ||
            !storylandPs2ElfFileRange(segment.fileOffset, segment.fileSize, bytes.size()) ||
            (alignment > 1 && ((alignment & (alignment - 1)) != 0 ||
                (segment.address & (alignment - 1)) != (segment.fileOffset & (alignment - 1))))) {
            error = "An ELF load segment has invalid file bounds or alignment.";
            return false;
        }
        if (!segment.memorySize) continue;
        const std::uint64_t end = std::uint64_t(segment.address) + segment.memorySize;
        if (end > std::uint64_t((std::numeric_limits<std::uint32_t>::max)()) + 1 ||
            !bus.canAccessRamRange(segment.address, segment.memorySize)) {
            error = "An ELF load segment does not fit in EE RAM.";
            return false;
        }
        if ((segment.flags & 1u) && image.entryPoint >= segment.address &&
            std::uint64_t(image.entryPoint) + 4 <= end)
            entryInExecutableSegment = true;
        image.segments.push_back(segment);
    }
    if (image.segments.empty() || !entryInExecutableSegment) {
        error = "The ELF entry point is not inside an executable load segment.";
        return false;
    }
    result = std::move(image);
    return true;
}

template <typename Bus>
bool storylandPs2LoadElf(const std::vector<std::uint8_t>& bytes, Bus& bus,
    StorylandPs2ElfImage& result, std::string& error) {
    StorylandPs2ElfImage image;
    if (!storylandPs2InspectElf(bytes, bus, image, error)) return false;
    const std::array<std::uint8_t, 4096> zeros{};
    for (const auto& segment : image.segments) {
        if (segment.fileSize && !bus.loadBytes(segment.address, bytes.data() + segment.fileOffset, segment.fileSize)) {
            error = "Could not copy an ELF segment into EE RAM.";
            return false;
        }
        std::uint32_t written = segment.fileSize;
        while (written < segment.memorySize) {
            const std::size_t chunk = (std::min<std::size_t>)(zeros.size(), segment.memorySize - written);
            if (!bus.loadBytes(segment.address + written, zeros.data(), chunk)) {
                error = "Could not clear an ELF segment's BSS in EE RAM.";
                return false;
            }
            written += static_cast<std::uint32_t>(chunk);
        }
    }
    result = std::move(image);
    error.clear();
    return true;
}
