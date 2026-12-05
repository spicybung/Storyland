#pragma once

#include "src/re/reLCS2/core/WantedRules.h"
#include "src/re/reVCS/services/WantedRules.h"

inline const StorylandWantedRules& storylandWantedRules(bool vcs) {
    return vcs ? StorylandVcsWantedRules : StorylandLcsWantedRules;
}
