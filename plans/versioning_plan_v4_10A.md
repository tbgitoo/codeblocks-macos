# Code::Blocks v4.10A — Circuit Playground Express in the Arduino project wizard

**Status:** **COMPLETE (macOS)** — M1–M3 **2026-12-24**; hardware **CPX / Mega / offline Uno** **(U)**; Win/Linux **static review only**. Publication **tag pending**. Index: [versioning_plan.md](versioning_plan.md). **Depends on:** Arduino CLI project wizard and Runner work from [versioning_plan_v4_4.md](versioning_plan_v4_4.md) and Serial Monitor from [versioning_plan_v4_4_1.md](versioning_plan_v4_4_1.md). **Does not modify** the separate **AVR Project** wizard documented in [versioning_plan_v4_10.md](versioning_plan_v4_10.md) (`avr-gcc` / `resources/avr/`).

**Guiding question:** what is the smallest change to the **existing** **File → New → Project → Arduino project** wizard so a beginner can create, **Build**, and **Run**-upload firmware to an **Adafruit Circuit Playground Express (CPX)** on a installed Code::Blocks distribution — using the same `arduino-cli` workflow already proven for **Arduino Mega 2560** — without manual `sketch.yaml` edits, without a new wizard, and without regressing AVR Arduino boards?

Evidence tags: **(S)** repository source; **(U)** user/runtime or hardware experiment; **(P)** planned implementation; **(R)** milestone verification required; **(DEF)** deferred outside v4.10A.

---

## 1. Release objective

Extend the **Arduino project wizard** (`src/plugins/scriptedwizard/resources/arduino/`) so that:

1. A connected **Circuit Playground Express** can be discovered and selected (FQBN preserved in generated `sketch.yaml`).
2. The wizard installs or verifies the **Arduino core implied by that FQBN** (`arduino:samd` for the verified CPX FQBN), not only `arduino:avr`.
3. Generated projects **Build** via the existing custom command `arduino-cli compile …` and **upload** via existing **ArduinoRunner** + **Run** / **Build and Run** — unchanged at the C++ plugin layer unless testing proves otherwise.
4. **Arduino Mega / Uno** (AVR) flows remain working, including **offline** projects when the user explicitly chooses **Arduino Uno (offline project)** (`arduino:avr:uno`).

The user must not need a Code::Blocks source tree, manual ARM toolchain setup, manual `arduino-cli` after project creation, or UF2 copying. **FQBN must never be silently replaced** (e.g. CPX → Uno).

---

## 2. Verified experimental baseline **(U)**

Hardware: **Adafruit Circuit Playground Express**, **Apple Silicon Mac**, **`arduino-cli`** (user environment).

| Item | Verified result |
|------|-----------------|
| Detection | `arduino-cli board list` → **Adafruit Circuit Playground Express**, FQBN **`arduino:samd:adafruit_circuitplayground_m0`**, port e.g. **`/dev/cu.usbmodem101`** |
| Core | **`arduino:samd`** installed with `arduino-cli core install arduino:samd` — **no Adafruit additional package index required** for this configuration |
| Installed cores observed | `arduino:avr` 1.8.8, `arduino:samd` 1.8.14 |
| Compile | `arduino-cli compile --fqbn arduino:samd:adafruit_circuitplayground_m0 <sketch-dir>` — success (~11 KB flash, ~2.4 KB RAM) |
| Upload | `arduino-cli upload --fqbn … --port … <sketch-dir>` — ATSAMD21G18A, flash + verify OK; **D13 blink observed** |
| UF2 / CPLAYBOOT | Present in bootloader mode; **not required** for the verified CLI upload path |
| macOS USB | Initial connection blocked until **accessory authorization** changed — **OS permission**, not a wizard defect **(U)** |

**v4.10A standard FQBN for CPX acceptance:** `arduino:samd:adafruit_circuitplayground_m0` **(U)**.

**Naming trap:** `arduino-cli board listall` may list a different product **“Adafruit Circuit Playground”** as **`arduino:avr:circuitplay32u4cat`** (32u4). Documentation and wizard copy must not conflate it with **Express (SAMD)**.

---

## 3. Existing architecture and source-of-truth map **(S)**

### 3.1 Wizard (primary modification surface)

| Responsibility | Location |
|----------------|----------|
| Registration | `src/plugins/scriptedwizard/resources/config.script` — `RegisterWizard(wizProject, "arduino", …)` |
| Flow, CLI detect, board JSON parse, core install, project setup | **`src/plugins/scriptedwizard/resources/arduino/wizard.script`** |
| Sketch body | `arduino/files/files-template` |
| Example `sketch.yaml` in tree (not copied verbatim to projects) | `arduino/files/sketch.yaml` (`arduino:avr:uno`) |
| UI shell | `arduino/wizard.xrc` (empty resource file **(S)**) |
| Packaged data | `arduino/Makefile.am` |

**Key global state **(S)** `wizard.script`:** `ArduinoSelectedFqbn`, `ArduinoCliExecutable`, parallel arrays `ArduinoConnectedCandidatesFqbn` / `ArduinoConnectedCandidatesDisplay`.

**Key functions **(S)**:**

| Function | Role |
|----------|------|
| `BeginWizard()` | Page order: Intro → path → **Toolchain** → **`ArduinoAvrCore`** → **Connected board** → Compiler |
| `ArduinoDetectToolchainAndConfigure()` | `Wizard.AutoDetectCompiler("arduino-cli")`; macOS Homebrew install of `arduino-cli` |
| `ArduinoDiscoverBoardsForWizard()` | `arduino-cli board list --format json`; sets `ArduinoSelectedFqbn` (auto if one candidate) |
| `OnLeave_ArduinoAvrCore()` | **AVR-only:** `core list` / `core install arduino:avr` |
| `OnLeave_ArduinoConnectedBoard()` | Multi-board `GenericSingleChoiceListPage`; **today:** invalid selection → silent `arduino:avr:uno`; zero boards / discovery failure → silent Uno copy **(S)** — **replaced by §4.0 policy** |
| `GetGeneratedFile()` | `.ino` + `sketch.yaml` with `default_fqbn: <ArduinoSelectedFqbn>` |
| `SetupProject()` | Custom makefile build: `arduino-cli compile --build-path build --libraries libraries`; extension `arduino/managed:value=true` |
| `ArduinoHasExactCore()` | Line-parses `core list` for exact `vendor:arch` token |

**Squirrel helpers:** `ArduinoRunCoreList()`, `ArduinoJsonExtract*` (board list JSON).

### 3.2 Build / compiler integration **(S)** — **no v4.10A change planned**

| Item | Location |
|------|----------|
| Compiler profile | `src/plugins/compilergcc/resources/compilers/compiler_arduino-cli.xml`, `options_arduino-cli.xml` |
| Custom build execution | `CompilerGCC` + `DirectCommands` for `ttCommandsOnly` targets **(S)** `plans/versioning_plan_v4_4.md` §1 |
| Build command | Generated in `SetupProject()` — does **not** pass `-b`; **`sketch.yaml`** in project directory supplies `default_fqbn` |

### 3.3 Upload / Run **(S)** — **no v4.10A change planned**

| Item | Location |
|------|----------|
| Runner identity | `src/plugins/arduino/ArduinoRunner.cpp` — `org.codeblocks.arduino.hardware` |
| Project marker | `Extensions/arduino/managed@value=true` (set in wizard) |
| Prepare | Read `sketch.yaml` `default_fqbn`; `board list`; match FQBN to port |
| Run | `arduino-cli upload --input-dir build -p <port>` (FQBN from project/sketch context) |
| Serial Monitor | `src/plugins/arduino/ArduinoSerialMonitorSession.cpp` + `arduino_cli_shared.cpp` |

### 3.4 Explicitly out of scope

| Item | Path | Note |
|------|------|------|
| AVR Project wizard | `resources/avr/` | **v4.10** `avr-gcc`; **unchanged** in v4.10A |

### 3.5 Architecture conclusion **(S)+(U)**

Compile and upload are already **FQBN-driven** via `arduino-cli`. The blocker for CPX is **wizard policy**: mandatory **`arduino:avr`** core step **before** board selection, **silent `arduino:avr:uno` substitution**, and user-facing **AVR-only** copy — not ArduinoRunner or compiler XML.

Discovery state is already split **(S)** via `ArduinoConnectedBoardDiscoveryFailed` vs successful parse with **zero** FQBN candidates — M1 must preserve that distinction in UI and FQBN assignment.

---

## 4. Proposed implementation scope **(P)**

### 4.0 Board selection policy **(DECIDED)**

Product-owner rules for **File → New → Project → Arduino project**. Implement in **`wizard.script`** using existing mechanisms (`ArduinoDiscoverBoardsForWizard`, `ArduinoConnectedCandidatesFqbn` / `Display`, `GenericSingleChoiceListPage`, `ArduinoConnectedBoardDiscoveryFailed`, `ArduinoSelectedFqbn`) — **no** static board catalog or new selection framework.

| Case | Required behavior |
|------|-------------------|
| **A. Exactly one board detected** | Auto-select that board; preserve its **exact** FQBN in `ArduinoSelectedFqbn` and generated `sketch.yaml`. **(S)** today: auto-select when `GetCount() == 1` — keep; ensure no later handler overwrites. |
| **B. Multiple boards detected** | User **must** choose explicitly on the existing multi-choice page. Do **not** silently use the first list item or substitute Uno. Pre-selecting list index `0` is acceptable only if leaving the page still requires a **valid** explicit selection and **OnLeave** rejects invalid indices. |
| **C. Zero boards detected** (discovery **succeeded**, empty candidate list) | Allow **offline** project creation. Present an **explicitly labeled** choice, e.g. **“Arduino Uno (offline project)”**, that the user must accept consciously. Resulting FQBN: **`arduino:avr:uno`**. Do **not** assign Uno without that labeled step (replace **(S)** info-page copy that says “A safe fallback will be used” without user action). |
| **D. Invalid selection** | Do **not** proceed (`OnLeave` returns `false`). User must correct selection. **Never** silently set `arduino:avr:uno` for invalid multi-board list index **(S)** L683–686. |
| **E. Discovery failure** | Treat separately from **C**. `ArduinoConnectedBoardDiscoveryFailed == true` **(S)** must **not** be messaged as “no hardware connected.” Show failure details (`ArduinoConnectedBoardDiscoveryFailureText` where available) and a **recovery path** (retry after fixing CLI/USB, Back/Next) **without** silently picking an incorrect board. Offline Uno (**C**) remains available only through the **labeled** offline workflow, not as an automatic substitute for a failed `board list`. |

**OQ2:** invalid multi-board selection → **block** — **DECIDED** (same as **D**).

### 4.1 Required changes (Milestone 1)

All in **`arduino/wizard.script`** unless testing proves otherwise.

| ID | Change | Rationale **(S)/(U)** |
|----|--------|------------------------|
| **R1** | **Reorder wizard pages** so **board / FQBN selection precedes** core install/check | Today `OnLeave_ArduinoAvrCore` runs before `ArduinoSelectedFqbn` is finalized **(S)** `BeginWizard` L526–528 |
| **R2** | Replace `OnLeave_ArduinoAvrCore` with **FQBN-derived core** logic | Add `ArduinoCoreFromFqbn(fqbn)` → e.g. first two colon-separated fields `arduino:samd` from `arduino:samd:adafruit_circuitplayground_m0`; reject empty/malformed FQBN |
| **R3** | Generalize `ArduinoHasExactCore` / install messages to use **dynamic core id** | Same `core update-index` + `core install <vendor:arch>` pattern as today’s AVR block **(S)** L639–656 |
| **R4** | Rename user-visible page id/copy from **AVR-only** to neutral **“Board core”** (keep Squirrel handler name or alias for scripted-wizard `OnLeave_*` wiring) | Avoid implying AVR when SAMD selected |
| **R5** | **Board selection policy A–D** | Auto one-board; mandatory multi-board choice; **labeled offline Uno** for zero candidates; block invalid selection — **never** silent Uno after CPX or bad list index **(S)** L685, silent fallbacks L546–555 |
| **R6** | **Discovery failure vs zero boards (E vs C)** | Use `ArduinoConnectedBoardDiscoveryFailed` **(S)** for failure UI/recovery; **C** = successful discovery, zero candidates → offline Uno choice only via **R5** labeled option; failure must not impersonate “no board found” |
| **R7** | Ensure `GetGeneratedFile()` still emits `default_fqbn: ` + exact selected FQBN (spaces only in YAML value, not in FQBN token) | **(S)** L725 |

**Not required for v4.10A:**

- `files-template` change **(P)** — `LED_BUILTIN` / `Serial` acceptable on CPX **(U)**.
- `SetupProject()` build/clean command change.
- `ArduinoRunner`, compiler XML, `wiz.cpp`, `macbrew` (beyond existing `arduino-cli` formula).

### 4.2 Conditional changes (only if M2 testing fails)

| Trigger | Candidate change |
|---------|------------------|
| Build ignores `sketch.yaml` on some platform | Add explicit `-fqbn` to generated `build_cmd` **(P)** |
| Upload without FQBN in CLI fails for SAMD | Append `--fqbn` to `ArduinoRunner` upload command **(S)** `ArduinoRunner.cpp` L797–799 — **contradicts default exclusion**; use only if demonstrated |
| `core list` token parsing fails for `arduino:samd` | Harden `ArduinoHasExactCore` (still script-only) |

### 4.3 Deferred **(DEF)**

| Item | Reason |
|------|--------|
| Adafruit package index / `adafruit:samd` FQBN | **(U)** not required for verified CPX path |
| Static board catalog | User constraint; discovery sufficient for CPX **(U)** |
| Separate ARM/CPX wizard | User constraint |
| UF2 upload | **(U)** CLI path sufficient |
| Third-party core matrix / auto `additional_urls` | Future extension |
| Wizard UX for macOS accessory permission | Document in release notes only **(U)** |

---

## 5. Explicit exclusions (release boundary)

Same as product brief §5: no new Runner, no UF2, no `arm-none-eabi-gcc` in Code::Blocks, no AVR wizard changes, no universal board database, no unrelated plugin work.

---

## 6. Milestones

### Milestone 1 — Generalize the Arduino wizard **(P)**

**Goal:** Configure projects for **AVR or SAMD** based on selected FQBN; CPX selectable when detected; **§4.0** board-selection rules enforced.

**Files expected to change:**

| File | Work |
|------|------|
| `src/plugins/scriptedwizard/resources/arduino/wizard.script` | **R1–R7** |
| `src/plugins/scriptedwizard/resources/arduino/README.macos.md` | Short note: CPX + core-by-FQBN **(doc, M3)** — optional in M1 |

**Implementation notes **(P)**:**

1. Implement `ArduinoCoreFromFqbn(fqbn)` returning `vendor:arch` or empty.
2. Move or duplicate core-check logic into `OnLeave_<BoardCorePage>` invoked **after** `OnLeave_ArduinoConnectedBoard` (after reorder).
3. Keep `ArduinoDetectToolchainAndConfigure` / `OnLeave_ArduinoToolchain` unchanged.
4. Preserve AVR: for `arduino:avr:mega` / `arduino:avr:uno`, core install target remains `arduino:avr`.
5. For CPX FQBN, core install target `arduino:samd` (no extra URLs per **(U)**).
6. Implement **§4.0** in `BeginWizard()` page setup and `OnLeave_ArduinoConnectedBoard()` (offline Uno via explicit choice UI, not info-page-only silent fallback).

**Verification procedure **(R)**:**

- Static review of `wizard.script` page order and handler names (scripted wizard binds `OnLeave_<PageId>`).
- **No hardware required:** grep/read tests that generated `sketch.yaml` logic uses `ArduinoSelectedFqbn` verbatim.

**Acceptance criteria:**

**FQBN / core (CPX + AVR):**

1. **(R)** With CPX connected (single-board case **A**), wizard auto-selects; `ArduinoSelectedFqbn` = `arduino:samd:adafruit_circuitplayground_m0`.
2. **(R)** Wizard derives core **`arduino:samd`** for that FQBN; install/check flow works like today’s AVR step.
3. **(R)** Generated `sketch.yaml` contains `default_fqbn: arduino:samd:adafruit_circuitplayground_m0`.
4. **(R)** Mega path still derives **`arduino:avr`** when FQBN is `arduino:avr:mega` (detected or selected).
5. **(R)** No manual compiler path configuration in wizard.
6. **(R)** No edits to `resources/avr/`, `ArduinoRunner`, or `compiler_arduino-cli.xml`.
7. **(R)** No Adafruit index wiring in M1.

**Board selection policy §4.0:**

8. **(R)** **One detected board:** automatic selection; exact FQBN preserved through project generation.
9. **(R)** **Multiple detected boards:** user must complete a valid explicit selection; FQBN matches selection; no silent Uno.
10. **(R)** **Zero detected boards:** user can proceed only by consciously choosing **Arduino Uno (offline project)** (or equivalent label); FQBN `arduino:avr:uno`; not assigned without that step.
11. **(R)** **Invalid selection:** wizard blocks forward until corrected; no silent Uno.
12. **(R)** **Discovery failure:** UI/messaging distinct from zero-board success; recovery without silently wrong FQBN; CPX (or any prior valid selection) never overwritten by Uno.
13. **(R)** **Regression:** after user selected CPX (or any non-Uno FQBN), no later wizard step rewrites FQBN to `arduino:avr:uno`.

**Dependencies:** None (implementation start).

---

### Milestone 2 — macOS end-to-end validation and AVR regression **(R)**

**Goal:** Demonstrate working CPX project from wizard on **physical hardware**; regress Mega (and Uno where practical).

**Files expected to change:** None unless **§4.2** defects found.

**CPX test script **(U)** (record evidence in this plan or release notes when executed):

1. CPX connected; macOS accessory permission allows USB **(U)**.
2. **File → New → Project → Arduino project**; complete wizard; select detected CPX (or auto-select if sole board).
3. **sketch.yaml / build-command verification (required):**
   - Open generated `sketch.yaml`; confirm **`default_fqbn: arduino:samd:adafruit_circuitplayground_m0`** (exact CPX FQBN).
   - Open `.cbp` (or project settings) **Build** command **(S)** `SetupProject()`: must be  
     `arduino-cli compile --build-path build --libraries libraries`  
     (or platform-equivalent) **without** `--fqbn` / `-fqbn`.
   - **Build** from Code::Blocks; confirm **PASS** and that compilation uses FQBN from `sketch.yaml` (log shows successful compile for SAMD/CPX, not AVR Uno).
   - **If Build fails:** diagnose root cause before changing `build_cmd`; adding `--fqbn` is **§4.2** only, not preemptive.
4. Confirm `.cbp` extension `arduino/managed`.
5. **Run** or **Build and Run** → upload log; board runs (D13 blink or wizard demo `BLINK` / Serial **9600**).
6. Optional: **View → Arduino Serial Monitor** on upload port at **9600**.

**AVR regression **(R)**:

1. **Arduino Mega 2560** connected — repeat wizard → Build → Run; FQBN `arduino:avr:mega` (or detected equivalent).
2. **Uno** — connected Uno and **offline** path: with **no** board connected (zero-board **C**), user explicitly chooses **Arduino Uno (offline project)**; `sketch.yaml` = `arduino:avr:uno`; Build succeeds.

**Record per test:** detection output, core id, `sketch.yaml`, build log excerpt, upload log excerpt, physical behavior, **PASS/FAIL/SKIP**.

**Acceptance criteria:**

1. CPX E2E **PASS** on macOS **(R)**.
2. **CPX compiles via Code::Blocks Build without `--fqbn` on the build command**; FQBN supplied only via `sketch.yaml` **(R)** — per step 3 above.
3. Physical CPX runs firmware **(R)**.
4. Mega E2E **PASS** **(R)**.
5. Offline Uno **(C)** E2E: explicit labeled choice → `arduino:avr:uno` → Build **PASS** **(R)**.
6. No manual `arduino-cli` during normal IDE use **(R)**.
7. Installed `.app` / distribution only — no source tree **(R)**.
8. No ArduinoRunner/compiler/`SetupProject` build-command changes unless **§4.2** triggered and documented after failed step 3 investigation.

**Dependencies:** M1 complete.

#### M2 verification log **(U)** — 2026-12-24

**Host:** Code::Blocks **SVN** build from `codeblocks-macos` (user `make install` workflow). **Hardware:** Adafruit Circuit Playground Express, Apple Silicon Mac. **Project:** `ada` under `~/Documents/Mathis/test_arduino/ada/`. **§4.2 changes:** none.

| Step | Evidence | Result |
|------|----------|--------|
| Wizard — single board **§4.0 A** | Board page: `/dev/cu.usbmodem101 - Adafruit Circuit Playground Express - arduino:samd:adafruit_circuitplayground_m0` (auto-selected) | **PASS** |
| Wizard — board core | Dialog: `Arduino core arduino:samd is already installed.` | **PASS** |
| `sketch.yaml` | `default_fqbn: arduino:samd:adafruit_circuitplayground_m0` | **PASS** |
| Build command | `arduino-cli compile --build-path build --libraries libraries` (no `--fqbn`) | **PASS** |
| Build | 11824 bytes (4%) program; 2452 bytes (7%) globals; maxima **262144 / 32768** (SAMD21); exit **0**, ~3 s | **PASS** |
| Upload (Run) | 11824 bytes written; verify OK; CPU reset; port `/dev/cu.usbmodem101`; exit **0** | **PASS** |
| On-device | Serial Monitor **9600**: `Hello World` from `ada.ino` / wizard template | **PASS** |
| Notes | macOS **CPLAYBOOT** “disk not ejected” notification after reset — expected; not a defect | — |

**M2 acceptance criteria (partial):**

| # | Criterion | Status |
|---|-----------|--------|
| 1 | CPX E2E macOS | **PASS** **(U)** |
| 2 | Compile without `--fqbn` (via `sketch.yaml`) | **PASS** **(U)** |
| 3 | Physical CPX runs firmware | **PASS** **(U)** |
| 4 | Mega E2E | **PASS** **(U)** |
| 5 | Offline Uno **§4.0 C** | **PASS** **(U)** |
| 6 | No manual `arduino-cli` in IDE flow | **PASS** **(U)** |
| 7 | Distribution-only (no source tree) | **SKIP** — validated on **source-built** IDE; re-check on installed `.app` optional |
| 8 | No Runner/compiler/`SetupProject` change | **PASS** **(U)** |

**M1 board-policy spot-checks:** **C** exercised **(U)** (offline Uno). **B**, **D**, **E** still optional.

#### M2 AVR regression log **(U)** — 2026-12-24 (Mega)

**Project:** `ard` under `~/Documents/Mathis/test_arduino/ard/`. **Hardware:** Arduino Mega or Mega 2560.

| Step | Evidence | Result |
|------|----------|--------|
| Wizard — single board **§4.0 A** | `/dev/cu.usbmodem1101 - Arduino Mega or Mega 2560 - arduino:avr:mega` (auto-selected) | **PASS** |
| `sketch.yaml` | `default_fqbn: arduino:avr:mega` | **PASS** |
| Build / upload | `arduino-cli` upload from `ard/build` to `/dev/cu.usbmodem1101`; exit **0** | **PASS** |
| On-device | Serial Monitor **9600**: `Hello World` (Mega) | **PASS** |
| AVR core path | FQBN `arduino:avr:*` → wizard uses **`arduino:avr`** core step (same session flow as pre–v4.10A Mega) | **PASS** **(U)** |

#### M2 offline Uno log **(U)** — 2026-12-24

**Project:** `uno` under `~/Documents/Mathis/test_arduino/uno/`. **Path:** wizard **§4.0 C** — no connected board; user explicitly chose **Arduino Uno (offline project)**.

| Step | Evidence | Result |
|------|----------|--------|
| `sketch.yaml` | `default_fqbn: arduino:avr:uno` | **PASS** |
| Workflow | Offline project created without silent FQBN substitution | **PASS** **(U)** |

---

### Milestone 3 — Cross-platform verification and release closure **(R)**

**Goal:** Portability review; release docs; honest platform claims.

**Files expected to change:**

| File | Work |
|------|------|
| `plans/versioning_plan_v4_10A.md` | Status, test matrix, limitations |
| `plans/versioning_plan.md` | Index row + one-line outcome |
| `src/plugins/scriptedwizard/resources/arduino/README.macos.md` | CPX + core-by-FQBN; macOS USB note |
| `README.macos.md` | Wizards index blurb if present |
| GitHub release notes (at tag time) | Concise scope statement |

**Verification **(R)**:**

| Platform | Minimum |
|----------|---------|
| **macOS** | M2 results + code inspection |
| **Windows** | Static: `OnLeave_ArduinoToolchain` without Homebrew; `IO.ExecuteAndGetOutputAndError` quoting; core install commands — **hardware test optional** |
| **Linux** | Static: `AutoDetectCompiler` + PATH; core install — **hardware test optional** |

**Acceptance criteria:**

1. No known **script** regression on Win/Linux paths (AVR core generalization uses same shell execution as today).
2. Arduino CLI discovery unchanged **(S)** `compiler_arduino-cli.xml`.
3. Core selection not hardcoded to AVR only **(R)**.
4. CPX does **not** require Adafruit index **(U)** in acceptance claims.
5. AVR Arduino projects still supported **(R)** per M2.
6. Docs state **CPX verified on macOS**; Win/Linux hardware **not claimed** unless tested.
7. **v4.10A** status updated to **COMPLETE** or **Released** with tag when product owner tags.

**Dependencies:** M2 CPX **PASS**; Mega regression **PASS**.

#### M3 cross-platform matrix **(S)+(R)** — 2026-12-24

| Platform | Hardware E2E | Static / code review | Result |
|----------|--------------|----------------------|--------|
| **macOS** | CPX, Mega, offline Uno **(U)** | `wizard.script`, `ArduinoRunner`, `compiler_arduino-cli.xml` unchanged scope | **PASS** |
| **Windows** | **Not tested** | Homebrew gated (`PLATFORM != PLATFORM_MAC`); `arduino-cli.exe` resolution; clean `cmd /c …` in `SetupProject` **(S)**; quoted `IO.Execute…` for core install | **No known regression** **(S)** |
| **Linux** | **Not tested** | Same as Windows for toolchain; `rm -rf build` clean path; `AutoDetectCompiler("arduino-cli")` | **No known regression** **(S)** |

**M3 acceptance:**

| # | Criterion | Status |
|---|-----------|--------|
| 1 | Win/Linux script portability | **PASS** **(S)** static |
| 2 | Arduino CLI discovery unchanged | **PASS** **(S)** |
| 3 | Core not AVR-only | **PASS** **(U)+(S)** |
| 4 | No Adafruit index for CPX claim | **PASS** **(U)** |
| 5 | AVR Arduino supported | **PASS** **(U)** |
| 6 | Docs: macOS verified; Win/Linux hardware not claimed | **PASS** — README + this plan |
| 7 | Status **COMPLETE**; tag at release | **COMPLETE**; tag **pending** |

**Suggested GitHub release notes (at tag time):**

- Extend **Arduino project** wizard: FQBN-derived **`arduino:avr` / `arduino:samd`** core install.
- **Circuit Playground Express** (`arduino:samd:adafruit_circuitplayground_m0`) verified on **macOS**.
- **Arduino Mega** and **offline Uno** regression verified on **macOS**.
- Build still uses `sketch.yaml` `default_fqbn` (no `--fqbn` on project build command).
- Not universal Arduino board support; Windows/Linux CPX not hardware-tested.

**Docs updated:** `arduino/README.macos.md`, `README.macos.md` index, [versioning_plan.md](versioning_plan.md).

Policy spot-checks **B / D / E** deferred as non-gates per product owner **2026-12-24**.

---

## 7. AVR regression strategy

| Layer | Strategy |
|-------|----------|
| Wizard | M2 Mega + Uno (connected and **offline §4.0 C**); core step must still install/check **`arduino:avr`** when FQBN prefix is `arduino:avr:*` |
| Build | Same `arduino-cli compile` command; only `sketch.yaml` differs |
| Upload | ArduinoRunner FQBN match unchanged |
| AVR Project wizard | **Zero** changes; smoke: wizard still registers **(S)** `config.script` |

**Reference FQBNs:** Mega `arduino:avr:mega`; Uno `arduino:avr:uno`; CPX `arduino:samd:adafruit_circuitplayground_m0` **(U)**.

---

## 8. Risks and mitigations

| Risk | Failure mechanism | Handled today? | v4.10A action | Verification |
|------|-------------------|----------------|---------------|--------------|
| AVR regression | Core step broken for `arduino:avr` | N/A after change | Reuse same install pattern with dynamic core | M2 Mega |
| Wrong FQBN fallback | Uno substituted after CPX / bad list index | **No** **(S)** L685, L546–555 | **R5** block + policy **D** | M1 criteria 11–13; M2 invalid-selection test **(R)** |
| Offline vs silent Uno | User thinks board was detected | **Partial** silent copy **(S)** | **R5** labeled **Arduino Uno (offline project)** | M2 offline Uno path **(R)** |
| Discovery failure masked as “no board” | User misdiagnoses hardware | **Yes** conflated messaging **(S)** | **R6** separate failure UI | M2 simulate failed `board list` **(R)** |
| sketch.yaml FQBN ignored at Build | CPX project builds as Uno / fails | Unknown until M2 | **No preemptive `--fqbn`**; §4.2 if proven | M2 step 3 **(R)** |
| Board unplugged at create | User expects detected board | N/A | Zero-board **C** vs connected **A** | M2 disconnect → offline **C** |
| Core before board | SAMD user forced to install AVR | **Yes** **(S)** page order | **R1** reorder | M1 review |
| Missing `arduino:samd` | Compile fails at Build | Partial (user can install manually) | Wizard install offer | M2 |
| Port change at upload | `board list` mismatch | Runner fails with message **(S)** | None | M2 replug **(R)** |
| Paths with spaces | `IO.Execute…` / upload quoting | Quoted CLI paths **(S)** | Preserve quoting | M3 static / M2 if path has spaces |
| Win/Linux no Homebrew | Toolchain page fails closed | **Yes** **(S)** L131 | No change | M3 inspect |
| CP vs CPX confusion | Wrong board/FQBN | Discovery names **(U)** | Doc + discovery trust CLI | M2 |
| macOS USB auth | No serial port | OS setting **(U)** | Release note | M2 ops |
| Shared wizard typo | Squirrel syntax error | N/A | Minimal diff; review | M1 |

---

## 9. Documentation and release requirements

- State: **Arduino project wizard** supports **Circuit Playground Express** (verified FQBN above) via **`arduino:samd`**.
- State: cores chosen from **FQBN** (`vendor:arch`); AVR boards unchanged; **offline Uno** via explicit wizard choice.
- Do **not** claim all SAMD/ARM Arduino boards tested.
- Do **not** claim Win/Linux CPX hardware validation unless M3 executes it.
- GitHub release notes: short bullet list; link to `versioning_plan_v4_10A.md`.

---

## 10. Deferred improvements **(DEF)**

- `additional_urls` for third-party indexes (Adafruit, etc.).
- Broad static board catalog beyond the approved **offline Uno** labeled option (**§4.0 C**).
- Explicit `-fqbn` on compile/upload commands for redundancy.
- Wizard copy linking to macOS System Settings for USB accessories.
- CPX-specific sketch demo (NeoPixels) — only if template change requested later.

---

## 11. Technical decisions

| ID | Status | Decision |
|----|--------|----------|
| **OQ1** | **DECIDED** | Board selection policy **§4.0** (cases **A–E**): including explicit **Arduino Uno (offline project)** for zero detected boards; no silent Uno. |
| **OQ2** | **DECIDED** | Invalid multi-board selection → **block** until corrected (**§4.0 D**). |
| **OQ3** | **DECIDED (M1)** | Kept page id `ArduinoAvrCore`; user-visible copy is neutral “board core” / FQBN-driven. |
| **OQ4** | **DECIDED** | **v4.10A** labels wizard delta on v4.4 runtime; tag when product owner publishes. |

---

## 12. Implementation and validation status

| Milestone | Status |
|-----------|--------|
| **M1** | **COMPLETE** — `arduino/wizard.script`; `wiz.cpp` `filefilters.h` include for plugin reopen |
| **M2 CPX** | **PASS** **(U)** **2026-12-24** — see §6 M2 verification log |
| **M2 AVR / offline** | **Mega + offline Uno PASS** **(U)** **2026-12-24**; policy **B/D/E** optional |
| **M3** | **COMPLETE** **2026-12-24** — §6 M3 matrix; docs; release-note draft |

---

## 13. Document maintenance

Tag **v4.10A** when publishing; paste §6 release-note bullets to GitHub. Optional later: policy **B/D/E** spot-checks, Win/Linux CPX hardware.