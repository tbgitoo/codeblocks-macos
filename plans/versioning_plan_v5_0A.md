# Android Arduino Wizard v5.0A

## Executive summary

v5.0A is a **focused companion** to [versioning_plan_v5_0.md](versioning_plan_v5_0.md). It addresses the **current Android serial-discovery blocker** after M1 builtin-tool work:

```text
Error starting discovery:
Cannot START_SYNC:
Error while enumerating serial ports:
open /dev: permission denied
```

**Goal:** Make **Arduino CLI** discover and use **bridge-owned POSIX PTYs** (`/dev/pts/N`) on Termux/Android **without** Linux-style `/dev` enumeration, while preserving the **verified USB→PTY bridge** (Hello World / ping→pong), **unchanged Arduino CLI**, and **unchanged pluggable-discovery protocol**.

**Architectural stance (Android-specific):** Serial discovery on Android is **not purely passive**. The manager may **actively provision** serial ports (permission + bridge + PTY) **before** reporting them. Therefore:

```text
arduino-cli board list --format json
```

may legitimately **trigger Android USB permission dialogs** when supported serial candidates are connected but not yet authorized. This is **intentional**, not a design defect.

**Primary deliverables (future implementation, not this task):**

1. Repository **`tbgitoo/android_usb_serial`** - The repo exists, as a sister folder to the present repo — singleton **manager** (Stages 1–2), **IPC**, **bridge supervision**, preserved **Termux-serial-tty** bridge behavior.
2. **`tbgitoo/android_usb_serial`** — authoritative home for manager, IPC, bridge integration, and **`patches/serial-discovery-v1.5.2-android.patch`** (single patch copy; no duplicate authoritative patch in Code::Blocks repo).
3. Stage 3 patch targets upstream **`arduino/serial-discovery` v1.5.2** @ **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`**; built/installed as builtin **`serial-discovery`** only.
4. **Termux:API detailed enumeration** (Stage 1) — required before CDC classification (**Gate G2**).
5. Native install path: **`$HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery`** (name/version unchanged).

** Repo policies **

Edits in this repo (codeblocks_macos) and in the sister repo android_usb_serial. No commits.

The Termux-serial-tty repo (`tbgitoo/Termux-serial-tty`), which is also a sister folder to the present repo, provides a reference implementation of the pty bridge.

**Implementation gates (must close before dependent work):**

| Gate | Blocks | Status |
|------|--------|--------|
| **G1** Termux process ownership / supervision | **A6–A8** manager supervision | **OPEN** — A1 source chain verified; **runtime tree + liveness/shutdown** evidence required |
| **G2** Permission-free USB metadata | **A5**, **A7+** | **OPEN** until **A4** runtime validation |
| **G3** Android `serial-discovery` patch surface + protocol | **A9** implementation | **PARTIAL** — source + CLI **START_SYNC** documented (A1); Android build **A9** |

**Status of this document:** PLANNING ONLY. No implementation, builds, tablet operations, or git commits.

---

## Relationship to v5.0

| v5.0 milestone | Role | What v5.0A enables |
|----------------|------|-------------------|
| **M1** (builtin tools) | **Prerequisite (largely complete)** | Supplies native **`serial-discovery@1.5.2`** binary slot and build precedent (M1-F/G). |
| **M2** (CLI init) | **Partially unblocked** | Removes **`START_SYNC` / `/dev` enumeration** failure; discovery subprocess can start; M2 still owns data-dir/index recognition issues. |
| **M3** (monitor via PTY) | **Depends on known PTY** | Active provisioning may create PTY before M3 validation; M3 does not require passive discovery. |
| **M4** (discovery lists bridge PTYs) | **Primary scope of v5.0A** | Stages 1–3 + manager replace passive PTY listing in v5.0 M4 design. **`board list` may prompt for USB permission** by design. |
| **M5** (Code::Blocks UI) | **Downstream** | Wizard/monitor need **`detected_ports`** after provisioning; **A11** plans manager/discovery deliverable install only. |
| **M6–M8** | **Unchanged** | Compile/upload/E2E remain in v5.0; v5.0A does not claim upload. |

v5.0 acceptance criteria **enabled in part** by v5.0A:

- Final criterion **1** (`board list` initializes): requires M2 **plus** working discovery start — v5.0A targets the discovery **START_SYNC** leg.
- Final criterion **4–5** (monitor + dynamic PTY): v5.0A supplies **discoverable** PTY path; M3/M5 still validate monitor/session.

**Do not** mark any v5.0 milestone complete because this plan exists.

---

## Confirmed baseline (evidence)

### Environment

- Native **Code::Blocks** and **Arduino CLI** on Android ARM64 Termux (see v5.0 and [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md)).
- Six Arduino builtin tools built/installed under **`$HOME/packages/builtin/tools/`** (v5.0 M1-D through M1-M).
- Arduino CLI **starts native `serial-discovery`** far enough to hit **`START_SYNC`** and **`/dev` permission denied** (user-reported blocker; aligns with M1-E Linux sync path on `GOOS=android`).

### USB→PTY bridge (preserve)

| Item | Evidence |
|------|----------|
| Repository | [tbgitoo/Termux-serial-tty](https://github.com/tbgitoo/Termux-serial-tty) (fork of Termux CDC-ACM work) |
| Known-good revision | **`2fad53d70a3d0f56397549f5c9b748967c4103bd`** (A1: HEAD on tablet matches) |
| Build | `make` / `make ptyserial`; run with **`LD_LIBRARY_PATH=$PWD/bin`** |
| Invocation (verified) | `termux-usb -r /dev/bus/usb/001/002` then `termux-usb -e ./ptyserial /dev/bus/usb/001/002` |
| USB FD delivery | Termux:API passes open USB FD as **last argv integer** to `ptyserial` (via `termux-callback`) |
| PTY announcement | **`PTY_SLAVE=/dev/pts/N`** on **stderr** (`examples/ptyserial.cpp`) |
| CPX application mode | VID **0x239A**, PID **0x8018**; bulk **IN 0x83**, **OUT 0x02** (fork-specific) |
| Bidirectional test | **PTY-S2**: `Hello World`, **`ping\n` → `pong`** (2026-12-29) |

### Termux USB enumeration (source investigation)

| Finding | Status |
|---------|--------|
| **`termux-usb -l`** returns device paths **without** permission | **Confirmed** |
| Current JSON is **path strings only** | **Confirmed** |
| Termux:API **`list`** uses **`UsbManager.getDeviceList()`**; no `openDevice` / `requestPermission` | **Confirmed** |
| Android **`UsbDevice` / `UsbInterface`** expose VID/PID and interface metadata **without** opening the device | **Documented API** |
| Termux:API **`listDevices()`** discards metadata beyond **`getDeviceName()`** | **Confirmed** |
| Enumeration and authorization are **separate** paths in Termux:API | **Confirmed** |

See [Termux:API metadata dependency](#termuxapi-metadata-dependency) for Stage 1.

### serial-discovery v1.5.2 (upstream)

| Item | Value |
|------|--------|
| Repository | https://github.com/arduino/serial-discovery |
| Tag | v1.5.2 |
| Commit | **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** (verified in v5.0 M1-F) |
| `START_SYNC` | `main.go` → `sync.Start(ctx, eventCB, errorCB)` |
| **Android selects Linux file** | `GOOS=android` satisfies **`linux` build tag** → **`sync/sync_linux.go`** runs → `enumerator.GetDetailedPortsList()` → **`open /dev`** failure on Termux |
| Port events | `processUpdates` / `toDiscoveryPort` in `sync/sync.go`; protocol **`serial`**; USB ports get **`vid`/`pid`** properties |
| Desktop sync | Netlink **uevent** + TTY subsystem (`sync_linux.go`) |

### Code::Blocks consumption

- Wizard and Serial Monitor parse **`arduino-cli board list --format json`** → **`detected_ports[].port.address`** and **`matching_boards[].fqbn`** (`wizard.script`, `arduino_cli_shared.cpp`, `ArduinoRunner.cpp`).
- **Uno fallback** when no board detected — **must remain**.

---

## Architectural decisions (mandatory)

1. **New repo:** `tbgitoo/android_usb_serial` — manager, Stages 1–2, IPC, bridge supervision (not created in this planning task).
2. **Patch authority** in **`android_usb_serial/patches/`** applied to upstream **`arduino/serial-discovery`** @ **`fcbd39ac…`**; **no** separately named discovery tool.
3. **Active provisioning on Android** — discovery may trigger permission + bridge creation; **not** a passive registry lookup only.
4. **One manager process** (singleton); **one bridge process (`ptyserial`) per authorized USB serial device** (manager spawns **`termux-usb -e`**, not **`ptyserial` directly**).
5. Manager **supervises** bridge **lifecycle via registration + liveness** (provisional — [G1](#gate-g1-termux-process-ownership-supervision)); bridges **outlive** Arduino CLI discovery subprocess restarts.
6. **Discovery does not own bridge processes** — only the manager triggers provisioning and owns the **device↔PTY map**.
7. **No duplicate bridges** per physical device (keyed by stable USB device identity / path).
8. **USB disconnect** → bridge tears down USB + PTY master; manager drops PTY registration; discovery **`remove`**.
9. **Dynamic PTY numbers** — never hard-code `/dev/pts/0`.
10. **Do not modify Arduino CLI.**
11. **Preserve** working bridge USB transport; **do not redesign** Termux USB FD handoff without evidence.

---

## Core discovery model (three stages)

Android serial discovery is split into three stages. Only **Stage 3** is implemented inside **`serial-discovery`**; Stages 1–2 live in **`android_usb_serial`**.

### Stage 1: Permission-free USB enumeration

**Purpose:** Identify **plausible USB serial candidates**, not usable serial ports.

The manager enumerates attached USB devices via the **existing Android USB host API** (through Termux:API today: **`termux-usb -l`** at minimum). It inspects metadata **without** requesting USB permission, **without** `openDevice`, and **without** transfers.

**Metadata to use (when available):**

| Level | Fields |
|-------|--------|
| Device | USB path (device name), VID, PID, device class/subclass/protocol |
| Interface | Interface count; per-interface class / subclass / protocol |
| Endpoint | Address, attributes, max packet size (for classification/logging) |

**Classification:** Prefer **interface-level** rules over device-level USB class alone. Initial target: **CDC-ACM** (communication **0x02**, ACM subclass **0x02**, data **0x0A**), including **Adafruit Circuit Playground Express** (application mode **0x239A:0x8018** per prior authorized experiments — not re-run in planning). Vendor-specific USB-serial (CH340, FTDI, etc.) is **out of scope** for first delivery unless explicitly added later.

**Output of Stage 1:** Internal **Candidate** records — **must not** appear in Arduino `detected_ports`.

### Stage 2: Active serial-port provisioning (asynchronous preferred)

**Purpose:** Turn **Candidates** into **usable bridge-owned PTYs**.

For each suitable **Candidate**:

1. If **PTY active** bridge exists → **reuse** (no new permission, no duplicate bridge).
2. Else → start **asynchronous** provisioning (**primary design**):
   - Manager kicks off Termux authorization / **`termux-usb -e`** in the background (see **G1**).
   - State → **Authorization pending** (or **Bridge starting** after grant).
   - **Do not** block the whole manager on the permission dialog.
3. On grant: Termux opens device; bridge process receives FD; creates PTY; registers **PTY active**.
4. On deny/cancel/timeout: **Authorization denied** / **Failed**; other devices continue.
5. **Never** report USB path or candidate as a serial port — only **PTY active**.

**Synchronous bounded wait** is optional (e.g. IPC client timeout); it must **not** be the primary design for **START_SYNC** (user may delay on dialog).

See [Asynchronous authorization](#asynchronous-authorization-stage-23).

### Stage 3: Arduino serial-discovery

**Purpose:** Report **only PTY-active** ports through the **unchanged pluggable-discovery protocol**.

Patched **`serial-discovery`** on Android:

- Avoids Linux `/dev` / uevent enumeration.
- Contacts the manager over **IPC** ( **`provision=true`** triggers Stage 2 async).
- Returns **current PTY-active** ports **promptly**; does **not** wait for permission by default.
- **Poll loop** under **START_SYNC** (or **START** — see G3) observes manager for new **PTY active** → **`add`** events.
- **remove** on disconnect/stale.
- Never reports raw USB paths as serial ports.

**Examples:** `/dev/pts/0`, `/dev/pts/3` — dynamic **N**; never assume a fixed number.

---

## Repository architecture

| Component | Repository | Responsibility |
|-----------|------------|----------------|
| **USB serial manager** | **`tbgitoo/android_usb_serial`** | Singleton process; Stage 1 + Stage 2; bridge supervision; device↔PTY map; IPC server |
| **USB→PTY bridge** | Vendored from **tbgitoo/Termux-serial-tty** inside `android_usb_serial` | CDC transport; PTY; owns USB I/O in process that received FD from Termux |
| **Pluggable discovery** | Patch in **`android_usb_serial/patches/serial-discovery-v1.5.2-android.patch`** applied to **`arduino/serial-discovery`** @ pinned commit; build/install as **`serial-discovery@1.5.2`** | Stage 3 only |
| **Arduino CLI** | Unchanged | Invokes builtin discovery; **`board list`** may trigger Stage 2 via discovery → manager |
| **Code::Blocks** | This repo | Consumes `board list` JSON; **Uno fallback** preserved; no discovery implementation |

**Do not** introduce a separately named Arduino discovery executable. **Do not** modify Arduino CLI source.

---

## Recommended architecture (runtime)

```text
                    STAGE 3                         STAGES 1–2
┌─────────────────────┐     pluggable-discovery      ┌──────────────────────────────┐
│  arduino-cli        │ ◄──── stdin/stdout ────────► │ serial-discovery 1.5.2       │
│  (unchanged)        │   START_SYNC / LIST          │ (arduino/serial-discovery)   │
└─────────────────────┘   may block briefly          │  sync_android → IPC client   │
        │                                            └──────────────┬───────────────┘
        │ board list may trigger                         provision + list
        │ permission UI (Stage 2)                                      ▼
        │                                            ┌──────────────────────────────┐
        └──────────────────────────────────────────► │ android_usb_serial MANAGER   │
                                                     │  S1: enumerate candidates    │
                                                     │  S2: auth + spawn bridges    │
                                                     │  IPC + state + supervision   │
                                                     └──────────────┬───────────────┘
                                                                    │ termux-usb -e
                                                                    ▼
                                                     ┌──────────────────────────────┐
                                                     │ Termux:API (permission, FD)  │
                                                     └──────────────┬───────────────┘
                                                                    │ one bridge / device
                                                                    ▼
                                                              bridge → /dev/pts/N
```

---

## Permission ownership

| Role | Owner |
|------|--------|
| Decide **when** authorization is required | **Manager** (Stage 2, for **Candidate** devices only) |
| Android **permission request** | **Termux:API** (`termux-api Usb` / **`termux-usb -r`** / **`termux-usb -e`**) |
| System permission **dialog** | **Android** |
| Grant / deny / cancel | **User** |
| **Open** authorized USB device | **Termux:API** inside the **`termux-usb -e`** process tree |
| **FD delivery** to bridge | **Termux mechanism only** — FD as **last argv integer** to bridge (via **`termux-callback`**); optional **`TERMUX_USB_FD`** with **`-E`** |
| USB communication + PTY | **`ptyserial`** process (owns FD + PTY master; not necessarily a **direct child** of manager) |
| Supervision, deduplication, lifecycle | **Manager** (IPC registration + liveness — provisional) |
| Report usable PTYs to CLI | **Patched serial-discovery** (Stage 3) |

**FD rule:** Do **not** assume USB file-descriptor integers can be passed between arbitrary processes (manager → bridge). The **tested pattern** is: manager spawns **`termux-usb -e <bridge> <usb-path>`**; Termux:API opens the device in the **Termux:API APK + native client** chain and delivers FD into the **bridge process tree** only.

**Do not** assume the PID of the shell wrapper is the bridge PID (**Gate G1**).

**Verified invocation baseline (preserve):**

```sh
termux-usb -r /dev/bus/usb/001/002    # permission (may show dialog)
export LD_LIBRARY_PATH="$PWD/bin"
termux-usb -e ./ptyserial /dev/bus/usb/001/002
```

---

## Termux:API metadata dependency (Gate G2)

**Production requirement:** CDC-ACM **Candidate** classification before permission **requires** detailed metadata. **`termux-usb -l` alone is insufficient.**

**Plan decision:** Implement **A4** (Termux:API + CLI extension) **before** **A5** (CDC classifier). **Do not implement A5 before A4 is validated.**

Shell-only wrapper changes **without** APK **`UsbAPI`** changes **cannot** expose interface descriptors (metadata is discarded in Java `listDevices()` today).

**A4 must define (future implementation):**

1. Minimal Termux:API extension (new action, e.g. **`list-detail`**).
2. **`termux-usb -l`** unchanged.
3. Optional detailed action/flag for structured JSON.
4. Schema: path, VID/PID, device class/subclass/protocol, per-interface class/subclass/protocol, endpoint metadata.
5. **No** permission, **no** `openDevice()`, **no** transfers.
6. CPX validation (0x239A:0x8018, CDC **0x02/0x02** + data **0x0A**).

**Deployment implications (investigate in A4):**

- **Termux:API APK** rebuild/install (version pin vs tablet `com.termux.api`).
- **`termux-api-package`** CLI (`termux-usb.in`, `termux-api` @ **0.60.1** on tablet) — APK/CLI compatibility matrix.
- Installation, rollback, upstream proposal path.

**G2 acceptance (runtime — OPEN until A4 tablet test):**

- Detailed enumeration returns CPX metadata **without** permission dialog.
- VID/PID and CDC interfaces correct; **`termux-usb -l`** still compatible.

---

## Gate G1: Termux process ownership (supervision)

**Status: OPEN** — **A1 source investigation complete** (2026-12-30). **Do not close G1** from source inspection alone. **A6–A8** blocked until [G1 acceptance](#g1-acceptance-criteria-runtime) is met.

### A1 investigation scope (mandatory)

Inspect end-to-end:

| Component | Repository / path |
|-----------|------------------|
| Shell wrapper | `termux-api-package` **`scripts/termux-usb.in`** |
| Native client | **`termux-api.c`**, **`termux-api-broadcast.c`** → `$PREFIX/libexec/termux-api` |
| Callback | **`termux-callback.in`** → `$PREFIX/libexec/termux-callback` |
| Android | **`termux/termux-api`** → `UsbAPI.java` / `UsbService` |
| Bridge | **`Termux-serial-tty`** **`examples/ptyserial.cpp`** |

### A1-verified launch chain (`termux-usb -e ./ptyserial <usb-path>`)

**Source-level (Termux @ package **0.60.1**, `termux-api` → `termux-api-broadcast`, `termux-callback.in` v0.60.1):**

| Step | Component | Action |
|------|-----------|--------|
| 1 | **`termux-usb` bash** | `-e` → **`ACTION=open`**, **`export TERMUX_CALLBACK=./ptyserial`**, runs **`OUTPUT="$($PREFIX/libexec/termux-api Usb -a open --es device <path>)"`** — **blocks until bridge exits** |
| 2 | **`termux-api-broadcast`** | **`run_api_command()`**: **`fork()`** → child **`am broadcast`** to **`com.termux.api/.TermuxApiReceiver`**; parent waits on **socket** for ancillary FD |
| 3 | **`UsbService` (APK)** | **`runOpenAction`**: **`checkAndRequestUsbDevicePermission`** (dialog only if **`request` extra true** or already granted); then **`UsbManager.openDevice()`**; **`sendFd`** via **`ResultReturner.WithAncillaryFd`** |
| 4 | **Native parent** (was `termux-api`) | Receives USB FD on socket → **`exec_callback(fd)`** → **`execl(termux-callback, "<fd>")`** — **replaces** `termux-api` image in the subshell |
| 5 | **`termux-callback` bash** | **`$TERMUX_CALLBACK "$@"`** → runs **`./ptyserial <fd>`** as a **subprocess** (not `exec`) |
| 6 | **`ptyserial`** | **`forkpty`** → owns **PTY master** (`master` fd); **`ctx.attach(usb_dev_fd, …)`** on USB FD from argv; stderr **`PTY_SLAVE=<path>`** |

**`termux-usb -r <path>`:** **`ACTION=permission`**, **`--ez request true`** → **`runPermissionAction`** only (no `openDevice`, no FD to shell).

**PTY-S2 baseline invocation (unchanged):** separate **`-r`** then **`termux-usb -e ./ptyserial <path>`** with **`LD_LIBRARY_PATH`** to `bin/` ([debug log](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md)).

### A1 ownership summary

| Resource | Owner (source-level) |
|----------|----------------------|
| USB permission UI | **Termux:API APK** / Android framework |
| **`openDevice()`** | **`UsbService`** (APK process) |
| USB device FD (authorized) | **Native process** after socket handoff, then **`ptyserial`** (same fd number in that process) |
| PTY master | **`ptyserial`** parent side (`master` in `ptyserial.cpp`) |
| PTY slave path | Kernel-allocated; reported as **`PTY_SLAVE=`** |

### A1 runtime observation (tablet, read-only, 2026-12-30)

| Check | Result |
|-------|--------|
| **`ptyserial` / bridge running** | **No** — `ps` showed no `ptyserial` or `termux-usb` bridge |
| Other Termux:API | `termux-api BatteryStatus` only |
| **`$HOME/git/Termux-serial-tty/pty.log`** | Present; recent **`usbuart` channel cleanup** lines → **prior** bridge runs; **not** live PTY |
| Live **pstree** / parent chain | **Not obtained** (no bridge running; **`pstree` not installed** per constraint) |

**Minimal manual test to close G1 runtime gap (requires separate USB approval):** With CPX authorized and **`termux-usb -e ./ptyserial …`** running in one session, second SSH session: **`ps -ef`**, **`readlink /proc/<pid>/exe`**, **`/proc/<pid>/stat`** for **`ptyserial`**, its parent **`termux-callback`**, and ancestor **`termux-usb` bash**; confirm **PTY** under **`/dev/pts/`** from log line **`PTY_SLAVE=`**.

### Process supervision taxonomy (A1 — verified vs proposed)

Distinguish three process categories for manager design:

| Category | Examples | Manager relationship |
|----------|----------|------------------------|
| **A — Direct children of manager** | Optional: **`termux-usb` bash** (or wrapper script) if manager **`fork`/`exec`** or **`system()`** spawns provisioning | **`waitpid()`** applies **only** here, for PIDs the manager actually forked |
| **B — Descendants via Termux chain** | **`termux-api` → `execl` → `termux-callback` bash → `ptyserial` subprocess** inside **`$()`** substitution | **Not** guaranteed to be manager direct children; **ptyserial** is at least a **grandchild** of the **`termux-usb`** subshell (A1 source) |
| **C — Survive launcher exit** | **`ptyserial`** may outlive **`termux-usb` bash** if wrappers exit while bridge keeps running — **UNVERIFIED** at runtime; design assumes bridges can **orphan** after manager crash |

**POSIX rule (planning):** **`waitpid()`** normally reaps **child processes of the calling process only**. A **`bridge_pid`** obtained through **IPC self-registration does not** by itself make **`ptyserial` waitable** by the manager. If **`ptyserial` is not a direct child**, **`waitpid(bridge_pid, …)` may fail with `ECHILD`**. **Do not** present **`waitpid()` on the registered bridge PID** as a **confirmed** primary supervision mechanism.

**A1 verified launch summary:**

```text
manager spawns → termux-usb (bash)
  → termux-api (native; exec replaces with termux-callback)
  → termux-callback (bash; subprocess, not exec)
  → ptyserial (owns USB FD + PTY master)
```

**`SIGCHLD` / `waitpid` in manager:** Use **`waitpid()`** only for **category A** launcher PIDs the manager explicitly tracks (e.g. **`termux-usb` bash**), and only after **G1 runtime** confirms parentage. **Bridge termination detection** is **provisional** via IPC liveness below — **not** confirmed **`waitpid(bridge_pid)`**.

### Provisional supervision model (design requirements — not implemented, not verified)

Preferred **process-independent** registration and liveness (supersedes any earlier assumption that **`waitpid(bridge_pid)`** is sufficient):

1. **Bridge self-registration** on manager IPC after **`forkpty`** / **`PTY_SLAVE=`** (and optional stderr parse path during bring-up).
2. **Registration fields (minimum):** **`usb_path`**, **`bridge_pid`**, **process start time or generation id** (`/proc/<pid>/stat` field 22 or bridge-issued **generation**), **`pty_path`**, **`vid`**, **`pid`**, **`registered_at`**.
3. **Liveness:** **persistent IPC connection** (stream socket accepted from bridge) **or** periodic **heartbeat**; manager marks bridge **Stale** on **connection loss** / **heartbeat timeout**.
4. **Process identity:** **`bridge_pid` alone is insufficient**; correlate **`(bridge_pid, starttime)`** or **`(usb_path, generation)`** before **signal-based** actions.
5. **Shutdown:** **prefer explicit manager → bridge shutdown message** over signals; **SIGTERM/SIGKILL** only as **fallback** after identity checks (**G1** must validate safety).
6. **Manager restart:** **reconcile** registrations (liveness probe + **`/proc`** + PTY node); **do not** spawn duplicate bridges for same **`usb_path`** if live registration exists; expire stale records per policy (**A2**).
7. **USB disconnect:** **`ptyserial`** exits USB loop / closes PTY master; manager clears **PTY active**; discovery poll → **`remove`**.

**Optional later experiments (G1 runtime, not assumed):** manager spawns **`termux-api Usb -a open`** directly; **process group** / **session** for teardown; **`prctl`** on bridge — **evidence required** before adopting.

**Discovery restart:** Bridge **outlives** discovery subprocess (**design**; consistent with A1).

### Correlation requirements (usb_path ↔ bridge ↔ PTY)

Manager must associate (via registration + state store):

- **USB device path** (Stage 1 key)
- **Bridge identity** — **`bridge_pid` + starttime/generation** (not wrapper PID)
- **PTY slave path**
- **Liveness handle** — connection or heartbeat epoch
- **PTY master lifetime** — inferred from liveness + **`pty_path`** presence

### G1 acceptance criteria (runtime)

**G1 stays OPEN** until **all** of the following have **tablet/runtime evidence** (not source-only):

1. **Live process-tree** capture (`ps`, **`/proc/*/stat`**) while bridge running — parent chain through **`termux-callback`** → **`ptyserial`**.
2. **Bridge parentage** relative to manager — which PIDs are **category A** direct children vs **category B** descendants.
3. **USB FD and PTY ownership** confirmed on device (consistent with A1 source).
4. **`waitpid()` usability** — for **manager forked launcher** only; explicit test whether **`waitpid(registered_bridge_pid)`** is legal (**expect `ECHILD`** if not direct child).
5. **Bridge self-registration** feasibility — bridge can reach manager socket and send registration payload after **`PTY_SLAVE`**.
6. **Chosen liveness mechanism** — persistent connection **or** heartbeat validated under unplug / bridge crash / manager restart.
7. **Safe shutdown and cleanup** — explicit shutdown + fallback signals; no duplicate PTY ghosts; **USB unplug** path verified.
8. **Manager restart reconciliation** — adopt live bridges, drop stale rows, no duplicate provisioning for same device.

Until closed: **A6–A8 blocked**. **A2 may proceed** (IPC design) but **must not** treat any supervision detail as **validated**.

---

## Gate G3: Android serial-discovery compatibility

**Status: PARTIAL** (upstream @ **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** inspected read-only). **G3 must be CLOSED before A9 implementation.** Investigation may continue in **A1/A2**; **A9 blocked** until acceptance met.

### Go build selection (`GOOS=android`)

| File | Build tag (upstream) | Selected on android today | After `linux && !android` on `sync_linux.go` |
|------|----------------------|---------------------------|-----------------------------------------------|
| `sync/sync.go` | *(none)* | **Yes** | **Yes** — shared helpers |
| `sync/sync_linux.go` | `linux` | **Yes** (problem) | **No** |
| `sync/sync_bsd.go` | `freebsd \|\| darwin` | No | No |
| `sync/sync_windows.go` | `windows` | No | No |
| `sync/sync_default.go` | `!linux && !windows && !darwin && !freebsd` | **No** (android satisfies `linux`) | **No** |
| **`sync/sync_android.go`** | `android` *(planned)* | **Missing** | **Required** — must export **`Start(ctx, eventCB, errorCB) error`** |

**Shared exports from `sync.go` (reuse on Android):** **`processUpdates`**, **`toDiscoveryPort`**, **`portListHas`**, **`activeUSBProbeFilter`** — Android adapter should build **`enumerator.PortDetails`**-like input or call **`toDiscoveryPort`** with synthetic details from manager IPC.

**Linux-only deps in excluded `sync_linux.go`:** `go.bug.st/serial/enumerator`, `github.com/s-urbaniak/uevent`, `/dev` paths.

**A1 build-tag verdict:** **`sync_linux.go`** → **`//go:build linux && !android`** plus new **`sync_android.go`** (`//go:build android`) exporting **`Start(ctx, eventCB, errorCB) error`** is **necessary and sufficient** at **source** level; **`sync.go`** unchanged. Excluding **`sync_linux.go`** drops **enumerator / uevent / `/dev`** from the Android build. **Link-level proof** and **`go.bug.st/serial`** dead-code — **A9 / G3 CLOSED**.

**Callback signatures (handler v2.2.1):** `StartSync(eventCB EventCallback, errorCB ErrorCallback) error`; `EventCallback func(event string, port *Port)`; `ErrorCallback func(err string)`.

### Pluggable-discovery protocol (**handler v2.2.1** — matches `serial-discovery` `go.mod`)

**Confirmed commands** (`discovery.go`):

| Command | Behavior |
|---------|----------|
| **HELLO** | First command; protocol version **1** in response |
| **START** | Calls **`impl.StartSync`** with **cached** event callback (ports stored; **no** streaming) |
| **LIST** | Allowed only after **START**, **not** after **START_SYNC** — returns cached ports |
| **START_SYNC** | Calls **`impl.StartSync`** with **streaming** `syncEvent` → immediate **`add`/`remove`** JSON messages |
| **STOP** | Calls **`impl.Stop()`** |
| **QUIT** | Server exit |

**`serial-discovery` `main.go`** implements **`StartSync`** only (no separate **`Start`** method on struct — **START** still works via handler calling **`StartSync`**).

**Arduino CLI (A1 — `arduino-cli` master source, not executed on tablet):**

- **`discoverymanager.startDiscovery`**: **`Client.StartSync(5)`** → sends **`START_SYNC\n`** only (not `START`+`LIST` on the wire).
- **`BoardList`**: **`dm.Start()`** (starts discoveries + event fan-in), **`time.Sleep(timeout)`**, then **`dm.List()`** which reads **`watchersCache`** filled by **streaming `add`/`remove`** from **START_SYNC** — **does not call** **`Client.List()`** / discovery **`LIST`** command.
- **`Client.List()`** exists but is a **separate** one-shot path (requires prior **`START`** on discovery subprocess per handler rules).

**`serial-discovery` `StartSync` / `Stop` (pinned commit):**

```go
func (d *SerialDiscovery) StartSync(eventCB discovery.EventCallback, errorCB discovery.ErrorCallback) error {
    ctx, cancel := context.WithCancel(context.Background())
    if err := sync.Start(ctx, eventCB, errorCB); err != nil { cancel(); return err }
    d.stopSync = cancel
    return nil
}
func (d *SerialDiscovery) Stop() error {
    if d.stopSync != nil { d.stopSync(); d.stopSync = nil }
    return nil
}
```

- **`sync.Start` (Linux):** returns **`nil` after spawning goroutines** — **does not block** for discovery lifetime.
- **Android patch must:** return quickly from **`sync.Start`**; **`Stop()` → `cancel()`** must stop manager IPC poll goroutine (**A9**).

**Asynchronous add/remove:** **Supported** under **START_SYNC** — `syncEvent` forwards events to CLI while discovery subprocess remains alive. **Required** for post-permission **add** after initial response.

**Android patch implication:** **`StartSync` must return quickly** after starting manager poll goroutine; **must not** block on permission dialog. Initial **`add`** burst = current **PTY-active** only; later **`add`** when async provisioning completes.

**Desktop preservation:** Only **`sync_linux.go`** tag narrowing + new **`sync_android.go`**; no changes to **`sync.go`** logic used on Linux.

**G3 acceptance checklist:**

- [x] Android file selection documented
- [x] Required **`sync.Start` / `Stop`** + handler callbacks documented
- [x] Protocol **HELLO / START / START_SYNC / LIST / STOP / QUIT** (v2.2.1)
- [x] CLI uses **START_SYNC** + cache for **`board list`** (arduino-cli source, A1)
- [x] **`Stop()`** must invoke **`stopSync` cancel** — Linux proven; Android **design** in A9
- [ ] **`sync_android.go`** compiles on **`GOOS=android`** (build experiment, A9)
- [ ] Desktop **linux** regression build after tag change (A9/A10)

**G3 status:** **PARTIAL** — sufficient for **A2** and **A9 design**; **not CLOSED** until Android build + desktop check.

---

## Asynchronous authorization (Stage 2–3)

**Preferred flow:**

1. **Discovery** (**START_SYNC**) → IPC **`LIST_PORTS` `provision=true`** (non-blocking trigger).
2. Manager runs **Stage 1** refresh → **Candidates**.
3. For each Candidate without **PTY active**, start **async** Termux authorization / **`termux-usb -e`**.
4. IPC returns **immediately** with **PTY-active** ports only (+ internal **pending** list, not serial ports).
5. **`serial-discovery`** emits initial **`add`** for active PTYs; enters poll loop.
6. When user approves → bridge starts → manager **PTY active** → next poll → **`add`** event.
7. CLI **may not** see new port in **same** short **`board list`** completion if permission finishes later — see below.

**Timing & policies:**

| Topic | Policy |
|-------|--------|
| Initial response | **Prompt** — no wait for dialog (primary) |
| Bounded wait | Optional IPC flag; cap **TO VERIFY** (e.g. 0–3s), not 30s Termux latch |
| **Authorization pending** | Visible in manager; **not** a serial port |
| Deny / cancel | **Authorization denied**; no repeat prompt in **same** provision batch |
| Retry | Later **`board list`** / new discovery session — **TO VERIFY** |
| Concurrent candidates | Single-flight per **usb_path**; serialize dialogs if Android requires |
| Duplicate prompts | Suppress if **Authorized**, **PTY active**, or **pending** |
| Duplicate bridges | Suppress if **Bridge starting** or **PTY active** |

**Three layers (do not conflate):**

1. **Manager** — async lifecycle states.
2. **Discovery subprocess** — **START_SYNC** event stream until **STOP**/**QUIT**.
3. **`arduino-cli board list`** — one-shot RPC; may **complete before** async **add** unless CLI waits on discovery stream (**TO VERIFY**).

**User-facing refresh:** Document that a **second `board list`** (or wizard refresh) may be needed after granting USB permission if the first pass completed during **Authorization pending**. Optional Code::Blocks UX note in **A11** only — **no wizard code** in v5.0A.

---

## Discovery and permission UX

`arduino-cli board list --format json` may **start** USB authorization for **Candidates** — **intentional**, not an architectural error. Safeguards and async rules: see [Asynchronous authorization](#asynchronous-authorization-stage-23) and **A2**.

---

## Manager state model

Proposed device lifecycle (documentation only — not an implementation mandate):

| State | Meaning |
|-------|---------|
| **Detected** | Seen in Stage 1 enumeration (path known) |
| **Candidate** | Classified as plausible serial (e.g. CDC-ACM) |
| **Not serial-capable** | Detected but excluded (no Stage 2) |
| **Authorization pending** | Termux permission requested; awaiting user |
| **Authorization denied** | User denied or timeout this session/attempt |
| **Authorized** | Permission granted; bridge not yet ready |
| **Bridge starting** | `termux-usb -e` spawned; waiting for **PTY_SLAVE** |
| **PTY active** | Registered PTY; **only state exported** to Stage 3 |
| **Disconnected** | USB removed; teardown |
| **Failed** | Bridge error, attach error, or unrecoverable Termux failure |
| **Stale** | Liveness lost or bridge identity invalid; registration cleared (not necessarily detected via **`waitpid`**) |

**Transitions (summary):**

- Detected → Candidate (CDC rules) or **Not serial-capable**.
- Candidate → **Authorization pending** (start Stage 2) when discovery requests provisioning and no active bridge.
- Authorization pending → **Authorized** / **Authorization denied** / **Failed** (timeout).
- Authorized → **Bridge starting** → **PTY active** or **Failed**.
- **PTY active** → **Disconnected** / **Stale** / **Failed**.
- **Authorization denied** → Candidate again only on **explicit retry policy** (later `board list`), not immediately in the same operation.

**Arduino output:** Only **PTY active** devices appear as serial ports. Distinguish internally: candidate without permission vs denied vs failed vs active.

---

## Pluggable-discovery protocol (Stage 3 interaction)

Authoritative protocol reference: [Gate G3](#gate-g3-android-serial-discovery-compatibility). **Android:** **`StartSync` returns quickly**; manager IPC + poll goroutine drives **add/remove**; **`provision=true`** starts async Stage 2 without blocking on dialogs.

---

## IPC design (recommendation)

**Choice:** **Unix domain stream socket**, filesystem path under Termux **`$HOME`** (same pattern as Termux:API ≥0.58 filesystem sockets; avoids abstract-namespace Android 14 freeze issues).

| Topic | Specification |
|-------|----------------|
| **Endpoint** | `$HOME/.android_usb_serial/run/manager.sock` (directory mode `0700`) |
| **Singleton lock** | `$HOME/.android_usb_serial/run/manager.pid` + `flock` on `$HOME/.android_usb_serial/run/manager.lock` |
| **Owner** | Termux uid; **no root** |
| **Transport** | **NDJSON or length-prefixed JSON** lines (one request → one response); UTF-8 |
| **Core requests** | `PING`, **`LIST_PORTS`** (`provision: true|false`), optional **`GET_STATUS`**, optional **`ENSURE_MANAGER`** |
| **`provision: true`** | **Asynchronously** start Stage 2 for **Candidates** without **PTY active** bridge; return current PTYs **without** waiting on permission (primary) |
| **`provision: false`** | Return **PTY-active** ports only (no new permission prompts) |
| **LIST_PORTS response** | Array of **PTY-active** entries: `{ "usb_path", "pty_path", "vid", "pid", "bridge_pid", "bridge_starttime", "generation", "registered_at", "liveness_epoch" }` plus optional **`pending[]`** / **`denied[]`** for diagnostics (not exported as serial ports) |
| **Bridge → manager (provisional)** | After **`PTY_SLAVE`**: **`REGISTER_BRIDGE`** (or equivalent) with fields in [provisional model](#provisional-supervision-model-design-requirements--not-implemented-not-verified); optional **`HEARTBEAT`** / held **registration connection**; **`SHUTDOWN`** acknowledgment on teardown |
| **Stale recovery** | Mark **Stale** on liveness timeout / failed identity check; clear PTY from export set; **do not** assume **`waitpid(bridge_pid)`** reaps bridge (**G1**) |
| **Concurrent clients** | Single-flight provisioning per **usb_path**; concurrent **LIST_PORTS** safe; multiple **REGISTER_BRIDGE** guarded by **usb_path** mutex |
| **Registration expiry** | Policy in **A2** — stale rows after heartbeat loss + grace; reconcile on manager start |
| **Timeouts** | Connect **2s**; **provision** wait **≤ permission timeout + margin** (default cap **TO VERIFY**, e.g. 35s); on expiry return partial PTY list; heartbeat interval **TO DEFINE** in A2 |
| **Manager shutdown (provisional)** | **`SIGTERM`** manager → **explicit shutdown** to live bridges (IPC) → **`waitpid()` only on verified category-A launcher children** → remove socket/pid; signal kill on **`ptyserial`** only after G1-validated identity |

**Rejected for v5.0A primary path:** broadcasting via world-readable flat files without locking (race-prone); TCP ports (permission/noise).

**Investigation in A2:** Confirm **`$HOME/.android_usb_serial`** is acceptable on tablet (SELinux/Termux); fallback path **`$PREFIX/var/android_usb_serial`** if needed; freeze **registration/liveness/shutdown** message schemas ([A2](#a2-ipc-manager-lifecycle-authorization-state-model)).

---

## serial-discovery Android patch (minimal)

### Problem

With **`GOOS=android`**, Go includes **`sync_linux.go`**, which calls **`go.bug.st/serial/enumerator`** and **`uevent`** against **`/dev`** — fails on Termux (**permission denied**).

### Minimal patch strategy (source-backed)

1. **Narrow Linux build tag** on existing sync file: change first line of `sync/sync_linux.go` to  
   `//go:build linux && !android`  
   (or equivalent) so Android **does not** compile the Linux udev path.
2. **Add** `sync/sync_android.go` with `//go:build android`:
   - **`Start(ctx, eventCB, errorCB)`** (invoked for both **START** and **START_SYNC** via handler):
     - Start manager IPC poll goroutine; call **`LIST_PORTS` `provision=true`** once (async Stage 2 trigger).
     - Immediate **`eventCB("add", …)`** for current **PTY-active** ports only.
     - Poll manager with **`provision=false`**; diff with **`processUpdates`** pattern; emit **add/remove** when async provisioning completes.
     - On manager absent: **errorCB** once; empty set (no `/dev` scan).
   - **`Stop()`** cancels poll context (required by G3).
3. **Port mapping:** Build `discovery.Port` with:
   - `Address` / `AddressLabel` = **`pty_path`** (e.g. `/dev/pts/7`)
   - `Protocol` = **`serial`**
   - `Properties`: set **`vid`/`pid`** as **`0xXXXX`** strings when manager supplies them (matches `toDiscoveryPort` USB shape).
4. **Do not** call `enumerator.GetDetailedPortsList` on Android.
5. **Do not** enumerate **`/dev/pts/*`** globally.

**Desktop:** Unchanged — `sync_linux.go` / `sync_windows.go` / etc.

**Patch artifact (authoritative):** **`tbgitoo/android_usb_serial/patches/serial-discovery-v1.5.2-android.patch`** only. Code::Blocks wizard/maintainer docs reference a **pinned `android_usb_serial` revision** — no second authoritative patch tree.

---

## Board identity and matching (separate acceptance)

### Two acceptance conditions

| ID | Condition | CPX application mode target |
|----|-----------|------------------------------|
| **A** | **Serial port discovery** | `detected_ports[].port.address` = **`/dev/pts/N`**, protocol **`serial`** |
| **B** | **Board identification** | `matching_boards[].fqbn` includes **`adafruit:samd:adafruit_circuitplayground_m0`** |

**A** does **not** imply **B**. Wizard **Uno fallback** applies when **B** fails but CLI init succeeded.

### CPX identifiers (application mode)

| Field | Value |
|-------|--------|
| VID | **0x239A** |
| PID | **0x8018** |
| Expected FQBN | **`adafruit:samd:adafruit_circuitplayground_m0`** |

Bootloader-mode identity and upload are **outside v5.0A**.

### Arduino CLI matching (source)

- **`board list`** → **`BoardIdentify`** with port **`Properties`** (`service_board_list.go`).
- Boards match via **`upload_port.*`** ID properties (`IsBoardMatchingIDProperties`); compare keys such as **`vid`**, **`pid`** (case-insensitive values).
- **`serial-discovery`** USB ports use **`props.Set("vid", "0x"+port.VID)`** / **`pid`** (`sync/toDiscoveryPort`) — Android patch must preserve **same names and `0x` prefix**.

**VID/PID from Stage 1 metadata** (preferred for properties before bridge) and/or bridge attach; must reach discovery **`Properties`**.

**Platform dependency:** **`adafruit:samd`** (or index equivalent) must be **installed** for **B** — independent of discovery.

### Separate validation tests (A10 / wizard)

1. **PTY** appears in **`detected_ports`** (**A**).
2. **`vid`/`pid`** present on port properties (**format verified**).
3. **B** succeeds when SAMD platform installed.
4. **B** empty + **A** present → wizard **Uno fallback** (preserve behavior).
5. CLI **initialization failure** distinct from “no board matched” (wizard error text policy in v5.0).

---

## USB-to-PTY bridge (implementation notes for A3–A5)

From **`examples/ptyserial.cpp`** (tbgitoo fork):

| Question | Finding |
|----------|---------|
| USB FD | Last argv **integer** (from `termux-usb -e` / callback) |
| PTY creation | **`forkpty`** → slave path in **`ptyname`** |
| PTY reporting | **`fprintf(stderr, "PTY_SLAVE=%s\n", ptyname)`** |
| USB attach | **`context::attach(usb_dev_fd, …)`** + **`ctx.loop()`** |
| Disconnect | Loop exits on **`ctx.status`** / channel errors; internal **`SIGCHLD`** in **`ptyserial`** (bridge-local — **not** manager **`SIGCHLD`** supervision) |
| Multi-instance | **Separate processes** — each has own FD, PTY, libusb context → **compatible** with one-child-per-device |
| Manager ↔ bridge PIDs | Manager spawns **`termux-usb -e`** (launcher); **`ptyserial`** is **descendant**, not assumed **direct child** — see [G1 taxonomy](#process-supervision-taxonomy-a1--verified-vs-proposed) |

**Adaptations (minimal):** Report **`PTY_SLAVE`** + **`VID`/`PID`** to manager (IPC or inherited env); optional **`--usb-path`** for correlation; avoid breaking PTY-S1/S2 behavior.

**Verified invocation to preserve:**

```sh
termux-usb -r /dev/bus/usb/001/002
export LD_LIBRARY_PATH="$PWD/bin"
termux-usb -e ./ptyserial /dev/bus/usb/001/002
```

(Paths and **`LD_LIBRARY_PATH`** remain deployment-specific.)

---

## Lifecycle and process ownership

| Event | Behavior |
|-------|----------|
| **Who starts manager** | **A9:** optional `android/launch-codeblocks.sh` hook or documented **`android_usb_serial-manager start`**; manual start for early milestones |
| **Singleton** | **flock** + pidfile; second start → **no-op** or **client attach** |
| **Bridge start** | Stage 2: manager spawns **`termux-usb -e <bridge> <path>`** (PTY-S2 pattern); bridge **self-registers** via IPC; **no cross-process USB FD** |
| **Monitor bridge** | **Provisional:** IPC **liveness** + registration fields — **not** primary **`waitpid(bridge_pid)`**; track **launcher PID** (category A) only if G1 confirms reap semantics |
| **Arduino CLI exits** | Discovery **`STOP`** cancels Android poll context; **bridges keep running** |
| **Code::Blocks exits** | No change required; manager **optional** daemon |
| **USB unplug** | **`ptyserial`** tears down USB + PTY master → registration cleared → discovery **`remove`** |
| **Manager crash** | Next start: socket/pid cleanup + **reconcile** live bridges vs stale DB; bridges may **orphan** (category C) until reconcile — **no** assumed **`prctl`/PG kill** without G1 evidence |
| **Bridge crash** | Liveness timeout → **Stale**; may **retry** per A7 policy if device still **Candidate** / authorized |
| **Termux killed** | All processes die; user restarts manager after session restore |

Use **POSIX** `fork`/`signal`/`fcntl` flock — **`waitpid()`** only for **verified direct children** (G1); **no** custom thread framework in manager.

---

## Patch ownership and versioning (wizard provisioning — future)

**Authoritative deliverable repo:** **`tbgitoo/android_usb_serial`** (manager + IPC + bridge + **`patches/serial-discovery-v1.5.2-android.patch`**).

Wizard/maintainer ( **A11** ) retrieves **pinned `android_usb_serial` git revision** (or release tag) containing:

1. Manager build artifacts / build scripts.
2. Patch file + **SHA-256 of patch**.
3. Documented **IPC protocol version** compatible with patched discovery.

**serial-discovery build** (mirror **M1-M / `ctag_regex_test.patch`** discipline):

1. Pin upstream **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`**.
2. Apply patch from **`android_usb_serial`** only (`git apply --check`).
3. **`GOOS=android GOARCH=arm64 go build`** → **`serial-discovery`**.
4. Verify ELF / **`-v`**; **G3** protocol smoke.
5. Install to **`$HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery`** with **`.bak`** rollback.
6. Record **IPC version** compatibility between installed manager and discovery binary.

**Do not** maintain duplicate authoritative patches under **`codeblocks-macos/android/patches/`** for serial-discovery.

---

## Milestones (A1–A11)

**Order:** **A4 (metadata) → A5 (CDC) → … → A9 (discovery patch after G3)**. Gates: [G1](#gate-g1-termux-process-ownership-supervision), [G2](#termuxapi-metadata-dependency-gate-g2), [G3](#gate-g3-android-serial-discovery-compatibility).

| Milestone | Focus | Gate |
|-----------|--------|------|
| **A1** | Process tree, bridge, protocol, **G1/G3** evidence | G1/G3 investigation |
| **A2** | IPC, registration/liveness (provisional), async auth | Proceeds; G1 OPEN |
| **A3** | Bridge vendor into `android_usb_serial` | — |
| **A4** | Termux:API detailed USB enumeration | **G2** |
| **A5** | CDC-ACM candidate classification | **G2** closed |
| **A6** | Manager singleton + supervision | **G1** closed |
| **A7** | Async authorization + provisioning | G1 |
| **A8** | PTY registration + disconnect | G1 |
| **A9** | `serial-discovery` Android patch | **G3** closed |
| **A10** | Build/install + CLI validation | — |
| **A11** | Code::Blocks provisioning plan | — |

---

### A1: Source-level bridge, process, and discovery investigation

**Status:** **INVESTIGATION COMPLETED** (2026-12-30). Gates: **G1 OPEN**; **G3 PARTIAL** (see below).

**Objective:** Document process chain, supervision approach, discovery protocol, build-tag surface; pin bridge SHA; preserve PTY-S2.

#### A1 outcomes

| # | Result |
|---|--------|
| 1 | **Bridge full commit:** `2fad53d70a3d0f56397549f5c9b748967c4103bd` @ `$HOME/git/Termux-serial-tty` (tablet) |
| 2 | **Working tree:** dirty **`ptyserial`**, **`bin/libusbuart.so`**, **`examples/ptyserial.o`**; untracked **`pty.log`** — matches **rebuilt** PTY-S2 binary, not pristine tree |
| 3 | **`ptyserial` SHA-256 (tablet):** `c646cecb172d9e81ca02d8ea9f65b43849161b0db86116dd3db03043462e14c8` (AArch64 DYN) |
| 4 | **Launch chain:** [G1 verified chain](#a1-verified-launch-chain-termux-usb--e-ptyserial-usb-path) |
| 5 | **Runtime tree:** **Not captured** — no bridge running; see [minimal manual test](#a1-runtime-observation-tablet-read-only-2026-12-30) |
| 6 | **Supervision:** **provisional IPC registration + liveness** (not **`waitpid(bridge_pid)`** as confirmed); **G1 OPEN** until runtime acceptance |
| 7 | **G3:** CLI **START_SYNC** path confirmed in source; Android tag plan **sufficient at source level**; **two build-tag** change + **`sync_android.go`** required |
| 8 | **PTY-S2 baseline:** not restarted, not disturbed |

**Relevant bridge paths (tablet checkout):** `examples/ptyserial.cpp`, `ptyserial` (built), `bin/libusbuart.so`, `Makefile`.

**Dependencies delivered:** **A2** may proceed; **A6–A8** remain **blocked on G1 CLOSED** (runtime supervision proof); **A9** blocked on **G3 CLOSED** (Android build).

**Exclusions honored:** No build, USB, bridge start, CLI run, packages.

---

### A2: IPC, manager lifecycle, authorization state model

**Objective:** Finalize **IPC schema**, **async authorization** policies, state transitions ([Manager state model](#manager-state-model)), and **provisional bridge supervision messages** ([G1 provisional model](#provisional-supervision-model-design-requirements--not-implemented-not-verified)).

**May proceed while G1 is OPEN.** **Must not** document any supervision path as **validated** or **implemented** until G1 closes.

**Existing evidence:** [IPC design](#ipc-design-recommendation); [Asynchronous authorization](#asynchronous-authorization-stage-23); A1 Termux chain + discovery **START_SYNC** (preserve).

**Design deliverables (documentation in future `android_usb_serial`):**

| Topic | A2 must specify |
|-------|-----------------|
| **Registration messages** | `REGISTER_BRIDGE` (name TBD), field list: **`usb_path`**, **`bridge_pid`**, **`bridge_starttime`** or **`generation`**, **`pty_path`**, **`vid`**, **`pid`**, **`registered_at`** |
| **Liveness** | Persistent registration **connection** **or** **`HEARTBEAT`** interval, timeout → **Stale** |
| **Shutdown** | Manager **`SHUTDOWN_BRIDGE`** / bridge **`GOODBYE`**; ordering vs USB unplug |
| **Registration expiry** | Grace after heartbeat loss; interaction with **Authorization pending** |
| **Stale detection** | **`(pid, starttime)`** mismatch; PID reuse; PTY node absent |
| **Manager restart** | Reconcile algorithm: probe live bridges, adopt vs re-provision, dedupe **usb_path** |
| **Concurrent registrations** | One **PTY active** row per **`usb_path`**; reject or supersede duplicates |
| **Single-flight provisioning** | Mutex per **`usb_path`** during **Bridge starting** |
| **Async authorization** | States visible in **`GET_STATUS`** / diagnostic arrays; deny/timeout/retry rules |

**Unknowns:** IPC version field; max pending devices; heartbeat period; whether bridge holds reverse connection for full lifetime.

**Validation:** Design review only — no tablet, no binaries.

**Acceptance:** A4–A10 can cite frozen contract; supervision section labeled **provisional pending G1**.

**Rollback:** N/A.

**Dependencies:** A1 (preserve all verified findings).

**Exclusions:** Manager/bridge binaries; **no** assumption that **`waitpid(bridge_pid)`** will work.

---

### A3: Preserve and extract working bridge

**Objective:** Vendor **Termux-serial-tty @ 2fad53d** into **`android_usb_serial`**; preserve PTY-S2.

**Existing evidence:** Makefile, `ptyserial.cpp`, CPX deltas.

**Implementation scope:** Repo skeleton, LICENSE, build docs.

**Validation:** **TO VERIFY** — tablet build + manual **`termux-usb -e`**.

**Acceptance:** Parity with PTY-S2 without manager.

**Rollback:** Standalone fork still usable.

**Dependencies:** A1.

**Exclusions:** Manager, Termux:API, discovery patch.

---

### A4: Termux:API detailed metadata enumeration

**Objective:** Implement **G2** — permission-free structured USB metadata (**Stage 1 input**).

**Existing evidence:** [Termux:API metadata dependency](#termuxapi-metadata-dependency-gate-g2).

**Implementation scope (future):** **APK** `UsbAPI` + **`termux-usb.in`** / CLI; schema as in G2; deployment/rollback docs.

**Validation:** CPX connected — detailed action returns VID/PID/interfaces **without** dialog; **`termux-usb -l`** unchanged.

**Acceptance (G2):** All G2 acceptance bullets met.

**Rollback:** Reinstall prior Termux:API APK + `termux-api` package.

**Dependencies:** A2 (schema).

**Exclusions:** **Do not start A5** until G2 closed.

---

### A5: CDC-ACM candidate classification

**Objective:** Manager Stage 1 classifier: **0x02/0x02** comm + **0x0A** data; CPX VID/PID; exclude non-serial.

**Existing evidence:** A4 metadata contract; CPX profile 0x239A:0x8018.

**Implementation scope:** Classifier module consuming A4 JSON only — **no permission**.

**Validation:** Unit tests on recorded A4 JSON; tablet CPX → **Candidate**.

**Acceptance:** Non-CDC USB (if present) → **Not serial-capable**; no Termux open.

**Rollback:** Disable classifier → no Stage 2 triggers.

**Dependencies:** **A4 validated (G2 CLOSED)**. Not A6.

**Exclusions:** Vendor USB-serial chips (CH340/FTDI).

---

### A6: Manager singleton and supervision

**Objective:** Singleton, IPC server, state store, **provisional supervision** implemented per **closed G1** (registration + liveness + launcher **`waitpid`** only where runtime-proven).

**Blocked unless:** **G1 CLOSED** — all [acceptance criteria](#g1-acceptance-criteria-runtime) met.

**Implementation scope:** Manager binary; IPC server; **no** Stage 2 provisioning yet.

**Validation:** Second instance rejected; `PING` OK; registration handlers stub-tested if G1 allows.

**Acceptance:** G1-chosen liveness + shutdown + reconcile paths implemented; **not** **`waitpid(bridge_pid)`** unless G1 explicitly proved direct child.

**Rollback:** Stop manager.

**Dependencies:** A2, A3, **G1 CLOSED**.

**Exclusions:** Stage 2.

---

### A7: Asynchronous authorization and bridge provisioning

**Objective:** **`provision=true`** triggers async Termux auth + **`termux-usb -e`**; dedupe; deny/timeout.

**Implementation scope:** Stage 2 async worker; Termux spawn per G1.

**Validation:** See testing checklist items 4–11 (future).

**Acceptance:** No indefinite block; no duplicate bridges; pending state correct.

**Rollback:** Disable provision flag.

**Dependencies:** A5, A6, **G1**.

**Exclusions:** serial-discovery patch.

---

### A8: PTY registration, disconnect, stale cleanup

**Objective:** **PTY active** via bridge IPC registration; unplug teardown; **Stale** via **liveness** (not assumed **`waitpid`** on **`ptyserial`**).

**Dependencies:** A7, **G1 CLOSED**.

**Acceptance:** Only **PTY active** exported; ghost PTYs absent; USB unplug → **`remove`**; manager restart reconcile documented in A2 behaves as tested.

**Exclusions:** A9.

---

### A9: Android `serial-discovery` patch (Stage 3)

**Objective:** Apply **`patches/serial-discovery-v1.5.2-android.patch`**; **`sync_android.go`**; async manager IPC.

**Blocked if:** **G3 OPEN**.

**Implementation scope:** Patch in `android_usb_serial` only; experiment build.

**Validation:** `START_SYNC` without `/dev` error; poll **add** after async provision.

**Acceptance:** G3 checklist complete; Linux build unchanged.

**Rollback:** Remove patch.

**Dependencies:** A2, A8, **G3 CLOSED**.

**Exclusions:** Production install (A10).

---

### A10: Native build, install, Arduino CLI validation

**Objective:** Install discovery + run full test matrix; separate acceptance **A** vs **B**.

**Dependencies:** A9, M2.

**Exclusions:** Code::Blocks code.

---

### A11: Code::Blocks provisioning integration planning

**Objective:** Pinned **`android_usb_serial`** revision; manager autostart docs; **`board list` permission + refresh** UX note; Uno fallback.

**Dependencies:** A10.

**Exclusions:** M6–M8, firmware.

---

## Testing checklist (plan only — do not run in v5.0A)

Future validation (**A10** and cross-milestone):

1. No USB device connected.  
2. One CPX connected **without** prior permission.  
3. Stage 1: **Candidate** identified **without** permission dialog (metadata).  
4. **`board list`**: permission dialog when provisioning begins.  
5. User **grants** permission.  
6. Bridge starts; **PTY** created.  
7. Arduino CLI reports **`/dev/pts/N`** in **`detected_ports`**.  
8. User **denies** permission — discovery returns gracefully (no hang).  
9. Repeated **`board list`** — **no duplicate** prompts (same session policy).  
10. Repeated discovery — **no duplicate** bridges.  
11. USB disconnect — port **removed**.  
12. USB reconnect — **new** dynamic PTY.  
13. Two **concurrent** discovery clients.  
14. Existing bridge **survives** discovery subprocess restart.  
15. **Hello World** reception on listed PTY.  
16. **`ping` + LF** → **`pong`**.  
17. **No unrelated** terminal PTYs reported.  
18. Desktop **Linux/macOS/Windows** **`serial-discovery`** unchanged (build regression).  
19. **`board list` refresh** after async grant — second invocation sees new PTY when first completed during **pending** (**TO VERIFY**).  
20. Acceptance **A** vs **B** tested separately ([Board identity](#board-identity-and-matching-separate-acceptance)).

---

## Preservation constraints

- Working **USB→PTY** bridge behavior (PTY-S1/S2).  
- Native **Arduino CLI** (no source patches).  
- Installed **builtin tools** except **intentional** `serial-discovery` replacement with rollback.  
- Code::Blocks Android **setup** and wizard **Uno fallback**.  
- **No** CPX bootloader modification; **no** firmware upload in v5.0A.

---

## Remaining architectural uncertainties

1. **Bridge liveness transport** — held socket vs heartbeat-only (**A2** design; **G1** validate).  
2. **Whether `ptyserial` can outlive `termux-usb` bash** — affects orphan detection (**G1** runtime).  
3. **Safe signal shutdown** to **`ptyserial`** given non-child parentage (**G1**).  
4. **`waitpid()` on manager-spawned `termux-usb` launcher** — what exit status means vs bridge still running (**G1**).  
5. **Bounded wait** values that balance permission dialog UX vs CLI hang (A2/A10).  
6. **Retry after Authorization denied** — per-session vs per-plug (A7/A10).  
7. **Asynchronous permission** — multiple candidates; order of dialogs.  
8. **Orphan bridges** after manager crash / mid-**Bridge starting** — reconcile without duplicate PTY (A6/A8 + G1).  
9. **`termux-usb` hang** on Android 14+ broadcast path — timeout behavior.  
10. **PTY cross-session accessibility** (PTY-S2 caution) vs **`arduino-cli monitor`**.  
11. **Termux:API list-detail** upstream contribution vs forked APK (packaging).  
12. **`adafruit:samd`** installed for **`matching_boards`** — independent of provisioning.  
13. **M2** non-discovery init issues — still owned by v5.0 M2.

**Resolved at source (A1 — do not reopen without contradictory evidence):** Arduino CLI uses **START_SYNC** for ongoing discovery; **`board list`** reads watcher cache, not discovery **LIST**; **`Stop()`** cancels discovery context on pinned **`serial-discovery`**.

---

## Critical dependencies

| Dependency | Status |
|------------|--------|
| M1 **`serial-discovery@1.5.2`** install | **Done** (M1-G) — replaced at **A10** |
| **Termux:API** + **`termux-usb`** FD handoff | **Verified** (PTY-S2) |
| **Termux:API metadata (A4)** | **Required** — **G2 OPEN** until validated |
| **A5 CDC classifier** | After **G2 CLOSED** |
| **tbgitoo/Termux-serial-tty** @ **~2fad53d** | **Verified**; pin in A3 |
| **android_usb_serial** manager | **Not started** |
| **G1** supervision mechanism | **OPEN** — provisional IPC model in plan; **A2** documents; **G1** validates |
| User USB grant via Termux | **Required** for Stage 2 |
| **adafruit:samd** for CPX **matching_boards** | **TO VERIFY** |

---

## Explicit exclusions (documentation updates)

- No implementation, compilation, installation, USB permission requests, device open, bridge startup, CLI execution, Termux package changes, config changes, repo creation, **git commit**, or **git push** — except updating **`plans/versioning_plan_v5_0A.md`**.

---

## Document control

- **Created:** 2026-12-30  
- **Revised:** 2026-12-30 — post-A1 supervision correction: IPC registration/liveness model; **`waitpid(bridge_pid)` not assumed**; G1 acceptance expanded; A2 prerequisites  
- **Companion to:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md)  
- **References:** [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md), [android/patches/ctag_regex_test.patch](../android/patches/ctag_regex_test.patch) (patch discipline exemplar)