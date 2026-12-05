#pragma once

#include <array>
#include <cwctype>
#include <string>
#include <string_view>
#include <vector>

// Names in retail DIR records are ASCII. Compare them without creating several
// temporary wide strings for every entry in an archive lookup. Non-ASCII
// names are left to the general wide-character path.
inline bool storylandMatchAsciiDtzEntry(std::string_view name,
    const std::wstring& wantedStem, const std::vector<std::wstring>& wantedExtensions,
    bool& matches) {
    matches = false;
    for (unsigned char character : name)
        if (character >= 128) return false;

    constexpr std::array<std::string_view, 15> knownExtensions = {
        ".mdl", ".dff", ".xtx", ".chk", ".tex", ".anim", ".col", ".col2",
        ".dat", ".ipl", ".ide", ".cut", ".dir", ".bin", ".dtz"
    };
    size_t end = name.size();
    size_t firstNote = name.find(" (");
    bool foundExtension = false;
    for (size_t position = 0; position < name.size() && !foundExtension; ++position) {
        if (name[position] != '.') continue;
        for (auto extension : knownExtensions) {
            if (extension.size() > name.size() - position) continue;
            bool equal = true;
            for (size_t i = 0; i < extension.size(); ++i) {
                const wchar_t value = static_cast<unsigned char>(name[position + i]);
                if (std::towlower(value) != static_cast<unsigned char>(extension[i])) {
                    equal = false;
                    break;
                }
            }
            if (equal) {
                end = position + extension.size();
                foundExtension = true;
                break;
            }
        }
    }
    if (!foundExtension && firstNote != std::string_view::npos) end = firstNote;

    size_t start = 0;
    size_t dot = std::string_view::npos;
    for (size_t i = 0; i < end; ++i) {
        if (name[i] == '/' || name[i] == '\\') start = i + 1;
        if (name[i] == '.') dot = i;
    }
    const size_t stemEnd = dot == std::string_view::npos || dot < start ? end : dot;
    if (stemEnd - start != wantedStem.size()) return true;
    for (size_t i = 0; i < wantedStem.size(); ++i)
        if (wchar_t(std::towlower(static_cast<unsigned char>(name[start + i]))) != wantedStem[i]) return true;

    const size_t extensionStart = dot == std::string_view::npos ? end : dot;
    for (const auto& wanted : wantedExtensions) {
        if (wanted.size() != end - extensionStart) continue;
        bool equal = true;
        for (size_t i = 0; i < wanted.size(); ++i) {
            if (wchar_t(std::towlower(static_cast<unsigned char>(name[extensionStart + i]))) != wanted[i]) {
                equal = false;
                break;
            }
        }
        if (equal) {
            matches = true;
            break;
        }
    }
    return true;
}
