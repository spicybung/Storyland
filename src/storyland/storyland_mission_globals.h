#pragma once
#include <algorithm>
#include <climits>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

inline bool storylandClearRetailMissionGlobals(const std::vector<uint8_t>& script, bool vcs,
    std::vector<int32_t>& globals, std::map<size_t, std::string>& strings, std::string& error) {
    if (script.size() < 16 || (script[15] != 'm' && (vcs || script[15] != 'l'))) return true;
    const auto word = [&](size_t offset) {
        return uint32_t(script[offset]) | uint32_t(script[offset + 1]) << 8 |
            uint32_t(script[offset + 2]) << 16 | uint32_t(script[offset + 3]) << 24;
    };
    const auto headerTarget = [&](size_t offset, size_t& target) {
        if (offset > script.size() || script.size() - offset < 7 ||
            script[offset] != 2 || script[offset + 1] != 0 || script[offset + 2] != 6) return false;
        const uint64_t address = uint64_t(word(offset + 3)) + 8;
        if (address > script.size() || address <= offset + 7) return false;
        target = size_t(address);
        return true;
    };
    size_t globalsEnd = 0, missionHeader = 0, mainEntry = 0;
    if (!headerTarget(8, globalsEnd) || !headerTarget(globalsEnd, missionHeader) ||
        !headerTarget(missionHeader, mainEntry) || mainEntry - missionHeader < 20) {
        error = "Retail mission launch has an invalid SCM variable header.";
        return false;
    }
    const uint16_t persistentCount = uint16_t(script[missionHeader + 8]) |
        uint16_t(script[missionHeader + 9]) << 8;
    const uint16_t count = uint16_t(script[missionHeader + 10]) |
        uint16_t(script[missionHeader + 11]) << 8;
    // LCS 041C includes the two leading ScriptSpace words in its variable address.
    const size_t first = size_t(persistentCount) + (vcs ? 0 : 2);
    const size_t end = first + count;
    if (persistentCount > INT16_MAX || count > INT16_MAX || end > globals.size() ||
        globalsEnd < 16 || size_t(persistentCount) + count > (globalsEnd - 16) / 4) {
        error = "Retail mission variables extend outside the SCM global space.";
        return false;
    }
    std::fill(globals.begin() + first, globals.begin() + end, 0);
    strings.erase(strings.lower_bound(first), strings.lower_bound(end));
    return true;
}

inline bool storylandClearVcsMissionGlobals(const std::vector<uint8_t>& script,
    std::vector<int32_t>& globals, std::map<size_t, std::string>& strings, std::string& error) {
    return storylandClearRetailMissionGlobals(script, true, globals, strings, error);
}
