#pragma once

// Rendering-only editor filters; simulation and selection data are untouched.
struct StorylandEditorVisibility {
    bool worldGeometry = true;
    bool vehicles = true;
    bool effects = true;
    bool collision = false;
    bool paths = false;
    bool boundingSpheres = false;
    bool trafficPaths = false;
    bool roadDetectionPaths = false;
};

inline StorylandEditorVisibility storylandEditorVisibility;
