/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "ArduinoMonitorProcess.h"

#include "manager.h"
#include "sdk_events.h"

#include <wx/app.h>

#if defined(__WXMSW__)
#include "terminal_session.h"
#endif

namespace
{
    int idArduinoMonitorPollTimer = wxNewId();
#if defined(__WXMSW__)
    int idArduinoMonitorExitPollTimer = wxNewId();
#endif
}

BEGIN_EVENT_TABLE(ArduinoMonitorProcess, wxProcess)
    EVT_TIMER(idArduinoMonitorPollTimer, ArduinoMonitorProcess::OnTimer)
#if defined(__WXMSW__)
    EVT_TIMER(idArduinoMonitorExitPollTimer, ArduinoMonitorProcess::OnExitPollTimer)
#endif
END_EVENT_TABLE()

ArduinoMonitorProcess::ArduinoMonitorProcess(wxEvtHandler* parent,
                                             int terminateEventId,
                                             ArduinoMonitorProcess** pvThis)
    : wxProcess(parent, terminateEventId),
      m_parent(parent),
      m_terminateEventId(terminateEventId),
      m_pvThis(pvThis)
{
#if !defined(__WXMSW__)
    Redirect();
#endif
    m_pollTimer.SetOwner(this, idArduinoMonitorPollTimer);
#if defined(__WXMSW__)
    m_exitPollTimer.SetOwner(this, idArduinoMonitorExitPollTimer);
#endif
}

ArduinoMonitorProcess::~ArduinoMonitorProcess()
{
    if (m_pollTimer.IsRunning())
        m_pollTimer.Stop();
#if defined(__WXMSW__)
    if (m_exitPollTimer.IsRunning())
        m_exitPollTimer.Stop();
    if (m_terminalSession)
    {
        TerminalSessionFactory::DestroyTerminalSession(m_terminalSession);
        m_terminalSession = nullptr;
    }
#endif

    if (Manager::IsAppShuttingDown())
    {
        m_nextHandler = nullptr;
        m_previousHandler = nullptr;
    }
}

bool ArduinoMonitorProcess::LaunchCommand(const wxString& cmd, long& outPid)
{
    m_stopping = false;
#if defined(__WXMSW__)
    m_exitCompleted = false;
    {
        std::lock_guard<std::mutex> lk(m_chunkMu);
        m_pendingChunks.clear();
    }

    m_terminalSession = TerminalSessionFactory::CreateTerminalSession();
    if (!m_terminalSession)
        return false;

    if (!m_terminalSession->CreateAndLaunch(cmd, wxEmptyString, &ConPtyOutputCallback, this))
    {
        TerminalSessionFactory::DestroyTerminalSession(m_terminalSession);
        m_terminalSession = nullptr;
        return false;
    }

    outPid = 1;
    m_pid = outPid;
    m_exitPollTimer.Start(100);
    m_pollTimer.Start(50);
    return true;
#else
    int flags = wxEXEC_ASYNC;
    outPid = wxExecute(cmd, flags, this);
    m_pid = outPid;
    if (outPid > 0)
        m_pollTimer.Start(50);
    return outPid > 0;
#endif
}

bool ArduinoMonitorProcess::WriteStdin(const void* data, size_t len)
{
    if (!data || len == 0)
        return true;

#if defined(__WXMSW__)
    if (!m_terminalSession || m_stopping)
        return false;
    return m_terminalSession->SendInput(data, len);
#else
    wxOutputStream* out = GetOutputStream();
    if (!out || !out->IsOk())
        return false;

    size_t written = 0;
    while (written < len)
    {
        out->Write(static_cast<const char*>(data) + written, len - written);
        const size_t nw = out->LastWrite();
        if (nw == 0)
            return false;
        written += nw;
    }
    return true;
#endif
}

void ArduinoMonitorProcess::CloseStdin()
{
#if defined(__WXMSW__)
    return;
#else
    wxOutputStream* out = GetOutputStream();
    if (out)
        out->Close();
#endif
}

void ArduinoMonitorProcess::PollStreams(const ByteChunkCallback& onChunk)
{
    if (m_stopping || !onChunk)
        return;

#if defined(__WXMSW__)
    std::deque<PendingChunk> chunks;
    {
        std::lock_guard<std::mutex> lk(m_chunkMu);
        chunks.swap(m_pendingChunks);
    }
    for (const PendingChunk& chunk : chunks)
    {
        if (!chunk.data.empty())
            onChunk(chunk.data.data(), chunk.data.size(), chunk.isStderr);
    }
    return;
#else
    auto streamHasData = [&](wxInputStream* in, bool isStderr) -> bool
    {
        if (!in || !in->IsOk())
            return false;
#if defined(__WXMSW__)
        return isStderr ? IsErrorAvailable() : IsInputAvailable();
#else
        return in->CanRead();
#endif
    };

    auto drain = [&](wxInputStream* in, bool isStderr)
    {
        if (!in || !in->IsOk())
            return;

        char buf[4096];
        for (;;)
        {
            if (!streamHasData(in, isStderr))
                break;

            in->Read(buf, sizeof(buf));
            const size_t n = in->LastRead();
            if (n == 0)
                break;
            onChunk(reinterpret_cast<const uint8_t*>(buf), n, isStderr);
        }
    };

    drain(GetErrorStream(), true);
    drain(GetInputStream(), false);
#endif
}

void ArduinoMonitorProcess::TerminateChild()
{
    m_stopping = true;
    if (m_pollTimer.IsRunning())
        m_pollTimer.Stop();
#if defined(__WXMSW__)
    if (m_exitPollTimer.IsRunning())
        m_exitPollTimer.Stop();
#endif

    CloseStdin();

#if defined(__WXMSW__)
    if (!m_exitCompleted)
    {
        int status = 1;
        if (m_terminalSession)
        {
            m_terminalSession->Close();
            uint32_t exitCode = 1;
            (void)m_terminalSession->WaitForExit(5000, exitCode);
            status = static_cast<int>(exitCode);
            TerminalSessionFactory::DestroyTerminalSession(m_terminalSession);
            m_terminalSession = nullptr;
        }
        m_exitCompleted = true;
        m_pid = 0;

        if (wxTheApp)
        {
            wxTheApp->CallAfter([this, status]()
            {
                OnTerminate(0, status);
            });
        }
    }
#else
    if (m_pid > 0)
    {
        wxKillError err = wxProcess::Kill(m_pid, wxSIGTERM, wxKILL_CHILDREN);
        if (err != wxKILL_OK && err != wxKILL_NO_PROCESS)
            (void)wxProcess::Kill(m_pid, wxSIGKILL, wxKILL_CHILDREN);
    }
#endif
}

bool ArduinoMonitorProcess::IsRunning() const
{
#if defined(__WXMSW__)
    return m_terminalSession != nullptr && !m_stopping && !m_exitCompleted;
#else
    return m_pid > 0 && !m_stopping;
#endif
}

void ArduinoMonitorProcess::OnTerminate(int pid, int status)
{
    (void)pid;
    m_stopping = true;
    if (m_pollTimer.IsRunning())
        m_pollTimer.Stop();

    if (m_parent && !Manager::IsAppShuttingDown())
    {
        CodeBlocksEvent event(cbEVT_PIPEDPROCESS_TERMINATED, m_terminateEventId);
        event.SetInt(status);
        wxPostEvent(m_parent, event);
    }

    if (m_pvThis)
        *m_pvThis = nullptr;
    m_pid = 0;
    delete this;
}

void ArduinoMonitorProcess::OnTimer(wxTimerEvent& /*event*/)
{
    if (!Manager::IsAppShuttingDown())
        wxWakeUpIdle();
}

#if defined(__WXMSW__)
void ArduinoMonitorProcess::ConPtyOutputCallback(void* callbackContext,
                                                   const void* data,
                                                   size_t len)
{
    auto* self = static_cast<ArduinoMonitorProcess*>(callbackContext);
    if (!self || self->m_stopping || !data || len == 0)
        return;

    PendingChunk chunk;
    chunk.data.assign(static_cast<const uint8_t*>(data),
                      static_cast<const uint8_t*>(data) + len);
    chunk.isStderr = false;

    std::lock_guard<std::mutex> lk(self->m_chunkMu);
    self->m_pendingChunks.push_back(std::move(chunk));
}

void ArduinoMonitorProcess::OnExitPollTimer(wxTimerEvent& /*event*/)
{
    if (m_exitCompleted || !m_terminalSession)
        return;

    uint32_t exitCode = 0;
    if (!m_terminalSession->WaitForExit(0, exitCode))
        return;

    m_exitCompleted = true;
    if (m_exitPollTimer.IsRunning())
        m_exitPollTimer.Stop();
    if (m_pollTimer.IsRunning())
        m_pollTimer.Stop();

    m_stopping = true;
    TerminalSessionFactory::DestroyTerminalSession(m_terminalSession);
    m_terminalSession = nullptr;
    m_pid = 0;

    OnTerminate(0, static_cast<int>(exitCode));
}
#endif