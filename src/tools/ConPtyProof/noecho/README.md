# ConPTY Arduino monitor — no-echo feasibility proof

Disposable **experiment preservation only**. Not linked into Code::Blocks production,
the Arduino plugin, `TerminalSession`, or Program Console.

## Components

| Piece | Path |
|-------|------|
| ConPTY host (modified Microsoft EchoCon) | `EchoCon/` |
| No-echo launcher | `../../ArduinoMonitorNoEchoProbe/` |
| Runtime evidence write-up | `RUNTIME_EVIDENCE.md` |
| Upstream attribution | `PROVENANCE.md`, `../LICENSE` (MIT), `upstream-readme.md` |

## Local modifications to EchoCon (vs upstream)

Upstream behavior: ConPTY session + **output** pipe listener → parent console.

Local additions (Code::Blocks experiment, not Microsoft):

- Launch `arduino_monitor_noecho_probe.exe` instead of `arduino-cli` directly.
- Environment-driven serial port and tool paths (no hardcoded COM port).
- `ConsoleToPipeForwarder`: parent keyboard → ConPTY **input** pipe.
- Raw ConPTY output capture → `%TEMP%\echocon_conpty_output.bin` (before CMD forward).
- Wait on monitor child process (`hProcess`) instead of short ping timeout.

Mechanism under test: child clears `ENABLE_ECHO_INPUT` before `arduino-cli monitor`
(see launcher `main.cpp`; do not change for archival copies).

## Build EchoCon

Visual Studio 2022+ (v143), Release \| x64:

```bat
msbuild EchoCon.sln /p:Configuration=Release /p:Platform=x64
```

Output (gitignored): `x64\Release\EchoCon.exe`

## Build launcher

```bat
cd ..\..\ArduinoMonitorNoEchoProbe
g++ -O2 -std=c++17 -municode -Wall -Wextra -o arduino_monitor_noecho_probe.exe main.cpp -lkernel32
```

## Run (user-authorized hardware)

Required environment variables:

```bat
set ECHOCON_PROBE_EXE=D:\path\codeblocks-macos\src\tools\ArduinoMonitorNoEchoProbe\arduino_monitor_noecho_probe.exe
set ECHOCON_ARDUINO_CLI_EXE=D:\path\arduino-cli.exe
set ECHOCON_SERIAL_PORT=COMx
```

From a CMD console:

```bat
x64\Release\EchoCon.exe
```

Diagnostics:

- `%TEMP%\arduino_monitor_noecho_probe_diag.log` — console mode / child launch
- `%TEMP%\echocon_conpty_output.bin` — raw ConPTY output bytes

See `RUNTIME_EVIDENCE.md` for recorded **FEASIBILITY PASS — USER** results.

## External reference copy

Active development may continue under:

`D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon`

This directory is the **preserved** snapshot for the Code::Blocks repository.