# A10.1-I4: SerialUSBManager GUI enrichment and runtime controls (2026-12-31)

Bounded APK/UI work on **`android_usb_serial`** / `SerialUSBManager`. Native manager/bridge sources, `serialusb-runtimectl` provisioning logic, and A4-T receivers were **not** modified in this pass.

**Plan:** [versioning_plan_v5_0A10.1.md](../plans/versioning_plan_v5_0A10.1.md) §4 (P2) · **I2:** [android_serialusb_i2_status_transport_2026-12-31.md](android_serialusb_i2_status_transport_2026-12-31.md) · **I3:** [android_serialusb_i3_runtime_provisioning_2026-12-31.md](android_serialusb_i3_runtime_provisioning_2026-12-31.md).

## 1. Files changed

### Modified (`SerialUSBManager/`)

| Path | Role |
|------|------|
| `app/src/main/java/com/tb/serialusbmanager/MainActivity.java` | Preserved DEVICE blocks; per-device SERIAL STATUS; RUNTIME panel; USB attach/detach refresh; first-launch install offer; Install/Repair confirmations |
| `app/src/main/res/layout/activity_main.xml` | RUNTIME section + control buttons above scrollable device list |
| `app/src/main/res/values/strings.xml` | SECTION labels, permission/PTY/runtime strings, confirmation copy |
| `app/src/main/java/com/tb/serialusbmanager/runtime/RuntimeTransport.java` | Allow `start_manager` short ctl dispatch |
| `app/src/main/java/com/tb/serialusbmanager/runtime/RuntimeTermuxResponseReceiver.java` | Notify `RuntimeUiNotifier` after `RuntimeLastState` update |

### Added

| Path | Role |
|------|------|
| `runtime/RuntimeUiNotifier.java` | Main-thread listener for transport snapshot updates |
| `ui/RuntimeUiCoordinator.java` | Probe/status/op-record scheduling, 20s periodic refresh, first-launch deferral |
| `ui/RuntimeControlPolicy.java` | Install vs transport vs Start Manager button policy |
| `ui/RuntimeProbeModel.java` | Parse I3 `result.availability` from probe |
| `ui/ManagerStatusIndex.java` | Parse I2 `status` bundle (PING + GET_STATUS + LIST_PORTS `provision:false`) by `usb_path` |
| `ui/SerialStatusFormatter.java` | P2 labels, 45s stale PTY suppression |
| `app/src/test/java/com/tb/serialusbmanager/ui/*Test.java` | Policy, formatter, status-index fixtures |

### Unchanged (boundary)

`UsbMetadataCollector.java`, `SerialUsbListRequestReceiver`, manager/bridge trees, `scripts/serialusb/*` (except pre-existing I3 on remote), `CdcAcmClassifier` (still **not** referenced from main source).

## 2. UI structure

```
Toolbar
[Refresh] [Copy JSON]

RUNTIME
  Installation / manager reachability / active·pending counts
  Provisioning line (from runtimectl-op.json)
  Transport error (when applicable)
  [Verify] [Install] [Repair] [Start Manager]
  (manager status: Refresh, USB events, ~20 s polling — no Status button)

(scroll) Per USB device:
  DEVICE — path, class, interfaces, endpoints (existing collector output)
  SERIAL STATUS — manager state, APK permission, Termux auth line, PTY, registration, bridge, updated_at (+ stale), last_error
```

Copy JSON still serializes **`UsbMetadataCollector`** enumeration only (no manager overlay).

## 3. Status field mapping

| UI line | Source |
|---------|--------|
| Manager classification | `GET_STATUS` → `devices[].state` for `usb_path == DeviceRecord.path` |
| PTY | `pty_path` only if `state == pty_active`, manager PING ok, row not stale (45s on `updated_at`) |
| Registration ID | `devices[].registration_id` |
| Bridge | `state` + optional `LIST_PORTS` `ports[]` match on same `usb_path` (`bridge_pid`) |
| APK permission | `UsbManager.hasPermission(device)` — independent of manager |
| Termux authorization | Derived from manager `state` (`authorization_*`, `bridge_starting`, `pty_active`) |
| Installation | Probe `availability.runtime_installation.valid` + `manifest_present` |
| Manager reachability | Probe `availability.manager_ipc.ping_ok` and/or status bundle `manager.ping.ok` |
| Active / pending | `GET_STATUS` `summary.active` / `summary.pending` |
| Provisioning progress | `operation_record` → `~/.android_usb_serial/state/runtimectl-op.json` `op` + `state` |

Correlation is **path-only** (`DeviceRecord.path` ↔ `usb_path`). VID/PID are display-only in DEVICE section.

## 4. Runtime control behavior

All ops go through existing manifest actions → `RuntimeRequestReceiver` → `RuntimeTransport.dispatch*Ctl` (fixed ctl argv: `request_id`, `op`).

| Control | Op | Short/long | Notes |
|---------|-----|------------|-------|
| Manager status (`status` op) | `status` | Short (10s watch) | Via Refresh, USB attach/detach, periodic poll — **no UI button** |
| Verify | `verify` | Short | On success, coordinator re-probes + re-status |
| Install | `install` | Long | Confirmation dialog; blocked while op `pending`/`running`/`interrupted_or_unknown` |
| Repair | `repair` | Long | Confirmation dialog; same duplicate guard |
| Start Manager | `start_manager` | Short | Shown only when install **valid** and `ping_ok` false; **Repair hidden** |

`RuntimeControlPolicy.primaryAction`: missing → Install; invalid → Repair; valid + no PING → Start Manager.

**RUN_COMMAND dispatch failure** sets install UI to **transport unavailable** (not corrupt). **Manager status failure** sets transport message “Manager unreachable” without reclassifying installation.

## 5. First-launch behavior

1. `refreshEnumeration()` runs immediately in `onCreate`.
2. `onResume`: probe, `operation_record`, optional periodic status (20s).
3. After ~2.5s, if probe answered and install missing (`!valid && !manifest_present`), offer Install / **Later** (`setup_deferred` pref suppresses repeat).
4. Valid install does not re-show the offer.
5. USB descriptor view is never blocked.

## 6. Recovery and stale-state handling

- **Resume:** `queryOperationRecord()` + probe + status; restores `longOpInFlight` from op `state`.
- **Succeeded/failed op:** triggers follow-up probe.
- **Short ops:** `RuntimeConstants.SHORT_OP_TIMEOUT_MS` (10s) → `TIMEOUT_UNKNOWN` message; **no** short timeout on install/repair dispatch.
- **Stale PTY:** `SerialStatusFormatter.STALE_THRESHOLD_MS` = 45s; stale or non-`pty_active` → em dash.
- **USB detach:** attach/detach broadcast calls `refreshAll()` (enumeration + runtime queries).
- **Out-of-order:** `RuntimePendingRequests` + last snapshot model (single-flight UI state); coordinator does not retain per-request UUID history beyond pending set.
- Closing the activity only stops periodic refresh; native long ops continue.

## 7. Acceptance results (I4-A – I4-N)

| ID | Criterion | Result | Evidence |
|----|-----------|--------|----------|
| I4-A | Raw USB descriptor display unchanged | **PASS (code)** | Still `UsbMetadataCollector.collect()` + same interface/endpoint lines; classifier unused in main |
| I4-B | Manager classification shown | **PASS (unit)** | `ManagerStatusIndexTest` + path-keyed rows in `MainActivity.buildDeviceSection` |
| I4-C | PTY only when active and fresh | **PASS (unit)** | `SerialStatusFormatterTest` |
| I4-D | APK vs Termux permissions separated | **PASS (code)** | Distinct `serial_apk_permission` vs `serial_termux_auth` lines |
| I4-E | Valid install + stopped manager → Start, not Repair | **PASS (unit)** | `RuntimeControlPolicyTest.validInstallStoppedManagerOffersStartNotRepair` |
| I4-F | Missing/invalid → Install/Repair | **PASS (unit)** | `RuntimeControlPolicyTest.missingInstallOffersInstall` + `showRepair` only on INVALID |
| I4-G | RUN_COMMAND unavailable = transport | **PASS (unit)** | `transportUnavailableIsDistinctFromInvalid` |
| I4-H | Install/Repair need confirmation | **PASS (code)** | `confirmInstall` / `confirmRepair` AlertDialogs |
| I4-I | Duplicate long op prevented | **PASS (code)** | `dispatchLong` + toast on false; op record `longOpInFlight` |
| I4-J | GUI restart recovers op state | **PASS (code)** | `onResume` → `queryOperationRecord()`; **tablet not re-run** |
| I4-K | Unplug/replug clears stale PTY | **PASS (logic)** | Detach refresh + no row for path → no PTY; **tablet not re-run** |
| I4-L | Same VID/PID correlated by path | **PASS (code)** | `rowForPath(device.path)` only |
| I4-M | A4-T metadata preserved | **PASS (code)** | No changes to list/receiver transport; copy JSON unchanged |
| I4-N | No native binaries replaced in GUI validation | **PASS** | APK-only diff; no `manager/` / `bridge/` edits in I4 tree |

**Unit tests:** `./gradlew testDebugUnitTest` — **BUILD SUCCESSFUL** (host, 2026-12-31).

**Tablet UI validation:** **NOT PERFORMED** in this session (APK not installed to reference tablet; SSH ctl path on tablet differed from `~/.local/bin/serialusb-runtimectl`). Rebuild/install APK and exercise controls on-device before claiming tablet PASS.

## 8. Remaining A10.1-V work

- Migrate `TermuxRunCommandTransport.RECEIVER_SCRIPT_PATH` from experiments path to canonical `serialusb-receiver`.
- APK versioning/signing productization per plan §6.
- End-to-end GUI matrix on reference tablet post-APK deploy (probe/status/install/repair/start_manager with Termux RUN_COMMAND).

## 9. Native runtime integrity

No changes under `manager/`, `bridge/`, or ctl Python provisioners in the I4 working tree. Validation was limited to SerialUSBManager sources and JVM unit tests.

---

## 10. I4 close-out appendix (2027-01-01 — documentation only)

**Project decision:** **A10.1-I4 is IMPLEMENTATION COMPLETE.** Next stage: **A10.1-V**. This appendix does **not** claim §14 matrix PASS on tablet or fresh device.

### Supersedes / clarifies §1–§9 above (historical 2026-12-31 snapshot)

| Topic | 2026-12-31 report | 2027-01-01 close-out |
|--------|-------------------|---------------------|
| RUNTIME **Verify** button | Listed | **Info** dialog (`requestRuntimeInfo`, `RuntimeInfoFormatter`); **Update / repair** when pin ≠ `git_head` |
| Periodic ctl | ~20 s while resumed | **Removed**; one-shot **probe** on resume + chained **`status`**; manual **Refresh** |
| Receiver path §8 | Migrate from experiments | **Done** — `I1Constants.SERIALUSB_RECEIVER_PATH` → `~/.local/lib/serialusb/serialusb-receiver` |
| Backend ladder | Not in Dec 31 report scope | **Implemented** — §4.12 gates (`TermuxApiPackageGate`, `TermuxBuildDepsGate`, `RuntimeCtlPresenceGate`, `UsbMetadataTransportGate`) |
| GUI **`LIST_PORTS provision:true`** | Not applicable | **Explicitly out of scope** — not an I4 open item; manager/discovery owns provision |
| USB attach/detach | `refreshAll()` in §6 | Enumeration required; manager status via **probe/status/Refresh**; per-event auto-**status** = **optional** UX only (plan §16) |

### Implemented scope confirmed (see [A10.1 plan §13](../plans/versioning_plan_v5_0A10.1.md#13-implementation-stages))

Sections **A–D** (backend ladder, native runtime integration, GUI, transport) match implementation in `android_usb_serial/SerialUSBManager` as referenced by the authoritative plan. **No discrepancy** found vs close-out checklist beyond the UI label / polling deltas in the table above.

### Deferred to Stage V

- Formal §14 execution and PASS records.
- APK signing / release metadata.
- Fresh-second-tablet install (including optional reproduction of **pkg-config** RUN_COMMAND stall — plan §16; root cause **not** proven).
- A11 handoff Intent verification.

### Not performed in this close-out

No APK build, tablet SSH/adb, commits, or source edits in the 2027-01-01 close-out task.

---

**Stop (original 2026-12-31):** I4 implementation + targeted unit validation; authoritative plan updated 2027-01-01 for milestone close-out.

## 11. Planning follow-on (2027-01-01 — plan only)

**I4** remains **IMPLEMENTATION COMPLETE**. Next milestones per [versioning_plan_v5_0A10.1.md](../plans/versioning_plan_v5_0A10.1.md): **I5** (Connect / device-specific provision — **I5-G1** IPC gate), **I6** (optional Arduino toolchain per [android_arduino_runtime_reference.md](android_arduino_runtime_reference.md)), **V** after I6. No implementation in this report update.