# Code::Blocks v4.11 — Plugin project wizard (Apple Silicon)

**Status: PLAN REVISED — live in-process plugin development central (2026-12-18). M0 signing/dyld retained. Implementation not started. M1 blocked until M0 accepted; wizard milestones blocked until load/reload architecture accepted.**

**Guiding question:** what is the smallest reliable change that lets a **student with only an installed Code::Blocks DMG** use **File → New → Project → Code::Blocks plugin** to **edit → build → Run** in the **same IDE session**, loading the plugin **directly from the project output directory** (with unload/reload on each Run), using an **in-app SDK** and **`@rpath` linkage to the host app** — without source tree, without `_cb_install`, and without copying into `CodeBlocks.app` or the user `plugins/` folder for development?

**Platform scope (implementation):** Primary acceptance on **Apple Silicon macOS**. Windows and Linux wizard paths must remain functional; macOS-specific logic must be gated (`PLATFORM_MAC` / `PLATFORM == PLATFORM_MSW` patterns used elsewhere).

**Evidence tags:** **(S)** repository source; **(I)** technical inference; **(INS)** inspection of installed artifact (read-only `codesign`/`otool`, 2026-12-18); **(R)** requires runtime milestone verification; **(E)** smallest experiment before locking; **(U)** user-reported.

**M0 constraint:** Prerequisite **M0** locks signing, library validation policy, dyld resolution, and SDK delivery. **Do not start M1 until M0 is accepted.** No experimental plugin loading was performed while authoring this plan **(authorized after M0 accept; product proof is §15 / M6)**.

**No implementation in this document.** No changes to the installed `CodeBlocks.app`, no experimental plugin execution as part of authoring this plan.

---

## 1. Executive summary

Code::Blocks plugins are **in-process modules** loaded with `wxDynamicLibrary` / dyld inside the **already running** host. Besides C++ ABI and SDK **2.26.0**, macOS adds **code signing**, optional **Hardened Runtime library validation**, and **install-name / `@rpath` resolution** — independent of whether `PluginManager` accepts a `.cbplugin`.

The existing wizard investigation (§11–§12) remains valid for templates and `.cbplugin` packaging. v4.11 now centers on **live in-process development**; **M0** (signing/dyld/SDK) plus **§4–§7** (lifecycle, reload, Run) are prerequisites.

### 1.1 Central requirement **(P)**

**Run / Build+Run** must **load or replace** the plugin **inside the running IDE** from the **project build output**, without restart, without modifying **`CodeBlocks.app`**, and **without** using the normal **user `plugins/`** directory for the dev loop.

### 1.2 Architectural decisions **(P)**

| Topic | Recommendation |
|-------|------------------|
| **Run integration** | **`cbRunner`** via `RunnerManager` in `CompilerGCC::RunActiveProjectAfterPrepare` (`compilergcc.cpp` L2400–L2504) **(S)** — **not** `HostApplication` / second IDE (`plugins/wizard.script` L421–L466). |
| **PluginManager** | New **development load/unload/reload** from absolute dylib path; resolve **manifest zip** beside dylib **(S)** (`ReadManifestFile` L787 uses `LocateDataFile` only today). |
| **SDK** | **(B)** in-app plugin SDK; link **`@rpath` / `Frameworks`** **(INS)**; **`_cb_install` not** student path **(P)**. |
| **Signing** | §3 M0; per-rebuild **ad-hoc sign** plugin **(P)**; future host **`disable-library-validation`** **(I)**. |
| **Hot replacement** | **Unproven** **(R)** — see §5; do **not** claim until **§15** acceptance passes. |

### 1.3 Milestone gate

```text
M0 accept → M1 SDK in app → M2 dev load/reload → M3 Runner → M4 build/sign order → M5 wizard → M6 E2E → M7 regression
```

**Final acceptance:** distributed **`CodeBlocks.app`**; plugin loaded from **project output**; dev loop **without** user `plugins/` install.

---

## 2. Revised educational workflow **(P)**

| Step | User action | System behaviour |
|------|-------------|------------------|
| 1 | Open Code::Blocks (installed DMG) | Normal startup; **no** source tree required |
| 2 | **File → New → Project → Code::Blocks plugin** | Wizard uses **in-app SDK** paths **(P)** |
| 3 | Edit plugin source | Project lives in a **writable directory of the student’s choice** |
| 4 | **Build** | Compiler produces dylib (+ manifest zip beside it **(P)**) under `bin/<Target>/` |
| 5 | **Run** | **`PluginDevRunner`** loads dylib from **that output path** into **this** process **(P)** |
| 6 | Invoke tool/menu action | Visible capability (e.g. version 1 message) |
| 7 | Edit source again | — |
| 8 | **Build and Run** | Prior dev plugin **unloaded**; new dylib **loaded** **(R)**; **no** IDE restart |
| 9 | Invoke action again | New behaviour (e.g. version 2); v1 must not run **(R)** |
| 10+ | Repeat 7–9 | No duplicate menus/callbacks **(R)** |

**Explicitly out of scope for the dev loop:** copying into `CodeBlocks.app`, installing into user `plugins/` solely to test, rebuilding the IDE, spawning a second Code::Blocks via `HostApplication` **(S)**.

**Optional out of band:** build **`.cbplugin`** and **Install** for sharing — **§M8**, not required for classroom iteration.

**Persistence policy (P):** development loads are **session-/project-scoped**; they are **not** discovered from `plugins/` on the next launch unless the student **installs** **(S)** (`main.cpp` L1502–L1510 startup scan is directory-based only).

---

## 3. M0 — Signing, library validation, and dyld architecture

### M0.1 — Current signing configuration **(INS)+(S)**

**Artifact inspected:** `/Applications/CodeBlocks.app` on Apple Silicon **(INS 2026-12-18)**. **Repository:** `make_cb_app_bundle.sh` **(S)**.

| Item | Finding | Source |
|------|---------|--------|
| **Identity** | **Ad-hoc** (`Signature=adhoc`, `TeamIdentifier=not set`) | **(INS)** `codesign -dvvv CodeBlocks.app` |
| **Bundle ID** | `org.codeblocks.app` | **(INS)** |
| **Hardened Runtime** | **Not enabled** on main executable: `CodeDirectory flags=0x2(adhoc)` only (no `runtime` flag in verbose output) | **(INS)** |
| **App entitlements** | **None** on `Contents/MacOS/codeblocks` (empty entitlements plist) | **(INS)** `codesign -d --entitlements -` |
| **Nested GDB** | Ad-hoc signed; entitlement **`com.apple.security.cs.debugger`** = true | **(INS)** + `osx/gdb.entitlements` **(S)** |
| **Bundled plugin dylibs** | Ad-hoc, **`linker-signed`** (`flags=0x20002(adhoc,linker-signed)`) | **(INS)** e.g. `libAstyle.dylib` |
| **`Frameworks/libcodeblocks.0.dylib`** | Ad-hoc signed | **(INS)** |
| **Packaging script** | `codesign --force --deep --sign - "$APP"`; GDB re-signed with entitlements in `normal` mode | **(S)** `make_cb_app_bundle.sh` L461–504 |
| **Notarization** | **Not performed** (`README.macos.md`) | **(S)** |
| **Gatekeeper (`spctl`)** | `spctl -a -vv` → **rejected** for host and bundled plugin dylib (expected for unsigned/ad-hoc distribution) | **(INS)** |

**Independently signed code / ad-hoc plugins:** With **Hardened Runtime off**, macOS is **more permissive** than a future notarized host **(I)**. **Whether a user-local ad-hoc plugin actually loads into today’s ad-hoc app** is **not established** by inspection alone **(E: M1)** — do **not** infer success from self-signing of the host alone.

**If release artifact unavailable** (other machines), run the same read-only profile:

```bash
APP=/Applications/CodeBlocks.app
codesign -dvvv "$APP"
codesign -d --entitlements - "$APP/Contents/MacOS/codeblocks"
codesign -d --verbose=4 "$APP/Contents/MacOS/codeblocks"   # note CodeDirectory flags
codesign -d --entitlements - "$APP/Contents/Resources/debugger/bin/gdb"
otool -L "$APP/Contents/MacOS/codeblocks"
otool -l "$APP/Contents/MacOS/codeblocks" | rg -A2 LC_RPATH
otool -L "$APP/Contents/Resources/share/codeblocks/plugins/"*.dylib | head -40
otool -l "$APP/Contents/Resources/share/codeblocks/plugins/"*.dylib | rg -A2 'LC_RPATH|LC_ID_DYLIB'
spctl -a -vv -t execute "$APP/Contents/MacOS/codeblocks"
```

### M0.2 — Future Developer ID + notarized distribution **(I)**

Notarization does **not** inherently forbid plugins; **Hardened Runtime + library validation** does forbid loading **unsigned** or **different-Team-ID** dependency dylibs unless the **main executable** holds an exception entitlement.

| Question | Assessment |
|----------|------------|
| Need **`com.apple.security.cs.disable-library-validation`**? | **Likely yes** **(I)** if plugins are **ad-hoc** or **third-party Developer ID** while host is **maintainer Developer ID**. Same entitlement pattern as many extensible native apps. |
| Belongs on **host**? | **Yes** — on **`CodeBlocks.app` main executable** (or app-wide) signing entitlements used at **notarization** time **(P)**. **Not** on each plugin. |
| Security implication | Disables **library validation** for the process: malicious dylibs could be loaded if the user installs a hostile plugin **(I)**. Mitigations: user-local install only with explicit user action, disable broken plugins (`try_to_activate`), `--safe-mode`, education — **not** process isolation. |
| Modify entitlements during M0? | **No** — document only. Future release pipeline change in a **dedicated packaging milestone** (could be pre-v4.11-ship or v4.11b) **(P)**. |

**Separate from plugins:** GDB will still need **`com.apple.security.cs.debugger`** on the nested `gdb` binary (`code_signing.md` **(S)**).

### M0.3 — Plugin signing policy **(P)**

| Configuration | Codesign validity | HR library validation (future host) | Gatekeeper on plugin file | PluginManager | ABI |
|---------------|-------------------|--------------------------------------|-----------------------------|---------------|-----|
| **Unsigned** `.dylib` | N/A | **Fails** if host has HR and no disable-library-validation **(I)** | Often N/A (loaded via host) | Accepts if dyld loads **(S)** | Must match |
| **Ad-hoc signed** (`codesign -s -`) | Valid locally | Same as unsigned unless host entitlement **(I)** | N/A in-process | Same | Must match |
| **Developer ID (independent team)** | Valid | Needs host **disable-library-validation** or same team **(I)** | Notarized plugin **not** required for load into host **(I)** | Same | Must match |
| **Same Team ID as host** | Valid | **Works** with HR **(I)** | Easiest for Apple | Same | Must match — **exclude** (students lack team) |

**Practical policy:**

- **Local / education:** build Release plugin → **`codesign --force --sign -`** on the `.dylib` → pack `.cbplugin` → user install. Document in README/wizard post-build **(M4/M5)**.
- **Do not** require maintainer signing identity or re-signing `CodeBlocks.app`.

### M0.4 — Dynamic library resolution **(INS)+(S)+(I)**

**Distributed host** (`CodeBlocks.app`) **(INS):**

| Binary | Key load commands |
|--------|-------------------|
| `MacOS/codeblocks` | `LC_RPATH` → `@executable_path/../Frameworks`; deps `@rpath/libcodeblocks.0.dylib`, `@rpath/libwx_*-3.2.dylib` |
| `Frameworks/libcodeblocks.0.dylib` | `LC_ID_DYLIB` → `@rpath/libcodeblocks.0.dylib`; pulls wx via `@rpath` |
| Bundled `Resources/.../plugins/libAstyle.dylib` | `LC_ID_DYLIB` → `@loader_path/libAstyle.dylib`; **loads** `@rpath/libcodeblocks.0.dylib`; **`LC_RPATH`** → `@loader_path/../../../../Frameworks` (resolves to `Contents/Frameworks` from plugin dir) |

**Source of bundling rules:** `make_cb_app_bundle.sh` L382–L391 (plugin rpath), L394–L421 (dependency vendoring into `Frameworks`) **(S)**.

**`_cb_install` / autotools dev tree** **(INS)** — **not** acceptable as runtime model for DMG acceptance:

| Binary | Problem |
|--------|---------|
| `bin/codeblocks` | Absolute `/…/_cb_install/lib/libcodeblocks.0.dylib`, `/opt/homebrew/.../libwx_*` |
| `lib/codeblocks/plugins/libDisplayEvents.dylib` | Absolute `_cb_install` + **Homebrew wx** paths |

A plugin built like `_cb_install` artifacts will **reference libraries outside** `CodeBlocks.app` **(INS)**. **Adding `-rpath` to `_cb_install` is explicitly rejected** for product architecture **(P)**.

**Intended link model for user plugins (P):**

1. **Compile** against SDK headers (from **app-shipped SDK** or maintainer tree).
2. **Link** against the **same install names** as the host bundle: `-install_name @rpath/libcodeblocks.0.dylib`, wx dylibs already using `@rpath` in `Frameworks` **(INS)** — link using **`CodeBlocks.app/Contents/Frameworks/*.dylib`** as **`-L` / explicit inputs**, not Homebrew paths.
3. Set plugin **`LC_ID_DYLIB`** to `@loader_path/libName.dylib` (or basename policy from §8.2).
4. Set plugin **`LC_RPATH`** to `@loader_path/../../../../Frameworks` **or** rely on **transitive** resolution from `@rpath/libcodeblocks` if loader search path includes host rpaths **(E: M1)** — bundled plugins use **both** `@rpath` dep and plugin rpath **(INS)**.
5. **No** post-install `install_name_tool` on `CodeBlocks.app`.

**Adjustments likely required (implementation, post-M0):** wizard link flags; optional thin **`codeblocks-plugin.pc`** or JSON in app SDK stating `FRAMEWORKS_DIR` and canonical `@rpath` flags; optional **post-link** `install_name_tool` on the **plugin only**.

### M0.5 — SDK distribution reconsideration **(P)**

| Approach | Students w/ DMG only | ABI match | Maintenance | Verdict |
|----------|---------------------|-----------|-------------|---------|
| **A. Full source + `_cb_install`** | **Poor** — requires IDE rebuild | High if same commit | Maintainer workflow | **Keep for CI/maintainers**, **not** primary student story |
| **B. SDK inside `CodeBlocks.app`** | **Good** — headers + version file + link metadata beside `Frameworks` | Tight coupling to that DMG | Bump SDK when shipping DMG | **Preferred student path (P)** |
| **C. Separate versioned SDK archive** | Good if URL matches DMG version | Risk of skew | Extra release artifact | **Fallback** if **B** blocked |

**B content (minimal) (P):** `include/codeblocks/**` (same as `make install`), `SDK_VERSION.txt` (2.26.0 + build/revision), `lib/pkgconfig/codeblocks-plugin.pc` with **`-I…`** and **linker flags that only emit `@rpath` deps** against `../../../Frameworks` from a known relative layout — **not** implementation in M0.

**wxWidgets:** Students **do not** install Homebrew wx for **DMG-targeted** plugins; they link **bundled** `@rpath` wx **(INS)**. Maintainer builds still use Homebrew wx to **produce** `Frameworks` **(S)**.

### M0.6 — M0 acceptance criteria and experiments

**M0 is accepted when** the following are **recorded and agreed** (no plugin load required):

| # | Criterion |
|---|-----------|
| M0-A | Inspection table §M0.1 complete for current DMG or commands documented |
| M0-B | Future host entitlement strategy documented (§M0.2) with security note |
| M0-C | Plugin signing policy (§M0.3) chosen |
| M0-D | Dyld model (§M0.4) chosen; `_cb_install` rpath **rejected** for acceptance |
| M0-E | SDK path **(B)** primary, **(A)** maintainer-only **(§M0.5)** |
| M0-F | Smallest **post-M0** experiments listed **(E)** |

**Smallest safe experiments (authorized only after M0 acceptance):**

| ID | Experiment | Establishes |
|----|------------|-------------|
| **E1** | Manually link minimal dylib with `@rpath` model; `otool -L` matches bundled plugin pattern | Link recipe |
| **E2** | `codesign -s -` plugin; install user-local; load in **unchanged** `/Applications/CodeBlocks.app` | Ad-hoc host + ad-hoc plugin |
| **E3** | Repeat E2 after a **lab** host rebuilt with HR + `disable-library-validation` (maintainer-only test build) | Future notarized path **(optional)** |

**M0 stop:** If **E2** fails on current ad-hoc DMG, **stop M1** and re-assess dyld/signing before wizard work.

### M0 milestone record (matrix)

| Field | Content |
|-------|---------|
| **Objective** | Lock macOS plugin architecture: signing, HR policy, dyld, SDK delivery |
| **Files** | This plan §3; `make_cb_app_bundle.sh`; `osx/gdb.entitlements`; `code_signing.md` |
| **Modifications** | **None** (plan only in this task) |
| **Dependencies** | None |
| **Acceptance** | M0-A … M0-F |
| **Verification** | Read-only inspection **(INS)** + architecture sign-off |
| **Risks** | E2/E3 may force bundler entitlement + SDK packaging work before wizard |
| **Exclusions** | No app changes; no trial plugin load during M0 authoring |

**M0 addendum (live dev):** E2 in §M0.6 is **superseded for product acceptance** by **§15 E2E** (load from project dir, no user `plugins/`). M0 experiments may still use install-path loads to isolate dyld/signing only.

---

## 4. Plugin lifecycle **(S)**

### 4.1 Discovery and startup

| Phase | Behaviour | Source |
|-------|-----------|--------|
| Scan | User `plugins/` then global | `main.cpp` L1502–L1510 |
| Mask | `*.dylib` / `*.dll` / `*.so` | `pluginmanager.cpp` L1011–L1013 |
| Manifest | `PluginName.zip` via `LocateDataFile` | `ReadManifestFile` L787 |
| Load | `LoadPlugin(fullPath)` | L1097–L1105 |
| Register | `PluginRegistrant` → `RegisterPlugin` | `cbplugin.h` L1151–L1156; L707–L757 |
| Attach | `LoadAllPlugins` → `AttachPlugin` | L1161–L1203; `cbplugin.cpp` L62–L79 |
| UI | `cbEVT_PLUGIN_ATTACHED` → `OnPluginLoaded` / `DoAddPlugin` | `main.cpp` L869–L870, L5131–L5141 |

`LoadPlugin` accepts an **absolute path** **(S)**; startup scan uses **fixed directories only**.

### 4.2 Detach, unload, uninstall

- **`DetachPlugin`** — `RemoveAllEventSinksFor`, `Release`/`OnRelease` (`pluginmanager.cpp` L208–L218; `cbplugin.cpp` L82–L107).
- **`UnloadPlugin`** — detach, `freeProc`, `LibLoader::RemoveLibrary`, remove from `m_Plugins` (L1237–L1273).
- **`UninstallPlugin`** — filesystem removal + `UnloadPlugin` (L373+, L453). **Not** the dev-loop primitive.

### 4.3 Execute

`ExecutePlugin(name)` → tool plugin `Execute()` (L1333–L1347).

---

## 5. Feasibility of live replacement **(S)+(I)**

**Exists:** unload frees name slot (`RegisterPlugin` L707–L708); library refcount in `LibLoader` (L108–L141); `PLUGIN_RELEASED` triggers menu/toolbar cleanup path (`main.cpp` L5144–L5170, `PluginsUpdated` L1197+).

**Blockers / risks:**

| Item | Notes |
|------|--------|
| Manifest beside dylib | **Not supported** — `ReadManifestFile` L787 |
| `LoadPlugin` without `AttachPlugin` | Load alone insufficient **(S)** |
| Same logical name as installed plugin | `FindPluginByName` blocks registration **(S)** |
| dyld re-load same path | Platform-dependent **(I)** — **(E)** in M6 |
| Arbitrary C++ unload safety | **Not guaranteed** — wizard sample contract only **(P)** |

**Hot-reload contract (sample):** tool plugin; no threads; minimal `OnRelease`; no extra XRC unless `LoadResource` extended.

**Hot replacement is not demonstrated in this investigation.**

---

## 6. Direct load from project output **(P)**

Example: `~/Documents/MyPlugin/bin/Release/libMyPlugin.dylib` + sibling `MyPlugin.zip` containing `manifest.xml`.

**Minimum changes:** manifest lookup in dylib directory; optional `PluginElement::development` flag; unload on project close; **no** copy to `GetPluginsFolder` on Run.

---

## 7. Build, signing, and Run integration **(S)+(P)**

- **Cannot** invoke `PluginManager` from post-build shell **(I)**.
- **`PluginDevRunner`** (`cbRunner`) in **`compilergcc`**, `Accepts` via project extension **(P)** — mirrors `AvrFirmwareRunner` (`compilergcc.cpp` L2400+).
- **Unload before link** when dylib is loaded **(I)** macOS/Windows.
- **Re-sign** dylib after each successful link (`codesign -s -`) before load **(P)**.
- Wizard **`HostApplication` / `to_codeblocks_*`** spawns **another** IDE — **wrong** for student Run **(S)** (`wizard.script` L421–L466).

---

## 8. Failure and recovery **(P)**

Build fail → keep previous plugin. Load fail → log; avoid unload-before-build if possible. Native crash → may kill IDE. Recovery: `--safe-mode`, `try_to_activate` **(S)**.

---

## 9. Windows notes **(I)**

Shared Runner architecture **(P)**; DLL locking and import-lib/CRT match **(E)** in M7. Not required for macOS ship.

---

## 10. Minimal demo plugin **(P)**

Tool plugin: **version 1 / version 2** messages in `Execute()` — see §15.

---

## 11. Current wizard implementation and deficiencies

### 11.1 Location and registration **(S)**

| Item | Path |
|------|------|
| Menu registration | `src/plugins/scriptedwizard/resources/config.script` — `RegisterWizard(wizProject, "plugins", …)` |
| Wizard logic | `src/plugins/scriptedwizard/resources/plugins/wizard.script` |
| UI | `src/plugins/scriptedwizard/resources/plugins/wizard.xrc` |
| Templates | `src/plugins/scriptedwizard/resources/plugins/templates/*` |
| Shared infrastructure | `wiz.cpp`, Squirrel `PLUGIN_SDK_VERSION_*` in `sc_consts.cpp` |

### 11.2 Wizard flow **(S)**

`BeginWizard()` (`wizard.script` L23–L54):

1. Intro text (Windows adds `$(#cb)` / wx globals note; **macOS gets no toolchain/SDK guidance**).
2. Project path, `PluginOptions`, `PluginInfo`.
3. **wxWidgets version list:** `wxWidgets 2.8` … `wxWidgets 3.3`, and on non-Windows **`;system default`** (`L46–L48`).
4. Compiler page: `gcc*`, compiler change allowed.

Generated files (`GetGeneratedFile`, L180–L191): `Name.h`, `Name.cpp`, `manifest.xml` from typed templates (`generic`, `tool`, `mime`, `wizard`).

### 11.3 Project/target model **(S)**

`SetupProject()` (L236–L314) creates:

| Target | Purpose |
|--------|---------|
| **`default`** | Build distributable plugin; post-build `.cbplugin` + `cp` hack + zip |
| **`to_codeblocks_wx28` … `to_codeblocks_wx33`** | Output under `$(#cb)/devel[30…33]/share/codeblocks/plugins/`; host app `devel*/codeblocks` for Run/Debug |

Virtual target **`All`** rebuilds all six variants — heavy and **wrong for macOS product** (single wx stack).

### 11.4 Compile/link assumptions **(S)**

**Windows** (`SetupProjectBuildOptions` / `SetupTarget`, L319–L410): `-DBUILDING_PLUGIN`, `-DCB_PRECOMP`, wx DLL imports, `$(#cb)\include`, link `codeblocks` from `devel*`.

**Non-Windows default target** (`isSystemWide == true`, L413–L417): **only**

```text
`pkg-config --cflags codeblocks`
`pkg-config --libs codeblocks`
```

plus minimal `-std=c++11`, `-fPIC`, `-Wl,--no-undefined` (L345–L348). **No `-DBUILDING_PLUGIN`** on Unix (harmless today because `PLUGIN_EXPORT` is empty on non-MSW — `cbplugin.h` L33–L35).

**Non-Windows `to_codeblocks_*`** (L418–L446): manual `-I$(#cb)/include` (source-tree layout), link `codeblocks` from `devel*`, `wx-config --cflags/--libs` with `--version=2.8|3.0|…|3.3`.

### 11.5 wxWidgets version handling bugs **(S)+(I)**

- UI offers **wx 3.2** (index 3) and **wx 3.3** (index 4) and **system default** (index 5 on non-MSW).
- `GetBaseDevelPath()` maps indices **0–4 only**; index **5** falls through to `devel33` on MSW path logic, but `WxVersionFlag` is empty for unknown index (`L431–L443`) — **“system default” is not coherently wired**.
- Fork’s documented build uses **Homebrew wxWidgets** (README: `brew install wxwidgets`); a representative `_cb_install` build on this tree linked **`wxwidgets@3.2`** (`wx-config --version` → `3.2.10`) **(R local probe, 2026-12-18)**. Offering **2.8 / 3.0 / 3.1** is **misleading** on macOS.

### 11.6 Packaging post-build **(S)+(I)**

Default target (`L247–L260`, `L469`):

- Strips leading `lib` from output basename for zip member name (`L247–L255`) — compensates for Linux `lib` prefix; **macOS does not auto-prefix** (`compiletargetbase.cpp` L261–L269, **FIXME for Mac**).
- `.cbplugin` = `zip -j9 Name.cbplugin <dylib> Name.zip` where `Name.zip` contains **`manifest.xml` only** (`L469`) — matches `InstallPlugin` expectation **(S)** (`pluginmanager.cpp` L286–L318).
- **Risk:** if output basename / prefix policy diverges from `InstallPlugin`’s `basename + DYNAMICLIB_DOT_EXT`, install or manifest lookup fails **(I)**.

### 11.7 `$(#cb)` and include paths **(S)+(I)**

Wizard assumes global variable **`$(#cb)`** = directory containing `CodeBlocks.cbp` (intro L36–L37) — typically **`src/`** in this repository. Include dirs use **`$(#cb)/include`**, not **`$(#cb)/../_cb_install/include/codeblocks`**. That matches **in-tree** development, not **`make install`** layout unless the user manually sets `$(#cb)` and targets — **`pkg-config`** path is the correct install-prefix story (`codeblocks.pc.in`).

### 11.8 Observed failure modes (assessment, not debug-focused) **(I)**

| Symptom class | Likely cause in tree |
|---------------|----------------------|
| Wizard completes but **compile fails** | Missing `$(#cb)` / `pkg-config`; wrong wx `--version`; no `codeblocks.pc` on `PKG_CONFIG_PATH` |
| **Link fails** | No `libcodeblocks` at expected path; `-Wl,--no-undefined` on macOS |
| **Plugin builds but won’t load** | SDK version mismatch (`RegisterPlugin` rejects — `pluginmanager.cpp` L728–L745); wrong arch; wx mismatch; `libcodeblocks` install name not reachable at runtime |
| **Install succeeds but no menu/action** | Plugin disabled in config; `OnAttach` not doing visible work; safe mode |
| Obsolete UX | wx 2.8–3.1 options confuse macOS users |

**No v4.11 runtime capture of a single failing log** — treat as **(I)** until **M1/M4 (R)**.

### 11.9 Comparison to working in-tree plugins **(S)**

Autotools pattern (`src/plugins/autosave/Makefile.am`, `displayevents/Makefile.am`):

- `-I$(top_srcdir)/src/include`
- `libplugin_la_LDFLAGS = @MODULE_SHARED_LDFLAGS@` (`configure.ac` L178: macOS **`-dynamiclib`**)
- `libplugin_la_LIBADD = ../../sdk/libcodeblocks.la $(WX_LIBS)`
- Resource zip: `manifest.xml` (+ optional `.xrc`) → `PluginName.zip` installed to `share/codeblocks`

**DisplayEvents** (`src/plugins/displayevents/DisplayEvents.cpp`): registers `PluginRegistrant`, loads `DisplayEvents.zip`, logs events — good **reference for load/attach**, too heavy for wizard sample.

**Wizard templates** mirror this with `Manager::LoadResource("[PLUGIN_NAME].zip")` (`generic_template.cpp` L24–L27).

---

## 12. Supplementary reference (SDK, installed plugins, wizard design)

*Detail supporting §3–§10; overlaps §4 where noted.*

### 12.1 Loading pipeline (installed plugins) **(S)**

```text
MainFrame::ScanForPlugins()                    [main.cpp L1495–L1517]
  → ConfigManager::GetPluginsFolder(false)      user dir first
  → ConfigManager::GetPluginsFolder(true)       global dir
  → PluginManager::ScanForPlugins(path)        [pluginmanager.cpp L1009–L1094]
        mask: *.dylib on macOS                 [L1011–L1013]
        ReadManifestFile(basename) → *.zip     [L767+]
        LoadPlugin(path/basename.dylib)
  → PluginManager::LoadAllPlugins()            [L1161+]
        honour plugins config / try_to_activate / AttachPlugin
```

Dynamic load: `wxDynamicLibrary` via `LibLoader::LoadLibrary` (`L108–L122`). Registration at static init: **`PluginRegistrant<T>`** → `PluginManager::RegisterPlugin` (`L697–L757`).

### 12.2 Registration and manifest **(S)**

- C++: `PluginRegistrant` in plugin `.cpp` (template L9).
- Resource: **`manifest.xml`** inside **`PluginName.zip`** (wizard template `manifest_template.xml`); `SdkVersion` must match `cbplugin.h` **2.26.0** (`cbplugin.h` L39–L41).
- Optional: settings icons `Name.png`, `Name-off.png`; manifest `<Extra file="…"/>`.

### 12.3 Plugin types **(S)**

Wizard `PluginSettings.Type`: generic (0), tool (1), mime (2), wizard (3). Tool plugins expose **`Execute()`** — simplest **visible** demo (menu/tool invocation).

### 12.4 Core implementation files **(S)**

| Area | Files |
|------|--------|
| Plugin base / registrant | `src/include/cbplugin.h`, `src/sdk/cbplugin.cpp` |
| Manager | `src/sdk/pluginmanager.cpp`, `src/include/pluginmanager.h` |
| UI install/export | `src/sdk/pluginsconfigurationdlg.cpp` |
| Paths | `src/sdk/configmanager.cpp` (`InitPaths`, `GetFolder`) |
| SDK library | `src/sdk/Makefile.am` → `libcodeblocks.la` |
| Public headers install | `src/include/Makefile.am` → `$(includedir)/codeblocks` |

---

### 12.5 SDK and ABI compatibility requirements

#### 12.5.1 Hard requirements **(S)**

| Requirement | Source / value |
|-------------|----------------|
| SDK version | **2.26.0** — enforced at registration (`pluginmanager.cpp` L728–L745) |
| CPU | **arm64** for Apple Silicon distribution **(I)** |
| Plugin binary | **`.dylib`** (`ScanForPlugins` mask) |
| Host linkage | Plugins in `_cb_install` link **`libcodeblocks.0.dylib`** with absolute path at build time **(R probe)**; bundled app rewrites deps to **`@rpath`** in `Frameworks` (`make_cb_app_bundle.sh` L382–L421) |
| wxWidgets | Must match **what `codeblocks` was built against** (same major/minor + monolithic/shared flavour) **(I)** |

#### 12.5.2 Compile definitions **(S)+(I)**

| Define | When |
|--------|------|
| `-DBUILDING_PLUGIN` | Windows DLL export; good practice on all platforms |
| `-DCB_PRECOMP` / `-DWX_PRECOMP` | Matches IDE PCH usage when using `sdk.h` |
| `-fPIC` / `-dynamiclib` | macOS modules (`configure.ac` L178) |

C++ standard: IDE uses project/compiler defaults (verify against `codeblocks` binary — **(E)** compare `llvm-readobj` or documented `CB_CPP_STD` in `.cbp` targets).

#### 12.5.3 Discoverable from distribution **(S)+(I)**

| Datum | From DMG app alone | From `_cb_install` / source build |
|-------|-------------------|-----------------------------------|
| SDK version | Running app logs / About | `cbplugin.h` |
| wx version | `otool -L` on `CodeBlocks.app/.../codeblocks` **(R)** | `wx-config --version` |
| `libcodeblocks` for link | Inside `Contents/Frameworks` after bundle **(I)** | `lib/libcodeblocks.dylib` + `.pc` |
| Headers | **Not bundled** | `include/codeblocks/` |
| `codeblocks.pc` | **Not bundled** | `lib/pkgconfig/codeblocks.pc` |

#### 12.5.4 Release vs Debug **(I)**

Plugins should be built **Release** to match distributed DMG unless developers run a **Debug personality** host from `devel` tree. Mixing Debug plugin with Release host is **unsupported** without experiment **(E)**.

---

### 12.6 SDK distribution options

**Product direction: §3 M0.5 + §2.** Summary:

| Approach | Role in v4.11 **(P)** |
|----------|------------------------|
| **A. Source tree / `_cb_install`** | **Maintainers and CI** only; `codeblocks.pc` from `make install`; must still emit **app-compatible `@rpath` link** when testing against DMG |
| **B. SDK inside `CodeBlocks.app`** | **Primary for students** — headers + version metadata + link flags relative to `Contents/Frameworks` **(implementation: post-M0 milestone)** |
| **C. Separate SDK archive** | Fallback if **B** cannot ship in time; version string must match DMG |

Wizard discovery on macOS should prefer **`CodeBlocks.app` path** → SDK root inside bundle **(P)**, not `$(#cb)` devel defaults.

---

### 12.7 macOS plugin discovery and loading (installed path)

#### 12.7.1 Global (shipped) plugins **(S)**

After bundling (`make_cb_app_bundle.sh` L104–L112, `configmanager.cpp` L1486–L1500):

- Resources: `Contents/Resources/share/codeblocks`
- **Global plugins dir:** `Contents/Resources/share/codeblocks/plugins` (`plugin_path_global = data_path_global + "/plugins"` on macOS)

#### 12.7.2 User plugins **(S)**

- `data_path_user` = `~/Library/Application Support/Code::Blocks/share/codeblocks` (or under `--user-data-dir`)
- **User plugins:** `…/share/codeblocks/plugins` — directory **created at startup** (`configmanager.cpp` L1537)
- Scanned **before** global (`main.cpp` L1502–L1509`)

#### 12.7.3 Install / remove **(S)**

- **Install:** `PluginsConfigurationDlg::OnInstall` → `PluginManager::InstallPlugin` — `*.cbplugin` zip **(pluginsconfigurationdlg.cpp` L246–L271)
- **Global vs user:** checkbox `chkInstallGlobally` → `sdPluginsGlobal` vs `sdPluginsUser` (`pluginmanager.cpp` L271–L282)
- **Uninstall:** `UninstallPlugin` — detach + delete dylib, zip, icons (`L373+`)
- **Enable/disable:** per-plugin key `/plugins/<name>` bool (`LoadAllPlugins` L1183–L1185)

#### 12.7.4 Failure recovery **(S)**

| Mechanism | Behaviour |
|-----------|-----------|
| `/plugins/try_to_activate` | Before `AttachPlugin`, remembers title; on failure next run offers disable (`pluginmanager.cpp` L1163–L1216) |
| `--safe-mode` | `PluginManager::s_SafeMode` — plugins not attached (`app.cpp` L224, `AttachPlugin` L202) |
| Load failure | Log + “failed plugins” info window (`ScanForPlugins` L1083–L1091) |

**No process isolation** — user plugin dir still runs in-process **(S)**.

#### 12.7.5 Installed-plugin path vs live dev **(S)+(P)**

User-local **`.cbplugin` install** without touching `.app` **is implemented** **(S)**. That path **does not** satisfy §1.1: it requires install + typically restart/menu refresh, and uses `plugins/` not project output. **Live dev requires M2–M4** (§13).

---

### 12.8 Optional install workflow **(P)** — not the student dev loop

**Primary dev:** §2 / §7 — **in-process Run**; failures §8.

**Optional sharing:** **§M8** `.cbplugin` → user **Install**. **Optional isolation:** duplicate app + `--user-data-dir` **(S)**.

**Wizard must not** copy into `CodeBlocks.app` or user `plugins/` on **Run** **(P)**.

---

### 12.9 Plugin packaging requirements

#### 12.9.1 `.cbplugin` format **(S)**

Zip archive (`ExportPlugin` / `InstallPlugin`):

| Member | Required |
|--------|----------|
| `PluginName.dylib` (or `libPluginName.dylib` on some Unix builds) | **Yes** |
| `PluginName.zip` containing `manifest.xml` | **Yes** |
| Settings PNGs | Optional |
| Extra manifest files | Optional |

Wizard default: dylib + nested zip with manifest — **correct pattern** (`wizard.script` L258–L260, L469).

#### 12.9.2 Native dylib naming on macOS **(S)+(I)**

- Autotools: **`lib{Name}.dylib`**
- Wizard output name: **`{Name}`** without `lib` → **`{Name}.dylib`** (`compiletargetbase.cpp` — no auto `lib` on macOS)
- `InstallPlugin` uses **cbplugin file basename** as plugin name (`pluginmanager.cpp` L230–L236)

**Recommendation:** on macOS, standardize wizard output on **`lib{Name}.dylib`** **or** keep `{Name}.dylib` but ensure **cbplugin basename**, **manifest `<Plugin name>`**, and **`PluginRegistrant` string** stay **consistent** **(P)**.

#### 12.9.3 Build targets recommendation **(P)**

| Target | Purpose |
|--------|---------|
| **`default` (Release)** | Produces `.cbplugin` for install |
| **Optional `debug`** | Defines `cbDEBUG`, links against debug devel if present — advanced |
| **Retire / hide on macOS:** `to_codeblocks_wx28`…`wx31`, multi-wx virtual `All` | Replace with **one** optional `to_devel` tied to detected wx |

Simplest MVP: **one** Release target + correct post-build **(P)**.

---

### 12.10 Recommended wizard design (macOS)

#### 12.10.1 User inputs **(P)**

| Page | macOS change |
|------|----------------|
| Intro | Plugin dev uses **in-app plugin SDK** + **Frameworks** link model; **no** full IDE rebuild; optional maintainer source path in advanced docs |
| Plugin options / info | **Unchanged** (type, name, metadata) |
| wx version | **Remove** obsolete choices — target is **host-bundled wx** (`Frameworks`), not Homebrew |
| Compiler | **Apple clang** (same as distributed app build) |
| **Run** | **No `HostApplication`** on macOS dev target; `cb_plugin_dev` extension → **`PluginDevRunner`** **(P)** |
| **Host app / SDK** | Auto-detect **`CodeBlocks.app`** for include/link against `Contents/Frameworks` |

#### 12.10.2 Automatic discovery **(P)**

Priority order **(proposed)**:

1. Running IDE: `ConfigManager::GetExecutableFolder()` / bundle `Contents/MacOS` → derive `Contents/Frameworks` and app-shipped SDK path **(S)** — wizard may ask user to confirm **(E)**.
2. Explicit browse to **`CodeBlocks.app`**.
3. **Maintainer only:** `_cb_install` or source tree with **override** to force `@rpath` link script (not default student path).

**Do not** default to `` `pkg-config --libs codeblocks` `` from Homebrew/`_cb_install` on macOS **(P)** — it embeds absolute prefix paths **(INS)**.

Wx: **no `wx-config` on macOS student path** — link listed `@rpath` dylibs from `Frameworks` per M0.4 **(P)**.

#### 12.10.3 Linker / install names **(P)** — aligned with M0.4

Generated projects must:

- Link against `…/CodeBlocks.app/Contents/Frameworks/libcodeblocks.0.dylib` and required `libwx_*` **at build time only**.
- Emit **load commands** matching bundled plugins: `@rpath/libcodeblocks.0.dylib`, plugin `LC_ID_DYLIB` `@loader_path/…`, plugin `LC_RPATH` `@loader_path/../../../../Frameworks` **(INS)**.
- **Reject** `-rpath` pointing at `_cb_install`, `/opt/homebrew`, or user home build trees.

**Post-link:** `codesign --force --sign -` on the plugin dylib before zipping `.cbplugin` **(§M0.3)**.

#### 12.10.4 Preserve other platforms **(P)**

- Keep MSW branch logic intact (`wizard.script` L319–L410).
- Keep Linux `pkg-config` default path; only add `PLATFORM_MAC` blocks.

#### 12.10.5 Shared wizard infrastructure **(P)**

Avoid `wiz.cpp` changes unless adding a **reusable** “SDK prefix probe” is needed. Prefer **`plugins/wizard.script` only** + optional tiny Squirrel helper duplication (OpenCV pattern).

---

### 12.11 Minimal example plugin (install-target reference)

#### 12.11.1 Choice **(P)**

**Type:** `cbToolPlugin` (wizard type index 1) — template `tool_template.cpp` / `.h`.

**Behaviour:** `Execute()` shows a **wxMessageBox** or **`Manager::Get()->GetLogManager()->Log`** with a fixed string — **no project mutation**.

**Alternative reference:** `DisplayEvents` **(S)** for manifest/load patterns; **do not** ship event-firehose as wizard default.

#### 12.11.2 Acceptance visibility **(R)**

User can invoke **Tools → Plugins → [Title]** (exact menu path **R** at implementation) and see the message/log line. **Product acceptance** uses §10 + **§15** (hot reload), not install alone.

---

## 13. Proposed implementation milestones

Sequential: **M0 accept → M1 → …** Wizard milestones (**M5+**) blocked until **M3** proves in-process reload.

### M0 — Signing, dyld, SDK architecture **(INS)+(P)**

| Field | Content |
|-------|---------|
| **Objective** | §3 — signing, `@rpath`, in-app SDK direction; live-dev addendum |
| **Acceptance** | M0-A … M0-F |
| **Exclusions** | PluginManager / Runner code |

### M1 — Plugin SDK inside distribution **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Ship headers + version metadata + link flags for `Frameworks` in `CodeBlocks.app` **(B)** |
| **Files** | `make_cb_app_bundle.sh`; optional `osx/codeblocks-plugin.pc.in` |
| **Dependencies** | M0 |
| **Acceptance** | Student machine **without** source tree can compile minimal dylib with correct `otool -L` **(R)** |
| **Exclusions** | Wizard |

### M2 — Development load path **(R)** — **core architecture**

| Field | Content |
|-------|---------|
| **Objective** | Load/unload from **absolute dylib path**; manifest zip **beside** dylib; dev registry; no user-`plugins/` copy |
| **Files** | `src/sdk/pluginmanager.cpp`, `pluginmanager.h`; possibly `manager.cpp` (`LoadResource` only if needed) |
| **Dependencies** | M1 |
| **Acceptance** | Manual API or debug menu: load tool plugin from `~/…/bin/Release/…dylib` + execute **(R)** |
| **Risks** | dyld re-load; manifest path |
| **Exclusions** | Wizard |

### M3 — `PluginDevRunner` (Run / Build+Run) **(R)**

| Field | Content |
|-------|---------|
| **Objective** | In-process reload via `cbRunner` (`compilergcc.cpp` L2400+) |
| **Files** | `src/plugins/compilergcc/` new `plugindevrunner.{h,cpp}`; register like `avrfirmwarerunner.cpp` |
| **Dependencies** | M2 |
| **Acceptance** | **Run** loads from project output; does **not** spawn second IDE **(R)** |
| **Exclusions** | Wizard UI |

### M4 — Build / unload / sign ordering **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Unload before link when needed; post-link `codesign -s -`; failed build keeps prior plugin |
| **Files** | `PluginDevRunner`, `CompilerGCC` build+run hooks |
| **Dependencies** | M3 |
| **Acceptance** | Failed link after successful v1 does not remove v1 **(R)** |

### M5 — Wizard project generation **(R)**

| Field | Content |
|-------|---------|
| **Objective** | macOS: in-app SDK, `@rpath` link, extension for runner, **empty HostApplication**, post-build sign + `MyPlugin.zip` beside dylib |
| **Files** | `plugins/wizard.script`, `wizard.xrc`, `tool_template.cpp` (v1/v2 messages) |
| **Dependencies** | M4 |
| **Acceptance** | Fresh wizard project **builds** on student machine **(R)** |
| **Exclusions** | `to_codeblocks_*` on macOS student targets **(P)** |

### M6 — End-to-end hot reload acceptance **(R)**

| Field | Content |
|-------|---------|
| **Objective** | §15 full sequence on **distributed** `CodeBlocks.app` |
| **Dependencies** | M5 |
| **Acceptance** | **All** §15 steps **PASS** or documented **hard blocker** |
| **Risks** | If FAIL → stop ship; do not claim partial success |

### M7 — Windows / Linux assessment **(R)**

| Field | Content |
|-------|---------|
| **Objective** | Wizard regression; Windows runner feasibility notes |
| **Dependencies** | M6 (macOS PASS) |
| **Acceptance** | Linux unchanged; Windows plan or SKIP recorded |

### M8 — Optional `.cbplugin` install target **(R)** — **not** dev loop

| Field | Content |
|-------|---------|
| **Objective** | Separate target builds `.cbplugin` for `InstallPlugin` — **optional** after M6 |
| **Dependencies** | M6 |
| **Exclusions** | Required for M6 acceptance |

---

## 14. Documentation **(R)**

`README.macos.md`: student dev loop, signing, safe-mode, optional separate install for sharing.

---

## 15. Acceptance tests **(R)**

**Host:** distributed **`CodeBlocks.app`** (signed ad-hoc today). **Plugin path:** project `bin/<Target>/` — **not** user `plugins/`. **Process:** same PID throughout §15.1 steps 4–7.

### 15.1 Primary — hot reload tool plugin

| Step | Action | Pass criterion |
|------|--------|----------------|
| 1 | Wizard → project in writable dir | Extension marks dev plugin |
| 2 | Build v1 (`Hello … version 1`) | Dylib + zip in output dir |
| 3 | **Run** | Log shows **absolute project dylib path** |
| 4 | Execute tool | Version **1** message |
| 5 | Edit → v2 message | — |
| 6 | **Build and Run** | **No** IDE restart |
| 7 | Execute tool | Version **2**; v1 text **gone** |
| 8 | Repeat 5–7 ×3 | No duplicate menus **(I)** |
| 9 | `otool -L` on dylib | `@rpath`; no Homebrew/`_cb_install` |
| 10 | Inspect `CodeBlocks.app` + user `plugins/` | Unchanged by dev loop |

### 15.2 Failure cases **(R)** (subset)

| Case | Expected |
|------|----------|
| Syntax error build | v1 still runs |
| Bad SDK in manifest | Load error; IDE stable |
| `--safe-mode` | No dev attach |

### 15.3 Smallest experiments (post-M0, pre-M6)

| ID | Proves |
|----|--------|
| **E1** | M2 manual load from project path |
| **E2** | M3 Run without second process |
| **E3** | M6 full §15.1 |
| **E4** | dyld reload same path after unload **(macOS)** |

**Do not claim hot replacement works until E3 passes.**

---

## 16. Risks and unresolved questions

| ID | Risk | Mitigation |
|----|------|------------|
| R1 | Hot reload **infeasible** on macOS dyld | E4; document blocker |
| R2 | `PluginManager` scope creep | M2/M3 only; no full rewrite **(P)** |
| R3 | Menu duplication | `RecreateMenuBar` / explicit dev unload path **(E)** |
| R4 | Name clash with installed plugin | Wizard unique name guidance **(P)** |
| R5 | Future HR + library validation | §3 `disable-library-validation` **(I)** |
| R6 | Windows CRT mismatch | M7; documented compiler lock **(E)** |
| R7 | Untrusted plugin crashes IDE | Document; optional test profile |

**Gate:** M0 → M1–M4 architecture → M5 wizard → **M6 §15** or stop.

---

## Appendix A. Key source references

| Topic | Location |
|-------|----------|
| Wizard script | `src/plugins/scriptedwizard/resources/plugins/wizard.script` |
| SDK version | `src/include/cbplugin.h` L39–L41 |
| SDK version check | `src/sdk/pluginmanager.cpp` L728–L745 |
| Plugin scan mask | `src/sdk/pluginmanager.cpp` L1011–L1013 |
| Install plugin | `src/sdk/pluginmanager.cpp` L221–L370 |
| User/global paths | `src/sdk/configmanager.cpp` L1486–L1537 |
| Scan order | `src/src/main.cpp` L1502–L1510 |
| macOS dylib prefix | `src/sdk/compiletargetbase.cpp` L261–L269 |
| `codeblocks.pc` | `codeblocks.pc.in` |
| Bundle plugins + rpath | `make_cb_app_bundle.sh` L104–L112, L382–L421 |
| GDB entitlement only | `osx/gdb.entitlements` |
| Ad-hoc app sign | `make_cb_app_bundle.sh` L461–504 |
| Safe mode | `src/src/app.cpp` L224, `pluginmanager.cpp` L202 |
| Run / Runner | `compilergcc.cpp` L2392–L2504; `cbrunner.h` |
| AVR runner pattern | `avrfirmwarerunner.cpp` |
| M0 inspection | `/Applications/CodeBlocks.app` **(INS 2026-12-18)** |

---

## Appendix B. Repository instructions

Update `plans/versioning_plan.md` when v4.11 starts / completes. No `AGENTS.md` in tree.