#pragma once

#include "src/storyland/storyland_native_speech.h"

inline bool storylandLcsCarjackSpeechEvent(uint16_t event) {
    return event == 0x79 || event == 0x7B;
}

// SLUS_214.23 GetPedCommentSfx 0x1A88D8, model dispatch 0x3AEF70.
// Absolute native sample IDs; unnamed special-character models are not substituted.
inline constexpr StorylandSpeechRange StorylandLcsCarjackSpeechRanges[] = {
    {0, 0x79, 0, 4622, 39},
    {0, 0x7B, 0, 4599, 23},
    {7, 0x7B, 0, 2539, 2},
    {9, 0x7B, 0, 2583, 3},
    {10, 0x7B, 0, 3145, 3},
    {11, 0x7B, 0, 916, 3},
    {12, 0x7B, 0, 938, 3},
    {13, 0x7B, 0, 2560, 3},
    {14, 0x7B, 0, 2583, 3},
    {15, 0x7B, 0, 1386, 3},
    {16, 0x7B, 0, 1386, 3},
    {18, 0x7B, 0, 1440, 3},
    {19, 0x7B, 0, 1460, 3},
    {20, 0x7B, 0, 1342, 3},
    {21, 0x7B, 0, 1364, 3},
    {22, 0x7B, 0, 3213, 4},
    {23, 0x7B, 0, 3190, 3},
    {24, 0x7B, 0, 3237, 3},
    {25, 0x7B, 0, 3259, 3},
    {26, 0x7B, 0, 3281, 3},
    {27, 0x7B, 0, 3303, 2},
    {28, 0x7B, 0, 962, 3},
    {29, 0x7B, 0, 987, 3},
    {30, 0x7B, 0, 1009, 3},
    {31, 0x7B, 0, 1031, 3},
    {32, 0x7B, 0, 2322, 3},
    {33, 0x7B, 0, 2343, 3},
    {34, 0x7B, 0, 2364, 2},
    {35, 0x7B, 0, 2385, 3},
    {36, 0x7B, 0, 1053, 3},
    {37, 0x7B, 0, 1053, 3},
    {38, 0x7B, 0, 3796, 3},
    {39, 0x7B, 0, 3806, 2},
    {40, 0x7B, 0, 5483, 3},
    {41, 0x7B, 0, 5508, 3},
    {42, 0x7B, 0, 458, 3},
    {43, 0x7B, 0, 480, 3},
    {44, 0x7B, 0, 504, 3},
    {45, 0x7B, 0, 525, 3},
    {46, 0x7B, 0, 548, 3},
    {47, 0x7B, 0, 569, 3},
    {48, 0x7B, 0, 2914, 3},
    {49, 0x7B, 0, 2936, 3},
    {50, 0x7B, 0, 4164, 3},
    {51, 0x7B, 0, 4185, 3},
    {52, 0x7B, 0, 1275, 3},
    {53, 0x7B, 0, 1297, 3},
    {54, 0x7B, 0, 1319, 3},
    {55, 0x7B, 0, 2075, 3},
    {56, 0x7B, 0, 2096, 3},
    {57, 0x7B, 0, 738, 3},
    {58, 0x7B, 0, 763, 2},
    {59, 0x7B, 0, 4042, 3},
    {60, 0x7B, 0, 4063, 3},
    {61, 0x7B, 0, 4084, 3},
    {62, 0x7B, 0, 4120, 3},
    {63, 0x7B, 0, 4144, 3},
    {64, 0x7B, 0, 689, 3},
    {65, 0x7B, 0, 711, 3},
    {66, 0x7B, 0, 644, 3},
    {67, 0x7B, 0, 667, 3},
    {79, 0x79, 0, 1567, 2},
    {79, 0x7B, 0, 1565, 2},
    {80, 0x79, 0, 1591, 2},
    {80, 0x7B, 0, 1589, 2},
    {81, 0x7B, 0, 1617, 2},
    {82, 0x79, 0, 1640, 2},
    {82, 0x7B, 0, 1638, 2},
    {83, 0x79, 0, 1665, 2},
    {83, 0x7B, 0, 1663, 2},
    {84, 0x79, 0, 1689, 2},
    {84, 0x7B, 0, 1687, 2},
    {85, 0x79, 0, 1713, 1},
    {85, 0x7B, 0, 1711, 2},
    {86, 0x79, 0, 1735, 2},
    {86, 0x7B, 0, 1733, 2},
    {87, 0x79, 0, 1760, 2},
    {87, 0x7B, 0, 1758, 2},
    {88, 0x79, 0, 1785, 2},
    {88, 0x7B, 0, 1783, 2},
    {89, 0x79, 0, 1809, 2},
    {89, 0x7B, 0, 1807, 2},
    {90, 0x79, 0, 1834, 2},
    {90, 0x7B, 0, 1832, 2},
    {91, 0x79, 0, 1858, 2},
    {91, 0x7B, 0, 1856, 2},
    {92, 0x79, 0, 1883, 2},
    {92, 0x7B, 0, 1881, 2},
    {93, 0x79, 0, 1906, 2},
    {93, 0x7B, 0, 1908, 2},
    {94, 0x79, 0, 1931, 2},
    {94, 0x7B, 0, 1929, 2},
    {95, 0x79, 0, 1955, 2},
    {95, 0x7B, 0, 1953, 2},
    {96, 0x79, 0, 1980, 2},
    {96, 0x7B, 0, 1978, 2},
};

inline const StorylandSpeechRange* storylandLcsCarjackSpeechRange(uint16_t model, uint16_t event) {
    if (!storylandLcsCarjackSpeechEvent(event)) return nullptr;
    const auto key = std::make_tuple(model, event);
    const auto first = std::begin(StorylandLcsCarjackSpeechRanges);
    const auto last = std::end(StorylandLcsCarjackSpeechRanges);
    const auto found = std::lower_bound(first, last, key, [](const auto& row, const auto& value) {
        return std::tie(row.model, row.event) < value;
    });
    return found != last && std::tie(found->model, found->event) == key ? found : nullptr;
}
