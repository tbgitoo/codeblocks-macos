# Code::Blocks Windows ConPTY: FLTK-to-Standalone Investigation Baseline

**Recorded:** December 10, 2026  
**Status:** Reproducible workflow difference; root cause unresolved.  
**Purpose:** Durable handoff for later source investigation and manual testing. This document separates direct observations from source-review findings and hypotheses.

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

## 5. Source-review findings (not independently runtime-verified)

These are findings reported by Cursor from repository inspection. Recheck against the exact current commit before implementing changes.

### FLTK GUI debug

- Typical GUI target: `GetUseConsoleRunner()` false, so no `ProgramConsole::BeginDebugSession()` / suspended ConPTY inferior.
- Ordinary local GDB `UseDebugBreakProcess()` true; the `AllocConsole()` guard is false. Prior speculation that FLTK GUI debug allocated and freed a parent console was rejected for this path.
- GDB and FLTK processes disappeared promptly after explicit Stop in Task Manager.
- Explicit Stop invokes `MarkAsStopped()` earlier than natural inferior exit. Project-close handling has a branch when debugger `m_pProcess` remains non-null, but that branch has not been shown to occur in the user's delayed close workflow.

### Standalone ConPTY launch

- `CompilerGCC::DoRunQueue`: `BeginRunSession` -> `LaunchOnPty` -> `ActivateRunSession` -> create `WinRunProcessTracker` in the restored tree examined.
- `ConPtyTerminalSessionWin::LaunchCore` uses private pipes, `CreatePseudoConsole`, `PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`, `EXTENDED_STARTUPINFO_PRESENT`, and `CreateProcessW` with `bInheritHandles = FALSE`; no explicit `STARTF_USESTDHANDLES` in that source review.
- `WinRunProcessTracker` polls `WaitForExit(0)` against the real child process handle. It reports exit on `WAIT_OBJECT_0`, not timeout/failure. `LaunchOnPty` may return placeholder PID `1` to compiler bookkeeping; do not confuse this with the actual child PID.
- A live child with active compiler tracking can coexist with an output problem. A missing display is not evidence of a killed process.

### Program Console output path

- Reader thread -> `WinTerminalOutputCallback` -> panel hook -> `AppendBytes` -> optional `TerminalOutputCleaner` -> pending buffer -> UI idle flush -> Scintilla.
- Original panel code allowed worker-thread mutation of cleaner/pending/generation concurrently with UI-thread clear/reset/flush. A bounded `CallAfter` dispatch correction was implemented and manually found **insufficient** to resolve the FLTK workflow. Its presence in the current checkout must be checked.
- Panel and hooks are created at IDE startup, not lazily on first Run. Panel `m_activeGeneration` begins at 0 and can remain nonzero after a completed run, while coordinator session generation is reset on teardown. `ShowNonLogger` and layout/tab state also change during Run. No source-confirmed causal path from these states to the failure has been established.
- `TerminalOutputCleaner` standalone self-tests passed for observed CSI sequences and chunk splits. A pure parser defect was **not** established.

## 6. Experimental changes and why they are not accepted fixes

- Instrumentation around child launch (`CHILD_LAUNCHED`, `CHILD_EXIT_OBSERVED`, `CONPTY_CLOSE_BEGIN`, close reason) changed observed failure frequency. The launch diagnostic after `m_launched = true` was especially sensitive; removing it brought failure back in a test. This did not establish a timing-based root cause.
- Diagnostic control runs showed exit code 0, tracker-observed exit before normal session closure, and no forced termination. These were *successful instrumented runs*, not reproductions of the original failure.
- Bypassing terminal cleaning displayed raw ANSI sequences and often restored application output, but subsequent pass-through variants also failed intermittently. Do not claim the cleaner is the sole cause.
- Variants of `ProcessBytes` with/without `len == 0` guard and `std::snprintf` or `Sleep(10)` changed observed behavior, despite semantically equivalent outputs in valid cases. This is evidence of sensitivity, not proof that `size_t`, `std::string`, or the guard is defective.
- Raw-byte transport restructuring and UI-thread dispatch were investigated/attempted but did not establish a durable fix. Current Git state may have reverted some experiments. Use `git status`, `git log`, and `git diff` to establish baseline.
- Added parser self-tests changed no production parser logic and passed; apparent improvements were not consistently repeatable.

## 7. Current working hypothesis and unanswered questions

**Highest-priority question:** Why does the child created after FLTK debug + project close sometimes begin with `GetFileType(STDIN) == FILE_TYPE_DISK`, `GetConsoleMode` failure, and immediate `std::cin` EOF, while a successful direct ConPTY child has `FILE_TYPE_CHAR` and a working console mode?

Investigate, without assuming a cause:

1. Is the exact `CreateProcessW`/pseudoconsole attachment path and effective startup state identical in successful and failing runs?
2. What is the actual object behind failing stdin handle `0x8`? Is it a file, NUL-like device, or other inherited/assigned handle? Do not infer from numeric handle alone.
3. Are the ConPTY input pipe ends created, passed, retained and closed in the intended order? Can a successful child launch end up with an unexpected stdin handle without a failed `CreatePseudoConsole` call?
4. Does project close after GUI debugging change an input-relevant launch route, process environment, or startup context not captured by previous source review?
5. Are the output-only failure and stdin-EOF failure separate defects? Keep them distinct until a common cause is demonstrated.
6. Which of the earlier changes (especially `CallAfter`, raw-byte pipeline, parser pass-through) are present in the current tree? Do not reason from an obsolete experimental branch.

## 8. Suggested next investigation and acceptance

**Next Cursor task:** Read-only differential inspection of Windows ConPTY child startup and standard-input handle setup, using the concrete good/bad application-side measurements above. Identify the first source-supported divergence; do not implement lifecycle hardening, add logging, or redesign the console before establishing the mechanism.

**Manual acceptance, using the actual Windows IDE:**

- Fresh IDE -> direct standalone Build and Run: all `cout`, four interactive `cin` inputs, no EOF, normal exit.
- Fresh IDE -> FLTK GUI Step Into -> step once -> Stop -> wait for GDB exit -> close FLTK -> standalone Build and Run: same behavior, including stdin `FILE_TYPE_CHAR` and `GetConsoleMode` success if that is the correct expected ConPTY child configuration.
- Explicit Stop while waiting for input and repeated Run remain functional.
- Natural FLTK debugger exit + project close should be tested separately because its prior failure signature differed.
- Record build configuration and exact Git commit; do not claim success from a single intermittently passing run.

## 9. Engineering guardrails

- Preserve a known-good Git commit and exact manual reproduction steps.
- Use small, reversible experiments; `git restore .` discards uncommitted tracked-file changes, while `git revert` preserves committed history.
- Distinguish source-confirmed findings, observed runtime facts, and hypotheses.
- Do not treat a broken test harness or changed instrumentation timing as proof of a product limitation or fix.
- Prefer one real manual A/B comparison over elaborate synthetic harnesses when the latter cannot reproduce the failure.
