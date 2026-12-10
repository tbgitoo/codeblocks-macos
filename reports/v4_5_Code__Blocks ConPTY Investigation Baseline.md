# Code::Blocks Windows ConPTY: FLTK-to-Standalone Investigation Baseline

**Recorded:** December 10, 2026  
**Last updated:** December 10, 2026 (ConPTY pipe-handle ownership)  
**Status:** One source-confirmed ConPTY pipe-handle ownership defect corrected. Preliminary child-side runtime diagnostics are encouraging. Full FLTK reproduction acceptance remains pending.  
**Purpose:** Durable handoff for later source investigation and manual testing. This document separates direct observations from source-review findings and hypotheses.

**Executive summary:** Intermittent failures after FLTK GUI debug and project close have produced distinct child-side standard-handle signatures (healthy console stdin, disk-type stdin with immediate `std::cin` EOF, and valid stdin with invalid stdout/stderr). Prior UI, parser, and Arduino cross-talk hypotheses did not establish a root cause. Source review identified that `ConPtyTerminalSessionWin::LaunchCore()` retained the two pipe handles supplied to `CreatePseudoConsole` until session `Close()`, contrary to [Microsoft pseudoconsole session guidance](https://learn.microsoft.com/en-us/windows/console/creating-a-pseudoconsole-session). A minimal correction now closes those handles immediately after successful `CreateProcessW`. Two subsequent child processes showed console-compatible handles on all three standard streams. That correlation is encouraging but does **not** prove the original intermittent defect is eliminated; repeated Experiment B acceptance is still required.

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

Later diagnostics in `29.11.26.cpp` wrote results to a file with `CreateFileA` / `WriteFile` (independent of Program Console display). Handle values are process-local; the important evidence is handle **type** and **validity**.

**Before the pipe-handle correction (representative broken output case):**

| Stream | PID=9456 (observed) |
|---|---|
| STDIN | `type=2` (`FILE_TYPE_CHAR`), `GetConsoleMode` success, mode `503` |
| STDOUT | `type=0`, `typeErr=6` (`ERROR_INVALID_HANDLE`), `GetConsoleMode` failure |
| STDERR | `type=0`, `typeErr=6` (`ERROR_INVALID_HANDLE`), `GetConsoleMode` failure |

An earlier failing process (PID=23884) showed the same stdout/stderr type pattern without the additional error-code fields. The process was alive and executing despite invalid stdout/stderr handles.

**After the pipe-handle correction (two observed healthy launches):**

| Stream | PID=29112 | PID=26984 |
|---|---|---|
| STDIN | `type=2`, console=1, mode `503` | `type=2`, console=1, mode `503` |
| STDOUT | `type=2`, console=1, mode `7` | `type=2`, console=1, mode `7` |
| STDERR | `type=2`, console=1, mode `7` | `type=2`, console=1, mode `7` |

These post-correction observations are **preliminary** and do not replace formal acceptance testing (see section 8).

## 5. Source-review findings (not independently runtime-verified)

These are findings reported by Cursor from repository inspection. Recheck against the exact current commit before implementing changes.

### FLTK GUI debug

- Typical GUI target: `GetUseConsoleRunner()` false, so no `ProgramConsole::BeginDebugSession()` / suspended ConPTY inferior.
- Ordinary local GDB `UseDebugBreakProcess()` true; the `AllocConsole()` guard is false. Prior speculation that FLTK GUI debug allocated and freed a parent console was rejected for this path.
- GDB and FLTK processes disappeared promptly after explicit Stop in Task Manager.
- Explicit Stop invokes `MarkAsStopped()` earlier than natural inferior exit. Project-close handling has a branch when debugger `m_pProcess` remains non-null, but that branch has not been shown to occur in the user's delayed close workflow.

### Standalone ConPTY launch

- `CompilerGCC::DoRunQueue`: `BeginRunSession` -> `LaunchOnPty` -> `ActivateRunSession` -> create `WinRunProcessTracker` in the restored tree examined.
- `ConPtyTerminalSessionWin::LaunchCore` uses private pipes, `CreatePseudoConsole`, `PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`, `EXTENDED_STARTUPINFO_PRESENT`, and `CreateProcessW` with `bInheritHandles = FALSE`; no explicit `STARTF_USESTDHANDLES` in that source review. **Update (section 9):** the pre-correction implementation incorrectly retained the ConPTY-side pipe handles until `Close()`; that defect is corrected in the current tree.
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

## 7. Current working hypothesis and unanswered questions

**Highest-priority question (partially addressed):** Why does the child created after FLTK debug + project close sometimes begin with incorrect standard handles (`FILE_TYPE_DISK` stdin, immediate `std::cin` EOF, and/or invalid stdout/stderr), while a healthy ConPTY child has `FILE_TYPE_CHAR` and working `GetConsoleMode` on all three streams?

**Assessment after pipe-handle correction (see section 9):**

| Finding | Classification |
|---|---|
| Host retained unnecessary ConPTY pipe handles contrary to Microsoft ownership guidance | **Source-confirmed** |
| Minimal correction releases those handles after successful `CreateProcessW` | **Source-confirmed** |
| Two subsequent children (PIDs 29112, 26984) had valid stdin/stdout/stderr console handles | **Runtime-observed** |
| Handle-lifetime correction may reduce or eliminate intermittent startup failures | **Hypothesis** (not proof) |
| Precise mechanism linking retained host pipe references to invalid *child* standard-handle initialization | **Unresolved** |

Microsoft's documentation does **not** state that retained host pipe references cause partially initialized child standard handles. The pipe-reference issue primarily explains broken-channel detection, EOF behavior on pipes, synchronous I/O shutdown, and resource lifetime—not, by itself, disk-type stdin or `ERROR_INVALID_HANDLE` on stdout/stderr at child startup.

Still investigate, without assuming a single cause:

1. Is the exact `CreateProcessW`/pseudoconsole attachment path identical in successful and failing runs (same `LaunchCore` code path after correction)?
2. What is the actual object behind failing stdin when `GetFileType` is `FILE_TYPE_DISK`? Use `GetFinalPathNameByHandleW` or equivalent; do not infer from numeric handle alone.
3. **Partially resolved:** ConPTY-side pipe ends were **not** closed after `CreateProcessW` before the correction (section 9). Host-side ends were correct.
4. Does project close after GUI debugging change launch context (environment, IDE state) independent of ConPTY handle ownership?
5. Are missing output, stdin-EOF, and invalid stdout/stderr separate manifestations? Keep distinct until a common cause is demonstrated.
6. Repeated Experiment B after the correction: record pass/fail counts and child-side handle dumps; do not claim fix from isolated successes.

## 8. Manual acceptance checklist

Use the rebuilt `codeblocks.dll` / deployment tree that includes the `LaunchCore` correction. Record actual results; the historical failure was **intermittent**.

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

## 9. ConPTY host pipe-handle ownership defect and correction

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

The documented pipe-reference defect aligns with **channel lifetime and teardown semantics** on the host. It does **not**, by itself, establish why a **new** child process sometimes initializes with invalid standard handles. Post-correlation runtime success on two PIDs is encouraging but must not be read as proof that the FLTK workflow defect is closed.

## 10. Engineering guardrails

- Preserve a known-good Git commit and exact manual reproduction steps.
- Use small, reversible experiments; `git restore .` discards uncommitted tracked-file changes, while `git revert` preserves committed history.
- Distinguish source-confirmed findings, observed runtime facts, and hypotheses.
- Do not treat a broken test harness or changed instrumentation timing as proof of a product limitation or fix.
- Prefer one real manual A/B comparison over elaborate synthetic harnesses when the latter cannot reproduce the failure.
