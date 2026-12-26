/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 *
 * v3.6b. Resolve the Code::Blocks-owned FLTK source/build/install paths
 * and configure, build, and install that one static MinGW library.
 *
 * This is deliberately not a general CMake command API.
 * Option names are those of FLTK 1.4.5 CMake/options.cmake.
 */

#include <sdk.h>

#ifndef CB_PRECOMP
    #include <configmanager.h>
    #include <manager.h>
#endif

#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/dir.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/process.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/stdpaths.h>
#include <wx/textctrl.h>
#include <wx/timer.h>
#include <wx/utils.h>

#include <wx/textfile.h>

#include "wincmake.h"
#include "winsdk.h"

#if defined(__WXMSW__)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace
{

const wxString kSavedExecutableKey = wxT("/windows/cmake/executable");
const int kMaxJobs = 8;

wxString ReadAll(wxInputStream* in)
{
    wxString out;

    if (!in)
        return out;

    char buf[4096];

    while (!in->Eof())
    {
        in->Read(buf, sizeof(buf));
        const size_t n = in->LastRead();

        if (n == 0)
            break;

        const wxString chunk = wxString::FromUTF8(buf, n);

        if (chunk.empty())
            out += wxString(buf, wxConvISO8859_1, n);
        else
            out += chunk;
    }

    return out;
}

wxString ReadFile(const wxString& path)
{
    wxFile file(path);

    if (!file.IsOpened())
        return wxString();

    wxString text;
    char buf[4096];

    while (!file.Eof())
    {
        const ssize_t n = file.Read(buf, sizeof(buf));

        if (n <= 0)
            break;

        const wxString chunk = wxString::FromUTF8(buf, n);

        if (chunk.empty())
            text += wxString(buf, wxConvISO8859_1, n);
        else
            text += chunk;
    }

    return text;
}

wxString FirstLine(const wxString& text)
{
    wxString line = text.BeforeFirst(wxT('\n'));
    line.Trim(true).Trim(false);

    if (line.EndsWith(wxT("\r")))
        line.RemoveLast();

    return line;
}

wxString LastLine(const wxString& text)
{
    wxString trimmed = text;
    trimmed.Trim(true).Trim(false);
    wxArrayString lines;

    // The final make line only says Error 2. Keep the recipe error above it.
    while (!trimmed.empty() && lines.GetCount() < 6)
    {
        const int nl = trimmed.Find(wxT('\n'), true);
        wxString line = nl == wxNOT_FOUND ? trimmed : trimmed.Mid(nl + 1);
        line.Trim(true).Trim(false);

        if (nl == wxNOT_FOUND)
            trimmed.clear();
        else
            trimmed = trimmed.Mid(0, nl);

        if (!line.empty())
            lines.Insert(line, 0);
    }

    // The script keeps one line of this field. Prefer the CMake or
    // compiler error over the feature summary that follows it.
    for (int i = static_cast<int>(lines.GetCount()) - 1; i >= 0; --i)
    {
        const wxString& line = lines[static_cast<size_t>(i)];

        if (line.Contains(wxT("CMake Error"))
            || line.Contains(wxT("Cannot find source"))
            || line.Contains(wxT("fatal error"))
            || line.Contains(wxT("error:"))
            || line.Contains(wxT("Error ")))
        {
            if (line.Length() > 500)
                return line.Mid(line.Length() - 500);

            return line;
        }
    }

    if (lines.IsEmpty())
        return wxString();

    const wxString& last = lines.Last();

    if (last.Length() > 500)
        return last.Mid(last.Length() - 500);

    return last;
}

wxString SummarizeCMakeFailure(const wxString& text)
{
    wxString summary;
    wxArrayString lines = wxSplit(text, wxT('\n'), wxT('\0'));

    for (size_t i = 0; i < lines.GetCount(); ++i)
    {
        const wxString& line = lines[i];

        if (!line.Contains(wxT("CMake Error"))
            && !line.Contains(wxT("CMake Warning"))
            && !line.Contains(wxT("error:"))
            && !line.Contains(wxT("fatal error"))
            && !line.Contains(wxT("ninja: error"))
            && !line.Contains(wxT("mingw32-make")))
        {
            continue;
        }

        if (!summary.empty())
            summary += wxT("\n");

        summary += line;

        for (size_t j = 1; j < 4 && i + j < lines.GetCount(); ++j)
        {
            const wxString& follow = lines[i + j];

            if (follow.empty())
                continue;

            summary += wxT("\n") + follow;
        }
    }

    if (!summary.empty())
        return summary;

    return LastLine(text);
}

wxString CMakeBuildDirectory(const wxArrayString& args)
{
    for (size_t i = 0; i + 1 < args.GetCount(); ++i)
    {
        if (args[i] == wxT("-B"))
            return args[i + 1];
    }

    return wxString();
}

wxString CMakeArgumentPath(const wxString& path)
{
    wxString cmake = path;
    cmake.Replace(wxT("\\"), wxT("/"));
    return cmake;
}

bool WriteOgreNextCMakeLog(
    const wxString& buildDir,
    const wxString& operation,
    const wxString& text,
    wxString& logPath)
{
    if (buildDir.empty() || text.empty())
        return false;

    logPath =
        buildDir
        + wxFILE_SEP_PATH
        + wxT("ogre-next-wizard-last-cmake.log");

    wxFileName dir = wxFileName::DirName(buildDir);

    if (!dir.DirExists())
        dir.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);

    wxFile file;

    if (!file.Open(logPath, wxFile::write))
        return false;

    file.Write(_("Operation: ") + operation + wxT("\n\n") + text);
    return true;
}

wxString StripTrailingSlash(wxString path)
{
    while (path.Length() > 3
           && (path.EndsWith(wxT("\\")) || path.EndsWith(wxT("/"))))
    {
        path.RemoveLast();
    }

    return path;
}

wxString Canonical(wxString path)
{
    path.Replace(wxT("/"), wxT("\\"));
    path = StripTrailingSlash(path);
    return path.Lower();
}

// Follow a directory symlink or junction for the longest prefix that exists,
// then keep the not-yet-created tail. %LOCALAPPDATA%\codeblocks can point at
// another drive and still compare equal to the path CMake records.
wxString ResolvePath(wxString path)
{
    path.Replace(wxT("/"), wxT("\\"));
    path = StripTrailingSlash(path);

    wxString missing;

    while (path.Length() > 3
           && !wxFileExists(path)
           && !wxDirExists(path))
    {
        const int slash = path.Find(wxT('\\'), true);

        if (slash == wxNOT_FOUND || slash < 2)
            break;

        missing = path.Mid(slash) + missing;
        path = path.Mid(0, slash);
    }

    if (wxFileExists(path) || wxDirExists(path))
    {
        const HANDLE handle = CreateFileW(
            path.wc_str(),
            0,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr,
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS,
            nullptr);

        if (handle != INVALID_HANDLE_VALUE)
        {
            wchar_t resolved[32768];
            const DWORD length = GetFinalPathNameByHandleW(
                handle,
                resolved,
                WXSIZEOF(resolved),
                FILE_NAME_NORMALIZED);
            CloseHandle(handle);

            if (length > 0 && length < WXSIZEOF(resolved))
            {
                path = wxString(resolved, length);

                if (path.StartsWith(wxT("\\\\?\\UNC\\")))
                    path = wxT("\\\\") + path.Mid(8);
                else if (path.StartsWith(wxT("\\\\?\\")))
                    path = path.Mid(4);
            }
        }
    }

    return Canonical(path + missing);
}

bool SamePath(const wxString& left, const wxString& right)
{
    return ResolvePath(left) == ResolvePath(right);
}

bool RunVersion(const wxString& executable,
                long& exitCode,
                wxString& output,
                wxString& error)
{
    wxProcess process(wxPROCESS_REDIRECT);

    // wxWidgets 3.0 declares wxExecute(wchar_t**). The strings are not modified.
    wxChar* argv[3];
    argv[0] = const_cast<wxChar*>(executable.wx_str());
    argv[1] = const_cast<wxChar*>(wxT("--version"));
    argv[2] = nullptr;

    exitCode = wxExecute(argv, wxEXEC_SYNC, &process);
    output = ReadAll(process.GetInputStream());
    error = ReadAll(process.GetErrorStream());

    return exitCode != -1;
}

bool HasControlCharacters(const wxString& text)
{
    for (size_t i = 0; i < text.Length(); ++i)
    {
        const wxChar c = text[i];

        if (c < wxT(' ') || c == wxT('\x7f'))
            return true;
    }

    return false;
}

bool LeafNameOk(const wxString& leaf)
{
    if (leaf.empty() || leaf == wxT(".") || leaf == wxT(".."))
        return false;

    for (size_t i = 0; i < leaf.Length(); ++i)
    {
        const wxChar c = leaf[i];

        if (c < wxT(' ')
            || c == wxT('\x7f')
            || c == wxT('/')
            || c == wxT('\\')
            || c == wxT(':'))
        {
            return false;
        }
    }

    return true;
}

bool BuildTypeOk(const wxString& buildType)
{
    return buildType == wxT("Release")
        || buildType == wxT("Debug")
        || buildType == wxT("RelWithDebInfo")
        || buildType == wxT("MinSizeRel");
}

int BoundedJobCount()
{
    int jobs = wxThread::GetCPUCount();

    if (jobs < 1)
        jobs = 1;

    if (jobs > kMaxJobs)
        jobs = kMaxJobs;

    return jobs;
}

bool IsDriveRoot(const wxString& path)
{
    wxFileName name = wxFileName::DirName(path);
    return name.GetDirCount() == 0;
}

bool PathIsUnder(const wxString& path, const wxString& root)
{
    const wxString child = ResolvePath(path);
    const wxString parent = ResolvePath(root);

    return child == parent || child.StartsWith(parent + wxT("\\"));
}

bool ForbiddenLocation(const wxString& path, wxString& error)
{
    if (IsDriveRoot(path))
    {
        error = wxT("path is a drive root");
        return true;
    }

    wxString programFiles;

    if (wxGetEnv(wxT("ProgramFiles"), &programFiles)
        && !programFiles.empty()
        && PathIsUnder(path, programFiles))
    {
        error = wxT("path is under Program Files");
        return true;
    }

    wxString programFilesX86;

    if (wxGetEnv(wxT("ProgramFiles(x86)"), &programFilesX86)
        && !programFilesX86.empty()
        && PathIsUnder(path, programFilesX86))
    {
        error = wxT("path is under Program Files");
        return true;
    }

    const wxFileName executable(wxStandardPaths::Get().GetExecutablePath());
    const wxString executableDir = executable.GetPath();

    if (!executableDir.empty() && PathIsUnder(path, executableDir))
    {
        error = wxT("path is beside codeblocks.exe");
        return true;
    }

    return false;
}

wxString CodeBlocksRoot()
{
    wxString root;

    if (wxGetEnv(wxT("CB_ROOT"), &root) && !root.empty())
    {
        wxFileName path = wxFileName::DirName(root);
        return StripTrailingSlash(path.GetFullPath());
    }

    wxString local;

    if (!wxGetEnv(wxT("LOCALAPPDATA"), &local) || local.empty())
        return wxString();

    wxFileName rootPath = wxFileName::DirName(local);
    rootPath.AppendDir(wxT("codeblocks"));
    return StripTrailingSlash(rootPath.GetFullPath());
}

bool NormaliseAbsoluteDirectory(const wxString& input, wxString& output)
{
    if (input.empty() || HasControlCharacters(input))
        return false;

    wxFileName path = wxFileName::DirName(input);

    if (!path.IsAbsolute())
        return false;

    path.Normalize(
        wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE,
        wxEmptyString,
        wxPATH_NATIVE);

    output = StripTrailingSlash(path.GetFullPath());
    return !output.empty();
}

void ApplyVersion(WinCMakeProbe& probe)
{
    wxString versionError;

    if (!RunVersion(
            probe.executable,
            probe.versionExit,
            probe.versionOutput,
            versionError))
    {
        probe.access = WinCMakePresentUnusable;
        probe.errorOutput = versionError;
        return;
    }

    probe.errorOutput = versionError;

    const wxString version = FirstLine(probe.versionOutput);

    if (probe.versionExit != 0
        || !version.Lower().StartsWith(wxT("cmake version")))
    {
        probe.access = WinCMakePresentUnusable;
        return;
    }

    probe.access = WinCMakeWorks;
}

wxString ProgramFilesCMake()
{
    wxString programFiles;

    if (!wxGetEnv(wxT("ProgramFiles"), &programFiles) || programFiles.empty())
        return wxString();

    wxFileName file(programFiles, wxT("cmake.exe"));
    file.AppendDir(wxT("CMake"));
    file.AppendDir(wxT("bin"));
    return file.GetFullPath();
}

bool ConfirmAction(wxWindow* parent,
                   const wxString& explanation,
                   const wxString& confirmLabel)
{
    wxDialog dlg(
        parent,
        wxID_ANY,
        _("CMake"),
        wxDefaultPosition,
        wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);

    wxBoxSizer* outer = new wxBoxSizer(wxVERTICAL);
    wxStaticText* text = new wxStaticText(&dlg, wxID_ANY, explanation);
    text->Wrap(520);
    outer->Add(text, 1, wxALL | wxEXPAND, 12);

    wxBoxSizer* buttons = new wxBoxSizer(wxHORIZONTAL);
    buttons->AddStretchSpacer();
    buttons->Add(new wxButton(&dlg, wxID_OK, confirmLabel), 0, wxRIGHT, 8);
    buttons->Add(new wxButton(&dlg, wxID_CANCEL, _("Cancel")), 0);
    outer->Add(buttons, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 12);

    dlg.SetSizer(outer);
    dlg.SetInitialSize(wxSize(560, -1));
    dlg.CentreOnParent();

    return dlg.ShowModal() == wxID_OK;
}

void PrependCompilerBin(wxExecuteEnv& env, const wxString& bin)
{
    bool found = false;

    for (wxEnvVariableHashMap::iterator it = env.env.begin();
         it != env.env.end();
         ++it)
    {
        if (it->first.CmpNoCase(wxT("PATH")) == 0)
        {
            it->second = bin + wxT(";") + it->second;
            found = true;
            break;
        }
    }

    if (!found)
        env.env[wxT("PATH")] = bin;
}

wxString PathUnderRoot(const wxString& root, const wxString& relative)
{
    wxString path = root;

    if (!path.EndsWith(wxT("\\")) && !path.EndsWith(wxT("/")))
        path += wxT("\\");

    wxString rest = relative;
    rest.Replace(wxT("/"), wxT("\\"));
    return path + rest;
}

void SanitizeGdalToolchainEnv(wxExecuteEnv& env, const wxString& compilerBin)
{
    static const wxChar* dropKeys[] =
    {
        wxT("INCLUDE"),
        wxT("LIB"),
        wxT("CPATH"),
        wxT("LIBRARY_PATH"),
        wxT("CMAKE_PREFIX_PATH"),
        wxT("PKG_CONFIG_PATH"),
        nullptr
    };

    for (size_t i = 0; dropKeys[i]; ++i)
        env.env.erase(dropKeys[i]);

    wxString path = compilerBin;
    wxString systemRoot;

    if (wxGetEnv(wxT("SystemRoot"), &systemRoot) && !systemRoot.empty())
        path += wxT(";") + PathUnderRoot(systemRoot, wxT("System32"));

    env.env[wxT("PATH")] = path;
}

bool EnsureGdalPkgConfigStub(const wxString& pkgDir, wxString& stubPath, wxString& error)
{
    if (pkgDir.empty())
    {
        error = wxT("isolated pkg-config directory is empty");
        return false;
    }

    wxFileName name = wxFileName::DirName(pkgDir);

    if (!wxDirExists(pkgDir) && !name.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL))
    {
        error = wxT("could not create isolated pkg-config directory");
        return false;
    }

    stubPath = PathUnderRoot(pkgDir, wxT("pkg-config.cmd"));

    const wxString expected =
        wxT("@echo off\r\n")
        wxT("rem Code::Blocks GDAL stack: pkg-config intentionally disabled so CMake does not\r\n")
        wxT("rem pick up MSYS2/vcpkg prefixes. Same stub path is passed as PKG_CONFIG_EXECUTABLE.\r\n")
        wxT("exit /b 1\r\n");

    if (wxFileExists(stubPath))
    {
        const wxString existing = ReadFile(stubPath);

        if (existing == expected)
            return true;
    }

    wxFile file;

    if (!file.Open(stubPath, wxFile::write))
    {
        error = wxT("could not write pkg-config stub: ") + stubPath;
        return false;
    }

    file.Write(expected);
    return true;
}

class WinCMakeRunDialog : public wxDialog
{
public:
    WinCMakeRunDialog(wxWindow* parent, const wxString& summary)
        : wxDialog(
              parent,
              wxID_ANY,
              _("CMake"),
              wxDefaultPosition,
              wxDefaultSize,
              wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_text(nullptr),
          m_process(nullptr),
          m_pid(0),
          m_exit(-1),
          m_cancelled(false),
          m_finished(false),
          m_closed(false),
          m_timer(this)
    {
        wxBoxSizer* outer = new wxBoxSizer(wxVERTICAL);
        wxStaticText* label = new wxStaticText(this, wxID_ANY, summary);
        label->Wrap(640);
        outer->Add(label, 0, wxALL | wxEXPAND, 12);

        m_text = new wxTextCtrl(
            this,
            wxID_ANY,
            wxEmptyString,
            wxDefaultPosition,
            wxSize(700, 320),
            wxTE_MULTILINE | wxTE_READONLY);

        outer->Add(m_text, 1, wxLEFT | wxRIGHT | wxEXPAND, 12);
        outer->Add(
            new wxButton(this, wxID_CANCEL, _("Close")),
            0,
            wxALL | wxALIGN_RIGHT,
            12);

        SetSizer(outer);
        SetInitialSize(wxSize(740, 520));
        CentreOnParent();

        Bind(wxEVT_TIMER, &WinCMakeRunDialog::OnTimer, this);
        Bind(wxEVT_END_PROCESS, &WinCMakeRunDialog::OnProcessEnd, this);
        Bind(wxEVT_BUTTON, &WinCMakeRunDialog::OnCancel, this, wxID_CANCEL);
        Bind(wxEVT_CLOSE_WINDOW, &WinCMakeRunDialog::OnCloseWindow, this);
    }

    ~WinCMakeRunDialog() override
    {
        m_timer.Stop();
        delete m_process;
    }

    bool Start(const wxArrayString& args,
               const wxString& compilerBin,
               const wxString& pkgConfigLibDir = wxEmptyString,
               bool clearCMakeInstallPrefixFromEnv = false,
               bool gdalIsolateToolchain = false)
    {
        m_args = args;

        if (m_args.IsEmpty())
        {
            Append(wxT("CMake was not given a command.\n"));
            return false;
        }

        m_process = new wxProcess(this);
        m_process->Redirect();

        wxExecuteEnv env;

        if (!wxGetEnvMap(&env.env) || env.env.empty())
        {
            delete m_process;
            m_process = nullptr;
            Append(
                wxT("Could not copy the environment, "
                    "so CMake was not started.\n"));
            return false;
        }

        if (clearCMakeInstallPrefixFromEnv)
            env.env.erase(wxT("CMAKE_INSTALL_PREFIX"));

        if (gdalIsolateToolchain && !compilerBin.empty())
        {
            SanitizeGdalToolchainEnv(env, compilerBin);

            if (!pkgConfigLibDir.empty())
                env.env[wxT("PKG_CONFIG_LIBDIR")] = pkgConfigLibDir;
        }
        else if (!compilerBin.empty())
            PrependCompilerBin(env, compilerBin);

        if (!gdalIsolateToolchain && !pkgConfigLibDir.empty())
        {
            env.env[wxT("PKG_CONFIG_PATH")] = pkgConfigLibDir;
            env.env[wxT("PKG_CONFIG_LIBDIR")] = pkgConfigLibDir;
        }

        // wxExecute needs a null-terminated argv. wxWidgets 3.0 takes wchar_t**.
        // The strings stay in m_args and are not modified.
        wxChar** argv = new wxChar*[m_args.GetCount() + 1];

        for (size_t i = 0; i < m_args.GetCount(); ++i)
            argv[i] = const_cast<wxChar*>(m_args[i].wx_str());

        argv[m_args.GetCount()] = nullptr;

        m_pid = wxExecute(argv, wxEXEC_ASYNC, m_process, &env);
        delete [] argv;

        if (m_pid <= 0)
        {
            delete m_process;
            m_process = nullptr;
            m_pid = 0;
            Append(wxT("CMake did not start.\n"));
            return false;
        }

        m_timer.Start(200);
        return true;
    }

    bool Cancelled() const
    {
        return m_cancelled;
    }

    long ExitCode() const
    {
        return m_exit;
    }

    wxString OutputTail() const
    {
        return LastLine(m_all);
    }

    wxString OutputExcerpt() const
    {
        wxString text = m_all;
        const size_t limit = 3500;

        if (text.Length() > limit)
            text = text.Mid(text.Length() - limit);

        return text;
    }

    wxString FullOutput() const
    {
        return m_all;
    }

private:
    void Append(const wxString& chunk)
    {
        m_all += chunk;

        if (m_text)
            m_text->AppendText(chunk);
    }

    void ReadStream(wxInputStream* in, bool available)
    {
        if (!in || !available)
            return;

        char buf[4096];
        in->Read(buf, sizeof(buf));
        const size_t n = in->LastRead();

        if (n == 0)
            return;

        const wxString chunk = wxString::FromUTF8(buf, n);

        if (chunk.empty())
            Append(wxString(buf, wxConvISO8859_1, n));
        else
            Append(chunk);
    }

    void ReadPending()
    {
        if (!m_process)
            return;

        ReadStream(m_process->GetInputStream(), m_process->IsInputAvailable());

        if (m_process)
            ReadStream(m_process->GetErrorStream(), m_process->IsErrorAvailable());
    }

    void StopChild()
    {
        if (m_pid <= 0)
            return;

        wxKill(m_pid, wxSIGTERM, NULL, wxKILL_NOCHILDREN);
    }

    void Finish()
    {
        if (m_closed)
            return;

        m_closed = true;
        m_timer.Stop();
        EndModal(wxID_OK);
    }

    void OnTimer(wxTimerEvent&)
    {
        ReadPending();
    }

    void OnProcessEnd(wxProcessEvent& event)
    {
        ReadPending();
        m_exit = event.GetExitCode();
        m_finished = true;
        m_pid = 0;
        m_timer.Stop();

        if (m_exit == 0)
        {
            Append(
                _("\nCMake finished.\n"
                  "Read the output above, then press Close.\n"));
        }
        else
        {
            Append(
                wxString::Format(
                    _("\nCMake failed (exit code %ld).\n"
                      "Read the output above, then press Close.\n"),
                    m_exit));
        }
    }

    void OnCancel(wxCommandEvent&)
    {
        if (m_finished || m_pid <= 0)
        {
            Finish();
            return;
        }

        if (!m_cancelled)
        {
            m_cancelled = true;
            Append(
                wxT("\nCancel requested. Stopping the CMake process "
                    "Code::Blocks started. This does not undo files "
                    "that process already wrote.\n"));
            StopChild();
        }
    }

    void OnCloseWindow(wxCloseEvent& event)
    {
        if (!m_finished && m_pid > 0)
        {
            if (!m_cancelled)
            {
                m_cancelled = true;
                Append(
                    wxT("\nCancel requested. Stopping the CMake process "
                        "Code::Blocks started. This does not undo files "
                        "that process already wrote.\n"));
                StopChild();
            }

            event.Veto();
            return;
        }

        Finish();
    }

    wxTextCtrl* m_text;
    wxProcess* m_process;
    wxArrayString m_args;
    wxString m_all;
    long m_pid;
    long m_exit;
    bool m_cancelled;
    bool m_finished;
    bool m_closed;
    wxTimer m_timer;
};

wxString ParentDirectory(const wxString& path)
{
    wxFileName name = wxFileName::DirName(path);
    name.RemoveLastDir();
    return StripTrailingSlash(name.GetFullPath());
}

bool ValidateConfigureInputs(
    const wxString& sourceInput,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& buildType,
    wxString& source,
    wxString& build,
    wxString& install,
    wxString& error,
    const wxString& libraryId = wxString())
{
    if (!BuildTypeOk(buildType))
    {
        error = wxT("invalid CMake build type");
        return false;
    }

    if (!NormaliseAbsoluteDirectory(sourceInput, source)
        || !NormaliseAbsoluteDirectory(buildInput, build)
        || !NormaliseAbsoluteDirectory(installInput, install))
    {
        error = wxT("source, build, and install directories must be absolute");
        return false;
    }

    const wxString root = CodeBlocksRoot();

    if (root.empty() || !SamePath(ParentDirectory(source), root)
        || !SamePath(ParentDirectory(install), root))
    {
        error = wxT("source and install must sit in the Code::Blocks directory");
        return false;
    }

    wxString forbidden;

    if (ForbiddenLocation(source, forbidden)
        || ForbiddenLocation(build, forbidden)
        || ForbiddenLocation(install, forbidden))
    {
        error = forbidden;
        return false;
    }

    if (SamePath(source, build) || SamePath(source, install) || SamePath(build, install))
    {
        error = wxT("source, build, and install directories must be distinct");
        return false;
    }

    wxFileName expectedBuild = wxFileName::DirName(source);
    expectedBuild.AppendDir(wxT("build-codeblocks"));

    if (!SamePath(build, expectedBuild.GetFullPath()))
    {
        error = wxT("build directory is not source/build-codeblocks");
        return false;
    }

    // SQLite uses the official amalgamation (no CMakeLists.txt) plus sqlite3-cmake adapter.
    if (libraryId != wxT("sqlite3"))
    {
        if (!wxFileExists(source + wxT("\\CMakeLists.txt")))
        {
            error = wxT("source/CMakeLists.txt was not found");
            return false;
        }
    }

    if (wxFileExists(build) || wxFileExists(install))
    {
        error = wxT("build or install path is an existing file");
        return false;
    }

    return true;
}

bool ValidateBuildDirectory(const wxString& buildInput, wxString& build, wxString& error)
{
    if (!NormaliseAbsoluteDirectory(buildInput, build))
    {
        error = wxT("build directory is not absolute");
        return false;
    }

    if (!wxDirExists(build))
    {
        error = wxT("build directory does not exist");
        return false;
    }

    if (!wxFileExists(build + wxT("\\CMakeCache.txt")))
    {
        error = wxT("build/CMakeCache.txt was not found");
        return false;
    }

    wxFileName buildPath = wxFileName::DirName(build);

    if (buildPath.GetDirs().IsEmpty()
        || buildPath.GetDirs().Last() != wxT("build-codeblocks"))
    {
        error = wxT("build directory is not named build-codeblocks");
        return false;
    }

    return true;
}

// #define NAME value, allowing extra spaces. value runs up to whitespace.
bool DefineEquals(const wxString& text, const wxString& name, const wxString& value)
{
    wxString remaining = text;

    while (!remaining.empty())
    {
        wxString line = remaining.BeforeFirst(wxT('\n'));
        remaining = remaining.AfterFirst(wxT('\n'));

        if (line.EndsWith(wxT("\r")))
            line.RemoveLast();

        line.Trim(true).Trim(false);

        if (!line.StartsWith(wxT("#define")))
            continue;

        line = line.Mid(wxString(wxT("#define")).Length());
        line.Trim(false);

        if (line.Length() <= name.Length() || !line.StartsWith(name))
            continue;

        const wxChar separator = line[name.Length()];

        if (separator != wxT(' ') && separator != wxT('\t'))
            continue;

        wxString rest = line.Mid(name.Length());
        rest.Trim(false);

        if (rest == value
            || rest.StartsWith(value + wxT(" "))
            || rest.StartsWith(value + wxT("\t"))
            || rest.StartsWith(value + wxT("/")))
        {
            return true;
        }
    }

    return false;
}

// CMake records the same variable as FILEPATH or STRING. Match the name,
// then the value, whichever type the cache used.
bool CacheVariableIsPath(const wxString& cache, const wxString& name, const wxString& expected)
{
    wxString remaining = cache;
    const wxString prefix = name + wxT(":");

    while (!remaining.empty())
    {
        wxString line = remaining.BeforeFirst(wxT('\n'));
        remaining = remaining.AfterFirst(wxT('\n'));

        if (line.EndsWith(wxT("\r")))
            line.RemoveLast();

        if (!line.StartsWith(prefix))
            continue;

        const int equals = line.Find(wxT('='));

        if (equals == wxNOT_FOUND)
            continue;

        wxString value = line.Mid(equals + 1);
        value.Trim(true).Trim(false);

        if (SamePath(value, expected))
            return true;
    }

    return false;
}

bool CacheVariablePathValue(const wxString& cache, const wxString& name, wxString& value)
{
    wxString remaining = cache;
    const wxString prefix = name + wxT(":");

    while (!remaining.empty())
    {
        wxString line = remaining.BeforeFirst(wxT('\n'));
        remaining = remaining.AfterFirst(wxT('\n'));

        if (line.EndsWith(wxT("\r")))
            line.RemoveLast();

        if (!line.StartsWith(prefix))
            continue;

        const int equals = line.Find(wxT('='));

        if (equals == wxNOT_FOUND)
            continue;

        value = line.Mid(equals + 1);
        value.Trim(true).Trim(false);
        return !value.empty();
    }

    return false;
}

bool InstalledContract(const wxString& install, wxString& error)
{
    const wxString header = install + wxT("\\include\\FL\\Fl.H");
    const wxString version = install + wxT("\\include\\FL\\Enumerations.H");
    const wxString library = install + wxT("\\lib\\libfltk.a");

    if (!wxFileExists(header))
    {
        error = wxT("include/FL/Fl.H was not found");
        return false;
    }

    if (!wxFileExists(library))
    {
        error = wxT("lib/libfltk.a was not found");
        return false;
    }

    const wxString text = ReadFile(version);

    if (text.empty())
    {
        error = wxT("include/FL/Enumerations.H was not found");
        return false;
    }

    if (!DefineEquals(text, wxT("FL_MAJOR_VERSION"), wxT("1"))
        || !DefineEquals(text, wxT("FL_MINOR_VERSION"), wxT("4"))
        || !DefineEquals(text, wxT("FL_PATCH_VERSION"), wxT("5")))
    {
        error = wxT("installed FLTK header is not 1.4.5");
        return false;
    }

    return true;
}

bool MingwTools(const wxString& compilerId,
                wxString& gcc,
                wxString& gxx,
                wxString& make,
                wxString& bin,
                wxString& error)
{
    const WinSdkCompiler compiler = ProbeWinSdkCompiler(compilerId);

    if (!compiler.works)
    {
        error = wxT("compiler unavailable");

        if (!compiler.error.empty())
            error += wxT(": ") + FirstLine(compiler.error);

        return false;
    }

    if (compiler.machine != wxT("x86_64-w64-mingw32"))
    {
        error = wxT("compiler is not x86_64-w64-mingw32");
        return false;
    }

    gcc = compiler.executable;
    wxFileName gccFile(gcc);

    if (!gccFile.IsAbsolute() || !wxFileExists(gcc))
    {
        error = wxT("gcc.exe was not found");
        return false;
    }

    bin = gccFile.GetPath();
    gxx = bin + wxT("\\g++.exe");
    make = bin + wxT("\\mingw32-make.exe");

    if (!wxFileExists(gxx) || !wxFileExists(make))
    {
        error = wxT("g++.exe or mingw32-make.exe is not beside gcc.exe");
        return false;
    }

    return true;
}

WinCMakeRunResult RunCMake(
    wxWindow* parent,
    const wxString& operation,
    const wxArrayString& args,
    const wxString& compilerBin,
    const wxString& summary,
    const wxString& explanation,
    const wxString& confirmLabel,
    const wxString& pkgConfigLibDir = wxEmptyString,
    bool clearCMakeInstallPrefixFromEnv = false,
    bool gdalIsolateToolchain = false)
{
    WinCMakeRunResult result;
    result.operation = operation;

    const WinCMakeProbe probe = ProbeWinCMake();

    if (probe.access != WinCMakeWorks)
    {
        result.output = wxT("cmake unavailable");
        return result;
    }

    if (!confirmLabel.empty() && !ConfirmAction(parent, explanation, confirmLabel))
        return result;

    wxArrayString command;
    command.Add(probe.executable);

    for (size_t i = 0; i < args.GetCount(); ++i)
        command.Add(args[i]);

    WinCMakeRunDialog dlg(parent, summary);

    if (!dlg.Start(
            command,
            compilerBin,
            pkgConfigLibDir,
            clearCMakeInstallPrefixFromEnv,
            gdalIsolateToolchain))
    {
        result.output = dlg.OutputTail();
        return result;
    }

    dlg.ShowModal();

    result.launched = true;
    result.cancelled = dlg.Cancelled();
    result.exitCode = dlg.ExitCode();
    result.success = result.launched && !result.cancelled && result.exitCode == 0;

    const wxString fullOutput = dlg.FullOutput();
    wxString logPath;

    if (WriteOgreNextCMakeLog(
            CMakeBuildDirectory(command),
            operation,
            fullOutput,
            logPath))
    {
        if (!result.success)
        {
            result.output = SummarizeCMakeFailure(fullOutput);

            if (!logPath.empty())
            {
                result.output +=
                    _("\n\nFull CMake output was saved to:\n")
                    + logPath;
            }
        }
        else
        {
            result.output = dlg.OutputTail();
        }
    }
    else if (!result.success
        && (operation == wxT("configure") || operation == wxT("build")))
    {
        result.output = SummarizeCMakeFailure(fullOutput);
    }
    else
    {
        result.output = dlg.OutputTail();
    }

    return result;
}

struct ExpectedEntry
{
    const wxChar* relative;
    bool directory;
};

const ExpectedEntry kOgreNextDepsFiles[] =
{
{ wxT("include/FreeImage.h"), false },
{ wxT("include/SDL2/SDL.h"), false },
{ wxT("bin/Release/SDL2.dll"), false }
};

const ExpectedEntry kOgreNextEngineFiles[] =
{
{ wxT("include/OGRE/OgreRoot.h"), false },
{ wxT("include/OGRE/Hlms/Unlit/OgreHlmsUnlit.h"), false },
{ wxT("include/OGRE/Hlms/Pbs/OgreHlmsPbs.h"), false },
{ wxT("lib/Release/libOgreMain.dll.a"), false },
{ wxT("lib/Release/libOgreHlmsPbs.dll.a"), false },
{ wxT("lib/Release/libOgreHlmsUnlit.dll.a"), false },
{ wxT("bin/Release/OgreMain.dll"), false },
{ wxT("bin/Release/RenderSystem_Direct3D11.dll"), false },
{ wxT("bin/Release/RenderSystem_GL3Plus.dll"), false },
{ wxT("bin/Release/Plugin_ParticleFX.dll"), false },
{ wxT("Media/Hlms/Unlit"), true },
{ wxT("Media/Hlms/Pbs"), true },
{ wxT("Media/materials/textures"), true }
};



enum OgreNextCacheState
{
    OgreNextCacheMissing = 0,
    OgreNextCacheMatches = 1,
    OgreNextCachePrefixWrong = 2,
    OgreNextCacheDiffers = 3
};

struct OgreNextTree
{
    bool engine;
    wxString source;
    wxString build;
    wxString install;
    wxString dependencies;

    OgreNextTree()
        : engine(false)
    {}
};

bool CacheValue(
    const wxString& cachePath,
    const wxString& name,
    wxString& value)
{
    wxTextFile file;

    if (!file.Open(cachePath))
        return false;

    const wxString prefix = name + wxT(":");

    for (size_t i = 0; i < file.GetLineCount(); ++i)
    {
        const wxString line = file.GetLine(i);

        if (!line.StartsWith(prefix))
            continue;

        const int eq = line.Find(wxT('='));

        if (eq == wxNOT_FOUND)
            return false;

        value = line.Mid(eq + 1);
        value.Trim(true).Trim(false);
        return true;
    }

    return false;
}

bool RemoveTreeDirectory(const wxString& path, wxString& error)
{
    if (!wxDirExists(path))
        return true;

    if (wxFileName::Rmdir(path, wxPATH_RMDIR_RECURSIVE))
        return true;

    error =
        _("Could not remove the directory:\n")
        + path;

    return false;
}

bool ResolveOgreNextTree(
    const wxString& projectId,
    OgreNextTree& tree,
    wxString& error)
{
    if (projectId == wxT("ogre-next-deps"))
        tree.engine = false;
    else if (projectId == wxT("ogre-next"))
        tree.engine = true;
    else
    {
        error = wxT("unknown project");
        return false;
    }

    const wxString root = CodeBlocksRoot();

    if (root.empty())
    {
        error = wxT("LOCALAPPDATA is empty");
    return false;
    }

    const wxString depsSource =
        root + wxFILE_SEP_PATH + wxT("ogre-next-deps-source-3.0.0");

    const wxString depsBuild =
        depsSource + wxFILE_SEP_PATH + wxT("build-codeblocks");

    const wxString depsInstall =
        depsBuild + wxFILE_SEP_PATH + wxT("ogredeps");

    if (tree.engine)
    {
        tree.source =
            root + wxFILE_SEP_PATH + wxT("ogre-next-source-3.0.0");

        tree.build =
            tree.source + wxFILE_SEP_PATH + wxT("build-codeblocks");

        tree.install =
            root + wxFILE_SEP_PATH + wxT("ogre-next-3.0.0");

        tree.dependencies = depsInstall;
    }
    else
    {
        tree.source = depsSource;
        tree.build = depsBuild;
        tree.install = depsInstall;
    }

    return true;
}

bool FilesPresent(
    const wxString& root,
    const ExpectedEntry* entries,
    size_t count,
    wxString& error)
{
    for (size_t i = 0; i < count; ++i)
    {
        const wxString path =
            root + wxFILE_SEP_PATH + entries[i].relative;

        const bool present =
            entries[i].directory
                ? wxDirExists(path)
                : wxFileExists(path);

        if (!present)
        {
            error =
                wxString(wxT("installed file was not found: "))
                + entries[i].relative;

            return false;
        }
    }

    return true;
}


bool OgreNextFilesPresent(
    const OgreNextTree& tree,
    wxString& error)
{
    if (tree.engine)
    {
        return FilesPresent(
            tree.install,
            kOgreNextEngineFiles,
            sizeof(kOgreNextEngineFiles) / sizeof(kOgreNextEngineFiles[0]),
            error);
    }

    return FilesPresent(
        tree.install,
        kOgreNextDepsFiles,
        sizeof(kOgreNextDepsFiles) / sizeof(kOgreNextDepsFiles[0]),
        error);
}


OgreNextCacheState ReadOgreNextCache(
    const OgreNextTree& tree,
    wxString& error)
{
    const wxString cachePath =
        tree.build
        + wxFILE_SEP_PATH
        + wxT("CMakeCache.txt");

    if (!wxFileExists(cachePath))
    {
        error = wxT("CMakeCache.txt was not found");
        return OgreNextCacheMissing;
    }

    wxString prefix;

    if (!CacheValue(cachePath, wxT("CMAKE_INSTALL_PREFIX"), prefix)
        || !SamePath(prefix, tree.install))
    {
        error =
            tree.engine
                ? wxT("CMAKE_INSTALL_PREFIX does not match the pinned install directory")
                : wxT("CMAKE_INSTALL_PREFIX is not the dependency SDK");

        return OgreNextCachePrefixWrong;
    }

    wxString buildType;

    if (!CacheValue(cachePath, wxT("CMAKE_BUILD_TYPE"), buildType)
        || buildType != wxT("Release"))
    {
        error = wxT("CMAKE_BUILD_TYPE is not Release");
        return OgreNextCacheDiffers;
    }

    if (tree.engine)
    {
        wxString dependencies;

        if (!CacheValue(cachePath, wxT("OGRE_DEPENDENCIES_DIR"), dependencies)
            || !SamePath(dependencies, tree.dependencies))
        {
            error = wxT("OGRE_DEPENDENCIES_DIR does not match the dependency SDK");
            return OgreNextCacheDiffers;
        }

        wxString samples;
        wxString tests;

        if (!CacheValue(cachePath, wxT("OGRE_BUILD_SAMPLES2"), samples)
            || samples != wxT("OFF")
            || !CacheValue(cachePath, wxT("OGRE_BUILD_TESTS"), tests)
            || tests != wxT("OFF"))
        {
            error = wxT("samples or tests are not off");
            return OgreNextCacheDiffers;
        }
    }

    return OgreNextCacheMatches;
}

wxArrayString OgreNextConfigureArguments(
    const OgreNextTree& tree,
    const wxString& gcc,
    const wxString& gxx,
    const wxString& make,
    const wxString& windres)
{
    wxArrayString args;

    args.Add(wxT("-S"));
    args.Add(CMakeArgumentPath(tree.source));
    args.Add(wxT("-B"));
    args.Add(CMakeArgumentPath(tree.build));
    args.Add(wxT("-DCMAKE_BUILD_TYPE=Release"));
    args.Add(wxT("-G"));
    args.Add(wxT("MinGW Makefiles"));
    args.Add(wxT("-DCMAKE_C_COMPILER=") + CMakeArgumentPath(gcc));
    args.Add(wxT("-DCMAKE_CXX_COMPILER=") + CMakeArgumentPath(gxx));
    args.Add(wxT("-DCMAKE_MAKE_PROGRAM=") + CMakeArgumentPath(make));
    args.Add(wxT("-DCMAKE_RC_COMPILER=") + CMakeArgumentPath(windres));

    // The dependency project writes <build>/ogredeps only while the
    // prefix is still CMake's default. Do not pass CMAKE_INSTALL_PREFIX.
    if (tree.engine)
    {
        args.Add(wxT("-DCMAKE_INSTALL_PREFIX=") + CMakeArgumentPath(tree.install));
        args.Add(wxT("-DOGRE_DEPENDENCIES_DIR=") + CMakeArgumentPath(tree.dependencies));
        args.Add(wxT("-DOGRE_BUILD_SAMPLES2=OFF"));
        args.Add(wxT("-DOGRE_BUILD_TESTS=OFF"));
    }
    else
    {
        // MinGW Code::Blocks: skip optional deps that need Python, MSVC, or
        // prebuilt vendor SDKs. The wizard file list matches this set.
        args.Add(wxT("-DOGREDEPS_BUILD_SHADERC=OFF"));
        args.Add(wxT("-DOGREDEPS_BUILD_AMD_QBS=OFF"));
        args.Add(wxT("-DOGREDEPS_BUILD_AMD_AGS=OFF"));
        args.Add(wxT("-DOGREDEPS_BUILD_NVIDIA_NVAPI=OFF"));
        args.Add(wxT("-DOGREDEPS_BUILD_OPENVR=OFF"));
    }

    return args;
}

wxString OgreNextConfigureDescription(const OgreNextTree& tree)
{
    wxString text =
        tree.engine
            ? _("CMake is configuring OGRE-Next.\n\n")
            : _("CMake is configuring the OGRE-Next dependencies.\n\n");

    text +=
        _("Source:\n")
        + tree.source
        + _("\n\nBuild:\n")
        + tree.build
        + _("\n\nInstall:\n")
        + tree.install;

    if (tree.engine)
    {
        text +=
            _("\n\nDependencies:\n")
            + tree.dependencies
            + _("\n\nSamples and tests are off. "
                "The install prefix is fixed now.");
    }
    else
    {
        text +=
            _("\n\nThe dependency project selects this install "
              "directory itself. Code::Blocks does not pass "
              "CMAKE_INSTALL_PREFIX.");
    }

    text += _("\n\nThere is no progress percentage.");

    return text;
}


} // endnamespace

WinCMakeProbe ProbeWinCMake()
{
    WinCMakeProbe probe;

    ConfigManager* cfg = Manager::Get()->GetConfigManager(wxT("scripts"));
    const wxString saved =
        cfg ? cfg->Read(kSavedExecutableKey, wxEmptyString) : wxString();

    wxString candidate;

    if (!saved.empty())
    {
        if (wxFileExists(saved))
            candidate = saved;
        else
            probe.savedPathMissing = true;
    }

    if (candidate.empty())
    {
        const wxString installed = ProgramFilesCMake();

        if (!installed.empty() && wxFileExists(installed))
            candidate = installed;
    }

    if (candidate.empty())
        return probe;

    probe.executable = candidate;
    ApplyVersion(probe);
    return probe;
}

WinCMakeProbe ProbeWinCMakePath(const wxString& executable)
{
    WinCMakeProbe probe;
    probe.executable = executable;

    if (executable.empty() || !wxFileExists(executable))
    {
        probe.errorOutput = wxT("file not found");
        return probe;
    }

    ApplyVersion(probe);
    return probe;
}

wxString FormatWinCMakeProbe(const WinCMakeProbe& probe)
{
    const wxString access =
        probe.access == WinCMakeWorks
            ? wxT("works")
            : (probe.access == WinCMakePresentUnusable
                   ? wxT("present_unusable")
                   : wxT("not_present"));

    return wxString::Format(
        wxT("access=%s\n"
            "executable=%s\n"
            "version_exit=%ld\n"
            "version=%s\n"
            "saved_missing=%d\n"
            "error=%s"),
        access,
        probe.executable,
        probe.versionExit,
        FirstLine(probe.versionOutput),
        probe.savedPathMissing ? 1 : 0,
        FirstLine(probe.errorOutput));
}

WinCMakePaths ResolveWinCMakePaths(
    const wxString& sourceLeaf,
    const wxString& installLeaf)
{
    WinCMakePaths paths;

    if (!LeafNameOk(sourceLeaf))
    {
        paths.errorOutput = wxT("invalid source leaf");
        return paths;
    }

    if (!LeafNameOk(installLeaf))
    {
        paths.errorOutput = wxT("invalid install leaf");
        return paths;
    }

    paths.root = CodeBlocksRoot();

    if (paths.root.empty())
    {
        paths.errorOutput = wxT("LOCALAPPDATA is empty");
        return paths;
    }

    wxString forbidden;

    if (ForbiddenLocation(paths.root, forbidden))
    {
        paths.errorOutput = forbidden;
        return paths;
    }

    if (!wxDirExists(paths.root))
    {
        wxFileName root = wxFileName::DirName(paths.root);

        if (!root.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL))
        {
            paths.errorOutput = wxT("could not create the Code::Blocks directory");
            return paths;
        }
    }

    paths.source = paths.root + wxT("\\") + sourceLeaf;
    paths.build = paths.source + wxT("\\build-codeblocks");
    paths.install = paths.root + wxT("\\") + installLeaf;

    if (SamePath(paths.source, paths.install)
        || SamePath(paths.build, paths.install))
    {
        paths.errorOutput = wxT("resolved paths overlap");
        return paths;
    }

    paths.valid = true;
    return paths;
}

wxString FormatWinCMakePaths(const WinCMakePaths& paths)
{
    return wxString::Format(
        wxT("valid=%d\n"
            "root=%s\n"
            "source=%s\n"
            "build=%s\n"
            "install=%s\n"
            "error=%s"),
        paths.valid ? 1 : 0,
        paths.root,
        paths.source,
        paths.build,
        paths.install,
        paths.errorOutput);
}

WinCMakeRunResult ConfigureWinCMake(
    wxWindow* parent,
    const wxString& compilerId,
    const wxString& sourceInput,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& buildType,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("configure");

    wxString source;
    wxString build;
    wxString install;
    wxString error;

    if (!ValidateConfigureInputs(
            sourceInput,
            buildInput,
            installInput,
            buildType,
            source,
            build,
            install,
            error))
    {
        result.output = error;
        return result;
    }

    wxString gcc;
    wxString gxx;
    wxString make;
    wxString bin;

    if (!MingwTools(compilerId, gcc, gxx, make, bin, error))
    {
        result.output = error;
        return result;
    }

    wxArrayString args;
    args.Add(wxT("-S"));
    args.Add(source);
    args.Add(wxT("-B"));
    args.Add(build);
    args.Add(wxT("-G"));
    args.Add(wxT("MinGW Makefiles"));
    args.Add(wxT("-DCMAKE_BUILD_TYPE=") + buildType);
    args.Add(wxT("-DCMAKE_INSTALL_PREFIX=") + install);
    args.Add(wxT("-DCMAKE_C_COMPILER=") + gcc);
    args.Add(wxT("-DCMAKE_CXX_COMPILER=") + gxx);
    args.Add(wxT("-DCMAKE_MAKE_PROGRAM=") + make);
    args.Add(wxT("-DFLTK_BUILD_SHARED_LIBS=OFF"));
    args.Add(wxT("-DFLTK_BUILD_TEST=OFF"));
    args.Add(wxT("-DFLTK_BUILD_FLUID=OFF"));
    args.Add(wxT("-DFLTK_BUILD_EXAMPLES=OFF"));
    args.Add(wxT("-DFLTK_BUILD_FLTK_OPTIONS=OFF"));
    args.Add(wxT("-DFLTK_BUILD_FORMS=OFF"));
    args.Add(wxT("-DFLTK_BUILD_GL=OFF"));

    const wxString summary = wxString::Format(
        _("CMake is configuring FLTK.\n\nSource:\n%s\n\nBuild:\n%s\n\nInstall:\n%s"),
        source,
        build,
        install);

    result = RunCMake(
        parent,
        wxT("configure"),
        args,
        bin,
        summary,
        explanation,
        confirmLabel);

    if (!result.success)
        return result;

    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (cache.empty()
        || !CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install)
        || !CacheVariableIsPath(cache, wxT("CMAKE_C_COMPILER"), gcc))
    {
        result.success = false;
        result.output = wxT("CMake finished, but the cache does not record this install prefix and gcc");
    }

    return result;
}

WinCMakeRunResult BuildWinCMake(
    wxWindow* parent,
    const wxString& buildInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("build");

    wxString build;
    wxString error;

    if (!ValidateBuildDirectory(buildInput, build, error))
    {
        result.output = error;
        return result;
    }

    const int jobs = BoundedJobCount();
    wxArrayString args;
    args.Add(wxT("--build"));
    args.Add(build);
    args.Add(wxT("--parallel"));
    args.Add(wxString::Format(wxT("%d"), jobs));

    const wxString summary = wxString::Format(
        _("CMake is building FLTK.\n\nBuild:\n%s\n\nParallel jobs: %d"),
        build,
        jobs);

    result = RunCMake(
        parent,
        wxT("build"),
        args,
        wxEmptyString,
        summary,
        explanation,
        confirmLabel);

    if (!result.success)
        return result;

    if (!wxFileExists(build + wxT("\\lib\\libfltk.a")))
    {
        result.success = false;
        result.output = wxT("CMake finished, but lib/libfltk.a was not found");
    }

    return result;
}

WinCMakeRunResult InstallWinCMake(
    wxWindow* parent,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("install");

    wxString build;
    wxString install;
    wxString error;

    if (!ValidateBuildDirectory(buildInput, build, error)
        || !NormaliseAbsoluteDirectory(installInput, install))
    {
        result.output = error.empty() ? wxString(wxT("install directory is not absolute")) : error;
        return result;
    }

    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (!CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install))
    {
        result.output = wxT("install directory is not the prefix fixed at configure time");
        return result;
    }

    wxArrayString args;
    args.Add(wxT("--install"));
    args.Add(build);

    const wxString summary = wxString::Format(
        _("CMake is installing FLTK.\n\nBuild:\n%s\n\nInstall:\n%s"),
        build,
        install);

    result = RunCMake(
        parent,
        wxT("install"),
        args,
        wxEmptyString,
        summary,
        explanation,
        confirmLabel);

    if (!result.success)
        return result;

    if (!InstalledContract(install, error))
    {
        result.success = false;
        result.output = error;
    }

    return result;
}

namespace
{

wxString JoinUnder(const wxString& root, const wxString& relative)
{
    wxString path = root;

    if (!path.EndsWith(wxT("\\")) && !path.EndsWith(wxT("/")))
        path += wxT("\\");

    wxString rest = relative;
    rest.Replace(wxT("/"), wxT("\\"));
    return path + rest;
}

bool FirstExistingFile(
    const wxString& root,
    const wxChar* const* relatives,
    wxString& found)
{
    for (size_t i = 0; relatives[i] != nullptr; ++i)
    {
        const wxString path = JoinUnder(root, relatives[i]);

        if (wxFileExists(path))
        {
            found = path;
            return true;
        }
    }

    return false;
}

bool CacheVariableEquals(
    const wxString& cache,
    const wxString& name,
    const wxString& expected)
{
    wxString remaining = cache;
    const wxString prefix = name + wxT(":");

    while (!remaining.empty())
    {
        wxString line = remaining.BeforeFirst(wxT('\n'));
        remaining = remaining.AfterFirst(wxT('\n'));

        if (line.EndsWith(wxT("\r")))
            line.RemoveLast();

        if (!line.StartsWith(prefix))
            continue;

        const int equals = line.Find(wxT('='));

        if (equals == wxNOT_FOUND)
            continue;

        wxString value = line.Mid(equals + 1);
        value.Trim(true).Trim(false);
        return value == expected;
    }

    return false;
}

// A CMakeLists.txt newer than CMakeCache.txt means configure has not seen
// the current source, including a compatibility patch applied after the
// last configure.
bool ListsNewerThanCache(const wxString& build)
{
    const wxString listsPath = ParentDirectory(build) + wxT("\\CMakeLists.txt");
    const wxString cachePath = build + wxT("\\CMakeCache.txt");

    if (!wxFileExists(listsPath) || !wxFileExists(cachePath))
        return false;

    const wxDateTime listsTime = wxFileName(listsPath).GetModificationTime();
    const wxDateTime cacheTime = wxFileName(cachePath).GetModificationTime();

    if (!listsTime.IsValid() || !cacheTime.IsValid())
        return false;

    return listsTime > cacheTime;
}

bool GeneratedMakefile(const wxString& build)
{
    return wxFileExists(build + wxT("\\Makefile"));
}

bool ParseCMakeDefinition(const wxString& line, wxString& name, wxString& value)
{
    if (!line.StartsWith(wxT("-D")))
        return false;

    const int equals = line.Find(wxT('='));

    if (equals <= 2)
        return false;

    name = line.Mid(2, equals - 2);
    value = line.Mid(equals + 1);

    if (name.empty() || value.empty() || value.Contains(wxT(" ")) || value.Contains(wxT("\t")))
        return false;

    for (size_t i = 0; i < name.length(); ++i)
    {
        const wxChar c = name[i];
        const bool ok = (c >= wxT('A') && c <= wxT('Z'))
            || (c >= wxT('a') && c <= wxT('z'))
            || (c >= wxT('0') && c <= wxT('9'))
            || c == wxT('_');

        if (!ok)
            return false;
    }

    return true;
}

// The Windows OGRE options file lives with the patches. Each -D line is
// configuration passed to CMake. A cache is current only when it records
// every one of those values.
bool LoadOgreWinOptions(wxArrayString& arguments, wxString& error)
{
    arguments.Clear();

    wxFileName file = wxFileName::DirName(ConfigManager::GetFolder(sdDataGlobal));
    file.AppendDir(wxT("templates"));
    file.AppendDir(wxT("wizard"));
    file.AppendDir(wxT("patches"));
    file.SetFullName(wxT("ogre-14.6.3-win.options"));
    const wxString path = file.GetFullPath();

    if (!wxFileExists(path))
    {
        error = wxT("Windows OGRE options file was not found: ") + path;
        return false;
    }

    const wxString text = ReadFile(path);

    if (text.empty())
    {
        error = wxT("Windows OGRE options file is empty: ") + path;
        return false;
    }

    wxString remaining = text;
    int lineNo = 0;

    while (!remaining.empty())
    {
        wxString line = remaining.BeforeFirst(wxT('\n'));
        remaining = remaining.AfterFirst(wxT('\n'));
        ++lineNo;

        if (line.EndsWith(wxT("\r")))
            line.RemoveLast();

        line.Trim(true).Trim(false);

        if (line.empty() || line.StartsWith(wxT("#")))
            continue;

        wxString name;
        wxString value;

        if (!ParseCMakeDefinition(line, name, value))
        {
            error = wxString::Format(
                wxT("Windows OGRE options file %s:%d is not a -DNAME=VALUE option"),
                path,
                lineNo);
            return false;
        }

        for (size_t i = 0; i < arguments.GetCount(); ++i)
        {
            wxString existingName;
            wxString existingValue;

            if (ParseCMakeDefinition(arguments[i], existingName, existingValue) && existingName == name)
            {
                error = wxString::Format(wxT("Windows OGRE options file repeats %s"), name);
                return false;
            }
        }

        arguments.Add(line);
    }

    if (arguments.empty())
    {
        error = wxT("Windows OGRE options file contains no options: ") + path;
        return false;
    }

    return true;
}

bool CacheRecordsOptions(const wxString& cache, const wxArrayString& arguments)
{
    for (size_t i = 0; i < arguments.GetCount(); ++i)
    {
        wxString name;
        wxString value;

        if (!ParseCMakeDefinition(arguments[i], name, value)
            || !CacheVariableEquals(cache, name, value))
            return false;
    }

    return true;
}

bool FindOnPath(const wxString& fileName, wxString& found)
{
    wxString path;

    if (!wxGetEnv(wxT("PATH"), &path) || path.empty())
        return false;

    const wxArrayString dirs = wxSplit(path, wxT(';'));

    for (size_t i = 0; i < dirs.GetCount(); ++i)
    {
        wxString dir = dirs[i];
        dir.Trim(true).Trim(false);

        if (dir.empty())
            continue;

        const wxString candidate = JoinUnder(dir, fileName);

        if (wxFileExists(candidate))
        {
            found = candidate;
            return true;
        }
    }

    return false;
}

bool ToolRuns(const wxString& executable)
{
    long exitCode = -1;
    wxString output;
    wxString error;
    return RunVersion(executable, exitCode, output, error) && exitCode == 0;
}

struct OgreLayout
{
    bool valid;
    wxString pluginDir;
    wxString libDir;
    wxString runtimeDir;
    wxString media;
    wxString cmake;
    wxString header;
    wxString ogreMainDll;
    wxString error;

    OgreLayout()
        : valid(false)
    {}
};

OgreLayout InspectOgreTree(const wxString& root, bool installedContract)
{
    OgreLayout layout;

    wxString normalised;

    if (!NormaliseAbsoluteDirectory(root, normalised))
    {
        layout.error = wxT("directory is not absolute");
        return layout;
    }

    static const wxChar* pluginFiles[] = {
        wxT("bin\\RenderSystem_GL.dll"),
        wxT("bin\\Release\\RenderSystem_GL.dll"),
        wxT("lib\\OGRE\\RenderSystem_GL.dll"),
        wxT("lib\\Release\\RenderSystem_GL.dll"),
        wxT("lib\\RenderSystem_GL.dll"),
        nullptr
    };

    static const wxChar* importLibs[] = {
        wxT("lib\\libOgreMain.dll.a"),
        wxT("lib\\Release\\libOgreMain.dll.a"),
        wxT("lib\\OGRE\\libOgreMain.dll.a"),
        nullptr
    };

    static const wxChar* runtimeDlls[] = {
        wxT("bin\\OgreMain.dll"),
        wxT("bin\\Release\\OgreMain.dll"),
        wxT("lib\\OGRE\\OgreMain.dll"),
        wxT("lib\\Release\\OgreMain.dll"),
        wxT("lib\\OgreMain.dll"),
        nullptr
    };

    wxString pluginFile;

    if (!FirstExistingFile(normalised, pluginFiles, pluginFile))
    {
        layout.error = wxT("RenderSystem_GL.dll was not found");
        return layout;
    }

    layout.pluginDir = wxFileName(pluginFile).GetPath();

    wxString importLib;

    if (FirstExistingFile(normalised, importLibs, importLib))
        layout.libDir = wxFileName(importLib).GetPath();

    wxString runtime;

    if (FirstExistingFile(normalised, runtimeDlls, runtime))
    {
        layout.ogreMainDll = runtime;
        layout.runtimeDir = wxFileName(runtime).GetPath();
    }
    else if (wxFileExists(JoinUnder(layout.pluginDir, wxT("OgreMain.dll"))))
    {
        layout.ogreMainDll = JoinUnder(layout.pluginDir, wxT("OgreMain.dll"));
        layout.runtimeDir = layout.pluginDir;
    }

    if (!installedContract)
    {
        layout.valid = true;
        return layout;
    }

    static const wxChar* headers[] = {
        wxT("include\\OGRE\\Ogre.h"),
        nullptr
    };

    static const wxChar* mediaFiles[] = {
        wxT("Media\\models\\ogrehead.mesh"),
        nullptr
    };

    static const wxChar* cmakeFiles[] = {
        wxT("CMake\\OGREConfig.cmake"),
        wxT("lib\\cmake\\OGRE\\OGREConfig.cmake"),
        wxT("cmake\\OGREConfig.cmake"),
        nullptr
    };

    if (!FirstExistingFile(normalised, headers, layout.header))
    {
        layout.error = wxT("include/OGRE/Ogre.h was not found");
        return layout;
    }

    wxString mediaFile;

    if (!FirstExistingFile(normalised, mediaFiles, mediaFile))
    {
        layout.error = wxT("Media/models/ogrehead.mesh was not found");
        return layout;
    }

    wxFileName mediaDir = wxFileName::DirName(wxFileName(mediaFile).GetPath());
    mediaDir.RemoveLastDir();
    layout.media = StripTrailingSlash(mediaDir.GetFullPath());

    if (!FirstExistingFile(normalised, cmakeFiles, layout.cmake))
    {
        layout.error = wxT("OGREConfig.cmake was not found");
        return layout;
    }

    if (layout.libDir.empty())
    {
        layout.error = wxT("libOgreMain.dll.a was not found");
        return layout;
    }

    if (layout.ogreMainDll.empty())
    {
        layout.error = wxT("OgreMain.dll was not found");
        return layout;
    }

    static const wxChar* toolNames[] = {
        wxT("SampleBrowser.exe"),
        wxT("OgreAssimpConverter.exe"),
        wxT("OgreMeshUpgrader.exe"),
        wxT("OgreXMLConverter.exe"),
        wxT("VRMLConverter.exe"),
        nullptr
    };

    for (size_t i = 0; toolNames[i] != nullptr; ++i)
    {
        const wxString inBin = JoinUnder(normalised, wxString(wxT("bin\\")) + toolNames[i]);
        const wxString inRelease = JoinUnder(normalised, wxString(wxT("bin\\Release\\")) + toolNames[i]);

        if (!wxFileExists(inBin) && !wxFileExists(inRelease))
        {
            layout.error = wxString(toolNames[i]) + wxT(" was not found");
            return layout;
        }
    }

    layout.valid = true;
    return layout;
}

wxString FormatOgreLayout(const OgreLayout& layout)
{
    return wxString::Format(
        wxT("valid=%d\n"
            "plugin=%s\n"
            "lib=%s\n"
            "runtime=%s\n"
            "media=%s\n"
            "cmake=%s\n"
            "header=%s\n"
            "ogremain_dll=%s\n"
            "error=%s"),
        layout.valid ? 1 : 0,
        layout.pluginDir,
        layout.libDir,
        layout.runtimeDir,
        layout.media,
        layout.cmake,
        layout.header,
        layout.ogreMainDll,
        layout.error);
}

bool AdoptMingwCMake(const wxString& bin)
{
    const WinCMakeProbe current = ProbeWinCMake();

    if (current.access == WinCMakeWorks)
        return true;

    const wxString candidate = JoinUnder(bin, wxT("cmake.exe"));

    if (!wxFileExists(candidate))
        return false;

    const WinCMakeProbe probe = ProbeWinCMakePath(candidate);

    if (probe.access != WinCMakeWorks)
        return false;

    ConfigManager* cfg = Manager::Get()->GetConfigManager(wxT("scripts"));

    if (cfg)
        cfg->Write(kSavedExecutableKey, candidate);

    return ProbeWinCMake().access == WinCMakeWorks;
}

void AppendPrefix(wxString& list, const wxString& prefix)
{
    if (prefix.empty())
        return;

    const wxArrayString parts = wxSplit(list, wxT(';'));

    for (size_t i = 0; i < parts.GetCount(); ++i)
    {
        if (SamePath(parts[i], prefix))
            return;
    }

    if (!list.empty())
        list += wxT(";");

    list += prefix;
}

wxString PrefixList(const wxString& mingwRoot, const wxArrayString& extras)
{
    wxString list = mingwRoot;

    for (size_t i = 0; i < extras.GetCount(); ++i)
        AppendPrefix(list, extras[i]);

    return list;
}

wxString PkgConfigLibDir(const wxString& mingwRoot,
                         const wxArrayString& extras)
{
    wxString list;
    wxArrayString prefixes;
    prefixes.Add(mingwRoot);

    for (size_t i = 0; i < extras.GetCount(); ++i)
        prefixes.Add(extras[i]);

    for (size_t i = 0; i < prefixes.GetCount(); ++i)
    {
        if (prefixes[i].empty())
            continue;

        const wxString dir = JoinUnder(prefixes[i], wxT("lib\\pkgconfig"));

        if (!wxDirExists(dir))
            continue;

        if (!list.empty())
            list += wxT(";");

        list += dir;
    }

    return list;
}

wxString DescribeOneTool(const wxString& compilerId, wxString& bin, wxString& mingwRoot)
{
    wxString gcc;
    wxString gxx;
    wxString make;
    wxString error;

    if (!MingwTools(compilerId, gcc, gxx, make, bin, error))
    {
        return wxString::Format(
            wxT("compiler=missing\n"
                "gcc=\n"
                "gxx=\n"
                "make=\n"
                "bin=\n"
                "cmake=missing\n"
                "cmake_exe=\n"
                "pkgconf=missing\n"
                "pkgconf_exe=\n"
                "sdl2=missing\n"
                "sdl2_prefix=\n"
                "assimp=missing\n"
                "assimp_prefix=\n"
                "imgui=missing\n"
                "imgui_dir=\n"
                "pugixml=missing\n"
                "pugixml_prefix=\n"
                "freetype=missing\n"
                "freetype_prefix=\n"
                "error=%s"),
            FirstLine(error));
    }

    mingwRoot = ParentDirectory(bin);

    wxString cmakeState = wxT("missing");
    wxString cmakeExe;

    if (AdoptMingwCMake(bin))
    {
        const WinCMakeProbe cmake = ProbeWinCMake();
        cmakeState = wxT("works");
        cmakeExe = cmake.executable;
    }

    wxString pkgconfExe;
    wxString pkgconfState = wxT("missing");

    if (wxFileExists(JoinUnder(bin, wxT("pkgconf.exe"))))
        pkgconfExe = JoinUnder(bin, wxT("pkgconf.exe"));
    else if (wxFileExists(JoinUnder(bin, wxT("pkg-config.exe"))))
        pkgconfExe = JoinUnder(bin, wxT("pkg-config.exe"));
    else if (!FindOnPath(wxT("pkgconf.exe"), pkgconfExe))
        FindOnPath(wxT("pkg-config.exe"), pkgconfExe);

    if (!pkgconfExe.empty() && ToolRuns(pkgconfExe))
        pkgconfState = wxT("works");

    wxString sdl2Prefix;
    wxString sdl2State = wxT("missing");
    const wxString localRoot = CodeBlocksRoot();

    if (wxFileExists(JoinUnder(mingwRoot, wxT("include\\SDL2\\SDL.h"))))
    {
        sdl2Prefix = mingwRoot;
        sdl2State = wxT("works");
    }
    else if (!localRoot.empty()
             && wxFileExists(JoinUnder(localRoot, wxT("sdl2\\include\\SDL2\\SDL.h"))))
    {
        sdl2Prefix = JoinUnder(localRoot, wxT("sdl2"));
        sdl2State = wxT("works");
    }

    wxString assimpPrefix;
    wxString assimpState = wxT("missing");

    if (wxFileExists(JoinUnder(mingwRoot, wxT("include\\assimp\\Importer.hpp"))))
    {
        assimpPrefix = mingwRoot;
        assimpState = wxT("works");
    }
    else if (!localRoot.empty()
             && wxFileExists(JoinUnder(localRoot, wxT("assimp\\include\\assimp\\Importer.hpp"))))
    {
        assimpPrefix = JoinUnder(localRoot, wxT("assimp"));
        assimpState = wxT("works");
    }

    wxString imguiDir;
    wxString imguiState = wxT("missing");

    if (!localRoot.empty())
    {
        const wxString candidate = JoinUnder(localRoot, wxT("imgui-source-1.92.9b"));

        if (wxFileExists(JoinUnder(candidate, wxT("imgui.h")))
            && wxFileExists(JoinUnder(candidate, wxT("imgui.cpp"))))
        {
            imguiDir = candidate;
            imguiState = wxT("works");
        }
    }

    wxString pugixmlPrefix;
    wxString pugixmlState = wxT("missing");

    if (wxFileExists(JoinUnder(mingwRoot, wxT("include\\pugixml.hpp"))))
    {
        pugixmlPrefix = mingwRoot;
        pugixmlState = wxT("works");
    }
    else if (!localRoot.empty()
             && wxFileExists(JoinUnder(localRoot, wxT("pugixml\\include\\pugixml.hpp"))))
    {
        pugixmlPrefix = JoinUnder(localRoot, wxT("pugixml"));
        pugixmlState = wxT("works");
    }

    wxString freetypePrefix;
    wxString freetypeState = wxT("missing");
    const wxChar* freetypeHeaders[] = {
        wxT("include\\ft2build.h"),
        wxT("include\\freetype2\\ft2build.h"),
        nullptr
    };

    wxString freetypeHeader;

    if (FirstExistingFile(mingwRoot, freetypeHeaders, freetypeHeader) && !freetypeHeader.empty())
    {
        freetypePrefix = mingwRoot;
        freetypeState = wxT("works");
    }
    else if (!localRoot.empty()
             && FirstExistingFile(JoinUnder(localRoot, wxT("freetype")), freetypeHeaders, freetypeHeader)
             && !freetypeHeader.empty())
    {
        freetypePrefix = JoinUnder(localRoot, wxT("freetype"));
        freetypeState = wxT("works");
    }

    return wxString::Format(
        wxT("compiler=works\n"
            "gcc=%s\n"
            "gxx=%s\n"
            "make=%s\n"
            "bin=%s\n"
            "cmake=%s\n"
            "cmake_exe=%s\n"
            "pkgconf=%s\n"
            "pkgconf_exe=%s\n"
            "sdl2=%s\n"
            "sdl2_prefix=%s\n"
            "assimp=%s\n"
            "assimp_prefix=%s\n"
            "imgui=%s\n"
            "imgui_dir=%s\n"
            "pugixml=%s\n"
            "pugixml_prefix=%s\n"
            "freetype=%s\n"
            "freetype_prefix=%s\n"
            "error="),
        gcc,
        gxx,
        make,
        bin,
        cmakeState,
        cmakeExe,
        pkgconfState,
        pkgconfExe,
        sdl2State,
        sdl2Prefix,
        assimpState,
        assimpPrefix,
        imguiState,
        imguiDir,
        pugixmlState,
        pugixmlPrefix,
        freetypeState,
        freetypePrefix);
}

} // namespace

wxString DescribeWinOgreTools(const wxString& compilerId)
{
    wxString bin;
    wxString mingwRoot;
    return DescribeOneTool(compilerId, bin, mingwRoot);
}

wxString DescribeWinOgreCache(const wxString& buildInput, const wxString& installInput)
{
    wxString build;
    wxString install;
    wxString error;
    bool ready = false;

    if (NormaliseAbsoluteDirectory(buildInput, build)
        && NormaliseAbsoluteDirectory(installInput, install))
    {
        wxArrayString optionArgs;
        wxString optionError;

        if (!LoadOgreWinOptions(optionArgs, optionError))
        {
            error = optionError;
        }
        else
        {
            const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));
            ready = !cache.empty()
                && GeneratedMakefile(build)
                && CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install)
                && CacheVariableEquals(cache, wxT("CMAKE_BUILD_TYPE"), wxT("Release"))
                && !ListsNewerThanCache(build)
                && CacheRecordsOptions(cache, optionArgs);
        }
    }
    else
    {
        error = wxT("build or install directory is not absolute");
    }

    return wxString::Format(
        wxT("ready=%d\nerror=%s"),
        ready ? 1 : 0,
        error);
}

wxString DescribeWinOgreBuilt(const wxString& build)
{
    const OgreLayout layout = InspectOgreTree(build, false);
    return FormatOgreLayout(layout);
}

wxString DescribeWinOgreLayout(const wxString& install)
{
    const OgreLayout layout = InspectOgreTree(install, true);
    return FormatOgreLayout(layout);
}

WinCMakeRunResult ConfigureWinOgre(
    wxWindow* parent,
    const wxString& compilerId,
    const wxString& sourceInput,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("configure");

    wxString source;
    wxString build;
    wxString install;
    wxString error;

    if (!ValidateConfigureInputs(
            sourceInput,
            buildInput,
            installInput,
            wxT("Release"),
            source,
            build,
            install,
            error))
    {
        result.output = error;
        return result;
    }

    wxString gcc;
    wxString gxx;
    wxString make;
    wxString bin;

    if (!MingwTools(compilerId, gcc, gxx, make, bin, error))
    {
        result.output = error;
        return result;
    }

    if (!AdoptMingwCMake(bin))
    {
        result.output = wxT("cmake unavailable");
        return result;
    }

    wxArrayString optionArgs;

    if (!LoadOgreWinOptions(optionArgs, error))
    {
        result.output = error;
        return result;
    }

    wxString ignoredBin;
    wxString mingwRoot;
    const wxString tools = DescribeOneTool(compilerId, ignoredBin, mingwRoot);
    wxString sdl2Prefix;
    wxString assimpPrefix;
    wxString pugixmlPrefix;
    wxString freetypePrefix;
    wxString imguiDir;

    {
        const wxString keys[] = {
            wxT("sdl2_prefix"),
            wxT("assimp_prefix"),
            wxT("pugixml_prefix"),
            wxT("freetype_prefix"),
            wxT("imgui_dir")
        };
        wxString* values[] = {
            &sdl2Prefix,
            &assimpPrefix,
            &pugixmlPrefix,
            &freetypePrefix,
            &imguiDir
        };

        for (size_t i = 0; i < WXSIZEOF(keys); ++i)
        {
            const int at = tools.Find(keys[i] + wxT("="));

            if (at == wxNOT_FOUND)
                continue;

            wxString value = tools.Mid(at + keys[i].Length() + 1);
            value = value.BeforeFirst(wxT('\n'));
            value.Trim(true).Trim(false);
            *values[i] = value;
        }
    }

    if (imguiDir.empty()
        || !wxFileExists(JoinUnder(imguiDir, wxT("imgui.h")))
        || !wxFileExists(JoinUnder(imguiDir, wxT("imgui.cpp"))))
    {
        result.output = wxT("Dear ImGui checkout was not found");
        return result;
    }

    if (pugixmlPrefix.empty())
    {
        result.output = wxT("pugixml was not found");
        return result;
    }

    if (freetypePrefix.empty())
    {
        result.output = wxT("FreeType was not found");
        return result;
    }

    wxArrayString prefixes;
    prefixes.Add(sdl2Prefix);
    prefixes.Add(assimpPrefix);
    prefixes.Add(pugixmlPrefix);
    prefixes.Add(freetypePrefix);

    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (!cache.empty()
        && CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install)
        && CacheVariableIsPath(cache, wxT("CMAKE_C_COMPILER"), gcc)
        && CacheVariableEquals(cache, wxT("CMAKE_BUILD_TYPE"), wxT("Release"))
        && CacheVariableIsPath(cache, wxT("IMGUI_DIR"), imguiDir)
        && !ListsNewerThanCache(build)
        && GeneratedMakefile(build)
        && CacheRecordsOptions(cache, optionArgs))
    {
        result.success = true;
        result.output = wxT("CMake cache already matches this prefix, Release, gcc, and Dear ImGui");
        return result;
    }

    wxString pathPrefix = bin;
    const int pkgAt = tools.Find(wxT("pkgconf_exe="));

    if (pkgAt != wxNOT_FOUND)
    {
        wxString pkgconfExe = tools.Mid(pkgAt + wxString(wxT("pkgconf_exe=")).Length());
        pkgconfExe = pkgconfExe.BeforeFirst(wxT('\n'));

        if (!pkgconfExe.empty())
        {
            const wxString pkgBin = wxFileName(pkgconfExe).GetPath();

            if (!pkgBin.empty() && !SamePath(pkgBin, bin))
                pathPrefix = pkgBin + wxT(";") + pathPrefix;
        }
    }

    wxArrayString args;
    args.Add(wxT("-S"));
    args.Add(source);
    args.Add(wxT("-B"));
    args.Add(build);
    args.Add(wxT("-G"));
    args.Add(wxT("MinGW Makefiles"));
    args.Add(wxT("-DCMAKE_BUILD_TYPE=Release"));
    args.Add(wxT("-DCMAKE_INSTALL_PREFIX=") + install);
    args.Add(wxT("-DCMAKE_C_COMPILER=") + gcc);
    args.Add(wxT("-DCMAKE_CXX_COMPILER=") + gxx);
    args.Add(wxT("-DCMAKE_MAKE_PROGRAM=") + make);
    args.Add(wxT("-DCMAKE_PREFIX_PATH=") + PrefixList(mingwRoot, prefixes));
    args.Add(wxT("-DIMGUI_DIR=") + imguiDir);

    for (size_t i = 0; i < optionArgs.GetCount(); ++i)
        args.Add(optionArgs[i]);

    const wxString summary = wxString::Format(
        _("CMake is configuring OGRE 14.6.3.\n\nSource:\n%s\n\nBuild:\n%s\n\nInstall:\n%s"),
        source,
        build,
        install);

    result = RunCMake(
        parent,
        wxT("configure"),
        args,
        pathPrefix,
        summary,
        explanation,
        confirmLabel,
        PkgConfigLibDir(mingwRoot, prefixes));

    if (!result.success)
        return result;

    const wxString written = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (written.empty()
        || !CacheVariableIsPath(written, wxT("CMAKE_INSTALL_PREFIX"), install)
        || !CacheVariableIsPath(written, wxT("CMAKE_C_COMPILER"), gcc)
        || !CacheVariableEquals(written, wxT("CMAKE_BUILD_TYPE"), wxT("Release"))
        || !CacheVariableIsPath(written, wxT("IMGUI_DIR"), imguiDir)
        || !CacheRecordsOptions(written, optionArgs))
    {
        result.success = false;
        result.output = wxT("CMake finished, but the cache does not record this install prefix, Release, gcc, and the Windows options");
    }

    return result;
}

WinCMakeRunResult BuildWinOgre(
    wxWindow* parent,
    const wxString& buildInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("build");

    wxString build;
    wxString error;

    if (!ValidateBuildDirectory(buildInput, build, error))
    {
        result.output = error;
        return result;
    }

    const int jobs = BoundedJobCount();
    wxArrayString args;
    args.Add(wxT("--build"));
    args.Add(build);
    args.Add(wxT("--parallel"));
    args.Add(wxString::Format(wxT("%d"), jobs));

    const wxString summary = wxString::Format(
        _("CMake is building OGRE 14.6.3.\n\nBuild:\n%s\n\nParallel jobs: %d"),
        build,
        jobs);

    result = RunCMake(
        parent,
        wxT("build"),
        args,
        wxEmptyString,
        summary,
        explanation,
        confirmLabel);

    if (!result.success)
        return result;

    const OgreLayout layout = InspectOgreTree(build, false);

    if (!layout.valid)
    {
        result.success = false;
        result.output = layout.error.empty()
            ? wxString(wxT("CMake finished, but RenderSystem_GL.dll was not found"))
            : layout.error;
    }

    return result;
}

WinCMakeRunResult InstallWinOgre(
    wxWindow* parent,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("install");

    wxString build;
    wxString install;
    wxString error;

    if (!ValidateBuildDirectory(buildInput, build, error)
        || !NormaliseAbsoluteDirectory(installInput, install))
    {
        result.output = error.empty() ? wxString(wxT("install directory is not absolute")) : error;
        return result;
    }

    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (!CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install))
    {
        result.output = wxT("install directory is not the prefix fixed at configure time");
        return result;
    }

    wxArrayString args;
    args.Add(wxT("--install"));
    args.Add(build);

    const wxString summary = wxString::Format(
        _("CMake is installing OGRE 14.6.3.\n\nBuild:\n%s\n\nInstall:\n%s"),
        build,
        install);

    result = RunCMake(
        parent,
        wxT("install"),
        args,
        wxEmptyString,
        summary,
        explanation,
        confirmLabel);

    if (!result.success)
        return result;

    const OgreLayout layout = InspectOgreTree(install, true);

    if (!layout.valid)
    {
        result.success = false;
        result.output = layout.error.empty()
            ? wxString(wxT("installed OGRE SDK contract was not found"))
            : layout.error;
    }

    return result;
}

bool Sqlite3WinCMakeAdapterDirectory(wxString& adapterDir, wxString& error)
{
    wxFileName file = wxFileName::DirName(ConfigManager::GetFolder(sdDataGlobal));
    file.AppendDir(wxT("templates"));
    file.AppendDir(wxT("wizard"));
    file.AppendDir(wxT("gdal"));
    file.AppendDir(wxT("sqlite3-cmake"));
    const wxString cmakeLists = file.GetPath() + wxT("\\CMakeLists.txt");

    if (!wxFileExists(cmakeLists))
    {
        error = wxT("SQLite CMake adapter was not found: ") + cmakeLists;
        return false;
    }

    adapterDir = file.GetPath();
    return true;
}

bool Sqlite3AmalgamationSourceOk(const wxString& source, wxString& error)
{
    static const wxChar* required[] =
    {
        wxT("sqlite3.c"),
        wxT("sqlite3.h"),
        wxT("shell.c")
    };

    for (size_t i = 0; i < WXSIZEOF(required); ++i)
    {
        if (!wxFileExists(JoinUnder(source, required[i])))
        {
            error = wxString(required[i]) + wxT(" was not found under the SQLite amalgamation directory");
            return false;
        }
    }

    return true;
}

bool DepImportLibPresent(const wxString& install, const wxString& pattern, wxString& error)
{
    wxDir lib(JoinUnder(install, wxT("lib")));
    wxString name;

    if (!lib.IsOpened() || !lib.GetFirst(&name, pattern, wxDIR_FILES))
    {
        error = wxT("lib/") + pattern + wxT(" was not found");
        return false;
    }

    return true;
}

bool LoadGdalWinOptions(wxArrayString& arguments, wxString& error)
{
    arguments.Clear();

    wxFileName file = wxFileName::DirName(ConfigManager::GetFolder(sdDataGlobal));
    file.AppendDir(wxT("templates"));
    file.AppendDir(wxT("wizard"));
    file.AppendDir(wxT("patches"));
    file.SetFullName(wxT("gdal-3.11.5-win.options"));
    const wxString path = file.GetFullPath();

    if (!wxFileExists(path))
    {
        error = wxT("Windows GDAL options file was not found: ") + path;
        return false;
    }

    const wxString text = ReadFile(path);

    if (text.empty())
    {
        error = wxT("Windows GDAL options file is empty: ") + path;
        return false;
    }

    wxString remaining = text;
    int lineNo = 0;

    while (!remaining.empty())
    {
        wxString line = remaining.BeforeFirst(wxT('\n'));
        remaining = remaining.AfterFirst(wxT('\n'));
        ++lineNo;

        if (line.EndsWith(wxT("\r")))
            line.RemoveLast();

        line.Trim(true).Trim(false);

        if (line.empty() || line.StartsWith(wxT("#")))
            continue;

        wxString name;
        wxString value;

        if (!ParseCMakeDefinition(line, name, value))
        {
            error = wxString::Format(
                wxT("Windows GDAL options file %s:%d is not a -DNAME=VALUE option"),
                path,
                lineNo);
            return false;
        }

        for (size_t i = 0; i < arguments.GetCount(); ++i)
        {
            wxString existingName;
            wxString existingValue;

            if (ParseCMakeDefinition(arguments[i], existingName, existingValue) && existingName == name)
            {
                error = wxString::Format(wxT("Windows GDAL options file repeats %s"), name);
                return false;
            }
        }

        arguments.Add(line);
    }

    if (arguments.empty())
    {
        error = wxT("Windows GDAL options file contains no options: ") + path;
        return false;
    }

    return true;
}

bool DepIdOk(const wxString& libraryId)
{
    return libraryId == wxT("sdl2")
        || libraryId == wxT("assimp")
        || libraryId == wxT("pugixml")
        || libraryId == wxT("freetype")
        || libraryId == wxT("sqlite3")
        || libraryId == wxT("proj")
        || libraryId == wxT("geos");
}

wxString DepTitle(const wxString& libraryId)
{
    if (libraryId == wxT("sdl2"))
        return _("SDL2 2.32.10");

    if (libraryId == wxT("assimp"))
        return _("Assimp 5.4.3");

    if (libraryId == wxT("pugixml"))
        return _("pugixml 1.15");

    if (libraryId == wxT("freetype"))
        return _("FreeType 2.14.3");

    if (libraryId == wxT("sqlite3"))
        return _("SQLite 3.55.0");

    if (libraryId == wxT("proj"))
        return _("PROJ 9.6.2");

    if (libraryId == wxT("geos"))
        return _("GEOS 3.14.2");

    if (libraryId == wxT("gdal"))
        return _("GDAL 3.11.5");

    return libraryId;
}

bool DepDllPresent(const wxString& install, const wxString& pattern, wxString& error)
{
    wxDir bin(JoinUnder(install, wxT("bin")));
    wxString name;

    if (!bin.IsOpened() || !bin.GetFirst(&name, pattern, wxDIR_FILES))
    {
        error = wxT("bin/") + pattern + wxT(" was not found");
        return false;
    }

    return true;
}

bool DepInstalled(const wxString& libraryId, const wxString& install, wxString& error)
{
    const wxChar* header = wxT("include\\assimp\\Importer.hpp");
    const wxChar* importLib = wxT("lib\\libassimp.dll.a");

    if (libraryId == wxT("sdl2"))
    {
        header = wxT("include\\SDL2\\SDL.h");
        importLib = wxT("lib\\libSDL2.dll.a");
    }
    else if (libraryId == wxT("pugixml"))
    {
        header = wxT("include\\pugixml.hpp");
        importLib = wxT("lib\\libpugixml.a");
    }
    else if (libraryId == wxT("freetype"))
    {
        header = wxFileExists(JoinUnder(install, wxT("include\\ft2build.h")))
            ? wxT("include\\ft2build.h")
            : wxT("include\\freetype2\\ft2build.h");
        importLib = wxT("lib\\libfreetype.dll.a");
    }
    else if (libraryId == wxT("sqlite3"))
    {
        header = wxT("include\\sqlite3.h");
        importLib = wxT("lib\\libsqlite3.dll.a");
    }
    else if (libraryId == wxT("proj"))
    {
        header = wxT("include\\proj.h");
        importLib = wxT("lib\\libproj.dll.a");
    }
    else if (libraryId == wxT("geos"))
    {
        header = wxT("include\\geos_c.h");
        importLib = wxT("lib\\libgeos_c.dll.a");
    }

    if (libraryId != wxT("geos")
        && libraryId != wxT("gdal")
        && !wxFileExists(JoinUnder(install, header)))
    {
        error = wxString(header) + wxT(" was not found");
        return false;
    }

    if (libraryId != wxT("geos")
        && libraryId != wxT("gdal")
        && !wxFileExists(JoinUnder(install, importLib)))
    {
        error = wxString(importLib) + wxT(" was not found");
        return false;
    }

    if (libraryId == wxT("pugixml"))
        return true;

    if (libraryId == wxT("sdl2"))
        return DepDllPresent(install, wxT("SDL2.dll"), error);

    if (libraryId == wxT("freetype"))
        return DepDllPresent(install, wxT("*freetype*.dll"), error);

    if (libraryId == wxT("sqlite3"))
    {
        if (!DepDllPresent(install, wxT("sqlite3.dll"), error))
            return false;

        if (!wxFileExists(JoinUnder(install, wxT("bin\\sqlite3.exe"))))
        {
            error = wxT("bin/sqlite3.exe was not found");
            return false;
        }

        return true;
    }

    if (libraryId == wxT("proj"))
    {
        if (!wxFileExists(JoinUnder(install, importLib)))
        {
            if (!DepImportLibPresent(install, wxT("libproj*.dll.a"), error))
                return false;
        }

        if (!DepDllPresent(install, wxT("libproj*.dll"), error))
            return false;

        if (!wxFileExists(JoinUnder(install, wxT("share\\proj\\proj.db"))))
        {
            error = wxT("share/proj/proj.db was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("bin\\proj.exe"))))
        {
            error = wxT("bin/proj.exe was not found");
            return false;
        }

        return true;
    }

    if (libraryId == wxT("geos"))
    {
        if (!wxFileExists(JoinUnder(install, wxT("include\\geos_c.h"))))
        {
            error = wxT("include/geos_c.h was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("include\\geos\\geom\\Geometry.h"))))
        {
            error = wxT("include/geos/geom/Geometry.h was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("include\\geos\\geom\\Polygon.h"))))
        {
            error = wxT("include/geos/geom/Polygon.h was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("include\\geos\\geom\\Point.h"))))
        {
            error = wxT("include/geos/geom/Point.h was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("lib\\libgeos_c.dll.a"))))
        {
            error = wxT("lib/libgeos_c.dll.a was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("lib\\libgeos.dll.a"))))
        {
            if (!DepImportLibPresent(install, wxT("libgeos*.dll.a"), error))
                return false;
        }

        wxString capiDllError;

        if (!DepDllPresent(install, wxT("geos_c.dll"), capiDllError)
            && !DepDllPresent(install, wxT("libgeos_c.dll"), capiDllError))
        {
            error = capiDllError;
            return false;
        }

        wxString cxxDllError;

        if (!DepDllPresent(install, wxT("geos.dll"), cxxDllError)
            && !DepDllPresent(install, wxT("libgeos.dll"), cxxDllError))
        {
            error = cxxDllError;
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("lib\\cmake\\GEOS\\geos-config.cmake"))))
        {
            error = wxT("lib/cmake/GEOS/geos-config.cmake was not found");
            return false;
        }

        return true;
    }

    if (libraryId == wxT("gdal"))
    {
        if (!wxFileExists(JoinUnder(install, wxT("include\\gdal.h"))))
        {
            error = wxT("include/gdal.h was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("include\\ogrsf_frmts.h"))))
        {
            error = wxT("include/ogrsf_frmts.h was not found");
            return false;
        }

        if (!DepImportLibPresent(install, wxT("libgdal*.dll.a"), error))
            return false;

        if (!DepDllPresent(install, wxT("libgdal*.dll"), error))
            return false;

        if (!wxFileExists(JoinUnder(install, wxT("bin\\ogrinfo.exe"))))
        {
            error = wxT("bin/ogrinfo.exe was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("bin\\ogr2ogr.exe"))))
        {
            error = wxT("bin/ogr2ogr.exe was not found");
            return false;
        }

        if (!wxFileExists(JoinUnder(install, wxT("lib\\cmake\\gdal\\GDALConfig.cmake"))))
        {
            error = wxT("lib/cmake/gdal/GDALConfig.cmake was not found");
            return false;
        }

        return true;
    }

    return DepDllPresent(install, wxT("libassimp*.dll"), error);
}

wxString GdalSqliteInstallLeaf()
{
    return wxT("sqlite-3.55.0");
}

bool GdalSqliteInstall(wxString& install, wxString& error)
{
    const wxString root = CodeBlocksRoot();

    if (root.empty())
    {
        error = wxT("LOCALAPPDATA is empty");
        return false;
    }

    install = JoinUnder(root, GdalSqliteInstallLeaf());
    return DepInstalled(wxT("sqlite3"), install, error);
}

wxString GdalProjInstallLeaf()
{
    return wxT("proj-9.6.2");
}

wxString GdalGeosInstallLeaf()
{
    return wxT("geos-3.14.2");
}

wxString GdalInstallLeaf()
{
    return wxT("gdal-3.11.5");
}

bool GdalProjInstall(wxString& install, wxString& error)
{
    const wxString root = CodeBlocksRoot();

    if (root.empty())
    {
        error = wxT("LOCALAPPDATA is empty");
        return false;
    }

    install = JoinUnder(root, GdalProjInstallLeaf());
    return DepInstalled(wxT("proj"), install, error);
}

bool GdalGeosInstall(wxString& install, wxString& error)
{
    const wxString root = CodeBlocksRoot();

    if (root.empty())
    {
        error = wxT("LOCALAPPDATA is empty");
        return false;
    }

    install = JoinUnder(root, GdalGeosInstallLeaf());
    return DepInstalled(wxT("geos"), install, error);
}

wxString IsolatedPkgConfigDir()
{
    const wxString root = CodeBlocksRoot();

    if (root.empty())
        return wxString();

    const wxString dir = JoinUnder(root, wxT("_pkgconfig"));
    wxFileName name = wxFileName::DirName(dir);

    if (!wxDirExists(dir) && !name.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL))
        return wxString();

    return dir;
}

WinCMakeRunResult ConfigureWinDep(
    wxWindow* parent,
    const wxString& compilerId,
    const wxString& libraryId,
    const wxString& sourceInput,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("configure");

    if (!DepIdOk(libraryId))
    {
        result.output = wxT("unknown library");
        return result;
    }

    wxString source;
    wxString build;
    wxString install;
    wxString error;

    if (!ValidateConfigureInputs(
            sourceInput,
            buildInput,
            installInput,
            wxT("Release"),
            source,
            build,
            install,
            error,
            libraryId))
    {
        result.output = error;
        return result;
    }

    wxString cmakeSource = source;
    wxString sqliteInstall;

    if (libraryId == wxT("sqlite3"))
    {
        if (!Sqlite3AmalgamationSourceOk(source, error))
        {
            result.output = error;
            return result;
        }

        if (!Sqlite3WinCMakeAdapterDirectory(cmakeSource, error))
        {
            result.output = error;
            return result;
        }
    }
    else if (libraryId == wxT("proj"))
    {
        if (!wxFileExists(JoinUnder(source, wxT("CMakeLists.txt"))))
        {
            result.output = wxT("PROJ CMakeLists.txt was not found in the source directory");
            return result;
        }

        if (!GdalSqliteInstall(sqliteInstall, error))
        {
            result.output = error;
            return result;
        }
    }
    else if (libraryId == wxT("geos"))
    {
        if (!wxFileExists(JoinUnder(source, wxT("CMakeLists.txt"))))
        {
            result.output = wxT("GEOS CMakeLists.txt was not found in the source directory");
            return result;
        }
    }

    wxString gcc;
    wxString gxx;
    wxString make;
    wxString bin;

    if (!MingwTools(compilerId, gcc, gxx, make, bin, error))
    {
        result.output = error;
        return result;
    }

    if (!AdoptMingwCMake(bin))
    {
        result.output = wxT("cmake unavailable");
        return result;
    }

    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (!cache.empty()
        && GeneratedMakefile(build)
        && CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install)
        && CacheVariableIsPath(cache, wxT("CMAKE_C_COMPILER"), gcc)
        && CacheVariableEquals(cache, wxT("CMAKE_BUILD_TYPE"), wxT("Release"))
        && (libraryId != wxT("pugixml")
            || CacheVariableEquals(cache, wxT("BUILD_SHARED_LIBS"), wxT("OFF")))
        && (libraryId != wxT("sqlite3")
            || CacheVariableIsPath(cache, wxT("SQLITE3_AMALGAMATION_DIR"), source))
        && (libraryId != wxT("proj")
            || (CacheVariableEquals(cache, wxT("ENABLE_TIFF"), wxT("OFF"))
                && CacheVariableEquals(cache, wxT("ENABLE_CURL"), wxT("OFF"))
                && CacheVariableEquals(cache, wxT("BUILD_PROJSYNC"), wxT("OFF"))
                && CacheVariableIsPath(
                    cache,
                    wxT("EXE_SQLITE3"),
                    JoinUnder(sqliteInstall, wxT("bin\\sqlite3.exe")))
                && CacheVariableIsPath(
                    cache,
                    wxT("SQLite3_LIBRARY"),
                    JoinUnder(sqliteInstall, wxT("lib\\libsqlite3.dll.a")))))
        && (libraryId != wxT("geos")
            || (CacheVariableEquals(cache, wxT("BUILD_SHARED_LIBS"), wxT("ON"))
                && CacheVariableEquals(cache, wxT("BUILD_TESTING"), wxT("OFF"))
                && CacheVariableEquals(cache, wxT("BUILD_BENCHMARKS"), wxT("OFF"))
                && CacheVariableEquals(cache, wxT("BUILD_DOCUMENTATION"), wxT("OFF"))))
        && !ListsNewerThanCache(build))
    {
        result.success = true;
        result.output = wxT("CMake cache already matches this prefix, Release, and gcc");
        return result;
    }

    const wxString mingwRoot = ParentDirectory(bin);
    wxString pkgDir = PkgConfigLibDir(mingwRoot, wxArrayString());

    if (pkgDir.empty())
        pkgDir = IsolatedPkgConfigDir();

    wxArrayString args;
    args.Add(wxT("-S"));
    args.Add(cmakeSource);
    args.Add(wxT("-B"));
    args.Add(build);
    args.Add(wxT("-G"));
    args.Add(wxT("MinGW Makefiles"));
    args.Add(wxT("-DCMAKE_BUILD_TYPE=Release"));
    args.Add(wxT("-DCMAKE_INSTALL_PREFIX=") + install);
    args.Add(wxT("-DCMAKE_C_COMPILER=") + gcc);
    args.Add(wxT("-DCMAKE_CXX_COMPILER=") + gxx);
    args.Add(wxT("-DCMAKE_MAKE_PROGRAM=") + make);

    wxArrayString prefixExtras;

    if (libraryId == wxT("proj"))
        prefixExtras.Add(sqliteInstall);

    args.Add(wxT("-DCMAKE_PREFIX_PATH=") + PrefixList(mingwRoot, prefixExtras));

    const wxString title = DepTitle(libraryId);

    if (libraryId == wxT("sdl2"))
    {
        args.Add(wxT("-DSDL_SHARED=ON"));
        args.Add(wxT("-DSDL_STATIC=OFF"));
        args.Add(wxT("-DSDL_TEST=OFF"));
    }
    else if (libraryId == wxT("assimp"))
    {
        args.Add(wxT("-DBUILD_SHARED_LIBS=ON"));
        args.Add(wxT("-DASSIMP_BUILD_ASSIMP_TOOLS=OFF"));
        args.Add(wxT("-DASSIMP_BUILD_TESTS=OFF"));
        args.Add(wxT("-DASSIMP_WARNINGS_AS_ERRORS=OFF"));
        args.Add(wxT("-DASSIMP_BUILD_ZLIB=ON"));
    }
    else if (libraryId == wxT("pugixml"))
    {
        // The shared target compiles scripts/pugixml_dll.rc. windres then
        // launches the preprocessor from an unquoted path, and this MinGW
        // lives under Program Files, so the command stops at the space.
        // OgreXMLConverter links the static library.
        args.Add(wxT("-DBUILD_SHARED_LIBS=OFF"));
        args.Add(wxT("-DPUGIXML_BUILD_TESTS=OFF"));
    }
    else if (libraryId == wxT("sqlite3"))
    {
        args.Add(wxT("-DSQLITE3_AMALGAMATION_DIR=") + CMakeArgumentPath(source));
    }
    else if (libraryId == wxT("proj"))
    {
        args.Add(wxT("-DSQLite3_INCLUDE_DIR=")
            + CMakeArgumentPath(JoinUnder(sqliteInstall, wxT("include"))));
        args.Add(wxT("-DSQLite3_LIBRARY=")
            + CMakeArgumentPath(JoinUnder(sqliteInstall, wxT("lib\\libsqlite3.dll.a"))));
        args.Add(wxT("-DEXE_SQLITE3=")
            + CMakeArgumentPath(JoinUnder(sqliteInstall, wxT("bin\\sqlite3.exe"))));
        args.Add(wxT("-DENABLE_TIFF=OFF"));
        args.Add(wxT("-DENABLE_CURL=OFF"));
        args.Add(wxT("-DBUILD_PROJSYNC=OFF"));
        args.Add(wxT("-DBUILD_TESTING=OFF"));
    }
    else if (libraryId == wxT("geos"))
    {
        args.Add(wxT("-DBUILD_SHARED_LIBS=ON"));
        args.Add(wxT("-DBUILD_TESTING=OFF"));
        args.Add(wxT("-DBUILD_BENCHMARKS=OFF"));
        args.Add(wxT("-DBUILD_DOCUMENTATION=OFF"));
        args.Add(wxT("-DGEOS_BUILD_DEVELOPER=OFF"));
    }
    else if (libraryId == wxT("freetype"))
    {
        args.Add(wxT("-DBUILD_SHARED_LIBS=ON"));
        args.Add(wxT("-DFT_DISABLE_ZLIB=ON"));
        args.Add(wxT("-DFT_DISABLE_BZIP2=ON"));
        args.Add(wxT("-DFT_DISABLE_PNG=ON"));
        args.Add(wxT("-DFT_DISABLE_HARFBUZZ=ON"));
        args.Add(wxT("-DFT_DISABLE_BROTLI=ON"));
    }

    const wxString summarySource = libraryId == wxT("sqlite3")
        ? source + wxT("\n\nCMake project:\n") + cmakeSource
        : source;
    const wxString summary = wxString::Format(
        _("CMake is configuring %s.\n\nSource:\n%s\n\nBuild:\n%s\n\nInstall:\n%s"),
        title,
        summarySource,
        build,
        install);

    result = RunCMake(
        parent,
        wxT("configure"),
        args,
        bin,
        summary,
        explanation,
        confirmLabel,
        pkgDir);

    if (!result.success)
        return result;

    const wxString written = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (written.empty()
        || !CacheVariableIsPath(written, wxT("CMAKE_INSTALL_PREFIX"), install)
        || !CacheVariableIsPath(written, wxT("CMAKE_C_COMPILER"), gcc)
        || !CacheVariableEquals(written, wxT("CMAKE_BUILD_TYPE"), wxT("Release"))
        || (libraryId == wxT("sqlite3")
            && !CacheVariableIsPath(written, wxT("SQLITE3_AMALGAMATION_DIR"), source))
        || (libraryId == wxT("proj")
            && (!CacheVariableEquals(written, wxT("ENABLE_TIFF"), wxT("OFF"))
                || !CacheVariableEquals(written, wxT("ENABLE_CURL"), wxT("OFF"))
                || !CacheVariableEquals(written, wxT("BUILD_PROJSYNC"), wxT("OFF"))
                || !CacheVariableIsPath(
                    written,
                    wxT("EXE_SQLITE3"),
                    JoinUnder(sqliteInstall, wxT("bin\\sqlite3.exe")))))
        || (libraryId == wxT("geos")
            && (!CacheVariableEquals(written, wxT("BUILD_SHARED_LIBS"), wxT("ON"))
                || !CacheVariableEquals(written, wxT("BUILD_TESTING"), wxT("OFF"))
                || !CacheVariableEquals(written, wxT("BUILD_BENCHMARKS"), wxT("OFF")))))
    {
        result.success = false;
        result.output = wxT("CMake finished, but the cache does not record this install prefix, Release, and gcc");
    }

    return result;
}

WinCMakeRunResult BuildWinDep(
    wxWindow* parent,
    const wxString& libraryId,
    const wxString& buildInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("build");

    if (!DepIdOk(libraryId))
    {
        result.output = wxT("unknown library");
        return result;
    }

    wxString build;
    wxString error;

    if (!ValidateBuildDirectory(buildInput, build, error))
    {
        result.output = error;
        return result;
    }

    const int jobs = BoundedJobCount();
    wxArrayString args;
    args.Add(wxT("--build"));
    args.Add(build);
    args.Add(wxT("--parallel"));
    args.Add(wxString::Format(wxT("%d"), jobs));

    const wxString title = DepTitle(libraryId);
    const wxString summary = wxString::Format(
        _("CMake is building %s.\n\nBuild:\n%s\n\nParallel jobs: %d"),
        title,
        build,
        jobs);

    return RunCMake(
        parent,
        wxT("build"),
        args,
        wxEmptyString,
        summary,
        explanation,
        confirmLabel);
}

WinCMakeRunResult InstallWinDep(
    wxWindow* parent,
    const wxString& libraryId,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("install");

    if (!DepIdOk(libraryId))
    {
        result.output = wxT("unknown library");
        return result;
    }

    wxString build;
    wxString install;
    wxString error;

    if (!ValidateBuildDirectory(buildInput, build, error)
        || !NormaliseAbsoluteDirectory(installInput, install))
    {
        result.output = error.empty() ? wxString(wxT("install directory is not absolute")) : error;
        return result;
    }

    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (!CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install))
    {
        result.output = wxT("install directory is not the prefix fixed at configure time");
        return result;
    }

    wxArrayString args;
    args.Add(wxT("--install"));
    args.Add(build);

    const wxString title = DepTitle(libraryId);
    const wxString summary = wxString::Format(
        _("CMake is installing %s.\n\nBuild:\n%s\n\nInstall:\n%s"),
        title,
        build,
        install);

    result = RunCMake(
        parent,
        wxT("install"),
        args,
        wxEmptyString,
        summary,
        explanation,
        confirmLabel);

    if (!result.success)
        return result;

    if (!DepInstalled(libraryId, install, error))
    {
        result.success = false;
        result.output = error;
    }

    return result;
}

WinCMakeRunResult ConfigureWinGdal(
    wxWindow* parent,
    const wxString& compilerId,
    const wxString& sourceInput,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("configure");

    wxString source;
    wxString build;
    wxString install;
    wxString error;

    if (!ValidateConfigureInputs(
            sourceInput,
            buildInput,
            installInput,
            wxT("Release"),
            source,
            build,
            install,
            error))
    {
        result.output = error;
        return result;
    }

    if (!wxFileExists(JoinUnder(source, wxT("CMakeLists.txt"))))
    {
        result.output = wxT("GDAL CMakeLists.txt was not found in the source directory");
        return result;
    }

    wxString sqliteInstall;
    wxString projInstall;
    wxString geosInstall;

    if (!GdalSqliteInstall(sqliteInstall, error)
        || !GdalProjInstall(projInstall, error)
        || !GdalGeosInstall(geosInstall, error))
    {
        result.output = error;
        return result;
    }

    wxString gcc;
    wxString gxx;
    wxString make;
    wxString bin;

    if (!MingwTools(compilerId, gcc, gxx, make, bin, error))
    {
        result.output = error;
        return result;
    }

    if (!AdoptMingwCMake(bin))
    {
        result.output = wxT("cmake unavailable");
        return result;
    }

    wxArrayString optionArgs;

    if (!LoadGdalWinOptions(optionArgs, error))
    {
        result.output = error;
        return result;
    }

    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (!cache.empty()
        && GeneratedMakefile(build)
        && CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install)
        && CacheVariableIsPath(cache, wxT("CMAKE_C_COMPILER"), gcc)
        && CacheVariableEquals(cache, wxT("CMAKE_BUILD_TYPE"), wxT("Release"))
        && !ListsNewerThanCache(build)
        && CacheRecordsOptions(cache, optionArgs))
    {
        result.success = true;
        result.output = wxT("CMake cache already matches this prefix, Release, gcc, and the Windows GDAL options");
        return result;
    }

    const wxString mingwRoot = ParentDirectory(bin);
    wxString pkgDir = IsolatedPkgConfigDir();
    wxString pkgConfigStub;

    if (!EnsureGdalPkgConfigStub(pkgDir, pkgConfigStub, error))
    {
        result.output = error;
        return result;
    }

    wxArrayString prefixExtras;
    prefixExtras.Add(sqliteInstall);
    prefixExtras.Add(geosInstall);
    prefixExtras.Add(projInstall);

    wxArrayString args;
    args.Add(wxT("-S"));
    args.Add(source);
    args.Add(wxT("-B"));
    args.Add(build);
    args.Add(wxT("-G"));
    args.Add(wxT("MinGW Makefiles"));
    args.Add(wxT("-DCMAKE_BUILD_TYPE=Release"));
    args.Add(wxT("-DCMAKE_INSTALL_PREFIX=") + install);
    args.Add(wxT("-DCMAKE_C_COMPILER=") + gcc);
    args.Add(wxT("-DCMAKE_CXX_COMPILER=") + gxx);
    args.Add(wxT("-DCMAKE_MAKE_PROGRAM=") + make);
    args.Add(wxT("-DCMAKE_PREFIX_PATH=") + PrefixList(mingwRoot, prefixExtras));
    args.Add(wxT("-DPROJ_DIR=") + CMakeArgumentPath(JoinUnder(projInstall, wxT("lib\\cmake\\proj"))));
    args.Add(wxT("-DGEOS_DIR=") + CMakeArgumentPath(JoinUnder(geosInstall, wxT("lib\\cmake\\GEOS"))));
    args.Add(wxT("-DSQLite3_INCLUDE_DIR=")
        + CMakeArgumentPath(JoinUnder(sqliteInstall, wxT("include"))));
    args.Add(wxT("-DSQLite3_LIBRARY=")
        + CMakeArgumentPath(JoinUnder(sqliteInstall, wxT("lib\\libsqlite3.dll.a"))));
    args.Add(wxT("-DPKG_CONFIG_EXECUTABLE=") + CMakeArgumentPath(pkgConfigStub));

    for (size_t i = 0; i < optionArgs.GetCount(); ++i)
        args.Add(optionArgs[i]);

    const wxString summary = wxString::Format(
        _("CMake is configuring GDAL 3.11.5.\n\nSource:\n%s\n\nBuild:\n%s\n\nInstall:\n%s"),
        source,
        build,
        install);

    result = RunCMake(
        parent,
        wxT("configure"),
        args,
        bin,
        summary,
        explanation,
        confirmLabel,
        pkgDir,
        false,
        true);

    if (!result.success)
        return result;

    const wxString written = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (written.empty()
        || !CacheVariableIsPath(written, wxT("CMAKE_INSTALL_PREFIX"), install)
        || !CacheVariableIsPath(written, wxT("CMAKE_C_COMPILER"), gcc)
        || !CacheVariableEquals(written, wxT("CMAKE_BUILD_TYPE"), wxT("Release"))
        || !CacheRecordsOptions(written, optionArgs))
    {
        result.success = false;
        result.output = wxT("CMake finished, but the cache does not record this install prefix, Release, gcc, and the Windows GDAL options");
    }

    return result;
}

WinCMakeRunResult BuildWinGdal(
    wxWindow* parent,
    const wxString& buildInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("build");

    wxString build;
    wxString error;

    if (!ValidateBuildDirectory(buildInput, build, error))
    {
        result.output = error;
        return result;
    }

    const int jobs = 2;
    wxArrayString args;
    args.Add(wxT("--build"));
    args.Add(build);
    args.Add(wxT("--parallel"));
    args.Add(wxString::Format(wxT("%d"), jobs));

    const wxString summary = wxString::Format(
        _("CMake is building GDAL 3.11.5.\n\nBuild:\n%s\n\nParallel jobs: %d"),
        build,
        jobs);

    wxString compilerBin;
    wxString pkgDir = IsolatedPkgConfigDir();
    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));
    wxString gcc;

    if (CacheVariablePathValue(cache, wxT("CMAKE_C_COMPILER"), gcc))
        compilerBin = ParentDirectory(gcc);

    result = RunCMake(
        parent,
        wxT("build"),
        args,
        compilerBin,
        summary,
        explanation,
        confirmLabel,
        pkgDir,
        false,
        true);

    if (!result.success)
        return result;

    bool gdalBuilt = false;
    wxDir buildDir(build);
    wxString name;

    if (buildDir.IsOpened())
    {
        if (buildDir.GetFirst(&name, wxT("libgdal*.dll"), wxDIR_FILES))
            gdalBuilt = true;
        else if (buildDir.GetFirst(&name, wxT("libgdal*.dll.a"), wxDIR_FILES))
            gdalBuilt = true;
    }

    if (!gdalBuilt)
    {
        result.success = false;
        result.output = wxT("CMake finished, but libgdal was not found in the build tree");
    }

    return result;
}

WinCMakeRunResult InstallWinGdal(
    wxWindow* parent,
    const wxString& buildInput,
    const wxString& installInput,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;
    result.operation = wxT("install");

    wxString build;
    wxString install;
    wxString error;

    if (!ValidateBuildDirectory(buildInput, build, error)
        || !NormaliseAbsoluteDirectory(installInput, install))
    {
        result.output = error.empty() ? wxString(wxT("install directory is not absolute")) : error;
        return result;
    }

    const wxString cache = ReadFile(build + wxT("\\CMakeCache.txt"));

    if (!CacheVariableIsPath(cache, wxT("CMAKE_INSTALL_PREFIX"), install))
    {
        result.output = wxT("install directory is not the prefix fixed at configure time");
        return result;
    }

    wxArrayString args;
    args.Add(wxT("--install"));
    args.Add(build);

    const wxString summary = wxString::Format(
        _("CMake is installing GDAL 3.11.5.\n\nBuild:\n%s\n\nInstall:\n%s"),
        build,
        install);

    wxString compilerBin;
    wxString pkgDir = IsolatedPkgConfigDir();
    wxString gcc;

    if (CacheVariablePathValue(cache, wxT("CMAKE_C_COMPILER"), gcc))
        compilerBin = ParentDirectory(gcc);

    result = RunCMake(
        parent,
        wxT("install"),
        args,
        compilerBin,
        summary,
        explanation,
        confirmLabel,
        pkgDir,
        false,
        true);

    if (!result.success)
        return result;

    if (!DepInstalled(wxT("gdal"), install, error))
    {
        result.success = false;
        result.output = error;
    }

    return result;
}

wxString FormatWinCMakeRun(const WinCMakeRunResult& result)
{
    return wxString::Format(
        wxT("launched=%d\n"
            "cancelled=%d\n"
            "exit=%ld\n"
            "success=%d\n"
            "operation=%s\n"
            "output=%s"),
        result.launched ? 1 : 0,
        result.cancelled ? 1 : 0,
        result.exitCode,
        result.success ? 1 : 0,
        result.operation,
        result.output);
}

WinCMakeRunResult RunWinCMakeOgreNext(
    wxWindow* parent,
    const wxString& compilerId,
    const wxString& projectId,
    const wxString& operation,
    const wxString& explanation,
    const wxString& confirmLabel)
{
    WinCMakeRunResult result;

    const bool configure = operation == wxT("configure");
    const bool build = operation == wxT("build");
    const bool install = operation == wxT("install");

    if (!configure && !build && !install)
    {
        result.output = wxT("unknown operation");
        return result;
    }

    result.operation = operation;

    OgreNextTree tree;
    wxString error;

    if (!ResolveOgreNextTree(projectId, tree, error))
    {
        result.output = error;
        return result;
    }

    if (!wxDirExists(tree.source))
    {
        result.output = wxT("source checkout is not present");
        return result;
    }

    wxString gcc;
    wxString gxx;
    wxString make;
    wxString bin;

    if (!MingwTools(compilerId, gcc, gxx, make, bin, error))
    {
        result.output = error;
        return result;
    }

    const wxString windres = bin + wxT("\\windres.exe");

    if (!wxFileExists(windres))
    {
        result.output = wxT("windres.exe is not beside gcc.exe");
        return result;
    }

    OgreNextCacheState cache = ReadOgreNextCache(tree, error);

    // Reconfiguring cannot repair a dependency prefix. The project
    // keeps a prefix that is already in the cache, and passing a new
    // one would skip the project's own ogredeps default. Configure
    // removes a stale build tree so CMake can set ogredeps again.
    if (!tree.engine && cache == OgreNextCachePrefixWrong)
    {
        if (configure)
        {
            wxString removeError;

            if (!RemoveTreeDirectory(tree.build, removeError))
            {
                result.output = removeError;
                return result;
            }

            cache = OgreNextCacheMissing;
            error.clear();
        }
        else
        {
            const wxString cachePath =
                tree.build + wxFILE_SEP_PATH + wxT("CMakeCache.txt");
            wxString cachedPrefix;
            CacheValue(cachePath, wxT("CMAKE_INSTALL_PREFIX"), cachedPrefix);

            result.output =
                _("CMAKE_INSTALL_PREFIX is not the dependency SDK; "
                  "the build directory was left unchanged.\n\n"
                  "Expected (dependency SDK):\n")
                + tree.install
                + _("\n\nIn CMakeCache.txt:\n")
                + cachedPrefix
                + _("\n\nDelete this build folder and run the wizard again:\n")
                + tree.build
                + _("\n\nThe engine install prefix (ogre-next-3.0.0) is only "
                  "for the ogre-next project, not ogre-next-deps.");

            return result;
        }
    }

    wxString filesError;
    const bool filesOk = OgreNextFilesPresent(tree, filesError);

    if (configure && cache == OgreNextCacheMatches)
    {
        result.success = true;
        result.output = wxT("configure already matches");
        return result;
    }

    if ((build || install)
        && cache == OgreNextCacheMatches
        && filesOk)
    {
        result.success = true;
        result.output =
            install
                ? wxT("install already valid")
                : wxT("build already installed");

        return result;
    }

    if ((build || install) && cache != OgreNextCacheMatches)
    {
        result.output =
            error.empty()
                ? wxString(wxT("configure does not match the pinned options"))
                : error;

        return result;
    }

    if (tree.engine && (configure || build))
    {
        OgreNextTree dependencies;

        dependencies.engine = false;
        dependencies.install = tree.dependencies;

        wxString dependencyError;

        if (!OgreNextFilesPresent(dependencies, dependencyError))
        {
            result.output = wxT("dependency SDK is not installed");
            return result;
        }
    }

    if (!ConfirmAction(parent, explanation, confirmLabel))
    {
        result.cancelled = true;
        result.output = wxT("cancelled before launch");
        return result;
    }

    if (configure)
    {
        result = RunCMake(
            parent,
            wxT("configure"),
            OgreNextConfigureArguments(tree, gcc, gxx, make, windres),
            bin,
            OgreNextConfigureDescription(tree),
            explanation,
            wxEmptyString,
            wxEmptyString,
            !tree.engine);

        if (!result.success)
            return result;

        wxString cacheError;

        if (ReadOgreNextCache(tree, cacheError) != OgreNextCacheMatches)
        {
            result.success = false;
            result.output =
                _("CMake exited successfully, but the cache does not "
                  "match the pinned options.\n\n")
                + cacheError;

            wxString logPath;

            if (WriteOgreNextCMakeLog(
                    tree.build,
                    wxT("configure-post-check"),
                    result.output,
                    logPath)
                && !logPath.empty())
            {
                result.output +=
                    _("\n\nDetails were saved to:\n")
                    + logPath;
            }

            return result;
        }

        result.success = true;
        return result;
    }

    if (build)
    {
        const int jobs = BoundedJobCount();
        wxArrayString buildArgs;
        buildArgs.Add(wxT("--build"));
        buildArgs.Add(tree.build);
        buildArgs.Add(wxT("--parallel"));
        buildArgs.Add(wxString::Format(wxT("%d"), jobs));

        return RunCMake(
            parent,
            wxT("build"),
            buildArgs,
            wxEmptyString,
            wxString::Format(
                _("CMake is building.\n\nBuild:\n%s\n\nParallel jobs: %d"),
                tree.build,
                jobs),
            explanation,
            wxEmptyString);
    }

    result.operation = wxT("install");
    wxArrayString installArgs;
    installArgs.Add(wxT("--install"));
    installArgs.Add(tree.build);

    result = RunCMake(
        parent,
        wxT("install"),
        installArgs,
        wxEmptyString,
        _("CMake is installing.\n\nBuild:\n") + tree.build + _("\n\nInstall:\n") + tree.install,
        explanation,
        wxEmptyString);

    if (!result.success)
        return result;

    if (!OgreNextFilesPresent(tree, filesError))
    {
        result.success = false;
        result.output = filesError;
        return result;
    }

    result.success = true;
    return result;
}


#endif // __WXMSW__
