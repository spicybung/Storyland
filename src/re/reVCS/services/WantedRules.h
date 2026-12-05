#pragma once

#include "src/re/shared/core/WantedRules.h"

inline constexpr StorylandWantedRules StorylandVcsWantedRules{
    {0, 40, 180, 550, 1200, 2400, 4800},
    {0, 60, 200, 570, 1220, 2420, 4820},
    {0, 110, 365, 875, 1800, 3600, 7200},
    {0, 0, 5, 45, 30, 80, 15, 10, 5, 10, 18, 80, 400, 20, 80, 20, 500, 25, 35, 100},
    {{{0, 0, 0}, {1, 2, 0}, {2, 3, 0}, {3, 4, 12}, {3, 6, 18}, {4, 8, 24}, {4, 10, 30}}}
};
