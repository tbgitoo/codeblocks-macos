# M1 — Windows debug session coordinator (bounded lifecycle)

Validates `ProgramConsole::RunCoordinatorLifecycleSelfTest()` in the SDK (no inferior, no GDB).

## Prerequisites

Build **CodeBlocks wx33_64** so `codeblocks.dll` includes the M1 coordinator changes.

## Run (inside a built Code::Blocks session)

From a debugger or a tiny plugin hook, call:

```cpp
#include "programconsole_internal.h"
const int rc = ProgramConsole::RunCoordinatorLifecycleSelfTest();
// rc == 0  → PASS
```

Coordinator state between steps:

```cpp
ProgramConsole::SessionCoordinatorState st;
ProgramConsole::QuerySessionCoordinatorState(st);
```

## Expected

- `RunCoordinatorLifecycleSelfTest()` returns **0**
- No ConPTY child is launched (`WaitForExit` / `SendPanelInput` stay inactive until M2+ `LaunchOnPty`)

Non-zero return codes are stable failure buckets defined in `programconsole.cpp` (`RunCoordinatorLifecycleSelfTest`).