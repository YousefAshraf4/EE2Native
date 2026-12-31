#ifndef PS2RECOMP_INTERPRETER_GENERATOR_H
#define PS2RECOMP_INTERPRETER_GENERATOR_H

#include <string>

namespace ps2recomp
{
    // Writes ps2_interpreter_ops.inc: what every instruction does, as C++ that works on variables instead of
    // constants. It is made from the recompiler's own translation, so both always do the same.
    std::string generateInterpreterOps();
}

#endif
