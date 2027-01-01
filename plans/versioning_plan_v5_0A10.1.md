# A10.1 — SerialUSBManager runtime owner (implementation plan)

**Status:** **A10.1-P1 COMPLETED** · **A10.1-P2 COMPLETED** (2026-12-31 design) · **A10.1-I1 COMPLETED** · **A10.1-I2 COMPLETED** · **A10.1-I3 COMPLETED** · **A10.1-I4 IMPLEMENTATION COMPLETE** (2027-01-01 close-out; implementation delivered — **not** Stage V regression sign-off). **Current stage: V** (validation, APK release metadata, A11 handoff contract verification). **Precedes and gates** [A11](versioning_plan_v5_0A.md). Evidence: [P1](../reports/android_serialusb_p1_bootstrap_transport_2026-12-31.md) · [I1](../reports/android_serialusb_i1_runtimectl_bootstrap_2026-12-31.md) · [I2](../reports/android_serialusb_i2_status_transport_2026-12-31.md) · [I3](../reports/android_serialusb_i3_runtime_provisioning_2026-12-31.md) · [I4](../reports/android_serialusb_i4_gui_integration_2026-12-31.md) (do not rerun P1/I1/I2/I3 matrices unless regression).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (APK, manager, bridge, scripts).

**References:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md), [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md), [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md), [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md), [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).

---

## 1. Governing architecture

### 1.1 Responsibility split

| Owner | Owns | Does **not** own |
|-------|------|------------------|
| **SerialUSBManager / A10.1** | USB descriptor GUI; manager/bridge/**PTY** status display; **staged Termux environment setup** (F-Droid → Termux → RUN_COMMAND → Termux:API app → Termux **`termux-api`** package); **native `android_usb_serial` provisioning** in Termux (via fixed RUN_COMMAND **`serialusb-runtimectl`** ops only after setup + bootstrap); runtime install/repair/verify; canonical **receiver-path** migration; **APK build, version, signing**; USB **runtime manifest** | Arduino CLI; five Arduino builtins; ctags/serial-discovery patches; `arduino-cli.yaml`; **invoking** `termux-usb` or bridge USB open from GUI; **`LIST_PORTS provision:true`** from GUI |
| **Termux / `android_usb_serial` (executed under APK request)** | Pinned checkout `~/git/android_usb_serial`; `make` in `manager/` + `bridge/`; install per [H3 baseline](android_usb_serial/config/a8h-h3-tablet.sh) **destinations**; `serialusb-list` / `serialusb-receiver`; canonical paths; `manager.sock` / `devices.json`; staged upgrade/rollback — **no mandatory `env.sh`** (§5.4) | APK UI; Code::Blocks wizard; **`arduino-cli.yaml`**; Arduino discovery protocol |
| **Code::Blocks / A11** | APK **install** (user-approved); **request** USB runtime probe/verify via **A10.1 contract**; Arduino Git/patch/build; `arduino-cli.yaml`; wizard UX + project gen; **Arduino manifest** (see **§16** pending optional Arduino tooling layer — may supersede “A11 owns Arduino CLI install” in a future plan revision) | `android_usb_serial` build/install; `TermuxRunCommandTransport` / APK source edits; SerialUSBManager feature development; **GUI `LIST_PORTS provision:true`**; **`termux-usb`** |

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
| Receiver path (product) | `TermuxRunCommandTransport.RECEIVER_SCRIPT_PATH` = `I1Constants.SERIALUSB_RECEIVER_PATH` → **`~/.local/lib/serialusb/serialusb-receiver`** (I3 install layout); legacy `…/experiments/serialusb-a4t/…` **removed** from APK transport (2027-01-01) |
| **`serialusb-runtimectl` (I1+I2+I3)** | Canonical `~/.local/lib/serialusb/serialusb-runtimectl` — version **`i3-0.1.0`**; bootstrap via `syncI1Assets`; embedded **`runtime_source_pin.json`** (from sole source `scripts/serialusb/runtime_source_pin.json`) revision **`22dce5c`** (2027-01-01); ops `probe`, `verify`, `install`, `repair`, `start_manager`, **`status`**, `operation_record` |
| **P1 PoC (tablet)** | `P1MaintainerRequestReceiver` + `P1BootstrapTransport`; isolated `~/.android_usb_serial/p1-test/op.json` — **B1 + B2 PASS** (2026-12-31) |
| **I2 transport (tablet)** | `RuntimeRequestReceiver` / `RuntimeTermuxResponseReceiver`; kinds `manager_status` \| `runtime_result` \| `operation_record`; **`protocol_version` 1**; matrix **I2-A–L PASS** on reference tablet (2026-12-31) |
| **I3 provisioning (ctl + tablet SSH)** | `install` / `repair` / `probe` / `verify` / `start_manager`; `runtime-manifest.json`; pin-driven git checkout; staged backup/rollback — matrix **I3-A–N PASS** (2026-12-31); **I3 APK transport** still requires clean APK rebuild (report) |
| **I4 backend prerequisites (APK, 2027-01-01)** | `TermuxRuntimePrerequisites`, `TermuxTransportGate`, `TermuxApiPackageGate`, `TermuxBuildDepsGate`, `RuntimeCtlPresenceGate`, `BackendSetupDialogs`, `RuntimeUiCoordinator` — **Install backend** ladder through Termux **`termux-api`** + build-deps; **no ctl** until `mayDispatchRuntimeCtl()`; kinds `termux_api_pkg_status`, `termux_build_deps_status`, `runtime_ctl_presence` + transport ping |
| **I4 RUNTIME / SERIAL STATUS UX (APK, 2027-01-01)** | RUNTIME banner from ctl **`probe`**; per-device SERIAL STATUS from ctl **`status`** (`ManagerStatusIndex` / `SerialStatusFormatter`); **automatic `status` after successful `probe`** when install valid; **no** ~20 s periodic ctl loop; **`UsbMetadataTransportGate`** (A4-T / `serialusb-list` only when foreground or native-install session); **Info** + **Update / repair** when pin ≠ `git_head`; bootstrap `ok` string fix (`BroadcastExtras.getOk`) |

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

## 4. P2 — Status model, correlation, GUI (design complete)

**Stage:** P2 **COMPLETED** (2026-12-31). Planning/design only — **no** APK or manager code changes in P2. **I2** transport + op-state **implemented** (see I2 report); **I4** GUI + §4.12 backend ladder **implementation complete** (2027-01-01); **V** validation **next**. Aligns with [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md) (manager IPC, A4-T). Source inspected: `MainActivity.java`, `UsbMetadataCollector.java`, `device_state.h`, `device_state.c`, `ipc_v1.c`, `bridge_registry.c`, `activity_main.xml`, `res/values/strings.xml`, P1 maintainers in `com.tb.serialusbmanager.p1`, **`com.tb.serialusbmanager.runtime`** (I2+).

### 4.1 APK baseline (today)

| Component | Behavior |
|-----------|----------|
| `MainActivity` | `UsbMetadataCollector.collect()` → per-device **DEVICE** blocks; USB attach/detach (enumeration + foreground **`status`**) + manual refresh; copy JSON |
| `DeviceRecord.path` | `UsbDevice.getDeviceName()` (e.g. `/dev/bus/usb/001/002`) — **correlation key** |
| Layout | Toolbar, Refresh, Copy JSON, scrollable device list — **preserve** descriptor section verbatim in I4 |
| Classifier | `CdcAcmClassifier` — **tests only**; GUI **must not** use for serial/not-serial display |
| P1 | `P1MaintainerRequestReceiver`, `P1TermuxResponseReceiver`, `P1BootstrapTransport` — maintainer only; not product GUI |
| Strings / layout | `@string/app_title`, `refresh`; `text_device_count`, `text_empty`, `text_error` — extend for SERIAL STATUS / RUNTIME in I4 |

**Manager persistence (not APK-readable):** `~/.android_usb_serial/state/devices.json` mirrors `device_row_t` rows (`device_state_save` / `load` in `device_state.c`). GUI **never** reads this file; only IPC JSON from I2.

**Bridge registry:** in-process (`bridge_registry.c`); `LIST_PORTS` exports a port only when `bridge_registry_is_port_exportable(registration_id)` — explains empty `ports[]` while GET_STATUS still shows `pty_active` until exportable.

Manager IPC today: Unix socket `~/.android_usb_serial/run/manager.sock`, NDJSON (`ipc_v1.c`). APK **must not** connect to the socket directly (§7); I2 delivers status via **RUN_COMMAND** short op (e.g. ctl `status` or thin `serialusb-manager-status` script wrapping PING + GET_STATUS).

### 4.2 Manager fields (authoritative — do not invent)

**`GET_STATUS`** (`method":"GET_STATUS"`, `params`:{} in tests; optional request-line **`usb_path`** filter per `ipc_parse_request_line` — **not** nested under `params`):

| JSON path (per device in `result.devices[]`) | Type | Source (`device_row_t`) | Meaning |
|---------------------------------------------|------|-------------------------|---------|
| `usb_path` | string | `usb_path` | Stable correlation key; matches Android `DeviceRecord.path` |
| `vid` / `pid` | string | hex strings | Display only — **not** for correlation |
| `state` | string | `device_state_ipc_name()` | See state table below |
| `registration_id` | string | bridge registration | Empty until registered |
| `pty_path` | string | PTY device node | Empty until active |
| `updated_at` | string | ISO-8601 UTC | Last row update |
| `last_error` | string | last error text | Empty if none |

**`result.summary`:** `active` (count `pty_active`), `pending` (count `authorization_pending` + `bridge_starting`).

**`GET_STATUS` error:** `ok:false`, `error.code` **`not_found`** when filtered `usb_path` has no matching non-disconnected row.

**Manager `state` strings** (`device_state.h` / `device_state_ipc_name`):

| `state` | Enum | GUI label (suggested) |
|---------|------|------------------------|
| `candidate` | DS_CANDIDATE | Serial candidate |
| `not_serial_capable` | DS_NOT_SERIAL_CAPABLE | Not serial-capable |
| `authorization_pending` | DS_AUTHORIZATION_PENDING | Termux USB authorization pending |
| `authorization_denied` | DS_AUTHORIZATION_DENIED | Termux USB authorization denied |
| `bridge_starting` | DS_BRIDGE_STARTING | Bridge starting |
| `failed` | DS_FAILED | Provision failed |
| `pty_active` | DS_PTY_ACTIVE | PTY active |
| `stale` | DS_STALE | Stale registration |
| `disconnected` | DS_DISCONNECTED | Omitted from `devices[]` export |

**`LIST_PORTS`** (`provision:false` for read-only): `result.ports[]` — only **`pty_active`** + exportable bridge — fields: `usb_path`, `pty_path`, `vid`, `pid`, `registration_id`, **`bridge_pid`**, **`bridge_starttime`**, `registered_at`. Optional `pending[]`, `denied[]`, `failed[]` when present. **GUI default:** use **`GET_STATUS`** for per-device row; merge **`bridge_pid`** from `ports[]` by `usb_path` when state is `pty_active` (I2 may return both in one JSON bundle).

**`PING`:** `result.uptime_sec`, `manager_version` — manager reachability probe.

**Not in manager JSON (APK-only):** `UsbManager.hasPermission(UsbDevice)` — collected in GUI layer only.

**Consolidated GUI field mapping** (minimal read-only status bundle for I2 → I4):

| GUI concept | JSON key / source | Type | Available when | UNKNOWN / stale |
|-------------|-------------------|------|----------------|-----------------|
| Manager reachable | `PING` `ok:true` or GET_STATUS `ok:true` | bool (derived) | After I2 round-trip | Timeout → unreachable; distinguish from empty `devices[]` |
| Device USB path | APK `path`; GET_STATUS `usb_path` | string | Device attached | — |
| VID/PID | APK `vendor_id`/`product_id`; GET_STATUS `vid`/`pid` | int / string | Attached | — |
| Serial classification | GET_STATUS `state` ∈ `candidate`, `not_serial_capable` | string | Manager row exists | No row → **No manager record** |
| Provisioning state | GET_STATUS `state` ∈ `bridge_starting`, `failed`, `pty_active`, `stale` | string | Same | UNKNOWN if manager unreachable |
| Authorization state | GET_STATUS `state` ∈ `authorization_pending`, `authorization_denied` | string | Same | UNKNOWN if manager unreachable |
| PTY path | `pty_path` | string | `pty_active` + non-empty path | `stale` or not `pty_active` → do not show as active |
| Registration ID | `registration_id` | string | After registration | empty → **—** |
| Bridge status | `state` + LIST_PORTS `bridge_pid`, `bridge_starttime` | string + int | `bridge_starting` / `pty_active` | Merge ports[] by `usb_path` in I2 |
| Last update | `updated_at` | string (ISO-8601) | Row present | Age > 45 s → **Stale snapshot** |
| Last error | `last_error`; op record `error` for provisioning | string | On failure paths | empty → **—** |
| Active/pending summary | `summary.active`, `summary.pending` | int | GET_STATUS success | UNKNOWN if fetch failed |

There is **no** separate manager JSON field for “serial vs not” beyond `state`; **do not** add APK-side `CdcAcmClassifier` for display.

### 4.3 GUI view model (`SerialStatusRow` — I4 implements)

Read-only fields per attached USB device (one row under **SERIAL STATUS**):

| UI field | Authoritative source | UNKNOWN / stale |
|--------|----------------------|-----------------|
| Manager reachability (global) | I2 transport: PING or successful GET_STATUS | Transport fail / timeout → **“Manager unreachable”** (not same as empty bus) |
| USB path | `DeviceRecord.path` | — |
| VID:PID | APK descriptor | — |
| Manager classification | `devices[].state` | No row for path after successful fetch → **“No manager record”** |
| Termux authorization | Derived from `state` ∈ {`authorization_pending`,`authorization_denied`,…} | **Never** from APK permission |
| APK USB permission | `hasPermission(device)` | Show **Granted / Not granted** separately |
| PTY path | `pty_path` | Empty + state ≠ `pty_active` → **“—”**; if `stale` → show stale, do not treat PTY as active |
| Registration ID | `registration_id` | Empty when unset |
| Bridge | `state` + optional `bridge_pid` from LIST_PORTS merge | `bridge_starting` vs `pty_active` |
| Last manager update | `updated_at` | If age > stale threshold → badge **Stale snapshot** |
| Last error | `last_error` | When `failed` / `authorization_denied` / transport error |

**RUNTIME** footer (global): manager reachable yes/no; `summary.active` / `summary.pending`; last successful status `request_id` + wall time; provisioning op summary (§4.7); last transport error string (**communication timeout** labeled separately from manager down).

### 4.4 Device correlation rules

1. **Primary key:** `DeviceRecord.path` **equals** manager `usb_path` (string match). Same format as Stage 1 / `serialusb-list` (`path` in `UsbEnumerationJson`).
2. **Never** correlate on VID/PID alone (duplicate CPX hubs, identical boards).
3. **Multiple devices:** one **DEVICE** block + one **SERIAL STATUS** block per APK device, each with its own path key.
4. **Unplug/replug:** new path → new row; old path disappears from APK list — drop GUI row; manager may retain `disconnected` internally but not in GET_STATUS export.
5. **Missing manager record:** show descriptor; SERIAL STATUS **“No manager record”** (not `candidate`).
6. **`not_found` filter:** per-path GET_STATUS optional in I2; full snapshot + map is preferred (single round-trip).
7. **PTY reassignment:** trust latest `updated_at` + `registration_id` for that path; if new fetch shows different `pty_path`, replace; never show previous PTY as active when `state` is `stale` or path gone.
8. **Manager restart:** transport may fail briefly; after recovery, full refresh; treat pre-restart cached rows as stale if `updated_at` > threshold or fetch generation changed (I2 may pass `refresh_generation` from ctl if exposed — **gap:** not in IPC JSON today; use wall-clock stale rule until I3 adds optional generation field).

### 4.5 Permission semantics (three layers)

| Layer | Source | GUI |
|-------|--------|-----|
| **A — APK USB permission** | `UsbManager.hasPermission(device)` | “APK permission: granted / not granted” — **no** request from GUI in A10.1 |
| **B — Termux USB authorization** | Manager `state` `authorization_*`, `bridge_starting`, `pty_active` | “Termux/manager: …” from state + `last_error` — **do not** infer from A |
| **C — Provisioning / bridge** | Manager `state`, `pty_path`, LIST_PORTS `ports[]` | PTY / bridge lines |

If B cannot be determined (manager unreachable), show **UNKNOWN** for B and C; still show A from APK.

### 4.6 GUI layout and wireframes

**Per device card** (tablet-readable, no log console):

```
§ DEVICE          (unchanged: classes, interfaces, endpoints, copy-friendly text)
§ SERIAL STATUS
  Manager state: <state or UNKNOWN>
  APK permission: <granted|not granted>
  Termux/manager: <from state>
  PTY: <path or —>
  Registration: <id or —>
  Bridge: <starting|active pid N|—>
  Updated: <updated_at> [Stale]
  Error: <last_error or —>
```

**RUNTIME** (activity footer):

```
Manager: <reachable|unreachable|unknown>
Summary: active=<n> pending=<n>
Last status fetch: <time> (request_id=<uuid>)
Provisioning: <op state or Not installed>
Transport: <ok|timeout|error message>
```

**Manual RUNTIME buttons (I4 — two phases):**

1. **Backend setup** (`blockReason != NONE`): only **Install backend** — dialog steps **F-Droid** → **Termux** → Android **Run Command** → Termux **`allow-external-apps`** → **Termux:API** (Android app) → Termux package **`termux-api`** (`termux-usb`), with user-confirmed `pkg install` via RUN_COMMAND. While **`termux-api`** install runs, show blocking progress UI; **Verify** / native **Install** stay hidden until install completes (see §4.12).
2. **Runtime ctl** (`backendSetupComplete` + transport ready + **`serialusb-runtimectl`** on disk — **B1** bootstrap): primary **Install Native USB Tooling** (after `termux-api` + build deps; consent + progress for [android_usb_serial](https://github.com/tbgitoo/android_usb_serial)) until `probe` reports a valid install; then **Info** (runtime details dialog), **Install** / **Update / repair** (when APK pin ≠ Termux `git_head`), and **Start manager** as appropriate. **No** ctl `install` without explicit Proceed.

**No dedicated Status button** — ctl **`status`** (`manager_status`) feeds **SERIAL STATUS**; ctl **`probe`** feeds the **RUNTIME** installation/manager-PING banner. **Implemented (2027-01-01):** after every successful **`probe`**, the coordinator also dispatches **`status`** when `runtime_installation.valid` (so banner and per-device rows stay aligned). **Manual Refresh** still runs `refreshAll()` → **`probe`** if install not yet answered/valid, else **`status`** + `operation_record` query. **No** background periodic `status` while resumed (removed to stop Termux RUN_COMMAND noise); **not** during §4.12 backend setup.

**Wireframe scenarios (text):**

| Scenario | DEVICE | SERIAL STATUS | RUNTIME |
|----------|--------|---------------|---------|
| No USB | “No devices” | — | Manager may still be reachable |
| Nonserial USB | Full descriptor | `not_serial_capable` or no record | active/pending |
| Serial candidate | Descriptor | `candidate` | |
| Authorization pending | Descriptor | `authorization_pending`, APK perm separate | pending ≥1 |
| PTY active | Descriptor | `pty_active`, PTY path shown | active ≥1 |
| Manager unavailable | Descriptor | all UNKNOWN | unreachable; transport error |
| Runtime not installed | Descriptor | no record | probe: not installed (I3) |
| Provisioning running | Descriptor | prior device states | op `running` (§4.7) |
| Provision failed | Descriptor | `failed` + last_error | op `failed` + message |

### 4.7 Refresh, stale, ordering

| Trigger | Action |
|---------|--------|
| USB attach/detach **while foreground** | `refreshEnumeration()` immediately; manager/SERIAL STATUS refresh via **`probe` → chained `status`**, manual **Refresh**, **Start manager** success, and resume one-shot **probe** — **not** a separate I4 requirement to auto-**`status`** on every USB event (optional UX refinement — §16) |
| Manual **Refresh** | `refreshEnumeration()` + `refreshAll()` → **`status`** when install already valid; else **`probe`** then automatic **`status`** on success (§4.7.1) |
| `onResume` | Register USB receiver; refresh enumeration; **`scheduleInitialProbeOnceIfNeeded()`** — one ctl **`probe`** per process when ctl on disk (not a periodic **`status`** loop) |
| `onPause` | Cancel handler polling (`transportPoll`, long-op poll); unregister USB receiver; **`UsbMetadataTransportGate`** foreground = false |
| A4-T (`serialusb-list`) | Manager Stage‑1 only when APK **`UsbMetadataTransportGate.mayDeliverToTermux()`** (foreground **or** native install session active) — avoids background RUN_COMMAND when app paused |
| Backend pkg / build-deps install | Blocking progress UI; **no** ctl until `mayDispatchRuntimeCtl()` / ladder complete |

#### 4.7.1 RUNTIME banner vs SERIAL STATUS (implemented)

| UI surface | ctl op | Response `kind` | APK model |
|------------|--------|-----------------|-----------|
| RUNTIME — installation / manager PING | `probe` | `runtime_result` | `RuntimeProbeModel` (`availability.manager_ipc.ping_ok`) |
| SERIAL STATUS — per-device `state`, PTY, counts | `status` | `manager_status` | `ManagerStatusIndex` ← `GET_STATUS` + `LIST_PORTS provision:false` |

**Do not** show probe-only PING as per-device manager state: `SerialStatusFormatter` returns **UNKNOWN** when `managerReachable` is false (empty index). **`requestManagerStatusAfterProbeIfNeeded()`** in `RuntimeUiCoordinator` closes that gap after resume, post-install probe, and Info prelude.

**Candidate vs pending:** GET_STATUS `summary.pending` counts only `authorization_pending` + `bridge_starting`; `candidate` is normal Stage‑1 and does **not** advance until something issues **`LIST_PORTS provision:true`** (still **not** from GUI — §1.1).

**Short op timeout:** **10 s** per status/PING round-trip (same order as A4-T §7.2). Timeout → transport state **`status_fetch_timeout`** — **not** “manager failed” unless PING also fails after retry.

**Request correlation:** UUID v4 per fetch (`RequestIdValidator`); ignore responses whose `request_id` ≠ latest pending; discard out-of-order broadcasts similarly (I2).

**Stale threshold:** wall-clock **45 s** without successful fetch **or** device `state == stale` **or** `pty_active` but `pty_path` empty → do not show PTY as active.

**PTY rule:** Never render a PTY path from cache when current `state` is not `pty_active` or row is stale.

### 4.8 Provisioning status presentation (GUI)

Authoritative: Termux persistent op record (§7.3) — **`~/.android_usb_serial/state/runtimectl-op.json`** (I2); P1 `p1-test/op.json` and I1 `i1-bootstrap/op.json` remain isolated test paths only.

| Op `state` | UI |
|------------|-----|
| `pending` / `running` | In progress; disable duplicate Install/Repair |
| `succeeded` | Last success time; enable Verify |
| `failed` | Show `error.code` / message; Retry |
| `interrupted_or_unknown` | Reconcile prompt; block new long ops until probe |

Broadcast: notification only — on resume, read op record if last broadcast missed. Cancel: user cancel before dispatch only (§8); closing GUI does not cancel Termux work.

### 4.9 I1–I4 implementation contract

| Stage | Requirements | Expected touchpoints | Acceptance / stop |
|-------|----------------|----------------------|-------------------|
| **I1** | **DONE** — Trusted `serialusb-runtimectl` at fixed path; B1/B2 bootstrap; base64 ctl embed; SHA gate | `scripts/serialusb/`, `syncI1Assets`, `bootstrap/*` | Report I1-A–I1 |
| **I2** | **DONE** — `status` op (PING + GET_STATUS + LIST_PORTS `provision:false`); `RuntimeTermuxResponseReceiver`; `runtimectl-op.json`; duplicate long-op guard; 10 s short-op timeout (unknown, not failed) | `runtime/*`; ctl Python driver | Report I2-A–L |
| **I3** | **DONE** — `install`/`verify`/`probe`; env.sh-free paths (§5.4); manifest + rollback | `runtimectl`, `runtime_i3_provision.py`, `provision.c`, `stage1_refresh.c` | No mandatory env.sh |
| **I4** | **IMPLEMENTATION COMPLETE** — §4.12 ladder + §4.6–§4.7 GUI; §9; **B1** bootstrap; descriptor UI preserved; **Stage V** owns §14 execution | `TermuxRuntimePrerequisites`, `RuntimeUiCoordinator`, `UsbMetadataTransportGate`, `ManagerStatusIndex`, `RuntimeProbeModel`, `MainActivity`, layouts, strings | Reopen only on regression — **not** because §14 unfinished |

**I4 must not:** call `termux-usb`; trigger provision from GUI beyond sending ctl envelopes via APK transport; request USB permission.

### 4.10 P2 validation design (fixtures + tablet — do not run in P2)

Extend §14 matrix with explicit cases:

| Case | Fixture / method |
|------|------------------|
| Empty bus | `usb_enumeration_empty_v1.json` + manager GET_STATUS empty |
| Nonserial | `usb_enumeration_misc_device_class_only_v1.json` + `not_serial_capable` |
| Serial candidate | CPX fixture + manager `candidate` |
| Authorization pending | manager row `authorization_pending` |
| PTY active | manager `pty_active` + LIST_PORTS port |
| Unplug/replug | path change simulation |
| Multiple identical VID/PID | two paths in enumeration JSON |
| Manager unavailable | stop manager / transport timeout |
| Stale / out-of-order | inject old `request_id`; `stale` state row |
| Runtime missing | probe fail (I3) |
| Provisioning running / failed | op record states |
| GUI restart | persisted op record + resume fetch |
| Descriptor regression | snapshot DEVICE text unchanged |

**No PASS** recorded for new tests until **V** stage.

### 4.11 P2 uncertainties (hand to I3/I4)

1. ~~Exact Termux helper for GET_STATUS~~ — **resolved I2:** ctl subcommand `status` in `serialusb-runtimectl`.
2. Optional `refresh_generation` in GET_STATUS JSON (not present today — stale uses wall clock).
3. ~~LIST_PORTS bundle~~ — **resolved I2:** `status` returns one `manager` object `{ ping, get_status, list_ports }` (`provision:false` only).

### 4.12 Backend setup prerequisites (I4 — normative, 2027-01-01)

**Purpose:** Separate **Termux environment readiness** from **native USB stack provisioning** (`serialusb-runtimectl` `install`/`repair`). The GUI must not dispatch ctl ops (or show Termux errors for missing ctl) while the user is still on the setup ladder.

**Ladder** (`TermuxRuntimePrerequisites.blockReason()` — evaluated in order):

| Step | `BlockReason` | User action (Install backend) | RUN_COMMAND use |
|------|---------------|------------------------------|-----------------|
| 1 | `FDROID_NOT_INSTALLED` | Open F-Droid bootstrap in browser | Suppressed |
| 2 | `TERMUX_NOT_INSTALLED` | Open Termux in F-Droid | Suppressed |
| 3 | `RUN_COMMAND_NOT_GRANTED` | Open this app’s settings → Run Command | Suppressed |
| 4 | `TERMUX_ALLOW_EXTERNAL_APPS_DISABLED` | Open Termux; document `allow-external-apps=true` | Suppressed |
| 5 | `TERMUX_TRANSPORT_CHECKING` | Wait / retry transport probe | **Probe only** (`TermuxTransportGate`, `transport_ping`, PI receiver) |
| 6 | `TERMUX_API_NOT_INSTALLED` | Install **Termux:API** Android app (`com.termux.api`) from F-Droid | Suppressed |
| 7 | `TERMUX_API_PKG_CHECKING` | Wait / retry pkg probe | **Pkg status probe** (`termux_api_pkg_status`) |
| 8 | `TERMUX_API_PKG_NOT_INSTALLED` | Confirm → install **`termux-api`** in Termux | **Pkg install** shell (`pkg install -y termux-api`; broadcast result even on failure) |
| 9 | `TERMUX_API_PKG_INSTALLING` | Progress dialog; Install backend → toast “already running” | Install shell in flight only |
| 10 | `TERMUX_BUILD_DEPS_CHECKING` | Wait / retry | **`termux_build_deps_status`** probe (`git`, `make`, `clang`, `pkg-config`, `libusb-1.0`) |
| 11 | `TERMUX_BUILD_DEPS_NOT_INSTALLED` | Confirm → sequential `pkg install -y` per package | User-authorized install (2027-01-01) |
| 12 | `TERMUX_BUILD_DEPS_INSTALLING` | Per-package progress + time hint (git/make fast; clang ~termux-api; pkg-config slowest) | One RUN_COMMAND per package (`action` **`install_one`**), final probe |
| — | `NONE` | Hide **Install backend**; **Install Native USB Tooling** when runtime missing | **Ctl** allowed when `mayDispatchRuntimeCtl()` |

**Button labels (I4):** **Install backend** until Termux **`termux-api`** package is installed (consent + progress **only** for `pkg install termux-api`); then **Install Native USB Tooling** with the long consent for remaining build packages + `android_usb_serial` (specialized stack).

**Gate summary:**

| API | Meaning |
|-----|---------|
| `shouldSuppressRunCommandDispatch()` | Block all RUN_COMMAND during F-Droid/Termux/RUN_COMMAND/allow-external-apps steps |
| `canUseRunCommand()` | Android permission granted **and** Termux transport considered usable for **setup** probes |
| `backendSetupComplete()` | `blockReason == NONE` (includes Termux **`termux-usb`** present) |
| `mayDispatchRuntimeCtl()` | Transport ready **and** `backendSetupComplete()` — **required** before `serialusb-runtimectl` short/long ops |

**Response kinds (setup, not ctl):** `transport_ping`; `termux_api_pkg_status`; `termux_build_deps_status` (`installed` bool, optional `missing` tool list, `action` `probe` \| `install` \| **`install_one`** + `pkg`). Same `SERIALUSB_TERMUX_RESPONSE` envelope as I2 (`protocol_version` 1).

**Native build packages (I4):** Required for `manager/` + `bridge/` **make** (not CMake): **`git`**, **`make`**, **`clang`** (+ `clang++`), **`pkg-config`**, **`libusb`** (provides `libusb-1.0` for the bridge Makefile). **Out of scope** for USB-manager install: **`golang`**, **`cmake`**, **`ncurses-utils`** (Arduino / Code::Blocks tablet experiments in [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md)).

**Automated setup UX (2027-01-01):** **Two phases.** Phase A — **Install backend** + `BackendSetupDialogs.showTermuxApiPkgInstallConfirm`: **termux-api only**. Phase B — after gate `installed`, button **Install Native USB Tooling** + `AutomatedBackendSetupDialogs` (build tools + optional native stack). Progress: per build-tool package, then ctl/bootstrap/install.

**UI results (2027-01-01 implementation):**

| Observation | Expected behavior |
|-------------|-------------------|
| User taps Proceed on `pkg install termux-api` | Non-cancelable progress dialog; **Install backend** remains; native tooling / **Info** hidden until ladder complete |
| `termux_api_pkg_status ok=true` after probe/install | **Do not** auto-run ctl during pkg step; after full backend + ctl on disk, **`onResume`** may run one **`probe`** (+ chained **`status`**) |
| Backend complete but ctl not bootstrapped | **Install Native USB Tooling** runs **B1** then ctl **`install`**; **Refresh** / **Info** assume ctl present (`RuntimeCtlPresenceGate`) |
| `pkg install` fails in Termux | Broadcast `installed:false`; clear installing state; return to **Install backend** with user-visible failure (no silent hang) |

**Native provisioning (unchanged I3):** After backend setup, user **Install** + confirmation runs ctl **`install`** in Termux (`runtime_i3_provision.py`); pin **`22dce5c6a5947991f87f50bfb2fd85dc1bbb7f90`** — edit only **`scripts/serialusb/runtime_source_pin.json`**; APK asset is a `syncI1Assets` copy. This is **not** part of **Install backend**.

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
- **I1 (done):** SHA-256 of ctl asset vs build-time record; base64 embed in bootstrap installer; idempotent or trusted upgrade (I2).
- Persistent **op record** on disk is authoritative; `am broadcast` (`SERIALUSB_TERMUX_RESPONSE`) is **notify only** (§7.3 — P1 used `p1-test/op.json`).

**B2 maintainer assist (optional, not product):** copy scripts from `~/git/android_usb_serial/scripts/p1/` into `~/.local/lib/serialusb/` — P1 harness; product **B1** stages the same content from the APK.

**Fallback (user-assisted, unchanged intent):** export bundle to shared storage + one documented Termux copy — only if RUN_COMMAND from APK is unavailable. No `~/experiments/*`.

### 6.2 Provisioning (use installed entry point)

**When:** §4.12 **backend setup complete**; **B1** bootstrap has staged **`~/.local/lib/serialusb/serialusb-runtimectl`** (I1); RUN_COMMAND targets that fixed path (B2).

**Goal:** `probe` / `verify` / `install` / `repair` / `status` via stdin envelope — git, make, install, manifest (§5). APK uses `mayDispatchRuntimeCtl()` so ctl is not invoked during the prerequisite ladder.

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

**Return path (P1 confirmed):** Termux script completes op → `am broadcast` to **`com.tb.serialusbmanager.transport.SERIALUSB_TERMUX_RESPONSE`** with extras `request_id`, `kind`, and bounded payload (reuse `RequestIdValidator` / size caps). **One receiver** parses `kind`: `bootstrap_result` | `op_record` (P1) → `runtime_result` | `manager_status` | `operation_record` (I2) → **`transport_ping`** | **`termux_api_pkg_status`** (I4 backend setup). APK **must** reconcile long ops via **persistent op record** if broadcast missed (§7.3); setup probes use short-timeout UI state only.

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

### 9.1 Backend setup (I4)

| State | UI |
|-------|-----|
| Any `blockReason` in §4.12 | **Install backend** only; prerequisite dialog per step |
| `TERMUX_API_PKG_INSTALLING` | Blocking progress dialog; no **Verify** |
| Setup complete (`NONE`) | Hide **Install backend**; enable §9.2 controls |

Transport errors during setup are **setup/transport** messages, not “runtime corrupt” (align with I3 `probe` availability split — [I3 report](../reports/android_serialusb_i3_runtime_provisioning_2026-12-31.md) §Termux / manager availability).

### 9.2 Native runtime (I3 + I4)

Minimal RUNTIME section on `MainActivity`:

| State | UI |
|-------|-----|
| Not installed (probe) | Explain + **Install** (confirmation) |
| Valid | **Info** dialog (pin, git HEAD, components); **Update / repair** when APK embedded pin ≠ Termux `git_head` |
| Incomplete / outdated | **Repair** + version hint |
| In progress | Progress text; disable duplicate starts |
| Failed | Show structured error; **Retry** |
| Cancelled | No mutation message |

Show: runtime git pin, `runtimectl` version, manifest/ctl metadata in **Info**. **Not** a terminal or package manager. SERIAL STATUS / summary counts update via ctl **`status`** (§4.7.1): chained after **`probe`**, or **Refresh** when install already valid.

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

**Sequence:** **P1 → P2 → I1 → I2 → I3/I4 → V**

### A10.1-P1 — COMPLETED (2026-12-31)

Established on reference tablet (see investigation report; no further P1 reruns required):

- **APK → Termux:** `RUN_COMMAND` bootstrap (**B1** asset stage + **B2** fixed path).
- **Termux → APK:** response delivery via `SERIALUSB_TERMUX_RESPONSE` broadcast (notify).
- **Recovery:** persistent operation result on disk (`op.json` pattern; authoritative over broadcast).
- **Safety:** duplicate-operation protection while op non-terminal.
- **Regression:** A4-T `serialusb-list` behavior preserved.

### A10.1-I1 — COMPLETED (2026-12-31)

Established on reference tablet (see [I1 report](../reports/android_serialusb_i1_runtimectl_bootstrap_2026-12-31.md)):

- **Trusted bootstrap:** versioned APK asset → B1 `cat` + `exec`; idempotent install; base64 ctl payload (avoids Termux heredoc digest mismatch).
- **Canonical ctl:** `~/.local/lib/serialusb/serialusb-runtimectl`; initial I1 ops `probe`, `version`; isolated `i1-bootstrap/op.json`.
- **Package:** `com.tb.serialusbmanager` only; A4-T unchanged.

### A10.1-I2 — COMPLETED (2026-12-31)

Established on reference tablet (see [I2 report](../reports/android_serialusb_i2_status_transport_2026-12-31.md)):

- **Manager status:** ctl `status` → PING + GET_STATUS + LIST_PORTS **`provision:false`**; `manager_unreachable` when IPC fails.
- **Response:** `protocol_version` **1**; kinds `manager_status`, `runtime_result`, `operation_record`; `RuntimeTermuxResponseReceiver`.
- **Op state:** `~/.android_usb_serial/state/runtimectl-op.json` authoritative; recovery via `QUERY_OPERATION_RECORD`; duplicate long-op guard (synthetic `i2_simulate_long`).
- **Ctl version:** **`i2-0.1.0`**; trusted APK upgrade when packaged SHA changes.
- **Regression:** A4-T preserved; manager/bridge production binaries untouched. Matrix **I2-A–L PASS**.

### A10.1-I3 — COMPLETED (2026-12-31, ctl + tablet)

Established via SSH / maintainer ctl on reference tablet (see [I3 report](../reports/android_serialusb_i3_runtime_provisioning_2026-12-31.md)):

- **Ops:** `probe`, `verify`, `install`, `repair`, `start_manager` with git pin, staged install, backup/rollback, `runtime-manifest.json`.
- **Pin:** `22dce5c6a5947991f87f50bfb2fd85dc1bbb7f90` embedded in ctl assets; `runtimectl_version` **`i3-0.1.0`**.
- **Availability model:** `runtime_installation.valid` vs `manager_ipc.ping_ok` vs transport — GUI must not conflate (report table).
- **Remaining:** push outstanding `runtime_i3_provision.py` / `stage1_refresh.c` to `origin`; **APK RUN_COMMAND** matrix row still **NOT TESTED** until clean APK install.

### A10.1-I4 — IMPLEMENTATION COMPLETE (2027-01-01)

**Decision:** Planned I4 APK/GUI work is **delivered**. Completion does **not** assert that every §14 case has been executed or passed. **Stage V** owns remaining validation, release metadata, and formal regression. **Do not reopen I4** solely because Stage V is incomplete.

**Evidence:** [I4 report](../reports/android_serialusb_i4_gui_integration_2026-12-31.md) (2026-12-31 baseline + 2027-01-01 close-out appendix); reference tablet exercises 2027-01-01 (informal, not a §14 matrix).

#### A. Backend prerequisite ladder (implemented)

- F-Droid / Termux installation guidance (`BackendSetupDialogs`, `TermuxRuntimePrerequisites.blockReason`).
- RUN_COMMAND permission and transport checks (`TermuxTransportGate`, transport ping).
- **`allow-external-apps`** prerequisite surfaced before external RUN_COMMAND.
- Termux:API **Android application** install step.
- Termux **`termux-api`** package (`TermuxApiPackageGate`, confirm + progress UI).
- Native build dependencies: **git, make, clang, pkg-config, libusb** (`TermuxBuildDepsGate`, per-package install).
- **Separation** of backend setup vs native **`install`** / **`repair`** (`mayDispatchRuntimeCtl()`, `backendSetupComplete()`).
- **Suppression** of premature **`serialusb-runtimectl`** during ladder (`shouldSuppressRunCommandDispatch`, pkg/build-deps probes only).

#### B. Native runtime integration (implemented)

- Trusted **B1** bootstrap (`RuntimectlBootstrapTransport`, embedded Python ctl bundle via `syncI1Assets`).
- Canonical **`~/.local/lib/serialusb/serialusb-runtimectl`** (`RuntimeCtlPresenceGate`, `I1Constants`).
- Native **`install`** / **`repair`** long ops with consent, progress, op-record polling.
- **`probe`**, **`verify`**, **`start_manager`**, **`status`**, **`operation_record`** via `RuntimeRequestReceiver` / `RuntimeTransport`.
- Canonical **`serialusb-receiver`** path (`I1Constants.SERIALUSB_RECEIVER_PATH` → `~/.local/lib/serialusb/serialusb-receiver`).

#### C. GUI (implemented)

- Preserved USB **descriptor** viewer (`UsbMetadataCollector`, copy JSON unchanged).
- **RUNTIME** installation + manager reachability (`RuntimeProbeModel`, RUNTIME panel).
- **SERIAL STATUS** per device (`ManagerStatusIndex`, `SerialStatusFormatter` — manager `state`, PTY, registration, bridge, stale).
- **Info** dialog (`RuntimeInfoFormatter`); **Update / repair** when APK pin ≠ Termux `git_head`.
- **`probe`** on resume (one-shot) + **chained `status`** when install valid; manual **Refresh** (`refreshAll`).
- **Removed** ~20 s periodic background ctl polling (`onPause` cancels coordinator handler work).
- **Foreground-aware A4-T** (`UsbMetadataTransportGate` — metadata RUN_COMMAND only when foreground or native-install session).

#### D. Transport (implemented)

- I2 **request correlation** (`RequestIdValidator`, `RuntimePendingRequests`, 10 s short-op unknown).
- **Persistent** `runtimectl-op.json` recovery on resume.
- **Separate** transport vs `runtime_installation.valid` vs `manager_ipc.ping_ok` (no conflation in UI policy).
- **No invented** per-device manager state without **`manager_status`** / `GET_STATUS` payload (`managerReachable` gate).

#### Explicitly not I4 scope (preserved prohibitions)

- **No** GUI **`LIST_PORTS provision:true`** and **no** dedicated GUI **Provision** action — USB authorization and bridge provisioning remain **manager / discovery workflow** (§1.1, §17).
- **No** GUI **`termux-usb`**.
- **No** APK direct **`manager.sock`** access.

#### Deferred / Stage V / observations (not I4 blockers)

- §14 validation execution and PASS recording.
- APK **versioning, signing**, artifact verification (§6).
- **Fresh-device** full ladder on a second tablet (includes deferred **pkg-config RUN_COMMAND stall** observation — §16).
- **Optional UX:** automatic **`status`** on every foreground USB attach/detach (§16) — enumeration on USB events is required; extra ctl on each event is refinement only.
- **`origin` sync** for outstanding I3 sources (maintainer hygiene).
- **Termux stopped** is **not** an I4 blocker — RUN_COMMAND may start Termux; **no** additional Termux lifecycle handling planned in I4.

### A10.1-V — NEXT (2027-01-01)

**Active stage.** Retains all §14 cases; **do not** mark unexecuted tests PASS. **Do not** rerun P1/I1/I2/I3 matrices unless a specific regression requires it.

| Area | V obligations |
|------|----------------|
| GUI regression | Descriptor viewer; RUNTIME vs SERIAL STATUS consistency; Info / Install / Update-repair / Start manager |
| Manager lifecycle | Stopped vs running; CPX attach/detach; **candidate** / pending / **pty_active**; stale and missing manager records |
| Operations | Op-record recovery after GUI kill; idempotent **repair**; duplicate **install** guard |
| Integration | A4-T regression; **env.sh-free** manager/bridge; A10 discovery regression (`board list` + config file) |
| Release | APK versionCode/versionName policy; signing; GitHub release artifact for A11 |
| Handoff | A11 consumer contract (`ENSURE_RUNTIME`, verify-only Intent) against implemented GUI |

**Fresh-device provisioning** remains a **separate deferred gate** (not required to close I4).

### Stage table

| Stage | Focus | Key files (expected) | Stop if |
|-------|--------|----------------------|---------|
| **P1** | **COMPLETED** | `scripts/p1/`; `P1BootstrapTransport`; `syncP1Assets` | — |
| **P2** | **COMPLETED** | This plan §4, §8–9 | — |
| **I1** | **COMPLETED** | `scripts/serialusb/`; `bootstrap/*`; `syncI1Assets` | — |
| **I2** | **COMPLETED** | `runtime/*`; ctl `status`; `runtimectl-op.json` | — |
| **I3** | **COMPLETED** | `runtimectl`; `runtime_i3_provision.py`; manifest | Mandatory `env.sh` in install path |
| **I4** | **IMPLEMENTATION COMPLETE** | `RuntimeUiCoordinator`, gates, `MainActivity`, [I4 report](../reports/android_serialusb_i4_gui_integration_2026-12-31.md) | Reopen only on implementation regression |
| **V** | **NEXT** — §14 matrix, release, A11 handoff | `build.gradle`, signing, tablet regression logs | A4-T / A10 discovery break |

**Dependencies:** P1 → **P2** → I1 → I2 → I3 → **I4** → **V**.

---

## 14. Validation matrix (Stage V — execution owner)

**Owner:** **A10.1-V** (2027-01-01). I4 implementation is complete; this section lists **obligations**, not completed results. **No PASS claims** below unless a future validation report explicitly records them.

### A. Descriptor GUI

Unchanged raw view; copy JSON still works.

### B. Manager status

Empty bus; candidate; authorization_pending; bridge_starting; pty_active; unplug/replug; manager down; stale; multiple devices — fixtures + CPX where marked.

### C. Provisioning

Runtime absent; valid skip; interrupted install (op record `interrupted_or_unknown` → reconcile via `probe`); failed build; wrong git HEAD; idempotent second run; duplicate `install` rejected while op unresolved; repair; manager left running.

### C.1 Backend setup (I4)

| Case | Expect |
|------|--------|
| Fresh device, no F-Droid | **Install backend** → F-Droid step only; no ctl RUN_COMMAND |
| Termux without Run Command | App settings step; no ctl |
| `allow-external-apps` false | Transport check / instructions; no ctl |
| Termux:API app missing | F-Droid Termux:API step; pkg probe suppressed until app installed |
| `termux-api` pkg missing | Confirm → install; progress dialog; **Verify** hidden until `installed:true` |
| Pkg install success | No automatic ctl during pkg step; after backend complete, resume → one **`probe`** (+ chained **`status`** if valid) |
| Pkg install failure | `installed:false` broadcast; failure message; **Install backend** returns |
| Backend complete, ctl absent | **B1** on native install / bootstrap path; `RuntimeCtlPresenceGate` suppresses ctl RUN_COMMAND until staged |
| CPX attach/detach, app foreground | Enumeration updates immediately; SERIAL STATUS updates after **`probe`/`status`/Refresh** path; expect `candidate` when Stage‑1 ingest succeeds (optional per-event **`status`** — §16) |
| App background, manager polling | `serialusb-list` may time out (gate closed); Stage‑1 refresh requires foreground for A4-T answer |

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
4. Code::Blocks **Intent** to APK for `ENSURE_RUNTIME` (A11 P) — **verify during V**.
5. Signing keystore for release APK — **V deliverable**.
6. **`query` / B1 query asset** still uses `bash -s` for small `p1-query-op.sh` — revisit if stdin policy tightens.
7. ~~**B1 bootstrap must stage Python ctl bundle**~~ — **resolved 2027-01-01** (`syncI1Assets`).

**Resolved (I4 close-out):** **`arduino-cli.yaml`** owned by wizard layer (today **A11**); **`env.sh`** not mandatory; **RUN_COMMAND** package-scoped; **I4** GUI complete; **no GUI `provision:true`** / **no GUI `termux-usb`**; product paths under **`~/.local/lib/serialusb/`**; **probe → chained `status`** for SERIAL STATUS; periodic background ctl **removed**.

**Fresh-device validation (deferred gate — Stage V):**

8. **pkg-config RUN_COMMAND stall (2027-01-01 observation):** On a fresh Termux, `apt install -y pkg-config` invoked via RUN_COMMAND remained active ~15 minutes. During investigation, `dpkg` was configuring OpenSSL and blocked in **anon-pipe-read** (stdin anonymous pipe; stdout/stderr on `/dev/pts/2`). Install was terminated gracefully; `dpkg --configure -a` recovered; `dpkg --audit` reported no incomplete packages; interactive `pkg install pkg-config` succeeded (`pkg-config --version` → 0.29.2). **Root cause not established** — do **not** attribute solely to OpenSSL. **Decision:** reproduce on another tablet at next fresh install; **do not** uninstall pkg-config or reset Termux on the reference tablet now; **do not** redesign the package installer in I4; **not** an I4 completion blocker.

**Optional UX (not I4 outstanding work):**

9. **Automatic `status` on every foreground USB attach/detach** — refinement beyond enumeration + probe/status/Refresh; may be implemented later without reopening I4.

**Pending cross-plan architecture (record only — do not implement in I4/V USB scope):**

10. **Arduino CLI + five builtins** may move to an **optional SerialUSBManager provisioning layer**, superseding the older assumption that **A11 alone** installs Arduino CLI. **A11 plan revision** required before implementation; **no** Arduino tooling in I4.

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
- **Revised:** 2026-12-31 — **Sequence corrected:** P1 COMPLETED; **P2 next**; dependency chain P1 → P2 → I1 → I2 → I3/I4 → V.
- **Revised:** 2026-12-31 — **P2 complete:** §4 source-grounded status model, correlation, GUI wireframes, refresh policy, I1–I4 handoff, validation design.
- **Revised:** 2026-12-31 — **I1 complete:** trusted `serialusb-runtimectl` bootstrap; I1 report; ctl `i1-0.1.0` baseline superseded by I2 ctl.
- **Revised:** 2026-12-31 — **I2 complete:** manager status transport, `protocol_version` 1 response envelope, `state/runtimectl-op.json`, matrix I2-A–L PASS (reference tablet); **next: I3**.
- **Revised:** 2027-01-01 — **I3 complete** (ctl/tablet); **I4 in progress:** §4.12 backend prerequisite ladder, transport/pkg gates, GUI gating (`mayDispatchRuntimeCtl`, progress install, no post-pkg ctl spam); §9 split setup vs native provisioning; §14 C.1; pin **`22dce5c`**; B1 Python ctl bundle in bootstrap template (`syncI1Assets`).
- **Revised:** 2027-01-01 — **I4 UX (tablet):** §4.7 probe + chained **`status`**, **`UsbMetadataTransportGate`**, no periodic ctl; §4.7.1 RUNTIME vs SERIAL STATUS; product **`serialusb-receiver`** path; **Info** / **Update / repair**; bootstrap `ok` parsing; §16 resolved probe/status UNKNOWN mismatch.
- **Revised:** 2027-01-01 — §4.7 USB enumeration + probe/status/Refresh policy; optional per-event **`status`** noted §16.
- **Revised:** 2027-01-01 — **I4 IMPLEMENTATION COMPLETE** close-out; **Stage V NEXT**; I4 scope summary §13; removed erroneous open item **GUI `provision:true`**; pkg-config stall deferred §16; pending optional Arduino tooling layer §16.
- **Companion:** [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) (A11).