# Code::Blocks v4.10 — AVR project wizard on Apple Silicon

**Status: v4.10 COMPLETE (macOS) — M1–M8 ACCEPTED (2026-12-18) (U).** Hardware tiers **(B)** for **M6/M7**: **PASS**. Index: `plans/versioning_plan.md`. Tag/release when published.

**Guiding question:** what is the smallest coherent change that lets a beginner on Apple Silicon use the **existing** Atmel AVR scripted wizard end-to-end — **detect or explicitly install** the external AVR toolchain, **auto-configure** the existing **GNU GCC Compiler for AVR** profile, **build** the unchanged firmware artifact set, **never Run** an AVR ELF as a native macOS binary, and optionally **upload** a built Intel HEX and **open the existing Serial Monitor** — without a new compiler definition, without redesigning `main.c` / `fuse.c`, and without duplicating Arduino serial or upload plumbing?

**Platform scope (implementation):** Apple Silicon macOS only. Windows and Linux AVR wizard behaviour must remain unchanged except where a shared compiler XML search-path improvement is objectively required (see **§D.3**).

**Repository instructions note:** there is no `AGENTS.md` in this tree; planning follows existing `plans/versioning_plan*.md` conventions, `README.macos.md`, and the macOS wizard patterns established in **v3.5**, **v3.7**, **v4.4**, and **v4.4.1**.

Evidence tags: **(S)** repository source; **(U)** user/runtime testing reported for v4.10 planning; **(P)** proposed implementation decision; **(R)** requires milestone runtime verification; **(E)** focused experiment before locking.

---

## A. Goals, non-goals, and definition of DONE

### A.1 Goals

1. **Reuse** the existing scripted wizard at `src/plugins/scriptedwizard/resources/avr/` (`wizard.script`, `wizard.xrc`, `files/*`) and compiler id **`avr-gcc`** (`GNU GCC Compiler for AVR`).
2. On macOS, **detect** a usable AVR toolchain (`avr-gcc`, binutils companions, `srec_cat`) before offering installation.
3. With explicit user consent, **install** missing pieces via the established **`macbrew`** helper extended only as needed for **osx-cross/avr** tap/trust semantics (**§F**).
4. **Auto-configure** the global AVR compiler profile via **`Wizard.AutoDetectCompiler("avr-gcc")`**, preserving an already-valid user configuration (**§D**).
5. **Build** produces the established artifact contract (**§C**) for a fresh wizard project on Apple Silicon.
6. **Run / Build+Run** must **not** execute `bin/*/…​.elf` as a host binary (**§E**).
7. **Upload** (explicit user action only) reuses the **Runner + PipedProcess + Arduino Upload log + monitor coordination** model from **v4.4**, adapted for a **precompiled HEX** from an ordinary AVR C project (**§G**).
8. **Serial Monitor:** `View → Arduino Serial Monitor` remains the single IDE facility; AVR users connect the same way as Arduino users (**§H**).
9. **Repeat runs** must not reinstall, re-trust, or mutate Homebrew trust without fresh consent.

### A.2 Non-goals

| Excluded | Rationale |
|----------|-----------|
| New compiler profile or `compiler_*.xml` duplicate | User constraint: keep **GNU GCC Compiler for AVR**. |
| Redesign `main.c`, `fuse.c`, or default wizard templates | Baseline builds; change only with demonstrated defect. |
| Arduino CLI as AVR **compiler** | AVR wizard builds with **avr-gcc** only. |
| `arduino-cli compile` for AVR wizard projects | Sketches vs ordinary C project. |
| ISP / parallel programming / general programmer UI | Scope **USB bootloader** path only unless trivial (**§G.4**). |
| Fuse / lock / bootloader programming during upload | Safety boundary (**§I**). |
| ATmega16U2 USB-interface firmware | Out of scope (**§I**). |
| Bundling AVR toolchain in DMG | External Homebrew tap only. |
| Installing Homebrew from the IDE | Established v3.x policy. |
| General-purpose `brew` API | Allowlisted extensions only (**§F**). |
| Whole-tap trust without informed consent | Security (**§F.4**). |
| New Serial Monitor pane or duplicate port UI | **v4.4.1** owns monitor UX. |
| Modifying Program Console Run/Debug | User constraint. |
| Windows AVR wizard Homebrew flow in v4.10 | macOS-only implementation gate in `wizard.script`. |

### A.3 Definition of DONE

v4.10 **software implementation** is **DONE** when **M1–M8** **software** acceptance criteria pass on Apple Silicon and `plans/versioning_plan.md` records **Released** or **Complete (macOS)** with tag reference.

**Physical hardware acceptance** is tracked separately (§G.5, §L). Each hardware-dependent check is recorded **PASS**, **FAIL**, or **SKIP**. **SKIP is not PASS.** If no suitable Mega 2560 (or equivalent) is available, upload and on-board serial verification remain **unverified** even when software milestones are complete. Shipping a build with hardware acceptance **SKIP** requires an **explicit product decision**; do not treat an untested upload path as fully hardware-validated.

---

## B. Established baseline

### B.1 User-tested workflow **(U)**

On Apple Silicon, after manual configuration of the AVR compiler executable directory:

- Wizard path: **File → New → Project → AVR Project**.
- Generated ordinary AVR C project: **`main.c`**, **`fuse.c`**, **GNU GCC Compiler for AVR**, Debug + Release, **ATmega2560** (`-mmcu=atmega2560`, `-DF_CPU=16000000UL` when enabled).
- Build commands include e.g. `avr-gcc -Wall -mmcu=atmega2560 …` and link to `bin/Debug/avr.elf`.
- Outputs include: **`avr.elf`**, **`avr.hex`**, **`avr.eep`**, **`avr.lock`**, **`avr.sig`**, **`avr.fuse`**, **`avr.lss`**, **`avr.map`** (and related post-build products per wizard options).
- Post-build uses **`avr-objdump`**, **`avr-objcopy`**, and **`srec_cat`** (fuse split commands).
- **Failure mode observed:** build succeeded through compile/link/objcopy; post-build failed when **`srec_cat`** was absent **(U)**.
- **Run failure observed:** Code::Blocks attempted to execute `avr.elf` on macOS → process status **126** (not a host executable) **(U)**.

### B.2 Locked contract — do not change without proof

| Area | Source | Contract |
|------|--------|----------|
| Wizard entry | **(S)** `config.script` | `RegisterWizard(… "avr" …)` all platforms. |
| Compiler page | **(S)** `avr/wizard.script` | `AddCompilerPage(..., _T("avr*"), false, true)` → **avr-gcc** profile; compiler change disabled, settings allowed |
| Templates | **(S)** `avr/files/main.c`, fuse variants | Minimal sample; no redesign in v4.10. |
| Default artifact checkboxes | **(S)** `avr/wizard.xrc` | **Hex, Map, Ext (fuse/lock/sig), Lss** default **on** → default project **requires** `srec_cat` for fuse extraction (**§C.2**). |
| Post-build commands | **(S)** `wizard.script` `SetupProject` | `srec_cat` on `.fuse` Intel hex for `.lfs`/`.hfs`/`.efs` when fuse bytes exist. |
| Target type | **(S)** `wizard.script` | `target.SetTargetType(ttNative)` for Debug/Release → host **Run** tries to launch `.elf` (**root cause of status 126**). |

### B.3 Toolchain acquisition facts **(U)**

- **`avr-gcc`** not in Homebrew **core**; **osx-cross/avr** tap provides toolchain.
- `brew tap osx-cross/avr` succeeded; install failed until user **trusted** third-party formulae (**avr-gcc@9**, **avr-binutils**) **(U)**.
- **SRecord** available as Homebrew formula **`srecord`** (supplies **`srec_cat`**) **(U)**.

### B.4 M1 — Frozen project-generation contract **(S)**

Investigation date: **2026-12-17**. Scope: `src/plugins/scriptedwizard/resources/avr/` + `compiler_avr-gcc.xml` + `CompilerGCC::RunActiveProjectAfterPrepare` **(S)**. No source edits.

#### B.4.1 Wizard flow (project kind)

| Step | Source | Content |
|------|--------|---------|
| Menu | `config.script` | `RegisterWizard(wizProject, "avr", … "Embedded Systems")` |
| Pages | `wizard.script` `BeginWizard` | Intro → **Project path** → **Compiler** (`AddCompilerPage(_("GNU AVR GCC Compiler"), "avr*", /*allowCompilerChange=*/false, /*allowConfigChange=*/true)`) → **`processorChoice`** (`wizard.xrc`) |
| Omitted | `wizard.script` L42 | `programmerChoice` page **not** registered (script handlers exist but unused) |
| Finish hooks | Scripted wizard SDK | `GetGeneratedFile` → sources; `SetupProject` → options, post-build, targets |

Processor persistence: `ConfigManager` `/avr_project_wizard/processor` stores combobox **index** on leave (`wizard.script` L79).

#### B.4.2 Processor page defaults (`wizard.xrc`) **(S)**

| Control | Default | Notes |
|---------|---------|-------|
| `comboboxProc` | First item **`at43usb320`** (unless saved index) | **(U)** acceptance tests used **`atmega2560`** selected manually — **v4.10 build/upload reference MCU**, not the UI default. |
| `checkboxF_CPU` | **On** | `textctrlF_CPU` = **`16000000UL`** |
| `checkboxMap` | **On** | Linker `-Wl,-Map=…​.map,--cref` |
| `checkboxHex` | **On** | Intel HEX pipeline |
| `checkboxExt` | **On** | Fuse/lock/sig + **`fuse.c`** template |
| `checkboxLss` | **On** | `avr-objdump` listing |
| `checkboxSrec` / `checkboxBin` | Off | |
| `checkboxAvrSize` | Off | macOS uses plain `avr-size` (not WinAVR `--mcu`) |
| `checkboxExtMem` | Off | Default ext mem address `0x801100` in UI only |

#### B.4.3 Generated sources (`GetGeneratedFile`) **(S)**

| Index | Condition | Output |
|-------|-----------|--------|
| 0 | Always | **`main.c`** from `avr/files/main.c` |
| 1 | `AvrExt` true | **`fuse.c`** from fuse table for `Processor`: **`atmega2560`** → `FuseExt.c` (`FUSES` with LOW/HIGH/EXTENDED defaults) |

With default **Ext** on, every new project includes **`fuse.c`** for MCUs with known fuse layout; MCUs with `[]` or `[BYTE0]` may warn and skip fuse file.

#### B.4.4 Project/target compiler settings (`SetupProject`) **(S)**

- **Project ID:** user-selected; must match `avr*` (typically **`avr-gcc`**, display name **GNU GCC Compiler for AVR**).
- **All targets:** `WarningsOn` → **`-Wall`** (inherits `avr*`).
- **Project:** `-mmcu=<Processor>`; if F_CPU on → `-DF_CPU=<value>`.
- **Linker:** `-mmcu=<Processor>`; if Map on → `-Wl,-Map=$(TARGET_OUTPUT_DIR)$(TARGET_OUTPUT_BASENAME).map,--cref`.
- **Variable:** `MCU` = processor string (project custom var).

**Debug target:** `ttNative`, output **`bin/Debug/<ProjectName>.elf`**, `DebugSymbolsOn` → **`-g`**.

**Release target:** `ttNative`, output **`bin/Release/<ProjectName>.elf`**, `OptimizationsOn` (AVR/GCC path in `common_functions.script`).

**No** `Extensions` node, **no** host application, **no** `SetRunHostApplicationInTerminal` — AVR projects are **not** Arduino-managed and **no** `cbRunner` accepts them today **(S)** `ArduinoRunner::Accepts`.

#### B.4.5 Post-build order (default checkboxes, `AvrHex` + `AvrExt`, MCU with `[LOW:HIGH:EXTENDED]`)

Commands are **project-level** `AddCommandsAfterBuild` **(S)** `directcommands.cpp` (run after link, expanded macros):

1. `avr-objdump -h -S $(TARGET_OUTPUT_FILE) > …​.lss` *(if Lss)*
2. `avr-objcopy` → **`.hex`** (flash image, sections eeprom/fuse/lock/signature removed from flash hex)
3. `avr-objcopy` → **`.eep`**
4. `avr-objcopy` → **`.lock`**, **`.sig`**, **`.fuse`** *(if Ext)*
5. **`srec_cat`** → **`.lfs`**, **`.hfs`**, **`.efs`** *(if Ext + fuse layout; **atmega2560**)*

**Toolchain on PATH:** `avr-gcc`, `avr-g++`, `avr-objcopy`, `avr-objdump`; **`srec_cat`** for step 5. Profile XML does not list extra search paths on non-Windows except **`/usr` fallback** **(S)** `compiler_avr-gcc.xml`.

#### B.4.6 Firmware artifact contract (default UI + **atmega2560**, project basename `<name>`)

| Artifact | Mechanism |
|----------|-----------|
| `bin/<Target>/<name>.elf` | Link output |
| `bin/<Target>/<name>.map` | Linker map option |
| `bin/<Target>/<name>.lss` | Post-build objdump |
| `bin/<Target>/<name>.hex` | Post-build objcopy |
| `bin/<Target>/<name>.eep` | Post-build objcopy |
| `bin/<Target>/<name>.lock`, `.sig`, `.fuse` | Post-build objcopy |
| `bin/<Target>/<name>.lfs`, `.hfs`, `.efs` | Post-build **srec_cat** |

**(U)** evidence with project name **`avr`** matches this layout under **`bin/Debug/`**.

#### B.4.7 Reference acceptance scenario (v4.10)

For milestone **M4+** documentation, the **reference wizard choices** are:

- Processor **`atmega2560`**
- Compiler **`avr-gcc`** with valid master path
- Default artifact checkboxes unchanged
- Project title **`avr`** (or any basename; artifacts use `$(TARGET_OUTPUT_BASENAME)`)

This is **not** the same as blindly clicking through with default processor **`at43usb320`** (different `-mmcu`, fuse template, and possibly no `srec_cat` steps if fuse class differs).

### B.5 M1 — Runtime evidence vs source **(S)+(U)**

| Observation **(U)** | Source explanation **(S)** | Accepted |
|---------------------|---------------------------|----------|
| **Compile/link succeed** with configured `avr-gcc` | Normal `ttNative` GCC build; `-mmcu`, `-Wall`, `-g`/Release opts | Yes |
| **Post-build fails** when `srec_cat` missing | Default **Ext** + **atmega2560** adds `pb_lfshex`/`hfs`/`efs` invoking **`srec_cat`** by bare name on PATH; failure occurs **after** objcopy steps | Yes |
| **Run → status 126** executing `.elf` | `SetTargetType(ttNative)` + empty host app → `CompilerGCC` queues **absolute output `.elf`** as launch target (`compilergcc.cpp` ~L2668–L2690, L2742); AVR ELF is not Mach-O → OS rejects execution (**126** typical) | Yes |
| No Runner intercept | `ArduinoRunner::Accepts` requires `arduino/managed`; AVR wizard writes **no** Extensions | Yes |

No contradictory **(S)** evidence found that would require re-running the failures **(U)**.

### B.6 M1 — Material inconsistencies / non-blockers

| Item | Severity | Notes |
|------|----------|-------|
| UI default MCU **at43usb320** vs **(U)** / v4.10 reference **atmega2560** | **Documentation** | Not a generator bug; v4.10 tests must **select** Mega2560 (or document chosen MCU). |
| Hex checkbox label “.eep.**hex**” vs output **`.eep`** | **Cosmetic** | `wizard.xrc` tooltip/label vs `wizard.script` filenames. |
| Manual compiler path required on macOS today | **Known gap → M3** | `compiler_avr-gcc.xml` lacks Homebrew `bin` search **(S)**; outside M1 scope. |
| Template cannot build **without** external toolchain | **Not a stop** | **(U)** confirmed build with tools; missing tools are environment gaps (**M2**), not template defects. |

**Stop condition (M1):** not triggered — frozen contract is buildable with configured toolchain + `srec_cat` on PATH.

### B.7 M1 acceptance record

| Criterion | Result |
|-----------|--------|
| **(U)** evidence accepted (126, missing `srec_cat`) | **PASS** — not re-enacted |
| **(S)** explains each failure mode | **PASS** — §B.5 |
| Contract frozen in §B.2, §B.4 | **PASS** |
| Material contradictions | **None blocking** — §B.6 |
| Source/code changes | **None** (M1 boundary) |

**M1 status: ACCEPTED.** M2 record: §B.8–§B.10.

### B.8 M2 Homebrew investigation (read-only, 2025-12-17)

| Topic | Confirmed finding |
|-------|-------------------|
| Homebrew version on acceptance Mac | **7.0.21** (`brew --version`). |
| Core `avr-gcc` / `avr-binutils` | **Absent** — not in Homebrew core. |
| **`srecord`** | Core formula; supplies **`srec_cat`** when installed. |
| Allowlisted tap | **`osx-cross/avr`** only (`brew tap` lists `user/repo`). |
| Add tap command | `brew tap osx-cross/avr` (allowlisted in `AddMacBrewTap`). |
| Install target (bounded) | **`osx-cross/avr/avr-gcc`** — tap alias **`avr-gcc` → `avr-gcc@9`** today **(S)** upstream `Aliases/avr-gcc` in [osx-cross/homebrew-avr](https://github.com/osx-cross/homebrew-avr); **do not hardcode `@9` for install** — alias may move with tap updates. |
| Separate binutils formula | **`osx-cross/avr/avr-binutils`** (dependency of GCC; also requires formula trust). |
| Trust CLI | **`brew trust --formula <full-name>`**; read-only query **`brew trust --json v1`** — trusted formulae appear as quoted strings in JSON (e.g. `"osx-cross/avr/avr-binutils"`). |
| Trust entire tap | **`brew trust --tap`** exists; **not used** by Code::Blocks — per-formula trust only **(P)**. |
| Trust allowlist in code | `osx-cross/avr/avr-binutils` and `osx-cross/avr/avr-gcc@` + digits (resolved install formula). **Not** the install alias `osx-cross/avr/avr-gcc` **(S)** §B.8. |
| Alias vs trust at install | **`brew install osx-cross/avr/avr-gcc`** uses the tap alias; **`brew trust --formula`** must target the **resolved** name (e.g. **`osx-cross/avr/avr-gcc@9`**). The wizard **does not** call trust on the alias **`osx-cross/avr/avr-gcc`** — Homebrew rejects that as a trust target **(S)** runtime evidence 2025-12-18. |

### B.9 M2 implementation record (source)

| Deliverable | Location |
|-------------|----------|
| Tap / trust helpers | `macbrew.{h,cpp}` — `QueryMacBrewTap`, `AddMacBrewTap`, `QueryMacBrewFormulaTrusted`, `TrustMacBrewFormula`. |
| Squirrel bindings | `wiz.cpp` — `MacBrewTapQuery`, `MacBrewTapAdd`, `MacBrewFormulaTrusted`, `MacBrewTrustFormula`, `MacBrewAvrGccResolvedFormula`; `SetTextControlValue` supports **wxStaticText** on toolchain page. |
| AVR wizard gate (macOS only) | `avr/wizard.script` — page **AvrToolchainMac** before compiler; executable probe via `command -v` + `--version`; no `AutoDetectCompiler` (**M3**). |
| UI | `avr/wizard.xrc` — **AvrToolchainMac** (`wxStaticText`, not read-only text ctrl). |

### B.10 M2 acceptance record

| Criterion | Result |
|-----------|--------|
| Fresh / wizard-driven toolchain path on Apple Silicon **(U)** | **PASS** — tap, trust (versioned `avr-gcc@*`), install, `srecord`; alias not trusted **(S)** §B.8. |
| Generated AVR project **builds** after wizard **(U)** | **PASS** — end-to-end including compile of wizard output. |
| Repeat-run behaviour (no redundant tap/trust when satisfied) **(R)** | **PASS** — exercised during acceptance runs **(U)**. |
| M2 boundary (no compiler XML / no `AutoDetectCompiler` gate) | **PASS** — **M3** not started. |

**M2 status: ACCEPTED (2026-12-18).** M3 implementation: §B.11.

### B.11 M3 implementation record (source)

| Deliverable | Location |
|-------------|----------|
| Homebrew-style master search (non-Windows) | `compiler_avr-gcc.xml` — `/opt/homebrew/bin`, `/usr/local/bin` before `/usr` fallback (SDCC pattern). |
| Compiler page gate (macOS only) | `avr/wizard.script` — `OnLeave_CompilerPage` → `AvrMacCompilerBlockReason()` (`Wizard.AutoDetectCompiler`, master validation, `avr-gcc -mmcu=atmega2560 -E -x c /dev/null` smoke). Toolchain page unchanged (**M2** tools-only). |
| Preserve valid user master | `wiz.cpp` — `Wiz_AutoDetectCompiler` restores pre-detect master when auto-detect fails but the previous path still contains `avr-gcc` (matches startup auto-detect dialog rule). |
| Toolchain page status text layout | `wiz.cpp` — `SetTextControlValue` updates `wxStaticText` min size after `Wrap()`; `avr/wizard.script` status copy. |

**M3 implementation: ACCEPTED** — acceptance §B.12.

### B.12 M3 acceptance record **(U)**

| Criterion | Result |
|-----------|--------|
| macOS wizard: toolchain page + compiler page without manual **Settings → Compiler** master edit **(U)** | **PASS** |
| **`Wizard.AutoDetectCompiler`** / working **avr-gcc** profile for build **(U)** | **PASS** |
| Preprocess smoke (`-mmcu=atmega2560`) via wizard gate **(S)** | **PASS** — exercised as part of successful wizard flow **(U)** |
| Toolchain status text visible on **AvrToolchainMac** after `wxStaticText` wrap/layout fix **(U)** | **PASS** |
| Preserve valid pre-existing master **(R)** | **Not re-tested** — no regression reported; restore logic in §B.11 **(S)** |

**M3 status: ACCEPTED (2026-12-18).**

### B.13 M4 acceptance record **(U)**

Reference scenario §B.4.7: wizard-generated project **`avr2`**, **ATmega2560**, default artifact toggles (**Hex, Map, Ext, Lss** on), **Debug** target **(U)**.

| Criterion | Result |
|-----------|--------|
| **Build** exit 0 (compile, link, post-build) **(U)** | **PASS** |
| **`bin/Debug/avr2.elf`**, **`.hex`**, **`.map`**, **`.lss`**, **`.eep`** **(U)** | **PASS** |
| **`.lock`**, **`.sig`**, **`.fuse`** (Ext / objcopy) **(U)** | **PASS** |
| **`.lfs`**, **`.hfs`**, **`.efs`** (**srec_cat** fuse split) **(U)** | **PASS** — confirms full §B.4.6 contract |

**M4 status: PASS (2026-12-18).**

### B.14 M5 implementation record (source)

| Deliverable | Location |
|-------------|----------|
| macOS AVR Run interception | `avrfirmwarerunner.{h,cpp}` — `cbRunner` registered from **CompilerGCC**; `Prepare` logs explanation, `Run` is no-op (**Handled**). |
| Build+Run continuity | Existing **RunnerManager** + `m_RunAfterCompileRunnerOwned` path (same as Arduino). |
| Fallback if Runner not selected | `CompilerGCC::RunActiveProjectAfterPrepare` — macOS guard before host `.elf` launch. |
| Wizard project marker | `avr/wizard.script` — `project.AddToExtensions("avr/macos_managed:value=true")` on macOS only; `Accepts()` also matches **avr-gcc** targets for pre-marker projects. |

**M5 implementation: ACCEPTED** — acceptance §B.15.

### B.15 M5 acceptance record **(U)**

| Criterion | Result |
|-----------|--------|
| **Run** does not execute **`.elf`** on macOS (no status **126**) **(U)** | **PASS** |
| **Build and run** after successful build — same safe behaviour **(U)** | **PASS** |
| Build log shows clear explanation (upload not yet available) **(U)** | **PASS** |
| **Build** still produces **`.elf`** / **`.hex`** and related artifacts **(U)** | **PASS** (unchanged from M4) |

**M5 status: ACCEPTED (2026-12-18).**

### B.16 M6 implementation record (source)

| Deliverable | Location |
|-------------|----------|
| Upload transport **(G2)** | `arduino-cli upload -b <fqbn> -p <port> -i <hex>` — confirmed **`--input-file`** **(E)**. |
| **`AvrFirmwareUploadRunner`** | `AvrFirmwareUploadRunner.{h,cpp}` — macOS only; board list via **`arduino_cli_shared`**; **Arduino Upload** log + **`ArduinoUploadMonitorCoordinator`**. |
| Runner split with M5 | `AvrFirmwareRunner` declines when **`avr/upload@fqbn`** set; upload runner id **`org.codeblocks.avr.firmware.upload`**. |
| Wizard metadata | `avr/wizard.script` — **atmega2560** → **`arduino:avr:mega`** + HEX macro template in **Extensions**. |
| Shared board match | `CollectBoardUploadCandidatesForFqbn` in **`arduino_cli_shared.*`**. |

**M6 implementation: ACCEPTED** — acceptance §B.17.

### B.17 M6 acceptance record **(U)**

Reference: **ATmega2560** wizard project, **Run** upload (**G2** `arduino-cli upload -i …hex`), **Arduino Mega** (USB bootloader).

| Tier | Criterion | Result |
|------|-----------|--------|
| **(A)** | HEX path, **FQBN** / port, upload log + process lifecycle, monitor port coordination **(U)** | **PASS** |
| **(B)** | Upload to physical **Mega 2560–class** board; firmware runs (LED demo) **(U)** | **PASS** |

**M6 status: ACCEPTED (2026-12-18).**

### B.18 M7 acceptance record **(U)**

| Tier | Criterion | Result |
|------|-----------|--------|
| **(A)** | **Arduino Serial Monitor** with AVR project open; **9600** baud (IDE default); no duplicate pane **(U)** | **PASS** |
| **(B)** | **TX** from firmware (`Hello World` every 0.5 s) received after upload on physical **Arduino Mega** **(U)** | **PASS** |

Sample firmware: `avr/files/main.c` — USART0 **9600** 8N1 (matches monitor default).

**M7 status: ACCEPTED (2026-12-18).**

### B.19 M8 acceptance record **(U)**

Regression and repeat-run spot-checks on Apple Silicon (**2026-12-18**):

| Check | Result |
|-------|--------|
| Second **AVR Project** wizard run reuses installed toolchain (no redundant brew/trust) | **PASS** |
| **MCS51** wizard: build + **Run** launches **s51** (uCsim) in **Program Console** on `.ihx` | **PASS** |
| **Arduino** wizard unchanged (no AVR regression in shared paths) | **PASS** |
| Windows AVR wizard smoke (XML search-path touch) | **SKIP** (macOS-only verification session) |

**M8 status: ACCEPTED (2026-12-18).** v4.10 software implementation **DONE** per §A.3 (tier **A** complete; tier **B** **PASS** for upload/serial on physical **Mega**).

---

## C. Repository findings

### C.1 AVR wizard structure **(S)**

```text
src/plugins/scriptedwizard/resources/avr/
  wizard.script    — flow + SetupProject (post-build, ttNative targets)
  wizard.xrc       — processor page + artifact toggles
  files/main.c, Fuse*.c
```

- **Programmer page** exists in script but is **not** added in `BeginWizard()` (`programmerChoice` commented out).
- Processor default in UI is combobox index **0** (`at43usb320`) unless `/avr_project_wizard/processor` config remembers a prior choice **(S)** — user tests used **atmega2560** explicitly **(U)**.

### C.2 SRecord and post-build **(S)**

When **Create Fuse…** (`checkboxExt`) is enabled and the MCU has fuse sections (e.g. **atmega2560** → `[LOW:HIGH:EXTENDED]`), `SetupProject` adds **`srec_cat`** steps (`pb_lfshex`, `pb_hfshex`, `pb_efshex`) after `pb_fusehex`.

**Planning decision (P):**

| Mode | When | Wizard behaviour |
|------|------|------------------|
| **A — Required (default)** | User leaves default **Ext** checked | Wizard **blocks Finish** on macOS until `srec_cat` is discoverable (PATH or Homebrew `srecord`), with optional **install `srecord`** after consent. |
| **B — Optional** | User unchecks **Ext** on processor page | Build may complete without `srec_cat`; **no** `.lfs`/`.hfs`/`.efs` fuse-split files; `.fuse` hex may still be produced if Ext off disables those steps — wizard script already gates fuse `srec_cat` on `AvrExt` + `AvrExtFuse`. |

**Locked for v4.10:** ship **A** for the default template; document **B** in wizard copy (tooltip already mentions `srec_cat`). **Do not** silently uncheck **Ext** on macOS.

### C.3 Compiler profile **`avr-gcc`** **(S)**

`src/plugins/compilergcc/resources/compilers/compiler_avr-gcc.xml`:

- **Master** detection: `PATH` search for `C` (`avr-gcc`), else non-Windows **`Fallback path="/usr"`** only.
- Unlike **`compiler_sdcc.xml`** (v3.7), there are **no** `/opt/homebrew/bin` or `/usr/local/bin` explicit searches **(S)**.

**Implication (P):** extend **`compiler_avr-gcc.xml`** non-Windows `<Path type="master">` with the same **`Search path="/opt/homebrew/bin"`** and **`/usr/local/bin`** pattern as SDCC — **not** a new compiler definition. Guard with platform `else` branch; Windows block unchanged.

`Wizard.AutoDetectCompiler("avr-gcc")` **(S)** `wiz.cpp` calls `CompilerXML::AutoDetectInstallationDir()` and returns `found`, `detected`, `master` — **same bridge as D/MCS51 wizards**.

**Validation (P):** after auto-detect, wizard must confirm **`avr-gcc -mmcu=atmega2560 -E -x c /dev/null`** (or equivalent) exits 0 from resolved master **(R)** — installation alone is insufficient **(user requirement)**.

### C.4 macOS Homebrew helper **`macbrew`** **(S)**

`src/plugins/scriptedwizard/macbrew.{h,cpp}`:

- Probe, formula query (`brew --prefix --installed <formula>`), choice dialog, **single-formula install** (`brew install <formula>`).
- **M2:** allowlisted **`brew tap osx-cross/avr`**, **`brew trust --formula …`**, and **`brew trust --json v1`** read — §B.8–§B.9; trust/tap targets are **not** a general brew API **(S)**.
- Formula token allowlist permits **`/`** and **`@`** in names **(S)**.

### C.5 MCS51 precedent (Run + Homebrew) **(S)** — v3.7

- macOS wizard pages: **`MacBrew*`** + **`AutoDetectCompiler("sdcc")`**.
- Run: **`SetHostApplication(s51)`** + **`SetRunHostApplicationInTerminal(true)`** on **native** target — runs **simulator**, not `.ihx` as Mach-O.

AVR has **no** macOS simulator equivalent in scope; v4.10 must **not** execute `.elf` and must **not** pretend firmware runs on the host.

### C.6 Arduino integration **(S)** — v4.4 / v4.4.1

| Component | Role |
|-----------|------|
| **`ArduinoRunner`** | `RunnerManager` plugin; **`Accepts`** only projects with `Extensions/arduino/managed@value=true` **(S)**. |
| **Upload command** | `arduino-cli upload --input-dir "<project>/build" -p <port>` **(S)** — artifact tree from **Arduino CLI compile**, not `bin/Debug/*.hex`. |
| **`ArduinoUploadMonitorCoordinator`** | Releases Serial Monitor on upload port; reconnect after success **(S)**. |
| **`ArduinoSerialMonitorPane` / `Session`** | Standalone `View → Arduino Serial Monitor`; `arduino-cli monitor` pipes **(S)**. |
| **Build target** | Arduino wizard: **`ttCommandsOnly`** — Run dispatches Runner, not host binary **(S)**. |

**Confirmed fact (S):** there is **no** current code path to upload an arbitrary **`bin/Debug/avr.hex`** from a non-Arduino-managed project.

**Open (E):** whether `arduino-cli upload` accepts a **single Intel HEX** + **FQBN** without a full `build/` artifact layout (`arduino-cli upload -h`, `--input-file` / `--input-dir` semantics) — required before locking **§G.3**.

### C.7 D wizard precedent **(S)** — v3.5

macOS-only gate in `d/wizard.script`: toolchain page → **`MacBrewFormula`** → optional **`MacBrewInstall`** → **`AutoDetectCompiler(compilerID)`** before project creation. **v4.10 should mirror this sequencing** for AVR + SRecord.

---

## D. Compiler configuration architecture **(P)**

### D.1 Detection order (macOS wizard)

1. **`Wizard.MacBrewProbe(true)`** — locate `brew` (no install).
2. **Existing toolchain short-circuit:** resolve `avr-gcc` via:
   - `which`-equivalent: try **`Wizard.MacBrewTry(<prefix>/bin/avr-gcc, true)`** after formula prefix known;
   - or execute `avr-gcc --version` from PATH (script `IO.Execute…` / file existence under `/opt/homebrew/bin`, `/usr/local/bin`) **(R)** tune in **M2**.
3. **`Wizard.MacBrewFormula(<tap-qualified-or-core-name>)`** for each required Homebrew unit (**§F.2**).
4. If missing and user consents → tap/trust/install workflow **(§F)** → **re-query** (no silent retry loops).
5. **`Wizard.AutoDetectCompiler("avr-gcc")`** — must yield `detected=1` and non-empty **`master`** **(R)**.
6. **Profile validation:** verify `avr-gcc` reports AVR target and can preprocess for selected MCU **(R)**.
7. **Preserve manual config:** if `AutoDetectInstallationDir` returns detected but user already had a working master, prefer detected path only when previous master invalid **(P)** — mirror D wizard “valid existing” checks **(R)** in **M3**.

### D.2 Homebrew prefix resolution

Use **`brew --prefix --installed <formula>`** and **`MacBrewProbe(true).prefix`** — **never** hardcode `/Users/...` **(P)**. Apple Silicon norm: `/opt/homebrew/opt/...` **(S)** v3.x plans.

### D.3 Executable directory vs master path

Code::Blocks AVR profile stores **master** directory containing `bin/avr-gcc` on Unix **(S)** `options_avr-gcc.xml`. Auto-detect sets **master** to the parent of `bin` (or directory containing `avr-gcc` per XML search rules) **(R)**.

### D.4 Unrelated profiles

Wizard and XML edits touch **`avr-gcc` only** **(P)**.

---

## E. Run semantics (no native ELF execution) **(P)**

### E.1 Problem **(S)+(U)**

`SetupProject` sets **`ttNative`** and output `…/avr.elf`. **CompilerGCC** host Run executes the output file → **Mach-O execution failure** for AVR ELF.

### E.2 Acceptable mechanisms **(S)**

| Mechanism | Used by | v4.10 use |
|-----------|---------|-----------|
| **`ttCommandsOnly`** | Arduino build | AVR **compile** must remain normal GCC build — **not** commands-only for **Build**. |
| **`Runner` `Prepare`/`Run`** | Arduino upload on **Run** | **M6:** upload on explicit Run when configured **(§G)**. **M5:** block host `.elf` only — no upload yet. |
| **`SetHostApplication`** | MCS51 **`s51`** | **Not** for AVR (no simulator in scope). |
| Disable Run | — | Acceptable if Upload is separate menu/alias and Run is disabled with explanation **(P)**. |

### E.2.1 Locked direction **(P)**

- **Build / Rebuild:** unchanged **native compile** targets producing `.elf`.
- **M5 (macOS, no upload yet):** **Run / Build+Run** must **not** queue host execution of `.elf`. If upload is not implemented or not configured, **Run** shows a **clear user-visible explanation** (Build log and/or Runner handoff) — **no silent no-op**, **no status 126**.
- **M6:** implement **precompiled HEX upload** via existing Arduino infrastructure **(§G)**. If product UX keeps **Run** as the upload entry point **(open **E**)**, **M6** may **replace** the M5 placeholder message when upload is correctly configured and available; otherwise retain a clear message for unsupported or unconfigured targets.
- Upload remains an **explicit user action** (Run and/or a dedicated Upload alias); never on Finish or Build alone **(§G.2)**.

**Constraint:** **M6** uses **`RunnerManager`** + project **Extensions** marker — **do not** fork a second process framework **(user requirement)**. **M5** may use Runner or an equivalent **CompilerGCC** hook only to **suppress** host execution; **M5 does not implement firmware upload**.

### E.3 Windows/Linux

No change to Run behaviour in v4.10 **(P)** (may still attempt host run on `.elf` as today — out of macOS scope).

---

## F. Toolchain acquisition — Homebrew design **(P)**

### F.1 Distinct operations (user security requirement)

| Operation | Typical Homebrew surface | IDE responsibility |
|-----------|---------------------------|-------------------|
| **Detect `brew`** | `brew --version` | Existing **`ProbeMacBrew`**. |
| **Detect formula** | `brew --prefix --installed F` | Existing **`QueryMacBrewFormula`**. |
| **Add tap** | `brew tap osx-cross/avr` | **New allowlisted helper** **(P)** — explicit consent; explain third-party origin. |
| **Trust formula** | `brew trust <formula>` (Homebrew 4.x family) | **New allowlisted helper** **(P)** — per-formula consent; show formula name. |
| **Trust entire tap** | `brew trust --tap …` if offered | **Avoid by default** **(P)** — prefer narrow formula trust **(U)** required **avr-gcc@9** and **avr-binutils** separately. |
| **Install formula** | `brew install F` | Existing **`InstallMacBrewFormula`** — one formula per consent. |

**Never:** silent trust escalation; repeated trust on later wizard runs if already trusted **(P)**.

### F.2 Allowlist **(P)**

| Asset | Detection | Install |
|-------|-----------|---------|
| AVR GCC toolchain | `avr-gcc` binary + optional brew formulae from tap | Tap **`osx-cross/avr`**; trust **`osx-cross/avr/avr-gcc`** + **`osx-cross/avr/avr-binutils`**; install **`osx-cross/avr/avr-gcc`** (alias to current default version, e.g. **`avr-gcc@9`** today — §B.8). |
| Binutils (if separate formula) | `avr-objcopy --version` | Same tap; trust if required **(U)**. |
| SRecord | `srec_cat --version` / `brew --prefix --installed srecord` | **`brew install srecord`** (core formula) **(U)**. |

Required binaries for default project: **`avr-gcc`**, **`avr-g++`**, **`avr-objcopy`**, **`avr-objdump`**, **`avr-size`**, **`srec_cat`** **(S)** post-build + **(U)**.

### F.3 Proposed `macbrew` extensions **(P)**

Minimal additions beside existing install/query:

```text
MacBrewTapQuery(tap)     → installed / missing / brew_unavailable
MacBrewTapAdd(tap)         → consent + sync `brew tap <tap>` (allowlist: osx-cross/avr only)
MacBrewFormulaTrusted(f)   → **`brew trust --json v1`** **(S)** §B.8
MacBrewTrustFormula(f)     → consent + **`brew trust --formula <f>`** (allowlist — §B.8)
```

Each returns structured report strings for Squirrel (mirror **`FormatMacBrewInstall`**).

**If (E) shows trust cannot be automated safely:** wizard displays **manual trust instructions** and stops — no fallback install loop.

### F.4 Failure matrix **(P)**

| Condition | Wizard behaviour |
|-----------|------------------|
| Homebrew absent | **`MacBrewChoice`**: locate `brew` / open brew.sh / Cancel — existing pattern **(S)**. |
| Git/network unavailable for tap | Show error; no retry storm; user may install tools manually. |
| Tap already present | Skip `tap add`; proceed to trust/install. |
| User declines trust | Stop; show what to run manually; **no** install attempt. |
| User cancels install dialog | Stop; prior trust unchanged. |
| AVR already installed | Skip install; re-detect only. |
| `srecord` already installed | Skip SRecord install. |
| Install exit 0 but `AutoDetectCompiler` fails | **Block project creation**; show master path + logs **(R)**. |
| Subsequent wizard runs | Detect-only; **no** re-trust/re-install **(P)**. |

---

## G. Upload architecture (reuse v4.4) **(P)**

### G.1 Scope

**In scope v4.10:** **Arduino Mega 2560–class** board with **Arduino USB bootloader** (typically **wiring**/**stk500v2**-family via **`avrdude`**), FQBN **`arduino:avr:mega`**, MCU **`atmega2560`** **(P)** when wizard processor is **`atmega2560`**.

**Out of scope:** ISP, bit-bang, bare ATmega2560 without bootloader, ATmega16U2 firmware, fuse programming via upload.

### G.2 Upload is never automatic

Upload only on explicit **Run** (if configured as upload) or explicit **Upload** menu action — **not** on Finish, **not** on Build alone **(I)**.

### G.3 Precompiled HEX — **(E)** + **(P)** options

| Option | Description | Preference |
|--------|-------------|------------|
| **G1** | Extend **`ArduinoRunner`** or add **`AvrBootloaderRunner`** in `src/plugins/arduino/` accepting new extension e.g. `<avr><managed upload="…"/></avr>`; command = **`avrdude`** with resolved `-P` port, `-p atmega2560`, `-U flash:w:…​.hex:i` | **(P)** if `arduino-cli` cannot ingest raw HEX **(E)** |
| **G2** | `arduino-cli upload` with **`--fqbn`** + **`--input-file`** pointing at `bin/Debug/avr.hex` | **(P)** **preferred** if **(E)** confirms — reuses board discovery + avrdude bundling in Arduino cores |
| **G3** | Staging: copy HEX into minimal `build/` layout Arduino CLI expects | **(P)** last resort |

**Reuse regardless of G1–G3:**

- **`PipedProcess`** + **Arduino Upload** log tab **(S)**.
- **`ArduinoUploadMonitorCoordinator`** port release **(S)**.
- Port discovery via **`arduino-cli board list`** (same as **v4.4**) **(S)** — **no** duplicate `/dev` scan **(P)**.
- **Do not** require `arduino/managed` sketch marker.

### G.4 Project metadata **(P)**

Wizard writes **Extensions** only (no sketch.yaml):

```xml
<avr>
  <managed value="true"/>
  <upload fqbn="arduino:avr:mega" mcu="atmega2560" hex="$(TARGET_OUTPUT_DIR)$(TARGET_OUTPUT_BASENAME).hex"/>
</avr>
```

Exact attribute names are implementation details; must be stable for **`Runner::Accepts`**.

**FQBN map (P):** v4.10 implements **atmega2560 → mega** only; other processors → upload disabled with message “not configured in v4.10”.

### G.5 Software vs physical hardware acceptance **(P)**

| Tier | What it proves | Examples |
|------|----------------|----------|
| **A — Software implementation** | IDE constructs the right workflow without requiring a board | Correct **`.hex`** path for active target; upload **command** (G1/G2/G3 **(E)**); FQBN/MCU/port parameters; **PipedProcess** lifecycle; Upload log + exit status; **`ArduinoUploadMonitorCoordinator`**; no fuse/lock/bootloader programming in upload path |
| **B — Physical hardware** | A real device accepted firmware and ran it | Successful upload to **Mega 2560–class** USB bootloader; firmware runs on **ATmega2560**; Serial Monitor **TX/RX** with the board after upload |

Record every **B** test as **PASS**, **FAIL**, or **SKIP**. **SKIP must never be reported as PASS.** Software tier **A** can be complete while **B** is **SKIP**; publication then requires an explicit product decision (§A.3, §O).

---

## H. Serial Monitor reuse **(P)**

- **No** wizard changes required for basic access: user opens **`View → Arduino Serial Monitor`** **(S)**.
- Optional **(P)** convenience: AVR wizard completion hint text pointing to Serial Monitor after upload — not a new pane.
- **Port ownership:** user must disconnect monitor (or upload coordinator releases port) before upload **(S)** v4.4.1 — AVR upload must use same coordinator hooks **(P)**.
- **Do not** modify **`ArduinoSerialMonitorSession`** unless integration testing shows a missing hook **(R)**.

---

## I. Safety and hardware boundaries **(P)**

- Upload does **not** write fuse/lock/EEPROM unless user runs separate tooling outside v4.10 scope.
- Generated **`.fuse` / `.lfs`** files are **build artifacts**, not auto-programmed.
- No bootloader replacement or “recovery” on failed upload.
- Distinguish **application MCU** (ATmega2560) vs **USB bridge** (ATmega16U2) in docs; wizard does not touch 16U2.

---

## J. Proposed architecture (macOS)

```text
File → New → Project → AVR Project
    |
    +-- [macOS only] Toolchain page
    |       MacBrewProbe / formula query / optional tap+trust+install (AVR + srecord)
    |
    +-- Existing: path, compiler page (avr-gcc) → AutoDetect + smoke (M3), processor page
    |
    +-- SetupProject (unchanged templates & post-build contract)
    |       Extensions: macOS managed marker (M5); upload metadata Mega 2560 (M6)
    |
    v
Build  → avr-gcc via configured global profile → bin/*/avr.hex + artifacts
Run    → M5: NOT avr.elf (explanation if upload N/A); M6: Runner upload when configured
Monitor → existing Arduino Serial Monitor facility (independent of project type)
```

---

## K. Milestone matrix

Sequential: **do not start milestone N+1 until N is accepted.**

### M1 — Freeze AVR wizard contract — **ACCEPTED (2026-12-17)** **(S)+(U)**

| Field | Content |
|-------|---------|
| **Objective** | Freeze the generated AVR project contract: sources, compiler options, target types, post-build commands, firmware artifacts, and macOS failure modes explained by the tree. |
| **Reuse** | Existing wizard only. |
| **Files** | `plans/versioning_plan_v4_10.md` §B.4–§B.7 (this document only). |
| **Boundary** | Investigation and documentation only — **no** functional code changes. |
| **Acceptance** | **PASS** — see §B.7. **(U)** evidence accepted; **(S)** causal chain documented in §B.5; full contract in §B.4; no blocking inconsistencies (§B.6). |
| **Stop** | **Not triggered** — template builds with configured toolchain **(U)**. |

### M2 — Toolchain detection & Homebrew acquisition **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Detect/install AVR toolchain + **srecord** with tap/trust consent. |
| **Reuse** | `macbrew` + Squirrel bindings; new tap/trust helpers **(P)**. |
| **Files** | `macbrew.{h,cpp}`, `wiz.cpp`, `avr/wizard.script`, `avr/wizard.xrc` (pages), `macbrew` Squirrel exposure. |
| **Boundary** | No compiler XML yet; no project generation changes. |
| **Acceptance** | **PASS** — §B.10 **(U)** fresh Homebrew path + generated project build. |
| **Status** | **ACCEPTED (2026-12-18).** |
| **Stop** | **Not triggered**. |

### M3 — Compiler profile integration **(R)**

| Field | Content |
|-------|---------|
| **Objective** | `avr-gcc` auto-detect on Apple Silicon without manual settings UI. |
| **Reuse** | `Wizard.AutoDetectCompiler`, `compiler_avr-gcc.xml` search paths (SDCC pattern). |
| **Files** | `compiler_avr-gcc.xml`, `avr/wizard.script`, `wiz.cpp` (master preserve in `AutoDetectCompiler`). |
| **Boundary** | No upload/Run changes. |
| **Acceptance** | **PASS** — §B.12 **(U)** auto-detect + build without manual compiler UI. |
| **Status** | **ACCEPTED (2026-12-18).** |
| **Stop** | **Not triggered**. |

### M4 — Build acceptance **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Fresh wizard project builds all default artifacts including `srec_cat` steps. |
| **Reuse** | Unmodified `SetupProject` logic. |
| **Files** | None beyond M2–M3. |
| **Acceptance** | **PASS** — §B.13 **(U)** `avr2` / **Debug** artifact set matches §B.4.6. |
| **Status** | **PASS (2026-12-18).** |
| **Stop** | **Not triggered**. |

### M5 — Correct AVR Run behaviour (no ELF on host) **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Prevent native execution of **`avr.elf`** on macOS; preserve normal AVR **compile/link** (Build unchanged). |
| **Reuse** | **`CompilerGCC`** Run path and/or **`RunnerManager`** only as needed to **suppress** host launch **(S)** — **not** Arduino upload yet. |
| **Files** | `avrfirmwarerunner.{h,cpp}`, `compilergcc.{h,cpp}`, `avr/wizard.script`. **No** `plugins/arduino/` upload. |
| **Boundary** | **No** firmware upload. **No** Program Console changes. |
| **Acceptance** | **PASS** — §B.15 **(U)** Run / Build+Run blocked with explanation; no **126**; build unchanged. |
| **Status** | **ACCEPTED (2026-12-18).** |
| **Stop** | **Not triggered**. |

### M6 — Firmware upload (Mega 2560 USB) **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Upload precompiled **`bin/*/avr.hex`** via reused **v4.4** infrastructure; integrate with AVR **Run** when that remains the accepted UX **(open **E**)**. |
| **Reuse** | `PipedProcess`, Arduino Upload log, monitor coordinator, `arduino-cli` board/port discovery **(S)**. |
| **Files** | `src/plugins/arduino/` (Runner extension or sibling runner), `avr/wizard.script` upload **Extensions** metadata. |
| **Boundary** | No ISP; no Arduino CLI **compile**. Explicit user action before upload. **G1 vs G2** remains **(E)** until experiment — do not lock prematurely. |
| **Acceptance — software (A)** | **PASS** — §B.17 **(U)**. |
| **Acceptance — hardware (B)** | **PASS** — §B.17 **(U)** physical **Arduino Mega**. |
| **Interaction with M5** | When upload is configured and available, **replace** M5’s placeholder explanation with real upload behaviour; keep clear messages for unsupported/unconfigured targets. |
| **Status** | **ACCEPTED (2026-12-18).** |
| **Stop** | **Not triggered**. |

### M7 — Serial Monitor **(R)**

| Field | Content |
|-------|---------|
| **Objective** | AVR users access the **existing** standalone Serial Monitor; upload coordination unchanged. |
| **Reuse** | `ArduinoSerialMonitorPane` **(S)**. |
| **Files** | `avr/files/main.c` demo (USART **9600**); monitor default **9600** unchanged. |
| **Acceptance — software (A)** | **PASS** — §B.18 **(U)**. |
| **Acceptance — hardware (B)** | **PASS** — §B.18 **(U)** **Hello World** on **Mega** at **9600**. |
| **Status** | **ACCEPTED (2026-12-18).** |
| **Stop** | **Not triggered**. |

### M8 — Regression & repeat-run — **ACCEPTED (2026-12-18)** **(U)**

| Field | Content |
|-------|---------|
| **Objective** | No regressions; second wizard run uses existing toolchain; release record includes hardware tier status. |
| **Reuse** | Full stack. |
| **Files** | — |
| **Acceptance** | §B.19 — Arduino **PASS**; MCS51 **PASS**; second AVR wizard **PASS**; Windows AVR **SKIP**; **M6/M7 (B)** **PASS** (prior milestones). |
| **Status** | **ACCEPTED (2026-12-18).** |
| **Stop** | **Not triggered**. |

---

## L. Acceptance criteria (product)

### L.1 Software implementation (tier A)

On Apple Silicon, a user can:

1. Select **AVR Project**.
2. Use existing toolchain **or** explicitly authorize tap/trust/install.
3. Obtain working **GNU GCC Compiler for AVR** without manual executable directory editing.
4. Generate ordinary AVR C project (default templates).
5. **Build** successfully (default artifacts).
6. **Never** execute AVR firmware as a native macOS program (**M5+**).
7. Trigger upload only by **explicit** action; when **M6** is complete, software path uses correct **`.hex`**, command, port, and lifecycle **(R)**.
8. Open **Arduino Serial Monitor** (standalone menu) while an AVR project is open.
9. Repeat without reinstalling.

**Also verify (software):**

- Arduino wizard unchanged **(R)**.
- Serial Monitor **implementation** unchanged **(R)**.
- Valid pre-existing AVR profile preserved **(R)**.
- Windows/Linux AVR unchanged **(R)**.
- No fuse/bootloader programming in upload path **(R)**.

### L.2 Physical hardware (tier B)

Recorded separately — **PASS**, **FAIL**, or **SKIP** (§G.5):

- Upload succeeds on a compatible **Arduino Mega 2560** (or equivalent USB-bootloader board).
- Firmware runs on the **ATmega2560** application MCU.
- Serial Monitor communicates with the board after upload.

If tier **B** is **SKIP**, tier **A** may still be complete; do **not** describe the product as hardware-validated for upload until **B** is **PASS** or product explicitly accepts **SKIP** (§A.3).

---

## M. Expected files (implementation phase)

| File / area | Milestones |
|-------------|------------|
| `src/plugins/scriptedwizard/macbrew.{h,cpp}` | M2 |
| `src/plugins/scriptedwizard/wiz.cpp` | M2 |
| `src/plugins/scriptedwizard/resources/avr/wizard.script` | M2–M6 |
| `src/plugins/scriptedwizard/resources/avr/wizard.xrc` | M2 |
| `src/plugins/compilergcc/resources/compilers/compiler_avr-gcc.xml` | M3 |
| `src/plugins/arduino/ArduinoRunner.*` or new `Avr*Runner*` | **M6 only** (upload); M5 may touch `compilergcc` / wizard markers only |
| `README.macos.md` (AVR toolchain + trust note) | M8 |
| `plans/versioning_plan.md` | Release index |

---

## N. Locked vs open decisions

| Topic | Status |
|-------|--------|
| Keep existing compiler id **`avr-gcc`** | **Locked** |
| Keep templates/post-build contract | **Locked** |
| Default project requires **srecord** | **Locked** (§C.2 A) |
| SDCC-style Homebrew bin search in XML | **Locked** **(P)** |
| macOS-only wizard gating `PLATFORM_MAC` | **Locked** **(P)** |
| Upload via Runner + Arduino plugin infrastructure | **Locked** **(P)** |
| Mega 2560 / `arduino:avr:mega` only for upload | **Locked** **(P)** |
| Exact `brew` trust/tap CLI wiring | **Locked** §B.8 |
| Exact osx-cross formula names / meta package | **Locked** §B.8 (`osx-cross/avr/avr-gcc` + `avr-binutils`; alias not pinned) |
| G2 vs G1 upload command | **Open (E)** before M6 |
| Run = upload vs Upload menu only (after M5 safe block) | **Open (E)** M6 UX |

---

## O. Stop conditions (program)

1. Cannot satisfy Homebrew trust/install policy without violating “no silent trust”.
2. `arduino-cli` cannot upload external HEX and **avrdude** path would duplicate large Arduino CLI surface — reassess scope.
3. Any change forces new compiler definition — **stop** (violates constraint).
4. Hardware tier **B** **SKIP** — software tier **A** may still ship; upload/on-board serial remain **unverified** until **PASS** or explicit product acceptance of **SKIP** (§A.3, §G.5). Do not label upload **hardware-validated** when **B** is **SKIP**.

---

## P. Documentation deliverables

- This plan (**authoritative** for v4.10).
- Short index entry in `plans/versioning_plan.md`.
- User-facing **`README.macos.md`** subsection: osx-cross/avr third-party tap, trust, and **srecord** — **done** (2026-12-18).

---

## Q. Evidence summary

| Claim | Source |
|-------|--------|
| AVR wizard registers globally | **(S)** `config.script` |
| `ttNative` + `.elf` output | **(S)** `avr/wizard.script` |
| Default checkboxes require `srec_cat` | **(S)** `wizard.xrc` |
| `macbrew` tap/trust (AVR allowlist) | **(S)** `macbrew.h` §B.9 |
| `AutoDetectCompiler` bridge | **(S)** `wiz.cpp` |
| AVR XML lacks Homebrew bins | **(S)** `compiler_avr-gcc.xml` |
| Arduino upload uses `build/` input-dir | **(S)** `ArduinoRunner.cpp` |
| Arduino Runner accepts only `arduino/managed` | **(S)** `ArduinoRunner::Accepts` |
| Serial Monitor is plugin-global menu | **(S)** `arduino.cpp` |
| Toolchain/trust/install narrative | **(U)** planning input |
| Successful AVR build after manual path | **(U)** |
| Run status 126 | **(U)** |