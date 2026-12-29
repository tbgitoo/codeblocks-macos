# Code::Blocks v4.10.1 — AVR project wizard on Windows

**Status: PLANNING — W0 ACCEPTED (source) 2026-12-29 (S).** **W1 ACCEPTED (U) 2026-12-29** — hook hygiene + Windows toolchain info page **(R)** PASS. **W2 ACCEPTED (U) 2026-12-29** — compiler validation L3/L4 smoke **(R)** PASS. **W2a ACCEPTED (U) 2026-12-29** — connected-board → processor hint **(R)** PASS. **W3–W8** not accepted. Index: [versioning_plan.md](versioning_plan.md).

**W0 scope:** repository architecture record in **§W0** below. **(R)** GUI reproduction of hook leak and per-layout toolchain smoke on a maintainer Windows host are **W1 entry checks**, not blockers to accepting this W0 document.

**Guiding question:** what is the smallest coherent change that lets a beginner on **Windows** use the **existing** Atmel AVR scripted wizard end-to-end — **detect** an external AVR toolchain and **`srec_cat`** (user-installed, not IDE-downloaded), **auto-configure** the existing **GNU GCC Compiler for AVR** profile, **build** the unchanged firmware artifact set, **never Run** an AVR ELF as a native Windows PE binary, and optionally **upload** a built Intel HEX and use the **existing Arduino Serial Monitor** — without a new compiler definition, without redesigning `main.c` / `fuse.c`, without bundling WinAVR/MSYS2 in the installer, and without duplicating the **Arduino project** wizard?

**Authoritative macOS reference:** product goals, locked contracts, upload architecture, and milestone ordering are defined in [versioning_plan_v4_10.md](versioning_plan_v4_10.md). **v4.10.1** transposes that strategy to **`PLATFORM_MSW`**; macOS behaviour delivered in v4.10 must remain unchanged.

**Depends on:**

| Prerequisite | Role |
|--------------|------|
| **[versioning_plan_v4_10.md](versioning_plan_v4_10.md)** | Frozen AVR project contract (§B), Run/upload semantics (§E, §G), tier **A**/**B** acceptance model. |
| **[versioning_plan_v4_4.md](versioning_plan_v4_4.md)** | **Runner** integration, `arduino-cli` board/port resolution, **Arduino Upload** log, Build-and-Run continuation — **principally accepted on Windows**. |
| **[versioning_plan_v4_4_1.md](versioning_plan_v4_4_1.md)** | Standalone **Arduino Serial Monitor**; AVR reuse per v4.10 §H. **Windows full monitor acceptance still pending** in v4.4.1 — tier **B** serial checks may defer to v4.4.1 completion or record **SKIP** with explicit product decision. |
| **[versioning_plan_v3_7b.md](versioning_plan_v3_7b.md)** | Windows wizard precedent: **`Wizard.AutoDetectCompiler`**, no IDE installer, optional **browser handoff** when tools are missing. |

**Explicitly not required:**

| Item | Rationale |
|------|-----------|
| **[versioning_plan_v4_10A.md](versioning_plan_v4_10A.md)** / **[versioning_plan_v4_10B.md](versioning_plan_v4_10B.md)** | CPX / SAMD **Arduino** wizard work — separate wizard (`resources/arduino/`), not AVR Project. |
| Wizard-driven **`arduino-cli` install** on Windows | Same policy as v4.4 Arduino wizard: detection and documentation only; user installs CLI (and AVR cores when using upload). |
| Wizard-driven **AVR GCC** download | No WinSdk-style zip stage in initial scope **(P)** — user installs toolchain outside Code::Blocks. |

**Platform scope (implementation):** **Windows (`PLATFORM_MSW`)** only. Apple Silicon / Linux AVR wizard behaviour must remain unchanged except for **shared** fixes (compiler XML, Squirrel lifecycle, Runner registration) that objectively benefit all platforms **(P)**.

**Repository conventions:** `AGENTS.md`, [README.windows.md](../README.windows.md), wizard patterns from **v3.7b**, **v4.4**, **v4.11.1**.

**Evidence tags:** **(S)** repository source; **(U)** user/runtime testing; **(P)** proposed implementation decision; **(R)** requires milestone runtime verification; **(E)** focused experiment before locking; **(OQ)** open question.

**No implementation in this document.**

---

## A. Goals, non-goals, and definition of DONE

### A.1 Goals

1. **Reuse** `src/plugins/scriptedwizard/resources/avr/` (`wizard.script`, `wizard.xrc`, `files/*`) and compiler id **`avr-gcc`** (`GNU GCC Compiler for AVR`).
2. On Windows, **detect** a usable AVR toolchain (`avr-gcc`, `avr-objcopy`, `avr-objdump`, …) via existing **`Wizard.AutoDetectCompiler("avr-gcc")`** and executable probes — **before** project creation completes.
3. **Detect** **`srec_cat`** when default processor options require fuse-split post-build **(S)** `wizard.xrc` default **Ext** on — block forward navigation with clear copy until present on PATH or document explicit user bypass (uncheck **Ext**) per v4.10 §C.2.
4. **Do not** download or execute WinAVR/MSYS2/Atmel installers from the IDE **(P)** — mirror v4.4 / v3.7b: explain prerequisites; optional **open official documentation or vendor page** in the browser after consent **(P)**.
5. **Auto-configure** the global **`avr-gcc`** profile when auto-detect succeeds; **preserve** an already-valid user master **(S)** `wiz.cpp` restore behaviour from v4.10 **M3**.
6. **Build** produces the same artifact contract as v4.10 §B.4.6 for the reference scenario (**atmega2560**, default checkboxes).
7. **Run / Build+Run** must **not** execute `bin\*\*.elf` as a Windows PE binary **(P)** — extend **`AvrFirmwareRunner`** (today **`#ifdef __WXMAC__` only** **(S)**) to Windows with the same product semantics as v4.10 **M5**.
8. **Upload** (explicit user action) reuses **v4.4** infrastructure: **`AvrFirmwareUploadRunner`**, `arduino-cli upload` **G2** path, **PipedProcess**, **Arduino Upload** log, **`ArduinoUploadMonitorCoordinator`** — extend macOS-only implementation **(S)** `AvrFirmwareUploadRunner.cpp` to Windows **(P)**.
9. **Serial Monitor:** `View → Arduino Serial Monitor` remains the single IDE facility **(S)** v4.10 §H; no duplicate port UI.
10. **Scripted wizard hygiene:** eliminate **stale `OnLeave_ProjectPathPage`** handlers from other wizards (e.g. SFML) affecting AVR **(U)+(S)** — see **§C.6**.
11. **Connected-board processor hints (**W2a**):** when **`arduino-cli`** can see exactly one suitable board, **preselect** the matching **`-mmcu=`** entry on the processor page **(P)** — see **§C.7**. Hints only; user may change the combobox.

### A.2 Non-goals

| Excluded | Rationale |
|----------|-----------|
| New compiler profile or duplicate `compiler_*.xml` | Keep **GNU GCC Compiler for AVR**. |
| Redesign `main.c`, `fuse.c`, default templates | Same as v4.10. |
| Arduino CLI as AVR **compiler** | AVR wizard builds with **avr-gcc** only. |
| `arduino-cli compile` for AVR Project | Sketches vs ordinary C — **Arduino** wizard owns sketches. |
| CPX / `arduino:samd` / Adafruit board coverage | v4.10A/B scope; **W2a** does not map non-AVR FQBNs to **`comboboxProc`**; upload FQBN map stays **Mega-class** unless expanded deliberately later. |
| Replacing manual processor list / full board database | **W2a** reuses a **small FQBN → MCU** map for hints only **(§C.7)**. |
| ISP / parallel programming / fuse programming on upload | v4.10 §G / §I. |
| Bundling AVR toolchain in NSIS installer | v4.0 policy — no bundled compiler. |
| **`WinSdkStage` / automatic WinAVR zip** | No Homebrew equivalent **(user)**; out of initial scope **(P)**. |
| Installing **`arduino-cli`** from AVR wizard | User prerequisite for **upload** only; same as v4.4 Arduino on Windows. |
| Modifying Program Console Run/Debug | User constraint from v4.10. |
| Linux AVR modernization | Separate future plan if needed. |

### A.3 Definition of DONE and release statuses

Three **product** statuses (orthogonal to milestone **PASS** / **FAIL** / **SKIP**):

| Status | Meaning |
|--------|---------|
| **SOFTWARE COMPLETE** | **W1–W8** (including **W2a**) tier **A** (software) acceptance **PASS** on Windows. Tier **B** may be **SKIP** with explicit product decision. |
| **HARDWARE VALIDATED** | Tier **B** **PASS** on physical **Mega 2560–class** hardware: upload succeeds, firmware runs on MCU, Serial Monitor receives expected **9600** baud **TX** from `avr/files/main.c` demo. **SKIP is not PASS.** Successful CLI exit status or upload log text alone does **not** imply hardware validation. |
| **RELEASED** | **SOFTWARE COMPLETE** (and hardware stance recorded) plus explicit release decision, tag reference, and `plans/versioning_plan.md` index update. |

v4.10.1 **software implementation** is **DONE** when status reaches **SOFTWARE COMPLETE**.

**Physical hardware** still uses v4.10 tier **A** / **B** per milestone **(§G.5)**.

---

## B. Established baseline (Windows today)

### B.1 Frozen contract **(S)** — shared with v4.10

The generated project contract is **platform-neutral** and documented in v4.10 **§B.4**. On Windows the wizard already:

| Area | Windows-specific **(S)** |
|------|---------------------------|
| Post-build **Lss** | `cmd /c "avr-objdump … > …​.lss"` (`wizard.script` ~L882–L885) |
| **avr-size** | `avr-size --mcu=<Processor> --format=avr …` when enabled (~L891–L892) |
| Compiler XML master search | `PATH`, then `C:\WinAVR*`, fallback `C:\WinAVR` **(S)** `compiler_avr-gcc.xml` |
| macOS extensions / upload metadata | **Not written** on Windows today (~L1012–L1020) |

### B.2 Known Windows failure modes **(P)+(U)**

| Observation | Likely cause **(S)** | v4.10.1 target |
|-------------|----------------------|----------------|
| Host **Run** queues `.elf` as executable | `ttNative` + empty host app; on Windows **`PathIsRunnableExecutable`** returns **true** whenever the output file **exists** (`compilergcc.cpp` ~L183–L188) — **no** PE magic check — so AVR ELF may be passed to **`PipedProcess`/`CreateProcess`** | **W5** Runner + **`#ifdef __WXMSW__`** guard mirroring macOS ~L2664–L2674 |
| Post-build fails on **`srec_cat`** | Default **Ext** + **atmega2560** fuse split | **W2**/**W3** detect or document |
| Wrong wizard error (e.g. **SFML** text on AVR path page) | `OnLeave_ProjectPathPage` not cleared between wizard launches **(S)** `wiz.cpp` `ClearWizState` | **W0**/**W1** fix |
| Manual **Settings → Compiler** master edit | No Windows toolchain / compiler wizard gates (`OnLeave_CompilerPage` returns true on non-Mac ~L449) | **W2** |

### B.3 Reference acceptance scenario **(P)**

Mirror v4.10 **§B.4.7**:

- Processor **`atmega2560`** (not default combobox **`at43usb320`**).
- Compiler **`avr-gcc`** with valid master.
- Default artifact checkboxes (**Hex, Map, Ext, Lss** on).
- **Debug** target build.

### B.4 Toolchain acquisition facts **(P)+(OQ)**

Windows users typically obtain AVR tools via one of:

| Source | Notes **(P)** |
|--------|----------------|
| **WinAVR** / legacy `C:\WinAVR` | Explicitly searched by **`compiler_avr-gcc.xml`** **(S)**; may bundle patched **`avr-size`**. |
| **MSYS2** `mingw-w64-<triplet>-avr-gcc` etc. on **PATH** | Common for modern setups; **(OQ)** whether wizard copy should name MSYS2 vs WinAVR in browser handoff. |
| **Arduino IDE** / **arduino-cli** bundled AVR toolchain | May appear on PATH; still valid if **`avr-gcc`** profile auto-detects — **not** the AVR **build** compiler via CLI **(non-goal)**. |

**`srec_cat`:** Often **not** in WinAVR; separate **SRecord** Windows build may be required **(U)**. v4.10 §C.2 mode **A** still applies for default template.

**`arduino-cli`:** Required for **G2 upload** and board list; user installs per v4.4 Windows policy **(S)** `arduino/wizard.script` `allowHomebrewInstall` gate.

---

## C. Repository findings (Windows-relevant)

### C.1 AVR wizard structure **(S)**

Same tree as v4.10 **§C.1**. All macOS-only logic is behind **`PLATFORM == PLATFORM_MAC`** (toolchain page **AvrToolchainMac**, `OnLeave_CompilerPage`, Extensions).

### C.2 SRecord and post-build **(S)** — Investigation 3 summary

**`srec_cat` is required only when fuse-split post-build runs:**

- Controlled by **`AvrExt`** (checkbox **Ext**) and fuse layout via **`GetFuseBytes()`** / **`AvrExtFuse`** in **`SetupProject`** (`wizard.script` ~L852–L952).
- Commands **`pb_lfshex`**, **`pb_hfshex`**, **`pb_efshex`** (~L866–L868) run only for **Ext** + fuse patterns **`[LOW]`**, **`[LOW:HIGH]`**, or **`[LOW:HIGH:EXTENDED]`** (e.g. **atmega2560**).
- **`checkboxSrec`** enables **`.srec`** outputs via **`avr-objcopy -O srec`** — **not** **`srec_cat`** (~L958–L968).
- **`checkboxHex`**, **Map**, **Lss**, **Bin** do not require **`srec_cat`**.

**W3 gate location **(P)**:** **`OnLeave_processorChoice`** (~L503–L522) — after checkbox snapshot, before Finish:

1. Compute whether **`srec_cat`** will be needed (same **`AvrExt` + `AvrExtFuse` + fuse table** logic as **`SetupProject`**, or call shared helper).
2. If required and tool missing: block with SRecord install guidance; user may **Back** and uncheck **Ext** (v4.10 mode **A**/B).
3. If required and found: **`AvrProbeExecutable`**-style run (**`--version`** or bare invoke) via PATH or **`where srec_cat`** **(P)** — no invented install paths.

**Page-order note **(S)**:** Toolchain/compiler pages run **before** processor page; **W3** cannot use final **Ext** state earlier than **`processorChoice`**. **(P)** Compiler page may show informational “default template needs SRecord” copy only; **hard gate** stays on **`OnLeave_processorChoice`**.

**Discovery **(S)+(P)**:** No **`srec_cat`** in **`compiler_avr-gcc.xml`**. Probe **PATH** and optionally **`utils\bin`** under WinAVR master **(E)** if **`AGENTS.md`** maintainer paths show it there — do not assume without **(R)**.

### C.3 Compiler profile **`avr-gcc`** **(S)** — Investigation 2 summary

**`Wizard.AutoDetectCompiler("avr-gcc")`** (`wiz.cpp` ~L2152–L2196):

1. Resolves **`CompilerFactory::GetCompiler("avr-gcc")`**.
2. Saves **`backupMaster`**, calls **`compiler->AutoDetectInstallationDir()`** (`CompilerXML::AutoDetectInstallationDir`, `compilerXML.cpp` ~L42–L328).
3. If auto-detect fails but **`backupMaster`** still contains a working **`avr-gcc.exe`** / **`avr-gcc`** (under `master` or `master\bin`), **restores** backup and sets **`detected=1`** (~L2173–L2187) — **does not overwrite** a valid manual master with a worse guess.

**Search order for Windows `avr-gcc` **(S)** (`compiler_avr-gcc.xml`):

1. **`PATH`** — each entry checked for **`avr-gcc.exe`** (`Search envVar="PATH" for="C"`).
2. **`C:\WinAVR*`** glob — first directory where **`avr-gcc.exe`** exists at root, in **`bin`**, or as master layout (`compilerXML.cpp` ~L166–L181).
3. Fallback **`C:\WinAVR`**.

During search, existing **`m_MasterPath`** is temporarily prepended to **`PATH`** (~L50–L55) so a configured master participates.

**Master validation **(S)**:** **`adrDetected`** only if **`master\avr-gcc.exe`** or **`master\bin\avr-gcc.exe`** exists after search (~L303–L308). Include/lib paths: **`<master>\avr\include`**, **`<master>\avr\lib`**, extra **`<master>\utils\bin`** (Windows block in XML).

**Layout compatibility **(S)+(R)**:**

| Layout | Source expectation | Runtime verify **(R)** |
|--------|-------------------|-------------------------|
| **WinAVR** (`C:\WinAVR`) | XML globs + **`avr\`** include layout | **(R)** W2 on maintainer machine |
| **PATH-only** (e.g. MSYS2 `...\mingw64\bin`) | PATH search may set **master** to the **`bin`** directory that contained **`avr-gcc.exe`**; XML include **`master\avr\include`** may be **wrong** if headers live outside that tree | **(R)** — may need wizard copy to prefer WinAVR-style roots or **(E)** extra XML **only** if experiments fail |
| **Arduino-bundled AVR GCC** | Discoverable only if **`avr-gcc.exe`** is on **PATH** or under a searched path; same include-layout risk as MSYS2 | **(R)** |

**Existing macOS helpers are not portable **(S)**:** **`AvrResolveExecutable`** uses **`/usr/bin/env sh`** and Homebrew paths (`avr/wizard.script` ~L65–L79). **`AvrMacCompilerBlockReason`** rejects masters not starting with **`/`** (~L430–L431) — **Windows must not reuse that check verbatim**.

**W2 compiler validation policy **(P)** (L1–L4; **W4** remains the definitive full-project build):

| Level | Action | Wizard gate? **(P)** |
|-------|--------|----------------------|
| **L1 — Detection** | **`AutoDetectCompiler("avr-gcc")`** → **`found=1`**, **`detected=1`**, non-empty **`master`**. | **Yes** — block if fail. |
| **L2 — Completeness** | Using paths derived from **`master`** only (not unrelated PATH **`avr-gcc`**): verify **`avr-gcc.exe`**, **`avr-g++.exe`**, **`avr-objcopy.exe`**, **`avr-objdump.exe`**, **`avr-size.exe`** exist under **`master\bin\`** or **`master\`** per **(S)** detection layout. | **Yes** — block if fail. |
| **L3 — Preprocessing** | **Quoted** **`"<master>\\bin\\avr-gcc.exe"`** (or equivalent): **`-mmcu=atmega2560 -E -x c NUL`**; exit status **0**. | **Yes** — block if fail. |
| **L4 — Compile/link** | Compile and link a minimal **`main.c`** for **atmega2560** into a **temporary directory** (e.g. under **`D:\Users\thoma\AppData\Local\Temp`** per **`AGENTS.md`**); use **same** **`avr-gcc`/`avr-g++`** from **`master`**; support paths with **spaces**; check exit status; **delete** temp sources/objects; **never** touch the user's project directory. | **(P)** Required before W2 **PASS**; see below. |

**L3 is not sufficient alone **(P)**: preprocessing may succeed while compile/link fails (wrong headers/libs, broken linker, MSYS2 layout). **L4** closes that gap at wizard time when feasible.

**L4 implementation note **(P)+(OQ)**: Do **not** assume the existing Squirrel **`IO.*`** surface can perform every L4 step during **`OnLeave_CompilerPage`** without new helpers. If L4 cannot be implemented reliably in-script during W2, record **W2 tier-A PASS** only after a documented **(E)** maintainer **L4 runtime validation** (same commands, temp dir, **`master`**-qualified tools) — still **before** W3. **W4** remains the authoritative end-to-end proof regardless.

**W2 test matrix **(R)** (update L column when run):

| Case | Expected |
|------|----------|
| No toolchain | Block at **L1**. |
| Valid WinAVR | **L1–L4** pass from **`master`** **(R)**. |
| Valid MSYS2 on PATH | **L1** pass; **L2–L4** **(R)** (include/link may fail → **W4**). |
| Arduino toolchain on PATH | Same as MSYS2 **(R)**. |
| Multiple **`avr-gcc`** on PATH | First XML hit wins **(S)**; status shows chosen **`master`**. |
| Valid manual master | Preserved **(S)** `wiz.cpp`; **L2–L4** from that **`master`**. |
| Invalid manual master | Block **L2** or **L3**/**L4**. |
| Missing one binary (e.g. objcopy) | **L2** fail. |
| **L3** pass, **L4** fail | Wizard block or **(E)** harness fail; **W4** fail expected. |
| Path with spaces | **L3**/**L4** with quoting **(R)**. |

### C.4 Arduino integration already on Windows **(S)** — v4.4

| Component | Windows status **(S)+(plan)** |
|-----------|-------------------------------|
| **`ArduinoRunner`** | Accepted on Windows (sketch projects). |
| **`arduino-cli board list`** | Used by Arduino wizard M5; COM port discovery **(U)** v4.4. |
| **Upload log + PipedProcess** | Runtime-verified successful upload on Windows v4.4. |
| **`AvrFirmwareUploadRunner`** | Implementation file wrapped in **`#ifdef __WXMAC__`** — **not active on Windows**. |
| **`AvrFirmwareRunner`** | Same — macOS only; id **`org.codeblocks.avr.firmware.macos`** **(S)**. |

**v4.10.1** extends or generalizes these runners for **`__WXMSW__`** rather than forking a second upload framework **(P)**.

### C.5 MCS51 / SDCC precedent **(S)** — v3.7b

Windows MCS51 wizard:

- **`Wizard.AutoDetectCompiler("sdcc")`** on compiler leave path.
- Missing install → explain → optional browser to vendor page — **no** download from IDE.

**v4.10.1** should mirror this **detection + documentation** shape for **`avr-gcc`** and **`srec_cat`**, not the macOS **MacBrew** install sequence.

### C.6 Scripted wizard lifecycle **(S)** — Investigation 1 summary

| Question | Answer **(S)** |
|----------|----------------|
| VM reused across wizard launches? | **Yes.** One **`HSQUIRRELVM m_vm`** per IDE session (`scriptingmanager.cpp` ~L79–L80). |
| Shared root table? | **Yes.** `LoadBuffer` compiles and **`sq_call`s** with **`sq_pushroottable`** (`scriptingmanager.cpp` ~L375–L376). Wizard functions and globals are root bindings. |
| What survives after a wizard finishes? | **Root functions** and **root globals** not overwritten by a later script. **`Wiz::Clear()`** tears down wx UI only (`wiz.cpp`); it does **not** reset Squirrel state. |
| What **`ClearWizState`** resets | **Only** eight named functions (`BeginWizard`, `SetupProject`, `SetupTarget`, `SetupCustom`, `CreateFiles`, `GetFilesDir`, `GetGeneratedFile`, `GetTargetName`) — `wiz.cpp` ~L261–L268. **No** `OnLeave_*` / `OnEnter_*` / `OnClick_*`. |
| Why SFML affects AVR | **`WizPageBase::OnPageChanging`** calls **`OnLeave_` + `m_PageName`** (`wizpage.cpp` ~L169–L177). Project path page id is always **`ProjectPathPage`** (`wizpage.cpp` ~L334). **AVR** does not define **`OnLeave_ProjectPathPage`**; **SFML** does (`sfml/wizard.script` ~L632–L640) → stale handler runs after **SFML → AVR** in one session. |
| User-visible SFML path | With **`SFMLWinAuto == 1`** (set in **`BeginWizard`** when automatic Windows SFML path applies, ~L49–L51), **`SfmlWinAllowForward`** (~L616–L624) can show the exact compiler-mismatch error **(U)**. |
| Other shared hooks? | **Yes.** Any **`OnLeave_<pageId>`** / **`OnEnter_*`** / **`OnClick_<control>`** from wizard *A* persists until wizard *B*'s script defines the same name. **`OnLeave_CompilerPage`** is redefined by most wizards that add a compiler page (**AVR** defines it — overwrites SFML). **`OnLeave_ProjectPathPage`** is the highest-risk gap: defined in **SFML, GDAL, SDL3, raylib, wxwidgets, ogre-next, …** but **not** in **AVR, Arduino, empty, console, mcs51**, … |
| Existing isolation? | **None** beyond partial **`ClearWizState`**. No per-wizard Squirrel table in tree. **`common_functions.script`** reloads each launch but does not clear prior wizard bindings. |
| Persistent shared API? | **`Wizard.*`**, **`IO.*`**, bindings in **`scriptbindings.cpp`** — live in VM infrastructure, not wizard scripts. Stub **`OnLeave_ProjectPathPage`** in **`ClearWizState`** does **not** remove bindings **(S)**. |

**W1 hook-hygiene recommendation **(P)** (supported by source; not implemented):

| Approach | Assessment |
|----------|------------|
| **A — Extend `ClearWizState`** with no-op `function OnLeave_ProjectPathPage(fwd){ if(!fwd)return true; return true; }` **before** loading the next wizard script | **Correct** for all wizards missing the handler. **Small** diff (`wiz.cpp`). **Low** regression risk: the loaded wizard script **replaces** the stub if it defines its own handler. **Does not** clear leaked globals (e.g. **`SFMLWinAuto`**) but they are irrelevant once the handler is a no-op. **Preferred.** |
| **B — AVR-only `OnLeave_ProjectPathPage`** returning `true` | **Correct** for **AVR → *** after AVR loads (overwrites stale handler). **Incomplete** alone for **Arduino → GDAL** style pairs if GDAL expects a clean handler — still needs **A** or every wizard to define hooks. **Low cost belt-and-suspenders** alongside **A**. |
| **C — New VM / namespace per wizard** | Theoretically complete; **high** complexity and regression risk (menu scripts, **`LogBuild`**, trust, plugin bindings). **Not justified** by source evidence. |

**W1 regression matrix **(R)** (GUI; not run in W0):

| Sequence | Expected after W1 |
|----------|-------------------|
| **SFML → AVR** | Leaving AVR project path: **no** SFML error; project creation proceeds. |
| **GDAL → AVR** | **No** GDAL MinGW prerequisite dialog on AVR path page. |
| **AVR → SFML** | SFML own gates still run (SFML script defines handler). |
| **AVR → AVR** | Second run unchanged. |
| **Cancel wizard → other wizard** | Cancel does not clear VM; next launch must still reset hooks via **A**. |

**Reproduction procedure **(R)** (for maintainers): one Code::Blocks session; **File → New → Project → SFML** with compiler matching automatic path (so **`SFMLWinAuto = 1`**); advance to project path; **Cancel**; **AVR Project**; same path page → observe foreign error without W1 fix **(U)**.

### C.7 Connected board → processor hints **(P)** — **W2a**

**Problem **(U)+(S)****: Processor page default is combobox index **0** (**`at43usb320`**) or saved **`/avr_project_wizard/processor`** — plugging in an **Arduino Mega** does not change the selection **(U)**.

**Approach **(P)****: Reuse **v4.4** board discovery (**`arduino-cli board list`**, JSON parsing) — same family as **`ArduinoDiscoverBoardsForWizard()`** **(S)** `arduino/wizard.script` and **W6** **`ExecuteArduinoBoardList`** — **not** AVR GCC detection and **not** `arduino-cli compile`.

| Policy | Behaviour **(P)** |
|--------|-------------------|
| **CLI missing / not configured** | **No error**; skip hints; keep saved index or UI default. |
| **Zero connected boards** | No change to combobox. |
| **Exactly one** board with **known FQBN → MCU** map | **`Wizard.SetComboboxSelection(comboboxProc, …)`** to matching **`-mmcu=`** string (**(S)** `wizard.xrc` must list that item). |
| **Multiple** boards | **Do not** auto-pick; optional status line (“N boards found — choose processor manually”). |
| **Known FQBN, unknown MCU map** | No preselect; optional hint (“board detected; processor not mapped in this release”). |
| **User override** | Preselect is a **hint** only; leaving the page still records user’s final choice. |

**Initial FQBN → processor map **(P)** (hint + alignment with **W6** upload metadata):

| FQBN **(P)** | **`-mmcu=`** / combobox |
|--------------|-------------------------|
| **`arduino:avr:mega`** | **`atmega2560`** |
| **`arduino:avr:uno`** | **`atmega328p`** — hint only; **W6** upload still **Mega-only** until map expanded |

**(OQ)** Additional AVR FQBNs (Nano, 32U4, …) — add only with matching **(S)** `wizard.xrc` entries + **(R)** smoke.

**Wizard hook **(P)****: **`OnEnter_processorChoice`**: resolve **`arduino-cli`** from configured profile **(S)** (Arduino wizard / **`ResolveConfiguredArduinoCliExecutable`** pattern); run board list once per forward visit.

**Cross-milestone **(P)****: When single-board preselect succeeds, stash **FQBN** for **W6** **`upload@fqbn`** if processor and upload map agree (e.g. Mega → **`arduino:avr:mega`**).

**Platform **(P)****: **`PLATFORM_MSW`** in **v4.10.1**; macOS parity **(OQ)**.

**Ordering:** After **W2** accepted; before **W3** recommended (MCU known before **Ext**/**`srec_cat`** gate).

---

## D. Compiler configuration architecture (Windows) **(P)**

### D.1 Detection order (Windows wizard)

1. **Toolchain info page** (new **`AvrToolchainWin`** or reuse generic **`AvrToolchain`** with `PLATFORM_MSW` branch) — status text only; no install **(P)**.
2. **`Wizard.AutoDetectCompiler("avr-gcc")`** — `found`, `detected`, `master` **(S)** `wiz.cpp`.
3. If fail: show explanation + optional **Open download / documentation** (URL **(E)** — WinAVR SourceForge archive vs MSYS2 package docs).
4. **W2 levels L1–L4** on compiler page leave — **§C.3** (**L3** preprocess + **L4** minimal link; **L3 alone not proof**).
5. **Processor page enter — W2a** — optional **`arduino-cli board list`** hint → **`comboboxProc`** (**§C.7**); non-blocking if CLI missing.
6. **`srec_cat` probe** — **W3** on processor page leave (**§C.2**), not compiler page.
7. **Preserve manual config** — same restore rule as v4.10 **M3** **(S)**.

### D.2 Master path layout **(S)**

Windows **`compiler_avr-gcc.xml`**: include `\<master\>\avr\include`, lib `\<master\>\avr\lib`, extra `\<master\>\utils\bin`. Master is directory above `avr-gcc` per existing search (often `C:\WinAVR` root or MSYS2 prefix).

### D.3 `arduino-cli` profile (board hints + upload)

**W2a** and **W6** assume the user has configured the **`arduino-cli`** compiler profile as in v4.4 **(S)**. **W2a** uses CLI only for **`board list`** (optional hint); **W6** for upload. Missing CLI **must not** block AVR project creation **(P)** §**C.7**.

### D.4 Unrelated profiles

Touch **`avr-gcc`** search paths and wizard script only unless experiment proves shared PATH helper **(OQ)**.

---

## E. Run semantics (no native ELF execution) **(P)**

### E.1 Problem **(S)** — Investigation 4 summary

**`ttNative`** + `.elf` output (`avr/wizard.script` ~L988–L1004). **`RunActiveProjectAfterPrepare`** (`compilergcc.cpp`):

1. **Runner dispatch** (~L2467–L2661): if any **`RunnerManager::GetAcceptingRunnerIds`** match, **`Prepare`/`Run`** run and host queue is **suppressed** (`return 1`).
2. **macOS-only AVR guard** (~L2664–L2674): if no runner but **`AvrFirmwareRunner::ProjectTargetsAvrFirmware`**, log and **return 1** — **no** `.elf` launch.
3. **Windows today:** **`AvrFirmwareRunner`** registered only under **`#ifdef __WXMAC__`** (~L517–L527). **No** Windows guard → falls through to **`PathIsRunnableExecutable`** (~L2815), which on **MSW** is **`wxFileExists` only** (~L187–L188) → **Run may queue the `.elf` path** (~L2705–L2850).

**Invariant today **(S)**:** **NOT** guaranteed on Windows for AVR projects. **Architecture does not** fall back to `.elf` when upload **`Prepare`** returns **Failed/Unavailable** — those paths **do not call `Run()`** on the runner and **do not** reach `.elf` **if** a runner was selected (~L2618–L2650). Risk is **no accepting runner** + **no guard**.

**Runner ownership **(S)**:**

| Project | Accepting runner(s) | Registration |
|---------|---------------------|--------------|
| Arduino sketch | **`ArduinoRunner`** (`arduino/managed`) | Windows + macOS `arduino.cpp` ~L94 |
| AVR + upload metadata | **`AvrFirmwareUploadRunner`** (requires **`macos_managed`** + **`upload@fqbn`** in **`ReadUploadMetadata`**, `AvrFirmwareUploadRunner.cpp` ~L107–L137) | **macOS only** ~L98–L102 |
| AVR without upload FQBN | **`AvrFirmwareRunner`** (blocks host run, message only) | **macOS only** |
| AVR **avr-gcc** project, no extensions | **None** on Windows | — |

**Selection rule **(S)**:** **`GetAcceptingRunnerIds`** returns IDs in **`std::map<cbRunnerId, …>`** iteration order (`runnermanager.cpp` ~L104–L120); **`acceptingIds.front()`** is the sole selected runner. **Do not assume registration order alone** — **`Accepts()`** predicates must keep upload vs message-only disjoint **(S)**:

| Runner | **`Accepts()` when **(S)**** |
|--------|------------------------------|
| **`AvrFirmwareUploadRunner`** | Valid upload metadata (`ReadUploadMetadata`) |
| **`AvrFirmwareRunner`** | **`ProjectTargetsAvrFirmware`** and **not** **`ProjectHasAvrUploadFqbn`** (`avrfirmwarerunner.cpp` ~L111–L116) |
| **`ArduinoRunner`** | **`arduino/managed`** sketch projects only |

**Runner precedence invariants **(P)** — **W6 tier A** must verify **(R)**:

1. AVR project **with** valid upload metadata → **`AvrFirmwareUploadRunner`** selected; **`AvrFirmwareRunner`** must **not** accept (same project).
2. AVR project **without** valid upload metadata → **`AvrFirmwareUploadRunner`** declines; **`AvrFirmwareRunner`** or **`CompilerGCC`** safety guard blocks **`.elf`** — **exactly one** effective **Run** owner, **no** native PE launch.
3. Arduino sketch project → **`ArduinoRunner`** only; **no** regression to AVR runners or **`.elf`** queue **(R)**.
4. macOS AVR behaviour unchanged **(R)** — existing **`Accepts()`** split preserved when porting guards to MSW.

When a runner **is** selected and **`Prepare`** returns **Failed/Unavailable/Busy**, **`Run()`** is not invoked and **no** **`.elf`** fallback occurs **(S)** ~L2618–L2650, ~L1361–L1373.

**Build+Run **(S)**:** **`OnCompileAndRun`** (~L4884–L4952) arms runner-owned continuation when a runner accepts **before** build; **`FinishRunAfterCompileIfPending`** (~L1306–L1394) runs **`Prepare`/`Run`** after successful build only.

**W5/W6 architecture **(P)** (minimal): register **`AvrFirmwareRunner`** + MSW guard; enable **`AvrFirmwareUploadRunner`** + **`windows_managed`** metadata — **§G.4**.

**W5 negative-path acceptance **(R)** (upload runner **not** required; W6 may be incomplete):

| Case | Runner selected? | Expected **(P)** |
|------|------------------|------------------|
| AVR project, **no** upload metadata | **`AvrFirmwareRunner`** or none + **guard** | **No** **`.elf`** launch; clear “firmware cannot run on Windows” (or upload not configured) message. |
| **Run** when no runner accepts | None + **guard** if **`ProjectTargetsAvrFirmware`** | **No** **`.elf`**; diagnostic in log and/or message box. |
| **Build+Run**, no upload runner | Same as **Run** after successful build | **No** **`.elf`**; upload not attempted. |
| Missing / malformed **`windows_managed`** | Message-only or guard path | **No** **`.elf`**; no spurious upload. |
| Upload metadata present but W6 not shipped yet | **`AvrFirmwareRunner`** only (if upload runner declines) | **No** **`.elf`**; must not queue host binary while waiting for W6. |

Record per test: **runner selected (Y/N)**, **`Prepare` result** (if invoked), **`Run` invoked (Y/N)**, user-visible text, **native execution suppressed (Y/N)**.

**W6 negative-path acceptance **(R)** (upload runner **enabled**):

| Case | Expected **(P)** |
|------|------------------|
| **arduino-cli** missing / invalid profile | **`Prepare` → Unavailable/Failed**; **no** **`Run()`**; **no** **`.elf`**. |
| No matching board | **`Prepare` → Failed**; diagnostic; **no** **`.elf`**. |
| Multiple boards, user **cancel** selection | **`Prepare` → Failed**; **no** upload **Run**; **no** **`.elf`**. |
| COM busy / monitor holds port | Coordinator or **`Prepare`/`Run`** failure; **no** **`.elf`**. |
| HEX missing (no prior build) | **`Prepare` → Unavailable** (~L212–L220); **no** **`.elf`**. |
| Upload process nonzero exit | Logged; **no** retry via **`.elf`**. |
| Upload process cannot start | **`Run` → Failed**; **no** **`.elf`**. |

Record same columns as W5. **Tier B** physical upload remains separate **§A.3**.

### E.2 Locked direction (transpose v4.10 **§E.2.1**)

| Phase | Windows behaviour **(P)** |
|-------|---------------------------|
| **Build** | Unchanged GCC native targets. |
| **W5** | **Run / Build+Run** must not queue `.elf`; clear explanation when upload not configured. |
| **W6** | When upload metadata + CLI + board available, **Run** performs **G2** upload like macOS v4.10 **M6**. |
| Upload trigger | Explicit **Run** (and/or dedicated alias **(OQ)**) — never Finish-only. |

### E.3 macOS / Linux

No regression to v4.10 macOS paths **(R)**.

---

## F. Toolchain acquisition — Windows design **(P)**

### F.1 Distinct operations

| Operation | IDE responsibility **(P)** |
|-----------|-----------------------------|
| Detect **`avr-gcc`** profile | **`AutoDetectCompiler`** + **L1–L4** **§C.3** (**W4** = full project) |
| Detect **`srec_cat`** | Probe on PATH / next to toolchain **(E)** |
| Detect **`arduino-cli`** (**W2a** board list + **W6** upload) | Reuse Arduino wizard detection / **`board list`** parsing **(P)** **§C.7**; optional shared script function **(OQ)** |
| Install AVR GCC | **User** — wizard may open browser only |
| Install SRecord | **User** |
| Install **`arduino-cli`** | **User** — same as v4.4 |

### F.2 Required binaries (default project)

**`avr-gcc`**, **`avr-g++`**, **`avr-objcopy`**, **`avr-objdump`**, **`avr-size`** (WinAVR variant optional), **`srec_cat`** **(S)**.

### F.3 Failure matrix **(P)**

| Condition | Wizard behaviour |
|-----------|------------------|
| No **`avr-gcc`** detected | Block compiler/toolchain step; explain; optional browser link; no project created. |
| Detected but **L2/L3/L4** fails | Block; show **`master`** path and failing level output snippet. |
| No **`srec_cat`** with **Ext** on | Block processor finish or toolchain step; explain SRecord; offer continue only if user disables **Ext** **(P)** align v4.10 §C.2. |
| User cancels browser dialog | Stay on page; no state mutation. |
| Subsequent wizard runs | Detect-only; no repeated browser spam **(P)**. |
| Valid pre-existing master | Preserve **(S)** M3 rule. |

---

## G. Upload architecture (reuse v4.4) **(P)**

Transpose v4.10 **§G** with Windows-specific port notes.

### G.1 Scope

**In scope:** **Arduino Mega 2560–class**, FQBN **`arduino:avr:mega`**, MCU **`atmega2560`** when wizard processor matches — same as v4.10 **G1**.

**Out of scope:** CPX/SAMD, ISP, bare chips without USB bootloader.

### G.2 Upload never automatic

Same as v4.10 **§G.2**.

### G.3 Precompiled HEX — Investigation 5 summary **(S)**

**Current G2 command (macOS implementation):**

```text
"<arduino-cli>" upload -b "<fqbn>" -p "<port>" -i "<hexPath>"
```

(`AvrFirmwareUploadRunner.cpp` ~L319–L321.) **Flag is `-i`**, not `--input-dir`** (sketch upload in **`ArduinoRunner.cpp`** ~L671 uses **`--input-dir`** + build tree).

**Port/FQBN:** **`arduino-cli board list`** JSON via **`ExecuteArduinoBoardList`** + **`CollectBoardUploadCandidatesForFqbn`**; multiple matches → **`cbGetSingleChoiceIndex`** (~L249–L275). FQBN from project **`upload@fqbn`**; wizard sets **`arduino:avr:mega`** for **atmega2560** (~L1017).

**Monitoring:** **`PipedProcess`** + **`AvrUploadEventHandler`** → Arduino Upload log index; exit status on terminate (~L62–L70, ~L349–L359). **`ArduinoUploadMonitorCoordinator::PrepareUploadReleaseMonitor`** before launch (~L324–L337).

**Windows reuse **(S)+(P)**:** Logic is platform-neutral inside **`#ifdef __WXMAC__` file wrapper**. **`ArduinoRunner`** upload path already works on Windows **(U)** v4.4 plan — **same** **`arduino_cli_shared`**, **`PipedProcess`**, coordinator, and log tab. **W6** is primarily: remove **`__WXMAC__` guards** for registration/coordinator, generalize **`ReadUploadMetadata`** off **`macos_managed`**, COM port strings instead of `/dev/cu.*`.

**G2 preference:** Remains **preferred** **(P)** — same CLI family as accepted Windows Arduino upload; sketch vs HEX flag difference is isolated to command string.

**G2 CLI compatibility — non-destructive **(E)** (before W6 tier **A** **PASS**; **no** upload execution in this experiment):

| Step | Action |
|------|--------|
| 1 | Record installed **`arduino-cli version`** on maintainer Windows host. |
| 2 | Inspect **`arduino-cli upload --help`** — confirm **`-i` / input-file** semantics for precompiled Intel HEX. |
| 3 | Build reference AVR project (**W4**); construct the same command string as **`AvrFirmwareUploadRunner`** (~L319–L321) with real **`.hex`** path and a **placeholder** port — verify quoting and Windows path handling in the log template **without** launching upload. |
| 4 | **Do not** treat invalid-port upload, help text alone, or sketch **`--input-dir`** success as proof of G2 HEX upload. |
| 5 | Reserve **actual upload execution** for **W6 tier B** (hardware) or controlled tier **A** with real board connected. |

**Distinction **(P)**:** CLI syntax compatibility ≠ correct command construction ≠ successful **`PipedProcess` launch** ≠ successful firmware on MCU — each recorded separately.

**G1 fallback (direct `avrdude`):** **(OQ)** only if **(E)** shows a **G2** limitation on the supported CLI version — not because sketch upload works on Windows **(U)** v4.4.

### G.4 Project metadata **(P)**

Symmetric to macOS **(S)** `wizard.script` ~L1014–L1019:

```text
avr/windows_managed @value=true
avr/upload       @fqbn=arduino:avr:mega
avr/upload       @hex=$(TARGET_OUTPUT_DIR)$(TARGET_OUTPUT_BASENAME).hex
```

**Resolved **(S)+(P)**:** **`ReadUploadMetadata`** today **requires** **`macos_managed@value=true`** (`AvrFirmwareUploadRunner.cpp` ~L116–L121). W6 **must** extend acceptance to **`windows_managed`** (keep macOS node unchanged). Separate markers preferred over breaking existing Mac projects.

### G.5 Acceptance tiers **(P)**

| Tier | Windows examples |
|------|------------------|
| **A** | Runner precedence **§E.1**; G2 **(E)** steps 1–3; on hardware or mocked run: correct HEX path, COM in log, exit status, coordinator |
| **B** | Physical **Mega 2560** upload + firmware runs + Serial Monitor **9600** TX **(R)** |

---

## H. Serial Monitor reuse **(P)**

- No new pane; **View → Arduino Serial Monitor** **(S)**.
- **v4.4.1** Windows monitor: full acceptance **pending** — record **B** tier serial as **SKIP** or **PASS** per milestone state **(P)**.
- Upload coordinator must release COM port same as Arduino upload on Windows **(R)**.

---

## I. Safety and hardware boundaries **(P)**

Same as v4.10 **§I** — no fuse/lock/bootloader programming in upload path.

---

## J. Proposed architecture (Windows)

```text
File → New → Project → AVR Project
    |
    +-- [W1 hygiene] Clear stale OnLeave_* or AVR no-op ProjectPath handler
    |
    +-- [Windows only] Toolchain page (detect avr-gcc + srec_cat; user-install policy)
    |
    +-- Existing: Project path → Compiler (avr-gcc) → OnLeave L1–L4 [W2]
    |
    +-- Processor page [W2a: optional CLI board hint → comboboxProc]
    |
    +-- SetupProject (unchanged templates & post-build)
    |       Extensions: windows_managed [W5/W6]; upload metadata Mega [W6]
    |
    v
Build  → avr-gcc → bin\Debug\*.hex + artifacts
Run    → W5: NOT *.elf; W6: AvrFirmwareUploadRunner + arduino-cli
Monitor → Arduino Serial Monitor (v4.4.1 infrastructure)
```

---

## W0 — Architectural investigation record (2026-12-29) **(S)**

Consolidated deliverables from Investigations 1–6 (detail in **§C.2–C.6**, **§E.1**, **§G.3**). No product code changed in W0.

| Investigation | W0 outcome |
|---------------|------------|
| **1 — Squirrel lifecycle** | Root-table persistence + incomplete **`ClearWizState`** cause stale **`OnLeave_ProjectPathPage`**. **W1:** approach **A** (+ optional **B** on AVR). Regression matrix in **§C.6**. |
| **2 — Toolchain detection** | **`AutoDetectCompiler`** / **`compiler_avr-gcc.xml`** traced; master preserve rule confirmed. **W2:** **L1–L4** policy **§C.3** (**W4** definitive build). MSYS2/Arduino layout **(R)**. |
| **3 — SRecord** | **`srec_cat`** only for **Ext** + fuse-split MCUs. **W3:** gate **`OnLeave_processorChoice`**. |
| **4 — Runner dispatch** | Windows lacks AVR runner registration and macOS guard; **`.elf` run risk** **(S)**. **W5/W6:** register runners + guard + metadata. Negative tests in **§E.1**. |
| **5 — G2 upload** | Command **`-i <hex>`**; macOS-only wrapper. **W6:** port to MSW + **`windows_managed`**. **§G.3** non-destructive **(E)** before W6 tier **A**. |
| **6 — Acceptance** | **SOFTWARE COMPLETE** / **HARDWARE VALIDATED** / **RELEASED** in **§A.3**; strengthened **W4** clean build below. |

**W0 acceptance (this document):** **PASS (source)** **2026-12-29**. **(R)** maintainer GUI repro (**§C.6**) and toolchain layout matrix (**§C.3**) feed **W1**/**W2** sign-off — not re-done in W0.

**Browser handoff URLs **(OQ)**:** WinAVR / SRecord official download pages — still **(E)** for user-facing copy; no URL locked in W0.

---

## K. Milestone matrix

Sequential: **do not start the next milestone until the previous one is accepted.** Order: **… → W2 → W2a → W3 → … → W8**.

### W0 — Architectural investigation **ACCEPTED (source) 2026-12-29**

| Field | Content |
|-------|---------|
| **Objective** | Six investigations recorded in **§W0** / **§C** / **§E** / **§G**; no implementation. |
| **Boundary** | Planning edits only. |
| **Acceptance** | **PASS (S)** — investigations 1–6 documented with file references. |
| **Deferred **(R)**** | Hook-leak GUI repro; WinAVR/MSYS2/CLI layout experiments on maintainer PC. |

### W1 — Wizard shell + hook hygiene **ACCEPTED (U) 2026-12-29**

| Field | Content |
|-------|---------|
| **Objective** | Windows toolchain **info** page; **§C.6** approach **A** in **`wiz.cpp` `ClearWizState`**; optional AVR **`OnLeave_ProjectPathPage`**. |
| **Reuse** | `avr/wizard.xrc` pattern from **AvrToolchainMac**. |
| **Files** | `avr/wizard.script`, `avr/wizard.xrc`, `wiz.cpp`. |
| **Boundary** | No Runner changes. |
| **Acceptance** | **§C.6** regression matrix **PASS** **(R)**; toolchain page status **(R)**. |

### W2 — Compiler auto-detect + validation **ACCEPTED (U) 2026-12-29**

| Field | Content |
|-------|---------|
| **Objective** | **`OnLeave_CompilerPage`** (Windows): **§C.3** **L1–L4** using **`master`**-qualified tools for **W2 acceptance validation** (temporary); **W3 removes L3/L4 executable-smoke** from the normal wizard flow. |
| **Reuse** | Transpose macOS gate; Windows **`NUL`** for **L3**; **L4** minimal link in temp dir **(P)** or **(E)** harness if Squirrel insufficient **§C.3**. |
| **Files** | `avr/wizard.script`; **`compiler_avr-gcc.xml`** only if **(R)** MSYS2 layout fails. |
| **Boundary** | No upload; **not** full wizard project build (**W4**). |
| **Implementation **(U)**** | **`AvrWinAllowForward`** on **`OnLeave_CompilerPage`** (`PLATFORM_MSW`): **L1–L4** **§C.3**; **`%TEMP%\\cb_avr_w2_smoke`** link smoke via **`IO.*`** (W2 acceptance); optional WinAVR SourceForge browser on L1 fail (no IDE download). |
| **Acceptance** | **§C.3** matrix **(R)** including **L4**; **L3 pass alone ≠ W2 PASS**. |

### W2a — Connected board → processor hints **ACCEPTED (U) 2026-12-29**

| Field | Content |
|-------|---------|
| **Objective** | **§C.7** — when exactly one connected board maps to a known FQBN, preselect **`comboboxProc`** (**`-mmcu=`**); no block if CLI absent. |
| **Reuse** | **`arduino-cli board list`** JSON parsing from **v4.4** Arduino wizard **(S)**; optional C++ **`arduino_cli_shared`** from plugin **(OQ)** vs Squirrel-only duplicate **(P)** minimize scope. |
| **Files** | `avr/wizard.script` (**`OnEnter_processorChoice`**); optional static hint on processor page **(OQ)**. |
| **Implementation **(U)**** | **`AvrWinApplyProcessorBoardHint`** — silent **`AutoDetectCompiler("arduino-cli")`**, JSON parse, FQBN map **`arduino:avr:mega`→`atmega2560`**, **`arduino:avr:uno`→`atmega328p`**; stashes **`AvrWinUploadFqbn`** for **W6**. |
| **Boundary** | **No** new compiler profile; **no** `arduino-cli compile`; **no** IDE CLI install; **no** SAMD/CPX MCU mapping; does not expand **W6** upload FQBN table beyond **(P)** initial map. |
| **Depends on** | **W2** **PASS**. |
| **Acceptance **(R)**** | Mega only, **COM** connected, CLI configured: processor shows **`atmega2560`** without manual scroll. Unplugged / no CLI: unchanged default or saved index. Two boards: **no** auto-preselect. User may change combobox after hint. Arduino sketch wizard regression **(R)**. |
| **Acceptance **(R) optional**** | Uno → **`atmega328p`** when map entry shipped. |

### W3 — SRecord gate **(R)**

| Field | Content |
|-------|---------|
| **Objective** | **§C.2** — **`OnLeave_processorChoice`** conditional **`srec_cat`** gate (runs after **W2a** hint on same page). Also remove the W2 executable-smoke calls used for **L3 (preprocess)** and **L4 (compile/link)** from the normal wizard flow to avoid permission warnings during routine use. |
| **Reuse** | v4.10 §C.2 mode **A**; allow **Ext** off without SRecord. |
| **Files** | `avr/wizard.script`, tooltip if needed. |
| **Depends on** | **W2a** **PASS** (recommended order). |
| **Acceptance** | Ext on + no **`srec_cat`** → block **(R)**; Ext off → allow **(R)**; tool runs when present **(R)**. |

### W4 — Build acceptance **(R)**

| Field | Content |
|-------|---------|
| **Objective** | **Definitive** toolchain proof: reference scenario matches v4.10 **§B.4.6–§B.4.7** — **`atmega2560`**, **Debug**, default checkboxes (**Hex, Map, Ext, Lss** on), **`srec_cat` available**, project basename **`<name>`** (e.g. **`avr`**). |
| **Reuse** | Unchanged **`SetupProject`** / post-build **(S)** `avr/wizard.script`. |
| **Clean build **(P)**** | Prefer **Project → Clean** on **Debug** for the test project. If manual cleanup needed: delete only that project's **`bin\Debug\`** outputs and matching **`obj\Debug\`** (or IDE object dir for that target) — **never** blanket-delete unrelated trees. |
| **Artifacts **(S)**** | Under **`bin\Debug\`**, basename **`<name>`**, per v4.10 **§B.4.6**: **(A)** link — **`.elf`**; **(B)** default checkboxes — **`.map`**, **`.lss`**, **`.hex`**, **`.eep`**, **`.lock`**, **`.sig`**, **`.fuse`**; **(C)** **Ext** + **atmega2560** **`[LOW:HIGH:EXTENDED]`** — **`.lfs`**, **`.hfs`**, **`.efs`**. **Eleven** outputs total. Editorial compare **§B.4.6** ↔ **`wizard.script`** post-build **(S)**: **no (OQ) discrepancy** **2026-12-29**. |
| **Acceptance **(R)**** | After clean: one **Build** success; **all eleven** files freshly created; stale files from prior builds **do not** count as **PASS**. |

### W5 — Run behaviour (no ELF on host) **(R)**

| Field | Content |
|-------|---------|
| **Objective** | **§E.1** — register **`AvrFirmwareRunner`** on Windows; **`compilergcc`** guard; **`windows_managed`** marker. |
| **Reuse** | macOS **`AvrFirmwareRunner`** + **`#ifdef __WXMSW__`** block parallel to ~L2664–L2674. |
| **Files** | `avrfirmwarerunner.{h,cpp}`, `compilergcc.cpp`, `avr/wizard.script`. |
| **Boundary** | **No** requirement that **`AvrFirmwareUploadRunner`** be registered or accept projects (W6 scope). Upload metadata on disk optional; if present without W6, must still block **`.elf`**. |
| **Acceptance** | **§E.1** **W5** negative-path table only **(R)**; **no** host **`.elf`** execution. |

### W6 — Firmware upload (Mega, COM) **(R)**

| Field | Content |
|-------|---------|
| **Objective** | **§G.3** — enable **`AvrFirmwareUploadRunner`** on Windows; **`ReadUploadMetadata`** + wizard extensions; **Runner precedence §E.1**. |
| **Reuse** | Existing G2 command and v4.4 plumbing. |
| **Files** | `AvrFirmwareUploadRunner.{h,cpp}`, `arduino.cpp`, `avr/wizard.script`. |
| **Pre-gate **(E)**** | **§G.3** non-destructive CLI compatibility sequence (steps 1–3); **not** invalid-port upload. |
| **Acceptance — (A)** | **(E)** G2 syntax/quoting; **§E.1** runner precedence + **W6** negative-path table **(R)**; successful upload **launch** on connected board optional for tier **A** vs tier **B** per **§A.3**. |
| **Acceptance — (B)** | Physical Mega upload + firmware run **(R)** or **SKIP** — **not** inferred from tier **A**. |

### W7 — Serial Monitor **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Monitor usable with AVR project; **9600** demo firmware **(S)** `main.c`. |
| **Reuse** | v4.4.1 pane; coordinator from W6. |
| **Acceptance — (A)** | Open monitor, connect COM **(R)**. |
| **Acceptance — (B)** | RX **Hello World** after upload **(R)** or **SKIP** if v4.4.1 Windows pending. |

### W8 — Regression & documentation **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Arduino wizard unchanged; macOS AVR unchanged; second AVR wizard detect-only; **README.windows.md** AVR subsection. |
| **Acceptance** | Matrices in §L; docs stub **(R)**. |

---

## L. Acceptance criteria (product)

Record milestone results as **PASS** / **FAIL** / **SKIP**. Map aggregate outcomes to **§A.3** (**SOFTWARE COMPLETE**, **HARDWARE VALIDATED**, **RELEASED**). **SKIP ≠ PASS.**

### L.1 Software (tier A)

On Windows, a user can:

1. Select **AVR Project** without cross-wizard script pollution **(W1)**.
2. See clear prerequisites when AVR GCC or **`srec_cat`** is missing **(W2–W3)**.
3. Obtain working **`avr-gcc`** without manual executable directory editing when tools are installed in detectable locations **(W2)**.
4. With one recognized board connected, see the matching processor preselected **(W2a)**; may still change it manually.
5. Generate and **Build** default-template project **(W4)**.
6. **Never** execute AVR firmware as native Windows **Run** target **(W5)**.
7. **Upload** via explicit **Run** when CLI + board configured **(W6)**.
8. Open **Arduino Serial Monitor** while AVR project is open **(W7)**.

**Also verify **(R)**:** macOS v4.10 AVR regression; **Arduino** wizard regression; no fuse programming in upload path.

### L.2 Physical hardware (tier B)

Record **PASS** / **FAIL** / **SKIP** separately:

- Mega 2560–class upload **(W6)**.
- Firmware runs on MCU **(W6)**.
- Serial **9600** after upload **(W7)**.

---

## M. Expected files (implementation phase)

| File / area | Milestones |
|-------------|------------|
| `src/plugins/scriptedwizard/wiz.cpp` | W1 (optional `ClearWizState`) |
| `src/plugins/scriptedwizard/resources/avr/wizard.script` | W1–W6 (incl. **W2a**) |
| `src/plugins/scriptedwizard/resources/avr/wizard.xrc` | W1 |
| `src/plugins/compilergcc/resources/compilers/compiler_avr-gcc.xml` | W2 **(E)** |
| `src/plugins/compilergcc/avrfirmwarerunner.{h,cpp}` | W5 |
| `src/plugins/compilergcc/compilergcc.cpp` | W5 |
| `src/plugins/arduino/AvrFirmwareUploadRunner.{h,cpp}` | W6 |
| `README.windows.md` | W8 |
| `plans/versioning_plan.md` | Index on release |

---

## N. Locked vs open decisions

| Topic | Status |
|-------|--------|
| Keep **`avr-gcc`** compiler id | **Locked** |
| Keep templates / post-build contract | **Locked** |
| Default project requires **`srec_cat`** (mode A) | **Locked** (v4.10 §C.2) |
| No IDE toolchain download in v4.10.1 | **Locked** **(P)** |
| Upload via Runner + Arduino plugin | **Locked** **(P)** |
| Mega / `arduino:avr:mega` initial FQBN map | **Locked** **(P)** for **W6** upload; **W2a** hints may also map **Uno** **(P)** without widening upload until explicit milestone |
| W2a FQBN map expansion | **Open (OQ)** beyond Mega (+ optional Uno **(P)**) |
| W2a Squirrel vs `arduino_cli_shared` | **Open (P)** — prefer reuse over duplicate JSON parser **(OQ)** |
| Browser handoff URL(s) for AVR GCC / SRecord | **Open (E)** — pick at W2/W3 doc time |
| `windows_managed` vs unified `avr/managed` | **Resolved (S)+(P)** — keep **`macos_managed`**; add **`windows_managed`**; extend **`ReadUploadMetadata`** **§G.4** |
| W1 hook hygiene | **Resolved (S)+(P)** — **`ClearWizState` stub `OnLeave_ProjectPathPage`** (A); optional AVR no-op (B) **§C.6** |
| G2 vs G1 on Windows | **G2 preferred (S)+(P)** — **`-i`** in tree; **(E)** §G.3 steps 1–3 before W6 tier **A**; G1 only if **(E)** proves G2 limitation |
| W2 L4 in Squirrel | **Resolved (U)** — **`IO.CreateDirectory` / `WriteFileContents` / `Execute` / `RemoveFile`** in **`AvrWinSmokeCompileLink`** **§C.3** |
| Serial **B** tier vs v4.4.1 Windows gate | **Open (OQ)** W7 |
| MSYS2 master/include layout | **Open (R)** W2/W4 — may need XML or wizard messaging only if build fails |

---

## O. Stop conditions **(P)**

1. **(E)** §G.3 shows installed **`arduino-cli`** lacks **`-i`** / input-file for external HEX on supported CLI — reassess G1 **(OQ)**; do not trigger from invalid-port upload tests.
2. Runner extension requires new compiler definition — **stop** (violates constraint).
3. Hardware tier **B** **SKIP** — software tier **A** may still complete; do not claim hardware-validated upload without **PASS** or explicit product acceptance (v4.10 §A.3).

---

## P. Documentation deliverables

- This plan (**authoritative** for v4.10.1).
- Index entry in `plans/versioning_plan.md`.
- **`README.windows.md`**: prerequisites (WinAVR or MSYS2 AVR GCC, SRecord, **`arduino-cli`** for upload), wizard flow, no bundled toolchain.

---

## Q. Evidence summary

| Claim | Source |
|-------|--------|
| Windows post-build uses `cmd /c` for Lss | **(S)** `avr/wizard.script` |
| WinAVR search in XML | **(S)** `compiler_avr-gcc.xml` |
| macOS gates `PLATFORM_MAC` only | **(S)** `avr/wizard.script` |
| AVR runners macOS-only | **(S)** `#ifdef __WXMAC__` in runner sources |
| Arduino Windows upload accepted | **(P)** v4.4 plan |
| SFML error on AVR wizard | **(U)** user report; **(S)** stale `OnLeave_ProjectPathPage` **§C.6** |
| Windows `PathIsRunnableExecutable` | **(S)** `compilergcc.cpp` ~L183–L188 |
| v4.10 contract frozen | **(S)** v4.10 §B.4 |
| W0 investigations 1–6 | **(S)** this plan **§W0**, **2026-12-29** |

---

## R. Relationship to other roadmap items

| Plan | Interaction |
|------|-------------|
| **v4.10B** (Arduino CPX) | Independent; regression matrix **W8** runs Arduino **Uno/Mega** smoke, not AVR Project. |
| **v4.12.1** (GDAL Windows) | Shared scripted-wizard infrastructure (`wiz.cpp`, hook hygiene) — coordinate if both touch `ClearWizState`. |
| **v3.7b** (SDCC Windows) | Primary precedent for detect + browser handoff. |