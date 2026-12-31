#include "ps2recomp/interpreter_generator.h"

#include <fstream>
#include <iostream>

// Run it after any change to the translation of an instruction; a test compares the file with the translation.
int main(int argc, char **argv)
{
    if (argc != 2)
    {
        std::cerr << "Usage: ps2_interpreter_gen <ps2xRuntime/src/lib/ps2_interpreter_ops.inc>\n";
        return 2;
    }
    std::ofstream(argv[1], std::ios::binary) << ps2recomp::generateInterpreterOps();
    return 0;
}
