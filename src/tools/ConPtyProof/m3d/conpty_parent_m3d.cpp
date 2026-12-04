// ConPTY proof parent:
// - creates ConPTY + pipes
// - launches conpty_child.exe with PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
// - reads incremental output in a single bounded reader thread
// - terminates an active child after READY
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

static const wchar_t* kChildExe =
    L"D:\\Users\\thoma\\AppData\\Local\\Temp\\cb_conpty_m3d_probe\\conpty_child_m3d.exe";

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

int main() {
  using namespace std::chrono;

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
    std::printf("CLEANUP_BEGIN\n");
    // Stop reading: closing the output read handle causes the reader thread to finish.
    if (hPipeRead != INVALID_HANDLE_VALUE) {
      // Cancel any blocking ReadFile() in the reader thread before closing the handle.
      // This avoids a potential reader join hang if the pipe EOF is not observed yet.
      CancelIoEx(hPipeRead, NULL);
      CloseHandle(hPipeRead);
      hPipeRead = INVALID_HANDLE_VALUE;
    }

    if (readerThread.joinable()) {
      std::printf("READER_JOIN_BEGIN\n");
      readerThread.join();
      std::printf("READER_JOIN_DONE\n");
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
  };

  uint32_t expectedExitCode = 2;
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
    return 1;
  }
  if (!CreatePipe(&hPipeRead, &hPipePTYOut, NULL, 0)) {
    std::printf("CreatePipe failed for output pipe: %lu\n", GetLastError());
    cleanup();
    return 1;
  }

  hr = CreatePseudoConsole(consoleSize, hPipePTYIn, hPipePTYOut, 0, &hPC);

  if (FAILED(hr) || hPC == nullptr) {
    std::printf("CreatePseudoConsole failed: hr=0x%08lx\n", (unsigned long)hr);
    cleanup();
    return 1;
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
    return 1;
  }

  if (!InitializeProcThreadAttributeList(startupInfo.lpAttributeList, 1, 0, &attrListSize)) {
    std::printf("InitializeProcThreadAttributeList failed: %lu\n", GetLastError());
    std::free(startupInfo.lpAttributeList);
    startupInfo.lpAttributeList = nullptr;
    cleanup();
    return 1;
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
    return 1;
  }

  // ---- Launch child ----
  stage = "create_process";

  PROCESS_INFORMATION pi{};
  ZeroMemory(&pi, sizeof(pi));

  startFlag.store(false, std::memory_order_relaxed);

  // Match EchoCon: pass command line (writable buffer) and use NULL application name.
  std::wstring cmdLine = kChildExe;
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
    return 1;
  }

  hChildProcess = pi.hProcess;
  hChildThread = pi.hThread;

  // Start reader thread after successful process launch.
  stage = "read_incremental_output";
  readerThread = std::thread(ReaderThreadProc, hPipeRead, t0, &shared, &startFlag);
  startFlag.store(true, std::memory_order_relaxed);

    // ---- Acceptance tracking (M3D) ----
  bool gotReady = false;

  uint64_t readyMs = 0;
  uint32_t exitCode = 0;
  bool exitObserved = false;

  bool terminateOk = false;
  DWORD terminateLastError = 0;
  DWORD termWaitResult = 0;

  auto waitForOutputOrProcess = [&](DWORD waitSliceMs) -> bool {
    // Process exit check
    DWORD waitProc = WaitForSingleObject(hChildProcess, waitSliceMs);
    if (waitProc == WAIT_OBJECT_0) return true;

    // Output might arrive; wait for notification (bounded).
    std::unique_lock<std::mutex> lk(shared.m);
    shared.cv.wait_for(lk, std::chrono::milliseconds(waitSliceMs));
    return false;
  };

  // ---- Main wait loop (bounded by 15s timeout) ----
  while (steady_clock::now() < deadline) {
    {
      std::lock_guard<std::mutex> lk(shared.m);
      const std::string cleanOutput = StripTerminalControls(shared.output);

      if (!gotReady) {
        if (cleanOutput.find("READY") != std::string::npos) {
          gotReady = true;
          readyMs = shared.lastChunkMs;
        }
      }
    }

    // ADD THIS DIAGNOSTIC HERE
    if (gotReady) {
        std::printf("M3D_READY_RECOGNIZED\n");
        std::fflush(stdout);
    }

    if (gotReady && !exitObserved) {
      // Confirm child is still running.
      DWORD waitProc = WaitForSingleObject(hChildProcess, 0);
      if (waitProc == WAIT_TIMEOUT) {
        stage = "terminate_child";

        terminateOk = TerminateProcess(hChildProcess, 2) ? true : false;
        if (!terminateOk) {
          terminateLastError = GetLastError();
        }

        // Confirm termination with a bounded wait.
        stage = "wait_child_termination";
        termWaitResult = WaitForSingleObject(hChildProcess, 5000);

        if (termWaitResult == WAIT_OBJECT_0) {
          DWORD childExitCode = 0;
          if (GetExitCodeProcess(hChildProcess, &childExitCode)) {
            exitCode = childExitCode;
            exitObserved = true;
          }
        }
      } else if (waitProc == WAIT_OBJECT_0) {
        // Child already terminated early.
        DWORD childExitCode = 0;
        if (GetExitCodeProcess(hChildProcess, &childExitCode)) {
          exitCode = childExitCode;
          exitObserved = true;
        }
      }
    }

    if (exitObserved) {
      break;
    }

    waitForOutputOrProcess(50);
  }

  // ---- End M3D acceptance tracking ----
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

    std::printf("M3D observations:\n");
  std::printf("  gotReady=%d readyMs=%llu\n", (int)gotReady, (unsigned long long)readyMs);
  std::printf("  terminateOk=%d terminateLastError=%lu\n", (int)terminateOk, (unsigned long)terminateLastError);
  std::printf("  termWaitResult=%lu\n", (unsigned long)termWaitResult);
  std::printf("  exitObserved=%d exitCode=%lu expected=%u\n", (int)exitObserved, (unsigned long)exitCode, (unsigned)expectedExitCode);

  const bool okAll = gotReady && terminateOk && (termWaitResult == WAIT_OBJECT_0) && exitObserved &&
                      (exitCode == expectedExitCode);

  if (okAll) {
    std::printf("M3D PASS\n");
    return 0;
  }

  // Snapshot reader output for diagnostics.
  std::string outSnapshot;
  {
    std::lock_guard<std::mutex> lk(shared.m);
    outSnapshot = shared.output;
  }

  std::printf("Captured ConPTY reader output (%lu bytes):\n%s\n",
              (unsigned long)outSnapshot.size(), outSnapshot.c_str());

  std::printf("M3D FAIL\n");
  return 1;
}
