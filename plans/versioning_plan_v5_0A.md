# Android Arduino Wizard v5.0A (active plan)

Companion to [versioning_plan_v5_0.md](versioning_plan_v5_0.md). **Goal:** Arduino CLI discovers **bridge-owned PTYs** on Termux/Android without `/dev` enumeration, preserving USB→PTY bridge, unchanged CLI, and pluggable-discovery protocol. **`board list` may trigger USB permission** by design (active provisioning).

**Archive:** Completed work through **A4** (**G2-A** closed) — full text in [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) (baseline, Stages 1–3 model, **G2**/SerialUSBManager, **G1**/G3 investigation, **A2 IPC v1** design, milestones **A1–A4**).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (SerialUSBManager, future manager/bridge/patch). Reference: `Termux-serial-tty`. Sister-repo policy: edits allowed; no commits unless requested.

---

## Status (2026-12-31)

| Item | State |
|------|--------|
| **A1–A4** | **COMPLETED** — see [archive](versioning_plan_v5_0A_done.md) |
| **A4-T** | **COMPLETED** (runtime) — **`serialusb-list`** + CPX snapshot **user-verified** |
| **G2-A** | **CLOSED** |
| **G2-B** | **CLOSED** (2026-12-30) |
| **A5** | **COMPLETED** (classifier + tests; fixtures + live empty bus) |
| **G2 overall** | **PARTIAL** until manager **consumes** classifier in **A6+** |
| **G1-D** | **CLOSED** (2026-12-30) — [sign-off](#g1-d-design-sign-off) |
| **G1-R** | **CLOSED** (2026-12-31) — [G1-R sign-off](#g1-r--runtime-lifecycle-validation-closed-2026-12-31) |
| **G3-D** | **CLOSED** (2026-12-31) — [G3-D sign-off](#g3-d--design-sign-off-closed-2026-12-31) |
| **G3-R** | Build/runtime regression **OPEN** (after **A9**) |
| **A8-H** | **PLANNING ONLY** — [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md); no migration |

---

## Gates (summary)

| Gate | Blocks | Status |
|------|--------|--------|
| **G1-D** | **A6** start | **CLOSED** — [G1-D sign-off](#g1-d-design-sign-off) |
| **G1-R** | Lifecycle-complete **A7–A8** claims | **CLOSED** (2026-12-31) — [G1-R](#g1-r--runtime-lifecycle-validation-closed-2026-12-31) |
| **G2-B** | **A5** live runtime, **A6+** Stage 1 poll | **CLOSED** — [checklist](#g2-b-acceptance-all-required) |
| **G3-D** | **A9** start | **CLOSED** (2026-12-31) — [G3-D sign-off](#g3-d--design-sign-off-closed-2026-12-31); detail [archive G3](versioning_plan_v5_0A_done.md#gate-g3-android-serial-discovery-compatibility) |
| **G3-R** | **A10** discovery acceptance | **OPEN** — after **A9** build |

**Dependency fix:** **A6** after **G1-D** (not full G1). **A9** after **G3-D** + **A8** (not G3-R). **G3-R** closes in **A9/A10**.

---

## Milestone roadmap

| Milestone | Focus | Prerequisite / status |
|-----------|--------|------------------------|
| **A4-T** | **`serialusb-list`** + RUN_COMMAND transport | **COMPLETED** — **G2-B CLOSED** |
| **A5** | CDC-ACM classifier | **COMPLETED** — see [A5](#a5-cdc-acm-classifier) |
| **A6** | Manager singleton + IPC | **UNBLOCKED** — **G1-D CLOSED**; **A5** + **A4-T** ready |
| **A7** | Async authorization + bridge launch | **USER-VERIFIED** launch (**`-r -e`**, **ptyserial**); **G1-R** open until **A8** |
| **A8** | PTY registration, unplug, stale | **USER-VERIFIED**; **G1-R** partially open |
| **A8-H** | Termux inventory + consolidation **plan** | **PLANNING ONLY** — [A8-H doc](versioning_plan_v5_0A_A8H_cleanup.md); blocks no runtime work |
| **A9** | `serial-discovery` Android patch | **G3-D**; **A8** |
| **A10** | Install + CLI validation | **A9**; **G3-R** |
| **A11** | Code::Blocks wizard provisioning (**implements A8-H contract**) | **A10**; normative layout in [A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative) |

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

**Unblocks:** **A5** classifier + live **`serialusb-list`** input.

---

## G1-D design sign-off

**Gate:** **CLOSED** (2026-12-30). Planning investigation only — no implementation, builds, or device ops. **G1-R** remains **OPEN** until manager-era runtime tests (**A6–A8**). Normative detail unchanged in [archive: Gate G1](versioning_plan_v5_0A_done.md#gate-g1-termux-process-ownership-supervision), [IPC v1](versioning_plan_v5_0A_done.md#ipc-design-a2-contract-v1), [Lifecycle and process ownership](versioning_plan_v5_0A_done.md#lifecycle-and-process-ownership-a2).

### G1-D checklist (design acceptance)

| # | Criterion | Verdict | Evidence |
|---|-----------|---------|----------|
| D1 | **`termux-usb -e` → `ptyserial`** launch chain documented | **PASS** | [A1 verified chain](versioning_plan_v5_0A_done.md#a1-verified-launch-chain-termux-usb--e-ptyserial-usb-path) |
| D2 | **`ptyserial` not manager direct child**; **`waitpid(bridge_pid)` not a design primary** | **PASS** | [G1 live tree](versioning_plan_v5_0A_done.md#g1-live-runtime-observation-tablet-read-only-2026-12-30--a3-bridge-active); PPid chain **20085** not manager |
| D3 | **IPC v1** registration + liveness contract (A2) sufficient for supervision **design** | **PASS** | [Bridge registration and liveness](versioning_plan_v5_0A_done.md#bridge-registration-and-liveness-a2); **provisional** until **G1-R** |
| D4 | **Singleton** ownership and enforcement spec | **PASS** | `flock` **`manager.lock`**, **`manager.pid`**, second instance **`PING`** or exit ([Lifecycle](versioning_plan_v5_0A_done.md#lifecycle-and-process-ownership-a2)) |
| D5 | **IPC endpoint** create / own / cleanup / stale recovery | **PASS** | `$HOME/.android_usb_serial/run/` **0700**; bind **`manager.sock`**; stale socket + dead pid → unlink; client **2 s** connect timeout ([IPC v1](versioning_plan_v5_0A_done.md#ipc-design-a2-contract-v1)) |
| D6 | **Manager startup & graceful shutdown** behavior defined | **PASS** | Startup 5-step; shutdown **SHUTDOWN_BRIDGE** + optional **`--leave-bridges`** / **`--stop-bridges`** ([Lifecycle](versioning_plan_v5_0A_done.md#manager-shutdown-modes)) |
| D7 | **Launcher supervision** (category **A**) and **crash detection** | **PASS** (design) | Manager may **`fork`/`exec`** wrapper → track **launcher PID**; **`waitpid(launcher)`** only when parentage proven; bridge liveness via **socket**, not launcher exit alone |
| D8 | **Recovery** after manager crash / unexpected exit | **PASS** (design) | Lock steal + stale socket; **`devices.json`** load; **30 s** reconcile; orphan **REGISTER_BRIDGE** adoption rules ([Manager restart](versioning_plan_v5_0A_done.md#manager-restart--bridge-reconnect)) |
| D9 | **A6** scope separated from **A7/A8** lifecycle proof | **PASS** | **A6** implements contract stubs + singleton IPC; **A7–A8** exercise provision, unplug, **G1-R** criteria **4–8** |
| D10 | No contradiction with **A4-T**, **bridge**, or preserved conclusions | **PASS** | Metadata via **`serialusb-list`**; bridge **PTY-S2** unchanged; no IPC v1 redesign |

**Legacy G1 criteria 1–3:** subsumed by **D1–D3** (**PASS**). **No BLOCKED items.**

### Process ownership and lifecycle model (frozen for A6)

```text
Termux uid (single security domain)
├── android_usb_serial MANAGER (singleton)
│   ├── flock: manager.lock + manager.pid
│   ├── Unix stream: manager.sock (NDJSON IPC v1)
│   ├── State: devices.json + in-memory state machine (A2)
│   ├── Stage 1: serialusb-list → usb_enumeration → A5 classifier
│   ├── Optional category-A children: termux-usb bash (launcher PIDs tracked)
│   └── Does NOT waitpid(registered bridge_pid) as primary supervision
├── Bridge(s) ptyserial (per authorized device, A7+ spawn)
│   ├── Descendant of termux-api / termux-callback chain (A1)
│   ├── Persistent IPC role "bridge": REGISTER_BRIDGE / BRIDGE_READY / GOODBYE
│   └── USB FD + PTY owned inside bridge process only
├── serial-discovery (client IPC): LIST_PORTS, short-lived connections
├── SerialUSBManager (metadata only; RUN_COMMAND return path)
└── Termux:API / termux-usb (permission + FD handoff unchanged)
```

**Supervision hierarchy (design):**

1. **Bridge alive / PTY exportable:** persistent bridge socket + **BRIDGE_READY** + **10 s** reconnect grace ([A2](versioning_plan_v5_0A_done.md#bridge-registration-and-liveness-a2)).
2. **Bridge stopped cleanly:** **SHUTDOWN_BRIDGE** → **GOODBYE** (preferred).
3. **Launcher exited:** informative only if manager spawned **termux-usb**; does not alone prove bridge down (**G1-R**).
4. **Forced kill:** **`SIGTERM`** only after **`(bridge_pid, bridge_starttime)`** **`/proc`** verify (**G1-R**); never kill by PID alone.

### Assigned to G1-R (not G1-D)

| Topic | Why runtime |
|-------|-------------|
| Manager-spawned **`waitpid(termux-usb_bash)`** semantics | Requires real **A7** spawn + tablet parentage check |
| End-to-end **REGISTER_BRIDGE** / **BRIDGE_READY** / **GOODBYE** | Requires **A8** + bridge hook |
| **Half-open** socket vs **60 s** idle **PING** | Tablet soak |
| **`ptyserial` outlives `termux-usb` bash** (category **C**) | Orphan reconcile under load |
| **`$HOME` vs `$PREFIX/var` socket** if SELinux blocks | **A6** tablet experiment |
| Safe **signal** shutdown after identity verify | **A8** |
| **G1** acceptance criteria **4–8** | Explicitly **G1-R** ([archive table](versioning_plan_v5_0A_done.md#g1-acceptance-criteria-runtime)) |

### A6 implementation boundaries (when coding starts)

**In scope:**

- Native manager binary under **`android_usb_serial`** (language per repo convention).
- **Singleton:** lock, pidfile, socket bind, stale recovery per **D4–D6**.
- **IPC v1 server:** **`PING`**, **`LIST_PORTS`** (`provision=false` default in **A6**), **`GET_STATUS`**; NDJSON framing; **30 s** / **2 s** timeouts.
- **Stage 1 refresh:** invoke **`serialusb-list`** (or embed equivalent contract), **`CdcAcmClassifier`**, update internal **Candidate** / **Not serial-capable** rows — **no USB open**.
- Persistent **state file** + in-memory machine skeleton (**A2** states); **no** Termux **`termux-usb -e`** spawn.
- **Stub or noop** bridge-role accept path acceptable if documented (**G1-R** fills behavior in **A8**).
- Launcher PID table structure (may be empty until **A7**).

**Out of scope (later milestones):**

- **A7:** `provision=true`, async **`termux-usb -e`**, permission UX, launcher **`waitpid`** trials.
- **A8:** Bridge **`ptyserial`** socket integration, unplug teardown, **Stale** liveness proof.
- **A9:** `sync_android.go`.
- Changes to **IPC v1** schema, **bridge** transport, **Termux:API**, **SerialUSBManager** enumeration semantics.

**A6 must not claim:** **G1-R** closed; lifecycle-complete supervision; production **`provision=true`** discovery path.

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

## A6-A: Manager singleton, startup, shutdown, stale recovery

**Status:** **COMPLETED** (2026-12-30). **A6-B** / **A6-C** tracked separately below. Full **A6** remains **open**.

**Location:** `android_usb_serial/manager/` — C11 POSIX manager + integration tests.

| Artifact | Role |
|----------|------|
| `bin/android_usb_serial_manager` | Foreground singleton process |
| `bin/manager_a6a_test` | Tests **A–L** (temp run dir via `ANDROID_USB_SERIAL_RUN_DIR`) |
| `$HOME/.android_usb_serial/run/` | Production run dir (**0700**): `manager.lock`, `manager.pid`, `manager.sock` |

**Behavior:** `flock(LOCK_EX|LOCK_NB)` on **`manager.lock`** (authoritative); second instance **exit 2**, message *already running (manager.lock held)* — no **PING** probe until **A6-B**; stale **`manager.sock`** removed only **after** lock acquired; **`manager.pid`** rewrite via temp+rename; **`poll`** + accept/close (socket smoke only); **SIGTERM**/**SIGINT** → cleanup pid+sock, release lock.

**Deviations:** G1-D allows second instance **PING** or exit — **A6-A** uses **exit only** (no IPC server). Stale non-socket in run dir: **not deleted** (test **L**).

### Build and test

| Environment | Command | Result |
|-------------|---------|--------|
| macOS host | `cd manager && make clean all test` | **PASS** — clang, all **A–L** |
| Termux tablet (`ssh android-tablet`, **aarch64**, clang **21.1.8**) | `~/experiments/a6a-manager-20261230/manager` — same **`make clean all test`** | **PASS** — tests use `$PREFIX/tmp` (no `/tmp`) |
| Tablet smoke | `ANDROID_USB_SERIAL_RUN_DIR=~/experiments/a6a-manager-20261230/run-smoke` | **PASS** — artifacts **0700** dir, singleton reject **exit 2**, graceful stop clears pid/sock |

**Not tested:** Production run dir **`~/.android_usb_serial/run`** without override; SELinux **`$HOME` vs `$PREFIX/var`** socket path (**G1-R**).

---

## A6-B: Manager IPC v1 server

**Status:** **COMPLETED** (2026-12-30). Bridge role / **REGISTER_BRIDGE** deferred to **A8**. **GET_STATUS** populated in **A6-C** (below).

**IPC v1 (client role):** NDJSON on **`manager.sock`**; line limit **65536**; **`ipc_version` 1**; methods **`PING`**, **`GET_STATUS`**, **`LIST_PORTS`**. Event loop: **`poll`**, up to **32** concurrent clients, non-blocking read/write, **30 s** incomplete-line timeout → **`timeout`**.

| Method | A6-B behavior |
|--------|----------------|
| **PING** | `manager_version` **0.1.0**, `ipc_version` **1**, `uptime_sec` |
| **GET_STATUS** | `devices:[]`, `summary.active/pending` **0**; filtered `usb_path` → **`not_found`** |
| **LIST_PORTS** | `ports:[]`; `provision_batch` echoed when sent; **`provision=true`** returns immediately — **no** USB/auth ( **A7** ) |

**Errors implemented:** `invalid_json`, `unsupported_ipc_version`, `message_too_large`, `invalid_request`, `unknown_method`, `not_found`, `timeout`, `not_implemented` (bridge **hello** line only). Spec-mandated close after `invalid_json` / `message_too_large` / `unsupported_ipc_version`.

**Deviations:** `unknown_method` not enumerated in A2 table (smallest compatible snake_case). Bridge connections rejected with `not_implemented` (not full A2 bridge handshake). Minimal substring JSON parser — fields must match A2 shapes; no full JSON library.

**Files added/updated:** `include/ipc_v1.h`, `include/ipc_server.h`, `src/ipc_v1.c`, `src/ipc_server.c`, `src/main.c`; `tests/a6b_ipc_test.c`, `tests/test_common.c`, `tests/test_common.h`; `Makefile`, `README.md`.

### Build and test

| Environment | Command | Result |
|-------------|---------|--------|
| macOS host | `cd android_usb_serial/manager && make clean all test` | **PASS** — **A6-A** + **A6-B** (`manager_a6a_test`, `manager_a6b_test`) |
| Termux tablet (**aarch64**, clang **21.1.8**) | `~/experiments/a6b-manager-20261230/manager` — same | **PASS** — all tests **A–Q** (incl. **Q** via `make test` running **A6-A** suite) |

**Tablet live smoke:** **PASS** — Python unix-socket **PING** on `~/experiments/a6b-manager-20261230/run-live3` (response matches **0.1.0** / `uptime_sec`). Termux has no **`nc`**; use Python or install netcat for ad-hoc CLI checks.

**Production `~/.android_usb_serial/run`:** **Deferred** — not probed to avoid disturbing any future production manager.

**Example PING response (host test):**

```json
{"ipc_version":1,"id":"a1","ok":true,"result":{"manager_version":"0.1.0","ipc_version":1,"uptime_sec":0}}
```

---

## A6-C: Stage 1 metadata refresh and classification

**Status:** **COMPLETED** (2026-12-30) — **A6-C** only. **A6** milestone remains **open** until **A7** provisioning and **A8** bridge integration. **G1-R** open.

**Pipeline:** `serialusb-list` (subprocess) → **`usb_enumeration` v1** parse → native **CDC-ACM** classifier (A5-equivalent) → in-memory device rows → **`GET_STATUS`**; **`devices.json`** under `$HOME/.android_usb_serial/state/` (**0600**). **`LIST_PORTS`** still **`ports:[]`** only.

| Config | Default |
|--------|---------|
| `ANDROID_USB_SERIAL_SERIALUSB_LIST` | `$HOME/experiments/serialusb-a4t/serialusb-list`, else **`serialusb-list`** on **`PATH`** |
| `ANDROID_USB_SERIAL_STATE_DIR` | `$HOME/.android_usb_serial/state` |
| Refresh interval | **30 s** (`STAGE1_REFRESH_INTERVAL_SEC`; conservative — A2 archive does not fix a shorter cadence) |
| Exec timeout | **15 s**; max JSON **262144** bytes |
| Tests | `ANDROID_USB_SERIAL_DISABLE_REFRESH=1` for **A6-A/B** integration |

**IPC states (A6-C):** `candidate`, `not_serial_capable`, `disconnected` (unplug); **`summary.active`/`pending`** remain **0**; no PTY/bridge fields.

**Equivalence:** Same **A5** fixture JSON under `manager/tests/fixtures/`; C classifier tests **A–E** mirror **CdcAcmClassifierTest**; **`./gradlew :app:testDebugUnitTest`** still **PASS** (32 tests).

**New/updated files:** `usb_enumeration.c`, `cdc_acm_classifier.c`, `device_state.c`, `stage1_refresh.c` + headers; `tests/a6c_stage1_test.c`, `tests/fixtures/*.json`, mock `serialusb-list` scripts; `main.c`, `ipc_v1.c`, `ipc_server.c`, `runtime_paths.c`, `Makefile`, `test_common.c`.

### Build and test

| Environment | Command | Result |
|-------------|---------|--------|
| macOS | `cd android_usb_serial/manager && make clean all test` | **PASS** — **A6-A**, **A6-B**, **A6-C** |
| Tablet | `~/experiments/a6c-manager-20261230/manager` — **`make clean all test`** | **PASS** (unit suites; full log may be slow over SSH) |
| Tablet **`manager_a6c_test`** | `./bin/manager_a6c_test` | **PASS** |

**Live tablet (user, 2026-12-30):** **PASS** — `serialusb-list` → CPX **`usb_enumeration` v1** (**0x239A/0x8018**); manager on `~/experiments/a6c-manager-20261230/run-live` with **`ANDROID_USB_SERIAL_SERIALUSB_LIST`** → **GET_STATUS** one **`candidate`** at `/dev/bus/usb/001/002`, **`summary.active/pending` 0**; **PING** `manager_version` **0.1.0**, `uptime_sec` **51**.

**Regression (user, 2026-12-31):** **PASS** — **Adafruit CPX** connected; `~/experiments/a6c-manager-20261230/manager` binary on **`run-live`**; **PING** / **GET_STATUS** (`candidate`, **0x239A/0x8018**) / **LIST_PORTS** (`ports:[]`) via Unix socket; **SIGINT** (foreground **Ctrl+C**, pid **6285**) → stderr **`shutting down`** then **`shutdown complete`** (Stage 1 child process-group teardown). Background **SIGTERM** also reaches **`shutdown complete`**; bash **`&`** may need **Enter** for prompt redraw (cosmetic).

**Shutdown note (code):** `stage1_refresh_shutdown()` kills **`serialusb-list`** process group on exit; redeploy via rsync/tar + **`make all`** on tablet.

---

## A7: Async Stage 2 provisioning (Termux USB launch)

**Overall status:** **Implementation complete.** **HOST-TESTED** + **Termux unit tests PASS** (2026-12-31). **Interactive USB provisioning: USER-VERIFIED PASS** (2026-12-31, batch `interactive-20261231T084326Z-10673`) — permission dialog **even via SSH**, **`ptyserial`** ran (pid **10898**, ~2+ min), **`PTY_SLAVE=/dev/pts/2`** in launcher log. **`GET_STATUS`** stays **`bridge_starting`** until **A8** (not a re-provision loop). **G1-R** remains **OPEN** (no **REGISTER_BRIDGE** / **PTY active** in IPC).

**Scope:** Stage 2 provisioning per [A2 LIST_PORTS / state machine](versioning_plan_v5_0A_done.md#manager-device-state-machine-a2). **Excludes A8:** no **REGISTER_BRIDGE** / **BRIDGE_READY** / **GOODBYE**; no fabricated **`pty_path`**; **`summary.active`** stays **0**.

### A7-A — Async infrastructure

| Item | Status |
|------|--------|
| `LIST_PORTS` `provision=true` returns immediately | **HOST-TESTED** |
| `provision=false` unchanged | **HOST-TESTED** |
| CDC-ACM **candidate** gating only | **HOST-TESTED** |
| `provision_batch` dedupe (denied/failed/in-flight) | **HOST-TESTED** |
| Stage 1 merge preserves in-flight rows | **IMPLEMENTED** |
| GET_STATUS / LIST_PORTS diagnostics (`pending`, `denied`, `failed`) | **HOST-TESTED** |
| Mock launcher + `manager_a7_test` | **HOST-TESTED** |

### A7-B — `termux-usb -e` integration

| Item | Status |
|------|--------|
| argv launch: `termux-usb -r -e <abs_ptyserial> <usb_path>` | **IMPLEMENTED** (2026-12-31 fix) |
| Config env vars (see `manager/README.md`) | **IMPLEMENTED** |
| Tablet build (`make clean all test`) | **PASS** (2026-12-31, after fix) |
| Interactive USB / **ptyserial** on tablet | **USER-VERIFIED PASS** (2026-12-31, after **`-r`** fix) |

**Root cause (2026-12-31):** Manager spawned **`termux-usb -e` only**. Per **`$PREFIX/bin/termux-usb`**, **`open`** without **`-r`** omits **`--ez request true`**. Termux:API returned **No permission** → wrapper printed **`Permission denied.`** and exited **1** (~1 s). Matches [A1](versioning_plan_v5_0A_done.md#a1-verified-launch-chain-termux-usb--e-ptyserial-usb-path) (**`-r`** before **`-e`**). SSH/nohup did not show a dialog; permission was simply not granted.

**Correction:** Add **`-r`** to launcher argv; capture launcher stdout/stderr in **`$STATE_DIR/provision_launcher_last.log`**.

**Actual invocation (production path):**

```text
execv(ANDROID_USB_SERIAL_TERMUX_USB,
      { "termux-usb", "-r", "-e", <abs_ptyserial>, <validated /dev/bus/usb/... path>, NULL })
```

Child sets **`LD_LIBRARY_PATH`** from **`ANDROID_USB_SERIAL_BRIDGE_LIB_DIR`**; validates **`usb_path`** (prefix + alphanumeric/`/` only). Does **not** open USB FD in manager.

### A7-C — Launcher supervision, timeouts, shutdown

| Item | Status |
|------|--------|
| Track launcher PID per device row | **IMPLEMENTED** |
| **`waitpid(launcher_pid, WNOHANG)`** only (not **`waitpid(-1)`**, not bridge PID) | **HOST-TESTED** |
| Launcher exit → **failed** (no **PTY active** without A8) | **HOST-TESTED** |
| Auth pending **120 s** → **authorization_denied** | **IMPLEMENTED** (A2); short override in tests |
| Bridge starting **180 s** without registration → **failed** | **HOST-TESTED** (env override **1 s**) |
| USB unplug during provision → **disconnected**, kill launcher PGID | **HOST-TESTED** |
| SIGINT/SIGTERM → `provision_shutdown()` before Stage 1 teardown | **IMPLEMENTED** |
| A6-A/B/C regression | **HOST-TESTED** |

### Provisioning state transitions (GET_STATUS)

| State | When |
|-------|------|
| `candidate` | Stage 1 CDC-ACM pass |
| `authorization_pending` | Brief window before successful **`fork`** |
| `bridge_starting` | Manager owns launcher; awaits **A8** registration |
| `authorization_denied` | Auth timeout **120 s** (same batch suppresses re-prompt) |
| `failed` | Launcher exec/exit, bridge-starting timeout, or exit before registration |
| `disconnected` | Path absent from Stage 1 (unplug); **`last_error`** `usb_unplugged` |

No **`authorized`** / **`pty_active`** / **`stale`** rows in **A7**.

### Files changed (`android_usb_serial/manager`)

| File | Role |
|------|------|
| `src/provision.c`, `include/provision.h` | Batch queue, spawn, reap, timeouts, shutdown |
| `src/device_state.c`, `include/device_state.h` | A2 provision states, merge on Stage 1 refresh |
| `src/ipc_v1.c`, `include/ipc_v1.h` | LIST_PORTS diagnostics; provision hook |
| `src/ipc_server.c`, `src/main.c` | `provision_tick` / init / shutdown |
| `tests/a7_provision_test.c`, `tests/mock_provision_launcher.sh` | A7 host tests |
| `scripts/a7-interactive-provision-test.sh` | Tablet-local interactive USB test |
| `Makefile`, `README.md` | Build + env documentation |

### A7 interactive USB test (tablet terminal)

**Purpose:** One **`LIST_PORTS` `provision=true`** per run; observe permission UI, **`ptyserial`**, and manager state. (2026-12-31: dialog **did** appear when command was run over **SSH** into interactive bash — do not assume SSH always blocks UI.)

**Deploy:** `~/experiments/a7-manager-20261231/manager` (includes fix + script).

**User command (run on tablet in Termux, CPX connected, screen unlocked):**

```bash
~/experiments/a7-manager-20261231/manager/scripts/a7-interactive-provision-test.sh
```

Uses isolated **`~/experiments/a7-manager-20261231/run-interactive`** and **`state-interactive`** (not production **`~/.android_usb_serial/run`**). Shuts down only the manager instance it started.

**Expected if working (A7 scope):** **`bridge_starting`** or **`termux-usb` / `ptyserial`** in **`ps`**; optional permission dialog; **`provision_launcher_last.log`** not `Permission denied.`; **`ports:[]`** still normal without **A8**.

**Failure diagnostics:** **`failed`** + **`launcher_exit_1`**; log shows **`Permission denied.`** (deny or no UI); **`authorization_denied`** after 120 s; no CPX **`candidate`** (Stage 1).

**User run (2026-12-31T08:43:26Z):** Log `~/experiments/a7-manager-20261231/a7-interactive-20261231T084326Z.log`. Manager **10687**; **`provision_batch`** `interactive-20261231T084326Z-10673`. User **approved** USB permission dialog.

| Observation | Result |
|-------------|--------|
| CPX **`candidate`** | **PASS** — `/dev/bus/usb/001/002`, **0x239A/0x8018** |
| Single **`provision=true`** | **PASS** |
| **`bridge_starting`** in **`pending`** / **GET_STATUS** | **PASS** — stable from **08:43:33Z** (no second launch) |
| **`ptyserial`** in **`ps`** | **PASS** — pid **10898**, ~**02:11** CPU time by poll 26 |
| **`provision_launcher_last.log`** | **PASS** — **`PTY_SLAVE=/dev/pts/2`**, CDC-ACM attach (not **`Permission denied.`**) |
| **`LIST_PORTS` `ports:[]`** | **Expected** without **A8** |
| Manager **PING** during polls | **PASS** |
| Script end message | **PROVISION PARTIAL SUCCESS (A7)** |

**“Cycling” clarification:** The test script **polls every 5 s for up to 130 s** (26 lines of similar output). That is **not** the manager re-requesting USB permission or spawning a new launcher. With one batch, **`bridge_starting`** + **`summary.pending:1`** correctly **hold** while **`termux-usb -e`** / **`ptyserial`** run; IPC state does **not** move to **`pty_active`** until **A8** **`BRIDGE_READY`**. If the **permission dialog** itself appeared more than once, that was **not** observed in logs (only one provision request) — report separately if it recurs on a future run.

**Status:** **Interactive USB test — USER-VERIFIED PASS** (A7 launch path). **A7 milestone (Stage 2 provision):** **accepted for implementation**; **G1-R** still **OPEN**.

### Host build / test (2026-12-31, macOS)

`cd android_usb_serial/manager && make clean all test` → **PASS** (**A6-A** through **A7**).

### Tablet validation (2026-12-31, agent, `ssh android-tablet`)

**Deploy tree:** `~/experiments/a7-manager-20261231/manager` (tar from host; no source edits).

**Build/test:** `cd ~/experiments/a7-manager-20261231/manager && export TMPDIR=$PREFIX/tmp && make clean all test` → **PASS** (A6-A/B/C + A7; clang **21.1.8**, **aarch64**).

**Isolated runtime (not production):**

| Variable | Path |
|----------|------|
| `ANDROID_USB_SERIAL_RUN_DIR` | `~/experiments/a7-manager-20261231/run-live` |
| `ANDROID_USB_SERIAL_STATE_DIR` | `~/experiments/a7-manager-20261231/state-live` |
| `ANDROID_USB_SERIAL_SERIALUSB_LIST` | `~/experiments/serialusb-a4t/serialusb-list` |
| `ANDROID_USB_SERIAL_PTYSERIAL` | `~/experiments/android_usb_serial-zombiefix-20261230/bridge/ptyserial` |
| `ANDROID_USB_SERIAL_BRIDGE_LIB_DIR` | `~/experiments/android_usb_serial-zombiefix-20261230/bridge/bin` |
| `ANDROID_USB_SERIAL_TERMUX_USB` | `$PREFIX/bin/termux-usb` |

Production **`~/.android_usb_serial/run/`** was **not** used as `RUN_DIR` (pre-existing files may remain from earlier user sessions; this run did not start the manager there).

**Full transcript:** `~/experiments/a7-manager-20261231/validation-20261231.log`  
**Manager stderr:** `~/experiments/a7-manager-20261231/manager.stderr.log`

**Commands (abbreviated):**

```bash
cd ~/experiments/a7-manager-20261231/manager
export ANDROID_USB_SERIAL_RUN_DIR=~/experiments/a7-manager-20261231/run-live
export ANDROID_USB_SERIAL_STATE_DIR=~/experiments/a7-manager-20261231/state-live
# … env as in table …
./bin/android_usb_serial_manager &   # pid 8648 @ 08:35:37Z
# Python unix-socket IPC: PING, GET_STATUS, LIST_PORTS
kill -TERM 8648   # → shutdown complete
```

**Pre-provision smoke (PASS):**

| Step | Result |
|------|--------|
| **PING** | `ok:true`, `manager_version` **0.1.0**, `uptime_sec` **4** |
| **GET_STATUS** | One device `/dev/bus/usb/001/002`, **0x239A/0x8018**, **`candidate`**, `summary.pending` **0** |
| **LIST_PORTS** `provision=false` | `ports:[]` |

**CPX / Stage 1:** `serialusb-list` and manager **GET_STATUS** agree — CPX present at `/dev/bus/usb/001/002` (**PASS** classification path).

**Single `LIST_PORTS` `provision=true`:**

- **`provision_batch`:** `a7-tablet-20261231T0834Z-1798706137` (one request only).
- **Immediate response (T0 ≈ 08:35:46Z):** `ports:[]`, echoed batch, **`pending":[{"state":"bridge_starting",…}]`** — manager did not block IPC.
- **~1 s later (08:35:47Z):** **GET_STATUS** → **`failed`**, **`last_error`:** `launcher_exit_1`; **`summary.pending`:** **0**.
- **Monitoring 08:35:51Z–08:37:58Z (25×5 s):** **PING** remained **`ok:true`** (uptime **14→141** s) — manager responsive while failed state held.
- **`ps`:** No **`termux-usb`**, **`termux-callback`**, or **`ptyserial`** observed after launcher exit (launcher exited before bridge descendants appeared).
- **Manager stderr** (after `ready`): line **`Permission denied.`** (likely Termux:API / launcher child on shared stderr).
- **120 s authorization timeout:** **NOT REACHED** (failure in ~1 s, not **authorization_denied**).
- **`ports:[]` throughout:** expected without **A8** — **not** scored as provisioning IPC failure.

**Shutdown:** **SIGTERM** pid **8648** → stderr **`shutting down`** + **`shutdown complete`** (~100 ms) — **PASS**.

**Validation checklist (this run):**

| # | Item | Result |
|---|------|--------|
| 1 | Deploy to new experiment dir | **PASS** |
| 2 | `make clean all test` on tablet | **PASS** |
| 3 | Isolated run + state dirs | **PASS** |
| 4 | PING / GET_STATUS / LIST_PORTS `provision=false` first | **PASS** |
| 5 | CPX CDC-ACM **candidate** | **PASS** |
| 6 | Exactly one `provision=true` + unique batch | **PASS** |
| 7a | Manager responsiveness during/after provision | **PASS** |
| 7b | GET_STATUS transitions | **PASS** (`candidate` → `bridge_starting` → `failed`) |
| 7c | Launcher PID / exit | **PASS** (supervision observed exit **1** → `launcher_exit_1`; PID not captured in log before reap) |
| 7d | Android USB permission UX | **NOT TESTED** / **FAIL** (no grant dialog observed; immediate **Permission denied.** / exit **1**) |
| 7e | **ptyserial** started | **FAIL** (never in process list) |
| 7f | Launcher vs **ptyserial** ordering | **PASS** (launcher exited before any **ptyserial**) |
| 8 | Wait up to auth timeout without re-prompting | **NOT TESTED** (terminal **failed** at ~1 s) |
| 9 | Empty **`ports[]`** not misread as IPC failure | **PASS** (documented) |
| 10 | Clean manager shutdown | **PASS** |
| 11 | Transcript + timing recorded | **PASS** |
| 12 | Plan updated | **PASS** |

**Historical (pre-fix SSH run):** See checklist below — **`launcher_exit_1`** / **`Permission denied.`** before **`-r`** fix; retain for comparison only.

## A8 — Bridge registration, PTY lifecycle, unplug / stale / restart (implementation)

**Overall status:** **USER-VERIFIED PASS** (2026-12-31, tablet Termux, isolated **`~/experiments/a8-manager-20261231/`**). **HOST-TESTED** + **Termux `make clean all test`** on same tree. **G1-R** partially closed — see matrix below (restart / forced **SIGTERM** still open).

### A8 subtask status

| Subtask | Scope | Status |
|---------|--------|--------|
| **A8-A** | Bridge IPC client (`manager_ipc.c`) + **ptyserial** hooks | **DONE** |
| **A8-B** | Manager **`bridge_registry`** — hello, **REGISTER_BRIDGE**, **BRIDGE_READY**, **GOODBYE** | **DONE** |
| **A8-C** | **`GET_STATUS`** / **`LIST_PORTS` `ports[]`** + **`summary.active`** | **DONE** |
| **A8-D** | Socket disconnect → **10 s** grace → **stale**; launcher exit does not clobber registered bridge | **DONE** (host) |
| **A8-E** | USB unplug → **SHUTDOWN_BRIDGE** push + clear registration; manager shutdown broadcasts **SHUTDOWN_BRIDGE** | **USER-VERIFIED** unplug teardown (see below); **SHUTDOWN_BRIDGE** push not log-verified |
| **A8-F** | Manager restart / orphan adoption / **30 s** reconcile | **PARTIAL** (identity + **REGISTER_BRIDGE** reuse rules; full restart tablet test **NOT TESTED**) |

### Files changed (`android_usb_serial`)

**Manager:** `include/bridge_registry.h`, `include/device_state.h`, `include/ipc_json.h`, `src/bridge_registry.c`, `src/device_state.c`, `src/ipc_json.c`, `src/ipc_server.c`, `src/ipc_v1.c`, `src/provision.c`, `src/main.c`, `Makefile`, `tests/a8_bridge_test.c`, `scripts/a8-interactive-bridge-test.sh`

**Bridge:** `examples/manager_ipc.c`, `examples/manager_ipc.h`, `examples/ptyserial.cpp`, `Makefile`

### Architecture (brief)

- **ptyserial** (post-**`forkpty`**, after USB attach for **BRIDGE_READY**): Unix socket → **`hello` / `role: bridge`** → **REGISTER_BRIDGE** (real **`pty_path`**, **`(bridge_pid, bridge_starttime)`**) → **BRIDGE_READY** → main loop polls for **SHUTDOWN_BRIDGE** → **GOODBYE** on exit.
- **Manager:** persistent bridge slots on **`ipc_server`**; only **BRIDGE_READY** + live socket exports **`ports[]`**; **provision.c** ignores launcher exit when **`registration_id`** set or **pty_active**.

### Host tests (2026-12-31)

```text
cd android_usb_serial/manager && make clean all test
```

**PASS:** **A6-A/B/C**, **A7**, **A8** (`inproc_register_ready_list`, `reject_bad_identity`, `integration_manager_socket`, `grace_stale`).

### Termux build (tablet 2026-12-31)

**`~/experiments/a8-manager-20261231/`** — **`manager` `make clean all test`** **PASS**; **`bridge` `make ptyserial`** with **`manager_ipc`**. Launcher: **`bin/ptyserial-launch.sh`** (sets **`ANDROID_USB_SERIAL_RUN_DIR`** / **`MANAGER_SOCK`** for **termux-callback**). Tablet fixes: **`/proc` starttime** field-20 parse; manager IPC **fd ≥ 100**; **`bridge_registry_is_port_exportable`** match by **`registration_id`**.

### Interactive CPX — USER-VERIFIED (2026-12-31)

| Run | Evidence |
|-----|----------|
| **`a8-interactive-20261231T094043Z.log`** | Batch **`interactive-20261231T094043Z-18530`**; poll **1** ~**6 s** after provision |
| **GET_STATUS** | **`pty_active`**, **`registration_id` `0d94936a-f7ba-4b4f-8cbb-ad7ab84ff1dd`**, **`pty_path` `/dev/pts/2`**, **`summary.active`: 1**, **`pending`: 0** |
| **LIST_PORTS** | **`ports[]`** with **`0x239A`/`0x8018`**, **`bridge_pid` 18654**, **`bridge_starttime` 37679929**, **`registered_at`** |
| **Unplug** (prior run same session, polls 17–19) | **`disconnected`**, **`last_error` `usb_unplugged`**, registration cleared, **`active`: 0**, **`ports[]`** empty |

Command (Termux, CPX connected):

```bash
export ANDROID_USB_SERIAL_SERIALUSB_LIST=~/experiments/serialusb-a4t/serialusb-list
bash ~/experiments/a8-manager-20261231/manager/scripts/a8-interactive-bridge-test.sh
```

**Note:** `kill -TERM $(cat …/manager.pid)` may print **`cat: … No such file`** when **`run/`** was already cleared — harmless.

### G1-R criteria 4–8 (runtime acceptance)

| # | Criterion (from archive) | Status |
|---|--------------------------|--------|
| 4 | End-to-end **REGISTER_BRIDGE** / **BRIDGE_READY** / **GOODBYE** on tablet | **PARTIAL** — register + ready **PASS**; orderly **GOODBYE** not isolated |
| 5 | **PTY active** in **LIST_PORTS**; **`summary.active`** | **PASS** (user run **09:40:49Z**) |
| 6 | Persistent socket liveness / **10 s** grace / **stale** | **PARTIAL** (host **`grace_stale`**; tablet disconnect-after-unplug **PASS**) |
| 7 | Unplug + manager shutdown / restart adoption | **PARTIAL** — unplug **PASS**; manager restart / orphan adoption **NOT TESTED** |
| 8 | Safe **SIGTERM** via **`(pid, starttime)`** | **NOT TESTED** |

**G1-R (historical A8 matrix):** Superseded by [G1-R closure](#g1-r--runtime-lifecycle-validation-closed-2026-12-31) below.

### Deviations

- **`devices.json` reload** on manager restart remains minimal (Stage 1 refresh reconciles USB presence); orphan **REGISTER_BRIDGE** matches **`(pid,starttime)`** + **`pty_path`** per A2.
- Host tests use **`ANDROID_USB_SERIAL_TEST_SKIP_IDENTITY=1`** when **`/proc`** starttime is unavailable (Linux/Android production paths use real **`identity_ok`**).
- **LIST_PORTS** omits top-level **`summary`** (per A2 schema); **`summary.active`** is on **GET_STATUS** only.

### Remaining **A9** prerequisites

- **`serial-discovery`** Android patch (**A9**) consuming **IPC v1** **`LIST_PORTS`** (A8 CPX path **verified** above).

### Deviations from A2

- Manager passes **`-r`** on the same argv as **`-e`** (equivalent to A1 **`termux-usb -r`** then **`-e`**, single process). Optional future split into two launcher phases for clearer **authorization_pending** state.
- Transient **`authorized`** state omitted; **authorization_pending** → **bridge_starting** on successful launcher **fork**.

---

## G1-R — Runtime lifecycle validation (CLOSED 2026-12-31)

**Gate status:** **G1-R CLOSED** (criteria **4–8**) for manager/bridge supervision. **Criterion 5** unchanged — still **USER-VERIFIED** from A8 (**2026-12-31** CPX run). Automated validation tree: **`~/experiments/g1r-validation-20261231/`** (does not modify A7/A8 baselines or `~/.android_usb_serial`).

### Acceptance matrix (criteria 4–8)

| # | Criterion | Status | Evidence |
|---|-----------|--------|----------|
| **4** | **REGISTER_BRIDGE** / **BRIDGE_READY** / **GOODBYE** (+ **SHUTDOWN_BRIDGE** delivery) | **PASS** | Mock: **`g1r_shutdown_goodbye_e2e`** (`shutdown_received`, `goodbye_sent`); **`ipc_server`** shutdown drain. **USER-VERIFIED** CPX **`g1r-interactive-shutdown-20261231T105641Z`**: batch **`g1r-shutdown-20261231T105641Z-24930`**, poll 2 **`pty_active`**, **`registration_id` `78900022-518f-4ebc-977c-7a39a7c6da74`**, **`/dev/pts/2`**, manager **SIGTERM** (script `shutdown` mode). A8 inproc **GOODBYE** (**`a8_bridge_test`**). |
| **5** | **PTY** in **LIST_PORTS** / **`summary.active`** | **PASS** (unchanged) | USER-VERIFIED A8 **`a8-interactive-20261231T094043Z.log`** — `/dev/pts/2`, `summary.active: 1`. |
| **6** | Socket liveness, **10 s** grace, **stale** | **PASS** | Host **`grace_stale`** + **`g1r_grace_reconnect`**; Termux same suite; unplug USER-VERIFIED A8 (`usb_unplugged`, empty `ports[]`). |
| **7** | Unplug, manager shutdown, restart / orphan adoption | **PASS** | Unplug: A8 USER-VERIFIED; graceful shutdown + **SHUTDOWN_BRIDGE**: criterion **4**; unexpected manager exit + adopt: **`g1r_restart_adoption`** (SIGKILL manager, **`devices.json`** reload, mock bridge reconnect). |
| **8** | Safe signal via **`(pid, starttime)`** | **PASS** | **`reject_bad_identity`** (Termux + host); **`ipc_linux_signal_if_identity`** + **`g1r_identity_signal`** on Termux (**/proc**); wrong starttime sends **no** signal; reaped PID → **-2**. |

### Corrective changes (minimal)

| Area | Change |
|------|--------|
| **`device_state_load` / `save`** | Persist and restore bridge registration fields for manager restart (**was no-op load**). |
| **`ipc_server`** | Shutdown phase polls until **SHUTDOWN_BRIDGE** written (or **30 s**), not immediate close. |
| **`ipc_linux_signal_if_identity`** | G1-D ordered checks: liveness → starttime match → signal. |
| **Tests** | **`g1r_lifecycle_test`**, **`mock_g1r_bridge`**, isolated **`ANDROID_USB_SERIAL_STATE_DIR`** in **`test_common`**. |

### Commands / logs

```bash
# Host
cd android_usb_serial/manager && make clean all test

# Tablet (isolated tree)
cd ~/experiments/g1r-validation-20261231/manager && make clean all test
./bin/manager_g1r_test
```

### Optional CPX interactive (user, Termux app)

`manager/scripts/g1r-interactive-lifecycle-test.sh` — modes **`shutdown` \| `liveness` \| `restart` \| `unplug`**; **one** `provision=true` per run; uses **`G1R_EXPERIMENT_DIR`**.

**USER-VERIFIED `shutdown` (2026-12-31, Termux local):** Log **`~/experiments/g1r-validation-20261231/g1r-interactive-shutdown-20261231T105641Z.log`** — CPX **`0x239A`/`0x8018`**, **`bridge_starting` → `pty_active`** ~3 s, **`summary.active`: 1**, manager graceful **SIGTERM** after bridge registered. Confirms real **ptyserial** + G1-R tree (not A8 experiment path).

### Limitations

- Explicit **GOODBYE** / **SHUTDOWN_BRIDGE** line capture from **ptyserial** stderr on CPX **shutdown** run not required in log transcript; mock e2e proves delivery; user **shutdown** run confirms register/ready + manager **SIGTERM** with live bridge.
- **PID reuse** after long delay: mitigated by starttime check; not proven beyond test window.
- **A8-H** migration not performed; **A9** may start after this **G3-D** closure (**A8** IPC available).

---

## G3-D — Design sign-off (CLOSED 2026-12-31)

**Gate:** Android **`serial-discovery` 1.5.2** adapter design frozen for **A9** implementation. **No Go/C patch applied** in this pass; **G3-R** remains **OPEN** until **A9/A10** build/runtime proof.

**Authoritative archive:** [Gate G3](versioning_plan_v5_0A_done.md#gate-g3-android-serial-discovery-compatibility), [minimal patch strategy](versioning_plan_v5_0A_done.md#serial-discovery-android-patch-minimal), [A2 IPC v1](versioning_plan_v5_0A_done.md#ipc-design-a2-contract-v1), [async authorization](versioning_plan_v5_0A_done.md#asynchronous-authorization-stage-23--a2-contract).

### Pinned upstream revision (inspected)

| Item | Value |
|------|--------|
| Repository | **`github.com/arduino/serial-discovery`** |
| Release tag | **`v1.5.2`** → **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** (`git ls-remote` on tag; no clone/fetch) |
| Handler dependency | **`github.com/arduino/pluggable-discovery-protocol-handler/v2 v2.2.1`** (`go.mod` @ pinned commit) |
| Local checkout on Mac host | **None** — source read at pinned revision (read-only HTTP + archive citations) |
| Tablet experiment note | Short hash **`fcbd39a`** in A8-H inventory matches full pin |

**Relevant upstream files (v1.5.2 @ pin):** `main.go` (`SerialDiscovery.StartSync` / `Stop` → `sync.Start` + context cancel); `sync/sync.go` (`processUpdates`, `portListHas`, `toDiscoveryPort`); `sync/sync_linux.go` (linux enumerator + uevent — selected today under **`GOOS=android`** per Go **linux∪android** tag rules); `sync/sync_default.go` (`//go:build !linux && !windows && !darwin && !freebsd` — excluded on android); `sync/sync_windows.go`, `sync/sync_bsd.go` (unchanged).

**Source layout note:** Upstream **`sync_linux.go`** has **no** explicit `//go:build` line — selection uses the **`_linux.go`** filename suffix **and** treats **`GOOS=android`** as **`linux`** for tag purposes ([v5_0 corrected conclusion](versioning_plan_v5_0.md)). **A9** must add an explicit **`//go:build linux && !android`** constraint (after license header, not literally “line 1”) so android stops compiling the udev path.

### Platform build-tag decision (planned A9 diff)

| File | Upstream | Planned |
|------|----------|---------|
| `sync/sync_linux.go` | `_linux.go` (+ implicit `linux`) | Add **`//go:build linux && !android`** |
| `sync/sync_android.go` | *(missing)* | **`//go:build android`** — export **`Start(ctx, eventCB, errorCB) error`** |
| `sync/sync.go` | shared | **Unchanged** — reuse **`processUpdates`** / **`toDiscoveryPort`** |
| Other `sync_*.go` | OS-specific | **Unchanged** |

**Verification (design):** **`GOOS=linux`** desktop → **`sync_linux.go` only** for `Start`. **`GOOS=android`** → **`sync_android.go` only**; no duplicate `Start` symbol. **`sync_default.go`** stays excluded on android (still satisfies `linux` tag → `!linux` false).

### Pluggable-discovery protocol reuse (no new protocol)

**Handler v2.2.1** ([archive table](versioning_plan_v5_0A_done.md#pluggable-discovery-protocol-handler-v2221--matches-serial-discovery-gomod)): **HELLO**, **START** / **START_SYNC**, **LIST**, **STOP**, **QUIT**. **`serial-discovery`** implements **`StartSync`** / **`Stop`** in `main.go` only.

| Concern | Linux today | Android design |
|---------|-------------|----------------|
| **START_SYNC** | `sync.Start` spawns goroutine, returns **`nil`** quickly | Same — IPC poll goroutine; **must not** block on USB UI |
| **STOP_SYNC / STOP** | `Stop()` → `cancel()` on sync context | Same — stop poll; bridges **unaffected** ([A2 lifecycle](versioning_plan_v5_0A_done.md#bridge-and-discovery-independence)) |
| Events | `eventCB("add"\|"remove", port)` via **`processUpdates`** | Same callbacks; ports from manager **`ports[]`** |
| **LIST** | Cached ports after **START** (handler rules) | Unchanged handler path; CLI **`board list`** uses **START_SYNC** + **watchersCache** (A1), not discovery **LIST** |
| Port shape | **`toDiscoveryPort`**: `Address` = device path, **`serial`**, **`vid`/`pid`** `0x` strings | Map manager **`pty_path`** + **`vid`/`pid`** into same shape |
| Errors | **`errorCB(string)`** | Manager down / IPC parse errors → **`errorCB`**; no indefinite block |

**A9 must not** introduce a new discovery protocol or change **`main.go`** handler registration.

### A2 IPC v1 compatibility (A8 manager — source inspected)

**Socket:** `$HOME/.android_usb_serial/run/manager.sock` (`manager_resolve_run_dir` + bind in `runtime_paths.c` / `main.c`; override **`ANDROID_USB_SERIAL_RUN_DIR`**).

**Client role:** NDJSON request/response on stream socket; **`ipc_version`: 1**; connect timeout **2 s**; per-request server ceiling **30 s** ([A2](versioning_plan_v5_0A_done.md#ipc-design-a2-contract-v1)) — **`LIST_PORTS`** must return without blocking on permission UI.

**`LIST_PORTS` implementation (A8):** `ipc_dispatch_client_request` → `ipc_format_list_ports_ok` in `ipc_v1.c`:

- **`provision: true`** → `stage1_refresh_kick()`, `provision_request_batch(batch)`, `provision_tick()` then snapshot — **non-blocking** for dialogs.
- **`ports[]`:** only **`DS_PTY_ACTIVE`** and **`bridge_registry_is_port_exportable(registration_id)`** (live bridge socket + **`pty_accessible`** in `bridge_registry.c`).
- Diagnostics: optional **`pending`**, **`denied`**, **`failed`** when **`provision`** path used; **`provision_batch`** echoed or generated (`batch-<time>`).

**Android discovery client (A9 design):**

1. Connect **`manager.sock`** as IPC **client** (not bridge hello).
2. **`LIST_PORTS`** with **`provision: true`** once per **START_SYNC** session; stable client **`provision_batch`** (UUID) for the session per A2 batch suppression.
3. Follow-up polls **`provision: false`** (exportable PTYs only; avoids duplicate permission prompts).
4. Parse **`result.ports[]`**; treat **`ok: false`** / malformed JSON as transient errors ( **`errorCB`**, limited rate).
5. Use **`pending`/`denied`/`failed`** for logging/diagnostics only — **do not** fabricate **`add`** events for non-exportable rows.

**Blockers:** **None** — wire format and A8 behavior match archived G3 IPC table.

### Port identity and metadata mapping

| IPC / manager field | Role | Discovery / event use |
|---------------------|------|------------------------|
| **`pty_path`** | Active PTY device node | **`discovery.Port.Address`** and **`AddressLabel`** — stable for **add/remove** while bridge active |
| **`vid` / `pid`** | Stage 1 / persisted metadata | **Properties** — strings already **`0x…`** in IPC JSON; match **`toDiscoveryPort`** |
| **`usb_path`** | Stage 1 routing key; **not stable across replug** | **Do not** use as serial **Address**; optional internal correlate only |
| **`registration_id`** | Bridge **instance** UUID | **Do not** use as permanent physical-device ID or dedupe key across replugs |
| **`bridge_pid` / `bridge_starttime`** | G1 identity | Not exported to Arduino port properties |

**Event deduplication:** Mirror **`portListHas`** / **`processUpdates`** — compare **`Address` + `Protocol` (`serial`)**; **`remove`** when **`pty_path`** drops from exportable set (unplug, stale, shutdown). Reconnect after replug → new **`usb_path`** / **`registration_id`** → new **`pty_path`** → new **`add`** (correct).

**Do not fabricate:** serial number, manufacturer, or **`/dev/tty*`** aliases — only fields manager already supplies.

### Polling and provisioning model (A9)

| Rule | Design |
|------|--------|
| **START_SYNC** | `sync.Start` returns after starting goroutine (**same** as linux `sync_linux.go` structure) |
| Initial call | **`LIST_PORTS` `provision: true`** + session **`provision_batch`** → async Stage 2 per [async flow](versioning_plan_v5_0A_done.md#asynchronous-authorization-stage-23--a2-contract) |
| Poll loop | Background ticker on **`ctx`**; default interval **3 s** (A2 specifies manager timeouts, not discovery poll — conservative **2–5 s** band) |
| Steady polls | **`provision: false`** |
| **STOP** | Context cancel → exit goroutine; close socket |
| **add** burst | First poll: **`add`** for each current **`ports[]`**; later **`add`** when bridge reaches **PTY active** |
| **remove** | Port absent from exportable **`ports[]`** or manager restart / socket failure with empty set after prior state |
| Manager restart | Reconnect next poll; transient **`errorCB`**; avoid event storm (emit **`remove`** only on set diff) |
| Permission | First **`provision=true`** may show UI; repeated polls must **not** re-prompt within same **`provision_batch`** (manager `provision.c` batch rules) |

### Preservation constraints (A9 scope)

**No change required (design):** Arduino CLI; pluggable-discovery handler protocol; **`sync.go`** linux/windows/bsd paths; manager IPC schema; **`ipc_v1.c`**; USB→PTY bridge; Termux:API; SerialUSBManager app.

**Intended A9 touch:** `sync/sync_linux.go` build constraint + **new** `sync/sync_android.go` (+ patch artifact **`android_usb_serial/patches/serial-discovery-v1.5.2-android.patch`** — **not** in repo yet; **A9** deliverable, not G3-D blocker).

**Open for G3-R only:** `go.mod` may still pull **`go.bug.st/serial`** on android until link/prune proven at compile time.

### G3-D acceptance matrix

| # | Requirement | Status | Source evidence | Design conclusion |
|---|-------------|--------|-----------------|-------------------|
| 1 | Android vs linux **file selection** documented and sufficient | **PASS** | [Archive build table](versioning_plan_v5_0A_done.md#go-build-selection-goosandroid); `sync_default.go` tag; pin @ `fcbd39a…` | **`linux && !android`** + **`sync_android.go`** necessary and sufficient |
| 2 | **`sync.Start` / `Stop`** + handler callbacks | **PASS** | `main.go` @ pin; `sync_linux.go` async goroutine | Android **`Start`** same signature; **`Stop`** cancels poll |
| 3 | Protocol **HELLO / START / START_SYNC / LIST / STOP / QUIT** (v2.2.1) | **PASS** | [Archive handler table](versioning_plan_v5_0A_done.md#pluggable-discovery-protocol-handler-v2221--matches-serial-discovery-gomod) | Reuse upstream handler; no new commands |
| 4 | CLI **START_SYNC** + **watchersCache** for **`board list`** | **PASS** | [Archive G3](versioning_plan_v5_0A_done.md#gate-g3-android-serial-discovery-compatibility) (A1 arduino-cli source) | Streaming **add/remove** required; **LIST** command not on hot path |
| 5 | **`Stop()`** invokes cancel (android design) | **PASS** | `main.go` `stopSync`; linux proven | Poll goroutine must honor **`ctx.Done()`** |
| 6 | **A2 IPC v1** client: **`LIST_PORTS`**, batch, diagnostics, non-blocking | **PASS** | `ipc_v1.c`, `ipc_dispatch_client_request`, `bridge_registry_is_port_exportable` | Compatible; **A8** satisfies poll contract |
| 7 | Port mapping **`pty_path`** + **vid/pid**; no **`usb_path`** address | **PASS** | [Archive conventions](versioning_plan_v5_0A_done.md#arduino-serial-discovery-conventions-v152--fcbd39ac); `toDiscoveryPort` | Explicit mapping above |
| 8 | Polling + async provisioning model | **PASS** | [Async authorization](versioning_plan_v5_0A_done.md#asynchronous-authorization-stage-23--a2-contract); A2 timing table | **3 s** default poll; **provision** once per session |
| 9 | Minimal patch / desktop preservation | **PASS** | [Minimal patch](versioning_plan_v5_0A_done.md#serial-discovery-android-patch-minimal) | Two-file surface + patch path |
| 10 | Formal **G3-D sign-off** | **PASS** | This section | **No unresolved design blocker** |

**Remaining uncertainty (G3-R, not G3-D):** Android compile/link; desktop **linux** regression after tag change; **A10** protocol/runtime matrix; optional module prune for **`go.bug.st/serial`**.

**Final G3-D status:** **CLOSED** — **A9** may start. **G3-R OPEN.**

---

## A8-H — Termux environment consolidation (planning only)

**Status:** **A8-H PLANNING ONLY** (2026-12-31). **No migration, no tablet mutations, no commits** from this milestone.

**Deliverable:** [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md) — inventory, canonical layout, **test organization (§10A–10B)**, migration **H1→H2→H3→H4-A→H5→H4-B**, **Arduino builtin-tool H3 gate** (**OPEN** until runtime validation — cause in [investigation report](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md)), regression matrix, rollback, open questions.

### Fixed decisions (do not reopen)

| Decision | Rule |
|----------|------|
| Git-derived source | Ultimately **`~/git/`** only (repos currently under `~/arduino-cli/`, `~/experiments/arduino-*-m1*`, partial `~/git/android_usb_serial` → planned relocation) |
| Arduino package discovery | **`directories.data` = target `$HOME`** → **`PackagesDir()` = `~/packages/`** (M1 **`builtin/tools/`** preserved); **not** `directories.data = ~/packages`; **independent** of CLI executable path and **`~/git/`** |
| Source vs install | **`~/experiments/`** retains verified **A7/A8** baselines; production binaries must not depend on experiment paths after H3 |
| Cleanup | Evidence-based **KEEP / INSTALL / ARCHIVE / REVIEW** only — no operational delete in A8-H |

### Verified baselines preserved in plan

- **`~/experiments/a8-manager-20261231/`** — USER-VERIFIED A8 (do not disturb until migration H5).
- **`~/experiments/a7-manager-20261231/`** — A7 baseline.
- **`~/experiments/serialusb-a4t/`** — A4-T transport (fixed receiver path until standardized).

### A11 installation contract (normative; implement in A11 only)

Directory conventions from A8-H are **binding for Code::Blocks Arduino wizard provisioning** on clean Termux:

- All Git checkouts under **`~/git/`**.
- Arduino CLI **`directories.data`** = **absolute target Termux `$HOME`** (parent of **`~/packages/`**); builtin tools under **`~/packages/builtin/tools/`**; provisioning from **any cwd** via **`--config-file`** — not cwd-relative **`"."`** default or **`directories.data = ~/packages`** ([A8-H §5.5](versioning_plan_v5_0A_A8H_cleanup.md#55-historical-baseline-vs-a11-deterministic-configuration)).
- Installed binaries **outside** experiment trees; deterministic manager runtime (**`~/.android_usb_serial/run`** + **`state/`** target).
- Dependencies via established managers (`pkg`, pinned `git` builds, filesystem install into **`~/packages/builtin/tools/`**).
- **Pinned versions** and Android patches (incl. **ctags** regex, **serial-discovery** A9 patch).
- Provisioning **repeatable, idempotent**; detect/preserve existing installs unless explicit upgrade; **rollback** on failure.

**Do not implement wizard provisioning during A8-H.** Full contract: [A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative) (layout + [§15.6 test provisioning](versioning_plan_v5_0A_A8H_cleanup.md#156-test-organization-and-provisioning)).

### Gates unchanged

- **G1-R** — **CLOSED** (2026-12-31); not affected by A8-H paperwork.
- **G3-D** — **CLOSED** (2026-12-31); **G3-R** still **OPEN**; **A9** not blocked by A8-H planning.

---

## Downstream milestones (summary)
- **A6:** **A6-A/B/C done** (singleton, IPC v1 client, Stage 1); **G1-R CLOSED** (2026-12-31).
- **A7:** **USER-VERIFIED** **`termux-usb -r -e`** + **ptyserial** — [interactive test](#a7-interactive-usb-test-tablet-terminal).
- **A8:** **USER-VERIFIED** CPX register/ready/**`LIST_PORTS`** + unplug — [A8 section](#a8--bridge-registration-pty-lifecycle-unplug--stale--restart-implementation); **G1-R** **CLOSED**.
- **A8-H:** Termux consolidation **plan only** — [A8-H section](#a8-h--termux-environment-consolidation-planning-only); **A11 contract** in [cleanup plan §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative).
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
| **G1-D** | **CLOSED** — **A6 unblocked** (design) |
| **Manager** | **A6–A8** implemented; **G1-R** **CLOSED** (2026-12-31) |
| **M1 serial-discovery slot** | Installed; replace at **A10** |
| **adafruit:samd** for CPX FQBN | **TO VERIFY** |

---

## Open uncertainties (short)

- **G3-R:** Android compile + desktop linux regression (**A9/A10**). **A4-T:** broadcast contract, stale-file detection, foreground-service need on Android 16.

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
- **Revised:** 2026-12-30 — **G1-D CLOSED** (design sign-off); **G1-R** open; **A6** unblocked per [G1-D](#g1-d-design-sign-off).
- **Revised:** 2026-12-30 — **A6-A** native manager singleton, shutdown, stale recovery; host + Termux tests **PASS**; see [A6-A](#a6-a-manager-singleton-startup-shutdown-stale-recovery).
- **Revised:** 2026-12-30 — **A6-B** IPC v1 **PING** / **GET_STATUS** / **LIST_PORTS**; host + Termux **`make test`** **PASS**; see [A6-B](#a6-b-manager-ipc-v1-server).
- **Revised:** 2026-12-30 — **A6-C** Stage 1 **`serialusb-list`** + CDC-ACM + **`GET_STATUS`**; see [A6-C](#a6-c-stage-1-metadata-refresh-and-classification).
- **Revised:** 2026-12-31 — User **CPX regression** on tablet: full IPC smoke + clean **SIGINT** shutdown (`shutdown complete`).
- **Revised:** 2026-12-31 — **A7** async provisioning (`provision.c`), launcher supervision, host **`manager_a7_test`** **PASS**; see [A7](#a7-async-stage-2-provisioning-termux-usb-launch).
- **Revised:** 2026-12-31 — **A7 tablet validation** on `~/experiments/a7-manager-20261231/` — **`make clean all test`** **PASS**; live **`provision=true`** → **`launcher_exit_1`** / **`Permission denied.`**; [tablet section](#tablet-validation-2026-12-31-agent-ssh-android-tablet).
- **Revised:** 2026-12-31 — **A7 fix:** **`termux-usb -r -e`** + **`provision_launcher_last.log`** + **`a7-interactive-provision-test.sh`**; interactive USB test **PENDING**.
- **Revised:** 2026-12-31 — **User interactive A7 PASS** — permission via SSH/bash; **ptyserial** **10898**, **PTY `/dev/pts/2`**; stable **`bridge_starting`** (A8 required for **`pty_active`**).
- **Revised:** 2026-12-31 — **A8** bridge IPC + **`bridge_registry`**; host **`make test`** **PASS**; **`a8-interactive-bridge-test.sh`**; CPX runtime **PENDING**.
- **Revised:** 2026-12-31 — **User interactive A8 PASS** — **`pty_active`** + **`LIST_PORTS` `/dev/pts/2`** (batch **`interactive-20261231T094043Z-18530`**); unplug → **`disconnected`**; experiment **`a8-manager-20261231`**.
- **Revised:** 2026-12-31 — **G3-D CLOSED** — Android **serial-discovery 1.5.2** design sign-off (@ `fcbd39a…`); **G3-R** remains **OPEN**; see [G3-D](#g3-d--design-sign-off-closed-2026-12-31).
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md)
- **References:** [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md)