#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

struct StorylandAeroWave {
    float height=0.0f;
    float slopeX=0.0f;
    float slopeY=0.0f;
};

inline StorylandAeroWave storylandAeroWave(float x,float y,float seconds,float wind) {
    StorylandAeroWave result;
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(seconds))return result;
    const float strength=std::clamp(wind,0.0f,1.0f);
    const auto add=[&](float frequencyX,float frequencyY,float speed,float phase,float amplitude) {
        const float angle=x*frequencyX+y*frequencyY+seconds*speed+phase;
        result.height+=amplitude*std::sin(angle);
        result.slopeX+=amplitude*frequencyX*std::cos(angle);
        result.slopeY+=amplitude*frequencyY*std::cos(angle);
    };
    add(.095f,.034f,.72f,0.0f,.035f+.080f*strength);
    add(-.041f,.108f,.91f,1.7f,.026f+.048f*strength);
    add(.018f,.011f,.31f,.9f,.070f+.070f*strength);
    add(-.013f,.021f,.24f,2.6f,.055f+.050f*strength);
    return result;
}

// The grid follows the swimmer in whole cells while waves remain in world space.
class StorylandWaterReaction {
public:
    static constexpr int Width=96;
    static constexpr int Height=96;
    static constexpr float CellSize=.50f;
    static constexpr float WorldSize=Width*CellSize;

    StorylandWaterReaction() { clear(); }

    void clear() {
        heights.assign(Width*Height,0.0f);
        velocities.assign(Width*Height,0.0f);
        nextHeights.resize(Width*Height);
        nextVelocities.resize(Width*Height);
        pixels.resize(Width*Height*4);
        originX=originY=accumulator=strokeTime=0.0f;
        lastX=lastY=0.0f;
        started=lastContact=active=false;
        strokeSide=false;
        updatePixels();
    }

    void follow(float x,float y) {
        if(!std::isfinite(x)||!std::isfinite(y))return;
        const float newX=std::floor((x-WorldSize*.5f)/CellSize)*CellSize;
        const float newY=std::floor((y-WorldSize*.5f)/CellSize)*CellSize;
        if(!started){started=true;originX=newX;originY=newY;return;}
        if(!active){originX=newX;originY=newY;return;}
        const float deltaX=(newX-originX)/CellSize,deltaY=(newY-originY)/CellSize;
        if(std::abs(deltaX)>=Width||std::abs(deltaY)>=Height) {
            std::fill(heights.begin(),heights.end(),0.0f);
            std::fill(velocities.begin(),velocities.end(),0.0f);
            active=false;
            updatePixels();
        } else {
            const int shiftX=int(std::round(deltaX)),shiftY=int(std::round(deltaY));
            if(shiftX==0&&shiftY==0)return;
            for(int row=0;row<Height;++row)for(int column=0;column<Width;++column) {
                const int sourceX=column+shiftX,sourceY=row+shiftY;
                const int target=row*Width+column;
                if(sourceX>=0&&sourceX<Width&&sourceY>=0&&sourceY<Height) {
                    const int source=sourceY*Width+sourceX;
                    nextHeights[target]=heights[source];
                    nextVelocities[target]=velocities[source];
                } else {nextHeights[target]=0.0f;nextVelocities[target]=0.0f;}
            }
            heights.swap(nextHeights);velocities.swap(nextVelocities);
        }
        originX=newX;originY=newY;
    }

    void disturb(float x,float y,float intensity) {
        if(!started||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(intensity)||intensity<=0)return;
        const float centerX=(x-originX)/CellSize,centerY=(y-originY)/CellSize;
        if(centerX<-4||centerY<-4||centerX>Width+4||centerY>Height+4)return;
        active=true;
        const int startX=std::max(1,int(std::floor(centerX-4)));
        const int endX=std::min(Width-2,int(std::ceil(centerX+4)));
        const int startY=std::max(1,int(std::floor(centerY-4)));
        const int endY=std::min(Height-2,int(std::ceil(centerY+4)));
        for(int row=startY;row<=endY;++row)for(int column=startX;column<=endX;++column) {
            const float dx=(column-centerX)*CellSize,dy=(row-centerY)*CellSize;
            const float radiusSquared=(dx*dx+dy*dy)/.55f;
            const float impulse=(1.0f-radiusSquared)*std::exp(-radiusSquared)*std::clamp(intensity,0.0f,1.0f);
            velocities[row*Width+column]-=impulse*.22f;
        }
    }

    void advance(float seconds,float playerX,float playerY,bool contact,float motion) {
        if(!std::isfinite(seconds)||seconds<=0||!std::isfinite(playerX)||!std::isfinite(playerY))return;
        const float elapsed=std::min(seconds,.1f);
        follow(playerX,playerY);
        const float dx=playerX-lastX,dy=playerY-lastY;
        const float distance=std::sqrt(dx*dx+dy*dy);
        const float speed=std::isfinite(motion)?std::clamp(motion,0.0f,8.0f):0.0f;
        if(contact&&!lastContact) {
            disturb(playerX,playerY,.95f);
            strokeTime=0.0f;
        } else if(contact&&distance<WorldSize*.25f) {
            // Alternating strokes leave a trailing wake rather than a stationary blob.
            strokeTime+=elapsed;
            const float interval=.42f-.18f*std::min(speed/4.0f,1.0f);
            while(strokeTime>=interval) {
                strokeTime-=interval;
                const float fraction=std::clamp(1.0f-strokeTime/elapsed,0.0f,1.0f);
                const float ux=distance>.001f?dx/distance:0.0f;
                const float uy=distance>.001f?dy/distance:0.0f;
                const float side=strokeSide?.42f:-.42f;
                const float x=lastX+dx*fraction-ux*.35f-uy*side;
                const float y=lastY+dy*fraction-uy*.35f+ux*side;
                disturb(x,y,.16f+.36f*std::min(speed/4.0f,1.0f));
                strokeSide=!strokeSide;
            }
        }
        lastX=playerX;lastY=playerY;lastContact=contact;
        accumulator+=elapsed*60.0f;
        while(accumulator>=1.0f) {if(active)step();accumulator-=1.0f;}
        if(active)updatePixels();
    }

    float sample(float x,float y) const {
        if(!started||!std::isfinite(x)||!std::isfinite(y))return 0.0f;
        const float sx=(x-originX)/CellSize,sy=(y-originY)/CellSize;
        if(sx<1||sy<1||sx>=Width-2||sy>=Height-2)return 0.0f;
        const int ix=int(sx),iy=int(sy);
        const float tx=sx-ix,ty=sy-iy;
        const auto value=[&](int px,int py){return heights[py*Width+px];};
        const float lower=value(ix,iy)*(1-tx)+value(ix+1,iy)*tx;
        const float upper=value(ix,iy+1)*(1-tx)+value(ix+1,iy+1)*tx;
        return std::clamp(lower*(1-ty)+upper*ty,-1.0f,1.0f);
    }

    float west() const {return originX;}
    float south() const {return originY;}
    float extent() const {return WorldSize;}
    bool ready() const {return started;}
    const std::vector<uint8_t>& image() const {return pixels;}

private:
    void step() {
        for(int row=0;row<Height;++row)for(int column=0;column<Width;++column) {
            const int index=row*Width+column;
            if(column==0||row==0||column==Width-1||row==Height-1) {
                nextHeights[index]=nextVelocities[index]=0.0f;continue;
            }
            const float value=heights[index];
            const float laplacian=heights[index-1]+heights[index+1]+heights[index-Width]+heights[index+Width]-4.0f*value;
            // Extra damping at the grid edge prevents reflected square-shaped waves.
            const int edge=std::min(std::min(column,Width-1-column),std::min(row,Height-1-row));
            const float damping=.992f*std::min(1.0f,.72f+edge*.035f);
            const float velocity=(velocities[index]+laplacian*.18f)*damping;
            nextVelocities[index]=velocity;
            nextHeights[index]=std::clamp(value+velocity,-1.0f,1.0f);
        }
        heights.swap(nextHeights);velocities.swap(nextVelocities);
    }

    void updatePixels() {
        for(size_t index=0;index<heights.size();++index) {
            const uint8_t value=uint8_t(std::lround(128.0f+std::clamp(heights[index],-1.0f,1.0f)*127.0f));
            pixels[index*4]=pixels[index*4+1]=pixels[index*4+2]=value;
            pixels[index*4+3]=255;
        }
    }

    std::vector<float> heights,velocities,nextHeights,nextVelocities;
    std::vector<uint8_t> pixels;
    float originX=0.0f,originY=0.0f,accumulator=0.0f,strokeTime=0.0f,lastX=0.0f,lastY=0.0f;
    bool started=false,lastContact=false,strokeSide=false,active=false;
};
