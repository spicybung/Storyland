#pragma once

#include <cstdint>

enum class StorylandWinHttpProtocolSetting {
    Found,
    Missing,
    Unavailable
};

// WinHTTP on Windows 7 defaults to SSL 3 and TLS 1.0. If there is no explicit
// administrator setting, also allow TLS 1.2. Schannel can still disable it.
inline bool storylandWindows7TlsMask(bool https, unsigned major, unsigned minor,
    StorylandWinHttpProtocolSetting setting, std::uint32_t& result) {
    if (!https || major != 6 || minor != 1 ||
        setting != StorylandWinHttpProtocolSetting::Missing) return false;
    constexpr std::uint32_t windows7Default = 0x000000a0u;
    constexpr std::uint32_t tls12 = 0x00000800u;
    result = windows7Default | tls12;
    return true;
}
