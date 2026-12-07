/*
 * Private Arduino Serial Monitor helper (Windows only).
 * Not linked into Code::Blocks; deployed beside the arduino plugin.
 */

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
// Suppress local echo of typed characters and of line-submit newlines on the ConPTY stream.
constexpr DWORD kConsoleInputModeClear = ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT;
constexpr DWORD kTerminateWaitMs = 8000;

void WriteStderrLine(const wchar_t* text)
{
    if (!text)
        return;
    const HANDLE hErr = GetStdHandle(STD_ERROR_HANDLE);
    if (hErr == nullptr || hErr == INVALID_HANDLE_VALUE)
        return;
    DWORD ignored = 0;
    const std::wstring line = std::wstring(text) + L"\r\n";
    WriteFile(hErr, line.c_str(), static_cast<DWORD>(line.size() * sizeof(wchar_t)), &ignored, nullptr);
}

bool IsAbsolutePath(const std::wstring& path)
{
    if (path.size() >= 2 && path[1] == L':')
        return true;
    if (path.size() >= 4 && path[0] == L'\\' && path[1] == L'\\')
        return true;
    return false;
}

bool IsValidPortToken(const std::wstring& port)
{
    if (port.empty() || port.size() > 128)
        return false;
    for (wchar_t c : port)
    {
        if (c == L'"' || c == L'&' || c == L'|' || c == L'<'
            || c == L'>' || c == L'^' || c == L'%' || c == L'\r' || c == L'\n')
            return false;
    }
    return true;
}

bool ParsePositiveBaud(const wchar_t* text, int& outBaud)
{
    if (!text || !*text)
        return false;
    wchar_t* end = nullptr;
    const long v = wcstol(text, &end, 10);
    if (end == text || (end && *end != L'\0'))
        return false;
    if (v <= 0 || v > 2000000)
        return false;
    outBaud = static_cast<int>(v);
    return true;
}

std::wstring QuoteWinArg(const std::wstring& arg)
{
    if (arg.empty())
        return L"\"\"";
    bool needsQuotes = false;
    for (wchar_t c : arg)
    {
        if (c == L' ' || c == L'\t' || c == L'"')
        {
            needsQuotes = true;
            break;
        }
    }
    if (!needsQuotes)
        return arg;

    std::wstring out;
    out.push_back(L'"');
    size_t backslashes = 0;
    for (wchar_t c : arg)
    {
        if (c == L'\\')
        {
            ++backslashes;
            continue;
        }
        if (c == L'"')
        {
            out.append(backslashes * 2 + 1, L'\\');
            backslashes = 0;
            out.push_back(L'"');
            continue;
        }
        if (backslashes)
        {
            out.append(backslashes, L'\\');
            backslashes = 0;
        }
        out.push_back(c);
    }
    if (backslashes)
        out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

bool FileExists(const std::wstring& path)
{
    const DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool ConfigureMonitorConsoleInput(DWORD& outOriginal)
{
    outOriginal = 0;
    const HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hIn == nullptr || hIn == INVALID_HANDLE_VALUE)
        return false;

    DWORD mode = 0;
    if (!GetConsoleMode(hIn, &mode))
        return false;
    outOriginal = mode;

    const DWORD newMode = mode & ~kConsoleInputModeClear;
    if (!SetConsoleMode(hIn, newMode))
        return false;

    DWORD verify = 0;
    if (!GetConsoleMode(hIn, &verify))
        return false;
    return (verify & kConsoleInputModeClear) == 0;
}

void RestoreConsoleMode(DWORD originalMode)
{
    const HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hIn == nullptr || hIn == INVALID_HANDLE_VALUE || originalMode == 0)
        return;
    (void)SetConsoleMode(hIn, originalMode);
}

void TerminateSuspendedChild(PROCESS_INFORMATION& pi)
{
    if (pi.hProcess)
    {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, kTerminateWaitMs);
    }
    if (pi.hThread)
        CloseHandle(pi.hThread);
    if (pi.hProcess)
        CloseHandle(pi.hProcess);
    ZeroMemory(&pi, sizeof(pi));
}

bool BuildMonitorCommandLine(const std::wstring& cliExe,
                             const std::wstring& port,
                             int baud,
                             std::wstring& outCmdLine)
{
    outCmdLine = QuoteWinArg(cliExe);
    outCmdLine += L" monitor -p ";
    outCmdLine += QuoteWinArg(port);
    outCmdLine += L" -c baudrate=";
    outCmdLine += std::to_wstring(baud);
    outCmdLine += L" -q";
    return true;
}
} // namespace

int wmain(int argc, wchar_t* argv[])
{
    if (argc != 4)
    {
        WriteStderrLine(L"arduino_monitor_noecho_helper: expected 3 arguments (cli_exe port baud).");
        return 2;
    }

    const std::wstring cliExe = argv[1];
    const std::wstring port = argv[2];
    int baud = 0;
    if (!ParsePositiveBaud(argv[3], baud))
    {
        WriteStderrLine(L"arduino_monitor_noecho_helper: invalid baud rate.");
        return 2;
    }

    if (!IsAbsolutePath(cliExe) || !FileExists(cliExe))
    {
        WriteStderrLine(L"arduino_monitor_noecho_helper: Arduino CLI path must be absolute and must exist.");
        return 2;
    }
    if (!IsValidPortToken(port))
    {
        WriteStderrLine(L"arduino_monitor_noecho_helper: invalid serial port.");
        return 2;
    }

    DWORD originalConsoleMode = 0;
    if (!ConfigureMonitorConsoleInput(originalConsoleMode))
    {
        WriteStderrLine(L"arduino_monitor_noecho_helper: failed to configure console input mode (no local echo).");
        return 3;
    }

    HANDLE hJob = CreateJobObjectW(nullptr, nullptr);
    if (!hJob)
    {
        RestoreConsoleMode(originalConsoleMode);
        WriteStderrLine(L"arduino_monitor_noecho_helper: CreateJobObjectW failed.");
        return 4;
    }

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION jobInfo{};
    jobInfo.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(hJob, JobObjectExtendedLimitInformation, &jobInfo, sizeof(jobInfo)))
    {
        CloseHandle(hJob);
        RestoreConsoleMode(originalConsoleMode);
        WriteStderrLine(L"arduino_monitor_noecho_helper: SetInformationJobObject failed.");
        return 4;
    }

    std::wstring cmdLine;
    if (!BuildMonitorCommandLine(cliExe, port, baud, cmdLine))
    {
        CloseHandle(hJob);
        RestoreConsoleMode(originalConsoleMode);
        WriteStderrLine(L"arduino_monitor_noecho_helper: failed to build monitor command line.");
        return 5;
    }

    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED,
                        nullptr, nullptr, &si, &pi))
    {
        CloseHandle(hJob);
        RestoreConsoleMode(originalConsoleMode);
        WriteStderrLine(L"arduino_monitor_noecho_helper: CreateProcessW failed.");
        return 5;
    }

    if (!AssignProcessToJobObject(hJob, pi.hProcess))
    {
        TerminateSuspendedChild(pi);
        CloseHandle(hJob);
        RestoreConsoleMode(originalConsoleMode);
        WriteStderrLine(L"arduino_monitor_noecho_helper: AssignProcessToJobObject failed.");
        return 6;
    }

    if (ResumeThread(pi.hThread) == static_cast<DWORD>(-1))
    {
        TerminateSuspendedChild(pi);
        CloseHandle(hJob);
        RestoreConsoleMode(originalConsoleMode);
        WriteStderrLine(L"arduino_monitor_noecho_helper: ResumeThread failed.");
        return 7;
    }
    CloseHandle(pi.hThread);

    const DWORD wait = WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD childExit = 1;
    if (wait == WAIT_OBJECT_0)
        GetExitCodeProcess(pi.hProcess, &childExit);

    CloseHandle(pi.hProcess);
    CloseHandle(hJob);
    RestoreConsoleMode(originalConsoleMode);

    if (childExit >= static_cast<DWORD>(INT_MAX))
        return static_cast<int>(childExit & INT_MAX);
    return static_cast<int>(childExit);
}