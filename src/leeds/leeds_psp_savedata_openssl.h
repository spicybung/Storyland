#pragma once

#include <openssl/evp.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace storylandPspSavedataAes {
using Block = std::array<std::uint8_t, 16>;

inline bool cryptCbc(bool encrypt, const Block& key, const Block& iv,
                     const std::uint8_t* input, std::size_t size,
                     std::vector<std::uint8_t>& output, std::string& error) {
    if ((!input && size) || size % 16 || size > static_cast<std::size_t>(std::numeric_limits<int>::max()) - 16) {
        error = "Invalid AES-CBC input size or pointer.";
        return false;
    }
    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    if (!context || EVP_CipherInit_ex(context.get(), EVP_aes_128_cbc(), nullptr, key.data(), iv.data(), encrypt ? 1 : 0) != 1 ||
        EVP_CIPHER_CTX_set_padding(context.get(), 0) != 1) {
        error = "Unable to initialize AES-128-CBC.";
        return false;
    }
    std::vector<std::uint8_t> result(size + 16);
    int written = 0, finalBytes = 0;
    if ((size && EVP_CipherUpdate(context.get(), result.data(), &written, input, static_cast<int>(size)) != 1) ||
        EVP_CipherFinal_ex(context.get(), result.data() + written, &finalBytes) != 1 ||
        static_cast<std::size_t>(written + finalBytes) != size) {
        error = "AES-128-CBC operation failed.";
        return false;
    }
    result.resize(size);
    output.swap(result);
    error.clear();
    return true;
}

inline Block doubleBlock(const Block& block) {
    Block result{};
    unsigned carry = 0;
    for (std::size_t index = block.size(); index-- > 0;) {
        const unsigned value = static_cast<unsigned>(block[index]) * 2 + carry;
        result[index] = static_cast<std::uint8_t>(value);
        carry = value >> 8;
    }
    if (carry) result[15] ^= 0x87;
    return result;
}

inline bool cmac(const Block& key, const std::uint8_t* input, std::size_t size,
                 Block& output, std::string& error) {
    if ((!input && size) || size > static_cast<std::size_t>(std::numeric_limits<int>::max()) - 16) {
        error = "Invalid AES-CMAC input size or pointer.";
        return false;
    }
    const Block zero{};
    std::vector<std::uint8_t> encrypted;
    if (!cryptCbc(true, key, zero, zero.data(), zero.size(), encrypted, error)) return false;
    Block derived{};
    std::copy_n(encrypted.begin(), 16, derived.begin());
    const Block first = doubleBlock(derived);
    const Block second = doubleBlock(first);
    const bool complete = size != 0 && size % 16 == 0;
    const std::size_t prefix = complete ? size - 16 : size - size % 16;
    Block tail{};
    const std::size_t remainder = size - prefix;
    if (remainder) std::copy_n(input + prefix, remainder, tail.begin());
    if (!complete) tail[remainder] = 0x80;
    const Block& subkey = complete ? first : second;
    for (std::size_t index = 0; index < tail.size(); ++index) tail[index] ^= subkey[index];
    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    if (!context || EVP_EncryptInit_ex(context.get(), EVP_aes_128_cbc(), nullptr, key.data(), zero.data()) != 1 ||
        EVP_CIPHER_CTX_set_padding(context.get(), 0) != 1) {
        error = "Unable to initialize AES-CMAC.";
        return false;
    }
    std::array<std::uint8_t, 4096 + 16> discarded{};
    int written = 0;
    for (std::size_t offset = 0; offset < prefix;) {
        const auto amount = std::min<std::size_t>(4096, prefix - offset);
        if (EVP_EncryptUpdate(context.get(), discarded.data(), &written, input + offset, static_cast<int>(amount)) != 1 ||
            written != static_cast<int>(amount)) {
            error = "AES-CMAC operation failed.";
            return false;
        }
        offset += amount;
    }
    Block result{};
    if (EVP_EncryptUpdate(context.get(), result.data(), &written, tail.data(), 16) != 1 || written != 16) {
        error = "AES-CMAC operation failed.";
        return false;
    }
    output = result;
    error.clear();
    return true;
}

inline bool constantEqual(const std::uint8_t* first, const std::uint8_t* second, std::size_t size) {
    std::uint8_t difference = 0;
    for (std::size_t index = 0; index < size; ++index) difference |= first[index] ^ second[index];
    return difference == 0;
}
}
