/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "arduino.h"

#include <cbplugin.h>
#include <manager.h>
#include <logmanager.h>

#include "loggers.h"

#include "runnermanager.h"

// Auto-register the plugin with PluginManager.
namespace
{
    PluginRegistrant<ArduinoPlugin> reg("Arduino");
}

ArduinoPlugin::ArduinoPlugin()
{
}

ArduinoPlugin::~ArduinoPlugin()
{
}

void ArduinoPlugin::OnAttach()
{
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
}

