#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

struct StorylandCoopInvitation {
    std::string address;
    uint16_t port = 0;
    std::string secret;
};

inline bool storylandCoopValidIpv4(std::string_view address) {
    unsigned fields = 0;
    size_t start = 0;
    while (start < address.size()) {
        const size_t end = address.find('.', start);
        const size_t stop = end == std::string_view::npos ? address.size() : end;
        const size_t length = stop - start;
        if (length == 0 || length > 3 || (length > 1 && address[start] == '0')) return false;
        unsigned value = 0;
        for (size_t index = start; index < stop; ++index) {
            if (address[index] < '0' || address[index] > '9') return false;
            value = value * 10 + unsigned(address[index] - '0');
        }
        if (value > 255 || ++fields > 4) return false;
        if (end == std::string_view::npos) return fields == 4;
        start = end + 1;
    }
    return false;
}

inline bool storylandCoopValidSecret(std::string_view secret) {
    if (secret.size() != 32) return false;
    for (const char c : secret) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}

inline std::string storylandCoopMakeInvitation(std::string_view address, uint16_t port,
    std::string_view secret) {
    if (!storylandCoopValidIpv4(address) || !port || !storylandCoopValidSecret(secret)) return {};
    return "storyland://" + std::string(address) + ':' + std::to_string(port) + '/' + std::string(secret);
}

inline bool storylandCoopParseInvitation(std::string_view text, StorylandCoopInvitation& result) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' ||
           text.front() == '\r' || text.front() == '\n')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' ||
           text.back() == '\r' || text.back() == '\n')) text.remove_suffix(1);
    constexpr std::string_view prefix = "storyland://";
    if (text.substr(0, prefix.size()) != prefix) return false;
    text.remove_prefix(prefix.size());
    const size_t colon = text.find(':');
    const size_t slash = text.find('/');
    if (colon == std::string_view::npos || slash == std::string_view::npos || slash <= colon + 1)
        return false;
    const auto address = text.substr(0, colon);
    const auto portText = text.substr(colon + 1, slash - colon - 1);
    const auto secret = text.substr(slash + 1);
    if (!storylandCoopValidIpv4(address) || !storylandCoopValidSecret(secret) || portText.size() > 5)
        return false;
    unsigned port = 0;
    for (const char c : portText) {
        if (c < '0' || c > '9') return false;
        port = port * 10 + unsigned(c - '0');
    }
    if (port == 0 || port > 65535) return false;
    StorylandCoopInvitation parsed;
    parsed.address.assign(address.data(), address.size());
    parsed.port = uint16_t(port);
    parsed.secret.assign(secret.data(), secret.size());
    result = std::move(parsed);
    return true;
}
