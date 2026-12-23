/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#ifdef __WXMAC__

#include "filefilters.h"

#ifndef CB_PRECOMP
    #include "cbproject.h"
    #include "configmanager.h"
    #include "globals.h"
    #include "macrosmanager.h"
    #include "projectbuildtarget.h"
#endif

#include <tinyxml.h>

#include "pluginmacinstallrunner.h"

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
    // wxWidgets 3.x: argv strings are not modified.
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

bool AdHocSignDylib(const wxString& dylibPath, wxString* errorMessage)
{
    wxChar* argv[6];
    argv[0] = const_cast<wxChar*>(wxT("/usr/bin/codesign"));
    argv[1] = const_cast<wxChar*>(wxT("--force"));
    argv[2] = const_cast<wxChar*>(wxT("--sign"));
    argv[3] = const_cast<wxChar*>(wxT("-"));
    argv[4] = const_cast<wxChar*>(dylibPath.wx_str());
    argv[5] = nullptr;
    return RunArgvSync(argv, errorMessage, _("codesign failed for the plugin dylib"));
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

bool MoveAsideExistingFile(const wxString& finalPath,
                           const wxString& backupPath,
                           wxString* errorMessage,
                           const wxString& what)
{
    wxRemoveFile(backupPath);
    if (!wxFileExists(finalPath))
        return true;

    if (wxRename(finalPath, backupPath))
        return true;

    if (wxCopyFile(finalPath, backupPath, true) && wxRemoveFile(finalPath))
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

wxString ResolveBuiltDylibAbsolute(cbProject* project, ProjectBuildTarget* target)
{
    wxString out;
    if (target->GetTargetType() == ttDynamicLib)
        out = UnixFilename(target->GetDynamicLibFilename(), wxPATH_UNIX);
    else
        out = UnixFilename(target->GetOutputFilename(), wxPATH_UNIX);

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

    const wxString manifestPath = UnixFilename(projectBase + wxFILE_SEP_PATH + wxT("manifest.xml"),
                                               wxPATH_UNIX);
    if (!wxFileExists(manifestPath))
        return false;

    wxString zipError;
    wxChar* argv[5];
    argv[0] = const_cast<wxChar*>(wxT("/usr/bin/zip"));
    argv[1] = const_cast<wxChar*>(wxT("-j9"));
    argv[2] = const_cast<wxChar*>(zipPath.wx_str());
    argv[3] = const_cast<wxChar*>(manifestPath.wx_str());
    argv[4] = nullptr;
    if (!RunArgvSync(argv, &zipError, _("zip failed while creating the plugin manifest archive")))
        return false;
    return wxFileExists(zipPath);
}

} // namespace

bool PluginMacInstallRunner::ProjectIsMacPluginWizardProject(const cbProject* project)
{
    if (!project)
        return false;

    if (ExtensionNodeTrue(project, "cb_plugin_wizard", "macos", "true"))
        return true;

    if (!project->GetVar(wxT("cb_host_app")).empty())
    {
        const ProjectBuildTarget* t = project->GetBuildTarget(project->GetActiveBuildTarget());
        if (t && t->GetTargetType() == ttDynamicLib)
            return true;
    }

    return false;
}

bool PluginMacInstallRunner::InstallUserLocalPlugin(const wxString& srcDylib,
                                                    const wxString& srcZip,
                                                    const wxString& basename,
                                                    wxString* errorMessage)
{
    if (basename.empty() || !wxFileExists(srcDylib) || !wxFileExists(srcZip))
    {
        if (errorMessage)
            *errorMessage = _("Plugin build outputs are missing (dylib or manifest zip).");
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

    const wxString dstDylib = UnixFilename(pluginDir + wxFILE_SEP_PATH + basename
                                           + FileFilters::DYNAMICLIB_DOT_EXT);
    const wxString dstZip = UnixFilename(dataDir + wxFILE_SEP_PATH + basename + wxT(".zip"));
    const wxString bakDylib = dstDylib + wxT(".cbrollback");
    const wxString bakZip = dstZip + wxT(".cbrollback");

    wxRemoveFile(bakDylib);
    wxRemoveFile(bakZip);

    bool hadDylib = false;
    bool hadZip = false;
    if (!InstallFileCopy(srcDylib,
                         dstDylib,
                         &hadDylib,
                         bakDylib,
                         errorMessage,
                         _("Could not install plugin dylib.")))
    {
        return false;
    }

    if (!AdHocSignDylib(dstDylib, errorMessage))
    {
        wxRemoveFile(dstDylib);
        RollbackPair(dstDylib, bakDylib, hadDylib);
        return false;
    }

    if (!InstallFileCopy(srcZip,
                         dstZip,
                         &hadZip,
                         bakZip,
                         errorMessage,
                         _("Could not install plugin manifest zip.")))
    {
        wxRemoveFile(dstDylib);
        RollbackPair(dstDylib, bakDylib, hadDylib);
        return false;
    }

    wxRemoveFile(bakDylib);
    wxRemoveFile(bakZip);

    if (!wxFileExists(dstDylib) || !wxFileExists(dstZip))
    {
        if (errorMessage)
        {
            errorMessage->Printf(
                _("Plugin install incomplete.\n"
                  "Expected:\n"
                  "  %s\n"
                  "  %s"),
                dstDylib,
                dstZip);
        }
        return false;
    }

    return true;
}

cbRunnerId PluginMacInstallRunner::GetId() const
{
    return wxT("org.codeblocks.cbplugin.macos.userinstall");
}

wxString PluginMacInstallRunner::GetName() const
{
    return _("Code::Blocks plugin user install (macOS)");
}

bool PluginMacInstallRunner::Accepts(const cbProject* project) const
{
    if (!ProjectIsMacPluginWizardProject(project))
        return false;

    const ProjectBuildTarget* target = project->GetBuildTarget(project->GetActiveBuildTarget());
    return target && target->GetTargetType() == ttDynamicLib;
}

cbRunnerRunResult PluginMacInstallRunner::Prepare(cbProject* project,
                                                   ProjectBuildTarget* target,
                                                   cbRunnerLog* log)
{
    m_doInstall = false;
    m_basename.clear();
    m_srcDylib.clear();
    m_srcZip.clear();

    if (!project || !target)
    {
        if (log)
            log->Log(_("Plugin install requires an active project and build target."));
        return cbRunnerRunResult::Failed;
    }

    if (log)
        log->Log(_("Runner: ") + GetName());

    const wxString dylibPath = ResolveBuiltDylibAbsolute(project, target);
    if (!wxFileExists(dylibPath))
    {
        if (log)
        {
            log->Log(_("Plugin dylib not found. Build the project first (post-build must create "
                       "the .zip), then use Run again."));
            log->Log(_("Expected dylib near the project, e.g. ") + dylibPath);
        }
        return cbRunnerRunResult::Unavailable;
    }

    const wxString basename = wxFileName(dylibPath).GetName();
    const wxString projectBase = UnixFilename(project->GetBasePath(), wxPATH_UNIX);
    const wxString zipPath = UnixFilename(projectBase + wxFILE_SEP_PATH + basename + wxT(".zip"),
                                          wxPATH_UNIX);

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
            + _("The application bundle is not modified. Restart Code::Blocks after install ")
            + _("to load the new plugin."),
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
    m_srcDylib = dylibPath;
    m_srcZip = zipPath;
    return cbRunnerRunResult::Handled;
}

cbRunnerRunResult PluginMacInstallRunner::Run()
{
    if (!m_doInstall)
        return cbRunnerRunResult::Handled;

    wxString error;
    if (!InstallUserLocalPlugin(m_srcDylib, m_srcZip, m_basename, &error))
    {
        Manager::Get()->GetLogManager()->Log(error, cltError);
        cbMessageBox(error, _("Plugin install failed"), wxOK | wxICON_ERROR);
        return cbRunnerRunResult::Failed;
    }

    const wxString dstDylib = UnixFilename(
        ConfigManager::GetFolder(sdPluginsUser) + wxFILE_SEP_PATH + m_basename
        + FileFilters::DYNAMICLIB_DOT_EXT);
    const wxString dstZip = UnixFilename(
        ConfigManager::GetFolder(sdDataUser) + wxFILE_SEP_PATH + m_basename + wxT(".zip"));

    Manager::Get()->GetLogManager()->Log(
        _("Plugin installed to your user profile. Restart Code::Blocks to load it."),
        cltNormal);
    Manager::Get()->GetLogManager()->Log(dstDylib, cltNormal);
    Manager::Get()->GetLogManager()->Log(dstZip, cltNormal);

    cbMessageBox(
        wxString::Format(
            _("The plugin was installed under your user Code::Blocks data folder:\n\n"
              "%s\n"
              "%s\n\n"
              "Please quit and restart Code::Blocks to load it.\n"
              "(Plugins are not loaded or replaced while the IDE is running.)"),
            dstDylib,
            dstZip),
        _("Install complete"),
        wxOK | wxICON_INFORMATION);

    m_doInstall = false;
    return cbRunnerRunResult::Handled;
}

#endif // __WXMAC__