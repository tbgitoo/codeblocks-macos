// ConPTY proof parent:
// - creates ConPTY + pipes
// - launches conpty_child.exe with PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
// - reads incremental output in a single bounded reader thread
// - sends "M2_INPUT_TEST\n" after prompt
// - observes child exit code (expected: 7)
// - bounded total execution timeout: 15s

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
#include <vector>
#include <thread>

static std::wstring GetExeDir() {
  wchar_t buf[MAX_PATH]{0};
  DWORD len = GetModuleFileNameW(NULL, buf, static_cast<DWORD>(std::size(buf)));
  if (len == 0 || len >= MAX_PATH) {
    return L".";
  }

  std::wstring p(buf, len);
  const size_t pos = p.find_last_of(L"\\/");
  if (pos == std::wstring::npos) {
    return L".";
  }
  return p.substr(0, pos);
}

static std::wstring ResolveChildExePath() {
  // Resolve the child executable relative to the parent executable directory.
  return GetExeDir() + L"\\conpty_child.exe";
}

static uint64_t NowMs(std::chrono::steady_clock::time_point t0) {
  return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now() - t0)
      .count();
}

static std::string StripTerminalControls(const std::string& input)
{
    std::string result;

    enum State {
        Normal,
        Escape,
        CSI,
        OSC,
        OSCEscape
    };

    State state = Normal;

    for (unsigned char c : input) {
        switch (state) {
        case Normal:
            if (c == 0x1B)
                state = Escape;
            else
                result += static_cast<char>(c);
            break;

        case Escape:
            if (c == '[')
                state = CSI;
            else if (c == ']')
                state = OSC;
            else
                state = Normal;
            break;

        case CSI:
            if (c >= 0x40 && c <= 0x7E)
                state = Normal;
            break;

        case OSC:
            if (c == 0x07)
                state = Normal;
            else if (c == 0x1B)
                state = OSCEscape;
            break;

        case OSCEscape:
            if (c == '\\')
                state = Normal;
            else
                state = OSC;
            break;
        }
    }

    return result;
}

struct SharedOutput {
  std::mutex m;
  std::condition_variable cv;
  std::string output;
  uint64_t lastChunkMs{0};
  bool readerDone{false};
};

static void ReaderThreadProc(HANDLE hPipeOut,
                              std::chrono::steady_clock::time_point t0,
                              SharedOutput* shared,
                              std::atomic<bool>* startFlag) {
  char buf[512];
  DWORD bytesRead = 0;

  for (;;) {
    BOOL ok = ReadFile(hPipeOut, buf, sizeof(buf), &bytesRead, NULL);
    if (!ok || bytesRead == 0) {
      break;
    }

    uint64_t ms = 0;
    if (startFlag->load(std::memory_order_relaxed)) {
      ms = NowMs(t0);
    }

    {
      std::lock_guard<std::mutex> lk(shared->m);
      shared->output.append(buf, buf + bytesRead);
      shared->lastChunkMs = ms;
    }
    shared->cv.notify_one();
  }

  {
    std::lock_guard<std::mutex> lk(shared->m);
    shared->readerDone = true;
  }
  shared->cv.notify_one();
}

static bool RunOneSession(int iteration,
                           uint32_t& outChildExitCode,
                           bool& outReaderJoined) {
  using namespace std::chrono;

  outChildExitCode = 0;
  outReaderJoined = false;

  auto t0 = steady_clock::now();

  // Stage tracking for bounded timeout reporting.
  const char* stage = "init";

  // Ownership map (parent-only):
  // - HPCON: owned by parent; released via ClosePseudoConsole.
  // - ConPTY input pipe write end (hPipeWrite): owned by parent; written by parent.
  // - ConPTY output pipe read end (hPipeRead): owned by parent; read by reader thread.
  // - STARTUPINFOEX attribute list: owned by parent; freed via DeleteProcThreadAttributeList/free.
  // - child process handle: owned by parent; closed after Wait/GetExitCode/cleanup.
  // - reader thread: owned by parent; joined before exit.

  HRESULT hr = E_UNEXPECTED;
  HPCON hPC = nullptr;                  // owned by parent
  HANDLE hPipeWrite = INVALID_HANDLE_VALUE; // parent->child stdin
  HANDLE hPipeRead = INVALID_HANDLE_VALUE;  // child->parent stdout

  // Pipes: match EchoCon ownership pattern (create PTY-end pipes, then connect PTY-end to ConPTY)
  HANDLE hPipePTYIn = INVALID_HANDLE_VALUE;   // ConPTY input (read end)
  HANDLE hPipePTYOut = INVALID_HANDLE_VALUE;  // ConPTY output (write end)

  HANDLE hChildProcess = INVALID_HANDLE_VALUE;
  HANDLE hChildThread = INVALID_HANDLE_VALUE;

  // Shared output state for the reader thread.
  SharedOutput shared;
  std::atomic<bool> startFlag{false};
  std::thread readerThread;

  const DWORD kTimeoutMs = 15 * 1000;
  const auto deadline = steady_clock::now() + milliseconds(kTimeoutMs);

  auto cleanup = [&]() {
    std::printf("M3E_CLEANUP_BEGIN iter=%d\n", iteration);
    std::fflush(stdout);

    // Stop reading: closing the output read handle causes the reader thread to finish.
    if (hPipeRead != INVALID_HANDLE_VALUE) {
      // Cancel any blocking ReadFile() in the reader thread before closing the handle.
      // This avoids a potential reader join hang if the pipe EOF is not observed yet.
      CancelIoEx(hPipeRead, NULL);
      CloseHandle(hPipeRead);
      hPipeRead = INVALID_HANDLE_VALUE;
    }

    if (readerThread.joinable()) {
      std::printf("M3E_READER_JOIN_BEGIN iter=%d\n", iteration);
      std::fflush(stdout);
      readerThread.join();
      outReaderJoined = true;
      std::printf("M3E_READER_JOIN_DONE iter=%d\n", iteration);
      std::fflush(stdout);
    }

    // Close ConPTY before closing pipes we own on the parent side.
    if (hPC != nullptr) {
      ClosePseudoConsole(hPC);
      hPC = nullptr;
    }

    // Close PTY-end handles (if still open).
    if (hPipePTYIn != INVALID_HANDLE_VALUE) {
      CloseHandle(hPipePTYIn);
      hPipePTYIn = INVALID_HANDLE_VALUE;
    }
    if (hPipePTYOut != INVALID_HANDLE_VALUE) {
      CloseHandle(hPipePTYOut);
      hPipePTYOut = INVALID_HANDLE_VALUE;
    }

    if (hPipeWrite != INVALID_HANDLE_VALUE) {
      CloseHandle(hPipeWrite);
      hPipeWrite = INVALID_HANDLE_VALUE;
    }

    if (hChildThread != INVALID_HANDLE_VALUE) {
      CloseHandle(hChildThread);
      hChildThread = INVALID_HANDLE_VALUE;
    }
    if (hChildProcess != INVALID_HANDLE_VALUE) {
      CloseHandle(hChildProcess);
      hChildProcess = INVALID_HANDLE_VALUE;
    }

    std::printf("M3E_CLEANUP_COMPLETE iter=%d\n", iteration);
    std::fflush(stdout);
  };

  uint32_t expectedExitCode = 7;
  uint32_t actualExitCode = 0;

  // ---- Create pipes + ConPTY ----
  stage = "create_conpty";

  COORD consoleSize{};
  consoleSize.X = 80;
  consoleSize.Y = 25;

  // Parent write end / read end
  // ConPTY input expects the PTY-end read handle.
  // ConPTY output expects the PTY-end write handle.
  if (!CreatePipe(&hPipePTYIn, &hPipeWrite, NULL, 0)) {
    std::printf("CreatePipe failed for input pipe: %lu\n", GetLastError());
    cleanup();
    return false;
  }
  if (!CreatePipe(&hPipeRead, &hPipePTYOut, NULL, 0)) {
    std::printf("CreatePipe failed for output pipe: %lu\n", GetLastError());
    cleanup();
    return false;
  }

  hr = CreatePseudoConsole(consoleSize, hPipePTYIn, hPipePTYOut, 0, &hPC);

  if (FAILED(hr) || hPC == nullptr) {
    std::printf("CreatePseudoConsole failed: hr=0x%08lx\n", (unsigned long)hr);
    cleanup();
    return false;
  }

  // ---- STARTUPINFOEX + pseudoconsole attribute ----
  stage = "setup_startupinfoex";

  STARTUPINFOEX startupInfo{};
  ZeroMemory(&startupInfo, sizeof(startupInfo));
  startupInfo.StartupInfo.cb = sizeof(STARTUPINFOEX);

  SIZE_T attrListSize = 0;
  InitializeProcThreadAttributeList(NULL, 1, 0, &attrListSize);

  startupInfo.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)std::malloc(attrListSize);
  if (!startupInfo.lpAttributeList) {
    std::printf("malloc(lpAttributeList) failed\n");
    cleanup();
    return false;
  }

  if (!InitializeProcThreadAttributeList(startupInfo.lpAttributeList, 1, 0, &attrListSize)) {
    std::printf("InitializeProcThreadAttributeList failed: %lu\n", GetLastError());
    std::free(startupInfo.lpAttributeList);
    startupInfo.lpAttributeList = nullptr;
    cleanup();
    return false;
  }

  if (!UpdateProcThreadAttribute(startupInfo.lpAttributeList, 0,
                                  PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
                                  hPC, sizeof(HPCON), NULL, NULL)) {
    std::printf("UpdateProcThreadAttribute(PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE) failed: %lu\n",
                GetLastError());
    DeleteProcThreadAttributeList(startupInfo.lpAttributeList);
    std::free(startupInfo.lpAttributeList);
    startupInfo.lpAttributeList = nullptr;
    cleanup();
    return false;
  }

  // ---- Launch child ----
  stage = "create_process";

  PROCESS_INFORMATION pi{};
  ZeroMemory(&pi, sizeof(pi));

  startFlag.store(false, std::memory_order_relaxed);

  // Match EchoCon: pass command line (writable buffer) and use NULL application name.
  std::wstring cmdLine = ResolveChildExePath();
  std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
  cmdBuf.push_back(L'\0');

  BOOL created = CreateProcessW(
      NULL,                 // application name
      cmdBuf.data(),        // command line (writable)
      NULL, NULL,           // process/thread security
      FALSE,                // inherit handles
      EXTENDED_STARTUPINFO_PRESENT,
      NULL,                 // environment
      NULL,                 // current directory
      (LPSTARTUPINFOW)&startupInfo, // ensure CreateProcess treats it as STARTUPINFOEXW
      &pi);

  if (!created) {
    std::printf("CreateProcessW failed: %lu\n", GetLastError());
    DeleteProcThreadAttributeList(startupInfo.lpAttributeList);
    std::free(startupInfo.lpAttributeList);
    startupInfo.lpAttributeList = nullptr;
    cleanup();
    return false;
  }

  hChildProcess = pi.hProcess;
  hChildThread = pi.hThread;

  // Start reader thread after successful process launch.
  stage = "read_incremental_output";
  readerThread = std::thread(ReaderThreadProc, hPipeRead, t0, &shared, &startFlag);
  startFlag.store(true, std::memory_order_relaxed);

  // ---- Acceptance tracking ----
  bool gotMsg1 = false, gotMsg2 = false, gotMsg3 = false;
  bool gotPrompt = false;
  bool gotEcho = false;

  uint64_t msg1Ms = 0, msg2Ms = 0, msg3Ms = 0;
  uint32_t exitCode = 0;
  bool exitObserved = false;

  auto contains = [&](const std::string& s) -> bool {
    return shared.output.find(s) != std::string::npos;
  };

  auto waitForOutputOrProcess = [&](DWORD waitSliceMs) -> bool {
    // Process exit check
    DWORD waitProc = WaitForSingleObject(hChildProcess, waitSliceMs);
    if (waitProc == WAIT_OBJECT_0) return true;

    // Output might arrive; wait for notification (bounded).
    std::unique_lock<std::mutex> lk(shared.m);
    shared.cv.wait_for(lk, std::chrono::milliseconds(waitSliceMs));
    return false;
  };

   bool inputSent=false;

  // ---- Main wait loop (bounded by 15s timeout) ----
  // ---- Main wait loop (bounded by 15s timeout) ----
while (steady_clock::now() < deadline) {

    // Observe incoming output.
    {
        std::lock_guard<std::mutex> lk(shared.m);

        const std::string cleanOutput =
            StripTerminalControls(shared.output);

        // Detect the three messages.
        if (!gotMsg1 &&
            cleanOutput.find("MESSAGE 1") != std::string::npos) {
            gotMsg1 = true;
            msg1Ms = shared.lastChunkMs;
        }

        if (!gotMsg2 &&
            cleanOutput.find("MESSAGE 2") != std::string::npos) {
            gotMsg2 = true;
            msg2Ms = shared.lastChunkMs;
        }

        if (!gotMsg3 &&
            cleanOutput.find("MESSAGE 3") != std::string::npos) {
            gotMsg3 = true;
            msg3Ms = shared.lastChunkMs;
        }

        // Detect the prompt without requiring a newline.
        if (!gotPrompt) {
            const auto pos = cleanOutput.rfind("PROMPT> ");

            if (pos != std::string::npos) {
                bool newlineAfter = false;

                for (size_t i = pos + std::strlen("PROMPT> ");
                     i < cleanOutput.size(); ++i) {

                    if (cleanOutput[i] == '\n') {
                        newlineAfter = true;
                        break;
                    }
                }

                if (!newlineAfter) {
                    gotPrompt = true;
                }
            }
        }

        // Detect the child's response.
        if (!gotEcho &&
            cleanOutput.find("ECHO: M2_INPUT_TEST") !=
                std::string::npos) {
            gotEcho = true;
        }
    }

    // Send input exactly once when the prompt appears.
    if (gotPrompt && !inputSent) {

        inputSent = true;
        stage = "send_input";

        const char* kInput = "M2_INPUT_TEST\r";
        const DWORD expected =
            static_cast<DWORD>(std::strlen(kInput));

        DWORD written = 0;

        BOOL ok = WriteFile(
            hPipeWrite,
            kInput,
            expected,
            &written,
            NULL
        );

        std::printf(
            "INPUT WRITE: ok=%d written=%lu expected=%lu error=%lu\n",
            (int)ok,
            (unsigned long)written,
            (unsigned long)expected,
            ok ? 0UL : GetLastError()
        );

        // Leave hPipeWrite open until cleanup.
    }

    // Observe child termination.
    if (!exitObserved) {
        DWORD waitProc = WaitForSingleObject(hChildProcess, 0);

        if (waitProc == WAIT_OBJECT_0) {
            DWORD childExitCode = 0;

            if (GetExitCodeProcess(hChildProcess, &childExitCode)) {
                exitCode = childExitCode;
                std::printf("M3E_CHILD_EXIT_OBSERVED iter=%d exitCode=%lu\n",
                            iteration,
                            (unsigned long)exitCode);
                std::fflush(stdout);
                exitObserved = true;
            }
        }
    }



    // Completion condition:
    // Child exit is required, but we must still allow the reader to
    // accumulate incremental output needed for validation.
  if (exitObserved) {
    bool readerDoneLocal = false;

    {
        std::lock_guard<std::mutex> lk(shared.m);
        readerDoneLocal = shared.readerDone;
    }

    if (gotMsg1 && gotMsg2 && gotMsg3 && gotEcho) {
        break;
    }
}

    // Otherwise wait a bounded slice.
    waitForOutputOrProcess(50);
  }

  // ---- Expected exit code + cleanup ----
  stage = "finalize";

  if (!exitObserved) {
    std::printf("Timeout or child not observed to exit. Stage=%s\n", stage);
    // Best-effort bounded termination.
    TerminateProcess(hChildProcess, 2);
  }

  if (exitObserved) {
    std::printf("Child exit code: %lu (expected %u)\n", (unsigned long)exitCode, expectedExitCode);
  }

  // Attribute list cleanup
  if (startupInfo.lpAttributeList) {
    DeleteProcThreadAttributeList(startupInfo.lpAttributeList);
    std::free(startupInfo.lpAttributeList);
    startupInfo.lpAttributeList = nullptr;
  }

  cleanup();

  // Validate acceptance.
  bool msgTimingOk = false;
  if (gotMsg1 && gotMsg2 && gotMsg3) {
    // Approximate 1s spacing check; allow some jitter.
    const int64_t d12 = (int64_t)msg2Ms - (int64_t)msg1Ms;
    const int64_t d23 = (int64_t)msg3Ms - (int64_t)msg2Ms;
    msgTimingOk = (d12 >= 600 && d12 <= 1600 && d23 >= 600 && d23 <= 1600);
  }

  bool okAll = gotMsg1 && gotMsg2 && gotMsg3 && msgTimingOk && gotEcho &&
               exitObserved && (exitCode == expectedExitCode);

  if (okAll) {
    std::printf("M2 PASS\n");
    outChildExitCode = exitCode;
    return true;
  }

  std::string outSnapshot;
  {
    std::lock_guard<std::mutex> lk(shared.m);
    outSnapshot = shared.output;
  }
  std::printf("Captured ConPTY reader output (%lu bytes):\n%s\n",
              (unsigned long)outSnapshot.size(),
              outSnapshot.c_str());

std::printf(
    "FINAL BUFFER CHECK: msg1=%d msg2=%d msg3=%d echo=%d\n",
    (int)(outSnapshot.find("MESSAGE 1") != std::string::npos),
    (int)(outSnapshot.find("MESSAGE 2") != std::string::npos),
    (int)(outSnapshot.find("MESSAGE 3") != std::string::npos),
    (int)(outSnapshot.find("ECHO: M2_INPUT_TEST") != std::string::npos)
);

std::printf("FIRST 100 BYTES (HEX):\n");

for (size_t i = 0; i < outSnapshot.size() && i < 400; ++i) {
    std::printf("%02X ",
                (unsigned char)outSnapshot[i]);
}

std::printf("\n");

  std::printf("M2 FAIL. gotMsg=[%d,%d,%d] gotEcho=%d msgTimingOk=%d exitObserved=%d exitCode=%lu\n",
              (int)gotMsg1, (int)gotMsg2, (int)gotMsg3, (int)gotEcho, (int)msgTimingOk,
              (int)exitObserved, (unsigned long)exitCode);

  outChildExitCode = exitCode;
  return false;
}

int main() {
  DWORD handleCountInitial = 0;
  GetProcessHandleCount(GetCurrentProcess(), &handleCountInitial);
  std::printf("M3E_HANDLECOUNT_INITIAL=%lu\n", (unsigned long)handleCountInitial);
  std::fflush(stdout);

  bool allOk = true;

  for (int iter = 1; iter <= 5; ++iter) {
    uint32_t childExitCode = 0;
    bool readerJoined = false;

    const auto iterStart = std::chrono::steady_clock::now();
    const bool ok = RunOneSession(iter, childExitCode, readerJoined);
    const auto iterEnd = std::chrono::steady_clock::now();
    const uint64_t elapsedMs =
        (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(iterEnd - iterStart).count();

    DWORD handleCountAfter = 0;
    GetProcessHandleCount(GetCurrentProcess(), &handleCountAfter);

    std::printf(
        "M3E_SESSION %d: result=%s childExit=%lu readerJoined=%d handlesAfter=%lu elapsedMs=%llu\n",
        iter,
        ok ? "PASS" : "FAIL",
        (unsigned long)childExitCode,
        (int)readerJoined,
        (unsigned long)handleCountAfter,
        (unsigned long long)elapsedMs);
    std::fflush(stdout);

    if (!ok) {
      std::printf("M3E FAIL: session %d failed\n", iter);
      std::fflush(stdout);
      return 1;
    }

    allOk = allOk && ok;
  }

  DWORD handleCountFinal = 0;
  GetProcessHandleCount(GetCurrentProcess(), &handleCountFinal);
  std::printf("M3E_HANDLECOUNT_FINAL=%lu\n", (unsigned long)handleCountFinal);
  std::fflush(stdout);

  if (allOk) {
    std::printf("M3E PASS: 5/5 sessions\n");
    std::fflush(stdout);
    return 0;
  }

  std::printf("M3E FAIL\n");
  std::fflush(stdout);
  return 1;
}

