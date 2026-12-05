#pragma once

#include <zlib.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

// Decompress a complete gzip member after the encrypted PRX has been verified.
// Callers must validate the ELF and relocate it before exposing any exports.
inline bool storylandPspInflatePrxGzip(const std::vector<std::uint8_t>& encoded,
                                       std::size_t expectedSize,
                                       std::vector<std::uint8_t>& decoded,
                                       std::string& error) {
    constexpr std::size_t maximumModuleSize = 32u * 1024u * 1024u;
    if (encoded.size() < 18 || encoded[0] != 0x1f || encoded[1] != 0x8b ||
        encoded.size() > maximumModuleSize || expectedSize == 0 || expectedSize > maximumModuleSize ||
        encoded.size() > std::numeric_limits<uInt>::max()) {
        error = "Invalid or unsupported compressed PSP module.";
        return false;
    }
    z_stream stream{};
    if (inflateInit2(&stream, 15 + 16) != Z_OK) {
        error = "Could not initialize PSP module decompression.";
        return false;
    }
    std::vector<std::uint8_t> result(expectedSize);
    stream.next_in = const_cast<Bytef*>(encoded.data());
    stream.avail_in = static_cast<uInt>(encoded.size());
    stream.next_out = result.data();
    stream.avail_out = static_cast<uInt>(result.size());
    const int status = inflate(&stream, Z_FINISH);
    const bool complete = status == Z_STREAM_END && stream.total_out == expectedSize && stream.avail_in == 0;
    inflateEnd(&stream);
    if (!complete) {
        error = "Compressed PSP module failed validation or has an unexpected size.";
        return false;
    }
    decoded = std::move(result);
    error.clear();
    return true;
}
