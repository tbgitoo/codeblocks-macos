/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "ArduinoMonitorProcess.h"

#include "manager.h"
#include "sdk_events.h"

#include <wx/app.h>

namespace
{
    int idArduinoMonitorPollTimer = wxNewId();
}

BEGIN_EVENT_TABLE(ArduinoMonitorProcess, wxProcess)
    EVT_TIMER(idArduinoMonitorPollTimer, ArduinoMonitorProcess::OnTimer)
END_EVENT_TABLE()

ArduinoMonitorProcess::ArduinoMonitorProcess(wxEvtHandler* parent,
                                             int terminateEventId,
                                             ArduinoMonitorProcess** pvThis)
    : wxProcess(parent, terminateEventId),
      m_parent(parent),
      m_terminateEventId(terminateEventId),
      m_pvThis(pvThis)
{
    Redirect();
    m_pollTimer.SetOwner(this, idArduinoMonitorPollTimer);
}

ArduinoMonitorProcess::~ArduinoMonitorProcess()
{
    if (m_pollTimer.IsRunning())
        m_pollTimer.Stop();

    if (Manager::IsAppShuttingDown())
    {
        m_nextHandler = nullptr;
        m_previousHandler = nullptr;
    }
}

bool ArduinoMonitorProcess::LaunchCommand(const wxString& cmd, long& outPid)
{
    m_stopping = false;
    outPid = wxExecute(cmd, wxEXEC_ASYNC, this);
    m_pid = outPid;
    if (outPid > 0)
        m_pollTimer.Start(50);
    return outPid > 0;
}

bool ArduinoMonitorProcess::WriteStdin(const void* data, size_t len)
{
    if (!data || len == 0)
        return true;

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
}

void ArduinoMonitorProcess::CloseStdin()
{
    wxOutputStream* out = GetOutputStream();
    if (out)
        out->Close();
}

void ArduinoMonitorProcess::PollStreams(const ByteChunkCallback& onChunk)
{
    if (m_stopping || !onChunk)
        return;

    auto drain = [&](wxInputStream* in, bool isStderr)
    {
        if (!in || !in->IsOk())
            return;

        char buf[4096];
        while (in->CanRead())
        {
            in->Read(buf, sizeof(buf));
            const size_t n = in->LastRead();
            if (n == 0)
                break;
            onChunk(reinterpret_cast<const uint8_t*>(buf), n, isStderr);
        }
    };

    drain(GetErrorStream(), true);
    drain(GetInputStream(), false);
}

void ArduinoMonitorProcess::TerminateChild()
{
    m_stopping = true;
    if (m_pollTimer.IsRunning())
        m_pollTimer.Stop();

    CloseStdin();

    if (m_pid > 0)
    {
        wxKillError err = wxProcess::Kill(m_pid, wxSIGTERM, wxKILL_CHILDREN);
        if (err != wxKILL_OK && err != wxKILL_NO_PROCESS)
            (void)wxProcess::Kill(m_pid, wxSIGKILL, wxKILL_CHILDREN);
    }
}

bool ArduinoMonitorProcess::IsRunning() const
{
    return m_pid > 0 && !m_stopping;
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