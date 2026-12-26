# Code::Blocks v4.12 — GDAL project wizard (macOS)

**Status: PLANNING REFINED — 2026-12-26.** Homebrew-first macOS plan (same product line as **v4.8 OpenCV**, **v3.1 GLFW**). **No implementation authorized.** Windows sibling **[versioning_plan_v4_12_1.md](versioning_plan_v4_12_1.md)** has progressed (**W1–W3 ACCEPTED**, **W4A** planning complete); macOS is **independently releasable** and **does not** port the Windows `%LOCALAPPDATA%\codeblocks\` CMake stack.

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

**Gap:** no `PLATFORM_MAC` pages, no `GdalMac*` prefix state, no `README.macos.md` under `gdal/` **(P)**.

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

Boundary semantics: **`OGRGeometry::Intersects`** **(U)** — document if **(R)** differs from **§4.3** table **(OQ4)**.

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
| **M1** | `MacBrewFormula("gdal")`, diag page, install consent | Manual: missing → install → probe passes **(R)** | If Homebrew gdal unusable for C++ on ARM, **stop** and document **(OQ)** |
| **M2** | **kantone** reference builds/runs **§4.0 K-A–K-E** | Open CB project under `kantone/src/Gdal`; Homebrew gdal **(R)** | **No M3** until **K-E** **PASS** |
| **M3** | Wizard E2E | New project → Build → Run **§4.3** GeoJSON **(R)** | — |
| **M4** | Reuse | M3 then second project without `brew install` **(R)** T5 | — |
| **M5** | Release docs | `README.macos.md`, index, honest platform claims | Tag pending product owner |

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
| OQ1 | `pkg-config` vs hardcoded `-I/-L` for generated `.cbp` | **M1** / **M2** |
| OQ2 | Post-build dylib copy vs pure rpath | **M2** Run |
| OQ3 | Minimum GDAL version / formula alias (`gdal@3.x`) | **M1** `brew info` |
| OQ4 | Boundary point expected stdout (GeoJSON **§4.3**) | **M3** with GEOS behavior |
| OQ6 | M2 via live `kantone` `.cbp` vs temp copy for keg path refresh | Before **M2** **(R)** |
| OQ5 | Lock compiler to default **clang++** vs user compiler page | Product choice before **M3** |

---

## 10. Investigation log **(U)**

*Empty until M1 executed on Apple Silicon.*

| Date | Host | I1–I6 summary | M1/M2 status |
|------|------|---------------|--------------|
| — | — | — | — |

---

## 11. Documentation and release **(P)**

- Claim: **macOS** GDAL wizard via **Homebrew**; wizard ships **GeoJSON §4.1** (same intent as Windows **§8**).
- **M2** validation cited internally via **kantone** reference **§4.0** — not shipped to end users.
- Do **not** claim Linux; do **not** claim macOS validated until **M5** **(U)**.
- Release notes: short bullet + link to this plan.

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
| Implementation authorized | **No** — await M1 **(R)** pass + explicit go-ahead |

**Next step:** run **§7.2** + **§4.0** kantone **M2** on Apple Silicon, append **§10**, then authorize **M3** if **K-E** passes.