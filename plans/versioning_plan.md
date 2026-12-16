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
  → v4.9.1 (Qt6 MOC: generated moc .cpp under obj/, not project source tree)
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
| **v2.0** | **In progress** — M1–M5 DONE in tree (Program Console default; Terminal.app optional; focus policies). | [versioning_plan_v2_0.md](versioning_plan_v2_0.md) |
| **v2.0.1** | **In progress (tree).** Windows Program Console **Run** (ConPTY); v4.4.1 may consume this infrastructure. | [versioning_plan_v2_0_1.md](versioning_plan_v2_0_1.md) |
| **v2.0.2** | **Development complete** (technical plan). Windows Program Console **Debug** implemented; principal Windows acceptance PASS. **Ships as v4.5** — not a separate published version. macOS regression deferred. | [versioning_plan_v2_0_2.md](versioning_plan_v2_0_2.md) |
| **v4.5** | **Development complete.** Release identity for v2.0.2 Windows Program Console Debug. Windows principal acceptance PASS; **publication pending**; macOS regression deferred. | [versioning_plan_v4_5.md](versioning_plan_v4_5.md) |
| **v2.1** | **DONE** (tree) — standalone Debug / Step Into (DebuggerGDB). Tag/release when ready. | [versioning_plan_v2_1.md](versioning_plan_v2_1.md) |
| **v2.2** | **DONE** (tree) — M1–M6 in UI (ownership, Save As C/C++, Rename, unbuffered Debug stdout, readable `std::string` Watches). Tag/release when ready. | [versioning_plan_v2_2.md](versioning_plan_v2_2.md) |
| **v2.3** | **Complete** (tree) — M1–M6. Tag/release when ready. | [versioning_plan_v2_3.md](versioning_plan_v2_3.md) |
| **v3.0** | **M8–M9 DONE** (tree). No rpath: the SFML 3.0.2 dylib ids are absolute and each dylib's own rpath finds the others. | [versioning_plan_v3_0.md](versioning_plan_v3_0.md) |
| **v3.1** | **M4 done** (tree). GLFW project wizard on Apple Silicon, through the v3.0 Homebrew helper. | [versioning_plan_v3_1.md](versioning_plan_v3_1.md) |
| **v3.2** | **M5 done** (tree). The SDL2 wizard creates an SDL3 project on Apple Silicon. SDL 1 is not registered on macOS. | [versioning_plan_v3_2.md](versioning_plan_v3_2.md) |
| **v3.3** | **Complete** (tree). Windows automatic setup for SFML 3.1.0, GLFW 3.5.1, and SDL3 3.4.18. SDL 1 is not registered on Windows. |
| **v3.4** | **Complete** (tree). Replacement of the irrlicht wizard with a raylib wizard on Mac | [versioning_plan_v3_4.md](versioning_plan_v3_4.md) |
| **v3.4b** | **Planning.** Windows raylib install through the v3.3 zip helper. Shared library from the official 6.2 MinGW zip. | [versioning_plan_v3_4b.md](versioning_plan_v3_4b.md) |
| **v3.5** | **DONE** (tree). D application wizard prefers LDC, installs it with Homebrew on macOS, and re-runs native compiler auto-detection. | [versioning_plan_v3_5.md](versioning_plan_v3_5.md) |
| **v3.5b** | **Planning.** Windows LDC install through the v3.3 archive helper. Official 1.43.0 x64 archive, then the existing auto-detect bridge. | [versioning_plan_v3_5b.md](versioning_plan_v3_5b.md) |
| **v3.6** | **DONE.** The FLTK application wizard creates a project that builds and runs against Homebrew FLTK on the tested Apple Silicon Mac. | [versioning_plan_v3_6.md](versioning_plan_v3_6.md) |
| **v3.6b** | **In progress.** Windows FLTK install through a Windows pair beside the OGRE git helpers. Shallow clone, configure, build, and install of `release-1.4.5` are confirmed on one machine. The generated project's Build and Run is still open. | [versioning_plan_v3_6b.md](versioning_plan_v3_6b.md) |
| **v3.7** | **DONE.** The MCS51 wizard uses Homebrew SDCC on the tested Apple Silicon Mac. Run launches the image through `s51` in Program Console and Terminal.app. | [versioning_plan_v3_7.md](versioning_plan_v3_7.md) |
| **v3.7b** | **In progress.** On Windows the MCS51 wizard detects an existing SDCC install. If none is found, Yes opens the official 4.6.0 x64 page. The wizard does not download or run the installer. Run through `s51.exe` is still open. | [versioning_plan_v3_7b.md](versioning_plan_v3_7b.md) |
| **v4.0** | **Released.** Installable 64-bit Windows build via stock NSIS. No bundled compiler. Optional pinned MinGW. Mid-install Cancel stays deferred and is not part of v4.1. | [versioning_plan_v4_0.md](versioning_plan_v4_0.md) |
| **v4.1** | **M4 done** (tree). M5 is next. OGRE-Next wizard on Apple Silicon: pinned deps and engine, packaged patches including `ogre-apple`, SDK under `~/Library/CodeBlocks`, ordinary C++ project. The OGRE 1.x wizard is unchanged. | [versioning_plan_v4_1.md](versioning_plan_v4_1.md) |
| **v4.2** | **DONE.** The Windows Ogre wizard builds and installs OGRE `v14.6.3`, the generated project runs, and SampleBrowser runs. The four command-line tools start and wait for a source file; using them on files is v4.2.2. OGRE-Next stays macOS-only. | [versioning_plan_v4_2.md](versioning_plan_v4_2.md) |
| **v4.2.1** | **Planning.** OGRE PRs #3823 and #3832 are merged. Assimp PR #7057 quotes the ccache launcher. The wizard and the DLL copies stay local. | [versioning_plan_v4_2_1.md](versioning_plan_v4_2_1.md) |
| **v4.2.2** | **Planning.** Windows `Tools -> OGRE` for the v4.2 SDK: Import, the tools folder, SampleBrowser, and Install / Repair. The macOS menu is unchanged. | [versioning_plan_v4_2_2.md](versioning_plan_v4_2_2.md) |
| **v4.3** | **DONE** on Apple Silicon. The rebuilt app shows `a[0]` as the character payload, and expression watches refresh when the program advances. Windows smoke was not run. | [versioning_plan_v4_3.md](versioning_plan_v4_3.md) |
| **v4.4** | **In progress (release-scope cut).** Core Arduino integration implemented and principally runtime-verified on Windows; Serial Monitor functionality is deferred to v4.4.1. | [versioning_plan_v4_4.md](versioning_plan_v4_4.md) |
| **v4.4.1** | **In progress.** Arduino Serial Monitor owned as a standalone IDE facility (steps 12A–12H); initial platform behavior uses existing console preference. | [versioning_plan_v4_4_1.md](versioning_plan_v4_4_1.md) |
| **v4.8** | **DONE.** OpenCV project wizard on the tested Apple Silicon Mac uses Homebrew OpenCV 5; §F T1–T4, T6–T9 PASS (T5 not run, T10 N/A). | [versioning_plan_v4_8.md](versioning_plan_v4_8.md) |
| **v4.9** | **M1**–**M8** done (core acceptance §G.5); **M9** closure pending. | [versioning_plan_v4_9.md](versioning_plan_v4_9.md) |
| **v4.9.1** | **Planning** — MOC outputs under `obj/<target>/`; remove root `moc_mainwindow.cpp` from template. | [versioning_plan_v4_9_1.md](versioning_plan_v4_9_1.md) |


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
| **v4.1** | File → New → Project → OGRE-Next project on Apple Silicon checks out the pinned dependency and engine revisions, applies the packaged patches, installs the SDK under `~/Library/CodeBlocks`, and Build and Run opens the light-show window. The OGRE 1.x wizard stays separate. |
| **v4.2** | File → New → Project → Ogre project on Windows follows the v3.8 sequence for OGRE `v14.6.3` and the same patch. Build and Run shows the textured rotating head, and SampleBrowser runs. The command-line tools are installed; feeding them files is v4.2.2. The macOS wizard and OGRE-Next stay unchanged. |
| **v4.2.1** | OGRE PRs #3823 and #3832 are merged and use `GetModuleHandleEx` for the config dialog and the two GLSupport lookups. The pinned 14.6.3 rename patch stays until that pin moves. Assimp PR #7057 puts literal quotes around the ccache path. The Windows wizard and its space-skip patch stay local. |
| **v4.2.2** | `Tools -> OGRE` on Windows imports a 3D asset, opens the installed tools folder, launches SampleBrowser, and repairs the SDK without creating a project. The same four actions as v3.8.2. The managed `bin` is the v4.2 install. |
| **v4.3** | A function watch evaluates, the Watches value is the GDB payload (`49 '1'` on the rebuilt app), and the expression refreshes when the program advances. The companion GDB repair is `780135ca580`. |
| **v2.0.1** | Windows Program Console **Run** via ConPTY; foundational console infrastructure for future reuse. |
| **v2.0.2** | Technical development plan for Windows Program Console **Debug** (engineering history; **released as v4.5**). |
| **v4.5** | Windows Program Console **Debug** product release: GDB + inferior I/O in the IDE pane (project and standalone console); external-console fallback preserved. |
| **v4.4** | Core Arduino wizard + build + upload integrated; Serial Monitor deferred to v4.4.1. |
| **v4.4.1** | Standalone Arduino Serial Monitor facility integrated into the IDE (steps 12A–12H), initially using existing console preference. |
| **v4.8** | File → New → Project → OpenCV project on Apple Silicon detects or installs Homebrew OpenCV 5; Debug and Release Build/Run show the sample window (Release has no Program Console stdout by design). |
| **v4.9** | QT4/QT5 entries removed everywhere; one Qt6 wizard on Apple Silicon (Homebrew `qtbase`); default standard Widgets sample; optional MOC configuration with pre-build `moc`. |
| **v4.9.1** | MOC wizard keeps `mainwindow.*` at project root; `moc` writes `obj/<target>/moc_mainwindow.cpp` only; no reload spam unless that file is open. |


---

## How to maintain these plans

1. Update **status** and one-line outcome in **this** overview when a version ships or a milestone completes.
2. Put investigation notes, locked decisions, milestone matrices, and acceptance tests in the **version detail** file only.
3. Do not re-merge detail back into the overview; link instead.
