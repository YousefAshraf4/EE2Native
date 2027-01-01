// The part of rabbitizer that EE2Native's code pages need, as plain functions for a web page.
#include "instructions/RabbitizerInstructionR5900.h"
#include "common/RabbitizerConfig.h"
#include <string.h>

static RabbitizerInstruction instruction;
static char override[512], line[1024];

static void set(uint32_t word, uint32_t address)
{
    RabbitizerConfig_Cfg.regNames.gprAbiNames = RABBITIZER_ABI_N32;
    RabbitizerInstructionR5900_init(&instruction, word, address);
    RabbitizerInstructionR5900_processUniqueId(&instruction);
    RAB_INSTR_FLAGS_SET_r5900DisasmAsData(&instruction, RAB_TRINARY_VAL_FALSE);
}

// Bit 0: a real instruction. Bit 1: a branch, with its target in `target`.
static uint32_t target;
uint32_t branch_target(void) { return target; }
int decode(uint32_t word, uint32_t address)
{
    set(word, address);
    const int valid = RabbitizerInstruction_isValid(&instruction);
    const int branch = valid && RabbitizerInstrDescriptor_isBranch(instruction.descriptor);
    target = branch ? RabbitizerInstruction_getBranchVramGeneric(&instruction) : 0;
    return (valid ? 1 : 0) | (branch ? 2 : 0);
}

// The text of an instruction. What the page wrote to `name_buffer` stands in place of its number.
char *name_buffer(void) { return override; }
const char *text(uint32_t word, uint32_t address)
{
    set(word, address);
    const size_t length = strnlen(override, sizeof(override));
    if (RabbitizerInstruction_getSizeForBuffer(&instruction, length, 0) >= sizeof(line))
        return "";
    const size_t size = RabbitizerInstruction_disassemble(&instruction, line, length ? override : 0, length, 0);
    line[size] = 0;
    override[0] = 0;
    return line;
}
