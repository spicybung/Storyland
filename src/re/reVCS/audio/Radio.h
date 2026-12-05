#pragma once

#include <cstdint>
#include <limits>

namespace StorylandVcsRadio {

constexpr uint32_t PspSampleRate = 44100;

// PS2 0x2FAE30 converts script units to ADPCM bytes; PSP 0x2E375C passes sample frames.
inline uint32_t scriptPosition(int32_t position, bool psp) {
    if (psp || position == -1) return uint32_t(position);
    return uint32_t((int64_t(position) * 256) / 308);
}

inline uint64_t millisecondsToNative(uint64_t milliseconds, bool psp,
    uint32_t sampleRate = PspSampleRate) {
    return psp ? milliseconds * sampleRate / 1000u : milliseconds * 256u / 7u;
}

inline uint64_t nativeToMilliseconds(uint64_t position, bool psp,
    uint32_t sampleRate = PspSampleRate) {
    return psp ? position * 1000u / (sampleRate ? sampleRate : PspSampleRate) : position * 7u / 256u;
}

inline uint32_t resumePosition(unsigned channel, uint32_t savedPosition,
    uint32_t elapsedTicks, bool psp, uint32_t length = 0) {
    // PS2 0x18B6A8 / PSP 0x8581C. Counters advance once per native service frame.
    uint32_t position = savedPosition + elapsedTicks * (psp ? 2000u : 1500u) +
        (psp ? 20000u : 100u);
    if (channel >= 21 && channel <= 28) position = savedPosition;
    else if (channel >= 9) position = 0;
    if (!psp && length && position > length && channel != 23) position %= length;
    return position;
}

inline bool restartStoppedStream(int channel, bool stopped, bool suspended,
    bool loading, bool alreadyRetried) {
    // Native PS2 0x18AD90 / PSP 0x8861C restart channels below 31 at zero.
    // Host retries are bounded so an unreadable file cannot reload every frame.
    return channel >= 0 && channel < 31 && stopped && !suspended && !loading && !alreadyRetried;
}

template<class Draw>
inline int vehicleStation(int32_t model, int preferred, Draw draw) {
    // PS2 0x3F3790 / PSP 0x2FE1F0; preferred is the signed model-info byte at +0x29D.
    int station = int((draw() & 0xFFFFu) % 9u);
    switch (model) {
    case -1000: case -984: case -972: case -971: case -957: case -943: case 174:
        station = 9;
        break;
    case 231: case 232: case 275:
        station = 4;
        break;
    default:
        station = int((draw() & 0xFFFFu) % 9u);
        break;
    }
    return preferred >= 0 ? preferred : station;
}

inline int32_t scriptPositionFromMilliseconds(uint64_t milliseconds, bool psp,
    uint32_t sampleRate = PspSampleRate) {
    const uint64_t maximum = uint64_t(std::numeric_limits<int32_t>::max());
    if (!sampleRate) sampleRate = PspSampleRate;
    if (psp) {
        if (milliseconds > maximum * 1000u / sampleRate) return int32_t(maximum);
        return int32_t(millisecondsToNative(milliseconds, true, sampleRate));
    }
    if (milliseconds > maximum * 7u / 308u) return int32_t(maximum);
    return int32_t(millisecondsToNative(milliseconds, false) * 308u / 256u);
}

}
