# Code::Blocks v4.6 — wxWidgets project wizard modernization on Apple Silicon

**Status: PLANNING.** Implementation not started. No milestone in this document is marked DONE unless explicitly noted as prior investigation evidence.

**Guiding question:** what is the smallest coherent change that makes the existing wxWidgets project wizard produce a project that builds, links, and runs on a modern Homebrew-based Apple Silicon Mac— including wxSmith and wxFormBuilder paths—without manual repair, while leaving Windows and Linux wizard behaviour unchanged?

**Platform scope:** macOS (Apple Silicon) implementation only. **v4.6.1** — Windows wizard modernization. **Linux** — deferred.

**Principle:** *A wizard should actually work.*  
`New Project → Finish → Build → Run` must open a working native wxWidgets window. wxSmith visual editing must remain usable for projects that select wxSmith.

Upstream baseline remains Code::Blocks trunk **r14050** / IDE **25.03**, consistent with sibling version plans.

---

## 2. Scope and exclusions

### In scope (v4.6)

- Scripted Wizard **wxWidgets project** and **wxWidgets target** entries (`config.script` registers `wxwidgets`; files under `src/plugins/scriptedwizard/resources/wxwidgets/`).
- macOS-only branches inside `wizard.script` (and wizard UI only if a macOS diagnostic page is required), following FLTK/GTK patterns.
- Homebrew **wxWidgets** detection, optional explicit install via existing `Wizard.MacBrew*` APIs (`macbrew.h`, `wiz.cpp`).
- Generated project **compiler/linker options** using an **absolute** `wx-config` path and validated flags.
- Removal of **obsolete macOS Rez** post-build commands from generated projects.
- Acceptance on the tested Apple Silicon Mac (Homebrew wx 3.2.10, wxSmith plugin built and loaded).

### Out of scope

- Windows wizard changes (**v4.6.1**).
- Linux wizard changes.
- wxSmith plugin port, packaging policy, or contrib build defaults (prerequisite only).
- New compiler profiles, bundled wxWidgets/Homebrew, CMake/Meson/Xcode generation.
- SDK changes to `cbExpandBackticks` unless implementation proves wizard-local repair is insufficient (**decision J** — rejected unless evidenced).
- Global PATH management subsystem (**decision H**).
- Redesign of wizard pages shared with Windows (version list, GUI builder choice, PCH, empty project) except narrowly scoped macOS additions.
- `src/templates/common/*` legacy wx templates.

### Compatibility rule

**Preserve existing Windows and Linux behaviour.** Any edit to shared functions (`SetupProject`, `SetupTarget`, `SubstituteMacros`, `BeginWizard`, …) must gate macOS-specific logic on `PLATFORM == PLATFORM_MAC` and must not alter `PLATFORM == PLATFORM_MSW` branches or generic non-Mac Unix paths unless the change is provably neutral (e.g. moving code into a macOS-only function called before the existing branch).

---

## 3. Confirmed investigation baseline

The following is **established evidence** (manual observation or repository inspection). It is not v4.6 implementation acceptance.

### wxWidgets on the tested Mac

| Item | Value |
|------|--------|
| `wx-config` | `/opt/homebrew/bin/wx-config` |
| Version | **3.2.10** (do **not** assume 3.3 is installed) |
| Terminal | `wx-config --cxxflags` and `wx-config --libs` succeed |

### wxSmith (prerequisite — not the v4.6 implementation task)

- wxSmith contrib plugin builds and loads on Apple Silicon.
- wxSmith menu appears; wizard can generate wxSmith projects.
- Generated `.wxs` opens in the visual editor with expected controls.
- **Generated application compilation remains broken** (same root cause as non-wxSmith projects).

### Compilation failure (ordinary / wxSmith projects)

- `.cbp` contains `` `wx-config --cflags` `` and `` `wx-config --libs` `` (project-level default Unix path).
- Build log shows `clang++` with `-Weverything`, `-g`, `-arch arm64` only — **no** wx include/lib flags.
- Error: `fatal error: 'wx/app.h' file not found`.
- `-Weverything` comes from `WarningsOn` → `common_functions.script` for the `clang` compiler profile (~49–51), explaining one flag that **does** appear.

### Backtick expansion (repository facts)

- Supported: `cbExpandBackticks()` in `src/sdk/globals.cpp` (~882–942).
- Invoked during command planning: `CompilerCommandGenerator::SetupCompilerOptions` / `SetupLinkerOptions` (`src/sdk/compilercommandgenerator.cpp` ~1021, ~1050).
- Non-Windows: runs `` `/bin/zsh -c '<command>'` `` (default `console_shell`, `globals.cpp` ~76, ~919–923).
- Empty stdout replaces the backtick span with nothing; result may be **cached** for the IDE session (~929); **no user-visible error** (~930–931).
- **Leading hypothesis (not proven):** Finder-launched Code::Blocks may not have `/opt/homebrew/bin` on `PATH`, so bare `wx-config` in backticks fails silently. **Do not state PATH as proven** in acceptance text; validate with debug log or wizard-time probe during M3/M5.

### Obsolete Rez commands

- `SetupTarget()` adds per-target post-build commands on `PLATFORM == PLATFORM_MAC` (`wizard.script` ~977–985): `/Developer/Tools/Rez … Carbon.r`.
- **Debug + Release** ⇒ two commands per project (`SetupProject` calls `SetupTarget` twice, ~828–836).
- `Carbon.r` is **not** installed under `wxwidgets/` templates (`Makefile.am` lists no such file). Modern Cocoa wx apps do not need this resource-fork hack for ordinary `Build → Run`.

### Existing macOS wizard pattern (reuse)

GTK and FLTK wizards use:

- `Wizard.MacBrewFormula(formula)` → parse `state`, `prefix`, `access`, `executable` fields.
- Prefix validation → absolute tool path inside backticks (`GtkMacPkgConfig`, `FLTKMacConfig`).
- `Wizard.MacBrewInstall` after explicit user consent; `Wizard.MacBrewChoice` / `Wizard.MacBrewTry` for brew discovery.
- Diagnostic info page blocking project creation until dependency is usable.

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
| Version | `wxVersionPage` — choices 3.0 / 3.1 / 3.2 / 3.3 (`WxVersion` 0–3) | all |
| Path | Project path | all |
| Details | `WxProjDetails` | all |
| GUI | `WxGuiSelect` — None / wxSmith / wxFormBuilder; Dialog / Frame | all |
| wx path | `WxPath` — `$(#wx)`, validates `include/wx/wx.h` | **MSW only** (~78–79) |
| Compiler | Compiler page | all |
| Windows config | `WxConf`, `WxConfAdvOpt`, `WxAddLib`, `WxAddLibMono` | **MSW only** |
| Unix config | `WxConfUnix` — default vs advanced lib + PCH + empty | **non-MSW** (~86–87) |

**Target wizard (`wizTarget`):** same pattern without project path/details/GUI pages (~95–121).

**macOS today:** no wx install location page; no Homebrew diagnostic page. Unix users only see `WxConfUnix` (radio: default vs advanced, `wizard.xrc` ~91–112).

### GUI builder (`OnLeave_WxGuiSelect`, ~197–216)

| `GuiBuilder` | Meaning | Guard |
|--------------|---------|--------|
| 0 | None | — |
| 1 | wxSmith | Requires `WxsAddWxExtensions` in Squirrel root (~203–208) |
| 2 | wxFormBuilder | — |

wxSmith project files: `wxsmith/*.wxs` templates (`Makefile.am` ~41–46); `WxsAddWxExtensions` in `SetupProject` (~838–857).

### Version selection (`OnLeave_wxVersionPage` / `OnLeave_WxConfUnix`)

Sets `LibWxVer` to `3.0` … `3.3` (~515–522) for **advanced** Unix `wx-config --version=` arguments in `SetupTarget` (~961–974).

### Path validation

- **Windows:** `OnLeave_WxPath` checks `WxPath/include/wx/wx.h` (~229–232).
- **macOS/Linux:** no path page; `WxPath` often empty on macOS.

### Compiler/linker generation

**`SetupProject(project)` (~617–637)** — non-MSW:

| `ChoiceWxUnixLib` | Behaviour |
|-------------------|-----------|
| 0 (default) | Project-level `` `wx-config --cflags` `` + `` `wx-config --libs` `` (~626–627) |
| 1 (advanced) | Skips project-level wx-config; per-target options added in `SetupTarget` (~958–974) |

**Windows:** manual include/lib dirs and MSVC/MinGW flags from `WxPath` (~656+).

**`SetupTarget(target, is_debug)` (~898+):**

- Target type console vs GUI (`DebugTarget` / `ReleaseTarget`).
- Debug symbols / optimisations via shared helpers.
- **Non-MSW advanced:** per-target backtick `wx-config` with `--version=`, static/unicode/debug (~958–974).
- **`PLATFORM == PLATFORM_MAC`:** Rez post-build (~977–985) — **to remove in v4.6**.

**`SubstituteMacros` (~1393+):** template directives `NONE` / `WXFB` / wxSmith file sets; no macOS-specific compile flags.

### Shared code paths at risk (compatibility checklist)

| Function / region | MSW | Non-Mac Unix | macOS v4.6 plan |
|-------------------|-----|--------------|-----------------|
| `BeginWizard` | Unchanged pages | Unchanged pages | Add macOS-only pages / hooks |
| `OnLeave_WxPath` | Unchanged | N/A (page absent) | N/A |
| `SetupProject` `PLATFORM == PLATFORM_MSW` | Unchanged | — | — |
| `SetupProject` `PLATFORM != PLATFORM_MSW` | — | Keep generic branch for Linux | **Early `PLATFORM_MAC` return path** using `WxMacConfig` |
| `SetupTarget` Rez block | — | — | **Delete or guard off** for `PLATFORM_MAC` only |
| `SetupTarget` advanced wx-config | — | Linux keeps current bare `wx-config` until Linux version | macOS uses absolute path |

---

## 5. macOS dependency detection and installation policy

### Design (mirror FLTK/GTK, decisions A–M)

1. **Do not install Homebrew.** Use `MacBrewProbe` / saved `/macos/homebrew/executable` (`GetConfigManager`) like other wizards.
2. **Formula token:** query Homebrew for the wxWidgets package that provides `wx-config`. On the tested machine this is the standard **`wxwidgets`** formula (implementer confirms with `Wizard.MacBrewFormula(_T("wxwidgets"))` during M1; document alternate versioned formulae e.g. `wxwidgets@3.2` only if M1 shows they are required on CI).
3. **`WxMacPrefixDecision(prefix)`** (new, macOS-only):
   - Require absolute prefix.
   - Verify `include/wx/wx.h` under prefix (same contract as MSW path page).
   - Resolve `prefix/bin/wx-config` (or `wx-config-3.2` if present — prefer the binary Homebrew actually installs; M1 records observed name).
   - Set globals: `WxMacPrefix`, `WxMacConfig` (absolute), optionally `WxMacVersion` from parsed `wx-config --version` output.
4. **`WxMacBlockReason()`** — call `Wizard.MacBrewFormula`; if `installed`, run prefix decision; else set blocking diagnostic (`missing`, `brew_unavailable`, …) matching FLTK field parsing (`FLTKReportField` pattern).
5. **Wizard UI:** Add **`WxMacDiag`** info page when `PLATFORM == PLATFORM_MAC` early in `BeginWizard` (after intro or after version page — prefer **after intro, before project path**, so missing wx blocks before naming). Copy interaction model from `FLTKMacDiag` / `OnLeave_FLTKMacDiag` (`fltk/wizard.script` ~263–294):
   - If dependency OK → proceed.
   - If brew missing/unusable → `MacBrewChoice` / `MacBrewTry` / browser to brew.sh.
   - If formula missing → `MacBrewInstall` with explicit consent; re-run `WxMacBlockReason()` on success.
6. **Block project creation** when `WxMacBlockReason()` is non-empty (GTK pattern: diagnostic page text states no project is created from that page).
7. **Version list vs installed wx:** Do not hardcode 3.2 in project flags. Use detected `wx-config` behaviour:
   - **Default path:** `` `WxMacConfig --cxxflags` `` / `` `WxMacConfig --libs` `` without forcing `--version=` if unnecessary.
   - **Advanced path:** keep `--version=LibWxVer` only if `IO.ExecuteAndGetOutputAndError` proves the selected wizard version matches or Homebrew supports that selector (M3 policy: if user picks 3.3 but install is 3.2.10, **block or warn on leave** of `wxVersionPage` / `WxConfUnix` on macOS — narrow policy to be chosen in M2).
8. **Wizard-time validation (macOS):** After resolving `WxMacConfig`, run  
   `IO.ExecuteAndGetOutputAndError("\"" + WxMacConfig + "\" --cxxflags", …)` and same for `--libs`  
   (`sc_io.cpp` ~357 — already used by Arduino wizard). Require non-empty stdout containing `-I` (compiler) and evidence of link flags (e.g. `-l` or `-framework`). Failure → blocking message; do not generate `.cbp`.

### Installation policy

- Same as FLTK: **nothing installs without** user choosing **Install … using Homebrew** on `MacBrewInstall` dialog.
- Cancel / password prompt / non-zero exit → no project (FLTK messages as template).

---

## 6. Generated project compiler/linker configuration

### macOS default (`ChoiceWxUnixLib == 0`)

Replace bare commands in the **macOS-only** branch:

| Current (broken on macOS) | Planned |
|---------------------------|---------|
| `` `wx-config --cflags` `` | `` `<WxMacConfig> --cxxflags` `` |
| `` `wx-config --libs` `` | `` `<WxMacConfig> --libs` `` |

- **C++ project:** prefer **`--cxxflags`** over `--cflags` (Terminal validation on tested Mac used `--cxxflags`).
- **No redundant** `AddIncludeDir` / `AddLibDir` when wx-config output already carries `-I` / `-L` (decision 10); FLTK still sets include/lib on Windows only — macOS wx follows GTK “flags only” style (`gtk/wizard.script` ~357–360).

### macOS advanced (`ChoiceWxUnixLib == 1`)

`SetupTarget` already emits versioned commands (~961–974) but still uses bare `` `wx-config` ``. **macOS-only change:** prefix every backtick command with absolute `WxMacConfig` (same flags: `--static`, `--unicode`, `--debug`, `--cflags`/`--libs`).

**Policy decision (M3):** On macOS, either:

- **(Recommended)** Keep both default and advanced working with absolute paths; or
- If advanced cannot be validated reliably, **disable advanced radio on macOS** in `OnEnter_WxConfUnix` with short explanation — only if M3 proves unreconcilable with Homebrew layout (document in section 13).

### Debug / Release

- Preserve existing `SetupTarget(..., true/false)` debug vs release handling and `ChkWxDebug` / `IsPartialDebug` interaction (~947–953, ~965–974).
- Acceptance must **build both** targets with correct wx debug flags where applicable.

### Linux

- **No change** to `` `wx-config --cflags` `` project-level strings or advanced target strings in the generic `PLATFORM != PLATFORM_MSW` branch.

---

## 7. GUI builder compatibility

### None (`GuiBuilder == 0`)

- Templates via `SubstituteMacros` `NONE` directive (~1396–1408).
- No wxSmith hook; relies solely on wx compile/link flags — **primary M5 acceptance**.

### wxSmith (`GuiBuilder == 1`)

- Unchanged Squirrel guard and `WxsAddWxExtensions` (~203–208, ~838–857).
- v4.6 does not modify wxSmith plugin or templates beyond depending on working compile/link flags.
- **M6 acceptance:** visual editor (already observed pre-v4.6) + **build and run** post-fix.

### wxFormBuilder (`GuiBuilder == 2`)

- Copies `wxfb/dialog` or `wxfb/frame` tree (`GetFilesDir` ~605–610); `WXFB` directive (~1424–1437).
- No macOS-specific FBP tooling in wizard; acceptance is **compile/link/run** (M7).
- Preserve Windows/Linux file generation.

### wxSmith prerequisite (documentation only)

- Contrib plugin must remain buildable (`--with-contrib-plugins=wxsmith` or project policy); not re-litigated in v4.6 milestones except M6 noting plugin already verified manually.

---

## 8. Obsolete macOS Rez handling

### Investigation conclusion

- Rez commands are **legacy** (pre-modern Xcode path, Carbon resource fork).
- They are **not** required for Homebrew wx 3.2 Cocoa `ttExecutable` samples tested in v4.6 acceptance.
- **Plan:** Remove the `if (PLATFORM == PLATFORM_MAC)` block in `SetupTarget` that calls `AddCommandsAfterBuild` (~977–985).
- **Do not** remove Rez or post-link behaviour from `configure.ac` (~351) or other subsystems — only **stop generating** these commands in new wx wizard projects.
- Windows `rc/resource.rc` generation unchanged (`GetFilesDir` MSW branch ~603–604).

---

## 9. Anticipated files to change

| File | Change |
|------|--------|
| `src/plugins/scriptedwizard/resources/wxwidgets/wizard.script` | **Primary:** macOS globals; `WxMac*` functions; `BeginWizard` diagnostic page; `OnLeave_*` brew flow; `SetupProject` / `SetupTarget` macOS branches; remove Rez block. |
| `src/plugins/scriptedwizard/resources/wxwidgets/wizard.xrc` | **Only if** new panel IDs are needed beyond `AddInfoPage` text (FLTK uses script-only diag in places — prefer minimal xrc churn). |

**Explicitly not changed in v4.6 (unless unexpected blocker):**

- `src/sdk/globals.cpp`, `compilercommandgenerator.cpp`
- `src/plugins/contrib/wxSmith/*`
- `config.script`, `Makefile.am` (no new install files expected)
- Windows/Linux wizard scripts (other than shared functions guarded by `PLATFORM_MAC`)
- `make_cb_app_bundle.sh`, compiler XML profiles

---

## 10. Milestone matrix

| Milestone | Objective | Evidence / gate | Status |
|-----------|-----------|-----------------|--------|
| **M1** | Map branches and helper APIs | Document `PLATFORM_*` usage in `wizard.script`; list `Wizard.MacBrew*` bindings (`wiz.cpp` ~1973–2020); confirm Homebrew formula name(s) for wx on test Mac; confirm `IO.ExecuteAndGetOutputAndError` for wx-config probe | **NOT DONE** |
| **M2** | macOS detection + install flow | Implement `WxMac*` + diag page + `OnLeave` brew install path; block Finish when `WxMacBlockReason` set; manual: missing formula → install dialog → success | **NOT DONE** |
| **M3** | wx-config in generated `.cbp` | Absolute path + `--cxxflags`/`--libs`; advanced path uses same binary; wizard-time stdout validation; debug log shows expanded flags in build command | **NOT DONE** |
| **M4** | Remove Rez post-build | New macOS projects have **zero** `Rez`/`Carbon.r` commands; existing projects untouched | **NOT DONE** |
| **M5** | Ordinary wx app | None + Frame + Dialog (as applicable); Debug **and** Release **Build → Run**; native window; no manual `.cbp` edit | **NOT DONE** |
| **M6** | wxSmith | Generate wxSmith project; editor opens (regression); **Build → Run** succeeds | **NOT DONE** |
| **M7** | Other advertised options | wxFormBuilder path; Empty project if still offered; PCH if selected; **Frame vs Dialog**; document any macOS advanced-option outcome from M3 | **NOT DONE** |
| **M8** | Regression protection | Code review: all new logic under `PLATFORM == PLATFORM_MAC`; Linux project still gets bare `` `wx-config` ``; MSW pages and `SetupProject` MSW branch untouched; optional: generate project on non-Mac platform from script inspection / peer review | **NOT DONE** |

**Prior investigation (not implementation):** wxSmith loads and edits resources on test Mac; wx 3.2.10 at `/opt/homebrew/bin/wx-config`; compile fails with missing headers as in section 3.

---

## 11. Acceptance criteria

On the **tested Apple Silicon Mac** (Finder-launched Code::Blocks unless a criterion explicitly requires otherwise):

1. **New Project → wxWidgets project** completes without manual `.cbp` repair.
2. Wizard **detects** installed Homebrew wxWidgets (or blocks with clear diagnostic).
3. **Missing** wxWidgets: user can use **explicit Homebrew install** workflow (consent required); no silent install.
4. **None** GUI builder: **Build → Run** works; **native window** appears (Debug and Release).
5. **wxSmith** project: visual editor opens; **Build → Run** works.
6. Generated `.cbp` uses **absolute** `wx-config` in backticks; build log shows **expanded** `-I` / link flags (not empty expansion).
7. **No** `/Developer/Tools/Rez` or `Carbon.r` post-build commands in generated project.
8. **wxFormBuilder** path builds and runs unless a **documented** defect blocks it (M7).
9. **No** new global PATH subsystem; **no** wx-specific compiler profile.
10. **Windows and Linux** wizard behaviour unchanged (M8 review).

**Runtime required** — source generation or compile-alone is insufficient.

### Separate acceptance notes (macOS-only options)

| Option | Acceptance |
|--------|------------|
| wx version 3.0–3.3 list | Must not emit incompatible `--version=`; align with installed wx or block |
| Default vs advanced Unix lib | Both must work **or** advanced disabled with documented reason |
| Empty project + PCH | Build if still advertised; may be lower priority than Frame/Dialog samples |
| Target-only wizard (`wizTarget`) | Same macOS wx-config policy when adding targets |

---

## 12. Explicitly rejected approaches

- Bundling wxWidgets or Homebrew in Code::Blocks.
- wxWidgets-specific compiler profile or global compiler retuning.
- CMake / Meson / Xcode project output from this wizard.
- Changing `cbExpandBackticks` / compiler plugin globally for PATH (unless M3 proves wizard-only fix impossible — then escalate as new decision, not assumed).
- Replacing backticks with static `-I/opt/homebrew/...` only (fragile across Cellar prefixes); absolute **wx-config** is the supported indirection.
- Removing Windows wx path page, version list, monolithic/DLL options, or MSW library checkboxes.
- wxSmith rewrite or making contrib packaging the main v4.6 task.
- Linux `` `pkg-config` ``-style change for wx on Linux in this version.
- Keeping Rez post-build “just in case” on new macOS projects.

---

## 13. Remaining uncertainties

| Topic | Resolution owner |
|-------|------------------|
| Exact Homebrew formula id (`wxwidgets` vs versioned) | M1 on test Mac |
| Wizard version 3.3 selection vs installed 3.2.10 | M2/M3 policy (warn, block, or map) |
| Whether `wx-config` lives only in `prefix/bin` or also as `/opt/homebrew/bin` symlink | M1 prefix decision; store absolute path used in probe |
| PATH hypothesis for bare `wx-config` | Confirm via debug log during M3; not asserted as proven in docs |
| Advanced Unix options on macOS with Homebrew single layout | M3 implement or narrow |
| wxFormBuilder sample age vs wx 3.2 | M7 runtime test |
| Empty project / PCH on macOS clang | M7 if in scope |
| `wizTarget` wizard parity | Implement same `WxMac*` gate in target wizard `BeginWizard` branch |

---

## 14. Definition of Done

**v4.6 is DONE** when all section **11** acceptance criteria pass on the tested Apple Silicon Mac, milestones **M1–M8** are complete with recorded evidence (build log snippets, Run observation, `.cbp` excerpts), and the only production code changes are the scoped macOS updates to `wxwidgets/wizard.script` (and minimal `wizard.xrc` if used), with Windows and Linux behaviour verified unchanged per **M8**.

Done statement (target):

*The existing wxWidgets scripted wizard gained a macOS Homebrew discovery and install path, emits absolute `wx-config` backtick options that expand correctly under Finder-launched Code::Blocks, drops obsolete Rez post-build steps, and produces ordinary and wxSmith wxWidgets applications that build and run on Apple Silicon without manual project repair—while Windows and Linux wizard flows remain as before.*

---

## Appendix: Helper APIs selected for reuse

From `src/plugins/scriptedwizard/macbrew.h` and `wiz.cpp` bindings:

| API | Use in wx wizard |
|-----|------------------|
| `Wizard.MacBrewFormula("wxwidgets")` | Detect install state and prefix |
| `Wizard.MacBrewInstall(formula, explanation, title)` | User-consented install |
| `Wizard.MacBrewChoice` / `Wizard.MacBrewTry` | Brew executable discovery |
| `GetConfigManager().Write("/macos/homebrew/executable", …)` | Remember brew path (FLTK pattern) |
| `IO.ExecuteAndGetOutputAndError` | Validate `wx-config` stdout at wizard time |

Field parsing: copy **`ReportField`** helper style from `FLTKReportField` / `GtkReportField` (~113–125 fltk, ~121–133 gtk).