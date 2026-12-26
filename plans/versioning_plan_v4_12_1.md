# Code::Blocks v4.12.1 — GDAL project wizard (Windows)

**Status: W0 planning complete (2026-12-24).** **W1 ACCEPTED (2026-12-26)** **§9.4–§9.7**. **W2 ACCEPTED (2026-12-26)** **§9.8**. **W3 ACCEPTED (2026-12-26)** **§9.9**. **W4A PLANNING COMPLETE (2026-12-26)** **§9.10** — implementation **not** started. **W5 not started.** Investigation host: Windows **10.0.26300**; toolchain **WinLibs GCC 14.2.0**, `x86_64-w64-mingw32`, **UCRT POSIX SEH** **(P)**. Maintainer/agent disk notes: repo root **`AGENTS.md`**.

**Architecture (unchanged):** compose existing **WinGit** / **WinPatch** / **WinCMake** / **WinDep** / **WinOgreConfigure** patterns and OGRE prerequisite sequencing **(S)** — not a new dependency framework.

**Guiding question:** can a user with **installed Code::Blocks** and the **bundled / installer-pinned MinGW-w64** toolchain run **File → New → Project → GDAL project → Build → Run** and get **point-in-polygon** results over a bundled **GeoJSON** file, using a **native MinGW-built GDAL C++** stack (not GISInternals MSVC), with **first-use provisioning** and **later reuse** under existing wizard conventions?

**Evidence tags:** **(S)** repository source read in tree; **(U)** GDAL/PROJ/GEOS upstream docs; **(INS)** investigator machine context; **(I)** technical inference; **(P)** proposed architecture; **(OQ)** open — needs **W1/W2 (R)**; **(R)** runtime milestone.

**macOS sibling:** [versioning_plan_v4_12.md](versioning_plan_v4_12.md) — **Homebrew `gdal`** (**2026-12-26**); **M2** same **kantone** reference (`/Users/thomasbraschler/git/kantone/src/Gdal`); wizard **§4.1** GeoJSON like **§8**.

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
| **WinDepConfigure** | `ConfigureWinDep` | `libraryId, source, build, install, explanation, confirmLabel` | **Fixed** ids: `sdl2`, `assimp`, `pugixml`, `freetype`, `sqlite3` (**W1A**), `proj` (**W1B**), `geos` (**W1C**) **(S)** |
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
| **GEOS** | 3.14.x **(U)** | **3.14.2** git tag (**W1C pin** — **§9.6**) | C++17 **(U)**; **no PROJ/SQLite dependency**; upstream CMake |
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
| `geos-<pin>` | `geos-3.14.2` |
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
| **Expected DLL set **(R) W2**** | Beside exe: `libgdal-37.dll`, `libproj_9.dll`, `libgeos_c.dll`, `libgeos.dll`, `sqlite3.dll`, plus selected compiler profile: `libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll` **§9.8** — **not** GDAL internal zlib as separate DLL |
| **PROJ_DATA** | **Not required** for W2 Swiss LV95 demo or W3 fictional GeoJSON **(R)** W2; do **not** set unconditionally in W3 **(P)** |
| **GDAL_DATA** | **Not required** for bundled GeoJSON-only demo **(P)**; add only if **(R)** shows otherwise at W3 |
| **Working directory** | CB Run uses project directory **(R)** W2; W3 sample loads `$(PROJECT_DIR)\regions.geojson` |

**W2 gate:** Run **without** manual PATH edits — **satisfied (2026-12-26)** **§9.8**.

---

## 7. Generated project **(P)**

| Item | Mechanism **(S)** reference |
|------|------------------------------|
| Include / lib | Absolute paths into `gdal-*` install **(FLTK)** |
| Link | `-lgdal` only for app **(R)** W2; transitive DLLs staged, not link **§9.8** |
| C++ standard | **-std=gnu++17** or later **(U)** GDAL 3.9+ |
| DLL copy steps | `AddCommandsAfterBuild` **(OGRE/SFML)** |
| Templates | `gdal/files/main.cpp`, bundled `regions.geojson` |
| Registration | `config.script` new wizard entry **(future)** |

---

## 8. Example application specification **(P)** — W3 product demo (not W2)

Shared with [versioning_plan_v4_12.md §3](versioning_plan_v4_12.md). **W2** used the **kantone** Swiss FGDB reference app **§9.8**; **W3** wizard ships this **fictional GeoJSON** console sample only.

### 8.1 Dataset `regions.geojson` **(P)**

| Field | Specification |
|-------|----------------|
| **Path** | Copied beside `main.cpp` into generated project root; opened as `regions.geojson` (working directory = project dir on CB Run) **(P)** |
| **CRS** | Unspecified / default geographic axes — **planar test coordinates** in **0–1000** integer range; **no** `PROJ` transform **(P)** |
| **Layer** | Single layer; W3 code uses `GetLayer(0)` after open **(P)** |
| **Feature count** | **3** polygons |
| **Property `region_id`** | `ALPHA`, `BRAVO`, `CHARLIE` (string, match output) |
| **Property `display_name`** | Human-readable labels (optional in output) **(P)** |

**Polygon geometry **(P)** — axis-aligned rectangles, interiors **non-overlapping**, 100-unit gap between ALPHA and BRAVO:

| `region_id` | Exterior ring (x,y) — closed loop |
|-------------|-----------------------------------|
| **ALPHA** | (100,100)→(400,100)→(400,400)→(100,400)→(100,100) |
| **BRAVO** | (500,100)→(800,100)→(800,400)→(500,400)→(500,100) |
| **CHARLIE** | (100,500)→(400,500)→(400,800)→(100,800)→(100,500) |

### 8.2 Program behavior **(P)**

- C++ **GDAL C++ API** (`GDALAllRegister`, `GDALOpenEx`, `OGRLayer`, `OGRFeature`, `OGRPoint`, `OGRGeometry::Intersects`).
- Fixed **in-code** test point table (same points as acceptance); **no** CLI args **(P)**.
- For each point: print one line per matching region: `Point (x, y) -> REGION_ID` **(P)**; if none: `Point (x, y) -> NONE`.
- **Intersection rule:** `OGRGeometry::Intersects` — **boundary points count as inside** **(U)** GEOS/OGR semantics **(P)**.
- **Multiple hits:** if a point intersects more than one polygon, print **all** matches sorted ascending by `region_id` **(P)** (stable, deterministic).
- **Errors:** missing `regions.geojson` or `GDALOpenEx` failure → message on `stderr`, exit **1** **(P)**.

### 8.3 Acceptance test points **(P)** — expected console output

| Point | Expected matches (sorted) | Notes |
|-------|---------------------------|--------|
| (200, 200) | `ALPHA` | Interior ALPHA |
| (600, 200) | `BRAVO` | Interior BRAVO |
| (200, 700) | `CHARLIE` | Interior CHARLIE |
| (50, 50) | `NONE` | Exterior all |
| (500, 400) | `BRAVO` | On BRAVO vertex / boundary; **not** ALPHA (ALPHA `x` ≤ 400) **(P)** |

W3 acceptance **§9.9.5** uses these exact expectations **(R)** at implementation time.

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

**W2 gate (historical):** no wizard UX until a **non-wizard** app links native GDAL and runs point-in-polygon — **passed 2026-12-26** **§9.8** (Swiss FGDB reference; **§8** GeoJSON remains **W3** scope).

### 9.1 Milestone table

| Milestone | Objective | Implementation scope **when authorized** | Verification | Stop condition |
|-----------|-----------|---------------------------------------------|--------------|----------------|
| **W0** | Planning | Docs only | This file + v4.12 outline | — **DONE** |
| **W1** | Native **build feasibility** (deps + GDAL) | **Extend** `WinDep*` / `ConfigureWinGdal`; maintainer harness **(S)** | **§9.3–§9.7** | Any stage fails after **observed** patch attempt — **ACCEPTED** |
| **W2** | **Runtime gate** (separate from W1) | Adapt **existing** kantone CB project (temp copy); not **§8** GeoJSON | **§9.8** | Cannot Run from plain CB launch — **ACCEPTED** |
| **W3** | Wizard integration | `gdal/wizard.script` + templates + registration **§9.9** | **§9.9.5** checklist | — **ACCEPTED** |
| **W4** | Provisioning UX | First-use download/build/reuse in wizard **§9.10** | **§9.10.12** checklist | **W4A COMPLETE** — **W4B INCOMPLETE** (impl. **§9.10.15**; **W4C–D NOT STARTED**) |
| **W5** | Ship readiness | README + installed-distribution gate | **INS-A** class installer **(P)** | — **NOT STARTED** |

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

**W1 milestone status:** **COMPLETE (ACCEPTED 2026-12-26)** — buckets **A–D** **§9.3** via **§9.4–§9.7**.

**W2 milestone status:** **ACCEPTED 2026-12-26** — **§9.8** (runtime application gate; **not** W3 wizard or **§8** GeoJSON bundle).

**W3 milestone status:** **ACCEPTED 2026-12-26** — **§9.9** (GDAL project wizard + **§8** GeoJSON bundle; **not** W4 provisioning).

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
GEOS 3.14.2     [W1C COMPLETE — §9.6]
           |
           v
GDAL 3.11.5     [W1D ACCEPTED — §9.7]
           |
           v
W2 runtime      [ACCEPTED — §9.8, kantone FGDB]
           |
           v
W3 wizard       [ACCEPTED — §9.9]
           |
           v
W4 provision    [W4A PLANNED — §9.10; W4B–D NOT STARTED]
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
- At **W1B** time, **GEOS** / **GDAL** were outstanding; completed **§9.6–§9.7** (**2026-12-26**).

**W1B overall:** **PASS** — PROJ install ready for chained **GDAL** configure (after GEOS if enabled).

### 9.6 W1C — GEOS native MinGW feasibility **(R)** — 2026-12-25

Bounded implementation: upstream **GEOS** CMake via **`WinDep*`** (`libraryId=geos`). **No** PROJ/SQLite coupling, **no** GDAL, **no** wizard UI, **no** custom CMake adapter. **GDAL compatibility not demonstrated**.

#### Version selection **(R)**

| Family | Notes |
|--------|--------|
| **3.13.x** | Older; C++14-era line in W0 notes — superseded for GDAL-stack C++17 alignment **(I)**. |
| **3.14.2** | **Selected** — stable 3.14 patch; **C++17** (matches GDAL/PROJ toolchain); upstream CMake; no extra deps for minimal shared build. |
| **3.15.x** | Newest; deferred to reduce churn before **W1D** GDAL pin is fixed **(OQ)**. |

#### Upstream pin

| Field | Value |
|-------|--------|
| Version | **3.14.2** |
| URL | `https://github.com/libgeos/geos.git` |
| Tag | `3.14.2` |
| Commit | `d12e0484591a6617029dd0883de5d4a6406e24db` |
| Pin file | `src/plugins/scriptedwizard/resources/gdal/geos-3.14.2-git.pin.txt` |

#### Toolchain (observed)

Same as **§9.4** (`D:\Program Files\CodeBlocks\MinGW\bin\gcc.exe` **14.2.0**, CMake **3.31.5**, **Release**).

#### Paths

| Role | Path (verified harness) |
|------|-------------------------|
| `CB_ROOT` | **`%LOCALAPPDATA%\codeblocks`** (on this host **symlinked** to **`D:\Users\thoma\AppData\Local\codeblocks`** — **`AGENTS.md`**) |
| Scratch `TEMP`/`TMP` | **`D:\Users\thoma\AppData\Local\Temp`** only (**not** profile `C:\...\Temp` — not symlinked) |
| Source | `geos-3.14.2-source` |
| Build | `geos-3.14.2-source\build-codeblocks` |
| Install | **`geos-3.14.2`** |

#### `ConfigureWinDep` profile (**geos**)

| CMake option | Value |
|--------------|--------|
| `BUILD_SHARED_LIBS` | **ON** |
| `BUILD_TESTING` | **OFF** |
| `BUILD_BENCHMARKS` | **OFF** |
| `BUILD_DOCUMENTATION` | **OFF** |
| `GEOS_BUILD_DEVELOPER` | **OFF** |

No `CMAKE_PREFIX_PATH` beyond MinGW (GEOS has **no** SQLite/PROJ dependency).

#### Installed artifacts (observed, MinGW)

```
include/geos_c.h
include/geos/geom/{Geometry,Polygon,Point}.h
lib/libgeos.dll.a
lib/libgeos_c.dll.a
bin/libgeos.dll
bin/libgeos_c.dll
lib/cmake/GEOS/geos-config.cmake
```

#### Files changed

| Path | Change |
|------|--------|
| `wincmake.cpp` | **`geos`**: `DepIdOk`, `DepTitle`, `DepInstalled` (both APIs), `ConfigureWinDep` + cache checks |
| `geos-3.14.2-git.pin.txt` | Git pin |
| `gdal/Makefile.am` | Dist pin |
| `maintainer/w1c-geos-*.cpp/c`, `w1c-geos-verify.bat`, `cb-agent-paths.bat` | Verification |
| `AGENTS.md` | Disk / temp / `CB_ROOT` guidance |

#### Geometry verification (fictional square)

Polygon `(100,100)–(300,300)`; points **P1** `(200,200)` interior, **P2** `(400,200)` exterior, **P3** `(100,200)` on boundary.

| Point | `contains` | `covers` | `intersects` | Intended class |
|-------|------------|----------|--------------|----------------|
| **P1** | true | true | true | interior |
| **P2** | false | false | false | exterior |
| **P3** | false | true | true | **boundary** (not interior) |

**Boundary semantics (OGC/GEOS):** `contains` is **false** for a point on the polygon boundary; `covers` is **true** (parent covers its boundary); `intersects` is **true**. Same for **C++** and **C API** tests.

#### C++ / C API tests (mandatory)

```bat
src\plugins\scriptedwizard\resources\gdal\maintainer\w1c-geos-verify.bat
```

Compile (representative):

```bat
g++ maintainer\w1c-geos-cpp-test.cpp -I"<install>\include" -L"<install>\lib" -lgeos -o <rundir>\w1c-geos-cpp-test.exe
gcc maintainer\w1c-geos-c-test.c -I"<install>\include" -L"<install>\lib" -lgeos_c -o <rundir>\w1c-geos-c-test.exe
```

Runtime: `PATH=<install>\bin;D:\Program Files\CodeBlocks\MinGW\bin` (no global PATH). DLLs loaded: **`libgeos.dll`**, **`libgeos_c.dll`**, plus MinGW **`libgcc_s_seh-1.dll`** / **`libwinpthread-1.dll`** / **`libstdc++-6.dll`** as needed.

**Observed:** both tests **PASS**, exit **0** (2026-12-25).

#### W1C acceptance criteria **(task §14)**

| # | Criterion | Result |
|---|-----------|--------|
| 1 | Official GEOS pinned reproducibly | **PASS** |
| 2 | Selected MinGW compiler | **PASS** |
| 3 | Configure | **PASS** |
| 4 | Build | **PASS** |
| 5 | Install | **PASS** |
| 6 | C++ headers + import lib | **PASS** |
| 7 | C API header + import lib | **PASS** |
| 8 | Both DLLs installed | **PASS** (`libgeos*.dll`) |
| 9 | C++ geometry test | **PASS** |
| 10 | C geometry test | **PASS** |
| 11 | Boundary semantics | **PASS** |
| 12 | Intended MinGW runtime | **PASS** |
| 13 | Installation reuse | **PASS** (incremental re-run) |
| 14 | Incomplete install detected | **PASS** (harness probes) |
| 15 | No forbidden toolchain | **PASS** |
| 16 | No unrelated wizard change | **PASS** |

#### Compatibility corrections

- MinGW installs shared libs as **`libgeos.dll`** / **`libgeos_c.dll`**; `DepInstalled` accepts those names (not only `geos.dll` / `geos_c.dll`).
- CMake package file is **`geos-config.cmake`** under `lib/cmake/GEOS/`.

#### Limitations

- C++ API triggers upstream **instability** `#warning` — expected; **C API** preferred for long-term GDAL-facing code **(U)**.
- Large GEOS **source/build trees** live under **`%LOCALAPPDATA%\codeblocks`** (symlinked to **`D:`** on this host). Agents must still avoid **`C:\...\Temp`** for scratch (**`AGENTS.md`**).

**W1C overall:** **PASS** — GEOS ready as input to **W1D GDAL** (consumed in **§9.7** acceptance **2026-12-26**).

---

### 9.7 W1D — GDAL 3.11.5 native MinGW stack **(R)** — **ACCEPTED 2026-12-26**

**Milestone record:** pin approved **2026-12-25**; **implemented** (repo backends + maintainer harness **§9.7.8**); **configured**; **built**; **installed**; **runtime verified**; **accepted** per **§9.7.9** mandatory steps. **No** upstream GDAL source patches. **W2** **§9.8** and **W3** **§9.9** are separate milestones.

**Distinction:** *Accepted* = mandatory §9.7.9 **(R)** steps **PASS** on maintainer host; optional probes **H** / **I** remain **NOT TESTED**; supplementary OpenFileGDB dataset read **PASS** (**§9.7.9** note).

#### 9.7.1 Recommended GDAL version **(P)** — **approved: 3.11.5**

| Field | Value |
|-------|--------|
| **Proposed pin** | **GDAL 3.11.5** |
| **Official source** | [https://github.com/OSGeo/gdal](https://github.com/OSGeo/gdal) |
| **Git tag** | `v3.11.5` → commit **`b8dacf7b440c946399210d04a60f7ae1aede63f4`** **(S)** `git ls-remote` 2026-12-25 |
| **Archive (preferred on Windows)** | Release asset **`gdal-3.11.5.tar.xz`** / **`gdal-3.11.5.tar.gz`** from [releases/tag/v3.11.5](https://github.com/OSGeo/gdal/releases/tag/v3.11.5) — avoids full-git checkout **long-path** failures on Windows **(INS)** |
| **SHA256** | **Not recorded** — verify at acquisition time **(P)** |
| **Upstream build baseline** | CMake **≥** minimum in `cmake/helpers/GdalCMakeMinimumRequired.cmake` on pinned tree; **C++17** default (`cmake/helpers/GdalCAndCXXStandards.cmake`) **(S)** v3.11.5 tree |

**Families considered:** 3.10.x, 3.11.x, 3.12.x (per task §5). **Not** auto-newest (**3.12.4**) or auto-oldest (**3.10.0**).

**Rationale for 3.11.5 (not 3.10.3 / 3.12.4):**

1. **PROJ 9.6.2** — upstream requires **PROJ ≥ 6.3** (`cmake/helpers/CheckDependentLibraries.cmake`) **(S)** v3.10.3 + v3.11.5; W1B install satisfies **9.6.2**.
2. **GEOS 3.14.2** — upstream recommends **GEOS ≥ 3.8** when `GDAL_USE_GEOS=ON` **(S)** same file; W1C satisfies **3.14.2**.
3. **SQLite 3.55.0** — upstream recommends **SQLite3 ≥ 3.31** for `GDAL_USE_SQLITE3` **(S)**; W1A satisfies **3.55.0** (RTree/mutex compile checks run at GDAL configure **(R)**).
4. **MinGW-w64** — shared library naming explicitly handled: `MINGW AND BUILD_SHARED_LIBS` → `SUFFIX "-${GDAL_SOVERSION}"` on target `GDAL` (`gdal.cmake`) **(S)**; **SOVERSION 37** on 3.11.5 → installed runtime **`bin/libgdal-37.dll`** **(R)**; import library **`lib/libgdal.dll.a`** (unversioned `.a` name; **not** `libgdal-37.dll.a`) **(R)** **§9.7.10 W1D-OQ3**.
5. **Maintenance** — **3.11.5** is a current-patch release in the active 3.11 line; **3.10.3** remains a documented fallback pin if a future regression forces downgrade **(OQ)**.
6. **Build complexity** — driver CMake layout for required vector formats matches 3.10.3 (GeoJSON/Shape exceptions, GPKG→SQLite) **(S)** diff `ogr/ogrsf_frmts/CMakeLists.txt` + `gdal.cmake` GPKG block.

**Alternative pins (deferred):** **3.12.4** (`d966a976da0af6cafb9c1b7e44cafbfa6a332d5b`) — newer support horizon, higher first-integration risk on CB MinGW **(OQ)**. **3.10.3** — already partially inspected; use if maintainer prefers alignment with §4 GDAL 3.10 doc URLs.

#### 9.7.2 Stack inputs (fixed — do not rebuild)

| Dep | Install leaf under `%LOCALAPPDATA%\codeblocks\` | CMake discovery **(P)** |
|-----|--------------------------------------------------|-------------------------|
| SQLite | `sqlite-3.55.0` | `CMAKE_PREFIX_PATH`; optional explicit `-DSQLite3_INCLUDE_DIR` / `-DSQLite3_LIBRARY` (same pattern as PROJ in `ConfigureWinDep`) **(S)** |
| PROJ | `proj-9.6.2` | `find_package(PROJ CONFIG)` via `GDAL_FIND_PACKAGE_PROJ_MODE=CUSTOM` default **(S)**; ensure prefix before stray system libs |
| GEOS | `geos-3.14.2` | `find_package(GEOS CONFIG)` targets **`GEOS::geos_c`** / **`GEOS::GEOS`** **(S)** `CheckDependentLibraries.cmake`; module fallback `FindGEOS.cmake` uses `geos_c` library name **(S)** |

**`CMAKE_PREFIX_PATH` proposal** (semicolon-separated, OGRE `PrefixList` order **(S)**):

```text
<mingwRoot>;<sqlite-3.55.0>;<geos-3.14.2>;<proj-9.6.2>
```

Optional explicit hints (if cache shows wrong libs **(R)**):

```text
-DPROJ_DIR=<proj-9.6.2>/lib/cmake/proj
-DGEOS_DIR=<geos-3.14.2>/lib/cmake/GEOS
-DSQLite3_INCLUDE_DIR=<sqlite-3.55.0>/include
-DSQLite3_LIBRARY=<sqlite-3.55.0>/lib/libsqlite3.dll.a
```

**CMakeCache.txt identity checks after configure **(P)**:**

| Variable | Must reference |
|----------|----------------|
| `PROJ_LIBRARIES` / `PROJ_DIR` | `proj-9.6.2` |
| `GEOS_LIBRARY` / `GEOS_DIR` | `geos-3.14.2` |
| `SQLite3_LIBRARY` | `sqlite-3.55.0` |
| `CMAKE_C_COMPILER` | selected `gcc.exe` under Code::Blocks MinGW |
| No `msys`, `vcpkg`, `Program Files (x86)\Microsoft` in above lib paths **(P)** |

Set **`PKG_CONFIG_PATH`** to empty or an isolated dir (`IsolatedPkgConfigDir()` **(S)**) so MSYS2 `.pc` files are not picked up **(P)**.

#### 9.7.3 Mandatory vs optional dependencies **(S)** on GDAL 3.11.5 CMake

| Dependency | Upstream role | Minimal W1D stance |
|------------|---------------|-------------------|
| **PROJ** | **Required** (`find_package(PROJ … REQUIRED)`) | **ON** — W1B prefix |
| **ZLIB** | **Required** (`gdal_internal_library(ZLIB REQUIRED)` in `CheckDependentLibrariesZLIB.cmake`) | **Internal** — see §9.7.5 |
| **libjson / JSONC** | **Required** internal fallback (`gdal_internal_library(JSONC REQUIRED)`) | **Internal** bundled — no separate pin **(S)** |
| **GEOS** | **Recommended**, `GDAL_USE_GEOS` (`CAN_DISABLE`) | **ON** — W1C prefix |
| **SQLite3** | **Recommended**, `GDAL_USE_SQLITE3` (`CAN_DISABLE`, VERSION 3.31) | **ON** — W1A prefix |
| **TIFF / PNG / JPEG / GIF / GeoTIFF** | **CAN_DISABLE** + internal copies | **OFF** external; expect internal builds for core unless cache disables **(R)** |
| **CURL** | **CAN_DISABLE**, RECOMMENDED | **OFF** — not needed for four vector drivers **(S)** driver CMake |
| **LibXml2 / Xerces / EXPAT** | **CAN_DISABLE** | **OFF** — GPKG/OpenFileGDB/GeoJSON/Shape do not require them **(S)** `ogr/ogrsf_frmts/CMakeLists.txt` |
| **FileGDB (ESRI SDK)** | Separate driver `OGR_ENABLE_DRIVER_FILEGDB` | **Exclude** — use **OpenFileGDB** only **(P)** |
| **Python / SWIG** | Optional bindings | **OFF** — not in product path **(P)** |

#### 9.7.4 Required vector drivers **(S)** — CMake options verified on v3.11.5

| Product driver | CMake | When `OGR_BUILD_OPTIONAL_DRIVERS=OFF` |
|----------------|-------|--------------------------------------|
| **GeoJSON** | `OGR_ENABLE_DRIVER_GEOJSON` | **Forced ON** with warning (`ogr/ogrsf_frmts/CMakeLists.txt` L13–21) **(S)** |
| **ESRI Shapefile** | `OGR_ENABLE_DRIVER_SHAPE` | **Forced ON** with warning (L28–36) **(S)** |
| **OpenFileGDB** | `OGR_ENABLE_DRIVER_OPENFILEGDB` | **OFF** unless set **ON** — `ogr_optional_driver(openfilegdb …)` L80 **(S)** |
| **GeoPackage** | `OGR_ENABLE_DRIVER_GPKG` | **OFF** unless **ON**; depends on `GDAL_USE_SQLITE3` + `OGR_ENABLE_DRIVER_SQLITE` (`gdal.cmake` L338–352, `ogr_dependent_driver(gpkg …)` L124) **(S)**; enabling GPKG with optional drivers off auto-enables SQLite (L338–343) **(S)** |

**Proposed driver-related `-D` lines (verified names):**

```text
-DGDAL_BUILD_OPTIONAL_DRIVERS=OFF
-DOGR_BUILD_OPTIONAL_DRIVERS=OFF
-DGDAL_USE_GEOS=ON
-DGDAL_USE_SQLITE3=ON
-DOGR_ENABLE_DRIVER_OPENFILEGDB=ON
-DOGR_ENABLE_DRIVER_GPKG=ON
```

Optional explicit (redundant for GeoJSON/Shape if global optional OFF) **(I)**:

```text
-DOGR_ENABLE_DRIVER_GEOJSON=ON
-DOGR_ENABLE_DRIVER_SHAPE=ON
```

**Post-install driver verification **(R)** — registration only, not full format QA:

```bat
set PATH=<gdal-install>\bin;<proj>\bin;<geos>\bin;<sqlite>\bin;<mingw>\bin
ogrinfo --formats | findstr /I "GeoJSON ESRI Shapefile OpenFileGDB GPKG"
```

Expect four matching lines (exact spelling per `ogrinfo` output **(R)**). **`ogr2ogr --help`** smoke optional.

#### 9.7.5 zlib decision **(S)+(INS)**

| Option | Evidence | Recommendation |
|--------|----------|----------------|
| **A. MinGW toolchain zlib** | `zlib1.dll` present under Code::Blocks MinGW **`bin/`** **(INS)**; **no** `libz.dll.a` / `libz.a` found under `D:\Program Files\CodeBlocks\MinGW` **(INS)** | **Not sufficient** for explicit `-lz` link at configure time |
| **B. Separate pinned zlib build** | Would mirror stack pattern | **Defer** unless W1D shows external zlib required |
| **C. GDAL internal zlib** | `gdal_check_package(ZLIB … CAN_DISABLE)` then `gdal_internal_library(ZLIB REQUIRED)` — if external not found, `GDAL_USE_ZLIB_INTERNAL` defaults **ON** **(S)** | **Preferred for W1D** |

**Proposed options (verified):**

```text
-DGDAL_USE_ZLIB=OFF
-DGDAL_USE_ZLIB_INTERNAL=ON
```

If configure errors with “ZLIB or ZLIB_INTERNAL must be ON”, drop `GDAL_USE_ZLIB=OFF` and rely on default internal selection **(R)**.

#### 9.7.6 Minimal CMake profile **(P)** — **verified W1D configure 2026-12-26**

File to add at implementation: `src/plugins/scriptedwizard/resources/patches/gdal-3.11.5-win.options` (OGRE pattern **(S)**).

```text
# Windows configure options for GDAL 3.11.5 — Code::Blocks MinGW (proposal only).

-DBUILD_SHARED_LIBS=ON
-DBUILD_APPS=ON
-DGDAL_BUILD_OPTIONAL_DRIVERS=OFF
-DOGR_BUILD_OPTIONAL_DRIVERS=OFF

-DGDAL_USE_GEOS=ON
-DGDAL_USE_SQLITE3=ON
-DOGR_ENABLE_DRIVER_OPENFILEGDB=ON
-DOGR_ENABLE_DRIVER_GPKG=ON

-DGDAL_USE_CURL=OFF
-DGDAL_USE_TIFF=OFF
-DGDAL_USE_PNG=OFF
-DGDAL_USE_JPEG=OFF
-DGDAL_USE_GIF=OFF
-DGDAL_USE_LIBXML2=OFF
-DGDAL_USE_EXPAT=OFF
-DGDAL_USE_OPENSSL=OFF
-DGDAL_USE_HDF5=OFF
-DGDAL_USE_NETCDF=OFF

-DGDAL_USE_ZLIB=OFF
-DGDAL_USE_ZLIB_INTERNAL=ON

-DENABLE_GNM=OFF
-DBUILD_TESTING=OFF
```

**Legend:** options above marked **(S)** where copied from upstream `gdal_check_package` / `gdal.cmake` option names; disabling all raster drivers while keeping a linkable `GDAL` shared library **(R)**. **`CMAKE_PREFIX_PATH`** and compiler paths are **not** in the options file — supplied by **`ConfigureWinGdal`** like **`ConfigureWinOgre`** **(P)**.

**Generator / build type (WinCMake convention):** `MinGW Makefiles`, `-DCMAKE_BUILD_TYPE=Release`, install prefix `<root>/gdal-3.11.5` **(P)**.

#### 9.7.7 Installation contract **(P)**

| Item | Expectation |
|------|-------------|
| **Install leaf** | `%LOCALAPPDATA%\codeblocks\gdal-3.11.5` |
| **Headers** | `include/gdal.h`, `include/gdal_version.h`, `include/ogrsf_frmts.h`, `include/cpl_*.h`, `include/ogr_*.h` **(U)** |
| **Shared library** | MinGW: **`bin/libgdal-37.dll`** (SOVERSION **37**) **(R)**; import **`lib/libgdal.dll.a`** **(R)** — upstream may illustrate versioned names **(S)**; **observed install uses unversioned import lib** |
| **Tools** | `bin/ogrinfo.exe`, `bin/ogr2ogr.exe` (`BUILD_APPS=ON`) **(S)** |
| **CMake package** | `lib/cmake/gdal/GDALConfig.cmake`, `GDALConfigVersion.cmake` **(S)** `gdal.cmake` install rules |
| **Completeness probe** | Extend `DepInstalled("gdal", …)` **(P)**: headers + import lib + runtime DLL + `ogrinfo.exe` + `GDALConfig.cmake` |

**Runtime DLLs for `ogrinfo` **(R) maintainer host 2026-12-26** — with harness PATH (`gdal` + `proj` + `geos` + `sqlite` + MinGW `bin`): `libgdal-37.dll` → `libproj_9.dll`, `libgeos_c.dll`, `sqlite3.dll`, plus **`libgcc_s_seh-1.dll`**, **`libstdc++-6.dll`**, **`libwinpthread-1.dll`** (PE import / successful `ogrinfo` runs). `libgeos.dll` present in GEOS prefix; not a direct import of `libgdal-37.dll` on this build.

**Maintainer build constraint **(R)**:** initial `cmake --build` at default parallelism failed ~**89%** with `cc1plus` **out-of-memory** and interleaved standard-header **`Invalid argument`** diagnostics; **unchanged** cache, paths, junctions, and sources; **reliable retry:** `cmake --build <build-codeblocks> --parallel 2` → exit **0**. Do **not** treat every earlier `Invalid argument` as fully root-caused; record **`--parallel 2`** as verified on this host.

#### 9.7.8 Backend / harness changes **(P)** — **implemented for W1D (2026-12-26)**

Prefer **OGRE-style** `ConfigureWinGdal` + `LoadGdalWinOptions` over extending `ConfigureWinDep` (GDAL needs chained prefixes for **sqlite + geos + proj**, options file, and layout checks beyond generic `DepInstalled`) **(P)** §4.5.

| File | Change |
|------|--------|
| `src/plugins/scriptedwizard/wincmake.h` | Declare `ConfigureWinGdal`, `BuildWinGdal`, `InstallWinGdal`, `LoadGdalWinOptions`, `DepInstalled` / layout helpers for `gdal` |
| `src/plugins/scriptedwizard/wincmake.cpp` | Implement above; resolve leaves `sqlite-3.55.0`, `proj-9.6.2`, `geos-3.14.2`, `gdal-3.11.5`; cache skip = compiler + prefix + **all** options-file entries **(S)** `CacheRecordsOptions` |
| `src/plugins/scriptedwizard/wiz.cpp` | Squirrel exports when wizard phase starts **(P)** |
| `src/plugins/scriptedwizard/resources/patches/gdal-3.11.5-win.options` | CMake `-D` profile §9.7.6 |
| `src/plugins/scriptedwizard/resources/gdal/gdal-3.11.5-git.pin.txt` or release pin | Tag + commit **§9.7.1** |
| `src/plugins/scriptedwizard/resources/gdal/maintainer/w1d-gdal-verify.bat` | Configure/build/install + §9.7.9 checks |
| `src/plugins/scriptedwizard/resources/gdal/Makefile.am` | Ship pin + options + harness |

**Reuse without new framework:** `RunCMake`, `ValidateConfigureInputs`, `MingwTools`, `PrefixList`, `CodeBlocksRoot`, `GdalSqliteInstall` **(S)**.

#### 9.7.9 W1D acceptance test plan **(R)** — **executed 2026-12-26 (maintainer host)**

Prerequisites: W1A–W1C installs present; GDAL source from **§9.7.1** release tarball (`gdal-3.11.5-release.pin.txt`); build tree `%LOCALAPPDATA%\codeblocks\gdal-3.11.5-source\build-codeblocks`; install leaf `%LOCALAPPDATA%\codeblocks\gdal-3.11.5`; toolchain `D:\Program Files\CodeBlocks\MinGW\bin` (GCC **14.2.0**).

| Step | Action | Expected evidence | Status **2026-12-26** |
|------|--------|-------------------|------------------------|
| **A** | CMake configure with §9.7.6 options + §9.7.2 prefixes, CB `gcc` | `CMakeCache.txt`; `PROJ`/`GEOS`/`SQLite3` paths match §9.7.2 | **PASS** |
| **B** | `cmake --build …` (Release) | `libgdal-37.dll` in build tree | **PASS** with `--parallel 2` (see §9.7.7 build note) |
| **C** | `cmake --install …` | Files under `gdal-3.11.5` per §9.7.7 | **PASS** (exit 0) |
| **D** | Inspect cache / linked deps | No MSVC/MSYS2/vcpkg paths | **PASS** (no `msys64`/`vcpkg` in cache) |
| **E** | File probes | `include/gdal.h`, `ogrsf_frmts.h`, `bin/libgdal-37.dll`, `lib/libgdal.dll.a`, `bin/ogrinfo.exe`, `GDALConfig.cmake` | **PASS** |
| **F** | `ogrinfo --version` with PATH §9.7.4 | Exit 0, GDAL **3.11.5** | **PASS** |
| **G** | `ogrinfo --formats` filter | GeoJSON, ESRI Shapefile, OpenFileGDB, GPKG registered | **PASS** (registration only) |
| **H** | Re-run configure (no source change) | Cache skip or fast reconfigure | **NOT TESTED** |
| **I** | Delete `bin/ogrinfo.exe` and probe | Harness reports incomplete install | **NOT TESTED** |
| **J** | Document patches | None unless failure proves necessity | **PASS** (no GDAL upstream patches) |

**Supplementary (not a separate §9.7.9 step)** — **OpenFileGDB dataset read **(R)**:** `ogrinfo` on `D:\Users\thoma\Documents\git\kantone\data\swissBOUNDARIES3D.gdb`, layer **`TLM_KANTONSGEBIET`**: driver **OpenFileGDB**, **26** features, **3D Multi Polygon**; at least one feature geometry + attributes read (exit **0**). Proves installed stack beyond driver list; **not** a substitute for **W2**.

**W1D / W2 boundary:** W1D does **not** include the W2 runtime app or wizard — see **§9.8** (**W2 ACCEPTED**).

#### 9.7.10 Open questions

| ID | Topic | Resolution **2026-12-26** |
|----|--------|---------------------------|
| **W1D-OQ1** | Maintainer approval of **3.11.5** vs fallback **3.10.3** / newer **3.12.4** | **Resolved** — **3.11.5** pinned and **ACCEPTED** |
| **W1D-OQ2** | Windows source acquisition: **tarball vs git** and long-path policy | **Resolved** — release **tar.gz** via `gdal-3.11.5-release.pin.txt`; extract staging on `D:` temp per maintainer harness **(INS)** |
| **W1D-OQ3** | Actual installed library names | **Resolved** — runtime **`bin/libgdal-37.dll`**; import **`lib/libgdal.dll.a`** |
| **W1D-OQ4** | Build time / binary size with optional drivers OFF — internal TIFF/PNG? | **Deferred** — full **Release** build **PASS**; internal format objects still built in tree; no recorded size/time budget |
| **W1D-OQ5** | `GDAL_USE_*=OFF` vs `CMAKE_DISABLE_FIND_PACKAGE_*` | **Resolved** — §9.7.6 options + MSYS2 isolation sufficient; configure **PASS** |
| **W1D-OQ6** | SQLite `SQLite3_HAS_RTREE` / mutex probes | **Resolved** — W1A adapter + rebuild; GDAL configure **PASS** |

#### 9.7.11 Explicit exclusions (W1D scope)

- **Out of W1D:** wizard script/UI (**W3**), GeoJSON demo executable (**W2**), macOS plan changes.
- **Deferred verification (optional):** §9.7.9 steps **H**, **I** — **NOT TESTED** at acceptance.
- **Operational note (maintainer only):** default unbounded parallel build unreliable on investigator host; use **`--parallel 2`** for GDAL **§9.7.7** (harness may still default to full parallelism until separately updated).

**W1D milestone status:** **ACCEPTED 2026-12-26** — mandatory **§9.7.9** **(R)** steps **A–G**, **J** **PASS**; **H**, **I** **NOT TESTED**.

---

### 9.8 W2 — GDAL C++ runtime gate **(R)** — **ACCEPTED 2026-12-26**

**Scope:** Prove an ordinary Code::Blocks C++ project can **compile, link, and Run** against the **W1** native GDAL **3.11.5** install **without** wizard UI, global PATH edits, or W1 stack changes. **Not** the **§8** GeoJSON wizard demo (that is **W3**).

#### 9.8.1 Reference application and temporary copy **(R)**

| Item | Path / note |
|------|-------------|
| **Original macOS project** | `D:\Users\thoma\Documents\git\kantone\src\Gdal\Gdal.cbp` — **unchanged** |
| **Temp Windows tree** | `D:\Users\thoma\AppData\Local\Temp\w2-gdal-kantone-win\` (`Gdal.cbp`, `main.cpp`) |
| **Dataset (external)** | `D:\Users\thoma\Documents\git\kantone\data\swissBOUNDARIES3D.gdb` — not copied |
| **Layer** | `TLM_KANTONSGEBIET` (3D Multi Polygon, 26 features) — OpenFileGDB **(R)** W1D + W2 |
| **Logic** | Swiss LV95 Bern test point; `OGRGeometry::Intersects` — **unchanged** vs macOS source |
| **Temp-only edits** | WinLibs project settings; post-build DLL copy; GDB path string |

#### 9.8.2 Build configuration **(R)**

| Setting | Value |
|---------|--------|
| **CB compiler profile** | **GNU GCC Compiler** → `D:\Program Files\CodeBlocks\MinGW` (GCC **14.2.0**) |
| **C++** | `-std=gnu++17`, `-fexceptions` |
| **GDAL include** | `%LOCALAPPDATA%\codeblocks\gdal-3.11.5\include` |
| **GDAL lib** | `%LOCALAPPDATA%\codeblocks\gdal-3.11.5\lib`, link **`gdal`** (`libgdal.dll.a`) |
| **Extra link libs** | None required (no explicit PROJ/GEOS/SQLite link lines) **(R)** |
| **Targets** | Debug and Release both **PASS** |

#### 9.8.3 Runtime DLL staging **(R)**

Post-build `cmd /c copy /Y` → `$(TARGET_OUTPUT_DIR)` **(S)** OGRE/SDL pattern:

| DLL | Source prefix **(R)** |
|-----|------------------------|
| `libgdal-37.dll` | `gdal-3.11.5\bin` |
| `libproj_9.dll` | `proj-9.6.2\bin` |
| `libgeos_c.dll`, `libgeos.dll` | `geos-3.14.2\bin` |
| `sqlite3.dll` | `sqlite-3.55.0\bin` |
| `libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll` | Selected compiler `MASTER_PATH\bin` via CB profile |

**PROJ_DATA:** not configured — not required for LV95 polygons without reprojection **(R)**.

#### 9.8.4 Runtime verification **(R)**

| Step | Evidence |
|------|----------|
| Launch Code::Blocks normally | GUI opened with temp project |
| **Build** and **Run** (F9, Debug) | Build log **0 errors**; Program Console output below |
| **OpenFileGDB** | Opens `swissBOUNDARIES3D.gdb` |
| **Canton lookup** | `Canton: Bern` / `Canton number: 2` |
| **Exit code** | **0** (CB-reported execution ~**1.544 s** — not a performance benchmark) |

#### 9.8.5 W2 acceptance checklist **(R)** — criteria A–P

| ID | Criterion | Status |
|----|-----------|--------|
| A | Original kantone repo/project unchanged | **PASS** |
| B | Temp Windows project created | **PASS** |
| C | Native WinLibs GCC 14.2.0 (CB GNU GCC profile) | **PASS** |
| D | GDAL 3.11.5 headers + `libgdal.dll.a` | **PASS** |
| E–F | Compile + link | **PASS** |
| G | DLLs beside exe; no global PATH | **PASS** |
| H–I | FGDB open + `TLM_KANTONSGEBIET` | **PASS** |
| J | Bern canton result | **PASS** |
| K–L | CB GUI Build + Run | **PASS** |
| M–N | No forbidden toolchains; no new framework/bindings | **PASS** |
| O | W1 stack untouched | **PASS** |
| P | No W3–W5 work | **PASS** |

**W2 status:** **ACCEPTED** — runtime gate complete **§9.8**; W3 **§9.9** is a separate milestone (**ACCEPTED 2026-12-26**).

---

### 9.9 W3 — GDAL project wizard **(P)** — **ACCEPTED 2026-12-26**

**Authorization:** Implemented **2026-12-26**; **accepted** same day per **§9.9.5** maintainer GUI evidence. Delivers `gdal/wizard.script`, `gdal/files/*`, `config.script` registration (MSW), `gdal/Makefile.am` packaging. **Does not** include W4 provisioning.

#### 9.9.1 Purpose and boundaries **(P)**

| In scope (future W3) | Out of scope (defer) |
|----------------------|----------------------|
| Register **Windows-only** GDAL project wizard | W1-style download/compile/install/repair (**W4**) |
| Generate `.cbp` + `main.cpp` + `regions.geojson` **§8** | Swiss FGDB / kantone template (**W2** reference only) |
| Project-local MinGW + GDAL link + DLL staging **§9.8.2–9.8.3 pattern** | `ConfigureWinGdal` / provisioning pages |
| Pre-flight **installed-stack** probe (fail with clear message) | New dependency framework or stack manifest **§5.3** |
| Resource install via existing `Makefile.am` / `scriptedwizard.zip` | W5 installed-distribution sign-off |

**W5** remains the gate for “works from shipped installer,” not merely from repo tree **(P)**.

#### 9.9.2 Reusable Code::Blocks mechanisms **(S)**

| Mechanism | GDAL W3 use **(P)** |
|-----------|---------------------|
| `RegisterWizards()` in `resources/config.script` **(S)** | `RegisterWizard(wizProject, "gdal", …)` under `PLATFORM == PLATFORM_MSW` only |
| `BeginWizard` pages **(S)** SDL3/OpenCV | Intro → `AddProjectPathPage` → `AddCompilerPage` — **no** custom XRC **(S)** fltk/sdl3 ship `wizard.script` + png only |
| `GetFilesDir()` → `gdal/files` **(S)** | Template `main.cpp`, `regions.geojson` |
| `SetupProject(project)` **(S)** | Includes, lib dir, `-lgdal`, `-std=gnu++17`, Debug/Release targets, post-build copies |
| `project.AddCommandsAfterBuild` / `target.AddCommandsAfterBuild` **(S)** | `OgreWinQueueDll` pattern **(S)** `ogre/wizard.script` ~1966 |
| `Wizard.WinSdkCompiler(compilerId)` **(S)** | Resolve `master` + `executable` for MinGW runtime DLL dir **(S)** `wiz.cpp` |
| `Wizard.WinCMakePaths(sourceLeaf, installLeaf)` **(S)** | Resolve `%LOCALAPPDATA%\codeblocks\<installLeaf>` — same as OGRE **(S)** uses `CodeBlocksRoot()` **(S)** `wincmake.cpp` |
| `Wizard.GetDebugName` / `GetReleaseName`, `DebugSymbolsOn`, `OptimizationsOn` **(S)** | SDL3 `SetupProject` **(S)** |
| `IO.FileExists`, `VerifyDirectory`, `ShowError` **(S)** | Squirrel-side layout probe (mirror `DepInstalled("gdal")` rules) |
| `DepInstalled` / `ConfigureWinGdal` **(S)** `wincmake.cpp` | **W1/W4 backends** — **not** exposed to Squirrel today **(S)** `wiz.cpp` has **no** `WinGdal*` bindings |

**Platform gating:** macOS GDAL wizard remains **v4.12** / Homebrew track **(P)** — Windows wizard must not alter `PLATFORM_MAC` branches of other scripts.

#### 9.9.3 W2 → W3 project settings mapping **(P)**

Reproduce **§9.8.2–9.8.3** without maintainer-specific absolute paths:

| W2 temp setting | W3 generation **(P)** |
|-----------------|------------------------|
| `Option compiler="gcc"` | Use `Wizard.GetCompilerID()` from compiler page; user-selected profile |
| GDAL include/lib | `GdalWinInstall = Wizard.WinCMakePaths("gdal-3.11.5-source", "gdal-3.11.5").install` + `\include` / `\lib` **(P)** leaves from `gdal-3.11.5-release.pin.txt` **(S)** |
| `-lgdal` | `project.AddLinkLib("gdal")` |
| No `D:\Users\thoma` / `D:\Program Files\CodeBlocks` in `.cbp` | Absolute paths only under resolved `CodeBlocksRoot()` install prefixes + `WinSdkCompiler.master` |
| Post-build DLLs | `GdalWinQueueDll(project, <prefix>\\bin, name)` for stack DLLs **§9.8.3**; compiler DLLs from `compilerReport.master + "\\bin"` |
| Debug + Release | Both targets get identical post-build commands **(P)** |
| Working directory | Default CB project dir; `regions.geojson` at project root **§8** |

**Optional global variables **(OQ)****: allow advanced users to override with `$(#gdal)`-style globals **(P)** only if an existing wizard already documents that pattern for deps — not required for minimal W3.

#### 9.9.4 Dependency presence check **(P)** — no provisioning

Before `SetupProject` completes (e.g. `OnLeave_CompilerPage` or start of `SetupProject`):

1. `paths = Wizard.WinCMakePaths("gdal-3.11.5-source", "gdal-3.11.5")`; abort if `paths.install` empty.
2. Squirrel file probes aligned with **`DepInstalled("gdal", …)`** **(S)** `wincmake.cpp` ~3513: `include/gdal.h`, `include/ogrsf_frmts.h`, `lib/libgdal*.dll.a`, `bin/libgdal*.dll`, `bin/ogrinfo.exe`, `lib/cmake/gdal/GDALConfig.cmake`.
3. Probe **runtime donor** prefixes for **§9.8.3** DLLs: `proj-9.6.2`, `geos-3.14.2`, `sqlite-3.55.0` bins (same leaves as W1 pins **(S)**).
4. On failure: `ShowError` with missing path leaf; **do not** create project **(P)**.

**W4** will add configure/build/install UX; W3 only **detects** absence.

**Capability gap **(P)****: exposing `DepInstalled("gdal")` directly to Squirrel would duplicate less logic. **Smallest extension (maintainer approval):** one binding e.g. `Wizard.WinDepInstalled(libraryId)` → `(ok, error)` wrapping existing C++ **(S)**. **Preferred for minimal W3:** Squirrel probes only **(P)** — no new `wiz.cpp` export unless duplication proves error-prone **(OQ)**.

#### 9.9.5 W3 acceptance criteria **(R)** — **ACCEPTED 2026-12-26**

| ID | Criterion | Status | Evidence **(R)** |
|----|-----------|--------|------------------|
| A | Wizard in **File → New → Project** | **PASS** | **GDAL project** visible (Console category), devel **wx3.3.x** build |
| B | Generates valid `.cbp` | **PASS** | Project created from wizard; opens in CB |
| C | Selected WinLibs GCC used | **PASS** | **GNU GCC Compiler** / Code::Blocks MinGW **14.2.0** |
| D | GDAL 3.11.5 headers | **PASS** | Generated `main.cpp` compiles against W1 include tree |
| E | Links `libgdal.dll.a` | **PASS** | Link `gdal` against `libgdal.dll.a` |
| F–G | Debug + Release build | **PASS** | **0 errors** both targets |
| H | DLLs staged for **both** targets | **PASS** | Post-build copies **§9.8.3** beside `$(TARGET_OUTPUT_DIR)` |
| I | CB **Run** from normal GUI launch | **PASS** | Program Console from F9 with colocated DLLs |
| J | `regions.geojson` present | **PASS** | Shipped in project dir from `gdal/files/` |
| K–N | Points **§8.3** | **PASS** | Console: ALPHA / BRAVO / CHARLIE / NONE per **§8**; agent **§8** CLI run `w3-gdal-demo` **2026-12-26** |
| O | Boundary **(500,400)** → `BRAVO` only | **PASS** | Same runs |
| P | Missing stack → clear error, no broken project | **PASS** | After maintainer removed W1 install prefixes, wizard blocks with script error / diag (no broken `.cbp`) **2026-12-26** |
| Q | No global PATH change | **PASS** | Runtime DLLs beside exe **§9.8.3** |
| R | No MSYS2/MSVC/vcpkg/GISInternals | **PASS** | WinLibs-only link path |
| S | No new dependency framework | **PASS** | Squirrel probes + existing `WinCMakePaths` only |
| T | Other wizards unchanged | **PASS** | No non-GDAL wizard registration changes beyond `config.script` one-line MSW entry |
| U | Resources in `Makefile.am` | **PASS** | `gdal/Makefile.am` lists wizard + files; deployed via devel scriptedwizard install **(R)**; installer zip gate remains **W5** |
| V | No W4 provisioning | **PASS** | No `WinGdal*` Squirrel bindings; no configure/download pages |

**W3 status:** **ACCEPTED** — criteria **A–V** **PASS** **2026-12-26**.

#### 9.9.6 Implementation plan **(P)** — sub-steps (not separate milestones)

| Step | Deliverables **(P)** | Touch **(S)** |
|------|----------------------|---------------|
| **W3A** Registration + skeleton | `config.script` GDAL entry (**MSW**); `gdal/wizard.script` with `BeginWizard`, `GetFilesDir`, stub `SetupProject` | `config.script`, new `gdal/wizard.script`, `gdal/Makefile.am` |
| **W3B** Toolchain + GDAL link | `SetupProject`: include/lib, `-std=gnu++17`, `-lgdal`, Debug/Release outputs; `WinSdkCompiler` sanity | `wizard.script` only |
| **W3C** Runtime DLL staging | `GdalWinQueueDll` helpers; per-target `AddCommandsAfterBuild` **§9.9.3** | `wizard.script` only |
| **W3D** Example app **§8** | `gdal/files/main.cpp`, `gdal/files/regions.geojson`; pre-gen stack probe | `files/*`, `wizard.script` |
| **W3E** Packaging + regression | `gdal/Makefile.am` `dist_pkgdata_DATA` + `dist_files_DATA`; optional `wizard.png`; maintainer checklist **§9.9.5** | `gdal/Makefile.am`, `resources/Makefile.am` (already lists `gdal` **(S)**) |

**Files not modified in W3 **(P)**:** `wincmake.cpp` (unless maintainer approves **§9.9.4** binding); W1 pins/harnesses; kantone repo.

#### 9.9.7 Resource tree **(P)**

```text
src/plugins/scriptedwizard/resources/gdal/
  wizard.script          # new
  wizard.png             # optional, same role as sdl3/fltk (OQ)
  files/main.cpp         # §8 GeoJSON demo
  files/regions.geojson  # §8.1
  Makefile.am            # extend: dist_pkgdata_DATA wizard.script (+ png)
  gdal-3.11.5-release.pin.txt  # existing — leaf names for WinCMakePaths
```

**No** `config.script` under `gdal/` — registration stays in top-level **`resources/config.script`** **(S)**.

**XRC:** none required for console wizard **(S)** sdl3/fltk pattern.

#### 9.9.8 Open questions **(OQ)** — W3 only

| ID | Topic |
|----|--------|
| **W3-OQ1** | Squirrel-only `DepInstalled` probes vs **`Wizard.WinDepInstalled`** binding **§9.9.4** |
| **W3-OQ2** | Wizard branding (`wizard.png` / category **Console** vs **GIS**) |
| **W3-OQ3** | Whether CB **Run** needs explicit execution parameters for GeoJSON path (default project dir assumed **(P)**) |
| **W3-OQ4** | Release target `ttExecutable` vs `ttConsoleOnly` — W2 used console-capable defaults; W3 should match SDL3 console pattern **(S)** |

#### 9.9.9 W3 closure

**Milestone:** **ACCEPTED 2026-12-26**. **§9.9.6** deliverables landed in repo; **§9.9.5** signed off from devel Code::Blocks GUI (stack present) and missing-stack probe after install-prefix removal.

**W3 / W4 boundary:** Acceptance used the **existing W1 install** under `%LOCALAPPDATA%\codeblocks`. Maintainer subsequently **deleted** those install trees to prepare **W4** first-use provisioning; **W4 implementation has not started** — restores remain **W1 maintainer harnesses** or future W4 UX.

**Post-W3 fix (in scope for acceptance):** `GdalWinCompilerReason` must read `access=works` from `Wizard.WinSdkCompiler()` (not `works=1`) **(S)** `winsdk.cpp` `FormatWinSdkCompiler`.

---

### 9.10 W4 — first-use provisioning — **W4A INVESTIGATION COMPLETE 2026-12-26**

**Authorization:** W4A is **investigation and documentation only**. **No** W4B/C/D implementation, **no** downloads/builds, **no** source edits beyond this plan. W1–W3 acceptance records are unchanged.

**Product goal **(P)****: extend the **accepted W3** GDAL project wizard so a user with installed Code::Blocks and a selected **native WinLibs** profile can, on **first use**, provision the pinned W1 stack under `%LOCALAPPDATA%\codeblocks`, then **Build** and **Run** the generated GeoJSON demo; **later** GDAL projects **reuse** complete installs without rebuilding.

#### 9.10.1 W4A scope and method **(S)**

| Item | W4A action |
|------|------------|
| Source read | `wiz.cpp`, `wincmake.{h,cpp}`, `winsdk.cpp`, `wingit.cpp`, `ogre/wizard.script`, `fltk/wizard.script`, `gdal/wizard.script`, pins, `gdal-3.11.5-win.options`, maintainer harnesses |
| Host inventory **(INS)** | Read-only listing via junction `%LOCALAPPDATA%\codeblocks` → `D:\Users\thoma\AppData\Local\codeblocks` **(S)** `AGENTS.md` |
| Plan vs code | Where **§3** / **§9** text disagrees with tree, **§9.10** follows **(S)** |

#### 9.10.2 Maintainer host filesystem inventory **(INS)** — 2026-12-26

**Root:** `CodeBlocksRoot()` → `%LOCALAPPDATA%\codeblocks` (junction to **`D:\Users\thoma\AppData\Local\codeblocks`**). **CB_ROOT** override not set **(INS)**.

| Leaf | Install | Source | `build-codeblocks` | `CMakeCache.txt` | Class **(INS)** |
|------|---------|--------|-------------------|------------------|----------------|
| `sqlite-3.55.0` | **missing** | — | — | — | **B** (no install; no source) |
| `sqlite-3.55.0-source` | — | **missing** | — | — | **B** |
| `proj-9.6.2` | **missing** | — | — | — | **B** |
| `proj-9.6.2-source` | — | **missing** | — | — | **B** |
| `geos-3.14.2` | **missing** | — | — | — | **B** |
| `geos-3.14.2-source` | — | **missing** | — | — | **B** |
| `gdal-3.11.5` | **missing** | — | — | — | **B** |
| `gdal-3.11.5-source` | — | **missing** | — | — | **B** |
| `_pkgconfig` | n/a | **present** | — | — | **(I)** leftover W1 isolation stub dir; not an install leaf |

**Other trees under same root **(INS)****: OGRE/FLTK/SDL2/assimp/etc. remain (unrelated to GDAL W4).

**Staging artifacts **(INS)****:

| Artifact | Path | Present |
|----------|------|---------|
| GDAL release tarball (prior W1D) | `D:\Users\thoma\AppData\Local\Temp\gdal-3.11.5.tar.gz` | **yes** |
| SQLite zip staging | `D:\Users\thoma\AppData\Local\Temp\cb-w1a-sqlite3.zip` | **no** |

Maintainer removal cleared **all eight** GDAL-stack install/source leaves; **no** partial install trees and **no** build caches remain **(INS)**. W4 acceptance must still handle **C** (incomplete) and interrupted states **(P)** when W4B runs.

#### 9.10.3 Squirrel bindings vs C++ backends **(S)**

| C++ entry **(S)** `wincmake.h` | Bound in `wiz.cpp`? | W4 use **(P)** |
|-------------------------------|---------------------|----------------|
| `ConfigureWinDep` / `BuildWinDep` / `InstallWinDep` | **yes** — `WinDepConfigure`, `WinDepBuild`, `WinDepInstall` | SQLite (**`sqlite3`**), PROJ (**`proj`**), GEOS (**`geos`**) |
| `ConfigureWinGdal` / `BuildWinGdal` / `InstallWinGdal` | **no** — **not** in `wiz.cpp` **(S)** | GDAL — **must add bindings** (smallest: three methods mirroring `WinOgreConfigure`) **(P)** |
| `DepInstalled` logic inside `InstallWinDep` / `InstallWinGdal` | indirect via install results | Validation after each install **(S)** |

**Confirmed gap **(S)****: wizard scripts **cannot** call `ConfigureWinGdal` today even though W1D implemented it in **`wincmake.cpp`** (~4031–4320).

**Format note **(S)****: `FormatWinSdkCompiler` emits **`access=works`**, not `works=1` **(S)** `winsdk.cpp` ~1040; W3 already aligned **§9.9.9**.

#### 9.10.4 Source acquisition per pinned dependency **(S)**

| Dep | Pin file **(S)** | Upstream | Mechanism today | Expected `source_leaf` | W4 orchestration **(P)** |
|-----|------------------|----------|-----------------|------------------------|---------------------------|
| **SQLite 3.55.0** | `gdal/sqlite-3.55.0-amalgamation.pin.txt` | `sqlite-amalgamation-3550000.zip` + **sha256** **(S)** | Harness: PowerShell `Invoke-WebRequest` + `Expand-Archive` **(S)** `w1a-sqlite3-verify.bat`; IDE: **`WinSdkStage`** supports zip + hash + markers **(S)** `winsdk.cpp` | `sqlite-3.55.0-source` | **Stage** zip → copy inner amalgamation into `source_leaf` → **`WinDepConfigure(sqlite3)`** uses adapter **`templates/wizard/gdal/sqlite3-cmake`** **(S)** `Sqlite3WinCMakeAdapterDirectory` |
| **PROJ 9.6.2** | `gdal/proj-9.6.2-git.pin.txt` | `https://github.com/OSGeo/PROJ.git` tag **9.6.2** | **`WinGitClone(url, tag, dest, …)`** **(S)** `wingit.cpp` | `proj-9.6.2-source` | Clone into `paths.source` if `CMakeLists.txt` missing; then **`WinDepConfigure(proj)`** |
| **GEOS 3.14.2** | `gdal/geos-3.14.2-git.pin.txt` | `https://github.com/libgeos/geos.git` tag **3.14.2** | same | `geos-3.14.2-source` | same with **`WinDepConfigure(geos)`** |
| **GDAL 3.11.5** | `gdal/gdal-3.11.5-release.pin.txt` | **tar.gz** release asset URL **(S)**; **no sha256 in pin today** | Harness: `curl` + `%SystemRoot%\tar.exe -xf` **(S)** `w1d-gdal-verify.bat` `:AcquireGdalSource` | `gdal-3.11.5-source` | **`WinSdkStage`** uses **WinHTTP** download + **`tar.exe -xf`** **(S)** `winsdk.cpp` `StartUnpack` — **not** zip-only **(S)**; requires **sha256** argument — **pin/hash gap** **(P)** |

**`WinSdkPlace` / `PlaceWinSdkSource` constraints **(S)****:

- Destination: `%LOCALAPPDATA%\codeblocks\<sourceLeaf>` **(S)** ~1341–1397 `winsdk.cpp`.
- Refuses staging outside `%LOCALAPPDATA%\codeblocks\_cb_stage\<libraryId>\…`.
- **Requires `CMakeLists.txt` in staged prefix** before place — **blocks naive SQLite amalgamation place** **(S)** ~1385–1388.

**Smallest corrections **(P)****:

1. **`PlaceWinSdkAmalgamation`** or extend **`PlaceWinSdkSource`** with amalgamation mode (copy `sqlite3.c/h/shell.c` only; skip `CMakeLists` check) **(P)**.
2. Add **`sha256=`** to **`gdal-3.11.5-release.pin.txt`** (record at W4B acquisition time) for **`WinSdkStage`** **(P)**.
3. GDAL **`WinSdkStage` markers** **(P)**: e.g. `CMakeLists.txt;gdal.cmake` or top-level `include/gdal.h` path inside versioned folder — harness expects nested **`gdal-3.11.5/`** after extract **(S)** `w1d` ~178–183; **`FindMarkedRoot`** must resolve inner dir **(S)** `winsdk.cpp` ~734.

**Library ids for `WinSdkStage`:** `LibraryIdOk` allows alnum `._+-@` only **(S)** — use e.g. `gdal3115`, `sqlite3550` (not raw dotted versions) **(P)**.

**PROJ/GEOS:** **`WinGitClone`** destination must be empty target; if `source_leaf` exists without `CMakeLists.txt`, wizard must fail clearly or user removes tree **(P)** — no auto-delete **§10**.

#### 9.10.5 Configure / build / install chain **(S)**

**Fixed wizard order **(P)****: **SQLite → PROJ → GEOS → GDAL**. PROJ requires installed SQLite **(S)** `ConfigureWinDep` `GdalSqliteInstall` for **`proj`** ~3710. GEOS has **no** PROJ prerequisite in backend **(S)**. GDAL requires all three **`GdalSqliteInstall` / `GdalProjInstall` / `GdalGeosInstall`** **(S)** `ConfigureWinGdal` ~4068.

| Step | Squirrel **(P)** | C++ **(S)** | Post-check |
|------|------------------|-------------|------------|
| Configure SQLite | `WinDepConfigure("sqlite3", paths.source, paths.build, paths.install, …)` | Adapter cmake source, `SQLITE3_AMALGAMATION_DIR=source` | cache identity **(S)** ~3744–3752 |
| Build/Install SQLite | `WinDepBuild` / `WinDepInstall` | generic `cmake --build` / `--install` | **`DepInstalled("sqlite3")`** in `InstallWinDep` **(S)** ~4022 |
| Configure PROJ | `WinDepConfigure("proj", …)` | `ENABLE_TIFF/CURL OFF`, `EXE_SQLITE3` hint **(S)** ~3820–3830 | cache checks **(S)** ~3753–3762 |
| Build/Install PROJ | `WinDepBuild` / `WinDepInstall` | | **`DepInstalled("proj")`** incl. `proj.db`, `libproj_9.dll` **(S)** ~3434+ |
| Configure GEOS | `WinDepConfigure("geos", …)` | shared libs, tests off **(S)** ~3833–3839 | cache checks **(S)** ~3753–3757 |
| Build/Install GEOS | `WinDepBuild` / `WinDepInstall` | | **`DepInstalled("geos")`** **(S)** ~3448+ |
| Configure GDAL | **`WinGdalConfigure`** **(P)** binding | `LoadGdalWinOptions`, `PrefixList`, `SanitizeGdalToolchainEnv` via `RunCMake(…, gdalIsolateToolchain=true)` **(S)** ~4165–4175 | options file + cache **(S)** ~4107–4117 |
| Build GDAL | **`WinGdalBuild`** **(P)** | see **§9.10.6** | build-tree `libgdal*` check **(S)** ~4248–4263 |
| Install GDAL | **`WinGdalInstall`** **(P)** | | **`DepInstalled("gdal")`** **(S)** ~4317+ |

**Cache reuse **(S)****: each configure path short-circuits when `CMakeCache.txt` matches prefix, **Release**, **gcc**, and library-specific options (**`CacheRecordsOptions`** for GDAL **(S)** ~4113). W4 should **REUSE** configure when checks pass **(P)**.

**Progress UI **(S)****: `RunCMake` → `WinCMakeRunDialog` — consent via `ConfirmAction`, log window, **Cancel** sets `m_cancelled` / kills child **(S)** ~734–764, ~860 — reuse for all steps; **no** custom progress framework **(P)**.

#### 9.10.6 GDAL parallel build constraint **(S)** + **(R)**

| Item | Finding **(S)** |
|------|-----------------|
| Current `BuildWinGdal` | `BoundedJobCount()` → min(CPU, **8**) **(S)** `kMaxJobs=8`, ~4213–4218 |
| Current `BuildWinDep` | same **(S)** ~3939–3944 |
| W1D maintainer success after OOM | **`cmake --build … --parallel 2`** **(R)** §9.7.7 / plan handoff — **not** default in `BuildWinGdal` today **(S)** |
| Shared mechanism | **All** deps use same `BoundedJobCount` in `BuildWinDep` / `BuildWinGdal` **(S)** |

**Mandatory W4 implementation requirement **(P)****: GDAL build from wizard must use **`--parallel 2`** (or cap GDAL-only jobs at 2), **without** changing global `BuildWinDep` parallelism for unrelated OGRE deps **(P)**. Smallest fix: optional `maxJobs` on `BuildWinGdal` only, or hard-code `2` in `BuildWinGdal` **(P)**.

**Acceptance **(P)****: criterion **I** — build log shows `--parallel 2` (or equivalent) for GDAL only **(R)** evidence at W4D.

**Invalid argument** diagnostics on maintainer host: **deferred** — W4 records bounded parallelism as mitigation; **no** independent root-cause claim **(R)** task §6.

#### 9.10.7 Environment isolation **(S)** vs maintainer harness **(S)**

| Mechanism | W1 harness **(S)** `cb-gdal-isolate.bat` | IDE `ConfigureWinGdal` / `BuildWinGdal` **(S)** | `ConfigureWinDep` **(S)** |
|-----------|----------------------------------------|-----------------------------------------------|---------------------------|
| Strip `INCLUDE`/`LIB`/`CPATH`/`CMAKE_PREFIX_PATH`/`PKG_CONFIG_PATH` | **yes** | **`SanitizeGdalToolchainEnv`** when `gdalIsolateToolchain=true` | **no** — only **`PrependCompilerBin`** **(S)** ~776 |
| `PKG_CONFIG_EXECUTABLE` stub | **yes** | **`EnsureGdalPkgConfigStub`** + `PKG_CONFIG_LIBDIR` **(S)** | sets `PKG_CONFIG_PATH`/`LIBDIR` to `pkgDir` without full sanitize **(S)** ~776–779 |
| `PATH` | MinGW + System32 only | same in sanitize path | compiler `bin` prepended to copied user PATH |

**Gap **(P)****: stack **PROJ/GEOS/SQLite** configures from a normal CB launch may still see user **MSYS2/vcpkg** env unless W4 applies **`gdalIsolateToolchain`** (or equivalent) to **all** stack `RunCMake` invocations, **or** documents requirement for clean env **(OQ)**. W1D harness explicitly scrubs before GDAL configure **(S)**; **`ConfigureWinDep` does not** **(S)** ~3873–3881.

**TEMP **(INS)****: wizard fetch staging uses **`SdkRoot()`** = `%LOCALAPPDATA%\codeblocks\sdk\_cb_stage\…` **(S)** `winsdk.cpp` ~71–80 — on-disk under **D:** via junction; **not** `C:\…\Temp` **(S)**. Large tar download still uses disk on **D:** **(INS)** `AGENTS.md`.

#### 9.10.8 Installation validation and reuse policy **(S)** + **(P)**

**Authoritative check:** `DepInstalled(libraryId, install, error)` **(S)** `wincmake.cpp` ~3357+.

| Library | Contract highlights **(S)** | W1 filenames **(R)** |
|---------|---------------------------|----------------------|
| sqlite3 | `sqlite3.h`, `libsqlite3.dll.a`, `sqlite3.dll`, `bin/sqlite3.exe` | **§9.4** |
| proj | `proj.h`, `libproj*.dll.a`, `bin/libproj_9.dll`, `share/proj/proj.db`, `bin/proj.exe` | **§9.5** |
| geos | `geos_c.h`, C++ headers, `libgeos_c.dll.a`, `libgeos*.dll.a`, `libgeos_c.dll` / `libgeos.dll` | **§9.6** |
| gdal | `gdal.h`, `ogrsf_frmts.h`, `libgdal*.dll.a`, `libgdal*.dll`, `ogrinfo.exe`, `ogr2ogr.exe`, `GDALConfig.cmake` | **§9.7** |

| State | Detection **(P)** | W4 action **(P)** |
|-------|-------------------|-------------------|
| **COMPLETE** | `DepInstalled` true for install leaf | **SKIP** acquire/configure/build/install for that lib |
| **MISSING** install, source absent | no `DepInstalled`; no/amalgamation or no `CMakeLists.txt` | **ACQUIRE** then full pipeline |
| **MISSING** install, source present | source OK per `Sqlite3AmalgamationSourceOk` or `CMakeLists.txt` | **CONFIGURE** → build → install |
| **INCOMPLETE** install | partial files; `DepInstalled` false | **STOP** — show `error`; do **not** mark complete; offer retry after user repair **(P)** |
| Valid **build** cache, wrong compiler | cache gcc path ≠ selected profile | **RECONFIGURE** **(S)** cache checks |
| Valid cache, options drift (GDAL) | `!CacheRecordsOptions` | **RECONFIGURE** **(S)** ~4113 |
| Interrupted **build** | build dir exists; install fails `DepInstalled` | **RESUME** `WinDepBuild` / **`WinGdalBuild`** **(P)** |
| Interrupted **install** | install partial | treat as **INCOMPLETE** until `DepInstalled` passes |
| User **cancel** mid-step | `cancelled=1` in fetch/cmake reports **(S)** | **STOP**; leave artifacts; predecessors remain **COMPLETE** if installed **(P)** |

**No** new completion manifest unless W4D proves a hole **§5.3** **(P)**.

#### 9.10.9 Wizard UX — extend W3, do not rewrite **(P)**

**Reuse pattern:** OGRE **`OnLeave_OgreWinPrerequisites`** — one missing dependency per forward click, `return false` to stay on page **(S)** `ogre/wizard.script` ~1046–1105.

**W3 unchanged assets **(S)****: `gdal/files/main.cpp`, `regions.geojson`, `SetupProject` link/DLL staging, Debug/Release console targets **§9.9**.

**Smallest page plan **(P)****:

1. Insert **before** `AddProjectPathPage` (or replace diag-only path): **`GdalWinPrerequisites`** info page when `GdalWinBlockReason()` non-empty **(P)** — mirrors OGRE tool/prereq text, not XRC.
2. **`OnLeave_GdalWinPrerequisites`**: if tools OK (`WinSdkCompiler access=works`, `WinCMakeProbe`, `WinGitProbe`), run **one** missing stack member via acquire/configure/build/install sequence; refresh `GdalWinBlockReason()`; return **false** until stack complete **(P)**.
3. Existing **project path + compiler** pages and **`SetupProject`** run only when stack complete (current **`GdalWinStackAllowForward`** / **`GdalWinAllowForward`** **(S)** `gdal/wizard.script`).
4. Update intro copy: first-use provisioning may take **substantial time**; no fixed duration **(P)** **(OQ2)**.

**Tool discovery **(S)****: reuse `Wizard.WinCMakeProbe`, `Wizard.WinGitProbe`, `Wizard.WinSdkCompiler` — same as FLTK/OGRE; optional diag page if `access!=works` **(P)**.

#### 9.10.10 Failure, cancellation, recovery **(P)**

| Phase | On cancel **(S)** | Artifacts left | Report installed? **(P)** |
|-------|-------------------|----------------|---------------------------|
| `WinSdkStage` | `cancelled=1` **(S)** `FormatWinSdkFetch` | stage dir under `_cb_stage` | **no** |
| `WinGitClone` | `cancelled` in `FormatWinGitClone` **(S)** | partial clone possible | **no** until `DepInstalled` |
| `RunCMake` | user closes dialog; process killed **(S)** | build tree partial | **no** until install + `DepInstalled` |
| `WinDepInstall` / future `WinGdalInstall` | failed run | prior install prefix unchanged | **only** if `DepInstalled` passes |

**Recovery test **(P)**** (W4D, not W4A): cancel GDAL build after PROJ **COMPLETE**; restart wizard → PROJ **SKIP**, GDAL **RESUME** build.

#### 9.10.11 Implementation substeps **(P)** — not authorized until W4B

##### W4B — First-use provisioning

| Item | Content **(P)** |
|------|-----------------|
| **Objective** | Prerequisite page + one-at-a-time stack install from pins |
| **Files** | `gdal/wizard.script` (pages, `GdalWinAcquire*`, pin constants from `*.pin.txt`); `wiz.cpp` + `wiz` bindings for **`WinGdalConfigure`/`Build`/`Install`**; optional minimal `wincmake.cpp`/`winsdk.cpp` for SQLite place + GDAL sha256 pin + **`BuildWinGdal` parallel 2** |
| **Reuse** | `WinSdkStage`, `WinGitClone`, `WinDep*`, `WinCMakePaths`, OGRE sequencing |
| **Tests** | Fresh host (current **INS)** → full stack → W3 project builds/runs |
| **Accept** | **§9.10.12** A–K, Q, R, U partial |
| **Stop** | Any dep fails after good-faith retry; no fallback toolchain |
| **Exclude** | W5 installer zip, kantone, W3 template logic changes |

##### W4C — Reuse and incomplete-install recovery

| Item | Content **(P)** |
|------|-----------------|
| **Objective** | Skip complete deps; detect incomplete; resume caches |
| **Files** | primarily `gdal/wizard.script`; may touch `DepInstalled` messaging only if needed |
| **Tests** | Second project **T**; delete `bin/libgdal-37.dll` only → **INCOMPLETE** **N**; rebuild cache reuse **L** |
| **Accept** | **§9.10.12** L–P, M, N, O |
| **Stop** | Incorrect skip (wrong compiler) |

##### W4D — End-to-end wizard verification

| Item | Content **(P)** |
|------|-----------------|
| **Objective** | GUI-only first + second GDAL project; §8 output |
| **Tests** | Clean PATH **V**; FLTK smoke **W**; GDAL **`--parallel 2`** log **I** |
| **Accept** | **§9.10.12** full checklist |
| **Exclude** | **Y** W5 |

#### 9.10.12 W4 acceptance checklist **(P)** — **NOT PASSED** (W4 not implemented)

| ID | Criterion | PASS **(R)** | FAIL | GUI mandatory? |
|----|-----------|--------------|------|----------------|
| A | Missing stack detected | Prerequisite page / block before project | Silent broken project | **yes** |
| B | WinLibs compiler validated | `access=works`, x64 mingw | wrong toolchain | **yes** |
| C | CMake/Git/acquisition tools | probes `works` | missing git/cmake | **yes** |
| D | SQLite D–G pipeline | `DepInstalled(sqlite3)` | any step fails | **yes** |
| E | PROJ | `DepInstalled(proj)` | | **yes** |
| F | GEOS | `DepInstalled(geos)` | | **yes** |
| G | GDAL | `DepInstalled(gdal)` | | **yes** |
| H | Order SQLite→PROJ→GEOS→GDAL | logs sequence | out of order | review log |
| I | GDAL `--parallel 2` | build log | unbounded parallel | **yes** |
| J | No forbidden toolchain | no msys/vcpkg in cache paths | contamination | log |
| K | W1 pins/options preserved | pin files + `gdal-3.11.5-win.options` unchanged | drift | review |
| L | Reuse valid source/cache | no re-download | redundant full clone | **yes** |
| M | Skip complete installs | second wizard fast | rebuild | **yes** |
| N | Incomplete detected | partial prefix → error | false complete | **yes** |
| O | Cancel ≠ installed | `DepInstalled` false after cancel | false positive | **yes** |
| P | Resume after interrupt | continue build | dead end | **yes** |
| Q | First project generated | valid `.cbp` | | **yes** |
| R | First build CB | 0 errors | | **yes** |
| S | First run CB | §8 console | | **yes** |
| T | Second project no rebuild | no compile of deps | | **yes** |
| U | §8 output unchanged | five points + boundary | | **yes** |
| V | No global PATH | run without GDAL on PATH | | **yes** |
| W | Other wizards OK | FLTK/SDL3 open | regression | spot check |
| X | No new framework | script + existing bindings | new orchestrator class | review |
| Y | No W5 work | | installer gate started | review |

**W4 milestone:** **NOT IMPLEMENTED** — no **PASS** rows until W4D **(R)**.

#### 9.10.13 W4 open questions **(OQ)**

| ID | Topic |
|----|--------|
| **W4-OQ1** | Apply **`gdalIsolateToolchain`** to **all** stack `WinDepConfigure`/`Build` calls vs GDAL-only **§9.10.7** |
| **W4-OQ2** | Record **GDAL tar.gz sha256** in pin vs compute at first W4B download **(S)** `StageWinSdk` requires hash |
| **W4-OQ3** | SQLite staging: new C++ place helper vs Squirrel file copy **(S)** `PlaceWinSdkSource` CMake guard |
| **W4-OQ4** | Reuse left-over **`gdal-3.11.5.tar.gz`** in `%TEMP%` on D: — wizard always stages under `_cb_stage` **(P)** ignore unless user copies |
| **W4-OQ5** | Whether **`WinCMakeProbe`** must pass before stack (bundled MinGW `cmake.exe` via `AdoptMingwCMake` **(S)**) |

#### 9.10.14 W4A status

| Milestone | Status |
|-----------|--------|
| **W4A** investigation + this plan | **COMPLETE 2026-12-26** |
| **W4B** first-use provisioning | **INCOMPLETE 2026-12-26** — code landed **§9.10.15**; GUI stack run **not demonstrated (R)** |
| **W4C/D** | **NOT STARTED** |
| **W4 milestone acceptance** | **NOT ACCEPTED** |

#### 9.10.15 W4B implementation record **(2026-12-26)**

**Scope:** First-use GDAL stack provisioning in the Windows GDAL project wizard (W4B only; no W4C recovery, no W4D E2E gate, no W5).

**Source changes (S):**

| File | Change |
|------|--------|
| `wiz.cpp` | Squirrel bindings `Wizard.WinGdalConfigure`, `WinGdalBuild`, `WinGdalInstall` → `ConfigureWinGdal` / `BuildWinGdal` / `InstallWinGdal` |
| `wincmake.cpp` | `BuildWinGdal` uses fixed **`--parallel 2`** (not `BoundedJobCount()`) **(S)** |
| `winsdk.cpp` | `PlaceWinSdkSource`: **`libraryId == sqlite3`** accepts amalgamation (`sqlite3.c`, `sqlite3.h`, `shell.c`) without `CMakeLists.txt` in stage/dest **(S)** |
| `gdal-3.11.5-release.pin.txt` | `sha256=34BE6252DB27C3317D1A9C61791F5A576DF6821CBC5B58F6C1DE46C352D3F8CF` **(R)** from approved URL download to `D:\Users\thoma\AppData\Local\Temp\gdal-3.11.5-w4b-verify.tar.gz` |
| `gdal/wizard.script` | Intro + **compiler page** + **GdalWinPrerequisites** (OGRE-style one-dep-per-forward): SQLite → PROJ → GEOS → GDAL via `WinSdkStage`/`WinSdkPlace`, `WinGitClone`, `WinDep*`, `WinGdal*`; install probes before next dep **(S)** |

**Capability gaps closed (S):** W4A **W4-OQ2** (GDAL pin hash), **W4-OQ3** (SQLite placement), missing `WinGdal*` Squirrel exports, wizard orchestration skeleton.

**Build evidence (R):**

- `CodeBlocks_wx33_64.cbp` target **Scripted wizard** rebuilt `devel33_64/share/CodeBlocks/plugins/scriptedwizard.dll` (2026-12-26); `strings` shows `WinGdalConfigure` / `Wiz_WinGdalConfigure` registered.
- `wizard.script` copied to `devel33_64/share/CodeBlocks/templates/wizard/gdal/wizard.script` for devel-tree runs **(R)**.

**First-use provisioning test (R):** **Not run.** Full sequential SQLite→GDAL through the GDAL wizard GUI was **not** exercised in this session (hours-long builds + GUI consent dialogs). Maintainer `w1a-sqlite3-verify.bat` was attempted but aborted: batch invokes `powershell` which was not on `PATH` in the agent shell **(R)** — does **not** validate wizard `WinSdkStage`.

**W4B checklist (task §17 mapping):**

| ID | Criterion | Result |
|----|-----------|--------|
| A | GDAL prerequisite page | **NOT TESTED** |
| B | Native WinLibs compiler validated | **NOT TESTED** (logic: `OnLeave_CompilerPage` → `GdalWinCompilerReason` only) **(S)** |
| C | Missing stack detected | **NOT TESTED** (`GdalWinNeedsProvisioning` / `GdalWinFirstMissingDependency`) **(S)** |
| D–F | SQLite acquire/configure/build/install/validate | **NOT TESTED** |
| G–L | PROJ / GEOS pipelines | **NOT TESTED** |
| M | GDAL archive hash verified | **PASS (R)** |
| N–Q | GDAL acquire/build/install/validate / order / parallelism | **P**: **P** parallel 2 **(S)**; rest **NOT TESTED** |
| R | Dependency order preserved | **NOT TESTED** **(S)** script order SQLite→PROJ→GEOS→GDAL |
| S | No forbidden toolchain contamination | **NOT TESTED** |
| T | W3 project generation preserved | **NOT TESTED** (`SetupProject` unchanged) **(S)** |
| U | No W4C/W4D/W5 work | **PASS (S)** |

**Unpack fix (2026-12-26):** SQLite stages had a valid zip but empty `unpack\` **(R)**. `System32\tar.exe` unpack from the IDE process still left `unpack\` empty **(R)** while manual `tar` worked **(R)**. **`.zip` archives** (SQLite amalgamation, GLFW, SDL3, Raylib, …) now unpack with **`wxZipInputStream`** in-process; **`.tar.gz`** still uses `tar` **(S)**. Ensure **`scriptedwizard.dll`** is the devel build (installed copy was stale 2025-12-24 vs devel 2025-12-26) **(R)**.

**Remaining W4B blockers:** Re-test SQLite **Next** after rebuilding `scriptedwizard.dll`; then continue stack through PROJ/GEOS/GDAL **(R)**.

**Remaining W4C/D:** Recovery, reuse/skip rules, second-project fast path, §8 console run — **not started**.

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
7. **Accept boundary-point** semantics in acceptance tests **§8** — **specified (P)** for W3; W2 used separate Swiss FGDB semantics **§9.8**.
8. **Milestone authorization** — **W1–W3 ACCEPTED (2026-12-26)** **§9.4–§9.9**; **W4A COMPLETE** **§9.10** — **W4B–D** await explicit implementation go-ahead; **W5** not started **(P)**.

---

## 12. Appendix — file locations **(S)**

| Area | Path |
|------|------|
| Win CMake/Git/SDK | `src/plugins/scriptedwizard/wincmake.{h,cpp}`, `wingit.{h,cpp}`, `winsdk.{h,cpp}` |
| Bindings | `src/plugins/scriptedwizard/wiz.cpp` ~2609–2968 |
| Patches/options | `src/plugins/scriptedwizard/resources/patches/` |
| OGRE orchestration | `src/plugins/scriptedwizard/resources/ogre/wizard.script` |
| FLTK orchestration | `src/plugins/scriptedwizard/resources/fltk/wizard.script` |
| GDAL W1 resources / harness | `src/plugins/scriptedwizard/resources/gdal/` (**§9.4–§9.7**), **`AGENTS.md`** |
| GDAL W3 wizard | `resources/gdal/wizard.script`, `resources/config.script` registration **§9.9** |
| W2 reference (external) | kantone `src/Gdal/` — temp copy **§9.8** only |
| Zip SDK pattern | `src/plugins/scriptedwizard/resources/sdl3/wizard.script` |
| macOS brew pattern | `src/plugins/scriptedwizard/resources/opencv/wizard.script` |
| Overview index | `plans/versioning_plan.md` (to be updated when v4.12.x ships) |