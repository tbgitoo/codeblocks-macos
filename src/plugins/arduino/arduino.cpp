/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "arduino.h"

#include <cbplugin.h>
#include <manager.h>
#include <logmanager.h>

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
}

