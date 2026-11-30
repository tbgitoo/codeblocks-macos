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

// Forward declarations to keep the contract lightweight and stable for SDK consumers.
class cbProject;
class ProjectBuildTarget;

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

    /// Execute the Runner-owned Run request.
    virtual cbRunnerRunResult Run(cbProject* project, ProjectBuildTarget* target) = 0;
};

#endif // CB_RUNNER_H

