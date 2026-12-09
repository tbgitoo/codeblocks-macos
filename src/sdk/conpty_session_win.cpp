/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/lgpl-3.0.html
 */

#if defined(__WXMSW__)

// Ensure ConPTY APIs are declared.
#ifndef _WIN32_WINNT
    #define _WIN32_WINNT 0x0A00
#endif
#ifndef NTDDI_VERSION
    #define NTDDI_VERSION 0x0A000006
#endif

#include "sdk_precomp.h"

#include "terminal_session.h"

#include <windows.h>
#include <wincon.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#ifndef CB_PRECOMP
    #include "manager.h"
    #include "logmanager.h"
#endif

namespace
{

static double ConPtyDiagMonotonicMs()
{
    using Clock = std::chrono::steady_clock;
    static const Clock::time_point t0 = Clock::now();
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

static void ConPtyDiagLog(const char* line)
{
    if (!line || !line[0])
        return;
    if (Manager::Get() && Manager::Get()->GetLogManager())
        Manager::Get()->GetLogManager()->DebugLog(wxString(line));
}

static std::vector<wchar_t> MakeWritableCommandLine(const wxString& commandLine)
{
    // CreateProcessW requires a writable buffer for the command line parameter.
    std::wstring w = commandLine.ToStdWstring();
    std::vector<wchar_t> buf(w.begin(), w.end());
    buf.push_back(L'\0');
    return buf;
}

static uint32_t MaxWaitMsForCloseTermination()
{
    // Best-effort bounded termination attempt. This is not a guarantee of
    // universal boundedness under all scheduler/load conditions.
    return 5000;
}

class ConPtyTerminalSessionWin final : public TerminalSession
{
public:
    ConPtyTerminalSessionWin() = default;
    ~ConPtyTerminalSessionWin() override { Close(); }

    bool CreateAndLaunch(const wxString& commandLine,
                           const wxString& workingDirectory,
                           TerminalSessionOutputCallback outputCallback,
                           void* callbackContext) override
    {
        return LaunchCore(commandLine, workingDirectory, outputCallback, callbackContext, 0);
    }

    bool CreateAndLaunchSuspended(const wxString& commandLine,
                                  const wxString& workingDirectory,
                                  TerminalSessionOutputCallback outputCallback,
                                  void* callbackContext) override
    {
        return LaunchCore(commandLine, workingDirectory, outputCallback, callbackContext,
                          CREATE_SUSPENDED);
    }

    bool ReleaseSuspendedStartup(uint32_t* outPrevSuspendCount) override
    {
        std::lock_guard<std::mutex> lk(m_mu);
        if (m_closed || !m_launched || !m_suspendedLaunch || m_startupReleased)
            return false;
        if (m_childThread == INVALID_HANDLE_VALUE)
            return false;

        const DWORD prev = ResumeThread(m_childThread);
        if (prev == static_cast<DWORD>(-1))
            return false;

        m_startupReleased = true;
        if (outPrevSuspendCount)
            *outPrevSuspendCount = prev;
        return true;
    }

    bool GetChildProcessId(uint32_t& outPid) const override
    {
        std::lock_guard<std::mutex> lk(m_mu);
        if (m_closed || !m_launched || m_childPid == 0)
            return false;
        outPid = m_childPid;
        return true;
    }

private:
    bool LaunchCore(const wxString& commandLine,
                    const wxString& workingDirectory,
                    TerminalSessionOutputCallback outputCallback,
                    void* callbackContext,
                    DWORD extraCreateFlags)
    {
        std::lock_guard<std::mutex> lk(m_mu);
        if (m_closed || m_launched)
            return false;

        m_outputCallback = outputCallback;
        m_callbackContext = callbackContext;

        m_exitObserved = false;
        m_exitCode = 0;
        m_closed = false;
        m_launched = false;
        m_suspendedLaunch = (extraCreateFlags & CREATE_SUSPENDED) != 0;
        m_startupReleased = false;
        m_childPid = 0;

        // Reset handles in case of partial reuse (defensive; also makes cleanup
        // paths simpler).
        m_childProcess = INVALID_HANDLE_VALUE;
        m_childThread = INVALID_HANDLE_VALUE;

        m_hPC = nullptr;
        m_pipeWrite = INVALID_HANDLE_VALUE;
        m_pipeRead = INVALID_HANDLE_VALUE;
        m_pipePtyIn = INVALID_HANDLE_VALUE;
        m_pipePtyOut = INVALID_HANDLE_VALUE;

        m_stopReader.store(false);

        // Stage-local handles for partial init cleanup.
        HPCON hPC = nullptr;
        HANDLE hPipeWrite = INVALID_HANDLE_VALUE;
        HANDLE hPipeRead = INVALID_HANDLE_VALUE;
        HANDLE hPipePtyIn = INVALID_HANDLE_VALUE;
        HANDLE hPipePtyOut = INVALID_HANDLE_VALUE;
        HANDLE hChildProcess = INVALID_HANDLE_VALUE;
        HANDLE hChildThread = INVALID_HANDLE_VALUE;
        LPPROC_THREAD_ATTRIBUTE_LIST lpAttrList = nullptr;

        auto cleanup = [&]() {
            // Stop reading first.
            if (hPipeRead != INVALID_HANDLE_VALUE) {
                CancelIoEx(hPipeRead, NULL);
                CloseHandle(hPipeRead);
                hPipeRead = INVALID_HANDLE_VALUE;
            }

            if (m_readerThread.joinable()) {
                // Close may be called during partial init, so guard joining.
                // Reader thread must not access partially initialized state
                // after this returns.
                if (m_readerThread.get_id() != std::this_thread::get_id())
                    m_readerThread.join();
            }

            if (hPC != nullptr) {
                ClosePseudoConsole(hPC);
                hPC = nullptr;
            }
            if (hPipePtyIn != INVALID_HANDLE_VALUE) {
                CloseHandle(hPipePtyIn);
                hPipePtyIn = INVALID_HANDLE_VALUE;
            }
            if (hPipePtyOut != INVALID_HANDLE_VALUE) {
                CloseHandle(hPipePtyOut);
                hPipePtyOut = INVALID_HANDLE_VALUE;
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
            if (lpAttrList != nullptr) {
                DeleteProcThreadAttributeList(lpAttrList);
                std::free(lpAttrList);
                lpAttrList = nullptr;
            }
        };

        // 1) Pipes
        COORD consoleSize{};
        consoleSize.X = 80;
        consoleSize.Y = 25;

        if (!CreatePipe(&hPipePtyIn, &hPipeWrite, NULL, 0)) {
            cleanup();
            return false;
        }
        if (!CreatePipe(&hPipeRead, &hPipePtyOut, NULL, 0)) {
            cleanup();
            return false;
        }

        // 2) ConPTY
        const HRESULT hr = CreatePseudoConsole(consoleSize, hPipePtyIn, hPipePtyOut, 0, &hPC);
        if (FAILED(hr) || hPC == nullptr) {
            cleanup();
            return false;
        }

        // 3) STARTUPINFOEX with attribute list attaching to pseudoconsole
        STARTUPINFOEX startupInfo{};
        ZeroMemory(&startupInfo, sizeof(startupInfo));
        startupInfo.StartupInfo.cb = sizeof(STARTUPINFOEX);

        SIZE_T attrListSize = 0;
        InitializeProcThreadAttributeList(NULL, 1, 0, &attrListSize);

        lpAttrList = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(std::malloc(attrListSize));
        if (!lpAttrList) {
            cleanup();
            return false;
        }
        startupInfo.lpAttributeList = lpAttrList;

        if (!InitializeProcThreadAttributeList(startupInfo.lpAttributeList, 1, 0, &attrListSize)) {
            cleanup();
            return false;
        }

        if (!UpdateProcThreadAttribute(startupInfo.lpAttributeList, 0,
                                        PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
                                        hPC, sizeof(HPCON), NULL, NULL)) {
            cleanup();
            return false;
        }

        // 4) Launch child
        std::vector<wchar_t> cmdBuf = MakeWritableCommandLine(commandLine);

        PROCESS_INFORMATION pi{};
        ZeroMemory(&pi, sizeof(pi));

        const DWORD createFlags = EXTENDED_STARTUPINFO_PRESENT | extraCreateFlags;
        const BOOL created = CreateProcessW(
            NULL,                       // application name
            cmdBuf.data(),             // command line (writable)
            NULL, NULL,                // security
            FALSE,                     // inherit handles
            createFlags,
            NULL,                      // environment
            workingDirectory.empty() ? NULL : const_cast<wchar_t*>(workingDirectory.wc_str()),
            reinterpret_cast<LPSTARTUPINFOW>(&startupInfo),
            &pi);

        if (!created) {
            cleanup();
            return false;
        }

        hChildProcess = pi.hProcess;
        hChildThread = pi.hThread;
        m_childPid = static_cast<DWORD>(pi.dwProcessId);

        // Reader thread starts after successful process launch.
        // Important: store final handles only after reader setup succeeds.
        m_readerThread = std::thread([this, hPipeRead]() { ReaderLoop(hPipeRead); });
        try {
            // If std::thread construction fails, cleanup will run by exception.
        } catch (...) {
            cleanup();
            return false;
        }

        // 5) Publish handles to session state for Close/SendInput/WaitForExit.
        m_childProcess = hChildProcess;
        m_childThread = hChildThread;
        m_hPC = hPC;
        m_pipeWrite = hPipeWrite;
        m_pipeRead = hPipeRead;
        m_pipePtyIn = hPipePtyIn;
        m_pipePtyOut = hPipePtyOut;

        // Ownership transferred: do not cleanup local handles now.
        hChildProcess = INVALID_HANDLE_VALUE;
        hChildThread = INVALID_HANDLE_VALUE;
        hPipeWrite = INVALID_HANDLE_VALUE;
        hPipeRead = INVALID_HANDLE_VALUE;
        hPipePtyIn = INVALID_HANDLE_VALUE;
        hPipePtyOut = INVALID_HANDLE_VALUE;
        hPC = nullptr;

        // Attribute list is owned by this thread scope; free it now.
        if (lpAttrList != nullptr) {
            DeleteProcThreadAttributeList(lpAttrList);
            std::free(lpAttrList);
            lpAttrList = nullptr;
        }

        m_launched = true;
        {
            char buf[256];
            std::snprintf(buf, sizeof(buf),
                          "[PC-DIAG] %.3f CHILD_LAUNCHED PID=%lu suspended=%d",
                          ConPtyDiagMonotonicMs(),
                          static_cast<unsigned long>(m_childPid),
                          m_suspendedLaunch ? 1 : 0);
            ConPtyDiagLog(buf);
        }
        return true;
    }

public:
    bool SendInput(const void* data, size_t len) override
    {
        if (!data || len == 0)
            return false;

        HANDLE hWrite = INVALID_HANDLE_VALUE;
        {
            std::lock_guard<std::mutex> lk(m_mu);
            if (m_closed || !m_launched || m_pipeWrite == INVALID_HANDLE_VALUE)
                return false;
            hWrite = m_pipeWrite;
        }

        const char* p = static_cast<const char*>(data);
        size_t left = len;
        while (left) {
            DWORD written = 0;
            const BOOL ok = WriteFile(hWrite, p, static_cast<DWORD>(left), &written, NULL);
            if (!ok) {
                return false;
            }
            if (written == 0) {
                return false;
            }
            p += written;
            left -= static_cast<size_t>(written);
        }
        return true;
    }

    bool Resize(unsigned rows, unsigned columns) override
    {
        HPCON hPC = nullptr;
        {
            std::lock_guard<std::mutex> lk(m_mu);
            if (m_closed || !m_launched || m_hPC == nullptr)
                return false;
            hPC = m_hPC;
        }

        if (rows == 0 || columns == 0)
            return false;
        if (rows > 32767 || columns > 32767)
            return false;

        const COORD sz{static_cast<SHORT>(columns), static_cast<SHORT>(rows)};
        return ResizePseudoConsole(hPC, sz) == 0;
    }

    bool WaitForExit(uint32_t timeoutMs, uint32_t& outExitCode) override
    {
        HANDLE hProc = INVALID_HANDLE_VALUE;
        {
            std::lock_guard<std::mutex> lk(m_mu);
            if (m_closed || !m_launched || m_childProcess == INVALID_HANDLE_VALUE)
                return false;
            hProc = m_childProcess;
        }

        const DWORD wait = WaitForSingleObject(hProc, timeoutMs);
        if (wait != WAIT_OBJECT_0)
            return false;

        DWORD ec = 0;
        if (!GetExitCodeProcess(hProc, &ec))
            return false;

        DWORD pidLog = 0;
        {
            std::lock_guard<std::mutex> lk(m_mu);
            m_exitCode = static_cast<uint32_t>(ec);
            m_exitObserved = true;
            outExitCode = m_exitCode;
            pidLog = m_childPid;
        }
        {
            char buf[256];
            std::snprintf(buf, sizeof(buf),
                          "[PC-DIAG] %.3f CHILD_EXIT_OBSERVED PID=%lu wait=%lu exit=%lu",
                          ConPtyDiagMonotonicMs(),
                          static_cast<unsigned long>(pidLog),
                          static_cast<unsigned long>(wait),
                          static_cast<unsigned long>(ec));
            ConPtyDiagLog(buf);
        }
        return true;
    }

    void Close() override
    {
        // Precondition: Close must not be called from within the output callback
        // thread (reader thread), otherwise the join would self-block.
        // We still prevent self-join in release builds.

        std::thread::id readerId;
        std::thread localReader;
        HANDLE hRead = INVALID_HANDLE_VALUE;
        HPCON hPC = nullptr;
        HANDLE hPipeWrite = INVALID_HANDLE_VALUE;
        HANDLE hPipePtyIn = INVALID_HANDLE_VALUE;
        HANDLE hPipePtyOut = INVALID_HANDLE_VALUE;
        HANDLE hChildProc = INVALID_HANDLE_VALUE;
        HANDLE hChildThread = INVALID_HANDLE_VALUE;
        bool shouldTerminate = false;

        {
            std::lock_guard<std::mutex> lk(m_mu);
            if (m_closed)
                return;

            m_closed = true;
            readerId = m_readerThreadId;

            hRead = m_pipeRead;
            hPC = m_hPC;
            hPipeWrite = m_pipeWrite;
            hPipePtyIn = m_pipePtyIn;
            hPipePtyOut = m_pipePtyOut;
            hChildProc = m_childProcess;
            hChildThread = m_childThread;
            shouldTerminate = (m_launched && hChildProc != INVALID_HANDLE_VALUE && !m_exitObserved);
        }

        {
            DWORD pidLog = 0;
            bool exitObserved = false;
            {
                std::lock_guard<std::mutex> lk(m_mu);
                pidLog = m_childPid;
                exitObserved = m_exitObserved;
            }
            int childAlive = -1;
            if (hChildProc != INVALID_HANDLE_VALUE) {
                const DWORD probe = WaitForSingleObject(hChildProc, 0);
                if (probe == WAIT_TIMEOUT)
                    childAlive = 1;
                else if (probe == WAIT_OBJECT_0)
                    childAlive = 0;
            }
            char buf[320];
            std::snprintf(buf, sizeof(buf),
                          "[PC-DIAG] %.3f CONPTY_CLOSE_BEGIN PID=%lu child_alive=%d exit_observed=%d will_terminate=%d",
                          ConPtyDiagMonotonicMs(),
                          static_cast<unsigned long>(pidLog),
                          childAlive,
                          exitObserved ? 1 : 0,
                          shouldTerminate ? 1 : 0);
            ConPtyDiagLog(buf);
        }

        // If the child is still running, request termination and confirm.
        if (shouldTerminate && hChildProc != INVALID_HANDLE_VALUE) {
            DWORD pidLog = 0;
            {
                std::lock_guard<std::mutex> lk(m_mu);
                pidLog = m_childPid;
            }
            char buf[160];
            std::snprintf(buf, sizeof(buf),
                          "[PC-DIAG] %.3f TERMINATE_PROCESS PID=%lu",
                          ConPtyDiagMonotonicMs(),
                          static_cast<unsigned long>(pidLog));
            ConPtyDiagLog(buf);
            (void)TerminateProcess(hChildProc, 2);
            (void)WaitForSingleObject(hChildProc, MaxWaitMsForCloseTermination());
        }

        // Stop reader: cancel and close the output read handle.
        if (hRead != INVALID_HANDLE_VALUE) {
            CancelIoEx(hRead, NULL);
            CloseHandle(hRead);
        }

        // Join reader thread outside the lock.
        {
            std::lock_guard<std::mutex> lk(m_mu);
            if (m_readerThread.joinable()) {
                if (m_readerThreadId != std::this_thread::get_id()) {
                    localReader = std::move(m_readerThread);
                }
            }
        }

        if (localReader.joinable()) {
            localReader.join();
        }

        // Close ConPTY and remaining handles.
        if (hPC != nullptr) {
            ClosePseudoConsole(hPC);
        }
        if (hPipePtyIn != INVALID_HANDLE_VALUE)
            CloseHandle(hPipePtyIn);
        if (hPipePtyOut != INVALID_HANDLE_VALUE)
            CloseHandle(hPipePtyOut);
        if (hPipeWrite != INVALID_HANDLE_VALUE)
            CloseHandle(hPipeWrite);
        if (hChildThread != INVALID_HANDLE_VALUE)
            CloseHandle(hChildThread);
        if (hChildProc != INVALID_HANDLE_VALUE)
            CloseHandle(hChildProc);

        // Mark handles invalid under lock (idempotency).
        {
            std::lock_guard<std::mutex> lk(m_mu);
            m_pipeRead = INVALID_HANDLE_VALUE;
            m_pipeWrite = INVALID_HANDLE_VALUE;
            m_pipePtyIn = INVALID_HANDLE_VALUE;
            m_pipePtyOut = INVALID_HANDLE_VALUE;
            m_hPC = nullptr;
            m_childProcess = INVALID_HANDLE_VALUE;
            m_childThread = INVALID_HANDLE_VALUE;
        }
    }

private:
    void ReaderLoop(HANDLE hPipeOut)
    {
        {
            std::lock_guard<std::mutex> lk(m_mu);
            m_readerThreadId = std::this_thread::get_id();
        }

        char buf[512];
        for (;;) {
            if (m_stopReader.load(std::memory_order_relaxed))
                break;

            DWORD bytesRead = 0;
            const BOOL ok = ReadFile(hPipeOut, buf, sizeof(buf), &bytesRead, NULL);
            if (!ok || bytesRead == 0)
                break;

            TerminalSessionOutputCallback cb = nullptr;
            void* ctx = nullptr;
            {
                std::lock_guard<std::mutex> lk(m_mu);
                if (m_closed)
                    break;
                cb = m_outputCallback;
                ctx = m_callbackContext;
            }

            if (cb) {
                // Call out without holding locks to avoid reentrant deadlocks.
                cb(ctx, buf, static_cast<size_t>(bytesRead));
            }
        }
    }

private:
    mutable std::mutex m_mu;
    bool m_closed{false};
    bool m_launched{false};
    bool m_suspendedLaunch{false};
    bool m_startupReleased{false};
    DWORD m_childPid{0};

    TerminalSessionOutputCallback m_outputCallback{nullptr};
    void* m_callbackContext{nullptr};

    std::thread m_readerThread;
    std::thread::id m_readerThreadId;
    std::atomic<bool> m_stopReader{false};

    HPCON m_hPC{nullptr};
    HANDLE m_pipeWrite{INVALID_HANDLE_VALUE};
    HANDLE m_pipeRead{INVALID_HANDLE_VALUE};
    HANDLE m_pipePtyIn{INVALID_HANDLE_VALUE};
    HANDLE m_pipePtyOut{INVALID_HANDLE_VALUE};

    HANDLE m_childProcess{INVALID_HANDLE_VALUE};
    HANDLE m_childThread{INVALID_HANDLE_VALUE};

    bool m_exitObserved{false};
    uint32_t m_exitCode{0};
};

} // namespace

TerminalSession* CreateConPtyTerminalSessionWin()
{
    return new ConPtyTerminalSessionWin();
}

#endif // __WXMSW__

