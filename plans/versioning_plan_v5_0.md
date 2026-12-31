# Android Arduino Wizard v5.0

## Executive summary
Goal: enable a native Code::Blocks build on Android ARM64 (Termux + Termux:X11 + XFCE) to run the existing Arduino project wizard and its Arduino Serial Monitor integration against a native Android/Termux toolchain and USB->PTY bridge.

This plan focuses on making the existing architecture work end-to-end:

1. Wizard generates an Arduino-managed project with `sketch.yaml` (`default_fqbn`) and a build target that runs `arduino-cli compile`.
2. Upload uses the existing Arduino Runner workflow (`arduino-cli upload`).
3. Serial Monitor uses the existing Arduino Serial Monitor pane which currently runs `arduino-cli monitor` as a subprocess and populates its port list from `arduino-cli board list --format json`.
4. PTY bridging must be preserved (no replacement of the working bridge), while Arduino discovery may need Android-aware adjustments to surface `/dev/pts/N` ports.

This plan is implementation-oriented: each milestone includes concrete implementation tasks and concrete validation commands (or explicit `TO VERIFY` markers where terminal syntax is not yet established).

## Document authority and status (2026-12-31)

| Role | Document |
|------|----------|
| **Current working runtime** (architecture, provenance, validation matrix) | [reports/android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md) |
| **USB manager, discovery patch, A4–A10 execution record** | [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md), [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) |
| **This file (`versioning_plan_v5_0.md`)** | Original **M1–M8 roadmap**, M1 experiment notebook, and Code::Blocks-centric acceptance targets — **not** the live status board for manager/discovery work |

Milestone outcomes achieved **outside** the narrative of this file (tablet / v5.0A) are summarized under each **M2–M8** heading below. Prefer the runtime reference for “what works today.”

## Objective and final acceptance criteria
Final acceptance criteria (milestone-gated):

1. `arduino-cli board list --format json` initializes on Android without builtin tool flavor/download errors.
2. Code::Blocks can build a Circuit Playground Express sketch using the wizard-generated `sketch.yaml`.
3. Code::Blocks can upload a sketch through the existing bootloader tooling (safety gates before first firmware write).
4. Code::Blocks Arduino Serial Monitor connects to the active USB->PTY bridge PTY and receives:
   - periodic `Hello World`
   - `ping` (lowercase + LF) -> `pong`
5. PTY numbering remains dynamic; the system must not hard-code `/dev/pts/0`.

Non-goals for this plan:
- Bootloader replacement is explicitly out of scope.
- Replacing Arduino CLI with a Code::Blocks-specific serial stack is out of scope.

## WIZARD BOARD SELECTION: PRESERVE UNO FALLBACK

The existing Arduino Wizard does not require a physically connected board to create a project.
When no board is detected, the wizard intentionally falls back to Arduino Uno settings.
This behavior must be preserved on Android.

Inspect the existing implementation in:
- `src/plugins/scriptedwizard/resources/arduino/wizard.script`
and relevant helper functions.

Clarifications for this v5.0 plan:
1. A connected physical board is not required to create an Arduino project.
2. When no board is detected, preserve the existing Arduino Uno default/fallback behavior.
3. Do not automatically select Circuit Playground Express merely because Android is the host.
4. When the Circuit Playground Express is detected and selected, use its correct FQBN:
   - `adafruit:samd:adafruit_circuitplayground_m0`
5. Preserve existing macOS and Windows wizard behavior.
6. Do not redesign the wizard's board selection UI unless a concrete Android compatibility issue demonstrates that a change is necessary.

Important distinction:
“No physical board detected” and “Arduino CLI initialization failed” are not equivalent conditions.
The plan must specify how these conditions are distinguished during validation:
- “No physical board detected”: wizard can proceed with Uno fallback without surfacing an Arduino CLI initialization failure.
- “Arduino CLI initialization failed”: wizard must surface the CLI initialization failure distinctly (and must not silently hide it behind the Uno fallback).

## Existing verified baseline to preserve

**Note (2026-12-31):** Subsections below mix **long-lived baselines** with **pre–M1 / pre–v5.0A tablet evidence**. Post–A10 facts (CLI init, CPX `board list`, manager + patched discovery) live in the [runtime reference](../reports/android_arduino_runtime_reference.md) §1.4 and §11.

### Native Code::Blocks
- Code::Blocks runs natively on Android ARM64.
- Environment: Termux, Termux:X11, XFCE, GTK3, native Clang.
- Verified: GUI startup, C++ editing, compilation, execution, and integrated Build and Run.

### Arduino CLI (tablet)
- **Historical (pre–M1 natives, captured at M1 opening):** init failed with builtin flavor matching for `GOOS=android` — `no versions available for the current OS` for tools including `serial-monitor`, `serial-discovery`, `mdns-discovery`; missing `packages/builtin/tools` under the CLI data dir.
- **Current (v5.0A / A10 — see runtime reference):** five native builtins installed under `~/packages/builtin/tools/`; **`arduino-cli board list --format json`** init and CPX PTY discovery **VERIFIED** with patched **serial-discovery** + **android_usb_serial** manager (A10).
- **Source tree (tablet, verified 2026-12-31):** `$HOME/arduino-cli` on `master` at **`969ba18d7fe0fa5deb77f8f6859936814e008e78`**; native build command recorded as **`go build -o arduino-cli`**. Installed `~/.local/bin/arduino-cli` **commit identity not established** (runtime reference §7.1).

### USB communication and PTY bridge
- Working USB→PTY bridge (Termux:API **`termux-usb`**, **`ptyserial`** + **libusbuart**; production stack in **android_usb_serial** — runtime reference §4.2, §5).
- Verified bidirectional application-mode CDC via PTY (Hello World; **`ping`/`pong`** — PTY-S2 baseline and manager-mediated sessions per v5.0A archive).
- The working bridge must be preserved; do not replace with stock Linux **`ttyACM`** assumptions.

### Remote access
- SSH commands can be executed via `ssh android-tablet ...`.

## Current architecture (what exists in the repository)

### Wizard: Arduino project scaffolding and CLI integration
Primary wizard code:
- `src/plugins/scriptedwizard/resources/arduino/wizard.script`

Wizard responsibilities and verified mechanics:
- Board discovery UI uses:
  - `arduino-cli board list --format json`
  - function: `ArduinoDiscoverBoardsForWizard()`
  - JSON parsing looks for `detected_ports` and `matching_boards[].fqbn` (candidates).
- Project generation:
  - `GetGeneratedFile(1)` writes `sketch.yaml` with `default_fqbn: <ArduinoSelectedFqbn>`.
- Build command:
  - `SetupProject()` sets build target command to:
    - `arduino-cli compile --build-path build --libraries libraries`

CPX-specific template selection is present in the wizard:
- `GetGeneratedFile(0)` selects `files-template-cpx-neopixel` when `ArduinoSelectedFqbn == ArduinoCpxFqbn`.

Note: this plan assumes CPX template output is already correct for the current v5.0 branch; if it is not, M1/M2/M5 will reveal it quickly during validation.

### Code::Blocks Arduino plugin: Serial Monitor
Primary Serial Monitor code:
- `src/plugins/arduino/ArduinoSerialMonitorPane.cpp` / `.h`
- `src/plugins/arduino/ArduinoSerialMonitorSession.cpp` / `.h`
- `src/plugins/arduino/ArduinoMonitorProcess.cpp` / `.h`
- `src/plugins/arduino/arduino_cli_shared.cpp` / `.h`

Verified behavior:
1. Port dropdown is populated from `arduino-cli board list --format json`:
   - function: `ExecuteArduinoBoardList()` runs `arduino-cli board list --format json`
   - function: `CollectSerialPortsFromBoardListJson()` parses `detected_ports[].port.address`
2. Monitor connection currently starts Arduino CLI monitor as a subprocess:
   - non-Windows command constructed in `ArduinoSerialMonitorSession::Connect()`:
     - `"<arduino-cli>" monitor -p "<port>" -c baudrate=<baud> -q`
   - there is no explicit `--protocol serial` and no explicit `--fqbn` passed by the monitor command today.

### Code::Blocks Arduino plugin: Build/Upload
Primary Runner code:
- `src/plugins/arduino/ArduinoRunner.cpp` / `.h`

Verified behavior:
1. Runner reads project `sketch.yaml` `default_fqbn`:
   - helper: `ReadSketchDefaultFqbn()` (in `arduino_cli_shared.cpp`)
2. Runner runs `arduino-cli board list --format json` and matches `default_fqbn` to `matching_boards[].fqbn`.
3. Upload command constructed by Runner:
   - `arduino-cli upload --input-dir "<artifactDir>" -p "<port>"`
   - the port is derived from `detected_ports[].port.address`
   - the FQBN is expected to come from the project/build context (wizard-generated files).

### Android scripts in the repository
- `android/launch-codeblocks.sh` starts Termux:X11 (`termux-x11 :1 ...`) and launches Code::Blocks.
- `android/test_USB_com_Adafruit.cpp` tests Termux USB->libusb using `TERMUX_USB_FD` and prints USB descriptor and bulk transfer behavior.

### Previous v4.x Arduino wizard and serial monitor plans referenced
- `plans/versioning_plan_v4_10A.md`: CPX in Arduino project wizard (macOS) and wizard policy.
- `plans/versioning_plan_v4_10B.md`: CPX in Arduino project wizard (Windows) and behavior parity expectations.
- `plans/versioning_plan_v4_4.md`: Arduino wizard + CLI integration (Arduino build path).
- `plans/versioning_plan_v4_4_1.md`: Arduino Serial Monitor standalone facility details (dockable UI + monitor subprocess design).

## Target architecture (what to implement)

### Android-aware compatibility strategy
1. Fix Arduino CLI builtin tool compatibility for `GOOS=android` so initialization works:
   - ensure builtin tool selection (flavor matching) can resolve tool artifacts for Android hosts.
   - do not assume Linux binaries are runnable on Termux/Android without evidence (see M1 unknowns).
2. Make Serial Monitor robust against board discovery limitations:
   - Serial Monitor should be able to connect using explicit PTY paths even if discovery does not list `/dev/pts/*`.
   - Prefer bypassing discovery for monitor open by using `arduino-cli monitor` flags that avoid `board list` when possible (`--protocol serial` and possibly `--fqbn` if needed).
3. After monitor connects by explicit PTY, enhance discovery so `/dev/pts/N` created by the bridge is listed in the dropdown without listing arbitrary terminal PTYs:
   - use an Android-specific discovery extension or an explicit bridge registration mechanism.
   - **Implemented (v5.0A):** patched **serial-discovery@1.5.2** + manager IPC **`LIST_PORTS`** (not arbitrary `/dev/pts` scan). **M4** acceptance partially met on tablet (A10); Linux **G3-R** regression still open (runtime reference).

## Confirmed blockers (historical evidence; resolution status)

These blockers motivated **M1** and early **M2** design. **B1** and **B2** are **addressed on the reference tablet** for the validated CPX discovery path (A10); final wizard/Code::Blocks milestones **M5–M8** remain open.

### Blocker B1: Arduino CLI builtin tool initialization fails on GOOS=android
**Original evidence (tablet, pre–M1 natives):**
- `arduino-cli board list --format json` returns warnings:
  - `Error downloading builtin:<tool>@<ver>: no versions available for the current OS`
- Consequences:
  - missing `packages/builtin/tools` directory
  - `discovery builtin:<tool> not installed`

**Resolution (2026-12-31):** Native Termux builds installed for all five indexed builtins; CLI init gate passes for **`board list`** (A10). Details: runtime reference Appendix A; v5.0A A10.

### Blocker B2: Serial discovery is USB-oriented; PTY-only exposure may not be discoverable
**Original evidence** (upstream tool behavior; code inspection at M1-E):
- Arduino builtin `serial-discovery` uses a USB-focused filter and port name regex that does not include `pts/*`.

Impact (original plan):
- PTY may work for monitoring once a port path is known.
- `board list`/dropdown discovery may still be empty until PTY discovery is extended.

**Resolution (2026-12-31):** Patched **serial-discovery** polls **android_usb_serial_manager** IPC; A10 **VERIFIED** CPX **`detected_ports`** with PTY + vid/pid. Unpatched M1 binary retained as **`.m1-pre-a10.bak`** rollback.

## Key architectural decisions

1. Preserve the existing Arduino wizard -> `arduino-cli compile` -> Arduino Runner upload architecture.
2. Preserve the Arduino Serial Monitor subprocess architecture:
   - monitor subprocess owned by `ArduinoSerialMonitorSession`.
3. Preserve the working USB->PTY bridge.
4. Android-specific changes must be guarded:
   - in C++ use `#if defined(__ANDROID__)` and avoid using `__linux__` alone.
   - in Go use `runtime.GOOS == "android"` or build tags that explicitly include `android`.

## Compact milestone summary table

| Milestone | Outcome gate | Investigation | Implementation | Validation |
|-----------:|--------------|---------------|------------------|------------|
| M1 | builtin tools compatibility strategy chosen; native Android builds for required builtin tools | Yes | None (tool build/install experiments only) | Yes (per-tool native build/install + filesystem installedness; Arduino CLI init deferred to M2) |
| M2 | `arduino-cli board list` initializes on Android | Yes | Implement | Yes (init only) |
| M3 | `arduino-cli monitor` can communicate via explicit PTY | Yes | Implement | Yes (Hello World, ping/pong) |
| M4 | discovery lists only bridge PTYs | Yes | Implement | Yes (dropdown contents) |
| M5 | Code::Blocks UI connects and exchanges ping/pong | No (assumes M3/M4) | Implement | Yes (full UI) |
| M6 | wizard compile works for CPX on Android | Yes | Implement | Yes (compile-only) |
| M7 | upload works through existing bootloader (safety gated) | Yes | Implement | Yes (explicit approval) |
| M8 | end-to-end wizard flow | Yes | Implement | Yes (full workflow) |

**Milestone status snapshot (2026-12-31, tablet / v5.0A):** **M1** complete in this file. **M2** init + **`board list`** **VERIFIED** (A10). **M4** PTY listing for CPX **VERIFIED** (A10). **M3** monitor invoked, **PTY I/O NOT TESTED** (blocked at FQBN/platform). **M5–M8** **NOT TESTED** / not satisfied. Authoritative detail: [runtime reference](../reports/android_arduino_runtime_reference.md) §1.4, §11–§12.

## Milestones (M1-M8)

========================================================
M1: Native Arduino CLI builtin tool compatibility
========================================================

Objective
- Determine the minimum evidence-backed approach to make Arduino CLI builtin tools runnable on Android Termux for the required tool versions:
  - `serial-monitor` 0.15.0
  - `serial-discovery` 1.5.2
  - `mdns-discovery` 1.1.0
  - `dfu-discovery` 0.1.2
   - `ctags` 5.8-arduino12

### Investigation
Existing evidence
- Tablet failure:
  - “no versions available for the current OS” when Arduino CLI tries to download builtin tool flavors.
- Flavor matching currently fails because `runtime.GOOS == android` does not match existing flavor mapping.
- builtin tool package index appears to provide Linux hosts but not Android hosts.

Unknowns
1. Whether the downloaded Linux artifacts run under Android/Termux Bionic (glibc vs bionic assumptions).
2. Which builtin tools are strictly required for the earliest Serial Monitor milestone.
3. Go build constraints for builtin tools on android (whether tools can be compiled natively for android/arm64 inside Termux, without changing CLI broadly).

Investigation tasks
1. Inspect Arduino CLI code paths:
   - `internal/arduino/cores/tools.go` (flavor matching)
   - `internal/arduino/cores/packagemanager/download.go` (error reporting / selection)
   - `internal/arduino/cores/packagemanager/loader.go` (builtin discovery tool install dirs)
   - `internal/cli/configuration/configuration.go` (data dir defaults and `ARDUINO_DATA_DIR` behavior)
2. Inspect builtin tool repos (source-level):
   - `serial-monitor` (port open, termios, DTR/RTS handling)
   - `serial-discovery` (USB enumeration; whether PTY listing is possible)
   - `mdns-discovery` (whether Android can run it or whether it is optional for this CPX path)
3. Determine the authoritative installed tool inventory on the tablet:
   - list `$HOME/package_index.json` builtin tool systems hosts
   - verify `$ARDUINO_DATA_DIR/packages/builtin/tools` contents once M2 work begins
4. Establish evidence strategy for tool compatibility:
   - Prefer native Termux compilation for tools when feasible.
   - Only reuse Linux tool artifacts after verifying they run on Android.

### M1-A (serial-monitor 0.15.0): source identity + Go build-tag resolution (CONFIRMED source-level)

Scope: M1-A investigates only `builtin:serial-monitor` version `0.15.0` (no other builtin tools).

Arduino builtin tool:
- `serial-monitor` 0.15.0

Upstream repository:
- https://github.com/arduino/serial-monitor

Git tag:
- `v0.15.0`

Tag commit:
- `13b8e8058fd5c3eb24e97cba091f3a897aa20afb`

Source-to-packaged-binary identity:
- UNVERIFIED (do not claim Arduino’s published binary was built from this commit).

Build metadata (source-level):
- Module: `github.com/arduino/serial-monitor`
- Go version: `1.24.1`
- Serial dependency: `go.bug.st/serial v1.6.3`
- Dependency source revision: `3449d2e7f6e82b73284be0b56548dd50a2d3e9f9`

Resolved Go build-tag question (CONFIRMED; Go documentation):
- Official source: https://pkg.go.dev/cmd/go#hdr-Build_constraints
- Documented rule: "Using GOOS=android matches build tags and files as for GOOS=linux in addition to android tags and files."

Consequences for `go.bug.st/serial v1.6.3` with:
- `GOOS=android`
- `GOARCH=arm64`

Selected files:
- `serial_unix.go`
- `serial_linux.go`

Excluded files:
- `serial_windows.go`

Therefore, the Unix nativeOpen implementation is available to Android builds.

CONFIRMED:
- The suspected missing nativeOpen() implementation is not a blocker for Android compilation.

NOT CONFIRMED:
- That the full serial-monitor project compiles and links successfully on Android.
- That all required syscalls/ioctl operations work correctly on Android PTYs.

Source-level serial transport findings (CONFIRMED):
Path:
Arduino CLI monitor
  -> pluggable serial-monitor
  -> `SerialMonitor.Open()`
  -> `serial.Open(boardPort, mode)`
  -> `nativeOpen()`
  -> POSIX serial operations

The Unix implementation uses:
- `O_RDWR | O_NOCTTY | O_NDELAY`
- termios raw-mode configuration
- baud-rate configuration
- DTR/RTS modem-control initialization via `serial.Mode.InitialStatusBits`

Runtime behavior on Android PTYs remains unverified.

M1 status update:
- Mark M1-A as SOURCE-LEVEL INVESTIGATION COMPLETED.
- Mark M1-B as NATIVE BUILD/STARTUP FEASIBILITY COMPLETED (Outcome A).
- Mark M1-C as Arduino CLI local builtin-tool registration mechanism investigated (source evidence; runtime recognition unverified here).
- Mark M1-D as BUILTIN-TOOL INSTALLATION FEASIBILITY COMPLETED (filesystem installedness confirmed; Arduino CLI runtime recognition unverified).
- Mark M1-E as SOURCE INVESTIGATION COMPLETED for `builtin:serial-discovery@1.5.2` (Android Go source selection corrected; source-level only in M1-E).
- Mark M1-F as NATIVE BUILD/STARTUP FEASIBILITY COMPLETED for `serial-discovery@1.5.2` (Outcome A).
- Mark M1-G as BUILTIN-TOOL INSTALLATION COMPLETED for `serial-discovery@1.5.2` (filesystem installedness confirmed; Arduino CLI runtime recognition unverified).
- Mark M1-H as NATIVE BUILD/STARTUP FEASIBILITY COMPLETED for `mdns-discovery@1.1.0` (Outcome A).
- Mark M1-I as BUILTIN-TOOL INSTALLATION COMPLETED for `mdns-discovery@1.1.0` (**Outcome A — filesystem installedness**; Arduino CLI runtime recognition unverified).
- Mark M1-J as NATIVE BUILD FEASIBILITY COMPLETED for `dfu-discovery@0.1.2` (**BUILD SUCCESS / STARTUP UNVERIFIED**).
- Mark M1-K as BUILTIN-TOOL INSTALLATION COMPLETED for `dfu-discovery@0.1.2` (**Outcome A — filesystem installedness**; Arduino CLI runtime recognition unverified).
- Mark M1-L as NATIVE BUILD/STARTUP FEASIBILITY COMPLETED for `ctags@5.8-arduino12` (**Outcome A**; **POSIX regex disabled** — see regcomp probe / **M1-L2**).
- Mark M1-L2 as **COMPLETED** (regcomp probe patch validated as part of **M1-M** build; no separate `arduino-ctags-m1l2` tree).
- Mark M1-M as **COMPLETED SUCCESSFULLY** (`ctags` patched native build + filesystem install; **Outcome A**).
- Overall M1: **FILESYSTEM PREPARATION COMPLETE** for all indexed builtin tools (M1-A through M1-M). Toolchain install gate satisfied on tablet.
- **M2+ runtime (tracked in v5.0A, not re-written in M1 transcripts):** Arduino CLI init and **`board list`** with patched discovery + manager **VERIFIED** (A10). This file’s **M2** section remains the original acceptance spec; see **Document authority and status** above.

Files/components involved
- Arduino CLI (tablet):
  - `~/.local/bin/arduino-cli` (runtime; SHA-256 in runtime reference §7.1)
  - `$HOME/arduino-cli` (source; **`HEAD` = `969ba18…` verified 2026-12-31**)
- Repo sources:
  - `internal/arduino/cores/tools.go`
  - `internal/arduino/cores/packagemanager/download.go`
  - `internal/arduino/cores/packagemanager/loader.go`
- Code::Blocks touchpoints (indirect in this milestone):
  - none required yet

### M1-B (native serial-monitor build feasibility): native Termux/Android build + version startup smoke (OUTCOME A)

Objective
- Determine whether unmodified Arduino builtin `serial-monitor` v0.15.0 can be compiled and executed natively on Android ARM64 in Termux (Bionic libc).

Verified environment (tablet)
- GOOS/GOARCH: `android/arm64`
- Go version: `go1.27.5 android/arm64`
- Available disk space: approximately `79 GB` under `/data/user/0`
- Remote execution: `ssh android-tablet`

Experiment directory (tablet)
- `$HOME/experiments/arduino-serial-monitor-m1b`
- Directory did not exist before the experiment; a fresh checkout was created.

Source identity
- Upstream repository: `https://github.com/arduino/serial-monitor`
- Tag: `v0.15.0`
- Verified checkout commit: `13b8e8058fd5c3eb24e97cba091f3a897aa20afb`
- Upstream source was not modified.

Exact build experiment
- Build command:
  - `GOOS=android GOARCH=arm64 go build -o serial-monitor-m1b .`
- Build result:
  - SUCCESS (exit code `0`)
- Build log:
  - `$HOME/experiments/arduino-serial-monitor-m1b/build.log`
  - Note: Go downloaded additional modules during the build.
- Output executable:
  - `$HOME/experiments/arduino-serial-monitor-m1b/serial-monitor-m1b`
- Git status:
  - Only untracked build artifacts in the checkout (`build.log`, the output binary).

Executable validation (no PTY / no monitor session)
- Inspected executable format:
  - ELF64, AArch64
- Dynamic dependencies observed:
  - `libdl.so`, `libc.so`
  - Termux `RUNPATH` into the `usr/lib` tree
- Harmless startup probes:
  - `./serial-monitor-m1b -v`
  - `./serial-monitor-m1b --version`
  - Both executed successfully and printed version output.
- Explicit non-goals / remains unverified at this stage:
  - Arduino CLI builtin tool discovery / invocation integration
  - PTY opening and termios raw-mode correctness
  - DTR/RTS modem-control ioctl behavior on Android PTYs
  - ping/pong protocol exchange through the tool

Outcome
- **OUTCOME A**
  - Unmodified `serial-monitor` v0.15.0 source builds and can start (version probes) on native Android ARM64/Termux.
  - This confirms native compilation + startup feasibility for this tool/version.
  - It does not confirm full PTY modem-control correctness or Arduino CLI integration.

### M1-D (install native serial-monitor builtin tool): filesystem installedness check (OUTCOME A filesystem; B runtime unverified)

Objective
- Install the already-built native Arduino builtin `serial-monitor` v0.15.0 executable into Arduino CLI’s actual builtin tool directory layout.
- Determine whether the tool is present in the exact location/filename required by `ToolRelease.IsInstalled()`.
- Do not demonstrate Arduino CLI runtime recognition unless a safe diagnostic is available without triggering builtin-tool downloads.

Experiment identity
- Experiment: `M1-D - Install and verify native serial-monitor builtin tool`
- Tablet execution: `ssh android-tablet`
- Source binary:
  - `$HOME/experiments/arduino-serial-monitor-m1b/serial-monitor-m1b`
  - Verified at install time:
    - commit `13b8e8058fd5c3eb24e97cba091f3a897aa20afb`
    - AArch64 ELF

Expected installation layout (from M1-C source inspection)
- `${directories.data}/packages/builtin/tools/serial-monitor/0.15.0/serial-monitor`
- With this experiment’s resolved `directories.data = $HOME`, destination was:
  - `$HOME/packages/builtin/tools/serial-monitor/0.15.0/serial-monitor`

Filesystem installation steps (no source/config changes)
1. Pre-checks:
   - confirmed destination binary did not already exist
   - confirmed source binary exists and is executable
2. Installation:
   - created only:
     - `$HOME/packages/builtin/tools/serial-monitor/0.15.0`
   - copied executable (no overwrite) and ensured it is executable
3. Verification:
   - destination exists and is executable
   - destination ELF is AArch64
   - SHA-256(source) == SHA-256(destination)
   - `"$DEST/serial-monitor" -v` succeeds

Result classification
- OUTCOME A (filesystem):
  - The filesystem condition required by `ToolRelease.IsInstalled()` is satisfied for `serial-monitor@0.15.0`.
- OUTCOME B (Arduino CLI runtime recognition):
  - UNVERIFIED here because Arduino CLI `Init()` may attempt to install other missing builtin tools (download/host-flavor failure risk), and no safe builtin-free CLI diagnostic was executed under the experiment constraints.

### M1-E: Arduino serial-discovery 1.5.2 (Source Investigation)

Status
- SOURCE INVESTIGATION COMPLETED (M1-E scope).
- Native build/startup feasibility **verified later in M1-F** (Outcome A); M1-E records source/layout only.

Upstream repository:
- https://github.com/arduino/serial-discovery

Tag:
- v1.5.2

Reported short commit:
- fcbd39a

IMPORTANT:
- Only the short commit was captured.
- The complete commit hash must be verified before any native build experiment.

Go module:
- github.com/arduino/serial-discovery

Go version requirement:
- 1.26.0

Relevant dependencies:
- github.com/arduino/pluggable-discovery-protocol-handler/v2
- github.com/s-urbaniak/uevent
- go.bug.st/serial

Source-to-packaged-binary identity:
- UNVERIFIED.

Corrected Android build-tag conclusion (source selection only)
- Official rule: `GOOS=android` matches Linux build tags/files in addition to Android tags/files.
- Therefore, for `GOOS=android` and `GOARCH=arm64`, Linux build-tag requirements are satisfied.
- `sync/sync_default.go` has constraint:
  - `//go:build !linux && !windows && !darwin && !freebsd`
- Because `linux` is satisfied under Go build-selection rules for `GOOS=android`, `sync/sync_default.go` is excluded.
- Therefore, `sync/sync_linux.go` is included.

CONFIRMED:
- Android selects the existing Linux discovery implementation under Go source-selection rules.

NOT ESTABLISHED:
- This does not prove compilation or runtime compatibility on Android/Termux.

Discovery architecture (source-level)
main.go
- `SerialDiscovery.StartSync(...)` calls `sync.Start(...)`.

sync/sync_linux.go
- Initial enumeration uses `enumerator.GetDetailedPortsList(...)`.
- Continuous monitoring uses `uevent.NewReader()` and event decoding.
- Event loop filters for `evt.Subsystem == "tty"`.
- Device paths are constructed as `"/dev/" + evt.Vars["DEVNAME"]`.

sync/sync.go
- `processUpdates(...)` emits discovery `add/remove` events based on port list diffs.
- `toDiscoveryPort(...)` records ports with protocol `"serial"`.
- `activeUSBProbeFilter` includes an Arduino VID 2341-specific condition; this alone does not prove exclusion of all non-Arduino devices—full enumeration/filtering behavior must be established separately.

Android runtime limitations (UNVERIFIED risks; not confirmed blockers)
Potential issues (hypotheses without execution evidence):
1. Netlink/uevent socket restrictions.
2. Kernel TTY device metadata availability.
3. Access to `/dev` and `/sys`.
4. USB device enumeration under Termux authorization boundaries.
5. Correct device-added/device-removed notifications.
6. Behavior when uevent monitoring cannot start.

PTY discovery limitations
Existing bridge exposes `/dev/pts/N` with dynamically assigned N.
The inspected Linux discovery implementation does not identify any explicit PTY registration mechanism.

CONFIRMED:
- No PTY-specific registration mechanism was identified in the inspected source.

SUPPORTED INFERENCE:
- The existing discovery implementation is unlikely to expose bridge-owned PTYs automatically.

UNVERIFIED:
- Actual discovery behavior on Android/Termux.

Architectural preference preserved (M4)
- Prefer extending existing Arduino serial-discovery infrastructure with narrowly scoped Android support.
- Do not enumerate all PTYs.
- Do not design/implement the extension now.

### M1-F: Native serial-discovery 1.5.2 build feasibility (COMPLETED; VERIFIED)

Status
- COMPLETED SUCCESSFULLY

Classification
- OUTCOME A

Experiment
- M1-F - Native serial-discovery 1.5.2 build feasibility

Upstream repository
- https://github.com/arduino/serial-discovery

Tag
- v1.5.2

Full verified commit
- fcbd39ac7c612a1dd8a9a300d0534324315e5908

Commit resolution/checkout verification
- The commit was resolved using authoritative `git ls-remote` metadata.
- After checkout:
  - `git rev-parse HEAD` matched the full commit exactly.
  - `git status --porcelain` was clean.
- No upstream source modifications were made.

Go module
- github.com/arduino/serial-discovery

Go version requirement
- 1.26.0

Environment
- Android ARM64 / native Termux / Bionic libc
- Remote execution: `ssh android-tablet`

Go toolchain observed on tablet
- go1.27.5 android/arm64
- GOOS=android
- GOARCH=arm64

Available disk space
- 79 GB free on the HOME filesystem

Go module cache
- GOMODCACHE=/data/data/com.termux/files/home/go/pkg/mod
- Observed cache size: 544 MB

Exact build experiment
- Experiment directory:
  - $HOME/experiments/arduino-serial-discovery-m1f
- Source checkout:
  - $HOME/experiments/arduino-serial-discovery-m1f/serial-discovery
- Upstream README build instruction:
  - `go build`
- No CGO directives were found during inspection.

Exact build command executed from the source checkout
- `GOOS=android GOARCH=arm64 go build -o $HOME/experiments/arduino-serial-discovery-m1f/serial-discovery-m1f .`

Build result
- SUCCESS
- Exit code: 0
- Build log: $HOME/experiments/arduino-serial-discovery-m1f/build.log
- Source status after build:
  - `git status --porcelain` remained clean.

Executable validation
- Output executable:
  - $HOME/experiments/arduino-serial-discovery-m1f/serial-discovery-m1f
- File permissions observed:
  - `-rwx------`
- ELF inspection:
  - ELF64
  - Machine: AArch64
- Dynamic linking inspection:
  - `readelf -d` showed a dynamic section but no NEEDED entries
  - strings search found no GLIBC_ symbols
- Harmless startup probe:
  - `./serial-discovery-m1f -v`
  - Exit code: 0
  - Output:
    - `serial-discovery-m1f Version: Commit: Date:`
  - Version output captured in:
    - $HOME/experiments/arduino-serial-discovery-m1f/version_output.txt

M1-F result classification
- OUTCOME A - CONFIRMED

This does NOT establish
- Successful Arduino CLI integration
- Successful discovery START/LIST operation
- Working Android uevent/netlink access
- Correct serial device enumeration
- Recognition of bridge-owned PTYs
- Successful Arduino CLI initialization

### M1-G: Install and verify native serial-discovery 1.5.2

Status
- COMPLETED SUCCESSFULLY

Classification
- OUTCOME A - FILESYSTEM INSTALLEDNESS

Remote execution
- ssh android-tablet

HOME
- /data/data/com.termux/files/home

Source checkout
- $HOME/experiments/arduino-serial-discovery-m1f/serial-discovery

Verified Git HEAD
- fcbd39ac7c612a1dd8a9a300d0534324315e5908

Source checkout status
- Clean

Verified executable before installation
- $HOME/experiments/arduino-serial-discovery-m1f/serial-discovery-m1f
- Executable (AArch64) and version probe exited 0

Expected installation destination
- $HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery

Installation commands executed
- mkdir -p $HOME/packages/builtin/tools/serial-discovery/1.5.2
- cp -p $HOME/experiments/arduino-serial-discovery-m1f/serial-discovery-m1f $HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery
- chmod 0755 $HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery

No overwrite semantics were violated
- Destination did not exist before copying
- No symbolic links created
- No Arduino CLI configuration changes
- No rebuild performed during M1-G

Verification results
- Destination file exists
- Destination file is executable
- Permissions observed: -rwxr-xr-x
- ELF architecture: AArch64
- Destination directory contains only serial-discovery
- SHA-256(source) == SHA-256(destination)
  - e2892aa0e114f4a35ad3566b6be5d1ba0cb72c29656927eeef061cc9d5f0a682
- Harmless startup command
  - $HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery -v
  - Exit code: 0
  - Output:
    - serial-discovery Version: Commit: Date:

Minor verification-script issue
- The first combined installation+verification script encountered a quoting error while extracting SHA-256 values.
- The executable was already copied successfully.
- A subsequent read-only verification confirmed correct hashes and version probe success.

Recognition status
- CONFIRMED: filesystem installedness condition satisfied.
- UNVERIFIED: Arduino CLI runtime recognition (no Arduino CLI init/discovery commands were executed during M1-G).

### Builtin tool requirement classification (arduino-cli @ `969ba18d7fe0fa5deb77f8f6859936814e008e78`; source-level)

CONFIRMED (instance initialization):
- `commands/instances.go` (instance init): for each tool in the loaded `builtin` package, the latest indexed release must satisfy `ToolRelease.IsInstalled()` or Arduino CLI attempts to download/install it during init (`builtinToolsToInstall` loop).
- Therefore **every** builtin tool/version present in the tablet’s `package_index.json` (and not already filesystem-installed) is a **prerequisite to pass init without download/flavor failures**, not only discovery tools.

CONFIRMED (discovery processes started at init):
- `internal/arduino/cores/packagemanager/loader.go` `loadBuiltinDiscoveries()` always loads:
  - `builtin:serial-discovery`
  - `builtin:mdns-discovery`
- Default platform properties (same file, ≈302–304) set `pluggable_discovery.required.0/1` to those two tools when a platform does not define its own discovery set.

SUPPORTED INFERENCE (role separation):
- `builtin:dfu-discovery` is a **builtin package tool** (must be installable/installed for init) but is **not** loaded by `loadBuiltinDiscoveries()`; it is used when a platform references DFU discovery (DFU upload paths), not for the default serial+MDNS board-list path.
- `builtin:ctags` is a **builtin package tool** used by the compile/build pipeline (sketch preprocessing), not a pluggable discovery/monitor process. It is still subject to the init “missing builtin tool” install gate above.

UNVERIFIED:
- Exact latest builtin tool versions pinned in the tablet’s current `package_index.json` (verify on tablet before each install milestone; plan targets below match v5.0 baseline list).

### M1 builtin tool compatibility matrix (living document)

| Tool | Version (plan target) | Native build (M1) | Filesystem install (M1) | Required for CLI init install gate | Required for `board list` discovery start | Required for CPX compile (M6) |
|------|----------------------:|-------------------|---------------------------|--------------------------------------|--------------------------------------------|--------------------------------|
| `serial-monitor` | 0.15.0 | M1-B Outcome A | M1-D confirmed | CONFIRMED | No (monitor subprocess) | No (monitor only) |
| `serial-discovery` | 1.5.2 | M1-F Outcome A | M1-G confirmed | CONFIRMED | CONFIRMED (`loadBuiltinDiscoveries`) | No |
| `mdns-discovery` | 1.1.0 | M1-H Outcome A | M1-I confirmed | CONFIRMED | CONFIRMED (`loadBuiltinDiscoveries`) | No |
| `dfu-discovery` | 0.1.2 | M1-J build OK / startup unverified | M1-K confirmed (filesystem) | CONFIRMED | No for default platforms (TO VERIFY per installed core) | No for CPX serial upload path |
| `ctags` | 5.8-arduino12 | M1-L unpatched baseline; M1-M patched build **+regex** | M1-M confirmed | CONFIRMED | No | CONFIRMED (builder preprocessing; exact invocation TO VERIFY in M6) |

Arduino CLI runtime recognition for any installed binary remains **UNVERIFIED** until M2.

### M1-H: `mdns-discovery` 1.1.0 native build feasibility (COMPLETED)

Status: **COMPLETED SUCCESSFULLY**

Classification: **OUTCOME A**

Experiment identity
- M1-H — Native mdns-discovery 1.1.0 build feasibility
- Remote execution: `ssh android-tablet`
- Experiment directory (did not exist before run): `$HOME/experiments/arduino-mdns-discovery-m1h`

Source identity (verified at execution)
- Repository: https://github.com/arduino/mdns-discovery
- Tag: `v1.1.0`
- Tag kind: **lightweight** (`git ls-remote` returned commit on `refs/tags/v1.1.0`; no `^{}` peel line)
- Full verified commit: `435f0445a9d70f48d7bbd4910da23394e8a44bf9` (matches plan)
- Source checkout: `$HOME/experiments/arduino-mdns-discovery-m1h/mdns-discovery`
- After checkout: `git rev-parse HEAD` matched; `git status --porcelain` empty (clean)
- Go module: `github.com/arduino/mdns-discovery`
- Upstream `go.mod` requires Go `1.25.2`
- Source-to-packaged-binary identity: **UNVERIFIED**
- No upstream source modifications

Environment
- Go: `go1.27.5 android/arm64`
- `GOOS=android`, `GOARCH=arm64`

Exact build experiment
- Working directory: `$HOME/experiments/arduino-mdns-discovery-m1h/mdns-discovery`
- Command (executed from that directory):
  - `GOOS=android GOARCH=arm64 go build -o $HOME/experiments/arduino-mdns-discovery-m1h/mdns-discovery-m1h .`
- Exit code: `0`
- Build log: `$HOME/experiments/arduino-mdns-discovery-m1h/build.log`
- Go module downloads during build (from log): `github.com/cmaglie/mdns`, `golang.org/x/net`, `github.com/miekg/dns`, `golang.org/x/sys`
- `git status --porcelain` after build: empty (no tracked file changes)

Executable validation (harmless probes only)
- Output: `$HOME/experiments/arduino-mdns-discovery-m1h/mdns-discovery-m1h`
- Permissions: `-rwx------`
- ELF64, Machine: AArch64 (`readelf -h`)
- Dynamic linking (`readelf -d`):
  - `NEEDED`: `libdl.so`, `libc.so`
  - `RUNPATH`: Termux `usr/lib` tree (Bionic Termux layout)
- `strings` search: no `GLIBC_` symbols observed
- Version probes (per `args.go`):
  - `$HOME/experiments/arduino-mdns-discovery-m1h/mdns-discovery-m1h -v` → exit `0`
  - `$HOME/experiments/arduino-mdns-discovery-m1h/mdns-discovery-m1h --version` → exit `0`
  - Output line (both): `mdns-discovery unknown (build timestamp: unknown)` — expected without upstream version ldflags; not a startup failure
- Probe transcript: `$HOME/experiments/arduino-mdns-discovery-m1h/version_probes.txt`

Established (M1-H)
- Unmodified upstream v1.1.0 compiles for Android/arm64 on Termux.
- AArch64 executable produced; harmless `-v` / `--version` probes succeed.

Not established (M1-H)
- Multicast UDP / mDNS discovery on Android
- Android network permissions for discovery
- IPv6 / link-local mDNS behavior
- Arduino CLI builtin recognition or initialization
- Pluggable-discovery `START` / `LIST` / `START_SYNC` operation

Exclusions honored
- No install into `$HOME/packages/builtin/tools/`
- No Arduino CLI execution; no USB/PTY; no discovery protocol sessions

### M1-I: `mdns-discovery` 1.1.0 installation verification (COMPLETED)

Status: **COMPLETED SUCCESSFULLY**

Classification: **OUTCOME A — FILESYSTEM INSTALLEDNESS**

Remote execution: `ssh android-tablet`

HOME: `/data/data/com.termux/files/home`

Preconditions (verified)
- M1-H Outcome **A** satisfied.
- Source executable: `$HOME/experiments/arduino-mdns-discovery-m1h/mdns-discovery-m1h`
- Source checkout HEAD: `435f0445a9d70f48d7bbd4910da23394e8a44bf9` (clean)
- Source AArch64; `-v` exit `0` before install.

Package index verification
- Tablet `$HOME/package_index.json` contains `builtin` tool `mdns-discovery` release **`1.1.0`** (Python JSON parse).
- Executable name: `mdns-discovery`; version directory: `1.1.0`.

Data directory evidence
- No `directories.data` override in `$HOME/arduino-cli.yaml`; no `ARDUINO*` env vars.
- Installs under `$HOME/packages/builtin/tools/` (same layout as M1-D/M1-G).

Installation destination
- `$HOME/packages/builtin/tools/mdns-discovery/1.1.0/mdns-discovery`

Commands executed
- `mkdir -p "$HOME/packages/builtin/tools/mdns-discovery/1.1.0"`
- `cp -p "$HOME/experiments/arduino-mdns-discovery-m1h/mdns-discovery-m1h" "$HOME/packages/builtin/tools/mdns-discovery/1.1.0/mdns-discovery"`
- `chmod 0755 "$HOME/packages/builtin/tools/mdns-discovery/1.1.0/mdns-discovery"`

Installation constraints
- Destination did not exist before copy (no overwrite).
- No rebuild; no symlinks; no Arduino CLI config changes.

Verification results
- Destination exists; permissions `-rwxr-xr-x`
- ELF: AArch64
- Directory contains only `mdns-discovery`
- SHA-256(source) == SHA-256(destination) == `dcf400b09c0d77c01a239e03cd75add0c4c523843c4e07a6c213fccbfc3acadd`
- Installed probe: `$HOME/packages/builtin/tools/mdns-discovery/1.1.0/mdns-discovery -v` → exit `0`, output `mdns-discovery unknown (build timestamp: unknown)`

Preservation
- `serial-monitor@0.15.0` and `serial-discovery@1.5.2` installs remain present.

Recognition
- **CONFIRMED**: filesystem condition for `ToolRelease.IsInstalled()` (`mdns-discovery` executable in version directory).
- **UNVERIFIED**: Arduino CLI runtime recognition (no `arduino-cli` init in M1-I).

### M1-J: `dfu-discovery` 0.1.2 native build feasibility (COMPLETED)

Status: **COMPLETED** (build succeeded; startup not classified as Outcome A)

Classification: **BUILD SUCCESS / STARTUP UNVERIFIED**  
(Do not treat as proof of working DFU discovery or firmware upload.)

Experiment identity
- M1-J — Native dfu-discovery 0.1.2 build feasibility
- Remote execution: `ssh android-tablet`
- Experiment directory (created fresh): `$HOME/experiments/arduino-dfu-discovery-m1j`

Source identity (verified)
- Repository: https://github.com/arduino/dfu-discovery
- Tag: `v0.1.2` (**lightweight**)
- Full commit: `d8474a7eb0279e7afb30ebd0a5f5de97fbb29530` (matches plan)
- Checkout clean for **tracked** files (`git status --porcelain` empty); `.gitignore` excludes prepared dfu-util artifacts
- Source-to-packaged-binary identity: **UNVERIFIED**

Source checkout (executed once; experiment dir created fresh)
```bash
BASE="$HOME/experiments/arduino-dfu-discovery-m1j"
git clone --depth 1 --branch v0.1.2 https://github.com/arduino/dfu-discovery "$BASE/dfu-discovery"
cd "$BASE/dfu-discovery"
git rev-parse HEAD   # d8474a7eb0279e7afb30ebd0a5f5de97fbb29530
```

Build-system findings
- Go **+ CGO** (`main.go` `#cgo` includes libusb and dfu-util C sources).
- Upstream README expects Docker + `task`; **`go-task` not installed** on tablet (manual prep substituted).
- **Prerequisites already present** (no Termux package install during M1-J):
  - Go `go1.27.5 android/arm64`
  - `clang` 21.1.8, `gcc` present
  - `pkg-config` finds `libusb-1.0`
  - Termux `PREFIX=/data/data/com.termux/files/usr` with `include/libusb-1.0/libusb.h` and `lib/libusb-1.0.so`

dfu-util 0.11 source preparation (executed; equivalent to upstream `task download-dfu-util`)
- Working directory: `$HOME/experiments/arduino-dfu-discovery-m1j/dfu-discovery`
- Download URL: `https://dfu-util.sourceforge.net/releases/dfu-util-0.11.tar.gz`
- `go-task` / `task` **not available** → manual branch of upstream `download-dfu-util` executed in subshell with stdout/stderr redirected to `$HOME/experiments/arduino-dfu-discovery-m1j/prepare.log` (file length **0** bytes; silent success).
- Commands executed (equivalent to manual branch in M1-J SSH session):
```bash
BASE="$HOME/experiments/arduino-dfu-discovery-m1j"
( cd "$BASE/dfu-discovery" && \
  curl -fsSL "https://dfu-util.sourceforge.net/releases/dfu-util-0.11.tar.gz" | tar xz && \
  cp dfu-util-0.11/src/dfuse_mem.c dfu-util_dfuse_mem.c && \
  cp dfu-util-0.11/src/dfu_util.c dfu-util_dfu_util.c && \
  cp dfu-util-0.11/src/quirks.c dfu-util_quirks.c && \
  chmod -x dfu-util_quirks.c ) >"$BASE/prepare.log" 2>&1
```
- Preparation exit code (session echo `manual prepare exit=`): **`0`**
- Extracted tree: `dfu-util-0.11/` (includes `dfu-util-0.11/src/`)
- Copied artifacts in checkout root (per upstream Taskfile naming):
  - `dfu-util-0.11/src/dfuse_mem.c` → `dfu-util_dfuse_mem.c`
  - `dfu-util-0.11/src/dfu_util.c` → `dfu-util_dfu_util.c`
  - `dfu-util-0.11/src/quirks.c` → `dfu-util_quirks.c`
- Tracked `git status --porcelain` remained empty (paths listed in `.gitignore`).

Exact native CGO build (executed; succeeded)
- Session variables (as executed on tablet):
  - `BASE="$HOME/experiments/arduino-dfu-discovery-m1j"`
  - `SRC="$BASE/dfu-discovery"` (checkout used in `-I$SRC/dfu-util-0.11/src`)
  - `PREFIX=/data/data/com.termux/files/usr` (Termux default in SSH session)
  - `OUT="$BASE/dfu-discovery-m1j"`
- Working directory: `$SRC`
- Commands executed:
```bash
BASE="$HOME/experiments/arduino-dfu-discovery-m1j"
SRC="$BASE/dfu-discovery"
OUT="$BASE/dfu-discovery-m1j"
cd "$SRC"
export CGO_ENABLED=1
export GOOS=android
export GOARCH=arm64
export CC=clang
export CGO_CPPFLAGS="-DHAVE_UNISTD_H -DHAVE_NANOSLEEP -DHAVE_ERR -I. -I$SRC/dfu-util-0.11/src -I$PREFIX/include/libusb-1.0"
export CGO_CFLAGS="$CGO_CPPFLAGS -Wall"
export CGO_LDFLAGS="-L$PREFIX/lib -lusb-1.0"
go build -o "$OUT" . >"$BASE/build.log" 2>&1
```
- Build exit code: **`0`** (session variable `BUILD_RC=0`)
- Build log: `$HOME/experiments/arduino-dfu-discovery-m1j/build.log` (Go module downloads; one C warning in `dfu-util_dfuse_mem.c` unused variable)
- `GOOS=android`, `GOARCH=arm64`, `CGO_ENABLED=1`, `CC=clang`

Executable validation
- Output: `$HOME/experiments/arduino-dfu-discovery-m1j/dfu-discovery-m1j` (~4.5 MB, `-rwx------`)
- ELF64, Machine: **AArch64** (`readelf -h`)
- Dynamic deps (`readelf -d`):
  - `NEEDED`: `libusb-1.0.so`, `libdl.so`, `libc.so`
  - `RUNPATH`: `/data/data/com.termux/files/usr/bin/../../usr/lib`
- No `GLIBC_` strings observed in binary
- Referenced `libusb-1.0.so` resolvable under existing Termux `$PREFIX/lib`

Startup / protocol validation (not Outcome A)
- **No** upstream `-v` / `--version` / `--help` implementation; dfu-discovery is stdio pluggable-discovery only.
- Unsupported CLI probes with closed stdin (`timeout 2` wrapper in M1-J session; transcripts under `$HOME/experiments/arduino-dfu-discovery-m1j/probe_*.out`):
  - Example: `timeout 2 "$OUT" -v </dev/null` → exit **`1`** (`probe__v.out`)
  - Same pattern for `-h`, `--help`, `--version` (`probe__h.out`, `probe___help.out`, `probe___version.out`)
  - Observed JSON (example `probe__v.out`):
    - `{"eventType":"command_error","message":"EOF","error":true}` plus stderr `Error: EOF`
  - **No** `START`, `LIST`, `START_SYNC`, USB, or DFU enumeration invoked.
- Interpretation: process **starts** and parses pluggable-discovery framing; **successful harmless version probe does not exist**; classification remains **BUILD SUCCESS / STARTUP UNVERIFIED** (not reclassified as Outcome A).

Not established (M1-J)
- Successful discovery protocol operation beyond immediate EOF error path
- USB DFU enumeration, `START` / `LIST` / `START_SYNC`
- Arduino CLI builtin recognition / init
- Runtime libusb behavior on Android USB permission model

Exclusions honored
- No install into `$HOME/packages/builtin/tools/`; no Arduino CLI; no USB/DFU operations; no Termux package changes; no source patches.

### M1-K: `dfu-discovery` 0.1.2 installation verification (COMPLETED)

Status: **COMPLETED SUCCESSFULLY**

Classification: **OUTCOME A — FILESYSTEM INSTALLEDNESS**

Remote execution: `ssh android-tablet`

HOME: `/data/data/com.termux/files/home`

Source executable (M1-J artifact; not rebuilt)
- `$HOME/experiments/arduino-dfu-discovery-m1j/dfu-discovery-m1j`

Source checkout (verified before install)
- `$HOME/experiments/arduino-dfu-discovery-m1j/dfu-discovery`
- `git rev-parse HEAD`: `d8474a7eb0279e7afb30ebd0a5f5de97fbb29530` (tag `v0.1.2`)
- No **tracked** modifications (`git status --porcelain` empty for tracked paths; ignored dfu-util C copies expected from M1-J).

Indexed tool (tablet `$HOME/package_index.json`)
- Package: `builtin`
- Tool: `dfu-discovery`
- Version: `0.1.2` (flat `tools[]` entry — matches Arduino CLI index shape on tablet)
- Executable name: `dfu-discovery`

Data directory
- No `directories.data` override in `$HOME/arduino-cli.yaml`; resolves to **`$HOME`** (same evidence as M1-I).

Pre-installation checks (all passed)
- Source binary present and executable.
- `readelf -h`: ELF64 **AArch64**.
- `readelf -d` NEEDED: `libusb-1.0.so`, `libdl.so`, `libc.so`; RUNPATH Termux `usr/lib`.
- `libusb-1.0.so` present at `$PREFIX/lib/libusb-1.0.so` (`PREFIX=/data/data/com.termux/files/usr`).
- `libdl.so` / `libc.so`: no separate `libdl.so` file under `$PREFIX/lib`; **loader resolution verified** by bounded source-binary run (exit `1`, not loader failure `126`/`127`).
- Destination **did not exist** before install (no overwrite).
- Preserved installs present: `serial-monitor@0.15.0`, `serial-discovery@1.5.2`, `mdns-discovery@1.1.0`.

Installation destination
- `$HOME/packages/builtin/tools/dfu-discovery/0.1.2/dfu-discovery`

Commands executed
```bash
mkdir -p "$HOME/packages/builtin/tools/dfu-discovery/0.1.2"
cp -p "$HOME/experiments/arduino-dfu-discovery-m1j/dfu-discovery-m1j" \
      "$HOME/packages/builtin/tools/dfu-discovery/0.1.2/dfu-discovery"
chmod 0755 "$HOME/packages/builtin/tools/dfu-discovery/0.1.2/dfu-discovery"
```

Verification results
- Destination exists; permissions **0755** (`-rwxr-xr-x`).
- ELF64 **AArch64**.
- Version directory contains **only** `dfu-discovery`.
- SHA-256(source) == SHA-256(destination) == `67266beb8cd5ba24360ce2696feb79d755ec6107687e15ffc94da534e6d67f0b`.
- Destination dynamic deps match source (`libusb-1.0.so`, `libdl.so`, `libc.so`; same RUNPATH).
- M1-J experiment binary unchanged (same SHA-256).
- Other builtin installs unchanged (SHA-256 unchanged vs pre-install check).

Optional EOF startup probe (installed binary; not a version probe)
```bash
timeout 2 "$HOME/packages/builtin/tools/dfu-discovery/0.1.2/dfu-discovery" -v </dev/null
```
- Exit code: **`1`**
- Output: JSON `{"eventType":"command_error","message":"EOF","error":true}` and stderr `Error: EOF` (matches M1-J closed-stdin behavior).
- No `START` / `LIST` / USB / DFU enumeration.

Established (M1-K)
- Filesystem condition for `ToolRelease.IsInstalled()` satisfied for `dfu-discovery@0.1.2`.
- Installed executable is the M1-J native AArch64 build (SHA-256 match).

Not established (M1-K)
- Arduino CLI runtime recognition / initialization
- Successful DFU discovery protocol operation
- Android USB permissions and DFU enumeration
- Firmware upload compatibility

Exclusions honored
- No rebuild; no Arduino CLI execution; no USB/DFU/discovery protocol; no Termux package changes; no config changes; no other builtin tools modified.

### M1-L: `ctags` 5.8-arduino12 native build feasibility (COMPLETED)

Status: **COMPLETED SUCCESSFULLY**

Classification: **OUTCOME A**

Remote execution: `ssh android-tablet`

Experiment directory (created fresh): `$HOME/experiments/arduino-ctags-m1l`

Upstream identity (verified at execution)
- Repository: https://github.com/arduino/ctags
- Tag: `v5.8-arduino12` (**lightweight**; `git ls-remote` — no `^{}` peel line)
- Full commit: `740e75e1dca4adaaae8e66f16fc1573220235107` (matches plan)
- Checkout: `$HOME/experiments/arduino-ctags-m1l/ctags`
- `git rev-parse HEAD` matches; **no tracked modifications** after build (`git status --porcelain` empty; generated `configure`, `Makefile`, `ctags`, `*.o` listed in `.gitignore`)
- Source-to-packaged-binary identity: **UNVERIFIED**

Build-system findings
- Upstream tree at tag ships **`configure.ac`** but **not** a pre-generated `configure` (generate with `autoheader` + `autoconf` per `.github/workflows/build.yml`).
- Install instructions: `INSTALL` (classic autoconf `./configure` + `make`).
- Arduino CI sets `PROJECT_VERSION` from tag name (strip leading `v`) and passes **`PROGRAM_VERSION` via `make CFLAGS`**, not `configure` (avoids polluting configure test programs).
- CI Linux matrix uses `LDFLAGS="-static"` and often cross `--host=…`; **not used** on native Termux (dynamic PIE/DYN binary produced).
- Upstream does **not** use Termux `pkg` ctags.

Prerequisites on tablet (present; **no package install during M1-L**)
- `autoconf` 2.73, `automake` 1.20, `autoheader`, `libtoolize`, `make` 4.4.1
- `clang` / `gcc` wrapper 21.1.8
- External `sort` utility (selected by `configure` on Termux)

Native build (executed)
- Working directory: `$HOME/experiments/arduino-ctags-m1l/ctags`
- `PROJECT_VERSION=5.8-arduino12`
- `VERSION_DEFINE=-DPROGRAM_VERSION=\"5.8-arduino12\"`

```bash
cd "$HOME/experiments/arduino-ctags-m1l/ctags"
autoheader
autoconf
./configure CC=clang CFLAGS="-O2" LDFLAGS=""
make -j8 CFLAGS="-O2 -DPROGRAM_VERSION=\"5.8-arduino12\"" ctags
cp -p "$HOME/experiments/arduino-ctags-m1l/ctags/ctags" \
      "$HOME/experiments/arduino-ctags-m1l/ctags-m1l"
chmod 0755 "$HOME/experiments/arduino-ctags-m1l/ctags-m1l"
```

- Full transcript: `$HOME/experiments/arduino-ctags-m1l/build.log`
- `configure` exit: **`0`**; `make ctags` exit: **`0`**
- `configure` notes: **not cross-compiling**; `regcomp` present but **`checking if regcomp works... no`** (CI sets `regcomp_works=yes` for cross builds; native Termux run did not override). Build still completed with warnings only.

Artifact
- `$HOME/experiments/arduino-ctags-m1l/ctags-m1l` (~302 KiB)

Executable validation
- ELF64 **AArch64**; type **DYN** (dynamically linked PIE-style executable, not CI-style static)
- `NEEDED`: `libdl.so`, `libc.so`
- `RUNPATH`: Termux `usr/lib` tree
- No `GLIBC_` strings observed

Startup validation
- Command: `$HOME/experiments/arduino-ctags-m1l/ctags-m1l --version`
- Exit code: **`0`**
- stdout (first line): `Exuberant Ctags 5.8-arduino12, Copyright (C) 1996-2009 Darren Hiebert`
- stderr: empty

Established (M1-L)
- Unmodified upstream `v5.8-arduino12` builds natively on Termux ARM64 with autogen + configure + make.
- Harmless `--version` probe succeeds with Arduino package version string.

Not established (M1-L)
- Arduino CLI sketch preprocessing / `arduino-cli compile` integration
- Regex/tag correctness with `regcomp works... no` configure result (**root cause documented under M1-L2**; false negative — probe compile failure under Clang/`gnu23`, not Bionic `regcomp` failure)
- Byte-identical match to Arduino-hosted `linux_arm64` static release archives

Known limitation (M1-L artifact `$HOME/experiments/arduino-ctags-m1l/ctags-m1l`)
- `config.h` defines **`REGCOMP_BROKEN`** → **`HAVE_REGEX` unset** → no `--regex-<LANG>` support; `--version` shows **`+wildcards` only** (no `+regex`).
- **Do not** install this artifact into Arduino CLI builtin layout by default; **M1-M** gates on **M1-L2**.

Exclusions honored
- No install into `$HOME/packages/builtin/tools/`; no Arduino CLI; no Termux package changes; no source patches.

### M1-L2: Minimal version-pinned regcomp test patch (COMPLETED via M1-M)

Status: **COMPLETED** (patch applied and validated in `$HOME/experiments/arduino-ctags-m1m`; not a separate milestone directory)

Objective
- Fix the obsolete Autoconf **`AC_TRY_RUN` regcomp probe** in Arduino `ctags` **`v5.8-arduino12`** so native Termux **Clang 21.x** / default **`gnu23`** can compile and run the probe, avoiding erroneous **`REGCOMP_BROKEN`** and restoring **`HAVE_REGEX`** without lowering the C standard or using `regcomp_works=yes` cache overrides.

Pinned upstream (only revision this patch targets)
- Repository: https://github.com/arduino/ctags
- Tag: `v5.8-arduino12` (lightweight)
- Commit: `740e75e1dca4adaaae8e66f16fc1573220235107`

Root cause (read-only investigation; CONFIRMED on tablet M1-L `config.log`)
- `checking for regcomp` **yes** (symbol links).
- `checking if regcomp works` **no** because the generated `conftest.c` **failed to compile** (never executed):
  - K&R `main()` without return type → error under ISO C/`gnu23`.
  - `exit()` used without `#include <stdlib.h>`.
- Configure then defines **`REGCOMP_BROKEN`**; `general.h` withholds **`HAVE_REGEX`**; production sources are unchanged but regex features are compiled out.

Canonical patch file (version-pinned): **`android/patches/ctag_regex_test.patch`** (not applied on tablet until M1-L2).

Only file modified: **`configure.ac`** (probe fixture inside `AC_TRY_RUN`, lines ~449–454 at pinned commit).

```diff
--- a/configure.ac
+++ b/configure.ac
@@ -447,9 +447,10 @@ if test no != "$with_posix_regex"; then
 	AC_MSG_CHECKING(if regcomp works)
 	AC_TRY_RUN([
 #include <sys/types.h>
+#include <stdlib.h>
 #include <regex.h>
-main() {
+int main(void) {
 	regex_t patbuf;
-	exit (regcomp (&patbuf, "/hello/", 0) != 0);
+	return regcomp (&patbuf, "/hello/", 0) != 0;
 }],regcomp_works=yes,regcomp_works=no,AC_DEFINE(CHECK_REGCOMP))
 	AC_MSG_RESULT($regcomp_works)
 	if test yes != "$regcomp_works"; then
```

Semantics preserved
- Exit status **0** when `regcomp("/hello/", …)` succeeds; **non-zero** when it fails (same as original `exit(regcomp != 0)`).
- Does **not** force `regcomp_works=yes`, disable the test, or alter `lregex.c` / production regex code.

Autoconf regeneration strategy (recommended: **option A**)

| Option | Verdict |
|--------|---------|
| **A. `configure.ac` only + regenerate** | **Recommended.** Tag ships **`configure.ac`**, not `configure`. M1-L already runs **`autoheader`** + **`autoconf`** before `./configure`. |
| B. Patch both `configure.ac` and `configure` | Rejected — duplicates logic; `configure` is large and autoconf-version-sensitive. |
| C. Patch generated `configure` only | Rejected — breaks reproducibility and upstream identity; bypasses canonical source. |

Regeneration procedure (after patch apply, per provisioning run)
- Tools (already on tablet, **pin versions in wizard logs**): `autoconf` **2.73**, `autoheader` **2.73** (Termux).
- Working directory: fresh checkout root (e.g. `$HOME/experiments/arduino-ctags-m1l2/ctags`).
```bash
autoheader
autoconf
```
- **Do not** commit regenerated `configure`/`config.h.in` into upstream; treat them as **build-time generated** (same as M1-L). Optional: record SHA-256 of generated `configure` in experiment log for reproducibility auditing.

**Important:** Patching **`configure.ac` alone does not change an already-generated `configure`** from a prior run; wizard must **always** autogen after patch and before `./configure`.

Patch application strategy (automated provisioning)

1. **Obtain source:** `git clone --depth 1 --branch v5.8-arduino12 https://github.com/arduino/ctags <dir>`
2. **Verify commit:** `test "$(git rev-parse HEAD)" = 740e75e1dca4adaaae8e66f16fc1573220235107"` or **STOP** (upstream drift).
3. **Pre-patch fingerprint (fail if mismatch):** expect obsolete probe substring in `configure.ac`, e.g. lines matching `main() {` immediately after `#include <regex.h>` in the regcomp `AC_TRY_RUN` block. Optionally SHA-256 the `configure.ac` file at pinned commit: record at M1-L2 execution time.
4. **Apply patch:** from ctags checkout root, `patch -p1 < $REPO/android/patches/ctag_regex_test.patch` (or `git apply --check` / `git apply` on that file). **STOP** if hunks reject.
5. **Detect already applied:** `grep -q '#include <stdlib.h>' configure.ac` in the regcomp block **and** `grep -q 'int main(void)' configure.ac` in same block — skip apply if both true **and** obsolete `main() {` absent.
6. **Regenerate:** `autoheader && autoconf` (required).
7. **Build:** same native commands as M1-L (`./configure CC=clang CFLAGS="-O2" LDFLAGS=""`, `make ctags` with `PROGRAM_VERSION`), output e.g. `$HOME/experiments/arduino-ctags-m1l2/ctags-m1l2`.

Experiment layout (proposed)
- Directory: `$HOME/experiments/arduino-ctags-m1l2` (do **not** reuse or overwrite `arduino-ctags-m1l`).
- Log: `$HOME/experiments/arduino-ctags-m1l2/build.log`

Validation procedure (M1-L2 execution — **not run in this planning task**)

1. Fresh isolated checkout at pinned commit; apply patch; autogen; build with Termux Clang (**no** `-std=gnu89` / no package installs).
2. **`config.log`:** `checking if regcomp works...` → **`yes`** (program compiled **and** ran).
3. **`config.h`:** `#define HAVE_REGCOMP 1`; **`REGCOMP_BROKEN` must not be defined**; typically **`CHECK_REGCOMP` unset** on native successful run (unlike cross-build `CHECK_REGCOMP` path in CI).
4. **Binary:** `readelf -h` AArch64; harmless **`ctags-m1l2 --version`** exit `0`, version string `5.8-arduino12`.
5. **Regex feature:** `--version` **optional compiled features** includes **`regex`** (see `options.c` `featureList` under `HAVE_REGEX`); `--help` lists **`--regex-<LANG>=…`**.
6. **Compare M1-L vs M1-L2:** document SHA-256 difference; M1-L shows `+wildcards` only; M1-L2 should show `+regex` (and `+wildcards`). Core tag parsers unchanged; regex path re-enabled.

Expected outcome classification
- **Outcome A** if build + configure `regcomp works yes` + no `REGCOMP_BROKEN` + `+regex` in `--version`.
- **Outcome B** if build succeeds but probe or feature checks fail.
- **Outcome C / P** per M1-L taxonomy if build blocked.

Remaining uncertainties (after M1-L2, still out of scope for M1)
- Arduino CLI / builder exact `ctags` invocation and whether sketch preprocess **requires** `--regex` (M6).
- Behavioral equivalence vs Arduino static `linux_arm64` release binary (linking still dynamic on Termux vs CI `-static`).

Exclusions (M1-L2 execution, when run)
- Patch file exists in dev repo only until M1-L2 applies it on tablet; no configure/make/install/CLI until that milestone runs.

### M1-M: `ctags` 5.8-arduino12 patched build + installation (COMPLETED)

Status: **COMPLETED SUCCESSFULLY**

Classification: **OUTCOME A** (patched build, regex enabled, filesystem installedness)

Remote execution: `ssh android-tablet`

Experiment directory (fresh; M1-L tree untouched): `$HOME/experiments/arduino-ctags-m1m`

Pinned upstream (verified)
- Repository: https://github.com/arduino/ctags
- Tag: `v5.8-arduino12` (lightweight)
- Commit: `740e75e1dca4adaaae8e66f16fc1573220235107`
- Checkout: `$HOME/experiments/arduino-ctags-m1m/ctags`

Patch (approved; dev repo `android/patches/ctag_regex_test.patch`)
- Copied to tablet: `$HOME/experiments/arduino-ctags-m1m/ctag_regex_test.patch`
- SHA-256: `943dab5805f7604362581677d9a30155dc81f03973bc77195f315ac838e97264` (recorded in `$HOME/experiments/arduino-ctags-m1m/patch.sha256`)
- Application: `patch -p1 < "$HOME/experiments/arduino-ctags-m1m/ctag_regex_test.patch"` from checkout root
- Result: **only `configure.ac` modified** (tracked `git diff --name-only`); hunk succeeded (GNU patch reported fuzz 1, offset 1 line)
- M1-L experiment `$HOME/experiments/arduino-ctags-m1l` **not modified**

Autoconf regeneration (exit **0** both)
- `autoconf` (GNU Autoconf) **2.73**; `autoheader` **2.73**
```bash
cd "$HOME/experiments/arduino-ctags-m1m/ctags"
autoheader
autoconf
```

Native build (Termux Clang **21.1.8**; **no** package installs)
```bash
./configure CC=clang CFLAGS="-O2" LDFLAGS=""
# configure exit 0 — configure transcript: $HOME/experiments/arduino-ctags-m1m/configure.full.out
make -j8 CFLAGS="-O2 -DPROGRAM_VERSION=\"5.8-arduino12\"" ctags
# make exit 0 (see note below on first attempt)
cp -p ctags "$HOME/experiments/arduino-ctags-m1m/ctags-m1m"
chmod 0755 "$HOME/experiments/arduino-ctags-m1m/ctags-m1m"
```
- Combined log: `$HOME/experiments/arduino-ctags-m1m/build.log` (first `make` in same session failed when `PROGRAM_VERSION` macro lost string quotes; successful build used escaped quotes as in M1-L).
- **`checking if regcomp works... yes`** (in `configure.full.out`)

Regex / `config.h` (patched build)
- `#define HAVE_REGCOMP 1`
- **`REGCOMP_BROKEN` not defined** (`/* #undef REGCOMP_BROKEN */` only)
- `HAVE_REGEX` enabled via `general.h` (`HAVE_REGCOMP && !REGCOMP_BROKEN`)

Executable validation (`$HOME/experiments/arduino-ctags-m1m/ctags-m1m`)
- ELF64 **AArch64**; **DYN**; `NEEDED`: `libdl.so`, `libc.so`; Termux RUNPATH; no `GLIBC_` strings observed
- `--version` exit **0**; line: `Exuberant Ctags 5.8-arduino12`; optional features: **`+wildcards, +regex`** (M1-L artifact had `+wildcards` only)
- `--help` lists `--regex-<LANG>=/line_pattern/name_pattern/[flags]`

Comparison M1-L vs M1-M artifacts
- M1-L: `$HOME/experiments/arduino-ctags-m1l/ctags-m1l` (unpatched; regex disabled)
- M1-M: `$HOME/experiments/arduino-ctags-m1m/ctags-m1m` SHA-256: `887374242095dac584ec643e98dcf8cfe097c0e5cfa4d2f46e873f4e9e39d7d4`

Package index / data directory
- `builtin` tool `ctags` version **`5.8-arduino12`** (flat `tools[]` entry on tablet)
- `directories.data` → `$HOME` (unchanged)

Installation
- Destination: `$HOME/packages/builtin/tools/ctags/5.8-arduino12/ctags`
- Pre-install: destination absent; other builtin tools present (serial-monitor, serial-discovery, mdns-discovery, dfu-discovery)
```bash
mkdir -p "$HOME/packages/builtin/tools/ctags/5.8-arduino12"
cp -p "$HOME/experiments/arduino-ctags-m1m/ctags-m1m" \
      "$HOME/packages/builtin/tools/ctags/5.8-arduino12/ctags"
chmod 0755 "$HOME/packages/builtin/tools/ctags/5.8-arduino12/ctags"
```
- Permissions **0755**; directory contains only `ctags`
- SHA-256(source) == SHA-256(destination) == `887374242095dac584ec643e98dcf8cfe097c0e5cfa4d2f46e873f4e9e39d7d4`
- Installed `--version`: **`+regex`** retained

Established (M1-M)
- Patched `ctags@5.8-arduino12` native build with POSIX regex support restored on Termux
- Filesystem `ToolRelease.IsInstalled()` condition satisfied for final builtin tool

Not established (M1-M)
- Arduino CLI runtime recognition / `arduino-cli` init (M2)
- Sketch preprocess / compile integration (M6)
- DFU/USB runtime (unchanged from M1-J/K)

Wizard provisioning (design only — implement in wizard, not M1-M)
1. Clone `v5.8-arduino12` @ commit `740e75e1dca4adaaae8e66f16fc1573220235107`
2. Verify commit + obsolete `configure.ac` probe fingerprint
3. Apply `android/patches/ctag_regex_test.patch` (verify SHA-256)
4. `autoheader && autoconf` (Autoconf **2.73**)
5. `./configure CC=clang CFLAGS="-O2" LDFLAGS=""`
6. `make ctags` with `CFLAGS="-O2 -DPROGRAM_VERSION=\"5.8-arduino12\""`
7. Assert `regcomp works... yes` and `+regex` in `--version`
8. Install to `$HOME/packages/builtin/tools/ctags/5.8-arduino12/ctags`

Exclusions honored
- No Arduino CLI execution; no M1-L tree changes; no Termux package changes; no upstream production `.c` patches

### M2 handoff (builtin toolchain on tablet; planning only)

After M1-D through M1-M, the native Android builtin set under `$HOME/packages/builtin/tools/` is:

| Tool | Version | Status |
|------|---------|--------|
| `serial-monitor` | 0.15.0 | Installed (M1-D) |
| `serial-discovery` | 1.5.2 | Installed (M1-G) |
| `mdns-discovery` | 1.1.0 | Installed (M1-I) |
| `dfu-discovery` | 0.1.2 | Installed (M1-K) |
| `ctags` | 5.8-arduino12 | Installed (M1-M, patched **+regex**) |

Preferred direction (unchanged):
- Native upstream source builds on Android/Termux using Arduino CLI’s existing builtin layout.
- Prefer configuration/packaging over Arduino CLI source forks.
- **Architectural decision (wizard automation):** the Android Arduino Wizard should eventually **automate** native source builds and installation into this layout; do **not** treat shipping precompiled Android binaries as the default distribution model. Detailed wizard provisioning design is deferred until M2+ proves CLI initialization; **do not implement automation in M1**.

M2 should assume filesystem-installed natives for all indexed builtin tools before running `arduino-cli board list --format json`; flavor/download bypass is the goal (runtime recognition still must be demonstrated in M2).

### Architecture decision (M1 investigation only; no PTY/runtime protocol execution)
**Primary strategy (evidence from M1-B through M1-J):** native Termux compilation of upstream builtin tool sources, installed into Arduino CLI’s existing `packages/builtin/tools/<tool>/<version>/<tool-name>` layout (wizard automation deferred).

**Contingency only (not co-primary):** Android→Linux **prebuilt flavor** reuse would require per-tool compatibility evidence (Bionic vs glibc, CGO/libusb, static vs dynamic linking). M1-J CGO build success on-device argues against assuming Linux ARM64 archives are interchangeable.

Remaining M1 toolchain install work: **none** (all six builtin tools filesystem-installed). Runtime / CLI validation deferred to M2+.

M2 failure/rollback sketch (NOT executed in M1)
1. If a tool cannot be built natively and Linux artifacts fail loader/runtime checks, stop and reassess (source fork or tool-specific Android packaging) before wizard integration.
2. Never change wizard/plugin behavior until M2 initialization is confirmed to work.

Dependencies
- SSH access to tablet
- ability to read Arduino CLI source in `$HOME/arduino-cli`
- enough disk space in Termux (tool builds)

Explicit out-of-scope items in M1
- No USB bridge changes
- No discovery changes yet (M4 owns that)
- No upload experiments yet
 - No PTY communication testing / Arduino CLI builtin integration validation in M1

### Unresolved runtime experiments (remaining after M1-B through M1-J)
1. Do the termios raw-mode behavior and DTR/RTS modem-control ioctls work correctly on the PTY provided by the USB->PTY bridge?
2. Arduino CLI runtime recognition for filesystem-installed builtin tools — **UNVERIFIED** until M2 (all six builtin tools installed through **M1-M**, including patched `ctags`).
3. M1 toolchain filesystem closure: **complete** through M1-M (incl. patched `ctags`).
4. Post-startup discovery behavior on Android (mDNS multicast, libusb DFU, serial/uevent) — **UNVERIFIED**; M1-H/J build/install gates do not exercise discovery protocols.

Acceptance criteria for M1
1. A documented compatibility matrix for the builtin tools and their exact versions (see **M1 builtin tool compatibility matrix** above; update as M1-H–M1-M execute).
2. A recommended implementation strategy supported by source evidence (how Arduino CLI selects/installs builtin tools on Android).
3. Identification of unresolved runtime experiments (what must be proven on the tablet).
4. Exact implementation scope for M2 (which tools/steps will be executed there).
5. Bounded experiment definitions for M1-H through M1-M: **all executed** (M1-L2 patch validated within M1-M).
6. Explicit approval gate before beginning M2.

========================================================
M2: Arduino CLI initialization on Android
========================================================

**Status (2026-12-31):** **SATISFIED on reference tablet** for init + **`board list --format json`** (empty bus and CPX paths, A10). Evidence: v5.0A / [runtime reference](../reports/android_arduino_runtime_reference.md) §11. This section preserves the original M2 spec and M1-era planning text below.

Objective
- Make `arduino-cli board list --format json` initialize without builtin tool flavor/download errors.

### Investigation
Existing evidence
- Current failure output is known (see M2 plan baseline from earlier work).

Unknowns
1. The correct Arduino CLI data directory on Android/Termux:
   - current observed path:
     - `/data/data/com.termux/files/home/packages/builtin/tools`
   - whether to use `ARDUINO_DATA_DIR` or allow default “home directory” data layout to remain.
2. Whether the builtin tool download will succeed once tool flavor compatibility is fixed (M1).

Investigation tasks (before implementation)
1. Inspect CLI config defaults:
   - confirm which config file is used (`$HOME/arduino-cli.yaml`)
   - confirm whether `directories.data` is default `"."` or overridden.
2. Confirm if any existing partial builtin tools exist (avoid redundant install).
3. Determine the “safe data directory” rule:
   - preserve existing `$HOME/arduino-cli` checkout and avoid migrating other directories without a preservation plan.

Files/components involved
- Arduino CLI runtime + source in `$HOME/arduino-cli`
- Arduino CLI configuration (`$HOME/arduino-cli.yaml` and/or env vars)

### Implementation
Proposed implementation
1. Use the known-working baseline from completed M1 build/install milestones:
   - `serial-monitor@0.15.0` — M1-B build + M1-D install (Outcome A build; filesystem installed).
   - `serial-discovery@1.5.2` — M1-F build + M1-G install.
   - `mdns-discovery@1.1.0` — M1-H build (Outcome A) + M1-I install (filesystem Outcome A).
   - `dfu-discovery@0.1.2` — M1-J native build + M1-K install (filesystem Outcome A).
   - `ctags@5.8-arduino12` — M1-M patched build + install (**+regex**); M1-L unpatched baseline retained in experiment dir only.
   - Arduino CLI runtime recognition remains **unverified** for all installed tools.
   - Do not repeat completed M1 build/install experiments in M2 unless a regression is suspected.
2. Determine and implement Arduino CLI builtin tool integration strategy (configuration/packaging-first; prefer no source/CLI changes):
   - Determine Arduino CLI builtin tool installation directory structure.
   - Determine how Arduino CLI recognizes an already-installed matching tool.
   - Determine whether locally built Android `builtin:serial-monitor` binaries can be registered/placed so Arduino CLI can execute it without modifying Arduino CLI source.
   - Determine whether Android host-flavor matching affects recognition.
3. Ensure Arduino CLI data dir is stable for subsequent runs:
   - prefer preserving existing Termux layout and only set `directories.data` if needed for correctness and isolation.
   - do not require or rely on root.

Rollback/cleanup:
- If initialization still fails, revert any tool-placement/integration changes and restore the prior “working” tool install state (no extra config migration).

### Validation
Exact validation commands (tablet)
1. `arduino-cli board list --format json`

Acceptance criteria (M2)
1. Output JSON is produced without warnings:
   - no “no versions available for the current OS” warnings
   - no “discovery builtin:* not installed”
2. `detected_ports` may be empty at this stage (allowed) as long as initialization succeeds.

Failure/rollback procedure
1. If initialization still fails:
   - do not proceed to M3
   - revert to the previous tool install state
   - adjust tool compatibility strategy (M1).

Dependencies
- M1-A through M1-G completed for `serial-monitor@0.15.0` and `serial-discovery@1.5.2` (native build + filesystem install).
- **M1-M complete** before M2: all six builtin tools filesystem-installed on tablet (M1-D through M1-M). M2 may proceed to Arduino CLI init experiments when approved; runtime recognition still **UNVERIFIED**.
- Tablet `package_index.json` builtin versions verified to match install directory names (especially `ctags` relaxed semver directory).

### M2 prerequisites (planning)
1. Filesystem-installed native AArch64 executables for each builtin tool/version referenced by the tablet index (minimum set in compatibility matrix).
2. No assumption that Linux `linuxaarch64` prebuilt archives run on Bionic Termux.
3. First M2 validation command remains `arduino-cli board list --format json` (init + discovery start); acceptance allows empty `detected_ports`.
4. Arduino CLI configuration/data directory preservation rules from M1-C/M1-D still apply.

Explicit out-of-scope items
- do not attempt PTY discovery extensions (M4)

========================================================
M3: Arduino CLI serial monitoring through PTY
========================================================

**Status (2026-12-31):** **MONITOR INVOCATION TESTED**; **PTY I/O NOT TESTED** — blocked during board/platform resolution (`arduino:samd` / FQBN) before serial-monitor opens the PTY (runtime reference §11–§12). Not a USB-bridge failure.

Objective
- Make `arduino-cli monitor` communicate with the existing `/dev/pts/N` PTY bridge.
  - M3 validates Arduino CLI serial monitoring independently of Code::Blocks Serial Monitor UI/session changes (no Code::Blocks modifications required in M3).

### Investigation
Existing evidence
- Serial monitor invocation syntax is known from Code::Blocks:
  - the plugin runs `arduino-cli monitor -p "<port>" -c baudrate=<baud> -q`
- Arduino CLI monitor command supports `--protocol` (`-l`) and `--fqbn` (`-b`) flags:
  - TO VERIFY (tablet `arduino-cli monitor -h` and/or source inspection in `$HOME/arduino-cli`)

Unknowns
1. Whether Code::Blocks must be changed to pass `--protocol serial` and/or `--fqbn` to avoid requiring board discovery for monitor settings.
2. Whether the downloaded `serial-monitor` binary supports opening PTYs on android in the needed way (termios raw mode, modem bits).
3. DTR/RTS behavior for SAMD CDC->TTY bridge:
   - does it require toggles or can it be ignored?

Investigation tasks
1. Determine why monitor currently depends on discovery in practice:
   - in current plugin implementation, monitor cmd does not pass `-l` or `-b`.
   - Arduino CLI may attempt board detection when `--fqbn` is not provided and/or when port protocol is not specified.
2. Establish which monitor flags bypass dependency on board list:
   - at minimum, pass `--protocol serial` to bypass protocol discovery.
   - optionally pass `--fqbn` to bypass DetectFQBN.
3. Determine whether `arduino-cli monitor` requires `--fqbn/-b` for this board/port combination:
   - if required, determine the correct FQBN value via CLI help (`arduino-cli monitor -h`) and/or source inspection.

Files/components involved (Code::Blocks) [M5-only: M3 is Arduino CLI validation]
1. `src/plugins/arduino/ArduinoSerialMonitorSession.cpp`
   - modify monitor command string construction in `Connect()`
2. Optionally `src/plugins/arduino/arduino_cli_shared.cpp`
   - reuse or factor sketch yaml reading helpers used by Runner
3. `src/plugins/arduino/ArduinoSerialMonitorPane.cpp`
   - add Android-only “manual port” entry UI or a mechanism to connect to a provided port address without relying on dropdown discovery.

### Implementation
Proposed implementation
M3 validates the Arduino CLI monitor invocation; Code::Blocks UI/session changes are handled in M5.
1. Monitor subprocess command improvements (Android-guarded first; then generalize if safe):
   - append `-l serial` to force serial protocol.
   - pass `-b <fqbn>` if the monitor can read `sketch.yaml default_fqbn` from the current project; otherwise allow generic mode but document risk.
2. Manual PTY port connection capability (moved to M5):
   - implement the UI/session manual port entry and connection behavior in M5.

### Validation
Exact validation commands (tablet)
Assumptions:
- the PTY is already created by the known-good bridge (started outside Code::Blocks as part of testing).
- you can discover the actual PTY path from bridge output or `ls` within accessible scope. If `/dev/pts` is not listable, use bridge output.

Validation sequence:
1. With bridge running, record actual PTY path, e.g. `PTY=/dev/pts/<N>`.
2. Verify monitor connectivity directly (outside Code::Blocks first):
   - Verify the exact command-line syntax against the installed CLI:
     - TO VERIFY candidate command (no FQBN):
       - `arduino-cli monitor -p "$PTY" -l serial -c baudrate=9600 -q`
   - If the CLI reports that an FQBN is required:
     - determine the correct flag and value (likely `-b <FQBN>`) via `arduino-cli monitor -h` and/or source inspection
     - re-run the monitor with the required `-b <FQBN>`
3. Hello World reception:
   - run monitor and confirm output contains `Hello World`.
4. ping/pong:
   - in a second SSH session:
     - `printf 'ping\n' > "$PTY"`
   - observe `pong` in monitor output.

Acceptance criteria (M3)
1. Arduino CLI opens the actual PTY path provided to `--port` (no hard-coded `/dev/pts/0`).
2. It receives periodic "Hello World".
3. Sending lowercase "ping" followed by LF produces lowercase "pong".
4. Monitor exits cleanly.
5. The existing PTY bridge remains functional.
6. No Code::Blocks source modifications are required for this milestone.

Failure/rollback procedure
1. If monitor opens PTY but no data is received:
   - do not change bridge
   - test DTR/RTS effects:
     - TO VERIFY by passing/adjusting any monitor settings if supported by Code::Blocks or CLI flags.
2. If monitor fails to open the PTY:
   - revisit builtin tool compatibility strategy (M1)
   - stop further milestones.

Dependencies
- M2 completed (Arduino CLI init works)
- working USB->PTY bridge present

Explicit out-of-scope items
- PTY discovery improvements in `board list` (M4)

========================================================
M4: Android-aware PTY discovery
========================================================

**Status (2026-12-31):** **PARTIALLY SATISFIED on Android** — CPX PTY + vid/pid in **`board list`** **VERIFIED** (A10); implementation is **patched serial-discovery** + **manager IPC** (v5.0A A9/A10), not an in-tree Code::Blocks change. **G3-R** Linux **`serial-discovery`** regression **NOT TESTED** (runtime reference: **G3-R PARTIAL**).

Objective
- Make `arduino-cli board list --format json` return only the active USB->PTY bridge PTY as a serial port, without listing unrelated terminal PTYs.
 - Before choosing any PTY registration/identification mechanism, inspect both the USB->PTY bridge behavior and the existing `serial-discovery` implementation code to determine what signals can be used reliably on Android/Termux.

### Investigation
Existing evidence
- Serial discovery is USB-oriented and likely does not enumerate `/dev/pts/*`.
- Termux-serial-tty bridge is known-good and preserves PTY numbers dynamically.

Unknowns
1. How to associate a given `/dev/pts/N` instance with the bridge instance reliably.
2. Whether the bridge already provides stable metadata (e.g. labels, symlinks, stdout lines containing PTY paths, or a predictable marker file).
3. Whether Arduino CLI discovery is acceptable to extend in a minimal way or if a new Android-specific discovery tool is required.

Investigation tasks
1. Inspect the Termux-serial-tty repository behavior for:
   - how it chooses PTYs
   - how it outputs the PTY path
   - whether it creates any persistent marker files or symlinks
2. Inspect Arduino builtin discovery architecture:
   - `serial-discovery` port enumeration strategy (USB-focused filters)
   - whether it supports a mode to enumerate PTYs on Android
3. Evaluate candidate discovery designs (dedicated Android discovery tool is fallback only):
   - A. Bridge-generated registration metadata
   - B. Dedicated Android pluggable discovery tool
   - C. Narrow extension of serial-discovery
   - D. Explicit registered-port configuration

Files/components involved
1. Arduino CLI builtin discovery tool(s):
   - likely `serial-discovery` (and/or a new android-specific discovery tool)
2. Arduino CLI package index / tool installation strategy (from M1/M2)
3. Code::Blocks plugin (indirect):
   - Serial Monitor port dropdown uses `board list`

### Implementation
Proposed implementation (choose after investigation)
Candidate plan that preserves maintenance cost:
1. Prefer extending existing `serial-discovery` infrastructure (design C, narrow extension) gated on Android; only consider dedicated Android discovery (design B) if design C cannot reliably identify bridge-owned PTYs:
   - when `runtime.GOOS == android`, add an optional PTY enumeration mode.
   - filter candidate PTYs using a bridge-specific marker:
     - marker could be a stable file path created by the bridge
     - or an environment variable exported to the discovery subprocess (TO VERIFY).
2. If no reliable marker exists, fall back to design D:
   - introduce a documented config key in Arduino CLI config or environment specifying the permitted PTY path(s).
   - Code::Blocks wizard/plugin can set this key only if allowed by your deployment policy.

Acceptance criteria (M4)
1. `arduino-cli board list --format json` includes:
   - a serial port entry whose address matches the active bridge PTY (e.g. `/dev/pts/<N>`)
2. It does not include:
   - unrelated terminal PTYs (must be filtered)

### Validation
Exact validation commands (tablet)
1. Start bridge and record the PTY path.
2. Run:
   - `arduino-cli board list --format json`
3. Validate the presence/absence:
   - confirm the PTY path is present in `detected_ports[][].port.address`

Failure/rollback procedure
1. If discovery includes unrelated PTYs:
   - stop and tighten filtering logic
2. If discovery never lists the PTY:
   - do not modify Serial Monitor UI; return to M3 manual entry workflow.

Dependencies
- M2 completed
- Termux-serial-tty marker investigation completed

Explicit out-of-scope items
- No changes to Serial Monitor pane UX in this milestone (except to use updated dropdown output)

========================================================
M5: Code::Blocks Arduino Serial Monitor integration
========================================================

**Status (2026-12-31):** **NOT TESTED** in A10 scope (direct **`arduino-cli`** validated; IDE Serial Monitor pane + wizard permission flow not acceptance-tested — runtime reference §1.1).

Objective
- Verify end-to-end in the Code::Blocks UI:
  - PTY appears in the port dropdown (after M4)
  - connect
  - receive Hello World
  - send ping and receive pong

### Investigation
Existing evidence
- Plugin already launches `arduino-cli monitor` subprocess and offers send/line ending selection.
- Current port dropdown depends on `arduino-cli board list`.

Unknowns
1. Whether the monitor send path (plugin writes bytes to stdin) matches device expectations:
   - plugin line ending uses None/LF/CR/CRLF selection.
2. Whether quitting and disconnecting releases PTY cleanly enough for bridge continuity.

Investigation tasks
1. Ensure plugin passes correct command line options after changes in M3:
   - confirm monitor command still includes `-p`, baud config, quiet mode.
2. Confirm plugin can reconnect after disconnect:
   - existing logic handles state and termination events; verify Android stability.

Files/components involved
1. `src/plugins/arduino/ArduinoSerialMonitorPane.cpp`
2. `src/plugins/arduino/ArduinoSerialMonitorSession.cpp`

### Implementation
Proposed implementation
1. Implement/enable Android-only manual port entry UI so a provided PTY path (e.g. `/dev/pts/<N>`) can be used even when `arduino-cli board list` does not enumerate the bridge PTY; when discovery does list it, prefer the discovered dropdown entry.
2. Ensure line ending selection is used as expected when sending `ping`.
3. Ensure the monitor disconnect lifecycle terminates the `arduino-cli monitor` process cleanly.

### Validation
Validation steps (Android; via Code::Blocks runtime)
1. Confirm PTY appears in dropdown:
   - start bridge
   - open Serial Monitor pane
   - click Refresh ports
2. Connect to that PTY
3. Confirm Hello World reception
4. Send `ping` with LF and confirm `pong`
5. Disconnect and confirm the monitor state updates
6. Reconnect and re-verify ping/pong
7. Ensure desktop platforms behave:
   - no regressions on macOS/Windows/Linux (best effort until explicit Android testing completes)

Acceptance criteria (M5)
1. Hello World displayed in Code::Blocks Serial Monitor.
2. Sending lowercase `ping` with LF produces lowercase `pong`.
3. Disconnect/reconnect works without hanging or crashing the Code::Blocks process.

Failure/rollback procedure
1. If UI works but data path fails:
   - treat as M3 tool incompatibility or monitor cmd mismatch (rollback to last known working M3 variant).
2. If UI breaks other platforms:
   - revert Android-specific changes to be more narrowly guarded.

Dependencies
- M3 + M4 completed

Explicit out-of-scope items
- Automatic bridge launching within this milestone

========================================================
M6: Adafruit SAMD toolchain and compilation
========================================================

**Status (2026-12-31):** **NOT TESTED** — no **adafruit:samd** platform on reference tablet; board identity **B** **NOT SATISFIED** (runtime reference §11).

Objective
- Make Arduino CLI compile an Adafruit Circuit Playground Express sketch on Android natively.

### Investigation
Existing evidence
- Wizard already generates an `.ino` and `sketch.yaml` (`default_fqbn`).
- Wizard build command compiles via `arduino-cli compile --build-path build --libraries libraries`.

Unknowns
1. Whether Adafruit `adafruit:samd` core and its host tools are compatible with Android/Termux.
2. Whether `arduino-cli` needs `board_manager.additional_urls` to find Adafruit cores.
3. Library availability and linking:
   - the CPX template includes `Adafruit Circuit Playground` code.

Investigation tasks
1. Validate FQBN:
   - expected: `adafruit:samd:adafruit_circuitplayground_m0`
   - confirm installed core list matches this.
2. Validate compilation pipeline:
   - ensure wizard-generated project structure matches `arduino-cli compile` expectations (it uses `--libraries libraries` and build/ output).
3. Investigate required cores and libs:
   - `arduino-cli core install adafruit:samd` if needed
   - `arduino-cli lib install "Adafruit Circuit Playground"` if needed

Files/components involved
- Wizard generation:
  - `src/plugins/scriptedwizard/resources/arduino/wizard.script`
  - `src/plugins/scriptedwizard/resources/arduino/files/*`
- Arduino CLI on Android:
  - `arduino-cli core install` behavior once init works (M2)

### Implementation
Proposed implementation
1. Ensure CLI initialization works (M1/M2).
2. Update/extend wizard logic only if needed to install the correct core:
   - TO VERIFY: wizard core install mechanics hook/guard used for this flow (naming may be AVR-specific even if behavior is broader).
   - Android plan must verify that the core install step supports the SAMD core implied by CPX FQBN.
3. Ensure CPX sketch template includes the correct library include and that the library can be resolved by CLI.

### Validation
Validation commands (tablet)
1. In the generated wizard project directory:
   - `arduino-cli core list`
2. If needed:
   - `arduino-cli core install adafruit:samd`
   - `arduino-cli lib install "Adafruit Circuit Playground"`
3. Compile:
   - `arduino-cli compile --build-path build --libraries libraries`

Acceptance criteria (M6)
1. Compilation succeeds for the generated CPX sketch.
2. `arduino-cli compile` exits 0.
3. Build output indicates SAMD build:
   - TO VERIFY: presence of `arm-none-eabi` toolchain output or target binaries
4. Wizard board selection behavior is correct when no physical board is connected:
   - project creation can proceed using the intentional Arduino Uno fallback.
   - it does not automatically select Circuit Playground Express without explicit board detection.

Failure/rollback procedure
1. If core install fails:
   - revisit M1 tool compatibility (host tools for core may be non-android-friendly).
2. If library resolution fails:
   - update wizard to install required additional libraries during the wizard run only if policy allows.

Dependencies
- M2 completed
- correct core selection for the selected FQBN

Explicit out-of-scope items
- Firmware upload (M7)

========================================================
M7: Android sketch upload through existing bootloader (safety gated)
========================================================

**Status (2026-12-31):** **NOT TESTED**. Upload constraints: stock **`bossac`** cannot use raw Termux USB FD; **`--port`** on a discovered PTY may be possible in principle; bootloader SAM-BA / serial-control **unverified**; **no BOSSA modification selected** (runtime reference §7.3).

Objective
- Upload a sketch to the physical Circuit Playground Express through the existing bootloader path using Arduino CLI uploader.

### Investigation
Existing evidence
- Upload through Arduino CLI is already wired to Code::Blocks upload via `ArduinoRunner`.
- Bridge in normal-mode works for monitoring; bootloader mode may behave differently.
- The existing successful ping/pong proves only **normal application-mode CDC communication**; it does not establish bootloader upload compatibility.

Unknowns
1. Whether the upload recipe requires additional USB reset/re-enumeration mechanisms beyond the PTY path.
2. Whether Arduino CLI upload in this environment can interact with the bootloader using the available port/transport.
3. Whether `bossac`/SAM-BA uploader path can work through the PTY bridge without changing bridge behavior.

Investigation tasks (read-only)
1. Bootloader USB VID/PID identity for the Circuit Playground Express (application-mode vs bootloader-mode).
2. USB interface descriptors exposed during bootloader-mode enumeration.
3. CDC-ACM endpoint configuration during bootloader-mode (what interfaces/endpoints BOSSA/SAM-BA expects).
4. Android USB permission reacquisition behavior after bootloader re-enumeration.
5. Bootloader serial/SAM-BA transport requirements (protocol/baud/initial handshake assumptions).
6. 1200-baud touch behavior: what state transition occurs and what new USB identity/port should be used after.
7. Whether the existing USB-to-PTY bridge can support the bootloader-mode communication requirements (or whether it is normal-mode only).
8. Exact BOSSA version and upload recipe selected by the installed Adafruit SAMD core (including flash offset, erase/write flags, and reset behavior).
9. Flash offset, erase/write semantics, and preservation boundaries required to keep the existing bootloader intact.
10. Recovery procedure if an ordinary sketch upload fails (without using failed uploads as the discovery method for bootloader behavior).

Files/components involved
- Code::Blocks upload:
  - `src/plugins/arduino/ArduinoRunner.cpp`
  - runner passes `-p <port>` derived from board list.
- Arduino core packaging:
  - depends on Adafruit SAMD core installed on tablet (M6)

### Implementation
Proposed implementation (only after read-only bootloader investigation completes and you explicitly approve the first firmware write attempt)
1. Ensure Serial Monitor ownership is released before upload:
   - `ArduinoPlugin::PrepareUploadReleaseMonitor()` already releases serial monitor if connected to the same port.
2. Ensure correct port is provided to uploader:
   - in this environment the uploader may need the CDC serial port, not the PTY.
   - if the uploader expects a real `/dev/ttyACM*` port, PTY may not be suitable; detect this via uploader failure logs.
3. Provide Android-specific port replacement if needed:
   - if upload requires a changed port after USB bootloader enumeration, implement a safe port re-resolve step in upload runner.
   - this is optional and only if evidence shows it is necessary.

### Validation
Validation and safety acceptance criteria (human-in-the-loop)
1. Safety precheck:
   - DO NOT attempt firmware write until you explicitly approve this milestone run.
2. Pre-upload validation:
   - run compile success checks (M6)
   - run upload with verbose logging and confirm uploader tool and flags match expectations
3. Upload acceptance:
   - uploader exit 0
   - subsequent serial monitor receives expected CPX response (Hello World / boot messages)

Exact validation commands (tablet)
1. Compile already validated in M6.
2. Upload performed by Code::Blocks Run/Build+Run.
3. After upload:
   - open serial monitor and confirm `Hello World`.

Failure/rollback procedure
1. If upload fails:
   - do not retry indefinitely
   - preserve device state and logs
2. Do not change bridge/bootloader without a separate safety review.

Dependencies
- explicit approval to do firmware writes
- M6 completed
- builtin tool compatibility stable

Explicit out-of-scope items
- Bootloader replacement / OpenOCD programming (explicitly excluded)

========================================================
M8: Android Arduino Wizard end-to-end validation
========================================================

**Status (2026-12-31):** **NOT TESTED** — depends on **M3–M7**; clean-device one-shot provision **NOT DEMONSTRATED** (runtime reference §1.4).

Objective
- Confirm that the complete Code::Blocks wizard workflow operates correctly end-to-end on Android.

### Investigation
Existing evidence
- Wizard generation and compile commands are established on desktop and macOS.
- Android requires builtin tool compatibility and PTY discovery/monitoring.

Unknowns
1. Whether upload works through the PTY bridge under bootloader mode (M7).
2. Whether all required steps can be performed without user manual intervention beyond USB authorization.

### Implementation
Proposed implementation
- Integrate completion of M1-M7 with Android guards.

### Validation
Validation (Android; Code::Blocks runtime)
1. Launch Code::Blocks through existing Android launcher.
2. Use File -> New -> Project -> Arduino project.
3. Select Circuit Playground Express board/FQBN.
4. Build project.
5. Upload sketch (after M7 approval).
6. Open Arduino Serial Monitor.
7. Verify `Hello World`.
8. Send `ping` and verify `pong`.
9. Disconnect and reconnect.
10. Confirm no regressions on desktop platforms (best effort).

Acceptance criteria (M8)
1. Wizard flow: create -> build -> upload -> monitor -> exchange ping/pong succeeds on Android.
2. No hard-coded `/dev/pts/N`.
3. Logs are captured for failures.
4. When no physical board is connected, the wizard proceeds with the intentional Arduino Uno fallback behavior (and does not auto-select Circuit Playground Express).
5. When Arduino CLI initialization fails, the wizard distinguishes this from “no physical board detected” and surfaces the CLI initialization failure distinctly (without silently hiding it behind the Uno fallback).

Failure/rollback procedure
1. If any sub-milestone fails:
   - stop and roll back those code changes
   - keep previous stable Android behavior (e.g. manual port entry)

Dependencies
- M1-M7 completed

Explicit out-of-scope items
- General Android GUI improvements

## Dependencies and critical path
Critical path order:
1. M1 (builtin tool compatibility strategy and native tool runtime feasibility)
2. M2 (Arduino CLI init)
3. M3 (monitor communication using explicit PTY path)
4. M4 (discovery surfaces bridge PTY without noise)
5. M5 (UI integration to dropdown)
6. M6 (CPX compilation)
7. M7 (upload with safety approval)
8. M8 (end-to-end workflow)

## Android-specific compatibility strategy (guidance for implementers)
1. Distinguish Android from desktop Linux:
   - do not assume Linux built executables run on Bionic.
   - **Prefer** native Termux builds (`GOOS=android`, `GOARCH=arm64`) into Arduino CLI’s `packages/builtin/tools/` layout (M1 evidence). Treat Android→Linux prebuilt flavor reuse as a **contingency** requiring per-tool loader/link/runtime proof.
2. Guard platform logic:
   - C++: `__ANDROID__`
   - Go: runtime.GOOS checks are still needed for runtime identity (`runtime.GOOS == "android"`), but `GOOS=android` also satisfies Linux build-tag/file selection rules; don't require an explicit `android` build tag for Linux `_linux.go`-style sources.
3. Avoid broad discovery changes:
   - do not enumerate all PTYs.
   - ensure filtering is bridge-specific.

## Risk register

| Risk | Impact | Likelihood | Mitigation |
|------|--------|------------|------------|
| R1: Linux builtin tools cannot run on Android | High: blocks M2/M3 | Medium | All six builtins built and installed natively (M1-B–M1-M); `ctags` uses **`ctag_regex_test.patch`** for regex; M2 must confirm CLI accepts layout |
| R2: PTY discovery cannot be filtered well | Medium/High: dropdown noise or empty | Medium | Use explicit marker design (M4 investigation); keep manual port fallback from M3 |
| R3: monitor requires fqbn/protocol to avoid board list | Medium: monitor fails even with init working | High | M3 modifies monitor invocation to pass `--protocol serial` and `--fqbn` if possible |
| R4: upload requires real tty device, not PTY | High: upload fails after compile success | Medium | M7 requires upload logs to detect transport mismatch; adjust port selection strategy if needed |
| R5: DTR/RTS ioctl incompatibility on PTYs | Low/Medium | Low/Medium | Keep DTR/RTS changes optional; validate by ping/pong success |
| R6: Code::Blocks plugin changes regress desktop platforms | Medium | Low | Make Android changes tightly guarded and verify existing non-Android tests |
| R7: USB permission prompts interfere with automated steps | Medium | Medium | Identify explicitly which steps need user approval; document them in validation logs |

## Preservation and rollback strategy
Preserve:
1. USB->PTY bridge working revision and invocation.
2. Working Android Code::Blocks installation and Termux:X11 setup.
3. Arduino CLI binary until replacement/testing is complete (never overwrite blindly).

Rollback approach:
1. If any milestone fails, keep the previous state:
   - do not remove manual fallback UI if PTY discovery is incomplete.
2. Keep “monitor connectivity by explicit port path” as the safety fallback.

## Testing strategy

Unit/static validation:
- Build plan relies on verified source references:
  - wizard.script board list parsing and sketch.yaml generation
  - plugin serial monitor command invocation and JSON parsing
  - runner upload command construction

Android runtime validation:
- Use SSH for diagnostics:
  - initialization:
    - `arduino-cli board list --format json`
  - monitor:
    - `arduino-cli monitor -p <PTY> ...`
  - build:
    - `arduino-cli compile ...`

Explicit manual tests (not automated in this plan):
- Device interaction and pixel/LED verification for CPX (M7/M8)

## Open questions
1. (RESOLVED by M1-B) Does `serial-monitor` 0.15.0 compile natively on Android/ARM64 and link successfully, and can it start? Yes: native build succeeded and version startup probes ran under Termux.
2. (RESOLVED by M1-B) Does the resulting executable run correctly under Termux without immediate loader/runtime failures? Yes: version startup probes executed successfully.
3. Do the termios raw-mode behavior and DTR/RTS modem-control ioctls work correctly on the PTY produced by the USB->PTY bridge?
4. How should a locally built Android `builtin:serial-monitor` be registered/installed so Arduino CLI can execute it (without modifying Arduino CLI source)?
   - UPDATED: filesystem installedness/layout is confirmed by M1-D; Arduino CLI runtime recognition is still unverified.
5. (RESOLVED for filesystem layout) All indexed `builtin` tools filesystem-installed on tablet through **M1-M** (`serial-monitor`, `serial-discovery`, `mdns-discovery`, `dfu-discovery`, `ctags`). **Remaining:** Arduino CLI runtime recognition (M2).
6. (RESOLVED for native build) All six builtins build on Termux including patched `ctags` (**M1-M**). **Remaining:** DFU/USB runtime; compile-time `ctags` behavior (M6); Arduino CLI recognition (M2).

## Explicitly excluded work
- Bootloader replacement or OpenOCD programming.
- Any modifications that erase or reflash bootloader without explicit approval.
- Arbitrary broad discovery of all PTYs.
- Replacing Arduino CLI with Code::Blocks serial-only transport.
- Replacing or rewriting the Arduino wizard architecture.

## Source references (files and functions)
Arduino wizard / CLI:
- `src/plugins/scriptedwizard/resources/arduino/wizard.script`
  - `ArduinoDiscoverBoardsForWizard()`
  - `GetGeneratedFile()` (writes `.ino` and `sketch.yaml default_fqbn`)
  - `SetupProject()` (build_cmd: `arduino-cli compile --build-path build --libraries libraries`)
Arduino plugin:
- `src/plugins/arduino/ArduinoSerialMonitorSession.cpp`
  - monitor command construction
  - connects via `arduino-cli monitor -p "<port>" -c baudrate=<baud> -q`
- `src/plugins/arduino/arduino_cli_shared.cpp`
  - `ExecuteArduinoBoardList()`
  - `CollectSerialPortsFromBoardListJson()`
- `src/plugins/arduino/ArduinoRunner.cpp`
  - reads `sketch.yaml default_fqbn`
  - runs `arduino-cli board list`
  - runs upload: `arduino-cli upload --input-dir "<artifactDir>" -p "<port>"`
Android scripts:
- `android/launch-codeblocks.sh`
- `android/test_USB_com_Adafruit.cpp`

Builtin tools (serial-monitor / go-serial evidence for M1-A):
- `arduino/serial-monitor` (tag `v0.15.0` @ `13b8e8058fd5c3eb24e97cba091f3a897aa20afb`)
  - `main.go` (pluggable-monitor OPEN handler calls `serial.Open(boardPort, d.getMode())`; `d.getMode()` sets `serial.Mode.InitialStatusBits` from `dtr`/`rts`)
  - `go.mod` (Go `1.24.1`; dependencies incl. `go.bug.st/serial v1.6.3`)
- `go.bug.st/serial` (v1.6.3 @ `3449d2e7f6e82b73284be0b56548dd50a2d3e9f9`)
  - `serial.go` (`serial.Open` delegates to `nativeOpen`)
  - `serial_unix.go` (build constraint `linux || darwin || freebsd || openbsd`; `nativeOpen` uses `O_RDWR|O_NOCTTY|O_NDELAY`; sets raw mode and initializes `TIOCM_DTR`/`TIOCM_RTS`)
  - `serial_linux.go` (baud rate tables / termios helpers)

Builtin tool (serial-discovery evidence for M1-F/M1-G):
- `arduino/serial-discovery` (tag `v1.5.2` @ `fcbd39ac7c612a1dd8a9a300d0534324315e5908`)
  - README: plain `go build` produces `serial-discovery`
  - M1-F: native Android build target `GOOS=android GOARCH=arm64` produced an AArch64 executable; `-v` probe exit code `0`
  - M1-G: installed to `$HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery` with SHA-256 verified match; installed binary `-v` probe exit code `0`

Arduino CLI builtin init/discovery (evidence for M1-H–M1-M planning):
- `arduino/arduino-cli` @ `969ba18d7fe0fa5deb77f8f6859936814e008e78` — **VERIFIED** at `$HOME/arduino-cli` on tablet (2026-12-31); build **`go build -o arduino-cli`**; installed ELF commit identity **not established** ([runtime reference](../reports/android_arduino_runtime_reference.md) §7.1, Appendix A)
  - `commands/instances.go` — `builtinToolsToInstall` / install loop during instance init
  - `internal/arduino/cores/packagemanager/loader.go` — default `pluggable_discovery.required.*`; `loadBuiltinDiscoveries()` (`serial-discovery`, `mdns-discovery`)
  - `internal/arduino/cores/tools.go` — `ToolRelease.IsInstalled()` / `GetCompatibleFlavour()` (`runtime.GOOS` / `GOARCH`)

Builtin tools (remaining / completed native build experiments):
- `arduino/mdns-discovery` (tag `v1.1.0` @ `435f0445a9d70f48d7bbd4910da23394e8a44bf9`; M1-H Outcome A; `-v`/`--version` probes exit `0`)
- `arduino/dfu-discovery` (tag `v0.1.2` @ `d8474a7eb0279e7afb30ebd0a5f5de97fbb29530`; M1-J native CGO build exit `0`; M1-K filesystem install Outcome A; DFU protocol/USB runtime UNVERIFIED)
- `arduino/ctags` (tag `v5.8-arduino12` @ `740e75e1dca4adaaae8e66f16fc1573220235107`; patch `android/patches/ctag_regex_test.patch`; installed `$HOME/packages/builtin/tools/ctags/5.8-arduino12/ctags`; M1-L unpatched baseline `$HOME/experiments/arduino-ctags-m1l/ctags-m1l`)
Previous v4.x plans:
- `plans/versioning_plan_v4_10A.md`
- `plans/versioning_plan_v4_10B.md`
- `plans/versioning_plan_v4_4.md`
- `plans/versioning_plan_v4_4_1.md`
Android runtime (authoritative, 2026-12-31):
- `reports/android_arduino_runtime_reference.md`
- `plans/versioning_plan_v5_0A.md`, `plans/versioning_plan_v5_0A_done.md`

<!-- end -->
