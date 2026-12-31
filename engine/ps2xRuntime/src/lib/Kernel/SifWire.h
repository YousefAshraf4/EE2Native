#pragma once

#include "ps2_runtime.h"

#include <cstdint>

// The IOP's end of the SIF command protocol.
//
// Programs built with Sony's SDK get their sceSif* functions replaced by name. Everything else, such as
// homebrew or a library version nobody has a signature for, keeps its own copy of the library and talks to
// the IOP in packets: "start", "bind service X", "call function N". This answers those packets, so such a
// program runs as it is.
namespace ps2_sif_wire
{
    void reset();

    // True for the addresses this file hands out. They lie outside IOP memory, so nothing else uses them.
    bool ownsAddress(uint32_t iopAddress);

    // One entry of a SetDma list that went to an address of ours. Call for each, in order.
    void receive(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime,
                 uint32_t eeSource, uint32_t iopAddress, uint32_t size);

    // True once the program has given the IOP a packet buffer.
    bool active();

    // Hands the next answer to the program if it can take one now.
    void pump(uint8_t *rdram, PS2Runtime *runtime);

    // The program has emptied its packet buffer and set up the channel again.
    void channelReady(uint8_t *rdram, PS2Runtime *runtime);

    // What the IOP shows in SMCOM (2) and SMFLAG (4); false for registers it does not own.
    bool readRegister(uint32_t reg, uint32_t &value);
}
