#pragma once

#include <array>
#include <cstdint>

// Standalone EE TLB model. This does not provide caches, clock scheduling,
// exception entry, or CPU/bus integration. See EE Core User's Manual 3.2, 5.2.
class StorylandPs2Tlb {
public:
    static constexpr unsigned EntryCount = 48;
    enum class Result { Memory, Scratchpad, Refill, Invalid, Modified, AddressError, Unsupported };
    struct Translation {
        Result result = Result::Refill;
        std::uint32_t address = 0;
        unsigned cacheMode = 0;
    };

    std::uint32_t index = 0;
    std::uint32_t entryLo0 = 0;
    std::uint32_t entryLo1 = 0;
    std::uint32_t context = 0;
    std::uint32_t pageMask = 0;
    std::uint32_t wired = 0;
    std::uint32_t random = 47;
    std::uint32_t entryHi = 0;

    void reset() { *this = StorylandPs2Tlb{}; }

    bool writeRegister(unsigned reg, std::uint32_t value) {
        switch (reg) {
        case 0: index = (index & 0x80000000u) | (value & 0x3fu); return true;
        case 2: entryLo0 = value & 0x83ffffffu; return true;
        case 3: entryLo1 = value & 0x03ffffffu; return true;
        case 4: context = (context & 0x007ffff0u) | (value & 0xff800000u); return true;
        case 5: pageMask = value & 0x01ffe000u; return true;
        case 6:
            if ((value & 0x3fu) >= EntryCount) return false;
            wired = value & 0x3fu;
            random = EntryCount - 1;
            return true;
        case 10: entryHi = value & 0xffffe0ffu; return true;
        default: return false;
        }
    }

    bool readRegister(unsigned reg, std::uint32_t& value) const {
        switch (reg) {
        case 0: value = index; return true;
        case 1: value = random; return true;
        case 2: value = entryLo0; return true;
        case 3: value = entryLo1; return true;
        case 4: value = context; return true;
        case 5: value = pageMask; return true;
        case 6: value = wired; return true;
        case 10: value = entryHi; return true;
        default: return false;
        }
    }

    bool writeIndexed() { return writeEntry(index & 0x3fu); }
    bool writeRandom() { return writeEntry(random); }
    bool readIndexed() {
        const unsigned slot = index & 0x3fu;
        if (slot >= EntryCount || !entries_[slot].written) return false;
        const Entry& e = entries_[slot];
        pageMask = e.pageMask;
        entryHi = e.entryHi;
        entryLo0 = e.entryLo0;
        entryLo1 = e.entryLo1;
        if (e.entryLo0 & 0x80000000u) {
            entryLo0 = (entryLo0 & ~0x38u) | 0x10u;
            entryLo1 = (entryLo1 & ~0x38u) | 0x10u;
        }
        return true;
    }

    // Advance only for externally supplied executed CPU cycles.
    void advanceRandom(std::uint64_t executedCycles) {
        const std::uint64_t width = EntryCount - wired;
        const std::uint64_t relative = random - wired;
        random = wired + std::uint32_t((relative + width - (executedCycles % width)) % width);
    }

    // The caller supplies the CPU exception registers and the instruction PC.
    // Refill uses the refill vector only when EXL was clear. Invalid and
    // modified faults use the common vector even when EXL was clear.
    bool enterFault(Result result, std::uint32_t virtualAddress, bool store,
                    std::uint32_t instructionPc, bool delaySlot,
                    std::uint32_t& status, std::uint32_t& cause,
                    std::uint32_t& epc, std::uint32_t& badVAddr,
                    std::uint32_t& vector) {
        if (result != Result::Refill && result != Result::Invalid && result != Result::Modified)
            return false;
        const bool nested = (status & 2u) != 0;
        const std::uint32_t code = result == Result::Modified ? 1u : (store ? 3u : 2u);
        if (!nested) {
            epc = delaySlot ? instructionPc - 4u : instructionPc;
            cause = (cause & ~0x80000000u) | (delaySlot ? 0x80000000u : 0u);
        }
        cause = (cause & ~0x7cu) | (code << 2);
        badVAddr = virtualAddress;
        context = (context & 0xff800000u) | ((virtualAddress >> 9) & 0x007ffff0u);
        entryHi = (virtualAddress & 0xffffe000u) | (entryHi & 0xffu);
        status |= 2u;
        const bool bootstrap = (status & 0x00400000u) != 0;
        const bool refill = result == Result::Refill && !nested;
        vector = refill ? (bootstrap ? 0xbfc00200u : 0x80000000u) :
                          (bootstrap ? 0xbfc00380u : 0x80000180u);
        return true;
    }

    // Unmapped segments and privilege checks are included; cache behavior and
    // bus access remain the responsibility of the owning CPU.
    Translation translate(std::uint32_t address, std::uint32_t status, std::uint32_t config, bool store) const {
        const bool exception = (status & 6u) != 0;
        const unsigned mode = exception ? 0u : ((status >> 3) & 3u);
        if (mode == 3u) return {Result::Unsupported};
        if ((mode == 2u && address >= 0x80000000u) ||
            (mode == 1u && ((address >= 0x80000000u && address < 0xc0000000u) || address >= 0xe0000000u)))
            return {Result::AddressError};
        if (mode == 0u && address >= 0x80000000u && address < 0xc0000000u)
            return {Result::Memory, address & 0x1fffffffu, address < 0xa0000000u ? (config & 7u) : 2u};
        if ((status & 4u) && address < 0x80000000u)
            return {Result::Memory, address, 2u};
        const Entry* hit = nullptr;
        for (const auto& entry : entries_) {
            if (!entry.written) continue;
            const bool scratch = (entry.entryLo0 & 0x80000000u) != 0;
            const std::uint32_t pairMask = scratch ? 0x3fffu : (entry.pageMask | 0x1fffu);
            const bool global = (entry.entryLo0 & entry.entryLo1 & 1u) != 0;
            if ((address & ~pairMask) != (entry.entryHi & ~pairMask) ||
                (!global && (entry.entryHi & 0xffu) != (entryHi & 0xffu))) continue;
            if (hit) return {Result::Unsupported}; // Multiple matching TLB entries are undefined.
            hit = &entry;
        }
        if (!hit) return {Result::Refill};
        const bool scratch = (hit->entryLo0 & 0x80000000u) != 0;
        const std::uint32_t pairMask = scratch ? 0x3fffu : (hit->pageMask | 0x1fffu);
        const std::uint32_t pageSize = (pairMask + 1u) / 2u;
        const std::uint32_t lo = scratch ? hit->entryLo0 : ((address & pageSize) ? hit->entryLo1 : hit->entryLo0);
        if (!(lo & 2u)) return {Result::Invalid};
        if (store && !(lo & 4u)) return {Result::Modified};
        if (scratch) return {Result::Scratchpad, address & 0x3fffu, 2u};
        const unsigned cacheMode = (lo >> 3) & 7u;
        if (cacheMode != 2u && cacheMode != 3u && cacheMode != 7u) return {Result::Unsupported};
        const auto physicalBase = ((lo & 0x03ffffc0u) << 6) & ~(pageSize - 1u);
        return {Result::Memory, physicalBase | (address & (pageSize - 1u)), cacheMode};
    }

private:
    struct Entry {
        std::uint32_t pageMask = 0, entryHi = 0, entryLo0 = 0, entryLo1 = 0;
        bool written = false;
    };
    std::array<Entry, EntryCount> entries_{};

    bool writeEntry(unsigned slot) {
        if (slot >= EntryCount) return false;
        const bool scratch = (entryLo0 & 0x80000000u) != 0;
        const std::uint32_t mask = scratch ? 0 : pageMask;
        const bool validMask = mask == 0 || mask == 0x6000u || mask == 0x1e000u ||
            mask == 0x7e000u || mask == 0x1fe000u || mask == 0x7fe000u || mask == 0x1ffe000u;
        if (!validMask || (scratch && (((entryLo0 ^ entryLo1) & 6u) || (entryHi & 0x2000u)))) return false;
        const std::uint32_t global = entryLo0 & entryLo1 & 1u;
        const std::uint32_t lo0 = (entryLo0 & ~1u) | global;
        const std::uint32_t lo1 = (entryLo1 & ~1u) | global;
        entries_[slot] = {mask, entryHi, lo0, lo1, true};
        if (scratch) pageMask = 0;
        return true;
    }
};
