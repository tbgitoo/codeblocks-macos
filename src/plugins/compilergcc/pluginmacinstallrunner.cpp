/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#include "sdk.h"

#ifdef __WXMAC__

#ifndef CB_PRECOMP
    #include "cbproject.h"
    #include "configmanager.h"
    #include "filefilters.h"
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

bool AdHocSignDylib(const wxString& dylibPath, wxString* errorMessage)
{
    wxArrayString output;
    wxArrayString errors;
    const wxString cmd = wxString::Format(wxT("codesign --force --sign - \"%s\""), dylibPath);
    const long rc = wxExecute(cmd, output, errors, wxEXEC_SYNC);
    if (rc != 0)
    {
        if (errorMessage)
        {
            *errorMessage = _("codesign failed for the plugin dylib (exit code ")
                            + wxString::Format(wxT("%ld"), rc) + _(").");
            if (!errors.empty())
                *errorMessage << _("\n") << errors[0];
        }
        return false;
    }
    return true;
}

bool RollbackPair(const wxString& finalPath, const wxString& backupPath, bool hadBackup)
{
    if (wxFileExists(finalPath))
        wxRemoveFile(finalPath);
    if (hadBackup && wxFileExists(backupPath))
        return wxRename(backupPath, finalPath);
    return !hadBackup;
}

wxString ResolveTargetOutputAbsolute(cbProject* project, ProjectBuildTarget* target)
{
    wxString out = UnixFilename(target->GetOutputFilename(), wxPATH_UNIX);
    Manager::Get()->GetMacrosManager()->ReplaceEnvVars(out);
    wxFileName fn(out);
    if (fn.IsRelative())
        fn.MakeAbsolute(project->GetBasePath());
    return fn.GetFullPath();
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

    if (!AdHocSignDylib(srcDylib, errorMessage))
        return false;

    const wxString pluginDir = ConfigManager::GetFolder(sdPluginsUser);
    const wxString dataDir = ConfigManager::GetFolder(sdDataUser);
    const wxString dstDylib = UnixFilename(pluginDir + wxFILE_SEP_PATH + basename
                                           + FileFilters::DYNAMICLIB_DOT_EXT);
    const wxString dstZip = UnixFilename(dataDir + wxFILE_SEP_PATH + basename + wxT(".zip"));

    const wxString stagDylib = dstDylib + wxT(".cbstaging");
    const wxString stagZip = dstZip + wxT(".cbstaging");
    const wxString bakDylib = dstDylib + wxT(".cbrollback");
    const wxString bakZip = dstZip + wxT(".cbrollback");

    wxRemoveFile(stagDylib);
    wxRemoveFile(stagZip);

    if (!wxCopyFile(srcDylib, stagDylib, true))
    {
        if (errorMessage)
            *errorMessage = _("Could not stage plugin dylib for install.");
        return false;
    }
    if (!wxCopyFile(srcZip, stagZip, true))
    {
        wxRemoveFile(stagDylib);
        if (errorMessage)
            *errorMessage = _("Could not stage plugin manifest zip for install.");
        return false;
    }

    const bool hadDylib = wxFileExists(dstDylib);
    const bool hadZip = wxFileExists(dstZip);

    if (hadDylib)
    {
        wxRemoveFile(bakDylib);
        if (!wxRename(dstDylib, bakDylib))
        {
            wxRemoveFile(stagDylib);
            wxRemoveFile(stagZip);
            if (errorMessage)
                *errorMessage = _("Could not back up the existing installed plugin dylib.");
            return false;
        }
    }
    if (hadZip)
    {
        wxRemoveFile(bakZip);
        if (!wxRename(dstZip, bakZip))
        {
            if (hadDylib)
                RollbackPair(dstDylib, bakDylib, true);
            wxRemoveFile(stagDylib);
            wxRemoveFile(stagZip);
            if (errorMessage)
                *errorMessage = _("Could not back up the existing plugin manifest zip.");
            return false;
        }
    }

    if (!wxRename(stagDylib, dstDylib))
    {
        if (hadZip)
            RollbackPair(dstZip, bakZip, true);
        if (hadDylib)
            RollbackPair(dstDylib, bakDylib, true);
        wxRemoveFile(stagZip);
        if (errorMessage)
            *errorMessage = _("Could not install plugin dylib.");
        return false;
    }

    if (!wxRename(stagZip, dstZip))
    {
        wxRemoveFile(dstDylib);
        if (hadDylib)
            RollbackPair(dstDylib, bakDylib, true);
        if (hadZip)
            RollbackPair(dstZip, bakZip, true);
        wxRemoveFile(stagZip);
        if (errorMessage)
            *errorMessage = _("Could not install plugin manifest zip.");
        return false;
    }

    wxRemoveFile(bakDylib);
    wxRemoveFile(bakZip);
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

    const wxString dylibPath = ResolveTargetOutputAbsolute(project, target);
    if (!wxFileExists(dylibPath))
    {
        if (log)
            log->Log(_("Plugin dylib not found. Build the project first, then use Run again."));
        return cbRunnerRunResult::Unavailable;
    }

    const wxString basename = wxFileName(dylibPath).GetName();
    wxFileName zipFn(basename + wxT(".zip"));
    zipFn.MakeAbsolute(project->GetBasePath());
    const wxString zipPath = zipFn.GetFullPath();

    if (!wxFileExists(zipPath))
    {
        if (log)
        {
            log->Log(_("Plugin manifest zip not found next to the project."));
            log->Log(_("Expected: ") + zipPath);
        }
        return cbRunnerRunResult::Unavailable;
    }

    const int answer = cbMessageBox(
        wxString::Format(
            _("Install plugin \"%s\" into your user Code::Blocks profile?\n\n")
            + _("• %s\n")
            + _("• %s\n\n")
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
        return cbRunnerRunResult::Failed;
    }

    Manager::Get()->GetLogManager()->Log(
        _("Plugin installed to your user profile. Restart Code::Blocks to load it."),
        cltNormal);

    cbMessageBox(
        _("The plugin was installed under your user Code::Blocks data folder.\n\n")
        _("Please quit and restart Code::Blocks to load it.\n")
        _("(Plugins are not loaded or replaced while the IDE is running.)"),
        _("Install complete"),
        wxOK | wxICON_INFORMATION);

    m_doInstall = false;
    return cbRunnerRunResult::Handled;
}

#endif // __WXMAC__