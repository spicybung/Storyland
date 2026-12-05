#pragma once

#include <cwctype>
#include <string>
#include <vector>

inline int storylandRendererValue(const std::wstring& name) {
    std::wstring lower;
    lower.reserve(name.size());
    for (wchar_t c : name) lower.push_back(static_cast<wchar_t>(std::towlower(c)));
    if (lower == L"opengl") return 0;
    if (lower == L"directx" || lower == L"d3d9") return 1;
    return -1;
}

inline int storylandSelectRenderer(int saved, const std::wstring& environment,
    const std::vector<std::wstring>& arguments) {
    int selected = saved == 1 ? 1 : 0;
    const int env = storylandRendererValue(environment);
    if (env >= 0) selected = env;
    for (const auto& argument : arguments) {
        constexpr wchar_t prefix[] = L"--renderer=";
        constexpr std::size_t prefixLength = sizeof(prefix) / sizeof(prefix[0]) - 1;
        if (argument.size() < prefixLength) continue;
        std::wstring key = argument.substr(0, prefixLength);
        for (auto& c : key) c = static_cast<wchar_t>(std::towlower(c));
        if (key != prefix) continue;
        const int value = storylandRendererValue(argument.substr(prefixLength));
        if (value >= 0) selected = value;
    }
    return selected;
}
