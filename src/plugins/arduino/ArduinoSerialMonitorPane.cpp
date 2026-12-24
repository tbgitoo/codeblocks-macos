/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "ArduinoSerialMonitorPane.h"

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/clntdata.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

namespace
{
    wxString PortAddressFromChoice(wxChoice* choice, unsigned index)
    {
        if (!choice || index >= choice->GetCount())
            return wxEmptyString;
        if (wxStringClientData* cd =
                dynamic_cast<wxStringClientData*>(choice->GetClientObject(index)))
            return cd->GetData();
        return wxEmptyString;
    }

    wxString ConnectionStateLabel(ArduinoMonitorConnectionState state)
    {
        switch (state)
        {
            case ArduinoMonitorConnectionState::Disconnected: return _("Disconnected");
            case ArduinoMonitorConnectionState::Connecting: return _("Connecting…");
            case ArduinoMonitorConnectionState::Connected: return _("Connected");
            case ArduinoMonitorConnectionState::Disconnecting: return _("Disconnecting…");
            case ArduinoMonitorConnectionState::Error: return _("Error");
        }
        return _("Unknown");
    }
}

namespace
{
    const int idRefreshPorts = wxID_HIGHEST + 1;
    const int idConnect = wxID_HIGHEST + 2;
    const int idDisconnect = wxID_HIGHEST + 3;
    const int idSend = wxID_HIGHEST + 4;
    const int idRecord = wxID_HIGHEST + 5;
}

BEGIN_EVENT_TABLE(ArduinoSerialMonitorPane, wxPanel)
    EVT_BUTTON(idRefreshPorts, ArduinoSerialMonitorPane::OnRefreshPorts)
    EVT_BUTTON(idConnect, ArduinoSerialMonitorPane::OnConnect)
    EVT_BUTTON(idDisconnect, ArduinoSerialMonitorPane::OnDisconnect)
    EVT_BUTTON(idSend, ArduinoSerialMonitorPane::OnSend)
    EVT_CHECKBOX(idRecord, ArduinoSerialMonitorPane::OnRecordingToggle)
    EVT_IDLE(ArduinoSerialMonitorPane::OnIdle)
END_EVENT_TABLE()

ArduinoSerialMonitorPane::ArduinoSerialMonitorPane(wxWindow* parent)
    : wxPanel(parent, wxID_ANY),
      m_session(this)
{
    PushEventHandler(&m_session);
    BuildUi();
    BindSessionCallbacks();
    UpdateConnectionUi();
}

ArduinoSerialMonitorPane::~ArduinoSerialMonitorPane()
{
    ShutdownSession();
    RemoveEventHandler(&m_session);
}

void ArduinoSerialMonitorPane::ShutdownSession()
{
    m_session.Shutdown();
}

bool ArduinoSerialMonitorPane::IsMonitoring() const
{
    const ArduinoMonitorConnectionState st = m_session.GetState();
    return st == ArduinoMonitorConnectionState::Connected
           || st == ArduinoMonitorConnectionState::Connecting;
}

bool ArduinoSerialMonitorPane::IsConnectedToPort(const wxString& port) const
{
    return m_session.IsConnectedToPort(port);
}

void ArduinoSerialMonitorPane::DisconnectForUpload()
{
    m_session.DisconnectForUpload();
}

bool ArduinoSerialMonitorPane::GetRecordingIntent() const
{
    return m_session.IsRecording() || m_session.IsRecordingArmed()
           || (m_recordCheck && m_recordCheck->GetValue());
}

int ArduinoSerialMonitorPane::SelectedBaudRate() const
{
    long baud = 9600;
    if (m_baudChoice && m_baudChoice->GetSelection() != wxNOT_FOUND)
        m_baudChoice->GetStringSelection().ToLong(&baud);
    return static_cast<int>(baud);
}

void ArduinoSerialMonitorPane::SetUserDisconnectDuringUploadCallback(std::function<void()> callback)
{
    m_userDisconnectDuringUpload = std::move(callback);
}

bool ArduinoSerialMonitorPane::ConnectToPort(const wxString& portAddress)
{
    return ConnectToPortWithRecording(portAddress, false);
}

bool ArduinoSerialMonitorPane::PrepareAndConnect(const wxString& port, int baud, bool recordingRequested)
{
    if (!m_session.PrepareConnect(this, recordingRequested))
    {
        if (recordingRequested && m_recordCheck)
            m_recordCheck->SetValue(false);
        m_session.ClearRecordingArm();
        return false;
    }

    return m_session.Connect(port, baud);
}

bool ArduinoSerialMonitorPane::ConnectToPortWithRecording(const wxString& portAddress, bool resumeRecording)
{
    if (portAddress.IsEmpty())
        return false;

    if (m_session.IsConnectedToPort(portAddress))
    {
        if (resumeRecording && !m_session.IsRecording())
        {
            if (!m_session.ToggleRecording(true, this))
                return false;
        }
        return true;
    }

    if (m_session.GetState() != ArduinoMonitorConnectionState::Disconnected
        && m_session.GetState() != ArduinoMonitorConnectionState::Error)
        return false;

    m_session.RefreshPortList();
    RefreshPortChoices();

    if (m_portChoice)
    {
        int match = wxNOT_FOUND;
        for (unsigned i = 0; i < m_portChoice->GetCount(); ++i)
        {
            if (PortAddressFromChoice(m_portChoice, i) == portAddress)
            {
                match = static_cast<int>(i);
                break;
            }
        }
        if (match != wxNOT_FOUND)
            m_portChoice->SetSelection(match);
    }

    const bool recordingRequested =
        resumeRecording || (m_recordCheck && m_recordCheck->GetValue());

    return PrepareAndConnect(portAddress, SelectedBaudRate(), recordingRequested);
}

void ArduinoSerialMonitorPane::BuildUi()
{
    wxBoxSizer* const root = new wxBoxSizer(wxVERTICAL);

    wxBoxSizer* const top = new wxBoxSizer(wxHORIZONTAL);
    top->Add(new wxStaticText(this, wxID_ANY, _("Port:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    m_portChoice = new wxChoice(this, wxID_ANY);
    top->Add(m_portChoice, 1, wxRIGHT, 8);

    top->Add(new wxStaticText(this, wxID_ANY, _("Baud:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    m_baudChoice = new wxChoice(this, wxID_ANY);
    static const int bauds[] = {9600, 19200, 38400, 57600, 115200};
    for (int b : bauds)
        m_baudChoice->Append(wxString::Format("%d", b));
    m_baudChoice->SetSelection(0);
    top->Add(m_baudChoice, 0, wxRIGHT, 8);

    m_refreshBtn = new wxButton(this, idRefreshPorts, _("Refresh"));
    m_connectBtn = new wxButton(this, idConnect, _("Connect"));
    m_disconnectBtn = new wxButton(this, idDisconnect, _("Disconnect"));
    top->Add(m_refreshBtn, 0, wxRIGHT, 4);
    top->Add(m_connectBtn, 0, wxRIGHT, 4);
    top->Add(m_disconnectBtn, 0);

    m_statusText = new wxStaticText(this, wxID_ANY, _("Disconnected"));
    m_recordingFolderText = new wxStaticText(this, wxID_ANY, _("Recordings: -"));
    m_recordingFolderText->Wrap(600);
    m_receiveText = new wxTextCtrl(this, wxID_ANY, wxEmptyString,
                                   wxDefaultPosition, wxDefaultSize,
                                   wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
    m_receiveText->SetFont(wxFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));

    wxBoxSizer* const sendRow = new wxBoxSizer(wxHORIZONTAL);
    sendRow->Add(new wxStaticText(this, wxID_ANY, _("Send:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    m_sendText = new wxTextCtrl(this, wxID_ANY);
    sendRow->Add(m_sendText, 1, wxRIGHT, 8);

    m_lineEndingChoice = new wxChoice(this, wxID_ANY);
    m_lineEndingChoice->Append(_("None"));
    m_lineEndingChoice->Append(_("LF"));
    m_lineEndingChoice->Append(_("CR"));
    m_lineEndingChoice->Append(_("CRLF"));
    m_lineEndingChoice->SetSelection(3);
    sendRow->Add(m_lineEndingChoice, 0, wxRIGHT, 8);
    m_sendBtn = new wxButton(this, idSend, _("Send"));
    sendRow->Add(m_sendBtn, 0, wxRIGHT, 8);
    m_recordCheck = new wxCheckBox(this, idRecord, _("Record incoming"));
    sendRow->Add(m_recordCheck, 0);

    root->Add(top, 0, wxEXPAND | wxALL, 6);
    root->Add(m_statusText, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    root->Add(m_recordingFolderText, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    root->Add(m_receiveText, 1, wxEXPAND | wxLEFT | wxRIGHT, 6);
    root->Add(sendRow, 0, wxEXPAND | wxALL, 6);
    SetSizer(root);
}

void ArduinoSerialMonitorPane::BindSessionCallbacks()
{
    ArduinoSerialMonitorSession::UiCallbacks cb;
    cb.onState = [this](ArduinoMonitorConnectionState st)
    {
        if (!this->GetHandle())
            return;
        m_statusText->SetLabel(_("Status: ") + ConnectionStateLabel(st));
        UpdateConnectionUi();
    };
    cb.onStatusMessage = [this](const wxString& msg)
    {
        if (!this->GetHandle())
            return;
        m_statusText->SetLabel(msg);
    };
    cb.appendDisplayText = [this](const wxString& text)
    {
        if (!m_receiveText)
            return;
        m_receiveText->AppendText(text);
        const long pos = m_receiveText->GetLastPosition();
        if (static_cast<size_t>(pos) > kDisplayCharLimit)
        {
            const wxString val = m_receiveText->GetValue();
            const long trimFrom = static_cast<long>(val.Length()) - static_cast<long>(kDisplayCharLimit);
            m_receiveText->ChangeValue(val.Mid(trimFrom < 0 ? 0 : trimFrom));
        }
    };
    cb.clearDisplay = [this]()
    {
        if (m_receiveText)
            m_receiveText->Clear();
    };
    cb.onRecordingChanged = [this](bool recording)
    {
        if (m_recordCheck)
            m_recordCheck->SetValue(recording);
    };
    cb.onRecordingFolder = [this](const wxString& folder) { UpdateRecordingFolderDisplay(folder); };
    cb.onSendEnabled = [this](bool canSend)
    {
        if (m_sendBtn)
            m_sendBtn->Enable(canSend);
        if (m_sendText)
            m_sendText->Enable(canSend);
        if (m_lineEndingChoice)
            m_lineEndingChoice->Enable(canSend);
    };
    m_session.SetUiCallbacks(std::move(cb));
}

void ArduinoSerialMonitorPane::UpdateRecordingFolderDisplay(const wxString& folder)
{
    if (!m_recordingFolderText)
        return;

    if (folder.IsEmpty())
    {
        if (m_session.IsRecordingArmed() || (m_recordCheck && m_recordCheck->GetValue()))
            m_recordingFolderText->SetLabel(_("Recordings: (choose folder when you connect)"));
        else
            m_recordingFolderText->SetLabel(_("Recordings: -"));
        m_recordingFolderText->UnsetToolTip();
        return;
    }

    m_recordingFolderText->SetLabel(_("Recordings: ") + folder);
    m_recordingFolderText->SetToolTip(folder);
}

void ArduinoSerialMonitorPane::UpdateConnectionUi()
{
    const ArduinoMonitorConnectionState st = m_session.GetState();
    const bool connected = (st == ArduinoMonitorConnectionState::Connected);
    const bool busy = (st == ArduinoMonitorConnectionState::Connecting
                       || st == ArduinoMonitorConnectionState::Disconnecting);

    if (m_connectBtn)
        m_connectBtn->Enable(!connected && !busy);
    if (m_disconnectBtn)
        m_disconnectBtn->Enable(connected || busy);
    if (m_portChoice)
        m_portChoice->Enable(!connected && !busy);
    if (m_baudChoice)
        m_baudChoice->Enable(!connected && !busy);
    if (m_refreshBtn)
        m_refreshBtn->Enable(!connected && !busy);
}

void ArduinoSerialMonitorPane::RefreshPortChoices()
{
    if (!m_portChoice)
        return;

    wxString previousAddress;
    const int prevSel = m_portChoice->GetSelection();
    if (prevSel != wxNOT_FOUND)
        previousAddress = PortAddressFromChoice(m_portChoice, static_cast<unsigned>(prevSel));

    m_portChoice->Clear();
    for (const ArduinoBoardListPortEntry& entry : m_session.GetPortEntries())
    {
        wxString display = entry.address;
        if (!entry.boardName.IsEmpty())
            display += wxString(" - ") + entry.boardName;
        m_portChoice->Append(display, new wxStringClientData(entry.address));
    }

    int sel = wxNOT_FOUND;
    if (!previousAddress.IsEmpty())
    {
        for (unsigned i = 0; i < m_portChoice->GetCount(); ++i)
        {
            if (PortAddressFromChoice(m_portChoice, i) == previousAddress)
            {
                sel = static_cast<int>(i);
                break;
            }
        }
    }
    if (sel == wxNOT_FOUND && m_portChoice->GetCount() > 0)
        sel = 0;
    if (sel != wxNOT_FOUND)
        m_portChoice->SetSelection(sel);
}

ArduinoMonitorLineEnding ArduinoSerialMonitorPane::SelectedLineEnding() const
{
    switch (m_lineEndingChoice ? m_lineEndingChoice->GetSelection() : 3)
    {
        case 0: return ArduinoMonitorLineEnding::None;
        case 1: return ArduinoMonitorLineEnding::LF;
        case 2: return ArduinoMonitorLineEnding::CR;
        default: return ArduinoMonitorLineEnding::CRLF;
    }
}

void ArduinoSerialMonitorPane::OnRefreshPorts(wxCommandEvent& /*event*/)
{
    m_session.RefreshPortList();
    RefreshPortChoices();
}

void ArduinoSerialMonitorPane::OnConnect(wxCommandEvent& /*event*/)
{
    if (!m_portChoice || m_portChoice->GetSelection() == wxNOT_FOUND)
        return;

    const int sel = m_portChoice->GetSelection();
    wxString port = PortAddressFromChoice(m_portChoice, static_cast<unsigned>(sel));
    if (port.IsEmpty())
        port = m_portChoice->GetStringSelection();
    long baud = 9600;
    if (m_baudChoice && m_baudChoice->GetSelection() != wxNOT_FOUND)
        m_baudChoice->GetStringSelection().ToLong(&baud);

    const bool recordingRequested = m_recordCheck && m_recordCheck->GetValue();
    if (!PrepareAndConnect(port, static_cast<int>(baud), recordingRequested))
        return;
}

void ArduinoSerialMonitorPane::OnDisconnect(wxCommandEvent& /*event*/)
{
    if (m_userDisconnectDuringUpload)
        m_userDisconnectDuringUpload();
    m_session.Disconnect();
}

void ArduinoSerialMonitorPane::OnSend(wxCommandEvent& /*event*/)
{
    if (!m_sendText)
        return;
    m_session.SendText(m_sendText->GetValue(), SelectedLineEnding());
}

void ArduinoSerialMonitorPane::OnRecordingToggle(wxCommandEvent& event)
{
    const bool want = event.IsChecked();
    if (!m_session.ToggleRecording(want, this))
        m_recordCheck->SetValue(m_session.IsRecording() || m_session.IsRecordingArmed());
    else if (want && !m_session.IsRecording())
        UpdateRecordingFolderDisplay(wxEmptyString);
}

void ArduinoSerialMonitorPane::OnIdle(wxIdleEvent& event)
{
    if (m_needsInitialPortRefresh)
    {
        m_session.RefreshPortList();
        RefreshPortChoices();
        m_needsInitialPortRefresh = false;
    }

    m_session.PollProcess();
    event.Skip();
}