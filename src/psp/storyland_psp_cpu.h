#pragma once

#include "src/psp/storyland_psp_bus.h"
#include "src/psp/storyland_psp_vfpu_dot.h"
#include "src/psp/storyland_psp_vfpu_sine.h"
#include "src/psp/storyland_psp_vfpu_sqrt.h"
#include "src/psp/storyland_psp_vfpu_rsqrt.h"
#include "src/psp/storyland_psp_vfpu_asin.h"
#include "src/psp/storyland_psp_vfpu_logexp.h"
#include "src/psp/storyland_psp_vfpu_reciprocal.h"
#include <array>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>

// Independent Allegrex integer interpreter foundation. Device exceptions,
// PSP firmware and COP0 are deliberately not synthesized. COP1 supports a
// subset of single-precision operations; VFPU support includes scalar and
// quad data transfers, full-matrix identity and unprefixed vector arithmetic. Prefixes,
// VFPU exceptions, the PSP-1000 partial-quad FPU corruption erratum, and cache
// policy effects of vector stores are not emulated.
class StorylandPspCpu {
public:
    static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559,
                  "PSP floating-point support requires IEEE-754 binary32");
    std::array<std::uint32_t,32> gpr{};
    std::array<std::uint32_t,32> fpr{};
    // Scalar register encoding is the index; vector views must resolve into
    // this same array when vector instructions are added.
    std::array<std::uint32_t,128> vfpu{};
    std::uint32_t fcr31=0;
    std::uint32_t vfpuCondition=0;
    std::uint32_t sourcePrefix=0;
    bool sourcePrefixPending=false;
    std::uint32_t targetPrefix=0;
    bool targetPrefixPending=false;
    std::uint32_t pc=0,hi=0,lo=0;
    std::uint64_t instructions=0;
    bool halted=false;
    std::string error;

    void reset(std::uint32_t entry) {
        gpr.fill(0);fpr.fill(0);vfpu.fill(0);fcr31=0;vfpuCondition=0;sourcePrefix=0;sourcePrefixPending=false;targetPrefix=0;targetPrefixPending=false;pc=entry;nextPc_=entry+4;hi=lo=0;instructions=0;
        halted=false;delay_=false;error.clear();
    }

    void returnFromHostFunction(std::uint32_t result) {
        gpr[2]=result;
        pc=gpr[31];
        nextPc_=pc+4;
        delay_=false;
    }

    bool step(StorylandPspBus& bus) {
        if(halted)return false;
        gpr[0]=0;
        const auto address=pc;
        std::uint32_t word=0;
        if(!bus.read32(address,word))return fail(address,"instruction fetch unavailable");
        const bool inDelay=delay_;
        pc=nextPc_;nextPc_+=4;delay_=false;
        const unsigned op=word>>26,rs=(word>>21)&31u,rt=(word>>16)&31u;
        const unsigned rd=(word>>11)&31u,sa=(word>>6)&31u,fn=word&63u;
        const auto immediate=std::int32_t(std::int16_t(word));
        const auto memAddress=gpr[rs]+std::uint32_t(immediate);
        const bool prefixedDot=(word&0xff800000u)==0x64800000u;
        const bool prefixedCompare=(word&0xff800000u)==0x6c000000u;
        const bool prefixedMove=(word&0xffff0000u)==0xd0000000u;
        const bool prefixedConditionalMove=(word&0xfff00000u)==0xd2a00000u;
        const bool prefixConsumer=op==0x18u||op==0x19u||op==0x1bu||op==0x34u||op==0x3cu;
        if (targetPrefixPending && prefixConsumer && !prefixedDot && !prefixedCompare &&
            (word & 0xff808080u) != 0x60000000u)
            return fail(address, "This VFPU instruction with a target prefix is not implemented");
        if(sourcePrefixPending&&prefixConsumer&&!prefixedDot&&!prefixedCompare&&!prefixedMove&&!prefixedConditionalMove)
            return fail(address,"This VFPU instruction with a source prefix is not implemented");
        const auto applyPrefix=[](std::array<std::uint32_t,4>& lanes,unsigned count,std::uint32_t prefix) {
            constexpr std::uint32_t constants[]={0u,0x3f800000u,0x40000000u,0x3f000000u,
                0x40400000u,0x3eaaaaabu,0x3e800000u,0x3e2aaaabu};
            const auto original=lanes;
            for(unsigned lane=0;lane<count;++lane) {
                const auto selector=(prefix>>(2u*lane))&3u;
                const bool absolute=(prefix&(1u<<(8u+lane)))!=0;
                const bool constant=(prefix&(1u<<(12u+lane)))!=0;
                const bool negate=(prefix&(1u<<(16u+lane)))!=0;
                auto value=constant?constants[selector+(absolute?4u:0u)]:(selector<count?original[selector]:0u);
                if(absolute&&!constant)value&=0x7fffffffu;
                if(negate)value^=0x80000000u;
                lanes[lane]=value;
            }
        };
        const auto put=[&](unsigned reg,std::uint32_t value){if(reg)gpr[reg]=value;};
        const auto branch=[&](bool taken,bool likely=false) {
            if(inDelay)return false;
            if(likely&&!taken){pc=nextPc_;nextPc_+=4;return true;}
            delay_=true;
            if(taken)nextPc_=address+4u+(std::uint32_t(immediate)<<2);
            return true;
        };
        const auto jump=[&](std::uint32_t target) {
            if(inDelay)return false;
            delay_=true;nextPc_=target;return true;
        };
        const auto arithmeticRight=[](std::uint32_t value,unsigned amount) {
            if(!amount)return value;
            const auto shifted=value>>amount;
            return (value&0x80000000u)?shifted | (~std::uint32_t(0)<<(32u-amount)):shifted;
        };
        const auto rotateRight=[](std::uint32_t value,unsigned amount) {
            return amount?(value>>amount)|(value<<(32u-amount)):value;
        };
        bool supported=true;
        if(op==0) {
            switch(fn) {
            case 0x00:put(rd,gpr[rt]<<sa);break;
            case 0x02:put(rd,(rs&1u)?rotateRight(gpr[rt],sa):gpr[rt]>>sa);break;
            case 0x03:put(rd,arithmeticRight(gpr[rt],sa));break;
            case 0x04:put(rd,gpr[rt]<<(gpr[rs]&31u));break;
            case 0x06:put(rd,(sa&1u)?rotateRight(gpr[rt],gpr[rs]&31u):gpr[rt]>>(gpr[rs]&31u));break;
            case 0x07:put(rd,arithmeticRight(gpr[rt],gpr[rs]&31u));break;
            case 0x08:if(rt||rd||sa)supported=false;else supported=jump(gpr[rs]);break;
            case 0x09:if(rt||sa||inDelay)supported=false;else {const auto target=gpr[rs];put(rd,address+8u);supported=jump(target);}break;
            case 0x0a:if(sa)supported=false;else if(!gpr[rt])put(rd,gpr[rs]);break;
            case 0x0b:if(sa)supported=false;else if(gpr[rt])put(rd,gpr[rs]);break;
            case 0x0f:if(rs||rt||rd)supported=false;break; // Single-thread order; no timing model.
            case 0x10:if(rs||rt||sa)supported=false;else put(rd,hi);break;
            case 0x11:if(rt||rd||sa)supported=false;else hi=gpr[rs];break;
            case 0x12:if(rs||rt||sa)supported=false;else put(rd,lo);break;
            case 0x13:if(rt||rd||sa)supported=false;else lo=gpr[rs];break;
            case 0x16: case 0x17: {
                if(rt||sa){supported=false;break;}
                std::uint32_t value=fn==0x16?gpr[rs]:~gpr[rs];unsigned n=0;
                while(n<32 && !(value&0x80000000u)){value<<=1;++n;}put(rd,n);break;
            }
            case 0x18: case 0x19: {
                if(rd||sa){supported=false;break;}
                const std::uint64_t product=fn==0x18?
                    std::uint64_t(std::int64_t(std::int32_t(gpr[rs]))*std::int64_t(std::int32_t(gpr[rt]))):
                    std::uint64_t(gpr[rs])*gpr[rt];
                lo=std::uint32_t(product);hi=std::uint32_t(product>>32);break;
            }
            case 0x1a: case 0x1b: {
                if(rd||sa){supported=false;break;}
                if(fn==0x1a) {
                    const auto a=std::int32_t(gpr[rs]),b=std::int32_t(gpr[rt]);
                    if(!b)return fail(address,"division by zero result is not implemented");
                    else if(a==std::numeric_limits<std::int32_t>::min()&&b==-1){lo=0x80000000u;hi=0;}
                    else {lo=std::uint32_t(a/b);hi=std::uint32_t(a%b);}
                } else {
                    const auto a=gpr[rs],b=gpr[rt];
                    if(!b)return fail(address,"division by zero result is not implemented");
                    lo=a/b;hi=a%b;
                }
                break;
            }
            case 0x1c: case 0x1d: case 0x2e: case 0x2f: {
                if(rd||sa){supported=false;break;}
                const bool signedProduct=fn==0x1c||fn==0x2e;
                const std::uint64_t product=signedProduct?
                    std::uint64_t(std::int64_t(std::int32_t(gpr[rs]))*
                                  std::int64_t(std::int32_t(gpr[rt]))):
                    std::uint64_t(gpr[rs])*std::uint64_t(gpr[rt]);
                const std::uint64_t accumulator=(std::uint64_t(hi)<<32)|lo;
                const std::uint64_t result=(fn==0x2e||fn==0x2f)?
                    accumulator-product:accumulator+product;
                hi=std::uint32_t(result>>32);
                lo=std::uint32_t(result);
                break;
            }
            case 0x20: case 0x22: {
                if(sa){supported=false;break;}
                const auto a=std::int64_t(std::int32_t(gpr[rs])),b=std::int64_t(std::int32_t(gpr[rt]));
                const auto result=fn==0x20?a+b:a-b;
                if(result<std::numeric_limits<std::int32_t>::min()||result>std::numeric_limits<std::int32_t>::max())
                    return fail(address,"arithmetic overflow exception is not implemented");
                put(rd,std::uint32_t(result));break;
            }
            case 0x21:if(sa)supported=false;else put(rd,gpr[rs]+gpr[rt]);break;
            case 0x23:if(sa)supported=false;else put(rd,gpr[rs]-gpr[rt]);break;
            case 0x24:if(sa)supported=false;else put(rd,gpr[rs]&gpr[rt]);break;
            case 0x25:if(sa)supported=false;else put(rd,gpr[rs]|gpr[rt]);break;
            case 0x26:if(sa)supported=false;else put(rd,gpr[rs]^gpr[rt]);break;
            case 0x27:if(sa)supported=false;else put(rd,~(gpr[rs]|gpr[rt]));break;
            case 0x2a:if(sa)supported=false;else put(rd,std::int32_t(gpr[rs])<std::int32_t(gpr[rt]));break;
            case 0x2b:if(sa)supported=false;else put(rd,gpr[rs]<gpr[rt]);break;
            case 0x2c:if(sa)supported=false;else put(rd,std::int32_t(gpr[rs])>std::int32_t(gpr[rt])?gpr[rs]:gpr[rt]);break;
            case 0x2d:if(sa)supported=false;else put(rd,std::int32_t(gpr[rs])<std::int32_t(gpr[rt])?gpr[rs]:gpr[rt]);break;
            default:supported=false;break;
            }
        } else switch(op) {
        case 0x01: {
            const bool negative=std::int32_t(gpr[rs])<0;
            if(rt==0||rt==1||rt==2||rt==3||rt==16||rt==17||rt==18||rt==19) {
                const bool taken=(rt&1u)?!negative:negative;
                if(inDelay){supported=false;break;}
                if(rt&16u)put(31,address+8u);
                supported=branch(taken,(rt&2u)!=0);
            } else supported=false;
            break;
        }
        case 0x02:case 0x03:
            if(inDelay){supported=false;break;}
            if(op==3)put(31,address+8u);
            supported=jump(((address+4u)&0xf0000000u)|((word&0x03ffffffu)<<2));break;
        case 0x04:supported=branch(gpr[rs]==gpr[rt]);break;
        case 0x05:supported=branch(gpr[rs]!=gpr[rt]);break;
        case 0x06:if(rt)supported=false;else supported=branch(std::int32_t(gpr[rs])<=0);break;
        case 0x07:if(rt)supported=false;else supported=branch(std::int32_t(gpr[rs])>0);break;
        case 0x08: {
            const auto result=std::int64_t(std::int32_t(gpr[rs]))+immediate;
            if(result<std::numeric_limits<std::int32_t>::min()||result>std::numeric_limits<std::int32_t>::max())
                return fail(address,"arithmetic overflow exception is not implemented");
            put(rt,std::uint32_t(result));break;
        }
        case 0x09:put(rt,gpr[rs]+std::uint32_t(immediate));break;
        case 0x0a:put(rt,std::int32_t(gpr[rs])<immediate);break;
        case 0x0b:put(rt,gpr[rs]<std::uint32_t(immediate));break;
        case 0x0c:put(rt,gpr[rs]&std::uint16_t(word));break;
        case 0x0d:put(rt,gpr[rs]|std::uint16_t(word));break;
        case 0x0e:put(rt,gpr[rs]^std::uint16_t(word));break;
        case 0x0f:if(rs)supported=false;else put(rt,std::uint32_t(std::uint16_t(word))<<16);break;
        case 0x11: {
            constexpr std::uint32_t conditionBit=0x00800000u;
            constexpr std::uint32_t flagMask=0x0000007cu;
            constexpr std::uint32_t causeMask=0x0003f000u;
            constexpr std::uint32_t inexactFlag=0x00000004u;
            constexpr std::uint32_t inexactCause=0x00001000u;
            if(rs==0||rs==4) {
                if(word&0x7ffu){supported=false;break;}
                if(rs==0)put(rt,fpr[rd]);else fpr[rd]=gpr[rt];
            } else if(rs==2) {
                if(word&0x7ffu){supported=false;break;}
                if(rd==0)put(rt,0x00003351u);
                else if(rd==31)put(rt,fcr31);
                else supported=false;
            } else if(rs==6) {
                if((word&0x7ffu)||rd!=31){supported=false;break;}
                if(gpr[rt]&~(conditionBit|flagMask|causeMask))
                    return fail(address,"FPU control mode is not implemented");
                fcr31=gpr[rt];
            } else if(rs==8) {
                if(rt>3){supported=false;break;}
                const bool condition=(fcr31&conditionBit)!=0;
                supported=branch((rt&1u)?condition:!condition,(rt&2u)!=0);
            } else if(rs==16) {
                if(fn>=5&&fn<=7) {
                    if(rt){supported=false;break;}
                    const auto bits=fpr[rd];
                    fpr[sa]=fn==5?(bits&0x7fffffffu):fn==7?(bits^0x80000000u):bits;
                    break;
                }
                const auto asFloat=[](std::uint32_t bits) {
                    float value;
                    std::memcpy(&value,&bits,sizeof(value));
                    return value;
                };
                const auto usable=[](float value) {
                    return std::isfinite(value)&&std::fpclassify(value)!=FP_SUBNORMAL;
                };
                const float a=asFloat(fpr[rd]);
                const float b=asFloat(fpr[rt]);
                if((fn>=0x0c&&fn<=0x0f)||fn==0x24) {
                    if(rt){supported=false;break;}
                    if(!usable(a)||std::fegetround()!=FE_TONEAREST)
                        return fail(address,"FPU integer conversion operand or mode is not implemented");
                    std::fenv_t savedEnvironment;
                    if(std::feholdexcept(&savedEnvironment)!=0)
                        return fail(address,"host floating-point environment unavailable");
                    double rounded=0;
                    if(fn==0x0d)rounded=std::trunc(double(a));
                    else if(fn==0x0e)rounded=std::ceil(double(a));
                    else if(fn==0x0f)rounded=std::floor(double(a));
                    else rounded=std::nearbyint(double(a));
                    std::fesetenv(&savedEnvironment);
                    if(rounded<double(std::numeric_limits<std::int32_t>::min())||
                       rounded>double(std::numeric_limits<std::int32_t>::max()))
                        return fail(address,"FPU integer conversion exception is not implemented");
                    fpr[sa]=std::uint32_t(std::int32_t(rounded));
                    fcr31=(fcr31&~causeMask)|
                        ((rounded==double(a))?0u:(inexactFlag|inexactCause));
                } else if(fn>=0x30) {
                    if(sa){supported=false;break;}
                    // Compare raw sign/magnitude values so host denormal
                    // modes cannot change PSP subnormal ordering. NaN
                    // comparisons are modeled only for the bounded case below.
                    const auto nan=[](std::uint32_t bits) {
                        return (bits&0x7fffffffu)>0x7f800000u;
                    };
                    const auto key=[](std::uint32_t bits) {
                        const auto magnitude=std::int64_t(bits&0x7fffffffu);
                        return (bits&0x80000000u)?-magnitude:magnitude;
                    };
                    if(nan(fpr[rd])||nan(fpr[rt])) {
                        // PSP hardware reports C.LT/C.LE false for quiet NaN.
                        // Invalid flags follow signaling-compare semantics;
                        // signaling NaNs and other predicates remain unsupported.
                        const auto quietNan=[](std::uint32_t bits) {
                            return (bits&0x7fc00000u)==0x7fc00000u;
                        };
                        const bool knownNaN=(quietNan(fpr[rd])&&!nan(fpr[rt]))||
                            (quietNan(fpr[rt])&&!nan(fpr[rd]));
                        if((fn!=0x3cu&&fn!=0x3eu)||!knownNaN)return fail(address,"FPU exceptional comparison is not implemented");
                        if(fcr31&0x00000800u)return fail(address,"FPU invalid-operation trap is not implemented");
                        fcr31=(fcr31&~(conditionBit|causeMask))|0x00010040u;
                        break;
                    }
                    const auto left=key(fpr[rd]),right=key(fpr[rt]);
                    const bool condition=((fn&4u)&&left<right)||((fn&2u)&&left==right);
                    fcr31=(fcr31&~(conditionBit|causeMask))|(condition?conditionBit:0u);
                } else if(fn<=4) {
                    if(fn==4&&rt){supported=false;break;}
                    if(fn==2u) {
                        const auto left=fpr[rd],right=fpr[rt];
                        const auto quietNan=[](std::uint32_t bits) {
                            return (bits&0x7fc00000u)==0x7fc00000u;
                        };
                        if((quietNan(left)&&right==0x3f800000u)||
                           (quietNan(right)&&left==0x3f800000u)) {
                            if(fcr31&0x00000800u)return fail(address,"FPU invalid-operation trap is not implemented");
                            // PSP roundmode captures preserve quiet-NaN bits
                            // when multiplied by +1. Invalid flags follow the
                            // PSP NaN multiplication test; one-NaN flag
                            // behavior is inferred, not directly captured.
                            fpr[sa]=quietNan(left)?left:right;
                            fcr31=(fcr31&~causeMask)|0x00010040u;
                            break;
                        }
                    }
                    if(fn==3u&&(fpr[rd]&0x7fffffffu)==0u&&fpr[rt]==0u) {
                        if(fcr31&0x00000800u)
                            return fail(address,"FPU invalid-operation trap is not implemented");
                        // PSP hardware tests report a positive quiet NaN and
                        // invalid-operation flags for ±0 / +0.
                        // https://github.com/hrydgard/pspautotests/blob/master/tests/cpu/fpu/fpu_nan.expected
                        fpr[sa]=0x7fc00000u;
                        fcr31=(fcr31&~causeMask)|0x00010040u;
                        break;
                    }
                    if(fn<=1&&std::fegetround()==FE_TONEAREST) {
                        // Adding or subtracting exact zero preserves a
                        // subnormal's magnitude without rounding.
                        const auto left=fpr[rd],right=fpr[rt];
                        const auto leftMagnitude=left&0x7fffffffu,rightMagnitude=right&0x7fffffffu;
                        const bool leftSubnormal=leftMagnitude>0u&&leftMagnitude<0x00800000u;
                        const bool rightSubnormal=rightMagnitude>0u&&rightMagnitude<0x00800000u;
                        if((leftSubnormal&&rightMagnitude==0u)||(rightSubnormal&&leftMagnitude==0u)) {
                            fpr[sa]=leftSubnormal?left:right^((fn==1u)?0x80000000u:0u);
                            fcr31&=~causeMask;
                            break;
                        }
                        const unsigned leftExponent=(left>>23u)&255u,rightExponent=(right>>23u)&255u;
                        // With a gap over 29 binary exponents, even the
                        // largest subnormal is below half an ulp of the
                        // normal operand. Preserve its rounded bits and
                        // report the discarded nonzero term as inexact.
                        if((leftSubnormal&&rightExponent>29u&&rightExponent<255u)||
                           (rightSubnormal&&leftExponent>29u&&leftExponent<255u)) {
                            fpr[sa]=leftSubnormal?right^((fn==1u)?0x80000000u:0u):left;
                            fcr31=(fcr31&~causeMask)|inexactFlag|inexactCause;
                            break;
                        }
                    }
                    if(fn==2&&std::fegetround()==FE_TONEAREST) {
                        // PSP COP1 keeps gradual underflow with FS clear.
                        // Handle inexact tiny products using integer bits,
                        // independent of the host's denormal mode. The
                        // underflow/inexact FCR31 flags are inferred from
                        // PSP tests of an inexact tiny division result.
                        const auto left=fpr[rd],right=fpr[rt];
                        const unsigned le=(left>>23u)&255u,re=(right>>23u)&255u;
                        const std::uint64_t lm=(left&0x007fffffu)|(le?0x00800000u:0u);
                        const std::uint64_t rm=(right&0x007fffffu)|(re?0x00800000u:0u);
                        if(le!=255u&&re!=255u&&lm&&rm) {
                            const int shift=151-int(le?le:1u)-int(re?re:1u);
                            if(shift>0) {
                                const std::uint64_t product=lm*rm;
                                std::uint64_t rounded=0,remainder=product;
                                std::uint64_t truncated=0;
                                if(shift<64) {
                                    rounded=product>>shift;
                                    truncated=rounded;
                                    remainder=product&((std::uint64_t(1)<<shift)-1u);
                                    const auto midpoint=std::uint64_t(1)<<(shift-1);
                                    if(remainder>midpoint||(remainder==midpoint&&(rounded&1u)))++rounded;
                                }
                                if(remainder&&truncated<0x00800000u&&rounded==0x00800000u)
                                    return fail(address,"FPU underflow rounding boundary is not implemented");
                                if(remainder&&rounded<0x00800000u) {
                                    fpr[sa]=((left^right)&0x80000000u)|std::uint32_t(rounded);
                                    fcr31=(fcr31&~causeMask)|0x0000300cu;
                                    break;
                                }
                            }
                        }
                    }
                    if(!usable(a)||(fn!=4&&!usable(b))||std::fegetround()!=FE_TONEAREST)
                        return fail(address,"FPU arithmetic mode or operand is not implemented");
                    if((fn==3&&b==0.0f)||(fn==4&&a<0.0f))
                        return fail(address,"FPU arithmetic exception is not implemented");
                    // Beyond this exponent gap binary64 may discard the smaller
                    // operand, although binary32 must still report inexact. The
                    // larger operand is then strictly closer than any neighbor.
                    const int exponentA=int((fpr[rd]>>23)&0xffu);
                    const int exponentB=int((fpr[rt]>>23)&0xffu);
                    if(fn<=1&&a!=0.0f&&b!=0.0f&&std::abs(exponentA-exponentB)>29) {
                        if(exponentA>exponentB)fpr[sa]=fpr[rd];
                        else fpr[sa]=fpr[rt]^((fn==1)?0x80000000u:0u);
                        fcr31=(fcr31&~causeMask)|inexactFlag|inexactCause;
                        break;
                    }
                    std::fenv_t savedEnvironment;
                    if(std::feholdexcept(&savedEnvironment)!=0)
                        return fail(address,"host floating-point environment unavailable");
                    double exact=0;
                    if(fn==0)exact=double(a)+double(b);
                    else if(fn==1)exact=double(a)-double(b);
                    else if(fn==2)exact=double(a)*double(b);
                    else if(fn==3)exact=double(a)/double(b);
                    else exact=std::sqrt(double(a));
                    const float result=static_cast<float>(exact);
                    const bool supportedResult=usable(result)&&!(result==0.0f&&exact!=0.0);
                    const bool exactResult=double(result)==exact&&
                        (fn!=3||double(result)*double(b)==double(a))&&
                        (fn!=4||double(result)*double(result)==double(a));
                    std::fesetenv(&savedEnvironment);
                    if(!supportedResult)return fail(address,"FPU underflow or overflow is not implemented");
                    std::memcpy(&fpr[sa],&result,sizeof(result));
                    fcr31=(fcr31&~causeMask)|(exactResult?0u:(inexactFlag|inexactCause));
                } else supported=false;
            } else if(rs==20&&fn==0x20) {
                if(rt){supported=false;break;}
                if(std::fegetround()!=FE_TONEAREST)
                    return fail(address,"FPU integer conversion mode is not implemented");
                const std::int32_t integer=std::int32_t(fpr[rd]);
                std::fenv_t savedEnvironment;
                if(std::feholdexcept(&savedEnvironment)!=0)
                    return fail(address,"host floating-point environment unavailable");
                const float converted=static_cast<float>(integer);
                std::fesetenv(&savedEnvironment);
                std::memcpy(&fpr[sa],&converted,sizeof(converted));
                fcr31=(fcr31&~causeMask)|
                    ((double(converted)==double(integer))?0u:(inexactFlag|inexactCause));
            } else supported=false;
            break;
        }
        case 0x12: {
            if(rs==8u) {
                const unsigned condition=rt>>2u;
                if(condition>=6u){supported=false;break;}
                const bool flag=((vfpuCondition>>condition)&1u)!=0;
                supported=branch(flag==((rt&1u)!=0),(rt&2u)!=0);
                break;
            }
            if(rs==3u&&(word&0xffffu)==0x83u) {
                put(rt,vfpuCondition&0x3fu);
                break;
            }
            // MFV and MTV use a seven-bit scalar register encoding. Control
            // register transfers are separate and are not yet implemented.
            if((rs!=3&&rs!=7)||(word&0x0000ff80u)){supported=false;break;}
            const unsigned scalar=word&0x7fu;
            if(rs==3)put(rt,vfpu[scalar]);
            else vfpu[scalar]=gpr[rt];
            break;
        }
        case 0x14:supported=branch(gpr[rs]==gpr[rt],true);break;
        case 0x15:supported=branch(gpr[rs]!=gpr[rt],true);break;
        case 0x16:if(rt)supported=false;else supported=branch(std::int32_t(gpr[rs])<=0,true);break;
        case 0x17:if(rt)supported=false;else supported=branch(std::int32_t(gpr[rs])>0,true);break;
        case 0x18: case 0x19: {
            // Prefix instructions still stop explicitly, so unsupported
            // prefix state cannot silently change these operations.
            const auto operation=word&0xff800000u;
            if(operation!=0x60000000u && operation!=0x60800000u &&
               operation!=0x64000000u && operation!=0x64800000u && operation!=0x66000000u &&
               operation!=0x65000000u && operation!=0x63800000u) {
                supported=false;break;
            }
            const unsigned destination=word&0x7fu;
            const unsigned source=(word>>8)&0x7fu;
            const unsigned target=(word>>16)&0x7fu;
            const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
            const bool scale=operation==0x65000000u;
            const bool dot=operation==0x64800000u;
            const bool homogeneousDot=operation==0x66000000u;
            // Quad operands have 64 vector views. Pair and triple views use
            // bit 6 to select their starting row or column instead.
            if((scale&&count==1)||((dot||homogeneousDot)&&count==1)||
               (count==4&&((((dot||homogeneousDot)?0u:destination)|source|(scale?0u:target))&0x40u))) {
                supported=false;break;
            }
            const auto scalarIndex=[count](unsigned vector,unsigned lane) {
                if(count==1)return vector;
                const unsigned matrix=vector&0x1cu;
                const unsigned axis=vector&3u;
                const unsigned start=(vector&0x40u)?(count==2?2u:1u):0u;
                const unsigned component=start+lane;
                return (vector&0x20u)?matrix|(axis<<5u)|component:
                    matrix|axis|(component<<5u);
            };
            if(dot||homogeneousDot) {
                std::array<std::uint32_t,4> left{},right{};
                for(unsigned lane=0;lane<count;++lane) {
                    left[lane]=vfpu[scalarIndex(source,lane)];
                    right[lane]=vfpu[scalarIndex(target,lane)];
                }
                if(homogeneousDot)left[count-1u]=0x3f800000u;
                if(sourcePrefixPending)applyPrefix(left,4u,sourcePrefix);
                if(targetPrefixPending)applyPrefix(right,4u,targetPrefix);
                vfpu[destination]=storylandPspVfpuDot::evaluate(left,right);
                sourcePrefixPending=false;targetPrefixPending=false;
                break;
            }
            if(scale) {
                bool identical=true,overlaps=false,targetOverlaps=false;
                for(unsigned outputLane=0;outputLane<count;++outputLane) {
                    const auto output=scalarIndex(destination,outputLane);
                    identical=identical&&output==scalarIndex(source,outputLane);
                    targetOverlaps=targetOverlaps||output==target;
                    for(unsigned inputLane=0;inputLane<count;++inputLane)
                        overlaps=overlaps||output==scalarIndex(source,inputLane);
                }
                if((overlaps&&!identical)||targetOverlaps)
                    return fail(address,"VFPU scale register overlap is not implemented");
            }
            if(operation==0x63800000u&&count>1) {
                // VDIV's sequential implementation has a register overlap
                // hazard unless an overlapping input is the identical view.
                // Do not synthesize different hardware-dependent results.
                for(const unsigned input:{source,target}) {
                    bool overlaps=false,identical=true;
                    for(unsigned outputLane=0;outputLane<count;++outputLane) {
                        identical=identical&&scalarIndex(destination,outputLane)==scalarIndex(input,outputLane);
                        for(unsigned inputLane=0;inputLane<count;++inputLane)
                            overlaps=overlaps||scalarIndex(destination,outputLane)==scalarIndex(input,inputLane);
                    }
                    if(overlaps&&!identical)
                        return fail(address,"VFPU divide register overlap is not implemented");
                }
            }
            std::array<float,4> left{},right{};
            std::array<bool,4> arithmeticSpecial{};
            std::array<std::uint32_t,4> specialResult{};
            for(unsigned lane=0;lane<count;++lane) {
                std::uint32_t leftBits=vfpu[scalarIndex(source,lane)];
                std::uint32_t rightBits=vfpu[scale?target:scalarIndex(target,lane)];
                if (targetPrefixPending) {
                    // This bounded path is entered only by scalar VADD.
                    // Scalar swizzles to absent lanes require separate PSP
                    // behavior, but the documented constant table is exact.
                    const unsigned selector = targetPrefix & 3u;
                    const bool absolute = (targetPrefix & 0x100u) != 0;
                    const bool constant = (targetPrefix & 0x1000u) != 0;
                    if (constant) {
                        constexpr std::uint32_t constants[] = {0u, 0x3f800000u, 0x40000000u, 0x3f000000u,
                            0x40400000u, 0x3eaaaaabu, 0x3e800000u, 0x3e2aaaabu};
                        rightBits = constants[selector + (absolute ? 4u : 0u)];
                    } else {
                        if (selector != 0u)
                            return fail(address, "VFPU scalar prefix swizzle is not implemented");
                        if (absolute) rightBits &= 0x7fffffffu;
                    }
                    if (targetPrefix & 0x10000u) rightBits ^= 0x80000000u;
                }
                const auto originalLeftBits=leftBits,originalRightBits=rightBits;
                // The VFPU treats subnormal inputs as signed zero.
                if((leftBits&0x7f800000u)==0)leftBits&=0x80000000u;
                if((rightBits&0x7f800000u)==0)rightBits&=0x80000000u;
                std::memcpy(&left[lane],&leftBits,sizeof(float));
                std::memcpy(&right[lane],&rightBits,sizeof(float));
                if(operation==0x64000000u||scale) {
                    const auto leftMagnitude=originalLeftBits&0x7fffffffu;
                    const auto rightMagnitude=originalRightBits&0x7fffffffu;
                    if(operation==0x64000000u&&
                       (leftMagnitude>0x7f800000u||rightMagnitude>0x7f800000u)) {
                        const auto other=leftMagnitude>0x7f800000u?rightMagnitude:leftMagnitude;
                        if(other==0u||other>=0x00800000u) {
                            arithmeticSpecial[lane]=true;
                            specialResult[lane]=((originalLeftBits^originalRightBits)&0x80000000u)|0x7f800001u;
                            continue;
                        }
                    }
                    const bool leftInfinity=leftMagnitude==0x7f800000u;
                    const bool rightInfinity=rightMagnitude==0x7f800000u;
                    if(leftInfinity||rightInfinity) {
                        const auto other=leftInfinity?rightMagnitude:leftMagnitude;
                        if(other==0u||(other>=0x00800000u&&other<=0x7f800000u)) {
                            arithmeticSpecial[lane]=true;
                            specialResult[lane]=((leftBits^rightBits)&0x80000000u)|
                                (other==0u?0x7f800001u:0x7f800000u);
                            continue;
                        }
                    }
                }
                if(operation==0x63800000u&&(originalRightBits&0x7fffffffu)==0u&&
                    (originalLeftBits&0x7f800000u)!=0u&&(originalLeftBits&0x7f800000u)!=0x7f800000u) {
                    arithmeticSpecial[lane]=true;
                    specialResult[lane]=((originalLeftBits^originalRightBits)&0x80000000u)|0x7f800000u;
                    continue;
                }
                if(operation==0x60000000u||operation==0x60800000u) {
                    const auto leftMagnitude=originalLeftBits&0x7fffffffu,rightMagnitude=originalRightBits&0x7fffffffu;
                    const bool leftInfinity=leftMagnitude==0x7f800000u,rightInfinity=rightMagnitude==0x7f800000u;
                    if(leftInfinity!=rightInfinity) {
                        const auto other=leftInfinity?rightMagnitude:leftMagnitude;
                        if(other==0u||(other>=0x00800000u&&other<0x7f800000u)) {
                            arithmeticSpecial[lane]=true;
                            auto sign=(leftInfinity?originalLeftBits:originalRightBits)&0x80000000u;
                            if(!leftInfinity&&operation==0x60800000u)sign^=0x80000000u;
                            specialResult[lane]=sign|0x7f800000u;
                            continue;
                        }
                    }
                }
                if(!std::isfinite(left[lane])||!std::isfinite(right[lane])||
                   (operation==0x63800000u&&right[lane]==0.0f))
                    return fail(address,"VFPU arithmetic operand is not implemented");
            }
            std::fenv_t environment;
            if(std::feholdexcept(&environment)!=0)
                return fail(address,"host floating-point environment unavailable");
            if(std::fesetround(FE_TONEAREST)!=0) {
                std::fesetenv(&environment);
                return fail(address,"host floating-point rounding mode unavailable");
            }
            std::array<std::uint32_t,4> results{};
            bool finite=true;
            for(unsigned lane=0;lane<count;++lane) {
                if(arithmeticSpecial[lane]) {results[lane]=specialResult[lane];continue;}
                double exact=0;
                if(operation==0x60000000u)exact=double(left[lane])+double(right[lane]);
                else if(operation==0x60800000u)exact=double(left[lane])-double(right[lane]);
                else if(operation==0x64000000u||scale)exact=double(left[lane])*double(right[lane]);
                else exact=double(left[lane])/double(right[lane]);
                volatile float rounded=static_cast<float>(exact);
                const float result=rounded;
                finite=finite&&std::isfinite(result);
                std::memcpy(&results[lane],&result,sizeof(result));
                // PSP multiplication and division flush just below the
                // normal boundary, before binary32 rounding can promote the
                // result. Addition/subtraction retain their existing rule.
                const bool multiplyOrDivide=operation==0x64000000u||scale||operation==0x63800000u;
                if((multiplyOrDivide&&std::fabs(exact)<0x1.ffffffp-127)||
                   (results[lane]&0x7f800000u)==0)
                    results[lane]&=0x80000000u;
            }
            std::fesetenv(&environment);
            if(!finite)return fail(address,"VFPU overflow result is not implemented");
            // Stage all lanes before writing: vector views may overlap.
            for(unsigned lane=0;lane<count;++lane)
                vfpu[scalarIndex(destination,lane)]=results[lane];
            targetPrefixPending = false;
            break;
        }
        case 0x1b: {
            const unsigned operation=(word>>23u)&7u;
            const unsigned source=(word>>8u)&0x7fu,target=(word>>16u)&0x7fu;
            const unsigned destination=word&0x7fu;
            const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
            if(count==4u&&((source|target|((operation==0u)?0u:destination))&0x40u)) {supported=false;break;}
            const auto scalar=[count](unsigned view,unsigned lane) {
                if(count==1u)return view;
                const unsigned matrix=view&0x1cu,axis=view&3u;
                const unsigned component=((view&0x40u)?(count==2u?2u:1u):0u)+lane;
                return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
            };
            const auto ordinary=[](std::uint32_t bits) {
                const auto exponent=bits&0x7f800000u;
                return (bits&0x7fffffffu)<=0x7f800000u &&
                    (exponent!=0u || (bits&0x007fffffu)==0u);
            };
            if(operation==0u) {
                const unsigned condition=word&15u;
                if((word&0x70u)||(condition!=1u&&condition!=2u&&condition!=3u&&condition!=5u&&condition!=6u&&condition!=7u)) {supported=false;break;}
                std::array<std::uint32_t,4> leftBits{},rightBits{};
                for(unsigned lane=0;lane<count;++lane) {
                    leftBits[lane]=vfpu[scalar(source,lane)];rightBits[lane]=vfpu[scalar(target,lane)];
                }
                if(sourcePrefixPending)applyPrefix(leftBits,count,sourcePrefix);
                if(targetPrefixPending)applyPrefix(rightBits,count,targetPrefix);
                unsigned flags=0;
                for(unsigned lane=0;lane<count;++lane) {
                    auto a=leftBits[lane],b=rightBits[lane];
                    // An unordered NaN comparison is true for NE and false
                    // for the other implemented predicates.
                    if((a&0x7fffffffu)>0x7f800000u||(b&0x7fffffffu)>0x7f800000u) {
                        if(condition==5u)flags|=1u<<lane;
                        continue;
                    }
                    // PSP VFPU comparisons treat all subnormals as signed
                    // zero (verified by cpu/vfpu/specials hardware tests).
                    if((a&0x7f800000u)==0u)a&=0x80000000u;
                    if((b&0x7f800000u)==0u)b&=0x80000000u;
                    if(!ordinary(a)||!ordinary(b))return fail(address,"VFPU comparison operand is not implemented");
                    float left,right;std::memcpy(&left,&a,4);std::memcpy(&right,&b,4);
                    const bool matches=condition==1u?left==right:condition==5u?left!=right:condition==2u?left<right:
                        condition==3u?left<=right:condition==6u?left>=right:left>right;
                    if(matches)flags|=1u<<lane;
                }
                const unsigned lanes=(1u<<count)-1u;
                const unsigned reduction=(flags?0x10u:0u)|(flags==lanes?0x20u:0u);
                vfpuCondition=(vfpuCondition&~(lanes|0x30u))|flags|reduction;
                sourcePrefixPending=false;targetPrefixPending=false;
                break;
            }
            if(operation!=2u&&operation!=3u&&operation!=7u){supported=false;break;}
            for(unsigned input:{source,target}) {
                bool identical=true,overlap=false;
                for(unsigned a=0;a<count;++a) {
                    identical=identical&&scalar(destination,a)==scalar(input,a);
                    for(unsigned b=0;b<count;++b)overlap=overlap||scalar(destination,a)==scalar(input,b);
                }
                if(overlap&&!identical)return fail(address,"VFPU comparison register overlap is not implemented");
            }
            std::array<std::uint32_t,4> results{};
            const auto order=[](std::uint32_t bits)->std::int64_t {
                if((bits&0x7f800000u)==0)return 0;
                const auto magnitude=std::int64_t(bits&0x7fffffffu);
                return (bits&0x80000000u)?-magnitude:magnitude;
            };
            for(unsigned lane=0;lane<count;++lane) {
                const auto a=vfpu[scalar(source,lane)],b=vfpu[scalar(target,lane)];
                if(operation==2u)results[lane]=order(a)<order(b)?a:b;
                else if(operation==3u)results[lane]=order(a)>order(b)?a:b;
                else {
                    if(!ordinary(a)||!ordinary(b))return fail(address,"VFPU less-than operand is not implemented");
                    float left,right;std::memcpy(&left,&a,4);std::memcpy(&right,&b,4);
                    results[lane]=left<right?0x3f800000u:0u;
                }
            }
            for(unsigned lane=0;lane<count;++lane)vfpu[scalar(destination,lane)]=results[lane];
            break;
        }
        case 0x3f:
            // VNOP preserves VFPU registers, condition flags, and prefixes.
            if(word!=0xffff0000u)supported=false;
            break;
        case 0x1f: {
            if(fn==0) {
                const unsigned size=rd+1u;
                if(sa+size>32){supported=false;break;}
                const auto mask=size==32?0xffffffffu:((1u<<size)-1u);
                put(rt,(gpr[rs]>>sa)&mask);
            } else if(fn==4) {
                if(rd<sa){supported=false;break;}
                const unsigned size=rd-sa+1u;
                const auto mask=size==32?0xffffffffu:((1u<<size)-1u)<<sa;
                put(rt,(gpr[rt]&~mask)|((gpr[rs]<<sa)&mask));
            } else if(fn==0x18) {
                // This SPECIAL3 slot is a no-op on the Allegrex.
            } else if(fn==0x20) {
                const auto v=gpr[rt];
                if(sa<16 && !(sa&1u))put(rd,((v&0x00ff00ffu)<<8)|((v&0xff00ff00u)>>8));
                else if(sa<16)put(rd,((v&0x000000ffu)<<24)|((v&0x0000ff00u)<<8)|((v&0x00ff0000u)>>8)|((v&0xff000000u)>>24));
                else if(sa<20)put(rd,std::uint32_t(std::int32_t(std::int8_t(v))));
                else if(sa>=24&&sa<28)put(rd,std::uint32_t(std::int32_t(std::int16_t(v))));
                else {std::uint32_t reversed=0;for(unsigned i=0;i<32;++i)reversed|=((v>>i)&1u)<<(31u-i);put(rd,reversed);}
            } else supported=false;
            break;
        }
        case 0x20: {std::uint8_t v=0;if(!bus.read8(memAddress,v))return fail(address,"memory read unavailable");put(rt,std::uint32_t(std::int32_t(std::int8_t(v))));break;}
        case 0x21: {std::uint16_t v=0;if(!bus.read16(memAddress,v))return fail(address,"memory read unavailable");put(rt,std::uint32_t(std::int32_t(std::int16_t(v))));break;}
        case 0x22: case 0x26: {
            const unsigned offset=memAddress&3u;
            std::uint32_t memory=0;
            if(!bus.read32(memAddress&~std::uint32_t(3),memory))return fail(address,"memory read unavailable");
            std::uint32_t merged=gpr[rt];
            const bool left=op==0x22;
            const unsigned count=left?offset+1u:4u-offset;
            for(unsigned i=0;i<count;++i) {
                const unsigned source=left?i:offset+i;
                const unsigned destination=left?4u-count+i:i;
                const std::uint32_t mask=0xffu<<(8u*destination);
                merged=(merged&~mask)|(((memory>>(8u*source))&0xffu)<<(8u*destination));
            }
            put(rt,merged);break;
        }
        case 0x23: {std::uint32_t v=0;if(!bus.read32(memAddress,v))return fail(address,"memory read unavailable");put(rt,v);break;}
        case 0x24: {std::uint8_t v=0;if(!bus.read8(memAddress,v))return fail(address,"memory read unavailable");put(rt,v);break;}
        case 0x25: {std::uint16_t v=0;if(!bus.read16(memAddress,v))return fail(address,"memory read unavailable");put(rt,v);break;}
        case 0x28:if(!bus.write8(memAddress,std::uint8_t(gpr[rt])))return fail(address,"memory write unavailable");break;
        case 0x29:if(!bus.write16(memAddress,std::uint16_t(gpr[rt])))return fail(address,"memory write unavailable");break;
        case 0x2a: case 0x2e: {
            const unsigned offset=memAddress&3u;
            const std::uint32_t aligned=memAddress&~std::uint32_t(3);
            std::uint32_t merged=0;
            if(!bus.read32(aligned,merged))return fail(address,"memory write unavailable");
            const bool left=op==0x2a;
            const unsigned count=left?offset+1u:4u-offset;
            for(unsigned i=0;i<count;++i) {
                const unsigned source=left?4u-count+i:i;
                const unsigned destination=left?i:offset+i;
                const std::uint32_t mask=0xffu<<(8u*destination);
                merged=(merged&~mask)|(((gpr[rt]>>(8u*source))&0xffu)<<(8u*destination));
            }
            if(!bus.write32(aligned,merged))return fail(address,"memory write unavailable");
            break;
        }
        case 0x2b:if(!bus.write32(memAddress,gpr[rt]))return fail(address,"memory write unavailable");break;
        case 0x2f: {
            // D-cache fill (0x1e). The current interpreter uses a unified,
            // immediately visible memory bus, so a fill changes no guest data.
            // Cache timing and persistence are not modeled. Restrict this to
            // an entirely mapped RAM cache line; other cache operations stop.
            if (rt != 0x1eu) { supported = false; break; }
            const std::uint32_t line = memAddress & ~std::uint32_t(63);
            if (!bus.canAccessRamRange(line, 64))
                return fail(address, "PSP D-cache fill target is outside mapped RAM");
            break;
        }
        case 0x31: {std::uint32_t v=0;if(!bus.read32(memAddress,v))return fail(address,"FPU memory read unavailable");fpr[rt]=v;break;}
        case 0x32: case 0x3a: {
            const auto scalar=rt|((word&3u)<<5);
            const auto offset=std::int32_t(std::int16_t(word&0xfffcu));
            const auto target=gpr[rs]+std::uint32_t(offset);
            if(op==0x32) {
                std::uint32_t value=0;
                if(!bus.read32(target,value))return fail(address,"VFPU scalar read unavailable");
                vfpu[scalar]=value;
            } else if(!bus.write32(target,vfpu[scalar])) {
                return fail(address,"VFPU scalar write unavailable");
            }
            break;
        }
        case 0x34: {
            // VF2H packs PSP half-floats, truncating normal mantissas and
            // preserving the low ten NaN payload bits. Subnormals flush.
            // PSP-verified reference: PPSSPP vfpu_f2h, GPL-2.0-or-later,
            // https://github.com/hrydgard/ppsspp/blob/master/Core/MIPS/MIPSVFPUUtils.cpp
            if((word&0xffff0000u)==0xd0320000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u),outputCount=count<=2u?1u:2u;
                if(count==4u&&(source&0x40u)){supported=false;break;}
                const auto scalar=[](unsigned view,unsigned size,unsigned lane) {
                    if(size==1u)return view;
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?(size==2u?2u:1u):0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                const auto convert=[](std::uint32_t bits) {
                    const auto sign=(bits>>16u)&0x8000u,exponent=(bits>>23u)&255u,mantissa=bits&0x7fffffu;
                    if(exponent==255u)return sign|0x7c00u|(mantissa&0x3ffu);
                    if(exponent<113u)return sign;
                    if(exponent>=143u)return sign|0x7c00u;
                    return sign|((exponent-112u)<<10u)|(mantissa>>13u);
                };
                std::array<std::uint32_t,4> input{};
                for(unsigned lane=0;lane<count;++lane)input[lane]=vfpu[scalar(source,count,lane)];
                std::array<std::uint32_t,2> result{};
                for(unsigned lane=0;lane<outputCount;++lane)
                    result[lane]=convert(input[lane*2u])|(convert(input[lane*2u+1u])<<16u);
                for(unsigned lane=0;lane<outputCount;++lane)vfpu[scalar(destination,outputCount,lane)]=result[lane];
                break;
            }
            // VFAD/VAVG reduce a vector to a scalar through the VFPU dot
            // datapath; scalar VAVG uses a zero multiplier on PSP.
            if((word&0xfffe0000u)==0xd0460000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
                if(count==4u&&(source&0x40u)){supported=false;break;}
                const auto scalar=[count](unsigned view,unsigned lane) {
                    if(count==1u)return view;
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?(count==2u?2u:1u):0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                std::array<std::uint32_t,4> input{},multiplier{};
                for(unsigned lane=0;lane<count;++lane)input[lane]=vfpu[scalar(source,lane)];
                const bool average=(word&0x10000u)!=0;
                const std::uint32_t factor=!average?0x3f800000u:count==1u?0u:
                    count==2u?0x3f000000u:count==3u?0x3eaaaaabu:0x3e800000u;
                multiplier.fill(factor);
                vfpu[destination]=storylandPspVfpuDot::evaluate(input,multiplier);
                break;
            }
            const auto transcendental=word&0xffff0000u;
            if(transcendental==0xd0100000u||transcendental==0xd0110000u||
               transcendental==0xd0140000u||transcendental==0xd0150000u||transcendental==0xd0170000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
                if(count==4u&&((destination|source)&0x40u)){supported=false;break;}
                const auto scalar=[count](unsigned view,unsigned lane) {
                    if(count==1u)return view;
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?(count==2u?2u:1u):0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                bool identical=true,overlaps=false;
                for(unsigned a=0;a<count;++a){identical=identical&&scalar(destination,a)==scalar(source,a);
                    for(unsigned b=0;b<count;++b)overlaps=overlaps||scalar(destination,a)==scalar(source,b);}
                if(overlaps&&!identical)return fail(address,"VFPU transcendental register overlap is not implemented");
                std::array<std::uint32_t,4> results{};
                for(unsigned lane=0;lane<count;++lane) {
                    const auto input=vfpu[scalar(source,lane)];
                    if(transcendental==0xd0100000u)results[lane]=storylandPspVfpuReciprocal::evaluate(input);
                    else if(transcendental==0xd0110000u)results[lane]=storylandPspVfpuRsqrt::evaluate(input);
                    else if(transcendental==0xd0140000u)results[lane]=storylandPspVfpuLogExp::exp2(input);
                    else if(transcendental==0xd0150000u)results[lane]=storylandPspVfpuLogExp::log2(input);
                    else results[lane]=storylandPspVfpuAsin::evaluate(input);
                }
                for(unsigned lane=0;lane<count;++lane)vfpu[scalar(destination,lane)]=results[lane];
                break;
            }
            // VS2I.S/P expands packed signed 16-bit components into
            // fixed-point signed 32-bit lanes without changing their bits.
            if((word&0xffff8000u)==0xd03b0000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const unsigned inputCount=(word&0x80u)?2u:1u;
                if(inputCount==2u&&(destination&0x40u)){supported=false;break;}
                const auto pairScalar=[](unsigned view,unsigned lane) {
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?2u:0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                const auto first=vfpu[inputCount==1u?source:pairScalar(source,0u)];
                const auto second=inputCount==2u?vfpu[pairScalar(source,1u)]:0u;
                const std::array<std::uint32_t,4> result={(first&0xffffu)<<16u,first&0xffff0000u,
                    (second&0xffffu)<<16u,second&0xffff0000u};
                for(unsigned lane=0;lane<inputCount*2u;++lane) {
                    const unsigned matrix=destination&0x1cu,axis=destination&3u;
                    const unsigned component=((inputCount==1u&&(destination&0x40u))?2u:0u)+lane;
                    const unsigned index=(destination&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                    vfpu[index]=result[lane];
                }
                break;
            }
            // VF2IZ converts a scaled float to a saturating signed integer,
            // truncating toward zero independently of host rounding mode.
            if((word&0xffe00000u)==0xd2200000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u),scale=(word>>16u)&31u;
                if(count==4u&&((destination|source)&0x40u)){supported=false;break;}
                const auto scalar=[count](unsigned view,unsigned lane) {
                    if(count==1u)return view;
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?(count==2u?2u:1u):0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                bool identical=true,overlaps=false;
                for(unsigned a=0;a<count;++a){identical=identical&&scalar(destination,a)==scalar(source,a);
                    for(unsigned b=0;b<count;++b)overlaps=overlaps||scalar(destination,a)==scalar(source,b);}
                if(overlaps&&!identical)return fail(address,"VFPU integer conversion register overlap is not implemented");
                std::array<std::uint32_t,4> result{};
                for(unsigned lane=0;lane<count;++lane){
                    const auto bits=vfpu[scalar(source,lane)],absolute=bits&0x7fffffffu;
                    const bool negative=(bits&0x80000000u)!=0;
                    const unsigned exponent=absolute>>23u;
                    if(absolute>0x7f800000u){result[lane]=0x7fffffffu;continue;}
                    const int shift=int(exponent)-127+int(scale);
                    if(exponent==0u||shift<0){result[lane]=0u;continue;}
                    if(shift>=31){result[lane]=negative?0x80000000u:0x7fffffffu;continue;}
                    const std::uint32_t mantissa=(absolute&0x007fffffu)|0x00800000u;
                    const std::uint32_t magnitude=shift>=23?mantissa<<(shift-23):mantissa>>(23-shift);
                    result[lane]=negative?0u-magnitude:magnitude;
                }
                for(unsigned lane=0;lane<count;++lane)vfpu[scalar(destination,lane)]=result[lane];
                break;
            }
            if((word&0xffff8080u)==0xd0050000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const auto value=vfpu[source];
                const auto magnitude=value&0x7fffffffu;
                vfpu[destination]=magnitude>0x3f800000u&&magnitude<=0x7f800000u?
                    ((value&0x80000000u)|0x3f800000u):value;
                break;
            }
            // VH2F.S converts two packed halves to a VFPU pair. PSP flushes
            // half subnormals and leaves special-value payload bits low.
            // Semantics documented by PPSSPP vfpu_h2f, GPL-2.0-or-later:
            // https://github.com/hrydgard/ppsspp/blob/master/Core/MIPS/MIPSVFPUUtils.cpp
            if((word&0xffff8000u)==0xd0330000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const unsigned inputCount=(word&0x80u)?2u:1u;
                if(inputCount==2u&&(destination&0x40u)){supported=false;break;}
                const auto inputScalar=[inputCount](unsigned view,unsigned lane) {
                    if(inputCount==1u)return view;
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?2u:0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                std::array<std::uint32_t,2> packed{};
                for(unsigned lane=0;lane<inputCount;++lane)packed[lane]=vfpu[inputScalar(source,lane)];
                const auto convert=[](std::uint32_t half) {
                    const auto sign=(half&0x8000u)<<16u,exponent=(half>>10u)&31u,mantissa=half&0x3ffu;
                    if(exponent==0u)return sign;
                    if(exponent==31u)return sign|0x7f800000u|mantissa;
                    return sign|((exponent+112u)<<23u)|(mantissa<<13u);
                };
                const unsigned matrix=destination&0x1cu,axis=destination&3u;
                const unsigned start=(inputCount==1u&&(destination&0x40u))?2u:0u;
                for(unsigned lane=0;lane<inputCount*2u;++lane) {
                    const unsigned index=(destination&0x20u)?matrix|(axis<<5u)|(start+lane):matrix|axis|((start+lane)<<5u);
                    vfpu[index]=convert((packed[lane/2u]>>(16u*(lane&1u)))&0xffffu);
                }
                break;
            }
            if ((word & 0xfff00000u) == 0xd2a00000u) {
                const unsigned destination=word&0x7fu;
                const unsigned source=(word>>8u)&0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
                if(count==4u&&((destination|source)&0x40u)){supported=false;break;}
                const unsigned selector=(word>>16u)&7u;
                const bool moveOnFalse=((word>>19u)&1u)!=0;
                const auto scalar=[count](unsigned view,unsigned lane) {
                    if(count==1u)return view;
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?(count==2u?2u:1u):0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:
                        matrix|axis|(component<<5u);
                };
                bool identical=true,overlaps=false;
                std::array<std::uint32_t,4> input{};
                for(unsigned lane=0;lane<count;++lane) {
                    const auto output=scalar(destination,lane);
                    identical=identical&&output==scalar(source,lane);
                    input[lane]=vfpu[scalar(source,lane)];
                    for(unsigned other=0;other<count;++other)
                        overlaps=overlaps||output==scalar(source,other);
                }
                if(overlaps&&!identical)
                    return fail(address,"VFPU conditional-move register overlap is not implemented");
                if(sourcePrefixPending)applyPrefix(input,count,sourcePrefix);
                for(unsigned lane=0;lane<count;++lane) {
                    const unsigned condition=selector==6u?lane:selector;
                    const bool flag=condition<6u&&((vfpuCondition>>condition)&1u)!=0;
                    if(flag!=moveOnFalse)vfpu[scalar(destination,lane)]=input[lane];
                }
                sourcePrefixPending=false;
                break;
            }
            if((word&0xffe00000u)==0xd2800000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u),scale=(word>>16u)&31u;
                if(count==4u&&((destination|source)&0x40u)){supported=false;break;}
                const auto scalar=[count](unsigned view,unsigned lane) {
                    if(count==1u)return view;
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?(count==2u?2u:1u):0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                bool identical=true,overlaps=false;
                for(unsigned a=0;a<count;++a){identical=identical&&scalar(destination,a)==scalar(source,a);
                    for(unsigned b=0;b<count;++b)overlaps=overlaps||scalar(destination,a)==scalar(source,b);}
                if(overlaps&&!identical)return fail(address,"VFPU integer conversion register overlap is not implemented");
                std::fenv_t environment;
                if(std::feholdexcept(&environment)!=0)return fail(address,"host floating-point environment unavailable");
                if(std::fesetround(FE_TONEAREST)!=0){std::fesetenv(&environment);return fail(address,"host floating-point rounding mode unavailable");}
                std::array<std::uint32_t,4> result{};
                for(unsigned lane=0;lane<count;++lane){
                    volatile float rounded=static_cast<float>(std::int32_t(vfpu[scalar(source,lane)]));
                    const float converted=std::ldexp(float(rounded),-int(scale));
                    std::memcpy(&result[lane],&converted,4);
                }
                std::fesetenv(&environment);
                for(unsigned lane=0;lane<count;++lane)vfpu[scalar(destination,lane)]=result[lane];
                break;
            }
            // VSQRT uses the PSP's hardware-derived approximation. Stage
            // lanes and reject partial output/source overlaps.
            if ((word & 0xffff0000u) == 0xd0160000u) {
                const unsigned destination = word & 0x7fu;
                const unsigned source = (word >> 8u) & 0x7fu;
                const unsigned count = 1u + ((word >> 7u) & 1u) + ((word >> 14u) & 2u);
                if (count == 4u && ((destination | source) & 0x40u)) { supported = false; break; }
                const auto scalar = [count](unsigned view, unsigned lane) {
                    if (count == 1u) return view;
                    const unsigned matrix = view & 0x1cu, axis = view & 3u;
                    const unsigned start = (view & 0x40u) ? (count == 2u ? 2u : 1u) : 0u;
                    return (view & 0x20u) ? matrix | (axis << 5u) | (start + lane) :
                        matrix | axis | ((start + lane) << 5u);
                };
                bool overlaps = false, identical = true;
                for (unsigned output = 0; output < count; ++output) {
                    identical = identical && scalar(destination, output) == scalar(source, output);
                    for (unsigned input = 0; input < count; ++input)
                        overlaps = overlaps || scalar(destination, output) == scalar(source, input);
                }
                if (overlaps && !identical)
                    return fail(address, "VFPU square-root vector overlap is not implemented");
                std::array<std::uint32_t, 4> result{};
                for (unsigned lane = 0; lane < count; ++lane)
                    result[lane] = storylandPspVfpuSqrt::evaluate(vfpu[scalar(source, lane)]);
                for (unsigned lane = 0; lane < count; ++lane) vfpu[scalar(destination, lane)] = result[lane];
                break;
            }
            // VOCP.S is 1.0 minus the scalar, using the VFPU's fixed
            // nearest rounding and subnormal flushing. Exceptional inputs
            // remain unsupported rather than inventing NaN/Infinity rules.
            if ((word & 0xffff8080u) == 0xd0440000u) {
                const unsigned destination = word & 0x7fu;
                const unsigned source = (word >> 8u) & 0x7fu;
                std::uint32_t inputBits = vfpu[source];
                if ((inputBits & 0x7f800000u) == 0) inputBits &= 0x80000000u;
                float input = 0;
                std::memcpy(&input, &inputBits, sizeof(input));
                if (!std::isfinite(input))
                    return fail(address, "VFPU complement exceptional operand is not implemented");
                std::fenv_t environment;
                if (std::feholdexcept(&environment) != 0)
                    return fail(address, "host floating-point environment unavailable");
                if (std::fesetround(FE_TONEAREST) != 0) {
                    std::fesetenv(&environment);
                    return fail(address, "host floating-point rounding mode unavailable");
                }
                volatile float rounded = static_cast<float>(1.0 - double(input));
                const float output = rounded;
                std::fesetenv(&environment);
                if (!std::isfinite(output))
                    return fail(address, "VFPU complement overflow is not implemented");
                std::uint32_t bits = 0;
                std::memcpy(&bits, &output, sizeof(bits));
                if ((bits & 0x7f800000u) == 0) bits &= 0x80000000u;
                vfpu[destination] = bits;
                break;
            }
            // VMOV / VABS / VNEG operate on raw VFPU sign bits. Partially
            // overlapping vector views are left unsupported until verified.
            const auto unary = word & 0xffff0000u;
            if (unary == 0xd0000000u || unary == 0xd0010000u || unary == 0xd0020000u) {
                const unsigned destination = word & 0x7fu;
                const unsigned source = (word >> 8u) & 0x7fu;
                const unsigned count = 1u + ((word >> 7u) & 1u) + ((word >> 14u) & 2u);
                if (count == 4u && ((destination | source) & 0x40u)) { supported = false; break; }
                const auto scalar = [count](unsigned view, unsigned lane) {
                    if (count == 1u) return view;
                    const unsigned matrix = view & 0x1cu, axis = view & 3u;
                    const unsigned start = (view & 0x40u) ? (count == 2u ? 2u : 1u) : 0u;
                    const unsigned component = start + lane;
                    return (view & 0x20u) ? matrix | (axis << 5u) | component :
                        matrix | axis | (component << 5u);
                };
                bool overlaps = false, identical = true;
                for (unsigned output = 0; output < count; ++output) {
                    identical = identical && scalar(destination, output) == scalar(source, output);
                    for (unsigned input = 0; input < count; ++input)
                        overlaps = overlaps || scalar(destination, output) == scalar(source, input);
                }
                if (overlaps && !identical)
                    return fail(address, "VFPU unary vector overlap is not implemented");
                std::array<std::uint32_t,4> input{};
                for(unsigned lane=0;lane<count;++lane)input[lane]=vfpu[scalar(source,lane)];
                if(sourcePrefixPending)applyPrefix(input,count,sourcePrefix);
                std::array<std::uint32_t, 4> result{};
                for (unsigned lane = 0; lane < count; ++lane) {
                    result[lane] = input[lane];
                    if (unary == 0xd0010000u) result[lane] &= 0x7fffffffu;
                    if (unary == 0xd0020000u) result[lane] ^= 0x80000000u;
                }
                for (unsigned lane = 0; lane < count; ++lane) vfpu[scalar(destination, lane)] = result[lane];
                sourcePrefixPending=false;
                break;
            }
            // VZERO / VONE initialize an unprefixed VFPU vector.
            if ((word & 0xfffe7f00u) == 0xd0060000u) {
                const unsigned destination = word & 0x7fu;
                const unsigned count = 1u + ((word >> 7u) & 1u) + ((word >> 14u) & 2u);
                if (count == 4u && (destination & 0x40u)) { supported = false; break; }
                const std::uint32_t value = (word & 0x00010000u) ? 0x3f800000u : 0u;
                for (unsigned lane = 0; lane < count; ++lane) {
                    unsigned scalar = destination;
                    if (count != 1u) {
                        const unsigned matrix = destination & 0x1cu;
                        const unsigned axis = destination & 3u;
                        const unsigned start = (destination & 0x40u) ? (count == 2u ? 2u : 1u) : 0u;
                        const unsigned component = start + lane;
                        scalar = (destination & 0x20u) ? matrix | (axis << 5u) | component :
                            matrix | axis | (component << 5u);
                    }
                    vfpu[scalar] = value;
                }
                break;
            }
            // VIDT.Q writes an identity-matrix row or column, selected by
            // the destination vector view. Destination prefixes stop earlier.
            if ((word & 0xffffff80u) == 0xd0038080u) {
                const unsigned destination = word & 0x7fu;
                if (destination & 0x40u) { supported = false; break; }
                const unsigned matrix = destination & 0x1cu;
                const unsigned axis = destination & 3u;
                for (unsigned lane = 0; lane < 4; ++lane) {
                    const unsigned scalar = (destination & 0x20u) ?
                        matrix | (axis << 5u) | lane : matrix | axis | (lane << 5u);
                    vfpu[scalar] = lane == axis ? 0x3f800000u : 0u;
                }
                break;
            }
            // VSIN/VCOS use quarter-turn units and the PSP's hardware-derived
            // approximations. Stage all lanes before modifying registers.
            if ((word & 0xfffe0000u) == 0xd0120000u) {
                const unsigned source = (word >> 8u) & 0x7fu;
                const unsigned destination = word & 0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
                if(count==4u&&((source|destination)&0x40u)){supported=false;break;}
                const auto scalar=[count](unsigned view,unsigned lane) {
                    if(count==1u)return view;
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?(count==2u?2u:1u):0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                bool identical=true,overlaps=false;
                for(unsigned a=0;a<count;++a){identical=identical&&scalar(destination,a)==scalar(source,a);
                    for(unsigned b=0;b<count;++b)overlaps=overlaps||scalar(destination,a)==scalar(source,b);}
                if(overlaps&&!identical)return fail(address,"VFPU sine/cosine register overlap is not implemented");
                const bool cosine = (word & 0x00010000u) != 0;
                std::array<std::uint32_t,4> result{};
                for(unsigned lane=0;lane<count;++lane)result[lane]=storylandPspVfpuSine::evaluate(vfpu[scalar(source,lane)],cosine);
                for(unsigned lane=0;lane<count;++lane)vfpu[scalar(destination,lane)]=result[lane];
                break;
            }
            // VCST has a five-bit constant index and split vector width.
            // Reserved bits 8 through 14 must be zero. VFPU destination
            // prefixes are not modeled and prefix instructions stop earlier.
            if((word&0xffe07f00u)!=0xd0600000u) {supported=false;break;}
            const unsigned constant=(word>>16u)&31u;
            if(constant>=20u)
                return fail(address,"VFPU constant index is not implemented");
            // PSP-defined VCST constants, encoded as binary32 bits so host
            // rounding mode and library implementation cannot alter them.
            // Values follow PPSSPP's hardware-verified cst_constants table:
            // https://github.com/hrydgard/ppsspp/blob/master/Core/MIPS/MIPS.cpp
            constexpr std::array<std::uint32_t,20> constants{{
                0x00000000u,0x7f7fffffu,0x3fb504f3u,0x3f3504f3u,
                0x3f906ebau,0x3f22f983u,0x3ea2f983u,0x3f490fdbu,
                0x3fc90fdbu,0x40490fdbu,0x402df854u,0x3fb8aa3bu,
                0x3ede5bd9u,0x3f317218u,0x40135d8eu,0x40c90fdbu,
                0x3f060a92u,0x3e9a209bu,0x40549a78u,0x3f5db3d7u}};
            const std::uint32_t constantBits=constants[constant];
            const unsigned destination=word&0x7fu;
            const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
            if(count==4u&&(destination&0x40u)) {supported=false;break;}
            for(unsigned lane=0;lane<count;++lane) {
                unsigned scalar=destination;
                if(count!=1u) {
                    const unsigned matrix=destination&0x1cu;
                    const unsigned axis=destination&3u;
                    const unsigned start=(destination&0x40u)?(count==2u?2u:1u):0u;
                    const unsigned component=start+lane;
                    scalar=(destination&0x20u)?matrix|(axis<<5u)|component:
                        matrix|axis|(component<<5u);
                }
                vfpu[scalar]=constantBits;
            }
            break;
        }
        case 0x35: {
            // LVL.Q / LVR.Q merge words from the aligned 16-byte block into
            // the selected high or low lanes, leaving other lanes unchanged.
            const unsigned vector=rt|((word&1u)<<5);
            const auto offset=std::int32_t(std::int16_t(word&0xfffcu));
            const std::uint32_t target=(gpr[rs]+std::uint32_t(offset))&~3u;
            const std::uint32_t base=target&~15u;
            const unsigned position=(target>>2)&3u;
            const bool right=(word&2u)!=0;
            const unsigned count=right?4u-position:position+1u;
            const unsigned firstMemory=right?position:0u;
            const unsigned firstLane=right?0u:4u-count;
            std::array<std::uint32_t,4> words{};
            for(unsigned i=0;i<count;++i) {
                if(!bus.read32(base+4u*(firstMemory+i),words[i]))
                    return fail(address,"VFPU partial quad read unavailable");
            }
            const unsigned matrix=vector&0x1cu;
            const unsigned axis=vector&3u;
            for(unsigned i=0;i<count;++i) {
                const unsigned lane=firstLane+i;
                const unsigned scalar=(vector&0x20u)?
                    matrix|(axis<<5)|lane:matrix|axis|(lane<<5);
                vfpu[scalar]=words[i];
            }
            break;
        }
        case 0x37: {
            if ((word&0xff000000u)==0xdf000000u) {
                const unsigned destination=(word>>16u)&0x7fu;
                std::uint32_t value=0;
                if(word&0x00800000u) {
                    const auto half=word&0xffffu,sign=(half&0x8000u)<<16u,exponent=(half>>10u)&31u,mantissa=half&0x3ffu;
                    value=exponent==0u?sign:exponent==31u?sign|0x7f800000u|mantissa:
                        sign|((exponent+112u)<<23u)|(mantissa<<13u);
                } else {
                    const float converted=float(std::int16_t(word));std::memcpy(&value,&converted,4);
                }
                vfpu[destination]=value;sourcePrefixPending=false;targetPrefixPending=false;
            } else if ((word & 0xff000000u) == 0xdc000000u) {
                sourcePrefix=word&0x000fffffu;sourcePrefixPending=true;
            } else if ((word & 0xff000000u) == 0xdd000000u) {
                targetPrefix=word&0x000fffffu;targetPrefixPending=true;
            } else supported=false;
            break;
        }
        case 0x3c: {
            // VMMOV copies an unoffset matrix view, retaining raw bit patterns.
            if((word&0xffff0000u)==0xf3800000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
                if(count==1u||((destination|source)&0x43u))
                    return fail(address,"Offset VFPU matrix move is not implemented");
                const auto scalar=[](unsigned view,unsigned outer,unsigned inner) {
                    const unsigned matrix=view&0x1cu;
                    return (view&0x20u)?matrix|inner|(outer<<5u):matrix|outer|(inner<<5u);
                };
                bool identical=true,overlap=false;
                for(unsigned a=0;a<count;++a)for(unsigned b=0;b<count;++b) {
                    const auto output=scalar(destination,a,b);
                    identical=identical&&output==scalar(source,a,b);
                    for(unsigned c=0;c<count;++c)for(unsigned d=0;d<count;++d)
                        overlap=overlap||output==scalar(source,c,d);
                }
                if(overlap&&!identical)
                    return fail(address,"VFPU matrix move overlap is not implemented");
                std::array<std::uint32_t,16> values{};
                for(unsigned a=0;a<count;++a)for(unsigned b=0;b<count;++b)
                    values[a*4u+b]=vfpu[scalar(source,a,b)];
                for(unsigned a=0;a<count;++a)for(unsigned b=0;b<count;++b)
                    vfpu[scalar(destination,a,b)]=values[a*4u+b];
                break;
            }
            // VMSCL scales an unoffset matrix by one scalar. Prefixes and
            // partially overlapping views remain explicit unsupported cases.
            if((word&0xff800000u)==0xf2000000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu,target=(word>>16u)&0x7fu;
                const unsigned count=1u+((word>>7u)&1u)+((word>>14u)&2u);
                if(count==1u||((destination|source)&0x43u))
                    return fail(address,"Offset VFPU matrix scale is not implemented");
                const auto scalar=[](unsigned view,unsigned outer,unsigned inner) {
                    const unsigned matrix=view&0x1cu;
                    return (view&0x20u)?matrix|inner|(outer<<5u):matrix|outer|(inner<<5u);
                };
                bool identical=true,overlap=false,targetOverlap=false;
                for(unsigned a=0;a<count;++a)for(unsigned b=0;b<count;++b) {
                    const auto output=scalar(destination,a,b);
                    identical=identical&&output==scalar(source,a,b);
                    targetOverlap=targetOverlap||output==target;
                    for(unsigned c=0;c<count;++c)for(unsigned d=0;d<count;++d)
                        overlap=overlap||output==scalar(source,c,d);
                }
                if((overlap&&!identical)||targetOverlap)
                    return fail(address,"VFPU matrix scale register overlap is not implemented");
                auto factorBits=vfpu[target];
                if((factorBits&0x7f800000u)==0u)factorBits&=0x80000000u;
                if((factorBits&0x7f800000u)==0x7f800000u)
                    return fail(address,"VFPU matrix scale operand is not implemented");
                float factor;std::memcpy(&factor,&factorBits,4);
                std::array<std::uint32_t,16> values{},results{};
                for(unsigned a=0;a<count;++a)for(unsigned b=0;b<count;++b) {
                    auto bits=vfpu[scalar(source,a,b)];
                    if((bits&0x7f800000u)==0u)bits&=0x80000000u;
                    if((bits&0x7f800000u)==0x7f800000u)
                        return fail(address,"VFPU matrix scale operand is not implemented");
                    values[a*4u+b]=bits;
                }
                std::fenv_t environment;
                if(std::feholdexcept(&environment)!=0)return fail(address,"host floating-point environment unavailable");
                if(std::fesetround(FE_TONEAREST)!=0){std::fesetenv(&environment);return fail(address,"host floating-point rounding mode unavailable");}
                bool finite=true;
                for(unsigned a=0;a<count;++a)for(unsigned b=0;b<count;++b) {
                    float input;std::memcpy(&input,&values[a*4u+b],4);
                    const double exact=double(input)*double(factor);
                    volatile float rounded=static_cast<float>(exact);const float result=rounded;
                    finite=finite&&std::isfinite(result);
                    auto& bits=results[a*4u+b];std::memcpy(&bits,&result,4);
                    if(std::fabs(exact)<0x1.ffffffp-127||(bits&0x7f800000u)==0u)bits&=0x80000000u;
                }
                std::fesetenv(&environment);
                if(!finite)return fail(address,"VFPU matrix scale overflow is not implemented");
                for(unsigned a=0;a<count;++a)for(unsigned b=0;b<count;++b)
                    vfpu[scalar(destination,a,b)]=results[a*4u+b];
                break;
            }
            // VHTFM4.T multiplies a matrix by [x,y,z,1]; VTFM4.Q uses
            // the complete four-vector. Both use the VFPU dot datapath.
            if((word&0xff808000u)==0xf1808000u) {
                const unsigned destination=word&0x7fu,matrixView=(word>>8u)&0x7fu,vectorView=(word>>16u)&0x7fu;
                const bool homogeneous=(word&0x80u)==0;
                const unsigned inputCount=homogeneous?3u:4u;
                if((destination|vectorView)&0x40u || (matrixView&0x43u))
                    return fail(address,"Offset VFPU homogeneous transform is not implemented");
                const auto vectorScalar=[](unsigned view,unsigned lane) {
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    return (view&0x20u)?matrix|(axis<<5u)|lane:matrix|axis|(lane<<5u);
                };
                const auto matrixScalar=[](unsigned view,unsigned outer,unsigned inner) {
                    const unsigned matrix=view&0x1cu;
                    return (view&0x20u)?matrix|inner|(outer<<5u):matrix|outer|(inner<<5u);
                };
                for(unsigned out=0;out<4u;++out) {
                    const auto output=vectorScalar(destination,out);
                    for(unsigned in=0;in<inputCount;++in)
                        if(output==vectorScalar(vectorView,in))
                            return fail(address,"VFPU homogeneous transform output overlap is not implemented");
                    for(unsigned row=0;row<4u;++row)for(unsigned column=0;column<4u;++column)
                        if(output==matrixScalar(matrixView,row,column))
                            return fail(address,"VFPU homogeneous transform output overlap is not implemented");
                }
                std::array<std::uint32_t,4> vector{};
                for(unsigned lane=0;lane<inputCount;++lane)vector[lane]=vfpu[vectorScalar(vectorView,lane)];
                if(homogeneous)vector[3]=0x3f800000u;
                std::array<std::uint32_t,4> result{};
                for(unsigned row=0;row<4u;++row) {
                    std::array<std::uint32_t,4> matrix{};
                    for(unsigned lane=0;lane<4u;++lane)matrix[lane]=vfpu[matrixScalar(matrixView,row,lane)];
                    result[row]=storylandPspVfpuDot::evaluate(matrix,vector);
                }
                for(unsigned lane=0;lane<4u;++lane)vfpu[vectorScalar(destination,lane)]=result[lane];
                break;
            }
            // VCRSP.T computes each component with the VFPU dot datapath.
            // The final lane retains the fourth zero-times-target term,
            // which matters for infinity and NaN operands.
            // Based on PPSSPP's vfpu_cross, GPL-2.0-or-later:
            // https://github.com/hrydgard/ppsspp/blob/master/Core/MIPS/MIPSVFPUUtils.cpp
            if((word&0xff808080u)==0xf2808000u) {
                const unsigned destination=word&0x7fu,source=(word>>8u)&0x7fu,target=(word>>16u)&0x7fu;
                const auto scalar=[](unsigned view,unsigned lane) {
                    const unsigned matrix=view&0x1cu,axis=view&3u;
                    const unsigned component=((view&0x40u)?1u:0u)+lane;
                    return (view&0x20u)?matrix|(axis<<5u)|component:matrix|axis|(component<<5u);
                };
                std::array<std::uint32_t,4> s{},t{};
                for(unsigned lane=0;lane<3;++lane){s[lane]=vfpu[scalar(source,lane)];t[lane]=vfpu[scalar(target,lane)];}
                const std::array<std::uint32_t,4> t0={0u,t[2],t[1]^0x80000000u,0u};
                const std::array<std::uint32_t,4> t1={t[2]^0x80000000u,0u,t[0],0u};
                const std::array<std::uint32_t,4> t2={t[1],t[0]^0x80000000u,0u,t[2]};
                const std::array<std::uint32_t,3> result={storylandPspVfpuDot::evaluate(s,t0),
                    storylandPspVfpuDot::evaluate(s,t1),storylandPspVfpuDot::evaluate(s,t2)};
                for(unsigned lane=0;lane<3;++lane)vfpu[scalar(destination,lane)]=result[lane];
                break;
            }
            // VTFM3.T multiplies a three-element vector by a 3x3 matrix.
            // Offset matrix views and overlapping output have hardware-specific
            // behavior and stay unsupported; vector views may be shifted.
            if ((word & 0xff808080u) == 0xf1008000u) {
                const unsigned destination = word & 0x7fu;
                const unsigned matrixView = (word >> 8u) & 0x7fu;
                const unsigned vectorView = (word >> 16u) & 0x7fu;
                if (matrixView & 0x43u)
                    return fail(address, "Offset VFPU transform matrix view is not implemented");
                const auto vectorScalar = [](unsigned view, unsigned lane) {
                    const unsigned matrix = view & 0x1cu, axis = view & 3u;
                    const unsigned component = ((view & 0x40u) ? 1u : 0u) + lane;
                    return (view & 0x20u) ? matrix | (axis << 5u) | component :
                        matrix | axis | (component << 5u);
                };
                const auto matrixScalar = [](unsigned view, unsigned outer, unsigned inner) {
                    const unsigned matrix = view & 0x1cu;
                    return (view & 0x20u) ? matrix | inner | (outer << 5u) :
                        matrix | outer | (inner << 5u);
                };
                std::array<unsigned, 3> outputs{}, inputs{};
                for (unsigned lane = 0; lane < 3; ++lane) {
                    outputs[lane] = vectorScalar(destination, lane);
                    inputs[lane] = vectorScalar(vectorView, lane);
                }
                for (const auto output : outputs) {
                    for (const auto input : inputs) if (output == input)
                        return fail(address, "VFPU transform output overlap is not implemented");
                    for (unsigned outer = 0; outer < 3; ++outer)
                        for (unsigned inner = 0; inner < 3; ++inner)
                            if (output == matrixScalar(matrixView, outer, inner))
                                return fail(address, "VFPU transform output overlap is not implemented");
                }
                std::array<std::uint32_t, 4> vector{};
                for (unsigned lane = 0; lane < 3; ++lane) vector[lane] = vfpu[inputs[lane]];
                std::array<std::uint32_t, 3> result{};
                for (unsigned outer = 0; outer < 3; ++outer) {
                    std::array<std::uint32_t, 4> matrix{};
                    for (unsigned lane = 0; lane < 3; ++lane)
                        matrix[lane] = vfpu[matrixScalar(matrixView, outer, lane)];
                    result[outer] = storylandPspVfpuDot::evaluate(matrix, vector);
                }
                for (unsigned lane = 0; lane < 3; ++lane) vfpu[outputs[lane]] = result[lane];
                break;
            }
            // VROT.P builds a two-lane rotation vector from one scalar angle.
            // PSP's source/destination overlap has special sequential effects.
            if ((word & 0xffe08080u) == 0xf3a00080u) {
                const unsigned destination = word & 0x7fu;
                const unsigned source = (word >> 8u) & 0x7fu;
                const unsigned immediate = (word >> 16u) & 31u;
                const unsigned matrix = destination & 0x1cu;
                const unsigned axis = destination & 3u;
                const unsigned start = (destination & 0x40u) ? 2u : 0u;
                std::array<unsigned, 2> registers{};
                for (unsigned lane = 0; lane < 2; ++lane) {
                    const unsigned component = start + lane;
                    registers[lane] = (destination & 0x20u) ?
                        matrix | (axis << 5u) | component : matrix | axis | (component << 5u);
                    if (registers[lane] == source)
                        return fail(address, "VFPU rotate register overlap is not implemented");
                }
                std::uint32_t sine = storylandPspVfpuSine::evaluate(vfpu[source]);
                const std::uint32_t cosine = storylandPspVfpuSine::evaluate(vfpu[source], true);
                if (immediate & 16u) sine ^= 0x80000000u;
                const unsigned sineLane = (immediate >> 2u) & 3u;
                const unsigned cosineLane = immediate & 3u;
                std::array<std::uint32_t, 4> result{};
                if (sineLane == cosineLane) result.fill(sine);
                else result[sineLane] = sine;
                result[cosineLane] = cosine;
                for (unsigned lane = 0; lane < 2; ++lane) vfpu[registers[lane]] = result[lane];
                break;
            }
            // Unprefixed VMMUL.Q using complete, unoffset matrix views.
            if ((word & 0xff808080u) == 0xf0008080u) {
                const unsigned destination = word & 0x7fu;
                const unsigned source = (word >> 8u) & 0x7fu;
                const unsigned target = (word >> 16u) & 0x7fu;
                if ((destination | source | target) & 0x43u) {
                    return fail(address, "Offset VFPU matrix views are not implemented");
                }
                if ((destination & 0x1cu) == (source & 0x1cu) ||
                    (destination & 0x1cu) == (target & 0x1cu)) {
                    return fail(address, "VFPU matrix multiply output overlap is not implemented");
                }
                const auto scalar = [](unsigned view, unsigned outer, unsigned inner) {
                    const unsigned matrix = view & 0x1cu;
                    return (view & 0x20u) ? matrix | inner | (outer << 5u) :
                        matrix | outer | (inner << 5u);
                };
                std::array<std::uint32_t, 16> result{};
                for (unsigned outer = 0; outer < 4; ++outer) {
                    for (unsigned column = 0; column < 4; ++column) {
                        std::array<std::uint32_t, 4> left{}, right{};
                        for (unsigned lane = 0; lane < 4; ++lane) {
                            left[lane] = vfpu[scalar(source, column, lane)];
                            right[lane] = vfpu[scalar(target, outer, lane)];
                        }
                        result[outer * 4 + column] = storylandPspVfpuDot::evaluate(left, right);
                    }
                }
                for (unsigned outer = 0; outer < 4; ++outer)
                    for (unsigned column = 0; column < 4; ++column)
                        vfpu[scalar(destination, outer, column)] = result[outer * 4 + column];
                break;
            }
            // VMIDT.T / VMIDT.Q initialize unoffset matrix views. Transpose
            // does not change the values of the identity matrix.
            const auto destination = word & 0x7fu;
            const auto matrixOpcode=word & 0xffffff80u;
            if ((matrixOpcode != 0xf3838000u && matrixOpcode != 0xf3838080u) ||
                (destination & 0x43u)) {
                supported = false;
                break;
            }
            const auto matrix = destination & 0x1cu;
            const unsigned count=matrixOpcode==0xf3838000u?3u:4u;
            for (unsigned row = 0; row < count; ++row)
                for (unsigned column = 0; column < count; ++column)
                    vfpu[matrix | (row << 5u) | column] = row == column ? 0x3f800000u : 0u;
            break;
        }
        case 0x3d: {
            // SVL.Q / SVR.Q write the selected whole words of an aligned quad.
            // The low two address bits are ignored by these instructions.
            const unsigned vector=rt|((word&1u)<<5);
            const auto offset=std::int32_t(std::int16_t(word&0xfffcu));
            const std::uint32_t target=(gpr[rs]+std::uint32_t(offset))&~3u;
            const std::uint32_t base=target&~15u;
            const unsigned position=(target>>2)&3u;
            const bool right=(word&2u)!=0;
            const unsigned count=right?4u-position:position+1u;
            const unsigned firstMemory=right?position:0u;
            const unsigned firstLane=right?0u:4u-count;
            std::array<std::uint32_t,4> words{};
            for(unsigned i=0;i<count;++i) {
                if(!bus.read32(base+4u*(firstMemory+i),words[i]))
                    return fail(address,"VFPU partial quad write unavailable");
            }
            const unsigned matrix=vector&0x1cu;
            const unsigned axis=vector&3u;
            for(unsigned i=0;i<count;++i) {
                const unsigned lane=firstLane+i;
                const unsigned scalar=(vector&0x20u)?
                    matrix|(axis<<5)|lane:matrix|axis|(lane<<5);
                words[i]=vfpu[scalar];
            }
            for(unsigned i=0;i<count;++i) {
                if(!bus.write32(base+4u*(firstMemory+i),words[i]))
                    return fail(address,"VFPU partial quad write unavailable");
            }
            break;
        }
        case 0x36: case 0x3e: {
            if(op==0x36&&(word&2u)){supported=false;break;}
            const unsigned vector=rt|((word&1u)<<5);
            const auto offset=std::int32_t(std::int16_t(word&0xfffcu));
            const auto target=gpr[rs]+std::uint32_t(offset);
            if(target&15u)return fail(address,"VFPU quad address is not aligned");
            std::array<std::uint32_t,4> lanes{};
            for(unsigned lane=0;lane<4;++lane) {
                if(!bus.read32(target+lane*4u,lanes[lane]))
                    return fail(address,op==0x36?"VFPU quad read unavailable":"VFPU quad write unavailable");
            }
            const unsigned matrix=vector&0x1cu;
            const unsigned axis=vector&3u;
            for(unsigned lane=0;lane<4;++lane) {
                const unsigned scalar=(vector&0x20u)?
                    matrix|(axis<<5)|lane:matrix|axis|(lane<<5);
                if(op==0x36)vfpu[scalar]=lanes[lane];
                else if(!bus.write32(target+lane*4u,vfpu[scalar]))
                    return fail(address,"VFPU quad write unavailable");
            }
            break;
        }
        case 0x39:if(!bus.write32(memAddress,fpr[rt]))return fail(address,"FPU memory write unavailable");break;
        default:supported=false;break;
        }
        if(!supported)return fail(address,"unsupported Allegrex instruction");
        gpr[0]=0;++instructions;return true;
    }
private:
    bool fail(std::uint32_t address,const char* reason) {
        pc=address;nextPc_=address+4;delay_=false;halted=true;
        error=std::string(reason)+" at PC "+std::to_string(address);return false;
    }
    std::uint32_t nextPc_=4;
    bool delay_=false;
};
