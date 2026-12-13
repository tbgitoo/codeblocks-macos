# Code::Blocks v4.6 — wxWidgets project wizard modernization on Apple Silicon

**Status: COMPLETE (v4.6).** Milestones **M1–M8 DONE.** Apple Silicon macOS runtime acceptance on Homebrew wxWidgets **3.2.10**; **M8** Windows/Linux **source-level** regression review (**PASS WITH RESERVATIONS** — no Win/Linux runtime tests). See sections **10** (milestones), **11** (criteria), **14** (Definition of Done). Deferred: **v4.6.1** Windows wizard work; Linux wizard modernization; wxFormBuilder; Linux `wizTarget` default wx-config.

**Guiding question:** what is the smallest coherent change that makes the existing wxWidgets project wizard produce a project that builds, links, and runs on a modern Homebrew-based Apple Silicon Mac— including **wxSmith** projects—without manual repair, while leaving Windows and Linux wizard behaviour unchanged?

**Platform scope:** macOS (Apple Silicon) implementation only. **v4.6.1** — Windows wizard modernization. **Linux** — deferred.

**Principle:** *A wizard should actually work.*  
`New Project → Finish → Build → Run` must open a working native wxWidgets window. wxSmith visual editing must remain usable for projects that select wxSmith.

Upstream baseline remains Code::Blocks trunk **r14050** / IDE **25.03**, consistent with sibling version plans.

---

## 1. Approved architecture (unchanged)

- Homebrew supplies **external** wxWidgets; Code::Blocks does not bundle wx or Homebrew.
- Ordinary **C++ compiler profile**; no wx-specific compiler profile.
- **Scripted wizard** (`wxwidgets/wizard.script`); no new build system.
- Reuse existing **`Wizard.MacBrew*`** and `IO.ExecuteAndGetOutputAndError` infrastructure.
- Generated projects use **absolute `wx-config` path** in backtick compiler/linker options.
- **Remove** obsolete macOS **Rez** post-build commands from new projects.
- **Windows and Linux** wizard behaviour preserved (v4.6.1 / deferred for enhancements there).
- **No** SDK changes to `cbExpandBackticks` unless wizard-local repair is proved insufficient (not assumed).

---

## 2. Scope and exclusions

### In scope (v4.6)

- Scripted Wizard **wxWidgets project** and **wxWidgets target** entries (`config.script` registers `wxwidgets`; files under `src/plugins/scriptedwizard/resources/wxwidgets/`).
- macOS-only branches inside `wizard.script` (and wizard UI only if a macOS diagnostic or version display page is required), following FLTK/GTK **Homebrew flow** patterns where applicable—but **not** FLTK-style `include/...` tree checks for wx.
- Homebrew **wxWidgets** detection, optional explicit install via existing `Wizard.MacBrew*` APIs (`macbrew.h`, `wiz.cpp`).
- **`wx-config` as authoritative** for install validation and for generated **compiler/linker** backtick options.
- Removal of **obsolete macOS Rez** post-build commands from generated projects.
- **wxSmith:** preserve integration; **Build → Run** for wxSmith-generated projects (plugin already verified manually on test Mac).
- Acceptance on the tested Apple Silicon Mac (observed wx **3.2.10** via Homebrew; do not hardcode that version in code).

### Out of scope

- Windows wizard changes (**v4.6.1**).
- Linux wizard changes.
- wxSmith plugin port, packaging policy, or contrib build defaults (prerequisite only).
- **wxFormBuilder modernization** (see section 7 and deferred note below).
- New compiler profiles, bundled wxWidgets/Homebrew, CMake/Meson/Xcode generation.
- SDK changes to `cbExpandBackticks` unless implementation proves wizard-local repair is insufficient.
- Global PATH management subsystem.
- `src/templates/common/*` legacy wx templates.

### wxFormBuilder — deferred (not v4.6 work)

- **Preserve** the existing wizard option, templates (`wxfb/`), and `SubstituteMacros` / `GetFilesDir` behaviour.
- **Do not** install, bundle, launch, or associate `.fbp` with wxFormBuilder.
- **Do not** modify wxFormBuilder integration code for v4.6.
- If the **common** wx-config compiler/linker repair allows an existing wxFormBuilder-generated sample to build, that is a side effect only—not a milestone or acceptance requirement.

**Possible future enhancement (not approved; no version assigned):**  
*Investigate external wxFormBuilder integration, particularly whether `.fbp` files are automatically associated with wxFormBuilder on macOS and Windows. If not, consider a lightweight mechanism to open generated `.fbp` files in the external application.*

### Compatibility rule

**Preserve existing Windows and Linux behaviour.** macOS-specific logic must use `PLATFORM == PLATFORM_MAC` (or mac-only page registration in `BeginWizard`). Do not alter `PLATFORM == PLATFORM_MSW` branches or generic non-Mac Unix paths unless the change is provably neutral.

---

## 3. Confirmed investigation baseline

The following is **established evidence** (manual observation or repository inspection). It is not v4.6 implementation acceptance.

### wxWidgets on the tested Mac

| Item | Value |
|------|--------|
| `wx-config` | `/opt/homebrew/bin/wx-config` |
| Version (`wx-config --version`) | **3.2.10** (observed; do **not** assume 3.3 or encode 3.2 in generated flags) |
| Terminal | `wx-config --cxxflags` and `wx-config --libs` succeed |

**Homebrew layout (observed — not Windows-style tree):**  
`wx-config --cxxflags` returns include paths such as:

- `/opt/homebrew/include/wx-3.2`
- `/opt/homebrew/lib/wx/include/osx_cocoa-unicode-3.2`

Do **not** validate macOS installs by checking `<prefix>/include/wx/wx.h` only. **`wx-config` output is the contract.**

### wxSmith (prerequisite — not porting work)

- wxSmith contrib plugin builds and loads on Apple Silicon.
- wxSmith menu appears; wizard can generate wxSmith projects.
- Generated `.wxs` opens in the visual editor with expected controls.
- **Generated application compilation** was broken before v4.6 wizard fixes (wx compiler/linker configuration); **resolved** on test Mac after M2/M3/M4 and lifetime fix (section 10).

### Compilation failure (ordinary / wxSmith projects)

- `.cbp` contains `` `wx-config --cflags` `` and `` `wx-config --libs` `` (project-level default Unix path).
- Build log shows `clang++` with `-Weverything`, `-g`, `-arch arm64` only — **no** wx include/lib flags.
- Error: `fatal error: 'wx/app.h' file not found`.
- `-Weverything` comes from `WarningsOn` → `common_functions.script` for the `clang` compiler profile (~49–51).

### Backtick expansion (repository facts)

- Supported: `cbExpandBackticks()` in `src/sdk/globals.cpp` (~882–942).
- Invoked during command planning: `CompilerCommandGenerator::SetupCompilerOptions` / `SetupLinkerOptions` (`src/sdk/compilercommandgenerator.cpp` ~1021, ~1050).
- Non-Windows: runs `` `/bin/zsh -c '<command>'` `` (default `console_shell`, `globals.cpp` ~76, ~919–923).
- Empty stdout replaces the backtick span with nothing; result may be **cached** for the IDE session (~929); **no user-visible error** (~930–931).
- **Leading hypothesis (not proven):** Finder-launched Code::Blocks may not have `/opt/homebrew/bin` on `PATH`, so bare `wx-config` in backticks fails silently. **Do not state PATH as proven** in acceptance text; validate with debug log or wizard-time probe during M3/M5.

### Obsolete Rez commands

- **Historical:** `SetupTarget()` used to add per-target post-build **Rez** commands on macOS (`/Developer/Tools/Rez … Carbon.r`). **Removed in M4** (2025-12-12); new projects no longer emit them.
- `Carbon.r` is **not** installed under `wxwidgets/` templates (`Makefile.am` lists no such file). Modern Cocoa wx apps do not need this resource-fork hack for ordinary `Build → Run`.

### Existing macOS wizard pattern (reuse)

GTK and FLTK wizards use:

- `Wizard.MacBrewFormula(formula)` → parse `state`, `prefix`, `access`, `executable` fields.
- Absolute configuration-tool path inside backticks (`GtkMacPkgConfig`, `FLTKMacConfig`).
- `Wizard.MacBrewInstall` after explicit user consent; `Wizard.MacBrewChoice` / `Wizard.MacBrewTry` for brew discovery.

wxWidgets wizard **currently has no** `PLATFORM_MAC` Homebrew block (`grep` shows only Rez at ~977).

---

## 4. Existing wizard architecture

### Registration

```60:69:src/plugins/scriptedwizard/resources/config.script
    RegisterWizard(wizProject,     _T("wxwidgets"),    _("wxWidgets project"),     _("GUI"));
    RegisterWizard(wizTarget,      _T("wxwidgets"),    _("wxWidgets"),             _("GUI"));
```

Installed tree: `templates/wizard/wxwidgets/` (`Makefile.am`: `wizard.script`, `wizard.xrc`, templates under `common/`, `wxsmith/`, `wxfb/`, `pch/`, `rc/`).

### Page flow (`BeginWizard`, `wizard.script` ~55–122)

**Project wizard (`wizProject`):**

| Order | Page | Platforms |
|-------|------|-----------|
| Intro | `WxIntro` | all |
| Version | `wxVersionPage` — choices 3.0 / 3.1 / 3.2 / 3.3 (`WxVersion` 0–3) | **MSW + non-Mac Unix** (unchanged) |
| | *macOS v4.6:* version page **replaced or skipped** — see section 5 | **macOS only** |
| Path | Project path | all |
| Details | `WxProjDetails` | all |
| GUI | `WxGuiSelect` — None / wxSmith / wxFormBuilder; Dialog / Frame | all |
| wx path | `WxPath` — `$(#wx)`, validates `include/wx/wx.h` | **MSW only** (~78–79) |
| Compiler | Compiler page | all |
| Windows config | `WxConf`, `WxConfAdvOpt`, `WxAddLib`, `WxAddLibMono` | **MSW only** |
| Unix config | `WxConfUnix` — default vs advanced lib + PCH + empty | **non-MSW** (~86–87) |

**Target wizard (`wizTarget`):** same pattern without project path/details/GUI pages (~95–121); apply the same **macOS version policy** in the target-only flow.

**macOS today:** no wx install location page; no Homebrew diagnostic page; full **wxVersionPage** still registered for all platforms.

### GUI builder (`OnLeave_WxGuiSelect`, ~197–216)

| `GuiBuilder` | Meaning | Guard |
|--------------|---------|--------|
| 0 | None | — |
| 1 | wxSmith | Requires `WxsAddWxExtensions` in Squirrel root (~203–208) |
| 2 | wxFormBuilder | Unchanged; no v4.6 integration work |

wxSmith project files: `wxsmith/*.wxs` templates (`Makefile.am` ~41–46); `WxsAddWxExtensions` in `SetupProject` (~838–857).

### Version selection (Windows / Linux — unchanged)

`OnLeave_wxVersionPage` / `OnLeave_WxConfUnix` set `LibWxVer` to `3.0` … `3.3` (~515–522) for **advanced** Unix `wx-config --version=` arguments in `SetupTarget` (~961–974).

### Path validation

- **Windows:** `OnLeave_WxPath` checks `WxPath/include/wx/wx.h` (~229–232) — **unchanged in v4.6**.
- **macOS:** no `WxPath` page; validation via **`wx-config`** only (section 5).

### Compiler/linker generation

**`SetupProject(project)`** runs target setup, warnings, wxSmith hooks, and more after the non-MSW wx-config block (~617–860). **v4.6 must not exit `SetupProject` early** — only patch the wxWidgets option-insertion sites (section 6).

**Non-MSW today (~617–637):**

| `ChoiceWxUnixLib` | Behaviour |
|-------------------|-----------|
| 0 (default) | Project-level `` `wx-config --cflags` `` + `` `wx-config --libs` `` (~626–627) |
| 1 (advanced) | Skips project-level wx-config; per-target options added in `SetupTarget` (~958–974) |

**Windows:** manual include/lib dirs and MSVC/MinGW flags from `WxPath` (~656+) — **unchanged**.

**`SetupTarget(target, is_debug)` (~898+):**

- Target type, debug/release, optimisations — **unchanged flow**.
- **Non-MSW advanced (Linux):** per-target backtick `wx-config` with `--version=LibWxVer`, static/unicode/debug (~958–974) — **unchanged on Linux**.
- **macOS v4.6:** absolute `WxMacConfig`; **no `--version=`**; optional advanced `--static` / `--unicode` / `--debug` only.
- **`PLATFORM == PLATFORM_MAC`:** remove Rez post-build (~977–985).

**`SubstituteMacros` (~1393+):** template directives `NONE` / `WXFB` / wxSmith file sets — **no v4.6 code changes** for wxFormBuilder.

### Shared code paths at risk (compatibility checklist)

| Function / region | MSW | Non-Mac Unix | macOS v4.6 plan |
|-------------------|-----|--------------|-----------------|
| `BeginWizard` | Unchanged pages | Unchanged pages | macOS: diag + **deterministic version UI**; skip/replace `wxVersionPage` only on Mac |
| `OnLeave_WxPath` | Unchanged (`include/wx/wx.h`) | N/A | N/A |
| `SetupProject` | Unchanged MSW branch | Unchanged Linux wx-config branch | **Inline macOS branch** only where options are added; **continue** through targets, templates, wxSmith, PCH, warnings |
| `SetupTarget` Rez block | — | — | **Remove** for `PLATFORM_MAC` only |
| `SetupTarget` advanced wx-config | — | Linux unchanged | macOS: absolute binary; **no** `--version=` |

---

## 5. macOS dependency detection, version policy, and installation

### wx-config–centric discovery and validation (revised M2 policy)

**Observed failure (test Mac):** `wxwidgets` **3.3.2** is installed but **not** linked; its `wx-config` reports `-I` paths under `/opt/homebrew/include/wx-3.3` that **do not exist** (headers live in Cellar only). **`wxwidgets@3.2`** is linked; `/opt/homebrew/bin/wx-config` → **3.2.10** and is usable. Formula-first selection of unlinked `wxwidgets` passed stdout checks but broke builds.

**Discovery order** (each candidate is one absolute `wx-config`; dedupe by executable path; **failed candidate does not stop** the search):

1. **Linked** Homebrew `wx-config`: `/opt/homebrew/bin/wx-config`, then `/usr/local/bin/wx-config` if the file exists.
2. Installed **`wxwidgets`** formula → `{prefix}/bin/wx-config`.
3. Installed **`wxwidgets@3.2`** formula → `{prefix}/bin/wx-config`.
4. Other installed versioned formulae via existing `MacBrewFormula` only: `wxwidgets@3.3`, `wxwidgets@3.1`, `wxwidgets@3.0` (no filesystem crawl).

**Per-candidate validation** (same executable for all probes; `IO.ExecuteAndGetOutputAndError`):

- `--version`, `--cxxflags`, `--libs`
- Recognizable wx **3.x** version string; nonempty flags; plausible linkage (`-lwx` / `-framework`).
- **Every `-I` / `-isystem` directory in `--cxxflags` must exist** (`IO.DirectoryExists`); checking only for the substring `-I` is insufficient.
- Record a concise rejection reason per failed candidate (diagnostics).

**Selection UX** (after discovery):

| Usable count | Behavior |
|--------------|----------|
| **0** | `WxMacDiag`: no usable install; show rejections; offer existing **user-consent** `MacBrewInstall` when appropriate; **no** `brew link`, **no** auto-reinstall of an installed-but-unusable formula |
| **1** | Auto-select; **info page** with detected version (no dropdown) |
| **2+** | **Dropdown** of usable candidates only; default = first in discovery order; no extra confirm for default |

**Selected installation:** `WxMacConfig`, `WxMacVersionString`, and later M3 flags all use **one** executable; no mixing installations.

**Windows / Linux:** unchanged `wxVersionPage` and wx-config behaviour.

### Homebrew install flow (unchanged mechanism)

1. **Do not install Homebrew** or run `brew link --overwrite`.
2. **`WxMacDiag`** + `OnLeave_WxMacDiag` (FLTK pattern): missing brew → `MacBrewChoice` / `MacBrewTry`; zero **usable** candidates → consent install when a formula is actually missing (prefer **`wxwidgets@3.2`** when that is the standard linked stack on the test Mac); rescan after success.
3. Block forward while no valid selection (`WxMacConfig` empty).

### Installation policy

- Same as FLTK: **nothing installs without** explicit **Install … using Homebrew** on `MacBrewInstall`.
- Cancel / password / failure → no project.

---

## 6. Generated project compiler/linker configuration (`SetupProject` control flow)

### Control flow (required)

`SetupProject(project)` must retain the **existing sequence**:

- `SetupAddlLibs`, non-MSW / MSW platform branches (wx options only patched inside these),
- PCH handling,
- `WarningsOn`,
- **`SetupTarget` for Debug and Release**,
- **`WxsAddWxExtensions`** when wxSmith,
- all other current tail logic.

**Forbidden:** an early `return` (or macOS-only function call that skips the rest of `SetupProject`) after setting compiler options.

### macOS patch points

Inside `if (PLATFORM != PLATFORM_MSW)` (or tighter `PLATFORM == PLATFORM_MAC` nested first):

**Default (`ChoiceWxUnixLib == 0`):** on macOS only, instead of adding bare `` `wx-config --cflags` `` / `` `wx-config --libs` ``, add:

- `` `<WxMacConfig> --cxxflags` ``
- `` `<WxMacConfig> --libs` ``

**Advanced (`ChoiceWxUnixLib == 1`):** on macOS, in `SetupTarget`, use absolute `WxMacConfig` with `--static`, `--unicode`, `--debug`, `--cxxflags` / `--libs` as today—but **omit `--version=LibWxVer`**.

**Linux:** leave existing `` `wx-config --cflags` `` and `--version=` advanced strings unchanged.

**Windows:** entire `PLATFORM == PLATFORM_MSW` branch unchanged.

### Debug / Release

- Preserve `SetupTarget(..., true/false)`, `ChkWxDebug`, `IsPartialDebug` (~947–974).
- Acceptance: **both** targets build with appropriate wx debug flags from wx-config.

---

## 7. GUI builder compatibility

### None (`GuiBuilder == 0`)

- Templates via `SubstituteMacros` `NONE` directive (~1396–1408).
- **Primary M5 acceptance:** Build → Run, native window (Debug and Release).

### wxSmith (`GuiBuilder == 1`) — in scope

- Unchanged Squirrel guard and `WxsAddWxExtensions` (~203–208, ~838–857).
- No wxSmith plugin or template changes in v4.6.
- **M6 acceptance:** visual editor (regression vs manual baseline) + **Build → Run** after wx-config fix.

### wxFormBuilder (`GuiBuilder == 2`) — preserved, not modernized

- **No code or template changes** for v4.6.
- Wizard continues to offer the option and copy `wxfb/` templates (`GetFilesDir` ~605–610; `WXFB` in `SubstituteMacros` ~1424–1437).
- **Not** in milestone gates or Definition of Done.
- Incidental benefit if shared compiler/linker repair fixes an FBP-generated sample is acceptable but **not required**.

### wxSmith prerequisite (documentation)

- Contrib plugin build/load remains a project policy prerequisite; not re-litigated beyond M6.

---

## 8. Obsolete macOS Rez handling

- Rez post-build is **legacy**; not required for Homebrew wx 3.2 Cocoa samples in v4.6 acceptance.
- **Done (M4):** Removed the `if (PLATFORM == PLATFORM_MAC)` `AddCommandsAfterBuild` Rez block from `SetupTarget` in `wizard.script`.
- **Do not** change `configure.ac` (~351) or Windows `rc/resource.rc` generation.

---

## 9. Anticipated files to change

| File | Change |
|------|--------|
| `src/plugins/scriptedwizard/resources/wxwidgets/wizard.script` | macOS globals; `WxMac*` + wx-config validation; `BeginWizard` macOS pages (diag, version display); brew `OnLeave_*`; **surgical** macOS branches in `SetupProject` / `SetupTarget`; **Rez block removed (M4)**; `WxMacApplyCandidateIndex` owned `wxString` copy. |
| `src/plugins/scriptedwizard/resources/wxwidgets/wxsmith/main.cpp` | **About / status `wxbuildinfo`:** `__WXMAC__` → `-Mac` before `__UNIX__` (matches `common/main.cpp`). |
| `src/plugins/scriptedwizard/resources/wxwidgets/wizard.xrc` | Only if new panel IDs are needed; prefer `AddInfoPage` text where possible. |

**Not changed:** SDK, wxSmith contrib, wxFormBuilder templates, `config.script`, compiler profiles, overview roadmap.

---

## 10. Milestone matrix

| Milestone | Objective | Evidence / gate | Status |
|-----------|-----------|-----------------|--------|
| **M1** | Branches, helpers, formula, wx-config layout | Document `PLATFORM_*`; `MacBrew*` / `IO.ExecuteAndGetOutputAndError`; confirm `wxwidgets` formula; record observed `wx-config` path and `--cxxflags` sample on test Mac | **DONE** |
| **M2** | macOS detection + install + version | Ordered discovery; **`-I` dir exists** validation; 0/1/N usable UX; `WxMacDiag` + optional `WxMacChoicePage`; consent install; **no** 3.0–3.3 picker on Mac | **DONE** (corrected; runtime **2025-12-12**) |
| **M3** | Generated `.cbp` + build expansion | Absolute **`WxMacConfig`** from M2 in backticks; `--cxxflags`/`--libs`; **no** `--version=` on Mac; default + advanced paths | **DONE** (runtime **2025-12-12**; required `WxMacConfig` **lifetime fix** — dangling `wxArrayString.Item()` refs had produced `` `Debug --cxxflags` `` in `.cbp`) |
| **M4** | Remove Rez post-build | New macOS projects: zero `Rez`/`Carbon.r` commands | **DONE** (runtime **2025-12-12**; build no longer invokes `/Developer/Tools/Rez`) |
| **M5** | Ordinary wx app | None; Frame and/or Dialog; Debug **and** Release **Build → Run**; no manual `.cbp` repair | **DONE** (2025-12-12): **None** GUI; **Frame and Dialog**; **Debug + Release** |
| **M6** | wxSmith end-to-end | Editor opens; **Build → Run** succeeds | **DONE** (2025-12-12): end-to-end sign-off; **Debug + Release**; About shows **Mac** (`wxsmith/main.cpp`) |
| **M7** | Other macOS wizard options (not wxFormBuilder) | Empty project / PCH if still offered; Frame vs Dialog; advanced vs default Unix lib on Mac; `wizTarget` parity | **DONE** — runtime on test Mac (section 10, **M7 runtime acceptance**); `wizTarget` default fix in `wizard.script` |
| **M8** | Regression protection | macOS logic gated; MSW `WxPath` + version list + `SetupProject` MSW branch unchanged; Linux bare `wx-config` + `--version=` unchanged | **DONE** — **PASS WITH RESERVATIONS** (source review only; section 10, **M8 source-level regression review**) |

**Historical investigation (pre-v4.6):** wxSmith loads and edits; wx 3.2.10 via `wx-config`; compile failures from bare `wx-config` backticks and missing Rez-era assumptions — **resolved** by M1–M7 on the test Mac (section 3 baseline retained as history).

### M1 implementation baseline (DONE)

Repository and machine evidence for M2/M3. No production code changed in M1.

#### A. Wizard structure (`wizard.script` / `wizard.xrc`)

| Item | Lines | Shared? | macOS branch today? | M2/M3 insertion |
|------|-------|---------|---------------------|-----------------|
| `BeginWizard` | 55–123 | yes | only `WxPath`/MSW pages (78–79, 84–92); **no** `PLATFORM_MAC` | M2: after `WxIntro`, register `WxMacDiag` (FLTK pattern `fltk/wizard.script` 46–50); **skip** `wxVersionPage` on Mac (71–74 / 102–105); optional info page with detected version |
| `OnEnter_wxVersionPage` / `OnLeave_wxVersionPage` | 129–145 | yes | none | Unchanged on MSW/Linux; unused on Mac if page not registered |
| `OnLeave_WxPath` | 223–237 | MSW only (page absent elsewhere) | N/A | **Do not touch** |
| `OnLeave_WxGuiSelect` | 197–216 | yes | none | wxSmith guard unchanged |
| `OnEnter_WxConfUnix` / `OnLeave_WxConfUnix` | 478–541 | non-MSW | none | M2: optional gate if `WxMacConfig` empty; M3: `LibWxVer` / `--version=` **not** used on Mac |
| `SetupProject` | 617–860+ | yes | `PLATFORM != PLATFORM_MSW` block 622–655; MSW `else` 656–792 | M3: **inside** 622–628 (default) and 629–637 (advanced early `SetupTarget`) add `PLATFORM_MAC` sub-branches; **no** `return`/`return false` (contrast GTK `gtk/wizard.script` 351–355 early return — **not** for wx) |
| `SetupTarget` | 898–~1148 | yes | Rez only 977–985 | M4: remove 977–985; M3: macOS sub-branch in 956–975 (`--version=` drop; absolute `WxMacConfig`; use `--cxxflags` not `--cflags` on Mac) |
| Default Unix wx-config | 624–627 | `PLATFORM != PLATFORM_MSW` | same as Linux | M3: macOS-only replacement strings |
| Advanced Unix wx-config | 958–974 in `SetupTarget` | `PLATFORM != PLATFORM_MSW` | same as Linux | M3: macOS-only; **note:** advanced mode also calls `SetupTarget` from `SetupProject` 631–636 before PCH/target pass |
| wxSmith `WxsAddWxExtensions` | 838–857 | yes | none | Unchanged |
| Rez post-build | ~~977–985~~ | macOS only | **removed (M4)** | — |

`wizard.xrc`: `WxConfUnix` panel ~91–112 (`m_radioBoxWxChoice` default vs advanced); MSW panels `WxConf` etc. — **no xrc change required** for diag page if using `AddInfoPage` only (FLTK `FLTKMacDiag`).

#### B. Homebrew helper contracts (reuse unchanged)

Bindings (`wiz.cpp` 1973–2020, `macbrew.h`, `macbrew.cpp`):

| Squirrel API | Arguments | Return |
|--------------|-----------|--------|
| `Wizard.MacBrewFormula(formula)` | one formula token string | newline `key=value` report (`FormatMacBrewFormula`, `macbrew.cpp` 292–316): `access` (`works` / `present_unusable` / `not_present` / `not_checked`), `state` (`installed` / `missing` / `brew_unavailable` / `failed` / `rejected`), `prefix`, `executable`, `formula`, `query_exit`, `error` |
| `Wizard.MacBrewInstall(formula, explanation, confirmLabel)` | three strings | `launched`, `cancelled`, `password`, `exit`, `success` (1 only if exit 0), `output` (`macbrew.cpp` 609–618) |
| `Wizard.MacBrewChoice(message, first, second)` | three strings | integer `1` / `2` / `0` (Cancel) |
| `Wizard.MacBrewTry(path, wantPrefix)` | path, bool | same shape as `MacBrewProbe` report (`access`, `executable`, `version`, `prefix`, …) |
| `Wizard.MacBrewProbe(wantPrefix)` | bool | probe report (optional; FLTK/GTK primarily use `MacBrewFormula`) |

**FLTK diagnostic pattern** (`fltk/wizard.script`): `FLTKMacBlockReason()` → `Wizard.MacBrewFormula("fltk")` → prefix decision validates **tool + headers**; `OnLeave_FLTKMacDiag` 263–294 handles `MacBrewChoice` / `MacBrewInstall` / `FLTKMacConsiderBrew` (`MacBrewTry` + save `/macos/homebrew/executable`). **wx M2** copies flow, but **prefix decision must validate `wx-config` execution only** (section 5), not `include/wx/wx.h`.

#### C. Installed wxWidgets on test Mac (M1 probes, read-only)

| Probe | Result |
|-------|--------|
| `brew --prefix --installed wxwidgets` | `/opt/homebrew/opt/wxwidgets` (formula **installed**) |
| `brew --prefix --installed wxwidgets@3.2` | `/opt/homebrew/opt/wxwidgets@3.2` (**also** installed) |
| `brew --prefix wxwidgets` (no lock) | `/opt/homebrew/opt/wxwidgets` |
| Default `wx-config` on PATH | `/opt/homebrew/bin/wx-config` → symlink → `/opt/homebrew/opt/wxwidgets@3.2/bin/wx-config-3.2` → Cellar `wxwidgets@3.2/3.2.10/bin/wx-config-3.2` |
| `/opt/homebrew/opt/wxwidgets/bin/wx-config --version` | **3.3.2** (separate formula tree) |

**Authoritative probe for IDE parity with prior testing:** `/opt/homebrew/bin/wx-config`:

- `--version` → `3.2.10`
- `--cxxflags` → includes `-I/opt/homebrew/include/wx-3.2`, `-I/opt/homebrew/lib/wx/include/osx_cocoa-unicode-3.2`, `-D__WXMAC__`, `-D__WXOSX_COCOA__`, …
- `--libs` → `-L/opt/homebrew/lib`, `-framework Cocoa`, …, `-lwx_osx_cocoau_core-3.2`, …

Suitable for ordinary **Apple Clang** C++ (`-D__WXMAC__`, `-DWXUSINGDLL`, etc. present).

**Plan note (M2 policy, not architecture change):** When both `wxwidgets` and `wxwidgets@3.2` are installed, `MacBrewFormula("wxwidgets")` prefix may not name the same `wx-config` as `/opt/homebrew/bin/wx-config`. M2 must **resolve a concrete executable** and treat **`wx-config --version` as authoritative**—do not assume `prefix/bin/wx-config` matches PATH without probing.

#### D. `IO.ExecuteAndGetOutputAndError` (`sc_io.cpp` 357–381)

- Signature: `IO.ExecuteAndGetOutputAndError(command, prependError)` → **single string** (stdout + optional stderr); **no exit code** exposed to Squirrel.
- Runs `wxExecute(command, output, error, wxEXEC_NODISABLE)` subject to `SecurityAllows`.
- **Quoting for wizard-time probe:** Arduino pattern `"\"" + executable + "\" ..."` (`arduino/wizard.script` ~639). Use absolute path with embedded quotes when calling IO.
- **Generated `.cbp` backtick option:** GTK/FLTK pattern `` `_T("`") + AbsoluteTool + _T(" --cxxflags`") `` — tool path **without** extra quotes inside backticks; `cbExpandBackticks` wraps the whole command in `console_shell` single quotes (`globals.cpp` 919–923). Avoid spaces in path; Homebrew paths here have none.

#### E. Compatibility boundaries

| Area | Windows | Linux | macOS change |
|------|---------|-------|----------------|
| `BeginWizard` pages | 78–92, 84–92 | version + `WxConfUnix` | add Mac-only pages; skip version list on Mac |
| `SetupProject` 656–792 | entire MSW branch | — | **unchanged** |
| `SetupProject` 622–655 | — | bare `` `wx-config` `` | Linux **unchanged**; Mac sub-branch only |
| `SetupTarget` 988+ | MSW lib setup | — | **unchanged** |
| `SetupTarget` 958–974 | — | `--version=LibWxVer` | Linux **unchanged** |
| `OnLeave_WxPath` | `include/wx/wx.h` | N/A | **unchanged** |

**Risk:** editing `if (PLATFORM != PLATFORM_MSW)` without nesting `PLATFORM == PLATFORM_MAC` first would break Linux — M3 must use inner Mac branch or `if (PLATFORM == PLATFORM_MAC) … else if (PLATFORM != PLATFORM_MSW)` preserving Linux body.

**`SetupProject` after line 655:** PCH (639–654 and 795–823), `WarningsOn` (826), `SetupTarget` Debug/Release (828–836), wxSmith (838–857) — **must run unchanged** after wx-option patch.

#### F. M1 remaining uncertainties (for M2)

- Which formula token to pass to `MacBrewInstall` when multiple wx formulae exist (`wxwidgets` vs `wxwidgets@3.2`) — confirm with `brew` docs / user intent; always validate chosen **`wx-config` binary** with `--version`.
- Whether advanced Unix mode needs extra UI disable on Mac beyond dropping `--version=` (M7).
- `IO.ExecuteAndGetOutputAndError` does not report exit code; validation is by **non-empty output content** only unless M2 adds a C++ helper (out of scope unless deemed necessary).

### M2 implementation baseline (corrected)

**Files:** `wizard.script` only (`wizard.xrc` unchanged).

#### Discovery (`WxMacDiscoverCandidates`)

1. `/opt/homebrew/bin/wx-config`, `/usr/local/bin/wx-config` if present (**linked**).
2. Installed **`wxwidgets`**, **`wxwidgets@3.2`**, then **`wxwidgets@3.3`**, **`@3.1`**, **`@3.0`** via `MacBrewFormula` only.
3. Deduplicate by absolute `wx-config` path; failures recorded in `WxMacLastRejections` without stopping.

#### Validation (`WxMacValidateConfigAt`)

- Per candidate: `--version`, `--cxxflags`, `--libs` via `WxMacRunConfigExe`.
- Version: `WxMacVersionIsRecognized()` (not `wxString::Matches()` regex).
- **Every `-I` / `-isystem` directory in `--cxxflags` must exist** (`IO.DirectoryExists`).
- Plausible `--libs` (`-lwx` / `-framework`).

#### Selection UX

- **0 usable:** `WxMacDiag` + rejection log; install offered only when **`wxwidgets@3.2`** or **`wxwidgets`** is **missing** (not when installed but unusable).
- **1 usable:** auto-select → `WxMacVersion` info page.
- **2+ usable:** `WxMacChoicePage` (`AddGenericSingleChoiceListPage`); default first in discovery order.
- **`WxMacConfig` / `WxMacVersionString`** always refer to one chosen executable.

#### Wizard integration

- `wizProject` / `wizTarget`: `WxMacRegisterIntroPages()` after `WxIntro`; **`wxVersionPage` omitted on macOS**.
- `OnLeave_WxMacDiag`: unchanged FLTK brew-choice pattern + consent `MacBrewInstall` for missing formula.
- Forward guards: `WxMacAllowForward()` (unchanged).

### M3 implementation baseline (DONE — source + runtime)

**File:** `wizard.script` only. **M3 code was already complete** before the M2 discovery fix; no further M3 logic was required for corrected M2.

#### Dependency on M2 (contract)

- M3 **does not** discover or validate wx-config. It only copies **`WxMacConfig`** (absolute path chosen in M2) into generated `.cbp` backtick options.
- **Impact of corrected M2:** earlier M2 picked an **unusable** formula `wx-config` (3.3.2, missing linked includes); M3 faithfully wrote that path and builds failed. Corrected M2 selects a **usable** binary (on the dual-install test Mac, typically **`/opt/homebrew/bin/wx-config`** → 3.2.10). M3 emits that same path with **no script changes**.
- Forward guards (`WxMacAllowForward`) must pass before Finish so `WxMacConfig` is never empty when `SetupProject` runs.

#### `SetupProject` (default Unix wx linkage, `ChoiceWxUnixLib == 0`)

- **`PLATFORM_MAC`:** `` `WxMacConfig --cxxflags` `` / `` `WxMacConfig --libs` `` (FLTK-style backticks, no embedded quotes).
- **Linux/other Unix:** unchanged `` `wx-config --cflags` `` / `` `wx-config --libs` ``.
- No early `return`; PCH, `WarningsOn`, `SetupTarget`, wxSmith tail unchanged.

#### `SetupTarget` (advanced Unix, `ChoiceWxUnixLib == 1`)

- **`PLATFORM_MAC`:** backtick prefix `` `WxMacConfig `` + `--static` / `--unicode` / `--debug` + **`--cxxflags`** / `--libs`; **no** `--version=LibWxVer`.
- **Linux:** prior `` `wx-config --version=… --cflags` `` strings unchanged.

#### Remaining manual acceptance

1. New wx project `.cbp` shows the **M2-selected** absolute `wx-config` (on the dual-install test Mac expect **`/opt/homebrew/bin/wx-config`**, not bare `wx-config` and not the rejected unlinked `…/opt/wxwidgets/…` path unless the user chose it on `WxMacChoicePage`).
2. Build log after expansion includes wx `-I` paths that **exist on disk** (from `--cxxflags`).
3. Advanced Unix mode on Mac: per-target options use the **same** `WxMacConfig` without `--version=`.

#### Source verification performed

- Diff review: new logic under `PLATFORM == PLATFORM_MAC` or mac-only page registration; MSW/Linux `BeginWizard` branches preserved.
- Both **New Project** and **New Target** flows call `WxMacRegisterIntroPages()`.
- No other repository files modified for M2.

#### Runtime acceptance (test Mac)

- **Prior pass (2025-12-11):** formula-first M2 accepted **3.3.2** from unlinked `wxwidgets`; builds failed (missing `/opt/homebrew/include/wx-3.3`).
- **After M2 correction (2025-12-12):** linked **3.2.10** via `/opt/homebrew/bin/wx-config`; `.cbp` shows absolute wx-config backticks; compile/link succeed.
- **Lifetime defect (2025-12-12):** `WxMacConfig = configs.Item(index)` stored non-owned `wxString*`; globals read as **`Debug`** (target name). **Fix:** `WxMacConfig = configs.Item(index) + _T("");` (same for `WxMacVersionString`).

### M4 implementation baseline (DONE)

**File:** `wizard.script` — deleted macOS `SetupTarget` `AddCommandsAfterBuild` Rez stanza. No replacement.

**Runtime (2025-12-12):** New wxSmith project builds through link/run without `zsh: … /Developer/Tools/Rez`.

### M5 / M6 runtime notes (test Mac)

- **M6:** wxSmith project — visual editor, **Build → Run**, **Debug and Release**; About platform label correct after `wxsmith/main.cpp` fix.
- **M5:** **None** GUI builder (no wxSmith/wxFB) — **Frame and Dialog**, **Build → Run**, **Debug and Release**; default Unix wx-config / absolute backtick path as M3.

### M7 runtime acceptance (test Mac)

**Test platform:** Apple Silicon macOS; Homebrew wxWidgets **3.2.10** (via M2-selected `wx-config`, typically `/opt/homebrew/bin/wx-config`).

**Advanced Unix configuration (dynamic wxWidgets libraries):**

- **Debug:** Build → Run **PASS**; absolute `wx-config` backtick flags verified in generated configuration.
- **Release:** Build → Run **PASS**; absolute `wx-config` backtick flags verified.

**Advanced Unix configuration (static linking):**

- Homebrew wxWidgets on the tested installation does **not** support the requested static variant.
- Recorded as **NOT APPLICABLE** — static linking was **not** successfully tested and is **not** claimed.

**Precompiled headers (PCH):**

- **Debug:** Build → Run **PASS**.
- **Release:** Build → Run **PASS**.
- No claim of compilation-speed improvement.
- PCH artifact reuse was **not** explicitly verified.

**Empty project:**

- Project generation **PASS** (no source files, as expected).
- Build → Run acceptance **not required** for empty projects.
- Compiler/linker configuration for the empty project was **not** separately verified beyond successful generation.

**wxWidgets build target wizard (`wizTarget`):**

- **Initial test:** new target lacked default-mode `` `wx-config --cxxflags` `` / `` `--libs` `` (project and target levels).
- **Root cause:** `RunTargetWizard()` invokes `SetupTarget()` only, not `SetupProject()`, where default macOS options were added.
- **Fix:** `wizard.script` — default backticks on the new target when `PLATFORM_MAC && wizTarget && ChoiceWxUnixLib == 0`.
- **After fix:** target compiled, linked, and ran; build log showed Homebrew wx include paths, libraries, frameworks, and **arm64** compilation.
- **Runtime note:** test reused existing **console Hello World** sources in the host project — **not** a wizard-generated wx GUI application. Target-specific **wx GUI** Build → Run is **not** claimed.

**M7 matrix (also covered under M5/M6):** Frame vs Dialog under **None** GUI — Build → Run **Debug + Release** (recorded under M5).

### M8 source-level regression review (DONE)

**Result:** **PASS WITH RESERVATIONS.**

Read-only review of v4.6 wx wizard changes in `wizard.script`, `wizard.xrc`, `wxsmith/main.cpp`, and related `wizTarget` / `SetupProject` / `SetupTarget` infrastructure (`wiz.cpp` Ogre binding fix noted as ancillary). Compared against the **pre-v4.6 Git baseline** in this repository; **not** an independently verified SVN **r14050** file-by-file checkout.

**No introduced Windows or Linux wxWidgets wizard regressions identified (source inspection):**

- Windows `wxVersionPage` and **WxPath** / `include/wx/wx.h` validation unchanged.
- Windows MSVC / MinGW `SetupProject` / `SetupTarget` branches unchanged.
- Linux default `` `wx-config --cflags` `` / `` `--libs` `` and advanced `` --version=LibWxVer `` paths preserved in explicit non-Mac `else` branches.
- macOS Homebrew discovery, validation, and `WxMacConfig` backticks isolated under `PLATFORM_MAC` (and mac-only wizard pages).
- M7 `wizTarget` default-mode correction is **macOS-only** (`wizTarget` + `ChoiceWxUnixLib == 0`).
- wxSmith and wxFormBuilder wizard integration paths unchanged in scope.
- No wx-specific SDK or `cbExpandBackticks` changes for v4.6.

**M8 limitations (not runtime proof):**

- Windows wizard **runtime** testing **not** performed.
- Linux wizard **runtime** testing **not** performed.
- No cross-compilation or platform simulation.
- **Pre-existing** Linux `wizTarget` + default wx-config omission **unchanged** and **outside v4.6** scope.
- Ancillary Ogre-related `wiz.cpp` changes were **not** Windows runtime-tested as part of this wxWidgets review.

Source-level compatibility **does not** constitute runtime verification on Windows or Linux.

---

## 11. Acceptance criteria

On the **tested Apple Silicon Mac** (Finder-launched Code::Blocks unless noted):

1. **New Project → wxWidgets project** completes without manual `.cbp` repair.
2. Wizard **detects** Homebrew wxWidgets via **`wx-config`** (or blocks with clear diagnostic).
3. **Missing** install: explicit **Homebrew install** workflow with user consent.
4. macOS shows **detected wx version**; user cannot select an incompatible 3.0–3.3 list entry.
5. **None** GUI builder: **Build → Run**; native window (Debug and Release).
6. **wxSmith** project: visual editor opens; **Build → Run** works.
7. `.cbp` uses **absolute** `wx-config` in backticks; build log shows **expanded** wx flags (e.g. `-I` paths like observed Homebrew layout).
8. **No** `Rez` / `Carbon.r` post-build commands in new projects.
9. **No** new PATH subsystem; **no** wx-specific compiler profile.
10. **Windows and Linux** wizard behaviour unchanged (**M8** — **source-level** review **PASS WITH RESERVATIONS**; Win/Linux **runtime** not tested).

**Runtime required** for macOS acceptance criteria **1–9**. Criterion **10** satisfied by **M8 source review** only (see section 10).

**Not required for v4.6 acceptance:** wxFormBuilder install, launch, association, or dedicated Build → Run sign-off for wxFormBuilder projects.

### Separate macOS checks (M7)

| Option | Acceptance | Status (test Mac) |
|--------|------------|-------------------|
| Default vs advanced Unix lib | Both work on Mac with absolute wx-config; advanced **without** `--version=` | **DONE** — default (M3/M5/M6); advanced **dynamic** Debug + Release; static variant **N/A** on tested Homebrew install |
| Empty project + PCH | Build if still advertised | **DONE** — empty generation; PCH projects Debug + Release Build → Run (no PCH speed/reuse claim) |
| Frame vs Dialog (None GUI) | Build → Run | **DONE** — Debug + Release |
| Target-only wizard (`wizTarget`) | Same wx-config policy; default mode emits flags on new target | **DONE** after macOS default-mode fix; console-source runtime only (not wx GUI target) |

---

## 12. Explicitly rejected approaches

- Bundling wxWidgets or Homebrew.
- wxWidgets-specific compiler profile.
- CMake / Meson / Xcode output from this wizard.
- Global `cbExpandBackticks` / PATH changes (unless wizard repair proved insufficient — not assumed).
- Static `-I/opt/homebrew/...` only (bypassing wx-config).
- macOS validation via `<prefix>/include/wx/wx.h` (Windows path check stays).
- macOS `wx-config --version=` conflicting with installed wx.
- Early `return` from `SetupProject` after wx options.
- wxFormBuilder integration work in v4.6.
- Removing Windows version/path pages or Linux version/advanced behaviour.
- wxSmith port as central v4.6 task.
- Keeping Rez on new macOS projects.

---

## 13. Remaining uncertainties

| Topic | Resolution owner |
|-------|------------------|
| `MacBrewInstall` formula when multiple wx formulae exist | **M2 corrected:** install missing **`wxwidgets@3.2`** first, else **`wxwidgets`**; no relink |
| wx-config path selection on dual-install Mac | **M2 corrected:** discovery order (linked → formulae); usability validation with **existing `-I` dirs** |
| Whether advanced Unix options need UI constraints on Mac beyond dropping `--version=` | **M7 closed:** dynamic advanced path accepted; static **N/A** on test install |
| PATH hypothesis for bare `wx-config` | Mitigated on Mac by absolute `WxMacConfig` (M3); not proven as root cause in prose |
| Mapping detected `wx-config --version` to internal template/`WxVersion` branches on Mac | **M2 resolved:** `WxMacSyncVersionState()` from detected string |
| Empty project / PCH on macOS clang | **M7 closed** (see **M7 runtime acceptance**) |
| `wizTarget` macOS page parity | **M7 closed:** intro/discovery parity (M2); default wx-config on new target (macOS fix) |
| Linux `wizTarget` + default wx-config | **Deferred** (pre-existing; unchanged by v4.6) |
| Squirrel IO probe without exit-code field | **M2 resolved:** content-only validation documented in `WxMacValidateConfig` |

**Resolved by policy (no longer open):** user-selectable 3.0–3.3 vs installed wx on Mac; wxFormBuilder v4.6 acceptance.

**M1 confirmed:** `wxwidgets` formula is **installed** (`brew --prefix --installed`); validation must use **wx-config output**, not `include/wx/wx.h`.

---

## 14. Definition of Done

**v4.6 implementation and acceptance: COMPLETE.**

Milestones **M1–M8** are **DONE** with evidence in section **10**. Production changes stay scoped to `wxwidgets/` wizard resources (`wizard.script`, minimal `wizard.xrc`, template fix `wxsmith/main.cpp`), plus documented ancillary fixes outside that folder where noted (e.g. `wiz.cpp` build guard).

**Closure statement:**

Code::Blocks v4.6 completes the Apple Silicon macOS modernization of the existing wxWidgets scripted wizard.

Homebrew wxWidgets discovery and validation, absolute wx-config compiler/linker configuration, ordinary wxWidgets and wxSmith project generation, and removal of obsolete Rez commands have been verified on the tested Mac.

Advanced dynamic configuration, PCH, empty project generation, and wxWidgets target creation have also passed their applicable M7 acceptance checks.

Windows and Linux wizard compatibility was reviewed at source level only, with no introduced regression identified. Runtime compatibility on those platforms remains unverified.

**Excluded from v4.6 (unchanged):** wxFormBuilder modernization milestones.

### Deferred beyond v4.6 (not in acceptance)

- **Windows wizard modernization:** **v4.6.1**.
- **Linux wizard modernization:** deferred (no version assigned).
- **wxFormBuilder modernization** and external `.fbp` association: deferred (future idea in section 2).
- **Linux `wizTarget` default-mode** wx-config on new targets: deferred (pre-existing gap; macOS-only fix in v4.6).
- **SDK** `cbExpandBackticks` / global PATH redesign: not required for v4.6 (wizard-local absolute `wx-config` repair sufficed on macOS).

---

## Appendix: Helper APIs selected for reuse

| API | Use in wx wizard |
|-----|------------------|
| `Wizard.MacBrewFormula("wxwidgets")` | Formula installed / prefix hint |
| `Wizard.MacBrewInstall` | User-consented install |
| `Wizard.MacBrewChoice` / `Wizard.MacBrewTry` | Brew executable discovery |
| `GetConfigManager().Write("/macos/homebrew/executable", …)` | Remember brew path |
| `IO.ExecuteAndGetOutputAndError` | **`wx-config --version`**, **`--cxxflags`**, **`--libs`** validation |

Field parsing: `FLTKReportField` / `GtkReportField` style.