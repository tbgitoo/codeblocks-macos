// gdb_attach_parent:
// - creates ConPTY + pipes
// - launches gdb_attach_inferior.exe attached via STARTUPINFOEX + PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
// - prints the inferior PID (for manual Windows GDB attach)
// - forwards interactive parent-console input to the ConPTY input pipe
// - prints raw inferior output incrementally
// - cleans up deterministically after inferior exit
//
// This parent intentionally does NOT enforce a short timeout and does NOT
// terminate the inferior merely because GDB stops it at a breakpoint.

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x0A000006
#endif

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincon.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

static std::wstring GetExeDir()
{
    wchar_t buf[MAX_PATH]{0};
    const DWORD len = GetModuleFileNameW(NULL, buf, static_cast<DWORD>(std::size(buf)));
    if (len == 0 || len >= MAX_PATH)
        return L".";
    std::wstring p(buf, len);
    const size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos)
        return L".";
    return p.substr(0, pos);
}

static std::wstring ResolveInferiorExePath()
{
    return GetExeDir() + L"\\gdb_attach_inferior.exe";
}

struct PipeHandles {
    HANDLE hPipeWrite = INVALID_HANDLE_VALUE; // parent -> inferior stdin
    HANDLE hPipeRead = INVALID_HANDLE_VALUE;  // inferior -> parent stdout
    HANDLE hPipePTYIn = INVALID_HANDLE_VALUE; // ConPTY input read end (PTY end)
    HANDLE hPipePTYOut = INVALID_HANDLE_VALUE;// ConPTY output write end (PTY end)
};

struct LaunchHandles {
    HANDLE hChildProcess = INVALID_HANDLE_VALUE;
    HANDLE hChildThread = INVALID_HANDLE_VALUE;
    HPCON hPC = nullptr;
};

static void ReaderThreadProc(HANDLE hPipeOut, std::atomic<bool>& stopFlag)
{
    char buf[512];
    DWORD bytesRead = 0;

    while (!stopFlag.load(std::memory_order_relaxed)) {
        BOOL ok = ReadFile(hPipeOut, buf, sizeof(buf), &bytesRead, NULL);
        if (!ok || bytesRead == 0)
            break;

        // Print raw output directly.
        (void)std::fwrite(buf, 1, bytesRead, stdout);
        std::fflush(stdout);
    }
}

static void InputThreadProc(HANDLE hPipeWrite,
                             std::atomic<bool>& stopFlag)
{
    HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
    if (hStdin == INVALID_HANDLE_VALUE)
        return;

    // Read single characters to preserve line boundaries and keep logic minimal.
    std::string line;
    line.reserve(256);

    for (;;) {
        if (stopFlag.load(std::memory_order_relaxed))
            break;

        char ch = 0;
        DWORD readChars = 0;
        const BOOL ok = ReadConsoleA(hStdin, &ch, 1, &readChars, NULL);
        if (!ok || readChars == 0) {
            // If we're stopping, allow the thread to exit cleanly.
            if (stopFlag.load(std::memory_order_relaxed))
                break;
            continue;
        }

        if (ch == '\r' || ch == '\n') {
            // Submit Enter as CR only, matching the existing ConPtyProof behavior.
            std::string payload = line;
            payload.push_back('\r');
            if (hPipeWrite != INVALID_HANDLE_VALUE) {
                DWORD written = 0;
                (void)WriteFile(hPipeWrite,
                                 payload.data(),
                                 static_cast<DWORD>(payload.size()),
                                 &written,
                                 NULL);
            }
            line.clear();
            continue;
        }

        // Basic backspace handling for interactive usability.
        if (ch == '\b') {
            if (!line.empty())
                line.pop_back();
            continue;
        }

        line.push_back(ch);
    }
}

int main()
{
    HRESULT hr = E_UNEXPECTED;

    PipeHandles pipes;
    LaunchHandles launch;
    STARTUPINFOEX startupInfo{};
    std::memset(&startupInfo, 0, sizeof(startupInfo));
    LPPROC_THREAD_ATTRIBUTE_LIST lpAttrList = nullptr;

    std::atomic<bool> stopFlag{false};
    std::atomic<bool> stopInput{false};
    std::thread readerThread;
    std::thread inputThread;

    auto cleanup = [&]() {
        stopInput.store(true, std::memory_order_relaxed);
        stopFlag.store(true, std::memory_order_relaxed);

        // Unblock the reader first by closing/cancelling the output pipe.
        if (pipes.hPipeRead != INVALID_HANDLE_VALUE) {
            CancelIoEx(pipes.hPipeRead, NULL);
            CloseHandle(pipes.hPipeRead);
            pipes.hPipeRead = INVALID_HANDLE_VALUE;
        }

        if (inputThread.joinable()) {
            // Unblock ReadConsole in the input thread.
            HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
            if (hStdin != INVALID_HANDLE_VALUE) {
                CancelSynchronousIo(hStdin);
            }
            inputThread.join();
        }

        if (readerThread.joinable()) {
            readerThread.join();
        }

        if (launch.hPC != nullptr) {
            ClosePseudoConsole(launch.hPC);
            launch.hPC = nullptr;
        }

        if (pipes.hPipePTYIn != INVALID_HANDLE_VALUE) {
            CloseHandle(pipes.hPipePTYIn);
            pipes.hPipePTYIn = INVALID_HANDLE_VALUE;
        }
        if (pipes.hPipePTYOut != INVALID_HANDLE_VALUE) {
            CloseHandle(pipes.hPipePTYOut);
            pipes.hPipePTYOut = INVALID_HANDLE_VALUE;
        }

        if (pipes.hPipeWrite != INVALID_HANDLE_VALUE) {
            CloseHandle(pipes.hPipeWrite);
            pipes.hPipeWrite = INVALID_HANDLE_VALUE;
        }

        if (launch.hChildThread != INVALID_HANDLE_VALUE) {
            CloseHandle(launch.hChildThread);
            launch.hChildThread = INVALID_HANDLE_VALUE;
        }
        if (launch.hChildProcess != INVALID_HANDLE_VALUE) {
            CloseHandle(launch.hChildProcess);
            launch.hChildProcess = INVALID_HANDLE_VALUE;
        }

        if (lpAttrList != nullptr) {
            DeleteProcThreadAttributeList(lpAttrList);
            std::free(lpAttrList);
            lpAttrList = nullptr;
        }
    };

    // ---- ConPTY create + pipes ----
    COORD consoleSize{};
    consoleSize.X = 80;
    consoleSize.Y = 25;

    if (!CreatePipe(&pipes.hPipePTYIn, &pipes.hPipeWrite, NULL, 0)) {
        std::printf("CreatePipe failed (PTYIn/PipeWrite): %lu\n", GetLastError());
        cleanup();
        return 1;
    }

    if (!CreatePipe(&pipes.hPipeRead, &pipes.hPipePTYOut, NULL, 0)) {
        std::printf("CreatePipe failed (PipeRead/PtyOut): %lu\n", GetLastError());
        cleanup();
        return 1;
    }

    hr = CreatePseudoConsole(consoleSize, pipes.hPipePTYIn, pipes.hPipePTYOut, 0, &launch.hPC);
    if (FAILED(hr) || launch.hPC == nullptr) {
        std::printf("CreatePseudoConsole failed: hr=0x%08lx\n", (unsigned long)hr);
        cleanup();
        return 1;
    }

    // ---- STARTUPINFOEX + pseudoconsole attribute ----
    std::memset(&startupInfo, 0, sizeof(startupInfo));
    startupInfo.StartupInfo.cb = sizeof(STARTUPINFOEX);

    SIZE_T attrListSize = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &attrListSize);
    lpAttrList = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(std::malloc(attrListSize));
    if (!lpAttrList) {
        std::printf("malloc(lpAttrList) failed\n");
        cleanup();
        return 1;
    }

    startupInfo.lpAttributeList = lpAttrList;

    if (!InitializeProcThreadAttributeList(startupInfo.lpAttributeList, 1, 0, &attrListSize)) {
        std::printf("InitializeProcThreadAttributeList failed: %lu\n", GetLastError());
        cleanup();
        return 1;
    }

    if (!UpdateProcThreadAttribute(startupInfo.lpAttributeList, 0,
                                    PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
                                    launch.hPC, sizeof(HPCON),
                                    NULL, NULL)) {
        std::printf("UpdateProcThreadAttribute(PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE) failed: %lu\n",
                    GetLastError());
        cleanup();
        return 1;
    }

    // ---- Launch inferior inside ConPTY ----
    const std::wstring inferiorExe = ResolveInferiorExePath();
    std::vector<wchar_t> cmdBuf(inferiorExe.begin(), inferiorExe.end());
    cmdBuf.push_back(L'\0');

    PROCESS_INFORMATION pi{};
    std::memset(&pi, 0, sizeof(pi));

    // Start reader/input threads before any user interaction.
    readerThread = std::thread(ReaderThreadProc, pipes.hPipeRead, std::ref(stopFlag));
    inputThread = std::thread(InputThreadProc, pipes.hPipeWrite, std::ref(stopInput));

    BOOL created = CreateProcessW(
        NULL,                               // application name
        cmdBuf.data(),                      // command line (writable)
        NULL, NULL,                         // security
        FALSE,                              // inherit handles
        EXTENDED_STARTUPINFO_PRESENT,
        NULL,                               // environment
        NULL,                               // current directory
        reinterpret_cast<LPSTARTUPINFOW>(&startupInfo),
        &pi);

    if (!created) {
        std::printf("CreateProcessW failed: %lu\n", GetLastError());
        cleanup();
        return 1;
    }

    launch.hChildProcess = pi.hProcess;
    launch.hChildThread = pi.hThread;

    std::printf("GDB_ATTACH_INFERIOR_PID=%lu\n", (unsigned long)pi.dwProcessId);
    std::fflush(stdout);

    // ---- Observe inferior exit ----
    const DWORD waitRes = WaitForSingleObject(launch.hChildProcess, INFINITE);
    (void)waitRes;

    uint32_t exitCode = 0;
    (void)GetExitCodeProcess(launch.hChildProcess, reinterpret_cast<LPDWORD>(&exitCode));
    std::printf("INFERIOR_EXIT_CODE=%lu\n", (unsigned long)exitCode);
    std::fflush(stdout);

    cleanup();
    return 0;
}

