#pragma once

#include "src/platform/windows/storyland_controller.h"
#include "src/re/reVCS/frontend/PSPMenuSettings.h"
#include "src/storyland/storyland_play_test.h"
#include "src/storyland/storyland_retail_pc_camera.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

inline void storylandConfigureLinuxPspGamepad(StorylandControllerState& controller,
    bool pspControls, bool gameplayEnabled, const StorylandVcsPspMenuSettings& preferences) {
    controller.directionalForMovement = !pspControls;
    controller.suppressAnalogMovement = false;
    if (pspControls && gameplayEnabled)
        preferences.swapDirections(controller.pad);
}

inline StorylandPspCameraInput storylandConfigureLinuxPspCamera(
    StorylandControllerState& controller, bool pspControls, bool driving, bool aircraft,
    const StorylandVcsPspMenuSettings& preferences, StorylandPlayTestCameraInput& camera,
    float seconds) {
    const auto result = pspControls ? storylandPspCameraInput(controller, driving, aircraft,
        preferences.padSetup == 0) : StorylandPspCameraInput{};
    controller.suppressAnalogMovement = pspControls && result.suppressMovement;
    if (pspControls && result.freeAim) camera.freeAim = true;
    const int horizontal = pspControls && result.lookAround ? controller.pad[0] : controller.pad[2];
    const int vertical = pspControls && result.lookAround ? controller.pad[1] : controller.pad[3];
    if (pspControls) {
        camera.yawDelta += -storylandRetailCameraStick(horizontal) * 110.0f * seconds;
        camera.pitchDelta += storylandRetailCameraStick(vertical) * 78.0f * seconds;
    } else {
        camera.yawDelta += -float(horizontal) / 128.0f * 100.0f * seconds;
        camera.pitchDelta += float(vertical) / 128.0f * 70.0f * seconds;
    }
    return result;
}

inline StorylandPspCameraInput storylandLinuxPspNativeCamera(
    const std::array<int16_t, 20>& pad, bool driving, bool aircraft,
    const StorylandVcsPspMenuSettings& preferences) {
    StorylandControllerState controller;
    std::copy(pad.begin(), pad.end(), controller.pad.begin());
    return storylandPspCameraInput(controller, driving, aircraft, preferences.padSetup == 0);
}

inline int storylandStrongerGamepadAxis(int keyboard, int gamepad) {
    return std::abs(gamepad) > std::abs(keyboard) ? gamepad : keyboard;
}

inline void storylandMergeLinuxGamepad(const StorylandControllerState& controller,
    bool driving, StorylandPlayTestInput& input, std::array<int16_t, 20>& nativePad) {
    const int horizontal = storylandStrongerGamepadAxis(nativePad[0], controller.movementAxis(false));
    const int vertical = storylandStrongerGamepadAxis(nativePad[1], controller.movementAxis(true));
    nativePad[0] = int16_t(storylandStrongerGamepadAxis(nativePad[0], controller.pad[0]));
    nativePad[1] = int16_t(storylandStrongerGamepadAxis(nativePad[1], controller.pad[1]));
    nativePad[2] = int16_t(storylandStrongerGamepadAxis(nativePad[2], controller.pad[2]));
    nativePad[3] = int16_t(storylandStrongerGamepadAxis(nativePad[3], controller.pad[3]));
    for (size_t button = 4; button < nativePad.size(); ++button)
        nativePad[button] = std::max(nativePad[button], int16_t(controller.pad[button]));

    if (driving) {
        input.acceleratorPressure=std::max(input.forward?255:0,std::clamp(controller.pad[16],0,255));
        input.brakePressure=std::max(input.backward?255:0,std::clamp(controller.pad[14],0,255));
        input.forward = input.acceleratorPressure>0;
        input.backward = input.brakePressure>0;
        input.handbrake = input.handbrake || controller.down(6);
        const float lean=std::clamp(-float(controller.movementAxis(true))/128.0f,-1.0f,1.0f);
        if(std::fabs(lean)>std::fabs(input.bikeLean))input.bikeLean=lean;
    } else {
        input.forward = vertical < 0;
        input.backward = vertical > 0;
        input.sprinting = input.sprinting || controller.down(16);
    }
    input.left = horizontal < 0;
    input.right = horizontal > 0;
    if (controller.movementAxis(false) != 0 || (!driving && controller.movementAxis(true) != 0)) {
        input.analogMovement = true;
        input.analogHorizontal = std::clamp(float(horizontal) / 128.0f, -1.0f, 1.0f);
        input.analogForward = driving ? float(input.forward) - float(input.backward) :
            std::clamp(-float(vertical) / 128.0f, -1.0f, 1.0f);
    }
}
