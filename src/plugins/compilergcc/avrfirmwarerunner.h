/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef AVR_FIRMWARE_RUNNER_H
#define AVR_FIRMWARE_RUNNER_H

#ifdef __WXMAC__

#include "cbrunner.h"

/** macOS-only Runner: AVR .elf must not execute as a host binary (v4.10 M5). */
class AvrFirmwareRunner : public cbRunner
{
public:
    cbRunnerId GetId() const override;
    wxString GetName() const override;
    bool Accepts(const cbProject* project) const override;
    cbRunnerRunResult Prepare(cbProject* project,
                               ProjectBuildTarget* target,
                               cbRunnerLog* log) override;
    cbRunnerRunResult Run() override;

    /// Shared guard for CompilerGCC when no Runner was selected.
    static bool ProjectTargetsAvrFirmware(const cbProject* project);
    static bool ProjectHasAvrUploadFqbn(const cbProject* project);
    static void LogMacAvrRunBlocked(cbRunnerLog* log);
    static void LogMacAvrUploadUnavailable(cbRunnerLog* log);
};

#endif // __WXMAC__

#endif // AVR_FIRMWARE_RUNNER_H