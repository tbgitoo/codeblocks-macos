# Code::Blocks v4.11 — Plugin project wizard (Apple Silicon)

**Status: v4.11 COMPLETE (Apple Silicon macOS) — 2026-12-22.** **M0–M5** **COMPLETE** for macOS scope. Primary workflow **(U) PASS** **2026-12-22**: wizard → local **`sdk/`** → **Build** → **Run → Yes** (user-local install) → restart → tool; **Run → No** leaves install unchanged. **M5** documentation **(§14)** **COMPLETE**. Optional macOS follow-up checks **§15.1.1 B** (not release gates; not PASS). **Windows** plugin wizard → **v4.11.1**; **Linux** → **v4.11.2** (**§17**). Milestone **`osx/m*.sh`** helpers **removed** (**§13.1**); shipped **`osx/`** retains **`gdb.entitlements`** only.**

**Guiding question:** what is the smallest reliable change so a student with an **installed Code::Blocks** (no source checkout, no Homebrew, no separate SDK install) can use **File → New → Project → Code::Blocks plugin** to get a project whose **`sdk/`** came from the **wizard SDK resource tree** via **`CopyFiles`**, **build** a native module linking the **running app’s bundled libraries**, and on **Run** optionally **user-local install** → **restart** → load?

**Authoritative policies:** **three environments** §1.1; **§3.0** inspection; **SDK resource tree + `CopyFiles`** §3.10; **dyld** §3.8; **install** §3.7; **Run** §7; **milestones** §13.

**Platform scope:** **v4.11** delivers **Apple Silicon macOS** only. macOS-specific logic is gated (`PLATFORM_MAC` / existing MSW patterns **(S)**). **Windows** and **Linux** plugin-wizard improvement is **deferred** to **v4.11.1** and **v4.11.2** (**§17**); v4.11 does **not** require Win/Linux regression or runtime acceptance.

**Evidence tags:** **(S)** repository source; **(I)** technical inference; **(INS)** inspection of installed artifact (read-only `codesign`/`otool`, 2026-12-18); **(R)** requires runtime milestone verification; **(E)** smallest experiment before locking; **(U)** user-reported.

**M0:** **ACCEPTED** **2026-12-21**. **M1:** **COMPLETE** **2026-12-21** — SDK resource tree + install (**(R)** PASS; historical **`osx/m1-*`** **removed** **§13.1**). **M2:** **COMPLETE** **2026-12-21** — user-local E2 load (**(R)** PASS; historical **`osx/m2-*`** **removed** **§13.1**). **M3:** **COMPLETE** **2026-12-21** **(U)** — wizard **`CopyFiles`**, disk-only **`sdk/`**, **`verify-plugin-host-sdk.sh`**. **M4:** **COMPLETE** **2026-12-21** — **`PluginMacInstallRunner`** (**(R)** + **(U)** **2026-12-22** **§15.1.1 A** Run install rows). **M5:** **COMPLETE (macOS)** **2026-12-22** — **§14** docs + release-blocking acceptance **§15.1.1 A** **(U)**. **§13** / **§15** remain acceptance references; **§17** tracks deferred platforms.

**No implementation in this document.** No changes to the installed `CodeBlocks.app`, no experimental plugin execution as part of authoring this plan.

---

## 1. Executive summary

Code::Blocks plugins are **in-process modules** loaded with `wxDynamicLibrary` / dyld inside the **already running** host. Besides C++ ABI and SDK **2.26.0**, macOS adds **code signing**, optional **Hardened Runtime library validation**, and **install-name / `@rpath` resolution** — independent of whether `PluginManager` accepts a `.cbplugin`.

v4.11 adds a **build-generated SDK resource directory** (installed with the plugin wizard), **`CopyFiles`** into each new project, and optional **filesystem-only** install on Run. Details **§3.10**; wizard gaps **§11**.

### 1.1 Three environments **(P)**

| Environment | Role |
|-------------|------|
| **A. Maintainer build** | Collects **smallest complete** header set + metadata into **`templates/wizard/plugins/sdk/`** **(M1)** from actual compile inputs; `make install` + app bundle rsync **(S)** §3.10. Homebrew wx **only here**. |
| **B. Generated plugin project** | **`sdk/`** copied by **`Wiz::CopyFiles`**; **`.cbp`** include/link flags; links **host `Frameworks`**; **no** runtime dylibs in project **(P)**. |
| **C. Installed Code::Blocks runtime** | Loads plugins from user **`plugins/`**; **no** dev headers at runtime **(INS §3.0)**. **Not modified** during student dev/Run install **(P)**; new wizard resources ship only via **maintainer rebuild**. |

### 1.2 Central requirement **(P)**

1. **Build** produces a native plugin module (`.dylib` / `.dll` / `.so`) plus **`PluginName.zip`** (`manifest.xml`) and optionally **`.cbplugin`** under the project output directory.
2. **Run** prompts whether to **install** the built plugin into the **user-local** Code::Blocks plugin tree (§3.7):
   - **No** — **no** changes to installed plugin files.
   - **Yes** — copy dylib + zip per **`InstallPlugin`** layout **(S)**; on macOS **ad-hoc `codesign`** the dylib in user **`plugins/`** **after** the dylib **`wxCopyFile`** **(P)** §8.2.1; **`CodeBlocks.app` is not modified**; prompt **restart Code::Blocks** to load (startup scan §4).

### 1.3 Architectural decisions **(P)**

| Topic | Decision |
|-------|----------|
| **SDK delivery** | **Build-generated resource tree** beside plugin wizard files **§3.10**; **`CopyFiles`** to project — **no** archive, download, or separate SDK install **(P)**. |
| **Compile vs link** | **Headers** from project **`sdk/`**; **libraries** from **installed app** `Frameworks` (macOS) **(P)**. |
| **Install destination (default)** | **User-local** §3.7 — **not** mutating `CodeBlocks.app` on Run. |
| **Signing** | Ad-hoc sign **installed** plugin dylib **after** **`wxCopyFile`** to user **`plugins/`** **(P)** §8.2.1; post-build sign in project tree optional precursor **(S)** `wizard.script`; **no** app re-sign on normal Run. |
| **Dyld** | §3.8 — user-local plugins; no in-bundle-only rpath as sole strategy. |
| **Host compatibility** | Project records **SDK resource identity** (`metadata/`); build checks **host distribution identity** §3.9 / **M3**. |
| **Run** | **Filesystem-only** §7 — **not** `InstallPlugin` **(S)** §4.4. |
| **Live reload** | **Out of scope.** |

### 1.4 Milestone gate

```text
M0 Architecture → M1 SDK resource generation → M2 Manual runtime proof → M3 Wizard + CopyFiles → M4 Run integration → M5 macOS E2E + documentation  [COMPLETE 2026-12-22]
```

**Follow-on (separate releases):** **v4.11.1** Windows plugin wizard investigation · **v4.11.2** Linux (**§17**).

**M2 is the runtime feasibility gate** — if M2 fails, stop before wizard/Run work and fix signing, ABI, SDK, or dyld.

**Current distribution note (INS):** inspected **`/Applications/CodeBlocks.app`** has **no** wizard **`sdk/`** tree yet **§3.0**; **M1+** acceptance uses **staging** `CodeBlocks.app` from this repository **§3.10**.

---

## 2. Target workflow **(P)**

| Step | User action | System behaviour |
|------|-------------|------------------|
| 1 | Open Code::Blocks (installed distribution) | No source tree required |
| 2 | **File → New → Project → Code::Blocks plugin** | Wizard **`CopyFiles`** SDK resource into project **`sdk/`**, configures host **`Frameworks`**, **single Release** target **(P)** |
| 3 | Edit plugin source | Normal project in any writable directory |
| 4 | **Build** | Outputs **`PluginName.dylib`** (platform naming per §10) + **`PluginName.zip`** (`manifest.xml`) under `bin/<Target>/`; post-link **ad-hoc sign** on macOS **(P)** |
| 5 | **Run** | Ask **update current installation?** |
| 5a | **No** | Done (or log hint: build artifacts in `bin/`) |
| 5b | **Yes** | **`wxCopyFile`** dylib + zip to **user-local** paths §3.7 **(S)**; then **`codesign -s -`** on the **installed** dylib (**§8.2.1**) **(P)**; **`CodeBlocks.app` unchanged**; prompt **restart** |
| 6 | Restart IDE | Startup scan loads new plugin **(S)** |
| 7 | Use tool/menu action | Visible demo (e.g. message box) |

**Iterate:** edit → **Build** → **Run → Yes** → restart to pick up changes. No in-process reload.

**Out of scope:** hot load/unload, `PluginManager` dev registry, spawning a second IDE via `HostApplication` for everyday use **(S)** (`wizard.script` L421–L466 legacy `to_codeblocks_*` retired or hidden on macOS **(P)**).

**Optional:** **Environment → Plugins → Install** with **`.cbplugin`** from the same build — same layout as Run **(S)**; Run is the guided path for students.

---

## 3. M0 — Signing, library validation, and dyld architecture

### M0.0 — Installed application SDK inventory **(INS 2026-12-21)**

**Target:** `/Applications/CodeBlocks.app` (definitive macOS distribution). **Compared to:** repository `_cb_install` from `make install` **(S)** `README.macos.md` — **staging only**, not a wizard target **(P)**.

#### Runtime present in the app **(INS)**

| Component | Finding |
|-----------|---------|
| **Main executable** | `Contents/MacOS/codeblocks` — **arm64** **(INS)** `file` |
| **`Frameworks/libcodeblocks.0.dylib`** | **arm64**; `LC_ID_DYLIB` `@rpath/libcodeblocks.0.dylib`; `LC_RPATH` `@loader_path` **(INS)** |
| **wxWidgets runtime** | **22** `libwx_*-3.2*.dylib` in `Frameworks`; host links `@rpath/libwx_osx_cocoau_*-3.2.dylib` and `libwx_baseu_*-3.2.dylib` **(INS)** |
| **Shipped plugins** | **17** dylibs under `Contents/Resources/share/codeblocks/plugins/` **(INS)**; e.g. `libAstyle.dylib` uses in-bundle `LC_RPATH` `@loader_path/../../../../Frameworks` **(INS)** |
| **Host `LC_RPATH`** | `@executable_path/../Frameworks` **(INS)** |

#### Development SDK **absent** from the app **(INS)**

| Check | Result |
|-------|--------|
| `cbplugin.h`, `sdk.h`, `manager.h`, `pluginmanager.h` under bundle | **Not found** **(INS)** `find` |
| `include/codeblocks/**` public SDK tree | **Absent** **(INS)** |
| `*.pc` / `SDK_VERSION.txt` / plugin link metadata | **Absent** **(INS)** |
| wxWidgets **development** headers (`wx/wx.h`, `wx/setup.h`, …) | **Absent** **(INS)** |
| Headers under `Resources/share/codeblocks` | **45** `.h` files — **wizard/project templates only** (e.g. `templates/wizard/plugins/templates/tool_template.h`), **not** the SDK **(INS)** |

**Conclusion (INS):** the installed app ships a **complete plugin runtime**, not a **compile-time SDK** (wizard **`sdk/`** resource tree is **M1** deliverable, not present in this inspection).

#### Minimal `cbToolPlugin` compile requirements **(S)+(INS)**

Wizard template `tool_template.cpp` **(S)** includes **`sdk.h`** → **`sdk_precomp.h`** → **`sdk_common.h`** **(S)** → **`<wx/wxprec.h>`** and many wx/CB headers **(S)**. Transitive SDK headers match `src/include/Makefile.am` **`ALLHEADERS`** / **`sdk_HEADERS`** (~**123** `.h` under `include/codeblocks/` plus **`tinyxml/`**, **`wxscintilla/`**, **`scripting/`** subdirs) **(S)**.

**wx compile-time:** **`sdk_common.h`** requires **system/wx include paths** and defines matching the **bundled 3.2 dylibs** (e.g. `WXUSINGDLL`, `__WXOSX_COCOA__` **(I)** from maintainer `wx-config` **(INS)** below).

#### `_cb_install` comparison **(INS 2026-12-21)**

| Item | `_cb_install` | `CodeBlocks.app` |
|------|---------------|------------------|
| `include/codeblocks/*.h` | **123** headers + subdirs **(INS)** | **0** |
| `lib/pkgconfig/codeblocks.pc` | **Present** — prefix points at `_cb_install` **(INS)** | **Absent** |
| `lib/libcodeblocks.0.dylib` | **arm64**; **`otool -L`** shows **absolute** `_cb_install` + **`/opt/homebrew/opt/wxwidgets@3.2/...`** **(INS)** | **`@rpath`** deps in bundle **(INS)** |
| wx **dev** headers | **Not** in `_cb_install`; maintainer build uses **Homebrew** `wx-config` **(INS)** | **Absent** |

**`make_cb_app_bundle.sh` (S)** copies `share/codeblocks` and plugin **dylibs** from `$PREFIX`; it does **not** copy `include/codeblocks` or wx headers into the bundle **(S)** — consistent with **(INS)**.

#### SDK feasibility answers **(gate for architecture — feasibility retained)**

| Q | Answer | Tag |
|---|--------|-----|
| **A.** Complete usable SDK in app today? | **No** | **(INS)** |
| **B.** Missing components? | **(1)** Full **`include/codeblocks/**`** (+ tinyxml, wxscintilla, scripting includes per `codeblocks.pc.in` **(S)**). **(2)** wx **3.2** dev headers + **`setup.h`** matching bundled dylibs. **(3)** Link/include **metadata** (version **2.26.0** **(S)** `cbplugin.h`, arch **arm64**, `Frameworks` paths, `@rpath` rules **§3.8**). | **(INS)+(S)** |
| **C.** Can CB headers/metadata be collected at maintainer build? | **Yes** — into **`templates/wizard/plugins/sdk/`** **§3.10** from **`make install`** + wx build inputs **(S)+(I)**. | **(I)** |
| **D.** wx dev headers required? | **Yes** for templates using **`sdk.h`** **(S)**. | **(S)** |
| **E.** Ship wx headers to students? | **Yes (P)** — in wizard **`sdk/`** tree → **`CopyFiles`** to project; same wx build as **`Frameworks`** **(INS)**. | **(P)** |
| **F.** wx in wizard resources? | **LGPL** attribution **(I)**; size in `share/` **(I)**; **M1** verifies **smallest complete** set for supported templates **(P)**. | **(I)** |
| **G.** Student build without Homebrew? | **After M1+M3**, **yes** **(P)** — project **`sdk/`** + host **`Frameworks`** only. | **(P)** |
| **H.** SDK tied to distribution build? | **Yes** **(P)** — **`metadata/`** identity + host **`Frameworks`** from same distribution; **§3.9**. | **(P)** |
| **I.** Enough in inspected app for compile today? | **No** — no wizard **`sdk/`** yet **(INS)**; **M1** generates tree; **M3** copies via **`CopyFiles`**. | **(INS)** |

**Architectural gate (P):** **SDK resource directory + `Wiz::CopyFiles`** **§3.10** — **no** `wiz.cpp` changes for extraction **(P)**. Student defaults exclude `_cb_install`, source tree, Homebrew, downloads.

### M0.1 — Current signing configuration **(INS 2026-12-18)+(S)**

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

**Independently signed code / ad-hoc plugins:** With **Hardened Runtime off**, macOS is **more permissive** than a future notarized host **(I)**. **Whether a user-local ad-hoc plugin actually loads** is **not** established by inspection alone — **runtime proof is M2** **(R)**, not M0.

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
- **Do not** require maintainer signing identity or **re-signing `CodeBlocks.app`** for the **default user-local** workflow **(P)**.
- **Global install** (mutating `CodeBlocks.app`): modifying the bundle may invalidate signatures; **do not** prescribe blind `codesign --force --deep --sign -` on the whole app **(P)** — nested **GDB** uses **`com.apple.security.cs.debugger`** (`osx/gdb.entitlements` **(S)**); any future global-install signing procedure must **preserve nested entitlements** and be **separately verified** **(R)**.

### M0.4 — Dynamic library resolution (host vs bundled plugins) **(INS)+(S)+(I)**

**Distributed host** (`CodeBlocks.app`) **(INS):**

| Binary | Key load commands |
|--------|-------------------|
| `MacOS/codeblocks` | `LC_RPATH` → `@executable_path/../Frameworks`; deps `@rpath/libcodeblocks.0.dylib`, `@rpath/libwx_*-3.2.dylib` |
| `Frameworks/libcodeblocks.0.dylib` | `LC_ID_DYLIB` → `@rpath/libcodeblocks.0.dylib`; pulls wx via `@rpath` |
| Bundled `Resources/.../plugins/libAstyle.dylib` | `LC_ID_DYLIB` → `@loader_path/libAstyle.dylib`; **loads** `@rpath/libcodeblocks.0.dylib`; **`LC_RPATH`** → `@loader_path/../../../../Frameworks` (resolves to `Contents/Frameworks` **only** from the in-bundle plugin directory **(INS)**) |

**Source of in-bundle plugin rpath:** `make_cb_app_bundle.sh` L382–L391 **(S)**.

**`_cb_install` / Homebrew** **(INS)** — **rejected** for student/runtime acceptance: absolute `/…/_cb_install/…` or `/opt/homebrew/…` in `LC_LOAD_DYLIB` **(P)**.

**Link model (build time) (P):** compile against **project `sdk/`** (from **`CopyFiles`** **§3.10**); link **host** `CodeBlocks.app/Contents/Frameworks/*.dylib`; emit **`@rpath/…`** per host **(INS)**; **no** Homebrew / `_cb_install` rpaths **(P)**.

**Runtime resolution for user-local plugins:** see **§3.8** (authoritative). **Do not** copy the in-bundle-only `@loader_path/../../../../Frameworks` recipe as the sole strategy for user-local install **(P)**.

**M1/M2 Mach-O acceptance** must inspect **full** relevant load commands (`otool -l`: `LC_LOAD_DYLIB`, `LC_ID_DYLIB`, `LC_RPATH`), not merely presence of `@rpath` in `otool -L` **(P)**.

### M0.5 — SDK distribution **(P)** — informed by **§3.0**, **§3.10**

| Approach | Role in v4.11 |
|----------|----------------|
| **Build-generated `sdk/` resource tree** + **`Wiz::CopyFiles`** | **Selected (P)** — **M1** populates **`templates/wizard/plugins/sdk/`**; **M3** copies into project |
| **Archives, compression, extraction APIs** | **Rejected (P)** |
| **Source / `_cb_install` / Homebrew** | **Maintainer inputs only** — not in generated `.cbp` **(P)** |
| **In-app compile headers / separate SDK install** | **Rejected (P)** |

**M1 resource tree (P)** — **smallest complete** set for **supported plugin templates** (not a hand-maintained per-file list; prefer installed header groups **§3.10**):

1. Required **Code::Blocks** public + transitive SDK headers (**S)** `src/include/Makefile.am`, `codeblocks.pc.in` — **M1** proves via template compile.
2. Required **wx** dev headers + **`wx/setup.h`** from the wx build behind bundled dylibs **(P)**.
3. Required third-party headers exposed through the SDK **(R)** during **M1**.
4. **`metadata/`**: SDK **2.26.0**, distribution build/revision identity **§3.9**, arch, wx config, compiler defines, linker policy **§3.8** — **no** maintainer absolute paths **(P)**.

**Exclude (P):** full source tree, full Homebrew prefix, runtime dylibs, unrelated wx tools. **Students:** project **`sdk/`** + host **`Frameworks`** only.

### M0.6 — M0 acceptance criteria **(architecture only)**

**M0 is accepted when** the following are **recorded and agreed**. **M0 does not require successful plugin execution.**

| # | Criterion |
|---|-----------|
| M0-A | Inspection table §M0.1 complete for **`/Applications/CodeBlocks.app`** **(INS)** or commands documented |
| M0-B | Future host entitlement strategy documented (§M0.2) with security note |
| M0-C | Plugin signing policy (§M0.3) chosen |
| M0-D | Dyld strategy (§3.8) defined; uncertainties listed; in-bundle-only rpath **not** assumed for user-local plugins |
| M0-E | **Build-generated SDK resource tree** + **`Wiz::CopyFiles`**; maintainer-only source paths **(§M0.5, §3.10)** |
| M0-F | **User-local install** default **(§3.7)**; global in-app install **advanced/manual only** |
| M0-G | **Minimal runtime experiments** specified for **M1/M2** **(E)** — see §3.8 and §13 |
| M0-H | **§3.0** accepted; **§3.10** install path + **`CopyFiles`** provisioning agreed; **M1** scope (**smallest complete** header set) agreed **(INS)** |

**Not M0 gates:** **E2** (user-local load after restart) → **M2** **(R)**. **E1** → **M1** **(R)**.

**Deferred experiments:** **E3** — HR + `disable-library-validation` on notarized host **(maintainer-only, post-v4.11 packaging)**.

### M0 acceptance record

| Field | Value |
|-------|--------|
| **M0 status** | **ACCEPTED** |
| **Date** | **2026-12-21** |
| **Approved architecture** | Build-generated **`templates/wizard/plugins/sdk/`**; project provisioning via existing **`Wiz::CopyFiles`** **(S)**; no **`wiz.cpp`** SDK extraction changes; link host **`Frameworks`**; policies **§3.7–§3.9**, **§7**, **§8** |
| **M1** | **Authorized — NOT STARTED** |
| **Out of scope** | DMG/release packaging; modifying inspected **`/Applications/CodeBlocks.app`**; plugin build/run during planning |

**Criterion check (M0-A … M0-H):** all eight satisfied by sections **§M0.1–§M0.9**, **§3.10**, **§3.7**, **§3.8**, and milestone **§13** as revised **2026-12-21**.

### M0 milestone record (matrix)

| Field | Content |
|-------|---------|
| **Objective** | Architecture acceptance: signing, HR policy, dyld, **§3.10** SDK resource tree + **`CopyFiles`**, **install policy** |
| **Status** | **ACCEPTED 2026-12-21** |
| **Files** | This plan §3; `resources/plugins/Makefile.am`; `wiz.cpp` `CopyFiles`; `make_cb_app_bundle.sh`; `osx/gdb.entitlements`; `code_signing.md` |
| **Dependencies** | None |
| **Acceptance** | **M0-A … M0-H** **(§M0.6)** — met |
| **Verification** | Read-only inspection **(INS)** + this acceptance record |
| **Exclusions** | No implementation; no runtime plugin proof |

### M0.7 — Installation policy **(§3.7)** **(P)+(S)**

**Default Run install (macOS and product direction):** **user-local**, `forAllUsers = false` in **`InstallPlugin`** terms **(S)** (`pluginmanager.cpp` L278–L282).

| Item | Path **(S)** `configmanager.cpp` |
|------|----------------------------------|
| **Config / user data root** | `GetUserDataFolder()` — macOS: `wxStandardPaths::GetUserDataDir()` **(S)** L563–L580 (typically `~/Library/Application Support/<app>/`; Code::Blocks uses this for `config_folder`) |
| **`data_path_user`** | `config_folder + "/share/codeblocks"` **(S)** L1519–L1529 |
| **User plugins directory** | `data_path_user + "/plugins"` — created at startup **(S)** L1537; returned by `GetFolder(sdPluginsUser)` **(S)** L540 |
| **User manifest / resources** | `resourceDir = GetFolder(sdDataUser)` = **`data_path_user`** **(S)** L281, L315–L317 — **`PluginName.zip`** extracted to **`…/share/codeblocks/PluginName.zip`** |

**Illustrative macOS layout (derive at runtime via `ConfigManager`, do not hard-code home):**  
`<GetUserDataFolder()>/share/codeblocks/plugins/<Plugin>.dylib`  
and  
`<GetUserDataFolder()>/share/codeblocks/<Plugin>.zip`.

**Path naming note (S)+(R):** `SetAppName("codeblocks")` (`app.cpp` L632) drives `wxStandardPaths::GetUserDataDir()` on macOS. The support-directory basename may be **`codeblocks`**, not **`Code::Blocks`**, on disk — confirm during **M2** on the distributed app. Windows uses `%APPDATA%\CodeBlocks` explicitly **(S)** L568–L570.

**Discovery:** `MainFrame::ScanForPlugins()` scans **user** `plugins/` **before** global **(S)** `main.cpp` L1502–L1509 — user-local installs are picked up on **restart** without touching `CodeBlocks.app`.

**Global (in-app) install:** `forAllUsers = true` → `sdPluginsGlobal` / `sdDataGlobal` **(S)** L273–L276 — e.g. `Contents/Resources/share/codeblocks/plugins/` on macOS **(S)** L1486–L1500. **Not** the default Run workflow **(P)**. Exposed only via **manual** **Environment → Plugins → Install** checkbox **(S)** `pluginsconfigurationdlg.cpp` L262–L263 or maintainer docs.

**Normal workflow does not modify `CodeBlocks.app`, does not require admin rights, does not re-sign the app bundle** **(P)**.

### M0.8 — Dyld strategy for user-local plugins **(§3.8)** **(S)+(I)+(E)**

| Fact **(S)/(INS)** | Implication |
|--------------------|-------------|
| Host **`codeblocks`** has `LC_RPATH` `@executable_path/../Frameworks` **(INS)** | While the **host** runs from `Contents/MacOS`, **`@executable_path/../Frameworks`** resolves to bundled **`Frameworks`**. |
| In-bundle shipped plugins use `LC_RPATH` `@loader_path/../../../../Frameworks` **(INS)** | Valid **only** when the dylib lives under **`…/Contents/Resources/share/codeblocks/plugins/`** — **four** `..` segments reach **`Contents`**, then **`Frameworks`**. |
| User-local plugin path is **outside** the `.app` bundle **(P)** | **`@loader_path/../../../../Frameworks` from user `plugins/` does not reach `CodeBlocks.app/Contents/Frameworks`** **(I)** — **reject** that path as the **only** rpath for user-local plugins. |

**Requirements (P):**

- Dependencies must link as **`@rpath/libcodeblocks.0.dylib`** (and wx **`@rpath/…`** as needed), matching **`Frameworks`** install names **(INS)** — not absolute Homebrew/`_cb_install` paths.
- **Hypothesis (I):** add plugin **`LC_RPATH`** `@executable_path/../Frameworks` so that, when the **host executable** loads the plugin from user data, dyld resolves **`@rpath`** against the **running app’s** `Frameworks` directory (same token the host uses).
- **Alternative hypothesis (I):** host **`LC_RPATH`** alone may suffice for some dependency graphs without plugin rpath — **do not assume**; verify in **M2**.
- **Optional post-link** `install_name_tool -add_rpath` on the **plugin dylib only** to record the chosen strategy **(P)** — never patch **`CodeBlocks.app`**.

**Smallest experiments:**

| ID | Milestone | Procedure | Pass if **(R)** |
|----|-----------|-----------|-----------------|
| **E1** | **M1** | Build minimal off-tree dylib with SDK link metadata; **`otool -l`** full `LC_*` review | Only `@rpath` (and system) deps; **no** `/opt/homebrew`, `_cb_install`, or maintainer-tree absolutes; rpath entries documented |
| **E2** | **M2** | Ad-hoc sign plugin; **user-local filesystem layout** (not **`InstallPlugin` API**); **restart** unchanged `CodeBlocks.app`; tool action visible | dyld loads plugin; manifest via `LocateDataFile` **(S)** |

**If E2 fails:** stop before **M3** wizard work; revisit §3.8 link flags, signing, SDK version, arch **(P)**.

### M0.9 — Host-bound SDK and compatibility **(§3.9)** **(P)+(S)**

- **Compile-time** headers: **project `sdk/`** copied from wizard **`templates/wizard/plugins/sdk/`** via **`CopyFiles`** **(P)**.
- **Link/runtime:** host **`Contents/Frameworks`** — **no** mixing SDK resource from distribution **A** with another app’s **`Frameworks`** **(P)**.
- **Wizard** uses **running** install (`ConfigManager::GetExecutableFolder` **(S)**) or browse **`CodeBlocks.app`** for **link** paths only **(P)**.
- If wizard **`sdk/`** resource directory is **missing**, error **“plugin development SDK not included in this distribution”** — **no** `$(#cb)`, `_cb_install`, Homebrew, network **(P)**.

**Recorded at generation (M3) (P):**

| Field | Use at plugin build |
|-------|---------------------|
| **SDK resource identity** (`metadata/`) | Match headers to distribution that built the resource tree |
| **Host `CodeBlocks.app` path** | Link `…/Contents/Frameworks/*.dylib` |
| **SDK version** (`PLUGIN_SDK_VERSION_*` **(S)** `cbplugin.h`) | Manifest / registration |
| **Distribution build/revision identity** | Compare to selected host — **mismatch → fail build** **(P)** |

**SDK_VERSION** alone does not guarantee ABI **(I)**. **No** compatibility service **(P)**. **M3** / **§15**.

### 3.10 — SDK resource directory, installation, and project generation **(P)+(S)**

**Sequence (P):** maintainer build → collect headers/config into **`sdk/`** under plugin wizard resources → `make install` → bundle rsync → student wizard → **`CopyFiles`** → project **`sdk/`** → build → optional Run install → restart.

#### Installed layout (illustrative — names **M1** detail)

```text
templates/wizard/plugins/
  wizard.script
  wizard.xrc
  templates/
  sdk/
    codeblocks/
    wx/
    metadata/
```

**Generation (M1):** collect from **actual** build inputs (install prefix header groups, wx include dir + **`setup.h`**, defines). **No** hardcoded wx version, Homebrew paths, `_cb_install`, maintainer home, or `CodeBlocks.app` path in generated projects **(P)**.

**Smallest complete set (P):** everything required to compile **supported plugin templates**; prefer configured **include directory groups** over fragile per-file lists; **M1** must compile templates from a **manual `CopyFiles`-equivalent** copy of the tree; completeness over saving a few MB **(P)**.

#### Existing infrastructure **(S)** — selected, no `wiz.cpp` changes for SDK **(P)**

| Step | Mechanism |
|------|-----------|
| Install | `resources/plugins/Makefile.am` — extend install rules so **`sdk/**`** ships with wizard assets (**M1**) |
| Prefix path | `$PREFIX/share/codeblocks/templates/wizard/plugins/sdk/` |
| App bundle | `make_cb_app_bundle.sh` rsync `share/codeblocks/` → `Contents/Resources/share/codeblocks/` **(S)** L104–L107 |
| Project copy | **`Wiz::CopyFiles`** **(S)** `wiz.cpp` L823–L877 — `srcdir` e.g. **`plugins/sdk`** relative to `templates/wizard/` |

**Rejected (P):** archives/compression; tar/unzip in wizard; new Squirrel extract bindings; SDK-specific **`wiz.cpp`** changes; external helpers.

**If M1/M3 hit a real `CopyFiles` limitation:** document at that milestone and reassess — **no** planned workaround here **(P)**.

#### Generated project **(M3)**

```text
MyPlugin/
  MyPlugin.cbp
  MyPlugin.cpp / .h
  manifest.xml
  sdk/          # same structure as wizard sdk/ subset
    codeblocks/
    wx/
    metadata/
```

Compile from **`sdk/`** only (plus system SDK); link host **`Frameworks`** **§3.8**; **no** runtime dylibs in project **(P)**.

#### Implementation artifact scope **(P)**

| Artifact | Role |
|----------|------|
| `_cb_install` | Maintainer **`make install`** prefix — **source** for **M1** collection |
| `/Applications/CodeBlocks.app` | **INS 2026-12-21** reference — **do not modify** |
| **Staging `CodeBlocks.app`** | Repo-built bundle for **M2+** — includes wizard **`sdk/`** after **M1** |
| **Release DMG** | **Out of project implementation scope** — not an acceptance prerequisite |

**macOS (v4.11):** SDK resource tree + **`CopyFiles`** **§3.10**. **Win/Linux:** existing wizard paths unchanged in v4.11; parity with the product acceptance principle **§17** is **v4.11.1** / **v4.11.2** work — gate any future changes with platform checks **(P)**.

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
- **`UninstallPlugin`** — filesystem removal + `UnloadPlugin` (L373+, L453).

**Student workflow:** files installed while IDE may be open, but **new code activates only after restart** **(P)** — not via hot reload.

### 4.3 Execute

`ExecutePlugin(name)` → tool plugin `Execute()` (L1333–L1347).

### 4.4 `InstallPlugin` — live unload/load **(S)** (Run must not use wholesale)

**Confirmed (S):** `PluginManager::InstallPlugin` **(L221–L370)** is **not** filesystem-only.

| Step | Behaviour **(S)** |
|------|-------------------|
| Replace existing name | **`UninstallPlugin`** **(L267)** → **`DetachPlugin`** + **`UnloadPlugin`** **(L442–L453)** in the **running** IDE |
| After extract | **`ScanForPlugins`** + **`LoadAllPlugins`** **(L352–L353)** — **attaches** plugin **in-session** |
| UI | **`cbEVT_PLUGIN_INSTALLED`** **(L365–L367)** |

**v4.11 Run (P):** must **not** call **`InstallPlugin`** (or equivalent that triggers **`LoadAllPlugins`**) if the IDE is running. **M4** should reuse **`.cbplugin` extract / path layout** from **`InstallPlugin`** **(L286–L346)** or duplicate that **file copy** logic — **filesystem install to user-local dirs only**, then **restart** prompt.

**Manual **Environment → Plugins → Install**** remains the existing UI path **(S)** (may live-load — **out of scope** to change for v4.11).

---

## 5. Live reload — out of scope **(P)**

Earlier drafts required in-process load/replace from the project output directory. **Dropped for v4.11.** Unloading third-party C++ inside a running IDE remains high-risk **(I)**; restart after install is the supported model.

---

## 6. Install layout on Run **(S)+(P)**

**Authoritative destination:** **§3.7** (user-local default).

On Run → **Yes**, file layout must match **`InstallPlugin`** with **`forAllUsers = false`** **(S)** (`pluginmanager.cpp` L278–L282, L286–L318):

- **`PluginName.dylib`** → user **`plugins/`**
- **`PluginName.zip`** → user **`share/codeblocks/`**

| Platform | User-local roots **(S)** |
|----------|--------------------------|
| **macOS** | Under `data_path_user` **(§3.7)** — e.g. `~/Library/Application Support/Code::Blocks/share/codeblocks/…` |
| **Windows** | `%APPDATA%\CodeBlocks\share\codeblocks\…` pattern **(S)** L568–L570, L1519–L1529 |
| **Linux** | XDG user data + `/share/codeblocks` **(S)** L1520–L1527 |

**macOS signing (default workflow):** ad-hoc **`codesign --force --sign -`** on the **plugin dylib** only **(P)** — **not** the app bundle. **Build** may sign the project-tree dylib (**(S)** `plugins/wizard.script` post-build); **Run → Yes** always signs again on the **user `plugins/` copy after `wxCopyFile`** (**§8.2.1**).

---

## 7. Build and Run integration **(S)+(P)**

**Build:** project **`sdk/`** **§3.10**; host **`Frameworks`** link **§3.8**; `-DBUILDING_PLUGIN`; post-build manifest + **`.cbplugin`**; ad-hoc sign macOS **(P)**; **§3.9** identity **(M3)**.

**Run constraints (P):** confirmation → optional **user-local file install** → **restart**; **no** `LoadPlugin` / `UnloadPlugin` / `AttachPlugin` / `DetachPlugin` during Run **(S)** §4.4.

**Investigation order (M4):**

| Candidate | Notes |
|-----------|--------|
| **Filesystem install mirroring `InstallPlugin` extracts** | Copy dylib + zip (+ icons) to **`sdPluginsUser` / `sdDataUser`** **(S)** L278–L317 **without** `ScanForPlugins`/`LoadAllPlugins` **(S)** L352–L353. May share **`ExtractFile`** helpers **(S)**. |
| **`.cbplugin` from build output** | Wizard already builds `.cbplugin` **(S)** — unpack to user-local paths on Run → Yes. |
| **`PluginManager::InstallPlugin` as-is** | **Rejected for Run** while IDE runs — live detach/unload/load **(S)** §4.4. |
| **Scripting `InstallPlugin`** | Calls full **`InstallPlugin`** **(S)** `sc_globals.cpp` L251–L253 — **same rejection**. |
| **`cbRunner` / `PluginMacInstallRunner`** **(M4 shipped)** | Confirmation dialog; transactional **`wxCopyFile`** install **§8.2**; **`codesign` on installed dylib after dylib copy** **§8.2.1**; restart prompt — **(S)** `pluginmacinstallrunner.cpp` |

**Compiler hook point if needed:** `CompilerGCC::RunActiveProjectAfterPrepare` (`compilergcc.cpp` L2392–L2504) **(S)** — same family as `AvrFirmwareRunner`.

**Out of scope for default Run:** `HostApplication` second IDE **(S)**; **global** install without explicit advanced action **(P)**.

---

## 8. Failure, recovery, and safe plugin replacement **(P)**

### 8.1 Failure cases

| Case | Behaviour **(P)** |
|------|-------------------|
| Build / link fails | No install; previous installed plugin unchanged |
| User declines install on Run | No file copies |
| Copy or sign fails | Log error; do not claim success; **no partial orphan** (see §8.2) |
| Plugin fails at next startup | `try_to_activate` / **--safe-mode** **(S)** |
| SDK missing in app | Wizard/build fails fast with clear message **(§3.9)** |

### 8.2 Transactional plugin installation **(P)+(R)**

A Run install comprises **related artifacts**: native **dylib**; **`PluginName.zip`** (manifest); optional **icons** and **manifest extras** **(S)** `pluginmanager.cpp` L286–L346.

**Invariant (P):** either the **complete new version** is installed, or the **previous complete version** remains available. **No** mismatched dylib vs zip after failure or interruption.

| # | Requirement |
|---|-------------|
| T1 | **No** live unload/reload/attach/detach on Run **(P)** §4.4 |
| T2 | **Transactional** update: backup **`.cbrollback`**, direct **`wxCopyFile`** to final paths, rollback on failure **(S)** **`PluginMacInstallRunner`** — no **`.cbstaging`** + **`wxRename`** finalize step (**§8.2.1**) |
| T3 | **macOS Run install:** **`wxCopyFile`** build-output dylib → user **`plugins/`**, then **`codesign -s -`** on that **installed path**, then copy manifest **`.zip`** **(P)+(S)** — see **§8.2.1** (supersedes early M4 sketch: sign-then-**`.cbstaging`**-rename) |
| T4 | **First-time install failure:** **no** partial plugin tree left behind **(P)** |
| T5 | **Update failure:** prior **complete** install usable after **restart** **(R)** |
| T6 | **New version active only after restart** **(P)** |
| T7 | **Windows DLL locking** — deferred **v4.11.1** **(I)** |

**Acceptance:** **§15.2** (install failure matrix).

### 8.2.1 Run install: copy dylib, then `codesign` (wxWidgets) **(S)+(U)**

**Shipped order** in **`PluginMacInstallRunner::InstallUserLocalPlugin`** (`pluginmacinstallrunner.cpp`):

1. Copy build-output **`.dylib`** with **`wxCopyFile`** into **`ConfigManager::GetFolder(sdPluginsUser)`** (existing file moved aside via **`wxRename`** or **`wxCopyFile`** + remove).
2. **`AdHocSignDylib(dstDylib)`** — **`/usr/bin/codesign --force --sign -`** on the **installed** path (not the project build folder).
3. On sign failure: remove the new dylib and roll back the prior install if any.
4. Copy **`PluginName.zip`** to **`sdDataUser`**; on zip failure, remove the new dylib and roll back.

**Why sign after copy (not only on the build tree):**

| Topic | Fact **(S)/(U)** |
|-------|------------------|
| **Loader path** | At next startup dyld maps the dylib under the user **`plugins/`** tree **(§3.7)**. Run install therefore ad-hoc-signs **that destination file** after the copy succeeds. |
| **Early M4 prototype** | First **`PluginMacInstallRunner`** signed **`srcDylib`**, staged copies as **`*.cbstaging`**, then **`wxRename(staging → final)`** (git **`6d054c2969`** / **`a3be8f1e1c`**). |
| **IDE failures** | In practice **(U)**: **`wxRename`** from **`.cbstaging`** to the final name failed (**“Could not install plugin dylib”**, **`wxSysErrorMsg()`** on rename) while copying to the destination path worked; install could leave a dylib without a matching zip or never complete the rename. |
| **Current install I/O** | Dropped **`.cbstaging`** finalize; **`InstallFileCopy`** writes the **final** path with **`wxCopyFile`**; rollback uses **`wxRename`** with **`wxCopyFile`** fallback (**`4b36ed65be`**, **2026-12-22**). |
| **`codesign` from wx** | Shell-string **`wxExecute("codesign …")`** could return **-1** (“tool could not be started”). Shipped code uses **`wxExecute(argv, wxEXEC_SYNC \| wxEXEC_NODISABLE, wxProcess)`** with **`argv[0] = /usr/bin/codesign`** (same **`RunArgvSync`** pattern as **`/usr/bin/zip`** for manifest archives). |

**Build vs Run signing:** Generated projects still run post-build **`codesign`** on the **project-tree** dylib **`(S)`** `wizard.script`. That does **not** replace **T3**: Run install re-signs the **profile copy** so the signature is applied to the bytes dyld will load from **`sdPluginsUser`** after the wx file copy.

---

## 9. Windows / Linux notes **(I)** — deferred **§17**

v4.11 **does not** ship Win/Linux plugin-wizard acceptance. Existing upstream-style paths (`$(#cb)`, **`pkg-config`**, **`devel*`** links — **§11.4**) remain as **(S)** background for **v4.11.1** / **v4.11.2** investigation.

**Product goal (all platforms, future):** a user with a **downloaded distribution** can create, build, and install a plugin using IDE-shipped resources, without a source checkout or separate CB SDK **(P)** — see **§17** and [versioning_plan_v4_11_1.md](versioning_plan_v4_11_1.md) / [versioning_plan_v4_11_2.md](versioning_plan_v4_11_2.md).

---

## 10. Wizard template demos **(P)**

**Product intent:** A first-time plugin author should get a **working, visible** sample for **every facet the wizard exposes**—plugin **kind**, optional **UI hooks**, and optional **configuration**—not empty bodies, `NotImplemented` stubs, or silent no-ops. Demos stay **elementary** (one message box, one checkbox, one fictional file extension) but must be **exercisable** after **Build → Run → restart** without editing generated code (**§4** step 7, **§15**).

**Implementation home:** `src/plugins/scriptedwizard/resources/plugins/templates/*`, conditional blocks in `wizard.script` (`HandleDirectiveAll`, `GenerateSource`, MIME sample generation). Reinstall wizard assets via **`make install`** / app bundle **(§14)** after template changes; existing student projects must be regenerated or merged manually.

### 10.1 Plugin kind (type combobox)

| Wizard index | Kind | Base class | Elementary demo (always in template) |
|--------------|------|------------|----------------------------------------|
| **0** | Generic | `cbPlugin` | See **§10.2** — at least one UI hook is enabled by default if the author selects nothing **(S)** `wizard.script` `OnEnter_PluginOptions` / `OnLeave_PluginOptions`. |
| **1** | Tool | `cbToolPlugin` | **`Execute()`** → `cbMessageBox` hello (`tool_template.cpp`). Invoked from **Plugins** menu / tool list after install. |
| **2** | MIME handler | `cbPlugin` + file hooks | Registers fictional extension **`.cbplugdemo`**; **`OpenFile`** shows hello plus file contents (`mime_template.cpp`). Ships **`sample.cbplugdemo`** and **`MIME_PLUGIN_DEMO.txt`**. |
| **3** | Project wizard | `cbPlugin` + `ScriptingHook` | **`GetCount()`** / **`Launch()`** create a minimal **Hello world** console **`.cbp`** (`wizard_template.cpp`) — no multi-page wizard UI in the sample. |

### 10.2 Generic — optional UI hooks **(Plugin options page)**

When type **Generic** is selected, the author can tick **Creates menu entries**, **Creates module menu entries**, and **Creates toolbar entries** (`chkHasMenu`, `chkHasModuleMenu`, `chkHasToolbar`). Each selected hook gets a small **Hello demo** (`generic_template.cpp` / `.h`):

| Option | Where to try it after restart |
|--------|-------------------------------|
| Main menu | **Plugins → … → Hello demo** (`MenuItemsManager`) |
| Module menu | Project tree **right-click** → hello entry (`mtProjectManager`) |
| Toolbar | Main toolbar **Hello demo** button |

If the author leaves **all** UI hooks off (and does not enable configuration), the wizard **forces main menu** on so the generic kind still has one visible path **(S)**.

### 10.3 Configuration — optional **Provides configuration dialog**

When **`chkHasConfig`** is set (disabled for **wizard** type only **(S)**):

| Surface | Demo behaviour | Persistence |
|---------|----------------|-------------|
| **Settings → Environment** | Panel titled `[PLUGIN_TITLE]`; checkbox **Demo checked** | `ConfigManager` namespace `[PLUGIN_NAME]`, key `/demo_checked` |
| **Project → Properties** (plugin tab) | Same checkbox **Demo checked**, per active **`.cbp`** | `ConfigManager` keyed by project fingerprint (`plugin_config_demo.cpp` appended by `GenerateSource`) |

**Constraint (P):** Generated **off-tree** `.dylib` plugins must **not** call TinyXML on `cbProject::GetExtensionsNode()` from plugin code (host/plugin TinyXML boundary); the project-tab demo therefore uses **ConfigManager**, not `<Extensions>` in the `.cbp`. Production plugins built **in-tree** (contrib) may still use extensions the way **EnvVars** does **(S)**.

### 10.4 Acceptance (demo coverage)

| Check | Pass criterion **(U)** |
|-------|-------------------------|
| Tool project | After restart, run tool → message box |
| Generic project | Every **enabled** hook shows hello; default generic project shows main menu without extra wizard clicks |
| MIME project | Double-click **`sample.cbplugdemo`** in tree → dialog with hello + file text |
| Wizard project | **File → New → …** entry runs → folder/name prompts → new console project builds |
| Config enabled | Environment and project property tabs show checkbox; **OK** persists and reloads without crash |

**Non-goals:** polished UX, localization beyond `_()` markers, or teaching advanced SDK topics—the demos exist so authors can **see which API fired** before replacing sample code.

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
| **`to_codeblocks_wx28` … `to_codeblocks_wx33`** | **Legacy** — devel-tree / second-IDE workflow **(S)** — **remove from macOS student wizard (P)** |

Virtual target **`All`** rebuilds all six variants — **retire on macOS (P)**.

**Development-tree separation (P):** `_cb_install`, `output_33_64` (Windows), `$(#cb)/devel*`, and **`to_codeblocks_*`** are **maintainer/staging** paths — **not** end-user wizard targets. In-tree plugins continue using existing **Makefiles** / `.cbp` **(S)**. v4.11 **macOS** changes are **`PLATFORM_MAC`**-gated; Win/Linux behavioural changes belong to **v4.11.1** / **v4.11.2** after distribution investigation **(P)**.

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

**Pre–v4.11 gap (historical):** no single captured failing Windows/Linux wizard log in this plan **(I)**. macOS primary path verified **(U)** **§15.1.1**; Win/Linux investigation **§17**.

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

Wizard `PluginSettings.Type`: generic (0), tool (1), mime (2), wizard (3). **Intended visible demos per kind and option** are defined in **§10** (not only tool `Execute()`).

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

| Datum | From inspected installed app alone | From `_cb_install` / source build |
|-------|-------------------|-----------------------------------|
| SDK version | Running app logs / About | `cbplugin.h` |
| wx version | `otool -L` on `CodeBlocks.app/.../codeblocks` **(R)** | `wx-config --version` |
| `libcodeblocks` for link | Inside `Contents/Frameworks` after bundle **(I)** | `lib/libcodeblocks.dylib` + `.pc` |
| Compile headers | **Not in app (INS §3.0)** — wizard **`sdk/`** → **`CopyFiles`** → project **`sdk/`** **§3.10** | `include/codeblocks/` |
| wx dev headers | **Not in app** — in wizard **`sdk/wx/`** **§3.10** | Maintainer wx build **(INS)** |
| Link metadata | **Not in app** — **`sdk/metadata/`** + generated `.cbp` | `codeblocks.pc` |

#### 12.5.4 Release vs Debug **(I)**

Plugins should be built **Release** to match the **distributed application** unless using a **Debug** host from `devel` **(I)**. Debug plugin + Release host is **unsupported** without experiment **(E)**.

---

### 12.6 SDK distribution (product direction)

**Authoritative: §M0.5, §3.10.**

| Layer | Delivery **(P)** |
|-------|------------------|
| **Compile headers** | **`templates/wizard/plugins/sdk/`** → **`CopyFiles`** → **project `sdk/`** |
| **Libraries** | **Host** `Frameworks` at link time |
| **Maintainer** | `_cb_install` / configured wx — **M1** collection only |
| **Rejected** | Archives; in-app compile SDK; separate installer; download; macOS `$(#cb)` / `to_codeblocks_*` **(P)** |

macOS wizard uses **running host path** for **link** settings only; includes come from **`sdk/`**, not bundle headers **(P)**.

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

#### 12.7.5 Installed-plugin path **(S)+(P)**

**`InstallPlugin`** implements user-local **file layout** **(S)** but **live** load **(S)** §4.4. v4.11 **Run** uses **filesystem-only** install to the same destinations **(§6)** with user consent.

---

### 12.8 Install workflow summary **(P)**

**Primary:** §2 Build → §7 Run (optional copy) → restart. Failures §8.

**Also valid:** **Environment → Plugins → Install** using wizard-built **`.cbplugin`**.

**Wizard must not** silently copy into `CodeBlocks.app` on **Build** — only after explicit **Run** confirmation **(P)**.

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
| **Retire on macOS:** `to_codeblocks_*`, virtual `All`, **`to_devel`** | **Single** `default`/Release target **(P)** |

Simplest MVP: **one** Release target + correct post-build **(P)** — **no** devel-tree targets **(P)**.

---

### 12.10 Recommended wizard design (macOS)

#### 12.10.1 User inputs **(P)**

| Page | macOS change |
|------|----------------|
| Intro | **`CopyFiles`** wizard **`sdk/`** into project; link **installed** **`Frameworks`**; **no** external SDK **(P)** |
| Plugin options / info | **Unchanged** (type, name, metadata) |
| wx version | **Remove** obsolete choices — target is **host-bundled wx** (`Frameworks`), not Homebrew |
| Compiler | **Apple clang** (same as distributed app build) |
| **Run** | **M4:** **filesystem-only** install from **`.cbplugin`** / build artifacts (**§7**, **§4.4**); **`PluginInstallRunner` conditional**; no `HostApplication` **(P)** |
| **Host app / SDK** | Auto-detect **`CodeBlocks.app`** for include/link against `Contents/Frameworks` |

#### 12.10.2 Automatic discovery **(P)**

Priority order **(proposed)** — **installed distribution only (P)**:

1. **SDK resource:** `CopyFiles` from **`plugins/sdk`** (under `templates/wizard/`) **(S)** §3.10 **(M3)**.
2. **Host for link:** running IDE bundle → **`Contents/Frameworks`** **(S)**; browse if needed.
3. If **`sdk/`** resource **missing** → **error**; **no** `$(#cb)`, `_cb_install`, Homebrew, `pkg-config` on macOS **(P)** **§3.9**.

**Maintainers** building plugins **inside the Code::Blocks source tree** use existing **Makefiles** / `.cbp` — **not** this wizard path **(P)** *(historical wizard/`$(#cb)` investigation remains in §11)*.

Wx: **no `wx-config` on macOS student path** — link listed `@rpath` dylibs from `Frameworks` per **§3.8** **(P)**.

#### 12.10.3 Linker / install names **(P)** — aligned with M0.4

Generated projects must:

- Link against `…/CodeBlocks.app/Contents/Frameworks/libcodeblocks.0.dylib` and required `libwx_*` **at build time only**.
- Emit **`LC_LOAD_DYLIB`** install names `@rpath/libcodeblocks.0.dylib` (and required wx **`@rpath/…`**); plugin `LC_ID_DYLIB` `@loader_path/…`; plugin **`LC_RPATH`** per **§3.8** (not in-bundle-only `@loader_path/../../../../Frameworks` for user-local target) **(P)**.
- **Reject** `-rpath` pointing at `_cb_install`, `/opt/homebrew`, or user home build trees.

**Post-link:** `codesign --force --sign -` on the **build-output** dylib in the project tree (wizard post-build) **(§M0.3)**. **Run install** signs again on the **user `plugins/` copy after `wxCopyFile`** **(§8.2.1 T3)**.

#### 12.10.4 Preserve other platforms **(P)**

- Keep MSW branch logic intact (`wizard.script` L319–L410).
- Keep Linux `pkg-config` default path; only add `PLATFORM_MAC` blocks.

#### 12.10.5 Shared wizard infrastructure **(P)**

**`plugins/wizard.script`** + **`Makefile.am`** install of **`sdk/`** tree **(M1/M3)**. **No `wiz.cpp` changes** for SDK provisioning **(P)**.

---

### 12.11 Minimal example plugin (install-target reference)

#### 12.11.1 Choice **(P)**

**Type:** `cbToolPlugin` (wizard type index 1) — template `tool_template.cpp` / `.h`.

**Behaviour:** `Execute()` shows a **wxMessageBox** or **`Manager::Get()->GetLogManager()->Log`** with a fixed string — **no project mutation**.

**Alternative reference:** `DisplayEvents` **(S)** for manifest/load patterns; **do not** ship event-firehose as wizard default.

#### 12.11.2 Acceptance visibility **(R)**

User can invoke **Tools → Plugins → [Title]** (exact menu path **R** at implementation) and see the message/log line after **restart** following install — **§15**.

---

## 13. Implementation milestones **(M0–M5)**

Sequential: **M0 → M1 → M2 → M3 → M4 → M5**. **Stop after M2** if runtime proof fails.

### §13.1 Repository `osx/` scope **(2026-12-22 cleanup)**

During **M1–M4**, optional bash helpers lived under **`osx/`** (off-tree compile check, runtime E2 harness, wizard contract grep, Run-install layout mirror, one-off **`.cbp`** repair). They were **never** wired into **`make install`**, the app bundle, or the wizard — maintainer/QA convenience only.

**Removed from the repository** (acceptance records above still cite them historically):

| Former path | Role |
|-------------|------|
| `osx/m1-plugin-sdk-offtree-verify.sh` | M1 off-tree tool-plugin compile/link + Mach-O **E1** |
| `osx/m2-plugin-sdk-runtime-verify.sh` + `osx/m2-e2-execute.script` | M2 isolated user-data E2 load |
| `osx/m3-plugin-wizard-verify.sh` | M3 generated tree / metadata contract |
| `osx/m4-plugin-run-install-verify.sh` | M4 user-local dylib + zip layout |
| `osx/fix-macos-plugin-project.sh` | Repair legacy bloated **`.cbp`** files (pre disk-only **`sdk/`**) |
| `osx/install-plugin-wizard-into-app.sh` | Partial template rsync without full **`make install`** |
| `osx/check-user-plugin-install.sh` | Terminal dylib + zip check after Run |

**Retained (product / bundle):**

| Path | Role |
|------|------|
| **`osx/gdb.entitlements`** | Bundled GDB debugger entitlement (**`make_cb_app_bundle.sh`**) |
| **`src/plugins/scriptedwizard/resources/plugins/macos/verify-plugin-host-sdk.sh`** | Installed with wizard templates; **pre-build** in each generated macOS plugin project (**not** under top-level **`osx/`**) |

Ongoing / follow-up verification: **§15.1.1 B** (optional QA); full **§15.1** catalogue in a built **`CodeBlocks.app`**, or recover deleted helpers from git history if re-automating CI later.

### M0 — Architecture acceptance — **ACCEPTED 2026-12-21**

| Field | Content |
|-------|---------|
| **Objective** | Approve **SDK resource tree** + **`Wiz::CopyFiles`** **§3.10**; signing **§M0.3**; dyld **§3.8**; install **§3.7**; identity **§3.9** |
| **Status** | **COMPLETE** — acceptance record **§M0.6** |
| **Exclusions** | Implementation; plugin build/run |

### M1 — SDK resource generation — **COMPLETE 2026-12-21**

| Field | Content |
|-------|---------|
| **Objective** | Maintainer build collects **smallest complete** headers + **`metadata/`** into **`templates/wizard/plugins/sdk/`**; install via existing wizard **`Makefile.am`** **§3.10**. |
| **Implementation** | `generate-plugin-sdk-tree.sh`; `resources/plugins/Makefile.am` (`all-local` + `install-data-local`) |
| **Verification (historical)** | **`osx/m1-plugin-sdk-offtree-verify.sh`** **(R) PASS** during milestone — **removed** **§13.1** |
| **Dependencies** | M0 **accepted** |
| **Acceptance** | **(R) PASS** — prefix + bundle `sdk/`; off-tree **`M1ToolTest`** compile/link; **E1** arm64 + `@rpath` deps, no Homebrew/`_cb_install` in `otool -L`; metadata `25.03svn14090@14090`; wx from configured `wx-config` |
| **Exclusions** | `wizard.script`; Run; plugin load |

### M2 — Manual runtime proof **(feasibility gate)** — **COMPLETE 2026-12-21**

| Field | Content |
|-------|---------|
| **Objective** | Plugin built with **M1** **`sdk/`** copy → **E2:** sign → user-local install **§3.7** → restart **staging** app → visible tool action |
| **Implementation** | Isolated **`--user-data-dir`** staging; ad-hoc sign; user-local dylib + zip; restart load |
| **Verification (historical)** | **`osx/m2-plugin-sdk-runtime-verify.sh`** + **`m2-e2-execute.script`** **(R) PASS** — **removed** **§13.1** |
| **Dependencies** | M1 |
| **Acceptance** | **(R) PASS** — **`M2ToolTest`** from SDK copy; ad-hoc sign; dylib + zip under isolated **`--user-data-dir`**; host app fingerprint unchanged; log: load + **`M2_E2_PLUGIN_ATTACHED`** + **`ExecuteToolPlugin`** → **`M2_E2_EXECUTE_OK`** / **`M2_E2_EXECUTE_RC=0`** |
| **Notes** | Launch without **`--script`** (batch mode skips user plugins). Squirrel binding is **`ExecuteToolPlugin`**, not **`ExecutePlugin`**. |
| **Stop rule** | **E2 FAIL** → fix signing, ABI, SDK, dyld; **do not start M3** |
| **Exclusions** | Wizard |

### M3 — Wizard project generation — **COMPLETE 2026-12-21** (user-verified)

| Field | Content |
|-------|---------|
| **Objective** | **`CopyFiles`** wizard **`sdk/`** into project; configure **`.cbp`**; dylib + manifest + **`.cbplugin`**; **§3.9** identity checks |
| **Implementation** | `plugins/wizard.script` — macOS: **`GetFilesDir@sdk`**, **`SetupProjectMac`**, extension **`cb_plugin_wizard/macos`**; **`wiz.cpp`** batch overwrite via **`GetCopyFilesOverwriteBatch`**; **`CopyFiles`** copies **`sdk/`** on disk only (no SDK `<Unit>` entries in **`.cbp`**) |
| **Files** | `wizard.script`; `resources/plugins/macos/verify-plugin-host-sdk.sh`; `wiz.cpp` |
| **Dependencies** | M2 **PASS** |
| **Acceptance** | **(R) PASS** + user wizard smoke **(U)** |
| **Exclusions** | Run integration |

### M4 — Run integration — **COMPLETE 2026-12-21**

| Field | Content |
|-------|---------|
| **Objective** | **Build → Run → confirmation → optional user-local install → restart prompt** **(P)** |
| **Implementation** | **`PluginMacInstallRunner`** in `compilergcc` — **`InstallUserLocalPlugin`**: **`wxCopyFile`** dylib → **`sdPluginsUser`**, then **`/usr/bin/codesign`** (argv **`wxExecute`**) on **`dstDylib`**, then zip → **`sdDataUser`**; backup **`.cbrollback`** + rollback **(§8.2.1)**; confirm + error dialogs; no **`PluginManager::InstallPlugin`** |
| **Dependencies** | M3 |
| **Acceptance** | **(R) PASS** (milestone shell mirror, script **removed** **§13.1**); **(U) PASS** **2026-12-22** in IDE — Run **Yes** installs dylib + zip; restart loads plugin; Run **No** leaves user tree unchanged |
| **Exclusions** | Global in-app install on default Run; app bundle re-sign; live load while IDE runs |

### M5 — End-to-end acceptance and documentation — **COMPLETE (macOS) 2026-12-22**

| Field | Content |
|-------|---------|
| **Objective** | **§15** macOS workflow evidence; **§14** macOS wizard documentation |
| **Dependencies** | M4 |
| **Documentation** | **§14** — root **Wizards** index + per-template **`README.macos.md`** + **`Makefile.am`** pkgdata |
| **Acceptance** | Release-blocking macOS workflow **(U) PASS** **2026-12-22** (**§15.1.1 A**). Follow-up checks **§15.1.1 B** — not required for v4.11; not claimed PASS |
| **Out of v4.11 scope** | Windows/Linux wizard runtime regression — **v4.11.1** / **v4.11.2** **§17** |

---

## 14. Documentation **(R)**

macOS wizard documentation is **two-tier**: a single repository index and **one `README.macos.md` per macOS-registered wizard template folder**, shipped beside that wizard’s assets after `make install`.

### 14.1 Index — root `README.macos.md`

Section **## Wizards** in **`README.macos.md`** is the **authoritative link list** for students and maintainers browsing the git tree. It groups wizards the same way the IDE menu does (project, embedded, file, build-target) and links into template directories under:

`src/plugins/scriptedwizard/resources/<folder>/README.macos.md`

Wizards registered only on other platforms (**`config.script`** `PLATFORM` branches — e.g. DirectX, SDL 1, Win32 GUI, MSP430, TriCore, PowerPC) are **omitted** from the macOS index with a short footnote.

### 14.2 Per-wizard `README.macos.md`

| Aspect | Policy **(P)** |
|--------|----------------|
| **Filename** | **`README.macos.md`** only (macOS-specific; generic **`README.txt`** / **`info.txt`** in templates unchanged) |
| **Install location** | `CodeBlocks.app/Contents/Resources/share/codeblocks/templates/wizard/<folder>/README.macos.md` (same relative path as in the repository) |
| **Packaging** | Each wizard’s **`Makefile.am`** lists **`README.macos.md`** in **`dist_pkgdata_DATA`** (Fortran: one readme at **`fortran/README.macos.md`** covers **`fortran/app`**, **`lib`**, **`dll`**, and **`fortran/file`**) |
| **Depth** | **Minimal** by default: menu path (**File → New → …**), one-line purpose, default **Build** / **Run** expectation |
| **Extended** | **Code::Blocks plugin** (`plugins/`) and **AVR** (`avr/`) retain **full** macOS workflow text (SDK copy, host **`Frameworks`**, Run install, toolchain notes) — not duplicated in the root index |

**Registration set (macOS):** derive from **`src/plugins/scriptedwizard/resources/config.script`** `RegisterWizards()` — same folders as the **## Wizards** section in **`README.macos.md`** **(S)**. New wizards added for macOS should get **`README.macos.md`**, **`Makefile.am`** pkgdata entry, and an index link in the same change **(P)**.

### 14.3 Non-wizard macOS docs

Root **`README.macos.md`** still covers install, Console output, maintainer build, and points to **`code_signing.md`** / planning docs for advanced topics. Plugin wizard operational detail lives in **`plugins/README.macos.md`**, not in **`§14`** prose duplication.

**M5 documentation deliverable:** **§14.1–§14.2** **COMPLETE** **2026-12-22**. Content edits to individual wizard readmes are **out of scope** unless a later milestone explicitly requests them.

---

## 15. Acceptance tests **(R)**

**Host:** distributed **`CodeBlocks.app`** (unchanged by default workflow). **Install tree:** **user-local** **(§3.7)**.

**v4.11 release scope:** **§15.1.1 A** lists the agreed **release-blocking** checks (all satisfied **2026-12-22**). The full **§15.1** matrix below remains the broader acceptance catalogue; steps **2** (full Mach-O archive), **7**, and **8** / **§15.2.1** are **non-blocking follow-up** — **§15.1.1 B** — not v4.11 gates (not assigned to **v4.11.1** / **v4.11.2**).

### 15.1 Primary — macOS workflow

| Step | Action | Pass criterion | v4.11 release |
|------|--------|----------------|---------------|
| 1 | Wizard → new plugin project | **`sdk/`** via **`CopyFiles`**; builds without external SDK paths **(R)** | **Required** |
| 2 | **Build** | `.dylib` + zip + `.cbplugin` in output; **`otool -l`**: complete `LC_LOAD_DYLIB` / `LC_RPATH`; **no** forbidden absolutes **(R)** | **Follow-up** (build success covered in **§15.1.1 A**; full **`otool -l`** archive **§15.1.1 B**) |
| 3 | **Run → No** | User **`share/codeblocks/plugins/`** and zip **unchanged** | **Required** |
| 4 | **Run → Yes** | Dylib under user **`plugins/`** ( **`wxCopyFile`** ); zip under user **`share/codeblocks/`**; **installed** dylib ad-hoc signed **after** dylib copy **§8.2.1**; **`CodeBlocks.app` unchanged** **(R)** | **Required** |
| 5 | **Restart** Code::Blocks | Plugin loads; no safe-mode failure **(R)** | **Required** |
| 6 | Execute tool | Demo visible | **Required** |
| 7 | Edit; Build; Run → Yes; restart | Updated behaviour; **no** duplicate menus from live load **(R)** | **Follow-up** **§15.1.1 B** |
| 8 | Install failure matrix | **§15.2.1** **(R)** | **Follow-up** **§15.1.1 B** |

### 15.1.1 Acceptance evidence record (v4.11 closeout)

#### A. v4.11 release-blocking acceptance — **satisfied 2026-12-22**

| Criterion | Status | Evidence |
|-----------|--------|----------|
| Wizard generates usable macOS plugin project; project-local **`sdk/`** | **PASS** | **(U)** **2026-12-22**; **(R)** M3; M1/M2 SDK path |
| **Build** succeeds; plugin artifacts produced | **PASS** | **(U)** **2026-12-22** E2E (maps **§15.1** steps **1** + build portion of **2**) |
| **Run → No** — user install tree unchanged | **PASS** | **(U)** **2026-12-22**; M4 **(U)** |
| **Run → Yes** — user-local dylib + zip; copy then sign **§8.2.1** | **PASS** | **(U)** **2026-12-22**; M4 **(R)** historical mirror **§13.1** |
| **Restart** — plugin loads | **PASS** | **(U)** **2026-12-22** |
| Plugin tool **executes** | **PASS** | **(U)** **2026-12-22** |

**v4.11 (macOS):** **COMPLETE** on **§15.1.1 A** — no unmet release acceptance items.

#### B. Non-blocking follow-up verification (not performed unless noted)

Broader **§15.1** / **§15.2.1** checks retained for QA or future **(R)** logging. **Not** v4.11 release gates. **Not** assigned to **v4.11.1** / **v4.11.2**.

| Item | §15.1 / §15.2.1 | Status | Evidence |
|------|-----------------|--------|----------|
| Full **`otool -l`** on **wizard-generated** dylib (complete load-command review) | Step **2** | **PARTIAL** | **(R)** M1 **E1** on off-tree **`M1ToolTest`** only; **no** archived **`otool -l`** on wizard-output dylib — test **not** performed on wizard artifact |
| Edit → **Build** → **Run → Yes** → restart → updated behaviour | Step **7** | **OPEN** | **not** reported **(U)** — test **not** performed |
| Simulated install failures; transactional rollback matrix | Step **8**; **§15.2.1** | **OPEN** | Injected failures **not** run **(R)** — tests **not** performed |

### 15.2 Failure cases **(R)**

| Case | Expected |
|------|----------|
| Build fails | User install tree unchanged |
| Run → No | User install tree unchanged |
| Bad `SdkVersion` in manifest | Failure on next start; `try_to_activate` **(S)** |
| **SDK distribution identity mismatch** at build | **Build stopped**; diagnostic; no install **(P)** §3.9 |

### 15.2.1 Transactional install failures **(R)** — **M4** / update over existing plugin

Design and rollback policy **§8.2** / **§8.2.1** **(S)+(P)**. **v4.11 release:** matrix below is **follow-up** verification **§15.1.1 B**, not a release gate.

Simulate or inject failure at each step; **restart** IDE; verify **§8.2** invariant.

| Failure point | Pass criterion |
|---------------|----------------|
| Copy **dylib** fails | Previous **complete** plugin works **(R)**; or **no** plugin files if first install |
| Copy **resource zip** fails | **Dylib + zip** match **same generation** — no orphan dylib without zip **(R)** |
| Copy **optional** resources (icons/extras) fails | Core dylib + manifest zip still **consistent**; rollback or full prior version **(R)** |
| **Interrupted** install (simulated) | Same as above **(R)** |
| **Update** over existing plugin | After failed Run → Yes, **prior** version fully functional after restart **(R)** |
| **First** install interrupted | **No** partial `plugins/` + `share/codeblocks/` artifact pair **(R)** |

**Windows:** DLL locking cases — **v4.11.1** **(I)** (**§17**).

### 15.3 Experiment map **(E)**

| ID | Milestone | Purpose | Status |
|----|-----------|---------|--------|
| **E1** | M1 | Static Mach-O / link recipe | **(R) PASS** (M1) |
| **E2** | M2 | User-local install + restart load | **(R) PASS** (M2) |
| **E3** | M5 | Broad **§15.1** catalogue + follow-up **§15.1.1 B** | **Release scope met** **§15.1.1 A** **(U)**; follow-up rows **PARTIAL** / **OPEN** — tests not performed |

---

## 16. Risks and unresolved questions

| ID | Risk | Mitigation |
|----|------|------------|
| R1 | **§3.8** `@executable_path/../Frameworks` on plugin insufficient **(I)** | **M2 E2**; adjust plugin `LC_RPATH` / SDK link script |
| R2 | Forbidden absolute deps slip into linked dylib | **E1/M1** `otool -l` gate |
| R3 | `InstallPlugin` live load/unload **(S)** incompatible with Run policy | **M4** filesystem-only path **§4.4**; conditional runner **(P)** |
| R9 | wx SDK drift vs `Frameworks` dylibs | **M1** resource tree from **same** wx build as IDE **(P)** |
| R10 | Wizard `sdk/` size / wx LGPL | **M1** **smallest complete** set review; headers in `share/` only **(I)** |
| R11 | **`CopyFiles` limitation** unforeseen **(I)** | Document in **M1/M3**; reassess then — **no** pre-planned workaround **(P)** |
| R12 | Inspected app lacks wizard **`sdk/`** until **M1** build | **M2** staging app; document for students **(INS)** |
| R4 | Name clash with installed plugin | `InstallPlugin` uninstall prompt **(S)** L240–L268 |
| R5 | Future HR + library validation | §M0.2 **(I)** |
| R6 | Windows CRT / DLL mismatch | **v4.11.1** investigation; document supported toolchain |
| R7 | User expects plugin without restart | UI: **restart required** **(P)** |
| R8 | Global in-app install breaks signatures/entitlements | **Advanced/manual only**; no blind deep sign **(P)** |

**Gate (v4.11 macOS):** **M0** → **M2** → **M3–M5** — **satisfied** **2026-12-22**. Win/Linux plugin wizard risks **(R6, T7)** roll to **§17**.

---

## 17. Deferred platform releases **(P)**

| Version | Platform | Scope | Detail plan |
|---------|----------|-------|-------------|
| **v4.11** | Apple Silicon **macOS** | Shipped plugin wizard: SDK resource tree, **`CopyFiles`**, host **`Frameworks`**, verify script, Run install **§8.2.1**, docs **§14** | This document — **COMPLETE** |
| **v4.11.1** | **Windows** | Investigate **downloaded distribution**; implement/improve wizard only as investigation requires; end-to-end create → build → install → activate | [versioning_plan_v4_11_1.md](versioning_plan_v4_11_1.md) |
| **v4.11.2** | **Linux** | Same product principle on **installed distribution**; independent of copying macOS mechanics | [versioning_plan_v4_11_2.md](versioning_plan_v4_11_2.md) |

**Shared acceptance principle (v4.11.1 / v4.11.2):**

- Installed **distribution**, not maintainer source-tree build.
- Plugin project from IDE wizard.
- SDK / headers available without separate Code::Blocks SDK install (mechanism **TBD** per platform).
- Successful native compile and link.
- Plugin installation and activation per platform load model.
- No dependency on maintainer-specific paths.
- ABI, libraries, and toolchain **investigated on target distribution** before implementation locks.

**Explicit non-goals:** Treating v4.11 Win/Linux paths as already accepted; porting macOS **`PluginMacInstallRunner`** / **§8.2.1** verbatim without platform review.

---

## Appendix A. Key source references

| Topic | Location |
|-------|----------|
| Wizard script / install | `resources/plugins/wizard.script`; `resources/plugins/Makefile.am` |
| Wizard copy API | `src/plugins/scriptedwizard/wiz.cpp` `CopyFiles` L823+ |
| SDK version | `src/include/cbplugin.h` L39–L41 |
| SDK version check | `src/sdk/pluginmanager.cpp` L728–L745 |
| Plugin scan mask | `src/sdk/pluginmanager.cpp` L1011–L1013 |
| Install plugin | `src/sdk/pluginmanager.cpp` L221–L370 |
| User/global paths | `src/sdk/configmanager.cpp` L1486–L1537 |
| Scan order | `src/src/main.cpp` L1502–L1510 |
| macOS dylib prefix | `src/sdk/compiletargetbase.cpp` L261–L269 |
| `codeblocks.pc` | `codeblocks.pc.in` |
| Bundle plugins + rpath | `make_cb_app_bundle.sh` L104–L112, L382–L421 |
| GDB entitlement only | `osx/gdb.entitlements` (sole retained top-level **`osx/`** artifact; **§13.1**) |
| Host SDK pre-build check | `resources/plugins/macos/verify-plugin-host-sdk.sh` (wizard template, copied into projects) |
| Wizard registration (macOS set) | `src/plugins/scriptedwizard/resources/config.script` `RegisterWizards()` |
| macOS wizard doc index | `README.macos.md` **## Wizards** |
| Per-wizard macOS readme | `src/plugins/scriptedwizard/resources/<folder>/README.macos.md`; `dist_pkgdata_DATA` in matching `Makefile.am` |
| Run install (copy → sign) | `src/plugins/compilergcc/pluginmacinstallrunner.{h,cpp}`; policy **§8.2.1** |
| Ad-hoc app sign | `make_cb_app_bundle.sh` L461–504 |
| Safe mode | `src/src/app.cpp` L224, `pluginmanager.cpp` L202 |
| Run / Runner | `compilergcc.cpp` L2392–L2504; `cbrunner.h`; `avrfirmwarerunner.cpp` (reference if **PluginInstallRunner** needed) |
| Scripting install | `sc_globals.cpp` L236–L255 (`InstallPlugin`) |
| Install UI | `pluginsconfigurationdlg.cpp` L246–L271 |
| M0 inspection | `/Applications/CodeBlocks.app` **(INS 2026-12-18)** |

---

## Appendix B. Repository instructions

Update `plans/versioning_plan.md` on milestone progress. **v4.11 macOS COMPLETE 2026-12-22.** Deferred: **v4.11.1**, **v4.11.2** (**§17**). No `AGENTS.md` in tree.