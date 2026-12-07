# Sequential ConPTY console-mode persistence proof

Standalone experiment (not linked to Code::Blocks). Tests whether
`ENABLE_ECHO_INPUT` cleared by a **temporary** setup child remains effective
for a **second** child on the **same** `HPCON`.

## Build

```bat
cd /d D:\Users\thoma\Documents\git\codeblocks-macos\src\tools\ConPtyProof\sequential_mode_persist
build.bat
```

## Run (interactive CMD)

```bat
cd /d D:\Users\thoma\Documents\git\codeblocks-macos\src\tools\ConPtyProof\sequential_mode_persist
sequential_mode_parent.exe
```

Exit code `0` and stdout `sequential_mode_persist: PASS` when all criteria hold.

Artifacts (same directory):

- `sequential_mode_persist_report.txt`
- `sequential_mode_persist_raw.bin`