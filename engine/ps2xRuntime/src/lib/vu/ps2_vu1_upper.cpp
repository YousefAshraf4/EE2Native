#include "ps2_vu1_detail.h"

// The upper instructions: the four multiply-add units, conversions, MAX and MINI, CLIP.
//
// The arithmetic is that of the EE's FPU (see ps2_runtime_macros.h). The host computes the four lanes at once; lanes
// whose result is too large for a host float are computed again in double.
//
// Flags are kept as Z | S << 4 | U << 8 | O << 12 with four lanes each.

namespace
{
    enum class Operand
    {
        Vector, // VF[ft]
        Scalar  // one lane of VF[ft], Q or I
    };

    enum class Arithmetic
    {
        Add,
        Sub,
        Mul,
        Madd,
        Msub
    };

    __m128 signs() { return _mm_castsi128_ps(_mm_set1_epi32(INT32_MIN)); }
    __m128 negated(__m128 a) { return _mm_xor_ps(a, signs()); }

    template <Operand B>
    __m128 operandB(const VuCore &vu, const VuPair &pair)
    {
        if constexpr (B == Operand::Vector)
            return vu.vector(pair.upperT);
        else
            return _mm_set1_ps(vu.scalar(pair.upperT));
    }

    bool tooLarge(__m128 result, __m128 mask)
    {
        const __m128i magnitude = _mm_and_si128(_mm_castps_si128(_mm_and_ps(result, mask)), _mm_set1_epi32(0x7FFFFFFF));
        return _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpgt_epi32(magnitude, _mm_set1_epi32(0x7F7FFFFE)))) != 0;
    }

    uint32_t exactFlags(double exact)
    {
        const double magnitude = std::fabs(exact);
        uint32_t flags = std::signbit(exact) ? 0x10u : 0u;
        if (magnitude < 0x1p-126)
            flags |= magnitude == 0.0 ? 0x1u : 0x101u;
        else if (magnitude >= 0x1p129)
            flags |= 0x1000u;
        return flags;
    }

    PS2_FLOAT_NOINLINE __m128 slowProduct(__m128 a, __m128 b, uint32_t &flags)
    {
        alignas(16) float x[4], y[4];
        _mm_store_ps(x, a);
        _mm_store_ps(y, b);
        flags = 0u;
        for (int lane = 0; lane < 4; ++lane)
        {
            const double exact = ps2_to_double(x[lane]) * ps2_to_double(y[lane]);
            x[lane] = ps2_from_double(exact);
            flags |= exactFlags(exact) << lane;
        }
        return _mm_load_ps(x);
    }

    // `product` tells that b is a product: one that was too large decides the result.
    PS2_FLOAT_NOINLINE __m128 slowSum(__m128 a, __m128 b, bool product, uint32_t &flags)
    {
        alignas(16) float x[4], y[4];
        _mm_store_ps(x, a);
        _mm_store_ps(y, b);
        flags = 0u;
        for (int lane = 0; lane < 4; ++lane)
        {
            const uint32_t bits = std::bit_cast<uint32_t>(y[lane]);
            if (product && (bits & PS2_FLOAT_MAX_BITS) == PS2_FLOAT_MAX_BITS)
            {
                x[lane] = y[lane];
                flags |= (0x1000u | (bits >> 31 << 4)) << lane;
                continue;
            }
            ps2_fadder(x[lane], y[lane]);
            const double exact = ps2_to_double(x[lane]) + ps2_to_double(y[lane]);
            x[lane] = ps2_from_double(exact);
            flags |= exactFlags(exact) << lane;
        }
        return _mm_load_ps(x);
    }

    __m128 multiply(__m128 a, __m128 b, __m128 mask, uint32_t &flags)
    {
        const __m128 result = _mm_mul_ps(a, b);
        if (tooLarge(result, mask))
            return slowProduct(a, b, flags);
        const __m128 none = _mm_setzero_ps();
        const __m128 zero = _mm_cmpeq_ps(result, none);
        // Zero from two numbers that are not: too small.
        const __m128 small = _mm_and_ps(zero, _mm_and_ps(_mm_cmpneq_ps(a, none), _mm_cmpneq_ps(b, none)));
        flags = static_cast<uint32_t>(_mm_movemask_ps(zero) | _mm_movemask_ps(result) << 4 | _mm_movemask_ps(small) << 8);
        return result;
    }

    __m128 add(__m128 a, __m128 b, __m128 mask, bool product, uint32_t &flags)
    {
        const __m128 x = ps2_vadder(a, b), y = ps2_vadder(b, a);
        const __m128 result = _mm_add_ps(x, y);
        if (tooLarge(result, mask))
            return slowSum(a, b, product, flags);
        const __m128 zero = _mm_cmpeq_ps(result, _mm_setzero_ps());
        const __m128 small = _mm_and_ps(zero, _mm_cmpneq_ps(x, negated(y)));
        flags = static_cast<uint32_t>(_mm_movemask_ps(zero) | _mm_movemask_ps(result) << 4 | _mm_movemask_ps(small) << 8);
        return result;
    }

    void finish(VuCore &vu, const VuPair &pair, __m128 result, uint32_t flags, uint32_t product)
    {
        vu.addFlags(VuFlagMac | VuFlagStatus, (flags | product << 16) & (pair.upperLanes * 0x11111111u));
        vu.write(pair.upperD, result, pair.upperMask);
    }

    template <Arithmetic Op, Operand B>
    void arithmetic(VuCore &vu, const VuPair &pair)
    {
        const __m128 a = vu.vector(pair.upperS);
        const __m128 b = operandB<B>(vu, pair);
        uint32_t flags = 0u, product = 0u;
        __m128 result;
        if constexpr (Op == Arithmetic::Add)
            result = add(a, b, pair.upperMask, false, flags);
        else if constexpr (Op == Arithmetic::Sub)
            result = add(a, negated(b), pair.upperMask, false, flags);
        else if constexpr (Op == Arithmetic::Mul)
            result = multiply(a, b, pair.upperMask, flags);
        else
        {
            const __m128 part = multiply(a, b, pair.upperMask, product);
            result = add(vu.vector(VuOffsetAcc), Op == Arithmetic::Msub ? negated(part) : part, pair.upperMask, true, flags);
        }
        finish(vu, pair, result, flags, product);
    }

    // The two halves of a cross product. The fourth lane is zero.
    void outerProduct(const VuCore &vu, const VuPair &pair, __m128 &a, __m128 &b)
    {
        const __m128 s = vu.vector(pair.upperS), t = vu.vector(pair.upperT);
        const __m128 lanes = vuLaneMask(7u);
        a = _mm_and_ps(lanes, _mm_shuffle_ps(s, s, _MM_SHUFFLE(3, 0, 2, 1)));
        b = _mm_and_ps(lanes, _mm_shuffle_ps(t, t, _MM_SHUFFLE(3, 1, 0, 2)));
    }

    void opmula(VuCore &vu, const VuPair &pair)
    {
        __m128 a, b;
        outerProduct(vu, pair, a, b);
        uint32_t flags = 0u;
        const __m128 result = multiply(a, b, pair.upperMask, flags);
        finish(vu, pair, result, flags, 0u);
    }

    void opmsub(VuCore &vu, const VuPair &pair)
    {
        __m128 a, b;
        outerProduct(vu, pair, a, b);
        uint32_t flags = 0u, product = 0u;
        const __m128 part = multiply(a, b, pair.upperMask, product);
        const __m128 result = add(vu.vector(VuOffsetAcc), negated(part), pair.upperMask, true, flags);
        finish(vu, pair, result, flags, product);
    }

    // MAX and MINI compare the bits, so denormals and the largest numbers are ordinary values to them.
    template <bool Max, Operand B>
    void minMax(VuCore &vu, const VuPair &pair)
    {
        const __m128 a = vu.vector(pair.upperS), b = operandB<B>(vu, pair);
        const auto order = [](__m128 value)
        {
            const __m128i bits = _mm_castps_si128(value);
            return _mm_xor_si128(bits, _mm_srli_epi32(_mm_srai_epi32(bits, 31), 1));
        };
        const __m128 greater = _mm_castsi128_ps(_mm_cmpgt_epi32(order(a), order(b)));
        vu.write(pair.upperD, Max ? PS2_BLENDV_PS(b, a, greater) : PS2_BLENDV_PS(a, b, greater), pair.upperMask);
    }

    void abs(VuCore &vu, const VuPair &pair)
    {
        vu.write(pair.upperD, _mm_andnot_ps(signs(), vu.vector(pair.upperS)), pair.upperMask);
    }

    template <int Bits>
    void itof(VuCore &vu, const VuPair &pair)
    {
        const __m128 value = _mm_cvtepi32_ps(_mm_castps_si128(vu.vector(pair.upperS)));
        vu.write(pair.upperD, _mm_mul_ps(value, _mm_set1_ps(1.0f / static_cast<float>(1 << Bits))), pair.upperMask);
    }

    template <int Bits>
    void ftoi(VuCore &vu, const VuPair &pair)
    {
        const __m128 value = vu.vector(pair.upperS);
        const __m128i result = _mm_cvttps_epi32(_mm_mul_ps(value, _mm_set1_ps(static_cast<float>(1 << Bits))));
        // The host gives 0x80000000 for everything out of range; for large positive numbers the PS2 gives 0x7FFFFFFF.
        const __m128i outside = _mm_cmpeq_epi32(result, _mm_set1_epi32(INT32_MIN));
        const __m128i negative = _mm_srai_epi32(_mm_castps_si128(value), 31);
        vu.write(pair.upperD, _mm_castsi128_ps(_mm_xor_si128(result, _mm_andnot_si128(negative, outside))), pair.upperMask);
    }

    void clip(VuCore &vu, const VuPair &pair)
    {
        const uint32_t w = std::bit_cast<uint32_t>(vu.scalar(pair.upperT));
        const __m128i limit = _mm_set1_epi32(
            (w & PS2_FLOAT_EXP_MASK) != 0u ? static_cast<int32_t>(w & PS2_FLOAT_MAX_BITS) : 0x007FFFFF);
        const __m128 value = vu.vector(pair.upperS);
        const auto outside = [limit](__m128 side)
        {
            return static_cast<uint32_t>(_mm_movemask_ps(_mm_castsi128_ps(_mm_cmpgt_epi32(_mm_castps_si128(side), limit))));
        };
        static constexpr uint8_t spread[8] = {0x00, 0x01, 0x04, 0x05, 0x10, 0x11, 0x14, 0x15};
        const uint32_t flags = spread[outside(value) & 7u] | static_cast<uint32_t>(spread[outside(negated(value)) & 7u]) << 1;
        vu.workingClip = ((vu.workingClip << 6) | flags) & 0xFFFFFFu;
        vu.addFlags(VuFlagClip, vu.workingClip);
    }

    template <Operand B>
    VuHandler arithmeticHandler(Arithmetic op)
    {
        switch (op)
        {
        case Arithmetic::Add:
            return arithmetic<Arithmetic::Add, B>;
        case Arithmetic::Sub:
            return arithmetic<Arithmetic::Sub, B>;
        case Arithmetic::Mul:
            return arithmetic<Arithmetic::Mul, B>;
        case Arithmetic::Madd:
            return arithmetic<Arithmetic::Madd, B>;
        default:
            return arithmetic<Arithmetic::Msub, B>;
        }
    }
}

void vuDecodeUpper(VuPair &pair, uint32_t instruction)
{
    const uint32_t lanes = vuFieldLanes(instruction);
    const uint32_t s = vuFieldS(instruction), t = vuFieldT(instruction);
    const uint32_t low = instruction & 0x3Fu;
    const bool special = low >= 0x3Cu;
    const uint32_t op = special ? vuSpecial(instruction) : low;

    pair.upper = nullptr;
    pair.upperLanes = static_cast<uint8_t>(lanes);
    pair.upperMask = vuLaneMask(lanes);
    pair.upperS = static_cast<uint16_t>(vuOffset(s));
    pair.upperT = static_cast<uint16_t>(vuOffset(t));
    pair.upperD = VuOffsetAcc;

    const auto writes = [&](uint32_t reg)
    {
        pair.upperD = static_cast<uint16_t>(vuTargetOffset(reg));
        vuAddLanes(pair.writes, reg, lanes);
    };
    const auto readsLane = [&](uint32_t lane)
    {
        pair.upperT = static_cast<uint16_t>(vuOffset(t) + lane * 4u);
        vuAddLanes(pair.reads, t, 1u << lane);
    };
    const auto readsQ = [&]()
    {
        pair.upperT = offsetof(VU1State, q);
        pair.flags |= VuPairReadsQ;
    };
    const auto readsI = [&]() { pair.upperT = offsetof(VU1State, i); };

    if (!special && op > 0x2Fu)
    {
        pair.flags |= VuPairReservedUpper;
        return;
    }

    if (special && op >= 0x10u && op <= 0x17u)
    {
        static constexpr VuHandler conversions[8] = {itof<0>, itof<4>, itof<12>, itof<15>, ftoi<0>, ftoi<4>, ftoi<12>, ftoi<15>};
        pair.upper = conversions[op - 0x10u];
        vuAddLanes(pair.reads, s, lanes);
        writes(t);
        return;
    }
    if (special && op == 0x1Du)
    {
        pair.upper = abs;
        vuAddLanes(pair.reads, s, lanes);
        writes(t);
        return;
    }
    if (special && op == 0x1Fu)
    {
        pair.upper = clip;
        vuAddLanes(pair.reads, s, 7u);
        readsLane(3u);
        return;
    }
    if (special && (op == 0x2Fu || op == 0x30u)) // NOP
        return;
    if (special && (op > 0x30u || op == 0x2Bu))
    {
        pair.flags |= VuPairReservedUpper;
        return;
    }

    // What is left has the same order in both groups: the special one writes ACC, the other one VF[fd].
    if (!special)
        writes(vuFieldD(instruction));
    vuAddLanes(pair.reads, s, lanes);

    const bool minimum = !special && ((op >= 0x14u && op <= 0x17u) || op == 0x1Fu || op == 0x2Fu);
    const bool maximum = !special && ((op >= 0x10u && op <= 0x13u) || op == 0x1Du || op == 0x2Bu);
    bool scalar = true;
    Arithmetic kind = Arithmetic::Mul;
    if (op < 0x20u)
    {
        static constexpr Arithmetic groups[4] = {Arithmetic::Add, Arithmetic::Sub, Arithmetic::Madd, Arithmetic::Msub};
        if (op < 0x10u)
            kind = groups[op >> 2];
        if (op < 0x1Cu)
            readsLane(op & 3u);
        else if (op == 0x1Cu)
            readsQ();
        else
            readsI();
    }
    else if (op < 0x28u)
    {
        static constexpr Arithmetic groups[4] = {Arithmetic::Add, Arithmetic::Madd, Arithmetic::Sub, Arithmetic::Msub};
        kind = groups[((op >> 1) & 2u) | (op & 1u)];
        if ((op & 2u) != 0u)
            readsI();
        else
            readsQ();
    }
    else
    {
        static constexpr Arithmetic groups[8] = {Arithmetic::Add, Arithmetic::Madd, Arithmetic::Mul, Arithmetic::Mul,
                                                 Arithmetic::Sub, Arithmetic::Msub, Arithmetic::Mul, Arithmetic::Mul};
        kind = groups[op & 7u];
        scalar = false;
        vuAddLanes(pair.reads, t, op == 0x2Eu ? 7u : lanes);
    }

    if (minimum)
        pair.upper = scalar ? minMax<false, Operand::Scalar> : minMax<false, Operand::Vector>;
    else if (maximum)
        pair.upper = scalar ? minMax<true, Operand::Scalar> : minMax<true, Operand::Vector>;
    else if (lanes == 0u) // changes neither a register nor a flag
        pair.upper = nullptr;
    else if (op == 0x2Eu)
        pair.upper = special ? opmula : opmsub;
    else
        pair.upper = scalar ? arithmeticHandler<Operand::Scalar>(kind) : arithmeticHandler<Operand::Vector>(kind);
}
