# Android Arduino Wizard v5.0A (active plan)

Forward implementation plan from **A10.1** and **A11**. **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md).

**Goal:** **[A10.1](versioning_plan_v5_0A10.1.md)** delivers **SerialUSBManager** as owner of the **Android USB serial runtime**: a **versioned APK** (releases on [`tbgitoo/android_usb_serial`](https://github.com/tbgitoo/android_usb_serial)) containing **trusted bootstrap + provisioning** via Termux **`RUN_COMMAND`**, but **not** precompiled native USB binaries — natives are built in Termux from **pinned Git** and installed through the APK protocol. **[A11](#a11--codeblocks-wizard-provisioning-arduino-only)** provisions **Arduino CLI**, five **builtin tools**, patches, and **ordinary projects** — **installing the pinned APK** and **consuming** the A10.1 runtime interface, **not** cloning, building, or provisioning `android_usb_serial`.

Normative layout history: [A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative) (H3 baseline; execution moves to A10.1).

**Authoritative history (A1–A10):** [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) — baseline through **A8**, gates **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D**; **A9** discovery patch; **A8-H** implementation (**H3/H4-A/H5**); **A10** install + CLI validation.

**Authoritative runtime (current system):** [reports/android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).

**Termux consolidation (plan text):** [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md) — **H4-B** cleanup **not executed** (needs explicit approval).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (manager, bridge, patches). Sister-repo edits allowed; no commits unless requested.

---

## Status (2027-01-01)

| Item | State |
|------|--------|
| **A1–A10** | **COMPLETED** — [archive](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a9-a10) ([A4–A8](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a4-t-through-a8)) |
| **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D** | **CLOSED** — [archive](versioning_plan_v5_0A_done.md) |
| **G3-R** | **PARTIAL** — Android runtime **PASS** (**A10**); desktop **linux** regression **NOT TESTED** |
| **A8-H** | **H3/H4-A/H5 done**; **H4-B** **NOT EXECUTED** |
| **A10.1** | **I4 IMPLEMENTATION COMPLETE** · **I5 NEXT** · **I6 PLANNED** · **V after I6** — [plan](versioning_plan_v5_0A10.1.md) |
| **A11** | **PENDING** — wizard + project gen (depends on **A10.1** USB runtime + **I6** Arduino interface; **does not** build natives) |

**Ownership (2027-01-01):** [A10.1 §1.1](versioning_plan_v5_0A10.1.md#11-responsibility-split) — SerialUSBManager owns optional **I6** Arduino install/patches; A11 **consumes** Intents/API only.

---

## Gates (forward)

| Gate | Blocks | Status |
|------|--------|--------|
| **G3-R** (desktop **linux** `serial-discovery`) | Claiming full regression closure | **OPEN** — no host; Android **PASS** in [A10 record](versioning_plan_v5_0A_done.md#a10--install-and-cli-validation) |
| **adafruit:samd** / board identity **B** | Wizard upload/monitor FQBN UX | **OPEN** — no platform on reference tablet ([A10](versioning_plan_v5_0A_done.md#a10--install-and-cli-validation)) |
| **A8-H H4-B** | Experiment tree cleanup | **OPEN** — not executed; [manifest](versioning_plan_v5_0A_A8H_cleanup.md) |

Closed gates and **A9/A10** matrices — [archive](versioning_plan_v5_0A_done.md).

---

## Execution order

**Do not renumber** historical milestones. Forward work:

```text
A10.1  (SerialUSBManager — USB runtime + APK)
  →
A11    (Code::Blocks — Arduino CLI + builtins + projects)
```

| Milestone | Focus | Prerequisite | Status |
|-----------|--------|--------------|--------|
| **A10.1** | USB GUI, connect (**I5**), USB + optional Arduino provision (**I6**), validated APK | **A10** + [runtime reference](../reports/android_arduino_runtime_reference.md) | **I5 NEXT** — [versioning_plan_v5_0A10.1.md](versioning_plan_v5_0A10.1.md) |
| **A11** | Wizard UX, projects, CLI consumption | **A10.1** interface (USB + Arduino) | **PENDING** |

**A10.1 is a separate top-level milestone** (not an A11 subtask). Do not renumber A1–A10.

---

## Completed work (summary through A10)

| Milestone | Outcome | Archive |
|-----------|---------|---------|
| **A4-T**–**A8** | Manager, IPC, provision, bridge registry | [A4-T–A8](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a4-t-through-a8) |
| **A9** | Patched **serial-discovery**; Termux build; mock IPC **PASS** | [A9](versioning_plan_v5_0A_done.md#a9--android-serial-discovery-adapter-implementation) |
| **A8-H** | **`~/.local/bin`** layout, H3 install script, H5 regression **PASS** | [A8-H](versioning_plan_v5_0A_done.md#a8-h--termux-consolidation-implementation-2026-12-31) |
| **A10** | Patched discovery in builtin slot; **`board list`** CPX **PASS**; identity **A** **PASS** / **B** blocked | [A10](versioning_plan_v5_0A_done.md#a10--install-and-cli-validation) |

Full transcripts, SHA-256, test logs, and rollback steps are **only** in the archive (lossless).

---

## A10.1 — SerialUSBManager (forward summary)

**Authoritative plan:** [versioning_plan_v5_0A10.1.md](versioning_plan_v5_0A10.1.md).

**Owns:** USB GUI + status; native USB provisioning (short/long ops); **bootstrap** vs **provisioning** split; env.sh-**free** canonical runtime ([§5.4](versioning_plan_v5_0A10.1.md#54-mandatory-envsh-free-runtime-inspected-consumers)); receiver path; APK; USB runtime manifest.

**Does not own:** `arduino-cli.yaml`, Arduino CLI/builtins, patches (apply), `env.sh` as mandatory install, Code::Blocks wizard.

**A11 dependency:** **GitHub-release** APK artifact + documented ops/Intents — wizard **installs APK** (when missing) and **requests** read-only runtime verification; when provisioning is needed, wizard **opens SerialUSBManager’s setup flow** ([first-run contract](#serialusbmanager-first-run-contract-a101--a11-consumer)) — wizard **must not** `git clone`/`make` `android_usb_serial`, run H3/provisioning scripts, or edit APK Java.

---

## A11 — Code::Blocks wizard provisioning (Arduino only)

**Status:** **PENDING** — harmonized 2026-12-31 with [A10.1](versioning_plan_v5_0A10.1.md). No wizard code written in planning tasks.

**Design precedent:** [versioning_plan_v4_1.md](versioning_plan_v4_1.md) OGRE-Next — constrained native helpers; consent; idempotent skip; **ordinary project generation** last.

**Normative contracts:** [runtime reference §13 + Appendix A–B](../reports/android_arduino_runtime_reference.md), [v5.0 objectives](versioning_plan_v5_0.md) (Uno fallback, init failure vs no board).

**Scope boundary:** A11 is **wizard UX + Arduino project generation** and **consumes** SerialUSBManager for **USB runtime (I3/I4/I5)** and **optional Arduino toolchain (I6)**. Not a generic Termux installer.

### Responsibility boundary (governing — 2027-01-01)

| Component | Owns |
|-----------|------|
| **A10.1 / SerialUSBManager** | [A10.1 §1.1](versioning_plan_v5_0A10.1.md#11-responsibility-split): USB GUI; **Connect** (**I5**); USB runtime install/repair; **optional** Arduino CLI + five builtins + **both patches** (**I6**); **baseline `arduino-cli.yaml`** (create/verify/repair — **I6**); Android **consumer API** for Code::Blocks |
| **A11 / Code::Blocks** | APK detect/install (pinned release); **Intent** into SerialUSBManager for USB setup + **Arduino tooling** install/verify when needed; wizard pages; **`arduino-cli` / `board list`** with `--config-file`; **read/consult/modify** `arduino-cli.yaml` (preserve **`directories.data`** invariant); compiler profile; templates; **wizard/project manifest** (consumer of **I6** install truth) — **no** `env.sh` |

**Forbidden in A11:** `git clone` / **`make`** for **USB or Arduino** natives; apply **serial-discovery** / **ctags** patches in wizard; **`RUN_COMMAND`**; ctl **`install`/`repair`** for USB or Arduino; duplicate SerialUSBManager provisioning UI; modify APK Java.

**Historical plan text** (wizard-owned Arduino Git/build) in §A11.2–A11.3 below is **superseded** for **native install** by **I6** — retain flow structure but replace **AndroidGitAcquire / AndroidPatchApply / AndroidRuntimeBuild** for the six toolchain binaries with **SerialUSBManager I6** handoff. **Do not rewrite** full A11.3 in this task.

### SerialUSBManager first-run contract (A10.1 — A11 consumer)

Authoritative UX and ops live in [A10.1 §8–9](versioning_plan_v5_0A10.1.md#9-gui--provisioning-ux). **A11 consumes** this contract; it does **not** reimplement the GUI.

**Distribution:** SerialUSBManager ships as a **signed APK** through **[`tbgitoo/android_usb_serial` GitHub releases](https://github.com/tbgitoo/android_usb_serial)**. The release APK embeds **bootstrap** (`serialusb-runtimectl` staging) and the **provisioning capability**; it does **not** bundle prebuilt manager/bridge/PTY natives. Natives come from **pinned** `android_usb_serial` Git sources, **built in Termux**, and **installed** only through the APK **`RUN_COMMAND`** operation protocol.

**On SerialUSBManager first launch (A10.1):**

1. Check **Termux** and **Termux:API** prerequisites.
2. Check whether the **native USB runtime** is installed and **valid** (`probe` / `verify`).
3. If valid → normal GUI (descriptor viewer + status).
4. If missing or incomplete → offer **Install native support** or **Later**.

The **check is mandatory** on first launch when the runtime is not already valid. **Installation is user-approved and deferrable.** The **raw USB descriptor viewer** remains usable **without** the native runtime. SerialUSBManager **must not** block the entire application merely because Termux provisioning is incomplete. The first-run prompt **must not repeat every launch** when the runtime is already valid.

**Persistent runtime controls (A10.1 GUI — not duplicated in A11):** **Info**, USB **Install** / **Update-repair**, **Start manager**; **Connect** per device (**I5**); optional **Arduino install/repair** (**I6**). Status via **Refresh** + probe/**status** chain — no separate Status button.

**A11 when the wizard needs USB discovery / PTY support:**

1. Detect whether **`com.tb.serialusbmanager`** is installed.
2. Verify APK **identity / `versionCode`** against the **A10.1 interface** minimum recorded in the wizard manifest.
3. Offer **user-approved APK install** from the **pinned release artifact** if missing or incompatible.
4. Request USB runtime status through **`verify_only`** (or equivalent read-only op) on the documented A10.1 interface.
5. If **valid** → continue Arduino provisioning.
6. If **missing / incomplete / invalid** → **Intent** into SerialUSBManager **setup / first-run**; user chooses **Install** or **Later**; wizard **does not** run ctl **`install`/`repair`** itself or show a second Install/Repair UI.
7. When the wizard path **requires** a working USB stack (e.g. **`AndroidArduinoVerify(discovery)`**), **resume** only after a **verified** runtime result (re-probe / wait on **runtime_result** or op record per [A10.1 §7.3](versioning_plan_v5_0A10.1.md#73-long-running-operation-contract)); user **Later** → wizard may continue only on paths that do **not** require discovery (e.g. offline Uno), with clear copy that serial discovery needs provisioning.

**Prerequisites:** **Termux** and **Termux:API** remain **external**, user-installed. SerialUSBManager surfaces missing prerequisites with **actionable** instructions. A11 **may display** those diagnostics when returned by the A10.1 interface but **must not** independently reimplement the same prerequisite checks. **Do not assume** that **Android USB device permission** is required merely to **install** the native runtime — USB authorization remains a **separate** step when a **physical device** is provisioned ([A10.1](versioning_plan_v5_0A10.1.md) does not open `termux-usb` from the provisioning GUI).

### A11.1 Existing infrastructure to reuse

| Asset | Role | A11 use |
|-------|------|---------|
| `resources/config.script` | Registers **`arduino`** project wizard (all platforms) | Unchanged registration; Android path **inside** `wizard.script` |
| `resources/arduino/wizard.script` | Toolchain detect, `board list`, FQBN, `sketch.yaml`, templates, `arduino-cli compile` target | **Extend** with `__ANDROID__` / Termux branch **before** macOS Homebrew logic; preserve Uno offline + connected-board flows ([archive](versioning_plan_v5_0A_done.md#board-identity-and-matching-separate-acceptance)) |
| `resources/arduino/files/*` | Templates including CPX neopixel | Unchanged generation; **do not** claim CPX compile until platform gate closed |
| `Wizard.AutoDetectCompiler("arduino-cli")` | Resolves compiler profile master → executable | After provisioning, master should be **`~/.local/bin`** parent (see §A11.8) |
| `IO.ExecuteAndGetOutputAndError` | Used today for `board list` without `--config-file` | **Android:** must use absolute **`--config-file`** (runtime reference §3.2) — wizard + plugin follow-up |
| `src/plugins/arduino/arduino_cli_shared.cpp` | `ExecuteArduinoBoardList` — synchronous `board list` | **Gap:** no `--config-file` today; A11 should add Android config path or env ([open design](#a11-13-open-design-choices)) |
| OGRE helpers `macgit.*`, `macpatch.*`, `maccmake.*` | Pattern for **compiled-in** ids | **`#if defined(__ANDROID__)`** Arduino helpers only — **not** USB runtime |
| `arduino-cli.yaml` | **`directories.data` = absolute `$HOME`** (not `$HOME/packages`) | **A10.1 I6** creates baseline, verify/repair (preserve user keys); A11 **reads/consults** for wizard/CLI; may **modify** when workflows require — must preserve **`directories.data`**; always **`--config-file`** absolute path |
| Patches | `android_usb_serial/patches/` (serial-discovery + planned ctags) | **A10.1 I6 applies** at install; wizard manifest references **patch SHA**; Code::Blocks plugin may ship **read-only** copies — [A10.1 §15](versioning_plan_v5_0A10.1.md#15-patch-ownership-cross-milestone) |
| A10.1 APK + interface | [A10.1 §12](versioning_plan_v5_0A10.1.md#12-apk-deliverable-contract-for-a11) | Wizard ships **pinned GitHub-release** APK; runtime via **`verify`** + **setup Intent** — **no** H3 shell; **no** wizard-driven ctl `install`/`repair`/`update` |

**Does not exist yet (A11):** `AndroidGitAcquire` (Arduino repos only); `AndroidUsbRuntimeEnsure`; `AndroidApkInstall`; Android wizard pages; Squirrel `__ANDROID__` branch ([`config.script`](src/plugins/scriptedwizard/resources/config.script)).

### A11.2 Architectural flow (OGRE-Next analogue)

```text
BeginWizard (Arduino, Android only)
  → Arduino toolchain probe (Termux PREFIX, git, go, clang, pkg deps — §A11.3 A; not a duplicate of SerialUSBManager Termux:API checks)
  → SerialUSBManager APK probe → user-approved install only if missing/incompatible (§A11.3 G) — pinned GitHub-release artifact
  → AndroidUsbRuntimeProbe (verify_only) → valid: continue | missing/invalid: Intent → SerialUSBManager setup (Install / Later) (§A11.3 H)
  → When discovery path required: wait for verified runtime_result; user Later → offline/Uno-eligible paths only
  → User notices (allow-external-apps; device USB auth only when provisioning hardware — separate from runtime install)
  → **I6 handoff (normative):** SerialUSBManager **arduino_install** / **arduino_verify** — six binaries, both patches, baseline yaml (§A11.3 E superseded for install)
  → **Legacy helpers (§A11.3 B–D):** AndroidGitAcquire / AndroidPatchApply / AndroidRuntimeBuild — **do not run** for toolchain on Android; retained as pattern reference only
  → AndroidArduinoVerify(configured) — consume **I6** manifest; five builtins + config dump via **`--config-file`**
  → Existing Arduino pages: CLI detect, board list --config-file, core check, compiler, project path
  → Generate ordinary project (unchanged templates)
```

USB manager, bridge, A4-T, and **serial-discovery** runtime behavior stay in **A10.1 / existing stacks** — A11 **does not** build USB natives or modify APK source. **A4-T** unchanged; canonical receiver path is **A10.1** deliverable.

### A11.3 Required constrained native helpers (proposed)

Add **`#if defined(__ANDROID__)`** implementation in scriptedwizard (new `.cpp/.h` files; bind in `wiz.cpp` like `Wiz_MacGitAcquire`). Names are **proposed** — final names may differ; contracts must match.

#### A. Toolchain / path probe

| Squirrel API (proposed) | C++ responsibility | Inputs | Output report fields | Success | Cancel | Idempotence |
|-------------------------|-------------------|--------|----------------------|---------|--------|-------------|
| `Wizard.AndroidTermuxProbe()` | Verify `PREFIX`, `git`, `go`, `clang`, `make`, `pkg-config`, `python`; read `HOME` | None | `access`, per-tool paths, versions | All required tools **works** | N/A (read-only) | N/A |

**Does not** run `pkg install` automatically ([A8-H §15.3](versioning_plan_v5_0A_A8H_cleanup.md)) — wizard shows **actionable** message for **Arduino build** dependencies; optional confirmed `pkg install` only for a **fixed enumerated package set** if a follow-up helper is added (**open** — prefer **manual** Termux deps per reference tablet). **Does not** duplicate **Termux / Termux:API** prerequisite probes owned by **SerialUSBManager first-run** — if the A10.1 interface returns prerequisite diagnostics, the wizard **may surface** them verbatim.

#### B. Pinned Git acquisition (MacGitAcquire model)

| API (proposed) | Model | Inputs | Fixed compile-time table |
|----------------|-------|--------|---------------------------|
| `Wizard.AndroidGitProbe()` / `AndroidGitTry(path)` | `MacGitProbe` | Optional saved git path | |
| `Wizard.AndroidGitAcquire(sourceId, explanation, confirmLabel)` | `MacGitAcquire` | **`sourceId` only** | See §A11.4 table |

**Rules (same as macgit):** consent before network/clone; if **`~/git/<name>`** exists and **`git rev-parse HEAD`** ≠ pinned commit → **`alreadyPresent` false**, **do not** reset/clean — fail with **unexpected checkout** message; cancel → no mutation.

#### C. Revision-guarded patches (MacPatch model)

| API (proposed) | Model | Inputs |
|----------------|-------|--------|
| `Wizard.AndroidPatchProbe(patchId, sourceRoot)` | `MacPatchProbe` | `patchId` + **expected** `sourceRoot` for that id |
| `Wizard.AndroidPatchApply(patchId, sourceRoot, explanation, confirmLabel)` | `MacPatchApply` | Packaged patch file resolved in C++ |

**Patch ids (proposed, two essential):**

| patchId | sourceRoot | Packaged artifact | Revision guard |
|---------|------------|-------------------|----------------|
| `arduino-ctags-v5.8-arduino12-regex` | `~/git/arduino-ctags` @ `740e75e1…` | `resources/patches/ctag_regex_test.patch` (copy from `android/patches/`) | `git rev-parse` must match pin |
| `serial-discovery-v1.5.2-android` | `~/git/arduino-serial-discovery` @ `fcbd39ac…` | `serial-discovery-v1.5.2-android.patch` (from sister repo; ship in plugin tarball) | same |

**States:** `applicable` / `already_applied` / `unexpected_source` / `unsupported_version` — same semantics as [macpatch.h](src/plugins/scriptedwizard/macpatch.h). **ctags:** after patch, wizard triggers **fixed** `autoheader && autoconf` step via build helper (not script-composed shell).

#### D. Fixed native build + install (MacCMakeOgreNext model)

| API (proposed) | Inputs | Operations (compile-time) |
|----------------|--------|---------------------------|
| `Wizard.AndroidRuntimeBuild(buildId, explanation, confirmLabel)` | **`buildId` only** | Runs **one** approved command sequence in a **controlled** cwd; **no** indiscriminate `make clean` on trees that already satisfy skip rules (§A11.7) |
| `Wizard.AndroidRuntimeInstallStaged(buildId, explanation, confirmLabel)` | **`buildId` only** | Copy-built artifact to canonical path via **backup → verify → activate** |

**Build-skip criteria (OGRE M5 — before any compile):** pinned **`HEAD`** for that component’s source; required **patch state** (`already_applied` where applicable); **recorded build configuration** id (compile-time constants per `buildId`); **installed artifact** exists, executable, and passes validity probe (`--version`, `ctags +regex`, etc.); **installation manifest** on device lists component **installed** with matching **source pin + patch ids** — **no rebuild** merely because the wizard opened.

**Post-build verification:** SHA-256 of **installed** binaries is written to the **per-installation manifest** (wizard state file under `~/.config/` or similar). Later runs compare against **that** manifest — **not** against historical reference-tablet digests in [runtime reference Appendix A](../reports/android_arduino_runtime_reference.md) (those identify reference artifacts only, not universal cross-build acceptance).

**buildId → Arduino components only:**

| buildId | Source tree | Install target |
|---------|-------------|----------------|
| `arduino-cli` | `~/git/arduino-cli` | `~/.local/bin/arduino-cli` |
| `serial-monitor-0.15.0` | `~/git/arduino-serial-monitor` | `~/packages/builtin/tools/serial-monitor/0.15.0/serial-monitor` |
| `mdns-discovery-1.1.0` | `~/git/arduino-mdns-discovery` | `…/mdns-discovery/1.1.0/mdns-discovery` |
| `dfu-discovery-0.1.2` | `~/git/arduino-dfu-discovery` | `…/dfu-discovery/0.1.2/dfu-discovery` (M1-J CGO — [v5.0 §M1-J](versioning_plan_v5_0.md)) |
| `ctags-5.8-arduino12` | `~/git/arduino-ctags` | `…/ctags/5.8-arduino12/ctags` |
| `serial-discovery-1.5.2-patched` | `~/git/arduino-serial-discovery` | `…/serial-discovery/1.5.2/serial-discovery` (backup `.m1-pre-a10.bak`) |

**No** `android-usb-manager` / `android-usb-bridge` buildIds in A11.

Same safe-build policy: no indiscriminate `make clean`; staged install; per-install SHA in **Arduino manifest** — not historical tablet digests.

#### E. Arduino config verify

| API (proposed) | Action |
|----------------|--------|
| `Wizard.AndroidArduinoConfigEnsure(explanation, confirmLabel)` | **Verify** `~/.config/arduino-cli/arduino-cli.yaml` exists and **`directories.data`** resolves to **absolute `$HOME`** (packages under `$HOME/packages/` — **not** `directories.data = $HOME/packages`); if missing/invalid → **Intent** to SerialUSBManager **I6** install/repair (**I6** owns baseline create — no blind template overwrite); wizard may **patch yaml** for workflow needs while preserving invariant; all CLI invocations use **`--config-file`**; **never** source `env.sh` |

#### F. Verification (Arduino levels)

| API (proposed) | Checks |
|----------------|--------|
| `Wizard.AndroidArduinoVerify(level)` | **`configured`:** `arduino-cli config dump` + five builtin paths; **`discovery`:** empty-bus `board list` with `--config-file` — **assumes** USB runtime valid per A10.1 |

**Hardware** optional for acceptance (empty bus sufficient).

#### G. SerialUSBManager APK (wizard-managed; Termux:API is not)

| API (proposed) | Responsibility |
|----------------|----------------|
| `Wizard.AndroidApkProbe(packageId)` | Read-only: is **`com.tb.serialusbmanager`** installed; `versionCode` / `versionName`; signing certificate summary (via `dumpsys package` or Android API from Code::Blocks JNI — **mechanism TBD in implementation**) |
| `Wizard.AndroidApkInstall(apkArtifactId, explanation, confirmLabel)` | Install **pinned [`tbgitoo/android_usb_serial` release](https://github.com/tbgitoo/android_usb_serial)** APK (vendored in plugin resources at ship time); user-approved package-install flow; wait; re-probe; **skip** when compatible APK already installed |

**Contract fields (written to installation manifest when install succeeds):**

| Field | Source |
|-------|--------|
| USB runtime git pin | **A10.1** USB manifest (not Arduino manifest) |
| Application ID | `com.tb.serialusbmanager` |
| APK `versionCode` / `versionName` | **A10.1 contract** minimum (baseline **1** / **1.0** until A10.1 ships) |
| APK file SHA-256 | Hash of wizard-shipped or repo-built **release** artifact |
| Signing certificate | Record issuer / SHA-256 of signing cert for identity match on upgrade |
| Install mechanism | **Constrained helper only** — **not** silent `pm install -r` from Termux as the production path |

**Installation strategy (plan — verify during implementation):** Code::Blocks on Android (Termux:X11) should use a **fixed Intent** to hand off to the system package installer (e.g. `ACTION_VIEW` / `ACTION_INSTALL_PACKAGE` on a `content://` or `file://` URI for the pinned APK), with **explicit user consent** in the wizard before launch; handle **cancel** and **failure** without partial runtime activation. **UNVERIFIED:** exact Intent + URI permissions on current tablet API level — investigate `SerialUSBManager` / Termux storage when implementing; document chosen API in manifest.

**Idempotence:** Skip install when installed package matches **A10.1 contract** (`versionCode` minimum, signing cert, recorded release APK SHA). **Update** to a newer pinned release is a **separate**, user-approved wizard action — **never** automatic.

**Termux:API** — external user prerequisite; wizard does not install it; SerialUSBManager reports gaps (A11 may display).

**APK artifact:** Built and signed in **A10.1**; published on **GitHub releases**; A11 **vendors** the pinned release in plugin resources — **no** Gradle/on-device APK build; **no** Java changes to SerialUSBManager in A11. APK contains **bootstrap + ctl**; **not** prebuilt USB native binaries.

#### H. USB runtime via A10.1 (no native duplicate)

| API (proposed) | Responsibility |
|----------------|----------------|
| `Wizard.AndroidUsbRuntimeProbe()` | **Read-only:** A10.1 **`verify`** / USB manifest; structured **valid / missing / incomplete / invalid** — **no** Termux `make` or ctl **`install`/`repair`/`update`** from Code::Blocks |
| `Wizard.AndroidUsbRuntimeEnsure(explanation, confirmLabel)` | If probe **valid** → success without mutation. If not → **Intent** to SerialUSBManager **setup / first-run** ([§contract](#serialusbmanager-first-run-contract-a101--a11-consumer)); user **Install** or **Later**. When wizard **requires** USB stack: **async** wait on **runtime_result** / op record ([A10.1 §7.3](versioning_plan_v5_0A10.1.md#73-long-running-operation-contract)) after user starts install in **SerialUSBManager** — **does not** treat GUI close or comm timeout as failure; re-probe record. **Repair** / **Update** → **only** inside SerialUSBManager UI — wizard **re-verifies** after user action, does **not** trigger repair silently or auto-update pins |

Wizard **must not** invoke `a8h-h3-tablet.sh`, `make` in `android_usb_serial`, install `serialusb-*`, run provisioning scripts, or **`source env.sh`**. On failure: user uses **SerialUSBManager** (Install / Repair / Retry) or wizard **re-probes** — **no** wizard USB build fallback.

### A11.4 Pinned source manifest (authoritative pins)

All checkouts under **`~/git/`** ([A8-H §15.1](versioning_plan_v5_0A_A8H_cleanup.md)). URLs/commits from [runtime reference Appendix A](../reports/android_arduino_runtime_reference.md) — **do not substitute versions**.

| sourceId | Repository URL | Pin (full SHA) | Directory |
|----------|----------------|----------------|-----------|
| `arduino-cli` | `https://github.com/arduino/arduino-cli.git` | `969ba18d7fe0fa5deb77f8f6859936814e008e78` | `~/git/arduino-cli` |
| `arduino-serial-monitor` | `github.com/arduino/serial-monitor` | `13b8e8058fd5c3eb24e97cba091f3a897aa20afb` | `~/git/arduino-serial-monitor` |
| `arduino-serial-discovery` | `github.com/arduino/serial-discovery` | `fcbd39ac7c612a1dd8a9a300d0534324315e5908` | `~/git/arduino-serial-discovery` |
| `arduino-mdns-discovery` | `github.com/arduino/mdns-discovery` | `435f0445a9d70f48d7bbd4910da23394e8a44bf9` | `~/git/arduino-mdns-discovery` |
| `arduino-dfu-discovery` | `github.com/arduino/dfu-discovery` | `d8474a7eb0279e7afb30ebd0a5f5de97fbb29530` | `~/git/arduino-dfu-discovery` |
| `arduino-ctags` | `github.com/arduino/ctags` | `740e75e1dca4adaaae8e66f16fc1573220235107` | `~/git/arduino-ctags` |

**Not in A11 manifest:** `android_usb_serial` — see [A10.1](versioning_plan_v5_0A10.1.md) USB runtime manifest (`07a516c` reference baseline on tablet).

**Note:** Historical tablet used `~/arduino-cli`; A11 standardizes on **`~/git/arduino-cli`**. Do not delete legacy `~/arduino-cli` if present.

### A11.5 Runtime installation sequence (wizard order)

Ordered pipeline (each step skippable per §A11.7 when Arduino manifest + probes are valid):

1. **Arduino Termux toolchain** — compile-time tools per runtime reference §10 (§A11.3 A); **not** a second Termux:API install check (delegated to SerialUSBManager / A10.1 diagnostics).
2. **`allow-external-apps`** — user notice for APK install Intent when needed.
3. **`AndroidApkProbe` / `AndroidApkInstall`** — user-approved install of **pinned GitHub-release** APK only when missing or incompatible (§A11.3 G).
4. **`AndroidUsbRuntimeProbe`** — **verify_only** first; **`AndroidUsbRuntimeEnsure`** opens **SerialUSBManager setup** when invalid — user **Install** or **Later**; when discovery required, block until **verified** runtime or user accepts offline path; honor **long-running** op completion via A10.1 contract ([§7.3](versioning_plan_v5_0A10.1.md#73-long-running-operation-contract)); **no** wizard ctl `install`/`repair`; **no** `env.sh`.
5. **Directories** — `~/packages`, `~/git`, `~/.config/arduino-cli` (USB dirs: **A10.1 I3**; Arduino toolchain + baseline yaml: **I6**).
6. **Arduino toolchain** — **`AndroidArduinoToolingEnsure`** (proposed): **verify_only** → SerialUSBManager **I6** install/repair Intent when invalid — **replaces** wizard steps **6–10** below for Android (**I6** owns git/patch/native build + baseline yaml).
6–10. *(Superseded on Android — historical §A11.3 B–D)* **`AndroidGitAcquire`**, **`AndroidPatchApply`**, build/install builtins, **`arduino-cli`**, **`AndroidArduinoConfigEnsure`** install-from-template — **not** executed by A11; see [A10.1 §13 I6](versioning_plan_v5_0A10.1.md#13-milestone-specifications).
11. **`AndroidArduinoVerify(discovery)`** — empty-bus `board list` with `--config-file` (USB stack **verified** per step 4 when this level runs).
12. **Proceed** to existing Arduino wizard pages + project generation.

**Manager start/kill** — **not** A11; user or A10.1 / maintainer scripts. **No** `~/experiments/*` dependency.

### A11.6 Android-specific concerns (planned)

| Topic | A11 plan |
|-------|----------|
| **A. SerialUSBManager APK** | **GitHub-release** artifact; A11 installs **A10.1-built** pinned APK when missing/incompatible only (§A11.3 G) |
| **B. USB runtime** | **A10.1** native provision (Git pin + Termux build via APK **`RUN_COMMAND`**); wizard **verify** + **setup Intent** — **no** wizard `make` / scripts |
| **C. Termux / Termux:API** | User-installed; **SerialUSBManager first-run** checks and messaging; A11 **does not** duplicate; **RUN_COMMAND** allowlist for **`com.tb.serialusbmanager`** — A10.1 |
| **D. Receiver path** | **A10.1** canonical `~/.local/lib/serialusb/serialusb-receiver` — A11 validates via **verify** contract only |
| **E. Manager/bridge** | Owned by A10.1 provision; A11 does not start/stop manager; **preserves** existing operational manager + bridge |
| **F. USB permission** | **Not** required for **runtime install**; separate when **physical device** provisioned; user education on board list (archive) |
| **G. Discovery** | `AndroidArduinoVerify` — CLI path only; **missing runtime ≠ empty USB bus** — wizard copy must distinguish |
| **H. Repair / Update** | **SerialUSBManager GUI only**; repair must not silent pin change; update never automatic |

### A11.7 Idempotence, rollback, safety (OGRE M5)

Second wizard run on a healthy tablet — **must not rebuild merely because the wizard opened** when installation manifest + probes show a **valid existing installation**:

| Stage | Skip when |
|-------|-----------|
| APK install | Compatible APK already installed per A10.1 contract (version, signing, SHA) |
| USB runtime probe / setup | A10.1 **`verify`** valid — **no** setup Intent; **no** ctl rebuild when manifest + verify agree |
| USB long install (user in SerialUSBManager) | Wizard **does not** auto-restart install; comm loss → re-probe op record, **not** wizard `repair`/`update` |
| Git acquire (Arduino) | `HEAD` equals pin |
| Patch | `already_applied` |
| Arduino build | §A11.3 D criteria + **Arduino manifest** valid |
| Project generation | **Always** runs (new project) |

**Manifest ownership:**

| Manifest | Owner | Path (proposed) |
|----------|-------|-----------------|
| USB runtime | **A10.1** | `~/.config/android_usb_serial/runtime-manifest.json` |
| Arduino wizard | **A11** | `~/.config/codeblocks/arduino-wizard-manifest.json` (or plugin-agreed path) |

**Mismatch / upgrade:** wrong Arduino `HEAD` → stop; **“Rebuild Arduino runtime”** consent before destructive Arduino rebuild. USB **repair** / **pin changes** / **release updates** → user via **SerialUSBManager** only (Repair / Update controls); wizard **re-verifies**; does not `make clean` USB trees or silently change USB git pin.

**Safe replace (Arduino):** `serial-discovery.m1-pre-a10.bak`, packages tarball before discovery replace.

**Interrupted run:** no Arduino binary activate without backup + verify.

### A11.8 Project-generation integration (unchanged format)

After provisioning **or** when verify reports **already satisfied**:

**When USB runtime is absent** (user chose **Later** or verify failed): explain that **serial discovery / PTY support** requires **SerialUSBManager native provisioning**; offer to **open SerialUSBManager setup**; allow **cancel** without changing Arduino or USB installs; **do not** treat as **empty USB bus**.

**When USB runtime is valid:** continue with Arduino CLI and builtin-tool provisioning; **do not** claim **`adafruit:samd`** is installed; **do not** claim sketch **compile**, **upload**, or **serial monitoring** is validated.

1. Set / refresh Code::Blocks **arduino-cli** compiler profile to `~/.local/bin` (or `ARDUINO_CLI_CONFIG_FILE` in environment for plugin — **open**).
2. **`ArduinoDetectToolchainAndConfigure`** — skip Homebrew on Android; require probe success.
3. **`arduino-cli board list --format json`** with **`--config-file ~/.config/arduino-cli/arduino-cli.yaml`** — distinguish:
   - **Init failure** → hard error (do not fall back to Uno) ([v5.0 wizard policy](versioning_plan_v5_0.md)).
   - **Empty `detected_ports`** → Uno offline path allowed.
   - **CPX on bus without platform **B**** → list port / heuristic FQBN; **Uno fallback** if user chooses offline; **do not** auto-install `adafruit:samd` in A11.
4. Existing **`SetupProject()`** → `arduino-cli compile --build-path build --libraries libraries` in generated target — **A11 does not claim compile success** for SAMD without **adafruit:samd** gate.
5. Serial Monitor plugin still uses `ExecuteArduinoBoardList` — Android follow-up must pass config file ([§A11.1 gap](#a11-13-open-design-choices)).

Templates: `files-template` / `files-template-cpx-neopixel` per selected FQBN unchanged.

### A11.9 Validation sequence (A11 acceptance)

**A11 acceptance scope:** provisioning on the **existing reference tablet** (and equivalent configured device), preserving **A10** behavior — **not** independent **clean-device** one-shot reproducibility (§A11.13).

**Provisioning acceptance** (empty bus sufficient; CPX optional for extended smoke):

| Step | Command / probe | Criterion |
|------|-----------------|-----------|
| V0 | A10.1 APK | Installed **`com.tb.serialusbmanager`** per A10.1 contract (GitHub-release pin: version, signing, SHA) |
| V1 | A10.1 USB runtime | **`verify`** valid **or** user completed install via **SerialUSBManager setup**; manifest valid; maintainer **`serialusb-list`** smoke optional; USB stack **without** **`env.sh`** — wizard did **not** run H3/`make` |
| V2 | `AndroidArduinoVerify(configured)` | Five builtin paths; **`directories.data`** absolute `$HOME` |
| V3 | `cd /tmp && arduino-cli board list --config-file … --format json` | A10-class init; no `/dev` permission denied |
| V4 | Arduino manifest | Arduino source pins, patch ids, per-install SHA-256s (not historical Appendix A) |
| V5 | Idempotent re-run | Second wizard skips APK + Arduino build when manifests valid; USB skip via A10.1 **`verify`** only (no native rebuild); new project still generated |
| V6 | Wizard project step | `--config-file` `board list`; Uno fallback; **A10 discovery behavior preserved** |

**Optional maintainer (not A11 default):** `a10-cpx-discovery-test.sh`, `make test`, CPX plug — [A8-H §15.6](versioning_plan_v5_0A_A8H_cleanup.md).

**A11 acceptance criteria (summary):**

1. **Valid A10.1 APK** (pinned **GitHub release**) + USB runtime verified through **A10.1 interface** / **SerialUSBManager setup** — **not** wizard-native USB clone/build/install.
2. Arduino CLI + five builtins + two patches; canonical layout §9 for **Arduino paths**.
3. Pinned Arduino sources; mismatched checkout **safe stop**.
4. Idempotent second run (OGRE M5) for Arduino; USB idempotence defers to A10.1.
5. Empty-bus **V3** + project generation; **A10** discovery preserved.
6. **Does not** claim: **clean-device** one-shot; **adafruit:samd**; CPX compile; BOSSA upload; serial-monitor PTY I/O; **G3-R** linux regression.

**Stop conditions:** user cancel; APK install mismatch; user **Later** on required discovery path without accepting offline scope; A10.1 verify failure after user declined setup; Arduino patch `unexpected_source`; Arduino build failure.

**Explicitly NOT A11 acceptance:** first-time wizard provisioning on a **factory-wipe** Termux device with no manual deps — tracked as **clean-device replication** (§A11.13).

### A11.10 Relationship to v5.0 milestones (no silent expansion)

| v5.0 item | A11 delivers | Deferred gate |
|-----------|--------------|---------------|
| **M2** CLI init | Yes (provision + V2) | — |
| **M4** discovery lists bridge PTY | Runtime already **VERIFIED** (A10); wizard must invoke same CLI path | **G3-R** linux regression |
| **M3** monitor PTY I/O | **Not** A11 acceptance | FQBN / platform |
| **M5** CB Serial Monitor UI | **Not** A11 | Plugin `--config-file` + UI test |
| **M6–M8** compile/upload/E2E | **Not** A11 | **adafruit:samd**, BOSSA track |
| Wizard Uno fallback | Preserved | — |

### A11.11 Expected files to change (implementation)

| Path | Change |
|------|--------|
| `src/plugins/scriptedwizard/androidgit.cpp` / `.h` (new) | Pinned `AndroidGitAcquire` |
| `src/plugins/scriptedwizard/androidpatch.cpp` / `.h` (new) | Two patch ids + packaged resources |
| `src/plugins/scriptedwizard/androidruntimebuild.cpp` / `.h` (new) | Arduino `buildId` only + staged install |
| `src/plugins/scriptedwizard/androidapk.cpp` / `.h` (new) | `AndroidApkProbe` / `AndroidApkInstall` |
| `src/plugins/scriptedwizard/androidusbruntime.cpp` / `.h` (new) | `AndroidUsbRuntimeEnsure` → A10.1 Intent/result |
| `src/plugins/scriptedwizard/wiz.cpp` | Squirrel bindings; `#if defined(__ANDROID__)` |
| `src/plugins/scriptedwizard/Makefile.am` | Compile new units on Android |
| `src/plugins/scriptedwizard/resources/patches/` | Add `ctag_regex_test.patch`, `serial-discovery-v1.5.2-android.patch` |
| `src/plugins/scriptedwizard/resources/arduino/wizard.script` | Android provisioning pages + `__ANDROID__` guards; `--config-file` on board list |
| `src/plugins/scriptedwizard/resources/arduino/` | **Arduino wizard manifest** schema; A10.1 APK metadata pointer |
| `src/plugins/scriptedwizard/resources/apk/SerialUSBManager-release.apk` (proposed) | **Pinned [`tbgitoo/android_usb_serial`](https://github.com/tbgitoo/android_usb_serial) release** — SHA in manifest; **not** built by wizard |
| `src/plugins/arduino/arduino_cli_shared.cpp` | Android: honor `ARDUINO_CLI_CONFIG_FILE` / default path — **if** not handled in wizard alone |

**Not in A11:** SerialUSBManager Java/sources; `a8h-h3-tablet.sh`; any `android_usb_serial` `make`.

### A11 implementation stages (internal)

| Stage | Focus |
|-------|--------|
| **P** | Consume [A10.1 §11](versioning_plan_v5_0A10.1.md#11-apk-deliverable-contract-for-a11) contract; Intent/result spike |
| **I1** | `AndroidApkProbe` / `AndroidApkInstall` |
| **I2** | Consume **A10.1 I6** Arduino install Intent/verify (replaces wizard `AndroidGitAcquire` / `AndroidPatchApply` on Android) |
| **I3** | Wizard **Arduino manifest** consumer + `AndroidArduinoVerify` levels |
| **I4** | `wizard.script` integration + `AndroidUsbRuntimeProbe`/`Ensure` (setup Intent) + USB-absent UX + `--config-file` |
| **V** | §A11.9 matrix on reference tablet |

**Not in A11 default:** `config.script` registration change.

### A11.12 Open design choices

1. **`PLATFORM_ANDROID` vs `defined(__ANDROID__)`** — Squirrel branch constant.
2. **Setup / first-run Intent** — exact action URI, extras, and result contract for opening SerialUSBManager provisioning from Code::Blocks (**UNVERIFIED**; depends on A10.1 **I4** + [§12](versioning_plan_v5_0A10.1.md#12-apk-deliverable-contract-for-a11) `ENSURE_RUNTIME` / setup action).
3. **Wizard wait policy** — Activity result vs polling **`runtime_result`** / op record when user returns from SerialUSBManager mid-**install** (**UNVERIFIED**).
4. **APK install Intent** on Termux:X11 (**UNVERIFIED**).
5. **Plugin-wide `ExecuteArduinoBoardList`** — `--config-file` on Android.
6. **`dfu-discovery` M1-J** — CGO recipe confirmation.
7. **Optional `pkg install` helper** — consent vs doc-only for **Arduino** packages only.
8. **GitHub release ↔ plugin vendoring** — process to refresh pinned release APK + SHA in wizard manifest when A10.1 ships (**UNVERIFIED** workflow).

**Resolved:** USB native install **A10.1** (APK bootstrap + Termux build, **not** bundled natives); **first-run / Repair / Update UX** **SerialUSBManager-only**; A11 **verify + setup Intent** only; **`arduino-cli.yaml` baseline owned by A10.1 I6** — A11 may read/consult/modify with **`directories.data`** invariant; **`env.sh` not required**; receiver path **A10.1**; historical SHA **not** acceptance thresholds; **both Arduino patches applied by I6**; Termux:API checks **not duplicated** in A11.

### A11.13 Gates explicitly outside A11

| Gate | Owner |
|------|--------|
| **G3-R** desktop `linux` `serial-discovery` | Maintainer host |
| **H4-B** experiment cleanup | User-approved manifest |
| **adafruit:samd** / identity **B** | Future milestone / optional wizard add-on |
| Sketch **compile/upload** / BOSSA | v5.0 **M6–M7** |
| Serial-monitor **PTY I/O** | v5.0 **M3** / **M5** |
| **Clean-device** one-shot reproducibility (factory-wipe Termux, no manual maintainer steps) | **Separate open gate** — not claimed by A11 acceptance (§A11.9) |

---

## Critical dependencies

| Dependency | Status |
|------------|--------|
| **Manager + IPC v1 (A8)** | **DONE** — [archive](versioning_plan_v5_0A_done.md) |
| **Patched serial-discovery (A9/A10)** | **DONE** — rollback **`.bak`** on tablet |
| **G3-R** | **PARTIAL** — Android **PASS**; **linux** **NOT TESTED** |
| **M2 / M4 (v5.0)** | **Satisfied on tablet** for discovery/init — [v5.0 status](versioning_plan_v5_0.md#document-authority-and-status-2026-12-31) |
| **adafruit:samd** (CPX FQBN **B**) | **BLOCKED** — install is separate from A11 default unless scoped |

---

## Open uncertainties

- **G3-R** desktop **linux** regression after **`sync_linux.go`** tag narrowing — **NOT TESTED**.
- **APK install Intent** on current tablet API — implementation spike (§A11.3 G, §A11.12).
- **SerialUSBManager setup / first-run Intent** and wizard **resume-after-Later** policy — depends on A10.1 I4 (§A11.12).
- **Serial-monitor** / **M3** — monitor **invoked**; **PTY I/O NOT TESTED** (FQBN/platform blocker) — runtime reference §11.

**Resolved (do not reopen without new evidence):** Termux **`-r -e`** chain; **`usb_enumeration` v1**; RUN_COMMAND async file response; M1 builtin natives; **A10** empty bus + CPX **`board list`**.

---

## Document control

- **Role:** Forward plan **A10.1** + **A11**; **A1–A10** in [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md).
- **Reorganized:** 2026-12-31 — **A9**, **A8-H** implementation, and **A10** moved lossless to archive; this file slimmed to **A11** + gates.
- **Revised:** 2026-12-31 — **A11** implementation plan (OGRE-Next precedent, constrained native helpers, manifest pins, idempotence, v5.0 scope boundary).
- **Revised:** 2026-12-31 — **A11** refinement: mandatory canonical APK receiver path; installation-manifest idempotence; safe staged builds; wizard-managed SerialUSBManager; A11 vs clean-device acceptance boundary.
- **Revised:** 2026-12-31 — **A10.1 / A11 harmonization:** SerialUSBManager owns USB native provisioning + APK; A11 Arduino-only; [versioning_plan_v5_0A10.1.md](versioning_plan_v5_0A10.1.md).
- **Revised:** 2026-12-31 — **env.sh-free** runtime; bootstrap/provisioning split; long-running USB ensure; Arduino yaml ownership.
- **Revised:** 2026-12-31 — **A11 ↔ SerialUSBManager first-run contract:** GitHub-release APK distribution; APK bootstrap without bundled natives; wizard **verify + setup Intent**; Repair/Update delegated; idempotence and wizard UX aligned with [A10.1 §8–9](versioning_plan_v5_0A10.1.md#9-gui--provisioning-ux).
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md), [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).
- **Prior revisions (A9–A10 era):** [archive document control](versioning_plan_v5_0A_done.md#document-control-archive).