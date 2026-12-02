/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "arduino.h"

#include <wx/menu.h>
#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/sizer.h>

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
    // Create the inert dockable Arduino Serial Monitor pane once.
    if (!m_serialMonitorPane)
    {
        m_serialMonitorPane = new wxPanel(Manager::Get()->GetAppWindow(), wxID_ANY);

        wxBoxSizer* const sizer = new wxBoxSizer(wxVERTICAL);
        wxStaticText* const placeholder = new wxStaticText(m_serialMonitorPane, wxID_ANY, _("Not connected"));

        sizer->AddStretchSpacer(1);
        sizer->Add(placeholder, 0, wxALIGN_CENTER_HORIZONTAL | wxALIGN_CENTER_VERTICAL);
        sizer->AddStretchSpacer(1);

        m_serialMonitorPane->SetSizer(sizer);
        m_serialMonitorPane->Layout();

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
    }

    RunnerManager* runnerManager = Manager::Get()->GetRunnerManager();
    if (!runnerManager)
        return;

    m_runnerRegistered = runnerManager->RegisterRunner(&m_runner);
    if (!m_runnerRegistered && Manager::Get()->GetLogManager())
        Manager::Get()->GetLogManager()->Log(_("ArduinoRunner registration failed"));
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

    // Do not remove the log tab while an Upload is still active; the async
    // PipedProcess event handler will still append output until terminated.
    if (m_uploadLog && !m_runner.IsUploadActive())
    {
        CodeBlocksLogEvent evtRemove(cbEVT_REMOVE_LOG_WINDOW, m_uploadLog);
        Manager::Get()->ProcessEvent(evtRemove);
    }

    m_runner.SetUploadLogIndex(-1);
    m_uploadLog = nullptr;
    m_uploadLogIndex = -1;

    // Remove and destroy the inert Serial Monitor dock pane exactly once.
    if (m_serialMonitorPane)
    {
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
                               _("Toggle the Arduino Serial Monitor pane (inert placeholder for now)"));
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

