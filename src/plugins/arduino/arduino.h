/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_PLUGIN_H
#define ARDUINO_PLUGIN_H

#include "cbplugin.h"

#include "ArduinoRunner.h"

class ArduinoPlugin : public cbPlugin
{
public:
    ArduinoPlugin();
    ~ArduinoPlugin() override;

    int GetConfigurationPriority() const override { return 0; }
    int GetConfigurationGroup() const override { return cgUnknown; }

    void OnAttach() override;
    void OnRelease(bool appShutDown) override;

private:
    ArduinoRunner m_runner;
    bool m_runnerRegistered = false;
};

#endif // ARDUINO_PLUGIN_H

