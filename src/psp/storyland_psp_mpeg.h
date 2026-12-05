#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_guest_call.h"
#include "storyland_psp_pmf_video.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <string>

// Guest-visible ring storage and real guest fill callback dispatch. Access-unit
// extraction and decoder context management remain separate unsupported APIs.
class StorylandPspMpeg {
public:
    enum class Result { Unhandled, Completed, Failed, GuestCall };
    void reset() { rings_.clear(); pending_ = {}; initialized_ = false; }
    bool isIdle() const { return !initialized_ && rings_.empty() && pending_.ring == 0; }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspGuestCall& guest,
                std::uint32_t thread, bool callbackActive, std::string& error) {
        if (imported.library != "sceMpeg") return Result::Unhandled;
        if (guest.active()) { error = "Nested PSP MPEG calls during a ring callback are not implemented."; return Result::Failed; }
        const auto a0 = cpu.gpr[4], a1 = cpu.gpr[5], a2 = cpu.gpr[6], a3 = cpu.gpr[7];
        auto done = [&](std::uint32_t value) { cpu.returnFromHostFunction(value); return Result::Completed; };
        auto fail = [&](const char* text) { error = text; return Result::Failed; };
        switch (imported.nid) {
        case 0x682a619bu:
            initialized_ = true;
            return done(0);
        case 0x874624d6u:
            if (!rings_.empty() || guest.active()) return fail("Finishing PSP MPEG with active rings is not implemented.");
            initialized_ = false;
            return done(0);
        case 0xd7a29f46u:
            if (static_cast<std::int32_t>(a0) < 0 || std::uint64_t(a0) * 2152u > std::numeric_limits<std::int32_t>::max())
                return fail("Unsupported PSP MPEG ring packet count.");
            return done(a0 * 2152u);
        case 0x611e9e11u: {
            if (!bus.canAccessRamRange(a0, 16) || !bus.canAccessRamRange(a1, 4) || (a1 & 3))
                return fail("Invalid PSP MPEG stream-size pointers.");
            std::array<std::uint8_t, 16> bytes{};
            for (unsigned i = 0; i < bytes.size(); ++i) bus.read8(a0 + i, bytes[i]);
            StorylandPspPmfDemux::Header header;
            if (!StorylandPspPmfDemux::inspect(bytes.data(), bytes.size(), header, error)) return Result::Failed;
            bus.write32(a1, header.streamSize);
            return done(0);
        }
        case 0x37295ed8u: {
            const std::uint32_t callback = cpu.gpr[8], argument = cpu.gpr[9];
            if (!initialized_) return fail("PSP MPEG ring construction requires initialization.");
            if (!a1 || std::uint64_t(a1) * 2152u > a3 || !bus.canAccessRamRange(a0, 44) || (a0 & 3) ||
                !bus.canAccessRamRange(a2, std::size_t(a1) * 2152u) ||
                !bus.canAccessRamRange(callback, 4) || (callback & 3))
                return fail("Invalid PSP MPEG ring construction arguments.");
            const auto ringStart = a0 & 0x1fffffffu, dataStart = a2 & 0x1fffffffu;
            if (std::uint64_t(ringStart) < std::uint64_t(dataStart) + std::uint64_t(a1) * 2152u &&
                std::uint64_t(dataStart) < std::uint64_t(ringStart) + 44)
                return fail("Overlapping PSP MPEG ring storage is unsupported.");
            if (rings_.count(a0)) return fail("Reconstructing an active PSP MPEG ring is unsupported.");
            Ring ring{a1, a2, callback, argument, 0, 0, 0, cpu.gpr[28], 0};
            const std::uint32_t words[] = {a1, 0, 0, 0, 2048, a2, callback, argument, a2 + a1 * 2048u};
            for (unsigned i = 0; i < 9; ++i) bus.write32(a0 + i * 4, words[i]);
            bus.write32(a0 + 40, 0);
            rings_.emplace(a0, ring);
            return done(0);
        }
        case 0x13407f13u:
            if (!rings_.count(a0) || pending_.ring == a0 || rings_.at(a0).owner) return fail("Invalid or busy PSP MPEG ring destruction.");
            rings_.erase(a0);
            return done(0);
        case 0xb5f6dc87u: {
            auto it = rings_.find(a0);
            if (it == rings_.end()) return fail("Unknown PSP MPEG ring.");
            return done(it->second.packets - it->second.used);
        }
        case 0xb240a59eu: {
            auto it = rings_.find(a0);
            if (it == rings_.end()) return fail("Unknown PSP MPEG ring.");
            if (callbackActive || guest.active()) return fail("Nested PSP MPEG ring callbacks are not implemented.");
            Ring& ring = it->second;
            if (static_cast<std::int32_t>(a1) < 0 || static_cast<std::int32_t>(a2) < 0)
                return fail("Negative PSP MPEG packet counts are unsupported.");
            const auto count = std::min({a1, a2, ring.packets - ring.used, ring.packets - ring.write});
            if (!count) return done(0);
            pending_ = {a0, count};
            const std::array<std::uint32_t, 3> args{ring.data + ring.write * 2048u, count, ring.argument};
            if (!guest.start(cpu, bus, thread, ring.callback, args, error)) { pending_ = {}; return Result::Failed; }
            cpu.gpr[28] = ring.callbackGp;
            return Result::GuestCall;
        }
        default: return Result::Unhandled;
        }
    }

    bool hasRing(std::uint32_t address) const { return rings_.count(address) != 0; }
    bool isRingEmpty(std::uint32_t address) const {
        const auto it = rings_.find(address);
        return it != rings_.end() && it->second.used == 0 && pending_.ring != address;
    }
    bool ringOverlaps(std::uint32_t ringAddress, std::uint32_t address, std::size_t bytes) const {
        auto it = rings_.find(ringAddress);
        if (it == rings_.end()) return true;
        const auto start = std::uint64_t(address & 0x1fffffffu);
        const auto end = start + bytes;
        const auto ringStart = std::uint64_t(ringAddress & 0x1fffffffu);
        const auto dataStart = std::uint64_t(it->second.data & 0x1fffffffu);
        const auto dataEnd = dataStart + std::uint64_t(it->second.packets) * 2152u;
        return (start < ringStart + 44 && ringStart < end) || (start < dataEnd && dataStart < end);
    }
    bool claimRing(std::uint32_t address, std::uint32_t owner, std::string& error) {
        auto it = rings_.find(address);
        if (it == rings_.end() || !owner || it->second.owner) {
            error = "Unknown or already claimed PSP MPEG ring."; return false;
        }
        it->second.owner = owner;
        return true;
    }
    bool releaseRing(std::uint32_t address, std::uint32_t owner, std::string& error) {
        auto it = rings_.find(address);
        if (it == rings_.end() || !owner || it->second.owner != owner) {
            error = "PSP MPEG ring owner mismatch."; return false;
        }
        it->second.owner = 0;
        return true;
    }

    bool takePacket(std::uint32_t address, StorylandPspBus& bus,
                    std::array<std::uint8_t, 2048>& packet, bool& available,
                    std::string& error) {
        auto it = rings_.find(address);
        if (it == rings_.end()) { error = "Unknown PSP MPEG ring."; return false; }
        Ring& ring = it->second;
        available = ring.used != 0;
        if (!available) return true;
        const auto source = ring.data + ring.read * 2048u;
        for (std::size_t i = 0; i < packet.size(); ++i) {
            if (!bus.read8(source + std::uint32_t(i), packet[i])) {
                error = "Invalid PSP MPEG ring packet storage."; return false;
            }
        }
        ring.read = (ring.read + 1) % ring.packets;
        --ring.used;
        bus.write32(address + 4, ring.read);
        bus.write32(address + 12, ring.used);
        return true;
    }

    bool complete(StorylandPspCpu& cpu, StorylandPspBus& bus, std::uint32_t callbackResult, std::string& error) {
        auto it = rings_.find(pending_.ring);
        if (it == rings_.end()) { error = "PSP MPEG fill callback returned without its ring."; return false; }
        Ring& ring = it->second;
        const auto count = static_cast<std::int32_t>(callbackResult);
        if (count < 0) { pending_ = {}; cpu.gpr[2] = callbackResult; return true; }
        if (std::uint32_t(count) > pending_.offered) { error = "PSP MPEG fill callback returned more packets than offered."; return false; }
        ring.write = (ring.write + std::uint32_t(count)) % ring.packets;
        ring.used += std::uint32_t(count);
        bus.write32(pending_.ring + 8, ring.write);
        bus.write32(pending_.ring + 12, ring.used);
        cpu.gpr[2] = std::uint32_t(count);
        pending_ = {};
        return true;
    }
private:
    struct Ring { std::uint32_t packets, data, callback, argument, write, used, read, callbackGp, owner; };
    struct Pending { std::uint32_t ring = 0, offered = 0; };
    std::map<std::uint32_t, Ring> rings_;
    Pending pending_;
    bool initialized_ = false;
};
