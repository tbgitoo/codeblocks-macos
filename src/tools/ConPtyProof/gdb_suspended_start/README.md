# gdb_suspended_start — suspended ConPTY + ResumeThread + manual GDB

Bounded feasibility experiment for **v2.0.2** Strategy B startup: launch a short-lived inferior in ConPTY with `CREATE_SUSPENDED`, attach GDB, install `break main`, **release the original suspension once with `ResumeThread`**, then `continue` and observe a stop at `main`.

Reuses the ConPTY pattern from `../gdb_attach/gdb_attach_parent.cpp`. Does **not** modify Code::Blocks.

## Hypothesis under test

`CREATE_SUSPENDED` leaves the primary thread with suspend count **1**. GDB `attach` + `continue` alone may not release that suspension. After attach and `break main`, the parent calls **`ResumeThread` exactly once** on the retained primary-thread handle, then you run GDB `continue`.

## Built artifacts

| File | Role |
|------|------|
| `gdb_suspended_start_parent.exe` | ConPTY host, suspended launch, one `ResumeThread`, checkpoints |
| `gdb_suspended_start_inferior.exe` | Short-lived debuggee (`-g -O0`), returns **7** |

## Build

```bat
build.bat
```

Toolchain example: `D:\msys64\mingw64\bin\g++.exe`, GDB **17.1** at `D:\msys64\mingw64\bin\gdb.exe`.

## Runtime status

**M0 startup:** manual **PASS** (GDB stop at `main` with `ResumeThread` + documented continue sequence).  
**End-to-end ConPTY:** one run showed `APPLICATION_MAIN_COMPLETED` not recognized — see **Output drain** below; rebuild and optional retest after fix.

## Output drain (proof defect fix)

After the inferior process exits, the parent waits up to **5 s** with the reader still running before stopping it, so `APPLICATION_MAIN_COMPLETED` can arrive on the ConPTY pipe (process exit ≠ all bytes delivered). Look for `POST_EXIT_CONPTY_SAW_COMPLETED=yes` in the log.

## Manual test procedure

### Window 1 — parent

```bat
cd /d D:\Users\thoma\Documents\git\codeblocks-macos\src\tools\ConPtyProof\gdb_suspended_start
gdb_suspended_start_parent.exe
```

Record `GDB_SUSPENDED_START_INFERIOR_PID` and confirm `SUSPENSION_VERIFY=PASS`.

### Window 2 — GDB

```bat
cd /d D:\Users\thoma\Documents\git\codeblocks-macos\src\tools\ConPtyProof\gdb_suspended_start
D:\msys64\mingw64\bin\gdb.exe -q gdb_suspended_start_inferior.exe
```

```text
attach <pid>
break main
```

**Do not** `continue` yet.

### Window 1 — first Enter (resume suspension)

When attach and `break main` are done and GDB is at its prompt:

Press **Enter** once.

The parent will log:

- `RESUME_THREAD=OK`
- `RESUME_THREAD_PREV_COUNT=<n>` (expected **1** for original `CREATE_SUSPENDED`)
- `SUSPENSION_RELEASE=...`

If `RESUME_THREAD=FAIL`, stop the test (do not issue GDB `continue`).

### Window 2 — first continue

```text
continue
```

**PASS requires** GDB to print something like:

```text
Breakpoint 1, main () at gdb_suspended_start_inferior.cpp:...
```

Do **not** treat success if you only see `Thread ... exited` or inferior exit without that breakpoint line.

ConPTY (window 1) must still **not** show `APPLICATION_MAIN_ENTERED` before that stop.

### Window 1 — second Enter (user-reported breakpoint only)

Press Enter **only if** GDB actually stopped at `main` with the breakpoint hit line above.

The parent prints `CHECKPOINT_AT_MAIN=USER_REPORTED` — **not** a verified GDB hit. The parent only confirms no premature ConPTY marker.

If GDB did **not** stop at `main`, do **not** press Enter; let the phase timeout/cleanup run. Do **not** call `ResumeThread` again.

### Window 2 — second continue

```text
continue
```

Expect on window 1 (ConPTY pipe):

```text
APPLICATION_MAIN_ENTERED
APPLICATION_MAIN_COMPLETED
INFERIOR_EXIT_CODE=7
```

## Interpreting results

| Outcome | Meaning |
|---------|---------|
| `RESUME_THREAD_PREV_COUNT=1` + GDB `Breakpoint 1, main` + exit 7 | Strong candidate for full runtime PASS (keep GDB transcript) |
| Resume OK but no GDB stop at `main` | `SUSPENSION RELEASE: PASS` / `GDB STARTUP BREAKPOINT: FAIL` — do not accept Strategy B yet |
| `RESUME_THREAD=FAIL` | Report `phase=resume_thread`; no further resume attempts |

Full **PASS** still requires your GDB transcript showing the breakpoint hit before `APPLICATION_MAIN_ENTERED`.

## Failure cleanup

1. GDB: `detach` or `quit` if attached.
2. Let the parent timeout path run, or close window 1.
3. On timeout the parent may `TerminateProcess(..., 3)` — GDB may show exit code **03**; that is not normal app completion.

## Timeouts (parent)

| Phase | ms |
|-------|-----|
| Attach checkpoint | 300000 |
| At-main (user Enter after GDB continue) | 300000 |
| Inferior exit after second continue | 60000 |

## Record results

Optional `gdb_suspended_start_report.txt`: GDB version, full GDB transcript, parent stdout, verdict.