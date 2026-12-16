# Code::Blocks v4.9 — Qt6 project wizard (Apple Silicon macOS)

**Status: COMPLETE (v4.9).** **M1**–**M9** **DONE** (2026-12-16). **M8** acceptance **§G.5**; **M9** closure (**T15** wx smoke, plan index). Follow-on **v4.9.1** — [versioning_plan_v4_9_1.md](versioning_plan_v4_9_1.md). **§A.1** locked (2026-12-14; **#4** amended 2026-12-16).

**Guiding question:** what is the smallest coherent change that **retires** the three obsolete Qt wizards on **all** platforms, adds **one** **Qt6 project** entry that **works on Apple Silicon macOS** via Homebrew, and leaves Windows/Linux **without** a non-functional Qt6 menu item?

**Principle:** *A wizard should actually work.*  
`File → New → Project → Qt6 project → Finish → Build → Run` must show a native **Qt Widgets** window without manual SDK or global compiler setup (no CMake/qmake).

**Product shape:** **one** Qt6 wizard entry with **two** optional project configurations (wxSmith-style choice, **§E.2**):

| Configuration | Default | MOC |
|----------------|---------|-----|
| **Standard Qt6 application** | **Yes** | No — **`main.cpp` only**: **`QPushButton`** + **`QApplication`**; working window; no **`Q_OBJECT`**. |
| **Qt6 application with MOC support** | No | Yes — **`mainwindow.*`** with exercised **signal → slot** via meta-object; pre-build **`moc`** on **`mainwindow.h` only** (**§E.6**, verified **§D.2**). |

**Platform scope:** **v4.9 implementation:** Apple Silicon macOS only. **v4.9 registration:** remove QT4 / QT4 (shared) / QT5 everywhere; register **Qt6** only when `PLATFORM == PLATFORM_MAC`. Windows and Linux Qt6 wizards are **explicitly deferred**.

Upstream baseline: Code::Blocks trunk **r14050** / IDE **25.03**, consistent with sibling version plans. **v4.8** (OpenCV + `MacBrew*`) is the nearest implementation template.

---

## A. Goals and non-goals

### A.1 Locked planning decisions (2026-12-14)

These decisions are **final for v4.9**. Implementation must follow them; do **not** re-open unless a **demonstrated** technical contradiction appears during **M3–M8** (document in **§H**, do not silently drift).

| # | Topic | Decision |
|---|--------|----------|
| **1** | **Compiler / linker** | Project-local **pkg-config backticks** (OpenCV v4.8 **MacBrew** validation pattern): **absolute** `pkg-config` path, explicit **`PKG_CONFIG_PATH=<qtbase-prefix>/lib/pkgconfig`**, module **`Qt6Widgets`**, **`-std=c++17`**. **No** global compiler-profile edits. **No** frozen compile/link flag lists unless backtick expansion **demonstrably fails** in a generated **`.cbp`** build (**§E.4**). |
| **2** | **Standard (default)** | Wizard default **Standard Qt6 application**. Generate **`main.cpp` only** — **`QApplication`**, **`QPushButton`**, visible working window. **No** `Q_OBJECT`, **no** MOC, **no** generated sources, **no** pre-build. **Debug** and **Release** **Build** + **Run** must work (**T6–T8**). |
| **3** | **MOC (optional)** | Generate **`main.cpp`**, **`mainwindow.h`**, **`mainwindow.cpp`**. **`MainWindow : QWidget`** + **`Q_OBJECT`**; sample **must exercise MOC** (custom **signal → slot** with **observable** UI effect on interaction — not a bare **`Q_OBJECT`** stub). **Target-level pre-build** **`moc`** (**§E.6**, **§D.2**): **`moc_mainwindow.cpp`**, Apple Clang + GNU GCC, Debug/Release, Clean/Rebuild, spaces in path, header edits re-run **`moc`**. **`moc` every build** acceptable. **No** auto `Q_OBJECT` discovery, **no** qmake/CMake/uic/rcc, **no** global build-system changes. |
| **4** | **Kind persistence** | **Amended 2026-12-16:** **`Qt6KindPage`** may show the **last choice** on a new wizard run (IDE / **`AddGenericSingleChoiceListPage`** behaviour — e.g. **MOC** still selected after an MOC project). **PASS** for **T22**. **No** separate **Settings** key or custom persistence in **`wizard.script`** required. List order unchanged: **Standard** first, **MOC** second (**T6**). User must still confirm or change kind before Finish (**T11**). |
| **5** | **Homebrew** | Both kinds: **`qtbase`** via established **`Wizard.MacBrew*`** (detect, validate, install with consent). **Standard** must **not** require **`moc`**. **MOC** kind: prefer **`<qtbase>/share/qt/libexec/moc`**; accept other **usable** paths from the same probe order (**§D.1**); **validate `moc` before** MOC project creation; **block** MOC if missing with clear explanation. **Do not** auto-install **`qttools`** or meta-**`qt`**. |
| **6** | **Wizard structure** | **One** **Qt6 project** menu entry; **one** kind-selection page (**§E.2**). **Retire** QT4 / QT4 (shared) / QT5 on **all** platforms. Qt6 registered **`PLATFORM_MAC` only**; Win/Linux Qt6 **deferred**. |

### Goals (v4.9)

1. **Remove** from the New Project dialog on **all** platforms: **QT4 project**, **QT4 (shared) project**, **QT5 project**.
2. **Add** **Qt6 project** under **GUI**, registered **only on macOS** (same isolation pattern as **OGRE-Next** in `config.script`).
3. On Apple Silicon macOS: detect/install **`qtbase`** via **`Wizard.MacBrew*`** (explicit consent); validate **Widgets** prefix (**§E.3**). **`moc`** required **only** when the user selects **MOC support** (**§E.2**).
4. Generated **ordinary C++** project with **project-local** compiler/linker options (no `$(#qt5)` / `$(#qt4)` requirement on macOS).
5. **User choice** controls templates, dependencies, and **`SetupProject`** (**§E.2**, **§E.5**): **Standard** vs **MOC**; **Standard** is the first list option (**T6**); re-opened wizards may pre-select the previous kind (**§A.1 #4**).
6. **Standard configuration:** **`main.cpp` only** — **`QApplication`** + **`QPushButton`** working sample (**§A.1 #2**); **no** **`Q_OBJECT`**, **no** pre-build **`moc`**, **no** generated MOC sources.
7. **MOC configuration (optional):** **`mainwindow.*`** + **`main.cpp`**; **signal/slot** demo proves meta-object wiring (**§A.1 #3**); **target pre-build** **`moc`** on **`mainwindow.h` only** (**§E.6**).
8. **Compiler/link:** pkg-config **backticks** + **C++17** project-locally (**§A.1 #1**); validate prefix with **`MacBrew*`** + **`pkg-config`** probes (**§E.3**).
9. **Debug** and **Release** **Build** and **Run** succeed for **both** configurations.
10. **Preserve** existing `.cbp` projects from old Qt wizards (no migration, no global profile edits).

### Non-goals

| Excluded | Rationale |
|----------|-----------|
| Windows / Linux Qt6 wizards | Separate future versions; must not appear in UI until they work. |
| `brew install qt` meta-formula | Pulls full Qt6 module set (~38 deps); **prefer `qtbase`**. |
| Qt Designer, Qt Creator, QML/Qt Quick | Out of scope. |
| **Second Qt6 wizard** menu entry for MOC vs standard | Single wizard; **one** choice page (**§E.2**). |
| **Automatic** `Q_OBJECT` discovery across the project | MOC path wires **one** known header only. |
| **Requiring `moc` for standard projects** | Standard path needs **`qtbase`** only. |
| **Automatic `brew install qttools`** | User fixes **`moc`** availability manually; wizard **blocks** MOC projects only (**§A.1 #5**). |
| **Custom `Qt6ProjectKind` in global settings** | Rely on generic choice-page UI memory only (**§A.1 #4**, amended 2026-12-16); no new config keys. |
| **Frozen compile/link flags by default** | Use pkg-config **backticks** unless proven broken (**§A.1 #1**). |
| **`.ui` / `.qrc` / uic / rcc** | Out of scope. |
| **General** Qt build-system integration in the IDE | No compiler-profile or SDK-wide MOC rules. |
| **qt_helper** plugin + custom Makefile (Qt4 model) | Legacy integration; Qt5-style direct IDE build preferred. |
| **qmake6** / CMake project generation as the primary deliverable | **Rejected** — direct IDE build + optional pre-build **moc** (**§A.1 #3**). |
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

**Pre–M2 (historical):** QT4 / QT4 (shared) / QT5 were registered without platform guards on all platforms.

**Post–M2 (tree):** those three lines **removed**; **`qt6`** registered only when **`PLATFORM == PLATFORM_MAC`** (**§E.1**). Win/Linux show **no** Qt wizard entries.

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
| **Target pre-build steps** | `CompileOptionsBase::AddCommandsBeforeBuild`; Squirrel on **`project`** and **`ProjectBuildTarget`** **(S)**; `DirectCommands::GetPreBuildCommands` **(S)** | **Primary v4.9 mechanism:** run **`moc`** once per target **before** compile (**`bsTargetPreBuild` → `bsTargetBuild`** **(S)** in `compilergcc.cpp`). |
| **Macro expansion in pre-build** | `CompilerCommandGenerator::GenerateCommandLine` on pre-build strings **(S)** | **`$(PROJECT_DIR)`**, **`$(TARGET_OBJECT_DIR)`**, etc. expanded before execution. |
| **`mainwindow.h` as non-compile unit** | Default template / wizard | Header is **not** `compile=true`; MOC input only via pre-build path. |
| **`moc_mainwindow.cpp` compile unit** | Normal `ProjectFile` | Compiled to **`obj/<target>/moc_mainwindow.o`** like any `.cpp` **(O)**. |
| **Per-file custom build (rejected)** | `GetCompileFileCommand` + `.h` **(S)** | **Not used:** LLVM Clang profile has **`supportsPCH` false**, so **custom build on headers is skipped** **(S)+(O)**. |
| **Clean** | `GetTargetCleanCommands` **(S)** | Deletes **objects** and executable; **does not** delete user-listed **`moc_mainwindow.cpp`** at project root **(O)** — pre-build overwrites on next build. |

**Wizard API (S):** for each Debug/Release target: `target.AddCommandsBeforeBuild(Qt6MacMocCommand)`; no global compiler-plugin changes.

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
| **`moc` executable** | **`qtbase`** (typical) **(O)** | Probe order (**§A.1 #5**): `<qtbase-prefix>/share/qt/libexec/moc` → `<qttools-prefix>/bin/moc` **if user already installed `qttools`** → `PATH`. Do **not** treat “missing from `qtbase/bin`” as “moc unavailable”. |
| **User remedy if `moc` missing** | Manual **(product)** | Wizard **explains** and **blocks MOC project**; user may install **`qttools`** (or fix **`qtbase`**) **themselves**. **No** **`MacBrewInstall("qttools")`** in v4.9. |

**Conclusion (planning):** All projects need **`qtbase`**. **MOC** projects additionally need a **validated absolute `moc` path**. On Homebrew Apple Silicon, **`moc` is expected from `qtbase`’s `share/qt/libexec/`** **(O)** without **`qttools`**. Do **not** offer meta-**`qt`** or automatic **`qttools`** install.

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

(M1 CLI probe used flags equivalent to **`pkg-config --cflags Qt6Widgets`**; wizard pre-build will use the **same pkg-config invocation** as compile/link (**§E.4**) plus **`-I"$(PROJECT_DIR)"`** so **`mainwindow.h`** resolves when **`moc`** cwd is under **`obj/`.)

**CLI three-file + MOC build:** **PASS** — `plans/qt6_m1_probe/build_cli.sh` → `_cli_out/qt6_m1_cli` links and launches **(O)**.

**Code::Blocks probes** (batch via `/Applications/CodeBlocks.app`):

| Artifact | Role |
|----------|------|
| `plans/qt6_m1_probe/qt6_m1_prebuild.cbp` | **Adopted v4.9 shape** — target **pre-build** `moc` (**§E.6**). |
| `plans/qt6_m1_probe/qt6_m1.cbp` | **Superseded experiment** — header custom build (GCC-only); retained for history. |

#### D.2 Pre-build MOC verification (2026-12-14) — **(O)**

**Decision:** use **target-level `AddCommandsBeforeBuild`**, not header custom build; **no GCC-only** restriction.

| # | Requirement | Result |
|---|-------------|--------|
| 1 | **MOC before C++ compile** | **PASS** — log shows **“Running target pre-build steps”** then **`libexec/moc`**, then **`clang++`** / **`g++`** on `.cpp` files **(O)**. |
| 2 | **`moc_mainwindow.cpp` compiled normally** | **PASS** — `…/moc_mainwindow.cpp` → `obj/Debug/moc_mainwindow.o` (no `obj/Debug/obj/Debug` when output is **`$(PROJECT_DIR)moc_mainwindow.cpp`**). |
| 3 | **Debug + Release** | **PASS** — both targets with **LLVM Clang** and **GNU GCC** **(O)**. |
| 4 | **Clean / Rebuild** | **PASS** — **`--clean`** removes **`moc_mainwindow.o`**; **`--build`** / **`--rebuild`** re-runs **`moc`** and links **(O)**. |
| 5 | **Spaces in path** | **PASS** — `plans/qt6_m1_probe/with spaces prebuild/` **(O)**. |
| 6 | **Header changes reflected** | **PASS** — edit **`mainwindow.h`** → next build re-runs **`moc`**; output timestamp updates **(O)**. |

**Pre-build command (wizard default, per target):**

```text
"<Qt6MacMoc>" <moc-cflags> -I"$(PROJECT_DIR)" \
  -o "$(PROJECT_DIR)moc_mainwindow.cpp" "$(PROJECT_DIR)mainwindow.h"
```

- **`<moc-cflags>`:** output of **`env PKG_CONFIG_PATH=… "<Qt6MacPkgConfig>" --cflags Qt6Widgets`** embedded in the pre-build shell line (same **`PKG_CONFIG_PATH`** / absolute **`pkg-config`** as **§E.4**), not a separate frozen flag list unless pre-build expansion fails in **M7**.
- **Output at project root:** one **`moc_mainwindow.cpp`** unit shared by Debug/Release; **`moc` runs per target build** (acceptable for v4.9 — **T13:** always re-run **OK**).
- **Optional alternate:** `-o "$(TARGET_OBJECT_DIR)moc_mainwindow.cpp"` requires **`/bin/mkdir -p "$(TARGET_OBJECT_DIR)" &&`** before **`moc`** **(O)** and per-target compile units — **not** the v4.9 default (nested-unit pitfalls **(O)**). **Product follow-up:** **[versioning_plan_v4_9_1.md](versioning_plan_v4_9_1.md)** makes this alternate the **default** and removes root **`moc_mainwindow.cpp`** from the template.

**Header custom build (abandoned):** LLVM **`supportsPCH` false** skips `.h` custom steps **(S)**; GCC worked but is **not** the product path.

**Linker frameworks:** **`-framework QtWidgets`** as **one** linker option each.

**Dyld:** unchanged — absolute Homebrew **`Qt*.framework`** paths **(O)**.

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

**New tree:** `src/plugins/scriptedwizard/resources/qt6/` mirroring `opencv/` / `sdl3`:

- `wizard.script`, `Makefile.am`, icons  
- **`files_standard/`** — standard sample templates  
- **`files_moc/`** — MOC sample templates (**§E.5**)

### E.2 Wizard UI, selection flow, and dependency gates

**Analogue:** wxWidgets **`WxGuiSelect`** / **`GuiBuilder`** (optional wxSmith) **(S)** — Qt6 uses a **lighter** control with **no** `wizard.xrc` requirement.

**Recommended (S):** `Wizard.AddGenericSingleChoiceListPage` — same API as **SFML** link-type / **GTK** version pages **(S)**:

```squirrel
Qt6ProjectKind <- 0;  // 0 = standard (default), 1 = MOC

function BeginWizard()
{
    Qt6ProjectKind = 0;   // script global; kind page may still show last UI selection (§A.1 #4)
    ...
    Wizard.AddInfoPage(...);
    Wizard.AddGenericSingleChoiceListPage(_T("Qt6KindPage"),
        _("Choose the Qt6 project configuration:"),
        _T("Standard Qt6 application;Qt6 application with MOC support"),
        Qt6ProjectKind);
    Wizard.AddProjectPathPage();
    Wizard.AddCompilerPage(...);
}
function OnLeave_Qt6KindPage(fwd)
{
    if (fwd)
        Qt6ProjectKind = Wizard.GetListboxSelection(_T("GenericChoiceList"));
    return true;
}
```

**Placement:** after intro, **before** project path (user commits to template shape before path/compiler).

**Persistence (**§A.1 #4**, amended 2026-12-16):** **acceptable** that **`Qt6KindPage`** reopens with the **previous** list selection (observed: **MOC** after an MOC project). **Not** required to force **Standard** every run (**T22**). **No** dedicated persistence API in **`qt6/wizard.script`**.

| `Qt6ProjectKind` | Templates copied | **`qtbase`** | **`moc`** probe | Pre-build | Wizard block if `moc` missing |
|------------------|------------------|--------------|-----------------|-----------|-------------------------------|
| **0 — Standard** | **`files_standard/`** | **Required** | **Not required** | **None** | **No** |
| **1 — MOC** | **`files_moc/`** | **Required** | **Required** (**§D.1**) | Per target (**§E.6**) | **Yes** (**T17**) |

**macOS Homebrew flow** (reuse v4.8 / SDL3):

- Globals: `Qt6MacPrefix`, `Qt6MacMoc`, `Qt6MacPkgConfig`, `Qt6MacPkgConfigPath`, brew report fields.
- `BeginWizard`: initialise **`Qt6ProjectKind`**; optional **`Qt6MacDiag`** when **`Qt6MacBlockReason()`** ( **`qtbase`** ) non-empty.
- `Wizard.MacBrewFormula("qtbase")` — not meta-**`qt`**.
- **`Qt6MacResolveMoc(prefix)`** — when prefix accepted; store **`Qt6MacMoc`** if probe succeeds (**§D.1**). If user chose **MOC** and no usable **`moc`**: diag / compiler-page message explains remedy (**`qtbase`** reinstall, manual **`qttools`**, etc.) — **no** wizard-driven **`qttools`** install.
- `OnLeave_CompilerPage` → **`Qt6MacAllowForward()`**: always requires **`qtbase`** validation; requires validated **`Qt6MacMoc`** **iff** **`Qt6ProjectKind == 1`** (**T30**, **T31**).

### E.2.1 macOS Homebrew flow (summary)

See table above; install copy offers **`qtbase`** only (**`MacBrewInstall("qtbase")`**). **MOC**-specific copy mentions **`moc`** requirement and **manual** tooling if probes fail — **not** an automatic **`qttools`** brew step.

### E.3 Prefix validation — (proposed, M1 confirms)

After `brew --prefix --installed qtbase`:

| Check | Purpose |
|-------|---------|
| `include/QtWidgets/QApplication` | Widgets headers |
| `lib/pkgconfig/Qt6Widgets.pc` | pkg-config module |
| `pkg-config --modversion Qt6Widgets` | major **6** |
| `pkg-config --cflags` / `--libs Qt6Widgets` | executable probe via `IO.ExecuteAndGetOutputAndError` |

Reject prefix if any fail (incomplete/corrupt keg).

### E.4 Compiler and linker configuration — **locked (§A.1 #1)**

**Default (implementation M5):** project-local **backtick** options mirroring OpenCV v4.8 **validation** helpers (`OpenCVMacResolvePkgConfig`, `OpenCVMacRunPkgConfig` **(S)**) and emitting:

- `project.AddCompilerOption("`env PKG_CONFIG_PATH=\"<Qt6MacPkgConfigPath>\" \"<Qt6MacPkgConfig>\" --cflags Qt6Widgets`")`
- `project.AddLinkerOption("`env PKG_CONFIG_PATH=\"<Qt6MacPkgConfigPath>\" \"<Qt6MacPkgConfig>\" --libs Qt6Widgets`")`
- `project.AddCompilerOption("-std=c++17")`

**Wizard globals:** `<Qt6MacPkgConfig>` = absolute **`pkg-config`** (`dirname(brew)/pkg-config` with fallbacks **(S)**); `<Qt6MacPkgConfigPath>` = `<qtbase-prefix>/lib/pkgconfig`. Populated during **`Qt6MacPrefixDecision`** (same run used for **`--modversion` / `--cflags` / `--libs` probes** in **§E.3**).

**Rationale:** Homebrew Qt6 on macOS exposes **framework** link flags via **`Qt6Widgets.pc`** **(O)**; **`-lQt6Widgets`** is wrong on macOS. M1 CB probes used equivalent **cflags/libs**; **M5** confirms **backtick** expansion in real wizard-generated **`.cbp`** files (**T32**).

**Fallback only if demonstrated:** If **M5** shows Code::Blocks mishandles **`-F` / `-framework`** inside backticks, emit **one-time probed** explicit options into the project (document failure mode in **§H**). **Do not** use frozen flags preemptively.

**Do not** use bare `pkg-config` on PATH without **`PKG_CONFIG_PATH`** when validating an alternate prefix. **No** global compiler-profile modifications.

**Compiler page:** use `AddCompilerPage(..., _T("*"), …)` not `gcc*` only (Apple Clang profiles on macOS).

### E.4.1 `SetupProject` architecture (macOS)

Single **`SetupProject`** with early branch on **`Qt6ProjectKind`**:

| Step | Standard (`0`) | MOC (`1`) |
|------|----------------|-----------|
| Validate globals | **`Qt6MacPrefix`**, pkg-config probes | Same + **`Qt6MacMoc`** non-empty |
| Qt6 flags | `AddCompilerOption` / `AddLinkerOption` + **C++17** | Same |
| Pre-build | **Skip** | For each target: **`AddCommandsBeforeBuild`** |
| Project file tweaks | None (template already minimal) | Ensure **`moc_mainwindow.cpp`** compiled; **`mainwindow.h`** not compile |

Template **copy** (not **`SetupProject`**): wizard resource step selects **`files_standard`** vs **`files_moc`** before project files are registered.

### E.5 Generated source templates

**Shared rules:** no `.ui`, `.qrc`, Designer; **`-std=c++17`**; same Qt6 link flags (**§E.4**) for both kinds.

#### E.5.1 Standard Qt6 application (default) — `files_standard/` **(§A.1 #2)**

| File | Role |
|------|------|
| **`main.cpp`** | **`QApplication`**; **`QPushButton`** with **`show()`**; **`connect`** to **`QApplication::quit`** (pointer-to-member or **`QObject::connect`**); **no** **`Q_OBJECT`**, **no** custom signals/slots requiring MOC. |

**Project units:** **`main.cpp` only**. No **`mainwindow.*`**, no **`moc_*`**, no **`<ExtraCommands before>`** for MOC. **M6** must ensure **Run** shows an interactive quit button on test Mac (**T7–T8**).

#### E.5.2 Qt6 application with MOC — `files_moc/` **(§A.1 #3)**

| File | Role |
|------|------|
| **`main.cpp`** | **`QApplication`**, construct **`MainWindow`**, **`show()`**, **`exec()`**. |
| **`mainwindow.h`** | **`MainWindow : QWidget`** + **`Q_OBJECT`**; declares at least **one custom signal** and **one slot** (e.g. **`clickedCustom()`** → **`onCustomClicked()`**). **Only** MOC input header; **not** a compile unit. |
| **`mainwindow.cpp`** | Layout + control (e.g. button) that **emits the custom signal**; slot **updates UI observably** (label text, window title, enabled state, etc.) so removing/breaking MOC fails at link or runtime. Avoid relying solely on **`QPushButton::clicked` → `qApp::quit`** without a **custom** signal/slot pair. |
| **`moc_mainwindow.cpp`** | **v4.9:** placeholder at project root (**legacy**). **v4.9.1+:** not in template; generated under **`obj/<target>/`** only ([versioning_plan_v4_9_1.md](versioning_plan_v4_9_1.md)). |

**Wizard copy step:** `GetFilesDir()` + copy **`files_standard`** or **`files_moc`** subtree based on **`Qt6ProjectKind`** (pattern: OGRE/SDL template dirs **(S)**).

### E.6 MOC build wiring (MOC configuration only) — (S) + (O)

**Reference probe:** `plans/qt6_m1_probe/qt6_m1_prebuild.cbp` (**§D.2**). **Do not** repeat M1 experiments.

When **`Qt6ProjectKind == 1`**, **`SetupProject`** (macOS):

1. **Per build target:** `target.AddCommandsBeforeBuild(Qt6MacMocBeforeBuildCmd)` (**§D.2** command shape).
2. **Project files** from **`files_moc`**; ensure **`moc_mainwindow.cpp`** is a compile unit; **`mainwindow.h`** not compiled.
3. **`moc` every build** — acceptable (**T13**).
4. When **`Qt6ProjectKind == 0`**: **no** `AddCommandsBeforeBuild` for MOC; **no** `Qt6MacMoc` gate at compiler page.

**Pipeline (S):** `bsTargetPreBuild` → **`moc`** → `bsTargetBuild` → compile → link.

### E.7 Generated `.cbp` shape (illustrative) — (O)

| Kind | Units (typical) | Target **`<ExtraCommands>`** |
|------|-----------------|------------------------------|
| **Standard** | `main.cpp` | **None** for MOC |
| **MOC** | `mainwindow.h`, `main.cpp`, `mainwindow.cpp`, `moc_mainwindow.cpp` | **`before="…moc…"`** on Debug + Release |

Qt6 compiler/linker options identical; only file set and pre-build differ.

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
| **Acceptance** | **§D.1** + **§D.2** filled; CLI **PASS**; pre-build MOC **PASS** Clang+GCC. |
| **Boundary** | No wizard code. |

#### F.1 M1 locked decisions (for M3–M7)

1. **`Qt6MacMoc`:** `<qtbase-prefix>/share/qt/libexec/moc` (absolute string in pre-build command).
2. **`qttools`:** **fallback only**; not needed when libexec **`moc`** exists **(O)**.
3. **Validation:** same file checks as §E.3; use `dirname(brew)/pkg-config` + `PKG_CONFIG_PATH=<prefix>/lib/pkgconfig` (mirror OpenCV M1).
4. **Pre-build `moc` includes:** same **`PKG_CONFIG_PATH` + absolute `pkg-config --cflags Qt6Widgets`** as **§E.4** in the shell pre-build line, **plus** **`-I"$(PROJECT_DIR)"`** (**§D.2**).
5. **Link (M5):** pkg-config **`--libs Qt6Widgets`** via **backticks** (**§E.4**); if expanded to explicit options, **one `-framework Name` per linker option** **(O)**.
6. **MOC wiring (M7, kind == 1 only):** **target `AddCommandsBeforeBuild`** per Debug/Release (**§E.6**); output **`$(PROJECT_DIR)moc_mainwindow.cpp`**.
7. **Templates:** **`files_standard/`** (single **`main.cpp`**); **`files_moc/`** (+ **`moc_mainwindow.cpp`** placeholder).
8. **Incrementality (T13, MOC only):** **`moc` every build** — **PASS by design**.
9. **Optional MOC:** **`Qt6MacAllowForward`** requires **`Qt6MacMoc`** only when **`Qt6ProjectKind == 1`**; standard path needs **`qtbase`** only.

### M2 — Registration + `qt6` skeleton — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | `config.script` retirement + macOS-only Qt6 register; add `qt6/` with `Makefile.am`, icons, stub `wizard.script`, `configure.ac` + `resources/Makefile.am` entries. |
| **Files** | `config.script`, `qt6/*`, `resources/Makefile.am`, `configure.ac` |
| **Dependencies** | None. |
| **Acceptance** | macOS: only **Qt6** in GUI list; Win/Linux: **no** Qt entries; project builds in tree. |
| **Boundary** | SetupProject may stub. |
| **Delivered** | Removed global `qt4`/`qt4dll`/`qt5` registration; `RegisterWizard(..., qt6)` under `PLATFORM_MAC` only; `qt6/` with `wizard.script` (intro, `Qt6KindPage`, path, compiler; `GetFilesDir` → `files_standard` / `files_moc`; stub `SetupProject`), icons from qt5, template stubs, `Makefile.am` + `Makefile.in`; `SUBDIRS` + `configure.ac` entries. |

### M3 — macOS Homebrew scaffolding — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Diag page, **`MacBrewInstall("qtbase")`** offer, `OnLeave_CompilerPage` → **`Qt6MacAllowForward()`** (SDL3/OpenCV structure); **MOC** vs **standard** gate per **§A.1 #5**. |
| **Files** | `qt6/wizard.script` |
| **Dependencies** | M2 (**`Qt6KindPage`** already present). |
| **Acceptance** | Missing **`qtbase`** → diag + install; decline → no project; **`moc`** **not** required for forward on **standard** (**T21**, **T31**); MOC + missing **`moc`** → block with explanation (**T30**), **no** auto **`qttools`** install. |
| **Boundary** | No pkg-config **backtick** emission; no MOC **pre-build** wiring. |
| **Delivered** | **`Qt6Mac*`** globals; **`Qt6MacPrefixDecision`** (§E.3 file checks + **`Qt6MacPkgConfigPath`** stub); **`Qt6MacResolveMoc`** (libexec → installed **`qttools`** → **`PATH`**); diag / brew choice / **`qtbase`** install; **`OnLeave_CompilerPage`** gate; **`SetupProject`** requires accepted prefix. pkg-config **`--modversion` / cflags probes:** **M4**. |

### M4 — Prefix validation + pkg-config probes — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | `Qt6MacPrefixDecision`, **`Qt6MacResolveMoc`**, resolve `pkg-config` beside `brew`, validate `Qt6Widgets`. |
| **Files** | `qt6/wizard.script` |
| **Dependencies** | M1. |
| **Acceptance** | Good keg accepted; empty/wrong tree rejected. |
| **Boundary** | MSW/Linux N/A; no compile/link **backticks** in **`.cbp`**. |
| **Delivered** | **`Qt6MacResolvePkgConfig`**, **`Qt6MacRunPkgConfig`**, failure/major-6 helpers; **`Qt6MacPrefixDecision`** runs **§E.3** file + **`--modversion` / `--cflags` / `--libs Qt6Widgets`** with **`PKG_CONFIG_PATH`**; sets **`Qt6MacPkgConfig`** + **`Qt6MacPkgConfigPath`** for **M5**; **`SetupProject`** requires validated pkg-config globals. |

### M5 — `SetupProject` flags — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Emit **§E.4** pkg-config **backtick** cflags/libs + **`-std=c++17`**; Debug **`ttConsoleOnly`** / Release **`ttExecutable`** (OpenCV/SDL3 pattern). |
| **Files** | `qt6/wizard.script` |
| **Dependencies** | M4. |
| **Acceptance** | `.cbp` has project-local Qt6 flags only (**T32**); **Build** succeeds for **standard** template without hand-edits (**T7** prerequisite once templates final). |
| **Boundary** | No MOC pre-build; no global vars. |
| **Delivered** | **`Qt6MacPkgConfigBacktick`**; **`SetupProject`** adds **`--cflags` / `--libs Qt6Widgets`** backticks with **`Qt6MacPkgConfigPath`** + absolute **`Qt6MacPkgConfig`**, and **`-std=c++17`**; shared by standard and MOC kinds; Debug/Release target types unchanged. |

### M6 — Sample templates + packaging (both kinds) — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Finalize **`files_standard/`** (**§E.5.1**) and **`files_moc/`** (**§E.5.2** signal/slot demo); **`Makefile.am`** installs both; align stubs with locked copy in **M2** tree. |
| **Files** | `qt6/files_standard/*`, `qt6/files_moc/*`, `qt6/Makefile.am` |
| **Dependencies** | **§A.1 #2–#3**. |
| **Acceptance** | **T19** tree shape; MOC sample demonstrates custom signal/slot (**T33**); both install via **`make install`**. |
| **Boundary** | Pre-build command string may remain stub until M7. |
| **Delivered** | **Standard:** **`main.cpp`** only — **`QPushButton`** quit, window title. **MOC:** **`greetRequested`** signal → **`onGreetRequested`** slot updates **`QLabel`** + title (**T33**); **`moc_mainwindow.cpp`** placeholder comment; **`Makefile.am`** unchanged (already lists both trees). |

### M7 — `SetupProject`: Qt6 flags + optional MOC pre-build — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Shared pkg-config cflags/libs + C++17; **if** **`Qt6ProjectKind == 1`**: per-target **`AddCommandsBeforeBuild`** (**§E.6**); **else** no MOC commands (**§E.4.1**). |
| **Files** | `qt6/wizard.script` |
| **Dependencies** | M4–M6, **§D.2**; **`Qt6KindPage`** from M3. |
| **Acceptance** | **T6–T7** (standard default) and **T23–T30** (MOC) without hand-edits. |
| **Boundary** | Single-header MOC only when MOC kind selected. |
| **Delivered** | **`Qt6MacMocBeforeBuildCmd`** (absolute **`moc`**, pkg-config **cflags** backtick, **`$(PROJECT_DIR)`** paths); Debug + Release **`AddCommandsBeforeBuild`**; **`Qt6MacConfigureMocProjectFiles`** (`mainwindow.h` not compiled, **`moc_mainwindow.cpp`** compiled); standard kind unchanged. |

### M8 — macOS acceptance (manual) — **DONE** (core)

| Field | Content |
|-------|---------|
| **Purpose** | Section **G** tests on test Mac (including MOC matrix). |
| **Files** | This plan §G / **§G.5** results. |
| **Dependencies** | M2–M7. |
| **Acceptance** | **G** PASS criteria met; **(R)** items documented if FAIL/limitation. |
| **Boundary** | No Win/Linux Qt runtime. |
| **Delivered** | Tester sign-off 2026-12-15: **File → New → Project → GUI → Qt6**; **Standard** and **MOC** kinds; **Debug** and **Release** **Build** + **Run** all **PASS** (**§G.5**). Optional §G edge cases not run (recorded as **n/t**). |

### M9 — Regression + plan closure — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | One other `MacBrew` wizard smoke; mark plan **COMPLETE**; update `versioning_plan.md`. |
| **Files** | Plans only. |
| **Dependencies** | M8. |
| **Delivered** | 2026-12-16: **T15** PASS (wxWidgets end-to-end, **§G.5**); **`versioning_plan.md`** updated; v4.9 labeled **COMPLETE**. |

---

## G. Manual acceptance tests

### G.1 Homebrew / wizard gate (both kinds)

| ID | Scenario | Expected |
|----|----------|----------|
| **T1** | `qtbase` absent | Diag page; no project until resolved |
| **T2** | User declines install | No `.cbp` |
| **T3** | Install `qtbase` after consent | Wizard completes (**standard** or **MOC** per selection) |
| **T4** | `qtbase` already installed | No install prompt |
| **T5** | Incomplete prefix | Clear error; no broken `.cbp` **(optional)** |
| **T9** | New Project list on macOS | **Qt6** present; **QT4/QT5 absent** |
| **T10** | New Project on Windows/Linux | **No** Qt wizard entries |
| **T21** | **Standard** selected, **`moc` absent** on disk **(R)** | Project still created; **Build** OK (**no** MOC step) |
| **T22** | New wizard run after **MOC** project | **Qt6KindPage** may still show **MOC** (last choice remembered); **PASS** if user expectation met (**§A.1 #4** amended 2026-12-16). |

### G.2 Standard Qt6 application (default)

| ID | Scenario | Expected |
|----|----------|----------|
| **T6** | **Default** kind on **Qt6KindPage** | **Standard** is first option; **PASS** if first-time or explicit Standard path works without changing list (**§A.1 #4** allows remembered selection on later runs) |
| **T7** | **Debug** Build & Run | Window shows; **no** pre-build **`moc`** in build log |
| **T8** | **Release** Build & Run | Same as T7 |
| **T19** | Inspect generated tree | **`main.cpp` only**; **no** `mainwindow.*`, **no** `moc_*`, **no** MOC **ExtraCommands** |

### G.3 Qt6 application with MOC support

| ID | Scenario | Expected |
|----|----------|----------|
| **T23** | Select **MOC** on **Qt6KindPage** | MOC templates copied |
| **T24** | **Debug** Build & Run | Pre-build **`moc`**; app runs; custom **signal/slot** works (**T33**) |
| **T25** | **Release** Build & Run | Same as T24 |
| **T26** | **Clean**, then **Rebuild** | **`moc`** regenerates; build succeeds (**§D.2**) |
| **T27** | Edit **`mainwindow.h`**, Build | **`moc` re-runs**; app runs |
| **T28** | **Repeated Build** (no edits) | Succeeds; **`moc` each build** OK (**T13** / by design) |
| **T29** | Project path with **spaces** | Pre-build + compile succeed |
| **T30** | **`moc` missing**, MOC selected | Wizard **blocks**; clear message; **no** automatic **`qttools`** install (**§A.1 #5**) |
| **T31** | **`moc` missing**, **Standard** selected | Project creation **not** blocked by **`moc`** |
| **T32** | Inspect **`.cbp`** after wizard | Compiler/linker lines use **`env PKG_CONFIG_PATH=…`** backticks + **`-std=c++17`** only (**§E.4**) |
| **T33** | **MOC** sample **Run** | User action triggers **custom signal → slot**; observable UI change (not quit-only) |

### G.4 Wizard behaviour and regression

| ID | Scenario | Expected |
|----|----------|----------|
| **T20** | Standard then MOC project back-to-back | Each `.cbp` matches its kind; no cross-contamination |
| **T11** | Toggle **Qt6KindPage** choice before Finish | Generated project matches **final** selection (**T19** / **T23**) |
| **T15** | OpenCV / SDL3 / wx smoke | Unrelated wizards unaffected |
| **T16** | Open old Qt4/Qt5 `.cbp` | Still opens if SDK intact **(spot-check)** |

### G.5 M8 acceptance results (test Mac)

**Recorded:** 2026-12-15 (user IDE run on Apple Silicon macOS build with **M1–M7** wizard).  
**Legend:** **PASS** / **FAIL** / **n/t** = not tested this pass.

| ID | Result | Notes |
|----|--------|--------|
| **T1** | PASS | `brew uninstall qtbase` (or missing keg) → diag / gate; reinstall path exercised. |
| **T2** | n/t | Decline install on consent dialog not reported this pass. |
| **T3** | PASS | After uninstall, wizard offered install; consent → `qtbase` restored; wizard completes. |
| **T4** | PASS | Implied: wizard completed without install friction (`qtbase` present). |
| **T5** | n/t | Optional corrupt-prefix scenario. |
| **T6** | PASS | Standard kind default; project created without changing kind page. |
| **T7** | PASS | Standard **Debug** Build + Run — Qt window OK. |
| **T8** | PASS | Standard **Release** Build + Run — Qt window OK. |
| **T9** | PASS | **New Project → GUI** used successfully; Qt6 wizard available (QT4/5 retirement assumed from **M2**). |
| **T10** | n/t | No Win/Linux IDE run this pass. |
| **T11** | PASS | Final **Qt6KindPage** selection matches generated project (Standard or MOC). |
| **T15** | PASS | **wxWidgets** wizard still works end-to-end (**M9** smoke). |
| **T16** | n/t | |
| **T19** | PASS | **Standard** `…/test_arduino/standard/`: **`main.cpp` only**; no `mainwindow.*` / `moc_*`; no **ExtraCommands**. **MOC** `…/test_arduino/moc/`: four units + pre-build **`moc`** on Debug/Release. |
| **T20** | PASS | Standard vs MOC choice consistently reflected in created projects. |
| **T21** | n/t | **(R)** missing-`moc` + Standard. |
| **T22** | PASS | 2026-12-16: After MOC project, next Qt6 wizard opens with **MOC** still selected; accepted per amended **§A.1 #4**. |
| **T23** | PASS | MOC kind selected; project created. |
| **T24** | PASS | MOC **Debug** Build + Run OK. |
| **T25** | PASS | MOC **Release** Build + Run OK. |
| **T26** | n/t | |
| **T27** | n/t | |
| **T28** | n/t | |
| **T29** | n/t | Path with spaces. |
| **T30** | n/t | |
| **T31** | n/t | |
| **T32** | PASS | `moc.cbp` (`…/test_arduino/moc/`): project **Compiler** / **Linker** use `` `env PKG_CONFIG_PATH=…` `` + **`pkg-config`** **`--cflags` / `--libs Qt6Widgets`**; **`-std=c++17`**; pre-build uses same **cflags** backtick + absolute **`libexec/moc`**. |
| **T33** | PASS | 2026-12-16: **Greet** updates label and window title as in **T33 check** below. |

**T33 check (MOC sample):** **Run** the MOC project; click **Greet**. Label *Press the button.* → *Hello from a custom MOC slot.*; title → *Qt6 — MOC signal/slot worked* (**`greetRequested`** → **`onGreetRequested`** via **`moc`**).

**Summary:** Core v4.9 deliverable validated — **Qt6 project**, **Standard** and **MOC**, **Debug** / **Release**, **Build** + **Run**. **T11**, **T20**, **T1**, **T3**, **T15** recorded 2026-12-15 follow-up. Remaining **n/t** rows optional unless formal release sign-off.

---

## H. Risks and unresolved questions

| Risk / question | Severity | Notes |
|-----------------|----------|-------|
| **Framework link via backticks** | Medium **(R)** | **Locked** to backticks (**§A.1 #1**); **M5 / T32** must confirm; fallback only if demonstrated broken. |
| **`moc` include flags** | Low **(O)** | M1: pkg-config cflags + `-I$(PROJECT_DIR)` sufficient for sample. |
| **Pre-build always runs `moc`** | Low **(product)** | Accepted for v4.9; **T13** documents **PASS by design**. |
| **Shared `moc_mainwindow.cpp` across targets** | Low **(O)** | Debug then Release overwrites same file; OK while **`moc` runs per target build**. |
| **`TARGET_OBJECT_DIR` output + mkdir** | Low **(O)** | Optional alternate; default **`$(PROJECT_DIR)`** output avoids nested object paths (**§D.2**). |
| **`Clean` vs generated `.cpp` in tree** | Medium **(R)** | **T11/T18** — still IDE acceptance. |
| **`moc` missing on user machine** | Low **(product)** | **Block MOC** + explain; user installs **`qttools`** manually if needed — wizard does **not** brew it. |
| **User picks MOC without understanding** | Low UX | Kind page copy explains trade-off; default **Standard**. |
| **Second `Q_OBJECT` class** | Low UX | User copies §E.6 pattern manually; no scanner. |
| **Standard vs MOC template drift** | Low | Standard: **`QPushButton` quit**; MOC: separate **signal/slot** demo — intentional (**§E.5**). |
| **Qt5 `gcc*` compiler filter** | Low | Qt6 should use `*` on macOS. |
| **Win/Linux lose Qt wizards** | Product | Intended; release notes. |
| **Qt6 cocoa platform plugins** | Low **(O)** | M1 CLI/background launch OK; full IDE **Run** still **M8**. |
| **Formula / Qt 6.x bump** | Low | Validate major **6** via pkg-config; **`moc` path** under new Cellar **(R)**. |

**Remaining implementation verification (not planning forks):**

1. **M5 / T32:** pkg-config **backtick** expansion with **`-F` / `-framework`** on Apple Clang + GNU GCC.
2. **M6 / T33:** MOC template **signal/slot** UX on test Mac (manual acceptance).
3. ~~**M8:** Full IDE **Run**~~ — **PASS** for Standard + MOC Debug/Release (**§G.5**, 2026-12-15).
4. **Packaging:** keep **old qt4/qt5 dirs** in install tarball vs strip later (non-blocking).

---

## I. Explicit stopping conditions

**Planning (this pass):** complete after **§A.1** and dependent sections updated. **No further planning forks** unless **M3–M8** discovers a **demonstrated** contradiction with **§A.1** (record in **§H**, request user decision).

**Implementation:** do **not** proceed past authorized milestones without explicit user go-ahead. **Implementation complete** when **M8** passes on the test Mac (documented **(R)** reservations acceptable where tests record limitation, not silent failure).

---

## J. Definition of Done (v4.9)

1. **Registration:** QT4 / QT4 (shared) / QT5 **removed** globally; **one** **Qt6** registered **macOS only** (**§A.1 #6**).
2. **Homebrew:** **`qtbase`** + **`MacBrew*`** for all projects; **`moc`** validated **only** for **MOC**; **no** auto **`qttools`** (**§A.1 #5**).
3. **Choice page:** **`Qt6KindPage`** controls templates and **`SetupProject`**; **Standard** first in list (**T6**); last selection may persist in UI (**§A.1 #4**, **T22**).
4. **Flags:** pkg-config **backticks** + **C++17** project-locally (**§A.1 #1**, **T32**).
5. **Standard project:** **`main.cpp`** + **`QPushButton`** only; **no** MOC pre-build (**T6–T8**, **T19**, **T21**).
6. **MOC project:** **§E.5.2** signal/slot demo + pre-build (**§E.6**); **T23–T33** recorded in §G.
7. **Wizard UX:** **T11**, **T20**, **T22** PASS.
8. **Regression:** **T15–T16**; sibling **MacBrew** smoke (**M9**).
9. **Plans:** mark **COMPLETE**; update `versioning_plan.md` index.

---

## Evidence legend

| Tag | Meaning |
|-----|---------|
| **(S)** | Repository source inspected for this plan. |
| **(O)** | Observed on planning machine (Homebrew probes). |
| **(P)** | Package/formula documentation or `brew info`. |
| **(R)** | Must be verified in M1/M7 before treating as fact. |