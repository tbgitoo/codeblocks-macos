/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef AVR_FIRMWARE_UPLOAD_RUNNER_H
#define AVR_FIRMWARE_UPLOAD_RUNNER_H

#ifdef __WXMAC__

#include "cbrunner.h"

#include <cstdint>

class ArduinoUploadMonitorCoordinator;
class PipedProcess;

/// Upload prebuilt Intel HEX for macOS AVR wizard projects (v4.10 M6).
class AvrFirmwareUploadRunner : public cbRunner
{
public:
    cbRunnerId GetId() const override;
    wxString GetName() const override;
    bool Accepts(const cbProject* project) const override;

    void SetUploadLogIndex(int uploadLogIndex) { m_uploadLogIndex = uploadLogIndex; }
    void SetUploadMonitorCoordinator(ArduinoUploadMonitorCoordinator* coordinator)
    {
        m_uploadCoordinator = coordinator;
    }

    bool IsUploadActive() const { return m_uploadPvThis && *m_uploadPvThis != nullptr; }

    cbRunnerRunResult Prepare(cbProject* project,
                               ProjectBuildTarget* target,
                               cbRunnerLog* log) override;
    cbRunnerRunResult Run() override;
    void OnRunnerOwnedBuildAndRunSuppressedAfterFailedBuild() override;
    ~AvrFirmwareUploadRunner() override;

private:
    bool m_hasPreparedUpload = false;
    wxString m_preparedCliExePath;
    wxString m_preparedHexPath;
    wxString m_preparedFqbn;
    wxString m_portAddress;

    PipedProcess** m_uploadPvThis = nullptr;
    int m_uploadLogIndex = -1;
    ArduinoUploadMonitorCoordinator* m_uploadCoordinator = nullptr;
    uint64_t m_activeUploadGeneration = 0;
};

#endif // __WXMAC__

#endif // AVR_FIRMWARE_UPLOAD_RUNNER_H