# Code::Blocks v4.6 — wxWidgets project wizard modernization on Apple Silicon

**Status: PLANNING.** Implementation not started. No milestone in this document is marked DONE unless explicitly noted as prior investigation evidence.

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
- **Generated application compilation remains broken** (wx compiler/linker configuration; same root cause as non-wxSmith projects).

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

- `SetupTarget()` adds per-target post-build commands on `PLATFORM == PLATFORM_MAC` (`wizard.script` ~977–985): `/Developer/Tools/Rez … Carbon.r`.
- **Debug + Release** ⇒ two commands per project (`SetupProject` calls `SetupTarget` twice, ~828–836).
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

### wx-config–centric validation (not Windows tree checks)

After Homebrew reports wxWidgets is installed (or after user-consented install):

1. **Locate** the actual `wx-config` executable (e.g. `prefix/bin/wx-config`, or `/opt/homebrew/bin/wx-config` if that is what `brew` links — store the **absolute path** used in probes and in generated `.cbp`).
2. **Execute** (wizard-time, via `IO.ExecuteAndGetOutputAndError`):
   - `wx-config --version`
   - `wx-config --cxxflags`
   - `wx-config --libs`
3. **Validate** responses:
   - Non-empty stdout; sane exit behaviour.
   - `--cxxflags` contains `-I` paths (e.g. observed `wx-3.2` / `osx_cocoa-unicode-3.2` style paths).
   - `--libs` contains link flags (`-l`, `-framework`, `-L`, etc.).
4. **Do not** manually reconstruct include/lib directories with `AddIncludeDir` / `AddLibDir` on macOS when wx-config already supplies flags (unless a future defect forces a narrow exception — not planned).
5. **Do not** use `<prefix>/include/wx/wx.h` as the macOS install gate. **Windows `OnLeave_WxPath` remains unchanged.**

Persist globals for implementation (names as in code): e.g. `WxMacConfig` (absolute path), `WxMacVersionString` (from `--version`), cached validated flag snapshots optional for diagnostics only — generated projects still use **backticks** so flags track the user's wx at build time.

### macOS version selection (deterministic)

**Policy:**

- **`wx-config --version` is authoritative** on macOS.
- The user **must not** pick 3.0 / 3.1 / 3.2 / 3.3 from the legacy list when that conflicts with the installed library.
- Generated projects **must not** use `wx-config --version=` on macOS (remove from macOS advanced `SetupTarget` path).
- **Do not hardcode** `3.2` or `3.3` in scripts; bind UI to the **detected** version string at wizard run time.

**Smallest macOS-only page-flow adjustment (proposed):**

- After intro (and after `WxMacDiag` / brew resolution if wx missing), **do not register** `wxVersionPage` for `PLATFORM == PLATFORM_MAC`.
- Instead, register a short **info page** or extend the diagnostic page text: *“This project will use the installed wxWidgets version X.Y.Z”* where X.Y.Z comes from the validated `wx-config --version`.
- Set internal state (`WxVersion` / `LibWxVer`) from the **detected** major.minor for any **template or script logic** that still branches on version—only as needed for macOS paths; do not emit conflicting `--version=` to wx-config.
- **`wizTarget`:** apply the same rule (no multi-choice version page on Mac; show detected version).

**Windows and Linux:** keep existing `wxVersionPage` and `LibWxVer` / advanced `--version=` behaviour.

### Homebrew install flow (unchanged pattern)

1. **Do not install Homebrew.** Use `MacBrewProbe` / saved `/macos/homebrew/executable`.
2. **Formula token:** `Wizard.MacBrewFormula(_T("wxwidgets"))` (M1 confirms name; versioned formulae only if required on test systems).
3. **`WxMacBlockReason()`** — brew formula state + `WxMacConfigDecision()` (wx-config probes above). Use `FLTKReportField`-style parsing.
4. **`WxMacDiag`** page when `PLATFORM == PLATFORM_MAC` (prefer after intro, before project path). FLTK `OnLeave_FLTKMacDiag` pattern for missing brew / `MacBrewInstall` with consent.
5. Block Finish while `WxMacBlockReason()` is non-empty.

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
- **Plan:** Remove the `if (PLATFORM == PLATFORM_MAC)` `AddCommandsAfterBuild` block in `SetupTarget` (~977–985).
- **Do not** change `configure.ac` (~351) or Windows `rc/resource.rc` generation.

---

## 9. Anticipated files to change

| File | Change |
|------|--------|
| `src/plugins/scriptedwizard/resources/wxwidgets/wizard.script` | macOS globals; `WxMac*` + wx-config validation; `BeginWizard` macOS pages (diag, version display); brew `OnLeave_*`; **surgical** macOS branches in `SetupProject` / `SetupTarget`; remove Rez block. |
| `src/plugins/scriptedwizard/resources/wxwidgets/wizard.xrc` | Only if new panel IDs are needed; prefer `AddInfoPage` text where possible. |

**Not changed:** SDK, wxSmith contrib, wxFormBuilder templates, `config.script`, compiler profiles, overview roadmap.

---

## 10. Milestone matrix

| Milestone | Objective | Evidence / gate | Status |
|-----------|-----------|-----------------|--------|
| **M1** | Branches, helpers, formula, wx-config layout | Document `PLATFORM_*`; `MacBrew*` / `IO.ExecuteAndGetOutputAndError`; confirm `wxwidgets` formula; record observed `wx-config` path and `--cxxflags` sample on test Mac | **NOT DONE** |
| **M2** | macOS detection + install + version | `WxMacDiag`; brew install with consent; **wx-config** `--version`/`--cxxflags`/`--libs` validation; macOS version UI shows detected version; **no** 3.0–3.3 picker on Mac | **NOT DONE** |
| **M3** | Generated `.cbp` + build expansion | Absolute `WxMacConfig` in backticks; `--cxxflags`/`--libs`; **no** `--version=` on Mac; default + advanced macOS paths; build log shows expanded wx flags | **NOT DONE** |
| **M4** | Remove Rez post-build | New macOS projects: zero `Rez`/`Carbon.r` commands | **NOT DONE** |
| **M5** | Ordinary wx app | None; Frame and/or Dialog; Debug **and** Release **Build → Run**; no manual `.cbp` repair | **NOT DONE** |
| **M6** | wxSmith end-to-end | Editor opens; **Build → Run** succeeds | **NOT DONE** |
| **M7** | Other macOS wizard options (not wxFormBuilder) | Empty project / PCH if still offered; Frame vs Dialog; advanced vs default Unix lib on Mac; `wizTarget` parity | **NOT DONE** |
| **M8** | Regression protection | macOS logic gated; MSW `WxPath` + version list + `SetupProject` MSW branch unchanged; Linux bare `wx-config` + `--version=` unchanged | **NOT DONE** |

**Prior investigation (not implementation):** wxSmith loads and edits on test Mac; wx 3.2.10 via `wx-config`; compile fails as in section 3.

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
10. **Windows and Linux** wizard behaviour unchanged (M8).

**Runtime required.**

**Not required for v4.6 acceptance:** wxFormBuilder install, launch, association, or dedicated Build → Run sign-off for wxFormBuilder projects.

### Separate macOS checks (M7)

| Option | Acceptance |
|--------|------------|
| Default vs advanced Unix lib | Both work on Mac with absolute wx-config; advanced **without** `--version=` |
| Empty project + PCH | Build if still advertised |
| Target-only wizard | Same wx-config and version policy |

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
| Exact Homebrew formula id (`wxwidgets` vs versioned) | M1 |
| Whether advanced Unix options need UI constraints on Mac beyond dropping `--version=` | M3/M7 |
| PATH hypothesis for bare `wx-config` | M3 debug log; not proven in prose |
| Mapping detected `wx-config --version` to any internal `WxVersion` template branches on Mac | M2 (minimal mapping only if templates require it) |
| Empty project / PCH on macOS clang | M7 if offered |
| `wizTarget` macOS page parity | M2/M7 |

**Resolved by policy (no longer open):** user-selectable 3.0–3.3 vs 3.2.10 on Mac; wxFormBuilder v4.6 acceptance.

---

## 14. Definition of Done

**v4.6 is DONE** when section **11** criteria **1–10** pass on the tested Apple Silicon Mac, milestones **M1–M8** are complete with evidence, and production changes are scoped to `wxwidgets/wizard.script` (and minimal `wizard.xrc` if needed), with Windows/Linux unchanged per **M8**.

**Excluded from Done:** wxFormBuilder modernization milestones.

Done statement (target):

*The existing wxWidgets scripted wizard gained a macOS Homebrew discovery and install path, validates and displays the installed wx version through wx-config, emits absolute wx-config backtick options that expand under Finder-launched Code::Blocks, drops obsolete Rez post-build steps, and produces ordinary and wxSmith wxWidgets applications that build and run on Apple Silicon without manual project repair—while Windows and Linux wizard flows remain as before.*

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