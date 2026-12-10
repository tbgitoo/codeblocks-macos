# Code::Blocks Windows ConPTY: FLTK-to-Standalone Investigation Baseline

**Recorded:** December 10, 2026  
**Last updated:** December 10, 2026 (ConPTY pipe-handle ownership + `STARTUPINFOEX` standard-handle initialization)  
**Status:** Two localized Windows ConPTY corrections are present in the current tree. Manual post-correction acceptance runs report eight consecutive healthy child launches (24/24 valid console standard handles). **Provisional pass** for v4.5 Windows Program Console stabilization; publication remains a separate action.  
**Purpose:** Durable handoff for later source investigation and manual testing. This document separates direct observations from source-review findings, reference implementations, and hypotheses.

**Executive summary:** After FLTK GUI debug and project closure, ConPTY-backed standalone runs intermittently produced **asymmetric invalid standard handles** inside the child (`29.11.26.exe`), measured with `GetStdHandle` / `GetFileType` / `GetConsoleMode` and written to disk independently of Program Console I/O. Prior UI, parser, and Arduino cross-talk hypotheses did not establish a root cause.

**Correction 1 (source-confirmed):** `ConPtyTerminalSessionWin::LaunchCore()` now releases `hPipePtyIn` and `hPipePtyOut` after successful `CreateProcessW`, per [Microsoft pseudoconsole session guidance](https://learn.microsoft.com/en-us/windows/console/creating-a-pseudoconsole-session). The host retains `m_pipeWrite` and `m_pipeRead`. This addresses host pipe-reference ownership; it did **not** eliminate the intermittent child standard-handle corruption.

**Correction 2 (source-verified implementation):** `LaunchCore()` now sets `STARTF_USESTDHANDLES` with explicitly null `hStdInput` / `hStdOutput` / `hStdError` and `CreateProcessW` with `bInheritHandles = TRUE`, following [Windows Terminal `ConPtyTests.cpp` `AttachPseudoConsole`](https://github.com/microsoft/terminal/blob/main/src/winconpty/ft_pty/ConPtyTests.cpp). Pseudoconsole attachment (`PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`, `EXTENDED_STARTUPINFO_PRESENT`) remains unchanged. This avoids leaving child standard-handle initialization dependent on unspecified parent standard-handle state; it does **not** explicitly assign three ConPTY console handles—the pseudoconsole path still establishes them.

**Post-correction 2 runtime:** Eight consecutive child processes (PIDs listed in section 4) showed `FILE_TYPE_CHAR` and successful `GetConsoleMode` on stdin, stdout, and stderr under varied manual IDE testing. The original intermittent corruption **has not recurred** in those reported runs. The precise Windows-internal mechanism remains **inferred / unresolved**; recurrence cannot be categorically excluded.

## 1. Environment and build

- Windows Code::Blocks fork, wxWidgets 3.3.4, 64-bit MinGW-w64 toolchain.
- Repository variable in the user's build script: `REPO=D:\Users\thoma\Documents\git\codeblocks-macos`.
- Project: `src\CodeBlocks_wx33_64.cbp`, build target `All`.
- Development executable: `%REPO%\src\devel33_64\codeblocks.exe`.
- Deployment executable: `%REPO%\src\output33_64\codeblocks.exe`.
- Build script launches an installed Code::Blocks with `--build --target=All`, copies wxWidgets/MinGW runtime DLLs to `devel33_64`, invokes `src\update.bat 33_64`, then launches `output33_64`.
- `update.bat` copies executables, DLLs, plugin DLLs and resources from `devel33_64` to `output33_64` (many `xcopy /D` operations), then strips executable/DLL files in the output tree. An earlier apparent devel/output difference did not hold after controlled rebuilds; do **not** treat stripping as an established cause.
- GUI project: FLTK `fltk.cbp` (actual live configuration not independently inspected in this record). Repository FLTK template is an ordinary GUI executable target.
- Standalone test source: `29.11.26.cpp`, launched via Build and Run, requests four numeric values through `std::cin`, prints instructions and a computed result through `std::cout`.

## 2. Most discriminating manual sequences

Each sequence begins from a fresh IDE unless stated otherwise. These are user-reported manual observations, not automated acceptance tests.

| ID | Sequence before standalone Build and Run | Observation |
|---|---|---|
| A | No FLTK activity | Works: input and output. |
| B | Open FLTK, close project, no debugging | Works. |
| C | Debug FLTK via cold Step Into, step once, Stop; leave project open | Works. |
| D | Debug FLTK via cold Step Into, step once, Stop; close project; then first standalone Run | Frequent/reproducible malfunction: variable missing output; child may remain alive and accept input. |
| E | Build and Run FLTK normally, then close project | Works. |
| F | Build and Run FLTK, interrupt, then close project | Works. |
| G | Debug FLTK to natural inferior exit, then close project | Different first-run behavior: apparent zero numeric values / failed extraction; second run has sometimes worked. |
| H | Debug FLTK, Stop, run standalone successfully *before* closing FLTK, then close FLTK and run standalone again | Both standalone runs work. |
| I | Run standalone successfully *before* FLTK debugging, then debug FLTK, Stop, close project and run standalone again | Works. |
| J | After D, manually show/select Program Console tab before standalone Run | Output can become visible, but `std::cin` can immediately fail at EOF; repeated runs in that observed condition also failed input. |

**Key constraint:** Debugging alone and closing the project alone did not reproduce the severe failure. A successful earlier standalone session appears protective in H/I, but the specific protective state has not been identified. Outcomes have also shown intermittency across rebuilds and experimental code changes.

## 3. Original symptom versus misleading interpretations

- During an original failing D run, `29.11.26.exe` **remained present in Task Manager** and the IDE Stop control was enabled. Attempting to quit Code::Blocks warned that an application was still running.
- The Program Console sometimes displayed no `cout`, sometimes one or two lines, sometimes all initial lines; later output could remain invisible for minutes.
- Typed characters could echo; supplying the four expected inputs caused the child to finish and the IDE to return to idle. Thus missing visible output did **not** establish child death or inability to read stdin.
- Other trials produced apparent immediate zero inputs. A later application-side diagnostic demonstrated actual `std::cin` EOF/failure in one such mode. Treat this as a distinct failure signature unless linked by evidence.
- The amount of visible output is not a reliable measure of how far the child executed; terminal buffering and UI delivery are separate.

## 4. Decisive application-side stdin diagnostics

A temporary `DiagnoseStdin()` routine in `29.11.26.cpp` inspected `GetStdHandle(STD_INPUT_HANDLE)`, `GetFileType`, `GetConsoleMode`, `_fileno(stdin)`, and `std::cin` flags before and after extraction. The handle values are process-local and not themselves evidence of a defect.

| Property | Successful direct Run | Failing EOF Run |
|---|---|---|
| Standard input handle | `0x68` | `0x8` |
| Handle not null / not INVALID_HANDLE_VALUE | true | true |
| `GetFileType` | `2` (`FILE_TYPE_CHAR`) | `1` (`FILE_TYPE_DISK`) |
| `GetConsoleMode` | succeeds | fails |
| Console mode | `503` | not available |
| CRT stdin fd | `0` | `0` |
| `cin.good/fail/eof` before extraction | `1/0/0` | `1/0/0` |
| `cin.good/fail/eof` after extraction | `1/0/0` | `0/1/1` |
| Input behavior | User entered `1 2 2 2`; completed normally | Immediate EOF/failure; no user input needed |

In the failing run the diagnostic line was `cin.fail=1 cin.eof=1 l=1`, and the program printed result `822`. In the successful run `cin.fail=0 cin.eof=0 l=1`, also with result `822` for the chosen input. **The equal result does not imply equal input behavior.**

**Strong conclusion:** The failing child had a different *stdin handle type* before extraction and subsequently observed EOF. This is a stronger discriminator than the earlier ANSI-cleaner hypotheses. It does not yet prove why the handle is disk-type, whether it points to a particular file/device, or how the launch history caused the difference.

### Child-side diagnostics across all three standard streams

Later diagnostics in `29.11.26.cpp` wrote results to a file with `CreateFileA` / `WriteFile` (independent of Program Console display). Diagnostics used `GetStdHandle()`, `GetFileType()`, `GetConsoleMode()`, and `GetLastError()`. These are **direct child-side measurements**, not conclusions inferred from missing Program Console output.

Handle **numeric values** are process-local; do not infer ownership, validity, or origin from values such as `0x08` or `0x0C` alone. The important evidence is **type**, **console compatibility**, and **API errors**.

#### Original failure pattern (before explicit `STARTF_USESTDHANDLES`)

Failures were **asymmetric and intermittent**. Sometimes one stream was invalid, sometimes two, sometimes one stream was disk- or pipe-typed while another was a valid console handle, and sometimes all three were valid.

| Case | PID | STDIN | STDOUT | STDERR |
|---|---|---|---|---|
| Valid stdin, invalid out/err | 9456 | `FILE_TYPE_CHAR`, mode `503` | `type=0`, `ERROR_INVALID_HANDLE` (6) | `type=0`, `ERROR_INVALID_HANDLE` (6) |
| Invalid stdin, mixed out/err | 13356 | `type=0`, `ERROR_INVALID_HANDLE` (6) | `FILE_TYPE_CHAR`, mode `7` | disk-type (`FILE_TYPE_DISK`) |
| Valid stdin, pipe stdout | 27012 | `FILE_TYPE_CHAR`, mode `503` | `FILE_TYPE_PIPE` (3) | disk-type |
| Invalid stdout only | 4648 | `FILE_TYPE_CHAR`, mode `503` | `type=0`, `ERROR_INVALID_HANDLE` (6) | `FILE_TYPE_CHAR`, mode `7` |

Additional failing processes (e.g. PIDs 1680, 18008, 33844, 16180, 21836) often showed valid console stdin and stdout with disk-type stderr (sometimes handle `0x08`). PID=23884 showed invalid stdout/stderr without extended error fields; the child was alive and executing.

An earlier stdin-only signature: disk-type stdin (`GetFileType` = 1), failed `GetConsoleMode`, immediate `std::cin` EOF—see table in section 4 above.

#### After Correction 1 only (pipe-handle ownership)

Two launches (PIDs 29112, 26984) showed `FILE_TYPE_CHAR` and working `GetConsoleMode` on all three streams. Intermittent asymmetric failures could still occur; Correction 1 alone did not establish acceptance.

#### After Correction 2 (`STARTF_USESTDHANDLES` + empty `hStd*`)

Repeated manual Windows IDE tests (standalone Build and Run, FLTK GUI debugging, Stop, project closure/switching, and other Run/debug combinations) produced **eight consecutive** healthy children:

PIDs: **29260, 27920, 29616, 9556, 9528, 5888, 32224, 30364**.

For every process above, all three streams:

| Stream | `GetFileType` | `GetConsoleMode` | Mode |
|---|---|---|---|
| STDIN | 2 (`FILE_TYPE_CHAR`) | success | `503` |
| STDOUT | 2 (`FILE_TYPE_CHAR`) | success | `7` |
| STDERR | 2 (`FILE_TYPE_CHAR`) | success | `7` |

No Windows API errors were reported in these captures (**24 of 24** standard handles valid console handles). Practical interactive I/O also succeeded under varied conditions in the user's testing. This is **manually runtime-verified** evidence, not an automated regression suite; it does not mathematically prove the failure can never recur.

## 5. Source-review findings (not independently runtime-verified)

These are findings reported by Cursor from repository inspection. Recheck against the exact current commit before implementing changes.

### FLTK GUI debug

- Typical GUI target: `GetUseConsoleRunner()` false, so no `ProgramConsole::BeginDebugSession()` / suspended ConPTY inferior.
- Ordinary local GDB `UseDebugBreakProcess()` true; the `AllocConsole()` guard is false. Prior speculation that FLTK GUI debug allocated and freed a parent console was rejected for this path.
- GDB and FLTK processes disappeared promptly after explicit Stop in Task Manager.
- Explicit Stop invokes `MarkAsStopped()` earlier than natural inferior exit. Project-close handling has a branch when debugger `m_pProcess` remains non-null, but that branch has not been shown to occur in the user's delayed close workflow.

### Standalone ConPTY launch

- `CompilerGCC::DoRunQueue`: `BeginRunSession` -> `LaunchOnPty` -> `ActivateRunSession` -> create `WinRunProcessTracker` in the restored tree examined.
- **Historical (pre–Correction 2):** `LaunchCore` matched the general Microsoft pseudoconsole sample: `PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`, `EXTENDED_STARTUPINFO_PRESENT`, `CreateProcessW` with `bInheritHandles = FALSE`, and **no** `STARTF_USESTDHANDLES`. See sections 9–10 for corrections.
- **Current tree (`LaunchCore`, verified):** `STARTUPINFOEX` with `cb = sizeof(STARTUPINFOEX)`; `dwFlags = STARTF_USESTDHANDLES`; `hStdInput`, `hStdOutput`, `hStdError` explicitly `nullptr`; attribute list with `PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`; `CreateProcessW` with `bInheritHandles = TRUE`, `EXTENDED_STARTUPINFO_PRESENT | extraCreateFlags`; post-success `CloseHandle` on ConPTY-side pipe ends (Correction 1). Pipe orientation and reader-thread ordering unchanged. Host ConPTY pipes are created with default `CreatePipe` (non-inheritable ends retained as `m_pipeWrite` / `m_pipeRead`).
- `WinRunProcessTracker` polls `WaitForExit(0)` against the real child process handle. It reports exit on `WAIT_OBJECT_0`, not timeout/failure. `LaunchOnPty` may return placeholder PID `1` to compiler bookkeeping; do not confuse this with the actual child PID.
- A live child with active compiler tracking can coexist with an output problem. A missing display is not evidence of a killed process.

### Program Console output path

- Reader thread -> `WinTerminalOutputCallback` -> panel hook -> `AppendBytes` -> optional `TerminalOutputCleaner` -> pending buffer -> UI idle flush -> Scintilla.
- Original panel code allowed worker-thread mutation of cleaner/pending/generation concurrently with UI-thread clear/reset/flush. A bounded `CallAfter` dispatch correction was implemented and manually found **insufficient** to resolve the FLTK workflow. Its presence in the current checkout must be checked.
- Panel and hooks are created at IDE startup, not lazily on first Run. Panel `m_activeGeneration` begins at 0 and can remain nonzero after a completed run, while coordinator session generation is reset on teardown. `ShowNonLogger` and layout/tab state also change during Run. No source-confirmed causal path from these states to the failure has been established.
- `TerminalOutputCleaner` standalone self-tests passed for observed CSI sequences and chunk splits. A pure parser defect was **not** established.

### Arduino Serial Monitor and other ruled-out paths (retained)

- **Arduino Serial Monitor** on Windows uses the same `TerminalSessionFactory` / `ConPtyTerminalSessionWin` class as Program Console, but only on user **Connect** (not at plugin startup; port list uses sync `wxExecute`). No shared `g_winSession` or cross-talk path was identified in source review.
- **FLTK GUI debugging** does not use ConPTY for the inferior under normal GUI targets (`GetUseConsoleRunner()` false).
- **Local GDB** does not enter the `AllocConsole` / `FreeConsole` path when `UseDebugBreakProcess()` is true (typical local configuration).
- The standalone test executable runs correctly from Windows Command Prompt; defects observed here are workflow- or host-launch-specific, not established application bugs.

## 6. Experimental changes and why they are not accepted fixes

- Instrumentation around child launch (`CHILD_LAUNCHED`, `CHILD_EXIT_OBSERVED`, `CONPTY_CLOSE_BEGIN`, close reason) changed observed failure frequency. The launch diagnostic after `m_launched = true` was especially sensitive; removing it brought failure back in a test. This did not establish a timing-based root cause.
- Diagnostic control runs showed exit code 0, tracker-observed exit before normal session closure, and no forced termination. These were *successful instrumented runs*, not reproductions of the original failure.
- Bypassing terminal cleaning displayed raw ANSI sequences and often restored application output, but subsequent pass-through variants also failed intermittently. Do not claim the cleaner is the sole cause.
- Variants of `ProcessBytes` with/without `len == 0` guard and `std::snprintf` or `Sleep(10)` changed observed behavior, despite semantically equivalent outputs in valid cases. This is evidence of sensitivity, not proof that `size_t`, `std::string`, or the guard is defective.
- Raw-byte transport restructuring and UI-thread dispatch were investigated/attempted but did not establish a durable fix. Current Git state may have reverted some experiments. Use `git status`, `git log`, and `git diff` to establish baseline.
- Added parser self-tests changed no production parser logic and passed; apparent improvements were not consistently repeatable.

## 7. Standard-handle startup investigation, hypotheses, and status

### Original launch configuration vs Windows Terminal reference

| Item | Pre–Correction 2 `LaunchCore` | Windows Terminal `ConPtyTests.cpp` `AttachPseudoConsole` | Current `LaunchCore` |
|---|---|---|---|
| `PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE` | Yes | Yes | Yes |
| `EXTENDED_STARTUPINFO_PRESENT` | Yes | Yes | Yes |
| `STARTF_USESTDHANDLES` | No | Yes | Yes |
| Explicit `hStd*` | N/A | Null (zero-init) | `nullptr` on all three |
| `bInheritHandles` | `FALSE` | `TRUE` | `TRUE` |

### Plausible mechanism (inferred, not kernel-proven)

When `STARTF_USESTDHANDLES` is omitted, Windows process creation **may** populate the child's standard-handle entries from **parent process state** (documented API behavior and community/OS startup analysis; not direct observation inside the kernel). Pseudoconsole attachment may subsequently replace **some** entries with console handles. That could explain **mixed** valid console handles alongside invalid, disk-type, or pipe-type handles per stream.

**Do not** present selective per-stream replacement as a proven Windows-internal root cause. Distinguish:

- **Documented / reference API behavior** — MS pseudoconsole sample vs Terminal test divergence; `STARTF_USESTDHANDLES` semantics in [STARTUPINFOW](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-startupinfow).
- **Runtime measurements** — section 4 asymmetric cases; section 4 post–Correction 2 healthy runs.
- **Inferred mechanism** — parent std-handle duplication / partial ConPTY rewiring explains observations but was **not** verified in the kernel.

Measurements at `main()` reflect loader, pseudoconsole attach, and MinGW CRT initialization combined; they do not isolate the instant after `CreateProcessW` returns.

### Classification summary (current)

| Finding | Classification |
|---|---|
| Correction 1: ConPTY-side pipe release after `CreateProcessW` | **Source-confirmed** |
| Correction 2: `STARTF_USESTDHANDLES` + null `hStd*`, `bInheritHandles = TRUE` | **Source-verified implementation** |
| Pre-correction asymmetric child std-handle failures | **Direct runtime evidence (user)** |
| Eight consecutive healthy launches after Correction 2 | **Manually runtime-verified** |
| Pipe-handle correction sufficient to fix child std-handle startup | **Disproven** (failures persisted until Correction 2) |
| Precise Windows-internal causal mechanism | **Inferred / unresolved** |
| Practical assessment for v4.5 Program Console | **Provisional pass** (manual acceptance) |

### Remaining limitations (unchanged scope)

1. The precise Windows-internal cause of asymmetric initialization was not proven.
2. Improvement evidence is manual acceptance, not automated regression tests.
3. The original failure was intermittent; future recurrence cannot be categorically excluded.
4. FLTK debug + project closure correlates with failure; link to parent std-handle state remains **inferred**.
5. Corrections 1 and 2 address **different** technical concerns (host pipe lifetime vs child std-handle initialization policy).

### Release implication (evidence only)

This investigation **supports** Code::Blocks v4.5 Windows Program Console stabilization. The user has **provisionally accepted** Correction 2 based on repeated manual testing. This report does **not** publish v4.5 or modify release-mapping or technical plans.

## 8. Manual acceptance checklist

Use the rebuilt `codeblocks.dll` / deployment tree that includes **both** `LaunchCore` corrections (sections 9–10). Record actual results; the historical failure was **intermittent**.

**Post–Correction 2 (reported):** Eight consecutive healthy child-handle captures and successful practical runs under varied IDE conditions (section 4). The original corruption **has not recurred** in those runs. Continued occasional Experiment B repetitions remain good practice for regression awareness; a single historical pass is weaker evidence than the reported eight-run streak.

### CONTROL A

1. Fresh Code::Blocks.
2. Open standalone `29.11.26.cpp`.
3. Build and Run.
4. Verify stdin, stdout, and stderr handles in child diagnostics (`GetFileType`, `GetConsoleMode`).
5. Verify interactive `std::cin` (four numeric inputs).
6. Verify `std::cout` visibility in Program Console.
7. Verify normal completion.

### EXPERIMENT B

1. Fresh Code::Blocks.
2. Open FLTK GUI project.
3. Step Into (cold debug), step once, Stop debugging.
4. Wait for GDB termination.
5. Close FLTK project.
6. Open standalone `29.11.26.cpp`.
7. Build and Run.
8. Verify stdin, stdout, and stderr handles in child diagnostics.
9. Verify interactive `std::cin`, `std::cout`, and normal completion.

**Repeat Experiment B multiple times** (recommended: several consecutive fresh-IDE or fresh-sequence runs) because failures were intermittent. A single passing run is not acceptance.

### Additional cases (from section 2)

- Natural FLTK inferior exit + project close (sequence G) remains a separate signature.
- Explicit Stop while waiting for input and repeated Run should remain functional.

Record build configuration, Git commit, and child PID for each diagnostic capture.

## 9. Correction 1 — ConPTY host pipe-handle ownership

### Source-confirmed defect (pre-correction behavior)

`ConPtyTerminalSessionWin::LaunchCore()` in `src/sdk/conpty_session_win.cpp` created pipes and called `CreatePseudoConsole(consoleSize, hPipePtyIn, hPipePtyOut, …)` as required. After successful `CreateProcessW`, however, the implementation **kept** the two handles passed into `CreatePseudoConsole`—stored as `m_pipePtyIn` and `m_pipePtyOut`—until session `Close()`.

[Creating a pseudoconsole session](https://learn.microsoft.com/en-us/windows/console/creating-a-pseudoconsole-session) states that upon completion of `CreateProcessW` for the client attached to the pseudoconsole, **the handles given during `CreatePseudoConsole` creation should be freed from this process**. That decreases the reference count on the underlying pipe objects and allows I/O operations to detect a broken channel when the pseudoconsole session closes its copies. The same page notes that failure to manage handle lifetime correctly can produce **deadlock** scenarios with synchronous I/O. It does **not** claim that this mistake directly causes invalid child `GetStdHandle` results at process start.

### Ownership distinction (ConPTY-side vs host-side)

| Handle | Role | Retained by host after successful child create? |
|---|---|---|
| `hPipePtyIn` | Input **read** end (ConPTY / pseudoconsole side of input pipe) | **No** — release after `CreateProcessW` |
| `hPipePtyOut` | Output **write** end (ConPTY / pseudoconsole side of output pipe) | **No** — release after `CreateProcessW` |
| `m_pipeWrite` | Host **write** end — user input into ConPTY | **Yes** — `SendInput` / `WriteFile` |
| `m_pipeRead` | Host **read** end — application output from ConPTY | **Yes** — `ReaderLoop` / `ReadFile` |

Assigning `INVALID_HANDLE_VALUE` to a variable alone does **not** release a Windows kernel handle. **`CloseHandle`** drops this process's reference. Clearing the variable afterward avoids double-close and accidental reuse of stale values.

### Why extra open endpoints matter (pipe semantics)

Retaining unnecessary pipe endpoints in the host process is not merely a handle leak. Windows tracks open ends on a pipe object; extra references can:

- Delay or alter **broken-channel** detection when the pseudoconsole or peer closes its end.
- Affect **EOF** signaling on synchronous `ReadFile` / `WriteFile` paths.
- Keep pipe infrastructure alive longer than the documented ownership model intends.
- Contribute to **blocking or deadlock** during session shutdown (per Microsoft guidance).

These effects concern **host–ConPTY I/O channels** and teardown. They are not, in the documentation, a direct explanation for a newly started child observing `FILE_TYPE_DISK` stdin or `ERROR_INVALID_HANDLE` on stdout/stderr.

### Correction implemented (current tree verified)

**File:** `src/sdk/conpty_session_win.cpp`  
**Function:** `ConPtyTerminalSessionWin::LaunchCore()`

After successful `CreateProcessW`:

1. `CloseHandle(hPipePtyIn)` and `CloseHandle(hPipePtyOut)`.
2. Set both local handles to `INVALID_HANDLE_VALUE`.
3. Set `m_pipePtyIn` and `m_pipePtyOut` to `INVALID_HANDLE_VALUE`.
4. Retain `m_pipeWrite`, `m_pipeRead`, `m_hPC`, and child process/thread handles.
5. Start the reader thread on `hPipeRead` (unchanged ordering relative to publish/`m_launched`).

Existing source comment (verbatim intent):

> Per Microsoft pseudoconsole session guidance, release the handles provided to CreatePseudoConsole once the attached child is created. The host retains the opposite pipe ends (m_pipeWrite / m_pipeRead).

This is a **localized handle-ownership correction**, not a lifecycle redesign, coordinator change, or debugger/compiler change.

### Startup question vs channel-lifetime question

Original failures manifested at **child startup** (wrong handle types before interactive I/O). Examples included disk-type stdin with immediate `cin` EOF, valid stdin with invalid stdout/stderr, missing partial `cout`, and occasional fully correct runs.

The documented pipe-reference defect aligns with **channel lifetime and teardown semantics** on the host. It does **not**, by itself, establish why a **new** child process sometimes initializes with invalid standard handles. **Runtime tests after Correction 1 alone still showed invalid child standard handles**; Correction 1 must not be described as sufficient to fix the original startup failure.

## 10. Correction 2 — explicit `STARTUPINFOEX` standard-handle initialization

### Purpose

Avoid leaving the child's standard-handle initialization dependent on **unspecified or undesirable parent standard-handle state** when the IDE (a GUI-subsystem process) spawns a console-subsystem child through ConPTY.

This correction does **not** explicitly assign three ConPTY console handles in `STARTUPINFO`. With `STARTF_USESTDHANDLES` set and `hStd*` null, the child process parameters record empty standard handles; **pseudoconsole attachment** (`PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`) remains responsible for establishing the child's console session and console-class standard I/O.

### Reference configuration

[Windows Terminal `ConPtyTests.cpp`](https://github.com/microsoft/terminal/blob/main/src/winconpty/ft_pty/ConPtyTests.cpp), function `AttachPseudoConsole`:

- `siEx.StartupInfo.dwFlags = STARTF_USESTDHANDLES` (comment: leave handles empty so none are inherited).
- `CreateProcessW(..., bInheritHandles = true, EXTENDED_STARTUPINFO_PRESENT, ...)`.
- Same pseudoconsole attribute list pattern as Code::Blocks.

The general [Microsoft pseudoconsole session](https://learn.microsoft.com/en-us/windows/console/creating-a-pseudoconsole-session) sample does not show `STARTF_USESTDHANDLES`; Terminal's test and related discussion document an intentional divergence for attach scenarios.

### Source-verified implementation (current tree)

**File:** `src/sdk/conpty_session_win.cpp`  
**Function:** `ConPtyTerminalSessionWin::LaunchCore()`

After `ZeroMemory` / `StartupInfo.cb = sizeof(STARTUPINFOEX)`:

```cpp
startupInfo.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
startupInfo.StartupInfo.hStdInput = nullptr;
startupInfo.StartupInfo.hStdOutput = nullptr;
startupInfo.StartupInfo.hStdError = nullptr;
```

`CreateProcessW` fifth parameter (`bInheritHandles`): **`TRUE`** (with source comment referencing MS docs / `STARTF_USESTDHANDLES`).

Unchanged relative to the pre-experiment launcher:

- `CreatePipe` orientation; `CreatePseudoConsole`; `UpdateProcThreadAttribute(..., PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, ...)`.
- `createFlags = EXTENDED_STARTUPINFO_PRESENT | extraCreateFlags`.
- Correction 1: `CloseHandle(hPipePtyIn)` and `CloseHandle(hPipePtyOut)` immediately after successful `CreateProcessW`.
- Reader thread start after launch; no added sleeps, retries, or logging.

### Why two corrections appear in history

| Correction | Problem addressed | Child std-handle startup |
|---|---|---|
| 1 — Pipe ownership | Host references to ConPTY-side pipe ends | Independent justification; **not** sufficient for observed child corruption |
| 2 — `STARTF_USESTDHANDLES` | Policy for child std-handle slots at `CreateProcessW` | Followed by reported eight consecutive healthy handle dumps |

## 11. Investigation chronology (concise)

1. Intermittent FLTK-debug → project-close → standalone Run failures; misleading UI-only interpretations ruled out via child-side probes.
2. Negative findings retained: no ConPTY on FLTK GUI debug path; no Arduino cross-talk; cleaner/dispatch/raw-byte experiments insufficient (section 6).
3. Correction 1: Microsoft-documented pipe-handle release; partial healthy runs; failures persisted.
4. Startup investigation: MS sample vs Terminal `AttachPseudoConsole`; inferred parent std-handle / partial attach mechanism (section 7).
5. Correction 2: bounded experiment aligning with Terminal reference.
6. Manual acceptance: eight consecutive all-stream healthy diagnostics; provisional pass (section 4, 7).

## 12. Engineering guardrails

- Preserve a known-good Git commit and exact manual reproduction steps.
- Use small, reversible experiments; `git restore .` discards uncommitted tracked-file changes, while `git revert` preserves committed history.
- Distinguish source-confirmed findings, observed runtime facts, and hypotheses.
- Do not treat a broken test harness or changed instrumentation timing as proof of a product limitation or fix.
- Prefer one real manual A/B comparison over elaborate synthetic harnesses when the latter cannot reproduce the failure.
