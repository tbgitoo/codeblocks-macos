/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_RUNNER_H
#define ARDUINO_RUNNER_H

#include "cbrunner.h"

#include <cstdint>

class ArduinoUploadMonitorCoordinator;
class cbProject;
class ProjectBuildTarget;
class PipedProcess;

/// Production Runner for Arduino projects.
///
/// Step 4 only: Run() is logging-only and returns cbRunnerRunResult::Handled.
class ArduinoRunner : public cbRunner
{
public:
    cbRunnerId GetId() const override;
    wxString GetName() const override;
    bool Accepts(const cbProject* project) const override;
    bool IsUploadActive() const { return m_uploadPvThis && *m_uploadPvThis != nullptr; }
    void SetUploadLogIndex(int uploadLogIndex) { m_uploadLogIndex = uploadLogIndex; }
    void SetUploadMonitorCoordinator(ArduinoUploadMonitorCoordinator* coordinator)
    {
        m_uploadCoordinator = coordinator;
    }
    cbRunnerRunResult Prepare(cbProject* project,
                               ProjectBuildTarget* target,
                               cbRunnerLog* log) override;
    cbRunnerRunResult Run() override;
    void OnRunnerOwnedBuildAndRunSuppressedAfterFailedBuild() override;
    ~ArduinoRunner() override;

private:
    // Step 6 resolver output (runtime-only state; persisted later by Step 7+ if needed).
    bool m_hasResolvedHardware = false;
    wxString m_defaultFqbn;         // sketch.yaml identity (project build identity)
    wxString m_selectedFqbn;       // matching_boards[].fqbn
    wxString m_selectedBoardName; // matching_boards[].name (may be empty)
    wxString m_portAddress;       // detected_ports[].port.address (runtime-only)

    // Step 7A prepared Upload state (Runner-owned; consumed in Step 7B Run()).
    bool m_hasPreparedUpload = false;
    wxString m_preparedArduinoCliExePath; // resolved absolute arduino-cli executable path
    wxString m_preparedArtifactDir;       // absolute path to the project's build/ directory

    // Step 7B: one Upload at a time.
    // We keep only a handle to a process pointer stored in heap memory, so
    // PipedProcess' pvThis assignment remains valid even if the Runner is released.
    PipedProcess** m_uploadPvThis = nullptr;

    // Step 7C: log forwarding destination (owned by Code::Blocks log infrastructure).
    // Non-negative index means the Upload log is registered and safe to append to.
    int m_uploadLogIndex = -1;

    ArduinoUploadMonitorCoordinator* m_uploadCoordinator = nullptr;
    uint64_t m_activeUploadGeneration = 0;
};

#endif // ARDUINO_RUNNER_H

