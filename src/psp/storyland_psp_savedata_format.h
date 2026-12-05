#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Storyland-owned local saves are not PSP encrypted savedata. Their marker,
// identity and checksum prevent treating arbitrary imported saves as ours.
namespace StorylandPspSavedataFormat {
    constexpr std::size_t MaximumDataSize = 32u * 1024u * 1024u - 128u;

    inline bool validComponent(const std::string& value, std::size_t maximum, bool allowEmpty = false) {
        if ((!allowEmpty && value.empty()) || value.size() > maximum || value == "." || value == "..") return false;
        for (const unsigned char c : value)
            if (c < 0x20 || c >= 0x7f || c == '/' || c == '\\' || c == ':') return false;
        return true;
    }

    inline std::uint32_t checksum(const std::uint8_t* data, std::size_t length) {
        std::uint32_t crc = 0xffffffffu;
        for (std::size_t i = 0; i < length; ++i) {
            crc ^= data[i];
            for (unsigned bit = 0; bit < 8; ++bit)
                crc = (crc >> 1u) ^ (0xedb88320u & (0u - (crc & 1u)));
        }
        return ~crc;
    }

    inline bool encode(const std::string& game, const std::string& save, const std::string& file,
                       const std::vector<std::uint8_t>& data, std::vector<std::uint8_t>& result) {
        if (!validComponent(game, 12) || !validComponent(save, 19, true) ||
            !validComponent(file, 12) || data.size() > MaximumDataSize) return false;
        result = {'S','T','L','S','A','V','E','1', std::uint8_t(game.size()),
                  std::uint8_t(save.size()), std::uint8_t(file.size()), 0};
        const auto size = static_cast<std::uint32_t>(data.size());
        const auto crc = checksum(data.data(), data.size());
        for (unsigned i = 0; i < 4; ++i) result.push_back(std::uint8_t(size >> (i * 8u)));
        for (unsigned i = 0; i < 4; ++i) result.push_back(std::uint8_t(crc >> (i * 8u)));
        result.insert(result.end(), game.begin(), game.end());
        result.insert(result.end(), save.begin(), save.end());
        result.insert(result.end(), file.begin(), file.end());
        result.insert(result.end(), data.begin(), data.end());
        return true;
    }

    inline bool decode(const std::vector<std::uint8_t>& bytes, const std::string& game,
                       const std::string& save, const std::string& file, std::vector<std::uint8_t>& data) {
        static constexpr char magic[] = "STLSAVE1";
        if (!validComponent(game, 12) || !validComponent(save, 19, true) ||
            !validComponent(file, 12) || bytes.size() < 20) return false;
        for (unsigned i = 0; i < 8; ++i) if (bytes[i] != std::uint8_t(magic[i])) return false;
        const auto gl = std::size_t(bytes[8]), sl = std::size_t(bytes[9]), fl = std::size_t(bytes[10]);
        if (bytes[11] || gl != game.size() || sl != save.size() || fl != file.size()) return false;
        std::uint32_t size = 0, crc = 0;
        for (unsigned i = 0; i < 4; ++i) size |= std::uint32_t(bytes[12 + i]) << (i * 8u);
        for (unsigned i = 0; i < 4; ++i) crc |= std::uint32_t(bytes[16 + i]) << (i * 8u);
        const auto offset = std::size_t(20) + gl + sl + fl;
        if (size > MaximumDataSize || offset > bytes.size() || bytes.size() - offset != size) return false;
        std::size_t pos = 20;
        for (const auto& item : {game, save, file}) {
            for (const auto c : item) if (bytes[pos++] != std::uint8_t(c)) return false;
        }
        if (checksum(bytes.data() + offset, size) != crc) return false;
        data.assign(bytes.begin() + offset, bytes.end());
        return true;
    }
}
