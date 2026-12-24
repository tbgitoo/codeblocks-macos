/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#ifdef __WXMSW__

#include "filefilters.h"

#ifndef CB_PRECOMP
    #include "cbproject.h"
    #include "configmanager.h"
    #include "globals.h"
    #include "logger.h"
    #include "logmanager.h"
    #include "macrosmanager.h"
    #include "manager.h"
    #include "pluginmanager.h"
    #include "projectbuildtarget.h"
#endif

#include <tinyxml.h>
#include <wx/dir.h>
#include <wx/ffile.h>
#include <wx/filename.h>
#include <wx/process.h>

#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "pluginwininstallrunner.h"

#include "logmanager.h"
#include "logger.h"

namespace
{
const wxChar kPendingSuffix[] = wxT(".cbplugin_pending");

wxString NormalizePathForFsOp(const wxString& path)
{
    wxFileName fn(path);
    fn.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_TILDE | wxPATH_NORM_ABSOLUTE | wxPATH_NORM_ENV_VARS
                 | wxPATH_NORM_SHORTCUT);
    return fn.GetFullPath();
}

bool RemoveFileIfPresent(const wxString& path)
{
    const wxString norm = NormalizePathForFsOp(path);
    if (!wxFileExists(norm))
        return true;

    ::SetFileAttributesW(norm.wc_str(), FILE_ATTRIBUTE_NORMAL);
    return wxRemoveFile(norm);
}

bool MoveAsideComplete(const wxString& finalPath, const wxString& backupPath)
{
    return !wxFileExists(finalPath) && wxFileExists(backupPath);
}

bool TryRenameAside(const wxString& finalPath, const wxString& backupPath)
{
    if (wxRename(finalPath, backupPath))
        return true;

    if (MoveAsideComplete(finalPath, backupPath))
        return true;

    if (::MoveFileExW(finalPath.wc_str(),
                      backupPath.wc_str(),
                      MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
        return true;

    return MoveAsideComplete(finalPath, backupPath);
}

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

wxString ReadAllFromStream(wxInputStream* stream)
{
    if (!stream || !stream->CanRead())
        return wxEmptyString;

    wxString out;
    while (stream->CanRead())
    {
        char buffer[4096];
        const size_t n = stream->Read(buffer, sizeof(buffer) - 1).LastRead();
        if (n == 0)
            break;
        buffer[n] = '\0';
        out << wxString::FromUTF8(buffer);
    }
    return out;
}

bool RunArgvSync(wxChar* const* argv, wxString* errorMessage, const wxString& failedWhat)
{
    wxProcess process(wxPROCESS_REDIRECT);
    const long rc = wxExecute(const_cast<wxChar**>(argv), wxEXEC_SYNC | wxEXEC_NODISABLE, &process);
    if (rc == 0)
        return true;

    if (errorMessage)
    {
        *errorMessage = failedWhat + wxString::Format(wxT(" (exit code %ld)."), rc);
        const wxString stderrOut = ReadAllFromStream(process.GetErrorStream());
        const wxString stdoutOut = ReadAllFromStream(process.GetInputStream());
        if (!stderrOut.empty())
            *errorMessage << _("\n") << stderrOut;
        if (!stdoutOut.empty())
            *errorMessage << _("\n") << stdoutOut;
        if (rc == -1)
            *errorMessage << _("\n") << _("The tool could not be started (wxExecute returned -1).");
    }
    return false;
}

bool EnsureDirectory(const wxString& dirPath, wxString* errorMessage, const wxString& what)
{
    if (dirPath.empty())
        return false;

    if (wxDirExists(dirPath) || CreateDirRecursively(dirPath))
        return true;

    if (errorMessage)
    {
        errorMessage->Printf(_("%s\nCould not create directory:\n  %s\n(%s)"),
                             what,
                             dirPath,
                             wxSysErrorMsg());
    }
    return false;
}

bool RollbackPair(const wxString& finalPath, const wxString& backupPath, bool hadBackup)
{
    if (wxFileExists(finalPath))
        wxRemoveFile(finalPath);
    if (hadBackup && wxFileExists(backupPath))
    {
        if (wxRename(backupPath, finalPath))
            return true;
        if (wxCopyFile(backupPath, finalPath, true))
        {
            wxRemoveFile(backupPath);
            return true;
        }
        return false;
    }
    return !hadBackup;
}

bool MoveAsideExistingFile(const wxString& finalPathIn,
                           const wxString& backupPathIn,
                           wxString* errorMessage,
                           const wxString& what)
{
    const wxString finalPath = NormalizePathForFsOp(finalPathIn);
    const wxString backupPath = NormalizePathForFsOp(backupPathIn);

    if (!wxFileExists(finalPath))
        return true;

    RemoveFileIfPresent(backupPath);
    if (TryRenameAside(finalPath, backupPath))
        return true;

    // Stale .cbrollback from a prior generation can block MOVEFILE_REPLACE_EXISTING paths.
    RemoveFileIfPresent(backupPath);
    if (TryRenameAside(finalPath, backupPath))
        return true;

    if (errorMessage)
    {
        errorMessage->Printf(_("%s\nCould not move aside:\n  %s\n(%s)"),
                             what,
                             finalPath,
                             wxSysErrorMsg());
    }
    return false;
}

wxULongLong FileSizeBytes(const wxString& path)
{
    wxULongLong sz = wxFileName::GetSize(path);
    return sz == wxInvalidSize ? 0 : sz;
}

bool LooksLikePeImage(const wxString& path)
{
    wxFFile f(path, wxT("rb"));
    if (!f.IsOpened())
        return false;
    char sig[2] = {};
    if (f.Read(sig, sizeof(sig)) != sizeof(sig))
        return false;
    return sig[0] == 'M' && sig[1] == 'Z';
}

bool ValidateInstalledArtifact(const wxString& srcPath,
                               const wxString& dstPath,
                               bool requirePe,
                               wxString* errorMessage,
                               const wxString& what)
{
    const wxULongLong srcSize = FileSizeBytes(srcPath);
    const wxULongLong dstSize = FileSizeBytes(dstPath);
    if (srcSize == 0 || dstSize == 0 || srcSize != dstSize)
    {
        if (errorMessage)
        {
            errorMessage->Printf(_("%s\nSize mismatch or empty file.\n  Source: %llu\n  Dest:   %llu"),
                                 what,
                                 srcSize.GetValue(),
                                 dstSize.GetValue());
        }
        return false;
    }
    if (requirePe && !LooksLikePeImage(dstPath))
    {
        if (errorMessage)
            errorMessage->Printf(_("%s\nDestination does not look like a valid PE module:\n  %s"),
                               what,
                               dstPath);
        return false;
    }
    return true;
}

bool InstallFileCopy(const wxString& srcPath,
                     const wxString& finalPath,
                     bool* hadPrevious,
                     const wxString& backupPath,
                     wxString* errorMessage,
                     const wxString& what)
{
    if (!wxFileExists(srcPath))
    {
        if (errorMessage)
            errorMessage->Printf(_("%s\nSource file is missing:\n  %s"), what, srcPath);
        return false;
    }

    *hadPrevious = wxFileExists(finalPath);
    if (*hadPrevious && !MoveAsideExistingFile(finalPath, backupPath, errorMessage, what))
        return false;

    if (!wxCopyFile(srcPath, finalPath, true))
    {
        if (*hadPrevious)
            RollbackPair(finalPath, backupPath, true);
        if (errorMessage)
        {
            errorMessage->Printf(_("%s\nFrom:\n  %s\nTo:\n  %s\n(%s)"),
                                 what,
                                 srcPath,
                                 finalPath,
                                 wxSysErrorMsg());
        }
        return false;
    }

    return true;
}

wxString ResolveBuiltDllAbsolute(cbProject* project, ProjectBuildTarget* target)
{
    wxString out = target->GetOutputFilename();
    Manager::Get()->GetMacrosManager()->ReplaceEnvVars(out);

    wxFileName fn(out);
    if (fn.IsRelative())
        fn.MakeAbsolute(project->GetBasePath());

    wxString path = fn.GetFullPath();
    if (!wxFileExists(path) && fn.GetExt().empty())
    {
        fn.SetFullName(fn.GetName() + FileFilters::DYNAMICLIB_DOT_EXT);
        path = fn.GetFullPath();
    }
    return path;
}

bool EnsureManifestZip(const wxString& projectBase, const wxString& zipPath)
{
    if (wxFileExists(zipPath))
        return true;

    const wxString manifestPath = projectBase + wxFILE_SEP_PATH + wxT("manifest.xml");
    if (!wxFileExists(manifestPath))
        return false;

    wxString zipError;
    wxChar* argv[5];
    argv[0] = const_cast<wxChar*>(wxT("zip"));
    argv[1] = const_cast<wxChar*>(wxT("-j9"));
    argv[2] = const_cast<wxChar*>(zipPath.wx_str());
    argv[3] = const_cast<wxChar*>(manifestPath.wx_str());
    argv[4] = nullptr;
    if (!RunArgvSync(argv, &zipError, _("zip failed while creating the plugin manifest archive")))
        return false;
    return wxFileExists(zipPath);
}

int CountCodeBlocksProcesses()
{
    wxArrayString output;
    const wxString cmd = wxT("cmd /c tasklist /FI \"IMAGENAME eq codeblocks.exe\" /NH");
    if (wxExecute(cmd, output, wxEXEC_SYNC | wxEXEC_NODISABLE) == -1)
        return 1;

    int count = 0;
    for (size_t i = 0; i < output.GetCount(); ++i)
    {
        if (output[i].Lower().Contains(wxT("codeblocks.exe")))
            ++count;
    }
    return wxMax(count, 1);
}

wxString PendingMarkerPath(const wxString& dataDir, const wxString& basename)
{
    return dataDir + wxFILE_SEP_PATH + basename + kPendingSuffix;
}

void WritePendingMarker(const wxString& dataDir,
                        const wxString& basename,
                        wxULongLong dllBytes,
                        wxULongLong zipBytes)
{
    const wxString path = PendingMarkerPath(dataDir, basename);
    wxFFile f(path, wxT("w"));
    if (!f.IsOpened())
        return;
    f.Write(wxString::Format(wxT("dll_bytes=%llu\nzip_bytes=%llu\n"),
                             dllBytes.GetValue(),
                             zipBytes.GetValue()));
}

bool RestoreFromRollback(const wxString& finalPath, const wxString& backupPath)
{
    if (wxFileExists(finalPath) || !wxFileExists(backupPath))
        return false;
    if (wxRename(backupPath, finalPath))
        return true;
    if (wxCopyFile(backupPath, finalPath, true))
    {
        wxRemoveFile(backupPath);
        return true;
    }
    return false;
}

void RecoverInterruptedInstalls(const wxString& pluginDir, const wxString& dataDir)
{
    if (pluginDir.empty())
        return;

    wxArrayString pluginFiles;
    wxDir::GetAllFiles(pluginDir, &pluginFiles, wxEmptyString, wxDIR_FILES);

    for (size_t i = 0; i < pluginFiles.GetCount(); ++i)
    {
        const wxString bakDll = pluginFiles[i];
        if (!bakDll.EndsWith(wxT(".dll.cbrollback")))
            continue;
        wxString finalDll = bakDll;
        if (finalDll.EndsWith(wxT(".cbrollback")))
            finalDll.Truncate(finalDll.length() - wxString(wxT(".cbrollback")).length());
        RestoreFromRollback(finalDll, bakDll);
    }

    if (!dataDir.empty())
    {
        wxArrayString dataFiles;
        wxDir::GetAllFiles(dataDir, &dataFiles, wxEmptyString, wxDIR_FILES);
        for (size_t i = 0; i < dataFiles.GetCount(); ++i)
        {
            const wxString bakZip = dataFiles[i];
            if (!bakZip.EndsWith(wxT(".zip.cbrollback")))
                continue;
            wxString finalZip = bakZip;
            if (finalZip.EndsWith(wxT(".cbrollback")))
                finalZip.Truncate(finalZip.length() - wxString(wxT(".cbrollback")).length());
            RestoreFromRollback(finalZip, bakZip);
        }
    }
}

void FinalizePendingActivations(const wxString& pluginDir, const wxString& dataDir)
{
    if (dataDir.empty() || pluginDir.empty())
        return;

    wxArrayString pendingFiles;
    wxDir::GetAllFiles(dataDir, &pendingFiles, wxT("*.cbplugin_pending"), wxDIR_FILES);
    PluginManager* pm = Manager::Get()->GetPluginManager();
    if (!pm)
        return;

    for (size_t i = 0; i < pendingFiles.GetCount(); ++i)
    {
        const wxString marker = pendingFiles[i];
        wxFileName fn(marker);
        wxString basename = fn.GetFullName();
        const wxString pendingSuffix(kPendingSuffix);
        if (basename.EndsWith(pendingSuffix))
            basename = basename.Left(basename.length() - pendingSuffix.length());
        if (basename.empty())
            continue;

        const wxString dllFile = basename + FileFilters::DYNAMICLIB_DOT_EXT;
        const wxString dstDll = pluginDir + wxFILE_SEP_PATH + dllFile;
        const wxString dstZip = dataDir + wxFILE_SEP_PATH + basename + wxT(".zip");
        const wxString bakDll = dstDll + wxT(".cbrollback");
        const wxString bakZip = dstZip + wxT(".cbrollback");

        cbPlugin* plug = nullptr;
        const PluginElementsArray& elems = pm->GetPlugins();
        for (size_t j = 0; j < elems.GetCount(); ++j)
        {
            const PluginElement* elem = elems[j];
            if (!elem)
                continue;
            if (wxFileName(elem->fileName).GetFullName().CmpNoCase(dllFile) == 0)
            {
                plug = elem->plugin;
                break;
            }
        }
        if (!plug || !plug->IsAttached())
            continue;

        if (!wxFileExists(dstDll) || !wxFileExists(dstZip))
            continue;

        if (!LooksLikePeImage(dstDll))
            continue;

        wxRemoveFile(bakDll);
        wxRemoveFile(bakZip);
        wxRemoveFile(marker);

        Manager::Get()->GetLogManager()->Log(
            wxString::Format(_("Plugin Win install: activation confirmed for \"%s\"; rollback removed."),
                             basename),
            Logger::info);
    }
}

} // namespace

bool PluginWinInstallRunner::ProjectIsWinPluginWizardProject(const cbProject* project)
{
    if (!project)
        return false;

    if (ExtensionNodeTrue(project, "cb_plugin_wizard", "win", "true"))
        return true;

    if (!project->GetVar(wxT("cb_host_dir")).empty())
    {
        const ProjectBuildTarget* t = project->GetBuildTarget(project->GetActiveBuildTarget());
        if (t && t->GetTargetType() == ttDynamicLib)
            return true;
    }

    return false;
}

bool PluginWinInstallRunner::InstallUserLocalPlugin(const wxString& srcDll,
                                                    const wxString& srcZip,
                                                    const wxString& basename,
                                                    wxString* errorMessage)
{
    if (basename.empty() || !wxFileExists(srcDll) || !wxFileExists(srcZip))
    {
        if (errorMessage)
            *errorMessage = _("Plugin build outputs are missing (DLL or manifest zip).");
        return false;
    }

    if (!LooksLikePeImage(srcDll))
    {
        if (errorMessage)
            *errorMessage = _("Plugin DLL does not look like a valid Windows PE image.");
        return false;
    }

    const wxString pluginDir = ConfigManager::GetFolder(sdPluginsUser);
    const wxString dataDir = ConfigManager::GetFolder(sdDataUser);
    if (pluginDir.empty() || dataDir.empty())
    {
        if (errorMessage)
            *errorMessage = _("Could not resolve the user Code::Blocks data folders.");
        return false;
    }

    if (!EnsureDirectory(pluginDir, errorMessage, _("Plugin directory unavailable."))
        || !EnsureDirectory(dataDir, errorMessage, _("Plugin data directory unavailable.")))
    {
        return false;
    }

    const wxString dstDll = pluginDir + wxFILE_SEP_PATH + basename + FileFilters::DYNAMICLIB_DOT_EXT;
    const wxString dstZip = dataDir + wxFILE_SEP_PATH + basename + wxT(".zip");
    const wxString bakDll = dstDll + wxT(".cbrollback");
    const wxString bakZip = dstZip + wxT(".cbrollback");

    if (!wxFileExists(dstDll) && wxFileExists(bakDll))
        RestoreFromRollback(dstDll, bakDll);
    if (!wxFileExists(dstZip) && wxFileExists(bakZip))
        RestoreFromRollback(dstZip, bakZip);

    RemoveFileIfPresent(PendingMarkerPath(dataDir, basename));
    RemoveFileIfPresent(bakDll);
    RemoveFileIfPresent(bakZip);

    bool hadDll = false;
    bool hadZip = false;
    if (!InstallFileCopy(srcDll,
                         dstDll,
                         &hadDll,
                         bakDll,
                         errorMessage,
                         _("Could not install plugin DLL.")))
    {
        return false;
    }

    if (!ValidateInstalledArtifact(srcDll, dstDll, true, errorMessage, _("Plugin DLL validation failed.")))
    {
        wxRemoveFile(dstDll);
        RollbackPair(dstDll, bakDll, hadDll);
        return false;
    }

    if (!InstallFileCopy(srcZip,
                         dstZip,
                         &hadZip,
                         bakZip,
                         errorMessage,
                         _("Could not install plugin manifest zip.")))
    {
        wxRemoveFile(dstDll);
        RollbackPair(dstDll, bakDll, hadDll);
        return false;
    }

    if (!ValidateInstalledArtifact(srcZip, dstZip, false, errorMessage, _("Plugin zip validation failed.")))
    {
        wxRemoveFile(dstZip);
        RollbackPair(dstZip, bakZip, hadZip);
        wxRemoveFile(dstDll);
        RollbackPair(dstDll, bakDll, hadDll);
        return false;
    }

    WritePendingMarker(dataDir, basename, FileSizeBytes(dstDll), FileSizeBytes(dstZip));

    if (!wxFileExists(dstDll) || !wxFileExists(dstZip))
    {
        if (errorMessage)
        {
            errorMessage->Printf(
                _("Plugin install incomplete.\n"
                  "Expected:\n"
                  "  %s\n"
                  "  %s"),
                dstDll,
                dstZip);
        }
        return false;
    }

    return true;
}

void PluginWinInstallRunner::OnApplicationStartupDone()
{
    const wxString pluginDir = ConfigManager::GetFolder(sdPluginsUser);
    const wxString dataDir = ConfigManager::GetFolder(sdDataUser);
    RecoverInterruptedInstalls(pluginDir, dataDir);
    FinalizePendingActivations(pluginDir, dataDir);
}

cbRunnerId PluginWinInstallRunner::GetId() const
{
    return wxT("org.codeblocks.cbplugin.windows.userinstall");
}

wxString PluginWinInstallRunner::GetName() const
{
    return _("Code::Blocks plugin user install (Windows)");
}

bool PluginWinInstallRunner::Accepts(const cbProject* project) const
{
    if (!ProjectIsWinPluginWizardProject(project))
        return false;

    const ProjectBuildTarget* target = project->GetBuildTarget(project->GetActiveBuildTarget());
    return target && target->GetTargetType() == ttDynamicLib;
}

cbRunnerRunResult PluginWinInstallRunner::Prepare(cbProject* project,
                                                   ProjectBuildTarget* target,
                                                   cbRunnerLog* log)
{
    m_doInstall = false;
    m_basename.clear();
    m_srcDll.clear();
    m_srcZip.clear();

    if (!project || !target)
    {
        if (log)
            log->Log(_("Plugin install requires an active project and build target."));
        return cbRunnerRunResult::Failed;
    }

    if (log)
        log->Log(_("Runner: ") + GetName());

    if (CountCodeBlocksProcesses() > 1)
    {
        const int answer = cbMessageBox(
            _("More than one Code::Blocks process is running.\n\n"
              "Install copies plugin files for the next restart. Other instances may "
              "still be using the previous plugin DLL.\n\n"
              "Continue with install anyway?"),
            _("Multiple Code::Blocks instances"),
            wxYES_NO | wxICON_WARNING | wxNO_DEFAULT);
        if (answer != wxID_YES)
        {
            if (log)
                log->Log(_("Plugin install cancelled (multiple Code::Blocks instances)."));
            return cbRunnerRunResult::Handled;
        }
    }

    const wxString dllPath = ResolveBuiltDllAbsolute(project, target);
    if (!wxFileExists(dllPath))
    {
        if (log)
        {
            log->Log(_("Plugin DLL not found. Build the project first (post-build must create "
                       "the .zip and .cbplugin), then use Run again."));
            log->Log(_("Expected DLL near the project, e.g. ") + dllPath);
        }
        return cbRunnerRunResult::Unavailable;
    }

    const wxString basename = wxFileName(dllPath).GetName();
    const wxString projectBase = project->GetBasePath();
    const wxString zipPath = projectBase + wxFILE_SEP_PATH + basename + wxT(".zip");

    const bool hadZip = wxFileExists(zipPath);
    if (!EnsureManifestZip(projectBase, zipPath))
    {
        if (log)
        {
            log->Log(_("Plugin manifest zip is missing in the project folder."));
            log->Log(_("Expected: ") + zipPath);
            log->Log(_("Build the project (zip is created in post-build from manifest.xml), "
                     "or create the zip manually before Run."));
        }
        return cbRunnerRunResult::Unavailable;
    }

    if (log && !hadZip)
        log->Log(_("Created manifest zip before install: ") + zipPath);

    const int answer = cbMessageBox(
        wxString::Format(
            _("Install plugin \"%s\" into your user Code::Blocks profile?\n\n")
            + _("- %s\n")
            + _("- %s\n\n")
            + _("The installation directory is not modified. Restart Code::Blocks after install ")
            + _("to load the new plugin.\n\n")
            + _("A backup of any previous version is kept as .cbrollback until the new plugin "
               "loads successfully after restart."),
            basename,
            ConfigManager::GetFolder(sdPluginsUser) + wxFILE_SEP_PATH + basename
                + FileFilters::DYNAMICLIB_DOT_EXT,
            ConfigManager::GetFolder(sdDataUser) + wxFILE_SEP_PATH + basename + wxT(".zip")),
        _("Install plugin"),
        wxYES_NO | wxICON_QUESTION | wxNO_DEFAULT);

    if (answer != wxID_YES)
    {
        if (log)
            log->Log(_("Plugin install declined; user plugin folder unchanged."));
        return cbRunnerRunResult::Handled;
    }

    m_doInstall = true;
    m_basename = basename;
    m_srcDll = dllPath;
    m_srcZip = zipPath;
    return cbRunnerRunResult::Handled;
}

cbRunnerRunResult PluginWinInstallRunner::Run()
{
    if (!m_doInstall)
        return cbRunnerRunResult::Handled;

    wxString error;
    if (!InstallUserLocalPlugin(m_srcDll, m_srcZip, m_basename, &error))
    {
        Manager::Get()->GetLogManager()->Log(error, Logger::error);
        cbMessageBox(error, _("Plugin install failed"), wxOK | wxICON_ERROR);
        return cbRunnerRunResult::Failed;
    }

    const wxString dstDll = ConfigManager::GetFolder(sdPluginsUser) + wxFILE_SEP_PATH + m_basename
                              + FileFilters::DYNAMICLIB_DOT_EXT;
    const wxString dstZip =
        ConfigManager::GetFolder(sdDataUser) + wxFILE_SEP_PATH + m_basename + wxT(".zip");

    Manager::Get()->GetLogManager()->Log(
        _("Plugin installed to your user profile. Restart Code::Blocks to load it."),
        Logger::info);
    Manager::Get()->GetLogManager()->Log(dstDll, Logger::info);
    Manager::Get()->GetLogManager()->Log(dstZip, Logger::info);

    cbMessageBox(
        wxString::Format(
            _("The plugin was installed under your user Code::Blocks data folder:\n\n"
              "%s\n"
              "%s\n\n"
              "Please quit and restart Code::Blocks to load it.\n"
              "(Plugins are not loaded or replaced while the IDE is running.)\n\n"
              "If a previous version existed, its files were saved as .cbrollback and will be "
              "removed after the new plugin loads successfully."),
            dstDll,
            dstZip),
        _("Install complete"),
        wxOK | wxICON_INFORMATION);

    m_doInstall = false;
    return cbRunnerRunResult::Handled;
}

#endif // __WXMSW__