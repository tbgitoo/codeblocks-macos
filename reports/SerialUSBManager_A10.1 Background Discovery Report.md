# A10.1: Background Arduino discovery blocked by metadata gate

**Date:** 2027-01-02  
**Status:** Root cause experimentally isolated for the tested background-app workflow; production fix pending.  
**Hardware:** Lenovo TB336FU, Adafruit Circuit Playground Express (`239A:8018`).

## Observation

With SerialUSBManager in the background and the CPX attached, `arduino-cli board list` initially reported **No boards found**. The Termux manager could remain running even when the bridge and its PTY were absent.

The Android `serial-discovery` adapter already calls `LIST_PORTS` with `provision:true` on startup, then polls with `provision:false` every 3 seconds. Provisioning is asynchronous: the first CLI invocation can finish before USB authorization and bridge registration.

## Controlled gate experiment

In `UsbMetadataTransportGate.java`, compare:

```java
return foregroundActive || nativeInstallSessionActive; // original
```

against:

```java
return true; // diagnostic only
```

With the APK opened once and then backgrounded (not force-stopped), the CPX reconnected, and `arduino-cli board list` invoked over SSH:

| Gate | Observed outcome |
|---|---|
| `return true` | Initial `No boards found`; USB authorization dialog appeared ~2–3 seconds later; after approval, bridge/PTY became available; second `board list` identified CPX on `/dev/pts/3` with FQBN `arduino:samd:adafruit_circuitplayground_m0`. No manual **Connect** tap required. |
| Original OR gate | No USB authorization prompt, no PTY, no board discovery. |

**Conclusion:** The foreground/native-install gate prevents background Stage-1 metadata delivery needed for discovery-triggered provisioning in this tested scenario. The discovery-to-manager provisioning path itself works when metadata delivery is allowed.

## Follow-up

- **Do not ship `return true` as the fix:** it can re-enable repeated background `RUN_COMMAND` traffic from periodic Stage-1 polling.
- Design a bounded, demand-driven metadata refresh for explicit `LIST_PORTS provision:true`, without permitting unrestricted background polling.
- Validate separately with the APK never opened, process terminated, and Android force-stop; these cases were **not established** by this experiment.
- Preserve the asynchronous distinction: initial empty `board list` is not proof that provisioning failed.

**No production fix implemented or validated in this report.**

---

## Implementation plan A: One-shot background metadata delivery

**Scope:** Solve only A, allowing an explicit `LIST_PORTS provision:true` request with a nonempty `provision_batch` to trigger one background Stage-1 enumeration. **Do not** change how long `arduino-cli board list` waits (problem B). No provenance checking, new Android service, new persistent manifest, or changes to `serial-discovery` or the USB bridge.

### Source map and confirmed flow

All paths below are relative to `~/git/android_usb_serial/`, except the Arduino discovery source under `~/git/serial-discovery/`.

| Hop | File / function | Current behavior |
|---|---|---|
| Arduino discovery | `~/git/serial-discovery/sync/sync_android.go`, `runAndroidSync` | First `poll(true)` with fresh batch; then `poll(false)` every 3 s. **No change.** |
| IPC client | `~/git/serial-discovery/sync/manager_ipc_android.go`, `listPortsFromManager` | Sends `LIST_PORTS`, `params.provision`, `params.provision_batch`. **No change.** |
| Manager IPC | `manager/src/ipc_v1.c`, `LIST_PORTS` around lines 421–443 | `stage1_refresh_kick()` then `provision_request_batch_target(batch,target)` and `provision_tick()`; returns current snapshot immediately. |
| Stage-1 launch | `manager/src/stage1_refresh.c` and `.h` | `stage1_refresh_kick()` starts `serialusb-list` using `execl(g_exec_path,g_exec_path,NULL)`; no batch argument; returns if child active. |
| Periodic refresh | `manager/src/ipc_server.c` around line 361 | `stage1_refresh_tick()` in manager loop; must remain **passive**. |
| Status refresh | `manager/src/ipc_v1.c` around lines 389–393 | `GET_STATUS` calls kick or drain; must remain **passive**. |
| Metadata request | `scripts/serialusb-list` | Generates independent UUID v4 `REQUEST_ID`; sends explicit `USB_METADATA_LIST_REQUEST` broadcast with request ID only; waits 10 s for correlated response file. |
| Android receiver | `SerialUSBManager/app/src/main/java/com/tb/serialusbmanager/transport/SerialUsbListRequestReceiver.java` | Validates request UUID, calls `UsbMetadataTransportGate.mayDeliverToTermux()`, collects metadata, sends envelope through `TermuxRunCommandTransport`. |
| Gate | `SerialUSBManager/app/src/main/java/com/tb/serialusbmanager/transport/UsbMetadataTransportGate.java` | Currently allows only `foregroundActive || nativeInstallSessionActive`. |

### Contract

- Retain existing `request_id` UUID for **metadata response correlation**. `provision_batch` is a separate, optional **demand identifier**, not a replacement for the UUID.
- Only an explicit `LIST_PORTS provision:true` with a **nonempty** batch produces a demand-tagged Stage-1 request. `GET_STATUS`, periodic refreshes, and `LIST_PORTS provision:false` remain untagged.
- A nonempty batch string is sufficient for the APK gate exception; do not add caller identity/provenance checks. Keep existing IPC parsing, bounds, and broadcast component targeting.
- A tagged request authorizes **only that metadata response** while backgrounded. It does not make background polling generally permissible.
- Existing untagged A4-T broadcasts and responses must remain compatible.

### Implementation steps

**A1. Manager IPC and Stage-1 (`manager/src/ipc_v1.c`, `manager/src/stage1_refresh.c`, `manager/src/stage1_refresh.h`)**

1. In the `LIST_PORTS` provision branch, pass the batch into a new narrowly scoped Stage-1 demand function, e.g. `stage1_refresh_kick_with_batch(batch)`, **before** arming/provisioning. Preserve `target` handling and existing response semantics. If a provisioning request lacks a batch, preserve existing provisioning behavior but do **not** silently synthesize an APK background override from it.
2. Leave `GET_STATUS` and `stage1_refresh_tick()` calling the existing untagged functions.
3. Start the child with an optional argument, e.g. `serialusb-list --provision-batch <batch>`, only for the demand refresh. Use an argv element (not a shell command); validate length and reject malformed/oversized input consistently with existing IPC limits.
4. **In-flight passive child:** if an explicit demand arrives while `g_child_pid > 0`, retain one bounded pending demand in Stage-1 memory and launch a tagged refresh when the current child finishes. Do not kill the existing child. Do not let the pending tag leak into periodic refreshes. Define and test behavior for repeated demands (coalesce or replace with the latest) and clear on shutdown/expiry.
5. Respect the provisioning arm timeout (`PROVISION_BATCH_ARM_TIMEOUT_SEC` in the relevant header) so an old pending demand cannot trigger an unbounded later background request. Inspect the actual constant and include the appropriate header rather than guessing a duration.
6. **Ordering caveat:** `stage1_refresh_tick()` runs before `provision_tick()` in `ipc_server.c`. Ensure pending demand dispatch is not starved by passive periodic launches; prioritize the queued tagged refresh when the child exits.

**A2. Metadata script (`scripts/serialusb-list`)**

1. Accept **zero arguments** (existing behavior) or exactly `--provision-batch <nonempty-batch>`; reject unexpected arguments. Preserve the script's shebang, 10 s response timeout, UUID generation, schema validation, and stdout contract.
2. For a tagged invocation, append optional `--es "com.tb.serialusbmanager.extra.PROVISION_BATCH" "$BATCH"` to the existing explicit `am broadcast` call. For an untagged invocation, omit the extra entirely.
3. Keep batch data out of the JSON metadata payload and response filename. Avoid `eval` and shell interpolation into commands; quote arguments.

**A3. Android receiver and gate (`SerialUsbListRequestReceiver.java`, `UsbMetadataTransportGate.java`)**

1. Add `EXTRA_PROVISION_BATCH = "com.tb.serialusbmanager.extra.PROVISION_BATCH"` to the receiver; extract it alongside `EXTRA_REQUEST_ID`, then pass it into the worker's request handler.
2. Introduce a gate overload or parameterized method, e.g. `mayDeliverToTermux(String batch)`, returning `foregroundActive || nativeInstallSessionActive || (batch != null && !batch.isEmpty())`. Preserve the original no-argument behavior for existing callers/tests where appropriate.
3. Preserve request-ID validation, `goAsync()`/`PendingResult.finish()`, metadata collection, response envelope, and RUN_COMMAND dispatch. Log whether a request was admitted as foreground/install/demand or suppressed; avoid logging repetitive passive background requests above DEBUG.
4. Validate that the optional batch is a bounded string before treating it as a demand; do not add provenance checks or persistent authorization flags.

### Manual verification, in order

1. **Read-only baseline:** record `git status --short` in both repositories and the current APK/source pin; do not reset or modify the working tablet installation. Confirm the original gate is restored before building.
2. **Manager/script local tests:** run existing native/unit tests. Exercise `serialusb-list` argument parsing in a safe local harness (mock `am`/response if needed); verify an untagged request has no batch extra and a tagged request has exactly one. Do not claim a real Android broadcast passed from a mock.
3. **APK local tests/build:** test gate truth table (foreground, install, tagged background, untagged background), receiver parsing, and existing A4-T compatibility; build using established Gradle workflow. No pin, signing, version, or provisioning changes.
4. **Tablet install:** install the new APK and corresponding native manager/script using the established controlled deployment procedure. Confirm all components are actually updated before interpreting results. Do not blindly run repair, reset Git trees, or kill working processes.
5. **Positive demand test:** open app once, background via Home (not force-stop), reconnect CPX, invoke `arduino-cli --config-file ~/.config/arduino-cli/arduino-cli.yaml board list` over SSH. Initial `No boards found` is acceptable for A. Expect USB authorization, then exportable PTY, and successful second listing without tapping Connect.
6. **Negative passive test:** with APK backgrounded and **no explicit provisioning request**, observe for at least several Stage-1 refresh intervals. Confirm periodic untagged requests are suppressed and do not repeatedly trigger Termux RUN_COMMAND. Record logcat and manager observations rather than relying on absence of UI notifications alone.
7. **Race test:** trigger explicit provisioning while a passive Stage-1 refresh is already running. Confirm the queued demand is delivered once, not lost or repeated. Test stale/expired demand and ordinary foreground Connect regression if feasible.
8. **Regression:** foreground descriptor enumeration/Copy JSON, I5 Connect/Disconnect, existing `GET_STATUS`, and Arduino discovery after PTY activation. Do not rerun historical P1/I1/I2/I3 matrices without a specific regression.

### Stop conditions and evidence

Stop if the implementation requires changing `serial-discovery`, the bridge, Arduino CLI waiting behavior, USB permission semantics, or the APK's RUN_COMMAND protocol. Do not replace the gate with unconditional `true` in production. Record the exact changed files, commit hashes, build/test outputs, tablet observations, and any unresolved Android lifecycle cases. **Mark A validated only after both positive demand and negative passive tests pass on the tablet.**

