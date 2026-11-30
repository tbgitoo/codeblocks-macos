/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/lgpl-3.0.html
 *
 * $Revision$
 * $Id$
 * $HeadURL$
 */

#ifndef CB_RUNNER_MANAGER_H
#define CB_RUNNER_MANAGER_H

#include <map>
#include <set>
#include <vector>

#include "prep.h"
#include "manager.h"

#include "cbrunner.h"

class cbProject;

/**
 * Generic SDK-owned registry for concrete cbRunner implementations.
 *
 * CompilerGCC and other routing layers consume this registry in later steps.
 */
class DLLIMPORT RunnerManager : public Mgr<RunnerManager>
{
private:
    RunnerManager();
    ~RunnerManager() override;

    friend class Mgr<RunnerManager>;
    friend class Manager;

    typedef std::map<cbRunnerId, cbRunner*> RunnerMap;
    typedef std::set<cbRunner*> RunnerPtrSet;

    RunnerMap m_runners;
    RunnerPtrSet m_registeredRunners;

public:
    /// Register a concrete Runner. Returns false for null runners, invalid IDs, or duplicate IDs.
    bool RegisterRunner(cbRunner* runner);

    /// Unregister a concrete Runner. Returns false if the runner is unknown.
    bool UnregisterRunner(cbRunner* runner);

    /// Resolve a currently registered Runner by stable identity. Returns nullptr if unavailable.
    cbRunner* ResolveRunner(cbRunnerId id) const;

    /// Query accepting Runners for the given project. If project is null, returns an empty list.
    std::vector<cbRunnerId> GetAcceptingRunnerIds(const cbProject* project) const;
};

#endif // CB_RUNNER_MANAGER_H

