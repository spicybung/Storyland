#pragma once

#include "storyland_psp_bus.h"
#include "../ps2/storyland_ps2_disc.h"

#include <cctype>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <vector>

// A read-only ISO file service for the experimental PSP backend. Handles are
// internal to this service; a PSP kernel UID table must translate them before
// exposing them to guest software. This is not UMD drive hardware emulation.
class StorylandPspUmd {
public:
    static constexpr std::uint32_t ReadOnly = 0x0001;
    static constexpr std::size_t MaximumOpenFiles = 128;

    bool mount(const std::filesystem::path& path, std::string& error) {
        StorylandPs2Disc next;
        if (!next.open(path, error)) return false;
        disc_ = std::move(next);
        files_.clear();
        mounted_ = true;
        error.clear();
        return true;
    }

    void unmount() {
        files_.clear();
        disc_ = StorylandPs2Disc{};
        mounted_ = false;
    }

    bool open(const std::string& path, std::uint32_t flags,
              std::uint32_t& handle, std::string& error, bool* missing = nullptr) {
        if (missing) *missing = false;
        if (!mounted_) { error = "No UMD image is mounted."; return false; }
        if (flags != ReadOnly) { error = "Only read-only UMD files are supported."; return false; }
        if (files_.size() >= MaximumOpenFiles) { error = "Too many open UMD files."; return false; }
        std::string relative;
        if (!discPath(path, relative, error)) return false;
        StorylandPs2Disc::Entry entry;
        std::uint32_t sector = 0, size = 0;
        const auto raw = parseRawPath(relative, sector, size);
        if (raw == RawPath::Invalid) { error = "Invalid UMD logical-block path."; return false; }
        if (raw == RawPath::Valid) {
            if (!disc_.rawEntry(sector, size, entry, error)) {
                if (missing) *missing = true;
                return false;
            }
        } else if (!disc_.find(relative, entry, error, missing)) return false;
        if (entry.directory) { error = "UMD path is a directory."; return false; }
        // Reuse a free internal handle without exposing any PSP UID claims.
        std::uint32_t next = 1;
        while (files_.count(next)) ++next;
        files_.emplace(next, File{entry, 0});
        handle = next;
        error.clear();
        return true;
    }

    bool close(std::uint32_t handle, std::string& error) {
        if (!files_.erase(handle)) { error = "Invalid UMD file handle."; return false; }
        error.clear();
        return true;
    }

    // Inspect bytes at the current position without changing the file cursor.
    // Callers still need to validate the returned module or file contents.
    bool peek(std::uint32_t handle, std::size_t requested,
              std::vector<std::uint8_t>& bytes, std::string& error) const {
        const auto file = files_.find(handle);
        if (file == files_.end()) { error = "Invalid UMD file handle."; return false; }
        if (file->second.offset >= file->second.entry.size) {
            bytes.clear(); error.clear(); return true;
        }
        const auto available = std::uint64_t(file->second.entry.size) - file->second.offset;
        const auto count = std::min<std::uint64_t>(requested, available);
        if (count > StorylandPspBus::RamSize) {
            error = "UMD inspection exceeds the PSP memory limit."; return false;
        }
        return disc_.readFileRange(file->second.entry, file->second.offset,
                                   static_cast<std::size_t>(count), bytes, error);
    }

    bool listDirectory(const std::string& path, std::vector<StorylandPs2Disc::NamedEntry>& entries,
                       std::string& error, bool* missing = nullptr) const {
        if (missing) *missing = false;
        if (!mounted_) { error = "No UMD image is mounted."; return false; }
        std::string relative;
        if (!discPath(path, relative, error)) return false;
        return disc_.list(relative, entries, error, missing);
    }

    bool stat(const std::string& path, StorylandPs2Disc::NamedEntry& entry, std::string& error,
              bool* missing = nullptr) const {
        if (missing) *missing = false;
        if (!mounted_) { error = "No UMD image is mounted."; return false; }
        std::string relative;
        if (!discPath(path, relative, error)) return false;
        std::uint32_t sector = 0, size = 0;
        const auto raw = parseRawPath(relative, sector, size);
        if (raw == RawPath::Invalid) { error = "Invalid UMD logical-block path."; return false; }
        if (raw == RawPath::Valid) {
            StorylandPs2Disc::Entry extent;
            if (!disc_.rawEntry(sector, size, extent, error)) {
                if (missing) *missing = true;
                return false;
            }
            entry = StorylandPs2Disc::NamedEntry{relative, extent, {}, true};
            error.clear();
            return true;
        }
        return disc_.stat(relative, entry, error, missing);
    }

    bool read(std::uint32_t handle, StorylandPspBus& bus, std::uint32_t address,
              std::uint32_t requested, std::uint32_t& transferred, std::string& error) {
        auto file = files_.find(handle);
        if (file == files_.end()) { error = "Invalid UMD file handle."; return false; }
        const std::uint64_t size = file->second.entry.size;
        const std::uint64_t available = file->second.offset < size ? size - file->second.offset : 0;
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(requested, available));
        if (count && !bus.canAccessRamRange(address, count)) {
            error = "UMD read destination is outside PSP RAM."; return false;
        }
        if (!count) { transferred = 0; error.clear(); return true; }
        std::vector<std::uint8_t> bytes;
        if (!disc_.readFileRange(file->second.entry, file->second.offset, count, bytes, error)) return false;
        if (!bus.loadBytes(address, bytes.data(), bytes.size())) {
            error = "Unable to write the UMD read to PSP RAM."; return false;
        }
        file->second.offset += bytes.size();
        transferred = static_cast<std::uint32_t>(bytes.size());
        error.clear();
        return true;
    }

    bool seek(std::uint32_t handle, std::int64_t offset, int origin,
              std::uint64_t& position, std::string& error,
              std::uint64_t maximum = std::uint64_t(std::numeric_limits<std::int64_t>::max())) {
        auto file = files_.find(handle);
        if (file == files_.end()) { error = "Invalid UMD file handle."; return false; }
        std::uint64_t base = 0;
        if (origin == 1) base = file->second.offset;
        else if (origin == 2) base = file->second.entry.size;
        else if (origin != 0) { error = "Invalid UMD seek origin."; return false; }
        maximum = std::min(maximum, std::uint64_t(std::numeric_limits<std::int64_t>::max()));
        std::uint64_t result = 0;
        if (offset < 0) {
            const std::uint64_t magnitude = std::uint64_t(-(offset + 1)) + 1;
            if (magnitude > base) { error = "UMD seek is before the file."; return false; }
            result = base - magnitude;
        } else {
            const auto amount = static_cast<std::uint64_t>(offset);
            if (base > maximum || amount > maximum - base) { error = "UMD seek position is too large."; return false; }
            result = base + amount;
        }
        if (result > maximum) { error = "UMD seek position is too large."; return false; }
        file->second.offset = result;
        position = result;
        error.clear();
        return true;
    }

private:
    enum class RawPath { NotRaw, Valid, Invalid };

    static RawPath parseRawPath(const std::string& path, std::uint32_t& sector, std::uint32_t& size) {
        std::string name = path;
        for (char& c : name) c = char(std::toupper(static_cast<unsigned char>(c)));
        if (name.rfind("SCE_LBN", 0) != 0) return RawPath::NotRaw;
        const auto separator = name.find("_SIZE", 7);
        if (separator == std::string::npos || name.find('/', 0) != std::string::npos ||
            name.find('\\', 0) != std::string::npos) return RawPath::Invalid;
        const auto parseHex = [](const std::string& text, std::uint32_t& result) {
            std::size_t pos = 0;
            if (text.size() >= 2 && text[0] == '0' && text[1] == 'X') pos = 2;
            if (pos == text.size()) return false;
            std::uint32_t value = 0;
            for (; pos < text.size(); ++pos) {
                const char c = text[pos];
                const unsigned digit = c >= '0' && c <= '9' ? unsigned(c - '0') :
                    c >= 'A' && c <= 'F' ? unsigned(c - 'A' + 10) : 16;
                if (digit >= 16 || value > (0xffffffffu - digit) / 16u) return false;
                value = value * 16u + digit;
            }
            result = value;
            return true;
        };
        if (!parseHex(name.substr(7, separator - 7), sector) ||
            !parseHex(name.substr(separator + 5), size)) return RawPath::Invalid;
        return RawPath::Valid;
    }

    static bool discPath(const std::string& path, std::string& relative, std::string& error) {
        if (path.size() < 7 || path[5] != ':' || path[6] != '/') {
            error = "UMD path must begin with disc0:/."; return false;
        }
        const char expected[] = "DISC0";
        for (std::size_t i = 0; i < 5; ++i) {
            if (std::toupper(static_cast<unsigned char>(path[i])) != expected[i]) {
                error = "UMD path must begin with disc0:/."; return false;
            }
        }
        relative = path.substr(7);
        return true;
    }

    struct File { StorylandPs2Disc::Entry entry; std::uint64_t offset; };
    StorylandPs2Disc disc_;
    std::map<std::uint32_t, File> files_;
    bool mounted_ = false;
};
