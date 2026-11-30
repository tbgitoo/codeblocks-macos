# Code::Blocks v4.4 - Arduino wizard and Arduino CLI integration

## Status

Implementation is in progress.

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
  - Wizard ordering: Toolchain -> AVR core -> Connected-board placeholder -> Compiler.
- M5 creation-time connected-board discovery + FQBN selection implemented and runtime-verified on Apple Silicon macOS:
  - connected Mega recognized as `arduino:avr:mega` (port displayed as `/dev/cu.usbmodem2101` for creation-time discovery/display);
  - disconnected/no-board fallback verified: `arduino:avr:uno` (wizard allowed project creation and Build without a connected board);
  - port address is treated as transient discovery/display information and is not persisted into `sketch.yaml`.

Still to implement:

- Compiled runtime Arduino plugin at `plugins/arduino/`, including its private configured-`arduino-cli` executable resolver.
- Compiled runtime Arduino plugin at `plugins/arduino/` owns runtime board resolution and the Upload action.
- Serial Monitor pane and recording.

The legacy Arduino wizard retired in v3.5 remains retired. The existing AVR GCC wizard and `avr-gcc` compiler profile remain unchanged.

## Architectural decision

v4.4 has separate responsibilities for BUILD (generic compilation) and RUN (runtime hardware execution delegation). The RUN portion is handled through a small generic Alternative Run Provider boundary, with the runtime hardware execution owned by the compiled runtime Arduino plugin at `plugins/arduino/`.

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
            Generic Alternative Run Provider seam
                |
                +-- Arduino provider in plugins/arduino/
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
                    +-- Alternative Run Provider
                            |
                            +-- Arduino Run = upload artifact
```

### Alternative Run Provider decision (investigation result recorded)
The desired model “Build and Run == Build + upload (provider-owned)” is supported through a small generic Alternative Run Provider seam.

- No persistent project option such as `allow_run_without_debuggee_sources` is added.
- The existing Arduino-managed project identity marker in `.cbp` `Extensions` remains the only persistent identity used for Arduino-provider recognition.
- If an Alternative Run Provider accepts the project, the provider owns Run/Build-and-Run execution; provider failure/refusal must never fall back to conventional host executable launch.

Architectural invariant (required):
- Alternative Run *handled* means conventional host-run queuing is not performed (i.e., provider-handled execution must not be interpreted as conventional `Run() == 0 -> DoRunQueue(...)` success).
- If the provider fails/refuses/busy after accepting, conventional host execution must still not occur.
- Ordinary projects remain unchanged; ordinary zero-source projects remain non-runnable.

This split is final for v4.4:

- `CompilerGCC` remains generic.
- Arduino hardware operations do not run as build targets.
- The final design has no `ARDUINO_PORT` variable or `$(ARDUINO_PORT)` macro.
- The final wizard does not generate an `Upload` target.

Investigation result (retaining visible “Upload” as a normal `ProjectBuildTarget` was attractive but unsupported):
Code::Blocks routes normal Build execution through `CompilerGCC`’s target command queue. The only relevant build/target hooks identified (`cbEVT_BUILDTARGET_SELECTED`, `cbEVT_COMPILER_STARTED`, `cbEVT_COMPILER_FINISHED`) are notification-only and do not provide veto/capture/replacement semantics before `CompilerGCC` commits to generating and running the selected target’s commands. Therefore v4.4 does not keep “Upload” as a normal `ProjectBuildTarget`, even if it remains visually named in historical templates.

Batch-build consequence and no-plugin behavior:
- Because v4.4’s wizard does not generate a final `Upload` build target, headless invocations like `codeblocks --build --target Upload ...` are not part of the v4.4 Arduino architecture. Arduino hardware execution is primarily exposed through Run and Build-and-Run via the Alternative Run Provider, with an explicit Arduino Upload UI alias optional if it calls the same provider-owned execution logic.
- If `plugins/arduino/` is missing/unavailable, Build/Clean/Rebuild remain normal custom-build behavior; no Upload hardware action is available, and nothing falls through to an inherited or malformed `Upload` make command.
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
- Arduino-managed projects with an Alternative Run Provider available may support Run and Build-and-Run via provider-owned upload, without adding any `allow_run_without_debuggee_sources` project option.

### 1.3 Verified Change 1 behavior

Runtime checks passed for:

1. Ordinary empty project with flag absent: build refused and no process started.
2. Custom-build empty project with flag absent: custom command did not run.
3. Custom-build zero-unit project with flag enabled: custom command ran.
4. Save/close/reopen preserved the property.
5. Batch build reached the custom command.
6. Invalid compiler still blocked execution.
7. Run and Debug remained refused for ordinary zero-source projects (Arduino-managed Run/Build-and-Run is handled by the Alternative Run Provider seam, not by `AllowBuildWithoutSources`).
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

No changes to `Compiler::IsValid()` are planned. The compiled runtime Arduino plugin at `plugins/arduino/` privately resolves the configured `arduino-cli` executable by mirroring the *existing* `Compiler::IsValid()` Program C candidate order (master/bin, master/, ExtraPaths), using only existing getters and the MacrosManager macro replacement step, then testing with `wxFileExists(...)`.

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
    connected project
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

The wizard writes a minimal plugin-owned subtree under `.cbp` `Extensions` to indicate that the project is managed by the Arduino CLI integration. The compiled runtime Arduino plugin at `plugins/arduino/` reads this marker.

The exact XML spelling is implementation-defined, but its purpose is only project identity. It must not duplicate:

- FQBN;
- current port;
- baud;
- recording state.

Existing precedents include `cbProject::AddToExtensions(...)`, the Qt wizard, and extension parsing by plugins such as envvars.

If the compiled runtime Arduino plugin at `plugins/arduino/` is unavailable, the project remains a normal custom-build project and Build/Clean/Rebuild continue to work. Hardware actions are unavailable.

---

## 4. Wizard

The scripted wizard is a project generator. It does not remain active after project creation and does not own runtime Upload or Serial Monitor behavior.

### 4.1 Current landed wizard

The landed script currently:

- shows introduction, project path, and compiler pages;
- generates `<name>.ino` and `sketch.yaml`;
- creates `libraries/`;
- sets `SetMakefileCustom(true)`;
- sets `SetAllowBuildWithoutSources(true)`;
- creates commands-only Build and historical proof Upload targets;
- clears project/target `AskRebuildNeeded`;
- configures Clean and DistClean;
- keeps `.ino` outside `FileTypeOf()`.

The landed Upload target and `$(ARDUINO_PORT)` command are historical M1 scaffolding and must be removed from the final v4.4 wizard. The “retain Upload as a normal ProjectBuildTarget” UX was investigated and rejected because there is no clean pre-dispatch hook to let `plugins/arduino/` own Upload execution before `CompilerGCC` commits to generating/executing the selected target’s command queue.

### 4.2 Required final v4.4 SetupProject

The final wizard must:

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

The final wizard must not:

- create an Upload target;
- mention or generate `ARDUINO_PORT`;
- manage runtime hardware state;
- implement Upload execution;
- implement Serial Monitor behavior.

### 4.3 Remaining wizard pages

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

## 5. Compiled runtime Arduino plugin (`plugins/arduino/`)

The compiled runtime Arduino plugin at `plugins/arduino/` (plugin name: `arduino`) owns all post-creation hardware behavior during the IDE session.
This is NOT the scripted project wizard at `src/plugins/scriptedwizard/resources/arduino/`, which runs only during File -> New -> Project.

### 5.1 Initial UI

Arduino hardware execution is available through the normal Code::Blocks Run and Build-and-Run actions via the Alternative Run Provider seam.

Optionally (for discoverability), the plugin may also expose an Arduino-specific UI alias conceptually equivalent to:

```text
Run / Build and Run (provider-owned)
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

### 5.3 Provider-owned Run / Upload operation

Run (Arduino v4.4 implementation) uploads the existing build artifact and never compiles. An explicit Arduino Upload UI alias (if present) must call the same provider-owned execution logic.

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

Upload streams raw Arduino CLI / avrdude stdout and stderr to a visible plugin or application log and reports the actual exit status. Upload output is not fed through compiler diagnostic regexes.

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

The macOS Upload proof remains historical evidence. The final plugin-owned Upload path is not yet implemented.

---

## 8. Serial Monitor and recording

The future Serial Monitor belongs in the compiled runtime Arduino plugin at `plugins/arduino/` and reuses the same board resolver.

It is not:

- a build target;
- Tools+;
- `arduino-cli monitor` hosted in a terminal;
- `IO::Execute`;
- `DirectCommands`.

The pane opens the resolved serial port directly and provides:

- one project-bound monitor session;
- baud selection based on `arduino-cli monitor -p <port> --describe`;
- line endings: None, LF, CR, CRLF;
- incoming display;
- separate Send operation;
- interval recording of incoming bytes only.

Recording requirements remain:

- recording starts off;
- each on-transition exclusively creates a new file under `serial-logs/`;
- off flushes and closes the file without closing the port;
- transmitted bytes and status text are not recorded;
- pre-upload and post-upload intervals use different files;
- sidecar JSON stores start/end time, project, FQBN, resolved port, baud, line ending, and filename;
- display retains the most recent 1,048,576 characters;
- trimming display does not truncate recording;
- write failure stops recording but keeps the port connected when possible;
- unexpected disconnect closes the file and waits for explicit Connect;
- Clean does not remove `serial-logs/`.

Upload while monitor is connected:

1. Save monitor state.
2. Flush and close active recording.
3. Close serial handle.
4. Resolve board again.
5. Upload existing artifact.
6. Resolve again after upload.
7. Reconnect at previous baud/line ending.
8. If recording was active, create a new recording file.

Serial Monitor remains not implemented.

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
| `src/plugins/compilergcc/compilergcc.cpp` | Generic source-gate checks plus Alternative Run Provider handoff integration; no Arduino hardware logic. |
| `src/sdk/scripting/bindings/scriptbindings.cpp` | Project scripting bindings including `AllowBuildWithoutSources` and Extensions helper. |
| `plugins/arduino/` | Compiled runtime Arduino hardware operations (plugin name: `arduino`): project recognition, board discovery, FQBN reconciliation, port resolution, Upload action, and later Serial Monitor/recording. Also includes plugin build/install integration (Automake `Makefile.am`, `SUBDIRS`, `configure.ac` registration where required, and platform packaging resources) as a normal compiled-plugin component. |
| `src/include/pipedprocess.h`, `src/sdk/pipedprocess.cpp` | Existing process infrastructure reused by plugin. |

Unchanged in intent:

- `DirectCommands`;
- `CompileFileDefault`;
- `FileTypeOf`;
- `ProjectHasDebuggeeSources`;
- `GetMakeCommandFor`.

`Compiler::IsValid()` preserves behavior unchanged; the compiled runtime Arduino plugin at `plugins/arduino/` privately mirrors its Program C candidate order (read-only, no SDK change).

---

## 10. Milestones

| Milestone | Objective | Status |
|---|---|---|
| M1 | Prove compiler profile, custom Build, zero-`ftSource` path, diagnostics, and physical upload mechanics. | Build path complete. Historical Upload proof complete; dispatch mechanism superseded. |
| M2 | Project-local StepperDriver and dependency behavior. | Passed. BMP280 sibling dependency test also passed. |
| Change 1 | Generic `AllowBuildWithoutSources`. | Implemented and runtime-verified. |
| M3 | Final wizard-generated project: `.ino`, `.cbp`, `sketch.yaml`, `libraries/`, Build only, project marker. | Runtime-verified: generated project has Build only (ttCommandsOnly), no Upload target, no `ARDUINO_PORT`, virtual target `All` contains only `Build`, sketch build succeeds, and `.cbp` contains the Arduino-managed `Extensions` marker. Build-and-Run reaches the known conventional no-debuggee-source refusal until the Alternative Run Provider seam is implemented. |
| M4 | Detect/install CLI and confirm/install `arduino:avr`. | Implemented and runtime-verified on Apple Silicon macOS: existing Arduino CLI and `arduino:avr` detected successfully; missing-core detection and reinstall path also verified. |
| M5 | Creation-time board suggestion and reusable runtime board resolver. | Creation-time board discovery/selection implemented and runtime-verified on Apple Silicon macOS (connected Mega + disconnected fallback to `arduino:avr:uno`); reusable runtime board resolver remains pending. |
| M6 | Build with board unplugged and local libraries. | Passed. |
| M7 | Plugin resolves current matching hardware and uploads existing artifact with absolute `--input-dir`. | Underlying CLI semantics proven; plugin path pending. |
| M8 | Plugin-owned Serial Monitor, recording, upload boundary. | Not implemented. |
| M9 | Clean preserves `libraries/` and `serial-logs/`; ordinary AVR/GCC behavior remains unaffected. | Clean/library preservation partly passed; remaining regression checks pending. |

### Next implementation order

1. Implement the generic Alternative Run Provider seam and prove it with a bounded non-Arduino test provider:
   - validate provider acceptance allows Build-and-Run to proceed through the existing Build path;
   - validate provider handling replaces the conventional Run continuation (no host executable is queued);
   - validate failure/cancellation does not fall back to conventional host execution.
2. Add compiled runtime Arduino plugin skeleton under `plugins/arduino/` (plugin name: `arduino`) and integrate it as a normal compiled Code::Blocks plugin:
   - investigate and update the plugin’s Automake `Makefile.am` / `SUBDIRS` / `configure.ac` registration as required by this repository’s build system
   - ensure normal platform packaging/resource registration so the plugin is built/installed/loaded like neighboring compiled plugins
3. In the compiled runtime Arduino plugin at `plugins/arduino/`, add the private configured-executable resolver:
   - `CompilerFactory::GetCompiler("arduino-cli")`
   - `GetPrograms().C`, `GetMasterPath()`, `GetExtraPaths()`
   - mirror the `Compiler::IsValid()` candidate order for Program C
   - apply MacrosManager macro replacement before `wxFileExists(...)`
   - no SDK modifications and no compiler/environment/process mutation
4. Add board-list execution, JSON parsing, and runtime resolver.
5. Add provider-owned Run behavior in the compiled runtime Arduino plugin (`plugins/arduino/`), where Run means “upload the existing artifact”:
   - resolved CLI executable
   - literal resolved `port.address`
   - absolute `--input-dir` build artifact path
   - `PipedProcess`
6. Runtime acceptance on Windows and macOS:
   - Run = upload existing artifact (no compile, no host executable launch)
   - Build and Run = Build exactly once, then upload via the provider
   - successful Build triggers provider exactly once
7. Implement Serial Monitor and recording.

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

17. Compiled runtime Arduino plugin (`plugins/arduino/`) private resolver resolves the Homebrew layout to `/opt/homebrew/bin/arduino-cli` using Program C and master/bin candidate order.
18. Compiled runtime Arduino plugin (`plugins/arduino/`) private resolver resolves the Windows direct-master layout to `<master>/arduino-cli.exe` (master/bin candidate checked first; then master/<programC>).
19. Compiled runtime Arduino plugin (`plugins/arduino/`) private resolver supports `ExtraPaths` candidate order, mirrors `Compiler::IsValid()` Program C candidate ordering, and is read-only (no compiler/project/environment/process mutation).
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
38. stdout/stderr are visible and real child exit status is reported.
39. A second hardware action cannot overlap an active Upload.
40. Ordinary non-Arduino projects do not gain Arduino hardware behavior.

### Run and Build-and-Run integration (Alternative Run Provider)

41. Arduino-managed project + Arduino Alternative Run Provider available:
   - Run invokes the provider-owned upload (no compile, no conventional host executable launch).
   - Build and Run builds exactly once, then invokes the provider only after successful Build.
   - failed/cancelled Build does not invoke the provider.
42. Arduino-managed project + provider absent:
   - Build continues to work (custom build path unchanged).
   - Run/Build and Run refuse safely without falling through to conventional host execution.
43. Provider busy/refused/failure:
   - no conventional host executable fallback occurs.
44. Ordinary projects remain unchanged:
   - source projects run as before;
   - zero-source projects remain non-runnable as before.
45. Debug remains unchanged/unavailable for the Arduino v4.4 integration.

### Serial Monitor and recording

46. Monitor uses the same resolver.
47. One project-bound session is supported.
48. Baud and line ending are user-controlled.
49. Incoming bytes display and Send is independent.
50. Recording captures incoming bytes only.
51. Each interval creates a new file and sidecar.
52. Upload closes/reopens monitor correctly and separates recording files.
53. Unexpected disconnect closes current file and does not auto-reconnect.
54. Display bound does not truncate recording.
55. Shutdown flushes, closes, and joins safely.

### Regression

56. Existing AVR GCC wizard/profile remains functional.
57. Ordinary GCC projects remain unaffected.
58. `AllowBuildWithoutSources` remains opt-in and generic.
59. Ordinary Run/Debug behavior remains unchanged; Arduino-managed projects with Alternative Run Provider support Run and Build-and-Run uploads while Debug remains unsupported.
60. Compile-current-file remains deferred and unchanged.

---

## 12. Rejected approaches

- Restore or adapt the pre-v3.5 Arduino wizard.
- Treat `arduino-cli` as a per-file GCC-like compiler.
- Add `.ino` to `FileTypeOf()`.
- Add dummy `.cpp` files to satisfy source detection.
- Do not change `ProjectHasDebuggeeSources()` semantics or weaken its conventional gating behavior.
- Alternative Run Provider acceptance is an independent execution capability checked before applying the conventional Run refusal; Debugger paths remain unchanged.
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
- Do not add a persistent `allow_run_without_debuggee_sources`-style project option; Run capability is determined by Alternative Run Provider acceptance (Arduino provider + Extensions marker), not by a new Run opt-in boolean.

---

## 13. Risks and maintenance boundaries

- The compiler profile must not grow normal GCC compile/link templates.
- Build-path working-directory assumptions remain relevant for relative Build paths.
- Plugin Upload avoids those assumptions with absolute `--input-dir`.
- Removing Upload from the ordinary target selector is an intentional consequence of Code::Blocks’ current build-target ownership model (execution through `CompilerGCC` command generation/execution), not an arbitrary UX decision.
- Maintenance note (narrow and v4.4-specific): the compiled runtime Arduino plugin at `plugins/arduino/`’s private executable resolver intentionally mirrors the small candidate-order behavior of `Compiler::IsValid()` (Program C). Duplication is accepted in v4.4 to avoid changing central compiler SDK behavior. If `Compiler::IsValid()` path semantics change in the future, the plugin resolver should be reviewed.
- CLI detection and validity remain distinct; an empty master path during initialization is not a wizard success.
- `sketch.yaml` parsing must fail clearly on missing/invalid `default_fqbn`.
- JSON parsing must tolerate missing optional fields and reject malformed discovery output.
- A matching FQBN identifies binary compatibility, not a unique physical board. Multiple matches require selection.
- Upload without prior Build fails because the artifact directory is absent; the plugin does not chain compile.
- Arduino CLI child-tool behavior with direct absolute executable invocation must be verified on Windows and macOS without preemptive global PATH mutation.
- `PipedProcess` working-directory arguments must remain unused by the plugin unless their global-CWD behavior is fixed generically.
- Hardware actions are single-flight.
- Provider disappearing during an in-flight Build-and-Run must not cause a fallback to conventional host executable execution. If the provider becomes unavailable, the run/upload must be skipped with a clear provider-side refusal/error.
- Multiple Alternative Run Providers accepting the same project must be resolved deterministically (priority or registration order) to avoid ambiguous behavior.
- Alternative Run “handled/refused” status must be interpreted strictly as “do not queue conventional DoRunQueue host execution” when handled.
- A provider failure (immediate error or async busy/refused) must never fall through to conventional executable launch.
- Provider registration/unregistration must not leave stale provider pointers; lookups during the run continuation must be safe against provider lifecycle changes.
- Serial recording is user data and survives Clean.

---

## 14. Done when

A real Arduino project can be created, edited, built, cleaned, uploaded, monitored, commanded, and used for bounded serial-data acquisition entirely from Code::Blocks.

The build path remains the generic Code::Blocks custom-build pipeline:

- `CompilerGCC` validates the `arduino-cli` profile;
- `AllowBuildWithoutSources` permits a sketch project with no `ftSource` unit;
- `arduino-cli compile` builds the sketch and project-local libraries;
- compile diagnostics remain clickable;
- Build works with no board connected.

The hardware path belongs to the compiled runtime Arduino plugin (`plugins/arduino/`):

- the project is recognized by explicit Extensions metadata;
- persistent FQBN comes from `sketch.yaml`;
- current hardware comes from `arduino-cli board list --format json`;
- ambiguous or incompatible boards are not guessed;
- Run (provider-owned) invokes the configured absolute CLI executable and uploads the existing artifact;
- Build and Run delegates to the Alternative Run Provider after a successful Build;
- Upload uses an absolute artifact directory and current literal port;
- Upload does not compile or mutate project configuration;
- Serial Monitor later reuses the same resolver.

The final architecture contains no generated Upload target and no `ARDUINO_PORT` macro or variable.

Simulation and source-level debugging remain outside v4.4.

---

## 15. Scope freeze

Included in v4.4:

- Arduino CLI compiler profile.
- Generic `AllowBuildWithoutSources`.
- Final Arduino wizard.
- Arduino-managed project marker.
- Toolchain and AVR core pages.
- Creation-time FQBN suggestion.
- Compiled runtime Arduino plugin (`plugins/arduino/`), including its private read-only configured-executable resolver.
- Generic Alternative Run Provider seam and Arduino provider-owned Run/Build-and-Run uploads;
- A discoverable Arduino Upload alias may remain if it calls the same provider-owned execution logic.
- One project-bound Serial Monitor pane.
- Baud and line-ending selection.
- Incoming-byte interval recording and sidecar metadata.
- Upload release/reacquire behavior.

Deferred:

- simulation;
- source-level debugging;
- plotting and protocol interpretation;
- per-line timestamps and file rotation;
- Library Manager and automatic library downloads;
- multiple monitor sessions;
- background USB watching;
- physical-device identity database;
- automatic reconnect after unexpected disconnect;
- serial scripts/macros;
- `.gitignore` editing;
- Compile-current-file routing changes.
