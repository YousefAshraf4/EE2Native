// A program in the way of many games: a small main part that loads its stages from the disc, one after the other to
// the same place in memory, and at the end starts a second program. EE2Native's tests make a port of it.
#include <debug.h>
#include <fcntl.h>
#include <kernel.h>
#include <loadfile.h>
#include <sifrpc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "stage.h"

#define STAGE ((void *)0x00600000)
#define STAGE_SIZE 0x10000

int calls = 0;

// The stages call this, as real ones call the main part of their game.
int report(const char *text, int value)
{
    printf("%s %d\n", text, value);
    scr_printf("  %s %d\n", text, value);
    return ++calls;
}

static int load(const char *path)
{
    int file = open(path, O_RDONLY);
    if (file < 0)
        return -1;
    memset(STAGE, 0, STAGE_SIZE);
    int size = read(file, STAGE, STAGE_SIZE);
    close(file);
    FlushCache(0);
    FlushCache(2);
    return size;
}

int main(int argc, char *argv[])
{
    SifInitRpc(0);
    init_scr();
    scr_printf("\n\n  Loader: %s\n", argc > 1 ? argv[1] : "first start");
    printf("loader starts, %d arguments\n", argc);
    for (int round = 0; round < 2; round++)
    {
        for (int number = 1; number <= 2; number++)
        {
            char path[40];
            sprintf(path, "cdrom0:\\STAGE%d.BIN;1", number);
            if (load(path) <= 0)
            {
                printf("%s is missing\n", path);
                SleepThread();
            }
            printf("stage %d gives %d\n", number, ((stage_entry)STAGE)(round));
        }
    }
    printf("calls %d\n", calls);
    char *arguments[] = {"from the loader", "7"};
    LoadExecPS2("cdrom0:\\SECOND.ELF;1", 2, arguments);
    printf("the second program did not start\n");
    SleepThread();
    return 0;
}
