/*
 * Program Console transport + Run launch (macOS). Stubs elsewhere.
 */
#include "sdk_precomp.h"

#ifndef CB_PRECOMP
    #include "manager.h"
    #include "configmanager.h"
    #include "sdk_events.h"
    #include "globals.h"
#endif

#include "programconsole.h"
#include "programconsole_internal.h"
#include "pipedprocess.h"

#include <wx/process.h>
#include <wx/timer.h>

#if defined(__WXMSW__)
#include "terminal_session.h"
#endif

#if defined(__WXMAC__)
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>
#include <util.h>

#include <atomic>
#include <memory>
#include <thread>
#endif

namespace
{
const wxString cfgKey = "/console_output_mode";
const wxString cfgProgramConsole = "program_console";
const wxString cfgTerminalApp = "terminal_app";
const wxString cfgFocusRun = "/program_console_focus_run";
const wxString cfgFocusDebug = "/program_console_focus_debug";
const wxString cfgFocusOnLaunch = "on_launch";
const wxString cfgFocusNever = "never";
const wxString cfgFocusOnSilence = "on_silence";
const wxString cfgFocusOnStepSilence = "on_step_silence";

#if defined(__WXMAC__)

class PtySession
{
public:
    ~PtySession() { Close(); }

    bool Create(std::uint64_t generation)
    {
        Close();
        int master = -1;
        int slave = -1;
        char name[128]{};
        if (openpty(&master, &slave, name, nullptr, nullptr) != 0)
            return false;

        int flags = fcntl(master, F_GETFL, 0);
        if (flags >= 0)
            fcntl(master, F_SETFL, flags | O_NONBLOCK);

        m_master = master;
        m_slaveFd = slave;
        m_slaveName = wxString::FromUTF8(name);
        m_generation = generation;
        m_stop = false;
        m_reader = std::thread([this] { ReaderLoop(); });
        return true;
    }

    void Close()
    {
        m_stop = true;
        if (m_slaveFd >= 0) {
            ::close(m_slaveFd);
            m_slaveFd = -1;
        }
        if (m_master >= 0) {
            ::close(m_master);
            m_master = -1;
        }
        if (m_reader.joinable())
            m_reader.join();
        m_slaveName.clear();
    }

    const wxString& SlaveName() const { return m_slaveName; }
    int MasterFd() const { return m_master; }
    int SlaveFd() const { return m_slaveFd; }
    std::uint64_t Generation() const { return m_generation; }

    bool SendInput(const void* data, size_t len)
    {
        if (m_master < 0 || !data || !len)
            return false;
        const char* p = static_cast<const char*>(data);
        size_t left = len;
        while (left) {
            const ssize_t w = write(m_master, p, left);
            if (w < 0) {
                if (errno == EINTR)
                    continue;
                if (errno == EAGAIN) {
                    usleep(1000);
                    continue;
                }
                return false;
            }
            p += w;
            left -= static_cast<size_t>(w);
        }
        return true;
    }

    bool Resize(unsigned rows, unsigned cols)
    {
        if (m_master < 0)
            return false;
        winsize ws{};
        ws.ws_row = static_cast<unsigned short>(rows ? rows : 1);
        ws.ws_col = static_cast<unsigned short>(cols ? cols : 1);
        return ioctl(m_master, TIOCSWINSZ, &ws) == 0;
    }

    using OutputFn = void (*)(std::uint64_t generation, const wxString& text);
    void SetOutputHandler(OutputFn fn) { m_outputFn = fn; }

private:
    void ReaderLoop()
    {
        while (!m_stop.load()) {
            const int fd = m_master;
            if (fd < 0)
                break;
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(fd, &rfds);
            timeval tv{0, 100000};
            const int n = select(fd + 1, &rfds, nullptr, nullptr, &tv);
            if (n < 0) {
                if (errno == EINTR)
                    continue;
                break;
            }
            if (n == 0)
                continue;
            char buf[512];
            const ssize_t r = read(fd, buf, sizeof(buf));
            if (r > 0) {
                if (m_outputFn) {
                    const wxString text = wxString::FromUTF8(buf, static_cast<size_t>(r));
                    if (text.empty())
                        m_outputFn(m_generation, wxString(buf, wxConvISO8859_1, static_cast<size_t>(r)));
                    else
                        m_outputFn(m_generation, text);
                }
                continue;
            }
            if (r == 0 || (r < 0 && errno == EIO)) {
                /* Held slave may keep the PTY open; completion is lifecycle-driven. */
                usleep(50000);
                continue;
            }
            if (errno == EINTR || errno == EAGAIN)
                continue;
            break;
        }
    }

    int m_master = -1;
    int m_slaveFd = -1;
    wxString m_slaveName;
    std::uint64_t m_generation = 0;
    std::atomic<bool> m_stop{false};
    std::thread m_reader;
    OutputFn m_outputFn = nullptr;
};

struct Coordinator
{
    std::uint64_t nextGeneration = 1;
    std::uint64_t currentGeneration = 0;
    bool active = false;
    bool isDebug = false;
    bool debugInferiorRunning = false;
};

Coordinator g_coord;
std::unique_ptr<PtySession> g_session;
double g_runStartSec = 0.0;

/* Forward decl — panel lives in the app binary; set from RegisterPanel path via weak hook. */
void (*g_clearScrollback)() = nullptr;
void (*g_appendOutput)(std::uint64_t, const wxString&) = nullptr;
void (*g_showPanel)() = nullptr;
void (*g_setActiveGen)(std::uint64_t) = nullptr;
void (*g_armInputFocus)() = nullptr;
void (*g_cancelInputFocus)() = nullptr;
void (*g_focusNow)() = nullptr;

void OutputThunk(std::uint64_t generation, const wxString& text)
{
    if (g_appendOutput)
        g_appendOutput(generation, text);
}

bool ChildClaimAndExec(int slaveFd, const wxString& command, const wxString& workingDir)
{
    if (setsid() < 0)
        return false;
    if (ioctl(slaveFd, TIOCSCTTY, 0) < 0)
        return false;
    if (dup2(slaveFd, STDIN_FILENO) < 0 ||
        dup2(slaveFd, STDOUT_FILENO) < 0 ||
        dup2(slaveFd, STDERR_FILENO) < 0)
        return false;
    if (slaveFd > STDERR_FILENO)
        ::close(slaveFd);

    /* Drop inherited descriptors (keep 0/1/2). */
    const int maxfd = static_cast<int>(sysconf(_SC_OPEN_MAX));
    for (int fd = 3; fd < maxfd && fd < 256; ++fd)
        ::close(fd);

    if (!workingDir.empty())
        chdir(workingDir.mb_str(wxConvUTF8));

    setpgid(0, 0);
    /* Avoid SIGTTOU stopping us before we become the foreground pgrp. */
    signal(SIGTTOU, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
    tcsetpgrp(STDIN_FILENO, getpid());

    const wxCharBuffer cmd = command.mb_str(wxConvUTF8);
    execl("/bin/sh", "sh", "-c", cmd.data(), static_cast<char*>(nullptr));
    return false;
}

/*
 * Must be a PipedProcess: CompilerGCC::OnIdle casts pProcess to PipedProcess*
 * and calls HasInput(). A bare wxProcess crashes there.
 */
class PtyRunProcessTracker : public PipedProcess
{
public:
    PtyRunProcessTracker(PipedProcess** pvThis, wxEvtHandler* parent, int id, int index, long pid)
        : PipedProcess(pvThis, parent, id, /*pipe=*/false, wxEmptyString, index),
          m_waitPid(pid)
    {
        m_Pid = static_cast<int>(pid);
        m_waitTimer.SetOwner(this);
        Bind(wxEVT_TIMER, &PtyRunProcessTracker::OnWaitTimer, this);
        m_waitTimer.Start(100);
    }

    ~PtyRunProcessTracker() override
    {
        m_waitTimer.Stop();
    }

    bool HasInput() override
    {
        /* Stdio is on the Program Console PTY, not wxProcess pipes. */
        return false;
    }

private:
    void OnWaitTimer(wxTimerEvent&)
    {
        if (m_waitPid <= 0)
            return;
        int status = 0;
        const pid_t r = waitpid(static_cast<pid_t>(m_waitPid), &status, WNOHANG);
        if (r == 0)
            return;
        m_waitTimer.Stop();
        int exitCode = 0;
        if (r == m_waitPid) {
            if (WIFEXITED(status))
                exitCode = WEXITSTATUS(status);
            else if (WIFSIGNALED(status))
                exitCode = 128 + WTERMSIG(status);
        } else {
            exitCode = -1;
        }

        ProgramConsole::AnnounceRunFinished(exitCode);
        /* Reuse PipedProcess termination path (posts event + self-deletes). */
        OnTerminate(static_cast<int>(m_waitPid), exitCode);
    }

    long m_waitPid = 0;
    wxTimer m_waitTimer;
};

#endif // __WXMAC__
} // namespace

#if defined(__WXMSW__)
// Windows: declare the same panel hook function pointers as macOS so the
// coordinator can compile even though Windows currently does not bind them.
void (*g_clearScrollback)() = nullptr;
void (*g_appendOutput)(std::uint64_t, const wxString&) = nullptr;
void (*g_showPanel)() = nullptr;
void (*g_setActiveGen)(std::uint64_t) = nullptr;
void (*g_armInputFocus)() = nullptr;
void (*g_cancelInputFocus)() = nullptr;
void (*g_focusNow)() = nullptr;

struct WinTerminalSessionCtx
{
    std::uint64_t generation = 0;
};

static TerminalSession* g_winSession = nullptr;
static WinTerminalSessionCtx* g_winSessionCtx = nullptr;
static std::uint64_t g_winNextGeneration = 1;
static std::uint64_t g_winCurrentGeneration = 0;
static bool g_winActive = false;
static bool g_winIsDebug = false;
static bool g_winDebugInferiorRunning = false;
static wxLongLong g_winRunStartMs = 0;

class WinRunProcessTracker final : public PipedProcess
{
public:
    WinRunProcessTracker(PipedProcess** pvThis, wxEvtHandler* parent, int id, int index, long /*pid*/)
        : PipedProcess(pvThis, parent, id, /*pipe=*/false, wxEmptyString, index),
          m_terminalSession(g_winSession),
          m_generation(g_winSessionCtx ? g_winSessionCtx->generation : 0)
    {
        // Poll child exit without relying on wxProcess pipes.
        m_timer.SetOwner(this);
        Bind(wxEVT_TIMER, &WinRunProcessTracker::OnWaitTimer, this);
        m_timer.Start(100);
    }

    ~WinRunProcessTracker() override
    {
        m_timer.Stop();
    }

    bool HasInput() override
    {
        // This tracker observes exit via TerminalSession polling, not via any wxProcess pipes.
        // Returning false keeps PipedProcess::OnTerminate() from draining streams and avoids
        // any dereference of TerminalSession during cleanup.
        return false;
    }

private:
    void OnWaitTimer(wxTimerEvent&)
    {
        // Cancellation: explicit Stop deactivates the tracker via m_Stopped.
        if (m_Stopped)
        {
            m_timer.Stop();
            return;
        }

        if (m_completed)
            return;

        // Stale session safety: EndRunSession clears g_winCurrentGeneration and g_winSession.
        if (!m_terminalSession || g_winCurrentGeneration == 0 || g_winCurrentGeneration != m_generation)
        {
            m_timer.Stop();
            return;
        }

        uint32_t exitCode = 0;
        if (m_terminalSession->WaitForExit(0, exitCode))
        {
            m_completed = true;
            m_timer.Stop();

            if (!g_winIsDebug)
                ProgramConsole::AnnounceRunFinished(static_cast<int>(exitCode));

            // Reuse existing PipedProcess completion semantics:
            // - posts cbEVT_PIPEDPROCESS_TERMINATED
            // - calls HasInput() (safe: returns false)
            // - clears pvThis pointer
            // - self-deletes
            OnTerminate(0, static_cast<int>(exitCode));
        }
    }

    TerminalSession* m_terminalSession = nullptr; // non-owning
    std::uint64_t m_generation = 0;
    wxTimer m_timer;
    bool m_completed = false;
};

static void WinTerminalOutputCallback(void* callbackContext,
                                       const void* data,
                                       size_t len)
{
    if (!callbackContext || !data || !len)
        return;
    if (!g_appendOutput)
        return;

    const auto* ctx = static_cast<const WinTerminalSessionCtx*>(callbackContext);
    if (ctx->generation == 0)
        return;

    const char* bytes = static_cast<const char*>(data);
    wxString text = wxString::FromUTF8(bytes, static_cast<size_t>(len));
    if (text.empty()) {
        // Preserve byte values when UTF-8 decoding fails.
        text = wxString(bytes, wxConvISO8859_1, static_cast<size_t>(len));
    }
    g_appendOutput(ctx->generation, text);
}
#endif // __WXMSW__

namespace ProgramConsole
{

bool PreferProgramConsole()
{
#if defined(__WXMAC__)
    if (!platform::macosx)
        return false;
    const wxString mode = Manager::Get()->GetConfigManager("app")->Read(cfgKey, cfgProgramConsole);
    return mode != cfgTerminalApp;
#elif defined(__WXMSW__)
    // Windows compatibility: preserve historical external-console behavior unless the
    // user explicitly selects Program Console.
    const wxString mode = Manager::Get()->GetConfigManager("app")->Read(cfgKey, cfgTerminalApp);
    return mode != cfgTerminalApp;
#else
    return false;
#endif
}

wxString GetFocusPolicyRun()
{
#if defined(__WXMAC__)
    const wxString v = Manager::Get()->GetConfigManager("app")->Read(cfgFocusRun, cfgFocusOnLaunch);
    if (v == cfgFocusNever || v == cfgFocusOnSilence)
        return v;
    return cfgFocusOnLaunch;
#elif defined(__WXMSW__)
    if (!Manager::Get())
        return cfgFocusNever;
    const wxString v = Manager::Get()->GetConfigManager("app")->Read(cfgFocusRun, cfgFocusOnLaunch);
    if (v == cfgFocusNever || v == cfgFocusOnSilence)
        return v;
    return cfgFocusOnLaunch;
#else
    return wxString();
#endif
}

wxString GetFocusPolicyDebug()
{
#if defined(__WXMAC__) || defined(__WXMSW__)
    if (!Manager::Get())
        return cfgFocusNever;
    const wxString v = Manager::Get()->GetConfigManager("app")->Read(cfgFocusDebug, cfgFocusNever);
    if (v == cfgFocusOnLaunch || v == cfgFocusOnStepSilence)
        return v;
    return cfgFocusNever;
#else
    return wxString();
#endif
}

#if !defined(__WXMAC__) && !defined(__WXMSW__)
void RegisterPanel(wxWindow* infoPaneParent)
{
    /* The panel itself is macOS-only. Windows imports this from the SDK. */
    wxUnusedVar(infoPaneParent);
}
#endif

void ShowPanel()
{
#if defined(__WXMAC__)
    if (g_showPanel)
        g_showPanel();
#endif
}

void FocusPanel()
{
#if defined(__WXMAC__)
    if (g_focusNow)
        g_focusNow();
    else if (g_showPanel)
        g_showPanel();
#endif
}

#if defined(__WXMSW__)
static void WinReapStaleActiveSessionIfNeeded();
#endif

bool BeginRunSession()
{
#if defined(__WXMAC__)
    if (!PreferProgramConsole())
        return false;
    const std::uint64_t gen = g_coord.nextGeneration++;
    auto session = std::make_unique<PtySession>();
    session->SetOutputHandler(&OutputThunk);
    if (!session->Create(gen))
        return false;
    g_session = std::move(session);
    g_coord.currentGeneration = gen;
    g_coord.active = false;
    g_coord.isDebug = false;
    g_coord.debugInferiorRunning = false;
    return true;
#elif defined(__WXMSW__)
    // Windows coordinator setup for Run-style sessions.
    // Note: Windows integrated mode is intentionally not enabled here;
    // routing should only call this entry point when explicitly configured.
    if (g_winIsDebug) {
        /* Run must not inherit a debug ConPTY (incl. stdin buffered while stopped). */
        EndRunSession();
    }
    if (g_winSession) {
        // Recover an orphaned session left after Stop without full teardown.
        if (!g_winActive)
            AbortRunSession();
        else
        {
            WinReapStaleActiveSessionIfNeeded();
            /* Supersede a live transport (e.g. debug inferior left stopped after GDB exit). */
            if (g_winSession && g_winActive)
                EndRunSession();
        }
    }

    const std::uint64_t gen = g_winNextGeneration++;

    g_winSession = TerminalSessionFactory::CreateTerminalSession();
    if (!g_winSession)
        return false;

    g_winSessionCtx = new WinTerminalSessionCtx();
    g_winSessionCtx->generation = gen;

    g_winCurrentGeneration = gen;
    g_winActive = false;
    g_winIsDebug = false;
    g_winDebugInferiorRunning = false;
    return true;
#else
    return false;
#endif
}

void BindPaneToSessionGeneration()
{
#if defined(__WXMAC__)
    if (g_setActiveGen)
        g_setActiveGen(g_coord.currentGeneration);
    if (g_showPanel)
        g_showPanel();
#elif defined(__WXMSW__)
    if (g_setActiveGen)
        g_setActiveGen(g_winCurrentGeneration);
    if (g_showPanel)
        g_showPanel();
#endif
}

void PrepareRunSessionDisplay()
{
#if defined(__WXMAC__) || defined(__WXMSW__)
    if (g_clearScrollback)
        g_clearScrollback();
    BindPaneToSessionGeneration();
#endif
}

void ActivateRunSession()
{
#if defined(__WXMAC__)
    if (g_clearScrollback)
        g_clearScrollback();
    g_coord.active = true;
    {
        timeval tv{};
        gettimeofday(&tv, nullptr);
        g_runStartSec = static_cast<double>(tv.tv_sec) + static_cast<double>(tv.tv_usec) / 1000000.0;
    }
    /* Match Win/Linux external-console activate: on_launch focuses the pane. */
    const wxString policy = g_coord.isDebug ? GetFocusPolicyDebug() : GetFocusPolicyRun();
    if (policy == cfgFocusOnLaunch && g_focusNow)
        g_focusNow();
#elif defined(__WXMSW__)
    if (g_clearScrollback)
        g_clearScrollback();
    g_winActive = true;
    if (!g_winIsDebug)
        g_winRunStartMs = wxGetLocalTimeMillis();
    const wxString policy = g_winIsDebug ? GetFocusPolicyDebug() : GetFocusPolicyRun();
    if (policy == cfgFocusOnLaunch && g_focusNow)
        g_focusNow();
#endif
}

void AbortRunSession()
{
#if defined(__WXMAC__)
    if (g_session)
        g_session->Close();
    g_session.reset();
    g_coord.active = false;
    g_coord.isDebug = false;
    g_coord.debugInferiorRunning = false;
#elif defined(__WXMSW__)
    g_winActive = false;
    if (g_winSession) {
        // Close is synchronous for the Windows backend and joins the reader.
        g_winSession->Close();
        TerminalSessionFactory::DestroyTerminalSession(g_winSession);
        g_winSession = nullptr;
    }
    if (g_winSessionCtx) {
        delete g_winSessionCtx;
        g_winSessionCtx = nullptr;
    }
    g_winCurrentGeneration = 0;
    g_winIsDebug = false;
    g_winDebugInferiorRunning = false;
#endif
}

void EndRunSession()
{
#if defined(__WXMAC__)
    if (g_session)
        g_session->Close();
    g_session.reset();
    g_coord.active = false;
    g_coord.isDebug = false;
    g_coord.debugInferiorRunning = false;
#elif defined(__WXMSW__)
    // Same teardown semantics as AbortRunSession for this milestone:
    // close first (synchronous), then destroy callback context.
    g_winActive = false;
    if (g_winSession) {
        g_winSession->Close();
        TerminalSessionFactory::DestroyTerminalSession(g_winSession);
        g_winSession = nullptr;
    }
    if (g_winSessionCtx) {
        delete g_winSessionCtx;
        g_winSessionCtx = nullptr;
    }
    g_winCurrentGeneration = 0;
    g_winIsDebug = false;
    g_winDebugInferiorRunning = false;
#endif
}

#if defined(__WXMSW__)
static void WinReapStaleActiveSessionIfNeeded()
{
    if (!g_winSession || !g_winActive)
        return;

    uint32_t exitCode = 0;
    if (g_winSession->WaitForExit(0, exitCode))
    {
        EndRunSession();
        return;
    }

    uint32_t pid = 0;
    if (!g_winSession->GetChildProcessId(pid) || pid == 0)
        EndRunSession();
}
#endif

void AnnounceRunFinished(int exitCode)
{
#if defined(__WXMAC__)
    /* Same banner as cb_console_runner; skip "Press any key" — pane stays open. */
    g_coord.active = false;
    if (!g_appendOutput || g_coord.currentGeneration == 0)
        return;
    double elapsed = 0.0;
    if (g_runStartSec > 0.0) {
        timeval tv{};
        gettimeofday(&tv, nullptr);
        elapsed = (static_cast<double>(tv.tv_sec) + static_cast<double>(tv.tv_usec) / 1000000.0)
                  - g_runStartSec;
        if (elapsed < 0.0)
            elapsed = 0.0;
    }
    const wxString line = wxString::Format(
        "\nProcess returned %d (0x%X)   execution time : %0.3f s\n",
        exitCode, exitCode, elapsed);
    g_appendOutput(g_coord.currentGeneration, line);
#elif defined(__WXMSW__)
    g_winActive = false;
    if (!g_appendOutput || g_winCurrentGeneration == 0)
        return;
    double elapsed = 0.0;
    if (g_winRunStartMs > 0)
    {
        const wxLongLong now = wxGetLocalTimeMillis();
        elapsed = (now - g_winRunStartMs).ToDouble() / 1000.0;
        if (elapsed < 0.0)
            elapsed = 0.0;
    }
    const wxString line = wxString::Format(
        "\nProcess returned %d (0x%X)   execution time : %0.3f s\n",
        exitCode, exitCode, elapsed);
    g_appendOutput(g_winCurrentGeneration, line);
    g_winRunStartMs = 0;
#else
    wxUnusedVar(exitCode);
#endif
}

void AnnounceDebugStopped(const wxString& location)
{
#if defined(__WXMAC__)
    if (!g_coord.isDebug || !g_appendOutput || g_coord.currentGeneration == 0)
        return;
    const wxString line = location.empty()
        ? wxString("Debugger stopped.\n")
        : wxString::Format("Debugger stopped at %s\n", location);
    g_appendOutput(g_coord.currentGeneration, line);
#elif defined(__WXMSW__)
    if (!g_winIsDebug || !g_appendOutput || g_winCurrentGeneration == 0)
        return;
    const wxString line = location.empty()
        ? wxString("Debugger stopped.\n")
        : wxString::Format("Debugger stopped at %s\n", location);
    g_appendOutput(g_winCurrentGeneration, line);
#else
    wxUnusedVar(location);
#endif
}

void AnnounceDebugFinished(int exitCode)
{
#if defined(__WXMAC__)
    /* Exit code only — do not report wall time under the debugger. */
    g_coord.active = false;
    if (!g_appendOutput || g_coord.currentGeneration == 0)
        return;
    const wxString line = wxString::Format(
        "\nProcess returned %d (0x%X)\n",
        exitCode, exitCode);
    g_appendOutput(g_coord.currentGeneration, line);
#elif defined(__WXMSW__)
    g_winActive = false;
    if (!g_appendOutput || g_winCurrentGeneration == 0)
        return;
    const wxString line = wxString::Format(
        "\nProcess returned %d (0x%X)\n",
        exitCode, exitCode);
    g_appendOutput(g_winCurrentGeneration, line);
#else
    wxUnusedVar(exitCode);
#endif
}

bool IsRunSessionActive()
{
#if defined(__WXMAC__)
    return g_coord.active && g_session;
#elif defined(__WXMSW__)
    return g_winActive && g_winSession;
#else
    return false;
#endif
}

bool IsProgramConsoleDebugSession()
{
#if defined(__WXMAC__)
    return g_coord.isDebug && g_coord.active && g_session;
#elif defined(__WXMSW__)
    return g_winIsDebug && g_winActive && g_winSession;
#else
    return false;
#endif
}

void ReapStaleWindowsActiveSession()
{
#if defined(__WXMSW__)
    WinReapStaleActiveSessionIfNeeded();
#endif
}

#if defined(__WXMSW__)
bool IsWindowsProgramConsoleTransportHeld()
{
    return g_winSession != nullptr;
}
#endif

bool AllowInputFocusSteal()
{
#if defined(__WXMAC__)
    if (!g_coord.active || !g_session)
        return false;
    if (g_coord.isDebug) {
        /* on_step_silence only while inferior is running (triangle absent). */
        if (GetFocusPolicyDebug() != cfgFocusOnStepSilence)
            return false;
        return g_coord.debugInferiorRunning;
    }
    /* Run: silence-after-output heuristic. */
    return GetFocusPolicyRun() == cfgFocusOnSilence;
#elif defined(__WXMSW__)
    if (!g_winActive || !g_winSession)
        return false;
    if (g_winIsDebug) {
        if (GetFocusPolicyDebug() != cfgFocusOnStepSilence)
            return false;
        return g_winDebugInferiorRunning;
    }
    return GetFocusPolicyRun() == cfgFocusOnSilence;
#else
    return false;
#endif
}

void NotifyDebugInferiorState(bool running)
{
#if defined(__WXMAC__)
    if (!g_coord.isDebug || !g_coord.active)
        return;
    g_coord.debugInferiorRunning = running;
    if (GetFocusPolicyDebug() != cfgFocusOnStepSilence) {
        if (!running && g_cancelInputFocus)
            g_cancelInputFocus();
        return;
    }
    if (running) {
        if (g_armInputFocus)
            g_armInputFocus();
    } else if (g_cancelInputFocus) {
        g_cancelInputFocus();
    }
#elif defined(__WXMSW__)
    if (!g_winIsDebug || !g_winActive)
        return;
    g_winDebugInferiorRunning = running;
    if (GetFocusPolicyDebug() != cfgFocusOnStepSilence) {
        if (!running && g_cancelInputFocus)
            g_cancelInputFocus();
        return;
    }
    if (running) {
        if (g_armInputFocus)
            g_armInputFocus();
    } else if (g_cancelInputFocus) {
        g_cancelInputFocus();
    }
#else
    wxUnusedVar(running);
#endif
}

bool BeginDebugSession(wxString& outSlavePath)
{
    outSlavePath.clear();
#if defined(__WXMAC__)
    if (!BeginRunSession() || !g_session)
        return false;
    g_coord.isDebug = true;
    g_coord.debugInferiorRunning = false;
    outSlavePath = g_session->SlaveName();
    return !outSlavePath.empty();
#elif defined(__WXMSW__)
    if (!BeginRunSession())
        return false;
    g_winIsDebug = true;
    g_winDebugInferiorRunning = false;
    /* Windows Strategy B: no GDB tty slave path; reservation only in M1. */
    return g_winSession != nullptr && g_winCurrentGeneration != 0;
#else
    return false;
#endif
}

void ActivateDebugSession()
{
    PrepareRunSessionDisplay();
    ActivateRunSession();
}

void AbortDebugSession()
{
    AbortRunSession();
}

void EndDebugSession()
{
    EndRunSession();
}

long LaunchOnPty(const wxString& command, const wxString& workingDir)
{
#if defined(__WXMAC__)
    if (!g_session || g_session->SlaveFd() < 0)
        return 0;

    const int slaveFd = g_session->SlaveFd();
    const pid_t pid = fork();
    if (pid < 0)
        return 0;
    if (pid == 0) {
        /* Child: claim controlling tty on a dup of the held slave. */
        const int fd = ::dup(slaveFd);
        if (fd < 0)
            _exit(127);
        if (!ChildClaimAndExec(fd, command, workingDir))
            _exit(127);
        _exit(127);
    }
    return static_cast<long>(pid);
#else
#if defined(__WXMSW__)
    if (!g_winSession || !g_winSessionCtx)
        return 0;
    const bool ok = g_winSession->CreateAndLaunch(
        command,
        workingDir,
        WinTerminalOutputCallback,
        g_winSessionCtx);
    if (!ok)
        return 0;
    // PID/process tracking is intentionally not implemented in this milestone.
    // Return non-zero so the caller treats the launch as successful.
    return 1;
#else
    wxUnusedVar(command);
    wxUnusedVar(workingDir);
    return 0;
#endif
#endif
}

#if defined(__WXMSW__)
long LaunchDebugInferiorSuspended(const wxString& command, const wxString& workingDir)
{
    if (!g_winSession || !g_winSessionCtx || !g_winIsDebug)
        return 0;

    const bool ok = g_winSession->CreateAndLaunchSuspended(
        command,
        workingDir,
        WinTerminalOutputCallback,
        g_winSessionCtx);
    if (!ok)
        return 0;

    uint32_t pid = 0;
    if (!g_winSession->GetChildProcessId(pid) || pid == 0)
        return 0;
    return static_cast<long>(pid);
}

bool ReleaseDebugInferiorSuspendedStartup()
{
    if (!g_winSession || !g_winIsDebug)
        return false;
    return g_winSession->ReleaseSuspendedStartup(nullptr);
}
#endif

wxProcess* CreateRunProcessTracker(wxProcess** pvThis, wxEvtHandler* parent,
                                   int id, int index, long pid)
{
#if defined(__WXMAC__)
    return new PtyRunProcessTracker(reinterpret_cast<PipedProcess**>(pvThis),
                                    parent, id, index, pid);
#elif defined(__WXMSW__)
    return new WinRunProcessTracker(reinterpret_cast<PipedProcess**>(pvThis),
                                    parent, id, index, pid);
#else
    wxUnusedVar(pvThis);
    wxUnusedVar(parent);
    wxUnusedVar(id);
    wxUnusedVar(index);
    wxUnusedVar(pid);
    return nullptr;
#endif
}

#if defined(__WXMAC__) || defined(__WXMSW__)
void BindPanelHooks(void (*clear)(),
                    void (*append)(std::uint64_t, const wxString&),
                    void (*show)(),
                    void (*setGen)(std::uint64_t),
                    void (*armInputFocus)(),
                    void (*cancelInputFocus)(),
                    void (*focusNow)())
{
    g_clearScrollback = clear;
    g_appendOutput = append;
    g_showPanel = show;
    g_setActiveGen = setGen;
    g_armInputFocus = armInputFocus;
    g_cancelInputFocus = cancelInputFocus;
    g_focusNow = focusNow;
}

bool SendPanelInput(const void* data, size_t len)
{
#if defined(__WXMAC__)
    return g_session && g_session->SendInput(data, len);
#elif defined(__WXMSW__)
    if (!g_winActive || !g_winSession)
        return false;
    uint32_t exitCode = 0;
    if (g_winSession->WaitForExit(0, exitCode))
        return false;
    return g_winSession->SendInput(data, len);
#else
    wxUnusedVar(data);
    wxUnusedVar(len);
    return false;
#endif
}

bool ResizeSession(unsigned rows, unsigned cols)
{
#if defined(__WXMAC__)
    return g_session && g_session->Resize(rows, cols);
#elif defined(__WXMSW__)
    if (!g_winActive || !g_winSession)
        return false;
    return g_winSession->Resize(rows, cols);
#else
    wxUnusedVar(rows);
    wxUnusedVar(cols);
    return false;
#endif
}

#if defined(__WXMAC__)
unsigned char GetVIntrByte()
{
    if (!g_session || g_session->SlaveFd() < 0)
        return 0x03;
    termios t{};
    if (tcgetattr(g_session->SlaveFd(), &t) != 0)
        return 0x03;
    return static_cast<unsigned char>(t.c_cc[VINTR]);
}

unsigned char GetVEofByte()
{
    if (!g_session || g_session->SlaveFd() < 0)
        return 0x04;
    termios t{};
    if (tcgetattr(g_session->SlaveFd(), &t) != 0)
        return 0x04;
    return static_cast<unsigned char>(t.c_cc[VEOF]);
}
#endif // __WXMAC__

#endif

#if defined(__WXMSW__)
void QuerySessionCoordinatorState(SessionCoordinatorState& out)
{
    out.sessionReserved = (g_winSession != nullptr);
    out.active = g_winActive;
    out.isDebug = g_winIsDebug;
    out.currentGeneration = g_winCurrentGeneration;
}

namespace
{
int ExpectState(const SessionCoordinatorState& st,
                bool reserved,
                bool active,
                bool isDebug,
                std::uint64_t generation)
{
    if (st.sessionReserved != reserved)
        return 10;
    if (st.active != active)
        return 11;
    if (st.isDebug != isDebug)
        return 12;
    if (st.currentGeneration != generation)
        return 13;
    return 0;
}

int FailUnlessNoChildTransport()
{
    uint32_t exitCode = 0;
    if (!g_winSession)
        return 20;
    if (g_winSession->WaitForExit(0, exitCode))
        return 21;
    const char probe = 'x';
    if (SendPanelInput(&probe, 1))
        return 22;
    return 0;
}
} // namespace

int RunCoordinatorLifecycleSelfTest()
{
    SessionCoordinatorState st{};
    wxString tty;

    AbortDebugSession();
    EndDebugSession();
    AbortRunSession();
    EndRunSession();

    QuerySessionCoordinatorState(st);
    if (int rc = ExpectState(st, false, false, false, 0))
        return rc;

    if (!BeginDebugSession(tty))
        return 1;
    if (!tty.empty())
        return 2;

    const std::uint64_t gen1 = g_winCurrentGeneration;

    QuerySessionCoordinatorState(st);
    if (int rc = ExpectState(st, true, false, true, gen1))
        return rc;

    /* Inactive reservation is superseded (orphan recovery), not rejected. */
    if (!BeginDebugSession(tty))
        return 3;
    const std::uint64_t gen2 = g_winCurrentGeneration;
    if (gen2 != gen1 + 1)
        return 31;

    ActivateDebugSession();

    QuerySessionCoordinatorState(st);
    if (int rc = ExpectState(st, true, true, true, gen2))
        return rc;

    if (int rc = FailUnlessNoChildTransport())
        return rc;

    if (!IsRunSessionActive())
        return 4;

    EndDebugSession();

    QuerySessionCoordinatorState(st);
    if (int rc = ExpectState(st, false, false, false, 0))
        return rc;

  {
    AbortDebugSession();
    EndDebugSession();
  }

    if (!BeginDebugSession(tty))
        return 5;
    const std::uint64_t gen3 = g_winCurrentGeneration;
    if (gen3 != gen2 + 1)
        return 6;

    AbortDebugSession();

    QuerySessionCoordinatorState(st);
    if (int rc = ExpectState(st, false, false, false, 0))
        return rc;

    if (!BeginRunSession())
        return 7;

    QuerySessionCoordinatorState(st);
    if (int rc = ExpectState(st, true, false, false, gen3 + 1))
        return rc;

    EndRunSession();

    QuerySessionCoordinatorState(st);
    if (int rc = ExpectState(st, false, false, false, 0))
        return rc;

    return 0;
}
#endif // __WXMSW__

} // namespace ProgramConsole
