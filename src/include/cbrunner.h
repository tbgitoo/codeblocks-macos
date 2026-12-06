/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/lgpl-3.0.html
 *
 * $Revision$
 * $Id$
 * $HeadURL$
 */

#ifndef CB_RUNNER_H
#define CB_RUNNER_H

#include <stdint.h>

#include <wx/string.h>

#include "prep.h"
#include "settings.h"

// Forward declarations to keep the contract lightweight and stable for SDK consumers.
class cbProject;
class ProjectBuildTarget;
class cbRunnerLog;

/// Stable Runner identity used for registration, unregistration, and resolution.
/// Invalid identity is an empty wxString.
///
/// Contract:
/// - Stable lifecycle identity: implementations must return the same non-empty
///   ID for the lifetime of a registered Runner instance.
/// - Namespaced to avoid collisions across independently developed plugins
///   (implementations should use stable, reverse-DNS-style identifiers).
/// - Separate from human-readable display name returned by GetName().
/// - Not user-facing text and must not be persisted into cbProject.
/// - An unloaded/reloaded Runner implementation should keep the same stable ID.
typedef wxString cbRunnerId;

/// Explicit Runner execution result, distinct from CompilerGCC's conventional Run() integer conventions.
enum class cbRunnerRunResult
{
    /// Runner handled/started the request successfully.
    Handled = 0,

    /// Runner is busy/refused for the request.
    Busy,

    /// Runner could not execute because it became unavailable/unregistered.
    Unavailable,

    /// Runner execution failed.
    Failed
};

/**
 * Generic SDK Runner contract.
 *
 * A concrete implementation is expected to be provided by a compiled plugin
 * and then registered with the generic Runner infrastructure.
 *
 * @note Runner itself is SDK infrastructure; it is not a plugin type.
 */
class DLLIMPORT cbRunner
{
public:
    virtual ~cbRunner() = default;

    /// Stable identity for registry resolution and Build-and-Run continuation.
    virtual cbRunnerId GetId() const = 0;

    /// Human-readable name; may be shown in a future Runner-selection UI.
    virtual wxString GetName() const = 0;

    /// Project-level acceptance query for this Runner.
    virtual bool Accepts(const cbProject* project) const = 0;

    /// Synchronous runner preparation / handoff phase.
    ///
    /// The supplied log pointer, if non-null, is owned by the caller and must not be
    /// retained beyond the duration of this call.
    virtual cbRunnerRunResult Prepare(cbProject* project,
                                       ProjectBuildTarget* target,
                                       cbRunnerLog* log) = 0;

    /// Execution phase; may start asynchronous work.
    ///
    /// The caller-provided Prepare() log is not available here.
    virtual cbRunnerRunResult Run() = 0;

    /// Build-and-Run was armed for this Runner but the compile step failed.
    ///
    /// Called once per cancelled continuation so the Runner can record that upload/run
    /// was intentionally skipped (e.g. in a dedicated log tab). Default is a no-op.
    virtual void OnRunnerOwnedBuildAndRunSuppressedAfterFailedBuild() {}
};

/**
 * Caller-owned log sink for synchronous runner preparation / handoff output.
 *
 * Ownership/lifetime:
 * - caller owns cbRunnerLog;
 * - pointer is non-owning and may be nullptr;
 * - Runner must not retain it after Prepare() returns.
 */
class DLLIMPORT cbRunnerLog
{
public:
    virtual ~cbRunnerLog() = default;
    virtual void Log(const wxString& message) = 0;
};

#endif // CB_RUNNER_H

