# Code::Blocks v4.12 — GDAL project wizard (macOS)

**Status: W0 PLANNING ONLY — 2026-12-24.** **No implementation authorized.** Detailed investigation **deferred** to an **Apple Silicon** machine. macOS feasibility **not verified** on the Windows investigation host.

**Release ordering:** **v4.12** (macOS) is **independently releasable** before **v4.12.1** (Windows). Linux GDAL wizard: **deferred** (no version assigned in this document).

**Guiding question:** can an ordinary user with an **installed** `CodeBlocks.app` use **File → New → Project → GDAL project** to obtain a C++ console sample that **builds and runs**, performs **real** vector GIS work (point-in-polygon over a bundled fictional dataset), without a source checkout or manual SDK layout?

**Evidence tags:** **(S)** repository source; **(U)** upstream / external documentation; **(I)** inference; **(P)** proposed decision pending platform investigation; **(OQ)** open question; **(R)** requires runtime verification on target platform.

**Cross-reference:** Windows investigation and milestones → [versioning_plan_v4_12_1.md](versioning_plan_v4_12_1.md). Shared example specification → **§3** below (both platforms).

---

## 1. Product contract **(P)**

Same philosophy as v4.8 OpenCV, v3.0 SFML, v4.11 plugin wizards:

| Step | User | System |
|------|------|--------|
| 1 | Open installed Code::Blocks | No repo checkout |
| 2 | **File → New → Project → GDAL project** | Wizard provisions **or reuses** GDAL |
| 3 | **Build** | Links **native GDAL C++ API** |
| 4 | **Run** | Console output shows **region lookup** for test points |
| 5 | Observe output | Not merely `GDALVersionInfo` |

First use may run **Homebrew** install (long). Later projects **reuse** an existing, validated prefix without rebuilding GDAL.

**Non-goals (macOS v4.12):** building GDAL from source in the wizard; bundling GDAL in the DMG; Windows/Linux changes; GISInternals / MSVC GDAL; Python-driven provisioning.

---

## 2. Architectural outline **(P)** — macOS only

### 2.1 Expected mechanism **(S) + (P)**

Mirror **v4.8 OpenCV** (`src/plugins/scriptedwizard/resources/opencv/wizard.script`):

| Layer | Likely reuse **(S)** |
|-------|---------------------|
| Formula probe / install | `Wizard.MacBrewFormula("gdal")`, `Wizard.MacBrewInstall` |
| Block forward on failure | Diagnostic page pattern (`OpenCVMacDiag`) |
| Generated `.cbp` | Absolute `AddIncludeDir` / `AddLibDir` from Homebrew prefix |
| Platform gate | `PLATFORM == PLATFORM_MAC` only; leave `PLATFORM_MSW` unchanged |

**Not** the Windows OGRE-style `%LOCALAPPDATA%\codeblocks` CMake stack unless macOS investigation proves Homebrew inadequate **(OQ)**.

### 2.2 Investigation deferred **(must run on Apple Silicon)**

| Topic | Status |
|-------|--------|
| Homebrew `gdal` formula version, keg layout, C++ headers (`gdal.h`, `ogr_api.h`, etc.) | **(OQ)** |
| Whether `gdal` pulls acceptable GEOS/PROJ/SQLite via bottles | **(OQ)** |
| `brew --prefix gdal` vs `pkg-config gdal` for generated projects | **(OQ)** |
| Run: `DYLD`/rpath vs copying dylibs (OpenCV links `-L` prefix) | **(OQ)** |
| `PROJ_DATA` / `GDAL_DATA` paths for Run from `.app` | **(OQ)** |
| Driver availability for bundled **GeoJSON** sample | **(OQ)** — expected yes **(U)** |
| Compiler: clang from Xcode toolchain vs CB project compiler page | **(OQ)** |

**Do not claim macOS W2 PASS until investigated.**

### 2.3 Milestone sketch **(P)** — refine on Mac

| Milestone | Objective |
|-----------|-----------|
| **M0** | Architecture sign-off on this outline + example spec **§3** |
| **M1** | Homebrew probe/install UX **(R)** |
| **M2** | Runtime gate: minimal C++ links `libgdal`, opens bundled GeoJSON **(R)** |
| **M3** | Wizard script + templates + `SetupProject` |
| **M4** | Reuse detection (valid prefix, version band) |
| **M5** | E2E on installed DMG **(U)** + `README.macos.md` wizard index |

Stop after **M2** if Homebrew GDAL cannot satisfy C++ API + sample drivers.

### 2.4 Explicit non-porting from Windows **(P)**

v4.12.1 will compose **WinGit / WinCMake / WinDep / WinPatch / WinSdk** under `%LOCALAPPDATA%\codeblocks`. macOS **must not** copy that layout. Only the **example application** and **product contract** are shared.

---

## 3. Shared example application specification **(P)**

Both platforms ship the **same conceptual** demo (implementation files may differ only by path separators).

### 3.1 Dataset — fictional `regions.geojson`

- **CRS:** **(P)** plain **OGC:CRS84** (WGS84-like axes) with **coordinates invented** in a small local range (e.g. 0–1000 m), **not** real geography.
- **Features:** exactly **three** polygons in one layer.
- **Properties:** `region_id` (`ALPHA`, `BRAVO`, `CHARLIE`) and `display_name` (human-readable).
- **Geometry:** simple, non-overlapping interiors; one shared border segment optional to test boundary behavior.

### 3.2 Program behavior

- C++ using **GDAL C++ API** (`GDALDataset`, `OGRLayer`, `OGRFeature`, `OGRGeometry`, `OGRPoint`).
- Load `regions.geojson` via path relative to **project directory** (document working-directory assumption in readme).
- For each test point in a fixed table **(P)**:
  - Print `(x, y) -> region_id` or `NONE`.
- Include at least: one interior point per region; one exterior point; one **on-boundary** point **(P)** with documented expected behavior (GEOS/OGR rule: boundary may not count as “within” — accept either documented outcome **(R)**).
- **Must not** be only `GDALVersionInfo("RELEASE_NAME")`.

### 3.3 Acceptance tests **(R)** — draft

| # | Check |
|---|--------|
| T1 | Build Debug and Release **(platform default targets)** |
| T2 | Run from IDE (Start menu / `.app`) finds GeoJSON |
| T3 | Output lists three interior hits and exterior `NONE` |
| T4 | Boundary point matches documented expectation |
| T5 | Second new project reuses SDK without full rebuild **(platform-specific reuse rules)** |

---

## 4. Risks **(P)**

| Risk | Note |
|------|------|
| Homebrew GDAL major upgrades | Pin acceptable version band at implementation **(OQ)** |
| Heavy formula | User consent + time expectation in intro text |
| PROJ grid files | May be unnecessary for fictional CRS **(P)** |

---

## 5. W0 acceptance (macOS outline) **(P)**

| Criterion | Pass |
|-----------|------|
| This document exists and is linked from [versioning_plan.md](versioning_plan.md) | **(P)** |
| Example spec **§3** agreed for both platforms | Maintainer review |
| macOS investigation checklist **§2.2** assigned to Apple Silicon host | Scheduled |
| No implementation in repo | Verified |

**Implementation authorized only after M0 sign-off on Mac investigation plan.**