/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "ArduinoRunner.h"

#include <tinyxml.h>

#include "cbproject.h"
#include "manager.h"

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

    // Step 4 only: emit a visible synchronous handoff message to the caller-owned log sink.
    if (log)
        log->Log(_("Arduino Runner: Physical Arduino"));

    return cbRunnerRunResult::Handled;
}

cbRunnerRunResult ArduinoRunner::Run()
{
    // Step 4 only: do not do any Arduino hardware/build/upload work yet.
    return cbRunnerRunResult::Handled;
}

