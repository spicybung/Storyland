#pragma once

#include <algorithm>
#include <array>
#include <cmath>

struct StorylandIvGrade {
    std::array<float,3> tint{{1,1,1}};
    float desaturation=0, contrast=1, gamma=1;
};

// The 11 time samples use ColourCorrectRGB, Desaturation, Contrast and
// Gamma columns from the supplied IV-style timecyc. This is an approximate
// adaptation to Storyland lighting, not the original game shader.
inline StorylandIvGrade storylandIvGrade(float hour,float rain) {
    static constexpr std::array<float,11> times{{0,5,6,7,9,12,18,19,20,21,22}};
    struct Sample { float r,g,b,desaturation,contrast,gamma; };
    static constexpr std::array<Sample,11> sunny{{
        {128.0f,128.0f,128.0f,0.650000f,10.000000f,0.730000f},
        {128.0f,128.0f,128.0f,0.650000f,1.000000f,0.770000f},
        {101.0f,130.0f,109.0f,0.430000f,1.000000f,0.750000f},
        {122.0f,110.0f,94.0f,0.660000f,1.000000f,0.710000f},
        {109.0f,120.0f,122.0f,0.710000f,1.000000f,0.800000f},
        {109.0f,120.0f,122.0f,0.760000f,1.000000f,0.800000f},
        {125.0f,110.0f,90.0f,0.660000f,1.000000f,0.780000f},
        {122.0f,110.0f,94.0f,0.660000f,1.000000f,0.710000f},
        {122.0f,110.0f,94.0f,0.660000f,1.000000f,0.710000f},
        {133.0f,96.0f,66.0f,0.370000f,1.000000f,0.740000f},
        {128.0f,128.0f,128.0f,0.650000f,1.000000f,0.770000f},
    }};
    static constexpr std::array<Sample,11> rainy{{
        {99.0f,112.0f,120.0f,0.840000f,1.000000f,1.140000f},
        {99.0f,112.0f,120.0f,0.870000f,1.000000f,0.920000f},
        {89.0f,88.0f,60.0f,0.450000f,1.000000f,1.060000f},
        {104.0f,117.0f,130.0f,0.410000f,1.000000f,0.880000f},
        {136.0f,138.0f,118.0f,0.320000f,1.000000f,0.770000f},
        {133.0f,143.0f,142.0f,0.480000f,1.000000f,0.850000f},
        {133.0f,143.0f,142.0f,0.320000f,1.000000f,0.770000f},
        {104.0f,120.0f,99.0f,0.730000f,1.000000f,0.920000f},
        {102.0f,97.0f,80.0f,0.630000f,1.000000f,0.720000f},
        {91.0f,125.0f,116.0f,0.650000f,1.000000f,0.780000f},
        {91.0f,125.0f,116.0f,0.650000f,1.000000f,0.780000f},
    }};
    if(!std::isfinite(hour))hour=12;
    if(!std::isfinite(rain))rain=0;
    hour=std::fmod(hour,24.0f);
    if(hour<0)hour+=24.0f;
    rain=std::clamp(rain,0.0f,1.0f);
    std::size_t first=times.size()-1,second=0;
    float start=times.back(),end=24.0f;
    for(std::size_t i=0;i+1<times.size();++i)if(hour>=times[i]&&hour<times[i+1]) {
        first=i;second=i+1;start=times[i];end=times[i+1];break;
    }
    if(hour<times.front())hour+=24.0f;
    const float fraction=std::clamp((hour-start)/(end-start),0.0f,1.0f);
    const auto blend=[](float a,float b,float t){return a+(b-a)*t;};
    const auto field=[&](float Sample::*member){
        const float dry=blend(sunny[first].*member,sunny[second].*member,fraction);
        const float wet=blend(rainy[first].*member,rainy[second].*member,fraction);
        return blend(dry,wet,rain);
    };
    StorylandIvGrade grade;
    grade.tint={{std::clamp(field(&Sample::r)/128.0f,.65f,1.35f),
        std::clamp(field(&Sample::g)/128.0f,.65f,1.35f),
        std::clamp(field(&Sample::b)/128.0f,.65f,1.35f)}};
    grade.desaturation=std::clamp(field(&Sample::desaturation),0.0f,1.0f);
    grade.contrast=std::clamp(field(&Sample::contrast),.75f,1.25f);
    grade.gamma=std::clamp(field(&Sample::gamma),.65f,1.35f);
    return grade;
}

