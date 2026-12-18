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

bool AvrFirmwareRunner::ProjectHasAvrUploadFqbn(const cbProject* project)
{
    const TiXmlNode* extNode = project ? project->GetExtensionsNode() : nullptr;
    if (!extNode)
        return false;

    const TiXmlElement* extElem = extNode->ToElement();
    if (!extElem)
        return false;

    const TiXmlElement* avrNode = extElem->FirstChildElement("avr");
    if (!avrNode)
        return false;

    const TiXmlElement* uploadNode = avrNode->FirstChildElement("upload");
    if (!uploadNode)
        return false;

    const char* fqbn = uploadNode->Attribute("fqbn");
    return fqbn && fqbn[0];
}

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
    if (!ProjectTargetsAvrFirmware(project))
        return false;
    // Upload-enabled projects are handled by AvrFirmwareUploadRunner (arduino plugin).
    return !AvrFirmwareRunner::ProjectHasAvrUploadFqbn(project);
}

void AvrFirmwareRunner::LogMacAvrUploadUnavailable(cbRunnerLog* log)
{
    const wxString message =
        _("This AVR project is configured for firmware upload, but no upload Runner is active.\n")
        + _("Enable the Arduino plugin and configure the arduino-cli compiler profile, then build\n")
        + _("and use Run again.");

    if (log)
        log->Log(message);
}

void AvrFirmwareRunner::LogMacAvrRunBlocked(cbRunnerLog* log)
{
    const wxString message =
        _("AVR firmware cannot run as a native macOS program.\n")
        + _("The linked .elf file is built for your microcontroller, not for this Mac.\n\n")
        + _("Build still produces Intel HEX and related files under bin/<target>/.\n")
        + _("For ATmega2560 wizard projects with the Arduino plugin enabled, Run uploads the\n")
        + _("built Intel HEX when arduino-cli and a matching board are available.\n")
        + _("Other MCUs are not configured for in-IDE upload in this release.");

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