/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef ARDUINO_RUNNER_H
#define ARDUINO_RUNNER_H

#include "cbrunner.h"

class cbProject;
class ProjectBuildTarget;

/// Production Runner for Arduino projects.
///
/// Step 4 only: Run() is logging-only and returns cbRunnerRunResult::Handled.
class ArduinoRunner : public cbRunner
{
public:
    cbRunnerId GetId() const override;
    wxString GetName() const override;
    bool Accepts(const cbProject* project) const override;
    cbRunnerRunResult Prepare(cbProject* project,
                               ProjectBuildTarget* target,
                               cbRunnerLog* log) override;
    cbRunnerRunResult Run() override;
};

#endif // ARDUINO_RUNNER_H

