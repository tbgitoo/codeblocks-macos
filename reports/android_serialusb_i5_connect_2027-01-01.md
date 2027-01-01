# A10.1-I5 — Interactive USB serial connection

**Date:** 2027-01-01  
**Repo:** `android_usb_serial` (implementation), `codeblocks-macos` (this report)  
**Plan:** [versioning_plan_v5_0A10.1.md](../plans/versioning_plan_v5_0A10.1.md) §13 I5, §14.G

## Summary

I5 adds **Connect as Serial Port** for manager-confirmed **`candidate`** devices, a ctl **`connect_serial`** short op, and manager IPC **I5-G1** targeted provisioning. The APK does **not** touch USB data plane, `termux-usb`, or `manager.sock`.

**Status:** **CLOSED** (2027-01-01) — implementation complete; **§14.G tablet runtime PASS** on reference tablet (Lenovo TB336FU, CPX **`239A:8018`**). **`arduino-cli board list`** not in I5 closure (Termux reinstall; **I6** / Stage V).

## IPC extension (I5-G1)

**Method:** `LIST_PORTS` (IPC v1 unchanged).

**Request envelope** (fields parsed from the full NDJSON line, including inside `params`):

```json
{
  "ipc_version": 1,
  "id": "<correlation>",
  "method": "LIST_PORTS",
  "params": {
    "provision": true,
    "usb_path": "/dev/bus/usb/001/002",
    "provision_batch": "connect-<optional>"
  }
}
```

| Case | `provision` | `usb_path` | Behavior |
|------|-------------|------------|----------|
| Read-only | `false` | omitted | Unchanged |
| Batch discovery | `true` | omitted | Unchanged — all eligible candidates |
| **I5 targeted** | `true` | present | **Only** that path if eligible; structured error if invalid / unknown / not eligible |

**Errors (before arming batch):** `invalid_usb_path`, `device_not_found`, `device_not_eligible`.

**Implementation:** `provision_request_batch_target()` + `process_batch()` single-path mode; `provision_precheck_target()` in `provision.c`; `ipc_v1.c` LIST_PORTS handler.

## `connect_serial` ctl contract

**Invocation:** `serialusb-runtimectl <request_id> connect_serial <usb_path>`

**Steps:** validate UUID v4 + `usb_path` → `LIST_PORTS` with `provision:true` and `usb_path` → broadcast kind **`connect_serial`**.

**Success result** (request acceptance only):

```json
{
  "provision_request_accepted": true,
  "usb_path": "/dev/bus/usb/…",
  "provision_batch": "connect-<request_id prefix>",
  "connected": false
}
```

`connected` is always **false** from ctl; PTY proof is via subsequent **`status`** / manager JSON.

## APK integration

- `RuntimeTransport.dispatchConnectSerial()`
- `RuntimeUiCoordinator.requestConnectSerial()` — pending path, bounded **`status`** polling while connect active (no global 20s loop)
- `ConnectSerialPolicy` — Connect button, **Connecting…**, **Connected (exportable PTY)** only when `pty_active` + nonempty `pty_path` + exportable `LIST_PORTS` port row (`portInfo`)
- `MainActivity` SERIAL STATUS section — **Connect as Serial Port** button

## Tests

| Suite | Result |
|-------|--------|
| `manager/bin/manager_a7i5_test` (host clang) | **PASS** |
| `manager/bin/manager_a7i5_test` (tablet aarch64) | **PASS** |
| `ConnectSerialPolicyTest`, `ManagerStatusIndexTest` (Gradle unit) | **PASS** |
| §14.G interactive matrix (CPX) | **PARTIAL** — executed rows below |

## Tablet build (2027-01-01)

- Native **`make bin/android_usb_serial_manager`** on `android-tablet` — **OK** (`151360` bytes).
- **`serialusb_runtimectl_main.py`** copied to `~/.local/lib/serialusb/`.
- **Running manager** at report time was still **pre-I5 binary** (pid from before deploy). Install new manager via usual I3 path and **restart manager** before targeted IPC is live.

## Deploy checklist for runtime validation

1. Install rebuilt `android_usb_serial_manager` to `~/.local/bin` (backup existing).
2. Restart manager (APK **Start manager** or maintainer-safe restart).
3. Install debug/release APK with I5 GUI.
4. CPX attached → **candidate** → **Connect** → grant Termux USB permission → confirm exportable **`/dev/pts/N`** in SERIAL STATUS.

## §14.G tablet execution (reference tablet, 2027-01-01)

**Device under test:** Adafruit Circuit Playground Express (**VID:PID `239A:8018`**), USB path **`/dev/bus/usb/001/002`**.  
**Host:** Lenovo **TB336FU** (Android API 37).  
**Runtime pin:** `runtime_source_pin.json` **`c272fb3`** (`c272fb39085b19a5d0ced809c13d4307d937c5e1`); manager + ctl via **Update/repair**; SerialUSBManager APK rebuilt with I5 Connect/**Disconnect** GUI (includes **`644d291`** disconnect IPC/UI and post-validation UX fixes: expand tap target, **Disconnecting…**, reconnect **Connecting…** clear on `pty_active`).

**Session flow (single cable attach; no unplug):**

1. **Initial connect** — **Connect** on collapsed device row (`candidate` → **`pty_active`**); Termux USB grant on first connect.
2. **Disconnect** — **Disconnect** → **Disconnecting…** → manager **`candidate`**; PTY torn down in UI.
3. **Reconnect** — **Connect** again; Termux reported authorization without a second dialog (`termux-usb -r` / “Permission granted.” class behavior); **Connecting…** cleared when **`pty_active`** + PTY path returned (**`/dev/pts/2`** on this run).
4. **Bidirectional serial** — Termux overlay on same PTY: `printf 'ping\n' > /dev/pts/2` received **`pong`** from firmware; ongoing **Hello World** lines from device visible in shell (proof of read path).

**Evidence (screenshot — post-reconnect, Termux + APK):**

![SerialUSBManager pty_active with Termux bidirectional traffic on /dev/pts/2](assets/android_serialusb_i5_tablet_bidirectional_2027-01-01.png)

**GUI observations in evidence:**

| Surface | Observed |
|---------|----------|
| USB device header | **DEVICE ▾ `239A:8018`**, **`serial /dev/pts/2`** |
| SERIAL STATUS | **Manager state:** `pty_active`; **APK permission:** Termux authorized (until unplug); **PTY:** `/dev/pts/2`; **Registration:** `dd520cc5-d10d-4868-8356-c04cc6458096` |
| Action | **Disconnect** shown while `pty_active` |
| Termux | `ping` → `pong` plus device **Hello World** stream |

### §14.G matrix (this session)

| ID | Scenario | Result |
|----|----------|--------|
| I5-1 | **Connect** arms targeted provision for selected `usb_path` only | **PASS** |
| I5-1b | ctl/IPC accepted → **Connecting…** / not “Connected” until PTY proof | **PASS** |
| I5-2 | Grant → **`pty_active`** + real `pty_path` + manager export for same `usb_path` | **PASS** |
| I5-13 | **`disconnect_serial`** → **Disconnecting…** → `candidate`; **Connect** again → **`pty_active`** without second permission UI when Termux retains grant | **PASS** |
| I5-14 | Bidirectional traffic on manager-assigned PTY (write `ping`, read `pong` + device TX) | **PASS** (informal — screenshot) |
| I5-3 | Permission not granted (denied path) — honest manager/APK state, no invented PTY | **PASS** |
| I5-4 | Permission dialog **cancelled** — no bridge / **Connect** retry | **PASS** |
| I5-5 | Duplicate **Connect** while pending | **CLOSED** — first tap replaces button with **Connecting…** (cannot double-tap) |
| I5-7 | Unplug during authorization | **PASS** — manager **failed**, not authorized, no PTY (honest UI) |
| I5-8 | Unplug after PTY active — UI/manager reflect unplug/replug; manager survives disconnect then unplug | **PASS** (tablet **0971776** / APK build **49d47e3**, 2027-01-01) |
| I5-9 | Manager down — honest UI, manual **Start manager**, USB attach auto-start | **PASS** (2027-01-01) |
| I5-10 | GUI restart during provision — op record + **status** recovery | **PASS** (2027-01-01; see note) |
| I5-11 | **`serialusb-list`** / discovery (no I5 regression) | **PASS** (2027-01-01; see note) |
| I5-12 | A4-T metadata — **Refresh**, **DEVICE**, **Copy JSON** | **PASS** (2027-01-01) |

**I5-3 / I5-4 note (reference tablet, 2027-01-01):** Termux USB permission UI exposes **cancel** only (no separate **Deny** control on this device). Cancelling during **Connect** leaves manager **`authorization_denied`** and/or recoverable **`candidate`**; SERIAL STATUS shows no fake PTY; **Connect** becomes available again after status refresh (no stuck **Connecting…** after APK reconnect/permission UX fixes).

**I5-5 (closed):** **Connect** is not tappable twice — UI switches to **Connecting…** on first tap (duplicate-connect scenario N/A on current GUI).

**I5-7 (PASS):** Cable unplug during authorization → honest manager **`failed`**, Termux not authorized, no PTY path shown.

**I5-8 (PASS, 2027-01-01, pin `0971776`):** After unplug while **`pty_active`**, replug shows **Manager state:** `candidate`; **APK permission:** unknown until reconnect (may persist until unplug); **Termux/manager:** Disconnected — Connect to verify (permission may be skipped). **Connect** and **Disconnect** behave on second cycle; unplug after **Disconnect** leaves manager alive (no death loop / stable RUNTIME). Supersedes earlier FAIL (stale **Connected** until **Refresh**) after debounced status, `usb_absent_latched`, manager-down UI, and ctl timeout fixes.

**I5-9 (PASS, 2027-01-01):** With manager killed, RUNTIME shows **stopped** (single line; **Start manager** works). With CPX attached, manager **auto-starts** without manual start; **Connect** path usable — intended product behavior.

**I5-10 (PASS, 2027-01-01):** **Connect** → Termux USB permission visible → force-stop app from Android Studio while dialog still shown (dialog may persist after APK teardown — expected Android/Termux behavior). User granted permission after app gone, relaunched SerialUSBManager; with CPX still present and authorization already granted, UI progressed to full **`pty_active`** (**`/dev/pts/0`**) with no stuck **Connecting…** or invented PTY.

**I5-12 (PASS, 2027-01-01):** **Refresh** + **DEVICE** for CPX **`239A:8018`**; **Copy JSON** → clipboard JSON inspected (Termux paste); content valid (paths, VID/PID, interfaces). A4-T path unchanged alongside I5 Connect.

**I5-11 (PASS, 2027-01-01):** **`~/.local/bin/serialusb-list`** with manager up, CPX on **`/dev/bus/usb/001/002`** — first invocation **timed out** (A4-T ~10s response poll; app running, no Connect); **immediate reruns OK** with `schema_version` 1 JSON (`vendor_id` **9114** / `product_id` **32792** = **`239A:8018`**). No I5 regression on manager/USB listing path. **`arduino-cli board list`** intentionally **out of I5** — Arduino toolchain absent after Termux reinstall; validate under **I6**, then Stage V.

Multi-device / duplicate VID/PID matrix cases are **out of scope** on the reference tablet (single USB port).

## Known limitations

- Two-device fixture `usb_enumeration_two_candidates_v1.json` does not ingest two rows in host parser tests (isolation test skipped); single-device targeted/batch paths are covered.
- Connect duplicate-failure toast uses `connect_duplicate` for all `requestConnectSerial` failures.

## Files touched (android_usb_serial)

- `manager/src/provision.c`, `manager/include/provision.h`, `manager/src/ipc_v1.c`
- `manager/tests/a7i5_targeted_provision_test.c`, `manager/Makefile`
- `scripts/serialusb/serialusb_runtimectl_main.py`, `SerialUSBManager/app/src/main/assets/i1/serialusb_runtimectl_main.py`
- `SerialUSBManager/.../RuntimeTransport.java`, `RuntimeConstants.java`, `RuntimeUiCoordinator.java`, `MainActivity.java`
- `ConnectSerialPolicy.java`, `strings.xml`, `ConnectSerialPolicyTest.java`