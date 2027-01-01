#ifndef PS2_VU1_H
#define PS2_VU1_H

#include <cstdint>
#include <memory>

class GS;
class PS2Memory;

// The registers of a vector unit as programs and the runtime see them. The interpreter addresses operands by their
// offset in this structure, so the vectors stay on 16-byte boundaries.
struct alignas(16) VU1State
{
    float vf[32][4];
    float discardedVf[4]; // where instructions that write VF0 put their result
    float acc[4];
    int32_t vi[17];       // the last one takes what programs write to VI0
    float q;
    float p;
    float i;
    uint32_t r;
    uint32_t pc;
    uint32_t mac;
    uint32_t clip;
    uint32_t status;
    uint64_t cycles;
    bool dBitEnabled;
    bool tBitEnabled;
    bool stoppedByD;
    bool stoppedByT;
    uint32_t top;  // VIF TOP visible to XTOP
    uint32_t itop; // VIF ITOP visible to XITOP
};

struct VuCore;

// Runs the micro programs of VU0 or VU1.
//
// Every 8-byte pair of instructions is translated once to a pair of handlers with their operands and kept until the
// program memory at that address changes. Results are written when an instruction starts; what a program can see of
// the pipelines is kept exactly: the cycles that it waits for operands, and the late arrival of Q, P, the flags and
// the data of an XGKICK.
class VU1Interpreter
{
public:
    enum class Unit : uint8_t
    {
        VU0,
        VU1
    };

    explicit VU1Interpreter(Unit unit = Unit::VU1);
    ~VU1Interpreter();
    VU1Interpreter(const VU1Interpreter &) = delete;
    VU1Interpreter &operator=(const VU1Interpreter &) = delete;

    void reset();

    // The size of the data memory must be a power of two.
    void execute(uint8_t *vuCode, uint32_t codeSize,
                 uint8_t *vuData, uint32_t dataSize,
                 GS &gs, PS2Memory *memory = nullptr,
                 uint32_t startPC = 0, uint32_t top = 0, uint32_t itop = 0,
                 uint32_t maxCycles = 65536);

    void resume(uint8_t *vuCode, uint32_t codeSize,
                uint8_t *vuData, uint32_t dataSize,
                GS &gs, PS2Memory *memory = nullptr,
                uint32_t top = 0, uint32_t itop = 0, uint32_t maxCycles = 65536);

    // False when the last call stopped because its cycles were used up.
    bool ended() const;

    // VU0 sees the registers of VU1 at 0x4000 in its data memory.
    void setRegistersAt4000(VU1State *registers);

    VU1State &state();
    const VU1State &state() const;

private:
    std::unique_ptr<VuCore> m_core;
};

#endif
