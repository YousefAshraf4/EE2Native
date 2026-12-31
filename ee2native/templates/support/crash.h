#pragma once

#include <cstdint>

namespace ee2n
{
    // Prints what crashed and where; gamePc gives the game's own position.
    void reportCrashes(uint32_t (*gamePc)());
}
