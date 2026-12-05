#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

struct StorylandVcsPspMenuSettings {
    static constexpr int musicVolume = 112;
    static constexpr int sfxVolume = 96;
    int brightness = 288;
    int padSetup = 1;
    bool viewOnFoot = true;
    bool swapAnalogueAndDpad = false;

    int controllerMode() const { return 2 * padSetup + int(swapAnalogueAndDpad); }
    int controllerDiagram() const { return controllerMode() + (viewOnFoot ? 0 : 4); }

    bool vehicleHandbrake(bool rightShoulder, bool accelerate, bool brake) const {
        return padSetup != 0 ? rightShoulder : accelerate && brake;
    }

    std::array<uint8_t,4> screenFade(const std::array<uint8_t,3>& color, uint8_t alpha) const {
        std::array<uint8_t,4> result{color[0], color[1], color[2], alpha};
        if (brightness >= 256) return result;
        const int level = std::clamp(brightness, 50, 256);
        const int divisor = alpha + 256 - level;
        for (std::size_t index = 0; index < 3; ++index)
            result[index] = uint8_t(int(color[index]) * alpha / divisor);
        result[3] = uint8_t(255 - (256 - int(alpha)) * level / 256);
        return result;
    }

    // PSP modes 1 and 3 use the directional buttons for movement. Keep the
    // logical stick/buttons coherent for aim, weapon cycling and radio input.
    void swapDirections(std::array<int,20>& pad) const {
        if (!swapAnalogueAndDpad) return;
        const int stickX = pad[0], stickY = pad[1];
        pad[0] = ((pad[11] != 0) - (pad[10] != 0)) * 127;
        pad[1] = ((pad[9] != 0) - (pad[8] != 0)) * 127;
        pad[8] = stickY < -64 ? 255 : 0;
        pad[9] = stickY > 64 ? 255 : 0;
        pad[10] = stickX < -64 ? 255 : 0;
        pad[11] = stickX > 64 ? 255 : 0;
    }
};
