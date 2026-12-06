/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_SERIAL_MONITOR_SESSION_H
#define ARDUINO_SERIAL_MONITOR_SESSION_H

#include "ArduinoMonitorProcess.h"
#include "arduino_cli_shared.h"

#include <functional>
#include <vector>

#include <wx/file.h>
#include <wx/string.h>

#if defined(__WXMSW__)
class TerminalOutputCleaner;
#endif

class CodeBlocksEvent;
class cbProject;

class wxEvtHandler;
class wxWindow;

enum class ArduinoMonitorConnectionState
{
    Disconnected,
    Connecting,
    Connected,
    Disconnecting,
    Error
};

enum class ArduinoMonitorLineEnding
{
    None,
    LF,
    CR,
    CRLF
};

/// Plugin-owned monitor subprocess session (M2–M6).
class ArduinoSerialMonitorSession : public wxEvtHandler
{
public:
    struct UiCallbacks
    {
        std::function<void(ArduinoMonitorConnectionState)> onState;
        std::function<void(const wxString&)> onStatusMessage;
        std::function<void(const wxString&)> appendDisplayText;
        std::function<void()> clearDisplay;
        std::function<void(bool recording)> onRecordingChanged;
        std::function<void(const wxString&)> onRecordingFolder;
        std::function<void(bool canSend)> onSendEnabled;
    };

    explicit ArduinoSerialMonitorSession(wxWindow* uiAnchor);
    ~ArduinoSerialMonitorSession() override;

    void SetUiCallbacks(UiCallbacks callbacks);

    ArduinoMonitorConnectionState GetState() const { return m_state; }
    bool IsRecording() const { return m_recordingActive; }
    bool IsRecordingArmed() const { return m_recordingArmed; }
    wxString GetConnectedPort() const { return m_connectedPort; }
    int GetConnectedBaud() const { return m_connectedBaud; }
    bool IsConnectedToPort(const wxString& port) const;

    void RefreshPortList();
    const std::vector<ArduinoBoardListPortEntry>& GetPortEntries() const { return m_portEntries; }

    /// Choose recording folder when needed; call before Connect when recording is enabled.
    bool PrepareConnect(wxWindow* dialogParent, bool recordingRequested);
    void ClearRecordingArm();

    bool Connect(const wxString& port, int baudRate);
    void Disconnect();
    /// Upload coordination: finalize recording, terminate monitor, wait for child exit.
    void DisconnectForUpload();
    bool SendText(const wxString& text, ArduinoMonitorLineEnding ending);

    bool ToggleRecording(bool wantOn, wxWindow* dialogParent);
    void StopRecording(bool finalizeMetadata, bool syncRecordingUi = true);

    void PollProcess();
    void Shutdown();

private:
    enum class RecordingDirectoryPromptMode
    {
        IfUnconfirmedProject,
        Always
    };

    void SetState(ArduinoMonitorConnectionState state);
    void OnProcessChunk(const uint8_t* data, size_t len, bool isStderr);
    void OnProcessTerminated(CodeBlocksEvent& event);
    void AppendRxBytes(const uint8_t* data, size_t len);
    void AppendStderrBytes(const uint8_t* data, size_t len);
    wxString DecodeUtf8Incrementally(const uint8_t* data, size_t len, bool& hadBytes);
    bool ArmRecording();
    bool StartRecordingInterval(wxWindow* dialogParent);
    void TryStartArmedRecordingAfterConnect();
    wxWindow* RecordingDialogParent(wxWindow* dialogParent) const;
    cbProject* ActiveProject() const;
    wxString DefaultProjectRecordingDirectory(const cbProject* project) const;
    bool IsProjectRecordingLocationConfirmed(const cbProject* project) const;
    void MarkProjectRecordingLocationConfirmed(const cbProject* project, const wxString& dir);
    bool EnsureRecordingDirectory(wxWindow* dialogParent,
                                  RecordingDirectoryPromptMode mode,
                                  bool& userCancelled);
    void PublishRecordingFolder(const wxString& dir);
    wxString ActiveRecordingDirectoryOrDefault() const;
    wxString JsonEscape(const wxString& in) const;
    void WriteSidecarMetadata(bool finalizeEndTime);
    static wxString LineEndingToLabel(ArduinoMonitorLineEnding ending);
    static void LineEndingSuffix(ArduinoMonitorLineEnding ending, std::vector<uint8_t>& out);

    wxWindow* m_uiAnchor = nullptr;
    UiCallbacks m_ui;

    ArduinoMonitorConnectionState m_state = ArduinoMonitorConnectionState::Disconnected;
    std::vector<ArduinoBoardListPortEntry> m_portEntries;
    wxString m_cliExe;
    wxString m_connectedPort;
    int m_connectedBaud = 9600;
    ArduinoMonitorLineEnding m_lineEnding = ArduinoMonitorLineEnding::CRLF;

    ArduinoMonitorProcess** m_procHandle = nullptr;
    ArduinoMonitorProcess* m_process = nullptr;
    int m_processEventId = wxID_NONE;

    std::vector<uint8_t> m_utf8Pending;
    size_t m_displayCharCount = 0;
    static constexpr size_t kDisplayCharLimit = 1048576;

    bool m_recordingActive = false;
    bool m_recordingArmed = false;
    wxString m_activeRecordingDirectory;
    wxString m_standaloneRecordingRoot;
    wxString m_confirmedProjectRecordingKey;
    wxString m_confirmedProjectRecordingDir;
    wxString m_recordingFilePath;
    wxString m_sidecarFilePath;
    wxString m_recordingStartIso;
    wxFile* m_recordingFile = nullptr;

    wxString m_lastCliError;

#if defined(__WXMSW__)
    TerminalOutputCleaner* m_ptyOutputCleaner = nullptr;
#endif

    DECLARE_EVENT_TABLE()
};

#endif // ARDUINO_SERIAL_MONITOR_SESSION_H