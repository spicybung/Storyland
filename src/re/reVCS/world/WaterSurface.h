#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

struct StorylandVcsPspWaterSurface {
    uint32_t milliseconds=0;
    float wind=0;
    bool active=false;

    void update(uint32_t gameMilliseconds,float weatherWind,float boundaryWaves) {
        milliseconds=gameMilliseconds;
        wind=std::clamp((std::isfinite(weatherWind)?weatherWind:0)+
            (std::isfinite(boundaryWaves)?boundaryWaves:0),0.0f,1.0f);
        active=true;
    }

    float vertex(unsigned x,unsigned y) const {
        if(!active)return 0;
        x%=16;y%=16;
        const float phase=float(milliseconds&0xFFFu)*0.0015339355450123549f;
        const float amplitude=wind*0.9f;
        const float main=amplitude+(amplitude+0.05f)*
            std::sin(phase+(float(x)/17.0f)*6.2829999923706055f);
        const unsigned diagonal=y+17-x;
        const float detail=(wind*0.1f+0.075f)*
            std::cos(phase+float(diagonal)*0.7853749990463257f)*
            (diagonal&1u?-1.0f:1.0f);
        const float envelopeX=x?std::sin(float(x)*3.1415927410125732f/17.0f):0;
        const float envelopeY=y?std::sin(float(y)*3.1415927410125732f/17.0f):0;
        const float swell=(amplitude+0.1f)*std::sin(phase+25.132741928100586f);
        return main+envelopeX*envelopeY*swell+detail;
    }

    std::array<float,3> normal(unsigned x,unsigned y) const {
        x%=16;y%=16;
        const float slopeX=vertex(x+1,y)-vertex(x?x-1:0,y);
        const float slopeY=vertex(x,y+1)-vertex(x,y?y-1:0);
        const float length=std::sqrt(slopeX*slopeX+slopeY*slopeY+16.0f);
        return {-slopeX/length,-slopeY/length,4.0f/length};
    }

    static bool insideMap(float x,float y) {
        return x>=-2400.0f&&x<=1600.0f&&y>=-2000.0f&&y<=2000.0f;
    }

    static std::array<unsigned,2> vertexAt(float x,float y) {
        const float shiftedX=x+2448.0f,shiftedY=y+2048.0f;
        const float localX=shiftedX-std::floor(shiftedX/32.0f)*32.0f;
        const float localY=shiftedY-std::floor(shiftedY/32.0f)*32.0f;
        return {unsigned(std::clamp(int(localX*0.5f),0,15)),
            unsigned(std::clamp(int(localY*0.5f),0,15))};
    }

    float displacement(float x,float y) const {
        if(!active||!std::isfinite(x)||!std::isfinite(y))return 0;
        const auto point=vertexAt(x,y);
        // PSP 0x13FDC..0x13FFC truncates both signed index expressions.
        // All four sampled corners coincide inside each two-unit cell.
        return vertex(point[0],point[1]);
    }

    std::array<float,256> vertices() const {
        std::array<float,256> result{};
        for(unsigned y=0;y<16;++y)
            for(unsigned x=0;x<16;++x)
                result[y*16+x]=vertex(x,y);
        return result;
    }

    float visualDisplacement(float x,float y) const {
        if(!active||!std::isfinite(x)||!std::isfinite(y)||!insideMap(x,y))return 0;
        const float shiftedX=x+2448.0f,shiftedY=y+2048.0f;
        const float column=(shiftedX-std::floor(shiftedX/32.0f)*32.0f)*0.5f;
        const float row=(shiftedY-std::floor(shiftedY/32.0f)*32.0f)*0.5f;
        const unsigned firstColumn=unsigned(std::clamp(int(column),0,15));
        const unsigned firstRow=unsigned(std::clamp(int(row),0,15));
        const float u=column-float(firstColumn),v=row-float(firstRow);
        const float a=vertex(firstColumn,firstRow);
        const float b=vertex(firstColumn+1,firstRow);
        const float c=vertex(firstColumn,firstRow+1);
        const float d=vertex(firstColumn+1,firstRow+1);
        return u+v<=1?a+(b-a)*u+(c-a)*v:
            d+(c-d)*(1-u)+(b-d)*(1-v);
    }
};
