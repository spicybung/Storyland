#pragma once
#include <chrono>
#include <cmath>

class StorylandAeroVehicleVolumeBudget {
public:
    bool update(std::chrono::steady_clock::time_point now) {
        if(previous==std::chrono::steady_clock::time_point{}){previous=now;return false;}
        const double elapsed=std::chrono::duration<double,std::milli>(now-previous).count();
        previous=now;
        if(!std::isfinite(elapsed)||elapsed<=0||elapsed>=500){enabled=false;stable=0;return false;}
        average=average*.85+elapsed*.15;
        if(elapsed>33.0||average>20.5){enabled=false;stable=0;}
        else if(!enabled){
            if(average<17.5){if(++stable>=90){enabled=true;stable=0;}}
            else stable=0;
        }
        return enabled;
    }
private:
    std::chrono::steady_clock::time_point previous{};
    double average=16.67;
    unsigned stable=0;
    bool enabled=false;
};
