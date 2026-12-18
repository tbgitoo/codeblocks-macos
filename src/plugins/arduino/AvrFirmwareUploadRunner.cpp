/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU Lesser General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#ifdef __WXMAC__

#ifndef CB_PRECOMP
    #include "cbproject.h"
    #include "globals.h"
    #include "logmanager.h"
    #include "macrosmanager.h"
    #include "manager.h"
    #include "projectbuildtarget.h"
#endif

#include <tinyxml.h>

#include "arduino_cli_shared.h"
#include "AvrFirmwareUploadRunner.h"
#include "ArduinoUploadMonitorCoordinator.h"

#include "pipedprocess.h"
#include "sdk_events.h"

#include <wx/filefn.h>

namespace
{
    int idAvrUploadProcess = wxNewId();

    class AvrUploadEventHandler : public wxEvtHandler
    {
    public:
        AvrUploadEventHandler(ArduinoUploadMonitorCoordinator* coordinator,
                              int uploadLogIndex,
                              const wxString& uploadPort,
                              uint64_t generation)
            : m_coordinator(coordinator),
              m_uploadLogIndex(uploadLogIndex),
              m_uploadPort(uploadPort),
              m_generation(generation)
        {
        }

        void OnStdout(CodeBlocksEvent& event)
        {
            if (m_uploadLogIndex < 0)
                return;
            Manager::Get()->GetLogManager()->Log(event.GetString(), m_uploadLogIndex, Logger::info);
        }

        void OnStderr(CodeBlocksEvent& event)
        {
            if (m_uploadLogIndex < 0)
                return;
            Manager::Get()->GetLogManager()->Log(event.GetString(), m_uploadLogIndex, Logger::error);
        }

        void OnTerminated(CodeBlocksEvent& event)
        {
            const int status = event.GetInt();
            if (m_uploadLogIndex >= 0)
            {
                Manager::Get()->GetLogManager()->Log(
                    wxString::Format(_("=== AVR Upload Terminated (exit status: %d) ==="), status),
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

    BEGIN_EVENT_TABLE(AvrUploadEventHandler, wxEvtHandler)
        EVT_PIPEDPROCESS_STDOUT(idAvrUploadProcess, AvrUploadEventHandler::OnStdout)
        EVT_PIPEDPROCESS_STDERR(idAvrUploadProcess, AvrUploadEventHandler::OnStderr)
        EVT_PIPEDPROCESS_TERMINATED(idAvrUploadProcess, AvrUploadEventHandler::OnTerminated)
    END_EVENT_TABLE()

    const TiXmlElement* AvrExtensionRoot(const cbProject* project)
    {
        if (!project)
            return nullptr;
        const TiXmlNode* extNode = project->GetExtensionsNode();
        if (!extNode)
            return nullptr;
        const TiXmlElement* extElem = extNode->ToElement();
        if (!extElem)
            return nullptr;
        return extElem->FirstChildElement("avr");
    }

    bool ReadUploadMetadata(const cbProject* project, wxString& fqbnOut, wxString& hexTemplateOut)
    {
        fqbnOut.clear();
        hexTemplateOut.clear();

        const TiXmlElement* avrNode = AvrExtensionRoot(project);
        if (!avrNode)
            return false;

        const TiXmlElement* managedNode = avrNode->FirstChildElement("macos_managed");
        if (!managedNode)
            return false;
        const char* managed = managedNode->Attribute("value");
        if (!managed || wxString(managed) != wxT("true"))
            return false;

        const TiXmlElement* uploadNode = avrNode->FirstChildElement("upload");
        if (!uploadNode)
            return false;

        const char* fqbn = uploadNode->Attribute("fqbn");
        if (!fqbn || !fqbn[0])
            return false;
        fqbnOut = wxString::FromUTF8(fqbn);

        const char* hex = uploadNode->Attribute("hex");
        if (!hex || !hex[0])
            return false;
        hexTemplateOut = wxString::FromUTF8(hex);

        return true;
    }

    wxString ResolveHexPath(cbProject* project, ProjectBuildTarget* target, const wxString& hexTemplate)
    {
        if (!project || !target || hexTemplate.IsEmpty())
            return wxEmptyString;

        project->SetCurrentlyCompilingTarget(target);

        wxString hexPath = hexTemplate;
        Manager::Get()->GetMacrosManager()->ReplaceMacros(hexPath);
        Manager::Get()->GetMacrosManager()->ReplaceEnvVars(hexPath);

        wxFileName fn(hexPath);
        fn.Normalize(wxPATH_NORM_ENV_VARS | wxPATH_NORM_DOTS);
        if (fn.IsRelative())
            fn.MakeAbsolute(project->GetBasePath());

        return fn.GetFullPath();
    }
} // namespace

cbRunnerId AvrFirmwareUploadRunner::GetId() const
{
    return wxT("org.codeblocks.avr.firmware.upload");
}

wxString AvrFirmwareUploadRunner::GetName() const
{
    return _("AVR firmware upload (macOS)");
}

bool AvrFirmwareUploadRunner::Accepts(const cbProject* project) const
{
    wxString fqbn;
    wxString hexTemplate;
    return ReadUploadMetadata(project, fqbn, hexTemplate);
}

cbRunnerRunResult AvrFirmwareUploadRunner::Prepare(cbProject* project,
                                                   ProjectBuildTarget* target,
                                                   cbRunnerLog* log)
{
    if (m_uploadPvThis && *m_uploadPvThis != nullptr)
        return cbRunnerRunResult::Busy;

    m_hasPreparedUpload = false;
    m_preparedCliExePath.clear();
    m_preparedHexPath.clear();
    m_preparedFqbn.clear();
    m_portAddress.clear();

    if (!project || !target)
    {
        if (log)
            log->Log(_("AVR upload requires an active project and build target."));
        return cbRunnerRunResult::Failed;
    }

    if (log)
        log->Log(_("AVR Runner: ") + GetName());

    wxString fqbn;
    wxString hexTemplate;
    if (!ReadUploadMetadata(project, fqbn, hexTemplate))
    {
        if (log)
            log->Log(_("AVR upload metadata is missing from the project."));
        return cbRunnerRunResult::Failed;
    }

    const wxString hexPath = ResolveHexPath(project, target, hexTemplate);
    project->SetCurrentlyCompilingTarget(nullptr);

    if (hexPath.IsEmpty() || !wxFileExists(hexPath))
    {
        if (log)
        {
            log->Log(_("Intel HEX file not found. Build the project first, then try Run again."));
            if (!hexPath.IsEmpty())
                log->Log(_("Expected HEX: ") + hexPath);
        }
        return cbRunnerRunResult::Unavailable;
    }

    const ArduinoCliResolveResult rr = ResolveConfiguredArduinoCliExecutable();
    if (!rr.ok)
    {
        if (log)
            log->Log(rr.error);
        return cbRunnerRunResult::Unavailable;
    }

    wxString json;
    wxString boardListError;
    if (!ExecuteArduinoBoardList(rr.exePath, json, boardListError))
    {
        if (log)
            log->Log(boardListError);
        return cbRunnerRunResult::Failed;
    }

    std::vector<ArduinoBoardUploadCandidate> candidates;
    wxString resolveError;
    if (!CollectBoardUploadCandidatesForFqbn(json, fqbn, candidates, resolveError))
    {
        if (log)
            log->Log(resolveError);
        return cbRunnerRunResult::Failed;
    }

    ArduinoBoardUploadCandidate chosen = candidates.front();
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
            _("Multiple matching boards were found. Please select one:"),
            _("AVR board selection"),
            choices,
            nullptr);

        if (sel < 0 || static_cast<size_t>(sel) >= candidates.size())
        {
            if (log)
                log->Log(_("AVR board selection cancelled."));
            return cbRunnerRunResult::Failed;
        }

        chosen = candidates[static_cast<size_t>(sel)];
    }

    if (log)
    {
        const wxString boardName = chosen.boardName.IsEmpty() ? _("<no-board-name>") : chosen.boardName;
        log->Log(_("Resolved board: ") + chosen.portAddress + _(" - ") + boardName);
        log->Log(_("FQBN: ") + fqbn);
        log->Log(_("HEX: ") + hexPath);
    }

    m_hasPreparedUpload = true;
    m_preparedCliExePath = rr.exePath;
    m_preparedHexPath = hexPath;
    m_preparedFqbn = fqbn;
    m_portAddress = chosen.portAddress;

    return cbRunnerRunResult::Handled;
}

cbRunnerRunResult AvrFirmwareUploadRunner::Run()
{
    if (!m_hasPreparedUpload)
        return cbRunnerRunResult::Unavailable;

    if (m_uploadPvThis && *m_uploadPvThis != nullptr)
        return cbRunnerRunResult::Busy;

    if (m_uploadPvThis && *m_uploadPvThis == nullptr)
    {
        delete m_uploadPvThis;
        m_uploadPvThis = nullptr;
    }

    const wxString cliExePath = m_preparedCliExePath;
    const wxString hexPath = m_preparedHexPath;
    const wxString fqbn = m_preparedFqbn;
    const wxString port = m_portAddress;

    m_hasPreparedUpload = false;
    m_preparedCliExePath.clear();
    m_preparedHexPath.clear();
    m_preparedFqbn.clear();
    m_portAddress.clear();

    const wxString cmd =
        wxT("\"") + cliExePath + wxT("\" upload -b \"") + fqbn +
        wxT("\" -p \"") + port + wxT("\" -i \"") + hexPath + wxT("\"");

    uint64_t uploadGeneration = 0;
    if (m_uploadCoordinator)
    {
        if (!m_uploadCoordinator->PrepareUploadReleaseMonitor(port, uploadGeneration))
        {
            if (m_uploadLogIndex >= 0)
                Manager::Get()->GetLogManager()->Log(
                    _("AVR upload aborted: could not release the Serial Monitor port."),
                    m_uploadLogIndex,
                    Logger::error);
            else
                Manager::Get()->GetLogManager()->Log(
                    _("AVR upload aborted: could not release the Serial Monitor port."));
            return cbRunnerRunResult::Failed;
        }
    }
    m_activeUploadGeneration = uploadGeneration;

    if (m_uploadLogIndex >= 0)
    {
        if (Logger* uploadLogger = Manager::Get()->GetLogManager()->Slot(m_uploadLogIndex).GetLogger())
        {
            CodeBlocksLogEvent evtSwitch(cbEVT_SWITCH_TO_LOG_WINDOW, uploadLogger);
            Manager::Get()->ProcessEvent(evtSwitch);
        }

        Manager::Get()->GetLogManager()->Log(_("=== AVR Upload Start ==="), m_uploadLogIndex, Logger::info);
        Manager::Get()->GetLogManager()->Log(_("Command: ") + cmd, m_uploadLogIndex, Logger::info);
    }

    m_uploadPvThis = new PipedProcess*(nullptr);

    auto* handler = new AvrUploadEventHandler(m_uploadCoordinator, m_uploadLogIndex, port, uploadGeneration);
    PipedProcess* proc = new PipedProcess(m_uploadPvThis, handler, idAvrUploadProcess, true, wxEmptyString);
    *m_uploadPvThis = proc;

    const int pid = proc->Launch(cmd, wxEXEC_ASYNC);
    if (!pid)
    {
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
            Manager::Get()->GetLogManager()->Log(_("AVR upload launch failed."), m_uploadLogIndex, Logger::error);
        else
            Manager::Get()->GetLogManager()->Log(_("AVR upload launch failed."));
        return cbRunnerRunResult::Failed;
    }

    if (m_uploadLogIndex < 0)
        Manager::Get()->GetLogManager()->Log(wxString::Format(_("Launching AVR upload: %s"), cmd));

    return cbRunnerRunResult::Handled;
}

void AvrFirmwareUploadRunner::OnRunnerOwnedBuildAndRunSuppressedAfterFailedBuild()
{
    if (m_uploadLogIndex < 0)
        return;

    LogManager* const logManager = Manager::Get()->GetLogManager();
    if (!logManager)
        return;

    logManager->Log(_("Build failed; AVR firmware upload was not performed."), m_uploadLogIndex, Logger::error);
}

AvrFirmwareUploadRunner::~AvrFirmwareUploadRunner()
{
    if (m_uploadPvThis && *m_uploadPvThis == nullptr)
        delete m_uploadPvThis;
    m_uploadPvThis = nullptr;
}

#endif // __WXMAC__