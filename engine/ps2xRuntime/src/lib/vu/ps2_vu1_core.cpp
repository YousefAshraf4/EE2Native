#include "ps2_vu1_detail.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/gs/ps2_gif_arbiter.h"
#include "runtime/ps2_memory.h"

#include <algorithm>
#include <bit>
#include <ps2_log.h>

// ============================================================================
// The interface
// ============================================================================

VU1Interpreter::VU1Interpreter(Unit unit) : m_core(std::make_unique<VuCore>(unit == Unit::VU1)) {}
VU1Interpreter::~VU1Interpreter() = default;

VU1State &VU1Interpreter::state() { return m_core->state; }
const VU1State &VU1Interpreter::state() const { return m_core->state; }
bool VU1Interpreter::ended() const { return m_core->ended; }
void VU1Interpreter::setRegistersAt4000(VU1State *registers) { m_core->registersAt4000 = registers; }

namespace
{
    void setConstantRegisters(VU1State &state)
    {
        state.vf[0][0] = state.vf[0][1] = state.vf[0][2] = 0.0f;
        state.vf[0][3] = 1.0f;
        state.vi[0] = 0;
    }
}

void VU1Interpreter::reset()
{
    VuCore &core = *m_core;
    core.state = VU1State{};
    core.state.q = 1.0f;
    core.state.r = 0x3F800000u;
    setConstantRegisters(core.state);
    core.cycleBase = 0;
    core.clock = 0;
    core.resetPipelines();
}

void VU1Interpreter::execute(uint8_t *vuCode, uint32_t codeSize,
                             uint8_t *vuData, uint32_t dataSize,
                             GS &gs, PS2Memory *memory,
                             uint32_t startPC, uint32_t top, uint32_t itop,
                             uint32_t maxCycles)
{
    VuCore &core = *m_core;
    core.state.pc = startPC & core.pcMask;
    core.ended = true;
    resume(vuCode, codeSize, vuData, dataSize, gs, memory, top, itop, maxCycles);
}

void VU1Interpreter::resume(uint8_t *vuCode, uint32_t codeSize,
                            uint8_t *vuData, uint32_t dataSize,
                            GS &gs, PS2Memory *memory,
                            uint32_t top, uint32_t itop, uint32_t maxCycles)
{
    VuCore &core = *m_core;
    core.code = vuCode;
    core.codeSize = std::min(codeSize & ~7u, VuCore::MaxPairs * 8u);
    core.data = vuData;
    core.dataSize = std::bit_floor(dataSize);
    core.dataMask = core.dataSize / 16u - 1u;
    core.gs = &gs;
    core.memory = memory;
    core.state.top = top;
    core.state.itop = itop;
    core.state.stoppedByD = false;
    core.state.stoppedByT = false;
    setConstantRegisters(core.state);
    if (vuCode == nullptr || vuData == nullptr || core.dataSize < 16u)
        return;
    if (core.ended)
    {
        // Nothing is on its way any more, so the clock can start again. The first instruction has no delay slot.
        core.resetPipelines();
        core.nextPc = core.state.pc + 8u >= core.codeSize ? 0u : core.state.pc + 8u;
    }
    core.run(maxCycles);
}

// ============================================================================
// The pipelines
// ============================================================================

VuCore::VuCore(bool isVu1) : state{}, vu1(isVu1), pcMask(isVu1 ? 0x3FF8u : 0x0FF8u)
{
    state.q = 1.0f;
    state.r = 0x3F800000u;
    setConstantRegisters(state);
    resetPipelines();
    // Pairs are compared with the program memory before they run, so any decoded pair will do for a start.
    decode(pairs[0], 0u);
    std::fill(pairs.begin() + 1, pairs.end(), pairs[0]);
}

void VuCore::resetPipelines()
{
    cycleBase += static_cast<uint32_t>(clock);
    clock = 0;
    branchTaken = false;
    previous = nullptr;
    flagHead = flagTail = 0;
    workingClip = state.clip;
    dividerBusy = false;
    elementaryCount = 0;
    elementaryFree = 0;
    std::fill(std::begin(viReady), std::end(viReady), 0);
    std::fill(std::begin(written), std::end(written), _mm_setzero_si128());
    ending = stopAfterSlot = stopD = stopT = false;
    path1.active = false;
}

void VuCore::settleFlags(int32_t until)
{
    // Of several results only the last one stays in the MAC flags; the sticky flags collect all of them.
    uint32_t last = 0u, current = 0u, collected = 0u, seen = 0u;
    const auto any = [](uint32_t mac)
    {
        return ((mac & 0xFu) != 0u ? 1u : 0u) | ((mac & 0xF0u) != 0u ? 2u : 0u) |
               ((mac & 0xF00u) != 0u ? 4u : 0u) | ((mac & 0xF000u) != 0u ? 8u : 0u);
    };
    for (; flagHead != flagTail; ++flagHead)
    {
        const VuFlagEntry &entry = flags[flagHead % FlagEntries];
        if (entry.ready > until)
            break;
        seen |= entry.kinds;
        if ((entry.kinds & VuFlagStatus) != 0u)
        {
            last = current = entry.value;
            collected |= entry.value;
        }
        else if ((entry.kinds & VuFlagMac) != 0u)
            last = entry.value;
        else if ((entry.kinds & VuFlagSticky) != 0u)
        {
            collected = 0u;
            state.status = (state.status & 0x03Fu) | entry.value;
        }
        else
            state.clip = entry.value;
    }

    if ((seen & VuFlagStatus) != 0u)
    {
        state.status = (state.status & 0xFF0u) | any(current) | any(collected | collected >> 16) << 6;
    }
    if ((seen & VuFlagMac) != 0u)
    {
        // The registers count the lanes the other way around.
        state.mac = vuReverseLanes(last & 15u) | vuReverseLanes((last >> 4) & 15u) << 4 |
                    vuReverseLanes((last >> 8) & 15u) << 8 | vuReverseLanes((last >> 12) & 15u) << 12;
    }
}

void VuCore::settle()
{
    if (dividerBusy && dividerReady <= clock)
    {
        // Sticky bits that were set before must be in place first.
        settleFlags(dividerReady);
        dividerBusy = false;
        state.q = dividerValue;
        state.status = (state.status & 0xFCFu) | dividerStatus | dividerStatus << 6;
    }
    settleFlags(clock);
}

void VuCore::settleP(int32_t until)
{
    while (elementaryCount != 0u && elementary[0].ready <= until)
    {
        state.p = elementary[0].value;
        elementary[0] = elementary[1];
        --elementaryCount;
    }
}

void VuCore::startDivider(float value, int32_t latency, uint32_t status)
{
    dividerBusy = true;
    dividerReady = clock + latency;
    dividerValue = value;
    dividerStatus = status;
}

void VuCore::startElementary(float value, int32_t latency)
{
    settleP(clock);
    elementary[elementaryCount++] = {clock + latency, value};
    // The unit is free one cycle before its result can be seen.
    elementaryFree = clock + latency - 1;
}

// How long the pair waits for registers that are still being written.
int32_t VuCore::waitForOperands(const VuPair &pair) const
{
    const __m128i vfOnly = _mm_set_epi32(-1, -1, -1, -16);
    const __m128i reads = _mm_and_si128(pair.reads, vfOnly);
    int32_t wait = 0;
    for (int age = 0; age < 3 && wait == 0; ++age)
        if (!_mm_testz_si128(reads, written[age]))
            wait = Latency - 1 - age;
    for (uint32_t set = pair.readsVi; set != 0u; set &= set - 1u)
        wait = std::max(wait, viReady[std::countr_zero(set)] - clock);
    return wait;
}

int32_t VuCore::waitForUnits(const VuPair &pair)
{
    int32_t until = clock;
    if ((pair.flags & VuPairDivider) != 0u && dividerBusy)
        until = std::max(until, dividerReady);
    if ((pair.flags & VuPairElementary) != 0u)
        until = std::max(until, elementaryFree);
    if ((pair.flags & VuPairWaitP) != 0u && elementaryCount != 0u)
        until = std::max(until, elementary[elementaryCount - 1u].ready);
    if ((pair.flags & VuPairKick) != 0u && path1.active)
        until = std::max(until, finishPath1());
    return until - clock;
}

void VuCore::advance(int32_t cycles)
{
    clock += cycles;
    for (; cycles > 0; --cycles)
    {
        written[2] = written[1];
        written[1] = written[0];
        written[0] = _mm_setzero_si128();
        if (_mm_testz_si128(_mm_or_si128(written[1], written[2]), _mm_set1_epi32(-1)))
            break;
    }
}

// The program is over: everything that is on its way arrives.
void VuCore::flush()
{
    int32_t last = clock;
    for (int age = 0; age < 3; ++age)
    {
        if (!_mm_testz_si128(written[age], _mm_set1_epi32(-1)))
        {
            last = clock + Latency - 1 - age;
            break;
        }
    }
    if (flagTail != flagHead)
        last = std::max(last, flags[(flagTail - 1u) % FlagEntries].ready);
    if (dividerBusy)
        last = std::max(last, dividerReady);
    if (elementaryCount != 0u)
        last = std::max(last, elementary[elementaryCount - 1u].ready);
    if (path1.active)
        last = std::max(last, finishPath1());
    clock = last;
    settle();
    settleP(clock);
    std::fill(std::begin(written), std::end(written), _mm_setzero_si128());
}

// ============================================================================
// XGKICK: the GIF reads one quadword of the packet every two cycles while the program goes on. Copying is put off
// until something could see a difference: a store, another XGKICK or the end.
// ============================================================================

void VuCore::startPath1(uint32_t address)
{
    if (!vu1)
        return;
    path1.active = true;
    path1.lastTag = false;
    path1.started = clock;
    path1.source = address & dataMask;
    path1.copied = 0u;
    path1.tagEnd = 0u;
}

// Copies until `quadwords` of the packet are done.
void VuCore::copyPath1(uint32_t quadwords)
{
    const uint32_t end = std::min(quadwords, VuPath1::BufferSize / 16u) * 16u;
    while (path1.copied < end)
    {
        uint32_t offset = path1.copied;
        if (offset == path1.tagEnd)
        {
            uint64_t tag;
            std::memcpy(&tag, data + ((path1.source + offset / 16u) & dataMask) * 16u, sizeof(tag));
            const uint32_t loops = static_cast<uint32_t>(tag & 0x7FFFu);
            const uint32_t format = static_cast<uint32_t>((tag >> 58) & 3u);
            uint32_t registers = static_cast<uint32_t>(tag >> 60);
            registers = registers == 0u ? 16u : registers;
            const uint32_t body = format == 0u ? loops * registers : format == 1u ? (loops * registers + 1u) / 2u : loops;
            path1.tagEnd = offset + (1u + body) * 16u;
            path1.lastTag = ((tag >> 15) & 1u) != 0u;
        }
        for (uint32_t stop = std::min(end, path1.tagEnd); offset < stop;)
        {
            const uint32_t from = ((path1.source + offset / 16u) & dataMask) * 16u;
            const uint32_t size = std::min(stop - offset, dataSize - from);
            std::memcpy(path1.packet.data() + offset, data + from, size);
            offset += size;
        }
        path1.copied = offset;
        if (offset == path1.tagEnd && path1.lastTag)
        {
            path1.active = false;
            if (memory != nullptr)
                memory->submitGifPacket(GifPathId::Path1, path1.packet.data(), offset);
            else if (gs != nullptr)
                gs->processGIFPacket(path1.packet.data(), offset);
            return;
        }
    }
    if (path1.copied == VuPath1::BufferSize)
    {
        // A packet cannot be that long: there is no end tag anywhere in the memory.
        path1.active = false;
        RUNTIME_ERROR("[VU1] XGKICK at 0x" << std::hex << state.pc << " sends data without an end (from 0x"
                                           << path1.source * 16u << ")" << std::dec << '\n');
    }
}

// Copies the rest of the packet and returns the cycle at which the GIF has read it.
int32_t VuCore::finishPath1()
{
    copyPath1(VuPath1::BufferSize / 16u);
    return path1.started + static_cast<int32_t>(path1.copied / 16u) * 2 - 1;
}

// ============================================================================
// VU0's window on the registers of VU1
// ============================================================================

namespace
{
    uint32_t *windowRegister(VU1State &registers, uint32_t index)
    {
        if (index < 16u)
            return reinterpret_cast<uint32_t *>(&registers.vi[index == 0u ? 16u : index]);
        switch (index)
        {
        case 16:
            return &registers.status;
        case 17:
            return &registers.mac;
        case 18:
            return &registers.clip;
        case 20:
            return &registers.r;
        case 21:
            return reinterpret_cast<uint32_t *>(&registers.i);
        case 22:
            return reinterpret_cast<uint32_t *>(&registers.q);
        case 23:
            return reinterpret_cast<uint32_t *>(&registers.p);
        default:
            return nullptr;
        }
    }
}

__m128 VuCore::loadRegister(uint32_t address) const
{
    const uint32_t index = address & 0x3Fu;
    if (index < 32u)
        return _mm_load_ps(registersAt4000->vf[index]);
    if (index == 32u)
        return _mm_setzero_ps();
    const uint32_t *source = windowRegister(*registersAt4000, index - 32u);
    const uint32_t value = source == nullptr ? 0u : index < 48u ? *source & 0xFFFFu : *source;
    return _mm_castsi128_ps(_mm_cvtsi32_si128(static_cast<int32_t>(value)));
}

void VuCore::storeRegister(uint32_t address, __m128 value, __m128 mask)
{
    const uint32_t index = address & 0x3Fu;
    if (index < 32u)
    {
        if (index != 0u)
            _mm_store_ps(registersAt4000->vf[index], PS2_BLENDV_PS(_mm_load_ps(registersAt4000->vf[index]), value, mask));
        return;
    }
    uint32_t *target = windowRegister(*registersAt4000, index - 32u);
    if (target == nullptr || (_mm_movemask_ps(mask) & 1) == 0)
        return;
    const int32_t bits = _mm_cvtsi128_si32(_mm_castps_si128(value));
    *target = static_cast<uint32_t>(index < 48u ? static_cast<int16_t>(bits) : bits);
}

// ============================================================================
// Decoding and running
// ============================================================================

void VuCore::decode(VuPair &pair, uint64_t raw)
{
    const uint32_t lowerWord = static_cast<uint32_t>(raw), upperWord = static_cast<uint32_t>(raw >> 32);
    pair.raw = raw;
    pair.flags = 0u;
    pair.reads = pair.writes = _mm_setzero_si128();

    vuDecodeUpper(pair, upperWord);
    const __m128i upperReads = pair.reads, upperWrites = pair.writes;
    pair.reads = pair.writes = _mm_setzero_si128();
    vuDecodeLower(pair, lowerWord, vu1);
    const __m128i lowerReads = pair.reads, lowerWrites = pair.writes;
    pair.reads = _mm_or_si128(upperReads, lowerReads);

    if ((upperWord & 0x40000000u) != 0u)
        pair.flags |= VuPairEnd;
    if ((upperWord & 0x10000000u) != 0u)
        pair.flags |= VuPairD;
    if ((upperWord & 0x08000000u) != 0u)
        pair.flags |= VuPairT;

    // Both instructions read the registers as they were before the pair. Running the upper one first is right unless
    // the lower one reads its result.
    const __m128i vfOnly = _mm_set_epi32(-1, -1, -1, -16);
    const auto overlap = [vfOnly](__m128i a, __m128i b) { return !_mm_testz_si128(_mm_and_si128(a, vfOnly), b); };
    if (overlap(lowerReads, upperWrites))
        pair.flags |= overlap(upperReads, lowerWrites) ? VuPairExchange : VuPairLowerFirst;

    // When both write the same register, the lower one loses.
    if (pair.lowerD != VuOffsetDiscard && pair.lowerD == pair.upperD && pair.upperLanes != 0u &&
        !_mm_testz_si128(lowerWrites, _mm_set1_epi32(-1)))
    {
        pair.lowerD = VuOffsetDiscard;
        pair.flags &= ~VuPairOrder;
        pair.writes = upperWrites;
    }
    else
        pair.writes = _mm_or_si128(upperWrites, lowerWrites);
}

void VuCore::report(const VuPair &pair)
{
    const bool upper = (pair.flags & VuPairReservedUpper) != 0u;
    RUNTIME_ERROR("[VU" << (vu1 ? "1" : "0") << "] unknown " << (upper ? "upper" : "lower") << " instruction 0x"
                        << std::hex << static_cast<uint32_t>(upper ? pair.raw >> 32 : pair.raw)
                        << " at 0x" << state.pc << std::dec << ", the program stops there\n");
}

// Waits until the pair can start. Returns false if that is not before `end`.
bool VuCore::prepare(const VuPair &pair, int32_t end)
{
    const int32_t wait = std::max(waitForOperands(pair), waitForUnits(pair));
    if (wait > 0)
    {
        advance(std::min(wait, end - clock));
        if (clock >= end)
            return false;
    }
    if ((pair.flags & (VuPairReadsQ | VuPairDivider)) != 0u && dividerBusy && dividerReady <= clock)
        settle();
    return true;
}

// The instructions of a pair whose order matters.
void VuCore::runInOrder(const VuPair &pair)
{
    const __m128 all = _mm_castsi128_ps(_mm_set1_epi32(-1));
    if ((pair.flags & VuPairLowerFirst) != 0u)
    {
        pair.lower(*this, pair);
        pair.upper(*this, pair);
        return;
    }
    const __m128 before = vector(pair.upperD);
    pair.upper(*this, pair);
    const __m128 after = vector(pair.upperD);
    write(pair.upperD, before, all);
    pair.lower(*this, pair);
    write(pair.upperD, after, all);
}

// Called after pairs with an E, D or T bit and after the pair behind one. Returns true at the end of the program.
bool VuCore::stops(const VuPair &pair)
{
    const bool byD = (pair.flags & VuPairD) != 0u && state.dBitEnabled;
    const bool byT = (pair.flags & VuPairT) != 0u && state.tBitEnabled;
    if (stopAfterSlot)
    {
        state.stoppedByD = stopD;
        state.stoppedByT = stopT;
        return true;
    }
    if (ending)
        return true;
    if (byD || byT)
    {
        if ((pair.flags & VuPairBranch) == 0u)
        {
            state.stoppedByD = byD;
            state.stoppedByT = byT;
            return true;
        }
        if ((pair.flags & VuPairEnd) == 0u)
        {
            stopAfterSlot = true;
            stopD = byD;
            stopT = byT;
            return false;
        }
    }
    ending = (pair.flags & VuPairEnd) != 0u;
    return false;
}

void VuCore::run(uint32_t maxCycles)
{
    const Ps2FloatMode mode(Ps2FloatMode::Game);
    const int32_t end = clock + static_cast<int32_t>(std::min<uint32_t>(maxCycles, INT32_MAX / 2));
    ended = false;

    // Copies of the members that change with every pair. The members follow for the instructions that look at them.
    int32_t now = clock;
    uint32_t pc = state.pc, next = nextPc;
    __m128i written1 = written[0], written2 = written[1], written3 = written[2];
    uint32_t lookAt = ending || stopAfterSlot ? VuPairEnd : 0u; // set while the pair behind an E, D or T bit runs
    VuPair *const table = pairs.data();
    const auto keep = [&]()
    {
        clock = now;
        state.pc = pc;
        nextPc = next;
        written[0] = written1;
        written[1] = written2;
        written[2] = written3;
    };

    if (pc >= codeSize)
        ended = true;
    while (now < end && !ended)
    {
        VuPair &pair = table[pc / 8u];
        uint64_t raw;
        std::memcpy(&raw, code + pc, sizeof(raw));
        if (pair.raw != raw)
            decode(pair, raw);

        const uint32_t flagsOfPair = pair.flags;
        if ((flagsOfPair & (VuPairBefore | VuPairReservedUpper | VuPairReservedLower)) != 0u ||
            !_mm_testz_si128(pair.reads, _mm_or_si128(_mm_or_si128(written1, written2), written3)))
        {
            keep();
            if ((flagsOfPair & (VuPairReservedUpper | VuPairReservedLower)) != 0u)
            {
                report(pair);
                ended = true;
                break;
            }
            const bool ready = prepare(pair, end);
            now = clock;
            written1 = written[0];
            written2 = written[1];
            written3 = written[2];
            if (!ready)
                break;
        }

        clock = now;
        state.pc = pc;
        nextPc = next;
        if ((flagsOfPair & VuPairOrder) == 0u)
        {
            if (pair.upper != nullptr)
                pair.upper(*this, pair);
            if (pair.lower != nullptr)
                pair.lower(*this, pair);
        }
        else
            runInOrder(pair);

        written3 = written2;
        written2 = written1;
        written1 = pair.writes;
        previous = &pair;
        ++now;

        pc = next;
        next += 8u;
        if (next >= codeSize)
            next = 0u;
        if (((flagsOfPair | lookAt) & (VuPairBranch | VuPairStops)) == 0u)
            continue;
        if (branchTaken)
        {
            next = branchTarget < codeSize ? branchTarget : 0u;
            branchTaken = false;
        }
        if (((flagsOfPair | lookAt) & VuPairStops) != 0u)
        {
            ended = stops(pair);
            lookAt = ending || stopAfterSlot ? VuPairEnd : 0u;
        }
    }

    keep();
    if (ended)
    {
        flush();
        ending = stopAfterSlot = stopD = stopT = false;
    }
    else
    {
        catchUpPath1();
        settle();
        settleP(clock);
    }
    state.cycles = cycleBase + static_cast<uint32_t>(clock);
}
