# Code::Blocks v4.10B — Circuit Playground Express on Windows (Arduino project wizard)

**Status: IMPLEMENTATION IN TREE — 2026-12-24; Windows M1 hardware E2E pending (R).** **§5.5** shipped in shared `wizard.script` + CPX template. Hardware E2E inside **Code::Blocks** on Windows is **not** claimed complete. macOS counterpart: **[versioning_plan_v4_10A.md](versioning_plan_v4_10A.md)** (**COMPLETE** on Apple Silicon). Index: [versioning_plan.md](versioning_plan.md). **Depends on:** Arduino wizard + Runner from [versioning_plan_v4_4.md](versioning_plan_v4_4.md); Serial Monitor from [versioning_plan_v4_4_1.md](versioning_plan_v4_4_1.md). **Does not modify** the separate **AVR Project** wizard ([versioning_plan_v4_10.md](versioning_plan_v4_10.md)).

**Guiding question:** what is the smallest work required so a Windows user with **installed Code::Blocks** can use **File → New → Project → Arduino project** to create, **Build**, and **Run**-upload firmware to a **physical Adafruit Circuit Playground Express** using the **same** `arduino-cli` integration already proven on macOS **v4.10A** — without a new wizard, without regressing AVR boards, and without manual `sketch.yaml` editing in the normal workflow?

Evidence tags: **(S)** repository source read in tree; **(U)** user/hardware experiment (standalone CLI or CB); **(P)** planned implementation; **(R)** milestone verification required; **(I)** technical inference.

---

## 1. Objective and scope

### 1.1 Objective

Extend **behavioral parity** of the existing **Arduino project** wizard on **Windows** with **v4.10A** (macOS): FQBN-driven board selection, FQBN-derived core install (`arduino:samd` for CPX), generated `sketch.yaml` / `.ino` / `.cbp`, **Build** via `arduino-cli compile`, **Run** via **ArduinoRunner** upload — **no** separate CPX wizard, **no** UF2 path, **no** direct ARM toolchain in Code::Blocks.

### 1.2 In scope

| Item | Note |
|------|------|
| Same wizard | `src/plugins/scriptedwizard/resources/arduino/` |
| CPX FQBN | **`arduino:samd:adafruit_circuitplayground_m0`** **(U)** |
| Windows **M1** acceptance | **A1–A13** **§6** (Code::Blocks integration tests) |
| **CPX example `.ino`** | CPX FQBN **§5.5**: NeoPixel ring demo **plus** **9600** baud periodic **`Hello World`** for Serial Monitor **§6.3**; other FQBNs keep **`files-template`** |
| **CPX NeoPixel hardware test** | Required **M1** **A7–A10** using wizard-generated `.ino` **§6.3** |
| AVR regression on Windows | Uno / Mega paths + **offline Uno** **§4.0 C**; still use existing **`files-template`** |
| Conditional fixes | Only if **M1** fails — mirror **v4.10A §4.2** |

### 1.3 Out of scope

Separate CPX wizard; AVR Project wizard changes; UF2 copy; new board database; MSYS2/MSVC ARM compilers; **replacing** **`files-template`** for **AVR**/**offline Uno** projects; adding Adafruit includes to non-CPX generated sketches. **Allowed:** separate CPX template resource + **`GetGeneratedFile()`** branch keyed on CPX FQBN **§5.5**.

---

## 2. v4.10A reference implementation **(S)**

**v4.10A** delivered **M1** wizard changes in shared **`wizard.script`** and **M2** macOS hardware proof. Policy **§4.0** (auto one board, explicit multi-board, labeled offline Uno, block invalid selection, discovery failure vs zero boards) and mechanics **R1–R7** are documented in [versioning_plan_v4_10A.md §4](versioning_plan_v4_10A.md).

**Planned touch surfaces on macOS (for comparison):**

| Layer | v4.10A change |
|-------|----------------|
| **Wizard** | **`wizard.script`** only (primary) |
| **Build** | `SetupProject()` — `arduino-cli compile --build-path build --libraries libraries`; FQBN from **`sketch.yaml`** |
| **Upload** | **`ArduinoRunner.cpp`** — unchanged on macOS M2 **(U)** |
| **Compiler profile** | **`compiler_arduino-cli.xml`** — PATH `Search for="C"` only on Windows **(S)** |

---

## 3. Verified Windows hardware baseline **(U)**

**Independent of Code::Blocks** — maintainer standalone `arduino-cli` experiments **(U)**.

| Item | Verified |
|------|----------|
| Board | Adafruit Circuit Playground Express, **ATSAMD21G18A** |
| FQBN | **`arduino:samd:adafruit_circuitplayground_m0`** |
| CLI | **0.31.0** |
| Cores | `arduino:avr` **1.8.6**, `arduino:samd` **1.8.14** via `arduino-cli core install arduino:samd` — **no** extra Adafruit index **(U)** |
| Library | Adafruit Circuit Playground **1.12.0** (for NeoPixel test sketch) |
| Detection | `arduino-cli board list` — CPX on **COM4** / later **COM5** **(U)** |
| **NeoPixel acceptance sketch** | **§6.3** — compile, upload, flash verify, on-device **PASS** **(U)** |
| Standalone NeoPixel metrics **(U)** | Flash **33428** bytes (**12%**); RAM **4644** bytes (**14%**); upload + verify **PASS** |

**Not verified **(U)****: The same NeoPixel sketch via **Code::Blocks** wizard → **Build** → **Run** (required **M1** **§6.3**). Prior CB trial used **`default_fqbn: arduino:avr:uno`** (pre–v4.10A or zero-board path) and a **malformed** `sketch.yaml` line (`arduino:samd 1.8.14`); Runner correctly reported missing `default_fqbn` — **not** evidence of SAMD incompatibility.

---

## 4. Repository investigation findings **(S)**

### 4.1 v4.10A wizard functionality already in tree

Static review of **`wizard.script`** **(S)** shows **v4.10A M1 (R1–R7)** is **already present** on the shared cross-platform script (not macOS-only):

| v4.10A ID | Requirement | Present **(S)** |
|-----------|-------------|-----------------|
| **R1** | Board selection **before** core page | `BeginWizard`: Toolchain → **`ArduinoRegisterConnectedBoardPage`** → `ArduinoAvrCore` **L684–693** |
| **R2** | `ArduinoCoreFromFqbn` | **L214–235** |
| **R3** | Dynamic `core install` | **`ArduinoEnsureCoreInstalled(coreId, …)`**; **`OnLeave_ArduinoAvrCore`** **L812–825** |
| **R4** | Core page copy FQBN-neutral | Info: *"board core required for your selected FQBN"* **L691–693** (page id still `ArduinoAvrCore` — cosmetic) |
| **R5** | Board policy **§4.0 A–D** | **`ArduinoRegisterConnectedBoardPage`**, **`OnLeave_ArduinoConnectedBoard`** **L303–809** |
| **R6** | Discovery failure **E** vs zero boards **C** | **`ArduinoConnectedBoardDiscoveryFailed`** separate paths **L307–334** |
| **R7** | `GetGeneratedFile()` verbatim FQBN | **`default_fqbn: ` + `ArduinoSelectedFqbn`** **L851** |
| — | Offline Uno label | **`ArduinoOfflineUnoDisplayLabel`** **L23** |
| — | No silent Uno on bad multi select | Blocks `sel <= 0` **L791–795** |
| — | macOS Homebrew CLI install | **`OnLeave_ArduinoToolchain`**: `PLATFORM == PLATFORM_MAC` only **L707** |

**Conclusion **(S)+(I)****: **R1–R7** need not be re-ported. **v4.10B adds** FQBN-selected CPX example sketch generation **§5.5** (not present today **(S)** — `GetGeneratedFile()` always reads **`files-template`**).

### 4.7 Generated sketch today **(S)**

| `ArduinoSelectedFqbn` | Current `.ino` body **(S)** |
|------------------------|----------------------------|
| Any (incl. CPX) | Always **`arduino/files/files-template`** (Serial / `LED_BUILTIN`) **L836–847** |

**v4.10B target **(P)****: CPX FQBN → NeoPixel example **§6.3**; all other FQBNs → unchanged **`files-template`**.

### 4.2 Arduino CLI discovery **(S)**

| Mechanism | Behavior **(S)** |
|-----------|------------------|
| **`Wizard.AutoDetectCompiler("arduino-cli")`** | `wiz.cpp` → `CompilerXML::AutoDetectInstallationDir()` |
| **`compiler_arduino-cli.xml`** | `<Search envVar="PATH" for="C"/>`; **no** extra Windows paths; macOS adds Homebrew bins |
| **`ArduinoResolveCliExecutable(master)`** | `master/bin/arduino-cli.exe` then `master/arduino-cli.exe` **(MSW)** **L47–64** |
| Backup master | If autodetect fails but saved master still contains `arduino-cli.exe`, treat as detected **(S)** `wiz.cpp` **L2173–2187** |

**User experiment **(U)****: CB detected CLI under **VS Code Arduino extension** assets because that directory is on **PATH** — valid **master** resolution, **not** a hard dependency on VS Code **(I)**. Any PATH entry or manually configured **Settings → Compiler → Arduino CLI** master path is equally valid.

**Standalone installs:** If `arduino-cli.exe` is on PATH (e.g. Arduino CLI MSI / zip), autodetect uses the **directory containing the exe** as master **(S)** `compilerXML.cpp` PATH scan — **sufficient** unless **M1 A1** fails.

**No new installation mechanism planned** **(P)** — Windows has no wizard-driven CLI installer (unlike macOS Homebrew); document user prerequisite in release notes if needed.

### 4.3 Build integration **(S)**

| Item | Windows behavior |
|------|------------------|
| Build command | `arduino-cli compile --build-path build --libraries libraries` **L877** — **no** `--fqbn` |
| FQBN source | Project dir **`sketch.yaml`** `default_fqbn` (arduino-cli convention) |
| Clean | `cmd /c if exist build rmdir /s /q build` **L880–881** |
| Extension | `arduino/managed:value=true` **L875** |

Same as macOS M2 **(U)**. **Do not** add `--fqbn` preemptively **(P)**.

### 4.4 Upload integration — ArduinoRunner **(S)**

| Step | Implementation |
|------|----------------|
| Eligibility | Project extension `arduino/managed` |
| FQBN read | Parse **`sketch.yaml`** `default_fqbn` under common top-level **L327–362** |
| Port resolution | `arduino-cli board list --format json`; match **`default_fqbn`** to `matching_boards[].fqbn`; use `detected_ports[].port.address` (e.g. **COM5**) **L374–561** |
| Multi match | User choice dialog **L682–707** |
| Upload cmd | `arduino-cli upload --input-dir "<build>" -p "<port>"` — **no** `--fqbn` on command **L797–799** |
| Disconnect / no match | Actionable log strings; **Failed** / **Unavailable** |
| COM change | **Prepare** re-runs `board list` each Run **(I)** — new COM if board replugged; **not** persisted in project |

**macOS M2** upload **PASS** without `--fqbn` **(U)**. Runner is **cross-platform**; **expected sufficient** for v4.10B **(P)** unless **A8** fails.

### 4.5 Prior Code::Blocks Windows experiment vs current tree **(U)+(S)**

| Observation | Interpretation |
|-------------|----------------|
| Generated `default_fqbn: arduino:avr:uno` | Consistent with **old** wizard or **offline/zero-board** path — **not** current CPX auto-select **(S)** |
| Invalid YAML `arduino:samd 1.8.14` | User conflated **core version** with FQBN; Runner error correct **(S)** |
| AVR Build OK in CB | Baseline wizard + Runner still work **(U)** |
| SAMD Build/Run in CB | **Not demonstrated** — **M1** gate |

### 4.6 AVR Project wizard **(S)**

**`resources/avr/`** — separate registration in **`config.script`** **L72–73**. **No v4.10B changes.**

---

## 5. Required implementation changes **(P)**

### 5.1 Implementation plus validation

**v4.10A** board/core logic is already in **`wizard.script`** **§4.1**. **v4.10B** still requires **§5.5** so a CPX project is created with the NeoPixel **`.ino`** without manual editing. **M1** validates that path on Windows **§6.3**.

### 5.2 Conditional changes (only if M1 fails)

Mirror [versioning_plan_v4_10A.md §4.2](versioning_plan_v4_10A.md):

| Trigger | Candidate file | Change |
|---------|----------------|--------|
| Build ignores `sketch.yaml` on Windows | `wizard.script` `SetupProject()` | Add `--fqbn` to `build_cmd` |
| Upload fails without explicit FQBN | `ArduinoRunner.cpp` | Append `--fqbn <defaultFqbn>` to upload **(demonstrated only)** |
| `core list` parsing | `wizard.script` | Harden `ArduinoHasExactCore` |
| CLI not found; only non-PATH install | `compiler_arduino-cli.xml` | Optional documented search path **(last resort; avoid VS Code–specific paths)** |
| Wizard page order / handler bug on Win | `wizard.script` | Targeted fix — **no** redesign |

**Do not** modify **`ArduinoRunner`** or compiler XML **for consistency with macOS** without a **failed M1 test** and documented root cause.

### 5.3 Files that may change at implementation time

| File | Likelihood |
|------|------------|
| **`arduino/wizard.script`** | **Required** — **§5.5** `GetGeneratedFile()` CPX branch |
| **`arduino/files/files-template-cpx-neopixel`** (or equivalent) | **Required** — **§6.3** body |
| **`arduino/Makefile.am`** | **Likely** — ship new template |
| **`arduino/ArduinoRunner.cpp`** | **Low** — only if upload fails |
| **`compilers/compiler_arduino-cli.xml`** | **Very low** — only if A1 fails |
| **`arduino/README.macos.md`** | **None** for v4.10B |
| **`README.windows.md`** | **Optional** at **M1 closure** — wizard blurb **§9** |
| **`plans/versioning_plan_v4_10B.md`** | **Required** — test matrix + status |
| **`plans/versioning_plan.md`** | **Required** at closure — not in planning-only task beyond index row |

### 5.4 Platform-specific code policy

**Avoid new `PLATFORM_MSW` branches** unless a demonstrated Windows-only defect requires it **(P)**. CPX example sketch selection is **FQBN-based** (shared script); Windows **M1** is the hardware sign-off platform.

### 5.5 Required: CPX NeoPixel example in generated `.ino` **(P)**

When the wizard’s selected board is the **Circuit Playground Express**, the generated project must ship the **§6.3** NeoPixel sketch as **`<ProjectName>.ino`** — no post-wizard paste step in the acceptance flow.

| Rule | Detail **(P)** |
|------|----------------|
| **Trigger** | **`ArduinoSelectedFqbn == arduino:samd:adafruit_circuitplayground_m0`** (exact match after board page / offline flows that did **not** pick CPX must **not** get NeoPixel code) |
| **Detection scope** | Uses finalized **`ArduinoSelectedFqbn`** at project generation time — same value written to **`sketch.yaml`** **(S)** |
| **Not triggered by** | Other Adafruit boards (e.g. **`arduino:avr:circuitplay32u4cat`**); **offline Uno**; arbitrary SAMD FQBNs without CPX token |
| **AVR / Mega / Uno** | Continue to use **`arduino/files/files-template`** unchanged |
| **Mechanism** | Add resource file e.g. **`arduino/files/files-template-cpx-neopixel`** (name **(OQ)**); extend **`GetGeneratedFile(0)`** in **`wizard.script`** to load CPX template when FQBN matches; mirror existing template read/trim/EOL handling **(S)** **L836–847** |
| **Serial Monitor** | Same contract as default **`files-template`** **(S)**: **`Serial.begin(9600)`** and periodic **`Serial.println("Hello World")`** (~**1** s) for **View → Arduino Serial Monitor** testing — parallel **v4.10A** macOS CPX/Mega acceptance **(U)** **§6.3** |
| **Library** | Sketch `#include <Adafruit_CircuitPlayground.h>` only in CPX-generated projects; **`arduino-cli`** resolves **Adafruit Circuit Playground** from user CLI install (**1.12.0** verified **(U)**) — wizard does **not** vendor the library |
| **Makefile.am** | Package new template file with existing **`arduino/files/`** install rules **(P)** |

**macOS **(P)****: Same FQBN branch applies when macOS user selects CPX (extends **v4.10A** demo from Serial blink to NeoPixel on CPX only); **v4.10B** acceptance remains **Windows M1** **(R)**.

---

## 6. Single milestone M1 — Windows implementation and validation **(P)**

**Goal:** Prove CPX **wizard → Build → Run** on **physical hardware** with **installed Code::Blocks**; regress AVR; record **A1–A13**.

**Implementation authorization:** explicit maintainer go-ahead after this plan.

**Files to touch:** **§5.5** (required) + **§5.3** conditional fixes if tests fail.

### 6.1 Acceptance criteria matrix **(R)**

Record **PASS / FAIL / SKIP**, UI or command, result, limitations. Distinguish **Standalone CLI (U)** from **Code::Blocks (R)**.

| ID | Criterion | Standalone CLI **(U)** | Code::Blocks **(R)** |
|----|-----------|------------------------|----------------------|
| **A1** | Arduino CLI discovery | CLI 0.31.0 works **PASS** | Settings/wizard toolchain step finds usable **`arduino-cli.exe`** |
| **A2** | Board discovery | `board list` shows CPX **PASS** | Wizard shows CPX (auto or list) |
| **A3** | FQBN preservation | N/A | `sketch.yaml` = **`arduino:samd:adafruit_circuitplayground_m0`** |
| **A4** | Core from FQBN | `arduino:samd` used **PASS** | Core step targets **`arduino:samd`** |
| **A5** | Core install | `core install arduino:samd` **PASS** | Missing core install or clear error |
| **A6** | Project generation | N/A | `.ino` = **§6.3** NeoPixel source when CPX FQBN; `sketch.yaml`, `.cbp`, `arduino/managed`, build command; AVR project still **§6.3**-free template |
| **A7** | **Build** (NeoPixel sketch **§6.3**) | CLI compile **PASS** **(U)** | **Build** in CB **PASS**; log shows **SAMD** size (~**33428** B flash / **~4644** B RAM **(U)** reference), not AVR Uno |
| **A8** | **Upload** (NeoPixel) | CLI upload + flash verify **PASS** **(U)** | **Run** / **Build+Run** upload log **PASS** (separate result from **A7**) |
| **A9** | **Physical execution** (NeoPixel) | Red pixel steps around **10**-LED ring every **200** ms **PASS** **(U)** | Same on CPX after CB upload **(R)** — separate from **A7**/**A8** |
| **A9s** | **Serial Monitor** (CPX sketch) | Optional on standalone CLI **(U)** | **View → Arduino Serial Monitor** at **9600** baud: periodic **`Hello World`** **(R)** — same role as **v4.10A** template on macOS **(U)** |
| **A10** | COM reassignment | COM4→COM5 **PASS** **(U)** | After NeoPixel **A9**, replug if needed → **Run** again → upload **PASS** (no COM in project files) |
| **A11** | AVR regression | N/A | Mega or Uno: wizard → **Build** **PASS** |
| **A12** | Offline Uno | N/A | Zero boards → explicit **Arduino Uno (offline project)** → `arduino:avr:uno` → **Build** **PASS** |
| **A13** | Distribution independence | N/A | Installed CB build, not source tree only |

**Gate:** **A7**, **A8**, and **A9** for the **NeoPixel acceptance sketch** inside **Code::Blocks** must each **PASS** independently **(R)**. Standalone CLI **(U)** baseline does **not** substitute for any Code::Blocks bucket.

**Recording rule **(R)****: Log **Build (A7)**, **upload (A8)**, **NeoPixel (A9)**, **Serial (A9s)**, and **A10** separately.

**Gate note:** **A9s** is part of CPX product acceptance **(P)** but may be **SKIP** if upload port busy policy blocks monitor in one session — document limitation.

### 6.2 General M1 procedure **(P)**

After **§6.3** NeoPixel acceptance, run **A11**–**A13** (AVR regression, offline Uno, distribution check) per matrix **§6.1**.

### 6.3 CPX NeoPixel acceptance example **(U) + (R)** — required M1 hardware test

**Purpose:** Prove **library linkage**, **SAMD build**, **upload**, and **on-board execution** through Code::Blocks on Windows. Standalone CLI already verified this sketch **(U)**; the wizard must **emit** it for CPX projects **§5.5**. **`files-template`** remains for non-CPX FQBNs **(P)**.

**Prerequisites **(P)**:**

| Item | Value |
|------|--------|
| Board | Adafruit Circuit Playground Express |
| FQBN | **`arduino:samd:adafruit_circuitplayground_m0`** |
| Library | **Adafruit Circuit Playground 1.12.0** (`arduino-cli lib install "Adafruit Circuit Playground"` or equivalent **(U)**) |
| `sketch.yaml` | Unchanged except wizard-generated **`default_fqbn`** (no manual FQBN edits in normal flow) |

**Sketch content **(U)+(P)** — wizard-generated **`.ino`** for CPX (**§5.5**); combines NeoPixel demo **(U)** with the default template’s **Serial** smoke test **(S)** `files-template` (**9600**, **`Hello World`** ~**1** s). Canonical template source:

```cpp
#include <Adafruit_CircuitPlayground.h>

unsigned long lastPrint = 0;

void setup() {
    Serial.begin(9600);
    CircuitPlayground.begin();
    CircuitPlayground.setBrightness(30);
}

void loop() {
    for (int i = 0; i < 10; i++) {
        CircuitPlayground.clearPixels();
        CircuitPlayground.setPixelColor(i, 255, 0, 0);
        delay(200);
    }

    if (millis() - lastPrint >= 1000) {
        lastPrint = millis();
        Serial.println("Hello World");
    }
}
```

**Expected behavior:**

| Channel | What to observe **(R)** |
|---------|-------------------------|
| NeoPixels | One **red** pixel steps around **ten** LEDs every **200** ms |
| USB serial | **`Hello World`** about once per second at **9600** baud (**A9s**) |

**macOS alignment **(P)****: When **§5.5** ships, macOS CPX projects use this same template (today’s tree still emits **`files-template`** for all FQBNs **(S)**); **v4.10A** macOS proof used Serial **`Hello World`** on the generic template **(U)** — **v4.10B** keeps that Serial contract on the Adafruit CPX example.

**Standalone CLI baseline **(U)** — not a substitute for Code::Blocks rows:

| Step | Result **(U)** |
|------|----------------|
| Compile | Flash **33428** B (**12%**); RAM **4644** B (**14%**) |
| Upload | **PASS** |
| Flash verification | **PASS** |
| Physical execution | **PASS** (moving red LED) |

**M1 procedure in Code::Blocks **(R)**:**

1. Create a CPX project with the existing **Arduino** wizard (connected CPX auto-select or explicit CPX choice).
2. Confirm **`sketch.yaml`** **`default_fqbn: arduino:samd:adafruit_circuitplayground_m0`** **(A3)**.
3. Open generated **`.ino`** — confirm it matches **§6.3** (NeoPixel / rotating red LED example) **without manual edits** **(A6)**.
4. **Build** → record **A7** (PASS/FAIL, build log excerpt, flash/RAM if shown).
5. **Run** (upload) → record **A8** (PASS/FAIL, upload log, port e.g. **COM***, verify messages).
6. Observe the board → record **A9** (PASS/FAIL, moving red LED).
7. **View → Arduino Serial Monitor** at **9600** on the upload port → record **A9s** (PASS/FAIL, **`Hello World`** lines).
8. Change USB/COM if applicable → **Run** again → record **A10** (upload still **PASS** without hardcoded port).

Inspect **Build** custom command remains `arduino-cli compile --build-path build --libraries libraries` without `--fqbn` **(A6)**.

---

## 7. Windows hardware validation procedure **(P)**

| Prerequisite | Action |
|--------------|--------|
| Code::Blocks | Installed Windows build with Arduino plugin enabled |
| **arduino-cli** | On PATH or configured **Arduino CLI** compiler master |
| Cores | `arduino:samd` + `arduino:avr` as needed |
| Library **(M1 NeoPixel)** | **Adafruit Circuit Playground 1.12.0** installed for CLI sketch resolution |
| USB | CPX data port; note **COM** in Device Manager if discovery fails |
| Serial Monitor | **Required** for **A9s**: **9600** baud, expect **`Hello World`** **§6.3** (same as default template / **v4.10A** **(U)**) |

**Failure diagnosis order:** CLI outside CB → compiler profile → wizard FQBN → build log FQBN → upload port match → driver/COM.

---

## 8. AVR regression requirements **(R)**

| Case | FQBN | Must |
|------|------|------|
| Connected Uno/Mega | Detected `arduino:avr:*` | Core **`arduino:avr`**; **Build** OK; generated `.ino` still **`files-template`** (no Adafruit include) |
| Offline | **`arduino:avr:uno`** via labeled choice only | No silent substitution from CPX session |
| AVR Project wizard | `resources/avr/` | Unchanged smoke **(SKIP** if no hardware) |

---

## 9. Risks and limitations **(P)+(OQ)**

| ID | Topic | Notes |
|----|-------|-------|
| **R1** | **Tree already has v4.10A** | M1 may be **docs-only** + validation — confirm with CB build date / commit |
| **R2** | No Windows CLI installer in wizard | User must install CLI or rely on PATH **(U)** |
| **R3** | VS Code extension CLI on PATH | Works but **not** a product dependency **(U)** |
| **R4** | Upload without `--fqbn` | Worked on macOS **(U)**; if Windows CLI differs, **§5.2** |
| **R5** | COM port churn | Runner resolves at Run; user may need **re-Run** after replug **(I)** |
| **R6** | Multiple AVR+SAMD boards | User must pick explicitly **§4.0 B** |
| **R7** | `ArduinoAvrCore` page id | Confusing label only; rename optional, not required for CPX **(OQ)** |
| **R8** | NeoPixel library missing in CB build | Install **Adafruit Circuit Playground** via CLI before **A7**; failure is environment, not necessarily CB defect **(OQ)** |
| **R9** | CPX vs AVR sketch split | Wrong FQBN → wrong template if match logic too broad — use **exact** CPX FQBN **§5.5** |
| **R10** | macOS CPX projects | NeoPixel template applies on macOS too when CPX selected; document in **`README.macos.md`** at closure **(OQ)** |

---

## 10. Explicit exclusions

Same boundary as **v4.10A §5**: no CPX-only wizard; no UF2; no `arm-none-eabi-gcc` in CB; no AVR Project wizard edits; no board database; no unrelated plugin work. **Allowed:** **§5.5** NeoPixel **`.ino`** only when CPX FQBN is selected. **Excluded:** NeoPixel sketch for **AVR**/**offline Uno** projects; bundling Adafruit libraries inside Code::Blocks.

---

## 11. Release closure requirements **(P)**

When **M1** passes:

1. Set this plan **Status** to **COMPLETE (Windows)** with date and **(U)** evidence table.
2. Update [versioning_plan.md](versioning_plan.md) row — **do not** alter **v4.10A** COMPLETE status.
3. Optional: **`README.windows.md`** short **Arduino project** + CPX note (parallel **v4.10A** `README.macos.md`).
4. GitHub release note: **Windows CPX verified**; clarify **v4.10A** = macOS sign-off, **v4.10B** = Windows sign-off; shared **`wizard.script`**.
5. Tag policy: product owner decision (may bundle with adjacent release).

---

## 12. Appendix — source anchors **(S)**

| Area | Path |
|------|------|
| Wizard | `src/plugins/scriptedwizard/resources/arduino/wizard.script` |
| Templates | `arduino/files/files-template` (AVR/default), **`files-template-cpx-neopixel`** **§5.5** **(P)**, `sketch.yaml` (tree example only) |
| Registration | `src/plugins/scriptedwizard/resources/config.script` |
| Runner | `src/plugins/arduino/ArduinoRunner.cpp` |
| CLI profile | `src/plugins/compilergcc/resources/compilers/compiler_arduino-cli.xml` |
| macOS plan | [versioning_plan_v4_10A.md](versioning_plan_v4_10A.md) |

---

## 13. Planning updates

| Date | Change |
|------|--------|
| **2026-12-24** | Initial v4.10B plan (validation-first; v4.10A script in tree) |
| **2026-12-24** | **§6.3** — NeoPixel **M1** **A7–A10**; standalone metrics **(U)**; separate Build/upload/physical recording |
| **2026-12-24** | **§5.5** — when CPX FQBN selected, wizard generates **§6.3** NeoPixel **`.ino`**; **`files-template`** unchanged for AVR |
| **2026-12-24** | CPX template includes **9600** serial **`Hello World`** (~1 s) for Serial Monitor **(A9s)**; aligned with **`files-template`** / mac **v4.10A** |
| **2026-12-24** | **Fix:** `wizard.script` board list parser accepts **arduino-cli 0.31** top-level JSON array (not only `detected_ports`); **OnLeave** prefers fresh discovery over stale offline page |

## 14. Planning completion record **2026-12-24**

| Item | Finding |
|------|---------|
| v4.10A logic on Windows branch | **Already present** in shared `wizard.script` **(S)** |
| Genuinely required work | **§5.5** CPX template + **`GetGeneratedFile`** branch; **M1 Windows E2E** **§6.3**; conditional **§5.2** |
| Runner sufficiency | **Expected yes** **(S)+(U)** — verify **A8** on NeoPixel sketch |
| Unresolved **(OQ)** | Whether current Windows **binary** shipped to users includes v4.10A commit; upload cwd/FQBN edge on Windows CLI 0.31.0 |

| **§5.5 implementation** | **Done** — `files-template-cpx-neopixel`, `ArduinoCpxFqbn`, `GetGeneratedFile` branch, `Makefile.am` |

**M1 hardware on Windows:** still **(R)**.