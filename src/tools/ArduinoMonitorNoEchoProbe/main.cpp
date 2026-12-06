/*
 * Disposable experiment only — not linked into Code::Blocks.
 * arduino_monitor_noecho_probe: disable ENABLE_ECHO_INPUT on the current
 * console (must run as ConPTY-attached child), then launch arduino-cli monitor.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
constexpr DWORD kEchoInput = ENABLE_ECHO_INPUT;

std::wstring DiagnosticLogPath()
{
    wchar_t tempDir[MAX_PATH + 1]{};
    const DWORD n = GetTempPathW(MAX_PATH, tempDir);
    if (n == 0 || n > MAX_PATH)
        return L"arduino_monitor_noecho_probe_diag.log";
    return std::wstring(tempDir) + L"arduino_monitor_noecho_probe_diag.log";
}

void LogLine(FILE* log, const wchar_t* fmt, ...)
{
    if (!log)
        return;
    va_list args;
    va_start(args, fmt);
    vfwprintf(log, fmt, args);
    va_end(args);
    fputwc(L'\n', log);
    fflush(log);
}

std::wstring Win32Error(DWORD code)
{
    wchar_t* msg = nullptr;
    const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM
                        | FORMAT_MESSAGE_IGNORE_INSERTS;
    const DWORD len = FormatMessageW(flags, nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                                     reinterpret_cast<LPWSTR>(&msg), 0, nullptr);
    std::wstring out;
    if (len && msg)
    {
        out.assign(msg, len);
        LocalFree(msg);
        while (!out.empty() && (out.back() == L'\r' || out.back() == L'\n' || out.back() == L' '))
            out.pop_back();
    }
    else
    {
        out = L"error " + std::to_wstring(code);
    }
    return out;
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

bool BuildMonitorCommandLine(const std::wstring& cliExe,
                             const std::wstring& port,
                             int baud,
                             std::wstring& outCmdLine)
{
    if (cliExe.empty() || port.empty() || baud <= 0)
        return false;

    outCmdLine = QuoteWinArg(cliExe);
    outCmdLine += L" monitor -p ";
    outCmdLine += QuoteWinArg(port);
    outCmdLine += L" -c baudrate=";
    outCmdLine += std::to_wstring(baud);
    outCmdLine += L" -q";
    return true;
}

bool DisableEchoInput(FILE* log, DWORD& outOriginal, DWORD& outModified, DWORD& outReadback)
{
    outOriginal = 0;
    outModified = 0;
    outReadback = 0;

    const HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hIn == nullptr || hIn == INVALID_HANDLE_VALUE)
    {
        LogLine(log, L"GetStdHandle(STD_INPUT_HANDLE) failed: %ls", Win32Error(GetLastError()).c_str());
        return false;
    }

    DWORD mode = 0;
    if (!GetConsoleMode(hIn, &mode))
    {
        LogLine(log, L"GetConsoleMode failed: %ls", Win32Error(GetLastError()).c_str());
        return false;
    }
    outOriginal = mode;

    const DWORD newMode = mode & ~kEchoInput;
    if (!SetConsoleMode(hIn, newMode))
    {
        LogLine(log, L"SetConsoleMode failed: %ls", Win32Error(GetLastError()).c_str());
        return false;
    }
    outModified = newMode;

    DWORD verify = 0;
    if (!GetConsoleMode(hIn, &verify))
    {
        LogLine(log, L"GetConsoleMode (readback) failed: %ls", Win32Error(GetLastError()).c_str());
        return false;
    }
    outReadback = verify;

    if ((verify & kEchoInput) != 0)
    {
        LogLine(log, L"Readback still has ENABLE_ECHO_INPUT set (mode=0x%08lx)", verify);
        return false;
    }

    return true;
}

void RestoreConsoleMode(HANDLE hIn, DWORD originalMode)
{
    if (hIn == nullptr || hIn == INVALID_HANDLE_VALUE || originalMode == 0)
        return;
    (void)SetConsoleMode(hIn, originalMode);
}

void PrintUsage()
{
    fwprintf(stderr,
             L"Usage: arduino_monitor_noecho_probe.exe <arduino-cli.exe> <port> <baud>\n"
             L"Example: arduino_monitor_noecho_probe.exe \"C:\\\\path\\\\arduino-cli.exe\" COM3 9600\n");
}
} // namespace

int wmain(int argc, wchar_t* argv[])
{
    FILE* log = nullptr;
    const std::wstring logPath = DiagnosticLogPath();
    if (_wfopen_s(&log, logPath.c_str(), L"wb") != 0 || !log)
    {
        fwprintf(stderr, L"Failed to open diagnostic log at %ls\n", logPath.c_str());
        return 1;
    }

    LogLine(log, L"=== arduino_monitor_noecho_probe ===");
    LogLine(log, L"Diagnostic log: %ls", logPath.c_str());

    if (argc != 4)
    {
        PrintUsage();
        LogLine(log, L"Invalid argc=%d (expected 4 including program name)", argc);
        fclose(log);
        return 1;
    }

    const std::wstring cliExe = argv[1];
    const std::wstring port = argv[2];
    int baud = 0;
    try
    {
        baud = std::stoi(argv[3]);
    }
    catch (...)
    {
        LogLine(log, L"Invalid baud argument: %ls", argv[3]);
        fclose(log);
        return 1;
    }

    LogLine(log, L"CLI: %ls", cliExe.c_str());
    LogLine(log, L"Port: %ls", port.c_str());
    LogLine(log, L"Baud: %d", baud);

    DWORD originalMode = 0;
    DWORD modifiedMode = 0;
    DWORD readbackMode = 0;
    const HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);

    if (!DisableEchoInput(log, originalMode, modifiedMode, readbackMode))
    {
        LogLine(log, L"STOP: console mode change failed (not in a console or echo not cleared).");
        fclose(log);
        return 2;
    }

    LogLine(log, L"Original console mode: 0x%08lx", originalMode);
    LogLine(log, L"Modified console mode: 0x%08lx", modifiedMode);
    LogLine(log, L"Readback console mode: 0x%08lx", readbackMode);
    LogLine(log, L"SetConsoleMode: success, ENABLE_ECHO_INPUT cleared.");

    std::wstring cmdLine;
    if (!BuildMonitorCommandLine(cliExe, port, baud, cmdLine))
    {
        LogLine(log, L"Failed to build command line.");
        RestoreConsoleMode(hIn, originalMode);
        fclose(log);
        return 3;
    }

    LogLine(log, L"CreateProcessW command line: %ls", cmdLine.c_str());

    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    ZeroMemory(&pi, sizeof(pi));

    const BOOL created = CreateProcessW(
        nullptr,
        cmdBuf.data(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        nullptr,
        &si,
        &pi);

    if (!created)
    {
        const DWORD err = GetLastError();
        LogLine(log, L"CreateProcessW failed: %ls", Win32Error(err).c_str());
        RestoreConsoleMode(hIn, originalMode);
        fclose(log);
        return 4;
    }

    LogLine(log, L"CreateProcessW: success (pid=%lu)", pi.dwProcessId);

    const DWORD wait = WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD childExit = 1;
    if (wait == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &childExit))
        LogLine(log, L"Child exit code: %lu", childExit);
    else
        LogLine(log, L"Wait/GetExitCodeProcess issue: wait=%lu err=%ls", wait, Win32Error(GetLastError()).c_str());

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    RestoreConsoleMode(hIn, originalMode);
    LogLine(log, L"Restored original console mode 0x%08lx", originalMode);
    LogLine(log, L"Launcher exiting with child exit code.");
    fclose(log);

    return static_cast<int>(childExit);
}