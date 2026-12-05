#pragma once

#include <chrono>
#include <cmath>

// Frame-time hysteresis accounts for a deliberately selected 30 FPS cap.
// This controls background work only; completed AO remains visible while paused.
class StorylandGeometryAoBudget {
public:
    bool update(double elapsedMilliseconds,unsigned targetFps) {
        const bool capped30=targetFps==30;
        if(!initialized || capped30!=lastCapped30) {
            average=capped30?33.333333:16.666667;
            allowed=true;initialized=true;lastCapped30=capped30;
        }
        if(std::isfinite(elapsedMilliseconds)&&elapsedMilliseconds>0&&elapsedMilliseconds<500)
            average=average*.90+elapsedMilliseconds*.10;
        const double pauseThreshold=capped30?37.0:35.0;
        const double resumeThreshold=capped30?34.8:31.0;
        if(allowed&&average>pauseThreshold)allowed=false;
        else if(!allowed&&average<resumeThreshold)allowed=true;
        return allowed;
    }
    bool update(std::chrono::steady_clock::time_point now,unsigned targetFps) {
        double elapsed=0;
        if(previous!=std::chrono::steady_clock::time_point{})
            elapsed=std::chrono::duration<double,std::milli>(now-previous).count();
        previous=now;
        return update(elapsed,targetFps);
    }
private:
    std::chrono::steady_clock::time_point previous{};
    double average=16.666667;
    bool allowed=true;
    bool initialized=false;
    bool lastCapped30=false;
};
