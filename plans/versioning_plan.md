# Code::Blocks macOS — versioning plan (overview)

Roadmap for the unofficial Apple Silicon port in this repository. Versions are sequential: finish and test each before starting the next major step in the console/debugger line.

**Detailed plans** live in sibling files (one per version). Keep this overview short; put investigation notes, milestone matrices, and architecture contracts in the detail file for that version.

```text
  → v1.0 (native macOS port + packaging)
  → v1.1 (Terminal console polish + Darwin inferior-tty-claim)
  → v1.2 (bundled Darwin GDB in the .app)
  → v2.0 (integrated Program Console / PTY pane)
  → v2.1 (Debug single open file, no project)
  → v2.2 (standalone New → Save as C|C++ → Build/Run/Debug; tab Rename; readable Watches)
  → v2.3 (Enable debugging — repair-only, in-process; no manual codesign)
  → v3.0 (existing SFML project wizard usable on Apple Silicon)
  → v3.1 (existing GLFW project wizard usable on Apple Silicon)
  → v3.2 (SDL2 project wizard becomes SDL3 on Apple Silicon)
  → v3.3 (SFML, GLFW, and SDL3 wizards set up automatically on Windows)
  → v3.4 (Modernization: irrlicht wizard replaced by raylib)
  → v3.4b (Windows raylib install, the Homebrew step as one official zip)
  → v3.5 (D application wizard: LDC preferred, Homebrew on macOS)
  → v3.5b (Windows LDC install, the Homebrew step as the official 1.43.0 x64 archive)
  → v3.6 (FLTK application wizard uses Homebrew FLTK on macOS)
  → v3.6b (Windows FLTK install, the Homebrew step as a shallow clone of tag release-1.4.5 built with the selected GCC)
  → v3.7 (MCS51 wizard: Homebrew SDCC, then s51 in Program Console and Terminal.app)
  → v3.7b (Windows SDCC: detect an existing install, or open the official 4.6.0 x64 page; Run launches s51.exe)
  → v4.0 (installable Windows distribution; NSIS; no bundled compiler)
  → v4.1 (OGRE-Next project wizard on Apple Silicon, separate from the OGRE 1.x wizard)
  → v4.2 (Windows OGRE 1.x wizard: the v3.8 tag, patch, and sequence)
  → v4.2.1 (upstream only the proven one-file OGRE and Assimp fixes)
  → v4.2.2 (Windows Tools -> OGRE: import, tools folder, SampleBrowser, setup)
  → v4.3 (Apple Silicon GDB watches that call functions, fixed in the sister repo)
  → v4.7 (Mathis Windows Ogre-Next wizard release)
  → v4.8 (OpenCV 5 project wizard on Apple Silicon)
  → v4.9 (Qt6 project wizard on Apple Silicon; retire QT4/QT5 entries)
  → v4.9.1 (Qt6 MOC: generated moc .cpp under obj/, not project source tree — shipped inside v4.9, no separate tag)
  → v4.10 (AVR project wizard on Apple Silicon: Homebrew toolchain, no native ELF Run, upload + Serial Monitor reuse)
  → v4.10.1 (Windows AVR project wizard: detect toolchain, **W2a** board→processor hints, no native ELF Run, upload + Serial Monitor — planning)
  → v4.10A (Arduino project wizard: Circuit Playground Express via arduino-cli / arduino:samd; extends v4.4 wizard)
  → v4.10B (Windows Arduino wizard: CPX hardware validation; shared v4.10A script — planning)
  → v4.11 (Code::Blocks plugin project wizard: native SDK workflow on Apple Silicon)
  → v4.11.1 (Windows plugin project wizard — COMPLETE 2026-12-24; W0–W5)
  → v4.11.2 (Linux plugin project wizard — investigation and distribution acceptance)
  → v4.12 (macOS GDAL — Homebrew gdal; M1–M5 complete, tag pending)
  → v4.12.1 (Windows GDAL project wizard — native MinGW stack; W1–W3 done, W4–W5 open)
```

Upstream baseline: Code::Blocks trunk **r14050** / IDE **25.03**. Companion Darwin GDB lives in the sister repo **`binutils-gdb`** (sibling checkout, e.g. `../binutils-gdb`) — never hardcode a developer home path.

---

## Shared context (console / debugger)

On macOS, Run and Debug use **Terminal.app** through v1.x:

- **Run:** `osascript` + optional `cb_console_runner`.
- **Debug:** Terminal + holder (`cb_debug_console_hold` from v1.1; earlier `sleep`) → discover `/dev/ttys…` → GDB `tty …`.

Darwin refuses GDB’s `TIOCSCTTY` on a Terminal-owned pty (long warning). I/O still works; job control stays with Terminal. Windows `new-console` is not portable here.

GDB is not generally on PATH on macOS. Through v1.1 the user must install/configure it (typically the companion port). **v1.2** ships that GDB inside `CodeBlocks.app` as the macOS default before **v2.0** reworks the PTY pathway.

---

## Version index

| Version | Status (summary) | Detail plan |
|---------|------------------|-------------|
| **v1.0** | **Released** — tag `v1.0` @ `e5bc580`. Native arm64 app + DMG; Terminal `$SCRIPT` fixes; GDB external. | [versioning_plan_v1_0.md](versioning_plan_v1_0.md) |
| **v1.1** | **Released** — tag `v1.1` @ `cf3e4f0`. Claim-off handshake; `cb_debug_console_hold`; single Terminal window. | [versioning_plan_v1_1.md](versioning_plan_v1_1.md) |
| **v1.2** | **Released** — through `80d8e89`. Bundled companion GDB (`5564fbe`); debugger entitlement; `code_signing.md`. | [versioning_plan_v1_2.md](versioning_plan_v1_2.md) |
| **v2.0** | **COMPLETE (macOS)** — **M1** PASS · **M2** PASS (17/17) · **M3**–**M5** DONE. Program Console default for Run/Debug; focus policies in Environment settings; shipped in public DMG **v4.9** (`8305521138`). | [versioning_plan_v2_0.md](versioning_plan_v2_0.md) |
| **v2.0.1** | **In progress (tree).** Windows Program Console **Run** (ConPTY); v4.4.1 may consume this infrastructure. | [versioning_plan_v2_0_1.md](versioning_plan_v2_0_1.md) |
| **v2.0.2** | **Development complete** (technical plan). Windows Program Console **Debug** implemented; principal Windows acceptance PASS. **Ships as v4.5** — not a separate published version. macOS regression deferred. | [versioning_plan_v2_0_2.md](versioning_plan_v2_0_2.md) |
| **v4.5** | **Development complete.** Release identity for v2.0.2 Windows Program Console Debug. Windows principal acceptance PASS; **publication pending**; macOS regression deferred. | [versioning_plan_v4_5.md](versioning_plan_v4_5.md) |
| **v2.1** | **Shipped (macOS)** — standalone Debug / Step Into in public DMG **v4.9** (`8305521138`). | [versioning_plan_v2_1.md](versioning_plan_v2_1.md) |
| **v2.2** | **Shipped (macOS)** — M1–M6 (ownership, Save As C/C++, Rename, Debug stdout, `std::string` Watches) in **v4.9**. | [versioning_plan_v2_2.md](versioning_plan_v2_2.md) |
| **v2.3** | **Shipped (macOS)** — Enable-debugging repair (M1–M6) in **v4.9**. | [versioning_plan_v2_3.md](versioning_plan_v2_3.md) |
| **v3.0** | **Released (macOS)** — tag `v3.0` @ `b67dd31`; SFML wizard; cumulative line **v4.9**. | [versioning_plan_v3_0.md](versioning_plan_v3_0.md) |
| **v3.1** | **Released (macOS)** — tag `v3.1` @ `dcf609d`; GLFW wizard; in **v4.9**. | [versioning_plan_v3_1.md](versioning_plan_v3_1.md) |
| **v3.2** | **Released (macOS)** — tag `v3.2` @ `2137c2d`; SDL3 on Apple Silicon; in **v4.9**. | [versioning_plan_v3_2.md](versioning_plan_v3_2.md) |
| **v3.3** | **Complete** (tree). Windows automatic setup for SFML 3.1.0, GLFW 3.5.1, and SDL3 3.4.18. SDL 1 is not registered on Windows. |
| **v3.4** | **Released (macOS)** — tag `v3.4` @ `23069c9`; raylib wizard on Mac; in **v4.9**. | [versioning_plan_v3_4.md](versioning_plan_v3_4.md) |
| **v3.4b** | **Planning.** Windows raylib install through the v3.3 zip helper. Shared library from the official 6.2 MinGW zip. | [versioning_plan_v3_4b.md](versioning_plan_v3_4b.md) |
| **v3.5** | **Released (macOS)** — tag `v3.5` @ `15d8f2a`; D/LDC wizard + Homebrew on macOS; in **v4.9**. | [versioning_plan_v3_5.md](versioning_plan_v3_5.md) |
| **v3.5b** | **Planning.** Windows LDC install through the v3.3 archive helper. Official 1.43.0 x64 archive, then the existing auto-detect bridge. | [versioning_plan_v3_5b.md](versioning_plan_v3_5b.md) |
| **v3.6** | **Released (macOS)** — tag `v3.6` @ `215c844`; FLTK wizard + Homebrew FLTK; in **v4.9**. | [versioning_plan_v3_6.md](versioning_plan_v3_6.md) |
| **v3.6b** | **In progress.** Windows FLTK install through a Windows pair beside the OGRE git helpers. Shallow clone, configure, build, and install of `release-1.4.5` are confirmed on one machine. The generated project's Build and Run is still open. | [versioning_plan_v3_6b.md](versioning_plan_v3_6b.md) |
| **v3.7** | **Released (macOS)** — tag `v3.7` @ `dd680669`; MCS51 + SDCC; Program Console / Terminal `s51`; in **v4.9**. | [versioning_plan_v3_7.md](versioning_plan_v3_7.md) |
| **v3.7b** | **In progress.** On Windows the MCS51 wizard detects an existing SDCC install. If none is found, Yes opens the official 4.6.0 x64 page. The wizard does not download or run the installer. Run through `s51.exe` is still open. | [versioning_plan_v3_7b.md](versioning_plan_v3_7b.md) |
| **v4.0** | **Released.** Installable 64-bit Windows build via stock NSIS. No bundled compiler. Optional pinned MinGW. Mid-install Cancel stays deferred and is not part of v4.1. | [versioning_plan_v4_0.md](versioning_plan_v4_0.md) |
| **v4.1** | **Shipped (macOS)** — OGRE-Next wizard **M1**–**M5** in **v4.9**; tag `v4.1` @ `4cc6607`. **M5** reuse of existing `~/Library/CodeBlocks` SDK reported in the field. | [versioning_plan_v4_1.md](versioning_plan_v4_1.md) |
| **v4.2** | **DONE.** The Windows Ogre wizard builds and installs OGRE `v14.6.3`, the generated project runs, and SampleBrowser runs. The four command-line tools start and wait for a source file; using them on files is v4.2.2. OGRE-Next stays macOS-only. | [versioning_plan_v4_2.md](versioning_plan_v4_2.md) |
| **v4.2.1** | **Planning.** OGRE PRs #3823 and #3832 are merged. Assimp PR #7057 quotes the ccache launcher. The wizard and the DLL copies stay local. | [versioning_plan_v4_2_1.md](versioning_plan_v4_2_1.md) |
| **v4.2.2** | **Planning.** Windows `Tools -> OGRE` for the v4.2 SDK: Import, the tools folder, SampleBrowser, and Install / Repair. The macOS menu is unchanged. | [versioning_plan_v4_2_2.md](versioning_plan_v4_2_2.md) |
| **v4.3** | **Released (macOS)** — tag `v4.3` @ `e39e9ed7`; function watches + payload display; in **v4.9**. Windows smoke not run. | [versioning_plan_v4_3.md](versioning_plan_v4_3.md) |
| **v4.4** | **In progress (release-scope cut).** Core Arduino integration implemented and principally runtime-verified on Windows; Serial Monitor functionality is deferred to v4.4.1. | [versioning_plan_v4_4.md](versioning_plan_v4_4.md) |
| **v4.4.1** | **In progress.** Arduino Serial Monitor owned as a standalone IDE facility (steps 12A–12H); initial platform behavior uses existing console preference. | [versioning_plan_v4_4_1.md](versioning_plan_v4_4_1.md) |
| **v4.7** | **Released (Windows)** — GitHub release **v4.7 Windows Ogre-Next Wizard** (Mathis); tag **`v4.7`** @ **`a303a7d`**. Modernized Windows OGRE-Next wizard / metallic light-show sample. macOS OGRE-Next remains **v4.1**. | — |
| **v4.8** | **Released (macOS)** — tag `v4.8` @ `07215d6b`; OpenCV 5 wizard (§F T1–T4, T6–T9 PASS); superseded by public **v4.9**. | [versioning_plan_v4_8.md](versioning_plan_v4_8.md) |
| **v4.9** | **Released** — public Apple Silicon DMG; tag **`v4.9`** @ **`8305521138`**. Qt6 wizard; **M1**–**M9** + §G.5 (detail plan). | [versioning_plan_v4_9.md](versioning_plan_v4_9.md) |
| **v4.9.1** | **Included in v4.9** (no separate GitHub release/tag). MOC writes `obj/<target>/moc_mainwindow.cpp` only; §F.5 PASS in detail plan (**`c479fd7275`**). | [versioning_plan_v4_9_1.md](versioning_plan_v4_9_1.md) |
| **v4.10** | **COMPLETE (macOS)** — **M1–M8 ACCEPTED** **(U)** **2026-12-18** — AVR wizard (toolchain, build, no ELF Run, Mega upload, Serial **9600**); regression spot-check (second AVR, MCS51 **s51**); Windows AVR smoke **SKIP**. Publication tag pending. | [versioning_plan_v4_10.md](versioning_plan_v4_10.md) |
| **v4.10.1** | **Planning only (2026-12-29).** Windows counterpart to **v4.10**: user-installed AVR GCC + SRecord + **arduino-cli** (**W2a** connected-board processor hints; upload **W6**); v4.4 Runner reuse; **W0, W1, W2, W2a, W3–W8**; not CPX/Arduino-wizard scope. **Not complete.** | [versioning_plan_v4_10_1.md](versioning_plan_v4_10_1.md) |
| **v4.10A** | **COMPLETE (macOS hardware)** — **M1–M3** **(U)** **2026-12-24** — Arduino wizard: FQBN-derived cores, CPX + Mega + offline Uno; Win/Linux static review only. Publication tag pending. | [versioning_plan_v4_10A.md](versioning_plan_v4_10A.md) |
| **v4.10B** | **Planning only (2026-12-24).** Windows counterpart to **v4.10A**: CPX E2E in Code::Blocks; shared `wizard.script` already contains v4.10A logic **(S)**; **M1** validation + conditional fixes. **Not complete.** | [versioning_plan_v4_10B.md](versioning_plan_v4_10B.md) |
| **v4.11** | **COMPLETE (Apple Silicon macOS)** **2026-12-22** — **M0–M5**; release acceptance **§15.1.1 A** **(U)**. Optional follow-up QA **§15.1.1 B** (not gates). Win/Linux **not** in scope. | [versioning_plan_v4_11.md](versioning_plan_v4_11.md) |
| **v4.11.1** | **COMPLETE (Windows) 2026-12-24** — **W0–W5**; wizard **`sdk\`**, verify bat, **Run** **`PluginWinInstallRunner`**, docs **§14**; release workflow **§13.1.1 A** **(U)** PASS. Follow-up **§13.1.1 B** / INS-A installer not gates. Publication tag pending. | [versioning_plan_v4_11_1.md](versioning_plan_v4_11_1.md) |
| **v4.11.2** | **Planning.** Linux plugin wizard: same product principle on installed distribution; independent of macOS mechanics. | [versioning_plan_v4_11_2.md](versioning_plan_v4_11_2.md) |
| **v4.12** | **M1–M5 COMPLETE macOS (2026-12-27).** Homebrew GDAL wizard + docs **§4.5**; tag TBD. | [versioning_plan_v4_12.md](versioning_plan_v4_12.md) |
| **v4.12.1** | **Windows in progress** — **W1–W3 ACCEPTED**, **W4A** planning complete **(2026-12-26)**; MinGW stack + wizard script; **W4B/W5** open. Independent of macOS **v4.12**. | [versioning_plan_v4_12_1.md](versioning_plan_v4_12_1.md) |


### One-line outcomes

| Version | Outcome |
|---------|---------|
| **v1.0** | Documented build → `_cb_install` → `CodeBlocks.app` → `.dmg`; Terminal Run/Debug/Tools once GDB is configured. |
| **v1.1** | No long Darwin claim warning with matching companion GDB; relocatable console helpers; one Terminal window on cold start. |
| **v1.2** | Fresh macOS install gets bundled GDB under `Resources/debugger/` by default (entitlement + signing docs). |
| **v2.0** | In-IDE Program Console (CB-owned PTY) as default console Run/Debug; Terminal.app remains optional. |
| **v2.1** | Debug / Step Into a single saved C/C++ file with no project (always rebuild for debug). |
| **v2.2** | Active-source ownership + PREPARE→COMMIT for Build/Run/Debug; Save As C/C++ split; tab Rename; unbuffered Debug stdout; human-readable Apple-libc++ `std::string` Watches. |
| **v2.3** | DMG still ships ad-hoc+entitled gdb. Enable debugging appears only after a confirmed signing or task-port failure; repair stays in-process and waits for consent. |
| **v3.0** | File → New → Project → SFML project → Build and Run yields a native window. A small shared Homebrew helper serves wizards; SFML is the only client. Install is explicit. Homebrew itself is not installed by the IDE. SFML stays out of the DMG. |
| **v3.1** | File → New → Project → GLFW project on Apple Silicon uses a validated Homebrew prefix. The location page stays for Windows and other Unix. |
| **v3.2** | The SDL2 wizard creates an SDL3 project on Apple Silicon. SDL 1 is retired on macOS and stays on Unix. |
| **v3.3** | On Windows, SFML, GLFW, and SDL3 install only after Install SFML, Install GLFW, or Install SDL3, into a versioned tree under the user profile. The generated project uses absolute include and library directories and copies the DLLs beside the executable. SDL 1 is not registered on Windows. |
| **v3.4** | On Mac, raylib wizard runs and succesfully installs raylib via brew. Not tested on Windows |
| **v3.4b** | On Windows, Install raylib fetches the official 6.2 MinGW zip and the generated project links `raylib.dll`. The static library in that zip is not used. |
| **v3.5** | File → New → Project → D application preselects LDC. On macOS, Homebrew can install the selected compiler, and the LLVM D Compiler profile is re-detected before the project is created. |
| **v3.5b** | On Windows, Install LDC fetches the official 1.43.0 x64 archive and auto-detect points the LLVM D Compiler profile at that tree. DMD and GDC are not downloaded. |
| **v3.6** | File → New → Project → FLTK application on the tested Apple Silicon Mac uses Homebrew FLTK. The generated application builds and shows the Hello World window. |
| **v3.6b** | On Windows, the FLTK wizard clones tag `release-1.4.5` and builds a static library with the selected 64-bit MinGW GCC. New `wingit` and `wincmake` files carry that workflow. `macgit` and `maccmake` stay macOS-only. |
| **v3.7** | File → New → Project → MCS51 on the tested Apple Silicon Mac uses Homebrew SDCC. Build and Run opens `s51` on the generated Intel HEX image. |
| **v3.7b** | On Windows, a detected SDCC installation is accepted. Otherwise Yes opens the official 4.6.0 x64 download page, and Next detects again. Run launches `s51.exe`. Keil and IAR are left alone. |
| **v4.0** | A Windows user installs this IDE from one executable, launches it from the Start Menu, and uninstalls it without losing settings or projects. The compiler stays external. An optional page can add the pinned MinGW. |
| **v4.1** | File → New → Project → OGRE-Next project on Apple Silicon acquires the pinned revisions, applies packaged patches, installs the SDK under `~/Library/CodeBlocks`, and Build and Run opens the light-show window; **M5** can reuse an existing install without repeating clone/build. The OGRE 1.x wizard stays separate. |
| **v4.2** | File → New → Project → Ogre project on Windows follows the v3.8 sequence for OGRE `v14.6.3` and the same patch. Build and Run shows the textured rotating head, and SampleBrowser runs. The command-line tools are installed; feeding them files is v4.2.2. The macOS wizard and OGRE-Next stay unchanged. |
| **v4.2.1** | OGRE PRs #3823 and #3832 are merged and use `GetModuleHandleEx` for the config dialog and the two GLSupport lookups. The pinned 14.6.3 rename patch stays until that pin moves. Assimp PR #7057 puts literal quotes around the ccache path. The Windows wizard and its space-skip patch stay local. |
| **v4.2.2** | `Tools -> OGRE` on Windows imports a 3D asset, opens the installed tools folder, launches SampleBrowser, and repairs the SDK without creating a project. The same four actions as v3.8.2. The managed `bin` is the v4.2 install. |
| **v4.3** | A function watch evaluates, the Watches value is the GDB payload (`49 '1'` on the rebuilt app), and the expression refreshes when the program advances. The companion GDB repair is `780135ca580`. |
| **v2.0.1** | Windows Program Console **Run** via ConPTY; foundational console infrastructure for future reuse. |
| **v2.0.2** | Technical development plan for Windows Program Console **Debug** (engineering history; **released as v4.5**). |
| **v4.5** | Windows Program Console **Debug** product release: GDB + inferior I/O in the IDE pane (project and standalone console); external-console fallback preserved. |
| **v4.4** | Core Arduino wizard + build + upload integrated; Serial Monitor deferred to v4.4.1. |
| **v4.4.1** | Standalone Arduino Serial Monitor facility integrated into the IDE (steps 12A–12H), initially using existing console preference. |
| **v4.7** | Windows OGRE-Next New Project wizard (Mathis manual GitHub release **v4.7**); generated project builds and runs the OGRE-Next light-show window. |
| **v4.8** | File → New → Project → OpenCV project on Apple Silicon detects or installs Homebrew OpenCV 5; Debug and Release Build/Run show the sample window (Release has no Program Console stdout by design). |
| **v4.9** | Latest public Apple Silicon DMG (**tag `v4.9`**): QT4/QT5 removed; Qt6 wizard (Homebrew `qtbase`); Standard and MOC project kinds; MOC output under `obj/<target>/` (v4.9.1 behavior, no separate release). |
| **v4.9.1** | Shipped inside **v4.9** only. `mainwindow.*` at project root; generated `moc_mainwindow.cpp` not in the source tree; pre-build `moc` to `obj/<target>/`. |
| **v4.10** | File → New → Project → AVR Project on Apple Silicon detects or installs the tap toolchain and SRecord, configures **GNU GCC Compiler for AVR**, builds default firmware artifacts, never Runs an AVR ELF on macOS, and can upload a built HEX to a Mega-class board via reused Arduino upload plumbing plus the standalone Serial Monitor. |
| **v4.10.1** | Same **AVR Project** wizard on Windows: detect **avr-gcc** and **srec_cat** (no IDE install); with **arduino-cli** configured, **W2a** can preselect **`-mmcu=`** from one connected board; build default artifacts; block native **Run** on `.elf`; upload HEX via **arduino-cli** + v4.4 Runner when configured; CPX/SAMD not required. |
| **v4.10A** | **Arduino project** wizard on macOS: **Circuit Playground Express** (`arduino:samd`) and **Mega** / **offline Uno** verified **2026-12-24**; `sketch.yaml` FQBN + unchanged **arduino-cli** Build/Run; not the AVR Project wizard. |
| **v4.10B** | Same **Arduino project** wizard on Windows: prove CPX **Build/Run** in the IDE; **v4.10A** script already in tree; standalone CLI **(U)** verified; CB integration **(R)** pending **M1**. |
| **v4.11** | macOS plugin wizard: **`sdk/`** via wizard resources + **`CopyFiles`**; link host **`Frameworks`**; **Run** → copy dylib → ad-hoc sign → user-local zip + dylib → restart → load (**detail §8.2.1**). **`README.macos.md`** wizard index (**detail §14**). Publication tag pending. |
| **v4.11.1** | Windows plugin wizard shipped in tree: project **`sdk\`**, host **`cb_host_dir`**, **Build** → **Run** user-local **`.dll`** + **`.zip`** → restart → **Plugins** menu; **`README.windows.md`** + template readme. **(U) PASS** **2026-12-24** on fork **`output33_64`** host (detail **§13.1.1**). Publication tag pending. |
| **v4.11.2** | Linux: same acceptance goal on an **installed distribution**; platform ABI/toolchain investigated before design. |
| **v4.12** | macOS: **File → New → Project → GDAL project** using **Homebrew gdal**, bundled fictional **GeoJSON**, **Build/Run** point-in-polygon demo; reuse install like OpenCV. |
| **v4.12.1** | Windows: same demo via **pinned CMake builds** in `%LOCALAPPDATA%\codeblocks\`, composed like OGRE deps + FLTK; no GISInternals; first-use provision + reuse. |


---

## How to maintain these plans

1. Update **status** and one-line outcome in **this** overview when a version ships or a milestone completes.
2. Put investigation notes, locked decisions, milestone matrices, and acceptance tests in the **version detail** file only.
3. Do not re-merge detail back into the overview; link instead.
