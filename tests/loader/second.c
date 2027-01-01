// The program that the loader starts with LoadExecPS2. It loads a third one into memory and goes on with that.
#include <debug.h>
#include <kernel.h>
#include <loadfile.h>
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
    t_ExecData third;
    if (SifLoadElf("cdrom0:\\THIRD.ELF;1", &third) < 0)
    {
        printf("the third program is missing\n");
        SleepThread();
    }
    SifLoadFileExit();
    SifExitRpc();
    FlushCache(0);
    FlushCache(2);
    char *arguments[] = {"THIRD.ELF", "from memory"};
    ExecPS2((void *)third.epc, (void *)third.gp, 2, arguments);
    printf("the third program did not start\n");
    SleepThread();
    return 0;
}
