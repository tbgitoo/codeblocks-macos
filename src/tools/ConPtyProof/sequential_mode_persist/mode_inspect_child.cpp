// Second ConPTY child: report console mode, accept input marker, emit acknowledgment.

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
constexpr char kMarker[] = "CONPTY_INPUT_7F3A";
constexpr DWORD kInputWaitMs = 15000;

bool BufferContainsMarker(const std::string& buf)
{
    return buf.find(kMarker) != std::string::npos;
}
} // namespace

int main()
{
    const HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hIn == nullptr || hIn == INVALID_HANDLE_VALUE)
        return 20;

    DWORD mode = 0;
    if (!GetConsoleMode(hIn, &mode))
        return 21;

    std::printf("INSPECT_MODE=0x%08lx\n", static_cast<unsigned long>(mode));
    std::printf("INSPECT_ECHO_INPUT_SET=%d\n", (mode & ENABLE_ECHO_INPUT) ? 1 : 0);
    std::fflush(stdout);

    std::printf("READY_FOR_INPUT\n");
    std::fflush(stdout);

    std::string received;
    const DWORD deadline = GetTickCount() + kInputWaitMs;

    char chunk[256];
    while (GetTickCount() < deadline)
    {
        DWORD bytesRead = 0;
        const BOOL ok = ReadFile(hIn, chunk, sizeof(chunk), &bytesRead, nullptr);
        if (!ok)
        {
            const DWORD err = GetLastError();
            if (err == ERROR_OPERATION_ABORTED)
                break;
            if (err != ERROR_BROKEN_PIPE)
                return 22;
            break;
        }
        if (bytesRead == 0)
        {
            Sleep(5);
            continue;
        }
        received.append(chunk, chunk + bytesRead);
        if (BufferContainsMarker(received))
            break;
    }

    if (!BufferContainsMarker(received))
        return 23;

    std::printf("CHILD_RECEIVED_OK\n");
    std::fflush(stdout);
    return 0;
}