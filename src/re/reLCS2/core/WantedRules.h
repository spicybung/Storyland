#pragma once

#include "src/re/shared/core/WantedRules.h"

inline constexpr StorylandWantedRules StorylandLcsWantedRules{
    {0, 50, 180, 550, 1200, 2400, 4800},
    {0, 70, 200, 570, 1220, 2420, 4820},
    {0, 115, 365, 875, 1800, 3600, 7200},
    {0, 0, 5, 45, 30, 80, 15, 10, 5, 5, 18, 80, 400, 20, 80, 20, 500, 25, 35, 100},
    {{{0, 0, 0}, {1, 1, 0}, {2, 3, 0}, {2, 4, 12}, {2, 6, 18}, {3, 8, 24}, {3, 10, 30}}}
};
