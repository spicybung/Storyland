#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_ge_decode.h"
#include "storyland_psp_ge_raster.h"
#include "storyland_psp_ge_transform.h"
#include "storyland_psp_ge_clip.h"
#include "storyland_psp_ge_lighting.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

// Partial PSP GE display-list interpreter with through/transformed drawing,
// selected lighting, fog, clipping, textures and fragment state. Unsupported
// operations stop at their command instead of being skipped.
class StorylandPspGe {
public:
    enum class Result { Running, Stalled, Signal, Finished, Failed };

    bool begin(std::uint32_t address, std::uint32_t stall, std::string& error) {
        if ((address&15u) || (stall&3u)) {error="Unaligned PSP GE list or stall address.";return false;}
        pc_=address;stall_=stall;depth_=0;finished_=false;finishPending_=false;signalPending_=false;
        failed_=false;error.clear();return true;
    }

    void setStall(std::uint32_t address) {stall_=address;}
    std::uint32_t pc() const {return pc_;}
    std::uint32_t vertexAddress() const {return vertexAddress_;}
    std::uint32_t finishValue() const {return finishValue_;}
    std::uint32_t signalValue() const {return signalValue_;}

    Result run(StorylandPspBus& bus, unsigned budget, std::string& error) {
        if (failed_) {error="PSP GE list previously failed.";return Result::Failed;}
        if (finished_) {error.clear();return Result::Finished;}
        for (unsigned i=0;i<budget;++i) {
            if (stall_ && pc_==stall_) {error.clear();return Result::Stalled;}
            std::uint32_t word=0;
            if (!bus.read32(pc_,word)) return fail(error,"Cannot fetch PSP GE command.");
            const auto command=std::uint8_t(word>>24);
            const auto argument=word&0xffffffu;
            const auto current=pc_;
            if (pc_>0xfffffffbu) return fail(error,"PSP GE list address overflow.");
            pc_+=4;
            if(command!=0x0f && command!=0x0e && command!=0x0c){finishPending_=false;signalPending_=false;}
            switch(command) {
            case 0x00: break;
            case 0x01: vertexAddress_=address(argument);break;
            case 0x02: indexAddress_=address(argument);break;
            case 0x04:
                if (!draw(argument,bus,error)) {pc_=current;failed_=true;return Result::Failed;}
                break;
            case 0x08: pc_=address(argument)&~3u;break;
            case 0x0a:
                if (depth_<returns_.size()) {
                    returns_[depth_]={pc_,offset_};++depth_;pc_=address(argument)&~3u;
                }
                break;
            case 0x0b:
                if (!depth_) {pc_=current;return fail(error,"PSP GE return stack is empty.");}
                --depth_;pc_=returns_[depth_].address;offset_=returns_[depth_].offset;break;
            case 0x0c:
                if(signalPending_) {
                    const auto behavior=(signalValue_>>16)&255u;
                    if(behavior!=1 && behavior!=2) {pc_=current;return fail(error,"Unsupported PSP GE SIGNAL behavior.");}
                    signalPending_=false;error.clear();return Result::Signal;
                }
                if (!finishPending_) {pc_=current;return fail(error,"PSP GE END without supported FINISH or SIGNAL.");}
                finished_=true;error.clear();return Result::Finished;
            case 0x0e: signalValue_=argument;signalPending_=true;finishPending_=false;break;
            case 0x0f: finishValue_=argument;finishPending_=true;signalPending_=false;break;
            case 0x10: base_=(argument&0x000f0000u)<<8;break;
            case 0x12: vertexType_=argument;break;
            case 0x13: offset_=argument<<8;break;
            case 0x14: offset_=current;break;
            case 0x15: regionStart_=argument;regionStartSet_=true;break;
            case 0x16: regionEnd_=argument;regionEndSet_=true;break;
            case 0x17: transform_.lighting=(argument&1u)!=0;break;
            case 0x1c: clipping_=(argument&1u)!=0;break;
            case 0x1d: culling_=(argument&1u)!=0;break;
            case 0x1f: fog_=(argument&1u)!=0;break;
            case 0x20: dither_=(argument&1u)!=0;break;
            case 0x25: antialias_=(argument&1u)!=0;break;
            case 0x3a: worldIndex_=argument;break;
            case 0x3b: if(worldIndex_<12){transform_.world[worldIndex_]=geFloat(argument);worldSet_|=1u<<worldIndex_;}++worldIndex_;break;
            case 0x3c: viewIndex_=argument;break;
            case 0x3d: if(viewIndex_<12){transform_.view[viewIndex_]=geFloat(argument);viewSet_|=1u<<viewIndex_;}++viewIndex_;break;
            case 0x3e: projectionIndex_=argument;break;
            case 0x3f: if(projectionIndex_<16){transform_.projection[projectionIndex_]=geFloat(argument);projectionSet_|=1u<<projectionIndex_;}++projectionIndex_;break;
            case 0x42: case 0x43: case 0x44:
                transform_.viewportScale[command-0x42]=geFloat(argument);viewportSet_|=1u<<(command-0x42);break;
            case 0x45: case 0x46: case 0x47:
                transform_.viewportCenter[command-0x45]=geFloat(argument);viewportSet_|=1u<<(command-0x42);break;
            case 0x48: case 0x49: textureScale_[command-0x48]=geFloat(argument);break;
            case 0x4a: case 0x4b: textureOffset_[command-0x4a]=geFloat(argument);break;
            case 0x4c: case 0x4d: transform_.drawingOffset[command-0x4c]=float(argument&0xffffu)/16.0f;break;
            case 0x1e: textureEnabled_=(argument&1)!=0;break;
            case 0x21: blendEnabled_=(argument&1)!=0;break;
            case 0x22: alphaTest_=(argument&1)!=0;break;
            case 0x23: depthTest_=(argument&1)!=0;break;
            case 0x24: stencilTest_=(argument&1)!=0;break;
            case 0x27: colorTest_=(argument&1)!=0;break;
            case 0x28: logicTest_=(argument&1)!=0;break;
            case 0x50: smooth_=(argument&1)!=0;break;
            case 0x55: ambient_=(ambient_&0xff000000u)|argument;break;
            case 0x58: ambient_=(ambient_&0x00ffffffu)|((argument&255u)<<24);break;
            case 0x9b: frontFace_=argument&1u;break;
            case 0x9c: framebufferLow_=argument&0xffe000u;framebufferPointerSet_=true;break;
            case 0x9d: framebufferWidth_=argument&0x7c0u;framebufferUpper_=(argument&0xff0000u)<<8;framebufferWidthSet_=true;break;
            case 0x9e: depthLow_=argument&0xffe000u;depthPointerSet_=true;break;
            case 0x9f: depthWidth_=argument&0x7c0u;depthUpper_=(argument&0xff0000u)<<8;depthWidthSet_=true;break;
            case 0xa0: textureLow_=argument;break;
            case 0xa8: textureWidth_=argument;break;
            case 0xb0: clutLow_=argument;break;
            case 0xb1: clutUpper_=argument;break;
            case 0xb8: textureSize_=argument;break;
            case 0xc0: textureMap_=argument;break;
            case 0xc2: textureMode_=argument;break;
            case 0xc3: textureFormat_=argument;break;
            case 0xc4:
                if(!loadClut(argument,bus,error)){pc_=current;failed_=true;return Result::Failed;}
                break;
            case 0xc5: clutMode_=argument;break;
            case 0xc6: textureFilter_=argument;break;
            case 0xc7: textureWrap_=argument;break;
            case 0xc8: textureLevel_=argument;break;
            case 0xc9: textureFunction_=argument;break;
            case 0xca: textureEnvironment_=argument;break;
            case 0xdb: alphaConfig_=argument;break;
            case 0xdc: stencilConfig_=argument;break;
            case 0xdd: stencilOperations_=argument;break;
            case 0xde: depthFunction_=argument;break;
            case 0xd6: minimumDepth_=argument&0xffffu;break;
            case 0xd7: maximumDepth_=argument&0xffffu;break;
            case 0xd8: colorFunction_=argument&3u;break;
            case 0xd9: colorReference_=argument;break;
            case 0xda: colorTestMask_=argument;break;
            case 0xcb: case 0xcc: break; // Texture reads are uncached and synchronous.
            case 0xe2: case 0xe3: case 0xe4: case 0xe5:
                ditherMatrix_.setRow(command-0xe2,argument);break;
            case 0xe8: colorMask_=argument;break;
            case 0xdf: blendMode_=argument;break;
            case 0xe0: blendFixedSource_=argument;break;
            case 0xe1: blendFixedDestination_=argument;break;
            case 0xe7: depthMask_=argument;break;
            case 0xe9: alphaMask_=argument;break;
            case 0xd2: framebufferFormat_=argument&3u;framebufferFormatSet_=true;break;
            case 0xd3: clearMode_=argument;clearModeSet_=true;break;
            case 0xd4: scissorStart_=argument;scissorStartSet_=true;break;
            case 0xd5: scissorEnd_=argument;scissorEndSet_=true;break;
            default:
                // Inactive feature registers retain their last written value;
                // corresponding active paths are rejected by draw().
                if((command>=0x18 && command<=0x1b) || command==0x26 ||
                   (command>=0x2a && command<=0x33) || (command>=0x36 && command<=0x38) ||
                   (command>=0x40 && command<=0x41) || command==0x51 ||
                   (command>=0x53 && command<=0x54) || (command>=0x56 && command<=0x57) ||
                   (command>=0x5b && command<=0x9b) || (command>=0xa1 && command<=0xa7) ||
                   (command>=0xa9 && command<=0xbf) || command==0xc1 || command==0xc5 ||
                   (command>=0xcd && command<=0xd0) || (command>=0xd8 && command<=0xda) ||
                   (command>=0xe2 && command<=0xe6) || (command>=0xeb && command<=0xee)) {
                    inactiveRegisters_[command]=argument;break;
                }
                pc_=current;return fail(error,"Unsupported PSP GE command 0x"+hex(command)+".");
            }
        }
        error.clear();return Result::Running;
    }

private:
    struct ReturnAddress {std::uint32_t address=0,offset=0;};
    struct Pixel {std::uint32_t address=0,value=0;};
    static std::string hex(unsigned value) {
        constexpr char digits[]="0123456789ABCDEF";
        return {digits[(value>>4)&15u],digits[value&15u]};
    }
    static float geFloat(std::uint32_t argument) {
        const auto bits=argument<<8;float value=0;std::memcpy(&value,&bits,sizeof(value));return value;
    }
    Result fail(std::string& error,const std::string& message) {failed_=true;error=message;return Result::Failed;}
    std::uint32_t address(std::uint32_t argument) const {return (base_|argument)+offset_;}

    bool loadClut(std::uint32_t argument,StorylandPspBus& bus,std::string& error) {
        if(argument&~0x3fu || (argument&0x3fu)>32u) {
            error="Unsupported PSP GE CLUT load size.";return false;
        }
        const unsigned bytes=(argument&0x3fu)*32u;
        const auto address=((clutUpper_&0xff0000u)<<8)|(clutLow_&0xfffff0u);
        std::array<std::uint8_t,1024> staged=clutData_;
        for(unsigned i=0;i<bytes;++i) {
            if(address>std::numeric_limits<std::uint32_t>::max()-i || !bus.read8(address+i,staged[i])) {
                error="Cannot read PSP GE CLUT source.";return false;
            }
        }
        clutData_=staged;clutLoadedBytes_=std::max(clutLoadedBytes_,bytes);
        return true;
    }

    bool draw(std::uint32_t argument,StorylandPspBus& bus,std::string& error) {
        const unsigned primitive=(argument>>16)&7u;
        const unsigned count=argument&0xffffu;
        if(primitive>6 || count>4096 || !framebufferPointerSet_ || !framebufferWidthSet_ ||
           !framebufferFormatSet_ || !scissorStartSet_ || !scissorEndSet_) {
            error="Incomplete or unsupported PSP GE drawing state.";return false;
        }
        const bool clear=(clearMode_&1u)!=0;
        if((clear && (clearMode_&~0x701u)) ||
           (!clear && logicTest_)) {
            error="PSP GE logical operations are not implemented.";return false;
        }
        const bool through=(vertexType_&(1u<<23))!=0;
        if(!clear && antialias_) {
            error="PSP GE unsupported state: fog="+std::to_string(fog_)+
                  " antialias="+std::to_string(antialias_)+
                  " clipping="+std::to_string(clipping_)+
                  " lighting="+std::to_string(transform_.lighting)+
                  " through="+std::to_string(through)+
                  " primitive="+std::to_string(primitive)+
                  " vertices="+std::to_string(count)+
                  " vertexType="+std::to_string(vertexType_)+
                  " materialAmbient="+std::to_string(ambient_);
            for(unsigned command=0x18;command<=0x1b;++command)
                error+=" R"+hex(command)+"="+std::to_string(inactiveRegisters_[command]);
            for(unsigned command=0x53;command<=0x9a;++command)
                error+=" R"+hex(command)+"="+std::to_string(inactiveRegisters_[command]);
            for(unsigned command=0xcd;command<=0xcf;++command)
                error+=" R"+hex(command)+"="+std::to_string(inactiveRegisters_[command]);
            return false;
        }
        if(!through && (worldSet_!=0xfffu || viewSet_!=0xfffu || projectionSet_!=0xffffu || viewportSet_!=0x3fu)) {
            error="PSP GE transformed drawing requires initialized matrices and viewport.";return false;
        }
        StorylandPspGeRasterState state;
        state.framebuffer=StorylandPspBus::VramBase|framebufferUpper_|framebufferLow_;
        state.stride=framebufferWidth_;state.format=framebufferFormat_;
        state.minimumDepth=std::uint16_t(minimumDepth_);state.maximumDepth=std::uint16_t(maximumDepth_);
        state.left=scissorStart_&0x3ffu;state.top=(scissorStart_>>10)&0x3ffu;
        state.right=scissorEnd_&0x3ffu;state.bottom=(scissorEnd_>>10)&0x3ffu;
        bool regionEmpty=false;
        if(regionStartSet_ && regionEndSet_) {
            state.regionX=regionStart_&0x3ffu;state.regionY=(regionStart_>>10)&0x3ffu;
            state.left=std::max(state.left,regionStart_&0x3ffu);state.top=std::max(state.top,(regionStart_>>10)&0x3ffu);
            state.right=std::min(state.right,regionEnd_&0x3ffu);state.bottom=std::min(state.bottom,(regionEnd_>>10)&0x3ffu);
            regionEmpty=state.left>state.right || state.top>state.bottom;
        }
        state.pixelWriteMask=(colorMask_&0x00ffffffu)|((alphaMask_&255u)<<24);
        state.clear=clear;state.clearDepth=clear && (clearMode_&0x400u);
        state.clearMask=((clearMode_&0x100u)?0x00ffffffu:0u)|((clearMode_&0x200u)?0xff000000u:0u);
        state.smooth=smooth_;state.textured=textureEnabled_;state.blended=blendEnabled_;
        state.ditherEnabled=dither_;state.dither=ditherMatrix_;state.perspective=!through;
        state.fog=fog_ && !through && !clear;state.fogColor=inactiveRegisters_[0xcf];
        state.cullFace=culling_ && !through && !clear;state.frontClockwise=frontFace_==0;
        state.blendMode=blendMode_;state.blendFixedSource=blendFixedSource_;
        state.blendFixedDestination=blendFixedDestination_;
        state.textureFunction=textureFunction_;state.textureEnvironment=textureEnvironment_;
        state.fragment.framebufferFormat=framebufferFormat_;
        state.fragment.alphaTest=alphaTest_;state.fragment.alphaFunction=alphaConfig_&7u;
        state.fragment.alphaReference=(alphaConfig_>>8)&255u;state.fragment.alphaMask=(alphaConfig_>>16)&255u;
        state.fragment.stencilTest=stencilTest_;state.fragment.stencilFunction=stencilConfig_&7u;
        state.fragment.stencilReference=(stencilConfig_>>8)&255u;state.fragment.stencilMask=(stencilConfig_>>16)&255u;
        state.fragment.stencilFail=stencilOperations_&7u;state.fragment.stencilDepthFail=(stencilOperations_>>8)&7u;
        state.fragment.stencilPass=(stencilOperations_>>16)&7u;state.fragment.stencilWriteMask=alphaMask_&255u;
        state.fragment.depthTest=depthTest_;state.fragment.depthFunction=depthFunction_&7u;
        state.fragment.depthWrite=(depthMask_&1u)==0;
        state.colorTest=colorTest_;state.colorFunction=colorFunction_;
        state.colorReference=colorReference_;state.colorTestMask=colorTestMask_;
        if(state.fog && (primitive<3u || primitive==6u)) {
            error="PSP GE fog on points, lines or sprites is not implemented.";
            return false;
        }
        state.depthBuffer=StorylandPspBus::VramBase|depthLow_|depthUpper_;state.depthStride=depthWidth_;
        if(((clear && state.clearDepth) || (!clear && depthTest_)) && (!depthPointerSet_ || !depthWidthSet_)) {
            error="PSP GE depth buffer is not initialized.";return false;
        }
        if(state.textured && !clear) {
            const auto minFilter=textureFilter_&7u;
            const auto magFilter=(textureFilter_>>8)&7u;
            const auto maxMip=(textureMode_>>16)&7u;
            // With maximum mip level zero, the mip filters select the base
            // level. Support them when minification and magnification use the
            // same within-level filter; differing filters require LOD selection.
            const bool validMinFilter=minFilter<=1u || (minFilter>=4u && minFilter<=7u);
            const bool sameBaseFilter=magFilter<=1u && (minFilter&1u)==magFilter;
            const bool supportedMip=maxMip && !through && primitive>=3u && primitive<=5u &&
                ((textureLevel_&3u)==1u || (textureLevel_&3u)==2u) && !(textureLevel_&~0xff0003u);
            if((textureMap_&0x303u) || (textureMode_&~0x70001u) ||
               (textureFilter_&~0x107u) || !validMinFilter || magFilter>1u ||
               (maxMip ? !supportedMip : !sameBaseFilter) || (textureWrap_&~0x101u) ||
               (textureFormat_&~15u) || textureFormat_>5 || (textureFunction_&~0x10107u)) {
                error="Unsupported PSP GE texture: map="+std::to_string(textureMap_)+
                      " mode="+std::to_string(textureMode_)+" filter="+std::to_string(textureFilter_)+
                      " wrap="+std::to_string(textureWrap_)+" format="+std::to_string(textureFormat_)+
                      " function="+std::to_string(textureFunction_)+" level="+std::to_string(textureLevel_)+
                      " primitive="+std::to_string(primitive)+" vertices="+std::to_string(count)+
                      " vertexType="+std::to_string(vertexType_)+
                      " tex0="+std::to_string(textureLow_)+" width0="+std::to_string(textureWidth_)+
                      " size0="+std::to_string(textureSize_)+" slope="+std::to_string(inactiveRegisters_[0xd0]);
                for(unsigned i=1;i<8;++i) {
                    error+=" tex"+std::to_string(i)+"="+std::to_string(inactiveRegisters_[0xa0+i]);
                    error+=" width"+std::to_string(i)+"="+std::to_string(inactiveRegisters_[0xa8+i]);
                    error+=" size"+std::to_string(i)+"="+std::to_string(inactiveRegisters_[0xb8+i]);
                }
                return false;
            }
            state.texture.address=((textureWidth_&0xff0000u)<<8)|(textureLow_&0xfffff0u);
            state.texture.linear=magFilter==1u;
            state.texture.bufferWidth=textureWidth_&0x7ffu;
            state.texture.width=1u<<(textureSize_&15u);state.texture.height=1u<<((textureSize_>>8)&15u);
            state.texture.format=textureFormat_;state.texture.swizzled=(textureMode_&1u)!=0;
            state.texture.clampU=(textureWrap_&1u)!=0;state.texture.clampV=(textureWrap_&0x100u)!=0;
            if(textureFormat_>=4) {
                const auto paletteFormat=clutMode_&3u;
                const unsigned elementBytes=paletteFormat==3?4u:2u;
                state.texture.paletteSize=clutLoadedBytes_/elementBytes;
                state.texture.clutShift=(clutMode_>>2)&31u;
                state.texture.clutMask=(clutMode_>>8)&255u;
                state.texture.clutStart=(clutMode_>>16)&31u;
                const auto expand5=[](unsigned v){return (v<<3)|(v>>2);};
                const auto expand6=[](unsigned v){return (v<<2)|(v>>4);};
                const auto expand4=[](unsigned v){return (v<<4)|v;};
                for(unsigned i=0;i<state.texture.paletteSize;++i) {
                    const auto at=i*elementBytes;
                    unsigned value=clutData_[at]|(unsigned(clutData_[at+1])<<8);
                    if(elementBytes==4)value|=(unsigned(clutData_[at+2])<<16)|(unsigned(clutData_[at+3])<<24);
                    if(paletteFormat==3)state.texture.palette[i]=value;
                    else {
                        unsigned r=0,g=0,b=0,a=255;
                        if(paletteFormat==0){r=expand5(value&31);g=expand6((value>>5)&63);b=expand5((value>>11)&31);}
                        else if(paletteFormat==1){r=expand5(value&31);g=expand5((value>>5)&31);b=expand5((value>>10)&31);a=(value&0x8000)?255:0;}
                        else {r=expand4(value&15);g=expand4((value>>4)&15);b=expand4((value>>8)&15);a=expand4((value>>12)&15);}
                        state.texture.palette[i]=r|(g<<8)|(b<<16)|(a<<24);
                    }
                }
            }
            if(maxMip) {
                state.mipmapped=true;
                state.mipTexture.maxLevel=maxMip;
                state.mipTexture.filter=textureFilter_;
                state.mipTexture.levelMode=textureLevel_;
                state.mipTexture.slope=geFloat(inactiveRegisters_[0xd0]);
                state.mipTexture.levels[0]=state.texture;
                for(unsigned i=1;i<=maxMip;++i) {
                    auto& level=state.mipTexture.levels[i];
                    level=state.texture;
                    const auto pointer=inactiveRegisters_[0xa0+i];
                    const auto width=inactiveRegisters_[0xa8+i];
                    const auto dimensions=inactiveRegisters_[0xb8+i];
                    level.address=((width&0xff0000u)<<8)|(pointer&0xfffff0u);
                    level.bufferWidth=width&0x7ffu;
                    level.width=1u<<(dimensions&15u);
                    level.height=1u<<((dimensions>>8)&15u);
                }
            }
        }
        std::vector<StorylandPspGeVertex> vertices;
        std::uint32_t nextVertex=0,nextIndex=0;
        if(!storylandPspGeDecodeVertices(bus,vertexAddress_,indexAddress_,vertexType_,count,ambient_,
                                          vertices,nextVertex,nextIndex,error))return false;
        auto carriedNormal=carriedNormal_;
        bool normalAvailable=normalAvailable_;
        for(auto& vertex:vertices) {
            if(vertex.normalPresent) {
                carriedNormal={{vertex.nx,vertex.ny,vertex.nz}};
                normalAvailable=true;
            } else if(normalAvailable) {
                vertex.nx=carriedNormal[0];vertex.ny=carriedNormal[1];vertex.nz=carriedNormal[2];
                vertex.normalPresent=true;
            }
        }
        unsigned rasterPrimitive=primitive;
        if(!through) {
            auto transform=transform_;
            transform.fogEnabled=state.fog;
            transform.fogEnd=geFloat(inactiveRegisters_[0xcd]);
            transform.fogSlope=geFloat(inactiveRegisters_[0xce]);
            std::vector<StorylandPspGeClipVertex> clipVertices;
            clipVertices.reserve(vertices.size());
            for(auto& vertex:vertices) {
                if(!clear && transform_.lighting &&
                   !storylandPspGeApplyLighting(inactiveRegisters_,ambient_,((vertexType_>>2)&7u)!=0,
                                                transform_.world,vertex,error))return false;
                StorylandPspGeClipVertex clip;
                if(!storylandPspGeTransformToClip(transform,vertex,clip,error))return false;
                clipVertices.push_back(clip);
            }
            if(!storylandPspGeClipPrimitives(transform,clipVertices,primitive,clipping_,smooth_,
                                               vertices,rasterPrimitive,error))return false;
            if(state.textured) for(auto& vertex:vertices) {
                vertex.u=(vertex.u*textureScale_[0]+textureOffset_[0])*state.texture.width;
                vertex.v=(vertex.v*textureScale_[1]+textureOffset_[1])*state.texture.height;
            }
        }
        if(!regionEmpty && !storylandPspGeRasterize(state,vertices,rasterPrimitive,bus,error))return false;
        carriedNormal_=carriedNormal;normalAvailable_=normalAvailable;
        vertexAddress_=nextVertex;indexAddress_=nextIndex;
        return true;
    }

    std::array<std::uint32_t,256> inactiveRegisters_{};
    std::array<std::uint8_t,1024> clutData_{};
    std::uint32_t clutLow_=0,clutUpper_=0,clutMode_=0,clutLoadedBytes_=0;
    std::uint32_t regionStart_=0,regionEnd_=0,colorMask_=0,textureMap_=0;
    bool regionStartSet_=false,regionEndSet_=false;
    std::uint32_t pc_=0,stall_=0,base_=0,offset_=0,vertexAddress_=0,indexAddress_=0,vertexType_=0;
    std::uint32_t framebufferLow_=0,framebufferUpper_=0,framebufferWidth_=0,framebufferFormat_=0;
    std::uint32_t clearMode_=0,scissorStart_=0,scissorEnd_=0,finishValue_=0,signalValue_=0;
    StorylandPspGeTransformState transform_;
    std::array<float,3> carriedNormal_{{0,0,0}};
    bool normalAvailable_=false;
    StorylandPspGeDither ditherMatrix_;
    std::array<float,2> textureScale_{{1,1}},textureOffset_{{0,0}};
    std::uint32_t worldIndex_=0,viewIndex_=0,projectionIndex_=0,worldSet_=0,viewSet_=0,projectionSet_=0,viewportSet_=0;
    std::uint32_t depthLow_=0,depthUpper_=0,depthWidth_=0,depthFunction_=0,depthMask_=0;
    std::uint32_t minimumDepth_=0,maximumDepth_=0xffffu;
    std::uint32_t colorFunction_=0,colorReference_=0,colorTestMask_=0;
    std::uint32_t alphaConfig_=0,alphaMask_=0,stencilConfig_=0,stencilOperations_=0;
    std::uint32_t ambient_=0xffffffffu,blendMode_=0,blendFixedSource_=0,blendFixedDestination_=0;
    std::uint32_t textureLow_=0,textureWidth_=0,textureSize_=0,textureMode_=0,textureFormat_=0;
    // Only mip level zero is currently supported. The level mode and bias
    // are still retained: with max mip level zero the GE clamps to level zero.
    std::uint32_t textureFilter_=0,textureWrap_=0,textureLevel_=0,textureFunction_=0,textureEnvironment_=0;
    bool textureEnabled_=false,blendEnabled_=false,alphaTest_=false,depthTest_=false;
    bool stencilTest_=false,colorTest_=false,logicTest_=false,smooth_=false;
    bool clipping_=false,culling_=false,fog_=false,dither_=false,antialias_=false;
    unsigned frontFace_=0;
    bool depthPointerSet_=false,depthWidthSet_=false;
    std::array<ReturnAddress,2> returns_{};
    std::size_t depth_=0;
    bool finished_=false,finishPending_=false,signalPending_=false,failed_=false;
    bool framebufferPointerSet_=false,framebufferWidthSet_=false,framebufferFormatSet_=false;
    bool clearModeSet_=false,scissorStartSet_=false,scissorEndSet_=false;
};
