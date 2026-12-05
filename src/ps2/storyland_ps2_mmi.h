#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

// A deliberately limited R5900 packed-integer interpreter. Register must
// provide uint64_t `lo` and `hi` fields, with lane zero in the low bits.
// Returns false without changing state for an instruction not handled here.
template <typename Register>
inline bool storylandPs2ExecuteMmi(uint32_t instruction, std::array<Register, 32>& registers,
    uint64_t& hi, uint64_t& lo) {
    (void)hi;
    (void)lo;
    if ((instruction >> 26) != 0x1cu) return false;
    const unsigned sourceIndex = (instruction >> 21) & 31u;
    const unsigned targetIndex = (instruction >> 16) & 31u;
    const unsigned destinationIndex = (instruction >> 11) & 31u;
    const unsigned subfunction = (instruction >> 6) & 31u;
    const unsigned function = instruction & 63u;
    const Register zero{};
    const Register source = sourceIndex ? registers[sourceIndex] : zero;
    const Register target = targetIndex ? registers[targetIndex] : zero;
    Register result{};

    enum class Operation {
        Add, Subtract, GreaterSigned, Equal, MaximumSigned, MinimumSigned,
        AddSignedSaturate, SubtractSignedSaturate, AddUnsignedSaturate,
        SubtractUnsignedSaturate, LeftShift, RightShift, RightShiftSigned
    };
    Operation operation = Operation::Add;
    unsigned laneBits = 0;
    bool bitwise = false;
    unsigned bitwiseFunction = 0;
    if (function == 0x08u) {
        switch (subfunction) {
        case 0x00: laneBits=32; operation=Operation::Add; break;
        case 0x01: laneBits=32; operation=Operation::Subtract; break;
        case 0x02: laneBits=32; operation=Operation::GreaterSigned; break;
        case 0x03: laneBits=32; operation=Operation::MaximumSigned; break;
        case 0x04: laneBits=16; operation=Operation::Add; break;
        case 0x05: laneBits=16; operation=Operation::Subtract; break;
        case 0x06: laneBits=16; operation=Operation::GreaterSigned; break;
        case 0x07: laneBits=16; operation=Operation::MaximumSigned; break;
        case 0x08: laneBits=8; operation=Operation::Add; break;
        case 0x09: laneBits=8; operation=Operation::Subtract; break;
        case 0x0a: laneBits=8; operation=Operation::GreaterSigned; break;
        case 0x10: laneBits=32; operation=Operation::AddSignedSaturate; break;
        case 0x11: laneBits=32; operation=Operation::SubtractSignedSaturate; break;
        case 0x14: laneBits=16; operation=Operation::AddSignedSaturate; break;
        case 0x15: laneBits=16; operation=Operation::SubtractSignedSaturate; break;
        case 0x18: laneBits=8; operation=Operation::AddSignedSaturate; break;
        case 0x19: laneBits=8; operation=Operation::SubtractSignedSaturate; break;
        default: return false;
        }
    } else if (function == 0x28u) {
        switch (subfunction) {
        case 0x02: laneBits=32; operation=Operation::Equal; break;
        case 0x03: laneBits=32; operation=Operation::MinimumSigned; break;
        case 0x06: laneBits=16; operation=Operation::Equal; break;
        case 0x07: laneBits=16; operation=Operation::MinimumSigned; break;
        case 0x0a: laneBits=8; operation=Operation::Equal; break;
        case 0x10: laneBits=32; operation=Operation::AddUnsignedSaturate; break;
        case 0x11: laneBits=32; operation=Operation::SubtractUnsignedSaturate; break;
        case 0x14: laneBits=16; operation=Operation::AddUnsignedSaturate; break;
        case 0x15: laneBits=16; operation=Operation::SubtractUnsignedSaturate; break;
        case 0x18: laneBits=8; operation=Operation::AddUnsignedSaturate; break;
        case 0x19: laneBits=8; operation=Operation::SubtractUnsignedSaturate; break;
        default: return false;
        }
    } else if ((function == 0x09u || function == 0x29u) &&
        (subfunction == 0x12u || subfunction == 0x13u)) {
        bitwise = true;
        bitwiseFunction = (function == 0x09u ? 0u : 2u) + (subfunction - 0x12u);
    } else {
        switch (function) {
        case 0x34: laneBits=16; operation=Operation::LeftShift; break;
        case 0x36: laneBits=16; operation=Operation::RightShift; break;
        case 0x37: laneBits=16; operation=Operation::RightShiftSigned; break;
        case 0x3c: laneBits=32; operation=Operation::LeftShift; break;
        case 0x3e: laneBits=32; operation=Operation::RightShift; break;
        case 0x3f: laneBits=32; operation=Operation::RightShiftSigned; break;
        default: return false;
        }
        if (sourceIndex != 0) return false;
    }
    if (bitwise) {
        const auto apply = [&](uint64_t left, uint64_t right) {
            switch (bitwiseFunction) {
            case 0: return left & right;
            case 1: return left ^ right;
            case 2: return left | right;
            default: return ~(left | right);
            }
        };
        result.lo = apply(source.lo, target.lo);
        result.hi = apply(source.hi, target.hi);
    } else {
        const uint64_t range = uint64_t(1) << laneBits;
        const uint64_t mask = range - 1;
        const uint64_t sign = range >> 1;
        const int64_t signedMinimum = -int64_t(sign);
        const int64_t signedMaximum = int64_t(sign - 1);
        for (unsigned lane = 0; lane < 128 / laneBits; ++lane) {
            const unsigned bit = (lane * laneBits) & 63u;
            const bool upper = lane * laneBits >= 64;
            const uint64_t first = ((upper ? source.hi : source.lo) >> bit) & mask;
            const uint64_t second = ((upper ? target.hi : target.lo) >> bit) & mask;
            const int64_t signedFirst = first & sign ? int64_t(first) - int64_t(range) : int64_t(first);
            const int64_t signedSecond = second & sign ? int64_t(second) - int64_t(range) : int64_t(second);
            uint64_t value = 0;
            switch (operation) {
            case Operation::Add: value = first + second; break;
            case Operation::Subtract: value = first - second; break;
            case Operation::GreaterSigned: value = signedFirst > signedSecond ? mask : 0; break;
            case Operation::Equal: value = first == second ? mask : 0; break;
            case Operation::MaximumSigned: value = uint64_t(std::max(signedFirst, signedSecond)); break;
            case Operation::MinimumSigned: value = uint64_t(std::min(signedFirst, signedSecond)); break;
            case Operation::AddSignedSaturate:
                value = uint64_t(std::clamp(signedFirst + signedSecond, signedMinimum, signedMaximum)); break;
            case Operation::SubtractSignedSaturate:
                value = uint64_t(std::clamp(signedFirst - signedSecond, signedMinimum, signedMaximum)); break;
            case Operation::AddUnsignedSaturate: value = std::min(first + second, mask); break;
            case Operation::SubtractUnsignedSaturate: value = first > second ? first - second : 0; break;
            case Operation::LeftShift: value = second << (subfunction & (laneBits-1)); break;
            case Operation::RightShift: value = second >> (subfunction & (laneBits-1)); break;
            case Operation::RightShiftSigned: {
                const unsigned shift = subfunction & (laneBits-1);
                value = second >> shift;
                if ((second & sign) && shift) value |= mask ^ (mask >> shift);
                break;
            }
            }
            if (upper) result.hi |= (value & mask) << bit;
            else result.lo |= (value & mask) << bit;
        }
    }
    if (destinationIndex) registers[destinationIndex] = result;
    return true;
}
