# Code::Blocks v4.12 — GDAL project wizard (macOS)

**Status: M1–M5 COMPLETE (macOS) — 2026-12-27 (R).** Maintainer validation **§4.0.1–§4.3.3**; user docs **`gdal/README.macos.md`**, **`README.macos.md`** index **§4.5**. Product tag/release left to maintainer. Windows **[versioning_plan_v4_12_1.md](versioning_plan_v4_12_1.md)** separate.

**Guiding question:** can a user with an **installed** `CodeBlocks.app` run **File → New → Project → GDAL project → Build → Run** and see **point-in-polygon** output over the bundled fictional **`regions.geojson`**, with **no** source checkout and **no** manual SDK layout—using **`brew install gdal`** (with consent) on first use and **reuse** on later projects?

**Evidence tags:** **(S)** repository source; **(U)** upstream / Homebrew / external docs; **(I)** inference; **(P)** planned; **(OQ)** open question; **(R)** runtime verification on Apple Silicon macOS.

**Index:** [versioning_plan.md](versioning_plan.md).

---

## 1. Product contract

| Step | User | System |
|------|------|--------|
| 1 | Launch installed Code::Blocks | No repo checkout |
| 2 | **File → New → Project → GDAL project** | Wizard probes **Homebrew `gdal`** |
| 3 | Accept install if missing **(P)** | `Wizard.MacBrewInstall` — same policy as OpenCV/GLFW |
| 4 | **Build** | Links **native GDAL C++ API** from keg prefix |
| 5 | **Run** | Console prints region ids for wizard demo **§4.3** (M2 proven earlier via **§4.0** kantone) |

**Non-goals (macOS v4.12):** CMake builds of SQLite/PROJ/GEOS/GDAL in the wizard; bundling GDAL in the DMG; **WinGit / WinDep / WinCMake**; GISInternals; Python provisioners; Linux wizard changes.

**Compatibility rule:** all macOS logic under **`PLATFORM == PLATFORM_MAC`**. The in-tree **`gdal/wizard.script`** is **Windows W3/W4 today **(S)**—macOS is a **new branch** in that script (or mac-only pages), **without** altering **`PLATFORM_MSW`** handlers **(P)**.

---

## 2. Relationship to v4.12.1 (Windows)

| Shared | macOS-only |
|--------|------------|
| **M2** runtime gate: **kantone** `Gdal` reference **§4.0** (same role as Windows **§9.8**) | **Homebrew `gdal`** formula only |
| **M3+** wizard product: fictional GeoJSON **§4.1–§4.3** | `MacBrew*` probe/install UX |
| `gdal/files/regions.geojson`, `gdal/files/main.cpp` in tree **(S)** | No pinned-source pins (`*.pin.txt`) for build |
| User-facing wizard name **GDAL project** **(S)** `config.script` | Reuse = valid keg prefix, not `DepInstalled` leaves |

**Reference repo (external, read-only):** `/Users/thomasbraschler/git/kantone/src/Gdal` — **do not modify** during **v4.12** work **(P)**.

**Windows progress (for coordination only):** native MinGW stack **W1–W3 ACCEPTED**; fictional GeoJSON wizard integration **§9.9**; provisioning **W4** in progress **(S)** `versioning_plan_v4_12_1.md`. **macOS does not depend on W4/W5 Windows completion** to start **M1** investigation.

---

## 3. Current repository state **(S)**

| Item | Location | Note |
|------|----------|------|
| Wizard registration | `config.script` — `RegisterWizard(..., "gdal", …)` | All platforms |
| Wizard logic | `gdal/wizard.script` | **Windows-only** (`GdalWin*`, `WinDep`, …) **(S)** |
| M2 reference app | **`/Users/thomasbraschler/git/kantone/src/Gdal/`** **(S)** | Swiss FGDB canton lookup; **not** wizard output **§4.0** |
| Wizard demo source | `gdal/files/main.cpp` | GeoJSON `GDALOpenEx`, `Intersects` + `region_id` **(S)** |
| Wizard demo data | `gdal/files/regions.geojson` | Fictional planar test polygons **(S)** |
| Windows maintainer harness | `gdal/maintainer/w1*.bat` | **Not** macOS scope |
| Packaging | `gdal/Makefile.am` | Add mac readme when implemented **(P)** |

**Gap:** None for macOS wizard scope **(S)**. **M1–M5 **(R)**** complete **§4.5**; pin/XML Windows assets in **`gdal/`** ship on mac for packaging parity only.

---

## 4. Example applications — reference (M2) vs wizard product (M3+)

Mirrors Windows **W2 / W3** split **(S)** [versioning_plan_v4_12_1.md §8 / §9.8](versioning_plan_v4_12_1.md): **M2** proves real GDAL vector I/O in an ordinary Code::Blocks project using the **kantone** reference; **M3+** ships the in-repo **fictional GeoJSON** demo only. The wizard **must not** generate Swiss canton localization, FGDB paths, or `TLM_KANTONSGEBIET` templates **(P)**.

### 4.0 Reference implementation — kantone `Gdal` **(S)** — M2 runtime gate

| Item | Path / note |
|------|-------------|
| **Project directory** | `/Users/thomasbraschler/git/kantone/src/Gdal/` |
| **Sources** | `main.cpp` — **unchanged** by **codeblocks-macos** **(P)** |
| **Project file** | `Gdal.cbp` — existing Homebrew link pattern: include under `.../gdal/.../include`, lib dir `.../opt/gdal/lib`, link **`gdal`** **(S)** |
| **Dataset (external)** | `/Users/thomasbraschler/git/kantone/data/swissboundaries3d_2027-01_2056_5728/swissBOUNDARIES3D.gdb` — **not** copied into wizard templates **(S)** |
| **Driver / layer** | **OpenFileGDB**; layer **`TLM_KANTONSGEBIET`** via `GetLayerByName` **(S)** |
| **Logic** | Swiss **LV95** test point (~central Bern); **`OGRGeometry::Intersects`**; prints **`NAME`** and **`KANTONSNUMMER`** **(S)** |
| **Expected Run output **(R)**** | `Canton: Bern` and `Canton number: 2` (or current field spellings from `main.cpp`) **(S)** |

**M2 working rules **(P)**:**

1. **Do not edit** files under `kantone/src/Gdal` in the **codeblocks-macos** repo or as part of v4.12 commits.
2. If Homebrew keg paths differ from pinned paths in `Gdal.cbp` (e.g. Cellar revision bump), use a **temporary copy** of `Gdal.cbp` / project tree under maintainer scratch **only** to adjust **include/lib directories** and document the temp path in **§10** — same idea as Windows **§9.8.1** temp tree **(P)**.
3. **PROJ_DATA / GDAL_DATA:** likely **not** required for LV95 polygons without reprojection **(I)** — confirm on **(R)** M2; set Run env only if open fails **(OQ)**.
4. **§5.5** dylib policy applies to kantone **Run** first; wizard-generated projects inherit the chosen strategy **(P)**.

**M2 acceptance (kantone) **(R)**:**

| ID | Criterion |
|----|-----------|
| K-A | Original **`kantone/src/Gdal`** tree unchanged |
| K-B | **Debug** (and **Release** if exercised) **Build** **PASS** against **Homebrew** GDAL |
| K-C | **Run** from Code::Blocks GUI **without** manual `DYLD_*` or global PATH hacks |
| K-D | **OpenFileGDB** opens external `.gdb` path hard-coded in reference `main.cpp` |
| K-E | Bern canton lookup prints expected fields; exit **0** |
| K-F | **No** wizard UI required for K-B–K-E |

**M2 gate:** **No M3** wizard scripting until **K-A–K-E** **PASS** **(P)**. Optionally re-run **§4.3** GeoJSON demo in a scratch tree after K-gate to confirm template parity **(P)** — not a substitute for kantone.

#### 4.0.1 M2 verification record **(R)** — **ACCEPTED 2026-12-27**

| Item | Value |
|------|--------|
| **Code::Blocks** | `/Applications/CodeBlocks.app/Contents/MacOS/codeblocks` — plist **25.03**; log line **svn build rev 14090** (26 Dec 2026), **LLVM Clang Compiler**, wx **3.2.10** / app bundle |
| **GDAL** | **3.13.4**; prefix **`/opt/homebrew/opt/gdal`**; include **`…/include`**, lib **`…/lib`**, link **`gdal`** |
| **Original `Gdal.cbp`** | Include **`/opt/homebrew/Cellar/gdal/3.13.4/include`** (still present on host); lib **`/opt/homebrew/opt/gdal/lib`** **(S)** |
| **Scratch tree** | **`/tmp/m2-gdal-kantone-mac/`** — copy of `main.cpp` + `Gdal.cbp`; **only** include path changed to **`/opt/homebrew/opt/gdal/include`** |
| **Dataset** | `…/kantone/data/swissboundaries3d_2027-01_2056_5728/swissBOUNDARIES3D.gdb` **(R)** `ogrinfo`: driver **OpenFileGDB**, layer **TLM_KANTONSGEBIET** (26 features) |
| **Expected stdout **(S)**** | `Canton: Bern` then `Canton number: 2` (fields **`NAME`**, **`KANTONSNUMMER`**) |

**K-A–K-F status **(R)**:**

| ID | Status | Evidence |
|----|--------|----------|
| **K-A** | **PASS** | `git diff` empty on **`kantone/src/Gdal/Gdal.cbp`** and **`main.cpp`**; only untracked **`Gdal.layout`** |
| **K-B** | **PASS** | Agent: CB **`--build`** scratch **Debug** **0 errors**. Maintainer: **original** **`kantone/.../Gdal.cbp`** opens in GUI — **works out of the box** (no path edits required on host while **Cellar 3.13.4** include exists). |
| **K-C** | **PASS** | Maintainer **Build → Run** from Code::Blocks GUI; **Program console** tab **(R)** |
| **K-D** | **PASS** | Program reached Bern lookup via hard-coded **`.gdb`** path and **`TLM_KANTONSGEBIET`** **(S)** `main.cpp` |
| **K-E** | **PASS** | Program console **(R)**: `Canton: Bern`, `Canton number: 2`, `Process returned 0 (0x0)` (~0.201 s) |
| **K-F** | **PASS** | No GDAL wizard involved |
| **Release** | **NOT TESTED** | — |

**M2 milestone:** **ACCEPTED** — **K-A–K-F** mandatory rows satisfied **(Release** optional).

**Dylib / Run policy **(R)****: No **`DYLD_*`**; integrated **Run** succeeded with existing **Homebrew** layout — supports **§5.5** strategy **A** (no post-build dylib copy for this reference).

### 4.1 Wizard product — dataset `regions.geojson`

Aligned with **v4.12.1 §8.1** and in-tree **`gdal/files/regions.geojson` **(S)**.

| Field | Specification |
|-------|----------------|
| **Path** | Copied into generated project root; opened as `regions.geojson` (Run cwd = project dir) **(P)** |
| **CRS** | Planar test coordinates **0–1000**; **no** `PROJ` transform **(P)** |
| **Layer** | Single layer; `GetLayer(0)` **(P)** |
| **Features** | **3** polygons; `region_id`: `ALPHA`, `BRAVO`, `CHARLIE`; optional `display_name` **(S)** |

### 4.2 Wizard product — program behavior

- Same API family as kantone **(S)** but GeoJSON file, `GetLayer(0)`, multi-point table, sorted multi-hit output **(S)** `gdal/files/main.cpp`.
- Errors: missing file / open failure → `stderr`, exit **1** **(S)**.

### 4.3 Wizard acceptance tests **(R)** — M3+ (GeoJSON)

| Point | Expected matches (sorted) |
|-------|---------------------------|
| (200, 200) | `ALPHA` |
| (600, 200) | `BRAVO` |
| (200, 700) | `CHARLIE` |
| (50, 50) | `NONE` |
| (500, 400) | `BRAVO` (boundary; per **v4.12.1 §8.3**) **(P)** |

| # | Check |
|---|--------|
| T1 | **Debug** and **Release** **Build** **PASS** |
| T2 | **Run** finds `regions.geojson` without manual `cd` |
| T3 | **§4.3** point table matches expected stdout |
| T4 | Second new project reuses Homebrew gdal **without** reinstall |
| T5 | **Not** merely `GDALVersionInfo`; **not** kantone/FGDB template |

Boundary semantics: **`OGRGeometry::Intersects`** **(U)** — **(500, 400) → BRAVO** confirmed **M3** **§4.3.1** **(OQ4 closed)**.

#### 4.3.1 M3 wizard E2E record **(R)** — **ACCEPTED 2026-12-27**

| Item | Evidence |
|------|----------|
| **Flow** | **File → New → Project → GDAL project** (Homebrew gdal already installed); project **`gdalX`**; **Debug** target |
| **T1** | **Debug** **Build** + **Run** **PASS** **(R)** |
| **T2** | **`regions.geojson`** beside **`main.cpp`**; **Run** without manual **`cd`** **PASS** **(R)** |
| **T3** | **Program console **(R)**: `Point (200, 200) -> ALPHA`; `(600, 200) -> BRAVO`; `(200, 700) -> CHARLIE`; `(50, 50) -> NONE`; `(500, 400) -> BRAVO`; **`Process returned 0 (0x0)`** (~**0.501 s**) |
| **T5** | GeoJSON demo, not kantone/FGDB **PASS** |
| **T4** | **PASS** **§4.3.3** (second project **`gdal2`** with gdal installed) |
| **Release** | **NOT TESTED** |

**Static review:** full checklist **§4.3.2** (2026-12-27) — **no blockers**.

#### 4.3.2 Static review — macOS GDAL wizard **(S)** — **2026-12-27**

Scope: **`gdal/wizard.script`**, **`config.script`**, **`gdal/Makefile.am`**, **`gdal/files/*`**. Does **not** replace **M3** GUI evidence **§4.3.1**.

| Area | Result | Notes |
|------|--------|--------|
| **Registration** | **PASS** | `config.script`: GDAL only when **`PLATFORM_MSW \|\| PLATFORM_MAC`** **(S)** |
| **Platform isolation** | **PASS** | Mac **`BeginWizard`** early **`return`** before any **`GdalWin*`** / provisioning pages; **`SetupProject`**: mac branch then **`PLATFORM_MSW`** only; other platforms **`return false`** |
| **Homebrew UX** | **PASS** | **`GdalMacBlockReason`/`PrefixDecision`/`MacBrewInstall`** mirror **GLFW** pattern; diag page omitted when probe empty **(M4-ready)**; **`GdalMacAllowForward`** on path + compiler re-probes prefix |
| **Generated `.cbp`** | **PASS** | Absolute **`GdalMacInclude`/`GdalMacLib`**, **`-lgdal`**, **`-std=gnu++17`**, **`-fexceptions`**; Debug/Release **`ttConsoleOnly`** (GeoJSON demo needs console on **Run**) |
| **Dylib policy** | **PASS** | No post-build copy on mac (aligned **§4.0.1** / **OQ2**) |
| **Templates** | **PASS** | **`GetFilesDir`** → **`gdal/files`**; **`Makefile.am`** installs **`main.cpp`** + **`regions.geojson`** |
| **Windows regression (static)** | **PASS** | Win pins, **`GdalWinStageRuntime`**, prerequisites page order unchanged on **`PLATFORM_MSW`** branch |
| **Kantone parity** | **PASS** | Link model matches **`Gdal.cbp`** semantics (**`opt/gdal`**, **`-lgdal`**); wizard does **not** add **`-Weverything`** |

| Id | Severity | Finding | Action |
|----|----------|---------|--------|
| **S-W1** | **WARN** (cosmetic) | File banner still says *“GDAL project wizard (Windows — W1…)”* | Optional one-line comment/header update when next touching **`wizard.script`** — **not** a functional defect |
| **S-W2** | **Closed** | **`gdal/README.macos.md`** + **`Makefile.am`** **§4.5** | — |
| **S-I1** | **INFO** | **Release** stays **`ttConsoleOnly`** (OpenCV mac uses **`ttExecutable`** for Release) | Intentional for console demo; optional **Release Run** in **M4** |

**Verdict:** **Static checks PASS** — nothing blocks **M4** or **M5**. Discuss **S-W1**/**S-W2** only if you want doc polish before tag.

#### 4.3.3 M4 reuse and Homebrew reprovision **(R)** — **ACCEPTED 2026-12-27**

| Test | Result |
|------|--------|
| **T4 reuse** | After **`gdalX`** (**§4.3.1**), second wizard project **`gdal2`** with gdal **already** installed: **no** manual **`brew install gdal`**; **Build** + **Run** **PASS** **(R)** maintainer |
| **Reprovision** | Maintainer **`brew uninstall gdal`** (transitive **proj/geos/sqlite** left to Homebrew; **not** required to uninstall separately). New GDAL project: wizard **install gdal** path → reinstall **without problems** **(R)**; subsequent **Build**/**Run** **PASS** |
| **Scope** | macOS uses only **`MacBrewInstall("gdal")`** — not Windows pinned **SQLite/PROJ/GEOS** provisioners **§5.6** |

**M4 milestone:** **ACCEPTED**. **M1** install/consent path **re-confirmed** on this host via reprovision **(R)**.

#### 4.5 M5 documentation and macOS ship readiness **(R)** — **COMPLETE 2026-12-27**

| Deliverable | Location |
|-------------|----------|
| Wizard README | **`src/plugins/scriptedwizard/resources/gdal/README.macos.md`** |
| Install packaging | **`gdal/Makefile.am`** — **`README.macos.md`** in **`dist_pkgdata_DATA`** |
| Index | **`README.macos.md`** — GDAL project bullet under Project wizards |
| **Release** target | **Out of scope** for this milestone — maintainer handles product tag/build separately |

**Claims (macOS):** **File → New → Project → GDAL project** with Homebrew **`gdal`**, fictional **GeoJSON** demo, **Build**/**Run** in IDE — per **§4.3.1–§4.3.3**. **Not** claimed: Linux, bundled GDAL in DMG, Release-target-specific testing.

---

## 5. Architectural design — Homebrew GDAL **(P)**

### 5.1 Reference wizards and link layout **(S)**

| Role | Source |
|------|--------|
| Wizard UX / Homebrew | **`opencv/wizard.script`** (v4.8) — diag page, `MacBrewFormula` / `MacBrewInstall`, **`SetupProject`** absolute paths |
| Shorter install gate | **`glfw/wizard.script`** |
| **`.cbp` include/lib pattern** | **`kantone/src/Gdal/Gdal.cbp`** — `-lgdal`, absolute brew include + `opt/gdal/lib` **(S)**; generated projects should match **semantics**, not Cellar-specific version paths **(P)** |

**Do not** copy OGRE/FLTK CMake wizard pages on macOS.

### 5.2 Expected macOS flow **(P)**

```text
Intro (heavy formula warning)
  → GdalMacDiag (probe; block or offer install)
  → [optional] OnLeave install consent → MacBrewInstall("gdal")
  → Compiler page (existing pattern: * or locked clang++)
  → Project path
  → Finish → GetGeneratedFile(main.cpp, regions.geojson) + SetupProject
```

### 5.3 Probe and reuse **(P)**

| Step | Mechanism **(P)** |
|------|-------------------|
| Formula state | `Wizard.MacBrewFormula("gdal")` → `state`, `prefix`, `access`, `executable` |
| Valid prefix | `IO.FileExists(prefix + "/include/gdal.h")` (and `ogrsf_frmts.h` or `gdal_priv.h` per keg layout **(R)**) |
| Link metadata | Prefer **`pkg-config gdal`** with **absolute** `pkg-config` under `$(brew --prefix)/bin` **(P)** — mirror `OpenCVMacRunPkgConfig` |
| Fallback **(OQ)** | If `pkg-config gdal` unreliable, hardcode `-I$(brew --prefix gdal)/include` and `-L.../lib -lgdal` from prefix |
| Reuse | If probe passes on wizard entry, **skip** install page; store prefix in script globals for `SetupProject` |
| Version band **(OQ)** | Accept any installed keg that passes header + link smoke; optional minimum GDAL **3.x** via `gdal-config --version` **(R)** |

### 5.4 `SetupProject` **(P)**

Mirror OpenCV macOS branch:

- `project.AddIncludeDir(GdalMacInclude)` — absolute.
- `project.AddLibDir(GdalMacLib)` — absolute.
- `project.AddLinkLib("gdal")` or expanded libs from `pkg-config --libs gdal` **(OQ)**.
- **Debug:** `ttConsoleOnly`, `-g`; **Release:** `ttExecutable`, `-O2` (clang).
- **Do not** edit global compiler settings.

### 5.5 Run / dynamic libraries **(P)**

Homebrew **`gdal`** is shared-library linked **(U)**. **(R)** on Mac:

| Strategy | When **(P)** |
|----------|----------------|
| **A.** Rely on **dyld** + Homebrew default rpaths in linked binaries | If `otool -L` shows usable `@rpath` / absolute keg paths after link **(R)** |
| **B.** Post-build copy of `libgdal.dylib` (+ transitives) beside executable | If Run from `.app` fails with image not found **(R)** — pattern similar to Windows DLL staging **(I)** |

**PROJ_DATA / GDAL_DATA:** fictional GeoJSON in **CRS84** may not need grids **(P)**; set env in project **Run properties** only if **(R)** proves required **(OQ)**.

### 5.6 Explicit non-port from Windows **(S)**

No use of: `GdalWin*`, `WinDepConfigure`, pinned `*.pin.txt` archives, `libgdal-37.dll`, MSVC/MinGW layout probes in `GdalWinProbeGdalInstall`.

---

## 6. Implementation surface **(P)** — when authorized

| File | Work |
|------|------|
| `gdal/wizard.script` | `PLATFORM_MAC` block: `GdalMac*`, pages, `OnLeave_GdalMacDiag`, `SetupProject` mac branch |
| `gdal/files/main.cpp` | Wizard template only **§4.1**; change only if link/API requires **(R)**; **kantone** `main.cpp` stays external |
| `gdal/files/regions.geojson` | Shared; verify copy into generated project |
| `gdal/Makefile.am` | Ensure `dist_files` includes geojson + main for mac |
| `gdal/README.macos.md` | New — Homebrew prerequisite, first-use time, Run expectations **(P)** |
| `README.macos.md` | Wizard index line **(P)** |
| `plans/versioning_plan.md` | Status row on release **(P)** |

**No** `wiz.cpp` / `macbrew` changes unless investigation finds a **proven** gap **(OQ)**.

Optional **maintainer** (not product): `gdal/maintainer/m2-gdal-kantone-smoke.sh` — document **(R)** steps to build/run **kantone** `Gdal.cbp` with `$(brew --prefix gdal)`; **deferred** unless needed **(DEF)**. **Do not** vendor kantone sources into **codeblocks-macos** **(P)**.

---

## 7. Milestones **(P)**

```text
M0  Planning (this document) + example spec agreement
  → M1  Homebrew probe / install UX + prefix validation (R)
  → M2  Runtime gate: kantone Gdal.cbp + FGDB Run (R); optional gdal/files GeoJSON scratch
  → M3  Wizard integration (mac branch + generated project) (R)
  → M4  Reuse path (second project, no reinstall) (R)
  → M5  E2E on installed .app + README + plan closure (R)
```

### 7.1 Milestone table

| Milestone | Objective | Verification | Stop / gate |
|-----------|-----------|--------------|-------------|
| **M0** | Architecture + Homebrew strategy | Maintainer sign-off | **DONE** with this revision **(P)** |
| **M1** | `MacBrewFormula("gdal")`, diag page, install consent | **PASS 2026-12-27** — **§10**; reprovision **§4.3.3** after **`brew uninstall gdal`** | — |
| **M2** | **kantone** reference **§4.0** | **ACCEPTED 2026-12-27** — **§4.0.1** **K-A–K-F** | — |
| **M3** | Wizard E2E | **ACCEPTED 2026-12-27** — **§4.3.1** **T1–T3, T5** | — |
| **M4** | Reuse + reprovision | **ACCEPTED 2026-12-27** — **§4.3.3** **T4** + **`brew uninstall gdal`** reinstall | — |
| **M5** | Release docs | **COMPLETE 2026-12-27** — **§4.5** | Tag/release: maintainer |

**Parallelism:** **M1–M2** may proceed on Apple Silicon while Windows **W4B/W5** continue; no merge dependency.

### 7.2 M1 investigation checklist **(R)** — run on Mac before coding wizard

| # | Question | Method |
|---|----------|--------|
| I1 | `brew info gdal` / formula installs C++ headers + `libgdal.dylib`? | Shell |
| I2 | `pkg-config --exists gdal` from CB environment? | Terminal + (optional) launch from `.app` |
| I3 | **kantone** `Gdal` **Build** + link against brew prefix | Open `Gdal.cbp` in CB **(R)** |
| I4 | `ogrinfo --formats` includes **GeoJSON**? | After brew install |
| I5 | Run linked binary from Finder / CB **Run** without DYLD hacks? | **§5.5** decision |
| I6 | Typical brew prefix: `/opt/homebrew/opt/gdal` vs `Cellar` symlink | Record for `SetupProject` |

Record answers in this plan under **§10** when executed **(U)**.

---

## 8. Risks and mitigations **(P)**

| Risk | Mitigation |
|------|------------|
| Heavy `gdal` formula (time, disk) | Intro text + explicit install consent **(P)** |
| GDAL major upgrades break link | Probe headers/libs each wizard run; optional version floor **(OQ)** |
| `pkg-config` not on PATH from GUI | Absolute path to `$(brew --prefix)/bin/pkg-config` **(P)** |
| PROJ runtime grids | Only if **(R)** shows need; fictional CRS may avoid **(P)** |
| Shared `wizard.script` regression on Windows | All macOS code behind `PLATFORM_MAC`; no edits to `GdalWin*` **(P)** |

---

## 9. Open questions **(OQ)**

| ID | Topic | Resolve in |
|----|--------|------------|
| OQ1 | `pkg-config` vs hardcoded `-I/-L` for generated `.cbp` | **M1:** use **`opt/gdal`** prefix **`include`/`lib`** **(R)** **§10** — defer pkg-config to later if needed |
| OQ2 | Post-build dylib copy vs pure rpath | **M2 ACCEPTED:** GUI **Run** OK without dylib staging **§4.0.1**; prefer strategy **A** for wizard **(P)** |
| OQ3 | Minimum GDAL version / formula alias (`gdal@3.x`) | **M1:** **3.13.4** keg on ARM64 **(R)**; no alias required |
| OQ4 | Boundary point **(500, 400)** (GeoJSON **§4.3**) | **Closed** **§4.3.1** → **BRAVO** |
| OQ6 | M2 via live `kantone` `.cbp` vs temp copy for keg path refresh | **(R)** **§4.0.1**: **Cellar** still valid; scratch uses **`opt/gdal/include`** |
| OQ5 | Lock compiler to default **clang++** vs user compiler page | Product choice before **M3** |

---

## 10. Investigation log **(U)**

| Date | Host | I1–I6 summary | M1/M2 status |
|------|------|---------------|--------------|
| **2026-12-27** | Apple Silicon **arm64** | **M1–M4:** **§4.0.1–§4.3.3**. **M5:** **`gdal/README.macos.md`**, index **§4.5**. | **M1–M5 COMPLETE** |

---

## 11. Documentation and release **(P)**

- Claim: **macOS** GDAL wizard via **Homebrew**; wizard ships **GeoJSON §4.1** (same intent as Windows **§8**).
- **M2** validation cited internally via **kantone** reference **§4.0** — not shipped to end users.
- **macOS** GDAL wizard validated **M1–M5** **§4.5** on Apple Silicon maintainer host **(R)**.
- Do **not** claim Linux.
- Release notes: Homebrew **`gdal`**, GeoJSON demo, link to this plan / **`gdal/README.macos.md`**.

---

## 12. Readiness

| Criterion | Status |
|-----------|--------|
| Homebrew strategy defined | **Yes** **§5** |
| Windows stack explicitly excluded | **Yes** **§5.6** |
| M2 reference + wizard demo distinguished | **Yes** **§4.0 / §4.1** |
| Wizard template files in tree | **Yes** **§3** |
| Milestones M0–M5 | **Yes** **§7** |
| M1 investigation checklist | **Yes** **§7.2** |
| M1 **(R)** complete | **Yes** **§10** |
| M2 **(R)** complete | **Yes** **§4.0.1** |
| M3 wizard E2E **§4.3** | **Yes** **§4.3.1** |
| M4 reuse / reprovision **§4.3.3** | **Yes** |
| M5 docs / ship claims | **Yes** **§4.5** |

**Next step:** Product **tag/release** on maintainer schedule; reinstall/copy wizard templates after **`make install`** so **`README.macos.md`** appears in **`.app`**.