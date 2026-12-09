# Code::Blocks v2.0.2 — Windows Program Console Debug

Detail plan for this version. Overview: [versioning_plan.md](versioning_plan.md).

**Depends on:** v2.0.1 Windows Program Console **Run** path (ConPTY transport, preference routing, M5C lifecycle). v2.1 standalone Debug (same `DebuggerGDB::Debug()` entry for project and single-file). macOS Program Console Debug remains the behavioral reference; **do not regress macOS**.

**Status:** **DEVELOPMENT COMPLETE.** **Windows principal runtime acceptance PASS** (M6). **Release version assigned: v4.5** — see [versioning_plan_v4_5.md](versioning_plan_v4_5.md). **macOS regression verification deferred.** No Git tag, installer, or distribution publication is implied by this status.

**Technical development version:** v2.0.2 (this document — authoritative engineering history). **Actual Code::Blocks release version:** **v4.5** (monotonic versioning; publication **pending** until explicitly performed).

**Goal (achieved on Windows):** When Environment → **Program Console** is selected, **Debug** (and cold-start **Step Into**) for **console** programs use the **Program Console** pane for inferior stdin/stdout, same product intent as macOS. **Run** and **Debug** both honor the preference; **external-console Debug** remains available when the preference is not Program Console.

---

## Problem statement (historical — pre-implementation)

| Area | macOS (Program Console) | Windows (Program Console preference) |
|------|-------------------------|--------------------------------------|
| Run | `CompilerGCC` + `ProgramConsole::BeginRunSession` / `LaunchOnPty` | **Works** (v2.0.1) |
| Debug | `ProgramConsole::BeginDebugSession` → GDB `tty <slave-path>` → `run`/`start` | **Not implemented** |
| Debug console I/O | Program Console panel + generation guards | External console via GDB |
| Preference | `/console_output_mode=program_console` | Same key; Run honors it; **Debug ignores it** |

**Root causes (source-level):**

1. **`ProgramConsole::BeginDebugSession`** (`programconsole.cpp`) returns **`false` on `__WXMSW__`** (macOS-only PTY slave path).
2. **`DebuggerGDB::Debug`** console setup is inside **`#ifndef __WXMSW__`** (`debuggergdb.cpp` ~1254–1333). The macOS Program Console branch never compiles on Windows.
3. **`GDB_driver::Prepare`** queues **`set new-console on`** when `platform::windows && isConsole` (`gdb_driver.cpp` ~183–184), spawning a **separate** console for the inferior.
4. Windows also uses **`AllocConsole`** / hidden console host in some configurations (`debuggergdb.cpp` ~1189–1201).

**User-visible symptom (historical):** Program Console selected in settings, Run used the pane, **Debug opened an external console** (or GDB `new-console` window) instead.

### Current status (production tree — Windows)

| Area | State |
|------|--------|
| Windows Program Console **Debug** routing | **Implemented** (M1–M5); **principal runtime acceptance PASS** (M6) |
| Inferior I/O in Program Console pane | **Verified** (cin/cout, user-observed) |
| External-console Debug fallback | **Verified** (preference `terminal_app` / external path) |
| GUI-target Debug | **Verified** — no forced Program Console routing |
| macOS Program Console Debug | **Unchanged in scope**; **regression not re-verified** (deferred) |

Strategy B (ConPTY suspended inferior + GDB attach) is the **shipped** Windows integration. Do not regress external-console or GUI paths when editing this area.

---

## Scope

### In scope (v2.0.2)

- Windows **only** (cross-platform **entry points** unchanged; macOS untouched).
- **DebuggerGDB** + **ProgramConsole** coordinator + existing **ProgramConsolePanel** (Windows hooks already bind for Run).
- **Console** debuggees:
  - **Project** builds: `ttConsoleOnly` / console runner targets (existing `isConsole` / `GetUseConsoleRunner()` semantics).
  - **Standalone** (v2.1): `DebuggeeDescription.isConsole` for single-file console executables.
- Preference: honor **`ProgramConsole::PreferProgramConsole()`** when **`/console_output_mode=program_console`**.
- Preserve **external-console Debug** when preference is unset or `terminal_app` (v2.0.1 default on Windows).
- Preserve **GUI** debug targets (no forced Program Console for non-console programs).

### Out of scope

- Arduino Serial Monitor ConPTY (v4.4.1) — separate session.
- CDB debugger Program Console routing (GDB primary; CDB behavior unchanged unless broken by shared types).
- Windows **pipe-based** Run/Debug transport.
- Full v2.0.1 **M10** acceptance matrix duplication here — v2.0.2 owns **Debug-specific** acceptance; Run regressions checked as part of regression pass.
- Completing every open v2.0.1 M7 Run formal item (orthogonal but re-run smoke when Debug lands).

---

## Architectural reference (macOS — copy semantics, not implementation)

```text
User: Debug (console target, program_console preference)
  → DebuggerGDB::Debug
  → ProgramConsole::BeginDebugSession(outSlavePath)   // PTY slave path
  → ProgramConsole::ActivateDebugSession()               // pane + generation
  → GDB: tty <slavePath>                                 // inferior uses CB PTY
  → GDB: run / start                                     // inferior on that tty
  → Panel: output via coordinator; stdin via SendPanelInput
  → Stop/finish: AnnounceDebugFinished + EndDebugSession
```

**Windows cannot use `tty <unix-path>`.** v2.0.1 M8 recorded **Strategy B** standalone proof **PASS**: inferior hosted in ConPTY, **native GDB `attach <pid>`**, breakpoint + continue, ConPTY I/O continues (`src/tools/ConPtyProof/gdb_attach/`). Production must map this to **DebuggerGDB** without breaking MI sequencing.

---

## Selected integration strategy (v2.0.2 — plan decision)

**Primary: Strategy B (attach-oriented) with CB-owned ConPTY as the I/O surface**

1. **`BeginDebugSession` on Windows** (M1) reserves debug-session coordinator state — **same split as Run:** session object without child until launch (M2/M3).
2. **Launch the debuggee inside ConPTY** with **`CREATE_SUSPENDED`** (M2; M0-validated); **real PID** + primary-thread suspension release (session-owned).
3. **Obtain a real inferior PID** (today Windows `LaunchOnPty` returns placeholder `1`; Debug **requires** a real PID for attach). Narrow extension to **`TerminalSession` or ProgramConsole** is expected (v2.0.1 M8 item C).
4. **Queue GDB commands** in **`DebuggerGDB`** for Windows Program Console mode:
   - **Do not** queue `set new-console on`.
   - **`attach <pid>`** (and existing breakpoint / `Start(breakOnEntry)` sequencing adapted so entry breakpoints work).
5. **Program Console panel** continues to receive ConPTY reader output; **Send** path writes to ConPTY input (already wired for Windows Run).
6. **Teardown:** `EndDebugSession` when debugger reports inferior exit / user stops debug (mirror existing `m_programConsoleDebug` paths on macOS).

**Rejected for v2.0.2 (carry forward from v2.0.1):** macOS-style `tty` path; unproven Strategy A (GDB launches directly into existing ConPTY without attach sequencing).

**Strategy B — standalone feasibility:** **PASS** (M0 manual runtime, proof `src/tools/ConPtyProof/gdb_suspended_start/`). **Production `DebuggerGDB` integration:** **COMPLETE** (M1–M5); **principal IDE acceptance PASS** (M6).

**Windows startup (attach path — not macOS `run`/`start`):** launch inferior **`CREATE_SUSPENDED`** in ConPTY → real PID → GDB **`attach`** → **`break main`** → parent **`ResumeThread`** (primary handle) → GDB **`continue`** according to **actual stop reasons** (observed: intermediate **SIGTRAP**, then stop at **`main`** before first app statement) → continue to completion. **Do not** hard-code “exactly two `continue` commands” in production.

**Deferred (implementation, not M0 blockers):** whether one ConPTY child remains both debuggee and I/O surface in production (Run already matches).

---

## Control flow (target — Windows Program Console Debug)

```text
PreferProgramConsole() && console debuggee?
  yes → ProgramConsole::BeginDebugSession (M1: reserve session, isDebug)
      → ActivateDebugSession
      → M2: launch inferior suspended in ConPTY (real PID)
      → GDB: prepare WITHOUT new-console (M4)
      → GDB: attach; breakpoints; release suspension; continue by stop reason (M4)
      → m_programConsoleDebug = true
  no  → existing Windows path (new-console / external console)
```

**Standalone file:** unchanged v2.1 hand-off into `DebuggerGDB::Debug` after rebuild; `m_StandaloneDebuggee.isConsole` must gate the Program Console branch the same way as project console targets.

**Project:** `ttConsoleOnly` / `GetUseConsoleRunner()` continues to define `isConsole` for `Prepare()`; Program Console branch should **also** require `PreferProgramConsole()` (mirror macOS condition order).

---

## Implementation roadmap (sequential)

**Mandatory order:** **M0 → M1 → M2 → M3 → M4 → M5 → M6 → M7.** Do not start a later milestone while an earlier one has unresolved blockers. Each milestone ends with: files changed, build result, runtime evidence (if applicable), limitations, plan status update, explicit next milestone. **Do not** chain multiple milestones in one Cursor task without user direction.

### Layer separation (what each milestone owns)

| Layer | Milestone | Delivers |
|-------|-----------|----------|
| 1. Debug-session coordination | **M1** | Windows `BeginDebugSession` / `Abort` / `End`; `isDebug` + generation; panel activation — **no inferior, no GDB** |
| 2. Suspended inferior + ownership | **M2** | `CREATE_SUSPENDED` launch in ConPTY; real PID; primary-thread handle; one-shot suspension release; Run path unchanged |
| 3. PID / suspension handshake to debugger | **M3** | `DebuggerGDB` routing gate + handoff to M2 APIs; failure cleanup — **no full GDB startup sequence** |
| 4. DebuggerGDB integration shell | **M3** (continued) | Same milestone: attach boundary, `m_programConsoleDebug`, no app execution before M4 control |
| 5. GDB startup command sequencing | **M4** | Attach, breakpoints, suspension release timing, stop-reason handling, suppress `new-console` |
| 6. Project / standalone parity | **M5** | One integration path; `DebuggeeDescription` + project console targets |
| 7. Production runtime acceptance | **M6** | IDE matrix; output-drain; **not** substituting M0 proof |

### Current tree snapshot (source — post M5)

| API / behavior | Windows today |
|----------------|---------------|
| `ProgramConsole::BeginDebugSession` | Reserves session; **`LaunchDebugInferiorSuspended`** (M2); **`EndDebugSession`** on teardown (M3+) |
| `ProgramConsole::BeginRunSession` | Creates **`TerminalSession`** + generation; child launched on Run path |
| `ProgramConsole::LaunchOnPty` | Run: `CreateAndLaunch` + placeholder PID **`1`** (Run only — not attach path) |
| `TerminalSession` | **`CreateAndLaunchSuspended`**, **`ReleaseSuspendedStartup`**, **`GetChildProcessId`** (Debug) |
| `conpty_session_win.cpp` | **`CREATE_SUSPENDED`** launch; process/thread handles; reader + output callback |
| `DebuggerGDB::DoDebug` | Windows Program Console branch: suspended launch → GDB attach (no `AllocConsole` / no `new-console` when `m_programConsoleDebug`) |
| `GDB_driver` | **`QueueWindowsProgramConsoleAttachSession`**, startup **SIGTRAP** handling, entry-stop hold (M4/M5) |
| macOS Debug | `BeginDebugSession` → `tty` → `GDB_driver::Start` (`run`/`start`); **not modified by v2.0.2 Windows work** |

**M1 implication:** Match Run’s **reserve session → launch later** split: M1 may call `BeginRunSession`-equivalent debug reservation **without** `CreateAndLaunch`. Do **not** force a generic “empty ConPTY” transport redesign; M2 extends launch when Debug requests suspended start.

### Ownership contract (authoritative)

| Component | Owns |
|-----------|------|
| **TerminalSession** (`conpty_session_win`) | ConPTY child process; process and primary-thread handles; ConPTY/pipe handles; reader thread; bounded terminate + `Close` |
| **ProgramConsole** | Debug-session coordinator (`isDebug`, generation, activation); `TerminalSession` instance lifetime; `Abort` / `End` orchestration |
| **DebuggerGDB** | GDB process; debugger commands; breakpoint state; inferior **control** via GDB — **not** independent inferior lifetime |
| **ProgramConsolePanel** | UI presentation; keyboard forwarding; rejects stale generation |

**Future implementation:** document non-obvious WHY (ownership, caller prerequisites, suspension-release contract, GDB ordering) beside declarations — not in this plan-only edit.

### Conceptual session states (not a required public enum)

| State | Owner | Preconditions | Success | Failure cleanup |
|-------|--------|----------------|---------|-----------------|
| **IDLE** | — | No active `g_winSession` / debug gen | — | — |
| **SESSION_RESERVED** | ProgramConsole | M1 `BeginDebugSession` OK | Session object + debug gen allocated | `AbortDebugSession` |
| **INFERIOR_LAUNCHED_SUSPENDED** | TerminalSession | M2 suspended `CreateAndLaunch` | Real PID; child suspended; no app output | `Abort` → terminate child + `Close` |
| **GDB_ATTACHING** | DebuggerGDB | M3 route selected; PID known | GDB process up | `Stop` / `AbortDebugSession` |
| **GDB_ATTACHED** | DebuggerGDB | Attach succeeded | Driver has child PID | detach/kill path + session abort |
| **STARTUP_SUSPENSION_RELEASED** | TerminalSession | M4: attach + BPs staged | One-shot `ResumeThread` (or equivalent) OK | Session abort |
| **DEBUGGING** | DebuggerGDB + panel | At least one controlled stop | User debugging | `EndDebugSession` / `NotifyDebugConsoleFinished` |
| **FINISHING** | ProgramConsole | Exit or Stop | Output drained; handles closed | Forced terminate if hung |
| **IDLE** | ProgramConsole | `End`/`Abort` complete | No stale generation | — |

### Stopping conditions (report blocker; do not stack speculative fixes)

- M1 requires generic ConPTY redesign or public `HANDLE` in SDK without concrete need.
- M2 cannot keep single child owner or orphans suspended processes.
- M3 cannot preserve external-console / GUI / macOS paths.
- M4 needs fixed multi-`continue` script or cannot classify startup traps vs user breakpoints.
- M5 requires duplicate debugger engines for project vs standalone.
- M6 shows orphan inferiors, unsafe shutdown, or macOS regression.
- Any milestone would change macOS Debug unexpectedly.

### Expected touch points (by milestone)

| Component | Milestone |
|-----------|-----------|
| `programconsole.cpp` / `programconsole.h` | M1, M2 handshake surface, M6 drain/teardown |
| `conpty_session_win.cpp` / `terminal_session.h` | M2 minimal suspended launch + PID + release (**Debug-requested only**) |
| `debuggergdb.cpp` | M3 routing; M4 attach lifecycle; M5 gates |
| `gdb_driver.cpp` | M4 `Prepare` / attach path; suppress `new-console`; stop-reason aware continue |
| `programconsolepanel.cpp` | M6 verify banners/generation (likely small) |

**Forbidden (all milestones):** generic ConPTY redesign; macOS `PtySession` changes; CompilerGCC Run routing changes except shared reads; Arduino monitor coupling.

**macOS:** PTY slave, GDB `run`/`start`, existing `Start(breakOnEntry)` / breakpoint machinery — **no regression.** Windows attach+suspend ≠ macOS launch path.

---

## Milestones (summary)

| Milestone | Status |
|-----------|--------|
| **M0** — Windows GDB/ConPTY suspended-start feasibility (standalone) | **COMPLETE — STANDALONE MANUAL RUNTIME PASS** |
| **M1** — Windows debug session coordination | **IMPLEMENTATION COMPLETE** |
| **M2** — Suspended inferior launch + PID handshake | **IMPLEMENTATION COMPLETE** |
| **M3** — DebuggerGDB routing + integration checkpoint | **IMPLEMENTATION COMPLETE** |
| **M4** — GDB attach and startup control | **IMPLEMENTATION COMPLETE** |
| **M5** — Project / standalone parity | **IMPLEMENTATION COMPLETE** |
| **M6** — Windows runtime acceptance | **PRINCIPAL WINDOWS RUNTIME ACCEPTANCE PASS** |
| **M7** — Plan bookkeeping and release mapping | **COMPLETE — PLAN BOOKKEEPING AND RELEASE MAPPING** |

---

### M0 — Windows GDB/ConPTY suspended-start feasibility (standalone proof)

**Proof:** `src/tools/ConPtyProof/gdb_suspended_start/` (ConPTY parent + short-lived inferior; GDB in separate CMD; **no** production `DebuggerGDB`).

**Test environment (manual):**

| Item | Value |
|------|--------|
| Platform | Windows x64 |
| GDB | GNU GDB **17.1** |
| Compiler | MinGW-w64 GCC **15.2.0** |
| Integration | Manual attach and debugger commands only |

#### M0.1 — Suspended process creation

- `CreateProcessW` with **`CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT`** + **`PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE`** (same ConPTY pattern as `gdb_attach`).
- Parent retains inferior **process** handle, **primary-thread** handle, real **PID**, and ConPTY ownership.
- Initial verification: **`SUSPENSION_VERIFY=PASS`** (`STILL_ACTIVE`, `WAIT_TIMEOUT`, `SuspendThread` probe prev **≥ 1**).

#### M0.2 — GDB attachment and breakpoint

- GDB **`attach <pid>`**: **PASS**.
- **`break main`**: accepted at first application statement (`gdb_suspended_start_inferior.cpp` line **9**, `std::puts("APPLICATION_MAIN_ENTERED")`).

#### M0.3 — Explicit suspension release

After attach + `break main` (GDB at prompt, **no** `continue` yet), parent called **`ResumeThread(primaryThreadHandle)`** once:

| Observation | Value |
|-------------|--------|
| `RESUME_THREAD` | `OK` |
| `RESUME_THREAD_PREV_COUNT` | **1** |
| `SUSPENSION_RELEASE` | `ORIGINAL_CREATE_SUSPENDED_LIKELY_RELEASED` |
| `POST_RESUME_PROCESS_ALIVE` | yes (`exit_code=259`) |

Supports release of the original **`CREATE_SUSPENDED`** suspension in the tested configuration. **Does not** prove identical suspend-count behavior on all Windows/GDB builds.

#### M0.4 — Debugger stops (observed manual sequence)

1. First GDB **`continue`**: **`Thread 1 received signal SIGTRAP, Trace/breakpoint trap`** — unresolved runtime address; **not** the user `main` breakpoint. **Exact cause unverified** (do not classify definitively as loader trap).
2. Second GDB **`continue`**: **`Thread 1 hit Breakpoint 1, main () at ... line 9`** — **direct user-observed evidence** of stop **before** the first application statement executes.

**Windows GDB startup breakpoint (standalone):** **MANUAL RUNTIME PASS**.

**Observed success order (experiment only):** create suspended → PID → attach → `break main` → **`ResumeThread`** → continue → handle **SIGTRAP** → continue → stop at **`main`** → continue → run to exit. Production must **interpret GDB stop reasons**, not replay a fixed continue count.

#### M0.5 — ConPTY output and termination (end-to-end)

After continue from `main`, updated parent (post-exit output drain) reported:

- `APPLICATION_MAIN_ENTERED`
- `INFERIOR_PROCESS_EXIT_OBSERVED=1` / `exit_code=7`
- `POST_EXIT_OUTPUT_DRAIN_MS=5000` (proof-only bounded drain; **not** a production delay)
- `APPLICATION_MAIN_COMPLETED`
- `POST_EXIT_CONPTY_SAW_COMPLETED=yes`
- `INFERIOR_EXIT_CODE=7`, `CONPTY_SAW_ENTERED=yes`, `CONPTY_SAW_COMPLETED=yes`
- `RESULT=PASS_PENDING_USER_CONFIRMATION`

User-supplied GDB transcript confirms breakpoint-at-`main` hit. **Together:** **M0 standalone end-to-end manual runtime PASS.**

**Output-drain lesson:** process **exit observed** and final ConPTY **bytes delivered** are **separate** events; the proof initially failed to recognize `APPLICATION_MAIN_COMPLETED` when the reader stopped immediately after `WaitForSingleObject` (historical — corrected in proof sources). **Production requirement:** correct **output-drain / teardown ordering** and generation safety — **no** mandatory multi-second sleeps.

#### M0 — Historical experiments (engineering record; not active blockers)

| Attempt | Result |
|---------|--------|
| **1** — attach + `break main`, **`continue` only** (no `ResumeThread`) | Did not reach `main`; no app output; parent timeout; `TerminateProcess(3)` → GDB exit **03** |
| **2** — + one **`ResumeThread`** (prev **1**) | Startup **PASS** at `main`; final marker missed until post-exit drain fix |
| **3** — + bounded post-exit reader drain | **Full M0 PASS** (table M0.5) |

**M0 gate for M1+:** **satisfied.** Production integration remains **out of scope** for M0.

### M1 — Windows debug session coordination

**Objective:** Windows Program Console **debug-session reservation**, activation, abort, and teardown — **lifecycle boundary only**.

**Scope:**

- Implement **`BeginDebugSession`** on Windows (mirror macOS coordinator flags: `isDebug`, generation) **without** launching an inferior.
- **`ActivateDebugSession`**, **`AbortDebugSession`**, **`EndDebugSession`** on Windows (idempotent, M5C lessons).
- Program Console panel activation / generation hooks (`g_winCurrentGeneration`, `g_winActive`).
- **Does not** call `CreateAndLaunch`, **does not** start GDB, **does not** change `gdb_driver` or `DebuggerGDB`.

**Allowed:** `programconsole.cpp` (+ minimal internal hooks if already used for Run on Windows).

**Forbidden:** `debuggergdb.cpp`, `gdb_driver.cpp`, `compilergcc`, ConPTY redesign, macOS behavior changes.

**Acceptance (bounded — not GDB):**

- Windows targets build/link.
- `BeginDebugSession` → reserved state; `Abort` → **IDLE**; repeated `Begin`/`End` safe.
- **No child process** created in M1.
- No stale panel generation after `End`/`Abort`.
- Program Console **Run** unchanged (smoke).
- Verification via existing SDK/proof consumer **or** narrow test hook — **not** a hidden IDE menu solely for M1.

**Completion:** implementation + bounded lifecycle verification — **not** debugger functionality.

---

### M2 — Suspended inferior launch and PID handshake

**Objective:** Launch **one** console inferior inside ConPTY under **`CREATE_SUSPENDED`** (M0-validated); expose PID and controlled suspension release.

**Scope:**

- Extend **`conpty_session_win`** / **`TerminalSession`** with **Debug-only** suspended launch (explicit flag or separate entry point — **not** default for Run).
- Retain process + primary-thread handles inside **TerminalSession** (do not export raw `HANDLE` in public cross-platform API unless unavoidable — prefer `ProgramConsole` debug-only facade).
- **Real child PID** (replace placeholder `1` on Debug path only).
- **One-shot** suspension release: idempotent guard against double release; safe on exited child.
- M0 observed `ResumeThread` prev **1** — report actual prev; do not assume all configs return **1**.
- Deterministic **`Close`** / abort: suspended child never orphaned.

**Preserve Run:** existing unsuspended `CreateAndLaunch` path unchanged (`SendInput`, `Resize`, `WaitForExit`, `Close` semantics for Run).

**Not in M2:** GDB attach, `DebuggerGDB` changes.

**Failure matrix (must handle):** ConPTY fail; `CreateProcessW` fail; missing exe; bad cwd; PID fail; release fail; abort before release; close while suspended; repeated session create.

**Acceptance (runtime required — not build-only):**

- Suspended child created; PID valid; **no application output** before release.
- Release → child runs → normal exit observable.
- Abort before release terminates child; `Close` cleans up.
- Run regression smoke PASS.
- Bounded SDK proof or `gdb_suspended_start`-style consumer — **no GDB in M2**.

---

### M3 — DebuggerGDB Windows Program Console routing (integration checkpoint)

**Objective:** Select Windows Program Console Debug path only when **`console debuggee && ProgramConsole::PreferProgramConsole()`**.

**Gate preserves:**

- `terminal_app` / unset preference → **existing** external-console Windows Debug.
- GUI (non-console) targets → unchanged.
- macOS → existing `#ifndef __WXMSW__` path only.
- CDB → unchanged.

**Scope:**

- Wire **`BeginDebugSession`** → M2 suspended launch → **actual PID** to driver boundary.
- Set **`m_programConsoleDebug`**; activate session; Windows **`NotifyDebugConsoleFinished` / `KillConsole` → `EndDebugSession`** (mirror macOS).
- **Do not** complete automated GDB startup (that is **M4**).
- **Do not** allow application code to run before M4 establishes debugger control — if routing cannot stop safely, **keep path disabled** for ordinary users.

**Not in M3:** Full attach sequencing, `set new-console` suppression (M4), Step Into parity (M4/M5).

**Acceptance:**

- Routing conditions correct in source + manual smoke.
- New path does not allocate external console for inferior I/O.
- Inferior launched **suspended**; real PID plumbed to integration point.
- Failure aborts session without orphan.
- External-console fallback manual regression.

**Completion:** integration checkpoint — **not** source-level debugging acceptance.

---

### M4 — GDB attach and startup control

**Objective:** Automate M0 startup through existing **`DebuggerGDB` / `GDB_driver`** (MI queue, not a parallel engine).

**Required behavior:**

- **`attach <pid>`** after `Prepare` **without** `set new-console on`; skip **`AllocConsole`** when `m_programConsoleDebug`.
- Install entry / user breakpoints via existing **`ApplyBreakpoints`** + **`GDB_driver::Start(breakOnEntry)`** semantics adapted for **attach** (reuse `start`/`tbreak`/pending-BP machinery where applicable — **do not duplicate** without demonstrated gap).
- Release Windows suspension **after** attach + breakpoint staging (M0: session-owned **`ResumeThread`**).
- **Interpret stop reasons:** intermediate **SIGTRAP** (M0 observed one; cause **unverified**) vs user breakpoints vs entry — **no** blind two-`continue` script.
- Cold-start **Step Into** reaches intended initial stop; **Continue** / **Stop** / inferior exit teardown work; I/O remains on ConPTY panel.

**Inspect and document in implementation task:** ordering among `Prepare`, `Attach`, `ApplyBreakpoints`, suspension release, and first continue — based on **`gdb_driver.cpp`** / **`debuggergdb.cpp`** capabilities.

**Acceptance (production DebuggerGDB — M0 does not substitute):**

- Attach, entry control, stop at intended source location, Step Into, Continue, pane I/O, normal exit + explicit Stop cleanup.

---

### M5 — Project and standalone parity

**Objective:** Single Windows Program Console Debug integration for both entry paths.

| Path | Inputs |
|------|--------|
| **Project** | `ttConsoleOnly` / `GetUseConsoleRunner()`; target cwd/args |
| **Standalone** | `DebuggeeDescription.isConsole` (v2.1) |

Preserve build-before-debug, breakpoint persistence, debugger config, external-console fallback.

**Forbidden:** separate Windows debugger engines per path.

**Acceptance:** project console Debug; standalone console Debug; GUI unchanged; `terminal_app` Debug unchanged.

---

### M6 — Windows production runtime acceptance

**Use IDE Debug entry points only** — M0 standalone proof does **not** substitute for M6 (M0 remains feasibility history only).

**Evidence calibration:** Results below are **manual runtime observations** from the **production IDE** on Windows (user-verified). **Not claimed:** automated test coverage, exhaustive debugger matrix, leak freedom under extended stress, certification of all Windows/GDB versions, or verification of every failure path.

#### M6 — User-observed runtime results

| ID | Case | Result | Notes |
|----|------|--------|--------|
| A | Project console, `program_console` | **PASS** | User-verified |
| B | Standalone console | **PASS** | User-verified |
| C | Cold-start Step Into | **PASS** | Standalone console program |
| D | Break at `main` / entry | **PASS** | User-verified |
| E | User breakpoint beyond `main` | **PASS** | User-verified |
| F | Continue, stepping, watches, call stack | **PASS** | Step Into, Next Line, Continue, Watches, Call Stack exercised; not every stack-navigation operation individually tested |
| F (detail) | Call Stack nested frames | **PASS** | Stopped in `nod(a=1, b=1)` at source line 6; Frame 0: `nod(a=1, b=1), line 6`; Frame 1: `main(), line 67` — confirms basic nested unwinding and source display |
| G | Inferior stdin/stdout | **PASS** | `cin` / `cout` via integrated Program Console pane |
| H | Normal inferior exit | **PASS** | Normal termination; final output delivery confirmed |
| I | Explicit debugger Stop | **PASS** | User interrupted debugging successfully |
| J | Stop during startup | **NOT INDIVIDUALLY TESTED** | User stopped active debugging; did **not** deliberately interrupt the narrow startup handshake before first debugger stop |
| K | Attach failure recovery | **NOT INDIVIDUALLY TESTED** | No deliberate attach-failure injection in production IDE |
| L | Repeated Debug sessions | **PASS** | User-verified |
| M | Run after Debug / Debug after Run | **PASS** | User-verified |
| N | `terminal_app` / external-console Debug | **PASS** | Ordinary Windows Debug behavior preserved |
| O | GUI-target Debug | **PASS** | No forced Program Console routing |
| P | IDE shutdown during Debug | **PASS** | User closed IDE during active session without observed problems |
| Q | macOS Program Console Debug | **PENDING MACOS REGRESSION VERIFICATION** | Explicitly deferred; do not claim cross-platform acceptance |

**Additional regression smoke (user-observed):** ordinary **Build** PASS; ordinary **Run** PASS; Windows Program Console **Run** remains functional.

**Output-drain:** normal exit path observed with final output (M0 lesson addressed in implementation); no claim of exhaustive drain stress.

**Release decision (principal Windows acceptance):** Remaining unverified Windows failure-injection cases (J, K) are **accepted residual verification limitations** for the principal acceptance decision. Mac regression (Q) remains **deferred** release-validation activity.

**M6 status:** **PRINCIPAL WINDOWS RUNTIME ACCEPTANCE PASS.**

---

### M7 — Plan bookkeeping and release mapping

**Status:** **COMPLETE — PLAN BOOKKEEPING AND RELEASE MAPPING.**

- [versioning_plan.md](versioning_plan.md) updated with **v4.5** release identity and v2.0.2 technical-plan link.
- [versioning_plan_v4_5.md](versioning_plan_v4_5.md) created as **short release-mapping** document (not a duplicate technical plan).
- v2.0.2 remains the **authoritative** architecture, M0–M6 evidence, and implementation history.
- **Release version:** functionality developed as **v2.0.2** ships under Code::Blocks version **v4.5** (monotonic versioning). **Publication** (tag, installer, GitHub release) **pending** until explicitly performed.
- v2.0.1 M8–M10 production Debug items superseded by v2.0.2 M1–M6 completion.

---

## Risk and verification status (post M6)

### Resolved (principal Windows acceptance)

- Windows Program Console **Debug** routing; suspended inferior startup; GDB **attach**; entry breakpoints; cold-start **Step Into**; basic debugger interaction (continue, step, watches, stack); console **stdin/stdout**; normal completion; explicit **Stop**; repeated sessions; Run↔Debug coexistence; external-console fallback; GUI-target regression.

### Not individually verified

- **Stop during debugger startup** (J) — narrow handshake window before first stop.
- **GDB attach failure recovery** (K) — no deliberate failure injection.

### Deferred

- **macOS Program Console Debug regression** (Q).

### Residual engineering notes (not active blockers)

- M0 does not certify all GDB/OS builds (e.g. tested MinGW/GDB combinations vs others).
- Run path may still report placeholder PID **`1`**; Debug attach path uses real PID — do not conflate.
- Windows Program Console focus policies unchanged from v2.0.1 minimum.

**Not claimed:** automated test suite, leak-free long-running stress, or published v4.5 distribution artifact.

---

## Relationship to other versions

| Version | Relationship |
|---------|----------------|
| **v2.0.1** | Supplies ConPTY Run + proof; M8 Strategy B PASS; production Debug delivered via v2.0.2 → **released as v4.5**. |
| **v2.1** | Standalone debuggee path works with Windows Program Console for console executables (M5/M6 verified). |
| **v4.4.1** | Independent Serial Monitor ConPTY; do not merge debuggee lifecycle. |
| **v4.5** | **Release identity** for v2.0.2 Windows Program Console Debug — see [versioning_plan_v4_5.md](versioning_plan_v4_5.md). |

---

## Explicit completion condition (v2.0.2)

**SATISFIED** for Windows principal acceptance: **M0–M6** complete; Program Console preference routes **Debug** I/O through the pane for **project and standalone console** programs; **external-console Debug** preserved; GUI targets unchanged on Windows. **macOS regression** explicitly **deferred** (Q).

**Release mapping:** development tracked as **v2.0.2**; **Code::Blocks release version v4.5** assigned — **publication pending**. This document stays the **technical and historical record**; do not treat v2.0.2 as a separately published product version.