#pragma once

#include <cstdint>

struct StorylandLcsPs2WeaponSound {
    uint32_t sample = UINT32_MAX;
    uint32_t frequency = 0;
    bool looping = false;
};

inline StorylandLcsPs2WeaponSound storylandLcsPs2WeaponShot(int nativeWeapon) {
    // LCS PS2 pedestrian weapon dispatch: SLUS_214.23 table 0x3AEEA0.
    static constexpr uint16_t samples[] = {
        266, 99, 252, 275, 284, 275, 291, 305, 291, 225,
        269, 269, 281, 281, 266, 174, 216, 305, UINT16_MAX, 216
    };
    if (nativeWeapon < 16 || nativeWeapon >= 36) return {};
    const uint32_t sample = samples[nativeWeapon - 16];
    if (sample == UINT16_MAX) return {};
    const uint32_t frequency = nativeWeapon == 28 ? 25472u :
        nativeWeapon == 29 ? 20182u : 0u;
    return {sample, frequency, nativeWeapon == 31};
}

inline StorylandLcsPs2WeaponSound storylandLcsPs2WeaponReload(int nativeWeapon) {
    // LCS PS2 pedestrian reload dispatch: SLUS_214.23 table 0x3AEEF0.
    switch (nativeWeapon) {
    case 16: case 30: return {267, 0};
    case 17: case 18: return {240, 0};
    case 19: case 20: case 21: case 27: return {2, 30290};
    case 22: case 23: case 24: case 25: case 26:
    case 32: case 35: return {2, 39243};
    case 28: case 29: return {263, 0};
    default: return {};
    }
}
