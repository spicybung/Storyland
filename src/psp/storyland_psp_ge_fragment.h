#pragma once

#include <cstdint>

// Stencil shares the framebuffer alpha bits. The stored value supplied to this
// helper is expanded to eight bits; format selects its actual precision.
struct StorylandPspGeFragmentState {
    bool alphaTest = false;
    bool stencilTest = false;
    bool depthTest = false;
    bool depthWrite = true;
    std::uint8_t alphaFunction = 1;
    std::uint8_t alphaReference = 0;
    std::uint8_t alphaMask = 0xff;
    std::uint8_t stencilFunction = 1;
    std::uint8_t stencilReference = 0;
    std::uint8_t stencilMask = 0xff;
    // PSP pixel mask bits set to one preserve the corresponding destination bit.
    std::uint8_t stencilWriteMask = 0;
    std::uint8_t stencilFail = 0;
    std::uint8_t stencilDepthFail = 0;
    std::uint8_t stencilPass = 0;
    std::uint8_t depthFunction = 1;
    std::uint8_t framebufferFormat = 3;
};

struct StorylandPspGeFragmentResult {
    bool supported = false;
    bool colorPass = false;
    bool depthWrite = false;
    bool stencilWrite = false;
    std::uint16_t depth = 0;
    std::uint8_t stencil = 0;
};

inline bool storylandPspGeCompare(unsigned function, unsigned left, unsigned right) {
    switch (function) {
    case 0: return false;
    case 1: return true;
    case 2: return left == right;
    case 3: return left != right;
    case 4: return left < right;
    case 5: return left <= right;
    case 6: return left > right;
    case 7: return left >= right;
    default: return false;
    }
}

// GE blending affects RGB only; framebuffer alpha is used by the stencil path.
// Factors 6 through 9 have doubled-alpha hardware behaviour and remain
// unsupported until their clamping and rounding are verified on hardware.
inline bool storylandPspGeBlendColor(std::uint32_t mode, std::uint32_t fixedSource,
    std::uint32_t fixedDestination, std::uint32_t source, std::uint32_t destination,
    unsigned framebufferFormat, std::uint32_t& output) {
    const unsigned sourceFactor = mode & 15u;
    const unsigned destinationFactor = (mode >> 4u) & 15u;
    const unsigned operation = (mode >> 8u) & 15u;
    if (operation > 5 || (operation < 3 &&
        ((sourceFactor >= 6 && sourceFactor <= 9) ||
         (destinationFactor >= 6 && destinationFactor <= 9)))) return false;
    const unsigned sourceAlpha = source >> 24u;
    const unsigned destinationAlpha = framebufferFormat == 0 ? 0u : destination >> 24u;
    const auto factor = [&](unsigned kind, unsigned sourceColor, unsigned destinationColor,
                            unsigned fixedColor, bool forSource) -> unsigned {
        switch (kind) {
        case 0: return forSource ? destinationColor : sourceColor;
        case 1: return 255u - (forSource ? destinationColor : sourceColor);
        case 2: return sourceAlpha;
        case 3: return 255u - sourceAlpha;
        case 4: return destinationAlpha;
        case 5: return 255u - destinationAlpha;
        default: return fixedColor;
        }
    };
    std::uint32_t result = source & 0xff000000u;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        const unsigned s = (source >> shift) & 255u;
        const unsigned d = (destination >> shift) & 255u;
        unsigned channel = 0;
        if (operation == 3) channel = s < d ? s : d;
        else if (operation == 4) channel = s > d ? s : d;
        else if (operation == 5) channel = s > d ? s - d : d - s;
        else {
            const int a = int(s * factor(sourceFactor,s,d,(fixedSource >> shift) & 255u,true));
            const int b = int(d * factor(destinationFactor,s,d,(fixedDestination >> shift) & 255u,false));
            const int value = operation == 0 ? a + b : operation == 1 ? a - b : b - a;
            channel = value <= 0 ? 0u : value >= 255 * 255 ? 255u : unsigned(value / 255);
        }
        result |= channel << shift;
    }
    output = result;
    return true;
}

inline StorylandPspGeFragmentResult storylandPspGeTestFragment(
    const StorylandPspGeFragmentState& state, std::uint8_t sourceAlpha,
    std::uint16_t sourceDepth, std::uint16_t targetDepth, std::uint8_t targetStencil) {
    StorylandPspGeFragmentResult result;
    result.depth = targetDepth;
    result.stencil = targetStencil;
    if (state.framebufferFormat > 3 || (state.alphaTest && state.alphaFunction > 7) ||
        (state.depthTest && state.depthFunction > 7) ||
        (state.stencilTest && (state.stencilFunction > 7 || state.stencilFail > 5 ||
                               state.stencilDepthFail > 5 || state.stencilPass > 5))) {
        return result;
    }
    result.supported = true;
    if (state.alphaTest && !storylandPspGeCompare(state.alphaFunction,
            sourceAlpha & state.alphaMask, state.alphaReference & state.alphaMask)) {
        return result;
    }

    // 565 has no alpha storage; its stencil reads as zero and cannot be written.
    const unsigned bits = state.framebufferFormat == 0 ? 0 :
                          state.framebufferFormat == 1 ? 1 :
                          state.framebufferFormat == 2 ? 4 : 8;
    const unsigned shift = 8 - bits;
    const unsigned maximum = bits ? ((1u << bits) - 1u) : 0;
    const unsigned stored = bits ? (targetStencil >> shift) : 0;
    const unsigned reference = bits ? (state.stencilReference >> shift) : 0;
    const unsigned mask = bits ? (state.stencilMask >> shift) : 0;
    const bool stencilPass = !state.stencilTest || storylandPspGeCompare(
        state.stencilFunction, reference & mask, stored & mask);
    const bool depthPass = !state.depthTest || storylandPspGeCompare(
        state.depthFunction, sourceDepth, targetDepth);

    if (state.stencilTest && bits) {
        const auto operation = !stencilPass ? state.stencilFail :
                               !depthPass ? state.stencilDepthFail : state.stencilPass;
        unsigned value = stored;
        switch (operation) {
        case 0: break;
        case 1: value = 0; break;
        case 2: value = reference; break;
        case 3: value = stored ^ maximum; break;
        case 4: value = stored < maximum ? stored + 1 : maximum; break;
        case 5: value = stored ? stored - 1 : 0; break;
        }
        const unsigned preserve = state.stencilWriteMask >> shift;
        value = (value & ~preserve) | (stored & preserve);
        // Replicate the stored channel bits as the framebuffer decoder does.
        if (bits == 1) result.stencil = value ? 255 : 0;
        else if (bits == 4) result.stencil = std::uint8_t(value * 17);
        else result.stencil = std::uint8_t(value);
        result.stencilWrite = value != stored;
    }
    if (!stencilPass || !depthPass) return result;
    result.colorPass = true;
    if (state.depthTest && state.depthWrite) {
        result.depth = sourceDepth;
        result.depthWrite = true;
    }
    return result;
}
