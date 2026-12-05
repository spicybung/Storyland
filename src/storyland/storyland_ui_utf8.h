#pragma once

#include "src/storyland/storyland_language.h"
#include <codecvt>
#include <locale>
#include <string>

inline std::string storylandUiUtf8(const char* english) {
    if(!english)return {};
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    try {
        const std::wstring wide=converter.from_bytes(english);
        return converter.to_bytes(storylandUiText(wide.c_str()));
    } catch(const std::range_error&) {
        return english;
    }
}

inline std::string storylandUiUtf8Id(const char* english) {
    return storylandUiUtf8(english)+"###"+english;
}
