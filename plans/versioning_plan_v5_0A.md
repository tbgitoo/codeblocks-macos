# Android Arduino Wizard v5.0A (active plan)

Companion to [versioning_plan_v5_0.md](versioning_plan_v5_0.md). **Goal:** Arduino CLI discovers **bridge-owned PTYs** on Termux/Android without `/dev` enumeration, preserving USB→PTY bridge, unchanged CLI, and pluggable-discovery protocol. **`board list` may trigger USB permission** by design (active provisioning).

**Archive:** Completed work through **A4** (**G2-A** closed) — full text in [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) (baseline, Stages 1–3 model, **G2**/SerialUSBManager, **G1**/G3 investigation, **A2 IPC v1** design, milestones **A1–A4**).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (SerialUSBManager, future manager/bridge/patch). Reference: `Termux-serial-tty`. Sister-repo policy: edits allowed; no commits unless requested.

---

## Status (2026-12-30)

| Item | State |
|------|--------|
| **A1–A4** | **COMPLETED** — see [archive](versioning_plan_v5_0A_done.md) |
| **A4-T** | **COMPLETED** (runtime) — **`serialusb-list`** + CPX snapshot **user-verified** |
| **G2-A** | **CLOSED** |
| **G2-B** | **CLOSED** (2026-12-30) |
| **A5** | **COMPLETED** (classifier + tests; fixtures + live empty bus) |
| **G2 overall** | **PARTIAL** until manager **consumes** classifier in **A6+** |
| **G1-D / G1-R** | Design partial (sign-off open) / runtime **OPEN** |
| **G3-D / G3-R** | Design partial (sign-off open) / build regression **OPEN** |

---

## Gates (summary)

| Gate | Blocks | Status |
|------|--------|--------|
| **G1-D** | **A6** start | **OPEN** — A1/A2 evidence; checklist in [archive G1](versioning_plan_v5_0A_done.md#gate-g1-termux-process-ownership-supervision) |
| **G1-R** | Lifecycle-complete **A7–A8** claims | **OPEN** — criteria 4–8 during **A6–A8** |
| **G2-B** | **A5** live runtime, **A6+** Stage 1 poll | **CLOSED** — [checklist](#g2-b-acceptance-all-required) |
| **G3-D** | **A9** start | **PARTIAL** — sign-off open; [archive G3](versioning_plan_v5_0A_done.md#gate-g3-android-serial-discovery-compatibility) |
| **G3-R** | **A10** discovery acceptance | **OPEN** — after **A9** build |

**Dependency fix:** **A6** after **G1-D** (not full G1). **A9** after **G3-D** + **A8** (not G3-R). **G3-R** closes in **A9/A10**.

---

## Milestone roadmap

| Milestone | Focus | Prerequisite / status |
|-----------|--------|------------------------|
| **A4-T** | **`serialusb-list`** + RUN_COMMAND transport | **COMPLETED** — **G2-B CLOSED** |
| **A5** | CDC-ACM classifier | **COMPLETED** — see [A5](#a5-cdc-acm-classifier) |
| **A6** | Manager singleton + IPC | **G1-D**; **A5**; **A4-T** for live metadata |
| **A7** | Async authorization + bridge | **A6**; advances **G1-R** |
| **A8** | PTY registration, unplug, stale | **A7**; **G1-R** |
| **A9** | `serial-discovery` Android patch | **G3-D**; **A8** |
| **A10** | Install + CLI validation | **A9**; **G3-R** |
| **A11** | Code::Blocks provisioning plan | **A10** |

IPC/state machine: authoritative in [archive A2 / IPC v1](versioning_plan_v5_0A_done.md#ipc-design-a2-contract-v1). Bridge: **`android_usb_serial/bridge`** @ zombie-fix **`4ac2f671…`**.

---

## A4-T: metadata transport

**Status:** **Production implemented** (2026-12-30). **User-verified** CPX + unplug/replug + preservation (**`termux-usb -l`**, USB→PTY **Hello World** / `pong` session). **G2-B CLOSED.** Hello POC retained.

**Command:** `~/experiments/serialusb-a4t/serialusb-list` (repo: `android_usb_serial/scripts/serialusb-list`). **Receiver path (fixed in APK):** `~/experiments/serialusb-a4t/serialusb-receiver`.

**Android:** `transport.SerialUsbListRequestReceiver`, `TermuxRunCommandTransport`, `SerialUsbResponseEnvelope`. Reuses **`UsbMetadataCollector`** / **`UsbEnumerationJson`**.

**Build:** `./gradlew :app:assembleDebug :app:testDebugUnitTest` → **0**; **19** tests; APK SHA-256 **`7a22a2301d482437537038f7bd5c551a3a05913a8906295c9fa0bdd6e9b304e9`**.

**Tablet smoke:** empty bus + concurrency + POC hello **pass** (agent session). **CPX connected (user, 2026-12-30):** `~/experiments/serialusb-a4t/serialusb-list` → **`usb_enumeration` v1** on stdout; **VID/PID 9114/32792** (`0x239A`/`0x8018`); interfaces/endpoints match [G2-A archive table](versioning_plan_v5_0A_done.md#cpx-application-mode-descriptors-user-observed) (comm **0x02/0x02**, data **0x0A**, bulk **0x02** out / **0x83** in, interrupt **0x81** in). **Unplug/replug (user, 2026-12-30):** after unplug → `{"schema_version":1,"devices":[]}`; after replug → full CPX descriptor tree again on **two** consecutive calls (stable `/dev/bus/usb/001/002`). Deploy: `scripts/README-a4t-production.md`.

**Recorded CPX JSON (single line, user run):**

```json
{"schema_version":1,"devices":[{"path":"/dev/bus/usb/001/002","vendor_id":9114,"product_id":32792,"device_class":239,"device_subclass":2,"device_protocol":1,"interface_count":2,"interfaces":[{"id":0,"interface_class":2,"interface_subclass":2,"interface_protocol":0,"endpoint_count":1,"endpoints":[{"address":129,"attributes":3,"max_packet_size":16,"direction":"in","transfer_type":"interrupt"}]},{"id":1,"interface_class":10,"interface_subclass":0,"interface_protocol":0,"endpoint_count":2,"endpoints":[{"address":2,"attributes":2,"max_packet_size":64,"direction":"out","transfer_type":"bulk"},{"address":131,"attributes":2,"max_packet_size":64,"direction":"in","transfer_type":"bulk"}]}]}]}
```

**Exit codes:** 0 success; 10–18 transport/validation (unchanged policy). Stdout = metadata JSON only.

| Mechanism (TB336FU) | Result |
|---------------------|--------|
| ContentProvider | adb OK; Termux blocked (attribution) |
| Ordered broadcast results | No result extras API > 33 |
| Unix socket cross-UID | Permission denied |
| Binder / `app_process` | Not AMS-registered |
| TCP 127.0.0.1 | App connect timeout |
| **RUN_COMMAND** | **Verified** hello round-trip |

### G2-B acceptance (all required)

| # | Criterion | Status |
|---|-----------|--------|
| 1 | `serialusb-list` from ordinary Termux | **Pass** (user CPX run + agent empty bus) |
| 2 | **usb_enumeration v1** on stdout | **Pass** |
| 3 | CPX **0x239A:0x8018** | **Pass** — `9114` / `32792` |
| 4 | Descriptors match [archive CPX table](versioning_plan_v5_0A_done.md#cpx-application-mode-descriptors-user-observed) | **Pass** (user JSON above) |
| 5 | No USB permission dialog | **Pass** (user run; no dialog reported) |
| 6 | **MainActivity** may stay closed | **Pass** (Termux-only invocation) |
| 7 | Unplug/replug updates snapshot | **Pass** (user: empty after unplug; CPX back after replug ×2) |
| 8 | Empty bus → valid empty JSON | **Pass** (user unplug + agent session) |
| 9 | Transport errors → nonzero exit + stderr | **Partial** (unit tests + receiver checks; full tablet matrix not exhaustive) |
| 10 | Two concurrent requests independent | **Pass** (agent session) |
| 11 | Termux:API still works | **Pass** — user `termux-usb -l` → `["/dev/bus/usb/001/002"]` (2026-12-30) |
| 12 | No USB-to-PTY bridge regression | **Pass** — user PTY session: **`pong`** → repeated **Hello World** (2026-12-30, post A4-T) |

**G2-B overall:** **CLOSED** (2026-12-30). Residual: item **9** tablet error matrix not exhaustive (host unit tests cover envelope policy).

**Unblocks:** **A5** classifier + live **`serialusb-list`** input; **A6** still needs **G1-D**.

---

## A5: CDC-ACM classifier

**Status:** **COMPLETED** (2026-12-30). Stage 1 classifier only — no manager, IPC, USB open, or bridge.

**Location:** `android_usb_serial/SerialUSBManager/.../usb/` — `CdcAcmClassifier`, `DeviceClassification`, `EnumerationClassification`, `SerialCapability`; **`UsbEnumerationJson.parse`** for fixture/live JSON input. **`usb_enumeration` v1 schema unchanged.**

**Rules (interface-level):** CDC **communication** class **0x02** + subclass **0x02** (ACM) and CDC **data** class **0x0A** on the same device → **`CDC_ACM_CANDIDATE`**; else **`NOT_SERIAL_CAPABLE`**. Device-level **0xEF** alone does not qualify. First matching comm/data interface ids recorded; full **`DeviceRecord`** preserved.

**Fixtures:** `app/src/test/resources/fixtures/` — CPX application JSON (**G2-A** / user **`serialusb-list`** capture), empty bus, HID-only, misc-class without CDC, CPX+HID multi-device.

**Tests:** `CdcAcmClassifierTest`, `UsbEnumerationJsonParseTest` — **32** unit tests total (`:app:testDebugUnitTest` **BUILD SUCCESSFUL**).

| Acceptance | Result |
|------------|--------|
| CPX **0x239A:0x8018** → candidate (ifaces **0** + **1**) | **Pass** (fixture) |
| HID / incomplete CDC → not capable | **Pass** |
| Multiple devices independent | **Pass** |
| Malformed / wrong `schema_version` JSON | **Pass** (rejected) |
| Live **`serialusb-list`** | **Partial** — agent capture empty bus (0 candidates); CPX via **same JSON as live** in fixture; optional test `SERIALUSB_LIVE_JSON=…` |

**Untested / not in scope:** CH340/FTDI; composite CDC with >2 data interfaces; manager wiring (**A6**).

---

## Downstream milestones (summary)
- **A6:** Singleton manager, **IPC v1** server, provisional **G1-D** supervision; no Stage 2 yet.
- **A7:** `provision=true` → async **`termux-usb -e`**; dedupe; no indefinite block.
- **A8:** **PTY active** via bridge registration; unplug → **remove**; **Stale** via liveness (not **`waitpid(bridge_pid)`**).
- **A9:** Patch **`serial-discovery@1.5.2`**: `sync_linux.go` → `linux && !android`; **`sync_android.go`** IPC client per **A2**; quick **START_SYNC** return + poll loop.
- **A10:** Install patched discovery; matrix **A10-A–H** (no `/dev` error, PTY addresses, vid/pid, async grant, regressions); feeds **M2** evidence only.
- **A11:** Pinned `android_usb_serial`, autostart docs, permission/refresh UX, Uno fallback.

**A10 testing checklist** (20 items) and **preservation constraints:** [archive](versioning_plan_v5_0A_done.md#testing-checklist-plan-only--do-not-run-in-v50a).

---

## Critical dependencies

| Dependency | Status |
|------------|--------|
| **SerialUSBManager (A4)** | **DONE** — **G2-A** |
| **A4-T / G2-B** | **CLOSED** — production transport + tablet acceptance |
| **Bridge** | Zombie-fix **`4ac2f671…`** validated |
| **A2 IPC v1** | **Design done** — [archive](versioning_plan_v5_0A_done.md#ipc-design-a2-contract-v1) |
| **Manager** | Not started |
| **M1 serial-discovery slot** | Installed; replace at **A10** |
| **adafruit:samd** for CPX FQBN | **TO VERIFY** |

---

## Open uncertainties (short)

- **G1-D/G3-D** formal sign-off. **G1-R:** liveness, shutdown, manager-spawn **`waitpid(launcher)`**. **A4-T:** broadcast contract, stale-file detection, foreground-service need on Android 16. **G3-R:** Android compile + desktop linux regression.

**Resolved (do not reopen without new evidence):** Termux launch chain; **`usb_enumeration` v1** on tablet; RUN_COMMAND cross-app return path; **`waitpid(bridge_pid)`** not viable from separate manager.

---

## Document control

- **Active doc split:** 2026-12-30 — archive [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) through **A4**; this file from **A4-T** onward (~summary).
- **Revised:** 2026-12-30 — **A4-T production** `serialusb-list` + receiver; APK/tests; partial tablet validation; **G2-B OPEN** (CPX).
- **Revised:** 2026-12-30 — **User CPX run recorded** — live `serialusb-list` matches **G2-A** descriptors; **A4-T** runtime **COMPLETED**; **G2-B PARTIAL**.
- **Revised:** 2026-12-30 — **User unplug/replug** recorded — empty `devices:[]` then CPX restored; **G2-B** item **7** **Pass**.
- **Revised:** 2026-12-30 — **User `termux-usb -l`** post A4-T — **G2-B** item **11** **Pass**.
- **Revised:** 2026-12-30 — **User bridge smoke** (`pong` / **Hello World**) — **G2-B** item **12** **Pass**; **G2-B CLOSED**.
- **Revised:** 2026-12-30 — **A5** `CdcAcmClassifier` + fixtures/tests; acceptance via CPX fixture; live empty-bus smoke.
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md)
- **References:** [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md)