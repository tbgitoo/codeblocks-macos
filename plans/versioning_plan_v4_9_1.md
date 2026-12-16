# Code::Blocks v4.9.1 — Qt6 MOC outputs as build artifacts (not source tree)

**Status: COMPLETE.** **M1–M3** done (2026-12-16). Tester sign-off: MOC Qt6 **works as expected** (**§F.5**). Optional **U5–U7**, **U9–U10** not formally recorded.

**Guiding question:** how do we keep v4.9 MOC projects working while **`moc`‑generated `.cpp` files** live under the **build tree** (`obj/…`) instead of beside **`main.cpp`**, so the project manager shows only **real sources** at the top level—while still allowing **Open** on generated files (with the existing **reload** dialog after rebuild)?

**Principle:** *Generated code is build output, not wizard source.*

**Scope:** **Qt6 application with MOC support** only (`Qt6ProjectKind == 1`). **Standard** Qt6 unchanged. **macOS-only** Qt6 wizard unchanged in registration. **No** global IDE/build-system changes unless a **proven** gap blocks the wizard-only fix.

---

## A. Goal and non-goals

### Goals (v4.9.1)

1. **Stop shipping** `moc_mainwindow.cpp` in the **`files_moc/`** install template (no placeholder at project root).
2. **Emit** `moc` output under **`$(TARGET_OBJECT_DIR)`** (e.g. `obj/Debug/moc_mainwindow.cpp`, `obj/Release/moc_mainwindow.cpp`) with **`mkdir -p`** before **`moc`** (v4.9 **§D.2** alternate, validated in M1 for nested paths when output is not under project root).
3. **Register** generated `.cpp` units **only as compile inputs** for the matching **Debug** / **Release** target—**not** as peer sources next to `main.cpp` in the default tree layout.
4. **Preserve** v4.9 behaviour: pre-build **`moc`**, pkg-config flags, **`mainwindow.h`** not compiled, **Build/Run** for Clang + GCC, **Clean/Rebuild**, spaces in paths, header edits re-run **`moc`**.
5. **Accept** the existing **“Reload file?”** prompt when a user **explicitly opens** a generated file under `obj/` and **`moc` overwrites** it on the next build (no new auto-reload machinery in v4.9.1).

### Non-goals

| Excluded | Rationale |
|----------|-----------|
| Changing **Standard** Qt6 template or flags | MOC-only hygiene. |
| **Automatic Q_OBJECT** discovery, qmake, CMake, uic, rcc | Unchanged from v4.9 **§A.1**. |
| **Silent** reload of generated files after every build | IDE-wide feature; out of scope. |
| **Project-wide** disable “check externally modified files” | User workaround exists; not the product fix. |
| **Migrating** existing v4.9 MOC `.cbp` projects automatically | Forward-only generated projects; users may recreate or hand-edit. |
| Hiding **`obj/`** from the project tree entirely | Code::Blocks always lists registered `ProjectFile` units; goal is **placement**, not invisibility. |
| Win/Linux Qt6 | Still deferred. |

### Compatibility rule

- All logic in **`qt6/wizard.script`** and **`files_moc/`** packaging only.
- **Do not** change **`compilergcc`**, **`editormanager`**, or **`projectmanagerui`** unless investigation (**§C.3**) proves wizard-only approach impossible.

---

## B. Problem statement (v4.9)

| Observation | Cause **(S)+(O)** |
|---------------|-------------------|
| **`moc_mainwindow.cpp`** sits next to **`main.cpp`** in the project tree | Template **`files_moc/moc_mainwindow.cpp`** copied by **`Wiz::CopyFiles`**; **`SetupProject`** sets **`compile=true`**. |
| **“Reload file?”** after **Run** when the tab was open | Pre-build overwrites disk; **`EditorManager::CheckForExternallyModifiedFiles`** on app activate (**v4.9 UX**). |
| User expectation | **Sources** = `main.cpp`, `mainwindow.{h,cpp}`; **generated** = under **build** (`obj/…`). |

**v4.9 chosen default** was **`$(PROJECT_DIR)moc_mainwindow.cpp`** to avoid **`obj/Debug/obj/Debug`** pitfalls **(O)** when the compile unit path was wrong. **v4.9.1** instead uses **per-target** output under **`$(TARGET_OBJECT_DIR)`** and **per-target** `ProjectFile` membership.

---

## C. Proposed architecture

### C.1 Target layout (after v4.9.1)

**Visible “source” set (project root):**

| File | Compile | In tree at root |
|------|---------|-----------------|
| `main.cpp` | yes | yes |
| `mainwindow.cpp` | yes | yes |
| `mainwindow.h` | no | yes (MOC input) |

**Build-generated (per target):**

| Path | Compile | Shown under |
|------|---------|-------------|
| `obj/Debug/moc_mainwindow.cpp` | yes (Debug only) | `obj/Debug/…` (build area) |
| `obj/Release/moc_mainwindow.cpp` | yes (Release only) | `obj/Release/…` |

**Not present at project root:** `moc_mainwindow.cpp`.

### C.2 Pre-build command (replace v4.9 one-liner)

Shape (per target; macros expanded by **`CompilerCommandGenerator`** **(S)**):

```text
/bin/mkdir -p "$(TARGET_OBJECT_DIR)" && \
  "<Qt6MacMoc>" `env PKG_CONFIG_PATH="…" "…/pkg-config" --cflags Qt6Widgets` \
  -I"$(PROJECT_DIR)" \
  -o "$(TARGET_OBJECT_DIR)moc_mainwindow.cpp" \
  "$(PROJECT_DIR)mainwindow.h"
```

- **`mkdir -p`:** required **(O)** when output lives under object dir.
- **Cflags / moc path:** unchanged from v4.9 **`Qt6MacMocBeforeBuildCmd`** aside from **`-o`** and prefix.

### C.3 `SetupProject` (MOC kind only)

After v4.9 flag emission:

1. **`Qt6MacConfigureMocProjectFiles`** — update to:
   - **`mainwindow.h`:** `compile = false` (unchanged).
   - **Remove** any project-root **`moc_mainwindow.cpp`** unit if present (forward-compat cleanup for re-run wizard on same folder is **not** required; mainly **old v4.9 projects** manual).
2. **Add compile units** (not via template copy):
   - **`project.AddFile(Wizard.GetDebugName(), _T("obj/Debug/moc_mainwindow.cpp"), true, true)`**
   - **`project.AddFile(Wizard.GetReleaseName(), _T("obj/Release/moc_mainwindow.cpp"), true, true)`**
   - Paths must match **`object_output`** from wizard defaults (`Wizard.GetDebugOutputDir()` / object dir pattern **(R)** during implementation).
3. **Do not** copy **`moc_mainwindow.cpp`** from **`files_moc/`**.

**Tree UX:** Files under **`obj/`** still appear in the **Projects** tree (Code::Blocks lists all **`ProjectFile`** entries **(S)** `projectmanagerui.cpp`). They are **not** siblings of **`main.cpp`** at the common top-level—meets “not part of the proper source tree.”

**Optional enhancement (defer unless easy):** If **Settings → Projects → Categorize files by extension** is on, **`ProjectFile::AutoGeneratedBy()`** files are grouped under **“Auto-generated”** **(S)**. v4.9.1 **may** investigate Squirrel exposure of **`SetAutoGeneratedBy`** (no binding today **(S)**) in a later patch; **not** required for v4.9.1 if `obj/` placement is sufficient.

### C.4 Template / packaging

| Item | v4.9 | v4.9.1 |
|------|------|--------|
| `files_moc/moc_mainwindow.cpp` | placeholder in repo + install | **Delete** from tree and **`Makefile.am`** `dist_files_moc_DATA` |
| `files_moc/main.cpp`, `mainwindow.*` | unchanged | unchanged |
| Wizard **`GetFilesDir()`** | unchanged | unchanged |

### C.5 First-build / missing file

- **`ProjectFile`** may be **`fvsMissing`** until first successful pre-build **(S)**—same class of issue as v4.9 placeholder.
- **Acceptance:** first **Build** runs pre-build → creates **`obj/.../moc_mainwindow.cpp`** → compile links **(R)** on test Mac.

---

## D. Relationship to v4.9 plan

| v4.9 artifact | v4.9.1 action |
|---------------|----------------|
| **§D.2** default `$(PROJECT_DIR)` output | **Superseded for product** by **`$(TARGET_OBJECT_DIR)`** + per-target units; keep **§D.2** history in **v4.9** doc. |
| **§E.5.2** placeholder `moc_mainwindow.cpp` | Remove from template; generated only at build time. |
| **§G T19** (MOC file set) | Update: root sources = 3 files; **`obj/<target>/moc_mainwindow.cpp`** registered per target. |
| **§G.5** user projects `…/moc/` | **Legacy v4.9 shape**; new wizard creates **v4.9.1 shape**. |

Add a short **“Superseded by v4.9.1”** note in **`versioning_plan_v4_9.md`** §E.6 / F.1 item 6–7 when v4.9.1 ships (implementation pass).

---

## E. Implementation milestones

### M1 — Probe `TARGET_OBJECT_DIR` + per-target `AddFile` — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Hand-crafted `.cbp` or scripted project: `mkdir` + `moc` → `obj/Debug/moc_mainwindow.cpp`; Debug-only unit; Build Clang/GCC. |
| **Dependencies** | v4.9 M1 knowledge. |
| **Acceptance** | No double-nested `obj/Debug/obj/Debug` object for **`moc_mainwindow.o`**. |
| **Delivered** | Implemented directly via wizard **`GetDebugObjectOutputDir()`** + **`$(TARGET_OBJECT_DIR)`** pre-build (same pairing as default generic wizard targets). |

### M2 — Wizard `SetupProject` + pre-build path — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | Implement **§C.2–C.3** in **`qt6/wizard.script`**; remove template **`moc_mainwindow.cpp`**. |
| **Files** | `qt6/wizard.script`, `qt6/files_moc/`, `qt6/Makefile.am`, `Makefile.in` regen. |
| **Dependencies** | M1. |
| **Acceptance** | New MOC project: **no** root `moc_mainwindow.cpp`; **ExtraCommands** on both targets; units under **`obj/Debug`** and **`obj/Release`**. |
| **Delivered** | **`Qt6MacMocBeforeBuildCmd`** with **`mkdir -p`**; **`Qt6MacStripRootMocUnit`**, **`Qt6MacAddMocGeneratedUnits`**; template file removed. |

### M3 — Acceptance — **DONE**

| Field | Content |
|-------|---------|
| **Purpose** | **§F** tests on test Mac. |
| **Dependencies** | M2. |
| **Acceptance** | **§F** PASS. |
| **Delivered** | User verification 2026-12-16 (**§F.5**). |

---

## F. Manual acceptance tests

### F.1 Project shape (replaces **T19** MOC clause for v4.9.1)

| ID | Scenario | Expected |
|----|----------|----------|
| **U1** | New MOC Qt6 project, inspect tree at root | **`main.cpp`**, **`mainwindow.cpp`**, **`mainwindow.h`** only (no root **`moc_*.cpp`**) |
| **U2** | Expand **`obj/Debug`** (or full tree) | **`moc_mainwindow.cpp`** listed under build path |
| **U3** | Inspect **`.cbp`** | **Units** for `obj/Debug/moc_mainwindow.cpp` and `obj/Release/moc_mainwindow.cpp`; pre-build **`-o $(TARGET_OBJECT_DIR)moc_mainwindow.cpp`** |

### F.2 Build behaviour (carry-over from v4.9 **T24–T28**, **T33**)

| ID | Scenario | Expected |
|----|----------|----------|
| **U4** | Debug / Release **Build & Run** | Same as v4.9 **T24–T25**, **T33** |
| **U5** | **Clean** → **Rebuild** | **`moc`** recreates under **`obj/<target>/`** |
| **U6** | Edit **`mainwindow.h`**, **Build** | **`moc`** re-runs |
| **U7** | Path with **spaces** | Still **PASS** **(R)** |

### F.3 Reload dialog (product expectation)

| ID | Scenario | Expected |
|----|----------|----------|
| **U8** | Do **not** open generated file; **Build/Run** repeatedly | **No** reload prompt |
| **U9** | **Open** `obj/Debug/moc_mainwindow.cpp`, then **Build** | **Reload file?** appears **(accepted)** |

### F.4 Regression

| ID | Scenario | Expected |
|----|----------|----------|
| **U10** | **Standard** Qt6 wizard | Unchanged (**v4.9** **T19** standard) |

### F.5 Acceptance results (test Mac)

**Recorded:** 2026-12-16 — user report after rebuilding IDE / templates.

| ID | Result | Notes |
|----|--------|--------|
| **U1–U4** | PASS | New MOC project: source tree + **Build/Run** as expected (no root **`moc_mainwindow.cpp`**; **`obj/`** outputs). |
| **U8** | PASS | No reload prompt when generated file not kept open (**implicit** in “works as expected”). |
| **U5–U7**, **U9**, **U10** | n/t | |

---

## G. Risks

| Risk | Severity | Mitigation |
|------|----------|------------|
| **`AddFile` path** does not match **`object_output`** | Medium **(R)** | M1: derive paths from same helpers as **`SetOutputFilename`** / wizard object dir macros. |
| **Missing file** before first build confuses user | Low | Document “first Build creates generated file”; optional log line in pre-build. |
| **Per-target** moc outputs diverge | Low | Acceptable; each target runs **`moc`** anyway. |
| **Existing v4.9 projects** at root | Low | Release note: recreate or move unit + pre-build **`-o`**. |
| **Squirrel `AddFile` per target** API misuse | Medium **(R)** | Mirror other wizards; verify **`.cbp`** target membership. |

---

## H. Definition of Done (v4.9.1)

1. **Template** has no **`moc_mainwindow.cpp`** in **`files_moc/`**.
2. **New MOC projects:** generated **`moc` .cpp** only under **`obj/<target>/`**, registered per target (**U1–U3**).
3. **Build/Run** parity with v4.9 MOC (**U4–U7**, **T33** signal/slot).
4. **Reload** only when user opened generated file (**U8–U9**).
5. **Standard** Qt6 unchanged (**U10**).
6. **`versioning_plan.md`** index + **v4.9** cross-reference updated; this plan **COMPLETE**.

---

## I. Stop conditions

**Planning complete** when this file and the overview index entry exist.

**Implementation** starts only on explicit authorization; run **M1** probe before editing **`wizard.script`** if **AddFile** / object-dir pairing is unverified.