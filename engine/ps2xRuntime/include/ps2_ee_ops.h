#ifndef PS2_EE_OPS_H
#define PS2_EE_OPS_H

// EE2Native: R5900 multimedia (MMI) and VU0 macro mode operations that need more than one host instruction.
// Recompiled code and the interpreter both call these, so the two always agree. Results follow the EE Core
// Instruction Set Manual and the recordings from a real console in ps2autotests (see ps2xTest/hardware).
// Included at the end of ps2_runtime_macros.h.

// HI and LO are 128-bit registers here: hi1:hi and lo1:lo.
inline __m128i ps2_get_hi(const R5900Context *ctx)
{
    return _mm_set_epi64x(static_cast<long long>(ctx->hi1), static_cast<long long>(ctx->hi));
}

inline __m128i ps2_get_lo(const R5900Context *ctx)
{
    return _mm_set_epi64x(static_cast<long long>(ctx->lo1), static_cast<long long>(ctx->lo));
}

inline void ps2_set_hi(R5900Context *ctx, __m128i v)
{
    ctx->hi = static_cast<uint64_t>(PS2_EXTRACT_EPI64_0(v));
    ctx->hi1 = static_cast<uint64_t>(PS2_EXTRACT_EPI64_1(v));
}

inline void ps2_set_lo(R5900Context *ctx, __m128i v)
{
    ctx->lo = static_cast<uint64_t>(PS2_EXTRACT_EPI64_0(v));
    ctx->lo1 = static_cast<uint64_t>(PS2_EXTRACT_EPI64_1(v));
}

inline uint64_t ps2_sext32(uint64_t v)
{
    return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(static_cast<uint32_t>(v))));
}

// ---- Word multiply: words 0 and 2, one 64-bit product for each half of the registers ----

enum class Ps2WordMul
{
    Set,
    Add,
    Sub
};

template <bool Signed>
inline uint64_t ps2_mul_word(__m128i a, __m128i b, int half)
{
    alignas(16) uint32_t x[4], y[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(x), a);
    _mm_store_si128(reinterpret_cast<__m128i *>(y), b);
    if constexpr (Signed)
        return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(x[half * 2])) * static_cast<int32_t>(y[half * 2]));
    else
        return static_cast<uint64_t>(x[half * 2]) * y[half * 2];
}

template <bool Signed, Ps2WordMul Mode>
inline void ps2_pmulw(R5900Context *ctx, int rd, __m128i a, __m128i b)
{
    uint64_t *const lo[2] = {&ctx->lo, &ctx->lo1};
    uint64_t *const hi[2] = {&ctx->hi, &ctx->hi1};
    uint64_t out[2];
    for (int i = 0; i < 2; ++i)
    {
        const uint64_t product = ps2_mul_word<Signed>(a, b, i);
        const uint64_t acc = Ps2HiLoToU64(*hi[i], *lo[i]);
        out[i] = Mode == Ps2WordMul::Set ? product : (Mode == Ps2WordMul::Add ? acc + product : acc - product);
        *lo[i] = ps2_sext32(out[i]);
        *hi[i] = ps2_sext32(out[i] >> 32);
    }
    if (rd != 0)
        ctx->r[rd] = _mm_set_epi64x(static_cast<long long>(out[1]), static_cast<long long>(out[0]));
}

// ---- Halfword multiply: eight 32-bit products, spread over LO, HI, LO1 and HI1 ----

inline void ps2_split_products(__m128i a, __m128i b, __m128i &low, __m128i &high)
{
    const __m128i l = _mm_mullo_epi16(a, b);
    const __m128i h = _mm_mulhi_epi16(a, b);
    low = _mm_unpacklo_epi16(l, h);  // products 0 to 3
    high = _mm_unpackhi_epi16(l, h); // products 4 to 7
}

template <Ps2WordMul Mode>
inline void ps2_pmulh(R5900Context *ctx, int rd, __m128i a, __m128i b)
{
    __m128i low, high;
    ps2_split_products(a, b, low, high);
    __m128i lo = _mm_unpacklo_epi64(low, high); // 0 1 4 5
    __m128i hi = _mm_unpackhi_epi64(low, high); // 2 3 6 7
    if constexpr (Mode == Ps2WordMul::Add)
    {
        lo = _mm_add_epi32(ps2_get_lo(ctx), lo);
        hi = _mm_add_epi32(ps2_get_hi(ctx), hi);
    }
    else if constexpr (Mode == Ps2WordMul::Sub)
    {
        lo = _mm_sub_epi32(ps2_get_lo(ctx), lo);
        hi = _mm_sub_epi32(ps2_get_hi(ctx), hi);
    }
    ps2_set_lo(ctx, lo);
    ps2_set_hi(ctx, hi);
    if (rd != 0) // words 0 and 2 of LO and HI in turn
        ctx->r[rd] = _mm_unpacklo_epi32(_mm_shuffle_epi32(lo, _MM_SHUFFLE(3, 1, 2, 0)), _mm_shuffle_epi32(hi, _MM_SHUFFLE(3, 1, 2, 0)));
}

// PHMADH adds neighbouring products, PHMSBH subtracts the even one from the odd one. The words between the
// results hold the odd product on the console (inverted for PHMSBH), which the manual calls undefined.
template <bool Subtract>
inline void ps2_phmulh(R5900Context *ctx, int rd, __m128i a, __m128i b)
{
    __m128i low, high;
    ps2_split_products(a, b, low, high);
    const __m128i even = _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(low), _mm_castsi128_ps(high), _MM_SHUFFLE(2, 0, 2, 0)));
    __m128i odd = _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(low), _mm_castsi128_ps(high), _MM_SHUFFLE(3, 1, 3, 1)));
    const __m128i result = Subtract ? _mm_sub_epi32(odd, even) : _mm_add_epi32(odd, even);
    if constexpr (Subtract)
        odd = _mm_xor_si128(odd, _mm_set1_epi32(-1));
    const __m128i first = _mm_unpacklo_epi32(result, odd);  // r0 o0 r1 o1
    const __m128i second = _mm_unpackhi_epi32(result, odd); // r2 o2 r3 o3
    ps2_set_lo(ctx, _mm_unpacklo_epi64(first, second));
    ps2_set_hi(ctx, _mm_unpackhi_epi64(first, second));
    if (rd != 0)
        ctx->r[rd] = result;
}

// ---- Divides. They write LO and HI only. A zero divisor gives 1 or -1 and the dividend, like DIV. ----

inline void ps2_div32(int32_t a, int32_t b, int32_t &quotient, int32_t &remainder)
{
    if (b == 0)
    {
        quotient = a < 0 ? 1 : -1;
        remainder = a;
    }
    else if (b == -1)
    {
        quotient = static_cast<int32_t>(0u - static_cast<uint32_t>(a));
        remainder = 0;
    }
    else
    {
        quotient = a / b;
        remainder = a % b;
    }
}

inline void ps2_pdivw(R5900Context *ctx, __m128i a, __m128i b)
{
    alignas(16) int32_t x[4], y[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(x), a);
    _mm_store_si128(reinterpret_cast<__m128i *>(y), b);
    int32_t q[2], r[2];
    ps2_div32(x[0], y[0], q[0], r[0]);
    ps2_div32(x[2], y[2], q[1], r[1]);
    ps2_set_lo(ctx, _mm_set_epi64x(q[1], q[0]));
    ps2_set_hi(ctx, _mm_set_epi64x(r[1], r[0]));
}

inline void ps2_pdivuw(R5900Context *ctx, __m128i a, __m128i b)
{
    alignas(16) uint32_t x[4], y[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(x), a);
    _mm_store_si128(reinterpret_cast<__m128i *>(y), b);
    uint64_t q[2], r[2];
    for (int i = 0; i < 2; ++i)
    {
        const uint32_t n = x[i * 2], d = y[i * 2];
        q[i] = ps2_sext32(d ? n / d : 0xFFFFFFFFu);
        r[i] = ps2_sext32(d ? n % d : n);
    }
    ctx->lo = q[0];
    ctx->lo1 = q[1];
    ctx->hi = r[0];
    ctx->hi1 = r[1];
}

inline void ps2_pdivbw(R5900Context *ctx, __m128i a, __m128i b)
{
    alignas(16) int32_t x[4], q[4], r[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(x), a);
    const int32_t divisor = static_cast<int16_t>(_mm_cvtsi128_si32(b));
    for (int i = 0; i < 4; ++i)
        ps2_div32(x[i], divisor, q[i], r[i]);
    ps2_set_lo(ctx, _mm_load_si128(reinterpret_cast<const __m128i *>(q)));
    ps2_set_hi(ctx, _mm_load_si128(reinterpret_cast<const __m128i *>(r)));
}

// ---- Variable shifts: words 0 and 2 of rt by the counts in rs, results sign-extended to 64 bits ----

template <typename Shift>
inline __m128i ps2_shift_words(__m128i value, __m128i count, Shift shift)
{
    alignas(16) uint32_t v[4], n[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(v), value);
    _mm_store_si128(reinterpret_cast<__m128i *>(n), count);
    return _mm_set_epi64x(static_cast<long long>(ps2_sext32(shift(v[2], n[2] & 31u))),
                          static_cast<long long>(ps2_sext32(shift(v[0], n[0] & 31u))));
}

inline __m128i ps2_psllvw(__m128i rs, __m128i rt)
{
    return ps2_shift_words(rt, rs, [](uint32_t v, uint32_t n) { return v << n; });
}

inline __m128i ps2_psrlvw(__m128i rs, __m128i rt)
{
    return ps2_shift_words(rt, rs, [](uint32_t v, uint32_t n) { return v >> n; });
}

inline __m128i ps2_psravw(__m128i rs, __m128i rt)
{
    return ps2_shift_words(rt, rs, [](uint32_t v, uint32_t n) { return static_cast<uint32_t>(static_cast<int32_t>(v) >> n); });
}

// ---- Rearranging ----

// Halfwords inside each 64-bit half. PEXEH swaps 0 and 2, PREVH reverses all four, PEXCH swaps 1 and 2.
#define PS2_SHUFFLE_HALVES(v, order) _mm_shufflelo_epi16(_mm_shufflehi_epi16((v), (order)), (order))
inline __m128i ps2_pexeh(__m128i v) { return PS2_SHUFFLE_HALVES(v, _MM_SHUFFLE(3, 0, 1, 2)); }
inline __m128i ps2_prevh(__m128i v) { return PS2_SHUFFLE_HALVES(v, _MM_SHUFFLE(0, 1, 2, 3)); }
inline __m128i ps2_pexch(__m128i v) { return PS2_SHUFFLE_HALVES(v, _MM_SHUFFLE(3, 1, 2, 0)); }
// Words. PEXEW swaps 0 and 2, PEXCW swaps 1 and 2, PROT3W rotates 0 to 2 and keeps 3.
inline __m128i ps2_pexew(__m128i v) { return _mm_shuffle_epi32(v, _MM_SHUFFLE(3, 0, 1, 2)); }
inline __m128i ps2_pexcw(__m128i v) { return _mm_shuffle_epi32(v, _MM_SHUFFLE(3, 1, 2, 0)); }
inline __m128i ps2_prot3w(__m128i v) { return _mm_shuffle_epi32(v, _MM_SHUFFLE(3, 0, 2, 1)); }
// PINTH joins the upper half of rs with the lower half of rt, PINTEH the even halfwords of both.
inline __m128i ps2_pinth(__m128i rs, __m128i rt) { return _mm_unpacklo_epi16(rt, _mm_srli_si128(rs, 8)); }
inline __m128i ps2_pinteh(__m128i rs, __m128i rt)
{
    return _mm_or_si128(_mm_and_si128(rt, _mm_set1_epi32(0xFFFF)), _mm_slli_epi32(rs, 16));
}

// The most negative number has no positive twin: PABS gives the largest positive one.
inline __m128i ps2_pabsw(__m128i v)
{
    const __m128i a = _mm_abs_epi32(v);
    return _mm_add_epi32(a, _mm_srai_epi32(a, 31));
}

inline __m128i ps2_pabsh(__m128i v)
{
    const __m128i a = _mm_abs_epi16(v);
    return _mm_add_epi16(a, _mm_srai_epi16(a, 15));
}

// ---- Floats: exponent 255 is an ordinary number, so MAX and MIN compare bit patterns ----

inline __m128 ps2_vmax(__m128 a, __m128 b)
{
    const __m128i x = _mm_castps_si128(a), y = _mm_castps_si128(b);
    return _mm_blendv_ps(_mm_castsi128_ps(_mm_max_epi32(x, y)), _mm_castsi128_ps(_mm_min_epi32(x, y)), _mm_and_ps(a, b));
}

inline __m128 ps2_vmini(__m128 a, __m128 b)
{
    const __m128i x = _mm_castps_si128(a), y = _mm_castps_si128(b);
    return _mm_blendv_ps(_mm_castsi128_ps(_mm_min_epi32(x, y)), _mm_castsi128_ps(_mm_max_epi32(x, y)), _mm_and_ps(a, b));
}

inline float ps2_fmax(float a, float b)
{
    const int32_t x = std::bit_cast<int32_t>(a), y = std::bit_cast<int32_t>(b);
    return std::bit_cast<float>((x < 0 && y < 0) ? std::min(x, y) : std::max(x, y));
}

inline float ps2_fmin(float a, float b)
{
    const int32_t x = std::bit_cast<int32_t>(a), y = std::bit_cast<int32_t>(b);
    return std::bit_cast<float>((x < 0 && y < 0) ? std::max(x, y) : std::min(x, y));
}

// Float to fixed point: rounds towards zero and saturates, where the host gives 0x80000000 for both ends.
inline __m128 ps2_vftoi(__m128 v, float scale)
{
    const __m128i bits = _mm_castps_si128(v);
    const __m128 scaled = _mm_mul_ps(v, _mm_set1_ps(scale));
    const __m128i converted = _mm_cvttps_epi32(scaled);
    // Too large, or exponent 255: the sign picks the end.
    const __m128i exponent = _mm_and_si128(_mm_castps_si128(scaled), _mm_set1_epi32(0x7F800000));
    const __m128i big = _mm_cmpgt_epi32(exponent, _mm_set1_epi32(0x4E800000));
    const __m128i end = _mm_xor_si128(_mm_srai_epi32(bits, 31), _mm_set1_epi32(0x7FFFFFFF));
    return _mm_blendv_ps(_mm_castsi128_ps(converted), _mm_castsi128_ps(end), _mm_castsi128_ps(big));
}

// ---- VU0 macro mode ----

inline __m128 ps2_vu_mask(int dest)
{
    return _mm_castsi128_ps(_mm_set_epi32((dest & 1) ? -1 : 0, (dest & 2) ? -1 : 0, (dest & 4) ? -1 : 0, (dest & 8) ? -1 : 0));
}

inline void ps2_vu_write(R5900Context *ctx, int vf, int dest, __m128 value)
{
    if (vf != 0) // VF0 is the constant (0, 0, 0, 1)
        ctx->vu0_vf[vf] = _mm_blendv_ps(ctx->vu0_vf[vf], value, ps2_vu_mask(dest));
}

inline float ps2_vu_field(const R5900Context *ctx, int vf, int field)
{
    alignas(16) float f[4];
    _mm_store_ps(f, ctx->vu0_vf[vf]);
    return f[field & 3];
}

constexpr uint32_t PS2_VU_STATUS_I = 0x10u; // invalid operation
constexpr uint32_t PS2_VU_STATUS_D = 0x20u; // division by zero

// The sticky copies of the status bits sit six places higher.
inline void ps2_vu_div_status(R5900Context *ctx, uint32_t flags)
{
    ctx->vu0_status = static_cast<uint16_t>((ctx->vu0_status & ~0x30u) | flags | (flags << 6));
}

inline bool ps2_vu_is_zero(float f)
{
    return (std::bit_cast<uint32_t>(f) & PS2_FLOAT_EXP_MASK) == 0u;
}

inline void ps2_vdiv(R5900Context *ctx, float fs, float ft)
{
    ps2_vu_div_status(ctx, ps2_vu_is_zero(ft) ? (ps2_vu_is_zero(fs) ? PS2_VU_STATUS_I : PS2_VU_STATUS_D) : 0u);
    ctx->vu0_q = ps2_fdiv(fs, ft);
}

inline void ps2_vsqrt(R5900Context *ctx, float ft)
{
    ps2_vu_div_status(ctx, (std::signbit(ft) && !ps2_vu_is_zero(ft)) ? PS2_VU_STATUS_I : 0u);
    ctx->vu0_q = ps2_fsqrt(ft);
}

inline void ps2_vrsqrt(R5900Context *ctx, float fs, float ft)
{
    uint32_t flags = 0u;
    if (ps2_vu_is_zero(ft))
        flags = ps2_vu_is_zero(fs) ? PS2_VU_STATUS_I : PS2_VU_STATUS_D;
    else if (std::signbit(ft))
        flags = PS2_VU_STATUS_I;
    ps2_vu_div_status(ctx, flags);
    ctx->vu0_q = ps2_frsqrt(fs, ft);
}

// MAC flags: O, U, S and Z of x, y, z, w from bit 15 down. Fields outside dest read as 0. Overflow and
// underflow are told from the result: the largest number, or a zero that was flushed, are not marked.
inline void ps2_vu_flags(R5900Context *ctx, int dest, __m128 result)
{
    const __m128i bits = _mm_castps_si128(result);
    const __m128i zero = _mm_cmpeq_epi32(_mm_and_si128(bits, _mm_set1_epi32(0x7F800000)), _mm_setzero_si128());
    const __m128i top = _mm_cmpeq_epi32(_mm_and_si128(bits, _mm_set1_epi32(0x7FFFFFFF)), _mm_set1_epi32(0x7FFFFFFF));
    const auto reversed = [](int m) { return static_cast<uint32_t>(((m & 1) << 3) | ((m & 2) << 1) | ((m & 4) >> 1) | ((m & 8) >> 3)); };
    const uint32_t d = static_cast<uint32_t>(dest & 15);
    const uint32_t z = reversed(_mm_movemask_ps(_mm_castsi128_ps(zero))) & d;
    const uint32_t s = reversed(_mm_movemask_ps(result)) & d;
    const uint32_t o = reversed(_mm_movemask_ps(_mm_castsi128_ps(top))) & d;
    ctx->vu0_mac_flags = z | (s << 4) | (o << 12);
    const uint32_t now = (z ? 1u : 0u) | (s ? 2u : 0u) | (o ? 8u : 0u);
    ctx->vu0_status = static_cast<uint16_t>((ctx->vu0_status & ~0xFu) | now | (now << 6));
}

// Two bits for each of x, y and z: above +|w|, below -|w|. The compare is on bit patterns made ordered.
inline void ps2_vclip(R5900Context *ctx, int fs, int ft)
{
    alignas(16) int32_t v[4], w[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(v), _mm_castps_si128(ctx->vu0_vf[fs]));
    _mm_store_si128(reinterpret_cast<__m128i *>(w), _mm_castps_si128(ctx->vu0_vf[ft]));
    const auto magnitude = [](int32_t b) { return (b & 0x7F800000) == 0 ? 0 : (b & 0x7FFFFFFF); };
    const int32_t limit = magnitude(w[3]);
    uint32_t flags = 0u;
    for (int i = 0; i < 3; ++i)
    {
        if (magnitude(v[i]) > limit)
            flags |= (v[i] < 0 ? 2u : 1u) << (i * 2);
    }
    ctx->vu0_clip_flags = ((ctx->vu0_clip_flags << 6) | flags) & 0xFFFFFFu;
}

// R is one 23-bit shift register with a fixed exponent, so as a float it always lies between 1 and 2.
inline uint32_t ps2_vu_r(const R5900Context *ctx)
{
    return static_cast<uint32_t>(_mm_cvtsi128_si32(_mm_castps_si128(ctx->vu0_r)));
}

inline void ps2_vu_set_r(R5900Context *ctx, uint32_t bits)
{
    ctx->vu0_r = _mm_castsi128_ps(_mm_set1_epi32(static_cast<int32_t>((bits & 0x7FFFFFu) | 0x3F800000u)));
}

inline void ps2_vrinit(R5900Context *ctx, float fs)
{
    ps2_vu_set_r(ctx, std::bit_cast<uint32_t>(fs));
}

inline void ps2_vrxor(R5900Context *ctx, float fs)
{
    ps2_vu_set_r(ctx, ps2_vu_r(ctx) ^ std::bit_cast<uint32_t>(fs));
}

inline void ps2_vrnext(R5900Context *ctx, int ft, int dest)
{
    const uint32_t r = ps2_vu_r(ctx);
    ps2_vu_set_r(ctx, (r << 1) ^ (((r >> 4) ^ (r >> 22)) & 1u));
    ps2_vu_write(ctx, ft, dest, ctx->vu0_r);
}

// VI registers count 16-byte lines of VU0's own 4 KB memory, not of main memory.
inline uint8_t *ps2_vu0_line(uint8_t *vu0Data, uint32_t line)
{
    return vu0Data + ((line & 0xFFu) << 4);
}

inline void ps2_vlq(R5900Context *ctx, uint8_t *vu0Data, int ft, int dest, uint32_t line)
{
    ps2_vu_write(ctx, ft, dest, _mm_loadu_ps(reinterpret_cast<const float *>(ps2_vu0_line(vu0Data, line))));
}

inline void ps2_vsq(R5900Context *ctx, uint8_t *vu0Data, int fs, int dest, uint32_t line)
{
    float *const p = reinterpret_cast<float *>(ps2_vu0_line(vu0Data, line));
    _mm_storeu_ps(p, _mm_blendv_ps(_mm_loadu_ps(p), ctx->vu0_vf[fs], ps2_vu_mask(dest)));
}

// The field is the one set in dest; ILWR and ISWR name only one.
inline void ps2_vilw(R5900Context *ctx, uint8_t *vu0Data, int it, int dest, uint32_t line)
{
    for (int i = 0; it != 0 && i < 4; ++i)
    {
        if (dest & (8 >> i))
        {
            std::memcpy(&ctx->vi[it], ps2_vu0_line(vu0Data, line) + i * 4, 2);
            break;
        }
    }
}

inline void ps2_visw(R5900Context *ctx, uint8_t *vu0Data, int it, int dest, uint32_t line)
{
    const uint32_t value = ctx->vi[it];
    for (int i = 0; i < 4; ++i)
    {
        if (dest & (8 >> i))
            std::memcpy(ps2_vu0_line(vu0Data, line) + i * 4, &value, 4);
    }
}

// CFC2 and CTC2 reach VI0 to VI15 and VU0's control registers. The masks are the ones a console shows.
inline uint32_t ps2_cfc2(const R5900Context *ctx, uint32_t reg)
{
    switch (reg)
    {
    case 16:
        return ctx->vu0_status & 0xFFFu;
    case 17:
        return ctx->vu0_mac_flags & 0xFFFFu;
    case 18:
        return ctx->vu0_clip_flags & 0xFFFFFFu;
    case 19:
        return 0x2E30u;
    case 20:
        return ps2_vu_r(ctx) & 0x7FFFFFu;
    case 21:
        return std::bit_cast<uint32_t>(ctx->vu0_i);
    case 22:
        return std::bit_cast<uint32_t>(ctx->vu0_q);
    case 24:
        return 0xC0Cu; // not documented; what a console shows
    case 26:
        return ctx->vu0_tpc >> 3;
    case 27:
        return ctx->vu0_cmsar0;
    case 28:
        return 0u; // FBRST acts at once and reads as 0
    case 29:
        return ctx->vu0_vpu_stat;
    case 31:
        return ctx->vu0_cmsar1;
    default:
        return reg < 16u ? ctx->vi[reg] : 0u;
    }
}

// What BC2T and BC2F test: whether VU1 is running.
inline bool ps2_cop2_condition(const R5900Context *ctx)
{
    return (ctx->vu0_vpu_stat & 0x100u) != 0u;
}

template <typename Runtime>
inline void ps2_ctc2(R5900Context *ctx, Runtime *runtime, uint32_t reg, uint32_t value)
{
    switch (reg)
    {
    case 16: // only the sticky bits can be written
        ctx->vu0_status = static_cast<uint16_t>((ctx->vu0_status & 0x3Fu) | (value & 0xFC0u));
        break;
    case 18:
        ctx->vu0_clip_flags = value & 0xFFFFFFu;
        break;
    case 20:
        ps2_vu_set_r(ctx, value);
        break;
    case 21:
        ctx->vu0_i = std::bit_cast<float>(value);
        break;
    case 22:
        ctx->vu0_q = std::bit_cast<float>(value);
        break;
    case 27:
        ctx->vu0_cmsar0 = value & 0xFFFFu;
        break;
    case 28:
        ctx->vu0_fbrst = value & 0xC0Cu;
        break;
    case 31: // also starts VU1 at that instruction
        ctx->vu0_cmsar1 = value & 0xFFFFu;
        runtime->vu1StartMicroProgram(ctx->vu0_cmsar1);
        break;
    default:
        if (reg != 0u && reg < 16u)
            ctx->vi[reg] = static_cast<uint16_t>(value);
        break;
    }
}

#endif // PS2_EE_OPS_H
