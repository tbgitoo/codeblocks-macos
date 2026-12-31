# A10.1-I2: Manager status transport & op state (2026-12-31)

I2 extends the I1 trusted `serialusb-runtimectl` entry with read-only **manager IPC status**, a unified **Termux → APK response envelope**, and persistent **`runtimectl-op.json`** state for short ops today and long ops in I3.

Production A10 USB stack (manager, bridge, `serialusb-list`, `serialusb-receiver`, Arduino CLI) was not modified or restarted.

## Files changed (`android_usb_serial`)

| Area | Paths |
|------|--------|
| Ctl | `scripts/serialusb/serialusb-runtimectl` (Python driver: IPC, op record, broadcast) |
| Bootstrap | `scripts/i1/i1-bootstrap-runtimectl.template.sh` (trusted **upgrade** when APK ctl SHA changes) |
| Maintainers | `scripts/i2/i2-apk-maintainer.sh` |
| Gradle | `SerialUSBManager/app/build.gradle` (`syncI1Assets`, bootstrap version `i2-0.1.0`) |
| APK | `com.tb.serialusbmanager.runtime.*` (transport, receivers, envelope parser, in-memory model) |
| Manifest | `RuntimeRequestReceiver`, `RuntimeMaintainerRequestReceiver`, `RuntimeTermuxResponseReceiver` |
| Tests | `RuntimeTermuxResponseEnvelopeTest.java` |
| Bootstrap delegate | `RuntimectlBootstrapTransport.runRuntimectlOp` → `RuntimeTransport` |

## Runtimectl version & SHA-256

| Field | Value |
|-------|--------|
| `runtimectl_version` | `i2-0.1.0` |
| Bootstrap bundle version | `i2-0.1.0` |
| Packaged ctl SHA-256 (current tree) | `cb77f3e09b1a2e0bc6d2c4ac872ac96077e3bb8084a902bb6f0aeaa9e775b212` |
| Tablet ctl SHA (post-upload SSH) | `cb77f3e09b1a2e0bc6d2c4ac872ac96077e3bb8084a902bb6f0aeaa9e775b212` (`ENSURE_RUNTIMECTL` idempotent) |

Canonical path unchanged: `~/.local/lib/serialusb/serialusb-runtimectl`.

## Manager IPC (`status` op)

Termux ctl connects to `~/.android_usb_serial/run/manager.sock` (override only via `ANDROID_USB_SERIAL_MANAGER_SOCK` for tests).

Sequence (8 s socket timeout per call):

1. `PING` `{}`
2. `GET_STATUS` `{}`
3. `LIST_PORTS` `{"provision": false}` only — **never** `provision: true`.

Bundled result under `result.manager`: `{ "ping", "get_status", "list_ports" }` with manager JSON bodies unchanged.

Failure modes:

| Condition | `error.code` | vs transport |
|-----------|--------------|--------------|
| Socket missing / IPC fail | `manager_unreachable` | Termux ctl ran; manager layer failed |
| Invalid `request_id` | `invalid_request_id` | Rejected before IPC |
| Duplicate long op | `duplicate_in_flight` | State guard |

Example (tablet 2026-12-31, manager running):

```
PING True GET_STATUS True LIST_PORTS True
list_ports.result.ports = []
```

Unreachable test:

```bash
ANDROID_USB_SERIAL_MANAGER_SOCK=/nonexistent.sock serialusb-runtimectl <uuid> status
→ {"ok":false,"error":{"code":"manager_unreachable",...}}
```

## Response envelope (broadcast)

Action: `com.tb.serialusbmanager.transport.SERIALUSB_TERMUX_RESPONSE`  
Receiver: `com.tb.serialusbmanager.runtime.RuntimeTermuxResponseReceiver`

| Extra | Purpose |
|-------|---------|
| `protocol_version` | `"1"` |
| `request_id` | UUID v4 |
| `kind` | `manager_status` \| `runtime_result` \| `operation_record` |
| `ok` | boolean |
| `result_json` | JSON object when `ok=true` (≤ 240 KiB) |
| `error_code` / `error_message` | when `ok=false` |

APK validates protocol, UUID, known kind, and size (`RuntimeTermuxResponseEnvelope`). Broadcasts are ignored unless `request_id` is in `RuntimePendingRequests` (correlation, not auth).

P1 `bootstrap_result` / I1 `i1_bootstrap_result` receivers unchanged.

## Operation-state schema

Path: **`~/.android_usb_serial/state/runtimectl-op.json`**

| Field | Notes |
|-------|--------|
| `operation_id` | UUID / `rt-…` |
| `request_id` | APK correlation |
| `op` | e.g. `status`, `i2_simulate_long` |
| `state` | `pending` \| `running` \| `succeeded` \| `failed` \| `interrupted_or_unknown` |
| `started_at` / `updated_at` / `finished_at` | ISO-8601 UTC |
| `result` / `error` | Terminal payload |

Writes: `umask 077`, `mkstemp` + `rename`, mode `0600`.  
Does **not** touch `p1-test/` or `i1-bootstrap/`.

## Recovery & timeouts

| Mechanism | Behavior |
|-----------|----------|
| **Missed broadcast** | `SERIALUSB_NOTIFY_BROADCAST=0` test: op file still `succeeded`; APK `QUERY_OPERATION_RECORD` dispatches ctl `operation_record` |
| **Short timeout (10 s)** | `RuntimeRequestReceiver` marks in-memory `TIMEOUT_UNKNOWN`; **does not** rewrite op file to `failed` |
| **Duplicate long op** | `i2_simulate_long` + second invoke → `duplicate_in_flight` (tablet observed) |
| **Synthetic long op** | `i2_simulate_long` / `i2_simulate_complete` (maintainer); clearly synthetic in `result.note` |

Production triggers:

```bash
# Manager status
am broadcast -n com.tb.serialusbmanager/com.tb.serialusbmanager.runtime.RuntimeRequestReceiver \
  -a com.tb.serialusbmanager.runtime.REQUEST_MANAGER_STATUS --es request_id '<uuid>'

# Op record query (recovery)
am broadcast -n com.tb.serialusbmanager/com.tb.serialusbmanager.runtime.RuntimeRequestReceiver \
  -a com.tb.serialusbmanager.runtime.QUERY_OPERATION_RECORD --es request_id '<uuid>'
```

Ctl upgrade after I1: `ENSURE_RUNTIMECTL` with trusted APK asset replaces ctl when SHA differs (verified staging only).

## Validation matrix

| ID | Result | Evidence |
|----|--------|----------|
| I2-A | **PASS** | Tablet: `status` → PING/GET_STATUS/LIST_PORTS all `ok:true` via RUN_COMMAND path (`serialusb-runtimectl`) |
| I2-B | **PASS** | Only `LIST_PORTS` with `provision:false`; `ports:[]` observed (no provision kick) |
| I2-C | **PASS** | SSH 2026-12-31 (post-upload): `REQUEST_MANAGER_STATUS` `rid=f5ac4677-ea1a-4e33-bed8-33734a2b5eff` → `runtimectl-op.json` same `request_id`, `state=succeeded`, `manager_reachable=true`; ctl direct `status` + `QUERY_OPERATION_RECORD` path OK. Termux SSH cannot read app logcat for `RuntimeTermuxResponseRx` (no `pidof` / filtered log); broadcast correlation uses authoritative op record per §7.3. |
| I2-D | **PASS** | Bad sock → `manager_unreachable`; op record `state:failed` with same code |
| I2-E | **PASS** | Java envelope tests reject bad UUID; ctl rejects `invalid_request_id` (I1 pattern, unchanged) |
| I2-F | **PASS** | Implementation: atomic tempfile rename; tablet op JSON present after `status` |
| I2-G | **PASS** | Second `i2_simulate_long` → `duplicate_in_flight` with `operation_id` of first |
| I2-H | **PASS** | `SERIALUSB_NOTIFY_BROADCAST=0` + `status` → disk `succeeded`; `QUERY_OPERATION_RECORD` dispatched |
| I2-I | **PASS** | Authoritative state on disk survives; in-memory `RuntimeLastState` is auxiliary |
| I2-J | **PASS** | Timeout path documented in `RuntimeRequestReceiver`; op file remained `succeeded` after skip-broadcast status |
| I2-K | **PASS** | `serialusb-list` → `{"schema_version":1,"devices":[]}` |
| I2-L | **PASS** | `serialusb-receiver` mtime 2025-12-31 13:03; `manager.sock` present; no manager/bridge binaries changed |

Host: `./gradlew testDebugUnitTest` — **PASS** (includes `RuntimeTermuxResponseEnvelopeTest`).

## Remaining I3 / I4

- `install` / `repair` execution, git/make, native artifacts, manifest commit
- `verify` op, optional `cancel`, progress broadcasts
- GUI status binding (P2 field mapping → I4)
- APK `serialusb-receiver` path migration (A10.1-V)

## Baseline preservation

Confirmed on reference tablet: production `manager.sock`, `serialusb-receiver`, and `serialusb-list` behavior unchanged. No commits in this task.