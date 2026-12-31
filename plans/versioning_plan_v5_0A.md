# Android Arduino Wizard v5.0A (active plan)

Forward implementation plan from **A11** onward. **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md).

**Goal:** Code::Blocks wizard **provisions** the validated Android Arduino runtime (manager, bridge, patched discovery, builtins, APK path) idempotently — see [A8-H §15 installation contract](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative).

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
| **A11** | **PENDING** — only forward milestone |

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
A11  (wizard provisioning)
```

| Milestone | Focus | Prerequisite | Status |
|-----------|--------|--------------|--------|
| **A11** | Code::Blocks wizard provisioning ([A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative)) | **A10** + runtime reference | **PENDING** |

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

## A11 — Code::Blocks wizard provisioning (implementation plan)

**Status:** **PENDING** — this section is the **implementation-ready plan** (2026-12-31). No wizard code written in this task.

**Design precedent:** [versioning_plan_v4_1.md](versioning_plan_v4_1.md) OGRE-Next wizard — **scripted wizard** orchestrates **constrained native helpers** (`MacGitAcquire`, `MacPatchProbe` / `MacPatchApply`, `MacCMakeOgreNext`); **no** general shell API; consent before mutation; **idempotent** skip when checkout/patch/install already valid; **ordinary project generation** last.

**Normative contracts:** [A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative), [runtime reference §13 + Appendix A–B](../reports/android_arduino_runtime_reference.md), [v5.0 objectives](versioning_plan_v5_0.md) (Uno fallback, dynamic PTY, distinguish init failure vs no board).

**Scope boundary:** A11 provisions the **Arduino runtime** then runs the **existing** Arduino project wizard path (`resources/arduino/wizard.script`). It is **not** a generic Termux installer and **not** a separate custom wizard registration.

### A11.1 Existing infrastructure to reuse

| Asset | Role | A11 use |
|-------|------|---------|
| `resources/config.script` | Registers **`arduino`** project wizard (all platforms) | Unchanged registration; Android path **inside** `wizard.script` |
| `resources/arduino/wizard.script` | Toolchain detect, `board list`, FQBN, `sketch.yaml`, templates, `arduino-cli compile` target | **Extend** with `__ANDROID__` / Termux branch **before** macOS Homebrew logic; preserve Uno offline + connected-board flows ([archive](versioning_plan_v5_0A_done.md#board-identity-and-matching-separate-acceptance)) |
| `resources/arduino/files/*` | Templates including CPX neopixel | Unchanged generation; **do not** claim CPX compile until platform gate closed |
| `Wizard.AutoDetectCompiler("arduino-cli")` | Resolves compiler profile master → executable | After provisioning, master should be **`~/.local/bin`** parent (see §A11.8) |
| `IO.ExecuteAndGetOutputAndError` | Used today for `board list` without `--config-file` | **Android:** must use absolute **`--config-file`** (runtime reference §3.2) — wizard + plugin follow-up |
| `src/plugins/arduino/arduino_cli_shared.cpp` | `ExecuteArduinoBoardList` — synchronous `board list` | **Gap:** no `--config-file` today; A11 should add Android config path or env ([open design](#a11-13-open-design-choices)) |
| OGRE helpers `macgit.*`, `macpatch.*`, `maccmake.*` | Pattern for **compiled-in** ids, probe/apply, formatted reports | **Pattern only** — Mac/Win guards; Android needs **`#if defined(__ANDROID__)`** siblings, not reuse of `Mac*` on Termux |
| `android_usb_serial/config/a8h-h3-tablet.sh` | Idempotent install reference (H3) | **Behavioral spec** for copy destinations; wizard must **not** shell out to arbitrary paths — native helper runs **fixed** argv (see §A11.3) |
| `android_usb_serial/config/env.sh`, `config/arduino-cli.yaml` | Canonical env + **`directories.data = $HOME`** | Install from pinned **`android_usb_serial`** checkout |
| Patches | `codeblocks-macos/android/patches/ctag_regex_test.patch`; `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` | Packaged into plugin `resources/patches/` **or** applied from **`~/git/android_usb_serial/patches/`** after acquire — **no** script-supplied patch path |

**Does not exist yet (A11 deliverable):** any `__ANDROID__` wizard helper in `src/plugins/scriptedwizard/`; Android-specific wizard pages; **`PLATFORM_ANDROID`** (or equivalent) constant in Squirrel — today `wizard.script` only branches **MSW** vs **MAC** vs default ([`config.script`](src/plugins/scriptedwizard/resources/config.script) registers Arduino on Android).

### A11.2 Architectural flow (OGRE-Next analogue)

```text
BeginWizard (Arduino, Android only)
  → Prerequisites probe (Termux, git, go, clang, pkg deps; Termux:API user-installed)
  → SerialUSBManager APK probe → user-approved install/update if needed (§A11.3 G)
  → User notices (allow-external-apps, USB — not all automatable)
  → For each pinned sourceId: acquire Git checkout under ~/git/ (skip if matching HEAD)
  → For each required patchId: probe → confirm → apply (skip if already applied)
  → Native build stages only when skip rules fail (§A11.7) → staged install
  → Verify against installation manifest (not historical reference SHAs)
  → Optional: manager start if socket absent (§A11.7 — never restart running manager)
  → Existing Arduino pages: CLI detect, board list, core check, compiler page, project path
  → Generate ordinary project (unchanged templates)
```

Arduino CLI, manager, bridge, and pluggable discovery **behavior** stay in their respective stacks — the wizard **does not** reimplement USB or discovery protocol. **A4-T** transport remains **broadcast + RUN_COMMAND**; A11 ships an APK whose **`RUN_COMMAND_PATH`** targets the **canonical receiver** (§A11.5 step 9–10).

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

**buildId → command (historical reference — use DERIVED commands only when build required):**

| buildId | Source tree | Build when required | Preferred build policy | Install target |
|---------|-------------|---------------------|-------------------------|----------------|
| `arduino-cli` | `~/git/arduino-cli` | `go build -o <staged>` in tree (no clean of unrelated artifacts) | Staged output outside tree or `bin/arduino-cli-staged` | `~/.local/bin/arduino-cli` |
| `serial-monitor-0.15.0` | `~/git/arduino-serial-monitor` | `GOOS=android GOARCH=arm64 go build -o <staged> .` | Incremental Go build | `~/packages/builtin/tools/serial-monitor/0.15.0/serial-monitor` |
| `mdns-discovery-1.1.0` | `~/git/arduino-mdns-discovery` | same pattern | Incremental Go build | `…/mdns-discovery/1.1.0/mdns-discovery` |
| `dfu-discovery-0.1.2` | `~/git/arduino-dfu-discovery` | M1-J CGO recipe ([v5.0 §M1-J](versioning_plan_v5_0.md)) | Staged build dir — **avoid** wholesale clean of working tree | `…/dfu-discovery/0.1.2/dfu-discovery` |
| `ctags-5.8-arduino12` | `~/git/arduino-ctags` | `configure` + `make ctags` in tree or dedicated `build-android/` | **Do not** `make clean` if configured tree + `+regex` binary already valid | `…/ctags/5.8-arduino12/ctags` |
| `serial-discovery-1.5.2-patched` | `~/git/arduino-serial-discovery` | `go build` after patch | Backup `.m1-pre-a10.bak` before replace | `…/serial-discovery/1.5.2/serial-discovery` |
| `android-usb-manager` | `~/git/android_usb_serial/manager` | **`make`** (or `make all`) — **not** `make clean all` unless explicit rebuild consent | Preserve running manager; build to `manager/bin/` then stage | `~/.local/bin/android_usb_serial_manager` |
| `android-usb-bridge` | `~/git/android_usb_serial/bridge` | **`make ptyserial`** — **not** `make clean ptyserial` unless rebuild consent | Stage `ptyserial`, `libusbuart.so`, launcher script | `~/.local/bin`, `~/.local/lib/android_usb_serial/` |

**Success** requires build exit code **and** staged install verification **and** manifest update. **Preserve** currently installed working binaries until staged replacement passes verification.

**DERIVED / revalidate in A11:** `dfu-discovery` CGO line-by-line; exact `arduino-cli` module path — use Appendix A **HISTORICAL** commands as starting point only.

#### E. Runtime layout / config install

| API (proposed) | Action |
|----------------|--------|
| `Wizard.AndroidRuntimeInstallLayout(explanation, confirmLabel)` | Fixed copy: `env.sh`, `arduino-cli.yaml`, `serialusb-list` / `serialusb-receiver` from **`android_usb_serial`** build artifacts; create `~/.android_usb_serial/{run,state}`; **`packages` tarball backup** to `~/experiments/ARCHIVE/` before discovery replace (mirror H3) |

#### F. Verification (no hardware required for “installed”)

| API (proposed) | Checks |
|----------------|--------|
| `Wizard.AndroidRuntimeVerify(level)` | **`configured`:** `config dump` from `/tmp` with `--config-file`; **`operational`:** `manager.sock` + `PING`; **`discovery`:** empty-bus `board list` JSON without `/dev` error — **does not** require CPX plugged |

**Hardware connected** is **out of band** for install completeness (A8-H §15 idempotence: unplugged CPX must not fail “installed”).

#### G. SerialUSBManager APK (wizard-managed; Termux:API is not)

| API (proposed) | Responsibility |
|----------------|----------------|
| `Wizard.AndroidApkProbe(packageId)` | Read-only: is **`com.tb.serialusbmanager`** installed; `versionCode` / `versionName`; signing certificate summary (via `dumpsys package` or Android API from Code::Blocks JNI — **mechanism TBD in implementation**) |
| `Wizard.AndroidApkInstall(apkArtifactId, explanation, confirmLabel)` | Locate **pinned APK** (built from pinned `android_usb_serial` commit); launch **user-approved** Android package-install flow; wait; re-probe |

**Contract fields (written to installation manifest when install succeeds):**

| Field | Source |
|-------|--------|
| `android_usb_serial` Git pin | §A11.4 |
| Application ID | `com.tb.serialusbmanager` ([`app/build.gradle`](android_usb_serial/SerialUSBManager/app/build.gradle)) |
| APK `versionCode` / `versionName` | Bumped on each A11-required APK change (baseline **1** / **1.0**) |
| APK file SHA-256 | Hash of wizard-shipped or repo-built **release** artifact |
| Signing certificate | Record issuer / SHA-256 of signing cert for identity match on upgrade |
| Install mechanism | **Constrained helper only** — **not** silent `pm install -r` from Termux as the production path |

**Installation strategy (plan — verify during implementation):** Code::Blocks on Android (Termux:X11) should use a **fixed Intent** to hand off to the system package installer (e.g. `ACTION_VIEW` / `ACTION_INSTALL_PACKAGE` on a `content://` or `file://` URI for the pinned APK), with **explicit user consent** in the wizard before launch; handle **cancel** and **failure** without partial runtime activation. **UNVERIFIED:** exact Intent + URI permissions on current tablet API level — investigate `SerialUSBManager` / Termux storage when implementing; document chosen API in manifest.

**Idempotence:** If installed package **matches** required `versionCode` + signing identity **and** `AndroidApkProbe` confirms **`RUN_COMMAND_PATH`** expectation (receiver path probe via packaged metadata or post-install **`serialusb-list`** smoke — §A11.9), **skip** install.

**Termux:API** remains a **separate external prerequisite** (user installs from store); wizard **does not** install Termux:API. **SerialUSBManager** is **project-owned** and **is** installed/updated by the wizard.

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
| `android_usb_serial` | sibling remote (user manifest) | **Pin at implementation** (reference tablet `07a516c` — record in manifest file, bump only deliberately) | `~/git/android_usb_serial` |

**Note:** Historical tablet also used `~/arduino-cli`; A11 standardizes on **`~/git/arduino-cli`** per §15. Wizard **must not** delete `~/arduino-cli` if present.

### A11.5 Runtime installation sequence (wizard order)

Ordered pipeline (each step skippable per §A11.7 when installation manifest + probes are valid):

1. **Termux prerequisites** — user/doc: Termux:API app (user-installed, not wizard), `allow-external-apps`, USB host; optional `pkg install` list: `git`, `golang`, `clang`, `make`, `python`, `libusb`, `pkg-config` (runtime reference §10). **`AndroidApkProbe`** may run here (install deferred until steps 9–10 once canonical receiver exists).
2. **Directories** — `~/.local/bin`, `~/.local/lib/android_usb_serial`, `~/.local/lib/serialusb`, `~/.config/arduino-cli`, `~/.config/android_usb_serial`, `~/.android_usb_serial/run|state`, `~/packages`, `~/git`.
3. **`AndroidGitAcquire`** — sister repo + Arduino upstream repos (order: `android_usb_serial` first for config/patches/scripts).
4. **`AndroidPatchApply`** — ctags regex; serial-discovery Android (on discovery tree only).
5. **Build builtins** — three unmodified Go tools → patched ctags → patched serial-discovery (same order as runtime reference §10).
6. **Install builtins** to `~/packages/builtin/tools/<tool>/<version>/`; **backup** prior `serial-discovery` to `serial-discovery.m1-pre-a10.bak` when replacing.
7. **`AndroidGitAcquire` / build** — `arduino-cli` → `~/.local/bin/arduino-cli`.
8. **Build/install USB stack** — staged build/install: manager, bridge, `env.sh`, `arduino-cli.yaml`, `serialusb-list`, **`serialusb-receiver`** → **`~/.local/lib/serialusb/serialusb-receiver`**, `ptyserial-launch.sh` ([A8-H layout](versioning_plan_v5_0A_A8H_cleanup.md)).
9. **APK source update (mandatory)** — In pinned `android_usb_serial`, change `TermuxRunCommandTransport.RECEIVER_SCRIPT_PATH` from `…/experiments/serialusb-a4t/serialusb-receiver` to the absolute Termux home path for **`~/.local/lib/serialusb/serialusb-receiver`** (today hardcoded in [`TermuxRunCommandTransport.java`](android_usb_serial/SerialUSBManager/app/src/main/java/com/tb/serialusbmanager/transport/TermuxRunCommandTransport.java)). Rebuild signed release APK; bump **`versionCode`** when shipping fix.
10. **`AndroidApkInstall`** — User-approved install/update of that APK (§A11.3 G). **A11 acceptance requires** installed APK using **canonical receiver path** — **no** production dependency on **`~/experiments/serialusb-a4t/`** and **no** symlink workaround as final solution.
11. **`AndroidRuntimeVerify(configured)`** — config dump from `/tmp`.
12. **Manager policy** — if **`manager.sock` absent**, offer **start manager** once; **never** stop/restart a manager or bridge that is already **operational** merely because the wizard is running.
13. **Proceed** to existing Arduino wizard toolchain + board pages.

**Wizard must not** depend on **`~/experiments/*`** for production runtime (A8-H §15). Legacy experiment trees may remain on disk but are **out of contract**.

### A11.6 Android-specific concerns (planned)

| Topic | A11 plan |
|-------|----------|
| **A. SerialUSBManager APK** | **Wizard-managed** (§A11.3 G): detect → version/signing match → user-approved install Intent → verify; not silent Termux `pm install` |
| **B. Termux:API** | **External prerequisite** — user-installed; probe `termux-usb` / `termux-battery-status`; instruct install if missing — wizard **does not** install Termux:API |
| **C. RUN_COMMAND / allow-external-apps** | Instruction page + optional `serialusb-list` probe after APK + settings (may fail until user configures Termux) |
| **D. Receiver path (mandatory)** | Production APK **`RUN_COMMAND_PATH`** = **`$HOME/.local/lib/serialusb/serialusb-receiver`** (absolute **`/data/data/com.termux/files/home/...`**); coordinated APK build + install in A11 — **not** experiment tree, **not** symlink |
| **E. Manager startup** | Start **only if** socket missing; **do not** disturb running manager/bridge; **no** Termux:Boot in A11 |
| **F. USB permission** | User education; **no** automated grants; **board list** may prompt (archive) |
| **G. IPC verification** | `AndroidRuntimeVerify(operational)` — `PING` when manager started or already running |

### A11.7 Idempotence, rollback, safety (OGRE M5)

Second wizard run on a healthy tablet — **must not rebuild merely because the wizard opened** when installation manifest + probes show a **valid existing installation**:

| Stage | Skip when |
|-------|-----------|
| Git acquire | `HEAD` equals pin |
| Patch | `already_applied` |
| Build | §A11.3 D build-skip criteria all satisfied (pin, patch state, build config id, installed artifact valid, manifest **installed**) |
| APK install | Package id + `versionCode` + signing match manifest; receiver path contract satisfied |
| Config files | Templates match installed copy (hash policy — **open** minor details) |
| Manager start | `manager.sock` responsive (**do not** restart) |
| Project generation | **Always** runs (new project) |

**Mismatch policy:** wrong `HEAD` → **stop**; user must relocate manually — **no** `git reset --hard`. **Upgrade policy:** explicit **“Rebuild / upgrade runtime”** consent before any `make clean`, destructive rebuild, or binary replace; default **skip** when manifest valid.

**Safe replace:** backup installed binary → install staged artifact → verify → update manifest SHA; on failure restore backup ( **`serial-discovery.m1-pre-a10.bak`**, `packages-pre-migration-*.tgz` pattern from H3).

**Manager / bridge:** never **`kill`** operational manager or **ptyserial** for provisioning; avoid `make clean` on trees whose **installed** outputs are still authoritative.

**Interrupted run:** no activate without backup + verify; atomic install via temp + rename where feasible.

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
| V1 | `AndroidRuntimeVerify(configured)` | Canonical layout §9; **`directories.data`** absolute `$HOME`; five builtin paths exist |
| V2 | `cd /tmp && arduino-cli board list --config-file … --format json` | No builtin download errors; no `/dev` permission denied (A10-class init) |
| V3 | APK + receiver | Installed **`com.tb.serialusbmanager`** matches manifest; **`serialusb-list`** round-trip **or** source confirms **`RECEIVER_SCRIPT_PATH`** → **`~/.local/lib/serialusb/serialusb-receiver`** |
| V4 | `AndroidRuntimeVerify(operational)` | `PING` when manager running (started this session or pre-existing) |
| V5 | Installation manifest | Records source pins, patch ids, **per-install** artifact SHA-256s (not compared to historical Appendix A digests for pass/fail) |
| V6 | Idempotent re-run | Second wizard invocation **skips** build/install when manifest valid; **new project** still generated |
| V7 | Wizard project step | Correct **`--config-file`** `board list` behavior; Uno fallback when appropriate |

**Optional maintainer (not A11 default):** `a10-cpx-discovery-test.sh`, `make test`, CPX plug — [A8-H §15.6](versioning_plan_v5_0A_A8H_cleanup.md).

**A11 acceptance criteria (summary):**

1. Reference-tablet provisioning achieves canonical layout ([runtime reference §9](../reports/android_arduino_runtime_reference.md)) **without** `~/experiments` production dependency.
2. **Mandatory** APK with **canonical receiver path**; A4-T async protocol unchanged.
3. Pinned source + patch verification; mismatched checkout **safe stop**.
4. Idempotent second run (OGRE M5).
5. Empty-bus **V2** + wizard project generation; **A10** functionality preserved.
6. **Does not** satisfy **clean-device** gate or v5.0 **M3/M5/M6–M8** without separate milestones.

**Stop conditions:** patch `unexpected_source`; build failure; staged install verification failure; manifest update failure; user cancel; APK install failure or wrong package identity.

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
| `src/plugins/scriptedwizard/androidruntimebuild.cpp` / `.h` (new) | Fixed `buildId` operations + staged install |
| `src/plugins/scriptedwizard/androidapk.cpp` / `.h` (new) | `AndroidApkProbe` / `AndroidApkInstall` (constrained install Intent) |
| `android_usb_serial/SerialUSBManager/.../TermuxRunCommandTransport.java` | **`RECEIVER_SCRIPT_PATH`** → canonical `~/.local/lib/serialusb/serialusb-receiver` |
| `src/plugins/scriptedwizard/wiz.cpp` | Squirrel bindings; `#if defined(__ANDROID__)` |
| `src/plugins/scriptedwizard/Makefile.am` | Compile new units on Android |
| `src/plugins/scriptedwizard/resources/patches/` | Add `ctag_regex_test.patch`, `serial-discovery-v1.5.2-android.patch` |
| `src/plugins/scriptedwizard/resources/arduino/wizard.script` | Android provisioning pages + `__ANDROID__` guards; `--config-file` on board list |
| `src/plugins/scriptedwizard/resources/arduino/` | **Installation manifest** schema (pins, per-install SHAs, APK identity) — required for idempotence |
| `android_usb_serial/SerialUSBManager/app/build/outputs/...` or packaged `resources/apk/` | Pinned **SerialUSBManager** release APK artifact (SHA recorded in manifest) |
| `src/plugins/arduino/arduino_cli_shared.cpp` | Android: honor `ARDUINO_CLI_CONFIG_FILE` / default path — **if** not handled in wizard alone |

**Not in A11 default:** `config.script` registration change (Arduino already registered); sister repo `a8h-h3-tablet.sh` replacement (wizard uses native analogue).

### A11.12 Open design choices

1. **`PLATFORM_ANDROID` vs `defined(__ANDROID__)` only in C++** — Squirrel needs a reliable Android branch constant for `wizard.script`.
2. **`android_usb_serial` pin** — single SHA in manifest at release (reference `07a516c` baseline).
3. **APK install Intent** — exact API for Termux:X11 / Code::Blocks activity to launch **user-approved** package installer (**UNVERIFIED** until implementation spike).
4. **APK artifact packaging** — ship prebuilt in plugin vs build on maintainer machine only (on-tablet Gradle **out of scope** for default wizard).
5. **Signing key** — debug vs release keystore for wizard-shipped APK; record cert fingerprint in manifest.
6. **Plugin-wide `ExecuteArduinoBoardList`** — centralize `--config-file` for Android vs wizard-only `IO.Execute…`.
7. **`dfu-discovery` M1-J** — confirm CGO recipe before automation.
8. **Optional `pkg install` helper** — fixed package list with consent vs documentation-only.

**Resolved in this plan (do not reopen as optional workarounds):** receiver path **must** be canonical in APK (§A11.5); historical Appendix A SHA-256 values are **not** acceptance thresholds (§A11.3 D).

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

- **Role:** Forward plan **A11** only; **A1–A10** authoritative in [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md).
- **Reorganized:** 2026-12-31 — **A9**, **A8-H** implementation, and **A10** moved lossless to archive; this file slimmed to **A11** + gates.
- **Revised:** 2026-12-31 — **A11** implementation plan (OGRE-Next precedent, constrained native helpers, manifest pins, idempotence, v5.0 scope boundary).
- **Revised:** 2026-12-31 — **A11** refinement: mandatory canonical APK receiver path; installation-manifest idempotence; safe staged builds; wizard-managed SerialUSBManager; A11 vs clean-device acceptance boundary.
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md), [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).
- **Prior revisions (A9–A10 era):** [archive document control](versioning_plan_v5_0A_done.md#document-control-archive).