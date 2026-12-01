/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "ArduinoRunner.h"

#include <tinyxml.h>

#include "cbproject.h"
#include "manager.h"

#include "compilerfactory.h"

#include <wx/filefn.h>

namespace
{
    struct ArduinoCliResolveResult
    {
        bool ok = false;
        wxString exePath;
        wxString error;
    };

    // Mirrors Compiler::IsValid() Program C candidate order for the configured
    // compiler profile identified by compiler ID "arduino-cli".
    ArduinoCliResolveResult ResolveConfiguredArduinoCliExecutable()
    {
        ArduinoCliResolveResult out;

        Compiler* compiler = CompilerFactory::GetCompiler(_T("arduino-cli"));
        if (!compiler)
        {
            out.error = _("Arduino CLI compiler profile is unavailable.");
            return out;
        }

        const wxString programC = compiler->GetPrograms().C;
        if (programC.IsEmpty())
        {
            out.error = _("Arduino CLI Program C is not configured.");
            return out;
        }

        const wxString& masterPath = compiler->GetMasterPath();
        if (masterPath.IsEmpty())
        {
            // Compiler::IsValid() treats this case as "still initializing", but
            // a runner-resolver must map it to an actionable failure.
            out.error = _("Arduino CLI compiler master path is unavailable.");
            return out;
        }

        MacrosManager* macros = Manager::Get()->GetMacrosManager();
        if (!macros)
        {
            out.error = _("Arduino CLI macro replacement is unavailable.");
            return out;
        }

        wxString candidate;

        // Candidate 1: <master>/bin/<programC>
        candidate = masterPath + _T("/bin/") + programC;
        macros->ReplaceMacros(candidate);
        if (wxFileExists(candidate))
        {
            out.ok = true;
            out.exePath = candidate;
            return out;
        }

        // Candidate 2: <master>/<programC>
        candidate = masterPath + _T("/") + programC;
        macros->ReplaceMacros(candidate);
        if (wxFileExists(candidate))
        {
            out.ok = true;
            out.exePath = candidate;
            return out;
        }

        // Candidate 3: <each-extra-path>/<programC> in configured order.
        const wxArrayString& extraPaths = compiler->GetExtraPaths();
        for (size_t i = 0; i < extraPaths.GetCount(); ++i)
        {
            candidate = extraPaths[i] + _T("/") + programC;
            macros->ReplaceMacros(candidate);
            if (wxFileExists(candidate))
            {
                out.ok = true;
                out.exePath = candidate;
                return out;
            }
        }

        out.error = _("Configured Arduino CLI executable was not found.");
        return out;
    }
} // namespace

cbRunnerId ArduinoRunner::GetId() const
{
    // Stable lifecycle identity for RunnerManager registration/resolve.
    return "org.codeblocks.arduino.hardware";
}

wxString ArduinoRunner::GetName() const
{
    return _("Physical Arduino");
}

bool ArduinoRunner::Accepts(const cbProject* project) const
{
    if (!project)
        return false;

    const TiXmlNode* extNode = project->GetExtensionsNode();
    if (!extNode)
        return false;

    const TiXmlElement* extElem = extNode->ToElement();
    if (!extElem)
        return false;

    // Current scripted Arduino wizard marker:
    //   project.AddToExtensions(_T("arduino/managed:value=true"));
    const TiXmlElement* arduinoNode = extElem->FirstChildElement("arduino");
    if (!arduinoNode)
        return false;

    const TiXmlElement* managedNode = arduinoNode->FirstChildElement("managed");
    if (!managedNode)
        return false;

    const char* value = managedNode->Attribute("value");
    if (!value)
        return false;

    return wxString(value) == "true";
}

cbRunnerRunResult ArduinoRunner::Prepare(cbProject* project,
                                         ProjectBuildTarget* target,
                                         cbRunnerLog* log)
{
    (void)project;
    (void)target;

    // Step 4 handoff: emit a visible synchronous handoff message to the caller-owned log sink.
    if (log)
        log->Log(_("Arduino Runner: Physical Arduino"));

    // Step 5: resolve the configured arduino-cli executable (filesystem checks only; no execution).
    const ArduinoCliResolveResult rr = ResolveConfiguredArduinoCliExecutable();
    if (!rr.ok)
    {
        if (log)
            log->Log(rr.error);
        return cbRunnerRunResult::Unavailable;
    }

    // Step 5 success: emit the resolved absolute executable path via the caller-provided log sink.
    if (log)
        log->Log(_("Arduino CLI: ") + rr.exePath);

    return cbRunnerRunResult::Handled;
}

cbRunnerRunResult ArduinoRunner::Run()
{
    // Step 4 only: do not do any Arduino hardware/build/upload work yet.
    return cbRunnerRunResult::Handled;
}

