# A10.1 — SerialUSBManager runtime owner (implementation plan)

**Status:** Planning + **P1 complete** (2026-12-31). **Precedes and gates** [A11](versioning_plan_v5_0A.md). PoC evidence: [android_serialusb_p1_bootstrap_transport_2026-12-31.md](../reports/android_serialusb_p1_bootstrap_transport_2026-12-31.md).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (APK, manager, bridge, scripts).

**References:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md), [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md), [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md), [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md), [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).

---

## 1. Governing architecture

### 1.1 Responsibility split

| Owner | Owns | Does **not** own |
|-------|------|------------------|
| **SerialUSBManager / A10.1** | USB descriptor GUI; manager/bridge/**PTY** status display; **native `android_usb_serial` provisioning** in Termux (via fixed RUN_COMMAND ops); runtime install/repair/verify; canonical **receiver-path** migration; **APK build, version, signing**; USB **runtime manifest** | Arduino CLI; five Arduino builtins; ctags/serial-discovery patches; `arduino-cli.yaml`; Termux:API install; bridge USB open (`termux-usb`); **`LIST_PORTS provision:true`** from GUI |
| **Termux / `android_usb_serial` (executed under APK request)** | Pinned checkout `~/git/android_usb_serial`; `make` in `manager/` + `bridge/`; install per [H3 baseline](android_usb_serial/config/a8h-h3-tablet.sh) **destinations**; `serialusb-list` / `serialusb-receiver`; canonical paths; `manager.sock` / `devices.json`; staged upgrade/rollback — **no mandatory `env.sh`** (§5.4) | APK UI; Code::Blocks wizard; **`arduino-cli.yaml`**; Arduino discovery protocol |
| **Code::Blocks / A11** | APK **install** (user-approved); **request** USB runtime probe/verify/provision via **A10.1 contract**; Arduino Git/patch/build; `arduino-cli.yaml`; wizard UX + project gen; **Arduino manifest** | `android_usb_serial` build/install; `TermuxRunCommandTransport` / APK source edits; SerialUSBManager feature development |

Neither component reimplements Termux:API, the USB bridge, or Arduino **`serial-discovery`** IPC client logic.

### 1.2 Objective

Deliver a **versioned, validated SerialUSBManager APK** that:

1. Preserves and extends the **raw USB descriptor** viewer.
2. Shows **read-only** manager-sourced serial/bridge/authorization state.
3. **Provisions and repairs** the native USB stack through a **fixed operation protocol** (no arbitrary shell).
4. Hands off a **documented interface** for A11 to verify the USB runtime without duplicating H3 logic.

**Out of scope:** Arduino CLI toolchain; sketch compile/upload; serial-monitor UI; clean-device one-shot (separate gate).

---

## 2. Current verified baseline

| Item | Source |
|------|--------|
| A4-T metadata | `scripts/serialusb-list` ↔ `SerialUsbListRequestReceiver` ↔ `scripts/serialusb-receiver` → `~/.android_usb_serial/responses/` |
| Manager IPC v1 | `GET_STATUS`, `LIST_PORTS`, `PING` — `manager/src/ipc_v1.c` |
| H3 layout | `config/a8h-h3-tablet.sh` — **behavioral baseline** (to be refactored for safe/idempotent A10.1 ops, not copied blindly with `make clean all`) |
| APK today | `MainActivity` descriptors only; `applicationId` **`com.tb.serialusbmanager`**; `versionCode` **1** / `versionName` **1.0** — `SerialUSBManager/app/build.gradle` |
| Receiver path (legacy) | `TermuxRunCommandTransport.RECEIVER_SCRIPT_PATH` → `…/experiments/serialusb-a4t/serialusb-receiver` — **must migrate** in A10.1 |
| Bootstrap gap | **No** `serialusb-runtimectl` (or equivalent) in repo today; H3 assumes existing `~/git/android_usb_serial` and optional experiment copies for list/receiver |
| **P1 PoC (tablet)** | `P1MaintainerRequestReceiver` + `P1BootstrapTransport` in **`com.tb.serialusbmanager`**; maintainer trigger `scripts/p1/p1-apk-maintainer.sh`; isolated op record `~/.android_usb_serial/p1-test/op.json` — **B1 + B2 PASS** on reference tablet (2026-12-31) |

---

## 3. Source architecture (inspected)

### 3.1 APK (`SerialUSBManager/`)

`MainActivity.java`, `UsbMetadataCollector.java`, `SerialUsbListRequestReceiver.java`, `TermuxRunCommandTransport.java`, `SerialUsbResponseEnvelope.java`, `RequestIdValidator.java`, `AndroidManifest.xml` — see prior plan §3.1 (unchanged file list).

`CdcAcmClassifier.java` exists for tests only — **not** authoritative in GUI.

### 3.2 Native (`manager/`, `bridge/`, `config/`, `scripts/`)

- **H3:** `config/a8h-h3-tablet.sh` — build + install destinations.
- **IPC:** `device_state.h` states; `devices.json` persistence.
- **Scripts:** `scripts/serialusb-list`, `scripts/serialusb-receiver` (A4-T only today).
- **Integration:** `tests/integration/tablet/a8-*.sh`, `a10-cpx-discovery-test.sh`.

### 3.3 Code::Blocks (A11 consumer only)

`resources/arduino/wizard.script`, OGRE `macgit` / `macpatch` / `maccmake` patterns — A11 applies to **Arduino** trees only; see [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md).

---

## 4. GUI — descriptors + status (unchanged intent, normative)

Preserve **§DEVICE** descriptor block in `MainActivity` exactly as today.

Add **SERIAL STATUS** (manager-backed, correlate on **`DeviceRecord.path` == `usb_path`**):

- Manager `state` (classification + provisioning) — **not** `CdcAcmClassifier`.
- Separate **APK USB permission** (`hasPermission`) vs **manager authorization (Termux)** — never one combined “permission granted”.
- `pty_path`, `registration_id`, `updated_at`, `last_error`.
- Scenarios: multi identical devices (path keys); reconnect; manager restart; stale; missing PTY; manager unavailable → **UNKNOWN**.

Add **RUNTIME** footer: manager reachable, last fetch, `summary.active/pending`, transport errors.

**Activity:** lifecycle/state changes only — **no** byte counters (not in manager).

Refresh: USB events + manual + **15–30 s** while resumed only; **bounded timeout for short ops only** (§7.2 — not native builds).

*(Layout detail retained from 2026-12-31 GUI section — implementation in I4.)*

---

## 5. Runtime provisioning (A10.1 track)

### 5.1 Principles

- APK **initiates**; Termux **executes** via **`com.termux.RUN_COMMAND`**.
- **Fixed operation ids** (names finalised in **P1** after script skeleton); **no** user-supplied shell.
- Extend **`android_usb_serial/scripts/`** + H3 **logic**, not a parallel Java installer.
- **OGRE M5:** skip when pin + manifest + probes valid; **no** `make clean` on working trees unless **repair** + explicit consent; do not kill running manager/bridge.
- **No** `~/experiments/*` production dependency.

### 5.2 Planned operations (class: short vs long)

| opId | Class | Purpose |
|------|-------|---------|
| `probe` | **Short** | Installed layout, git HEAD, sock, binaries |
| `status` | **Short** | Manager `GET_STATUS` / `PING` for GUI |
| `verify` | **Short** | `probe` + IPC + receiver path + manifest match |
| `install` | **Long** | Git acquire, native builds, staged install, manifest |
| `repair` | **Long** | Selected rebuild/replace with backups |

**stdin envelope** (APK → entry point): `{ "request_id", "op", "params": { "pin": "…" } }` — fixed op enum only; mirror `RequestIdValidator`.

**Cover (USB only):** `~/git/android_usb_serial`; manager + bridge builds; `ptyserial`, `libusbuart.so`, `ptyserial-launch.sh`, `serialusb-list`, `serialusb-receiver`; canonical dirs (§5.4). **Does not** install or overwrite **`~/.config/arduino-cli/arduino-cli.yaml`** — **A11** owns that file.

**Verification:** post-op `verify`; update USB runtime manifest (§10 Idempotence).

### 5.3 H3 as baseline, not blind copy

`a8h-h3-tablet.sh` uses `make clean all` / `make clean ptyserial` and experiment copies — **A10.1 I3** refactors into **`serialusb-runtimectl`** with incremental make, staging, and rollback. H3 remains the **destination map** and maintainer escape hatch. **Do not modify** the historical A8-H contract text in the archive; forward runtime behavior is **env.sh-free** (§5.4).

### 5.4 Mandatory env.sh-free runtime (inspected consumers)

**Target:** Normal operation without `source ~/.config/android_usb_serial/env.sh` for users, Code::Blocks, A11, or A10.1 provisioning scripts. Repo file `config/env.sh` remains an **optional maintainer convenience** (may still export `PATH`, `ARDUINO_CLI_CONFIG_FILE` for interactive shells) — **not** installed or required by A10.1.

**Canonical path conventions** (when `HOME` is set):

| Path | Role |
|------|------|
| `$HOME/.android_usb_serial/run` | `manager.sock`, `manager.pid` |
| `$HOME/.android_usb_serial/state` | `devices.json`, provision logs |
| `$HOME/.local/bin` | `android_usb_serial_manager`, `ptyserial`, `ptyserial-launch.sh`, `serialusb-list` |
| `$HOME/.local/lib/android_usb_serial` | `libusbuart.so` |
| `$HOME/.local/lib/serialusb` | `serialusb-receiver` |

| Variable | Current consumer (source) | Default without `env.sh` | A10.1 implementation note |
|----------|---------------------------|--------------------------|---------------------------|
| `ANDROID_USB_SERIAL_RUN_DIR` | `runtime_paths.c`; patched `serial-discovery`; maintainer scripts | `$HOME/.android_usb_serial/run` via `manager_resolve_run_dir` | **Already** self-resolving in manager |
| `ANDROID_USB_SERIAL_STATE_DIR` | `runtime_paths.c`, `device_state.c` | `$HOME/.android_usb_serial/state` | **Already** self-resolving |
| `ANDROID_USB_SERIAL_MANAGER_SOCK` | `manager_ipc.c`, `ptyserial-launch.sh` | `$RUN_DIR/manager.sock` | Derive from run dir |
| `ANDROID_USB_SERIAL_SERIALUSB_LIST` | `stage1_refresh.c` | `$HOME/.local/bin/serialusb-list` if executable; today falls back to **experiments** | **I3:** production default **canonical only**; drop experiment fallback when manifest valid |
| `ANDROID_USB_SERIAL_PTYSERIAL` | `provision.c` (`-e` target) | `$HOME/.local/bin/ptyserial-launch.sh` (then `ptyserial`) with git/experiment fallbacks today | **I3:** prefer **canonical launcher only** in production; overrides kept for tests |
| `ANDROID_USB_SERIAL_PTYSERIAL_BIN` | `ptyserial-launch.sh` | `$HOME/.local/bin/ptyserial` | Launcher already defaults without env.sh branch |
| `ANDROID_USB_SERIAL_BRIDGE_LIB_DIR` | `provision.c` → child `LD_LIBRARY_PATH` in `spawn_launcher`; `ptyserial-launch.sh` | `$HOME/.local/lib/android_usb_serial` | Manager sets `LD_LIBRARY_PATH` for launcher child — **no shell sourcing required** |
| `ANDROID_USB_SERIAL_TERMUX_USB` | `provision.c` | `$PREFIX/bin/termux-usb` when `PREFIX` set | Keep override; default from `PREFIX` |
| `ANDROID_USB_SERIAL_USB_{PATH,VID,PID}` | `ptyserial.cpp`; set in `provision.c` before spawn | **Set by manager** on provision — not from `env.sh` | **Required** — manager-owned child env |
| `ARDUINO_CLI_CONFIG_FILE` | `config/env.sh` only (shell) | N/A for USB stack | **A11** uses explicit `--config-file`; not A10.1 |

**Smallest planned native/shell changes (A10.1 I3 — not in this planning task):**

1. `manager/scripts/ptyserial-launch.sh` — remove **requirement** to source `env.sh`; always apply §5.4 inline defaults (optional `env.sh` source may remain as **non-normative** dev convenience until removed).
2. `manager/src/stage1_refresh.c` — canonical `serialusb-list` path without production experiment fallback.
3. `manager/src/provision.c` — tighten `provision_configure_paths` production defaults to canonical paths (retain env **overrides** and test-only experiment paths behind explicit test env).
4. A10.1 **`install`** must not `install` `env.sh` into `~/.config/android_usb_serial/` as a required artifact (optional doc-only copy **discouraged**).

**Validation (stage V):** manager start **without** sourcing `env.sh`; `serialusb-list`; provision bridge; A10 `board list` with A11-owned config file — regression matrix §14.

---

## 6. Bootstrap vs provisioning

### 6.1 Bootstrap (establish trusted entry point)

**When:** No installed `serialusb-runtimectl` (or successor) at the canonical RUN_COMMAND path.

**Goal:** Install a **versioned, fixed-path** Termux executable that only accepts **enumerated ops** (§5.2) — not a general shell.

**P1 outcome (2026-12-31 — reference tablet):** Bootstrap via **`com.termux.RUN_COMMAND`** from **`com.tb.serialusbmanager` only** is **verified**. Termux grants RUN_COMMAND **per Android package**; there is **no** separate proof APK / `applicationId` suffix. Maintainer automation uses **`am broadcast`** to `P1MaintainerRequestReceiver` (no GUI); production GUI must use the same package and transport.

| Mechanism | Role | P1 status |
|-----------|------|-----------|
| **B2** | `RUN_COMMAND` → fixed path `~/.local/lib/serialusb/` script; argv = `request_id` `operation_id` only | **PASS** — steady-state / post-install (matches future `serialusb-runtimectl` path style) |
| **B1** | APK asset → stdin → **`bash -c`** `cat >` canonical path → `chmod` → `exec` same path | **PASS** — first-hop when ctl binary not yet on disk |
| **Rejected** | `bash -s` with bootstrap body on the **same** RUN_COMMAND stdin | **FAIL** — deadlock / hang under Termux (`op.json` stuck `running`) |

**B1 normative rules (post-P1):**

- Bootstrap body from **versioned APK asset** only (`scripts/p1/` is source of truth; Gradle **`syncP1Assets`** copies into `app/src/main/assets/p1/` before each build).
- **No** Intent-supplied shell, paths, or arbitrary argv.
- Runner scripts must **not** read stdin unless stdin is a dedicated payload channel (not the `bash -s` script stream).
- **I1:** add SHA-256 of asset vs embedded expectation before `cat >` (P1 PoC used version string only).
- Persistent **op record** on disk is authoritative; `am broadcast` (`SERIALUSB_TERMUX_RESPONSE`) is **notify only** (§7.3 — P1 used `p1-test/op.json`).

**B2 maintainer assist (optional, not product):** copy scripts from `~/git/android_usb_serial/scripts/p1/` into `~/.local/lib/serialusb/` — P1 harness; product **B1** stages the same content from the APK.

**Fallback (user-assisted, unchanged intent):** export bundle to shared storage + one documented Termux copy — only if RUN_COMMAND from APK is unavailable. No `~/experiments/*`.

### 6.2 Provisioning (use installed entry point)

**When:** Bootstrap complete; RUN_COMMAND targets **`~/.local/lib/serialusb/serialusb-runtimectl`** (exact path fixed in P1).

**Goal:** `probe` / `verify` / `install` / `repair` / `status` via stdin envelope — git, make, install, manifest (§5).

**A11** calls **`verify`** / **`install`** only through the **APK interface**, never by invoking ctl directly from Code::Blocks.

---

## 7. Transport architecture (unified)

**Do not change A4-T:** Termux → `USB_METADATA_LIST_REQUEST` → RUN_COMMAND → **`serialusb-receiver`** → file polled by **`serialusb-list`**.

**Additional flows (A10.1):**

| Flow | Direction | Mechanism |
|------|-----------|-----------|
| **A** Provisioning | APK → Termux | RUN_COMMAND → **`serialusb-runtimectl`** `<request_id>` + stdin envelope |
| **B** Provision result | Termux → APK | **Broadcast notifies**; authoritative result in persistent op record (§7.3) |
| **C** Manager status | APK → Termux | RUN_COMMAND → **`serialusb-runtimectl`** op `status` **or** dedicated `serialusb-manager-status` subroutine |
| **D** Status result | Termux → APK | Same unified broadcast receiver |

**Return path (P1 confirmed):** Termux script completes op → `am broadcast` to **`com.tb.serialusbmanager.transport.SERIALUSB_TERMUX_RESPONSE`** with extras `request_id`, `kind`, and bounded payload (reuse `RequestIdValidator` / size caps). **One receiver** parses `kind`: `bootstrap_result` | `op_record` (P1) → `runtime_result` | `manager_status` (I2+). APK **must** reconcile via **persistent op record** if broadcast missed (§7.3).

**Rejected:** APK reads `~/.android_usb_serial/responses/`; direct `manager.sock` from APK; ContentProvider pull.

**Security:** UUID v4 `request_id`; validate op enum; size cap (reuse `MAX_ENVELOPE_BYTES` order); ignore stale IDs.

### 7.2 Timeouts and long-running operations

| Class | Ops | APK wait policy |
|-------|-----|-----------------|
| **Short** | `probe`, `status`, `verify` | Bounded **~10 s** communication timeout (same order of magnitude as A4-T metadata wait) |
| **Long** | `install`, `repair` | **No** A4-T 10 s limit on compile/install; async job model (§7.3) |

**A4-T** `serialusb-list` **10 s** poll deadline — **unchanged**; never applied to native builds.

### 7.3 Long-running operation contract

**Authoritative result:** Termux-side **persistent operation record** (e.g. `~/.android_usb_serial/state/runtimectl-op.json`). Completion **broadcast** is a **notification only** — APK must not treat a missed broadcast as success or failure.

**Record fields (minimum):**

| Field | Purpose |
|-------|---------|
| `operation_id` | Monotonic or UUID per long op |
| `request_id` | Correlates to APK request |
| `op` | `install` / `repair` |
| `state` | `pending` \| `running` \| `succeeded` \| `failed` \| `interrupted_or_unknown` |
| `started_at` / `updated_at` / `finished_at` | Timestamps (ISO-8601) |
| `result` or `error` | Final structured outcome when terminal |

Write updates **atomically** where practical (temp file + rename, umask 077).

**Progress:** optional broadcast `kind: progress` (stage labels) — informational only.

**After GUI restart or lost broadcast:** APK issues short **`probe`** or **`status`** (or reads op record via ctl `status` payload) and uses **persisted `state` + `result`/`error`** as truth.

**Duplicate rejection:** While record shows `pending` or `running` (or `interrupted_or_unknown` not yet reconciled), **block** new `install`/`repair` — show in-flight / reconcile UI; do not start a second long op.

**Termux interrupt:** Work may continue; record moves to `interrupted_or_unknown` until ctl reconciles; **`probe`** before retry.

**Communication timeout:** **Response channel lost** — query persistent record; UI shows unknown until record is terminal or reconciled.

---

## 8. Cancellation and recovery

| Phase | Semantics |
|-------|-----------|
| **Before launch** | User cancel → no RUN_COMMAND / no envelope sent |
| **After launch** | Closing GUI **does not** cancel Termux work |
| **Explicit cancel** | Only at **safe points** (between stages) if ctl implements `cancel` op — **optional I3**; never `kill` manager/bridge |
| **Missing broadcast / comm timeout** | **Not** success or failure — read **persistent op record** via `probe`/`status`; honor `state` |
| **After interruption** | Reconcile op record + disk/IPC via `probe`; **repair** only with user consent; no new `install`/`repair` while prior op unresolved |
| **Artifacts** | Staged installs keep backups until manifest commit; failed stage rolls back |

Preserve running manager and bridge; **no** automatic process killing.

---

## 9. GUI — provisioning UX

Minimal section on `MainActivity` (or dedicated card):

| State | UI |
|-------|-----|
| Not installed | Explain + **Install** (confirmation) |
| Valid | Show manifest pin + **Verify** |
| Incomplete / outdated | **Repair** + version hint |
| In progress | Progress text; disable duplicate starts |
| Failed | Show structured error; **Retry** |
| Cancelled | No mutation message |

Show: runtime git pin, `runtimectl` version, last verify time. **Not** a terminal or package manager.

**A11** may deep-link or send Intent `com.tb.serialusbmanager.action.ENSURE_RUNTIME` with `verify_only` — defined in **I4** contract doc inside APK manifest comments / plan appendix.

---

## 10. Idempotence and manifests

**USB runtime manifest** (A10.1 owner): proposed `~/.config/android_usb_serial/runtime-manifest.json`

| Field | Content |
|-------|---------|
| `android_usb_serial` commit | Pinned HEAD |
| `runtimectl_version` | Bootstrap/ctl script version |
| `components[]` | name, installed, sha256 (per-install), build_config_id |
| `apk_contract` | min `versionCode` for receiver path |
| `last_verify` | ISO timestamp + result |

Skip **`install`** when `probe` + `verify` + manifest agree **and** no long op record in `pending`/`running`/`interrupted_or_unknown` awaiting reconciliation. Wrong HEAD → **stop** (no `git reset --hard`). Failed stage → restore backups (`packages-pre-migration-*.tgz`, `serial-discovery` N/A here).

**Operation record vs runtime manifest:** Manifest reflects **installed** runtime; op record reflects **in-flight or last completed** ctl job — both consulted for idempotence and GUI state.

**Arduino wizard manifest** — **A11** owns separately (`~/.config/codeblocks/` or `arduino-cli` wizard path) — see [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) §A11.7.

Historical reference-tablet SHA values: evidence only, not cross-build acceptance.

---

## 11. Canonical receiver path (A10.1 deliverable)

Migrate in **A10.1 V** (not A11):

`TermuxRunCommandTransport.RECEIVER_SCRIPT_PATH` → absolute  
`/data/data/com.termux/files/home/.local/lib/serialusb/serialusb-receiver`

Install from `android_usb_serial/scripts/serialusb-receiver` during **`install`**. **No** experiment path; **no** symlink workaround.

A4-T **`serialusb-list`** unchanged in protocol.

---

## 12. APK deliverable contract for A11

| Field | Record |
|-------|--------|
| `android_usb_serial` Git pin | Manifest + release notes |
| Application ID | `com.tb.serialusbmanager` |
| `versionCode` / `versionName` | Bumped at A10.1 ship |
| APK SHA-256 | Release artifact |
| Signing cert fingerprint | Keystore used |
| Permissions | `com.termux.permission.RUN_COMMAND` (allowlist **this** `applicationId` in Termux); Termux:API **not** in APK |
| `RECEIVER_SCRIPT_PATH` | Canonical absolute path |
| Operations | `probe`, `verify`, `install`, `repair`, `status` protocol JSON schema |
| Response | `SERIALUSB_TERMUX_RESPONSE` action + fields |
| Bootstrap | **B1** (asset stage + exec) for first hop; **B2** (fixed `~/.local/lib/serialusb/…`) when installed — see §6.1; maintainer `com.tb.serialusbmanager.p1.MAINTAINER_REQUEST` removed or gated before ship |
| Validation | Matrix §14 — logs only, no PASS in plan |

**A11:** installs pinned APK artifact only; **no** APK source edits; **no** Gradle in wizard.

---

## 13. Implementation stages

| Stage | Focus | Key files (expected) | Stop if |
|-------|--------|----------------------|---------|
| **P1** | **Bootstrap feasibility** + transport contract — **done** (report linked above) | `scripts/p1/`; `P1BootstrapTransport`; `syncP1Assets`; maintainer receivers | ~~No trusted entry path~~ → **gate passed** |
| **P2** | Status model + GUI wireframes | Plan only | — |
| **I1** | **Bootstrap** + trusted `serialusb-runtimectl` install path | `android_usb_serial/scripts/`; APK bootstrap asset | Unauthenticated arbitrary shell |
| **I2** | **Response transport** + **long-running op state** (§7.3) | `SerialusbTermuxResponseReceiver.java`, ctl state file | Short-timeout on `install` |
| **I3** | Safe provisioning, rollback, **env.sh-free** defaults (§5.4) | `runtimectl`; `ptyserial-launch.sh`; `provision.c` / `stage1_refresh.c` as needed | Mandatory `env.sh` in install path |
| **I4** | GUI status + provisioning controls (§8–9) | `MainActivity`, layouts | Duplicate classifier; double `install` |
| **V** | Receiver path; **regression without sourcing env.sh**; matrix §14 | `TermuxRunCommandTransport.java`, `build.gradle` | A4-T / A10 discovery break |

Dependencies: P1 → I1 → I2 → I3/I4 → V.

---

## 14. Validation matrix

### A. Descriptor GUI

Unchanged raw view; copy JSON still works.

### B. Manager status

Empty bus; candidate; authorization_pending; bridge_starting; pty_active; unplug/replug; manager down; stale; multiple devices — fixtures + CPX where marked.

### C. Provisioning

Runtime absent; valid skip; interrupted install (op record `interrupted_or_unknown` → reconcile via `probe`); failed build; wrong git HEAD; idempotent second run; duplicate `install` rejected while op unresolved; repair; manager left running.

### D. Transport

RUN_COMMAND; request correlation; broadcast as **notify only**; authoritative result via **persistent op record**; resume after GUI kill; duplicate `install` blocked while op unresolved; cancel; invalid op rejected.

### E. Regression

A4-T `serialusb-list` (10 s unchanged); A8 manager/bridge **without** `source env.sh`; A10 `board list` with **`--config-file`** (A11 yaml).

### F. env.sh-free

Start manager from bare shell; bridge provision; discovery — **no** `env.sh` on path.

**No PASS claims in this document.**

---

## 15. Patch ownership (cross-milestone)

| Patch | Owner | Location |
|-------|-------|----------|
| USB native build/install | **A10.1** | Scripts + ctl |
| ctags regex | **A11** | `codeblocks-macos/android/patches/ctag_regex_test.patch` shipped in plugin |
| serial-discovery Android | **A11** applies | Authoritative file: `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` — sync by **patch file SHA** in both manifests; A10.1 **does not** apply |

---

## 16. Open uncertainties

1. ~~RUN_COMMAND bootstrap~~ — **resolved P1:** B1 = `cat` + `exec`; B2 = fixed path; **not** `bash -s`.
2. Broadcast payload size vs chunked delivery.
3. Optional `cancel` op safe points during long `install`.
4. Code::Blocks **Intent** to APK for `ENSURE_RUNTIME` (A11 P).
5. Signing keystore for release APK.
6. **`query` / B1 query asset** still uses `bash -s` for small `p1-query-op.sh` — revisit in I2 (same stdin rules).

**Resolved:** **`arduino-cli.yaml`** owned by **A11** only; **`env.sh`** not mandatory for production; **RUN_COMMAND** only from **`com.tb.serialusbmanager`**; P1 transport + op record + duplicate-in-flight behavior verified on tablet.

---

## 17. Stop conditions

- ~~P1 bootstrap/transport gate fails without approved B2.~~ (**Passed 2026-12-31.**)
- A4-T protocol or action strings changed.
- GUI triggers `LIST_PORTS provision:true` or `termux-usb`.
- A11 asked to run `make` in `android_usb_serial` (architecture violation).

---

## Document control

- **Created:** 2026-12-31 — GUI enrichment plan.
- **Revised:** 2026-12-31 — **Harmonized architecture:** SerialUSBManager owns USB native provisioning + APK; unified Termux response transport; bootstrap gate; A11 consumes contract only.
- **Revised:** 2026-12-31 — **env.sh-free** runtime; bootstrap vs provisioning; long-running op contract; cancellation semantics; Arduino yaml ownership.
- **Revised:** 2026-12-31 — Trusted bootstrap P1 constraints; persistent op record as authoritative result.
- **Revised:** 2026-12-31 — **P1 complete:** B1/B2 verified; `bash -s` rejected; RUN_COMMAND package-scoped; `syncP1Assets`; maintainer broadcast path; report cross-link.
- **Companion:** [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) (A11).