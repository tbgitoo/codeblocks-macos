/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#include "ArduinoRunner.h"

#include "ArduinoUploadMonitorCoordinator.h"

#include <tinyxml.h>

#include "cbproject.h"
#include "manager.h"
#include "logmanager.h"
#include "macrosmanager.h"

#include "compilerfactory.h"

#include <wx/filefn.h>
#include <wx/textfile.h>
#include <vector>

#include "pipedprocess.h"

namespace
{
    int idArduinoUploadProcess = wxNewId();

    // Minimal wxEvtHandler to consume PipedProcess output/events for this upload step.
    // It does not depend on ArduinoRunner lifetime.
    class ArduinoUploadEventHandler : public wxEvtHandler
    {
    public:
        ArduinoUploadEventHandler(ArduinoUploadMonitorCoordinator* coordinator,
                                  int uploadLogIndex,
                                  const wxString& uploadPort,
                                  uint64_t generation)
            : m_coordinator(coordinator),
              m_uploadLogIndex(uploadLogIndex),
              m_uploadPort(uploadPort),
              m_generation(generation)
        {
        }

        void OnArduinoUploadStdout(CodeBlocksEvent& event)
        {
            if (m_uploadLogIndex < 0)
                return;
            Manager::Get()->GetLogManager()->Log(event.GetString(), m_uploadLogIndex, Logger::info);
        }

        void OnArduinoUploadStderr(CodeBlocksEvent& event)
        {
            if (m_uploadLogIndex < 0)
                return;
            Manager::Get()->GetLogManager()->Log(event.GetString(), m_uploadLogIndex, Logger::error);
        }

        void OnArduinoUploadTerminated(CodeBlocksEvent& event)
        {
            const int status = event.GetInt();
            if (m_uploadLogIndex >= 0)
            {
                Manager::Get()->GetLogManager()->Log(
                    wxString::Format(_("=== Arduino Upload Terminated (exit status: %d) ==="), status),
                    m_uploadLogIndex,
                    Logger::info);
            }

            if (m_coordinator && !Manager::IsAppShuttingDown())
                m_coordinator->OnUploadFinished(status, m_uploadPort, m_generation);

            delete this;
        }

        DECLARE_EVENT_TABLE()

    private:
        ArduinoUploadMonitorCoordinator* m_coordinator = nullptr;
        int m_uploadLogIndex = -1;
        wxString m_uploadPort;
        uint64_t m_generation = 0;
    };

    BEGIN_EVENT_TABLE(ArduinoUploadEventHandler, wxEvtHandler)
        EVT_PIPEDPROCESS_STDOUT(idArduinoUploadProcess, ArduinoUploadEventHandler::OnArduinoUploadStdout)
        EVT_PIPEDPROCESS_STDERR(idArduinoUploadProcess, ArduinoUploadEventHandler::OnArduinoUploadStderr)
        EVT_PIPEDPROCESS_TERMINATED(idArduinoUploadProcess, ArduinoUploadEventHandler::OnArduinoUploadTerminated)
    END_EVENT_TABLE()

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

    struct ArduinoBoardCandidate
    {
        wxString fqbn;
        wxString boardName;   // matching_boards[].name
        wxString portAddress; // detected_ports[].port.address
    };

    static wxString JsonExtractQuotedStringValue(const wxString& jsonObject, const wxString& key)
    {
        const wxString needle = "\"" + key + "\"";
        const int keyAt = jsonObject.Find(needle);
        if (keyAt == -1)
            return wxEmptyString;

        const wxString afterKey = jsonObject.Mid(keyAt + needle.Length());
        const int colonRel = afterKey.Find(':');
        if (colonRel == -1)
            return wxEmptyString;

        const wxString afterColon = afterKey.Mid(colonRel + 1);
        const int firstQuoteRel = afterColon.Find('"');
        if (firstQuoteRel == -1)
            return wxEmptyString;

        const wxString afterFirstQuote = afterColon.Mid(firstQuoteRel + 1);
        const int secondQuoteRel = afterFirstQuote.Find('"');
        if (secondQuoteRel == -1)
            return wxEmptyString;

        return afterFirstQuote.Mid(0, secondQuoteRel);
    }

    static wxString JsonExtractObjectAt(const wxString& text, size_t startBraceIndex)
    {
        if (startBraceIndex >= text.Length())
            return wxEmptyString;
        if (text[startBraceIndex] != '{')
            return wxEmptyString;

        int depth = 0;
        bool inString = false;
        bool escaped = false;

        for (size_t i = startBraceIndex; i < text.Length(); ++i)
        {
            const wxChar ch = text[i];

            if (inString)
            {
                if (escaped)
                {
                    escaped = false;
                    continue;
                }
                if (ch == '\\')
                {
                    escaped = true;
                    continue;
                }
                if (ch == '"')
                    inString = false;
                continue;
            }

            if (ch == '"')
            {
                inString = true;
                continue;
            }

            if (ch == '{')
                ++depth;
            else if (ch == '}')
            {
                --depth;
                if (depth == 0)
                    return text.Mid(startBraceIndex, i - startBraceIndex + 1);
            }
        }

        return wxEmptyString;
    }

    static wxString JsonExtractArrayAt(const wxString& text, size_t startBracketIndex)
    {
        if (startBracketIndex >= text.Length())
            return wxEmptyString;
        if (text[startBracketIndex] != '[')
            return wxEmptyString;

        int depth = 0;
        bool inString = false;
        bool escaped = false;

        for (size_t i = startBracketIndex; i < text.Length(); ++i)
        {
            const wxChar ch = text[i];

            if (inString)
            {
                if (escaped)
                {
                    escaped = false;
                    continue;
                }
                if (ch == '\\')
                {
                    escaped = true;
                    continue;
                }
                if (ch == '"')
                    inString = false;
                continue;
            }

            if (ch == '"')
            {
                inString = true;
                continue;
            }

            if (ch == '[')
                ++depth;
            else if (ch == ']')
            {
                --depth;
                if (depth == 0)
                    return text.Mid(startBracketIndex, i - startBracketIndex + 1);
            }
        }

        return wxEmptyString;
    }

    static bool ReadSketchDefaultFqbn(const cbProject* project, wxString& outDefaultFqbn, wxString& errorOut)
    {
        outDefaultFqbn.clear();

        if (!project)
        {
            errorOut = _("Project is unavailable.");
            return false;
        }

        const wxString commonTop = project->GetCommonTopLevelPath();
        if (commonTop.IsEmpty())
        {
            errorOut = _("Project common top-level path is empty; cannot locate sketch.yaml.");
            return false;
        }

        const wxString sketchYaml = commonTop + wxFILE_SEP_PATH + "sketch.yaml";

        if (!wxFileExists(sketchYaml))
        {
            errorOut = _("sketch.yaml was not found; default_fqbn is required for Arduino hardware resolution.");
            return false;
        }

        wxTextFile tf;
        if (!tf.Open(sketchYaml))
        {
            errorOut = _("Failed to open sketch.yaml; cannot read default_fqbn.");
            return false;
        }

        for (size_t i = 0; i < tf.GetLineCount(); ++i)
        {
            wxString line = tf.GetLine(static_cast<int>(i));
            line = line.Strip(wxString::both);

            if (line.StartsWith("default_fqbn:"))
            {
                wxString rest = line.Mid(wxString("default_fqbn:").Length());
                rest = rest.Strip(wxString::both);

                if (rest.StartsWith("\"") && rest.EndsWith("\"") && rest.Length() >= 2)
                    rest = rest.Mid(1, rest.Length() - 2);

                outDefaultFqbn = rest;
                break;
            }
        }

        if (outDefaultFqbn.IsEmpty())
        {
            errorOut = _("sketch.yaml default_fqbn is missing or empty.");
            return false;
        }

        return true;
    }

    static bool ExecuteArduinoBoardList(const wxString& cliExePath, wxString& jsonOut, wxString& errorOut)
    {
        jsonOut.clear();
        errorOut.clear();

        const wxString cmd = "\"" + cliExePath + "\" board list --format json";

        wxArrayString output;
        wxArrayString errors;
        const int flags = wxEXEC_SYNC | wxEXEC_NOEVENTS;

        // Capture stdout/stderr split by lines. We only require stdout to contain JSON.
        (void)wxExecute(cmd, output, errors, flags);

        wxString combined;
        for (size_t i = 0; i < output.GetCount(); ++i)
        {
            combined += output[i];
            combined += "\n";
        }

        if (combined.IsEmpty())
        {
            // Only fail when we truly have no captured JSON.
            if (!errors.IsEmpty())
            {
                wxString combinedErr;
                for (size_t i = 0; i < errors.GetCount(); ++i)
                {
                    combinedErr += errors[i];
                    combinedErr += "\n";
                }
                errorOut = _("arduino-cli board list returned no output. ") + combinedErr;
            }
            else
            {
                errorOut = _("arduino-cli board list returned no output.");
            }
            return false;
        }

        jsonOut = combined;
        return true;
    }

    static bool CollectMatchingCandidatesFromBoardListJson(const wxString& json,
                                                              const wxString& defaultFqbn,
                                                              std::vector<ArduinoBoardCandidate>& outCandidates,
                                                              wxString& errorOut)
    {
        outCandidates.clear();

        if (json.IsEmpty())
        {
            errorOut = _("arduino-cli board list returned no output.");
            return false;
        }

        wxString dpArrayText;
        const wxString dpKey = "\"detected_ports\"";
        const int dpAt = json.Find(dpKey);
        if (dpAt != -1)
        {
            wxString dpRest = json.Mid(dpAt + dpKey.Length(), json.Length() - (dpAt + dpKey.Length()));
            const int dpColonAt = dpRest.Find(":");
            if (dpColonAt == -1)
            {
                errorOut = _("arduino-cli board list detected_ports has no ':' separator.");
                return false;
            }
            dpRest = dpRest.Mid(dpColonAt + 1, dpRest.Length() - (dpColonAt + 1));

            const int dpBracketRel = dpRest.Find("[");
            if (dpBracketRel == -1)
            {
                errorOut = _("arduino-cli board list detected_ports has no JSON array.");
                return false;
            }

            const size_t dpArrayStart = static_cast<size_t>(dpAt + dpKey.Length() + dpColonAt + 1 + dpBracketRel);
            dpArrayText = JsonExtractArrayAt(json, dpArrayStart);
        }
        else
        {
            // Some arduino-cli versions output a top-level JSON array.
            const int bracketAt = json.Find("[");
            if (bracketAt == -1)
            {
                errorOut = _("arduino-cli board list output does not contain detected_ports and no top-level JSON array was found.");
                return false;
            }

            dpArrayText = JsonExtractArrayAt(json, static_cast<size_t>(bracketAt));
        }

        if (dpArrayText.IsEmpty())
        {
            errorOut = _("arduino-cli board list detected_ports JSON is malformed.");
            return false;
        }

        size_t cursor = 0;
        size_t iterations = 0;
        while (cursor < dpArrayText.Length())
        {
            if ((++iterations % 10) == 0)
                Manager::Yield();

            wxString sub = dpArrayText.Mid(cursor, dpArrayText.Length() - cursor);
            const int objRel = sub.Find("{");
            if (objRel == -1)
                break;

            const size_t objStart = cursor + static_cast<size_t>(objRel);
            const wxString objText = JsonExtractObjectAt(dpArrayText, objStart);
            if (objText.IsEmpty())
                break;

            // port.address
            wxString portAddress;
            const wxString portNeedle = "\"port\"";
            const int portAt = objText.Find(portNeedle);
            if (portAt != -1)
            {
                const wxString portRest = objText.Mid(portAt + portNeedle.Length(), objText.Length() - (portAt + portNeedle.Length()));
                const int portBraceRel = portRest.Find("{");
                if (portBraceRel != -1)
                {
                    const size_t portStart = static_cast<size_t>(portAt + portNeedle.Length() + portBraceRel);
                    const wxString portObjText = JsonExtractObjectAt(objText, portStart);
                    if (!portObjText.IsEmpty())
                        portAddress = JsonExtractQuotedStringValue(portObjText, "address");
                }
            }

            if (!portAddress.IsEmpty())
            {
                // matching_boards[] scan for fqbn == defaultFqbn
                const wxString mbKey = "\"matching_boards\"";
                const int mbAt = objText.Find(mbKey);
                if (mbAt != -1)
                {
                    wxString mbRest = objText.Mid(mbAt + mbKey.Length(), objText.Length() - (mbAt + mbKey.Length()));
                    const int mbColonAt = mbRest.Find(":");
                    if (mbColonAt != -1)
                    {
                        mbRest = mbRest.Mid(mbColonAt + 1, mbRest.Length() - (mbColonAt + 1));
                        const int mbBracketRel = mbRest.Find("[");
                        if (mbBracketRel != -1)
                        {
                            const size_t mbArrayStart = static_cast<size_t>(mbAt + mbKey.Length() + mbColonAt + 1 + mbBracketRel);
                            const wxString mbArrayText = JsonExtractArrayAt(objText, mbArrayStart);

                            size_t mbCursor = 0;
                            size_t mbIters = 0;
                            while (mbCursor < mbArrayText.Length())
                            {
                                if ((++mbIters % 10) == 0)
                                    Manager::Yield();

                                wxString mbSub = mbArrayText.Mid(mbCursor, mbArrayText.Length() - mbCursor);
                                const int mbObjRel = mbSub.Find("{");
                                if (mbObjRel == -1)
                                    break;

                                const size_t mbObjStart = mbCursor + static_cast<size_t>(mbObjRel);
                                const wxString mbObjText = JsonExtractObjectAt(mbArrayText, mbObjStart);
                                if (mbObjText.IsEmpty())
                                    break;

                                const wxString fqbn = JsonExtractQuotedStringValue(mbObjText, "fqbn");
                                if (fqbn == defaultFqbn)
                                {
                                    ArduinoBoardCandidate c;
                                    c.fqbn = fqbn;
                                    c.boardName = JsonExtractQuotedStringValue(mbObjText, "name");
                                    c.portAddress = portAddress;
                                    outCandidates.push_back(c);
                                }

                                mbCursor = mbObjStart + mbObjText.Length();
                            }
                        }
                    }
                }
            }

            cursor = objStart + objText.Length();
        }

        if (outCandidates.empty())
        {
            errorOut = _("No detected Arduino board matches sketch.yaml default_fqbn.");
            return false;
        }

        return true;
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
    (void)target;

    // Single-flight: if an Upload is already active, do not reset/modify any prepared state
    // and do not perform board discovery. This prevents concurrent Prepare() overwrites.
    if (m_uploadPvThis && *m_uploadPvThis != nullptr)
        return cbRunnerRunResult::Busy;

    // Step 4 handoff: emit a visible synchronous handoff message to the caller-owned log sink.
    if (log)
        log->Log(_("Arduino Runner: Physical Arduino"));

    // Reset Step 6 resolver state (runtime-only).
    m_hasResolvedHardware = false;
    m_defaultFqbn.clear();
    m_selectedFqbn.clear();
    m_selectedBoardName.clear();
    m_portAddress.clear();

    // Invalidate Step 7A prepared Upload state (never reuse stale prepared operations).
    m_hasPreparedUpload = false;
    m_preparedArduinoCliExePath.clear();
    m_preparedArtifactDir.clear();

    // Step 5: resolve the configured arduino-cli executable (filesystem checks only; no execution).
    const ArduinoCliResolveResult rr = ResolveConfiguredArduinoCliExecutable();
    if (!rr.ok)
    {
        if (log)
            log->Log(rr.error);
        return cbRunnerRunResult::Unavailable;
    }

    if (log)
        log->Log(_("Arduino CLI: ") + rr.exePath);

    // Step 6: runtime hardware resolution from sketch.yaml default_fqbn + arduino-cli board list.
    wxString defaultFqbn;
    wxString sketchError;
    if (!ReadSketchDefaultFqbn(project, defaultFqbn, sketchError))
    {
        if (log)
            log->Log(sketchError);
        return cbRunnerRunResult::Failed;
    }

    m_defaultFqbn = defaultFqbn;
    if (log)
        log->Log(_("sketch.yaml default_fqbn: ") + defaultFqbn);

    wxString json;
    wxString boardListError;
    if (!ExecuteArduinoBoardList(rr.exePath, json, boardListError))
    {
        if (log)
            log->Log(boardListError);
        return cbRunnerRunResult::Failed;
    }

    std::vector<ArduinoBoardCandidate> candidates;
    wxString resolveError;
    if (!CollectMatchingCandidatesFromBoardListJson(json, defaultFqbn, candidates, resolveError))
    {
        if (log)
            log->Log(resolveError);
        return cbRunnerRunResult::Failed;
    }

    ArduinoBoardCandidate chosen = candidates.front();
    if (candidates.size() > 1)
    {
        wxArrayString choices;
        for (size_t i = 0; i < candidates.size(); ++i)
        {
            wxString boardName = candidates[i].boardName;
            if (boardName.IsEmpty())
                boardName = _("<no-board-name>");
            choices.Add(candidates[i].portAddress + _(" - ") + boardName);
        }

        const int sel = cbGetSingleChoiceIndex(
            _("Multiple matching Arduino boards were found. Please select one:"),
            _("Arduino board selection"),
            choices,
            nullptr);

        if (sel < 0 || static_cast<size_t>(sel) >= candidates.size())
        {
            if (log)
                log->Log(_("Arduino board selection cancelled."));
            return cbRunnerRunResult::Failed;
        }

        chosen = candidates[static_cast<size_t>(sel)];
    }

    // Store runtime-only state for Step 7+ without persisting port/address.
    m_hasResolvedHardware = true;
    m_selectedFqbn = chosen.fqbn;
    m_selectedBoardName = chosen.boardName;
    m_portAddress = chosen.portAddress;

    if (log)
    {
        const wxString boardName = m_selectedBoardName.IsEmpty() ? _("<no-board-name>") : m_selectedBoardName;
        log->Log(_("Resolved Arduino board: ") + m_portAddress + _(" - ") + boardName);
        log->Log(_("Resolved Arduino board FQBN: ") + m_selectedFqbn);
    }

    // Step 7A: Prepare a minimal Runner-owned Upload operation state.
    // Upload execution itself stays in Step 7B (Run()).
    const wxString projectTop = project->GetCommonTopLevelPath();
    if (projectTop.IsEmpty())
    {
        if (log)
            log->Log(_("Project common top-level path is empty; cannot locate the build/ directory."));
        return cbRunnerRunResult::Failed;
    }

    wxFileName buildDirFn(projectTop);
    buildDirFn.AppendDir("build");
    buildDirFn.Normalize(wxPATH_NORM_ALL);
    const wxString buildDirAbs = buildDirFn.GetFullPath();
    if (!wxDirExists(buildDirAbs))
    {
        if (log)
        {
            log->Log(_("Missing build/ directory. Build the project first, then try Run."));
            log->Log(_("Expected build directory: ") + buildDirAbs);
        }
        return cbRunnerRunResult::Unavailable;
    }

    m_hasPreparedUpload = true;
    m_preparedArduinoCliExePath = rr.exePath;
    m_preparedArtifactDir = buildDirAbs;

    if (log)
        log->Log(_("Prepared Upload artifact directory: ") + m_preparedArtifactDir);

    return cbRunnerRunResult::Handled;
}

cbRunnerRunResult ArduinoRunner::Run()
{
    // Step 7B: Launch the prepared Arduino upload via PipedProcess.
    // Run() must reject calls without valid prepared state.
    if (!m_hasPreparedUpload)
        return cbRunnerRunResult::Unavailable;

    // Reject overlapping uploads.
    if (m_uploadPvThis && *m_uploadPvThis != nullptr)
        return cbRunnerRunResult::Busy;

    // Confirmed there is no active upload.
    // If the previous pvThis heap slot allocation still exists, free it now.
    // PipedProcess::OnTerminate() sets *m_pvThis = nullptr, so deleting the slot here
    // cannot race with an active process.
    if (m_uploadPvThis && *m_uploadPvThis == nullptr)
    {
        delete m_uploadPvThis;
        m_uploadPvThis = nullptr;
    }

    // Consume/invalidate prepared operation so subsequent Run() calls cannot reuse it.
    const wxString cliExePath = m_preparedArduinoCliExePath;
    wxString artifactDir = m_preparedArtifactDir;
    const wxString port = m_portAddress;

    m_hasPreparedUpload = false;
    m_preparedArduinoCliExePath.clear();
    m_preparedArtifactDir.clear();

    // Normalize for Windows command-line quoting:
    // if the directory ends with a trailing backslash, it can escape the closing quote.
    while (!artifactDir.IsEmpty())
    {
        const wxChar last = artifactDir[artifactDir.Length() - 1];
        if (last == wxT('\\') || last == wxT('/'))
            artifactDir.RemoveLast();
        else
            break;
    }

    const wxString cmd =
        wxT("\"") + cliExePath + wxT("\" upload --input-dir \"") + artifactDir +
        wxT("\" -p \"") + port + wxT("\"");

    uint64_t uploadGeneration = 0;
    if (m_uploadCoordinator)
    {
        if (!m_uploadCoordinator->PrepareUploadReleaseMonitor(port, uploadGeneration))
        {
            if (m_uploadLogIndex >= 0)
                Manager::Get()->GetLogManager()->Log(
                    _("Arduino upload aborted: could not release the Serial Monitor port."),
                    m_uploadLogIndex,
                    Logger::error);
            else
                Manager::Get()->GetLogManager()->Log(
                    _("Arduino upload aborted: could not release the Serial Monitor port."));
            return cbRunnerRunResult::Failed;
        }
    }
    m_activeUploadGeneration = uploadGeneration;

    // Arduino Upload log header (start + exact command).
    if (m_uploadLogIndex >= 0)
    {
        // If the user previously toggled the tab closed, explicitly bring it back.
        // The logger pointer still exists in LogManager even when the UI tab is hidden.
        if (Logger* uploadLogger = Manager::Get()->GetLogManager()->Slot(m_uploadLogIndex).GetLogger())
        {
            CodeBlocksLogEvent evtSwitch(cbEVT_SWITCH_TO_LOG_WINDOW, uploadLogger);
            Manager::Get()->ProcessEvent(evtSwitch);
        }

        Manager::Get()->GetLogManager()->Log(_("=== Arduino Upload Start ==="), m_uploadLogIndex, Logger::info);
        Manager::Get()->GetLogManager()->Log(_("Command: ") + cmd, m_uploadLogIndex, Logger::info);
    }

    // Allocate a stable pvThis handle for PipedProcess so it can set the handle to nullptr
    // on termination, even if the Runner object is released later.
    m_uploadPvThis = new PipedProcess*(nullptr);

    auto* handler = new ArduinoUploadEventHandler(m_uploadCoordinator,
                                                  m_uploadLogIndex,
                                                  port,
                                                  uploadGeneration);
    PipedProcess* proc = new PipedProcess(m_uploadPvThis, handler, idArduinoUploadProcess, true, wxEmptyString);
    *m_uploadPvThis = proc;

    const int pid = proc->Launch(cmd, wxEXEC_ASYNC);
    if (!pid)
    {
        // Launch failed: no termination event will come.
        if (handler)
            delete handler;
        if (proc)
        {
            proc->ForfeitStreams();
            delete proc;
        }
        delete m_uploadPvThis;
        m_uploadPvThis = nullptr;

        if (m_uploadCoordinator)
            m_uploadCoordinator->OnUploadLaunchFailed(uploadGeneration);
        m_activeUploadGeneration = 0;

        if (m_uploadLogIndex >= 0)
            Manager::Get()->GetLogManager()->Log(_("Arduino upload launch failed."), m_uploadLogIndex, Logger::error);
        else
            Manager::Get()->GetLogManager()->Log(_("Arduino upload launch failed."));
        return cbRunnerRunResult::Failed;
    }

    // Start line was already emitted into the Arduino Upload log when available.
    if (m_uploadLogIndex < 0)
        Manager::Get()->GetLogManager()->Log(wxString::Format(_("Launching Arduino upload: %s"), cmd));
    return cbRunnerRunResult::Handled;
}

void ArduinoRunner::OnRunnerOwnedBuildAndRunSuppressedAfterFailedBuild()
{
    if (m_uploadLogIndex < 0)
        return;

    LogManager* const logManager = Manager::Get()->GetLogManager();
    if (!logManager)
        return;

    logManager->Log(_("Build failed; upload to Arduino not performed."), m_uploadLogIndex, Logger::error);
}

ArduinoRunner::~ArduinoRunner()
{
    // Best-effort cleanup of the pvThis handle used by PipedProcess.
    // Never delete the handle while an upload is still running because PipedProcess
    // will still write to it on termination.
    if (m_uploadPvThis && *m_uploadPvThis == nullptr)
        delete m_uploadPvThis;
    m_uploadPvThis = nullptr;
}

