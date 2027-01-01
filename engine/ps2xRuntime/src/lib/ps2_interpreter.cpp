// Runs PS2 code that was not translated to C++: code the recompiler did not find, and code a game loads later.
// It is slower than translated code, but it gives the same results, because the instructions come from the
// recompiler itself (see ps2_interpreter_gen).
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_scheduler.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

namespace
{
    // _mm_set_epi32 of the lanes a VU0 instruction writes; x is the highest bit of the mask and the lowest lane.
    struct Lanes
    {
        __m128i value[16];
        Lanes()
        {
            for (int m = 0; m < 16; ++m)
                value[m] = _mm_set_epi32((m & 1) ? -1 : 0, (m & 2) ? -1 : 0, (m & 4) ? -1 : 0, (m & 8) ? -1 : 0);
        }
        const __m128i &operator[](uint32_t mask) const { return value[mask]; }
    };
    const Lanes kLanes;

    // One instruction without its effect on the program counter.
    void execute(uint32_t raw, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t op_rs = (raw >> 21) & 31u, op_rt = (raw >> 16) & 31u, op_rd = (raw >> 11) & 31u;
        const uint32_t op_sa = (raw >> 6) & 31u, op_mask = (raw >> 21) & 15u, op_imm = raw & 0xFFFFu;
        const uint32_t op_simm = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(op_imm)));
        bool known = true;
#include "ps2_interpreter_ops.inc"
        if (!known)
        {
            if ((raw & 0xFC00003Fu) == 0x48000038u && op_rs >= 16u) // VCALLMS
            {
                const uint32_t address = ((raw >> 6) & 0x1FFu) << 3;
                ctx->vu0_tpc = address;
                runtime->executeVU0Microprogram(rdram, ctx, address);
            }
            else
            {
                char message[96];
                std::snprintf(message, sizeof(message), "Unknown instruction 0x%08X at 0x%08X", raw, ctx->pc);
                throw std::runtime_error(message);
            }
        }
        ctx->r[0] = _mm_setzero_si128();
        ctx->vu0_vf[0] = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f);
        ctx->vi[0] = 0;
    }

    enum class Flow
    {
        Next,
        Branch,       // the target is known; the delay slot runs first
        Call,         // the same, and the program means to come back
        Past,         // a branch that is not taken
        SkipDelay,    // a "likely" branch that is not taken
        System,       // SYSCALL, BREAK and ERET
    };

    // What an instruction does to the program counter.
    Flow control(uint32_t raw, uint32_t pc, R5900Context *ctx, uint32_t &target, PS2Runtime *runtime)
    {
        const uint32_t rs = (raw >> 21) & 31u, rt = (raw >> 16) & 31u;
        const uint32_t nearTarget = pc + 4u + (static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(raw))) << 2);
        const auto when = [&](bool taken, bool likely)
        {
            target = taken ? nearTarget : pc + 8u;
            return taken ? Flow::Branch : likely ? Flow::SkipDelay : Flow::Past;
        };
        const auto link = [&](uint32_t reg)
        {
            if (reg != 0u)
                SET_GPR_U32(ctx, reg, pc + 8u);
        };
        switch (raw >> 26)
        {
        case 0u:
            switch (raw & 63u)
            {
            case 8u: // JR
                target = GPR_U32(ctx, rs);
                return Flow::Branch;
            case 9u: // JALR
                target = GPR_U32(ctx, rs);
                link((raw >> 11) & 31u);
                return Flow::Call;
            case 12u: // SYSCALL
            case 13u: // BREAK
                return Flow::System;
            default:
                return Flow::Next;
            }
        case 1u: // BLTZ, BGEZ and their forms
        {
            if ((rt & 0xCu) != 0u)
                return Flow::Next;
            const bool taken = (rt & 1u) ? GPR_S64(ctx, rs) >= 0 : GPR_S64(ctx, rs) < 0;
            if ((rt & 16u) != 0u)
                link(31u);
            return when(taken, (rt & 2u) != 0u);
        }
        case 2u: // J
        case 3u: // JAL
            target = ((pc + 4u) & 0xF0000000u) | ((raw & 0x3FFFFFFu) << 2);
            if ((raw >> 26) == 2u)
                return Flow::Branch;
            link(31u);
            return Flow::Call;
        case 4u:
        case 20u: // BEQ, BEQL
            return when(GPR_U64(ctx, rs) == GPR_U64(ctx, rt), (raw >> 26) == 20u);
        case 5u:
        case 21u: // BNE, BNEL
            return when(GPR_U64(ctx, rs) != GPR_U64(ctx, rt), (raw >> 26) == 21u);
        case 6u:
        case 22u: // BLEZ, BLEZL
            return when(GPR_S64(ctx, rs) <= 0, (raw >> 26) == 22u);
        case 7u:
        case 23u: // BGTZ, BGTZL
            return when(GPR_S64(ctx, rs) > 0, (raw >> 26) == 23u);
        case 16u:
            if (rs == 16u && (raw & 63u) == 24u) // ERET
                return Flow::System;
            return rs == 8u ? when(runtime->cop0Condition() == ((rt & 1u) != 0u), (rt & 2u) != 0u) : Flow::Next;
        case 17u:
            return rs == 8u ? when(((ctx->fcr31 & 0x800000u) != 0u) == ((rt & 1u) != 0u), (rt & 2u) != 0u) : Flow::Next;
        case 18u:
            return rs == 8u ? when(ps2_cop2_condition(ctx) == ((rt & 1u) != 0u), (rt & 2u) != 0u) : Flow::Next;
        default:
            return Flow::Next;
        }
    }
}

bool ps2InterpretsEverything()
{
    // For checking the interpreter: every program can also run without its translation.
    static const bool everything = std::getenv("EE2N_INTERPRET_ALL") != nullptr;
    return everything;
}

bool PS2Runtime::canInterpret(uint32_t pc) const
{
    // Program memory, as the game sees it directly or uncached. The kernel's part of it is not the game's.
    const uint32_t segment = pc >> 28, physical = pc & 0x0FFFFFFFu;
    if ((pc & 3u) != 0u || (segment != 0u && segment != 2u && segment != 3u) || physical < 0x00080000u ||
        physical >= PS2_RAM_SIZE - 32u)
        return false;
    const uint8_t *code = const_cast<PS2Memory &>(m_memory).getRDRAM() + physical;
    for (int i = 0; i < 32; ++i)
        if (code[i] != 0u)
            return true;
    return false; // empty memory: a wild jump, not code
}

void PS2Runtime::interpret(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const auto fetch = [rdram](uint32_t address)
    {
        uint32_t raw;
        std::memcpy(&raw, rdram + (address & PS2_RAM_MASK), sizeof(raw));
        return raw;
    };
    const auto translated = [runtime](uint32_t address)
    {
        return runtime->hasRecompiledFunction(address) &&
               (!ps2InterpretsEverything() || runtime->m_replacedFunctions.contains(address));
    };

    uint32_t pc = ctx->pc;
    for (;;)
    {
        const uint32_t raw = fetch(pc);
        ctx->pc = pc;
        uint32_t target = 0u;
        const Flow flow = control(raw, pc, ctx, target, runtime);
        if (flow == Flow::Next || flow == Flow::SkipDelay)
        {
            if (flow == Flow::Next)
                execute(raw, rdram, ctx, runtime);
            pc += flow == Flow::Next ? 4u : 8u;
            if (translated(pc) || (pc & PS2_RAM_MASK) < 4u)
            {
                ctx->pc = pc;
                return;
            }
            continue;
        }
        if (flow == Flow::System)
        {
            if ((raw >> 26) != 0u) // ERET
            {
                const bool error = (ctx->cop0_status & 4u) != 0u;
                ctx->pc = error ? ctx->cop0_errorepc : ctx->cop0_epc;
                ctx->cop0_status &= error ? ~4u : ~2u;
                runtime->clearLLBit(ctx);
                return;
            }
            pc += 4u;
            if ((raw & 63u) == 12u)
            {
                ctx->pc = pc;
                runtime->handleSyscall(rdram, ctx, (raw >> 6) & 0xFFFFFu);
            }
            else
            {
                runtime->handleBreak(rdram, ctx);
            }
            continue;
        }

        const auto delaySlot = [&](uint32_t at, uint32_t word)
        {
            ctx->pc = at;
            ctx->in_delay_slot = true;
            ctx->branch_pc = pc;
            execute(word, rdram, ctx, runtime);
            ctx->in_delay_slot = false;
        };
        uint32_t slot = fetch(pc + 4u), second = 0u;
        const Flow slotFlow = control(slot, pc + 4u, ctx, second, runtime);
        if (slotFlow == Flow::Next || slotFlow == Flow::System)
        {
            delaySlot(pc + 4u, slot);
        }
        else if (flow == Flow::Past)
        {
            pc += 4u; // two branches in a row, and the first is not taken
            continue;
        }
        else
        {
            // Both are taken: one instruction runs at the first target, as the delay slot of the second branch.
            if (slotFlow != Flow::SkipDelay)
                delaySlot(target, fetch(target));
            ctx->pc = slotFlow == Flow::Branch || slotFlow == Flow::Call ? second : target + 4u;
            return;
        }

        const bool leaves = translated(target) || runtime->loadedFunction(target) != nullptr || !runtime->canInterpret(target);
        if (flow == Flow::Call && !leaves)
            runtime->noteInterpreted(target);
        if (flow == Flow::Call && leaves)
        {
            if (!runtime->dispatchGuestBranch(rdram, ctx, target, pc, pc + 8u, GuestBranchKind::IndirectCall, "interpreter"))
                return;
            pc += 8u;
            continue;
        }
        ctx->pc = target;
        if (leaves)
            return; // back to translated code, or to nowhere, which the scheduler reports
        if ((target <= pc || flow == Flow::Call) && runtime->eeCheckpointDue())
        {
            runtime->m_interpreterPaused = target;
            return;
        }
        pc = target;
    }
}
