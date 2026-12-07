// gdb_suspended_start_parent:
// - ConPTY + PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE (same pattern as gdb_attach_parent)
// - CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT
// - Verifies suspension via GetExitCodeProcess + SuspendThread probe
// - Prints inferior PID and manual GDB steps (no GDB automation)
// - Monitors ConPTY for premature APPLICATION_MAIN_ENTERED
// - After attach+break checkpoint: one ResumeThread on primary thread, then manual GDB continue
// - Bounded timeouts; deterministic cleanup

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
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr DWORD kStillActive = STILL_ACTIVE;

constexpr uint32_t kTimeoutPrematurePollMs = 200;
constexpr uint32_t kTimeoutWaitAttachMs = 300000;
constexpr uint32_t kTimeoutWaitAtMainMs = 300000;
constexpr uint32_t kTimeoutInferiorExitMs = 60000;
constexpr uint32_t kTimeoutReaderJoinMs = 5000;

const char kMarkerEntered[] = "APPLICATION_MAIN_ENTERED";
const char kMarkerCompleted[] = "APPLICATION_MAIN_COMPLETED";

struct PipeHandles {
    HANDLE hPipeWrite = INVALID_HANDLE_VALUE;
    HANDLE hPipeRead = INVALID_HANDLE_VALUE;
    HANDLE hPipePTYIn = INVALID_HANDLE_VALUE;
    HANDLE hPipePTYOut = INVALID_HANDLE_VALUE;
};

struct LaunchHandles {
    HANDLE hChildProcess = INVALID_HANDLE_VALUE;
    HANDLE hChildThread = INVALID_HANDLE_VALUE;
    HPCON hPC = nullptr;
};

struct OutputState {
    std::mutex mu;
    std::string accumulated;
    bool sawEntered = false;
    bool sawCompleted = false;
};

std::wstring GetExeDir()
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

std::wstring ResolveInferiorExePath()
{
    return GetExeDir() + L"\\gdb_suspended_start_inferior.exe";
}

void AppendOutput(OutputState& state, const char* data, size_t len)
{
    std::lock_guard<std::mutex> lk(state.mu);
    state.accumulated.append(data, len);
    if (!state.sawEntered && state.accumulated.find(kMarkerEntered) != std::string::npos)
        state.sawEntered = true;
    if (!state.sawCompleted && state.accumulated.find(kMarkerCompleted) != std::string::npos)
        state.sawCompleted = true;
}

bool OutputHasEntered(OutputState& state)
{
    std::lock_guard<std::mutex> lk(state.mu);
    return state.sawEntered;
}

bool OutputHasCompleted(OutputState& state)
{
    std::lock_guard<std::mutex> lk(state.mu);
    return state.sawCompleted;
}

// After the inferior process handle signals exit, ConPTY may still deliver
// buffered bytes. Keep the reader running until the marker is seen or timeout.
void WaitForCompletedMarkerDrain(OutputState& state, uint32_t timeoutMs)
{
    const auto deadline = std::chrono::steady_clock::now()
                        + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (OutputHasCompleted(state))
            return;
        std::this_thread::sleep_for(std::chrono::milliseconds(kTimeoutPrematurePollMs));
    }
}

void ReaderThreadProc(HANDLE hPipeOut, std::atomic<bool>& stopFlag, OutputState& outState)
{
    char buf[512];
    DWORD bytesRead = 0;

    while (!stopFlag.load(std::memory_order_relaxed)) {
        BOOL ok = ReadFile(hPipeOut, buf, sizeof(buf), &bytesRead, NULL);
        if (!ok || bytesRead == 0)
            break;

        AppendOutput(outState, buf, bytesRead);
        (void)std::fwrite(buf, 1, bytesRead, stdout);
        std::fflush(stdout);
    }
}

bool WaitForLineWithPoll(const char* prompt,
                         uint32_t timeoutMs,
                         OutputState& outState,
                         bool failIfEntered)
{
    std::printf("%s\n", prompt);
    std::fflush(stdout);

    const auto deadline = std::chrono::steady_clock::now()
                        + std::chrono::milliseconds(timeoutMs);

    HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
    if (hStdin == INVALID_HANDLE_VALUE)
        return false;

    for (;;) {
        if (failIfEntered && OutputHasEntered(outState)) {
            std::printf("FAIL: %s appeared before this phase completed.\n", kMarkerEntered);
            return false;
        }

        if (std::chrono::steady_clock::now() >= deadline) {
            std::printf("TIMEOUT: phase exceeded %u ms.\n", timeoutMs);
            return false;
        }

        DWORD ready = 0;
        INPUT_RECORD rec{};
        if (PeekConsoleInputA(hStdin, &rec, 1, &ready) && ready > 0) {
            if (rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown) {
                const char ch = static_cast<char>(rec.Event.KeyEvent.uChar.AsciiChar);
                ReadConsoleInputA(hStdin, &rec, 1, &ready);
                if (ch == '\r' || ch == '\n')
                    return true;
            } else {
                ReadConsoleInputA(hStdin, &rec, 1, &ready);
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(kTimeoutPrematurePollMs));
    }
}

struct SuspensionVerifyResult {
    bool ok = false;
    DWORD createError = 0;
    DWORD exitCode = 0;
    DWORD waitProcess = WAIT_FAILED;
    DWORD suspendProbePrev = static_cast<DWORD>(-1);
    DWORD suspendProbeError = 0;
};

SuspensionVerifyResult VerifyInitiallySuspended(HANDLE hProcess, HANDLE hThread)
{
    SuspensionVerifyResult r;

    if (!hProcess || hProcess == INVALID_HANDLE_VALUE
        || !hThread || hThread == INVALID_HANDLE_VALUE) {
        return r;
    }

    DWORD ec = 0;
    if (!GetExitCodeProcess(hProcess, &ec)) {
        r.createError = GetLastError();
        return r;
    }
    r.exitCode = ec;
    if (ec != kStillActive) {
        return r;
    }

    r.waitProcess = WaitForSingleObject(hProcess, 0);
    if (r.waitProcess != WAIT_TIMEOUT) {
        return r;
    }

    const DWORD suspendPrev = SuspendThread(hThread);
    if (suspendPrev == static_cast<DWORD>(-1)) {
        r.suspendProbeError = GetLastError();
        return r;
    }
    r.suspendProbePrev = suspendPrev;

    if (suspendPrev == 0) {
        // Thread was not suspended — proof failed before GDB.
        return r;
    }

  // Undo the probe increment so GDB sees the original CREATE_SUSPENDED count.
    (void)ResumeThread(hThread);

    r.ok = true;
    return r;
}

void TerminateChildIfLive(HANDLE hProcess)
{
    if (!hProcess || hProcess == INVALID_HANDLE_VALUE)
        return;

    DWORD ec = 0;
    if (GetExitCodeProcess(hProcess, &ec) && ec == kStillActive)
        TerminateProcess(hProcess, 3);
}

bool WaitForInferiorExit(HANDLE hProcess, uint32_t timeoutMs, DWORD& outExitCode)
{
    const DWORD wait = WaitForSingleObject(hProcess, timeoutMs);
    if (wait != WAIT_OBJECT_0)
        return false;

    DWORD ec = 1;
    if (!GetExitCodeProcess(hProcess, &ec))
        return false;

    outExitCode = ec;
    return true;
}

bool IsProcessStillActive(HANDLE hProcess, DWORD& outExitCode)
{
    outExitCode = 0;
    if (!hProcess || hProcess == INVALID_HANDLE_VALUE)
        return false;
    if (!GetExitCodeProcess(hProcess, &outExitCode))
        return false;
    return outExitCode == kStillActive;
}

} // namespace

int main()
{
    PipeHandles pipes;
    LaunchHandles launch;
    STARTUPINFOEX startupInfo{};
    LPPROC_THREAD_ATTRIBUTE_LIST lpAttrList = nullptr;
    OutputState outState;

    std::atomic<bool> stopReader{false};
    std::thread readerThread;

    wchar_t inferiorPathW[MAX_PATH]{};
    const std::wstring inferiorExe = ResolveInferiorExePath();
    if (inferiorExe.size() >= MAX_PATH) {
        std::printf("FAIL: inferior path too long.\n");
        return 1;
    }
    wcsncpy(inferiorPathW, inferiorExe.c_str(), MAX_PATH - 1);

    auto cleanup = [&]() {
        stopReader.store(true, std::memory_order_relaxed);

        if (pipes.hPipeRead != INVALID_HANDLE_VALUE) {
            CancelIoEx(pipes.hPipeRead, NULL);
            CloseHandle(pipes.hPipeRead);
            pipes.hPipeRead = INVALID_HANDLE_VALUE;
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

    // ---- ConPTY create + pipes (gdb_attach pattern) ----
    COORD consoleSize{};
    consoleSize.X = 80;
    consoleSize.Y = 25;

    if (!CreatePipe(&pipes.hPipePTYIn, &pipes.hPipeWrite, NULL, 0)) {
        std::printf("CreatePipe failed (PTYIn/PipeWrite): %lu\n", GetLastError());
        return 1;
    }
    if (!CreatePipe(&pipes.hPipeRead, &pipes.hPipePTYOut, NULL, 0)) {
        std::printf("CreatePipe failed (PipeRead/PtyOut): %lu\n", GetLastError());
        cleanup();
        return 1;
    }

    HRESULT hr = CreatePseudoConsole(consoleSize, pipes.hPipePTYIn, pipes.hPipePTYOut, 0, &launch.hPC);
    if (FAILED(hr) || launch.hPC == nullptr) {
        std::printf("CreatePseudoConsole failed: hr=0x%08lx\n", static_cast<unsigned long>(hr));
        cleanup();
        return 1;
    }

    ZeroMemory(&startupInfo, sizeof(startupInfo));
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
        std::printf("UpdateProcThreadAttribute(PSEUDOCONSOLE) failed: %lu\n", GetLastError());
        cleanup();
        return 1;
    }

    std::vector<wchar_t> cmdBuf(inferiorExe.begin(), inferiorExe.end());
    cmdBuf.push_back(L'\0');

    PROCESS_INFORMATION pi{};
    ZeroMemory(&pi, sizeof(pi));

    const DWORD creationFlags = CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT;

    BOOL created = CreateProcessW(
        NULL,
        cmdBuf.data(),
        NULL, NULL,
        FALSE,
        creationFlags,
        NULL,
        NULL,
        reinterpret_cast<LPSTARTUPINFOW>(&startupInfo),
        &pi);

    if (!created) {
        std::printf("CreateProcessW failed: %lu\n", GetLastError());
        cleanup();
        return 1;
    }

    launch.hChildProcess = pi.hProcess;
    launch.hChildThread = pi.hThread;

    std::printf("CREATE_FLAGS=0x%lx\n", static_cast<unsigned long>(creationFlags));
    std::printf("GDB_SUSPENDED_START_INFERIOR_PID=%lu\n", static_cast<unsigned long>(pi.dwProcessId));
    std::printf("INFERIOR_EXE=%ls\n", inferiorPathW);
    std::printf("CHILD_PROCESS_HANDLE=valid\n");
    std::printf("CHILD_THREAD_HANDLE=valid\n");

    const SuspensionVerifyResult susp =
        VerifyInitiallySuspended(launch.hChildProcess, launch.hChildThread);

    std::printf("SUSPENSION_VERIFY_EXIT_CODE=%lu (259=STILL_ACTIVE)\n", susp.exitCode);
    std::printf("SUSPENSION_VERIFY_WAIT_PROCESS=%lu (258=WAIT_TIMEOUT)\n", susp.waitProcess);
    std::printf("SUSPENSION_VERIFY_SUSPEND_PREV=%lu (0=running, >=1=suspended)\n",
                susp.suspendProbePrev);
    std::printf("SUSPENSION_VERIFY=%s\n", susp.ok ? "PASS" : "FAIL");

    if (!susp.ok) {
        TerminateChildIfLive(launch.hChildProcess);
        cleanup();
        return 2;
    }

    readerThread = std::thread(ReaderThreadProc, pipes.hPipeRead, std::ref(stopReader), std::ref(outState));

    std::printf("\n--- Manual GDB (second terminal) ---\n");
    std::printf("Use the same GDB as Code::Blocks MinGW (example):\n");
    std::printf("  D:\\msys64\\mingw64\\bin\\gdb.exe -q \"%ls\"\n", inferiorPathW);
    std::printf("  (gdb) attach %lu\n", static_cast<unsigned long>(pi.dwProcessId));
    std::printf("  (gdb) break main\n");
    std::printf("  (do NOT continue yet — window 1 will ResumeThread, then you continue)\n");
    std::printf("---\n\n");

    int exitCode = 0;

    if (!WaitForLineWithPoll(
            ">>> Press Enter when GDB attach + 'break main' are done (do NOT 'continue' yet).",
            kTimeoutWaitAttachMs,
            outState,
            true)) {
        TerminateChildIfLive(launch.hChildProcess);
        cleanup();
        std::printf("RESULT=FAIL phase=wait_attach\n");
        return 3;
    }

    if (OutputHasEntered(outState)) {
        std::printf("FAIL: application output before attach checkpoint.\n");
        TerminateChildIfLive(launch.hChildProcess);
        cleanup();
        std::printf("RESULT=FAIL phase=premature_before_continue\n");
        return 4;
    }

    {
        DWORD procEc = 0;
        const bool alive = IsProcessStillActive(launch.hChildProcess, procEc);
        std::printf("PRE_RESUME_PROCESS_ALIVE=%s exit_code=%lu\n",
                    alive ? "yes" : "no",
                    static_cast<unsigned long>(procEc));
    }

    const DWORD resumePrev = ResumeThread(launch.hChildThread);
    if (resumePrev == static_cast<DWORD>(-1)) {
        const DWORD err = GetLastError();
        std::printf("RESUME_THREAD=FAIL\n");
        std::printf("RESUME_THREAD_PREV_COUNT=invalid\n");
        std::printf("RESUME_THREAD_ERROR=%lu\n", err);
        TerminateChildIfLive(launch.hChildProcess);
        cleanup();
        std::printf("RESULT=FAIL phase=resume_thread\n");
        return 5;
    }

    std::printf("RESUME_THREAD=OK\n");
    std::printf("RESUME_THREAD_PREV_COUNT=%lu\n", resumePrev);
    std::printf("RESUME_THREAD_EXPECTED_PREV=1\n");
    if (resumePrev == 1) {
        std::printf("SUSPENSION_RELEASE=ORIGINAL_CREATE_SUSPENDED_LIKELY_RELEASED\n");
    } else {
        std::printf("SUSPENSION_RELEASE=UNVERIFIED (prev count %lu, not 1; no further ResumeThread)\n",
                    resumePrev);
    }

    {
        DWORD procEc = 0;
        const bool alive = IsProcessStillActive(launch.hChildProcess, procEc);
        std::printf("POST_RESUME_PROCESS_ALIVE=%s exit_code=%lu\n",
                    alive ? "yes" : "no",
                    static_cast<unsigned long>(procEc));
        if (!alive) {
            TerminateChildIfLive(launch.hChildProcess);
            cleanup();
            std::printf("RESULT=FAIL phase=process_died_after_resume\n");
            return 6;
        }
    }

    std::printf(">>> In GDB run 'continue'. Press Enter ONLY after GDB shows "
                "\"Breakpoint 1, main\" (do not press Enter if continue did not stop at main).\n");

    if (!WaitForLineWithPoll(
            "(Waiting for Enter after GDB breakpoint-at-main report...)",
            kTimeoutWaitAtMainMs,
            outState,
            true)) {
        TerminateChildIfLive(launch.hChildProcess);
        cleanup();
        std::printf("RESULT=FAIL phase=wait_at_main\n");
        return 7;
    }

    if (OutputHasEntered(outState)) {
        std::printf("FAIL: APPLICATION_MAIN_ENTERED before user breakpoint checkpoint.\n");
        TerminateChildIfLive(launch.hChildProcess);
        cleanup();
        std::printf("RESULT=FAIL phase=premature_at_main\n");
        return 8;
    }

    std::printf("CHECKPOINT_AT_MAIN=USER_REPORTED\n");
    std::printf("CHECKPOINT_AT_MAIN_GDB_HIT=UNVERIFIED (requires GDB transcript: Breakpoint 1, main ...)\n");
    std::printf("CONPTY_BEFORE_MAIN_MARKER=ok (no %s yet)\n", kMarkerEntered);

    std::printf(">>> In GDB: run 'continue' again to finish. Waiting up to %u ms for inferior exit...\n",
                kTimeoutInferiorExitMs);

    DWORD inferiorExit = 0;
    if (!WaitForInferiorExit(launch.hChildProcess, kTimeoutInferiorExitMs, inferiorExit)) {
        std::printf("TIMEOUT: inferior did not exit within %u ms.\n", kTimeoutInferiorExitMs);
        TerminateChildIfLive(launch.hChildProcess);
        cleanup();
        std::printf("RESULT=FAIL phase=wait_exit\n");
        if (resumePrev == 1)
            std::printf("NOTE=SUSPENSION_RELEASE_PASS_GDB_STARTUP_BREAKPOINT_UNKNOWN\n");
        return 9;
    }

    std::printf("INFERIOR_PROCESS_EXIT_OBSERVED=1 exit_code=%lu\n",
                static_cast<unsigned long>(inferiorExit));
    std::printf("POST_EXIT_OUTPUT_DRAIN_MS=%u\n", kTimeoutReaderJoinMs);
    WaitForCompletedMarkerDrain(outState, kTimeoutReaderJoinMs);
    std::printf("POST_EXIT_CONPTY_SAW_COMPLETED=%s\n",
                OutputHasCompleted(outState) ? "yes" : "no");

    stopReader.store(true, std::memory_order_relaxed);
    if (pipes.hPipeRead != INVALID_HANDLE_VALUE) {
        CancelIoEx(pipes.hPipeRead, NULL);
    }
    if (readerThread.joinable())
        readerThread.join();

    std::printf("INFERIOR_EXIT_CODE=%lu\n", static_cast<unsigned long>(inferiorExit));

    const bool completed = outState.sawCompleted;
    const bool entered = outState.sawEntered;

    std::printf("CONPTY_SAW_ENTERED=%s\n", entered ? "yes" : "no");
    std::printf("CONPTY_SAW_COMPLETED=%s\n", completed ? "yes" : "no");

    if (inferiorExit == 7 && entered && completed) {
        std::printf("RESULT=PASS_PENDING_USER_CONFIRMATION\n");
        std::printf("(ConPTY exit 7 + both markers; GDB breakpoint-at-main still requires transcript.)\n");
        exitCode = 0;
    } else if (inferiorExit == 7 && entered && !completed) {
        std::printf("RESULT=PARTIAL_CONPTY_OUTPUT\n");
        std::printf("NOTE=GDB_STARTUP_LIKELY_PASS_MISSING_COMPLETED_MARKER\n");
        exitCode = 11;
    } else {
        std::printf("RESULT=PARTIAL_OR_FAIL\n");
        if (resumePrev == 1)
            std::printf("NOTE=SUSPENSION_RELEASE_LIKELY_PASS_INFERIOR_OR_GDB_FAIL\n");
        exitCode = 10;
    }

    cleanup();
    return exitCode;
}