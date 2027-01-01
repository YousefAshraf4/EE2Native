// The program that the second one loads into memory and starts with ExecPS2.
#include <kernel.h>
#include <stdio.h>

int main(int argc, char *argv[])
{
    printf("third program starts, %d arguments, %s\n", argc, argc > 1 ? argv[1] : "nothing");
    printf("done\n");
    SleepThread();
    return 0;
}
