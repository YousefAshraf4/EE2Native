// The program that the loader starts with LoadExecPS2.
#include <debug.h>
#include <kernel.h>
#include <sifrpc.h>
#include <stdio.h>

int main(int argc, char *argv[])
{
    SifInitRpc(0);
    init_scr();
    printf("second program starts, %d arguments\n", argc);
    for (int i = 0; i < argc; i++)
        printf("argument %d: %s\n", i, argv[i]);
    scr_printf("\n\n  Second program: %s\n", argc > 1 ? argv[1] : "no arguments");
    unsigned value = 1;
    for (int i = 0; i < 1000000; i++)
        value = value * 1664525u + 1013904223u;
    printf("second program gives %u\n", value >> 8);
    printf("done\n");
    SleepThread();
    return 0;
}
