#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

struct StorylandAeroWorldMotion {
    bool enabled = false;
    std::array<float, 3> camera{};
    float time = 0.0f;
    float windX = 0.0f;
    float windY = 0.0f;
    float windStrength = 0.0f;
    bool heatEnabled = true;
};

inline float storylandAeroWorldMotionFade(float first, float last, float value) {
    const float amount = std::clamp((value - first) / (last - first), 0.0f, 1.0f);
    return amount * amount * (3.0f - 2.0f * amount);
}

inline float storylandAeroWorldSmoothWave(float phase) {
    const float cycles=phase*.15915494309189535f+.25f;
    const float fraction=cycles-std::floor(cycles);
    const float triangle=1.0f-4.0f*std::abs(fraction-.5f);
    return triangle*(1.5f-.5f*triangle*triangle);
}

// Convert a world-space displacement back into the mesh's local coordinates.
inline bool storylandAeroWorldMotionInverse(const float* matrix, std::array<float, 9>& inverse) {
    if (!matrix) {
        inverse = {1,0,0, 0,1,0, 0,0,1};
        return true;
    }
    const float a=matrix[0], b=matrix[4], c=matrix[8];
    const float d=matrix[1], e=matrix[5], f=matrix[9];
    const float g=matrix[2], h=matrix[6], i=matrix[10];
    const float determinant=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    if (!std::isfinite(determinant) || std::abs(determinant)<1.0e-8f) return false;
    const float scale=1.0f/determinant;
    inverse={(e*i-f*h)*scale,(c*h-b*i)*scale,(b*f-c*e)*scale,
             (f*g-d*i)*scale,(a*i-c*g)*scale,(c*d-a*f)*scale,
             (d*h-e*g)*scale,(b*g-a*h)*scale,(a*e-b*d)*scale};
    return true;
}

struct StorylandAeroWorldMotionPlan {
    bool enabled = false;
    bool vegetation = false;
    float time = 0.0f;
    float windX = 1.0f;
    float windY = 0.0f;
    float minX = 0.0f;
    float minY = 0.0f;
    float inverseWidth = 0.0f;
    float inverseDepth = 0.0f;
    float minHeight = 0.0f;
    float inverseHeight = 0.0f;
    float heatAmount = 0.0f;
    std::array<float,3> heatWave{};
    std::array<float,3> heatCrossWave{};
    std::array<std::array<float,3>,8> vegetationCorners{};
    std::array<float,3> camera{};
    std::array<float,9> inverse{};
    std::array<float,16> placement{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
};

inline StorylandAeroWorldMotionPlan storylandPlanAeroWorldMotion(const StorylandAeroWorldMotion& settings,
    const std::array<float,6>& bounds, bool vegetation, const float* matrix, size_t seed = 0) {
    StorylandAeroWorldMotionPlan plan;
    if (!settings.enabled || !std::isfinite(settings.time)) return plan;
    for (float value : settings.camera) if (!std::isfinite(value)) return plan;
    for (float value : bounds) if (!std::isfinite(value)) return plan;
    if (matrix) {
        for (unsigned index=0;index<16;++index) {
            if (!std::isfinite(matrix[index])) return plan;
            plan.placement[index]=matrix[index];
        }
    }
    if (!storylandAeroWorldMotionInverse(matrix,plan.inverse)) return plan;
    const auto& m=plan.placement;
    const float cx=(bounds[0]+bounds[3])*.5f, cy=(bounds[1]+bounds[4])*.5f, cz=(bounds[2]+bounds[5])*.5f;
    const float x=m[0]*cx+m[4]*cy+m[8]*cz+m[12]-settings.camera[0];
    const float y=m[1]*cx+m[5]*cy+m[9]*cz+m[13]-settings.camera[1];
    const float z=m[2]*cx+m[6]*cy+m[10]*cz+m[14]-settings.camera[2];
    const float sx=std::hypot(m[0],m[1],m[2]);
    const float sy=std::hypot(m[4],m[5],m[6]);
    const float sz=std::hypot(m[8],m[9],m[10]);
    const float radius=.5f*std::hypot((bounds[3]-bounds[0])*sx,(bounds[4]-bounds[1])*sy,(bounds[5]-bounds[2])*sz);
    const float distance=std::hypot(x,y,z);
    const float width=bounds[3]-bounds[0],depth=bounds[4]-bounds[1],height=bounds[5]-bounds[2];
    const float wind=std::isfinite(settings.windStrength)?std::clamp(settings.windStrength,0.0f,1.0f):0.0f;
    const float windAmount=storylandAeroWorldMotionFade(.05f,.30f,wind);
    plan.vegetation=vegetation && windAmount>0.0f && width>.00001f && depth>.00001f &&
        height>.02f && distance-radius<650.0f;
    if (!plan.vegetation && (!settings.heatEnabled || distance+radius<=120.0f)) return plan;
    plan.heatAmount=settings.heatEnabled?storylandAeroWorldMotionFade(120.0f,400.0f,distance):0.0f;
    if (!plan.vegetation && plan.heatAmount<=0.0f) return plan;
    plan.enabled=true;
    plan.time=settings.time;
    plan.camera=settings.camera;
    plan.minX=bounds[0];
    plan.minY=bounds[1];
    plan.inverseWidth=width>.00001f?1.0f/width:0.0f;
    plan.inverseDepth=depth>.00001f?1.0f/depth:0.0f;
    plan.minHeight=bounds[2];
    plan.inverseHeight=height>.02f?1.0f/height:0.0f;
    const float worldX=x+settings.camera[0],worldY=y+settings.camera[1],worldZ=z+settings.camera[2];
    const float heatPhase=worldZ*.18f+(worldX+worldY)*.008f-settings.time*1.8f;
    const float heatDelta=height*.5f*(m[10]*.18f+(m[8]+m[9])*.008f);
    for (unsigned sample=0;sample<3;++sample) {
        const float offset=float(sample)-1.0f;
        if (plan.heatAmount>0.0f) {
            plan.heatWave[sample]=storylandAeroWorldSmoothWave(heatPhase+offset*heatDelta);
            plan.heatCrossWave[sample]=storylandAeroWorldSmoothWave(heatPhase+offset*heatDelta+1.570796327f);
        }
    }
    const float direction=std::hypot(settings.windX,settings.windY);
    if (std::isfinite(direction) && direction>1.0e-5f) {
        plan.windX=settings.windX/direction;
        plan.windY=settings.windY/direction;
    }
    if (plan.vegetation) {
        const float maximumScale=std::max({sx,sy,sz});
        const float span=maximumScale*std::max({width,depth,height});
        const float magnitude=.65f*windAmount*std::min(1.0f,8.0f/span)*
            std::min({width,depth,height,5.0f})*.18f;
        const float phase=float(seed%1009)*.081f;
        for (unsigned corner=0;corner<8;++corner) {
            const float cornerIndex=float(corner);
            const float t=settings.time*2.1f+phase+cornerIndex*1.71f;
            const float localX=magnitude*(std::sin(t)+.34f*std::sin(t*1.97f+cornerIndex));
            const float localY=magnitude*(std::cos(t*.83f)+.27f*std::sin(t*2.24f));
            const float localZ=corner>=4?magnitude*(std::sin(t*1.31f)+.25f*std::cos(t*2.49f)):0.0f;
            const float worldX=m[0]*localX+m[4]*localY+m[8]*localZ;
            const float worldY=m[1]*localX+m[5]*localY+m[9]*localZ;
            plan.vegetationCorners[corner]={plan.windX*worldX-plan.windY*worldY,
                plan.windY*worldX+plan.windX*worldY,m[2]*localX+m[6]*localY+m[10]*localZ};
        }
    }
    return plan;
}

inline float storylandAeroWorldMotionInterpolate(const std::array<float,3>& samples,float position) {
    const float linear=samples[0]+(samples[2]-samples[0])*position;
    return linear+4.0f*position*(1.0f-position)*(samples[1]-.5f*(samples[0]+samples[2]));
}

template<class Point>
Point storylandAeroWorldMotionVertex(const StorylandAeroWorldMotionPlan& plan, Point point) {
    if (!plan.enabled) return point;
    const float height=plan.inverseHeight>0.0f?
        std::clamp((point.z-plan.minHeight)*plan.inverseHeight,0.0f,1.0f):.5f;
    const float wave=storylandAeroWorldMotionInterpolate(plan.heatWave,height);
    const float crossWave=storylandAeroWorldMotionInterpolate(plan.heatCrossWave,height);
    float dx=plan.heatAmount*.19f*wave;
    float dy=plan.heatAmount*.11f*crossWave;
    float dz=plan.heatAmount*.10f*(wave*.56f+crossWave*.83f);
    if (plan.vegetation) {
        const float u=std::clamp((point.x-plan.minX)*plan.inverseWidth,0.0f,1.0f);
        const float v=std::clamp((point.y-plan.minY)*plan.inverseDepth,0.0f,1.0f);
        const auto interpolate=[&](size_t axis) {
            const auto& c=plan.vegetationCorners;
            const float low0=c[0][axis]+u*(c[1][axis]-c[0][axis]);
            const float low1=c[2][axis]+u*(c[3][axis]-c[2][axis]);
            const float high0=c[4][axis]+u*(c[5][axis]-c[4][axis]);
            const float high1=c[6][axis]+u*(c[7][axis]-c[6][axis]);
            const float low=low0+v*(low1-low0);
            const float high=high0+v*(high1-high0);
            return (low+height*(high-low))*height;
        };
        dx+=interpolate(0);
        dy+=interpolate(1);
        dz+=interpolate(2);
    }
    const auto& inverse=plan.inverse;
    point.x+=inverse[0]*dx+inverse[1]*dy+inverse[2]*dz;
    point.y+=inverse[3]*dx+inverse[4]*dy+inverse[5]*dz;
    point.z+=inverse[6]*dx+inverse[7]*dy+inverse[8]*dz;
    return point;
}
