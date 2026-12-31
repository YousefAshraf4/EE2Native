// EE2Native support code. Written by the tool on every recompile: do not edit.
//
// Write your own code in ../src. Two building blocks:
//
//   EE2N_REPLACE(0x00123456, updatePlayer)      // your C++ runs instead of the game's function
//   {
//       uint32_t player = ee2n::arg(ctx, 0);
//       ee2n::at<float>(rdram, player + 0x20) = 100.0f;
//       ee2n::giveBack(ctx, 1);
//   }
//
//   EE2N_HOOK(0x0012347C, beforeJump)           // runs just before that instruction
//   {
//       ctx->f[12] *= 2.0f;
//   }
//
// Inside a replacement, `return updatePlayer_original(rdram, ctx, runtime);` hands over to the
// game's own code. Make it the last thing you do: the game may switch threads inside it.
#pragma once

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <cstdint>

namespace ee2n
{
    using Function = PS2Runtime::RecompiledFunction;

    struct Replacement
    {
        Replacement(uint32_t address, const char *name, Function function, Function *original);
    };

    struct Hook
    {
        Hook(uint32_t address, Function function);
    };

    // Called by generated code at hooked instructions.
    void callHook(uint32_t address, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

    int runPort(int argc, char *argv[], const char *title);

    // Whole-number arguments 0 to 7 ($a0-$a7) and float arguments 0 to 7 ($f12-$f19).
    inline uint32_t arg(const R5900Context *ctx, int index) { return GPR_U32(ctx, 4 + index); }
    inline float floatArg(const R5900Context *ctx, int index) { return ctx->f[12 + index]; }

    // Return values.
    inline void giveBack(R5900Context *ctx, int32_t value) { SET_GPR_S32(ctx, 2, value); }
    inline void giveBackFloat(R5900Context *ctx, float value) { ctx->f[0] = value; }

    // Game memory: ee2n::at<int32_t>(rdram, 0x00200000) reads or writes one value.
    template <typename T>
    inline T &at(uint8_t *rdram, uint32_t address)
    {
        return *reinterpret_cast<T *>(rdram + (address & 0x01FFFFFFu));
    }
}

#define EE2N_REPLACE(ADDRESS, NAME)                                                                   \
    static void NAME(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);                         \
    [[maybe_unused]] static ee2n::Function NAME##_original = nullptr;                                 \
    static void NAME##_entry(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)                  \
    {                                                                                                 \
        ctx->pc = GPR_U32(ctx, 31); /* return to the caller unless the body goes elsewhere */         \
        NAME(rdram, ctx, runtime);                                                                    \
    }                                                                                                 \
    static const ee2n::Replacement NAME##_registration(ADDRESS, #NAME, NAME##_entry, &NAME##_original); \
    static void NAME([[maybe_unused]] uint8_t *rdram, [[maybe_unused]] R5900Context *ctx,             \
                     [[maybe_unused]] PS2Runtime *runtime)

#define EE2N_HOOK(ADDRESS, NAME)                                                                      \
    static void NAME(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);                         \
    static const ee2n::Hook NAME##_registration(ADDRESS, NAME);                                       \
    static void NAME([[maybe_unused]] uint8_t *rdram, [[maybe_unused]] R5900Context *ctx,             \
                     [[maybe_unused]] PS2Runtime *runtime)
