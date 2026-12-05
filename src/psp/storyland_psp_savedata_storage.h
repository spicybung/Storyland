#pragma once

#include "storyland_psp_memory_stick.h"
#include "storyland_psp_savedata_format.h"

#include <algorithm>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

// Storyland-owned, immutable local save generations. Native PSP savedata is
// neither interpreted nor overwritten by this storage format.
class StorylandPspSavedataStorage {
public:
    enum class Result { Ok, Missing, Foreign, Failure };

    static Result load(StorylandPspMemoryStick& stick, const std::string& game,
                       const std::string& save, const std::string& file,
                       std::vector<std::uint8_t>& data) {
        std::uint32_t generation = 0;
        bool existing = false;
        return inspect(stick, game, save, file, existing, generation, data);
    }

    static Result save(StorylandPspMemoryStick& stick, const std::string& game,
                       const std::string& slot, const std::string& file,
                       const std::vector<std::uint8_t>& data, bool* directoryDurable = nullptr) {
        using namespace StorylandPspSavedataFormat;
        if (directoryDurable) *directoryDurable = false;
        std::vector<std::uint8_t> encoded;
        if (!encode(game, slot, file, data, encoded)) return Result::Failure;
        std::uint32_t generation = 0;
        bool existing = false;
        std::vector<std::uint8_t> previous;
        const auto status = inspect(stick, game, slot, file, existing, generation, previous);
        if (status != Result::Ok && status != Result::Missing) return status;
        const auto directory = slotPath(game, slot);
        bool createdDirectory = false;
        if (!existing) {
            if (stick.makeDirectory(directory) != 0) return Result::Failure;
            createdDirectory = true;
        } else if (generation == std::numeric_limits<std::uint32_t>::max()) {
            return Result::Failure;
        }
        const auto next = existing ? generation + 1u : 1u;
        char name[20]{};
        std::snprintf(name, sizeof(name), "STL%08X.SAV", next);
        const auto path = directory + "/" + name;
        std::uint32_t handle = 0;
        if (stick.open(path, 2u | 0x200u | 0x800u, handle) != 0) {
            if (createdDirectory) stick.remove(directory, true);
            return Result::Failure;
        }
        std::size_t written = 0;
        const auto code = stick.writeBytes(handle, encoded, written);
        bool success = code == 0 && written == encoded.size() && stick.sync(handle) == 0;
        const bool closed = stick.close(handle) == 0;
        bool slotDurable = false, parentDurable = !createdDirectory;
        if (success && closed) {
            success = stick.syncDirectory(directory, &slotDurable) == 0;
            if (success && createdDirectory)
                success = stick.syncDirectory("ms0:/PSP/SAVEDATA", &parentDurable) == 0;
        }
        if (!success || !closed) {
            stick.remove(path, false);
            if (createdDirectory) stick.remove(directory, true);
            return Result::Failure;
        }
        if (directoryDurable) *directoryDurable = slotDurable && parentDurable;
        return Result::Ok;
    }

private:
    static std::string slotPath(const std::string& game, const std::string& slot) {
        return "ms0:/PSP/SAVEDATA/" + game + slot;
    }

    static bool generationName(const std::string& name, std::uint32_t& generation) {
        if (name.size() != 15 || name.compare(0, 3, "STL") || name.compare(11, 4, ".SAV")) return false;
        generation = 0;
        for (unsigned i = 3; i < 11; ++i) {
            const char c = name[i];
            unsigned value = 0;
            if (c >= '0' && c <= '9') value = unsigned(c - '0');
            else if (c >= 'A' && c <= 'F') value = unsigned(c - 'A') + 10u;
            else return false;
            generation = (generation << 4u) | value;
        }
        return generation != 0;
    }

    static Result inspect(StorylandPspMemoryStick& stick, const std::string& game,
                          const std::string& slot, const std::string& file, bool& existing,
                          std::uint32_t& generation, std::vector<std::uint8_t>& data) {
        using namespace StorylandPspSavedataFormat;
        existing = false; generation = 0;
        if (!validComponent(game, 12) || !validComponent(slot, 19, true) || !validComponent(file, 12))
            return Result::Failure;
        const auto directory = slotPath(game, slot);
        std::vector<StorylandPs2Disc::NamedEntry> entries;
        const auto listed = stick.list(directory, entries);
        if (listed == 0x80010002u) return Result::Missing;
        if (listed != 0) return Result::Failure;
        existing = true;
        if (entries.empty() || entries.size() > 4096) return Result::Foreign;
        std::vector<std::pair<std::uint32_t, StorylandPs2Disc::NamedEntry>> candidates;
        for (const auto& entry : entries) {
            std::uint32_t number = 0;
            if (entry.entry.directory || !generationName(entry.name, number)) return Result::Foreign;
            candidates.push_back({number, entry});
            generation = std::max(generation, number);
        }
        std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        for (const auto& candidate : candidates) {
            const auto size = std::size_t(candidate.second.entry.size);
            if (size < 20 || size > MaximumDataSize + 128u) continue;
            std::uint32_t handle = 0;
            if (stick.open(directory + "/" + candidate.second.name, 1u, handle) != 0) return Result::Failure;
            std::vector<std::uint8_t> encoded, chunk;
            encoded.reserve(size);
            bool validRead = true;
            while (encoded.size() < size) {
                if (stick.readBytes(handle, chunk, size - encoded.size()) != 0 || chunk.empty()) {
                    validRead = false; break;
                }
                encoded.insert(encoded.end(), chunk.begin(), chunk.end());
            }
            if (stick.close(handle) != 0) validRead = false;
            if (!validRead) return Result::Failure;
            if (decode(encoded, game, slot, file, data)) return Result::Ok;
        }
        return Result::Foreign;
    }
};
