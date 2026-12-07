// Disposable test grandchild — not production. No I/O beyond stdout markers.
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>

int wmain()
{
    const DWORD pid = GetCurrentProcessId();
    wprintf(L"JOB_GRANDCHILD_PID=%lu\n", static_cast<unsigned long>(pid));
    fflush(stdout);
    wprintf(L"JOB_GRANDCHILD_READY\n");
    fflush(stdout);
    for (;;)
        Sleep(1000);
    return 0;
}