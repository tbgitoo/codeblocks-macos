# Code::Blocks v4.10 — AVR project wizard on Apple Silicon

**Status: Planning.**

**Do not commit**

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

v4.10 is **DONE** when **M1–M8** acceptance tests pass on Apple Silicon, hardware-dependent tests are explicitly marked PASS/FAIL/SKIP, and `plans/versioning_plan.md` records **Released** or **Complete (macOS)** with tag reference.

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
| Compiler page | **(S)** `avr/wizard.script` | `AddCompilerPage(_("GNU AVR GCC Compiler"), _T("avr*"), …)` |
| Templates | **(S)** `avr/files/main.c`, fuse variants | Minimal sample; no redesign in v4.10. |
| Default artifact checkboxes | **(S)** `avr/wizard.xrc` | **Hex, Map, Ext (fuse/lock/sig), Lss** default **on** → default project **requires** `srec_cat` for fuse extraction (**§C.2**). |
| Post-build commands | **(S)** `wizard.script` `SetupProject` | `srec_cat` on `.fuse` Intel hex for `.lfs`/`.hfs`/`.efs` when fuse bytes exist. |
| Target type | **(S)** `wizard.script` | `target.SetTargetType(ttNative)` for Debug/Release → host **Run** tries to launch `.elf` (**root cause of status 126**). |

### B.3 Toolchain acquisition facts **(U)**

- **`avr-gcc`** not in Homebrew **core**; **osx-cross/avr** tap provides toolchain.
- `brew tap osx-cross/avr` succeeded; install failed until user **trusted** third-party formulae (**avr-gcc@9**, **avr-binutils**) **(U)**.
- **SRecord** available as Homebrew formula **`srecord`** (supplies **`srec_cat`**) **(U)**.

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
- **No** tap, trust, or multi-formula orchestration today **(S)**.
- Formula token allowlist permits **`/`** and **`@`** in names **(S)** — sufficient for tap-qualified names once trust exists.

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
| **`Runner` `Prepare`/`Run`** | Arduino upload on **Run** | **Preferred** for **upload** on explicit Run when upload profile configured **(§G)**. |
| **`SetHostApplication`** | MCS51 **`s51`** | **Not** for AVR (no simulator in scope). |
| Disable Run | — | Acceptable if Upload is separate menu/alias and Run is disabled with explanation **(P)**. |

### E.2.1 Locked direction **(P)**

- **Build / Rebuild:** unchanged **native compile** targets producing `.elf`.
- **Run / Build+Run on macOS AVR-managed projects:**
  - **Must not** queue host execution of `.elf`.
  - **Default product behaviour (P):** **Run** triggers **bootloader upload** of active target’s **`.hex`** (same user intent as Arduino **Build+Run** after build), **only** when upload metadata present and HEX exists; otherwise **clear message** in Build log / upload log — **no silent no-op**.
  - **Alternative (open **E**):** disable Run entirely; provide **Project → Upload** only — decide in **M5** based on UX review.

**Constraint:** implement via **`RunnerManager`** + project **Extensions** marker — **do not** fork a second process framework **(user requirement)**.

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
| AVR GCC toolchain | `avr-gcc` binary + optional brew formulae from tap | Tap **osx-cross/avr** then install **primary meta-formula or documented pair** — **exact names fixed in M2** after `brew formula osx-cross/avr` probe **(E)** — do **not** pin `@9` in code without maintenance note **(P)**. |
| Binutils (if separate formula) | `avr-objcopy --version` | Same tap; trust if required **(U)**. |
| SRecord | `srec_cat --version` / `brew --prefix --installed srecord` | **`brew install srecord`** (core formula) **(U)**. |

Required binaries for default project: **`avr-gcc`**, **`avr-g++`**, **`avr-objcopy`**, **`avr-objdump`**, **`avr-size`**, **`srec_cat`** **(S)** post-build + **(U)**.

### F.3 Proposed `macbrew` extensions **(P)**

Minimal additions beside existing install/query:

```text
MacBrewTapQuery(tap)     → installed / missing / brew_unavailable
MacBrewTapAdd(tap)         → consent + sync `brew tap <tap>` (allowlist: osx-cross/avr only)
MacBrewFormulaTrusted(f)   → parse `brew untrusted` / trust state **(E)** exact CLI in M2
MacBrewTrustFormula(f)     → consent + `brew trust <f>` (allowlist formulae from tap only)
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

### G.5 Hardware acceptance **(R)**

USB upload PASS requires physical **Arduino Mega 2560** (or compatible bootloader). Without hardware: mark **SKIP**; do not claim upload acceptance.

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
    |       Wizard.AutoDetectCompiler("avr-gcc") + avr-gcc validation
    |
    +-- Existing: path, compiler page (avr-gcc), processor page
    |
    +-- SetupProject (unchanged templates & post-build contract)
    |       Extensions: avr/managed + upload metadata (Mega 2560 case)
    |
    v
Build  → avr-gcc via configured global profile → bin/*/avr.hex + artifacts
Run    → Runner upload (explicit) — NOT avr.elf
Monitor → existing Arduino Serial Monitor facility
```

---

## K. Milestone matrix

Sequential: **do not start milestone N+1 until N is accepted.**

### M1 — Freeze AVR wizard contract **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Document generated `.cbp` shape, defaults, post-build, and failure modes on macOS today. |
| **Reuse** | Existing wizard only. |
| **Files** | `plans/` notes only; optional checklist in this doc §B. |
| **Boundary** | No functional code changes. |
| **Acceptance** | Written contract signed off; reproduce **126** Run and **srec_cat** miss **(U)** on clean machine. |
| **Stop** | If template must change to build at all — escalate before M2. |

### M2 — Toolchain detection & Homebrew acquisition **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Detect/install AVR toolchain + **srecord** with tap/trust consent. |
| **Reuse** | `macbrew` + Squirrel bindings; new tap/trust helpers **(P)**. |
| **Files** | `macbrew.{h,cpp}`, `wiz.cpp`, `avr/wizard.script`, `avr/wizard.xrc` (pages), `macbrew` Squirrel exposure. |
| **Boundary** | No compiler XML yet; no project generation changes. |
| **Acceptance** | **(R)** detect existing install; **(R)** fresh install path on machine without AVR; decline-trust aborts cleanly; repeat wizard does not re-trust. |
| **Stop** | If Homebrew trust cannot be invoked non-interactively except via user-approved single shot — document manual path and pause. |

### M3 — Compiler profile integration **(R)**

| Field | Content |
|-------|---------|
| **Objective** | `avr-gcc` auto-detect on Apple Silicon without manual settings UI. |
| **Reuse** | `Wizard.AutoDetectCompiler`, `compiler_avr-gcc.xml` search paths (SDCC pattern). |
| **Files** | `compiler_avr-gcc.xml`, `avr/wizard.script` validation gate before `SetupProject`. |
| **Boundary** | No upload/Run changes. |
| **Acceptance** | **(R)** `detected=1`, valid master, `avr-gcc -mmcu=atmega2560` smoke; preserve valid pre-existing master **(R)**. |
| **Stop** | If XML change breaks Windows/Linux autodetect — revert to macOS-only wizard-side path override **(P)** fallback. |

### M4 — Build acceptance **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Fresh wizard project builds all default artifacts including `srec_cat` steps. |
| **Reuse** | Unmodified `SetupProject` logic. |
| **Files** | None beyond M2–M3. |
| **Acceptance** | **(R)** artifact list matches §B.1; post-build exit 0. |
| **Stop** | Template/post-build defect — fix only with demonstrated bug, not redesign. |

### M5 — Correct AVR Run behaviour **(R)**

| Field | Content |
|-------|---------|
| **Objective** | No native execution of `avr.elf` on macOS. |
| **Reuse** | `RunnerManager` dispatch **(S)** `CompilerGCC`; pattern from Arduino **(S)**. |
| **Files** | `avr/wizard.script` (Extensions), possibly `plugins/arduino/*Runner*`, `compilergcc` only if required for enablement **(R)** inspect first. |
| **Boundary** | Do not change Program Console. |
| **Acceptance** | **(R)** Run does not execute ELF; user-visible message or upload handoff per §E.2.1. |
| **Stop** | If Runner coupling is unsafe for non-AVR projects — tighten `Accepts`. |

### M6 — Firmware upload (Mega 2560 USB) **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Upload `bin/*/avr.hex` via reused upload infrastructure. |
| **Reuse** | `PipedProcess`, Upload log, monitor coordinator, `arduino-cli` discovery **(S)**. |
| **Files** | `src/plugins/arduino/` (Runner extension or sibling runner), `avr/wizard.script` metadata. |
| **Boundary** | No ISP; no Arduino CLI compile. |
| **Acceptance** | **(R)** hardware PASS on Mega 2560; **(R)** failure logs exit code; port busy handled. |
| **Stop** | **(E)** fails — document fallback **G1** vs **G2** before coding. |

### M7 — Serial Monitor **(R)**

| Field | Content |
|-------|---------|
| **Objective** | User opens existing Serial Monitor; TX/RX after upload. |
| **Reuse** | `ArduinoSerialMonitorPane` **(S)**. |
| **Files** | Ideally none; optional wizard text. |
| **Acceptance** | **(R)** monitor works while AVR project open; upload+reconnect policy unchanged from Arduino **(S)**. |
| **Stop** | None. |

### M8 — Regression & repeat-run **(R)**

| Field | Content |
|-------|---------|
| **Objective** | No regressions; second wizard run uses existing toolchain. |
| **Reuse** | Full stack. |
| **Files** | — |
| **Acceptance** | Arduino wizard **unchanged** **(R)**; SDCC/D/Qt6 spot-check **(R)**; Windows AVR wizard smoke **(R)** if XML touched. |
| **Stop** | Any cross-wizard regression blocks release. |

---

## L. Acceptance criteria (product)

On Apple Silicon, a user can:

1. Select **AVR Project**.
2. Use existing toolchain **or** explicitly authorize tap/trust/install.
3. Obtain working **GNU GCC Compiler for AVR** without manual executable directory editing.
4. Generate ordinary AVR C project (default templates).
5. **Build** successfully (default artifacts).
6. **Never** execute AVR firmware as native macOS program.
7. **Upload** prebuilt **`.hex`** to compatible **Mega 2560** **(R)** hardware.
8. Open **Arduino Serial Monitor** (standalone menu).
9. Repeat without reinstalling.

**Also verify:**

- Arduino wizard unchanged **(R)**.
- Serial Monitor behaviour unchanged **(R)**.
- Valid pre-existing AVR profile preserved **(R)**.
- Windows/Linux AVR unchanged **(R)**.
- No fuse/bootloader programming in upload path **(R)**.

---

## M. Expected files (implementation phase)

| File / area | Milestones |
|-------------|------------|
| `src/plugins/scriptedwizard/macbrew.{h,cpp}` | M2 |
| `src/plugins/scriptedwizard/wiz.cpp` | M2 |
| `src/plugins/scriptedwizard/resources/avr/wizard.script` | M2–M6 |
| `src/plugins/scriptedwizard/resources/avr/wizard.xrc` | M2 |
| `src/plugins/compilergcc/resources/compilers/compiler_avr-gcc.xml` | M3 |
| `src/plugins/arduino/ArduinoRunner.*` or new `Avr*Runner*` | M5–M6 |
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
| Exact `brew` trust/tap CLI wiring | **Open (E)** M2 |
| Exact osx-cross formula names / meta package | **Open (E)** M2 |
| G2 vs G1 upload command | **Open (E)** before M6 |
| Run = upload vs disabled Run + menu only | **Open (E)** M5 UX |

---

## O. Stop conditions (program)

1. Cannot satisfy Homebrew trust/install policy without violating “no silent trust”.
2. `arduino-cli` cannot upload external HEX and **avrdude** path would duplicate large Arduino CLI surface — reassess scope.
3. Any change forces new compiler definition — **stop** (violates constraint).
4. Hardware upload untestable — ship with **BUILD+MONITOR** acceptance only and upload marked **experimental** (requires explicit product decision).

---

## P. Documentation deliverables

- This plan (**authoritative** for v4.10).
- Short index entry in `plans/versioning_plan.md`.
- User-facing **`README.macos.md`** subsection: osx-cross/avr third-party tap, trust, and optional **srecord** — after **M8**.

---

## Q. Evidence summary

| Claim | Source |
|-------|--------|
| AVR wizard registers globally | **(S)** `config.script` |
| `ttNative` + `.elf` output | **(S)** `avr/wizard.script` |
| Default checkboxes require `srec_cat` | **(S)** `wizard.xrc` |
| `macbrew` has no tap/trust | **(S)** `macbrew.h` |
| `AutoDetectCompiler` bridge | **(S)** `wiz.cpp` |
| AVR XML lacks Homebrew bins | **(S)** `compiler_avr-gcc.xml` |
| Arduino upload uses `build/` input-dir | **(S)** `ArduinoRunner.cpp` |
| Arduino Runner accepts only `arduino/managed` | **(S)** `ArduinoRunner::Accepts` |
| Serial Monitor is plugin-global menu | **(S)** `arduino.cpp` |
| Toolchain/trust/install narrative | **(U)** planning input |
| Successful AVR build after manual path | **(U)** |
| Run status 126 | **(U)** |