# arduino_monitor_noecho_probe — manual test

Disposable experiment only. Do not ship with Code::Blocks.

## Build (from this directory)

```bat
g++ -O2 -std=c++17 -municode -Wall -Wextra ^
  -o arduino_monitor_noecho_probe.exe main.cpp -lkernel32
```

## Preconditions

- Windows 10 1809+ (ConPTY).
- Arduino CLI **without** `--raw` (e.g. 0.31.0).
- User authorizes opening the serial port.
- ConPTY host: preserved modified EchoCon under
  `src/tools/ConPtyProof/noecho/` (build `EchoCon.sln`, Release \| x64).
  Optional external working copy:
  `D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon`.

## Step 1 — Verify launcher console-mode logic (no hardware)

Set environment variables (preserved EchoCon reads these):

```bat
set ECHOCON_PROBE_EXE=L:\path\codeblocks-macos\src\tools\ArduinoMonitorNoEchoProbe\arduino_monitor_noecho_probe.exe
set ECHOCON_ARDUINO_CLI_EXE=C:\path\arduino-cli.exe
set ECHOCON_SERIAL_PORT=COM3
```

Run `EchoCon.exe` from a normal console. Inspect:

`%TEMP%\arduino_monitor_noecho_probe_diag.log`

Expect:

- `SetConsoleMode: success, ENABLE_ECHO_INPUT cleared.`
- Readback mode without `ENABLE_ECHO_INPUT` (bit 0x0004 clear).
- If `GetConsoleMode` / `SetConsoleMode` fails → experiment **FAIL** for ConPTY unless hosted correctly.

## Step 2 — Baseline (direct arduino-cli in ConPTY)

For baseline only, temporarily change preserved `EchoCon.cpp` child command to direct CLI
(`arduino-cli monitor -p COMx -c baudrate=9600 -q`) or use an unmodified upstream EchoCon build.

In the parent CMD console (EchoCon forwards keyboard to ConPTY), send a unique string not printed by firmware.
Note whether that string appears in `%TEMP%\echocon_conpty_output.bin` and on the forwarded console output.

## Step 3 — Modified (probe in ConPTY)

Use preserved EchoCon with `ECHOCON_PROBE_EXE` / `ECHOCON_ARDUINO_CLI_EXE` / `ECHOCON_SERIAL_PORT`
(step 1). Repeat the same Send test.

Inspect `%TEMP%\echocon_conpty_output.bin` for the test marker (see `../ConPtyProof/noecho/RUNTIME_EVIDENCE.md`).

**PASS signal:** Arduino serial output still appears; unique Send string does **not** appear as local echo in output.

**FAIL signal:** Echo behaves like baseline.

## Step 4 — Input semantics (if Step 3 promising)

Exercise Send with None, LF, CR, CRLF. Confirm bytes reach the board. Check Ctrl+C ends monitor (may differ from raw mode).

## Production integration note

`TerminalSession::Close()` only terminates its **direct** child (`TerminateProcess` on `m_childProcess` in `conpty_session_win.cpp`). If the direct child is this launcher, `arduino-cli` is a **grandchild** and may survive launcher kill unless policy adds a job object or chain wait — record as integration risk.