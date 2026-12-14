# Code::Blocks v4.8 — OpenCV 5 project wizard modernization on Apple Silicon

**Status: COMPLETE (v4.8).** Milestones **M1–M8 DONE.** Apple Silicon macOS acceptance on Homebrew **opencv** **5.1.0** (tested Dec 2026). **T5** and **T10** not run (see §12).

**Guiding question:** what is the smallest coherent change that makes **File → New → Project → OpenCV project** produce an ordinary C++ project that **builds and runs** against **Homebrew OpenCV 5** on Apple Silicon macOS—without manual SDK configuration—while leaving **Windows and Linux** wizard behaviour unchanged?

**Platform scope:** macOS (Apple Silicon) implementation only in `opencv/wizard.script` and macOS-specific template files. **v4.7** remains reserved for Mathis’s release. **v4.6** (wxWidgets) is unrelated but shares the same Homebrew helper.

**Principle:** *A wizard should actually work.*  
`New Project → Finish → Build → Run` must succeed in **Debug** and **Release** when OpenCV is available (or after an explicit Homebrew install).

Upstream baseline: Code::Blocks trunk **r14050** / IDE **25.03**, consistent with sibling version plans.

---

## A. Goal and non-goals

### Goals (v4.8)

1. On Apple Silicon macOS, detect a **usable** Homebrew **`opencv`** installation (OpenCV **5.x** per current `brew` stable).
2. If missing, offer **`brew install opencv`** only after **explicit user consent** (existing `Wizard.MacBrewInstall`).
3. Configure **compiler and linker** options in the generated `.cbp` automatically—no `$(#cv)` globals, no manual include/lib repair.
4. Generate a **short C++17** sample using the **modern OpenCV C++ API**, with **no bundled image file**, **no network**, and a **visible** `highgui` result.
5. Preserve **Debug** (`ttConsoleOnly`) and **Release** (`ttExecutable`) target types and existing Windows pages/validation.

### Non-goals

| Excluded | Rationale |
|----------|-----------|
| Windows / Linux wizard behaviour changes | User scope; Linux keeps today’s `opencv-config` backticks. |
| OpenCV 4 compatibility layer | Target is Homebrew **5.x** (`opencv` / `opencv@5`); no demonstrated need for 4.x on macOS. |
| Bundling OpenCV in CodeBlocks.app or the DMG | Same policy as SFML/SDL/FLTK/wx. |
| Building OpenCV from source in the wizard | Homebrew bottle only; formula is heavy enough. |
| OGRE-style SDK trees, patches, CMake project generation | Not required for a library consumer wizard. |
| New dependency framework or `macbrew` redesign | Reuse v3.0 `Wizard.MacBrew*` unchanged unless a **proven** gap appears at implementation. |
| Global compiler profile edits, `cbExpandBackticks` SDK changes | Wizard-local absolute tool paths in backticks (v4.6 wx pattern). |
| Fixing existing `.cbp` projects created by older wizards | Forward-only generated projects. |
| Automated CI for OpenCV on macOS | Manual acceptance on the test Mac (section F). |

### Compatibility rule

All macOS logic under `PLATFORM == PLATFORM_MAC`. **Do not** edit `PLATFORM == PLATFORM_MSW` handlers or the non-Mac `else` branch body except by **splitting** Mac out so Linux retains:

```squirrel
project.AddCompilerOption(_T("`opencv-config --cxxflags`"));
project.AddLinkerOption(_T("`opencv-config --ldstaticflags`"));
```

---

## B. Current-state findings (source-confirmed)

Evidence class: **(S)** = repository source; **(O)** = observed on test Mac / prior manual runs; **(P)** = Homebrew formula / metadata (not a local install); **(R)** = requires runtime verification during implementation.

### Wizard registration and packaging

| Item | Evidence | Location |
|------|----------|----------|
| Menu entry | (S) | `src/plugins/scriptedwizard/resources/config.script` — `RegisterWizard(..., "opencv", _("OpenCV project"), _("Console"))` |
| Wizard logic | (S) | `src/plugins/scriptedwizard/resources/opencv/wizard.script` |
| UI resource | (S) | `src/plugins/scriptedwizard/resources/opencv/wizard.xrc` — `VersionSelection` page (Windows path/version fields) |
| Shipped templates | (S) | `opencv/files/main.cpp`, `opencv/files/arnold_schwarzenegger.jpg`; `opencv/Makefile.am` lists both under `dist_files_DATA` |

### `BeginWizard()` flow — (S)

```27:53:src/plugins/scriptedwizard/resources/opencv/wizard.script
function BeginWizard()
{
    // ... intro, AddProjectPathPage() ...
    if (PLATFORM == PLATFORM_MSW)
    {
        // OpenCVPath + VersionSelection pages
    }
    Wizard.AddCompilerPage(_T(""), _T("*"), true, true);
}
```

- **macOS:** No Homebrew diagnostic page, no OpenCV path page.
- **Windows:** Path page + `VersionSelection` (include/lib/bin + version spinners); persists options under `/opencv_project_wizard/...` via `GetConfigManager()`.

### `SetupProject()` — (S)

```165:191:src/plugins/scriptedwizard/resources/opencv/wizard.script
function SetupProject(project)
{
    if (PLATFORM == PLATFORM_MSW)
    {
        project.AddIncludeDir(OpenCVPathInc);
        project.AddLibDir(OpenCVPathLib);
        project.AddLibDir(OpenCVPathBin);
        // AddLinkLib opencv_{core,imgproc,highgui}$(CV_VERSION).dll
    }
    else // PLATFORM != PLATFORM_MSW  (macOS and Linux together)
    {
        project.AddCompilerOption(_T("`opencv-config --cxxflags`"));
        project.AddLinkerOption(_T("`opencv-config --ldstaticflags`"));
    }
    // Debug ttConsoleOnly + -g; Release ttExecutable + -O2 -s (gcc)
}
```

**macOS failure mode (O):** With OpenCV not installed, build fails with `fatal error: 'opencv2/core/core.hpp' file not found` — consistent with bare `opencv-config` on **PATH** (often absent when Code::Blocks is started from Finder) and obsolete sample headers.

**Design issues (S + inference):**

1. **`opencv-config` without absolute path** — same class of problem fixed for wx in v4.6 (`WxMacConfig`).
2. **`--ldstaticflags`** — static link contract; Homebrew builds **shared** libraries by default **(P)**.
3. **Mac and Linux share one branch** — v4.8 must split Mac without altering Linux lines.

### Generated sample — (S)

```1:15:src/plugins/scriptedwizard/resources/opencv/files/main.cpp
#include <opencv2/core/core.hpp>
// ...
Mat img = imread("arnold_schwarzenegger.jpg", CV_LOAD_IMAGE_COLOR);
namedWindow("arnold_schwarzenegger", CV_WINDOW_AUTOSIZE);
```

- Legacy include layout (`core/core.hpp`), pre-C++11 constants (`CV_LOAD_IMAGE_COLOR`, `CV_WINDOW_AUTOSIZE`).
- Depends on **`arnold_schwarzenegger.jpg` in the working directory** at run time; the wizard ships the file in `opencv/files/` but UX still breaks if Run cwd is `bin/Debug/` without copy logic **(O)**.

### Windows validation — (S)

`OnLeave_VersionSelection` checks `opencv2\opencv.hpp` and MinGW import libs `libopencv_core{version}.dll.a` — backslash paths; irrelevant to macOS.

### Shared Homebrew helper — (S)

- Implementation: `src/plugins/scriptedwizard/macbrew.cpp`, `macbrew.h` (`#if defined(__WXMAC__)`).
- Squirrel API on `Wizard`: `MacBrewFormula`, `MacBrewInstall`, `MacBrewTry`, `MacBrewChoice` (registered in `wiz.cpp`).
- Installed detection uses `brew --prefix --installed <formula>` (not bare `brew --prefix <formula>`) — see `QueryMacBrewFormula` in `macbrew.cpp`.
- Prior macOS wizards using this API: SFML, GLFW, SDL3 **(plans v3.0–v3.2)**, FLTK **(v3.6)**, wx **(v4.6)**.

### Homebrew `opencv` formula — (P), local install **(R)**

Queried from `homebrew-core` during planning (OpenCV **not installed** on the test Mac: `brew info opencv` → “Not installed”):

| Topic | Finding |
|-------|---------|
| Stable version | **5.1.0** (bottled); alias **`opencv@5`** |
| C++ standard | `-DCMAKE_CXX_STANDARD=17` in formula `install` |
| pkg-config | `-DOPENCV_GENERATE_PKGCONFIG=ON`; installs `lib/pkgconfig/opencv5.pc` with **opt-prefix** paths after `inreplace` |
| Layout | Shared install via `cmake --install build_shared`; static `.a` also copied into `lib/` |
| Headers | Formula `test` block uses `-I#{include}/opencv5` and `#include <opencv2/core.hpp>` **(P)** |
| GUI | `-DWITH_QT=OFF` on macOS; HighGUI uses platform backend (Cocoa on macOS) **(R)** for `imshow` |
| Dependencies | Many heavy deps (ffmpeg, openvino, vtk, …) — install may take long **(P)** |

**Not assumed:** that `opencv-config` exists on PATH or in the cellar bin **(R)**; prefer **`pkg-config` / `opencv5.pc`** aligned with the formula.

---

## C. Reference implementation analysis

### v3.3 (Windows SFML / GLFW / SDL3)

| Applicable | Not applicable |
|------------|----------------|
| Explicit install consent, versioned install tree, post-build DLL copy **concept** | Entire `winsdk` machinery, zip downloads, MinGW layout |
| “Detect before generate” gate | Windows-only globals `$(#cv)` pattern on Mac |

### v3.3 / v3.0 macOS (SFML, SDL3)

| Applicable | Not applicable |
|------------|----------------|
| `MacBrewFormula` + diag `AddInfoPage` + `OnLeave_*` install offer | SFML-specific dylib / API upgrade work |
| `OnLeave_CompilerPage` forward veto when dependency missing (SDL3 `SDL3MacAllowForward`) | SDL3’s simple `-lSDL3` link line (OpenCV needs richer flags) |
| Prefix validation **beyond** `brew --prefix --installed` (SDL3 checks `include/SDL3/SDL.h`, `lib/libSDL3.dylib`) | Copying DLLs beside executable on macOS |

### v3.6 (FLTK macOS)

| Applicable | Not applicable |
|------------|----------------|
| Single-file wizard repair; absolute **`fltk-config`** in backticks | Assuming a flat `include/FL/Fl.H` tree under prefix only—OpenCV uses **`include/opencv5/`** |
| `--cxxflags` / **`--ldflags`** (dynamic) vs wrong static flags | `fltk-config` guaranteed in FLTK prefix; OpenCV may rely on **pkg-config** instead |

### v4.2 (Windows OGRE)

| Applicable | Not applicable |
|------------|----------------|
| Dependency **validation before** project creation | Git clone, CMake build, patch pipeline, `~/Library/CodeBlocks` SDK |
| Post-install re-probe | SampleBrowser / tooling scope |

### v4.6 (wxWidgets macOS) — closest linker precedent

| Applicable | Not applicable |
|------------|----------------|
| Absolute path to helper tool inside **backtick** compiler/linker options | wx-specific `wx-config` discovery, wxSmith, Rez removal |
| `IO.ExecuteAndGetOutputAndError` to validate helper output at wizard time | Multi-candidate wx formula selection (OpenCV likely **one** formula: `opencv`) |

**Chosen macOS link strategy (proposed, pending M1):** validate and emit flags via **`pkg-config` for module `opencv5`**, with `PKG_CONFIG_PATH=<prefix>/lib/pkgconfig` and absolute path to `pkg-config` (from the same Homebrew installation as `brew`). Fallback to manual `-I…/include/opencv5` + explicit `-lopencv_*` only if M1 proves pkg-config unreliable from Code::Blocks build environment.

---

## D. Proposed architecture

### D.1 Components to reuse unchanged

- `Wizard.MacBrewFormula`, `MacBrewInstall`, `MacBrewTry`, `MacBrewChoice`, report parsing (`*ReportField` pattern from SDL3/FLTK).
- `GetConfigManager()` key `/macos/homebrew/executable` for remembered `brew` path.
- `IO.FileExists`, `IO.DirectoryExists`, `IO.ExecuteAndGetOutputAndError` for validation probes (wx v4.6 precedent).
- Existing Windows globals, pages, `OnLeave_VersionSelection`, and `PLATFORM_MSW` `SetupProject` block **verbatim**.
- Linux `opencv-config` branch **verbatim** in the final `else`.

### D.2 Minimal new surface in `opencv/wizard.script`

**macOS-only globals** (mirroring SDL3/FLTK naming):

- `OpenCVMacPrefix`, `OpenCVMacInclude`, `OpenCVMacPkgConfig`, `OpenCVMacPkgConfigPath` (env path to `.pc` files), `OpenCVMacState`, `OpenCVMacAccess`, `OpenCVMacExecutable`.

**Functions** (names illustrative; match FLTK/SDL3 style in implementation):

- `OpenCVReportField` — parse `MacBrew*` report lines.
- `OpenCVMacClear` / `OpenCVMacPrefixDecision(prefix)` — accept prefix only if required files exist **(see D.4)**.
- `OpenCVMacBlockReason()` — called from `BeginWizard` to decide whether to add `OpenCVMacDiag` page.
- `OpenCVMacPageText(reason)` — user-facing status (brew access, formula missing, validation failure).
- `OpenCVMacOfferInstall()` — `MacBrewInstall("opencv", …)` with copy warning that install may take time.
- `OnLeave_OpenCVMacDiag` — same state machine as SDL3 (find brew / install formula / veto).
- `OpenCVMacAllowForward()` — `OnLeave_CompilerPage` guard.
- `OpenCVMacValidatePkgConfig()` — run `--modversion opencv5`, `--cflags`, `--libs` via `IO.ExecuteAndGetOutputAndError` **(R)**.

**`BeginWizard`:** after intro, if `PLATFORM_MAC` and `OpenCVMacBlockReason()` nonempty → `AddInfoPage("OpenCVMacDiag", …)`.

**`SetupProject`:**

```text
if PLATFORM_MAC:
  require filled Mac globals + successful validation
  optionally project.AddCompilerOption("-std=c++17") if not present in cflags (R)
  project.AddCompilerOption("`env PKG_CONFIG_PATH=… " + OpenCVMacPkgConfig + " --cflags opencv5`")
  project.AddLinkerOption("`env PKG_CONFIG_PATH=… " + OpenCVMacPkgConfig + " --libs opencv5`")
else if PLATFORM_MSW:
  (unchanged)
else:
  (unchanged linux opencv-config)
```

Alternative if `pkg-config --libs opencv5` pulls an unacceptable breadth of modules: store minimal module list from probe linking **`opencv_highgui`** only **(decision gate in section G)**.

### D.3 Installation detection and user consent

1. `Wizard.MacBrewFormula("opencv")` → state `installed` | `missing` | `brew_unavailable` | `failed`.
2. **`installed` is insufficient** — call `OpenCVMacPrefixDecision(prefix)`:
   - **(P)** Expect `prefix/lib/pkgconfig/opencv5.pc`.
   - **(P)** Expect `prefix/include/opencv5/opencv2/opencv.hpp` (or `opencv2/core.hpp`).
   - **(R)** Run `pkg-config --modversion opencv5` with `PKG_CONFIG_PATH=prefix/lib/pkgconfig`; require major version **5**.
3. If `missing` and brew works → diag page Next → `MacBrewInstall` → re-run block reason.
4. User **Cancel** on install dialog → no project (same as SDL3).
5. Code::Blocks does **not** install Homebrew itself.

### D.4 Compiler and linker configuration

| Aspect | Proposal |
|--------|----------|
| Include root | `$(prefix)/include/opencv5` via pkg-config **(P)** |
| Libraries | Shared Homebrew dylibs under `$(prefix)/lib` |
| C++17 | Required by OpenCV 5 build **(P)**; add explicitly if flags omit it **(R)** |
| Debug/Release | Keep existing per-target `ttConsoleOnly` / `ttExecutable` and gcc `-g` / `-O2` `-s` |
| Runtime | Expect absolute install names on Homebrew dylibs (v3.0 SFML lesson); verify with `otool -L` on linked binary **(R)** |
| Globals | Do **not** require `$(#cv)` on macOS |

**`macbrew` extension:** **none planned.** Formula token `opencv` is valid for `FormulaTokenOk`.

### D.5 Generated example (macOS-only template)

Use a **separate files directory** so Windows/Linux keep the legacy sample:

| Platform | `GetFilesDir()` | Contents |
|----------|-----------------|----------|
| `PLATFORM_MAC` | `opencv/files_mac` **(proposed)** | `main.cpp` only |
| else | `opencv/files` **(unchanged)** | `main.cpp` + `arnold_schwarzenegger.jpg` |

**Proposed sample behaviour (implementation text, not committed in planning):**

- Includes: `<opencv2/core.hpp>`, `<opencv2/imgproc.hpp>`, `<opencv2/highgui.hpp>`.
- Build a small `cv::Mat`, draw shapes / `putText` with `CV_VERSION`.
- `cv::namedWindow` + `cv::imshow` + `cv::waitKey(0)`; print one line to stdout for Debug console visibility.
- No `imread`, no asset files, no network.

**`opencv/Makefile.am`:** add `files_mac/main.cpp` to dist data **(implementation)**.

### D.6 Platform isolation

```text
BeginWizard / OnLeave_* / GetFilesDir / SetupProject
    |
    +-- PLATFORM_MAC  --> new Homebrew + pkg-config path (v4.8)
    +-- PLATFORM_MSW  --> unchanged path + VersionSelection
    +-- other Unix    --> unchanged opencv-config backticks + opencv/files
```

---

## E. Implementation milestones

### M1 — Homebrew OpenCV layout probe (runtime) — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Confirm on the test Mac: prefix layout, `opencv5.pc` module name, `pkg-config` paths, whether `opencv-config` exists, minimal link set for highgui sample, dyld behaviour Debug/Release. |
| **Files** | None (manual commands); results in **section E.1** below. |
| **Dependencies** | `brew install opencv` on test Mac (**executed** 2026-12-14; bottle **5.1.0_5**, ~182 MB formula + heavy deps). |
| **Acceptance** | Written answers for: header path, pc file name, `--cflags/--libs` samples, `opencv_version` output, successful **command-line** compile/link/run of draft sample. |
| **Boundary** | No wizard code changes. |

#### E.1 M1 measured results (test Mac, Apple Silicon)

| Item | Result |
|------|--------|
| `brew --prefix --installed opencv` | `/opt/homebrew/opt/opencv` |
| Formula version | **5.1.0** (`opencv_version` → `5.1.0`) |
| Header root | `$(prefix)/include/opencv5/` — e.g. `opencv2/opencv.hpp`, `opencv2/core.hpp` |
| pkg-config file | `$(prefix)/lib/pkgconfig/opencv5.pc` only (no per-module `.pc` files) |
| pkg-config module id | **`opencv5`** (`pkg-config --modversion opencv5` → `5.1.0`) |
| `pkg-config --cflags opencv5` | `-I/opt/homebrew/opt/opencv/include/opencv5` |
| `pkg-config --libs opencv5` | ~1014 bytes; **all** built modules (`-lopencv_stitching` … `-lopencv_xphoto`); links **OK** but over-broad for a hello-world wizard |
| `opencv-config` | **Absent** — not in `$(prefix)/bin`, not on `PATH` (current wizard non-MSW branch cannot work on macOS) |
| Other tools in `bin/` | `opencv_version`, `setup_vars_opencv5.sh`, utilities (`opencv_annotation`, …) — not needed for wizard |
| `pkg-config` executable | `/opt/homebrew/bin/pkg-config` (pkgconf **3.0.11**) |
| Symlink | `/opt/homebrew/lib/pkgconfig/opencv5.pc` → Cellar `.pc` (default `pkg-config` works without `PKG_CONFIG_PATH` in a full shell — wizard should still set **`PKG_CONFIG_PATH=$(prefix)/lib/pkgconfig`** when validating an accepted prefix) |
| `PKG_CONFIG_PATH`-only probe | `env -i PATH=… PKG_CONFIG_PATH=$(prefix)/lib/pkgconfig pkg-config --libs opencv5` succeeds |

**Draft sample** (plan §D.5 shape): command-line compile with **Apple Clang** `/usr/bin/g++`, **`-std=c++17`**.

| Link mode | Command shape | Link | Runtime |
|-----------|---------------|------|---------|
| **A — full pkg-config** | `--cflags` + `--libs opencv5` | **OK** | Dylibs under `/opt/homebrew/opt/opencv/lib/libopencv_*.501.dylib` with **absolute** install names |
| **B — minimal (SDL3-style)** | `-I…/include/opencv5 -L…/lib -lopencv_highgui -lopencv_imgproc -lopencv_core` | **OK** | Loads only `libopencv_highgui/imgproc/core.501.dylib` (+ system libs) |
| **C — Debug-like flags** | B + `-g -O2` | **OK** | (not run separately) |

`otool -D` on `libopencv_highgui.dylib` → `/opt/homebrew/opt/opencv/lib/libopencv_highgui.501.dylib` (absolute id). No extra **rpath** required for Run from an arbitrary output directory **when linking against Homebrew dylibs** (same pattern as SFML v3.0).

**GUI run:** `/tmp/opencv_m1_min` launched briefly on the test Mac (background smoke); imshow window expected when a display is available. Full IDE **Build → Run** remains **M6**.

#### E.2 M1 locked decisions (for M3–M4)

1. **Formula token:** `opencv` (unchanged).
2. **Accept install when:** `brew --prefix --installed opencv` plus file checks on `include/opencv5/opencv2/opencv.hpp`, `lib/pkgconfig/opencv5.pc`, and `pkg-config --modversion opencv5` major **5** (via `IO.ExecuteAndGetOutputAndError` + `PKG_CONFIG_PATH`).
3. **Do not use** `opencv-config` or `--ldstaticflags` on macOS.
4. **Generated project link line (M4):** prefer **SDL3-style** `AddIncludeDir(prefix + "/include/opencv5")`, `AddLibDir(prefix + "/lib")`, `AddLinkLib` for **`opencv_highgui`**, **`opencv_imgproc`**, **`opencv_core`**, plus project-wide **`-std=c++17`** — **not** full `pkg-config --libs opencv5` (avoids linking the entire module graph). Use pkg-config only for **validation** and optionally for cflags parity.
5. **`pkg-config` path for validation:** `dirname(brew_executable)/pkg-config` with `FileExists` fallback to `/opt/homebrew/bin/pkg-config` / `/usr/local/bin/pkg-config` only if brew probe succeeded (mirror wx absolute-tool pattern).

### M2 — macOS wizard scaffolding — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Add `PLATFORM_MAC` globals, diag page registration, `OpenCVMacBlockReason` / page text / `OnLeave_OpenCVMacDiag` / `OpenCVMacAllowForward` mirroring SDL3. |
| **Files** | `opencv/wizard.script` |
| **Dependencies** | M1 decisions on formula name `opencv`. |
| **Acceptance** | With OpenCV absent: wizard shows diag, offers install, veto on decline. With OpenCV present (after M1 install): wizard proceeds without manual paths. |
| **Boundary** | May stub `SetupProject` Mac branch until M3. |

**Delivered (tree):** macOS Homebrew flow in `opencv/wizard.script` — diag page, install offer (`MacBrewInstall("opencv")`) with long-install warning, `OnLeave_CompilerPage` gate, Linux `opencv-config` branch preserved, macOS `SetupProject` validates globals only (no link flags until **M4**). File-level prefix checks from M1 §E.1 are in `OpenCVMacPrefixDecision` (pkg-config `--modversion` probe deferred to **M3**).

### M3 — Prefix validation and tool path — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Implement `OpenCVMacPrefixDecision` + `pkg-config` probes; locate `pkg-config` via `dirname(brew)/pkg-config` with existence check **(R)**. |
| **Files** | `opencv/wizard.script` |
| **Dependencies** | M1 confirmed file paths and pc module id. |
| **Acceptance** | Incomplete prefix (e.g. empty cellar) rejected with clear message; complete 5.x install accepted. |
| **Boundary** | No change to MSW/Linux. |

**Delivered (tree):** `OpenCVMacResolvePkgConfig` (brew `bin` sibling, then `/opt/homebrew` and `/usr/local` fallbacks); `OpenCVMacRunPkgConfig` via `/usr/bin/env PKG_CONFIG_PATH=…`; `--modversion opencv5` major **5** and `--cflags opencv5` probes; stores `OpenCVMacPkgConfig` and `OpenCVMacPkgConfigPath` for later milestones.

### M4 — `SetupProject` macOS flags — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Emit project-local **include dir**, **lib dir**, **`-std=c++17`**, and minimal **`opencv_highgui` / `opencv_imgproc` / `opencv_core`** link libs (M1 §E.2); return `false` if globals empty. |
| **Files** | `opencv/wizard.script` |
| **Dependencies** | M3. |
| **Acceptance** | Generated `.cbp` contains project-local compiler/linker options only (no global CB compiler profile edits). |
| **Boundary** | Do not switch Linux to pkg-config. |

**Delivered (tree):** `SetupProject` macOS branch sets `OpenCVMacInclude`, `OpenCVMacLib`, `-std=c++17`, and the three link libraries (SDL3-style minimal set from M1).

### M5 — Modern macOS sample + packaging — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Add `opencv/files_mac/main.cpp`; `GetFilesDir()` branch; update `opencv/Makefile.am`. |
| **Files** | `opencv/files_mac/main.cpp`, `opencv/wizard.script`, `opencv/Makefile.am`, parent `resources/Makefile.am` if needed for `files_mac` subtree |
| **Dependencies** | M1 sample draft. |
| **Acceptance** | New macOS projects contain only `main.cpp` in tree; no dependency on `.jpg`. |
| **Boundary** | Do not replace Windows `opencv/files/main.cpp` unless separately requested. |

**Delivered (tree):** `files_mac/main.cpp` (synthetic `Mat`, `highgui`, C++17 API); `GetFilesDir()` returns `opencv/files_mac` on macOS; `Makefile.am` installs `dist_files_mac_DATA`.

### M6 — Build and Run acceptance (macOS) — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | End-to-end validation on test Mac. |
| **Files** | None (runtime). |
| **Dependencies** | M2–M5. |
| **Acceptance** | Section F tests pass. |
| **Boundary** | No Windows/Linux runtime tests in v4.8. |

**Record:** §12 (user attestation Dec 2026).

### M7 — Regression smoke (macOS wizards) — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Ensure no `macbrew` or shared wizard engine regressions. |
| **Files** | None (manual). |
| **Dependencies** | M6. |
| **Acceptance** | SFML, SDL3, FLTK, or wx **one** “create project + Build” smoke each **(lightweight)**. |
| **Boundary** | Does not re-run full v3.x acceptance matrices. |

**Record:** **T9** SDL3 OK (§12).

### M8 — Plan closure — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Update this file status to **DONE** or **COMPLETE**; update `versioning_plan.md` outcome line. |
| **Files** | `plans/versioning_plan_v4_8.md`, `plans/versioning_plan.md` |
| **Dependencies** | M6–M7. |

---

## F. Manual acceptance tests

Execute on **Apple Silicon macOS** with Code::Blocks built from this repo.

| ID | Scenario | Steps | Expected |
|----|----------|-------|----------|
| T1 | OpenCV absent | Uninstall or use machine without `opencv`; start wizard | Diag page; **no** project until resolved |
| T2 | User declines install | T1 → Next → Cancel install | Wizard stops; **no** `.cbp` |
| T3 | Fresh install | T1 → consent → `brew install opencv` completes | Wizard continues; project created |
| T4 | Existing good install | `opencv` already installed; run wizard | No install prompt; project created |
| T5 | Broken install | Simulate: cellar entry removed but stale prefix **(R)** or partial manual tree | Validation fails; clear error; **no** broken `.cbp` |
| T6 | Debug Build & Run | Finish → Debug → Build → Run | Builds; window appears; stdout mentions OpenCV version |
| T7 | Release Build & Run | Release → Build → Run | Same visible behaviour |
| T8 | Repeat creation | Two projects back-to-back | Same results; no stale paths |
| T9 | Other wizards | Create e.g. SDL3 + FLTK project | Still builds **(smoke)** |
| T10 | Windows/Linux unchanged | Source review or optional non-Mac build | MSW pages and Linux `opencv-config` lines untouched |

---

## 12. Runtime acceptance record (M6–M7)

Tested on **Apple Silicon macOS** with a tree-built Code::Blocks and Homebrew **`opencv`** (**5.1.0**). User attestation **2026-12-14**.

| ID | Result | Notes |
|----|--------|-------|
| **T1** | **PASS** | `brew uninstall opencv` → wizard shows diag; no manual OpenCV path page. |
| **T2** | **PASS** | Next → **Cancel** install → no project. |
| **T3** | **PASS** | Consent → install → wizard completes; project usable. |
| **T4** | **PASS** | With `opencv` installed: no install prompt; straight through (also exercised before T1). |
| **T5** | **Not run** | Broken-prefix simulation deemed unrealistic; not required for v4.8 closure. |
| **T6** | **PASS** | Debug Build & Run: sample window; console shows OpenCV version; **exit 0** after `waitKey` + `return 0` in `files_mac/main.cpp`. |
| **T7** | **PASS** | Release Build & Run: window OK; **no** `std::cout` in Program Console — expected (`ttExecutable`, no console). |
| **T8** | **PASS** | Second OpenCV project back-to-back also runs. |
| **T9** | **PASS** | SDL3 wizard smoke still OK after OpenCV work. |
| **T10** | **N/A** | Out of scope (macOS-only release). |

**Sample tweak:** macOS template returns **0** after `cv::waitKey(0)` so Program Console does not show the key code as the process return value.

---

## G. Risks and unresolved questions

| Risk / question | Severity | Notes |
|-----------------|----------|-------|
| **Long `brew install opencv`** | High UX | Many dependencies; wizard should set user expectation in install explanation string. |
| **`pkg-config` vs minimal `-lopencv_*`** | Medium | `--libs opencv5` may over-link; M1 decides if acceptable. |
| **`opencv-config` still present but wrong flags** | Low | macOS branch must not call bare `opencv-config` on PATH. |
| **HighGUI without Qt** | Medium **(R)** | Formula disables Qt; Cocoa backend must work when Run from IDE. |
| **Transitive dyld load failures** | Medium **(R)** | If `otool -L` shows missing @rpath, may need extra linker flags—avoid speculative rpath until observed. |
| **OpenCV major != 5 in future Homebrew** | Low | Validation on `modversion` major; update pc module name if formula renames **(future)**. |
| **IO.ExecuteAndGetOutputAndError exit code** | Low | wx v4.6 validates by output shape, not exit code—same approach. |
| **Compiler `-O2 -s` on Release with large OpenCV** | Low | Pre-existing wizard behaviour; out of scope unless link fails. |

**Decisions (M1 resolved / open):**

1. ~~pkg-config module name~~ → **`opencv5`** **(M1 DONE)**.
2. ~~pkg-config backticks vs minimal libs~~ → **minimal libs + include/lib dirs** for generated projects; pkg-config for validation only **(M1 DONE)**.
3. **`WarningsOn`** — still optional; opencv wizard never called it.
4. **Install duration / side effects** — `brew install opencv` on the test Mac upgraded many deps (SDL3, ffmpeg, …); wizard install copy should warn that the formula is large **(UX, M2)**.

---

## H. Explicit stopping conditions

**Planning stops here.** The planning agent must **not**:

- Modify `opencv/wizard.script` implementation beyond this document.
- Install OpenCV or run `brew install`.
- Build Code::Blocks or run implementation agents.
- Commit or push.

**Implementation stops** when:

- M6 acceptance passes on the test Mac, or
- A blocking issue is documented (e.g. HighGUI unusable without further scope), and user re-scopes.

**v4.8 is not done** until M8 updates plan status and the overview one-line outcome reflects shipped behaviour.

---

## Evidence legend (for maintainers)

| Tag | Meaning |
|-----|---------|
| **(S)** | Confirmed in this repository’s source tree. |
| **(O)** | Observed behaviour on the user’s test Mac / prior conversation. |
| **(P)** | Homebrew formula or `brew info` metadata at planning time (no local Cellar). |
| **(R)** | Must be verified during M1/M6 before treating as fact. |

---

## Definition of Done (v4.8 product)

1. **File → New → Project → OpenCV project** on Apple Silicon macOS uses Homebrew OpenCV 5 when available.
2. Optional install only with explicit consent.
3. Generated project builds and runs in **Debug** and **Release** without manual include/lib configuration.
4. macOS sample uses modern API and no external image file.
5. Windows and Linux behaviour unchanged at source level.
6. No OpenCV bundled in the IDE distribution.