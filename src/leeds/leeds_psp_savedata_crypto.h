#pragma once

#if defined(STORYLAND_SAVEDATA_OPENSSL)
#include "src/leeds/leeds_psp_savedata_openssl.h"
namespace storylandPspSavedataBackend = storylandPspSavedataAes;
#elif defined(STORYLAND_PSP_AV_FFMPEG)
#include "src/psp/storyland_psp_kirk.h"
namespace storylandPspSavedataBackend = storylandPspKirkDetail;
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

// PSP savedata cipher and MAC derived from PPSSPP sceChnnlsv and
// SavedataParam (Copyright 2012- PPSSPP Project, GPL-2.0-or-later).
// Console-bound modes 2, 4 and 6 require a console fuse key and are not supported.
namespace storyland_psp_savedata_crypto {
using Block = std::array<std::uint8_t, 16>;
constexpr std::size_t MaximumDataBytes = 64u * 1024u * 1024u;

#if defined(STORYLAND_PSP_AV_FFMPEG) || defined(STORYLAND_SAVEDATA_OPENSSL)
inline bool modeKeys(unsigned mode, Block& macKey, Block& seedKey, Block& streamKey,
                     Block& salt, Block& seedBefore, Block& seedAfter, std::string& error) {
    switch (mode) {
    case 1:
        macKey = {0x98,0x02,0xc4,0xe6,0xec,0x9e,0x9e,0x2f,0xfc,0x63,0x4c,0xe4,0x2f,0xbb,0x46,0x68};
        seedKey = {0x99,0x24,0x4c,0xd2,0x58,0xf5,0x1b,0xcb,0xb0,0x61,0x9c,0xa7,0x38,0x30,0x07,0x5f};
        streamKey = {0xaf,0xfe,0x8e,0xb1,0x3d,0xd1,0x7e,0xd8,0x0a,0x61,0x24,0x1c,0x95,0x92,0x56,0xb6};
        break;
    case 3:
        macKey = {0x84,0x85,0xc8,0x48,0x75,0x08,0x43,0xbc,0x9b,0x9a,0xec,0xa7,0x9c,0x7f,0x60,0x18};
        seedKey = {0xc8,0x71,0xfd,0xb3,0xbc,0xc5,0xd2,0xf2,0xe2,0xd7,0x72,0x9d,0xdf,0x82,0x68,0x82};
        streamKey = {0x1c,0x9b,0xc4,0x90,0xe3,0x06,0x64,0x81,0xfa,0x59,0xfd,0xb6,0x00,0xbb,0x28,0x70};
        salt = {0xfa,0xaa,0x50,0xec,0x2f,0xde,0x54,0x93,0xad,0x14,0xb2,0xce,0xa5,0x30,0x05,0xdf};
        seedBefore = {0xd8,0xc0,0xb0,0xf3,0x3e,0x6b,0x76,0x85,0xfd,0xfb,0x4d,0x7d,0x45,0x1e,0x92,0x03};
        seedAfter = {0x36,0xa5,0x3e,0xac,0xc5,0x26,0x9e,0xa3,0x83,0xd9,0xec,0x25,0x6c,0x48,0x48,0x72};
        break;
    case 5:
        macKey = {0x32,0x29,0x5b,0xd5,0xea,0xf7,0xa3,0x42,0x16,0xc8,0x8e,0x48,0xff,0x50,0xd3,0x71};
        seedKey = {0x5d,0xc7,0x11,0x39,0xd0,0x19,0x38,0xbc,0x02,0x7f,0xdd,0xdc,0xb0,0x83,0x7d,0x9d};
        streamKey = {0x03,0xb3,0x02,0xe8,0x5f,0xf3,0x81,0xb1,0x3b,0x8d,0xaa,0x2a,0x90,0xff,0x5e,0x61};
        salt = {0xcb,0x15,0xf4,0x07,0xf9,0x6a,0x52,0x3c,0x04,0xb9,0xb2,0xee,0x5c,0x53,0xfa,0x86};
        seedBefore = {0xec,0x6d,0x29,0x59,0x26,0x35,0xa5,0x7f,0x97,0x2a,0x0d,0xbc,0xa3,0x26,0x33,0x00};
        seedAfter = {0x70,0x44,0xa3,0xae,0xef,0x5d,0xa5,0xf2,0x85,0x7f,0xf2,0xd6,0x94,0xf5,0x36,0x3b};
        break;
    default:
        error = "Unsupported PSP savedata encryption mode.";
        return false;
    }
    return true;
}

inline bool validGameKey(unsigned mode, const Block* key, std::string& error) {
    if (mode == 1 && key) { error = "PSP savedata mode 1 does not use a game key."; return false; }
    if ((mode == 3 || mode == 5) && (!key ||
        std::all_of(key->begin(), key->end(), [](std::uint8_t value) { return value == 0; }))) {
        error = "The PSP game's savedata key is required.";
        return false;
    }
    return true;
}

inline void xorBlock(Block& target, const Block& value) {
    for (std::size_t index = 0; index < target.size(); ++index) target[index] ^= value[index];
}

inline bool fileMac(unsigned mode, const Block* gameKey, const std::vector<std::uint8_t>& data,
                    Block& output, std::string& error) {
    Block macKey{}, seedKey{}, streamKey{}, salt{}, before{}, after{};
    if (!modeKeys(mode, macKey, seedKey, streamKey, salt, before, after, error) ||
        !validGameKey(mode, gameKey, error)) return false;
    if (data.size() < 17 || data.size() > MaximumDataBytes + 16) {
        error = "Invalid PSP savedata file size."; return false;
    }
    std::vector<std::uint8_t> padded = data;
    padded.resize((padded.size() + 15u) & ~std::size_t(15), 0);
    Block result{};
    if (!storylandPspSavedataBackend::cmac(macKey, padded.data(), padded.size(), result, error)) return false;
    xorBlock(result, salt);
    if (gameKey) {
        xorBlock(result, *gameKey);
        std::vector<std::uint8_t> encrypted;
        if (!storylandPspSavedataBackend::cryptCbc(true, macKey, {}, result.data(), result.size(), encrypted, error))
            return false;
        std::copy_n(encrypted.begin(), result.size(), result.begin());
    }
    output = result;
    error.clear();
    return true;
}

inline bool metadataParametersOffset(const std::vector<std::uint8_t>& metadata,
                                     std::size_t& offset, std::string& error) {
    const auto word = [&](std::size_t position) {
        return std::uint32_t(metadata[position]) | std::uint32_t(metadata[position + 1]) << 8 |
            std::uint32_t(metadata[position + 2]) << 16 | std::uint32_t(metadata[position + 3]) << 24;
    };
    if (metadata.size() < 20 || metadata.size() > 256u * 1024u ||
        word(0) != 0x46535000u || word(4) != 0x101u) {
        error = "Invalid PSP savedata PARAM.SFO header."; return false;
    }
    const auto keyBase = std::size_t(word(8)), dataBase = std::size_t(word(12));
    const auto count = std::size_t(word(16));
    if (count > 256 || 20u + count * 16u > keyBase || keyBase > dataBase || dataBase > metadata.size()) {
        error = "Invalid PSP savedata PARAM.SFO table."; return false;
    }
    bool found = false;
    for (std::size_t index = 0; index < count; ++index) {
        const auto row = 20u + index * 16u;
        const auto key = std::size_t(metadata[row]) | std::size_t(metadata[row + 1]) << 8;
        const auto format = std::uint16_t(metadata[row + 2]) | std::uint16_t(metadata[row + 3]) << 8;
        const auto used = std::size_t(word(row + 4)), capacity = std::size_t(word(row + 8));
        const auto data = std::size_t(word(row + 12));
        if (key >= dataBase - keyBase || used > capacity || data > metadata.size() - dataBase ||
            capacity > metadata.size() - dataBase - data) {
            error = "Invalid PSP savedata PARAM.SFO field."; return false;
        }
        const auto nameStart = metadata.begin() + keyBase + key;
        const auto nameEnd = std::find(nameStart, metadata.begin() + dataBase, std::uint8_t(0));
        if (nameStart == nameEnd || nameEnd == metadata.begin() + dataBase) {
            error = "Invalid PSP savedata PARAM.SFO key."; return false;
        }
        if (std::string(nameStart, nameEnd) == "SAVEDATA_PARAMS") {
            if (found || format != 0x0004 || used != 128 || capacity < 128) {
                error = "Invalid PSP savedata protection metadata."; return false;
            }
            offset = dataBase + data;
            found = true;
        }
    }
    if (!found) { error = "PSP savedata protection metadata is missing."; return false; }
    return true;
}

inline bool metadataMac(unsigned mode, const std::vector<std::uint8_t>& data,
                        Block& output, std::string& error) {
    Block macKey{}, seedKey{}, streamKey{}, salt{}, before{}, after{};
    if (!modeKeys(mode, macKey, seedKey, streamKey, salt, before, after, error)) return false;
    Block result{};
    if (!storylandPspSavedataBackend::cmac(macKey, data.data(), data.size(), result, error)) return false;
    xorBlock(result, salt);
    output = result;
    return true;
}

// Checks the portable SFO hashes. The console-bound hash at +0x20 is not verified.
inline bool verifyMetadata(const std::vector<std::uint8_t>& metadata, unsigned& mode,
                           std::string& error) {
    std::size_t offset = 0;
    if (!metadataParametersOffset(metadata, offset, error)) return false;
    const auto flags = metadata[offset];
    if (!(flags & 1u) || (flags & 0x80u) || (flags & 0x1eu) ||
        ((flags & 0x60u) == 0x60u)) {
        error = "Unsupported PSP savedata protection flags."; return false;
    }
    const unsigned detectedMode = (flags & 0x40u) ? 5u : (flags & 0x20u) ? 3u : 1u;
    std::vector<std::uint8_t> candidate = metadata;
    std::fill_n(candidate.begin() + offset + 0x10u, 16, 0);
    Block result{};
    if (!metadataMac(1, candidate, result, error) ||
        !storylandPspSavedataBackend::constantEqual(result.data(), metadata.data() + offset + 0x10u, 16)) {
        error = "PSP savedata PARAM.SFO authentication failed."; return false;
    }
    if (detectedMode != 1) {
        std::fill_n(candidate.begin() + offset + 0x70u, 16, 0);
        if (!metadataMac(detectedMode, candidate, result, error) ||
            !storylandPspSavedataBackend::constantEqual(result.data(), metadata.data() + offset + 0x70u, 16)) {
            error = "PSP savedata PARAM.SFO mode authentication failed."; return false;
        }
    }
    mode = detectedMode;
    error.clear();
    return true;
}

inline bool transform(unsigned mode, const Block* gameKey, const Block& fileIv,
                      std::vector<std::uint8_t>& payload, std::string& error) {
    Block macKey{}, seedKey{}, streamKey{}, salt{}, before{}, after{};
    if (!modeKeys(mode, macKey, seedKey, streamKey, salt, before, after, error) ||
        !validGameKey(mode, gameKey, error)) return false;
    if (payload.empty() || payload.size() % 16 || payload.size() > MaximumDataBytes + 15) {
        error = "Invalid PSP savedata cipher input size."; return false;
    }
    Block encryptedSeed = fileIv;
    if (gameKey) xorBlock(encryptedSeed, *gameKey);
    xorBlock(encryptedSeed, before);
    std::vector<std::uint8_t> transformed;
    if (!storylandPspSavedataBackend::cryptCbc(false, seedKey, {}, encryptedSeed.data(),
                                        encryptedSeed.size(), transformed, error)) return false;
    Block seed{};
    std::copy_n(transformed.begin(), seed.size(), seed.begin());
    xorBlock(seed, after);
    std::uint32_t counter = 1;
    for (std::size_t offset = 0; offset < payload.size();) {
        const std::size_t length = std::min<std::size_t>(2048, payload.size() - offset);
        std::vector<std::uint8_t> counters(length);
        Block iv{};
        if (counter != 1) {
            std::copy_n(seed.begin(), 12, iv.begin());
            const std::uint32_t previous = counter - 1;
            for (unsigned byte = 0; byte < 4; ++byte) iv[12 + byte] = std::uint8_t(previous >> (byte * 8));
        }
        for (std::size_t position = 0; position < length; position += 16, ++counter) {
            std::copy_n(seed.begin(), 12, counters.begin() + position);
            for (unsigned byte = 0; byte < 4; ++byte)
                counters[position + 12 + byte] = std::uint8_t(counter >> (byte * 8));
        }
        if (!storylandPspSavedataBackend::cryptCbc(false, streamKey, iv, counters.data(), length, transformed, error))
            return false;
        for (std::size_t position = 0; position < length; ++position)
            payload[offset + position] ^= transformed[position];
        offset += length;
    }
    error.clear();
    return true;
}

// expectedMac is the DATA.BIN entry from PARAM.SFO's SAVEDATA_FILE_LIST.
inline bool decrypt(unsigned mode, const Block* gameKey, const std::vector<std::uint8_t>& encrypted,
                    const Block& expectedMac, std::vector<std::uint8_t>& plaintext, std::string& error) {
    Block actual{};
    if (!fileMac(mode, gameKey, encrypted, actual, error)) return false;
    if (!storylandPspSavedataBackend::constantEqual(actual.data(), expectedMac.data(), actual.size())) {
        error = "PSP savedata authentication failed."; return false;
    }
    Block iv{};
    std::copy_n(encrypted.begin(), iv.size(), iv.begin());
    const std::size_t length = encrypted.size() - iv.size();
    std::vector<std::uint8_t> result(encrypted.begin() + iv.size(), encrypted.end());
    result.resize((length + 15u) & ~std::size_t(15), 0);
    if (!transform(mode, gameKey, iv, result, error)) return false;
    result.resize(length);
    plaintext.swap(result);
    return true;
}

// fileIv must come from a cryptographically secure random source supplied by the caller.
inline bool encrypt(unsigned mode, const Block* gameKey, const std::vector<std::uint8_t>& plaintext,
                    const Block& fileIv, std::vector<std::uint8_t>& encrypted, Block& mac,
                    std::string& error) {
    if (plaintext.empty() || plaintext.size() > MaximumDataBytes) {
        error = "Invalid PSP savedata plaintext size."; return false;
    }
    std::vector<std::uint8_t> payload = plaintext;
    payload.resize((payload.size() + 15u) & ~std::size_t(15), 0);
    if (!transform(mode, gameKey, fileIv, payload, error)) return false;
    payload.resize(plaintext.size());
    std::vector<std::uint8_t> result;
    result.reserve(fileIv.size() + payload.size());
    result.insert(result.end(), fileIv.begin(), fileIv.end());
    result.insert(result.end(), payload.begin(), payload.end());
    Block resultMac{};
    if (!fileMac(mode, gameKey, result, resultMac, error)) return false;
    encrypted.swap(result);
    mac = resultMac;
    return true;
}
#else
inline bool verifyMetadata(const std::vector<std::uint8_t>&, unsigned&, std::string& error) {
    error = "PSP savedata requires an AES crypto backend."; return false;
}
inline bool decrypt(unsigned, const Block*, const std::vector<std::uint8_t>&, const Block&,
                    std::vector<std::uint8_t>&, std::string& error) {
    error = "PSP savedata requires an AES crypto backend."; return false;
}
inline bool encrypt(unsigned, const Block*, const std::vector<std::uint8_t>&, const Block&,
                    std::vector<std::uint8_t>&, Block&, std::string& error) {
    error = "PSP savedata requires an AES crypto backend."; return false;
}
#endif
}
