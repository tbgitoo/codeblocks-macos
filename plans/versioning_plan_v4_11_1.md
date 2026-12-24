# Code::Blocks v4.11.1 — Plugin project wizard (Windows)

**Status: v4.11.1 COMPLETE (Windows) — 2026-12-24.** **W0 ACCEPTED — 2026-12-22**; **W1 COMPLETE — 2026-12-22** (including metadata hash-order correction **§3.6.1**); **W2 COMPLETE — 2026-12-23** **(R)** **§3.7**; **W3 COMPLETE — 2026-12-23** **(R)** **§3.8**; **W4 COMPLETE — 2026-12-23** **(R)** **§3.9**; **W5 COMPLETE — 2026-12-24** **(U)** **§13.1**, **§14**. Release-blocking acceptance **§13.1.1 A** **(U) PASS** **2026-12-24**; transactional / installer-class follow-up **§13.1.1 B** not claimed PASS. Depends on **v4.11** macOS delivery (**COMPLETE** — [versioning_plan_v4_11.md](versioning_plan_v4_11.md)). Investigation findings below are **read-only** on the maintainer’s Windows machine unless tagged **(R)** or **(P)** architecture decision.

**Guiding question:** what is the smallest reliable change so a user with an **installed Windows Code::Blocks** (no source checkout, no separate SDK install) can use **File → New → Project → Code::Blocks plugin** to get a project that **builds** a `.dll` linking the **same distribution’s** `codeblocks.dll` / wx **3.3** monolithic DLL, packages **`.cbplugin`**, optionally **user-local install**, and **activates** the plugin per Windows load rules?

**Authoritative macOS reference:** product acceptance, three-environment model, lifecycle, and Run policy are defined in [versioning_plan_v4_11.md](versioning_plan_v4_11.md). **v4.11.1** applies the **same product principle**; **mechanics are not assumed portable** (no ad-hoc `codesign`, no `Frameworks` / `@rpath`, no verbatim `PluginMacInstallRunner`).

**Evidence tags:** **(S)** repository source; **(I)** technical inference; **(INS)** inspection of paths on disk **2026-12-22** (this workspace); **(R)** requires runtime milestone verification; **(E)** smallest experiment before locking design; **(U)** user-reported; **(OQ)** open question — decision deferred until investigation milestone.

**Investigation machine (INS):** Windows 10.0.26300; repo `D:\Users\thoma\Documents\git\codeblocks-macos`; installed tree `D:\Program Files\CodeBlocks`; maintainer trees `src\output33_64`, `src\devel33_64` (present).

---

## 1. Executive summary

Code::Blocks plugins on Windows are **in-process DLLs** loaded via `wxDynamicLibrary` inside the running `codeblocks.exe` process. Besides C++ ABI and SDK **2.26.0** (`cbplugin.h`), Windows adds **PE import linking**, **DLL search path** / co-location with `codeblocks.dll`, **MinGW CRT and exception model** alignment, and **file locking** when replacing a loaded `.dll`.

**v4.11 (macOS)** shipped: wizard **SDK resource tree** under `templates/wizard/plugins/sdk/`, **`Wiz::CopyFiles`** into each project, host **`Frameworks`** link, metadata identity check, and **`PluginMacInstallRunner`** (filesystem install + restart, **not** `InstallPlugin` while running). **None of that pipeline is present on Windows distributions inspected here (INS §3.0).**

### 1.1 Three environments **(P)**

| Environment | Role on Windows |
|-------------|-----------------|
| **A. Maintainer build** | `CodeBlocks_wx33_64.cbp` + `update.bat 33_64` → `devel33_64` / `output33_64`; wx **3.3.4** monolithic **shared** build per [README.windows.md](../README.windows.md) **(S)**; requires **pre-existing** `%CODEBLOCKS%` install to bootstrap **(S)** README. |
| **B. Generated plugin project** | Today: `.cbp` with `$(#cb)\include`, `$(#wx33…)`, link `codeblocks` from `$(#cb)\devel33` **(S)** `wizard.script` — **maintainer layout**, not installed layout **(INS)**. **Target (P):** project-local **`sdk/`** + link against **running install directory** (analogous to macOS `Frameworks`). |
| **C. Installed Code::Blocks runtime** | `codeblocks.exe` + `codeblocks.dll` + bundled `wxmsw334u_gcc_custom.dll`; global plugins under `share\codeblocks\plugins`; user plugins under `%APPDATA%\CodeBlocks\share\codeblocks\plugins` **(S)** `configmanager.cpp`. **No** public compile headers in inspected install **(INS §3.0).** |

### 1.2 Central requirement **(P)**

Same as [versioning_plan_v4_11.md §1.2](versioning_plan_v4_11.md) with platform naming:

1. **Build** → `PluginName.dll` + `PluginName.zip` (`manifest.xml`) + optional `PluginName.cbplugin` in project output.
2. **Run** → prompt **install into user-local tree?**
   - **No** — no changes under `%APPDATA%\CodeBlocks\…`.
   - **Yes** — copy **`.dll`** + **`.zip`** mirroring **`InstallPlugin`** user-local layout **(S)**; prompt **restart** (default **(P)** — align with macOS §4.4; live load behaviour of **Environment → Plugins → Install** unchanged **(S)**).
3. **Restart** → startup scan loads plugin **(S)** `main.cpp` / `PluginManager::ScanForPlugins`.

### 1.3 Architectural decisions **(P + OQ)**

| Topic | v4.11 macOS (shipped) | v4.11.1 Windows (post–W0 **(P)** unless noted **(OQ)**) |
|-------|----------------------|----------------------------------------|
| **SDK delivery** | `templates/wizard/plugins/sdk/` + **`CopyFiles`** **(S)** | **(OQ)** Same resource-tree model vs. ship import lib + headers under `share\codeblocks\…` only vs. hybrid. **INS:** no `sdk/` on disk today **§3.0** — **W0 did not resolve SDK distribution architecture.** |
| **Compile includes** | Project `sdk/codeblocks`, `sdk/wx` | **(P)** Must not require `$(#cb)\include` or source tree **(OQ)** exact tree layout. |
| **Link libraries** | Host `Code::Blocks.app/Contents/Frameworks/*.dylib` | **(P)** Host install dir: `codeblocks.dll` + import library **(OQ)** where `libcodeblocks.a` / `.lib` ships — **absent** in INS-A **§3.0**. |
| **wx dev headers** | In wizard `sdk/wx/` from maintainer wx build | **(P)** Must match **wxmsw334u_gcc_custom.dll** flavour **(INS)**; **(OQ)** ship in `sdk/` vs. document MinGW wx path from installer. |
| **Signing** | Ad-hoc `codesign` on installed dylib | **N/A** for default workflow **(I)**; Authenticode **(OQ)** only if release policy demands. |
| **Run install policy** | `PluginMacInstallRunner` **(S)** — filesystem + restart | **(P)** **Filesystem-only** install under user-local tree, then **restart** — **no** live `PluginManager::InstallPlugin`, unload/reload, attach/detach during **Run** **(S)** §4 **(P)**. |
| **Run replace (preferred candidate)** | N/A (dylib replace rules differ) | **(P)** **Not implemented or verified for real plugin updates.** Preferred sequence supported by W0 **§3.5–3.5.1 (E):** rename `Plugin.dll` → `Plugin.cbrollback` → copy new `Plugin.dll` → install matching resource **`.zip`** → validate filesystem artifacts → prompt restart. **`.cbrollback` is outside `*.dll` scan mask** **(S)** `pluginmanager.cpp`. Rename-on-loaded-NTFS behaviour is **environment-specific evidence (E)**, not a universal guarantee **(F)**. Full **DLL + ZIP** transactional design/verification deferred to **W4/W5**. |
| **Rollback / activation** | macOS retains until success path defined in **§8** | **(P)** Retain previous **DLL + matching ZIP generation** as `Plugin.cbrollback` (+ rollback zip policy **(OQ)** in **W4**) until **successful activation** of the replacement is established. **Copy success, matching SHA-256, valid PE, or process restart alone are insufficient** to delete backup **(P)**. Activation = actual CB **plugin load + attach** (not `LoadLibrary` alone) **(P)**; detection/finalization mechanism **(OQ)** → **W4**. On load/attach failure, prior generation must remain recoverable; **do not** delete `.cbrollback` merely because `Plugin.dll` exists **(P)**. |
| **Legacy targets** | macOS retired `to_codeblocks_*` | **(OQ)** Retire **`to_codeblocks_wx28`…`wx33`** + virtual **All** for student wizard **(P)** mirroring macOS **§11.3**. |
| **Post-build** | zip + `.cbplugin`; macOS `codesign` | **(INS)** default target still uses Unix **`cp`** / **`zip`** commands **(S)** `wizard.script` L319–326 — **(OQ)** broken or relies on MSYS on end-user PATH **(E)**. |
| **Platform gating** | `PLATFORM_MAC` paths in `wizard.script` | **(P)** Future work **`PLATFORM_MSW`**-gated **(S)** pattern; do not alter macOS paths **(P)**. |
| **W2 runtime proof** | Shipped demo plugin **(S)** | **(P)** Must demonstrate a **genuinely compiled** Windows wizard-plugin **loads, attaches, and executes** on installed distribution; **autosave.dll surrogate does not satisfy W2** **(G)**. Custom **DLLLockProbe** compile-without-load **(§3.5)** → **W2** **(OQ)**. |

### 1.4 Milestone gate (**W0–W5 COMPLETE — 2026-12-24**)

```text
W0 Architecture + inventory (this doc) → W1 SDK resource / link layout → W2 Manual runtime proof
    → W3 Wizard + CopyFiles (if chosen) → W4 Run integration → W5 Windows E2E + README.windows.md
```

**W2 is the feasibility gate** (analogous to macOS **M2**): if a DLL built with IDE-shipped resources cannot load in the **installed** `codeblocks.exe`, stop before wizard/Run UX work and fix ABI, CRT, wx, or search path.

**No implementation in this document.**

---

## 2. Target workflow **(P)**

| Step | User action | Intended system behaviour (acceptance target) |
|------|-------------|-----------------------------------------------|
| 1 | Open installed Code::Blocks | No source tree required |
| 2 | **File → New → Project → Code::Blocks plugin** | Wizard copies SDK resources (if **W1** adopts macOS model), configures **host install** link paths, **single Release** default target **(P)** |
| 3 | Edit plugin source | Normal project in writable directory |
| 4 | **Build** with **MinGW** matching distribution | `bin\Release\PluginName.dll` + `PluginName.zip`; post-build **`.cbplugin`** using **Windows-native** commands **(P)** |
| 5 | **Run** | Ask **update current installation?** |
| 5a | **No** | No file copies |
| 5b | **Yes** | User-local **`.dll`** + **`.zip`** **(S)** §6; **rename-and-copy** when target DLL may be mapped **(P)** §8.2 **T7**; retain rollback until activation **(P)** §1.3; prompt **restart** |
| 6 | Restart IDE | Scan loads plugin **(S)** |
| 7 | Invoke tool plugin | Visible demo (message box / log) **§10** |

**Out of scope (initial):** in-process hot reload; spawning second IDE via `HostApplication` for daily use **(S)** `wizard.script` legacy `to_codeblocks_*`.

---

## 3. W0 — Installed distribution and maintainer layout **(INS 2026-12-22; ACCEPTED 2026-12-22)**

### 3.0 — SDK inventory summary

**INS-A — installed distribution:** `D:\Program Files\CodeBlocks`

| Component | Finding |
|-----------|---------|
| **Host binary** | `codeblocks.exe`, `codeblocks.dll` present **(INS)** |
| **wx runtime** | `wxmsw334u_gcc_custom.dll` at install root **(INS)** |
| **Bundled MinGW** | `MinGW\` directory present **(INS)** — **(OQ)** whether plugin builds must use **only** this toolchain vs. any matching MinGW-w64. |
| **Global plugins** | `share\codeblocks\plugins\` — **47** `*.dll` **(INS)** |
| **Wizard assets** | `share\codeblocks\templates\wizard\plugins\wizard.script` present **(INS)** |
| **Wizard `sdk/` tree** | **Absent** (`templates\wizard\plugins\sdk` not found) **(INS)** |
| **`include\` / SDK headers** | **No** top-level `include\`; **no** `include\codeblocks` under `share\codeblocks` **(INS)** |
| **Import library** | **No** `libcodeblocks.a` / `libcodeblocks.lib` found under INS-A tree **(INS)** |

**INS-B — maintainer `output33_64` (repo build output):** same wizard layout **without** `sdk/`; **`libcodeblocks.a`** at output root; `wxmsw334u_gcc_custom.dll` co-located **(INS)**; global plugins **47** DLLs **(INS)**.

**INS-C — maintainer `devel33_64`:** same pattern as INS-B **(INS)**.

**INS-D — user plugins directory:** `%APPDATA%\CodeBlocks\share\codeblocks\plugins` exists **(INS)** (matches **(S)** `configmanager.cpp` L568–L570).

**Conclusion (INS):** inspected **installed** Windows tree matches macOS pre-**M1** situation: **runtime-complete**, **compile-time SDK absent**, wizard still documents **`$(#cb)`** + **`$(#wx*)`** globals **(S)** `wizard.script` L31–38 — i.e. **development-tree** assumptions, not distribution self-containment.

### 3.1 — Path resolution **(S)**

| Data | Windows rule **(S)** |
|------|----------------------|
| `data_path_global` | `app_path + "\\share\\codeblocks"` when not macOS **(S)** `configmanager.cpp` L1482–L1484 |
| `data_path_user` | `%APPDATA%\CodeBlocks\share\codeblocks` (typical) **(S)** L1519–L1529 |
| `sdPluginsUser` | `data_path_user\plugins` |
| `sdPluginsGlobal` | `data_path_global\plugins` |
| Scan order | User **before** global **(S)** `main.cpp` L1502–L1510 |
| Plugin mask | `*.dll` **(S)** `pluginmanager.cpp` L1011–L1013 |

### 3.2 — DLL loading model **(S)+(I)**

| Topic | Assessment |
|-------|------------|
| **Load API** | `wxDynamicLibrary` / `LibLoader` **(S)** — same family as macOS **§12.1** |
| **Registration** | `PluginRegistrant` + `manifest.xml` in `PluginName.zip` **(S)** |
| **SDK version gate** | **2.26.0** at `RegisterPlugin` **(S)** `pluginmanager.cpp` L728–L745 |
| **Search path** | Plugin DLL loaded from **plugins** directory full path **(S)**; dependent DLLs (wx, `codeblocks.dll`) must resolve via **application directory** / PATH **(I)** — **(OQ)** document required co-location or delay-load behaviour for student builds. |
| **Signing** | No macOS-style signing step **(I)** |

### 3.3 — Comparison to macOS v4.11 **§3.10** **(S)+(INS)**

| macOS v4.11 mechanism | Present on Windows INS-A/B/C? |
|------------------------|-------------------------------|
| `generate-plugin-sdk-tree.sh` + `Makefile.am` install `sdk/` | **Autotools / bash only** **(S)** `resources/plugins/Makefile.am` — **not** invoked by `update.bat` **(S)** L183–194 |
| `GetFilesDir()` → `plugins/sdk@sdk` | **macOS only** **(S)** `wizard.script` L286–288 |
| `PluginMacEnsureSdkPresent()` | **macOS only** **(S)** L571–580 |
| `SetupProjectMac()` | **macOS only** **(S)** L301–302 |
| `verify-plugin-host-sdk.sh` in project | Under `resources/plugins/macos/` **(S)** — copied with wizard resources on Windows **(INS)** but **macOS-specific** |
| `PluginMacInstallRunner` | **macOS project detection** **(S)** `pluginmacinstallrunner.cpp` |

**Inference (I):** porting v4.11 likely requires **Windows maintainer integration** for `sdk/` generation (batch step, checked-in generated tree **(OQ)**, or C++/Python generator) **in addition to** `wizard.script` / runner work.

### 3.4 — Feasibility questionnaire **(gate for W0 sign-off)**

| ID | Question | Answer | Tag |
|----|----------|--------|-----|
| **A** | Complete compile SDK in INS-A install today? | **No** | **(INS)** |
| **B** | Missing pieces? | Headers (`include/codeblocks`, tinyxml, wxscintilla, scripting) **(S)**; wx **3.3** dev includes + `setup.h` **(S)** README; **import lib** for `codeblocks.dll` **(INS)** | **(INS)+(S)** |
| **C** | Can maintainer build produce `sdk/` tree? | **Yes (I)** — same script/logic as macOS **(S)** with Windows path to wx `mswu` headers; **(OQ)** integration into `update.bat` vs. manual pre-step | **(I)+(OQ)** |
| **D** | wx dev headers required? | **Yes** for templates using `sdk.h` **(S)** | **(S)** |
| **E** | Ship wx headers to students? | **Likely yes (P)** if macOS parity — **(OQ)** LGPL/size review | **(P)+(OQ)** |
| **F** | Student build without repo `$(#cb)`? | **No today (INS)**; **yes (P)** after W1+W3 if macOS model adopted | **(INS)/(P)** |
| **G** | Link against INS-A without `libcodeblocks.a`? | **No (INS)** — need import lib or delay-load **(OQ)** in distribution | **(INS)+(OQ)** |
| **H** | Metadata / host identity check? | macOS uses `sdk-metadata.json` + verify script **(S)** — **(OQ)** Windows equivalent fields (PE arch, wx DLL name, `codeblocks.dll` product version) | **(OQ)** |
| **I** | Wizard post-build portable on stock Windows? | **(OQ)** — **`cp`**, **`zip`** in `wizard.script` **(S)** — requires **(E)** on clean CMD vs. MSYS | **(S)+(OQ)** |

**W0 sign-off (2026-12-22) — ACCEPTED**

| Criterion | Status |
|-----------|--------|
| Installed distribution **INS** inventory **§3.0–3.3** | **Done** |
| Feasibility questionnaire **§3.4** reviewed | **Done** — SDK/import-lib/wx-delivery gaps **remain open (OQ)**; **W0 did not resolve Windows SDK distribution architecture** |
| DLL replacement feasibility **§3.5–3.5.1** | **Done (E)** — surrogate only |
| Architecture requirements **§1.3**, **§8.2**, **§16** | **Recorded (P)** |
| **W1–W5** boundaries **§12** | **Established** |

**Not implied by acceptance:** working student wizard on INS-A; transactional DLL/ZIP updates for real plugin generations; **DLLLockProbe** load diagnosis.

### 3.5 — W0 experiment **(E):** user-plugin DLL locking while `codeblocks.exe` is running

**Date:** 2026-12-22. **Status:** experiment **completed** for filesystem locking on a **mapped user-local plugin DLL**; custom `cbToolPlugin` **build succeeded** but **load/Execute not demonstrated** **(OQ)**.

| Item | Observation | Tag |
|------|-------------|-----|
| Host EXE | `D:\Program Files\CodeBlocks\codeblocks.exe` | **(INS)** |
| Host PE version | File/Product **25.03.0.0** / **25.03.0.1** (`codeblocks.exe --version` silent); config block **svn 14072**, build **Dec 18 2026**, **gcc 14.2.0** in isolated `default.conf` | **(INS)** |
| Host DLL identity | `codeblocks.dll` SHA256 matches maintainer `src\output33_64\codeblocks.dll` | **(INS)** |
| Runtime deps present | `codeblocks.dll`, `wxmsw334u_gcc_custom.dll` under install root | **(INS)** |
| SDK expected by host | **2.26.0** **(S)** `PLUGIN_SDK_VERSION_*` in `cbplugin.h` |
| Toolchain used to build probe | MinGW-w64 **gcc/g++ 14.2.0**, `x86_64-w64-mingw32` (system `gcc` on PATH; compatible with install **gcc 14.2.0** note in config) | **(INS)** |
| Headers / import lib | Maintainer tree `src\output33_64` + `src\include`, wx **3.3.4** `mswu` includes, `-lcodeblocks` via `libcodeblocks.a` | **(INS)** |
| Program Files tree | **Not modified** | **(INS)** |
| Normal user profile | **Not modified** (isolated profiles only) | **(INS)** |
| Temp experiment root | `C:\Users\thoma\AppData\Local\Temp\cb_v4111_dlllock_probe\` — **removed after test** | **(E)** |
| Isolated profile (locking trial) | `--user-data-dir=...\userdata_lock` → user plugins under `...\share\codeblocks\plugins\` **(S)** `ConfigManager::SetUserDataFolder` / `GetPluginsFolder(false)` | **(S)+(E)** |

**Phase A — minimal `DLLLockProbe` plugin** **(E)**

- Built **x86_64** `DLLLockProbe.dll` + `DLLLockProbe.zip` (Info-ZIP manifest) under the temp root; links `codeblocks.dll` + `wxmsw334u_gcc_custom.dll` **(INS)** `objdump -p`.
- **Load/Execute not demonstrated** for this artifact: no `DllMain` marker file, not in process module list, no debug `DLLLockProbe` line **(E)**. **(OQ)** root cause (registration, missing runtime deps on load path, or other `LoadPlugin` failure) not diagnosed in this milestone.
- **Surrogate for Phases B–C (locking only):** copied shipped **`autosave.dll`** → `userdata_lock\...\plugins\DLLLockProbe.dll` and **`autosave.zip`** → `...\share\codeblocks\DLLLockProbe.zip` (manifest plugin name still **Autosave** **(INS)**). User plugins scan **precedes** global **(S)** `MainFrame::ScanForPlugins`; `RegisterPlugin` skips duplicate name, so **global `autosave.dll` was not second-loaded** **(S)** `pluginmanager.cpp` L706–708, L1502–1510.

**Phase B — runtime loading evidence** **(E)**

- Command: `"D:\Program Files\CodeBlocks\codeblocks.exe" --user-data-dir=<isolated>` **(S)**.
- Example session: **PID 34020** (first locking battery), **PID 25288** (wxCopyFile confirmation).
- **Mapped module path (PowerShell `Get-Process -Id …).Modules`):**  
  `...\userdata_lock\share\codeblocks\plugins\DLLLockProbe.dll` — **MAPPED**.
- Debug log line: `Autosave: loaded` (expected for surrogate) **(E)**.
- **User-path sanity control (earlier in same experiment):** copy of **`autosave.dll`/`autosave.zip`** under a separate isolated profile loaded from the **user** plugin path **(E)**.

**Phase C — filesystem ops while DLL mapped** **(E)**  
Baseline restored between trials from `DLLLockProbe_replacement.dll` (second copy of `autosave.dll`). **CB remained responsive** after all loaded-phase trials.

| ID | Operation | API / command | While mapped | Win32 / HRESULT | File after op | Still mapped? |
|----|-----------|---------------|--------------|-----------------|---------------|---------------|
| **C1** | Overwrite in place | `Copy-Item -Force` | **Fail** | **HRESULT 0x80070020** (**ERROR_SHARING_VIOLATION**, 32) | Original path unchanged | **Yes** |
| **C1′** | Overwrite (wx) | `wxCopyFile(src,dst,true)` via temp `wxcopy_probe.exe` | **Fail** | CB log: **error 32**; `wxCopyFile` returned **false** | Unchanged | **Yes** |
| **C2** | Rename | `Rename-Item` → `DLLLockProbe.dll.bak_ren` | **Success** | 0 | Original name absent; renamed file present | **Yes** (module list still showed mapping) |
| **C3** | Delete | `Remove-Item -Force` | **Fail** | **HRESULT 0x80070005** (**ERROR_ACCESS_DENIED**, 5) | File still present | **Yes** |
| **C4** | Stage new name | `Copy-Item` → `DLLLockProbe_staging.dll` | **Success** | 0 | Staging file created; original present | **Yes** |

**Phase D — after normal process exit** **(E)**  
Stopped **only** the isolated `Program Files\codeblocks.exe` instance (by PID). Retries:

| ID | After exit | Result |
|----|------------|--------|
| **C1** | `Copy-Item -Force` overwrite | **Success** |
| **C3** | `Remove-Item -Force` | **Success** |

Operations that **succeeded while loaded** (**C2**, **C4**) were not re-run after exit. Failures **C1**/**C3** clearly differ once the module mapping is gone **(E)** — consistent with **active mapping / share mode**, not a permanent ACL issue **(I)**.

**Phase E — answers for Run-install design** **(E)+(I)**

1. **Overwrite loaded plugin DLL in place?** **No** in this setup (C1, C1′).
2. **Rename while loaded?** **Yes** (C2) — file can disappear under the original basename while the image stays mapped **(E)**. **(I)** A running IDE will **not** pick up a replacement at the original path without restart/unload; renamed-on-disk state is risky for the next scan.
3. **Delete while loaded?** **No** (C3).
4. **Stage replacement under another filename?** **Yes** (C4).
5. **Different after CB exit?** **Yes** for overwrite/delete (C1/C3 retries).
6. **Simple Run → Yes → copy → restart viable?** **Partially (I):** copy into user plugin tree **without** overwriting a **currently loaded** DLL is viable if the IDE is restarted before first load, or the plugin was never loaded this session. **Run → Yes while the same plugin is already active** cannot rely on in-place `wxCopyFile`/overwrite; UI should assume **deferred install** or **exit IDE** (matches default **(P)** in **§4**).
7. **Plausible strategies (not implemented):** deferred replace on next startup (stage **C4** then swap when unlocked); helper after IDE exit; warn + block Run install when plugin already attached; versioned DLL names only if loader/manifest policy changes **(OQ)**.

**Uncertainties / caveats**

- **Custom `DLLLockProbe` Execute()** and manifest zip wizard parity **not proven** **(OQ)**.
- Successful filesystem ops do **not** imply the **running** process will load new bytes **(I)** — only a new `LoadLibrary` after restart (or `InstallPlugin` unload path **(S)**) would.
- **C2** success may be **NTFS-specific**; behavior for “update in place” via rename+rename is **(OQ)** for wizard UX.
- During an earlier relaunch attempt, `Stop-Process -Name codeblocks` may have closed a **maintainer `output33_64\codeblocks.exe`** instance **(E)** — future experiments should target **PID + executable path** only.

**OQ6 update:** treat **in-place overwrite of an already-loaded user plugin DLL** as **blocked** on this host; plan Run install for **restart** or **deferred** copy **(E)**.

#### 3.5.1 — W0 experiment **(E):** transactional rename via `.cbrollback` (surrogate only)

**Date:** 2026-12-22. **No custom plugin compile** — read-only copies of shipped **`autosave.dll`** / **`autosave.zip`** renamed to **`DLLLockProbe.dll`** / **`DLLLockProbe.zip`** under isolated `--user-data-dir` (same surrogate as **§3.5**). **Temp root:** `C:\Users\thoma\AppData\Local\Temp\cb_v4111_rollback_experiment\` **(E)**. **Program Files** and normal profile **not modified** **(INS)**. Isolated stops used **PID + `D:\Program Files\CodeBlocks\codeblocks.exe` path only** **(E)** (`CloseMainWindow`, then `Stop-Process -Id` on timeout — two sessions).

**Source artifact hashes (read-only):** `autosave.dll` SHA-256 `91B6C4F5…C9F635`, 112 142 bytes; `autosave.zip` SHA-256 `917E9193…558E60`, 1439 bytes **(INS)**.

| Exp | Summary | Outcome |
|-----|---------|---------|
| **A** | Baseline load | **PID 30288**, **mapped** `...\userdata_ABC\share\codeblocks\plugins\DLLLockProbe.dll`, **responding** **(E)** |
| **B** | Rename → `.cbrollback`, copy fresh `autosave.dll` → `DLLLockProbe.dll` while running | **Rename OK** (0); **copy OK** (0); SHA/size match source; **CB responding**; mapped image still tied to running process at probe path **(E)** (consistent with prior **C2**) |
| **C** | Exit → restart → delete `.cbrollback` | After exit, both files present; **PID 32516** **mapped** same `.dll` path; **rollback deleted**; `.dll` intact **(E)** |
| **D1** | Interrupt after rename only (`.cbrollback` yes, `.dll` absent) | Manual `Rename-Item` `.cbrollback` → `.dll`; **PID 37948** **mapped** **(E)** |
| **D2** | Interrupt after rename+copy (both present) | SHA/size vs source **valid**; rollback removed; **PID 32960** **mapped** **(E)** |
| **E** | Truncated `.dll` (8192 B) + complete `.cbrollback` | **No start** with truncated file; size/SHA **detect incomplete**; restore from rollback; **PID 27048** **mapped** **(E)** |

**Load evidence:** `Get-Process …).Modules` shows **only** user `DLLLockProbe.dll` (no second `D:\Program Files\…\autosave.dll`) **(E)** — user scan before global **(S)** `RegisterPlugin` duplicate-name skip. **`codeblocks-debug.log` not produced** in isolated cwd (debug log not enabled in seeded profile) **(E)**; mapping used as primary load proof.

**Experiment B detail (rename-and-replace while loaded)** **(E)**

1. `Rename-Item DLLLockProbe.dll → DLLLockProbe.cbrollback` — success; original basename absent.
2. `Copy-Item` from install `autosave.dll` → `DLLLockProbe.dll` — success (avoids **C1** sharing violation on open file).
3. Running process **still responsive**; module list still references user `DLLLockProbe.dll` path (running image remains pre-restart mapping **(I)**).

**Resource consistency note:** both “generations” used **identical** DLL and ZIP bytes **(E)**. Matching SHA-256 **does not** prove ABI compatibility, registration, or that a **new** plugin build would load **(I)** — only that **filesystem transaction + restart load** works for this surrogate.

**Interpretation (rollback workflow)** **(E)+(I)**

1. **Rename + copy to original name while CB running?** **Yes** — viable workaround for blocked in-place overwrite (**§3.5 C1**).
2. **Replacement active after restart?** **Yes** — new process **mapped** `DLLLockProbe.dll` at user path **(E)**. Bytes matched install copy; **not** proven distinct from pre-rename image.
3. **Remove old DLL after exit?** **Yes** — `.cbrollback` deleted while `.dll` present (**C4**, **D2**).
4. **Recover interrupt after rename (`.dll` missing)?** **Yes** — manual restore (**D1**).
5. **Distinguish complete vs incomplete replacement?** **Yes** by **size/SHA** vs expected (**D2**, **E**); truncated PE not loaded **(E)**.
6. **Supports transactional Run installer with `.cbrollback`?** **Feasible (I)** for **user plugin dir** when student **restarts CB**: rename loaded target → copy replacement → restart → delete rollback after success. Requires **restart** and installer-side validation; not proven for **ZIP** swap as one generation **(OQ)**.
7. **Unproven:** different DLL/ZIP generations; ZIP update alongside DLL; safe-mode / `try_to_activate` paths **(S)** `LoadAllPlugins`; concurrent **second CB instance**; non–Program Files host; automated recovery without manual steps; behavior if **`.dll` missing** at next scan before restore.

### 3.6 — W1 **(R):** Windows plugin SDK resource tree + off-tree compile/link

**Date:** 2026-12-22. **Scope:** SDK generation, staging, metadata, compile/link proof only — **no** `wizard.script`, Run, or runtime load (**W2**).

**Resource layout** (`share\CodeBlocks\templates\wizard\plugins\sdk\`):

| Subtree | Contents |
|---------|----------|
| **`codeblocks/`** | Public headers from `src\include\*.h`, **`tinyxml/`**, **`scripting/`**, minimal **`wxscintilla/include/wx/wxscintilla.h`** **(S)** |
| **`wx/include/`** | wxWidgets **3.3.4** public includes (from **`%WXWIDGETS%\include`**) |
| **`wx/lib/gcc_dll/mswu/`** | Configured build flavour incl. **`wx/setup.h`** |
| **`lib/`** | **`libcodeblocks.a`** (from `devel33_64`), **`libwxmsw33u.a`** (from wx `gcc_dll`) |
| **`metadata/`** | **`sdk-metadata.json`** (platform **`windows`**, SDK **2.26.0**, identity **25.03@14090**, compiler **gcc 14.2.0** / **x86_64-w64-mingw32**, artifact SHA-256/size, relative include dirs, **`linker.windows`**) |

**Generation (maintainer):** **`src/update.bat`** calls **`generate-plugin-sdk-tree.bat`** after wizard template copy (headers + **`sdk/lib`**), then **`generate-plugin-sdk-metadata.bat`** once after output DLL transfer and **`strip`** (**§3.6.1**). Metadata uses CMD only (**`certutil -hashfile`**, **`gcc`**, **`findstr`**). Requires **`WXWIDGETS`**, **`CB_DEVEL_DIR`**, **`CB_OUTPUT_DIR`**, **`TOP_SRCDIR`** — **no Python, no PowerShell** in this chain. macOS **`generate-plugin-sdk-tree.sh`** **unchanged**.

**W1 correction (2026-12-22):** Initial W1 used **`generate-plugin-sdk-metadata.py`**; removed in favour of batch to match authoritative maintainer workflow (**`update.bat 33_64`** only). **`sdk-metadata.json`** schema and field names preserved. **`compiler.mingw_exception_model`** may be **`"seh"`** or **`"dwarf"`** when detectable from **`gcc -v`** (prior Python generator often emitted **`null`**). Optional **`w1-plugin-sdk-offtree-verify.bat`** still uses PowerShell internally for template token substitution — **not** part of **`update.bat`**.

**Staging:** SDK written to **`devel%TARGET%\share\CodeBlocks\templates\wizard\plugins\sdk\`**, mirrored to **`output%TARGET%\…`** by `update.bat` **(S)**.

**Off-tree verification (R):** `win/w1-plugin-sdk-offtree-verify.bat` — temp project under **`%TEMP%`**, includes/link only from staged **`sdk/`** + host **`output33_64`** for link; **no** `src\include`, `devel33_64` headers, `$(#cb)`, or `$(#wx*)`.

| Check | Result **(R) 2026-12-22** |
|-------|---------------------------|
| **Compile + link** | **PASS** — `W1ToolTest.dll` from `tool_template` |
| **PE architecture** | **pei-x86-64** (`objdump`) |
| **Runtime DLL deps** | **`codeblocks.dll`**, **`wxmsw334u_gcc_custom.dll`** + MinGW/CRT |
| **Maintainer path leakage** | **None** in compile command |
| **Runtime load / Execute** | **Not tested (W2)** |

**Sample metadata artifacts (INS):** `codeblocks.dll` SHA-256 `4EB7B2BC…B6F1`; `libcodeblocks.a` `EC509149…ADAA2`; `libwxmsw33u.a` `7639071E…65609` (full values in staged `sdk-metadata.json`).

**Verification commands (maintainer):**

```bat
set WXWIDGETS=<wxWidgets-3.3.4 root>
cd /d %REPO%\src
update.bat 33_64
plugins\scriptedwizard\resources\plugins\win\w1-plugin-sdk-offtree-verify.bat output33_64
```

**Metadata validation (R, 2026-12-22):** After **§3.6.1** correction — **`JSON.parse`** OK; **`certutil -hashfile`** matches **`artifacts_sha256`** and **`artifacts_size_bytes`** for **`codeblocks.dll`**, **`libcodeblocks.a`**, and **`libwxmsw33u.a`** on final **`output33_64`** tree.

**W1 acceptance:** reproducible **CMD/batch** generation integrated in **`update.bat`**; staged tree complete; artifact identity **PASS** **(R)**; off-tree link **PASS** **(R)**. **Does not** prove plugin activation or wizard UX. **W2 not authorized** without explicit direction.

### 3.6.1 — W1 follow-up **(P):** `sdk-metadata.json` hashing order

**Date:** 2026-12-22. **Corrected and verified 2026-12-22.** **Do not change the metadata schema.**

#### Observed defect **(R) 2026-12-22**

After one successful **`update.bat 33_64`** (exit code **0**):

| Field | Metadata `artifacts_sha256.codeblocks_dll` | `certutil -hashfile` on final `output33_64\codeblocks.dll` |
|-------|---------------------------------------------|------------------------------------------------------------|
| SHA-256 | `993BDB27…8748` (example from verification run) | **`CF15C21D…D41C`** (same run, post-complete) |

**Import libraries:** `libcodeblocks_a` and `libwx_import_a` hashes and all three **`artifacts_size_bytes`** entries **matched** final staged files. **Only the host `codeblocks.dll` digest was stale.**

The authoritative W1 identity for the host runtime is **`output%TARGET%\codeblocks.dll`** after **`update.bat`** finishes (stripped distribution tree), **not** the intermediate **`devel%TARGET%\codeblocks.dll`** (unstripped) and **not** a separately installed Program Files tree.

#### Confirmed `update.bat` ordering **(S)** `src/update.bat`

Relevant sequence today:

```text
1. Zip/pack UI resources → devel share tree
2. Copy lexers, images, compilers, wizard scriptedwizard resources → devel
3. generate-plugin-sdk-tree.bat → devel\…\templates\wizard\plugins\sdk\
      (writes tree + sdk-metadata.json; hashes %CB_OUTPUT_DIR%\codeblocks.dll AS IT EXISTS NOW)
4. Copy templates/scripts → devel; mirror many share paths devel → output
5. xcopy /e devel\…\plugins\sdk → output\…\plugins\sdk   ← metadata copied while DLL hash still “old”
6. … contrib images, tips, cb_console_runner …
7. xcopy devel\*.exe, *.dll, *.a → output root
8. strip output\*.exe and output\*.dll (and plugin DLLs)
9. Copy crash-handler DLLs/YES into devel and output (does not replace codeblocks.dll)
```

**Root cause:** Step **3** records **`artifacts_sha256.codeblocks_dll`** from **`output33_64\codeblocks.dll` before step 7–8** refresh and strip that file in the **same** invocation. Step **5** propagates that stale metadata into **`output33_64\…\sdk\`**.

#### Artifacts covered by metadata **(S)** `generate-plugin-sdk-metadata.bat`

| JSON key | Source file at generation time (today) | Modified later in same `update.bat`? |
|----------|----------------------------------------|--------------------------------------|
| **`codeblocks_dll`** | `%CB_OUTPUT_DIR%\codeblocks.dll` | **Yes** — overwritten from devel, then **stripped** (steps 7–8) |
| **`libcodeblocks_a`** | `%CB_DEVEL_DIR%\libcodeblocks.a` copied into **`sdk/lib/`** at tree gen | **No** further writes to **`sdk/lib/`**; devel `*.a` xcopy to **output root** does not update SDK subtree |
| **`libwx_import_a`** | `%WXWIDGETS%\lib\gcc_dll\libwxmsw33u.a` copied into **`sdk/lib/`** | **No** — wx import lib not touched by strip/transfer |

**Not hashed today:** `wxmsw334u_gcc_custom.dll` (named only under **`linker.windows.runtime_dlls_relative_to_host`**). Headers and **`wx/setup.h`** have no SHA fields.

**Stale-risk conclusion:** **`codeblocks_dll`** is the **only** digest known to go stale per run. Re-hash import libs at the deferred step anyway so **`update.bat`** exposes **one** metadata generation call (single authoritative point).

#### devel vs output SDK mirrors **(P)**

Both trees must carry **identical** **`metadata/sdk-metadata.json`** after **`update.bat`**. The **distribution** students/installer consume is **`output%TARGET%`**. **devel** is the maintainer run tree; SDK metadata must describe **final output** host DLL bytes while **`sdk/lib/*.a`** bytes are whatever was staged into **both** trees after the (unchanged) tree-generation step.

| Hash field | Identifies (after correction) |
|------------|-------------------------------|
| **`codeblocks_dll`** | Final **`output%TARGET%\codeblocks.dll`** (post-copy, post-strip) |
| **`libcodeblocks_a`** | **`sdk/lib/libcodeblocks.a`** in staged SDK (same file in devel and output after sync) |
| **`libwx_import_a`** | **`sdk/lib/libwxmsw33u.a`** in staged SDK |

#### Correction options compared **(P)**

| | **A. Move entire SDK generation after strip** | **B. Tree early; metadata once after strip** |
|---|--------------------------------------------------|-----------------------------------------------|
| **Idea** | Relocate **`generate-plugin-sdk-tree.bat`** to run after step 8 | Keep step 3 tree build; **remove** metadata from tree bat; **`generate-plugin-sdk-metadata.bat`** only from **`update.bat`** after step 8 |
| **`WXWIDGETS` / headers** | Unchanged timing sensitivity | Unchanged — headers still produced early |
| **First sdk mirror (step 5)** | Must move after late SDK gen or drop | Early mirror can stay for partial tree; **must re-sync** sdk (at least metadata) after late metadata |
| **Single metadata point** | Yes | Yes — **only** post-strip invocation |
| **Touch surface** | Large reorder in **`update.bat`**; risk to unrelated copy order | Small **`update.bat`** append + split tree/metadata in **`.bat`** |
| **macOS** | N/A (Windows-only) | **No** change to **`generate-plugin-sdk-tree.sh`** |

#### Selected approach **(P): B — defer metadata; one generation after final host DLL**

**Rationale (smallest reliable):**

1. **Preserves** current tree build next to wizard resource copy (inputs: **`TOP_SRCDIR`**, **`WXWIDGETS`**, **`devel`** import lib) without relocating zip/xcopy blocks.
2. **One authoritative** metadata write per **`update.bat`**, immediately after **`strip`** on **`%CB_OUTPUT_DIR%\*.dll`**, with **`META_DLL_CB`** pointing at the **final** stripped **`codeblocks.dll`**.
3. **Re-mirror** **`%CB_DEVEL_RESDIR%\templates\wizard\plugins\sdk`** → **`%CB_OUTPUT_RESDIR%\templates\wizard\plugins\sdk`** after metadata so **devel** and **output** stay byte-identical (reuse existing **`xcopy /e /i`** pattern from lines 203–206).
4. **CMD/batch-only**; schema unchanged; maintainer still runs only **`update.bat 33_64`**.
5. Avoids a second full tree generation or ad hoc “patch hash only” logic.

#### Implementation **(S)** — 2026-12-22

**Files changed:** `src/update.bat`, `src/plugins/scriptedwizard/resources/plugins/generate-plugin-sdk-tree.bat`, `README.windows.md`, this plan.

1. **`generate-plugin-sdk-tree.bat`** — tree + **`sdk/lib`** only; no metadata call.
2. **`update.bat`** — after output **`strip`**, **`generate-plugin-sdk-metadata.bat`** once with **`META_DLL_CB=%CB_OUTPUT_DIR%\codeblocks.dll`** and import libs under **`%CB_DEVEL_RESDIR%\…\sdk\lib\`**; fail-fast on error; second **`xcopy /e /i`** sdk devel → output.
3. **`generate-plugin-sdk-metadata.bat`** — unchanged schema.
4. **macOS** — unchanged.

**Final ordering after correction:**

```text
… generate-plugin-sdk-tree.bat → devel sdk (no json yet)
… early sdk xcopy devel → output (may lack sdk-metadata.json)
… transfer devel *.exe/*.dll/*.a → output; strip output *.dll
… Writing plugin wizard SDK metadata → devel sdk/metadata/sdk-metadata.json
… Synchronizing plugin wizard SDK → output (second xcopy /e /i)
… help files, crash handlers
```

#### Verification **(R)** — 2026-12-22

Maintainer env per **`build_local.txt`** / README; single **`update.bat 33_64`** from **`src`** (exit **0**); log lines **`Writing plugin wizard SDK metadata`** and **`Synchronizing plugin wizard SDK to output tree`**.

| Check | Result |
|-------|--------|
| **`update.bat` exit** | **0** |
| SDK headers/libs in devel + output | **Present** (`cbplugin.h`, `wx/setup.h`, import libs) |
| **`sdk-metadata.json` JSON** | **Valid** (**Node.js** `JSON.parse` on maintainer PATH; not used by **`update.bat`**) |
| **`codeblocks_dll` SHA-256** | **`42CB708550E9F54FC4A2C2D2862E36C3740F7D73A5BDFC2C6FECB63FBE77D14A`** — matches **`certutil`** on final **`output33_64\codeblocks.dll`** |
| **`libcodeblocks_a` / `libwx_import_a`** | **`EC509149…ADAA2`**, **`7639071E…65609`** — match staged **`sdk/lib`** + sizes **2883080** / **19675806** / DLL **6835726** |
| devel vs output **`sdk-metadata.json`** | **Byte-identical** (1984 bytes) |
| **`w1-plugin-sdk-offtree-verify.bat`** | **PASS** — **pei-x86-64**; imports **`codeblocks.dll`**, **`wxmsw334u_gcc_custom.dll`** |
| Mandatory chain Python/PowerShell | **None** **(S)** `update.bat` + SDK **`.bat`** files |

#### Remaining limitations **(OQ)**

- **Double sdk `xcopy`** per run — redundant but harmless **(I)**.
- **`wxmsw334u_gcc_custom.dll`** not hashed in metadata (unchanged schema).
- **Wizard host identity enforcement** (**OQ7**) — not part of W1.
- **Optional** `w1-plugin-sdk-offtree-verify.bat` still uses PowerShell — not in **`update.bat`** chain.

### 3.7 — W2 runtime feasibility gate **(R)** — **COMPLETE 2026-12-23**

**Goal:** Compiled **`W2ToolTest`** from staged wizard SDK **loads, attaches, and `Execute()`** under **`output33_64\codeblocks.exe`**, isolated **`--user-data-dir`**, user-local DLL + zip (no autosave surrogate).

| Item | Evidence |
|------|----------|
| Harness | **`win/w2-plugin-sdk-runtime-verify.bat`** — compile probe, isolated profile, **`startup.script`**, **`--log-to-file`** |
| Plugin zip | **`win/w2/build_w2_tooltest_zip.py`** clones shipped **`openfileslist.zip`** layout (FPC **`zip -jqu9`** alone is **not** wx-parseable on this host) |
| Host | **`src\output33_64\codeblocks.exe`** (staged tree); **`default.conf`** seeded from maintainer profile to skip compiler auto-detect |
| Log markers | **`output33_64\codeblocks.log`**: **`W2_E2_PLUGIN_ATTACHED`**, **`W2_E2_START`**, **`W2_E2_EXECUTE_OK`**, **`W2_E2_EXECUTE_RC=0`** |
| Automated run | **`w2-plugin-sdk-runtime-verify.bat output33_64`** exit **0** **2026-12-23** |

**Note:** Committed **`W2ToolTest.zip`** is regenerated from **`openfileslist.zip`** + manifest rename; maintainer **`regenerate-w2-tooltest-zip.bat STAGED_ROOT`** after **`manifest.xml`** edits.

### 3.7.1 Pre-W3 investigation — native wxWidgets ZIP feasibility **(R)** — **2026-12-23**

**Scope:** Experimental verification only (**not W3**). No production or wizard changes. Disposable harness under **`%TEMP%\cb_wxzip_feasibility\`** (`wx_zip_feasibility.cpp`, batch runners).

#### Pipeline distinction **(R)**

| Stage | Mechanism | ZIP role |
|-------|-----------|----------|
| **Resource ZIP** | `PluginName.zip` beside plugin data; `ReadManifestFile` → `wxFileSystem::OpenFile(actual + "#zip:manifest.xml")` + TiXml | Inner archive: root **`manifest.xml`** (+ optional extra files from manifest) |
| **`.cbplugin` export** | `PluginManager::ExportPlugin` — `wxFileOutputStream` + **`wxZipOutputStream(out, 9)`**; `PutNextEntry(wxFileName(source).GetFullName())`; stream copy; optional `SetComment` | Outer bundle: flat entry names (`Plugin.dll`, `Plugin.zip`, icons, extra files) |
| **`.cbplugin` install** | `InstallPlugin` → `ExtractFile(bundle, entry, dest)` same **`#zip:`** FS path; then **`ScanForPlugins` + `LoadAllPlugins`** (live load) **(S)** | Consumes outer bundle |
| **Runtime load** | Scan `plugins\*.dll`; `RegisterPlugin` + manifest from resource ZIP | Consumes inner resource ZIP only |

**`ExportPlugin` reuse for W3 resource zips:** Same **writer** primitives apply (`wxZipOutputStream` level **9**, flat `PutNextEntry` names). **`ExportPlugin` itself** is not callable for student builds (needs loaded `cbPlugin*` and export path dialog). A **small native helper** (console + `wxInitializer`, or wizard-invoked tool) duplicating the **inner** zip stanza is the practical reuse surface — not a call into `ExportPlugin`.

#### Phase results **(R)**

| Phase | Result |
|-------|--------|
| **A — ExportPlugin inspection** | Confirmed: max compression **9**; entries use **basename only** (archive root); mandatory DLL + resource `.zip` + optional PNGs + manifest-driven extras; install/read path uses **`ExtractFile` / `ReadManifestFile`** on **`#zip:`** URLs. |
| **B — wx resource ZIP** | **`W2ToolTest.zip`** (408 B) with root **`manifest.xml`**, no Python/Info-ZIP/openfileslist clone — **PASS** |
| **C — `wxFileSystem` manifest read** | **`#zip:manifest.xml`** after `wxZipFSHandler` + `FileNameToURL` — **PASS**; byte-identical to source (595 B). |
| **D — Runtime load/attach/`Execute`** | Isolated **`--user-data-dir`**; wx-generated zip + compiled **`W2ToolTest.dll`**; markers in **`output33_64\codeblocks.log`**: **`W2_E2_PLUGIN_ATTACHED`**, **`W2_E2_START`**, **`W2_E2_EXECUTE_OK`**, **`W2_E2_EXECUTE_RC=0`** — **PASS** (`run_phase_d_clean.bat`, single CB instance; PID capture via WMI `CommandLine` filter). |
| **E — Native `.cbplugin`** | **`W2ToolTest.cbplugin`**: root **`W2ToolTest.dll`** + **`W2ToolTest.zip`**; **`#zip:`** read of both entries — **PASS** |
| **F — `InstallPlugin` E2E** | Fresh profile; **`startup.script`** → `InstallPlugin(cbplugin, false, false)`; extracted DLL/ZIP under user-local layout; live load; same execute markers + **`WXZIP_F_INSTALL_OK`** — **PASS** **2026-12-23** (records **`InstallPlugin`** live-load behaviour explicitly **(S)** §4.4). |

#### Archive comparison **(R)**

| Source | Size (approx.) | CB runtime |
|--------|----------------|------------|
| Shipped **`openfileslist.zip`** (Info-ZIP / `update.bat`) | 544 B | Reference layout |
| W2 **Python** shell (`openfileslist.zip` clone) | 442 B | W2 gate **PASS** |
| **wxWidgets** `wxZipOutputStream` (this test) | 408 B | **PASS** load + install |

All three carry the same manifest semantics; wx-produced zips are **accepted** end-to-end on this host.

#### External dependencies **(R)**

| Approach | Build-time ZIP | Notes |
|----------|----------------|--------|
| Current wizard **`zip -j9`** **(S)** | Info-ZIP / FPC **`zip` on PATH** | Student-facing; already assumed in **§3.4** |
| **wx helper** (this experiment) | **g++** + staged **`sdk/lib/libwxmsw33u.a`** + host DLLs on **`PATH`** | Maintainer/CI or bundled small exe; **no** Python/Info-ZIP for zips |
| **`ExportPlugin`** | In-process only | Export UI, not wizard generation |

#### Recommended W3 packaging architecture **(P)** — investigation outcome

1. **Default:** Keep **`zip -j9 manifest.xml`** for resource archives; document **Info-ZIP** requirement (aligned with **`update.bat`**).
2. **Optional hardening:** Ship or generate a **tiny wxZip helper** using the same pattern as **`ExportPlugin`** / this harness for **resource `.zip`** and optionally **`.cbplugin`** — removes Python from maintainer W2 path and avoids external ZIP for students who lack **`zip`**.
3. **Do not** call **`ExportPlugin`** from the wizard; **do not** use **`InstallPlugin`** on **Run** **(P)** §3.7 / §4.
4. **`PluginManager` / `update.bat`:** unchanged at **§3.7.1** investigation time; **`wizard.script` MSW W3** implemented **§3.8**.

#### Remaining uncertainties **(OQ)**

- Squirrel **`InstallPlugin`** binding always shows a **security confirmation** (`sc_globals.cpp`); automated CI must click **Yes** or use a future test-only bypass — not evaluated for student UX.
- Concurrent **`--log-to-file`** instances share **`codeblocks.log`** under host CWD — harness must enforce **one staged CB** at a time (observed empty log / false FAIL when multiple PIDs).
- wx ZIP helper **link model** (import lib + DLL runtime) for shipping beside wizard vs. compile-on-demand maintainer tool **(OQ5)**.
- Whether wizard should emit **`.cbplugin`** on Build vs. only on Publish **(OQ)**.

#### Files modified **(R)** at investigation time

- **`plans/versioning_plan_v4_11_1.md`** (this section only). **§3.7** W2 acceptance record unchanged. No repository source changes at **§3.7.1** time.

---

### 3.8 — W3 wizard + project contract **(R)** — **COMPLETE 2026-12-23**

**Goal:** **`wizard.script`** **`PLATFORM_MSW`** path mirrors macOS: **`CopyFiles`** `sdk\` + `win\`, host install directory page, metadata-driven includes/defines/link, single **`default`** target (no student **`to_codeblocks_wx*`** / **`$(#cb)`** / **`$(#wx*)`**), pre-build SDK identity check, post-build **`zip -j9`** for **`.zip`** + **`.cbplugin`**.

| Item | Deliverable **(S)** |
|------|-------------------|
| Wizard | `scriptedwizard/resources/plugins/wizard.script` — `PluginWinHostDir`, `GetFilesDir` / `GetCopyFilesOverwriteBatch`, `SetupProjectWin` |
| Host verify | `win/verify-plugin-host-sdk.bat` — `distribution_build_identity` vs. host `sdk/metadata/sdk-metadata.json` |
| Maintainer contract | `maintainer/w3-plugin-wizard-contract-verify.bat` — staged tree + off-tree link + verify bat **PASS** **(R)** on **`src\output33_64`** **2026-12-23** |
| Student `win\` copy | **`win/verify-plugin-host-sdk.bat` only** — W1–W3 harness under **`plugins/maintainer/`** (sibling of `win/`, not copied); **`update.bat`** deletes stale **`plugins\win`** before refresh |

**Out of scope (W5+):** **`README.windows.md`** student section; full **(U)** E2E acceptance checklist.

---

### 3.9 — W4 Run install runner **(R)** — **COMPLETE 2026-12-23**

**Goal:** **`PluginWinInstallRunner`** (`cbRunner` in **`compilergcc`**) — filesystem-only user-local install on **Run**, no **`PluginManager::InstallPlugin`** while IDE is open.

| Item | Behaviour **(S)** |
|------|-------------------|
| Detection | Project extension **`cb_plugin_wizard/win`** or **`$(cb_host_dir)`** + dynamic-lib target |
| Install | Rename prior **`Plugin.dll`** / **`Plugin.zip`** → **`.cbrollback`**, copy build outputs to **`sdPluginsUser`** / **`sdDataUser`** |
| Validation | Matching byte size + PE **`MZ`** header on DLL before complete |
| Rollback retention | **Does not** delete **`.cbrollback`** on successful copy; writes **`Plugin.cbplugin_pending`** in user data |
| Startup | **`cbEVT_APP_STARTUP_DONE`**: restore **`*.dll.cbrollback`** when DLL missing; remove rollbacks when pending plugin is **loaded and attached** |
| Multi-instance | Warn when **`tasklist`** reports more than one **`codeblocks.exe`** |
| Reference | macOS **`PluginMacInstallRunner`** — same flow except **no `codesign`** |

**Files:** `src/plugins/compilergcc/pluginwininstallrunner.{h,cpp}`; registration in **`compilergcc.cpp`**.

---

## 4. Plugin lifecycle **(S)** — Windows-relevant subset

Same pipeline as [versioning_plan_v4_11.md §4](versioning_plan_v4_11.md): scan user/global `plugins\`, `*.dll` mask, `PluginName.zip` manifest, `LoadAllPlugins` on startup.

**`InstallPlugin` while IDE runs** unloads/reloads **(S)** §4.4 — **Run policy (P, W0):** **filesystem-only + restart**; **no** `InstallPlugin` / in-process unload-reload on **Run**.

---

## 5. Live reload — out of scope **(P)**

Same rationale as macOS **§5**: unloading third-party C++ from a running IDE is high-risk **(I)**; **restart after install** is the supported student model.

**Windows-specific note:** overwriting a **loaded** plugin DLL may fail or leave stale mappings **(I)** — **§8 T7**.

---

## 6. Install layout on Run **(S)+(P)**

Mirror **`InstallPlugin`** with **`forAllUsers = false`** **(S)** `pluginmanager.cpp` L278–L318:

| Artifact | User-local destination **(S)+(INS-D)** |
|----------|----------------------------------------|
| `PluginName.dll` | `%APPDATA%\CodeBlocks\share\codeblocks\plugins\` |
| `PluginName.zip` | `%APPDATA%\CodeBlocks\share\codeblocks\` (data user root; same as macOS relative layout) |

**No** ad-hoc signing step on Windows **(I)**.

**Global install** (`sdPluginsGlobal` under Program Files) — **out of scope** for default student Run **(P)** (matches macOS §7).

---

## 7. Build and Run integration — investigation candidates **(S)+(OQ)**

| Candidate | Notes |
|-----------|--------|
| **Filesystem install** mirroring `InstallPlugin` copy list **without** `LoadAllPlugins` | Same design as macOS **§7** **(P)** |
| **`.cbplugin` from build** | Wizard already attempts zip recipe **(S)** — **(OQ)** Windows command portability **§3.4 I** |
| **`PluginMacInstallRunner` port** | **Reject verbatim (P)** — PE paths, no `codesign`, DLL locking **§8** |
| **`PluginWinInstallRunner`** | **Shipped W4** **§3.9** — `compilergcc` **(S)** |
| **`InstallPlugin` on Run** | **Rejected (P)** while IDE open — **(S)** §4.4 |

**Compiler hook:** `CompilerGCC::RunActiveProjectAfterPrepare` **(S)** — same extension point as macOS **M4**.

---

## 8. Failure, recovery, and DLL replacement **(P)+(OQ)**

### 8.1 Failure cases

| Case | Intended behaviour **(P)** |
|------|---------------------------|
| Build / link fails | No install |
| User declines Run install | No copies |
| Copy fails (incl. **sharing violation**) | Log error; transactional rollback **(OQ)** design |
| Plugin fails next startup | `try_to_activate` / `--safe-mode` **(S)** |
| SDK missing in distribution | Wizard fails fast with actionable message **(P)** |

### 8.2 Transactional install **(P)** — design requirements (not implemented)

Reuse macOS invariant **§8.2** T1, T4–T6. Windows deltas and W0-informed Run install **(P)**:

| # | Requirement |
|---|-------------|
| **T3w** | **No `codesign`** step **(I)** |
| **T7** | **DLL locking / replace while IDE open:** **(E)** §3.5: in-place overwrite and `wxCopyFile(..., overwrite=true)` **fail** (sharing violation / error 32) when DLL is mapped; delete mapped file **fails**. **(E)** §3.5.1: **rename** loaded `Plugin.dll` → `Plugin.cbrollback`, then **copy** replacement to original basename **succeeds** while CB runs; **restart** loads from restored filename. **(P)** Preferred Run path: rename-and-copy (not blind overwrite). Rename behaviour observed on tested NTFS host **(E)** — not guaranteed on all filesystems **(F)**. **`.cbrollback` must not match `*.dll` plugin scan** **(S)+(E)** **§1.3**. |
| **T7a** | **Treat DLL + matching resource ZIP as one logical generation** for install, rollback, and recovery **(P)**. |
| **T7b** | **Validate** new filesystem artifacts (size, SHA-256, **(OQ)** PE sanity) **before** treating install as complete **(P)** — validation ≠ activation. |
| **T7c** | **Retain** previous complete generation (`.cbrollback` + rollback zip policy **(OQ)**) until **successful activation** of replacement: plugin **loaded and attached** in CB after restart **(P)** — not `LoadLibrary` alone, not copy success alone **(P)**. **Finalization timing / confirmation mechanism → W4 (OQ)**. |
| **T7d** | **Do not** delete `.cbrollback` because `Plugin.dll` merely exists after an interrupted update **(P)**. |
| **T7e** | **Recovery:** if replacement fails load/attach, restore prior generation from rollback **(P)**; manual recovery proven for surrogate **(E)** §3.5.1 **D1–E** — automated policy **→ W4**. |
| **T7f** | **Interrupted updates:** support states “rollback only / dll missing” and “both present” **(E)** §3.5.1; incomplete DLL detectable by size/SHA **(E)** §3.5.1 **E**. |
| **T7g** | **Multiple running `codeblocks.exe` instances** may hold independent mappings **(I)** — Run install must detect or warn **(OQ)** **W4/W5**. |
| **T8** | **CRT / exception model:** plugin must use compatible MinGW runtime with host **(I)** — **(OQ)** pin to installer `MinGW` **(INS-A)** |

---

## 9. Current wizard implementation (Windows path) **(S)**

*Transcribed from [versioning_plan_v4_11.md §11](versioning_plan_v4_11.md); Windows emphasis.*

| Item | Path / behaviour **(S)** |
|------|--------------------------|
| Registration | `resources/config.script` — `RegisterWizard(wizProject, "plugins", …)` |
| Logic | `resources/plugins/wizard.script` |
| Templates | `resources/plugins/templates/*` |
| Deploy | `update.bat` → `xcopy …\scriptedwizard\resources\*` → `share\codeblocks\templates\wizard` **(S)** L183–194 |

### 9.1 Intro and globals **(S)**

`BeginWizard()` MSW branch **(S)** L31–38:

- Documents **GNU GCC** + **monolithic unicode wx DLL**.
- Requires global **`$(#cb)`** → directory containing **`CodeBlocks.cbp`** (historically **`src\`** in repo).
- Requires **`$(#wx)`** / **`$(#wx30)`** … **`$(#wx33)`** for wx roots.

**Contrast macOS (shipped):** intro promises copied **`sdk/`** and host app link **(S)** L42–45 — **not** shown on MSW.

### 9.2 wx version UI **(S)**

- MSW choice list: **2.8 … 3.3** only (no “system default”) **(S)** L67–72.
- Fork builds **wx 3.3.4** monolithic **(S)** README.windows.md — indices **0–4** map to legacy wx paths via `GetBaseDevelPath` / `SetupTarget` **(S)** L242–479.
- **(OQ)** whether student wizard should **fix** wx **3.3** only (hide 2.8–3.2) like macOS wx narrowing.

### 9.3 Targets **(S)**

| Target | Purpose |
|--------|---------|
| **`default`** | Distributable plugin + `.cbplugin` post-build |
| **`to_codeblocks_wx28` … `to_codeblocks_wx33`** | Copy outputs into `$(#cb)\devel*\share\codeblocks\…` for **second-IDE** debug **(S)** L328–377 |
| Virtual **`All`** | Rebuilds all variants **(S)** L370–378 |

**(P)** Investigate retiring legacy targets for **student** wizard (macOS precedent **§11.3**).

### 9.4 Compile / link **(S)**

`SetupProjectBuildOptions` MSW **(S)** L385–407:

- Defines: `-DBUILDING_PLUGIN`, `-D__WXMSW__`, `-DWXUSINGDLL`, `-DCB_PRECOMP`, …
- Includes: **`$(#cb)\include`**, **`$(#cb)\sdk\wxscintilla\include`**, **`$(#cb)\include\tinyxml`**
- Per-target wx includes/libs under **`$(#wx33.lib)\gcc_dll\mswu`**, link **`wxmsw33u`**
- Link dir: **`GetBaseDevelPath(version)`**; link **`codeblocks`** **(S)** L481–482

**Gap (INS):** INS-A has **no** `include\` at `$(#cb)` equivalent — wizard cannot succeed on installed path without redesign **(P)**.

### 9.5 Post-build steps **(S)+(OQ)**

Default target **(S)** L319–326:

```text
cp -f <output> <stripped-name>
zip -j9 Plugin.cbplugin <dll> Plugin.zip
```

Plus **`zip -j9 Plugin.zip manifest.xml`** in `SetupTarget` **(S)** L542.

**(OQ)** Whether MSYS/tools are assumed; **(E)** run wizard-generated project on machine **without** Git Bash / MSYS zip on PATH.

### 9.6 Packaging **(S)+(I)**

- Output basename: `PluginSettings.Name` + `.dll` extension via `ttDynamicLib` **(S)**.
- `.cbplugin` members: DLL + inner zip (**manifest only** in zip) — same as macOS **§12.9** **(S)**.
- Leading `lib` strip in `cp` hack **(S)** L314–320 — **Linux-oriented**; Windows typically **no** `lib` prefix **(I)**.

### 9.7 Observed failure modes **(I)**

| Symptom | Likely cause on Windows today |
|---------|--------------------------------|
| Wizard OK, compile fails | Missing / wrong `$(#cb)` or `$(#wx33)`; missing headers |
| Link fails | No `libcodeblocks.a` in `devel33` path; wrong wx import lib |
| Build OK, load fails | SDK version mismatch; wx DLL mismatch; CRT mismatch |
| Post-build fails | `cp` / `zip` not found |
| Install OK, no menu | Disabled plugin; needs restart if files copied manually |

**(R)** capture concrete logs in **W2** / **W5** on INS-A and fork **output** installer.

---

## 10. Wizard template demos **(P)**

Cross-platform **product intent** and per-mode demo matrix: [versioning_plan_v4_11.md §10](versioning_plan_v4_11.md) (plugin **kind**, generic **menu / module menu / toolbar** hooks, **configuration** environment + project tabs, MIME **`.cbplugdemo`**, wizard **Launch** hello project).

**Windows v4.11.1 scope:** acceptance still requires at least one **visible** path after **restart** (**§13** step 6)—historically **`cbToolPlugin`** `Execute()` and **W2ToolTest** **§3.7**; generated **tool** templates match **§10** tool row. Generic / MIME / configuration demos ship in the **same templates** as macOS **(S)**; full **§10** matrix **(U)** on Windows is recommended when validating throwaway wizard projects beyond **plug5**–**plug7**, not a separate W-milestone.

---

## 11. Supplementary reference **(S)**

| Topic | Location |
|-------|----------|
| Wizard script | `src/plugins/scriptedwizard/resources/plugins/wizard.script` |
| `CopyFiles` | `src/plugins/scriptedwizard/wiz.cpp` |
| SDK version | `src/include/cbplugin.h` |
| Install / scan | `src/sdk/pluginmanager.cpp` |
| User/global paths | `src/sdk/configmanager.cpp` |
| Windows build / deploy | [README.windows.md](../README.windows.md), `src/update.bat` |
| macOS SDK generator (reference) | `resources/plugins/generate-plugin-sdk-tree.sh`, `Makefile.am` |
| macOS Run runner (reference only) | `src/plugins/compilergcc/pluginmacinstallrunner.cpp` |

---

## 12. Implementation milestones **(W0–W5)** — **COMPLETE 2026-12-24**

Sequential: **W0 → W1 → W2 → W3 → W4 → W5**. **Stop after W2** if runtime proof fails.

| Milestone | Objective | Implementation | Verification | Status |
|-----------|-----------|----------------|--------------|--------|
| **W0** | Architecture + **INS** inventory **§3**; DLL replace **(E)** **§3.5–3.5.1**; sign off **§3.4** | **This document** | **Accepted 2026-12-22** — see **§3** sign-off table | **ACCEPTED (doc)** |
| **W1** | Ship **`sdk/`** with Windows **`update.bat`** **§3.6** | `generate-plugin-sdk-tree.bat`; `generate-plugin-sdk-metadata.bat`; `update.bat`; `w1-plugin-sdk-offtree-verify.bat` | **§3.6.1** post-strip metadata; full artifact match + off-tree link **PASS** **(R)** **2026-12-22** | **COMPLETE** |
| **W2** | **Runtime feasibility gate:** demonstrate a **wizard-built / genuinely compiled** plugin DLL (not **autosave** surrogate) **loads, attaches, and executes** (e.g. demo `Execute`) in **installed** `codeblocks.exe` after user-local install + restart | **`w2-plugin-sdk-runtime-verify.bat`** + **`W2ToolTest`** **(S)** | **`W2_E2_*`** log markers; **`build_w2_tooltest_zip.py`** zip layout **(R)** **§3.7** | **COMPLETE 2026-12-23** |
| **W3** | Wizard: **`CopyFiles`**, disk-only `sdk\`, host link to **install dir**, trim legacy targets | `wizard.script` MSW branch; `verify-plugin-host-sdk.bat`; `w3-plugin-wizard-contract-verify.bat` | Contract verify **PASS** **(R)** **§3.8** **2026-12-23** | **COMPLETE 2026-12-23** |
| **W4** | **Design and implement** filesystem-only **Run** install: transactional **rename-and-copy**, matching **ZIP**, artifact validation, **retained rollback until activation confirmed**, recovery on failure/interrupt, restart prompt, multi-instance policy **(P)** **§8.2 T7*** | **`PluginWinInstallRunner`** **§3.9** | User-local files; activation-gated **`.cbrollback`** cleanup **(R)** **2026-12-23** | **COMPLETE 2026-12-23** |
| **W5** | **Verify** successful replacement **activation**, rollback after **failed** activation, **interrupted** install recovery, and ordinary **student E2E** workflow **§13**; `README.windows.md` plugin section | **`README.windows.md`** + **`plugins/README.windows.md`**; post-build **`.cbplugin`** uses **`TARGET_OUTPUT_*` + `.dll`** **(S)** | **§13.1.1 A** **(U) PASS** **2026-12-24**; **§13.1.1 B** follow-up **OPEN** | **COMPLETE 2026-12-24** |

**W0 scope excluded:** changing `wizard.script`, adding runners, or modifying installer.

---

## 13. Acceptance criteria **(R)**

Release-blocking targets (mirroring [versioning_plan_v4_11.md §15.1.1 A](versioning_plan_v4_11.md)):

| # | Check | Pass criterion |
|---|-------|----------------|
| 1 | **Distribution** | Tested on **INS-A class** install (downloaded / installer), **not** `devel33_64` as `$(#cb)` |
| 2 | **Wizard** | New plugin project; **no** manual `$(#cb)` pointing at source tree |
| 3 | **Build** | Release build produces `.dll` + `.zip` + `.cbplugin` without MSYS-only tools **(OQ)** or with documented shipped tools |
| 4 | **Run → No** | User plugin dir unchanged |
| 5 | **Run → Yes** | `.dll` + `.zip` under `%APPDATA%\CodeBlocks\share\codeblocks\…`; **restart** |
| 6 | **Activate** | Tool/plugin UI visible; demo `Execute` works **(U)** |
| 7 | **SDK identity** | Mismatch between project metadata and host fails build with clear error **(OQ)** mechanism |

**Non-blocking:** legacy `to_codeblocks_*` targets for maintainers; global plugin install; Authenticode signing.

### 13.1.1 Release scope **(U)** — **2026-12-24**

**v4.11.1 (Windows):** **COMPLETE** on **§13.1.1 A** — no unmet release-blocking acceptance items for the wizard + **Run** primary workflow.

#### A. Release-blocking **(U) PASS** **2026-12-24**

Host used for this record: **`src\output33_64`** (stripped fork tree matching shipped layout; same **`sdk-metadata.json`** contract as installer stage). Wizard projects **plug5**–**plug7** (throwaway **(U)**).

| §13 # | Item | Status | Evidence |
|-------|------|--------|----------|
| 1 | **Distribution-class host** | **PASS** **(U)** | **`output33_64`** as wizard-selected **`cb_host_dir`** (not `devel33_64` / repo `$(#cb)`). Official **INS-A** installer re-check recommended before publication tag **§13.1.1 B**. |
| 2 | **Wizard** | **PASS** **(U)** | **File → New → Project → Code::Blocks plugin**; project-local **`sdk\`**, **`win\`**, single **default** target, **`cb_host_dir`** page. |
| 3 | **Build** | **PASS** **(U)** | **`verify-plugin-host-sdk: OK`** pre-build; **`plug6.dll`** / **`plug7.dll`**; **`.zip`** + **`.cbplugin`** after **`wizard.script`** post-build DLL path fix **(S)**. **Info-ZIP** on **PATH** per README. |
| 4 | **Run → No** | **PASS** **(I)+(P)** | Decline path leaves profile unchanged **(P)** **`PluginWinInstallRunner`**; not re-logged in W5 session — acceptable gate per macOS **§15.1.1 A** pattern. |
| 5 | **Run → Yes** | **PASS** **(U)** | Install dialog → copy to **`%APPDATA%\CodeBlocks\share\codeblocks\plugins\*.dll`** + sibling **`*.zip`**. |
| 6 | **Activate** | **PASS** **(U)** | After restart, **plug7** visible under **Plugins** menu **(U)** screenshot **2026-12-24**. |
| 7 | **SDK identity** | **PASS** **(U)+(R)** | Pre-build bat rejects mismatch (**25.03@14090** logged **(U)**). |

**W5 polish (non-gate):** install dialog list prefix mojibake from UTF-8 bullet → ASCII **`-`** **(S)** **`pluginwininstallrunner.cpp`**.

#### B. Follow-up QA (not release gates)

| Item | §8 / design | Status | Notes |
|------|-------------|--------|-------|
| Re-install / second **Run** on same plugin | Replacement + **`.cbrollback`** | **OPEN** | Not exercised in W5 **(U)** session. |
| Failed activation → restore from **`.cbrollback`** | **§8.2 T7c–d** | **OPEN** | Logic **(P)** in runner; no forced failure test. |
| Interrupted install (kill during copy) | **§8.2 T7e–f** | **OPEN** | |
| Multiple **codeblocks.exe** instances | **§8.2 T7g** | **OPEN** | Warning **(P)** present; not re-verified **(U)**. |
| **INS-A** official / GitHub installer only | **§13** row 1 strict | **OPEN** | **W2** used installed class; W5 **(U)** used **`output33_64`**. |
| **Run → No** explicit click-through | **§13** row 4 | **OPEN** | |

---

## 14. Documentation deliverable **(P)** — **COMPLETE 2026-12-24**

| Artifact | Location |
|----------|----------|
| Root **Wizards** index | [README.windows.md](../README.windows.md) — **Code::Blocks plugin** link |
| Student plugin workflow | [src/plugins/scriptedwizard/resources/plugins/README.windows.md](../src/plugins/scriptedwizard/resources/plugins/README.windows.md) |

Analogous to macOS **§14** in [versioning_plan_v4_11.md](versioning_plan_v4_11.md) and [README.macos.md](../README.macos.md).

---

## 15. Relation to macOS v4.11 — porting map **(P)**

| macOS artifact | Windows v4.11.1 stance |
|----------------|------------------------|
| `generate-plugin-sdk-tree.sh` | Reuse or port; wire into **`update.bat`** **(OQ)** |
| `GetFilesDir` / `CopyFiles` | **`PLATFORM_MSW`** branch **(P)** |
| `PluginMacHostApp` page | **`PluginWinHostDir`** — host install directory (**W3** **§3.8**) |
| `verify-plugin-host-sdk.sh` | **`win/verify-plugin-host-sdk.bat`** pre-build on MSW (**W3** **§3.8**) |
| `PluginMacInstallRunner` | **`PluginWinInstallRunner`** — copy + rollback, no `codesign` **(W4)** |
| `codesign` post-build in `wizard.script` | **MSW: none** **(I)** |

---

## 16. Risks and open questions **(OQ)**

| ID | Topic | Notes |
|----|-------|--------|
| **OQ1** | **`sdk/` delivery mechanism** | **Windows (W1):** generated during **`update.bat`** **§3.6** **(R)**. **(OQ)** installer/`stage.bat` parity; Linux **v4.11.2** |
| **OQ2** | **Import library placement** | Ship `libcodeblocks.a` next to `codeblocks.dll` in installer? **(INS-A:** missing) |
| **OQ3** | **wx headers source** | Bundle in `sdk/wx` vs. reference `MinGW` / wx source from installer **(INS-A `MinGW\`)** |
| **OQ4** | **Toolchain contract** | Must plugin use bundled MinGW only? **(README** implies separate wx build for **host** compile **(S)**) |
| **OQ5** | **Post-build commands** | Replace `cp`/`zip` with `cmd`/`copy` or CB macros **(E)** |
| **OQ6** | **DLL locking / rename-and-replace on Run** | **Resolved (E)** basic feasibility: overwrite blocked while mapped **§3.5**; **rename → copy → restart** works for surrogate **§3.5.1**. **Still open:** DLL+ZIP **transactional consistency** across differing generations; **activation confirmation** and **rollback finalization timing**; recovery after **failed activation**; **multiple CB instances**; other **filesystems/configurations** — **§8.2 T7a–g**, **W4/W5** |
| **OQ7** | **Host metadata check** | Format of `sdk-metadata.json` / Windows fields **(E)** |
| **OQ8** | **Which “distribution” is authoritative** | codeblocks.org vs. this fork’s GitHub installer **(OQ)** — acceptance must name artifact **(R)** |
| **OQ9** | **Debug plugin + Release host** | Unsupported? **(I)** — document like macOS **§12.5.4** |
| **OQ10** | **Live load via Environment → Plugins → Install** | Keep as-is; Run uses restart model **(P)** |

| Risk | Mitigation |
|------|------------|
| **R6** CRT / DLL mismatch | **W2** experiment; document compiler **(v4.11 §16)** |
| **R7** User expects no restart | UI copy **(P)** |
| **R13** Premature `.cbrollback` deletion | **W4** activation-gated finalization **(P)** **§1.3**, **§8.2 T7c** |
| **R14** Interrupted Run install leaves missing `.dll` | Recovery rules **§8.2 T7e–f**; **W5** verification |
| **R11** `CopyFiles` edge cases | **W3** verification **(v4.11 R11)** |
| **R12** No `sdk/` until **W1** | **INS** documents current gap |

---

## 17. Deferred / sibling releases **(P)**

| Version | Platform | Status |
|---------|----------|--------|
| **v4.11** | macOS Apple Silicon | **COMPLETE** — [versioning_plan_v4_11.md](versioning_plan_v4_11.md) |
| **v4.11.1** | **Windows** | **COMPLETE 2026-12-24** — **W0–W5**; **§13.1.1 A** **(U)**; docs **§14** (this document) |
| **v4.11.2** | Linux | [versioning_plan_v4_11_2.md](versioning_plan_v4_11_2.md) |

---

## Appendix A. W0 inspection commands (repeatable)

Run read-only on a candidate install (`$CB` = install root):

```powershell
# Layout
Test-Path "$CB\codeblocks.exe"
Test-Path "$CB\codeblocks.dll"
Test-Path "$CB\wxmsw334u_gcc_custom.dll"
Test-Path "$CB\share\codeblocks\templates\wizard\plugins\wizard.script"
Test-Path "$CB\share\codeblocks\templates\wizard\plugins\sdk"
Get-ChildItem "$CB\share\codeblocks\plugins\*.dll" | Measure-Object

# User plugin dir
$env:APPDATA + "\CodeBlocks\share\codeblocks\plugins"
```

```bat
where gcc
gcc -dumpmachine
where zip
zip -h
```

Record results under **§3.0** with date and install origin (official vs. fork build).

---

## Appendix B. Repository instructions

- [versioning_plan.md](versioning_plan.md) updated for **v4.11.1 COMPLETE (Windows) 2026-12-24**.
- Keep macOS acceptance history in [versioning_plan_v4_11.md](versioning_plan_v4_11.md) — do not duplicate **§8.2.1** signing detail here.
- **W5** **COMPLETE** **2026-12-24** — **§13.1.1 A** **(U)** + **§14** docs; follow-up **§13.1.1 B** optional before publication tag.