/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 *
 * $Revision$
 * $Id$
 * $HeadURL$
 */

#include "sdk.h"

#ifndef CB_PRECOMP
    #include <wx/app.h>
    #include <wx/toolbar.h>
    #include <wx/frame.h> // GetMenuBar
    #include <wx/gauge.h> // Needs to be before compilergcc.h if NOPCH on wxMSW
    #include <wx/listctrl.h>
    #include <wx/xrc/xmlres.h>
    #include <wx/sizer.h>
    #include <wx/button.h>
    #include <wx/stattext.h>
    #include <wx/statline.h>
    #include <wx/ffile.h>
    #include <wx/utils.h>

    #include "prep.h"
    #include "manager.h"
    #include "sdk_events.h"
    #include "pipedprocess.h"
    #include "configmanager.h"
    #include "compilercommandgenerator.h"
    #include "logmanager.h"
    #include "macrosmanager.h"
    #include "projectmanager.h"
    #include "editormanager.h"
    #include "scriptingmanager.h"
    #include "configurationpanel.h"
    #include "pluginmanager.h"
    #include "cbeditor.h"
    #include "infowindow.h"
    #include "globals.h"
#endif

#include "cbrunner.h"
#include "runnermanager.h"

#include <wx/uri.h>
#include <wx/xml/xml.h>
#include <wx/msgdlg.h>
#ifdef __WXMSW__
#include <windows.h>
#include <tlhelp32.h>
#include <vector>
#endif

#include "annoyingdialog.h"
#include "debuggermanager.h"
#include "filefilters.h"
#include "incremental_select_helper.h"
#include "programconsole.h"
#include "debuggeedescription.h"

#include "compilergcc.h"
#include "compileroptionsdlg.h"
#include "directcommands.h"
#include "cbart_provider.h"
#include "cbworkspace.h"
#include "cbstyledtextctrl.h"
#include "scripting/bindings/sc_utils.h"
#include "scripting/bindings/sc_typeinfo_all.h"

#include "compilerMINGW.h"
#include "compilerGNUARM.h"
#include "compilerMSVC.h"
#include "compilerMSVC8.h"
#include "compilerMSVC10.h"
#include "compilerMSVC17.h"
#include "compilerOW.h"
#include "compilerGNUARM.h"
#include "compilerCYGWIN.h"
#include "compilerLCC.h"
#include "compilerKeilC51.h"
#include "compilerIAR.h"
#include "compilerICC.h"
#include "compilerGDC.h"
#include "compilerGNUFortran.h"
#include "compilerG95.h"
#include "compilerXML.h"

namespace ScriptBindings
{
    static int gBuildLogId = -1;

    // global funcs
    SQInteger gBuildLog(HSQUIRRELVM v)
    {
        // env table, msg
        ExtractParams2<SkipParam, const wxString *> extractor(v);
        if (!extractor.Process("LogBuild"))
            return extractor.ErrorMessage();

        Manager::Get()->GetLogManager()->Log(*extractor.p1, gBuildLogId);
        return 0;
    }
}

const int idBuildLog = wxNewId();

class BuildLogger : public TextCtrlLogger
{
    wxPanel* panel;
    wxBoxSizer* sizer;
public:
    wxGauge* progress;

    BuildLogger() : TextCtrlLogger(true), panel(nullptr), sizer(nullptr), progress(nullptr) {}

    void UpdateSettings() override
    {
        TextCtrlLogger::UpdateSettings();

        style[caption].SetAlignment(wxTEXT_ALIGNMENT_DEFAULT);
        style[caption].SetFont(style[error].GetFont());
        style[error].SetFont(style[info].GetFont());
    }

    wxWindow* CreateControl(wxWindow* parent) override
    {
        panel = new wxPanel(parent);

        TextCtrlLogger::CreateControl(panel);
        control->SetId(idBuildLog);

        sizer = new wxBoxSizer(wxVERTICAL);
        sizer->Add(control, 1, wxEXPAND, 0);
        panel->SetSizer(sizer);

        return panel;
    }

    void AddBuildProgressBar()
    {
        if (!progress)
        {
            progress = new wxGauge(panel, -1, 0, wxDefaultPosition, wxSize(-1, 12));
            sizer->Add(progress, 0, wxEXPAND);
            sizer->Layout();
        }
    }

    void RemoveBuildProgressBar()
    {
        if (progress)
        {
            sizer->Detach(progress);
            progress->Destroy();
            progress = nullptr;
            sizer->Layout();
        }
    }

    void OpenLink(long urlStart, long urlEnd)
    {
        if (!control)
            return;
        wxString url = control->GetRange(urlStart, urlEnd);
        if (platform::windows && url.StartsWith("file://"))
            url.Remove(0, 7);
        cbMimePlugin* p = Manager::Get()->GetPluginManager()->GetMIMEHandlerForFile(url);
        if (p)
            p->OpenFile(url);
        else
            wxLaunchDefaultBrowser(url);
    }
};

namespace
{
    PluginRegistrant<CompilerGCC> reg("Compiler");

    static const wxString strCONSOLE_RUNNER(platform::windows ? "cb_console_runner.exe" : "cb_console_runner");
    static const wxString strSLASH("/");
    static const wxString strSPACE(" ");
    static const wxString strQUOTE(platform::windows ? "\"" : "'");
}

// menu IDS
// just because we don't know other plugins' used identifiers,
// we use wxNewId() to generate a guaranteed unique ID ;), instead of enum
// (don't forget that, especially in a plugin)
int idTimerPollCompiler                            = XRCID("idTimerPollCompiler");
int idMenuCompile                                  = XRCID("idCompilerMenuCompile");
int idMenuCompileTarget                            = wxNewId();
int idMenuCompileFromProjectManager                = wxNewId();
int idMenuProjectCompilerOptions                   = wxNewId();
int idMenuProjectCompilerOptionsFromProjectManager = wxNewId();
int idMenuTargetCompilerOptions                    = wxNewId();
int idMenuTargetCompilerOptionsSub                 = wxNewId();
int idMenuCompileFile                              = XRCID("idCompilerMenuCompileFile");
int idMenuCompileFileFromProjectManager            = wxNewId();
int idMenuCleanFileFromProjectManager              = wxNewId();
int idMenuRebuild                                  = XRCID("idCompilerMenuRebuild");
int idMenuRebuildTarget                            = wxNewId();
int idMenuRebuildFromProjectManager                = wxNewId();
int idMenuClean                                    = XRCID("idCompilerMenuClean");
int idMenuBuildWorkspace                           = XRCID("idCompilerMenuBuildWorkspace");
int idMenuRebuildWorkspace                         = XRCID("idCompilerMenuRebuildWorkspace");
int idMenuCleanWorkspace                           = XRCID("idCompilerMenuCleanWorkspace");
int idMenuCleanTarget                              = wxNewId();
int idMenuCleanFromProjectManager                  = wxNewId();
int idMenuCompileAndRun                            = XRCID("idCompilerMenuCompileAndRun");
int idMenuRun                                      = XRCID("idCompilerMenuRun");
int idMenuKillProcess                              = XRCID("idCompilerMenuKillProcess");
int idMenuSilent                                   = XRCID("idCompilerMenuSilent");
int idMenuSelectTarget                             = XRCID("idCompilerMenuSelectTarget");

// Limit the number of menu items to try to make them all visible on the screen.
// Scrolling menus is not the best user experience.
const int maxTargetInMenus = 40;
int idMenuSelectTargetOther[maxTargetInMenus]; // initialized in ctor
int idMenuSelectTargetDialog                       = XRCID("idMenuSelectTargetDialog");
int idMenuSelectTargetHasMore                      = wxNewId();

int idMenuNextError                                = XRCID("idCompilerMenuNextError");
int idMenuPreviousError                            = XRCID("idCompilerMenuPreviousError");
int idMenuClearErrors                              = XRCID("idCompilerMenuClearErrors");
int idMenuSettings                                 = XRCID("idCompilerMenuSettings");

int idToolTarget                                   = XRCID("idToolTarget");

int idGCCProcess = wxNewId();

BEGIN_EVENT_TABLE(CompilerGCC, cbCompilerPlugin)
    EVT_UPDATE_UI(idMenuCompile,                       CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCompileTarget,                 CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCompileFromProjectManager,     CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuProjectCompilerOptions,        CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuTargetCompilerOptions,         CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuTargetCompilerOptionsSub,      CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCompileFile,                   CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCompileFileFromProjectManager, CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCleanFileFromProjectManager,   CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuRebuild,                       CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuRebuildTarget,                 CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuRebuildFromProjectManager,     CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuBuildWorkspace,                CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuRebuildWorkspace,              CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuClean,                         CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCleanWorkspace,                CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCleanTarget,                   CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCleanFromProjectManager,       CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuCompileAndRun,                 CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuRun,                           CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuKillProcess,                   CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuSelectTarget,                  CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuNextError,                     CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuPreviousError,                 CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuClearErrors,                   CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuSettings,                      CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idToolTarget,                        CompilerGCC::OnUpdateUI)
    EVT_UPDATE_UI(idMenuSelectTargetDialog,            CompilerGCC::OnUpdateUI)

    EVT_IDLE(                                       CompilerGCC::OnIdle)
    EVT_TIMER(idTimerPollCompiler,                  CompilerGCC::OnTimer)

    EVT_MENU(idMenuRun,                             CompilerGCC::Dispatcher)
    EVT_MENU(idMenuCompileAndRun,                   CompilerGCC::Dispatcher)
    EVT_MENU(idMenuCompile,                         CompilerGCC::Dispatcher)
    EVT_MENU(idMenuCompileFromProjectManager,       CompilerGCC::Dispatcher)
    EVT_MENU(idMenuCompileFile,                     CompilerGCC::Dispatcher)
    EVT_MENU(idMenuCompileFileFromProjectManager,   CompilerGCC::Dispatcher)
    EVT_MENU(idMenuCleanFileFromProjectManager,     CompilerGCC::Dispatcher)
    EVT_MENU(idMenuRebuild,                         CompilerGCC::Dispatcher)
    EVT_MENU(idMenuRebuildFromProjectManager,       CompilerGCC::Dispatcher)
    EVT_MENU(idMenuBuildWorkspace,                  CompilerGCC::Dispatcher)
    EVT_MENU(idMenuRebuildWorkspace,                CompilerGCC::Dispatcher)
    EVT_MENU(idMenuProjectCompilerOptions,          CompilerGCC::Dispatcher)
    EVT_MENU(idMenuProjectCompilerOptionsFromProjectManager, CompilerGCC::Dispatcher)
    EVT_MENU(idMenuTargetCompilerOptions,           CompilerGCC::Dispatcher)
    EVT_MENU(idMenuClean,                           CompilerGCC::Dispatcher)
    EVT_MENU(idMenuCleanWorkspace,                  CompilerGCC::Dispatcher)
    EVT_MENU(idMenuCleanFromProjectManager,         CompilerGCC::Dispatcher)
    EVT_MENU(idMenuKillProcess,                     CompilerGCC::Dispatcher)
    EVT_MENU(idMenuSilent,                          CompilerGCC::Dispatcher)
    EVT_MENU(idMenuNextError,                       CompilerGCC::Dispatcher)
    EVT_MENU(idMenuPreviousError,                   CompilerGCC::Dispatcher)
    EVT_MENU(idMenuClearErrors,                     CompilerGCC::Dispatcher)
    EVT_MENU(idMenuSettings,                        CompilerGCC::Dispatcher)

    EVT_TEXT_URL(idBuildLog,                        CompilerGCC::TextURL)

    EVT_CHOICE(idToolTarget,                        CompilerGCC::OnSelectTarget)
    EVT_MENU(idMenuSelectTargetDialog,              CompilerGCC::OnSelectTarget)

    EVT_PIPEDPROCESS_STDOUT(idGCCProcess, CompilerGCC::OnGCCOutput)
    EVT_PIPEDPROCESS_STDERR(idGCCProcess, CompilerGCC::OnGCCError)
    EVT_PIPEDPROCESS_TERMINATED(idGCCProcess, CompilerGCC::OnGCCTerminated)
END_EVENT_TABLE()

CompilerGCC::CompilerGCC() :
    m_RealTargetsStartIndex(0),
    m_RealTargetIndex(0),
    m_PageIndex(-1),
    m_ListPageIndex(-1),
    m_Menu(nullptr),
    m_TargetMenu(nullptr),
    m_TargetIndex(-1),
    m_pErrorsMenu(nullptr),
    m_pProject(nullptr),
    m_pTbar(nullptr),
    m_pLog(nullptr),
    m_pListLog(nullptr),
    m_pToolTarget(nullptr),
    m_RunAfterCompile(false),
    m_RunAfterCompileRoute(asrProject),
    m_RunAfterCompileRunnerOwned(false),
    m_RunAfterCompileRunnerId(wxEmptyString),
    m_LastExitCode(0),
    m_NotifiedMaxErrors(false),
    m_NotifiedSilenceCompilerLog(false),
    m_pBuildingProject(nullptr),
    m_BuildJob(bjIdle),
    m_NextBuildState(bsNone),
    m_pLastBuildingProject(nullptr),
    m_pLastBuildingTarget(nullptr),
    m_Clean(false),
    m_Build(false),
    m_LastBuildStep(true),
    m_RunTargetPostBuild(false),
    m_RunProjectPostBuild(false),
    m_IsWorkspaceOperation(false),
    m_LogBuildProgressPercentage(false),
    m_pArtProvider(nullptr)
{
    if (!Manager::LoadResource("compiler.zip"))
        NotifyMissingFile("compiler.zip");

    m_StartedEventSent = false;
}

CompilerGCC::~CompilerGCC()
{
}

void CompilerGCC::OnAttach()
{
    // reset all vars
    m_RealTargetsStartIndex = 0;
    m_RealTargetIndex = 0;
    m_PageIndex = -1;
    m_ListPageIndex = -1;
    m_Menu = nullptr;
    m_TargetMenu = nullptr;
    m_TargetIndex = -1;
    m_pErrorsMenu = nullptr;
    m_pProject = nullptr;
    m_pTbar = nullptr;
    m_pLog = nullptr;
    m_pListLog = nullptr;
    m_pToolTarget = nullptr;
    ClearRunAfterCompileContinuation();
    m_LastExitCode = 0;
    m_NotifiedMaxErrors = false;
    m_NotifiedSilenceCompilerLog = false;
    m_pBuildingProject = nullptr;
    m_BuildJob = bjIdle;
    m_NextBuildState = bsNone;
    m_pLastBuildingProject = nullptr;
    m_pLastBuildingTarget = nullptr;
    m_RunTargetPostBuild = false;
    m_RunProjectPostBuild = false;
    m_Clean = false;
    m_Build = false;
    m_LastBuildStep = true;
    m_IsWorkspaceOperation = false;
#ifdef __WXMSW__
    m_TrackedRun = TrackedConsoleRun();
    m_RecoveryReplay = rrNone;
    m_RecoveryRetryInProgress = false;
    m_RecoveryOfferDone = false;
    m_StandaloneDebugBuild = false;
#endif

    m_timerIdleWakeUp.SetOwner(this, idTimerPollCompiler);

    for (int i = 0; i < maxTargetInMenus; ++i)
        idMenuSelectTargetOther[i] = wxNewId();

    DoRegisterCompilers();

    AllocProcesses();

    LogManager* msgMan = Manager::Get()->GetLogManager();

    {
        const wxString prefix(ConfigManager::GetDataFolder() + "/compiler.zip#zip:/images");
        m_pArtProvider = new cbArtProvider(prefix);

#if wxCHECK_VERSION(3, 1, 6)
        const wxString ext(".svg");
#else
        const wxString ext(".png");
#endif

        m_pArtProvider->AddMapping("compiler/compile",     "compile"+ext);
        m_pArtProvider->AddMapping("compiler/run",         "run"+ext);
        m_pArtProvider->AddMapping("compiler/compile_run", "compilerun"+ext);
        m_pArtProvider->AddMapping("compiler/rebuild",     "rebuild"+ext);
        m_pArtProvider->AddMapping("compiler/stop",        "stop"+ext);
        m_pArtProvider->AddMapping("compiler/silent",      "silent"+ext);

        wxArtProvider::Push(m_pArtProvider);
    }

    // create compiler's log
    m_pLog = new BuildLogger();
    m_PageIndex = msgMan->SetLog(m_pLog);
    msgMan->Slot(m_PageIndex).title = _("Build log");
//    msgMan->SetBatchBuildLog(m_PageIndex);
    // set log image
    wxString prefix(ConfigManager::GetDataFolder()+"/resources.zip#zip:/images/infopane/");
#if wxCHECK_VERSION(3, 1, 6)
    wxBitmapBundle* bmp = new wxBitmapBundle(cbLoadBitmapBundleFromSVG(prefix+"svg/misc.svg", wxSize(16, 16)));
#else
    const int uiSize = Manager::Get()->GetImageSize(Manager::UIComponent::InfoPaneNotebooks);
    prefix << wxString::Format("%dx%d/", uiSize, uiSize);
    wxBitmap* bmp = new wxBitmap(cbLoadBitmap(prefix+"misc.png", wxBITMAP_TYPE_PNG));
#endif
    msgMan->Slot(m_PageIndex).icon = bmp;

    // create warnings/errors log
    wxArrayString titles;
    wxArrayInt widths;
    titles.Add(_("File"));
    titles.Add(_("Line"));
    titles.Add(_("Message"));
    widths.Add(128);
    widths.Add(48);
    widths.Add(640);

    m_pListLog = new CompilerMessages(titles, widths);
    m_pListLog->SetCompilerErrors(&m_Errors);
    m_ListPageIndex = msgMan->SetLog(m_pListLog);
    msgMan->Slot(m_ListPageIndex).title = _("Build messages");
    // set log image
#if wxCHECK_VERSION(3, 1, 6)
    bmp = new wxBitmapBundle(cbLoadBitmapBundleFromSVG(prefix+"svg/flag.svg", wxSize(16, 16)));
#else
    bmp = new wxBitmap(cbLoadBitmap(prefix+"flag.png", wxBITMAP_TYPE_PNG));
#endif
    msgMan->Slot(m_ListPageIndex).icon = bmp;

    CodeBlocksLogEvent evtAdd1(cbEVT_ADD_LOG_WINDOW, m_pLog, msgMan->Slot(m_PageIndex).title, msgMan->Slot(m_PageIndex).icon);
    Manager::Get()->ProcessEvent(evtAdd1);
    if (!Manager::IsBatchBuild())
    {
        CodeBlocksLogEvent evtAdd2(cbEVT_ADD_LOG_WINDOW, m_pListLog, msgMan->Slot(m_ListPageIndex).title, msgMan->Slot(m_ListPageIndex).icon);
        Manager::Get()->ProcessEvent(evtAdd2);
    }

    m_LogBuildProgressPercentage = Manager::Get()->GetConfigManager("compiler")->ReadBool("/build_progress/percentage", false);
    bool hasBuildProg = Manager::Get()->GetConfigManager("compiler")->ReadBool("/build_progress/bar", false);
    if (hasBuildProg)
        m_pLog->AddBuildProgressBar();

    // set default compiler for new projects
    CompilerFactory::SetDefaultCompiler(Manager::Get()->GetConfigManager("compiler")->Read("/default_compiler", "gcc"));
    LoadOptions();

    {
        // register compiler's script functions
        // make sure the VM is initialized
        ScriptingManager* scriptMgr = Manager::Get()->GetScriptingManager();
        HSQUIRRELVM vm = scriptMgr->GetVM();
        if (vm)
        {
            // FIXME (squirrel) Write documentation about this in the wiki
            ScriptBindings::PreserveTop preserveTop(vm);
            sq_pushroottable(vm);
            ScriptBindings::gBuildLogId = m_PageIndex;
            ScriptBindings::BindMethod(vm, _SC("LogBuild"), ScriptBindings::gBuildLog, nullptr);
            sq_poptop(vm);
        }
        else
            ScriptBindings::gBuildLogId = -1;
    }

    // register event sink
    Manager::Get()->RegisterEventSink(cbEVT_PROJECT_ACTIVATE,         new cbEventFunctor<CompilerGCC, CodeBlocksEvent>(this, &CompilerGCC::OnProjectActivated));
    Manager::Get()->RegisterEventSink(cbEVT_PROJECT_OPEN,             new cbEventFunctor<CompilerGCC, CodeBlocksEvent>(this, &CompilerGCC::OnProjectLoaded));
    Manager::Get()->RegisterEventSink(cbEVT_PROJECT_CLOSE,            new cbEventFunctor<CompilerGCC, CodeBlocksEvent>(this, &CompilerGCC::OnProjectUnloaded));
    Manager::Get()->RegisterEventSink(cbEVT_PROJECT_TARGETS_MODIFIED, new cbEventFunctor<CompilerGCC, CodeBlocksEvent>(this, &CompilerGCC::OnProjectActivated));
    Manager::Get()->RegisterEventSink(cbEVT_WORKSPACE_CLOSING_COMPLETE, new cbEventFunctor<CompilerGCC, CodeBlocksEvent>(this, &CompilerGCC::OnWorkspaceClosed));

    Manager::Get()->RegisterEventSink(cbEVT_COMPILE_FILE_REQUEST,     new cbEventFunctor<CompilerGCC, CodeBlocksEvent>(this, &CompilerGCC::OnCompileFileRequest));
}

void CompilerGCC::OnRelease(bool appShutDown)
{
    // disable script functions
    ScriptBindings::gBuildLogId = -1;

    // Batch builds unload CompilerGCC on shutdown; saving here would delete /sets
    // and /user_sets then rewrite them from only the compilers registered in this
    // instance, which erases settings for compilers another install may still use.
    if (!Manager::IsBatchBuild())
    {
        SaveOptions();
        Manager::Get()->GetConfigManager("compiler")->Write("/default_compiler", CompilerFactory::GetDefaultCompilerID());
    }
    LogManager* logManager = Manager::Get()->GetLogManager();
    if (logManager)
    {
        // for batch builds, the log is deleted by the manager
        if (!Manager::IsBatchBuild())
        {
            CodeBlocksLogEvent evt(cbEVT_REMOVE_LOG_WINDOW, m_pLog);
            Manager::Get()->ProcessEvent(evt);
        }

        {
            // TODO: This is wrong. We need some automatic way for this to happen!!!
            LogSlot &listSlot = logManager->Slot(m_ListPageIndex);
            delete listSlot.icon;
            listSlot.icon = nullptr;

            LogSlot &slot = logManager->Slot(m_PageIndex);
            delete slot.icon;
            slot.icon = nullptr;
        }

        m_pLog = nullptr;

        CodeBlocksLogEvent evt(cbEVT_REMOVE_LOG_WINDOW, m_pListLog);
        m_pListLog->DestroyControls();
        Manager::Get()->ProcessEvent(evt);
        m_pListLog = nullptr;
    }

    // let wx handle this on shutdown ( if we return here Valgrind will be sad :'( )
    if (!appShutDown)
        DoClearTargetMenu();

    m_timerIdleWakeUp.Stop();

    // On quit, reap build/run children before FreeProcesses so a late
    // wxExecute OnExit cannot drain closed pipes in PipedProcess::HasInput.
    if (appShutDown)
        KillProcess();

    FreeProcesses();

    CompilerFactory::UnregisterCompilers();

    wxArtProvider::Delete(m_pArtProvider);
    m_pArtProvider = nullptr;
}

int CompilerGCC::Configure(cbProject* project, ProjectBuildTarget* target, wxWindow* parent)
{
    cbConfigurationDialog dlg(parent, wxID_ANY, _("Project build options"));
    cbConfigurationPanel* panel = new CompilerOptionsDlg(&dlg, this, project, target);
    panel->SetParentDialog(&dlg);
    dlg.AttachConfigurationPanel(panel);
    PlaceWindow(&dlg);
    if (dlg.ShowModal() == wxID_OK)
    {
        SaveOptions();
        Manager::Get()->GetMacrosManager()->Reset();

        bool hasBuildProg = Manager::Get()->GetConfigManager("compiler")->ReadBool("/build_progress/bar", false);
        if (hasBuildProg)
            m_pLog->AddBuildProgressBar();
        else
            m_pLog->RemoveBuildProgressBar();

        CodeBlocksEvent settingsEvent(cbEVT_SETTINGS_CHANGED);
        settingsEvent.SetInt(int(cbSettingsType::BuildOptions));
        settingsEvent.SetProject(project);
        settingsEvent.SetBuildTargetName(target ? target->GetTitle() : wxString());
        Manager::Get()->ProcessEvent(settingsEvent);
    }
//    delete panel;
    return 0;
}

cbConfigurationPanel* CompilerGCC::GetConfigurationPanel(wxWindow* parent)
{
    CompilerOptionsDlg* dlg = new CompilerOptionsDlg(parent, this, nullptr, nullptr);
    return dlg;
}

void CompilerGCC::OnConfig(cb_unused wxCommandEvent& event)
{
    Configure(nullptr, nullptr, Manager::Get()->GetAppWindow());
}

void CompilerGCC::BuildMenu(wxMenuBar* menuBar)
{
    if (!IsAttached())
        return;

    m_Menu = Manager::Get()->LoadMenu("compiler_menu",true);

    // target selection menu
    wxMenuItem* tmpitem=m_Menu->FindItem(idMenuSelectTarget, nullptr);
    m_TargetMenu = tmpitem ? tmpitem->GetSubMenu() : new wxMenu(wxEmptyString);
    DoRecreateTargetMenu();
    //m_Menu->Append(idMenuSelectTarget, _("Select target..."), m_TargetMenu);

    // ok, now, where do we insert?
    // three possibilities here:
    // a) locate "Debug" menu and insert before it
    // b) locate "Project" menu and insert after it
    // c) if not found (?), insert at pos 5
    int finalPos = 5;
    int projMenuPos = menuBar->FindMenu(_("&Debug"));
    if (projMenuPos != wxNOT_FOUND)
        finalPos = projMenuPos;
    else
    {
        projMenuPos = menuBar->FindMenu(_("&Project"));
        if (projMenuPos != wxNOT_FOUND)
            finalPos = projMenuPos + 1;
    }
    menuBar->Insert(finalPos, m_Menu, _("&Build"));

    // now add some entries in Project menu
    projMenuPos = menuBar->FindMenu(_("&Project"));
    if (projMenuPos != wxNOT_FOUND)
    {
        wxMenu* prj = menuBar->GetMenu(projMenuPos);
        // look if we have a "Properties" item. If yes, we 'll insert
        // before it, else we 'll just append...
        size_t propsPos = prj->GetMenuItemCount(); // append
        const int idMenuProjectProperties = prj->FindItem(_("Properties..."));
        if (idMenuProjectProperties != wxNOT_FOUND)
            prj->FindChildItem(idMenuProjectProperties, &propsPos);
        prj->Insert(propsPos, idMenuProjectCompilerOptions, _("Build options..."), _("Set the project's build options"));
        prj->InsertSeparator(propsPos);
    }
}

void CompilerGCC::BuildModuleMenu(const ModuleType type, wxMenu* menu, const FileTreeData* data)
{
    if (!IsAttached())
        return;
    // we 're only interested in project manager's menus
    if (type != mtProjectManager || !menu)
        return;

    if (!CheckProject())
        return;

    if (!data || data->GetKind() == FileTreeData::ftdkUndefined)
    {
        // popup menu in empty space in ProjectManager
        if (menu->GetMenuItemCount() > 0)
            menu->AppendSeparator();
        menu->Append(idMenuBuildWorkspace,   _("Build workspace"));
        menu->Append(idMenuRebuildWorkspace, _("Rebuild workspace"));
        menu->Append(idMenuCleanWorkspace,   _("Clean workspace"));

        if (IsRunning())
        {
            menu->Enable(idMenuBuildWorkspace, false);
            menu->Enable(idMenuRebuildWorkspace, false);
            menu->Enable(idMenuCleanWorkspace, false);
        }
    }
    else if (data && data->GetKind() == FileTreeData::ftdkProject)
    {
        // popup menu on a project
        wxMenuItem* itm = menu->FindItemByPosition(menu->GetMenuItemCount() - 1);
        if (itm && !itm->IsSeparator())
            menu->AppendSeparator();
        menu->Append(idMenuCompileFromProjectManager, _("Build"));
        menu->Append(idMenuRebuildFromProjectManager, _("Rebuild"));
        menu->Append(idMenuCleanFromProjectManager,   _("Clean"));
        menu->AppendSeparator();
        menu->Append(idMenuProjectCompilerOptionsFromProjectManager, _("Build options..."));

        cbPlugin* otherRunning = Manager::Get()->GetProjectManager()->GetIsRunning();
        if (IsRunning() || (otherRunning && otherRunning != this))
        {
            menu->Enable(idMenuCompileFromProjectManager, false);
            menu->Enable(idMenuRebuildFromProjectManager, false);
            menu->Enable(idMenuCleanFromProjectManager, false);
            menu->Enable(idMenuProjectCompilerOptionsFromProjectManager, false);
        }
    }
    else if (data && data->GetKind() == FileTreeData::ftdkFile)
    {
        FileType ft = FileTypeOf(data->GetProjectFile()->relativeFilename);
        if (ft == ftSource || ft == ftHeader || ft == ftTemplateSource)
        {
            // popup menu on a compilable file
            menu->AppendSeparator();
            menu->Append(idMenuCompileFileFromProjectManager, _("Build file"));
            menu->Append(idMenuCleanFileFromProjectManager,   _("Clean file"));
            if (IsRunning())
            {
                menu->Enable(idMenuCompileFileFromProjectManager, false);
                menu->Enable(idMenuCleanFileFromProjectManager,   false);
            }
        }
    }
}

bool CompilerGCC::BuildToolBar(wxToolBar* toolBar)
{
    if (!IsAttached() || !toolBar)
        return false;

    m_pTbar = toolBar;
    Manager::Get()->AddonToolBar(toolBar, "compiler_toolbar");
    m_pToolTarget = XRCCTRL(*toolBar, "idToolTarget", wxChoice);
    toolBar->Realize();
    toolBar->SetInitialSize();
    DoRecreateTargetMenu(); // make sure the tool target combo is up-to-date
    return true;
}

void CompilerGCC::Dispatcher(wxCommandEvent& event)
{
    int eventId = event.GetId();

//    Manager::Get()->GetMessageManager()->Log("Dispatcher"));

    if (eventId == idMenuRun)
        OnRun(event);
    else if (eventId == idMenuCompileAndRun)
        OnCompileAndRun(event);
    else if (eventId == idMenuCompile)
        OnCompile(event);
    else if (eventId == idMenuCompileFromProjectManager)
        OnCompile(event);
    else if (eventId == idMenuCompileFile)
        OnCompileFile(event);
    else if (eventId == idMenuCompileFileFromProjectManager)
        OnCompileFile(event);
    else if (eventId == idMenuCleanFileFromProjectManager)
        OnCleanFile(event);
    else if (eventId == idMenuRebuild)
        OnRebuild(event);
    else if (eventId == idMenuRebuildFromProjectManager)
        OnRebuild(event);
    else if (eventId == idMenuBuildWorkspace)
        OnCompileAll(event);
    else if (eventId == idMenuRebuildWorkspace)
        OnRebuildAll(event);
    else if (   eventId == idMenuProjectCompilerOptions
             || eventId == idMenuProjectCompilerOptionsFromProjectManager )
        OnProjectCompilerOptions(event);
    else if (eventId == idMenuTargetCompilerOptions)
        OnTargetCompilerOptions(event);
    else if (eventId == idMenuClean)
        OnClean(event);
    else if (eventId == idMenuCleanWorkspace)
        OnCleanAll(event);
    else if (eventId == idMenuCleanFromProjectManager)
        OnClean(event);
    else if (eventId == idMenuKillProcess)
        OnKillProcess(event);
    else if (eventId == idMenuSilent)
        OnSilent(event);
    else if (eventId == idMenuNextError)
        OnNextError(event);
    else if (eventId == idMenuPreviousError)
        OnPreviousError(event);
    else if (eventId == idMenuClearErrors)
        OnClearErrors(event);
    else if (eventId == idMenuSettings)
        OnConfig(event);

    // Return focus to current editor
    cbEditor* ed = nullptr;
    if ( (ed = Manager::Get()->GetEditorManager()->GetBuiltinActiveEditor()) )
        ed->GetControl()->SetFocus();
}

void CompilerGCC::TextURL(wxTextUrlEvent& event)
{
    if (event.GetId() == idBuildLog && event.GetMouseEvent().ButtonDown(wxMOUSE_BTN_LEFT))
        m_pLog->OpenLink(event.GetURLStart(), event.GetURLEnd());
    else
        event.Skip();
}

void CompilerGCC::SetupEnvironment()
{
    // Special case so "No Compiler" is valid, but I'm not sure there is
    // any valid reason to continue with this function.
    // If we do continue there are wx3 asserts, because of empty paths.
    if (m_CompilerId == "null")
        return;

    Compiler* compiler = CompilerFactory::GetCompiler(m_CompilerId);
    if (!compiler)
        return;

    wxString currentPath;
    if ( !wxGetEnv("PATH", &currentPath) )
    {
        InfoWindow::Display(_("Environment error"),
                            _("Could not read the PATH environment variable!\n"
                              "This can't be good. There may be problems running\n"
                              "system commands and the application might not behave\n"
                              "the way it was designed to..."),
                            15000, 3000);
        return;
    }

//    Manager::Get()->GetLogManager()->DebugLogError("PATH environment:");
//    Manager::Get()->GetLogManager()->DebugLogError(currentPath);

    const wxString pathApp  = platform::windows ? ";" : ":";
    const wxString pathSep  = wxFileName::GetPathSeparator(); // "\" or "/"
    const bool     caseSens = !(platform::windows);

    wxString      cApp       = compiler->GetPrograms().C;
    Manager::Get()->GetMacrosManager()->ReplaceMacros(cApp);
    wxArrayString extraPaths = compiler->GetExtraPaths();
    wxString      extraPathsBinPath(wxEmptyString);

    // Get configured masterpath, expand macros and remove trailing separators
    wxString masterPath = compiler->GetMasterPath();

    Manager::Get()->GetMacrosManager()->ReplaceMacros(masterPath);
    while (   !masterPath.IsEmpty()
           && ((masterPath.Last() == '\\') || (masterPath.Last() == '/')) )
        masterPath.RemoveLast();

    // Compile new PATH list...
    wxPathList pathList;
    // [1] Pre-pend "master path" and "master path\bin"...
    if ( !masterPath.Trim().IsEmpty() ) // Would be very bad, if it *is* empty
    {
        pathList.Add(masterPath + pathSep + "bin");
        pathList.Add(masterPath); // in case there is no "bin" sub-folder
    }

    // [2] Get configured extrapath(s), expand macros and remove trailing separators
    for (size_t i = 0; i < extraPaths.GetCount(); ++i)
    {
        wxString extraPath = extraPaths[i];
        if (!extraPath.empty())
        {
            Manager::Get()->GetMacrosManager()->ReplaceMacros(extraPath);
            while (!extraPath.empty() && (extraPath.Last() == '\\' || extraPath.Last() == '/'))
                extraPath.RemoveLast();

            if (!extraPath.Trim().empty())
            {
                // Remember, if we found the C application in the extra path's:
                if (extraPathsBinPath.empty() && wxFileExists(extraPath + pathSep + cApp))
                    extraPathsBinPath = extraPath;

                pathList.Add(extraPath);
            }
        }
    }

    // [3] Append what has already been in the PATH envvar...
    // If we do it this way, paths are automatically normalized and doubles are removed
    wxPathList pathArray;
    pathArray.AddEnvList("PATH");
    pathList.Add(pathArray);

    // Try to locate the path to the C compiler:
    wxString binPath = pathList.FindAbsoluteValidPath(cApp);

    // It seems, under Win32, the above command doesn't search in paths with spaces...
    // Look directly for the file in question in masterPath if it is not already found.
    if (    binPath.IsEmpty()
        || (pathList.Index(wxPathOnly(binPath), caseSens)==wxNOT_FOUND) )
    {
        if      (wxFileExists(masterPath + pathSep + "bin" + pathSep + cApp))
            binPath = masterPath + pathSep + "bin";
        else if (wxFileExists(masterPath + pathSep + cApp))
            binPath = masterPath;
        else if (!extraPathsBinPath.IsEmpty())
            binPath = extraPathsBinPath;
    }
    else
        binPath = wxPathOnly(binPath);

    /* TODO (jens#1#): Is the above correct ?
       Or should we search in the whole systempath (pathList in this case) for the executable? */
    // Try again...
    if ((binPath.IsEmpty() || (pathList.Index(binPath, caseSens)==wxNOT_FOUND)))
    {
        InfoWindow::Display(_("Environment error"),
                            wxString::Format(_("Can't find compiler executable in your configured search paths for %s\n"), compiler->GetName()));
        Manager::Get()->GetLogManager()->DebugLogError(wxString::Format(_("Can't find compiler executable in your configured search paths (for %s)..."), compiler->GetName()));

        return; // Failed to locate compiler executable in path's as provided!
    }

    // Convert the pathList into a string to apply.
    wxString envPath(binPath); // make sure the bin-path we found is in front
    // and remove it from pathList
    pathList.Remove(binPath);
    for (size_t i=0; i<pathList.GetCount(); ++i)
        envPath += ( pathApp + pathList[i] );

//    Manager::Get()->GetLogManager()->DebugLogError("Updating compiler PATH environment:");
//    Manager::Get()->GetLogManager()->DebugLogError(envPath);

    if ( !wxSetEnv("PATH", envPath) )
    {
        InfoWindow::Display(_("Environment error"),
                            _("Can't set PATH environment variable! That's bad and the compiler might not work."));
        Manager::Get()->GetLogManager()->DebugLog("Can't set PATH environment variable! That's bad and the compiler might not work.\n");
    }
}

bool CompilerGCC::StopRunningDebugger()
{
    cbDebuggerPlugin* dbg = Manager::Get()->GetDebuggerManager()->GetActiveDebugger();
    // is the debugger running?
    if (dbg && dbg->IsRunning())
    {
        int ret = cbMessageBox(_("The debugger must be stopped to do a (re-)build.\n"
                                 "Do you want to stop the debugger now?"),
                                 _("Information"),
                                wxYES_NO | wxCANCEL | wxICON_QUESTION);
        switch (ret)
        {
            case wxID_YES:
            {
                m_pLog->Clear();
                Manager::Get()->GetLogManager()->Log(_("Stopping debugger..."), m_PageIndex);
                dbg->Stop();
                break;
            }
            case wxID_NO: // fall through
            default:
                Manager::Get()->GetLogManager()->Log(_("Aborting (re-)build."), m_PageIndex);
                return false;
        }
    }

    return true;
}

void CompilerGCC::SaveOptions()
{
    // save compiler sets
    CompilerFactory::SaveSettings();
}

void CompilerGCC::LoadOptions()
{
    // load compiler sets
    CompilerFactory::LoadSettings();
}

void CompilerGCC::DoRegisterCompilers()
{
    bool nonPlatComp = Manager::Get()->GetConfigManager("compiler")->ReadBool("/non_plat_comp", false);

    // register built-in compilers
    CompilerFactory::RegisterCompiler(new CompilerMINGW);
    if (platform::windows || nonPlatComp)
    {
        CompilerFactory::RegisterCompiler(new CompilerMSVC);
        CompilerFactory::RegisterCompiler(new CompilerMSVC8);
        CompilerFactory::RegisterCompiler(new CompilerMSVC10);
        CompilerFactory::RegisterCompiler(new CompilerMSVC17);
        CompilerFactory::RegisterCompiler(new CompilerOW);
        CompilerFactory::RegisterCompiler(new CompilerCYGWIN);
        CompilerFactory::RegisterCompiler(new CompilerLCC);
        CompilerFactory::RegisterCompiler(new CompilerKeilC51);
        CompilerFactory::RegisterCompiler(new CompilerKeilCX51);
        CompilerFactory::RegisterCompiler(new CompilerIAR("8051"));
        CompilerFactory::RegisterCompiler(new CompilerIAR("ARM"));
    }
    CompilerFactory::RegisterCompiler(new CompilerICC);
    CompilerFactory::RegisterCompiler(new CompilerGDC);
    CompilerFactory::RegisterCompiler(new CompilerGNUFortran);
    CompilerFactory::RegisterCompiler(new CompilerG95);
    if (platform::windows || platform::Linux || nonPlatComp)
        CompilerFactory::RegisterCompiler(new CompilerGNUARM);

    // register pure XML compilers
    // user paths first
    wxDir dir;
    wxString filename;
    wxArrayString compilers;
    wxString path = ConfigManager::GetFolder(sdDataUser) + "/compilers/";
    if (wxDirExists(path) && dir.Open(path))
    {
        bool ok = dir.GetFirst(&filename, "compiler_*.xml", wxDIR_FILES);
        while (ok)
        {
            compilers.Add(path + filename);
            ok = dir.GetNext(&filename);
        }
    }
    // global paths next
    path = ConfigManager::GetFolder(sdDataGlobal) + "/compilers/";
    if (wxDirExists(path) && dir.Open(path))
    {
        bool ok = dir.GetFirst(&filename, "compiler_*.xml", wxDIR_FILES);
        while (ok)
        {
            for (size_t i = 0; i < compilers.GetCount(); ++i)
            {
                if (compilers[i].EndsWith(filename))
                {
                    ok = false;
                    break;
                }
            }
            if (ok) // user compilers of the same name take precedence
                compilers.Add(path + filename);
            ok = dir.GetNext(&filename);
        }
    }
    for (size_t i = 0; i < compilers.GetCount(); ++i)
    {
        wxXmlDocument compiler;
        if (!compiler.Load(compilers[i]) || compiler.GetRoot()->GetName() != "CodeBlocks_compiler")
            Manager::Get()->GetLogManager()->Log(wxString::Format(_("Error: Invalid Code::Blocks compiler definition '%s'."), compilers[i]));
        else
        {
            bool compatible_compiler = true;
            wxString compiler_platform;
            if (!nonPlatComp && compiler.GetRoot()->GetAttribute("platform", &compiler_platform))
            {
                if (compiler_platform == "windows")
                    compatible_compiler = platform::windows;
                else if (compiler_platform == "macosx")
                    compatible_compiler = platform::macosx;
                else if (compiler_platform == "linux")
                    compatible_compiler = platform::Linux;
                else if (compiler_platform == "freebsd")
                    compatible_compiler = platform::freebsd;
                else if (compiler_platform == "netbsd")
                    compatible_compiler = platform::netbsd;
                else if (compiler_platform == "openbsd")
                    compatible_compiler = platform::openbsd;
                else if (compiler_platform == "darwin")
                    compatible_compiler = platform::darwin;
                else if (compiler_platform == "solaris")
                    compatible_compiler = platform::solaris;
                else if (compiler_platform == "unix")
                    compatible_compiler = platform::Unix;
            }
            if (compatible_compiler)
            {
                CompilerFactory::RegisterCompiler(
                  new CompilerXML(compiler.GetRoot()->GetAttribute("name", wxEmptyString),
                                  compiler.GetRoot()->GetAttribute("id",   wxEmptyString),
                                  compilers[i]));
            }
        }
    }

    // register (if any) user-copies of built-in compilers
    CompilerFactory::RegisterUserCompilers();
}

const wxString& CompilerGCC::GetCurrentCompilerID()
{
    static wxString def = wxEmptyString;
    return CompilerFactory::GetCompiler(m_CompilerId) ? m_CompilerId : def;
}

void CompilerGCC::SwitchCompiler(const wxString& id)
{
    if (!CompilerFactory::GetCompiler(id))
        return;

    m_CompilerId = id;

    SetupEnvironment();
}

void CompilerGCC::PrepareCompileFilePM(wxFileName& file)
{
    // we 're called from a menu in ProjectManager
    // let's check the selected project...
    FileTreeData* ftd = DoSwitchProjectTemporarily();
    ProjectFile* pf = ftd->GetProjectFile();
    if (!pf)
        return;

    file = pf->file;
    CheckProject();
}

void CompilerGCC::PrepareCompileFile(wxFileName& file)
{
    cbEditor* ed = Manager::Get()->GetEditorManager()->GetBuiltinActiveEditor();
    if (ed)
    {
        // make sure it is saved
        ed->Save();
        file.Assign(ed->GetFilename());

        // Now activate the project this file belongs to
        ProjectFile* pf = ed->GetProjectFile();
        if (pf)
        {
            cbProject* CurProject = pf->GetParentProject();
            if (CurProject)
            {
                Manager::Get()->GetProjectManager()->SetProject(CurProject, true);
                CheckProject();
            }
        }
    }
}

bool CompilerGCC::CheckProject()
{
    AskForActiveProject();

    // switch compiler for the project (if needed)
    if      ( m_pProject && m_pProject->GetCompilerID() != m_CompilerId)
        SwitchCompiler(m_pProject->GetCompilerID());
    // switch compiler for single file (if needed)
    else if (!m_pProject && m_CompilerId != CompilerFactory::GetDefaultCompilerID())
        SwitchCompiler(CompilerFactory::GetDefaultCompilerID());

    return (m_pProject != nullptr);
}

void CompilerGCC::AskForActiveProject()
{
    m_pProject = m_pBuildingProject
                ? m_pBuildingProject
                : Manager::Get()->GetProjectManager()->GetActiveProject();
}

bool CompilerGCC::PrepareBuildOrRunRouting(ActiveSourceRoute& routeOut, wxString& pathOut)
{
    // v2.2 M2: route by active-source ownership, not mere project existence.
    // Save → reacquire path → classify; cancel / non-source aborts standalone.
    pathOut.clear();
    AskForActiveProject();

    cbEditor* ed = Manager::Get()->GetEditorManager()->GetBuiltinActiveEditor();

    auto finishStandalone = [&]() -> bool
    {
        if (!ed->Save())
            return false;
        if (!ed->IsOK())
            return false;
        pathOut = ed->GetFilename();
        if (pathOut.empty() || FileTypeOf(pathOut) != ftSource)
        {
            LogMessage(_("Active file is not a compilable source file."), cltError);
            return false;
        }
        if (m_pProject && DebuggeeDescriptionUtil::BelongsToActiveProject(ed, pathOut))
            routeOut = asrProject;
        else
            routeOut = asrStandalone;
        return true;
    };

    if (!m_pProject)
    {
        if (!ed)
            return false;
        return finishStandalone();
    }

    // Active project exists.
    if (!ed)
    {
        // No editor: project route only if the project itself has a valid build identity.
        if (!m_pProject->GetAllowBuildWithoutSources()
            && !DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(m_pProject))
            return false;
        routeOut = asrProject;
        return true;
    }

    if (!ed->IsOK())
    {
        // Untitled / never-saved: Save As, then route by post-save membership.
        return finishStandalone();
    }

    pathOut = ed->GetFilename();
    if (FileTypeOf(pathOut) == ftSource &&
        !DebuggeeDescriptionUtil::BelongsToActiveProject(ed, pathOut))
    {
        // Standalone source while a project is open — still flush modifications.
        return finishStandalone();
    }

    routeOut = asrProject;
    return true;
}

void CompilerGCC::ClearRunAfterCompileContinuation()
{
    m_RunAfterCompile = false;
    m_RunAfterCompileRoute = asrProject;
    m_RunAfterCompilePath.clear();
    m_RunAfterCompileRunnerOwned = false;
    m_RunAfterCompileRunnerId.clear();
}

void CompilerGCC::ArmRunAfterCompile(ActiveSourceRoute route, const wxString& standalonePath)
{
    m_RunAfterCompile = true;
    m_RunAfterCompileRoute = route;
    m_RunAfterCompilePath = (route == asrStandalone) ? standalonePath : wxString();
}

int CompilerGCC::RunPrepared(ActiveSourceRoute route, const wxString& standalonePath)
{
    if (route == asrStandalone)
        return RunSingleFile(standalonePath);
    return RunActiveProjectAfterPrepare(nullptr);
}

void CompilerGCC::StartCompileFile(wxFileName file)
{
    if (m_pProject)
    {
        if (!m_pProject->SaveAllFiles())
            Manager::Get()->GetLogManager()->Log(_("Could not save all files..."));

        file.MakeRelativeTo(m_pProject->GetBasePath());
    }

    wxString fname = file.GetFullPath();
    if (!fname.IsEmpty())
    {
        CodeBlocksLogEvent evtSwitch(cbEVT_SWITCH_TO_LOG_WINDOW, m_pLog);
        Manager::Get()->ProcessEvent(evtSwitch);

        CompileFile( UnixFilename(fname) );
    }
}

wxString CompilerGCC::ProjectMakefile()
{
    AskForActiveProject();

    if (!m_pProject)
        return wxEmptyString;

    return m_pProject->GetMakefile();
}

void CompilerGCC::ClearLog(bool switchToLog)
{
    if (m_IsWorkspaceOperation)
        return;

    if (IsProcessRunning())
        return;

    if (switchToLog)
    {
        CodeBlocksLogEvent evtSwitch(cbEVT_SWITCH_TO_LOG_WINDOW, m_pLog);
        Manager::Get()->ProcessEvent(evtSwitch);
    }

    if (m_pLog)
        m_pLog->Clear();
}

FileTreeData* CompilerGCC::DoSwitchProjectTemporarily()
{
    ProjectManager* manager = Manager::Get()->GetProjectManager();
    wxTreeCtrl* tree = manager->GetUI().GetTree();
    wxTreeItemId sel = manager->GetUI().GetTreeSelection();
    FileTreeData* ftd = sel.IsOk() ? (FileTreeData*)tree->GetItemData(sel) : nullptr;
    if (!ftd)
        return nullptr;
    // We're not rebuilding the tree, so the ftd pointer is still valid after the call.
    Manager::Get()->GetProjectManager()->SetProject(ftd->GetProject(), false);
    AskForActiveProject();

    return ftd;
}

void CompilerGCC::AddToCommandQueue(const wxArrayString& commands)
{
    ProjectBuildTarget* bt = m_pBuildingProject ? m_pBuildingProject->GetBuildTarget(GetTargetIndexFromName(m_pBuildingProject, m_BuildingTargetName)) : nullptr;
    m_CurrentProgress = 0;
    m_MaxProgress = 0;
    bool isLink = false;
    bool mustWait = false;
    size_t count = commands.GetCount();
    for (size_t i = 0; i < count; ++i)
    {
        wxString cmd = commands[i];

        // logging
        if (cmd.StartsWith(COMPILER_SIMPLE_LOG))
        {
            cmd.Remove(0, COMPILER_SIMPLE_LOG.Length());
            m_CommandQueue.Add(new CompilerCommand(wxEmptyString, cmd, m_pBuildingProject, bt));
        }
        // compiler change
        else if (cmd.StartsWith(COMPILER_TARGET_CHANGE))
        {
            ; // nothing to do for now
        }
        else if (cmd.StartsWith(COMPILER_WAIT))
        {
            mustWait = true;
        }
        else if (cmd.StartsWith(COMPILER_WAIT_LINK))
        {
            isLink = true;
        }
        else
        {
            // compiler command
            CompilerCommand* p = new CompilerCommand(cmd, wxEmptyString, m_pBuildingProject, bt);
            p->mustWait = mustWait;
            p->isLink = isLink;
#ifdef __WXMSW__
            if (isLink)
            {
                if (bt && (bt->GetTargetType() == ttExecutable || bt->GetTargetType() == ttConsoleOnly))
                    p->producedExecutable = AbsoluteExecutablePath(bt);
                else if (!m_StandaloneLinkOutput.empty())
                    p->producedExecutable = m_StandaloneLinkOutput;
            }
#endif
            m_CommandQueue.Add(p);
            isLink = false;
            mustWait = false;
            ++m_MaxProgress;
        }
    }

    if (m_pLog->progress)
    {
        m_pLog->progress->SetRange(m_MaxProgress);
        m_pLog->progress->SetValue(m_CurrentProgress);
    }
}

void CompilerGCC::AllocProcesses()
{
    // create the parallel processes array
    size_t parallel_processes = Manager::Get()->GetConfigManager("compiler")->ReadInt("/parallel_processes", 0);
    if (parallel_processes == 0)
        parallel_processes = std::max(1, wxThread::GetCPUCount());
    m_CompilerProcessList.resize(parallel_processes);
    for (CompilerProcess &p : m_CompilerProcessList)
    {
        p.pProcess = nullptr;
        p.PID = 0;
        p.isRun = false;
        p.runTarget.clear();
        p.producedExecutable.clear();
    }
}

void CompilerGCC::FreeProcesses()
{
    // free the parallel processes array
    for (CompilerProcess &p : m_CompilerProcessList)
        Delete(p.pProcess);
    m_CompilerProcessList.clear();
}

bool CompilerGCC::ReAllocProcesses()
{
    FreeProcesses();
    AllocProcesses();
    return true;
}

bool CompilerGCC::IsProcessRunning(int idx) const
{
    // invalid process index
    if (m_CompilerProcessList.empty() || idx >= (int)m_CompilerProcessList.size())
        return false;

    auto slotActive = [this](const CompilerProcess& p) -> bool
    {
        if (!p.pProcess)
            return false;
#ifdef __WXMSW__
        // The console runner stays up for "Press any key" after the user's
        // program has exited. That no longer counts as a running target.
        // Program Console runs skip BeginTrackedRun(); treat an active
        // session plus this slot's run tracker as running for Stop UI.
        if (p.isRun && !m_TrackedRun.active)
        {
            if (!ProgramConsole::IsRunSessionActive())
                return false;
        }
#endif
        return true;
    };

    // specific process
    if (idx >= 0)
        return slotActive(m_CompilerProcessList.at(static_cast<size_t>(idx)));

    // any process (idx = -1)
    for (const CompilerProcess &p : m_CompilerProcessList)
    {
        if (slotActive(p))
            return true;
    }
    return false;
}

int CompilerGCC::GetNextAvailableProcessIndex() const
{
    for (size_t i = 0; i < m_CompilerProcessList.size(); ++i)
    {
        const CompilerProcess &p = m_CompilerProcessList[i];
        // A null process with a leftover PID is a leaked slot (e.g. older KillProcess);
        // treat it as free so Build / Build and Run can recover without restart.
        if (!p.pProcess)
            return static_cast<int>(i);
    }
    return -1;
}

int CompilerGCC::GetActiveProcessCount() const
{
    int count = 0;
    for (const CompilerProcess &p : m_CompilerProcessList)
    {
        if (p.pProcess)
            ++count;
    }
    return count;
}

int CompilerGCC::DoRunQueue(int timer /*= 100*/)
{
    // leave if already running
    int procIndex = GetNextAvailableProcessIndex();
    if (procIndex == -1)
        return -2;

    // if next command is linking and compilation is still in progress, abort
    if (IsProcessRunning())
    {
        CompilerCommand* cmd = m_CommandQueue.Peek();
        if (cmd && (cmd->mustWait || cmd->isLink))
            return -3;
    }

    CompilerCommand* cmd = m_CommandQueue.Next();
    if (!cmd)
    {
        if (IsProcessRunning())
            return 0;

        while (1)
        {
            // keep switching build states until we have commands to run or reach end of states
            BuildStateManagement();
            cmd = m_CommandQueue.Next();
            if (!cmd && m_BuildState == bsNone && m_NextBuildState == bsNone)
            {
                NotifyJobDone(true);
                ResetBuildState();
                if (m_RunAfterCompile)
                {
                    const ActiveSourceRoute route = m_RunAfterCompileRoute;
                    const wxString path = m_RunAfterCompilePath;
                    const bool runnerOwned = m_RunAfterCompileRunnerOwned;
                    const cbRunnerId runnerId = m_RunAfterCompileRunnerId;
                    ClearRunAfterCompileContinuation();
                    if (m_LastExitCode == 0)
                    {
                        if (runnerOwned)
                        {
                            // Step 10: execute the selected Runner exactly once (no conventional host fallback).
                            CheckProject();
                            if (!m_pProject)
                            {
                                LogMessage(_("Runner execution aborted: active project is unavailable."), cltError);
                            }
                            else
                            {
                                RunnerManager* runnerManager = Manager::Get()->GetRunnerManager();
                                cbRunner* selectedRunner = runnerManager ? runnerManager->ResolveRunner(runnerId) : nullptr;

                                if (!selectedRunner)
                                {
                                    LogMessage(_("Runner identity could not be resolved; execution not queued."), cltError);
                                }
                                else
                                {
                                    ProjectBuildTarget* target = m_pProject->GetBuildTarget(m_pProject->GetActiveBuildTarget());
                                    if (!target)
                                    {
                                        LogMessage(_("Runner execution aborted: no active build target."), cltError);
                                    }
                                    else
                                    {
                                        // Adapter: synchronous Prepare(...) output goes into the existing Build log.
                                        struct CompilerGCCRunnerLogAdapter final : public cbRunnerLog
                                        {
                                            CompilerGCC* m_gcc = nullptr;
                                            explicit CompilerGCCRunnerLogAdapter(CompilerGCC* gcc) : m_gcc(gcc) {}
                                            void Log(const wxString& message) override
                                            {
                                                if (!m_gcc)
                                                    return;
                                                m_gcc->LogMessage(message, cltNormal, ltAll);
                                            }
                                        };

                                        CompilerGCCRunnerLogAdapter logAdapter(this);
                                        const cbRunnerRunResult prep = selectedRunner->Prepare(m_pProject, target, &logAdapter);

                                        bool runCalled = false;
                                        switch (prep)
                                        {
                                            case cbRunnerRunResult::Handled:
                                                runCalled = true;
                                                break;
                                            case cbRunnerRunResult::Busy:
                                                LogMessage(_("Runner busy; execution not queued."), cltError);
                                                break;
                                            case cbRunnerRunResult::Unavailable:
                                                LogMessage(_("Runner unavailable; execution not queued."), cltError);
                                                break;
                                            case cbRunnerRunResult::Failed:
                                                LogMessage(_("Runner failed; execution not queued."), cltError);
                                                break;
                                        }

                                        if (runCalled)
                                        {
                                            const cbRunnerRunResult rr = selectedRunner->Run();
                                            switch (rr)
                                            {
                                                case cbRunnerRunResult::Handled:
                                                    break;
                                                case cbRunnerRunResult::Busy:
                                                    LogMessage(_("Runner busy; execution not queued."), cltError);
                                                    break;
                                                case cbRunnerRunResult::Unavailable:
                                                    LogMessage(_("Runner unavailable; execution not queued."), cltError);
                                                    break;
                                                case cbRunnerRunResult::Failed:
                                                    LogMessage(_("Runner failed; execution not queued."), cltError);
                                                    break;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        else if (RunPrepared(route, path) == 0)
                            DoRunQueue(timer); // Recursion
                    }
                }
                return 0;
            }

            if (cmd)
                break;
        }
    }

    wxString dir = cmd->dir;

    // log file
    bool hasLog = Manager::Get()->GetConfigManager("compiler")->ReadBool("/save_html_build_log", false);
    bool saveFull = Manager::Get()->GetConfigManager("compiler")->ReadBool("/save_html_build_log/full_command_line", false);
    if (hasLog)
    {
        if (!cmd->command.IsEmpty() && saveFull)
            LogMessage(cmd->command, cltNormal, ltFile);
        else if (!cmd->message.IsEmpty() && !saveFull)
            LogMessage(cmd->message, cltNormal, ltFile);
    }

    if (cmd->command.IsEmpty())
    {
        // log message
        if (!cmd->message.IsEmpty())
            LogMessage(cmd->message, cltNormal, ltMessages, false, false, true);

        int ret = DoRunQueue(timer); // recursion
        delete cmd;
        return ret;
    }
    else if (cmd->command.StartsWith("#run_script"))
    {
        // log message
        if (!cmd->message.IsEmpty())
            LogMessage(cmd->message, cltNormal, ltMessages, false, false, true);

        // special "run_script" command
        wxString script = cmd->command.AfterFirst(_T(' '));
        if (script.IsEmpty())
        {
            wxString msg = _("The #run_script command must be followed by a script filename");
            LogMessage(msg, cltError);
        }
        else
        {
            Manager::Get()->GetMacrosManager()->ReplaceMacros(script);
            wxString msg = _("Running script: ") + script;
            LogMessage(msg);

            Manager::Get()->GetScriptingManager()->LoadScript(script);
        }
        int ret = DoRunQueue(timer); // Recursion
        delete cmd;
        return ret;
    }

    wxString oldLibPath; // keep old PATH/LD_LIBRARY_PATH contents
    wxGetEnv(CB_LIBRARY_ENVVAR, &oldLibPath);

    bool pipe = true;
    int flags = wxEXEC_ASYNC | wxEXEC_MAKE_GROUP_LEADER;
    if (cmd->isRun)
    {
        pipe   = false; // no need to pipe output channels...
        flags |= wxEXEC_SHOW_CONSOLE;
        dir    = m_CdRun;

        // setup dynamic linker path
        wxString newLibPath = cbGetDynamicLinkerPathForTarget(m_pProject, cmd->target);
        newLibPath = cbMergeLibPaths(oldLibPath, newLibPath);

        // Under Windows OS, the CB_LIBRARY_ENVVAR is defined as "PATH", see the prep.h.
        // So, the newLibPath already contains the "library search path" + "old PATH".
        // We have to "prepend" the below compiler bin path "newCompilerBinPath" to the system "PATH",
        // otherwise, the previous PATH setting is lost!
# if defined(__WXMSW__)
        wxString newCompilerBinPath = cbGetCompilerBinPathForTarget(m_pProject, cmd->target);
        newLibPath = cbMergeLibPaths(newLibPath, newCompilerBinPath);
#endif

        wxSetEnv(CB_LIBRARY_ENVVAR, newLibPath);
        LogMessage(wxString(_("Set variable: ")) + CB_LIBRARY_ENVVAR "=" + newLibPath, cltInfo);
    }

    // log message here, so the logging for run executable commands is done after the log message
    // for set variable.
    if (!cmd->message.IsEmpty())
        LogMessage(cmd->message, cltNormal, ltMessages, false, false, true);

    // special shell used only for build commands
    if (!cmd->isRun)
    {
        cbExpandBackticks(cmd->command);

        // Run the command in a shell, so stream redirections (<, >, << and >>),
        // piping and other shell features can be evaluated.
        if (!platform::windows)
        {
            const wxString shell(Manager::Get()->GetConfigManager("app")->Read("/console_shell", DEFAULT_CONSOLE_SHELL));
            cmd->command = shell + " '" + cmd->command + "'";
        }
    }

    // create a new process
    CompilerProcess &process = m_CompilerProcessList.at(procIndex);
    process.OutputFile = (cmd->isLink && cmd->target) ? cmd->target->GetOutputFilename() : wxString(wxEmptyString);
    process.isRun = cmd->isRun;
    process.runTarget = cmd->isRun ? cmd->runTarget : wxString();
    process.producedExecutable = cmd->producedExecutable;

    int poll_process_timer = Manager::Get()->GetConfigManager("compiler")->ReadInt("/poll_process_timer", 1000);
    const bool runViaProgramConsole = cmd->isRun && cmd->useProgramConsole;

    if (runViaProgramConsole)
    {
        /* macOS Program Console path: CB-owned PTY (M1/M3). No Terminal/osascript. */
        if (!ProgramConsole::BeginRunSession())
        {
            wxString err = _("Program Console: failed to allocate PTY (previous output kept).");
            LogMessage(err, cltError);
            LogWarningOrError(cltError, nullptr, wxEmptyString, wxEmptyString, err);
            delete cmd;
            return DoRunQueue(timer);
        }

        const long pid = ProgramConsole::LaunchOnPty(cmd->command, dir);
        if (!pid)
        {
            ProgramConsole::AbortRunSession(); /* retain prior scrollback */
            wxString err = wxString::Format(_("Execution of '%s' in '%s' failed."),
                                            cmd->command, dir);
            LogMessage(err, cltError);
            LogWarningOrError(cltError, nullptr, wxEmptyString, wxEmptyString, err);
            m_CommandQueue.Clear();
            ResetBuildState();
            delete cmd;
            return DoRunQueue(timer);
        }

        ProgramConsole::ActivateRunSession(); /* clear scrollback only after successful launch */
        process.PID = pid;
        process.pProcess = static_cast<PipedProcess*>(
            ProgramConsole::CreateRunProcessTracker(
                reinterpret_cast<wxProcess**>(&process.pProcess), this, idGCCProcess,
                procIndex, pid));
        m_timerIdleWakeUp.Start(timer);
    }
    else
    {
        process.pProcess = new PipedProcess(&(process.pProcess), this, idGCCProcess, pipe, dir, procIndex);
#ifdef __WXMSW__
        // Let cb_console_runner bring its console in front of the IDE.
        if (cmd->isRun)
            ::AllowSetForegroundWindow(ASFW_ANY);
#endif
        process.PID = process.pProcess->Launch(cmd->command, flags, poll_process_timer);
        if (!process.PID)
        {
            wxString err = wxString::Format(_("Execution of '%s' in '%s' failed."),
                                            cmd->command, wxGetCwd());
            LogMessage(err, cltError);
            LogWarningOrError(cltError, nullptr, wxEmptyString, wxEmptyString, err);
            if (!m_CommandQueue.LastCommandWasRun())
            {
                if ( !IsProcessRunning() )
                {
                    wxString msg = wxString::Format("%s (%s)", GetErrWarnStr(), GetMinSecStr());
                    LogMessage(msg, cltError, ltAll, true);
                    LogWarningOrError(cltNormal, nullptr, wxEmptyString, wxEmptyString,
                                      wxString::Format(_("=== Build failed: %s ==="), msg));
                    if (!Manager::IsBatchBuild())
                        m_pListLog->AutoFitColumns(2);

                    SaveBuildLog();
                }
                if (!Manager::IsBatchBuild() && m_pLog->progress)
                    m_pLog->progress->SetValue(0);
            }
            Delete(process.pProcess);
            m_CommandQueue.Clear();
            ResetBuildState();
        }
        else
            m_timerIdleWakeUp.Start(timer);
    }

#ifdef __WXMSW__
    if (!runViaProgramConsole && process.isRun && process.PID)
        BeginTrackedRun(process.PID, process.runTarget);
#endif

    // restore old dynamic linker path
    wxSetEnv(CB_LIBRARY_ENVVAR, oldLibPath);

    delete cmd;

    return DoRunQueue(timer); // Recursion
}

void CompilerGCC::DoClearTargetMenu()
{
    if (m_TargetMenu)
    {
        bool foundFirstSeparator = false;
        wxMenuItemList& items = m_TargetMenu->GetMenuItems();
        for (wxMenuItemList::iterator it = items.begin(); it != items.end(); )
        {
            wxMenuItem* item = *it;
            // Make sure we increment valid iterator (Delete will invalidate it).
            ++it;
            if (item)
            {
                if (item->GetKind() == wxITEM_SEPARATOR)
                {
                    if (!foundFirstSeparator)
                        foundFirstSeparator = true;
                }
                // Delete menu items only after the first separator.
                // We do this because we don't want to delete the first item, because we want to
                // make it possible for users to assign keyboard shortcuts for it.
                else if (foundFirstSeparator)
                    m_TargetMenu->Delete(item);
            }
        }
// mandrav: The following lines DO NOT clear the menu!
//        wxMenuItemList& items = m_TargetMenu->GetMenuItems();
//        bool olddelete=items.GetDeleteContents();
//        items.DeleteContents(true);
//        items.Clear();
//        items.DeleteContents(olddelete);
    }
}

bool CompilerGCC::IsValidTarget(const wxString &target) const
{
    if ( target.IsEmpty() )
        return false;
    if ( m_Targets.Index(target) == -1 )
        return false;
    const ProjectBuildTarget* tgt = Manager::Get()->GetProjectManager()->GetActiveProject()->GetBuildTarget(target);
    if ( tgt && ! tgt->SupportsCurrentPlatform() )
        return false;
    return true;
}

void CompilerGCC::DoRecreateTargetMenu()
{
    if (!IsAttached())
        return;

    if (m_pToolTarget)
        m_pToolTarget->Freeze();
    wxMenuBar* mbar = Manager::Get()->GetAppFrame()->GetMenuBar();
    if (mbar)
        mbar->Freeze();

    do
    {
        // clear menu and combo
        DoClearTargetMenu();
        if (m_pToolTarget)
            m_pToolTarget->Clear();

        // if no project, leave
        if (!CheckProject())
            break;

        // if no targets, leave
        if (!m_Targets.GetCount())
            break;

        wxString tgtStr(m_pProject->GetFirstValidBuildTargetName());

        // find out the should-be-selected target
        if (cbWorkspace* wsp = Manager::Get()->GetProjectManager()->GetWorkspace())
        {
          const wxString preferredTarget = wsp->GetPreferredTarget();
          tgtStr = preferredTarget;
          if ( !IsValidTarget(tgtStr) )
              tgtStr = m_pProject->GetActiveBuildTarget();
          if ( !IsValidTarget(tgtStr) )
              tgtStr = m_pProject->GetFirstValidBuildTargetName(); // last-chance default
          if ( preferredTarget.IsEmpty() )
              wsp->SetPreferredTarget(tgtStr);
        }


        // fill the menu and combo
        for (int x = 0; x < int(m_Targets.size()); ++x)
        {
            if (m_TargetMenu && x < maxTargetInMenus)
            {
                wxString help;
                help.Printf(_("Build target '%s' in current project"), GetTargetString(x));
                m_TargetMenu->AppendCheckItem(idMenuSelectTargetOther[x], GetTargetString(x), help);
            }
            if (m_pToolTarget)
                m_pToolTarget->Append(GetTargetString(x));
        }

        if (m_TargetMenu && int(m_Targets.size()) > maxTargetInMenus)
        {
            m_TargetMenu->Append(idMenuSelectTargetHasMore, _("More targets available..."),
                                 _("Use the select target menu item to see them!"));
            m_TargetMenu->Enable(idMenuSelectTargetHasMore, false);
        }

        // connect menu events
        Connect(idMenuSelectTargetOther[0], idMenuSelectTargetOther[maxTargetInMenus - 1],
                wxEVT_COMMAND_MENU_SELECTED,
                (wxObjectEventFunction) (wxEventFunction) (wxCommandEventFunction)
                &CompilerGCC::OnSelectTarget);

        // housekeeping
        m_TargetIndex = m_Targets.Index(tgtStr);
        m_RealTargetIndex = m_TargetIndex - m_RealTargetsStartIndex;
        if (m_RealTargetIndex < 0)
            m_RealTargetIndex = -1;

        DoUpdateTargetMenu(m_TargetIndex);

        // update combo
        if (m_pToolTarget)
            m_pToolTarget->SetSelection(m_TargetIndex);

        // finally, make sure we 're using the correct compiler for the project
        SwitchCompiler(m_pProject->GetCompilerID());
    }
    while (false);

    if (mbar)
        mbar->Thaw();
    if (m_pToolTarget)
        m_pToolTarget->Thaw();
}

void CompilerGCC::DoUpdateTargetMenu(int targetIndex)
{
    // update indices
    m_TargetIndex = targetIndex;
    m_RealTargetIndex = m_TargetIndex - m_RealTargetsStartIndex;
    if (m_RealTargetIndex < 0)
        m_RealTargetIndex = -1;

    if (m_TargetIndex == -1)
        m_TargetIndex = 0;

    if (m_pProject)
        m_pProject->SetActiveBuildTarget(GetTargetString(m_TargetIndex));

    // update menu
    if (m_TargetMenu)
    {
        for (int i = 0; i < maxTargetInMenus; ++i)
        {
            wxMenuItem* item = m_TargetMenu->FindItem(idMenuSelectTargetOther[i]);
            if (!item || !item->IsCheckable())
                continue;
            item->Check(i == m_TargetIndex);
        }
    }

    // the tool combo is updated in DoRecreateTargetMenu()
    // can't set it here, because this function is called by the
    // tool combo's event handler
//    DBGLOG("m_TargetIndex=%d, m_pToolTarget->GetCurrentSelection()=%d, m_RealTargetsStartIndex=%d", m_TargetIndex, m_pToolTarget->GetCurrentSelection(), m_RealTargetsStartIndex);
}

void CompilerGCC::UpdateProjectTargets(cbProject* project)
{
    m_Targets.Clear();
    if (!project)
        return;

    // update the list of targets (virtual + real)
    wxArrayString virtuals = project->GetVirtualBuildTargets();
    for (size_t i = 0; i < virtuals.GetCount(); ++i)
        m_Targets.Add(virtuals[i]);

    for (int i = 0; i < project->GetBuildTargetsCount(); ++i)
    {
        ProjectBuildTarget* tgt = project->GetBuildTarget(i);
        if ( tgt->SupportsCurrentPlatform() )
            m_Targets.Add( tgt->GetTitle() );
    }

    // keep the index for the first real target
    m_RealTargetsStartIndex = virtuals.GetCount();

    // actually rebuild menu and combo
    DoRecreateTargetMenu();
    if (!Manager::IsBatchBuild())
        m_pTbar->Fit();
}

wxString CompilerGCC::GetTargetString(int index)
{
    if (index == -1)
        index = m_TargetIndex;
    if (index >= 0 && index < (int)m_Targets.GetCount())
        return m_Targets[index];
    return wxEmptyString;
}

void CompilerGCC::DoPrepareQueue(bool clearLog)
{
    if (m_CommandQueue.GetCount() == 0)
    {
        CodeBlocksEvent evt(cbEVT_COMPILER_STARTED, 0, m_pProject, nullptr, this);
        Manager::Get()->ProcessEvent(evt);
        //Make sure we force sending the compiler finish event, else plugins will hang
        m_StartedEventSent = true;

        if (clearLog)
        {
            ClearLog(true);
            DoClearErrors();
        }
        // wxStartTimer();
        m_StartTime = wxGetLocalTimeMillis();
    }
    Manager::Yield();
}

void CompilerGCC::NotifyCleanProject(const wxString& target)
{
    if (m_CommandQueue.GetCount() == 0)
    {
        CodeBlocksEvent evt(cbEVT_CLEAN_PROJECT_STARTED, 0, m_pProject, nullptr, this);
        evt.SetBuildTargetName(target);
        Manager::Get()->ProcessEvent(evt);
    }
    Manager::Yield();
}

void CompilerGCC::NotifyCleanWorkspace()
{
    if (m_CommandQueue.GetCount() == 0)
    {
        CodeBlocksEvent evt(cbEVT_CLEAN_WORKSPACE_STARTED, 0, nullptr, nullptr, this);
        Manager::Get()->ProcessEvent(evt);
    }
    Manager::Yield();
}

ProjectBuildTarget* CompilerGCC::DoAskForTarget()
{
    if (!CheckProject())
        return nullptr;

    return m_pProject->GetBuildTarget(m_RealTargetIndex);
}

int CompilerGCC::DoGUIAskForTarget()
{
    if (!CheckProject())
        return -1;

    return m_pProject->SelectTarget(m_RealTargetIndex);
}

bool CompilerGCC::UseMake(cbProject* project)
{
    if (!project)
        project = m_pProject;
    if (!project)
        return false;
    wxString idx = project->GetCompilerID();
    if (CompilerFactory::GetCompiler(idx))
        return project->IsMakefileCustom();

    return false;
}

wxString CompilerGCC::GetCurrentCompilerID(ProjectBuildTarget* target)
{
    if (target)
        return target->GetCompilerID();
    if (m_pBuildingProject)
        return m_pBuildingProject->GetCompilerID();
    if (m_pProject)
        return m_pProject->GetCompilerID();
    return wxEmptyString;
}

auto CompilerGCC::CompilerValid(ProjectBuildTarget* target) -> CompilerValidResult
{
    CompilerValidResult result;
    if (!target)
        result.compiler = CompilerFactory::GetDefaultCompiler();
    else
    {
        wxString idx = GetCurrentCompilerID(target);
        result.compiler = CompilerFactory::GetCompiler(idx);
    }
    if (result.compiler)
        result.isValid = result.compiler->IsValid();
    return result;
}

void CompilerGCC::PrintInvalidCompiler(ProjectBuildTarget *target, Compiler* compiler, const wxString &finalMessage)
{
    wxString compilerName, compilerName2(_("unknown"));
    if (compiler)
    {
        compilerName = "(" + compiler->GetName() + ") ";
        compilerName2 = compiler->GetName();
    }

    wxString title;
    if (target)
        title = target->GetFullTitle();
    else
        title = _("unknown");

    wxString msg;
    msg.Printf(_("Project/Target: \"%s\":\n") +
               _("  The compiler's setup %s is invalid, so Code::Blocks cannot find/run the compiler.\n") +
               _("  Probably the toolchain path within the compiler options is not setup correctly?!\n") +
               _("  Do you have a compiler installed?\n") +
               _("Goto \"Settings->Compiler...->Global compiler settings->%s->Toolchain executables\" and fix the compiler's setup.\n"),
               title, compilerName, compilerName2);

    LogManager* logger = Manager::Get()->GetLogManager();
    logger->LogError(msg, m_PageIndex);
    if (compiler)
        logger->LogError(compiler->MakeInvalidCompilerMessages(), m_PageIndex);
    logger->LogError(finalMessage, m_PageIndex);
}

void CompilerGCC::PrintBanner(BuildAction action, cbProject* prj, ProjectBuildTarget* target)
{
    if (!CompilerValid(target).isValid)
        return;

    CodeBlocksLogEvent evtShow(cbEVT_SHOW_LOG_MANAGER);
    Manager::Get()->ProcessEvent(evtShow);

    if (!prj)
        prj = m_pProject;

    wxString Action;
    switch (action)
    {
    case baClean:
        Action = _("Clean");
        break;
    case baRun:
        Action = _("Run");
        break;
    case baBuildFile:
        Action = _("Build file");
        break;
    default:
    case baBuild:
        Action = _("Build");
        break;
    }

    wxString compilerName(_("unknown"));
    // No project/target: the single-file path uses the default compiler.
    // GetCurrentCompilerID() is empty in that case, which printed "unknown".
    wxString compilerId = GetCurrentCompilerID(target);
    if (compilerId.empty())
        compilerId = CompilerFactory::GetDefaultCompilerID();
    Compiler* compiler = CompilerFactory::GetCompiler(compilerId);
    if (compiler)
        compilerName = compiler->GetName();

    wxString targetName = target ? target->GetTitle() : wxString(_("\"no target\""));
    wxString projectName = prj ? prj->GetTitle() : wxString(_("\"no project\""));

    wxString banner;
    banner.Printf(_("%s: %s in %s (compiler: %s)"), Action, targetName, projectName, compilerName);
    Manager::Get()->GetMacrosManager()->ReplaceMacros(banner);
    LogWarningOrError(cltNormal, nullptr, wxString(), wxString(), "=== " + banner + " ===");
    LogMessage("-------------- " + banner + "---------------", cltNormal, ltAll, false, true);
    if (!Manager::IsBatchBuild())
        m_pListLog->AutoFitColumns(2);
}

void CompilerGCC::DoGotoNextError()
{
    CodeBlocksLogEvent eventSwitchLog(cbEVT_SWITCH_TO_LOG_WINDOW, m_pListLog);
    Manager::Get()->ProcessEvent(eventSwitchLog);

    m_Errors.Next();
    m_pListLog->FocusError(m_Errors.GetFocusedError());
}

void CompilerGCC::DoGotoPreviousError()
{
    CodeBlocksLogEvent eventSwitchLog(cbEVT_SWITCH_TO_LOG_WINDOW, m_pListLog);
    Manager::Get()->ProcessEvent(eventSwitchLog);

    m_Errors.Previous();
    m_pListLog->FocusError(m_Errors.GetFocusedError());
}

void CompilerGCC::DoClearErrors()
{
    m_Errors.Clear();
    m_pListLog->Clear();
    m_NotifiedMaxErrors = false;
}

int CompilerGCC::RunSingleFile(const wxString& filename)
{
    wxFileName fname(filename);

    if (fname.GetExt() == "script")
    {
        Manager::Get()->GetScriptingManager()->LoadScript(filename);
        return 0;
    }

    m_CdRun = fname.GetPath();
    fname.SetExt(FileFilters::EXECUTABLE_EXT);
    wxString exe_filename = fname.GetFullPath();
    wxString command;

    const bool useProgramConsole = ProgramConsole::PreferProgramConsole();

    wxString baseDir = ConfigManager::GetExecutableFolder();
    wxString payload;

    // Build the complete command payload first. For an external terminal,
    // cb_console_runner must be inside $SCRIPT so that it launches the program
    // and keeps the terminal open after the program exits.
    // Windows CreateProcess does not treat "\ " as an escaped space, so quote.
    wxString runnerPath = baseDir + strSLASH + strCONSOLE_RUNNER;
    wxString exeArg = exe_filename;
    if (platform::windows)
    {
        QuoteStringIfNeeded(runnerPath);
        QuoteStringIfNeeded(exeArg);
    }
    else
    {
        runnerPath = EscapeSpaces(runnerPath);
        exeArg = EscapeSpaces(exeArg);
    }

    if (!useProgramConsole &&
        wxFileExists(baseDir + strSLASH + strCONSOLE_RUNNER))
    {
        payload << runnerPath << strSPACE;
    }

    payload << exeArg;

    if (useProgramConsole)
    {
        // The integrated Program Console remains visible after the process exits,
        // so it does not need cb_console_runner or an "any key" pause.
        command = payload;
    }
    else if (!platform::windows)
    {
        // Substitute the complete payload, including cb_console_runner, into the
        // external-terminal command. Do not append cb_console_runner afterwards.
        wxString term = Manager::Get()
                            ->GetConfigManager("app")
                            ->Read("/console_terminal", DEFAULT_CONSOLE_TERM);

        term.Replace("$TITLE", "'" + exe_filename + "'");

        if (!term.Replace("$SCRIPT", payload))
            term << strSPACE << payload;

        command = term;
    }
    else
    {
        command = payload;
    }

    Manager::Get()->GetLogManager()->Log(_("Checking for existence: ") + exe_filename, m_PageIndex);
    if ( !wxFileExists(exe_filename) )
    {
        int ret = cbMessageBox(_("It seems that this file has not been built yet.\n"
                                 "Do you want to build it now?"),
                                _("Information"),
                                wxYES_NO | wxCANCEL | wxICON_QUESTION);
        switch (ret)
        {
            case wxID_YES:
            {
                // COMMIT only after this Run already prepared `filename` as identity.
                ArmRunAfterCompile(asrStandalone, filename);
                // -2/-3 while a compile is running means the link is deferred, not refused.
                if (CompileFile(filename) < 0 && !IsRunning())
                    ClearRunAfterCompileContinuation();
                return -1;
            }
            case wxID_NO:
                break;
            default:
                return -1;
        }
    }

    Manager::Get()->GetMacrosManager()->ReplaceEnvVars(m_CdRun);
    PrintBanner(baRun, nullptr, nullptr);
    Manager::Get()->GetLogManager()->Log(wxString::Format(_("Executing: '%s' (in '%s')"), command, m_CdRun), m_PageIndex);
    CompilerCommand* runCmd = new CompilerCommand(command, wxEmptyString, nullptr, nullptr, true);
    runCmd->useProgramConsole = useProgramConsole;
    runCmd->runTarget = exe_filename;
    m_CommandQueue.Add(runCmd);
    Manager::Get()->GetProjectManager()->SetIsRunning(this);
    return 0;
}

bool CompilerGCC::ExecutableExists(cbProject* prj)
{
    // A project is not mandatory to execute the file in the editor, but
    // then at least one editor (not the "Start here" one) must be active
    auto editorRunCandidate = []() -> bool
    {
        EditorManager* edmgr = Manager::Get()->GetEditorManager();
        EditorBase* currentEditor = edmgr->GetActiveEditor();
        if (!currentEditor)
            return false;
        return (currentEditor != edmgr->GetEditor(_("Start here")));
    };

    if (!prj)
        return editorRunCandidate();

    // Empty project: leftover bin/… is not a valid identity — only a standalone editor may Run.
    if (!DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(prj))
        return editorRunCandidate();

    // Get target name
    const wxString activeTarget(prj->GetActiveBuildTarget());

    // Is a virtual target?
    if (prj->HasVirtualBuildTarget(activeTarget))
        return true;

    ProjectBuildTarget* pTarget = prj->GetBuildTarget(activeTarget);
    if (!pTarget)
        return false;

    if (pTarget->GetTargetType() == ttCommandsOnly)
        return true;

    // Check if the output filename exists
    wxString out = UnixFilename(pTarget->GetOutputFilename());
    Manager::Get()->GetMacrosManager()->ReplaceEnvVars(out);
    wxFileName file(out);
    file.MakeAbsolute(prj->GetBasePath());
    return file.FileExists();
}

int CompilerGCC::Run(const wxString& target)
{
    ActiveSourceRoute route = asrProject;
    wxString standalonePath;
    if (!PrepareBuildOrRunRouting(route, standalonePath))
        return -1;
    if (route == asrStandalone)
        return RunSingleFile(standalonePath);
    if (!m_pProject)
        return -1;
    return RunActiveProjectAfterPrepare(
        m_pProject->GetBuildTarget(target.IsEmpty() ? m_LastTargetName : target));
}

int CompilerGCC::Run(ProjectBuildTarget* target)
{
    ActiveSourceRoute route = asrProject;
    wxString standalonePath;
    if (!PrepareBuildOrRunRouting(route, standalonePath))
        return -1;
    if (route == asrStandalone)
        return RunSingleFile(standalonePath);
    return RunActiveProjectAfterPrepare(target);
}

int CompilerGCC::RunActiveProjectAfterPrepare(ProjectBuildTarget* target)
{
    bool commandIsQuoted = false; // remember if we quoted the command, avoid unneeded quotes, because they break execution with "konsole" under KDE

    CheckProject();
    if (!m_pProject)
        return -1;

    // Step 2: Direct project Run via accepting generic Runners.
    // - Standalone-file routing is handled elsewhere.
    // - Build-and-Run continuation is guarded by m_RunAfterCompile.
    cbRunner* selectedRunner = nullptr;
    bool runnerSelected = false;
    if (!m_RunAfterCompile)
    {
        RunnerManager* runnerManager = Manager::Get()->GetRunnerManager();
        if (runnerManager)
        {
            const std::vector<cbRunnerId> acceptingIds = runnerManager->GetAcceptingRunnerIds(m_pProject);
            if (!acceptingIds.empty())
            {
                runnerSelected = true;
                selectedRunner = runnerManager->ResolveRunner(acceptingIds.front()); // deterministic selection
            }
        }
    }

    // Launch Identity: no sources → do not launch a leftover binary.
    if (!runnerSelected && !DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(m_pProject))
    {
        LogMessage(_("Cannot run: the active project has no source files."), cltError);
        cbMessageBox(_("The active project has no source files to run.\n"
                       "Add a source file to the project, or close the project and run a single file."),
                     _("Run"), wxICON_WARNING);
        return -1;
    }
    if (m_pProject->GetModified() && !m_pProject->Save())
    {
        LogMessage(_("Cannot run: project file was not saved."), cltError);
        return -1;
    }
    if (!m_pProject->SaveAllFiles())
    {
        LogMessage(_("Cannot run: one or more project files were not saved "
                     "(save canceled?)."), cltError);
        return -1;
    }

    target = m_pProject->GetBuildTarget(m_pProject->GetActiveBuildTarget());
    PrintBanner(baRun, m_pProject, target);

    // Adapter for caller-provided cbRunnerLog sinks (synchronous preparation output)
    // into the existing CompilerGCC Build log pane.
    struct CompilerGCCRunnerLogAdapter final : public cbRunnerLog
    {
        CompilerGCC* m_gcc = nullptr;
        explicit CompilerGCCRunnerLogAdapter(CompilerGCC* gcc) : m_gcc(gcc) {}

        void Log(const wxString& message) override
        {
            if (!m_gcc)
                return;
            m_gcc->LogMessage(message, cltNormal, ltAll);
        }
    };

    // Runner-owned Run requests do not require a conventional real build target.
    // If a runner was selected but we have no real target (e.g. virtual-only "All"),
    // invoke the runner with a nullptr target and return immediately to suppress
    // conventional host execution.
    if (runnerSelected && !target)
    {
        if (selectedRunner)
        {
            CompilerGCCRunnerLogAdapter logAdapter(this);
            const cbRunnerRunResult prep = selectedRunner->Prepare(m_pProject, nullptr, &logAdapter);
            switch (prep)
            {
                case cbRunnerRunResult::Handled:
                    break;
                case cbRunnerRunResult::Busy:
                    LogMessage(_("Runner busy; execution not queued."), cltError);
                    return 1;
                case cbRunnerRunResult::Unavailable:
                    LogMessage(_("Runner unavailable; execution not queued."), cltError);
                    return 1;
                case cbRunnerRunResult::Failed:
                    LogMessage(_("Runner failed; execution not queued."), cltError);
                    return 1;
            }

            const cbRunnerRunResult rr = selectedRunner->Run();
            switch (rr)
            {
                case cbRunnerRunResult::Handled:
                    break;
                case cbRunnerRunResult::Busy:
                    LogMessage(_("Runner busy; execution not queued."), cltError);
                    break;
                case cbRunnerRunResult::Unavailable:
                    LogMessage(_("Runner unavailable; execution not queued."), cltError);
                    break;
                case cbRunnerRunResult::Failed:
                    LogMessage(_("Runner failed; execution not queued."), cltError);
                    break;
            }
        }
        else
        {
            LogMessage(_("Runner identity could not be resolved; execution not queued."), cltError);
        }

        return 1;
    }

    DoPrepareQueue(false);
    if (   !(target && (   target->GetTargetType() == ttCommandsOnly // do not require compiler for commands-only target
                        || target->GetCompilerID() == "null" ))) // do not require compiler for "No Compiler" (why would you?)
    {
        CompilerValidResult result = CompilerValid(target);
        if (!result.isValid)
        {
            PrintInvalidCompiler(target, result.compiler, _("Run aborted..."));
            return -1;
        }
    }
//    DBGLOG("1) target=%s, m_RealTargetIndex=%d, m_TargetIndex=%d", target ? target->GetTitle().c_str() : "null", m_RealTargetIndex, m_TargetIndex);

    if (!target)
    {
        if (m_RealTargetIndex == -1) // only ask for target if a virtual target is selected
        {
            int idx = -1;
            int bak = m_RealTargetIndex;
            if (m_pProject->GetBuildTargetsCount() == 1)
                idx = 0;
            else
                idx = DoGUIAskForTarget();

            m_RealTargetIndex = idx;
            target = DoAskForTarget();
            m_RealTargetIndex = bak;
        }
        else
            target = DoAskForTarget();
    }
//    DBGLOG("2) target=%s, m_RealTargetIndex=%d, m_TargetIndex=%d", target ? target->GetTitle().c_str() : "null", m_RealTargetIndex, m_TargetIndex);

    if (!target)
        return -1;

    m_pProject->SetCurrentlyCompilingTarget(target); // help macros manager

    // If a Runner accepted, invoke it and suppress conventional host command execution.
    // Return non-zero so CompilerGCC::OnRun() does not enter DoRunQueue().
    if (runnerSelected)
    {
        if (selectedRunner)
        {
            CompilerGCCRunnerLogAdapter logAdapter(this);
            const cbRunnerRunResult prep = selectedRunner->Prepare(m_pProject, target, &logAdapter);
            bool runCalled = false;
            switch (prep)
            {
                case cbRunnerRunResult::Handled:
                    runCalled = true;
                    break;
                case cbRunnerRunResult::Busy:
                    LogMessage(_("Runner busy; execution not queued."), cltError);
                    break;
                case cbRunnerRunResult::Unavailable:
                    LogMessage(_("Runner unavailable; execution not queued."), cltError);
                    break;
                case cbRunnerRunResult::Failed:
                    LogMessage(_("Runner failed; execution not queued."), cltError);
                    break;
            }

            if (runCalled)
            {
                const cbRunnerRunResult rr = selectedRunner->Run();
                switch (rr)
                {
                    case cbRunnerRunResult::Handled:
                        break;
                    case cbRunnerRunResult::Busy:
                        LogMessage(_("Runner busy; execution not queued."), cltError);
                        break;
                    case cbRunnerRunResult::Unavailable:
                        LogMessage(_("Runner unavailable; execution not queued."), cltError);
                        break;
                    case cbRunnerRunResult::Failed:
                        LogMessage(_("Runner failed; execution not queued."), cltError);
                        break;
                }
            }
        }
        else
        {
            LogMessage(_("Runner identity could not be resolved; execution not queued."), cltError);
        }

        // Runner-owned direct dispatch suppresses DoRunQueue(...), so we must manually clear
        // the "currently compiling target" state that ProjectManager uses to block closing.
        m_pProject->SetCurrentlyCompilingTarget(nullptr);
        return 1;
    }

    wxString out = UnixFilename(target->GetOutputFilename());
    Manager::Get()->GetMacrosManager()->ReplaceEnvVars(out);

    wxString cmd;
    wxString command;
    wxFileName f(out);
    f.MakeAbsolute(m_pProject->GetBasePath());

    m_CdRun = target->GetWorkingDir();
    Manager::Get()->GetMacrosManager()->ReplaceEnvVars(m_CdRun);
    wxFileName cd(m_CdRun);
    if (cd.IsRelative())
        cd.MakeAbsolute(m_pProject->GetBasePath());
    m_CdRun = cd.GetFullPath();
    wxString baseDir = ConfigManager::GetExecutableFolder();

    wxString titleStr = platform::windows
                      ? strQUOTE + m_pProject->GetTitle() + strQUOTE
                      : EscapeSpaces(m_pProject->GetTitle());
    wxString dirStr = platform::windows
                    ? strQUOTE + m_CdRun + strQUOTE
                    : EscapeSpaces(m_CdRun);
    wxString crunnStr = platform::windows
                      ? strQUOTE + baseDir + strSLASH + strCONSOLE_RUNNER + strQUOTE
                      : EscapeSpaces(baseDir + strSLASH + strCONSOLE_RUNNER);
    wxString hostapStr = platform::windows
                       ? strQUOTE + target->GetHostApplication() + strQUOTE
                       : EscapeSpaces(target->GetHostApplication());
    wxString execStr = platform::windows
                     ? strQUOTE + f.GetFullPath() + strQUOTE
                     : EscapeSpaces(f.GetFullPath());

    const bool useProgramConsole = ProgramConsole::PreferProgramConsole()
        && (target->GetTargetType() == ttConsoleOnly || target->GetRunHostApplicationInTerminal());

    // for console projects, use helper app to wait for a key after
    // execution ends... (Terminal.app path). Program Console owns the PTY instead.
    if (target->GetTargetType() == ttConsoleOnly || target->GetRunHostApplicationInTerminal())
    {
        if (!platform::windows && !useProgramConsole)
        {
            // for non-win platforms, use m_ConsoleTerm to run the console app
            wxString term = Manager::Get()->GetConfigManager("app")->Read("/console_terminal", DEFAULT_CONSOLE_TERM);
            term.Replace("$TITLE", titleStr);
            term.Replace("$WORKDIR", dirStr);
            cmd << term << strSPACE;

            wxString shell;
            wxGetEnv("SHELL", &shell);
            if (shell.Contains("csh"))
            {
                // "The csh is a tool utterly inadequate for programming,
                //  and its use for such purposes should be strictly banned!"
                //                 -- Csh Programming Considered Harmful
                command << DEFAULT_CONSOLE_SHELL << strSPACE;
                // each shell execution must be enclosed to "":
                // xterm -T X -e /bin/sh -c "/usr/bin/cb_console_runner X"
                // here is first \"
                command << strQUOTE;
                commandIsQuoted = true;
            }
        }

        if (target->GetUseConsoleRunner() && !useProgramConsole)
        {
            if (wxFileExists(baseDir + strSLASH + strCONSOLE_RUNNER))
            {
                command << crunnStr << strSPACE;

                if (!platform::windows)
                {
                    // set LD_LIBRARY_PATH
                    command << CB_LIBRARY_ENVVAR << "=$" << CB_LIBRARY_ENVVAR << _T(':');
                    // we have to quote the string, just escape the spaces does not work
                    wxString strLinkerPath=cbGetDynamicLinkerPathForTarget(m_pProject, target);
                    QuoteStringIfNeeded(strLinkerPath);
                    command << strLinkerPath << strSPACE;
                }
            }
        }
    }

    const TargetType targetType = target->GetTargetType();
    const bool isLibrary =
           targetType == ttDynamicLib
        || targetType == ttStaticLib;
    const bool isCommandsOnly = targetType == ttCommandsOnly;
    const bool hasHostApplication = !target->GetHostApplication().IsEmpty();

    if (hasHostApplication)
    {
        // A configured host application takes precedence over directly
        // executing the target output. This supports libraries,
        // commands-only targets, simulators, emulators and interpreters.
        command << hostapStr << strSPACE;
        command << target->GetExecutionParameters();
    }
    else if (isLibrary)
    {
        cbMessageBox(_("You must select a host application to \"run\" a library..."));
        m_pProject->SetCurrentlyCompilingTarget(nullptr);
        return -1;
    }
    else if (isCommandsOnly)
    {
        cbMessageBox(_("You must select a host application to \"run\" a commands-only target..."));
        m_pProject->SetCurrentlyCompilingTarget(nullptr);
        return -1;
    }
    else
    {
        command << execStr << strSPACE;
        command << target->GetExecutionParameters();

        if (commandIsQuoted)
            command << strQUOTE;
    }
    Manager::Get()->GetMacrosManager()->ReplaceMacros(command, target);
    wxString script = command;

    if (platform::macosx && !useProgramConsole)
    {
        if (target->GetTargetType() == ttConsoleOnly &&
            script.GetChar(0) == '\'' && script.GetChar(script.length()-1) == '\'')
        script = script.Mid(1,script.length()-2); // skip outmost single-quotes

        // convert embedded quotes to AppleScript syntax
        script.Replace("\"", "\"&quote&\"", true);
        script.Replace("\'", "\"&ASCII character 39&\"", true);
    }

    if (useProgramConsole)
        cmd = command;
    else if (!cmd.Replace("$SCRIPT", script))
        // if they didn't specify $SCRIPT, append:
        cmd << command;

    Manager::Get()->GetLogManager()->Log(_("Checking for existence: ") + f.GetFullPath(), m_PageIndex);
    if ( (target->GetTargetType() != ttCommandsOnly) && !wxFileExists(f.GetFullPath()) )
    {
        int ret = cbMessageBox(_("It seems that this project has not been built yet.\n"
                                 "Do you want to build it now?"),
                               _("Information"),
                               wxYES_NO | wxCANCEL | wxICON_QUESTION);
        switch (ret)
        {
            case wxID_YES:
            {
                m_pProject->SetCurrentlyCompilingTarget(nullptr);
                // Project route already prepared for this Run; retain that identity.
                ArmRunAfterCompile(asrProject, wxEmptyString);
                if (Build(target) < 0)
                    ClearRunAfterCompileContinuation();
                return -1;
            }
            case wxID_NO:
                break;
            default:
                m_pProject->SetCurrentlyCompilingTarget(nullptr);
                return -1;
        }
    }

    const wxString& message = wxString::Format(_("Executing: %s (in %s)"), cmd, m_CdRun);
    CompilerCommand* runCmd = new CompilerCommand(cmd, message, m_pProject, target, true);
    runCmd->useProgramConsole = useProgramConsole;
    {
        wxString launched = f.GetFullPath();

        if (!target->GetHostApplication().IsEmpty())
        {
            launched = target->GetHostApplication();

            wxFileName host(launched);
            if (host.IsRelative())
                host.MakeAbsolute(m_pProject->GetBasePath());

            launched = host.GetFullPath();
        }

        runCmd->runTarget = launched;
    }
    m_CommandQueue.Add(runCmd);

    m_pProject->SetCurrentlyCompilingTarget(nullptr);

    Manager::Get()->GetProjectManager()->SetIsRunning(this);
    return 0;
}

wxString CompilerGCC::GetMakeCommandFor(MakeCommand cmd, cbProject* project, ProjectBuildTarget* target)
{
    if (!project)
        return wxEmptyString;

    wxString compilerId = target ? target->GetCompilerID() : project->GetCompilerID();
    if (!CompilerFactory::IsValidCompilerID(compilerId))
        compilerId = CompilerFactory::GetDefaultCompilerID();
    wxString command = target && !target->GetMakeCommandFor(cmd).empty() ?
                       target->GetMakeCommandFor(cmd) : project->GetMakeCommandFor(cmd);

    Compiler* compiler = CompilerFactory::GetCompiler(compilerId);
    command.Replace("$makefile", project->GetMakefile());
    command.Replace("$make", compiler ? compiler->GetPrograms().MAKE : "make");
    command.Replace("$target", target ? target->GetTitle() : wxString());
    Manager::Get()->GetMacrosManager()->ReplaceMacros(command);

//    Manager::Get()->GetMessageManager()->Log(m_PageIndex, "Make: %s", command.c_str()));
    return command;
}

void CompilerGCC::DoClean(const wxArrayString& commands)
{
    for (unsigned int i = 0; i < commands.GetCount(); ++i)
        if (wxFileExists(commands[i]))
            wxRemoveFile(commands[i]);
}

int CompilerGCC::Clean(ProjectBuildTarget* target)
{
    return Clean(target ? target->GetTitle() : wxString());
}

int CompilerGCC::Clean(const wxString& target)
{
    m_LastBuildStep = true;
    return DoBuild(target, true, false);
}

static inline wxString getBuildTargetName(const ProjectBuildTarget* bt)
{
    return bt ? bt->GetTitle() : wxString(_("<all targets>"));
}

bool CompilerGCC::DoCleanWithMake(ProjectBuildTarget* bt)
{
    wxString cmd = GetMakeCommandFor(mcClean, m_pBuildingProject, bt);
    if (cmd.empty())
    {
        LogMessage(COMPILER_ERROR_LOG +
                   _("Make command for 'Clean project/target' is empty. Nothing will be cleaned!"),
                   cltError);
        return false;
    }

    Compiler* tgtCompiler = CompilerFactory::GetCompiler(bt->GetCompilerID());
    if (!tgtCompiler)
    {
        const wxString message = wxString::Format(_("Invalid compiler selected for target '%s'!"), getBuildTargetName(bt));

        LogMessage(COMPILER_ERROR_LOG + message, cltError);
        return false;
    }

    bool showOutput = (tgtCompiler->GetSwitches().logging == clogFull);

    wxArrayString output, errors;
    wxSetWorkingDirectory(m_pBuildingProject->GetExecutionDir());

    cbExpandBackticks(cmd);

    // Run the clean command in the same shell used for building
    if (!platform::windows)
    {
        const wxString shell(Manager::Get()->GetConfigManager("app")->Read("/console_shell", DEFAULT_CONSOLE_SHELL));
        cmd = shell + " '" + cmd + "'";
    }

    if (showOutput)
        LogMessage(wxString::Format(_("Executing clean command: %s"), cmd), cltNormal);

    long result = wxExecute(cmd, output, errors, wxEXEC_SYNC);
    if (showOutput)
    {
        for(size_t i = 0; i < output.GetCount(); i++)
            LogMessage(output[i], cltNormal);
        for(size_t i = 0; i < errors.GetCount(); i++)
            LogMessage(errors[i], cltNormal);
    }

    return (result == 0);
}

int CompilerGCC::DistClean(const wxString& target)
{
    if (!CheckProject())
        return -1;
    return DistClean(m_pProject->GetBuildTarget(target.IsEmpty() ? m_LastTargetName : target));
}

int CompilerGCC::DistClean(ProjectBuildTarget* target)
{
    // make sure all project files are saved
    if (m_pProject && !m_pProject->SaveAllFiles())
        Manager::Get()->GetLogManager()->Log(_("Could not save all files..."));

    if (!m_IsWorkspaceOperation)
        DoPrepareQueue(true);
    if (!CompilerValid(target).isValid)
        return -1;

//    Manager::Get()->GetMacrosManager()->Reset();

    if (m_pProject)
        wxSetWorkingDirectory(m_pProject->GetBasePath());

    if ( UseMake() )
    {
        wxString cmd = GetMakeCommandFor(mcDistClean, m_pProject, target);
        m_CommandQueue.Add(new CompilerCommand(cmd, wxEmptyString, m_pProject, target));
        return DoRunQueue( Manager::Get()->GetConfigManager("compiler")->ReadInt("/idle_wake_up_timer", 100) );
    }
    else
    {
        NotImplemented(_("CompilerGCC::DistClean() without a custom Makefile"));
        return -1;
    }
    return 0;
}

void CompilerGCC::InitBuildState(BuildJob job, const wxString& target)
{
    m_BuildJob             = job;
    m_BuildState           = bsNone;
    m_NextBuildState       = bsProjectPreBuild;
    m_pBuildingProject     = nullptr;
    m_pLastBuildingProject = nullptr;
    m_pLastBuildingTarget  = nullptr;
    m_BuildingTargetName   = target;
    m_CommandQueue.Clear();
}

void CompilerGCC::ResetBuildState()
{
    if (m_pBuildingProject)
        m_pBuildingProject->SetCurrentlyCompilingTarget(nullptr);
    else if (m_pProject)
        m_pProject->SetCurrentlyCompilingTarget(nullptr);

    // reset state
    m_BuildJob = bjIdle;
    m_BuildState = bsNone;
    m_NextBuildState = bsNone;
    m_pBuildingProject = nullptr;
    m_BuildingTargetName.Clear();

    m_pLastBuildingProject = nullptr;
    m_pLastBuildingTarget = nullptr;

    m_CommandQueue.Clear();

    // Clear the Active Project's currently compiling target
    // NOTE (rickg22#1#): This way we can prevent Codeblocks from shutting down
    // when a project is being compiled.
    // NOTE (mandrav#1#): Make sure no open project is marked as compiling
    ProjectsArray* arr = Manager::Get()->GetProjectManager()->GetProjects();
    for (size_t i = 0; i < arr->GetCount(); ++i)
    {
        arr->Item(i)->SetCurrentlyCompilingTarget(nullptr);
    }
}

inline wxString StateToString(BuildState bs)
{
    switch (bs)
    {
        case bsNone:             return "bsNone";
        case bsProjectPreBuild:  return "bsProjectPreBuild";
        case bsTargetPreBuild:   return "bsTargetPreBuild";
        case bsTargetClean:      return "bsTargetClean";
        case bsTargetBuild:      return "bsTargetBuild";
        case bsTargetPostBuild:  return "bsTargetPostBuild";
        case bsTargetDone:       return "bsTargetDone";
        case bsProjectPostBuild: return "bsProjectPostBuild";
        case bsProjectDone:      return "bsProjectDone";
        default:                 break;
    }
    return "Huh!?!";
}

BuildState CompilerGCC::GetNextStateBasedOnJob()
{
    bool clean = m_Clean;
    bool build = m_Build;

    switch (m_BuildState)
    {
        case bsProjectPreBuild:
        {
            if (clean && !build)
                return bsTargetClean;

            return bsTargetPreBuild;
        }

        case bsTargetPreBuild:
        {
            if      (clean)
                return bsTargetClean;
            else if (build)
                return bsTargetBuild;

            return bsTargetPostBuild;
        }

        case bsTargetClean:
        {
            if (build)
                return bsTargetBuild;

            return bsTargetDone;
        }

        case bsTargetBuild:
            return bsTargetPostBuild;

        case bsTargetPostBuild:
            return bsTargetDone;

        // advance target in the project
        case bsTargetDone:
        {
            // get next build job
            if (m_BuildJob != bjTarget)
            {
                const BuildJobTarget& bj = PeekNextJob();
                if (bj.project && bj.project == m_pBuildingProject)
                {
                    // same project, switch target
                    m_BuildingTargetName = bj.targetName;
                    GetNextJob(); // remove job from queue, bj points to a destructed object
                    // switching targets
                    if (clean && !build)
                        return bsTargetClean;

                    return bsTargetPreBuild;
                }
                // switch project
                // don't run postbuild step, if we only clean the project
                if (build)
                    return bsProjectPostBuild;

                return bsProjectDone;
            }
            m_pBuildingProject->SetCurrentlyCompilingTarget(nullptr);
            break; // all done
        }

        case bsProjectPostBuild:
            return bsProjectDone;

        case bsProjectDone:
        {
            // switch to next project in workspace
            if (m_pBuildingProject)
                m_pBuildingProject->SetCurrentlyCompilingTarget(nullptr);
            m_NextBuildState = bsProjectPreBuild;
            // DoBuild runs ProjectPreBuild, next step has to be TargetClean or TargetPreBuild
            if (DoBuild(clean, build) >= 0)
            {
                if (clean && !build)
                    return bsTargetClean;

                return bsTargetPreBuild;
            }
            else
                return bsNone;
        }

        case bsNone: // fall-through
        default:
            break;
    }
    return bsNone;
}

void CompilerGCC::BuildStateManagement()
{
//    Manager::Get()->GetMessageManager()->Log(m_PageIndex, "BuildStateManagement"));
    if (IsProcessRunning())
        return;

    Manager::Yield();
    if (!m_pBuildingProject)
    {
        ResetBuildState();
        return;
    }

    ProjectBuildTarget* bt = m_pBuildingProject->GetBuildTarget(GetTargetIndexFromName(m_pBuildingProject, m_BuildingTargetName));
    if (!bt)
    {
        ResetBuildState();
        return;
    }

    if (m_pBuildingProject != m_pLastBuildingProject || bt != m_pLastBuildingTarget)
    {
        Manager::Get()->GetMacrosManager()->RecalcVars(m_pBuildingProject, Manager::Get()->GetEditorManager()->GetActiveEditor(), bt);
        if (bt)
            SwitchCompiler(bt->GetCompilerID());

        if (m_pBuildingProject != m_pLastBuildingProject)
        {
            m_pLastBuildingProject = m_pBuildingProject;
            wxSetWorkingDirectory(m_pBuildingProject->GetBasePath());
        }
        if (bt != m_pLastBuildingTarget)
            m_pLastBuildingTarget = bt;
    }

    m_pBuildingProject->SetCurrentlyCompilingTarget(bt);
    DirectCommands dc(this, CompilerFactory::GetCompiler(bt->GetCompilerID()), m_pBuildingProject, m_PageIndex);
    dc.m_doYield = true;

    m_BuildState = m_NextBuildState;
    wxArrayString cmds;
    switch (m_NextBuildState)
    {
        case bsProjectPreBuild:
        {
            // don't run project pre-build steps if we only clean it
            if (m_Build)
                cmds = dc.GetPreBuildCommands(nullptr);
            break;
        }

        case bsTargetPreBuild:
        {
            // check if it should build with "All"
            // run target pre-build steps
            cmds = dc.GetPreBuildCommands(bt);
            // Print Build banner here, else preBuild commands appear to belong to previous target
            PrintBanner(baBuild, m_pBuildingProject, bt);
            break;
        }

        case bsTargetClean:
        {
            PrintBanner(baClean, m_pBuildingProject, bt);

            bool result;
            if ( UseMake(m_pBuildingProject) )
                result = DoCleanWithMake(bt);
            else
            {
                wxArrayString clean = dc.GetCleanCommands(bt, true);
                DoClean(clean);
                result = true;
            }

            if (result)
            {
                wxString message;
                message.Printf(_("Cleaned \"%s - %s\""), m_pBuildingProject->GetTitle(), getBuildTargetName(bt));
                Manager::Get()->GetMacrosManager()->ReplaceMacros(message);
                LogMessage(message, cltNormal);
            }
            else
            {
                wxString message;
                message.Printf(_("Error cleaning \"%s - %s\""), m_pBuildingProject->GetTitle(), getBuildTargetName(bt));
                Manager::Get()->GetMacrosManager()->ReplaceMacros(message);
                LogMessage(COMPILER_ERROR_LOG + message, cltError);
            }
            break;
        }

        case bsTargetBuild:
        {
            // Build banner has already been printed at bsTargetPreBuild
            // run target build
            if ( UseMake(m_pBuildingProject) )
            {
                wxArrayString output, error;
                wxSetWorkingDirectory(m_pBuildingProject->GetExecutionDir());

                const wxString &askCmd = GetMakeCommandFor(mcAskRebuildNeeded, m_pBuildingProject, bt);

                Compiler* tgtCompiler = CompilerFactory::GetCompiler(bt->GetCompilerID());

                bool runMake = false;
                if (!askCmd.empty())
                {
                    if (tgtCompiler && tgtCompiler->GetSwitches().logging == clogFull)
                        cmds.Add(COMPILER_SIMPLE_LOG + _("Checking if target is up-to-date: ") + askCmd);

                    runMake = (wxExecute(askCmd, output, error, wxEXEC_SYNC | wxEXEC_NODISABLE) != 0);
                }
                else
                {
                    cmds.Add(COMPILER_SIMPLE_LOG +
                             _("The command that asks if a rebuild is needed is empty. Assuming rebuild is needed!"));
                    runMake = true;
                }

                if (runMake && tgtCompiler)
                {
                    bool isEmpty = false;
                    switch (tgtCompiler->GetSwitches().logging)
                    {
                        case clogFull:
                        {
                            const wxString &cmd = GetMakeCommandFor(mcBuild, m_pBuildingProject, bt);
                            if (!cmd.empty())
                            {
                                cmds.Add(COMPILER_SIMPLE_LOG + _("Running command: ") + cmd);
                                cmds.Add(cmd);
                            }
                            else
                                isEmpty = true;
                            break;
                        }

                        case clogSimple:
                            cmds.Add(COMPILER_SIMPLE_LOG + _("Using makefile: ") + m_pBuildingProject->GetMakefile());
                        case clogNone:
                        {
                            const wxString &cmd = GetMakeCommandFor(mcSilentBuild, m_pBuildingProject, bt);
                            if (!cmd.empty())
                                cmds.Add(cmd);
                            else
                                isEmpty = true;
                            break;
                        }

                        default:
                            break;
                    }

                    if (isEmpty)
                    {
                        cmds.Add(COMPILER_ERROR_LOG +
                                 _("Make command for 'Build project/target' is empty. Nothing will be built!"));
                    }

                }
            }
            else
                cmds = dc.GetCompileCommands(bt);

            bool hasCommands = cmds.GetCount();
            m_RunTargetPostBuild = hasCommands;
            m_RunProjectPostBuild = hasCommands;
            if (!hasCommands)
                LogMessage(_("Target is up to date."));
            break;
        }

        case bsTargetPostBuild:
        {
            // run target post-build steps
            if (m_RunTargetPostBuild || bt->GetAlwaysRunPostBuildSteps())
                cmds = dc.GetPostBuildCommands(bt);
            // reset
            m_RunTargetPostBuild = false;
            break;
        }

        case bsProjectPostBuild:
        {
            // run project post-build steps
            if (m_RunProjectPostBuild || m_pBuildingProject->GetAlwaysRunPostBuildSteps())
                cmds = dc.GetPostBuildCommands(nullptr);
            // reset
            m_pLastBuildingTarget = nullptr;
            m_RunProjectPostBuild = false;
            break;
        }

        case bsProjectDone:
        {
            m_pLastBuildingProject = nullptr;
            break;
        }

        case bsTargetDone: // fall-through
        case bsNone:       // fall-through
        default:
            break;
    }
    m_NextBuildState = GetNextStateBasedOnJob();
    AddToCommandQueue(cmds);
    Manager::Yield();
}

int CompilerGCC::GetTargetIndexFromName(cbProject* prj, const wxString& name)
{
    if (!prj || name.IsEmpty())
        return -1;
    for (int i = 0; i < prj->GetBuildTargetsCount(); ++i)
    {
        ProjectBuildTarget* bt_search =  prj->GetBuildTarget(i);
        if (bt_search->GetTitle() == name)
            return i;
    }
    return -1;
}

void CompilerGCC::ExpandTargets(cbProject* project, const wxString& targetName, wxArrayString& result)
{
    result.Clear();
    if (project)
    {
        ProjectBuildTarget* bt =  project->GetBuildTarget(targetName);
        if (bt) // real target
            result.Add(targetName);
        else // virtual target
            result = project->GetExpandedVirtualBuildTargetGroup(targetName);
    }
}

void CompilerGCC::PreprocessJob(cbProject* project, const wxString& targetName)
{
    wxArrayString tlist;

    // if not a workspace operation, clear any remaining (old) build jobs
    if (!m_IsWorkspaceOperation)
    {
        while (!m_BuildJobTargetsList.empty())
            m_BuildJobTargetsList.pop();
    }

    // calculate project/workspace dependencies
    wxArrayInt deps;
    if (!project)
        CalculateWorkspaceDependencies(deps);
    else
        CalculateProjectDependencies(project, deps);

    // loop all projects in the dependencies list
//    Manager::Get()->GetMessageManager()->Log(m_PageIndex, "** Creating deps"));
    for (size_t i = 0; i < deps.GetCount(); ++i)
    {
        cbProject* prj = Manager::Get()->GetProjectManager()->GetProjects()->Item(deps[i]);

        if (!prj->SupportsCurrentPlatform())
        {
            wxString msg;
            msg.Printf("\"%s\" does not support the current platform. Skipping...",
                       prj->GetTitle());

            Manager::Get()->GetLogManager()->LogWarning(msg, m_PageIndex);
            continue;
        }

        ExpandTargets(prj, targetName, tlist);

        if (tlist.GetCount() == 0)
        {
            wxString msg;
            msg.Printf("Warning: No target named '%s' in project '%s'. Project will not be built...",
                       targetName, prj->GetTitle());

            Manager::Get()->GetLogManager()->LogWarning(msg);
        }

        // add all matching targets in the job list
        for (size_t x = 0; x < tlist.GetCount(); ++x)
        {
            ProjectBuildTarget* tgt = prj->GetBuildTarget(tlist[x]);
            if (!tgt->SupportsCurrentPlatform())
            {
                wxString msg;
                msg.Printf("\"%s - %s\" does not support the current platform. Skipping...",
                           prj->GetTitle(), tlist[x]);

                Manager::Get()->GetLogManager()->LogWarning(msg, m_PageIndex);
                continue;
            }

            CompilerValidResult result = CompilerValid(tgt);
            if (!result.isValid)
            {
                PrintInvalidCompiler(tgt, result.compiler, "Skipping...");
                continue;
            }

            BuildJobTarget bjt;
            bjt.project = prj;
            bjt.targetName = tlist[x];

            m_BuildJobTargetsList.push(bjt);

//            Manager::Get()->GetMessageManager()->Log(m_PageIndex, "Job: %s - %s", prj->GetTitle().c_str(), prj->GetBuildTarget(tlist[x])->GetTitle().c_str()));
        }
    }

    // were there any jobs generated?
    if (m_BuildJobTargetsList.empty())
        NotifyJobDone(true);

//    Manager::Get()->GetMessageManager()->Log(m_PageIndex, "** Done creating deps"));
}

CompilerGCC::BuildJobTarget CompilerGCC::GetNextJob()
{
    BuildJobTarget ret;
    if (m_BuildJobTargetsList.empty())
        return ret;
    ret = m_BuildJobTargetsList.front();
    m_BuildJobTargetsList.pop();
    return ret;
}

const CompilerGCC::BuildJobTarget& CompilerGCC::PeekNextJob()
{
    static BuildJobTarget ret;

    if (m_BuildJobTargetsList.empty())
        return ret;
    return m_BuildJobTargetsList.front();
}

int CompilerGCC::DoBuild(bool clean, bool build)
{
    BuildJobTarget bj = GetNextJob();

    // no jobs list?
    if (!bj.project)
        return -2;

    // make sure all project files are saved
    if (    bj.project
        && (bj.project != m_pBuildingProject)
        && !bj.project->SaveAllFiles() )  // avoid saving when we only switch targets
    {
        Manager::Get()->GetLogManager()->Log(_("Could not save all files..."));
    }

    m_pBuildingProject = bj.project;
    m_BuildingTargetName = bj.targetName;
    ProjectBuildTarget* bt = bj.project->GetBuildTarget(bj.targetName);

    m_Clean = clean;
    m_Build = build;

    if (!bt || !CompilerValid(bt).isValid)
        return -2;

    BuildStateManagement();

    return 0;
}

void CompilerGCC::CalculateWorkspaceDependencies(wxArrayInt& deps)
{
    deps.Clear();
    ProjectsArray* arr = Manager::Get()->GetProjectManager()->GetProjects();
    for (size_t i = 0; i < arr->GetCount(); ++i)
    {
        CalculateProjectDependencies(arr->Item(i), deps);
    }
}

void CompilerGCC::CalculateProjectDependencies(cbProject* prj, wxArrayInt& deps)
{
    int prjidx = Manager::Get()->GetProjectManager()->GetProjects()->Index(prj);
    const ProjectsArray* arr = Manager::Get()->GetProjectManager()->GetDependenciesForProject(prj);
    if (!arr || !arr->GetCount())
    {
        // no dependencies; add the project in question and exit
        if (deps.Index(prjidx) == wxNOT_FOUND)
        {
//            Manager::Get()->GetMessageManager()->Log(m_PageIndex, "Adding dependency: %s", prj->GetTitle().c_str()));
            deps.Add(prjidx);
        }
        return;
    }

    for (size_t i = 0; i < arr->GetCount(); ++i)
    {
        cbProject* thisprj = arr->Item(i);
        if (!Manager::Get()->GetProjectManager()->CausesCircularDependency(prj, thisprj))
        {
            // recursively check dependencies
            CalculateProjectDependencies(thisprj, deps);

            // find out project's index in full (open) projects array
            ProjectsArray* parr = Manager::Get()->GetProjectManager()->GetProjects();
            int idx = parr->Index(thisprj);
            if (idx != wxNOT_FOUND)
            {
                // avoid duplicates
                if (deps.Index(idx) == wxNOT_FOUND)
                {
//                    Manager::Get()->GetMessageManager()->Log(m_PageIndex, "Adding dependency: %s", thisprj->GetTitle().c_str()));
                    deps.Add(idx);
                }
            }
        }
        else
            Manager::Get()->GetLogManager()->Log(wxString::Format(_("Circular dependency detected between \"%s\" and \"%s\". Skipping..."), prj->GetTitle(), thisprj->GetTitle()), m_PageIndex, Logger::warning);
    }

    // always add the project in question
    if (deps.Index(prjidx) == wxNOT_FOUND)
    {
//        Manager::Get()->GetMessageManager()->Log(m_PageIndex, "Adding dependency: %s", prj->GetTitle().c_str()));
        deps.Add(prjidx);
    }
}

int CompilerGCC::DoBuild(const wxString& target, bool clean, bool build, bool clearLog)
{
    wxString realTarget = target;
    if (realTarget.IsEmpty())
        realTarget = GetTargetString();

    // PREPARE (route / identity) before StopRunningDebugger or queue COMMIT.
    ActiveSourceRoute route = asrProject;
    wxString standalonePath;
    if (!m_IsWorkspaceOperation)
    {
        if (m_RunAfterCompile)
        {
            // Already PREPARE'd + COMMIT'd (OnCompileAndRun / Run "build now"): keep that identity.
            route = m_RunAfterCompileRoute;
            standalonePath = m_RunAfterCompilePath;
        }
        else if (!PrepareBuildOrRunRouting(route, standalonePath))
        {
            ClearRunAfterCompileContinuation();
            return -1;
        }
        if (route == asrProject)
        {
            AskForActiveProject();
            if (!m_pProject->GetAllowBuildWithoutSources()
                && !DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(m_pProject))
            {
                ClearRunAfterCompileContinuation();
                LogMessage(_("Cannot build: the active project has no source files."), cltError);
                return -1;
            }
        }
    }

    if (!StopRunningDebugger())
    {
        ClearRunAfterCompileContinuation();
        return -1;
    }

    if (!m_IsWorkspaceOperation && route == asrStandalone)
    {
        const int r = CompileFile(standalonePath);
        // -2/-3 with a live queue means the compile started and the link is waiting.
        if (r < 0 && !IsRunning())
            ClearRunAfterCompileContinuation();
        return r;
    }

    CheckProject();
    if (!m_pProject)
    {
        ClearRunAfterCompileContinuation();
        return -1;
    }

    if (realTarget.IsEmpty())
    {
        ClearRunAfterCompileContinuation();
        return -1;
    }

    if (!m_IsWorkspaceOperation)
    {
        DoClearErrors();
        InitBuildLog(false);
        DoPrepareQueue(clearLog);
        if (clean)
            NotifyCleanProject(realTarget);
    }

    PreprocessJob(m_pProject, realTarget);
    if (m_BuildJobTargetsList.empty())
    {
        ClearRunAfterCompileContinuation();
        return -1;
    }

    InitBuildState(bjProject, realTarget);
    if (DoBuild(clean, build))
    {
        ClearRunAfterCompileContinuation();
        return -2;
    }

    return DoRunQueue( Manager::Get()->GetConfigManager("compiler")->ReadInt("/idle_wake_up_timer", 100) );
}

int CompilerGCC::Build(const wxString& target)
{
#ifdef __WXMSW__
    if (!m_RecoveryRetryInProgress)
    {
        m_StandaloneDebugBuild = false;
        RememberRecoveryReplay(rrBuild, target);
    }
#endif
    m_LastBuildStep = true;
    cbClearBackticksCache();
    return DoBuild(target, false, true);
}

int CompilerGCC::Build(ProjectBuildTarget* target)
{
    return Build(target ? target->GetTitle() : wxString());
}

int CompilerGCC::Rebuild(ProjectBuildTarget* target)
{
    return Rebuild(target ? target->GetTitle() : wxString());
}

int CompilerGCC::Rebuild(const wxString& target)
{
#ifdef __WXMSW__
    if (!m_RecoveryRetryInProgress)
    {
        m_StandaloneDebugBuild = false;
        RememberRecoveryReplay(rrRebuild, target);
    }
#endif
    cbClearBackticksCache();
    m_LastBuildStep = Manager::Get()->GetConfigManager("compiler")->ReadBool("/rebuild_seperately", false);
    if (m_LastBuildStep)
        return DoBuild(target, true, true);

    int result = DoBuild(target, true, false);
    m_LastBuildStep = true;
    return result + DoBuild(target, false, true, false);
}

int CompilerGCC::DoWorkspaceBuild(const wxString& target, bool clean, bool build, bool clearLog)
{
    wxString realTarget = target;
    if (realTarget.IsEmpty())
        realTarget = GetTargetString();
    if (realTarget.IsEmpty())
        return -1;

    if (!StopRunningDebugger())
        return -1;

    DoPrepareQueue(clearLog);
    if (clean)
        NotifyCleanWorkspace();
    m_IsWorkspaceOperation = true;

    InitBuildLog(true);

    // save files from all projects as they might require each other...
    ProjectsArray* arr = Manager::Get()->GetProjectManager()->GetProjects();
    if (arr)
    {
        for (size_t i = 0; i < arr->GetCount(); ++i)
        {
            cbProject* prj = arr->Item(i);
            if (prj && !prj->SaveAllFiles())
                Manager::Get()->GetLogManager()->Log(wxString::Format(_("Could not save all files of %s..."), prj->GetTitle()), m_PageIndex);
        }
    }

    // create list of jobs to run (project->realTarget pairs)
    PreprocessJob(nullptr, realTarget);
    if (m_BuildJobTargetsList.empty())
        return -1;

    InitBuildState(bjWorkspace, realTarget);

    DoBuild(clean,build);
    m_IsWorkspaceOperation = false;

    return DoRunQueue( Manager::Get()->GetConfigManager("compiler")->ReadInt("/idle_wake_up_timer", 100) );
}

int CompilerGCC::BuildWorkspace(const wxString& target)
{
    cbClearBackticksCache();
    return DoWorkspaceBuild(target, false, true);
}

int CompilerGCC::RebuildWorkspace(const wxString& target)
{
    cbClearBackticksCache();
    m_LastBuildStep = Manager::Get()->GetConfigManager("compiler")->ReadBool("/rebuild_seperately", false);
    if (m_LastBuildStep)
        return DoWorkspaceBuild(target, true, true);

    int result = DoWorkspaceBuild(target, true, false);
    m_LastBuildStep = true;
    return result + DoWorkspaceBuild(target, false, true, false);
}

int CompilerGCC::CleanWorkspace(const wxString& target)
{
    cbClearBackticksCache();
    return DoWorkspaceBuild(target, true, false);
}

#ifdef __WXMSW__
namespace
{
static const int kDiscoverAttempts = 10;
static const unsigned long long kFileTimeSlack = 10000000ULL; // 1 second

struct WinProc
{
    unsigned long pid;
    unsigned long ppid;
    wxString image;
};

static bool IsConsoleHostImage(const wxString& image)
{
    return image.IsSameAs("conhost.exe", false)
        || image.IsSameAs("OpenConsole.exe", false);
}

static bool IsConsoleRunnerImage(const wxString& image)
{
    return image.IsSameAs("cb_console_runner.exe", false);
}

static std::vector<WinProc> SnapshotProcesses()
{
    std::vector<WinProc> out;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return out;
    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snap, &entry))
    {
        do
        {
            WinProc proc;
            proc.pid = entry.th32ProcessID;
            proc.ppid = entry.th32ParentProcessID;
            proc.image = entry.szExeFile;
            out.push_back(proc);
            entry.dwSize = sizeof(entry);
        }
        while (Process32NextW(snap, &entry));
    }
    CloseHandle(snap);
    return out;
}

static void CollectDescendants(unsigned long root, const std::vector<WinProc>& procs, std::vector<unsigned long>& out)
{
    std::vector<unsigned long> queue(1, root);
    for (size_t i = 0; i < queue.size(); ++i)
    {
        for (const WinProc& proc : procs)
        {
            if (proc.ppid == queue[i] && proc.pid != queue[i])
            {
                out.push_back(proc.pid);
                queue.push_back(proc.pid);
            }
        }
    }
}

static wxString QueryProcessImagePath(unsigned long pid)
{
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!handle)
        return wxString();
    wchar_t buf[32768];
    DWORD len = 32767;
    wxString path;
    if (QueryFullProcessImageNameW(handle, 0, buf, &len))
        path = buf;
    CloseHandle(handle);
    return path;
}

static unsigned long long NowFileTime()
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER value;
    value.LowPart = ft.dwLowDateTime;
    value.HighPart = ft.dwHighDateTime;
    return value.QuadPart;
}

static bool ReadCreationTime(HANDLE handle, unsigned long long* out)
{
    FILETIME created, exited, kernel, user;
    if (!GetProcessTimes(handle, &created, &exited, &kernel, &user))
        return false;
    ULARGE_INTEGER value;
    value.LowPart = created.dwLowDateTime;
    value.HighPart = created.dwHighDateTime;
    *out = value.QuadPart;
    return true;
}

static wxString NormalizeExecutablePath(const wxString& path)
{
    if (path.empty())
        return path;
    wxFileName name(path);
    name.Normalize(wxPATH_NORM_ENV_VARS | wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE | wxPATH_NORM_LONG);
    return name.GetFullPath();
}

static bool SameExecutablePath(const wxString& left, const wxString& right)
{
    if (left.empty() || right.empty())
        return false;
    return NormalizeExecutablePath(left).IsSameAs(NormalizeExecutablePath(right), false);
}

static std::vector<unsigned long> ProcessesWithExactImage(const wxString& path, unsigned long long minCreate)
{
    std::vector<unsigned long> hits;
    const wxString want = NormalizeExecutablePath(path);
    const wxString base = wxFileName(want).GetFullName();
    if (want.empty() || base.empty())
        return hits;
    const std::vector<WinProc> procs = SnapshotProcesses();
    for (const WinProc& proc : procs)
    {
        if (!proc.image.IsSameAs(base, false))
            continue;
        HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, proc.pid);
        if (!handle)
            continue;
        unsigned long long created = 0;
        const bool gotTime = ReadCreationTime(handle, &created);
        wchar_t buf[32768];
        DWORD len = 32767;
        wxString image;
        if (QueryFullProcessImageNameW(handle, 0, buf, &len))
            image = buf;
        CloseHandle(handle);
        if (!gotTime || !SameExecutablePath(image, want))
            continue;
        if (minCreate && created + kFileTimeSlack < minCreate)
            continue;
        hits.push_back(proc.pid);
    }
    return hits;
}

static bool FileLockedForReplace(const wxString& path)
{
    HANDLE handle = CreateFileW(path.wc_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle != INVALID_HANDLE_VALUE)
    {
        CloseHandle(handle);
        return false;
    }
    const DWORD err = GetLastError();
    return err == ERROR_SHARING_VIOLATION || err == ERROR_LOCK_VIOLATION || err == ERROR_ACCESS_DENIED;
}

static DWORD WaitProcessPump(HANDLE handle, DWORD timeoutMs)
{
    const DWORD start = GetTickCount();
    for (;;)
    {
        const DWORD elapsed = GetTickCount() - start;
        if (elapsed >= timeoutMs)
            return WAIT_TIMEOUT;
        const DWORD slice = timeoutMs - elapsed;
        const DWORD waited = MsgWaitForMultipleObjects(1, &handle, FALSE, slice, QS_ALLINPUT);
        if (waited == WAIT_OBJECT_0 || waited == WAIT_TIMEOUT)
            return waited;
        if (waited == WAIT_OBJECT_0 + 1)
        {
            MSG msg;
            while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
            continue;
        }
        return waited;
    }
}

static void TerminateConsoleTree(unsigned long runnerPid, unsigned long targetPid)
{
    if (!runnerPid)
        return;
    const std::vector<WinProc> procs = SnapshotProcesses();
    std::vector<unsigned long> desc;
    CollectDescendants(runnerPid, procs, desc);

    auto finish = [&](unsigned long pid, const wxString& image, bool belongs)
    {
        if (!belongs)
            return;
        if (pid == targetPid)
            return;
        if (image.IsSameAs("WindowsTerminal.exe", false) || image.IsSameAs("wt.exe", false))
            return;
        const bool host = IsConsoleHostImage(image) || IsConsoleRunnerImage(image) || pid == runnerPid;
        if (!host)
            return;
        HANDLE handle = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
        if (!handle)
            return;
        TerminateProcess(handle, 1);
        CloseHandle(handle);
    };

    for (const WinProc& proc : procs)
        finish(proc.pid, proc.image, proc.pid == runnerPid);
    for (unsigned long pid : desc)
    {
        wxString image;
        for (const WinProc& proc : procs)
        {
            if (proc.pid == pid)
                image = proc.image;
        }
        finish(pid, image, true);
    }
}

static bool StopExactProcess(unsigned long pid, const wxString& path, wxString* failure)
{
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE,
                                FALSE, pid);
    if (!handle)
    {
        if (failure)
            *failure = wxString::Format("pid %lu is not running", pid);
        return false;
    }
    unsigned long long created = 0;
    wchar_t buf[32768];
    DWORD len = 32767;
    const bool gotTime = ReadCreationTime(handle, &created);
    wxString image;
    if (QueryFullProcessImageNameW(handle, 0, buf, &len))
        image = buf;
    if (!gotTime || !SameExecutablePath(image, path))
    {
        CloseHandle(handle);
        if (failure)
            *failure = wxString::Format("pid %lu is not %s", pid, path);
        return false;
    }
    if (!TerminateProcess(handle, 1))
    {
        const DWORD err = GetLastError();
        CloseHandle(handle);
        if (failure)
            *failure = wxString::Format("TerminateProcess pid %lu failed (%lu)", pid, err);
        return false;
    }
    const DWORD waited = WaitProcessPump(handle, 3000);
    CloseHandle(handle);
    if (waited != WAIT_OBJECT_0)
    {
        if (failure)
            *failure = wxString::Format("pid %lu did not exit", pid);
        return false;
    }
    if (FileLockedForReplace(path))
    {
        if (failure)
            *failure = "executable is still locked after the process exited";
        return false;
    }
    return true;
}
}

wxString CompilerGCC::AbsoluteExecutablePath(ProjectBuildTarget* target) const
{
    if (!target)
        return wxString();
    wxString out = UnixFilename(target->GetOutputFilename());
    Manager::Get()->GetMacrosManager()->ReplaceMacros(out, target);
    wxFileName name(out);
    cbProject* project = target->GetParentProject();
    if (name.IsRelative() && project)
        name.MakeAbsolute(project->GetBasePath());
    return NormalizeExecutablePath(name.GetFullPath());
}

void CompilerGCC::LogRunNote(const wxString& message)
{
    Manager::Get()->GetLogManager()->DebugLog("Run: " + message);
    LogMessage(message, cltInfo);
}

void CompilerGCC::RememberRecoveryReplay(RecoveryReplay kind, const wxString& arg)
{
    m_RecoveryReplay = kind;
    m_RecoveryReplayArg = arg;
    m_RecoveryOfferDone = false;
}

void CompilerGCC::ClearTrackedRun(const wxString& reason)
{
    if (m_TrackedRun.process)
    {
        CloseHandle(static_cast<HANDLE>(m_TrackedRun.process));
        m_TrackedRun.process = nullptr;
    }
    if (m_TrackedRun.active || m_TrackedRun.runnerPid || m_TrackedRun.targetPid)
        LogRunNote("cleared run (" + reason + ")");
    m_TrackedRun = TrackedConsoleRun();
}

void CompilerGCC::ReleaseRunReservationIfIdle()
{
    if (m_TrackedRun.active || IsProcessRunning())
        return;
    ProjectManager* manager = Manager::Get()->GetProjectManager();
    if (manager && manager->GetIsRunning() == this)
        manager->SetIsRunning(nullptr);
}

bool CompilerGCC::AdoptTrackedTarget(long pid)
{
    if (pid <= 0)
        return false;
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE,
                                FALSE, static_cast<DWORD>(pid));
    if (!handle)
    {
        LogRunNote(wxString::Format("could not open target pid %ld", pid));
        return false;
    }
    unsigned long long created = 0;
    wchar_t buf[32768];
    DWORD len = 32767;
    if (!ReadCreationTime(handle, &created) ||
        !QueryFullProcessImageNameW(handle, 0, buf, &len) ||
        !SameExecutablePath(buf, m_TrackedRun.targetPath))
    {
        CloseHandle(handle);
        LogRunNote(wxString::Format("pid %ld is not %s", pid, m_TrackedRun.targetPath));
        return false;
    }
    if (m_TrackedRun.launchTime && created + kFileTimeSlack < m_TrackedRun.launchTime)
    {
        CloseHandle(handle);
        LogRunNote(wxString::Format("pid %ld started before this run; not adopting", pid));
        return false;
    }
    if (m_TrackedRun.process)
        CloseHandle(static_cast<HANDLE>(m_TrackedRun.process));
    m_TrackedRun.process = handle;
    m_TrackedRun.targetPid = pid;
    m_TrackedRun.createdTime = created;
    m_TrackedRun.creationKnown = true;
    LogRunNote(wxString::Format("target pid %ld path %s (runner pid %ld)",
                                pid, m_TrackedRun.targetPath, m_TrackedRun.runnerPid));
    return true;
}

bool CompilerGCC::DiscoverTrackedTarget()
{
    if (!m_TrackedRun.active || m_TrackedRun.targetPath.empty())
        return false;
    if (m_TrackedRun.targetPid && m_TrackedRun.process)
        return true;

    if (SameExecutablePath(QueryProcessImagePath(static_cast<unsigned long>(m_TrackedRun.runnerPid)),
                           m_TrackedRun.targetPath))
        return AdoptTrackedTarget(m_TrackedRun.runnerPid);

    const std::vector<WinProc> procs = SnapshotProcesses();
    std::vector<unsigned long> descendants;
    CollectDescendants(static_cast<unsigned long>(m_TrackedRun.runnerPid), procs, descendants);
    std::vector<long> hits;
    for (unsigned long pid : descendants)
    {
        if (SameExecutablePath(QueryProcessImagePath(pid), m_TrackedRun.targetPath))
            hits.push_back(static_cast<long>(pid));
    }
    if (hits.size() == 1)
        return AdoptTrackedTarget(hits[0]);
    if (hits.size() > 1)
    {
        LogRunNote("several descendant processes match the target path; not choosing one");
        return false;
    }

    ++m_TrackedRun.discoverAttempts;
    if (m_TrackedRun.discoverAttempts < kDiscoverAttempts)
        return false;

    const std::vector<unsigned long> global = ProcessesWithExactImage(m_TrackedRun.targetPath, m_TrackedRun.launchTime);
    if (global.size() == 1)
        return AdoptTrackedTarget(static_cast<long>(global[0]));

    LogRunNote(wxString::Format("target process not observed for %s (runner pid %ld)",
                                m_TrackedRun.targetPath, m_TrackedRun.runnerPid));
    ClearTrackedRun("target not observed");
    ReleaseRunReservationIfIdle();
    return false;
}

void CompilerGCC::RefreshTrackedRun()
{
    if (!m_TrackedRun.active)
        return;
    if (m_TrackedRun.process)
    {
        const DWORD waited = WaitForSingleObject(static_cast<HANDLE>(m_TrackedRun.process), 0);
        if (waited == WAIT_OBJECT_0)
        {
            if (m_TrackedRun.terminationRequested)
                return;
            LogRunNote(wxString::Format("target exit observed pid %ld (%s)",
                                        m_TrackedRun.targetPid, m_TrackedRun.targetPath));
            ClearTrackedRun("target exit observed");
            ReleaseRunReservationIfIdle();
            if (!IsProcessRunning())
                m_timerIdleWakeUp.Stop();
            return;
        }
        if (waited == WAIT_TIMEOUT)
            return;
    }

    const wxLongLong now = wxGetUTCTimeMillis();
    if (m_TrackedRun.lastDiscoverMs != 0 && (now - m_TrackedRun.lastDiscoverMs) < 200)
        return;
    m_TrackedRun.lastDiscoverMs = now;
    DiscoverTrackedTarget();
}

void CompilerGCC::BeginTrackedRun(long runnerPid, const wxString& targetPath)
{
    if (m_TrackedRun.active)
        ClearTrackedRun("replaced by a new run");
    const wxString path = NormalizeExecutablePath(targetPath);
    if (runnerPid <= 0 || path.empty())
    {
        LogRunNote("run target path unknown; the console runner is not treated as the user's program");
        return;
    }
    m_TrackedRun = TrackedConsoleRun();
    m_TrackedRun.active = true;
    m_TrackedRun.runnerPid = runnerPid;
    m_TrackedRun.targetPath = path;
    m_TrackedRun.launchTime = NowFileTime();
    LogRunNote(wxString::Format("runner pid %ld target path %s", runnerPid, path));
    DiscoverTrackedTarget();
}

void CompilerGCC::KillAssociatedConsole()
{
    const unsigned long runnerPid = static_cast<unsigned long>(m_TrackedRun.runnerPid);
    const unsigned long targetPid = static_cast<unsigned long>(m_TrackedRun.targetPid);
    if (!runnerPid)
        return;
    TerminateConsoleTree(runnerPid, targetPid);
    LogRunNote(wxString::Format("console cleanup requested for runner pid %lu", runnerPid));

    const std::vector<WinProc> procs = SnapshotProcesses();
    std::vector<unsigned long> descendants;
    CollectDescendants(runnerPid, procs, descendants);
    for (const WinProc& proc : procs)
    {
        if (!IsConsoleRunnerImage(proc.image) || proc.pid == runnerPid)
            continue;
        bool ours = false;
        for (unsigned long pid : descendants)
        {
            if (pid == proc.pid)
                ours = true;
        }
        if (!ours)
            LogRunNote(wxString::Format("unrelated console runner pid %lu left running", proc.pid));
    }
}

bool CompilerGCC::TerminateTrackedRunAndWait()
{
    if (!m_TrackedRun.active)
        return true;
    if (!m_TrackedRun.targetPid)
        DiscoverTrackedTarget();

    m_TrackedRun.terminationRequested = true;
    LogRunNote(wxString::Format("Abort requested termination runner pid %ld target pid %ld path %s",
                                m_TrackedRun.runnerPid, m_TrackedRun.targetPid, m_TrackedRun.targetPath));
    LogMessage(_("Stopping the running program."), cltInfo);

    if (!m_TrackedRun.targetPid || !m_TrackedRun.process)
    {
        m_TrackedRun.terminationFailed = true;
        LogRunNote("Abort found no target process");
        LogMessage(_("Could not stop the running program."), cltError);
        m_TrackedRun.terminationRequested = false;
        return false;
    }

    HANDLE probe = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(m_TrackedRun.targetPid));
    if (!probe)
    {
        LogRunNote(wxString::Format("target pid %ld no longer exists", m_TrackedRun.targetPid));
        const long runnerPid = m_TrackedRun.runnerPid;
        const long targetPid = m_TrackedRun.targetPid;
        m_TrackedRun.runnerPid = runnerPid;
        KillAssociatedConsole();
        ClearTrackedRun("target already exited");
        ReleaseRunReservationIfIdle();
        (void)targetPid;
        return true;
    }
    unsigned long long created = 0;
    wchar_t buf[32768];
    DWORD len = 32767;
    const bool same = ReadCreationTime(probe, &created) &&
                      m_TrackedRun.creationKnown &&
                      created == m_TrackedRun.createdTime &&
                      QueryFullProcessImageNameW(probe, 0, buf, &len) &&
                      SameExecutablePath(buf, m_TrackedRun.targetPath);
    CloseHandle(probe);
    if (!same)
    {
        LogRunNote(wxString::Format("pid %ld no longer refers to %s; not stopping it",
                                    m_TrackedRun.targetPid, m_TrackedRun.targetPath));
        LogMessage(_("The running program could not be identified safely, so it was not stopped."), cltError);
        ClearTrackedRun("pid identity changed");
        ReleaseRunReservationIfIdle();
        return false;
    }

    const long runnerPid = m_TrackedRun.runnerPid;
    const long targetPid = m_TrackedRun.targetPid;
    HANDLE handle = static_cast<HANDLE>(m_TrackedRun.process);
    if (!TerminateProcess(handle, 1))
    {
        LogRunNote(wxString::Format("TerminateProcess failed for target pid %ld (error %lu)",
                                    targetPid, GetLastError()));
        m_TrackedRun.terminationFailed = true;
        m_TrackedRun.terminationRequested = false;
        LogMessage(_("Could not stop the running program."), cltError);
        return false;
    }

    const DWORD waited = WaitProcessPump(handle, 3000);
    if (waited != WAIT_OBJECT_0)
    {
        LogRunNote(wxString::Format("target pid %ld did not exit after Abort", targetPid));
        m_TrackedRun.terminationFailed = true;
        m_TrackedRun.terminationRequested = false;
        LogMessage(_("Could not stop the running program."), cltError);
        return false;
    }

    LogRunNote(wxString::Format("termination succeeded; target exit observed pid %ld", targetPid));
    m_TrackedRun.runnerPid = runnerPid;
    m_TrackedRun.targetPid = targetPid;
    KillAssociatedConsole();
    ClearTrackedRun("termination succeeded");
    ReleaseRunReservationIfIdle();
    return true;
}

bool CompilerGCC::OfferLockedExecutableRecovery(const wxString& producedExecutable)
{
    if (producedExecutable.empty() || Manager::IsBatchBuild())
        return false;
    cbDebuggerPlugin* debugger = Manager::Get()->GetDebuggerManager()->GetActiveDebugger();
    if (m_StandaloneDebugBuild || (debugger && (debugger->IsRunning() || debugger->WaitingCompilerToFinish())))
    {
        LogRunNote("recovery skipped because a debugger build is in progress");
        return false;
    }

    const wxString path = NormalizeExecutablePath(producedExecutable);
    if (path.empty() || !wxFileExists(path) || !FileLockedForReplace(path))
        return false;

    m_RecoveryOfferDone = true;
    const std::vector<unsigned long> matches = ProcessesWithExactImage(path, 0);
    const wxString name = wxFileName(path).GetFullName();
    LogRunNote(wxString::Format("recovery: %s is locked by %u matching process(es)",
                                path, static_cast<unsigned>(matches.size())));

    wxWindow* parent = Manager::Get()->GetAppWindow();
    if (matches.size() != 1)
    {
        LogRunNote(matches.empty()
                       ? "recovery declined: executable is in use but no process has that exact path"
                       : "recovery declined: more than one process has this exact path");
        cbMessageBox(wxString::Format(_("The program \"%s\" appears to be in use, so Windows cannot replace the executable."), name),
                     _("Rebuild"), wxOK | wxICON_WARNING, parent);
        return false;
    }

    wxMessageDialog dialog(parent,
                           wxString::Format(_("The program \"%s\" is still running, so Windows cannot replace the executable.\n\nStop the program and rebuild?"), name),
                           _("Rebuild"),
                           wxYES_NO | wxICON_QUESTION);
    dialog.SetYesNoLabels(_("Stop and rebuild"), _("Cancel"));
    if (dialog.ShowModal() != wxID_YES)
    {
        LogRunNote("recovery cancelled");
        return false;
    }

    const unsigned long pid = matches[0];
    const long runnerForCleanup = (m_TrackedRun.active && m_TrackedRun.targetPid == static_cast<long>(pid))
                                  ? m_TrackedRun.runnerPid : 0;
    if (m_TrackedRun.active)
        m_TrackedRun.terminationRequested = true;

    wxString failure;
    if (!StopExactProcess(pid, path, &failure))
    {
        if (m_TrackedRun.active)
            m_TrackedRun.terminationRequested = false;
        LogRunNote("recovery termination failed: " + failure);
        LogMessage(_("Could not stop the running program."), cltError);
        return false;
    }
    LogRunNote(wxString::Format("recovery stopped pid %lu (%s)", pid, path));
    if (runnerForCleanup > 0)
        TerminateConsoleTree(static_cast<unsigned long>(runnerForCleanup), pid);

    if (m_TrackedRun.active &&
        (m_TrackedRun.targetPid == static_cast<long>(pid) || SameExecutablePath(m_TrackedRun.targetPath, path)))
    {
        ClearTrackedRun("recovery stopped target");
        ReleaseRunReservationIfIdle();
    }
    else if (m_TrackedRun.active)
        m_TrackedRun.terminationRequested = false;

    const std::vector<WinProc> procs = SnapshotProcesses();
    for (const WinProc& proc : procs)
    {
        if (IsConsoleRunnerImage(proc.image))
            LogRunNote(wxString::Format("console runner pid %lu still present after recovery", proc.pid));
    }

    if (m_RecoveryReplay == rrNone)
    {
        LogRunNote("recovery stopped the program; no build was replayed");
        return false;
    }
    m_RecoveryRetryInProgress = true;
    LogRunNote("recovery retry scheduled");
    LogMessage(_("Rebuilding after the program stopped."), cltInfo);
    CallAfter(&CompilerGCC::ReplayRecoveryBuild);
    return true;
}

void CompilerGCC::ReplayRecoveryBuild()
{
    const RecoveryReplay kind = m_RecoveryReplay;
    const wxString arg = m_RecoveryReplayArg;
    int result = -1;
    switch (kind)
    {
        case rrCompileFile:
            result = CompileFile(arg);
            break;
        case rrBuild:
            result = Build(arg);
            break;
        case rrRebuild:
            result = Rebuild(arg);
            break;
        default:
            m_RecoveryRetryInProgress = false;
            LogRunNote("recovery retry has no build to repeat");
            return;
    }
    if (result < 0 && !IsRunning())
    {
        LogRunNote("recovery retry was not started");
        m_RecoveryRetryInProgress = false;
    }
}
#endif

int CompilerGCC::KillProcess()
{
    ResetBuildState();
    ClearRunAfterCompileContinuation();
#ifdef __WXMSW__
    RefreshTrackedRun();
    bool abortingRun = m_TrackedRun.active;
    for (const CompilerProcess& proc : m_CompilerProcessList)
    {
        if (proc.isRun && proc.pProcess)
            abortingRun = true;
    }
#else
    const bool abortingRun = false;
#endif
    if (!IsProcessRunning() && !abortingRun)
        return 0;
    if (!abortingRun && !m_CommandQueue.LastCommandWasRun())
        LogMessage(_("Aborting build..."), cltInfo, ltMessages);
    wxKillError ret = wxKILL_OK;

    m_CommandQueue.Clear();

    ProjectManager* projectManager = Manager::Get()->GetProjectManager();
    bool isRunning = projectManager->GetIsRunning() == this;

#ifdef __WXMSW__
    // SetIsRunning(this) is not set on every Run queue path (e.g. standalone file run).
    const bool programConsoleSessionActive = ProgramConsole::IsRunSessionActive();
    bool programConsoleEnded = false;
    bool runStopFailed = false;
    if (abortingRun)
        runStopFailed = !TerminateTrackedRunAndWait();
#else
    const bool programConsoleSessionActive = false;
    bool programConsoleEnded = false;
    const bool runStopFailed = false;
#endif

    for (CompilerProcess &p : m_CompilerProcessList)
    {
#ifdef __WXMSW__
        // A live target is stopped by TerminateTrackedRunAndWait. A runner
        // whose target has already exited can still be stopped here.
        if (p.isRun && m_TrackedRun.active)
            continue;

        // Dummy PID 1 marks Program Console runs; session may already be inactive here.
        const bool stopThisProgramConsoleRun = p.isRun && p.pProcess
            && (programConsoleSessionActive || p.PID == 1);
#else
        const bool stopThisProgramConsoleRun = false;
#endif
        if (!p.pProcess)
            continue;

        #if defined(WIN32) && defined(ENABLE_SIGTERM)
        if (!stopThisProgramConsoleRun)
            ::GenerateConsoleCtrlEvent(0, p.PID);
        #endif

        // Close input pipe
        p.pProcess->CloseOutput();
        ((PipedProcess*) p.pProcess)->ForfeitStreams();

        wxLogNull nullLog;

        if (stopThisProgramConsoleRun)
        {
            // ProgramConsole-owned runs: never call wxProcess::Kill() with the dummy PID.
            // End the ConPTY session first (terminates the child), then dispose the tracker.
            PipedProcess* tracker = static_cast<PipedProcess*>(p.pProcess);
            p.pProcess = nullptr;
            p.PID = 0;
            p.isRun = false;
            p.runTarget.clear();

            if (!programConsoleEnded)
            {
                ProgramConsole::EndRunSession();
                programConsoleEnded = true;
            }
            delete tracker;
            ret = wxKILL_OK;
        }
        else if (isRunning)
        {
            // We are running a target, so just kill it to prevent any SIGTERM handlers to prevent
            // the termination.
            ret = wxProcess::Kill(p.PID, wxSIGKILL, wxKILL_CHILDREN);
            ProgramConsole::EndRunSession();
        }
        else
        {
            // This is a compilation process and compilers generally don't prevent SIGTERM, in fact
            // they handle it correctly and clean up file, so we're supposed to use SIGTERM on them.
            // If we use SIGKILL they might leave some partially written files, partially written
            // object files pretty bad, because they lead to broken incremental builds (the linking
            // fails).
            ret = wxProcess::Kill(p.PID, wxSIGTERM, wxKILL_CHILDREN);
        }


        // According wxWidgets Documentation [1] OnTerminate is never called if we use
        // wxProcess::Kill. The pointer to the wxProcess object is used to check if the
        // process is still running. It is set to nullptr in the OnTerminate  function
        // of PipedProcess. But if we use wxProcess::Kill this function is never
        // called, so we have to set it to nullptr here. The wxProcess object is
        // deleted by wxWidgets, so we simply can set this pointer to nullptr
        // after killing the process...
        //
        // [1] https://docs.wxwidgets.org/trunk/classwx_process.html#aa378b7e705c9191431cad51a81581836
        // Must clear PID too: GetNextAvailableProcessIndex requires both null.
        // Leaving a stale PID after abort permanently blocks DoRunQueue (-2), so
        // Build / Build and Run appear to do nothing until restart.
        p.pProcess = nullptr;
        p.PID = 0;

        if (!platform::windows)
        {
            if (ret != wxKILL_OK)
            {
                // No need to tell the user about the errors - just keep him waiting.
                Manager::Get()->GetLogManager()->Log(wxString::Format(_("Aborting process %ld ..."), p.PID), m_PageIndex);
            }
            else switch (ret)
            {
                case wxKILL_OK:
                    Manager::Get()->GetLogManager()->Log(_("Process aborted (killed)."), m_PageIndex);
//                case wxKILL_ACCESS_DENIED: cbMessageBox(_("Access denied"));     break;
//                case wxKILL_NO_PROCESS:    cbMessageBox(_("No process"));        break;
//                case wxKILL_BAD_SIGNAL:    cbMessageBox(_("Bad signal"));        break;
//                case wxKILL_ERROR:         cbMessageBox(_("Unspecified error")); break;
                case wxKILL_ACCESS_DENIED: // fall-through
                case wxKILL_NO_PROCESS:    // fall-through
                case wxKILL_BAD_SIGNAL:    // fall-through
                case wxKILL_ERROR:         // fall-through
                default:                   break;
            }
        }
    }

    if ((isRunning || programConsoleEnded) && !runStopFailed)
    {
#ifdef __WXMSW__
        if (!m_TrackedRun.active)
#endif
            projectManager->SetIsRunning(nullptr);
    }
#ifdef __WXMSW__
    if (programConsoleEnded)
        m_timerIdleWakeUp.Stop();
#endif
    return ret;
}

bool CompilerGCC::IsRunning() const
{
#ifdef __WXMSW__
    if (m_TrackedRun.active)
        return true;
#endif
    return m_BuildJob != bjIdle || IsProcessRunning() || m_CommandQueue.GetCount();
}

ProjectBuildTarget* CompilerGCC::GetBuildTargetForFile(ProjectFile* pf)
{
    if (!pf)
        return nullptr;

    if (!pf->buildTargets.GetCount())
    {
        cbMessageBox(_("That file isn't assigned to any target."),
                    _("Information"), wxICON_INFORMATION);
        return nullptr;
    }
    // If a virtual target is selected, ask for build target.
    if (m_RealTargetIndex == -1)
    {
        int idx = DoGUIAskForTarget();
        if (idx == -1)
            return nullptr;
        return m_pProject->GetBuildTarget(idx);
    }

    // Use currently selected non-virtual target.
    // If the file is not added to this target return nullptr.
    const wxString &targetName = m_Targets[m_TargetIndex];
    if (std::find(pf->buildTargets.begin(), pf->buildTargets.end(), targetName) == pf->buildTargets.end())
        return nullptr;
    return m_pProject->GetBuildTarget(targetName);
}

int CompilerGCC::CompileFile(const wxString& file)
{
#ifdef __WXMSW__
    if (!m_RecoveryRetryInProgress)
    {
        m_StandaloneDebugBuild = false;
        RememberRecoveryReplay(rrCompileFile, file);
    }
#endif
    CheckProject();

    ProjectFile* pf = m_pProject ? m_pProject->GetFileByFilename(file, true, false) : nullptr;
    if (!pf)
    {
        // Standalone: flush/validate identity before DoPrepareQueue (COMMIT).
        wxString path = file;
        EditorBase* eb = Manager::Get()->GetEditorManager()->IsOpen(path);
        if (eb)
        {
            if (!eb->Save())
            {
                ClearRunAfterCompileContinuation();
                return -1;
            }
            path = eb->GetFilename();
        }
        if (path.empty() || FileTypeOf(path) != ftSource)
        {
            ClearRunAfterCompileContinuation();
            LogMessage(_("Active file is not a compilable source file."), cltError);
            return -1;
        }

        DoClearErrors();
        DoPrepareQueue(false);
        PrintBanner(baBuildFile, nullptr, nullptr);
        if (!CompilerValid(nullptr).isValid)
        {
            ClearRunAfterCompileContinuation();
            return -1;
        }
        return CompileFileWithoutProject(path);
    }

    DoClearErrors();
    DoPrepareQueue(false);

    ProjectBuildTarget* bt = GetBuildTargetForFile(pf);
    PrintBanner(baBuildFile, m_pProject, bt);

    if ( !CompilerValid(bt).isValid )
    {
        ClearRunAfterCompileContinuation();
        return -1;
    }
    if (!bt)
    {
        ClearRunAfterCompileContinuation();
        const wxString err(_("error: Cannot find target for file"));
        LogMessage(pf->relativeToCommonTopLevelPath + ": " + err, cltError);
        LogWarningOrError(cltError, m_pProject, pf->relativeToCommonTopLevelPath, wxEmptyString, err);
        return -2;
    }
    if (m_pProject)
        wxSetWorkingDirectory(m_pProject->GetBasePath());
    return CompileFileDefault(m_pProject, pf, bt); // compile file using default build system
}

int CompilerGCC::CompileFileWithoutProject(const wxString& file)
{
    // compile single file not belonging to a project.
    // Caller should pass the post-Save path (v2.2 M2). If an editor is still open
    // under that path, flush it and re-read the filename after Save (never keep Untitled).
    wxString path = file;
    EditorBase* eb = Manager::Get()->GetEditorManager()->IsOpen(path);
    if (eb)
    {
        if (!eb->Save())
        {
            ClearRunAfterCompileContinuation();
            return -1;
        }
        path = eb->GetFilename();
    }
    if (path.empty() || FileTypeOf(path) != ftSource)
    {
        ClearRunAfterCompileContinuation();
        LogMessage(_("Active file is not a compilable source file."), cltError);
        return -1;
    }

    // switch to the default compiler
    SwitchCompiler(CompilerFactory::GetDefaultCompilerID());
    Manager::Get()->GetMacrosManager()->Reset();

    Compiler* compiler = CompilerFactory::GetDefaultCompiler();

    // get compile commands for file (always linked as console-executable)
    DirectCommands dc(this, compiler, nullptr, m_PageIndex);
    wxArrayString compile = dc.GetCompileSingleFileCommand(path);
#ifdef __WXMSW__
    wxFileName standaloneExe(path);
    standaloneExe.SetExt(FileFilters::EXECUTABLE_EXT);
    m_StandaloneLinkOutput = standaloneExe.GetFullPath();
#endif
    if (compile.IsEmpty())
    {
        ClearRunAfterCompileContinuation();
        LogMessage(_("No compile commands for file: ") + path, cltError);
        return -1;
    }
    AddToCommandQueue(compile);
#ifdef __WXMSW__
    m_StandaloneLinkOutput.clear();
#endif

    return DoRunQueue( Manager::Get()->GetConfigManager("compiler")->ReadInt("/idle_wake_up_timer", 100) );
}

int CompilerGCC::CompileStandaloneFileForDebug(const wxString& file)
{
#ifdef __WXMSW__
    m_StandaloneDebugBuild = true;
#endif
    // Always-rebuild single file for no-project Debug: default compiler options, but
    // with that compiler's "Produce debugging symbols" CompOption applied and strip off.
    Manager::Get()->GetEditorManager()->Save(file);

    SwitchCompiler(CompilerFactory::GetDefaultCompilerID());
    Manager::Get()->GetMacrosManager()->Reset();

    Compiler* compiler = CompilerFactory::GetDefaultCompiler();
    if (!compiler)
    {
        LogMessage(_("error: No default compiler configured."), cltError);
        return -1;
    }

    DebuggeeDescriptionUtil::StandaloneDebugCompileOptionsGuard guard(compiler);
    if (!guard.IsOk())
    {
        LogMessage(guard.ErrorMessage(), cltError);
        // Also surface on the general log — Debugger tab callers may not show Build log.
        Manager::Get()->GetLogManager()->LogError(guard.ErrorMessage());
        return -1;
    }

    DoClearErrors();
    DoPrepareQueue(false);
    PrintBanner(baBuildFile, nullptr, nullptr);

    // Guard must outlive DirectCommands construction: generator caches $options at Init.
    DirectCommands dc(this, compiler, nullptr, m_PageIndex);
    wxArrayString compile = dc.GetCompileSingleFileCommand(file);
    if (compile.IsEmpty())
    {
        LogMessage(_("error: No compile commands for this file (not a compilable source?)."), cltError);
        return -2;
    }
    AddToCommandQueue(compile);

    return DoRunQueue( Manager::Get()->GetConfigManager("compiler")->ReadInt("/idle_wake_up_timer", 100) );
}

int CompilerGCC::CompileFileDefault(cbProject* project, ProjectFile* pf, ProjectBuildTarget* bt)
{
    Compiler* compiler = CompilerFactory::GetCompiler(bt->GetCompilerID());
    if (!compiler)
    {
        const wxString &err = wxString::Format(_("error: Cannot build file for target '%s'. Compiler '%s' cannot be found!"),
                                               bt->GetTitle().wx_str(), bt->GetCompilerID().wx_str());
        LogMessage(pf->relativeToCommonTopLevelPath + ": " + err, cltError);
        LogWarningOrError(cltError, project, pf->relativeToCommonTopLevelPath, wxEmptyString, err);
        return -3;
    }

    DirectCommands dc(this, compiler, project, m_PageIndex);
    wxArrayString compile = dc.CompileFile(bt, pf);
    AddToCommandQueue(compile);

    return DoRunQueue( Manager::Get()->GetConfigManager("compiler")->ReadInt("/idle_wake_up_timer", 100) );
}

// events

void CompilerGCC::OnIdle(wxIdleEvent& event)
{
#ifdef __WXMSW__
    RefreshTrackedRun();
#endif
    if (IsProcessRunning())
    {
        for (const CompilerProcess &p : m_CompilerProcessList)
        {
            if (p.pProcess && (static_cast<PipedProcess*>(p.pProcess))->HasInput())
            {
                event.RequestMore();
                break;
            }
        }
    }
    else
        event.Skip();
}

void CompilerGCC::OnTimer(cb_unused wxTimerEvent& event)
{
    wxWakeUpIdle();
}

void CompilerGCC::OnRun(cb_unused wxCommandEvent& event)
{
    if (Run() == 0)
        DoRunQueue( Manager::Get()->GetConfigManager("compiler")->ReadInt("/idle_wake_up_timer", 100) );
}

void CompilerGCC::OnCompileAndRun(cb_unused wxCommandEvent& event)
{
    // PREPARE → COMMIT: do not arm run-after-build until identity/route are established.
    ActiveSourceRoute route = asrProject;
    wxString standalonePath;
    if (!PrepareBuildOrRunRouting(route, standalonePath))
        return; // cancel ≡ never pressed

    // Step 9 (Runner-owned Build-and-Run pending state) temporary configuration:
    // decide whether the continuation should be treated as Runner-owned before Build starts.
    m_RunAfterCompileRunnerOwned = false;
    m_RunAfterCompileRunnerId.clear();

    if (route == asrProject)
    {
        AskForActiveProject();
        // Query accepting Runners before applying the conventional zero-source refusal.
        bool runnerAcceptsActiveProject = false;
        cbRunnerId selectedRunnerId;
        if (m_pProject)
        {
            RunnerManager* runnerManager = Manager::Get()->GetRunnerManager();
            if (runnerManager)
            {
                const std::vector<cbRunnerId> acceptingIds = runnerManager->GetAcceptingRunnerIds(m_pProject);
                if (!acceptingIds.empty())
                {
                    runnerAcceptsActiveProject = true;
                    selectedRunnerId = acceptingIds.front(); // deterministic selection
                }
            }
        }

        if (!m_pProject || (!runnerAcceptsActiveProject && !DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(m_pProject)))
        {
            LogMessage(_("Cannot build and run: the active project has no source files."), cltError);
            cbMessageBox(_("The active project has no source files to build and run.\n"
                           "Add a source file to the project, or close the project and "
                           "build and run a single file."),
                         _("Build and run"), wxICON_WARNING);
            return;
        }

        if (runnerAcceptsActiveProject)
        {
            m_RunAfterCompileRunnerOwned = true;
            m_RunAfterCompileRunnerId = selectedRunnerId;
        }
    }

    ArmRunAfterCompile(route, standalonePath);

    int result;
    if (route == asrStandalone)
        result = CompileFile(standalonePath);
    else
        result = Build(static_cast<ProjectBuildTarget*>(nullptr));

    // DoRunQueue returns -2 when this job already holds the process slot, and -3
    // when the link step is waiting for that compile to finish. Both mean the
    // build started: the debugger keeps this queue, and OnJobEnd links then runs.
    // Clearing it here deleted the link and the Execute step (log ended at
    // "Build finished"). Drop the continuation only when nothing was accepted.
    if (result < 0 && !IsRunning())
    {
        ClearRunAfterCompileContinuation();
        if (result == -2 || result == -3)
            m_CommandQueue.Clear();
    }
}

void CompilerGCC::OnCompile(wxCommandEvent& event)
{
    int bak = m_RealTargetIndex;
    if (event.GetId() == idMenuCompileFromProjectManager)
    {
        // we 're called from a menu in ProjectManager
        // let's check the selected project...
        DoSwitchProjectTemporarily();
    }
    ProjectBuildTarget* target = nullptr;
    Build(target);
    m_RealTargetIndex = bak;
}

void CompilerGCC::OnCompileFile(wxCommandEvent& event)
{
    // TODO (Rick#1#): Clean the file so it will always recompile
    wxFileName file;
    if (event.GetId() == idMenuCompileFileFromProjectManager)
        PrepareCompileFilePM(file);
    else
        PrepareCompileFile(file);

    StartCompileFile(file);
}

void CompilerGCC::OnCleanFile(wxCommandEvent& event)
{
    if (event.GetId() == idMenuCleanFileFromProjectManager)
    {
        FileTreeData* ftd = DoSwitchProjectTemporarily();
        ProjectFile* pf = ftd->GetProjectFile();
        if (!pf)
            return;

        ProjectBuildTarget* bt = GetBuildTargetForFile(pf);
        if (!bt)
            return;

        Compiler* compiler = CompilerFactory::GetCompiler(bt->GetCompilerID());
        if (!compiler)
            return;

        if (!CheckProject()) // ensures m_pProject is not nullptr
          return;

        wxSetWorkingDirectory(m_pProject->GetBasePath());

        wxFileName fn(pf->GetObjName());
        wxString obj_name = (compiler->GetSwitches().UseFlatObjects) ? fn.GetFullName() : fn.GetFullPath();
        wxString obj_file = wxFileName(bt->GetObjectOutput() + wxFILE_SEP_PATH + obj_name).GetFullPath();
        Manager::Get()->GetMacrosManager()->ReplaceEnvVars(obj_file);

        if ( wxFileExists(obj_file) )
        {
            if ( wxRemoveFile(obj_file) )
                Manager::Get()->GetLogManager()->DebugLog(wxString::Format("File has been removed: %s", obj_file));
            else
                Manager::Get()->GetLogManager()->DebugLog(wxString::Format("Removing file failed for: %s", obj_file));
        }
        else
            Manager::Get()->GetLogManager()->DebugLog(wxString::Format("File to remove does not exist: %s", obj_file));
    }
}

void CompilerGCC::OnRebuild(wxCommandEvent& event)
{
    CheckProject();
    AnnoyingDialog dlg(_("Rebuild project"),
                        _("Rebuilding the project will cause the deletion of all "
                        "object files and building it from scratch.\nThis action "
                        "might take a while, especially if your project contains "
                        "more than a few files.\nAnother factor is your CPU "
                        "and the available system memory.\n\n"
                        "Are you sure you want to rebuild the entire project?"),
                    wxART_QUESTION);
    PlaceWindow(&dlg);
    if (m_pProject && dlg.ShowModal() == AnnoyingDialog::rtNO)
        return;

    int bak = m_RealTargetIndex;
    if (event.GetId() == idMenuRebuildFromProjectManager)
    {
        // we 're called from a menu in ProjectManager
        // let's check the selected project...
        DoSwitchProjectTemporarily();
    }
    ProjectBuildTarget* target = nullptr;
    Rebuild(target);
    m_RealTargetIndex = bak;
}

void CompilerGCC::OnCompileAll(cb_unused wxCommandEvent& event)
{
    BuildWorkspace();
}

void CompilerGCC::OnRebuildAll(cb_unused wxCommandEvent& event)
{
    AnnoyingDialog dlg(_("Rebuild workspace"),
                        _("Rebuilding ALL the open projects will cause the deletion of all "
                        "object files and building them from scratch.\nThis action "
                        "might take a while, especially if your projects contain "
                        "more than a few files.\nAnother factor is your CPU "
                        "and the available system memory.\n\n"
                        "Are you sure you want to rebuild ALL the projects?"),
                    wxART_QUESTION);
    PlaceWindow(&dlg);
    if (dlg.ShowModal() == AnnoyingDialog::rtNO)
        return;

    RebuildWorkspace();
}

void CompilerGCC::OnCleanAll(cb_unused wxCommandEvent& event)
{
    AnnoyingDialog dlg(_("Clean project"),
                        _("Cleaning ALL the open projects will cause the deletion "
                        "of all relevant object files.\nThis means that you will "
                        "have to build ALL your projects from scratch next time you "
                        "'ll want to build them.\nThat action "
                        "might take a while, especially if your projects contain "
                        "more than a few files.\nAnother factor is your CPU "
                        "and the available system memory.\n\n"
                        "Are you sure you want to proceed to cleaning?"),
                    wxART_QUESTION);
    PlaceWindow(&dlg);
    if (dlg.ShowModal() == AnnoyingDialog::rtNO)
        return;

    CleanWorkspace();
}

void CompilerGCC::OnClean(wxCommandEvent& event)
{
    CheckProject();
    AnnoyingDialog dlg(_("Clean project"),
                        _("Cleaning the target or project will cause the deletion "
                        "of all relevant object files.\nThis means that you will "
                        "have to build your project from scratch next time you "
                        "'ll want to build it.\nThat action "
                        "might take a while, especially if your project contains "
                        "more than a few files.\nAnother factor is your CPU "
                        "and the available system memory.\n\n"
                        "Are you sure you want to proceed to cleaning?"),
                    wxART_QUESTION);
    PlaceWindow(&dlg);
    if (m_pProject && dlg.ShowModal() == AnnoyingDialog::rtNO)
        return;

    int bak = m_RealTargetIndex;
    if (event.GetId() == idMenuCleanFromProjectManager)
    {
        // we 're called from a menu in ProjectManager
        // let's check the selected project...
        DoSwitchProjectTemporarily();
    }
    ProjectBuildTarget* target = nullptr;
    Clean(target);
    m_RealTargetIndex = bak;
}

void CompilerGCC::OnProjectCompilerOptions(cb_unused wxCommandEvent& event)
{
    ProjectManager* manager = Manager::Get()->GetProjectManager();
    wxTreeCtrl* tree = manager->GetUI().GetTree();
    wxTreeItemId sel = manager->GetUI().GetTreeSelection();
    FileTreeData* ftd = sel.IsOk() ? (FileTreeData*)tree->GetItemData(sel) : nullptr;
    if (ftd)
    {
        // 'configure' selected target, if other than 'All'
        ProjectBuildTarget* target = nullptr;
        cbProject* currentProject = ftd->GetProject();
        if (m_TargetIndex != -1 && !m_Targets.empty())
        {
            const wxString &targetName = m_Targets[m_TargetIndex];
            if (currentProject == m_pProject)
            {
                target = m_pProject->GetBuildTarget(targetName);
            }
            else
            {
                // If the users wants to change the options for the non-active project,
                // we try to find a target with the same name as the currently selected
                // target in the active project (if the target is not 'All').
                if (!targetName.empty())
                    target = currentProject->GetBuildTarget(targetName);
            }
        }
        Configure(currentProject, target, Manager::Get()->GetAppWindow());
    }
    else
    {
        if (cbProject* prj = Manager::Get()->GetProjectManager()->GetActiveProject())
            Configure(prj, nullptr, Manager::Get()->GetAppWindow());
    }
}

void CompilerGCC::OnTargetCompilerOptions(cb_unused wxCommandEvent& event)
{
    int bak = m_RealTargetIndex;
    // we 're called from a menu in ProjectManager
    int idx = DoGUIAskForTarget();
    if (idx == -1)
        return;
    else
        m_RealTargetIndex = idx; // TODO: check

    // let's check the selected project...
    DoSwitchProjectTemporarily();

    ProjectBuildTarget* target = nullptr;
    m_RealTargetIndex = bak;
    Configure(m_pProject, target, Manager::Get()->GetAppWindow());
}

void CompilerGCC::OnKillProcess(cb_unused wxCommandEvent& event)
{
    KillProcess();
}

void CompilerGCC::OnSilent(cb_unused wxCommandEvent& event)
{
    if (m_pTbar)
    {
        bool silence_compiler_log = m_pTbar->GetToolState(XRCID("idCompilerMenuSilent"));
        Manager::Get()->GetConfigManager("compiler")->Write("/silence_compiler_log", silence_compiler_log);
    }
}

void CompilerGCC::OnSelectTarget(wxCommandEvent& event)
{
    int selection = -1;
    bool updateTools = false;

    if (event.GetId() == idToolTarget)
    {   // through the toolbar
        selection = event.GetSelection();
    }
    else if (event.GetId() == idMenuSelectTargetDialog)
    {
        // The select target menu is clicked, so we want to show a dialog with all targets
        IncrementalSelectArrayIterator iterator(m_Targets);
        IncrementalSelectDialog dlg(Manager::Get()->GetAppWindow(), &iterator, _("Select target..."),
                                    _("Choose target:"));
        PlaceWindow(&dlg);
        if (dlg.ShowModal() == wxID_OK)
        {
            selection = dlg.GetSelection();
            updateTools = true;
        }
    }
    else
    {   // through Build->SelectTarget
        selection = event.GetId() - idMenuSelectTargetOther[0];
        updateTools = true;
    }

    if (selection >= 0)
    {
        Manager::Get()->GetProjectManager()->GetWorkspace()->SetPreferredTarget( GetTargetString(selection) );
        DoUpdateTargetMenu(selection);
        if (updateTools && m_pToolTarget)
            m_pToolTarget->SetSelection(selection);
    }
}

void CompilerGCC::OnNextError(cb_unused wxCommandEvent& event)
{
    DoGotoNextError();
}

void CompilerGCC::OnPreviousError(cb_unused wxCommandEvent& event)
{
    DoGotoPreviousError();
}

void CompilerGCC::OnClearErrors(cb_unused wxCommandEvent& event)
{
    DoClearErrors();
}

void CompilerGCC::OnUpdateUI(wxUpdateUIEvent& event)
{
#ifdef __WXMSW__
    RefreshTrackedRun();
#endif
    const int id = event.GetId();
    if  (id == idMenuKillProcess)
    {
        event.Enable(IsRunning());
        return;
    }

    if (IsRunning())
    {
        event.Enable(false);
        return;
    }

    ProjectManager* projectManager = Manager::Get()->GetProjectManager();
    cbPlugin* runningPlugin = projectManager->GetIsRunning();
    if (runningPlugin && runningPlugin != this)
    {
        // Drop a stale debugger reservation (claimed the slot but not debugging /
        // not waiting on a rebuild). Otherwise Build and Run stays disabled.
        cbDebuggerPlugin* dbg = Manager::Get()->GetDebuggerManager()->GetActiveDebugger();
        if (dbg && runningPlugin == static_cast<cbPlugin*>(dbg)
            && !dbg->IsRunning() && !dbg->WaitingCompilerToFinish())
        {
            projectManager->SetIsRunning(nullptr);
            runningPlugin = nullptr;
        }
        else
        {
            event.Enable(false);
            return;
        }
    }

    cbProject* prj = projectManager->GetActiveProject();
    cbEditor*  ed  = Manager::Get()->GetEditorManager()->GetBuiltinActiveEditor();
    bool runnerAcceptsActiveProject = false;
    if (prj)
    {
        RunnerManager* runnerManager = Manager::Get()->GetRunnerManager();
        if (runnerManager)
        {
            const std::vector<cbRunnerId> acceptingIds = runnerManager->GetAcceptingRunnerIds(prj);
            runnerAcceptsActiveProject = !acceptingIds.empty();
        }
    }

    if (id == idMenuRun)
        event.Enable(ExecutableExists(prj) || runnerAcceptsActiveProject);
    else if (id == idMenuCompile)
        event.Enable(prj || ed);
    else if (id == idMenuCompileAndRun)
    {
        // Build and Run: project needs sources, or an editor for standalone routing.
        event.Enable((prj && DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(prj)) || ed || runnerAcceptsActiveProject);
    }
    else if (   id == idMenuBuildWorkspace     || id == idMenuRebuild                || id == idMenuRebuildWorkspace
             || id == idMenuClean              || id == idMenuCleanWorkspace         || id == idMenuSelectTarget
             || id == idMenuSelectTargetDialog || id == idMenuProjectCompilerOptions || idToolTarget )
    {
        event.Enable(prj);
    }
    else if (id == idMenuCompileFile)
        event.Enable(ed);
    else if  (id == idMenuNextError)
        event.Enable((prj || ed) && m_Errors.HasNextError());
    else if  (id == idMenuPreviousError)
        event.Enable((prj || ed) && m_Errors.HasPreviousError());
    else if  (id == idMenuClearErrors)
        event.Enable(true);
}

void CompilerGCC::OnProjectActivated(CodeBlocksEvent& event)
{
    //NOTE: this function is also called on PROJECT_TARGETS_MODIFIED events
    //      to keep the combobox in sync

    cbProject* active = Manager::Get()->GetProjectManager()->GetActiveProject();
//    DBGLOG("Active: %s, Event: %s",
//            active ? active->GetTitle().c_str() : "<none>",
//            event.GetProject()->GetTitle().c_str());
    if (event.GetProject() == active)
        UpdateProjectTargets(event.GetProject());
}

void CompilerGCC::OnProjectLoaded(cb_unused CodeBlocksEvent& event)
{
}

void CompilerGCC::OnProjectUnloaded(CodeBlocksEvent& event)
{
    // just make sure we don't keep an invalid pointer around
    if (m_pProject == event.GetProject())
        m_pProject = nullptr;
}

void CompilerGCC::OnWorkspaceClosed(cb_unused CodeBlocksEvent& event)
{
    ClearLog(false);
    DoClearErrors();
}

void CompilerGCC::OnCompileFileRequest(CodeBlocksEvent& event)
{
    cbProject*  prj = event.GetProject();
    EditorBase* eb  = event.GetEditor();
    if (!prj || !eb)
    {
//        Manager::Get()->GetLogManager()->DebugLog("Compile file request skipped due to missing project or editor.");
        return;
    }

    const wxString& ed_filename = eb->GetFilename();
    wxFileName wx_filename;
    wx_filename.Assign(ed_filename);
    wx_filename.MakeRelativeTo( prj->GetBasePath() );

    wxString filepath = wx_filename.GetFullPath();
    if (filepath.IsEmpty())
    {
//        Manager::Get()->GetLogManager()->DebugLog("Compile file request skipped due to unresolvable file.");
        return;
    }

    ProjectFile* pf = prj->GetFileByFilename(UnixFilename(filepath), true, false);
    if (!pf || !pf->buildTargets.GetCount())
    {
//            Manager::Get()->GetLogManager()->DebugLog(wxString::Format("Skipping incoming compile file request for '%s' (no project file or build targets).", filepath));
        return;
    }

    ProjectBuildTarget* bt = nullptr;
    if (pf->buildTargets.GetCount() == 1)
        bt = prj->GetBuildTarget(pf->buildTargets[0]);
    else // belongs to two or more build targets, but maybe a valid virtual target is selected
        bt = prj->GetBuildTarget(m_RealTargetIndex); // pick the selected target
    if (!bt)
    {
//        Manager::Get()->GetLogManager()->DebugLog(wxString::Format("Skipping incoming compile file request for '%s' (no build target).", filepath));
        return;
    }

    Manager::Get()->GetLogManager()->DebugLog(wxString::Format("Executing incoming compile file request for '%s'.", filepath));
    CompileFileDefault(prj, pf, bt);
}

void CompilerGCC::OnGCCOutput(CodeBlocksEvent& event)
{
    wxString msg = event.GetString();
    if (!msg.IsEmpty() &&
        !msg.Matches("# ??*"))  // gcc 3.4 started displaying a line like this filter
                                    // when calculating dependencies. Until I check out
                                    // why this happens (and if there is a switch to
                                    // turn it off), I put this condition here to avoid
                                    // displaying it...
    {
        AddOutputLine(msg);
    }
}

void CompilerGCC::OnGCCError(CodeBlocksEvent& event)
{
    wxString msg = event.GetString();
    if (!msg.IsEmpty())
        AddOutputLine(msg);
}

void CompilerGCC::OnGCCTerminated(CodeBlocksEvent& event)
{
    const int index = event.GetX();
    OnJobEnd(index, event.GetInt());
}

void CompilerGCC::AddOutputLine(const wxString& output, bool forceErrorColour)
{
    if ( Manager::Get()->GetConfigManager("compiler")->ReadBool("/silence_compiler_log", false) )
    {
        if (!m_NotifiedSilenceCompilerLog)
        {
            m_NotifiedSilenceCompilerLog = true;
            LogWarningOrError(cltNormal, nullptr, wxEmptyString, wxEmptyString, _("All compiler messages are silenced due to the currently active compiler options."));
        }
        return;
    }

    wxArrayString ign_out = Manager::Get()->GetConfigManager("compiler")->ReadArrayString("/ignore_output");
    if (!ign_out.IsEmpty())
    {
        for (size_t i = 0; i<ign_out.GetCount(); ++i)
        {
            if (output.Find(ign_out.Item(i)) != wxNOT_FOUND)
                return;
        }
    }

    Compiler* compiler = CompilerFactory::GetCompiler(m_CompilerId);
    if (!compiler)
        return;

    CompilerLineType clt = compiler->CheckForWarningsAndErrors(output);

    // if max_errors reached, display a one-time message and do not log any more
    size_t maxErrors = Manager::Get()->GetConfigManager("compiler")->ReadInt("/max_reported_errors", 50);
    if (maxErrors > 0 && m_Errors.GetCount(cltError) == maxErrors)
    {
        // no matter what, everything goes into the build log
        LogMessage(output, clt, ltFile, forceErrorColour);

        if (!m_NotifiedMaxErrors)
        {
            m_NotifiedMaxErrors = true;

            // if we reached the max errors count, notify about it
            LogWarningOrError(cltNormal, nullptr, wxEmptyString, wxEmptyString, _("More errors follow but not being shown."));
            LogWarningOrError(cltNormal, nullptr, wxEmptyString, wxEmptyString, _("Edit the max errors limit in compiler options..."));
        }
        return;
    }

    // log to build messages if info/warning/error (aka != normal)
    if (clt != cltNormal)
    {
        // actually log message
        wxString last_error_filename = compiler->GetLastErrorFilename();
        if ( UseMake() )
        {
            wxFileName last_error_file(last_error_filename);
            if (!last_error_file.IsAbsolute())
            {
                cbProject* project = m_pProject;
                if (m_pLastBuildingTarget)
                    project = m_pLastBuildingTarget->GetParentProject();
                else
                {
                    AskForActiveProject();
                    project = m_pProject;
                }
                last_error_file = project->GetExecutionDir() + wxFileName::GetPathSeparator() + last_error_file.GetFullPath();
                last_error_file.MakeRelativeTo(project->GetBasePath());
                last_error_filename = last_error_file.GetFullPath();
            }
        }
        wxString msg = compiler->GetLastError();
        if (!compiler->WithMultiLineMsg() || (compiler->WithMultiLineMsg() && !msg.IsEmpty()))
            LogWarningOrError(clt, m_pBuildingProject, last_error_filename, compiler->GetLastErrorLine(), msg);
    }

    // add to log
    LogMessage(output, clt, ltAll, forceErrorColour);
}

void CompilerGCC::LogWarningOrError(CompilerLineType lt, cbProject* prj, const wxString& filename, const wxString& line, const wxString& msg)
{
    // add build message
    wxArrayString errors;
    errors.Add(filename);
    errors.Add(line);

    wxString msgFix = msg; msgFix.Replace("\t", "    ");
    errors.Add(msgFix);

    Logger::level lv = (lt == cltError)   ? Logger::error
                     : (lt == cltWarning) ? Logger::warning : Logger::info;

    // when there are many lines (thousands) of output, auto fitting column width
    // is very expensive, so rate limit it to a maximum of 1 fit per 3 seconds
    static wxDateTime lastAutofitTime = wxDateTime((time_t)0);
    if ( lastAutofitTime < (wxDateTime::Now() - wxTimeSpan::Seconds(3)) )
    {
        lastAutofitTime = wxDateTime::Now();
        m_pListLog->Append(errors, lv, 2); // auto fit the 'Message' column
    }
    else
        m_pListLog->Append(errors, lv);

    // add to error keeping struct
    m_Errors.AddError(lt, prj, filename, line.IsEmpty() ? 0 : atoi(wxSafeConvertWX2MB(line.wc_str())), msg);
}

void CompilerGCC::LogMessage(const wxString& message, CompilerLineType lt, LogTarget log, bool forceErrorColour, bool isTitle, bool updateProgress)
{
    // Strip the
    wxString msgInput, msg;
    if (message.StartsWith(COMPILER_SIMPLE_LOG, &msg))
        msgInput = msg;
    else
        msgInput = message;

    if (msgInput.StartsWith(COMPILER_NOTE_ID_LOG, &msg))
        LogWarningOrError(lt, nullptr, wxEmptyString, wxEmptyString, msg);
    else if(msgInput.StartsWith(COMPILER_ONLY_NOTE_ID_LOG, &msg))
    {
        LogWarningOrError(lt, nullptr, wxEmptyString, wxEmptyString, msg);
        updateProgress = false;
    }
    else if (msgInput.StartsWith(COMPILER_WARNING_ID_LOG, &msg))
    {
        if (lt != cltError)
            lt = cltWarning;
        LogWarningOrError(lt, nullptr, wxEmptyString, wxEmptyString, msg);
    }
    else if (msgInput.StartsWith(COMPILER_ERROR_ID_LOG, &msg))
    {
        if (lt != cltError)
            lt = cltWarning;
        LogWarningOrError(cltError, nullptr, wxEmptyString, wxEmptyString, msg);
    }
    else
        msg = msgInput;

    // log file
    if (log & ltFile)
    {
        if (forceErrorColour)
            m_BuildLogContents << "<font color=\"#a00000\">";
        else if (lt == cltError)
            m_BuildLogContents << "<font color=\"#ff0000\">";
        else if (lt == cltWarning)
            m_BuildLogContents << "<font color=\"#0000ff\">";

        if (isTitle)
            m_BuildLogContents << "<b>";

        // Replace the script quotation marks family by "
        // Using UTF codes to avoid "error: converting to execution character set: Illegal byte sequence"
        // -> for UTF codes see here: http://www.utf8-chartable.de/unicode-utf8-table.pl
        wxString sQuoted(msg);
        wxString sGA = wxString::FromUTF8("\x60");     // GRAVE ACCENT
        wxString sAA = wxString::FromUTF8("\xC2\xB4"); // ACUTE ACCENT
        sQuoted.Replace(sGA,     "\"",    true);
        sQuoted.Replace(sAA,     "\"",    true);
        // avoid conflicts with html-tags
        sQuoted.Replace("&", "&amp;", true);
        sQuoted.Replace("<", "&lt;",  true);
        sQuoted.Replace(">", "&gt;",  true);
        m_BuildLogContents << sQuoted;

        if (isTitle)
            m_BuildLogContents << "</b>";

        if (lt == cltWarning || lt == cltError || forceErrorColour)
            m_BuildLogContents << "</font>";

        m_BuildLogContents << "<br />\n";
    }

    // log window
    if (log & ltMessages)
    {
        Logger::level lv = isTitle ? Logger::caption : Logger::info;
        if (forceErrorColour)
            lv = Logger::critical;
        else if (lt == cltError)
            lv = Logger::error;
        else if (lt == cltWarning)
            lv = Logger::warning;

        wxString progressMsg;
        if (updateProgress && m_CurrentProgress < m_MaxProgress)
        {
            ++m_CurrentProgress;
            if (m_LogBuildProgressPercentage)
            {
                float p = (float)(m_CurrentProgress * 100.0f) / (float)m_MaxProgress;
                progressMsg.Printf("[%5.1f%%] ", p);
            }
            if (m_pLog->progress)
            {
                m_pLog->progress->SetRange(m_MaxProgress);
                m_pLog->progress->SetValue(m_CurrentProgress);
            }
        }

        Manager::Get()->GetLogManager()->Log(progressMsg + msg, m_PageIndex, lv);
        Manager::Get()->GetLogManager()->LogToStdOut(progressMsg + msg);
    }
}

void CompilerGCC::InitBuildLog(bool workspaceBuild)
{
    wxString title;
    wxString basepath;
    wxString basename;
    if (!workspaceBuild && m_pProject)
    {
        title = m_pProject->GetTitle();
        basepath = m_pProject->GetBasePath();
        basename = wxFileName(m_pProject->GetFilename()).GetName();
    }
    else if (workspaceBuild)
    {
        cbWorkspace* wksp = Manager::Get()->GetProjectManager()->GetWorkspace();
        title = wksp->GetTitle();
        basepath = wxFileName(wksp->GetFilename()).GetPath(wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR);
        basename = wxFileName(wksp->GetFilename()).GetName();
    }

    if (basename.IsEmpty())
        basename = "unnamed";

    // init HTML build log
    m_BuildStartTime = wxDateTime::Now();
    m_BuildLogTitle = title + _(" build log");
    m_BuildLogFilename = basepath;
    m_BuildLogFilename << basename << "_build_log.html";
    m_BuildLogContents.Clear();
    m_MaxProgress = 0;
    m_CurrentProgress = 0;
}

void CompilerGCC::SaveBuildLog()
{
    // if not enabled in the configuration, leave
    if (!Manager::Get()->GetConfigManager("compiler")->ReadBool("/save_html_build_log", false))
        return;

    if (m_BuildLogFilename.IsEmpty())
        return;

    // NOTE: if we want to add a CSS later on, we 'd have to edit:
    //       - this function and
    //       - LogMessage()

    wxFile f(m_BuildLogFilename, wxFile::write);
    if (!f.IsOpened())
        return;

    // first output the standard header blurb
    f.Write("<html>\n");
    f.Write("<head>\n");
    f.Write("<title>" + m_BuildLogTitle + "</title>\n");
    f.Write("<meta http-equiv=\"Content-Type\" content=\"text/html; charset=utf-8\" />");

    f.Write("</head>\n");
    f.Write("<body>\n");

    // use fixed-width font
    f.Write("<tt>\n");

    // write the start-end time of the build
    f.Write(_("Build started on: "));
    f.Write("<u>");
    f.Write(m_BuildStartTime.Format("%d-%m-%Y at %H:%M.%S"));
    f.Write("</u><br />\n");
    f.Write(_("Build ended on: "));
    f.Write("<u>");
    f.Write(wxDateTime::Now().Format("%d-%m-%Y at %H:%M.%S"));
    f.Write("</u><p />\n");

    // output the main body
    f.Write(m_BuildLogContents);

    // done with fixed-width font
    f.Write("</tt>\n");

    // finally output the footer
    f.Write("</body>\n");
    f.Write("</html>\n");

    Manager::Get()->GetLogManager()->Log(_("Build log saved as: "), m_PageIndex);
    wxString tempBuildLogFilename = m_BuildLogFilename;
    tempBuildLogFilename.Replace("\\", "/");
    wxURI tmpFilename = tempBuildLogFilename;

    Manager::Get()->GetLogManager()->Log(wxString::Format("file://%s", tmpFilename.BuildURI()), m_PageIndex, Logger::warning);
}

void CompilerGCC::OnJobEnd(size_t procIndex, int exitCode)
{
//    Manager::Get()->GetMessageManager()->Log(m_PageIndex, "JobDone: index=%u, exitCode=%d", procIndex, exitCode));
    m_timerIdleWakeUp.Stop();

    int idle_wake_up_timer = Manager::Get()->GetConfigManager("compiler")->ReadInt("/idle_wake_up_timer", 100);

    CompilerProcess &process = m_CompilerProcessList.at(procIndex);
    // OnTerminate clears *pvThis before posting; a live pointer means a newer run
    // took this slot while an older piped-process-terminated event was still queued.
    if (process.pProcess != nullptr)
        return;

    const bool wasRun = process.isRun;
    const long endedPid = process.PID;
    const wxString producedExecutable = process.producedExecutable;
    process.PID = 0;
    process.pProcess = nullptr;
    process.isRun = false;
#ifdef __WXMSW__
    if (wasRun)
    {
        RefreshTrackedRun();
        if (m_TrackedRun.active)
        {
            LogRunNote(wxString::Format("runner pid %ld exited; target pid %ld still alive (%s)",
                                        endedPid, m_TrackedRun.targetPid, m_TrackedRun.targetPath));
            if (m_BuildJob != bjIdle && !IsProcessRunning())
                m_BuildJob = bjIdle;
            m_timerIdleWakeUp.Start(idle_wake_up_timer);
            return;
        }
    }
#endif
    wxString oFile = UnixFilename(process.OutputFile);

    if (m_LastExitCode == 0 || exitCode != 0) // prevent exit errors from being overwritten during multi-threaded build
        m_LastExitCode = exitCode;
    bool success(exitCode == 0);
    Compiler* compiler = CompilerFactory::GetCompiler(m_CompilerId);
    if (compiler)
        success = (exitCode >= 0) && (exitCode <= compiler->GetSwitches().statusSuccess);

    Manager::Get()->GetMacrosManager()->ReplaceMacros(oFile); // might contain macros!
    if (success && !oFile.IsEmpty())
    {
        wxLogNull silence; // In case opening the file fails
        wxFFile f(oFile.wx_str(), "r");
        if (f.IsOpened())
        {
            size_t size = f.Length();
            f.Close();

            float displaySize;
            wxString units;
            if (size < 1024)
            {
                displaySize = (float)size;
                units = _("bytes");
            }
            else if (size < 1048576)
            {
                displaySize = (float)size / 1024.0f;
                units = _("KB");
            }
            else
            {
                displaySize = (float)size / 1048576.0f;
                units = _("MB");
            }
            wxString msg;
            msg.Printf(_("Output file is %s with size %.2f %s"), oFile.wx_str(), displaySize, units.wx_str());
            LogMessage(msg, cltNormal);
        }
    }
    if (success)
        m_LastExitCode = 0;
    if (m_CommandQueue.GetCount() != 0 && success)
        DoRunQueue(idle_wake_up_timer); // continue running commands while last exit code was 0.
    else
    {
        if (success)
        {
            if (IsProcessRunning())
            {
                DoRunQueue(idle_wake_up_timer);
                return;
            }

            while (1)
            {
                BuildStateManagement();
                if (m_CommandQueue.GetCount())
                {
                    DoRunQueue(idle_wake_up_timer);
                    return;
                }
                if (m_BuildState == bsNone && m_NextBuildState == bsNone)
                    break;
            }
        }
        m_CommandQueue.Clear();
        ResetBuildState();
        // clear any remaining jobs (e.g. in case of build errors)
        while (!m_BuildJobTargetsList.empty())
            m_BuildJobTargetsList.pop();

        wxString msg = wxString::Format(_("Process terminated with status %d (%s)"), exitCode, GetMinSecStr().wx_str());
        if (m_LastExitCode == exitCode) // do not log extra if there is failure during multi-threaded build
            LogMessage(msg, success ? cltWarning : cltError, ltAll, !success);
        if (!m_CommandQueue.LastCommandWasRun())
        {
            if ( !IsProcessRunning() )
            {
                msg = wxString::Format("%s (%s)", GetErrWarnStr(), GetMinSecStr());
                success = (m_LastExitCode >= 0) && (m_LastExitCode <= compiler->GetSwitches().statusSuccess);
                LogMessage(msg, success ? cltWarning : cltError, ltAll, !success);
                LogWarningOrError(cltNormal, nullptr, wxEmptyString, wxEmptyString,
                                  wxString::Format(_("=== Build %s: %s ==="),
                                                   wxString(m_LastExitCode == 0 ? _("finished") : _("failed")).wx_str(), msg.wx_str()));
                if (!Manager::IsBatchBuild())
                    m_pListLog->AutoFitColumns(2);

                SaveBuildLog();
            }
            if (!Manager::IsBatchBuild() && m_pLog->progress)
                m_pLog->progress->SetValue(0);
#ifdef __WXMSW__
            if (m_RecoveryRetryInProgress && (success || producedExecutable.empty()))
            {
                LogRunNote(success ? "recovery retry succeeded"
                                   : "recovery retry finished without a locked executable");
                m_RecoveryRetryInProgress = false;
            }
            else if (!success && !producedExecutable.empty() && !IsProcessRunning())
            {
                if (m_RecoveryRetryInProgress)
                {
                    LogRunNote("recovery retry did not replace " + producedExecutable);
                    LogMessage(_("Rebuild after stopping the program did not succeed."), cltError);
                    m_RecoveryRetryInProgress = false;
                }
                else if (!m_RecoveryOfferDone)
                    OfferLockedExecutableRecovery(producedExecutable);
            }
#endif
        }
        else
        {
            // last command was "Run"
            ProgramConsole::EndRunSession();
            // force exit code to zero (0) or else debugger will think build failed if last run returned non-zero...
// TODO (mandrav##): Maybe create and use GetLastRunExitCode()? Is it needed?
            m_LastExitCode = 0; // *might* not be needed any more, see NotifyJobDone()
        }
        Manager::Get()->GetLogManager()->Log(" ", m_PageIndex); // blank line

        NotifyJobDone();

        if (!Manager::IsBatchBuild() && m_Errors.GetCount(cltError))
        {
            if (Manager::Get()->GetConfigManager("message_manager")->ReadBool("/auto_show_build_errors", true))
            {
                CodeBlocksLogEvent evtShow(cbEVT_SHOW_LOG_MANAGER);
                Manager::Get()->ProcessEvent(evtShow);
            }
            CodeBlocksLogEvent evtSwitch(cbEVT_SWITCH_TO_LOG_WINDOW, m_pListLog);
            Manager::Get()->ProcessEvent(evtSwitch);

            if (Manager::Get()->GetConfigManager("message_manager")->ReadBool("/auto_focus_build_errors", true))
                m_pListLog->FocusError(m_Errors.GetFirstError());
        }
        else
        {
            if (m_RunAfterCompile)
            {
                // Consume continuation exactly once. Launch only on clean build;
                // failed compile → cancel continuation, do not launch.
                const ActiveSourceRoute route = m_RunAfterCompileRoute;
                const wxString path = m_RunAfterCompilePath;
                const bool runnerOwned = m_RunAfterCompileRunnerOwned;
                const cbRunnerId runnerId = m_RunAfterCompileRunnerId;
                ClearRunAfterCompileContinuation();
                if (m_LastExitCode == 0)
                {
                    if (runnerOwned)
                    {
                        // Step 10: execute the selected Runner exactly once (no conventional host fallback).
                        CheckProject();
                        if (!m_pProject)
                        {
                            LogMessage(_("Runner execution aborted: active project is unavailable."), cltError);
                        }
                        else
                        {
                            RunnerManager* runnerManager = Manager::Get()->GetRunnerManager();
                            cbRunner* selectedRunner = runnerManager ? runnerManager->ResolveRunner(runnerId) : nullptr;

                            if (!selectedRunner)
                            {
                                LogMessage(_("Runner identity could not be resolved; execution not queued."), cltError);
                            }
                            else
                            {
                                ProjectBuildTarget* target = m_pProject->GetBuildTarget(m_pProject->GetActiveBuildTarget());
                                if (!target)
                                {
                                    LogMessage(_("Runner execution aborted: no active build target."), cltError);
                                }
                                else
                                {
                                    // Adapter: synchronous Prepare(...) output goes into the existing Build log.
                                    struct CompilerGCCRunnerLogAdapter final : public cbRunnerLog
                                    {
                                        CompilerGCC* m_gcc = nullptr;
                                        explicit CompilerGCCRunnerLogAdapter(CompilerGCC* gcc) : m_gcc(gcc) {}
                                        void Log(const wxString& message) override
                                        {
                                            if (!m_gcc)
                                                return;
                                            m_gcc->LogMessage(message, cltNormal, ltAll);
                                        }
                                    };

                                    CompilerGCCRunnerLogAdapter logAdapter(this);
                                    const cbRunnerRunResult prep = selectedRunner->Prepare(m_pProject, target, &logAdapter);

                                    bool runCalled = false;
                                    switch (prep)
                                    {
                                        case cbRunnerRunResult::Handled:
                                            runCalled = true;
                                            break;
                                        case cbRunnerRunResult::Busy:
                                            LogMessage(_("Runner busy; execution not queued."), cltError);
                                            break;
                                        case cbRunnerRunResult::Unavailable:
                                            LogMessage(_("Runner unavailable; execution not queued."), cltError);
                                            break;
                                        case cbRunnerRunResult::Failed:
                                            LogMessage(_("Runner failed; execution not queued."), cltError);
                                            break;
                                    }

                                    if (runCalled)
                                    {
                                        const cbRunnerRunResult rr = selectedRunner->Run();
                                        switch (rr)
                                        {
                                            case cbRunnerRunResult::Handled:
                                                break;
                                            case cbRunnerRunResult::Busy:
                                                LogMessage(_("Runner busy; execution not queued."), cltError);
                                                break;
                                            case cbRunnerRunResult::Unavailable:
                                                LogMessage(_("Runner unavailable; execution not queued."), cltError);
                                                break;
                                            case cbRunnerRunResult::Failed:
                                                LogMessage(_("Runner failed; execution not queued."), cltError);
                                                break;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else if (RunPrepared(route, path) == 0)
                        DoRunQueue(idle_wake_up_timer);
                }
            }
            else if (!Manager::IsBatchBuild())
            {
                // switch to the "Build messages" window only if the active log window is "Build log"
                CodeBlocksLogEvent evtGetActive(cbEVT_GET_ACTIVE_LOG_WINDOW);
                Manager::Get()->ProcessEvent(evtGetActive);
                if (evtGetActive.logger == m_pLog)
                {
                    // don't close the message manager (if auto-hiding), if warnings are required to keep it open
                    if (m_Errors.GetCount(cltWarning) &&
                        Manager::Get()->GetConfigManager("message_manager")->ReadBool("/auto_show_build_warnings", true))
                    {
                        CodeBlocksLogEvent evtShow(cbEVT_SHOW_LOG_MANAGER);
                        Manager::Get()->ProcessEvent(evtShow);

                        CodeBlocksLogEvent evtSwitch(cbEVT_SWITCH_TO_LOG_WINDOW, m_pListLog);
                        Manager::Get()->ProcessEvent(evtSwitch);
                    }
                    else // if message manager is auto-hiding, unlock it (i.e. close it)
                    {
                        CodeBlocksLogEvent evtShow(cbEVT_HIDE_LOG_MANAGER);
                        Manager::Get()->ProcessEvent(evtShow);
                    }
                }
            }
        }

        ClearRunAfterCompileContinuation();

        // A running console program should keep the foreground. Focusing the
        // editor here hides that window behind the IDE.
        if (!IsProcessRunning())
        {
            cbEditor* ed = Manager::Get()->GetEditorManager()->GetBuiltinEditor(Manager::Get()->GetEditorManager()->GetActiveEditor());
            if (ed && ed->GetControl())
                ed->GetControl()->SetFocus();
        }
    }
}

void CompilerGCC::NotifyJobDone(bool showNothingToBeDone)
{
    if (!m_LastBuildStep)
        return;

    m_BuildJob = bjIdle;
    if (showNothingToBeDone && m_Errors.GetCount(cltError) == 0)
    {
        LogMessage(m_Clean ? _("Done.\n") : _("Nothing to be done (all items are up-to-date).\n"));
        // if message manager is auto-hiding, unlock it (i.e. close it)
        CodeBlocksLogEvent evtShow(cbEVT_HIDE_LOG_MANAGER);
        Manager::Get()->ProcessEvent(evtShow);
    }

    if (!IsProcessRunning())
    {
        ProjectManager* manager = Manager::Get()->GetProjectManager();

        // Check if this was a run operation and the application has been closed.
        // If this is the case we don't need to send cbEVT_COMPILER_FINISHED event.
        if (manager->GetIsRunning() == this)
            manager->SetIsRunning(nullptr);
        // The above is not true for the idMenuRun which sends the compiler started event.
        // If we sent the started event, make sure we send the finish event, else plugins hang.
        if (m_StartedEventSent)
        {
            CodeBlocksEvent evt(cbEVT_COMPILER_FINISHED, 0, m_pProject, nullptr, this);
            evt.SetInt(m_LastExitCode);
            Manager::Get()->ProcessEvent(evt);
            m_StartedEventSent = false;
        }
        m_LastExitCode = 0;
    }
}

wxString CompilerGCC::GetErrWarnStr()
{
#ifdef NO_TRANSLATION
    return wxString::Format("%u error%s, %u warning%s",
                            m_Errors.GetCount(cltError),   wxString(m_Errors.GetCount(cltError)   == 1 ? "" : "s").wx_str(),
                            m_Errors.GetCount(cltWarning), wxString(m_Errors.GetCount(cltWarning) == 1 ? "" : "s").wx_str());
#else
    return wxString::Format(_("%u error(s), %u warning(s)"),
                            m_Errors.GetCount(cltError), m_Errors.GetCount(cltWarning));
#endif // NO_TRANSLATION
}

wxString CompilerGCC::GetMinSecStr()
{
    long int elapsed = (wxGetLocalTimeMillis() - m_StartTime).ToLong() / 1000;
    int mins =  elapsed / 60;
    int secs = (elapsed % 60);
#ifdef NO_TRANSLATION
    return wxString::Format("%d minute%s, %d second%s",
                            mins, wxString(mins == 1 ? "" : "s").wx_str(),
                            secs, wxString(secs == 1 ? "" : "s").wx_str());
#else
    return wxString::Format(_("%d minute(s), %d second(s)"), mins, secs);
#endif // NO_TRANSLATION
}
