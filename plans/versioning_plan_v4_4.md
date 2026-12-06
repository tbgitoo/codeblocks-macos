# Code::Blocks v4.4 - Arduino wizard and Arduino CLI integration

## Status

Code::Blocks v4.4 Arduino integration is FEATURE COMPLETE.

The principal Arduino workflows are PRINCIPAL RUNTIME ACCEPTANCE COMPLETE on both
Windows and Apple Silicon macOS (manually runtime-verified).

RELEASE-CANDIDATE READY.

NOT YET RELEASED.

Serial Monitor functionality remains deferred to v4.4.1.

Implemented and runtime-verified:

- Generic `AllowBuildWithoutSources` project property, persistence, scripting bindings, and focused regression tests.
- Minimal `arduino-cli` compiler profile with executable validity and GCC-style diagnostic parsing.
- Commands-only Arduino Build/Clean/Rebuild path on Windows and Apple Silicon macOS.
- Project-local Arduino library resolution through `--libraries libraries`.
- Wizard-generated `.ino`, `.cbp`, `sketch.yaml`, and empty `libraries/` directory.
- macOS wizard installation fixes:
  - `src/plugins/scriptedwizard/resources/arduino/Makefile` added to `configure.ac` generation.
  - `IO.CreateDirectory(libs_dir, 0755)` corrected to match the scripting API.
- Historical M1 upload proof to a physical Arduino Mega, including artifact reuse and runtime firmware execution.
- M4 wizard pages implemented and runtime-verified on Apple Silicon macOS:
  - Arduino CLI toolchain page detects/configures `arduino-cli` and blocks forward navigation until available.
  - AVR core page detects `arduino:avr` (accepts already-installed as-is) and supports the missing-core detection + explicit reinstall path.
  - Wizard ordering: Toolchain -> AVR core -> Connected board -> Compiler.
- M5 creation-time connected-board discovery + FQBN selection implemented and runtime-verified on Apple Silicon macOS:
  - connected Mega recognized as `arduino:avr:mega` (port displayed as `/dev/cu.usbmodem2101` for creation-time discovery/display);
  - disconnected/no-board fallback verified: `arduino:avr:uno` (wizard allowed project creation and Build without a connected board);
  - port address is treated as transient discovery/display information and is not persisted into `sketch.yaml`.
- Runner Step 1 (generic Runner SDK interface + generic Runner registry):
  - `cbRunner` / `cbRunnerId` / `cbRunnerRunResult` contract implemented in the SDK;
  - `cbRunnerId` is stable as non-empty namespaced `wxString` (invalid = empty);
  - `RunnerManager` supports registration/unregistration and accepting-discovery (0..N);
  - duplicate stable identity and duplicate runner object pointer registrations are rejected;
  - registry resolution is safe for empty IDs and after unregistration (returns nullptr);
  - shutdown ordering is safe: plugin unload/release happens before `RunnerManager::Free()`;
  - verified via a focused C++ self-test that exercises registration, resolution, duplicate rejection, unregister/stale resolution, and null-accepting query safety;
  - user manual smoke regression (broader build + Code::Blocks start/exit) did not show RunnerManager startup/shutdown assertions or crashes and conventional project behavior appeared unaffected.
- Runner Step 2 (Direct PROJECT Run integration only):
  - `CompilerGCC` project-route Run queries `Manager::Get()->GetRunnerManager()` and selects exactly one accepting Runner deterministically;
  - accepted Runner dispatch invokes `Prepare(project, target, cbRunnerLog*)` exactly once and suppresses conventional host Run command queueing (prevents `OnRun()` → `DoRunQueue(...)`);
  - nullable virtual target `All` passes `target == nullptr` into `Prepare(...)` without preventing Runner ownership;
  - when `Prepare(...)` returns `Handled`, `CompilerGCC` dispatch invokes parameterless `Run()` once and does not fall back to conventional host execution;
  - zero-accepting projects preserve the existing conventional `ProjectHasDebuggeeSources(...)` refusal behavior and host Run construction;
  - verified by successful `compilergcc` build and broad repo build (`make -j2`) plus direct code-path inspection for suppression/no-fallback.

- Runner Step 3 (Runner-aware UI enablement):
  - implemented and build-verified; runtime-verified because a real zero-source Arduino project had Run enabled through the production Runner acceptance path.

- Runner Step 4 (Arduino Runner production handoff + direct-Run proof):
  - production `src/plugins/arduino/` plugin is loaded and registers/unregisters stable Runner identity `org.codeblocks.arduino.hardware`;
  - the real wizard-generated Arduino-managed `.cbp` `Extensions` marker is recognized via `ArduinoRunner::Accepts(project)`;
  - `CompilerGCC` direct Run selects the Arduino Runner and reaches the two-phase boundary:
    - `Prepare(project, target, cbRunnerLog*)` is called synchronously;
    - for virtual target `All`, `target == nullptr`;
    - `Prepare(...)` logs exactly one handoff message to the CompilerGCC Build log via the caller-provided `cbRunnerLog` adapter: `Arduino Runner: Physical Arduino`;
  - In this historical Step 4 direct-Run proof, `ArduinoRunner::Run()` is invoked after successful/Handled preparation, returns `cbRunnerRunResult::Handled`, and performs no hardware work yet; the actual upload execution (via `PipedProcess`) is implemented in Step 7B and its stdout/stderr + exit status presentation is implemented in Step 7C.
  - conventional host execution remains suppressed, and the runtime “no target” banner is not treated as proof that execution stopped at banner time.

- Runner Step 5 (configured `arduino-cli` executable resolver):
  - added a private, read-only resolver inside `src/plugins/arduino/` that mirrors `Compiler::IsValid()` Program C candidate order:
    - `<master>/bin/<programC>`;
    - `<master>/<programC>`;
    - then `<extra-path>/<programC>` in configured order
  - `ArduinoRunner::Prepare(...)` resolved the configured compiler ID `arduino-cli` and emitted the resolved absolute path to the CompilerGCC Build log via `cbRunnerLog`:
    - `Arduino CLI: /opt/homebrew/bin/arduino-cli`
    - Windows evidence (configured direct master layout on this machine): `Arduino CLI: C:\Users\thoma\.vscode\extensions\vscode-arduino.vscode-arduino-community-0.7.2-win32-x64\assets\platform\win32-x64\arduino-cli/arduino-cli.exe`
      - Note: this is runtime evidence for the configured direct-master-path case only; it is not a required installation path.
  - no `arduino-cli` process was started in Step 5 (filesystem checks only);
  - resolver failure maps to `cbRunnerRunResult::Unavailable` and suppresses `Run()` and any conventional host fallback;
 - Runner Step 6 (runtime Arduino board/FQBN/port resolver):
  - implemented inside `src/plugins/arduino/` and invoked from `ArduinoRunner::Prepare(...)`.
  - behavior includes:
    - read persistent `default_fqbn` from `sketch.yaml`;
    - run `arduino-cli board list --format json`;
    - parse discovered `matching_boards[].fqbn` and resolve compatible `detected_ports[].port.address` as transient runtime state;
    - mismatch hardware is not guessed or persisted back to `sketch.yaml` / `.cbp`.
  - Windows positive-path runtime proof (Mega configured, Mega connected) verified:
    - Real Arduino Mega was physically connected.
    - `sketch.yaml` contained `default_fqbn: arduino:avr:mega`.
    - `ArduinoRunner::Prepare(...)` resolved:
      - `Resolved Arduino board: COM3 - Arduino Mega or Mega 2560`
      - `Resolved Arduino board FQBN: arduino:avr:mega`
    - the configured Arduino CLI executable was resolved;
    - persistent project FQBN matched the discovered board;
    - the current COM3 port was resolved at runtime;
    - no persistent port configuration was required;
    - Code::Blocks remained responsive and quit normally afterward.
  - Windows negative-path runtime proof (Uno configured, Mega connected) verified:
    - `sketch.yaml default_fqbn: arduino:avr:uno`
    - runtime discovery produced `No detected Arduino board matches sketch.yaml default_fqbn.`
    - runner failure did not fall back to a conventional host path; Code::Blocks remained closable and quit normally after the failure path.
  - Conclusion: Step 6 is implemented and runtime-verified on Windows for both the matching-board and mismatching-board paths.
  - Upload execution is implemented in Step 7B (real PipedProcess upload) and Step 7C (plugin-owned stdout/stderr + exit status presentation in the dedicated Arduino Upload log).
 - Successful Upload log presentation is runtime-verified on Windows; stdout/stderr forwarding paths are code-inspected; actual failure-output runtime verification is intentionally deferred.
 
 - Steps 9 and 10 (Runner-owned Build-and-Run) are implemented and successfully verified on Windows and Apple Silicon macOS:
   - Runner selection occurs before the conventional zero-source refusal;
   - the build uses the existing async Build-and-Run continuation with stable Runner identity retention;
   - successful Build dispatches the selected Runner for Prepare()/Run() and performs Upload;
   - no conventional host fallback occurs after Runner ownership is selected;
   - Code::Blocks shutdown after the successful Build-and-Run workflow is runtime-verified.
 - Failure/cancellation and Runner-disappearance runtime verification remains a separate acceptance/regression activity.

 - Step 11 Cross-platform acceptance testing (principal workflows) is runtime-verified:
   - Build failure: reversible compilation error produced failed Build and no Arduino Upload (PASS);
   - Successful Build-and-Run: corrected error produced successful Build-and-Run and successful Upload (PASS);
   - Repeated Build-and-Run: repeated operations continued to work with no duplicate Upload and no stale continuation issue observed (PASS);
   - Build failure suppression message (macOS): the Arduino Upload log explicitly displayed `Build failed; upload to Arduino not performed.` (PASS);
   - Conventional non-Arduino regression: existing FLTK project continued working with no regression in Build-and-Run (PASS);
   - Application shutdown regression: Code::Blocks exited normally after the tested operations; prior `CurrentlyCompilingTarget` shutdown defect did not recur (PASS).
   (Untested edge cases remain: Build cancellation during pending Build-and-Run; Runner disappearance/unregistration during an asynchronous Build; application shutdown while an Arduino Upload is actively running.)

 - Generic Runner direct-Run lifecycle defect found and fixed (Windows runtime A/B):
  - minimal A/B: accepting inert Runner (`Accepts() == true`) caused closure failure (currently-compiling state stale) while refusal path (`Accepts() == false`) quit normally.
  - root cause:
    - `CompilerGCC::RunActiveProjectAfterPrepare(...)` set `CurrentlyCompilingTarget` before Runner dispatch in the target-exists path;
    - Runner-owned direct dispatch suppressed the conventional `DoRunQueue(...)` path that normally clears it;
    - cleanup was not performed on the Runner-owned exit, so `ProjectManager::CloseProject(...)` refused closure while `GetCurrentlyCompilingTarget()` stayed non-null.
  - generic fix:
    - `src/plugins/compilergcc/compilergcc.cpp` now clears `CurrentlyCompilingTarget` at the common Runner-owned direct-dispatch exit before returning;
    - cleanup applies regardless of Runner-owned `Prepare()/Run()` outcome once the Runner-owned path replaced conventional `DoRunQueue(...)`.
  - structural coverage vs runtime evidence:
    - structural coverage: the `CurrentlyCompilingTarget` cleanup applies to all Runner-owned exits from the target-exists direct-dispatch branch once that generic direct-dispatch path is used.
    - runtime evidence specifically covers:
      - the inert accepting Runner path (Prepare/Run both `Handled`);
      - the Step 6 matching-board success path (`default_fqbn: arduino:avr:mega` with a connected Mega) where Prepare resolved the compatible FQBN and COM3, and Code::Blocks remained responsive and quit normally afterward;
      - the Step 6 mismatching-board failure path (`default_fqbn: arduino:avr:uno` with a connected Mega) where the Runner refused to queue execution and Code::Blocks remained closable.
  - runtime verification:
    - the same accepting inert Runner now dispatches correctly and Code::Blocks quits normally;
    - restored production Arduino Step 5 Runner behavior also resolves the configured Arduino CLI correctly and Code::Blocks quits normally after Run;
    - the Step 6 matching-board success path continues to exit normally without a conventional fallback;
    - and the Step 6 mismatching-board refusal path continues to fail cleanly without a conventional fallback;
    - no Arduino-specific workaround was required.
  - record as the generic invariant:
    - when Runner-owned direct execution suppresses a conventional path that would normally restore temporary CompilerGCC/project execution state, Runner dispatch must perform the corresponding generic cleanup before returning.

Investigated (no code changes; control-flow validation only):

- Generic Runner control-flow investigated against the actual `CompilerGCC` implementation.
- The proposed generic seam remains viable:
  - direct Run, Build-and-Run post-build continuation, conventional host queueing paths, and UI enablement points were located;
  - build failure and cancellation suppression semantics were identified precisely for the existing continuation mechanism.
- No code was modified as part of this investigation.
- The implementation can proceed incrementally rather than as one large change.

Deferred to v4.4.1:
- Step 12B through Step 12H: standalone Serial Monitor functionality increments are deferred to v4.4.1.

The legacy Arduino wizard retired in v3.5 remains retired. The existing AVR GCC wizard and `avr-gcc` compiler profile remain unchanged.

## Architectural decision

v4.4 has separate responsibilities for BUILD (generic compilation) and RUN (runtime hardware execution delegation). The RUN portion is handled through a small generic Runner boundary, with the runtime hardware execution owned by the compiled runtime Arduino plugin at `src/plugins/arduino/`.

```text
Arduino project
    |
    +-- BUILD PATH
    |       Code::Blocks CompilerGCC custom-build machinery
    |           Build / Clean / Rebuild
    |           arduino-cli compile
    |           compiler diagnostic parsing
    |
    +-- RUN PATH
            Generic Runner seam
                |
                +-- Arduino Runner in src/plugins/arduino/
                        project recognition
                        board discovery
                        FQBN reconciliation
                        current port resolution
                        Run = upload existing artifact
                        later: physical board vs simulator choice
                        later: Serial Monitor and recording

Build and Run
    |
    +-- normal Build
            |
            +-- successful Build only
                    |
                    +-- Runner
                            |
                            +-- Arduino Run = upload artifact
```

### Runner decision (investigation result recorded)
The desired model “Build and Run == Build + upload (Runner-owned)” is supported through a small generic Runner seam.

- No persistent project option such as `allow_run_without_debuggee_sources` is added.
- The existing Arduino-managed project identity marker in `.cbp` `Extensions` remains the only persistent identity used for Arduino Runner recognition.
- If a Runner accepts the project, that Runner owns the Run portion of Run/Build-and-Run execution; Runner failure/refusal must never fall back to conventional host executable launch.

### 2. Generic Runner model

Runner is a generic Code::Blocks execution extension point.

Conceptually:

```text
Run / Build-and-Run request
  |
  +-- one or more registered Runners accept this project?
  |       |
  |       +-- yes -> select a Runner
  |       |          Runner owns this Run portion of Run/Build-and-Run execution
  |       |
  |       +-- no -> conventional Code::Blocks Run
  |
  +-- conventional Run remains unchanged when no Runner accepts
```

The first implementation using this interface is expected to be the Arduino hardware Runner.

Do not make Runner Arduino-specific; Arduino Runner recognition is just the first use case.

Runner is intentionally generic. It may later support other non-conventional execution models such as interpreters, emulators, simulators, remote execution, or similar project types (for example Logo). These examples are motivation only and are not v4.4 scope.

### 3. Runner is conceptually an abstract C++ interface/base class

Runner is intended as an abstract C++ base-class/interface contract with compulsory operations.

Ownership clarification:
- Runner itself is SDK infrastructure, not a plugin.
- The generic abstract Runner contract and the generic infrastructure required to register, unregister, discover, and resolve Runners belong to the Code::Blocks SDK/public interface area.
- Compiled Code::Blocks plugins implement concrete Runners and register them with the generic infrastructure.
- In v4.4, `src/plugins/arduino/` is a normal compiled plugin containing the concrete Arduino Runner, which registers/unregisters that Arduino Runner with the generic Runner infrastructure.

Conceptually:

```
SDK Runner contract (Code::Blocks SDK)
    ^
    |
    +-- Arduino Runner        -> `src/plugins/arduino/`
    |
    +-- future Runner         -> some future plugin
```

Only the Arduino Runner implementation is in v4.4 scope.

Step 1 established the following Runner SDK identifiers and locations:

- `cbRunner`
- `cbRunnerId = wxString`
- `cbRunnerRunResult`
- `RunnerManager`
- `Manager::GetRunnerManager()`

Step 4 established the additional Runner SDK identifier:

- `cbRunnerLog`

Exact C++ export declarations and file placement remain implementation details.

Conceptual contract shape:

```cpp
// Caller-owned synchronous execution-preparation logging sink.
class cbRunnerLog
{
public:
    virtual ~cbRunnerLog() = default;
    virtual void Log(const wxString& message) = 0;
};

// Generic Runner execution extension point implemented by compiled plugins.
class cbRunner
{
public:
    virtual ~cbRunner() = default;

    virtual cbRunnerId GetId() const = 0;
    virtual wxString GetName() const = 0;
    virtual bool Accepts(const cbProject* project) const = 0;

    // Synchronous preparation/hand-off stage.
    // log may be nullptr and must not be retained beyond Prepare() return.
    virtual cbRunnerRunResult Prepare(cbProject* project,
                                       ProjectBuildTarget* target,
                                       cbRunnerLog* log) = 0;

    // Execution phase; may start asynchronous work.
    // Run receives no borrowed cbRunnerLog pointer.
    virtual cbRunnerRunResult Run() = 0;
};
```

This is conceptual design only; exact identifiers are implementation-defined.

### 4. Acceptance belongs to the Runner

The framework does NOT classify a `cbProject` into a generic string such as `"arduino"` and compare that string against Runner declarations.

Instead, Code::Blocks gives the project to each Runner and asks:

`Does this Runner accept this project?`

Conceptually:

`bool Accepts(const cbProject* project) const`

The Runner owns its own recognition logic.

For Arduino (future `ArduinoRunner`):

- `ArduinoRunner::Accepts(project)` inspects the Arduino-managed `.cbp` `Extensions` marker
- `true` means the Runner recognizes this project type
- `false` means the Runner does not claim ownership of Run for this project

Do not introduce a generic project-type string taxonomy merely for Runner selection.

### 5. Accepts() is project-level by default

Runner acceptance is based on:

`cbProject*`

rather than:

`cbProject* + ProjectBuildTarget*`

unless later repository evidence demonstrates a real need for target-specific acceptance.

Reason:

- `Accepts(project)` answers: “Is this a kind of project this Runner knows how to run?”
- `Prepare(project, target, log)` may still require the active target as execution context.

For the current Arduino design, recognition depends only on the Arduino-managed `.cbp` `Extensions` marker and does not depend on target internals.

### 6. Accepts() contract

Because `Accepts(...)` may also be used for UI capability checks, the contract must be explicit.

`Accepts()` MUST be:
- side-effect-free;
- non-interactive;
- cheap;
- deterministic for the current project state;
- non-process-launching;
- free of hardware discovery;
- free of dialogs;
- free of project mutation;
- free of environment mutation.

Arduino-specific MUST NOT:
- invoke `arduino-cli`;
- read current USB/serial hardware;
- run board list;
- resolve a current port;
- upload;
- modify `sketch.yaml`;
- modify `.cbp`.

Hardware availability is execution-time state, not Runner acceptance.

### 7. Separate project identity, build identity, and runtime reality

PROJECT IDENTITY
- `.cbp` `Extensions`
- “this is an Arduino-managed project”

  |
  | used by `ArduinoRunner::Accepts(project)`
  v

BUILD IDENTITY
- `sketch.yaml`
- `default_fqbn = arduino:avr:mega`

  |
  | persistent build configuration
  v

RUNTIME REALITY
- `arduino-cli board list --format json`
- current matching board
- current `port.address`

  |
  | discovered only when hardware work is requested
  v

Rules:
- The FQBN belongs to the project.
- The port belongs to the current hardware operation.

### 8. Clarify when Arduino board/port detection runs

Creation time:
- `arduino-cli board list --format json` is used by the already-implemented wizard to suggest/select the persistent FQBN.
- Only the FQBN is persisted; the current port is not persisted.

Normal Build:
- DOES NOT perform board discovery.
- Build uses `sketch.yaml` `default_fqbn` and succeeds without connected hardware.

Direct Run through Arduino Runner:
1. Runner accepts project based only on the `.cbp` marker.
2. `CompilerGCC` selects the Arduino Runner.
3. `Prepare(project, target, cbRunnerLog*)` runs synchronously:
   - reads persistent FQBN from `sketch.yaml`;
   - for virtual target `All`, receives `target == nullptr`.
4. `Prepare(...)` resolves the configured `arduino-cli` and runs `arduino-cli board list --format json`.
5. `Prepare(...)` finds the currently connected board matching the project FQBN and resolves current `port.address` (runtime board resolver is Step 6 and is called from `Prepare(...)`, not from `Run()`).
6. `Prepare(...)` determines the absolute artifact directory and emits the visible Build-log handoff message through the caller-provided `cbRunnerLog`.
7. If `Prepare(...)` returns `cbRunnerRunResult::Handled`, `CompilerGCC` calls the parameterless `Run()`, which starts the Upload using the prepared state (async stdout/stderr + exit status routed to the dedicated Arduino Upload log; no compile happens during `Run()`).

Build and Run:
1. Arduino Runner accepts project before Build.
2. Existing normal Build runs exactly once.
3. Failed/cancelled Build stops; Runner execution does not occur.
4. Successful Build resolves the same Runner again.
5. Arduino Runner `Prepare(...)` runs synchronously (including fresh hardware discovery).
6. `Prepare(...)` emits the caller-provided Build-log handoff and establishes the prepared Upload state.
7. Parameterless `Run()` starts the Upload; asynchronous output is routed to the dedicated Arduino Upload log.

Emphasis:
- hardware discovery is not performed merely because Run is enabled in the UI.

### 9. Multiple Runners may legitimately accept one project

The architecture permits more than one Runner to accept the same project.

Therefore the Runner registry must conceptually be able to represent the set of accepting Runners rather than assuming acceptance is unique.

### 10. v4.4 multiple-Runner rule

Do not implement simulator-selection UX in v4.4.

For v4.4, only the Arduino hardware Runner is planned for Arduino projects, so normal Arduino operation should have exactly one accepting Runner.

The framework must nevertheless behave deterministically if multiple Runners accept.

### 11. Runner identity and display name

Because Runners may later coexist for one project, retain two distinct concepts:

Stable Runner identity
- used for registration/unregistration and pending Build-and-Run state

Human-readable Runner name
- used for display/selection UI in the future

Do not use display name as lifecycle identity.

### 12. Runner execution result

Runner execution must distinguish outcomes equivalent to:
- started/handled
- busy
- unavailable
- failed

Once a Runner has been selected for a Run request, that Runner owns the request.
Every later execution outcome means: do not fall back to conventional host execution.

Do not use conventional `Run() == 0` semantics to represent Runner-handled execution.

### 12.1 Two-phase Runner execution (Prepare vs Run)

Generic Runner execution is split conceptually into:

1. `Prepare(...)` is synchronous and caller-owned:
   - it may use the caller-provided `cbRunnerLog*` sink for synchronous setup/handoff messages;
   - all uses of the borrowed `cbRunnerLog*` must complete before `Prepare(...)` returns;
   - `log` may be nullptr and the Runner must tolerate it.

2. `Run()` is the execution phase and may start asynchronous work:
   - it receives no borrowed logging pointer;
   - it must not depend on retaining or using the caller-owned `cbRunnerLog*` after `Prepare(...)` returns.

This split makes the logging lifetime boundary explicit and prevents unsafe API shapes where a Runner might retain a borrowed
logger pointer beyond the synchronous caller window.

Successful Prepare() establishes a prepared operation owned by the selected Runner.

Run() is valid only after successful preparation.

Run() starts/consumes that prepared operation.

If an explicit Arduino Upload UI alias is added later, it must use the SAME Prepare(...) -> Run() lifecycle and must not
bypass preparation by calling Run() directly.

Phase-specific `cbRunnerRunResult` meaning:

Prepare():
- Handled: preparation succeeded; call `Run()` exactly once.
- Busy / Unavailable / Failed: stop; `Run()` is not called; no conventional fallback.

Run():
- Handled: execution accepted/started/handled.
- Busy / Unavailable / Failed: execution remains Runner-owned; no conventional host fallback.

### 12.2 Output model separation

Runner preparation output belongs to the synchronous Build-log path.

Runner-owned external process output belongs to the dedicated Arduino Upload log (upload-output surface) and must not be
channeled through the preparation `cbRunnerLog` sink.

Serial Monitor output is a separate long-lived Arduino facility and does not consume Runner preparation or external-process
stdout/stderr streams.

### 13. Stable Runner identity across Build-and-Run

For Build-and-Run:

At acceptance/selection time:
- record that Runner-owned execution has been selected;
- store stable Runner identity;
- do NOT retain a raw Runner pointer across asynchronous Build.

At successful Build continuation:
- resolve the same Runner identity from current registry state;
- if still present: invoke that Runner by performing:
  - synchronous `Prepare(project, target, callerLog)` using the caller-owned Build-log sink;
  - `Prepare(...)` finishes all use of `callerLog` before returning;
  - if preparation succeeds: start the execution phase via `Run()` (which receives no borrowed log pointer);
- if absent: report Runner unavailability; do not choose another Runner; do not fall back to conventional Run.

This preserves Runner ownership across the asynchronous Build without keeping an unsafe plugin pointer.

Architectural invariant (required):
- Runner *handled* means conventional host-run queuing is not performed (i.e., Runner-handled execution must not be interpreted as conventional `Run() == 0 -> DoRunQueue(...)` success).
- If the Runner fails/refuses/busy after accepting, conventional host execution must still not occur.
- Ordinary projects remain unchanged; ordinary zero-source projects remain non-runnable.

This split is final for v4.4:

- `CompilerGCC` remains generic.
- Arduino hardware operations do not run as build targets.
- The final design has no `ARDUINO_PORT` variable or `$(ARDUINO_PORT)` macro.
- The final wizard does not generate an `Upload` target.

Repository evidence: Runner control-flow (CompilerGCC)

Direct Run (existing host queuing meaning is `Run() == 0`):

- `CompilerGCC::OnRun(...)` calls `Run()` and queues conventional execution only when `Run() == 0`:
  - `if (Run() == 0) DoRunQueue(...)`
- During the target-exists direct Run path, `CompilerGCC::RunActiveProjectAfterPrepare(...)` sets `CurrentlyCompilingTarget` before Runner dispatch.
- The Runner-owned direct dispatch intentionally suppresses the conventional `DoRunQueue(...)` path, so the corresponding state cleanup must be performed on the Runner-owned exit before returning.
- Prior behavior failure mode (runtime-proven): if the Runner-owned exit did not perform the cleanup, `ProjectManager::CloseProject(...)` refused closure because `GetCurrentlyCompilingTarget()` remained non-null.
- Generic fix: `src/plugins/compilergcc/compilergcc.cpp` now clears `CurrentlyCompilingTarget` at the common Runner-owned direct-dispatch exit before returning, regardless of the Runner-owned `Prepare()/Run()` outcome.
- `CompilerGCC::Run()` routes identity and target via:
  - `PrepareBuildOrRunRouting(route, standalonePath)`
  - then dispatches to `RunActiveProjectAfterPrepare(...)` for the conventional host execution path.
- Conventional zero-source refusal is in `CompilerGCC::RunActiveProjectAfterPrepare(...)`:
  - it checks `DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(m_pProject)` before constructing the conventional run command.

Therefore:

- Runner must preserve the invariant that Runner-handled execution must not be conflated with `Run() == 0 -> DoRunQueue(...)` conventional success.
- Runner cannot rely on returning `0` from the conventional `Run()` path as “Runner handled”.

Build and Run (existing pending continuation + exact success/cancel suppression):

- `CompilerGCC::OnCompileAndRun(...)` arms the existing pending continuation before starting Build:
  - for project routing (`route == asrProject`), it checks `DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(m_pProject)` before calling `ArmRunAfterCompile(...)` (and refuses with a “no source files” message if the check fails)
  - `ArmRunAfterCompile(...)` and pending state held in `m_RunAfterCompile`, `m_RunAfterCompileRoute`, `m_RunAfterCompilePath`.
- `CompilerGCC::OnJobEnd(...)` dispatches the conventional post-build continuation only when:
  - `m_LastExitCode == 0` (exit status success semantics)
  - and `RunPrepared(route, path) == 0`
- Cancellation is represented by `CompilerGCC::OnKillProcess(...) -> KillProcess()` which:
  - clears pending continuation via `ClearRunAfterCompileContinuation()`
  - clears `m_CommandQueue`

Exactly-once post-build dispatch:

- Both completion mechanisms that can trigger post-build dispatch consume the pending state through:
  - `ClearRunAfterCompileContinuation()`
  - occurring before dispatch (`RunPrepared(...)`) is invoked.

UI enablement finding (Runner-aware OR capability without weakening conventional checks):

- `CompilerGCC::OnUpdateUI(...)` currently enables:
  - `idMenuRun` via `ExecutableExists(prj)`
  - `idMenuCompileAndRun` only when:
    - `(prj && DebuggeeDescriptionUtil::ProjectHasDebuggeeSources(prj))` OR
    - an editor exists for standalone routing.
- Conventional enablement semantics remain unchanged.
- Runner adds an OR capability:
  - conventional executable/build-and-run capability OR Runner acceptance.
- Any `Accepts(...)` used for `OnUpdateUI()` must be:
  - side-effect-free;
  - non-interactive;
  - non-process-launching;
  - no hardware discovery;
  - cheap enough for repeated UI refresh calls.

Runner lifecycle / stable identity:

- The repository patterns support dispatch-time Runner resolution from manager/registry state, not retention of raw pointers across asynchronous operations:
  - `PluginManager::GetOffersFor(...)`
  - `CCManager::GetProviderFor(...)` (resolve provider from current offers, clear cached pointers via `NotifyPluginStatus()`)
- Plugin unload supports explicit unregister:
  - `DebuggerManager::UnregisterDebugger(...)`

Architectural consequence:

- Do not retain a raw Runner pointer across asynchronous Build-and-Run.
- Retain stable Runner identity on acceptance; resolve again at continuation time from current registry state.
- If the Runner disappears after acceptance, report Runner unavailability/refusal and do not fall back to conventional host execution.

Investigation result (retaining visible “Upload” as a normal `ProjectBuildTarget` was attractive but unsupported):
Code::Blocks routes normal Build execution through `CompilerGCC`’s target command queue. The only relevant build/target hooks identified (`cbEVT_BUILDTARGET_SELECTED`, `cbEVT_COMPILER_STARTED`, `cbEVT_COMPILER_FINISHED`) are notification-only and do not provide veto/capture/replacement semantics before `CompilerGCC` commits to generating and running the selected target’s commands. Therefore v4.4 does not keep “Upload” as a normal `ProjectBuildTarget`, even if it remains visually named in historical templates.

Batch-build consequence and no-plugin behavior:
- Because v4.4’s wizard does not generate a final `Upload` build target, headless invocations like `codeblocks --build --target Upload ...` are not part of the v4.4 Arduino architecture. Arduino hardware execution is primarily exposed through Run and Build-and-Run via Runner dispatch, with an explicit Arduino Upload UI alias optional if it calls the same Runner-owned execution logic.
- If `src/plugins/arduino/` is missing/unavailable, Build/Clean/Rebuild remain normal custom-build behavior; no Upload hardware action is available, and nothing falls through to an inherited or malformed `Upload` make command.
- Runtime port addresses remain in memory for the current hardware operation.
- `sketch.yaml` remains authoritative for persistent Arduino build identity.
- `.cbp` `Extensions` marks the project as Arduino-managed, but does not duplicate FQBN or runtime port state.

---

## 1. Build path

### 1.1 Why a custom build is required

`arduino-cli compile` consumes a sketch directory, board identity, and library roots. It chooses the core toolchain, include paths, library sources, compiler invocations, and link command. It is not a per-file compiler accepting the normal Code::Blocks `CompileObject` / `LinkExe` templates.

The supported build path is therefore the existing custom-makefile route:

```text
Build / Rebuild / Clean
    |
    +-- PrepareBuildOrRunRouting
    |
    +-- CompilerGCC::DoBuild
    |
    +-- CompilerValid(target)
    |
    +-- IsMakefileCustom()
            |
            +-- stored MakeCommands
            +-- compiler-profile diagnostic parsing
```

The verified Build command is:

```text
arduino-cli compile --build-path build --libraries libraries
```

The command runs in the project directory. `sketch.yaml` supplies `default_fqbn`; Build passes neither `-b` nor `-p`.

### 1.2 AllowBuildWithoutSources

Arduino `.ino` files remain outside `FileTypeOf()`'s `ftSource` classification. This is intentional. Adding `.ino` to `FileTypeOf()` would invite `DirectCommands` to compile the sketch as a normal C/C++ translation unit.

The generic project property:

```xml
<Option allow_build_without_sources="1" />
```

allows Build, Rebuild, Clean, DistClean, named targets, and virtual targets to pass the source-presence gate even when no `ftSource` unit exists.

It does not bypass:

- compiler validity;
- compiler detection;
- target selection;
- command selection;
- diagnostic parsing;
- Run checks;
- Build-and-Run checks;
- Debug checks.

`ProjectHasDebuggeeSources()` remains unchanged for the conventional Run/Debug execution paths.

- Ordinary zero-source external-build projects can Build and Clean, but still cannot Run or Debug a leftover executable.
- Arduino-managed projects with an Arduino Runner available may support Run and Build-and-Run via Runner-owned upload, without adding any `allow_run_without_debuggee_sources` project option.

### 1.3 Verified Change 1 behavior

Runtime checks passed for:

1. Ordinary empty project with flag absent: build refused and no process started.
2. Custom-build empty project with flag absent: custom command did not run.
3. Custom-build zero-unit project with flag enabled: custom command ran.
4. Save/close/reopen preserved the property.
5. Batch build reached the custom command.
6. Invalid compiler still blocked execution.
7. Run and Debug remained refused for ordinary zero-source projects (Arduino-managed Run/Build-and-Run is handled by the Runner seam, not by `AllowBuildWithoutSources`).
8. Existing ordinary project behavior remained unchanged for the intended regression scope.
9. Arduino `.ino` project with no dummy `.cpp` built successfully and resolved project-local StepperDriver.

The focused scripting/property/persistence regression suite passed 17/17.

### 1.4 Build commands

Build:

```text
arduino-cli compile --build-path build --libraries libraries
```

Clean and DistClean:

```text
Windows:              cmd /c if exist build rmdir /s /q build
macOS and other Unix: rm -rf build
```

Clean removes only `build/`. It does not remove `libraries/` or `serial-logs/`.

`mcAskRebuildNeeded` is empty at project level and on the Build target. This prevents the inherited default:

```text
$make -q -f $makefile $target
```

from becoming an invalid invocation such as:

```text
arduino-cli.exe -q -f Makefile Build
```

### 1.5 Project-local libraries

`libraries/` is one collection root. Each child directory is an ordinary Arduino library.

Verified:

- StepperDriver 1.4.1 compiled from a project-local `libraries/StepperDriver/` directory.
- A deliberately different global copy did not win when `--libraries libraries` was passed.
- Adafruit BMP280 resolved Adafruit Unified Sensor and Adafruit BusIO from sibling directories under the same root.
- Removing those siblings produced the expected missing-header failure.
- Library directory names need not equal `library.properties` `name=` or the included header name.

Build correctness and code completion remain separate concerns. v4.4 does not add Arduino include-path discovery for completion.

---

## 2. Compiler profile

The profile consists of:

```text
src/plugins/compilergcc/resources/compilers/compiler_arduino-cli.xml
src/plugins/compilergcc/resources/compilers/options_arduino-cli.xml
```

Identity:

```text
name: Arduino CLI
id:   arduino-cli
```

Programs:

```text
Windows:   arduino-cli.exe
elsewhere: arduino-cli
```

C, CPP, LD, and MAKE name the CLI executable. The build commands do not use `$make`. MAKE is intentionally the same executable so an accidental inherited make command fails visibly as an Arduino CLI misuse rather than silently invoking host `make`.

The profile provides:

- executable detection and validity;
- GCC-style diagnostic regexes for compile output;
- no normal compile/link command templates;
- no board, port, library, monitor, baud, simulator, or debugger configuration.

### 2.1 Generic executable-resolution API

`Compiler::IsValid()` currently tests Program C in this order:

1. `<master>/bin/<program>`
2. `<master>/<program>`
3. each `<extra-path>/<program>`

Each candidate receives macro replacement before the existence test.

This covers both proven installations:

```text
macOS:
    master = /opt/homebrew
    program = arduino-cli
    resolved = /opt/homebrew/bin/arduino-cli

Windows proof:
    master = directory containing arduino-cli.exe
    program = arduino-cli.exe
    resolved = <master>/arduino-cli.exe
```

A small SDK refactor for v4.4 Arduino executable resolution is rejected.

No changes to `Compiler::IsValid()` are planned. The compiled runtime Arduino plugin at `src/plugins/arduino/` privately resolves the configured `arduino-cli` executable by mirroring the *existing* `Compiler::IsValid()` Program C candidate order (master/bin, master/, ExtraPaths), using only existing getters and the MacrosManager macro replacement step, then testing with `wxFileExists(...)`.

---

## 3. Persistent project model

The generated project is a sketch directory:

```text
Blink/
    Blink.ino
    Blink.cbp
    sketch.yaml
    libraries/
    build/          created later by arduino-cli
    serial-logs/    created later by recording
```

### 3.1 Ownership of state

```text
.cbp Extensions
    Arduino-managed project identity only

sketch.yaml
    persistent build identity
    default_fqbn

Compiled runtime Arduino plugin memory
    current board result
    current port.address
    active hardware-operation state

Serial Monitor state, later
    baud
    line ending
    associated project (optional assistance only)
    recording interval
```

The plan deliberately does not persist `default_port` in v4.4.

Reason: the port is low-value, unstable connection state. The same physical Mega changed from:

```text
/dev/cu.usbmodem1101
```

to:

```text
/dev/cu.usbmodem101
```

after disconnect/reconnect. Runtime hardware actions already have to discover current hardware. Persisting a port hint would add stale-state branches without reliably identifying a physical unit.

The wizard therefore writes `default_fqbn`, not `default_port`.

### 3.2 Arduino project marker

The wizard writes a minimal plugin-owned subtree under `.cbp` `Extensions` to indicate that the project is managed by the Arduino CLI integration. The compiled runtime Arduino plugin at `src/plugins/arduino/` reads this marker.

The exact XML spelling is implementation-defined, but its purpose is only project identity. It must not duplicate:

- FQBN;
- current port;
- baud;
- recording state.

Existing precedents include `cbProject::AddToExtensions(...)`, the Qt wizard, and extension parsing by plugins such as envvars.

If the compiled runtime Arduino plugin at `src/plugins/arduino/` is unavailable, the project remains a normal custom-build project and Build/Clean/Rebuild continue to work. Hardware actions are unavailable.

---

## 4. Wizard

The scripted wizard is a project generator. It does not remain active after project creation and does not own runtime Upload or Serial Monitor behavior.

### 4.1 Current landed wizard

The landed script currently:

- The script shows:
  - Introduction;
  - Project path;
  - Arduino Toolchain;
  - AVR Core;
  - Connected board;
  - Compiler page.

- The script detects/configures Arduino CLI through the M4 flow.
- The script detects/confirms `arduino:avr` through the M4 flow.
- The script performs creation-time board discovery using:
  - `arduino-cli board list --format json`
- The script selects a recognized board FQBN or falls back to:
  - `arduino:avr:uno`
- The script does not persist the discovered port.

- The script generates:
  - `<name>.ino`
  - `sketch.yaml`
  - `.cbp` project
  - `libraries/`

- The script writes the selected/fallback FQBN as:
  - `default_fqbn`

- The script sets:
  - `SetMakefileCustom(true)`
  - `SetAllowBuildWithoutSources(true)`

- The script creates Build only as the commands-only build target.
- The script defines virtual target `All` as `Build` only.
- The script clears project/Build-target `AskRebuildNeeded`.
- The script configures Clean and DistClean.
- The script writes the Arduino-managed Extensions marker.
- The script keeps `.ino` outside `FileTypeOf()` ftSource classification.

The current landed wizard does NOT:

- create an Upload target;
- generate `ARDUINO_PORT`;
- generate `$(ARDUINO_PORT)`;
- persist `port.address`;
- implement runtime Upload;
- implement runtime board resolution;
- implement Serial Monitor behavior.

### 4.2 Required final v4.4 SetupProject

The final v4.4 SetupProject project shape is now implemented and runtime-verified. Its required invariants are:

- rename `default` to `Build`;
- make Build `ttCommandsOnly`;
- configure Build:
  ```text
  arduino-cli compile --build-path build --libraries libraries
  ```
- configure Clean and DistClean;
- clear project-level and Build-target `AskRebuildNeeded`;
- set `SetMakefileCustom(true)`;
- set `SetAllowBuildWithoutSources(true)`;
- define virtual target `All` as `Build` only;
- set Build active;
- generate `.ino`, `.cbp`, and `sketch.yaml`;
- create empty `libraries/` with `IO.CreateDirectory(libs_dir, 0755)`;
- write the Arduino-managed project marker under `Extensions`.

The final v4.4 SetupProject project shape must not:

- create an Upload target;
- mention or generate `ARDUINO_PORT`;
- manage runtime hardware state;
- implement Upload execution;
- implement Serial Monitor behavior.

### 4.3 Wizard pages

Page order:

1. Introduction.
2. Project path.
3. Toolchain.
4. AVR core.
5. Connected board.
6. Compiler page.

Toolchain page:

- macOS uses the existing Homebrew formula/install confirmation support for `arduino-cli`.
- Windows detects only and stops when the CLI is absent.
- Both call `AutoDetectCompiler("arduino-cli")` and require a non-empty detected master path.

AVR core page:

- run `arduino-cli core list`;
- if `arduino:avr` is absent, offer `core update-index` and `core install arduino:avr`;
- do not download until the user explicitly accepts;
- do not advance while the core remains absent.

Connected-board page (M5 implemented):

- run `arduino-cli board list --format json`;
- parse `port.address` and `matching_boards[].fqbn` / `name`;
- no board: create the project with fallback `default_fqbn: arduino:avr:uno`;
- one recognized board: write its FQBN to `default_fqbn`;
- several recognized choices: ask the user to select one;
- no usable FQBN: keep the fallback and make the limitation clear;
- do not persist `port.address`.

Creation-time selection establishes persistent build identity. Runtime resolution finds current hardware for an operation. These are separate responsibilities.

---

## 5. Compiled runtime Arduino plugin (`src/plugins/arduino/`)

The compiled runtime Arduino plugin at `src/plugins/arduino/` (plugin name: `arduino`) owns all post-creation hardware behavior during the IDE session.
This is NOT the scripted project wizard at `src/plugins/scriptedwizard/resources/arduino/`, which runs only during File -> New -> Project.

Layering clarification:

```text
src/plugins/arduino/
    Arduino plugin
        |
        +-- Arduino Runner implements generic SDK Runner contract
        |
        +-- configured `arduino-cli` resolver
        +-- runtime board resolver
        +-- upload execution
        +-- later Serial Monitor
```

The generic Runner SDK layer must know nothing about Arduino-specific details such as `FQBN`, `sketch.yaml`, `arduino-cli`, ports, Upload execution, or serial hardware.

### 5.1 Initial UI

Arduino hardware execution is available through the normal Code::Blocks Run and Build-and-Run actions via the Runner seam.

Optionally (for discoverability), the plugin may also expose an Arduino-specific UI alias conceptually equivalent to:

```text
Run / Build and Run (Runner-owned)
and optionally: Project -> Arduino -> Upload (alias)
```

The exact menu placement is implementation-defined, but the action appears only for an active project carrying the Arduino-managed `Extensions` marker.

### 5.2 Board resolver

The plugin exposes an internal reusable boundary conceptually equivalent to:

```text
ResolveArduinoBoard(project)
    -> success: fqbn, boardName, portAddress
    -> failure: noProjectFqbn, noMatch, mismatch,
                ambiguous/cancelled, discoveryError
```

The exact names and return types are implementation-defined.

Resolution sequence:

1. Verify Arduino-managed project marker.
2. Read `default_fqbn` from `sketch.yaml`.
3. Resolve the configured `arduino-cli` executable through the plugin-private configured-executable resolver (mirrors `Compiler::IsValid()` Program C candidate order using `GetMasterPath()`, `GetExtraPaths()`, `GetPrograms().C`, and macro replacement before existence checks).
4. Run:
   ```text
   arduino-cli board list --format json
   ```
5. Parse the JSON result.
6. Compare current `matching_boards[].fqbn` values with the project FQBN.

Rules:

- Exactly one matching board: use its `port.address`.
- Several matching boards: ask the user to select `port.address - board name` with an existing single-choice UI such as `cbGetSingleChoiceIndex(...)`.
- No matching board: stop with a clear message.
- Project has no usable FQBN: stop with a project-configuration error.
- Port without usable FQBN: do not infer compatibility and do not select it automatically for Upload.
- Connected board with a different FQBN: stop; do not rewrite `default_fqbn`.
- A changed port with the same FQBN is normal runtime movement and requires no project edit.

The resolver does not scan COM ports, `/dev`, WMI, IOKit, or USB independently. It uses only Arduino CLI discovery.

### 5.3 Runner-owned Run / Upload operation

Run (Arduino v4.4 implementation) uploads the existing build artifact and never compiles. An explicit Arduino Upload UI alias (if present) must call the same Runner-owned execution logic.

After resolution, the plugin constructs a literal command:

```text
<resolved-arduino-cli> upload \
    --input-dir "<absolute-project-build-path>" \
    -p <resolved-port.address>
```

Properties:

- no generated Upload build target;
- no `ARDUINO_PORT`;
- no macro substitution;
- no project-file modification;
- no `sketch.yaml` rewrite;
- no `--libraries`;
- no compile;
- no `DirectCommands`;
- no compiler diagnostic parsing.

An absolute `--input-dir` avoids changing Code::Blocks' process-wide current directory. Paths are quoted when they contain spaces.

Board discovery likewise requires no project working directory.

### 5.4 Process execution

`PipedProcess` is the planned one-shot process mechanism:

```text
src/include/pipedprocess.h
src/sdk/pipedprocess.cpp
```

The plugin owns the process and handles:

- `cbEVT_PIPEDPROCESS_STDOUT`;
- `cbEVT_PIPEDPROCESS_STDERR`;
- `cbEVT_PIPEDPROCESS_TERMINATED`;
- the real child exit status in `event.GetInt()`.

The plugin must construct `PipedProcess` without a working-directory argument, because the current implementation calls `wxSetWorkingDirectory(dir)` and does not restore the previous process-wide CWD.

ToolsManager is a behavioral reference for:

- busy guarding;
- output logging;
- termination logging.

The plugin does not create a temporary persisted `cbTool` merely to access ToolsManager.

Initial concurrency behavior:

- one Arduino hardware operation at a time;
- disable or reject another Upload while one is active;
- no generalized scheduler;
- no cancellation/Stop action in the first implementation.

Upload streams raw Arduino CLI / avrdude stdout and stderr to the dedicated Arduino Upload log and reports the actual exit status. Upload output is not fed through compiler diagnostic regexes (it is not parsed as compiler diagnostics).

Output model clarification:
- Runner preparation output belongs to the synchronous Build-log path (caller-provided `cbRunnerLog`).
- Runner-owned external process output belongs to the dedicated Arduino Upload log (not to Build-log).

---

## 6. Historical M1 Upload proof

The historical generated Upload target was useful and remains valid evidence, but is no longer the product architecture.

Historical command:

```text
arduino-cli upload --input-dir build -p $(ARDUINO_PORT)
```

The proof established:

- Code::Blocks could launch upload;
- a real Mega accepted the compiled artifact;
- Upload did not invoke compile;
- Upload did not require `--libraries`;
- a second Upload reused identical HEX/ELF/`compile_commands.json` artifacts;
- Windows `COM3` worked;
- macOS `/dev/cu.usbmodem101` worked;
- stale/wrong FQBN cannot be corrected merely by changing the port;
- the Mac port changed from `/dev/cu.usbmodem1101` to `/dev/cu.usbmodem101` after reconnect;
- firmware execution was proven by `READY` / `TEST123` / `RX: TEST123` at 9600 and 115200.

Historical projects and logs may retain the old Upload target. They require no migration for proof preservation.

Forward-looking design must not reintroduce:

- `ARDUINO_PORT` project variables;
- `ARDUINO_PORT` environment variables;
- `$(ARDUINO_PORT)`;
- CompilerGCC Arduino command recognition;
- runtime port macro injection;
- a generated Upload target.

---

## 7. macOS acceptance

Verified on Apple Silicon macOS:

- Homebrew `arduino-cli` 1.6.0 installed at `/opt/homebrew/bin/arduino-cli`.
- `arduino:avr` 1.8.6 was already installed; 1.8.8 was available but deliberately not introduced during acceptance.
- `arduino-cli board list --format json` identified:
  - Arduino Mega or Mega 2560;
  - `arduino:avr:mega`;
  - initially `/dev/cu.usbmodem1101`.
- Direct CLI compilation succeeded.
- Code::Blocks auto-detected `/opt/homebrew`.
- Wizard creation succeeded after the two integration fixes.
- Generated files were correct.
- `libraries/` existed with 0755-like permissions.
- Build, Clean, and Rebuild passed in Code::Blocks.
- Historical Upload passed after the test supplied the current port.
- Reconnect changed the port to `/dev/cu.usbmodem101`.

Two defects were implemented and verified:

1. Missing Arduino resource Makefile generation in `configure.ac`.
2. Incorrect one-argument `IO.CreateDirectory` call.

- A. Build: Arduino CLI Build succeeds through Code::Blocks.
- B. Direct Run: the production Arduino Runner performs the Upload through the normal Run action.
- C. Build-and-Run: the normal Build-and-Run action successfully builds the sketch and performs the Arduino Upload.
- D. Repeated Build-and-Run: repeated Build-and-Run operations succeed.
- E. Build failure suppression: a deliberately failed Build-and-Run does not perform Arduino Upload.
  The Arduino Upload log explicitly displayed the red message:
  `Build failed; upload to Arduino not performed.`
- F. Ordinary project regression: the user regularly builds and runs ordinary non-Arduino projects on macOS.
  No regression has been observed in normal use.
- G. Normal application shutdown: the user regularly closes Code::Blocks after development operations.
  No shutdown regression has been observed.

The macOS Upload proof remains historical evidence (e.g., port movement and firmware execution), and the production plugin-owned Upload path is now runtime-verified on macOS as well as on Windows.

---

## 8. Serial Monitor and recording (deferred to v4.4.1)

The future Serial Monitor belongs in the compiled runtime Arduino plugin at `src/plugins/arduino/` and reuses the same board resolver.

It is not:

- a build target;
- Tools+;
- `arduino-cli monitor` hosted in a terminal;
- `IO::Execute`;
- `DirectCommands`.

The pane is a standalone IDE facility and provides:

- one standalone monitor session; project association is optional assistance only;
- user-controlled serial port selection and baud-rate selection (no Arduino project required);
- optional board/FQBN-based suggestions only when an Arduino-managed project is active;
- line endings: None, LF, CR, CRLF;
- incoming display;
- separate Send operation;
- interval recording of incoming bytes only.

Serial Monitor receives only the sketch's serial bytes; it must not act as a relay for Runner-owned arduino-cli / avrdude stdout/stderr.

Recording requirements remain:

- recording starts off;
- each on-transition exclusively creates a new recording file (destination depends on whether the session is project-associated or standalone);
- project-associated sessions:
  - create recording files under `<project>/serial-logs/`;
- standalone sessions:
  - the standalone recording destination and sidecar metadata policy are an explicit design decision to resolve before recording implementation (project identity is optional in sidecar metadata, rather than mandatory);
- off flushes and closes the file without closing the port;
- transmitted bytes and status text are not recorded;
- pre-upload and post-upload intervals use different files;
- sidecar JSON stores start/end time, resolved port, baud, line ending, and filename;
- for project-associated sessions, sidecar JSON also stores project and compatible FQBN identity;
- display retains the most recent 1,048,576 characters;
- trimming display does not truncate recording;
- write failure stops recording but keeps the port connected when possible;
- unexpected disconnect closes the file and waits for explicit Connect;
- Clean does not remove project-associated `<project>/serial-logs/`; standalone recording cleanup policy is deferred until the standalone destination policy is resolved.

Upload while monitor is connected:

Future Upload integration (Step 12G) must detect whether an Upload targets the same monitored serial connection/port currently owned by the monitor.

- If there is no actual connection conflict, keep the monitor connected.
- Only an actual connection conflict requires releasing and reacquiring the monitor connection.

When coordination is required, preserve the planned recording interval separation and reconnection behavior; do not disconnect the monitor by assumption.

For Step 12A, the dockable Arduino Serial Monitor pane is UI-only and inert:

- opened via `View -> Arduino Serial Monitor`;
- menu entry is always available while the Arduino plugin is loaded;
- initially hidden;
- show/hide/reopen uses the same pane instance (no re-creation);
- the pane displays the placeholder text `Not connected`;
- no active Arduino project requirement;
- no `ArduinoRunner::Accepts()`-style menu gating;
- project switching does not implicitly disconnect/hide the monitor session;
- plugin release and normal application shutdown are safe.

Serial Monitor connection/recording remains not implemented beyond this UI-only inert pane (Step 12A).

---

## 9. Files and areas

| File / area | v4.4 role |
|---|---|
| `src/plugins/compilergcc/resources/compilers/compiler_arduino-cli.xml` | Arduino CLI profile detection and identity. |
| `src/plugins/compilergcc/resources/compilers/options_arduino-cli.xml` | Program names and compile-diagnostic regexes. |
| `src/plugins/scriptedwizard/resources/arduino/` | Project generator, templates, Build target, project marker. |
| `src/plugins/scriptedwizard/resources/config.script` | Registers Arduino project wizard. |
| `configure.ac` | Generates Arduino wizard resource Makefile. |
| `src/sdk/resources/lexers/lexer_cpp.xml` | Adds `*.ino` to C/C++ highlighting only. |
| `src/include/cbproject.h`, `src/sdk/cbproject.cpp`, `src/sdk/projectloader.cpp` | Generic `AllowBuildWithoutSources`; existing Extensions support. |
| `src/plugins/compilergcc/compilergcc.cpp` | Generic source-gate checks plus Runner handoff integration; no Arduino hardware logic. |
| `src/sdk/scripting/bindings/scriptbindings.cpp` | Project scripting bindings including `AllowBuildWithoutSources` and Extensions helper. |
| `src/plugins/arduino/` | Compiled runtime Arduino hardware operations (plugin name: `arduino`): project recognition, board discovery, FQBN reconciliation, port resolution, Upload action, and later Serial Monitor/recording. Also includes plugin build/install integration (Automake `Makefile.am`, `SUBDIRS`, `configure.ac` registration where required, and platform packaging resources) as a normal compiled-plugin component. |
| `src/include/pipedprocess.h`, `src/sdk/pipedprocess.cpp` | Existing process infrastructure reused by plugin. |

Generic (non-Arduino) Runner SDK area implemented (SDK-owned):

- SDK public interface area (typically `src/include/` and/or an appropriate exported include area):
  - generic Runner contract/types (non-Arduino; stable identity type; execution-result type)
  - `cbRunnerLog` interface (caller-supplied, synchronous preparation logging sink)
- SDK implementation area (typically `src/sdk/` and/or the repository’s corresponding SDK implementation area):
  - generic Runner registration/unregistration
  - discovery/representation of accepting Runners (0..N)
  - stable-identity lookup/resolution and safe “Runner unavailable after disappearance” handling
- `src/plugins/compilergcc/compilergcc.cpp` consumer/integration point:
  - generic Runner routing/handoff integration, with no Arduino-specific behavior
- `src/plugins/arduino/`:
  - normal compiled Arduino plugin containing the concrete Arduino Runner (Arduino-specific runtime behavior only)

The generic Runner registry/manager is owned by Code::Blocks SDK infrastructure (not by `CompilerGCC`, not by `src/plugins/arduino/`, and not by the Arduino wizard). Concrete plugins implement and register/unregister concrete Runners.

Step 1 established the following Runner SDK identifiers and locations:

- `cbRunner`
- `cbRunnerId = wxString`
- `cbRunnerRunResult`
- `RunnerManager`
- `Manager::GetRunnerManager()`

Locations:
- `src/include/cbrunner.h`
- `src/include/runnermanager.h`
- `src/sdk/runnermanager.cpp`

Conceptually:
- plugin load -> register concrete Runner;
- Code::Blocks Run/UI routing -> query generic Runner infrastructure -> obtain accepting Runners;
- plugin unload -> unregister concrete Runner.

Unchanged in intent:

- `DirectCommands`;
- `CompileFileDefault`;
- `FileTypeOf`;
- `ProjectHasDebuggeeSources`;
- `GetMakeCommandFor`.

`Compiler::IsValid()` preserves behavior unchanged; the compiled runtime Arduino plugin at `src/plugins/arduino/` privately mirrors its Program C candidate order (read-only, no SDK change).

---

## 10. Milestones

| Milestone | Objective | Status |
|---|---|---|
| M1 | Prove compiler profile, custom Build, zero-`ftSource` path, diagnostics, and physical upload mechanics. | COMPLETE within documented scope. Build path complete. Historical Upload proof complete; dispatch mechanism superseded. |
| M2 | Project-local StepperDriver and dependency behavior. | COMPLETE. Passed. BMP280 sibling dependency test also passed. |
| Change 1 | Generic `AllowBuildWithoutSources`. | COMPLETE. Implemented and runtime-verified. |
| M3 | Final wizard-generated project: `.ino`, `.cbp`, `sketch.yaml`, `libraries/`, Build only, project marker. | COMPLETE within documented scope. Runtime-verified: generated project has Build only (ttCommandsOnly), no Upload target, no `ARDUINO_PORT`, virtual target `All` contains only `Build`, sketch build succeeds, and `.cbp` contains the Arduino-managed `Extensions` marker. Direct Runner Run is available, and Arduino Build-and-Run proceeds through the implemented Runner-owned Build-and-Run continuation (Steps 9-10) to reach the upload workflow. |
| M4 | Detect/install CLI and confirm/install `arduino:avr`. | COMPLETE within documented macOS wizard scope. Implemented and runtime-verified on Apple Silicon macOS: existing Arduino CLI and `arduino:avr` detected successfully; missing-core detection and reinstall path also verified. |
| M5 | Creation-time board suggestion and reusable runtime board resolver. | COMPLETE within documented creation-time and runtime board-resolution scope. Creation-time board discovery/selection implemented and runtime-verified on Apple Silicon macOS (connected Mega + disconnected fallback to `arduino:avr:uno`); reusable runtime board resolver implemented and called from `ArduinoRunner::Prepare(...)`; Windows matching-board and mismatching-board paths runtime-verified. |
| M6 | Build with board unplugged and local libraries. | COMPLETE. Passed. |
| M7 | Plugin resolves current matching hardware and uploads existing artifact with absolute `--input-dir`. | COMPLETE within principal runtime acceptance scope. Hardware resolution path (Step 6) implemented with Windows matching-board and mismatching-board runtime-verified; Step 7A prepared Upload state implemented; Step 7B real Upload execution via Runner-owned `Prepare()/Run()` + `PipedProcess` implemented and runtime-verified on Windows (including repeated uploads and Busy rejection). Dedicated Arduino Upload log forwarding/presentation (Step 7C) implemented with successful-upload log presentation runtime-verified on Windows; stdout/stderr forwarding paths code-inspected; actual failure-output runtime verification intentionally deferred; principal Step 11 cross-platform acceptance runtime-verified on Windows and Apple Silicon macOS: build failure suppresses Upload (PASS), corrected Build-and-Run uploads successfully (PASS), repeated Build-and-Run continues working without duplicate Upload or stale continuation issues (PASS), conventional non-Arduino Build-and-Run remains functional (PASS), and Code::Blocks shuts down normally after tested operations (PASS). |
| M8 | Plugin-owned Serial Monitor, recording, upload boundary. | Deferred to v4.4.1. |
| M9 | Clean preserves `libraries/` and `serial-logs/`; ordinary AVR/GCC behavior remains unaffected. | Deferred to v4.4.1. |

### v4.4 principal workflow completion

Step 8 (historical engineering criteria) - Direct Arduino Run acceptance on macOS and Windows.

Status: COMPLETE - PRINCIPAL CROSS-PLATFORM RUNTIME ACCEPTANCE.

Verified on both Windows and Apple Silicon macOS: Direct Run performs Upload; Build-and-Run succeeds (including repeated Build-and-Run); and failed Build-and-Run suppresses Upload.

   Required proof:
   - real wizard-generated Arduino project is recognized
   - Runner-aware UI enables Run
   - ArduinoRunner selected exactly once
   - Prepare(...) called exactly once
   - configured `arduino-cli` resolved
   - persistent project FQBN read from `sketch.yaml`
   - current matching board discovered
   - current `port.address` resolved
   - absolute existing artifact directory prepared
   - Build log shows synchronous Runner setup/handoff messages
   - Run() called exactly once
   - Run() starts real Upload through `PipedProcess`
   - no compile occurs during `Run()`
   - no `--libraries` is passed during Upload
   - Arduino Upload log receives `arduino-cli` / `avrdude` stdout and stderr
   - real child exit status is reported
   - physical Arduino accepts the existing artifact
   - firmware execution is verified where practical
   - no conventional host executable launches
   - no conventional `DoRunQueue(...)` fallback occurs
   - ordinary non-Arduino projects remain unchanged
   - ArduinoRunner unregisters safely on plugin/application shutdown

Step 12B through Step 12H: DEFERRED TO v4.4.1.

---

## 11. Acceptance criteria

### Build and wizard

1. Arduino project appears under Embedded Systems.
2. Retired legacy wizard is not restored.
3. Generated project uses compiler id `arduino-cli` and no Debug/Release split.
4. Missing CLI is detected; macOS may install through existing Homebrew confirmation; Windows does not download the CLI.
5. Missing `arduino:avr` is installed only after confirmation.
6. Generated directory contains `.ino`, `.cbp`, `sketch.yaml`, and `libraries/`.
7. `.cbp` sets `allow_build_without_sources="1"` and Arduino-managed Extensions marker.
8. Final generated project has Build only, no Upload target, and no `ARDUINO_PORT` reference.
9. Build works without a connected board.
10. Build uses `sketch.yaml` `default_fqbn`.
11. Project-local StepperDriver compiles.
12. Dependent libraries resolve from the same root.
13. No host GCC/avr-gcc or per-file `DirectCommands` builds the sketch/libraries.
14. `.ino` diagnostic is clickable.
15. Library `.cpp` diagnostic is clickable.
16. Clean/DistClean remove `build/` only.

### Executable resolution

17. Compiled runtime Arduino plugin (`src/plugins/arduino/`) private resolver resolves the Homebrew layout to `/opt/homebrew/bin/arduino-cli` using Program C and master/bin candidate order.
18. Compiled runtime Arduino plugin (`src/plugins/arduino/`) private resolver resolves the Windows direct-master layout to `<master>/arduino-cli.exe` (master/bin candidate checked first; then master/<programC>).
19. Compiled runtime Arduino plugin (`src/plugins/arduino/`) private resolver supports `ExtraPaths` candidate order, mirrors `Compiler::IsValid()` Program C candidate ordering, and is read-only (no compiler/project/environment/process mutation).
20. Missing executable stops the hardware action clearly (toolchain error) rather than proceeding with an invalid `arduino-cli` location.

### Board resolution and Upload

21. Plugin action is available only for Arduino-managed projects.
22. Discovery uses `arduino-cli board list --format json`.
23. Exactly one matching FQBN resolves automatically.
24. Several matching boards show a user choice.
25. Wrong FQBN stops Upload.
26. No matching board stops Upload while Build remains unaffected.
27. Missing project FQBN stops Upload.
28. Port without reported FQBN is not automatically selected.
29. macOS movement `/dev/cu.usbmodem1101` to `/dev/cu.usbmodem101` requires no project edit.
30. Equivalent Windows movement such as COM3 to COM5 requires no project edit.
31. Resolved port exists in memory only.
32. `.cbp` and `sketch.yaml` are unchanged solely because the port moved.
33. Upload command contains the literal current port.
34. Upload uses quoted absolute `--input-dir` and works when the project path contains spaces.
35. Upload does not change Code::Blocks global CWD.
36. Upload does not compile and does not pass `--libraries`.
37. Upload reuses the existing artifact.
38. Successful upload log presentation is runtime-verified on Windows; stdout/stderr forwarding paths are code-inspected (stdout->Logger::info, stderr->Logger::error); actual failure-output runtime verification is deferred; real child exit status is reported in the dedicated Arduino Upload log.
39. A second hardware action cannot overlap an active Upload.
40. Ordinary non-Arduino projects do not gain Arduino hardware behavior.

### Run and Build-and-Run integration (Runner integration)

Generic Runner seam acceptance criteria (non-Arduino):

- No accepting Runner: conventional Run/Build-and-Run behavior remains unchanged (including conventional zero-source refusal).
- Accepted direct Run: `Prepare(project, target, cbRunnerLog*)` is called exactly once; if it returns `Handled`, `Run()` is called exactly once; no Build; no `DoRunQueue(...)` reached for the conventional host executable.
- Accepted direct-Run Runner lifecycle regression: after any accepted direct-Run Runner outcome (Handled/Busy/Unavailable/Failed as applicable), temporary `CurrentlyCompilingTarget` state must not remain stale; the project must remain closable and Code::Blocks must be able to exit normally; conventional `DoRunQueue(...)` host execution must remain suppressed once Runner-owned dispatch has been selected.
- Accepted zero-source direct Run: same `Prepare`/`Run` semantics; `ProjectHasDebuggeeSources()` behavior remains unchanged for the conventional host refusal path.
- Accepted Runner busy/refused/failure: `Prepare(...)` returns Busy/Unavailable/Failed and `Run()` is not called; no conventional host fallback occurs.
- Accepted Build-and-Run: successful Build executes exactly once, then `Prepare(...)` is called exactly once and (if successful) `Run()` is called exactly once; conventional host execution does not occur.
- Accepted Build-and-Run: failed or cancelled Build does not invoke `Prepare(...)`/`Run()` and must not run the conventional host executable.
- Runner disappearance after acceptance must not cause conventional host fallback.
- If multiple Runners accept, deterministic selection is used and only one Runner's `Prepare`/`Run` sequence is invoked.

41. Arduino-managed project + Arduino Runner available:
   - `Prepare(...)` establishes the prepared Upload operation state; `Run()` starts the prepared Upload (no compile, no conventional host executable launch).
   - Build and Run builds exactly once, then calls `Prepare(...)` and `Run()` only after successful Build.
   - failed/cancelled Build does not invoke the Runner.
42. Arduino-managed project + Runner absent:
   - Build continues to work (custom build path unchanged).
   - Run/Build and Run refuse safely without falling through to conventional host execution.
43. Runner busy/refused/failure:
   - no conventional host executable fallback occurs.
44. Ordinary projects remain unchanged:
   - source projects run as before;
   - zero-source projects remain non-runnable as before.
45. Debug remains unchanged/unavailable for the Arduino v4.4 integration.

### Serial Monitor and recording (deferred to v4.4.1)

Serial Monitor and recording acceptance criteria (Steps 12B through 12H) are owned by v4.4.1; v4.4 excludes monitor functionality.

### Regression

56. Existing AVR GCC wizard/profile remains functional.
57. Ordinary GCC projects remain unaffected.
58. `AllowBuildWithoutSources` remains opt-in and generic.
59. Ordinary Run/Debug behavior remains unchanged; Arduino-managed projects with Arduino Runner support Run and Build-and-Run uploads while Debug remains unsupported.
60. Compile-current-file remains deferred and unchanged.

---

## 12. Rejected approaches

- Restore or adapt the pre-v3.5 Arduino wizard.
- Treat `arduino-cli` as a per-file GCC-like compiler.
- Add `.ino` to `FileTypeOf()`.
- Add dummy `.cpp` files to satisfy source detection.
- Do not change `ProjectHasDebuggeeSources()` semantics or weaken its conventional gating behavior.
- Runner acceptance is an independent execution capability checked before applying the conventional Run refusal; Debugger paths remain unchanged.
- Modify `DirectCommands`, `CompileFileDefault`, or `GetMakeCommandFor` for Arduino.
- Put Arduino hardware semantics in `CompilerGCC`.
- Add a public Compiler SDK executable-resolution API solely for v4.4 Arduino integration.
- Extract/refactor `Compiler::IsValid()` path-resolution logic for Arduino-only needs (or make `IsValid()` delegate to such a resolver).
- Recognize Arduino Upload by inspecting command text.
- Generate an Upload build target in the final wizard.
- Add a generic build-target interception/veto framework solely to retain Upload in the ordinary target selector.
- Use `ARDUINO_PORT`, `$(ARDUINO_PORT)`, environment injection, or macro injection.
- Rewrite FQBN because a different board is connected.
- Persist current port addresses.
- Scan hardware through WMI, IOKit, `/dev`, or custom USB watchers.
- Host monitor through a build target, Tools+, or redirected `arduino-cli monitor`.
- Use process-wide CWD changes for plugin Upload.
- Download Arduino CLI on Windows.
- Vendor cores or automatically download arbitrary libraries.
- Add debugging or simulation to v4.4.
- Do not add a persistent `allow_run_without_debuggee_sources`-style project option; Run capability is determined by Runner acceptance (Arduino Runner + Extensions marker), not by a new Run opt-in boolean.
- Do not pass a borrowed `cbRunnerLog*` pointer into a potentially asynchronous execution phase (Run) and retain it beyond `Prepare(...)` return.
- Do not route Runner execution output through the borrowed preparation log sink.

---

## 13. Risks and maintenance boundaries

- Packaging audit (source-level) recorded:
  - macOS: Autotools integration includes the compiled Arduino plugin, Arduino plugin resource archive, Arduino wizard resources/templates, Arduino CLI compiler XML definitions, and the Runner SDK implementation/headers; the normal `make install` and application-bundle flow includes these components.
  - Windows: the wx33_64 Code::Blocks project and update scripts include the Arduino plugin DLL, Arduino plugin resource archive, Arduino wizard resources/templates, Arduino CLI compiler XML definitions, and Runner-enabled `codeblocks.dll`.
  - Packaging limitations: scripts validate only broadly (e.g., core app + plugins dir existence) and do not independently verify every Arduino artifact is present in final release installers/archives; notably Windows `arduino.zip` depends on building the Arduino target before `update.bat`, and macOS optional configure flags can omit required components (e.g., disabling scripted wizard or the compiler plugin). The audit was not a final installer/distribution validation.
- The compiler profile must not grow normal GCC compile/link templates.
- Build-path working-directory assumptions remain relevant for relative Build paths.
- Plugin Upload avoids those assumptions with absolute `--input-dir`.
- Removing Upload from the ordinary target selector is an intentional consequence of Code::Blocks’ current build-target ownership model (execution through `CompilerGCC` command generation/execution), not an arbitrary UX decision.
- Maintenance note (narrow and v4.4-specific): the compiled runtime Arduino plugin at `src/plugins/arduino/`’s private executable resolver intentionally mirrors the small candidate-order behavior of `Compiler::IsValid()` (Program C). Duplication is accepted in v4.4 to avoid changing central compiler SDK behavior. If `Compiler::IsValid()` path semantics change in the future, the plugin resolver should be reviewed.
- CLI detection and validity remain distinct; an empty master path during initialization is not a wizard success.
- `sketch.yaml` parsing must fail clearly on missing/invalid `default_fqbn`.
- JSON parsing must tolerate missing optional fields and reject malformed discovery output.
- A matching FQBN identifies binary compatibility, not a unique physical board. Multiple matches require selection.
- Upload without prior Build fails because the artifact directory is absent; the plugin does not chain compile.
- Arduino CLI child-tool behavior with direct absolute executable invocation must be verified on Windows and macOS without preemptive global PATH mutation.
- `PipedProcess` working-directory arguments must remain unused by the plugin unless their global-CWD behavior is fixed generically.
- Hardware actions are single-flight.
- Active-upload shutdown ownership remains a known, unverified edge case; normal completed-upload shutdown is runtime-verified.
- Runner `Accepts(...)` may be called from hot `OnUpdateUI()` paths and therefore must remain cheap and side-effect-free.
- Runner acceptance and Runner execution are separate stages; acceptance establishes routing ownership.
- Existing `CompilerGCC` continuation uses a consume-before-dispatch pattern (`ClearRunAfterCompileContinuation()` before calling `RunPrepared(...)`) and a success guard based on `m_LastExitCode == 0`; Runner handling should mirror these semantics rather than invent a new build-success definition.
- `KillProcess()` clears conventional pending execution state via `ClearRunAfterCompileContinuation()`; Runner pending state must be cleared on the same cancellation lifecycle.
- Runner must never be represented ambiguously as conventional `Run() == 0 -> DoRunQueue(...)` host execution success.
- Runner disappearing during an in-flight Build-and-Run must not cause a fallback to conventional host executable execution. If the Runner becomes unavailable, the run/upload must be skipped with a clear Runner-side refusal/error.
- Multiple Runners may legitimately accept the same project; v4.4 must handle that condition deterministically, but any temporary deterministic rule used by v4.4 must not accidentally become the permanent Runner-selection UX contract (explicit Runner-selection UX remains deferred until a real project type intentionally supplies multiple meaningful Runners).
- Runner “handled/refused” status must be interpreted strictly as “do not queue conventional DoRunQueue host execution” when handled.
- A Runner failure (immediate error or async busy/refused) must never fall through to conventional executable launch.
- Runner registration/unregistration must not leave stale Runner pointers; lookups during the run continuation must be safe against Runner lifecycle changes.
- Serial recording is user data and will survive Clean (v4.4.1 scope).

---

## 14. Testing infrastructure qualification

Repository investigation found no existing focused C++ unit/integration test infrastructure directly covering `CompilerGCC` Run and Build-and-Run routing semantics (including `DoRunQueue(...)` reachability and post-build continuation dispatch).

Existing bounded “script plugin” test infrastructure was identified as a possible harness precedent:

- `src/scripts/tests/script_test_plugin.script`
- `src/scripts/tests/test_base.script`

However, this plan does not assume scripting bindings exist (or will exist) for any future C++ Runner API. The precise bounded test Runner mechanism remains an implementation decision.

Investigation conclusion:
- script-based test plugin infrastructure exists;
- no existing `cbRunner` scripting bindings were found;
- therefore adding `cbRunner` scripting bindings solely for the direct-Runner proof is rejected as disproportionate;
- creating a disposable compiled mock Runner plugin is also rejected as duplicative of the production plugin lifecycle;
- the first concrete Runner proof used the real production `src/plugins/arduino/` Runner rather than disposable mock infrastructure.
  - production plugin registration/unregistration;
  - real Extensions-based acceptance;
  - Runner-aware UI capability;
  - virtual `All` -> `target == nullptr` behavior;
  - nullable target support;
  - caller-provided `cbRunnerLog`;
  - synchronous `Prepare()` / execution `Run()` split;
  - Build-log handoff output;
  - no-fallback Runner ownership.

Direct-Run lifecycle defect isolation debugging method (focused regression):
the Windows defect was isolated using the production Arduino Runner reduced to an inert Handled sequence (real Runner registration + real Arduino project acceptance, with `Prepare()` returning `Handled` immediately and `Run()` returning `Handled` immediately).
The decisive A/B test changed only the Runner acceptance gate (`Accepts()` false vs true): false triggered the conventional zero-source refusal and normal shutdown, while true triggered inert Runner dispatch and the shutdown failure.
The generic `CurrentlyCompilingTarget` cleanup correction restored normal shutdown, providing a narrowly scoped regression test without creating a separate mock Runner plugin or any scripting test infrastructure.

## 15. Done when

A real Arduino project can be created, edited, built, cleaned, and uploaded entirely from Code::Blocks.

The build path remains the generic Code::Blocks custom-build pipeline:

- `CompilerGCC` validates the `arduino-cli` profile;
- `AllowBuildWithoutSources` permits a sketch project with no `ftSource` unit;
- `arduino-cli compile` builds the sketch and project-local libraries;
- compile diagnostics remain clickable;
- Build works with no board connected.

The hardware path belongs to the compiled runtime Arduino plugin (`src/plugins/arduino/`):

- the project is recognized by explicit Extensions metadata;
- persistent FQBN comes from `sketch.yaml`;
- current hardware comes from `arduino-cli board list --format json`;
- ambiguous or incompatible boards are not guessed;
- Prepare(...) performs synchronous Runner setup and emits the visible handoff through the caller-provided `cbRunnerLog` into the CompilerGCC Build log;
- Run() starts the prepared Upload using `PipedProcess` and routes asynchronous stdout/stderr plus exit status to the dedicated Arduino Upload log;
- Build-and-Run repeats the same lifecycle: after a successful Build, the selected Runner's Prepare(...) runs and (if successful) Run() starts the Upload.
- Upload uses an absolute artifact directory and current literal port;
- Upload does not compile or mutate project configuration;

The final architecture contains no generated Upload target and no `ARDUINO_PORT` macro or variable.

Simulation and source-level debugging remain outside v4.4.

---

## 16. Scope freeze

Included in v4.4:

- Arduino CLI compiler profile.
- Generic `AllowBuildWithoutSources`.
- Final Arduino wizard.
- Arduino-managed project marker.
- Toolchain and AVR core pages.
- Creation-time FQBN suggestion.
- Compiled runtime Arduino plugin (`src/plugins/arduino/`), including its private read-only configured-executable resolver.
- Generic Runner seam including caller-provided `cbRunnerLog`, synchronous `Prepare(...)`, and potentially asynchronous parameterless `Run()`; ArduinoRunner owns Run/Build-and-Run Upload execution;
- A discoverable Arduino Upload alias may remain if it calls the same Runner-owned execution logic.
- Step 12A's inert dockable Arduino Serial Monitor pane exists in the tree as a development artifact, but v4.4 ships without Serial Monitor functionality.

Deferred:

- simulation;
- source-level debugging;
- plotting and protocol interpretation;
- per-line timestamps and file rotation;
- Library Manager and automatic library downloads;
- Serial Monitor implementation (standalone connect/send/receive + project-associated assistance as specified in v4.4.1);
- Serial Monitor recording + sidecar JSON metadata + standalone recording destination open-decision resolution;
- Upload coordination with the monitored serial connection (disconnect/reacquire policy deferred to v4.4.1);
- multiple monitor sessions;
- background USB watching;
- physical-device identity database;
- automatic reconnect after unexpected disconnect;
- serial scripts/macros;
- `.gitignore` editing;
- Compile-current-file routing changes.
