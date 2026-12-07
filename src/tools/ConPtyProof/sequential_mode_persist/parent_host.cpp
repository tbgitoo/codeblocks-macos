// Sequential ConPTY attachment proof parent:
// setup child (clear echo) -> exit -> inspect child (mode + I/O) on same HPCON.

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
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace
{
constexpr DWORD kOverallTimeoutMs = 45000;
constexpr DWORD kPhaseWaitMs = 15000;
constexpr char kInputMarker[] = "CONPTY_INPUT_7F3A";
constexpr char kAck[] = "CHILD_RECEIVED_OK";
constexpr char kReady[] = "READY_FOR_INPUT";

struct Report
{
    bool conptyCreated = false;
    bool setupCreated = false;
    unsigned long setupOriginalMode = 0;
    unsigned long setupModifiedMode = 0;
    bool setupEchoCleared = false;
    DWORD setupExitCode = UINT32_MAX;
    bool setupReaped = false;

    bool gapReaderUsable = true;
    std::string gapReaderNote;

    bool inspectCreated = false;
    unsigned long inspectMode = 0;
    bool inspectEchoInputSet = true;
    bool inputSent = false;
    bool inputReachedChild = false;
    bool markerInRawOutput = false;
    bool ackInRawOutput = false;
    bool inspectReaped = false;
    DWORD inspectExitCode = UINT32_MAX;

    bool readerJoined = false;
    bool handlesClosed = false;

    std::string failPhase;
};

struct RawCapture
{
    std::mutex mu;
    std::string bytes;
};

std::wstring GetExeDir()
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

std::wstring PathJoin(const std::wstring& dir, const wchar_t* name)
{
    if (dir.empty() || dir.back() == L'\\' || dir.back() == L'/')
        return dir + name;
    return dir + L"\\" + name;
}

bool FileExists(const std::wstring& path)
{
    const DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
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

void FreePseudoConsoleStartup(LPPROC_THREAD_ATTRIBUTE_LIST list)
{
    if (!list)
        return;
    DeleteProcThreadAttributeList(list);
    std::free(list);
}

bool LaunchAttachedChild(const std::wstring& exePath, STARTUPINFOEX& si, PROCESS_INFORMATION& pi)
{
    ZeroMemory(&pi, sizeof(pi));
    std::vector<wchar_t> cmd(exePath.begin(), exePath.end());
    cmd.push_back(L'\0');

    return CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, EXTENDED_STARTUPINFO_PRESENT,
                        nullptr, nullptr, reinterpret_cast<LPSTARTUPINFOW>(&si), &pi) != FALSE;
}

DWORD WaitBounded(HANDLE process, DWORD timeoutMs)
{
    return WaitForSingleObject(process, timeoutMs);
}

void AppendRaw(RawCapture* cap, const char* data, DWORD len)
{
    if (!cap || !data || len == 0)
        return;
    std::lock_guard<std::mutex> lk(cap->mu);
    cap->bytes.append(data, data + len);
}

bool RawContains(const RawCapture& cap, const char* needle)
{
    if (!needle)
        return false;
    std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(cap.mu));
    return cap.bytes.find(needle) != std::string::npos;
}

void ReaderLoop(HANDLE hRead, RawCapture* cap, std::atomic<bool>* stop, std::atomic<bool>* readFailed,
                std::atomic<bool>* gotEOFOnce)
{
    char buf[512];
    for (;;)
    {
        if (stop->load(std::memory_order_relaxed))
            break;

        DWORD n = 0;
        const BOOL ok = ReadFile(hRead, buf, sizeof(buf), &n, nullptr);
        if (!ok)
        {
            const DWORD err = GetLastError();
            if (err == ERROR_OPERATION_ABORTED || stop->load(std::memory_order_relaxed))
                break;
            readFailed->store(true, std::memory_order_relaxed);
            break;
        }
        if (n == 0)
        {
            gotEOFOnce->store(true, std::memory_order_relaxed);
            Sleep(5);
            continue;
        }
        AppendRaw(cap, buf, n);
    }
}

unsigned long ParseHexKey(const std::string& blob, const char* key, bool& found)
{
    found = false;
    const std::string needle = std::string(key) + "0x";
    const size_t pos = blob.find(needle);
    if (pos == std::string::npos)
        return 0;
    const size_t start = pos + needle.size();
    unsigned long value = 0;
    if (start + 8 > blob.size())
        return 0;
    char hex[9]{};
    std::memcpy(hex, blob.data() + start, 8);
    value = std::strtoul(hex, nullptr, 16);
    found = true;
    return value;
}

bool ParseEchoCleared(const std::string& blob)
{
    const char* key = "SETUP_ECHO_CLEARED=1";
    return blob.find(key) != std::string::npos;
}

void WriteRawFile(const std::wstring& path, const std::string& data)
{
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wb") != 0 || !f)
        return;
    if (!data.empty())
        std::fwrite(data.data(), 1, data.size(), f);
    std::fclose(f);
}

void WriteReportFile(const std::wstring& path, const Report& r, const std::string& verdict)
{
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"w") != 0 || !f)
        return;

    std::fprintf(f, "sequential_mode_persist_report\n");
    std::fprintf(f, "VERDICT=%s\n", verdict.c_str());
    std::fprintf(f, "conpty_created=%d\n", r.conptyCreated ? 1 : 0);
    std::fprintf(f, "setup_created=%d\n", r.setupCreated ? 1 : 0);
    std::fprintf(f, "setup_original_mode=0x%08lx\n", r.setupOriginalMode);
    std::fprintf(f, "setup_modified_mode=0x%08lx\n", r.setupModifiedMode);
    std::fprintf(f, "setup_echo_cleared=%d\n", r.setupEchoCleared ? 1 : 0);
    std::fprintf(f, "setup_exit_code=%lu\n", static_cast<unsigned long>(r.setupExitCode));
    std::fprintf(f, "setup_reaped=%d\n", r.setupReaped ? 1 : 0);
    std::fprintf(f, "gap_reader_usable=%d\n", r.gapReaderUsable ? 1 : 0);
    std::fprintf(f, "gap_reader_note=%s\n", r.gapReaderNote.c_str());
    std::fprintf(f, "inspect_created=%d\n", r.inspectCreated ? 1 : 0);
    std::fprintf(f, "inspect_mode=0x%08lx\n", r.inspectMode);
    std::fprintf(f, "inspect_echo_input_set=%d\n", r.inspectEchoInputSet ? 1 : 0);
    std::fprintf(f, "input_sent=%d\n", r.inputSent ? 1 : 0);
    std::fprintf(f, "marker_in_raw_output=%d\n", r.markerInRawOutput ? 1 : 0);
    std::fprintf(f, "ack_in_raw_output=%d\n", r.ackInRawOutput ? 1 : 0);
    std::fprintf(f, "inspect_exit_code=%lu\n", static_cast<unsigned long>(r.inspectExitCode));
    std::fprintf(f, "inspect_reaped=%d\n", r.inspectReaped ? 1 : 0);
    std::fprintf(f, "reader_joined=%d\n", r.readerJoined ? 1 : 0);
    std::fprintf(f, "handles_closed=%d\n", r.handlesClosed ? 1 : 0);
    if (!r.failPhase.empty())
        std::fprintf(f, "fail_phase=%s\n", r.failPhase.c_str());
    std::fclose(f);
}

bool WaitForRawSubstring(const RawCapture& cap, const char* needle, DWORD timeoutMs)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (RawContains(cap, needle))
            return true;
        Sleep(25);
    }
    return false;
}

bool SendAll(HANDLE hWrite, const void* data, size_t len)
{
    const char* p = static_cast<const char*>(data);
    size_t left = len;
    while (left > 0)
    {
        DWORD written = 0;
        const DWORD chunk = static_cast<DWORD>(left > 0x7fffffffu ? 0x7fffffffu : left);
        if (!WriteFile(hWrite, p, chunk, &written, nullptr) || written == 0)
            return false;
        p += written;
        left -= written;
    }
    return true;
}

} // namespace

int main()
{
    const auto t0 = std::chrono::steady_clock::now();
    auto overallExpired = [&]() {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - t0);
        return elapsed.count() >= static_cast<long long>(kOverallTimeoutMs);
    };

    Report report;
    RawCapture raw;

    const std::wstring exeDir = GetExeDir();
    const std::wstring setupExe = PathJoin(exeDir, L"mode_setup_child.exe");
    const std::wstring inspectExe = PathJoin(exeDir, L"mode_inspect_child.exe");
    const std::wstring reportPath = PathJoin(exeDir, L"sequential_mode_persist_report.txt");
    const std::wstring rawPath = PathJoin(exeDir, L"sequential_mode_persist_raw.bin");

    HPCON hPC = nullptr;
    HANDLE hPipePTYIn = INVALID_HANDLE_VALUE;
    HANDLE hPipeWrite = INVALID_HANDLE_VALUE;
    HANDLE hPipeRead = INVALID_HANDLE_VALUE;
    HANDLE hPipePTYOut = INVALID_HANDLE_VALUE;

    HANDLE hSetupProc = INVALID_HANDLE_VALUE;
    HANDLE hSetupThread = INVALID_HANDLE_VALUE;
    HANDLE hInspectProc = INVALID_HANDLE_VALUE;
    HANDLE hInspectThread = INVALID_HANDLE_VALUE;

    STARTUPINFOEX si{};
    LPPROC_THREAD_ATTRIBUTE_LIST attrList = nullptr;

    std::atomic<bool> stopReader{false};
    std::atomic<bool> readFailed{false};
    std::atomic<bool> gotEOFOnce{false};
    std::thread reader;

    auto cleanup = [&]() {
        stopReader.store(true, std::memory_order_relaxed);
        if (hPipeRead != INVALID_HANDLE_VALUE)
            CancelIoEx(hPipeRead, nullptr);

        if (reader.joinable())
        {
            reader.join();
            report.readerJoined = true;
        }

        if (hInspectProc != INVALID_HANDLE_VALUE)
        {
            TerminateProcess(hInspectProc, 1);
            WaitForSingleObject(hInspectProc, 2000);
        }
        if (hSetupProc != INVALID_HANDLE_VALUE)
        {
            TerminateProcess(hSetupProc, 1);
            WaitForSingleObject(hSetupProc, 2000);
        }

        if (hInspectThread != INVALID_HANDLE_VALUE)
            CloseHandle(hInspectThread);
        if (hInspectProc != INVALID_HANDLE_VALUE)
            CloseHandle(hInspectProc);
        if (hSetupThread != INVALID_HANDLE_VALUE)
            CloseHandle(hSetupThread);
        if (hSetupProc != INVALID_HANDLE_VALUE)
            CloseHandle(hSetupProc);

        if (hPC != nullptr)
            ClosePseudoConsole(hPC);

        if (hPipeRead != INVALID_HANDLE_VALUE)
            CloseHandle(hPipeRead);
        if (hPipeWrite != INVALID_HANDLE_VALUE)
            CloseHandle(hPipeWrite);
        if (hPipePTYIn != INVALID_HANDLE_VALUE)
            CloseHandle(hPipePTYIn);
        if (hPipePTYOut != INVALID_HANDLE_VALUE)
            CloseHandle(hPipePTYOut);

        FreePseudoConsoleStartup(attrList);
        report.handlesClosed = true;
    };

    std::string verdict = "INCONCLUSIVE";

    if (!FileExists(setupExe) || !FileExists(inspectExe))
    {
        report.failPhase = "missing_child_exe";
        std::printf("FAIL: child executables not found next to parent.\n");
        WriteReportFile(reportPath, report, "FAIL");
        return 1;
    }

    COORD size{80, 25};
    if (!CreatePipe(&hPipePTYIn, &hPipeWrite, nullptr, 0) ||
        !CreatePipe(&hPipeRead, &hPipePTYOut, nullptr, 0))
    {
        report.failPhase = "create_pipe";
        verdict = "FAIL";
        std::printf("FAIL: CreatePipe failed (%lu)\n", GetLastError());
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

    const HRESULT hr = CreatePseudoConsole(size, hPipePTYIn, hPipePTYOut, 0, &hPC);
    if (FAILED(hr) || hPC == nullptr)
    {
        report.failPhase = "create_pseudoconsole";
        verdict = "FAIL";
        std::printf("FAIL: CreatePseudoConsole hr=0x%08lx\n", static_cast<unsigned long>(hr));
        WriteReportFile(reportPath, report, verdict.c_str());
        CloseHandle(hPipeRead);
        CloseHandle(hPipeWrite);
        CloseHandle(hPipePTYIn);
        CloseHandle(hPipePTYOut);
        return 1;
    }
    report.conptyCreated = true;

    if (!PreparePseudoConsoleStartup(hPC, si, attrList))
    {
        report.failPhase = "startupinfoex";
        verdict = "FAIL";
        std::printf("FAIL: PreparePseudoConsoleStartup\n");
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

    reader = std::thread(ReaderLoop, hPipeRead, &raw, &stopReader, &readFailed, &gotEOFOnce);

    PROCESS_INFORMATION setupPi{};
    if (!LaunchAttachedChild(setupExe, si, setupPi))
    {
        report.failPhase = "launch_setup";
        verdict = "FAIL";
        std::printf("FAIL: launch setup child (%lu)\n", GetLastError());
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }
    report.setupCreated = true;
    hSetupProc = setupPi.hProcess;
    hSetupThread = setupPi.hThread;

    DWORD setupWait = WaitBounded(hSetupProc, kPhaseWaitMs);
    if (setupWait != WAIT_OBJECT_0)
    {
        report.failPhase = "setup_wait_timeout";
        verdict = "FAIL";
        std::printf("FAIL: setup child wait timeout\n");
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

    DWORD setupExit = 1;
    GetExitCodeProcess(hSetupProc, &setupExit);
    report.setupExitCode = setupExit;

    CloseHandle(hSetupThread);
    hSetupThread = INVALID_HANDLE_VALUE;
    CloseHandle(hSetupProc);
    hSetupProc = INVALID_HANDLE_VALUE;
    report.setupReaped = true;

    // Process exit does not imply all ConPTY output has been read yet.
    if (!WaitForRawSubstring(raw, "SETUP_ECHO_CLEARED=", kPhaseWaitMs))
    {
        std::string rawSnap;
        {
            std::lock_guard<std::mutex> lk(raw.mu);
            rawSnap = raw.bytes;
        }
        WriteRawFile(rawPath, rawSnap);

        report.failPhase = "setup_output_timeout";
        verdict = "FAIL";
        std::printf("FAIL: setup output not recognized within timeout (exit=%lu, raw_bytes=%zu)\n",
                    static_cast<unsigned long>(setupExit), rawSnap.size());
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

    {
        std::lock_guard<std::mutex> lk(raw.mu);
        bool foundOrig = false;
        bool foundMod = false;
        report.setupOriginalMode = ParseHexKey(raw.bytes, "SETUP_ORIGINAL_MODE=", foundOrig);
        report.setupModifiedMode = ParseHexKey(raw.bytes, "SETUP_MODIFIED_MODE=", foundMod);
        (void)foundOrig;
        (void)foundMod;
        report.setupEchoCleared = ParseEchoCleared(raw.bytes) && setupExit == 0;
    }

    if (!report.setupEchoCleared)
    {
        std::string rawSnap;
        {
            std::lock_guard<std::mutex> lk(raw.mu);
            rawSnap = raw.bytes;
        }
        WriteRawFile(rawPath, rawSnap);

        report.failPhase = setupExit == 0 ? "setup_echo_not_cleared" : "setup_child_failed";
        verdict = "FAIL";
        if (setupExit == 0)
        {
            std::printf("FAIL: setup reported failure or missing SETUP_ECHO_CLEARED=1 (exit=%lu)\n",
                        static_cast<unsigned long>(setupExit));
        }
        else
        {
            std::printf("FAIL: setup child failed (exit=%lu)\n", static_cast<unsigned long>(setupExit));
        }
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

  report.gapReaderUsable = !readFailed.load(std::memory_order_relaxed);
    if (gotEOFOnce.load(std::memory_order_relaxed))
        report.gapReaderNote = "ReadFile returned zero bytes at least once after setup exit (reader continued)";
    else
        report.gapReaderNote = "No zero-byte ReadFile before second attach";

    if (readFailed.load(std::memory_order_relaxed))
    {
        report.failPhase = "reader_failed_after_setup";
        report.gapReaderUsable = false;
        verdict = "FAIL";
        std::printf("FAIL: output reader failed after setup exit\n");
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

    if (overallExpired())
    {
        report.failPhase = "overall_timeout_before_inspect";
        verdict = "FAIL";
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

    PROCESS_INFORMATION inspectPi{};
    if (!LaunchAttachedChild(inspectExe, si, inspectPi))
    {
        report.failPhase = "launch_inspect";
        verdict = "FAIL";
        std::printf("FAIL: launch inspect child (%lu)\n", GetLastError());
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }
    report.inspectCreated = true;
    hInspectProc = inspectPi.hProcess;
    hInspectThread = inspectPi.hThread;

    if (!WaitForRawSubstring(raw, kReady, kPhaseWaitMs))
    {
        report.failPhase = "ready_timeout";
        verdict = "FAIL";
        std::printf("FAIL: READY_FOR_INPUT not observed\n");
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

    {
        std::lock_guard<std::mutex> lk(raw.mu);
        bool found = false;
        report.inspectMode = ParseHexKey(raw.bytes, "INSPECT_MODE=", found);
        const bool echoSet = raw.bytes.find("INSPECT_ECHO_INPUT_SET=1") != std::string::npos;
        const bool echoClear = raw.bytes.find("INSPECT_ECHO_INPUT_SET=0") != std::string::npos;
        if (echoClear)
            report.inspectEchoInputSet = false;
        else if (echoSet)
            report.inspectEchoInputSet = true;
        (void)found;
    }

    const std::string inputPayload = std::string(kInputMarker) + "\r";
    if (!SendAll(hPipeWrite, inputPayload.data(), inputPayload.size()))
    {
        report.failPhase = "send_input";
        verdict = "FAIL";
        std::printf("FAIL: WriteFile to ConPTY input failed (%lu)\n", GetLastError());
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }
    report.inputSent = true;

    const DWORD inspectWait = WaitBounded(hInspectProc, kPhaseWaitMs);
    if (inspectWait != WAIT_OBJECT_0)
    {
        report.failPhase = "inspect_wait_timeout";
        verdict = "FAIL";
        std::printf("FAIL: inspect child wait timeout\n");
        cleanup();
        WriteReportFile(reportPath, report, verdict.c_str());
        return 1;
    }

    DWORD inspectExit = 1;
    GetExitCodeProcess(hInspectProc, &inspectExit);
    report.inspectExitCode = inspectExit;
  report.inputReachedChild = (inspectExit == 0);

    CloseHandle(hInspectThread);
    hInspectThread = INVALID_HANDLE_VALUE;
    CloseHandle(hInspectProc);
    hInspectProc = INVALID_HANDLE_VALUE;
    report.inspectReaped = true;

    std::string rawCopy;
    {
        std::lock_guard<std::mutex> lk(raw.mu);
        rawCopy = raw.bytes;
    }
    WriteRawFile(rawPath, rawCopy);

    report.markerInRawOutput = rawCopy.find(kInputMarker) != std::string::npos;
    report.ackInRawOutput = rawCopy.find(kAck) != std::string::npos;

    const bool pass =
        report.conptyCreated && report.setupCreated && report.setupEchoCleared && report.setupReaped &&
        report.gapReaderUsable && report.inspectCreated && !report.inspectEchoInputSet &&
        report.inputSent && report.inputReachedChild && !report.markerInRawOutput &&
        report.ackInRawOutput && report.inspectReaped;

    if (pass)
        verdict = "PASS";
    else
    {
        verdict = "FAIL";
        report.failPhase = "pass_criteria";
    }

    cleanup();
    WriteReportFile(reportPath, report, verdict.c_str());

    std::printf("sequential_mode_persist: %s\n", verdict.c_str());
    std::printf("  setup_exit=%lu inspect_exit=%lu inspect_mode=0x%08lx echo_set=%d\n",
                static_cast<unsigned long>(report.setupExitCode),
                static_cast<unsigned long>(report.inspectExitCode), report.inspectMode,
                report.inspectEchoInputSet ? 1 : 0);
    std::printf("  marker_in_raw=%d ack_in_raw=%d\n", report.markerInRawOutput ? 1 : 0,
                report.ackInRawOutput ? 1 : 0);
    std::printf("  report: %ls\n", reportPath.c_str());
    std::printf("  raw:    %ls\n", rawPath.c_str());
    std::printf("\nRuntime status: execute this binary from CMD to confirm PASS (not claimed by build alone).\n");

    return pass ? 0 : 1;
}