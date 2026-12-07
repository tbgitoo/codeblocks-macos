// ConPTY direct-child helper: optional Job Object + suspended grandchild launch.
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
void PrintErr(const wchar_t* phase, DWORD err)
{
    wprintf(L"%ls_ERR=%lu\n", phase, static_cast<unsigned long>(err));
    fflush(stdout);
}

void PrintOk(const wchar_t* phase)
{
    wprintf(L"%ls=OK\n", phase);
    fflush(stdout);
}

bool LaunchGrandchildSuspended(const wchar_t* exePath, PROCESS_INFORMATION& pi, DWORD& createErr)
{
    ZeroMemory(&pi, sizeof(pi));
    createErr = 0;
    if (!exePath || !*exePath)
        return false;

    std::vector<wchar_t> cmd(exePath, exePath + wcslen(exePath));
    cmd.push_back(L'\0');

    STARTUPINFOW si{};
    si.cb = sizeof(si);

    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi))
    {
        createErr = GetLastError();
        return false;
    }
    return true;
}

void FailTerminateSuspended(PROCESS_INFORMATION& pi)
{
    if (pi.hProcess)
    {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
    }
    if (pi.hThread)
        CloseHandle(pi.hThread);
    if (pi.hProcess)
        CloseHandle(pi.hProcess);
    ZeroMemory(&pi, sizeof(pi));
}
} // namespace

int wmain(int argc, wchar_t* argv[])
{
    wprintf(L"JOB_HELPER_PID=%lu\n", static_cast<unsigned long>(GetCurrentProcessId()));
    fflush(stdout);

    if (argc != 3)
    {
        wprintf(L"JOB_HELPER_USAGE=job_object_helper.exe --with-job|--no-job <grandchild.exe>\n");
        return 2;
    }

    const wchar_t* mode = argv[1];
    const wchar_t* childPath = argv[2];
    const bool useJob = (wcscmp(mode, L"--with-job") == 0);
    const bool noJob = (wcscmp(mode, L"--no-job") == 0);
    if (!useJob && !noJob)
    {
        wprintf(L"JOB_HELPER_MODE=INVALID\n");
        return 2;
    }

    wprintf(L"JOB_HELPER_MODE=%ls\n", useJob ? L"WITH_JOB" : L"NO_JOB");
    fflush(stdout);

    HANDLE hJob = nullptr;
    if (useJob)
    {
        hJob = CreateJobObjectW(nullptr, nullptr);
        if (!hJob)
        {
            PrintErr(L"JOB_OBJECT_CREATE", GetLastError());
            return 3;
        }
        PrintOk(L"JOB_OBJECT_CREATE");

        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!SetInformationJobObject(hJob, JobObjectExtendedLimitInformation, &info, sizeof(info)))
        {
            PrintErr(L"JOB_LIMIT_KILL_ON_CLOSE", GetLastError());
            CloseHandle(hJob);
            return 4;
        }
        PrintOk(L"JOB_LIMIT_KILL_ON_CLOSE");
    }
    else
    {
        wprintf(L"JOB_OBJECT_CREATE=SKIPPED\n");
        wprintf(L"JOB_LIMIT_KILL_ON_CLOSE=SKIPPED\n");
        fflush(stdout);
    }

    PROCESS_INFORMATION pi{};
    DWORD createErr = 0;
    if (!LaunchGrandchildSuspended(childPath, pi, createErr))
    {
        wprintf(L"CHILD_CREATE=FAIL\n");
        PrintErr(L"CHILD_CREATE", createErr);
        if (hJob)
            CloseHandle(hJob);
        return 5;
    }
    PrintOk(L"CHILD_CREATE");
    wprintf(L"JOB_GRANDCHILD_PID=%lu\n", static_cast<unsigned long>(pi.dwProcessId));
    fflush(stdout);

    if (useJob)
    {
        if (!AssignProcessToJobObject(hJob, pi.hProcess))
        {
            PrintErr(L"CHILD_ASSIGN", GetLastError());
            FailTerminateSuspended(pi);
            CloseHandle(hJob);
            return 6;
        }
        PrintOk(L"CHILD_ASSIGN");

        BOOL inJob = FALSE;
        if (IsProcessInJob(pi.hProcess, nullptr, &inJob))
            wprintf(L"IS_PROCESS_IN_JOB=%d\n", inJob ? 1 : 0);
        else
            PrintErr(L"IS_PROCESS_IN_JOB", GetLastError());
        fflush(stdout);
    }
    else
    {
        wprintf(L"CHILD_ASSIGN=SKIPPED\n");
        fflush(stdout);
    }

    const DWORD resumeRc = ResumeThread(pi.hThread);
    if (resumeRc == static_cast<DWORD>(-1))
    {
        PrintErr(L"CHILD_RESUME", GetLastError());
        FailTerminateSuspended(pi);
        if (hJob)
            CloseHandle(hJob);
        return 7;
    }
    wprintf(L"CHILD_RESUME_COUNT=%lu\n", static_cast<unsigned long>(resumeRc));
    PrintOk(L"CHILD_RESUME");
    fflush(stdout);

  CloseHandle(pi.hThread);

    // Retain job handle (and child process handle) until this process is terminated.
    for (;;)
    {
        const DWORD w = WaitForSingleObject(pi.hProcess, 1000);
        if (w == WAIT_OBJECT_0)
            break;
    }

    DWORD childExit = 0;
    GetExitCodeProcess(pi.hProcess, &childExit);
    wprintf(L"JOB_GRANDCHILD_EXIT=%lu\n", static_cast<unsigned long>(childExit));
    fflush(stdout);

    CloseHandle(pi.hProcess);
    if (hJob)
        CloseHandle(hJob);
    return 0;
}