/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_UPLOAD_MONITOR_COORDINATOR_H
#define ARDUINO_UPLOAD_MONITOR_COORDINATOR_H

#include <cstdint>

#include <wx/string.h>

/// Private Arduino-plugin seam between Runner upload lifecycle and Serial Monitor (M7).
class ArduinoUploadMonitorCoordinator
{
public:
    virtual ~ArduinoUploadMonitorCoordinator() = default;

    /// Called after upload port is known, immediately before arduino-cli upload starts.
    /// Releases monitor on the same port when connected; returns false only on fatal release failure.
    virtual bool PrepareUploadReleaseMonitor(const wxString& uploadPort, uint64_t& outGeneration) = 0;

    /// Upload subprocess failed to start after monitor coordination.
    virtual void OnUploadLaunchFailed(uint64_t generation) = 0;

    /// Upload subprocess finished (use exit status 0 for success).
    virtual void OnUploadFinished(int exitStatus, const wxString& uploadPort, uint64_t generation) = 0;
};

#endif // ARDUINO_UPLOAD_MONITOR_COORDINATOR_H