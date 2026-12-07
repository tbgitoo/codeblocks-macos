# Code::Blocks v2.0.2 — Windows Program Console Debug

Detail plan for this version. Overview: [versioning_plan.md](versioning_plan.md).

**Depends on:** v2.0.1 Windows Program Console **Run** path (ConPTY transport, preference routing, M5C lifecycle). v2.1 standalone Debug (same `DebuggerGDB::Debug()` entry for project and single-file). macOS Program Console Debug remains the behavioral reference; **do not regress macOS**.

**Status:** PLANNING / **IN PROGRESS** — not released. **M0** standalone feasibility **complete**; **M1–M6** implementation **pending**.

**Goal:** When Environment → **Program Console** is selected on Windows, **Debug** (and cold-start **Step Into**) for **console** programs must use the **Program Console** pane for inferior stdin/stdout, same product intent as macOS. **Run** already respects this preference; **Debug today does not** and still forces an external / GDB-owned console (`set new-console on`).

---

## Problem statement (current tree — verified)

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

**User-visible symptom:** Program Console selected in settings, Run uses the pane, **Debug opens an external console** (or GDB `new-console` window) instead.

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

1. **`BeginDebugSession` on Windows** allocates a **Program Console ConPTY session** (reuse Windows Run transport / coordinator flags: `g_coord.isDebug`, no macOS slave path string).
2. **Launch the debuggee inside that ConPTY** with **`CREATE_SUSPENDED`** (M0-validated) and working directory/args; narrow session API for **real PID** + primary-thread resume hook.
3. **Obtain a real inferior PID** (today Windows `LaunchOnPty` returns placeholder `1`; Debug **requires** a real PID for attach). Narrow extension to **`TerminalSession` or ProgramConsole** is expected (v2.0.1 M8 item C).
4. **Queue GDB commands** in **`DebuggerGDB`** for Windows Program Console mode:
   - **Do not** queue `set new-console on`.
   - **`attach <pid>`** (and existing breakpoint / `Start(breakOnEntry)` sequencing adapted so entry breakpoints work).
5. **Program Console panel** continues to receive ConPTY reader output; **Send** path writes to ConPTY input (already wired for Windows Run).
6. **Teardown:** `EndDebugSession` when debugger reports inferior exit / user stops debug (mirror existing `m_programConsoleDebug` paths on macOS).

**Rejected for v2.0.2 (carry forward from v2.0.1):** macOS-style `tty` path; unproven Strategy A (GDB launches directly into existing ConPTY without attach sequencing).

**Strategy B — standalone feasibility:** **PASS** (M0 manual runtime, proof `src/tools/ConPtyProof/gdb_suspended_start/`). **Production `DebuggerGDB` integration not started.**

**Windows startup (attach path — not macOS `run`/`start`):** launch inferior **`CREATE_SUSPENDED`** in ConPTY → real PID → GDB **`attach`** → **`break main`** → parent **`ResumeThread`** (primary handle) → GDB **`continue`** according to **actual stop reasons** (observed: intermediate **SIGTRAP**, then stop at **`main`** before first app statement) → continue to completion. **Do not** hard-code “exactly two `continue` commands” in production.

**Deferred (implementation, not M0 blockers):** whether one ConPTY child remains both debuggee and I/O surface in production (Run already matches).

---

## Control flow (target — Windows Program Console Debug)

```text
PreferProgramConsole() && console debuggee?
  yes → ProgramConsole::BeginDebugSession (Windows: ConPTY, no slave path)
      → ActivateDebugSession
      → launch inferior in ConPTY suspended (real PID; M0-validated)
      → GDB: prepare WITHOUT new-console
      → GDB: attach PID; breakpoints; release suspension; continue by stop reason
      → m_programConsoleDebug = true
  no  → existing Windows path (new-console / external console)
```

**Standalone file:** unchanged v2.1 hand-off into `DebuggerGDB::Debug` after rebuild; `m_StandaloneDebuggee.isConsole` must gate the Program Console branch the same way as project console targets.

**Project:** `ttConsoleOnly` / `GetUseConsoleRunner()` continues to define `isConsole` for `Prepare()`; Program Console branch should **also** require `PreferProgramConsole()` (mirror macOS condition order).

---

## Implementation map (expected touch points)

| Component | Change |
|-----------|--------|
| `src/sdk/programconsole.cpp` | Implement **`BeginDebugSession` / `EndDebugSession` / debug flags** on Windows; debug session ConPTY lifecycle; **real child PID** surface for attach. |
| `src/include/programconsole.h` | Only if a **minimal** PID or launch API is required (avoid public churn). |
| `src/sdk/conpty_session_win.cpp` | **Prefer no Arduino-only logic.** Optional **narrow** PID query if not exposed via ProgramConsole only. |
| `src/plugins/debuggergdb/debuggergdb.cpp` | Windows **`#else`** branch parallel to macOS Program Console block; set `m_programConsoleDebug`; **no** `AllocConsole` when Program Console debug.active. |
| `src/plugins/debuggergdb/gdb_driver.cpp` | Suppress **`set new-console on`** when driver knows Program Console debug (new flag or debugger state). |
| `src/src/programconsolepanel.cpp` | Likely **no** change (Windows Send/output already bound). Verify debug banners (`AnnounceDebugStopped`, focus policies). |
| `src/src/environmentsettingsdlg.cpp` | Stage 3 (optional): enable Debug focus combo on Windows after Debug works. |

**Forbidden:** generic ConPTY redesign; macOS `PtySession` changes; CompilerGCC Run routing changes except shared preference reads.

### Production ownership (Windows Program Console Debug)

| Component | Owns |
|-----------|------|
| **TerminalSession** | Inferior process + ConPTY handles (CB launch path) |
| **ProgramConsole** | Debug session + `TerminalSession` coordinator |
| **DebuggerGDB** | GDB process, breakpoints, debugger state (attach/control — **not** a second inferior owner) |
| **ProgramConsolePanel** | Display + keyboard input to ConPTY |

GDB **attach** must not introduce a competing inferior-lifetime owner.

### Required production startup handshake (M1–M4 — not implemented)

When `PreferProgramConsole()` and console debuggee:

1. Launch inferior in ConPTY under controlled startup (**`CREATE_SUSPENDED`** or equivalent — per M0 evidence).
2. Expose **actual inferior PID** to `DebuggerGDB`.
3. **Attach** GDB before application execution; install entry / user breakpoints per existing machinery.
4. **Release original Windows suspension** safely (primary-thread handle retained by session — M0: one **`ResumeThread`** when prev count **1**).
5. Advance execution by **classifying actual GDB stops** (e.g. **SIGTRAP** vs `main` breakpoint) — **not** a fixed continue script.
6. Preserve **cold-start Step Into**, user breakpoints, and external-console fallback.

### Output-drain and teardown (M1+ — not implemented)

On normal inferior exit:

- Do **not** assume process exit implies all ConPTY output has been delivered.
- Drain or complete reader delivery **before** discarding pending output / invalidating UI generation.
- Distinguish: process exit → final output → `TerminalSession` teardown → Program Console generation guards.
- **No** arbitrary production delays (M0’s 5000 ms is proof-only).

### macOS (unchanged)

macOS Program Console Debug keeps: PTY slave path, **GDB-owned** `run`/`start`, existing entry-breakpoint / `Start(breakOnEntry)` machinery, and current `DebuggerGDB` lifecycle. **Do not regress.** Windows attach+suspend sequence is **not** identical to macOS.

---

## Milestones (summary)

| Milestone | Status |
|-----------|--------|
| **M0** — Windows GDB/ConPTY suspended-start feasibility (standalone) | **COMPLETE** — manual runtime **PASS** |
| **M1** — Windows debug session transport | **PENDING** |
| **M2** — Inferior PID handshake | **PENDING** |
| **M3** — DebuggerGDB Windows Program Console branch | **PENDING** |
| **M4** — GDB driver integration | **PENDING** |
| **M5** — Project / standalone parity | **PENDING** |
| **M6** — Windows runtime acceptance | **PENDING** |
| **M7** — Plan bookkeeping | **PENDING** |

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

### M1 — Windows debug session transport

- `BeginDebugSession` succeeds on Windows when `PreferProgramConsole()`.
- Allocates ConPTY + coordinator `isDebug` without clearing macOS-only assumptions in callers.
- `EndDebugSession` / `AbortDebugSession` deterministic (reuse Run teardown lessons / M5C).

### M2 — Inferior PID handshake

- After launching debuggee in ConPTY, Code::Blocks exposes **stable inferior PID** to DebuggerGDB.
- Document failure modes (launch fail → abort debug session, no attach).

### M3 — DebuggerGDB Windows Program Console branch

- Mirror macOS structure under `#ifdef __WXMSW__` (or unified `if (PreferProgramConsole())`).
- `m_programConsoleDebug` lifecycle matches macOS (stop/finish/announce).

### M4 — GDB driver coupling

- **Omit** `set new-console on` for Program Console debug.
- Attach-based start path; preserve existing Windows **Break** / `DebugBreakProcess` behavior where possible.

### M5 — Project + standalone parity

- Console **project** target debug.
- v2.1 **standalone** console `.cpp` debug.
- Non-console / GUI targets unchanged.

### M6 — Runtime acceptance (Windows)

Manual matrix (minimum):

| Case | Expected |
|------|----------|
| A. Project console, `program_console` | Debug; I/O in pane; breakpoints; continue; exit |
| B. Standalone console file | Same |
| C. Preference `terminal_app` | External / legacy console debug (regression) |
| D. Run after Debug / Debug after Run | No stale ConPTY / no orphan inferior |
| E. Stop debugging / IDE shutdown | `EndDebugSession`; no hang |
| F. Program Console **Run** | Unchanged (smoke) |

Record IDE/runtime gaps not covered by M0 (e.g. duplicate echo in early `gdb_attach` proof — not automatic fail unless reproduced in product).

### M7 — Plan bookkeeping

- Update [versioning_plan.md](versioning_plan.md) status when milestones complete.
- Cross-link v2.0.1 M8–M10 (Debug investigation → implementation superseded by v2.0.2).

---

## Open technical risks (from v2.0.1 + tree)

1. **Production attach sequencing:** M0 manual path **PASS** — risk shifts to **automated** GDB MI / `DebuggerGDB` stop-reason handling (intermediate **SIGTRAP** cause **unverified**; may vary by GDB/OS).
2. **Placeholder PID (`1`)** on Run must not leak into attach path.
3. **GDB MI ordering** with attach + user init commands + remote debugging flags.
4. **Interrupt path** currently prefers debuggee PID over `conhost.exe`; ConPTY-hosted inferior must remain the **break target** (related to `FindWindowsDebuggeePid`).
5. **stdin during breakpoint:** macOS defers input focus until inferior running; Windows focus policies still disabled in UI — acceptable for v2.0.2 minimum.
6. **ConPTY teardown vs output:** M0 proved exit/output ordering matters; production drain must not rely on fixed sleeps.
7. **Version variance:** M0 does not certify all Windows builds or GDB versions behave like GDB 17.1 + tested MinGW setup.

**Not claimed:** full debugger lifecycle acceptance, leak-free repeated sessions, MI automation verified, or v2.0.2 release readiness.

---

## Relationship to other versions

| Version | Relationship |
|---------|----------------|
| **v2.0.1** | Supplies ConPTY Run + proof; M8 Strategy B PASS; defers production Debug to v2.0.2. |
| **v2.1** | Standalone debuggee path must work with Windows Program Console when console exe. |
| **v4.4.1** | Independent Serial Monitor ConPTY; do not merge debuggee lifecycle. |

---

## Explicit completion condition (v2.0.2)

**DONE** when **M1–M6** pass on Windows wx33_64 with user acceptance (M0 standalone feasibility **already recorded**): Program Console preference routes **Debug** I/O through the pane for **project and standalone console** programs, with **external-console Debug** still working when preference demands it, and **no macOS Debug regression**.