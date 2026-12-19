/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "ArduinoSerialMonitorSession.h"

#include "arduino_cli_shared.h"

#include "cbproject.h"
#include "manager.h"
#include "projectmanager.h"
#include "sdk_events.h"

#include <wx/datetime.h>
#include <wx/dir.h>
#include <wx/file.h>
#include <wx/dirdlg.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>

#include <algorithm>

#if defined(__WXMSW__)
#include "terminal_output_cleaner.h"
#include <string>
#endif

namespace
{
    const int g_arduinoMonitorTerminateEventId = wxNewId();

    /// Bytes at the end of @p data that belong to an incomplete UTF-8 code point (0–3).
    size_t Utf8IncompleteSuffixByteCount(const uint8_t* data, size_t len)
    {
        if (!data || len == 0)
            return 0;

        const size_t maxLookback = std::min(len, size_t(4));
        for (size_t i = 1; i <= maxLookback; ++i)
        {
            const uint8_t c = data[len - i];
            if ((c & 0xC0) == 0x80)
                continue;

            size_t need = 1;
            if ((c & 0xE0) == 0xC0)
                need = 2;
            else if ((c & 0xF0) == 0xE0)
                need = 3;
            else if ((c & 0xF8) == 0xF0)
                need = 4;

            const size_t have = i;
            if (have < need)
                return have;
            return 0;
        }

        return std::min(len, size_t(3));
    }
}

BEGIN_EVENT_TABLE(ArduinoSerialMonitorSession, wxEvtHandler)
    EVT_PIPEDPROCESS_TERMINATED(g_arduinoMonitorTerminateEventId, ArduinoSerialMonitorSession::OnProcessTerminated)
END_EVENT_TABLE()

ArduinoSerialMonitorSession::ArduinoSerialMonitorSession(wxWindow* uiAnchor)
    : m_uiAnchor(uiAnchor),
      m_processEventId(g_arduinoMonitorTerminateEventId)
{
    m_procHandle = new ArduinoMonitorProcess*(nullptr);
#if defined(__WXMSW__)
    m_ptyOutputCleaner = new TerminalOutputCleaner();
#endif
}

ArduinoSerialMonitorSession::~ArduinoSerialMonitorSession()
{
    Shutdown();
    delete m_procHandle;
    m_procHandle = nullptr;
#if defined(__WXMSW__)
    delete m_ptyOutputCleaner;
    m_ptyOutputCleaner = nullptr;
#endif
}

void ArduinoSerialMonitorSession::SetUiCallbacks(UiCallbacks callbacks)
{
    m_ui = std::move(callbacks);
}

void ArduinoSerialMonitorSession::SetState(ArduinoMonitorConnectionState state)
{
    m_state = state;
    if (m_ui.onState)
        m_ui.onState(state);

    const bool canSend = (state == ArduinoMonitorConnectionState::Connected);
    if (m_ui.onSendEnabled)
        m_ui.onSendEnabled(canSend);
}

void ArduinoSerialMonitorSession::RefreshPortList()
{
    m_portEntries.clear();
    const ArduinoCliResolveResult rr = ResolveConfiguredArduinoCliExecutable();
    if (!rr.ok)
    {
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(rr.error);
        return;
    }

    wxString json;
    wxString err;
    if (!ExecuteArduinoBoardList(rr.exePath, json, err))
    {
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(err);
        return;
    }

  wxString parseErr;
    if (!CollectSerialPortsFromBoardListJson(json, m_portEntries, parseErr))
    {
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(parseErr);
        return;
    }

    if (m_portEntries.empty() && m_ui.onStatusMessage)
        m_ui.onStatusMessage(_("No serial ports reported by arduino-cli board list."));
}

bool ArduinoSerialMonitorSession::Connect(const wxString& port, int baudRate)
{
    if (m_state == ArduinoMonitorConnectionState::Connecting
        || m_state == ArduinoMonitorConnectionState::Connected
        || m_state == ArduinoMonitorConnectionState::Disconnecting)
        return false;

    if (port.IsEmpty())
    {
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(_("Select a serial port."));
        return false;
    }

    const ArduinoCliResolveResult rr = ResolveConfiguredArduinoCliExecutable();
    if (!rr.ok)
    {
        SetState(ArduinoMonitorConnectionState::Error);
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(rr.error);
        return false;
    }

    m_cliExe = rr.exePath;
    m_connectedPort = port;
    m_connectedBaud = baudRate;

    if (m_ui.clearDisplay)
        m_ui.clearDisplay();
    m_utf8Pending.clear();
    m_displayCharCount = 0;
    m_lastCliError.clear();
#if defined(__WXMSW__)
    if (m_ptyOutputCleaner)
        m_ptyOutputCleaner->Reset();
#endif

    wxString cmd;
#if defined(__WXMSW__)
    const ArduinoCliResolveResult helperRr = ResolveArduinoMonitorNoEchoHelperExecutable();
    if (!helperRr.ok)
    {
        SetState(ArduinoMonitorConnectionState::Error);
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(helperRr.error);
        return false;
    }

    wxFileName cliFn(m_cliExe);
    if (!cliFn.IsAbsolute())
    {
        SetState(ArduinoMonitorConnectionState::Error);
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(_("Arduino CLI path must be absolute for the Serial Monitor helper."));
        return false;
    }

    cmd = wxString::Format(_T("\"%s\" \"%s\" \"%s\" %d"),
                           helperRr.exePath,
                           cliFn.GetFullPath(),
                           m_connectedPort,
                           m_connectedBaud);
#else
    cmd = wxString::Format(
        _T("\"%s\" monitor -p \"%s\" -c baudrate=%d -q"),
        m_cliExe,
        m_connectedPort,
        m_connectedBaud);
#endif

    SetState(ArduinoMonitorConnectionState::Connecting);
    if (m_ui.onStatusMessage)
        m_ui.onStatusMessage(_("Starting arduino-cli monitor…"));

    wxEvtHandler* const procParent = m_uiAnchor ? m_uiAnchor->GetEventHandler() : static_cast<wxEvtHandler*>(this);
    m_process = new ArduinoMonitorProcess(procParent, m_processEventId, m_procHandle);
    long pid = 0;
    if (!m_process->LaunchCommand(cmd, pid))
    {
        SetState(ArduinoMonitorConnectionState::Error);
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(_("Failed to start arduino-cli monitor."));
        delete m_process;
        m_process = nullptr;
        *m_procHandle = nullptr;
        return false;
    }

    *m_procHandle = m_process;

    // arduino-cli can exit immediately (port busy, open failure). Yield and drain stderr before Connected.
    for (int i = 0; i < 40; ++i)
    {
        PollProcess();
        wxSafeYield();
        wxMilliSleep(25);
        if (*m_procHandle == nullptr)
        {
            SetState(ArduinoMonitorConnectionState::Error);
            if (m_ui.onStatusMessage)
            {
                wxString msg = m_lastCliError;
                if (msg.empty())
                    msg = _("Monitor process exited immediately.");
                m_ui.onStatusMessage(msg);
            }
            m_process = nullptr;
            return false;
        }
    }

    // Quiet mode provides no explicit connection ACK; surviving child + open pipes is the transition.
    SetState(ArduinoMonitorConnectionState::Connected);
    if (m_ui.onStatusMessage)
        m_ui.onStatusMessage(_("Monitor running."));
    TryStartArmedRecordingAfterConnect();
    return true;
}

bool ArduinoSerialMonitorSession::IsConnectedToPort(const wxString& port) const
{
    if (port.IsEmpty())
        return false;

    if (m_state != ArduinoMonitorConnectionState::Connected
        && m_state != ArduinoMonitorConnectionState::Connecting)
        return false;

    return m_connectedPort == port;
}

void ArduinoSerialMonitorSession::DisconnectForUpload()
{
    if (m_state == ArduinoMonitorConnectionState::Disconnected
        || m_state == ArduinoMonitorConnectionState::Disconnecting)
        return;

    SetState(ArduinoMonitorConnectionState::Disconnecting);

    StopRecording(true, false);

    if (m_process)
    {
        m_process->PollStreams([this](const uint8_t* d, size_t n, bool err) { OnProcessChunk(d, n, err); });
        m_process->TerminateChild();
        m_process = nullptr;
    }
    else if (m_procHandle && *m_procHandle)
    {
        (*m_procHandle)->PollStreams([this](const uint8_t* d, size_t n, bool err) { OnProcessChunk(d, n, err); });
        (*m_procHandle)->TerminateChild();
    }

    for (int i = 0; i < 400; ++i)
    {
        PollProcess();
        wxSafeYield();
        if (!m_procHandle || *m_procHandle == nullptr)
            break;
    }

    m_utf8Pending.clear();
    m_process = nullptr;
    SetState(ArduinoMonitorConnectionState::Disconnected);
}

void ArduinoSerialMonitorSession::Disconnect()
{
    if (m_state == ArduinoMonitorConnectionState::Disconnected
        || m_state == ArduinoMonitorConnectionState::Disconnecting)
        return;

    SetState(ArduinoMonitorConnectionState::Disconnecting);

    StopRecording(true);

    if (m_process)
    {
        m_process->PollStreams([this](const uint8_t* d, size_t n, bool err) { OnProcessChunk(d, n, err); });
        m_process->TerminateChild();
        // OnTerminate deletes m_process asynchronously.
        m_process = nullptr;
    }
    else if (m_procHandle && *m_procHandle)
    {
        (*m_procHandle)->TerminateChild();
    }

    m_utf8Pending.clear();
    SetState(ArduinoMonitorConnectionState::Disconnected);
    if (m_ui.onStatusMessage)
        m_ui.onStatusMessage(_("Disconnected."));
}

void ArduinoSerialMonitorSession::Shutdown()
{
    Disconnect();
}

void ArduinoSerialMonitorSession::PollProcess()
{
    ArduinoMonitorProcess* proc = m_process;
    if (!proc && m_procHandle)
        proc = *m_procHandle;
    if (!proc)
        return;

    proc->PollStreams([this](const uint8_t* d, size_t n, bool err) { OnProcessChunk(d, n, err); });
}

void ArduinoSerialMonitorSession::OnProcessChunk(const uint8_t* data, size_t len, bool isStderr)
{
    if (isStderr)
        AppendStderrBytes(data, len);
    else
        AppendRxBytes(data, len);
}

void ArduinoSerialMonitorSession::AppendRxBytes(const uint8_t* data, size_t len)
{
    if (!data || len == 0)
        return;

#if defined(__WXMSW__)
    std::string cleanedSerial;
    if (m_ptyOutputCleaner)
    {
        cleanedSerial = m_ptyOutputCleaner->ProcessBytes(reinterpret_cast<const char*>(data), len);
        if (cleanedSerial.empty())
            return;
        data = reinterpret_cast<const uint8_t*>(cleanedSerial.data());
        len = cleanedSerial.size();
    }
#endif

    if (m_recordingActive && m_recordingFile && m_recordingFile->IsOpened())
    {
        if (m_recordingFile->Write(data, len) != len)
        {
            if (m_ui.onStatusMessage)
                m_ui.onStatusMessage(_("Recording write failed; recording stopped."));
            StopRecording(true);
        }
    }

    bool dummy = false;
    const wxString text = DecodeUtf8Incrementally(data, len, dummy);
    if (!text.empty() && m_ui.appendDisplayText)
    {
        m_displayCharCount += text.Length();
        m_ui.appendDisplayText(text);
    }
}

void ArduinoSerialMonitorSession::AppendStderrBytes(const uint8_t* data, size_t len)
{
    if (!data || len == 0)
        return;

    wxString msg = wxString::FromUTF8(reinterpret_cast<const char*>(data), len);
    if (msg.empty())
        msg = wxString(reinterpret_cast<const char*>(data), len);

    msg.Trim(false);
    if (msg.empty())
        return;

    m_lastCliError = msg;

    if (m_ui.onStatusMessage)
        m_ui.onStatusMessage(msg);
}

wxString ArduinoSerialMonitorSession::DecodeUtf8Incrementally(const uint8_t* data, size_t len, bool& /*hadBytes*/)
{
    m_utf8Pending.insert(m_utf8Pending.end(), data, data + len);

    if (m_utf8Pending.empty())
        return wxEmptyString;

    const size_t incomplete = Utf8IncompleteSuffixByteCount(m_utf8Pending.data(), m_utf8Pending.size());
    const size_t safeLen = m_utf8Pending.size() - incomplete;
    if (safeLen == 0)
        return wxEmptyString;

    wxString converted = wxString::FromUTF8(
        reinterpret_cast<const char*>(m_utf8Pending.data()), safeLen);

    m_utf8Pending.erase(m_utf8Pending.begin(), m_utf8Pending.begin() + static_cast<std::ptrdiff_t>(safeLen));
    return converted;
}

bool ArduinoSerialMonitorSession::SendText(const wxString& text, ArduinoMonitorLineEnding ending)
{
    if (m_state != ArduinoMonitorConnectionState::Connected)
        return false;

    ArduinoMonitorProcess* proc = m_process;
    if (!proc && m_procHandle)
        proc = *m_procHandle;
    if (!proc)
        return false;

    m_lineEnding = ending;

    const wxScopedCharBuffer utf8 = text.utf8_str();
    std::vector<uint8_t> payload;
    if (utf8.length() > 0)
        payload.insert(payload.end(), utf8.data(), utf8.data() + utf8.length());

    LineEndingSuffix(ending, payload);
    if (payload.empty())
        return true;

    if (!proc->WriteStdin(payload.data(), payload.size()))
    {
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(_("Failed to write to monitor stdin."));
        return false;
    }
    return true;
}

void ArduinoSerialMonitorSession::LineEndingSuffix(ArduinoMonitorLineEnding ending, std::vector<uint8_t>& out)
{
    switch (ending)
    {
        case ArduinoMonitorLineEnding::None:
            break;
        case ArduinoMonitorLineEnding::LF:
            out.push_back(0x0A);
            break;
        case ArduinoMonitorLineEnding::CR:
            out.push_back(0x0D);
            break;
        case ArduinoMonitorLineEnding::CRLF:
            out.push_back(0x0D);
            out.push_back(0x0A);
            break;
    }
}

wxString ArduinoSerialMonitorSession::LineEndingToLabel(ArduinoMonitorLineEnding ending)
{
    switch (ending)
    {
        case ArduinoMonitorLineEnding::None: return "none";
        case ArduinoMonitorLineEnding::LF: return "lf";
        case ArduinoMonitorLineEnding::CR: return "cr";
        case ArduinoMonitorLineEnding::CRLF: return "crlf";
    }
    return "crlf";
}

void ArduinoSerialMonitorSession::OnProcessTerminated(CodeBlocksEvent& event)
{
    if (event.GetEventType() != cbEVT_PIPEDPROCESS_TERMINATED)
        return;

    // Drain final chunks.
    if (m_procHandle && *m_procHandle)
    {
        (*m_procHandle)->PollStreams([this](const uint8_t* d, size_t n, bool err) { OnProcessChunk(d, n, err); });
    }

    if (!m_utf8Pending.empty() && m_ui.appendDisplayText)
    {
        wxString tail = wxString::FromUTF8(
            reinterpret_cast<const char*>(m_utf8Pending.data()), m_utf8Pending.size());
        if (!tail.empty())
            m_ui.appendDisplayText(tail);
        m_utf8Pending.clear();
    }

    StopRecording(true);

    const int status = event.GetInt();
    m_process = nullptr;

    if (m_state != ArduinoMonitorConnectionState::Disconnecting)
    {
        SetState(ArduinoMonitorConnectionState::Error);
        if (m_ui.onStatusMessage)
        {
            if (!m_lastCliError.empty())
            {
                m_ui.onStatusMessage(wxString::Format(
                    _("%s (exit status %d)"), m_lastCliError, status));
            }
            else
            {
                m_ui.onStatusMessage(wxString::Format(
                    _("Monitor process exited (status %d)."), status));
            }
        }
    }
    else
    {
        SetState(ArduinoMonitorConnectionState::Disconnected);
    }
}

void ArduinoSerialMonitorSession::ClearRecordingArm()
{
    m_recordingArmed = false;
}

bool ArduinoSerialMonitorSession::PrepareConnect(wxWindow* dialogParent, bool recordingRequested)
{
    if (!recordingRequested)
        return true;

    bool userCancelled = false;
    m_recordingArmed = true;
    if (!EnsureRecordingDirectory(dialogParent,
                                  RecordingDirectoryPromptMode::Always,
                                  userCancelled))
        return false;
    return true;
}

bool ArduinoSerialMonitorSession::ToggleRecording(bool wantOn, wxWindow* dialogParent)
{
    if (wantOn)
    {
        if (m_recordingActive)
            return true;

        if (m_state == ArduinoMonitorConnectionState::Connected)
        {
            bool userCancelled = false;
            if (!EnsureRecordingDirectory(dialogParent,
                                          RecordingDirectoryPromptMode::Always,
                                          userCancelled))
                return false;
            return StartRecordingInterval(dialogParent);
        }

        return ArmRecording();
    }

    m_recordingArmed = false;
    StopRecording(true);
    return true;
}

wxWindow* ArduinoSerialMonitorSession::RecordingDialogParent(wxWindow* dialogParent) const
{
    if (Manager* mgr = Manager::Get())
    {
        if (wxWindow* app = mgr->GetAppWindow())
            return app;
    }
    return dialogParent ? dialogParent : m_uiAnchor;
}

bool ArduinoSerialMonitorSession::ArmRecording()
{
    m_recordingArmed = true;
    PublishRecordingFolder(wxString());
    if (m_ui.onStatusMessage)
        m_ui.onStatusMessage(_("Recording enabled. Choose the folder when you connect."));
    return true;
}

cbProject* ArduinoSerialMonitorSession::ActiveProject() const
{
    ProjectManager* pm = Manager::Get() ? Manager::Get()->GetProjectManager() : nullptr;
    return pm ? pm->GetActiveProject() : nullptr;
}

wxString ArduinoSerialMonitorSession::DefaultProjectRecordingDirectory(const cbProject* project) const
{
    if (!project)
        return wxEmptyString;

    const wxString root = project->GetCommonTopLevelPath();
    if (root.IsEmpty())
        return wxEmptyString;

    return root + wxFILE_SEP_PATH + wxT("serial-logs");
}

bool ArduinoSerialMonitorSession::IsProjectRecordingLocationConfirmed(const cbProject* project) const
{
    if (!project)
        return false;

    const wxString key = project->GetFilename();
    if (key.IsEmpty() || key != m_confirmedProjectRecordingKey)
        return false;

    return !m_confirmedProjectRecordingDir.IsEmpty() && wxDirExists(m_confirmedProjectRecordingDir);
}

void ArduinoSerialMonitorSession::MarkProjectRecordingLocationConfirmed(const cbProject* project,
                                                                        const wxString& dir)
{
    if (!project || dir.IsEmpty())
        return;

    m_confirmedProjectRecordingKey = project->GetFilename();
    m_confirmedProjectRecordingDir = dir;
}

void ArduinoSerialMonitorSession::PublishRecordingFolder(const wxString& dir)
{
    if (m_ui.onRecordingFolder)
        m_ui.onRecordingFolder(dir);

    if (!dir.IsEmpty() && m_ui.onStatusMessage)
        m_ui.onStatusMessage(_("Recording folder: ") + dir);
}

wxString ArduinoSerialMonitorSession::ActiveRecordingDirectoryOrDefault() const
{
    if (!m_activeRecordingDirectory.IsEmpty() && wxDirExists(m_activeRecordingDirectory))
        return m_activeRecordingDirectory;

    if (cbProject* prj = ActiveProject())
    {
        if (IsProjectRecordingLocationConfirmed(prj))
            return m_confirmedProjectRecordingDir;

        const wxString def = DefaultProjectRecordingDirectory(prj);
        if (!def.IsEmpty())
            return def;
    }

    if (!m_standaloneRecordingRoot.IsEmpty() && wxDirExists(m_standaloneRecordingRoot))
        return m_standaloneRecordingRoot;

    return wxEmptyString;
}

bool ArduinoSerialMonitorSession::EnsureRecordingDirectory(wxWindow* dialogParent,
                                                           RecordingDirectoryPromptMode mode,
                                                           bool& userCancelled)
{
    userCancelled = false;

    cbProject* const prj = ActiveProject();
    if (mode == RecordingDirectoryPromptMode::IfUnconfirmedProject)
    {
        if (!prj || IsProjectRecordingLocationConfirmed(prj))
            return true;
    }

    wxString initialDir = ActiveRecordingDirectoryOrDefault();
    if (initialDir.IsEmpty() && prj)
        initialDir = DefaultProjectRecordingDirectory(prj);
    if (initialDir.IsEmpty() && !m_standaloneRecordingRoot.IsEmpty())
        initialDir = m_standaloneRecordingRoot;

    wxString caption;
    if (mode == RecordingDirectoryPromptMode::Always)
        caption = _("Choose folder for serial recordings");
    else if (prj)
        caption = _("Choose serial recording folder for this project");
    else
        caption = _("Choose folder for serial recordings");

    wxDirDialog dlg(RecordingDialogParent(dialogParent),
                    caption,
                    initialDir,
                    wxDD_DEFAULT_STYLE | wxDD_NEW_DIR_BUTTON);
    if (dlg.ShowModal() != wxID_OK)
    {
        userCancelled = true;
        return false;
    }

    const wxString chosen = dlg.GetPath();
    if (chosen.IsEmpty())
    {
        userCancelled = true;
        return false;
    }

    if (!wxDirExists(chosen))
    {
        if (wxMkdir(chosen, 0755) != 0 && !wxDirExists(chosen))
        {
            if (m_ui.onStatusMessage)
                m_ui.onStatusMessage(_("Failed to create recording folder."));
            return false;
        }
    }

    m_activeRecordingDirectory = chosen;
    if (!prj)
        m_standaloneRecordingRoot = chosen;

    if (prj && mode == RecordingDirectoryPromptMode::IfUnconfirmedProject)
        MarkProjectRecordingLocationConfirmed(prj, chosen);

    PublishRecordingFolder(chosen);
    return true;
}

void ArduinoSerialMonitorSession::TryStartArmedRecordingAfterConnect()
{
    if (!m_recordingArmed || m_recordingActive)
        return;

    m_recordingArmed = false;
    if (!StartRecordingInterval(m_uiAnchor))
    {
        if (m_ui.onRecordingChanged)
            m_ui.onRecordingChanged(false);
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(_("Failed to start recording after connect."));
    }
}

bool ArduinoSerialMonitorSession::StartRecordingInterval(wxWindow* dialogParent)
{
    if (m_recordingActive)
        return true;

    wxString dir = m_activeRecordingDirectory;
    if (dir.IsEmpty() || !wxDirExists(dir))
        dir = ActiveRecordingDirectoryOrDefault();

    if (dir.IsEmpty())
    {
        bool userCancelled = false;
        if (!EnsureRecordingDirectory(dialogParent,
                                      RecordingDirectoryPromptMode::Always,
                                      userCancelled))
            return false;
        dir = m_activeRecordingDirectory;
    }

    if (dir.IsEmpty())
        return false;

    if (!wxDirExists(dir))
    {
        if (wxMkdir(dir, 0755) != 0 && !wxDirExists(dir))
        {
            if (m_ui.onStatusMessage)
                m_ui.onStatusMessage(_("Failed to create recording folder."));
            return false;
        }
    }

    const wxDateTime now = wxDateTime::Now();
    const wxString stamp = now.Format(_T("%Y%m%d-%H%M%S"));
    wxString base = dir + wxFILE_SEP_PATH + wxT("serial-") + stamp;
    wxString binPath = base + wxT(".bin");
    int suffix = 0;
    while (wxFileExists(binPath))
    {
        ++suffix;
        binPath = base + wxString::Format(_T("-%d.bin"), suffix);
    }

    m_recordingFile = new wxFile();
    if (!m_recordingFile->Create(binPath, true))
    {
        delete m_recordingFile;
        m_recordingFile = nullptr;
        if (m_ui.onStatusMessage)
            m_ui.onStatusMessage(_("Failed to create recording file."));
        return false;
    }

    m_recordingFilePath = binPath;
    wxFileName sidecarFn(binPath);
    sidecarFn.SetExt(wxT("json"));
    m_sidecarFilePath = sidecarFn.GetFullPath();
    m_recordingStartIso = now.FormatISOCombined(' ');
    m_recordingActive = true;

    WriteSidecarMetadata(false);

    if (m_ui.onRecordingChanged)
        m_ui.onRecordingChanged(true);
    PublishRecordingFolder(dir);
    if (m_ui.onStatusMessage)
        m_ui.onStatusMessage(_("Recording to: ") + binPath);
    return true;
}

void ArduinoSerialMonitorSession::StopRecording(bool finalizeMetadata, bool syncRecordingUi)
{
    if (!m_recordingActive && !m_recordingFile)
        return;

    if (m_recordingFile && m_recordingFile->IsOpened())
        m_recordingFile->Close();
    delete m_recordingFile;
    m_recordingFile = nullptr;

    if (finalizeMetadata && !m_recordingFilePath.empty())
        WriteSidecarMetadata(true);

    m_recordingActive = false;
    if (syncRecordingUi && m_ui.onRecordingChanged)
        m_ui.onRecordingChanged(false);
}

wxString ArduinoSerialMonitorSession::JsonEscape(const wxString& in) const
{
    wxString out;
    out.reserve(in.length() + 8);
    for (size_t i = 0; i < in.length(); ++i)
    {
        const wxChar c = in[i];
        switch (c)
        {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c; break;
        }
    }
    return out;
}

void ArduinoSerialMonitorSession::WriteSidecarMetadata(bool finalizeEndTime)
{
    if (m_sidecarFilePath.empty())
        return;

    wxString projectTitle;
    wxString projectPath;
    wxString fqbn;

    if (ProjectManager* pm = Manager::Get()->GetProjectManager())
    {
        if (cbProject* prj = pm->GetActiveProject())
        {
            projectTitle = prj->GetTitle();
            projectPath = prj->GetFilename();
            // Optional FQBN from sketch if present is not required for standalone metadata.
        }
    }

    const wxString endIso = finalizeEndTime ? wxDateTime::Now().FormatISOCombined(' ') : wxString();

    wxString json;
    json << "{\n";
    json << "  \"recordingStart\": \"" << JsonEscape(m_recordingStartIso) << "\",\n";
    if (finalizeEndTime)
        json << "  \"recordingEnd\": \"" << JsonEscape(endIso) << "\",\n";
    json << "  \"port\": \"" << JsonEscape(m_connectedPort) << "\",\n";
    json << "  \"baud\": " << m_connectedBaud << ",\n";
    json << "  \"lineEnding\": \"" << JsonEscape(LineEndingToLabel(m_lineEnding)) << "\",\n";
    json << "  \"recordingFile\": \"" << JsonEscape(wxFileName(m_recordingFilePath).GetFullName()) << "\"";
    if (!projectTitle.empty())
        json << ",\n  \"projectTitle\": \"" << JsonEscape(projectTitle) << "\"";
    if (!projectPath.empty())
        json << ",\n  \"projectPath\": \"" << JsonEscape(projectPath) << "\"";
    json << "\n}\n";

    wxFile meta;
    if (meta.Open(m_sidecarFilePath, wxFile::write))
    {
        meta.Write(json);
        meta.Close();
    }
}