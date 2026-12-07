// gdb_suspended_start_inferior:
// Short-lived console program for suspended-launch + GDB attach proof.
// Stable breakpoint symbol: main. Observable markers on stdout (ConPTY).

#include <cstdio>

int main()
{
    std::puts("APPLICATION_MAIN_ENTERED");
    volatile int x = 5;
    x += 10;
    (void)x;
    std::puts("APPLICATION_MAIN_COMPLETED");
    return 7;
}