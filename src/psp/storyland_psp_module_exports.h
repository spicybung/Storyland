#pragma once

#include "storyland_psp_prx.h"

#include <cstdint>
#include <string>
#include <vector>

struct StorylandPspModuleExport {
    std::string library;
    std::uint32_t nid = 0;
    std::uint32_t address = 0;
    bool variable = false;
};

// Export tables are read from the relocated module, not its encrypted header.
// This inspection does not install exports or modify import stubs.
inline bool storylandPspReadModuleExports(const StorylandPspBus& bus,
                                         const StorylandPspElfImage& image,
                                         std::uint32_t moduleGpAddress,
                                         std::vector<StorylandPspModuleExport>& exports,
                                         std::string& error) {
    const auto insideSegment = [&image](std::uint32_t address, std::uint64_t size) {
        for (const auto& segment : image.segments) {
            const std::uint64_t start = segment.address;
            if (start + segment.memorySize <= 0x100000000ull &&
                std::uint64_t(address) + size <= 0x100000000ull &&
                std::uint64_t(address) >= start && std::uint64_t(address) + size <= start + segment.memorySize)
                return true;
        }
        return false;
    };
    if (!insideSegment(moduleGpAddress, 12)) {
        error = "PSP module information is outside its segments."; return false;
    }
    std::uint32_t first = 0, end = 0;
    if (!bus.read32(moduleGpAddress + 4, first) || !bus.read32(moduleGpAddress + 8, end) ||
        end < first || end - first > 1024u * 1024u ||
        (first != end && !insideSegment(first, end - first))) {
        error = "Invalid PSP module export table range."; return false;
    }
    std::vector<StorylandPspModuleExport> candidate;
    for (std::uint32_t entry = first; entry < end;) {
        std::uint32_t nameAddress = 0, table = 0;
        std::uint8_t words = 0, variables = 0;
        std::uint16_t functions = 0;
        if (end - entry < 16 || !bus.read32(entry, nameAddress) ||
            !bus.read8(entry + 8, words) || !bus.read8(entry + 9, variables) ||
            !bus.read16(entry + 10, functions) || !bus.read32(entry + 12, table) ||
            words < 4 || std::uint32_t(words) * 4u > end - entry) {
            error = "Malformed PSP library export record."; return false;
        }
        const std::uint32_t count = std::uint32_t(functions) + variables;
        if (count > 65536u - candidate.size() ||
            (count && (!insideSegment(table, std::uint64_t(count) * 8u) || (table & 3u)))) {
            error = "Invalid PSP library export data."; return false;
        }
        std::string library;
        if (!nameAddress) {
            library = "syslib";
        } else {
            for (unsigned i = 0; i < 128; ++i) {
                if (std::uint64_t(nameAddress) + i > 0xffffffffu || !insideSegment(nameAddress + i, 1)) {
                    error = "Invalid PSP export library name."; return false;
                }
                std::uint8_t character = 0;
                if (!bus.read8(nameAddress + i, character)) {
                    error = "Cannot read PSP export library name."; return false;
                }
                if (!character) break;
                library.push_back(char(character));
            }
            if (library.empty() || library.size() == 128) {
                error = "Invalid PSP export library name."; return false;
            }
        }
        for (std::uint32_t i = 0; i < count; ++i) {
            std::uint32_t nid = 0, address = 0;
            if (!bus.read32(table + 4u * i, nid) ||
                !bus.read32(table + 4u * (count + i), address) ||
                !insideSegment(address, i < functions ? 4u : 1u) ||
                (i < functions && (address & 3u))) {
                error = "Invalid PSP library export address."; return false;
            }
            candidate.push_back({library, nid, address, i >= functions});
        }
        entry += std::uint32_t(words) * 4u;
    }
    exports = std::move(candidate);
    error.clear();
    return true;
}

// The caller must reserve the module's RAM through a guest allocator before
// using this helper. Existing segments can be passed as occupied ranges. All
// validation is completed on a separate bus before writing the live bus.
inline bool storylandPspLoadAdditionalModule(const std::vector<std::uint8_t>& bytes,
                                             StorylandPspBus& bus,
                                             std::uint32_t loadBase,
                                             const std::vector<StorylandPspElfSegment>& occupied,
                                             StorylandPspElfImage& module,
                                             std::string& error) {
    StorylandPspBus staged;
    StorylandPspElfImage candidate;
    if (!storylandPspLoadRelocatable(bytes, staged, candidate, error, loadBase, true)) return false;
    for (const auto& segment : candidate.segments) {
        const auto begin = std::uint64_t(segment.address & 0x1fffffffu);
        const auto end = begin + segment.memorySize;
        for (const auto& used : occupied) {
            const auto usedBegin = std::uint64_t(used.address & 0x1fffffffu);
            if (begin < usedBegin + used.memorySize && usedBegin < end) {
                error = "PSP module overlaps an occupied segment."; return false;
            }
        }
        if (!bus.canAccessRamRange(segment.address, segment.memorySize)) {
            error = "PSP module segment is outside guest RAM."; return false;
        }
    }
    for (const auto& segment : candidate.segments) {
        std::vector<std::uint8_t> data(segment.memorySize);
        for (std::uint32_t i = 0; i < segment.memorySize; ++i)
            if (!staged.read8(segment.address + i, data[i])) {
                error = "Cannot read staged PSP module."; return false;
            }
        if (!bus.loadBytes(segment.address, data.data(), data.size())) {
            error = "Cannot install staged PSP module."; return false;
        }
    }
    module = std::move(candidate);
    error.clear();
    return true;
}

// Link explicitly selected guest imports to function exports in the same MIPS
// jump region. Unmatched imports remain available to the HLE dispatcher. A
// module manager must enforce its own lifecycle and UID rules around this step.
inline bool storylandPspBindModuleExports(StorylandPspBus& bus,
                                         StorylandPspElfImage& image,
                                         const std::vector<StorylandPspModuleExport>& exports,
                                         std::string& error) {
    struct Patch { std::uint32_t address, target; std::size_t importIndex; };
    std::vector<Patch> patches;
    for (std::size_t i = 0; i < image.imports.size(); ++i) {
        const auto& imported = image.imports[i];
        const StorylandPspModuleExport* match = nullptr;
        for (const auto& exported : exports) {
            if (!exported.variable && imported.library == exported.library && imported.nid == exported.nid) {
                if (match) { error = "Ambiguous PSP module export."; return false; }
                match = &exported;
            }
        }
        if (!match) continue;
        const std::uint32_t address = imported.address;
        if ((address & 3u) || (match->address & 3u) || address > 0xfffffffbu ||
            !bus.canAccessRamRange(address, 8) || !bus.canAccessRamRange(match->address, 4) ||
            ((address + 4u) & 0xf0000000u) != (match->address & 0xf0000000u)) {
            error = "PSP module import cannot use a direct jump to this export."; return false;
        }
        for (const auto& patch : patches) {
            if (patch.address == address) { error = "Overlapping PSP import stubs."; return false; }
        }
        patches.push_back({address, match->address, i});
    }
    for (const auto& patch : patches) {
        const auto jump = 0x08000000u | ((patch.target >> 2u) & 0x03ffffffu);
        if (!bus.write32(patch.address, jump) || !bus.write32(patch.address + 4u, 0)) {
            error = "Cannot link PSP module import stub."; return false;
        }
    }
    for (auto it = patches.rbegin(); it != patches.rend(); ++it)
        image.imports.erase(image.imports.begin() + std::ptrdiff_t(it->importIndex));
    error.clear();
    return true;
}
