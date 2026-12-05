#pragma once

#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_umd.h"
#include "storyland_psp_memory_stick.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

// Partial IoFileMgrForUser support. Async UMD operations complete immediately
// on the host and retain their result until the guest collects it; worker
// scheduling, callbacks and real UMD timing are not modeled.
// The file IDs here are experimental and separate from UMD internal handles.
class StorylandPspIo {
public:
    enum class Result { Unhandled, Completed, Failed };

    bool mount(const std::filesystem::path& path, std::string& error) {
        if (!umd_.mount(path, error)) return false;
        files_.clear();
        memoryFiles_.clear();
        memoryStick_.closeAll();
        directories_.clear();
        pending_.clear();
        directoryEntryCount_ = 0;
        return true;
    }

    bool mountMemoryStick(const std::filesystem::path& root, std::string& error) {
        if (!memoryFiles_.empty()) { error = "Close Memory Stick files before changing the mounted directory."; return false; }
        for (const auto& directory : directories_) {
            if (directory.second.memoryStick) { error = "Close Memory Stick directories before changing the mounted directory."; return false; }
        }
        StorylandPspMemoryStick next;
        if (!next.mount(root, error)) return false;
        memoryStick_ = std::move(next);
        return true;
    }
    StorylandPspMemoryStick& memoryStick() { return memoryStick_; }
    const StorylandPspMemoryStick& memoryStick() const { return memoryStick_; }

    void unmount() {
        files_.clear();
        memoryFiles_.clear();
        memoryStick_.closeAll();
        directories_.clear();
        pending_.clear();
        directoryEntryCount_ = 0;
        umd_.unmount();
    }

    bool peek(std::uint32_t guestId, std::size_t requested,
              std::vector<std::uint8_t>& bytes, std::string& error) const {
        const auto file = files_.find(guestId);
        if (file == files_.end()) { error = "Invalid PSP file ID."; return false; }
        return umd_.peek(file->second, requested, bytes, error);
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, std::string& error) {
        if (imported.library != "IoFileMgrForUser") return Result::Unhandled;
        switch (imported.nid) {
        case 0x109f50bcu: return open(cpu, bus, error);
        case 0x89aa9906u: return openAsync(cpu, bus, error);
        case 0x810c4bc3u: return close(cpu, error);
        case 0x6a638d83u: return read(cpu, bus, error);
        case 0x42ec03acu: return write(cpu, bus, error);
        case 0x0facab19u: return writeAsync(cpu, bus, error);
        case 0x06a70004u: return memoryPathOperation(cpu, bus, error, 0);
        case 0xf27a9c51u: return memoryPathOperation(cpu, bus, error, 1);
        case 0x1117c65fu: return memoryPathOperation(cpu, bus, error, 2);
        case 0x779103a0u: return rename(cpu, bus, error);
        case 0x27eb27b8u: return seek64(cpu, error);
        case 0x68963324u: return seek32(cpu, error);
        case 0xa0b5a7c2u: return readAsync(cpu, bus, error);
        case 0xff5940b6u: return closeAsync(cpu, error);
        case 0x1b385d8fu: return seekAsync(cpu, error, false);
        case 0x71b19e77u: return seekAsync(cpu, error, true);
        case 0x3251ea56u: return collectAsync(cpu, bus, error, cpu.gpr[5]);
        case 0xe23eec33u: return collectAsync(cpu, bus, error, cpu.gpr[5]);
        case 0xcb05f8d6u: return collectAsync(cpu, bus, error, cpu.gpr[6]);
        case 0xb293727fu: return changeAsyncPriority(cpu, error);
        case 0xb29ddf9cu: return openDirectory(cpu, bus, error);
        case 0xe3eb004cu: return readDirectory(cpu, bus, error);
        case 0xeb092469u: return closeDirectory(cpu, error);
        case 0xace946e8u: return getStat(cpu, bus, error);
        case 0x54f5fb11u: return deviceControl(cpu, bus, error);
        default: return Result::Unhandled;
        }
    }

private:
    static constexpr std::uint32_t BadFile = 0x80020323u;
    static constexpr std::uint32_t AsyncBusy = 0x80020329u;
    static constexpr std::uint32_t NoAsync = 0x8002032au;
    static constexpr std::uint32_t NoDevice = 0x80010013u;

    // No Memory Stick backend is currently mounted. Both absolute and
    // device-relative PSP paths use the same ms0: device prefix.
    static bool isUnassignedMemoryStick(const std::string& path) {
        return path.size() >= 4 && (path[0] == 'm' || path[0] == 'M') &&
            (path[1] == 's' || path[1] == 'S') && path[2] == '0' && path[3] == ':';
    }

    static Result guestResult(StorylandPspCpu& cpu, std::string& error, std::uint32_t value) {
        cpu.returnFromHostFunction(value);
        error.clear();
        return Result::Completed;
    }

    Result readAsync(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        const auto m = memoryFiles_.find(cpu.gpr[4]);
        if (m != memoryFiles_.end()) { if (pending_.count(m->first)) return guestResult(cpu,error,AsyncBusy); std::uint32_t n=0; const auto rc=memoryStick_.read(m->second,bus,cpu.gpr[5],cpu.gpr[6],n); if(rc) return guestResult(cpu,error,rc); pending_.emplace(m->first,Pending{n,false}); return guestResult(cpu,error,0); }
        const auto file = files_.find(cpu.gpr[4]);
        if (file == files_.end()) return guestResult(cpu, error, BadFile);
        if (pending_.count(file->first)) return guestResult(cpu, error, AsyncBusy);
        std::uint32_t count = 0;
        if (!umd_.read(file->second, bus, cpu.gpr[5], cpu.gpr[6], count, error)) return Result::Failed;
        pending_.emplace(file->first, Pending{std::uint64_t(count), false});
        return guestResult(cpu, error, 0);
    }

    Result closeAsync(StorylandPspCpu& cpu, std::string& error) {
        const auto m = memoryFiles_.find(cpu.gpr[4]);
        if (m != memoryFiles_.end()) { if (pending_.count(m->first)) return guestResult(cpu,error,AsyncBusy); pending_.emplace(m->first,Pending{0,true}); return guestResult(cpu,error,0); }
        const auto file = files_.find(cpu.gpr[4]);
        if (file == files_.end()) return guestResult(cpu, error, BadFile);
        if (pending_.count(file->first)) return guestResult(cpu, error, AsyncBusy);
        pending_.emplace(file->first, Pending{0, true});
        return guestResult(cpu, error, 0);
    }

    Result seekAsync(StorylandPspCpu& cpu, std::string& error, bool wide) {
        const auto m = memoryFiles_.find(cpu.gpr[4]);
        if (m != memoryFiles_.end()) { if (pending_.count(m->first)) return guestResult(cpu,error,AsyncBusy); const std::uint64_t b=wide ? std::uint64_t(cpu.gpr[6])|(std::uint64_t(cpu.gpr[7])<<32) : std::uint64_t(cpu.gpr[5]); const std::int64_t off=wide ? (b<=0x7fffffffffffffffull ? std::int64_t(b) : -1-std::int64_t(~b)) : (b<0x80000000u ? std::int64_t(b) : std::int64_t(b)-0x100000000ll); std::uint64_t pos=0; const auto rc=memoryStick_.seek(m->second,off,int(wide?cpu.gpr[8]:cpu.gpr[6]),pos,wide?0x7fffffffffffffffull:0x7fffffffu); if(rc)return guestResult(cpu,error,rc); pending_.emplace(m->first,Pending{pos,false}); return guestResult(cpu,error,0); }
        const auto file = files_.find(cpu.gpr[4]);
        if (file == files_.end()) return guestResult(cpu, error, BadFile);
        if (pending_.count(file->first)) return guestResult(cpu, error, AsyncBusy);
        const std::uint64_t bits = wide ? std::uint64_t(cpu.gpr[6]) | (std::uint64_t(cpu.gpr[7]) << 32)
                                        : std::uint64_t(cpu.gpr[5]);
        const std::int64_t offset = wide
            ? (bits <= 0x7fffffffffffffffull ? std::int64_t(bits) : -1 - std::int64_t(~bits))
            : (bits < 0x80000000u ? std::int64_t(bits) : std::int64_t(bits) - 0x100000000ll);
        const auto origin = wide ? cpu.gpr[8] : cpu.gpr[6];
        std::uint64_t position = 0;
        if (!umd_.seek(file->second, offset, int(origin), position, error,
                wide ? std::uint64_t(0x7fffffffffffffffull) : std::uint64_t(0x7fffffffu)))
            return Result::Failed;
        pending_.emplace(file->first, Pending{position, false});
        return guestResult(cpu, error, 0);
    }

    Result collectAsync(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error,
                        std::uint32_t address) {
        if (!files_.count(cpu.gpr[4]) && !memoryFiles_.count(cpu.gpr[4])) return guestResult(cpu, error, BadFile);
        const auto pending = pending_.find(cpu.gpr[4]);
        if (pending == pending_.end()) return guestResult(cpu, error, NoAsync);
        if (address && ((address & 3u) || !bus.canAccessRamRange(address, 8))) {
            error = "PSP asynchronous result is outside RAM or misaligned.";
            return Result::Failed;
        }
        if (address && (!bus.write32(address, std::uint32_t(pending->second.result)) ||
                        !bus.write32(address + 4, std::uint32_t(pending->second.result >> 32)))) {
            error = "Cannot write the PSP asynchronous result.";
            return Result::Failed;
        }
        if (pending->second.close) {
            const auto memory = memoryFiles_.find(cpu.gpr[4]);
            if (memory != memoryFiles_.end()) { memoryStick_.close(memory->second); memoryFiles_.erase(memory); }
            else { const auto file = files_.find(cpu.gpr[4]);
                if (!umd_.close(file->second, error)) return Result::Failed; files_.erase(file); }
        }
        pending_.erase(pending);
        return guestResult(cpu, error, 0);
    }

    Result deviceControl(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        std::string device;
        if (!guestString(cpu.gpr[4], bus, device)) {
            error = "Cannot read the PSP device-control path."; return Result::Failed;
        }
        for (auto& character : device) {
            if (character >= 'A' && character <= 'Z') character = char(character - 'A' + 'a');
        }
        if (device != "fatms0:" || cpu.gpr[5] != 0x02425823u) {
            error = "Unsupported PSP device-control command or device."; return Result::Failed;
        }
        // The FAT device reports an assigned medium only while a root is mounted.
        const auto output = cpu.gpr[8];
        const auto outputSize = cpu.gpr[9];
        if (outputSize < 4 || (output & 3u) || !bus.canAccessRamRange(output, 4)) {
            error = "Invalid PSP memory-stick state output."; return Result::Failed;
        }
        if (!bus.write32(output, memoryStick_.mounted() ? 1u : 0u)) {
            error = "Cannot write PSP memory-stick state."; return Result::Failed;
        }
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    Result openDirectory(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        std::string path;
        if (!guestString(cpu.gpr[4], bus, path)) {
            error = "Cannot read the PSP directory path."; return Result::Failed;
        }
        if (isUnassignedMemoryStick(path) && !memoryStick_.mounted()) return guestResult(cpu, error, NoDevice);
        if (nextId_ > 0x7fffffffu || directories_.size() >= StorylandPspUmd::MaximumOpenFiles) {
            error = "Too many PSP directory handles."; return Result::Failed;
        }
        std::vector<StorylandPs2Disc::NamedEntry> entries;
        bool missing = false;
        if (StorylandPspMemoryStick::isPath(path)) {
            const auto result = memoryStick_.list(path, entries);
            if (result) return guestResult(cpu,error,result);
        } else if (!umd_.listDirectory(path, entries, error, &missing)) {
            if (!missing) return Result::Failed;
            cpu.returnFromHostFunction(0x80010002u);
            error.clear();
            return Result::Completed;
        }
        constexpr std::size_t maximumEntries = 65536;
        if (entries.size() > maximumEntries - directoryEntryCount_) {
            error = "Too many PSP directory entries are open."; return Result::Failed;
        }
        const auto id = nextId_++;
        directoryEntryCount_ += entries.size();
        directories_.emplace(id, Directory{std::move(entries), 0, StorylandPspMemoryStick::isPath(path)});
        cpu.returnFromHostFunction(id);
        error.clear();
        return Result::Completed;
    }

    Result closeDirectory(StorylandPspCpu& cpu, std::string& error) {
        const auto directory = directories_.find(cpu.gpr[4]);
        if (directory == directories_.end()) {
            error = "Invalid PSP directory ID."; return Result::Failed;
        }
        directoryEntryCount_ -= directory->second.entries.size();
        directories_.erase(directory);
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    Result readDirectory(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        auto directory = directories_.find(cpu.gpr[4]);
        if (directory == directories_.end()) { error = "Invalid PSP directory ID."; return Result::Failed; }
        const auto address = cpu.gpr[5];
        constexpr std::size_t nameOffset = 0x58;
        constexpr std::size_t writtenSize = nameOffset + 256;
        constexpr std::size_t structureSize = 0x160;
        if (!bus.canAccessRamRange(address, structureSize)) {
            error = "PSP directory entry is outside RAM."; return Result::Failed;
        }
        if (directory->second.position == directory->second.entries.size()) {
            if (!bus.write8(address + nameOffset, 0)) { error = "Cannot write the PSP directory entry."; return Result::Failed; }
            cpu.returnFromHostFunction(0);
            error.clear();
            return Result::Completed;
        }
        const auto& entry = directory->second.entries[directory->second.position];
        if (entry.name.size() >= 256) { error = "ISO name exceeds the PSP directory entry."; return Result::Failed; }
        std::vector<std::uint8_t> data(writtenSize);
        for (std::size_t i = 0; i < data.size(); ++i) {
            if (!bus.read8(address + static_cast<std::uint32_t>(i), data[i])) {
                error = "Cannot read the PSP directory entry."; return Result::Failed;
            }
        }
        fillStat(data, entry, directory->second.memoryStick);
        std::fill(data.begin() + nameOffset, data.end(), 0);
        std::copy(entry.name.begin(), entry.name.end(), data.begin() + nameOffset);
        if (!bus.loadBytes(address, data.data(), data.size())) {
            error = "Cannot write the PSP directory entry."; return Result::Failed;
        }
        ++directory->second.position;
        cpu.returnFromHostFunction(1);
        error.clear();
        return Result::Completed;
    }

    Result getStat(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        std::string path;
        if (!guestString(cpu.gpr[4], bus, path)) {
            error = "Cannot read the PSP file path."; return Result::Failed;
        }
        constexpr std::size_t statSize = 0x58;
        const auto address = cpu.gpr[5];
        if (!bus.canAccessRamRange(address, statSize)) {
            error = "PSP file status is outside RAM."; return Result::Failed;
        }
        if (isUnassignedMemoryStick(path) && !memoryStick_.mounted()) return guestResult(cpu, error, NoDevice);
        StorylandPs2Disc::NamedEntry entry;
        bool missing = false;
        if (StorylandPspMemoryStick::isPath(path)) {
            const auto result = memoryStick_.stat(path, entry);
            if (result) return guestResult(cpu,error,result);
        } else if (!umd_.stat(path, entry, error, &missing)) {
            if (!missing) return Result::Failed;
            cpu.returnFromHostFunction(0x80010002u);
            error.clear();
            return Result::Completed;
        }
        std::vector<std::uint8_t> data(statSize);
        for (std::size_t i = 0; i < statSize; ++i) {
            if (!bus.read8(address + static_cast<std::uint32_t>(i), data[i])) {
                error = "Cannot read the PSP file status."; return Result::Failed;
            }
        }
        fillStat(data, entry, StorylandPspMemoryStick::isPath(path));
        if (!bus.loadBytes(address, data.data(), data.size())) {
            error = "Cannot write the PSP file status."; return Result::Failed;
        }
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    static void fillStat(std::vector<std::uint8_t>& data, const StorylandPs2Disc::NamedEntry& entry, bool memoryStick) {
        const auto put16 = [&data](std::size_t offset, std::uint16_t value) {
            data[offset] = std::uint8_t(value);
            data[offset + 1] = std::uint8_t(value >> 8);
        };
        const auto put32 = [&data](std::size_t offset, std::uint32_t value) {
            for (unsigned i = 0; i < 4; ++i) data[offset + i] = std::uint8_t(value >> (8 * i));
        };
        // Permissions and date timezone follow common PSP emulation practice;
        // the raw ISO timestamp and hardware-specific fields need PSP verification.
        const std::uint32_t permissions = memoryStick ? (entry.entry.directory ? 0777u : 0666u) : (entry.rawExtent ? 0444u : 0555u);
        put32(0, (entry.entry.directory ? 0x1000u : 0x2000u) | permissions);
        put32(4, entry.entry.directory ? 0x10u : 0x20u);
        put32(8, entry.entry.size);
        put32(12, 0);
        for (const std::size_t date : {std::size_t(0x10), std::size_t(0x20), std::size_t(0x30)}) {
            put16(date, std::uint16_t(1900u + entry.recordingTime[0]));
            for (std::size_t i = 1; i < 6; ++i) put16(date + i * 2, entry.recordingTime[i]);
            put32(date + 12, 0);
        }
        put32(0x40, entry.entry.sector);
    }

    static bool guestString(std::uint32_t address, const StorylandPspBus& bus, std::string& result) {
        std::string value;
        for (std::uint32_t i = 0; i < 1024; ++i) {
            if (address > 0xffffffffu - i) return false;
            std::uint8_t ch = 0;
            if (!bus.read8(address + i, ch)) return false;
            if (!ch) { result = std::move(value); return true; }
            value.push_back(char(ch));
        }
        return false;
    }

    // The default-setting case is modeled independently of asynchronous I/O.
    // Worker scheduling and per-file priority changes remain unsupported.
    Result changeAsyncPriority(StorylandPspCpu& cpu, std::string& error) {
        const auto priority = cpu.gpr[5];
        if (cpu.gpr[4] != 0xffffffffu) {
            error = "Per-file asynchronous I/O priority is not implemented."; return Result::Failed;
        }
        if (priority != 0xffffffffu && (priority < 8 || priority > 119)) {
            error = "Unsupported PSP asynchronous I/O priority."; return Result::Failed;
        }
        defaultAsyncPriority_ = priority;
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    Result open(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        std::string path;
        bool terminated = false;
        for (std::uint32_t i = 0; i < 1024; ++i) {
            if (cpu.gpr[4] > 0xffffffffu - i) break;
            std::uint8_t value = 0;
            if (!bus.read8(cpu.gpr[4] + i, value)) break;
            if (!value) { terminated = true; break; }
            path.push_back(char(value));
        }
        if (!terminated) { error = "Cannot read the PSP file path."; return Result::Failed; }
        if (isUnassignedMemoryStick(path) && !memoryStick_.mounted()) return guestResult(cpu, error, NoDevice);
        if (nextId_ > 0x7fffffffu) { error = "Experimental PSP file IDs are exhausted."; return Result::Failed; }
        if (StorylandPspMemoryStick::isPath(path)) {
            if (memoryFiles_.size() + files_.size() >= StorylandPspUmd::MaximumOpenFiles) return guestResult(cpu,error,0x80010018u);
            std::uint32_t handle = 0; const auto result = memoryStick_.open(path,cpu.gpr[5],handle);
            if (result) return guestResult(cpu,error,result);
            const auto id = nextId_++; memoryFiles_.emplace(id,handle); return guestResult(cpu,error,id);
        }
        std::uint32_t handle = 0;
        bool missing = false;
        if (!umd_.open(path, cpu.gpr[5], handle, error, &missing)) {
            if (!missing) return Result::Failed;
            cpu.returnFromHostFunction(0x80010002u);
            error.clear();
            return Result::Completed;
        }
        const auto id = nextId_++;
        files_.emplace(id, handle);
        cpu.returnFromHostFunction(id);
        error.clear();
        return Result::Completed;
    }

    Result openAsync(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        // This partial backend performs the host open immediately, like its
        // other asynchronous operations, but retains the result until it is
        // collected. It does not model the PSP I/O worker or device latency.
        const Result result = open(cpu, bus, error);
        if (result != Result::Completed) return result;
        const std::uint32_t descriptor = cpu.gpr[2];
        if ((descriptor & 0x80000000u) == 0 && (files_.count(descriptor) || memoryFiles_.count(descriptor)))
            pending_.emplace(descriptor, Pending{std::uint64_t(descriptor), false});
        return Result::Completed;
    }

    Result close(StorylandPspCpu& cpu, std::string& error) {
        const auto m=memoryFiles_.find(cpu.gpr[4]);
        if(m!=memoryFiles_.end()) { if(pending_.count(m->first)) return guestResult(cpu,error,AsyncBusy); const auto rc=memoryStick_.close(m->second); if(!rc) memoryFiles_.erase(m); return guestResult(cpu,error,rc); }
        const auto file = files_.find(cpu.gpr[4]);
        if (file == files_.end()) { error = "Invalid PSP file ID."; return Result::Failed; }
        if (pending_.count(file->first)) return guestResult(cpu, error, AsyncBusy);
        if (!umd_.close(file->second, error)) return Result::Failed;
        files_.erase(file);
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    Result read(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        const auto m=memoryFiles_.find(cpu.gpr[4]);
        if(m!=memoryFiles_.end()) { if(pending_.count(m->first)) return guestResult(cpu,error,AsyncBusy); std::uint32_t n=0; const auto rc=memoryStick_.read(m->second,bus,cpu.gpr[5],cpu.gpr[6],n); return guestResult(cpu,error,rc?rc:n); }
        const auto file = files_.find(cpu.gpr[4]);
        if (file == files_.end()) { error = "Invalid PSP file ID."; return Result::Failed; }
        if (pending_.count(file->first)) return guestResult(cpu, error, AsyncBusy);
        std::uint32_t count = 0;
        if (!umd_.read(file->second, bus, cpu.gpr[5], cpu.gpr[6], count, error)) return Result::Failed;
        cpu.returnFromHostFunction(count);
        error.clear();
        return Result::Completed;
    }

    Result seek32(StorylandPspCpu& cpu, std::string& error) {
        const auto m=memoryFiles_.find(cpu.gpr[4]);
        if(m!=memoryFiles_.end()) { if(pending_.count(m->first)) return guestResult(cpu,error,AsyncBusy); const auto raw=cpu.gpr[5]; const std::int64_t off=raw<0x80000000u?std::int64_t(raw):std::int64_t(raw)-0x100000000ll; std::uint64_t pos=0; const auto rc=memoryStick_.seek(m->second,off,int(cpu.gpr[6]),pos,0x7fffffffu); return guestResult(cpu,error,rc?rc:std::uint32_t(pos)); }
        const auto file = files_.find(cpu.gpr[4]);
        if (file == files_.end()) { error = "Invalid PSP file ID."; return Result::Failed; }
        if (pending_.count(file->first)) return guestResult(cpu, error, AsyncBusy);
        const auto raw = cpu.gpr[5];
        const std::int64_t signedOffset = raw < 0x80000000u ? std::int64_t(raw) : std::int64_t(raw) - 0x100000000ll;
        std::uint64_t position = 0;
        if (!umd_.seek(file->second, signedOffset, int(cpu.gpr[6]), position, error, 0x7fffffffu)) return Result::Failed;
        cpu.returnFromHostFunction(static_cast<std::uint32_t>(position));
        error.clear();
        return Result::Completed;
    }

    Result seek64(StorylandPspCpu& cpu, std::string& error) {
        const auto m=memoryFiles_.find(cpu.gpr[4]);
        if(m!=memoryFiles_.end()) { if(pending_.count(m->first)){ guestResult(cpu,error,AsyncBusy); cpu.gpr[3]=0xffffffffu; return Result::Completed; } const std::uint64_t b=std::uint64_t(cpu.gpr[6])|(std::uint64_t(cpu.gpr[7])<<32); const std::int64_t off=b<=0x7fffffffffffffffull?std::int64_t(b):-1-std::int64_t(~b); std::uint64_t pos=0; const auto rc=memoryStick_.seek(m->second,off,int(cpu.gpr[8]),pos); guestResult(cpu,error,rc?rc:std::uint32_t(pos)); cpu.gpr[3]=rc?0xffffffffu:std::uint32_t(pos>>32); return Result::Completed; }
        const auto file = files_.find(cpu.gpr[4]);
        if (file == files_.end()) { error = "Invalid PSP file ID."; return Result::Failed; }
        if (pending_.count(file->first)) {
            guestResult(cpu, error, AsyncBusy);
            cpu.gpr[3] = 0xffffffffu;
            return Result::Completed;
        }
        // The 64-bit offset occupies the aligned EABI register pair a2/a3;
        // the following origin is passed in a4 (physical register 8).
        const std::uint32_t origin = cpu.gpr[8];
        const std::uint64_t bits = std::uint64_t(cpu.gpr[6]) | (std::uint64_t(cpu.gpr[7]) << 32);
        const std::int64_t offset = bits <= 0x7fffffffffffffffull
            ? std::int64_t(bits) : -1 - std::int64_t(~bits);
        if (origin > 2) { error = "Invalid UMD seek origin."; return Result::Failed; }
        std::uint64_t position = 0;
        if (!umd_.seek(file->second, offset, int(origin), position, error)) return Result::Failed;
        cpu.returnFromHostFunction(static_cast<std::uint32_t>(position));
        cpu.gpr[3] = static_cast<std::uint32_t>(position >> 32);
        error.clear();
        return Result::Completed;
    }

    Result write(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        const auto f=memoryFiles_.find(cpu.gpr[4]);if(f==memoryFiles_.end())return guestResult(cpu,error,BadFile);if(pending_.count(f->first))return guestResult(cpu,error,AsyncBusy);
        std::uint32_t n=0;const auto rc=memoryStick_.write(f->second,bus,cpu.gpr[5],cpu.gpr[6],n);return guestResult(cpu,error,rc?rc:n);
    }
    Result writeAsync(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        const auto f=memoryFiles_.find(cpu.gpr[4]);if(f==memoryFiles_.end())return guestResult(cpu,error,BadFile);if(pending_.count(f->first))return guestResult(cpu,error,AsyncBusy);
        std::uint32_t n=0;const auto rc=memoryStick_.write(f->second,bus,cpu.gpr[5],cpu.gpr[6],n);if(rc)return guestResult(cpu,error,rc);pending_.emplace(f->first,Pending{n,false});return guestResult(cpu,error,0);
    }
    Result rename(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
        std::string oldPath,newPath;
        if(!guestString(cpu.gpr[4],bus,oldPath)||!guestString(cpu.gpr[5],bus,newPath)) { error="Cannot read the PSP rename paths.";return Result::Failed; }
        if(!StorylandPspMemoryStick::isPath(oldPath)||!StorylandPspMemoryStick::isPath(newPath)){error="Unsupported PSP filesystem rename.";return Result::Failed;}
        return guestResult(cpu,error,memoryStick_.rename(oldPath,newPath));
    }
    Result memoryPathOperation(StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error, int op) {
        std::string path;if(!guestString(cpu.gpr[4],bus,path)){error="Cannot read the PSP file path.";return Result::Failed;}if(!StorylandPspMemoryStick::isPath(path)){error="Unsupported PSP filesystem operation.";return Result::Failed;}
        return guestResult(cpu,error,op==0?memoryStick_.makeDirectory(path):memoryStick_.remove(path,op==2));
    }

    StorylandPspUmd umd_;
    StorylandPspMemoryStick memoryStick_;
    std::map<std::uint32_t, std::uint32_t> memoryFiles_;
    std::map<std::uint32_t, std::uint32_t> files_;
    struct Pending { std::uint64_t result; bool close; };
    std::map<std::uint32_t, Pending> pending_;
    struct Directory { std::vector<StorylandPs2Disc::NamedEntry> entries; std::size_t position; bool memoryStick; };
    std::map<std::uint32_t, Directory> directories_;
    std::size_t directoryEntryCount_ = 0;
    std::uint32_t nextId_ = 0x10000u;
    std::uint32_t defaultAsyncPriority_ = 0xffffffffu;
};
