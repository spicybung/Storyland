#pragma once

#include "storyland_psp_kirk.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Type-1 PRX modules share a header layout but use different keys for firmware
// modules and disc executables. The KIRK header and data are authenticated
// before returning any plaintext; the caller must still validate the ELF.
// Tag and key data: https://github.com/hrydgard/ppsspp/blob/master/Core/ELF/PrxDecrypter.cpp
inline bool storylandPspDecryptPrxType1(const std::vector<std::uint8_t>& file,
                                        std::vector<std::uint8_t>& plain,
                                        std::string& error) {
    constexpr std::array<std::uint32_t, 36> firmwareWords{{
        0x67877069,0x3abd5617,0xc23ab1dc,0xab57507d,0x066a7f40,0x24def9b9,
        0x06f759e4,0xdcf524b1,0x13793e5e,0x0359022d,0xaae7e1a2,0x76b9b2fa,
        0x9a160340,0x87822fba,0x19e28fbb,0x9e338a02,0xd8007e9a,0xea317af1,
        0x630671de,0x0b67ca7c,0x865192af,0xea3c3526,0x2b448c8e,0x8b599254,
        0x4602e9cb,0x4de16cda,0xe164d5bb,0x07ecd88e,0x99ffe5f8,0x768800c1,
        0x53b091ed,0x84047434,0xb426dbbc,0x36f948bb,0x46142158,0x749bb492
    }};
    constexpr std::array<std::uint32_t, 36> executableWords{{
        0xda8e36fa,0x5dd97447,0x76c19874,0x97e57eaf,0x1cab09bd,0x9835bac6,
        0x03d39281,0x03b205cf,0x2882e734,0xe714f663,0xb96e2775,0xbd8aafc7,
        0x1dd3ec29,0xeca4a16c,0x5f69ec87,0x85981e92,0x7cfcae21,0xbae9dd16,
        0xe6a97804,0x2eee02fc,0x61df8a3d,0xdd310564,0x9697e149,0xc2453f3b,
        0xf91d8456,0x39da6bc8,0xb3e5fef5,0x89c593a3,0xfb5c8abc,0x6c0b7212,
        0xe10dd3cb,0x98d0b2a8,0x5fd61847,0xf0dc2357,0x7701166a,0x0f5c3b68
    }};
    constexpr std::size_t prxHeaderSize = 0x150;
    const bool wrapped = file.size() >= 4 && file[0] == '~' && file[1] == 'S' &&
                         file[2] == 'C' && file[3] == 'E';
    const std::size_t base = wrapped ? 0x40 : 0;
    if (file.size() < base || file.size() - base < prxHeaderSize ||
        file[base] != '~' || file[base+1] != 'P' || file[base+2] != 'S' || file[base+3] != 'P') {
        error = "Truncated or invalid PSP PRX header.";
        return false;
    }
    const auto read32 = [&file, base](std::size_t offset) {
        return std::uint32_t(file[base+offset]) | (std::uint32_t(file[base+offset+1]) << 8) |
               (std::uint32_t(file[base+offset+2]) << 16) | (std::uint32_t(file[base+offset+3]) << 24);
    };
    const std::uint32_t tag = read32(0xd0);
    if (tag != 0x3ace4dceu && tag != 0xc0cb167cu) {
        error = "Unsupported PSP PRX encryption tag.";
        return false;
    }
    const auto& expandedWords = tag == 0x3ace4dceu ? firmwareWords : executableWords;
    const std::uint32_t keySlot = tag == 0x3ace4dceu ? 0x5bu : 0x5du;
    const std::uint32_t size = read32(0x2c);
    const std::uint32_t dataSize = read32(0xb0);
    if (size < prxHeaderSize || size > file.size()-base || !dataSize || dataSize > size) {
        error = "Invalid PSP PRX declared length.";
        return false;
    }
    std::array<std::uint8_t, 0x90> key{};
    for (std::size_t i=0; i<key.size(); ++i)
        key[i] = std::uint8_t(expandedWords[i/4] >> (8*(i%4)));
    std::array<std::uint8_t, prxHeaderSize> mapped{};
    const auto copy = [&file, base, &mapped](std::size_t dest, std::size_t source, std::size_t count) {
        std::copy_n(file.begin()+base+source, count, mapped.begin()+dest);
    };
    copy(0x00, 0xd0, 0x40);
    copy(0x40, 0x110, 0x40);
    copy(0x80, 0x80, 0x50);
    copy(0xd0, 0, 0x80);
    std::vector<std::uint8_t> transformed;
    if (!storylandPspKirkDecrypt7(keySlot, mapped.data()+0x10, 0xa0, transformed, error)) return false;
    if (transformed.size() != 0xa0) { error = "Invalid PSP KIRK header decrypt length."; return false; }
    std::copy(transformed.begin(), transformed.end(), mapped.begin()+0x10);
    std::array<std::uint8_t, 20+0x28+0x90+0x80> hashInput{};
    std::copy_n(key.begin(), 20, hashInput.begin());
    std::copy(mapped.begin()+0x18, mapped.end(), hashInput.begin()+20);
    std::array<std::uint8_t, 20> digest{};
    if (!storylandPspKirkSha1(hashInput.data(), hashInput.size(), digest, error)) return false;
    if (!std::equal(digest.begin(), digest.end(), mapped.begin()+4)) {
        error = "PSP PRX header authentication failed.";
        return false;
    }
    std::array<std::uint8_t, 0x70> encodedHeader{};
    for (std::size_t i=0; i<encodedHeader.size(); ++i) encodedHeader[i] = mapped[0x40+i] ^ key[0x14+i];
    if (!storylandPspKirkDecrypt7(keySlot, encodedHeader.data(), encodedHeader.size(), transformed, error)) return false;
    if (transformed.size() != encodedHeader.size()) { error = "Invalid PSP KIRK key decrypt length."; return false; }
    std::vector<std::uint8_t> command(file.begin()+base+0x40, file.begin()+base+size);
    std::copy(mapped.begin()+0x40, mapped.end(), command.begin());
    for (std::size_t i=0; i<encodedHeader.size(); ++i) command[i] = transformed[i] ^ key[0x20+i];
    std::vector<std::uint8_t> output;
    if (!storylandPspKirkDecrypt1(command.data(), command.size(), output, error)) return false;
    if (output.size() < dataSize) { error = "Truncated PSP PRX decrypted payload."; return false; }
    output.resize(dataSize);
    plain.swap(output);
    error.clear();
    return true;
}

inline bool storylandPspDecryptPrx3Ace4Dce(const std::vector<std::uint8_t>& file,
                                          std::vector<std::uint8_t>& plain,
                                          std::string& error) {
    const bool wrapped = file.size() >= 4 && file[0] == '~' && file[1] == 'S' &&
                         file[2] == 'C' && file[3] == 'E';
    const std::size_t tagOffset = (wrapped ? 0x40u : 0u) + 0xd0u;
    if (file.size() < tagOffset + 4u || file[tagOffset] != 0xce ||
        file[tagOffset + 1] != 0x4d || file[tagOffset + 2] != 0xce ||
        file[tagOffset + 3] != 0x3a) {
        error = "Unsupported PSP PRX encryption tag.";
        return false;
    }
    return storylandPspDecryptPrxType1(file, plain, error);
}
