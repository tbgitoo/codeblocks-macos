# Code::Blocks v2.0.1 - Windows Program Console (ConPTY backend)

## Status

M1 complete (compile/link verified on Windows wx33_64 toolchain).
M2 complete (standalone runtime pass, verified manually).
M3 complete within its bounded standalone scope: M3A complete (lifecycle audit), M3B/M3C/M3D/M3E runtime-verified.
M4A complete (architectural investigation).
M4B1 and M4B2 complete (build/link verified).
M4C PASS (manually runtime-verified via the SDK consumer probe with five sequential sessions; timing issue resolved in the test harness).
M4 is complete within its bounded SDK-consumer acceptance scope.

M5A: BUILD VERIFIED.
M5B: IMPLEMENTED AND BUILD VERIFIED; MANUAL GUI SMOKE TEST PASS (panel creation + basic docking/interaction + normal IDE shutdown).
M5C: PRODUCTION WINDOWS RUN LIFECYCLE DEFECT RESOLVED (user-reported runtime pass on production Program Console Run path).
M5C1: COMPLETE — ARCHITECTURAL INVESTIGATION.
M5C2: IMPLEMENTED — LIFECYCLE CORRECTION (`WinRunProcessTracker` + explicit Stop integration; user confirms defect resolved).
M6: IMPLEMENTED AND RUNTIME-VERIFIED FOR PREFERENCE ROUTING.
M7: PENDING FORMAL WINDOWS RUN ACCEPTANCE (no longer blocked by M5C lifecycle defect).
M8–M12: PENDING OR PARTIALLY VERIFIED AS ALREADY DOCUMENTED.

v2.0.1 remains **not released**.

## Architectural decision

v2.0 ships the Program Console (PTY-based) on macOS as the integrated console mechanism for console-style Run/Debug.

v2.0.1 extends the same Program Console architecture to Windows by adding a Windows ConPTY-backed transport so console-style Run/Debug can use the integrated console instead of relying on external terminal windows.

v4.4.1 may subsequently consume this Windows Program Console infrastructure to support the Arduino Serial Monitor’s eventual “receive in IDE” behavior on Windows, after the ConPTY backend is proven.

## Purpose

Enable the Program Console on Windows with ConPTY:
- Maintain the existing Program Console lifecycle contract (session create, activate, input routing, resizing, close, generation safety).
- Preserve Run/Debug integration behavior, including deterministic teardown.

## Scope

Included:
- Windows ConPTY transport implementation for the Program Console (Run/Debug console sessions).
- Integration of the ConPTY transport into the existing Program Console session coordinator so it can drive:
  - output display,
  - keyboard input forwarding,
  - resizing,
  - deterministic session teardown.

Explicit non-goals:
- No changes to Arduino plugin behavior in this release.
- No changes to debugger integration semantics beyond what is required to route stdio through Program Console transport.
- No redesign of the public Program Console lifecycle API.
- No native serial transport abstraction work for Arduino (future v4.4.1 uses this only if/when adopted).

## Ordering (incremental)

1. ConPTY transport works end-to-end for a simple console child (start from the local EchoCon ConPTY reference implementation; do not blindly copy ownership/cleanup behavior).
2. Resize and input forwarding are correct (no GUI thread blocking).
3. Program Console teardown is deterministic and safe under shutdown and session stop.
4. Run/Debug flows on Windows using Program Console mode are accepted.

## Acceptance criteria (high-level)

On Windows:
- Program Console sessions can be created and destroyed repeatedly without stale events.
- Output is delivered incrementally to the Program Console pane.
- Keyboard input reaches the child process.
- Resize triggers correct console resize.
- Close/shutdown does not hang and does not leak resources.

## Dependencies

- Windows platform SDK with ConPTY API availability in the actual build environment.
- Verified ConPTY declarations exist in the installed Code::Blocks wx33_64 MinGW headers (`wincon.h` / `winbase.h`) once Windows version macros are configured consistently (see M1).

## Windows ConPTY reference implementation

REFERENCE LOCATION

D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon

This directory contains Microsoft's EchoCon ConPTY sample,
locally adapted and successfully built to launch Arduino CLI
0.31.0 monitor instead of the original ping command.

The verified executable is located at:

D:\Users\thoma\Documents\git\terminal\samples\
ConPTY\EchoCon\x64\Release\EchoCon.exe

EXPERIMENTAL EVIDENCE

The adapted EchoCon executable was launched on Windows.

It hosted:

arduino-cli monitor -p COM3 --config baudrate=9600

COM3 was the discovered port during the experiment,
not a required or persistent port address.

Observed:
- Arduino CLI accepted the ConPTY environment.
- No "not running in a terminal" error occurred.
- The physical Arduino Mega connected successfully.
- The Mega emitted alternating Hello World LED ON/OFF
  messages.
- Serial output appeared continuously.
- Ctrl+C returned control to the CMD prompt.

CONCLUSION

ConPTY compatibility with Arduino CLI 0.31.0 is
runtime-verified on Windows.

The local EchoCon source provides a concrete, working
reference for:

- ConPTY creation;
- child process attachment;
- terminal input/output plumbing;
- hosting a terminal-oriented Arduino CLI process.

Use this implementation as a starting reference for the
Windows ConPTY transport investigation and implementation.

Do not blindly copy the sample into Code::Blocks.

Inspect its actual ownership and cleanup behavior before
adapting it.

VERIFICATION LIMITATIONS

The experiment does not independently establish:
- complete child process reaping;
- complete handle cleanup;
- port reopening after termination;
- arbitrary input forwarding;
- repeated session lifecycle;
- safe Code::Blocks shutdown;
- production integration.

These remain v2.0.1 acceptance requirements.

## Implementation resources / source references

- Windows ConPTY reference source:
  - `D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon`
- Verified executable:
  - `D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon\x64\Release\EchoCon.exe`

---

## Repository evidence (production implementation on macOS)

This section documents the concrete entry points and ownership model that already exist on macOS and must be preserved while adding a Windows ConPTY transport.

### Program Console transport + session coordinator
**Files:**
- `src/sdk/programconsole.cpp`
  - Defines a macOS-only internal `class PtySession` (transport) under `#if defined(__WXMAC__)`.
  - Provides the `namespace ProgramConsole` implementation of the public SDK API declared in `src/include/programconsole.h`.
  - Key entry points that will require Windows analogues:
    - `ProgramConsole::PreferProgramConsole()` (currently `__WXMAC__` only; returns `false` elsewhere).
    - `ProgramConsole::BeginRunSession()`
    - `ProgramConsole::ActivateRunSession()`
    - `ProgramConsole::AbortRunSession()`
    - `ProgramConsole::EndRunSession()`
    - `ProgramConsole::BeginDebugSession(wxString& outSlavePath)`
    - `ProgramConsole::LaunchOnPty(const wxString& command, const wxString& workingDir)`
    - `ProgramConsole::CreateRunProcessTracker(...)`
    - `ProgramConsole::SendPanelInput(...)`, `ProgramConsole::ResizeSession(...)`

**Transport behavior to mirror for Windows ConPTY:**
- The macOS `PtySession` owns:
  - the master side FD,
  - one held slave FD (PTY lifetime),
  - a reader thread that reads continuously without blocking the GUI thread,
  - `SendInput()` implemented as writes to the transport master.
- `PtySession::Close()` is deterministic:
  - it stops the reader loop,
  - closes held FDs,
  - joins the reader thread.

### Program Console UI (pane + input forwarding)
**Files:**
- `src/src/programconsolepanel.cpp`
  - `ProgramConsolePanel` appends output bytes into `cbStyledTextCtrl` via `AppendBytes(...)`.
  - Input forwarding is currently **macOS gated**:
    - `ProgramConsolePanel::SendKeyToPty(...)` is wrapped in `#if defined(__WXMAC__)`.
    - Key interception in `OnKeyDown` / `OnChar` is also `__WXMAC__` gated.
  - Panel-to-transport hook binding is currently **macOS gated**:
    - `ProgramConsole::BindPanelHooks(...)` is called only inside `#if defined(__WXMAC__)` in the panel constructor.

**Implication for v2.0.1:**
- Windows ConPTY transport work must be complemented by Windows-capable input forwarding + panel hook binding so that output and input reach the same session coordinator and transport ownership model.

### Program Console internal hooks
**File:**
- `src/include/programconsole_internal.h`
  - All internal hook types/functions (`BindPanelHooks`, `SendPanelInput`, `ResizeSession`, `GetVIntrByte`, `GetVEofByte`) are currently **compiled only for `__WXMAC__`**.

**Implication for v2.0.1:**
- Windows ConPTY must not depend on macOS-only internal APIs.
- A Windows-compatible hook strategy is required (exact shape TBD by focused investigation).

### Console output mode configuration gating
**File:**
- `src/src/environmentsettingsdlg.cpp`

Evidence from code:
- The “Program Console / Terminal.app” preference UI is currently disabled on Windows:
  - the `/console_output_mode` combobox and focus controls are disabled when `platform::windows` is true.

Writes:
- `/console_output_mode` and focus settings are only written if the UI controls are enabled.

Architectural decision (settled after routing investigations):
- Windows will reuse the existing macOS Program Console preference mechanism:
  - config remains core-owned in `ConfigManager("app")`
  - routing decisions (Run/Debug selection) belong to the ProgramConsole coordinator and its callers, not the ConPTY backend
  - ConPTY/terminal backends must not read these preferences directly
- Plugin compatibility constraint:
  - keep preferences core-owned (no plugin-owned preference state)
  - reuse existing public ProgramConsole interfaces where sufficient
  - do not introduce new public APIs for preference access during this Run preference milestone
- UI rollout is staged:
  - Stage 1: enable Windows output-mode selection only (enable `/console_output_mode`, keep focus controls disabled)
  - Stage 2: enable Windows Run focus preference only after focus behavior is implemented and verified
  - Stage 3: enable Windows Debug focus preference only after production Windows DebuggerGDB Program Console routing is functional
- Windows compatibility default:
  - on Windows, when `/console_output_mode` is unset, the effective default MUST be `terminal_app` (i.e., external console path), preserving historical behavior
  - an explicitly saved preference overrides the default

### CompilerGCC routing into Program Console mode (how sessions get launched)
**File:**
- `src/plugins/compilergcc/compilergcc.cpp`

Evidence:
- Run routing uses:
  - `const bool useProgramConsole = ProgramConsole::PreferProgramConsole();`
  - and uses `cmd->useProgramConsole` to choose the Program Console path.

Example decision point for Run single-file path:
- `CompilerGCC::RunSingleFile(...)` selects between external terminal vs integrated Program Console depending on `useProgramConsole`.

**Implication for v2.0.1:**
- Windows must make `ProgramConsole::PreferProgramConsole()` meaningful on Windows (not always false) so that the existing routing code reaches `ProgramConsole::BeginRunSession()` and `ProgramConsole::LaunchOnPty()` paths.

---

## Windows ConPTY backend engineering contract (mapping)

This section defines what must be equivalent to the macOS PTY transport from a Code::Blocks perspective, without redefining the public lifecycle contract.

### What must stay the same (verified contract)
1. Session lifecycle entry points remain the same:
   - `BeginRunSession()` / `ActivateRunSession()` / `AbortRunSession()` / `EndRunSession()`.
2. Transport output is generation-stamped and generation-filtered:
   - `ProgramConsolePanel::AppendBytes(...)` drops output not matching `m_activeGeneration`.
3. Transport shutdown is deterministic:
   - `PtySession::Close()` pattern on macOS must translate to deterministic handle closure on Windows.

### What must be implemented (Windows ConPTY transport)
1. ConPTY session creation + plumbing:
   - Create pseudoconsole.
   - Attach a child process so its stdio goes to the ConPTY.
   - Provide read access for incremental output to the transport.
   - Provide write access for input to the transport.
2. `SendInput(bytes)` equivalent:
   - macOS writes to PTY master; Windows must write to ConPTY input stream/pipe.
3. `Resize(rows, cols)` equivalent:
   - Trigger ConPTY resize when `ProgramConsolePanel::ApplyResize()` calls `ResizeSession(...)`.
4. Deterministic Close:
   - Stop reader loop,
   - close/cleanup ConPTY handles and streams,
   - ensure no queued stale output is appended to destroyed UI.
5. Run exit detection:
   - macOS uses `waitpid()` polling via `PtyRunProcessTracker` (derived from `PipedProcess`).
   - Windows must provide a tracker compatible with Code::Blocks event handling expectations (exact mechanism must be derived from existing `PipedProcess` semantics and Windows process primitives).

### Unresolved prerequisites (must be answered before coding)
Because ConPTY is different from POSIX PTYs and because the current repo implementation is macOS-only, v2.0.1 needs focused pre-implementation answers:
1. **Child attach and stdio wiring:**
   - Use EchoCon source to document how it creates ConPTY, creates the child process, and confirms incremental output.
   - Identify what ownership “EchoCon” uses for handles and how it terminates the child (soft vs hard).
2. **Input control mapping:**
   - On macOS, `ProgramConsolePanel` uses `GetVIntrByte()` / `GetVEofByte()` derived from `termios`.
   - On Windows, those functions do not exist today.
   - Determine what exact byte sequences or control mechanisms must be sent through ConPTY input so that Ctrl-C and Ctrl-D behavior matches the existing macOS semantics expectation.
3. **Debug session tty attachment semantics:**
   - macOS `BeginDebugSession(wxString& outSlavePath)` returns a slave pathname for `tty <path>`.
   - ConPTY does not provide an equivalent slave pathname in the same way.
   - Determine how the Windows GDB integration expects tty/stdio routing for Program Console mode.
   - If no tty pathname exists, decide whether debug attach should:
     - be adapted to a different “tty attach” mechanism, or
     - be deferred as an acceptance requirement for a later step (while Run is achieved first).

---

## Milestones (superseded; evidence retained below)

### M1 — ConPTY transport end-to-end for a simple console child

**Objective**
- Prove ConPTY session create/attach + incremental output read + input write + deterministic teardown using the same transport boundaries that Program Console requires.

**Exact repository entry points (for integration work)**
- Add/implement Windows transport inside `src/sdk/programconsole.cpp` alongside the existing `__WXMAC__ class PtySession`.
- Ensure Windows code paths for:
  - `ProgramConsole::BeginRunSession()`
  - `ProgramConsole::LaunchOnPty(...)`
  - `ProgramConsole::CreateRunProcessTracker(...)`
  - `ProgramConsole::SendPanelInput(...)`
  - `ProgramConsole::ResizeSession(...)`
  are reachable from `CompilerGCC` routing by making `ProgramConsole::PreferProgramConsole()` return true on Windows when configured.

**Ownership and lifecycle transitions**
- Transport ownership:
  - Windows ConPTY transport must own all ConPTY handles and reader/writer worker threads.
- Session ownership:
  - `ProgramConsole` coordinator remains the generation/staleness owner (same as macOS).
- UI ownership:
  - `ProgramConsolePanel` owns widget lifetime; transport must never invoke callbacks after teardown (generation safety must be enforced).

**Platform-specific mechanisms**
- ConPTY handle creation/management using Windows ConPTY APIs (exact function selection must be confirmed from EchoCon source).
- Child attachment:
  - must attach a child process to ConPTY stdio (as proven by EchoCon, which hosted `arduino-cli monitor` successfully).

**Files expected to change**
- `src/sdk/programconsole.cpp`
- `src/include/programconsole.h` (only if needed to remove/adjust “stubs only” documentation; avoid API changes)
- `src/src/programconsolepanel.cpp` (only if required so output and/or input wiring reaches transport on Windows)
- `src/include/programconsole_internal.h` (Windows-compatible hook compilation or an alternative hook bridging approach)
- `src/src/environmentsettingsdlg.cpp` and/or config defaults code so Program Console mode can be selected on Windows (currently disabled in UI).

**Forbidden changes**
- No changes to Arduino integration (`src/plugins/arduino/`) in this release.
- No changes to debugger semantics beyond what is needed to route inferior stdio through Program Console transport.
- No redesign of the public ProgramConsole lifecycle API.

**Observable build acceptance**
- Windows build compiles with:
  - no unresolved ConPTY symbols if ConPTY APIs are dynamically loaded,
  - or correct linker dependencies if they are linked statically.

**Observable runtime acceptance (developer test protocol, not assumed)**
- Run a minimal console child in Program Console mode on Windows:
  - output appears incrementally in the Program Console pane,
  - input reaches the child (at least printable text / newline),
  - session stop/close returns control to IDE without hanging.

**Failure and shutdown acceptance**
- Repeated start/stop does not leak handles (detect via debugger/handle count inspection).
- Close during active output does not append stale output to a destroyed pane (generation safety).

**Unresolved questions / prerequisites**
- Confirm from EchoCon source the correct ConPTY creation + child attach ownership model.
- Determine the minimal input byte mapping needed for “printable text + Enter” to succeed before implementing Ctrl-C/Ctrl-D parity.

---

### M2 — Resize and input forwarding correctness under GUI responsiveness constraints

**Objective**
- Validate that `ResizeSession(rows, cols)` and `SendPanelInput(...)` work without blocking the GUI thread.

**Exact repository entry points**
- `ProgramConsolePanel::ApplyResize()` calls `ProgramConsole::ResizeSession(rows, cols)` (currently only compiled for `__WXMAC__` in the panel code; Windows must be enabled).
- `ProgramConsolePanel::OnKeyDown` / `OnChar` / `SendKeyToPty`:
  - currently macOS gated; Windows must get an equivalent input forwarding path.
- Transport reader thread behavior:
  - macOS reader is threaded and non-blocking; Windows must similarly avoid GUI blocking.

**Platform-specific mechanisms**
- ConPTY output reading must be done in a background mechanism suitable for Windows handle I/O (exact method to be derived from EchoCon evidence + Windows APIs).

**Files expected to change**
- `src/src/programconsolepanel.cpp`
- `src/sdk/programconsole.cpp`
- `src/include/programconsole_internal.h`

**Forbidden changes**
- No changes to Arduino plugins.
- No changes to ProgramConsole panel layout or unrelated UI docking behavior.

**Observable build acceptance**
- Windows builds compile with no new macOS regressions (macOS paths must remain under their existing `__WXMAC__` guards).

**Observable runtime acceptance**
- Resizing the IDE window changes the Program Console pane size and the child receives the updated console size (visual/text wrapping behavior is acceptable proof).
- Typing reaches the child without stalling the UI.

**Failure/shutdown acceptance**
- If resizing occurs during teardown, the application does not crash or hang.

**Unresolved questions / prerequisites**
- Determine whether ConPTY resize requirements are best-effort or hard-required for correct output on the console child.
- Decide the threading model for input/output plumbing and document it before coding.

---

### M3 — Deterministic teardown and event stale-guarding (no stale pane writes)

**Objective**
- Ensure deterministic session teardown matches the macOS “explicit Close is authoritative” contract.

**Exact repository entry points**
- `ProgramConsole::EndRunSession()` calls the transport Close path.
- Generation safety:
  - `ProgramConsolePanel::AppendBytes(...)` ignores output for non-active generations.
  - `ProgramConsole::ActivateRunSession()` sets the active generation via the existing hook mechanism.

**Platform-specific mechanisms**
- ConPTY handle closure + stream shutdown must happen in a defined order so the reader exits promptly and the child process does not hang teardown.

**Files expected to change**
- `src/sdk/programconsole.cpp` (transport Close and reader termination)
- Any Windows hook bridging needed to keep generation active updates correct.

**Forbidden changes**
- Do not relax generation safety checks.
- Do not introduce new global state outside ProgramConsole coordinator/transport.

**Observable build acceptance**
- No warnings-as-errors regression (if enabled).

**Observable runtime acceptance**
- Start a Program Console Run session, then stop/close repeatedly:
  - output stops promptly,
  - no stale output appears after close,
  - IDE remains responsive.

**Failure/shutdown acceptance**
- Application shutdown with an active Program Console session must not deadlock.
 - M3C: PASS (runtime-verified) — disposable failure-injection used `<M3C_PROOF_DIR>/conpty_parent_m3c.cpp` with a deliberately missing `<M3C_PROOF_DIR>/missing_child.exe`. Expected launch failure occurred and the parent reported `CreateProcessW failed: 2` (ERROR_FILE_NOT_FOUND), then exited promptly with exit code `1` in ~`0.047s`. Timeout was not triggered and no leftover test parent/child processes were observed. Limitation: this failure occurs before the child process starts, so it does not validate reader shutdown during active execution.
 - M3D: PASS (manual runtime-verified) — using disposable sources `<M3D_PROOF_DIR>/conpty_parent_m3d.cpp` + `<M3D_PROOF_DIR>/conpty_child_m3d.cpp`:
   - READY was recognized by the parent.
   - Child was confirmed active before termination.
   - `TerminateProcess(..., 2)` succeeded and `WaitForSingleObject` confirmed termination.
   - Cleanup was entered (`CLEANUP_BEGIN`) and `readerThread.join()` completed (`READER_JOIN_BEGIN`/`READER_JOIN_DONE`).
   - The same active-session termination sequence passed in both interactive CMD and interactive PowerShell runs (only READY timing differed slightly).
 - Earlier agent-supervised M3D run: **FAIL / unresolved cause** — the supervised test exceeded the external timeout; source-level investigation suggested a missing transition where READY was not successfully demonstrated reaching the parent-side termination/cleanup sequence under that execution-environment capture context. Manual interactive execution subsequently demonstrated the tested sequence works; the discrepancy remains unresolved at the execution-environment level.

**Unresolved questions / prerequisites**
- Validate handle closure order using EchoCon as reference, but do not assume it is compatible with Code::Blocks shutdown sequence until verified.

---

### M4 — Run/Debug flows accepted on Windows (debug attach semantics treated as prerequisite-dependent)

**Objective**
- Achieve end-user acceptance for console-style Run and Debug on Windows in Program Console mode.

**Exact repository entry points**
- `ProgramConsole::PreferProgramConsole()` (must be enabled on Windows when selecting Program Console output mode).
- `ProgramConsole::BeginRunSession()` / `LaunchOnPty(...)` (Run path).
- `ProgramConsole::BeginDebugSession(wxString& outSlavePath)` and subsequent debugger integration.
- `DebuggerGDB` uses Program Console preference gate (currently `platform::macosx && ProgramConsole::PreferProgramConsole()`):
  - this must be reviewed for Windows enabling.

**Platform-specific mechanisms**
- Run:
  - child attach via ConPTY.
- Debug:
  - determine how to give GDB the correct “tty/stdio routing” on Windows without relying on a PTY slave pathname concept.

**Files expected to change**
- `src/sdk/programconsole.cpp` (debug session semantics for Windows)
- `src/plugins/debuggergdb/debuggergdb.cpp` (review gating and ensure any Program Console debug integration is reached on Windows)
- `src/src/environmentsettingsdlg.cpp` (enable console output mode selection on Windows, if the UI gating remains macOS-only)
- `src/plugins/compilergcc/compilergcc.cpp` (ensure routing uses Program Console when configured; avoid regressions in external-console Windows paths)

**Forbidden changes**
- No changes to Arduino plugin behavior.
- No redesign of debugger packet flows; only adjust where the inferior stdio is attached for Program Console mode.

**Observable build acceptance**
- Windows build succeeds with:
  - Program Console mode reachable (no dead code solely under __WXMAC__).

**Observable runtime acceptance**
- Run:
  - console child runs and output appears incrementally in Program Console pane.
- Debug:
  - GDB attaches and the inferior interacts correctly with the Program Console transport.

**Failure/shutdown acceptance**
- Debug stop/finish tears down Program Console session without stale output or hang.

**Unresolved questions / prerequisites (must be answered before coding debug attach)**
- How Windows GDB expects tty/stdio routing for inferior when a “slave pathname” does not exist.
- Whether debug can be accepted as “Run-only” for v2.0.1, or whether Debug must be fully accepted in this milestone.

---

## Milestones (v2.0.1 bounded implementation + verification sequence)

Note: The milestones above are superseded. The sequence below is the authoritative bounded plan. M1 is compile/link verified; M2 is runtime-verified via the standalone proof; M3+ remain pending until later runtime evidence is produced.

### M1 — WINDOWS CONPTY API AND TOOLCHAIN VERIFICATION (compile/link verification)

1. Objective
   - Establish that the current Windows build toolchain provides ConPTY declarations and *direct linkable* ConPTY API references sufficient to implement a ConPTY transport (compile/link verification only).
2. Exact scope
   - Inspect toolchain + headers for ConPTY API declarations.
   - Identify minimum Windows version requirements.
   - Identify required link/runtime dependencies (static vs dynamic linking).
3. Relevant existing repository entry points
   - `src/sdk/programconsole.cpp`:
     - `ProgramConsole::PreferProgramConsole()` (currently `__WXMAC__`-only).
     - Windows stubs for Program Console (all non-macOS returns false / null).
   - EchoCon reference provides the required API set to confirm (not to copy).
4. Expected files or areas (compile/link probe only)
   - Standalone probe source (outside repository):
     - `D:\Users\thoma\AppData\Local\Temp\cb_conpty_m1_probe\main.cpp`
   - No Code::Blocks repository source/build changes.
5. Forbidden modifications
   - Do not launch a ConPTY child.
   - Do not modify `ProgramConsole`, `CompilerGCC`, or debugger integration code.
6. Dependencies
   - None.
7. Build verification (observable)
   - Compile + link succeeded using the configured wx33_64 MinGW-w64 GCC 14.2.0 toolchain.
   - ConPTY API references resolved at link time (no undefined-symbol linker failures for ConPTY API symbols).
8. Runtime acceptance
   - None required (probe is compile/link only; it does not create pseudoconsole instances and does not launch a child).
9. Failure/shutdown acceptance
   - None required.
10. Explicit completion condition
   - M1 is marked complete only when:
     - required ConPTY declarations are present under a consistent Windows version macro configuration, and
     - direct compile + link succeeds for the probe referencing:
       - `HPCON`
       - `CreatePseudoConsole`
       - `ResizePseudoConsole`
       - `ClosePseudoConsole`
       - `PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`.

M1 status: COMPLETE

Toolchain evidence (wx33_64 build toolchain)
- Compiler directory:
  - `D:\Program Files\CodeBlocks\MinGW\bin`
- Compiler:
  - `g++.exe`
- GCC version:
  - 14.2.0
- Target:
  - `x86_64-w64-mingw32`

Verified header declarations
- `wincon.h`:
  - `HPCON`
  - `CreatePseudoConsole`
  - `ResizePseudoConsole`
  - `ClosePseudoConsole`
  - Guarded by `NTDDI_VERSION >= 0x0A000006` (Win10 RS5 threshold)
- `winbase.h`:
  - `PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`
  - Guarded by `NTDDI_VERSION >= NTDDI_WIN10_RS5`

Initial failure and confirmed root cause (preprocessor mismatch)
- Attempt 1 (no probe-local version macros):
  - ConPTY declarations were hidden by version guards, compilation failed for missing ConPTY identifiers.
- Attempt 2 (probe-local `NTDDI_VERSION=0x0A000006` only):
  - ConPTY declarations became visible, but compilation failed in `winuser.h` because `POINTER_INPUT_TYPE` is guarded by `WINVER >= 0x0602`
  - with only `NTDDI_VERSION` set, `WINVER` remained effectively `0x0601` (derived from default `_WIN32_WINNT`), producing the observed type/decl mismatch.

Successful correction used by the probe (probe-local only; no global toolchain changes)
- Before including Windows headers:
  - `#define _WIN32_WINNT 0x0A00`
  - `#define NTDDI_VERSION 0x0A000006`
- This forces `WINVER` to derive consistently from `_WIN32_WINNT` and satisfies both:
  - ConPTY NTDDI guards, and
  - the `POINTER_INPUT_TYPE` WINVER guard.

Exact compile/link commands (exit codes)
- Probe source:
  - `D:\Users\thoma\AppData\Local\Temp\cb_conpty_m1_probe\main.cpp`
- Compile command:
  - `"D:\Program Files\CodeBlocks\MinGW\bin\g++.exe" -std=c++17 -O2 -Wall -Wextra -c "D:\Users\thoma\AppData\Local\Temp\cb_conpty_m1_probe\main.cpp" -o "D:\Users\thoma\AppData\Local\Temp\cb_conpty_m1_probe\main.o"`
- Compile exit code:
  - `0`
- Link command:
  - `"D:\Program Files\CodeBlocks\MinGW\bin\g++.exe" "D:\Users\thoma\AppData\Local\Temp\cb_conpty_m1_probe\main.o" -o "D:\Users\thoma\AppData\Local\Temp\cb_conpty_m1_probe\conpty_probe.exe"`
- Link exit code:
  - `0`

Direct-linking completeness
- The probe referenced:
  - `&CreatePseudoConsole`
  - `&ResizePseudoConsole`
  - `&ClosePseudoConsole`
- Link succeeded, indicating required ConPTY function symbols resolved for this toolchain/header configuration.

---

### M2 — STANDALONE CONPTY TRANSPORT PROOF (implementation + verification in a bounded proof area)

1. Objective
   - Create a minimal ConPTY session that can launch a finite console child, perform incremental output capture, and accept input through ConPTY.
2. Exact scope
   - Use the local EchoCon ConPTY reference as the compatibility baseline.
   - Use a finite console child (not Arduino Serial Monitor).
3. Relevant existing repository entry points
   - None are required to be modified for M2, but the transport contract must map to the existing `ProgramConsole` transport needs:
     - byte-oriented input/output,
     - resize support,
     - deterministic Close.
4. Expected files or areas (planned changes)
   - Standalone proof area (outside the ProgramConsole coordinator), implemented in whatever proof harness the implementation team chooses.
5. Forbidden modifications
   - Do not integrate with `ProgramConsolePanel`.
   - Do not modify `CompilerGCC` routing.
   - Do not modify `DebuggerGDB`.
   - Do not implement Arduino functionality.
6. Dependencies
   - M1 completed (toolchain/API compatibility established).

M2 status (runtime acceptance)
  - COMPLETE: standalone ConPTY proof passed runtime acceptance when executed manually by the user on Windows.
  - Working test evidence (user-reported):
    - `INPUT WRITE: ok=1 written=14 expected=14 error=0`
    - `Child exit code: 7 (expected 7)`
    - `M2 PASS`
  - Verified behavioral lessons recorded for later production integration:
    - Windows ConPTY input-line semantics: successful test uses `M2_INPUT_TEST\r` (CR) rather than `M2_INPUT_TEST\n` (LF).
    - Terminal-control output is not guaranteed to be contiguous plain text; the working harness strips terminal-control sequences for test recognition (without claiming full terminal emulation).
    - Test-harness logic: input delivery is triggered by prompt detection (one-shot guard) rather than strict MESSAGE recognition.
    - Pipe-write ownership: the input write handle must remain valid until after the one-shot write succeeds.
7. Build verification (observable)
   - The standalone proof builds on Windows using the chosen dependency/link strategy.
8. Runtime acceptance (observable)
   - Finite child executes successfully.
   - Output is received incrementally.
   - Input is delivered to the child.
   - Child exit is observed.
9. Failure/shutdown acceptance
   - Close releases all proof handles with no orphan child.
10. Explicit completion condition
   - Proof program completes a full:
     - create → launch → I/O → close
     - with clean teardown and incremental I/O evidence.

Unresolved questions to resolve before coding
- ConPTY reader threading model required to avoid GUI-thread blocking (EchoCon informs, but proof must confirm).
- Required byte encoding behavior for ConPTY output (UTF-8 vs legacy) to match `ProgramConsolePanel` expectations.

---

### M3 — REPEATED SESSION LIFECYCLE (implementation + verification)

1. Objective
   - Prove that the transport teardown is deterministic under repeated create/launch/close cycles.
2. Exact scope
   - Run repeated sessions using the proven standalone ConPTY transport.
3. Relevant existing repository entry points
   - Generation safety and stale output rejection are part of `ProgramConsolePanel::AppendBytes(...)`, but M3 is transport-only in a proof harness.
4. Expected files or areas
   - Extend the standalone proof harness to run repeated lifecycle cycles.
5. Forbidden modifications
   - No GUI integration.
   - No Run/Debug routing modifications.
   - No new framework layers.
6. Dependencies
   - M2 completed.
7. Build verification
   - Standalone proof rebuilds after harness changes.
8. Runtime acceptance
   - Repeated runs succeed.
   - Reader shutdown is clean.
   - No stale output appears after session replacement.
   - M3B evidence (runtime-verified): five sequential normal ConPTY sessions completed successfully when running the preserved standalone proof from an interactive Windows CMD console via a `for /L` loop. For each run the proof reported:
     - `INPUT WRITE: ok=1 written=14 expected=14 error=0`
     - `Child exit code: 7 (expected 7)`
     - `M2 PASS`
   - After run 5, `tasklist /FI "IMAGENAME eq conpty_child.exe"` reported no matching `conpty_child.exe` running.
   - Limitation: M3B covers repeated fresh-process sessions only (it does not by itself prove single long-lived parent teardown determinism nor any failure-path cleanup).
  - M3E evidence (runtime-verified, long-lived parent): five complete ConPTY sessions executed sequentially inside one long-lived parent process succeeded with stable resource behavior. User-recorded results:
    - initial parent handle count: `59`
    - session 1: PASS, child exit `7`, reader joined `yes`, handles after cleanup `65`, elapsed `2206 ms`
    - session 2: PASS, child exit `7`, reader joined `yes`, handles after cleanup `65`, elapsed `2180 ms`
    - session 3: PASS, child exit `7`, reader joined `yes`, handles after cleanup `65`, elapsed `2175 ms`
    - session 4: PASS, child exit `7`, reader joined `yes`, handles after cleanup `65`, elapsed `2199 ms`
    - session 5: PASS, child exit `7`, reader joined `yes`, handles after cleanup `65`, elapsed `2184 ms`
    - final parent handle count: `65`
   - Observed: no per-session handle accumulation after the first session; limitation: the initial handle-count increase is unexplained and not proven harmless.
9. Failure/shutdown acceptance
   - Launch failure cleans up created ConPTY resources.
   - Application-like shutdown doesn’t hang.
10. Explicit completion condition
   - No evidence of orphan processes, handle accumulation, or blocked teardown over N repeats (N defined by the implementation team).
 - Remaining pending work for M3 beyond the bounded standalone scope: production ProgramConsole integration and broader shutdown/race coverage are not proven by the bounded disposable experiments alone.

---

### M4 — MINIMAL REUSABLE TERMINAL SESSION BOUNDARY (M4A investigation + M4B implementation + verification)

1. Objective
   - Factor the proven transport into the smallest reusable “terminal session” boundary with clear ownership separation:
     - transport owns ConPTY resources,
     - caller owns session lifecycle semantics.
2. Exact scope
   - Separate:
     - ConPTY transport ownership from
     - ProgramConsole session coordination.
3. Relevant existing repository entry points (integration targets)
   - `src/sdk/programconsole.cpp`:
     - `ProgramConsole::BeginRunSession() / EndRunSession()` as the future session coordinator entry points.
     - `ProgramConsole::ResizeSession(...)` and `SendPanelInput(...)` as future transport entry points.
   - `src/sdk/programconsole.cpp` transport reader thread model on macOS: preserve non-GUI-blocking approach.
4. Expected files or areas
   - M4A: record agreed architectural decisions (no code changes):
     - Child process ownership: the reusable Windows ConPTY session creates/owns the child process, its handles, observes exit, and releases process-related handles.
     - Close policy: `Close()` is synchronous and idempotent; if the child is still running, request forced termination and confirm with bounded wait semantics where applicable; then perform the proven teardown ordering (cancel/close reader input handle, join reader thread, close ConPTY, then close remaining pipe/process handles); do not introduce speculative cancellation frameworks; no “detached” reader threads that might access destroyed state.
     - Output delivery contract: raw ConPTY bytes only; transport does not automatically strip terminal-control sequences; caller provides an output callback (may run on reader thread); guarantee no callbacks after `Close()` successfully completes; caller owns UI dispatch/interpretation/generation filtering.
     - Input contract: byte-oriented `SendInput()` using `WriteFile`; check `WriteFile` success and verify `bytesWritten == length`; transport performs no CR/LF translation (CR semantics are caller/harness responsibility); define safe behavior if `SendInput` overlaps with `Close`.
     - Working directory: session API accepts optional working directory from caller and forwards it to `CreateProcessW`.
     - Resize: expose `Resize(rows, cols)` via `ResizePseudoConsole` with runtime acceptance pending (not proven by M2/M3).
     - Minimal intended interface recorded (conceptual only): `ConPtySessionWin` with create+launch, `SendInput`, thin `Resize`, `WaitForExit`, and synchronous `Close`; do not decide SDK export/ABI during M4A.
     - SDK accessibility decision (architectural requirement, not implemented in M4A):
       - Terminal sessions are reusable SDK resources (not private ProgramConsole coordinator details).
       - Independently compiled plugins must obtain their own session instances via an exported SDK factory (opaque backend; no direct construction of ConPTY/machine-specific backend classes by plugins).
       - Multiple independent sessions must be supported (no global singleton; no shared transport state).
       - Windows ConPTY backend is implemented first behind the same SDK contract; macOS POSIX PTY backend is deferred to a later milestone without refactoring existing macOS ProgramConsole behavior during M4B.
   - M4B: implement the SDK-facing factory + minimal terminal-session interface using a private Windows ConPTY backend; do not integrate into `ProgramConsolePanel` during the boundary implementation task.
5. Forbidden modifications
   - Do not implement Arduino monitoring.
   - Do not add a generic process scheduler/registry.
   - Do not redesign existing macOS Run/Debug public APIs.
6. Dependencies
   - M3 completed.
7. Build verification
   - None required for M4A (investigation only); build verification reserved for M4B.
8. Runtime acceptance
   - Reserved for M4B manual independent consumer validation.
     (M4A is investigation only and records architecture/ownership/interface decisions.)
9. Failure/shutdown acceptance
   - Reserved for M4B: M4A records teardown ownership/ordering decisions only (based on M2/M3 evidence).
10. Explicit completion condition
   - M4A architectural decisions recorded (M4A COMPLETE); M4B remains pending (implementation reserved) using the agreed cross-platform SDK factory/interface architecture.

---

### M4C — SDK consumer runtime verification (manual PASS)

M4C was manually executed by the user from an interactive Windows CMD console.

## Preserved M4C probe source (reference; not production code)
- `src/tools/TerminalSessionLinkProbe/terminal_session_runtime_probe.cpp`
- SHA-256: `DAE49CF97306817B2777AEFBDB09DB767893B2B2C898A85D20F12FCD812067B8`
- The preserved source remains unchanged after this documentation update.

## Exact runtime configuration
- Uses the exported `TerminalSessionFactory` (public SDK interface).
- Uses the real Windows ConPTY backend behind the SDK interface.
- Launches the unchanged finite M2 child behavior (`src/tools/ConPtyProof/conpty_child.cpp`), one session at a time.
- Runs five sessions sequentially in one long-lived consumer process.
- Each session:
  - creates a fresh SDK terminal session
  - launches the finite child
  - receives raw output bytes via the SDK output callback
  - recognizes MESSAGE 1/2/3 and PROMPT>
  - sends `M2_INPUT_TEST\r`
  - recognizes `ECHO: M2_INPUT_TEST`
  - observes child exit code `7`
  - calls `Close()`
  - destroys the session via the SDK factory

## Exact five-session results (user-observed)
Initial handle count: `133`

Session 1:
- result: PASS
- child exit: 7
- all recognition flags: true
- inFlight after Close: 0
- callbacksAfterClose: 0
- handles after destruction: 138
- elapsed: 2080 ms

Session 2:
- result: PASS
- child exit: 7
- all recognition flags: true
- inFlight after Close: 0
- callbacksAfterClose: 0
- handles after destruction: 138
- elapsed: 2064 ms

Session 3:
- result: PASS
- child exit: 7
- all recognition flags: true
- inFlight after Close: 0
- callbacksAfterClose: 0
- handles after destruction: 138
- elapsed: 2074 ms

Session 4:
- result: PASS
- child exit: 7
- all recognition flags: true
- inFlight after Close: 0
- callbacksAfterClose: 0
- handles after destruction: 138
- elapsed: 2078 ms

Session 5:
- result: PASS
- child exit: 7
- all recognition flags: true
- inFlight after Close: 0
- callbacksAfterClose: 0
- handles after destruction: 138
- elapsed: 2060 ms

Final handle count: `136`

Final output:
`M4C PASS: 5/5 sessions (runtime pending user acceptance)`

Note: the executable’s final message still contains “runtime pending user acceptance”, but the user manually ran the test and observed the successful results above.

## Resolved test-harness timing issue (documented limitation)
The earlier intermittent M4C failure was traced to premature completion of the output-recognition loop when child exit was observed.
Child termination and the final echo arriving via the asynchronous output callback are separate events.
The corrected probe continues recognition until:
- child exit has been observed AND
- all output acceptance flags (including ECHO) are true.

## Close() verification limitation (documented)
The SDK interface’s `Close()` returns `void`.
The probe prints `closeOk=1`, but this is not independent verification of a returned success value.
The verified observations were:
- `Close()` returned
- `inFlight` was 0 afterward
- `callbacksAfterClose` was 0
- subsequent sessions succeeded
- handle counts did not show systematic per-session growth across the five runs

## M4 acceptance scope
M4 is complete **within bounded SDK-consumer acceptance scope**:
- exported SDK factory linkage is usable by an independent executable consumer
- real Windows ConPTY backend availability behind the SDK interface
- incremental raw output callbacks and byte-oriented input via the SDK interface
- child exit observation and tested session teardown behavior
- five sequential sessions in one process with no observed systematic handle accumulation

Do not claim full production integration correctness.

---
### M5B — WINDOWS PROGRAM CONSOLE PANEL OWNERSHIP ARCHITECTURE (architecture decision; implementation completed)

DECISION (cross-platform ownership model):
- `ProgramConsolePanel` is application-owned on both macOS and Windows.
- `ProgramConsole::RegisterPanel(wxWindow*)` is implemented by the application on both platforms.
- The Program Console coordinator remains SDK-owned.
- The terminal transport remains SDK-owned.
- Panel-to-coordinator communication uses the existing ProgramConsole hook mechanism.

Windows linkage constraint:
- Ensure the Windows exported/imported symbol ownership of `RegisterPanel` matches the application-owned implementation (avoid competing SDK stub definitions).
- DECISION: remove `DLLIMPORT` only from the `RegisterPanel` declaration (do not change `DLLIMPORT` for other ProgramConsole APIs).
- The obsolete Windows SDK no-op `RegisterPanel` implementation in `src/sdk/programconsole.cpp` must be excluded from Windows compilation for M5B (no callback bridge).
- Do not compile `src/src/programconsolepanel.cpp` into the Windows SDK DLL target; keep it application-owned in `codeblocks.exe`.

1. Objective
   - Connect the proven Windows terminal-session transport into `ProgramConsolePanel`.
2. Exact scope
   - Enable incremental output display.
   - Implement keyboard input forwarding.
   - Implement resize.
   - Preserve generation safety.
3. Relevant existing repository entry points
   - `src/src/programconsolepanel.cpp`:
     - `ProgramConsolePanel::AppendBytes(...)` (already generation-filtered).
     - `ProgramConsolePanel::SendKeyToPty(...)` currently `__WXMAC__` gated (must be extended for Windows).
     - hook binding `ProgramConsole::BindPanelHooks(...)` currently `__WXMAC__` gated.
   - `src/sdk/programconsole.cpp`:
     - `ProgramConsole::SendPanelInput(...)`, `ResizeSession(...)`.
     - `BeginRunSession/ActivateRunSession/EndRunSession` session coordination.
   - `src/include/programconsole_internal.h`:
     - currently macOS-only hook signatures; must be made usable on Windows without changing macOS behavior.
4. Expected files or areas
   - `src/sdk/programconsole.cpp`
   - `src/src/programconsolepanel.cpp`
   - `src/include/programconsole_internal.h`
5. Forbidden modifications
   - Do not change CompilerGCC routing.
   - Do not change DebuggerGDB behavior in this milestone.
   - Do not enable Windows Program Console preference globally.
6. Dependencies
   - M4B completed.
7. Build verification
   - Windows build compiles; macOS `__WXMAC__` behavior unchanged.
8. Runtime acceptance
   - Reserved for M5C (do not claim runtime verification in this milestone).
9. Failure/shutdown acceptance
   - Close/hide/reopen does not break the terminal session wiring.
   - Shutdown is safe.
10. Explicit completion condition
   - Build verification completed AND manual GUI smoke test passed for Program Console panel availability and basic docking/interaction (including normal IDE shutdown without active terminal session).
   - Terminal I/O correctness, generation-based stale-output behavior, and formal Run acceptance remain **M7** scope; M5C lifecycle defect resolved per M5C2 (user-reported).

---

### M5C — WINDOWS PROGRAM CONSOLE INTEGRATION THROUGH PRODUCTION RUN PATH (runtime acceptance)

1. Objective
   - Verify that a real Windows Program Console session works end-to-end through the production GUI Run path:
     - ProgramConsole coordinator (SDK-owned)
     - application-owned ProgramConsolePanel
     - panel hooks
     - SDK TerminalSession
     - Windows ConPTY backend

2. Explicit test entry point rule
   - M5C MUST use the real production **CompilerGCC Run** dispatch (enabled by M6 preference routing).
   - M5C MUST NOT require any hidden Windows-only test entry point, GUI startup hook, temporary GUI launcher, or any alternative ProgramConsole session creation path.

3. Required runtime behavior
   - Session creation and activation — **USER-REPORTED RUNTIME PASS** (partial M5C evidence).
   - Incremental output delivery to the actual Program Console pane — **USER-REPORTED RUNTIME PASS**.
   - Keyboard input forwarding to the child (including Enter submission) — **USER-REPORTED RUNTIME PASS**.
   - Terminal resizing (no freeze/crash) — **NOT YET TESTED** under formal M7 acceptance.
   - Normal child exit and session cleanup — **HISTORICAL DEFECT — RESOLVED** (see §5; user confirms subsequent behavior works).
   - Repeated sessions / consecutive Runs — **HISTORICAL DEFECT — RESOLVED** (user confirms; formal M7 still pending).
   - Generation-based stale-output rejection — pending M7.
   - Launch failure handling — partial evidence; formal M7 pending.
   - Safe application shutdown with an active session — pending formal M7.

4. M5C lifecycle defect status

**M5C LIFECYCLE DEFECT: RESOLVED.**

The user confirms the previously failing Windows Program Console production Run lifecycle now works: normal child completion clears active-Run bookkeeping, `ProgramConsole::EndRunSession()` runs on the completion path, and consecutive Runs no longer fail with `Program Console: failed to allocate PTY (previous output kept)` without an explicit Stop.

**Source-inspected mechanism (M5C2, not a claim that every M7 scenario was individually re-tested):**

- `ProgramConsole::CreateRunProcessTracker()` returns `WinRunProcessTracker` (`programconsole.cpp`): `wxTimer` (~100 ms) polls `TerminalSession::WaitForExit(0, exitCode)`; on exit, stops timer and calls `PipedProcess::OnTerminate()` → `cbEVT_PIPEDPROCESS_TERMINATED`.
- `CompilerGCC::OnGCCTerminated` → `OnJobEnd`; for Run jobs, `ProgramConsole::EndRunSession()` releases `g_winSession` (`compilergcc.cpp`).
- Program Console Runs skip `BeginTrackedRun()` (`runViaProgramConsole` path only).
- Explicit Stop: `KillProcess` detects Program Console runs (dummy PID / active session), **does not** call `wxProcess::Kill(1, …)`, calls `ProgramConsole::EndRunSession()` then `delete tracker` (`compilergcc.cpp`).

5. **HISTORICAL DEFECT — RESOLVED** (preserve engineering context)

Prior observed failures (user runtime, pre-M5C2 fix):

- After normal child termination, Code::Blocks retained stale Program Console Run state.
- A subsequent Run failed with `Program Console: failed to allocate PTY (previous output kept)`.
- The IDE could warn that an application was still running until the user pressed red Stop.
- First production Run otherwise succeeded (output/input in `ProgramConsolePanel`).

**HISTORICAL FAILED IMPLEMENTATION (reverted; do not recreate):**

- A `WinTerminalRunProcessTracker` attempt polled `WaitForExit` from `HasInput()` without a dedicated timer; excluded Program Console from `BeginTrackedRun()`; compiled but did not fix the defect; reverted with `git restore`.

M5C1 investigation conclusions (normal completion vs explicit Stop ordering, dummy PID safety, ownership boundaries) remain valid design context for the implemented M5C2 approach.

### M5C1 — WINDOWS RUN COMPLETION TRACKER LIFECYCLE SAFETY (architectural investigation; COMPLETE)

This milestone is COMPLETE. It establishes the agreed separation between:
- normal Run completion ordering, and
- explicit Stop ordering,
while preserving ownership boundaries (TerminalSession remains ProgramConsole-owned; tracker observes child exit only).

1. WXWIDGETS PROCESS TERMINATION (verified in-code: wxWidgets 3.3.4)
   - `wxProcess::Kill()` delegates to `wxKill()`.
   - On Windows, `wxKill()` attempts process termination and may wait up to ~500 ms.
   - **Critical distinction:** `wxProcess::Kill()` does **not** synchronously destroy the `wxProcess`/tracker C++ object.
     - Tracker destruction depends on separate termination notification/lifecycle handling (via `OnTerminate`/termination notification path), not on the return of `wxProcess::Kill()`.
   - Therefore, returning from `wxProcess::Kill()` is **not** a safe barrier that guarantees tracker destruction.

2. CURRENT WINDOWS STOP ORDERING (source: CompilerGCC)
   - `CompilerGCC::KillProcess()` explicit Stop ordering for a run process that has a `PipedProcess` pointer:
     1. `CloseOutput()`
     2. `((PipedProcess*)p.pProcess)->ForfeitStreams()`
     3. `wxProcess::Kill(p.PID, ...)`
     4. `ProgramConsole::EndRunSession()`
   - `CloseOutput()` does not stop subclass-owned timers.
   - `ForfeitStreams()` sets `PipedProcess::m_Stopped=true`.
   - `ForfeitStreams()` does not stop subclass-owned timers.
   - `ProgramConsole::EndRunSession()` synchronously destroys the Windows `TerminalSession`.
   - The Stop sequence does **not** guarantee that a timer-driven tracker has been destroyed before `EndRunSession()` begins destroying the `TerminalSession`.

3. DUMMY PID SAFETY (settled decision)
   - Windows `ProgramConsole::LaunchOnPty()` currently returns placeholder PID `1`.
   - **Historical note (pre-M5C2):** `CreateRunProcessTracker()` once returned `nullptr` on Windows, so Stop did not reach Program Console-specific handling. **Current source:** returns `WinRunProcessTracker`; Stop uses the dedicated Program Console branch (no `wxProcess::Kill(dummy PID)`).
   - Once a non-null `PipedProcess` tracker exists, the existing Stop loop can become reachable and may attempt:
     - `wxProcess::Kill(1, wxSIGKILL, wxKILL_CHILDREN)`
   - wxWidgets does not automatically treat PID 1 as a placeholder/special “safe no-op”.
   - **SETTLED DECISION:** Windows ProgramConsole Stop MUST NOT call `wxProcess::Kill()` using the dummy PID.
     - The process-tracking and cancellation mechanisms must remain separate from child/session ownership.

4. NORMAL COMPLETION ARCHITECTURE (agreed design)
   - Windows ProgramConsole Run completion will use a **timer-driven PipedProcess-compatible tracker** (mirroring the macOS conceptual model), observing ConPTY child exit through:
     - a dedicated `wxTimer`
     - polling `TerminalSession::WaitForExit(0, exitCode)`
   - The tracker will:
     - detect normal exit,
     - stop its polling timer,
     - post completion through the existing `PipedProcess::OnTerminate()` mechanism,
     - self-delete using the existing `PipedProcess` termination semantics.
   - CompilerGCC will then:
     - receive `cbEVT_PIPEDPROCESS_TERMINATED`,
     - perform normal Run bookkeeping,
     - invoke `ProgramConsole::EndRunSession()`,
     - and release the TerminalSession.
   - Required ordering:
     - Child exits
       -> tracker detects exit
       -> tracker stops polling
       -> completion posted + self-delete
       -> CompilerGCC handles completion
       -> EndRunSession destroys TerminalSession
   - IMPORTANT: `PipedProcess::OnTerminate()` calls `HasInput()` during cleanup.
     - The Windows tracker must prevent `HasInput()` from dereferencing `TerminalSession` after completion is marked (and must avoid duplicate completion).

5. EXPLICIT STOP ARCHITECTURE (agreed design; separate from normal completion)
   - When CompilerGCC explicitly stops a Windows ProgramConsole Run:
     1. Identify the Run as ProgramConsole-owned.
     2. Explicitly deactivate the tracker.
     3. Stop its timer and prevent further callbacks from accessing `TerminalSession`.
     4. Dispose of the tracker safely using the existing `PipedProcess` ownership contract (no “wait for wxWidgets later” reliance).
     5. Do NOT call `wxProcess::Kill()` using the dummy PID.
     6. Call `ProgramConsole::EndRunSession()` to terminate/destroy the ConPTY-owned child/session.
     7. Clear CompilerGCC Run bookkeeping.
   - The tracker cancellation path must not post a duplicate normal-completion event.

6. CANCELLATION CONTRACT (agreed seam)
   - Existing cancellation seam: `PipedProcess::ForfeitStreams()` sets `PipedProcess::m_Stopped=true`.
   - For the Windows timer-driven tracker:
     - checking `m_Stopped` is necessary but not sufficient by itself,
     - the subclass-owned timer must be explicitly stopped,
     - the tracker must not survive indefinitely after Stop,
     - no callback may dereference `TerminalSession` after `EndRunSession()` begins destroying it.

7. TRACKED-RUN INTERACTION (agreed constraint)
   - Windows CompilerGCC currently uses `BeginTrackedRun()` / `RefreshTrackedRun()` / `DiscoverTrackedTarget()` / `ClearTrackedRun()`.
   - This mechanism relies on process identity discovery suitable for conventional Windows runners, and is not suitable for the current dummy-PID ProgramConsole path.
   - **SETTLED DECISION:** Windows ProgramConsole runs will rely on the dedicated completion tracker rather than the conventional tracked-run discovery mechanism.
   - The implementation must ensure `m_TrackedRun.active` cannot block ProgramConsole normal completion.

8. OWNERSHIP BOUNDARIES (preserved)
   - TerminalSession owns the ConPTY child and handles.
   - ProgramConsole coordinator owns the TerminalSession.
   - CompilerGCC owns Run command bookkeeping.
   - The tracker observes child exit but does not own or terminate the child.
   - ProgramConsolePanel remains application-owned.

### M5C2 — WINDOWS RUN COMPLETION AND EXPLICIT STOP INTEGRATION (IMPLEMENTED — lifecycle defect resolved)

1. Objective
   - Implement the agreed Windows ProgramConsole completion and explicit Stop integration so that:
     - normal child exit reliably triggers completion,
     - explicit Stop safely cancels timer-driven tracking before TerminalSession destruction,
     - consecutive Runs work without “failed to allocate PTY” and without leaving the IDE stuck in an “active run” state.

2. Implementation scope (bounded; derived from M5C1 decisions)
   - Timer-driven Windows Run completion tracker:
     - dedicated `wxTimer`
     - poll `TerminalSession::WaitForExit(0, exitCode)`
     - stop polling on exit detection
     - deliver completion through the existing `PipedProcess::OnTerminate()` mechanism
     - ensure `HasInput()` does not dereference `TerminalSession` after cancellation/completion
     - self-delete according to existing `PipedProcess` semantics
   - Explicit Stop integration:
     - programmatically deactivate/dispose the tracker safely before `ProgramConsole::EndRunSession()`
     - stop timer and prevent callbacks from touching `TerminalSession`
     - avoid `wxProcess::Kill(dummyPid=1)` entirely for ProgramConsole runs
     - clear CompilerGCC Run bookkeeping
   - Preserve:
     - existing external-console behavior,
     - existing macOS behavior,
     - TerminalSession ownership boundaries,
     - existing lifecycle APIs (no new public SDK API).

3. Forbidden scope (implementation rules)
   - Do not implement M5C2 outside the bounded ProgramConsole completion and Stop integration.
   - No new public SDK API unless a concrete need is demonstrated.
   - No new lifecycle framework.
   - No detached worker threads.
   - No arbitrary sleeps/timing workarounds.
   - No changes to ConPTY ownership.
   - No changes to macOS behavior.

4. Build verification
   - Build and link Windows targets using the existing `wx33_64` configuration (consistent with M5B/M6 evidence; no separate M5C2 build log recorded in plan).

5. Implementation outcome (source-inspected)
   - `WinRunProcessTracker` implemented per M5C1 timer-driven design (not the reverted `HasInput()` polling attempt).
   - `HasInput()` returns `false` so `PipedProcess::OnTerminate()` does not touch ConPTY streams during cleanup.
   - Generation guard: tracker ignores stale `TerminalSession` after `EndRunSession()` clears `g_winCurrentGeneration`.
   - Explicit Stop path integrated in `CompilerGCC::KillProcess` without `wxProcess::Kill(dummy PID)`.

6. User-reported runtime (lifecycle defect)
   - **USER-REPORTED RUNTIME PASS:** Windows Program Console production Run lifecycle defect resolved (normal completion, consecutive Runs, no stale active-Run warning requiring Stop — per user confirmation).
   - This is **not** formal M7 acceptance and does not certify every row in §6 runtime matrix individually.

7. Runtime acceptance matrix (manual; M5C2 / partial — superseded for full sign-off by M7)
   - A. Normal completion
     - Run a console program and let it finish.
     - Expected:
       - CompilerGCC recognizes completion.
       - ProgramConsole session is released.
       - IDE no longer considers the Run active.
   - B. Consecutive Runs
     - Run the same program three times sequentially.
     - Expected:
       - Every Run succeeds.
       - No PTY allocation failure.
       - No stale session blocks the next Run.
   - C. Explicit Stop
     - Run a program that remains active, then press red Stop.
     - Expected:
       - Child/session terminates.
       - Tracker is deactivated and disposed of safely.
       - No duplicate completion notification.
       - A subsequent Run succeeds.
   - D. IDE shutdown
     - After normal completion or explicit Stop, close Code::Blocks.
     - Expected:
       - No incorrect active-Run warning.
       - No hang or crash.
   - E. External-console regression
     - Select External console.
     - Expected:
       - Historical Windows execution and Stop behavior remain unchanged.
   - F. macOS preservation
     - Existing macOS Run tracker behavior must remain unchanged.
     - Expected:
       - No regressions in macOS Run completion and Stop behavior.

8. FAILED IMPLEMENTATION HISTORY (must NOT be recreated)
   - M5C2 must not recreate the earlier reverted attempt that:
     - polled exit from `HasInput()` (no dedicated timer),
     - delivered completion via `PipedProcess::OnTerminate()`,
     - excluded ProgramConsole runs from `BeginTrackedRun()` discovery,
     - compiled but did not change the observed runtime failure,
     - was reverted using `git restore`.

### M6 — WINDOWS CONVENTIONAL RUN INTEGRATION (implementation + verification)

1. Objective
   - Route Windows conventional Run into Program Console mode only when explicitly selected, while preserving external console and GUI-target semantics.
2. Exact scope
   - Inspect existing Windows `CompilerGCC` Run lifecycle.
   - Add the narrowest routing branch that drives Program Console mode.
   - Windows compatibility default: when `/console_output_mode` is unset, effective output mode MUST default to `terminal_app` (external console path), preserving historical Windows behavior.
   - Preserve the existing Windows external console execution path:
     - do not redesign, replace, or refactor the external-console launcher/command construction
     - routing selects between existing external console dispatch and embedded Program Console dispatch
   - Stage 1 UI rollout:
     - enable Windows output-mode selection only (`/console_output_mode`)
     - keep Run/Debug focus controls disabled in this milestone
     - present the external option as “External console” on Windows (while the stored internal value remains `terminal_app` for compatibility)
3. Relevant existing repository entry points
   - `src/plugins/compilergcc/compilergcc.cpp`
     - `const bool useProgramConsole = ProgramConsole::PreferProgramConsole();`
     - `runViaProgramConsole = cmd->isRun && cmd->useProgramConsole`.
   - `src/sdk/programconsole.cpp`
     - `ProgramConsole::PreferProgramConsole()` currently returns false on non-`__WXMAC__`.
   - `src/src/environmentsettingsdlg.cpp`
     - preference UI is currently disabled on Windows; this milestone enables output-mode selection only (Stage 1) while keeping focus controls disabled.
4. Expected files or areas
   - `src/sdk/programconsole.cpp` (prefer logic / gating)
   - `src/src/environmentsettingsdlg.cpp` (enable selection only as required)
   - `src/plugins/compilergcc/compilergcc.cpp` (routing branch)
5. Forbidden modifications
   - Do not modify DebuggerGDB.
   - Do not alter Arduino plugin behavior.
   - Do not replace conventional Run unconditionally.
   - Do not implement Windows Run focus-policy behavior in this milestone.
   - Do not implement Windows Debug preference selection/routing (defer to M8+ and later).
6. Dependencies
   - M5B implementation completed (build + link verified).
7. Build verification
   - No regressions in Windows external-console mode.
8. Runtime acceptance
   - External console fallback remains functional.
   - GUI-target Run remains unchanged.
   - Preference routing matrix (routing selection only; no terminal I/O correctness claims in this milestone):
     - A. Unset `/console_output_mode`: use historical external console.
     - B. Explicit `terminal_app`: use historical external console.
     - C. Explicit `program_console`: use embedded Program Console dispatch.
     - D. Switching back: returns to historical external console.
     - E. macOS behavior: unchanged defaults and semantics.
   - Manual evidence (user): unset → external console OK; `program_console` → program pane OK; switching back restores external console; quitting Code::Blocks causes no issues; running a `fltk` GUI target works.
9. Failure/shutdown acceptance
   - Stop/exit works; cleanup matches existing Windows expectations.
10. Explicit completion condition
   - Preference-driven routing works as specified (external console is the effective default on Windows; embedded Program Console is used only when `/console_output_mode=program_console`).

---

### M7 — WINDOWS RUN ACCEPTANCE (runtime regression + verification)

1. Objective
   - Runtime acceptance of Windows integrated Program Console Run.
2. Exact scope
   - Test stdout/stderr delivery, stdin delivery, exit code, Stop, repeated Run, launch failure, and closure/shutdown.
3. Relevant repository entry points
   - Same as M6 + ProgramConsole transport integration.
4. Expected files or areas
   - No code changes required beyond those from M6.
5. Forbidden modifications
   - None (validation only).
6. Dependencies
   - M6 completed (preference-controlled routing selection via real Run command).
   - M5C production Run **lifecycle defect resolved** (M5C2; user-reported). M7 is **no longer blocked** by the unresolved M5C lifecycle issue.
   - M5C/M5C2 did **not** substitute for full M7 formal acceptance.
7. Build verification
   - Use the existing build artifact produced for M6.
8. Runtime acceptance (formal M7 scope — **PENDING**; next bounded activity)
   - stdout/stderr correctness (ConPTY combined stream semantics)
   - stdin forwarding
   - exit code correctness
   - Stop handling (explicit Stop beyond lifecycle fix)
   - repeated Run sessions (beyond user-confirmed consecutive Runs after lifecycle fix)
   - terminal resize
   - launch failure behavior accuracy
   - project closure + app shutdown correctness
   - conventional external-console fallback regression check
   - Repeating already-convincing user lifecycle evidence alone is **not** required if M7 exercises the above holistically.
9. Failure/shutdown acceptance
   - No stale `CurrentlyCompilingTarget` / no stuck reader shutdown.
10. Explicit completion condition
   - All required Windows Run acceptance cases pass.

---

### M8 — WINDOWS DEBUG FEASIBILITY INVESTIGATION (investigation only)

1. Objective
   - Determine how Windows DebuggerGDB provides inferior stdio in Program Console mode and whether ConPTY can satisfy it without macOS tty-path assumptions.
2. Exact scope
   - Investigate actual Windows DebuggerGDB lifecycle.
   - Determine ConPTY attachment possibilities for inferior stdio.
3. Relevant repository entry points
   - `src/plugins/debuggergdb/debuggergdb.cpp`
   - `src/sdk/programconsole.cpp` debug-related functions:
     - `ProgramConsole::BeginDebugSession(wxString& outSlavePath)`
     - `ProgramConsole::ActivateDebugSession()` / `EndDebugSession()`
4. Expected files or areas
   - None changed in this milestone.
5. Forbidden modifications
   - Do not implement debugger changes in this milestone.
6. Dependencies
   - M7 completed.
7. Build verification
   - None required.
8. Runtime acceptance
   - None required.
9. Failure/shutdown acceptance
   - None required.
10. Explicit completion condition
   - Evidence-backed strategy exists for Windows inferior terminal attachment, or debug acceptance is explicitly deferred.

Unresolved blockers to identify
- Windows GDB inferior stdio routing mechanism vs macOS `tty <slave-path>` approach.
- Whether debug attach can be deferred while Run is accepted.

---

### Windows GDB/ConPTY Strategy B - Manual Runtime Proof

Purpose: confirm basic feasibility that **native Windows GDB can attach to an inferior already hosted inside a Code::Blocks ConPTY** (Strategy B), while the ConPTY parent continues to handle inferior terminal I/O.

Standalone proof sources (repository-relative; SHA-256 recorded):
- `src/tools/ConPtyProof/gdb_attach/gdb_attach_parent.cpp` (SHA-256: `94A603D6D4CECC960E52D3D6E6546B9B7A7B288B7F54C54A64ADA98B60877ADE`)
- `src/tools/ConPtyProof/gdb_attach/gdb_attach_inferior.cpp` (SHA-256: `E9EBB969493464B2D4EEF90B495A1252179C71C3DB7AE63B3832780BA6CBA87E`)

Manual runtime evidence (user-run; non-Code::Blocks debugger integration):
- Experiment runs two standalone processes:
  - ConPTY parent: `gdb_attach_parent.exe`
  - Cooperative inferior: `gdb_attach_inferior.exe` (prints `READY`, supports PING/BREAK/EXIT)
- Reported inferior PID:
  - `GDB_ATTACH_INFERIOR_PID=22972`
- GDB attachment (second interactive terminal):
  - launched with: `gdb -q gdb_attach_inferior.exe`
  - command: `attach 22972`
  - breakpoint installed: `break TestBreakpoint`
- Breakpoint + control:
  - `BREAK` triggers: GDB stops at `TestBreakpoint()` (source shown as `gdb_attach_inferior.cpp`)
  - `continue` resumes inferior execution
  - after resume, ConPTY parent observed `BREAK_DONE`
- ConPTY I/O after attach:
  - `PING` → `PONG`
  - `EXIT` → inferior prints `EXITING`
  - parent observed: `INFERIOR_EXIT_CODE=0`

Fixture anomalies (unresolved):
- duplicated command echoes and `UNKNOWN` responses were observed after some inputs.
- the experiment still met all gating observations above (attach → breakpoint hit → continue → normal termination), but the exact cause of duplicate/UNKNOWN behavior was not investigated.

Feasibility conclusion (for future Windows Program Console Debug design):
- **WINDOWS GDB / CONPTY Strategy B:** `PASS` (runtime-verified in standalone proof).
- This does **not** establish full Code::Blocks `DebuggerGDB` integration or startup-breakpoint/suspended-launch semantics.

Explicitly unresolved (M8 remains “investigation only”):
A. Startup breakpoints: GDB attached to an already-running inferior; “stop at program entry” was not verified.
B. Suspended launch: `CREATE_SUSPENDED` compatibility with ConPTY-hosted infers + attach was not tested.
C. SDK interface: current `TerminalSession` API does not expose the inferior PID, so production integration will likely need a narrow PID/launch handshake capability.
D. Debugger lifecycle: this experiment did not validate full `DebuggerGDB` MI sequencing, detach behavior, repeated debugging sessions, or shutdown/leak freedom.
E. Strategy A (GDB-controlled launch into existing ConPTY) remains unresolved.

### M9 — WINDOWS DEBUG IMPLEMENTATION (conditional)

1. Objective
   - Implement only the chosen minimal Windows inferior-stdio integration strategy.
2. Exact scope
   - Preserve debugger command/control semantics.
   - Preserve debugger interrupt behavior.
   - Preserve external-console Debug fallback semantics.
3. Relevant repository entry points
   - `src/plugins/debuggergdb/debuggergdb.cpp`
   - `src/sdk/programconsole.cpp` debug-session semantics.
4. Expected files or areas
   - Windows-only changes to debug attach logic where needed.
5. Forbidden modifications
   - Redesign GDB command processing.
   - Change macOS Debug behavior.
   - Introduce Arduino debugging.
6. Dependencies
   - M8 completed with a viable strategy.
7. Build verification
   - Windows build compiles.
8. Runtime acceptance
   - Debug inferior uses Program Console terminal transport.
   - debugger control remains functional.
9. Failure/shutdown acceptance
   - Stop/finish cleanup works.
10. Explicit completion condition
   - Debug inferior stdio works without breaking debugger control.

---

### M10 — WINDOWS DEBUG ACCEPTANCE (runtime)

1. Objective
   - Runtime regression acceptance of Windows Program Console Debug.
2. Exact scope
   - debugger launch, inferior stdout/stderr, inferior stdin, break/continue, debugger interrupt, inferior exit, debugger stop, repeated sessions, clean project closure, shutdown, and conventional Windows Debug fallback.
3. Dependencies
   - M9 completed.
4. Explicit completion condition
   - Debug acceptance passes; no regressions in fallback modes.

---

### M11 — INDEPENDENT PLUGIN CONSUMER ACCEPTANCE (terminal-session boundary)

1. Objective
   - Verify that the terminal-session boundary supports independent compiled-plugin consumers without sharing/overwriting ProgramConsole coordinator state.
2. Exact scope
   - Validate session boundary without CompilerGCC, DebuggerGDB, or ProgramConsolePanel.
     - Validate that the independent consumer obtains terminal-session instances through the exported SDK factory/ownership API (opaque backend); the consumer must not construct or bypass any private platform-specific backend classes.
   - Optionally use Arduino CLI monitor as a compatibility test without changing Arduino plugin behavior.
3. Relevant repository entry points
   - Terminal-session boundary created in M4B.
4. Dependencies
   - M10 completed.
5. Explicit completion condition
   - Independent consumer can create/use/close sessions and does not interfere with active ProgramConsole Run/Debug sessions.

---

### M12 — PREFERENCES, DOCUMENTATION, PACKAGING, AND FINAL REGRESSION

1. Objective
   - Finalize preference activation sequencing and documentation; perform final regression.
2. Exact scope
   - Finalize integrated Windows vs external console behavior selection.
   - Document fallback behavior.
   - Package/deploy with required documentation.
   - Final Windows/macOS regression.
3. Dependencies
   - M11 completed.
4. Forbidden modifications
   - Do not make integrated Windows mode default until M7 + M10 (Run + Debug) acceptance passes.
5. Explicit completion condition
   - Preference behavior is correct; regressions avoided; macOS behavior preserved.

---

## Acceptance matrix (concise; statuses)

Legend:
- historical standalone proof: not used to mark milestones implemented
- implemented: code exists
- build-verified: compiled
- runtime-verified: tested successfully
- pending: not yet implemented/verified

| Area / Capability | Historical proof | Implemented | Build-verified | Runtime-verified | Status in this plan |
|---|---:|---:|---:|---:|---|
| Transport create/close | yes (EchoCon) | pending | build-verified | runtime-verified | runtime-verified |
| Finite child launch | yes (EchoCon hosting Arduino CLI) | pending | build-verified | runtime-verified | runtime-verified |
| Incremental output | yes (EchoCon) | pending | build-verified | runtime-verified | runtime-verified |
| Input | yes (EchoCon) | pending | build-verified | runtime-verified | runtime-verified |
| Resize | pending | pending | pending | pending | pending |
| Child exit observation | pending | pending | build-verified | runtime-verified | runtime-verified |
| Stop handling | pending | pending | pending | runtime-verified | runtime-verified (M3D: forced termination of an active ConPTY child + reader join completion; agent-supervised timeout discrepancy remains unresolved) |
| Repeated sessions | pending | pending | pending | runtime-verified | runtime-verified (M3B: five sequential fresh-process sessions; M3E: five complete sessions in one long-lived parent with stable handle count after session 1) |
| Launch failure cleanup | pending | pending | pending | runtime-verified | runtime-verified (failed child launch recovery for missing-executable case; other failure-paths pending) |
| Stale output rejection | pending | pending | pending | pending | pending |
| Independent consumer | pending | pending | pending | pending | pending |
| SDK consumer runtime probe (M4C) | pending | pending | pending | runtime-verified | runtime-verified (manual: 5/5 sequential sessions; timing issue resolved in test harness) |
| ProgramConsole pane integration | pending | implemented | build-verified | runtime-verified (manual GUI smoke test: panel creation + basic docking/interaction) | runtime-verified (manual GUI smoke test: panel creation + basic docking/interaction; terminal I/O pending) |
| Windows Run integration | pending | implemented | build-verified | user-reported runtime pass (lifecycle defect resolved M5C/M5C2); formal M7 pending | partial — production path + lifecycle fix; full M7 acceptance pending |
| Windows Run normal completion / consecutive Runs | pending | implemented (M5C2 tracker) | source-inspected | user-reported runtime pass (lifecycle defect resolved) | **HISTORICAL DEFECT — RESOLVED** (not full M7 sign-off) |
| Windows Debug integration | pending | pending | pending | pending | pending (after M8) |
| Windows GDB attach to ConPTY-hosted inferior (Strategy B standalone proof) | pending | pending | pending | runtime-verified | runtime-verified (manual attach/breakpoint/continue/normal termination; not full DebuggerGDB integration) |
| External console fallback regression | pending | pending | pending | pending | pending |
| GUI-target regression | pending | pending | pending | pending | pending |
| macOS regression | pending | must preserve | must preserve | must preserve | pending (re-verify after code) |
| Clean app shutdown | pending | implemented | build-verified | runtime-verified (normal IDE shutdown without active terminal session) | runtime-verified (normal IDE shutdown without active terminal session) |

---

## Reference implementation (EchoCon)

Reference paths (the full experiment narrative is already captured in the “Windows ConPTY reference implementation” section earlier in this document):
- `D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon`
- `D:\Users\thoma\Documents\git\terminal\samples\ConPTY\EchoCon\x64\Release\EchoCon.exe`

This plan must not mark M2 complete based solely on this historical proof (EchoCon). M2 is marked complete based on the standalone runtime acceptance of the preserved working proof harness.

---

## M2 permanent proof location (standalone runtime pass)

Original working proof (temporary evidence preserved for traceability):
- `D:\Users\thoma\AppData\Local\Temp\cb_conpty_m2_probe`

Permanent preserved proof source in the repository (byte-for-byte SHA-256 matched):
- `src/tools/ConPtyProof/`
  - `src/tools/ConPtyProof/conpty_parent.cpp`
  - `src/tools/ConPtyProof/conpty_child.cpp`

SHA-256 hashes (original temp sources vs preserved repo sources):
- `conpty_parent.cpp`: `DAE638EE37AE7A251198FD7636C89A85E73D75D82209FECE34C41BEE9A98747F`
- `conpty_child.cpp`: `F45B1643C217973A563DF1321060E423BC7B36654AA36E51AA8657C82919CC78`

Engineering guidance:
- Windows ConPTY is now experimentally established as working with the real Code::Blocks wx33_64 MinGW-w64 toolchain.
- Do not reopen basic ConPTY feasibility merely because a later integration test fails.
- Next milestone is M3: repeated-session lifecycle and deterministic cleanup.

---
## Preserved ConPTY proof sources (standalone experiments; not production-ready)

Purpose and scope:
- These sources are archived references for the bounded ConPTY proof harness experiments that established feasibility and lifecycle behavior.
- They are not production integration code and do not by themselves prove ProgramConsolePanel correctness.

Preserved proof sources (repository-relative):
- M2 baseline:
  - `src/tools/ConPtyProof/conpty_parent.cpp` (SHA-256: `DAE638EE37AE7A251198FD7636C89A85E73D75D82209FECE34C41BEE9A98747F`)
  - `src/tools/ConPtyProof/conpty_child.cpp` (SHA-256: `F45B1643C217973A563DF1321060E423BC7B36654AA36E51AA8657C82919CC78`)
  - Tested behavior: create → launch finite console child → incremental output → CR-delimited input → child exit observed.
  - Runtime acceptance status: COMPLETE (standalone proof).
- M3C failed-child-launch recovery:
  - `src/tools/ConPtyProof/m3c/conpty_parent_m3c.cpp` (SHA-256: `FE5CD1912C9041E1C49BA70DFA4C0855B28C532132D3A72856F1C6A3D48C1557`)
  - Tested behavior: induced CreateProcessW failure using missing executable path; cleanup completes; parent exits promptly.
  - Runtime acceptance status: PASS (bounded failure-path injection).
- M3D active-session termination + reader shutdown:
  - `src/tools/ConPtyProof/m3d/conpty_parent_m3d.cpp` (SHA-256: `AA177B4F8A8147AD4954DAE24D869D6CBDC75CD1D46CE2E6A52F2453C3539E67`)
  - `src/tools/ConPtyProof/m3d/conpty_child_m3d.cpp` (SHA-256: `A2E8A41F1FA9D67A4998A19C54653AC2E562B89D0E2DDC8A5A2CE218181346DA`)
  - Tested behavior: active ConPTY child forced termination while ConPTY reader is active; reader join completes.
  - Runtime acceptance status: PASS in interactive CMD + PowerShell; earlier agent-supervised timed-out run remains unresolved.
- M3E long-lived-process repeated sessions:
  - `src/tools/ConPtyProof/m3e/conpty_parent_m3e.cpp` (SHA-256: `AFF86A1176AB79260CBE7E8A977E8B4FCE8B3CDA7CE96A53AD31306106B1ABA8`)
  - Tested behavior: five complete sessions sequentially in one long-lived parent; handle counts show no accumulation after session 1.
  - Runtime acceptance status: PASS (bounded standalone scope).

Remaining limitations (applies to all archived proofs):
- These experiments do not establish full ProgramConsole integration correctness, all shutdown races, or leak-freedom in production lifecycle paths.
---

## Release boundaries (no circular dependencies)

Preserve:
- v2.0: macOS Program Console baseline.
- v2.0.1:
  - Windows ConPTY infrastructure,
  - Windows Program Console Run integration,
  - Windows Debug only after M8 feasibility investigation,
  - reusable independent terminal-session boundary for independent plugin consumers.
- v4.4:
  - Arduino wizard + Build + Run + Build-and-Run,
  - **no Serial Monitor release requirement**.
- v4.4.1:
  - Arduino Serial Monitor,
  - initial Windows behavior using existing console preference,
  - macOS follows existing Program Console preference,
  - later Windows integrated mode may use v2.0.1 infrastructure.

---

## Final consistency pass (checklist)

Before coding:
- Ensure the milestone scopes match M1–M12 exactly (no Run/Debug coupling before M7 + M8).
- Ensure the EchoCon evidence is only used as compatibility reference, not as production proof.
- Ensure independent consumer constraints are treated as first-class acceptance requirements (M4 + M11).
- Ensure preference activation sequencing:
  - integrated Windows mode is not the default before Run acceptance and Debug feasibility/acceptance.
- Ensure macOS codepaths remain unchanged (macOS regression re-verification required after Windows changes).


