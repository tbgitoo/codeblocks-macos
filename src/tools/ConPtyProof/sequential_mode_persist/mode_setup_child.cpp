// Temporary ConPTY setup child: clear ENABLE_ECHO_INPUT only, then exit.
// Does not restore the original mode (intentional for persistence test).

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>

int main()
{
    const HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hIn == nullptr || hIn == INVALID_HANDLE_VALUE)
        return 10;

    DWORD original = 0;
    if (!GetConsoleMode(hIn, &original))
        return 11;

    std::printf("SETUP_ORIGINAL_MODE=0x%08lx\n", static_cast<unsigned long>(original));
    std::fflush(stdout);

    const DWORD modified = original & ~static_cast<DWORD>(ENABLE_ECHO_INPUT);
    if (!SetConsoleMode(hIn, modified))
        return 12;

    DWORD readback = 0;
    if (!GetConsoleMode(hIn, &readback))
        return 13;

    std::printf("SETUP_MODIFIED_MODE=0x%08lx\n", static_cast<unsigned long>(readback));

    if ((readback & ENABLE_ECHO_INPUT) != 0)
    {
        std::printf("SETUP_ECHO_CLEARED=0\n");
        std::fflush(stdout);
        return 14;
    }

    std::printf("SETUP_ECHO_CLEARED=1\n");
    std::fflush(stdout);
    return 0;
}