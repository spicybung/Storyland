#pragma once

#include "src/storyland/storyland_vcs_psp_audio.h"

inline StorylandVcsWeaponSound storylandVcsPs2WeaponShot(int nativeWeapon) {
    // VCS PS2 pedestrian weapon dispatch: SLUS_215.90 jump table 0x4A8A90.
    static constexpr uint16_t samples[] = {
        246, 91, 233, 256, 263, 263, 273, 285, 273, 213,
        249, 249, 261, 261, 246, 153, 196, 285, UINT16_MAX, 196
    };
    if (nativeWeapon < 18 || nativeWeapon >= 38) return {};
    const uint32_t sample = samples[nativeWeapon - 18];
    if (sample == UINT16_MAX) return {};
    const uint32_t frequency = nativeWeapon == 30 ? 25472u :
        nativeWeapon == 31 ? 20182u : 0u;
    return {sample, frequency, nativeWeapon == 33};
}

inline StorylandVcsWeaponSound storylandVcsPs2WeaponReload(int nativeWeapon) {
    // VCS PS2 pedestrian reload dispatch: SLUS_215.90 table 0x4A8AE0.
    switch (nativeWeapon) {
    case 18: case 32: return {247, 0};
    case 19: case 20: return {228, 0};
    case 21: case 22: case 23: case 29: return {2, 30290};
    case 24: case 25: case 26: case 27: case 28:
    case 34: case 37: return {2, 39243};
    case 30: case 31: return {243, 0};
    default: return {};
    }
}
