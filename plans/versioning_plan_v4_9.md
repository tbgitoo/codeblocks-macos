# Code::Blocks v4.9 — Qt6 project wizard (Apple Silicon macOS)

**Status: In progress.** **M1** runtime probe **DONE** (2026-12-14). Wizard milestones **M2+** not started. IDE acceptance **not** claimed.

**Guiding question:** what is the smallest coherent change that **retires** the three obsolete Qt wizards on **all** platforms, adds **one** **Qt6 project** entry that **works on Apple Silicon macOS** via Homebrew, and leaves Windows/Linux **without** a non-functional Qt6 menu item?

**Principle:** *A wizard should actually work.*  
`File → New → Project → Qt6 project → Finish → Build → Run` must show a native **Qt Widgets** window without manual SDK or global compiler setup. The shipped sample includes a **`Q_OBJECT`** **`MainWindow`** with **level-2 MOC** wired into the ordinary Code::Blocks build (no CMake/qmake).

**Platform scope:** **v4.9 implementation:** Apple Silicon macOS only. **v4.9 registration:** remove QT4 / QT4 (shared) / QT5 everywhere; register **Qt6** only when `PLATFORM == PLATFORM_MAC`. Windows and Linux Qt6 wizards are **explicitly deferred**.

Upstream baseline: Code::Blocks trunk **r14050** / IDE **25.03**, consistent with sibling version plans. **v4.8** (OpenCV + `MacBrew*`) is the nearest implementation template.

---

## A. Goals and non-goals

### Goals (v4.9)

1. **Remove** from the New Project dialog on **all** platforms: **QT4 project**, **QT4 (shared) project**, **QT5 project**.
2. **Add** **Qt6 project** under **GUI**, registered **only on macOS** (same isolation pattern as **OGRE-Next** in `config.script`).
3. On Apple Silicon macOS: detect/install **`qtbase`** via **`Wizard.MacBrew*`** (explicit consent); validate **Widgets** prefix and a discoverable **`moc`** (see §D); offer **`qttools`** only if probes fail **(R)**.
4. Generated **ordinary C++** project with **project-local** compiler/linker options (no `$(#qt5)` / `$(#qt4)` requirement on macOS).
5. **Sample project tree:** `main.cpp`, `mainwindow.h`, `mainwindow.cpp` with **`MainWindow : QWidget`** and **`Q_OBJECT`**.
6. **Level-2 MOC (fixed scope):** run **`moc` only on `mainwindow.h`**, generate **`moc_mainwindow.cpp`**, compile and link it — **not** automatic discovery of arbitrary `Q_OBJECT` classes.
7. **Debug** and **Release** **Build** and **Run** succeed; **header edits** re-run MOC; **incremental** behaviour as far as existing CB mechanisms allow **(R)**.
8. **Preserve** existing `.cbp` projects from old Qt wizards (no migration, no global profile edits).

### Non-goals

| Excluded | Rationale |
|----------|-----------|
| Windows / Linux Qt6 wizards | Separate future versions; must not appear in UI until they work. |
| `brew install qt` meta-formula | Pulls full Qt6 module set (~38 deps); **prefer `qtbase`**. |
| Qt Designer, Qt Creator, QML/Qt Quick | Out of scope. |
| **Automatic** `Q_OBJECT` discovery across the project | v4.9 wires **one** known header only. |
| **`.ui` / `.qrc` / uic / rcc** | Out of scope. |
| **General** Qt build-system integration in the IDE | No compiler-profile or SDK-wide MOC rules. |
| **qt_helper** plugin + custom Makefile (Qt4 model) | Legacy integration; Qt5-style direct IDE build preferred. |
| **qmake6** / CMake project generation as the primary deliverable | Investigate in M1; adopt only if direct compile is insufficient for v4.9 sample. |
| Bundling Qt6 in CodeBlocks.app / DMG | External Homebrew only. |
| Building Qt from source | Homebrew bottles only. |
| OGRE-style SDK trees, patches, installers | Not applicable. |
| `macbrew` redesign | Reuse unless a proven gap appears. |
| Deleting `qt4/` / `qt4dll/` / `qt5/` source trees in v4.9 | **Unregister** first; physical removal optional later. |
| Changing unrelated wizards | — |

### Compatibility rule

- **Registration** changes in `config.script` affect **all** platforms (remove three entries globally).
- **Qt6 wizard logic** lives under `PLATFORM == PLATFORM_MAC` inside `qt6/wizard.script` (new directory).
- Do **not** modify old `qt4` / `qt5` scripts except if build system requires (prefer **no** edits).

---

## B. Current-state findings (source)

Evidence: **(S)** repository; **(O)** observed on developer Mac during planning probes; **(P)** Homebrew/metadata; **(R)** requires M1 runtime verification.

### B.1 Wizard registration — (S)

```43:45:src/plugins/scriptedwizard/resources/config.script
    RegisterWizard(wizProject,     _T("qt4"),          _("QT4 project"),           _("GUI"));
    RegisterWizard(wizProject,     _T("qt4dll"),       _("QT4 (shared) project"),  _("GUI"));
    RegisterWizard(wizProject,     _T("qt5"),          _("QT5 project"),           _("GUI"));
```

No platform guards: all three appear on **macOS, Windows, and Linux**.

**Platform-guard precedent (OGRE-Next):** (S)

```40:41:src/plugins/scriptedwizard/resources/config.script
    if (PLATFORM == PLATFORM_MAC || PLATFORM == PLATFORM_MSW)
    	RegisterWizard(wizProject, _T("ogre-next"), _("OGRE-Next project"), _("2D/3D Graphics"));
```

### B.2 Packaging — (S)

| Wizard | `resources/Makefile.am` | `configure.ac` | Template dir |
|--------|-------------------------|----------------|--------------|
| qt4 | `qt4` | `…/qt4/Makefile` | `qt4/files/main.cpp`, `logo.png`, `wizard.png`, `wizard.script` |
| qt4dll | `qt4dll` | `…/qt4dll/Makefile` | `qt4dll/files/main.cpp` (reuses `qt4/files` via `GetFilesDir`) |
| qt5 | `qt5` | `…/qt5/Makefile` | `qt5/files/main.cpp`, logos, `wizard.script` |

No `wizard.xrc` in Qt wizards (script-only UI except standard pages).

### B.3 QT5 wizard — (S)

- **Flow:** intro → project path → **manual Qt path** (`$(#qt5)`) → compiler page (`gcc*` only).
- **SetupProject:** long list of **per-module include subdirs** (Qt5-era layout); link `Qt5Core`, `Qt5Gui`, `Qt5Widgets` (or MinGW `libQt5*`).
- **No** `MacBrew`, **no** moc/uic/rcc, **no** `qt_helper`.
- **Sample:** (S) `qt5/files/main.cpp` — `QApplication` + `QPushButton` + `SIGNAL`/`SLOT` connect.

### B.4 QT4 / QT4 (shared) — (S)

- Same manual path page using `$(#qt4)`.
- **SetupProject:** enables **`qt_helper`** extension, **custom makefile** build (`$make -f $makefile`), Qt4 **Core+Gui** only (no Widgets).
- **qt4dll:** same as qt4 but links **QtCore4** / **QtGui4** (shared DLL naming).
- **Sample:** same `main.cpp` pattern as qt5 but targets Qt4 API surface via helper-generated Makefile **(R)** — `qt4/files/` contains only `main.cpp`; build depends on **QtHelper** plugin at run time.

### B.5 QtHelper dependency — (S)

`qt4` / `qt4dll` wizards set `project.AddToExtensions("qt_helper/enabled:value=true")`. **qt5 does not.** v4.9 should **not** enable `qt_helper` unless M1 proves it required for Qt6.

### B.6 Other references — (S)

- IDE project files (`CodeBlocks_*.cbp`) list `qt4/wizard.script` as units (editor convenience only).
- Global vars `$(#qt4)` / `$(#qt5)` may exist in user settings; wizards reference them but v4.9 macOS Qt6 must **not** depend on them.

### B.7 Code::Blocks build facilities relevant to MOC — (S)

| Mechanism | Where | Role for v4.9 MOC |
|-----------|--------|-------------------|
| **Per-file custom build** | `ProjectFile::SetUseCustomBuildCommand` / `SetCustomBuildCommand`; Squirrel bindings **(S)** in `scriptbindings.cpp` | Replace default compile step for **`mainwindow.h`** with an **`moc`** invocation. |
| **Custom build in compile pipeline** | `DirectCommands::GetCompileFileCommand` — if `useCustomBuildCommand`, uses `buildCommand` instead of compiler tool **(S)** | MOC runs when the header is “compiled”. |
| **`generatedFiles` / `AutoGeneratedBy`** | `directcommands.cpp` recurses into `pf->generatedFiles` before parent; `GetTargetCompileCommands` **skips** `AutoGeneratedBy()` units **(S)** | Used by **compiler tools** (`GenFilesHackMap`), **not** exposed to Squirrel — **v4.9 does not use** this path unless a future SDK binding appears. |
| **File compile weights + `COMPILER_WAIT`** | `GetProjectFilesSortedByWeight`, `GetTargetCompileCommands` inserts **`COMPILER_WAIT`** between weight groups **(S)** | **Primary ordering tool:** low weight on `mainwindow.h` (MOC step), higher on `moc_mainwindow.cpp`, then `.cpp` sources. |
| **`IsObjectOutdated`** | `directcommands.cpp` — timestamp source vs object; header include scan **(S)** | Drives **incremental** rebuilds **(R)** for custom-build header and separate `moc_*.cpp` unit. |
| **`TARGET_OBJECT_DIR` macro** | `macrosmanager.cpp` **(S)**; used in IDE `.cbp` pre-build steps | MOC output path **`$(TARGET_OBJECT_DIR)moc_mainwindow.cpp`** separates Debug/Release outputs **(R)**. |
| **Wizard post-setup** | `Wiz::RunProjectWizard` calls `SetupProject` after template files copied **(S)** | `SetupProject` uses `project.GetFileByFilename` + `ProjectFile` mutations (wxWidgets PCH precedent **(S)**). |

**Not available in Squirrel (S):** `ProjectFile::SetAutoGeneratedBy`, adding entries to `generatedFiles`. v4.9 must use **custom build + explicit moc output file + weights**.

---

## C. Analysis of existing Qt wizards (reuse vs retire)

| Component | QT4 / QT4dll | QT5 | v4.9 guidance |
|-----------|--------------|-----|----------------|
| Manual path page | Yes | Yes | **Drop on macOS** (Homebrew flow) |
| `qt_helper` + Makefile | Yes | No | **Do not use** for Qt6 initial sample |
| Include-dir spam | Qt4: minimal; Qt5: huge list | **Avoid** — use **pkg-config** or framework flags **(R)** |
| Sample `main.cpp` | Usable starting point | **Adapt** for Qt6 connect style | 
| Link libraries | Platform-specific names | **Replace** with Qt6 / frameworks |
| Debug `ttConsoleOnly` / Release `ttExecutable` | Qt4/qt5 | **Keep** (matches OpenCV/SDL3) |

**Retirement UX:** Users on Windows/Linux lose Qt wizard menu entries until a future version — **intentional** (obsolete + non-working on modern Qt). Existing projects remain openable.

---

## D. Homebrew `qt` versus `qtbase` — (P) + (O)

Planning-time queries on the test Mac (Homebrew **6.12.1** family):

| Topic | **`qtbase`** | **`qt` (meta-formula)** |
|--------|----------------|-------------------------|
| Role | Core module: **QtCore, QtGui, QtWidgets**, networking, sql, etc. | Pulls **qtbase + ~30** modules (declarative, webengine, multimedia, …) |
| Typical install size | ~62 MB formula (+ deps) **(P)** | Much larger aggregate |
| Widgets app | **Intended** for normal Widgets apps **(P)** | Overkill for v4.9 sample |
| **`brew install` target for wizard** | **`qtbase`** (recommended) | **Not** offered by default |

**Installed layout probe (O)** with `qtbase` present:

| Item | Observation |
|------|----------------|
| Prefix | `/opt/homebrew/opt/qtbase` (`brew --prefix --installed qtbase`) |
| Headers | `include/QtWidgets/QApplication`, module-style includes |
| **pkg-config** | `lib/pkgconfig/Qt6Core.pc`, `Qt6Gui.pc`, `Qt6Widgets.pc` |
| **`pkg-config Qt6Widgets`** | `--modversion` → `6.12.1`; `--cflags` includes `-F/opt/homebrew/lib`, `-I…/include/Qt*`, `-DQT_*_LIB`; `--libs` → `-framework QtWidgets -framework QtGui -framework QtCore` **(O)** |
| **Link form on macOS** | **Frameworks**, not plain `-lQt6Widgets` **(O)** — differs from OpenCV `.dylib` pattern |
| **qmake6** | Present under `qtbase/bin` **(O)** |
| **moc / uic / rcc in `bin/`** | **Not** in `qtbase/bin` on test Mac **(O)** |
| **`moc` under libexec** | **`…/share/qt/libexec/moc`** inside **qtbase** Cellar — runs as **moc 6.12.1** **(O)** |
| **`qttools` formula** | Separate install; may add **`bin/moc`** and other dev tools **(P)** — **`brew info qttools`** lists extra deps (e.g. **qtdeclarative**) **(P)** |

**Libraries vs tools:**

| Need | Homebrew formula | Notes |
|------|------------------|--------|
| **Qt6Core/Gui/Widgets** link + headers | **`qtbase`** | Wizard **`MacBrewFormula("qtbase")`** + install offer. |
| **`moc` executable** | **`qtbase`** (typical) **(O)** | Probe order in **M1:** `<qtbase-prefix>/share/qt/libexec/moc` → `<qttools-prefix>/bin/moc` if installed → `PATH` **(R)**. Do **not** treat “missing from `qtbase/bin`” as “moc unavailable”. |
| **Fallback dev tools** | **`qttools`** **(P)** | Second install offer **only** when all probes fail **(R)**; not default. |

**Conclusion (planning):** v4.9 requires **`qtbase` + absolute path to `moc`**. On Homebrew Apple Silicon, **`moc` is expected from `qtbase`’s `share/qt/libexec/`** **(O)** without **`qttools`**. Reserve **`qttools`** for corrupt/missing libexec or documented alternate layouts **(R)**. Do **not** offer meta-**`qt`** by default.

**C++ standard (P):** Qt6 requires **C++17** minimum; generated projects should set **`-std=c++17`** project-wide.

**Runtime (verified M1):** Debug binary from IDE-style build loads Qt frameworks via absolute Homebrew install names; no extra **`DYLD_*`** / **`QT_PLUGIN_PATH`** required for the probe app **(R)** — full GUI **Run** from IDE remains **M8**.

#### D.1 M1 measured results (test Mac, Apple Silicon, 2026-12-14)

| Item | Result |
|------|--------|
| `brew --prefix --installed qtbase` | `/opt/homebrew/opt/qtbase` |
| Formula version | **6.12.1** (`pkg-config --modversion Qt6Widgets`) |
| `pkg-config` executable | `/opt/homebrew/bin/pkg-config` (brew `bin` sibling) |
| `pkg-config --cflags Qt6Widgets` | `-F/opt/homebrew/lib` + `-I…/include/Qt{Widgets,Gui,Core}` + `-I…/lib/Qt*.framework` + `-DQT_*_LIB` + `-I…/share/qt/mkspecs/macx-clang` |
| `pkg-config --libs Qt6Widgets` | `-F/opt/homebrew/lib -framework QtWidgets -framework QtGui -framework QtCore` |
| **`Qt6MacMoc` (primary)** | **`/opt/homebrew/opt/qtbase/share/qt/libexec/moc`** (`moc 6.12.1`) |
| `$(brew --prefix qttools)/bin/moc` | **Absent** (`qttools` not installed) **(O)** |
| `PATH` `moc` | **Absent** **(O)** |
| Header check | `include/QtWidgets/QApplication` present |
| `Qt6Widgets.pc` | `lib/pkgconfig/Qt6Widgets.pc` present |

**`moc` command line (CLI + CB, confirmed):**

```text
<Qt6MacMoc> $(pkg-config --cflags Qt6Widgets) -I"<project-dir>/" \
  -o "<project-dir>/moc_mainwindow.cpp" "<project-dir>/mainwindow.h"
```

(Probe used frozen `-F/-I/-D` flags equivalent to pkg-config output; **`-I$(PROJECT_DIR)`** needed so `"mainwindow.h"` resolves when moc runs with a cwd under `obj/`.)

**CLI three-file + MOC build:** **PASS** — `plans/qt6_m1_probe/build_cli.sh` → `_cli_out/qt6_m1_cli` links and launches **(O)**.

**Code::Blocks hand `.cbp` probe:** `plans/qt6_m1_probe/qt6_m1.cbp` (documents §E.6 shape). Batch **`--build` / `--rebuild`** via `/Applications/CodeBlocks.app`.

| Topic | Observation **(R)** |
|-------|---------------------|
| **GNU GCC** compiler id (`supportsPCH=true`) | Per-file **custom build** on `mainwindow.h` runs **`moc`**; **Debug** and **Release** link **PASS** after second pass (see below). |
| **LLVM Clang** compiler id (default macOS profile) | **`supportsPCH` false** → `GetCompileFileCommand` **does not run custom build on `.h` units** **(S)** — **`moc` never invoked**; link fails without meta-object. **M7 must not rely on header custom build with Clang unless profile differs or mechanism changes.** |
| **Cold start / missing `moc_*.cpp`** | If `moc_mainwindow.cpp` is absent, `IsObjectOutdated` **skips** the unit (**return false** when source timestamp unreadable) **(S)** while link still expects `moc_mainwindow.o`. **Mitigation for M7:** ship template **empty** `moc_mainwindow.cpp`, and/or document **second Build** after first-time generation. |
| **Incrementality (T13)** | With GCC + header custom build, **`moc` re-ran on every consecutive `--build` with no edits** in probe — header step treated outdated (PCH-style object path vs custom output). Treat **T13** as **LIMITATION** unless M7 adopts timestamped **pre-build** script. |
| **Header edit (T12)** | After `touch mainwindow.h`, **`moc` re-ran** — **PASS** **(O)**. |
| **Spaces in path (T14)** | Copy under `plans/qt6_m1_probe/with spaces/` — **`moc` + compile + link PASS** **(O)**. |
| **Linker frameworks** | Use **`-framework QtWidgets`** as **one** linker option each (not split tokens). |
| **`TARGET_OBJECT_DIR` unit path** | Unit `obj/Debug/moc_mainwindow.cpp` **duplicates** object dir → `obj/Debug/obj/Debug/*.o` **(O)**; prefer root-level generated name or macro path in **M7**. |

**Dyld (Debug `bin/Debug/qt6_m1`):** `otool -L` → `@rpath`-less absolute **`/opt/homebrew/opt/qtbase/lib/Qt*.framework/...`** entries.

---

## E. Proposed architecture

### E.1 Wizard registration and retirement

**`config.script` (all platforms):**

1. **Remove** the three `RegisterWizard` lines for `qt4`, `qt4dll`, `qt5`.
2. **Add** (macOS only):

```squirrel
if (PLATFORM == PLATFORM_MAC)
    RegisterWizard(wizProject, _T("qt6"), _("Qt6 project"), _("GUI"));
```

**Repository retention (recommended):** Keep `qt4/`, `qt4dll/`, `qt5/` directories and Autotools entries **unchanged** so history and manual template paths remain; only **unregister**. Optional later cleanup: remove from `Makefile.am` / `configure.ac` to shrink installs (not v4.9).

**New tree:** `src/plugins/scriptedwizard/resources/qt6/` mirroring `opencv/` / `sdl3/` (`wizard.script`, `Makefile.am`, `files/main.cpp`, `files/mainwindow.h`, `files/mainwindow.cpp`, icons).

### E.2 macOS Homebrew flow (reuse v4.8 / SDL3)

- Globals: `Qt6MacPrefix`, `Qt6MacMoc`, `Qt6MacPkgConfig`, `Qt6MacPkgConfigPath`, brew report fields.
- `BeginWizard`: optional `Qt6MacDiag` page when `Qt6MacBlockReason()` non-empty.
- `Wizard.MacBrewFormula("qtbase")` — formula token **`qtbase`**, not `qt`.
- **`Qt6MacResolveMoc(prefix)`** after `qtbase` accepted: set **`Qt6MacMoc`** from §D probe order; if missing → optional **`MacBrewInstall("qttools", …)`** (separate consent) then re-probe **(R)**.
- `OnLeave_Qt6MacDiag` / `Qt6MacOfferInstall` / `MacBrewInstall` for **`qtbase`** (required) and **`qttools`** (fallback only).
- `OnLeave_CompilerPage` → `Qt6MacAllowForward()` (blocks until **qtbase + `Qt6MacMoc`** usable).
- Install copy: **`qtbase`** covers libraries **and** (typically) **`moc` in libexec**; mention **`qttools`** only when fallback is needed.

### E.3 Prefix validation — (proposed, M1 confirms)

After `brew --prefix --installed qtbase`:

| Check | Purpose |
|-------|---------|
| `include/QtWidgets/QApplication` | Widgets headers |
| `lib/pkgconfig/Qt6Widgets.pc` | pkg-config module |
| `pkg-config --modversion Qt6Widgets` | major **6** |
| `pkg-config --cflags` / `--libs Qt6Widgets` | executable probe via `IO.ExecuteAndGetOutputAndError` |

Reject prefix if any fail (incomplete/corrupt keg).

### E.4 Compiler and linker configuration — (proposed default)

**Preferred (pending M1):** project-local **backtick** options with absolute **`pkg-config`** and `PKG_CONFIG_PATH=<prefix>/lib/pkgconfig`:

- `project.AddCompilerOption("`env PKG_CONFIG_PATH=… \"/opt/homebrew/bin/pkg-config\" --cflags Qt6Widgets`")`
- `project.AddLinkerOption("`env PKG_CONFIG_PATH=… \"…/pkg-config\" --libs Qt6Widgets`")`
- `project.AddCompilerOption("-std=c++17")`

**Rationale:** Homebrew Qt6 on macOS exposes **framework** flags through pkg-config **(O)**; manual `-lQt6Widgets` is a poor match. This differs from OpenCV v4.8 (minimal `.dylib` list) but matches **gtk/raylib** pkg-config wizard patterns **(S)**.

**Fallback (R):** If Code::Blocks backtick expansion mishandles `-F` / `-framework`, split into explicit `AddCompilerOption` / linker options recorded from a one-time probe in the wizard (wx-style validation).

**Do not** use bare `pkg-config` on PATH without `PKG_CONFIG_PATH` when validating an alternate prefix.

**Compiler page:** use `AddCompilerPage(..., _T("*"), …)` not `gcc*` only (Apple Clang profiles on macOS).

### E.5 Sample application (three-file + MOC)

| File | Role |
|------|------|
| **`main.cpp`** | `QApplication`, instantiate **`MainWindow`**, `show()`, `exec()`. |
| **`mainwindow.h`** | `class MainWindow : public QWidget { Q_OBJECT … }` — **the only MOC input**. |
| **`mainwindow.cpp`** | Constructor builds **`QPushButton`** (“Quit”), pointer-to-member **`connect`** to `QApplication::quit`. |

No `.ui`, `.qrc`, or Designer files. **`Q_OBJECT` only on `MainWindow`** — demonstrates the same pattern users copy for one extra class; **not** a project-wide meta-object scanner.

### E.6 Level-2 MOC build wiring (proposed default) — (S) + (R)

**Scope:** **`mainwindow.h` only.** Wizard `SetupProject` configures:

1. **`mainwindow.h` project file**
   - `compile = true`, `link = false`
   - **`weight`** lowest in project (e.g. **10**)
   - **`SetUseCustomBuildCommand(compilerId, true)`**
   - **`SetCustomBuildCommand`** runs absolute **`Qt6MacMoc`** with output and includes, e.g. conceptually:

```text
"<moc>" <moc-include-flags> -o "$(TARGET_OBJECT_DIR)moc_mainwindow.cpp" "$(PROJECT_DIR)mainwindow.h"
```

   - Include flags for `moc`: reuse probed **`pkg-config --cflags Qt6Widgets`** fragments and/or `-I$(PROJECT_DIR)` **(R)** M1 tunes exact command.
   - Quote paths; assume **`GenerateCommandLine`** / macro expansion handles spaces **(R)** (test **T15**).

2. **`moc_mainwindow.cpp` project file**
   - Added in `SetupProject` via `project.AddFile` (or ensured present) with filename **`$(TARGET_OBJECT_DIR)moc_mainwindow.cpp`** **(R)** — if macro paths are rejected, fallback to per-target relative paths under default object dirs set by wizard targets.
   - `compile = true`, `link = true`, **`weight`** **20** (after header group → **`COMPILER_WAIT`** **(S)**).

3. **`main.cpp` / `mainwindow.cpp`**
   - Normal compile, **`weight`** **50**.

4. **No** `qt_helper`, **no** custom makefile, **no** target-wide `AddCommandsBeforeBuild` that always runs `moc` (avoids unconditional regeneration **(R)**).

**Incrementality (honest):** Code::Blocks uses **`IsObjectOutdated`** per compile unit **(S)**. Whether that **always** re-runs `moc` when only `mainwindow.h` changes, and **skips** `moc` when nothing changed, is **(R)** — validate in **M1** and acceptance **T13/T14**. If custom-build headers do not compare against **moc output** timestamps, document **limitation** and smallest fallback (e.g. accept extra `moc` runs, or add target pre-build only as last resort).

**Clean / Rebuild (R):** Verify **Clean** / **Rebuild** removes or regenerates `moc_*.cpp` and objects (**T11**, **T18**). Wizard may document manual deletion of `obj/**/moc_*.cpp` if **Clean** leaves generated sources.

**Missing `moc`:** `Qt6MacBlockReason` when no probe succeeds; optional **`qttools`** offer (**T17**).

### E.7 Generated project shape (illustrative, not final XML) — (R)

Ordinary **C++** `.cbp` (no custom makefile). After `SetupProject`, expect roughly:

| Unit | compile | link | weight | Notes |
|------|---------|------|--------|--------|
| `mainwindow.h` | yes | no | **10** | Per-compiler **custom build** = **`moc`** → `$(TARGET_OBJECT_DIR)moc_mainwindow.cpp` |
| `$(TARGET_OBJECT_DIR)moc_mainwindow.cpp` | yes | yes | **20** | Generated; path separates Debug/Release **(R)** |
| `mainwindow.cpp` | yes | yes | **50** | Normal |
| `main.cpp` | yes | yes | **50** | Normal |

Template **`files/*.cbp`** may seed units; **`SetupProject`** must attach custom build + weights (wx PCH pattern: mutate `ProjectFile` after add **(S)**).

### E.8 Platform isolation

```text
config.script
  - unregister qt4, qt4dll, qt5 (all platforms)
  + register qt6 iff PLATFORM_MAC

qt6/wizard.script
  - entire MacBrew + SetupProject mac paths under PLATFORM_MAC
  - (no non-Mac branches in v4.9 — wizard not registered elsewhere)
```

---

## F. Implementation milestones

### M1 — Homebrew Qt6 + MOC + CLI build probe — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Confirm **qtbase** layout; **`moc` probe order** (libexec, qttools, PATH); **CLI** `moc mainwindow.h` → compile **moc_*.cpp** + three-file app + framework link; note **incremental** behaviour in a **minimal hand-crafted `.cbp`** mirroring §E.6 **(R)**. |
| **Files** | Probe artifacts under `plans/qt6_m1_probe/`; results in **§D.1** / **§F.1**. |
| **Dependencies** | `qtbase` **6.12.1** already on test Mac; **`qttools`** not required. |
| **Acceptance** | **§D.1** filled; CLI **PASS**; CB notes for Clang vs GCC, cold start, T13 limitation. |
| **Boundary** | No wizard code. |

#### F.1 M1 locked decisions (for M3–M7)

1. **`Qt6MacMoc`:** `<qtbase-prefix>/share/qt/libexec/moc` (absolute string in generated custom build / probes).
2. **`qttools`:** **fallback only**; not needed when libexec **`moc`** exists **(O)**.
3. **Validation:** same file checks as §E.3; use `dirname(brew)/pkg-config` + `PKG_CONFIG_PATH=<prefix>/lib/pkgconfig` (mirror OpenCV M1).
4. **`moc` flags:** pkg-config **`--cflags Qt6Widgets`** (or equivalent frozen flags) **plus** **`-I<prefix>/…`** or **`-I$(PROJECT_DIR)`** for the sample header.
5. **Link (M5):** prefer pkg-config **`--libs Qt6Widgets`** (frameworks) **(O)**; linker options **one `-framework Name` per line**.
6. **MOC wiring (M7):** §E.6 custom build on **`mainwindow.h`** is **insufficient alone** for default **LLVM Clang** (**`supportsPCH` false** **(S)**). Choose before M7: **(a)** target **pre-build** `moc` with shell timestamp compare, **(b)** document/require **GNU GCC**, **(c)** other **(S)**-backed hook — probe **PASS** only with **GCC** compiler id.
7. **Generated `moc_mainwindow.cpp`:** ship **empty placeholder** in template and/or accept **two-step** first build; avoid `obj/Debug/` **relative unit paths** that nest under `object_output`.
8. **Incrementality:** do **not** claim **T13 PASS** with header-only custom build; **moc** may run every build **(O)**.

### M2 — Registration + `qt6` skeleton

| Field | Content |
|-------|---------|
| **Purpose** | `config.script` retirement + macOS-only Qt6 register; add `qt6/` with `Makefile.am`, icons, stub `wizard.script`, `configure.ac` + `resources/Makefile.am` entries. |
| **Files** | `config.script`, `qt6/*`, `resources/Makefile.am`, `configure.ac` |
| **Dependencies** | None. |
| **Acceptance** | macOS: only **Qt6** in GUI list; Win/Linux: **no** Qt entries; project builds in tree. |
| **Boundary** | SetupProject may stub. |

### M3 — macOS Homebrew scaffolding

| Field | Content |
|-------|---------|
| **Purpose** | Diag page, install offer, `OnLeave_CompilerPage` gate (copy SDL3/OpenCV structure). |
| **Files** | `qt6/wizard.script` |
| **Dependencies** | M2. |
| **Acceptance** | Missing `qtbase` → diag + install; **`Qt6MacBlockReason`** when **`moc`** not resolved; decline → no project. |
| **Boundary** | No link/MOC wiring yet. |

### M4 — Prefix validation + pkg-config probes

| Field | Content |
|-------|---------|
| **Purpose** | `Qt6MacPrefixDecision`, **`Qt6MacResolveMoc`**, resolve `pkg-config` beside `brew`, validate `Qt6Widgets`. |
| **Files** | `qt6/wizard.script` |
| **Dependencies** | M1. |
| **Acceptance** | Good keg accepted; empty/wrong tree rejected. |
| **Boundary** | MSW/Linux N/A. |

### M5 — `SetupProject` flags

| Field | Content |
|-------|---------|
| **Purpose** | Emit pkg-config backtick cflags/libs + `-std=c++17`; Debug/Release target types. |
| **Files** | `qt6/wizard.script` |
| **Dependencies** | M4. |
| **Acceptance** | `.cbp` has project-local Qt6 flags only. |
| **Boundary** | No global vars. |

### M6 — Sample templates + packaging

| Field | Content |
|-------|---------|
| **Purpose** | `main.cpp`, `mainwindow.h` (`Q_OBJECT`), `mainwindow.cpp`; install via `Makefile.am`; base `.cbp` lists four compile units (header + two sources; MOC output added in M7). |
| **Files** | `qt6/files/*`, `qt6/Makefile.am` |
| **Dependencies** | M1 sample draft. |
| **Acceptance** | Templates match §E.5; no manual MOC steps in user docs yet. |
| **Boundary** | `SetupProject` MOC wiring optional stub. |

### M7 — `SetupProject`: link flags + level-2 MOC

| Field | Content |
|-------|---------|
| **Purpose** | pkg-config cflags/libs + C++17; **`mainwindow.h`** custom build with **`Qt6MacMoc`**; weights; add **`moc_mainwindow.cpp`** under **`TARGET_OBJECT_DIR`** **(R)**. |
| **Files** | `qt6/wizard.script` |
| **Dependencies** | M4–M6, M1 ordering/incremental notes. |
| **Acceptance** | Fresh generated `.cbp` builds Debug/Release without hand-edits. |
| **Boundary** | Single-header MOC only. |

### M8 — macOS acceptance (manual)

| Field | Content |
|-------|---------|
| **Purpose** | Section **G** tests on test Mac (including MOC matrix). |
| **Files** | This plan §G results table. |
| **Dependencies** | M2–M7. |
| **Acceptance** | **G** PASS criteria met; **(R)** items documented if FAIL/limitation. |
| **Boundary** | No Win/Linux Qt runtime. |

### M9 — Regression + plan closure

| Field | Content |
|-------|---------|
| **Purpose** | One other `MacBrew` wizard smoke; mark plan **COMPLETE**; update `versioning_plan.md`. |
| **Files** | Plans only. |
| **Dependencies** | M8. |

---

## G. Manual acceptance tests

### G.1 Homebrew / wizard gate

| ID | Scenario | Expected |
|----|----------|----------|
| **T1** | `qtbase` absent | Diag page; no project until resolved |
| **T2** | User declines install | No `.cbp` |
| **T3** | Install `qtbase` after consent | Wizard completes; **`moc`** resolved (libexec **(O)** or fallback) |
| **T4** | `qtbase` already installed | No install prompt (or qttools-only prompt if moc missing **(R)**) |
| **T5** | Incomplete prefix | Clear error; no broken `.cbp` **(optional)** |
| **T8** | Two projects in a row | Both work |
| **T9** | New Project list on macOS | **Qt6** present; **QT4/QT5 absent** |
| **T10** | New Project on Windows/Linux | **No** Qt wizard entries |

### G.2 MOC build matrix (required)

| ID | Scenario | Expected |
|----|----------|----------|
| **T6** | **Fresh Debug** Build & Run | Window shows; Quit works; link includes meta-object code **(no undefined `_vtable` / `staticMetaObject` errors)** |
| **T7** | **Fresh Release** Build & Run | Same as T6 (**`ttExecutable`** console quietness OK) |
| **T11** | **Clean**, then **Rebuild** | Missing `moc_*.cpp` / objects regenerated; build succeeds **(R)** exact Clean behaviour |
| **T12** | Edit **`mainwindow.h`** (e.g. slot comment), Build | **`moc` re-runs**; app still runs **(R)** |
| **T13** | **Repeated Build** with no changes | Build succeeds; **no unnecessary full re-moc** if CB supports it **(R)** — else document observed behaviour |
| **T14** | Project path with **spaces** | MOC command and compile succeed (quoted absolute **`moc`** + macros) |
| **T17** | **`moc` not found** (simulate bad probe / remove libexec **(R)**) | Wizard blocks with clear message; optional **`qttools`** path documented |
| **T18** | **Clean** / delete objects | Generated **`moc_*.cpp`** and **`moc_*.o`** under object dirs removed or safely recreated on next build **(R)** |

### G.3 Regression

| ID | Scenario | Expected |
|----|----------|----------|
| **T15** | OpenCV / SDL3 / wx smoke | Unrelated wizard still creates/builds |
| **T16** | Open old Qt4/Qt5 `.cbp` | Still opens/builds if user SDK intact **(spot-check)** |

---

## H. Risks and unresolved questions

| Risk / question | Severity | Notes |
|-----------------|----------|-------|
| **Framework link via backticks** | Medium **(R)** | M1 CB probe used explicit flags; backtick expansion still **M5**. |
| **`moc` include flags** | Low **(O)** | M1: pkg-config cflags + `-I$(PROJECT_DIR)` sufficient for sample. |
| **Clang + header custom build** | **High** **(S)+(O)** | Default **LLVM Clang** skips `.h` custom build; **M7** must address (**§F.1** item 6). |
| **Custom-build incrementality** | Medium **(O)** | **T13 LIMITATION:** `moc` may run every build with GCC header custom build; **T12** passes on header edit. |
| **Missing `moc_*.cpp` on first build** | Medium **(S)+(O)** | `IsObjectOutdated` skips absent sources; placeholder file or second **Build** (**§F.1** item 7). |
| **`TARGET_OBJECT_DIR` in `AddFile` paths** | Medium **(O)** | Nested `obj/Debug/obj/Debug` when unit path includes `obj/Debug/`; use macro or basename (**§D.1**). |
| **`Clean` vs generated `.cpp` in tree** | Medium **(R)** | **T11/T18** — still IDE acceptance. |
| **`qttools` fallback** | Low **(O)** | Not needed on M1 Mac; libexec **`moc`** sufficient. |
| **Second `Q_OBJECT` class** | Low UX | User copies §E.6 pattern manually; no scanner. |
| **Qt5 `gcc*` compiler filter** | Low | Qt6 should use `*` on macOS. |
| **Win/Linux lose Qt wizards** | Product | Intended; release notes. |
| **Qt6 cocoa platform plugins** | Low **(O)** | M1 CLI/background launch OK; full IDE **Run** still **M8**. |
| **Formula / Qt 6.x bump** | Low | Validate major **6** via pkg-config; **`moc` path** under new Cellar **(R)**. |

**Open after M1 (for M5–M7):**

1. **pkg-config backticks** in `.cbp` vs frozen flags from wizard probe.
2. **M7 MOC mechanism** resolving Clang **`supportsPCH`** (**§F.1** item 6).
3. Keep **old qt4/qt5 dirs** in install tarball vs strip later.

---

## I. Explicit stopping conditions

**Planning stops after this document and overview update.** Do **not** implement, install `qtbase`, build IDE, unregister wizards, or commit until authorized.

**Implementation complete** when **M8** passes on the test Mac (documented **(R)** reservations acceptable where tests record limitation, not silent failure).

---

## J. Definition of Done (v4.9)

1. **Registration:** QT4 / QT4 (shared) / QT5 **removed** globally; **Qt6** registered **macOS only**.
2. **Homebrew:** Wizard installs/validates **`qtbase`**; resolves **`moc`** (documented probe); **`qttools`** only on documented fallback.
3. **Generated project:** `main.cpp`, `mainwindow.h`, `mainwindow.cpp`; **project-local** Qt6 flags (no `$(#qt5)`); **level-2 MOC** on **`mainwindow.h` only**.
4. **Build:** Debug and Release **Build** + **Run** pass (**T6**, **T7**).
5. **MOC lifecycle:** **T11–T14**, **T17–T18** executed; results recorded in §G (PASS / FAIL / limitation).
6. **Spaces path:** **T14** PASS or documented workaround.
7. **Regression:** **T15–T16**; sibling **MacBrew** wizard smoke (**M9**).
8. **Plans:** `versioning_plan_v4_9.md` marked **COMPLETE** with acceptance table; `versioning_plan.md` index updated.

---

## Evidence legend

| Tag | Meaning |
|-----|---------|
| **(S)** | Repository source inspected for this plan. |
| **(O)** | Observed on planning machine (Homebrew probes). |
| **(P)** | Package/formula documentation or `brew info`. |
| **(R)** | Must be verified in M1/M7 before treating as fact. |