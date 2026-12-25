# Code::Blocks v4.12.1 — GDAL project wizard (Windows)

**Status: W0 INVESTIGATION COMPLETE — 2026-12-24 (planning corrections incorporated).** **No implementation authorized; W1 not authorized.** Investigation host: Windows **10.0.26300**; repo `codeblocks-macos`; toolchain baseline **WinLibs GCC 14.2.0**, `x86_64-w64-mingw32`, **UCRT POSIX SEH** **(P)** per product requirements.

**Architecture (unchanged):** compose existing **WinGit** / **WinPatch** / **WinCMake** / **WinDep** / **WinOgreConfigure** patterns and OGRE prerequisite sequencing **(S)** — not a new dependency framework.

**Guiding question:** can a user with **installed Code::Blocks** and the **bundled / installer-pinned MinGW-w64** toolchain run **File → New → Project → GDAL project → Build → Run** and get **point-in-polygon** results over a bundled **GeoJSON** file, using a **native MinGW-built GDAL C++** stack (not GISInternals MSVC), with **first-use provisioning** and **later reuse** under existing wizard conventions?

**Evidence tags:** **(S)** repository source read in tree; **(U)** GDAL/PROJ/GEOS upstream docs; **(INS)** investigator machine context; **(I)** technical inference; **(P)** proposed architecture; **(OQ)** open — needs **W1/W2 (R)**; **(R)** runtime milestone.

**macOS sibling:** [versioning_plan_v4_12.md](versioning_plan_v4_12.md) (outline only).

**Example spec:** shared **§8** (same as v4.12 §3).

---

## 1. Executive summary **(P)**

| Area | Finding |
|------|---------|
| **Implementation vehicle** | **Compose existing** `Wizard.Win*` / `Wizard.MacPatch*` bindings from `wiz.cpp` **(S)** — primarily **OGRE 14.6.3** + **FLTK 1.4.5** patterns, **not** a new dependency framework. |
| **Install root** | `%LOCALAPPDATA%\codeblocks\` via `ResolveWinCMakePaths` **(S)** `wincmake.cpp` |
| **Sequencing** | **One dependency at a time:** acquire → (patch) → configure → build → install → validate → next **(S)** `OgreWinAcquireLibrary`, `OnLeave_OgreWinPrerequisites` |
| **GDAL-specific work** | Pinned sources, **driver/profile** CMake options, **prefix chaining** for PROJ→GDAL, **runtime** DLL + `proj.db` layout, **validation** beyond `DepInstalled`; likely **extend** `WinDep*` + add **OGRE-style** `ConfigureWinGdal` + `*.win.options` **(P)** |
| **Already solved by infra** | Git shallow clone, patch probe/apply, CMake GUI run with MinGW generator, cache skip, consent dialogs, path layout, compiler lock **(S)** |
| **Not solved until W1** | Whether entire stack builds cleanly with **CB MinGW only** (no MSYS2 pkg-config on PATH) **(OQ)** |

---

## 2. Product contract **(P)**

Identical intent to user task §1:

- Installed CB only; **CMD**-sufficient environment; **no** Python/PowerShell as mandatory build tools.
- **No** MSVC / MSYS2 / vcpkg / GISInternals.
- **C++ API** (`gdal.h`, OGR classes), not `LoadLibrary` on foreign MSVC DLLs.
- First project may take long; **subsequent** projects skip rebuild when install contract matches.

---

## 3. Existing wizard infrastructure **(S)**

### 3.1 Squirrel bindings (`wiz.cpp` → `Wizard.*`)

All listed below are **already bound** on **`__WXMSW__`** **(S)** unless noted.

| Binding | C++ entry | Arguments (script) | Returns |
|---------|-----------|-------------------|---------|
| **WinSdkCompiler** | `ProbeWinSdkCompiler` | `(compilerId)` | `works`, `master`, `executable`, `version`, `machine`, `ucrt` |
| **WinSdkTree** | `QueryWinSdkTree` | `(libraryId)` | `state` missing\|installed, `prefix`, `nested` |
| **WinSdkStage** | `StageWinSdk` | `url, sha256, libraryId, markers, explanation, confirmLabel` | `success`, `prefix`, `output` |
| **WinSdkPlace** | `PlaceWinSdkSource` | `libraryId, stagedPrefix, sourceLeaf` | moves tree under `%LOCALAPPDATA%\codeblocks\<sourceLeaf>` |
| **WinSdkPublish** | `PublishWinSdk` | zip libraries → `sdk\<id>\<edition>` | **not** primary for GDAL stack |
| **WinGitProbe** / **WinGitTry** | `ProbeWinGit` / `ProbeWinGitPath` | optional path | `access`, `executable`, version |
| **WinGitClone** | `CloneWinGitRepository` | `url, tag, destination, explanation, confirmLabel` | `success`, `cancelled` — `git clone --branch <tag> --depth 1` **(S)** `wingit.h` |
| **WinCMakeProbe** / **WinCMakeTry** | `ProbeWinCMake` | optional path | saved `/windows/cmake/executable` |
| **WinCMakePaths** | `ResolveWinCMakePaths` | `sourceLeaf, installLeaf` | `root, source, build, install` — fixed children of `%LOCALAPPDATA%\codeblocks` **(S)** |
| **WinCMakeConfigure** | `ConfigureWinCMake` | `source, build, install, buildType, explanation, confirmLabel` | **FLTK-only** argv **(S)** `wincmake.h` |
| **WinCMakeBuild** / **Install** | `BuildWinCMake` / `InstallWinCMake` | build dir, install prefix | generic CMake `--build` / `install` |
| **WinDepConfigure** | `ConfigureWinDep` | `libraryId, source, build, install, explanation, confirmLabel` | **Fixed** ids: `sdl2`, `assimp`, `pugixml`, `freetype`, `sqlite3` (**W1A**), `proj` (**W1B**) **(S)** |
| **WinDepBuild** / **Install** | `BuildWinDep` / `InstallWinDep` | `libraryId, build, install` | post-install file checks via `DepInstalled` **(S)** |
| **WinPatchProbe** / **Apply** | `ProbeMacPatch` / `ApplyMacPatch` | `patchId, sourceRoot, …` | known ids only **(S)** `macpatch.h` |
| **WinOgreTools** | `DescribeWinOgreTools` | `compilerId` | text report + embedded `*_prefix=` paths **(S)** |
| **WinOgreConfigure** | `ConfigureWinOgre` | source, build, install | loads `patches/ogre-14.6.3-win.options`, **`CMAKE_PREFIX_PATH`** = MinGW + dep prefixes **(S)** |
| **WinOgreBuild** / **Install** | | | validates OGRE DLL layout |
| **WinOgreNextAcquire** / **WinCMakeOgreNext** | | commit-pinned acquire + project cmake | **pattern reference** for multi-tree pins |

**ConfigManager keys **(S)**:** `/windows/cmake/executable`, `/windows/git/executable`, `/windows/sdk/<id>/root` (zip SDKs).

**macOS counterparts (for completeness, not v4.12.1 scope):** `MacBrew*`, `MacGit*`, `MacCMake*`, `MacPatch*` — same `ProbeMacPatch` implementation used by **WinPatch*** on Windows **(S)**.

### 3.2 Reference orchestration patterns **(S)**

#### A. OGRE dependency atom — `OgreWinAcquireLibrary` (`ogre/wizard.script` ~913–990)

```text
WinCMakePaths → optional WinSdkStage + WinSdkPlace OR existing source
→ optional WinPatchApply (assimp)
→ WinDepConfigure → WinDepBuild → WinDepInstall
→ validate header + import lib + DLL via script helpers
```

**Sequential prerequisite page** `OnLeave_OgreWinPrerequisites` installs **at most one** missing lib per leave; returns `false` to stay on page until user continues **(S)** — enforces **order** without parallel clones.

#### B. FLTK — separate configure/build/install **pages** (`fltk/wizard.script` ~598–666)

`WinGitClone` → `WinCMakeConfigure` → `WinCMakeBuild` → `WinCMakeInstall` with skip-if-`FLTKWinInstalled()` guards.

#### C. Zip SDK — SDL3/SFML/GLFW (`WinSdkStage` → `WinSdkPublish`)

Prebuilt **MinGW** binaries; **no** CMake. **Insufficient alone for GDAL** **(I)**.

### 3.3 What OGRE already solved vs GDAL **(I)**

| Problem | OGRE 14.6.3 **(S)** | GDAL stack **(P)** |
|---------|---------------------|---------------------|
| Tool discovery | `WinOgreTools`, compiler page lock | Same: **gcc/g++/mingw32-make** beside selected profile |
| CMake consent + log window | `RunCMake` | Reuse |
| Install prefix discipline | Fixed at configure | Same |
| Prefix path for dependents | `PrefixList(mingwRoot, {sdl2, assimp, …})` in `ConfigureWinOgre` | **Need equivalent** for `{zlib?, sqlite, geos, proj}` before GDAL |
| Patch policy | Known ids + sentinels | **Start upstream clean**; add ids only after **(R)** failures |
| Runtime DLLs | `AddCommandsAfterBuild` + `OgreWinStageSdkRuntime` | Copy **gdal, proj, geos_c, sqlite3, …** beside `.exe` |
| Reuse | Cache match + `DepInstalled` / `OgreWinLayout` | Extend **`DepInstalled`** + layout probes; **no new manifest until justified** **§5.3** |

---

## 4. GDAL dependency investigation **(U) + (P)**

### 4.1 Mandatory vs optional **(U)**

Per [GDAL 3.10 building from source](https://gdal.org/en/release-3.10/development/building_from_source.html):

| Component | Role | v4.12.1 stance **(P)** |
|-----------|------|-------------------------|
| **PROJ ≥ 6.3.1** | **Required** by GDAL | Build + install in stack |
| **SQLite3** | GeoPackage, SQLite driver, PROJ runtime **(U)** | **Required** in stack |
| **GEOS** | Geometry predicates (point-in-polygon, intersects) **(U)** | **Required** for demo quality |
| **zlib** | Common dependency | Build or use MinGW import lib **(OQ)** |
| **libcurl / libtiff / …** | Many raster/optional drivers | **Disable** for minimal profile **(P)** |
| **FileGDB (ESRI SDK)** | Proprietary | **Exclude** **(P)** |
| **OpenFileGDB** | No external SDK **(U)** | **Include** (built-in) |
| **GeoJSON / Shapefile** | Built-in defaults **(U)** | **Include** |

### 4.2 GDAL driver profile **(U) + (P)** — not verified until **W1 (R)**

**Target drivers (product):** OpenFileGDB, GeoJSON, ESRI Shapefile, GeoPackage.

| Driver | Upstream role **(U)** | CMake / build notes **(U)** | W1 check **(R)** |
|--------|----------------------|-----------------------------|------------------|
| **GeoJSON** | Built-in vector driver | With `OGR_BUILD_OPTIONAL_DRIVERS=OFF`, CMake **still defaults GeoJSON ON** (exception in `ogr/ogrsf_frmts/CMakeLists.txt`) | `ogrinfo --formats` contains `GeoJSON` |
| **ESRI Shapefile** | Built-in (`SHAPE`) | Same exception pattern for **Shape** driver | `ESRI Shapefile` in format list |
| **OpenFileGDB** | **No ESRI FileGDB SDK** — distinct from proprietary **FileGDB** driver **(U)** | Separate optional driver; CMake id **`OGR_ENABLE_DRIVER_OPENFILEGDB`** **(U)** (confirm exact symbol in pinned GDAL tree) | `OpenFileGDB` in format list after minimal configure |
| **GeoPackage** | Vector **GPKG** via SQLite **(U)** | Controlled by **`OGR_ENABLE_DRIVER_GPKG`**; requires **`GDAL_USE_SQLITE3=ON`** and SQLite installed **(U)**; raster side of GPKG may pull extra codecs **(U)** — vector-only demo may still need only SQLite + GEOS for geometry **(OQ)** |

**Proposed minimal GDAL CMake options **(P)** — starting point only, **not** claimed working:

```text
-DGDAL_BUILD_OPTIONAL_DRIVERS=OFF
-DOGR_BUILD_OPTIONAL_DRIVERS=OFF
-DGDAL_USE_GEOS=ON
-DGDAL_USE_SQLITE3=ON
-DOGR_ENABLE_DRIVER_GPKG=ON
# After first CMake run, may need -UGDAL_ENABLE_DRIVER_* -UOGR_ENABLE_DRIVER_*
# to reset driver cache (U) GDAL docs
```

Explicit **`OGR_ENABLE_DRIVER_GEOJSON`** / **`SHAPE`** may be redundant **(I)** given built-in exceptions **(U)** but harmless **(OQ)**. **`OGR_ENABLE_DRIVER_OPENFILEGDB=ON`** should be set explicitly if optional drivers are globally off **(P)**.

**Do not** claim this profile works until **W1** records native configure + **driver-registration checks** **§9.3**.

### 4.3 Version candidates **(OQ)** — not approved pins

Maintainer must approve **exact** tags/archives before W1. Below: **families**, **illustrative** versions from W0 desk research **(U)**, and **selection criteria** — not commitments.

| Component | Release family **(P)** | Illustrative candidate **(OQ)** | Notes **(U)/(OQ)** |
|-----------|------------------------|--------------------------------|---------------------|
| **zlib** | 1.3.x | 1.3.1 | Upstream supports CMake; may be skipped if MinGW zlib suffices **(OQ3)** |
| **SQLite** | 3.11+ required by PROJ **(U)** | **3.55.0** amalgamation (**W1A pin** — **§9.4**) | Official zip + Code::Blocks CMake adapter **§4.6** / **§9.4** |
| **PROJ** | 9.x **(U)**; CMake **≥ 3.22.1** **(U)** | **9.6.2** git tag (**W1B pin** — **§9.5**) | `EXE_SQLITE3`, `proj.db` build **§4.7** / **§9.5** |
| **GEOS** | 3.13.x **(U)** | e.g. **3.13.0** | C++14 **(U)**; **no PROJ dependency** **(U)** |
| **GDAL** | 3.10+ doc branch used in W0 **(U)**; newer stable exists | **3.10.x** *vs* **3.11+ / 3.12.x** **(OQ)** | **C++17** since 3.9 **(U)**; GISInternals **3.12.1** proves Windows *functionality* only **(INS)** — **not** an implementation pin; prefer newest stack that **W1** proves with **MinGW** |

**Selection criteria **(P)** for maintainer pin approval:**

1. Native **MinGW-w64** build of full chain without MSVC/MSYS2 **(R)** W1.
2. GDAL ↔ PROJ ABI compatibility per upstream release notes **(U)**.
3. CMake feature set (PROJ SQLite executable requirement, GDAL driver CMake resets).
4. Support horizon / churn cost — **not** “pick oldest because easier” **(P)**.

### 4.4 Upstream dependency graph **(U)** vs wizard build order **(P)**

Two distinct concepts:

#### A. Actual upstream edges **(U)**

```text
zlib ──(optional, profile-dependent)──> GDAL / PROJ / GEOS
SQLite ──────────────────────────────> PROJ (mandatory)
SQLite ──────────────────────────────> GDAL (when GDAL_USE_SQLITE3 / GPKG)
PROJ ────────────────────────────────> GDAL (mandatory)
GEOS ──(optional)───────────────────> GDAL when GDAL_USE_GEOS=ON
```

**GEOS does not depend on PROJ.** **PROJ does not depend on GEOS.** Do **not** document GEOS as downstream of PROJ.

#### B. Chosen wizard install sequence **(P)**

Still **one component at a time** (OGRE pattern **(S)**), respecting **only real edges**:

```text
[CB MinGW]
  → zlib?          (OQ — only if profile/w1 needs it)
  → SQLite         (complete stage: §4.6–§4.7)
  → PROJ           (requires finished SQLite stage)
  → GEOS           (independent of PROJ; GEOS↔PROJ order is sequencing convenience only)
  → GDAL           (requires PROJ; GEOS + SQLite per CMake options)
```

**GEOS may be built before or after PROJ** once SQLite is done **(P)**; only **GDAL configure** must run after **PROJ**, **GEOS** (if enabled), and **SQLite** prefixes are installed and validated.

**Forbidden:** clone-all → build-all. Each stage: acquire → (patch) → configure → build → install → **validate** → then configure dependents.

**Enforcement **(S)+(P)**:**

1. Single Squirrel function **`GdalWinAcquireDependency(libraryId, …)`** cloned from **`OgreWinAcquireLibrary`**.
2. Prerequisite wizard page **`OnLeave_GdalWinPrerequisites`** walks the graph **one node per forward** (OGRE pattern).
3. C++ **`ConfigureWinDep`** extension: for each new `libraryId`, set **`CMAKE_PREFIX_PATH`** to `PrefixList(mingwRoot, { prior install dirs })` where prior dirs are resolved from **fixed install leaves** under `CodeBlocksRoot()` — same technique as `DescribeWinOgreTools` **(S)**.

### 4.5 Concrete infrastructure gaps **(P)** — not new frameworks

| Gap | Evidence | Remediation **(P)** |
|-----|----------|---------------------|
| **`WinDep` library ids** | OGRE deps + **`sqlite3` (W1A)** **(S)** `DepIdOk` | **Extend** further for `proj`, `geos`, … — same file as OGRE deps |
| **GDAL configure** | No `gdal` in `ConfigureWinDep` | Add **`ConfigureWinGdal` / Build / Install`** mirroring **`ConfigureWinOgre`** + **`patches/gdal-<ver>-win.options`** **(S)** pattern of `ogre-14.6.3-win.options` |
| **Prefix chaining** | `ConfigureWinDep` sets `CMAKE_PREFIX_PATH` to **MinGW only** **(S)** L3234 | When extending deps, append **installed** prefix paths computed from known leaves (ogre already does this for final target only) |
| **SQLite build** | No Autotools helper in repo **(S)**; official amalgamation is **not** CMake-upstream **(U)** | **§4.6** — likely **local CMake adapter** + extended **`WinDepConfigure`**, or autoconf **only if** W1 demonstrates a gap adapter cannot cover **(OQ)** |
| **PROJ `EXE_SQLITE3`** | Not in current `WinDep` | Extended **`ConfigureWinDep`** for `proj`: pass **`-DEXE_SQLITE3=...`** **(U)** |
| **Validation** | `DepInstalled` checks generic include+lib+dll **(S)** | **Per-lib contracts** **§4.7–§5.3**; GDAL driver list **(R)** W1 |
| **Stack “complete” marker** | Zip SDK: `_cb_provenance.txt` + cfg **(S)** | **§5.3** — reuse existing checks first; dedicated manifest **(OQ)** |
| **Patches** | None identified in W0 | **Zero** until W1 failure **(user policy)** |

**No new Git/CMake/install helpers** unless W1 shows e.g. `WinDepConfigure` cannot accept required GDAL `-D` list — then prefer **options file + loader** exactly like OGRE **(S)** before any new API.

### 4.6 SQLite — official distribution vs build mechanism **(U) + (P)**

SQLite upstream is **not** a CMake-first project. W0 must **not** assume the official amalgamation ships a maintained upstream **`CMakeLists.txt`**.

| Artifact | What it is **(U)** | Relevance **(P)** |
|----------|-------------------|-------------------|
| **`sqlite3.c` / `sqlite3.h` amalgamation** | Single-file library implementation **([howtocompile](https://www.sqlite.org/howtocompile.html))** | Primary library source; compile with `gcc -shared sqlite3.c` for DLL **(U)** or static `.a` via custom rules |
| **`shell.c` + amalgamation** | Official CLI sources (**three** files) **(U)** | **`sqlite3.exe`** built by compiling `shell.c` with `sqlite3.c` **(U)** — not a separate download |
| **`sqlite-autoconf-*.tar.gz`** | Autoconf bundle | Official Unix path: `./configure && make && make install` **(U)**; Windows MSVC uses `nmake /f Makefile.msc` **(U)** |
| **Prebuilt amalgamation zip** (`sqlite-amalgamation-*.zip` on sqlite.org) | Packaged `sqlite3.c` / `sqlite3.h` (+ typically `shell.c`) **(U)** | Fits wizard **stage + place** pattern **(S)** without git |
| **Third-party CMake wrappers / forks** | Community projects wrapping amalgamation | **Not selected in W0** — choosing a fork merely for CMake is **out of scope** **(OQ)** unless maintainer explicitly approves |

**Repository fact **(S)**:** wizard has **`WinCMake*`** and extended **`WinDepConfigure`**, but **no** generic Autotools `./configure` helper (unlike macOS `MacBrew*`).

**Proposed v4.12.1 approach **(P)** — implementation deferred:

1. Acquire **official** amalgamation (zip or autoconf tarball) — **unmodified** upstream source.
2. Build through **`WinDepConfigure` / `Build` / `Install`** by pointing CMake at a **small local build adapter** (wizard resource tree): a minimal `CMakeLists.txt` that compiles unmodified `sqlite3.c`, builds **`sqlite3` executable** from `shell.c`, and installs headers, import library, DLL, and `bin/sqlite3.exe`. This is **not** an upstream compatibility patch; it is a **Code::Blocks-side build adapter** only.
3. **Alternative **(OQ)**:** drive **`sqlite-autoconf`** with MinGW `configure` if **W1** shows the adapter is inferior — would still require a **new** orchestration path unless folded into maintainer harness only.

**W1A** implements the adapter (**§9.4**). Autoconf on MinGW remains **(OQ)**.

### 4.7 Stage validation contracts (SQLite → PROJ → …) **(U) + (P)**

PROJ **9.5.1** CMake **(U)** (`CMakeLists.txt`):

- **`find_package(SQLite3 REQUIRED)`** — needs **headers** + **import/static library** (CMake `SQLite3` target).
- **`find_program(EXE_SQLITE3 sqlite3)`** — **fatal if missing at configure time** **(U)**.
- **Build time:** `data/CMakeLists.txt` runs **`generate_proj_db.cmake`** with **`-DEXE_SQLITE3=${EXE_SQLITE3}`** to create **`proj.db`** **(U)** — the **`sqlite3` executable**, not only the library, is required for a successful PROJ **build**, not only at install.

| Artifact | Needed by PROJ **(U)** | SQLite stage must install **(P)** | Checked before PROJ configure **(P)** |
|----------|----------------------|----------------------------------|----------------------------------------|
| `sqlite3.h` | `find_package(SQLite3)` | `include/sqlite3.h` (or equivalent) | `DepInstalled` extension |
| `libsqlite3` | link + CMake package | `lib/libsqlite3.dll.a` (+ `bin/sqlite3.dll` for shared) | `DepInstalled` extension |
| **`sqlite3.exe`** | configure **`EXE_SQLITE3`** + **build** `proj.db` | `bin/sqlite3.exe` on `PATH` or pass **`-DEXE_SQLITE3=<abs path>`** in extended **`ConfigureWinDep`** **(U)** | explicit probe **(P)** |
| Runtime DLL | PROJ run + GDAL | `sqlite3.dll` in install `bin/` | `DepDllPresent` pattern **(S)** |

**Version note **(U)**:** PROJ requires **SQLite ≥ 3.11**; newer PROJ families may add constraints — re-check when pins are approved **(OQ)**.

**Other stages (sketch) **(P)** — details finalized in W1 **(R)**:**

| `libraryId` | Beyond generic `DepInstalled` **(S)** |
|-------------|----------------------------------------|
| `zlib` | import lib + DLL if built as shared |
| `proj` | `share/proj/proj.db`, PROJ DLL, import lib; configure must not start unless SQLite contract **§4.7** passes |
| `geos` | `include/geos_c.h`, `geos_c.dll`, import lib — **no** `proj.db` requirement |
| `gdal` | `include/gdal.h`, `gdal.dll`, import lib; **`ogrinfo --formats`** driver checks **§9.3** **(R)** |

---

## 5. Installation layout and reuse **(P)**

### 5.1 Directory naming **(P)** — under `%LOCALAPPDATA%\codeblocks\`

Leaf names should embed **maintainer-approved** version strings **§4.3** — examples only:

| Leaf | Example (illustrative **(OQ)**) |
|------|----------------------------------|
| `zlib-<pin>` | `zlib-1.3.1` |
| `sqlite-<pin>` | `sqlite-3.55.0` |
| `proj-<pin>` | `proj-9.6.2` |
| `geos-<pin>` | `geos-3.13.0` |
| `gdal-<pin>` | `gdal-3.10.3` |
| `*-source-*` | sibling source trees + `build-codeblocks` |

Matches **`ResolveWinCMakePaths`** contract **(S)**.

### 5.2 Reuse rules **(P)**

| Check | Purpose |
|-------|---------|
| **`DepInstalled`** (extended per lib) **(S)** | Headers, import libs, required DLLs **§4.7** |
| **CMake cache** | `ConfigureWinDep` skips when `CMAKE_INSTALL_PREFIX`, **Release**, and **`CMAKE_C_COMPILER`** match selected `gcc.exe` **(S)** `wincmake.cpp` |
| **OGRE-style options match** | For GDAL, compare cache to `patches/gdal-*-win.options` like **`LoadOgreWinOptions`** **(S)** |
| **Layout probes** | Script helpers mirroring **`OgreWinInstalled`** for GDAL prefix **(P)** |
| **Compiler / arch lock** | Same gcc path + `x86_64-w64-mingw32` as OGRE wizard **(S)** |
| **Incomplete chain** | Missing `proj.db`, missing `sqlite3.exe`, or GDAL without proj prefix → treat as **not installed**; offer repair **(P)** |

Do **not** rebuild when **install artifacts + cache** already match **(S)** — no separate manifest required for that decision.

### 5.3 Installation validation vs completion manifest **(S) + (OQ)**

**Existing mechanisms already record or infer state **(S)**:**

| Mechanism | What it proves |
|-----------|----------------|
| **`DepInstalled(libraryId, install)`** | Per-library header + import lib (+ DLL for shared deps) **(S)** |
| **`ConfigureWinDep` cache skip** | Prefix, Release, compiler path **(S)** |
| **`DescribeWinOgreTools` / `*_prefix=`** | Embeds resolved install paths in wizard report **(S)** |
| **`OgreWinInstalled` / layout checks** | OGRE DLL + plugin layout in script **(S)** |
| **`PublishWinSdk` → `_cb_provenance.txt` + cfg** | Zip SDK edition note + saved root **(S)** `winsdk.cpp` — pattern for **prebuilt** drops, not the GDAL source-build chain |
| **Pinned script constants + directory leaf names** | Intended tag/version **(P)** — wizard script is source of truth until extended |

**Open design decision **(OQ)**:** a dedicated **stack completion manifest** (JSON/marker) is **not** authorized in W0. Introduce one in W1+ **only if** maintainer proves gaps that **cannot** be covered by:

- extended **`DepInstalled`** + SQLite **`sqlite3.exe`** probe,
- **`proj.db`** presence,
- GDAL layout probe,
- cache/options comparison,
- and script-side pin constants.

**No manifest implementation** in W0/W1 planning.

### 5.4 Source acquisition **(P)**

| Library | Mechanism **(P)** |
|---------|-------------------|
| GDAL, PROJ, GEOS, zlib | **Release `.tar.gz`** via **`WinSdkStage`** + **`WinSdkPlace`** **(S)** (hashes in script) **or** **`WinGitClone`** on release tag **(S)** |
| SQLite | Official **`sqlite-amalgamation-*.zip`** and/or **`sqlite-autoconf-*.tar.gz`** **(U)** — see **§4.6** |

---

## 6. Windows runtime strategy **(P)**

**Problem class:** GISInternals MSVC GDAL needed PATH; native MinGW build must run from **Start Menu** CB without global PATH surgery **(user req)**.

| Topic | Approach **(P)** |
|-------|------------------|
| **DLL search** | Post-build **`copy /Y`** of dependent DLLs into `$(TARGET_OUTPUT_DIR)` — **SFML/OGRE pattern** **(S)** |
| **Expected DLL set** | `gdal.dll`, `proj_*.dll`, `geos_c.dll`, `sqlite3.dll`, `zlib1.dll`, possibly `libwinpthread-1.dll` from compiler **(OQ)** |
| **PROJ_DATA** | Copy `share/proj/proj.db` (+ minimal support files) to `$(TARGET_OUTPUT_DIR)\proj\` or project `data\`; set target **execution env** `PROJ_DATA=$(PROJECT_DIR)\proj` **(P)** — verify CB Run sets env **(R)** |
| **GDAL_DATA** | May be optional for GeoJSON-only **(OQ)**; if required, same bundle pattern **(R)** |
| **Working directory** | CB Run typically project dir **(I)**; sample uses relative `regions.geojson` |

**W2 gate:** Run **without** manual PATH edits **(R)**.

---

## 7. Generated project **(P)**

| Item | Mechanism **(S)** reference |
|------|------------------------------|
| Include / lib | Absolute paths into `gdal-*` install **(FLTK)** |
| Link | `-lgdal` + transitive `-lproj` … as needed **(OQ)** |
| C++ standard | **-std=gnu++17** or later **(U)** GDAL 3.9+ |
| DLL copy steps | `AddCommandsAfterBuild` **(OGRE/SFML)** |
| Templates | `gdal/files/main.cpp`, bundled `regions.geojson` |
| Registration | `config.script` new wizard entry **(future)** |

---

## 8. Example application specification **(P)**

(Same as [versioning_plan_v4_12.md §3](versioning_plan_v4_12.md).)

**Planned test points **(P)** (fictional CRS, integers):

| Point | Expected **(P)** |
|-------|------------------|
| (200, 200) | `ALPHA` |
| (600, 200) | `BRAVO` |
| (200, 700) | `CHARLIE` |
| (50, 50) | `NONE` |
| (500, 400) | boundary case — document **(R)** |

Console sample line format: `Point (x, y) -> region_id`.

---

## 9. Milestones **(P)**

```text
W0 Architecture + this document
  → W1 Native dep build feasibility (maintainer harness, one chain)
  → W2 GDAL C++ runtime proof (demo exe, no wizard)
  → W3 Wizard script + templates + SetupProject
  → W4 First-use provisioning + reuse in wizard UI
  → W5 E2E on installed distribution + README.windows.md
```

**W2 is a hard gate:** no wizard UX until a **non-wizard** test program links **`gdal.dll`** and runs point-in-polygon **(P)**.

### 9.1 Milestone table

| Milestone | Objective | Implementation scope **when authorized** | Verification | Stop condition |
|-----------|-----------|---------------------------------------------|--------------|----------------|
| **W0** | Planning | Docs only | This file + v4.12 outline | — **DONE (plan)** |
| **W1** | Native **build feasibility** (deps + GDAL) | **Extend** `WinDep*` / `ConfigureWinGdal`; optional maintainer harness **(P)** using same C++ backends | **§9.3** — four acceptance buckets; **no** wizard UX | Any stage fails after **observed** patch attempt |
| **W2** | **Runtime gate** (separate from W1) | Console test `.cpp` + CB project against **W1 install prefix** | GeoJSON point-in-polygon **§8**; DLLs co-located; Run without PATH surgery | Cannot Run from plain CB launch |
| **W3** | Wizard integration | `gdal/wizard.script`, `xrc`, register | New project builds | — |
| **W4** | Provisioning UX | Prerequisite pages, reuse, repair | Second project skips clone | — |
| **W5** | Ship readiness | README index | **INS-A** class installer **(P)** | — |

### 9.2 W0 acceptance criteria **(P)**

| # | Criterion |
|---|-----------|
| 1 | `plans/versioning_plan_v4_12.md` and `plans/versioning_plan_v4_12_1.md` exist |
| 2 | Existing **Wizard.Win*** interfaces documented **§3** with **(S)** anchors |
| 3 | GDAL compose strategy = **OGRE sequencing + WinDep/WinOgre extensions**, not new framework **§4.5** |
| 4 | Dependency order **§4.4** + driver profile **§4.2** recorded |
| 5 | Runtime strategy **§6** addresses PROJ_DATA / DLL copy |
| 6 | **No** source/build/patch changes in repo |
| 7 | Maintainer approves pins **§4.3** before W1 |
| 8 | Planning corrections **§4.6–§5.3**, **§9.3** incorporated (SQLite build, PROJ/`sqlite3.exe`, graph, drivers, manifest **OQ**) |

### 9.3 W1 acceptance criteria **(P)** — native feasibility, not runtime demo

W1 establishes that the **MinGW stack can be built and installed in sequence**. It does **not** replace **W2** (application links and runs).

| Bucket | Pass when **(R)** |
|--------|-------------------|
| **A. Dependency installation** | zlib (if built), **SQLite** **§4.7**, **PROJ**, **GEOS** each: configure → build → install without manual PATH/MSYS2 pkg-config hacks **(OQ1)** |
| **B. GDAL installation** | GDAL configures with chained **`CMAKE_PREFIX_PATH`**, builds, installs to expected leaf |
| **C. Artifact validation** | Per **§4.7**: files present (`proj.db`, import libs, DLLs); caches match compiler; incomplete chain rejected |
| **D. Driver registration** | Installed **`ogrinfo`** (or equivalent) lists **GeoJSON**, **ESRI Shapefile**, **OpenFileGDB**, **GeoPackage** — proves **§4.2** CMake profile for **pinned** GDAL version **(R)**; failures block W2 |

**W1 does not require** the fictional GeoJSON demo executable — that is **W2**.

**W1 milestone status:** **not complete** — **W1A (SQLite)** and **W1B (PROJ)** are recorded below; GEOS, GDAL, and driver checks remain **(R)**.

**Native stack progress (MinGW 14.2.0):**

```text
Code::Blocks MinGW GCC 14.2.0
           |
           v
SQLite 3.55.0   [W1A COMPLETE — §9.4]
           |
           v
PROJ 9.6.2      [W1B COMPLETE — §9.5]
           |
           v
GEOS / GDAL     [later W1 stages]
```

### 9.4 W1A — SQLite3 native MinGW feasibility **(R)** — 2026-12-25

Bounded implementation: official amalgamation + extended **`WinDep*`** + local CMake adapter. **No** PROJ/GEOS/GDAL, **no** wizard UI. **PROJ compatibility not demonstrated** in W1A.

#### Upstream pin

| Field | Value |
|-------|--------|
| Version | **3.55.0** (encoding **3550000**) |
| Archive | `sqlite-amalgamation-3550000.zip` |
| URL | `https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip` |
| SHA256 | `C3408626159420E3096FF78825648787EB92E3E1250ECBAE1EA096CFEB1FD782` |
| Zip layout | `sqlite-amalgamation-3550000/` → `sqlite3.c`, `sqlite3.h`, `shell.c`, `sqlite3ext.h` |
| Pin file | `src/plugins/scriptedwizard/resources/gdal/sqlite-3.55.0-amalgamation.pin.txt` |

#### Toolchain (observed)

| Item | Value |
|------|--------|
| `gcc` | `D:\Program Files\CodeBlocks\MinGW\bin\gcc.exe` |
| Version | **14.2.0** |
| Triplet | `x86_64-w64-mingw32` |
| `cmake` | **3.31.5** (bundled with Code::Blocks MinGW) |
| Build type | **Release** |
| Adapter flags | `SQLITE_API=__declspec(dllexport)` on shared `sqlite3` target (MinGW DLL export) |

#### Paths (`ResolveWinCMakePaths` leaves)

| Role | Path |
|------|------|
| Root | `%LOCALAPPDATA%\codeblocks` → `C:\Users\thoma\AppData\Local\codeblocks` |
| Source leaf | `sqlite-3.55.0-source` (amalgamation files at leaf root after zip flatten) |
| Build | `sqlite-3.55.0-source\build-codeblocks` |
| Install | `sqlite-3.55.0` |

#### Files changed

| Path | Change |
|------|--------|
| `src/plugins/scriptedwizard/wincmake.cpp` | `libraryId` **`sqlite3`**: `DepIdOk`, `DepTitle`, `DepInstalled`, `ConfigureWinDep` (`SQLITE3_AMALGAMATION_DIR`, cache skip, `CMakeArgumentPath`) |
| `src/plugins/scriptedwizard/resources/gdal/sqlite3-cmake/CMakeLists.txt` | Minimal adapter (shared lib + `sqlite3.exe`, install rules) |
| `src/plugins/scriptedwizard/resources/gdal/sqlite-3.55.0-amalgamation.pin.txt` | Reproducible upstream pin |
| `src/plugins/scriptedwizard/resources/gdal/Makefile.am` | Install adapter + pin under `templates/wizard/gdal` |
| `src/plugins/scriptedwizard/resources/Makefile.am` | `SUBDIRS` += `gdal` |
| `src/plugins/scriptedwizard/resources/gdal/maintainer/w1a-sqlite3-verify.bat` | Maintainer harness (configure/build/install/tests) |
| `src/plugins/scriptedwizard/resources/gdal/maintainer/w1a-sqlite-link.c` | Native link smoke program |

#### Installed artifacts (verified)

```
include/sqlite3.h
lib/libsqlite3.dll.a
bin/sqlite3.dll
bin/sqlite3.exe
```

#### Verification commands

From repo (maintainer harness):

```bat
src\plugins\scriptedwizard\resources\gdal\maintainer\w1a-sqlite3-verify.bat
```

Manual equivalents:

```bat
"%LOCALAPPDATA%\codeblocks\sqlite-3.55.0\bin\sqlite3.exe" -version
"%LOCALAPPDATA%\codeblocks\sqlite-3.55.0\bin\sqlite3.exe" %TEMP%\t.db "CREATE TABLE t(v INT); INSERT INTO t VALUES(42); SELECT v FROM t;"
set PATH=%LOCALAPPDATA%\codeblocks\sqlite-3.55.0\bin;D:\Program Files\CodeBlocks\MinGW\bin;%PATH%
gcc maintainer\w1a-sqlite-link.c -I"%LOCALAPPDATA%\codeblocks\sqlite-3.55.0\include" -L"%LOCALAPPDATA%\codeblocks\sqlite-3.55.0\lib" -lsqlite3 -o %TEMP%\cb-w1a-sqlite-link.exe
%TEMP%\cb-w1a-sqlite-link.exe
```

#### Observed results (2026-12-25)

| Test | Result |
|------|--------|
| `sqlite3.exe -version` | `3.55.0 2026-12-07 … (64-bit)` |
| DB smoke | `SELECT v` → `42` |
| Link test | `v=7`, exit **0** |
| Re-run harness | Configure/build/install **up-to-date** (~6 s total; no `sqlite3.c` recompile) |
| Incomplete install | With `sqlite3.exe` renamed away, `DepInstalled`-style probe reports missing exe |
| Zip SHA256 | Matches pin when fetch staging zip present |

#### Compatibility corrections

1. **CMake `-D` paths:** `SQLITE3_AMALGAMATION_DIR` must use forward slashes (or `file(TO_CMAKE_PATH)` in adapter) — raw `C:\Users\…` breaks on `\U` **(S)** existing `CMakeArgumentPath` used in `ConfigureWinDep`.
2. **DLL name:** MinGW defaulted to `libsqlite3.dll`; adapter sets `PREFIX ""` / `OUTPUT_NAME sqlite3` so **`DepDllPresent(..., sqlite3.dll)`** passes.

**Effect on existing `WinDep` callers:** SDL2/Assimp/pugixml/FreeType unchanged; only new `sqlite3` id and shared helpers.

#### W1A acceptance criteria **(task §10)**

| # | Criterion | Result |
|---|-----------|--------|
| 1 | Official SQLite pinned reproducibly | **PASS** |
| 2 | Native MinGW compile | **PASS** |
| 3 | `sqlite3.dll` installed | **PASS** |
| 4 | MinGW import library installed | **PASS** |
| 5 | `sqlite3.h` installed | **PASS** |
| 6 | `sqlite3.exe` installed and runs | **PASS** |
| 7 | DB create/query | **PASS** |
| 8 | Separate MinGW app links and runs | **PASS** |
| 9 | Installation reuse | **PASS** (incremental cmake/build/install; cache matches prefix/compiler/`SQLITE3_AMALGAMATION_DIR`) |
| 10 | Missing artifacts detected | **PASS** (`DepInstalled` logic mirrored in harness) |
| 11 | No MSVC/MSYS2/vcpkg | **PASS** |
| 12 | Reuses Code::Blocks `WinDep` / `WinCMake` infrastructure | **PASS** |

#### Limitations / next steps

- **Code::Blocks install** must ship `templates/wizard/gdal/sqlite3-cmake/` (via `make install` / package) before **`Sqlite3WinCMakeAdapterDirectory`** works inside a built IDE; W1A verification used **repo** adapter path in the maintainer harness.
- **`ConfigureWinDep` GUI cache skip** not exercised end-to-end in IDE (no GDAL wizard); logic matches other deps **(S)**.
- **PROJ** — exercised in **W1B §9.5**; SQLite layout satisfied **`find_package(SQLite3)`** and **`proj.db`** generation.

**W1A overall:** **PASS** — SQLite ready as input to a subsequent **PROJ** W1 stage.

### 9.5 W1B — PROJ native MinGW feasibility **(R)** — 2026-12-25

Bounded implementation: upstream **PROJ** CMake via extended **`WinDep*`** with **W1A SQLite** prefix chaining. **No** GEOS/GDAL, **no** wizard UI. **GDAL compatibility not demonstrated**.

#### Upstream pin

| Field | Value |
|-------|--------|
| Version | **9.6.2** |
| URL | `https://github.com/OSGeo/PROJ.git` |
| Tag | `9.6.2` |
| Commit | `7c3d4a1fa9c1d5a3941b5eaee7c8d149f5936f54` |
| Pin file | `src/plugins/scriptedwizard/resources/gdal/proj-9.6.2-git.pin.txt` |

#### Prerequisite

| Dependency | Install leaf | Contract |
|------------|--------------|----------|
| **SQLite 3.55.0 (W1A)** | `sqlite-3.55.0` | `DepInstalled(sqlite3)` including **`sqlite3.exe`** — used for **`generate_proj_db`** / **`proj.db`** |

#### Toolchain (observed)

Same as **§9.4** (GCC **14.2.0**, `x86_64-w64-mingw32`, CMake **3.31.5**, **Release**).

#### Paths

| Role | Leaf / path |
|------|-------------|
| Source | `proj-9.6.2-source` (git shallow clone) |
| Build | `proj-9.6.2-source\build-codeblocks` |
| Install | `proj-9.6.2` |

#### `ConfigureWinDep` profile (**proj**)

| CMake option | Value |
|--------------|--------|
| `CMAKE_PREFIX_PATH` | MinGW root + **`sqlite-3.55.0`** install |
| `SQLite3_INCLUDE_DIR` / `SQLite3_LIBRARY` | W1A `include` + `lib/libsqlite3.dll.a` |
| `EXE_SQLITE3` | W1A `bin/sqlite3.exe` |
| `ENABLE_TIFF` | **OFF** (no libtiff) |
| `ENABLE_CURL` | **OFF** |
| `BUILD_PROJSYNC` | **OFF** (requires Curl) |
| `BUILD_TESTING` | **OFF** |

Configure is **blocked** unless **`GdalSqliteInstall()`** passes (`wincmake.cpp`).

#### Files changed

| Path | Change |
|------|--------|
| `wincmake.cpp` | `libraryId` **`proj`**: `DepIdOk`, `DepTitle`, `DepInstalled` (`proj.h`, `libproj.dll.a`, `libproj_9.dll`, `proj.db`, `proj.exe`), `ConfigureWinDep` (prefix chain + SQLite + cache skip), `GdalSqliteInstall()` |
| `proj-9.6.2-git.pin.txt` | Git pin |
| `gdal/Makefile.am` | Dist pin |
| `maintainer/w1b-proj-verify.bat` | Configure/build/install + runtime smoke |

#### Installed artifacts (verified)

```
include/proj.h
lib/libproj.dll.a
bin/libproj_9.dll
share/proj/proj.db
bin/proj.exe (+ cs2cs, projinfo, …)
lib/cmake/proj/proj-config.cmake
```

#### Verification

```bat
src\plugins\scriptedwizard\resources\gdal\maintainer\w1b-proj-verify.bat
```

Observed: **`projinfo EPSG:4326`** lists WGS 84; **`cs2cs`** WGS84→WebMercator succeeds with **`PROJ_DATA`** = `share\proj` and SQLite/PROJ `bin` on `PATH`.

#### W1B acceptance (summary)

| Criterion | Result |
|-----------|--------|
| Native MinGW configure/build/install | **PASS** |
| Uses W1A SQLite (`find_package` + `EXE_SQLITE3` / `proj.db` build) | **PASS** |
| `DepInstalled`-style contract | **PASS** |
| Re-run harness (incremental) | **PASS** |
| Missing `proj.db` detected | **PASS** |
| No MSVC/MSYS2/vcpkg | **PASS** |
| Reuses `WinDep` / `WinCMake` | **PASS** |

#### Limitations

- **TIFF/CURL/projsync** disabled — some grid/network workflows unavailable **(OQ1)**.
- Runtime DLL is **`libproj_9.dll`** (upstream `PROJ_OUTPUT_NAME`); stage beside GDAL apps in **W2/W3**.
- **GEOS** and **GDAL** not started; **W1** bucket **A** still open for those components.

**W1B overall:** **PASS** — PROJ install ready for chained **GDAL** configure (after GEOS if enabled).

---

## 10. Risks and open questions

| ID | Topic | Notes |
|----|-------|-------|
| **OQ1** | MinGW without MSYS2 **pkg-config** on PATH | OGRE disables Qt find; PROJ may want **CURL** — disable **PROJ_NETWORK** / use sqlite-only grids **(P)** **(R)** |
| **OQ2** | Build time | First install may exceed user patience — progress text **(P)** |
| **OQ3** | zlib source vs `libz.dll.a` from MinGW | Decide in W1 **(R)** |
| **OQ4** | GEOS vs PROJ sequencing | Independent libs — order is wizard convenience only **§4.4**; W1 confirms no spurious CMake coupling **(R)** |
| **OQ5** | Windows execution env vars in CB | Does Run honor `SetExecutionParameters` env for `PROJ_DATA`? **(R)** |
| **OQ6** | Installer MinGW vs system `gcc` on PATH | Wizard must lock **selected profile** **(S)** OGRE pattern |
| **R1** | CRT mismatch | Same compiler for whole stack **(P)** |
| **R2** | DLL load order | Missing `libgcc_s_seh-1.dll` etc. **(S)** OGRE runtime staging lesson **v4_2.md** |

---

## 11. Decisions requiring maintainer approval **(P)**

1. **Exact version pins **§4.3** and tarball vs git tag acquisition (GDAL **3.10.x family vs newer**).
2. **SQLite build adapter vs autoconf** **§4.6**.
3. **Minimal driver set** and explicit **`OGR_ENABLE_DRIVER_OPENFILEGDB`** **§4.2**.
4. **Stack completion manifest** — adopt or defer **§5.3**.
5. **GEOS required** for v4.12.1 (recommended **yes** for demo).
6. **Whether zlib is built** or taken from MinGW.
7. **Accept boundary-point** semantics in acceptance tests **§8**.
8. **Authorization to start W1** (native builds) — **not granted** by this document.

---

## 12. Appendix — file locations **(S)**

| Area | Path |
|------|------|
| Win CMake/Git/SDK | `src/plugins/scriptedwizard/wincmake.{h,cpp}`, `wingit.{h,cpp}`, `winsdk.{h,cpp}` |
| Bindings | `src/plugins/scriptedwizard/wiz.cpp` ~2609–2968 |
| Patches/options | `src/plugins/scriptedwizard/resources/patches/` |
| OGRE orchestration | `src/plugins/scriptedwizard/resources/ogre/wizard.script` |
| FLTK orchestration | `src/plugins/scriptedwizard/resources/fltk/wizard.script` |
| GDAL / SQLite W1A resources | `src/plugins/scriptedwizard/resources/gdal/` (**§9.4**) |
| Zip SDK pattern | `src/plugins/scriptedwizard/resources/sdl3/wizard.script` |
| macOS brew pattern | `src/plugins/scriptedwizard/resources/opencv/wizard.script` |
| Overview index | `plans/versioning_plan.md` (to be updated when v4.12.x ships) |