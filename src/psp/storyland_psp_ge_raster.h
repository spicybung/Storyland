#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_ge_texture.h"
#include "storyland_psp_ge_fragment.h"
#include "storyland_psp_ge_dither.h"
#include "storyland_psp_ge_vertex.h"
#include "storyland_psp_ge_fog.h"
#include "storyland_psp_ge_mipmap.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct StorylandPspGeRasterState {
    std::uint32_t framebuffer=0,stride=0,format=0;
    std::uint32_t left=0,top=0,right=0,bottom=0,regionX=0,regionY=0;
    bool smooth=false,textured=false,blended=false,clear=false,ditherEnabled=false,perspective=false;
    bool cullFace=false,frontClockwise=true,clearDepth=false;
    std::uint32_t clearMask=0,textureFunction=0,textureEnvironment=0,blendMode=0;
    std::uint32_t blendFixedSource=0,blendFixedDestination=0;
    std::uint32_t pixelWriteMask=0;
    bool colorTest=false;
    std::uint32_t colorFunction=0,colorReference=0,colorTestMask=0;
    bool fog=false;
    std::uint32_t fogColor=0;
    std::uint16_t minimumDepth=0,maximumDepth=0xffffu;
    StorylandPspGeTexture texture;
    StorylandPspGeMipTexture mipTexture;
    bool mipmapped=false;
    StorylandPspGeDither dither;
    StorylandPspGeFragmentState fragment;
    std::uint32_t depthBuffer=0,depthStride=0;
};

// Software GE raster path. Floating-point edge/interpolation rules are an
// approximation; tests involving unsupported depth/stencil/logic state must
// be rejected by the caller before invoking this function.
inline bool storylandPspGeRasterize(const StorylandPspGeRasterState& state,
    const std::vector<StorylandPspGeVertex>& vertices,unsigned primitive,
    StorylandPspBus& bus,std::string& error) {
    if(primitive>6 || state.stride>1024 || state.format>3 ||
       state.left>state.right || state.top>state.bottom || state.right>1023 || state.bottom>1023) {
        error="Invalid PSP GE raster state.";return false;
    }
    const auto physical=state.framebuffer&0x1fffffffu;
    if(physical<StorylandPspBus::VramBase || physical>=StorylandPspBus::VramBase+StorylandPspBus::VramSize) {
        error="PSP GE framebuffer is outside graphics memory.";return false;
    }
    if(state.ditherEnabled && (state.clear || state.format==3 || state.regionX || state.regionY)) {
        error="PSP GE dither for clear, RGBA8888 or nonzero region origin is not implemented.";return false;
    }
    std::uint32_t blendProbe=0;
    if(state.blended && !state.clear && !storylandPspGeBlendColor(state.blendMode,
        state.blendFixedSource,state.blendFixedDestination,0,0,state.format,blendProbe)) {
        error="Unsupported PSP GE blend equation or doubled-alpha factor.";return false;
    }
    const auto expand5=[](std::uint32_t x){return (x<<3)|(x>>2);};
    const auto expand6=[](std::uint32_t x){return (x<<2)|(x>>4);};
    const auto expand4=[](std::uint32_t x){return (x<<4)|x;};
    const auto decode=[&](std::uint32_t pixel) {
        if(state.format==3)return pixel;
        std::uint32_t r=0,g=0,b=0,a=255;
        if(state.format==0){r=expand5(pixel&31);g=expand6((pixel>>5)&63);b=expand5((pixel>>11)&31);}
        else if(state.format==1){r=expand5(pixel&31);g=expand5((pixel>>5)&31);b=expand5((pixel>>10)&31);a=(pixel&0x8000)?255:0;}
        else {r=expand4(pixel&15);g=expand4((pixel>>4)&15);b=expand4((pixel>>8)&15);a=expand4((pixel>>12)&15);}
        return r|(g<<8)|(b<<16)|(a<<24);
    };
    const auto encode=[&](std::uint32_t rgba) {
        if(state.format==3)return rgba;
        const auto r=rgba&255u,g=(rgba>>8)&255u,b=(rgba>>16)&255u,a=rgba>>24;
        if(state.format==0)return (r>>3)|((g>>2)<<5)|((b>>3)<<11);
        if(state.format==1)return (r>>3)|((g>>3)<<5)|((b>>3)<<10)|((a>>7)<<15);
        return (r>>4)|((g>>4)<<4)|((b>>4)<<8)|((a>>4)<<12);
    };
    std::unordered_map<std::uint32_t,std::uint32_t> writes;
    std::unordered_map<std::uint32_t,std::uint16_t> depthWrites;
    std::uint32_t fragmentCount=0;
    const auto emit=[&](int x,int y,std::uint32_t color,float u,float v,float z,float fogFactor,float q)->bool {
        if(++fragmentCount>4u*1024u*1024u) {error="PSP GE draw exceeds bounded fragment work.";return false;}
        if(x<int(state.left)||x>int(state.right)||y<int(state.top)||y>int(state.bottom))return true;
        if(!std::isfinite(z)) {error="Unsupported PSP GE fragment depth.";return false;}
        // Values below zero are clamped before depth range checks and writes.
        // Clear mode bypasses this test; games clear to depths outside the
        // range used for normal geometry.
        const double depth=std::floor(std::max(0.0,double(z)));
        if(!state.clear && (depth<state.minimumDepth || depth>state.maximumDepth))return true;
        if(depth>65535.0) {error="Unsupported PSP GE fragment depth.";return false;}
        const auto bpp=state.format==3?4u:2u;
        const int shiftX=int((state.regionX+3u)&~3u);
        int targetX=x-shiftX;
        if(state.regionX&1u)targetX^=3;
        const int targetY=y-int(state.regionY);
        const auto pixelOffset=std::int64_t(targetY)*state.stride+targetX;
        const auto byteOffset=pixelOffset*bpp;
        const auto relative=std::int64_t(physical-StorylandPspBus::VramBase)+byteOffset;
        if(relative<0 || relative>std::int64_t(StorylandPspBus::VramSize-bpp)) {
            error="PSP GE fragment exceeds graphics memory.";return false;
        }
        const auto address=std::uint32_t(std::int64_t(state.framebuffer)+byteOffset);
        std::uint32_t old=0;
        const auto previous=writes.find(address);
        if(previous!=writes.end())old=previous->second;
        else if(state.format==3){if(!bus.read32(address,old)){error="Cannot read PSP GE framebuffer.";return false;}}
        else {std::uint16_t value=0;if(!bus.read16(address,value)){error="Cannot read PSP GE framebuffer.";return false;}old=value;}
        const auto destination=decode(old);
        if(state.textured && !state.clear) {
            std::uint32_t texel=0;
            if(state.mipmapped) {
                if(!state.mipTexture.sample(bus,u,v,q,texel,error))return false;
            } else if(!state.texture.sample(bus,u,v,texel,error))return false;
            const auto mode=state.textureFunction&7u;
            if(mode>4){error="Unsupported PSP GE texture function.";return false;}
            const bool alpha=(state.textureFunction&0x100u)!=0;
            std::uint32_t combined=0;
            for(unsigned shift=0;shift<32;shift+=8) {
                const unsigned p=(color>>shift)&255u,t=(texel>>shift)&255u,e=(state.textureEnvironment>>shift)&255u;
                unsigned out=p;
                if(shift==24) {
                    if(alpha && (mode==0 || mode==2 || mode==4))out=(p*t)/255u;
                    else if(alpha && mode==3)out=t;
                } else if(mode==0)out=(p*t)/255u;
                else if(mode==1)out=alpha?((255u-(texel>>24))*p+(texel>>24)*t)/255u:t;
                else if(mode==2)out=((255u-t)*p+t*e)/255u;
                else if(mode==3)out=t;
                else out=std::min(255u,p+t);
                if(shift<24 && (state.textureFunction&0x10000u))out=std::min(255u,out*2u);
                combined|=out<<shift;
            }
            color=combined;
        }
        if(state.fog && !state.clear) {
            if(!std::isfinite(fogFactor)) {error="Unsupported PSP GE interpolated fog.";return false;}
            const auto factor=std::uint8_t(std::clamp(std::floor(fogFactor),0.0f,255.0f));
            color=storylandPspGeFogBlend(color,state.fogColor,factor);
        }
        // The GE compares the masked post-texture RGB value. A failed color
        // test discards the fragment before stencil or depth can be changed.
        if(!state.clear && state.colorTest) {
            const auto mask=state.colorTestMask&0x00ffffffu;
            const auto actual=color&mask;
            const auto reference=state.colorReference&mask;
            switch(state.colorFunction) {
            case 0: return true;
            case 1: break;
            case 2: if(actual!=reference)return true;break;
            case 3: if(actual==reference)return true;break;
            default: error="Unsupported PSP GE color test function.";return false;
            }
        }
        StorylandPspGeFragmentResult fragment;
        std::uint16_t targetDepth=0;std::uint32_t depthAddress=0;
        if((state.clear && state.clearDepth) || (!state.clear && state.fragment.depthTest)) {
                const auto depthPhysical=state.depthBuffer&0x1fffffffu;
                const auto depthOffset=(std::int64_t(targetY)*state.depthStride+targetX)*2;
                const auto depthRelative=std::int64_t(depthPhysical)-StorylandPspBus::VramBase+depthOffset;
                if(depthPhysical<StorylandPspBus::VramBase ||
                   depthPhysical>=StorylandPspBus::VramBase+StorylandPspBus::VramSize ||
                   depthRelative<0 || depthRelative>std::int64_t(StorylandPspBus::VramSize-2u)) {
                    error="PSP GE depth fragment exceeds graphics memory.";return false;
                }
                // Address through the linear depth mirror for the current
                // color format. The bus maps that view to physical EDRAM
                // using the configured address translation.
                const auto mirror=state.format==3?0x00600000u:0x00200000u;
                depthAddress=StorylandPspBus::VramBase+mirror+std::uint32_t(depthRelative);
                const auto oldDepth=depthWrites.find(depthAddress);
                if(oldDepth!=depthWrites.end())targetDepth=oldDepth->second;
                else if(!bus.read16(depthAddress,targetDepth)){error="Cannot read PSP GE depth buffer.";return false;}
        }
        if(state.clear && state.clearDepth)depthWrites[depthAddress]=std::uint16_t(depth);
        if(!state.clear) {
            fragment=storylandPspGeTestFragment(state.fragment,std::uint8_t(color>>24),
                std::uint16_t(depth),targetDepth,std::uint8_t(destination>>24));
            if(!fragment.supported){error="Unsupported PSP GE fragment operation.";return false;}
            if(fragment.depthWrite)depthWrites[depthAddress]=fragment.depth;
            if(!fragment.colorPass) {
                if(fragment.stencilWrite)writes[address]=encode((destination&0x00ffffffu)|(std::uint32_t(fragment.stencil)<<24));
                return true;
            }
        }
        if(state.blended && !state.clear) {
            std::uint32_t mixed=0;
            if(!storylandPspGeBlendColor(state.blendMode,state.blendFixedSource,
                state.blendFixedDestination,color,destination,state.format,mixed)) {
                error="Unsupported PSP GE blend equation or doubled-alpha factor.";return false;
            }
            color=mixed;
        }
        if(state.ditherEnabled)color=state.dither.apply(color,x,y);
        if(state.clear)color=(color&state.clearMask)|(destination&~state.clearMask);
        else color=(color&0x00ffffffu)|(std::uint32_t(fragment.stencil)<<24);
        if(writes.size()>=1024u*1024u && previous==writes.end()){error="PSP GE draw exceeds bounded pixel budget.";return false;}
        // The GE mask protects individual destination bits, including in
        // clear mode. Pack it just like the framebuffer so that the upper
        // bits of each channel select the bits present in 16-bit formats.
        const auto preserve=encode(state.pixelWriteMask);
        writes[address]=(encode(color)&~preserve)|(old&preserve);return true;
    };
    const auto mix=[](std::uint32_t a,std::uint32_t b,double t) {
        std::uint32_t result=0;for(unsigned s=0;s<32;s+=8) {
            const auto value=std::clamp(std::lround(double((a>>s)&255u)*(1-t)+double((b>>s)&255u)*t),0L,255L);
            result|=std::uint32_t(value)<<s;
        }return result;
    };
    const auto point=[&](const StorylandPspGeVertex& a) {
        return emit(int(std::floor(a.x)),int(std::floor(a.y)),a.color,a.u,a.v,a.z,a.fogFactor,
                    state.mipmapped?1.0f/a.clipW:1.0f);
    };
    const auto line=[&](const StorylandPspGeVertex& a,const StorylandPspGeVertex& b) {
        const int steps=int(std::ceil(std::max(std::abs(b.x-a.x),std::abs(b.y-a.y))));
        for(int i=0;i<=steps;++i){const double t=steps?double(i)/steps:0;
            auto u=float(a.u+(b.u-a.u)*t),v=float(a.v+(b.v-a.v)*t);
            if(state.perspective && state.textured) {
                const auto wa=(1.0-t)/a.clipW,wb=t/b.clipW;
                u=float((wa*a.u+wb*b.u)/(wa+wb));v=float((wa*a.v+wb*b.v)/(wa+wb));
            }
            if(!emit(int(std::floor(a.x+(b.x-a.x)*t)),int(std::floor(a.y+(b.y-a.y)*t)),
                     state.smooth?mix(a.color,b.color,t):b.color,u,v,float(a.z+(b.z-a.z)*t),
                     float(a.fogFactor+(b.fogFactor-a.fogFactor)*t),
                     state.mipmapped?float((1.0-t)/a.clipW+t/b.clipW):1.0f))return false;}
        return true;
    };
    const auto triangle=[&](const StorylandPspGeVertex& a,const StorylandPspGeVertex& b,const StorylandPspGeVertex& c) {
        const auto edge=[](double ax,double ay,double bx,double by,double x,double y){return (x-ax)*(by-ay)-(y-ay)*(bx-ax);};
        const auto area=edge(a.x,a.y,b.x,b.y,c.x,c.y);if(area==0)return true;
        // Screen Y increases downward. For this edge convention, clockwise
        // triangles have a negative signed area.
        if(state.cullFace && ((area<0)!=state.frontClockwise))return true;
        const int x0=std::max<int>(state.left,int(std::floor(std::min({a.x,b.x,c.x}))));
        const int x1=std::min<int>(state.right,int(std::ceil(std::max({a.x,b.x,c.x}))));
        const int y0=std::max<int>(state.top,int(std::floor(std::min({a.y,b.y,c.y}))));
        const int y1=std::min<int>(state.bottom,int(std::ceil(std::max({a.y,b.y,c.y}))));
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x) {
            const auto e0=edge(b.x,b.y,c.x,c.y,x+0.5,y+0.5);
            const auto e1=edge(c.x,c.y,a.x,a.y,x+0.5,y+0.5);
            const auto e2=edge(a.x,a.y,b.x,b.y,x+0.5,y+0.5);
            const auto topLeft=[](const StorylandPspGeVertex& from,const StorylandPspGeVertex& to) {
                const auto dy=to.y-from.y,dx=to.x-from.x;
                return dy<0 || (dy==0 && dx>0);
            };
            const auto includeEdge=[&](double e,const StorylandPspGeVertex& from,const StorylandPspGeVertex& to) {
                if(area<0)return e<0 || (e==0 && topLeft(from,to));
                return e>0 || (e==0 && topLeft(to,from));
            };
            if(!includeEdge(e0,b,c) || !includeEdge(e1,c,a) || !includeEdge(e2,a,b))continue;
            const auto w0=e0/area,w1=e1/area,w2=e2/area;
            std::uint32_t color=c.color;
            if(state.smooth){color=0;for(unsigned s=0;s<32;s+=8)
                color|=std::uint32_t(std::clamp(std::lround(w0*((a.color>>s)&255u)+w1*((b.color>>s)&255u)+w2*((c.color>>s)&255u)),0L,255L))<<s;}
            auto u=float(w0*a.u+w1*b.u+w2*c.u),v=float(w0*a.v+w1*b.v+w2*c.v);
            if(state.perspective && state.textured) {
                const auto wa=w0/a.clipW,wb=w1/b.clipW,wc=w2/c.clipW;
                u=float((wa*a.u+wb*b.u+wc*c.u)/(wa+wb+wc));
                v=float((wa*a.v+wb*b.v+wc*c.v)/(wa+wb+wc));
            }
            if(!emit(x,y,color,u,v,float(w0*a.z+w1*b.z+w2*c.z),
                     float(w0*a.fogFactor+w1*b.fogFactor+w2*c.fogFactor),
                     state.mipmapped?float(w0/a.clipW+w1/b.clipW+w2/c.clipW):1.0f))return false;
        }return true;
    };
    for(const auto& v:vertices) if(!std::isfinite(v.x)||!std::isfinite(v.y)||std::abs(v.x)>32768||std::abs(v.y)>32768) {
        error="Unsupported PSP GE vertex coordinates.";return false;
    }
    if(state.perspective && state.textured) {
        for(const auto& vertex:vertices)if(!std::isfinite(vertex.clipW) || vertex.clipW<=0) {
            error="Unsupported PSP GE perspective texture coordinate.";return false;
        }
        if(primitive==6)for(std::size_t i=1;i<vertices.size();i+=2)if(vertices[i-1].clipW!=vertices[i].clipW) {
            error="PSP GE perspective sprites with varying W are not implemented.";return false;
        }
    }
    if(primitive==0){for(const auto& v:vertices)if(!point(v))return false;}
    else if(primitive==1){for(std::size_t i=1;i<vertices.size();i+=2)if(!line(vertices[i-1],vertices[i]))return false;}
    else if(primitive==2){for(std::size_t i=1;i<vertices.size();++i)if(!line(vertices[i-1],vertices[i]))return false;}
    else if(primitive==3){for(std::size_t i=2;i<vertices.size();i+=3)if(!triangle(vertices[i-2],vertices[i-1],vertices[i]))return false;}
    else if(primitive==4){for(std::size_t i=2;i<vertices.size();++i) {
        // Strip triangles alternate winding; the newest vertex remains the
        // flat-shading provoking vertex when reversing the first two.
        if((i&1u)?!triangle(vertices[i-1],vertices[i-2],vertices[i]):!triangle(vertices[i-2],vertices[i-1],vertices[i]))return false;
    }}
    else if(primitive==5){for(std::size_t i=2;i<vertices.size();++i)if(!triangle(vertices[0],vertices[i-1],vertices[i]))return false;}
    else for(std::size_t i=1;i<vertices.size();i+=2) {
        const auto& a=vertices[i-1];const auto& b=vertices[i];
        const int x0=std::max<int>(state.left,int(std::floor(std::min(a.x,b.x))));
        const int x1=std::min<int>(state.right+1,int(std::ceil(std::max(a.x,b.x))));
        const int y0=std::max<int>(state.top,int(std::floor(std::min(a.y,b.y))));
        const int y1=std::min<int>(state.bottom+1,int(std::ceil(std::max(a.y,b.y))));
        if(a.x==b.x || a.y==b.y)continue;
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
            const float u=a.u+(b.u-a.u)*(float(x)+0.5f-a.x)/(b.x-a.x);
            const float v=a.v+(b.v-a.v)*(float(y)+0.5f-a.y)/(b.y-a.y);
            if(!emit(x,y,b.color,u,v,b.z,b.fogFactor,state.mipmapped?1.0f/b.clipW:1.0f))return false;
        }
    }
    for(const auto& item:writes) {
        if(state.format==3){if(!bus.write32(item.first,item.second)){error="Cannot write PSP GE framebuffer.";return false;}}
        else if(!bus.write16(item.first,std::uint16_t(item.second))){error="Cannot write PSP GE framebuffer.";return false;}
    }
    for(const auto& item:depthWrites) {
        if(!bus.write16(item.first,item.second)){error="Cannot write PSP GE depth buffer.";return false;}
    }
    error.clear();return true;
}
