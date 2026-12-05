#pragma once

#include <chrono>
#include <cmath>

class StorylandAeroShadowBudget {
public:
    unsigned update(std::chrono::steady_clock::time_point now) {
        if(previous!=std::chrono::steady_clock::time_point{}) {
            const double elapsed=std::chrono::duration<double,std::milli>(now-previous).count();
            if(std::isfinite(elapsed)&&elapsed>0.0&&elapsed<500.0)
                frameMilliseconds=frameMilliseconds*.85+elapsed*.15;
        }
        previous=now;
        return frameMilliseconds>34.0?1u:frameMilliseconds>21.0?2u:4u;
    }
private:
    std::chrono::steady_clock::time_point previous{};
    double frameMilliseconds=16.0;
};
