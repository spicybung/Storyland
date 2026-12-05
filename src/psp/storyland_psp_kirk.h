#pragma once


#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#if defined(STORYLAND_PSP_AV_FFMPEG) || defined(STORYLAND_SAVEDATA_OPENSSL)
#if defined(STORYLAND_PSP_AV_FFMPEG)
extern "C" {
#include <libavutil/aes.h>
#include <libavutil/mem.h>
#include <libavutil/sha.h>
}

// The PSP KIRK hardware key slots and command format are documented at
// https://www.psdevwiki.com/psp/Kirk and https://www.psdevwiki.com/psp/Keys.
namespace storylandPspKirkDetail {
using Block = std::array<std::uint8_t, 16>;
using CipherContext = std::unique_ptr<AVAES, decltype(&av_free)>;

inline bool cryptCbc(bool encrypt, const Block& key, const Block& iv,
                     const std::uint8_t* input, std::size_t size,
                     std::vector<std::uint8_t>& output, std::string& error) {
    if ((!input && size != 0) || size % 16 != 0 ||
        size / 16 > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        error = "Invalid AES-CBC input size or pointer.";
        return false;
    }
    CipherContext ctx(av_aes_alloc(), av_free);
    if (!ctx || av_aes_init(ctx.get(), key.data(), 128, encrypt ? 0 : 1) < 0) {
        error = "Unable to initialize AES-128-CBC.";
        return false;
    }
    Block mutableIv = iv;
    std::vector<std::uint8_t> result(size);
    if (size) av_aes_crypt(ctx.get(), result.data(), input, static_cast<int>(size / 16),
                           mutableIv.data(), encrypt ? 0 : 1);
    output.swap(result);
    error.clear();
    return true;
}

inline Block doubleBlock(const Block& block) {
    Block result{};
    unsigned carry = 0;
    for (std::size_t i = block.size(); i-- > 0;) {
        const unsigned value = static_cast<unsigned>(block[i]) * 2 + carry;
        result[i] = static_cast<std::uint8_t>(value);
        carry = value >> 8;
    }
    if (carry) result[15] ^= 0x87;
    return result;
}

inline bool cmac(const Block& key, const std::uint8_t* input, std::size_t size,
                 Block& output, std::string& error) {
    if ((!input && size != 0) || size > static_cast<std::size_t>(std::numeric_limits<int>::max()) - 16) {
        error = "Invalid AES-CMAC input size or pointer.";
        return false;
    }
    const Block zero{};
    std::vector<std::uint8_t> encrypted;
    if (!cryptCbc(true, key, zero, zero.data(), zero.size(), encrypted, error)) return false;
    Block l{};
    std::copy_n(encrypted.begin(), 16, l.begin());
    const Block first = doubleBlock(l);
    const Block second = doubleBlock(first);
    const bool complete = size != 0 && size % 16 == 0;
    const std::size_t prefix = complete ? size - 16 : size - size % 16;
    Block tail{};
    const std::size_t remainder = size - prefix;
    if (remainder) std::copy_n(input + prefix, remainder, tail.begin());
    if (!complete) tail[remainder] = 0x80;
    const Block& subkey = complete ? first : second;
    for (std::size_t i = 0; i < tail.size(); ++i) tail[i] ^= subkey[i];
    CipherContext ctx(av_aes_alloc(), av_free);
    if (!ctx || av_aes_init(ctx.get(), key.data(), 128, 0) < 0) {
        error = "Unable to initialize AES-CMAC.";
        return false;
    }
    // Stream complete blocks so authenticating a module does not duplicate it.
    Block iv{};
    std::array<std::uint8_t, 4096> discarded{};
    for (std::size_t pos = 0; pos < prefix;) {
        const std::size_t amount = std::min<std::size_t>(discarded.size(), prefix - pos);
        av_aes_crypt(ctx.get(), discarded.data(), input + pos,
                     static_cast<int>(amount / 16), iv.data(), 0);
        pos += amount;
    }
    av_aes_crypt(ctx.get(), output.data(), tail.data(), 1, iv.data(), 0);
    error.clear();
    return true;
}

inline bool constantEqual(const std::uint8_t* first, const std::uint8_t* second, std::size_t size) {
    std::uint8_t difference = 0;
    for (std::size_t i = 0; i < size; ++i) difference |= first[i] ^ second[i];
    return difference == 0;
}

inline std::uint32_t read32(const std::uint8_t* data) {
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << 8) |
           (static_cast<std::uint32_t>(data[2]) << 16) |
           (static_cast<std::uint32_t>(data[3]) << 24);
}
}

inline bool storylandPspKirkSha1(const std::uint8_t* data, std::size_t size,
                                 std::array<std::uint8_t, 20>& output, std::string& error) {
    if (!data && size != 0) {
        error = "Invalid SHA-1 input pointer.";
        return false;
    }
    std::array<std::uint8_t, 20> result{};
    std::unique_ptr<AVSHA, decltype(&av_free)> context(av_sha_alloc(), av_free);
    if (!context || av_sha_init(context.get(), 160) != 0) {
        error = "SHA-1 initialization failed.";
        return false;
    }
    if (size) av_sha_update(context.get(), data, size);
    av_sha_final(context.get(), result.data());
    output = result;
    error.clear();
    return true;
}

#else
#include "src/leeds/leeds_psp_savedata_openssl.h"

namespace storylandPspKirkDetail {
using Block = storylandPspSavedataAes::Block;
using storylandPspSavedataAes::cryptCbc;
using storylandPspSavedataAes::cmac;
using storylandPspSavedataAes::constantEqual;

inline std::uint32_t read32(const std::uint8_t* data) {
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << 8) |
           (static_cast<std::uint32_t>(data[2]) << 16) |
           (static_cast<std::uint32_t>(data[3]) << 24);
}
}

inline bool storylandPspKirkSha1(const std::uint8_t* data, std::size_t size,
                                 std::array<std::uint8_t, 20>& output, std::string& error) {
    if (!data && size != 0) {
        error = "Invalid SHA-1 input pointer.";
        return false;
    }
    std::array<std::uint8_t, 20> result{};
    unsigned int written = 0;
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    if (!context || EVP_DigestInit_ex(context.get(), EVP_sha1(), nullptr) != 1 ||
        (size && EVP_DigestUpdate(context.get(), data, size) != 1) ||
        EVP_DigestFinal_ex(context.get(), result.data(), &written) != 1 || written != result.size()) {
        error = "SHA-1 operation failed.";
        return false;
    }
    output = result;
    error.clear();
    return true;
}
#endif

inline bool storylandPspKirkDecrypt7(std::uint32_t seed, const std::uint8_t* input,
                                     std::size_t size, std::vector<std::uint8_t>& output,
                                     std::string& error) {
    if (seed != 0x5b && seed != 0x5d) {
        error = "Unsupported PSP KIRK command 7 key slot.";
        return false;
    }
    if (size == 0) {
        error = "KIRK command 7 requires nonempty input.";
        return false;
    }
    const storylandPspKirkDetail::Block key = seed == 0x5b ?
        storylandPspKirkDetail::Block{0x8d, 0x26, 0xb9, 0x0f, 0x43, 0x1d, 0xbb, 0x08,
                                       0xdb, 0x1d, 0xda, 0xc5, 0xb5, 0x2c, 0x92, 0xed} :
        storylandPspKirkDetail::Block{0x11, 0x5a, 0x5d, 0x20, 0xd5, 0x3a, 0x8d, 0xd3,
                                       0x9c, 0xc5, 0xaf, 0x41, 0x0f, 0x0f, 0x18, 0x6f};
    return storylandPspKirkDetail::cryptCbc(false, key, {}, input, size, output, error);
}

inline bool storylandPspKirkDecrypt1(const std::uint8_t* input, std::size_t size,
                                     std::vector<std::uint8_t>& output, std::string& error) {
    using namespace storylandPspKirkDetail;
    constexpr std::size_t headerSize = 0x90;
    if (!input || size < headerSize) {
        error = "KIRK command 1 header is truncated.";
        return false;
    }
    if (read32(input + 0x60) != 1) {
        error = "KIRK command 1 has an invalid mode.";
        return false;
    }
    if (read32(input + 0x64) & 1) {
        error = "KIRK command 1 ECDSA authentication is not implemented.";
        return false;
    }
    const std::size_t dataSize = read32(input + 0x70);
    const std::size_t dataOffset = read32(input + 0x74);
    if (!dataSize || dataOffset > size - headerSize ||
        dataSize > std::numeric_limits<std::size_t>::max() - 15) {
        error = "KIRK command 1 has an invalid data size or offset.";
        return false;
    }
    const std::size_t paddedSize = (dataSize + 15) & ~std::size_t(15);
    const std::size_t bodyStart = headerSize + dataOffset;
    if (paddedSize > size - bodyStart) {
        error = "KIRK command 1 body is truncated.";
        return false;
    }
    const Block master = {0x98, 0xc9, 0x40, 0x97, 0x5c, 0x1d, 0x10, 0xe8,
                          0x7f, 0xe6, 0x0e, 0xa3, 0xfd, 0x03, 0xa8, 0xba};
    std::vector<std::uint8_t> keys;
    if (!cryptCbc(false, master, {}, input, 32, keys, error)) return false;
    Block aesKey{};
    Block macKey{};
    std::copy_n(keys.begin(), 16, aesKey.begin());
    std::copy_n(keys.begin() + 16, 16, macKey.begin());
    Block signature{};
    if (!cmac(macKey, input + 0x60, 0x30, signature, error)) return false;
    if (!constantEqual(signature.data(), input + 0x20, 16)) {
        error = "KIRK command 1 header authentication failed.";
        return false;
    }
    if (!cmac(macKey, input + 0x60, bodyStart - 0x60 + paddedSize, signature, error)) return false;
    if (!constantEqual(signature.data(), input + 0x30, 16)) {
        error = "KIRK command 1 data authentication failed.";
        return false;
    }
    std::vector<std::uint8_t> result;
    if (!cryptCbc(false, aesKey, {}, input + bodyStart, paddedSize, result, error)) return false;
    result.resize(dataSize);
    output.swap(result);
    error.clear();
    return true;
}

#else

inline bool storylandPspKirkSha1(const std::uint8_t*, std::size_t,
                                 std::array<std::uint8_t, 20>&, std::string& error) {
    error = "PSP KIRK requires an AES and SHA-1 crypto backend.";
    return false;
}
inline bool storylandPspKirkDecrypt7(std::uint32_t, const std::uint8_t*, std::size_t,
                                     std::vector<std::uint8_t>&, std::string& error) {
    error = "PSP KIRK requires an AES and SHA-1 crypto backend.";
    return false;
}
inline bool storylandPspKirkDecrypt1(const std::uint8_t*, std::size_t,
                                     std::vector<std::uint8_t>&, std::string& error) {
    error = "PSP KIRK requires an AES and SHA-1 crypto backend.";
    return false;
}
#endif
