/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 */

#ifndef DEBUGGERGDB_H
#define DEBUGGERGDB_H

#include <map>

#include "settings.h" // much of the SDK is here
#include "sdk_events.h"
#include "cbplugin.h"
#include "loggers.h"
#include "pipedprocess.h"
#include <wx/regex.h>

#include "remotedebugging.h"
#include "debuggerstate.h"
#include "debugger_defs.h"
#include "debuggeedescription.h"
#include "gdbmacossigningdiagnose.h"

class cbProject;
class TiXmlElement;
class DebuggerDriver;
class DebuggerCmd;
class Compiler;
struct TestIfBelogToProject;
class DebuggerConfiguration;

class DebuggerGDB : public cbDebuggerPlugin
{
        DebuggerState m_State;
    public:
        DebuggerGDB();
        ~DebuggerGDB() override;

        cbConfigurationPanel* GetProjectConfigurationPanel(wxWindow* parent,
                                                           cbProject* project) override;
        void OnAttachReal() override; // fires when the plugin is attached to the application
        void OnReleaseReal(bool appShutDown) override; // fires when the plugin is released from the application

        bool SupportsFeature(cbDebuggerFeature::Flags flag) override;

        cbDebuggerConfiguration* LoadConfig(const ConfigManagerWrapper &config) override;

        DebuggerConfiguration& GetActiveConfigEx();

        void RunCommand(int cmd);

        cb::shared_ptr<cbBreakpoint> AddBreakpoint(const wxString& filename, int line) override;
        cb::shared_ptr<cbBreakpoint> AddDataBreakpoint(const wxString& dataExpression) override;
        int GetBreakpointsCount() const override;
        cb::shared_ptr<cbBreakpoint> GetBreakpoint(int index) override;
        cb::shared_ptr<const cbBreakpoint> GetBreakpoint(int index) const override;
        void UpdateBreakpoint(cb::shared_ptr<cbBreakpoint> breakpoint) override;
        void DeleteBreakpoint(cb::shared_ptr<cbBreakpoint> breakpoint) override;
        void DeleteAllBreakpoints() override;
        void ShiftBreakpoint(int index, int lines_to_shift) override;
        void EnableBreakpoint(cb::shared_ptr<cbBreakpoint> breakpoint, bool enable) override;

        // stack frame calls;
        int GetStackFrameCount() const override;
        cb::shared_ptr<const cbStackFrame> GetStackFrame(int index) const override;
        void SwitchToFrame(int number) override;
        int GetActiveStackFrame() const override;

        // threads
        int GetThreadsCount() const override;
        cb::shared_ptr<const cbThread> GetThread(int index) const override;
        bool SwitchToThread(int thread_number) override;

        bool Debug(bool breakOnEntry) override;
        void Continue() override;
        void Next() override;
        void NextInstruction() override;
        void StepIntoInstruction() override;
        void Step() override;
        void StepOut() override;
        bool RunToCursor(const wxString& filename, int line, const wxString& line_text) override;
        void SetNextStatement(const wxString& filename, int line) override;
        void Break() override;
        void Stop() override;
        bool Validate(const wxString& line, const char cb);
        bool IsRunning() const override { return m_pProcess; }
        bool IsStopped() const override;
        bool IsBusy() const override;
        bool IsTemporaryBreak() const {return m_TemporaryBreak;}
        int GetExitCode() const override { return m_LastExitCode; }

        cb::shared_ptr<cbWatch> AddWatch(const wxString& symbol, bool update) override;
        cb::shared_ptr<cbWatch> AddMemoryRange(uint64_t address, uint64_t size,
                                               const wxString &symbol, bool update) override;
        void DeleteWatch(cb::shared_ptr<cbWatch> watch) override;
        bool HasWatch(cb::shared_ptr<cbWatch> watch) override;
        bool IsMemoryRangeWatch(const cb::shared_ptr<cbWatch> &watch);
        void ShowWatchProperties(cb::shared_ptr<cbWatch> watch) override;
        bool SetWatchValue(cb::shared_ptr<cbWatch> watch, const wxString &value) override;
        void ExpandWatch(cb::shared_ptr<cbWatch> watch) override;
        void CollapseWatch(cb::shared_ptr<cbWatch> watch) override;
        void UpdateWatch(cb::shared_ptr<cbWatch> watch) override;
        void UpdateWatches(const std::vector<cb::shared_ptr<cbWatch>> &watches) override;

        void AddWatchNoUpdate(const cb::shared_ptr<GDBWatch> &watch);

        void OnWatchesContextMenu(wxMenu &menu, const cbWatch &watch, wxObject *property,
                                  int &disabledMenus) override;

        void GetCurrentPosition(wxString &filename, int &line) override;
        void RequestUpdate(DebugWindows window) override;

        void AttachToProcess(const wxString& pid) override;
        void DetachFromProcess() override;
        bool IsAttachedToProcess() const override;

        void SendCommand(const wxString& cmd, bool debugLog) override;
        void DoSendCommand(const wxString& cmd);

        DebuggerState& GetState(){ return m_State; }

        void OnConfigurationChange(bool isActive) override;

        static wxArrayString ParseSearchDirs(const cbProject &project);
        static void SetSearchDirs(cbProject &project, const wxArrayString &dirs);

        static RemoteDebuggingMap ParseRemoteDebuggingMap(cbProject &project);
        static void SetRemoteDebuggingMap(cbProject &project, const RemoteDebuggingMap &map);

        void OnValueTooltip(const wxString &token, const wxRect &evalRect) override;
        bool ShowValueTooltip(int style) override;

        static void ConvertToGDBFriendly(wxString& str);
        static void ConvertToGDBFile(wxString& str);
        static void ConvertToGDBDirectory(wxString& str, wxString base = wxEmptyString, bool relative = true);
        static void StripQuotes(wxString& str);

        void DebuggeeContinued();

        void DetermineLanguage();

        /** v2.3 M2: accumulate GDB lines for macOS signing / task-port evidence. */
        void ObserveMacGdbOutputLine(const wxString &line);

        /** Forced console cleanup (SIGTERM): holder exits immediately, no key wait. */
        void KillConsole();

        /** Normal inferior completion.
            Program Console: optional exit-code banner (no timing), then EndDebugSession.
            Terminal holder: SIGUSR1 (may prompt for a key). Clears console PID so later
            KillConsole is a no-op. @a announceExitCode false skips the Program Console banner
            (detach / signal / unknown). */
        void NotifyDebugConsoleFinished(bool announceExitCode = false, int exitCode = 0);

        bool IsProgramConsoleDebug() const { return m_programConsoleDebug; }

    protected:
        cbProject* GetProject() override { return m_pProject; }
        void ResetProject() override { m_pProcess = NULL; }
        void ConvertDirectory(wxString& str, wxString base, bool relative) override;
        void CleanupWhenProjectClosed(cbProject *project) override;
        bool CompilerFinished(bool compilerFailed, StartType startType) override;
    protected:
        void AddSourceDir(const wxString& dir);
    private:
        void ParseOutput(const wxString& output);
        void DoWatches();
        void MarkAllWatchesAsUnchanged();
        int LaunchProcess(const wxString& cmd, const wxString& cwd);
        int LaunchProcessWithShell(const wxString &cmd, wxProcess *process, const wxString &cwd);

        int DoDebug(bool breakOnEntry);
        void DoBreak(bool temporary);

        void OnAddSymbolFile(wxCommandEvent& event);
        void DeleteAllProjectBreakpoints(cbProject* project);
        void OnBuildTargetSelected(CodeBlocksEvent& event);
        void OnGDBOutput(wxCommandEvent& event);
        void OnGDBError(wxCommandEvent& event);
        void OnGDBTerminated(wxCommandEvent& event);
        void OnIdle(wxIdleEvent& event);
        void OnTimer(wxTimerEvent& event);
        void OnMacStopWatchdog(wxTimerEvent& event);
        void OnShowFile(wxCommandEvent& event);
        void OnCursorChanged(wxCommandEvent& event);

        void SetupToolsMenu(wxMenu &menu) override;
        void CheckIfConsoleIsClosed();

        void OnInfoFrame(wxCommandEvent& event);
        void OnInfoDLL(wxCommandEvent& event);
        void OnInfoFiles(wxCommandEvent& event);
        void OnInfoFPU(wxCommandEvent& event);
        void OnInfoSignals(wxCommandEvent& event);

        void OnMenuWatchDereference(wxCommandEvent& event);
        void OnMenuWatchSymbol(cb_unused wxCommandEvent& event);

        void OnUpdateTools(wxUpdateUIEvent &event);
        void OnPrintElements(wxCommandEvent &event);

        void OnUpdateCatchThrow(wxUpdateUIEvent &event);
        void OnCatchThrow(wxCommandEvent &event);

        void OnUpdateEnableDebuggingMac(wxUpdateUIEvent &event);
        void OnEnableDebuggingMac(wxCommandEvent &event);

        /** Run codesign diagnosis at most once per Debug session. */
        void LogMacGdbSigningDiagnosisOnce(const wxString &reason);
        void ResetMacGdbSigningDiagnosis();
        /** Automatic consent prompt after a confirmed signing / task-port failure. */
        void OfferMacEnableDebugging();
        /** Manual menu and automatic offer share this repair. alreadyConsented skips the second question. */
        void RunMacEnableDebuggingRepair(bool alreadyConsented);
        /** Insert or remove the Debug-menu item. Shown only after a signature failure, or when lab force Tier 2 is on. */
        void EnsureMacEnableDebuggingMenuItem();
        bool MacEnableDebuggingMenuWanted();
    private:
        PipedProcess* m_pProcess;
        bool m_LastExitCode;
        int m_Pid;
        int m_PidToAttach; // for "attach to process"
        wxRect m_EvalRect;
        wxTimer m_TimerPollDebugger;
        // Fires if "quit" does not end the session. GDB's wait then never
        // returns and the debuggee keeps running.
        wxTimer m_MacStopWatchdog;
        long m_macStopGdbPid = 0;
        long m_macStopChildPid = 0;
        bool m_NoDebugInfo;

        bool m_StoppedOnSignal;

        // extra dialogs
        cbProject* m_pProject; // keep the currently debugged project handy
        wxString m_ActiveBuildTarget;

        /** v2.1: set when debugging a standalone (no-project) source; cleared on project/attach. */
        bool m_UseStandaloneDebuggee;
        DebuggeeDescription m_StandaloneDebuggee;
        /** File name of the debuggee, used to tell it apart from a console host. */
        wxString m_DebuggeeFileName;

        // Linux / macOS console support
        bool     m_bIsConsole;
        bool     m_stopDebuggerConsoleClosed;
        int      m_nConsolePid;
        /** macOS Program Console Debug (CB-owned PTY); no Terminal / holder. */
        bool     m_programConsoleDebug;
        /** One Program Console "Debugger stopped at …" line per session. */
        bool     m_announcedDebugStop;

        bool m_Canceled; // flag to avoid re-entering DoDebug when we shouldn't

        bool m_TemporaryBreak;

        WatchesContainer m_watches;
        MemoryRangeWatchesContainer m_memoryRanges;
        MapWatchesToType m_mapWatchesToType;

        cb::shared_ptr<GDBWatch> m_localsWatch, m_funcArgsWatch;
        wxString m_watchToDereferenceSymbol;
        wxObject *m_watchToDereferenceProperty;

        wxString m_watchToAddSymbol;

        friend struct TestIfBelongToProject;

        int m_printElements;

        /** v2.3 M2/M3: macOS GDB signing diagnosis / Tier 1 menu enable. */
        GdbMacSessionEvidence m_macGdbSessionEvidence;
        bool m_macGdbSigningDiagnosisLogged;
        /** True after diagnosis that WouldOfferEnableDebugging (menu on Debug, not Information). */
        bool m_macEnableDebuggingSuggested;
        /** True while an automatic offer is queued, so one failure does not stack dialogs. */
        bool m_macEnableDebuggingOfferScheduled;

#if defined(__linux__)
        /** GDB process is exiting; ignore stray stdout until the next Debug(). */
        bool m_ignoreGdbOutput = false;
#endif

        void FinishGdbSessionAfterTerminate(int exitCode);

        DECLARE_EVENT_TABLE()
};

#endif // DEBUGGERGDB_H

