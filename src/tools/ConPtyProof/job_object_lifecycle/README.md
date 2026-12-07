# Job Object lifecycle proof (disposable)

Bounded experiment for `plans/versioning_plan_v4_4_1.md`: verify that a **private helper** (direct ConPTY child) can own a grandchild via a Job Object with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`, such that `TerminateProcess(helper)` (mirroring `TerminalSession::Close()`) ends the grandchild without orphans.

**Not** production code. **No** Arduino hardware, **no** serial ports, **no** IDE integration.

## Hierarchy

```
job_object_parent.exe (ConPTY host)
  └── job_object_helper.exe (--with-job | --no-job)
        └── cb_job_object_grandchild.exe
```

## Build (MinGW-w64)

```bat
cd /d D:\Users\thoma\Documents\git\codeblocks-macos\src\tools\ConPtyProof\job_object_lifecycle
build.bat
```

## Run (manual — one command)

From this directory after a successful build:

```bat
job_object_parent.exe
```

No keyboard input required. Exits automatically.

## Outcomes

| Console line | Meaning |
|----------------|---------|
| `RESULT: PASS` | Job test + control both succeeded (exit 0) |
| `RESULT: PARTIAL PASS` | Job test passed; control inconclusive (exit 10) |
| `RESULT: FAIL` | Job assignment or child-survival-after-kill failed (exit 11) |
| `RESULT: INCONCLUSIVE` | Unexpected state (exit 12) |

Writes `job_object_lifecycle_report.txt` beside the executables.

## Control test

`--no-job` launches the same grandchild **without** job assignment. After forcibly terminating the helper, the parent expects the grandchild to **remain alive** briefly, then reaps it explicitly. This bounds the claim that both processes exiting is due to the Job Object, not merely parent death.