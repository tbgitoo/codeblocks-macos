#include <windows.h>
#include <psapi.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "terminal_session.h"

static uint64_t NowMs(std::chrono::steady_clock::time_point t0)
{
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now() - t0)
        .count();
}

static std::wstring GetExeDir()
{
    wchar_t buf[MAX_PATH]{0};
    DWORD len = GetModuleFileNameW(NULL, buf, static_cast<DWORD>(std::size(buf)));
    if (len == 0 || len >= MAX_PATH)
        return L".";

    std::wstring p(buf, len);
    const size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos)
        return L".";
    return p.substr(0, pos);
}

static std::wstring ResolveChildExePath()
{
    // Resolve the finite child executable relative to this probe executable directory.
    return GetExeDir() + L"\\conpty_child.exe";
}

// Identical behavior to the proof harness approach:
// normalize terminal control sequences away for recognition only.
static std::string StripTerminalControls(const std::string& input)
{
    std::string result;

    enum State { Normal, Escape, CSI, OSC, OSCEscape };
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

struct CallbackState {
    std::mutex mu;
    std::condition_variable cv;
    std::string raw;

    std::atomic<int> inFlight{0};
    std::atomic<int> afterCloseBegins{0};
    std::atomic<bool> closeReturned{false};
};

static void OutputCallbackThunk(void* ctx, const void* data, size_t len)
{
    auto* st = static_cast<CallbackState*>(ctx);
    if (!st || !data || len == 0)
        return;

    st->inFlight.fetch_add(1, std::memory_order_relaxed);
    if (st->closeReturned.load(std::memory_order_relaxed)) {
        st->afterCloseBegins.fetch_add(1, std::memory_order_relaxed);
    }

    {
        std::lock_guard<std::mutex> lk(st->mu);
        const char* p = static_cast<const char*>(data);
        st->raw.append(p, p + len);
    }
    st->cv.notify_one();

    st->inFlight.fetch_sub(1, std::memory_order_relaxed);
}

static uint32_t GetCurrentProcessHandleCount()
{
    DWORD handleCount = 0;
    // Documented API; succeeds on the same process for handle-count sampling.
    GetProcessHandleCount(GetCurrentProcess(), &handleCount);
    return static_cast<uint32_t>(handleCount);
}

static bool WaitForOutputAndProcessRecognition(
    CallbackState& st,
    std::chrono::steady_clock::time_point deadline,
    bool& gotMsg1,
    bool& gotMsg2,
    bool& gotMsg3,
    bool& gotPrompt,
    bool& gotEcho,
    uint64_t& msg1Ms,
    uint64_t& msg2Ms,
    uint64_t& msg3Ms)
{
    for (;;) {
        {
            std::lock_guard<std::mutex> lk(st.mu);
            const std::string clean = StripTerminalControls(st.raw);

            if (!gotMsg1 && clean.find("MESSAGE 1") != std::string::npos) {
                gotMsg1 = true;
                msg1Ms = NowMs(deadline - std::chrono::milliseconds(15000)); // approximate baseline
            }
            if (!gotMsg2 && clean.find("MESSAGE 2") != std::string::npos) {
                gotMsg2 = true;
                msg2Ms = NowMs(deadline - std::chrono::milliseconds(15000));
            }
            if (!gotMsg3 && clean.find("MESSAGE 3") != std::string::npos) {
                gotMsg3 = true;
                msg3Ms = NowMs(deadline - std::chrono::milliseconds(15000));
            }

            if (!gotPrompt) {
                const auto pos = clean.rfind("PROMPT> ");
                if (pos != std::string::npos) {
                    bool newlineAfter = false;
                    for (size_t i = pos + std::strlen("PROMPT> "); i < clean.size(); ++i) {
                        if (clean[i] == '\n') {
                            newlineAfter = true;
                            break;
                        }
                    }
                    if (!newlineAfter)
                        gotPrompt = true;
                }
            }

            if (!gotEcho && clean.find("ECHO: M2_INPUT_TEST") != std::string::npos) {
                gotEcho = true;
            }

            // Exit early when key acceptance flags are met.
            if (gotMsg1 && gotMsg2 && gotMsg3 && gotPrompt && gotEcho)
                return true;
        }

        if (std::chrono::steady_clock::now() >= deadline)
            return false;

        std::unique_lock<std::mutex> lk(st.mu);
        st.cv.wait_until(lk, deadline);
    }
}

static bool RunOneSession(int iteration)
{
    using namespace std::chrono;

    const auto sessionStart = steady_clock::now();
    const auto deadline = sessionStart + seconds(15);

    CallbackState cbState;

    uint32_t handlesInitial = GetCurrentProcessHandleCount();
    (void)handlesInitial;

    uint32_t childExitCode = 0;
    bool closeOk = true;
    bool exitObserved = false;

    bool gotMsg1 = false, gotMsg2 = false, gotMsg3 = false;
    bool gotPrompt = false;
    bool gotEcho = false;

    uint64_t msg1Ms = 0, msg2Ms = 0, msg3Ms = 0;

    // 1) Create a fresh session via the exported factory.
    TerminalSession* session = TerminalSessionFactory::CreateTerminalSession();
    if (!session) {
        std::printf("M4C_SESSION %d: result=FAIL stage=session_create handlesBefore=%u\n",
                    iteration,
                    (unsigned)GetCurrentProcessHandleCount());
        return false;
    }

    // 2) Resolve child executable path relative to the probe executable.
    const std::wstring childExe = ResolveChildExePath();
    const std::wstring childCmd = L"\"" + childExe + L"\"";
    const wxString childCmdWx(childCmd.c_str());

    std::printf("M4C_SESSION %d: create\n", iteration);
    std::fflush(stdout);

    // 3) Launch the finite child.
    const bool launched = session->CreateAndLaunch(childCmdWx, wxString(),
                                                      &OutputCallbackThunk, &cbState);
    if (!launched) {
        std::printf("M4C_SESSION %d: result=FAIL stage=CreateAndLaunch closeOk=0\n", iteration);
        TerminalSessionFactory::DestroyTerminalSession(session);
        return false;
    }

    // 4) Wait for messages + prompt (bounded).
    bool inputSent = false;
    std::printf("M4C_SESSION %d: waiting_output\n", iteration);
    std::fflush(stdout);

    while (steady_clock::now() < deadline) {
        // Update recognition flags from accumulated output.
        {
            std::lock_guard<std::mutex> lk(cbState.mu);
            const std::string clean = StripTerminalControls(cbState.raw);

            if (!gotMsg1 && clean.find("MESSAGE 1") != std::string::npos) {
                gotMsg1 = true;
            }
            if (!gotMsg2 && clean.find("MESSAGE 2") != std::string::npos) {
                gotMsg2 = true;
            }
            if (!gotMsg3 && clean.find("MESSAGE 3") != std::string::npos) {
                gotMsg3 = true;
            }

            if (!gotPrompt) {
                const auto pos = clean.rfind("PROMPT> ");
                if (pos != std::string::npos) {
                    bool newlineAfter = false;
                    for (size_t i = pos + std::strlen("PROMPT> "); i < clean.size(); ++i) {
                        if (clean[i] == '\n') {
                            newlineAfter = true;
                            break;
                        }
                    }
                    if (!newlineAfter)
                        gotPrompt = true;
                }
            }

            if (!gotEcho && clean.find("ECHO: M2_INPUT_TEST") != std::string::npos) {
                gotEcho = true;
            }
        }

        if (gotPrompt && !inputSent) {
            inputSent = true;
            const char* kInput = "M2_INPUT_TEST\r";
            const size_t kLen = std::strlen(kInput);
            const bool sentOk = session->SendInput(kInput, kLen);
            std::printf("M4C_SESSION %d: inputSent=%d\n", iteration, (int)sentOk);
            std::fflush(stdout);
            if (!sentOk) {
                // Continue waiting only for cleanup/exit observation.
            }
        }

        if (!exitObserved) {
            // Observe child exit without blocking, but do not exit the loop yet.
            // Final output recognition (notably ECHO) can arrive after exit.
            uint32_t tmp = 0;
            if (session->WaitForExit(0, tmp)) {
                childExitCode = tmp;
                exitObserved = true;
            }
        }

        if (exitObserved &&
            gotMsg1 && gotMsg2 && gotMsg3 &&
            gotPrompt && gotEcho) {
            break;
        }

        // Wait for output chunk or short deadline slice.
        std::unique_lock<std::mutex> lk(cbState.mu);
        cbState.cv.wait_until(lk, deadline);
    }

    // 5) Ensure child exit was observed and verify expected exit code (7).
    if (!exitObserved) {
        uint32_t tmp = 0;
        if (session->WaitForExit(0, tmp))
            childExitCode = tmp;
    }

    // 6) Close synchronously and then destroy via factory.
    std::printf("M4C_SESSION %d: close_begin\n", iteration);
    std::fflush(stdout);
    session->Close();

    cbState.closeReturned.store(true, std::memory_order_relaxed);

    const int inFlight = cbState.inFlight.load(std::memory_order_relaxed);
    const int callbacksAfterClose = cbState.afterCloseBegins.load(std::memory_order_relaxed);

    std::printf("M4C_SESSION %d: close_done inFlight=%d callbacksAfterClose=%d\n",
                iteration,
                inFlight,
                callbacksAfterClose);
    std::fflush(stdout);

    TerminalSessionFactory::DestroyTerminalSession(session);

    const uint32_t handlesAfter = GetCurrentProcessHandleCount();
    const uint64_t elapsedMs =
        (uint64_t)duration_cast<milliseconds>(steady_clock::now() - sessionStart).count();

    std::printf(
    "M4C_FLAGS: msg1=%d msg2=%d msg3=%d "
    "prompt=%d echo=%d childExit=%u\n",
    (int)gotMsg1,
    (int)gotMsg2,
    (int)gotMsg3,
    (int)gotPrompt,
    (int)gotEcho,
    (unsigned)childExitCode
);

    std::printf(
        "M4C_DIAG: gotMsg1=%d gotMsg2=%d gotMsg3=%d gotPrompt=%d gotEcho=%d childExit=%u "
        "inFlight=%d callbacksAfterClose=%d closeOk=%d\n",
        (int)gotMsg1,
        (int)gotMsg2,
        (int)gotMsg3,
        (int)gotPrompt,
        (int)gotEcho,
        (unsigned)childExitCode,
        inFlight,
        callbacksAfterClose,
        closeOk ? 1 : 0);
    std::fflush(stdout);

    const bool ok = launched &&
        gotMsg1 && gotMsg2 && gotMsg3 && gotPrompt && gotEcho &&
        (childExitCode == 7) &&
        (callbacksAfterClose == 0) &&
        (inFlight == 0) &&
        closeOk;

    std::printf("M4C_SESSION %d:\n", iteration);
    std::printf("result=%s\n", ok ? "PASS" : "FAIL");
    std::printf("childExit=%u\n", (unsigned)childExitCode);
    std::printf("closeOk=%d\n", closeOk ? 1 : 0);
    std::printf("callbacksAfterClose=%d\n", callbacksAfterClose);
    std::printf("handlesAfter=%u\n", (unsigned)handlesAfter);
    std::printf("elapsedMs=%llu\n", (unsigned long long)elapsedMs);
    std::fflush(stdout);

    return ok;
}

int main()
{
    const uint32_t handlesInitial = GetCurrentProcessHandleCount();
    std::printf("M4C_HANDLECOUNT_INITIAL=%u\n", (unsigned)handlesInitial);
    std::fflush(stdout);

    for (int i = 1; i <= 5; ++i) {
        const bool ok = RunOneSession(i);
        if (!ok) {
            std::printf("M4C FAIL: session %d failed\n", i);
            std::fflush(stdout);
            return 1;
        }
    }

    const uint32_t handlesFinal = GetCurrentProcessHandleCount();
    std::printf("M4C_HANDLECOUNT_FINAL=%u\n", (unsigned)handlesFinal);
    std::fflush(stdout);

    std::printf("M4C PASS: 5/5 sessions (runtime pending user acceptance)\n");
    std::fflush(stdout);
    return 0;
}

