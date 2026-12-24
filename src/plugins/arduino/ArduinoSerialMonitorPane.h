/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_SERIAL_MONITOR_PANE_H
#define ARDUINO_SERIAL_MONITOR_PANE_H

#include "ArduinoSerialMonitorSession.h"

#include <functional>

#include <wx/panel.h>

class wxButton;
class wxChoice;
class wxCheckBox;
class wxStaticText;
class wxTextCtrl;

/// Dockable Arduino Serial Monitor UI (extends Step 12A pane shell).
class ArduinoSerialMonitorPane : public wxPanel
{
public:
    explicit ArduinoSerialMonitorPane(wxWindow* parent);
    ~ArduinoSerialMonitorPane() override;

    void ShutdownSession();

    bool IsMonitoring() const;
    bool IsConnectedToPort(const wxString& port) const;
    void DisconnectForUpload();
    bool ConnectToPort(const wxString& portAddress);
    bool ConnectToPortWithRecording(const wxString& portAddress, bool resumeRecording);
    bool GetRecordingIntent() const;
    int SelectedBaudRate() const;
    void SetUserDisconnectDuringUploadCallback(std::function<void()> callback);

private:
    void BuildUi();
    void BindSessionCallbacks();
    void UpdateConnectionUi();
    void UpdateRecordingFolderDisplay(const wxString& folder);
    bool PrepareAndConnect(const wxString& port, int baud, bool recordingRequested);
    void RefreshPortChoices();
    ArduinoMonitorLineEnding SelectedLineEnding() const;

    void OnRefreshPorts(wxCommandEvent& event);
    void OnConnect(wxCommandEvent& event);
    void OnDisconnect(wxCommandEvent& event);
    void OnSend(wxCommandEvent& event);
    void OnRecordingToggle(wxCommandEvent& event);
    void OnIdle(wxIdleEvent& event);

    ArduinoSerialMonitorSession m_session;

    wxChoice* m_portChoice = nullptr;
    wxChoice* m_baudChoice = nullptr;
    wxButton* m_refreshBtn = nullptr;
    wxButton* m_connectBtn = nullptr;
    wxButton* m_disconnectBtn = nullptr;
    wxStaticText* m_statusText = nullptr;
    wxStaticText* m_recordingFolderText = nullptr;
    wxTextCtrl* m_receiveText = nullptr;
    wxTextCtrl* m_sendText = nullptr;
    wxChoice* m_lineEndingChoice = nullptr;
    wxButton* m_sendBtn = nullptr;
    wxCheckBox* m_recordCheck = nullptr;

    std::function<void()> m_userDisconnectDuringUpload;

    bool m_needsInitialPortRefresh = true;

    static constexpr size_t kDisplayCharLimit = 1048576;

    DECLARE_EVENT_TABLE()
};

#endif // ARDUINO_SERIAL_MONITOR_PANE_H