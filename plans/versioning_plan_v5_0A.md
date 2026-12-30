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
| **G1** Termux process ownership / supervision | **A6–A8** | **OPEN** — live tree captured (A3); IPC liveness + manager-spawn **waitpid** trial remain |
| **G2** Permission-free USB metadata | **A5**, **A7+** | **OPEN** until **A4** runtime validation |
| **G3** Android `serial-discovery` patch surface + protocol | **A9** implementation | **PARTIAL** — source + CLI **START_SYNC** documented (A1); Android build **A9** |

**Status of this document:** PLANNING ONLY. No implementation, builds, tablet operations, or git commits.

---

## Relationship to v5.0

| v5.0 milestone | Role | What v5.0A enables |
|----------------|------|-------------------|
| **M1** (builtin tools) | **Prerequisite (largely complete)** | Supplies native **`serial-discovery@1.5.2`** binary slot and build precedent (M1-F/G). |
| **M2** (CLI init) | **Partially unblocked**; **not a hard gate for A10** | M2 partial baseline: CLI already launches native **`serial-discovery`**; **A10** supplies evidence for M2 “warning-free **`board list`**” criterion after **A9**; M2 still owns non-discovery init issues. |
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
- **Five** Arduino builtin tools filesystem-installed under **`$HOME/packages/builtin/tools/`** (v5.0 M1 handoff): **`serial-monitor`**, **`serial-discovery`**, **`mdns-discovery`**, **`dfu-discovery`**, **`ctags`** — runtime CLI recognition deferred to **M2** / **A10**.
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

**Status: OPEN** — **A1 source** + **live A3 tree** (2026-12-30). Criteria **1–3** met; **`waitpid(bridge_pid)` rejected** for separate manager; **A6–A8** blocked until [G1 acceptance](#g1-acceptance-criteria-runtime) **5–8** (+ manager-spawn **waitpid** trial).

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

### A1 runtime observation (tablet, read-only, 2026-12-30 — no bridge)

| Check | Result |
|-------|--------|
| **`ptyserial` / bridge running** | **No** — `ps` showed no `ptyserial` or `termux-usb` bridge |
| Other Termux:API | `termux-api BatteryStatus` only |
| Live **pstree** / parent chain | **Not obtained** (no bridge running) |

### G1 live runtime observation (tablet, read-only, 2026-12-30 — A3 bridge active)

User-started **A3** bridge (**PTY-S2 parity**: Hello World, ping→pong). **USB** `/dev/bus/usb/001/002`, **PTY slave** `/dev/pts/1`. Investigation from a **second SSH session**; bridge **not** interrupted.

#### Measured process tree

| PID | PPID | PGID | SID | Stat | Command |
|-----|------|------|-----|------|---------|
| **13423** | 23934† | 13423 | 13423 | Ss | `bash -l` (login shell, **`/dev/pts/0`**) |
| **20084** | 13423 | **20084** | 13423 | S+ | `bash …/termux-usb -e ./ptyserial /dev/bus/usb/001/002` |
| **20085** | 20084 | 20084 | 13423 | S+ | `bash …/termux-callback 7` |
| **20099** | 20085 | 20084 | 13423 | R+ | `./ptyserial 7` |
| **20100** | 20099 | 20100 | 20100 | **Z** | `[ptyserial] <defunct>` (**`forkpty`** child zombie) |

†Parent **23934** not visible in `/proc` at inspect time (likely short-lived wrapper); launch was **manual under interactive shell**, not a future manager.

**`termux-api` / native client:** **absent** at runtime — consistent with **`execl(termux-callback)`** replacing the native image inside the open subshell (A1 source).

```text
bash -l (13423, session leader)
  └── termux-usb bash (20084, PGID leader)
        └── termux-callback bash (20085)
              └── ptyserial (20099)  ← bridge_pid for registration
                    └── [zombie ptyserial child] (20100)
```

**Parentage:** **`ptyserial` is not** a direct child of **`termux-usb`**; it is a **descendant** (callback bash → subprocess). **Not reparented** to `init` (PPid **20085** stable).

**Bridge identity (for IPC registration):**

| Field | Value |
|-------|--------|
| **`bridge_pid`** | **20099** |
| **`bridge_starttime`** (`/proc/20099/stat` field 22) | **29768444** |
| USB FD argv | **7** → `/dev/bus/usb/001/002` |
| Binary | `~/experiments/android_usb_serial-a3-20261230/bridge/ptyserial` |

#### `/proc` ownership (PID **20099**)

| FD | Target | Role |
|----|--------|------|
| **3** | `/dev/ptmx` | **PTY master** (parent after **`forkpty`**) |
| **4** | `/dev/pts/1` | **PTY slave** (opened in parent per `ptyserial.cpp`) |
| **7** | `/dev/bus/usb/001/002` | **Authorized USB device** (Termux-delivered FD) |

Stderr/stdout tied to **`/dev/pts/0`** (launch terminal), not the bridge slave.

#### `waitpid()` and manager supervision (runtime conclusion)

| Target PID | If future **manager** `fork/exec` **`termux-usb`** | **`waitpid(bridge_pid)`** from separate manager |
|------------|-----------------------------------------------------|--------------------------------------------------|
| **`termux-usb` bash (20084)** | **Category A** — direct child of manager **only when manager spawned 20084**; **`waitpid(20084)`** blocks until **entire** open pipeline exits (including **`ptyserial`**) | N/A |
| **`ptyserial` (20099)** | **Category B** — **not** manager’s direct child | **`ECHILD`** expected — confirmed by PPID chain under user shell (**20085**), not manager |

**Registered `bridge_pid` (20099)** does **not** become waitable by a **separate** manager process. **Primary supervision remains IPC liveness (A2)** + **`(bridge_pid, starttime)`** identity; optional **`waitpid(launcher_pid)`** only on **category A** when manager spawned **`termux-usb`**.

**Process group:** **`PGID 20084`** (`termux-usb` bash). **`kill(-20084, …)`** *might* affect the whole provision tree — **not tested** (read-only); treat as **UNVERIFIED** teardown shortcut.

**Category C (`ptyserial` outlives `termux-usb`):** **Not observed** — wrappers **20084** / **20085** still alive while **`ptyserial`** runs.

### Process supervision taxonomy (A1 — verified vs proposed)

Distinguish three process categories for manager design:

| Category | Examples | Manager relationship |
|----------|----------|------------------------|
| **A — Direct children of manager** | Optional: **`termux-usb` bash** (or wrapper script) if manager **`fork`/`exec`** or **`system()`** spawns provisioning | **`waitpid()`** applies **only** here, for PIDs the manager actually forked |
| **B — Descendants via Termux chain** | **`termux-api` → `execl` → `termux-callback` bash → `ptyserial` subprocess** inside **`$()`** substitution | **Not** guaranteed to be manager direct children; **ptyserial** is at least a **grandchild** of the **`termux-usb`** subshell (A1 source) |
| **C — Survive launcher exit** | **Not seen** in live capture (wrappers alive with bridge); still **possible** after manager crash — design keeps **orphan reconcile** |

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

**Normative detail:** [IPC v1](#ipc-design-a2-contract-v1) and [Bridge registration and liveness (A2)](#bridge-registration-and-liveness-a2). Summary — **process-independent** registration + persistent bridge socket ( **PROVISIONAL G1** ); **`waitpid(bridge_pid)` not assumed**; shutdown via **SHUTDOWN_BRIDGE** / **GOODBYE**; identity **`(bridge_pid, bridge_starttime)`**; manager restart reconcile per A2.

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

**G1 status: OPEN** — tree / ownership / **waitpid(bridge_pid)** inference **documented** (live A3 capture); IPC liveness, shutdown, unplug, and manager-spawned **waitpid** trials **outstanding**.

| # | Criterion | Evidence |
|---|-----------|----------|
| 1 | Live process-tree | **Done** — [G1 live runtime observation](#g1-live-runtime-observation-tablet-read-only-2026-12-30--a3-bridge-active) |
| 2 | Bridge parentage vs manager | **Done** for manual launch — **B**: `termux-usb` → `termux-callback` → **`ptyserial`**; **A** applies only if **manager** spawns **`termux-usb`** (**not yet tested** with manager) |
| 3 | USB FD + PTY ownership | **Done** — FD **7** → USB path; FD **3** `ptmx`, FD **4** `/dev/pts/1` on **`ptyserial`** |
| 4 | **`waitpid()` usability** | **Partial** — **`waitpid(20099)`** from separate manager **expected `ECHILD`** (PPid **20085**); manager-spawned **`waitpid(termux-usb_bash)`** **not exercised** |
| 5 | Bridge self-registration | **Open** — no manager socket in A3 run |
| 6 | Liveness mechanism | **Open** |
| 7 | Safe shutdown / USB unplug | **Open** |
| 8 | Manager restart reconcile | **Open** |

Until **5–8** close (and **4** manager-spawn trial): **A6–A8 blocked**. IPC supervision model **strengthened** by runtime tree; not **validated** end-to-end.

---

## Gate G3: Android serial-discovery compatibility

**Status: PARTIAL** (upstream @ **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** inspected read-only). **G3 must be CLOSED before A9 implementation.** IPC contract frozen in **A2** for **`sync_android`** client behavior; **A9 blocked** until Android build + desktop regression acceptance met.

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

**G3 status:** **PARTIAL** — **A2** IPC frozen for **A9** design; **not CLOSED** until Android build + desktop regression (**A9/A10**).

---

## Asynchronous authorization (Stage 2–3) — A2 contract

**Preferred flow (unchanged intent):**

1. **Discovery** (**START_SYNC**) → IPC **`LIST_PORTS` `provision=true`** — returns **immediately** (no block on permission dialog).
2. Manager refreshes Stage 1 → **Candidates**; starts async provisioning per [state machine](#manager-device-state-machine-a2).
3. Response **`ports[]`** = **PTY active** only; diagnostics in **`pending`**, **`denied`**, **`failed`**.
4. **`serial-discovery`** initial **`add`** burst + poll loop → later **`add`** after **BRIDGE_READY**.
5. **`arduino-cli board list`** may finish before async **`add`** — second list/refresh may be required (**A11** UX note).

**Timing (A2 defaults):**

| Policy | Value |
|--------|--------|
| **`LIST_PORTS` server work** | Must not block on Android permission UI |
| **Authorization dialog timeout** | **120 s** (manager marks **Authorization denied** if no grant) |
| **Bridge starting → Failed** | **180 s** without **BRIDGE_READY** + liveness |
| **Liveness grace after socket close** | **10 s** before **Stale** (provisional — **G1**) |
| **Denied retry** | New **`LIST_PORTS` `provision=true`** session or explicit **`provision` batch id** increment — **no** re-prompt within same batch |
| **Concurrent candidates** | Single-flight per **`usb_path`**; Android may serialize dialogs — queue FIFO by **`first_seen_at`** |
| **Duplicate prompts** | Suppressed when **Authorization pending**, **Bridge starting**, **PTY active**, or **Authorized** with live launcher |
| **Duplicate bridges** | Suppressed per **`usb_path`** while **Bridge starting** or **PTY active** |

**Three layers:**

1. **Manager** — authoritative state machine below.
2. **Discovery subprocess** — **START_SYNC** until **STOP**/**QUIT**; **`Stop()`** cancels Android poll context.
3. **`board list`** — one-shot; uses watcher cache filled by **START_SYNC** events (A1).

---

## Discovery and permission UX

`arduino-cli board list --format json` may **start** USB authorization for **Candidates** — **intentional**, not an architectural error. Safeguards and async rules: see [Asynchronous authorization](#asynchronous-authorization-stage-23) and **A2**.

---

## Manager device state machine (A2)

**Keys:** **`usb_path`** is the **session routing key** for Android USB device names (e.g. `/dev/bus/usb/001/002`). **It is not stable across replug** — replug yields a new path → treat as **new Detected**; previous row → **Disconnected**. **VID/PID** classify hardware; **`registration_id`** (UUID) identifies one bridge instance.

**`LIST_PORTS` visibility:** **`ports[]`** includes only **PTY active**. All other states appear in **`GET_STATUS`** / diagnostic arrays only.

| State | Entry | Permitted exits | Timeout | Retry | In `ports[]`? | In `GET_STATUS`? |
|-------|--------|-----------------|--------|-------|---------------|------------------|
| **Detected** | Stage 1 sees new **`usb_path`** | **Candidate**, **Not serial-capable**, **Disconnected** | — | — | No | Yes (`detected[]`) |
| **Candidate** | CDC (or A5) rules pass | **Authorization pending**, **Disconnected**, **Not serial-capable** (reclassify) | — | — | No | Yes (`candidates[]`) |
| **Not serial-capable** | Classifier reject | **Detected** (re-enumerate), **Disconnected** | — | — | No | Yes (`excluded[]`) |
| **Authorization pending** | **`LIST_PORTS` `provision=true`** + no active bridge; **`termux-usb -r`** or open path started | **Authorized**, **Authorization denied**, **Failed**, **Disconnected** | **120 s** → **Authorization denied** | Next provision **batch** only | No | Yes (`pending[]`) |
| **Authorization denied** | User deny/cancel or auth timeout | **Candidate** (new batch), **Disconnected** | — | New **`provision` batch** or new discovery session | No | Yes (`denied[]`) |
| **Authorized** | Termux reports grant (before **`termux-usb -e`**) | **Bridge starting**, **Failed**, **Disconnected** | **30 s** → **Failed** if no spawn | Same batch: manager may spawn once | No | Yes (`authorized[]`) |
| **Bridge starting** | Manager spawned **`termux-usb -e`**; awaits **REGISTER_BRIDGE** / **BRIDGE_READY** | **PTY active**, **Failed**, **Stale**, **Disconnected** | **180 s** → **Failed** | Manager may retry once per batch if **Failed** | No | Yes (`starting[]`) |
| **PTY active** | **BRIDGE_READY** accepted + liveness socket up + **`pty_path`** accessible | **Disconnected**, **Stale**, **Failed** | Liveness grace **10 s** | Re-provision only after **Stale**/**Disconnected** | **Yes** | Yes (`active[]`) |
| **Disconnected** | USB path absent from Stage 1 / unplug | *(terminal — prune after TTL)* | **300 s** record TTL | Replug → new **Detected** | No | Optional tombstone |
| **Failed** | Termux/attach/timeout errors | **Candidate** (new batch), **Disconnected** | — | New provision batch | No | Yes (`failed[]`) |
| **Stale** | Liveness lost; identity mismatch; unexpected **GOODBYE** | **Candidate** (new batch), **Disconnected** | — | After cleanup | No | Yes (`stale[]`) |

**Edge policies:**

| Event | Behavior |
|-------|----------|
| USB unplug during **Authorization pending** | → **Disconnected**; cancel Termux waiter; no **PTY active** |
| USB unplug during **Bridge starting** | → **Disconnected**; **SHUTDOWN_BRIDGE** if socket exists; launcher **waitpid** only if category A (**G1**) |
| Manager restart during auth | Reload state file; **Authorization pending** → **Candidate** (retry needs new **`provision=true`**); reconcile **PTY active** via bridge sockets |
| Grant after discovery client exited | Manager still completes **Bridge starting** → **PTY active**; next **`LIST_PORTS`** / poll sees port |
| Multiple serial devices | Independent state rows; single-flight per **`usb_path`**; dialog queue FIFO |

**Arduino output:** Only **PTY active** → serial ports. **`board list`** may start permission (**intentional**); **`LIST_PORTS(provision=true)`** must not block **START_SYNC**.

---

## Pluggable-discovery protocol (Stage 3 interaction)

Authoritative protocol reference: [Gate G3](#gate-g3-android-serial-discovery-compatibility). **Android:** **`StartSync` returns quickly**; manager IPC + poll goroutine drives **add/remove**; **`provision=true`** starts async Stage 2 without blocking on dialogs.

---

## IPC design (A2 contract v1)

**Framing:** **newline-delimited JSON (NDJSON)** — one UTF-8 JSON object per line, `\n` terminated, on a **Unix domain stream socket**. Each line ≤ **65536** bytes (reject larger with **`error` `message_too_large`** then close connection). **No** length-prefix alternative in v1.

| Topic | Specification |
|-------|----------------|
| **`ipc_version`** | **`1`** (integer on every object) |
| **Socket path** | `$HOME/.android_usb_serial/run/manager.sock` |
| **Directory** | `$HOME/.android_usb_serial/run/` mode **`0700`**; created at manager start |
| **State file** | `$HOME/.android_usb_serial/state/devices.json` mode **`0600`** (implementation detail for restart) |
| **Singleton lock** | `$HOME/.android_usb_serial/run/manager.lock` — **`flock(LOCK_EX\|LOCK_NB)`** |
| **PID file** | `$HOME/.android_usb_serial/run/manager.pid` — manager pid text |
| **Authentication** | **None on wire** — security = same **Termux uid** + **`0700`** dir; only local processes of app user may connect |
| **Request IDs** | Client **`id`**: string, unique per connection (UUID recommended) |
| **Response IDs** | **`id`** echoes request; bridge push messages use manager-generated **`id`** where applicable |
| **Errors** | `"ok": false`, `"error": { "code": "<snake_case>", "message": "..." }` |
| **Malformed JSON** | Log line; respond `{"ipc_version":1,"ok":false,"error":{"code":"invalid_json","message":"..."}}` if in request phase; **close** TCP-like stream after one error |
| **Unsupported `ipc_version`** | `error.code` = **`unsupported_ipc_version`**; close connection |
| **Client connect timeout** | **2 s** |
| **Request handling timeout** | Manager aborts work at **30 s** per request → **`timeout`** error ( **`LIST_PORTS`** must finish faster — no permission block) |

### Connection roles

| Role | First line after TCP connect | Lifetime |
|------|------------------------------|----------|
| **`client`** | Request with **`method`** (discovery, CLI helpers) | Short-lived: request/response pairs, then close |
| **`bridge`** | **`{"ipc_version":1,"type":"hello","role":"bridge","params":{"bridge_pid":…,"bridge_starttime":…}}`** | **Persistent** until **GOODBYE** or close — used for liveness (**provisional G1**) |

**`ENSURE_MANAGER`:** not defined in v1 — use **`PING`** + external start script.

### Envelope (client request / response)

**Request:**

```json
{"ipc_version":1,"id":"550e8400-e29b-41d4-a716-446655440000","method":"PING","params":{}}
```

**Success response:**

```json
{"ipc_version":1,"id":"550e8400-e29b-41d4-a716-446655440000","ok":true,"result":{}}
```

**Error response:**

```json
{"ipc_version":1,"id":"550e8400-e29b-41d4-a716-446655440000","ok":false,"error":{"code":"not_found","message":"usb_path unknown"}}
```

### Methods (client role)

#### `PING`

**Params:** `{}`  
**Result:** `{ "manager_version": "<semver>", "ipc_version": 1, "uptime_sec": <int> }`

Example:

```json
{"ipc_version":1,"id":"1","method":"PING","params":{}}
```

```json
{"ipc_version":1,"id":"1","ok":true,"result":{"manager_version":"0.1.0","ipc_version":1,"uptime_sec":42}}
```

#### `LIST_PORTS`

**Params:**

| Field | Type | Required |
|-------|------|----------|
| `provision` | boolean | yes |
| `provision_batch` | string | no — client UUID; manager suppresses duplicate prompts within batch |

**Result:**

| Field | Type |
|-------|------|
| `ports` | array — **PTY active only** |
| `provision_batch` | echoed or assigned |
| `pending` | optional diagnostic: `{ "usb_path", "vid", "pid", "state" }` |
| `denied` | optional: `{ "usb_path", "reason", "at" }` |
| `failed` | optional: `{ "usb_path", "reason", "at" }` |

**`ports[]` element:**

```json
{
  "usb_path": "/dev/bus/usb/001/002",
  "pty_path": "/dev/pts/7",
  "vid": "0x239A",
  "pid": "0x8018",
  "registration_id": "6ba7b810-9dad-11d1-80b4-00c04fd430c8",
  "bridge_pid": 12345,
  "bridge_starttime": 12345678901234,
  "registered_at": "2026-12-30T12:00:00Z"
}
```

**Semantics:** `provision: true` → refresh Stage 1, enqueue async auth/bridge for **Candidates** without **PTY active**; return **immediately**. `provision: false` → no new permission; current **PTY active** only. **Never** put **Candidate** rows in **`ports[]`**.

Example:

```json
{"ipc_version":1,"id":"2","method":"LIST_PORTS","params":{"provision":true,"provision_batch":"batch-abc"}}
```

#### `GET_STATUS`

**Params:** optional `{ "usb_path": "..." }` — if omitted, full snapshot.

**Result:** `{ "devices": [ { "usb_path", "vid", "pid", "state", "registration_id", "pty_path", "updated_at", "last_error" } ], "summary": { "active": 1, "pending": 0 } }` — all states from [state machine](#manager-device-state-machine-a2).

### Methods (bridge role — on persistent connection)

**`REGISTER_BRIDGE`** — sent after **`forkpty`**, when **`pty_path`** is known (may be before USB attach completes).

**Params:**

| Field | Type | Required |
|-------|------|----------|
| `usb_path` | string | yes |
| `bridge_pid` | int | yes |
| `bridge_starttime` | int64 | yes — Linux **`/proc/pid/stat`** field 22 (jiffies) |
| `pty_path` | string | yes |
| `vid` | string | yes — `0xXXXX` |
| `pid` | string | yes — `0xXXXX` |
| `ipc_version` | int | yes — bridge speaks **`1`** |
| `provision_generation` | int | no — manager-assigned gen from env when spawning |

**Result:** `{ "registration_id": "<uuid>", "accepted": true, "state": "bridge_starting" }` or **`ok: false`** (`duplicate_registration`, `unknown_usb_path`, `permission_not_granted`, `pty_not_accessible`, `identity_rejected`).

**`BRIDGE_READY`** — after USB attach + main I/O loop entered.

**Params:** `{ "registration_id": "<uuid>" }`  
**Result:** `{ "state": "pty_active" }` — manager exports in **`LIST_PORTS` `ports[]`**.

**Justification:** split lets manager expose **`pty_path`** early for debugging while withholding **`ports[]`** until data plane is live.

**Manager → bridge (same socket, NDJSON push):**

**`SHUTDOWN_BRIDGE`:** `{ "type": "event", "event": "SHUTDOWN_BRIDGE", "id": "…", "params": { "registration_id": "…", "reason": "manager_shutdown|usb_removed|superseded" } }`  
Bridge must reply **`GOODBYE`** then exit.

**`GOODBYE`** (bridge → manager): `{ "type": "goodbye", "params": { "registration_id": "…", "reason": "shutdown_ack|usb_lost|error" } }`

**No separate `HEARTBEAT` method in v1** — persistent connection + optional manager **`PING`** event every **60 s** on idle bridge sockets if half-open detection needed (**provisional G1**).

### Bridge registration rules (summary)

See [Bridge registration and liveness](#bridge-registration-and-liveness-a2).

### Supervision note

IPC liveness is **PROVISIONAL** pending **G1**. **`waitpid(bridge_pid)`** is **not** part of v1 contract. Launcher **`waitpid`** only for manager-spawned **`termux-usb`** (**G1**).

**Rejected:** world-readable status files; TCP listeners.

**Fallback path (if `$HOME` socket fails SELinux checks in implementation):** `$PREFIX/var/android_usb_serial/run/manager.sock` — same protocol; document in **A6** tablet test.

---

## Bridge registration and liveness (A2)

### Identity dimensions

| Identity | Purpose |
|----------|---------|
| **Bridge process** | **`(bridge_pid, bridge_starttime)`** — disambiguates PID reuse |
| **USB device (session)** | Current **`usb_path`** + **`vid`/`pid`** — routing; path changes on replug |
| **PTY** | **`pty_path`** — serial-discovery **`address`**; dynamic **`/dev/pts/N`** |
| **Registration** | **`registration_id`** (UUID) — one bridge instance row in manager |

### When **`PTY active`**

All must hold:

1. **`BRIDGE_READY`** accepted for **`registration_id`**.
2. **Persistent bridge socket** connected (or within **10 s** grace after reconnect — **G1**).
3. **`pty_path`** exists and is readable by Termux uid (implementation check).
4. Device row not **Disconnected** / **Stale**.

### Duplicate / invalid registration

| Case | Manager action |
|------|----------------|
| Duplicate **`registration_id`** | Idempotent ack if payload matches; else **`duplicate_registration`** |
| Second bridge same **`usb_path`** while **PTY active** | Reject new **`REGISTER_BRIDGE`** or supersede after **SHUTDOWN_BRIDGE** on old (**single bridge per device**) |
| Unknown **`usb_path`** (not in **Authorized** / **Bridge starting**) | **`unknown_usb_path`** unless Stage 1 **Candidate** + grant inferred |
| After **Authorization denied** | Reject until new provision batch |
| After manager restart | Bridge reconnects → **REGISTER_BRIDGE** + **BRIDGE_READY**; manager adopts if **`(pid,starttime)`** + **`pty_path`** match reconcile probe |
| Unexpected process / wrong **starttime** | **`identity_rejected`**; do not **SIGKILL** without **G1** |
| Inaccessible **PTY** | **`pty_not_accessible`**; remain **Bridge starting** or **Failed** |
| Stale instance (old gen) | **SHUTDOWN_BRIDGE** + **Stale** row |

### Liveness dimensions (do not conflate)

| Signal | Indicates |
|--------|-----------|
| **Socket open** | Bridge process likely alive **or** hung without closing (**provisional**) |
| **Socket close** | **Not** proof of USB unplug — start **10 s** grace → **Stale** if no **GOODBYE** |
| **USB health** | Internal to **`ptyserial`** loop exit → **GOODBYE** / close |
| **PTY usability** | **`pty_path`** node + **PTY active** state |

### Shutdown and forced termination

1. **Preferred:** **`SHUTDOWN_BRIDGE`** on bridge socket → bridge **GOODBYE** → close USB/PTY.
2. **Manager graceful shutdown:** signal live bridges **SHUTDOWN_BRIDGE**; **do not** require killing all bridges by default — operator policy flag **`--stop-bridges`** (**A6**).
3. **Forced:** **`SIGTERM`** to **`(bridge_pid, bridge_starttime)`** verified via **`/proc`** only after **G1** — never **`kill(pid)`** on PID alone.
4. **Launcher:** **`waitpid`** on **`termux-usb`** child PID only (**category A**, **G1**).

### Manager restart / bridge reconnect

1. Acquire lock; if pidfile stale, remove dead socket.
2. Load **`devices.json`**; mark non-active rows **Stale** unless reconcile succeeds within **30 s**.
3. Accept bridge **hello** + **REGISTER_BRIDGE** from orphans; match **`usb_path`** + **`(pid,starttime)`** + **`pty_path`**.
4. Do not auto-spawn duplicate **`termux-usb -e`** if **PTY active** reconcile succeeds.

---

## serial-discovery Android patch (minimal)

### Problem

With **`GOOS=android`**, Go includes **`sync_linux.go`**, which calls **`go.bug.st/serial/enumerator`** and **`uevent`** against **`/dev`** — fails on Termux (**permission denied**).

### Minimal patch strategy (source-backed)

1. **Narrow Linux build tag** on existing sync file: change first line of `sync/sync_linux.go` to  
   `//go:build linux && !android`  
   (or equivalent) so Android **does not** compile the Linux udev path.
2. **Add** `sync/sync_android.go` with `//go:build android`:
   - **`Start(ctx, eventCB, errorCB)`** — implement [A9 IPC client](#a9-android-serial-discovery-patch-stage-3) against **IPC v1** (`LIST_PORTS`, NDJSON socket **`manager.sock`**).
   - **`Stop()`** cancels poll context (required by G3 / A2).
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

**Adaptations (minimal):** After **`PTY_SLAVE`**, connect manager **bridge** socket; **REGISTER_BRIDGE** + **BRIDGE_READY** per [IPC v1](#ipc-design-a2-contract-v1); preserve stderr **`PTY_SLAVE=`** for manual PTY-S2; optional **`--manager-socket`** env; avoid breaking PTY-S1/S2 when manager absent.

**Verified invocation to preserve:**

```sh
termux-usb -r /dev/bus/usb/001/002
export LD_LIBRARY_PATH="$PWD/bin"
termux-usb -e ./ptyserial /dev/bus/usb/001/002
```

(Paths and **`LD_LIBRARY_PATH`** remain deployment-specific.)

---

## Lifecycle and process ownership (A2)

### Manager startup

1. Create **`$HOME/.android_usb_serial/run/`** (`0700`) if missing.
2. Open **`manager.lock`**; **`flock(LOCK_EX|LOCK_NB)`** — on failure, read pidfile: if peer **`PING`** ok → exit **0** (already running); else steal lock (stale).
3. Write **`manager.pid`**; bind **`manager.sock`** (unlink stale socket if no live listener).
4. Load **`devices.json`**; run [restart reconcile](#manager-restart--bridge-reconnect).
5. Listen; accept **`client`** and **`bridge`** connections per [IPC v1](#ipc-design-a2-contract-v1).

### Existing manager detection

Second instance: cannot acquire lock → optional **`PING`** via client socket → exit. Clients always use socket; no secondary API.

### Stale socket recovery

If **`manager.sock`** exists but **`PING`** fails and pidfile pid dead: unlink socket + pidfile, continue start.

### Manager shutdown modes

| Mode | Bridges | Socket/pid |
|------|---------|------------|
| **Graceful** (`SIGTERM`, `--stop`) | Default: **SHUTDOWN_BRIDGE** to all; optional **`--leave-bridges`** | Clean unlink after drain **30 s** |
| **Crash** | Orphans may survive | Next start reconcile |
| **Termux/App kill** | All processes die | User restarts |

### Bridge and discovery independence

| Event | Behavior |
|-------|----------|
| **Bridge start** | **`termux-usb -e`** (PTY-S2); bridge **`hello`** + **REGISTER_BRIDGE** / **BRIDGE_READY**; no cross-process USB FD |
| **Monitor bridge** | **Provisional:** persistent bridge socket + [identity rules](#bridge-registration-and-liveness-a2); not **`waitpid(bridge_pid)`** |
| **Arduino CLI / discovery exit** | **`STOP`** cancels **`sync_android`** poll; **bridges unaffected** |
| **Code::Blocks exit** | Manager optional daemon |
| **USB unplug** | Bridge exits → **GOODBYE** or socket close → **Disconnected** / **Stale** → discovery **`remove`** |
| **Bridge crash** | Socket close → grace → **Stale**; retry on new **`provision`** batch per state machine |

Use **POSIX** `fork`/`signal`/`fcntl` flock — **`waitpid()`** only for **category-A launcher** children (**G1**).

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
| **A2** | IPC v1 contract, state machine, lifecycle (**DESIGN COMPLETED**) | — |
| **A3** | Bridge vendor into `android_usb_serial` | **COMPLETED** (build + PTY-S2 on A3 experiment binary) |
| **A4** | Termux:API detailed USB enumeration | **G2** |
| **A5** | CDC-ACM candidate classification | **G2** closed |
| **A6** | Manager singleton + supervision | **G1** closed |
| **A7** | Async authorization + provisioning | G1 |
| **A8** | PTY registration + disconnect | G1 |
| **A9** | `serial-discovery` Android patch | **G3** closed |
| **A10** | Build/install + CLI validation (**M2 not a hard gate**) | **A9** |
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

**Dependencies delivered:** **A2** completed (design); **A3+** may cite IPC v1; **A6–A8** blocked on **G1 CLOSED**; **A9** blocked on **G3 CLOSED** (build).

**Exclusions honored:** No build, USB, bridge start, CLI run, packages.

---

### A2: IPC, manager lifecycle, authorization state model

**Status:** **DESIGN COMPLETED** (2026-12-30). Planning-only; no files in **`android_usb_serial`**.

**Objective:** Freeze **IPC v1** ([IPC design](#ipc-design-a2-contract-v1)), [device state machine](#manager-device-state-machine-a2), [bridge registration/liveness](#bridge-registration-and-liveness-a2), [manager lifecycle](#lifecycle-and-process-ownership-a2), [async authorization](#asynchronous-authorization-stage-23--a2-contract).

**Preserved A1 findings:** bridge @ **`2fad53d70a3d0f56397549f5c9b748967c4103bd`**; PTY-S2; Termux FD handoff; **`ptyserial`** owns FD/PTY; no **`waitpid(bridge_pid)`**; **G1 OPEN**; **G3 PARTIAL**; CLI **START_SYNC** + watchersCache.

**Supervision:** Persistent bridge socket + **REGISTER_BRIDGE** / **BRIDGE_READY** / **GOODBYE** — explicitly **PROVISIONAL** until **G1** runtime signs off (optional 60 s manager **PING** on bridge socket).

**Unresolved (does not block A3–A5 design):**

| Item | Owner |
|------|--------|
| SELinux acceptability of **`$HOME/.android_usb_serial`** socket | **A6** tablet |
| Half-open detection needs beyond TCP-ish close | **G1** |
| Exact **`--stop-bridges`** default | **A6** product choice |

**Validation:** Contract completeness for implementation — satisfied in this plan.

**Acceptance:** **A4–A11** and **A9** cite **IPC v1** and state machine; implementation milestones remain **not started**.

**Dependencies:** A1.

**Exclusions:** No repo files; no binaries; no **`waitpid(bridge_pid)`** assumption.

**Deliverables location:** This document is authoritative until copied to **`android_usb_serial/docs/`** in a later implementation milestone.

---

### A3: Preserve and extract working bridge

**Status:** **COMPLETED** (2026-12-30). Sources vendored, tablet build **SHA=c646cecb…**; PTY-S2 live on **`~/experiments/android_usb_serial-a3-20261230/bridge`** (user-verified Hello World / ping→pong).

**Objective:** Vendor **Termux-serial-tty @ 2fad53d** into sister repo **`android_usb_serial`**; preserve Termux / Arduino interface contracts; no manager.

#### Source provenance and inventory

| Location | `HEAD` | Working tree |
|----------|--------|----------------|
| Dev **`../Termux-serial-tty`** | `2fad53d70a3d0f56397549f5c9b748967c4103bd` | **Clean** (matches pin) |
| Tablet **`~/git/Termux-serial-tty`** | Same | **Dirty:** `ptyserial`, `bin/libusbuart.so`, `examples/ptyserial.o`; **untracked:** `pty.log` (~38 MB) |

**Necessary sources for `ptyserial` + `libusbuart.so`:** `include/usbuart.h`; `src/{capi,cdc_acm,ch34x,core,ftdi,generic,log,pl2303}.{cpp,inc}` + `usbuart.hpp`, `vector_lock.hpp`; `examples/ptyserial.cpp`; `LICENSE` (LGPL-2.1 USBUART); `Makefile` (adjusted copy in vendor tree).

**Excluded from vendor tree:** `endplist/`, `examples/uartcat.cpp`, `ptybash`/`ptyslirp`, all prebuilt **`ptyserial`** / **`bin/libusbuart.so`** / `*.o`, `pty.log`, `.DS_Store`.

**CPX-specific:** `src/cdc_acm.cpp` — VID **0x239a** PID **0x8018**, bulk **0x83** IN / **0x02** OUT.

**Licensing:** USBUART Library — **GNU LGPL v2** (`bridge/LICENSE`); retain attribution to Eugene Hutorny / Termux-serial-tty fork.

#### Termux USB launch contract (preserved)

| # | Behavior |
|---|----------|
| 1 | **`-r <usb_path>`** — `ACTION=permission`, `--ez request true`; Android permission UI; no FD to shell |
| 2 | **`-e ./ptyserial <usb_path>`** — `ACTION=open`, `TERMUX_CALLBACK=./ptyserial`; blocking `termux-api Usb -a open` |
| 3 | Callback binary from **`termux-callback`** bash: `$TERMUX_CALLBACK "$@"` → **`ptyserial`** subprocess |
| 4 | Authorized USB FD via **`execl(termux-callback, "<fd>")`** chain → **last argv integer** to **`ptyserial`** (not manager cross-process FD) |
| 5 | **`-E`** / **`TERMUX_USB_FD`** env — **not** used in PTY-S2 baseline; argv path only |
| 6 | **`ptyserial`** owns USB FD + **PTY master**; stderr **`PTY_SLAVE=/dev/pts/N`** |
| 7 | **CWD / `LD_LIBRARY_PATH`** — run from bridge dir with **`LD_LIBRARY_PATH=$PWD/bin`** for `libusbuart.so` |
| 8 | Line settings at attach: **`_115200_8N1r`** (`examples/ptyserial.cpp`) |

Reference checkout **`~/git/Termux-serial-tty/ptyserial`** SHA-256 **unchanged** in A3 (`c646cecb…`).

#### Arduino serial-discovery conventions (v1.5.2 @ `fcbd39ac…`)

From `sync/toDiscoveryPort` (future manager → discovery mapping):

| Field | Convention |
|-------|----------------|
| **Address** / **AddressLabel** | POSIX path e.g. **`/dev/pts/N`** |
| **Protocol** | **`serial`** |
| **Properties `vid` / `pid`** | strings **`0x` + hex** (e.g. `0x239A`, `0x8018`) |
| **Events** | **`add`** / **`remove`** under **START_SYNC**; remove uses **Address** + **Protocol** only |

Bridge/manager must supply **PTY path** + **VID/PID** for **`toDiscoveryPort`-compatible** `discovery.Port` — no USB path as serial address.

#### Arduino serial-monitor conventions (v0.15.0 @ `13b8e805…`)

Source-level (**M3** runtime still separate):

| Topic | Behavior |
|-------|----------|
| Open | `serial.Open(boardPort, mode)` — **`boardPort`** is discovery **address** string |
| PTY path | **`/dev/pts/N`** accepted as normal POSIX device name on Linux/Android |
| Mode | Baud **enum** (default **9600** in descriptor; CPX bridge uses **115200** at USB layer — monitor baud must match sketch) |
| DTR/RTS | `SetDTR` / `SetRTS` after open (pluggable-monitor **OPEN** path) |
| Disconnect | Read/write errors / EOF from `go.bug.st/serial` |

PTY bridge multiplexes USB↔PTY; monitor talks to **slave** PTY like a TTY.

#### Extraction layout (`android_usb_serial`)

```
bridge/
  LICENSE, Makefile, README.md
  include/usbuart.h
  src/*.cpp, src/*.hpp, src/pl2303.inc
  examples/ptyserial.cpp
```

**Build adjustments (recorded):**

1. **`BUILD-DIR`**: `build/` under `bridge/` (was `~/usbuart-termux`).
2. Dropped unused **`libusb/libusb`** include path (Termux: **`pkg-config libusb-1.0`**).
3. Removed unused example targets (`uartcat`, `test`) from vendor **Makefile**.
4. **`Makefile.orig`** — unmodified upstream copy for diff reference (not shipped to tablet).

#### Native build validation (tablet)

**Experiment dir (isolated):** `~/experiments/android_usb_serial-a3-20261230/bridge` — does **not** overwrite `~/git/Termux-serial-tty/ptyserial`.

**Commands:**

```sh
cd ~/experiments/android_usb_serial-a3-20261230/bridge
make clean all ptyserial
```

**Toolchain:** clang **21.1.8** (`aarch64-unknown-linux-android24`); **libusb-1.0** **1.0.30**; **`-std=c++1y`**, **`-fPIC`**, **`-O0`**, **`-s`** on link.

**Result:** **exit 0**; `bin/libusbuart.so` **265984** bytes; **`ptyserial`** **37096** bytes, **ELF64 AArch64**.

**SHA-256 `ptyserial`:** `c646cecb172d9e81ca02d8ea9f65b43849161b0db86116dd3db03043462e14c8` — **matches** known-good reference (byte-identical to `~/git/Termux-serial-tty/ptyserial`).

**Dynamic deps (`readelf -d`):** `libusbuart.so`, `libusb-1.0.so`, `libc++_shared.so`, `libdl.so`, `libm.so`, `libc.so` — **no glibc** (Bionic/Termux).

**Runtime PTY-S2:** **UNVERIFIED** in A3 (no USB permission / bridge start). **Manual test:** from experiment dir, authorized CPX, `termux-usb -e ./ptyserial <dynamic_path>`, Hello World / ping→pong; confirm reference tree binary untouched.

#### Acceptance checklist

| # | Criterion | A3 |
|---|-----------|-----|
| 1 | Source transferred | **Yes** |
| 2 | Native build succeeds | **Yes** |
| 3 | Termux FD argv contract preserved | **Yes** (source unchanged) |
| 4 | PTY-S2 runtime parity | **Yes** (user manual test on A3 experiment `ptyserial`, `/dev/pts/1`, USB `001/002`) |

**Rollback:** Reference **`Termux-serial-tty`** and tablet **`~/git/Termux-serial-tty`** untouched; remove experiment dir if desired.

**Dependencies delivered:** **A4+** may reference `android_usb_serial/bridge`; **A6+** adds IPC to bridge later.

**Exclusions honored:** No manager, IPC code, discovery patch, Termux/Arduino upstream edits, package installs, commits.

**Docs:** `android_usb_serial/bridge/README.md`, root `README.md`.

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

**Objective:** Apply **`patches/serial-discovery-v1.5.2-android.patch`**; **`sync_linux.go`** → `linux && !android`; add **`sync_android.go`** IPC client per **A2 v1**.

**Blocked if:** **G3** not **CLOSED** (Android compile + desktop linux regression).

**IPC client behavior (must match A2):**

| # | Requirement |
|---|-------------|
| 1 | On **`Start`**: connect **`manager.sock`** (**2 s** timeout) |
| 2 | First call **`LIST_PORTS` `provision=true`** (non-blocking async Stage 2) |
| 3 | Immediate **`eventCB("add", port)`** for each **`result.ports[]`** (**PTY active** only) |
| 4 | Background poll: **`LIST_PORTS` `provision=false`** every **1 s** (tunable); diff with **`processUpdates`** / **`portListHas`** from **`sync.go`** |
| 5 | Emit **`add`** when new PTY after authorization; **`remove`** on disconnect/**Stale** |
| 6 | **`Stop()`** / context cancel: stop poll goroutine; close IPC; return without leaking goroutines |
| 7 | Manager absent: **`errorCB`** once; empty port set — **no `/dev`** enumeration |
| 8 | IPC errors: exponential backoff reconnect **max 3** per poll cycle; do not block **START_SYNC** return |
| 9 | Map **`vid`/`pid`** properties **`0xXXXX`** on each **`discovery.Port`** |
| 10 | Preserve pluggable-discovery handler protocol (**HELLO** unchanged); **no Arduino CLI** changes |

**A1 preserved:** CLI uses **START_SYNC**; initial **`board list`** may complete before async **add**; **Stop** cancels context.

**Validation:** `GOOS=android GOARCH=arm64` build; **`START_SYNC`** without **`open /dev`** error; desktop **`GOOS=linux`** unchanged.

**Acceptance:** [G3 checklist](#gate-g3-android-serial-discovery-compatibility) complete.

**Rollback:** Remove patch; restore **`.bak`** binary at A10.

**Dependencies:** **A2 DESIGN COMPLETED** (IPC contract); **A8** (integrated system — implementation order); **G3 CLOSED**.

**Exclusions:** Production install to **`packages/builtin/tools/`** (**A10**).

---

### A10: Native build, install, Arduino CLI validation

**Objective:** Build/install patched **`serial-discovery@1.5.2`** + exercise manager/bridge stack; feed evidence back to **M2** without requiring M2 closure first.

**Prerequisites (not M2 complete):**

| Prerequisite | Note |
|--------------|------|
| **A9** completed | Patched discovery binary |
| Manager + bridge path | **A6–A8** (or agreed minimal manual manager for early A10 smoke — document in runbook) |
| **M2 partial baseline** | Native **`serial-discovery`** already launched by CLI on tablet (v5.0) |

**Sequence (dependency correction):**

1. M2 partial: CLI invokes native builtin **`serial-discovery`** (already demonstrated).
2. **A9** Android adapter binary.
3. **A10** install + validation matrix below.
4. **A10** evidence helps close M2 “**`board list`** without builtin download/flavor warnings” — **do not mark M2 complete in A10**.

**Acceptance (verify separately):**

| ID | Criterion |
|----|-----------|
| **A10-A** | Arduino CLI initializes without builtin tool download/flavor errors for the five indexed tools |
| **A10-B** | **START_SYNC** succeeds — no **`open /dev: permission denied`** |
| **A10-C** | **`detected_ports[].port.address`** = **`/dev/pts/N`** ([acceptance A](#two-acceptance-conditions)) |
| **A10-D** | Port **`vid`/`pid`** properties preserved (`0x` prefix) |
| **A10-E** | **`matching_boards`** FQBN for CPX when **`adafruit:samd`** installed ([acceptance B](#two-acceptance-conditions)) |
| **A10-F** | Async permission + second **`board list`** sees new PTY |
| **A10-G** | No duplicate bridges or permission prompts (same batch policy) |
| **A10-H** | Disconnect/reconnect → **`remove`** then new dynamic PTY |

**Dependencies:** **A9**; M2 partial baseline only — **not** full M2 completion.

**Exclusions:** Code::Blocks code; marking **M2** milestone complete.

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

**G1 (runtime — supervision not validated):**

1. Persistent bridge socket vs half-open stalls — optional 60 s **PING** sufficient?  
2. Whether **`ptyserial` outlives `termux-usb` bash** — orphan/reconcile edge cases.  
3. Safe **signal** shutdown after **`(pid,starttime)`** verification.  
4. **`waitpid()` on `termux-usb` launcher** semantics vs live **`ptyserial`**.

**G2:** Termux:API **list-detail** delivery (**A4**).

**G3:** Android **`sync_android.go`** compile; desktop linux regression (**A9/A10**).

**Implementation tuning (A6–A10):**

5. **`$HOME` socket** vs **`$PREFIX/var`** fallback on tablet SELinux.  
6. **`termux-usb` hang** on Android 14+ — manager timeout vs **Failed** state.  
7. **PTY cross-session** monitor accessibility (PTY-S2).  
8. **`adafruit:samd`** present for acceptance **B**.  
9. **M2** non-discovery init (data dir, index) — v5.0 M2; **A10** feeds discovery-related M2 evidence only.

**Resolved (A1/A2 — do not reopen without contradictory evidence):** Termux launch chain; CLI **START_SYNC** + watchersCache; IPC **NDJSON v1** contract; async **`LIST_PORTS`**; state machine; five named builtin tools; **A10** does not require full **M2**.

---

## Critical dependencies

| Dependency | Status |
|------------|--------|
| M1 **`serial-discovery@1.5.2`** install | **Done** (M1-G) — replaced at **A10** |
| **Termux:API** + **`termux-usb`** FD handoff | **Verified** (PTY-S2) |
| **Termux:API metadata (A4)** | **Required** — **G2 OPEN** until validated |
| **A5 CDC classifier** | After **G2 CLOSED** |
| **tbgitoo/Termux-serial-tty** @ **2fad53d** | **Verified**; reference unchanged |
| **`android_usb_serial/bridge`** | **A3 COMPLETED** — vendored + built + PTY-S2 runtime |
| **android_usb_serial** manager | **Not started** |
| **G1** supervision mechanism | **OPEN** — IPC v1 **DESIGN** in **A2**; runtime validation **G1** |
| **A2** IPC / state machine | **DESIGN COMPLETED** (plan authoritative) |
| **M2** full completion | **Not required for A10**; partial baseline + **A10** evidence |
| User USB grant via Termux | **Required** for Stage 2 |
| **adafruit:samd** for CPX **matching_boards** | **TO VERIFY** |

---

## Explicit exclusions (documentation updates)

- No implementation, compilation, installation, USB permission requests, device open, bridge startup, CLI execution, Termux package changes, config changes, repo creation, **git commit**, or **git push** — except updating **`plans/versioning_plan_v5_0A.md`**.

---

## Document control

- **Created:** 2026-12-30  
- **Revised:** 2026-12-30 — **G1** live process tree (A3 bridge); **`waitpid(bridge_pid)` ECHILD** inference; A3 runtime verified by user  
- **Companion to:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md)  
- **References:** [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md), [android/patches/ctag_regex_test.patch](../android/patches/ctag_regex_test.patch) (patch discipline exemplar)