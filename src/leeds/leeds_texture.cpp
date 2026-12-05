#include "src/storyland/storyland_manhunt.h"
#include "src/storyland/storyland_renderware.h"
#include "src/leeds/leeds_texture.h"
#include "src/leeds/leeds_psp_texture.h"
#include "src/storyland/storyland_atomic_io.h"

#include <cctype>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <limits>
#include <map>
#include <set>
#include <sstream>

bool leedsBuildNativePs2Rgba(
    const uint8_t* rgba, size_t rgbaBytes,
    const uint8_t* ps2Alpha, size_t alphaBytes,
    bool ps2FiveBitColor, std::vector<uint8_t>& nativeRgba,
    std::string& errorMessage) {
    if (!rgba || !rgbaBytes || rgbaBytes % 4u ||
        (alphaBytes && (!ps2Alpha || alphaBytes != rgbaBytes / 4u)) ||
        (ps2FiveBitColor && !alphaBytes)) {
        errorMessage = "The PS2 texture settings do not match its pixel data.";
        return false;
    }
    std::vector<uint8_t> pixels(rgba, rgba + rgbaBytes);
    if (alphaBytes) {
        for (size_t pixel = 0; pixel < alphaBytes; ++pixel) {
            if (ps2FiveBitColor) {
                // Editor RGB is floor(channel5 * 255 / 31); its high five bits
                // recover the original channel before the GS's three-bit shift.
                for (size_t channel = 0; channel < 3u; ++channel)
                    pixels[pixel * 4u + channel] &= 0xF8u;
            }
            pixels[pixel * 4u + 3u] = ps2Alpha[pixel];
        }
    }
    nativeRgba = std::move(pixels);
    errorMessage.clear();
    return true;
}

static uint32_t readU32(const std::vector<uint8_t>& data, size_t offset) {
    if (offset > data.size() || data.size() - offset < 4u) return 0;
    return uint32_t(data[offset]) | (uint32_t(data[offset + 1]) << 8) | (uint32_t(data[offset + 2]) << 16) | (uint32_t(data[offset + 3]) << 24);
}

static uint16_t readU16(const std::vector<uint8_t>& data, size_t offset) {
    if (offset > data.size() || data.size() - offset < 2u) return 0;
    return uint16_t(data[offset]) | (uint16_t(data[offset + 1]) << 8);
}

static uint32_t packPs2RuntimeFlags(
    uint8_t widthPow2,
    uint8_t heightPow2,
    uint8_t bpp,
    uint8_t mipCount,
    uint8_t swizzleMask,
    uint8_t unknownBits);

static uint32_t defaultPs2Reserved1(int width, uint8_t bpp);

static bool isVcsPlayerTexturePath(const std::wstring& sourcePath) {
    if (sourcePath.empty()) return false;
    std::wstring name = std::filesystem::path(sourcePath).filename().wstring();
    std::transform(name.begin(), name.end(), name.begin(), [](wchar_t ch) {
        return wchar_t(std::towlower(ch));
    });
    return name == L"plr.xtx" || name == L"plr.chk" || name == L"plr.tex";
}

static std::string lowerAsciiTextureName(std::string name) {
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char ch) {
        return char(std::tolower(ch));
    });
    return name;
}

static bool looksLikeVcsPlayerTextureEntries(const std::vector<LeedsTextureEntry>& textureEntries) {
    if (textureEntries.empty()) return false;
    std::set<std::string> names;
    for (const LeedsTextureEntry& entry : textureEntries) names.insert(lowerAsciiTextureName(entry.name));
    const bool hasHead = names.count("head") != 0u;
    const bool hasShoes = names.count("shoes") != 0u || names.count("shoe") != 0u || names.count("ig_vance_boots") != 0u;
    const bool hasUpper = names.count("torso") != 0u || names.count("upper body") != 0u || names.count("ig_vance_t_shirt") != 0u;
    const bool hasLegs = names.count("jeans") != 0u || names.count("legs") != 0u || names.count("ig_vance_trousers_camo") != 0u;
    return hasHead && hasShoes && hasUpper && hasLegs;
}

static void writeU32(std::vector<uint8_t>& data, size_t offset, uint32_t value) {
    if (offset > data.size() || data.size() - offset < 4u) return;
    data[offset + 0] = uint8_t(value & 0xFF);
    data[offset + 1] = uint8_t((value >> 8) & 0xFF);
    data[offset + 2] = uint8_t((value >> 16) & 0xFF);
    data[offset + 3] = uint8_t((value >> 24) & 0xFF);
}

static std::string readCString(const std::vector<uint8_t>& data, size_t offset, size_t length) {
    std::string text;
    for (size_t i = 0; i < length && offset + i < data.size(); ++i) {
        uint8_t c = data[offset + i];
        if (c == 0) break;
        text.push_back(char(c));
    }
    return text;
}

static bool isPrintableName(const std::string& value) {
    if (value.empty()) return false;
    for (char c : value) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 32 || uc >= 127) return false;
    }
    return true;
}

static uint32_t slotBaseFromSlotPtr(uint32_t slotPtr) {
    if (slotPtr <= 8) return 0;
    return slotPtr - 8;
}

static int safePow2(uint32_t exponent) {
    if (exponent >= 31) return 0;
    return 1 << exponent;
}

static bool isPowerOfTwoInt(int value) {
    return value >= 4 && value <= 4096 && (value & (value - 1)) == 0;
}

static int nearestSupportedPowerOfTwo(int value) {
    if (value <= 4) return 4;
    if (value >= 4096) return 4096;
    int lo = 4;
    while ((lo << 1) <= value && lo < 4096) lo <<= 1;
    int hi = std::min(4096, lo << 1);
    return (value - lo <= hi - value) ? lo : hi;
}

static bool normalizePs2TextureImage(const RgbaImage& source, RgbaImage& output, std::string& noteOrError) {
    noteOrError.clear();
    if (source.width <= 0 || source.height <= 0) {
        noteOrError = "Image buffer/dimensions are invalid.";
        return false;
    }
    const uint64_t sourcePixels = uint64_t(source.width) * uint64_t(source.height);
    if (sourcePixels > uint64_t((std::numeric_limits<size_t>::max)()) / 4ull ||
        source.rgba.size() != size_t(sourcePixels * 4ull)) {
        noteOrError = "Image buffer size does not match its dimensions safely.";
        return false;
    }

    if (source.width > 4096 || source.height > 4096) {
        noteOrError = "Texture is larger than the Leeds PS2 4096x4096 limit.";
        return false;
    }

    if (isPowerOfTwoInt(source.width) && isPowerOfTwoInt(source.height)) {
        output = source;
        return true;
    }

    const int targetWidth = nearestSupportedPowerOfTwo(source.width);
    const int targetHeight = nearestSupportedPowerOfTwo(source.height);
    output = {};
    output.width = targetWidth;
    output.height = targetHeight;
    output.rgba.assign(size_t(targetWidth) * size_t(targetHeight) * 4u, 0u);

    // Bilinear resize keeps arbitrary source PNGs usable while the archive still
    // receives the power-of-two dimensions required by the Leeds PS2 header.
    for (int y = 0; y < targetHeight; ++y) {
        const float sy = ((float(y) + 0.5f) * float(source.height) / float(targetHeight)) - 0.5f;
        const int y0 = std::clamp(int(std::floor(sy)), 0, source.height - 1);
        const int y1 = std::min(y0 + 1, source.height - 1);
        const float fy = std::clamp(sy - float(y0), 0.0f, 1.0f);
        for (int x = 0; x < targetWidth; ++x) {
            const float sx = ((float(x) + 0.5f) * float(source.width) / float(targetWidth)) - 0.5f;
            const int x0 = std::clamp(int(std::floor(sx)), 0, source.width - 1);
            const int x1 = std::min(x0 + 1, source.width - 1);
            const float fx = std::clamp(sx - float(x0), 0.0f, 1.0f);
            for (int c = 0; c < 4; ++c) {
                const float p00 = source.rgba[(size_t(y0) * size_t(source.width) + size_t(x0)) * 4u + size_t(c)];
                const float p10 = source.rgba[(size_t(y0) * size_t(source.width) + size_t(x1)) * 4u + size_t(c)];
                const float p01 = source.rgba[(size_t(y1) * size_t(source.width) + size_t(x0)) * 4u + size_t(c)];
                const float p11 = source.rgba[(size_t(y1) * size_t(source.width) + size_t(x1)) * 4u + size_t(c)];
                const float top = p00 + (p10 - p00) * fx;
                const float bottom = p01 + (p11 - p01) * fx;
                const float v = top + (bottom - top) * fy;
                output.rgba[(size_t(y) * size_t(targetWidth) + size_t(x)) * 4u + size_t(c)] =
                    uint8_t(std::clamp(int(std::lround(v)), 0, 255));
            }
        }
    }

    noteOrError = "Resized " + std::to_string(source.width) + "x" + std::to_string(source.height) +
                  " to " + std::to_string(targetWidth) + "x" + std::to_string(targetHeight) +
                  " for the Leeds PS2 texture header.";
    return true;
}

static uint8_t log2ExactInt(int value) {
    uint8_t exponent = 0;
    while (value > 1) {
        value >>= 1;
        ++exponent;
    }
    return exponent;
}

static bool dimensionsReasonable(int width, int height) {
    return width >= 4 && height >= 4 && width <= 4096 && height <= 4096;
}

static bool bppReasonablePsp(uint32_t bpp) {
    return bpp == 4 || bpp == 8 || bpp == 16 || bpp == 32;
}

static bool bppReasonablePs2(uint32_t bpp) {
    return bpp == 4 || bpp == 8 || bpp == 16 || bpp == 32;
}

static bool isPspTextureKind(TextureKind kind) {
    return kind == TextureKind::Psp || kind == TextureKind::RwPsp;
}

static bool parsePspHeader(const std::vector<uint8_t>& data, uint32_t offset, LeedsTextureEntry& entry) {
    if (offset == 0 || size_t(offset) + 16 > data.size()) return false;
    uint32_t rasterOffset = readU32(data, offset + 4);
    uint16_t swizzleWidth = readU16(data, offset + 8);
    uint8_t widthPow2 = data[offset + 10];
    uint8_t heightPow2 = data[offset + 11];
    uint8_t bpp = data[offset + 12];
    uint8_t mipCount = data[offset + 13];
    int width = safePow2(widthPow2);
    int height = safePow2(heightPow2);
    if (!dimensionsReasonable(width, height) || !bppReasonablePsp(bpp)) return false;
    if (rasterOffset == 0 || rasterOffset >= data.size()) return false;
    const uint16_t nativeFormat = readU16(data, offset + 14u);
    unsigned colorFormat = 0;
    if (!swizzleWidth || !storylandPspNativeTextureFormat(bpp, nativeFormat, colorFormat)) return false;
    entry.flags = nativeFormat;
    entry.kind = TextureKind::Psp;
    entry.textureHeaderOffset = offset;
    entry.rasterOffset = rasterOffset;
    entry.swizzleWidth = swizzleWidth;
    entry.widthPow2 = widthPow2;
    entry.heightPow2 = heightPow2;
    entry.bpp = bpp;
    entry.mipCount = mipCount;
    entry.width = width;
    entry.height = height;
    return true;
}

static bool parsePs2Header(const std::vector<uint8_t>& data, uint32_t offset, LeedsTextureEntry& entry, bool compact=false) {
    if (offset == 0 || size_t(offset) + 16 > data.size()) return false;
    uint32_t reserved0 = readU32(data, offset + 0);
    uint32_t reserved1 = readU32(data, offset + 4);
    uint32_t rasterOffset = readU32(data, offset + 8);
    uint32_t flags = readU32(data, offset + 12);

    // LCS PS2 CHK stores its raster pointer and packed raster flags directly
    // before the intrusive texture-list links. The node points to this pair.
    // VCS XTX uses a separate raster header, so only select the CHK layout
    // when the following two fields identify the owning list node.
    if (compact || (readU32(data, offset + 8) == offset &&
        readU32(data, offset + 12) == 0x20u)) {
        rasterOffset = readU32(data, offset + 0);
        flags = readU32(data, offset + 4);
        reserved0 = 0u;
        reserved1 = 0u;
    }

    uint32_t swizzle = flags & 0xFF;
    uint32_t mipCount = (flags >> 8) & 0xF;
    uint32_t bpp = (flags >> 14) & 0x3F;
    // PS2 Stories raster flags follow the Leeds/Rsl ordering used by BLeeds:
    // width exponent at bits 26..31, height exponent at bits 20..25.
    uint32_t widthPow2 = (flags >> 26) & 0x3F;
    uint32_t heightPow2 = (flags >> 20) & 0x3F;
    int width = safePow2(widthPow2);
    int height = safePow2(heightPow2);

    // Older/alternate serialized Leeds header packs width first, then height.
    uint32_t widthPow2Alt = flags & 0x3F;
    uint32_t heightPow2Alt = (flags >> 6) & 0x3F;
    uint32_t bppAlt = (flags >> 12) & 0x3F;
    uint32_t unknownAlt = (flags >> 18) & 0x3;
    uint32_t mipAlt = (flags >> 20) & 0xF;
    uint32_t swizzleAlt = (flags >> 24) & 0xFF;
    int widthAlt = safePow2(widthPow2Alt);
    int heightAlt = safePow2(heightPow2Alt);

    bool standardBad = !dimensionsReasonable(width, height) || !bppReasonablePs2(bpp);
    bool alternateGood = dimensionsReasonable(widthAlt, heightAlt) && bppReasonablePs2(bppAlt);
    if (standardBad && alternateGood) {
        swizzle = swizzleAlt;
        mipCount = mipAlt;
        bpp = bppAlt;
        widthPow2 = widthPow2Alt;
        heightPow2 = heightPow2Alt;
        width = widthAlt;
        height = heightAlt;
        flags = (swizzle & 0xFF) | ((mipCount & 0xF) << 8) | ((unknownAlt & 0x3) << 12) | ((bpp & 0x3F) << 14) | ((heightPow2 & 0x3F) << 20) | ((widthPow2 & 0x3F) << 26);
    }

    if (!dimensionsReasonable(width, height) || !bppReasonablePs2(bpp)) return false;
    if (rasterOffset == 0 || rasterOffset >= data.size()) return false;

    entry.kind = TextureKind::Ps2;
    entry.textureHeaderOffset = offset;
    entry.rasterOffset = rasterOffset;
    entry.reserved0 = reserved0;
    entry.reserved1 = reserved1;
    entry.flags = flags;
    entry.swizzleMask = uint8_t(swizzle);
    entry.mipCount = uint8_t(mipCount);
    entry.bpp = uint8_t(bpp);
    entry.widthPow2 = uint8_t(widthPow2);
    entry.heightPow2 = uint8_t(heightPow2);
    entry.width = width;
    entry.height = height;
    return true;
}

static bool finishDecodedTexture(RgbaImage& image);

static constexpr uint32_t LeedsDdsMagic = 0x20534444u;
static constexpr uint32_t LeedsDxt1 = 0x31545844u;
static constexpr uint32_t LeedsDxt3 = 0x33545844u;
static constexpr uint32_t LeedsDxt5 = 0x35545844u;
static constexpr uint64_t LeedsMaxTextureFileBytes = 1024ull * 1024ull * 1024ull;
static constexpr uint64_t LeedsMaxDecodedTextureBytes = 512ull * 1024ull * 1024ull;

static bool checkedTextureRange(size_t offset, size_t size, size_t total) {
    return offset <= total && size <= total - offset;
}

static bool parseDdsHeader(const std::vector<uint8_t>& data, uint32_t offset, LeedsTextureEntry& entry) {
    if (!checkedTextureRange(size_t(offset), 128u, data.size())) return false;
    if (readU32(data, offset + 0u) != LeedsDdsMagic || readU32(data, offset + 4u) != 124u) return false;

    uint32_t height = readU32(data, offset + 12u);
    uint32_t width = readU32(data, offset + 16u);
    uint32_t mipCount = readU32(data, offset + 28u);
    uint32_t pixelFormatSize = readU32(data, offset + 76u);
    uint32_t pixelFormatFlags = readU32(data, offset + 80u);
    uint32_t fourCc = readU32(data, offset + 84u);
    uint32_t rgbBits = readU32(data, offset + 88u);

    if (pixelFormatSize != 32u || width == 0u || height == 0u || width > 8192u || height > 8192u) return false;
    if (uint64_t(width) > UINT64_MAX / uint64_t(height) ||
        uint64_t(width) * uint64_t(height) > LeedsMaxDecodedTextureBytes / 4ull) return false;

    uint64_t payloadBytes = 0u;
    uint8_t displayBpp = 0u;
    if ((pixelFormatFlags & 0x4u) != 0u) {
        uint64_t blockBytes = fourCc == LeedsDxt1 ? 8u : (fourCc == LeedsDxt3 || fourCc == LeedsDxt5 ? 16u : 0u);
        if (blockBytes == 0u) return false;
        uint64_t blocksWide = (uint64_t(width) + 3u) / 4u;
        uint64_t blocksHigh = (uint64_t(height) + 3u) / 4u;
        if (blocksWide > UINT64_MAX / blocksHigh || blocksWide * blocksHigh > UINT64_MAX / blockBytes) return false;
        payloadBytes = blocksWide * blocksHigh * blockBytes;
        displayBpp = fourCc == LeedsDxt1 ? 4u : 8u;
    } else if ((pixelFormatFlags & 0x40u) != 0u && (rgbBits == 24u || rgbBits == 32u)) {
        uint64_t bytesPerPixel = rgbBits / 8u;
        if (uint64_t(width) > UINT64_MAX / uint64_t(height) || uint64_t(width) * uint64_t(height) > UINT64_MAX / bytesPerPixel) return false;
        payloadBytes = uint64_t(width) * uint64_t(height) * bytesPerPixel;
        displayBpp = uint8_t(rgbBits);
    } else {
        return false;
    }

    uint64_t rasterOffset = uint64_t(offset) + 128u;
    if (payloadBytes > UINT32_MAX || rasterOffset > UINT32_MAX || rasterOffset > data.size() || payloadBytes > data.size() - size_t(rasterOffset)) return false;

    entry.kind = TextureKind::Dds;
    entry.textureHeaderOffset = offset;
    entry.rasterOffset = uint32_t(rasterOffset);
    entry.blockSize = uint32_t(payloadBytes);
    entry.flags = fourCc;
    entry.reserved0 = pixelFormatFlags;
    entry.reserved1 = rgbBits;
    entry.redMask = readU32(data, offset + 92u);
    entry.greenMask = readU32(data, offset + 96u);
    entry.blueMask = readU32(data, offset + 100u);
    entry.alphaMask = readU32(data, offset + 104u);
    entry.width = int(width);
    entry.height = int(height);
    entry.widthPow2 = isPowerOfTwoInt(int(width)) ? log2ExactInt(int(width)) : 0u;
    entry.heightPow2 = isPowerOfTwoInt(int(height)) ? log2ExactInt(int(height)) : 0u;
    entry.bpp = displayBpp;
    entry.mipCount = uint8_t(std::min<uint32_t>(mipCount == 0u ? 1u : mipCount, 255u));
    return true;
}

static bool validateManhuntTextureHeader(const std::vector<uint8_t>& data, std::string& error) {
    if (data.size() < 0x30u || readU32(data, 0) != 0x54444354u) {
        error = "Invalid Manhunt TCDT header."; return false;
    }
    const uint64_t end = readU32(data, 0x10), count = readU32(data, 0x14);
    if (end < 0x30u || (end & 3u) || readU32(data, 8) != data.size() || end + count * 4 != data.size()) {
        error = "Manhunt TCDT size or relocation table is invalid."; return false;
    }
    std::set<uint32_t> fields;
    for (size_t i = 0; i < count; ++i) {
        const uint32_t field = readU32(data, size_t(end) + i * 4);
        if (field < 0x20 || (field & 3u) || uint64_t(field) + 4 > end || !fields.insert(field).second) {
            error = "Manhunt TCDT relocation field is invalid or duplicated."; return false;
        }
        const uint32_t target = readU32(data, field);
        if (target && (target < 0x20 || target >= end)) {
            error = "Manhunt TCDT relocation target is outside the payload."; return false;
        }
    }
    return true;
}

static bool manhuntTcdtHasDds(const std::vector<uint8_t>& data) {
    const uint32_t end = readU32(data, 0x10), count = readU32(data, 0x20);
    uint32_t offset = readU32(data, 0x24);
    std::set<uint32_t> visited;
    for (uint32_t i = 0; i < count && i < 65536; ++i) {
        if (offset < 0x30 || !checkedTextureRange(offset, 0x68, end) || !visited.insert(offset).second) break;
        const uint32_t raster = readU32(data, offset + 0x60);
        if (checkedTextureRange(raster, 4, end) && readU32(data, raster) == LeedsDdsMagic) return true;
        offset = readU32(data, offset);
    }
    return false;
}

#include "src/storyland/storyland_manhunt_ps2_texture.inl"
#include "src/storyland/storyland_manhunt_texture.inl"

static bool parseTcdtCollection(const std::vector<uint8_t>& data, std::vector<LeedsTextureEntry>& entries, std::string& error) {
    if (!validateManhuntTextureHeader(data, error)) return false;
    const uint32_t end = readU32(data, 0x10), count = readU32(data, 0x20);
    const uint32_t last = readU32(data, 0x28);
    uint32_t offset = readU32(data, 0x24), previous = 0x24;
    std::set<uint32_t> visited;
    std::vector<LeedsTextureEntry> parsed;
    if (count > 65536) { error = "Manhunt TCDT texture count is invalid."; return false; }
    for (uint32_t i = 0; i < count; ++i) {
        if (offset < 0x30 || !checkedTextureRange(offset, 0x6C, end) || !visited.insert(offset).second ||
            readU32(data, offset + 4) != previous) { error = "Invalid PC TCDT linked list."; return false; }
        const uint32_t dds = readU32(data, offset + 0x60), size = readU32(data, offset + 0x68);
        LeedsTextureEntry entry;
        if (dds < 0x30 || size < 128 || !checkedTextureRange(dds, size, end) || !parseDdsHeader(data, dds, entry)) {
            error = "PC TCDT DDS header or payload is invalid."; return false;
        }
        entry.name = readCString(data, offset + 8, 64);
        entry.containerBase = offset;
        const uint32_t width = readU32(data, offset + 0x48), height = readU32(data, offset + 0x4C);
        if (entry.name != "picload" && (width != uint32_t(entry.width) || height != uint32_t(entry.height))) {
            error = "PC TCDT and DDS dimensions disagree."; return false;
        }
        const uint32_t mips = std::max(1u, readU32(data, dds + 28));
        uint32_t maximum = 1, dimension = uint32_t(std::max(entry.width, entry.height));
        while (dimension > 1) { dimension >>= 1; ++maximum; }
        if (mips > maximum) { error = "DDS mip count exceeds the image dimensions."; return false; }
        uint64_t expected = 128;
        for (uint32_t level = 0; level < mips; ++level) {
            const uint64_t w = std::max(1, entry.width >> level), h = std::max(1, entry.height >> level);
            expected += (entry.reserved0 & 4u) ? ((w + 3) / 4) * ((h + 3) / 4) * (entry.flags == LeedsDxt1 ? 8 : 16)
                                                : w * h * (entry.reserved1 / 8);
        }
        if (expected != size) { error = "PC TCDT DDS mip payload size disagrees with the header."; return false; }
        parsed.push_back(entry);
        previous = offset; offset = readU32(data, offset);
    }
    if (offset != 0x24 || previous != last) { error = "PC TCDT list count or tail does not match."; return false; }
    entries = std::move(parsed); error.clear(); return true;
}

static void decodeRgb565(uint16_t value, uint8_t& red, uint8_t& green, uint8_t& blue) {
    red = uint8_t(((value >> 11u) & 0x1Fu) * 255u / 31u);
    green = uint8_t(((value >> 5u) & 0x3Fu) * 255u / 63u);
    blue = uint8_t((value & 0x1Fu) * 255u / 31u);
}

static uint8_t expandMaskedChannel(uint32_t value, uint32_t mask, uint8_t defaultValue) {
    if (mask == 0u) return defaultValue;
    uint32_t shift = 0u;
    while (shift < 32u && ((mask >> shift) & 1u) == 0u) ++shift;
    uint32_t normalizedMask = mask >> shift;
    uint32_t bits = 0u;
    uint32_t temp = normalizedMask;
    while ((temp & 1u) != 0u && bits < 32u) {
        ++bits;
        temp >>= 1u;
    }
    if (bits == 0u || bits > 16u || temp != 0u) return defaultValue;
    const uint32_t maximum = (1u << bits) - 1u;
    const uint32_t channel = (value & mask) >> shift;
    return uint8_t((uint64_t(channel) * 255ull + maximum / 2u) / maximum);
}

static void writeDdsPixel(RgbaImage& image, int x, int y, const uint8_t color[4]) {
    if (x < 0 || y < 0 || x >= image.width || y >= image.height) return;
    const size_t pixel = (size_t(y) * size_t(image.width) + size_t(x)) * 4u;
    image.rgba[pixel + 0u] = color[0];
    image.rgba[pixel + 1u] = color[1];
    image.rgba[pixel + 2u] = color[2];
    image.rgba[pixel + 3u] = color[3];
}

static void buildDxtColorTable(uint16_t color0, uint16_t color1, bool allowTransparent, uint8_t table[4][4]) {
    decodeRgb565(color0, table[0][0], table[0][1], table[0][2]);
    table[0][3] = 255u;
    decodeRgb565(color1, table[1][0], table[1][1], table[1][2]);
    table[1][3] = 255u;

    if (!allowTransparent || color0 > color1) {
        for (int channel = 0; channel < 3; ++channel) {
            table[2][channel] = uint8_t((2u * uint32_t(table[0][channel]) + uint32_t(table[1][channel])) / 3u);
            table[3][channel] = uint8_t((uint32_t(table[0][channel]) + 2u * uint32_t(table[1][channel])) / 3u);
        }
        table[2][3] = 255u;
        table[3][3] = 255u;
    } else {
        for (int channel = 0; channel < 3; ++channel) {
            table[2][channel] = uint8_t((uint32_t(table[0][channel]) + uint32_t(table[1][channel])) / 2u);
            table[3][channel] = 0u;
        }
        table[2][3] = 255u;
        table[3][3] = 0u;
    }
}

static bool decodeDdsDxt(const std::vector<uint8_t>& data, const LeedsTextureEntry& entry, RgbaImage& image, std::string& errorMessage) {
    const bool dxt1 = entry.flags == LeedsDxt1;
    const bool dxt3 = entry.flags == LeedsDxt3;
    const bool dxt5 = entry.flags == LeedsDxt5;
    if (!dxt1 && !dxt3 && !dxt5) {
        errorMessage = "Storyland cannot read this DDS compression format.";
        return false;
    }

    const size_t blockBytes = dxt1 ? 8u : 16u;
    const size_t blocksWide = (size_t(entry.width) + 3u) / 4u;
    const size_t blocksHigh = (size_t(entry.height) + 3u) / 4u;
    if (blocksWide != 0u && blocksHigh > (std::numeric_limits<size_t>::max)() / blocksWide) {
        errorMessage = "The DDS file contains too many compressed blocks to load.";
        return false;
    }
    const size_t blockCount = blocksWide * blocksHigh;
    if (blockCount > (std::numeric_limits<size_t>::max)() / blockBytes) {
        errorMessage = "The DDS image data is too large to load.";
        return false;
    }
    const size_t payloadBytes = blockCount * blockBytes;
    if (!checkedTextureRange(entry.rasterOffset, payloadBytes, data.size())) {
        errorMessage = "The DDS compressed image data points outside the file.";
        return false;
    }

    const uint8_t* source = data.data() + entry.rasterOffset;
    for (size_t blockY = 0u; blockY < blocksHigh; ++blockY) {
        for (size_t blockX = 0u; blockX < blocksWide; ++blockX) {
            const uint8_t* block = source + (blockY * blocksWide + blockX) * blockBytes;
            uint8_t alphaValues[16];
            std::fill(std::begin(alphaValues), std::end(alphaValues), uint8_t(255));
            const uint8_t* colorBlock = block;

            if (dxt3) {
                uint64_t alphaBits = 0u;
                for (int byteIndex = 0; byteIndex < 8; ++byteIndex) alphaBits |= uint64_t(block[byteIndex]) << (byteIndex * 8u);
                for (int pixel = 0; pixel < 16; ++pixel) {
                    const uint8_t alpha4 = uint8_t((alphaBits >> (pixel * 4u)) & 0xFu);
                    alphaValues[pixel] = uint8_t(alpha4 * 17u);
                }
                colorBlock = block + 8u;
            } else if (dxt5) {
                const uint8_t alpha0 = block[0];
                const uint8_t alpha1 = block[1];
                uint8_t alphaTable[8] = {alpha0, alpha1, 0, 0, 0, 0, 0, 0};
                if (alpha0 > alpha1) {
                    for (uint32_t index = 1u; index <= 6u; ++index) {
                        alphaTable[index + 1u] = uint8_t(((7u - index) * uint32_t(alpha0) + index * uint32_t(alpha1)) / 7u);
                    }
                } else {
                    for (uint32_t index = 1u; index <= 4u; ++index) {
                        alphaTable[index + 1u] = uint8_t(((5u - index) * uint32_t(alpha0) + index * uint32_t(alpha1)) / 5u);
                    }
                    alphaTable[6] = 0u;
                    alphaTable[7] = 255u;
                }
                uint64_t alphaIndexBits = 0u;
                for (int byteIndex = 0; byteIndex < 6; ++byteIndex) alphaIndexBits |= uint64_t(block[2 + byteIndex]) << (byteIndex * 8u);
                for (int pixel = 0; pixel < 16; ++pixel) alphaValues[pixel] = alphaTable[(alphaIndexBits >> (pixel * 3u)) & 0x7u];
                colorBlock = block + 8u;
            }

            const uint16_t color0 = uint16_t(colorBlock[0]) | (uint16_t(colorBlock[1]) << 8u);
            const uint16_t color1 = uint16_t(colorBlock[2]) | (uint16_t(colorBlock[3]) << 8u);
            uint8_t colorTable[4][4] = {};
            buildDxtColorTable(color0, color1, dxt1, colorTable);
            const uint32_t colorBits = uint32_t(colorBlock[4]) |
                                       (uint32_t(colorBlock[5]) << 8u) |
                                       (uint32_t(colorBlock[6]) << 16u) |
                                       (uint32_t(colorBlock[7]) << 24u);

            for (int localY = 0; localY < 4; ++localY) {
                for (int localX = 0; localX < 4; ++localX) {
                    const int pixelIndex = localY * 4 + localX;
                    const uint32_t colorIndex = (colorBits >> (pixelIndex * 2u)) & 0x3u;
                    uint8_t color[4] = {
                        colorTable[colorIndex][0],
                        colorTable[colorIndex][1],
                        colorTable[colorIndex][2],
                        colorTable[colorIndex][3]
                    };
                    if (!dxt1 || color[3] != 0u) color[3] = alphaValues[pixelIndex];
                    writeDdsPixel(image, int(blockX * 4u) + localX, int(blockY * 4u) + localY, color);
                }
            }
        }
    }
    return true;
}

static bool decodeDdsRgb(const std::vector<uint8_t>& data, const LeedsTextureEntry& entry, RgbaImage& image, std::string& errorMessage) {
    const uint32_t rgbBits = entry.reserved1;
    if (rgbBits != 24u && rgbBits != 32u) {
        errorMessage = "Storyland cannot read this DDS color depth.";
        return false;
    }
    const size_t bytesPerPixel = rgbBits / 8u;
    const size_t rowBytes = size_t(entry.width) * bytesPerPixel;
    if (rowBytes > (std::numeric_limits<size_t>::max)() / size_t(entry.height)) {
        errorMessage = "The DDS color data is too large to load.";
        return false;
    }
    const size_t payloadBytes = rowBytes * size_t(entry.height);
    if (!checkedTextureRange(entry.rasterOffset, payloadBytes, data.size())) {
        errorMessage = "The DDS color data points outside the file.";
        return false;
    }

    const uint8_t* source = data.data() + entry.rasterOffset;
    for (int y = 0; y < entry.height; ++y) {
        for (int x = 0; x < entry.width; ++x) {
            const uint8_t* pixelBytes = source + size_t(y) * rowBytes + size_t(x) * bytesPerPixel;
            uint32_t packed = uint32_t(pixelBytes[0]) | (uint32_t(pixelBytes[1]) << 8u) | (uint32_t(pixelBytes[2]) << 16u);
            if (bytesPerPixel == 4u) packed |= uint32_t(pixelBytes[3]) << 24u;
            uint8_t color[4] = {
                expandMaskedChannel(packed, entry.redMask, pixelBytes[2]),
                expandMaskedChannel(packed, entry.greenMask, pixelBytes[1]),
                expandMaskedChannel(packed, entry.blueMask, pixelBytes[0]),
                expandMaskedChannel(packed, entry.alphaMask, 255u)
            };
            writeDdsPixel(image, x, y, color);
        }
    }
    return true;
}

static bool decodeDdsTexture(const std::vector<uint8_t>& data, const LeedsTextureEntry& entry, RgbaImage& image, std::string& errorMessage) {
    if (entry.width <= 0 || entry.height <= 0) {
        errorMessage = "DDS texture has invalid dimensions.";
        return false;
    }
    const uint64_t pixelCount = uint64_t(entry.width) * uint64_t(entry.height);
    if (pixelCount > LeedsMaxDecodedTextureBytes / 4ull) {
        errorMessage = "DDS texture is too large to decode safely.";
        return false;
    }
    image.width = entry.width;
    image.height = entry.height;
    image.rgba.assign(size_t(pixelCount) * 4u, uint8_t(0));

    if ((entry.reserved0 & 0x4u) != 0u) {
        if (!decodeDdsDxt(data, entry, image, errorMessage)) return false;
    } else if ((entry.reserved0 & 0x40u) != 0u) {
        if (!decodeDdsRgb(data, entry, image, errorMessage)) return false;
    } else {
        errorMessage = "Unsupported DDS pixel format.";
        return false;
    }
    return finishDecodedTexture(image);
}

static bool parseCtwStandaloneTex(const std::vector<uint8_t>& data, LeedsTextureEntry& entry) {
    if (data.size() < 12) return false;

    uint16_t width = readU16(data, 0x00);
    uint16_t height = readU16(data, 0x02);
    uint16_t marker = readU16(data, 0x04);
    uint16_t format = readU16(data, 0x06);
    uint32_t storedBytes = readU32(data, 0x08);

    if (!dimensionsReasonable(width, height)) return false;
    if ((marker & 0xFF00u) != 0x8C00u) return false;
    if (storedBytes == 0 || uint64_t(12u) + uint64_t(storedBytes) > uint64_t(data.size())) return false;

    entry = LeedsTextureEntry{};
    entry.name = "texture";
    entry.kind = TextureKind::CtwTex;
    entry.textureHeaderOffset = 0;
    entry.rasterOffset = 12;
    entry.blockSize = storedBytes;
    entry.flags = uint32_t(format) | (uint32_t(marker) << 16);
    entry.reserved0 = marker;
    entry.reserved1 = format;
    entry.width = width;
    entry.height = height;
    entry.widthPow2 = isPowerOfTwoInt(width) ? log2ExactInt(width) : 0;
    entry.heightPow2 = isPowerOfTwoInt(height) ? log2ExactInt(height) : 0;

    if (format == 0x0004u || format == 0x0104u) {
        uint32_t need = uint32_t(((uint32_t(width) + 3u) / 4u) * ((uint32_t(height) + 3u) / 4u) * 8u);
        if (storedBytes < need) return false;
        entry.bpp = 4;
        return true;
    }

    if (format == 0x0002u || format == 0x0102u) {
        uint32_t need = uint32_t(((uint32_t(width) + 7u) / 8u) * ((uint32_t(height) + 3u) / 4u) * 8u);
        if (storedBytes < need) return false;
        entry.bpp = 2;
        return true;
    }

    return false;
}

static bool rwBuildStampSupported(uint32_t stamp) {
    return storylandRwGame(stamp) != StorylandRwGame::Unknown;
}

static bool rwChunkHeaderValid(const std::vector<uint8_t>& data, size_t offset, size_t limit, uint32_t expectedType) {
    if (limit > data.size() || offset > limit || limit - offset < 12u) return false;
    uint32_t type = readU32(data, offset + 0u);
    uint32_t size = readU32(data, offset + 4u);
    uint32_t version = readU32(data, offset + 8u);
    if (type != expectedType || !rwBuildStampSupported(version)) return false;
    return size <= limit - offset - 12u;
}

static bool parseRwStringChunk(
    const std::vector<uint8_t>& data,
    size_t offset,
    size_t limit,
    std::string& textOut,
    size_t& nextOffsetOut
) {
    textOut.clear();
    nextOffsetOut = offset;
    if (!rwChunkHeaderValid(data, offset, limit, 0x02u)) return false;
    uint32_t size = readU32(data, offset + 4u);
    if (size > 1024u) return false;

    size_t payload = offset + 12u;
    for (uint32_t index = 0u; index < size; ++index) {
        unsigned char ch = data[payload + index];
        if (ch == 0u) break;
        if (ch < 32u || ch >= 127u) {
            textOut.clear();
            return false;
        }
        textOut.push_back(char(ch));
    }
    nextOffsetOut = payload + size_t(size);
    return true;
}


static std::string rwFixedAscii(const std::vector<uint8_t>& data, size_t offset, size_t length) {
    if (offset > data.size() || length > data.size() - offset) return {};
    std::string out;
    out.reserve(length);
    for (size_t i = 0; i < length; ++i) {
        unsigned char ch = data[offset + i];
        if (ch == 0u) break;
        if (ch < 32u || ch >= 127u) return {};
        out.push_back(char(ch));
    }
    return out;
}

static bool parseLcsBetaRwTxd(
    const std::vector<uint8_t>& data,
    std::vector<LeedsTextureEntry>& entriesOut,
    std::string& errorMessage
) {
    entriesOut.clear();
    if (data.size() < 28u ||
        readU32(data, 0u) != 0x16u ||
        readU32(data, 8u) != 0x1003FFFFu) {
        return false;
    }

    const uint32_t rootPayloadSize = readU32(data, 4u);
    if (uint64_t(rootPayloadSize) + 12ull > data.size()) {
        errorMessage = "The LCS beta TXD file is incomplete.";
        return false;
    }
    const size_t rootEnd = 12u + size_t(rootPayloadSize);

    size_t cursor = 12u;
    if (!rwChunkHeaderValid(data, cursor, rootEnd, 0x01u)) {
        errorMessage = "The LCS beta TXD archive header is invalid.";
        return false;
    }
    const uint32_t dictionaryStructSize = readU32(data, cursor + 4u);
    if (dictionaryStructSize < 4u || dictionaryStructSize > 32u) {
        errorMessage = "The LCS beta TXD archive header has an invalid size.";
        return false;
    }
    const uint32_t textureCount = readU16(data, cursor + 12u);
    if (textureCount > 4096u) {
        errorMessage = "The LCS beta TXD archive contains too many textures to load.";
        return false;
    }
    cursor += 12u + size_t(dictionaryStructSize);

    // Empty dictionaries are valid in the May 2005 beta data.
    if (textureCount == 0u) {
        errorMessage.clear();
        return true;
    }

    entriesOut.reserve(textureCount);
    for (uint32_t textureIndex = 0u; textureIndex < textureCount; ++textureIndex) {
        if (!rwChunkHeaderValid(data, cursor, rootEnd, 0x15u)) {
            errorMessage = "The LCS beta TXD file ended before all textures could be read.";
            entriesOut.clear();
            return false;
        }
        const size_t nativeEnd = cursor + 12u + size_t(readU32(data, cursor + 4u));
        const size_t nativeBase = cursor;
        size_t child = cursor + 12u;

        if (!rwChunkHeaderValid(data, child, nativeEnd, 0x01u)) {
            errorMessage = "An LCS beta texture header is invalid.";
            entriesOut.clear();
            return false;
        }
        const uint32_t structSize = readU32(data, child + 4u);
        const size_t payload = child + 12u;
        if (structSize < 0x5Cu || payload > nativeEnd || structSize > nativeEnd - payload) {
            errorMessage = "An LCS beta texture header is incomplete.";
            entriesOut.clear();
            return false;
        }

        // Verified May-2005 PSP native texture payload:
        // +00 platform id (8), +04 filter/addressing,
        // +08 name[32], +28 mask[32], +48 raster format,
        // +50 width/height packed u16/u16,
        // +54 depth/mips/flags, +58 base raster byte count, +5C raster.
        const uint32_t platformId = readU32(data, payload + 0x00u);
        if (platformId != 8u) {
            errorMessage = "The LCS beta TXD archive contains a texture for a different platform.";
            entriesOut.clear();
            return false;
        }

        const uint32_t dimensions = readU32(data, payload + 0x50u);
        const uint32_t packedFormat = readU32(data, payload + 0x54u);
        const uint32_t rasterBytes = readU32(data, payload + 0x58u);
        const uint32_t width = dimensions & 0xFFFFu;
        const uint32_t height = (dimensions >> 16u) & 0xFFFFu;
        uint32_t bpp = packedFormat & 0xFFu;
        uint32_t mipCount = (packedFormat >> 8u) & 0xFFu;
        if (mipCount == 0u) mipCount = 1u;

        if (!dimensionsReasonable(int(width), int(height)) ||
            (bpp != 4u && bpp != 8u && bpp != 16u && bpp != 32u) ||
            mipCount > 16u) {
            errorMessage = "Storyland cannot read this LCS beta texture size, color depth or number of smaller image levels.";
            entriesOut.clear();
            return false;
        }

        const size_t rasterOffset = payload + 0x5Cu;
        const uint64_t minimumBaseBytes =
            bpp == 4u ? (uint64_t(width) * uint64_t(height) + 1ull) / 2ull :
            bpp == 8u ? uint64_t(width) * uint64_t(height) :
            bpp == 16u ? uint64_t(width) * uint64_t(height) * 2ull :
                         uint64_t(width) * uint64_t(height) * 4ull;
        if (rasterBytes < minimumBaseBytes ||
            uint64_t(rasterOffset) + uint64_t(rasterBytes) > uint64_t(payload) + uint64_t(structSize)) {
            errorMessage = "The LCS beta TXD pixel data is incomplete.";
            entriesOut.clear();
            return false;
        }

        LeedsTextureEntry entry;
        entry.name = rwFixedAscii(data, payload + 0x08u, 32u);
        if (entry.name.empty()) entry.name = "texture_" + std::to_string(textureIndex);
        entry.kind = TextureKind::RwPsp;
        entry.containerBase = uint32_t(nativeBase);
        entry.textureHeaderOffset = uint32_t(payload);
        entry.rasterOffset = uint32_t(rasterOffset);
        entry.blockSize = rasterBytes;
        entry.flags = readU32(data, payload + 0x48u);
        entry.reserved0 = readU32(data, payload + 0x04u);
        entry.width = int(width);
        entry.height = int(height);
        entry.widthPow2 = isPowerOfTwoInt(int(width)) ? log2ExactInt(int(width)) : 0u;
        entry.heightPow2 = isPowerOfTwoInt(int(height)) ? log2ExactInt(int(height)) : 0u;
        entry.bpp = uint8_t(bpp);
        entry.mipCount = uint8_t(mipCount);

        // 32bpp beta samples are linear RGBA. Paletted payloads continue to use
        // the existing PSP native unswizzle/palette path.
        entry.swizzleWidth =
            bpp == 32u ? 0u :
            uint16_t(bpp == 4u ? std::max<uint32_t>(1u, width / 2u) : width);
        entriesOut.push_back(entry);

        cursor = nativeEnd;
        if (rwChunkHeaderValid(data, cursor, rootEnd, 0x03u)) {
            cursor += 12u + size_t(readU32(data, cursor + 4u));
        }
    }

    errorMessage.clear();
    return true;
}


static bool parseDesktopRwTxd(
    const std::vector<uint8_t>& data,
    std::vector<LeedsTextureEntry>& entriesOut,
    std::string& errorMessage
) {
    entriesOut.clear();
    if (data.size() < 32u ||
        readU32(data, 0u) != 0x16u ||
        storylandRwGame(readU32(data, 8u)) == StorylandRwGame::Unknown) {
        return false;
    }

    const uint64_t rootEnd64 = 12ull + readU32(data, 4u);
    if (rootEnd64 > data.size()) {
        errorMessage = "The PC RenderWare TXD file is incomplete.";
        return false;
    }
    const size_t rootEnd = size_t(rootEnd64);
    size_t cursor = 12u;

    if (!rwChunkHeaderValid(data, cursor, rootEnd, 0x01u)) {
        errorMessage = "The PC RenderWare TXD archive header is invalid.";
        return false;
    }

    const uint32_t dictionaryStructSize = readU32(data, cursor + 4u);
    if (dictionaryStructSize < 4u ||
        cursor + 12u + dictionaryStructSize > rootEnd) {
        errorMessage = "The PC RenderWare TXD archive header is incomplete.";
        return false;
    }

    const uint32_t textureCount = readU16(data, cursor + 12u);
    if (textureCount > 4096u) {
        errorMessage = "The PC RenderWare TXD archive contains too many textures to load.";
        return false;
    }

    cursor += 12u + size_t(dictionaryStructSize);
    entriesOut.reserve(textureCount);

    for (uint32_t textureIndex = 0u;
         textureIndex < textureCount;
         ++textureIndex) {
        if (!rwChunkHeaderValid(data, cursor, rootEnd, 0x15u)) {
            errorMessage = "PC RenderWare TXD ended before all textures were read.";
            entriesOut.clear();
            return false;
        }

        const size_t nativeEnd =
            cursor + 12u + size_t(readU32(data, cursor + 4u));
        const size_t nativeBase = cursor;
        size_t child = cursor + 12u;

        if (!rwChunkHeaderValid(data, child, nativeEnd, 0x01u)) {
            errorMessage = "PC RenderWare texture has an invalid data block.";
            entriesOut.clear();
            return false;
        }

        const uint32_t structSize = readU32(data, child + 4u);
        const size_t payload = child + 12u;
        if (structSize < 88u ||
            payload + size_t(structSize) > nativeEnd) {
            errorMessage = "The PC RenderWare texture header is incomplete.";
            entriesOut.clear();
            return false;
        }

        const uint32_t platformId = readU32(data, payload + 0u);
        if (platformId != 8u && platformId != 9u) {
            errorMessage = "PC RenderWare TXD contains a non-PC texture.";
            entriesOut.clear();
            return false;
        }

        const uint32_t rasterFormat = readU32(data, payload + 72u);
        uint32_t d3dFormat = readU32(data, payload + 76u);
        const uint16_t width = readU16(data, payload + 80u);
        const uint16_t height = readU16(data, payload + 82u);
        const uint8_t depth = data[payload + 84u];
        const uint8_t mipCount = data[payload + 85u];
        const uint8_t rasterType = data[payload + 86u];
        const uint8_t flags = data[payload + 87u];
        if (platformId == 8u) {
            // D3D8 stores hasAlpha at +76 and compression 0..5 at +87.
            // D3D9 stores D3DFORMAT at +76 and raster flags at +87.
            if (flags > 5u) {
                errorMessage = "The Direct3D 8 texture uses an invalid compression format.";
                entriesOut.clear();
                return false;
            }
            if (flags == 1u) d3dFormat = LeedsDxt1;
            else if (flags == 2u || flags == 3u) d3dFormat = LeedsDxt3;
            else if (flags == 4u || flags == 5u) d3dFormat = LeedsDxt5;
            else d3dFormat = 0u;
        }

        if (!dimensionsReasonable(int(width), int(height)) ||
            mipCount == 0u || mipCount > 16u) {
            errorMessage = "The PC RenderWare texture has an invalid size or number of smaller image levels.";
            entriesOut.clear();
            return false;
        }

        size_t rasterCursor = payload + 88u;

        // PC palettes, when present, precede the mip payloads.
        const bool pal8 = (rasterFormat & 0x2000u) != 0u;
        const bool pal4 = (rasterFormat & 0x4000u) != 0u;
        if (pal8) {
            if (rasterCursor + 256u * 4u > payload + structSize) {
                errorMessage = "The PC RenderWare texture color palette is incomplete.";
                entriesOut.clear();
                return false;
            }
            rasterCursor += 256u * 4u;
        } else if (pal4) {
            // GTA SA PC PAL4 data is uncommon. Reserve the conventional
            // 32-entry PC palette so unsupported PAL4 files fail safely later.
            if (rasterCursor + 32u * 4u > payload + structSize) {
                errorMessage = "The PC RenderWare texture color palette is incomplete.";
                entriesOut.clear();
                return false;
            }
            rasterCursor += 32u * 4u;
        }

        if (rasterCursor + 4u > payload + structSize) {
            errorMessage = "The PC RenderWare texture has no pixel data.";
            entriesOut.clear();
            return false;
        }

        const uint32_t rasterBytes = readU32(data, rasterCursor);
        rasterCursor += 4u;
        if (uint64_t(rasterCursor) + uint64_t(rasterBytes) >
            uint64_t(payload) + uint64_t(structSize)) {
            errorMessage = "The PC RenderWare texture pixel data is incomplete.";
            entriesOut.clear();
            return false;
        }

        // Validate every declared mip, including levels not displayed.
        size_t mipCursor = rasterCursor + rasterBytes;
        for (uint32_t mip = 1u; mip < mipCount; ++mip) {
            if (mipCursor + 4u > payload + structSize) {
                errorMessage = "A smaller image level in the PC RenderWare texture has an incomplete header.";
                entriesOut.clear(); return false;
            }
            const uint32_t size = readU32(data, mipCursor);
            mipCursor += 4u;
            if (uint64_t(mipCursor) + size > uint64_t(payload) + structSize) {
                errorMessage = "A smaller image level in the PC RenderWare texture has incomplete pixel data.";
                entriesOut.clear(); return false;
            }
            mipCursor += size;
        }

        LeedsTextureEntry entry;
        entry.name = rwFixedAscii(data, payload + 8u, 32u);
        if (entry.name.empty()) {
            entry.name = "texture_" + std::to_string(textureIndex);
        }
        entry.kind = TextureKind::RwPc;
        entry.containerBase = uint32_t(nativeBase);
        entry.textureHeaderOffset = uint32_t(payload);
        entry.rasterOffset = uint32_t(rasterCursor);
        entry.blockSize = rasterBytes;
        entry.flags = d3dFormat;
        entry.reserved0 = rasterFormat;
        entry.reserved1 =
            uint32_t(depth) |
            (uint32_t(rasterType) << 8u) |
            (uint32_t(flags) << 16u);
        entry.width = int(width);
        entry.height = int(height);
        entry.bpp = depth;
        entry.mipCount = mipCount;
        entriesOut.push_back(entry);

        cursor = nativeEnd;
        if (rwChunkHeaderValid(data, cursor, rootEnd, 0x03u)) {
            cursor += 12u + size_t(readU32(data, cursor + 4u));
        }
    }

    errorMessage.clear();
    return true;
}

static bool parseMobileGifImages(const std::vector<uint8_t>& data, size_t begin, size_t size,
                                std::vector<uint32_t>& offsets, std::vector<uint32_t>& sizes) {
    const size_t end = begin + size;
    if (end > data.size()) return false;
    while (begin < end) {
        if (end - begin < 16u) return false;
        const uint32_t low = readU32(data, begin);
        const uint32_t high = readU32(data, begin + 4u);
        const uint32_t count = low & 0x7FFFu;
        const uint32_t mode = (high >> 26u) & 3u;
        const uint32_t registers = ((high >> 28u) & 15u) ? ((high >> 28u) & 15u) : 16u;
        begin += 16u;
        uint64_t bytes = 0u;
        if (mode == 0u) bytes = uint64_t(count) * registers * 16u;
        else if (mode == 1u) bytes = ((uint64_t(count) * registers + 1u) / 2u) * 16u;
        else if (mode == 2u) { bytes = uint64_t(count) * 16u; offsets.push_back(uint32_t(begin)); sizes.push_back(uint32_t(bytes)); }
        else return false;
        if (bytes > end - begin) return false;
        begin += size_t(bytes);
    }
    return !offsets.empty();
}

static bool parseMobileLcsRwTxd(const std::vector<uint8_t>& data,
                              std::vector<LeedsTextureEntry>& entriesOut, std::string& errorMessage) {
    entriesOut.clear();
    auto fail = [&](const char* message) { errorMessage = message; entriesOut.clear(); return false; };
    if (data.size() < 28u || readU32(data, 0u) != 0x16u ||
        !rwChunkHeaderValid(data, 12u, data.size(), 1u) || readU32(data, 16u) != 4u)
        return fail("Invalid mobile TXD dictionary header.");
    const uint32_t count = readU16(data, 24u);
    if (count > 16384u) return fail("Mobile TXD has too many textures.");
    size_t cursor = 28u;
    for (uint32_t index = 0u; index < count; ++index) {
        const size_t native = cursor;
        if (!rwChunkHeaderValid(data, cursor, data.size(), 0x15u)) return fail("Mobile TXD texture header is incomplete.");
        cursor += 12u;
        if (!rwChunkHeaderValid(data, cursor, data.size(), 1u) || readU32(data, cursor + 4u) != 8u)
            return fail("Mobile TXD platform header is invalid.");
        const uint32_t platform = readU32(data, cursor + 12u);
        const bool transfers = platform == 0x00325350u;
        if (!transfers && platform != 0x00505350u) return fail("Unsupported mobile TXD platform.");
        cursor += 20u;
        std::string name, mask;
        size_t next = cursor;
        if (!parseRwStringChunk(data, cursor, data.size(), name, next)) return fail("Invalid mobile texture name.");
        cursor = next;
        if (!parseRwStringChunk(data, cursor, data.size(), mask, next)) return fail("Invalid mobile texture mask name.");
        cursor = next;
        if (!rwChunkHeaderValid(data, cursor, data.size(), 1u)) return fail("Invalid mobile raster container.");
        cursor += 12u;
        if (!rwChunkHeaderValid(data, cursor, data.size(), 1u)) return fail("Invalid mobile raster header.");
        const uint32_t headerSize = readU32(data, cursor + 4u);
        if (headerSize != (transfers ? 64u : 20u)) return fail("Unsupported mobile raster header size.");
        LeedsTextureEntry entry;
        entry.name = name.empty() ? "texture" + std::to_string(index) : name;
        entry.kind = TextureKind::RwMobile;
        entry.containerBase = uint32_t(native);
        entry.textureHeaderOffset = uint32_t(cursor + 12u);
        entry.width = int(readU32(data, cursor + 12u));
        entry.height = int(readU32(data, cursor + 16u));
        const uint32_t depth = readU32(data, cursor + 20u);
        if (!dimensionsReasonable(entry.width, entry.height) || (depth != 4u && depth != 8u && depth != 16u && depth != 32u))
            return fail("Invalid mobile texture dimensions or depth.");
        entry.bpp = uint8_t(depth);
        const uint32_t mipCount = transfers ? 0u : readU32(data, cursor + 24u);
        entry.flags = transfers ? 0u : readU32(data, cursor + 28u);
        cursor += 12u + headerSize;
        if (!rwChunkHeaderValid(data, cursor, data.size(), 1u)) return fail("Mobile raster pixels are incomplete.");
        entry.rasterOffset = uint32_t(cursor + 12u);
        entry.blockSize = readU32(data, cursor + 4u);
        if (transfers) {
            if ((depth != 4u && depth != 8u) || !parseMobileGifImages(data, entry.rasterOffset, entry.blockSize,
                    entry.mobileMipOffsets, entry.mobileMipSizes) || entry.mobileMipOffsets.size() < 2u)
                return fail("Invalid mobile PS2 raster uploads.");
            entry.mobilePaletteOffset = entry.mobileMipOffsets.back();
            entry.mobilePaletteBytes = entry.mobileMipSizes.back();
            entry.mobileMipOffsets.pop_back(); entry.mobileMipSizes.pop_back();
            if (entry.mobilePaletteBytes < (depth == 4u ? 96u : 1024u)) return fail("Mobile palette upload is incomplete.");
            entry.mipCount = uint8_t(entry.mobileMipOffsets.size());
            entry.reserved1 = 1u;
        } else {
            if (mipCount == 0u || mipCount > 16u || entry.flags != 0u) return fail("Unsupported mobile mipmap count or layout flags.");
            entry.mipCount = uint8_t(mipCount);
            uint64_t offset = entry.rasterOffset;
            for (uint32_t level = 0u; level < mipCount; ++level) {
                const uint64_t width = std::max(1, entry.width >> level), height = std::max(1, entry.height >> level);
                const uint64_t bytes = (width * height * depth + 7u) / 8u;
                if (offset + bytes > uint64_t(entry.rasterOffset) + entry.blockSize) return fail("Mobile mipmap pixels are incomplete.");
                entry.mobileMipOffsets.push_back(uint32_t(offset)); entry.mobileMipSizes.push_back(uint32_t(bytes)); offset += bytes;
            }
            entry.mobilePaletteOffset = uint32_t(offset);
            entry.mobilePaletteBytes = depth == 4u ? 64u : depth == 8u ? 1024u : 0u;
            const uint64_t expected = offset - entry.rasterOffset + entry.mobilePaletteBytes;
            if (entry.blockSize != expected && !(depth == 32u && entry.blockSize == expected + 4u))
                return fail("Mobile raster size does not match its mipmaps and palette.");
        }
        entry.widthPow2 = isPowerOfTwoInt(entry.width) ? log2ExactInt(entry.width) : 0u;
        entry.heightPow2 = isPowerOfTwoInt(entry.height) ? log2ExactInt(entry.height) : 0u;
        entriesOut.push_back(std::move(entry));
        cursor += 12u + readU32(data, cursor + 4u);
        if (!rwChunkHeaderValid(data, cursor, data.size(), 3u)) return fail("Mobile texture extension is incomplete.");
        cursor += 12u + readU32(data, cursor + 4u);
    }
    if (!rwChunkHeaderValid(data, cursor, data.size(), 3u)) return fail("Mobile dictionary extension is incomplete.");
    errorMessage.clear();
    return true;
}

static uint32_t ctwPart1By1(uint32_t value) {
    value &= 0x0000FFFFu;
    value = (value | (value << 8)) & 0x00FF00FFu;
    value = (value | (value << 4)) & 0x0F0F0F0Fu;
    value = (value | (value << 2)) & 0x33333333u;
    value = (value | (value << 1)) & 0x55555555u;
    return value;
}

static uint32_t ctwMortonIndex(uint32_t x, uint32_t y) {
    return ctwPart1By1(x) | (ctwPart1By1(y) << 1);
}

static uint8_t ctwExpand3(uint32_t value) {
    value &= 0x7u;
    return uint8_t((value << 5) | (value << 2) | (value >> 1));
}

static uint8_t ctwExpand4(uint32_t value) {
    value &= 0xFu;
    return uint8_t((value << 4) | value);
}

static uint8_t ctwExpand5(uint32_t value) {
    value &= 0x1Fu;
    return uint8_t((value << 3) | (value >> 2));
}

static void ctwPvrtcColorA(uint32_t colorData, uint8_t out[4]) {
    if (colorData & 0x8000u) {
        out[0] = ctwExpand5((colorData >> 10) & 0x1Fu);
        out[1] = ctwExpand5((colorData >> 5) & 0x1Fu);
        out[2] = ctwExpand4((colorData >> 1) & 0x0Fu);
        out[3] = 255;
    } else {
        out[0] = ctwExpand4((colorData >> 8) & 0x0Fu);
        out[1] = ctwExpand4((colorData >> 4) & 0x0Fu);
        out[2] = ctwExpand3((colorData >> 1) & 0x07u);
        out[3] = ctwExpand3((colorData >> 12) & 0x07u);
    }
}

static void ctwPvrtcColorB(uint32_t colorData, uint8_t out[4]) {
    if (colorData & 0x80000000u) {
        out[0] = ctwExpand5((colorData >> 26) & 0x1Fu);
        out[1] = ctwExpand5((colorData >> 21) & 0x1Fu);
        out[2] = ctwExpand5((colorData >> 16) & 0x1Fu);
        out[3] = 255;
    } else {
        out[0] = ctwExpand4((colorData >> 24) & 0x0Fu);
        out[1] = ctwExpand4((colorData >> 20) & 0x0Fu);
        out[2] = ctwExpand4((colorData >> 16) & 0x0Fu);
        out[3] = ctwExpand3((colorData >> 28) & 0x07u);
    }
}

static bool decodeCtwPvrtcTexture(const std::vector<uint8_t>& data, const LeedsTextureEntry& entry, RgbaImage& image, std::string& errorMessage) {
    int width = entry.width;
    int height = entry.height;
    if (width <= 0 || height <= 0) {
        errorMessage = "Invalid CTW TEX dimensions.";
        return false;
    }

    bool twoBpp = (uint16_t(entry.flags & 0xFFFFu) == 0x0002u || uint16_t(entry.flags & 0xFFFFu) == 0x0102u);
    uint32_t blockWidth = twoBpp ? 8u : 4u;
    uint32_t blockHeight = 4u;
    uint32_t blocksX = uint32_t((uint32_t(width) + blockWidth - 1u) / blockWidth);
    uint32_t blocksY = uint32_t((uint32_t(height) + blockHeight - 1u) / blockHeight);
    uint64_t need = uint64_t(blocksX) * uint64_t(blocksY) * 8ull;
    if (uint64_t(entry.rasterOffset) + need > uint64_t(data.size())) {
        errorMessage = "The CTW TEX compressed pixel data is incomplete.";
        return false;
    }

    image.width = width;
    image.height = height;
    image.rgba.assign(size_t(width) * size_t(height) * 4u, 255);

    const uint8_t* src = data.data() + entry.rasterOffset;
    bool mortonBlocks = isPowerOfTwoInt(int(blocksX)) && isPowerOfTwoInt(int(blocksY));
    uint32_t blockCount = blocksX * blocksY;
    if (mortonBlocks && ctwMortonIndex(blocksX - 1u, blocksY - 1u) >= blockCount) mortonBlocks = false;

    for (uint32_t by = 0; by < blocksY; ++by) {
        for (uint32_t bx = 0; bx < blocksX; ++bx) {
            uint32_t blockIndex = mortonBlocks ? ctwMortonIndex(bx, by) : (by * blocksX + bx);
            size_t pos = size_t(blockIndex) * 8u;
            if (pos + 8u > size_t(need)) continue;

            uint32_t modulation = uint32_t(src[pos + 0]) | (uint32_t(src[pos + 1]) << 8) | (uint32_t(src[pos + 2]) << 16) | (uint32_t(src[pos + 3]) << 24);
            uint32_t colorData = uint32_t(src[pos + 4]) | (uint32_t(src[pos + 5]) << 8) | (uint32_t(src[pos + 6]) << 16) | (uint32_t(src[pos + 7]) << 24);

            uint8_t colorA[4] = {};
            uint8_t colorB[4] = {};
            ctwPvrtcColorA(colorData, colorA);
            ctwPvrtcColorB(colorData, colorB);

            for (uint32_t py = 0; py < blockHeight; ++py) {
                for (uint32_t px = 0; px < blockWidth; ++px) {
                    uint32_t x = bx * blockWidth + px;
                    uint32_t y = by * blockHeight + py;
                    if (x >= uint32_t(width) || y >= uint32_t(height)) continue;

                    uint32_t weight = 0;
                    if (twoBpp) {
                        uint32_t bit = (modulation >> (py * blockWidth + px)) & 0x1u;
                        weight = bit ? 8u : 0u;
                    } else {
                        uint32_t code = (modulation >> (2u * (py * blockWidth + px))) & 0x3u;
                        static const uint32_t weights[4] = {0u, 3u, 5u, 8u};
                        weight = weights[code];
                    }

                    size_t dst = (size_t(y) * size_t(width) + size_t(x)) * 4u;
                    for (int ch = 0; ch < 4; ++ch) {
                        image.rgba[dst + size_t(ch)] = uint8_t((uint32_t(colorA[ch]) * (8u - weight) + uint32_t(colorB[ch]) * weight) / 8u);
                    }
                }
            }
        }
    }

    return finishDecodedTexture(image);
}

static bool decodeCtwUnknownTexture(const std::vector<uint8_t>& data, const LeedsTextureEntry& entry, RgbaImage& image, std::string& errorMessage) {
    int width = entry.width;
    int height = entry.height;
    if (width <= 0 || height <= 0) {
        errorMessage = "Invalid CTW TEX dimensions.";
        return false;
    }

    image.width = width;
    image.height = height;
    image.rgba.assign(size_t(width) * size_t(height) * 4u, 255);
    const uint8_t* src = data.data() + entry.rasterOffset;
    uint32_t available = entry.blockSize;
    for (size_t i = 0; i < size_t(width) * size_t(height); ++i) {
        uint8_t v = available ? src[i % available] : 0;
        image.rgba[i * 4 + 0] = v;
        image.rgba[i * 4 + 1] = v;
        image.rgba[i * 4 + 2] = v;
        image.rgba[i * 4 + 3] = 255;
    }
    return finishDecodedTexture(image);
}

static uint32_t swizzlePs2Index(int x, int y, int logw) {
    uint32_t nx = uint32_t(x & 7) ^ (uint32_t(((y >> 1) ^ (y >> 2)) << 2));
    nx = (nx & 7) | (uint32_t((x >> 1) & ~7));
    uint32_t ny = uint32_t(y & 1) | uint32_t((y >> 1) & ~1);
    uint32_t n = uint32_t((y >> 1) & 1) | (uint32_t((x >> 3) & 1) << 1);
    return n | (nx << 2) | (ny << uint32_t(logw - 1 + 2));
}

static int log2Width(int width) {
    int logw = 0;
    int value = 1;
    while (value < width) {
        value <<= 1;
        ++logw;
    }
    return logw;
}

static std::vector<uint8_t> unswizzlePs2Indices(const std::vector<uint8_t>& indices, int width, int height) {
    // Match librw's PS2 PAL4/PAL8 rasterLock path. The swizzle permutation is
    // local to each four-row transfer slice. Treating the address as a global
    // texture index (and taking modulo texture size) repeats data from the top
    // of the image and is what produced the badly corrupted 4bpp previews.
    if (width <= 0 || height <= 0 || indices.size() < size_t(width) * size_t(height)) return {};
    std::vector<uint8_t> out(size_t(width) * size_t(height), 0u);
    const int logw = log2Width(width);
    const uint32_t mask = (logw + 2 >= 31) ? 0xFFFFFFFFu : ((1u << uint32_t(logw + 2)) - 1u);
    for (int y0 = 0; y0 < height; y0 += 4) {
        const int rows = std::min(4, height - y0);
        const size_t base = size_t(y0) * size_t(width);
        const size_t sliceCount = size_t(rows) * size_t(width);
        std::vector<uint8_t> slice(indices.begin() + base, indices.begin() + base + sliceCount);
        for (int i = 0; i < rows; ++i) {
            for (int x = 0; x < width; ++x) {
                const uint32_t source = swizzlePs2Index(x, y0 + i, logw) & mask;
                if (source < slice.size())
                    out[base + size_t(i) * size_t(width) + size_t(x)] = slice[source];
            }
        }
    }
    return out;
}

static std::vector<uint8_t> swizzlePs2Indices(const std::vector<uint8_t>& linear, int width, int height) {
    if (width <= 0 || height <= 0 || linear.size() < size_t(width) * size_t(height)) return {};
    std::vector<uint8_t> out(size_t(width) * size_t(height), 0u);
    const int logw = log2Width(width);
    const uint32_t mask = (logw + 2 >= 31) ? 0xFFFFFFFFu : ((1u << uint32_t(logw + 2)) - 1u);
    for (int y0 = 0; y0 < height; y0 += 4) {
        const int rows = std::min(4, height - y0);
        const size_t base = size_t(y0) * size_t(width);
        const size_t sliceCount = size_t(rows) * size_t(width);
        std::vector<uint8_t> slice(sliceCount, 0u);
        for (int i = 0; i < rows; ++i) {
            for (int x = 0; x < width; ++x) {
                const uint32_t target = swizzlePs2Index(x, y0 + i, logw) & mask;
                if (target < slice.size())
                    slice[target] = linear[base + size_t(i) * size_t(width) + size_t(x)];
            }
        }
        std::copy(slice.begin(), slice.end(), out.begin() + base);
    }
    return out;
}

static void convertClutPs2(std::vector<uint8_t>& indices) {
    static const uint8_t mapping[4] = {0x00, 0x10, 0x08, 0x18};
    for (uint8_t& value : indices) {
        value = uint8_t((value & uint8_t(~0x18)) | mapping[(value & 0x18) >> 3]);
    }
}

static std::vector<uint8_t> inverseConvertClutPs2(std::vector<uint8_t> indices) {
    for (uint8_t& value : indices) {
        uint8_t group = value & 0x18;
        uint8_t original = 0;
        if (group == 0x00) original = 0x00;
        else if (group == 0x10) original = 0x08;
        else if (group == 0x08) original = 0x10;
        else original = 0x18;
        value = uint8_t((value & uint8_t(~0x18)) | original);
    }
    return indices;
}

static std::vector<uint8_t> expandNibblesLoFirst(const uint8_t* bytes, size_t byteCount, size_t pixelCount) {
    std::vector<uint8_t> indices(pixelCount);
    for (size_t i = 0; i < pixelCount; ++i) {
        uint8_t b = bytes[i / 2];
        indices[i] = (i & 1) ? uint8_t(b >> 4) : uint8_t(b & 0x0F);
    }
    return indices;
}

static std::vector<uint8_t> packNibblesLoFirst(const std::vector<uint8_t>& indices) {
    std::vector<uint8_t> bytes((indices.size() + 1) / 2, 0);
    for (size_t i = 0; i < indices.size(); ++i) {
        if (i & 1) bytes[i / 2] |= uint8_t((indices[i] & 0x0F) << 4);
        else bytes[i / 2] |= uint8_t(indices[i] & 0x0F);
    }
    return bytes;
}

static void flipRgbaRowsInPlace(RgbaImage& image) {
    if (image.width <= 0 || image.height <= 1 || image.rgba.empty()) return;
    size_t rowBytes = size_t(image.width) * 4u;
    std::vector<uint8_t> temp(rowBytes);
    for (int y = 0; y < image.height / 2; ++y) {
        size_t top = size_t(y) * rowBytes;
        size_t bottom = size_t(image.height - 1 - y) * rowBytes;
        std::copy(image.rgba.begin() + top, image.rgba.begin() + top + rowBytes, temp.begin());
        std::copy(image.rgba.begin() + bottom, image.rgba.begin() + bottom + rowBytes, image.rgba.begin() + top);
        std::copy(temp.begin(), temp.end(), image.rgba.begin() + bottom);
        if (image.ps2Alpha.size() == size_t(image.width) * size_t(image.height)) {
            const size_t topAlpha = size_t(y) * size_t(image.width);
            const size_t bottomAlpha = size_t(image.height - 1 - y) * size_t(image.width);
            std::swap_ranges(image.ps2Alpha.begin() + topAlpha,
                image.ps2Alpha.begin() + topAlpha + size_t(image.width),
                image.ps2Alpha.begin() + bottomAlpha);
        }
    }
}

static RgbaImage flippedRgbaRowsCopy(const RgbaImage& image) {
    RgbaImage copy = image;
    flipRgbaRowsInPlace(copy);
    return copy;
}

static bool finishDecodedTexture(RgbaImage&) {
    // Default viewer/export orientation is the archive's decoded row order.
    // The old forced flip made many CHK/XTX textures appear upside down because
    // Storyland already displays DIBs as top-down images. The UI now has an
    // explicit texture-preview flip toggle instead of mutating decoded pixels.
    return true;
}

static std::vector<uint8_t> unswizzlePspBytes(const uint8_t* source, size_t sourceSize, int width, int height, int bytesPerPixelNumerator, int bytesPerPixelDenominator) {
    int minWidth = 16;
    if (bytesPerPixelNumerator == 4 && bytesPerPixelDenominator == 1) minWidth = 4;
    if (bytesPerPixelNumerator == 1 && bytesPerPixelDenominator == 2) minWidth = 32;
    int bufw = std::max(width, minWidth);
    int stride = (bufw * bytesPerPixelNumerator) / bytesPerPixelDenominator;
    int rowBytes = (width * bytesPerPixelNumerator) / bytesPerPixelDenominator;
    std::vector<uint8_t> temp(size_t(stride) * size_t(height), 0);
    int nbx = stride / 16;
    int nby = (height + 7) / 8;
    size_t sourcePos = 0;
    for (int yb = 0; yb < nby; ++yb) {
        int rowBase = yb * 8 * stride;
        for (int xb = 0; xb < nbx; ++xb) {
            int blockBase = rowBase + xb * 16;
            int destOffset = blockBase;
            for (int n = 0; n < 8; ++n) {
                if (sourcePos + 16 <= sourceSize && destOffset + 16 <= int(temp.size())) {
                    std::copy(source + sourcePos, source + sourcePos + 16, temp.begin() + destOffset);
                }
                sourcePos += 16;
                destOffset += stride;
            }
        }
    }
    std::vector<uint8_t> out(size_t(rowBytes) * size_t(height));
    for (int y = 0; y < height; ++y) {
        std::copy(temp.begin() + size_t(y) * size_t(stride), temp.begin() + size_t(y) * size_t(stride) + rowBytes, out.begin() + size_t(y) * size_t(rowBytes));
    }
    return out;
}

static std::vector<uint8_t> swizzlePspBytes(const uint8_t* linear, size_t linearSize, int width, int height, int bytesPerPixelNumerator, int bytesPerPixelDenominator) {
    int minWidth = 16;
    if (bytesPerPixelNumerator == 4 && bytesPerPixelDenominator == 1) minWidth = 4;
    if (bytesPerPixelNumerator == 1 && bytesPerPixelDenominator == 2) minWidth = 32;
    int bufw = std::max(width, minWidth);
    int stride = (bufw * bytesPerPixelNumerator) / bytesPerPixelDenominator;
    int rowBytes = (width * bytesPerPixelNumerator) / bytesPerPixelDenominator;
    std::vector<uint8_t> temp(size_t(stride) * size_t(height), 0);
    for (int y = 0; y < height; ++y) {
        std::copy(linear + size_t(y) * size_t(rowBytes), linear + size_t(y) * size_t(rowBytes) + rowBytes, temp.begin() + size_t(y) * size_t(stride));
    }
    std::vector<uint8_t> out(linearSize, 0);
    int nbx = stride / 16;
    int nby = (height + 7) / 8;
    size_t outPos = 0;
    for (int yb = 0; yb < nby; ++yb) {
        int rowBase = yb * 8 * stride;
        for (int xb = 0; xb < nbx; ++xb) {
            int blockBase = rowBase + xb * 16;
            int sourceOffset = blockBase;
            for (int n = 0; n < 8; ++n) {
                if (outPos + 16 <= out.size() && sourceOffset + 16 <= int(temp.size())) {
                    std::copy(temp.begin() + sourceOffset, temp.begin() + sourceOffset + 16, out.begin() + outPos);
                }
                outPos += 16;
                sourceOffset += stride;
            }
        }
    }
    return out;
}

static uint32_t bytesForTextureLevel(int width, int height, uint8_t bpp) {
    if (width <= 0 || height <= 0) return 0;

    uint64_t pixelCount = uint64_t(width) * uint64_t(height);
    uint64_t byteCount = 0;

    if (bpp == 4) byteCount = (pixelCount + 1u) / 2u;
    else if (bpp == 8) byteCount = pixelCount;
    else if (bpp == 16) byteCount = pixelCount * 2u;
    else if (bpp == 32) byteCount = pixelCount * 4u;

    if (byteCount > 0xFFFFFFFFu) return 0;
    return uint32_t(byteCount);
}

static uint32_t rasterPayloadBytesBeforePalette(const LeedsTextureEntry& entry) {
    int mipCount = int(entry.mipCount);
    if (mipCount <= 0) mipCount = 1;
    if (mipCount > 16) mipCount = 16;

    uint64_t total = 0;
    int width = entry.width;
    int height = entry.height;

    for (int level = 0; level < mipCount; ++level) {
        total += bytesForTextureLevel(width, height, entry.bpp);
        if (total > 0xFFFFFFFFu) return 0;
        width = std::max(1, width >> 1);
        height = std::max(1, height >> 1);
    }

    return uint32_t(total);
}

static bool paletteLooksUseful(const std::vector<uint8_t>& data, uint32_t paletteStart, uint32_t paletteBytes) {
    if (size_t(paletteStart) + paletteBytes > data.size()) return false;

    int nonZero = 0;
    int nonPad = 0;
    int varied = 0;
    uint32_t first = readU32(data, paletteStart);

    for (uint32_t offset = 0; offset + 4 <= paletteBytes; offset += 4) {
        uint32_t value = readU32(data, paletteStart + offset);
        if (value != 0) ++nonZero;
        if (value != 0xAAAAAAAAu && value != 0xCCCCCCCCu && value != 0x00000000u) ++nonPad;
        if (value != first) ++varied;
    }

    return nonZero > 0 && nonPad > 0 && varied > 0;
}

static bool findPaletteStartForEntry(const std::vector<uint8_t>& data, const LeedsTextureEntry& entry, int paletteEntries, uint32_t& paletteStartOut) {
    uint32_t paletteBytes = uint32_t(paletteEntries * 4);
    std::vector<uint32_t> paletteStartCandidates;

    // PSP xet stores the palette at the end of the raster block.  The bytes
    // immediately after the base level are usually mip data / padding, and they
    // look "varied" enough to fool the old usefulness test into treating them as
    // a palette.  PS2 archives more often use the immediate-palette layout, so
    // keep that order for PS2.
    if (isPspTextureKind(entry.kind) && entry.blockSize >= paletteBytes) {
        paletteStartCandidates.push_back(entry.rasterOffset + entry.blockSize - paletteBytes);
    }

    uint32_t payloadBytes = rasterPayloadBytesBeforePalette(entry);
    if (payloadBytes != 0) {
        paletteStartCandidates.push_back(entry.rasterOffset + payloadBytes);
    }

    if (!isPspTextureKind(entry.kind) && entry.blockSize >= paletteBytes) {
        paletteStartCandidates.push_back(entry.rasterOffset + entry.blockSize - paletteBytes);
    }

    std::vector<uint32_t> uniqueCandidates;
    for (uint32_t candidate : paletteStartCandidates) {
        if (std::find(uniqueCandidates.begin(), uniqueCandidates.end(), candidate) == uniqueCandidates.end()) {
            uniqueCandidates.push_back(candidate);
        }
    }

    for (uint32_t candidate : uniqueCandidates) {
        if (size_t(candidate) + paletteBytes <= data.size() && paletteLooksUseful(data, candidate, paletteBytes)) {
            paletteStartOut = candidate;
            return true;
        }
    }

    for (uint32_t candidate : uniqueCandidates) {
        if (size_t(candidate) + paletteBytes <= data.size()) {
            paletteStartOut = candidate;
            return true;
        }
    }

    return false;
}

static uint32_t paletteBytesForEntry(const LeedsTextureEntry& entry) {
    if (entry.bpp == 4) return 16u * 4u;
    if (entry.bpp == 8) return 256u * 4u;
    return 0;
}

static uint32_t rasterBaseBytesForDimensions(int width, int height, uint8_t bpp) {
    return bytesForTextureLevel(width, height, bpp);
}

static uint32_t rasterStoredBytesForEntry(const LeedsTextureEntry& entry) {
    uint32_t withMips = rasterPayloadBytesBeforePalette(entry);
    if (withMips != 0) return withMips;
    return rasterBaseBytesForDimensions(entry.width, entry.height, entry.bpp);
}

static void appendOffsetField(std::vector<uint32_t>& fields, uint32_t offset) {
    if (offset == 0) return;
    if (std::find(fields.begin(), fields.end(), offset) == fields.end()) fields.push_back(offset);
}

static uint32_t shiftedOffsetValue(uint32_t value, uint32_t oldEnd, int64_t delta) {
    if (value >= oldEnd) return uint32_t(int64_t(value) + delta);
    return value;
}

static uint32_t shiftedFieldOffset(uint32_t fieldOffset, uint32_t oldEnd, int64_t delta) {
    if (fieldOffset >= oldEnd) return uint32_t(int64_t(fieldOffset) + delta);
    return fieldOffset;
}

static std::vector<uint32_t> collectKnownOffsetFields(const std::vector<uint8_t>& data, const std::vector<LeedsTextureEntry>& entries) {
    std::vector<uint32_t> fields;

    appendOffsetField(fields, 0x0C);
    appendOffsetField(fields, 0x10);
    appendOffsetField(fields, 0x24);
    appendOffsetField(fields, 0x28);
    appendOffsetField(fields, 0x2C);

    for (const LeedsTextureEntry& entry : entries) {
        if (entry.containerBase + 0x10 <= data.size()) {
            appendOffsetField(fields, entry.containerBase + 0x00);
            appendOffsetField(fields, entry.containerBase + 0x04);
            appendOffsetField(fields, entry.containerBase + 0x08);
            appendOffsetField(fields, entry.containerBase + 0x0C);
        }
        if (entry.kind == TextureKind::Psp) {
            appendOffsetField(fields, entry.textureHeaderOffset + 0x04);
        } else if (entry.kind == TextureKind::Ps2) {
            const bool compact=readU32(data,entry.textureHeaderOffset)==entry.rasterOffset;
            appendOffsetField(fields, entry.textureHeaderOffset + (compact?0u:0x08u));
        }
    }

    uint32_t globalA = readU32(data, 0x0C);
    uint32_t globalB = readU32(data, 0x10);
    uint32_t globals = globalA != 0 ? globalA : globalB;
    uint32_t globalCount = readU32(data, 0x14);
    if (globals >= 0x30 && globals + globalCount * 4u <= data.size() && globalCount < 0x200000) {
        for (uint32_t i = 0; i < globalCount; ++i) {
            appendOffsetField(fields, globals + i * 4u);
            uint32_t pointerField = readU32(data, globals + i * 4u);
            if (pointerField + 4 <= data.size()) appendOffsetField(fields, pointerField);
        }
    }

    std::sort(fields.begin(), fields.end());
    fields.erase(std::unique(fields.begin(), fields.end()), fields.end());
    return fields;
}

static void applyKnownOffsetShift(std::vector<uint8_t>& data, const std::vector<uint32_t>& oldFields, uint32_t oldEnd, int64_t delta, uint32_t oldFileSize) {
    if (delta == 0) return;

    // 0x08 is the logical Leeds collection length, not the padded backing-file
    // length. Retail PS2 XTX files (and known-good modified plr.xtx files) keep
    // this at the end of the relocation table, while the physical file may
    // contain trailing alignment/sector padding. Replacing a raster used to
    // overwrite 0x08 with data.size(), accidentally folding that padding into
    // the logical archive. Preserve the old logical boundary and shift it only
    // when the edited raster lies before it.
    if (data.size() >= 0x0C) {
        const uint32_t oldLogicalSize = readU32(data, 0x08);
        uint32_t newLogicalSize = oldLogicalSize;
        if (oldLogicalSize >= oldEnd && oldLogicalSize <= oldFileSize) {
            const int64_t shifted = int64_t(oldLogicalSize) + delta;
            if (shifted >= 0 && shifted <= int64_t(data.size())) {
                newLogicalSize = uint32_t(shifted);
            }
        }
        writeU32(data, 0x08, newLogicalSize);
    }

    for (uint32_t oldFieldOffset : oldFields) {
        if (oldFieldOffset + 4 > oldFileSize) continue;
        uint32_t newFieldOffset = shiftedFieldOffset(oldFieldOffset, oldEnd, delta);
        if (newFieldOffset + 4 > data.size()) continue;

        uint32_t value = readU32(data, newFieldOffset);
        if (value >= oldEnd && value <= oldFileSize) {
            writeU32(data, newFieldOffset, shiftedOffsetValue(value, oldEnd, delta));
        }
    }
}

static bool writeTextureHeaderDimensions(std::vector<uint8_t>& data, const LeedsTextureEntry& entry, int width, int height, uint32_t rasterOffset, std::string& errorMessage) {
    if (!isPowerOfTwoInt(width) || !isPowerOfTwoInt(height)) {
        errorMessage = "The replacement image width and height must each be 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048 or 4096 pixels.";
        return false;
    }

    uint8_t widthPow2 = log2ExactInt(width);
    uint8_t heightPow2 = log2ExactInt(height);

    if (entry.kind == TextureKind::Psp) {
        if (entry.textureHeaderOffset + 16 > data.size()) {
            errorMessage = "PSP texture header points outside the file.";
            return false;
        }
        writeU32(data, entry.textureHeaderOffset + 4, rasterOffset);
        uint16_t swizzleWidth = uint16_t(std::max(16, (width * int(entry.bpp) + 7) / 8));
        data[entry.textureHeaderOffset + 8] = uint8_t(swizzleWidth & 0xFF);
        data[entry.textureHeaderOffset + 9] = uint8_t((swizzleWidth >> 8) & 0xFF);
        data[entry.textureHeaderOffset + 10] = widthPow2;
        data[entry.textureHeaderOffset + 11] = heightPow2;
        data[entry.textureHeaderOffset + 12] = entry.bpp;
        data[entry.textureHeaderOffset + 13] = uint8_t((entry.mipCount & 0xC0u) | 1u);
        const uint16_t format = entry.bpp == 4u ? 0x4500u : entry.bpp == 8u ? 0x2500u : entry.bpp == 16u ? 0x0100u : 0x0500u;
        data[entry.textureHeaderOffset + 14] = uint8_t(format);
        data[entry.textureHeaderOffset + 15] = uint8_t(format >> 8u);
        return true;
    }

    if (entry.kind == TextureKind::Ps2) {
        if (entry.textureHeaderOffset + 16 > data.size()) {
            errorMessage = "PS2 texture header points outside the file.";
            return false;
        }

        const bool compact=readU32(data,entry.textureHeaderOffset)==entry.rasterOffset;
        if(compact) {
            const uint32_t flags=uint32_t(widthPow2)|(uint32_t(heightPow2)<<6)|
                (uint32_t(entry.bpp)<<12)|(((entry.flags>>12)&3u)<<18)|
                (uint32_t(entry.mipCount?entry.mipCount:1)<<20)|(uint32_t(entry.swizzleMask)<<24);
            writeU32(data,entry.textureHeaderOffset,rasterOffset);
            writeU32(data,entry.textureHeaderOffset+4,flags);
            return true;
        }
        writeU32(data, entry.textureHeaderOffset + 8, rasterOffset);

        uint32_t reserved1 = readU32(data, entry.textureHeaderOffset + 4);
        const bool generic8 = entry.bpp == 8u && (reserved1 & 0xFFFF0000u) == 0x00250000u;
        const bool generic4 = entry.bpp == 4u && (reserved1 & 0xFFFF0000u) == 0x00450000u;
        // Zero is not a VCS player-texture convention. It was a Storyland bug.
        // Repair zero transfer words whenever dimensions are rewritten, and
        // refresh normal retail-style transfer words when width changes.
        if (reserved1 == 0u || generic8 || generic4) {
            reserved1 = defaultPs2Reserved1(width, entry.bpp);
            writeU32(data, entry.textureHeaderOffset + 4, reserved1);
        }

        const uint8_t unknownBits = uint8_t((entry.flags >> 12u) & 0x03u);
        const uint8_t mipCount = entry.mipCount == 0u ? 1u : entry.mipCount;
        const uint32_t flags = packPs2RuntimeFlags(
            widthPow2,
            heightPow2,
            entry.bpp,
            mipCount,
            entry.swizzleMask,
            unknownBits);
        writeU32(data, entry.textureHeaderOffset + 12, flags);
        return true;
    }

    errorMessage = "Storyland does not recognize this texture format.";
    return false;
}

static std::vector<uint8_t> readPalette(const std::vector<uint8_t>& data, const LeedsTextureEntry& entry, int paletteEntries, bool ps2Alpha) {
    std::vector<uint8_t> palette(size_t(paletteEntries) * 4, 0);
    uint32_t paletteBytes = uint32_t(paletteEntries * 4);

    std::vector<uint32_t> paletteStartCandidates;

    // Platform-specific palette order:
    //
    // PS2 xet/chk usually stores the palette immediately after the raster/base
    // payload.  That fixed the older PS2 EMPHUD/ty_loan-style failures.
    //
    // PSP xet is different in the regression corpus: the palette sits at the
    // end of the raster block, after mip bytes / padding.  The immediate
    // post-base bytes are valid-looking mip data, so the old "first useful
    // palette" fallback picked mip pixels as colours and made PSP textures look
    // scrambled/garbage.
    if (isPspTextureKind(entry.kind) && entry.blockSize >= paletteBytes) {
        paletteStartCandidates.push_back(entry.rasterOffset + entry.blockSize - paletteBytes);
    }

    uint32_t payloadBytes = rasterPayloadBytesBeforePalette(entry);
    if (payloadBytes != 0) {
        paletteStartCandidates.push_back(entry.rasterOffset + payloadBytes);
    }

    if (!isPspTextureKind(entry.kind) && entry.blockSize >= paletteBytes) {
        paletteStartCandidates.push_back(entry.rasterOffset + entry.blockSize - paletteBytes);
    }

    std::vector<uint32_t> uniqueCandidates;
    for (uint32_t candidate : paletteStartCandidates) {
        if (std::find(uniqueCandidates.begin(), uniqueCandidates.end(), candidate) == uniqueCandidates.end()) {
            uniqueCandidates.push_back(candidate);
        }
    }

    uint32_t paletteStart = 0;
    bool havePalette = false;
    for (uint32_t candidate : uniqueCandidates) {
        if (size_t(candidate) + paletteBytes <= data.size() && paletteLooksUseful(data, candidate, paletteBytes)) {
            paletteStart = candidate;
            havePalette = true;
            break;
        }
    }

    if (!havePalette) {
        for (uint32_t candidate : uniqueCandidates) {
            if (size_t(candidate) + paletteBytes <= data.size()) {
                paletteStart = candidate;
                havePalette = true;
                break;
            }
        }
    }

    if (!havePalette) return palette;

    for (int i = 0; i < paletteEntries; ++i) {
        uint8_t r = data[paletteStart + i * 4 + 0];
        uint8_t g = data[paletteStart + i * 4 + 1];
        uint8_t b = data[paletteStart + i * 4 + 2];
        uint8_t a = data[paletteStart + i * 4 + 3];
        if (ps2Alpha) a = uint8_t(std::min(255, int(a) * 255 / 128));
        palette[size_t(i) * 4 + 0] = r;
        palette[size_t(i) * 4 + 1] = g;
        palette[size_t(i) * 4 + 2] = b;
        palette[size_t(i) * 4 + 3] = a;
    }
    return palette;
}

static int nearestPaletteIndex(const std::vector<uint8_t>& palette, int paletteEntries, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    int bestIndex = 0;
    int bestScore = (std::numeric_limits<int>::max)();
    for (int i = 0; i < paletteEntries; ++i) {
        int dr = int(r) - int(palette[size_t(i) * 4 + 0]);
        int dg = int(g) - int(palette[size_t(i) * 4 + 1]);
        int db = int(b) - int(palette[size_t(i) * 4 + 2]);
        int da = int(a) - int(palette[size_t(i) * 4 + 3]);
        int score = dr * dr + dg * dg + db * db + (da * da) / 2;
        if (score < bestScore) {
            bestScore = score;
            bestIndex = i;
        }
    }
    return bestIndex;
}

struct PaletteSourceColor {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;
    uint32_t count = 0;
};

struct PaletteBucket {
    std::vector<size_t> indices;
};

static int paletteSourceChannel(const PaletteSourceColor& color, int channel) {
    if (channel == 0) return color.r;
    if (channel == 1) return color.g;
    if (channel == 2) return color.b;
    return color.a;
}

static uint64_t paletteBucketWeight(const std::vector<PaletteSourceColor>& colors, const PaletteBucket& bucket) {
    uint64_t weight = 0;
    for (size_t index : bucket.indices) weight += colors[index].count;
    return weight;
}

static int paletteBucketRange(const std::vector<PaletteSourceColor>& colors, const PaletteBucket& bucket, int channel) {
    if (bucket.indices.empty()) return 0;
    int lo = 255;
    int hi = 0;
    for (size_t index : bucket.indices) {
        int value = paletteSourceChannel(colors[index], channel);
        lo = std::min(lo, value);
        hi = std::max(hi, value);
    }
    return hi - lo;
}

static std::vector<uint8_t> buildPaletteFromReplacementImage(const RgbaImage& image, int paletteEntries, bool ps2Alpha) {
    std::map<uint32_t, uint32_t> histogram;

    size_t pixelCount = size_t(image.width) * size_t(image.height);
    for (size_t i = 0; i < pixelCount; ++i) {
        uint8_t r = image.rgba[i * 4 + 0];
        uint8_t g = image.rgba[i * 4 + 1];
        uint8_t b = image.rgba[i * 4 + 2];
        uint8_t a = image.rgba[i * 4 + 3];

        if (a < 8) {
            r = 0;
            g = 0;
            b = 0;
            a = 0;
        }

        uint32_t key =
            uint32_t(r) |
            (uint32_t(g) << 8) |
            (uint32_t(b) << 16) |
            (uint32_t(a) << 24);
        histogram[key]++;
    }

    std::vector<PaletteSourceColor> colors;
    colors.reserve(histogram.size());
    for (const auto& item : histogram) {
        PaletteSourceColor color;
        color.r = uint8_t(item.first & 0xFF);
        color.g = uint8_t((item.first >> 8) & 0xFF);
        color.b = uint8_t((item.first >> 16) & 0xFF);
        color.a = uint8_t((item.first >> 24) & 0xFF);
        color.count = item.second;
        colors.push_back(color);
    }

    std::vector<PaletteSourceColor> paletteColors;

    if (colors.size() <= size_t(paletteEntries)) {
        paletteColors = colors;
        std::sort(paletteColors.begin(), paletteColors.end(), [](const PaletteSourceColor& lhs, const PaletteSourceColor& rhs) {
            if ((lhs.a < 8) != (rhs.a < 8)) return lhs.a < 8;
            if (lhs.count != rhs.count) return lhs.count > rhs.count;
            if (lhs.r != rhs.r) return lhs.r < rhs.r;
            if (lhs.g != rhs.g) return lhs.g < rhs.g;
            return lhs.b < rhs.b;
        });
    } else {
        std::vector<PaletteBucket> buckets;
        PaletteBucket initial;
        initial.indices.reserve(colors.size());
        for (size_t i = 0; i < colors.size(); ++i) initial.indices.push_back(i);
        buckets.push_back(std::move(initial));

        while (buckets.size() < size_t(paletteEntries)) {
            size_t bestBucket = SIZE_MAX;
            int bestChannel = 0;
            uint64_t bestScore = 0;

            for (size_t i = 0; i < buckets.size(); ++i) {
                if (buckets[i].indices.size() <= 1) continue;

                int ranges[4] = {
                    paletteBucketRange(colors, buckets[i], 0),
                    paletteBucketRange(colors, buckets[i], 1),
                    paletteBucketRange(colors, buckets[i], 2),
                    paletteBucketRange(colors, buckets[i], 3)
                };

                int channel = 0;
                if (ranges[1] > ranges[channel]) channel = 1;
                if (ranges[2] > ranges[channel]) channel = 2;
                if (ranges[3] > ranges[channel]) channel = 3;

                uint64_t score = uint64_t(ranges[channel]) * std::max<uint64_t>(1, paletteBucketWeight(colors, buckets[i]));
                if (score > bestScore) {
                    bestScore = score;
                    bestBucket = i;
                    bestChannel = channel;
                }
            }

            if (bestBucket == SIZE_MAX) break;

            PaletteBucket bucket = std::move(buckets[bestBucket]);
            std::sort(bucket.indices.begin(), bucket.indices.end(), [&](size_t lhs, size_t rhs) {
                return paletteSourceChannel(colors[lhs], bestChannel) < paletteSourceChannel(colors[rhs], bestChannel);
            });

            uint64_t totalWeight = paletteBucketWeight(colors, bucket);
            uint64_t halfWeight = totalWeight / 2;
            uint64_t running = 0;
            size_t split = 1;

            for (size_t i = 0; i < bucket.indices.size(); ++i) {
                running += colors[bucket.indices[i]].count;
                if (running >= halfWeight) {
                    split = std::max<size_t>(1, i + 1);
                    break;
                }
            }

            if (split >= bucket.indices.size()) split = bucket.indices.size() / 2;
            if (split == 0 || split >= bucket.indices.size()) break;

            PaletteBucket left;
            PaletteBucket right;
            left.indices.assign(bucket.indices.begin(), bucket.indices.begin() + split);
            right.indices.assign(bucket.indices.begin() + split, bucket.indices.end());
            buckets[bestBucket] = std::move(left);
            buckets.push_back(std::move(right));
        }

        for (const PaletteBucket& bucket : buckets) {
            if (bucket.indices.empty()) continue;

            uint64_t total = 0;
            uint64_t r = 0;
            uint64_t g = 0;
            uint64_t b = 0;
            uint64_t a = 0;

            for (size_t index : bucket.indices) {
                const PaletteSourceColor& color = colors[index];
                total += color.count;
                r += uint64_t(color.r) * color.count;
                g += uint64_t(color.g) * color.count;
                b += uint64_t(color.b) * color.count;
                a += uint64_t(color.a) * color.count;
            }

            if (total == 0) total = 1;

            PaletteSourceColor averaged;
            averaged.r = uint8_t(r / total);
            averaged.g = uint8_t(g / total);
            averaged.b = uint8_t(b / total);
            averaged.a = uint8_t(a / total);
            averaged.count = uint32_t(std::min<uint64_t>(total, 0xFFFFFFFFu));
            paletteColors.push_back(averaged);
        }

        std::sort(paletteColors.begin(), paletteColors.end(), [](const PaletteSourceColor& lhs, const PaletteSourceColor& rhs) {
            if ((lhs.a < 8) != (rhs.a < 8)) return lhs.a < 8;
            return lhs.count > rhs.count;
        });
    }

    std::vector<uint8_t> palette(size_t(paletteEntries) * 4, 0);
    for (int i = 0; i < paletteEntries && i < int(paletteColors.size()); ++i) {
        const PaletteSourceColor& color = paletteColors[size_t(i)];
        palette[size_t(i) * 4 + 0] = color.r;
        palette[size_t(i) * 4 + 1] = color.g;
        palette[size_t(i) * 4 + 2] = color.b;
        palette[size_t(i) * 4 + 3] = color.a;
    }

    if (ps2Alpha) {
        for (int i = 0; i < paletteEntries; ++i) {
            palette[size_t(i) * 4 + 3] = uint8_t(std::min(128, int(palette[size_t(i) * 4 + 3]) * 128 / 255));
        }
    }

    return palette;
}


static bool isLcsBetaRwTxdBytes(const std::vector<uint8_t>& data) {
    return data.size() >= 28u &&
           readU32(data, 0u) == 0x16u &&
           readU32(data, 8u) == 0x1003FFFFu &&
           uint64_t(readU32(data, 4u)) + 12ull <= data.size();
}

static void appendU32Le(std::vector<uint8_t>& out, uint32_t value) {
    const size_t base = out.size();
    out.resize(base + 4u);
    writeU32(out, base, value);
}

static void writeU16Le(std::vector<uint8_t>& out, size_t offset, uint16_t value) {
    if (offset > out.size() || out.size() - offset < 2u) return;
    out[offset + 0u] = uint8_t(value & 0xFFu);
    out[offset + 1u] = uint8_t((value >> 8u) & 0xFFu);
}

static void appendRwChunk(
    std::vector<uint8_t>& out,
    uint32_t type,
    uint32_t version,
    const std::vector<uint8_t>& payload
) {
    appendU32Le(out, type);
    appendU32Le(out, uint32_t(payload.size()));
    appendU32Le(out, version);
    out.insert(out.end(), payload.begin(), payload.end());
}

static bool buildLcsBetaRwNativeTextureChunk(
    const std::string& name,
    const RgbaImage& sourceImage,
    uint8_t bpp,
    std::vector<uint8_t>& nativeChunk,
    std::string& errorMessage
) {
    nativeChunk.clear();
    if (bpp != 4u && bpp != 8u) {
        errorMessage = "LCS beta TXD editing supports PSP textures with 16 or 256 palette colors.";
        return false;
    }
    if (name.empty() || name.size() > 31u || !isPrintableName(name)) {
        errorMessage = "LCS beta TXD texture names must contain 1 to 31 standard English letters, numbers, punctuation or spaces.";
        return false;
    }

    RgbaImage image;
    std::string resizeNote;
    if (!normalizePs2TextureImage(sourceImage, image, resizeNote)) {
        errorMessage = resizeNote;
        return false;
    }

    const int paletteEntries = bpp == 4u ? 16 : 256;
    std::vector<uint8_t> palette =
        buildPaletteFromReplacementImage(image, paletteEntries, false);
    if (palette.size() != size_t(paletteEntries) * 4u) {
        errorMessage = "Could not build the PSP TXD palette.";
        return false;
    }

    const size_t pixelCount = size_t(image.width) * size_t(image.height);
    std::vector<uint8_t> indices(pixelCount, 0u);
    for (size_t i = 0u; i < pixelCount; ++i) {
        indices[i] = uint8_t(nearestPaletteIndex(
            palette,
            paletteEntries,
            image.rgba[i * 4u + 0u],
            image.rgba[i * 4u + 1u],
            image.rgba[i * 4u + 2u],
            image.rgba[i * 4u + 3u]));
    }

    std::vector<uint8_t> linearRaster =
        bpp == 4u ? packNibblesLoFirst(indices) : indices;

    std::vector<uint8_t> swizzledRaster = swizzlePspBytes(
        linearRaster.data(),
        linearRaster.size(),
        image.width,
        image.height,
        1,
        bpp == 4u ? 2 : 1);

    if (swizzledRaster.size() != linearRaster.size()) {
        errorMessage = "Could not arrange the texture pixels in the format the PSP requires.";
        return false;
    }

    std::vector<uint8_t> rasterBlock = std::move(swizzledRaster);
    rasterBlock.insert(rasterBlock.end(), palette.begin(), palette.end());
    if (rasterBlock.size() > 0xFFFFFFFFu) {
        errorMessage = "The PSP TXD pixel data is too large.";
        return false;
    }

    // May-2005 LCS beta native-texture Struct. This matches the supplied
    // 0x1003FFFF beta TXDs: platform=8, filter/addressing=0x1102,
    // raster format=0x600, width/height packed at +0x50 and native raster
    // byte count at +0x58.
    std::vector<uint8_t> nativeStructPayload(0x5Cu, 0u);
    writeU32(nativeStructPayload, 0x00u, 8u);
    writeU32(nativeStructPayload, 0x04u, 0x00001102u);
    std::copy(
        name.begin(),
        name.end(),
        nativeStructPayload.begin() + 0x08u);
    writeU32(nativeStructPayload, 0x48u, 0x00000600u);
    writeU32(
        nativeStructPayload,
        0x50u,
        uint32_t(uint16_t(image.width)) |
        (uint32_t(uint16_t(image.height)) << 16u));
    writeU32(
        nativeStructPayload,
        0x54u,
        0x00040000u | 0x00000100u | uint32_t(bpp));
    writeU32(
        nativeStructPayload,
        0x58u,
        uint32_t(rasterBlock.size()));
    nativeStructPayload.insert(
        nativeStructPayload.end(),
        rasterBlock.begin(),
        rasterBlock.end());

    std::vector<uint8_t> nativePayload;
    appendRwChunk(
        nativePayload,
        0x01u,
        0x1003FFFFu,
        nativeStructPayload);
    appendRwChunk(
        nativePayload,
        0x03u,
        0x1003FFFFu,
        {});

    appendRwChunk(
        nativeChunk,
        0x15u,
        0x1003FFFFu,
        nativePayload);

    errorMessage.clear();
    return true;
}

struct StorylandRwTopLevelChunk {
    uint32_t type = 0u;
    size_t offset = 0u;
    size_t totalSize = 0u;
};

static bool collectLcsBetaTxdTopLevelChunks(
    const std::vector<uint8_t>& data,
    std::vector<StorylandRwTopLevelChunk>& chunks,
    std::string& errorMessage
) {
    chunks.clear();
    if (!isLcsBetaRwTxdBytes(data)) {
        errorMessage = "Texture archive is not a supported LCS beta RenderWare TXD.";
        return false;
    }

    const size_t rootEnd = 12u + size_t(readU32(data, 4u));
    size_t cursor = 12u;
    while (cursor < rootEnd) {
        if (rootEnd - cursor < 12u) {
            errorMessage = "The LCS beta TXD archive has an incomplete section header.";
            return false;
        }

        const uint32_t type = readU32(data, cursor + 0u);
        const uint32_t payloadSize = readU32(data, cursor + 4u);
        const uint32_t version = readU32(data, cursor + 8u);
        const uint64_t totalSize64 = 12ull + uint64_t(payloadSize);
        if (version != 0x1003FFFFu ||
            totalSize64 > uint64_t(rootEnd - cursor)) {
            errorMessage = "The LCS beta TXD archive contains an invalid section.";
            return false;
        }

        chunks.push_back({
            type,
            cursor,
            size_t(totalSize64)
        });
        cursor += size_t(totalSize64);
    }

    if (cursor != rootEnd || chunks.empty() || chunks.front().type != 0x01u) {
        errorMessage = "The LCS beta TXD archive sections are arranged incorrectly.";
        return false;
    }
    return true;
}

static bool rebuildLcsBetaTxdFromNativeChunks(
    const std::vector<uint8_t>& original,
    const std::vector<std::vector<uint8_t>>& nativeChunks,
    std::vector<uint8_t>& rebuilt,
    std::string& errorMessage
) {
    if (nativeChunks.size() > 0xFFFFu) {
        errorMessage = "LCS beta TXD texture count exceeds 65535.";
        return false;
    }

    std::vector<StorylandRwTopLevelChunk> top;
    if (!collectLcsBetaTxdTopLevelChunks(original, top, errorMessage)) {
        return false;
    }

    const StorylandRwTopLevelChunk& dictionaryStruct = top.front();
    if (dictionaryStruct.totalSize < 16u ||
        readU32(original, dictionaryStruct.offset + 0u) != 0x01u) {
        errorMessage = "The LCS beta TXD archive header is missing.";
        return false;
    }

    std::vector<uint8_t> dictionaryBytes(
        original.begin() + dictionaryStruct.offset,
        original.begin() + dictionaryStruct.offset + dictionaryStruct.totalSize);
    if (dictionaryBytes.size() < 16u) {
        errorMessage = "The LCS beta TXD archive header is incomplete.";
        return false;
    }
    writeU16Le(dictionaryBytes, 12u, uint16_t(nativeChunks.size()));

    std::vector<uint8_t> rootPayload;
    rootPayload.insert(
        rootPayload.end(),
        dictionaryBytes.begin(),
        dictionaryBytes.end());

    for (const std::vector<uint8_t>& native : nativeChunks) {
        if (native.size() < 12u ||
            readU32(native, 0u) != 0x15u ||
            readU32(native, 8u) != 0x1003FFFFu ||
            uint64_t(readU32(native, 4u)) + 12ull != native.size()) {
            errorMessage = "An invalid LCS beta texture could not be saved.";
            return false;
        }
        rootPayload.insert(rootPayload.end(), native.begin(), native.end());
    }

    // Preserve non-native top-level chunks (normally the root Extension)
    // byte-for-byte and in their original order.
    for (size_t i = 1u; i < top.size(); ++i) {
        if (top[i].type == 0x15u) continue;
        rootPayload.insert(
            rootPayload.end(),
            original.begin() + top[i].offset,
            original.begin() + top[i].offset + top[i].totalSize);
    }

    rebuilt.clear();
    appendRwChunk(
        rebuilt,
        0x16u,
        0x1003FFFFu,
        rootPayload);

    LeedsTextureArchive trial;
    std::string trialError;
    if (!trial.loadFromMemory(
            rebuilt,
            LeedsPlatform::Auto,
            trialError,
            L"storyland-authored.txd")) {
        errorMessage = "Storyland could not read back the rebuilt LCS beta TXD: " + trialError;
        rebuilt.clear();
        return false;
    }
    if (trial.textures().size() != nativeChunks.size()) {
        errorMessage = "The rebuilt LCS beta TXD contains a different number of textures.";
        rebuilt.clear();
        return false;
    }

    errorMessage.clear();
    return true;
}

static bool collectLcsBetaTxdNativeChunks(
    const std::vector<uint8_t>& data,
    std::vector<std::vector<uint8_t>>& nativeChunks,
    std::string& errorMessage
) {
    nativeChunks.clear();
    std::vector<StorylandRwTopLevelChunk> top;
    if (!collectLcsBetaTxdTopLevelChunks(data, top, errorMessage)) {
        return false;
    }
    for (const StorylandRwTopLevelChunk& child : top) {
        if (child.type != 0x15u) continue;
        nativeChunks.emplace_back(
            data.begin() + child.offset,
            data.begin() + child.offset + child.totalSize);
    }
    return true;
}

static bool patchLcsBetaNativeChunkName(
    std::vector<uint8_t>& nativeChunk,
    const std::string& name,
    std::string& errorMessage
) {
    if (name.empty() || name.size() > 31u || !isPrintableName(name)) {
        errorMessage = "LCS beta TXD texture names must contain 1 to 31 standard English letters, numbers, punctuation or spaces.";
        return false;
    }
    if (nativeChunk.size() < 44u ||
        readU32(nativeChunk, 0u) != 0x15u ||
        readU32(nativeChunk, 12u) != 0x01u) {
        errorMessage = "The LCS beta texture header is arranged incorrectly.";
        return false;
    }

    // Native +0x0C child Struct header, then Struct payload +0x08 name[32].
    const size_t nameOffset = 12u + 12u + 8u;
    if (nameOffset + 32u > nativeChunk.size()) {
        errorMessage = "The LCS beta texture name is incomplete.";
        return false;
    }
    std::fill(
        nativeChunk.begin() + nameOffset,
        nativeChunk.begin() + nameOffset + 32u,
        0u);
    std::copy(
        name.begin(),
        name.end(),
        nativeChunk.begin() + nameOffset);
    return true;
}

static std::vector<uint8_t> paletteForReplacementMatching(const std::vector<uint8_t>& rawPalette, bool ps2Alpha) {
    std::vector<uint8_t> palette = rawPalette;
    if (ps2Alpha) {
        for (size_t i = 0; i + 3 < palette.size(); i += 4) {
            palette[i + 3] = uint8_t(std::min(255, int(palette[i + 3]) * 255 / 128));
        }
    }
    return palette;
}

bool leedsEncodeCanonicalPs2TextureBlock(
    const RgbaImage& image,
    uint8_t bpp,
    bool swizzled,
    std::vector<uint8_t>& rasterOut,
    std::vector<uint8_t>& paletteOut,
    std::string& errorMessage
) {
    rasterOut.clear();
    paletteOut.clear();

    if (bpp != 4u && bpp != 8u) {
        errorMessage = "Replacing PS2 Stories textures requires 16 or 256 palette colors.";
        return false;
    }
    if (!isPowerOfTwoInt(image.width) || !isPowerOfTwoInt(image.height) ||
        image.width < 4 || image.height < 4 || image.width > 4096 || image.height > 4096) {
        errorMessage = "The replacement texture width and height must each be 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048 or 4096 pixels.";
        return false;
    }
    const size_t pixelCount = size_t(image.width) * size_t(image.height);
    if (image.rgba.size() != pixelCount * 4u) {
        errorMessage = "The replacement texture has invalid pixel data.";
        return false;
    }

    const int paletteEntries = bpp == 4u ? 16 : 256;
    paletteOut = buildPaletteFromReplacementImage(image, paletteEntries, true);
    if (paletteOut.size() != size_t(paletteEntries) * 4u) {
        errorMessage = "The PS2 texture was converted with the wrong number of palette colors.";
        rasterOut.clear();
        paletteOut.clear();
        return false;
    }

    const std::vector<uint8_t> matchingPalette = paletteForReplacementMatching(paletteOut, true);
    std::vector<uint8_t> indices(pixelCount, 0u);
    for (size_t i = 0; i < pixelCount; ++i) {
        indices[i] = uint8_t(nearestPaletteIndex(
            matchingPalette,
            paletteEntries,
            image.rgba[i * 4u + 0u],
            image.rgba[i * 4u + 1u],
            image.rgba[i * 4u + 2u],
            image.rgba[i * 4u + 3u]));
    }

    if (bpp == 8u) {
        indices = inverseConvertClutPs2(std::move(indices));
        if (swizzled) indices = swizzlePs2Indices(indices, image.width, image.height);
        rasterOut = std::move(indices);
    } else {
        if (swizzled) indices = swizzlePs2Indices(indices, image.width, image.height);
        rasterOut = packNibblesLoFirst(indices);
    }

    const size_t expectedRaster = bpp == 4u ? (pixelCount + 1u) / 2u : pixelCount;
    if (rasterOut.size() != expectedRaster) {
        errorMessage = "The converted PS2 texture has the wrong amount of pixel data.";
        rasterOut.clear();
        paletteOut.clear();
        return false;
    }

    errorMessage.clear();
    return true;
}

const std::vector<LeedsTextureEntry>& LeedsTextureArchive::textures() const {
    return entries;
}

const std::vector<uint8_t>& LeedsTextureArchive::rawBytes() const {
    return dataBytes;
}

const std::wstring& LeedsTextureArchive::sourcePath() const {
    return path;
}

bool LeedsTextureArchive::loadFromFile(const std::wstring& filePath, LeedsPlatform platform, std::string& errorMessage) {
    dataBytes.clear();
    entries.clear();
    path.clear();

#ifdef _WIN32
    FILE* file = nullptr;
    if (_wfopen_s(&file, filePath.c_str(), L"rb") != 0 || file == nullptr) {
        errorMessage = "Could not open input file.";
        return false;
    }

    if (_fseeki64(file, 0, SEEK_END) != 0) {
        fclose(file);
        errorMessage = "Could not move to the required position in the input file.";
        return false;
    }

    __int64 fileSize = _ftelli64(file);
    if (fileSize < 0) {
        fclose(file);
        errorMessage = "Could not determine input file size.";
        return false;
    }

    if (uint64_t(fileSize) > LeedsMaxTextureFileBytes ||
        uint64_t(fileSize) > uint64_t((std::numeric_limits<size_t>::max)())) {
        fclose(file);
        errorMessage = "Texture file is too large to load safely.";
        return false;
    }

    if (_fseeki64(file, 0, SEEK_SET) != 0) {
        fclose(file);
        errorMessage = "Could not return to the start of the input file.";
        return false;
    }

    dataBytes.resize(size_t(fileSize));
    if (!dataBytes.empty()) {
        size_t readCount = fread(dataBytes.data(), 1, dataBytes.size(), file);
        if (readCount != dataBytes.size()) {
            fclose(file);
            errorMessage = "Could not read complete input file.";
            dataBytes.clear();
            return false;
        }
    }
    fclose(file);
#else
    std::ifstream file(std::filesystem::path(filePath), std::ios::binary);
    if (!file) {
        errorMessage = "Could not open input file.";
        return false;
    }
    file.seekg(0, std::ios::end);
    const std::streamoff fileSize = file.tellg();
    if (fileSize < 0 || uint64_t(fileSize) > LeedsMaxTextureFileBytes ||
        uint64_t(fileSize) > uint64_t((std::numeric_limits<size_t>::max)()) ||
        uint64_t(fileSize) > uint64_t((std::numeric_limits<std::streamsize>::max)())) {
        errorMessage = "Texture file is too large or its size could not be determined safely.";
        return false;
    }
    file.seekg(0, std::ios::beg);
    dataBytes.assign(size_t(fileSize), uint8_t(0));
    if (!dataBytes.empty()) {
        file.read(reinterpret_cast<char*>(dataBytes.data()), std::streamsize(fileSize));
        if (!file) {
            dataBytes.clear();
            errorMessage = "Could not read complete input file.";
            return false;
        }
    }
#endif

    path = filePath;
    loadedPlatform = platform;
    if (!storylandUnpackManhunt(dataBytes, manhuntCompressed, errorMessage)) return false;
    return parse(platform, errorMessage);
}

bool LeedsTextureArchive::loadFromMemory(const std::vector<uint8_t>& bytes, LeedsPlatform platform, std::string& errorMessage, const std::wstring& virtualPath) {
    dataBytes.clear();
    entries.clear();
    path.clear();

    if (uint64_t(bytes.size()) > LeedsMaxTextureFileBytes) {
        errorMessage = "Texture data is too large to load safely.";
        return false;
    }

    dataBytes = bytes;
    path = virtualPath;
    loadedPlatform = platform;
    if (!storylandUnpackManhunt(dataBytes, manhuntCompressed, errorMessage)) return false;
    return parse(platform, errorMessage);
}

bool LeedsTextureArchive::isManhuntPc() const {
    return dataBytes.size() >= 4 && std::memcmp(dataBytes.data(), "TCDT", 4) == 0 &&
           !entries.empty() && entries.front().kind == TextureKind::Dds;
}

static bool isPs2StoriesXetRuntimeMarker(uint32_t value) {
    // 0xCC06 is the marker present in the retail empty VCS XTX supplied with
    // the game. 0x8606 is retained for older/LCS-compatible archives that
    // Storyland already accepted.
    return value == 0x0000CC06u || value == 0x00008606u;
}

static bool ps2StoriesXetLogicalEnd(const std::vector<uint8_t>& bytes, uint32_t& logicalEnd) {
    logicalEnd = 0u;
    if (bytes.size() < 0x4Cu ||
        bytes[0] != 'x' || bytes[1] != 'e' || bytes[2] != 't' ||
        !isPs2StoriesXetRuntimeMarker(readU32(bytes, 0x20u))) {
        return false;
    }

    const uint32_t relocationOffset = readU32(bytes, 0x0Cu);
    const uint32_t relocationCount = readU32(bytes, 0x14u);
    const uint64_t end64 = uint64_t(relocationOffset) + uint64_t(relocationCount) * 4ull;
    if (relocationOffset < 0x44u || end64 > uint64_t(bytes.size()) || end64 > uint64_t(UINT32_MAX)) {
        return false;
    }
    logicalEnd = uint32_t(end64);
    return true;
}

static void padPs2StoriesXetToSectorBoundary(std::vector<uint8_t>& bytes) {
    uint32_t logicalEnd = 0u;
    if (!ps2StoriesXetLogicalEnd(bytes, logicalEnd)) return;

    // Retail PS2 Stories XTX keeps the logical Leeds collection size at the
    // end of the relocation table, but the standalone file itself is padded
    // to a full 2048-byte CD/DVD sector.  Example retail plr.xtx:
    //   logical end = 0xB338, physical EOF = 0xB800.
    writeU32(bytes, 0x08u, logicalEnd);

    if (bytes.size() < logicalEnd) bytes.resize(logicalEnd, 0u);
    if (bytes.size() > logicalEnd) bytes.resize(logicalEnd);

    constexpr size_t kPs2SectorSize = 2048u;
    const size_t paddedSize =
        (size_t(logicalEnd) + (kPs2SectorSize - 1u)) & ~(kPs2SectorSize - 1u);
    bytes.resize(paddedSize, 0u);
}

bool LeedsTextureArchive::saveToFile(const std::wstring& filePath, std::string& errorMessage) const {
    if (filePath.empty()) { errorMessage = "Output path is empty."; return false; }
    if (manhuntCompressed) {
        std::vector<uint8_t> packed;
        if (!storylandPackManhunt(dataBytes, packed, errorMessage)) return false;
        return storylandWriteFilesTransaction({{std::filesystem::path(filePath), &packed}}, errorMessage);
    }

    // A parseable PS2 Stories XTX is not necessarily a runtime-safe XTX.
    // Old Storyland builds emitted several editor/legacy serializations:
    //   * no 0x50 retail runtime preface
    //   * editor/high-bit texture flags
    //   * stale/zero transfer-layout words
    //   * non-canonical object/relocation layout
    //
    // Export and Export As therefore serialize from the parsed semantic archive,
    // never by copying the original container bytes. Raster/palette payloads are
    // preserved byte-for-byte; only the Leeds runtime container is rebuilt.
    const bool ps2Stories =
        dataBytes.size() >= 0x24u &&
        dataBytes[0] == 'x' && dataBytes[1] == 'e' && dataBytes[2] == 't' &&
        isPs2StoriesXetRuntimeMarker(readU32(dataBytes, 0x20u)) &&
        (entries.empty() || std::all_of(
            entries.begin(), entries.end(),
            [](const LeedsTextureEntry& e) { return e.kind == TextureKind::Ps2; }));

    if (ps2Stories && !entries.empty()) {
        // If the archive already has the retail runtime skeleton, preserve that
        // exact in-memory container. This is why editing a retail XTX and using
        // Export has historically been the most reliable path: the good skeleton
        // survives and only the requested material data changes.
        std::string validationReport;
        std::string validationError;
        if (validateStructure(validationReport, validationError)) {
            return storylandWriteFilesTransaction(
                {{std::filesystem::path(filePath), &dataBytes}}, errorMessage);
        }

        // Legacy/bad XTX: rebuild exactly one canonical retail runtime skeleton
        // while preserving the raw raster/palette blocks.
        LeedsTextureArchive canonical = *this;
        std::string normalizationReport;
        std::string normalizationError;
        if (!canonical.normalizePs2RuntimeLayout(normalizationReport, normalizationError)) {
            errorMessage =
                "Could not rebuild the PS2 Stories XTX in the format the game requires. "
                "Problem in the original file: " + validationError +
                "\nRebuild failure: " + normalizationError;
            return false;
        }

        const std::vector<uint8_t>& serialized = canonical.rawBytes();
        std::string canonicalReport;
        std::string canonicalError;
        if (!canonical.validateStructure(canonicalReport, canonicalError)) {
            errorMessage = "The rebuilt PS2 Stories XTX failed the file check: " + canonicalError;
            return false;
        }
        return storylandWriteFilesTransaction(
            {{std::filesystem::path(filePath), &serialized}}, errorMessage);
    }

    // Empty/new PS2 dictionaries are already initialized with the runtime header.
    uint32_t logicalEnd = 0u;
    if (ps2StoriesXetLogicalEnd(dataBytes, logicalEnd)) {
        std::vector<uint8_t> serialized(dataBytes.begin(), dataBytes.begin() + logicalEnd);
        writeU32(serialized, 0x08u, logicalEnd);
        constexpr size_t kPs2SectorSize = 2048u;
        const size_t paddedSize =
            (size_t(logicalEnd) + (kPs2SectorSize - 1u)) & ~(kPs2SectorSize - 1u);
        serialized.resize(paddedSize, 0u);
        return storylandWriteFilesTransaction({{std::filesystem::path(filePath), &serialized}}, errorMessage);
    }

    return storylandWriteFilesTransaction({{std::filesystem::path(filePath), &dataBytes}}, errorMessage);
}

bool LeedsTextureArchive::parse(LeedsPlatform platform, std::string& errorMessage) {
    // Desktop D3D8 and early PSP dictionaries can share both the platform ID
    // and RW build stamp. A caller loading a known PC distribution can specify it.
    if (platform == LeedsPlatform::DesktopRw)
        return parseDesktopRwTxd(dataBytes, entries, errorMessage);
    entries.clear();
    mobileLayoutCache.clear();
    gimImages.clear();
    if (dataBytes.size() >= 128u && readU32(dataBytes, 0u) == LeedsDdsMagic) {
        LeedsTextureEntry entry;
        if (!parseDdsHeader(dataBytes, 0u, entry)) {
            errorMessage = "The DDS header or full-size image is invalid.";
            return false;
        }
        entry.name = path.empty() ? "texture" : std::filesystem::path(path).stem().string();
        entries.push_back(std::move(entry));
        errorMessage.clear();
        return true;
    }
    if (storylandIsGim(dataBytes)) {
        if (!storylandParseGim(dataBytes, gimImages, errorMessage)) return false;
        for (size_t index = 0; index < gimImages.size(); ++index) {
            auto& image = gimImages[index];
            if (gimImages.size() == 1 && !path.empty()) image.name = std::filesystem::path(path).stem().string();
            LeedsTextureEntry entry;
            entry.kind = TextureKind::Gim;
            entry.name = image.name;
            entry.textureHeaderOffset = image.headerOffset;
            entry.rasterOffset = image.levels[0].offset;
            entry.blockSize = image.levels[0].size;
            entry.width = int(image.levels[0].width);
            entry.height = int(image.levels[0].height);
            const uint8_t depths[] = {16, 16, 16, 32, 4, 8, 16, 32};
            entry.bpp = depths[image.format];
            entry.flags = image.format;
            entry.mipCount = uint8_t(image.levels.size());
            entry.swizzleMask = image.swizzled ? 1 : 0;
            entries.push_back(std::move(entry));
        }
        return true;
    }

    if (dataBytes.size() >= 12u && readU32(dataBytes, 0u) == 0x16u) {
        const uint32_t rwVersion = readU32(dataBytes, 8u);
        if (dataBytes.size() >= 60u && readU32(dataBytes, 12u) == 1u) {
            const size_t native = 24u + size_t(readU32(dataBytes, 16u));
            if (native + 32u <= dataBytes.size() && readU32(dataBytes, native) == 0x15u &&
                readU32(dataBytes, native + 12u) == 1u) {
                const uint32_t platform = readU32(dataBytes, native + 24u);
                if (platform == 0x00505350u || platform == 0x00325350u)
                    return parseMobileLcsRwTxd(dataBytes, entries, errorMessage);
            }
        }
        // LCS beta reuses platform 8 with a PSP raster payload. Preserve its
        // verified decoder rather than identifying it from that number alone.
        if (rwVersion == 0x1003FFFFu && storylandRwPathGame(path) == StorylandRwGame::Unknown)
            return parseLcsBetaRwTxd(dataBytes, entries, errorMessage);
        // The first native texture's platform identifies PC dictionaries even
        // when their build stamp is also used by LCS PSP beta containers.
        if (dataBytes.size() >= 28u && readU32(dataBytes, 12u) == 1u) {
            const uint64_t firstNative = 24ull + readU32(dataBytes, 16u);
            if (firstNative + 28u <= dataBytes.size() &&
                readU32(dataBytes, size_t(firstNative)) == 0x15u &&
                readU32(dataBytes, size_t(firstNative) + 12u) == 1u) {
                const uint32_t platformId = readU32(dataBytes, size_t(firstNative) + 24u);
                if (platformId == 8u || platformId == 9u)
                    return parseDesktopRwTxd(dataBytes, entries, errorMessage);
            }
        }
        if (rwVersion == 0x00000310u) {
            return parseMobileLcsRwTxd(dataBytes, entries, errorMessage);
        }
        if (storylandRwGame(rwVersion) != StorylandRwGame::Unknown) {
            return parseDesktopRwTxd(dataBytes, entries, errorMessage);
        }
    }

    LeedsTextureEntry ctwTex;
    if (parseCtwStandaloneTex(dataBytes, ctwTex)) {
        entries.push_back(ctwTex);
        return true;
    }

    if (dataBytes.size() < 0x30) {
        errorMessage = "File is too small for a CHK/XTX/TEX texture file.";
        return false;
    }
    std::string sig(reinterpret_cast<const char*>(dataBytes.data()), reinterpret_cast<const char*>(dataBytes.data() + 4));
    if (sig.rfind("xet", 0) != 0 && sig != "TCDT") {
        errorMessage = "Not a recognized Leeds/CTW texture file. Expected xet/TCDT collection or standalone CTW TEX.";
        return false;
    }
    if (sig == "TCDT") {
        if (!validateManhuntTextureHeader(dataBytes, errorMessage)) return false;
        if (manhuntTcdtHasDds(dataBytes)) return parseTcdtCollection(dataBytes, entries, errorMessage);
        const bool ps2 = platform == LeedsPlatform::Ps2 || (platform == LeedsPlatform::Auto && manhuntTcdtIsPs2(dataBytes));
        return parseManhuntPspTextures(dataBytes, entries, errorMessage, ps2);
    }

    // Original PSP and PS2 dictionaries share object markers, including 0x0106
    // and 0xCC06. Use the selected source platform or the actual raster layout.

    uint32_t collectionSize = readU32(dataBytes, 0x08);
    uint32_t global1 = readU32(dataBytes, 0x0C);
    uint32_t global2 = readU32(dataBytes, 0x10);
    // Retail Leeds intrusive-list semantics:
    //   collection +0x28 = tail link (last node + 8)
    //   collection +0x2C = head link (first node + 8)
    //   node +0x08       = previous link
    //   node +0x0C       = next link
    //
    // Older Storyland accidentally interpreted these backwards. That still
    // allowed retail XTX files to be *read* (in reverse order), but anything
    // rebuilt from that interpretation had a non-retail runtime list skeleton.
    uint32_t tailSlot = readU32(dataBytes, 0x28);
    uint32_t headSlot = readU32(dataBytes, 0x2C);
    uint32_t base = slotBaseFromSlotPtr(headSlot);
    std::set<uint32_t> visited;
    uint32_t lastBase = slotBaseFromSlotPtr(tailSlot);

    // A freshly-created empty Leeds texture dictionary uses the list sentinel
    // at 0x28 as both head and tail.
    if (headSlot == 0x28u && tailSlot == 0x28u) {
        errorMessage.clear();
        return true;
    }

    for (int guard = 0; guard < 10000; ++guard) {
        if (base < 0x30 || size_t(base) + 0x50 > dataBytes.size()) break;
        if (visited.count(base)) break;
        visited.insert(base);

        uint32_t texOff = readU32(dataBytes, base + 0x00);
        uint32_t nextSlot = readU32(dataBytes, base + 0x0C);
        std::string name = readCString(dataBytes, base + 0x10, platform == LeedsPlatform::Psp ? 32 : 64);
        if (texOff >= 0x30 && texOff + 16 <= dataBytes.size() && isPrintableName(name)) {
            LeedsTextureEntry psp;
            LeedsTextureEntry ps2;
            bool havePsp = platform != LeedsPlatform::Ps2 && parsePspHeader(dataBytes, texOff, psp);
            bool havePs2 = false;
            if(platform != LeedsPlatform::Psp) {
                // LCS can pack all eight-byte raster descriptors before the texture nodes.
                const bool compact=readU32(dataBytes,base+4)==0x20u&&
                    readU32(dataBytes,texOff)>0&&readU32(dataBytes,texOff)<texOff;
                havePs2=parsePs2Header(dataBytes,texOff,ps2,compact);
                if(!havePs2&&compact)havePs2=parsePs2Header(dataBytes,texOff,ps2);
            }
            LeedsTextureEntry chosen;
            bool haveChosen = false;
            if (platform == LeedsPlatform::Psp && havePsp) { chosen = psp; haveChosen = true; }
            else if (platform == LeedsPlatform::Ps2 && havePs2) { chosen = ps2; haveChosen = true; }
            else if (havePsp && !havePs2) { chosen = psp; haveChosen = true; }
            else if (havePs2 && !havePsp) { chosen = ps2; haveChosen = true; }
            else if (havePsp && havePs2) {
                int areaPsp = psp.width * psp.height;
                int areaPs2 = ps2.width * ps2.height;
                chosen = areaPs2 > areaPsp ? ps2 : psp;
                haveChosen = true;
            }
            if (haveChosen) {
                chosen.name = name;
                chosen.containerBase = base;
                entries.push_back(chosen);
            }
        }

        if (nextSlot == 0 || nextSlot < 0x30) break;
        uint32_t nextBase = slotBaseFromSlotPtr(nextSlot);
        if (nextBase < 0x30 || nextBase == base) break;
        base = nextBase;
        (void)lastBase;
    }

    if (entries.empty()) {
        errorMessage = "No readable textures were found.";
        return false;
    }

    std::vector<uint32_t> rasterBoundaries;
    rasterBoundaries.reserve(entries.size() * 3 + 8);
    auto addBoundary = [&](uint32_t value) {
        if (value > 0 && value <= dataBytes.size()) rasterBoundaries.push_back(value);
    };

    addBoundary(collectionSize);
    addBoundary(global1);
    addBoundary(global2);
    addBoundary(headSlot);
    addBoundary(tailSlot);
    addBoundary(uint32_t(dataBytes.size()));

    for (const LeedsTextureEntry& entry : entries) {
        addBoundary(entry.rasterOffset);
        addBoundary(entry.textureHeaderOffset);
        addBoundary(entry.containerBase);
    }

    std::sort(rasterBoundaries.begin(), rasterBoundaries.end());
    rasterBoundaries.erase(std::unique(rasterBoundaries.begin(), rasterBoundaries.end()), rasterBoundaries.end());

    for (LeedsTextureEntry& entry : entries) {
        uint32_t start = entry.rasterOffset;
        auto it = std::upper_bound(rasterBoundaries.begin(), rasterBoundaries.end(), start);
        uint32_t end = it == rasterBoundaries.end() ? uint32_t(dataBytes.size()) : *it;
        entry.blockSize = end > start ? end - start : 0;
    }

    return true;
}


static bool decodeDesktopPcTexture(
    const std::vector<uint8_t>& data,
    const LeedsTextureEntry& entry,
    RgbaImage& image,
    std::string& errorMessage
) {
    const uint32_t d3dFormat = entry.flags;
    const uint32_t rasterFormat = entry.reserved0;
    const uint8_t depth = uint8_t(entry.reserved1 & 0xFFu);
    if (!checkedTextureRange(entry.rasterOffset, entry.blockSize, data.size())) {
        errorMessage = "The PC RenderWare pixel data is incomplete."; return false;
    }

    if (entry.width <= 0 || entry.height <= 0) {
        errorMessage = "PC RenderWare texture has invalid dimensions.";
        return false;
    }

    // D3DFORMAT stores FOURCC directly for DXT textures.
    if (d3dFormat == LeedsDxt1 ||
        d3dFormat == LeedsDxt3 ||
        d3dFormat == LeedsDxt5) {
        LeedsTextureEntry dds = entry;
        dds.kind = TextureKind::Dds;
        dds.flags = d3dFormat;
        dds.reserved0 = 0x4u; // DDS-style FOURCC marker for shared decoder.
        dds.reserved1 = 0u;
        const size_t required = ((size_t(entry.width) + 3u) / 4u) *
            ((size_t(entry.height) + 3u) / 4u) * (d3dFormat == LeedsDxt1 ? 8u : 16u);
        if (entry.blockSize < required) {
            errorMessage = "A smaller image level in the PC RenderWare texture has incomplete compressed data."; return false;
        }
        return decodeDdsTexture(data, dds, image, errorMessage);
    }

    const size_t pixelCount =
        size_t(entry.width) * size_t(entry.height);
    image.width = entry.width;
    image.height = entry.height;
    image.rgba.assign(pixelCount * 4u, 255u);

    const uint32_t baseFormat = rasterFormat & 0x0F00u;
    const bool pal8 = (rasterFormat & 0x2000u) != 0u;
    const bool pal4 = (rasterFormat & 0x4000u) != 0u;

    if (pal8 || pal4) {
        const size_t paletteStart =
            size_t(entry.textureHeaderOffset) + 88u;
        if (!checkedTextureRange(
                paletteStart,
                (pal8 ? 256u : 32u) * 4u,
                data.size()) ||
            !checkedTextureRange(
                entry.rasterOffset,
                (pal8 ? pixelCount : (pixelCount + 1u) / 2u),
                data.size()) ||
            entry.blockSize < (pal8 ? pixelCount : (pixelCount + 1u) / 2u)) {
            errorMessage = "The PC RenderWare palette-based texture has incomplete pixel data.";
            return false;
        }

        for (size_t i = 0u; i < pixelCount; ++i) {
            const uint8_t packed = data[entry.rasterOffset + (pal8 ? i : i / 2u)];
            const uint8_t index = pal8 ? packed : ((packed >> ((i % 2u) * 4u)) & 15u);
            const size_t p = paletteStart + size_t(index) * 4u;
            const size_t d = i * 4u;
            image.rgba[d + 0u] = data[p + 0u];
            image.rgba[d + 1u] = data[p + 1u];
            image.rgba[d + 2u] = data[p + 2u];
            image.rgba[d + 3u] = data[p + 3u];
        }
        return finishDecodedTexture(image);
    }

    if (depth == 16u && d3dFormat == 51u) { // D3DFMT_A8L8
        const size_t required = pixelCount * 2u;
        if (entry.blockSize < required ||
            !checkedTextureRange(entry.rasterOffset, required, data.size())) {
            errorMessage = "The PC RenderWare texture has incomplete brightness and transparency data.";
            return false;
        }
        for (size_t index = 0; index < pixelCount; ++index) {
            const size_t source = size_t(entry.rasterOffset) + index * 2u;
            uint8_t* pixel = image.rgba.data() + index * 4u;
            pixel[0] = pixel[1] = pixel[2] = data[source];
            pixel[3] = data[source + 1u];
        }
        return finishDecodedTexture(image);
    }

    if (depth == 32u &&
        (baseFormat == 0x0500u ||
         baseFormat == 0x0600u ||
         d3dFormat == 21u || // D3DFMT_A8R8G8B8
         d3dFormat == 22u)) { // D3DFMT_X8R8G8B8
        const size_t need = pixelCount * 4u;
        if (entry.blockSize < need || !checkedTextureRange(
                entry.rasterOffset,
                need,
                data.size())) {
            errorMessage = "The PC RenderWare 32-bit texture has incomplete pixel data.";
            return false;
        }

        const uint8_t* src = data.data() + entry.rasterOffset;
        for (size_t i = 0u; i < pixelCount; ++i) {
            const size_t s = i * 4u;
            const size_t d = i * 4u;
            image.rgba[d + 0u] = src[s + 2u];
            image.rgba[d + 1u] = src[s + 1u];
            image.rgba[d + 2u] = src[s + 0u];
            image.rgba[d + 3u] =
                (d3dFormat == 22u || baseFormat == 0x0600u)
                    ? 255u
                    : src[s + 3u];
        }
        return finishDecodedTexture(image);
    }

    if ((depth == 16u && (baseFormat == 0x0100u || baseFormat == 0x0200u ||
                         baseFormat == 0x0300u || baseFormat == 0x0A00u)) ||
        (depth == 24u && baseFormat == 0x0600u) ||
        (depth == 8u && baseFormat == 0x0400u)) {
        const size_t stride = depth / 8u;
        if (entry.blockSize < pixelCount * stride) {
            errorMessage = "A smaller image level in the PC RenderWare texture has incomplete pixel data."; return false;
        }
        auto expand = [](uint32_t value, uint32_t maximum) {
            return uint8_t((value * 255u + maximum / 2u) / maximum);
        };
        for (size_t i = 0; i < pixelCount; ++i) {
            const size_t offset = entry.rasterOffset + i * stride;
            uint8_t* pixel = image.rgba.data() + i * 4u;
            if (depth == 24u) {
                pixel[0] = data[offset + 2u]; pixel[1] = data[offset + 1u]; pixel[2] = data[offset];
            } else if (depth == 8u) {
                pixel[0] = pixel[1] = pixel[2] = data[offset];
            } else {
                const uint16_t value = readU16(data, offset);
                if (baseFormat == 0x0200u) {
                    pixel[0] = expand((value >> 11u) & 31u, 31u);
                    pixel[1] = expand((value >> 5u) & 63u, 63u);
                    pixel[2] = expand(value & 31u, 31u);
                } else if (baseFormat == 0x0300u) {
                    pixel[0] = expand((value >> 8u) & 15u, 15u);
                    pixel[1] = expand((value >> 4u) & 15u, 15u);
                    pixel[2] = expand(value & 15u, 15u);
                    pixel[3] = expand((value >> 12u) & 15u, 15u);
                } else {
                    pixel[0] = expand((value >> 10u) & 31u, 31u);
                    pixel[1] = expand((value >> 5u) & 31u, 31u);
                    pixel[2] = expand(value & 31u, 31u);
                    pixel[3] = baseFormat == 0x0A00u || (value & 0x8000u) ? 255u : 0u;
                }
            }
        }
        return finishDecodedTexture(image);
    }

    errorMessage =
        "This PC RenderWare texture format is not supported yet.";
    return false;
}

bool LeedsTextureArchive::decodeTexture(size_t textureIndex, RgbaImage& image, std::string& errorMessage) const {
    image.pspRaster = false;
    image.pspClampU = false;
    image.pspClampV = false;
    image.mipLevels.clear();
    image.ps2Alpha.clear();
    image.ps2FiveBitColor = false;
    if (textureIndex >= entries.size()) {
        errorMessage = "The selected texture does not exist.";
        return false;
    }
    const LeedsTextureEntry& entry = entries[textureIndex];
    if (entry.kind == TextureKind::ManhuntPs2) return decodeManhuntPs2Texture(dataBytes, entry, image, errorMessage);
    if (entry.kind == TextureKind::ManhuntPsp) return decodeManhuntPspTexture(dataBytes, entry, image, errorMessage);
    if (entry.kind == TextureKind::RwMobile || entry.kind == TextureKind::Gim) return decodeTextureMip(textureIndex, 0u, image, errorMessage);
    size_t pixelCount = size_t(entry.width) * size_t(entry.height);

    if (entry.kind == TextureKind::CtwTex) {
        uint16_t format = uint16_t(entry.flags & 0xFFFFu);
        if (format == 0x0004u || format == 0x0104u || format == 0x0002u || format == 0x0102u) {
            return decodeCtwPvrtcTexture(dataBytes, entry, image, errorMessage);
        }
        return decodeCtwUnknownTexture(dataBytes, entry, image, errorMessage);
    }

    if (entry.kind == TextureKind::Dds) {
        return decodeDdsTexture(dataBytes, entry, image, errorMessage);
    }

    if (entry.kind == TextureKind::RwPc) {
        RgbaImage decoded;
        if (!decodeDesktopPcTexture(dataBytes, entry, decoded, errorMessage)) return false;
        LeedsTextureEntry level = entry;
        size_t decodedBytes = decoded.rgba.size();
        for (unsigned index = 1; index < entry.mipCount; ++index) {
            const size_t next = size_t(level.rasterOffset) + level.blockSize;
            if (!checkedTextureRange(next, 4, dataBytes.size()) || next + 4 > UINT32_MAX) {
                errorMessage = "The PC texture mip header is truncated.";
                return false;
            }
            level.rasterOffset = uint32_t(next + 4);
            level.blockSize = readU32(dataBytes, next);
            level.width = std::max(1, level.width / 2);
            level.height = std::max(1, level.height / 2);
            const size_t bytes = size_t(level.width) * size_t(level.height) * 4;
            if (bytes > LeedsMaxDecodedTextureBytes - decodedBytes) {
                errorMessage = "The PC texture mip chain exceeds the decoded size limit.";
                return false;
            }
            RgbaImage pixels;
            if (!decodeDesktopPcTexture(dataBytes, level, pixels, errorMessage)) return false;
            decoded.mipLevels.push_back({level.width, level.height, std::move(pixels.rgba), {}, false});
            decodedBytes += bytes;
        }
        image = std::move(decoded);
        return true;
    }

    if (entry.width <= 0 || entry.height <= 0 ||
        uint64_t(entry.width) * uint64_t(entry.height) > LeedsMaxDecodedTextureBytes / 4ull) {
        errorMessage = "Texture dimensions are too large to decode safely.";
        return false;
    }

    if (entry.kind == TextureKind::Psp) {
        size_t dataEnd = dataBytes.size();
        if (entry.blockSize) {
            if (entry.rasterOffset > dataEnd || entry.blockSize > dataEnd - entry.rasterOffset) {
                errorMessage = "The PSP texture pixel data points outside the file.";
                return false;
            }
            dataEnd = size_t(entry.rasterOffset) + entry.blockSize;
        }
        StorylandPspTextureLayout layout;
        if (!storylandResolvePspNativeTextureLayout(entry.rasterOffset, entry.widthPow2,
                entry.heightPow2, entry.bpp, entry.mipCount, entry.swizzleWidth,
                entry.flags, dataEnd, layout)) {
            errorMessage = "The PSP texture smaller image levels or shared color palette point outside its pixel data.";
            return false;
        }
        image = storylandDecodePspTexture(dataBytes, layout, size_t(LeedsMaxDecodedTextureBytes));
        if (image.rgba.empty()) {
            errorMessage = "The PSP texture smaller image levels could not be read from the saved data.";
            return false;
        }
        return finishDecodedTexture(image);
    }

    size_t baseBytes = 0;
    if (entry.bpp == 4) baseBytes = (pixelCount + 1) / 2;
    else if (entry.bpp == 8) baseBytes = pixelCount;
    else if (entry.bpp == 16) baseBytes = pixelCount * 2;
    else if (entry.bpp == 32) baseBytes = pixelCount * 4;
    else {
        errorMessage = "Storyland cannot read textures with this color depth.";
        return false;
    }
    if (size_t(entry.rasterOffset) + baseBytes > dataBytes.size()) {
        errorMessage = "The texture pixel data points outside the file.";
        return false;
    }

    image.width = entry.width;
    image.height = entry.height;
    if (entry.kind != TextureKind::Ps2) image.rgba.assign(pixelCount * 4, 255);
    const uint8_t* raw = dataBytes.data() + entry.rasterOffset;

    if (isPspTextureKind(entry.kind)) {
        if (entry.bpp == 32) {
            std::vector<uint8_t> rgba = entry.swizzleWidth ? unswizzlePspBytes(raw, baseBytes, entry.width, entry.height, 4, 1) : std::vector<uint8_t>(raw, raw + baseBytes);
            image.rgba = std::move(rgba);
            return finishDecodedTexture(image);
        }
        std::vector<uint8_t> packed = entry.swizzleWidth ? unswizzlePspBytes(raw, baseBytes, entry.width, entry.height, entry.bpp == 4 ? 1 : 1, entry.bpp == 4 ? 2 : 1) : std::vector<uint8_t>(raw, raw + baseBytes);
        std::vector<uint8_t> indices = entry.bpp == 4 ? expandNibblesLoFirst(packed.data(), packed.size(), pixelCount) : packed;
        int paletteEntries = entry.bpp == 4 ? 16 : 256;
        std::vector<uint8_t> palette = readPalette(dataBytes, entry, paletteEntries, false);
        for (size_t i = 0; i < pixelCount; ++i) {
            int p = indices[i] % paletteEntries;
            image.rgba[i * 4 + 0] = palette[size_t(p) * 4 + 0];
            image.rgba[i * 4 + 1] = palette[size_t(p) * 4 + 1];
            image.rgba[i * 4 + 2] = palette[size_t(p) * 4 + 2];
            image.rgba[i * 4 + 3] = palette[size_t(p) * 4 + 3];
        }
        return finishDecodedTexture(image);
    }

    if (entry.kind == TextureKind::Ps2) {
        const unsigned levels = std::max(1u, unsigned(entry.mipCount));
        const uint32_t payloadBytes = rasterPayloadBytesBeforePalette(entry);
        const size_t allocationEnd = entry.blockSize
            ? size_t(entry.rasterOffset) + entry.blockSize : dataBytes.size();
        if (!payloadBytes || allocationEnd > dataBytes.size() ||
            !checkedTextureRange(entry.rasterOffset, payloadBytes, allocationEnd)) {
            errorMessage = "The PS2 texture smaller image levels need more pixel data than the file contains.";
            return false;
        }
        uint64_t decodedBytes = 0;
        for (unsigned level = 0; level < levels; ++level)
            decodedBytes += uint64_t(std::max(1, entry.width >> level)) *
                uint64_t(std::max(1, entry.height >> level)) * 5u;
        if (decodedBytes > LeedsMaxDecodedTextureBytes) {
            errorMessage = "The PS2 texture smaller image levels and transparency data are too large to load.";
            return false;
        }
        std::vector<uint8_t> palette;
        if (entry.bpp <= 8) {
            const int paletteEntries = entry.bpp == 4 ? 16 : 256;
            uint32_t paletteStart = 0;
            if (!findPaletteStartForEntry(dataBytes, entry, paletteEntries, paletteStart) ||
                paletteStart < size_t(entry.rasterOffset) + payloadBytes ||
                !checkedTextureRange(paletteStart, size_t(paletteEntries) * 4u, allocationEnd)) {
                errorMessage = "The PS2 texture smaller image levels have an incomplete shared color palette.";
                return false;
            }
            palette.assign(dataBytes.begin() + paletteStart,
                dataBytes.begin() + paletteStart + size_t(paletteEntries) * 4u);
        }
        size_t mipOffset = entry.rasterOffset;
        image.mipLevels.reserve(levels - 1u);
        for (unsigned level = 0; level < levels; ++level) {
            RgbaMipLevel mip;
            mip.width = std::max(1, entry.width >> level);
            mip.height = std::max(1, entry.height >> level);
            const size_t count = size_t(mip.width) * size_t(mip.height);
            const size_t storedBytes = bytesForTextureLevel(mip.width, mip.height, entry.bpp);
            const uint8_t* mipRaw = dataBytes.data() + mipOffset;
            const bool swizzled = (unsigned(entry.swizzleMask) & (1u << level)) != 0;
            mip.ps2Alpha.resize(count);
            mip.rgba.resize(count * 4u);
            if (entry.bpp == 32) {
                mip.rgba = swizzled ? unswizzlePspBytes(mipRaw, storedBytes, mip.width, mip.height, 4, 1)
                    : std::vector<uint8_t>(mipRaw, mipRaw + storedBytes);
                for (size_t pixel = 0; pixel < count; ++pixel) {
                    mip.ps2Alpha[pixel] = mip.rgba[pixel * 4u + 3u];
                    mip.rgba[pixel * 4u + 3u] = uint8_t(std::min(255u,
                        unsigned(mip.ps2Alpha[pixel]) * 255u / 128u));
                }
            } else if (entry.bpp == 16) {
                mip.ps2FiveBitColor = true;
                for (size_t pixel = 0; pixel < count; ++pixel) {
                    const uint16_t value = uint16_t(mipRaw[pixel * 2u]) |
                        uint16_t(mipRaw[pixel * 2u + 1u]) << 8u;
                    mip.rgba[pixel * 4u] = uint8_t((value & 31u) * 255u / 31u);
                    mip.rgba[pixel * 4u + 1u] = uint8_t(((value >> 5u) & 31u) * 255u / 31u);
                    mip.rgba[pixel * 4u + 2u] = uint8_t(((value >> 10u) & 31u) * 255u / 31u);
                    mip.rgba[pixel * 4u + 3u] = value & 0x8000u ? 255u : 0u;
                    mip.ps2Alpha[pixel] = value & 0x8000u ? 128u : 0u;
                }
            } else {
                std::vector<uint8_t> indices = entry.bpp == 4
                    ? expandNibblesLoFirst(mipRaw, storedBytes, count)
                    : std::vector<uint8_t>(mipRaw, mipRaw + storedBytes);
                if (swizzled) indices = unswizzlePs2Indices(indices, mip.width, mip.height);
                if (entry.bpp == 8) convertClutPs2(indices);
                for (size_t pixel = 0; pixel < count; ++pixel) {
                    const size_t color = size_t(indices[pixel]) * 4u;
                    for (size_t channel = 0; channel < 3u; ++channel)
                        mip.rgba[pixel * 4u + channel] = palette[color + channel];
                    mip.ps2Alpha[pixel] = palette[color + 3u];
                    mip.rgba[pixel * 4u + 3u] = uint8_t(std::min(255u,
                        unsigned(mip.ps2Alpha[pixel]) * 255u / 128u));
                }
            }
            if (level == 0) {
                image.rgba = std::move(mip.rgba);
                image.ps2Alpha = std::move(mip.ps2Alpha);
                image.ps2FiveBitColor = mip.ps2FiveBitColor;
            } else image.mipLevels.push_back(std::move(mip));
            mipOffset += storedBytes;
        }
        return finishDecodedTexture(image);
    }

    errorMessage = "Storyland does not recognize this texture format.";
    return false;
}


struct PspRawTextureItem {
    std::string name;
    std::string mask;
    std::vector<uint8_t> header;
    std::vector<uint8_t> raster;
};

static bool collectPspRawTextures(const std::vector<uint8_t>& bytes,
    const std::vector<LeedsTextureEntry>& entries, std::vector<PspRawTextureItem>& items,
    std::string& error);

static bool encodePspRawTexture(const std::string& name, const RgbaImage& image,
    uint8_t bpp, PspRawTextureItem& item, std::string& error,
    const PspRawTextureItem* original = nullptr);

static bool commitPspTextures(LeedsTextureArchive& archive, const std::vector<PspRawTextureItem>& items,
    const std::wstring& path, std::string& error);

static bool preparePspTextureReplacement(const RgbaImage& source, const LeedsTextureEntry& original,
    RgbaImage& replacement, std::string& error) {
    replacement = source;
    replacement.pspRaster = true;
    replacement.pspClampU = (original.mipCount & 0x40u) != 0u;
    replacement.pspClampV = (original.mipCount & 0x80u) != 0u;
    const size_t levels = std::max<size_t>(original.mipCount & 63u, 1u + source.mipLevels.size());
    const unsigned widthLog = log2ExactInt(source.width), heightLog = log2ExactInt(source.height);
    if (levels > std::min<size_t>(8u, size_t(std::min(widthLog, heightLog)) + 1u)) {
        error = "This replacement is too small to keep every image level.";
        return false;
    }
    for (size_t level = 1; level <= replacement.mipLevels.size(); ++level) {
        const auto& mip = replacement.mipLevels[level - 1u];
        if (mip.width != std::max(1, source.width >> level) ||
            mip.height != std::max(1, source.height >> level) ||
            mip.rgba.size() != size_t(mip.width) * size_t(mip.height) * 4u) {
            error = "A smaller image level has the wrong size.";
            return false;
        }
    }
    while (replacement.mipLevels.size() + 1u < levels) {
        const size_t previousLevel = replacement.mipLevels.size();
        const int width = std::max(1, source.width >> previousLevel);
        const int height = std::max(1, source.height >> previousLevel);
        const auto& pixels = previousLevel ? replacement.mipLevels.back().rgba : replacement.rgba;
        RgbaMipLevel mip;
        mip.width = std::max(1, width / 2);
        mip.height = std::max(1, height / 2);
        mip.rgba.resize(size_t(mip.width) * size_t(mip.height) * 4u);
        for (int y = 0; y < mip.height; ++y) {
            for (int x = 0; x < mip.width; ++x) {
                for (unsigned channel = 0; channel < 4u; ++channel) {
                    unsigned total = 0, samples = 0;
                    for (int dy = 0; dy < 2 && y * 2 + dy < height; ++dy) {
                        for (int dx = 0; dx < 2 && x * 2 + dx < width; ++dx) {
                            total += pixels[(size_t(y * 2 + dy) * size_t(width) + size_t(x * 2 + dx)) * 4u + channel];
                            ++samples;
                        }
                    }
                    mip.rgba[(size_t(y) * size_t(mip.width) + size_t(x)) * 4u + channel] =
                        uint8_t((total + samples / 2u) / samples);
                }
            }
        }
        replacement.mipLevels.push_back(std::move(mip));
    }
    return true;
}

bool LeedsTextureArchive::replaceTexture(size_t textureIndex, const RgbaImage& image, std::string& errorMessage) {
    return replaceTextureAsBpp(textureIndex, image, 0, errorMessage);
}

bool LeedsTextureArchive::replaceTextureAsBpp(size_t textureIndex, const RgbaImage& image, uint8_t targetBpp, std::string& errorMessage) {
    if (isMobileLcs()) {
        errorMessage = "LCS Mobile textures can be viewed and exported. Editing this format is not available.";
        return false;
    }

    if (textureIndex >= entries.size()) {
        errorMessage = "The selected texture does not exist.";
        return false;
    }
    if (entries[textureIndex].kind != TextureKind::Gim && (!isPowerOfTwoInt(image.width) || !isPowerOfTwoInt(image.height))) {
        errorMessage = "The replacement image width and height must each be 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048 or 4096 pixels.";
        return false;
    }
    if (image.rgba.size() != size_t(image.width) * size_t(image.height) * 4u) {
        errorMessage = "The replacement image has invalid pixel data.";
        return false;
    }

    LeedsTextureEntry entry = entries[textureIndex];
    LeedsTextureEntry oldEntry = entry;
    if (entry.kind == TextureKind::Gim) {
        if (textureIndex >= gimImages.size()) { errorMessage = "The GIM image settings are missing."; return false; }
        const auto& gim = gimImages[textureIndex];
        if (image.width != entry.width || image.height != entry.height) { errorMessage = "GIM replacement must match the original dimensions."; return false; }
        if (targetBpp && targetBpp != entry.bpp) { errorMessage = "GIM replacement keeps the original pixel format."; return false; }
        std::vector<uint8_t> palette;
        if (gim.format >= 4) {
            for (size_t i = 0; i < gimImages.size(); ++i) if (i != textureIndex && gimImages[i].paletteOffset == gim.paletteOffset) {
                errorMessage = "This GIM shares a palette between images; replacing one would recolor the others."; return false;
            }
            if (!gim.paletteCount || gim.paletteCount > 256) { errorMessage = "GIM replacement supports palettes of up to 256 colors."; return false; }
            const uint32_t usable = gim.format == 4 ? std::min(16u, gim.paletteCount) : gim.paletteCount;
            palette = buildPaletteFromReplacementImage(image, int(usable), false);
            palette.resize(size_t(gim.paletteCount) * 4, 0);
        }
        return storylandReplaceGim(dataBytes, gim, image, palette, errorMessage);
    }

    if (entry.kind == TextureKind::Dds || entry.kind == TextureKind::ManhuntPsp || entry.kind == TextureKind::ManhuntPs2) {
        errorMessage = "You can view and export Manhunt textures. Replacing them is not supported yet.";
        return false;
    }

    if (targetBpp == 0) targetBpp = entry.bpp;

    const bool storiesEditableTexture =
        entry.kind == TextureKind::Ps2 ||
        entry.kind == TextureKind::RwPsp;
    if (storiesEditableTexture && targetBpp > 8u) {
        targetBpp = 8u;
    }

    if (targetBpp != 4 && targetBpp != 8 && targetBpp != 16 && targetBpp != 32) {
        errorMessage = "Choose 16 colors (4-bit) or 256 colors (8-bit) for Stories textures.";
        return false;
    }
    if (entry.kind == TextureKind::CtwTex) {
        errorMessage = "Standalone CTW .tex replacement is not enabled yet.";
        return false;
    }
    if (entry.kind == TextureKind::RwPsp) {
        if (!isLcsBetaRwTxdBytes(dataBytes)) {
            errorMessage = "You can view and export this RenderWare TXD. Editing is supported only for the LCS beta TXD format (0x1003FFFF).";
            return false;
        }
        if (targetBpp != 4u && targetBpp != 8u) {
            errorMessage = "LCS beta TXD editing supports 16 or 256 palette colors.";
            return false;
        }

        std::vector<std::vector<uint8_t>> nativeChunks;
        if (!collectLcsBetaTxdNativeChunks(
                dataBytes,
                nativeChunks,
                errorMessage)) {
            return false;
        }
        if (nativeChunks.size() != entries.size() ||
            textureIndex >= nativeChunks.size()) {
            errorMessage = "The LCS beta TXD contains two texture lists that do not match.";
            return false;
        }

        std::vector<uint8_t> replacementNative;
        if (!buildLcsBetaRwNativeTextureChunk(
                entry.name,
                image,
                targetBpp,
                replacementNative,
                errorMessage)) {
            return false;
        }
        nativeChunks[textureIndex] = std::move(replacementNative);

        std::vector<uint8_t> rebuilt;
        if (!rebuildLcsBetaTxdFromNativeChunks(
                dataBytes,
                nativeChunks,
                rebuilt,
                errorMessage)) {
            return false;
        }
        dataBytes = std::move(rebuilt);
        loadedPlatform = LeedsPlatform::Auto;
        return parse(loadedPlatform, errorMessage);
    }
    if (entry.kind == TextureKind::Psp) {
        std::vector<PspRawTextureItem> items;
        if (!collectPspRawTextures(dataBytes, entries, items, errorMessage)) return false;
        RgbaImage replacement;
        if (!preparePspTextureReplacement(image, entry, replacement, errorMessage)) return false;
        RgbaImage previous;
        if (!decodeTexture(textureIndex, previous, errorMessage)) return false;
        bool unchanged = targetBpp == entry.bpp && replacement.width == previous.width &&
            replacement.height == previous.height && replacement.rgba == previous.rgba &&
            replacement.mipLevels.size() == previous.mipLevels.size();
        for (size_t level = 0; unchanged && level < replacement.mipLevels.size(); ++level)
            unchanged = replacement.mipLevels[level].rgba == previous.mipLevels[level].rgba;
        if (unchanged) {
            errorMessage.clear();
            return true;
        }
        PspRawTextureItem encoded;
        if (!encodePspRawTexture(entry.name, replacement, targetBpp, encoded, errorMessage,
                &items[textureIndex])) return false;
        items[textureIndex] = std::move(encoded);
        return commitPspTextures(*this, items, path, errorMessage);
    }

    uint32_t oldRasterBytes = rasterStoredBytesForEntry(oldEntry);
    uint32_t oldPaletteBytes = paletteBytesForEntry(oldEntry);
    uint32_t oldPaletteStart = 0;
    if (oldPaletteBytes != 0) {
        int oldPaletteEntries = oldEntry.bpp == 4 ? 16 : 256;
        if (!findPaletteStartForEntry(dataBytes, oldEntry, oldPaletteEntries, oldPaletteStart)) {
            errorMessage = "Could not find the original texture color palette.";
            return false;
        }
        if (size_t(oldPaletteStart) + oldPaletteBytes > dataBytes.size()) {
            errorMessage = "The original texture color palette points outside the file.";
            return false;
        }
        uint32_t immediatePaletteStart = oldEntry.rasterOffset + oldRasterBytes;
        if (oldPaletteStart > immediatePaletteStart) {
            if (oldEntry.kind == TextureKind::Psp) {
                // PSP indexed textures keep mip/padding bytes between the base
                // raster payload and the block-end palette.  When replacing, the
                // whole old raster+mip/pad area must be removed, not just the
                // base level, or the archive keeps stale mip bytes in front of
                // the new palette.
                oldRasterBytes = oldPaletteStart - oldEntry.rasterOffset;
            } else if (oldPaletteStart - immediatePaletteStart <= 0x40) {
                oldRasterBytes = oldPaletteStart - oldEntry.rasterOffset;
            }
        }
    }

    entry.bpp = targetBpp;
    uint32_t paletteBytes = paletteBytesForEntry(entry);
    std::vector<uint8_t> rawPalette;
    if (paletteBytes != 0) {
        rawPalette = buildPaletteFromReplacementImage(image, entry.bpp == 4 ? 16 : 256, entry.kind == TextureKind::Ps2);
    }

    uint32_t oldSegmentBytes = oldRasterBytes + oldPaletteBytes;
    uint32_t oldEnd = entry.rasterOffset + oldSegmentBytes;
    if (oldRasterBytes == 0 || oldEnd > dataBytes.size() || oldEnd < entry.rasterOffset) {
        errorMessage = "The texture being replaced has invalid pixel data.";
        return false;
    }

    uint32_t newBaseBytes = rasterBaseBytesForDimensions(image.width, image.height, entry.bpp);
    if (newBaseBytes == 0) {
        errorMessage = "Replacing textures with this color depth is not supported.";
        return false;
    }

    std::vector<uint8_t> encodedRaster;

    if (entry.bpp == 32) {
        encodedRaster = image.rgba;
        size_t pixelCount = size_t(image.width) * size_t(image.height);
        if (entry.kind == TextureKind::Ps2) {
            for (size_t i = 0; i < pixelCount; ++i) {
                encodedRaster[i * 4 + 3] = uint8_t(std::min(128, int(encodedRaster[i * 4 + 3]) * 128 / 255));
            }
        }
        bool doSwizzle = (entry.kind == TextureKind::Psp && entry.swizzleWidth) || (entry.kind == TextureKind::Ps2 && (entry.swizzleMask & 1));
        if (doSwizzle) {
            encodedRaster = swizzlePspBytes(encodedRaster.data(), encodedRaster.size(), image.width, image.height, 4, 1);
        }
    } else if (entry.bpp == 16) {
        encodedRaster.assign(size_t(newBaseBytes), 0);
        size_t pixelCount = size_t(image.width) * size_t(image.height);
        for (size_t i = 0; i < pixelCount; ++i) {
            uint8_t r = image.rgba[i * 4 + 0];
            uint8_t g = image.rgba[i * 4 + 1];
            uint8_t b = image.rgba[i * 4 + 2];
            uint8_t a = image.rgba[i * 4 + 3];
            uint16_t v = uint16_t((r * 31 / 255) | ((g * 31 / 255) << 5) | ((b * 31 / 255) << 10) | (a >= 128 ? 0x8000 : 0));
            encodedRaster[i * 2 + 0] = uint8_t(v & 0xFF);
            encodedRaster[i * 2 + 1] = uint8_t((v >> 8) & 0xFF);
        }
    } else {
        int paletteEntries = entry.bpp == 4 ? 16 : 256;
        std::vector<uint8_t> palette = paletteForReplacementMatching(rawPalette, entry.kind == TextureKind::Ps2);
        size_t pixelCount = size_t(image.width) * size_t(image.height);
        std::vector<uint8_t> indices(pixelCount);
        for (size_t i = 0; i < pixelCount; ++i) {
            indices[i] = uint8_t(nearestPaletteIndex(
                palette,
                paletteEntries,
                image.rgba[i * 4 + 0],
                image.rgba[i * 4 + 1],
                image.rgba[i * 4 + 2],
                image.rgba[i * 4 + 3]
            ));
        }

        if (entry.kind == TextureKind::Ps2 && entry.bpp == 8) {
            indices = inverseConvertClutPs2(indices);
            if (entry.swizzleMask & 1) indices = swizzlePs2Indices(indices, image.width, image.height);
            encodedRaster = indices;
        } else if (entry.kind == TextureKind::Ps2 && entry.bpp == 4) {
            if (entry.swizzleMask & 1) indices = swizzlePs2Indices(indices, image.width, image.height);
            encodedRaster = packNibblesLoFirst(indices);
        } else {
            encodedRaster = entry.bpp == 4 ? packNibblesLoFirst(indices) : indices;
            if (entry.kind == TextureKind::Psp && entry.swizzleWidth) {
                encodedRaster = swizzlePspBytes(
                    encodedRaster.data(),
                    encodedRaster.size(),
                    image.width,
                    image.height,
                    1,
                    entry.bpp == 4 ? 2 : 1
                );
            }
        }
    }

    if (encodedRaster.size() != newBaseBytes) {
        errorMessage = "The converted replacement has the wrong amount of pixel data.";
        return false;
    }

    std::vector<uint8_t> newSegment;
    newSegment.reserve(encodedRaster.size() + rawPalette.size());
    newSegment.insert(newSegment.end(), encodedRaster.begin(), encodedRaster.end());
    newSegment.insert(newSegment.end(), rawPalette.begin(), rawPalette.end());

    uint32_t oldFileSize = uint32_t(dataBytes.size());
    int64_t delta = int64_t(newSegment.size()) - int64_t(oldSegmentBytes);
    std::vector<uint32_t> oldOffsetFields = collectKnownOffsetFields(dataBytes, entries);

    dataBytes.erase(dataBytes.begin() + entry.rasterOffset, dataBytes.begin() + oldEnd);
    dataBytes.insert(dataBytes.begin() + entry.rasterOffset, newSegment.begin(), newSegment.end());

    if (dataBytes.size() > 0xFFFFFFFFu) {
        errorMessage = "Replacement made the archive too large.";
        return false;
    }

    applyKnownOffsetShift(dataBytes, oldOffsetFields, oldEnd, delta, oldFileSize);

    // Keep the logical end at the relocation table, then regenerate exactly the
    // retail PS2 2048-byte sector padding.  This removes stale short alignment
    // tails while preserving the sector-padded standalone XTX form.
    padPs2StoriesXetToSectorBoundary(dataBytes);

    uint32_t shiftedHeaderOffset = shiftedFieldOffset(entry.textureHeaderOffset, oldEnd, delta);
    entry.textureHeaderOffset = shiftedHeaderOffset;
    if (!writeTextureHeaderDimensions(dataBytes, entry, image.width, image.height, entry.rasterOffset, errorMessage)) {
        return false;
    }

    if (!parse(loadedPlatform, errorMessage)) {
        return false;
    }

    return true;
}


struct StorylandPs2TextureBuildItem {
    std::string name;
    RgbaImage image;
    uint8_t bpp = 8;
};

static void alignVector16(std::vector<uint8_t>& bytes) {
    while ((bytes.size() & 15u) != 0u) bytes.push_back(0u);
}

static uint32_t packPs2RuntimeFlags(
    uint8_t widthPow2,
    uint8_t heightPow2,
    uint8_t bpp,
    uint8_t mipCount,
    uint8_t swizzleMask,
    uint8_t unknownBits = 0u
) {
    return
        (uint32_t(widthPow2) & 0x3Fu) |
        ((uint32_t(heightPow2) & 0x3Fu) << 6u) |
        ((uint32_t(bpp) & 0x3Fu) << 12u) |
        ((uint32_t(unknownBits) & 0x03u) << 18u) |
        ((uint32_t(mipCount) & 0x0Fu) << 20u) |
        ((uint32_t(swizzleMask) & 0xFFu) << 24u);
}

static bool decodePs2RuntimeFlags(
    uint32_t flags,
    uint8_t& widthPow2,
    uint8_t& heightPow2,
    uint8_t& bpp,
    uint8_t& mipCount,
    uint8_t& swizzleMask,
    uint8_t& unknownBits
) {
    widthPow2 = uint8_t(flags & 0x3Fu);
    heightPow2 = uint8_t((flags >> 6u) & 0x3Fu);
    bpp = uint8_t((flags >> 12u) & 0x3Fu);
    unknownBits = uint8_t((flags >> 18u) & 0x03u);
    mipCount = uint8_t((flags >> 20u) & 0x0Fu);
    swizzleMask = uint8_t((flags >> 24u) & 0xFFu);
    const int width = safePow2(widthPow2);
    const int height = safePow2(heightPow2);
    return dimensionsReasonable(width, height) && bppReasonablePs2(bpp);
}

static uint32_t defaultPs2Reserved1(int width, uint8_t bpp) {
    if (bpp == 8u) return 0x00250000u | uint32_t(width & 0xFFFF);
    if (bpp == 4u) return 0x00450000u | uint32_t((width / 2) & 0xFFFF);
    return 0u;
}

static bool pathUsesVcsXtxProfile(const std::wstring& sourcePath) {
    if (sourcePath.empty()) return false;
    std::wstring extension = std::filesystem::path(sourcePath).extension().wstring();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](wchar_t ch) {
        return wchar_t(std::towlower(ch));
    });
    return extension == L".xtx";
}

static void initializePs2RuntimeXetHeader(
    std::vector<uint8_t>& bytes,
    const std::vector<uint8_t>* sourceTemplate = nullptr,
    bool vcsXtxProfile = false
) {
    // 0x00..0x43 is the fixed collection prefix before the relocation table in
    // the retail empty VCS XTX. Non-empty dictionaries naturally align the first
    // raster to 0x50, but 0x44 itself is not part of a mandatory 0x50-byte
    // preface: the empty retail file starts its two relocation entries there.
    bytes.assign(0x44u, 0u);

    const bool usableTemplate =
        sourceTemplate != nullptr &&
        sourceTemplate->size() >= 0x44u &&
        (*sourceTemplate)[0] == 'x' &&
        (*sourceTemplate)[1] == 'e' &&
        (*sourceTemplate)[2] == 't';

    if (usableTemplate) {
        std::copy(sourceTemplate->begin(), sourceTemplate->begin() + 0x44u, bytes.begin());
    } else if (vcsXtxProfile) {
        // Exact opaque/header constants from the retail empty VCS XTX template.
        // 0x30/0x34 are intentionally 0xCCCCCCCC in retail; do not "clean" them
        // into invented runtime pointers.
        bytes[0] = 'x';
        bytes[1] = 'e';
        bytes[2] = 't';
        bytes[3] = 0;
        writeU32(bytes, 0x20u, 0x0000CC06u);
        writeU32(bytes, 0x24u, 0u);
        writeU32(bytes, 0x30u, 0xCCCCCCCCu);
        writeU32(bytes, 0x34u, 0xCCCCCCCCu);
        writeU32(bytes, 0x38u, 0u);
        writeU32(bytes, 0x3Cu, 0x001D3B1Cu);
        writeU32(bytes, 0x40u, 0x07070040u);
    } else {
        // Preserve the pre-existing Storyland/LCS-compatible profile for CHK/TEX
        // creation. Existing archives always use their own header as the template.
        bytes[0] = 'x';
        bytes[1] = 'e';
        bytes[2] = 't';
        bytes[3] = 0;
        writeU32(bytes, 0x20u, 0x00008606u);
        writeU32(bytes, 0x24u, 0u);
        writeU32(bytes, 0x30u, 0x00000001u);
        writeU32(bytes, 0x34u, 0x0012FD70u);
        writeU32(bytes, 0x38u, 0x000003B5u);
        writeU32(bytes, 0x3Cu, 0x0012FDB8u);
    }

    // These fields are structural and are rebuilt below. Opaque profile words
    // outside these ranges are intentionally preserved verbatim.
    writeU32(bytes, 0x08u, 0u);
    writeU32(bytes, 0x0Cu, 0u);
    writeU32(bytes, 0x10u, 0u);
    writeU32(bytes, 0x14u, 0u);
    writeU32(bytes, 0x18u, 0u);
    writeU32(bytes, 0x28u, 0x28u);
    writeU32(bytes, 0x2Cu, 0x28u);
}

static void normalizePs2SerializedHeaderForRuntime(std::vector<uint8_t>& headerBytes) {
    if (headerBytes.size() != 16u) return;

    uint32_t flags = readU32(headerBytes, 0x0Cu);
    uint8_t widthPow2 = 0;
    uint8_t heightPow2 = 0;
    uint8_t bpp = 0;
    uint8_t mipCount = 0;
    uint8_t swizzleMask = 0;
    uint8_t unknownBits = 0;

    if (decodePs2RuntimeFlags(flags, widthPow2, heightPow2, bpp, mipCount, swizzleMask, unknownBits)) {
        return;
    }

    widthPow2 = uint8_t((flags >> 26u) & 0x3Fu);
    heightPow2 = uint8_t((flags >> 20u) & 0x3Fu);
    bpp = uint8_t((flags >> 14u) & 0x3Fu);
    unknownBits = uint8_t((flags >> 12u) & 0x03u);
    mipCount = uint8_t((flags >> 8u) & 0x0Fu);
    swizzleMask = uint8_t(flags & 0xFFu);

    const int width = safePow2(widthPow2);
    const int height = safePow2(heightPow2);
    if (!dimensionsReasonable(width, height) || !bppReasonablePs2(bpp)) return;

    writeU32(
        headerBytes,
        0x0Cu,
        packPs2RuntimeFlags(widthPow2, heightPow2, bpp, mipCount, swizzleMask, unknownBits));
}

static bool encodeCanonicalPs2Texture(
    const StorylandPs2TextureBuildItem& item,
    std::vector<uint8_t>& rasterOut,
    std::vector<uint8_t>& paletteOut,
    std::string& errorMessage
) {
    rasterOut.clear();
    paletteOut.clear();
    if (!isPowerOfTwoInt(item.image.width) || !isPowerOfTwoInt(item.image.height)) {
        errorMessage = "The texture width and height must each be 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048 or 4096 pixels.";
        return false;
    }
    if (item.image.rgba.size() != size_t(item.image.width) * size_t(item.image.height) * 4u) {
        errorMessage = "The texture has the wrong amount of pixel data.";
        return false;
    }
    if (item.bpp != 4u && item.bpp != 8u && item.bpp != 16u && item.bpp != 32u) {
        errorMessage = "Choose 4-bit, 8-bit, 16-bit or 32-bit color for the PS2 texture.";
        return false;
    }

    const size_t pixelCount = size_t(item.image.width) * size_t(item.image.height);
    if (item.bpp == 32u) {
        rasterOut = item.image.rgba;
        for (size_t i = 0; i < pixelCount; ++i) {
            rasterOut[i * 4u + 3u] = uint8_t(std::min(128, int(rasterOut[i * 4u + 3u]) * 128 / 255));
        }
        return true;
    }
    if (item.bpp == 16u) {
        rasterOut.assign(pixelCount * 2u, 0u);
        for (size_t i = 0; i < pixelCount; ++i) {
            const uint8_t r = item.image.rgba[i * 4u + 0u];
            const uint8_t g = item.image.rgba[i * 4u + 1u];
            const uint8_t b = item.image.rgba[i * 4u + 2u];
            const uint8_t a = item.image.rgba[i * 4u + 3u];
            const uint16_t v = uint16_t((r * 31 / 255) | ((g * 31 / 255) << 5) | ((b * 31 / 255) << 10) | (a >= 128 ? 0x8000 : 0));
            rasterOut[i * 2u + 0u] = uint8_t(v & 0xFFu);
            rasterOut[i * 2u + 1u] = uint8_t(v >> 8u);
        }
        return true;
    }

    const int paletteEntries = item.bpp == 4u ? 16 : 256;
    paletteOut = buildPaletteFromReplacementImage(item.image, paletteEntries, true);
    const std::vector<uint8_t> matchingPalette = paletteForReplacementMatching(paletteOut, true);
    std::vector<uint8_t> indices(pixelCount, 0u);
    for (size_t i = 0; i < pixelCount; ++i) {
        indices[i] = uint8_t(nearestPaletteIndex(
            matchingPalette,
            paletteEntries,
            item.image.rgba[i * 4u + 0u], item.image.rgba[i * 4u + 1u],
            item.image.rgba[i * 4u + 2u], item.image.rgba[i * 4u + 3u]));
    }

    // New Storyland dictionaries deliberately use linear PS2 rasters. The Rsl
    // header swizzle mask is zero, so the runtime must not apply the PS2 swizzle
    // path. This avoids pretending the 8-bit page-address function is also a
    // correct 4-bit nibble swizzler. 8-bit CLUT lane order is still converted
    // because that is independent of raster swizzling.
    if (item.bpp == 8u) {
        indices = inverseConvertClutPs2(indices);
        rasterOut = std::move(indices);
    } else {
        rasterOut = packNibblesLoFirst(indices);
    }
    return true;
}

static bool buildCanonicalPs2Xet(
    const std::vector<StorylandPs2TextureBuildItem>& items,
    std::vector<uint8_t>& bytesOut,
    std::string& errorMessage,
    bool vcsXtxProfile = false
) {
    if (items.size() > 4096u) {
        errorMessage = "This Leeds texture archive contains too many textures.";
        return false;
    }

    initializePs2RuntimeXetHeader(bytesOut, nullptr, vcsXtxProfile);

    if (items.empty()) {
        const uint32_t relocationOffset = uint32_t(bytesOut.size());
        bytesOut.resize(bytesOut.size() + 8u, 0u);
        writeU32(bytesOut, relocationOffset + 0u, 0x28u);
        writeU32(bytesOut, relocationOffset + 4u, 0x2Cu);
        writeU32(bytesOut, 0x08u, uint32_t(bytesOut.size()));
        writeU32(bytesOut, 0x0Cu, relocationOffset);
        writeU32(bytesOut, 0x10u, relocationOffset);
        writeU32(bytesOut, 0x14u, 2u);
        writeU32(bytesOut, 0x18u, 0u);
        constexpr size_t kPs2SectorSize = 2048u;
        bytesOut.resize(kPs2SectorSize, 0u);
        return true;
    }

    struct BuiltMeta {
        uint32_t raster = 0;
        uint32_t header = 0;
        uint32_t base = 0;
        uint8_t bpp = 0;
        int width = 0;
        int height = 0;
        std::string name;
    };
    std::vector<BuiltMeta> meta(items.size());

    for (size_t i = 0; i < items.size(); ++i) {
        std::vector<uint8_t> raster;
        std::vector<uint8_t> palette;
        if (!encodeCanonicalPs2Texture(items[i], raster, palette, errorMessage)) return false;
        alignVector16(bytesOut);
        meta[i].raster = uint32_t(bytesOut.size());
        meta[i].bpp = items[i].bpp;
        meta[i].width = items[i].image.width;
        meta[i].height = items[i].image.height;
        meta[i].name = items[i].name;
        bytesOut.insert(bytesOut.end(), raster.begin(), raster.end());
        bytesOut.insert(bytesOut.end(), palette.begin(), palette.end());
    }

    alignVector16(bytesOut);
    for (size_t i = 0; i < items.size(); ++i) {
        meta[i].base = uint32_t(bytesOut.size());
        bytesOut.resize(bytesOut.size() + 0x60u, 0u);
    }

    alignVector16(bytesOut);
    for (size_t i = 0; i < items.size(); ++i) {
        meta[i].header = uint32_t(bytesOut.size());
        bytesOut.resize(bytesOut.size() + 16u, 0u);
        writeU32(bytesOut, meta[i].header + 0x00u, 0u);
        writeU32(bytesOut, meta[i].header + 0x04u, defaultPs2Reserved1(meta[i].width, meta[i].bpp));
        writeU32(bytesOut, meta[i].header + 0x08u, meta[i].raster);
        const uint8_t widthPow2 = log2ExactInt(meta[i].width);
        const uint8_t heightPow2 = log2ExactInt(meta[i].height);
        writeU32(
            bytesOut,
            meta[i].header + 0x0Cu,
            packPs2RuntimeFlags(widthPow2, heightPow2, meta[i].bpp, 1u, 0u, 0u));
    }

    // Retail Leeds intrusive-list skeleton.
    writeU32(bytesOut, 0x28u, meta.back().base + 8u);   // tail
    writeU32(bytesOut, 0x2Cu, meta.front().base + 8u);  // head
    for (size_t i = 0; i < items.size(); ++i) {
        const uint32_t base = meta[i].base;
        const uint32_t previousSlot = i == 0u ? 0x28u : meta[i - 1u].base + 8u;
        const uint32_t nextSlot = i + 1u == items.size() ? 0x28u : meta[i + 1u].base + 8u;
        writeU32(bytesOut, base + 0x00u, meta[i].header);
        writeU32(bytesOut, base + 0x04u, 0x20u);
        writeU32(bytesOut, base + 0x08u, previousSlot);
        writeU32(bytesOut, base + 0x0Cu, nextSlot);
        const std::string safeName = meta[i].name.empty() ? ("texture_" + std::to_string(i)) : meta[i].name;
        const size_t copyCount = std::min<size_t>(63u, safeName.size());
        std::copy(safeName.begin(), safeName.begin() + copyCount, bytesOut.begin() + base + 0x10u);
        // Retail VCS Rsl texture node tail. This 0x10-byte region is part of the
        // 0x60-byte runtime object and must not be occupied by the next node.
        writeU32(bytesOut, base + 0x50u, 1u);
        writeU32(bytesOut, base + 0x54u, 0u);
        writeU32(bytesOut, base + 0x58u, 0u);
        writeU32(bytesOut, base + 0x5Cu, 0u);
    }

    alignVector16(bytesOut);
    const uint32_t relocationOffset = uint32_t(bytesOut.size());
    std::vector<uint32_t> relocations = {0x28u, 0x2Cu};
    for (const BuiltMeta& item : meta) {
        relocations.push_back(item.base + 0x00u);
        relocations.push_back(item.base + 0x04u);
        relocations.push_back(item.base + 0x08u);
        relocations.push_back(item.base + 0x0Cu);
    }
    for (const BuiltMeta& item : meta) relocations.push_back(item.header + 0x08u);
    for (uint32_t relocation : relocations) {
        const size_t oldSize = bytesOut.size();
        bytesOut.resize(oldSize + 4u);
        writeU32(bytesOut, oldSize, relocation);
    }

    writeU32(bytesOut, 0x08u, uint32_t(bytesOut.size()));
    writeU32(bytesOut, 0x0Cu, relocationOffset);
    writeU32(bytesOut, 0x10u, relocationOffset);
    writeU32(bytesOut, 0x14u, uint32_t(relocations.size()));
    writeU32(bytesOut, 0x18u, 0u);

    // Header +0x08 remains the logical end of the relocation table. Retail
    // standalone PS2 XTX files are then physically padded to a 2048-byte sector.
    const uint32_t logicalEnd = uint32_t(bytesOut.size());
    writeU32(bytesOut, 0x08u, logicalEnd);
    constexpr size_t kPs2SectorSize = 2048u;
    const size_t paddedSize =
        (size_t(logicalEnd) + (kPs2SectorSize - 1u)) & ~(kPs2SectorSize - 1u);
    bytesOut.resize(paddedSize, 0u);
    return true;
}

struct StorylandPs2RawBuildItem {
    std::string name;
    std::vector<uint8_t> headerBytes;
    std::vector<uint8_t> rasterBlock;
};

static bool collectRawPs2BuildItems(
    const std::vector<uint8_t>& source,
    const std::vector<LeedsTextureEntry>& sourceEntries,
    std::vector<StorylandPs2RawBuildItem>& itemsOut,
    std::string& errorMessage
) {
    itemsOut.clear();
    itemsOut.reserve(sourceEntries.size());
    for (const LeedsTextureEntry& e : sourceEntries) {
        if (e.kind != TextureKind::Ps2) {
            errorMessage = "Editing textures while keeping their original file data is supported only for PS2 Leeds XTX and CHK files.";
            return false;
        }
        if (e.textureHeaderOffset + 16u > source.size() || e.rasterOffset >= source.size() || e.blockSize == 0u ||
            uint64_t(e.rasterOffset) + uint64_t(e.blockSize) > uint64_t(source.size())) {
            errorMessage = "A PS2 texture header or pixel data points outside the file.";
            return false;
        }
        StorylandPs2RawBuildItem item;
        item.name = e.name;
        item.headerBytes.assign(source.begin() + e.textureHeaderOffset, source.begin() + e.textureHeaderOffset + 16u);
        if(readU32(source,e.textureHeaderOffset)==e.rasterOffset) {
            item.headerBytes.assign(16,0);
            writeU32(item.headerBytes,4,defaultPs2Reserved1(e.width,e.bpp));
            writeU32(item.headerBytes,8,e.rasterOffset);
            writeU32(item.headerBytes,12,e.flags);
        }
        item.rasterBlock.assign(source.begin() + e.rasterOffset, source.begin() + e.rasterOffset + e.blockSize);
        itemsOut.push_back(std::move(item));
    }
    return true;
}

static bool buildPs2XetPreservingRawTextureData(
    const std::vector<StorylandPs2RawBuildItem>& items,
    std::vector<uint8_t>& bytesOut,
    std::string& errorMessage,
    const std::vector<uint8_t>* sourceTemplate = nullptr
) {
    if (items.size() > 4096u) {
        errorMessage = "This Leeds texture archive contains too many textures.";
        return false;
    }

    initializePs2RuntimeXetHeader(
        bytesOut,
        sourceTemplate,
        sourceTemplate != nullptr && sourceTemplate->size() >= 0x24u &&
            readU32(*sourceTemplate, 0x20u) == 0x0000CC06u);

    if (items.empty()) {
        const uint32_t relocationOffset = uint32_t(bytesOut.size());
        bytesOut.resize(bytesOut.size() + 8u, 0u);
        writeU32(bytesOut, relocationOffset + 0u, 0x28u);
        writeU32(bytesOut, relocationOffset + 4u, 0x2Cu);
        writeU32(bytesOut, 0x08u, uint32_t(bytesOut.size()));
        writeU32(bytesOut, 0x0Cu, relocationOffset);
        writeU32(bytesOut, 0x10u, relocationOffset);
        writeU32(bytesOut, 0x14u, 2u);
        writeU32(bytesOut, 0x18u, 0u);
        constexpr size_t kPs2SectorSize = 2048u;
        bytesOut.resize(kPs2SectorSize, 0u);
        return true;
    }

    struct Meta {
        uint32_t raster = 0;
        uint32_t header = 0;
        uint32_t base = 0;
    };
    std::vector<Meta> meta(items.size());

    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].headerBytes.size() != 16u || items[i].rasterBlock.empty()) {
            errorMessage = "The saved PS2 texture data is incomplete.";
            return false;
        }
        alignVector16(bytesOut);
        meta[i].raster = uint32_t(bytesOut.size());
        bytesOut.insert(bytesOut.end(), items[i].rasterBlock.begin(), items[i].rasterBlock.end());
    }

    alignVector16(bytesOut);
    for (size_t i = 0; i < items.size(); ++i) {
        meta[i].base = uint32_t(bytesOut.size());
        bytesOut.resize(bytesOut.size() + 0x60u, 0u);
    }

    alignVector16(bytesOut);
    for (size_t i = 0; i < items.size(); ++i) {
        meta[i].header = uint32_t(bytesOut.size());
        std::vector<uint8_t> runtimeHeader = items[i].headerBytes;
        normalizePs2SerializedHeaderForRuntime(runtimeHeader);
        bytesOut.insert(bytesOut.end(), runtimeHeader.begin(), runtimeHeader.end());
        writeU32(bytesOut, meta[i].header + 0x08u, meta[i].raster);
    }

    // Retail Leeds intrusive-list skeleton.
    writeU32(bytesOut, 0x28u, meta.back().base + 8u);   // tail
    writeU32(bytesOut, 0x2Cu, meta.front().base + 8u);  // head
    for (size_t i = 0; i < items.size(); ++i) {
        const uint32_t base = meta[i].base;
        writeU32(bytesOut, base + 0x00u, meta[i].header);
        writeU32(bytesOut, base + 0x04u, 0x20u);
        writeU32(bytesOut, base + 0x08u, i == 0u ? 0x28u : meta[i - 1u].base + 8u);
        writeU32(bytesOut, base + 0x0Cu, i + 1u == items.size() ? 0x28u : meta[i + 1u].base + 8u);
        const std::string safeName = items[i].name.empty() ? ("texture_" + std::to_string(i)) : items[i].name;
        const size_t copyCount = std::min<size_t>(63u, safeName.size());
        std::copy(safeName.begin(), safeName.begin() + copyCount, bytesOut.begin() + base + 0x10u);
        // Retail VCS Rsl texture node tail. This 0x10-byte region is part of the
        // 0x60-byte runtime object and must not be occupied by the next node.
        writeU32(bytesOut, base + 0x50u, 1u);
        writeU32(bytesOut, base + 0x54u, 0u);
        writeU32(bytesOut, base + 0x58u, 0u);
        writeU32(bytesOut, base + 0x5Cu, 0u);
    }

    alignVector16(bytesOut);
    const uint32_t relocationOffset = uint32_t(bytesOut.size());
    std::vector<uint32_t> relocations = {0x28u, 0x2Cu};
    for (const Meta& item : meta) {
        relocations.push_back(item.base + 0x00u);
        relocations.push_back(item.base + 0x04u);
        relocations.push_back(item.base + 0x08u);
        relocations.push_back(item.base + 0x0Cu);
    }
    for (const Meta& item : meta) relocations.push_back(item.header + 0x08u);
    for (uint32_t relocation : relocations) {
        const size_t oldSize = bytesOut.size();
        bytesOut.resize(oldSize + 4u);
        writeU32(bytesOut, oldSize, relocation);
    }

    writeU32(bytesOut, 0x08u, uint32_t(bytesOut.size()));
    writeU32(bytesOut, 0x0Cu, relocationOffset);
    writeU32(bytesOut, 0x10u, relocationOffset);
    writeU32(bytesOut, 0x14u, uint32_t(relocations.size()));
    writeU32(bytesOut, 0x18u, 0u);

    // Header +0x08 remains the logical end of the relocation table. Retail
    // standalone PS2 XTX files are then physically padded to a 2048-byte sector.
    const uint32_t logicalEnd = uint32_t(bytesOut.size());
    writeU32(bytesOut, 0x08u, logicalEnd);
    constexpr size_t kPs2SectorSize = 2048u;
    const size_t paddedSize =
        (size_t(logicalEnd) + (kPs2SectorSize - 1u)) & ~(kPs2SectorSize - 1u);
    bytesOut.resize(paddedSize, 0u);
    return true;
}

bool LeedsTextureArchive::normalizePs2RuntimeLayout(std::string& report, std::string& errorMessage) {
    report.clear();
    if (entries.empty()) {
        errorMessage = "The archive has no PS2 textures to rebuild.";
        return false;
    }
    for (const LeedsTextureEntry& entry : entries) {
        if (entry.kind != TextureKind::Ps2) {
            errorMessage = "Rebuilding textures in the format the game requires is supported only for PS2 Leeds texture archives.";
            return false;
        }
    }

    std::vector<StorylandPs2RawBuildItem> items;
    if (!collectRawPs2BuildItems(dataBytes, entries, items, errorMessage)) return false;
    if (items.size() != entries.size()) {
        errorMessage = "The rebuilt PS2 XTX texture list no longer matches the original.";
        return false;
    }

    // IMPORTANT: never decide whether a header is already runtime-safe by trying
    // to decode the raw flag DWORD in isolation. Some old editor/high-bit flag
    // values can accidentally look plausible under the runtime low/middle-bit
    // decoder. The parsed LeedsTextureEntry is the semantic source of truth.
    //
    // Re-emit every serialized header from those semantics. This is the core
    // fix for the class of 'Storyland opens it, PS2 crashes on it' XTX files.
    for (size_t i = 0; i < items.size(); ++i) {
        StorylandPs2RawBuildItem& item = items[i];
        const LeedsTextureEntry& entry = entries[i];
        if (item.headerBytes.size() != 16u) {
            errorMessage = "The PS2 XTX contains an incomplete texture header.";
            return false;
        }

        writeU32(item.headerBytes, 0x00u, entry.reserved0);

        uint32_t transfer = entry.reserved1;
        // Preserve non-zero retail transfer metadata exactly. This field is not a
        // deterministic BPP/width encoding: retail VCS player textures demonstrate
        // 4bpp entries using the 0x0025xxxx family. Only repair the old Storyland
        // zero-value bug when normalizing a broken archive.
        if (transfer == 0u) {
            transfer = defaultPs2Reserved1(entry.width, entry.bpp);
        }
        writeU32(item.headerBytes, 0x04u, transfer);

        // +0x08 is rebuilt later from the actual raster position.
        writeU32(
            item.headerBytes,
            0x0Cu,
            packPs2RuntimeFlags(
                entry.widthPow2,
                entry.heightPow2,
                entry.bpp,
                entry.mipCount,
                entry.swizzleMask,
                0u));
    }

    std::vector<uint8_t> rebuilt;
    if (!buildPs2XetPreservingRawTextureData(items, rebuilt, errorMessage, &dataBytes)) return false;

    LeedsTextureArchive trial;
    if (!trial.loadFromMemory(rebuilt, LeedsPlatform::Ps2, errorMessage, path)) return false;


    std::string validationReport;
    if (!trial.validateStructure(validationReport, errorMessage)) return false;

    dataBytes = std::move(rebuilt);
    loadedPlatform = LeedsPlatform::Ps2;
    if (!parse(loadedPlatform, errorMessage)) return false;

    std::ostringstream stream;
    stream << "Normalized PS2 Stories XTX runtime layout.\n";
    stream << "Runtime preface: 0x50 bytes.\n";
    stream << "Serialized texture flags: Leeds PS2 runtime bit layout.\n";
    stream << "Object ordering: raster data, 0x60-byte linked texture nodes, texture headers, relocation table.\n";
    stream << "Runtime node tail: +0x50={1,0,0,0}; 0x50-byte legacy node packing rejected.\n";
    stream << "Runtime list: +0x2C head, +0x28 tail, node +0x08 previous, node +0x0C next.\n";
    stream << validationReport;
    report = stream.str();
    errorMessage.clear();
    return true;
}


static bool validPspTextureName(const std::string& name, bool allowEmpty = false) {
    return (allowEmpty || !name.empty()) && name.size() <= 31u &&
        std::all_of(name.begin(), name.end(), [](unsigned char c) {
            return c >= 32u && c < 127u && c != '/' && c != '\\';
        });
}

static bool collectPspRawTextures(const std::vector<uint8_t>& bytes,
    const std::vector<LeedsTextureEntry>& entries, std::vector<PspRawTextureItem>& items,
    std::string& error) {
    items.clear();
    for (const auto& entry : entries) {
        StorylandPspTextureLayout layout;
        if (entry.kind != TextureKind::Psp ||
            !checkedTextureRange(entry.containerBase, 0x54u, bytes.size()) ||
            !checkedTextureRange(entry.textureHeaderOffset, 16u, bytes.size()) ||
            !storylandResolvePspNativeTextureLayout(entry.rasterOffset, entry.widthPow2,
                entry.heightPow2, entry.bpp, entry.mipCount, entry.swizzleWidth,
                entry.flags, size_t(entry.rasterOffset) + entry.blockSize, layout) ||
            !checkedTextureRange(entry.rasterOffset, layout.storageBytes, bytes.size())) {
            error = "Cannot preserve invalid PSP raster: " + entry.name;
            return false;
        }
        PspRawTextureItem item;
        item.name = entry.name;
        item.mask = readCString(bytes, entry.containerBase + 0x30u, 32u);
        item.header.assign(bytes.begin() + entry.textureHeaderOffset,
            bytes.begin() + entry.textureHeaderOffset + 16u);
        item.raster.assign(bytes.begin() + entry.rasterOffset,
            bytes.begin() + entry.rasterOffset + layout.storageBytes);
        items.push_back(std::move(item));
    }
    return true;
}

static bool encodePspRawTexture(const std::string& name, const RgbaImage& image,
    uint8_t bpp, PspRawTextureItem& item, std::string& error,
    const PspRawTextureItem* original) {
    if (!validPspTextureName(name)) {
        error = "PSP texture names must be 1 to 31 printable ASCII characters without a path.";
        return false;
    }
    if (image.width < 4 || image.height < 4 || image.width > 512 || image.height > 512 ||
        !isPowerOfTwoInt(image.width) || !isPowerOfTwoInt(image.height) ||
        (bpp != 4u && bpp != 8u && bpp != 16u && bpp != 32u) ||
        image.rgba.size() != size_t(image.width) * size_t(image.height) * 4u) {
        error = "PSP textures need power-of-two sizes from 4 to 512 and 4, 8, 16 or 32 bits per pixel.";
        return false;
    }
    const auto widthLog = log2ExactInt(image.width), heightLog = log2ExactInt(image.height);
    const size_t levels = 1u + image.mipLevels.size();
    if (levels > std::min<size_t>(8u, size_t(std::min(widthLog, heightLog)) + 1u)) {
        error = "This PSP texture has too many smaller image levels.";
        return false;
    }
    const bool preserveFormat = original && original->header.size() == 16u && original->header[12] == bpp;
    uint16_t formatFlags = bpp == 4u ? 0x4500u : bpp == 8u ? 0x2500u : bpp == 16u ? 0x0100u : 0x0500u;
    if (preserveFormat) formatFlags = readU16(original->header, 14u);
    size_t pitch = std::max<size_t>(16u, (size_t(image.width) * bpp + 7u) / 8u);
    if (preserveFormat && original->header[10] == widthLog && original->header[11] == heightLog)
        pitch = readU16(original->header, 8u);
    const uint8_t mipFlags = uint8_t(levels | (image.pspClampU ? 0x40u : 0u) | (image.pspClampV ? 0x80u : 0u));
    StorylandPspTextureLayout layout;
    if (!storylandResolvePspNativeTextureLayout(0u, widthLog, heightLog, bpp, mipFlags, pitch,
            formatFlags, std::numeric_limits<size_t>::max(), layout)) {
        error = "The PSP texture's saved image settings are not supported.";
        return false;
    }
    const auto pack5551 = [](const uint8_t* rgba) {
        return uint16_t((rgba[0] * 31u + 127u) / 255u) |
            uint16_t(((rgba[1] * 31u + 127u) / 255u) << 5u) |
            uint16_t(((rgba[2] * 31u + 127u) / 255u) << 10u) |
            uint16_t(rgba[3] >= 128u ? 0x8000u : 0u);
    };
    RgbaImage combined;
    if (bpp <= 8u) combined.rgba = image.rgba;
    for (size_t level = 1; level < levels; ++level) {
        const auto& mip = image.mipLevels[level - 1u];
        if (mip.width != std::max(1, image.width >> level) ||
            mip.height != std::max(1, image.height >> level) ||
            mip.rgba.size() != size_t(mip.width) * size_t(mip.height) * 4u) {
            error = "A smaller image level has the wrong size.";
            return false;
        }
        if (bpp <= 8u) combined.rgba.insert(combined.rgba.end(), mip.rgba.begin(), mip.rgba.end());
    }
    std::vector<uint8_t> palette;
    if (bpp <= 8u) {
        if (layout.paletteFormat == 1u) {
            for (size_t offset = 0; offset < combined.rgba.size(); offset += 4u) {
                const auto color = storylandPspDecodeColor(pack5551(combined.rgba.data() + offset), 1u);
                std::copy(color.begin(), color.end(), combined.rgba.begin() + offset);
            }
        }
        const int count = bpp == 4u ? 16 : 256;
        std::set<uint32_t> unique;
        for (size_t offset = 0; offset < combined.rgba.size(); offset += 4u)
            unique.insert(readU32(combined.rgba, offset));
        if (unique.size() <= size_t(count)) {
            palette.assign(size_t(count) * 4u, 0u);
            size_t offset = 0;
            for (uint32_t color : unique) {
                writeU32(palette, offset, color);
                offset += 4u;
            }
        } else {
            combined.width = int(combined.rgba.size() / 4u);
            combined.height = 1;
            palette = buildPaletteFromReplacementImage(combined, count, false);
        }
        if (layout.paletteFormat == 1u) {
            for (size_t offset = 0; offset < palette.size(); offset += 4u) {
                const auto color = storylandPspDecodeColor(pack5551(palette.data() + offset), 1u);
                std::copy(color.begin(), color.end(), palette.begin() + offset);
            }
        }
    }
    item = original ? *original : PspRawTextureItem{};
    item.name = name;
    if (item.header.size() != 16u) item.header.assign(16u, 0u);
    writeU16Le(item.header, 8u, uint16_t(pitch));
    item.header[10] = widthLog;
    item.header[11] = heightLog;
    item.header[12] = bpp;
    item.header[13] = mipFlags;
    writeU16Le(item.header, 14u, formatFlags);
    item.raster.assign(layout.storageBytes, 0u);
    std::vector<uint8_t> assigned(layout.storageBytes, 0u);
    const auto storeByte = [&](size_t offset, uint8_t value, uint8_t mask = 0xFFu) {
        if (offset >= item.raster.size()) {
            error = "A smaller image level extends past this PSP texture.";
            return false;
        }
        if (((item.raster[offset] ^ value) & assigned[offset] & mask) != 0u) {
            error = "These image levels share bytes in the PSP file and cannot store this edit.";
            return false;
        }
        item.raster[offset] = uint8_t((item.raster[offset] & ~mask) | (value & mask));
        assigned[offset] |= mask;
        return true;
    };
    for (size_t index = 0; index < palette.size() / 4u; ++index) {
        if (layout.paletteFormat == 1u) {
            const uint16_t value = pack5551(palette.data() + index * 4u);
            if (!storeByte(layout.paletteOffset + index * 2u, uint8_t(value)) ||
                !storeByte(layout.paletteOffset + index * 2u + 1u, uint8_t(value >> 8u))) return false;
        } else {
            for (size_t channel = 0; channel < 4u; ++channel)
                if (!storeByte(layout.paletteOffset + index * 4u + channel, palette[index * 4u + channel])) return false;
        }
    }
    size_t base = 0u;
    for (size_t level = 0; level < levels; ++level) {
        const int width = std::max(1, image.width >> level);
        const int height = std::max(1, image.height >> level);
        const size_t rowPitch = std::max<size_t>(16u, pitch >> level);
        const auto& rgba = level == 0 ? image.rgba : image.mipLevels[level - 1u].rgba;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const size_t byteX = size_t(x) * bpp / 8u;
                const size_t destination = base + size_t(y / 8) * rowPitch * 8u +
                    (byteX / 16u) * 128u + size_t(y % 8) * 16u + byteX % 16u;
                const auto* color = rgba.data() + (size_t(y) * size_t(width) + size_t(x)) * 4u;
                if (bpp == 32u) {
                    for (size_t channel = 0; channel < 4u; ++channel)
                        if (!storeByte(destination + channel, color[channel])) return false;
                } else if (bpp == 16u) {
                    const uint16_t packed = pack5551(color);
                    if (!storeByte(destination, uint8_t(packed)) ||
                        !storeByte(destination + 1u, uint8_t(packed >> 8u))) return false;
                } else {
                    std::array<uint8_t, 4> quantized;
                    if (layout.paletteFormat == 1u) {
                        quantized = storylandPspDecodeColor(pack5551(color), 1u);
                        color = quantized.data();
                    }
                    const uint8_t index = uint8_t(nearestPaletteIndex(palette, bpp == 4u ? 16 : 256,
                        color[0], color[1], color[2], color[3]));
                    if (bpp == 4u) {
                        const unsigned shift = (unsigned(x) & 1u) * 4u;
                        if (!storeByte(destination, uint8_t(index << shift), uint8_t(15u << shift))) return false;
                    } else if (!storeByte(destination, index)) return false;
                }
            }
        }
        base += rowPitch * size_t(height);
    }
    return true;
}

static bool buildPspXet(const std::vector<PspRawTextureItem>& items,
    std::vector<uint8_t>& bytes, std::string& error) {
    if (items.size() > 4096u) { error = "Too many PSP textures."; return false; }
    bytes.assign(0x30u, 0u);
    bytes[0] = 'x'; bytes[1] = 'e'; bytes[2] = 't';
    writeU32(bytes, 0x20u, 0x0106u);
    writeU32(bytes, 0x28u, 0x28u); writeU32(bytes, 0x2Cu, 0x28u);
    std::vector<uint32_t> nodes, relocations{0x28u, 0x2Cu};
    for (const auto& item : items) {
        if (!validPspTextureName(item.name) || !validPspTextureName(item.mask, true) ||
            item.header.size() != 16u || item.raster.empty() ||
            uint64_t(bytes.size()) + item.raster.size() + 0x1000u > UINT32_MAX) {
            error = "Invalid or oversized PSP texture: " + item.name; return false;
        }
        bytes.resize((bytes.size() + 15u) & ~size_t(15u), 0u);
        const uint32_t raster = uint32_t(bytes.size());
        bytes.insert(bytes.end(), item.raster.begin(), item.raster.end());
        bytes.resize((bytes.size() + 3u) & ~size_t(3u), 0u);
        const uint32_t header = uint32_t(bytes.size());
        bytes.insert(bytes.end(), item.header.begin(), item.header.end());
        writeU32(bytes, header + 4u, raster);
        const uint32_t node = uint32_t(bytes.size());
        nodes.push_back(node);
        bytes.resize(bytes.size() + 0x54u, 0u);
        writeU32(bytes, node, header); writeU32(bytes, node + 4u, 0x20u);
        writeU32(bytes, node + 0x50u, 1u); // Native texture reference count.
        std::copy(item.name.begin(), item.name.end(), bytes.begin() + node + 0x10u);
        std::copy(item.mask.begin(), item.mask.end(), bytes.begin() + node + 0x30u);
        relocations.insert(relocations.end(), {node, node + 4u, node + 8u, node + 12u, header + 4u});
    }
    if (!nodes.empty()) {
        writeU32(bytes, 0x28u, nodes.back() + 8u); writeU32(bytes, 0x2Cu, nodes.front() + 8u);
        for (size_t i = 0; i < nodes.size(); ++i) {
            writeU32(bytes, nodes[i] + 8u, i ? nodes[i - 1u] + 8u : 0x28u);
            writeU32(bytes, nodes[i] + 12u, i + 1u < nodes.size() ? nodes[i + 1u] + 8u : 0x28u);
        }
    }
    const uint32_t relocationOffset = uint32_t(bytes.size());
    for (uint32_t field : relocations) { bytes.resize(bytes.size() + 4u); writeU32(bytes, bytes.size() - 4u, field); }
    writeU32(bytes, 8u, uint32_t(bytes.size()));
    writeU32(bytes, 12u, relocationOffset); writeU32(bytes, 16u, relocationOffset);
    writeU32(bytes, 20u, uint32_t(relocations.size()));
    bytes.resize((bytes.size() + 2047u) & ~size_t(2047u), 0u);
    return true;
}

static bool commitPspTextures(LeedsTextureArchive& archive, const std::vector<PspRawTextureItem>& items,
    const std::wstring& path, std::string& error) {
    std::vector<uint8_t> bytes;
    if (!buildPspXet(items, bytes, error)) return false;
    LeedsTextureArchive trial;
    std::string report;
    if (!trial.loadFromMemory(bytes, LeedsPlatform::Psp, error, path) ||
        trial.textures().size() != items.size() || !trial.validateStructure(report, error)) {
        if (error.empty()) error = "PSP texture archive failed read-back verification.";
        return false;
    }
    archive = std::move(trial);
    return true;
}

bool LeedsTextureArchive::isNativePspDictionary() const {
    if (dataBytes.size() < 0x30u || readU32(dataBytes, 0u) != 0x00746578u) return false;
    const uint32_t marker = readU32(dataBytes, 0x20u);
    return (marker == 0x0106u || marker == 0xCC06u) &&
        (entries.empty() ? loadedPlatform == LeedsPlatform::Psp :
            std::all_of(entries.begin(), entries.end(), [](const LeedsTextureEntry& entry) {
                return entry.kind == TextureKind::Psp;
            }));
}

bool LeedsTextureArchive::createEmptyPsp(const std::wstring& virtualPath, std::string& errorMessage) {
    return commitPspTextures(*this, {}, virtualPath, errorMessage);
}

bool LeedsTextureArchive::convertToPsp(LeedsTextureArchive& output, std::string& errorMessage) const {
    if (isNativePspDictionary()) { output = *this; return true; }
    if (dataBytes.size() < 0x30u || readU32(dataBytes, 0u) != 0x00746578u ||
        !isPs2StoriesXetRuntimeMarker(readU32(dataBytes, 0x20u))) {
        errorMessage = "Only native Stories PS2 dictionaries can be converted to PSP here."; return false;
    }
    std::vector<PspRawTextureItem> items;
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        RgbaImage image;
        if (entry.kind != TextureKind::Ps2 || !decodeTexture(i, image, errorMessage)) return false;
        // Refuse to discard authored levels silently if the source decoder did not return them.
        if (std::max<unsigned>(1u, entry.mipCount) != 1u + image.mipLevels.size()) {
            errorMessage = "Cannot convert all original mip levels of " + entry.name + "."; return false;
        }
        PspRawTextureItem item;
        if (!encodePspRawTexture(entry.name, image, entry.bpp, item, errorMessage)) return false;
        if (checkedTextureRange(entry.containerBase + 0x30u, 32u, dataBytes.size()))
            item.mask = readCString(dataBytes, entry.containerBase + 0x30u, 32u);
        items.push_back(std::move(item));
    }
    return commitPspTextures(output, items, path, errorMessage);
}

bool LeedsTextureArchive::createEmptyPs2(const std::wstring& virtualPath, std::string& errorMessage) {
    manhuntCompressed = false;
    std::vector<uint8_t> fresh;
    if (!buildCanonicalPs2Xet({}, fresh, errorMessage, pathUsesVcsXtxProfile(virtualPath))) return false;
    dataBytes = std::move(fresh);
    path = virtualPath;
    loadedPlatform = LeedsPlatform::Ps2;
    return parse(loadedPlatform, errorMessage);
}

bool LeedsTextureArchive::createLcsBetaTxd(
    const std::wstring& virtualPath,
    const std::string& firstName,
    const RgbaImage& image,
    uint8_t bpp,
    std::string& errorMessage
) {
    manhuntCompressed = false;
    std::vector<uint8_t> firstNative;
    if (!buildLcsBetaRwNativeTextureChunk(
            firstName,
            image,
            bpp,
            firstNative,
            errorMessage)) {
        return false;
    }

    // Minimal May-2005 LCS beta TXD root:
    // Texture Dictionary -> Struct(count/device) -> Native Texture -> Extension.
    std::vector<uint8_t> dictionaryStructPayload(4u, 0u);
    writeU16Le(dictionaryStructPayload, 0u, 1u);
    writeU16Le(dictionaryStructPayload, 2u, 0u);

    std::vector<uint8_t> rootPayload;
    appendRwChunk(
        rootPayload,
        0x01u,
        0x1003FFFFu,
        dictionaryStructPayload);
    rootPayload.insert(
        rootPayload.end(),
        firstNative.begin(),
        firstNative.end());
    appendRwChunk(
        rootPayload,
        0x03u,
        0x1003FFFFu,
        {});

    std::vector<uint8_t> fresh;
    appendRwChunk(
        fresh,
        0x16u,
        0x1003FFFFu,
        rootPayload);

    LeedsTextureArchive trial;
    std::string trialError;
    if (!trial.loadFromMemory(
            fresh,
            LeedsPlatform::Auto,
            trialError,
            virtualPath)) {
        errorMessage = "Storyland could not read back the new LCS beta TXD: " + trialError;
        return false;
    }
    if (trial.textures().size() != 1u ||
        trial.textures()[0].kind != TextureKind::RwPsp ||
        trial.textures()[0].bpp != bpp) {
        errorMessage = "The first texture in the new LCS beta TXD could not be read back correctly.";
        return false;
    }

    dataBytes = std::move(fresh);
    path = virtualPath;
    loadedPlatform = LeedsPlatform::Auto;
    return parse(loadedPlatform, errorMessage);
}

bool LeedsTextureArchive::createLcsMobileTxd(
    const std::wstring& virtualPath,
    const std::string& firstName,
    const RgbaImage& sourceImage,
    uint8_t bpp,
    std::string& errorMessage
) {
    if ((bpp != 4u && bpp != 8u) || firstName.empty() ||
        firstName.size() > 31u || !isPrintableName(firstName)) {
        errorMessage = "Mobile LCS TXD needs a texture name using standard English letters, numbers, punctuation or spaces, and 16 or 256 palette colors.";
        return false;
    }

    RgbaImage image;
    std::string resizeNote;
    if (!normalizePs2TextureImage(sourceImage, image, resizeNote)) {
        errorMessage = resizeNote;
        return false;
    }

    const int paletteCount = bpp == 4u ? 16 : 256;
    std::vector<uint8_t> palette = buildPaletteFromReplacementImage(image, paletteCount, false);
    if (palette.size() != size_t(paletteCount) * 4u) {
        errorMessage = "Could not construct the Mobile LCS texture palette.";
        return false;
    }

    const size_t pixelCount = size_t(image.width) * size_t(image.height);
    std::vector<uint8_t> indices(pixelCount);
    for (size_t pixel = 0u; pixel < pixelCount; ++pixel) {
        indices[pixel] = uint8_t(nearestPaletteIndex(
            palette, paletteCount,
            image.rgba[pixel * 4u + 0u],
            image.rgba[pixel * 4u + 1u],
            image.rgba[pixel * 4u + 2u],
            image.rgba[pixel * 4u + 3u]));
    }

    std::vector<uint8_t> raster = bpp == 4u ? packNibblesLoFirst(indices) : indices;
    for (size_t index = 3u; index < palette.size(); index += 4u) {
        palette[index] = uint8_t((uint32_t(palette[index]) * 128u + 127u) / 255u);
    }
    raster.insert(raster.end(), palette.begin(), palette.end());

    constexpr uint32_t mobileVersion = 0x00000310u;
    std::vector<uint8_t> nativePayload;
    std::vector<uint8_t> platformHeader;
    appendU32Le(platformHeader, 0x00505350u);
    appendU32Le(platformHeader, 0x00001102u);
    appendRwChunk(nativePayload, 0x01u, mobileVersion, platformHeader);

    std::vector<uint8_t> namePayload(firstName.begin(), firstName.end());
    namePayload.push_back(0u);
    while (namePayload.size() % 4u != 0u) namePayload.push_back(0u);
    appendRwChunk(nativePayload, 0x02u, mobileVersion, namePayload);
    appendRwChunk(nativePayload, 0x02u, mobileVersion, {0u, 0u, 0u, 0u});

    std::vector<uint8_t> rasterHeader;
    appendU32Le(rasterHeader, uint32_t(image.width));
    appendU32Le(rasterHeader, uint32_t(image.height));
    appendU32Le(rasterHeader, uint32_t(bpp));
    appendU32Le(rasterHeader, 1u);
    appendU32Le(rasterHeader, 0u);
    std::vector<uint8_t> rasterContainer;
    appendRwChunk(rasterContainer, 0x01u, mobileVersion, rasterHeader);
    appendRwChunk(rasterContainer, 0x01u, mobileVersion, raster);
    appendRwChunk(nativePayload, 0x01u, mobileVersion, rasterContainer);
    appendRwChunk(nativePayload, 0x03u, mobileVersion, {});

    std::vector<uint8_t> nativeChunk;
    appendRwChunk(nativeChunk, 0x15u, mobileVersion, nativePayload);
    std::vector<uint8_t> dictionaryPayload;
    appendRwChunk(dictionaryPayload, 0x01u, mobileVersion, {1u, 0u, 0u, 0u});
    dictionaryPayload.insert(dictionaryPayload.end(), nativeChunk.begin(), nativeChunk.end());
    appendRwChunk(dictionaryPayload, 0x03u, mobileVersion, {});
    std::vector<uint8_t> fresh;
    appendRwChunk(fresh, 0x16u, mobileVersion, dictionaryPayload);

    LeedsTextureArchive trial;
    std::string trialError;
    if (!trial.loadFromMemory(fresh, LeedsPlatform::Auto, trialError, virtualPath) ||
        !trial.isMobileLcs() || trial.textures().size() != 1u ||
        trial.textures()[0].bpp != bpp) {
        errorMessage = "Storyland could not read back the Mobile LCS TXD: " + trialError;
        return false;
    }
    RgbaImage decoded;
    if (!trial.decodeTextureMip(0u, 0u, decoded, trialError, MobileTextureLayout::Stored) ||
        decoded.width != image.width || decoded.height != image.height) {
        errorMessage = "Storyland could not read back the Mobile LCS TXD pixel data: " + trialError;
        return false;
    }

    dataBytes = std::move(fresh);
    path = virtualPath;
    loadedPlatform = LeedsPlatform::Auto;
    manhuntCompressed = false;
    errorMessage.clear();
    return parse(loadedPlatform, errorMessage);
}

bool LeedsTextureArchive::addTexture(const std::string& name, const RgbaImage& image, uint8_t bpp, std::string& errorMessage) {
    if (!entries.empty() && (entries.front().kind == TextureKind::ManhuntPsp || entries.front().kind == TextureKind::ManhuntPs2)) {
        errorMessage = "Manhunt PSP texture collections are read-only. Images can be exported.";
        return false;
    }

    if (storylandIsGim(dataBytes)) {
        errorMessage = "GIM supports replacing existing images. Adding, removing, duplicating, or swapping image slots is not available.";
        return false;
    }
    if (isMobileLcs()) {
        errorMessage = "LCS Mobile textures can be viewed and exported. Editing this format is not available.";
        return false;
    }

    if (isNativePspDictionary()) {
        for (const auto& existing : entries) {
            if (lowerAsciiTextureName(existing.name) == lowerAsciiTextureName(name)) {
                errorMessage = "A texture with that name already exists.";
                return false;
            }
        }
        std::vector<PspRawTextureItem> items;
        PspRawTextureItem added;
        if (!collectPspRawTextures(dataBytes, entries, items, errorMessage) ||
            !encodePspRawTexture(name, image, bpp, added, errorMessage)) return false;
        items.push_back(std::move(added));
        return commitPspTextures(*this, items, path, errorMessage);
    }
    if (bpp != 4u && bpp != 8u) {
        errorMessage = "New CHK, XTX and TXD textures support 16 or 256 palette colors.";
        return false;
    }
    if (name.empty() || name.size() > 63u || !isPrintableName(name)) {
        errorMessage = "Texture names must contain 1 to 63 standard English letters, numbers, punctuation or spaces.";
        return false;
    }
    if (isLcsBetaRwTxdBytes(dataBytes)) {
        if (name.size() > 31u) {
            errorMessage = "LCS beta TXD texture names allow up to 31 standard English letters, numbers, punctuation or spaces.";
            return false;
        }
        for (const LeedsTextureEntry& entry : entries) {
            std::string a = entry.name;
            std::string b = name;
            std::transform(a.begin(), a.end(), a.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
            std::transform(b.begin(), b.end(), b.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
            if (a == b) {
                errorMessage = "A texture with that name already exists.";
                return false;
            }
        }

        std::vector<uint8_t> addedNative;
        if (!buildLcsBetaRwNativeTextureChunk(
                name,
                image,
                bpp,
                addedNative,
                errorMessage)) {
            return false;
        }

        std::vector<std::vector<uint8_t>> nativeChunks;
        if (!collectLcsBetaTxdNativeChunks(
                dataBytes,
                nativeChunks,
                errorMessage)) {
            return false;
        }
        nativeChunks.push_back(std::move(addedNative));

        std::vector<uint8_t> rebuilt;
        if (!rebuildLcsBetaTxdFromNativeChunks(
                dataBytes,
                nativeChunks,
                rebuilt,
                errorMessage)) {
            return false;
        }
        dataBytes = std::move(rebuilt);
        loadedPlatform = LeedsPlatform::Auto;
        return parse(loadedPlatform, errorMessage);
    }

    for (const LeedsTextureEntry& entry : entries) {
        std::string a = entry.name, b = name;
        std::transform(a.begin(), a.end(), a.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        std::transform(b.begin(), b.end(), b.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (a == b) {
            errorMessage = "A texture with that name already exists.";
            return false;
        }
        if (entry.kind != TextureKind::Ps2) {
            errorMessage = "Adding textures is supported only for PS2 Leeds CHK and XTX archives.";
            return false;
        }
    }

    // Preserve every existing PS2 raster/header byte-for-byte. Adding one
    // texture must never silently requantize or reswizzle the rest of the
    // archive.
    std::vector<StorylandPs2RawBuildItem> rawItems;
    if (!collectRawPs2BuildItems(dataBytes, entries, rawItems, errorMessage)) return false;

    StorylandPs2TextureBuildItem added;
    added.name = name;
    std::string resizeNote;
    if (!normalizePs2TextureImage(image, added.image, resizeNote)) {
        errorMessage = resizeNote;
        return false;
    }
    added.bpp = bpp;
    std::vector<uint8_t> raster, palette;
    if (!encodeCanonicalPs2Texture(added, raster, palette, errorMessage)) return false;

    StorylandPs2RawBuildItem rawAdded;
    rawAdded.name = name;
    rawAdded.rasterBlock = std::move(raster);
    rawAdded.rasterBlock.insert(rawAdded.rasterBlock.end(), palette.begin(), palette.end());
    rawAdded.headerBytes.assign(16u, 0u);
    writeU32(rawAdded.headerBytes, 0x04u, defaultPs2Reserved1(added.image.width, bpp));
    const uint8_t widthPow2 = log2ExactInt(added.image.width);
    const uint8_t heightPow2 = log2ExactInt(added.image.height);
    writeU32(
        rawAdded.headerBytes,
        0x0Cu,
        packPs2RuntimeFlags(widthPow2, heightPow2, bpp, 1u, 0u, 0u));
    rawItems.push_back(std::move(rawAdded));

    // Do not special-case plr.xtx by zeroing +0x04. Retail and the known-good
    // CJ archive both use normal PS2 transfer words here. Existing zero values
    // are repaired below before rebuilding.
    for (StorylandPs2RawBuildItem& item : rawItems) {
        if (item.headerBytes.size() != 16u) continue;
        const uint32_t transfer = readU32(item.headerBytes, 0x04u);
        const uint32_t flags = readU32(item.headerBytes, 0x0Cu);
        const uint8_t widthPow2 = uint8_t(flags & 0x3Fu);
        const uint8_t bpp = uint8_t((flags >> 12u) & 0x3Fu);
        if (transfer == 0u && widthPow2 < 31u && (bpp == 4u || bpp == 8u)) {
            writeU32(item.headerBytes, 0x04u, defaultPs2Reserved1(1 << widthPow2, bpp));
        }
    }

    std::vector<uint8_t> rebuilt;
    if (!buildPs2XetPreservingRawTextureData(rawItems, rebuilt, errorMessage, &dataBytes)) return false;
    dataBytes = std::move(rebuilt);
    loadedPlatform = LeedsPlatform::Ps2;
    return parse(loadedPlatform, errorMessage);
}

bool LeedsTextureArchive::swapTextureData(size_t firstTextureIndex, size_t secondTextureIndex, std::string& errorMessage) {
    if (!entries.empty() && (entries.front().kind == TextureKind::ManhuntPsp || entries.front().kind == TextureKind::ManhuntPs2)) {
        errorMessage = "Manhunt PSP texture collections are read-only. Images can be exported.";
        return false;
    }

    if (storylandIsGim(dataBytes)) {
        errorMessage = "GIM supports replacing existing images. Adding, removing, duplicating, or swapping image slots is not available.";
        return false;
    }
    if (isMobileLcs()) {
        errorMessage = "LCS Mobile textures can be viewed and exported. Editing this format is not available.";
        return false;
    }

    if (firstTextureIndex >= entries.size() || secondTextureIndex >= entries.size()) {
        errorMessage = "A texture selected for swapping does not exist.";
        return false;
    }
    if (firstTextureIndex == secondTextureIndex) return true;

    if (isNativePspDictionary()) {
        std::vector<PspRawTextureItem> items;
        if (!collectPspRawTextures(dataBytes, entries, items, errorMessage)) return false;
        std::swap(items[firstTextureIndex].header, items[secondTextureIndex].header);
        std::swap(items[firstTextureIndex].raster, items[secondTextureIndex].raster);
        return commitPspTextures(*this, items, path, errorMessage);
    }
    if (isLcsBetaRwTxdBytes(dataBytes)) {
        std::vector<std::vector<uint8_t>> nativeChunks;
        if (!collectLcsBetaTxdNativeChunks(
                dataBytes,
                nativeChunks,
                errorMessage)) {
            return false;
        }
        if (nativeChunks.size() != entries.size()) {
            errorMessage = "The LCS beta TXD contains two texture lists that do not match.";
            return false;
        }

        const std::string firstName = entries[firstTextureIndex].name;
        const std::string secondName = entries[secondTextureIndex].name;
        std::swap(
            nativeChunks[firstTextureIndex],
            nativeChunks[secondTextureIndex]);

        if (!patchLcsBetaNativeChunkName(
                nativeChunks[firstTextureIndex],
                firstName,
                errorMessage) ||
            !patchLcsBetaNativeChunkName(
                nativeChunks[secondTextureIndex],
                secondName,
                errorMessage)) {
            return false;
        }

        std::vector<uint8_t> rebuilt;
        if (!rebuildLcsBetaTxdFromNativeChunks(
                dataBytes,
                nativeChunks,
                rebuilt,
                errorMessage)) {
            return false;
        }
        dataBytes = std::move(rebuilt);
        loadedPlatform = LeedsPlatform::Auto;
        return parse(loadedPlatform, errorMessage);
    }

    std::vector<StorylandPs2RawBuildItem> rawItems;
    if (!collectRawPs2BuildItems(dataBytes, entries, rawItems, errorMessage)) return false;

    // Names belong to the archive slots. The encoded texture payload and the
    // corresponding 16-byte PS2 header move together, so dimensions/BPP/
    // swizzle/palette semantics stay internally consistent without a lossy
    // decode->re-encode round trip.
    const std::string firstName = rawItems[firstTextureIndex].name;
    const std::string secondName = rawItems[secondTextureIndex].name;
    std::swap(rawItems[firstTextureIndex].headerBytes, rawItems[secondTextureIndex].headerBytes);
    std::swap(rawItems[firstTextureIndex].rasterBlock, rawItems[secondTextureIndex].rasterBlock);
    rawItems[firstTextureIndex].name = firstName;
    rawItems[secondTextureIndex].name = secondName;

    std::vector<uint8_t> rebuilt;
    if (!buildPs2XetPreservingRawTextureData(rawItems, rebuilt, errorMessage, &dataBytes)) return false;

    // Commit only after the complete rebuilt archive parses successfully.
    LeedsTextureArchive trial;
    if (!trial.loadFromMemory(rebuilt, LeedsPlatform::Ps2, errorMessage, path)) return false;
    dataBytes = std::move(rebuilt);
    loadedPlatform = LeedsPlatform::Ps2;
    return parse(loadedPlatform, errorMessage);
}

bool LeedsTextureArchive::duplicateTexture(size_t textureIndex, const std::string& newName, std::string& errorMessage) {
    if (!entries.empty() && (entries.front().kind == TextureKind::ManhuntPsp || entries.front().kind == TextureKind::ManhuntPs2)) {
        errorMessage = "Manhunt PSP texture collections are read-only. Images can be exported.";
        return false;
    }

    if (storylandIsGim(dataBytes)) {
        errorMessage = "GIM supports replacing existing images. Adding, removing, duplicating, or swapping image slots is not available.";
        return false;
    }
    if (isMobileLcs()) {
        errorMessage = "LCS Mobile textures can be viewed and exported. Editing this format is not available.";
        return false;
    }

    if (textureIndex >= entries.size()) {
        errorMessage = "The texture selected for copying does not exist.";
        return false;
    }
    if (newName.empty() || newName.size() > 63u || !isPrintableName(newName)) {
        errorMessage = "Texture names must contain 1 to 63 standard English letters, numbers, punctuation or spaces.";
        return false;
    }
    for (const LeedsTextureEntry& entry : entries) {
        std::string a = entry.name, b = newName;
        std::transform(a.begin(), a.end(), a.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        std::transform(b.begin(), b.end(), b.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (a == b) {
            errorMessage = "A texture with that name already exists.";
            return false;
        }
    }

    if (isNativePspDictionary()) {
        std::vector<PspRawTextureItem> items;
        if (!collectPspRawTextures(dataBytes, entries, items, errorMessage)) return false;
        auto copy = items[textureIndex];
        copy.name = newName;
        items.insert(items.begin() + std::ptrdiff_t(textureIndex + 1u), std::move(copy));
        return commitPspTextures(*this, items, path, errorMessage);
    }
    if (isLcsBetaRwTxdBytes(dataBytes)) {
        if (newName.size() > 31u) {
            errorMessage = "LCS beta TXD texture names allow up to 31 standard English letters, numbers, punctuation or spaces.";
            return false;
        }

        std::vector<std::vector<uint8_t>> nativeChunks;
        if (!collectLcsBetaTxdNativeChunks(
                dataBytes,
                nativeChunks,
                errorMessage)) {
            return false;
        }
        if (nativeChunks.size() != entries.size() ||
            textureIndex >= nativeChunks.size()) {
            errorMessage = "The LCS beta TXD contains two texture lists that do not match.";
            return false;
        }

        std::vector<uint8_t> copy = nativeChunks[textureIndex];
        if (!patchLcsBetaNativeChunkName(
                copy,
                newName,
                errorMessage)) {
            return false;
        }
        nativeChunks.insert(
            nativeChunks.begin() + std::ptrdiff_t(textureIndex + 1u),
            std::move(copy));

        std::vector<uint8_t> rebuilt;
        if (!rebuildLcsBetaTxdFromNativeChunks(
                dataBytes,
                nativeChunks,
                rebuilt,
                errorMessage)) {
            return false;
        }
        dataBytes = std::move(rebuilt);
        loadedPlatform = LeedsPlatform::Auto;
        return parse(loadedPlatform, errorMessage);
    }

    std::vector<StorylandPs2RawBuildItem> rawItems;
    if (!collectRawPs2BuildItems(dataBytes, entries, rawItems, errorMessage)) return false;
    StorylandPs2RawBuildItem copy = rawItems[textureIndex];
    copy.name = newName;
    rawItems.insert(rawItems.begin() + std::ptrdiff_t(textureIndex + 1u), std::move(copy));

    std::vector<uint8_t> rebuilt;
    if (!buildPs2XetPreservingRawTextureData(rawItems, rebuilt, errorMessage, &dataBytes)) return false;
    LeedsTextureArchive trial;
    if (!trial.loadFromMemory(rebuilt, LeedsPlatform::Ps2, errorMessage, path)) return false;
    dataBytes = std::move(rebuilt);
    loadedPlatform = LeedsPlatform::Ps2;
    return parse(loadedPlatform, errorMessage);
}

bool LeedsTextureArchive::removeTexture(size_t textureIndex, std::string& errorMessage) {
    if (!entries.empty() && (entries.front().kind == TextureKind::ManhuntPsp || entries.front().kind == TextureKind::ManhuntPs2)) {
        errorMessage = "Manhunt PSP texture collections are read-only. Images can be exported.";
        return false;
    }

    if (storylandIsGim(dataBytes)) {
        errorMessage = "GIM supports replacing existing images. Adding, removing, duplicating, or swapping image slots is not available.";
        return false;
    }
    if (isMobileLcs()) {
        errorMessage = "LCS Mobile textures can be viewed and exported. Editing this format is not available.";
        return false;
    }

    if (textureIndex >= entries.size()) {
        errorMessage = "The texture selected for removal does not exist.";
        return false;
    }

    if (isNativePspDictionary()) {
        std::vector<PspRawTextureItem> items;
        if (!collectPspRawTextures(dataBytes, entries, items, errorMessage)) return false;
        items.erase(items.begin() + std::ptrdiff_t(textureIndex));
        return commitPspTextures(*this, items, path, errorMessage);
    }
    if (isLcsBetaRwTxdBytes(dataBytes)) {
        std::vector<std::vector<uint8_t>> nativeChunks;
        if (!collectLcsBetaTxdNativeChunks(
                dataBytes,
                nativeChunks,
                errorMessage)) {
            return false;
        }
        if (nativeChunks.size() != entries.size() ||
            textureIndex >= nativeChunks.size()) {
            errorMessage = "The LCS beta TXD contains two texture lists that do not match.";
            return false;
        }
        nativeChunks.erase(
            nativeChunks.begin() + std::ptrdiff_t(textureIndex));

        std::vector<uint8_t> rebuilt;
        if (!rebuildLcsBetaTxdFromNativeChunks(
                dataBytes,
                nativeChunks,
                rebuilt,
                errorMessage)) {
            return false;
        }
        dataBytes = std::move(rebuilt);
        loadedPlatform = LeedsPlatform::Auto;
        return parse(loadedPlatform, errorMessage);
    }

    std::vector<StorylandPs2RawBuildItem> rawItems;
    if (!collectRawPs2BuildItems(dataBytes, entries, rawItems, errorMessage)) return false;
    rawItems.erase(rawItems.begin() + std::ptrdiff_t(textureIndex));

    std::vector<uint8_t> rebuilt;
    if (!buildPs2XetPreservingRawTextureData(rawItems, rebuilt, errorMessage, &dataBytes)) return false;
    LeedsTextureArchive trial;
    if (!trial.loadFromMemory(rebuilt, LeedsPlatform::Ps2, errorMessage, path)) return false;
    dataBytes = std::move(rebuilt);
    loadedPlatform = LeedsPlatform::Ps2;
    return parse(loadedPlatform, errorMessage);
}

bool LeedsTextureArchive::validateStructure(std::string& report, std::string& errorMessage) const {
    if (isManhuntPc()) {
        std::vector<LeedsTextureEntry> checked;
        if (!parseTcdtCollection(dataBytes, checked, errorMessage)) return false;
        for (const auto& entry : checked) {
            RgbaImage image;
            if (!decodeDdsTexture(dataBytes, entry, image, errorMessage)) return false;
        }
        report = "Manhunt 2 PC TCDT: DDS headers, mip sizes and base-level decoding checked | Textures: " + std::to_string(checked.size());
        errorMessage.clear(); return true;
    }
    if (!entries.empty() && (entries.front().kind == TextureKind::ManhuntPsp || entries.front().kind == TextureKind::ManhuntPs2)) {
        std::vector<LeedsTextureEntry> checked;
        if (!parseManhuntPspTextures(dataBytes, checked, errorMessage, entries.front().kind == TextureKind::ManhuntPs2)) return false;
        for (const auto& entry : checked) {
            RgbaImage image;
            if (entries.front().kind == TextureKind::ManhuntPs2) {
                if (!decodeManhuntPs2Texture(dataBytes, entry, image, errorMessage)) return false;
            } else if (!decodeManhuntPspTexture(dataBytes, entry, image, errorMessage)) return false;
        }
        report = std::string(entries.front().kind == TextureKind::ManhuntPs2 ? "Manhunt 2 PS2 TCDT: base level checked | Textures: " : "Manhunt 2 PSP TCDT: base level checked | Textures: ") + std::to_string(checked.size());
        errorMessage.clear(); return true;
    }
    if (storylandIsGim(dataBytes)) {
        std::vector<StorylandGimImage> images;
        if (!storylandParseGim(dataBytes, images, errorMessage)) return false;
        for (const auto& image : images) for (size_t level = 0; level < image.levels.size(); ++level) {
            RgbaImage decoded;
            if (!storylandDecodeGim(dataBytes, image, uint32_t(level), decoded, errorMessage)) return false;
        }
        report = "PSP GIM: PASS | Images: " + std::to_string(images.size());
        errorMessage.clear(); return true;
    }
    if (dataBytes.size() >= 12u && readU32(dataBytes, 0u) == 0x16u &&
        rwBuildStampSupported(readU32(dataBytes, 8u))) {
        LeedsTextureArchive trial;
        std::string parseError;
        if (!trial.loadFromMemory(dataBytes, LeedsPlatform::Auto, parseError, path)) {
            errorMessage = parseError;
            return false;
        }

        std::ostringstream txdReport;
        txdReport << "RenderWare TXD validation: PASS\n";
        txdReport << "Build stamp: 0x" << std::hex << std::uppercase << readU32(dataBytes, 8u) << std::dec << "\n";
        txdReport << "Bytes: " << dataBytes.size() << "\n";
        txdReport << "Textures: " << trial.textures().size() << "\n";
        for (size_t i = 0u; i < trial.textures().size(); ++i) {
            const LeedsTextureEntry& entry = trial.textures()[i];
            if (entry.rasterOffset > dataBytes.size() ||
                entry.blockSize > dataBytes.size() - entry.rasterOffset) {
                errorMessage = "The RenderWare TXD pixel data points outside the file.";
                return false;
            }
            txdReport << "[" << i << "] " << entry.name << " "
                      << entry.width << "x" << entry.height << " "
                      << int(entry.bpp) << "bpp mips=" << int(entry.mipCount)
                      << " raster=0x" << std::hex << entry.rasterOffset
                      << " bytes=0x" << entry.blockSize << std::dec << "\n";
        }
        report = txdReport.str();
        errorMessage.clear();
        return true;
    }

    report.clear();
    if (dataBytes.size() < 0x30u) {
        errorMessage = "The Leeds texture archive header is incomplete.";
        return false;
    }
    if (!(dataBytes[0] == 'x' && dataBytes[1] == 'e' && dataBytes[2] == 't')) {
        errorMessage = "Texture archive is not an xet/CHK/XTX Leeds container.";
        return false;
    }

    LeedsTextureArchive trial;
    std::string parseError;
    if (!trial.loadFromMemory(
            dataBytes,
            loadedPlatform == LeedsPlatform::Auto ? LeedsPlatform::Auto : loadedPlatform,
            parseError,
            path)) {
        errorMessage = parseError;
        return false;
    }

    if (isNativePspDictionary()) {
        const uint32_t table = readU32(dataBytes, 0x0Cu);
        const uint32_t count = readU32(dataBytes, 0x14u);
        const uint64_t end = uint64_t(table) + uint64_t(count) * 4u;
        if (table < 0x30u || readU32(dataBytes, 0x10u) != table ||
            end != readU32(dataBytes, 8u) || end > dataBytes.size()) {
            errorMessage = "Invalid PSP relocation table bounds."; return false;
        }
        std::set<uint32_t> fields, expected{0x28u, 0x2Cu};
        for (uint32_t index = 0; index < count; ++index) {
            const uint32_t field = readU32(dataBytes, table + size_t(index) * 4u);
            if (field < 0x20u || (field & 3u) || uint64_t(field) + 4u > table ||
                readU32(dataBytes, field) < 0x20u || readU32(dataBytes, field) >= table ||
                !fields.insert(field).second) {
                errorMessage = "Invalid or duplicate PSP relocation pointer."; return false;
            }
        }
        std::set<std::pair<size_t, size_t>> ranges{{0x20u, 0x30u}};
        uint32_t previous = 0x28u, current = readU32(dataBytes, 0x2Cu);
        for (const auto& entry : trial.textures()) {
            const uint32_t node = entry.containerBase;
            const uint32_t header = entry.textureHeaderOffset;
            if (entry.kind != TextureKind::Psp || current != node + 8u ||
                node < 0x30u || uint64_t(node) + 0x54u > table ||
                header < 0x30u || uint64_t(header) + 16u > table ||
                readU32(dataBytes, node) != header || readU32(dataBytes, node + 4u) != 0x20u ||
                readU32(dataBytes, node + 8u) != previous) {
                errorMessage = "Broken PSP texture object or list links."; return false;
            }
            const uint32_t refCount = readU32(dataBytes, node + 0x50u);
            if (refCount == 0u || refCount > 0xFFFFu) {
                errorMessage = "Invalid PSP texture reference count: " + entry.name +
                    ". Expected the native field at texture object +0x50.";
                return false;
            }
            StorylandPspTextureLayout layout;
            if (entry.width > 512 || entry.height > 512 || !entry.swizzleWidth ||
                entry.rasterOffset < 0x30u ||
                !storylandResolvePspNativeTextureLayout(entry.rasterOffset, entry.widthPow2, entry.heightPow2,
                    entry.bpp, entry.mipCount, entry.swizzleWidth, entry.flags, table, layout)) {
                errorMessage = "Invalid retail PSP raster format or storage: " + entry.name; return false;
            }
            ranges.emplace(node, size_t(node) + 0x54u);
            ranges.emplace(header, size_t(header) + 16u);
            ranges.emplace(entry.rasterOffset, size_t(entry.rasterOffset) + layout.storageBytes);
            expected.insert({node, node + 4u, node + 8u, node + 12u, header + 4u});
            previous = current;
            current = readU32(dataBytes, node + 12u);
        }
        if (current != 0x28u || previous != readU32(dataBytes, 0x28u) || fields != expected) {
            errorMessage = "PSP texture list and relocation fields do not match."; return false;
        }
        size_t previousEnd = 0;
        for (const auto& range : ranges) {
            if (range.first < previousEnd) { errorMessage = "Overlapping PSP texture storage."; return false; }
            previousEnd = range.second;
        }
    }

    const bool ps2StoriesRuntimeXet =
        dataBytes.size() >= 0x24u &&
        isPs2StoriesXetRuntimeMarker(readU32(dataBytes, 0x20u)) &&
        std::all_of(
            trial.textures().begin(),
            trial.textures().end(),
            [](const LeedsTextureEntry& entry) { return entry.kind == TextureKind::Ps2; });

    if (ps2StoriesRuntimeXet) {
        if (dataBytes.size() < 0x4Cu) {
            errorMessage = "The PS2 Stories XTX file is too small to contain its required header and memory links.";
            return false;
        }

        // Retail VCS proves that 0x30..0x40 are not a universal set of fixed
        // runtime pointers: a stock empty XTX contains 0xCCCCCCCC at +0x30/+0x34
        // and different opaque words at +0x3C/+0x40. Treat these as profile data,
        // preserve them when editing, and validate the actual structural fields.
        const uint32_t relocationOffset = readU32(dataBytes, 0x0Cu);
        const uint32_t relocationCount = readU32(dataBytes, 0x14u);
        const uint64_t relocationEnd64 =
            uint64_t(relocationOffset) + uint64_t(relocationCount) * 4ull;
        if (relocationEnd64 > uint64_t(dataBytes.size())) {
            errorMessage = "The PS2 Stories XTX memory-link table extends beyond the file.";
            return false;
        }
        const uint32_t logicalSize = readU32(dataBytes, 0x08u);
        if (logicalSize != uint32_t(relocationEnd64)) {
            errorMessage =
                "PS2 Stories XTX logical size is inconsistent. "
                "Header +0x08 must end exactly at the relocation table; "
                "trailing alignment/sector padding must remain outside the logical collection.";
            return false;
        }
        if (relocationCount < 2u || relocationOffset + 8u > dataBytes.size() ||
            readU32(dataBytes, relocationOffset + 0u) != 0x28u ||
            readU32(dataBytes, relocationOffset + 4u) != 0x2Cu) {
            errorMessage = "PS2 Stories XTX relocation table must begin with the collection tail/head pointer fields 0x28 and 0x2C.";
            return false;
        }
        if (trial.textures().empty()) {
            if (readU32(dataBytes, 0x28u) != 0x28u || readU32(dataBytes, 0x2Cu) != 0x28u || relocationCount != 2u) {
                errorMessage = "The empty PS2 Stories XTX does not use the texture list format the game requires.";
                return false;
            }
            report = "PS2 Stories XTX structure: valid empty retail dictionary; 2 relocation entries; sector-padded.\n";
            errorMessage.clear();
            return true;
        }

        uint32_t firstNode = UINT32_MAX;
        uint32_t firstHeader = UINT32_MAX;
        uint32_t lastRasterEnd = 0u;
        for (const LeedsTextureEntry& entry : trial.textures()) {
            if (entry.textureHeaderOffset + 16u > dataBytes.size()) {
                errorMessage = "PS2 Stories XTX texture header points outside the file.";
                return false;
            }
            if (entry.rasterOffset < 0x50u) {
                errorMessage = "The PS2 Stories XTX pixel data overlaps the archive header.";
                return false;
            }
            const uint32_t transfer = readU32(dataBytes, entry.textureHeaderOffset + 0x04u);
            if (entry.bpp == 8u || entry.bpp == 4u) {
                // Retail VCS disproves the old assumption that this word can be
                // derived solely from decoded BPP + width. Known-good plr.xtx
                // materials can use either 0x0025xxxx or 0x0045xxxx families
                // regardless of the decoded 4/8bpp field. Treat it as runtime
                // transfer metadata and preserve it verbatim when it is present.
                // Zero is still invalid for the retail runtime path.
                const uint32_t transferFamily = transfer & 0xFFFF0000u;
                if (transfer == 0u ||
                    (transferFamily != 0x00250000u && transferFamily != 0x00450000u)) {
                    std::ostringstream transferError;
                    transferError
                        << "PS2 Stories XTX texture '" << entry.name
                        << "' has an invalid PS2 transfer-layout word at texture header +0x04: 0x"
                        << std::hex << std::uppercase << transfer << std::dec
                        << ". Retail VCS uses non-zero 0x0025xxxx/0x0045xxxx runtime transfer metadata; "
                           "Storyland must not infer this field from BPP alone.";
                    errorMessage = transferError.str();
                    return false;
                }
            }

            const uint32_t rawFlags = readU32(dataBytes, entry.textureHeaderOffset + 0x0Cu);
            uint8_t widthPow2 = 0;
            uint8_t heightPow2 = 0;
            uint8_t bpp = 0;
            uint8_t mipCount = 0;
            uint8_t swizzleMask = 0;
            uint8_t unknownBits = 0;
            if (!decodePs2RuntimeFlags(
                    rawFlags,
                    widthPow2,
                    heightPow2,
                    bpp,
                    mipCount,
                    swizzleMask,
                    unknownBits)) {
                errorMessage =
                    "The PS2 Stories XTX texture settings are stored in the editor format instead of the format the game requires.";
                return false;
            }
            if (safePow2(widthPow2) != entry.width || safePow2(heightPow2) != entry.height || bpp != entry.bpp) {
                errorMessage = "The saved PS2 Stories XTX settings do not match the texture size and color depth.";
                return false;
            }

            firstNode = std::min(firstNode, entry.containerBase);
            firstHeader = std::min(firstHeader, entry.textureHeaderOffset);
            const uint64_t rasterEnd = uint64_t(entry.rasterOffset) + uint64_t(entry.blockSize);
            if (rasterEnd > UINT32_MAX) {
                errorMessage = "The PS2 Stories XTX pixel data is beyond the largest file position this format supports.";
                return false;
            }
            lastRasterEnd = std::max(lastRasterEnd, uint32_t(rasterEnd));
        }

        // Verify the retail intrusive-list topology, not merely parseability.
        // +0x2C is the head link, +0x28 the tail link; each node's +0x08 is
        // previous and +0x0C is next. This is the distinction that older
        // Storyland writers got backwards.
        const uint32_t runtimeHeadSlot = readU32(dataBytes, 0x2Cu);
        const uint32_t runtimeTailSlot = readU32(dataBytes, 0x28u);
        if (runtimeHeadSlot == 0x28u || runtimeTailSlot == 0x28u) {
            errorMessage = "The PS2 Stories XTX texture list has invalid start or end links.";
            return false;
        }
        uint32_t walkBase = slotBaseFromSlotPtr(runtimeHeadSlot);
        uint32_t previousSlot = 0x28u;
        std::set<uint32_t> runtimeVisited;
        size_t runtimeCount = 0u;
        while (walkBase >= 0x30u && walkBase + 0x60u <= dataBytes.size()) {
            if (!runtimeVisited.insert(walkBase).second) {
                errorMessage = "The PS2 Stories XTX texture list loops back on itself before reaching the end.";
                return false;
            }
            if (readU32(dataBytes, walkBase + 0x08u) != previousSlot) {
                errorMessage = "The PS2 Stories XTX texture list has invalid links to previous textures.";
                return false;
            }
            const uint32_t nextSlot = readU32(dataBytes, walkBase + 0x0Cu);
            ++runtimeCount;
            if (nextSlot == 0x28u) {
                if (runtimeTailSlot != walkBase + 8u) {
                    errorMessage = "The PS2 Stories XTX texture list end link does not point to the last texture.";
                    return false;
                }
                break;
            }
            if (nextSlot < 0x30u) {
                errorMessage = "The PS2 Stories XTX texture list ends at an invalid location.";
                return false;
            }
            previousSlot = walkBase + 8u;
            walkBase = slotBaseFromSlotPtr(nextSlot);
        }
        if (runtimeCount != trial.textures().size()) {
            errorMessage = "The PS2 Stories XTX texture list has a different number of textures than Storyland found.";
            return false;
        }

        // A retail VCS texture node is 0x60 bytes, not 0x50. The final 0x10-byte
        // runtime tail begins at +0x50 and retail plr.xtx uses {1,0,0,0} there.
        // Old BLeeds/Storyland output packed nodes every 0x50 bytes; Storyland could
        // parse that because the next node happened to begin where the runtime tail
        // should have been, but the game dereferences the missing tail and can crash.
        // Validate the actual occupied ranges, not just the linked-list pointers.
        std::vector<std::pair<uint32_t, uint32_t>> nodeRanges;
        nodeRanges.reserve(trial.textures().size());
        for (const LeedsTextureEntry& entry : trial.textures()) {
            if (entry.containerBase > UINT32_MAX - 0x60u ||
                uint64_t(entry.containerBase) + 0x60ull > uint64_t(dataBytes.size())) {
                errorMessage = "The PS2 Stories XTX contains an incomplete texture entry. Each entry must be 0x60 bytes.";
                return false;
            }
            nodeRanges.emplace_back(entry.containerBase, entry.containerBase + 0x60u);

            const uint32_t runtimeTag = readU32(dataBytes, entry.containerBase + 0x50u);
            const uint32_t runtimeTail1 = readU32(dataBytes, entry.containerBase + 0x54u);
            const uint32_t runtimeTail2 = readU32(dataBytes, entry.containerBase + 0x58u);
            const uint32_t runtimeTail3 = readU32(dataBytes, entry.containerBase + 0x5Cu);
            if (runtimeTag != 1u || runtimeTail1 != 0u || runtimeTail2 != 0u || runtimeTail3 != 0u) {
                std::ostringstream nodeError;
                nodeError
                    << "PS2 Stories XTX texture node '" << entry.name
                    << "' does not contain the retail 0x60-byte runtime tail at +0x50. "
                    << "Expected {0x00000001,0,0,0}, found {0x"
                    << std::hex << std::uppercase << runtimeTag << ",0x" << runtimeTail1
                    << ",0x" << runtimeTail2 << ",0x" << runtimeTail3 << std::dec << "}. "
                    << "This is characteristic of the old 0x50-byte node writer and is unsafe in VCS.";
                errorMessage = nodeError.str();
                return false;
            }
        }
        std::sort(nodeRanges.begin(), nodeRanges.end());
        for (size_t i = 1u; i < nodeRanges.size(); ++i) {
            if (nodeRanges[i].first < nodeRanges[i - 1u].second) {
                std::ostringstream nodeError;
                nodeError
                    << "PS2 Stories XTX runtime texture nodes overlap. Retail VCS requires independent 0x60-byte nodes; "
                    << "node at 0x" << std::hex << std::uppercase << nodeRanges[i].first
                    << " begins before the previous node ends at 0x" << nodeRanges[i - 1u].second << std::dec << ".";
                errorMessage = nodeError.str();
                return false;
            }
        }

        // Runtime relocation metadata must describe every pointer-bearing field that
        // the Leeds loader fixes up. A file can still be parseable in Storyland while
        // being unsafe in-game if these entries are missing or point at unrelated data.
        std::vector<uint32_t> expectedRelocations;
        expectedRelocations.reserve(2u + trial.textures().size() * 5u);
        expectedRelocations.push_back(0x28u);
        expectedRelocations.push_back(0x2Cu);
        for (const LeedsTextureEntry& entry : trial.textures()) {
            expectedRelocations.push_back(entry.containerBase + 0x00u);
            expectedRelocations.push_back(entry.containerBase + 0x04u);
            expectedRelocations.push_back(entry.containerBase + 0x08u);
            expectedRelocations.push_back(entry.containerBase + 0x0Cu);
        }
        for (const LeedsTextureEntry& entry : trial.textures()) {
            expectedRelocations.push_back(entry.textureHeaderOffset + 0x08u);
        }

        if (relocationCount != expectedRelocations.size()) {
            std::ostringstream relocationError;
            relocationError
                << "PS2 Stories XTX relocation count is incomplete for the decoded runtime objects. "
                << "Expected " << expectedRelocations.size() << " entries, found " << relocationCount << ".";
            errorMessage = relocationError.str();
            return false;
        }
        std::set<uint32_t> expectedRelocationSet(expectedRelocations.begin(), expectedRelocations.end());
        std::set<uint32_t> actualRelocationSet;
        for (uint32_t i = 0u; i < relocationCount; ++i) {
            const uint32_t actual = readU32(dataBytes, relocationOffset + i * 4u);
            if (!actualRelocationSet.insert(actual).second) {
                std::ostringstream relocationError;
                relocationError
                    << "PS2 Stories XTX relocation table contains duplicate pointer field 0x"
                    << std::hex << std::uppercase << actual << std::dec << ".";
                errorMessage = relocationError.str();
                return false;
            }
        }
        if (actualRelocationSet != expectedRelocationSet) {
            uint32_t missing = 0u;
            for (uint32_t expected : expectedRelocationSet) {
                if (actualRelocationSet.count(expected) == 0u) {
                    missing = expected;
                    break;
                }
            }
            std::ostringstream relocationError;
            relocationError << "The PS2 Stories XTX memory-link table does not match the objects stored in the file.";
            if (missing != 0u) {
                relocationError << " Missing pointer field 0x" << std::hex << std::uppercase << missing << std::dec << ".";
            }
            errorMessage = relocationError.str();
            return false;
        }

        if ((dataBytes.size() & 0x7FFu) != 0u) {
            errorMessage = "The PS2 Stories XTX file size must be a multiple of 2048 bytes.";
            return false;
        }
        for (size_t i = logicalSize; i < dataBytes.size(); ++i) {
            if (dataBytes[i] != 0u) {
                errorMessage = "The PS2 Stories XTX has unexpected data after the memory-link table. This remaining space must contain zeros.";
                return false;
            }
        }

        const bool retailObjectOrder =
            firstNode != UINT32_MAX && firstHeader != UINT32_MAX &&
            lastRasterEnd <= firstNode && firstNode <= firstHeader;
        if (!retailObjectOrder) {
            errorMessage =
                "The PS2 Stories XTX stores its contents in the wrong order for the game. "
                "Expected pixel data, then 0x60-byte texture list entries, then 16-byte texture headers, then the memory-link table.";
            return false;
        }
    }

    std::ostringstream stream;
    stream << "Texture archive validation: PASS\n";
    stream << "Bytes: " << dataBytes.size() << "\n";
    stream << "Textures: " << trial.textures().size() << "\n";
    if (ps2StoriesRuntimeXet) {
        stream << "PS2 runtime preface: recognized working profile\n";
        stream << "PS2 serialized flag layout: PASS\n";
        stream << "PS2 runtime node size/tail: 0x60 bytes / PASS\n";
        stream << "PS2 object ordering: recognized working profile\n";
    }
    for (size_t i = 0; i < trial.textures().size(); ++i) {
        const LeedsTextureEntry& entry = trial.textures()[i];
        const uint64_t end = uint64_t(entry.rasterOffset) + uint64_t(entry.blockSize);
        if (entry.textureHeaderOffset + 16u > dataBytes.size() ||
            entry.rasterOffset >= dataBytes.size() ||
            end > dataBytes.size()) {
            errorMessage = "The texture archive header or pixel data points outside the file.";
            return false;
        }
        stream << "[" << i << "] " << entry.name << " " << entry.width << "x" << entry.height
               << " " << int(entry.bpp) << "bpp mips=" << int(entry.mipCount)
               << " swizzle=" << int(entry.swizzleMask)
               << " header=0x" << std::hex << entry.textureHeaderOffset
               << " raster=0x" << entry.rasterOffset
               << " bytes=0x" << entry.blockSize << std::dec << "\n";
    }
    report = stream.str();
    errorMessage.clear();
    return true;
}

bool LeedsTextureArchive::canRenameTexture(size_t textureIndex) const {
    if (textureIndex >= entries.size() || isMobileLcs()) return false;
    const LeedsTextureEntry& entry = entries[textureIndex];
    if (entry.kind == TextureKind::ManhuntPsp || entry.kind == TextureKind::ManhuntPs2 ||
        entry.kind == TextureKind::Gim) return false;
    if (isNativePspDictionary()) return true;
    if (entry.kind == TextureKind::RwPsp) return isLcsBetaRwTxdBytes(dataBytes);
    if (entry.kind == TextureKind::Dds && !isManhuntPc()) return false;
    if (entry.kind != TextureKind::Ps2 && entry.kind != TextureKind::Psp && entry.kind != TextureKind::Dds)
        return false;
    const size_t nameOffset = size_t(entry.containerBase) + (entry.kind == TextureKind::Dds ? 0x08u : 0x10u);
    return checkedTextureRange(nameOffset, 64u, dataBytes.size());
}

bool LeedsTextureArchive::renameTexture(size_t textureIndex, const std::string& newName, std::string& errorMessage) {
    if (!entries.empty() && (entries.front().kind == TextureKind::ManhuntPsp || entries.front().kind == TextureKind::ManhuntPs2)) {
        errorMessage = "Manhunt PSP texture collections are read-only. Images can be exported.";
        return false;
    }

    if (isMobileLcs()) {
        errorMessage = "LCS Mobile textures can be viewed and exported. Editing this format is not available.";
        return false;
    }

    if (textureIndex >= entries.size()) {
        errorMessage = "The selected texture does not exist.";
        return false;
    }
    if (!canRenameTexture(textureIndex)) {
        errorMessage = "Names in this texture file cannot be edited.";
        return false;
    }
    if (newName.empty()) {
        errorMessage = "Texture name cannot be empty.";
        return false;
    }
    if (newName.size() >= 64) {
        errorMessage = "Texture name must be 63 characters or less.";
        return false;
    }
    for (unsigned char c : newName) {
        if (c < 32 || c >= 127) {
            errorMessage = "Texture names can use standard English letters, numbers, punctuation and spaces.";
            return false;
        }
    }

    if (isNativePspDictionary()) {
        for (size_t index = 0; index < entries.size(); ++index) {
            if (index != textureIndex && lowerAsciiTextureName(entries[index].name) == lowerAsciiTextureName(newName)) {
                errorMessage = "A texture with that name already exists.";
                return false;
            }
        }
        std::vector<PspRawTextureItem> items;
        if (!collectPspRawTextures(dataBytes, entries, items, errorMessage)) return false;
        items[textureIndex].name = newName;
        return commitPspTextures(*this, items, path, errorMessage);
    }
    LeedsTextureEntry entry = entries[textureIndex];
    if (entry.kind == TextureKind::Gim) {
        errorMessage = "Rename the GIM file to change its texture name."; return false;
    }
    if (entry.kind == TextureKind::RwPsp) {
        if (!isLcsBetaRwTxdBytes(dataBytes)) {
            errorMessage = "You can view and export this RenderWare TXD. Editing is supported only for the LCS beta TXD format (0x1003FFFF).";
            return false;
        }
        if (newName.empty() || newName.size() > 31u || !isPrintableName(newName)) {
            errorMessage = "LCS beta TXD texture names must contain 1 to 31 standard English letters, numbers, punctuation or spaces.";
            return false;
        }
        for (size_t i = 0u; i < entries.size(); ++i) {
            if (i == textureIndex) continue;
            std::string a = entries[i].name;
            std::string b = newName;
            std::transform(a.begin(), a.end(), a.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
            std::transform(b.begin(), b.end(), b.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
            if (a == b) {
                errorMessage = "A texture with that name already exists.";
                return false;
            }
        }

        std::vector<std::vector<uint8_t>> nativeChunks;
        if (!collectLcsBetaTxdNativeChunks(
                dataBytes,
                nativeChunks,
                errorMessage)) {
            return false;
        }
        if (nativeChunks.size() != entries.size() ||
            textureIndex >= nativeChunks.size()) {
            errorMessage = "The LCS beta TXD contains two texture lists that do not match.";
            return false;
        }
        if (!patchLcsBetaNativeChunkName(
                nativeChunks[textureIndex],
                newName,
                errorMessage)) {
            return false;
        }

        std::vector<uint8_t> rebuilt;
        if (!rebuildLcsBetaTxdFromNativeChunks(
                dataBytes,
                nativeChunks,
                rebuilt,
                errorMessage)) {
            return false;
        }
        dataBytes = std::move(rebuilt);
        loadedPlatform = LeedsPlatform::Auto;
        return parse(loadedPlatform, errorMessage);
    }

    const size_t nameOffset = size_t(entry.containerBase) + (entry.kind == TextureKind::Dds ? 0x08u : 0x10u);
    if (!checkedTextureRange(nameOffset, 64u, dataBytes.size())) {
        errorMessage = "The texture name points outside the file.";
        return false;
    }

    std::fill(dataBytes.begin() + nameOffset, dataBytes.begin() + nameOffset + 64u, 0);
    std::copy(newName.begin(), newName.end(), dataBytes.begin() + nameOffset);

    if (!parse(loadedPlatform, errorMessage)) {
        return false;
    }

    // Renaming must never mutate PS2 transfer metadata. In particular, player
    // texture names do not imply reserved1 == 0.

    return true;
}

bool LeedsTextureArchive::isMobileLcs() const {
    if (!entries.empty()) return entries.front().kind == TextureKind::RwMobile;
    return dataBytes.size() >= 40u && readU32(dataBytes, 0u) == 0x16u &&
        readU32(dataBytes, 8u) == 0x310u && readU32(dataBytes, 12u) == 1u &&
        readU32(dataBytes, 16u) == 4u && readU16(dataBytes, 24u) == 0u &&
        readU32(dataBytes, 28u) == 3u && readU32(dataBytes, 32u) == 0u;
}

bool LeedsTextureArchive::decodeTextureMip(size_t textureIndex, uint32_t level, RgbaImage& image, std::string& errorMessage, MobileTextureLayout layout) const {
    image.pspRaster = false;
    image.pspClampU = false;
    image.pspClampV = false;
    image.mipLevels.clear();
    image.ps2Alpha.clear();
    image.ps2FiveBitColor = false;
    if (textureIndex >= entries.size()) { errorMessage = "The selected texture does not exist."; return false; }
    const auto& entry = entries[textureIndex];
    if (entry.kind == TextureKind::Gim) {
        if (textureIndex >= gimImages.size()) { errorMessage = "The GIM image settings are missing."; return false; }
        return storylandDecodeGim(dataBytes, gimImages[textureIndex], level, image, errorMessage);
    }
    if ((entry.kind == TextureKind::Ps2 || entry.kind == TextureKind::Psp) && level != 0u) {
        RgbaImage decoded;
        if (!decodeTexture(textureIndex, decoded, errorMessage)) return false;
        if (level > decoded.mipLevels.size()) {
            errorMessage = "The selected smaller image level does not exist.";
            return false;
        }
        auto& mip = decoded.mipLevels[level - 1u];
        image.width = mip.width;
        image.height = mip.height;
        image.rgba = std::move(mip.rgba);
        image.ps2Alpha = std::move(mip.ps2Alpha);
        image.ps2FiveBitColor = mip.ps2FiveBitColor;
        image.pspRaster = decoded.pspRaster;
        image.pspClampU = decoded.pspClampU;
        image.pspClampV = decoded.pspClampV;
        return finishDecodedTexture(image);
    }
    if (entry.kind != TextureKind::RwMobile) {
        if (level == 0u) return decodeTexture(textureIndex, image, errorMessage);
        errorMessage = "Selecting a smaller image level is supported only for LCS Mobile textures."; return false;
    }
    if (level >= entry.mobileMipOffsets.size()) { errorMessage = "The selected smaller image level does not exist."; return false; }
    if (layout == MobileTextureLayout::Automatic) {
        if (entry.reserved1) layout = MobileTextureLayout::Ps2;
        else if (entry.bpp > 8u) layout = MobileTextureLayout::Stored;
        else {
            if (mobileLayoutCache.size() != entries.size())
                mobileLayoutCache.assign(entries.size(), MobileTextureLayout::Automatic);
            if (mobileLayoutCache[textureIndex] == MobileTextureLayout::Automatic) {
                // Retail mobile dictionaries can mix direct pixels with retained
                // console rasters without a distinguishing header flag. Compare
                // neighboring decoded colors, and keep a manual UI override.
                uint64_t bestScore = std::numeric_limits<uint64_t>::max();
                MobileTextureLayout bestLayout = MobileTextureLayout::Stored;
                for (auto candidate : {MobileTextureLayout::Stored, MobileTextureLayout::Ps2, MobileTextureLayout::Psp}) {
                    RgbaImage decoded;
                    std::string candidateError;
                    if (!decodeTextureMip(textureIndex, 0u, decoded, candidateError, candidate)) continue;
                    uint64_t score = 0u;
                    const int stepX = std::max(1, decoded.width / 128);
                    const int stepY = std::max(1, decoded.height / 128);
                    for (int y = 0; y < decoded.height; y += stepY) {
                        for (int x = 0; x < decoded.width; x += stepX) {
                            const size_t pixel = (size_t(y) * decoded.width + x) * 4u;
                            for (size_t channel = 0u; channel < 4u; ++channel) {
                                if (x + 1 < decoded.width) score += std::abs(int(decoded.rgba[pixel + channel]) - int(decoded.rgba[pixel + 4u + channel]));
                                if (y + 1 < decoded.height) score += std::abs(int(decoded.rgba[pixel + channel]) - int(decoded.rgba[pixel + size_t(decoded.width) * 4u + channel]));
                            }
                        }
                    }
                    if (score < bestScore) { bestScore = score; bestLayout = candidate; }
                }
                mobileLayoutCache[textureIndex] = bestLayout;
            }
            layout = mobileLayoutCache[textureIndex];
        }
    }
    image.width = std::max(1, entry.width >> level); image.height = std::max(1, entry.height >> level);
    const size_t count = size_t(image.width) * image.height;
    const size_t offset = entry.mobileMipOffsets[level], bytes = entry.mobileMipSizes[level];
    if (offset > dataBytes.size() || bytes > dataBytes.size() - offset) { errorMessage = "The selected smaller image level has incomplete pixel data."; return false; }
    image.rgba.assign(count * 4u, 255u);
    if (entry.bpp == 32u) {
        if (bytes < count * 4u) { errorMessage = "The 32-bit smaller image level is incomplete."; return false; }
        std::copy_n(dataBytes.begin() + offset, count * 4u, image.rgba.begin());
        for (size_t i = 3; i < image.rgba.size(); i += 4u) image.rgba[i] = uint8_t(std::min(255u, uint32_t(image.rgba[i]) * 255u / 128u));
    } else if (entry.bpp == 16u) {
        if (bytes < count * 2u) { errorMessage = "The 16-bit smaller image level is incomplete."; return false; }
        for (size_t i = 0; i < count; ++i) {
            const uint16_t color = readU16(dataBytes, offset + i * 2u);
            image.rgba[i*4u] = uint8_t((color & 31u) * 255u / 31u);
            image.rgba[i*4u+1u] = uint8_t(((color >> 5u) & 31u) * 255u / 31u);
            image.rgba[i*4u+2u] = uint8_t(((color >> 10u) & 31u) * 255u / 31u);
            image.rgba[i*4u+3u] = (color & 0x8000u) ? 255u : 0u;
        }
    } else {
        std::vector<uint8_t> pixels(dataBytes.begin() + offset, dataBytes.begin() + offset + bytes);
        const size_t stride = (size_t(image.width) * entry.bpp + 7u) / 8u;
        // The tightly packed tail levels do not contain a full PSP tile.
        if (layout == MobileTextureLayout::Psp && (stride < 16u || image.height < 8))
            layout = MobileTextureLayout::Stored;
        if (layout == MobileTextureLayout::Psp) {
            if (stride % 16u || image.height % 8u) {
                errorMessage = "This size has no complete PSP pixel blocks."; return false;
            }
            std::vector<uint8_t> linear(pixels.size());
            for (int y=0; y<image.height; ++y) for (size_t x=0; x<stride; ++x) {
                const size_t source = ((size_t(y) / 8u) * (stride / 16u) + x / 16u) * 128u + (size_t(y) % 8u) * 16u + x % 16u;
                if (source >= pixels.size()) { errorMessage = "PSP pixel block is incomplete."; return false; }
                linear[size_t(y) * stride + x] = pixels[source];
            }
            pixels.swap(linear);
        }
        std::vector<uint8_t> indices = entry.bpp == 4u
            ? expandNibblesLoFirst(pixels.data(), pixels.size(), pixels.size() * 2u) : pixels;
        if (layout == MobileTextureLayout::Ps2 && image.height >= 4)
            indices = unswizzlePs2Indices(indices, image.width, image.height);
        if (indices.size() < count) { errorMessage = "The palette-based smaller image level is incomplete."; return false; }
        if ((layout == MobileTextureLayout::Ps2 && entry.bpp == 8u) || entry.reserved1) convertClutPs2(indices);
        for (size_t i = 0; i < count; ++i) {
            const size_t palette = size_t(entry.mobilePaletteOffset) + size_t(indices[i]) * 4u;
            if (palette + 4u > dataBytes.size() || size_t(indices[i]) * 4u + 4u > entry.mobilePaletteBytes) {
                errorMessage = "Mobile texture references a missing palette color."; return false;
            }
            for (size_t channel = 0; channel < 3u; ++channel) image.rgba[i*4u+channel] = dataBytes[palette+channel];
            image.rgba[i*4u+3u] = uint8_t(std::min(255u, uint32_t(dataBytes[palette+3u]) * 255u / 128u));
        }
    }
    errorMessage.clear();
    return true;
}
