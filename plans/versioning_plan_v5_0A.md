# Android Arduino Wizard v5.0A (active plan)

Forward implementation plan from **A10.1** and **A11**. **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md).

**Goal:** **[A10.1](versioning_plan_v5_0A10.1.md)** delivers **SerialUSBManager** as owner of the **Android USB serial runtime** (native Termux provision + status APK). **[A11](#a11--codeblocks-wizard-provisioning-arduino-only)** provisions **Arduino CLI**, five **builtin tools**, patches, and **ordinary projects** — consuming the A10.1 APK/runtime contract, **not** reimplementing `android_usb_serial` install.

Normative layout history: [A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative) (H3 baseline; execution moves to A10.1).

**Authoritative history (A1–A10):** [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) — baseline through **A8**, gates **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D**; **A9** discovery patch; **A8-H** implementation (**H3/H4-A/H5**); **A10** install + CLI validation.

**Authoritative runtime (current system):** [reports/android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).

**Termux consolidation (plan text):** [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md) — **H4-B** cleanup **not executed** (needs explicit approval).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (manager, bridge, patches). Sister-repo edits allowed; no commits unless requested.

---

## Status (2026-12-31)

| Item | State |
|------|--------|
| **A1–A10** | **COMPLETED** — [archive](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a9-a10) ([A4–A8](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a4-t-through-a8)) |
| **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D** | **CLOSED** — [archive](versioning_plan_v5_0A_done.md) |
| **G3-R** | **PARTIAL** — Android runtime **PASS** (**A10**); desktop **linux** regression **NOT TESTED** |
| **A8-H** | **H3/H4-A/H5 done**; **H4-B** **NOT EXECUTED** |
| **A10.1** | **PENDING** — SerialUSBManager USB runtime + APK ([plan](versioning_plan_v5_0A10.1.md)) |
| **A11** | **PENDING** — Arduino wizard provisioning (depends on **A10.1**) |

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
| **A10.1** | USB GUI, status transport, native runtime provision, validated APK | **A10** + [runtime reference](../reports/android_arduino_runtime_reference.md) | **PENDING** — [versioning_plan_v5_0A10.1.md](versioning_plan_v5_0A10.1.md) |
| **A11** | Arduino-only wizard provisioning | **A10.1** validated APK + runtime interface | **PENDING** |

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

**A11 dependency:** validated APK artifact + documented ops/Intents — wizard **installs APK** and **requests** runtime verify/provision; wizard **must not** `git clone`/`make` `android_usb_serial` or edit APK Java.

---

## A11 — Code::Blocks wizard provisioning (Arduino only)

**Status:** **PENDING** — harmonized 2026-12-31 with [A10.1](versioning_plan_v5_0A10.1.md). No wizard code written in planning tasks.

**Design precedent:** [versioning_plan_v4_1.md](versioning_plan_v4_1.md) OGRE-Next — constrained native helpers; consent; idempotent skip; **ordinary project generation** last.

**Normative contracts:** [runtime reference §13 + Appendix A–B](../reports/android_arduino_runtime_reference.md), [v5.0 objectives](versioning_plan_v5_0.md) (Uno fallback, init failure vs no board).

**Scope boundary:** A11 provisions **Arduino toolchain + config** and delegates **USB serial runtime** to **SerialUSBManager (A10.1)**. Not a generic Termux installer.

### Responsibility boundary (governing)

| Component | Owns |
|-----------|------|
| **A10.1 / SerialUSBManager** | See [A10.1 §1](versioning_plan_v5_0A10.1.md#1-governing-architecture) |
| **A11 / Code::Blocks** | APK install; **invoke** A10.1 runtime interface (long-running **install** tolerated — §A11.3 H); Arduino Git/patch/build; **own** `~/.config/arduino-cli/arduino-cli.yaml` (`directories.data` = absolute `$HOME`, **not** `$HOME/packages`); wizard UX; **Arduino manifest** — **no** `env.sh` |

**Forbidden in A11:** `android_usb_serial` source acquire; manager/bridge `make`; `serialusb-list`/`receiver` install; `TermuxRunCommandTransport` / APK source changes; `AndroidRuntimeBuild` for USB components.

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
| `android_usb_serial/config/arduino-cli.yaml` (template) | **`directories.data` = absolute `$HOME`** | **A11** installs/verifies `~/.config/arduino-cli/arduino-cli.yaml` via `AndroidArduinoConfigEnsure`; **A10.1 does not** install or overwrite this file |
| Patches | `android/patches/ctag_regex_test.patch`; `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` | **A11 applies** both to **Arduino** trees; patch files shipped in plugin `resources/patches/`; serial-discovery patch **authoritative in sister repo** — identity = **patch file SHA** in Arduino manifest ([A10.1 §14](versioning_plan_v5_0A10.1.md#14-patch-ownership-cross-milestone)) |
| A10.1 APK + interface | [versioning_plan_v5_0A10.1.md](versioning_plan_v5_0A10.1.md) §10–11 | Wizard consumes **prebuilt APK**; runtime via **`ENSURE_RUNTIME`** / `verify` op — **no** H3 shell |

**Does not exist yet (A11):** `AndroidGitAcquire` (Arduino repos only); `AndroidUsbRuntimeEnsure`; `AndroidApkInstall`; Android wizard pages; Squirrel `__ANDROID__` branch ([`config.script`](src/plugins/scriptedwizard/resources/config.script)).

### A11.2 Architectural flow (OGRE-Next analogue)

```text
BeginWizard (Arduino, Android only)
  → Prerequisites probe (Termux, git, go, clang, pkg deps; Termux:API user-installed)
  → SerialUSBManager APK probe → user-approved install/update (§A11.3 G) — pinned A10.1 artifact
  → AndroidUsbRuntimeEnsure → request A10.1 verify/install via APK interface (§A11.3 H)
  → User notices (allow-external-apps, USB — not all automatable)
  → For each Arduino sourceId: AndroidGitAcquire under ~/git/ (skip if HEAD matches)
  → AndroidPatchApply — ctags + serial-discovery only (skip if already_applied)
  → AndroidRuntimeBuild / InstallStaged — Arduino builtins + arduino-cli only (§A11.7 skip rules)
  → AndroidArduinoVerify(configured) — five builtins + config dump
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

**Does not** run `pkg install` automatically ([A8-H §15.3](versioning_plan_v5_0A_A8H_cleanup.md)) — wizard shows **actionable** message; optional confirmed `pkg install` only for a **fixed enumerated package set** if a follow-up helper is added ( **open** — prefer **manual** Termux deps per reference tablet).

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
| `Wizard.AndroidArduinoConfigEnsure(explanation, confirmLabel)` | Install or verify `~/.config/arduino-cli/arduino-cli.yaml` from packaged template; **`directories.data` must be absolute `$HOME`** (Arduino packages under `$HOME/packages/` — **not** `directories.data = $HOME/packages`); all CLI invocations use **`--config-file`**; **never** source `env.sh` |

#### F. Verification (Arduino levels)

| API (proposed) | Checks |
|----------------|--------|
| `Wizard.AndroidArduinoVerify(level)` | **`configured`:** `arduino-cli config dump` + five builtin paths; **`discovery`:** empty-bus `board list` with `--config-file` — **assumes** USB runtime valid per A10.1 |

**Hardware** optional for acceptance (empty bus sufficient).

#### G. SerialUSBManager APK (wizard-managed; Termux:API is not)

| API (proposed) | Responsibility |
|----------------|----------------|
| `Wizard.AndroidApkProbe(packageId)` | Read-only: is **`com.tb.serialusbmanager`** installed; `versionCode` / `versionName`; signing certificate summary (via `dumpsys package` or Android API from Code::Blocks JNI — **mechanism TBD in implementation**) |
| `Wizard.AndroidApkInstall(apkArtifactId, explanation, confirmLabel)` | Install **A10.1-shipped** APK from plugin resources; user-approved package-install flow; wait; re-probe |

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

**Idempotence:** Skip when package matches **A10.1 contract** `versionCode` + signing + recorded APK SHA.

**Termux:API** — external prerequisite; wizard does not install it.

**APK artifact:** Built and signed in **A10.1**; A11 ships pinned APK in plugin resources — **no** Gradle/on-device APK build; **no** Java changes to SerialUSBManager in A11.

#### H. USB runtime via A10.1 (no native duplicate)

| API (proposed) | Responsibility |
|----------------|----------------|
| `Wizard.AndroidUsbRuntimeProbe()` | Read A10.1 USB manifest if present; optional lightweight checks (`serialusb-list` smoke from Termux **read-only** — **open**) |
| `Wizard.AndroidUsbRuntimeEnsure(explanation, confirmLabel)` | APK **`ENSURE_RUNTIME`**: `verify_only` first; `install`/`repair` if needed — **async** for long ops ([A10.1 §7.3](versioning_plan_v5_0A10.1.md#73-long-running-operation-contract)); wizard waits for **completion** `runtime_result`, not short timeout; **does not** treat GUI close or comm timeout as build failure |

Wizard **must not** invoke `a8h-h3-tablet.sh`, `make` in `android_usb_serial`, install `serialusb-*`, or **`source env.sh`**. On failure: SerialUSBManager or retry **Ensure** — no wizard USB build fallback.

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

1. **Termux prerequisites** — Termux:API (user), `allow-external-apps`, USB; tool packages per runtime reference §10 (doc-only or optional confirmed helper).
2. **`AndroidApkProbe` / `AndroidApkInstall`** — user-approved install of **A10.1-validated** APK (§A11.3 G).
3. **`AndroidUsbRuntimeEnsure`** — A10.1 **`verify`** then **`install`** if needed; honor **long-running** completion ([A10.1 §7.3](versioning_plan_v5_0A10.1.md#73-long-running-operation-contract)); **no** wizard USB build; **no** `env.sh`.
4. **Directories** — `~/packages`, `~/git`, `~/.config/arduino-cli` (USB dirs created by A10.1).
5. **`AndroidGitAcquire`** — **Arduino upstream repos only** (§A11.4).
6. **`AndroidPatchApply`** — ctags; serial-discovery (patch from plugin; sister-repo SHA recorded).
7. **Build/install builtins** — order per runtime reference §10; staged + backup for serial-discovery.
8. **Build/install `arduino-cli`** → `~/.local/bin/arduino-cli`.
9. **`AndroidArduinoConfigEnsure`** — verify `arduino-cli.yaml` / `directories.data`.
10. **`AndroidArduinoVerify(discovery)`** — empty-bus `board list` with `--config-file` (USB stack must already work).
11. **Proceed** to existing Arduino wizard pages + project generation.

**Manager start/kill** — **not** A11; user or A10.1 / maintainer scripts. **No** `~/experiments/*` dependency.

### A11.6 Android-specific concerns (planned)

| Topic | A11 plan |
|-------|----------|
| **A. SerialUSBManager APK** | A11 installs **A10.1-built** APK only (§A11.3 G) |
| **B. USB runtime** | **A10.1** via `AndroidUsbRuntimeEnsure` — not wizard `make` |
| **C. Termux:API / RUN_COMMAND** | Prerequisites + grant RUN_COMMAND to SerialUSBManager; A10.1 handles receiver path |
| **D. Receiver path** | **A10.1** canonical `~/.local/lib/serialusb/serialusb-receiver` — A11 validates via A10.1 contract |
| **E. Manager/bridge** | Owned by A10.1 provision; A11 does not start/stop manager |
| **F. USB permission** | User education; board list may prompt (archive) |
| **G. Discovery** | `AndroidArduinoVerify` — CLI path only |

### A11.7 Idempotence, rollback, safety (OGRE M5)

Second wizard run on a healthy tablet — **must not rebuild merely because the wizard opened** when installation manifest + probes show a **valid existing installation**:

| Stage | Skip when |
|-------|-----------|
| APK install | Matches A10.1 contract in Arduino manifest |
| USB runtime ensure | A10.1 `verify` valid; long `install` completed via **runtime_result** (comm loss → re-probe, not auto-reinstall) |
| Git acquire (Arduino) | `HEAD` equals pin |
| Patch | `already_applied` |
| Arduino build | §A11.3 D criteria + **Arduino manifest** valid |
| Project generation | **Always** runs (new project) |

**Manifest ownership:**

| Manifest | Owner | Path (proposed) |
|----------|-------|-----------------|
| USB runtime | **A10.1** | `~/.config/android_usb_serial/runtime-manifest.json` |
| Arduino wizard | **A11** | `~/.config/codeblocks/arduino-wizard-manifest.json` (or plugin-agreed path) |

**Mismatch / upgrade:** wrong Arduino `HEAD` → stop; **“Rebuild Arduino runtime”** consent before destructive Arduino rebuild. USB upgrades → user via SerialUSBManager or **Ensure** — wizard does not `make clean` USB trees.

**Safe replace (Arduino):** `serial-discovery.m1-pre-a10.bak`, packages tarball before discovery replace.

**Interrupted run:** no Arduino binary activate without backup + verify.

### A11.8 Project-generation integration (unchanged format)

After provisioning **or** when verify reports **already satisfied**:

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
| V0 | A10.1 APK | Installed **`com.tb.serialusbmanager`** per A10.1 contract (version, signing, SHA) |
| V1 | A10.1 USB runtime | **`AndroidUsbRuntimeEnsure`** + manifest valid; maintainer **`serialusb-list`** smoke; USB stack works **without** sourcing **`env.sh`** |
| V2 | `AndroidArduinoVerify(configured)` | Five builtin paths; **`directories.data`** absolute `$HOME` |
| V3 | `cd /tmp && arduino-cli board list --config-file … --format json` | A10-class init; no `/dev` permission denied |
| V4 | Arduino manifest | Arduino source pins, patch ids, per-install SHA-256s (not historical Appendix A) |
| V5 | Idempotent re-run | Second wizard skips Arduino build when manifest valid; USB skip via A10.1 verify |
| V6 | Wizard project step | `--config-file` `board list`; Uno fallback; **A10 discovery behavior preserved** |

**Optional maintainer (not A11 default):** `a10-cpx-discovery-test.sh`, `make test`, CPX plug — [A8-H §15.6](versioning_plan_v5_0A_A8H_cleanup.md).

**A11 acceptance criteria (summary):**

1. **Valid A10.1 APK** + USB runtime verified through **A10.1 interface** (not wizard-native USB install).
2. Arduino CLI + five builtins + two patches; canonical layout §9 for **Arduino paths**.
3. Pinned Arduino sources; mismatched checkout **safe stop**.
4. Idempotent second run (OGRE M5) for Arduino; USB idempotence defers to A10.1.
5. Empty-bus **V3** + project generation; **A10** discovery preserved.
6. **Does not** claim: **clean-device** one-shot; **adafruit:samd**; CPX compile; BOSSA upload; serial-monitor PTY I/O; **G3-R** linux regression.

**Stop conditions:** A10.1 ensure failure; Arduino patch `unexpected_source`; Arduino build failure; user cancel; APK install mismatch.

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
| `src/plugins/scriptedwizard/resources/apk/SerialUSBManager-release.apk` (proposed) | **Prebuilt A10.1** artifact — SHA in manifest; **not** built by wizard |
| `src/plugins/arduino/arduino_cli_shared.cpp` | Android: honor `ARDUINO_CLI_CONFIG_FILE` / default path — **if** not handled in wizard alone |

**Not in A11:** SerialUSBManager Java/sources; `a8h-h3-tablet.sh`; any `android_usb_serial` `make`.

### A11 implementation stages (internal)

| Stage | Focus |
|-------|--------|
| **P** | Consume [A10.1 §11](versioning_plan_v5_0A10.1.md#11-apk-deliverable-contract-for-a11) contract; Intent/result spike |
| **I1** | `AndroidApkProbe` / `AndroidApkInstall` |
| **I2** | `AndroidGitAcquire` + `AndroidPatchApply` (Arduino only) |
| **I3** | `AndroidRuntimeBuild` (Arduino buildIds) + manifest |
| **I4** | `wizard.script` integration + `AndroidUsbRuntimeEnsure` + `--config-file` |
| **V** | §A11.9 matrix on reference tablet |

**Not in A11 default:** `config.script` registration change.

### A11.12 Open design choices

1. **`PLATFORM_ANDROID` vs `defined(__ANDROID__)`** — Squirrel branch constant.
2. **`AndroidUsbRuntimeEnsure` mechanism** — Activity result vs broadcast completion (**UNVERIFIED**; depends on A10.1 I4).
3. **APK install Intent** on Termux:X11 (**UNVERIFIED**).
4. **Plugin-wide `ExecuteArduinoBoardList`** — `--config-file` on Android.
5. **`dfu-discovery` M1-J** — CGO recipe confirmation.
6. **Optional `pkg install` helper** — consent vs doc-only.

**Resolved:** USB native install **A10.1**; **`arduino-cli.yaml` owned by A11**; **`env.sh` not required** for production; receiver path **A10.1**; historical SHA **not** acceptance thresholds; serial-discovery patch **applied by A11**.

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
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md), [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).
- **Prior revisions (A9–A10 era):** [archive document control](versioning_plan_v5_0A_done.md#document-control-archive).