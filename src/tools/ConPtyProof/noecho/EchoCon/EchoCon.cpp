// EchoCon.cpp : Entry point for the EchoCon Pseudo-Console sample application.
// Copyright © 2018, Microsoft
//
// Local modifications for Code::Blocks ConPTY no-echo feasibility (see ../README.md).
// Microsoft did not author those modifications.

#include "stdafx.h"
#include <Windows.h>
#include <process.h>
#include <stdio.h>

// Forward declarations
HRESULT CreatePseudoConsoleAndPipes(HPCON*, HANDLE*, HANDLE*);
HRESULT InitializeStartupInfoAttachedToPseudoConsole(STARTUPINFOEX*, HPCON);
void __cdecl PipeListener(LPVOID);
void __cdecl ConsoleToPipeForwarder(LPVOID pipe);

namespace
{
    volatile long g_forwardConsoleInput = 0;
    HANDLE g_conptyOutputCapture{ INVALID_HANDLE_VALUE };

    bool OpenConPtyOutputCapture()
    {
        wchar_t tempDir[MAX_PATH]{};
        if (GetTempPathW(_countof(tempDir), tempDir) == 0)
        {
            fwprintf(stderr, L"ConPTY capture: GetTempPathW failed (%lu).\n", GetLastError());
            return false;
        }

        wchar_t capturePath[MAX_PATH]{};
        if (swprintf_s(capturePath, L"%sechocon_conpty_output.bin", tempDir) <= 0)
        {
            fwprintf(stderr, L"ConPTY capture: path construction failed.\n");
            return false;
        }

        g_conptyOutputCapture = CreateFileW(
            capturePath,
            GENERIC_WRITE,
            FILE_SHARE_READ,
            nullptr,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);

        if (g_conptyOutputCapture == INVALID_HANDLE_VALUE)
        {
            fwprintf(stderr,
                     L"ConPTY capture: CreateFileW failed (%lu) for %s\n",
                     GetLastError(),
                     capturePath);
            return false;
        }

        fwprintf(stderr, L"ConPTY raw capture file: %s\n", capturePath);
        return true;
    }

    void WriteConPtyCaptureBytes(const char* data, DWORD len)
    {
        if (g_conptyOutputCapture == INVALID_HANDLE_VALUE || data == nullptr || len == 0)
            return;

        DWORD offset{ 0 };
        while (offset < len)
        {
            DWORD written{ 0 };
            if (!WriteFile(g_conptyOutputCapture, data + offset, len - offset, &written, nullptr)
                || written == 0)
            {
                break;
            }
            offset += written;
        }
    }

    void CloseConPtyOutputCapture()
    {
        if (g_conptyOutputCapture == INVALID_HANDLE_VALUE)
            return;
        FlushFileBuffers(g_conptyOutputCapture);
        CloseHandle(g_conptyOutputCapture);
        g_conptyOutputCapture = INVALID_HANDLE_VALUE;
    }

    constexpr wchar_t kProbeEnvVar[] = L"ECHOCON_PROBE_EXE";
    constexpr wchar_t kCliEnvVar[] = L"ECHOCON_ARDUINO_CLI_EXE";
    constexpr wchar_t kSerialPortEnvVar[] = L"ECHOCON_SERIAL_PORT";
    constexpr int kMonitorBaud = 9600;

    bool GetEnvString(const wchar_t* name, wchar_t* out, size_t outCount)
    {
        const DWORD n = GetEnvironmentVariableW(name, out, static_cast<DWORD>(outCount));
        return n > 0 && n < outCount;
    }

    bool BuildProbeChildCommand(wchar_t* out, size_t outCount)
    {
        wchar_t probePath[MAX_PATH * 4]{};
        if (!GetEnvString(kProbeEnvVar, probePath, _countof(probePath)))
        {
            fwprintf(stderr,
                     L"Set %ls to the absolute path of arduino_monitor_noecho_probe.exe.\n",
                     kProbeEnvVar);
            return false;
        }

        wchar_t cliPath[MAX_PATH * 4]{};
        if (!GetEnvString(kCliEnvVar, cliPath, _countof(cliPath)))
        {
            fwprintf(stderr,
                     L"Set %ls to the absolute path of arduino-cli.exe.\n",
                     kCliEnvVar);
            return false;
        }

        wchar_t port[64]{};
        if (!GetEnvString(kSerialPortEnvVar, port, _countof(port)))
        {
            fwprintf(stderr,
                     L"Set %ls to the current serial port (e.g. COM3).\n",
                     kSerialPortEnvVar);
            return false;
        }

        const int written = swprintf_s(
            out,
            outCount,
            L"\"%s\" \"%s\" %s %d",
            probePath,
            cliPath,
            port,
            kMonitorBaud);

        return written > 0 && static_cast<size_t>(written) < outCount;
    }
}

int main()
{
    wchar_t szCommand[4096]{};
    if (!BuildProbeChildCommand(szCommand, _countof(szCommand)))
        return EXIT_FAILURE;

    fwprintf(stderr, L"EchoCon child command: %s\n", szCommand);

    HRESULT hr{ E_UNEXPECTED };
    HANDLE hConsole = { GetStdHandle(STD_OUTPUT_HANDLE) };

    // Enable Console VT Processing
    DWORD consoleMode{};
    GetConsoleMode(hConsole, &consoleMode);
    hr = SetConsoleMode(hConsole, consoleMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)
        ? S_OK
        : GetLastError();
    if (S_OK == hr)
    {
        HPCON hPC{ INVALID_HANDLE_VALUE };

        //  Create the Pseudo Console and pipes to it
        HANDLE hPipeIn{ INVALID_HANDLE_VALUE };
        HANDLE hPipeOut{ INVALID_HANDLE_VALUE };
        hr = CreatePseudoConsoleAndPipes(&hPC, &hPipeIn, &hPipeOut);
        if (S_OK == hr)
        {
            if (!OpenConPtyOutputCapture())
                fwprintf(stderr, L"ConPTY capture disabled; console forwarding continues.\n");

            // Output: ConPTY -> parent console (Microsoft sample behavior).
            InterlockedExchange(&g_forwardConsoleInput, 1);
            HANDLE hPipeListenerThread{ reinterpret_cast<HANDLE>(_beginthread(PipeListener, 0, hPipeIn)) };
            // Input: parent console keyboard -> ConPTY (required for interactive monitor).
            HANDLE hPipeWriterThread{
                reinterpret_cast<HANDLE>(_beginthread(ConsoleToPipeForwarder, 0, hPipeOut)) };

            // Initialize the necessary startup info struct
            STARTUPINFOEX startupInfo{};
            if (S_OK == InitializeStartupInfoAttachedToPseudoConsole(&startupInfo, hPC))
            {
                // Launch no-echo probe (spawns arduino-cli monitor inside ConPTY)
                PROCESS_INFORMATION piClient{};
                hr = CreateProcess(
                    NULL,
                    szCommand,
                    NULL,
                    NULL,
                    FALSE,
                    EXTENDED_STARTUPINFO_PRESENT,
                    NULL,
                    NULL,
                    &startupInfo.StartupInfo,
                    &piClient)
                    ? S_OK
                    : GetLastError();

                if (S_OK == hr)
                {
                    WaitForSingleObject(piClient.hProcess, INFINITE);
                    Sleep(500);
                }

                // --- CLOSEDOWN ---

                InterlockedExchange(&g_forwardConsoleInput, 0);
                HANDLE hConsoleInStop{ GetStdHandle(STD_INPUT_HANDLE) };
                if (hConsoleInStop != INVALID_HANDLE_VALUE)
                    CancelIoEx(hConsoleInStop, nullptr);
                WaitForSingleObject(hPipeWriterThread, 2000);

                CloseHandle(piClient.hThread);
                CloseHandle(piClient.hProcess);

                DeleteProcThreadAttributeList(startupInfo.lpAttributeList);
                free(startupInfo.lpAttributeList);
            }

            CloseConPtyOutputCapture();

            ClosePseudoConsole(hPC);

            if (INVALID_HANDLE_VALUE != hPipeOut) CloseHandle(hPipeOut);
            if (INVALID_HANDLE_VALUE != hPipeIn) CloseHandle(hPipeIn);
        }
    }

    return S_OK == hr ? EXIT_SUCCESS : EXIT_FAILURE;
}

HRESULT CreatePseudoConsoleAndPipes(HPCON* phPC, HANDLE* phPipeIn, HANDLE* phPipeOut)
{
    HRESULT hr{ E_UNEXPECTED };
    HANDLE hPipePTYIn{ INVALID_HANDLE_VALUE };
    HANDLE hPipePTYOut{ INVALID_HANDLE_VALUE };

    if (CreatePipe(&hPipePTYIn, phPipeOut, NULL, 0) &&
        CreatePipe(phPipeIn, &hPipePTYOut, NULL, 0))
    {
        COORD consoleSize{};
        CONSOLE_SCREEN_BUFFER_INFO csbi{};
        HANDLE hConsole{ GetStdHandle(STD_OUTPUT_HANDLE) };
        if (GetConsoleScreenBufferInfo(hConsole, &csbi))
        {
            consoleSize.X = csbi.srWindow.Right - csbi.srWindow.Left + 1;
            consoleSize.Y = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
        }

        hr = CreatePseudoConsole(consoleSize, hPipePTYIn, hPipePTYOut, 0, phPC);

        if (INVALID_HANDLE_VALUE != hPipePTYOut) CloseHandle(hPipePTYOut);
        if (INVALID_HANDLE_VALUE != hPipePTYIn) CloseHandle(hPipePTYIn);
    }

    return hr;
}

HRESULT InitializeStartupInfoAttachedToPseudoConsole(STARTUPINFOEX* pStartupInfo, HPCON hPC)
{
    HRESULT hr{ E_UNEXPECTED };

    if (pStartupInfo)
    {
        size_t attrListSize{};

        pStartupInfo->StartupInfo.cb = sizeof(STARTUPINFOEX);

        InitializeProcThreadAttributeList(NULL, 1, 0, &attrListSize);

        pStartupInfo->lpAttributeList =
            reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(malloc(attrListSize));

        if (pStartupInfo->lpAttributeList
            && InitializeProcThreadAttributeList(pStartupInfo->lpAttributeList, 1, 0, &attrListSize))
        {
            hr = UpdateProcThreadAttribute(
                pStartupInfo->lpAttributeList,
                0,
                PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
                hPC,
                sizeof(HPCON),
                NULL,
                NULL)
                ? S_OK
                : HRESULT_FROM_WIN32(GetLastError());
        }
        else
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
        }
    }
    return hr;
}

void __cdecl PipeListener(LPVOID pipe)
{
    HANDLE hPipe{ pipe };
    HANDLE hConsole{ GetStdHandle(STD_OUTPUT_HANDLE) };

    const DWORD BUFF_SIZE{ 512 };
    char szBuffer[BUFF_SIZE]{};

    DWORD dwBytesWritten{};
    DWORD dwBytesRead{};
    BOOL fRead{ FALSE };
    do
    {
        fRead = ReadFile(hPipe, szBuffer, BUFF_SIZE, &dwBytesRead, NULL);

        if (fRead && dwBytesRead > 0)
        {
            WriteConPtyCaptureBytes(szBuffer, dwBytesRead);
            WriteFile(hConsole, szBuffer, dwBytesRead, &dwBytesWritten, NULL);
        }

    } while (fRead && dwBytesRead >= 0);
}

void __cdecl ConsoleToPipeForwarder(LPVOID pipe)
{
    HANDLE hPipeOut{ pipe };
    HANDLE hConsoleIn{ GetStdHandle(STD_INPUT_HANDLE) };

    constexpr DWORD kBuffSize{ 512 };
    char buffer[kBuffSize]{};

    while (InterlockedCompareExchange(&g_forwardConsoleInput, 1, 1) == 1)
    {
        DWORD bytesRead{ 0 };
        const BOOL ok = ReadFile(hConsoleIn, buffer, kBuffSize, &bytesRead, nullptr);
        if (!ok || bytesRead == 0)
            break;

        DWORD bytesWritten{ 0 };
        DWORD offset{ 0 };
        while (offset < bytesRead)
        {
            const DWORD chunk = bytesRead - offset;
            if (!WriteFile(hPipeOut, buffer + offset, chunk, &bytesWritten, nullptr) || bytesWritten == 0)
                return;
            offset += bytesWritten;
        }
    }
}