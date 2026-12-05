#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <sstream>

struct StorylandVcsPspStreamingLayout {
    uint32_t table = 0;
    uint32_t count = 0;
    uint32_t textures = 0;
    uint32_t collisions = 0;
    uint32_t animations = 0;
};

inline uint32_t storylandNativeLayoutWord(const std::vector<uint8_t>& bytes, size_t offset) {
    return uint32_t(bytes[offset]) | uint32_t(bytes[offset + 1]) << 8 |
        uint32_t(bytes[offset + 2]) << 16 | uint32_t(bytes[offset + 3]) << 24;
}

inline bool storylandVcsPspStreamingLayout(const std::vector<uint8_t>& bytes,
    StorylandVcsPspStreamingLayout& result) {
    result = {};
    if (bytes.size() < 0x80) return false;
    const uint32_t manager = storylandNativeLayoutWord(bytes, 0x7C);
    if (manager < 0xE0 || uint64_t(manager) + 0xAC > bytes.size()) return false;
    const uint32_t table = storylandNativeLayoutWord(bytes, size_t(manager) + 0x98);
    const uint32_t count = storylandNativeLayoutWord(bytes, size_t(manager) + 0x14);
    const uint32_t textures = storylandNativeLayoutWord(bytes, size_t(manager) + 8);
    const uint32_t collisions = storylandNativeLayoutWord(bytes, size_t(manager) + 12);
    const uint32_t animations = storylandNativeLayoutWord(bytes, size_t(manager) + 16);
    if (table < 0xE0 || count < 256 || count > 100000 ||
        textures == 0 || textures > collisions || collisions > animations || animations > count ||
        uint64_t(table) + uint64_t(count) * 20 > bytes.size()) return false;
    size_t populated = 0;
    for (uint32_t index = 0; index < count; ++index) {
        const size_t row = size_t(table) + size_t(index) * 20;
        const uint32_t start = storylandNativeLayoutWord(bytes, row + 12);
        const uint32_t sectors = storylandNativeLayoutWord(bytes, row + 16);
        if (storylandNativeLayoutWord(bytes, row) != 0) return false;
        if ((start == 0 || start == UINT32_MAX) && sectors == 0) continue;
        if (start >= 0x400000 || sectors == 0 || sectors > 0x20000) return false;
        ++populated;
    }
    if (populated < 32) return false;
    result.table = table;
    result.count = count;
    result.textures = textures;
    result.collisions = collisions;
    result.animations = animations;
    return true;
}

// Validate the actual serialized CStreamingInfo rows, not the viewer's recovered names
// or shifted preview ranges. Sector padding is legal, but the resource must fit.
template<class ReadHeader>
inline bool storylandValidateVcsPspStreamPairReader(const std::vector<uint8_t>& dtz,
    uint64_t imgSize, ReadHeader readHeader, std::string& error) {
    StorylandVcsPspStreamingLayout layout;
    if (!storylandVcsPspStreamingLayout(dtz, layout)) {
        error = "GAME.DTZ does not contain a valid VCS PSP streaming table.";
        return false;
    }
    if (imgSize == 0 || imgSize % 2048u != 0u) {
        error = "The VCS PSP companion IMG is missing or not sector-aligned.";
        return false;
    }
    struct Range { uint32_t start, count, index; };
    std::vector<Range> ranges;
    for (uint32_t index = 0; index < layout.count; ++index) {
        const size_t row = size_t(layout.table) + size_t(index) * 20u;
        const uint32_t start = storylandNativeLayoutWord(dtz, row + 12u);
        const uint32_t count = storylandNativeLayoutWord(dtz, row + 16u);
        if (count) ranges.push_back({start, count, index});
    }
    std::sort(ranges.begin(), ranges.end(), [](const Range& a, const Range& b) {
        return a.start < b.start || (a.start == b.start && a.index < b.index);
    });
    uint64_t previousEnd = 0;
    for (const auto& range : ranges) {
        const uint64_t begin = uint64_t(range.start) * 2048u;
        const uint64_t allocation = uint64_t(range.count) * 2048u;
        const uint32_t magic = range.index < layout.textures ? 0x006D646Cu :
            range.index < layout.collisions ? 0x00746578u :
            range.index < layout.animations ? 0x636F6C32u : 0x616E696Du;
        auto fail = [&](const char* reason) {
            std::ostringstream message;
            message << "VCS PSP GAME.DTZ/IMG mismatch: stream " << range.index
                << ", sector " << range.start << ", count " << range.count << ": " << reason;
            error = message.str();
            return false;
        };
        if (begin < previousEnd) return fail("overlapping streaming allocations.");
        if (begin > imgSize || allocation > imgSize - begin || allocation < 32u)
            return fail("allocation extends outside the companion IMG.");
        std::array<uint8_t, 24> header{};
        if (!readHeader(begin, header.data(), header.size()))
            return fail("could not read the resource header from the companion IMG.");
        const auto headerWord = [&](size_t offset) {
            return uint32_t(header[offset]) | uint32_t(header[offset + 1]) << 8 |
                uint32_t(header[offset + 2]) << 16 | uint32_t(header[offset + 3]) << 24;
        };
        if (headerWord(0) != magic)
            return fail("incorrect resource signature at the stored sector.");
        const uint32_t size = headerWord(8u);
        const uint32_t table = headerWord(16u);
        const uint32_t count = headerWord(20u);
        if (size < 32u || size > allocation)
            return fail("resource's declared byte size does not fit its DTZ sector allocation.");
        if (table < 24u || table > size || uint64_t(table) + uint64_t(count) * 4u > size)
            return fail("resource relocation table extends beyond its declared size.");
        previousEnd = begin + allocation;
    }
    error.clear();
    return true;
}

inline bool storylandValidateVcsPspStreamPair(const std::vector<uint8_t>& dtz,
    const std::vector<uint8_t>& img, std::string& error) {
    return storylandValidateVcsPspStreamPairReader(dtz, img.size(),
        [&](uint64_t offset, uint8_t* destination, size_t length) {
            if (offset > img.size() || length > img.size() - size_t(offset)) return false;
            std::memcpy(destination, img.data() + size_t(offset), length);
            return true;
        }, error);
}

// Both LCS platforms use the same CStreamingInfo row. In the PSP resource
// image an additional native header field moves the menu and font CHK
// pointers one word later. The intervening font size is never relocated.
inline bool storylandLcsPspArtworkRelocations(const std::vector<uint8_t>& data) {
    if (data.size() < 0x18u) return false;
    const uint32_t table = storylandNativeLayoutWord(data, 0x10);
    const uint32_t count = storylandNativeLayoutWord(data, 0x14);
    if (!table || (table & 3u) || uint64_t(table) + uint64_t(count) * 4u > data.size()) return false;
    bool menu = false, fonts = false;
    for (uint32_t index = 0; index < count; ++index) {
        const uint32_t field = storylandNativeLayoutWord(data, size_t(table) + size_t(index) * 4u);
        if (field == 0xDC) return false;
        if (field == 0xD8) menu = true;
        if (field == 0xE0) fonts = true;
    }
    return menu && fonts;
}

struct StorylandNativeAnimationLayout {
    uint32_t trees = 0;
    uint32_t blocks = 0;
    uint32_t treeCount = 0;
    uint32_t blockCount = 0;
    uint32_t treeStride = 0;
    uint32_t blockStride = 0;
    uint32_t firstTreeOffset = 0;
    uint32_t treeCountOffset = 0;
};

inline bool storylandNativeAnimationLayout(const std::vector<uint8_t>& bytes, bool vcs,
    StorylandNativeAnimationLayout& result) {
    result = {};
    if (bytes.size() < 0x84u) return false;
    const uint32_t manager = storylandNativeLayoutWord(bytes, 0x80u);
    const size_t prefix = vcs ? 200u * 0x34u + 990u * 0x38u + 12u : 0u;
    if (manager < 32u || uint64_t(manager) + prefix + 20u > bytes.size()) return false;
    const size_t base = size_t(manager) + prefix;
    StorylandVcsPspStreamingLayout streaming;
    const bool psp = vcs ? storylandVcsPspStreamingLayout(bytes, streaming) :
        storylandLcsPspArtworkRelocations(bytes);
    result.trees = storylandNativeLayoutWord(bytes, base);
    result.blocks = storylandNativeLayoutWord(bytes, base + 4u);
    result.treeCount = storylandNativeLayoutWord(bytes, base + 8u);
    result.blockCount = storylandNativeLayoutWord(bytes, base + 12u);
    result.treeStride = vcs ? 40u : 36u;
    result.blockStride = (vcs ? 48u : 40u) - (psp ? 4u : 0u);
    result.firstTreeOffset = psp ? 24u : 28u;
    result.treeCountOffset = psp ? 28u : 32u;
    return result.trees >= 32u && result.blocks >= 32u &&
        result.treeCount <= 50000u && result.blockCount <= 4096u &&
        uint64_t(result.trees) + uint64_t(result.treeCount) * result.treeStride <= bytes.size() &&
        uint64_t(result.blocks) + uint64_t(result.blockCount) * result.blockStride <= bytes.size();
}
