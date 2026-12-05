#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

struct Block {
    size_t offset = 0;
    uint32_t size = 0;
};

struct Payload {
    std::vector<uint8_t> bytes;
    std::array<Block, 6> blocks{};
};

struct ScriptProgress {
    uint32_t variableBytes = 0;
    uint32_t mainSize = 0;
    uint32_t largestMissionSize = 0;
    std::map<size_t, int32_t> persistentGlobals;
};

struct PlayerProgress {
    int32_t money = 0;
    uint8_t maximumHealth = 0;
    uint8_t maximumArmour = 0;
    bool neverTired = false;
    bool fastReload = false;
    bool fireproof = false;
    bool freePolice = false;
    bool freeHospital = false;
    bool canDriveBy = false;
};

struct MissionStatistics {
    float progressMade = 0;
    float progressTotal = 0;
    int32_t uniqueJumpsFound = 0;
    int32_t uniqueJumpsTotal = 0;
    int32_t missionsGiven = 0;
    int32_t killFrenziesPassed = 0;
    int32_t necksSnapped = 0;
    std::array<uint32_t, 6> empireJobs{};
    uint32_t empireAttacksSuccessful = 0;
    uint32_t empireAttacksUnsuccessful = 0;
    uint32_t empireDefensesSuccessful = 0;
    uint32_t empireDefensesUnsuccessful = 0;
    uint32_t empireDevelopmentSpending = 0;
    uint32_t empireRepairSpending = 0;
    uint32_t empireLargestEarning = 0;
    uint32_t empireTotalEarnings = 0;
    float maximumJumpDistance = 0;
    float maximumJumpHeight = 0;
    int32_t maximumJumpFlips = 0;
    int32_t maximumJumpSpins = 0;
    int32_t bestStuntJump = 0;
    int32_t taxiPassengers = 0;
    int32_t taxiMoney = 0;
    float longestFacePlantDistance = 0;
    int32_t outfitChanges = 0;
    int32_t shopliftersApprehended = 0;
    uint32_t daysPassed = 0;
    std::map<std::string, int32_t> basicCounters;
    std::string lastMissionPassed;
};

struct SimpleProgress {
    uint32_t currentWorldLevel = 0;
    int32_t area = 0;
    uint32_t millisecondsPerGameMinute = 0;
    uint8_t hour = 0;
    uint8_t minute = 0;
    uint32_t cumulativePlayMilliseconds = 0;
    int16_t previousWeather = 0;
    int16_t currentWeather = 0;
    int16_t forcedWeather = -1;
    float weatherInterpolation = 0;
};

struct SavedWeapon {
    int32_t weapon = 0;
    int32_t ammunition = 0;
    int32_t model = 0;
};

struct WeaponSnapshot {
    // Raw authenticated script values, not yet validated for a live game.
    // Before applying, check weapon and model definitions, slot compatibility,
    // ammunition limits, ownership and equipped selection as one transaction.
    bool available = false;
    std::array<SavedWeapon, 10> slots{};
    int32_t equipped = 0;
    int32_t armour = 0;
    int32_t money = 0;
};

inline uint32_t readWord(const std::vector<uint8_t>& bytes, size_t offset) {
    if (offset > bytes.size() || bytes.size() - offset < 4)
        throw std::runtime_error("Truncated VCS PSP save field.");
    return uint32_t(bytes[offset]) | uint32_t(bytes[offset + 1]) << 8 |
        uint32_t(bytes[offset + 2]) << 16 | uint32_t(bytes[offset + 3]) << 24;
}

// The caller must authenticate encrypted savedata before decoding its payload.
inline Payload decodePayload(std::vector<uint8_t> bytes) {
    constexpr size_t MaximumPayloadBytes = 16u * 1024u * 1024u;
    if (bytes.empty() || bytes.size() > MaximumPayloadBytes)
        throw std::runtime_error("Invalid VCS PSP save payload size.");
    constexpr const char* tags[] = {"SIMP", "SRPT", "GRGE", "PLYR", "STAT", "OVER"};
    Payload result;
    result.bytes = std::move(bytes);
    size_t cursor = 0;
    for (size_t index = 0; index < result.blocks.size(); ++index) {
        if (cursor > result.bytes.size() || result.bytes.size() - cursor < 8 ||
            std::memcmp(result.bytes.data() + cursor, tags[index], 4) != 0)
            throw std::runtime_error("Invalid VCS PSP save block order.");
        const uint32_t length = readWord(result.bytes, cursor + 4);
        cursor += 8;
        if (length > result.bytes.size() - cursor)
            throw std::runtime_error("Truncated VCS PSP save block.");
        result.blocks[index] = {cursor, length};
        const size_t padding = (4u - (length & 3u)) & 3u;
        if (padding > result.bytes.size() - cursor - length)
            throw std::runtime_error("Truncated VCS PSP save block padding.");
        cursor += size_t(length) + padding;
    }
    if (cursor != result.bytes.size())
        throw std::runtime_error("Unexpected data after the VCS PSP save blocks.");
    if (result.blocks[0].size != 200 || result.blocks[2].size != 8132 ||
        result.blocks[3].size != 352 || result.blocks[4].size != 926 ||
        result.blocks[5].size != 2400)
        throw std::runtime_error("Unsupported VCS PSP save layout.");
    const auto& script = result.blocks[1];
    if (script.size < 12 || std::memcmp(result.bytes.data() + script.offset, "SCR\0", 4) != 0 ||
        readWord(result.bytes, script.offset + 4) != script.size - 8 ||
        readWord(result.bytes, script.offset + 8) > script.size - 12)
        throw std::runtime_error("Invalid VCS PSP script block.");
    return result;
}

inline PlayerProgress readPlayerProgress(const Payload& payload) {
    const Payload checked = decodePayload(payload.bytes);
    const auto& player = checked.blocks[3];
    // PSP LoadPlayerInfo at 0x15d158 copies the first PLYR word into the
    // player's money field. The native money handler at 0x0f177c adds to that
    // same field and formats the result with the game's "$%d" string.
    const uint32_t bits = readWord(checked.bytes, player.offset);
    PlayerProgress result;
    std::memcpy(&result.money, &bits, sizeof(result.money));
    // PSP opcodes 0340 and 0341 increment player bytes 336 and 337; the
    // PLYR loader copies save offsets 22 and 23 into those respective bytes.
    result.maximumHealth = checked.bytes[player.offset + 22];
    result.maximumArmour = checked.bytes[player.offset + 23];
    // The loader maps these bytes to fields set by PSP opcodes 01FB, 01FC,
    // 04D4, 0286, 0287 and 0319, respectively.
    result.neverTired = checked.bytes[player.offset + 19] != 0;
    result.fastReload = checked.bytes[player.offset + 20] != 0;
    result.fireproof = checked.bytes[player.offset + 21] != 0;
    result.freePolice = checked.bytes[player.offset + 24] != 0;
    result.freeHospital = checked.bytes[player.offset + 25] != 0;
    result.canDriveBy = checked.bytes[player.offset + 26] != 0;
    return result;
}

inline int32_t readCurrentRadioChannel(const Payload& payload) {
    const Payload checked = decodePayload(payload.bytes);
    const auto& simple = checked.blocks[0];
    // PSP SIMP load passes signed byte +128 to the current-radio setter.
    int8_t channel = 0;
    std::memcpy(&channel, &checked.bytes[simple.offset + 128], 1);
    return int32_t(channel);
}

inline SimpleProgress readSimpleProgress(const Payload& payload) {
    const Payload checked = decodePayload(payload.bytes);
    const auto& simple = checked.blocks[0];
    const auto half = [&](size_t relative) {
        const size_t offset = simple.offset + relative;
        const uint16_t bits = uint16_t(checked.bytes[offset]) | uint16_t(checked.bytes[offset + 1]) << 8;
        int16_t value = 0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    };
    SimpleProgress result;
    result.currentWorldLevel = readWord(checked.bytes, simple.offset + 8);
    const uint32_t area = readWord(checked.bytes, simple.offset + 12);
    std::memcpy(&result.area, &area, sizeof(result.area));
    result.millisecondsPerGameMinute = readWord(checked.bytes, simple.offset + 20);
    // PSP 0x2b2dec restores the clock; 0x2b2a54 restores weather types.
    result.hour = checked.bytes[simple.offset + 28];
    result.minute = checked.bytes[simple.offset + 29];
    // This is accumulated play time, not the current-session game timer.
    result.cumulativePlayMilliseconds = readWord(checked.bytes, simple.offset + 32);
    result.previousWeather = half(56);
    result.currentWeather = half(58);
    result.forcedWeather = half(60);
    const uint32_t interpolation = readWord(checked.bytes, simple.offset + 68);
    std::memcpy(&result.weatherInterpolation, &interpolation, sizeof(result.weatherInterpolation));
    return result;
}

inline MissionStatistics readMissionStatistics(const Payload& payload) {
    const Payload checked = decodePayload(payload.bytes);
    const auto& statistics = checked.blocks[4];
    MissionStatistics result;
    // The PSP STAT loader at 0x18efd4 restores these fields to the locations
    // modified by opcodes 01DF/01E0 (progress), 01E6/01E7 (jumps), and
    // 01EA/01EB (mission given and last passed mission key).
    uint32_t bits = readWord(checked.bytes, statistics.offset + 120);
    std::memcpy(&result.progressMade, &bits, sizeof(result.progressMade));
    bits = readWord(checked.bytes, statistics.offset + 124);
    std::memcpy(&result.progressTotal, &bits, sizeof(result.progressTotal));
    bits = readWord(checked.bytes, statistics.offset + 188);
    std::memcpy(&result.uniqueJumpsFound, &bits, sizeof(result.uniqueJumpsFound));
    bits = readWord(checked.bytes, statistics.offset + 192);
    std::memcpy(&result.uniqueJumpsTotal, &bits, sizeof(result.uniqueJumpsTotal));
    bits = readWord(checked.bytes, statistics.offset + 196);
    std::memcpy(&result.missionsGiven, &bits, sizeof(result.missionsGiven));
    bits = readWord(checked.bytes, statistics.offset + 280);
    std::memcpy(&result.killFrenziesPassed, &bits, sizeof(result.killFrenziesPassed));
    bits = readWord(checked.bytes, statistics.offset + 284);
    std::memcpy(&result.necksSnapped, &bits, sizeof(result.necksSnapped));
    // PSP empire-stat handlers update these locations restored by the STAT
    // loader. Keep them as unsigned 32-bit counters, as in the native VM.
    for (size_t index = 0; index < result.empireJobs.size(); ++index)
        result.empireJobs[index] = readWord(checked.bytes, statistics.offset + 746 + index * 4);
    result.empireAttacksSuccessful = readWord(checked.bytes, statistics.offset + 770);
    result.empireAttacksUnsuccessful = readWord(checked.bytes, statistics.offset + 774);
    result.empireDefensesSuccessful = readWord(checked.bytes, statistics.offset + 778);
    result.empireDefensesUnsuccessful = readWord(checked.bytes, statistics.offset + 782);
    result.empireDevelopmentSpending = readWord(checked.bytes, statistics.offset + 786);
    result.empireRepairSpending = readWord(checked.bytes, statistics.offset + 790);
    result.empireLargestEarning = readWord(checked.bytes, statistics.offset + 794);
    result.empireTotalEarnings = readWord(checked.bytes, statistics.offset + 798);
    const auto signedField = [&](size_t offset) {
        const uint32_t raw = readWord(checked.bytes, statistics.offset + offset);
        int32_t value = 0;
        std::memcpy(&value, &raw, sizeof(value));
        return value;
    };
    const auto floatField = [&](size_t offset) {
        const uint32_t raw = readWord(checked.bytes, statistics.offset + offset);
        float value = 0;
        std::memcpy(&value, &raw, sizeof(value));
        return value;
    };
    // Retail STAT addresses were cross-checked with opcodes 01E1..01E9,
    // 03B0, 03DF, 04EA and the empire-defence handlers 050C/050D.
    result.maximumJumpDistance = floatField(168);
    result.maximumJumpHeight = floatField(172);
    result.maximumJumpFlips = signedField(176);
    result.maximumJumpSpins = signedField(180);
    result.bestStuntJump = signedField(184);
    result.taxiPassengers = signedField(200);
    result.taxiMoney = signedField(204);
    result.longestFacePlantDistance = floatField(324);
    result.outfitChanges = signedField(378);
    result.shopliftersApprehended = signedField(802);
    result.daysPassed = readWord(checked.bytes, statistics.offset + 156);
    // PSP statistics-menu GXT references identify these destinations in the
    // retail STAT loader; keep each name aligned with Storyland's stat keys.
    struct Counter { const char* name; size_t offset; };
    constexpr Counter counters[] = {
        {"PeopleKilledByPlayer", 0}, {"PeopleKilledByOthers", 4},
        {"CarsExploded", 8}, {"BoatsExploded", 12}, {"TyresPopped", 16},
        {"RoundsFiredByPlayer", 20}, {"HelisDestroyed", 116},
        {"KgsOfExplosivesUsed", 128}, {"BulletsThatHit", 132},
        {"HeadsPopped", 136}, {"WantedStarsAttained", 140},
        {"WantedStarsEvaded", 144}, {"TimesArrested", 148},
        {"TimesDied", 152}, {"Sprayings", 164},
        {"LivesSavedWithAmbulance", 248}, {"CriminalsCaught", 252},
        {"FiresExtinguished", 256}, {"HighestLevelVigilanteMission", 260},
        {"HighestLevelAmbulanceMission", 264}, {"HighestLevelFireMission", 268},
        {"PhotosTaken", 272}, {"TimesDrowned", 288}, {"SeagullsKilled", 292}
    };
    for (const auto& counter : counters)
        result.basicCounters.emplace(counter.name, signedField(counter.offset));
    for (size_t index = 0; index < 8; ++index) {
        const char value = char(checked.bytes[statistics.offset + 354 + index]);
        if (!value) break;
        result.lastMissionPassed.push_back(value);
    }
    return result;
}

inline ScriptProgress readScriptProgress(const Payload& payload, const std::vector<uint8_t>& scm) {
    // Revalidate all offsets even when the caller constructed Payload directly.
    const Payload checked = decodePayload(payload.bytes);
    const auto& script = checked.blocks[1];
    if (scm.size() < 32 || scm[8] != 2 || scm[9] != 0 || scm[10] != 6)
        throw std::runtime_error("Load the matching VCS PSP MAIN.SCM before importing progress.");
    const uint32_t variableBytes = readWord(scm, 11);
    const uint32_t savedVariableBytes = readWord(checked.bytes, script.offset + 8);
    if (variableBytes < 8 || variableBytes % 4 || variableBytes > 6656u * 4u ||
        savedVariableBytes != variableBytes || variableBytes > script.size - 12 ||
        std::memcmp(scm.data() + 8, checked.bytes.data() + script.offset + 12, 8) != 0)
        throw std::runtime_error("VCS PSP save and MAIN.SCM variable spaces do not match.");
    const size_t table = size_t(variableBytes) + 16;
    if (table > scm.size() || scm.size() - table < 4)
        throw std::runtime_error("Invalid MAIN.SCM persistent-variable table.");
    const uint32_t count = readWord(scm, table);
    if (count > variableBytes / 4 || size_t(count) > (scm.size() - table - 4) / 2)
        throw std::runtime_error("Invalid MAIN.SCM persistent-variable table.");
    const size_t metadata = script.offset + 12u + variableBytes;
    const size_t scriptEnd = script.offset + script.size;
    if (metadata > scriptEnd || scriptEnd - metadata < 4)
        throw std::runtime_error("Invalid VCS PSP script metadata.");
    const uint32_t metadataSize = readWord(checked.bytes, metadata);
    // The final two words of metadata are also the first two program-size
    // words, so only eight more bytes are needed for flags and thread count.
    if (metadataSize < 20 || metadataSize > scriptEnd - metadata ||
        scriptEnd - metadata - metadataSize < 8)
        throw std::runtime_error("Invalid VCS PSP script metadata.");
    const size_t sizes = metadata + metadataSize - 8;
    const uint32_t threads = readWord(checked.bytes, sizes + 12);
    // PSP initializes a pool of 128 native script records (0x06512c).
    // They are validated as opaque data, not instantiated as Storyland VMs.
    if (threads > 128 || size_t(threads) * 536u != scriptEnd - sizes - 16)
        throw std::runtime_error("Invalid VCS PSP script thread table.");
    ScriptProgress result;
    result.variableBytes = variableBytes;
    result.mainSize = readWord(checked.bytes, sizes);
    result.largestMissionSize = readWord(checked.bytes, sizes + 4);
    if (result.mainSize != readWord(scm, 0) || result.largestMissionSize != readWord(scm, 4) ||
        result.mainSize > scm.size() || result.mainSize <= variableBytes)
        throw std::runtime_error("VCS PSP save and MAIN.SCM program sizes do not match.");
    for (uint32_t index = 0; index < count; ++index) {
        const size_t entry = table + 4 + size_t(index) * 2;
        const uint32_t offset = uint32_t(scm[entry]) | uint32_t(scm[entry + 1]) << 8;
        if (offset < 8 || offset % 4 || offset > variableBytes - 4)
            throw std::runtime_error("Invalid persistent-variable address in MAIN.SCM.");
        if (!result.persistentGlobals.emplace(offset / 4,
            int32_t(readWord(checked.bytes, script.offset + 12 + offset))).second)
            throw std::runtime_error("Duplicate persistent-variable address in MAIN.SCM.");
    }
    return result;
}

inline WeaponSnapshot readWeaponSnapshot(const ScriptProgress& progress,
    const std::vector<uint8_t>& scm) {
    // Retail MAIN's save function queries each of ten weapon slots into these
    // three global arrays; its restoration function consumes the same arrays.
    // Do not infer this layout for a different script merely because its size
    // matches. Other revisions remain available as opaque persistent globals.
    constexpr std::array<uint8_t, 17> capture{{
        0xe7, 0x02, 0xd0, 0x0e, 0x0e, 0xe6, 0xf4, 0x00, 0x0a,
        0xe6, 0xfe, 0x00, 0x0a, 0xe7, 0x08, 0x00, 0x0a
    }};
    constexpr std::array<uint8_t, 12> restore{{
        0x06, 0x01, 0xd0, 0x0e, 0xe6, 0xf4, 0x00, 0x0a,
        0xe6, 0xfe, 0x00, 0x0a
    }};
    constexpr std::array<uint8_t, 18> capturePlayer{{
        0xc0, 0x02, 0xd0, 0x0e, 0xce, 0x12,
        0xfe, 0x02, 0xd0, 0x0e, 0xce, 0x13,
        0x96, 0x00, 0xd0, 0x0e, 0xce, 0x14
    }};
    const auto contains = [&](const auto& pattern) {
        return std::search(scm.begin(), scm.end(), pattern.begin(), pattern.end()) != scm.end();
    };
    WeaponSnapshot result;
    if (!contains(capture) || !contains(restore) || !contains(capturePlayer)) return result;
    for (size_t index = 244; index <= 276; ++index)
        if (progress.persistentGlobals.find(index) == progress.persistentGlobals.end()) return result;
    for (size_t index = 0; index < result.slots.size(); ++index) {
        result.slots[index].weapon = progress.persistentGlobals.at(244 + index);
        result.slots[index].ammunition = progress.persistentGlobals.at(254 + index);
        result.slots[index].model = progress.persistentGlobals.at(264 + index);
    }
    result.equipped = progress.persistentGlobals.at(274);
    result.armour = progress.persistentGlobals.at(275);
    result.money = progress.persistentGlobals.at(276);
    result.available = true;
    return result;
}

// Update only the game-declared persistent variables; preserve all other blocks.
inline std::vector<uint8_t> writeScriptProgress(const Payload& original,
    const std::vector<uint8_t>& scm, const std::vector<int32_t>& globals) {
    const auto progress = readScriptProgress(original, scm);
    for (const auto& entry : progress.persistentGlobals) {
        if (entry.first >= globals.size())
            throw std::runtime_error("Runtime script globals are incomplete; PSP save was not changed.");
    }
    std::vector<uint8_t> result = original.bytes;
    const auto payload = decodePayload(result);
    const size_t base = payload.blocks[1].offset + 12u;
    for (const auto& entry : progress.persistentGlobals) {
        const uint32_t value = uint32_t(globals[entry.first]);
        const size_t offset = base + entry.first * 4u;
        for (unsigned byte = 0; byte < 4; ++byte)
            result[offset + byte] = uint8_t(value >> (byte * 8));
    }
    return result;
}

}
