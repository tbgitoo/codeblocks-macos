/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/lgpl-3.0.html
 *
 * $Revision$
 * $Id$
 * $HeadURL$
 */

#include "sdk_precomp.h"

#include <algorithm>
#include <type_traits>
#include <utility>

#include "runnermanager.h"
#include "cbproject.h"
#include "cbrunner.h"

template<> RunnerManager* Mgr<RunnerManager>::instance = nullptr;
template<> bool Mgr<RunnerManager>::isShutdown = false;

RunnerManager::RunnerManager() {}

RunnerManager::~RunnerManager() {}

namespace
{
    // Compile-time sanity checks for the Step 1 contract shapes.
    static_assert(std::is_same<cbRunnerRunResult,
                               decltype(std::declval<cbRunner&>().Prepare(nullptr, nullptr, (cbRunnerLog*)nullptr))>::value,
                  "cbRunner::Prepare must return cbRunnerRunResult");

    static_assert(std::is_same<cbRunnerRunResult,
                               decltype(std::declval<cbRunner&>().Run())>::value,
                  "cbRunner::Run must return cbRunnerRunResult");

    static_assert(std::is_same<cbRunnerId,
                               decltype(std::declval<cbRunner&>().GetId())>::value,
                  "cbRunner::GetId must return cbRunnerId");

    static_assert(std::is_same<wxString,
                               decltype(std::declval<cbRunner&>().GetName())>::value,
                  "cbRunner::GetName must return wxString");
}

bool RunnerManager::RegisterRunner(cbRunner* runner)
{
    if (!runner)
        return false;

    const cbRunnerId id = runner->GetId();
    if (id.IsEmpty())
        return false;

    // Enforce "one object, one registered identity" independently of ID immutability.
    // This prevents a single cbRunner instance from ending up under multiple stable IDs.
    if (m_registeredRunners.find(runner) != m_registeredRunners.end())
        return false;

    RunnerMap::iterator it = m_runners.find(id);
    if (it != m_runners.end())
        return false; // Duplicate stable identity.

    m_runners.insert(std::make_pair(id, runner));
    m_registeredRunners.insert(runner);
    return true;
}

bool RunnerManager::UnregisterRunner(cbRunner* runner)
{
    if (!runner)
        return false;

    const cbRunnerId id = runner->GetId();
    if (id.IsEmpty())
        return false;

    RunnerMap::iterator it = m_runners.find(id);
    if (it == m_runners.end())
        return false;

    // Identity is stable, but require pointer match to avoid removing an unrelated runner with the same ID.
    if (it->second != runner)
        return false;

    m_runners.erase(it);
    m_registeredRunners.erase(runner);
    return true;
}

cbRunner* RunnerManager::ResolveRunner(cbRunnerId id) const
{
    if (id.IsEmpty())
        return nullptr;

    RunnerMap::const_iterator it = m_runners.find(id);
    if (it == m_runners.end())
        return nullptr;

    return it->second;
}

std::vector<cbRunnerId> RunnerManager::GetAcceptingRunnerIds(const cbProject* project) const
{
    std::vector<cbRunnerId> accepting;

    if (!project)
        return accepting;

    accepting.reserve(m_runners.size());
    for (RunnerMap::const_iterator it = m_runners.begin(); it != m_runners.end(); ++it)
    {
        cbRunner* runner = it->second;
        if (runner && runner->Accepts(project))
            accepting.push_back(it->first);
    }

    // Deterministic order: RunnerMap iteration is ordered by cbRunnerId.
    return accepting;
}

