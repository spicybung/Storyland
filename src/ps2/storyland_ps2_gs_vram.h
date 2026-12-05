#pragma once

#include "storyland_ps2_gs.h"
#include "storyland_ps2_gs_psmct16.h"
#include "storyland_ps2_gs_texture.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// Limited GS implementation: PSMCT32, PSMCT24 and PSMCT16 host-to-local transfers.
// Other operations fail instead of accepting pixels they cannot represent.
class StorylandPs2GsVram {
public:
    static constexpr std::size_t Size=4u*1024u*1024u;
    StorylandPs2GsVram():memory_(Size,0) {}
    void reset() {std::fill(memory_.begin(),memory_.end(),0);state_={};error_.clear();}
    // A GS system reset invalidates the drawing state. Preserving local RAM
    // is a deterministic approximation: real reset may disturb VRAM refresh.
    void resetStatePreservingVram() {state_={};error_.clear();}
    const std::string& error() const {return error_;}
    std::uint8_t fog() const {return std::uint8_t(state_.fog>>56);}
    std::uint32_t fogColor() const {return std::uint32_t(state_.fogColor&0xffffffu);}
    std::uint64_t textureST() const {return state_.st;}
    std::uint64_t context2Offset() const {return state_.offset2;}
    std::uint64_t context1Tex0() const {return state_.tex0;}
    std::uint64_t context2Tex0() const {return state_.tex02;}
    std::uint32_t pixel(std::uint32_t base,std::uint32_t width,std::uint32_t x,std::uint32_t y) const {
        const auto address=address32(base,width,x,y);
        return std::uint32_t(memory_[address])|(std::uint32_t(memory_[(address+1)%Size])<<8)|
            (std::uint32_t(memory_[(address+2)%Size])<<16)|(std::uint32_t(memory_[(address+3)%Size])<<24);
    }
    std::uint16_t pixel16(std::uint32_t base,std::uint32_t width,std::uint32_t x,std::uint32_t y) const {
        const auto address=StorylandPs2GsPsmct16::address(base,width,x,y);
        return std::uint16_t(std::uint16_t(memory_[address]) |
                             (std::uint16_t(memory_[(address+1)%Size])<<8));
    }
    bool copyFramebuffer(std::uint32_t width,std::uint32_t height,std::vector<std::uint32_t>& pixels) const {
        const auto pages=std::uint32_t((state_.frame>>16)&63u);
        if(((state_.frame>>24)&63u)!=0 || !pages||!width||!height||width>2048||height>2048||width>pages*64u)return false;
        const auto base=std::uint32_t(state_.frame&0x1ffu)*32u;
        std::vector<std::uint32_t> result(std::size_t(width)*height);
        for(std::uint32_t y=0;y<height;++y)
            for(std::uint32_t x=0;x<width;++x)
                result[std::size_t(y)*width+x]=pixel(base,pages,x,y);
        pixels=std::move(result);return true;
    }
    bool consume(const std::vector<StorylandPs2GifEvent>& events) {
        State next=state_;
        std::unordered_map<std::uint32_t,std::uint32_t> writes;
        const auto readWord=[&](std::uint32_t address) {
            auto it=writes.find(address);
            if(it!=writes.end())return it->second;
            return std::uint32_t(memory_[address])|(std::uint32_t(memory_[(address+1)%Size])<<8)|
                (std::uint32_t(memory_[(address+2)%Size])<<16)|(std::uint32_t(memory_[(address+3)%Size])<<24);
        };
        const auto selectPrimitive=[&]() {
            return (next.primRegister&7u)|((next.usePrimAttributes?next.primRegister:next.prmode)&0x7f8u);
        };
        const auto supportedPrimitive=[&](std::uint64_t prim) {
            if((prim&0x6a0u)!=0)return false;
            if((prim&0x10u) && !(prim&0x100u))return false;
            return true;
        };
        for(const auto& event:events) {
            if(event.kind==StorylandPs2GifEvent::Kind::PacketEnd)continue;
            const bool hardwareRegister=event.kind==StorylandPs2GifEvent::Kind::Register && event.descriptor==0x54;
            if(event.kind==StorylandPs2GifEvent::Kind::Register && !hardwareRegister) {
                switch(event.descriptor) {
                case 0x00:
                    if((event.low&7u)!=0 && (event.low&7u)!=3u &&
                       (event.low&7u)!=4u && (event.low&7u)!=5u && (event.low&7u)!=6u)
                        return fail("GS primitive type is not implemented.");
                    next.primRegister=event.low&0x7ffu;
                    next.prim=selectPrimitive();
                    if(!supportedPrimitive(next.prim))
                        return fail("GS primitive attributes require unsupported rendering.");
                    next.vertexCount=0;break;
                case 0x01: next.rgba=std::uint32_t(event.low);break;
                case 0x02: next.st=event.low;break;
                case 0x03: next.u=std::int32_t(event.low&0x3fffu);next.v=std::int32_t((event.low>>16)&0x3fffu);break;
                case 0x06: next.tex0=event.low;break;
                case 0x07: next.tex02=event.low;break;
                case 0x08: next.clamp=event.low;break;
                case 0x09: next.clamp2=event.low;break;
                case 0x0a: next.fog=event.low&0xff00000000000000ULL;break;
                case 0x0f: break; // NOP
                case 0x14:
                    next.tex1=event.low;
                    break;
                case 0x15: next.tex12=event.low;break;
                case 0x16: {
                    constexpr std::uint64_t fields=(63ULL<<20)|(~0ULL<<37);
                    next.tex0=(next.tex0&~fields)|(event.low&fields);
                    break;
                }
                case 0x17: {
                    constexpr std::uint64_t fields=(63ULL<<20)|(~0ULL<<37);
                    next.tex02=(next.tex02&~fields)|(event.low&fields);
                    break;
                }
                case 0x18: next.offset=event.low;break;
                case 0x19: next.offset2=event.low&0x0000ffff0000ffffULL;break;
                case 0x1a:
                    next.usePrimAttributes=(event.low&1u)!=0;
                    next.prim=selectPrimitive();
                    if(!supportedPrimitive(next.prim))
                        return fail("GS primitive attributes require unsupported rendering.");
                    break;
                case 0x1b:
                    next.prmode=event.low&0x7f8u;
                    next.prim=selectPrimitive();
                    if(!supportedPrimitive(next.prim))
                        return fail("GS primitive attributes require unsupported rendering.");
                    break;
                case 0x1c: next.texclut=event.low;break;
                case 0x22:
                    if((event.low&3u)==1u)return fail("Reserved GS scan mask mode.");
                    next.scanMask=std::uint8_t(event.low&3u);break;
                case 0x34: next.miptbp11=event.low;break;
                case 0x35: next.miptbp12=event.low;break;
                case 0x36: next.miptbp21=event.low;break;
                case 0x37: next.miptbp22=event.low;break;
                case 0x3b: next.texa=event.low;break;
                case 0x3d: next.fogColor=event.low&0xffffffu;break;
                case 0x3f: break; // The synchronous renderer has no texture page cache.
                case 0x40: next.scissor=event.low;break;
                case 0x41: next.scissor2=event.low;break;
                case 0x42:
                    if(((event.low&3u)==3u)||(((event.low>>2)&3u)==3u)||
                       (((event.low>>4)&3u)==3u)||(((event.low>>6)&3u)==3u))
                        return fail("Reserved GS blend selector.");
                    next.alpha=event.low;break;
                case 0x43: next.alpha2=event.low;break;
                case 0x44: next.dimx=event.low;break;
                case 0x45: next.dither=(event.low&1u)!=0;break;
                case 0x46: next.colorClamp=(event.low&1u)!=0;break;
                case 0x47: next.test=event.low;break;
                case 0x48: next.test2=event.low;break;
                case 0x49: next.pixelAlphaBlend=(event.low&1u)!=0;break;
                case 0x4a: next.forceAlphaBit=(event.low&1u)!=0;break;
                case 0x4b: next.fba2=event.low&1u;break;
                case 0x4c: next.frame=event.low;break;
                case 0x4d: next.frame2=event.low;break;
                case 0x4e: next.zbuf=event.low;next.depthReady=true;break;
                case 0x4f: next.zbuf2=event.low;break;
                case 0x05: case 0x0d: {
                    if(event.descriptor==0x0d) {
                        // XYZ3 advances the vertex queue but does not issue a
                        // drawing kick, including when a primitive completes.
                        const auto saveVertex=[&](unsigned slot) {
                            next.x[slot]=int(event.low&0xffffu)-int(next.offset&0xffffu);
                            next.y[slot]=int((event.low>>16)&0xffffu)-int((next.offset>>32)&0xffffu);
                            next.us[slot]=next.u;next.vs[slot]=next.v;
                            next.zs[slot]=std::uint32_t(event.low>>32);next.colors[slot]=next.rgba;
                        };
                        const auto type=next.prim&7u;
                        if(type==6) {
                            if(next.vertexCount==0) {saveVertex(0);next.vertexCount=1;}
                            else next.vertexCount=0;
                        } else if(type==3 || type==4 || type==5) {
                            if(next.vertexCount<2) saveVertex(next.vertexCount++);
                            else if(type==3) next.vertexCount=0;
                            else if(type==4) {
                                next.x[0]=next.x[1];next.y[0]=next.y[1];
                                next.us[0]=next.us[1];next.vs[0]=next.vs[1];
                                next.zs[0]=next.zs[1];next.colors[0]=next.colors[1];
                                saveVertex(1);
                            } else saveVertex(1);
                        }
                        break;
                    }
                    if(!next.depthReady || ((next.frame>>16)&63u)==0 ||
                       ((next.frame>>24)&63u)!=0 || ((next.zbuf>>24)&15u)!=0)
                        return fail("GS primitive requires a valid PSMCT32 framebuffer and PSMZ32 depth buffer.");
                    const int x=int(event.low&0xffffu)-int(next.offset&0xffffu);
                    const int y=int((event.low>>16)&0xffffu)-int((next.offset>>32)&0xffffu);
                    // GS XYZ positions have four fractional bits. Keep that
                    // precision through edge evaluation instead of rounding
                    // vertices before the primitive has been assembled.
                    const int px=x,py=y;
                    const int left=int(next.scissor&0x7ffu),right=int((next.scissor>>16)&0x7ffu);
                    const int top=int((next.scissor>>32)&0x7ffu),bottom=int((next.scissor>>48)&0x7ffu);
                    StorylandPs2GsTexture32 texture;
                    const unsigned magFilter=unsigned((next.tex1>>5)&1u);
                    const unsigned minFilter=unsigned((next.tex1>>6)&7u);
                    if((next.prim&0x10u) &&
                       ((((next.tex0>>35)&3u)>1u) || minFilter>1u ||
                        minFilter!=magFilter ||
                        !texture.configure(next.tex0,next.clamp,magFilter!=0)))
                        return fail("GS texture requires direct colour, matching nearest or linear filters, and modulate/decal mode.");
                    const std::uint32_t vertexZ=std::uint32_t(event.low>>32);
                    const auto emit=[&](int dx,int dy,std::uint32_t z,std::uint32_t color,int u=0,int v=0) {
                        if(dx<left||dx>right||dy<top||dy>bottom||dx<0||dy<0)return;
                        if(next.scanMask==2u && !(dy&1))return;
                        if(next.scanMask==3u && (dy&1))return;
                        const auto base=std::uint32_t(next.frame&0x1ffu)*32u;
                        const auto pages=std::uint32_t((next.frame>>16)&63u);
                        const auto address=address32(base,pages,std::uint32_t(dx),std::uint32_t(dy));
                        const auto mask=std::uint32_t(next.frame>>32);
                        const auto oldColor=readWord(address);
                        auto value=color;
                        if(next.prim&0x10u) {
                            std::uint32_t sampled=0;
                            texture.sample(u,v,[&](auto textureBase,auto textureWidth,auto tx,auto ty) {
                                const auto format=texture.format();
                                if(format==0)return readWord(address32(textureBase,textureWidth,tx,ty));
                                const auto alpha0=std::uint32_t(next.texa&255u);
                                const bool transparentBlack=((next.texa>>15)&1u)!=0;
                                if(format==1) {
                                    const auto rgb=readWord(address32(textureBase,textureWidth,tx,ty))&0xffffffu;
                                    return rgb|((transparentBlack&&!rgb?0u:alpha0)<<24);
                                }
                                const auto halfAddress=StorylandPs2GsPsmct16::address(textureBase,textureWidth,tx,ty);
                                const auto packed=(readWord(halfAddress&~3u)>>((halfAddress&2u)*8u))&0xffffu;
                                const auto red=(packed&31u)<<3;
                                const auto green=((packed>>5)&31u)<<3;
                                const auto blue=((packed>>10)&31u)<<3;
                                const auto rgb=red|(green<<8)|(blue<<16);
                                const auto alpha=(packed&0x8000u)?std::uint32_t((next.texa>>32)&255u)
                                    :(transparentBlack&&!rgb?0u:alpha0);
                                return rgb|(alpha<<24);
                            },sampled);
                            const bool decal=((next.tex0>>35)&3u)==1u;
                            const bool textureAlpha=((next.tex0>>34)&1u)!=0;
                            value=0;
                            for(unsigned shift=0;shift<32;shift+=8) {
                                const auto vertex=(color>>shift)&255u;
                                const auto texel=(sampled>>shift)&255u;
                                unsigned component;
                                if(shift==24 && !textureAlpha)component=vertex;
                                else if(decal)component=texel;
                                else component=std::min(255u,(vertex*texel)>>7);
                                value|=component<<shift;
                            }
                        }
                        const auto alpha=value>>24,ref=std::uint32_t((next.test>>4)&255u);
                        bool alphaPass=true;
                        if(next.test&1u) {
                            switch((next.test>>1)&7u) {
                            case 0:alphaPass=false;break;case 1:break;case 2:alphaPass=alpha<ref;break;
                            case 3:alphaPass=alpha<=ref;break;case 4:alphaPass=alpha==ref;break;
                            case 5:alphaPass=alpha>=ref;break;case 6:alphaPass=alpha>ref;break;
                            default:alphaPass=alpha!=ref;break;
                            }
                        }
                        if((next.test&(1u<<14)) && (((oldColor>>31)&1u)!=((next.test>>15)&1u)))return;
                        const auto zaddress=address32(std::uint32_t(next.zbuf&0x1ffu)*32u,pages,
                            std::uint32_t(dx),std::uint32_t(dy))^(24u*256u);
                        const auto oldZ=readWord(zaddress);
                        if(next.test&(1u<<16)) {
                            switch((next.test>>17)&3u) {
                            case 0:return;case 1:break;case 2:if(z<oldZ)return;break;
                            default:if(z<=oldZ)return;break;
                            }
                        }
                        const unsigned failMode=unsigned((next.test>>12)&3u);
                        if(!alphaPass && failMode==0)return;
                        const bool writeColor=alphaPass||failMode==1||failMode==3;
                        const bool writeDepth=(alphaPass||failMode==2)&&!((next.zbuf>>32)&1u);
                        if((next.prim&0x40u) && (!next.pixelAlphaBlend || (value&0x80000000u))) {
                            const auto selectColor=[&](unsigned sel,unsigned shift) {
                                return sel==0?int((value>>shift)&255u):sel==1?int((oldColor>>shift)&255u):0;
                            };
                            const unsigned a=next.alpha&3u,b=(next.alpha>>2)&3u,c=(next.alpha>>4)&3u,d=(next.alpha>>6)&3u;
                            const int factor=c==0?int(value>>24):c==1?int(oldColor>>24):int((next.alpha>>32)&255u);
                            std::uint32_t blended=value&0xff000000u;
                            for(unsigned shift=0;shift<24;shift+=8) {
                                const int product=(selectColor(a,shift)-selectColor(b,shift))*factor;
                                const int scaled=product>=0?product/128:-((-product+127)/128);
                                const int n=scaled+selectColor(d,shift);
                                blended|=std::uint32_t(next.colorClamp?std::clamp(n,0,255):(n&255))<<shift;
                            }
                            value=blended;
                        }
                        if(next.forceAlphaBit)value|=0x80000000u;
                        const auto effectiveMask=mask|(!alphaPass&&failMode==3?0xff000000u:0u);
                        if(writeColor)writes[address]=(value&~effectiveMask)|(oldColor&effectiveMask);
                        if(writeDepth)writes[zaddress]=z;
                    };
                    const auto type=next.prim&7u;
                    const auto floor16=[](int v) {return v>=0?v/16:-int((unsigned(-v)+15u)/16u);};
                    const auto ceil16=[&](int v) {return -floor16(-v);};
                    if(type==0)emit(floor16(px),floor16(py),vertexZ,next.rgba,next.u,next.v);
                    else if(type==6 && next.vertexCount==0) {
                        next.x[0]=px;next.y[0]=py;next.vertexCount=1;
                        next.us[0]=next.u;next.vs[0]=next.v;
                    } else if(type==6) {
                        const int minX=std::max(left,ceil16(std::min(next.x[0],px)-8));
                        const int maxX=std::min(right+1,ceil16(std::max(next.x[0],px)-8));
                        const int minY=std::max(top,ceil16(std::min(next.y[0],py)-8));
                        const int maxY=std::min(bottom+1,ceil16(std::max(next.y[0],py)-8));
                        for(int yy=std::max(0,minY);yy<maxY;++yy)
                            for(int xx=std::max(0,minX);xx<maxX;++xx) {
                                int u=0,v=0;
                                if(next.prim&0x10u) {
                                    u=next.us[0]+int((std::int64_t(16*xx+8-next.x[0])*
                                        (next.u-next.us[0]))/(px-next.x[0]));
                                    v=next.vs[0]+int((std::int64_t(16*yy+8-next.y[0])*
                                        (next.v-next.vs[0]))/(py-next.y[0]));
                                }
                                emit(xx,yy,vertexZ,next.rgba,u,v);
                            }
                        next.vertexCount=0;
                    } else if(next.vertexCount<2) {
                        next.x[next.vertexCount]=px;next.y[next.vertexCount]=py;
                        next.us[next.vertexCount]=next.u;next.vs[next.vertexCount]=next.v;
                        next.zs[next.vertexCount]=vertexZ;next.colors[next.vertexCount]=next.rgba;
                        ++next.vertexCount;
                    } else {
                        const int x0=next.x[0],y0=next.y[0],x1=next.x[1],y1=next.y[1];
                        const auto edge=[](int ax,int ay,int bx,int by,int qx,int qy)->std::int64_t {
                            return std::int64_t(qx-ax)*(by-ay)-std::int64_t(qy-ay)*(bx-ax);
                        };
                        const auto signedArea=edge(x0,y0,x1,y1,px,py);
                        if(signedArea!=0) {
                            const bool reverse=signedArea<0;
                            const auto inside=[&](int ax,int ay,int bx,int by,int qx,int qy) {
                                if(reverse){std::swap(ax,bx);std::swap(ay,by);}
                                const auto e=edge(ax,ay,bx,by,qx,qy);
                                return e>0 || (e==0 && (by<ay || (by==ay && bx>ax)));
                            };
                            const int minX=std::max({0,left,floor16(std::min({x0,x1,px}))});
                            const int maxX=std::min(right,floor16(std::max({x0,x1,px})));
                            const int minY=std::max({0,top,floor16(std::min({y0,y1,py}))});
                            const int maxY=std::min(bottom,floor16(std::max({y0,y1,py})));
                            const auto area=reverse?-signedArea:signedArea;
                            for(int yy=minY;yy<=maxY;++yy)
                                for(int xx=minX;xx<=maxX;++xx)
                                    if(inside(x1,y1,px,py,16*xx+8,16*yy+8) &&
                                       inside(px,py,x0,y0,16*xx+8,16*yy+8) &&
                                       inside(x0,y0,x1,y1,16*xx+8,16*yy+8)) {
                                        auto a=edge(x1,y1,px,py,16*xx+8,16*yy+8);
                                        auto b=edge(px,py,x0,y0,16*xx+8,16*yy+8);
                                        auto c=edge(x0,y0,x1,y1,16*xx+8,16*yy+8);
                                        if(reverse){a=-a;b=-b;c=-c;}
                                        const int u=int((a*next.us[0]+b*next.us[1]+c*next.u)/area);
                                        const int v=int((a*next.vs[0]+b*next.vs[1]+c*next.v)/area);
                                        // A 16-bit 12.4 triangle can have an edge
                                        // area larger than a signed 32-bit value;
                                        // multiplying it by 32-bit depth can exceed
                                        // int64. Use wide floating-point accumulation.
                                        const double zValue=(double(a)*next.zs[0]+double(b)*next.zs[1]+
                                            double(c)*vertexZ)/double(area);
                                        const auto z=std::uint32_t(std::clamp(zValue,0.0,4294967295.0));
                                        std::uint32_t color=next.rgba;
                                        if(next.prim&8u) {
                                            color=0;
                                            for(unsigned shift=0;shift<32;shift+=8) {
                                                const auto component=(a*((next.colors[0]>>shift)&255u)+
                                                    b*((next.colors[1]>>shift)&255u)+
                                                    c*((next.rgba>>shift)&255u))/area;
                                                color|=std::uint32_t(component)<<shift;
                                            }
                                        }
                                        emit(xx,yy,z,color,u,v);
                                    }
                        }
                        if(type==3)next.vertexCount=0;
                        else if(type==4) {
                            next.x[0]=next.x[1];next.y[0]=next.y[1];
                            next.us[0]=next.us[1];next.vs[0]=next.vs[1];
                            next.zs[0]=next.zs[1];next.colors[0]=next.colors[1];
                            next.x[1]=px;next.y[1]=py;
                            next.us[1]=next.u;next.vs[1]=next.v;next.zs[1]=vertexZ;next.colors[1]=next.rgba;
                        } else {next.x[1]=px;next.y[1]=py;next.us[1]=next.u;next.vs[1]=next.v;next.zs[1]=vertexZ;next.colors[1]=next.rgba;}
                    }
                    break;
                }
                case 0x50: next.bitblt=event.low; break;
                case 0x51: next.position=event.low; break;
                case 0x52: next.region=event.low; break;
                case 0x53:
                    if((event.low&3u)!=0 && (event.low&3u)!=3u)
                        return fail("GS transfer direction is not implemented.");
                    next.active=(event.low&3u)==0;
                    next.cursor=0;
                    next.partialPixel=0;next.partialBytes=0;
                    break;
                default: return fail("GS register or primitive is not implemented.");
                }
            } else if(event.kind==StorylandPs2GifEvent::Kind::Image || hardwareRegister) {
                if(!next.active) {
                    if(hardwareRegister)continue;
                    return fail("GS image transfer is not active.");
                }
                if((((next.bitblt>>56)&63u)>2) || ((next.bitblt>>48)&63u)==0 ||
                   (next.region&0xfffu)==0 || ((next.region>>32)&0xfffu)==0)
                    return fail("GS transfer requires a valid PSMCT32, PSMCT24 or PSMCT16 destination and rectangle.");
                const std::uint32_t width=std::uint32_t(next.region&0xfffu);
                const std::uint32_t height=std::uint32_t((next.region>>32)&0xfffu);
                const std::uint32_t count=width*height;
                const std::uint32_t base=std::uint32_t((next.bitblt>>32)&0x3fffu);
                const std::uint32_t pages=std::uint32_t((next.bitblt>>48)&63u);
                const std::uint32_t x=std::uint32_t((next.position>>32)&0x7ffu);
                const std::uint32_t y=std::uint32_t((next.position>>48)&0x7ffu);
                const std::uint32_t pixels[]={std::uint32_t(event.low),std::uint32_t(event.low>>32),
                    std::uint32_t(event.high),std::uint32_t(event.high>>32)};
                const auto format=(next.bitblt>>56)&63u;
                if(format==1) {
                    // 24-bit pixels are packed continuously in the incoming
                    // stream and can straddle two 128-bit IMAGE transfers.
                    const unsigned incomingBytes=hardwareRegister?8u:16u;
                    for(unsigned i=0;i<incomingBytes && next.cursor<count;++i) {
                        const auto word=i<8?event.low:event.high;
                        const auto byte=std::uint32_t((word>>(8u*(i&7u)))&0xffu);
                        next.partialPixel|=byte<<(8u*next.partialBytes);
                        if(++next.partialBytes==3) {
                            const auto px=(x+next.cursor%width)&0x7ffu;
                            const auto py=(y+next.cursor/width)&0x7ffu;
                            const auto address=address32(base,pages,px,py);
                            writes[address]=(readWord(address)&0xff000000u)|next.partialPixel;
                            ++next.cursor;
                            next.partialPixel=0;next.partialBytes=0;
                        }
                    }
                    if(next.cursor==count)next.active=false;
                    continue;
                }
                const bool is16=format==2;
                const unsigned pixelsPerWrite=(is16?8u:4u)/(hardwareRegister?2u:1u);
                for(unsigned i=0;i<pixelsPerWrite&&next.cursor<count;++i,++next.cursor) {
                    const auto px=(x+next.cursor%width)&0x7ffu;
                    const auto py=(y+next.cursor/width)&0x7ffu;
                    if(is16) {
                        const auto address=StorylandPs2GsPsmct16::address(base,pages,px,py);
                        const auto wordAddress=address&~3u;
                        const unsigned shift=(address&2u)*8u;
                        const auto value=std::uint32_t(StorylandPs2GsPsmct16::imagePixel(event.low,event.high,i));
                        writes[wordAddress]=(readWord(wordAddress)&~(0xffffu<<shift))|(value<<shift);
                    } else writes[address32(base,pages,px,py)]=pixels[i];
                }
                if(next.cursor==count)next.active=false;
            } else return fail("Unsupported GIF event.");
        }
        for(const auto& write:writes)
            for(unsigned i=0;i<4;++i)memory_[(write.first+i)%Size]=std::uint8_t(write.second>>(8*i));
        state_=next;error_.clear();return true;
    }
private:
    struct State {
        std::uint64_t bitblt=0,position=0,region=0,prim=0,primRegister=0,prmode=0,frame=0,offset=0,offset2=0,scissor=0,tex0=0,texa=0,clamp=0,test=0,alpha=0,zbuf=0,fog=0,fogColor=0,st=0;
        std::uint64_t tex1=0,texclut=0,miptbp11=0,miptbp21=0,dimx=0;
        // Context 2 register state is retained, but selecting it for drawing
        // remains unsupported until its rendering path is implemented.
        std::uint64_t tex02=0,clamp2=0,tex12=0,miptbp12=0,miptbp22=0,scissor2=0,alpha2=0,test2=0,frame2=0,zbuf2=0,fba2=0;
        std::uint32_t cursor=0,rgba=0,partialPixel=0;
        int x[2]{},y[2]{};
        int u=0,v=0,us[2]{},vs[2]{};
        std::uint32_t zs[2]{},colors[2]{};
        unsigned vertexCount=0,partialBytes=0;
        std::uint8_t scanMask=0;
        // Preserve the existing PRIM-selected startup default; the hardware
        // reset value of PRMODECONT has not been established by this backend.
        bool active=false,depthReady=false,colorClamp=false,usePrimAttributes=true;
        bool dither=false,pixelAlphaBlend=false,forceAlphaBit=false;
    };
    static std::uint32_t address32(std::uint32_t base,std::uint32_t width,std::uint32_t x,std::uint32_t y) {
        static constexpr std::uint8_t block[4][8]={
            {0,1,4,5,16,17,20,21},{2,3,6,7,18,19,22,23},
            {8,9,12,13,24,25,28,29},{10,11,14,15,26,27,30,31}};
        static constexpr std::uint8_t column[8][8]={
            {0,1,4,5,8,9,12,13},{2,3,6,7,10,11,14,15},
            {16,17,20,21,24,25,28,29},{18,19,22,23,26,27,30,31},
            {32,33,36,37,40,41,44,45},{34,35,38,39,42,43,46,47},
            {48,49,52,53,56,57,60,61},{50,51,54,55,58,59,62,63}};
        const auto page=(base>>5)+(y>>5)*width+(x>>6);
        const auto b=(base&31u)+block[(y>>3)&3u][(x>>3)&7u];
        return ((page<<13)+((b>>5)<<13)+(b&31u)*256u+column[y&7u][x&7u]*4u)%Size;
    }
    bool fail(const char* reason) {error_=reason;return false;}
    std::vector<std::uint8_t> memory_;
    State state_{};
    std::string error_;
};
