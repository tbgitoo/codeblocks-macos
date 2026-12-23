/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 *
 * $Revision$
 * $Id$
 * $HeadURL$
 */

#include "sdk.h"

#include "gdb_driver.h"
#include "gdb_commands.h"
#include "debuggergdb.h"
#include "debuggeroptionsdlg.h"
#include "debuggerstate.h"

#include "cbdebugger_interfaces.h"
#include "configmanager.h"
#include "projectbuildtarget.h"
#include "cygwin.h"
#include "globals.h"
#include "infowindow.h"
#include "manager.h"
#include "macrosmanager.h"

// the ">>>>>>" is a hack: sometimes, especially when watching uninitialized char*
// some random control codes in the stream (like 'delete') will mess-up our prompt and the debugger
// will seem like frozen (only "stop" button available). Using this dummy prefix,
// we allow for a few characters to be "eaten" this way and still get our
// expected prompt back.
#define GDB_PROMPT "cb_gdb:"
#define FULL_GDB_PROMPT ">>>>>>" GDB_PROMPT

//[Switching to thread 2 (Thread 1082132832 (LWP 12298))]#0  0x00002aaaac5a2aca in pthread_cond_wait@@GLIBC_2.3.2 () from /lib/libpthread.so.0
static wxRegEx reThreadSwitch("^\\[Switching to thread .*\\]#0[[:blank:]]+(0x[A-Fa-f0-9]+) in (.*) from (.*)");
static wxRegEx reThreadSwitch2("^\\[Switching to thread .*\\]#0[[:blank:]]+(0x[A-Fa-f0-9]+) in (.*) from (.*):([0-9]+)");

// Regular expresion for breakpoint. wxRegEx don't want to recognize '?' command, so a bit more general rule is used
// here.
//  ([A-Za-z]*[:]*) corresponds to windows disk name. Under linux it can be none empty in crosscompiling sessions;
//  ([^:]+) corresponds to the path in linux or to the path within windows disk in windows to current file;
//  ([0-9]+) corresponds to line number in current file;
//  (0x[0-9A-Fa-f]+) correponds to current memory address.
namespace
{

bool IsCppLibraryHeader(const wxString& file)
{
    if (file.empty())
        return false;

    wxString norm = file;
    norm.Replace(wxT("\\"), wxT("/"));
    norm.MakeLower();

    if (norm.Contains(wxT("/include/c++/")))
        return true;
    if (norm.Contains(wxT("/lib/gcc/")) && norm.Contains(wxT("/include/c++")))
        return true;
    if (norm.EndsWith(wxT("/include/c++/bits/allocator.h"))
        || norm.EndsWith(wxT("/include/c++/bits/new_allocator.h"))
        || norm.EndsWith(wxT("/include/c++/bits/basic_string.h")))
        return true;
    return false;
}

} // namespace

static wxRegEx reBreak("\032*([A-Za-z]*[:]*)([^:]+):([0-9]+):[0-9]+:[begmidl]+:(0x[0-9A-Fa-f]+)");

static wxRegEx reBreak2("^(0x[A-Fa-f0-9]+) in (.*) from (.*)");
static wxRegEx reBreak3("^(0x[A-Fa-f0-9]+) in (.*)");
// Catchpoint 1 (exception thrown), 0x00007ffff7b982b0 in __cxa_throw () from /usr/lib/gcc/x86_64-pc-linux-gnu/4.4.4/libstdc++.so.6
static wxRegEx reCatchThrow("^Catchpoint ([0-9]+) \\(exception thrown\\), (0x[0-9a-f]+) in (.+) from (.+)$");
// Catchpoint 1 (exception thrown), 0x00401610 in __cxa_throw ()
static wxRegEx reCatchThrowNoFile("^Catchpoint ([0-9]+) \\(exception thrown\\), (0x[0-9a-f]+) in (.+)$");

// easily match cygwin paths
//static wxRegEx reCygwin("/cygdrive/([A-Za-z])/");

// Pending breakpoint "C:/Devel/libs/irr_svn/source/Irrlicht/CSceneManager.cpp:1077" resolved
#ifdef __WXMSW__
static wxRegEx rePendingFound("^Pending[[:blank:]]+breakpoint[[:blank:]]+[\"]+([A-Za-z]:)([^:]+):([0-9]+)\".*");
#else
static wxRegEx rePendingFound("^Pending[[:blank:]]+breakpoint[[:blank:]]+[\"]+([^:]+):([0-9]+)\".*");
#endif
// Breakpoint 2, irr::scene::CSceneManager::getSceneNodeFromName (this=0x3fa878, name=0x3fbed8 "MainLevel", start=0x3fa87c) at CSceneManager.cpp:1077
static wxRegEx rePendingFound1("^Breakpoint[[:blank:]]+([0-9]+),.*");

// Temporary breakpoint 2, main () at /path/projects/tests/main.cpp:136
static wxRegEx reTempBreakFound("^[Tt]emporary[[:blank:]]breakpoint[[:blank:]]([0-9]+),.*");
// GDB attach + break main: "Thread 1 hit Breakpoint 1, main () at path:line"
// or "Breakpoint 1, main () at path:line"
#if defined(__linux__)
// Linux wxGTK POSIX extended regex does not support (?:…) groups; file/line are groups 3–4.
static wxRegEx reThreadHitBreakpointAt(
    "([Tt]hread[[:blank:]]+[0-9]+[[:blank:]]+hit[[:blank:]]+)?([Tt]emporary[[:blank:]]+)?"
    "[Bb]reakpoint[[:blank:]]+[0-9]+,.*[[:blank:]]at[[:blank:]](.+):([0-9]+)");
#else
static wxRegEx reThreadHitBreakpointAt(
    "(?:[Tt]hread[[:blank:]]+[0-9]+[[:blank:]]+hit[[:blank:]]+)?(?:[Tt]emporary[[:blank:]]+)?"
    "[Bb]reakpoint[[:blank:]]+[0-9]+,.*[[:blank:]]at[[:blank:]](.+):([0-9]+)");
#endif


// [Switching to Thread -1234655568 (LWP 18590)]
// [New Thread -1234655568 (LWP 18590)]
static wxRegEx reChildPid1("Thread[[:blank:]]+[xA-Fa-f0-9-]+[[:blank:]]+\\(LWP ([0-9]+)\\)]");
// Darwin: [New Thread 0x1703 of process 65180 (id 2)]
static wxRegEx reChildPidDarwin("of process ([0-9]+)");
// MinGW GDB 6.8 and later
// [New Thread 2684.0xf40] or [New thread 2684.0xf40]
// The pid is the part before the dot. Do not scrape it with AfterFirst('d'):
// that letter is inside the word "Thread".
static wxRegEx reChildPid2("\\[New [tT]hread[[:blank:]]+([0-9]+)\\.");

// "Thread 2 received signal SIGINT, Interrupt."
// Modern GDB, including the macOS port, reports a signal this way.
// The older line is "Program received signal SIGINT, Interrupt."
static wxRegEx reThreadSignal("^Thread[[:blank:]]+[0-9]+[[:blank:]]+received signal SIG");

static wxRegEx reInferiorExited("^\\[Inferior[[:blank:]].+[[:blank:]]exited normally\\]$", wxRE_EXTENDED);
static wxRegEx reInferiorExitedWithCode("^\\[[Ii]nferior[[:blank:]].+[[:blank:]]exited[[:blank:]]with[[:blank:]]code[[:blank:]]([0-9]+)\\]$", wxRE_EXTENDED);
static wxRegEx reProgramExitedWithCode("^Program exited with code ([0-9]+)\\.?$", wxRE_EXTENDED);

GDB_driver::GDB_driver(DebuggerGDB* plugin) :
    DebuggerDriver(plugin),
    m_BreakOnEntry(false),
    m_ManualBreakOnEntry(false),
    m_IsStarted(false),
    m_GDBVersionMajor(0),
    m_GDBVersionMinor(0),
    m_attachedToProcess(false),
    m_stepOverSuppressStl(false),
    m_stepOverChainDepth(0),
    m_catchThrowIndex(-1)
#if defined(__linux__)
    , m_inferiorAlive(false)
    , m_linuxExternalConsoleTty()
#endif
{
    //ctor
    m_needsUpdate = false;
    m_forceUpdate = false;

    if (platform::windows)
        m_CygwinPresent = cbIsDetectedCygwinCompiler();
}

GDB_driver::~GDB_driver()
{
    //dtor
}

wxString GDB_driver::GetCommandLine(const wxString& debugger, const wxString& debuggee, const wxString &userArguments)
{
    wxString cmd;
    cmd << debugger;
    if (m_pDBG->GetActiveConfigEx().GetFlag(DebuggerConfiguration::DisableInit))
        cmd << " -nx";      // don't run .gdbinit
    cmd << " -fullname";    // report full-path filenames when breaking
    cmd << " -quiet";       // don't display version on startup
    cmd << " " << userArguments;

    wxString actualDebuggee;
    if (platform::windows && m_CygwinPresent)
    {
        actualDebuggee = debuggee;
        cbGetCygwinPathFromWindowsPath(actualDebuggee);
    }
    else
        actualDebuggee = debuggee;

    cmd << " -args " << actualDebuggee;
    return cmd;
}

wxString GDB_driver::GetCommandLine(const wxString& debugger, cb_unused int pid, const wxString &userArguments)
{
    wxString cmd;
    cmd << debugger;
    if (m_pDBG->GetActiveConfigEx().GetFlag(DebuggerConfiguration::DisableInit))
        cmd << " -nx";      // don't run .gdbinit
    cmd << " -fullname";    // report full-path filenames when breaking
    cmd << " -quiet";       // don't display version on startup
    cmd << " " << userArguments;
    return cmd;
}

void GDB_driver::SetTarget(ProjectBuildTarget* target)
{
    // init for remote debugging
    m_pTarget = target;
}

wxString GDB_driver::InferiorRunCommand(const wxString& gdbRunCmd) const
{
#if defined(__linux__)
    return WithLinuxConsoleRedirects(gdbRunCmd);
#else
    return gdbRunCmd;
#endif
}

#if defined(__linux__)
void GDB_driver::SetLinuxExternalConsoleTty(const wxString& ttyPath)
{
    m_linuxExternalConsoleTty = ttyPath;
}

wxString GDB_driver::WithLinuxConsoleRedirects(const wxString& gdbRunCmd) const
{
    if (m_linuxExternalConsoleTty.empty())
        return gdbRunCmd;
    return gdbRunCmd + wxString::Format(" <%s >%s 2>&1",
                                        m_linuxExternalConsoleTty,
                                        m_linuxExternalConsoleTty);
}
#endif // __linux__

void GDB_driver::Prepare(bool isConsole, int printElements, const RemoteDebugging &remoteDebugging)
{
    // default initialization
#if defined(__linux__)
    if (!isConsole)
        m_linuxExternalConsoleTty.clear();
#endif

    // make sure we 're using the prompt that we know and trust ;)
    QueueCommand(new DebuggerCmd(this, wxString("set prompt ") + FULL_GDB_PROMPT));

    // debugger version
    QueueCommand(new DebuggerCmd(this, "show version"));
    // no confirmation
    QueueCommand(new DebuggerCmd(this, "set confirm off"));
    // no wrapping lines
    QueueCommand(new DebuggerCmd(this, "set width 0"));
    // no pagination
    QueueCommand(new DebuggerCmd(this, "set height 0"));
    // allow pending breakpoints
    QueueCommand(new DebuggerCmd(this, "set breakpoint pending on"));
    // show pretty function names in disassembly
    QueueCommand(new DebuggerCmd(this, "set print asm-demangle on"));
    // unwind stack on signal
    QueueCommand(new DebuggerCmd(this, "set unwindonsignal on"));
    // disable result string truncations
    QueueCommand(new DebuggerCmd(this, wxString::Format("set print elements %d", printElements)));
    // Make sure backtraces use absolute paths, so it is more reliable to find where the sources
    // file when trying to open it in the editor.
    QueueCommand(new DebuggerCmd(this, "set filename-display absolute"));
    // Disable ANSI escape sequences, new in GDB 8.2
    QueueCommand(new DebuggerCmd(this, "set style enabled off"));

    // MinGW libstdc++ headers ship with line tables for inlined members (allocator,
    // basic_string, …). `next` then opens those files even though the UI means
    // “step over”. Skip the STL headers and std:: entry points when stepping.
    if (g_DebugLanguage != dl_Fortran)
    {
        QueueCommand(new DebuggerCmd(this, "skip -gfile */include/c++/*"));
        QueueCommand(new DebuggerCmd(this, "skip -gfile *\\include\\c++\\*"));
        QueueCommand(new DebuggerCmd(this, "skip -rfunction ^std::"));
        QueueCommand(new DebuggerCmd(this, "skip -rfunction ^__gnu_cxx::"));
        QueueCommand(new DebuggerCmd(this, "skip -rfunction ^__cxx11::"));
    }

    if (platform::windows && isConsole && !m_pDBG->IsProgramConsoleDebug())
        QueueCommand(new DebuggerCmd(this, "set new-console on"));

    flavour = m_pDBG->GetActiveConfigEx().GetDisassemblyFlavorCommand();
    QueueCommand(new DebuggerCmd(this, flavour));

    if (m_pDBG->GetActiveConfigEx().GetFlag(DebuggerConfiguration::CatchExceptions))
    {
        m_catchThrowIndex = -1;
        // catch exceptions
        QueueCommand(new GdbCmd_SetCatch(this, "throw", &m_catchThrowIndex));
    }

    // pass user init-commands
    wxString init = m_pDBG->GetActiveConfigEx().GetInitCommands();
    MacrosManager *macrosManager = Manager::Get()->GetMacrosManager();
    macrosManager->ReplaceMacros(init);
    // commands are passed in one go, in case the user defines functions in there
    // or else it would lock up...
    if (!init.empty())
        QueueCommand(new DebuggerCmd(this, init));

    // add search dirs
    for (unsigned int i = 0; i < m_Dirs.GetCount(); ++i)
        QueueCommand(new GdbCmd_AddSourceDir(this, m_Dirs[i]));

    // set arguments
    if (!m_Args.IsEmpty())
        QueueCommand(new DebuggerCmd(this, "set args " + m_Args));

    // Send additional gdb commands before establishing remote connection.
    // These are executed no matter if doing remote debugging or not.
    if (!remoteDebugging.additionalCmdsBefore.IsEmpty())
    {
        wxArrayString initCmds = GetArrayFromString(remoteDebugging.additionalCmdsBefore, _T('\n'));
        for (unsigned int i = 0; i < initCmds.GetCount(); ++i)
        {
            macrosManager->ReplaceMacros(initCmds[i]);
            QueueCommand(new DebuggerCmd(this, initCmds[i]));
        }
    }
    if (!remoteDebugging.additionalShellCmdsBefore.IsEmpty())
    {
        wxArrayString initCmds = GetArrayFromString(remoteDebugging.additionalShellCmdsBefore, _T('\n'));
        for (unsigned int i = 0; i < initCmds.GetCount(); ++i)
        {
            macrosManager->ReplaceMacros(initCmds[i]);
            QueueCommand(new DebuggerCmd(this, "shell " + initCmds[i]));
        }
    }

    // if performing remote debugging, now is a good time to try and connect to the target :)
    m_isRemoteDebugging = remoteDebugging.IsOk();
    if (m_isRemoteDebugging)
    {
        if (remoteDebugging.connType == RemoteDebugging::Serial)
            QueueCommand(new GdbCmd_RemoteBaud(this, remoteDebugging.serialBaud));
        QueueCommand(new GdbCmd_RemoteTarget(this, &remoteDebugging));
    }

    // run per-target additional commands (remote debugging)
    // moved after connection to remote target (if any)
    if (!remoteDebugging.additionalCmds.IsEmpty())
    {
        wxArrayString initCmds = GetArrayFromString(remoteDebugging.additionalCmds, _T('\n'));
        for (unsigned int i = 0; i < initCmds.GetCount(); ++i)
        {
            macrosManager->ReplaceMacros(initCmds[i]);
            QueueCommand(new DebuggerCmd(this, initCmds[i]));
        }
    }
    if (!remoteDebugging.additionalShellCmdsAfter.IsEmpty())
    {
        wxArrayString initCmds = GetArrayFromString(remoteDebugging.additionalShellCmdsAfter, _T('\n'));
        for (unsigned int i = 0; i < initCmds.GetCount(); ++i)
        {
            macrosManager->ReplaceMacros(initCmds[i]);
            QueueCommand(new DebuggerCmd(this, "shell " + initCmds[i]));
        }
    }
}

#ifdef __WXMSW__
bool GDB_driver::UseDebugBreakProcess()
{
    return !m_isRemoteDebugging;
}
#endif // __WXMSW__

wxString GDB_driver::GetDisassemblyFlavour(void)
{
    return flavour;
}

// Only called from DebuggerGDB::Debug
// breakOnEntry was always false.  Changed by HC.
void GDB_driver::Start(bool breakOnEntry)
{
    m_attachedToProcess = false;
    ResetCursor();

    // reset other states
    GdbCmd_DisassemblyInit::Clear();
    if (Manager::Get()->GetDebuggerManager()->UpdateDisassembly())
    {
        cbDisassemblyDlg *disassembly_dialog = Manager::Get()->GetDebuggerManager()->GetDisassemblyDialog();
        disassembly_dialog->Clear(cbStackFrame());
    }

    m_BreakOnEntry = breakOnEntry && !m_isRemoteDebugging;

    // if performing remote debugging, use "continue" command
    if (!m_pDBG->GetActiveConfigEx().GetFlag(DebuggerConfiguration::DoNotRun))
    {
        m_ManualBreakOnEntry = !m_isRemoteDebugging;
        // start the process
        if (breakOnEntry)
        {
            // GDB's "start" looks for a minimal symbol named main. LDC names
            // the D entry point "D main" and a PE built with its linker has
            // no COFF symbol table, so "start" exits with
            // "No symbol table loaded" even when DWARF is present.
            const wxString compilerId = m_pTarget ? m_pTarget->GetCompilerID() : wxString();
            const bool dMain = compilerId.StartsWith(wxT("ldc"))
                            || compilerId.StartsWith(wxT("dmd"))
                            || compilerId.StartsWith(wxT("gdc"));
            if (!m_isRemoteDebugging && dMain)
            {
                QueueCommand(new DebuggerCmd(this, "tbreak D main"));
                QueueCommand(new GdbCmd_Start(this, InferiorRunCommand("run")));
            }
            else
                QueueCommand(new GdbCmd_Start(this,
                    InferiorRunCommand(m_isRemoteDebugging ? "continue" : "start")));
        }
        else
        {
            // if breakOnEntry is not set, we need to use 'run' to make gdb stop at a breakpoint at first instruction
            m_ManualBreakOnEntry=false;  // must be reset or gdb does not stop at first breakpoint
            QueueCommand(new GdbCmd_Start(this,
                InferiorRunCommand(m_isRemoteDebugging ? "continue" : "run")));
        }
        m_IsStarted = true;
#if defined(__linux__)
        m_inferiorAlive = true;
#endif
    }
} // Start

void GDB_driver::Stop()
{
    ResetCursor();
#if defined(__WXMSW__)
    ClearWindowsProgramConsoleStartupTrapContinue();
    m_windowsPcHoldingAtEntry = false;
#endif
    if (m_pDBG->IsAttachedToProcess())
        QueueCommand(new DebuggerCmd(this, "kill"));
    QueueCommand(new DebuggerCmd(this, "quit"));
    m_IsStarted = false;
    m_attachedToProcess = false;
}

void GDB_driver::Continue()
{
#if defined(__WXMSW__)
    m_windowsPcHoldingAtEntry = false;
#endif
    m_stepOverSuppressStl = false;
    m_stepOverChainDepth = 0;
    ResetCursor();
    if (m_IsStarted)
        QueueCommand(new GdbCmd_Continue(this));
    else
    {
        // if performing remote debugging, use "continue" command
        if (m_isRemoteDebugging)
            QueueCommand(new GdbCmd_Continue(this));
        else
            QueueCommand(new GdbCmd_Start(this,
                InferiorRunCommand(m_ManualBreakOnEntry ? "start" : "run")));
        m_ManualBreakOnEntry = false;
        m_IsStarted = true;
#if defined(__linux__)
        m_inferiorAlive = true;
#endif
        m_attachedToProcess = false;
    }
}

void GDB_driver::Step()
{
    m_stepOverSuppressStl = true;
    m_stepOverChainDepth = 0;
    ResetCursor();
    QueueCommand(new DebuggerContinueBaseCmd(this, "next"));
}

void GDB_driver::StepInstruction()
{
    m_stepOverSuppressStl = false;
    m_stepOverChainDepth = 0;
    ResetCursor();
    QueueCommand(new GdbCmd_StepInstruction(this));
}

void GDB_driver::StepIntoInstruction()
{
    m_stepOverSuppressStl = false;
    m_stepOverChainDepth = 0;
    ResetCursor();
    QueueCommand(new GdbCmd_StepIntoInstruction(this));
}

void GDB_driver::StepIn()
{
    m_stepOverSuppressStl = false;
    m_stepOverChainDepth = 0;
    ResetCursor();
    QueueCommand(new DebuggerContinueBaseCmd(this, "step"));
}

void GDB_driver::StepOut()
{
    m_stepOverSuppressStl = false;
    m_stepOverChainDepth = 0;
    ResetCursor();
    QueueCommand(new DebuggerContinueBaseCmd(this, "finish"));
}

void GDB_driver::SetNextStatement(const wxString& filename, int line)
{
    ResetCursor();
    QueueCommand(new DebuggerCmd(this, wxString::Format("tbreak %s:%d", filename.c_str(), line)));
    QueueCommand(new DebuggerContinueBaseCmd(this, wxString::Format("jump %s:%d", filename.c_str(), line)));
}

void GDB_driver::Backtrace()
{
    QueueCommand(new GdbCmd_Backtrace(this));
}

void GDB_driver::Disassemble()
{
    if (platform::windows)
        QueueCommand(new GdbCmd_DisassemblyInit(this, flavour));
    else
        QueueCommand(new GdbCmd_DisassemblyInit(this));
}

void GDB_driver::CPURegisters()
{
    if (platform::windows)
        QueueCommand(new GdbCmd_InfoRegisters(this, flavour));
    else
        QueueCommand(new GdbCmd_InfoRegisters(this));
}

void GDB_driver::SwitchToFrame(size_t number)
{
    ResetCursor();
    QueueCommand(new DebuggerCmd(this, wxString("frame ") << number));
}

void GDB_driver::SetVarValue(const wxString& var, const wxString& value)
{
    const wxString &cleanValue=CleanStringValue(value);
    QueueCommand(new DebuggerCmd(this, wxString::Format("set variable %s=%s", var.c_str(), cleanValue.c_str())));
}

void GDB_driver::SetMemoryRangeValue(uint64_t addr, const wxString& value)
{
    const size_t size = value.size();
    if(size == 0)
        return;

    wxString dataStr = "{";
    const wxCharBuffer &data = value.To8BitData();
    for (size_t i = 0; i < size; i++)
    {
        if (i != 0)
            dataStr << ",";
        dataStr << wxString::Format("0x%x", uint8_t(data[i]));
    }
    dataStr << "}";

    wxString commandStr;
// Check if build is for WX MS Windows
#ifdef __WXMSW__
    commandStr.Printf(wxT("set {char [%ul]} 0x%" PRIx64 "="), size, addr);
#else
    commandStr.Printf(wxT("set {char [%zu]} 0x%" PRIx64 "="), size, addr);
#endif // __WXMSW__
    commandStr << dataStr;

    QueueCommand(new DebuggerCmd(this, commandStr));
}

void GDB_driver::SetMemoryRangeValue(wxString address, const wxString& value)
{
    const size_t size = value.size();
    wxULongLong_t llAddres;

    if ((size == 0) || (!address.ToULongLong(&llAddres, 16)))
        return;

    wxString dataStr = "{";
    const wxCharBuffer &data = value.To8BitData();
    for (size_t i = 0; i < size; i++)
    {
        if (i != 0)
            dataStr << ",";
        dataStr << wxString::Format("0x%x", uint8_t(data[i]));
    }
    dataStr << "}";

    wxString commandStr;
    // Check if build is for WX MS Windows
    #ifdef __WXMSW__
        commandStr.Printf(wxT("set {char [%ul]} 0x%" PRIx64 "="), size, uint64_t(llAddres));
    #else
        commandStr.Printf(wxT("set {char [%zu]} 0x%" PRIx64 "="), size, uint64_t(llAddres));
    #endif // __WXMSW__

    commandStr << dataStr;

    QueueCommand(new DebuggerCmd(this, commandStr));
}

void GDB_driver::MemoryDump()
{
    QueueCommand(new GdbCmd_ExamineMemory(this));
}

void GDB_driver::RunningThreads()
{
    if (Manager::Get()->GetDebuggerManager()->UpdateThreads())
        QueueCommand(new GdbCmd_Threads(this));
}

void GDB_driver::InfoFrame()
{
    QueueCommand(new DebuggerInfoCmd(this, "info frame", _("Selected frame")));
}

void GDB_driver::InfoDLL()
{
    if (platform::windows)
        QueueCommand(new DebuggerInfoCmd(this, "info dll", _("Loaded libraries")));
    else
        QueueCommand(new DebuggerInfoCmd(this, "info sharedlibrary", _("Loaded libraries")));
}

void GDB_driver::InfoFiles()
{
    QueueCommand(new DebuggerInfoCmd(this, "info files", _("Files and targets")));
}

void GDB_driver::InfoFPU()
{
    QueueCommand(new DebuggerInfoCmd(this, "info float", _("Floating point unit")));
}

void GDB_driver::InfoSignals()
{
    QueueCommand(new DebuggerInfoCmd(this, "info signals", _("Signals handling")));
}

void GDB_driver::EnableCatchingThrow(bool enable)
{
    if (enable)
        QueueCommand(new GdbCmd_SetCatch(this, "throw", &m_catchThrowIndex));
    else if (m_catchThrowIndex != -1)
    {
        QueueCommand(new DebuggerCmd(this, wxString::Format("delete %d", m_catchThrowIndex)));
        m_catchThrowIndex = -1;
    }
}

void GDB_driver::SwitchThread(size_t threadIndex)
{
    ResetCursor();
    QueueCommand(new DebuggerCmd(this, wxString::Format("thread %zu", threadIndex)));
    if (Manager::Get()->GetDebuggerManager()->UpdateBacktrace())
        QueueCommand(new GdbCmd_Backtrace(this));
}

void GDB_driver::AddBreakpoint(cb::shared_ptr<DebuggerBreakpoint> bp)
{
    if (bp->type == DebuggerBreakpoint::bptData)
        QueueCommand(new GdbCmd_AddDataBreakpoint(this, bp));
    //Workaround for GDB to break on C++ constructor/destructor
    else
    {
        if (bp->func.IsEmpty() && !bp->lineText.IsEmpty())
        {
            wxRegEx reCtorDtor("([0-9A-z_]+)::([~]?)([0-9A-z_]+)[[:blank:]\(]*");
            if (reCtorDtor.Matches(bp->lineText))
            {
                wxString strBase = reCtorDtor.GetMatch(bp->lineText, 1);
                wxString strDtor = reCtorDtor.GetMatch(bp->lineText, 2);
                wxString strMethod = reCtorDtor.GetMatch(bp->lineText, 3);
                if (strBase.IsSameAs(strMethod))
                {
                    bp->func = strBase;
                    bp->func << "::";
                    bp->func << strDtor;
                    bp->func << strMethod;
    //                if (bp->temporary)
    //                    bp->temporary = false;
                    NotifyCursorChanged(); // to force breakpoints window update
                }
            }
        }
        //end GDB workaround

        QueueCommand(new GdbCmd_AddBreakpoint(this, bp));
    }
}

void GDB_driver::RemoveBreakpoint(cb::shared_ptr<DebuggerBreakpoint> bp)
{
    if (bp && bp->index != -1)
        QueueCommand(new GdbCmd_RemoveBreakpoint(this, bp));
}

void GDB_driver::EvaluateSymbol(const wxString& symbol, const wxRect& tipRect)
{
    QueueCommand(new GdbCmd_FindTooltipType(this, symbol, tipRect));
}

void GDB_driver::UpdateWatches(cb::shared_ptr<GDBWatch> localsWatch,
                               cb::shared_ptr<GDBWatch> funcArgsWatch,
                               WatchesContainer &watches, bool ignoreAutoUpdate)
{
    if (!m_FileName.IsSameAs(m_Cursor.file))
    {
        m_FileName = m_Cursor.file;
        m_pDBG->DetermineLanguage();
    }

    bool updateWatches = false;
    if (localsWatch && (localsWatch->IsAutoUpdateEnabled() || ignoreAutoUpdate))
    {
        QueueCommand(new GdbCmd_LocalsFuncArgs(this, localsWatch, true));
        updateWatches = true;
    }
    if (funcArgsWatch && (funcArgsWatch->IsAutoUpdateEnabled() || ignoreAutoUpdate))
    {
        QueueCommand(new GdbCmd_LocalsFuncArgs(this, funcArgsWatch, false));
        updateWatches = true;
    }

    for (WatchesContainer::iterator it = watches.begin(); it != watches.end(); ++it)
    {
        WatchesContainer::reference watch = *it;
        if (watch->IsAutoUpdateEnabled() || ignoreAutoUpdate)
        {
            QueueCommand(new GdbCmd_FindWatchType(this, watch));
            updateWatches = true;
        }
    }

    if (updateWatches)
    {
        // run this action-only command to update the tree
        QueueCommand(new DbgCmd_UpdateWindow(this, cbDebuggerPlugin::DebugWindows::Watches));
    }
}

void GDB_driver::UpdateMemoryRangeWatches(MemoryRangeWatchesContainer &watches,
                                          bool ignoreAutoUpdate)
{
    bool updateWatches = false;
    for (cb::shared_ptr<GDBMemoryRangeWatch> &watch : watches)
    {
        if (watch->IsAutoUpdateEnabled() || ignoreAutoUpdate)
        {
            QueueCommand(new GdbCmd_MemoryRangeWatch(this, watch));
            updateWatches = true;
        }
    }

    if (updateWatches)
        QueueCommand(new DbgCmd_UpdateWindow(this, cbDebuggerPlugin::DebugWindows::MemoryRange));
}

void GDB_driver::UpdateWatch(const cb::shared_ptr<GDBWatch> &watch)
{
    QueueCommand(new GdbCmd_FindWatchType(this, watch));
    QueueCommand(new DbgCmd_UpdateWindow(this, cbDebuggerPlugin::DebugWindows::Watches));
}

void GDB_driver::UpdateMemoryRangeWatch(const cb::shared_ptr<GDBMemoryRangeWatch> &watch)
{
    QueueCommand(new GdbCmd_MemoryRangeWatch(this, watch));
    QueueCommand(new DbgCmd_UpdateWindow(this, cbDebuggerPlugin::DebugWindows::MemoryRange));
}

void GDB_driver::UpdateWatchLocalsArgs(cb::shared_ptr<GDBWatch> const &watch, bool locals)
{
    QueueCommand(new GdbCmd_LocalsFuncArgs(this, watch, locals));
    QueueCommand(new DbgCmd_UpdateWindow(this, cbDebuggerPlugin::DebugWindows::Watches));
}

void GDB_driver::Attach(int pid)
{
    m_IsStarted = true;
#if defined(__linux__)
    m_inferiorAlive = true;
#endif
    m_attachedToProcess = true;
    SetChildPID(pid);
    QueueCommand(new GdbCmd_AttachToProcess(this, pid));
}

#if defined(__WXMSW__)
void GDB_driver::EnableWindowsProgramConsoleStartupTrapContinue()
{
    m_windowsPcStartupTrapContinuesLeft = 1;
}

void GDB_driver::ClearWindowsProgramConsoleStartupTrapContinue()
{
    m_windowsPcStartupTrapContinuesLeft = 0;
}

bool GDB_driver::BlockAutomatedContinue() const
{
    return m_windowsPcHoldingAtEntry;
}

void GDB_driver::QueueWindowsProgramConsoleAttachSession(int pid,
                                                         bool breakOnEntry,
                                                         const wxString& symbolExecutable)
{
    m_BreakOnEntry = breakOnEntry && !m_isRemoteDebugging;
    m_ManualBreakOnEntry = false;
    m_windowsPcHoldingAtEntry = false;
    m_IsStarted = true;
#if defined(__linux__)
    m_inferiorAlive = true;
#endif
    m_attachedToProcess = true;
    SetChildPID(pid);

    /* GDB was started without -args; load symbols before break/attach. */
    if (!symbolExecutable.empty())
    {
        wxString sym = symbolExecutable;
        DebuggerGDB::ConvertToGDBFriendly(sym);
        QueueCommand(new DebuggerCmd(this, wxString("file ") + sym));
    }

    QueueCommand(new GdbCmd_WindowsProgramConsoleAttachToProcess(this, pid));

    if (breakOnEntry)
    {
        const wxString compilerId = m_pTarget ? m_pTarget->GetCompilerID() : wxString();
        const bool dMain = compilerId.StartsWith(wxT("ldc"))
                        || compilerId.StartsWith(wxT("dmd"))
                        || compilerId.StartsWith(wxT("gdc"));
        if (!m_isRemoteDebugging && dMain)
            QueueCommand(new DebuggerCmd(this, "break D main"));
        else
            QueueCommand(new DebuggerCmd(this, "break main"));
    }

    QueueCommand(new GdbCmd_WindowsProgramConsoleReleaseSuspend(this));
    QueueCommand(new GdbCmd_Continue(this));
}
#endif // __WXMSW__

void GDB_driver::Detach()
{
    QueueCommand(new GdbCmd_Detach(this));
}

void GDB_driver::ParseOutput(const wxString& output)
{
#if defined(__linux__)
    if (m_parseOutputDepth > 0)
    {
        m_deferredGdbOutput << output;
        return;
    }
    struct ParseOutputScope
    {
        GDB_driver* self;
        explicit ParseOutputScope(GDB_driver* d) : self(d) { ++self->m_parseOutputDepth; }
        ~ParseOutputScope()
        {
            --self->m_parseOutputDepth;
            if (self->m_parseOutputDepth == 0 && !self->m_deferredGdbOutput.empty())
            {
                const wxString deferred = self->m_deferredGdbOutput;
                self->m_deferredGdbOutput.clear();
                self->ParseOutput(deferred);
            }
        }
    } scope(this);
#endif

    m_Cursor.changed = false;

    if (platform::windows && m_ChildPID == 0)
    {
        // One read often ends in the middle of "[New Thread 1234.0xabc]".
        // Matching only that chunk leaves the child pid at 0 for the session.
        m_ChildPidTail << output;
        if (m_ChildPidTail.length() > 2048)
            m_ChildPidTail = m_ChildPidTail.Right(512);
        if (reChildPid2.Matches(m_ChildPidTail))
        {
            long pid = 0;
            if (reChildPid2.GetMatch(m_ChildPidTail, 1).ToLong(&pid) && pid > 0)
            {
                SetChildPID(pid);
                m_pDBG->Log(wxString::Format(_("Child process PID: %ld"), pid));
                m_ChildPidTail.clear();
            }
        }
    }
    else if (!platform::windows && m_ChildPID == 0)
    {
        if (reChildPid1.Matches(output)) // [Switching to Thread -1234655568 (LWP 18590)]
        {
            wxString pidStr = reChildPid1.GetMatch(output, 1);
            long pid = 0;
            pidStr.ToLong(&pid);
            SetChildPID(pid);
            m_pDBG->Log(wxString::Format(_("Child process PID: %ld"), pid));
        }
        else if (reChildPidDarwin.Matches(output))
        {
            long pid = 0;
            if (reChildPidDarwin.GetMatch(output, 1).ToLong(&pid) && pid > 0)
            {
                SetChildPID(pid);
                m_pDBG->Log(wxString::Format(_("Child process PID: %ld"), pid));
            }
        }
    }

    // A chunk that is only a warning is noise. The same read often also
    // carries the stop line and the prompt; dropping the whole chunk then
    // leaves "quit" queued forever and the debuggee running.
    if ((   output.StartsWith("gdb: ")
         || output.StartsWith("warning: ")
         || output.StartsWith("Warning: ")
         || output.StartsWith("ContinueDebugEvent "))
        && output.Find(GDB_PROMPT) == wxNOT_FOUND
        && !output.Contains("received signal SIG"))
    {
        return;
    }

    m_gdbOutputBuffer << output << _T('\n');
    wxString& buffer = m_gdbOutputBuffer;

    m_pDBG->DebugLog(output);

    int idx = buffer.First(GDB_PROMPT);
    const bool foundPrompt = (idx != wxNOT_FOUND);
    if (!foundPrompt)
    {
        // don't uncomment the following line
        // m_ProgramIsStopped is set to false in DebuggerDriver::RunQueue()
//        m_ProgramIsStopped = false;
        return; // come back later
    }

    m_QueueBusy = false;
    int changeFrameAddr = 0 ;
    DebuggerCmd* cmd = CurrentCommand();
    if (cmd)
    {
//        DebugLog(wxString::Format("Command parsing output (cmd: %s): %s", cmd->m_Cmd.c_str(), buffer.Left(idx).c_str()));
        RemoveTopCommand(false);
        buffer.Remove(idx);
        // remove the '>>>>>>' part of the prompt (or what's left of it)
        int cnt = 6; // max 6 '>'
        while (!buffer.empty() && buffer.Last() == _T('>') && cnt--)
            buffer.RemoveLast();
        if (!buffer.empty() && buffer.Last() == _T('\n'))
            buffer.RemoveLast();
        cmd->ParseOutput(buffer.Left(idx));

        //We do NOT want default output processing for a changed frame as it can result
        //in disassembly being done for a non-current location, since some of the frame
        //response lines are in the pattern of breakpoint output.
        GdbCmd_ChangeFrame *changeFrameCmd = dynamic_cast<GdbCmd_ChangeFrame*>(cmd);
        if (changeFrameCmd)
            changeFrameAddr = changeFrameCmd->AddrChgMode();

        delete cmd;
        RunQueue();
    }

    m_needsUpdate = false;
    m_forceUpdate = false;

    // non-command messages (e.g. breakpoint hits)
    // break them up in lines

    const wxArrayString lines = GetArrayFromString(buffer, _T('\n'));
#if defined(__WXMSW__)
    bool winPcSawStartupSigtrap = false;
    bool winPcSawEntryBreakpoint = false;
#endif
    for (unsigned int i = 0; i < lines.GetCount(); ++i)
    {
        // v2.3 M2: macOS signing / task-port session evidence (no repair).
        m_pDBG->ObserveMacGdbOutputLine(lines[i]);

        // log GDB's version
        if (lines[i].StartsWith("GNU gdb"))
        {
            // it's the gdb banner. Just display the version and "eat" the rest
            m_pDBG->Log(_("Debugger name and version: ") + lines[i]);
            // keep major and minor version numbers handy
            wxRegEx re("([0-9.]+)");
            if (!re.Matches(lines[i]))
            {
                m_pDBG->Log(_("Unable to determine the version of gdb"));
                break;
            }
            wxString major = re.GetMatch(lines[i],0);
            wxString minor = major;
            major = major.BeforeFirst(_T('.')); // 6.3.2 -> 6
            minor = minor.AfterFirst(_T('.'));  // 6.3.2 -> 3.2
            minor = minor.BeforeFirst(_T('.')); // 3.2 -> 3
            major.ToLong(&m_GDBVersionMajor);
            minor.ToLong(&m_GDBVersionMinor);
//            wxString log;
//            log.Printf("Line: %s\nMajor: %s (%d)\nMinor: %s (%d)",
//                        lines[i].c_str(),
//                        major.c_str(),
//                        m_GDBVersionMajor,
//                        minor.c_str(),
//                        m_GDBVersionMinor);
//            m_pDBG->Log(log);
            break;
        }

        // Is the program exited?
        else if (   lines[i].StartsWith("Error creating process")
                 || lines[i].StartsWith("Program exited")
                 || lines[i].StartsWith("Program terminated with signal")
                 || lines[i].StartsWith("During startup program exited")
                 || lines[i].Contains("program is not being run")
                 || lines[i].Contains("Target detached")
                 || reInferiorExited.Matches(lines[i])
                 || reInferiorExitedWithCode.Matches(lines[i]) )
        {
            // GDB may say this before the first "run"/"start"; do not tear down the session.
            if (!m_IsStarted
                && (lines[i].Contains("program is not being run")
                    || lines[i].Contains("No process is being debugged")))
            {
                m_pDBG->Log(lines[i]);
                m_QueueBusy = false;
                continue;
            }

            m_pDBG->Log(lines[i]);
            m_ProgramIsStopped = true;
            /* Parse a clean exit code for Program Console banner (no timing). */
            bool announceExit = false;
            int exitCode = 0;
            if (reInferiorExited.Matches(lines[i])
                || lines[i].StartsWith("Program exited normally"))
            {
                announceExit = true;
                exitCode = 0;
            }
            else if (reInferiorExitedWithCode.Matches(lines[i]))
            {
                long code = 0;
                if (reInferiorExitedWithCode.GetMatch(lines[i], 1).ToLong(&code))
                {
                    announceExit = true;
                    exitCode = static_cast<int>(code);
                }
            }
            else if (reProgramExitedWithCode.Matches(lines[i]))
            {
                long code = 0;
                if (reProgramExitedWithCode.GetMatch(lines[i], 1).ToLong(&code))
                {
                    announceExit = true;
                    exitCode = static_cast<int>(code);
                }
            }
            // Soft-finish: Program Console banner (if known) + EndDebugSession;
            // Terminal holder SIGUSR1. Later KillConsole will not SIGTERM the helper.
            m_pDBG->NotifyDebugConsoleFinished(announceExit, exitCode);
#if defined(__linux__)
            m_pendingGdbQuit = true;
            m_IsStarted = false;
            m_inferiorAlive = false;
            m_Cursor.changed = false;
            m_Cursor.line = -1;
            m_Cursor.file.clear();
            m_pDBG->ClearActiveMarkFromAllEditors();
#else
            QueueCommand(new DebuggerCmd(this, "quit"));
            m_IsStarted = false;
#endif
        }

        // no debug symbols?
        else if (lines[i].Contains("(no debugging symbols found)"))
            m_pDBG->Log(lines[i]);

        // signal
        else if (lines[i].StartsWith("Program received signal SIG")
                 || reThreadSignal.Matches(lines[i]))
        {
#if defined(__WXMSW__)
            if (   platform::windows
                && m_windowsPcStartupTrapContinuesLeft > 0
                && lines[i].Contains("received signal SIGTRAP"))
            {
                /* Loader trap before entry BP — defer continue until full batch parsed. */
                winPcSawStartupSigtrap = true;
                m_QueueBusy = false;
                Log(lines[i]);
                continue;
            }
#endif

#if defined(__linux__)
            m_inferiorAlive = true;
#endif
            m_ProgramIsStopped = true;
            m_QueueBusy = false;

            if (   lines[i].Contains("received signal SIGINT")
                || lines[i].Contains("received signal SIGTRAP")
                || lines[i].Contains("received signal SIGSTOP") )
            {
                // these are break/trace signals, just log them
                Log(lines[i]);
            }
            else
            {
                Log(lines[i]);
                m_pDBG->BringCBToFront();

                if (Manager::Get()->GetDebuggerManager()->ShowBacktraceDialog())
                    m_forceUpdate = true;

                InfoWindow::Display(_("Signal received"), "\n\n" + lines[i] + "\n\n");
                m_needsUpdate = true;
                // the backtrace will be generated when NotifyPlugins() is called
                // and only if the backtrace window is shown
            }
        }

        // general errors
        // we don't deal with them, just relay them back to the user
        else if (   lines[i].StartsWith("Error ")
                 || lines[i].StartsWith("No such")
                 || lines[i].StartsWith("Cannot evaluate") )
        {
            m_pDBG->Log(lines[i]);
        }

        else if (   (lines[i].StartsWith("Cannot find bounds of current function"))
                 || (lines[i].StartsWith("No stack")) )
        {
            m_pDBG->Log(lines[i]);
            m_ProgramIsStopped = true;
        }

        // pending breakpoint resolved?
        // e.g.
        // Pending breakpoint "C:/Devel/libs/irr_svn/source/Irrlicht/CSceneManager.cpp:1077" resolved
        // Breakpoint 2, irr::scene::CSceneManager::getSceneNodeFromName (this=0x3fa878, name=0x3fbed8 "MainLevel", start=0x3fa87c) at CSceneManager.cpp:1077
        else if (lines[i].StartsWith("Pending breakpoint "))
        {
            m_pDBG->Log(lines[i]);

            // we face a problem here:
            // gdb sets a *new* breakpoint when the pending address is resolved.
            // this means we must update the breakpoint index we have stored
            // or else we can never remove this (because the breakpoint index doesn't match)...

            // Pending breakpoint "C:/Devel/libs/irr_svn/source/Irrlicht/CSceneManager.cpp:1077" resolved
            wxString bpstr = lines[i];

            if (rePendingFound.Matches(bpstr))
            {
                // there are cases where 'newbpstr' is not the next message
                // e.g. [Switching to thread...]
                // so we 'll loop over lines starting with [

                // Breakpoint 2, irr::scene::CSceneManager::getSceneNodeFromName (this=0x3fa878, name=0x3fbed8 "MainLevel", start=0x3fa87c) at CSceneManager.cpp:1077
                wxString newbpstr = lines[++i];
                while (i < lines.GetCount() - 1 && newbpstr.StartsWith("["))
                    newbpstr = lines[++i];

                if (rePendingFound1.Matches(newbpstr))
                {
//                    m_pDBG->Log(_("MATCH"));

                    wxString file;
                    wxString lineStr;

                    if (platform::windows)
                    {
                        file = rePendingFound.GetMatch(bpstr, 1) + rePendingFound.GetMatch(bpstr, 2);
                        lineStr = rePendingFound.GetMatch(bpstr, 3);
                    }
                    else
                    {
                        file = rePendingFound.GetMatch(bpstr, 1);
                        lineStr = rePendingFound.GetMatch(bpstr, 2);
                    }

                    if (platform::windows && m_CygwinPresent)
                        cbGetWindowsPathFromCygwinPath(file);
                    else
                        file = UnixFilename(file);

    //                m_pDBG->Log(wxString::Format(_("file: %s, line: %s"), file, lineStr));
                    long line;
                    lineStr.ToLong(&line);
                    DebuggerState& state = m_pDBG->GetState();
                    int bpindex = state.HasBreakpoint(file, line - 1, false);
                    cb::shared_ptr<DebuggerBreakpoint> bp = state.GetBreakpoint(bpindex);
                    if (bp)
                    {
    //                    m_pDBG->Log(_("Found BP!!! Updating index..."));
                        long index;
                        wxString indexStr = rePendingFound1.GetMatch(newbpstr, 1);
                        indexStr.ToLong(&index);
                        // finally! update the breakpoint index
                        bp->index = index;
                    }
                }
            }
        }

        else if (lines[i].StartsWith("Breakpoint "))
        {
            if (rePendingFound1.Matches(lines[i]))
            {
                long index;
                rePendingFound1.GetMatch(lines[i],1).ToLong(&index);
                DebuggerState& state = m_pDBG->GetState();
                cb::shared_ptr<DebuggerBreakpoint> bp = state.GetBreakpointByNumber(index);
                if (bp && bp->wantsCondition)
                {
                    bp->wantsCondition = false;
                    QueueCommand(new GdbCmd_AddBreakpointCondition(this, bp));
                    m_needsUpdate = true;
                }
            }
        }

        else if (reThreadHitBreakpointAt.Matches(lines[i]))
        {
#if defined(__linux__)
            m_inferiorAlive = true;
#endif
            m_ProgramIsStopped = true;
            m_QueueBusy = false;
#if defined(__WXMSW__)
            winPcSawEntryBreakpoint = true;
            ClearWindowsProgramConsoleStartupTrapContinue();
            DropQueuedContinueCommands();
            if (m_BreakOnEntry && m_pDBG->IsProgramConsoleDebug())
                m_windowsPcHoldingAtEntry = true;
#endif
            m_ManualBreakOnEntry = false;

#if defined(__linux__)
            wxString file = reThreadHitBreakpointAt.GetMatch(lines[i], 3);
            wxString lineStr = reThreadHitBreakpointAt.GetMatch(lines[i], 4);
#else
            wxString file = reThreadHitBreakpointAt.GetMatch(lines[i], 1);
            wxString lineStr = reThreadHitBreakpointAt.GetMatch(lines[i], 2);
#endif
            if (platform::windows && m_CygwinPresent)
                cbGetWindowsPathFromCygwinPath(file);
            else
                file = UnixFilename(file);
            m_Cursor.file = file;
            lineStr.ToLong(&m_Cursor.line);
            m_Cursor.changed = true;
            m_needsUpdate = true;
            Log(lines[i]);

            if (lines[i].Contains("Temporary breakpoint"))
            {
                long index = -1;
                static wxRegEx reTempBreakAnywhere(
                    "[Tt]emporary[[:blank:]]breakpoint[[:blank:]]([0-9]+),");
                if (reTempBreakAnywhere.Matches(lines[i]))
                {
                    reTempBreakAnywhere.GetMatch(lines[i], 1).ToLong(&index);
                    DebuggerState& state = m_pDBG->GetState();
                    cb::shared_ptr<DebuggerBreakpoint> bp = state.GetBreakpointByNumber(index);
                    if (bp)
                        state.RemoveBreakpoint(bp, false);
                }
            }
        }

        else if (lines[i].Contains("Temporary breakpoint"))
        {
            // GDB may print "Temporary breakpoint N, ..." or a modern
            // "Thread ... hit Temporary breakpoint N, ..." form. Match either.
            // Prefer lookup by GDB number; fall back to the sole already-set
            // temporary (index never assigned) so Run to Cursor always consumes.
            long index = -1;
            bool matched = false;
            if (reTempBreakFound.Matches(lines[i]))
            {
                reTempBreakFound.GetMatch(lines[i], 1).ToLong(&index);
                matched = true;
            }
            else
            {
                // Unanchored number after "Temporary breakpoint" for Thread-hit lines.
                static wxRegEx reTempBreakAnywhere(
                    "[Tt]emporary[[:blank:]]breakpoint[[:blank:]]([0-9]+),");
                if (reTempBreakAnywhere.Matches(lines[i]))
                {
                    reTempBreakAnywhere.GetMatch(lines[i], 1).ToLong(&index);
                    matched = true;
                }
            }
            if (matched)
            {
                DebuggerState& state = m_pDBG->GetState();
                cb::shared_ptr<DebuggerBreakpoint> bp = state.GetBreakpointByNumber(index);
                if (!bp)
                {
                    // tbreak create failed to assign index → still remove the
                    // temporary one-shot that Run to Cursor just armed.
                    const BreakpointsList& bps = state.GetBreakpoints();
                    for (BreakpointsList::const_iterator it = bps.begin(); it != bps.end(); ++it)
                    {
                        if ((*it) && (*it)->temporary && (*it)->alreadySet)
                        {
                            bp = *it;
                            break;
                        }
                    }
                }
                if (bp)
                    state.RemoveBreakpoint(bp, false);
                // Reload refreshes the dialog and editor markers from the model.
                Manager::Get()->GetDebuggerManager()->GetBreakpointDialog()->Reload();
            }
        }

        // cursor change
        else if (!lines[i].empty() && lines[i][0] == wxUniChar(26)) // ->->
        {
            // breakpoint, e.g.
            // C:/Devel/tmp/test_console_dbg/tmp/main.cpp:14:171:beg:0x401428

            // Main breakpoint handler is wrapped into a function so we can use
            // the same code with different regular expressions - depending on
            // the platform.

            //NOTE: This also winds up matching response to a frame command which is generated as
            //part of a backtrace with autoswitch enabled, (from gdb7.2 mingw) as in:
            //(win32, x86, mingw gdb 7.2)
            //>>>>>>cb_gdb:
            //> frame 1
            //#1  0x6f826722 in wxInitAllImageHandlers () at ../../src/common/imagall.cpp:29
            //^Z^ZC:\dev\wxwidgets\wxWidgets-2.8.10\build\msw/../../src/common/imagall.cpp:29:961:beg:0x6f826722
            //>>>>>>cb_gdb:

            HandleMainBreakPoint(reBreak, lines[i]);
        }
        else
        {
            bool isFileUpdated = false;
            // other break info, e.g.
            // 0x7c9507a8 in ntdll!KiIntSystemCall () from C:\WINDOWS\system32\ntdll.dll
            wxRegEx* re = 0;
            if ( reBreak2.Matches(lines[i]) )
                re = &reBreak2;
            else if (reThreadSwitch.Matches(lines[i]))
                re = &reThreadSwitch;

            if ( re )
            {
                m_Cursor.file = re->GetMatch(lines[i], 3);
                m_Cursor.function = re->GetMatch(lines[i], 2);
                // wxString lineStr;
                m_Cursor.address = re->GetMatch(lines[i], 1);
                m_Cursor.line = -1;
                m_Cursor.changed = true;
                m_needsUpdate = true;
                isFileUpdated = true;
            }
            else if ( reThreadSwitch2.Matches(lines[i]) )
            {
                m_Cursor.file = reThreadSwitch2.GetMatch(lines[i], 3);
                m_Cursor.function = reThreadSwitch2.GetMatch(lines[i], 2);
                // wxString lineStr = reThreadSwitch2.GetMatch(lines[i], 4);
                m_Cursor.address = reThreadSwitch2.GetMatch(lines[i], 1);
                m_Cursor.line = -1;
                m_Cursor.changed = true;
                m_needsUpdate = true;
                isFileUpdated = true;
            }
            else if (reBreak3.Matches(lines[i]) )
            {
                const wxString function = reBreak3.GetMatch(lines[i], 2);
#if defined(__WXMSW__)
                if (m_pDBG->IsProgramConsoleDebug()
                    && m_windowsPcStartupTrapContinuesLeft > 0
                    && function.Contains("??"))
                {
                    continue;
                }
#endif
                if (LeavingDUserCode(function, wxEmptyString))
                {
                    m_pDBG->Log(_("Returned from the program; running to exit."));
                    QueueCommand(new GdbCmd_Continue(this));
                }
                else
                {
                    m_Cursor.file=wxEmptyString;
                    m_Cursor.function= function;
                    m_Cursor.address = reBreak3.GetMatch(lines[i], 1);
                    m_Cursor.line = -1;
                    m_Cursor.changed = true;
                    m_needsUpdate = true;
                }
            }
            else if (reCatchThrow.Matches(lines[i]) )
            {
                m_Cursor.file = reCatchThrow.GetMatch(lines[i], 4);
                m_Cursor.function= reCatchThrow.GetMatch(lines[i], 3);
                m_Cursor.address = reCatchThrow.GetMatch(lines[i], 2);
                m_Cursor.line = -1;
                m_Cursor.changed = true;
                m_needsUpdate = true;
            }
            else if (reCatchThrowNoFile.Matches(lines[i]) )
            {
                m_Cursor.file = wxEmptyString;
                m_Cursor.function= reCatchThrowNoFile.GetMatch(lines[i], 3);
                m_Cursor.address = reCatchThrowNoFile.GetMatch(lines[i], 2);
                m_Cursor.line = -1;
                m_Cursor.changed = true;
                m_needsUpdate = true;
            }

            if (isFileUpdated && platform::windows && m_CygwinPresent)
                cbGetWindowsPathFromCygwinPath(m_Cursor.file);
        }
    }
    buffer.Clear();

    if (foundPrompt && !m_ProgramIsStopped && !m_Cursor.changed)
    {
        // The prompt means the debuggee is stopped. If a Stop was clicked
        // while it was running, "quit" is already queued. Leaving that
        // unsent keeps a macOS GUI process task-suspended inside a
        // window-server call, and the desktop beachballs until the IDE
        // is force-quit. An unrecognized stop message must still flush
        // the queue. FindCursor is only needed when nothing else is queued.
        if (m_DCmds.empty())
            QueueCommand(new GdbCmd_FindCursor(this));
#if defined(__linux__)
        m_inferiorAlive = true;
#endif
        m_ProgramIsStopped = true;
    }

    bool chainStepOverStl = false;

    // if program is stopped, update various states
    if (m_needsUpdate)
    {
        if (1 == changeFrameAddr)
        {
            // clear to avoid change of disassembly address on (auto) frame change
            // when NotifyCursorChanged() executes
            m_Cursor.address.clear();
        }
        if (m_Cursor.changed)
        {
#if defined(__linux__)
            m_inferiorAlive = true;
#endif
            m_ProgramIsStopped = true;
            m_QueueBusy = false;
        }

        if (m_stepOverSuppressStl && m_Cursor.changed && m_ProgramIsStopped)
        {
            if (IsCppLibraryHeader(m_Cursor.file) && m_stepOverChainDepth < 250)
            {
                ++m_stepOverChainDepth;
                m_Cursor.changed = false;
                m_needsUpdate = false;
                m_QueueBusy = false;
                QueueCommand(new DebuggerContinueBaseCmd(this, "next"), DebuggerDriver::High);
                chainStepOverStl = true;
            }
            else
                m_stepOverChainDepth = 0;
        }

        if (!chainStepOverStl && (m_Cursor.changed || m_forceUpdate))
            NotifyCursorChanged();
    }

#if defined(__WXMSW__)
    if (winPcSawEntryBreakpoint)
        DropQueuedContinueCommands();
    else if (m_windowsPcStartupTrapContinuesLeft > 0
             && winPcSawStartupSigtrap
             && !winPcSawEntryBreakpoint)
    {
        --m_windowsPcStartupTrapContinuesLeft;
        QueueCommand(new GdbCmd_Continue(this));
    }
#endif

#if defined(__linux__)
    if (m_pendingGdbQuit)
    {
        m_pendingGdbQuit = false;
        QueueCommand(new DebuggerCmd(this, "quit"));
    }
#endif

    if (m_ProgramIsStopped || chainStepOverStl)
        RunQueue();
}


void GDB_driver::HandleMainBreakPoint(const wxRegEx& reBreak_in, wxString line)
{
    if ( reBreak_in.Matches(line) )
    {
#if defined(__linux__)
        m_inferiorAlive = true;
#endif
        if (m_ManualBreakOnEntry)
            QueueCommand(new GdbCmd_InfoProgram(this), DebuggerDriver::High);

        if (m_ManualBreakOnEntry && !m_BreakOnEntry)
            Continue();
        else
        {
            m_ManualBreakOnEntry = false;
#if defined(__WXMSW__)
            ClearWindowsProgramConsoleStartupTrapContinue();
            DropQueuedContinueCommands();
            if (m_BreakOnEntry && m_pDBG->IsProgramConsoleDebug())
                m_windowsPcHoldingAtEntry = true;
#endif
            wxString lineStr;
            wxString file;

            if (platform::windows)
            {
                file = reBreak_in.GetMatch(line, 1) + reBreak_in.GetMatch(line, 2);
                if (m_CygwinPresent)
                    cbGetWindowsPathFromCygwinPath(file);
            }
            else
            {
                // For debugging of usual linux application 'GetMatch(line, 1)' is empty.
                // While for debugging of application under wine the name of the disk is useless.
                file = reBreak_in.GetMatch( line, 2);
            }

            if (LeavingDUserCode(wxEmptyString, file))
            {
                m_pDBG->Log(_("Returned from the program; running to exit."));
                QueueCommand(new GdbCmd_Continue(this));
                return;
            }

            m_Cursor.file = file;
            lineStr = reBreak_in.GetMatch(line, 3);
            m_Cursor.address = reBreak_in.GetMatch(line, 4);

            lineStr.ToLong(&m_Cursor.line);
            m_Cursor.changed = true;
            m_needsUpdate = true;
        }
    }
    else
    {
        m_pDBG->Log(_("The program has stopped on a breakpoint but the breakpoint format is not recognized:"));
        m_pDBG->Log(line);
        m_Cursor.changed = true;
        m_needsUpdate = true;
    }
}

bool GDB_driver::LeavingDUserCode(const wxString& function, const wxString& file) const
{
    if (!m_pTarget)
        return false;
    const wxString id = m_pTarget->GetCompilerID();
    if (!id.StartsWith(wxT("ldc")) && !id.StartsWith(wxT("dmd")) && !id.StartsWith(wxT("gdc")))
        return false;
    if (function.StartsWith(wxT("??")))
        return true;
    wxString norm = file;
    norm.Replace(wxT("\\"), wxT("/"));
    norm.MakeLower();
    return norm.Contains(wxT("core/internal/entrypoint.d"));
}

void GDB_driver::DetermineLanguage()
{
    QueueCommand(new GdbCmd_DebugLanguage(this));
}

