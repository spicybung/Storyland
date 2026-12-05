#pragma once
#include <cstdint>
#include <vector>
#include <cstddef>
namespace StorylandVcsPsp {
inline uint32_t boneId(uint32_t flags, uint32_t key) {
    if (flags & 8u) return key & 255u;
    switch (key) {
    case 0xDF9EEB10u: return 0u; // Root
    case 0xB88AC017u: return 1u; // Pelvis
    case 0x9A64D380u: return 2u; // Spine
    case 0xBCFCE7C9u: return 3u; // Spine1
    case 0xE97BC418u: return 4u; // Neck
    case 0x6E99E4D7u: return 5u; // Head
    case 0x61DE94E8u: return 6u; // jaw
    case 0x8935A460u: return 21u; // Bip01 R Clavicle
    case 0x1157AAA1u: return 22u; // R UpperArm
    case 0x7A50C9A5u: return 23u; // R Forearm
    case 0xFE09A883u: return 24u; // R Hand
    case 0x5E160D0Fu: return 25u; // R Fingers
    case 0xB052153Bu: return 31u; // Bip01 L Clavicle
    case 0x28301BFAu: return 32u; // L UpperArm
    case 0x1E525046u: return 33u; // L Forearm
    case 0xC7D5CB68u: return 34u; // L Hand
    case 0x3A1494ECu: return 35u; // L Fingers
    case 0xCDD3854Cu: return 41u; // L Thigh
    case 0xCCEC4FC7u: return 42u; // L Calf
    case 0x2938B074u: return 43u; // L Foot
    case 0xFA3262DFu: return 51u; // R Thigh
    case 0xF5302C2Cu: return 52u; // R Calf
    case 0x10E4D39Fu: return 53u; // R Foot
    default: return UINT32_MAX;
    }
}
inline uint32_t mirrorId(uint32_t id) {
    if ((id >= 21 && id <= 25) || (id >= 41 && id <= 43)) return id + 10;
    if ((id >= 31 && id <= 35) || (id >= 51 && id <= 53)) return id - 10;
    return id;
}
inline size_t lastOrdinal(const std::vector<uint32_t>& ids, uint32_t id) {
    if (id == UINT32_MAX) return ids.size();
    for (size_t i = ids.size(); i > 0; --i) if (ids[i-1] == id) return i-1;
    return ids.size();
}
}
