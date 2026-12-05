#pragma once

struct StorylandDebugTabAction {
    bool hidePanels = false;
    bool showPanels = false;
    bool debugOpen = false;
};

inline StorylandDebugTabAction storylandDebugTabAction(bool playGame, bool panelsHidden, bool debugOpen) {
    if (playGame) return {!panelsHidden, false, !debugOpen};
    if (panelsHidden) return {false, true, true};
    return {false, false, !debugOpen};
}
