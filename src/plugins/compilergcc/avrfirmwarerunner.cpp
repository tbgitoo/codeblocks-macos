/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#ifdef __WXMAC__

#ifndef CB_PRECOMP
    #include "cbproject.h"
    #include "compilerfactory.h"
    #include "projectbuildtarget.h"
#endif

#include <tinyxml.h>

#include "avrfirmwarerunner.h"

namespace
{
bool ExtensionNodeTrue(const cbProject* project,
                       const char* section,
                       const char* child,
                       const char* expectedValue)
{
    if (!project)
        return false;

    const TiXmlNode* extNode = project->GetExtensionsNode();
    if (!extNode)
        return false;

    const TiXmlElement* extElem = extNode->ToElement();
    if (!extElem)
        return false;

    const TiXmlElement* sectionNode = extElem->FirstChildElement(section);
    if (!sectionNode)
        return false;

    const TiXmlElement* childNode = sectionNode->FirstChildElement(child);
    if (!childNode)
        return false;

    const char* value = childNode->Attribute("value");
    if (!value)
        return false;

    return wxString(value) == expectedValue;
}

bool TargetUsesAvrGcc(const ProjectBuildTarget* target)
{
    if (!target)
        return false;
    return CompilerFactory::CompilerInheritsFrom(target->GetCompilerID(), wxT("avr-gcc"));
}
} // namespace

cbRunnerId AvrFirmwareRunner::GetId() const
{
    return wxT("org.codeblocks.avr.firmware.macos");
}

wxString AvrFirmwareRunner::GetName() const
{
    return _("AVR firmware (macOS)");
}

bool AvrFirmwareRunner::ProjectTargetsAvrFirmware(const cbProject* project)
{
    if (!project)
        return false;

    if (ExtensionNodeTrue(project, "avr", "macos_managed", "true"))
        return true;

    for (size_t i = 0; i < project->GetBuildTargetsCount(); ++i)
    {
        if (TargetUsesAvrGcc(project->GetBuildTarget(i)))
            return true;
    }

    return CompilerFactory::CompilerInheritsFrom(project->GetCompilerID(), wxT("avr-gcc"));
}

bool AvrFirmwareRunner::Accepts(const cbProject* project) const
{
    return ProjectTargetsAvrFirmware(project);
}

void AvrFirmwareRunner::LogMacAvrRunBlocked(cbRunnerLog* log)
{
    const wxString message =
        _("AVR firmware cannot run as a native macOS program.\n")
        + _("The linked .elf file is built for your microcontroller, not for this Mac.\n\n")
        + _("Build still produces Intel HEX and related files under bin/<target>/.\n")
        + _("Firmware upload from Code::Blocks is planned in a later step; use an external\n")
        + _("programmer or IDE upload flow until then.");

    if (log)
        log->Log(message);
}

cbRunnerRunResult AvrFirmwareRunner::Prepare(cbProject* project,
                                             ProjectBuildTarget* target,
                                             cbRunnerLog* log)
{
    (void)project;
    (void)target;

    if (log)
        log->Log(_("AVR Runner: ") + GetName());

    LogMacAvrRunBlocked(log);
    return cbRunnerRunResult::Handled;
}

cbRunnerRunResult AvrFirmwareRunner::Run()
{
    return cbRunnerRunResult::Handled;
}

#endif // __WXMAC__