/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef PLUGIN_WIN_INSTALL_RUNNER_H
#define PLUGIN_WIN_INSTALL_RUNNER_H

#include "cbrunner.h"

#ifdef __WXMSW__

class PluginWinInstallRunner : public cbRunner
{
public:
    cbRunnerId GetId() const override;
    wxString GetName() const override;
    bool Accepts(const cbProject* project) const override;

    cbRunnerRunResult Prepare(cbProject* project,
                               ProjectBuildTarget* target,
                               cbRunnerLog* log) override;
    cbRunnerRunResult Run() override;

    static bool ProjectIsWinPluginWizardProject(const cbProject* project);

    /// User-local install (no PluginManager::InstallPlugin / no live load).
    static bool InstallUserLocalPlugin(const wxString& srcDll,
                                       const wxString& srcZip,
                                       const wxString& basename,
                                       wxString* errorMessage);

    /// Recovery + activation-gated rollback cleanup (cbEVT_APP_STARTUP_DONE).
    static void OnApplicationStartupDone();

private:
    bool        m_doInstall = false;
    wxString    m_basename;
    wxString    m_srcDll;
    wxString    m_srcZip;
};

#endif // __WXMSW__

#endif // PLUGIN_WIN_INSTALL_RUNNER_H