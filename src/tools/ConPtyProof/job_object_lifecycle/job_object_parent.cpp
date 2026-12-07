// ConPTY host: job-object lifecycle proof (disposable; not production).
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x0A000006
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincon.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace
{
constexpr DWORD kReadyTimeoutMs = 15000;
constexpr DWORD kTerminateWaitMs = 8000;
constexpr DWORD kChildReapMs = 8000;
constexpr DWORD kControlAliveProbeMs = 2000;

struct RawCapture
{
    std::mutex mu;
    std::string bytes;
};

struct ScenarioResult
{
    std::string name;
    bool conptyCreated = false;
    bool helperLaunched = false;
    DWORD helperPid = 0;
    DWORD childPid = 0;
    bool childReady = false;
    bool helperTerminated = false;
    DWORD helperTerminateErr = 0;
    bool childObservedTerminated = false;
    DWORD childWaitResult = 0;
    DWORD childExitCode = UINT32_MAX;
    bool fail = false;
    std::string failPhase;
};

std::wstring ExeDir()
{
    wchar_t buf[MAX_PATH]{};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return L".";
    std::wstring path(buf, n);
    const size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos)
        return L".";
    return path.substr(0, pos);
}

std::wstring Join(const std::wstring& dir, const wchar_t* name)
{
    if (dir.empty() || dir.back() == L'\\' || dir.back() == L'/')
        return dir + name;
    return dir + L"\\" + name;
}

bool FileExists(const std::wstring& p)
{
    const DWORD attr = GetFileAttributesW(p.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

void AppendRaw(RawCapture* cap, const char* data, DWORD len)
{
    if (!cap || !data || len == 0)
        return;
    std::lock_guard<std::mutex> lk(cap->mu);
    cap->bytes.append(data, data + len);
}

std::string GetRaw(const RawCapture& cap)
{
    std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(cap.mu));
    return cap.bytes;
}

bool RawHas(const std::string& blob, const char* needle)
{
    return blob.find(needle) != std::string::npos;
}

DWORD ParsePidKey(const std::string& blob, const char* key)
{
    const std::string k(key);
    const size_t pos = blob.find(k);
    if (pos == std::string::npos)
        return 0;
    const size_t start = pos + k.size();
    DWORD v = 0;
    bool any = false;
    for (size_t i = start; i < blob.size(); ++i)
    {
        const char c = blob[i];
        if (c < '0' || c > '9')
            break;
        any = true;
        v = v * 10 + static_cast<DWORD>(c - '0');
    }
    return any ? v : 0;
}

void ReaderLoop(HANDLE hRead, RawCapture* cap, std::atomic<bool>* stop)
{
    char buf[512];
    for (;;)
    {
        if (stop->load(std::memory_order_relaxed))
            break;
        DWORD n = 0;
        const BOOL ok = ReadFile(hRead, buf, sizeof(buf), &n, nullptr);
        if (!ok)
            break;
        if (n == 0)
        {
            Sleep(5);
            continue;
        }
        AppendRaw(cap, buf, n);
    }
}

bool PreparePseudoConsoleStartup(HPCON hPC, STARTUPINFOEX& outSi, LPPROC_THREAD_ATTRIBUTE_LIST& outList)
{
    ZeroMemory(&outSi, sizeof(outSi));
    outSi.StartupInfo.cb = sizeof(STARTUPINFOEX);
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    outList = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(std::malloc(size));
    if (!outList)
        return false;
    if (!InitializeProcThreadAttributeList(outList, 1, 0, &size))
    {
        std::free(outList);
        outList = nullptr;
        return false;
    }
    if (!UpdateProcThreadAttribute(outList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, hPC,
                                   sizeof(HPCON), nullptr, nullptr))
    {
        DeleteProcThreadAttributeList(outList);
        std::free(outList);
        outList = nullptr;
        return false;
    }
    outSi.lpAttributeList = outList;
    return true;
}

void FreeAttr(LPPROC_THREAD_ATTRIBUTE_LIST list)
{
    if (!list)
        return;
    DeleteProcThreadAttributeList(list);
    std::free(list);
}

bool LaunchConPtyChild(const std::wstring& cmdLine, HPCON hPC, PROCESS_INFORMATION& pi)
{
    STARTUPINFOEX si{};
    LPPROC_THREAD_ATTRIBUTE_LIST attr = nullptr;
    if (!PreparePseudoConsoleStartup(hPC, si, attr))
        return false;

    ZeroMemory(&pi, sizeof(pi));
    std::vector<wchar_t> cmd(cmdLine.begin(), cmdLine.end());
    cmd.push_back(L'\0');

    const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                                   EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
                                   reinterpret_cast<LPSTARTUPINFOW>(&si), &pi);
    FreeAttr(attr);
    return ok != FALSE;
}

bool WaitForReady(RawCapture* cap, DWORD timeoutMs)
{
    const DWORD t0 = GetTickCount();
    for (;;)
    {
        if (RawHas(GetRaw(*cap), "JOB_GRANDCHILD_READY"))
            return true;
        if (GetTickCount() - t0 >= timeoutMs)
            return false;
        Sleep(50);
    }
}

HANDLE OpenChildSync(DWORD pid)
{
    return OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
}

bool RunScenario(const std::wstring& dir, const wchar_t* modeFlag, bool expectChildDiesWithHelper,
                 ScenarioResult& out)
{
    const std::wstring grandchild = Join(dir, L"cb_job_object_grandchild.exe");
    const std::wstring helper = Join(dir, L"job_object_helper.exe");
    if (!FileExists(grandchild) || !FileExists(helper))
    {
        out.fail = true;
        out.failPhase = "missing_exe";
        return false;
    }

    std::wstring cmd = L"\"";
    cmd += helper;
    cmd += L"\" ";
    cmd += modeFlag;
    cmd += L" \"";
    cmd += grandchild;
    cmd += L"\"";

    HANDLE hPipePtyIn = INVALID_HANDLE_VALUE;
    HANDLE hPipeWrite = INVALID_HANDLE_VALUE;
    HANDLE hPipeRead = INVALID_HANDLE_VALUE;
    HANDLE hPipePtyOut = INVALID_HANDLE_VALUE;
    HPCON hPC = nullptr;
    PROCESS_INFORMATION pi{};
    std::thread reader;
    std::atomic<bool> stop{false};
    RawCapture cap;

    auto cleanup = [&]() {
        stop.store(true);
        if (hPipeRead != INVALID_HANDLE_VALUE)
        {
            CancelIoEx(hPipeRead, nullptr);
            CloseHandle(hPipeRead);
            hPipeRead = INVALID_HANDLE_VALUE;
        }
        if (reader.joinable())
            reader.join();
        if (pi.hThread)
        {
            CloseHandle(pi.hThread);
            pi.hThread = nullptr;
        }
        if (pi.hProcess)
        {
            CloseHandle(pi.hProcess);
            pi.hProcess = nullptr;
        }
        if (hPC)
        {
            ClosePseudoConsole(hPC);
            hPC = nullptr;
        }
        if (hPipePtyIn != INVALID_HANDLE_VALUE)
            CloseHandle(hPipePtyIn);
        if (hPipePtyOut != INVALID_HANDLE_VALUE)
            CloseHandle(hPipePtyOut);
        if (hPipeWrite != INVALID_HANDLE_VALUE)
            CloseHandle(hPipeWrite);
    };

    COORD size{80, 25};
    if (!CreatePipe(&hPipePtyIn, &hPipeWrite, nullptr, 0))
    {
        out.fail = true;
        out.failPhase = "create_pipe_in";
        return false;
    }
    if (!CreatePipe(&hPipeRead, &hPipePtyOut, nullptr, 0))
    {
        cleanup();
        out.fail = true;
        out.failPhase = "create_pipe_out";
        return false;
    }
    if (FAILED(CreatePseudoConsole(size, hPipePtyIn, hPipePtyOut, 0, &hPC)) || !hPC)
    {
        cleanup();
        out.fail = true;
        out.failPhase = "create_pseudo_console";
        return false;
    }
    out.conptyCreated = true;

    if (!LaunchConPtyChild(cmd, hPC, pi))
    {
        cleanup();
        out.fail = true;
        out.failPhase = "launch_helper";
        return false;
    }
    out.helperLaunched = true;
    out.helperPid = pi.dwProcessId;

    reader = std::thread(ReaderLoop, hPipeRead, &cap, &stop);

    if (!WaitForReady(&cap, kReadyTimeoutMs))
    {
        TerminateProcess(pi.hProcess, 3);
        WaitForSingleObject(pi.hProcess, kTerminateWaitMs);
        cleanup();
        out.fail = true;
        out.failPhase = "child_ready_timeout";
        return false;
    }
    out.childReady = true;

    const std::string raw = GetRaw(cap);
    out.childPid = ParsePidKey(raw, "JOB_GRANDCHILD_PID=");
    if (out.childPid == 0)
    {
        TerminateProcess(pi.hProcess, 3);
        WaitForSingleObject(pi.hProcess, kTerminateWaitMs);
        cleanup();
        out.fail = true;
        out.failPhase = "parse_child_pid";
        return false;
    }

    HANDLE hChild = OpenChildSync(out.childPid);
    if (!hChild)
    {
        TerminateProcess(pi.hProcess, 3);
        WaitForSingleObject(pi.hProcess, kTerminateWaitMs);
        cleanup();
        out.fail = true;
        out.failPhase = "open_child_before_kill";
        return false;
    }

    if (!TerminateProcess(pi.hProcess, 9))
    {
        out.helperTerminateErr = GetLastError();
        CloseHandle(hChild);
        cleanup();
        out.fail = true;
        out.failPhase = "terminate_helper";
        return false;
    }
    out.helperTerminated = true;

    const DWORD hw = WaitForSingleObject(pi.hProcess, kTerminateWaitMs);
    if (hw != WAIT_OBJECT_0)
    {
        CloseHandle(hChild);
        cleanup();
        out.fail = true;
        out.failPhase = "wait_helper_after_kill";
        return false;
    }

    if (expectChildDiesWithHelper)
    {
        out.childWaitResult = WaitForSingleObject(hChild, kChildReapMs);
        out.childObservedTerminated = (out.childWaitResult == WAIT_OBJECT_0);
        if (out.childObservedTerminated)
            GetExitCodeProcess(hChild, &out.childExitCode);
        CloseHandle(hChild);
        if (!out.childObservedTerminated)
        {
            HANDLE hOrphan = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, out.childPid);
            if (hOrphan)
            {
                TerminateProcess(hOrphan, 8);
                WaitForSingleObject(hOrphan, kChildReapMs);
                CloseHandle(hOrphan);
            }
            cleanup();
            out.fail = true;
            out.failPhase = "child_survived_helper_kill";
            return false;
        }
    }
    else
    {
        const DWORD probe = WaitForSingleObject(hChild, kControlAliveProbeMs);
        const bool stillAlive = (probe == WAIT_TIMEOUT);
        CloseHandle(hChild);
        if (!stillAlive)
        {
            cleanup();
            out.fail = true;
            out.failPhase = "control_child_died_without_job";
            return false;
        }
        HANDLE hKill = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, out.childPid);
        if (!hKill)
        {
            cleanup();
            out.fail = true;
            out.failPhase = "control_reap_open";
            return false;
        }
        TerminateProcess(hKill, 8);
        WaitForSingleObject(hKill, kChildReapMs);
        CloseHandle(hKill);
        out.childObservedTerminated = true;
    }

    cleanup();
    return true;
}

void WriteReport(const std::wstring& path, const ScenarioResult& job, const ScenarioResult& control,
                 const char* verdict)
{
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wb") != 0 || !f)
        return;
    fprintf(f, "job_object_lifecycle proof report\n");
    fprintf(f, "verdict=%s\n\n", verdict);

    auto dump = [&](const char* title, const ScenarioResult& s) {
        fprintf(f, "[%s]\n", title);
        fprintf(f, "conpty_created=%d\n", s.conptyCreated ? 1 : 0);
        fprintf(f, "helper_launched=%d\n", s.helperLaunched ? 1 : 0);
        fprintf(f, "helper_pid=%lu\n", static_cast<unsigned long>(s.helperPid));
        fprintf(f, "child_pid=%lu\n", static_cast<unsigned long>(s.childPid));
        fprintf(f, "child_ready=%d\n", s.childReady ? 1 : 0);
        fprintf(f, "helper_forced_terminate=%d\n", s.helperTerminated ? 1 : 0);
        fprintf(f, "child_observed_terminated=%d\n", s.childObservedTerminated ? 1 : 0);
        fprintf(f, "child_wait_result=%lu\n", static_cast<unsigned long>(s.childWaitResult));
        fprintf(f, "child_exit_code=%lu\n", static_cast<unsigned long>(s.childExitCode));
        fprintf(f, "fail=%d phase=%s\n\n", s.fail ? 1 : 0, s.failPhase.c_str());
    };

    dump("job_test", job);
    dump("control_no_job", control);
    fclose(f);
}
} // namespace

int wmain()
{
    const std::wstring dir = ExeDir();
    const std::wstring reportPath = Join(dir, L"job_object_lifecycle_report.txt");

    ScenarioResult jobTest;
    jobTest.name = "with_job";
    ScenarioResult control;
    control.name = "no_job";

    const bool jobOk = RunScenario(dir, L"--with-job", true, jobTest);
    const bool controlOk = RunScenario(dir, L"--no-job", false, control);

    const char* verdict = "INCONCLUSIVE";
    if (jobOk && controlOk)
        verdict = "PASS";
    else if (!jobOk)
        verdict = "FAIL";
    else if (jobOk && !controlOk)
        verdict = "PARTIAL PASS";

    WriteReport(reportPath, jobTest, control, verdict);

    wprintf(L"RESULT: %hs\n", verdict);
    wprintf(L"REPORT: %ls\n", reportPath.c_str());
    if (!jobOk)
        wprintf(L"JOB_TEST_FAIL_PHASE: %hs\n", jobTest.failPhase.c_str());
    if (!controlOk)
        wprintf(L"CONTROL_FAIL_PHASE: %hs\n", control.failPhase.c_str());

    if (strcmp(verdict, "PASS") == 0)
        return 0;
    if (strcmp(verdict, "PARTIAL PASS") == 0)
        return 10;
    if (strcmp(verdict, "FAIL") == 0)
        return 11;
    return 12;
}