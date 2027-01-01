#include "ps2_vu1_detail.h"

// The lower instructions: memory, integers, flags, branches, the divider and the elementary function unit.

namespace
{
    // The elementary functions are series with these coefficients. The order of the steps is the one that comes
    // closest to the results that a real PS2 gives (ps2autotests, tests/vu/lower/efu); they agree to the last
    // one or two bits.
    float coefficient(uint32_t bits)
    {
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    // `value` is (x - 1) / (x + 1), or (y - x) / (y + x) for the angle of a vector.
    float vuEatan(float value)
    {
        static constexpr uint32_t coefficients[] = {0x3F7FFFF5u, 0xBEAAA61Cu, 0x3E4C40A6u, 0xBE0E6C63u,
                                                    0x3DC577DFu, 0xBD6501C4u, 0x3CB31652u, 0xBB84D7E7u};
        const float squared = ps2_fmul(value, value);
        float power = value;
        float sum = ps2_fmul(coefficient(coefficients[0]), power);
        for (int index = 1; index < 8; ++index)
        {
            power = ps2_fmul(power, squared);
            sum = ps2_fadd(sum, ps2_fmul(coefficient(coefficients[index]), power));
        }
        return ps2_fadd(sum, coefficient(0x3F490FDAu)); // a quarter of pi
    }

    float vuEatanRatio(float y, float x)
    {
        return vuEatan(ps2_fdiv(ps2_fsub(y, x), ps2_fadd(y, x)));
    }

    float vuEsin(float value)
    {
        static constexpr uint32_t coefficients[] = {0xBE2AAAA4u, 0x3C08873Eu, 0xB94FB21Fu, 0x362E9C14u};
        const float squared = ps2_fmul(value, value);
        float power = value;
        float sum = value;
        for (uint32_t bits : coefficients)
        {
            power = ps2_fmul(power, squared);
            sum = ps2_fadd(sum, ps2_fmul(coefficient(bits), power));
        }
        return sum;
    }

    // e to the power of minus `value`.
    float vuEexp(float value)
    {
        static constexpr uint32_t coefficients[] = {0x3E7FFFA8u, 0x3D0007F4u, 0x3B29D3FFu,
                                                    0x3933E553u, 0x36B63510u, 0x353961ACu};
        float power = value;
        float sum = ps2_fmul(coefficient(coefficients[0]), power);
        for (int index = 1; index < 6; ++index)
        {
            power = ps2_fmul(power, value);
            sum = ps2_fadd(sum, ps2_fmul(coefficient(coefficients[index]), power));
        }
        sum = ps2_fadd(sum, 1.0f);
        sum = ps2_fmul(sum, sum);
        sum = ps2_fmul(sum, sum);
        return ps2_fdiv(1.0f, sum);
    }

    float vuLengthSquared(const float *vector)
    {
        return ps2_fadd(ps2_fadd(ps2_fmul(vector[0], vector[0]), ps2_fmul(vector[1], vector[1])),
                        ps2_fmul(vector[2], vector[2]));
    }

    float vuReciprocalRoot(float value)
    {
        return ps2_fdiv(1.0f, ps2_fsqrt(value));
    }

    int32_t signed16(int32_t value) { return static_cast<int16_t>(value); }
    uint32_t laneOf(uint32_t field) { return field & 3u; }

    __m128 allLanes(uint32_t bits) { return _mm_castsi128_ps(_mm_set1_epi32(static_cast<int32_t>(bits))); }

    // ---- Memory. Addresses count quadwords.

    uint32_t addressOf(const VuCore &vu, uint32_t reg, int32_t offset = 0)
    {
        return static_cast<uint32_t>(vu.state.vi[reg] + offset) & 0xFFFFu;
    }

    void lq(VuCore &vu, const VuPair &pair)
    {
        vu.write(pair.lowerD, vu.load(addressOf(vu, pair.viS, pair.immediate)), pair.lowerMask);
    }

    void sq(VuCore &vu, const VuPair &pair)
    {
        vu.store(addressOf(vu, pair.viT, pair.immediate), vu.vector(pair.lowerS), pair.lowerMask);
    }

    void setVi(VuCore &vu, uint32_t reg, int32_t value) { vu.state.vi[reg] = signed16(value); }

    // For the instructions whose result a branch right behind them does not see yet.
    void setViDelayed(VuCore &vu, uint32_t reg, int32_t value)
    {
        vu.previousVi = vu.state.vi[reg];
        vu.state.vi[reg] = signed16(value);
    }

    void lqi(VuCore &vu, const VuPair &pair)
    {
        const uint32_t address = addressOf(vu, pair.viS);
        setViDelayed(vu, pair.viD, vu.state.vi[pair.viS] + 1);
        vu.write(pair.lowerD, vu.load(address), pair.lowerMask);
    }

    void lqd(VuCore &vu, const VuPair &pair)
    {
        setViDelayed(vu, pair.viD, vu.state.vi[pair.viS] - 1);
        vu.write(pair.lowerD, vu.load(addressOf(vu, pair.viS)), pair.lowerMask);
    }

    void sqi(VuCore &vu, const VuPair &pair)
    {
        const uint32_t address = addressOf(vu, pair.viT);
        setViDelayed(vu, pair.viD, vu.state.vi[pair.viT] + 1);
        vu.store(address, vu.vector(pair.lowerS), pair.lowerMask);
    }

    void sqd(VuCore &vu, const VuPair &pair)
    {
        setViDelayed(vu, pair.viD, vu.state.vi[pair.viT] - 1);
        vu.store(addressOf(vu, pair.viT), vu.vector(pair.lowerS), pair.lowerMask);
    }

    // ILW and ILWR. lowerT holds the lane.
    void ilw(VuCore &vu, const VuPair &pair)
    {
        alignas(16) int32_t words[4];
        _mm_store_si128(reinterpret_cast<__m128i *>(words),
                        _mm_castps_si128(vu.load(addressOf(vu, pair.viS, pair.immediate))));
        setVi(vu, pair.viT, words[pair.lowerT]);
        vu.viReady[pair.viT] = vu.clock + VuCore::Latency;
    }

    void isw(VuCore &vu, const VuPair &pair)
    {
        const uint32_t value = static_cast<uint16_t>(vu.state.vi[pair.viT]);
        vu.store(addressOf(vu, pair.viS, pair.immediate), allLanes(value), pair.lowerMask);
    }

    // ---- Integers

    void iaddImmediate(VuCore &vu, const VuPair &pair)
    {
        setViDelayed(vu, pair.viD, vu.state.vi[pair.viS] + pair.immediate);
    }
    void iadd(VuCore &vu, const VuPair &pair) { setViDelayed(vu, pair.viD, vu.state.vi[pair.viS] + vu.state.vi[pair.viT]); }
    void isub(VuCore &vu, const VuPair &pair) { setViDelayed(vu, pair.viD, vu.state.vi[pair.viS] - vu.state.vi[pair.viT]); }
    void iand(VuCore &vu, const VuPair &pair) { setViDelayed(vu, pair.viD, vu.state.vi[pair.viS] & vu.state.vi[pair.viT]); }
    void ior(VuCore &vu, const VuPair &pair) { setViDelayed(vu, pair.viD, vu.state.vi[pair.viS] | vu.state.vi[pair.viT]); }

    void mtir(VuCore &vu, const VuPair &pair)
    {
        setViDelayed(vu, pair.viD, std::bit_cast<int32_t>(vu.scalar(pair.lowerS)));
    }

    void mfir(VuCore &vu, const VuPair &pair)
    {
        vu.write(pair.lowerD, allLanes(static_cast<uint32_t>(signed16(vu.state.vi[pair.viS]))), pair.lowerMask);
    }

    void xtop(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, static_cast<int32_t>(vu.state.top & 0x3FFu)); }
    void xitop(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, static_cast<int32_t>(vu.state.itop & 0x3FFu)); }

    // ---- Flags. Those that arrived by now are moved to the registers first.

    uint32_t clipFlags(VuCore &vu)
    {
        vu.settle();
        return vu.state.clip & 0xFFFFFFu;
    }
    uint32_t statusFlags(VuCore &vu)
    {
        vu.settle();
        return vu.state.status & 0xFFFu;
    }
    uint32_t macFlags(VuCore &vu)
    {
        vu.settle();
        return vu.state.mac & 0xFFFFu;
    }

    void fceq(VuCore &vu, const VuPair &pair) { setVi(vu, 1u, clipFlags(vu) == static_cast<uint32_t>(pair.immediate)); }
    void fcand(VuCore &vu, const VuPair &pair) { setVi(vu, 1u, (clipFlags(vu) & static_cast<uint32_t>(pair.immediate)) != 0u); }
    void fcor(VuCore &vu, const VuPair &pair) { setVi(vu, 1u, (clipFlags(vu) | static_cast<uint32_t>(pair.immediate)) == 0xFFFFFFu); }
    void fcget(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, static_cast<int32_t>(clipFlags(vu) & 0xFFFu)); }

    void fcset(VuCore &vu, const VuPair &pair)
    {
        vu.workingClip = static_cast<uint32_t>(pair.immediate);
        vu.addFlags(VuFlagClip, vu.workingClip);
    }

    void fseq(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, statusFlags(vu) == static_cast<uint32_t>(pair.immediate)); }
    void fsand(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, static_cast<int32_t>(statusFlags(vu)) & pair.immediate); }
    void fsor(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, static_cast<int32_t>(statusFlags(vu)) | pair.immediate); }

    void fsset(VuCore &vu, const VuPair &pair)
    {
        // The upper instruction of the same pair does not change the status flags then.
        if (vu.flagTail != vu.flagHead)
        {
            VuFlagEntry &last = vu.flags[(vu.flagTail - 1u) % VuCore::FlagEntries];
            if (last.ready == vu.clock + VuCore::Latency)
                last.kinds &= ~static_cast<uint32_t>(VuFlagStatus);
        }
        vu.addFlags(VuFlagSticky, static_cast<uint32_t>(pair.immediate) & 0xFC0u);
    }

    uint32_t low16(const VuCore &vu, uint32_t reg) { return static_cast<uint16_t>(vu.state.vi[reg]); }
    void fmeq(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, macFlags(vu) == low16(vu, pair.viS)); }
    void fmand(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, static_cast<int32_t>(macFlags(vu) & low16(vu, pair.viS))); }
    void fmor(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, static_cast<int32_t>(macFlags(vu) | low16(vu, pair.viS))); }

    // ---- Branches

    int32_t branchVi(const VuCore &vu, uint32_t reg)
    {
        if (reg != 0u && vu.previous != nullptr && vu.previous->delayedVi == reg)
            return vu.previousVi;
        return vu.state.vi[reg];
    }

    void takeBranch(VuCore &vu, const VuPair &pair) { vu.branch(vu.state.pc + 8u + static_cast<uint32_t>(pair.immediate)); }
    // In the slot of a taken branch, this is the address behind the first instruction at its target.
    void link(VuCore &vu, const VuPair &pair) { setVi(vu, pair.viD, static_cast<int32_t>((vu.nextPc + 8u) / 8u)); }

    void b(VuCore &vu, const VuPair &pair) { takeBranch(vu, pair); }
    void bal(VuCore &vu, const VuPair &pair)
    {
        link(vu, pair);
        takeBranch(vu, pair);
    }
    void jr(VuCore &vu, const VuPair &pair) { vu.branch(low16(vu, pair.viS) * 8u); }
    void jalr(VuCore &vu, const VuPair &pair)
    {
        const uint32_t target = low16(vu, pair.viS) * 8u;
        link(vu, pair);
        vu.branch(target);
    }

    void ibeq(VuCore &vu, const VuPair &pair)
    {
        if (signed16(branchVi(vu, pair.viS)) == signed16(branchVi(vu, pair.viT)))
            takeBranch(vu, pair);
    }
    void ibne(VuCore &vu, const VuPair &pair)
    {
        if (signed16(branchVi(vu, pair.viS)) != signed16(branchVi(vu, pair.viT)))
            takeBranch(vu, pair);
    }
    void ibltz(VuCore &vu, const VuPair &pair)
    {
        if (signed16(branchVi(vu, pair.viS)) < 0)
            takeBranch(vu, pair);
    }
    void ibgtz(VuCore &vu, const VuPair &pair)
    {
        if (signed16(branchVi(vu, pair.viS)) > 0)
            takeBranch(vu, pair);
    }
    void iblez(VuCore &vu, const VuPair &pair)
    {
        if (signed16(branchVi(vu, pair.viS)) <= 0)
            takeBranch(vu, pair);
    }
    void ibgez(VuCore &vu, const VuPair &pair)
    {
        if (signed16(branchVi(vu, pair.viS)) >= 0)
            takeBranch(vu, pair);
    }

    // ---- Moves

    void moveVf(VuCore &vu, const VuPair &pair) { vu.write(pair.lowerD, vu.vector(pair.lowerS), pair.lowerMask); }
    void mr32(VuCore &vu, const VuPair &pair)
    {
        const __m128 value = vu.vector(pair.lowerS);
        vu.write(pair.lowerD, _mm_shuffle_ps(value, value, _MM_SHUFFLE(0, 3, 2, 1)), pair.lowerMask);
    }
    void mfp(VuCore &vu, const VuPair &pair)
    {
        vu.settleP(vu.clock);
        vu.write(pair.lowerD, _mm_set1_ps(vu.state.p), pair.lowerMask);
    }
    void loi(VuCore &vu, const VuPair &pair) { vu.state.i = std::bit_cast<float>(pair.immediate); }

    // ---- Random numbers

    void rget(VuCore &vu, const VuPair &pair) { vu.write(pair.lowerD, allLanes(vu.state.r), pair.lowerMask); }
    void rnext(VuCore &vu, const VuPair &pair)
    {
        const uint32_t r = vu.state.r;
        vu.state.r = 0x3F800000u | (((r << 1) ^ ((r >> 4) & 1u) ^ ((r >> 22) & 1u)) & 0x007FFFFFu);
        rget(vu, pair);
    }
    void rinit(VuCore &vu, const VuPair &pair)
    {
        vu.state.r = 0x3F800000u | (std::bit_cast<uint32_t>(vu.scalar(pair.lowerS)) & 0x007FFFFFu);
    }
    void rxor(VuCore &vu, const VuPair &pair)
    {
        vu.state.r = 0x3F800000u | ((vu.state.r ^ std::bit_cast<uint32_t>(vu.scalar(pair.lowerS))) & 0x007FFFFFu);
    }

    // ---- The divider: Q and the I and D bits of the status register

    constexpr uint32_t StatusInvalid = 0x10u, StatusZeroDivisor = 0x20u;

    uint32_t zeroDivisorStatus(float numerator) { return ps2_fzero(numerator) ? StatusInvalid : StatusZeroDivisor; }

    void divide(VuCore &vu, const VuPair &pair)
    {
        const float numerator = vu.scalar(pair.lowerS), denominator = vu.scalar(pair.lowerT);
        vu.startDivider(ps2_fdiv(numerator, denominator), 7, ps2_fzero(denominator) ? zeroDivisorStatus(numerator) : 0u);
    }
    void squareRoot(VuCore &vu, const VuPair &pair)
    {
        const float value = vu.scalar(pair.lowerT);
        vu.startDivider(ps2_fsqrt(value), 7, !ps2_fzero(value) && std::signbit(value) ? StatusInvalid : 0u);
    }
    void reciprocalRoot(VuCore &vu, const VuPair &pair)
    {
        const float numerator = vu.scalar(pair.lowerS), value = vu.scalar(pair.lowerT);
        uint32_t status = !ps2_fzero(value) && std::signbit(value) ? StatusInvalid : 0u;
        if (ps2_fzero(value))
            status = zeroDivisorStatus(numerator);
        vu.startDivider(ps2_frsqrt(numerator, value), 13, status);
    }

    // ---- The elementary function unit: P

    const float *lanes(const VuCore &vu, const VuPair &pair, float (&values)[4])
    {
        _mm_storeu_ps(values, vu.vector(pair.lowerS));
        return values;
    }

    void esadd(VuCore &vu, const VuPair &pair)
    {
        float v[4];
        vu.startElementary(vuLengthSquared(lanes(vu, pair, v)), 11);
    }
    void ersadd(VuCore &vu, const VuPair &pair)
    {
        float v[4];
        vu.startElementary(ps2_fdiv(1.0f, vuLengthSquared(lanes(vu, pair, v))), 18);
    }
    void eleng(VuCore &vu, const VuPair &pair)
    {
        float v[4];
        vu.startElementary(ps2_fsqrt(vuLengthSquared(lanes(vu, pair, v))), 18);
    }
    void erleng(VuCore &vu, const VuPair &pair)
    {
        float v[4];
        vu.startElementary(vuReciprocalRoot(vuLengthSquared(lanes(vu, pair, v))), 24);
    }
    void eatanxy(VuCore &vu, const VuPair &pair)
    {
        float v[4];
        lanes(vu, pair, v);
        vu.startElementary(vuEatanRatio(v[1], v[0]), 54);
    }
    void eatanxz(VuCore &vu, const VuPair &pair)
    {
        float v[4];
        lanes(vu, pair, v);
        vu.startElementary(vuEatanRatio(v[2], v[0]), 54);
    }
    void esum(VuCore &vu, const VuPair &pair)
    {
        float v[4];
        lanes(vu, pair, v);
        vu.startElementary(ps2_fadd(ps2_fadd(ps2_fadd(v[0], v[1]), v[2]), v[3]), 12);
    }
    void esqrt(VuCore &vu, const VuPair &pair) { vu.startElementary(ps2_fsqrt(vu.scalar(pair.lowerS)), 12); }
    void ersqrt(VuCore &vu, const VuPair &pair) { vu.startElementary(vuReciprocalRoot(vu.scalar(pair.lowerS)), 18); }
    void ercpr(VuCore &vu, const VuPair &pair) { vu.startElementary(ps2_fdiv(1.0f, vu.scalar(pair.lowerS)), 12); }
    void esin(VuCore &vu, const VuPair &pair) { vu.startElementary(vuEsin(vu.scalar(pair.lowerS)), 29); }
    void eatan(VuCore &vu, const VuPair &pair) { vu.startElementary(vuEatanRatio(vu.scalar(pair.lowerS), 1.0f), 54); }
    void eexp(VuCore &vu, const VuPair &pair) { vu.startElementary(vuEexp(vu.scalar(pair.lowerS)), 44); }

    void xgkick(VuCore &vu, const VuPair &pair) { vu.startPath1(addressOf(vu, pair.viS)); }

    struct ElementaryFunction
    {
        VuHandler handler;
        uint8_t lanes; // that it reads; 0 for the one that the instruction names
    };

    constexpr ElementaryFunction ElementaryFunctions[16] = {
        {esadd, 7}, {ersadd, 7}, {eleng, 7}, {erleng, 7}, {eatanxy, 3}, {eatanxz, 5}, {esum, 15}, {nullptr, 0},
        {esqrt, 0}, {ersqrt, 0}, {ercpr, 0}, {nullptr, 0}, {esin, 0}, {eatan, 0}, {eexp, 0}, {nullptr, 0}};
}

void vuDecodeLower(VuPair &pair, uint32_t instruction, bool vu1)
{
    pair.lower = nullptr;
    pair.delayedVi = 0u;
    pair.readsVi = 0u;

    if ((pair.raw >> 63) != 0u) // the I bit: this word is a number for I
    {
        pair.lower = loi;
        pair.immediate = static_cast<int32_t>(instruction);
        return;
    }
    if (instruction == 0u || instruction == 0x8000033Cu)
        return;

    const uint32_t lanes = vuFieldLanes(instruction);
    const uint32_t s = vuFieldS(instruction), t = vuFieldT(instruction), d = vuFieldD(instruction);
    const uint32_t viS = s & 0xFu, viT = t & 0xFu, viD = d & 0xFu;
    const uint32_t laneS = laneOf(instruction >> 21), laneT = laneOf(instruction >> 23);
    const int32_t immediate11 = static_cast<int32_t>(instruction << 21) >> 21;
    const int32_t immediate12 = static_cast<int32_t>(((instruction >> 10) & 0x800u) | (instruction & 0x7FFu));
    const int32_t immediate15 = static_cast<int32_t>(((instruction >> 10) & 0x7800u) | (instruction & 0x7FFu));

    pair.lowerMask = vuLaneMask(lanes);
    pair.lowerS = static_cast<uint16_t>(vuOffset(s));
    pair.lowerT = static_cast<uint16_t>(vuOffset(t));
    pair.lowerD = VuOffsetDiscard;
    pair.viS = static_cast<uint8_t>(viS);
    pair.viT = static_cast<uint8_t>(viT);
    pair.immediate = 0;

    const auto target = [](uint32_t reg) { return static_cast<uint8_t>(reg == 0u ? 16u : reg); };
    pair.viD = target(viT);

    const auto readsVf = [&](uint32_t reg, uint32_t mask) { vuAddLanes(pair.reads, reg, mask); };
    const auto writesVf = [&]()
    {
        pair.lowerD = static_cast<uint16_t>(vuTargetOffset(t));
        vuAddLanes(pair.writes, t, lanes);
    };
    const auto readsVi = [&](uint32_t reg)
    {
        if (reg == 0u)
            return;
        pair.readsVi |= static_cast<uint16_t>(1u << reg);
        vuAddVi(pair.reads);
    };
    // The result of an integer instruction.
    const auto writesVi = [&](uint32_t reg, bool delayed)
    {
        pair.viD = target(reg);
        if (delayed)
            pair.delayedVi = static_cast<uint8_t>(reg);
    };
    const auto loadsVi = [&]()
    {
        pair.viT = target(viT);
        pair.lowerT = static_cast<uint16_t>((lanes & 1u) != 0u ? 0u : (lanes & 2u) != 0u ? 1u : (lanes & 4u) != 0u ? 2u : 3u);
        vuAddVi(pair.writes);
    };

    const uint32_t group = instruction >> 25;
    switch (group)
    {
    case 0x00:
        pair.lower = lq;
        pair.immediate = immediate11;
        readsVi(viS);
        writesVf();
        return;
    case 0x01:
        pair.lower = sq;
        pair.immediate = immediate11;
        readsVi(viT);
        readsVf(s, lanes);
        return;
    case 0x04:
        pair.lower = ilw;
        pair.immediate = immediate11;
        readsVi(viS);
        loadsVi();
        return;
    case 0x05:
        pair.lower = isw;
        pair.immediate = immediate11;
        readsVi(viS);
        readsVi(viT);
        return;
    case 0x08: // IADDIU
    case 0x09: // ISUBIU
        pair.lower = iaddImmediate;
        pair.immediate = group == 0x08u ? immediate15 : -immediate15;
        readsVi(viS);
        writesVi(viT, true);
        return;
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
    {
        static constexpr VuHandler handlers[4] = {fceq, fcset, fcand, fcor};
        pair.lower = handlers[group & 3u];
        pair.immediate = static_cast<int32_t>(instruction & 0xFFFFFFu);
        return;
    }
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    {
        static constexpr VuHandler handlers[4] = {fseq, fsset, fsand, fsor};
        pair.lower = handlers[group & 3u];
        pair.immediate = immediate12;
        return;
    }
    case 0x18:
    case 0x1A:
    case 0x1B:
        pair.lower = group == 0x18u ? fmeq : group == 0x1Au ? fmand : fmor;
        readsVi(viS);
        return;
    case 0x1C:
        pair.lower = fcget;
        return;
    case 0x20:
    case 0x21:
        pair.lower = group == 0x20u ? b : bal;
        pair.immediate = immediate11 * 8;
        pair.flags |= VuPairBranch;
        return;
    case 0x24:
    case 0x25:
        pair.lower = group == 0x24u ? jr : jalr;
        pair.flags |= VuPairBranch;
        readsVi(viS);
        return;
    case 0x28:
    case 0x29:
        pair.lower = group == 0x28u ? ibeq : ibne;
        pair.immediate = immediate11 * 8;
        pair.flags |= VuPairBranch;
        readsVi(viS);
        readsVi(viT);
        return;
    case 0x2C:
    case 0x2D:
    case 0x2E:
    case 0x2F:
    {
        static constexpr VuHandler handlers[4] = {ibltz, ibgtz, iblez, ibgez};
        pair.lower = handlers[group & 3u];
        pair.immediate = immediate11 * 8;
        pair.flags |= VuPairBranch;
        readsVi(viS);
        return;
    }
    case 0x40:
        break;
    default:
        pair.flags |= VuPairReservedLower;
        return;
    }

    const uint32_t low = instruction & 0x3Fu;
    if (low < 0x3Cu)
    {
        readsVi(viS);
        switch (low)
        {
        case 0x30:
            pair.lower = iadd;
            break;
        case 0x31:
            pair.lower = isub;
            break;
        case 0x32: // IADDI
            pair.lower = iaddImmediate;
            pair.immediate = static_cast<int32_t>(d << 27) >> 27;
            writesVi(viT, true);
            return;
        case 0x34:
            pair.lower = iand;
            break;
        case 0x35:
            pair.lower = ior;
            break;
        default:
            pair.flags |= VuPairReservedLower;
            return;
        }
        readsVi(viT);
        writesVi(viD, true);
        return;
    }

    const uint32_t special = vuSpecial(instruction);
    const auto needsVu1 = [&]()
    {
        if (!vu1)
            pair.flags |= VuPairReservedLower;
        return vu1;
    };
    switch (special)
    {
    case 0x30:
        pair.lower = moveVf;
        readsVf(s, lanes);
        writesVf();
        return;
    case 0x31:
        pair.lower = mr32;
        readsVf(s, 15u);
        writesVf();
        return;
    case 0x34:
    case 0x36:
        pair.lower = special == 0x34u ? lqi : lqd;
        readsVi(viS);
        writesVi(viS, true);
        writesVf();
        return;
    case 0x35:
    case 0x37:
        pair.lower = special == 0x35u ? sqi : sqd;
        readsVi(viT);
        writesVi(viT, true);
        readsVf(s, lanes);
        return;
    case 0x38:
    case 0x3A:
        pair.lower = special == 0x38u ? divide : reciprocalRoot;
        pair.flags |= VuPairDivider;
        readsVf(s, 1u << laneS);
        readsVf(t, 1u << laneT);
        pair.lowerS = static_cast<uint16_t>(vuOffset(s) + laneS * 4u);
        pair.lowerT = static_cast<uint16_t>(vuOffset(t) + laneT * 4u);
        return;
    case 0x39:
        pair.lower = squareRoot;
        pair.flags |= VuPairDivider;
        readsVf(t, 1u << laneT);
        pair.lowerT = static_cast<uint16_t>(vuOffset(t) + laneT * 4u);
        return;
    case 0x3B: // WAITQ
        pair.flags |= VuPairDivider;
        return;
    case 0x3C:
        pair.lower = mtir;
        readsVf(s, 1u << laneS);
        pair.lowerS = static_cast<uint16_t>(vuOffset(s) + laneS * 4u);
        writesVi(viT, true);
        return;
    case 0x3D:
        pair.lower = mfir;
        readsVi(viS);
        writesVf();
        return;
    case 0x3E: // ILWR
        pair.lower = ilw;
        readsVi(viS);
        loadsVi();
        return;
    case 0x3F: // ISWR
        pair.lower = isw;
        readsVi(viS);
        readsVi(viT);
        return;
    case 0x40:
    case 0x41:
        pair.lower = special == 0x40u ? rnext : rget;
        writesVf();
        return;
    case 0x42:
    case 0x43:
        pair.lower = special == 0x42u ? rinit : rxor;
        readsVf(s, 1u << laneS);
        pair.lowerS = static_cast<uint16_t>(vuOffset(s) + laneS * 4u);
        return;
    case 0x64:
        if (needsVu1())
        {
            pair.lower = mfp;
            writesVf();
        }
        return;
    case 0x68:
    case 0x69:
        pair.lower = special == 0x68u ? xtop : xitop;
        return;
    case 0x6C:
        if (needsVu1())
        {
            pair.lower = xgkick;
            pair.flags |= VuPairKick;
            readsVi(viS);
        }
        return;
    case 0x7B:
        if (needsVu1())
            pair.flags |= VuPairWaitP;
        return;
    default:
        break;
    }

    if (special < 0x70u || ElementaryFunctions[special - 0x70u].handler == nullptr)
    {
        pair.flags |= VuPairReservedLower;
        return;
    }
    if (!needsVu1())
        return;
    const ElementaryFunction &function = ElementaryFunctions[special - 0x70u];
    pair.lower = function.handler;
    pair.flags |= VuPairElementary;
    readsVf(s, function.lanes != 0u ? function.lanes : 1u << laneS);
    if (function.lanes == 0u)
        pair.lowerS = static_cast<uint16_t>(vuOffset(s) + laneS * 4u);
}
