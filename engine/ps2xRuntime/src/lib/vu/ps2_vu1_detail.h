#ifndef PS2_VU1_DETAIL_H
#define PS2_VU1_DETAIL_H

#include "runtime/ps2_vu1.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

// Fields of the instructions. Lanes are numbered as the host's vectors number them (x is bit 0), not as the
// instructions do (x is bit 3).
static inline uint32_t vuFieldT(uint32_t i) { return (i >> 16) & 0x1Fu; }
static inline uint32_t vuFieldS(uint32_t i) { return (i >> 11) & 0x1Fu; }
static inline uint32_t vuFieldD(uint32_t i) { return (i >> 6) & 0x1Fu; }
static inline uint32_t vuSpecial(uint32_t i) { return (i & 3u) | ((i >> 4) & 0x7Cu); }
static inline uint32_t vuReverseLanes(uint32_t lanes)
{
    return ((lanes & 1u) << 3) | ((lanes & 2u) << 1) | ((lanes & 4u) >> 1) | ((lanes & 8u) >> 3);
}
static inline uint32_t vuFieldLanes(uint32_t i) { return vuReverseLanes((i >> 21) & 0xFu); }

struct VuCore;
struct VuPair;
using VuHandler = void (*)(VuCore &, const VuPair &);

enum VuPairFlags : uint32_t
{
    VuPairReadsQ = 1u << 0,
    VuPairDivider = 1u << 1, // DIV, SQRT, RSQRT and WAITQ wait for the divider
    VuPairElementary = 1u << 2,
    VuPairWaitP = 1u << 3,
    VuPairKick = 1u << 4,
    VuPairBefore = VuPairReadsQ | VuPairDivider | VuPairElementary | VuPairWaitP | VuPairKick,
    VuPairLowerFirst = 1u << 5, // the lower instruction reads what the upper one writes
    VuPairExchange = 1u << 6,   // and the upper one also reads what the lower one writes
    VuPairOrder = VuPairLowerFirst | VuPairExchange,
    VuPairEnd = 1u << 7,
    VuPairD = 1u << 8,
    VuPairT = 1u << 9,
    VuPairStops = VuPairEnd | VuPairD | VuPairT,
    VuPairBranch = 1u << 10,
    VuPairReservedUpper = 1u << 11,
    VuPairReservedLower = 1u << 12,
};

// A decoded pair of instructions. Operands are byte offsets in VU1State.
struct alignas(64) VuPair
{
    __m128i reads;  // VF lanes, four bits for each register. The bits of VF0 stand for all late VI registers.
    __m128i writes; // The same for what is written four cycles later.
    __m128 upperMask, lowerMask;
    uint64_t raw;
    VuHandler upper, lower;
    uint32_t flags;
    int32_t immediate;
    uint16_t readsVi;
    uint16_t upperD, upperS, upperT;
    uint16_t lowerD, lowerS, lowerT;
    uint8_t upperLanes;
    uint8_t viD, viS, viT;
    uint8_t delayedVi; // a branch right after this pair still sees the old value of this register
};

enum VuFlagKinds : uint8_t
{
    VuFlagMac = 1,
    VuFlagStatus = 2,
    VuFlagSticky = 4,
    VuFlagClip = 8
};

// Flags on their way to the flag registers. For VuFlagMac, `value` has four bits each for zero, sign, underflow and
// overflow, in the lane order of the host. Above them are the same flags for the product of a multiply-add, which
// only the sticky flags see. For the other kinds, it is what the register gets.
struct VuFlagEntry
{
    int32_t ready;
    uint32_t value;
    uint32_t kinds;
};

struct VuPath1
{
    static constexpr uint32_t BufferSize = 0x10000u;

    bool active = false;
    bool lastTag = false;
    int32_t started = 0;
    uint32_t source = 0;
    uint32_t copied = 0;
    uint32_t tagEnd = 0;
    std::array<uint8_t, BufferSize> packet;
};

struct VuCore
{
    static constexpr int32_t Latency = 4;
    static constexpr uint32_t MaxPairs = 0x4000u / 8u;
    static constexpr uint32_t FlagEntries = 64u;

    VU1State state; // must stay the first member: operand offsets count from here
    int32_t clock = 0;
    uint32_t nextPc = 0;
    uint32_t branchTarget = 0;
    bool branchTaken = false;
    const VuPair *previous = nullptr;
    int32_t previousVi = 0;

    uint8_t *data = nullptr;
    uint32_t dataMask = 0; // of an address in quadwords
    uint32_t dataSize = 0;

    VuFlagEntry flags[FlagEntries];
    uint32_t flagHead = 0, flagTail = 0;
    uint32_t workingClip = 0;

    bool dividerBusy = false;
    int32_t dividerReady = 0;
    float dividerValue = 0.0f;
    uint32_t dividerStatus = 0;

    struct Elementary
    {
        int32_t ready;
        float value;
    };
    Elementary elementary[2]{};
    uint32_t elementaryCount = 0;
    int32_t elementaryFree = 0;

    int32_t viReady[17]{};
    __m128i written[3]; // what the last three cycles wrote

    bool vu1 = true;
    bool ended = true;
    bool ending = false;      // the pair after an E bit is running
    bool stopAfterSlot = false; // a D or T bit stopped the program at a branch
    bool stopD = false, stopT = false;
    uint64_t cycleBase = 0;

    uint8_t *code = nullptr;
    uint32_t codeSize = 0;
    uint32_t pcMask = 0x3FF8u;
    GS *gs = nullptr;
    PS2Memory *memory = nullptr;
    VU1State *registersAt4000 = nullptr;

    VuPath1 path1;
    std::array<VuPair, MaxPairs> pairs;

    explicit VuCore(bool isVu1);

    void resetPipelines();
    void run(uint32_t maxCycles);
    bool prepare(const VuPair &pair, int32_t end);
    void runInOrder(const VuPair &pair);
    bool stops(const VuPair &pair);
    void decode(VuPair &pair, uint64_t raw);
    void report(const VuPair &pair);

    int32_t waitForOperands(const VuPair &pair) const;
    int32_t waitForUnits(const VuPair &pair);
    void advance(int32_t cycles);
    void flush();

    void settleFlags(int32_t until);
    void settle(); // moves everything that has arrived to the registers
    void settleP(int32_t until);

    void addFlags(uint32_t kinds, uint32_t value)
    {
        if (flagTail - flagHead >= FlagEntries - 4u)
            settle();
        flags[flagTail++ % FlagEntries] = {clock + Latency, value, kinds};
    }

    void startDivider(float value, int32_t latency, uint32_t status);
    void startElementary(float value, int32_t latency);
    void startPath1(uint32_t address);
    void copyPath1(uint32_t quadwords);
    int32_t finishPath1();
    // Copies what the GIF has read by now, before a store changes it.
    void catchUpPath1()
    {
        if (path1.active)
            copyPath1(static_cast<uint32_t>(clock - path1.started + 1) / 2u);
    }

    bool isRegister(uint32_t address) const { return registersAt4000 != nullptr && (address & 0x400u) != 0u; }
    __m128 loadRegister(uint32_t address) const;
    void storeRegister(uint32_t address, __m128 value, __m128 mask);

    // Addresses count quadwords.
    __m128 load(uint32_t address) const
    {
        if (isRegister(address))
            return loadRegister(address);
        return _mm_loadu_ps(reinterpret_cast<const float *>(data + (address & dataMask) * 16u));
    }

    void store(uint32_t address, __m128 value, __m128 mask)
    {
        if (isRegister(address))
            return storeRegister(address, value, mask);
        catchUpPath1();
        float *target = reinterpret_cast<float *>(data + (address & dataMask) * 16u);
        _mm_storeu_ps(target, PS2_BLENDV_PS(_mm_loadu_ps(target), value, mask));
    }

    __m128 vector(uint32_t offset) const
    {
        return _mm_load_ps(reinterpret_cast<const float *>(reinterpret_cast<const char *>(this) + offset));
    }
    float scalar(uint32_t offset) const
    {
        return *reinterpret_cast<const float *>(reinterpret_cast<const char *>(this) + offset);
    }
    void write(uint32_t offset, __m128 value, __m128 mask)
    {
        float *target = reinterpret_cast<float *>(reinterpret_cast<char *>(this) + offset);
        _mm_store_ps(target, PS2_BLENDV_PS(_mm_load_ps(target), value, mask));
    }

    void branch(uint32_t target)
    {
        branchTaken = true;
        branchTarget = target & pcMask;
    }
};

constexpr uint32_t VuOffsetDiscard = 32u * 16u;
constexpr uint32_t VuOffsetAcc = 33u * 16u;
static_assert(offsetof(VU1State, discardedVf) == VuOffsetDiscard && offsetof(VU1State, acc) == VuOffsetAcc);

static inline uint32_t vuOffset(uint32_t reg) { return reg * 16u; }
static inline uint32_t vuTargetOffset(uint32_t reg) { return reg == 0u ? VuOffsetDiscard : reg * 16u; }

static inline __m128 vuLaneMask(uint32_t lanes)
{
    return _mm_castsi128_ps(_mm_set_epi32(lanes & 8u ? -1 : 0, lanes & 4u ? -1 : 0, lanes & 2u ? -1 : 0, lanes & 1u ? -1 : 0));
}

// Sets the lanes of a VF register in one of the sets of VuPair.
static inline void vuAddLanes(__m128i &set, uint32_t reg, uint32_t lanes)
{
    if (reg == 0u)
        return;
    alignas(16) uint32_t words[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(words), set);
    words[reg / 8u] |= lanes << ((reg % 8u) * 4u);
    set = _mm_load_si128(reinterpret_cast<const __m128i *>(words));
}

// All VI registers share the bits of VF0; viReady tells them apart.
static inline void vuAddVi(__m128i &set) { set = _mm_or_si128(set, _mm_cvtsi32_si128(1)); }

void vuDecodeUpper(VuPair &pair, uint32_t instruction);
void vuDecodeLower(VuPair &pair, uint32_t instruction, bool vu1);

#endif
