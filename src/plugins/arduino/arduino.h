/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_PLUGIN_H
#define ARDUINO_PLUGIN_H

#include "cbplugin.h"

#include "ArduinoRunner.h"
#include "ArduinoUploadMonitorCoordinator.h"

#ifdef __WXMAC__
#include "AvrFirmwareUploadRunner.h"
#endif

#include <cstdint>

class ArduinoSerialMonitorPane;
class TextCtrlLogger;

class ArduinoPlugin : public cbPlugin, public ArduinoUploadMonitorCoordinator
{
public:
    ArduinoPlugin();
    ~ArduinoPlugin() override;

    int GetConfigurationPriority() const override { return 0; }
    int GetConfigurationGroup() const override { return cgUnknown; }

    void OnAttach() override;
    void OnRelease(bool appShutDown) override;
    void BuildMenu(wxMenuBar* menuBar) override;

    bool PrepareUploadReleaseMonitor(const wxString& uploadPort, uint64_t& outGeneration) override;
    void OnUploadLaunchFailed(uint64_t generation) override;
    void OnUploadFinished(int exitStatus, const wxString& uploadPort, uint64_t generation) override;

private:
    enum class UploadMonitorPreState
    {
        None,
        MonitorDisconnected,
        MonitorOtherPort,
        MonitorSamePortReleased
    };

    struct UploadCoordinationState
    {
        uint64_t generation = 0;
        wxString uploadPort;
        UploadMonitorPreState pre = UploadMonitorPreState::None;
        bool recordingIntent = false;
        bool suppressPostUploadReconnect = false;
    };

    void ShowSerialMonitorPane();
    void RestoreMonitorAfterFailedUpload(uint64_t generation);
    void CompleteSuccessfulUpload(uint64_t generation, const wxString& uploadPort);
    void OnSerialMonitorUserDisconnectDuringUpload();

    UploadCoordinationState m_uploadCoord;
    uint64_t m_uploadCoordNextGeneration = 0;
    ArduinoRunner m_runner;
    bool m_runnerRegistered = false;

#ifdef __WXMAC__
    AvrFirmwareUploadRunner m_avrUploadRunner;
    bool m_avrUploadRunnerRegistered = false;
#endif

    // Dedicated tab under "Logs & others" for asynchronous Arduino Upload output.
    TextCtrlLogger* m_uploadLog = nullptr;
    int m_uploadLogIndex = -1;

    // Dockable Arduino Serial Monitor pane (Step 12A+).
    ArduinoSerialMonitorPane* m_serialMonitorPane = nullptr;

    void OnUpdateArduinoSerialMonitor(wxUpdateUIEvent& event);
    void OnToggleArduinoSerialMonitor(wxCommandEvent& event);

    DECLARE_EVENT_TABLE();
};

#endif // ARDUINO_PLUGIN_H

