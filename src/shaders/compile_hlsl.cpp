#include "src/shaders/storyland_directx9_shader_source.h"
#include "src/shaders/storyland_aero_water_dx.h"
#include "src/shaders/storyland_aero_ultrahigh_dx.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#include <d3dcompiler.h>
#endif

namespace {
bool writeFile(const std::filesystem::path& path, const void* bytes, size_t size) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    return file && file.write(static_cast<const char*>(bytes), std::streamsize(size)) && file.flush();
}

#ifdef _WIN32
bool compile(const std::string& source, const char* entry, const char* profile,
    const std::filesystem::path& output) {
    ID3DBlob* code = nullptr;
    ID3DBlob* errors = nullptr;
    const HRESULT result = D3DCompile(source.data(), source.size(), output.filename().string().c_str(),
        nullptr, nullptr, entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (FAILED(result) || !code) {
        std::cerr << "Failed " << output.string() << ": ";
        if (errors) std::cerr.write(static_cast<const char*>(errors->GetBufferPointer()),
            std::streamsize(errors->GetBufferSize()));
        else std::cerr << "D3DCompile returned 0x" << std::hex << uint32_t(result) << std::dec;
        std::cerr << '\n';
        if (errors) errors->Release();
        if (code) code->Release();
        return false;
    }
    if (errors) errors->Release();
    uint32_t version = 0;
    if (code->GetBufferSize() >= sizeof(version))
        std::memcpy(&version, code->GetBufferPointer(), sizeof(version));
    const uint32_t expected = profile[0] == 'v' ? 0xfffe0300u : 0xffff0300u;
    const bool valid = version == expected && writeFile(output, code->GetBufferPointer(), code->GetBufferSize());
    code->Release();
    if (!valid) std::cerr << "Invalid or unwritable shader bytecode: " << output.string() << '\n';
    return valid;
}
#endif
}

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3 || (argc == 3 && std::string(argv[2]) != "--sources-only")) {
        std::cerr << "Usage: storyland_compile_hlsl <output-directory> [--sources-only]\n";
        return 2;
    }
    const bool sourcesOnly = argc == 3;
#ifndef _WIN32
    if (!sourcesOnly) {
        std::cerr << "Compiling Direct3D 9 shader bytecode requires Windows and D3DCompiler; "
                     "use --sources-only here.\n";
        return 2;
    }
#endif
    const auto output = std::filesystem::u8path(argv[1]);
    std::error_code error;
    std::filesystem::create_directories(output, error);
    if (error) {
        std::cerr << "Cannot create output directory: " << error.message() << '\n';
        return 1;
    }
    struct Profile { const char* name; bool vcs; int console; };
    const std::array<Profile, 6> profiles{{
        {"lcs_pc", false, -1}, {"vcs_pc", true, -1},
        {"lcs_ps2", false, 0}, {"lcs_psp", false, 1},
        {"vcs_ps2", true, 2}, {"vcs_psp", true, 3}}};
    const std::array<const char*, 5> kinds{{"world", "vehicle", "pedestrian", "vegetation", "generic"}};
    size_t count = 0;
    const auto outputShader = [&](const std::string& name, const std::string& source) {
        const auto sourcePath = output / (name + ".hlsl");
        if (!writeFile(sourcePath, source.data(), source.size())) {
            std::cerr << "Cannot write shader source: " << sourcePath.string() << '\n';
            return false;
        }
#ifdef _WIN32
        if (!sourcesOnly &&
            (!compile(source, "VSMain", "vs_3_0", output / (name + ".vs_3_0.cso")) ||
             !compile(source, "PSMain", "ps_3_0", output / (name + ".ps_3_0.cso"))))
            return false;
#endif
        ++count;
        return true;
    };
    for (const auto& profile : profiles) for (size_t kind = 0; kind < kinds.size(); ++kind) {
        std::string source;
        if (!storylandDirectX9ShaderSource(profile.vcs, StorylandShaderKind(kind), profile.console, source) ||
            !outputShader(std::string(profile.name) + "_" + kinds[kind], source)) return 1;
    }
    if (!outputShader("aero_water", StorylandAeroWaterHlsl)) return 1;
    if (!outputShader("aero_ultrahigh", StorylandAeroUltraHighHlsl)) return 1;
    std::cout << "Prepared " << count << " DirectX 9 shader sources";
    if (!sourcesOnly) std::cout << " and their vertex/pixel bytecode";
    std::cout << " in " << output.string() << '\n';
    return 0;
}
