# Android Arduino runtime — architecture, integration, and reproducibility reference

**Document type:** Engineering reference (not a milestone diary).  
**Inspection window:** 2026-12-31 — source read on host checkouts; tablet metadata via read-only SSH (`android-tablet`, Termux **aarch64**).  
**Authoritative plans (not modified by this task):** [versioning_plan_v5_0.md](../plans/versioning_plan_v5_0.md), [versioning_plan_v5_0A.md](../plans/versioning_plan_v5_0A.md), [versioning_plan_v5_0A_done.md](../plans/versioning_plan_v5_0A_done.md), [versioning_plan_v5_0A_A8H_cleanup.md](../plans/versioning_plan_v5_0A_A8H_cleanup.md).  
**Related investigation:** [Arduino CLI builtin-tool discovery on Termux](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md).  
**Supplementary early evidence (superseded where later A4–A10 contradict):** [Android CodeBlocks ArduinoCLI Debug Log](../plans/thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md) (Mathis, 2026-12-28/29).

---

## Native build provenance (summary statement)

**All Android ARM64 executables in the tablet Arduino toolchain were built natively on the Android tablet in Termux** (`GOOS=android`, `GOARCH=arm64` for Go tools; **Clang** for C/C++ bridge and **ctags**). The Mac hosts **source editing**, planning, and **SSH coordination**; **no macOS→Android cross-compilation** was used for the verified toolchain (per [versioning_plan_v5_0.md](../plans/versioning_plan_v5_0.md) M1 milestones).

**Caveat:** The full stack has **not** been rebuilt end-to-end on a **clean device** in one automated run. The working tablet is the result of **staged M1 experiments**, **A6–A10 validation**, and **A8-H H3** copy/install scripts (**DERIVED / PARTIALLY DEMONSTRATED** reproducibility).

| Build environment (tablet, observed) | Value |
|--------------------------------------|--------|
| Architecture | `aarch64` |
| Go | **go1.27.5 android/arm64** |
| C/C++ | **clang 21.1.8** (Termux) |
| Typical native build location | `~/experiments/*-m1*` trees, `~/git/android_usb_serial/{manager,bridge}`, `~/experiments/a9-serial-discovery-20261231/` |

---

## 1. Executive architecture

### 1.1 Purpose and scope

This reference describes the **working Android/Termux Arduino development stack** that connects:

- **Adafruit Circuit Playground Express (CPX)** in USB application mode (**VID `0x239A`**, **PID `0x8018`**),
- **Termux** as a POSIX runtime,
- **`android_usb_serial` manager + bridge** (USB file descriptor → PTY),
- **Patched Arduino `serial-discovery`** (manager IPC, not `/dev` enumeration),
- **Arduino CLI** board/port discovery,
- **Code::Blocks** (native tablet build under `~/git/codeblocks-macos`) as the long-term IDE and future **A11** provisioning orchestrator.

**Code::Blocks ↔ Arduino CLI boundary:** The IDE wizard and Serial Monitor historically invoke **`arduino-cli`** as a subprocess (e.g. `board list --format json`, `monitor -p …`). **Direct CLI** `board list` with the manager stack is **VERIFIED** (A10). **Wizard-driven** board discovery through the IDE UI remains **NOT TESTED** in A10 (early sessions showed a Termux permission/security prompt and an incomplete board list — **historical**, not a statement about current CLI behavior).

**Out of scope:** Bootloader replacement (OpenOCD erase), bootloader-mode BOSSA upload acceptance, sketch compile/upload, serial-monitor end-to-end, clean-device factory provisioning (**NOT TESTED** or **NOT ESTABLISHED**).

### 1.2 Why Termux (not a single Android app toolchain)

The project **preserves upstream Code::Blocks, Arduino CLI, compiler packages, and pluggable-discovery protocol** instead of reimplementing them inside a conventional Android app. Termux provides:

- A **Bionic-linked native userland** (`$PREFIX`) suitable for **Clang/Go-built ARM64 ELF** binaries.
- **Unix domain sockets**, **PTYs**, and familiar **POSIX process** semantics for the manager and bridge.
- Coexistence with **Termux:API** (`termux-usb`) for Android-mediated USB open and permission UI.

Android (SerialUSBManager APK) owns **USB host enumeration without opening devices** and **RUN_COMMAND** delivery into Termux; Termux owns **authorization, bridge, manager IPC, and Arduino tooling**.

### 1.3 Architectural principles

| Principle | Implementation |
|-----------|------------------|
| No global `/dev` or `/dev/pts/*` scan for serial discovery on Android | Patched **`serial-discovery@1.5.2`** polls **IPC v1 `LIST_PORTS`** |
| USB metadata without permission dialog | **A4-T** `serialusb-list` → APK broadcast → **RUN_COMMAND** |
| USB serial data path | **termux-usb `-r -e`** → **ptyserial** + **libusbuart.so** |
| Single manager authority | Singleton **`android_usb_serial_manager`**, **`manager.sock`**, **`devices.json`** |
| Arduino data layout | **`directories.data = $HOME`** → packages under **`$HOME/packages/`** |
| Explicit config | **`arduino-cli --config-file`** absolute path; **no cwd-relative** data root |

### 1.4 Verified capabilities (runtime evidence)

| Capability | Status |
|------------|--------|
| Permission-free USB metadata (CPX CDC descriptors) | **VERIFIED** (H5 A4-T) |
| Manager Stage 1 + CDC-ACM **candidate** | **VERIFIED** (H5 A8, A10) |
| **`provision=true`** → **PTY active** + **LIST_PORTS** | **VERIFIED** (H5 A8, coordinated, A10) |
| **Bidirectional** application-mode CDC (PTY → board → PTY, e.g. `ping`/`pong`) | **VERIFIED** (bridge baseline PTY-S2; manager-mediated sessions per archive G2-B — **not** re-run in A10 scope) |
| **`libusb_wrap_sys_device`** on Termux-authorized USB FD | **VERIFIED** (USB-A3 descriptor + bulk IN); **SOURCE-CONFIRMED** in `bridge/src/core.cpp` |
| Patched discovery empty bus (no `/dev` error) | **VERIFIED** (A10) |
| **`board list`** reports **PTY** + **vid/pid** with CPX plugged | **VERIFIED** (A10) |
| Unplug → empty **`detected_ports`** | **VERIFIED** (A10) |
| Board identity **B** (installed **adafruit:samd** + authoritative FQBN) | **NOT SATISFIED** |
| Sketch compile / upload | **NOT ESTABLISHED** |
| **serial-monitor** PTY I/O | **NOT TESTED** — CLI monitor **invoked** 2026-12-31; **blocked** on platform/FQBN resolution before PTY open (see §11) |
| Desktop **linux** `serial-discovery` regression | **NOT TESTED** |
| Clean-tablet one-shot provision | **NOT DEMONSTRATED** |

### 1.5 Known limitations

- **G3-R** remains **PARTIAL** (no Linux desktop regression host).
- **A4-T APK** still targets **`~/experiments/serialusb-a4t/serialusb-receiver`** in Java source while H3 also installs a canonical copy under **`~/.local/lib/serialusb/`** (**migration item**).
- Optional **stale manager** processes possible if experiment sessions leave orphans (**SOURCE-CONFIRMED**; tablet showed two manager PIDs during A10).
- **Second tablet / clean install** not available for replication proof.

---

## 2. System context diagram

```mermaid
flowchart TB
  subgraph Android["Android OS / USB stack"]
    CPX[CPX USB device]
    APK[SerialUSBManager APK]
    TAPI[Termux:API termux-usb]
  end
  subgraph Termux["Termux $HOME POSIX environment"]
    SSL[serialusb-list]
    MGR[android_usb_serial_manager]
    SOCK[(manager.sock)]
    PTS[ptyserial + libusbuart]
    PTY["/dev/pts/N"]
    CLI[arduino-cli]
    DISC[serial-discovery patched]
    CB[codeblocks optional IDE]
  end
  CPX --> APK
  SSL -->|am broadcast| APK
  APK -->|RUN_COMMAND + stdin JSON| RX[serialusb-receiver script]
  RX --> FS["~/.android_usb_serial/responses/"]
  SSL -->|poll file| FS
  MGR -->|periodic| SSL
  MGR <--> SOCK
  CLI --> DISC
  DISC -->|NDJSON LIST_PORTS| SOCK
  MGR -->|spawn termux-usb -r -e| TAPI
  TAPI -->|Android USB open + FD| PTS
  PTS -->|forkpty + attach FD| PTY
  PTS -->|REGISTER_BRIDGE / BRIDGE_READY| SOCK
  CLI -->|board list| DISC
  CB -.-> CLI
```

**Control plane vs data plane:** Intents and **RUN_COMMAND** move **metadata JSON**; **Termux:API** performs **Android USB authorization** and supplies a **numeric USB FD** to the **`-e`** child; **ptyserial** (not the manager, not the APK) **owns** that FD and attaches **libusbuart**; **forkpty** creates the **PTY**; **manager.sock** carries **IPC v1** only.

**FD rule (SOURCE-CONFIRMED + archive):** The manager does **not** pass FDs across processes. It execs **`termux-usb -r -e … <usb_path>`**; only the **Termux:API / termux-usb** launch chain opens the device and passes the FD into **ptyserial**’s argv ([versioning_plan_v5_0A_done.md](../plans/versioning_plan_v5_0A_done.md) — FD handoff).

---

## 3. Component inventory

Legend: **VERIFIED** = exercised on tablet with recorded pass; **INSTALLED** = on disk on reference tablet; **SOURCE-CONFIRMED** = code/path review only.

### 3.1 Runtime component classification

Arduino CLI **Init** expects all **five** indexed builtin tools to be **filesystem-installed** under `~/packages/builtin/tools/` ([versioning_plan_v5_0.md](../plans/versioning_plan_v5_0.md) — `builtinToolsToInstall`). That does **not** mean every tool runs on every **`board list`**.

| Category | When needed | Invoked on typical `board list`? |
|----------|-------------|----------------------------------|
| **A** — CPX USB → PTY → port discovery | Always for validated CPX path | Discovery side only (via **serial-discovery**) |
| **B** — CLI init + pluggable discovery | Every **`arduino-cli`** run that loads instance | **serial-discovery** + **mdns-discovery** subprocesses (**SOURCE-CONFIRMED** `loadBuiltinDiscoveries`) |
| **C** — Serial monitoring | `arduino-cli monitor` | **No** on `board list` |
| **D** — Sketch preprocessing | `arduino-cli compile` | **No** on `board list` |
| **E** — Upload / DFU | Platform-specific upload | **No** on `board list`; **dfu-discovery** not in default discovery set |
| **F** — Dev/test | Maintainer only | **No** |

#### A — Required for CPX USB discovery and PTY export

| Component | Must install? | Runs for `board list`? | Validation |
|-----------|---------------|------------------------|------------|
| Termux + **Termux:API companion app** + `termux-usb` | Yes | Indirect (`termux-usb`, scripts) | **VERIFIED** — API app required for `termux-usb` / battery probes (**early** hangs without companion app — Mathis; resolved before A7) |
| Termux **`libusb`** (e.g. 1.0.x) | Yes (bridge link) | On `provision` only | **INSTALLED**; **wrap_sys_device** path **VERIFIED** on CPX app mode |
| SerialUSBManager APK | Yes | Stage 1 only (metadata) | **VERIFIED** A4-T |
| `serialusb-list` + `serialusb-receiver` | Yes | Stage 1 subprocess | **VERIFIED** |
| `android_usb_serial_manager` | Yes | Always when using stack | **VERIFIED** |
| `ptyserial-launch.sh`, `ptyserial`, `libusbuart.so` | Yes | On `provision=true` | **VERIFIED** |
| Patched **serial-discovery** | Yes | **Yes** (CLI subprocess) | **VERIFIED** A10 |

#### B — Required for Arduino CLI initialization and pluggable discovery

| Component | Must install? | Runs for `board list`? | Validation |
|-----------|---------------|------------------------|------------|
| **arduino-cli** | Yes | Yes | **VERIFIED** A10 |
| **serial-discovery** 1.5.2 (patched) | Yes | **Yes** | **VERIFIED** A10 |
| **mdns-discovery** 1.1.0 | Yes (init gate) | **Yes** (second discovery) | **INSTALLED**; subprocess smoke **NOT TESTED** in A10 |
| **serial-monitor** 0.15.0 | Yes (init gate) | **No** | **INSTALLED**; monitor **blocked pre-PTY** (§11) |
| **dfu-discovery** 0.1.2 | Yes (init gate) | **No** (default platforms) | **INSTALLED** |
| **ctags** 5.8-arduino12 | Yes (init gate) | **No** | **INSTALLED** |

#### C — Serial monitoring (later workflow)

| Component | Notes |
|-----------|--------|
| **serial-monitor** | Separate subprocess when user runs **`arduino-cli monitor`**; requires **board/platform** context and an openable port — **PTY monitoring not validated** (§11). |

#### D — Sketch preprocessing / compilation

| Component | Notes |
|-----------|--------|
| **ctags** | Builder invokes during **compile**; **NOT TESTED** on tablet. |

#### E — Uploading

| Component | Notes |
|-----------|--------|
| **dfu-discovery** | Used when platform references DFU discovery; **NOT TESTED** for CPX serial upload path. |
| Platform cores / tools | **No SAMD core installed** — blocks upload UX (**NOT SATISFIED** identity **B**). |

#### F — Development / build / test only

| Examples | Not wizard-default |
|----------|-------------------|
| `manager/bin/*_test`, `tests/integration/tablet/*.sh` | Opt-in maintainer |
| `~/experiments/*` sandboxes | Archive / rollback evidence |
| `~/git/Termux-serial-tty` | Historical reference @ **2fad53d** |

**Installed paths (canonical)** remain as in the prior inventory: `~/.local/bin/*`, `~/.local/lib/android_usb_serial/libusbuart.so`, `~/packages/builtin/tools/<tool>/<ver>/`, APK + experiment receiver path (§9).

### 3.2 Configuration artifacts

| File | Role |
|------|------|
| `~/.config/arduino-cli/arduino-cli.yaml` | **`directories.data`** = absolute `$HOME` |
| `~/.config/android_usb_serial/env.sh` | Manager/run paths, `LD_LIBRARY_PATH`, `termux-usb`, `ARDUINO_CLI_CONFIG_FILE` |
| `~/.android_usb_serial/run/manager.sock` | IPC v1 stream |
| `~/.android_usb_serial/state/devices.json` | Persistent device rows |

### 3.3 Build-time / development (not shipped to end-user wizard default)

| Class | Examples |
|-------|----------|
| Git checkouts | `~/git/android_usb_serial`, `~/git/arduino-cli`, `~/git/codeblocks-macos` |
| Experiment trees | `~/experiments/a9-serial-discovery-20261231/`, `~/experiments/serialusb-a4t/`, archived A7/A8 sandboxes |
| Tests | `manager/bin/manager_*_test`, `tests/integration/tablet/*.sh` |
| Historical reference | `~/git/Termux-serial-tty` @ **2fad53d** (pre-manager bridge experiments) |

### 3.4 Permissions

| Permission / setting | Where | Purpose |
|---------------------|--------|---------|
| `com.termux.permission.RUN_COMMAND` | SerialUSBManager manifest | APK may invoke Termux **`RunCommandService`** |
| **Termux:API** companion Android app | Play / F-Droid install | Without it, `termux-usb` / API bridge calls may hang (**SOURCE-CONFIRMED** Mathis + Termux docs) |
| Termux **allow-external-apps** | Termux settings | Accept RUN_COMMAND from other UIDs |
| USB host | Manifest + user plug | CPX attachment |
| **termux-usb** grant dialog | Android UI | Open USB device for **ptyserial** (**VERIFIED**) |
| Storage under `$HOME` | Termux | Responses, state, packages |

---

## 4. Android Intent, RUN_COMMAND, and IPC (central chapter)

Two **distinct** protocol layers must not be conflated:

1. **Android cross-app transport** (broadcast + Termux RUN_COMMAND).
2. **Manager IPC v1** (NDJSON over **`manager.sock`**, Unix stream within Termux user).

### 4.1 A4-T asynchronous round-trip (not ordered broadcast)

This path is **asynchronous** and **file-mediated**. It is **not** a synchronous ordered-broadcast result returned to `serialusb-list`. Termux sends a **normal broadcast**; the APK later starts **RUN_COMMAND**; the shell script **polls a private file** keyed by `request_id`.

| Step | Component | Source | Action / data | Boundary / sync |
|------|-----------|--------|---------------|-----------------|
| 1 | `serialusb-list` | `scripts/serialusb-list` | `generate_uuid_v4()` → `REQUEST_ID` | Termux shell |
| 2 | Termux `am` | same script | `broadcast -n com.tb.serialusbmanager/.transport.SerialUsbListRequestReceiver -a USB_METADATA_LIST_REQUEST --es REQUEST_ID …` | **Termux UID → Android framework** |
| 3 | Receiver | `SerialUsbListRequestReceiver.onReceive` | Validates action + `RequestIdValidator`; `goAsync()` + worker | **SerialUSBManager APK** (`com.tb.serialusbmanager`) |
| 4 | Enumerator | `handleListRequest` → `UsbMetadataCollector.collect` | `UsbManager` descriptor walk; **no `openDevice()`** | APK only |
| 5 | Envelope | `SerialUsbResponseEnvelope.successJson` / `errorJson` | JSON: `request_id`, `ok`, `metadata` (usb_enumeration v1) or `error{code,message}`; max **256 KiB** | `SerialUsbResponseEnvelope.java` |
| 6 | RUN_COMMAND | `TermuxRunCommandTransport.sendEnvelope` | `startForegroundService` → `RunCommandService`; extras below | **APK → Termux** (`com.termux`) |
| 7 | Termux runner | Termux app | Executes fixed script with argv `[request_id]`, stdin = envelope JSON | Termux |
| 8 | `serialusb-receiver` | `scripts/serialusb-receiver` | Validates UUID; writes `~/.android_usb_serial/responses/<lower-id>.json` | Termux `$HOME` |
| 9 | Poll | `serialusb-list` | Loop until file exists; **10 s** deadline; **200 ms** sleep; stale mtime guard | Same shell |
| 10 | Emit | `parse_and_emit` (Python) | Match `request_id`; print `metadata` JSON to stdout or stderr + exit code | **VERIFIED** A4-T |

**Intent action (production):** `com.tb.serialusbmanager.transport.USB_METADATA_LIST_REQUEST`  
**Extra:** `com.tb.serialusbmanager.extra.REQUEST_ID` (`SerialUsbListRequestReceiver.EXTRA_REQUEST_ID`).

**RUN_COMMAND fields (SOURCE-CONFIRMED):**

| Extra | Value |
|-------|--------|
| Component | `com.termux` / `com.termux.app.RunCommandService` |
| Action | `com.termux.RUN_COMMAND` |
| `com.termux.RUN_COMMAND_PATH` | Fixed **`RECEIVER_SCRIPT_PATH`** (see below) |
| `com.termux.RUN_COMMAND_STDIN` | Envelope JSON string |
| `com.termux.RUN_COMMAND_ARGUMENTS` | `{request_id}` |
| `com.termux.RUN_COMMAND_BACKGROUND` | `true` |

**Fixed receiver path + migration gap:** Java constant  
`TermuxRunCommandTransport.RECEIVER_SCRIPT_PATH` =  
`/data/data/com.termux/files/home/experiments/serialusb-a4t/serialusb-receiver`.  
Canonical install: `~/.local/lib/serialusb/serialusb-receiver` (**byte-identical** on reference tablet). APK rebuild or symlink required for A11 (**NOT MIGRATED**).

**Failure handling (SOURCE-CONFIRMED):** invalid `request_id` ignored; enumeration errors → `errorJson` + RUN_COMMAND; broadcast failure → `serialusb-list` exit **10**; timeout → **14**; envelope parse errors → **15–18** (`serialusb-list`).

```mermaid
sequenceDiagram
  participant SSL as serialusb-list
  participant AM as am broadcast
  participant APK as SerialUsbListRequestReceiver
  participant RC as Termux RUN_COMMAND
  participant RX as serialusb-receiver
  participant FS as responses/uuid.json
  SSL->>SSL: request_id UUID
  SSL->>AM: USB_METADATA_LIST_REQUEST
  AM->>APK: onReceive (async worker)
  APK->>APK: UsbMetadataCollector (no openDevice)
  APK->>RC: stdin envelope JSON
  RC->>RX: exec script + request_id
  RX->>FS: write file
  loop up to 10s
    SSL->>FS: poll
  end
  SSL->>SSL: validate id, print usb_enumeration v1
```

**Rejected alternative (historical, concise):** Termux→app **ContentProvider pull**; **ordered-broadcast POC** only — production uses RUN_COMMAND ([versioning_plan_v5_0A_done.md](../plans/versioning_plan_v5_0A_done.md) A4-T). **A4-T results preserved: VERIFIED.**

### 4.2 USB authorization, FD acquisition, ownership, and PTY

Separate concerns:

| Concern | Who | Evidence |
|---------|-----|----------|
| **Android authorization** | Framework USB permission dialog (user) | **VERIFIED** A7/A8/A10 when `provision=true` |
| **FD acquisition** | **Termux:API** inside **`termux-usb`** (not manager, not APK, not ptyserial opening `UsbManager`) | Archive launch chain ([versioning_plan_v5_0A_done.md](../plans/versioning_plan_v5_0A_done.md)); `-r` in `provision.c` |
| **FD handoff** | **`termux-usb -e`** passes FD to child as **final argv** (numeric string) | **SOURCE-CONFIRMED** `ptyserial.cpp` |
| **FD ownership** | **`ptyserial`** process; **`libusbuart::context::attach(usb_dev_fd, …)`** | `bridge/examples/ptyserial.cpp` |
| **USB interface handling** | **libusbuart** on the passed FD | attach return codes / logs |
| **PTY creation** | **`ptyserial`** parent: **`forkpty`**, slave path → **`REGISTER_BRIDGE`** | same file; **VERIFIED** end-to-end |

**Established sequence (provision path):**

1. **Manager** — `provision.c` `spawn_launcher()` → `execv(termux-usb, …, "-r", "-e", g_ptyserial, usb_path)` (or launcher override). Sets env **`ANDROID_USB_SERIAL_USB_{PATH,VID,PID}`** before spawn.
2. **`termux-usb -r`** — Requests permission UI when needed (**SOURCE-CONFIRMED** comment in `provision.c`).
3. **Termux:API** — Opens authorized device; prepares FD for **`-e`** child (**mechanism in Termux:API APK** — not reimplemented in `android_usb_serial`).
4. **`termux-usb -e`** — Exec target is **`ptyserial-launch.sh`** (production) or bare **`ptyserial`**; wrapper exports `ANDROID_USB_SERIAL_*` and execs **`ANDROID_USB_SERIAL_PTYSERIAL_BIN`** (`manager/scripts/ptyserial-launch.sh`).
5. **FD to ptyserial** — Last argument parsed: `usb_dev_fd = stdoi(argv[argc-1])` (`ptyserial.cpp`). **ptyserial does not call Android `UsbManager`.**
6. **PTY** — `forkpty(&master, ptyname, …)`; manager path: `argc <= 2` Termux chain (child reaped; parent continues).
7. **Manager IPC** — `manager_ipc_register_bridge` / `BRIDGE_READY` with `ptyname`, `bridge_pid`, `bridge_starttime`.
8. **Data plane** — `ctx.attach(usb_dev_fd, …)` binds USB FD to PTY master for read/write loop.

**Termux:API FD delivery modes (SOURCE-CONFIRMED — Termux help + Mathis):**

| Flag | Effect |
|------|--------|
| **`-r <path>`** | Request Android USB permission for device path (dialog when needed). |
| **`-e <cmd> <path>`** | Run `<cmd>` with USB FD passed as **final argv** (production: numeric string — `ptyserial.cpp`). |
| **`-E`** (with **`-e`**) | Additionally exposes **`TERMUX_USB_FD`** in child environment (Mathis verified with `env`; **manager stack uses argv**, not env). |

**Permission order:** Enumerate (`termux-usb -l` or manager Stage 1 path) → **explicit `-r`** when provisioning → **`-e`** launch. Permission is **not** implicit inside an arbitrary child without the Termux:API callback chain.

**libusb / CDC transport (SOURCE-CONFIRMED + verified baseline):**

- **`libusbuart`** opens the handed-off FD via **`libusb_wrap_sys_device()`** (`bridge/src/core.cpp` `open_usb_fd`).
- CPX application mode: interfaces consistent with **CDC-ACM** (comm **0x02**, data **0x0a**); Adafruit-specific bulk **IN `0x83`**, **OUT `0x02`** (`bridge/src/cdc_acm.cpp`, vendored from [tbgitoo/Termux-serial-tty](https://github.com/tbgitoo/Termux-serial-tty) @ **`2fad53d`**).
- **PTY-S2 / archive:** bulk IN **Hello World** and PTY→USB **ping** → USB→PTY **pong** without Arduino CLI (**VERIFIED**); same USBUART core under **`android_usb_serial/bridge`** with manager IPC (**VERIFIED** post-G2-B). **NOT** claimed for bootloader-mode USB identity (**PID `0x0018`** etc. — **UNVERIFIED** on tablet).

**Launcher note:** Manager `launcher_configured()` requires **`access()`** on executable path for `g_ptyserial`; use full path to **`ptyserial-launch.sh`** or **`ptyserial`**, not bare `PATH` name only.

### 4.3 Manager IPC v1 (native, not Android)

| Property | Value |
|----------|--------|
| Transport | Unix stream **`manager.sock`** |
| Framing | One JSON object per line (NDJSON) |
| Version | **`ipc_version`: 1** (`ipc_v1.h`) |
| Client timeout | **30 s** (`IPC_REQUEST_TIMEOUT_SEC`) |
| Methods (subset) | **`PING`**, **`GET_STATUS`**, **`LIST_PORTS`**, bridge **`REGISTER_BRIDGE`**, **`BRIDGE_READY`**, events **`SHUTDOWN_BRIDGE`** |

**`LIST_PORTS`:** `provision: true` + `provision_batch` starts/async Stage 2; `provision: false` polls active **`ports[]`** with **`pty_path`**, **vid/pid**, **`registration_id`**.

**Bridge socket:** Separate persistent connection from **ptyserial** to manager (`bridge_registry.c`); not the same client socket as discovery’s short **`LIST_PORTS`** requests.

---

## 5. End-to-end flows

### FLOW A — USB enumeration metadata (Stage 1)

1. **Trigger:** Manager timer / kick → `stage1_refresh.c` runs **`serialusb-list`** subprocess.  
2. **Transport:** Broadcast → APK enumerates → RUN_COMMAND → **`serialusb-receiver`** writes response file.  
3. **Parse:** Manager reads **usb_enumeration v1** JSON.  
4. **Classify:** `cdc_acm_classifier` → **candidate** / **not_serial_capable**.  
5. **Persist:** `device_state_apply_classification` → **`devices.json`**.

**Failure:** Stage 1 error string in snapshot; empty bus → zero devices (**VERIFIED**).

### FLOW B — `serialusb-list` alone (maintainer)

Same as FLOW A steps 1–3 without manager (**VERIFIED** H5).

### FLOW D — `LIST_PORTS` + `provision=true`

1. **Trigger:** Arduino **`serial-discovery`** (initial sync) or explicit IPC client.  
2. Manager **`process_batch`**: eligible **candidate** → **`spawn_launcher`**.  
3. State → **`authorization_pending`** → **`bridge_starting`** → **`pty_active`** when bridge registers.

### FLOW E–H — Authorization → FD handoff → PTY → IPC export

| Phase | Flow step | Participating process | Result |
|-------|-----------|------------------------|--------|
| **E** | `LIST_PORTS` `provision=true` | Manager + discovery client | `spawn_launcher(usb_path)` |
| **E** | `termux-usb -r -e …` | Manager child → Termux:API | Permission UI if needed |
| **F** | Android grants USB | User + framework | Open authorized device |
| **G** | FD passed as argv | **termux-usb** → **ptyserial** | Numeric FD owned by bridge |
| **G** | `forkpty` + `attach(fd)` | **ptyserial** + **libusbuart** | `/dev/pts/N` + USB relay |
| **H** | `REGISTER_BRIDGE` / `BRIDGE_READY` | **ptyserial** → **manager.sock** | `pty_active`, **LIST_PORTS** |

Do **not** describe **ptyserial** as independently opening the USB device through **`UsbManager`** — that path is **metadata-only** in SerialUSBManager (Stage 1).

**VERIFIED:** H5 A8, A8 coordinated, A10 (`board list` + **LIST_PORTS** consistency).

### FLOW K–L — Arduino discovery + `board list`

1. **arduino-cli** starts builtin **`serial-discovery`** (patched).  
2. Subprocess protocol: **HELLO** → **START_SYNC** (handler v2.2.1).  
3. **`sync_android`**: connect **`manager.sock`**; **`LIST_PORTS` `provision:true`** once per session; poll **`provision:false`** ~3 s.  
4. Map ports → pluggable **`add`/`remove`** events → CLI **`watchersCache`**.  
5. **`board list`** reads cache after sleep window; JSON **`detected_ports`**.

**Pre-A10 failure mode:** Unpatched binary used **`sync_linux`** → **`open /dev: permission denied`** (**VERIFIED** symptom).  
**Post-A10:** Empty bus and CPX paths **VERIFIED**.

### FLOW J — Unplug / stale

- Stage 1 sees device disappear; registry teardown; **`LIST_PORTS`** empty; discovery **remove** event (**VERIFIED** A10 removal poll).  
- **G1-R** lifecycle details (GOODBYE, SHUTDOWN_BRIDGE, restart): **VERIFIED** in dedicated G1-R tests ([versioning_plan_v5_0A_done.md](../plans/versioning_plan_v5_0A_done.md)); not re-run in A10 scope.

---

## 6. Process ownership and lifecycle

| Artifact | Purpose |
|----------|---------|
| **`manager.lock`** | Singleton acquisition |
| **`manager.pid`** | Active manager PID file |
| **`manager.sock`** | IPC listen endpoint |
| **`devices.json`** | Survives manager restart (with reconcile rules) |
| **`launcher_pid`** | **termux-usb** parent / wrapper PGID (not bridge) |
| **`bridge_pid` + `bridge_starttime`** | Identity for **G1-R** (proc stat field 22) — **SOURCE-CONFIRMED** in `manager_ipc.c` / `ipc_json.c` |
| **`registration_id` (UUID)** | Port export identity in **LIST_PORTS** |

**Design rule (G1-D/G1-R):** Manager does **not** treat **`waitpid(bridge_pid)`** as primary supervision; liveness uses **socket IPC**, **SHUTDOWN_BRIDGE**, unplug, and registry exportability tests.

**Stale `pty_active`:** Reconcile when PTY node not exportable → downgrade to **candidate** (implementation in `device_state.c` / provision — **VERIFIED** in coordinated replug tests per [versioning_plan_v5_0A_done.md](../plans/versioning_plan_v5_0A_done.md#h5--regression-status)).

**Autostart:** **Manual** per A8-H policy — wizard may add service later (**DESIGN-ONLY** for A11).

---

## 7. Arduino CLI and six toolchain binaries

### 7.1 Arduino CLI (sixth component)

| Field | Reference tablet |
|-------|------------------|
| Repository | https://github.com/arduino/arduino-cli |
| Source checkout | `~/arduino-cli` — remote `https://github.com/arduino/arduino-cli.git`, branch **`master`**, **`HEAD`** = **`969ba18d7fe0fa5deb77f8f6859936814e008e78`** (2026-12-27) — **VERIFIED** on tablet 2026-12-31 (`git rev-parse HEAD`; matches M1/A8H pin) |
| Install | `~/.local/bin/arduino-cli` |
| Installed SHA-256 (tablet, 2026-12-31) | `a81f6fb17ff6dc08e68f2c41f2839b7f994783607aee808ce8d44fd45e35cce2` |
| Build command | Native **`go build -o arduino-cli`** in checkout (**HISTORICAL** — Mathis debug log) |
| Binary ↔ commit identity | **NOT ESTABLISHED** — no independent proof that `~/.local/bin/arduino-cli` was built from this **`HEAD`** |
| Runtime validation | **VERIFIED** A10 `board list` from `/tmp` |

### 7.2 Five builtin tools (acceptance levels separate)

| Tool | Version | Upstream pin (full commit where recorded) | Installed path | SHA-256 (tablet 2026-12-31) | Built (M1) | Installed | CLI discovers | Runtime validated |
|------|---------|---------------------------------------------|----------------|----------------------------|------------|-----------|---------------|-------------------|
| serial-monitor | 0.15.0 | `13b8e8058fd5c3eb24e97cba091f3a897aa20afb` | `.../serial-monitor/0.15.0/serial-monitor` | `4bc7958b…` | **YES** | **YES** | **INFERRED PASS** (A10 init) | **Invocation tested; blocked pre-PTY** (§11) |
| serial-discovery | 1.5.2 | `fcbd39ac7c612a1dd8a9a300d0534324315e5908` | `.../serial-discovery/1.5.2/serial-discovery` | `1596d837…` (patched) | **YES** (A9) | **YES** | **PASS** | **VERIFIED** A10 |
| (rollback M1 disc.) | 1.5.2 | same tag, unpatched | `…/serial-discovery.m1-pre-a10.bak` | `e2892aa0…` | **YES** | backup | N/A | fails `/dev` |
| mdns-discovery | 1.1.0 | per M1-H experiment log | `.../mdns-discovery/1.1.0/mdns-discovery` | `dcf400b0…` | **YES** | **YES** | **INFERRED PASS** | **NOT TESTED** |
| dfu-discovery | 0.1.2 | per M1-J | `.../dfu-discovery/0.1.2/dfu-discovery` | `67266beb…` | **YES** | **YES** | **INFERRED PASS** | **NOT TESTED** |
| ctags | 5.8-arduino12 | tag `v5.8-arduino12` | `.../ctags/5.8-arduino12/ctags` | `88737424…` | **YES** (patched) | **YES** | **INFERRED PASS** | **NOT TESTED** |

**Arduino package index:** Additional board URL Adafruit index in `arduino-cli.yaml` (**SOURCE-CONFIRMED**); **no platform cores installed** on reference tablet (**VERIFIED** `core list` empty).

### 7.3 Upload path (BOSSA / CPX) — current constraints

These facts bound **category E** and wizard upload work; they are **not** blockers for A10 **`board list`** (discovery).

| Topic | Status | Detail |
|-------|--------|--------|
| CPX sketch upload tool (typical Adafruit core) | **SOURCE-CONFIRMED** | **`boards.txt`** selects **`bossac`** / **`bossac18`** depending on **installed core version** — not assumed here ([Mathis log](../plans/thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md) BOSSA investigation). |
| **`bossac` transport** | **SOURCE-CONFIRMED** | **`arduino/BOSSA` @ 1.7.0**: **`PosixSerialPort`** — `open(path)` + **`termios`** / **`ioctl(TIOCM*)`**; **no** adopt-existing-USB-FD API. Stock **`bossac` cannot directly consume the raw Termux USB FD**. A **PTY slave is a POSIX terminal** — **`bossac --port=…`** against a discovered **`/dev/pts/N`** path may be **possible in principle** via **`PosixSerialPort`**; **bootloader-mode CDC**, **serial-control** behavior (1200 bps touch / DTR-RTS), and **SAM-BA compatibility** over that path are **NOT VERIFIED** on Android. **No BOSSA source modification** is **currently justified or selected**. |
| Arduino CLI upload orchestration | **SOURCE-CONFIRMED** | For CPX flags **`upload.use_1200bps_touch`** / **`upload.wait_for_upload_port`**: CLI performs **1200 bps touch** and **port wait** via **`serial-discovery`** before **`upload.pattern`** runs **`bossac --port={serial.port.file}`** — recipes do **not** embed `termux-usb` or **`TERMUX_USB_FD`**. |
| Prebuilt **`bossac-1.7.0-arduino3-linuxaarch64`** | **INFERRED / NOT TESTED** on tablet | Package index hosts **`aarch64-linux-gnu`** artifacts (glibc Linux), not **Android/Bionic** — expect **native rebuild or replacement** for Termux (**UNVERIFIED** without `file`/`ldd` on a downloaded archive). |
| PTY bridge vs upload | **UNVERIFIED** | Discovery exports a **PTY address** suitable for POSIX opens; whether **`bossac`** can complete **SAM-BA** after **1200 bps touch**, **bootloader re-enumeration**, and possible **second USB permission** is **not established** (§7.3). |
| Scope | **Out of scope** | **No bootloader replacement** (OpenOCD); **no** firmware upload acceptance on Android. |

**Implication:** **A11** may install cores and cross-tools; **upload** acceptance is **not** part of the current validated stack and **does not** presuppose a BOSSA fork until experiments require it.

---

## 8. Patch inventory

Full patch apply/build narrative: **Appendix B**. This section summarizes classification only.

### 8.1 Required: `serial-discovery` Android adapter

| Item | Detail |
|------|--------|
| Problem | Go selects **`sync_linux.go`** on `GOOS=android` → `/dev` + uevent enumeration fails on Termux |
| Fix | `//go:build linux && !android` on `sync_linux.go`; add **`sync_android.go`**, **`manager_ipc_android.go`** |
| Artifact | `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` |
| Docs | `android_usb_serial/patches/README-serial-discovery-v1.5.2-android.md` |
| Class | **REQUIRED RUNTIME PATCH** |
| Evidence | A9 native build + mock test; **A10** installed builtin + CLI **VERIFIED** |

### 8.2 Required: Arduino `ctags` regex configure probe

| Item | Detail |
|------|--------|
| Problem | Autoconf **`AC_TRY_RUN` regcomp** probe fails under Termux Clang / gnu23 |
| Fix | Minimal **`configure.ac`** probe correction |
| Artifact | `codeblocks-macos/android/patches/ctag_regex_test.patch` |
| Upstream | `github.com/arduino/ctags` @ **`v5.8-arduino12`** |
| Class | **BUILD-COMPATIBILITY PATCH** |
| Evidence | M1-M on tablet ([versioning_plan_v5_0.md](../plans/versioning_plan_v5_0.md)); installed binary present — **regex runtime NOT RE-TESTED** in A10 |

### 8.3 Sister-repo runtime (not upstream patches)

| Item | Role |
|------|------|
| `android_usb_serial` manager/bridge | Full stack — **no single “patch file”**; versioned Git (**tablet `07a516c`**) |
| `ptyserial-launch.sh` | Uses **`ANDROID_USB_SERIAL_PTYSERIAL_BIN`** to avoid wrapper self-exec |

### 8.4 Superseded / experimental

| Item | Status |
|------|--------|
| Termux:API fork with ContentProvider | **SUPERSEDED** by RUN_COMMAND |
| `A4tOrderedBroadcastProbeReceiver` | **EXPERIMENTAL** (manifest still present) |
| Unpatched M1 `serial-discovery` | **SUPERSEDED** at runtime (kept as **`.bak`**) |

---

## 9. Installed directory layout (reference tablet)

```text
$HOME/
  .config/
    arduino-cli/arduino-cli.yaml          # directories.data = absolute $HOME
    android_usb_serial/env.sh
  .local/
    bin/                                  # manager, ptyserial, arduino-cli, serialusb-list, launch.sh
    lib/android_usb_serial/libusbuart.so
    lib/serialusb/serialusb-receiver      # canonical copy (APK not wired)
  .android_usb_serial/
    run/manager.{sock,pid,lock}
    state/devices.json, provision_launcher_last.log, …
    responses/                            # A4-T UUID JSON files
  packages/                               # Arduino PackagesDir() content
    builtin/tools/<tool>/<version>/<exe>
  git/
    android_usb_serial/
    arduino-cli/
    codeblocks-macos/
    Termux-serial-tty/                    # historical reference
  experiments/
    serialusb-a4t/                        # APK-hardcoded receiver path
    a9-serial-discovery-20261231/
    ARCHIVE/, a7-manager-*, a8-manager-*, …
```

**Environment variables (essential):** see `config/env.sh` — especially **`ANDROID_USB_SERIAL_RUN_DIR`**, **`ANDROID_USB_SERIAL_MANAGER_SOCK`**, **`ANDROID_USB_SERIAL_BRIDGE_LIB_DIR`**, **`ARDUINO_CLI_CONFIG_FILE`**.

**Remaining experiment dependency:** APK → **`~/experiments/serialusb-a4t/serialusb-receiver`** must exist on disk even though H3 installs duplicate under **`~/.local/lib/serialusb/`**.

---

## 10. Minimal reproducible installation (derived procedure)

**Status label:** Steps mirror **H3** (`config/a8h-h3-tablet.sh`) + **A10** discovery install + validation scripts. **NOT** demonstrated as one clean-device automation.

| Step | Action | Verification |
|------|--------|----------------|
| 1 | Termux + **Termux:API app** + build deps (`clang`, `make`, `go`, `python`, `git`, **`libusb`**) | `go version`, `clang --version`, `termux-battery-status` JSON |
| 2 | Clone `android_usb_serial` → `~/git/` | `make test` optional (dev) |
| 3 | Run `bash ~/git/android_usb_serial/config/a8h-h3-tablet.sh` | `PING` via socket |
| 4 | Deploy `serialusb-list` + receiver under paths APK expects | `serialusb-list` with CPX |
| 5 | Install SerialUSBManager APK + RUN_COMMAND permission | A4-T round-trip |
| 6 | Native-build `arduino-cli` → `~/.local/bin` | `arduino-cli version` |
| 7 | Native-build **serial-monitor**, **mdns-discovery**, **dfu-discovery** (unmodified upstream; Appendix A) | Per-tool `go build` / M1 logs |
| 8 | Apply **ctags** patch; native-build **ctags** | `ctags --version` |
| 9 | Apply **serial-discovery** Android patch; native-build **serial-discovery** | A9 SHA |
| 10 | Install all **five** builtins under `~/packages/builtin/tools/<tool>/<version>/`; before replacing discovery, keep **`serial-discovery.m1-pre-a10.bak`** | `sha256sum` (M1 table) |
| 11 | `arduino-cli.yaml` absolute **`directories.data`** | `config dump` from `/tmp` |
| 12 | Start manager; plug CPX; `board list --format json` | A10 script |
| 13 | Code::Blocks | separate native build (`~/git/codeblocks-macos`) — **INSTALLED** on tablet, integration **NOT TESTED** in A10 |

**Rollback:** `serial-discovery.m1-pre-a10.bak`; `packages-pre-migration-*.tgz` in ARCHIVE (if created by H3).

---

## 11. Verification evidence matrix

| Area | Status | Evidence | Date | Limitations |
|------|--------|----------|------|-------------|
| A4-T enumeration | **VERIFIED** | H5 `serialusb-list` | 2026-12-31 | APK path split |
| RUN_COMMAND transport | **VERIFIED** | A4-T + source | 2026-12-30+ | Fixed script path in Java |
| CDC-ACM classification | **VERIFIED** | Manager tests + CPX | 2026-12-31 | |
| A7 authorization | **VERIFIED** | Archive + `-r -e` fix | 2026-12-31 | A7 script optional |
| A8 PTY + LIST_PORTS | **VERIFIED** | H5 interactive | 2026-12-31 | |
| G1-R lifecycle | **VERIFIED** | Archive closure | 2026-12-31 | Not re-run in A10 |
| A8-H H3 layout | **VERIFIED** | H3 script + tablet paths | 2026-12-31 | |
| A8 coordinated replug | **VERIFIED** | `a8-coordinated-plug-test.sh` | 2026-12-31 | |
| A9 discovery build | **VERIFIED** | Termux `go build` + SHA | 2026-12-31 | |
| A9 mock IPC | **VERIFIED** | `TestAndroidMockManagerIPC` | 2026-12-31 | No USB |
| A10 empty bus CLI | **VERIFIED** | `board list` JSON | 2026-12-31 | |
| A10 CPX discovery | **VERIFIED** | `a10-cpx-discovery-test.sh` | 2026-12-31 | |
| A10 unplug remove | **VERIFIED** | same script | 2026-12-31 | |
| Builtin recognition (8-criteria H3) | **PARTIAL** | A10 inferred + config dump | 2026-12-31 | Not all 8 exhaustive |
| Board identity **A** | **VERIFIED** | A10 JSON vid/pid + PTY | 2026-12-31 | |
| Board identity **B** | **NOT SATISFIED** | No SAMD core installed | 2026-12-31 | Index heuristic only |
| Sketch compile | **NOT TESTED** | — | — | |
| Sketch upload | **NOT TESTED** | — | — | |
| Serial monitor | **MONITOR INVOCATION TESTED**; **PTY I/O NOT TESTED** | User command 2026-12-31 | 2026-12-31 | Failed at **FQBN/platform** resolution (`arduino:samd` not installed); **not** bridge or serial-monitor transport proof |
| Linux desktop regression | **NOT TESTED** | — | — | No host; **G3-R PARTIAL** |
| Clean-device provision | **NOT DEMONSTRATED** | — | — | |
| **G3-R** overall | **PARTIAL** | A9 + A10 Android | 2026-12-31 | Linux regression open |

---

## 12. Limitations and open items

**Blockers for full wizard upload UX**

- No **adafruit:samd** (or equivalent) platform installed — identity **B** **NOT SATISFIED**.
- Sketch **compile/upload** **NOT TESTED**.
- **`arduino-cli monitor`** — user test 2026-12-31:  
  `arduino-cli monitor -p /dev/pts/2 --config-file ~/.config/arduino-cli/arduino-cli.yaml` →  
  `Error getting port settings details: Unknown FQBN: platform arduino:samd is not installed`; empty `--fqbn` did not resolve.  
  **Classification:** blocked during **board/platform resolution** before serial-monitor opens the PTY; **not** a USB-bridge failure.

**Integration / ops**

- **G3-R** **PARTIAL** until **linux** `serial-discovery` build after tag narrowing.
- **A4-T** APK receiver path migration.
- **H4-B** experiment cleanup **not executed**.
- Possible **duplicate manager** processes from old experiment cwd.
- **No Termux-visible `/dev/ttyACM*`** for CPX application mode (**SUPPORTED INFERENCE** — PTY bridge is the intentional serial surface; upload via **`bossac`** on that PTY path is **UNVERIFIED** — §7.3).
- Adafruit/Arduino **prebuilt platform archives** target **glibc Linux** flavors; Android/Bionic compatibility for bundled **GCC/bossac** is **UNVERIFIED** until a core install is attempted on tablet.

**Optional improvements**

- Manager autostart (Termux:Boot / wizard).
- Exhaustive H3 criterion 6–8 probes.
- mdns/dfu subprocess smoke (not required for every `board list`).

**Clarified (2026-12-31):** Five builtins must remain **installed** for CLI init; only **serial-discovery** + **mdns-discovery** are started for default **`board list`** discovery; **serial-monitor** / **ctags** / **dfu-discovery** serve later workflows.

---

## 13. A11 wizard implementation contract (extract)

A11 must **orchestrate** existing mechanisms ([versioning_plan_v5_0A_A8H_cleanup.md](../plans/versioning_plan_v5_0A_A8H_cleanup.md) §15):

| Requirement | Detail |
|-------------|--------|
| Layout | `~/git/` sources; `~/.local/bin` + `~/.local/lib`; `~/.android_usb_serial/{run,state}`; `~/packages/` |
| Arduino config | Absolute **`directories.data = $HOME`**; always **`--config-file`** |
| Native builds | Tablet-native Go/C builds; pin commits from M1 + A9 |
| Patches | **ctags** + **serial-discovery** artifacts from repo paths |
| APK | Install SerialUSBManager; RUN_COMMAND + allow-external-apps |
| Intent path | Keep broadcast action/extras aligned with `serialusb-list` |
| Align APK receiver path | With installed `serialusb-receiver` (or document symlink) |
| Manager | Start policy + env.sh sourcing; optional autostart |
| Discovery install | Patched **serial-discovery** with **`.bak` rollback** |
| Verification hooks | `a10-cpx-discovery-test.sh`, `serialusb-list`, `make test` (dev only) |
| Idempotence / rollback | H3-style copy-first; ARCHIVE tarballs |
| USB permission | User interaction required — wizard cannot bypass |
| USB FD path | Wizard **must not** open CPX via `UsbManager` in Java for data; **delegate** to **`termux-usb -r -e`** → **ptyserial** FD ownership |
| RUN_COMMAND | Preserve **async** broadcast + file response pattern; do not replace with sync ordered broadcast |
| Builtin tools | Build and install **all five** natively; apply **both** patches (§Appendix A–B) reproducibly |
| Board platforms | **Separate** install step for **adafruit:samd** (or target core) before monitor/compile/upload acceptance; index URL alone does not install cores (**SOURCE-CONFIRMED** config) |
| Upload / BOSSA | Upload is **not validated**; stock **`bossac`** cannot use the raw USB FD; PTY-backed **`--port`** may be possible but **SAM-BA / bootloader / serial-control** are **unverified** — **no BOSSA modification** selected (§7.3); **`platform.local.txt`** only if future upload work requires it |
| Dev artifacts | Do **not** install `tests/`, `*_test`, or experiment trees by default |
| **Must not** | Reimplement Arduino CLI, Termux:API, or bridge in Java |

---

## 14. Maintainer validation commands (reference)

```bash
source ~/.config/android_usb_serial/env.sh
~/.local/bin/serialusb-list                    # metadata
~/.local/bin/android_usb_serial_manager &    # if no manager.sock
cd /tmp && arduino-cli board list --config-file ~/.config/arduino-cli/arduino-cli.yaml --format json
bash ~/git/android_usb_serial/tests/integration/tablet/a10-cpx-discovery-test.sh
```

---

## 15. Document control

| Field | Value |
|-------|--------|
| Created | 2026-12-31 |
| Revised | 2026-12-31 — USB FD ownership; component classes A–F; A4-T sequence; appendix provenance; serial-monitor status |
| Revised | 2026-12-31 — Mathis debug log cross-check: `libusb_wrap_sys_device`, CDC endpoints, `-E`/`-e`, early `go build`, BOSSA/upload constraints (§7.3), bidirectional bridge status |
| Revised | 2026-12-31 — **arduino-cli** source checkout `~/arduino-cli` @ **`969ba18`** **VERIFIED** on tablet; installed ELF commit identity **not** established |
| Method | Read-only source + M1/A9/A10 + [Mathis debug log](../plans/thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md) |
| Plans modified | **None** |

---

## Appendix A — Native build provenance (historical + derived)

Tablet toolchain: **aarch64**, **Go 1.27.5 android/arm64**, **Clang 21.1.8** ([versioning_plan_v5_0.md](../plans/versioning_plan_v5_0.md) M1). **Installed SHA-256** values below are from reference tablet inspection (2026-12-31) unless noted.

Legend: **HISTORICAL** = recorded M1/A9 command; **DERIVED** = reasonable maintainer procedure, **NOT YET REVALIDATED** as a single scripted run.

| # | Component | Upstream | Pinned commit / tag | Historical checkout (tablet) | Historical build command | Install destination | Installed SHA-256 | Verification |
|---|-----------|----------|---------------------|------------------------------|--------------------------|---------------------|-------------------|--------------|
| 1 | **arduino-cli** | https://github.com/arduino/arduino-cli | **`969ba18d7fe0fa5deb77f8f6859936814e008e78`** — **VERIFIED** at `~/arduino-cli` (tablet 2026-12-31: `git remote -v`, `git rev-parse HEAD`, `git log -1`; branch **`master`**, commit date **2026-12-27 03:59:58 -0800**; matches M1/A8H) | `~/arduino-cli` | **`go build -o arduino-cli`** (**HISTORICAL** — Mathis; typical invocation from repo root) | `~/.local/bin/arduino-cli` | `a81f6fb1…` (installed binary only) | **Source revision VERIFIED**; **runtime** A10 `board list` **VERIFIED**; **installed ELF built-from-commit** **NOT ESTABLISHED** |
| 2 | **serial-monitor** 0.15.0 | github.com/arduino/serial-monitor | `13b8e8058fd5c3eb24e97cba091f3a897aa20afb` | `~/experiments/arduino-serial-monitor-m1b` | `GOOS=android GOARCH=arm64 go build -o serial-monitor-m1b .` (**M1-B HISTORICAL**) | `~/packages/builtin/tools/serial-monitor/0.15.0/serial-monitor` | `4bc7958b…` | Built + installed M1; **`-v` HISTORICAL**; monitor PTY **NOT TESTED** |
| 3 | **serial-discovery** 1.5.2 (M1 unpatched) | github.com/arduino/serial-discovery | `fcbd39ac7c612a1dd8a9a300d0534324315e5908` | `~/experiments/arduino-serial-discovery-m1f/serial-discovery` | `GOOS=android GOARCH=arm64 go build -o …/serial-discovery-m1f .` (**M1-F**) | (superseded) | `e2892aa0…` (`.m1-pre-a10.bak`) | M1-F; runtime **superseded** by patch |
| 4 | **serial-discovery** 1.5.2 (**patched**) | same + patch | same | `~/experiments/a9-serial-discovery-20261231/serial-discovery` | `patch -p1 < …/serial-discovery-v1.5.2-android.patch`; `go build -o serial-discovery-a9 .` (**A9 README HISTORICAL**) | `~/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery` | `1596d837…` | **VERIFIED** A9+A10 |
| 5 | **mdns-discovery** 1.1.0 | github.com/arduino/mdns-discovery | `435f0445a9d70f48d7bbd4910da23394e8a44bf9` (`v1.1.0`) | `~/experiments/arduino-mdns-discovery-m1h/mdns-discovery` | `GOOS=android GOARCH=arm64 go build -o …/mdns-discovery-m1h .` (**M1-H**) | `~/packages/builtin/tools/mdns-discovery/1.1.0/mdns-discovery` | `dcf400b0…` | M1-H `-v` **HISTORICAL**; **NOT TESTED** in A10 |
| 6 | **dfu-discovery** 0.1.2 | github.com/arduino/dfu-discovery | `d8474a7eb0279e7afb30ebd0a5f5de97fbb29530` (`v0.1.2`) | M1-J experiment tree | CGO native build (**M1-J** — see `versioning_plan_v5_0.md` §M1-J) | `~/packages/builtin/tools/dfu-discovery/0.1.2/dfu-discovery` | `67266beb…` | Build **HISTORICAL**; USB DFU **NOT TESTED** |
| 7 | **ctags** 5.8-arduino12 | github.com/arduino/ctags | `740e75e1dca4adaaae8e66f16fc1573220235107` (`v5.8-arduino12`) | M1-M checkout | `patch -p1 < ctag_regex_test.patch`; `autoheader && autoconf`; `./configure CC=clang CFLAGS="-O2"`; `make ctags` (**M1-M HISTORICAL**) | `~/packages/builtin/tools/ctags/5.8-arduino12/ctags` | `88737424…` | **+regex** configure **HISTORICAL**; compile path **NOT TESTED** |
| 8 | **android_usb_serial_manager** | `android_usb_serial/manager` | Git (tablet `07a516c`) | `~/git/android_usb_serial/manager` | `make clean all` (**H3 HISTORICAL** / `config/a8h-h3-tablet.sh`) | `~/.local/bin/android_usb_serial_manager` | `85b52990…` | **VERIFIED** IPC tests + H5 |
| 9 | **ptyserial** + **libusbuart.so** | `android_usb_serial/bridge` | vendored USBUART + A8 IPC | `~/git/android_usb_serial/bridge` | `make clean ptyserial` (Clang++, `libusb-1.0`) (**H3 HISTORICAL**) | `~/.local/bin/ptyserial`, `~/.local/lib/android_usb_serial/libusbuart.so` | pty `2f89c651…` | **VERIFIED** bridge + ping path |

**DERIVED / NOT YET REVALIDATED (maintainer):** Re-run H3 script after pinning Git SHAs; rebuild patched discovery from README; copy artifacts with `install -m 0755`; verify `sha256sum` against this table.

**Historical note (resolved path, not current blocker):** Before M1 builtin installs, `arduino-cli core list` failed during init with missing **`serial-discovery`** / **`mdns-discovery`** and builtin download errors (Mathis). **Current tablet:** five natives under `~/packages/builtin/tools/` — init gate **VERIFIED** for `board list` (A10).

**arduino-cli provenance (2026-12-31):** **Source tree** identity at **`~/arduino-cli`** is **VERIFIED** at commit **`969ba18d7fe0fa5deb77f8f6859936814e008e78`**. **Installed binary** at `~/.local/bin/arduino-cli` (SHA-256 above) has **not** been tied to that commit via build logs, rebuild, or embedded version metadata — treat **revision verification** and **binary provenance** separately.

---

## Appendix B — Patch history (required installation)

### B.1 Arduino ctags regex-support patch (**BUILD-COMPATIBILITY**, required for M1-M install)

| Item | Detail |
|------|--------|
| Failure | Autoconf **`AC_TRY_RUN` regcomp** probe: obsolete `main() {` under Clang **gnu23** → false `regcomp works... no` |
| Fix | Minimal **`configure.ac`** probe: `#include <stdlib.h>`, `int main(void)`, `return regcomp(...)` |
| Artifact | `codeblocks-macos/android/patches/ctag_regex_test.patch` |
| Upstream pin | `v5.8-arduino12` @ **`740e75e1dca4adaaae8e66f16fc1573220235107`** |
| Apply | `patch -p1 < ctag_regex_test.patch`; then **`autoheader && autoconf`** (required — patch is **configure.ac** only) |
| Native build | `./configure CC=clang CFLAGS="-O2" LDFLAGS=""`; `make -j8 CFLAGS="-O2 -DPROGRAM_VERSION=\"5.8-arduino12\"" ctags` (**M1-M HISTORICAL**) |
| Regex verification | Configure log **`checking if regcomp works... yes`**; `ctags --version` shows **`+regex`** (**M1-M HISTORICAL**) |
| Runtime on tablet | Binary installed; **compile workflow NOT TESTED** |

### B.2 serial-discovery Android patch (**REQUIRED RUNTIME**)

| Item | Detail |
|------|--------|
| Problem | `GOOS=android` selects **`sync_linux.go`** → `/dev` + uevent enumeration |
| Fix | `linux && !android` tag on `sync_linux.go`; add **`sync_android.go`**, **`manager_ipc_android.go`** |
| Upstream pin | **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** (`v1.5.2`) |
| Artifact | `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` |
| Apply | Per `android_usb_serial/patches/README-serial-discovery-v1.5.2-android.md` |
| Native build | `go build -o serial-discovery .` on Termux (**A9**); install to builtin slot (**A10**) |
| Behavior | IPC v1 **`LIST_PORTS`** poll; **`provision:true`** once; async **add/remove** via **START_SYNC** |
| Verification | A9 mock IPC **VERIFIED**; A10 CLI **VERIFIED**; rollback **`.m1-pre-a10.bak`** preserved |

### B.3 Not required for production install

Experimental receivers (**A4tOrderedBroadcastProbeReceiver**), superseded ContentProvider approach, unpatched M1 discovery binary (rollback artifact only).

---

*End of reference.*