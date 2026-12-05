#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_ge_vertex.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

// Decode unskinned GE vertices using C-style field alignment. Through-mode
// coordinates are in screen/texel units. Skinning and morph targets require
// a separate path and are rejected.
inline bool storylandPspGeDecodeVertices(const StorylandPspBus& bus,std::uint32_t vertexAddress,
    std::uint32_t indexAddress,std::uint32_t type,std::uint32_t count,std::uint32_t ambient,
    std::vector<StorylandPspGeVertex>& output,std::uint32_t& nextVertex,
    std::uint32_t& nextIndex,std::string& error) {
    const auto uv=type&3u,color=(type>>2)&7u,normal=(type>>5)&3u,position=(type>>7)&3u;
    const auto weights=(type>>9)&3u,index=(type>>11)&3u,morph=(type>>18)&7u;
    const bool through=(type&(1u<<23))!=0;
    if(!count || count>65535 || weights || morph || index==3 || position==0 ||
       (color!=0 && color<4) || (through && (normal || position==1))) {
        error="Unsupported PSP GE vertex format.";return false;
    }
    const auto align=[](unsigned offset,unsigned n){return (offset+n-1u)&~(n-1u);};
    const auto size=[](unsigned format){return format==1?1u:format==2?2u:format==3?4u:0u;};
    unsigned offset=0,largest=1,uvOffset=0,colorOffset=0,normalOffset=0,positionOffset=0;
    if(uv){const auto n=size(uv);offset=align(offset,n);uvOffset=offset;offset+=2*n;largest=std::max(largest,n);}
    if(color){const auto n=color==7?4u:2u;offset=align(offset,n);colorOffset=offset;offset+=n;largest=std::max(largest,n);}
    if(normal){const auto n=size(normal);offset=align(offset,n);normalOffset=offset;offset+=3*n;largest=std::max(largest,n);}
    {const auto n=size(position);offset=align(offset,n);positionOffset=offset;offset+=3*n;largest=std::max(largest,n);}
    const auto stride=align(offset,largest);
    if((vertexAddress&(largest-1u)) || (index==2 && (indexAddress&1u))) {
        error="Unaligned PSP GE vertex or index address.";return false;
    }
    const auto getFloat=[](std::uint32_t bits){float f=0;std::memcpy(&f,&bits,sizeof(f));return f;};
    const auto component=[&](std::uint32_t at,unsigned format,bool isSigned,float& value) {
        if(format==1){std::uint8_t v=0;if(!bus.read8(at,v))return false;
            value=isSigned?float(v<0x80?int(v):int(v)-256):float(v);return true;}
        if(format==2){std::uint16_t v=0;if(!bus.read16(at,v))return false;
            value=isSigned?float(v<0x8000?int(v):int(v)-65536):float(v);return true;}
        std::uint32_t v=0;if(!bus.read32(at,v))return false;value=getFloat(v);return std::isfinite(value);
    };
    const auto expand5=[](std::uint32_t v){return (v<<3)|(v>>2);};
    const auto expand6=[](std::uint32_t v){return (v<<2)|(v>>4);};
    const auto expand4=[](std::uint32_t v){return (v<<4)|v;};
    std::vector<StorylandPspGeVertex> result;result.reserve(count);
    for(std::uint32_t i=0;i<count;++i) {
        std::uint32_t ix=i;
        const auto indexOffset=std::uint64_t(i)*size(index);
        if(index && indexOffset>std::uint64_t(std::numeric_limits<std::uint32_t>::max()-indexAddress)) {
            error="PSP GE index address overflow.";return false;
        }
        if(index==1){std::uint8_t v=0;if(!bus.read8(indexAddress+std::uint32_t(indexOffset),v)){error="Cannot read PSP GE index.";return false;}ix=v;}
        if(index==2){std::uint16_t v=0;if(!bus.read16(indexAddress+std::uint32_t(indexOffset),v)){error="Cannot read PSP GE index.";return false;}ix=v;}
        const auto displacement=std::uint64_t(ix)*stride;
        if(displacement+stride-1>std::uint64_t(std::numeric_limits<std::uint32_t>::max()-vertexAddress)) {
            error="PSP GE vertex address overflow.";return false;
        }
        const auto at=vertexAddress+std::uint32_t(displacement);
        StorylandPspGeVertex vertex;vertex.color=ambient;
        if(uv && (!component(at+uvOffset,uv,false,vertex.u)||!component(at+uvOffset+size(uv),uv,false,vertex.v))) {
            error="Cannot read PSP GE texture coordinates.";return false;
        }
        if(color==7){if(!bus.read32(at+colorOffset,vertex.color)){error="Cannot read PSP GE color.";return false;}}
        else if(color>=4) {
            std::uint16_t c=0;if(!bus.read16(at+colorOffset,c)){error="Cannot read PSP GE color.";return false;}
            std::uint32_t r=0,g=0,b=0,a=255;
            if(color==4){r=expand5(c&31);g=expand6((c>>5)&63);b=expand5((c>>11)&31);}
            else if(color==5){r=expand5(c&31);g=expand5((c>>5)&31);b=expand5((c>>10)&31);a=(c&0x8000)?255:0;}
            else {r=expand4(c&15);g=expand4((c>>4)&15);b=expand4((c>>8)&15);a=expand4((c>>12)&15);}
            vertex.color=r|(g<<8)|(b<<16)|(a<<24);
        }
        const auto n=size(position);
        if(!component(at+positionOffset,position,true,vertex.x)||!component(at+positionOffset+n,position,true,vertex.y)||
           !component(at+positionOffset+2*n,position,!through,vertex.z)) {error="Cannot read PSP GE position.";return false;}
        if(normal) {
            const auto k=size(normal);vertex.normalPresent=true;
            if(!component(at+normalOffset,normal,true,vertex.nx)||!component(at+normalOffset+k,normal,true,vertex.ny)||
               !component(at+normalOffset+2*k,normal,true,vertex.nz)){error="Cannot read PSP GE normal.";return false;}
            if(normal==1){vertex.nx/=128;vertex.ny/=128;vertex.nz/=128;}
            if(normal==2){vertex.nx/=32768;vertex.ny/=32768;vertex.nz/=32768;}
        }
        if(!through && uv==1){vertex.u/=128;vertex.v/=128;}
        if(!through && uv==2){vertex.u/=32768;vertex.v/=32768;}
        if(!through && position==1){vertex.x/=128;vertex.y/=128;vertex.z/=128;}
        if(!through && position==2){vertex.x/=32768;vertex.y/=32768;vertex.z/=32768;}
        result.push_back(vertex);
    }
    if(!index && std::uint64_t(count)*stride>std::uint64_t(std::numeric_limits<std::uint32_t>::max()-vertexAddress)) {
        error="PSP GE vertex address overflow.";return false;
    }
    if(index && std::uint64_t(count)*size(index)>std::uint64_t(std::numeric_limits<std::uint32_t>::max()-indexAddress)) {
        error="PSP GE index address overflow.";return false;
    }
    nextVertex=index?vertexAddress:vertexAddress+count*stride;
    nextIndex=index?indexAddress+count*size(index):indexAddress;
    output=std::move(result);error.clear();return true;
}
