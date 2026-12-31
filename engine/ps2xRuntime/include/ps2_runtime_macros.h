#ifndef PS2_RUNTIME_MACROS_H
#define PS2_RUNTIME_MACROS_H
#include <cstdint>
#include <cmath>
#include <cstring>
#include <bit>
#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(USE_SSE2NEON)
#include "sse2neon.h"
#else
#include <immintrin.h> // For SSE/AVX intrinsics
#endif

#include "ps2_runtime.h"

static inline int32_t Ps2ExtractEpi32(__m128i v, int index)
{
    switch (index & 3)
    {
    case 0:
        return _mm_extract_epi32(v, 0);
    case 1:
        return _mm_extract_epi32(v, 1);
    case 2:
        return _mm_extract_epi32(v, 2);
    default:
        return _mm_extract_epi32(v, 3);
    }
}

static inline int64_t Ps2ExtractEpi64(__m128i v, int index)
{
    if ((index & 1) == 0)
    {
        return _mm_cvtsi128_si64(v);
    }
    else
    {
        return _mm_extract_epi64(v, 1);
    }
}

static inline uint32_t ps2_clz32(uint32_t x)
{
    return static_cast<uint32_t>(std::countl_zero(x));
}

static inline uint64_t Ps2HiLoToU64(uint64_t hi, uint64_t lo)
{
    return ((hi & 0xFFFFFFFFull) << 32) | (lo & 0xFFFFFFFFull);
}

static inline uint64_t Ps2SignExt32ToU64(uint32_t v)
{
    return (uint64_t)(int64_t)(int32_t)v;
}

// PLZCW: Count leading bits that match the sign bit, minus 1.
// For positive values: count leading zeros minus 1 (excludes sign bit).
// For negative values: count leading ones minus 1 (excludes sign bit).
// Special cases: 0x00000000 -> 31, 0xFFFFFFFF -> 31.
static inline uint32_t ps2_plzcw32(uint32_t x)
{
    if (x == 0 || x == 0xFFFFFFFF)
        return 31;
    if (x & 0x80000000u)
        x = ~x; // If sign bit set, invert to count leading ones as zeros
    return static_cast<uint32_t>(std::countl_zero(x)) - 1;
}

#define PS2_BLENDV_PS(a, b, mask) _mm_blendv_ps((a), (b), (mask))
#define PS2_MIN_EPI32(a, b) _mm_min_epi32((a), (b))
#define PS2_MAX_EPI32(a, b) _mm_max_epi32((a), (b))
#define PS2_SHUFFLE_EPI8(v, mask) _mm_shuffle_epi8((v), (mask))

#define PS2_EXTRACT_EPI32(v, i) Ps2ExtractEpi32((v), (i))
#define PS2_EXTRACT_EPI64(v, i) Ps2ExtractEpi64((v), (i))

#define PS2_EXTRACT_EPI32_0(v) Ps2ExtractEpi32((v), 0)
#define PS2_EXTRACT_EPI32_1(v) Ps2ExtractEpi32((v), 1)
#define PS2_EXTRACT_EPI32_2(v) Ps2ExtractEpi32((v), 2)
#define PS2_EXTRACT_EPI32_3(v) Ps2ExtractEpi32((v), 3)

#define PS2_EXTRACT_EPI64_0(v) Ps2ExtractEpi64((v), 0)
#define PS2_EXTRACT_EPI64_1(v) Ps2ExtractEpi64((v), 1)

// Basic MIPS arithmetic operations
#define ADD32(a, b) ((uint32_t)((a) + (b)))
#define ADD32_OV(rs, rt, result32, overflow)              \
    do                                                    \
    {                                                     \
        int32_t _a = (int32_t)(rs);                       \
        int32_t _b = (int32_t)(rt);                       \
        int32_t _r = _a + _b;                             \
        overflow = (((_a ^ _b) >= 0) && ((_a ^ _r) < 0)); \
        result32 = (uint32_t)_r;                          \
    } while (0);
#define SUB32(a, b) ((uint32_t)((a) - (b)))
#define SUB32_OV(rs, rt, result32, overflow)             \
    do                                                   \
    {                                                    \
        int32_t _a = (int32_t)(rs);                      \
        int32_t _b = (int32_t)(rt);                      \
        int32_t _r = _a - _b;                            \
        overflow = (((_a ^ _b) < 0) && ((_a ^ _r) < 0)); \
        result32 = (uint32_t)_r;                         \
    } while (0);
#define MUL32(a, b) ((uint32_t)((a) * (b)))
#define DIV32(a, b) ((uint32_t)((a) / (b)))
#define AND32(a, b) ((uint32_t)((a) & (b)))
#define OR32(a, b) ((uint32_t)((a) | (b)))
#define XOR32(a, b) ((uint32_t)((a) ^ (b)))
#define NOR32(a, b) ((uint32_t)(~((a) | (b))))
#define SLL32(a, b) ((uint32_t)((a) << (b)))
#define SRL32(a, b) ((uint32_t)((a) >> (b)))
#define SRA32(a, b) ((uint32_t)((int32_t)(a) >> (b)))
#define SLT32(a, b) ((uint32_t)((int32_t)(a) < (int32_t)(b) ? 1 : 0))
#define SLTU32(a, b) ((uint32_t)((a) < (b) ? 1 : 0))

// PS2-specific 128-bit MMI operations
#define PS2_PEXTLW(a, b) _mm_unpacklo_epi32((__m128i)(b), (__m128i)(a))
#define PS2_PEXTUW(a, b) _mm_unpackhi_epi32((__m128i)(b), (__m128i)(a))
#define PS2_PEXTLH(a, b) _mm_unpacklo_epi16((__m128i)(b), (__m128i)(a))
#define PS2_PEXTUH(a, b) _mm_unpackhi_epi16((__m128i)(b), (__m128i)(a))
#define PS2_PEXTLB(a, b) _mm_unpacklo_epi8((__m128i)(b), (__m128i)(a))
#define PS2_PEXTUB(a, b) _mm_unpackhi_epi8((__m128i)(b), (__m128i)(a))
#define PS2_PADDW(a, b) _mm_add_epi32((__m128i)(a), (__m128i)(b))
#define PS2_PSUBW(a, b) _mm_sub_epi32((__m128i)(a), (__m128i)(b))
#define PS2_PMAXW(a, b) PS2_MAX_EPI32((__m128i)(a), (__m128i)(b))
#define PS2_PMINW(a, b) PS2_MIN_EPI32((__m128i)(a), (__m128i)(b))
#define PS2_PADDH(a, b) _mm_add_epi16((__m128i)(a), (__m128i)(b))
#define PS2_PSUBH(a, b) _mm_sub_epi16((__m128i)(a), (__m128i)(b))
#define PS2_PMAXH(a, b) _mm_max_epi16((__m128i)(a), (__m128i)(b))
#define PS2_PMINH(a, b) _mm_min_epi16((__m128i)(a), (__m128i)(b))
#define PS2_PADDB(a, b) _mm_add_epi8((__m128i)(a), (__m128i)(b))
#define PS2_PSUBB(a, b) _mm_sub_epi8((__m128i)(a), (__m128i)(b))
#define PS2_PAND(a, b) _mm_and_si128((__m128i)(a), (__m128i)(b))
#define PS2_POR(a, b) _mm_or_si128((__m128i)(a), (__m128i)(b))
#define PS2_PXOR(a, b) _mm_xor_si128((__m128i)(a), (__m128i)(b))
#define PS2_PNOR(a, b) _mm_xor_si128(_mm_or_si128((__m128i)(a), (__m128i)(b)), _mm_set1_epi32(0xFFFFFFFF))

// PS2 float semantics (EE FPU and VU0 macro mode). The PS2 format has no Inf, NaN or denormals:
//   - exponent 255 is an ordinary exponent, so 0x7F800000 is 2^128 and the largest value is 0x7FFFFFFF;
//   - exponent 0 is zero whatever the mantissa holds;
//   - a result of 2^129 or more saturates to +-0x7FFFFFFF, one below 2^-126 becomes +-0;
//   - x/0 gives +-0x7FFFFFFF;
//   - results are cut off instead of rounded, except those of DIV and SQRT;
//   - the adder keeps one bit below the larger operand's last bit and drops the rest of the smaller operand.
// The game's thread runs with the host's own "toward zero" and "denormals are zero" modes (Ps2FloatMode), so most
// of this costs nothing. A host float cannot hold the exponent-255 values: anything that touches them is computed in
// double, on a path that is rare and kept out of line.
// Known difference: the PS2's multiplier is one unit too low for some operands (1.0 * 0x3FFFFFFF gives 0x3FFFFFFE).
// Checked against the hardware results in ps2autotests (tests/cpu/ee_fpu).
#if defined(_MSC_VER)
#define PS2_FLOAT_NOINLINE __declspec(noinline)
#else
#define PS2_FLOAT_NOINLINE __attribute__((noinline))
#endif

// Sets how the host rounds, for as long as the object lives: as a PS2 for game code, as usual for host code that the
// game calls (printf, sinf and so on).
class Ps2FloatMode
{
public:
    enum Mode
    {
        Game,
        Host
    };

    explicit Ps2FloatMode(Mode mode)
        : m_rounding(_MM_GET_ROUNDING_MODE()), m_flush(_MM_GET_FLUSH_ZERO_MODE()), m_denormals(_MM_GET_DENORMALS_ZERO_MODE())
    {
        set(mode == Game ? _MM_ROUND_TOWARD_ZERO : _MM_ROUND_NEAREST, mode == Game ? _MM_FLUSH_ZERO_ON : _MM_FLUSH_ZERO_OFF,
            mode == Game ? _MM_DENORMALS_ZERO_ON : _MM_DENORMALS_ZERO_OFF);
    }
    ~Ps2FloatMode() { set(m_rounding, m_flush, m_denormals); }
    Ps2FloatMode(const Ps2FloatMode &) = delete;
    Ps2FloatMode &operator=(const Ps2FloatMode &) = delete;

private:
    static void set(unsigned int rounding, unsigned int flush, unsigned int denormals)
    {
        _MM_SET_ROUNDING_MODE(rounding);
        _MM_SET_FLUSH_ZERO_MODE(flush);
        _MM_SET_DENORMALS_ZERO_MODE(denormals);
    }

    unsigned int m_rounding, m_flush, m_denormals;
};

constexpr uint32_t PS2_FLOAT_MAX_BITS = 0x7FFFFFFFu;
constexpr uint32_t PS2_FLOAT_EXP_MASK = 0x7F800000u;
constexpr uint32_t PS2_FLOAT_SIGN_MASK = 0x80000000u;

// A host result that may be wrong because the PS2 has larger numbers. An operand with exponent 255 is Inf or NaN to the
// host and always leaves Inf or NaN in a sum or product, and a result past the host's range is cut off to 0x7F7FFFFF,
// so testing the result is enough.
inline bool ps2_fhuge(float x)
{
    return (std::bit_cast<uint32_t>(x) & PS2_FLOAT_MAX_BITS) >= 0x7F7FFFFFu;
}

inline double ps2_to_double(float x)
{
    const uint32_t b = std::bit_cast<uint32_t>(x);
    const uint32_t exponent = b & PS2_FLOAT_EXP_MASK;
    if (exponent == 0u)
        return static_cast<double>(std::bit_cast<float>(b & PS2_FLOAT_SIGN_MASK));
    if (exponent == PS2_FLOAT_EXP_MASK)
        return static_cast<double>(std::bit_cast<float>(b - 0x00800000u)) * 2.0;
    return static_cast<double>(x);
}

// Cuts the value off to a PS2 float.
inline float ps2_from_double(double d)
{
    const double magnitude = std::fabs(d);
    const uint32_t sign = std::signbit(d) ? PS2_FLOAT_SIGN_MASK : 0u;
    if (magnitude >= 0x1p129)
        return std::bit_cast<float>(sign | PS2_FLOAT_MAX_BITS);
    if (magnitude < 0x1p-126)
        return std::bit_cast<float>(sign);
    // Both formats keep the mantissa at the top, so the cut is a shift; the exponents differ by 1023 - 127.
    const uint64_t bits = std::bit_cast<uint64_t>(magnitude);
    return std::bit_cast<float>(sign | static_cast<uint32_t>((bits >> 29) - (uint64_t{1023 - 127} << 23)));
}

// Half of a float's last bit added to a double, so that cutting it off afterwards rounds to the nearest float.
// Only for quotients and roots, which never lie exactly between two floats.
inline double ps2_fnearest(double d)
{
    return std::bit_cast<double>(std::bit_cast<uint64_t>(d) + (uint64_t{1} << 28));
}

// What the adder sees of an operand whose exponent is that of the other one minus (index - 255).
struct Ps2AdderMasks
{
    uint32_t mask[512];

    constexpr Ps2AdderMasks() : mask{}
    {
        for (int i = 0; i < 512; ++i)
        {
            const int below = i - 255;
            mask[i] = below >= 25 ? PS2_FLOAT_SIGN_MASK : below >= 2 ? 0xFFFFFFFFu << (below - 1) : 0xFFFFFFFFu;
        }
    }
};
inline constexpr Ps2AdderMasks PS2_ADDER_MASKS{};

inline void ps2_fadder(float &a, float &b)
{
    const uint32_t ua = std::bit_cast<uint32_t>(a), ub = std::bit_cast<uint32_t>(b);
    const uint32_t ea = (ua >> 23) & 0xFFu, eb = (ub >> 23) & 0xFFu;
    a = std::bit_cast<float>(ua & PS2_ADDER_MASKS.mask[255u + eb - ea]);
    b = std::bit_cast<float>(ub & PS2_ADDER_MASKS.mask[255u + ea - eb]);
}

PS2_FLOAT_NOINLINE inline float ps2_fadd_slow(float a, float b)
{
    return ps2_from_double(ps2_to_double(a) + ps2_to_double(b));
}

PS2_FLOAT_NOINLINE inline float ps2_fmul_slow(float a, float b)
{
    return ps2_from_double(ps2_to_double(a) * ps2_to_double(b));
}

// A zero divisor gives +-max with the sign of fs xor ft.
PS2_FLOAT_NOINLINE inline float ps2_fdiv_slow(float a, float b)
{
    const uint32_t ua = std::bit_cast<uint32_t>(a);
    const uint32_t ub = std::bit_cast<uint32_t>(b);
    if ((ub & PS2_FLOAT_EXP_MASK) == 0u)
        return std::bit_cast<float>(((ua ^ ub) & PS2_FLOAT_SIGN_MASK) | PS2_FLOAT_MAX_BITS);
    return ps2_from_double(ps2_fnearest(ps2_to_double(a) / ps2_to_double(b)));
}

inline float ps2_fadd(float a, float b)
{
    ps2_fadder(a, b);
    const float r = a + b;
    return ps2_fhuge(r) ? ps2_fadd_slow(a, b) : r;
}

inline float ps2_fsub(float a, float b)
{
    return ps2_fadd(a, -b);
}

inline float ps2_fmul(float a, float b)
{
    const float r = a * b;
    return ps2_fhuge(r) ? ps2_fmul_slow(a, b) : r;
}

// acc + a * b. A product that is too large decides the result, whatever the accumulator holds.
inline float ps2_fmadd(float acc, float a, float b)
{
    const float product = ps2_fmul(a, b);
    if ((std::bit_cast<uint32_t>(product) & PS2_FLOAT_MAX_BITS) == PS2_FLOAT_MAX_BITS)
        return product;
    return ps2_fadd(acc, product);
}

inline float ps2_fmsub(float acc, float a, float b)
{
    return ps2_fmadd(acc, -a, b);
}

inline float ps2_fdiv(float a, float b)
{
    const uint32_t ea = std::bit_cast<uint32_t>(a) & PS2_FLOAT_EXP_MASK, eb = std::bit_cast<uint32_t>(b) & PS2_FLOAT_EXP_MASK;
    if (eb == 0u || ea == PS2_FLOAT_EXP_MASK || eb == PS2_FLOAT_EXP_MASK)
        return ps2_fdiv_slow(a, b);
    return ps2_from_double(ps2_fnearest(static_cast<double>(a) / static_cast<double>(b)));
}

// sqrt(|ft|); the result is never negative, sqrt(-0) is +0.
inline float ps2_fsqrt(float a)
{
    return ps2_from_double(ps2_fnearest(std::sqrt(std::fabs(ps2_to_double(a)))));
}

// fs / sqrt(|ft|). The sign of ft is ignored everywhere, so a zero ft gives +-max with the sign of fs alone. The root is
// rounded to a float before the division. The recorded results fit a quotient that goes up from three quarters of its last
// bit, not from a half as in DIV.
inline float ps2_frsqrt(float a, float b)
{
    if ((std::bit_cast<uint32_t>(b) & PS2_FLOAT_EXP_MASK) == 0u)
        return std::bit_cast<float>((std::bit_cast<uint32_t>(a) & PS2_FLOAT_SIGN_MASK) | PS2_FLOAT_MAX_BITS);
    const double quotient = ps2_to_double(a) / static_cast<double>(ps2_fsqrt(b));
    return ps2_from_double(std::bit_cast<double>(std::bit_cast<uint64_t>(quotient) + (uint64_t{1} << 27)));
}

// An integer that orders floats as C.EQ.S, C.LT.S and C.LE.S do: exponent 0 is zero, exponent 255 is a number.
inline int32_t ps2_forder(float x)
{
    const uint32_t b = std::bit_cast<uint32_t>(x);
    if ((b & PS2_FLOAT_EXP_MASK) == 0u)
        return 0;
    const int32_t magnitude = static_cast<int32_t>(b & PS2_FLOAT_MAX_BITS);
    return (b & PS2_FLOAT_SIGN_MASK) ? -magnitude : magnitude;
}

// CVT.W.S cuts off the fraction, and gives the largest integer for anything outside the range.
inline int32_t ps2_cvt_w_s(float x)
{
    const uint32_t b = std::bit_cast<uint32_t>(x);
    if ((b & PS2_FLOAT_EXP_MASK) >= 0x4F000000u)
        return (b & PS2_FLOAT_SIGN_MASK) ? INT32_MIN : INT32_MAX;
    return static_cast<int32_t>(x);
}

// FCR31 bits as the EE Core Users Manual names them.
constexpr uint32_t PS2_FCR31_I = 0x00020000u;  // invalid operation
constexpr uint32_t PS2_FCR31_D = 0x00010000u;  // division by zero
constexpr uint32_t PS2_FCR31_SI = 0x00000040u; // sticky I
constexpr uint32_t PS2_FCR31_SD = 0x00000020u; // sticky D
// Only these FCR31 bits can be written (C, I, D, O, U and the four sticky flags); bits 0 and 24 always read as 1.
// FCR0 to FCR15 read the FPU revision, FCR16 to FCR31 read FCR31. All measured on hardware (ps2autotests ee_fpu/fcr).
constexpr uint32_t PS2_FCR31_WRITABLE = 0x0083C078u;
constexpr uint32_t PS2_FCR31_READ_ONES = 0x01000001u;
constexpr uint32_t PS2_FCR0_REVISION = 0x00002E30u;

// What CFC1 returns for FCR number fcr, given the stored FCR31.
inline uint32_t ps2_fcr_read(uint32_t fcr, uint32_t fcr31)
{
    return fcr < 16u ? PS2_FCR0_REVISION : ((fcr31 & PS2_FCR31_WRITABLE) | PS2_FCR31_READ_ONES);
}

// A zero exponent counts as zero, as in the divide helpers above.
inline bool ps2_fzero(float x)
{
    return (std::bit_cast<uint32_t>(x) & PS2_FLOAT_EXP_MASK) == 0u;
}

// Flags of DIV.S fs / ft: 0/0 sets I and SI, x/0 sets D and SD. I and D are cleared first.
inline void ps2_fdiv_flags(uint32_t &fcr31, float fs, float ft)
{
    fcr31 &= ~(PS2_FCR31_I | PS2_FCR31_D);
    if (ps2_fzero(ft))
        fcr31 |= ps2_fzero(fs) ? (PS2_FCR31_I | PS2_FCR31_SI) : (PS2_FCR31_D | PS2_FCR31_SD);
}

// Flags of SQRT.S ft: a set sign bit sets I and SI. I and D are cleared first.
inline void ps2_fsqrt_flags(uint32_t &fcr31, float ft)
{
    fcr31 &= ~(PS2_FCR31_I | PS2_FCR31_D);
    if (std::bit_cast<uint32_t>(ft) & PS2_FLOAT_SIGN_MASK)
        fcr31 |= PS2_FCR31_I | PS2_FCR31_SI;
}

// Flags of RSQRT.S fs / sqrt(ft): the SQRT.S flags for ft, then the DIV.S zero-divisor flags.
inline void ps2_frsqrt_flags(uint32_t &fcr31, float fs, float ft)
{
    ps2_fsqrt_flags(fcr31, ft);
    if (ps2_fzero(ft))
        fcr31 |= ps2_fzero(fs) ? (PS2_FCR31_I | PS2_FCR31_SI) : (PS2_FCR31_D | PS2_FCR31_SD);
}

// CVT.S.W rounds toward zero: an integer with more than 24 significant bits loses its low bits instead of
// rounding to the nearest float (0x7FFFFFFF gives 0x4EFFFFFF, not 2^31). Checked against ps2autotests
// tests/cpu/ee_fpu/convert.expected.
inline float ps2_cvt_s_w(int32_t value)
{
    // Every integer below 2^24 in magnitude is exact as a float.
    if (static_cast<uint32_t>(value) + 0x01000000u <= 0x02000000u)
        return static_cast<float>(value);
    uint32_t magnitude = value < 0 ? 0u - static_cast<uint32_t>(value) : static_cast<uint32_t>(value);
    const int dropped = std::bit_width(magnitude) - 24;
    magnitude &= ~((1u << dropped) - 1u);
    const float truncated = static_cast<float>(magnitude);
    return value < 0 ? -truncated : truncated;
}

enum class Ps2VecOp
{
    Add,
    Mul
};

// Lane by lane through the scalar helpers; only reached when a result lane is too large for the host.
PS2_FLOAT_NOINLINE inline __m128 ps2_vslow(__m128 a, __m128 b, Ps2VecOp op)
{
    alignas(16) float la[4], lb[4], lr[4];
    _mm_store_ps(la, a);
    _mm_store_ps(lb, b);
    for (int i = 0; i < 4; ++i)
        lr[i] = op == Ps2VecOp::Mul ? ps2_fmul(la[i], lb[i]) : ps2_fadd(la[i], lb[i]);
    return _mm_load_ps(lr);
}

inline bool ps2_vhuge(__m128 r)
{
    const __m128i magnitude = _mm_and_si128(_mm_castps_si128(r), _mm_set1_epi32(0x7FFFFFFF));
    return _mm_movemask_epi8(_mm_cmpgt_epi32(magnitude, _mm_set1_epi32(0x7F7FFFFE))) != 0;
}

// What the adder sees of small next to large (see ps2_fadder): with an exponent at least two lower, small is cut off
// one bit below the last bit of large. Adding and taking off a power of two whose last bit is that one does the cut.
inline __m128 ps2_vadder(__m128 small, __m128 large)
{
    const __m128i expMask = _mm_set1_epi32(0x7F800000), step = _mm_set1_epi32(0x00800000);
    const __m128 sign = _mm_castsi128_ps(_mm_set1_epi32(INT32_MIN));
    const __m128i below = _mm_sub_epi32(_mm_and_si128(_mm_castps_si128(large), expMask), step);
    const __m128i applies = _mm_cmpgt_epi32(below, _mm_and_si128(_mm_castps_si128(small), expMask));
    const __m128 power = _mm_castsi128_ps(_mm_and_si128(below, applies));
    const __m128 cut = _mm_sub_ps(_mm_add_ps(_mm_andnot_ps(sign, small), power), power);
    return PS2_BLENDV_PS(small, _mm_or_ps(cut, _mm_and_ps(sign, small)), _mm_castsi128_ps(applies));
}

inline __m128 ps2_vadd(__m128 a, __m128 b)
{
    const __m128 r = _mm_add_ps(ps2_vadder(a, b), ps2_vadder(b, a));
    return ps2_vhuge(r) ? ps2_vslow(a, b, Ps2VecOp::Add) : r;
}

inline __m128 ps2_vsub(__m128 a, __m128 b)
{
    return ps2_vadd(a, _mm_xor_ps(b, _mm_castsi128_ps(_mm_set1_epi32(INT32_MIN))));
}

inline __m128 ps2_vmul(__m128 a, __m128 b)
{
    const __m128 r = _mm_mul_ps(a, b);
    return ps2_vhuge(r) ? ps2_vslow(a, b, Ps2VecOp::Mul) : r;
}

// PS2 VU (Vector Unit) operations
#define PS2_VADD(a, b) ps2_vadd((__m128)(a), (__m128)(b))
#define PS2_VSUB(a, b) ps2_vsub((__m128)(a), (__m128)(b))
#define PS2_VMUL(a, b) ps2_vmul((__m128)(a), (__m128)(b))
#define PS2_VDIV(a, b) _mm_div_ps((__m128)(a), (__m128)(b))
#define PS2_VMULQ(a, q) _mm_mul_ps((__m128)(a), _mm_set1_ps(q))
#define PS2_VBLEND(a, b, mask) PS2_BLENDV_PS((__m128)(a), (__m128)(b), (__m128)(mask))

// Memory access helpers - Hybrid Fast/Slow Path
// Fast path: Direct RDRAM access (masked).
// Slow path: Full runtime->Load/Store

static inline bool Ps2FastRangeIsContiguous(uint32_t offset, uint32_t bytes)
{
    return offset <= (PS2_RAM_SIZE - bytes);
}

static inline uint8_t Ps2FastRead8(const uint8_t *rdram, uint32_t addr)
{
    return rdram[addr & PS2_RAM_MASK];
}

static inline uint16_t Ps2FastRead16(const uint8_t *rdram, uint32_t addr)
{
    const uint32_t offset = addr & PS2_RAM_MASK;
    if (!Ps2FastRangeIsContiguous(offset, sizeof(uint16_t)))
    {
        uint8_t wrapped[sizeof(uint16_t)];
        for (uint32_t i = 0; i < sizeof(uint16_t); ++i)
        {
            wrapped[i] = rdram[(offset + i) & PS2_RAM_MASK];
        }
        uint16_t value;
        std::memcpy(&value, wrapped, sizeof(value));
        return value;
    }

    uint16_t value;
    std::memcpy(&value, rdram + offset, sizeof(value));
    return value;
}

static inline uint32_t Ps2FastRead32(const uint8_t *rdram, uint32_t addr)
{
    const uint32_t offset = addr & PS2_RAM_MASK;
    if (!Ps2FastRangeIsContiguous(offset, sizeof(uint32_t)))
    {
        uint8_t wrapped[sizeof(uint32_t)];
        for (uint32_t i = 0; i < sizeof(uint32_t); ++i)
        {
            wrapped[i] = rdram[(offset + i) & PS2_RAM_MASK];
        }
        uint32_t value;
        std::memcpy(&value, wrapped, sizeof(value));
        return value;
    }

    uint32_t value;
    std::memcpy(&value, rdram + offset, sizeof(value));
    return value;
}

static inline uint64_t Ps2FastRead64(const uint8_t *rdram, uint32_t addr)
{
    const uint32_t offset = addr & PS2_RAM_MASK;
    if (!Ps2FastRangeIsContiguous(offset, sizeof(uint64_t)))
    {
        uint8_t wrapped[sizeof(uint64_t)];
        for (uint32_t i = 0; i < sizeof(uint64_t); ++i)
        {
            wrapped[i] = rdram[(offset + i) & PS2_RAM_MASK];
        }
        uint64_t value;
        std::memcpy(&value, wrapped, sizeof(value));
        return value;
    }

    uint64_t value;
    std::memcpy(&value, rdram + offset, sizeof(value));
    return value;
}

static inline __m128i Ps2FastRead128(const uint8_t *rdram, uint32_t addr)
{
    // EE LQ ignores the low 4 bits of the effective address (16-byte
    // alignment is forced, not faulted). Gen code for LQ lands here, so an
    // unaligned guest LQ must read the aligned quadword below — Sony's libc
    // memcpy relies on it (LQ at src+0x00/0x10/0x20/0x30 + QFSRV repair).
    const uint32_t offset = (addr & ~0xFu) & PS2_RAM_MASK;
    if (!Ps2FastRangeIsContiguous(offset, sizeof(__m128i)))
    {
        alignas(16) uint8_t wrapped[sizeof(__m128i)];
        for (uint32_t i = 0; i < sizeof(__m128i); ++i)
        {
            wrapped[i] = rdram[(offset + i) & PS2_RAM_MASK];
        }
        __m128i value;
        std::memcpy(&value, wrapped, sizeof(value));
        return value;
    }

    __m128i value;
    std::memcpy(&value, rdram + offset, sizeof(value));
    return value;
}

static inline void Ps2FastWrite8(uint8_t *rdram, uint32_t addr, uint8_t value)
{
    rdram[addr & PS2_RAM_MASK] = value;
}

static inline void Ps2FastWrite16(uint8_t *rdram, uint32_t addr, uint16_t value)
{
    const uint32_t offset = addr & PS2_RAM_MASK;
    if (!Ps2FastRangeIsContiguous(offset, sizeof(uint16_t)))
    {
        uint8_t wrapped[sizeof(uint16_t)];
        std::memcpy(wrapped, &value, sizeof(value));
        for (uint32_t i = 0; i < sizeof(uint16_t); ++i)
        {
            rdram[(offset + i) & PS2_RAM_MASK] = wrapped[i];
        }
        return;
    }
    std::memcpy(rdram + offset, &value, sizeof(value));
}

static inline void Ps2FastWrite32(uint8_t *rdram, uint32_t addr, uint32_t value)
{
    const uint32_t offset = addr & PS2_RAM_MASK;
    if (!Ps2FastRangeIsContiguous(offset, sizeof(uint32_t)))
    {
        uint8_t wrapped[sizeof(uint32_t)];
        std::memcpy(wrapped, &value, sizeof(value));
        for (uint32_t i = 0; i < sizeof(uint32_t); ++i)
        {
            rdram[(offset + i) & PS2_RAM_MASK] = wrapped[i];
        }
        return;
    }
    std::memcpy(rdram + offset, &value, sizeof(value));
}

static inline void Ps2FastWrite64(uint8_t *rdram, uint32_t addr, uint64_t value)
{
    const uint32_t offset = addr & PS2_RAM_MASK;
    if (!Ps2FastRangeIsContiguous(offset, sizeof(uint64_t)))
    {
        uint8_t wrapped[sizeof(uint64_t)];
        std::memcpy(wrapped, &value, sizeof(value));
        for (uint32_t i = 0; i < sizeof(uint64_t); ++i)
        {
            rdram[(offset + i) & PS2_RAM_MASK] = wrapped[i];
        }
        return;
    }
    std::memcpy(rdram + offset, &value, sizeof(value));
}

static inline void Ps2FastWrite128(uint8_t *rdram, uint32_t addr, __m128i value)
{
    // EE SQ ignores the low 4 bits of the effective address — same as
    // Ps2FastRead128 above.
    const uint32_t offset = (addr & ~0xFu) & PS2_RAM_MASK;
    if (!Ps2FastRangeIsContiguous(offset, sizeof(__m128i)))
    {
        alignas(16) uint8_t wrapped[sizeof(__m128i)];
        std::memcpy(wrapped, &value, sizeof(value));
        for (uint32_t i = 0; i < sizeof(__m128i); ++i)
        {
            rdram[(offset + i) & PS2_RAM_MASK] = wrapped[i];
        }
        return;
    }
    std::memcpy(rdram + offset, &value, sizeof(value));
}

#define FAST_READ8(addr) Ps2FastRead8(rdram, (uint32_t)(addr))
#define FAST_READ16(addr) Ps2FastRead16(rdram, (uint32_t)(addr))
#define FAST_READ32(addr) Ps2FastRead32(rdram, (uint32_t)(addr))
#define FAST_READ64(addr) Ps2FastRead64(rdram, (uint32_t)(addr))
#define FAST_READ128(addr) Ps2FastRead128(rdram, (uint32_t)(addr))

#define FAST_WRITE8(addr, val) Ps2FastWrite8(rdram, (uint32_t)(addr), (uint8_t)(val))
#define FAST_WRITE16(addr, val) Ps2FastWrite16(rdram, (uint32_t)(addr), (uint16_t)(val))
#define FAST_WRITE32(addr, val) Ps2FastWrite32(rdram, (uint32_t)(addr), (uint32_t)(val))
#define FAST_WRITE64(addr, val) Ps2FastWrite64(rdram, (uint32_t)(addr), (uint64_t)(val))
#define FAST_WRITE128(addr, val) Ps2FastWrite128(rdram, (uint32_t)(addr), (val))

#define READ8(addr) ([&]() -> uint8_t {                       \
    uint32_t _addr = (uint32_t)(addr);                        \
    return PS2Runtime::isSpecialAddress(_addr)                \
        ? runtime->Load8(rdram, ctx, _addr)                   \
        : FAST_READ8(_addr); }())

#define READ16(addr) ([&]() -> uint16_t {                     \
    uint32_t _addr = (uint32_t)(addr);                        \
    return PS2Runtime::isSpecialAddress(_addr)                \
        ? runtime->Load16(rdram, ctx, _addr)                  \
        : FAST_READ16(_addr); }())

#define READ32(addr) ([&]() -> uint32_t {                     \
    uint32_t _addr = (uint32_t)(addr);                        \
    return PS2Runtime::isSpecialAddress(_addr)                \
        ? runtime->Load32(rdram, ctx, _addr)                  \
        : FAST_READ32(_addr); }())

#define READ64(addr) ([&]() -> uint64_t {                     \
    uint32_t _addr = (uint32_t)(addr);                        \
    return PS2Runtime::isSpecialAddress(_addr)                \
        ? runtime->Load64(rdram, ctx, _addr)                  \
        : FAST_READ64(_addr); }())

#define READ128(addr) ([&]() -> __m128i {                     \
    uint32_t _addr = (uint32_t)(addr);                        \
    return PS2Runtime::isSpecialAddress(_addr)                \
        ? runtime->Load128(rdram, ctx, _addr)                 \
        : FAST_READ128(_addr); }())

#define WRITE8(addr, val)                                                            \
    do                                                                               \
    {                                                                                \
        uint32_t _addr = (addr);                                                     \
        if (PS2Runtime::isSpecialAddress(_addr))                                     \
            runtime->Store8(rdram, ctx, _addr, (val));                               \
        else                                                                         \
        {                                                                            \
            ps2TraceGuestWrite(rdram, _addr, 1u, (uint8_t)(val), 0u, "WRITE8", ctx); \
            FAST_WRITE8(_addr, (val));                                               \
        }                                                                            \
    } while (0)

#define WRITE16(addr, val)                                                             \
    do                                                                                 \
    {                                                                                  \
        uint32_t _addr = (addr);                                                       \
        if (PS2Runtime::isSpecialAddress(_addr))                                       \
            runtime->Store16(rdram, ctx, _addr, (val));                                \
        else                                                                           \
        {                                                                              \
            ps2TraceGuestWrite(rdram, _addr, 2u, (uint16_t)(val), 0u, "WRITE16", ctx); \
            FAST_WRITE16(_addr, (val));                                                \
        }                                                                              \
    } while (0)

#define WRITE32(addr, val)                                                             \
    do                                                                                 \
    {                                                                                  \
        uint32_t _addr = (addr);                                                       \
        if (PS2Runtime::isSpecialAddress(_addr))                                       \
            runtime->Store32(rdram, ctx, _addr, (val));                                \
        else                                                                           \
        {                                                                              \
            ps2TraceGuestWrite(rdram, _addr, 4u, (uint32_t)(val), 0u, "WRITE32", ctx); \
            FAST_WRITE32(_addr, (val));                                                \
        }                                                                              \
    } while (0)

#define WRITE64(addr, val)                                                             \
    do                                                                                 \
    {                                                                                  \
        uint32_t _addr = (addr);                                                       \
        if (PS2Runtime::isSpecialAddress(_addr))                                       \
            runtime->Store64(rdram, ctx, _addr, (val));                                \
        else                                                                           \
        {                                                                              \
            ps2TraceGuestWrite(rdram, _addr, 8u, (uint64_t)(val), 0u, "WRITE64", ctx); \
            FAST_WRITE64(_addr, (val));                                                \
        }                                                                              \
    } while (0)

#define WRITE128(addr, val)                                                          \
    do                                                                               \
    {                                                                                \
        uint32_t _addr = (addr);                                                     \
        __m128i _value = (val);                                                      \
        if (PS2Runtime::isSpecialAddress(_addr))                                     \
            runtime->Store128(rdram, ctx, _addr, _value);                            \
        else                                                                         \
        {                                                                            \
            const uint64_t _lo = static_cast<uint64_t>(PS2_EXTRACT_EPI64_0(_value)); \
            const uint64_t _hi = static_cast<uint64_t>(PS2_EXTRACT_EPI64_1(_value)); \
            ps2TraceGuestWrite(rdram, _addr, 16u, _lo, _hi, "WRITE128", ctx);        \
            FAST_WRITE128(_addr, _value);                                            \
        }                                                                            \
    } while (0)

// Packed Compare Greater Than (PCGT)
#define PS2_PCGTW(a, b) _mm_cmpgt_epi32((__m128i)(a), (__m128i)(b))
#define PS2_PCGTH(a, b) _mm_cmpgt_epi16((__m128i)(a), (__m128i)(b))
#define PS2_PCGTB(a, b) _mm_cmpgt_epi8((__m128i)(a), (__m128i)(b))

// Packed Add with Signed Saturation Word (PADDSW)
inline __m128i ps2_paddsw(__m128i a, __m128i b)
{

    __m128i sum = _mm_add_epi32(a, b);
    // Check for over/underflow. Clamp to either INT32_MIN/INT32_MAX.
    __m128i overflow = _mm_and_si128(_mm_xor_si128(a, sum),
                                     _mm_xor_si128(b, sum));
    // Extract input sign.
    overflow = _mm_srai_epi32(overflow, 31);
    __m128i input_sign = _mm_srai_epi32(a, 31);
    // Select saturation value based on overflow sign.
    #if defined(__SSE4_1__)
    __m128i sat = _mm_blendv_epi8(
        _mm_set1_epi32(INT32_MAX),
        _mm_set1_epi32(INT32_MIN),
        input_sign);
    return _mm_blendv_epi8(sum, sat, overflow);
    #else
    __m128i sat = _mm_or_si128(_mm_and_si128(input_sign, _mm_set1_epi32(INT32_MIN)),
                               _mm_andnot_si128(input_sign, _mm_set1_epi32(INT32_MAX)));
    return _mm_or_si128(_mm_and_si128(overflow, sat),
                        _mm_andnot_si128(overflow, sum));
    #endif
}
#define PS2_PADDSW(a, b) ps2_paddsw((__m128i)(a), (__m128i)(b))

// Packed Subtract with Signed Saturation Word (PSUBSW)
inline __m128i ps2_psubsw(__m128i a, __m128i b)
{
    __m128i diff = _mm_sub_epi32(a, b);
    // Check for over/underflow. Clamp to either INT32_MIN/INT32_MAX.
    __m128i overflow = _mm_and_si128(_mm_xor_si128(a, b),
                                     _mm_xor_si128(a, diff));
    // Extract input sign.
    overflow = _mm_srai_epi32(overflow, 31);
    __m128i input_sign = _mm_srai_epi32(a, 31);
    // Select saturation value based on overflow sign.
    #if defined(__SSE4_1__)
    __m128i sat = _mm_blendv_epi8(
        _mm_set1_epi32(INT32_MAX),
        _mm_set1_epi32(INT32_MIN),
        input_sign);
    return _mm_blendv_epi8(diff, sat, overflow);
    #else
    __m128i sat = _mm_or_si128(_mm_and_si128(input_sign, _mm_set1_epi32(INT32_MIN)),
                               _mm_andnot_si128(input_sign, _mm_set1_epi32(INT32_MAX)));
    return _mm_or_si128(_mm_and_si128(overflow, sat),
                        _mm_andnot_si128(overflow, diff));
    #endif

}
#define PS2_PSUBSW(a, b) ps2_psubsw((__m128i)(a), (__m128i)(b))

// Packed Compare Equal (PCEQ)
#define PS2_PCEQW(a, b) _mm_cmpeq_epi32((__m128i)(a), (__m128i)(b))
#define PS2_PCEQH(a, b) _mm_cmpeq_epi16((__m128i)(a), (__m128i)(b))
#define PS2_PCEQB(a, b) _mm_cmpeq_epi8((__m128i)(a), (__m128i)(b))

// Packed Absolute (PABS)
#define PS2_PABSW(a) ps2_pabsw((__m128i)(a))
#define PS2_PABSH(a) ps2_pabsh((__m128i)(a))
#define PS2_PABSB(a) _mm_abs_epi8((__m128i)(a))

// Packed Pack (PPAC) - Packs larger elements into smaller ones
inline __m128i ps2_paddu32(__m128i a, __m128i b)
{
    __m128i sum = _mm_add_epi32(a, b);
    __m128i overflow = _mm_cmpgt_epi32(_mm_xor_si128(a, _mm_set1_epi32(INT32_MIN)),
                                       _mm_xor_si128(sum, _mm_set1_epi32(INT32_MIN)));
    return _mm_or_si128(sum, overflow); // overflow lanes become all-1s
}
inline __m128i ps2_psubu32(__m128i a, __m128i b)
{
    __m128i diff = _mm_sub_epi32(a, b);
    // Underflow if a < b (unsigned). Clamp to 0.
    __m128i underflow = _mm_cmpgt_epi32(_mm_xor_si128(b, _mm_set1_epi32(INT32_MIN)),
                                        _mm_xor_si128(a, _mm_set1_epi32(INT32_MIN)));
    return _mm_andnot_si128(underflow, diff); // underflow lanes become 0
}

inline __m128i ps2_ppacw(__m128i rs, __m128i rt)
{
    // rs = [rs3 rs2 rs1 rs0], rt = [rt3 rt2 rt1 rt0]
    return _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(rt), _mm_castsi128_ps(rs), _MM_SHUFFLE(2, 0, 2, 0)));
}
#define PS2_PPACW(a, b) ps2_ppacw((__m128i)(a), (__m128i)(b))

inline __m128i ps2_ppach(__m128i rs, __m128i rt)
{
    const __m128i mask = _mm_setr_epi8(
        0, 1, 4, 5, 8, 9, 12, 13,  // from rt: halfwords 0,2,4,6
        0, 1, 4, 5, 8, 9, 12, 13); // from rs: halfwords 0,2,4,6
    __m128i lo = _mm_shuffle_epi8(rt, mask);
    __m128i hi = _mm_shuffle_epi8(rs, mask);
    return _mm_unpacklo_epi64(lo, hi);
}
#define PS2_PPACH(a, b) ps2_ppach((__m128i)(a), (__m128i)(b))

inline __m128i ps2_ppacb(__m128i rs, __m128i rt)
{
    const __m128i mask = _mm_setr_epi8(
        0, 2, 4, 6, 8, 10, 12, 14,  // from rt: bytes 0,2,4,6,8,10,12,14
        0, 2, 4, 6, 8, 10, 12, 14); // from rs
    __m128i lo = _mm_shuffle_epi8(rt, mask);
    __m128i hi = _mm_shuffle_epi8(rs, mask);
    return _mm_unpacklo_epi64(lo, hi);
}
#define PS2_PPACB(a, b) ps2_ppacb((__m128i)(a), (__m128i)(b))

// Packed Interleave (PINT)
#define PS2_PINTH(a, b) ps2_pinth((__m128i)(a), (__m128i)(b))
#define PS2_PINTEH(a, b) ps2_pinteh((__m128i)(a), (__m128i)(b))

// Packed Variable Shifts: rt by the counts in rs
#define PS2_PSLLVW(rs, rt) ps2_psllvw((__m128i)(rs), (__m128i)(rt))
#define PS2_PSRLVW(rs, rt) ps2_psrlvw((__m128i)(rs), (__m128i)(rt))
#define PS2_PSRAVW(rs, rt) ps2_psravw((__m128i)(rs), (__m128i)(rt))

// PMFHL function implementations
inline __m128i ps2_u64_to_epi64_pair(uint64_t value)
{
    return _mm_set1_epi64x(static_cast<long long>(value));
}

// PMFHL/PMTHL see LO and HI as 128-bit registers: pipeline 0 in bits 0-63 (lo/hi) and pipeline 1 in
// bits 64-127 (lo1/hi1). PMFHL.LW after MULTU is how EE code reads a full 64-bit product.
inline int16_t ps2_saturate_s16(uint32_t word)
{
    const int32_t value = static_cast<int32_t>(word);
    return static_cast<int16_t>(value > 0x7FFF ? 0x7FFF : (value < -0x8000 ? -0x8000 : value));
}

inline int64_t ps2_pmfhl_slw_lane(uint64_t hi, uint64_t lo)
{
    const int64_t value = static_cast<int64_t>((static_cast<uint64_t>(static_cast<uint32_t>(hi)) << 32) | static_cast<uint32_t>(lo));
    if (value >= 0x7FFFFFFFll)
        return 0x7FFFFFFFll;
    if (value <= -0x80000000ll)
        return -0x80000000ll;
    return static_cast<int32_t>(lo);
}

template <typename Ctx>
inline __m128i ps2_pmfhl(const Ctx *ctx, int mode)
{
    const uint64_t lanes[4] = {ctx->lo, ctx->hi, ctx->lo1, ctx->hi1};
    switch (mode)
    {
    case 0: // LW
        return _mm_set_epi32(static_cast<int>(static_cast<uint32_t>(lanes[3])), static_cast<int>(static_cast<uint32_t>(lanes[2])),
                             static_cast<int>(static_cast<uint32_t>(lanes[1])), static_cast<int>(static_cast<uint32_t>(lanes[0])));
    case 1: // UW
        return _mm_set_epi32(static_cast<int>(lanes[3] >> 32), static_cast<int>(lanes[2] >> 32),
                             static_cast<int>(lanes[1] >> 32), static_cast<int>(lanes[0] >> 32));
    case 2: // SLW
        return _mm_set_epi64x(ps2_pmfhl_slw_lane(ctx->hi1, ctx->lo1), ps2_pmfhl_slw_lane(ctx->hi, ctx->lo));
    case 3: // LH: halfwords 0 and 2 of LO, HI, LO1, HI1
    {
        uint16_t h[8];
        for (int i = 0; i < 4; ++i)
        {
            h[i * 2] = static_cast<uint16_t>(lanes[i]);
            h[i * 2 + 1] = static_cast<uint16_t>(lanes[i] >> 32);
        }
        return _mm_set_epi16(static_cast<short>(h[7]), static_cast<short>(h[6]), static_cast<short>(h[5]), static_cast<short>(h[4]),
                             static_cast<short>(h[3]), static_cast<short>(h[2]), static_cast<short>(h[1]), static_cast<short>(h[0]));
    }
    default: // SH: every 32-bit word of LO, HI, LO1, HI1 saturated to 16 bits
    {
        int16_t h[8];
        for (int i = 0; i < 4; ++i)
        {
            h[i * 2] = ps2_saturate_s16(static_cast<uint32_t>(lanes[i]));
            h[i * 2 + 1] = ps2_saturate_s16(static_cast<uint32_t>(lanes[i] >> 32));
        }
        return _mm_set_epi16(h[7], h[6], h[5], h[4], h[3], h[2], h[1], h[0]);
    }
    }
}

template <typename Ctx>
inline void ps2_pmthl_lw(Ctx *ctx, __m128i value)
{
    alignas(16) uint32_t words[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(words), value);
    ctx->lo = (ctx->lo & 0xFFFFFFFF00000000ull) | words[0];
    ctx->hi = (ctx->hi & 0xFFFFFFFF00000000ull) | words[1];
    ctx->lo1 = (ctx->lo1 & 0xFFFFFFFF00000000ull) | words[2];
    ctx->hi1 = (ctx->hi1 & 0xFFFFFFFF00000000ull) | words[3];
}

#define PS2_PMFHL_LW(ctx) ps2_pmfhl(ctx, 0)
#define PS2_PMFHL_UW(ctx) ps2_pmfhl(ctx, 1)
#define PS2_PMFHL_SLW(ctx) ps2_pmfhl(ctx, 2)
#define PS2_PMFHL_LH(ctx) ps2_pmfhl(ctx, 3)
#define PS2_PMFHL_SH(ctx) ps2_pmfhl(ctx, 4)
#define PS2_PMTHL_LW(ctx, value) ps2_pmthl_lw(ctx, value)

// FPU (COP1) operations
#define FPU_SET_ACC(ctx, res) (ctx->f_acc = res)
#define FPU_ADD_S(a, b) ps2_fadd((float)(a), (float)(b))
#define FPU_SUB_S(a, b) ps2_fsub((float)(a), (float)(b))
#define FPU_MUL_S(a, b) ps2_fmul((float)(a), (float)(b))
#define FPU_MADD_S(acc, a, b) ps2_fmadd((float)(acc), (float)(a), (float)(b))
#define FPU_MSUB_S(acc, a, b) ps2_fmsub((float)(acc), (float)(a), (float)(b))
#define FPU_DIV_S(a, b) ps2_fdiv((float)(a), (float)(b))
#define FPU_RSQRT_S(a, b) ps2_frsqrt((float)(a), (float)(b))
#define FPU_SQRT_S(a) ps2_fsqrt((float)(a))
#define FPU_ABS_S(a) fabsf((float)(a))
#define FPU_MOV_S(a) ((float)(a))
#define FPU_NEG_S(a) (-(float)(a))
#define FPU_CVT_S_W(a) ps2_cvt_s_w((int32_t)(a))
#define FPU_CVT_W_S(a) ps2_cvt_w_s((float)(a))
#define FPU_C_EQ_S(a, b) (ps2_forder((float)(a)) == ps2_forder((float)(b)))
#define FPU_C_LT_S(a, b) (ps2_forder((float)(a)) < ps2_forder((float)(b)))
#define FPU_C_LE_S(a, b) (ps2_forder((float)(a)) <= ps2_forder((float)(b)))

// QFSRV: rs and rt as one 256-bit value, shifted right by SA; the low half is the result. SA holds a number of bytes from
// 0 to 15 and nothing else: MTSA with 16 leaves 0, and MFSA returns the same count (ps2autotests cpu/ee_simd/funnel).
inline __m128i ps2_qfsrv(__m128i rs, __m128i rt, uint32_t sa)
{
    alignas(16) uint8_t both[32];
    _mm_store_si128(reinterpret_cast<__m128i *>(both), rt);
    _mm_store_si128(reinterpret_cast<__m128i *>(both + 16), rs);
    return _mm_loadu_si128(reinterpret_cast<const __m128i *>(both + (sa & 15u)));
}
#define PS2_QFSRV(rs, rt, sa) ps2_qfsrv((__m128i)(rs), (__m128i)(rt), (uint32_t)(sa))
#define PS2_PCPYLD(rs, rt) _mm_unpacklo_epi64(rt, rs)
#define PS2_PEXEH(rt) ps2_pexeh(rt)
#define PS2_PREVH(rt) ps2_prevh(rt)
#define PS2_PEXCH(rt) ps2_pexch(rt)
#define PS2_PEXEW(rt) ps2_pexew(rt)
#define PS2_PEXCW(rt) ps2_pexcw(rt)
#define PS2_PROT3W(rt) ps2_prot3w(rt)

// Additional VU0 operations
#define PS2_VSQRT(x) sqrtf(x)
#define PS2_VRSQRT(x) (1.0f / sqrtf(x))

#define GPR_U32(ctx_ptr, reg_idx) ((reg_idx == 0) ? 0U : static_cast<uint32_t>(PS2_EXTRACT_EPI32_0(ctx_ptr->r[reg_idx])))
#define GPR_S32(ctx_ptr, reg_idx) ((reg_idx == 0) ? 0 : PS2_EXTRACT_EPI32_0(ctx_ptr->r[reg_idx]))
#define GPR_U64(ctx_ptr, reg_idx) ((reg_idx == 0) ? 0ULL : static_cast<uint64_t>(PS2_EXTRACT_EPI64_0(ctx_ptr->r[reg_idx])))
#define GPR_S64(ctx_ptr, reg_idx) ((reg_idx == 0) ? 0LL : PS2_EXTRACT_EPI64_0(ctx_ptr->r[reg_idx]))
#define GPR_VEC(ctx_ptr, reg_idx) ((reg_idx == 0) ? _mm_setzero_si128() : ctx_ptr->r[reg_idx])

static inline void Ps2SetGprLow64(R5900Context *ctx, int reg, __m128i new_low)
{
    if (reg != 0)
    {
        ctx->r[reg] = _mm_castpd_si128(_mm_move_sd(_mm_castsi128_pd(ctx->r[reg]), _mm_castsi128_pd(new_low)));
    }
}

#define SET_GPR_U32(ctx_ptr, reg_idx, val)                                \
    do                                                                    \
    {                                                                     \
        if ((reg_idx) != 0)                                               \
        {                                                                 \
            __m128i _newVal = _mm_cvtsi64_si128((int64_t)(int32_t)(val)); \
                                                                          \
            Ps2SetGprLow64(ctx_ptr, reg_idx, _newVal);                    \
        }                                                                 \
    } while (0)


#define SET_GPR_ZE32(ctx_ptr, reg_idx, val)                               \
    do                                                                    \
    {                                                                     \
        if ((reg_idx) != 0)                                               \
        {                                                                 \
            __m128i _newVal = _mm_cvtsi64_si128((int64_t)(uint32_t)(val)); \
            Ps2SetGprLow64(ctx_ptr, reg_idx, _newVal);                    \
        }                                                                 \
    } while (0)

#define SET_GPR_S32(ctx_ptr, reg_idx, val)                                \
    do                                                                    \
    {                                                                     \
        if ((reg_idx) != 0)                                               \
        {                                                                 \
            __m128i _newVal = _mm_cvtsi64_si128((int64_t)(int32_t)(val)); \
            Ps2SetGprLow64(ctx_ptr, reg_idx, _newVal);                    \
        }                                                                 \
    } while (0)

#define SET_GPR_U64(ctx_ptr, reg_idx, val)                       \
    do                                                           \
    {                                                            \
        if ((reg_idx) != 0)                                      \
        {                                                        \
            __m128i _newVal = _mm_cvtsi64_si128((int64_t)(val)); \
            Ps2SetGprLow64(ctx_ptr, reg_idx, _newVal);           \
        }                                                        \
    } while (0)

#define SET_GPR_S64(ctx_ptr, reg_idx, val) SET_GPR_U64(ctx_ptr, reg_idx, val)

#define SET_GPR_VEC(ctx_ptr, reg_idx, val) \
    do                                     \
    {                                      \
        if (reg_idx != 0)                  \
            ctx_ptr->r[reg_idx] = (val);   \
    } while (0)

#include "ps2_ee_ops.h"

#endif // PS2_RUNTIME_MACROS_H
