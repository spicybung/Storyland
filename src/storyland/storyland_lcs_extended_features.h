#pragma once

struct StorylandLcsExtendedFeatures {
    bool master = false;
    bool radio = false;
    bool crouch = false;
};

inline StorylandLcsExtendedFeatures storylandLcsExtendedFeatures(bool master,
    bool radioPreference, bool crouchPreference, bool crouchAvailable) {
    return {master, master || radioPreference, (master || crouchPreference) && crouchAvailable};
}
