# A10.1 — SerialUSBManager runtime owner (implementation plan)

**Status:** **A10.1-P1 COMPLETED** · **A10.1-P2 COMPLETED** · **A10.1-I1 COMPLETED** · **A10.1-I2 COMPLETED** · **A10.1-I3 COMPLETED** · **A10.1-I4 IMPLEMENTATION COMPLETE** · **A10.1-I5 CLOSED** · **A10.1-I6 IMPLEMENTATION COMPLETE (ctl + APK GUI, local)** · **Try arduino-cli** GUI **IMPLEMENTATION COMPLETE (local)** · **§14.H PENDING** · **A10.1-V** (after I6 §14.H). **Technical authority (Arduino toolchain):** [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md). **Precedes and gates** [A11](versioning_plan_v5_0A.md). Evidence: [P1](../reports/android_serialusb_p1_bootstrap_transport_2026-12-31.md) · [I1](../reports/android_serialusb_i1_runtimectl_bootstrap_2026-12-31.md) · [I2](../reports/android_serialusb_i2_status_transport_2026-12-31.md) · [I3](../reports/android_serialusb_i3_runtime_provisioning_2026-12-31.md) · [I4](../reports/android_serialusb_i4_gui_integration_2026-12-31.md) · [I5](../reports/android_serialusb_i5_connect_2027-01-01.md) · [I6](../reports/android_serialusb_i6_implementation_2027-01-02.md) (do not rerun P1/I1/I2/I3 matrices unless regression).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (APK, manager, bridge, scripts).

**References:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md), [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md), [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md), [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md), [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).

---

## 1. Governing architecture

### 1.1 Responsibility split

| Owner | Owns | Does **not** own |
|-------|------|------------------|
| **SerialUSBManager / A10.1** | USB descriptor GUI; **interactive USB→PTY connect** (**I5**); manager/bridge/**PTY** status display; **staged Termux setup**; **native USB runtime** (**I3/I4**); **optional Arduino CLI + five builtins + ctags** (**I6**); **baseline `arduino-cli.yaml`** (create/verify/repair — §13 I6); both **Arduino compatibility patches**; separate USB + **Arduino manifests**; **APK build, version, signing**; published **Android interface** for Code::Blocks | **Direct** `manager.sock`; **`termux-usb`** or USB data plane from APK; arbitrary shell; reimplementing Arduino CLI in APK |
| **Termux / `android_usb_serial` (executed under APK request)** | Pinned `~/git/android_usb_serial`; manager/bridge **`make`** + install; manager IPC + **`provision.c`**; `serialusb-list` / `serialusb-receiver`; **I6** builds under `~/git/*` per [runtime reference](../reports/android_arduino_runtime_reference.md); **no mandatory `env.sh`** (§5.4) | APK UI; wizard UX |
| **Code::Blocks / A11** | Wizard UX; compiler profile integration; **ordinary project** generation; **`arduino-cli` invocation** with explicit **`--config-file`**; board/platform workflows outside **I6** install scope; **read/consult** `arduino-cli.yaml`; **modify yaml** when wizard workflows require (must preserve **`directories.data`** invariant); **consume** SerialUSBManager for USB + Arduino tooling status/install | Arduino **Git/patch/native build**; **`RUN_COMMAND`**; duplicate provisioning UI; modify APK Java |

Neither component reimplements Termux:API, the USB bridge, or Arduino **`serial-discovery`** IPC client logic.

### 1.2 Objective

Deliver a **versioned, validated SerialUSBManager APK** that:

1. Preserves and extends the **raw USB descriptor** viewer.
2. Shows manager-sourced serial/bridge/authorization state (**I4** read-only; **I5** user-initiated connect).
3. **Provisions and repairs** the native USB stack through a **fixed operation protocol** (**I3/I4**).
4. **Optionally** provisions Arduino CLI + five builtins (**I6**) per [runtime reference](../reports/android_arduino_runtime_reference.md).
5. Hands off a **documented interface** for A11 — USB runtime + Arduino tooling — without wizard-side Termux builds.

**Out of scope (unchanged boundaries):** Sketch compile/upload acceptance in **I6**; serial-monitor end-to-end; BOSSA/bootloader replacement; clean-device one-shot (**deferred gate** — §16). **I6** automates **documented** M1/A9/A10 toolchain install only — not platform/sketch workflows.

---

## 2. Current verified baseline

| Item | Source |
|------|--------|
| A4-T metadata | `scripts/serialusb-list` ↔ `SerialUsbListRequestReceiver` ↔ `scripts/serialusb-receiver` → `~/.android_usb_serial/responses/` |
| Manager IPC v1 | `GET_STATUS`, `LIST_PORTS`, `PING` — `manager/src/ipc_v1.c` |
| H3 layout | `config/a8h-h3-tablet.sh` — **behavioral baseline** (to be refactored for safe/idempotent A10.1 ops, not copied blindly with `make clean all`) |
| APK today | `MainActivity` descriptors only; `applicationId` **`com.tb.serialusbmanager`**; `versionCode` **1** / `versionName` **1.0** — `SerialUSBManager/app/build.gradle` |
| Receiver path (product) | `TermuxRunCommandTransport.RECEIVER_SCRIPT_PATH` = `I1Constants.SERIALUSB_RECEIVER_PATH` → **`~/.local/lib/serialusb/serialusb-receiver`** (I3 install layout); legacy `…/experiments/serialusb-a4t/…` **removed** from APK transport (2027-01-01) |
| **`serialusb-runtimectl` (I1–I3 + I6)** | Canonical `~/.local/lib/serialusb/serialusb-runtimectl` — version **`i3-0.1.0`**; bootstrap via `syncI1Assets`; embedded **`runtime_source_pin.json`** (sole source `scripts/serialusb/runtime_source_pin.json`) — pin **`commit`** **`c3e0b44`** (`c3e0b444bc34c944591a05dbf4e2052b5360745d`, Termux `~/git` checkout); **APK build tree** **`a48bf81`** (`a48bf812f38e2c785ae55cffc98d897b81fc2bcf`, *pinned*); USB + **`arduino_*`** + **`stop_manager`** + app-driven Arduino **`pkg`** |
| **P1 PoC (tablet)** | `P1MaintainerRequestReceiver` + `P1BootstrapTransport`; isolated `~/.android_usb_serial/p1-test/op.json` — **B1 + B2 PASS** (2026-12-31) |
| **I2 transport (tablet)** | `RuntimeRequestReceiver` / `RuntimeTermuxResponseReceiver`; kinds `manager_status` \| `runtime_result` \| `operation_record`; **`protocol_version` 1**; matrix **I2-A–L PASS** on reference tablet (2026-12-31) |
| **I3 provisioning (ctl + tablet SSH)** | `install` / `repair` / `probe` / `verify` / `start_manager`; `runtime-manifest.json`; pin-driven git checkout; staged backup/rollback — matrix **I3-A–N PASS** (2026-12-31); **I3 APK transport** still requires clean APK rebuild (report) |
| **I4 backend prerequisites (APK, 2027-01-01)** | `TermuxRuntimePrerequisites`, `TermuxTransportGate`, `TermuxApiPackageGate`, `TermuxBuildDepsGate`, `RuntimeCtlPresenceGate`, `BackendSetupDialogs`, `RuntimeUiCoordinator` — **Install backend** ladder through Termux **`termux-api`** + build-deps; **no ctl** until `mayDispatchRuntimeCtl()`; kinds `termux_api_pkg_status`, `termux_build_deps_status`, `runtime_ctl_presence` + transport ping |
| **I4 RUNTIME / SERIAL STATUS UX (APK, 2027-01-01)** | RUNTIME banner from ctl **`probe`**; per-device SERIAL STATUS from ctl **`status`** (`ManagerStatusIndex` / `SerialStatusFormatter`); **automatic `status` after successful `probe`** when install valid; **no** ~20 s periodic ctl loop; **`UsbMetadataTransportGate`** (A4-T / `serialusb-list` only when foreground or native-install session); **Info** + **Update / repair** when pin ≠ `git_head`; bootstrap `ok` string fix (`BroadcastExtras.getOk`) |
| **I5 connect + disconnect (tablet, 2027-01-01)** | Reference tablet (**Lenovo TB336FU**): Adafruit CPX **`239A:8018`** — full connect/disconnect/reconnect path; **I5-8–I5-10** PASS ([I5 report §14.G](../reports/android_serialusb_i5_connect_2027-01-01.md), [screenshot](../reports/assets/android_serialusb_i5_tablet_bidirectional_2027-01-01.png)); **§14.G COMPLETE** (2027-01-01) |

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

`resources/arduino/wizard.script`, toolchain detection, project templates — **A11 does not** acquire, patch, or natively build Arduino CLI or the five builtins (**I6** owns install/patches). Legacy OGRE **`macgit` / `macpatch` / `maccmake`** patterns apply to **non-Android** or **non-toolchain** flows only; on Android, **`AndroidGitAcquire` / patch / build for the six binaries** is **superseded** by SerialUSBManager **I6**. See [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md).

---

## 4. P2 — Status model, correlation, GUI (design complete)

**Stage:** P2 **COMPLETED** (2026-12-31). Design baseline for status/GUI (§4); **I5 CLOSED** (2027-01-01, §14.G tablet PASS); **I6** ctl + APK Arduino panel **implemented locally** (§13 I6 — **§14.H not executed**); **active forward work:** tablet **§14.H** (includes **`arduino-cli board list`**) → **V** (integration validation). Do **not** read this section as “Stage V follows I4 directly.” Aligns with [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md) for **I6** toolchain semantics. Source inspected: `MainActivity.java`, `UsbMetadataCollector.java`, `device_state.h`, `device_state.c`, `ipc_v1.c`, `bridge_registry.c`, `activity_main.xml`, `res/values/strings.xml`, P1 maintainers, **`com.tb.serialusbmanager.runtime`** (I2+), **`com.tb.serialusbmanager.ui`** (`ArduinoUiCoordinator`, `ArduinoInfoFormatter`, …).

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
| **I4** | **IMPLEMENTATION COMPLETE** — §4.12 ladder + §4.6–§4.7 GUI; §9; **B1** bootstrap; descriptor UI preserved | `TermuxRuntimePrerequisites`, `RuntimeUiCoordinator`, `MainActivity`, … | Reopen only on I4 regression — §14 execution **after I6** (**V**) |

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

**Native provisioning (I3 + I6):** After backend setup, user **Install** + confirmation runs ctl **`install`** in Termux; pin **`commit`** **`c3e0b444bc34c944591a05dbf4e2052b5360745d`** (edit **`scripts/serialusb/runtime_source_pin.json`**); build APK from **`a48bf81`** or later (**`syncI1Assets`** embeds pin). Termux git checkout follows pin **`commit`**, not APK HEAD. Arduino: **`arduino_component_pin.json`** in that checkout. Not part of **Install backend**.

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

**Cover (USB only — I3 `install`/`repair`):** `~/git/android_usb_serial`; manager + bridge builds; `ptyserial`, `libusbuart.so`, `ptyserial-launch.sh`, `serialusb-list`, `serialusb-receiver`; canonical dirs (§5.4). **Does not** install **`arduino-cli.yaml`** — **I6** owns baseline Arduino config (§13).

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
| `ARDUINO_CONFIG_FILE` | Arduino CLI configuration lookup (verified in pinned CLI source); optional interactive Termux shell | Not required for USB stack or automated Arduino operations | **I6** creates/verifies the canonical yaml and optionally exports this variable through managed `.bashrc` configuration. **A11** and automated operations continue to use explicit **`--config-file`** with an absolute path. |

**Smallest planned native/shell changes (A10.1 I3 — not in this planning task):**

1. `manager/scripts/ptyserial-launch.sh` — remove **requirement** to source `env.sh`; always apply §5.4 inline defaults (optional `env.sh` source may remain as **non-normative** dev convenience until removed).
2. `manager/src/stage1_refresh.c` — canonical `serialusb-list` path without production experiment fallback.
3. `manager/src/provision.c` — tighten `provision_configure_paths` production defaults to canonical paths (retain env **overrides** and test-only experiment paths behind explicit test env).
4. A10.1 **`install`** must not `install` `env.sh` into `~/.config/android_usb_serial/` as a required artifact (optional doc-only copy **discouraged**).

**Validation (Stage V, after I5/I6):** manager start **without** sourcing `env.sh`; `serialusb-list`; **I5** connect; A10 `board list` with **I6** `arduino-cli.yaml` — regression matrix §14.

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

**Arduino runtime manifest** (**I6**): separate from USB manifest — component SHAs, git pins (six binaries), patch SHAs, **`arduino-cli.yaml`** hash, last verify. **Wizard/project manifest** (**A11**): FQBN, platform pins, consumed tool versions — see [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) §A11.7; **does not** replace **I6** install truth.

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

**Sequence:** **P1 → P2 → I1 → I2 → I3 → I4 → I5 → I6 → V**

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
- **Pin:** `runtime_source_pin.json` **`commit`** **`c3e0b444bc34c944591a05dbf4e2052b5360745d`** (`c3e0b44`); **APK build** **`a48bf81`** (`a48bf812f38e2c785ae55cffc98d897b81fc2bcf`, *pinned*); `runtimectl_version` **`i3-0.1.0`**.
- **Availability model:** `runtime_installation.valid` vs `manager_ipc.ping_ok` vs transport — GUI must not conflate (report table).
- **Remaining:** push outstanding `runtime_i3_provision.py` / `stage1_refresh.c` to `origin`; **APK RUN_COMMAND** matrix row still **NOT TESTED** until clean APK install.

### A10.1-I4 — IMPLEMENTATION COMPLETE (2027-01-01)

**Decision:** Planned I4 APK/GUI work is **delivered**. Completion does **not** assert that every §14 case has been executed or passed. **Validation** is **V after I5 and I6** (§14). **Do not reopen I4** for optional GUI, pkg-config investigation, or because **V** is incomplete.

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

#### Explicitly not I4 scope (unchanged — **I5** owns connect)

- **No** user **Connect** / device provisioning control in I4 (read-only SERIAL STATUS only).
- **No** GUI **`termux-usb`**; **no** APK **`manager.sock`** client.

#### Deferred from I4 (do not reopen I4)

- Fresh-device **pkg-config** RUN_COMMAND stall (§16.8).
- Optional per-USB-event auto-**`status`** (§16.9).

---

### A10.1-I5 — CLOSED (interactive USB serial connection, 2027-01-01)

**Report:** [android_serialusb_i5_connect_2027-01-01.md](../reports/android_serialusb_i5_connect_2027-01-01.md). **§14.G tablet matrix:** **PASS** / **CLOSED** on reference tablet — full I5 matrix on CPX **`239A:8018`**; [evidence screenshot](../reports/assets/android_serialusb_i5_tablet_bidirectional_2027-01-01.png). Single USB port — no multi-device matrix. **Out of scope for I5 closure:** **`arduino-cli board list`** on a fresh Termux — **I6** (toolchain absent after Termux reinstall).

**Do not reopen I5** except targeted USB/connect regression; forward Arduino/discovery **`board list`** validation is **I6** / **Stage V**.

**Objective:** For a device the manager classifies as **`candidate`**, SerialUSBManager offers **Connect as Serial Port**. The user **explicitly** initiates Termux USB authorization and USB→PTY provisioning. SERIAL STATUS and optional **“Connected”** UI reflect **manager-confirmed** exportable PTY state — not an independent APK connection flag. The app is **usable for USB serial without Arduino CLI or Code::Blocks**.

**Authority:** Manager **`GET_STATUS` `state`** and **`usb_path`** — **not** APK CDC classifier or VID/PID alone. Correlation **path-only**.

#### Connection success semantics (mandatory — no APK-side connection state machine)

Distinguish these phases; **do not** conflate them in UI or ops:

| Phase | Meaning | GUI |
|-------|---------|-----|
| **1. Connect request accepted** | Fixed ctl short op dispatched; manager IPC provision path **armed** for selected **`usb_path`** (post **I5-G1**). ctl/IPC **`ok`** here means **request accepted**, **not** serial ready. | “Connecting…” / Connect disabled; **not** “Connected” |
| **2. USB authorization** | Manager `authorization_pending` / Termux permission UI | Termux auth line from manager `state` |
| **3. Bridge registered** | Manager progresses toward `bridge_starting`; `registration_id` populated when registry accepts | Bridge line from **`GET_STATUS`** / **`LIST_PORTS`** |
| **4. PTY active and exportable** | Selected **`usb_path`**: `state == pty_active`, **nonempty** `pty_path`, and matching **`LIST_PORTS` `ports[]`** entry with **exportable** registration per **`bridge_registry_is_port_exportable`** (same rule as §4.1 — empty `ports[]` does **not** count as connected) | May show **“Connected”**; display **actual** `pty_path`; refresh via **`status`** |

**No invented PTY** at any phase. After ctl/IPC success, poll **`status`** until phase 4 or terminal failure/deny. Unplug clears presentation per existing manager lifecycle.

#### Verified architecture path (preserve)

```text
APK → fixed RUN_COMMAND (serialusb-runtimectl connect op — illustrative)
  → manager IPC (LIST_PORTS provision:true or successor)
  → existing provision.c / termux-usb -r -e → ptyserial + libusbuart.so
  → REGISTER_BRIDGE / BRIDGE_READY → PTY
```

APK **must not:** open USB for data plane; pass raw USB FDs; spawn a new bridge; call **`termux-usb`**; connect to **`manager.sock`**; invent manager state.

#### Source inspection — device-specific provisioning (**I5 gate I5-G1**)

**Finding (read-only, `manager/src/ipc_v1.c`, `provision.c`):**

| Behavior | Today |
|----------|--------|
| **`LIST_PORTS` `provision: true`** | Arms batch via `provision_request_batch`; `provision_tick` → **`process_batch()`** |
| **Targeting** | **`process_batch` iterates all rows**; for each **eligible** `DS_CANDIDATE`, calls **`start_one_candidate(row->usb_path, batch)`** — **all candidates** in one batch, not one selected path |
| **`provision_batch`** | Dedupe/skip via `should_skip_provision(row, batch)`; optional string in IPC params |
| **`usb_path` on LIST_PORTS** | Parsed on request object for **`GET_STATUS`** filter — **not** used to limit provision scope today |
| **Internal primitive** | **`start_one_candidate(usb_path, batch)`** already exists — suitable for single-device connect |

**Implemented (I5-G1):**

1. **`LIST_PORTS` `params`:** optional **`usb_path`** when **`provision: true`** — provisions **only** that eligible row; absent → batch-all unchanged.
2. **Ctl:** **`connect_serial`** — `request_id`, `usb_path` → targeted `LIST_PORTS`; broadcast kind **`connect_serial`**; result **`provision_request_accepted`** / **`connected: false`**.
3. **GUI:** **Connect as Serial Port** → ctl → bounded **`status`** poll until exportable **`pty_active`** or terminal manager state.

**Backward compatibility:** `provision: false` unchanged; discovery clients omit `usb_path`; batch provision without `usb_path` unchanged.

**Async / errors:** Reuse existing states (`authorization_pending`, `authorization_denied`, `bridge_starting`, `failed`, `last_error`); duplicate Connect disabled while pending for same path+batch; unplug → existing disconnect lifecycle.

#### GUI state model (planned)

| Manager `state` | Connect button | SERIAL STATUS |
|-----------------|----------------|---------------|
| `candidate` | **Enabled** (user tap) | Show state; no PTY |
| `authorization_pending` | Disabled | Termux auth pending |
| `authorization_denied` | Retry when manager returns eligible | Show `last_error` |
| `bridge_starting` | Disabled | Bridge starting |
| `pty_active` (exportable per §4.1) | Hidden or **“Connected”** only if phase **4** | Show **`pty_path`**; `registration_id`; bridge pid when in `ports[]` |
| `pty_active` not exportable | Disabled Connect / “Starting…” | Show manager `state`; PTY line **—** until exportable |
| `failed` / `stale` | Retry per policy | Actual `last_error`; no invented PTY |
| Manager unreachable / transport timeout | Disabled | UNKNOWN / transport message (I4 rules) |

Keep **APK USB permission** (A), **Termux authorization** (B), and **bridge/PTY** (C) **separate** in UI copy.

#### Lifecycle (planned)

- **Termux stopped:** RUN_COMMAND may start Termux — **no** extra Termux lifecycle UI (same as I4).
- Permission dialog pending, GUI backgrounded/recreated, unplug mid-auth, manager restart — **status** + op correlation refresh; disable duplicate Connect; preserve I2 timeout semantics.

#### I5 acceptance (§14.G — tablet execution)

**Executed (2027-01-01, reference tablet):** **I5-1**, **I5-1b**, **I5-2**, **I5-3**, **I5-4**, **I5-5** (closed — UI), **I5-7**, **I5-8**, **I5-9**, **I5-10**, **I5-13**, **I5-14**. Details in [I5 report](../reports/android_serialusb_i5_connect_2027-01-01.md).

**§14.G tablet matrix (2027-01-01):** **COMPLETE** / **I5 CLOSED** on reference hardware (single USB port) — **I5-1** through **I5-12** executed or closed; **I5-11** **`serialusb-list`** OK (first-call timeout, reruns fine). **`arduino-cli board list`** not executed (Arduino toolchain removed — Termux reinstall); **`board list`** with **`--config-file`** is **I6** acceptance, then **Stage V** integration. **PASS (2027-01-01):** **I5-8** replug/disconnect-unplug; **I5-9** manager down + USB auto-start; **I5-10** GUI force-stop mid Termux permission → relaunch → **`pty_active`** (**`/dev/pts/0`**). **Closed / PASS on tablet (2027-01-01):** **I5-5** — duplicate **Connect** not exercisable (button replaced by **Connecting…** on first tap); **I5-7** — unplug during authorization → honest **failed** / not authorized, no PTY; **I5-3 / I5-4** — USB **cancel-only** UI. Multi-device **out of scope** (single USB port).

Semantics unchanged: **ctl/IPC ok ≠ connected** until manager-confirmed **`pty_active`** + PTY path for selected **`usb_path`** (exportable **`LIST_PORTS`** rule applies to strict “Connected” label; reconnect UX also clears **Connecting…** on non-empty **`pty_path`** when **`pty_active`**).

---

### A10.1-I6 — IMPLEMENTATION COMPLETE (ctl + APK GUI, local) · §14.H pending

**Objective:** SerialUSBManager **optionally** installs, verifies, repairs, and updates the **established** Android Arduino toolchain documented in [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md). **Optional** — USB serial runtime (**I3/I4/I5**) must work **without** Arduino tooling. **Required** for Code::Blocks wizard paths that need **`arduino-cli`** — wizard **consumes** A10.1 interface; **does not** build or patch natives.

**Implementation report (local, not tablet-signed-off):** [android_serialusb_i6_implementation_2027-01-02.md](../reports/android_serialusb_i6_implementation_2027-01-02.md). APK Arduino panel behavior is specified in **§ APK Arduino panel** above. **Try arduino-cli** (§13) is a **small I6 GUI extension** — **implemented locally (2027-01-02)**; tablet **§14.H I6-15…I6-26** still **not executed**; does **not** mark I6 **CLOSED**.

**Provenance class labels:** **HISTORICAL** / **VERIFIED** / **SOURCE-CONFIRMED** / **DERIVED** / **NOT YET VALIDATED** per reference Appendix A — automated I6 installer remains **NOT YET VALIDATED** until **§14.H** / Stage V reports record PASS.

#### Six required binaries (+ CLI)

| # | Component | Pinned revision (reference Appendix A) | Install destination |
|---|-----------|----------------------------------------|---------------------|
| 1 | **arduino-cli** | `969ba18d7fe0fa5deb77f8f6859936814e008e78` | `$HOME/.local/bin/arduino-cli` |
| 2 | **serial-monitor** 0.15.0 | `13b8e8058fd5c3eb24e97cba091f3a897aa20afb` | `$HOME/packages/builtin/tools/serial-monitor/0.15.0/serial-monitor` |
| 3 | **serial-discovery** 1.5.2 | `fcbd39ac7c612a1dd8a9a300d0534324315e5908` | `.../serial-discovery/1.5.2/serial-discovery` (**patched**) |
| 4 | **mdns-discovery** 1.1.0 | `435f0445a9d70f48d7bbd4910da23394e8a44bf9` | `.../mdns-discovery/1.1.0/mdns-discovery` |
| 5 | **dfu-discovery** 0.1.2 | `d8474a7eb0279e7afb30ebd0a5f5de97fbb29530` | `.../dfu-discovery/0.1.2/dfu-discovery` |
| 6 | **ctags** 5.8-arduino12 | `740e75e1dca4adaaae8e66f16fc1573220235107` | `.../ctags/5.8-arduino12/ctags` |

All five builtins required for CLI init even if not all run during **`board list`**.

#### Canonical Termux layout (production — not `~/experiments` or legacy `~/arduino-cli`)

| Purpose | Path |
|---------|------|
| Git sources | `$HOME/git/arduino-cli`, `$HOME/git/serial-monitor`, `$HOME/git/serial-discovery`, `$HOME/git/mdns-discovery`, `$HOME/git/dfu-discovery`, `$HOME/git/ctags` |
| Arduino data | `$HOME/packages/…` via **`directories.data =` absolute `$HOME`** |
| CLI config | **`$HOME/.config/arduino-cli/arduino-cli.yaml`** — **I6 owner** (below) |
| Invocation | **`arduino-cli --config-file`** with **absolute** path to that file; not cwd-relative |

#### `arduino-cli.yaml` ownership (**I6**)

**Owner:** **A10.1-I6** — create baseline, **verify**, **repair**, record hash in **Arduino manifest**.

| Rule | Requirement |
|------|-------------|
| **`directories.data`** | **Must** resolve to the **absolute Termux `$HOME`** path (e.g. `/data/data/com.termux/files/home`). **Must NOT** be `$HOME/packages` — that creates an incorrect **`packages/packages`** nest. |
| **Preserve user settings** | **Do not** blind-overwrite an existing yaml. **Merge or preserve** unrelated keys (e.g. extra **board_manager.additional_urls**) where safe. |
| **Conflict repair** | If existing **`directories.data`** violates the invariant, **report** in verify/repair output and apply a **documented safe repair policy** (user-visible; prefer minimal fix to `directories.data` + re-verify). |
| **A11** | May **read** and **consult** for project generation; may **modify** when a wizard workflow requires — **must** preserve the **`directories.data`** invariant and canonical **`$HOME/packages`** layout. **Does not** own initial native install of the file. |


#### Interactive Termux shell integration (I6 extension — PLANNED)

**Objective:** A successful I6 Arduino installation should be immediately
usable from an ordinary interactive Termux Bash session without requiring
the user to configure PATH, export variables, or source env.sh manually.

**Ownership:** A10.1-I6 owns this optional shell convenience.
It is not part of the USB runtime, A11, or the Arduino installation
verification contract.

**Canonical interactive environment:**

- `$HOME/.local/bin` is available in PATH.
- `ARDUINO_CONFIG_FILE` points to
  `$HOME/.config/arduino-cli/arduino-cli.yaml`.
- The variable name is `ARDUINO_CONFIG_FILE`, as verified in the
  pinned Arduino CLI source. Do not use `ARDUINO_CLI_CONFIG_FILE`.

**Implementation requirements:**

1. I6 provides an idempotent helper for interactive Bash configuration,
   e.g. `ensure_arduino_shell_environment(p)` in
   `scripts/serialusb/runtime_i6_arduino_provision.py`.

2. The helper manages a clearly marked block in `$HOME/.bashrc`.

3. Preserve all unrelated user content, including custom PATH entries,
   aliases, functions, and existing shell configuration.

4. On repeated installation or repair, update the managed block rather
   than append duplicates. Repeated sourcing must not accumulate
   duplicate `$HOME/.local/bin` PATH entries.

5. Use `$HOME` dynamically in the shell block rather than embedding
   a device-specific absolute home path.

6. Do not install or require `env.sh`.

7. Apply the helper on all successful `arduino_install` and
   `arduino_repair` paths, including:
   - Existing healthy installation (`already_satisfied`).
   - Manifest-backfill early return.
   - Successful fresh installation or repair.

8. Shell configuration is best-effort and nonfatal.
   A missing, unwritable, or customized `.bashrc` must not invalidate
   an otherwise healthy Arduino installation.
   Report the outcome separately from native installation success.

9. Do not incorporate `.bashrc` into:
   - `verification_errors()`
   - Arduino runtime manifest hashes
   - Arduino component verification
   - Native installation rollback criteria

10. Do not rewrite unmarked user configuration or silently remove
    user-defined environment settings. If safe management is not
    possible, leave the file unchanged and report the limitation.

11. Existing shell sessions are not automatically modified.
    The managed configuration takes effect when Bash next reads
    `.bashrc`; users may reopen Termux or explicitly source it.

**Required architectural independence:**

- I6 native provisioning must continue to work without sourcing
  `.bashrc` or `env.sh`.
- A11 continues invoking Arduino CLI with explicit executable and
  `--config-file` paths.
- The APK must not depend on interactive shell initialization.
- The existing Try arduino-cli dialog retains its explicit commands;
  shell convenience must not become a prerequisite for those commands.

**Status:** PLANNED extension to I6; not yet implemented or validated.
Does not reopen I4/I5 or change their completion status.

Illustrative implementation:
```bash
# BEGIN SerialUSBManager Arduino CLI
export ARDUINO_CONFIG_FILE="$HOME/.config/arduino-cli/arduino-cli.yaml"

case ":$PATH:" in
    *":$HOME/.local/bin:"*) ;;
    *) export PATH="$HOME/.local/bin:$PATH" ;;
esac
# END SerialUSBManager Arduino CLI
```

**Build environment:** Native **Termux aarch64** only (`GOOS=android GOARCH=arm64` for Go; **Clang** for ctags/dfu CGO). Mac = edit + SSH only — **no** cross-compile.

#### Build dependencies (app-driven — no manual Termux)

**Policy:** The user **must not** need to run ad-hoc `pkg install` in a Termux shell for Arduino. **Install Arduino tooling** in the APK runs ctl **`arduino_install`** / **`arduino_repair`**, which installs **all** required Termux packages **one at a time** (`pkg install -y <name>` per package) with **`arduino-runtimectl-op.json`** progress (`pkg_install` stages) — same visibility model as the six native binaries (git / build / install per unit).

| Source | Termux packages (install order when missing) |
|--------|-----------------------------------------------|
| **I4 overlap** (USB manager `make`) | `git`, `make`, `clang`, `curl`, `patch`, `pkg-config`, `libusb` |
| **I6-only** | `golang`, `autoconf`, `automake` |

**I4 backend ladder** still covers **termux-api** + first-time **Install Native USB Tooling** build-deps for the USB stack; **I6** re-probes before Arduino natives and fills **any** remaining gaps (e.g. fresh Termux after USB-only setup, or `golang` never installed). **No** maintainer step “open Termux and pkg install golang”.

**dfu-discovery** CGO uses **clang** + **libusb** (above). **Not** in scope: cmake/ncurses for unrelated experiments unless the runtime reference mandates them for Arduino.

**Progress UX (reference tablet, order-of-magnitude):** APK progress lines append expected duration where known — **`golang` / `autoconf` / `automake`** ~**1 min** each (`pkg_install`); **`arduino-cli`** unit ~**5 min**; each other builtin ~**1 min**; full install often **~10–15 min** when all three Go/autotools packages are missing. Hints are not SLAs; slower storage or network may exceed them.

#### APK Arduino panel (implemented 2027-01-02)

**Evidence:** [android_serialusb_i6_implementation_2027-01-02.md](../reports/android_serialusb_i6_implementation_2027-01-02.md). **§14.H** matrix rows below are **design acceptance** — not marked PASS in this document.

**Isolation from USB RUNTIME:** Arduino ctl traffic (`arduino_probe`, `arduino_install`, `arduino_repair`, `arduino-runtimectl-op.json`) is handled only in **`ArduinoUiCoordinator`**. **`RuntimeUiCoordinator`** must **not** treat Arduino op records or `arduino_*` payloads as USB `runtime_result` / `runtimectl-op.json`. A failed Arduino install must **not** set USB “install did not complete”, `longOpInFlight` on the RUNTIME panel, or other USB provision summary strings.

**Control visibility (`ArduinoControlPolicy`):**

| Control | When shown / enabled |
|---------|----------------------|
| **Install Arduino tooling** | USB ctl on disk and transport ready; install **not** healthy; **`arduino-cli` absent**; not **partial**; **hidden** after **`lastInstallFailed`** until **Update / repair** or probe recovers |
| **Arduino info** | Transport ready; and (**any** of six binaries on disk **or** `partial_installation` **or** **`lastInstallFailed`** **or** post-probe healthy **`arduino-cli`**) |
| **Update / repair** | Label matches USB (**Update / repair**); when toolchain healthy (maintenance), **partial**, **`arduino-cli` present** without healthy verify, or **`lastInstallFailed`**; **hidden** while Arduino long op in flight |
| **Try arduino-cli** | **`ArduinoControlPolicy.showTryArduinoCli`** — transport ready; probe answered; **`healthy`**; not partial; not **`lastInstallFailed`**; no Arduino long op (**implemented 2027-01-02**) |

**Removed from APK:** standalone **Verify Arduino** button — verify runs inside **`arduino_install`** / **`arduino_repair`** and **`arduino_probe`**; user inspects state via **Arduino info** (may refresh probe) or **Update / repair**.

**Arduino info dialog (not silent probe only):** **Arduino info** calls **`ArduinoUiCoordinator.requestInfo()`** → scrollable dialog (`MainActivity.showArduinoInfoDialog`, body from **`ArduinoInfoFormatter`** — same UX pattern as RUNTIME **Info** / **`RuntimeInfoFormatter`**).

| Dialog section | Source (`arduino_probe` JSON) |
|----------------|-------------------------------|
| Overall | `healthy`, `partial_installation` → verified / **incomplete** / not installed |
| Per component (six pins) | `installed.{id}.present`, `.executable`, `.version` → **installed** (version suffix), **not installed**, or **present but not executable** |
| Config | `arduino_cli_config.present`, `directories_data` |
| Manifest | `manifest_present` |
| Notes | `errors[]` (verify messages such as `missing:…`) |
| Footer | `arduino_ctl_version` |

Uses **cached** last probe when available. After **failed** install, prefers **`verify.probe`** embedded in **`arduino-runtimectl-op.json`** so partial success is visible **before** a follow-up probe completes; otherwise sets **`pendingInfoDialog`**, runs **`arduino_probe`**, then opens.

**Failed / partial install UX:** RUNTIME summary line **incomplete**; **Update / repair** shown and enabled; **Install** hidden; **Arduino info** available to see which components succeeded vs missing.

#### Try arduino-cli — interactive Termux handoff (**IMPLEMENTATION COMPLETE — local, 2027-01-02**)

**Scope:** Small **I6 APK GUI** extension only. **Does not** add ctl ops, RUN_COMMAND, shell execution, embedded terminal, **A11** work, or changes to USB IPC, **serial-discovery**, provisioning, I6 manifest, or **`arduino-cli.yaml`**. **Does not** reopen **I4** or **I5**.

**Button**

| Rule | Detail |
|------|--------|
| Label | Exactly **`Try arduino-cli`** (string resource); **unchanged** whether or not a USB serial device is connected |
| Visibility | **`ArduinoControlPolicy.showTryArduinoCli(...)`** — transport ready; **`arduino_probe` answered**; **`healthy == true`**; **`partial_installation == false`**; **`lastInstallFailed == false`**; Arduino long op **not** in flight |
| Hidden when | Tooling missing, incomplete, failed install, probe not answered, or USB ctl transport unavailable — same “verified install” bar as maintenance **Update / repair** when **`healthy`**, but **not** shown for partial/failed states (those use **Arduino info** + **Update / repair**) |
| Layout | New control in **`activity_main.xml`** ARDUINO TOOLING row (alongside **Arduino info** / **Update / repair**); visibility wired in **`MainActivity.bindArduinoPanel`** |

**Dialog (on tap)**

Scrollable **`AlertDialog`** (same pattern as **`showArduinoInfoDialog`** / **`showRuntimeInfoDialog`**): short intro that **arduino-cli** is a **command-line** tool meant for **interactive use in Termux**; **no** command is run by the APK.

**Canonical commands (always shown — exact forms)**

Use **I6 absolute paths** under Termux `$HOME`; **do not** assume **`PATH`** or **`env.sh`**.

```text
~/.local/bin/arduino-cli version
```

```text
~/.local/bin/arduino-cli \
  --config-file ~/.config/arduino-cli/arduino-cli.yaml \
  board list
```

```text
~/.local/bin/arduino-cli help
```

(Display may wrap for readability; **clipboard** copy uses the same three logical commands with clear separation — see below.)

**Context-dependent guidance (SERIAL STATUS only)**

Derive USB/serial context from **existing** manager status already held by **`RuntimeUiCoordinator.RuntimeUiState.manager`** (`ManagerStatusIndex`) and foreground USB enumeration in **`MainActivity`** — **no** second USB detector, **no** RUN_COMMAND, **no** VID/PID-only inference, **no** APK USB permission as “connected”, **no** nonempty cached **`pty_path`** without live manager row.

Classify **one** situation for the dialog body using **`ConnectSerialPolicy.isExportablePtyConnected(managerReachable, row, nowMs)`** (I5 **phase 4**: **`pty_active`**, nonempty **`pty_path`**, matching exportable **`LIST_PORTS`** **`ports[]`** entry via **`DeviceRow.portInfo`**) — **same criterion** as **Connected** label / **`showConnectedLabel`**. For multiple enumerated devices: if **any** device row is exportable-connected, use the **serial ready** message; else if enumeration is nonempty but **no** exportable PTY, use **attached not connected**; if enumeration empty, **no USB device**; if **`!managerReachable`** (or status index empty/untrusted), **manager unreachable** — show honest unknown wording (**SERIAL STATUS** UNKNOWN semantics per **`SerialStatusFormatter`**).

| Context | User-facing intent |
|---------|-------------------|
| **Exportable PTY active** (≥1 device) | USB serial path through SerialUSBManager is ready; **`board list`** may discover boards when discovery preconditions are met — **do not** claim the Arduino is already identified or that **`board list`** will succeed |
| **USB attached, not exportable serial** | Device visible (e.g. **`candidate`**, **`authorization_pending`**, **`failed`**, stale non-exportable **`pty_active`**) — warn that **device-dependent** CLI commands (especially **`board list`**) may not work until user **Connect as Serial Port** (I5) completes phase 4 |
| **No USB device attached** | No devices in current foreground enumeration — same warning for device-dependent commands |
| **Manager unreachable** | Do not invent connection state; **`version`** and **`help`** still useful |

**Dialog actions**

| Action | Behavior |
|--------|----------|
| **Copy commands** | **`ClipboardManager`** — all three commands in one clip, separated by blank lines (mirror **`MainActivity` copy JSON** pattern); toast confirmation |
| **Open Termux** | Launch **`com.termux`** via normal **`PackageManager.getLaunchIntentForPackage("com.termux")`** + **`ExternalAppLaunch.startView`** ( **`FLAG_ACTIVITY_NEW_TASK`** / **`MULTIPLE_TASK`** — same external-launch policy as F-Droid flows). **Do not** pass command text; **do not** use RUN_COMMAND; **do not** embed Termux in SerialUSBManager. User returns via Recents / app switch. Optional reuse of **`backend_setup_return_hint`**-style toast. If Termux missing or launch fails → non-crashing message (toast or dialog) |
| **Close** | Dismiss |

**Planned implementation touchpoints (smallest integration)**

| Area | Class / file |
|------|----------------|
| Policy | **`ArduinoControlPolicy.showTryArduinoCli(...)`** |
| Serial context + body | New formatter e.g. **`ArduinoTryCliFormatter`** (commands + context paragraph); inputs: **`ManagerStatusIndex`**, **`managerReachable`**, enumerated **`usb_path`** set, **`nowMs`** |
| UI host | **`MainActivity`**: button id, **`bindArduinoPanel`** visibility; **`showTryArduinoCliDialog`**; read **`runtimeUiState`** at click time (not stale Arduino-only snapshot) |
| Optional | **`ArduinoUiCoordinator`** — only if probe gating must be centralized; **not required** if **`MainActivity`** already has **`arduinoUiState`** + **`runtimeUiState`** |
| Strings | **`strings.xml`**: exact button label **Try arduino-cli**, dialog title/body templates, clipboard toast, Termux launch failure |
| Manifest | **`AndroidManifest.xml`** already declares **`<queries><package android:name="com.termux" /></queries>`** — no new permission for launch intent resolution on API 30+ |

**Ownership boundaries (must not)**

- Invoke **`arduino-cli`** from APK, Termux RUN_COMMAND, or **`RuntimeTransport`**
- Alter **`arduino_install` / `arduino_repair` / `arduino_probe`** semantics or **Arduino manifest**
- Change **I5** connect IPC, manager, or **serial-discovery** patch behavior
- Auto-run **`board list`** or open Termux with prefilled shell input

**Long-op progress:** Poll **`arduino-runtimectl-op.json`** (~2.5 s while running); **`ArduinoInstallProgressFormatter`** — `pkg_install` per Termux package, then per-component git / build / install stages; failure line from op `error` (including nested verify).

**Ctl verify semantics (post-install):** Staged install ends with verify using **`strict_manifest=false`** so manifest write-after-verify does not false-fail; **`dirty_source`** only when git HEAD ≠ pin (not merely patched working tree). Tablet recovery: install APK **`a48bf81`** (or deploy ctl/py at pin **`c3e0b44`**) → **Update / repair** USB runtime → retry Arduino.

**Touchpoints (shipped):** `ArduinoUiCoordinator`, `ArduinoControlPolicy`, `ArduinoInfoFormatter`, `ArduinoInstallProgressFormatter`, `MainActivity`, `RuntimeUiCoordinator` (Arduino record filtering), `RuntimeTransport` (`dispatchArduinoShort|Long`).

**Implemented (2027-01-02, local):**

| Component | Implementation |
|-----------|----------------|
| Policy | **`ArduinoControlPolicy.showTryArduinoCli`** |
| Context + clipboard | **`ArduinoTryCliFormatter.classify`**, **`contextMessage`**, **`clipboardCommands`** |
| UI | **`MainActivity.showTryArduinoCliDialog`**, **`button_arduino_try_cli`**, monospace **`HorizontalScrollView`** per command |
| Termux launch | **`ExternalAppLaunch.launchTermux`** → **`getLaunchIntentForPackage("com.termux")`** + **`prepareExternalLaunch`** (`FLAG_ACTIVITY_NEW_TASK`, API 21+ **`FLAG_ACTIVITY_MULTIPLE_TASK`**) |
| Tests | **`ArduinoTryCliFormatterTest`**, **`ArduinoControlPolicyTest`** (Try visibility), **`ExternalAppLaunchTest`** (`TERMUX_PACKAGE`) |
| Build | **`assembleDebug`** **SUCCESS** on implementation host (unit tests **PASS**); **not** deployed to tablet |

**Tablet validation still required:** §14.H **I6-15…I6-26** (Recents return, Termux session restore, real **board list** — **no PASS** in this document).

#### Patches (mandatory)

| Patch | Planned authoritative home | Notes |
|-------|---------------------------|--------|
| **serial-discovery** Android | `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` | Preserve `linux && !android`, `sync_android.go`, `manager_ipc_android.go`, IPC **`LIST_PORTS`**, pluggable-discovery protocol — **A9/A10 VERIFIED** behavior |
| **ctags** regex | **Move authority to `android_usb_serial/patches/`** (planned path TBD in I6, e.g. `patches/ctags-5.8-arduino12-android.patch`) | Deprecate **`codeblocks-macos/android/patches/ctag_regex_test.patch`** as authoritative; plugin may **ship read-only copy** for wizard manifest SHA only; **apply** from sister repo in I6; **`autoheader && autoconf`** after `configure.ac` patch (Appendix B) |

**Planning only:** no physical patch move in this task; update **§15** and **A11** references when I6 lands.

#### Installation operations (illustrative namespace — separate from USB ctl)

Follow I1–I3 patterns: fixed op ids, trusted RUN_COMMAND entry (extend bootstrap or sibling **`arduino-runtimectl`** script — **design in I6**), user consent, **`arduino-runtimectl-op.json`** or separate op record, duplicate-op guard, **sequential Termux `pkg` installs** (§ build dependencies), pinned git, staged build/install per component, backup/rollback, structured errors, **no mandatory `env.sh`**. **All** steps dispatchable from the APK only.

Candidate ops: **`arduino_probe`**, **`arduino_verify`**, **`arduino_install`**, **`arduino_repair`** (names illustrative).

**Separate manifest:** e.g. `~/.config/android_usb_serial/arduino-runtime-manifest.json` — **do not** merge with USB `runtime-manifest.json`.

#### I6 installation acceptance (design)

- Six binaries present at destinations; pins match table above; patches applied; hashes recorded; five builtins discovered; **`arduino-cli config`** / init succeeds with **`--config-file`**; patched discovery uses manager IPC; **`board list`** works when **I5** PTY path available.

**Later integration (not I6 install acceptance):** platform install, FQBN, monitor PTY I/O, compile, upload, BOSSA — **NOT ESTABLISHED** in I6.

#### Code::Blocks consumer interface (planned)

Intents or documented actions for: Arduino tooling **status**, user-authorized **install/repair** (includes Termux build packages + six binaries). Wizard **must not** use **`RUN_COMMAND`**, **`pkg install`**, or native Arduino **git/build** itself — **SerialUSBManager I6** owns the full chain from the app. Security: validate caller/package, correlate `request_id`, explicit consent — **no** assumed safe exported service without contract (**verify in I6/V**).

Reference: [runtime reference §13](../reports/android_arduino_runtime_reference.md) A11 wizard contract — update A11 plan to **consume** I6, not duplicate builds.

---

### A10.1-V — AFTER I6 (integration validation and release)

**Not active until I6 implementation complete** (**I5 CLOSED** 2027-01-01). Default: **V after I6**.

Retains §14 **A–F** plus **G (I5)** and **H (I6)**; **no** PASS without executed reports. **Do not** rerun P1/I1/I2/I3 matrices except targeted regression.

| Area | Obligations |
|------|----------------|
| I4 regression | Descriptor viewer; RUNTIME/SERIAL STATUS; backend ladder; USB ctl transport |
| **I5** | §14.G connect matrix; permission semantics (single-port reference hardware) |
| **I6** | §14.H install/verify; pin integrity; patch SHA; config file; discovery + **`board list`** with PTY |
| Integration | A4-T; env.sh-free USB stack; A10 discovery; op-record recovery |
| Release | versionCode/versionName; signing; GitHub artifact |
| A11 handoff | Intents/API for USB + Arduino status/install; **no** wizard RUN_COMMAND |

**Fresh-device provisioning** remains a **deferred gate** (§16.8).

### Stage table

| Stage | Focus | Stop if |
|-------|--------|---------|
| **P1** | **COMPLETED** — bootstrap + transport | — |
| **P2** | **COMPLETED** — status/GUI design | — |
| **I1** | **COMPLETED** — trusted ctl bootstrap | — |
| **I2** | **COMPLETED** — status transport + op record | — |
| **I3** | **COMPLETED** — USB runtime ctl provision | Mandatory `env.sh` in install path |
| **I4** | **IMPLEMENTATION COMPLETE** — backend ladder + read-only status GUI | Reopen only on I4 regression |
| **I5** | **CLOSED** (2027-01-01) — Connect/**Disconnect** + **`connect_serial`** / **`disconnect_serial`** + **I5-G1** IPC; §14.G tablet **PASS** ([report](../reports/android_serialusb_i5_connect_2027-01-01.md)) | APK opens USB data plane or `termux-usb` |
| **I6** | **IMPLEMENTATION COMPLETE (local)** — ctl **`arduino_*`**, patches pin, **`arduino-cli.yaml`**, APK panel (§13) · **§14.H PENDING** | A11 performs Arduino native build/install; claim **CLOSED** only after §14.H |
| **V** | **AFTER I6** — §14 execution, release, handoff | A4-T / A10 discovery break |

**Dependencies:** P1 → P2 → I1 → I2 → I3 → I4 → **I5 → I6 → V**.

---

## 14. Validation matrix (I5 / I6 / Stage V — execution owners)

**Owners:** **I5** (connect matrix **§G**), **I6** (Arduino install matrix **§H**), **V** (integration **§A–F** + release). I4 implementation is **complete**; cases below are **obligations**, not results. **No PASS claims** unless a validation report records them.

### A. Descriptor GUI

Unchanged raw view; copy JSON still works.

### B. Manager status

Empty bus; candidate; authorization_pending; bridge_starting; pty_active; unplug/replug; manager down; stale — fixtures + CPX where marked (single device on reference tablet).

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

A4-T `serialusb-list` (10 s unchanged); A8 manager/bridge **without** `source env.sh`; A10 `board list` with **`--config-file`** (**I6** `arduino-cli.yaml`).

### F. env.sh-free

Start manager from bare shell; bridge provision; discovery — **no** `env.sh` on path.

### G. I5 — Interactive connect (acceptance design + tablet execution)

**Success semantics:** Phases **1–4** (§13 I5 — connect request accepted → USB authorization → bridge registered → **exportable** `pty_active`). A provision ctl/IPC **`ok`** proves only phase **1** (request accepted). **“Connected”** in GUI is valid only at phase **4** for the user-selected **`usb_path`** (`state == pty_active`, nonempty `pty_path`, exportable **`LIST_PORTS`** `ports[]` entry). No APK-side connection state machine; use **`registration_id`** / bridge registry semantics from manager JSON.

**Execution record:** [android_serialusb_i5_connect_2027-01-01.md](../reports/android_serialusb_i5_connect_2027-01-01.md) · [screenshot](../reports/assets/android_serialusb_i5_tablet_bidirectional_2027-01-01.png) (CPX **`239A:8018`**, **`/dev/pts/2`**, post-reconnect bidirectional Termux traffic). **Partial PASS** — not a full §G sign-off.

**Reference hardware:** Lenovo TB336FU has **one USB port**; hub/multi-device acceptance cases are **not** in the A10.1 matrix (GUI still correlates by **`usb_path`** when more than one device is present).

| ID | Scenario | Result (2027-01-01 tablet) |
|----|----------|----------------------------|
| I5-1 | `candidate` → **Connect** arms provision for selected `usb_path` only (**I5-G1**) | **PASS** |
| I5-1b | ctl/IPC **`ok`** after Connect → UI **not** “Connected” until phase 4 | **PASS** |
| I5-2 | Permission granted → exportable **`pty_active`** + real `pty_path` + `LIST_PORTS` port for same `usb_path` | **PASS** |
| I5-3 | `authorization_denied` — show manager error; no fake PTY | **PASS** (cancel-only USB UI — 2027-01-01) |
| I5-4 | Permission dialog cancelled / no bridge registration | **PASS** (same session — 2027-01-01) |
| I5-5 | Duplicate **Connect** while pending — rejected or no-op | **CLOSED** (Connect hidden once **Connecting…** shown — 2027-01-01) |
| I5-7 | Unplug during authorization | **PASS** (honest **failed**, not authorized, no PTY — 2027-01-01) |
| I5-8 | Unplug after PTY active — PTY cleared in UI; manager survives disconnect→unplug | **PASS** (2027-01-01) |
| I5-9 | Manager unavailable — honest stopped; **Start manager**; USB attach auto-start | **PASS** (2027-01-01) |
| I5-10 | GUI restart during provision — status recovery after mid-auth interrupt | **PASS** (2027-01-01) |
| I5-11 | **`serialusb-list`** / USB discovery path (no I5 regression); **`board list`** → **I6** | **PASS** (2027-01-01) |
| I5-12 | A4-T metadata transport unchanged | **PASS** (2027-01-01) |
| I5-13 | **`disconnect_serial`** → **Disconnecting…** → `candidate`; **Connect** again → **`pty_active`** without second Termux grant when authorization retained | **PASS** |
| I5-14 | Bidirectional PTY (host write + device/firmware read) on manager `pty_path` | **PASS** (informal — screenshot) |

### H. I6 — Arduino toolchain (acceptance design — not executed)

| ID | Scenario |
|----|----------|
| I6-1 | **`arduino_probe`** — six components + pins + manifest |
| I6-2 | Fresh **`arduino_install`** on pinned commits (Termux native build) |
| I6-3 | **`arduino_verify`** — hashes, patch SHA, builtin paths |
| I6-4 | **`arduino_repair`** idempotent; no silent overwrite without policy |
| I6-5 | **`arduino-cli.yaml`** — `directories.data` = absolute `$HOME`; not `$HOME/packages`; repair preserves extra URLs where possible |
| I6-6 | **`arduino-cli --config-file … board list`** with I5 PTY (when device present) |
| I6-7 | Patched **serial-discovery** uses **`LIST_PORTS`** (manager IPC) |
| I6-8 | USB runtime valid **without** Arduino installed |
| I6-9 | Duplicate long op rejected |
| I6-10 | Wizard Intent **verify_only** / install offer (contract smoke — **V**) |
| I6-11 | **Arduino info** after **partial** or **failed** install — dialog lists each of six components **installed** vs **not installed** (and non-executable if applicable); overall **incomplete** when `partial_installation` |
| I6-12 | Failed **`arduino_install`** does **not** alter USB RUNTIME provision banner / `longOpInFlight` (Arduino op record isolation) |
| I6-13 | After failed install — **Update / repair** visible; **Install Arduino tooling** hidden; status **incomplete** |
| I6-14 | APK has **no** Verify Arduino button; **`arduino_verify`** remains ctl-only / internal to install-repair |
| I6-15 | **Try arduino-cli** visible when **`arduino_probe`** reports **healthy** verified toolchain; hidden when partial / failed / not installed |
| I6-16 | Dialog always shows all three canonical commands (version, **`board list`** with **`--config-file`**, help) with I6 paths |
| I6-17 | **Copy commands** → clipboard text with clear separation; paste in Termux yields three runnable commands |
| I6-18 | No USB attached — warning that device-dependent commands may not work; **version** / **help** still encouraged |
| I6-19 | USB **`candidate`** (or attached non-exportable state) — **not** described as serial-connected |
| I6-20 | Exportable PTY (I5 phase 4) — serial-ready guidance; **no** claim of board recognition |
| I6-21 | Manager unreachable — no invented PTY/connection; unknown/unreachable wording |
| I6-22 | **Open Termux** brings **`com.termux`** to foreground normal terminal UI |
| I6-23 | **No** automatic command execution from APK or RUN_COMMAND |
| I6-24 | App switching / Recents returns to SerialUSBManager without requiring split-screen |
| I6-25 | Termux not installed or launch intent missing — graceful error |
| I6-26 | **Regression:** USB provisioning, Arduino install/repair, I5 connect, and ctl transport unchanged |
| I6-27 | Fresh successful Arduino install creates or updates the managed `.bashrc` block; new interactive Bash session resolves `arduino-cli` and canonical configuration without manually sourcing `env.sh` |
| I6-28 | Repeated `arduino_install` / `arduino_repair`, including `already_satisfied` and manifest-backfill paths, produces no duplicate managed blocks or PATH entries |
| I6-29 | Existing unrelated `.bashrc` content and user customizations are preserved |
| I6-30 | Missing/unwritable/unsafe-to-modify `.bashrc` does not fail an otherwise successful Arduino installation; shell setup outcome is reported separately |
| I6-31 | Arduino native verification and A11 explicit `--config-file` invocation work without sourcing `.bashrc` or `env.sh` |
| I6-32 | Interactive `arduino-cli version` and `arduino-cli board list` use the intended canonical configuration; builtin tool discovery works when its other prerequisites are satisfied |

**No PASS claims in this document.**

---

## 15. Patch ownership (cross-milestone)

| Patch | Owner | Location |
|-------|-------|----------|
| USB native build/install | **A10.1 I3** | `scripts/serialusb/` + ctl |
| serial-discovery Android | **A10.1 I6** | Authoritative: `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` — A11 **consumes** SHA via manifest; **does not apply** in wizard |
| ctags regex | **A10.1 I6** (planned) | **Move authority** from `codeblocks-macos/android/patches/ctag_regex_test.patch` to `android_usb_serial/patches/` — plugin may retain **read-only** copy for packaging; **I6 applies** at install time |

**Historical note:** [runtime reference](../reports/android_arduino_runtime_reference.md) Appendix B and M1 records reference the Code::Blocks copy — **superseded for automation** by I6 ownership above; archive evidence unchanged.

---

## 16. Open uncertainties

1. ~~RUN_COMMAND bootstrap~~ — **resolved P1:** B1 = `cat` + `exec`; B2 = fixed path; **not** `bash -s`.
2. Broadcast payload size vs chunked delivery.
3. Optional `cancel` op safe points during long `install`.
4. Code::Blocks **Intent** to APK for `ENSURE_RUNTIME` (A11 P) — **verify during V**.
5. Signing keystore for release APK — **V deliverable**.
6. **`query` / B1 query asset** still uses `bash -s` for small `p1-query-op.sh` — revisit if stdin policy tightens.
7. ~~**B1 bootstrap must stage Python ctl bundle**~~ — **resolved 2027-01-01** (`syncI1Assets`).

**Resolved (I4 close-out):** **`env.sh`** not mandatory; **RUN_COMMAND** package-scoped; **I4** GUI complete; **no I4** user connect / **no GUI `termux-usb`**; product paths under **`~/.local/lib/serialusb/`**; **probe → chained `status`** for SERIAL STATUS; periodic background ctl **removed**.

**Resolved (I6 planning):** **`arduino-cli.yaml` baseline owned by I6**; **A11** may read/consult/modify with **`directories.data`** invariant; Arduino native install owned by **I6**, not **A11**.

**Resolved (I6 APK GUI, 2027-01-02):** Arduino **Info** dialog with per-component install state; **Update / repair** after failure; USB/Arduino ctl UI isolation; no APK **Verify** button; app-driven sequential Termux **`pkg`**; install progress + time hints; post-install verify **`strict_manifest=false`** policy documented §13 I6.

**Implemented locally (I6 GUI, 2027-01-02):** **Try arduino-cli** Termux handoff — §13; **§14.H I6-15…I6-26** execution on tablet **still pending**.

**Fresh-device validation (deferred gate — Stage V):**

8. **pkg-config RUN_COMMAND stall (2027-01-01 observation):** On a fresh Termux, `apt install -y pkg-config` invoked via RUN_COMMAND remained active ~15 minutes. During investigation, `dpkg` was configuring OpenSSL and blocked in **anon-pipe-read** (stdin anonymous pipe; stdout/stderr on `/dev/pts/2`). Install was terminated gracefully; `dpkg --configure -a` recovered; `dpkg --audit` reported no incomplete packages; interactive `pkg install pkg-config` succeeded (`pkg-config --version` → 0.29.2). **Root cause not established** — do **not** attribute solely to OpenSSL. **Decision:** reproduce on another tablet at next fresh install; **do not** uninstall pkg-config or reset Termux on the reference tablet now; **do not** redesign the package installer in I4; **not** an I4 completion blocker.

**Optional UX (not I4 outstanding work):**

9. **Automatic `status` on every foreground USB attach/detach** — refinement beyond enumeration + probe/status/Refresh; may be implemented later without reopening I4.

**I5 implementation gate:**

11. **I5-G1 — device-specific provision:** Today **`LIST_PORTS provision:true`** provisions **all** eligible candidates (`provision.c` **`process_batch`**). I5 requires **single-`usb_path`** connect — plan IPC/ctl extension in §13 I5; **do not assume** current IPC is sufficient without **`usb_path` filter** or new method.

**I6 planning:**

12. **Arduino ctl entry point** — extend `serialusb-runtimectl` vs sibling script vs nested subcommand (**decide in I6**).
13. **Go / autoconf package** enumeration from M1 logs — finalize before I6 implementation.

**I6 GUI (Try arduino-cli — implemented locally, 2027-01-02):**

14. **Termux MAIN launch semantics** — implementation uses **`ExternalAppLaunch.launchTermux`** (`NEW_TASK` + `MULTIPLE_TASK` via **`prepareExternalLaunch`**); which Termux session appears on resume — **verify in §14.H I6-22** on tablet.
15. **Multi-device wording** — when more than one USB device is enumerated, dialog uses “any exportable PTY” rule above; reference tablet is single-port — hub cases **not** matrix-blocking for I6-15…26.

---

## 17. Stop conditions

- ~~P1 bootstrap/transport gate fails without approved B2.~~ (**Passed 2026-12-31.**)
- A4-T protocol or action strings changed without V regression plan.
- APK invokes **`termux-usb`**, opens USB data plane, or connects to **`manager.sock`** directly.
- Uncontrolled provisioning (GUI bypasses fixed ctl op / validation).
- **A11** (or any non-APK component) runs **`make`** / **`git clone`** for **USB** or **Arduino** natives in Termux — must use SerialUSBManager published interface.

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
- **Revised:** 2027-01-01 — **I4 IMPLEMENTATION COMPLETE** close-out; pkg-config stall deferred §16.
- **Revised:** 2027-01-01 — **I5** (interactive Connect + I5-G1 IPC gate) and **I6** (optional Arduino toolchain per runtime reference); **V after I6**; ownership split §1.1; §14.G/H; patch ownership §15; A11 consumes I6.
- **Revised:** 2027-01-01 — Consistency pass: **I6 owns `arduino-cli.yaml`**; **A11** consult/modify rights; **`directories.data`** invariant; §4 sequence **I5→I6→V**; §3.3 / §5.2 / §5.4 / §10 A11-native-build refs corrected; **dfu-discovery** pin full SHA; **I5** exportable PTY success criteria; document-control only.
- **Revised:** 2027-01-01 — **I5 IMPLEMENTATION COMPLETE:** `LIST_PORTS` targeted provision, **`connect_serial`** ctl, Connect GUI; [I5 report](../reports/android_serialusb_i5_connect_2027-01-01.md); §14.G tablet validation PENDING.
- **Revised:** 2027-01-01 — **I5 §14.G partial tablet PASS:** CPX **`239A:8018`** connect → disconnect → reconnect; bidirectional **`/dev/pts/2`** ([screenshot](../reports/assets/android_serialusb_i5_tablet_bidirectional_2027-01-01.png)); matrix rows **I5-13** / **I5-14** added; remaining negative-path cases **NOT RUN**.
- **Revised:** 2027-01-01 — **I5 matrix:** drop multi-device cases (reference tablet single USB port); **I5-6** removed.
- **Revised:** 2027-01-01 — Reference pin **`963ff32`** (`963ff32ac8530f56af634889395a08f95348a236`): I5 manager reconnect/disconnect cleanup + connect-deny/retry APK fixes.
- **Revised:** 2027-01-01 — Reference pin **`d085c30`** (`d085c3044221d6051c691ee6ad3ffbce4fd4fde6`): pin JSON aligned to tree containing reconnect/disconnect fixes.
- **Revised:** 2027-01-01 — Reference pin **`9c41f0a`** (`9c41f0a597ba9f95764a49e6712e0bb7ca8e6d36`): status update upon reconnection (I5-8).
- **Revised:** 2027-01-01 — **`android_usb_serial` build tree** **`b7766f6`** (`b7766f6e7baee0d9e6ddd2dafffef184c5794940`): pin register (`runtime_source_pin.json` → **`9c41f0a`**).
- **Revised:** 2027-01-01 — Reference pin **`f176ce2`** (`f176ce2d529307811fccdb81bff081eccbf5c570`): connect vs status burst contention fixes.
- **Revised:** 2027-01-01 — **`android_usb_serial` build tree** **`38e0afa`** (`38e0afa8ee7990e2bbe1155b38a35a96395d8423`): register pin (`runtime_source_pin.json` → **`f176ce2`**).
- **Revised:** 2027-01-01 — Reference pin **`2d8aad1`** (`2d8aad13dd6295b0257dae47ed5995102b7d35cb`): avoid burst; replug Connect + Stage-1 drain throttle.
- **Revised:** 2027-01-01 — Reference pin **`0971776`** (`09717766ca15d291d643278055ed05989f46664f`): stabilize manager-down / stale-socket UI (no probe↔status loop).
- **Revised:** 2027-01-01 — **`android_usb_serial` build tree** **`49d47e3`** (`49d47e38a361d4158562225afab9d4dc20daefcc`): register pin (`runtime_source_pin.json` → **`0971776`**).
- **Revised:** 2027-01-01 — **I5 §14.G:** **I5-3** / **I5-4 PASS** on tablet (Termux USB cancel-only; no separate Deny).
- **Revised:** 2027-01-01 — **I5 §14.G:** **I5-5 CLOSED** (no duplicate Connect tap); **I5-7 PASS** (unplug mid-auth).
- **Revised:** 2027-01-01 — **I5 §14.G:** **I5-8 PASS** on tablet (replug `candidate` / disconnected UX; manager alive after disconnect→unplug; pin **`0971776`**).
- **Revised:** 2027-01-01 — **I5 §14.G:** **I5-9 PASS** (manager down UX + USB auto-start); **I5-10 PASS** (force-stop during Termux USB dialog → relaunch → **`/dev/pts/0`**).
- **Revised:** 2027-01-01 — Reference pin **`a1a9658`** (`a1a965874939700bd398a15b31baccdf63979bbb`): manager USB auto-start.
- **Revised:** 2027-01-01 — **`android_usb_serial` build tree** **`296f737`** (`296f737680471c96cd69c18c035eac1737c40353`): register pin (`runtime_source_pin.json` → **`a1a9658`**).
- **Revised:** 2027-01-02 — Pin **`commit`** **`e20622b`**; APK register **`eb5c9b1`** (*pin json update*).
- **Revised:** 2027-01-02 — Pin **`commit`** **`9afd7a0`** (*provisioning bug*: I6 bootstrap bundle + lazy ctl import).
- **Revised:** 2027-01-02 — **APK build tree** **`e8e3e40`** (*pinned*); pin **`commit`** remains **`9afd7a0`**.
- **Revised:** 2027-01-02 — Pin **`commit`** **`dfd42fb`** (*stop manager* ctl + APK UI); **APK build tree** **`dfd42fb`** (*pinned*).
- **Revised:** 2027-01-02 — **APK build tree** **`8e01ba5`** (*pinned*); pin **`commit`** remains **`dfd42fb`**.
- **Revised:** 2027-01-02 — **I6 § build dependencies:** Arduino **`pkg`** + natives **app-only** (one-by-one progress); no manual Termux installs.
- **Revised:** 2027-01-02 — Pin **`commit`** **`b31891f`** (*I6 app `pkg` provisioning*); **APK build tree** **`b31891f`** (*pinned*).
- **Revised:** 2027-01-02 — **APK build tree** **`7568b0e`** (*pinned*); pin **`commit`** was **`b31891f`**.
- **Revised:** 2027-01-02 — Pin **`commit`** **`ed881b9`** (`ed881b985964575d3b38f44615836e8d6fd1c677`, *verification debugging*); `runtime_source_pin.json` + APK assets.
- **Revised:** 2027-01-02 — **APK build tree** **`32cca66`** (`32cca6612aae86b15c9ebc7081e4ab670624a63a`, *pin registration*); pin **`commit`** remains **`ed881b9`**.
- **Revised:** 2027-01-02 — **Try arduino-cli** (§13 I6): Termux handoff dialog, control policy, SERIAL STATUS context, §14.H **I6-15…I6-26** — **PLANNED**, not implemented; I6 remains **IMPLEMENTATION COMPLETE (local)** · §14.H pending.
- **Revised:** 2027-01-02 — **Try arduino-cli** **implemented** in APK (`ArduinoTryCliFormatter`, `showTryArduinoCli`, `ExternalAppLaunch.launchTermux`); local unit tests + **`assembleDebug`** OK; §14.H **not PASS**.
- **Revised:** 2027-01-02 — Pin **`commit`** **`a12c001`** (`a12c001317bb20c38f30d83ed3231169065881e4`, *try arduino-cli button*); `runtime_source_pin.json` + APK assets.
- **Revised:** 2027-01-02 — **APK build tree** **`8dceac6`** (`8dceac661343b39c95c83d2b82ab5f55c2fabd63`, *pin registry*); pin **`commit`** was **`a12c001`**.
- **Revised:** 2027-01-02 — Pin **`commit`** **`c3e0b44`** (`c3e0b444bc34c944591a05dbf4e2052b5360745d`, *manifest writing*); `runtime_source_pin.json` + APK assets.
- **Revised:** 2027-01-02 — **APK build tree** **`a48bf81`** (`a48bf812f38e2c785ae55cffc98d897b81fc2bcf`, *update pin registry*); pin **`commit`** remains **`c3e0b44`**.
- **Revised:** 2027-01-02 — **I6 APK Arduino panel** spec (§13): **Info** dialog / `ArduinoInfoFormatter`, control policy, failed-install UX, USB isolation, §14.H **I6-11…I6-14**; status **I6 IMPLEMENTATION COMPLETE (local)** · §14.H pending; [I6 report](../reports/android_serialusb_i6_implementation_2027-01-02.md).
- **Revised:** 2027-01-01 — **I5 §14.G:** **I5-12 PASS** (A4-T **Copy JSON** / DEVICE metadata on CPX).
- **Revised:** 2027-01-01 — **I5 §14.G COMPLETE:** **I5-11 PASS** (`serialusb-list`; first-run timeout, reruns OK).
- **Revised:** 2027-01-01 — **A10.1-I5 CLOSED** (§14.G tablet PASS; **`board list`** deferred to **I6** after Termux reinstall).
- **Companion:** [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) (A11).
- **Revised:** 2027-01-02 — **I6 interactive Termux shell policy:**
  optional managed `.bashrc` block; correct `ARDUINO_CONFIG_FILE`
  variable; idempotent PATH configuration; preserve user settings;
  best-effort/nonfatal integration across all successful install/repair
  paths, including early returns. Native verification, manifests,
  APK operations, and A11 remain independent of shell initialization.
  §14.H I6-27…I6-32 added; implementation pending.