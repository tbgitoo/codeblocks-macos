/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "arduino.h"

#include <wx/menu.h>
#include "ArduinoSerialMonitorPane.h"

#include <cbplugin.h>
#include <manager.h>
#include <logmanager.h>

#include "loggers.h"

#include "runnermanager.h"

// Auto-register the plugin with PluginManager.
namespace
{
    PluginRegistrant<ArduinoPlugin> reg("Arduino");
    const int idViewArduinoSerialMonitor = wxNewId();
}

BEGIN_EVENT_TABLE(ArduinoPlugin, cbPlugin)
    EVT_MENU(idViewArduinoSerialMonitor, ArduinoPlugin::OnToggleArduinoSerialMonitor)
    EVT_UPDATE_UI(idViewArduinoSerialMonitor, ArduinoPlugin::OnUpdateArduinoSerialMonitor)
END_EVENT_TABLE()

ArduinoPlugin::ArduinoPlugin()
{
}

ArduinoPlugin::~ArduinoPlugin()
{
}

void ArduinoPlugin::OnAttach()
{
    // Create the dockable Arduino Serial Monitor pane once.
    if (!m_serialMonitorPane)
    {
        m_serialMonitorPane = new ArduinoSerialMonitorPane(Manager::Get()->GetAppWindow());

        CodeBlocksDockEvent evt(cbEVT_ADD_DOCK_WINDOW);
        evt.name = "ArduinoSerialMonitorPane";
        evt.title = _("Arduino Serial Monitor");
        evt.pWindow = m_serialMonitorPane;

        // Start hidden; user controls visibility via the View menu.
        evt.shown = false;
        evt.hideable = true;

        evt.dockSide = CodeBlocksDockEvent::dsBottom;
        evt.stretch = true;
        evt.desiredSize.Set(400, 180);
        evt.minimumSize.Set(250, 120);
        evt.floatingSize.Set(500, 300);

        Manager::Get()->ProcessEvent(evt);

        m_serialMonitorPane->SetUserDisconnectDuringUploadCallback(
            [this]() { OnSerialMonitorUserDisconnectDuringUpload(); });
    }

    // Register the dedicated "Arduino Upload" log tab.
    if (LogManager* msgMan = Manager::Get()->GetLogManager())
    {
        m_uploadLog = new TextCtrlLogger(true /* fixed pitch */);
        m_uploadLogIndex = static_cast<int>(msgMan->SetLog(m_uploadLog));
        msgMan->Slot(m_uploadLogIndex).title = _("Arduino Upload");

        CodeBlocksLogEvent evtAdd(cbEVT_ADD_LOG_WINDOW, m_uploadLog, msgMan->Slot(m_uploadLogIndex).title);
        Manager::Get()->ProcessEvent(evtAdd);

        m_runner.SetUploadLogIndex(m_uploadLogIndex);
#ifdef __WXMAC__
        m_avrUploadRunner.SetUploadLogIndex(m_uploadLogIndex);
#endif
    }

    m_runner.SetUploadMonitorCoordinator(this);
#ifdef __WXMAC__
    m_avrUploadRunner.SetUploadMonitorCoordinator(this);
#endif

    RunnerManager* runnerManager = Manager::Get()->GetRunnerManager();
    if (!runnerManager)
        return;

    m_runnerRegistered = runnerManager->RegisterRunner(&m_runner);
    if (!m_runnerRegistered && Manager::Get()->GetLogManager())
        Manager::Get()->GetLogManager()->Log(_("ArduinoRunner registration failed"));

#ifdef __WXMAC__
    m_avrUploadRunnerRegistered = runnerManager->RegisterRunner(&m_avrUploadRunner);
    if (!m_avrUploadRunnerRegistered && Manager::Get()->GetLogManager())
        Manager::Get()->GetLogManager()->Log(_("AvrFirmwareUploadRunner registration failed"));
#endif
}

void ArduinoPlugin::OnRelease(bool appShutDown)
{
    (void)appShutDown; // runner unregistration must happen even during application shutdown

    RunnerManager* runnerManager = Manager::Get()->GetRunnerManager();
    if (runnerManager && m_runnerRegistered)
    {
        const bool ok = runnerManager->UnregisterRunner(&m_runner);
        if (!ok && Manager::Get()->GetLogManager())
            Manager::Get()->GetLogManager()->Log(_("ArduinoRunner unregistration failed"));
    }

    m_runnerRegistered = false;

#ifdef __WXMAC__
    if (runnerManager && m_avrUploadRunnerRegistered)
    {
        const bool ok = runnerManager->UnregisterRunner(&m_avrUploadRunner);
        if (!ok && Manager::Get()->GetLogManager())
            Manager::Get()->GetLogManager()->Log(_("AvrFirmwareUploadRunner unregistration failed"));
    }
    m_avrUploadRunnerRegistered = false;
    m_avrUploadRunner.SetUploadMonitorCoordinator(nullptr);
#endif

    m_runner.SetUploadMonitorCoordinator(nullptr);
    m_uploadCoord = UploadCoordinationState{};

    // Do not remove the log tab while an Upload is still active; the async
    // PipedProcess event handler will still append output until terminated.
    if (m_uploadLog && !m_runner.IsUploadActive()
#ifdef __WXMAC__
        && !m_avrUploadRunner.IsUploadActive()
#endif
        )
    {
        CodeBlocksLogEvent evtRemove(cbEVT_REMOVE_LOG_WINDOW, m_uploadLog);
        Manager::Get()->ProcessEvent(evtRemove);
    }

    m_runner.SetUploadLogIndex(-1);
    m_uploadLog = nullptr;
    m_uploadLogIndex = -1;

    // Remove and destroy the Serial Monitor dock pane exactly once.
    if (m_serialMonitorPane)
    {
        m_serialMonitorPane->ShutdownSession();

        CodeBlocksDockEvent evt(cbEVT_REMOVE_DOCK_WINDOW);
        evt.pWindow = m_serialMonitorPane;
        Manager::Get()->ProcessEvent(evt);

        m_serialMonitorPane->Destroy();
        m_serialMonitorPane = nullptr;
    }
}

void ArduinoPlugin::BuildMenu(wxMenuBar* menuBar)
{
    if (!menuBar)
        return;

    const int idx = menuBar->FindMenu(_("&View"));
    if (idx == wxNOT_FOUND)
        return;

    wxMenu* const viewMenu = menuBar->GetMenu(idx);
    if (!viewMenu)
        return;

    // Add the check item; visibility is handled via dock show/hide events.
    viewMenu->AppendCheckItem(idViewArduinoSerialMonitor, _("&Arduino Serial Monitor"),
                               _("Toggle the Arduino Serial Monitor pane"));
}

void ArduinoPlugin::OnToggleArduinoSerialMonitor(wxCommandEvent& event)
{
    if (!m_serialMonitorPane)
        return;

    const bool wantShown = event.IsChecked();
    CodeBlocksDockEvent evt(wantShown ? cbEVT_SHOW_DOCK_WINDOW : cbEVT_HIDE_DOCK_WINDOW);
    evt.pWindow = m_serialMonitorPane;
    Manager::Get()->ProcessEvent(evt);
}

void ArduinoPlugin::OnUpdateArduinoSerialMonitor(wxUpdateUIEvent& event)
{
    event.Enable(true);
    const bool isVis = m_serialMonitorPane && IsWindowReallyShown(m_serialMonitorPane);
    event.Check(isVis);
}

void ArduinoPlugin::ShowSerialMonitorPane()
{
    if (!m_serialMonitorPane)
        return;

    CodeBlocksDockEvent evt(cbEVT_SHOW_DOCK_WINDOW);
    evt.pWindow = m_serialMonitorPane;
    Manager::Get()->ProcessEvent(evt);
}

bool ArduinoPlugin::PrepareUploadReleaseMonitor(const wxString& uploadPort, uint64_t& outGeneration)
{
    outGeneration = 0;
    if (uploadPort.IsEmpty())
        return true;

    if (Manager::IsAppShuttingDown())
        return false;

    const uint64_t generation = ++m_uploadCoordNextGeneration;
    outGeneration = generation;

    m_uploadCoord.generation = generation;
    m_uploadCoord.uploadPort = uploadPort;
    m_uploadCoord.pre = UploadMonitorPreState::MonitorDisconnected;
    m_uploadCoord.recordingIntent = false;
    m_uploadCoord.suppressPostUploadReconnect = false;

    if (!m_serialMonitorPane)
        return true;

    if (m_serialMonitorPane->IsConnectedToPort(uploadPort))
    {
        m_uploadCoord.pre = UploadMonitorPreState::MonitorSamePortReleased;
        m_uploadCoord.recordingIntent = m_serialMonitorPane->GetRecordingIntent();
        m_serialMonitorPane->DisconnectForUpload();

        if (m_serialMonitorPane->IsConnectedToPort(uploadPort))
            return false;
        return true;
    }

    if (m_serialMonitorPane->IsMonitoring())
        m_uploadCoord.pre = UploadMonitorPreState::MonitorOtherPort;

    return true;
}

void ArduinoPlugin::OnSerialMonitorUserDisconnectDuringUpload()
{
    if (m_uploadCoord.generation == 0)
        return;
    if (!m_runner.IsUploadActive())
        return;

    m_uploadCoord.suppressPostUploadReconnect = true;
}

void ArduinoPlugin::RestoreMonitorAfterFailedUpload(uint64_t generation)
{
    if (generation == 0 || generation != m_uploadCoord.generation)
        return;
    if (Manager::IsAppShuttingDown() || !m_serialMonitorPane)
        return;
    if (m_uploadCoord.suppressPostUploadReconnect)
        return;

    const wxString port = m_uploadCoord.uploadPort;
    const bool recordingIntent = m_uploadCoord.recordingIntent;

    if (m_uploadCoord.pre == UploadMonitorPreState::MonitorSamePortReleased)
    {
        if (!m_serialMonitorPane->ConnectToPortWithRecording(port, recordingIntent)
            && Manager::Get()->GetLogManager())
        {
            Manager::Get()->GetLogManager()->Log(
                _("Arduino Serial Monitor: failed to reconnect after upload failure."));
        }
    }

    m_uploadCoord = UploadCoordinationState{};
}

void ArduinoPlugin::CompleteSuccessfulUpload(uint64_t generation, const wxString& uploadPort)
{
    if (generation == 0 || generation != m_uploadCoord.generation)
        return;
    if (Manager::IsAppShuttingDown())
        return;

    const UploadCoordinationState coord = m_uploadCoord;
    m_uploadCoord = UploadCoordinationState{};

    if (!m_serialMonitorPane)
        return;

    ShowSerialMonitorPane();

    if (coord.suppressPostUploadReconnect)
        return;

    if (coord.pre == UploadMonitorPreState::MonitorOtherPort)
        return;

    if (uploadPort.IsEmpty())
        return;

    bool resumeRecording = false;
    if (coord.pre == UploadMonitorPreState::MonitorSamePortReleased)
        resumeRecording = coord.recordingIntent;
    else if (coord.pre == UploadMonitorPreState::MonitorDisconnected)
        resumeRecording = m_serialMonitorPane->GetRecordingIntent();

    if (!m_serialMonitorPane->ConnectToPortWithRecording(uploadPort, resumeRecording)
        && Manager::Get()->GetLogManager())
    {
        Manager::Get()->GetLogManager()->Log(
            _("Arduino Serial Monitor: upload succeeded but reconnect failed (port may be busy)."));
    }
}

void ArduinoPlugin::OnUploadLaunchFailed(uint64_t generation)
{
    RestoreMonitorAfterFailedUpload(generation);
}

void ArduinoPlugin::OnUploadFinished(int exitStatus, const wxString& uploadPort, uint64_t generation)
{
    if (generation == 0 || generation != m_uploadCoord.generation)
        return;

    if (exitStatus == 0)
        CompleteSuccessfulUpload(generation, uploadPort);
    else
        RestoreMonitorAfterFailedUpload(generation);
}

