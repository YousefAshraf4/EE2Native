// Built twice, with STAGE 1 and 2, for the same address.
#include "stage.h"

static unsigned mix(unsigned value, int kind)
{
    switch (kind) // becomes a table of addresses in the data of the stage
    {
    case 0: return value * 33u + STAGE;
    case 1: return value ^ (value >> 7);
    case 2: return value + 0x9E3779B9u;
    case 3: return (value << 5) | (value >> 27);
    case 4: return value - STAGE * 1001u;
    case 5: return ~value;
    case 6: return value * value + 1u;
    case 7: return value / 3u;
    default: return 0u;
    }
}

static int __attribute__((noinline)) sum(int round)
{
    unsigned value = STAGE;
    for (int i = 0; i < 400000; i++)
        value = mix(value, (i + round) & 7);
    return (int)(value >> 8);
}

// Only reached through this table, as the objects of many games are.
static int __attribute__((noinline)) scale(int round)
{
    float total = 0.0f;
    for (int i = 1; i <= 1000; i++)
        total += (float)(STAGE * i) / (float)(round + 2);
    return (int)total;
}

static int (*const steps[])(int) = {sum, scale};

int __attribute__((section(".first"))) stage(int round)
{
    int result = 0;
    for (unsigned i = 0; i < sizeof(steps) / sizeof(steps[0]); i++)
    {
        int (*volatile step)(int) = steps[i];
        int value = step(round);
        result += report(STAGE == 1 ? "stage one" : "stage two", value);
    }
    return result;
}
