/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_MONITOR_PROCESS_H
#define ARDUINO_MONITOR_PROCESS_H

#include <wx/process.h>
#include <wx/timer.h>

#include <functional>
#include <vector>

/// Long-lived arduino-cli monitor child with raw byte pipe I/O (not line-buffered).
class ArduinoMonitorProcess : public wxProcess
{
public:
    using ByteChunkCallback = std::function<void(const uint8_t* data, size_t len, bool isStderr)>;

    ArduinoMonitorProcess(wxEvtHandler* parent,
                          int terminateEventId,
                          ArduinoMonitorProcess** pvThis);
    ~ArduinoMonitorProcess() override;

    bool LaunchCommand(const wxString& cmd, long& outPid);
    bool WriteStdin(const void* data, size_t len);
    void CloseStdin();
    void PollStreams(const ByteChunkCallback& onChunk);
    void TerminateChild();
    bool IsRunning() const;
    long GetChildPid() const { return m_pid; }

protected:
    void OnTerminate(int pid, int status) override;
    void OnTimer(wxTimerEvent& event);

private:
    wxEvtHandler* m_parent = nullptr;
    int m_terminateEventId = wxID_NONE;
    ArduinoMonitorProcess** m_pvThis = nullptr;
    long m_pid = 0;
    bool m_stopping = false;
    wxTimer m_pollTimer;

    DECLARE_EVENT_TABLE()
};

#endif // ARDUINO_MONITOR_PROCESS_H