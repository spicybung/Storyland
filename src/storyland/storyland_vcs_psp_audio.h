#pragma once

#include <cstddef>
#include <cstdint>

inline uint32_t storylandVcsPspSharedBankZeroSlot(size_t ps2Slot) {
    // Original VCS banks: matching ADPCM payloads, including duplicate recordings.
    // Gate start (PS2 163 -> PSP 201) is verified in PSP script event 68 at 0xD557C.
    // Shared event tables carry PS2 indices; vehicle metadata carries native indices.
    static constexpr int16_t slots[] = {
        0, 1, 2, 3, 4, 5, 9, 11, 12, 13, 14, 15,
        16, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,
        29, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41,
        42, 43, 44, 45, 46, 49, 50, 51, 52, 53, 54, 55,
        56, 57, 58, 60, 61, 62, 63, 64, 65, 66, 67, 68,
        69, 70, 71, 72, 73, 74, 78, 79, 80, 81, 82, 83,
        84, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96,
        97, 98, 99, 100, 104, 105, 106, 110, 111, 112, 113, 114,
        115, 116, 117, 119, 120, 121, 122, 125, 126, 127, 128, 129,
        130, 131, 132, 134, 136, 140, 141, 142, 143, 144, 145, 146,
        149, 150, 151, 152, 155, 156, 157, 159, 160, 163, 164, 165,
        166, 167, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181,
        182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193,
        194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205,
        206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 218,
        219, 220, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231,
        232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243,
        244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
        256, 257, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268,
        269, 280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290,
        292, 293, 294, 295, 296, 297, 298, 299, 300, 301, 302, 303,
        304, 305, 306, 307, 308, 310, 311, 312, 313, 314, 315, 317,
        318, 319, 320, 321, 322, 323, 324, 325, 326, 327, 328, 329,
        331, 332, 333, 334, 335, 336, 337, 338, 339, 340, 341, 342,
        343, 344, 345, 348
    };
    return ps2Slot < sizeof(slots) / sizeof(slots[0]) && slots[ps2Slot] >= 0 ?
        uint32_t(slots[ps2Slot]) : UINT32_MAX;
}

inline bool storylandVcsPspEngineSamples(uint8_t bank, uint32_t& idle, uint32_t& rev) {
    // Original PSP live-vehicle audio table at 0x376C98, indexed by audioBank - 4.
    static constexpr uint16_t pairs[][2] = {
        {67, 94}, {69, 96}, {70, 97}, {64, 91}, {73, 100}, {63, 89},
        {60, 86}, {68, 95}, {59, 85}, {66, 93}, {65, 92}, {61, 87},
        {61, 87}, {61, 87}, {61, 87}, {61, 87}, {78, 105}, {251, 252},
        {62, 88}, {71, 98}, {75, 90}, {72, 99}, {76, 103}, {77, 104}
    };
    if (bank < 4 || bank >= 4 + sizeof(pairs) / sizeof(pairs[0])) return false;
    idle = pairs[bank - 4][0];
    rev = pairs[bank - 4][1];
    return true;
}

inline size_t storylandVcsPspBankSampleCount(unsigned bank) {
    static constexpr uint16_t counts[] = {
        349, 1, 5526, 8, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
        3, 3, 2, 1, 4, 4, 4, 4, 3, 4, 1, 1, 1, 1, 4, 1, 1, 1,
        1, 5, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 1,
        4, 1, 1, 1, 1, 5, 5, 5, 5, 4, 4, 1752
    };
    if (bank < sizeof(counts) / sizeof(counts[0])) return counts[bank];
    return 0;
}

struct StorylandVcsWeaponSound {
    uint32_t sample = UINT32_MAX;
    uint32_t frequency = 0;
    bool looping = false;
};

using StorylandVcsPspWeaponSound = StorylandVcsWeaponSound;

inline StorylandVcsPspWeaponSound storylandVcsPspWeaponShot(int nativeWeapon) {
    // PSP weapon18..37 dispatch: 0x377320 and 0x377910.
    static constexpr uint16_t samples[] = {
        298, 110, 284, 308, 317, 308, 327, 340, 327, 253,
        301, 301, 314, 314, 298, 191, 236, 340, UINT16_MAX, 236
    };
    if (nativeWeapon < 18 || nativeWeapon >= 38) return {};
    const uint32_t sample = samples[nativeWeapon - 18];
    if (sample == UINT16_MAX) return {};
    // The two rifles share one recording with different native base rates.
    const uint32_t frequency = nativeWeapon == 30 ? 25472u :
        nativeWeapon == 31 ? 20182u : 0u;
    return {sample, frequency, nativeWeapon == 33};
}

inline StorylandVcsPspWeaponSound storylandVcsPspWeaponReload(int nativeWeapon) {
    // PSP 0x377960 dispatch; the AK47 recording is deliberately reused at
    // 39243Hz or 30290Hz. Header-name families cannot express this selection.
    switch (nativeWeapon) {
    case 18: case 32: return {299, 0};
    case 19: case 20: return {269, 0};
    case 21: case 22: case 23: case 29: return {2, 30290};
    case 24: case 25: case 26: case 27: case 28:
    case 34: case 37: return {2, 39243};
    case 30: case 31: return {295, 0};
    default: return {};
    }
}
