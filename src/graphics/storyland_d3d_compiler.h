#pragma once

#ifdef _WIN32
#include <windows.h>
#include <d3dcompiler.h>

#include <initializer_list>
#include <string>

// The compiler shipped in recent Windows SDKs is not guaranteed to exist on
// Windows 7. Resolve it only when the optional DirectX renderer needs it, so
// an absent compiler cannot prevent the OpenGL renderer from starting.
inline decltype(&D3DCompile) storylandFindD3DCompiler() {
    static const auto compiler = []() -> decltype(&D3DCompile) {
        wchar_t systemDirectory[MAX_PATH + 1]{};
        const UINT length = GetSystemDirectoryW(systemDirectory, MAX_PATH);
        wchar_t executablePath[MAX_PATH + 1]{};
        const DWORD executableLength = GetModuleFileNameW(nullptr, executablePath, MAX_PATH);
        std::wstring directories[2];
        if (length && length < MAX_PATH)
            directories[0] = std::wstring(systemDirectory, length) + L"\\";
        if (executableLength && executableLength < MAX_PATH) {
            const std::wstring executable(executablePath, executableLength);
            const auto separator = executable.find_last_of(L"\\/");
            if (separator != std::wstring::npos) directories[1] = executable.substr(0, separator + 1);
        }
        for (const auto& prefix : directories) {
            if (prefix.empty()) continue;
            for (const wchar_t* file : {L"d3dcompiler_47.dll", L"d3dcompiler_46.dll",
                    L"d3dcompiler_43.dll"}) {
                const std::wstring path = prefix + file;
                HMODULE module = LoadLibraryW(path.c_str());
                if (!module) continue;
                const auto function = reinterpret_cast<decltype(&D3DCompile)>(
                    GetProcAddress(module, "D3DCompile"));
                if (function) return function;
                FreeLibrary(module);
            }
        }
        return nullptr;
    }();
    return compiler;
}

inline HRESULT WINAPI storylandD3DCompile(LPCVOID source, SIZE_T sourceSize,
    LPCSTR sourceName, const D3D_SHADER_MACRO* defines, ID3DInclude* include,
    LPCSTR entryPoint, LPCSTR target, UINT flags1, UINT flags2,
    ID3DBlob** code, ID3DBlob** errors) {
    const auto compiler = storylandFindD3DCompiler();
    if (!compiler) {
        if (code) *code = nullptr;
        if (errors) *errors = nullptr;
        return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
    }
    return compiler(source, sourceSize, sourceName, defines, include,
        entryPoint, target, flags1, flags2, code, errors);
}
#endif
