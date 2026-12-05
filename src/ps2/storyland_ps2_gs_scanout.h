#pragma once

#include "src/ps2/storyland_ps2_gs_vram.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// PCRTC image at a caller-specified VCK/raster rectangle. Interlaced output is
// a single current field, not a woven frame. This is not a timing source.
class StorylandPs2GsScanout {
public:
    struct Registers {
        std::uint64_t pmode=0,smode1=0,smode2=0,dispfb1=0,display1=0;
        std::uint64_t dispfb2=0,display2=0,bgcolor=0;
        bool oddField=false;
    };
    struct Area {
        std::uint32_t x=0,y=0,width=0,height=0;
    };
    template<typename Bus>
    static bool readRegisters(const Bus& bus,Registers& registers) {
        Registers snapshot;
        if(!bus.inspectGsDisplayRegister(0x12000000u,snapshot.pmode) ||
           !bus.inspectGsDisplayRegister(0x12000010u,snapshot.smode1) ||
           !bus.inspectGsDisplayRegister(0x12000020u,snapshot.smode2) ||
           !bus.inspectGsDisplayRegister(0x12000070u,snapshot.dispfb1) ||
           !bus.inspectGsDisplayRegister(0x12000080u,snapshot.display1) ||
           !bus.inspectGsDisplayRegister(0x12000090u,snapshot.dispfb2) ||
           !bus.inspectGsDisplayRegister(0x120000a0u,snapshot.display2) ||
           !bus.inspectGsDisplayRegister(0x120000e0u,snapshot.bgcolor))return false;
        if(snapshot.smode2&1u) {
            std::uint32_t csr=0;
            if(!bus.read32(0x12001000u,csr))return false;
            snapshot.oddField=(csr&(1u<<13))!=0;
        }
        registers=snapshot;
        return true;
    }
    static bool render(const StorylandPs2GsVram& vram,const Registers& registers,
        Area area,std::vector<std::uint32_t>& pixels,std::string& error) {
        error.clear();
        if(!area.width || !area.height || area.width>4096 || area.height>2048 ||
           area.x>4095 || area.y>2047 || area.width>4096-area.x || area.height>2048-area.y) {
            error="GS scanout rectangle exceeds the supported raster coordinates.";return false;
        }
        if((registers.smode1&(1u<<25)) || (registers.smode2&12u)) {
            error="GS YCbCr output and DPMS blanking are not implemented in the scanout preview.";return false;
        }
        const bool alternatingLines=(registers.smode2&3u)==1u;
        Circuit circuits[2];
        if(!configure(circuits[0],registers.pmode&1u,registers.dispfb1,registers.display1,alternatingLines,registers.oddField,error) ||
           !configure(circuits[1],registers.pmode&2u,registers.dispfb2,registers.display2,alternatingLines,registers.oddField,error))return false;
        const auto background=std::uint32_t(registers.bgcolor)&0x00ffffffu;
        std::vector<std::uint32_t> result(std::size_t(area.width)*area.height);
        for(std::uint32_t y=0;y<area.height;++y) {
            for(std::uint32_t x=0;x<area.width;++x) {
                const auto rx=area.x+x,ry=area.y+y;
                const auto second=sample(vram,circuits[1],rx,ry,background,alternatingLines,registers.oddField);
                const auto first=sample(vram,circuits[0],rx,ry,background,alternatingLines,registers.oddField);
                std::uint32_t color=second&0x00ffffffu;
                if(contains(circuits[0],rx,ry)) {
                    const unsigned alpha=(registers.pmode&0x20u)?unsigned((registers.pmode>>8)&255u):
                        std::min(255u,unsigned(first>>24)*2u);
                    const auto destination=(registers.pmode&0x80u)?background:second;
                    color=0;
                    for(unsigned shift=0;shift<24;shift+=8) {
                        const unsigned source=(first>>shift)&255u,target=(destination>>shift)&255u;
                        color|=((source*alpha+target*(255u-alpha))/255u)<<shift;
                    }
                }
                // The on-screen RGB output is opaque. AMOD selects the
                // separate external-output alpha, not display transparency.
                result[std::size_t(y)*area.width+x]=color|0xff000000u;
            }
        }
        pixels=std::move(result);return true;
    }
private:
    struct Circuit {
        bool enabled=false;
        std::uint32_t base=0,width=0,format=0,dbx=0,dby=0;
        std::uint32_t x=0,y=0,magH=1,magV=1,displayWidth=0,displayHeight=0;
    };
    static bool configure(Circuit& circuit,bool enabled,std::uint64_t dispfb,
        std::uint64_t display,bool alternatingLines,bool oddField,std::string& error) {
        circuit.enabled=enabled;
        if(!enabled)return true;
        circuit.base=std::uint32_t(dispfb&511u)*32u;
        circuit.width=std::uint32_t((dispfb>>9)&63u);
        circuit.format=std::uint32_t((dispfb>>15)&31u);
        circuit.dbx=std::uint32_t((dispfb>>32)&2047u);
        circuit.dby=std::uint32_t((dispfb>>43)&2047u);
        circuit.x=std::uint32_t(display&4095u);
        circuit.y=std::uint32_t((display>>12)&2047u);
        circuit.magH=std::uint32_t((display>>23)&15u)+1u;
        circuit.magV=std::uint32_t((display>>27)&3u)+1u;
        circuit.displayWidth=std::uint32_t((display>>32)&4095u)+1u;
        circuit.displayHeight=std::uint32_t((display>>44)&2047u)+1u;
        if(!circuit.width || (circuit.format!=0 && circuit.format!=1 && circuit.format!=2)) {
            error="GS scanout requires a nonzero buffer width and PSMCT32, PSMCT24 or PSMCT16.";return false;
        }
        const auto lastLine=(circuit.displayHeight-1)/circuit.magV;
        if(circuit.dbx+(circuit.displayWidth-1)/circuit.magH>2047 ||
           circuit.dby+lastLine*(alternatingLines?2u:1u)+(alternatingLines&&oddField?1u:0u)>2047) {
            error="GS scanout source coordinate wrapping is not implemented.";return false;
        }
        return true;
    }
    static bool contains(const Circuit& circuit,std::uint32_t x,std::uint32_t y) {
        return circuit.enabled && x>=circuit.x && y>=circuit.y &&
            x-circuit.x<circuit.displayWidth && y-circuit.y<circuit.displayHeight;
    }
    static std::uint32_t sample(const StorylandPs2GsVram& vram,const Circuit& circuit,
        std::uint32_t x,std::uint32_t y,std::uint32_t background,bool alternatingLines,bool oddField) {
        if(!contains(circuit,x,y))return background;
        const auto sx=circuit.dbx+(x-circuit.x)/circuit.magH;
        const auto line=(y-circuit.y)/circuit.magV;
        const auto sy=circuit.dby+line*(alternatingLines?2u:1u)+(alternatingLines&&oddField?1u:0u);
        if(circuit.format==2) {
            const auto p=vram.pixel16(circuit.base,circuit.width,sx,sy);
            return (std::uint32_t(p&31u)<<3)|(std::uint32_t((p>>5)&31u)<<11)|
                (std::uint32_t((p>>10)&31u)<<19)|((p&0x8000u)?0x80000000u:0u);
        }
        const auto p=vram.pixel(circuit.base,circuit.width,sx,sy);
        return circuit.format==1?(p&0x00ffffffu)|0x80000000u:p;
    }
};
