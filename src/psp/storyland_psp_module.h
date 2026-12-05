#pragma once

#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Header inspection does not authenticate or decrypt a PRX and must never be
// treated as proof that a module has been loaded or that its exports exist.
struct StorylandPspModuleHeader {
    std::string name;
    std::uint32_t encodedSize = 0;
    std::uint32_t decodedSize = 0;
    std::uint32_t tag = 0;
    bool sceWrapper = false;
};

inline bool storylandPspInspectModuleHeader(const std::vector<std::uint8_t>& bytes,
                                           StorylandPspModuleHeader& header,
                                           std::string& error) {
    const auto hasMagic = [&bytes](std::size_t offset, const char* value) {
        return offset <= bytes.size() && bytes.size() - offset >= 4 &&
            bytes[offset] == std::uint8_t(value[0]) && bytes[offset + 1] == std::uint8_t(value[1]) &&
            bytes[offset + 2] == std::uint8_t(value[2]) && bytes[offset + 3] == std::uint8_t(value[3]);
    };
    const auto read32 = [&bytes](std::size_t offset) {
        return std::uint32_t(bytes[offset]) | (std::uint32_t(bytes[offset + 1]) << 8u) |
            (std::uint32_t(bytes[offset + 2]) << 16u) | (std::uint32_t(bytes[offset + 3]) << 24u);
    };
    const bool wrapped = hasMagic(0, "~SCE");
    const std::size_t offset = wrapped ? 0x40u : 0u;
    if (!hasMagic(offset, "~PSP")) {
        error = "PSP module is not an encrypted ~PSP image.";
        return false;
    }
    if (bytes.size() - offset < 0xd4u) {
        error = "PSP module header is truncated.";
        return false;
    }
    StorylandPspModuleHeader candidate;
    candidate.sceWrapper = wrapped;
    candidate.decodedSize = read32(offset + 0x28u);
    candidate.encodedSize = read32(offset + 0x2cu);
    candidate.tag = read32(offset + 0xd0u);
    if (!candidate.decodedSize || candidate.encodedSize < 0x150u) {
        error = "PSP module header has invalid declared sizes.";
        return false;
    }
    bool terminated = false;
    for (std::size_t i = 0; i < 28; ++i) {
        const auto character = bytes[offset + 0x0au + i];
        if (!character) { terminated = true; break; }
        if (character < 0x20 || character > 0x7e) {
            error = "PSP module name is not printable ASCII.";
            return false;
        }
        candidate.name.push_back(char(character));
    }
    if (candidate.name.empty() || !terminated) {
        error = "PSP module name is empty or unterminated.";
        return false;
    }
    header = std::move(candidate);
    error.clear();
    return true;
}

class StorylandPspModules {
public:
    enum class Result { Unhandled, Failed };

    // LoadModuleByID remains a hard stop until decryption, linking, lifecycle,
    // and the requested module's exports can actually be implemented.
    template <typename Io>
    Result call(const StorylandPspImport& imported, const StorylandPspCpu& cpu,
                const Io& io, std::string& error) const {
        if (imported.library != "ModuleMgrForUser" || imported.nid != 0xb7f46618u)
            return Result::Unhandled;
        std::vector<std::uint8_t> bytes;
        if (!io.peek(cpu.gpr[4], 0x190u, bytes, error)) return Result::Failed;
        StorylandPspModuleHeader header;
        if (!storylandPspInspectModuleHeader(bytes, header, error)) return Result::Failed;
        constexpr char digits[] = "0123456789ABCDEF";
        std::string tag(8, '0');
        for (unsigned i = 0; i < 8; ++i)
            tag[i] = digits[(header.tag >> ((7u - i) * 4u)) & 15u];
        error = "Cannot load encrypted PSP module " + header.name + " (tag 0x" + tag +
                "): PRX decryption and module linking are not implemented.";
        return Result::Failed;
    }
};
