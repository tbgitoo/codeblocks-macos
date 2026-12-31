# Android Arduino Wizard v5.0A — archive (through A10 + closed gates)

> **Active plan continues in:** [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) (**A11** wizard provisioning onward).
>
> **Authoritative runtime reference:** [reports/android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).
>
> **Historical archive scope:** Baseline architecture, **A2 IPC v1**, gates **G1/G2/G3** investigation, milestones **A1–A4**, implementation and validation **A4-T–A10** (including **A9**, **A8-H** implementation record, **A10**), closed gates **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D**. **G3-R** **PARTIAL** (Android **PASS**; desktop **linux** **NOT TESTED**). Reorganized **2026-12-31** (lossless); **A9–A10** appended **2026-12-31**.

---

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
4. **SerialUSBManager** Android app (Stage 1 metadata) in **`android_usb_serial/SerialUSBManager`** — permission-free USB enumeration (**Gate G2**); **Termux:API unchanged** (permission + FD only).
5. Native install path: **`$HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery`** (name/version unchanged).

** Repo policies **

Edits in this repo (codeblocks_macos) and in the sister repo android_usb_serial. No commits.

The Termux-serial-tty repo (`tbgitoo/Termux-serial-tty`), which is also a sister folder to the present repo, provides a reference implementation of the pty bridge.

**Implementation gates (must close before dependent work):**

| Gate | Blocks | Status |
|------|--------|--------|
| **G1-D** Supervision **design** (process ownership contract) | **A6** start | **OPEN** — A1/A2 evidence in place; formal **G1-D** closure pending checklist sign-off below |
| **G1-R** Supervision **runtime validation** | Claiming lifecycle-complete **A7–A8** | **OPEN** — criteria **4–8** require manager + bridge experiments |
| **G2** Permission-free USB metadata | **A5** (manager runtime), **A6+** (Stage 1 live) | **PARTIAL** — **G2-A CLOSED**; **G2-B OPEN** ([A4-T](#a4-t-serialusbmanager--termux-metadata-transport)) |
| **G3-D** Discovery patch **design** (tags + protocol + IPC client shape) | **A9** start | **PARTIAL** — source-level criteria met; **sign-off** pending ([G3-D](#g3-d--design-gate-blocks-a9-start)) |
| **G3-R** Discovery **build/regression** (`sync_android`, desktop linux) | **A10** discovery acceptance | **OPEN** — requires **A9** build artifacts |

**Status of this document (at first split, 2026-12-30):** **A4 COMPLETED** / **G2-A CLOSED**. **FINAL ACCEPTANCE (2026-12-31):** **A8** and gates **G1-R**, **G2-B**, **G3-D** closed — see [implementation record](#implementation-and-validation-record-a4-t-through-a8). **Later (2026-12-31):** **A9**, **A8-H** implementation, **A10** appended to [A9–A10 record](#implementation-and-validation-record-a9-a10). **Active plan** — [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) — **A11** only.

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

See [Gate G2](#gate-g2-permission-free-usb-metadata) and Stage 1 ([below](#stage-1-permission-free-usb-enumeration)).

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

The **SerialUSBManager** companion app (and eventually the native Termux **manager** via **A4-T** transport) enumerates attached USB devices with **`UsbManager.getDeviceList()`** and descriptor getters only. **`termux-usb -l`** remains a **path-only** cross-check; it does **not** supply interface metadata. Stage 1 **never** requests USB permission, **never** calls `openDevice()`, and **never** performs USB transfers. **Termux:API** is **not** modified for metadata.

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
| **SerialUSBManager** | **`android_usb_serial/SerialUSBManager`** | Standalone Android app; permission-free USB descriptor enumeration (Stage 1 metadata); **does not** open devices or replace Termux:API |
| **USB serial manager** | **`tbgitoo/android_usb_serial`** | Singleton **Termux** process; Stage 1 consume metadata (**A4-T**); Stage 2; bridge supervision; device↔PTY map; IPC server |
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
                                                     │  S1: classify candidates    │
                                                     │  S2: auth + spawn bridges    │
                                                     │  IPC + state + supervision   │
                                                     └──────────┬─────────────────────┘
                                            A4-T (metadata)     │ termux-usb -e (Stage 2)
                                                               ▼
                                                     ┌──────────────────────────────┐
                                                     │ Termux:API (permission, FD)  │
                                                     └──────────────┬───────────────┘
                                                                    │
                     ┌──────────────────┐                           │ one bridge / device
                     │ SerialUSBManager │                           ▼
                     │ (metadata only)  │                    bridge → /dev/pts/N
                     └──────────────────┘
                          ▲
                          └── queried by manager (Stage 1); no USB open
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

## Gate G2: Permission-free USB metadata

**Production requirement:** CDC-ACM **Candidate** classification before permission **requires** detailed USB descriptors. **`termux-usb -l` alone is insufficient** (path strings only; Termux:API discards interface data in **`listDevices()`**).

**Plan decision (2026-12-30 replan):** Implement **A4** as a **dedicated Android application** — **`android_usb_serial/SerialUSBManager`** — using framework **`UsbManager.getDeviceList()`** and **`UsbDevice` / `UsbInterface` / `UsbEndpoint`** getters. **Do not modify** installed **Termux:API** or **`termux-usb`**. **Do not implement A5 manager runtime consumption** until **G2-B** closes ([milestone **A4-T**](#a4-t-serialusbmanager--termux-metadata-transport)).

**Architectural split:**

| Role | Owner |
|------|--------|
| Permission-free descriptor enumeration | **SerialUSBManager** (A4) |
| Metadata → Termux native manager | **A4-T** (deferred from A4 implementation) |
| USB permission, `openDevice`, FD to bridge | **Termux:API** + **`termux-usb`** (unchanged) |

### G2 acceptance (split)

| Sub-gate | Closes when | Blocks |
|----------|-------------|--------|
| **G2-A** | **SerialUSBManager** on tablet enumerates CPX (**0x239A:0x8018**) CDC comm + data interfaces and endpoints **without** USB permission dialog and **without** `openDevice()` | Declaring **A4** complete |
| **G2-B** | Native **Termux manager** retrieves the **same metadata model** programmatically (via **A4-T**) | **A5** runtime in manager, **A6+** live Stage 1 enumeration |

| Sub-gate | Status (2026-12-30) |
|----------|---------------------|
| **G2-A** | **CLOSED** — user-validated on tablet ([A4 tablet validation](#a4-tablet-validation-runtime-2026-12-30)) |
| **G2-B** | **OPEN** — transport feasibility verified; production **`usb_enumeration` v1** delivery pending |
| **G2 overall** | **PARTIAL** (do not treat as fully closed until **G2-B** closes) |

**Co-requirements:** Installing **`com.tb.serialusbmanager`** side-by-side with **`com.termux.api`** was required; **`termux-usb -l`** / bridge regression was **not** re-exercised in the validation report that closed **G2-A** (no regression reported by user).

**Do not** claim **A5** can **consume** metadata in the manager until **G2-B** is satisfied. **A5** may use **fixtures** exported from **G2-A** (manual JSON capture or unit-test files) for classifier logic only.

### SerialUSBManager — Android Studio project (read-only inspection, 2026-12-30)

Inspected generated tree at **`android_usb_serial/SerialUSBManager`** (user deleted prior Termux:API vendor forks; **do not recreate**).

| Item | Value |
|------|--------|
| **Project name** | `SerialUSBManager` (`settings.gradle`) |
| **Application ID** | **`com.tb.serialusbmanager`** |
| **Language** | **Java** (`MainActivity.java`; Kotlin not used for app code) |
| **minSdk** | **25** |
| **targetSdk** | **36** (`compileSdk` release **36**, minor API **1**) |
| **versionName / versionCode** | **1.0** / **1** |
| **Android Gradle Plugin** | **9.2.1** (`gradle/libs.versions.toml`) |
| **Gradle wrapper** | **9.4.1** |
| **Java language level** | **11** (`compileOptions`) |
| **UI** | **AppCompat** + **Material** + **ConstraintLayout**; **EdgeToEdge** in `MainActivity` |
| **Current UI** | USB inspector (post-A4): toolbar, Refresh, Copy JSON, scrollable descriptor list |
| **Manifest** | Exported launcher **`MainActivity`**; **`android.hardware.usb.host`** required; **no** USB permission intent filters |
| **Dependencies** | `activity-ktx`, `appcompat`, `constraintlayout`, `material` (versions in `libs.versions.toml`) |

**Preserve** this Studio-generated layout unless a concrete technical reason appears during implementation (e.g. adding a non-Activity component for **A4-T** without restructuring the module).

### A4 implementation (SerialUSBManager, 2026-12-30)

**Status:** **COMPLETED** — source, build, unit tests, and **tablet runtime validation**. **G2-A:** **CLOSED**. **G2-B:** **OPEN** (production **A4-T** metadata delivery pending).

**Source paths** (`android_usb_serial/SerialUSBManager`):

| Path | Role |
|------|------|
| `app/src/main/java/com/tb/serialusbmanager/MainActivity.java` | UI, refresh, USB attach/detach receiver, clipboard JSON |
| `app/src/main/java/com/tb/serialusbmanager/usb/UsbMetadataCollector.java` | `UsbManager.getDeviceList()` snapshot |
| `app/src/main/java/com/tb/serialusbmanager/usb/UsbEnumeration*.java`, `DeviceRecord`, `InterfaceRecord`, `EndpointRecord`, `EndpointMapper`, `UsbEnumerationJson` | **`usb_enumeration` v1** model + JSON |
| `app/src/main/res/layout/activity_main.xml` | Toolbar, Refresh, Copy JSON, scrollable list, empty state |
| `app/src/main/AndroidManifest.xml` | `android.hardware.usb.host` **required**; launcher Activity only |
| `app/src/test/java/.../UsbEnumerationJsonTest.java`, `EndpointMapperTest.java` | Unit tests |

**Build:**

```bash
cd android_usb_serial/SerialUSBManager
export ANDROID_HOME=$HOME/Library/Android/sdk
./gradlew assembleDebug testDebugUnitTest --no-daemon
```

| Item | Value |
|------|--------|
| Exit code | **0** (`BUILD SUCCESSFUL`) |
| Unit tests | **10** passed (`testDebugUnitTest`) |
| APK | `app/build/outputs/apk/debug/app-debug.apk` (~6.9 MB) |
| Application ID | **`com.tb.serialusbmanager`** |
| SHA-256 | `544bb919c5d229eebd4dfd248e80af379c57f6e5653a309008f74b08a905cc83` |

**Installation:** User built and installed via **Android Studio** on tablet (not via Cursor **`adb`** session).

**Static assurance (source):** No `requestPermission`, `openDevice`, `UsbDeviceConnection`, or `getSerialNumber()` in app sources; enumeration path is **`UsbMetadataCollector` only**.

### A4 tablet validation (runtime, 2026-12-30)

**Evidence type:** User-observed UI on Android tablet after successful install and launch. No automated log capture in this closure task.

**Permission behavior (user quote):** *“No, there was no USB permission dialogue, it went all smooth.”* — **SerialUSBManager** enumeration did **not** trigger Android USB **device authorization** UI.

**Functional checks (user-confirmed):** Graphical UI operable; **UsbManager** enumeration of attached **Adafruit Circuit Playground Express**; path, VID/PID, device and interface classes, endpoints, directions, transfer types, max packet sizes, and attributes displayed.

#### CPX application-mode descriptors (user-observed)

| Level | Field | Value |
|-------|--------|--------|
| Device | VID / PID | **0x239A** / **0x8018** (decimal JSON: **9114** / **32792**) |
| Device | class / subclass / protocol | **239** (0xEF) / **2** (0x02) / **1** (0x01) |
| Interface **0** | class / subclass / protocol | **2** (0x02) / **2** (0x02) / **0** (0x00) |
| Interface **0** endpoint | address | **129** (0x81) |
| | direction / transfer type | **IN** / **INTERRUPT** |
| | max packet / attributes | **16** / **3** (0x03) |
| Interface **1** | class / subclass / protocol | **10** (0x0A) / **0** / **0** |
| Interface **1** endpoint 1 | address | **2** (0x02) |
| | direction / transfer type | **OUT** / **BULK** |
| | max packet / attributes | **64** / **2** (0x02) |
| Interface **1** endpoint 2 | address | **131** (0x83) |
| | direction / transfer type | **IN** / **BULK** |
| | max packet / attributes | **64** / **2** (0x02) |

**A5 baseline fixture:** The above table is the authoritative **G2-A** reference for CPX **usb_enumeration** v1 fixtures (copy via app **Copy JSON** when capturing machine-readable form). **Do not** substitute values from datasheets or prior bridge notes.

#### Technical interpretation (Stage 1 / A5 planning only)

1. **Device-level class 0xEF** (Miscellaneous) does **not** alone identify CDC-ACM; **interface-level** inspection is required.
2. **Interface 0** — CDC **communication**: class **0x02**, subclass **0x02** (ACM).
3. **Interface 1** — CDC **data**: class **0x0A**.
4. Bulk endpoints **0x02 OUT** and **0x83 IN** align with the previously verified USB→PTY bridge bulk pairing for this CPX profile (bridge path unchanged; not re-run here).
5. **A5** CDC-ACM **Candidate** classification must use **interface** rules (and VID/PID), not device class alone. **A5 not started.**

#### A4-T input contract

Verified **A4** output shape remains **`usb_enumeration` `schema_version` 1** ([metadata model](#metadata-model-usb_enumeration-v1-transport-independent)). **A4-T** must expose **this** model to native Termux processes. **Android→Termux return path feasibility is verified** via Termux **`RUN_COMMAND`** ([A4-T](#a4-t-serialusbmanager--termux-metadata-transport)); **production delivery of full metadata pending**.

### A4 functional scope (delivered)

Bounded **A4** delivers **UI + in-process metadata model** inside **SerialUSBManager**:

1. Enumerate via **`UsbManager.getDeviceList()`**.
2. Display device **path** / name, **VID/PID**, device class/subclass/protocol, **interface_count**.
3. Per-interface: **id**, class, subclass, protocol.
4. Per-endpoint: **address**, **direction**, **transfer_type**, **max_packet_size**, raw **attributes** (integer).
5. **Refresh** control (manual re-read).
6. Clear **empty-device** state when no USB devices attached.
7. **USB attach/detach:** register for **`ACTION_USB_DEVICE_ATTACHED`** / **`ACTION_USB_DEVICE_DETACHED`** (or periodic refresh on resume) to update the list — **no** `requestPermission()` for enumeration.

**Explicit exclusions for A4:** no `openDevice()`, no USB transfers, no serial transport, no bridge/PTY, no Arduino CLI, no Termux package changes, no Connect/Disconnect UI.

### Metadata model `usb_enumeration` v1 (transport-independent)

Shared contract between **SerialUSBManager**, future **A4-T** transport, and **A5** classifier. **Not** tied to Termux JSON stdout.

| Field | Type | Notes |
|-------|------|--------|
| `schema_version` | integer | **`1`** for this revision |
| `devices` | array | Sorted by **`path`** ascending |
| `devices[].path` | string | `UsbDevice.getDeviceName()` |
| `devices[].vendor_id` | integer | Decimal VID |
| `devices[].product_id` | integer | Decimal PID |
| `devices[].device_class` | integer | USB class code |
| `devices[].device_subclass` | integer | |
| `devices[].device_protocol` | integer | |
| `devices[].interface_count` | integer | Redundant with `interfaces.length`; aids UI |
| `devices[].interfaces` | array | Android interface index order |
| `interfaces[].id` | integer | `UsbInterface.getId()` |
| `interfaces[].interface_class` | integer | |
| `interfaces[].interface_subclass` | integer | |
| `interfaces[].interface_protocol` | integer | |
| `interfaces[].endpoint_count` | integer | |
| `interfaces[].endpoints` | array | |
| `endpoints[].address` | integer | |
| `endpoints[].attributes` | integer | Full `bmAttributes` |
| `endpoints[].max_packet_size` | integer | |
| `endpoints[].direction` | string | `"in"` \| `"out"` \| `"unknown"` |
| `endpoints[].transfer_type` | string | `"control"` \| `"isochronous"` \| `"bulk"` \| `"interrupt"` \| `"unknown"` |

**Empty bus:** `{ "schema_version": 1, "devices": [] }`.

**Implementation note:** Keep serialization (`toJson()` / parser) in a **non-UI** class so **A4-T** and **A5** reuse the same types.

### Android → Termux integration options (planning — not implemented in A4)

| Option | Termux invokes? | JSON to Termux? | Polling? | Root? | Foreground? | Survives Activity close? | Network? | Coexists with Termux:API? |
|--------|-----------------|-----------------|----------|-------|-------------|--------------------------|----------|---------------------------|
| **A. Exported `Service` + `am startservice`** | **Yes** — shell `am` (or Termux `am` when on `PATH`) | Requires result channel (file, provider, or log) — **not** stdout by default | Manager may poll file/cache | **No** | Service can run background | **Yes** if sticky/started service | **No** | **Yes** — separate package |
| **B. `BroadcastReceiver` + `am broadcast`** | **Yes** | One-way unless ordered broadcast + `setResult` (fragile; size limits) | Often paired with provider/file | **No** | Receiver runs briefly | **Yes** for manifest receiver | **No** | **Yes** |
| **C. Exported `ContentProvider` + `content query`** | **Yes** — Android **`cmd content query`** / `content` on many devices | **Yes** — cursor rows or single JSON column | Manager polls on Stage 1 refresh | **No** | Independent of Activity | **Yes** | **No** | **Yes** |
| **D. Explicit Binder / AIDL from native tool** | **No** from shell alone — needs JNI helper in manager | **Yes** | N/A | **No** | Varies | **Yes** | **No** | **Yes** but heavier |
| **E. Shared storage file (SAF / Downloads)** | Awkward from Termux; permissions UX poor | File read | Poll mtime | **No** | N/A | **Yes** | **No** | **Yes** but brittle |

**Planning recommendation (2026-12-30, superseded for Termux-on-tablet):** **C — exported `ContentProvider`** was the initial smallest-**pull** design. **Tablet probes rejected Termux→app pull** (attribution). **Selected return channel (feasibility verified):** Termux **`am broadcast`** (request) + SerialUSBManager **`RUN_COMMAND`** (response JSON via **`RUN_COMMAND_STDIN`**). Historical **ContentProvider** rationale:

1. Termux shell can **`content query --uri content://com.tb.serialusbmanager/...`** without rooting.
2. Synchronous JSON retrieval without starting a visible Activity.
3. No network listener; no conflict with Termux:API USB permission path.
4. Caller restriction via **`Binder.getCallingUid()`** → allow only **`com.termux`** (and optionally the app itself) without a shared signature permission.

**Alternatives if `content` unavailable on a device profile:** **A** — foreground **`Service`** writing atomically to a world-inaccessible path is insufficient cross-app; pair **Service** computation with **Provider** read path.

**Defer implementation:** **A4-T** owns Provider/Service + Termux client helper; **not** part of **A4** bounded scope unless plan is revised.

### A4 security (planning)

| Topic | Decision |
|-------|----------|
| **Exported components** | **A4:** launcher **Activity** only (already exported). **A4-T (planned):** minimal exported **broadcast receiver** (request) + Termux **`RUN_COMMAND`** (response); no ContentProvider in current repo |
| **Who can read metadata?** | Default deny; **A4-T** restricts to **Termux** (`com.termux`) by UID/package check — metadata is not secret but reduces drive-by scanning |
| **Serial numbers** | **Exclude** `UsbDevice.getSerialNumber()` — may require permission on newer API levels |
| **USB host** | Declare **`android.hardware.usb.host`** `uses-feature` (not required=false) when implementing enumeration — documents host dependency |
| **Runtime permissions** | **None** for A4 enumeration — **no** `USB_PERMISSION` request for metadata |
| **USB open** | **Forbidden** in A4/A4-T metadata paths |

### A4 validation (acceptance tests)

| # | Criterion | Status |
|---|-----------|--------|
| 1 | Builds in Android Studio / Gradle | **Pass** (implementer session) |
| 2 | Installs side-by-side **`com.tb.serialusbmanager`** / **`com.termux.api`** | **Pass** (user install) |
| 3 | Empty bus UI | **Not reported** in closure task |
| 4 | CPX **0x239A:0x8018** + CDC comm/data interfaces | **Pass** ([CPX table](#cpx-application-mode-descriptors-user-observed)) |
| 5 | No USB **device** permission dialog | **Pass** (user quote) |
| 6 | No `openDevice()` | **Pass** (static source + permission UX) |
| 7 | Refresh / detach handling | **Not reported** in closure task |
| 8–9 | **`termux-usb -l`** / bridge unchanged | **Not re-run** (no regression reported) |

### SUPERSEDED — Termux:API modification strategy (historical)

> **Status:** **SUPERSEDED** by **SerialUSBManager** (2026-12-30 replan). **Do not implement.** Preserved investigation evidence below.

Previous plan: patch **`termux-api`** (`UsbAPI.java` **`list-detail`**) and **`termux-usb -d`**; deploy replaced F-Droid **`com.termux.api`**. Abandoned because F-Droid signing is incompatible with ad-hoc builds (uninstall loses USB grants). User **deleted** isolated vendor trees; replan uses separate app **`com.tb.serialusbmanager`**.

#### A4 investigation (read-only, 2026-12-30) — historical

**Tablet installs (confirmed):**

| Component | Version / path |
|-----------|----------------|
| **`termux-api` Debian package** | **0.60.1** (`aarch64`) |
| **`com.termux.api` APK** | **`versionName=0.54.1`**, **`versionCode=1004`**, **`compileSdk=35`**, **`targetSdk=28`** (Mac `aapt` on pulled `base.apk`, 2026-12-30) |
| **Installed APK signature** | **F-Droid** (`CN=FDroid, OU=FDroid, O=fdroid.org`) — **not** replaceable by local debug/release keys without uninstall |
| **Upstream F-Droid README (termux-api repo)** | Latest published **`v0.54.1`** (CLI may be newer than plugin — normal) |

**Source pins for implementation (planning):**

| Repo | Pin |
|------|-----|
| [termux-api-package](https://github.com/termux/termux-api-package) | tag **`v0.60.1`** → `scripts/termux-usb.in`, native **`termux-api.c`** / broadcast client |
| [termux-api](https://github.com/termux/termux-api) | tag **`v0.54.1`** @ **`7d907a41…`** (F-Droid baseline) **or** master @ APK-matching tag once **`versionName`** verified |
| [termux-packages](https://github.com/termux/termux-packages) | **`packages/termux-api/build.sh`** — **`TERMUX_PKG_VERSION=0.60.1`**, src = api-package tarball |

**Current `list` path (source — `UsbAPI.java` / inner `UsbService`):**

- Action **`list`** → **`runListAction`** → **`listDevices(JsonWriter)`**.
- **`UsbManager.getDeviceList()`** only; JSON array of **device path strings** — **no** `openDevice`, **no** `requestPermission`.

**Build / signing (upstream README + `app/build.gradle`):**

- **Android:** Gradle, **`compileSdkVersion=35`**, **`minSdkVersion=24`**, **`targetSdkVersion=28`**, AndroidX.
- **Signing:** Release uses project keys; debug uses **`testkey_untrusted.jks`** (public in repo for debug).
- **Critical:** Termux:API must be signed with the **same key as the main Termux app**; **only Termux** may call plugin APIs. **Different signature builds cannot update the installed APK in place** — user must **uninstall** Termux:API (and per README, plugins) before installing another signing line.
- **Do not assume** a locally signed APK replaces F-Droid **`com.termux.api`** without uninstall.

**Isolated test APK (different `applicationId`):** **Not viable** for standard **`termux-api` / `termux-usb`** IPC — broadcasts target **`com.termux.api` / `TermuxApiReceiver`**; alternate package would not receive existing CLI traffic without duplicating the whole Termux plugin trust model.

**Preserve USB open/FD:** Implement **`list-detail`** (or equivalent) as a **new `UsbService` action** only; **do not change** **`permission`**, **`open`**, **`ResultReturner.WithAncillaryFd`**, or **`termux-callback`** chain.

**Rollback (deployment):** Backup **`base.apk`** path / install official [F-Droid Termux:API](https://f-droid.org/en/packages/com.termux.api/) + **`pkg install termux-api=0.60.1`**; **re-grant USB** permissions after APK replace.

### A4 deployment options (comparison)

| Option | Viable for G2 tablet test? | Risk to USB FD handoff | Rollback |
|--------|----------------------------|-------------------------|----------|
| **A — Update `com.termux.api` in place** | Only if APK is signed with **same key as installed** (typically **not** available for ad-hoc builds) | **High** if uninstall required — **USB grants lost** | Reinstall official F-Droid APK + restore CLI package |
| **B — Side-by-side test APK** | **No** for `termux-usb` without breaking Termux trust model | N/A | N/A |
| **C — Build/test off-tablet first** | **Yes** for JSON/schema/unit tests; emulator with debug keys **does not** prove tablet Termux IPC | **None** on production tablet | N/A |

**Recommended strategy (least disruptive):** **C → then controlled A.**

1. **C:** Implement patch in a fork; validate **`list-detail`** JSON via **instrumented tests / emulator** and static review; keep **`termux-usb -l`** unchanged.
2. **Tablet:** Deploy only after **documented backup** of working **`com.termux.api`** + explicit user acceptance of reinstall; prefer **upstream PR + F-Droid** long-term; short-term tablet trial only with **rollback APK** staged and **no** overwrite of working USB until G2 passes on a **non-production** window.

#### A4 API extension design (superseded)

| Layer | Change |
|-------|--------|
| **APK** | Action **`list-detail`** in **`UsbService.onStartCommand`**; detail JSON writers — **`UsbManager.getDeviceList()`** getters only |
| **CLI** | **`termux-usb -d`** → **`termux-api Usb -a list-detail`**; **`-l`** path unchanged |

**JSON schema `termux_usb_list_detail` v1** (superseded by [`usb_enumeration` v1](#metadata-model-usb_enumeration-v1-transport-independent); same field semantics):

```json
{
  "schema_version": 1,
  "devices": [
    {
      "path": "/dev/bus/usb/001/002",
      "vendor_id": 9114,
      "product_id": 32792,
      "device_class": 239,
      "device_subclass": 2,
      "device_protocol": 1,
      "interface_count": 3,
      "interfaces": [
        {
          "id": 0,
          "interface_class": 2,
          "interface_subclass": 2,
          "interface_protocol": 0,
          "endpoint_count": 1,
          "endpoints": [
            {
              "address": 130,
              "attributes": 2,
              "max_packet_size": 64,
              "direction": "in",
              "transfer_type": "bulk"
            }
          ]
        }
      ]
    }
  ]
}
```

- **VID/PID / class codes:** decimal integers (Android `UsbDevice` / `UsbInterface` getters). Manager (**A5+**) may format VID/PID as **`0xXXXX`** for IPC.
- **`direction`:** `"in"` \| `"out"` \| `"unknown"` (from endpoint address mask).
- **`transfer_type`:** `"control"` \| `"isochronous"` \| `"bulk"` \| `"interrupt"` \| `"unknown"` (from `attributes` xfer-type mask).
- **Ordering:** `devices[]` sorted by **`path`** ascending; interface/endpoint order matches Android descriptor index order.
- **Empty bus:** `{"schema_version":1,"devices":[]}`.

#### A4 implementation attempt (isolated checkout, 2026-12-30 — superseded, trees deleted)

**Checkout roots (not committed):** `android_usb_serial/vendor/termux-api`, `android_usb_serial/vendor/termux-api-package`.

| Repo | Pin | Revision |
|------|-----|----------|
| [termux-api](https://github.com/termux/termux-api) | tag **`v0.54.1`** | **`7d907a41dc4812a0177c0afa1afe2263c7bd165c`** |
| [termux-api-package](https://github.com/termux/termux-api-package) | tag **`v0.60.1`** | **`24e3583e6da0eab596a072f384630f58a9ea2278`** |

**Files changed:**

| Path | Change |
|------|--------|
| `vendor/termux-api/.../UsbAPI.java` | **+107** — `list-detail` action + detail JSON writers |
| `vendor/termux-api-package/scripts/termux-usb.in` | **`-d`** flag, usage text, dispatch alongside **`-l`** |

**Build (Mac host):**

```bash
export ANDROID_HOME=$HOME/Library/Android/sdk
cd android_usb_serial/vendor/termux-api
./gradlew assembleDebug --no-daemon
```

| Item | Value |
|------|--------|
| Gradle | **8.9** (wrapper) |
| `compileSdk` / `targetSdk` / `minSdk` | **35** / **28** / **24** (from `gradle.properties`) |
| Exit code | **0** (`BUILD SUCCESSFUL`) |
| Artifact | `app/build/outputs/apk/debug/termux-api-app_v0.54.1+debug.apk` (~8.9 MB) |
| Built APK signer | **Debug keystore** (`CN=APK Signer` — repo `testkey_untrusted.jks`) |

**Source validation (static — no tablet deploy):**

| # | Check | Result |
|---|--------|--------|
| 1 | **`list`** action unchanged | **Pass** — `runListAction` / `listDevices` untouched |
| 2 | **`permission`** unchanged | **Pass** |
| 3 | **`open`** / FD callback unchanged | **Pass** |
| 4 | **`list-detail`** metadata-only | **Pass** — no `openDevice`, `requestPermission`, serial number |
| 5 | Deterministic JSON | **Pass** — sorted device paths; structured `JsonWriter` |
| 6 | Empty device list | **Pass** — valid object with empty `devices` |
| 7 | Composite devices | **Pass** — iterates all interfaces/endpoints per device |

**Deployment decision (historical):** **STOP — not deployed.** F-Droid vs debug signing incompatible. **Lesson retained:** avoid Termux:API replacement for metadata.

**A4 milestone status (superseded fork attempt):** Abandoned Termux:API patch path. Current **SerialUSBManager** track: **COMPLETED** — see [A4 tablet validation](#a4-tablet-validation-runtime-2026-12-30).

---

## Gate G1: Termux process ownership (supervision)

**Status: OPEN** (split **G1-D** / **G1-R** — see below). **A1 source** + **live A3 tree** (2026-12-30). Criteria **1–3** met; **`waitpid(bridge_pid)` rejected** for separate manager.

### G1-D — design gate (blocks **A6** only)

**Closes when** the supervision contract is frozen enough to **implement** manager spawn/liveness without claiming runtime proof:

- [x] Verified **`termux-usb -e`** → **`ptyserial`** chain ([A1](#a1-verified-launch-chain-termux-usb--e-ptyserial-usb-path)).
- [x] **`ptyserial`** is a **descendant**, not direct child of **`termux-usb`** — **no** default **`waitpid(bridge_pid)`** ([G1 live tree](#g1-live-runtime-observation-tablet-read-only-2026-12-30--a3-bridge-active)).
- [x] **IPC v1** registration + liveness model (**A2**) — **provisional** until **G1-R**.
- [ ] **G1-D sign-off:** A6 may start when this subsection is accepted (criteria **1–3** + A2 supervision text). **Does not** require manager binary or criteria **4–8**.

**A6 blocked until:** **G1-D** closed (not full **G1-R**).

### G1-R — runtime validation gate (blocks lifecycle completion claims)

**Closes when** [G1 acceptance criteria](#g1-acceptance-criteria-runtime) **4–8** (+ manager-spawn **`waitpid`** trial) are **exercised with a real manager** during **A6–A8**.

**A7–A8** implement against **G1-D** provisional contract; **must not** claim supervision is **fully validated** until **G1-R** closes.

**Do not** mark **G1-R** closed in this planning pass. **Do not** claim manager supervision is implemented.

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
| **20100** | 20099 | 20100 | 20100 | **Z** | `[ptyserial] <defunct>` (**`forkpty`** child — **fixed** in vendor `ptyserial.cpp` 2026-12-30; see [zombie fix](#forkpty-child-zombie-fix-2026-12-30)) |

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

**G1-R status: OPEN** — criteria **1–3** support **G1-D**; criteria **4–8** are **G1-R** and remain **outstanding** until manager-era tests (**A6–A8**). Live A3 tree / **waitpid(bridge_pid)** inference **documented**.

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

Criteria **1–3** support **G1-D**. Criteria **4–8** are **G1-R** (manager era). **A6** may proceed after **G1-D**; **G1-R** completes during **A6–A8** validation. IPC supervision model **strengthened** by runtime tree; not **validated** end-to-end until **G1-R**.

---

## Gate G3: Android serial-discovery compatibility

**Status (ORIGINAL DESIGN, 2026-12-30): PARTIAL** (upstream @ **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** inspected read-only). Split **G3-D** / **G3-R** to remove circular dependency with **A9**. **FINAL ACCEPTANCE:** [G3-D design sign-off](#g3-d--design-sign-off-closed-2026-12-31) **CLOSED** 2026-12-31.

### G3-D — design gate (blocks **A9** start)

**Closes when** Android adapter design is frozen from evidence (no **`sync_android.go`** implementation required):

- [x] Build-tag plan (`linux && !android` + **`sync_android.go`**) documented below.
- [x] Handler protocol **HELLO / START / START_SYNC / LIST / STOP / QUIT** (v2.2.1).
- [x] CLI **START_SYNC** + watchersCache understood (**A1**).
- [x] **A2** IPC client behavior for **`sync_android`** specified (**A9** table).
- [x] Desktop preservation strategy (narrow tag only).
- [ ] **G3-D sign-off:** same checklist as [G3-D acceptance](#g3-d-acceptance-design--maps-to-g3-d-gate) below.

**A9 may begin after G3-D closes** (design checklist + sign-off). **A8** must provide manager IPC behavior **A9** polls.

### G3-R — build/regression gate (closes during **A9** / **A10**)

**Closes when:**

- [ ] **`sync_android.go`** compiles on **`GOOS=android`** (**A9**).
- [ ] Desktop **linux** regression build succeeds after tag change (**A9/A10**).
- [ ] Required protocol tests pass (**A10**).

**Do not** mark **G3-R** closed in this planning pass. **Do not** implement **`sync_android.go`** here.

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

**A1 build-tag verdict:** **`sync_linux.go`** → **`//go:build linux && !android`** plus new **`sync_android.go`** (`//go:build android`) exporting **`Start(ctx, eventCB, errorCB) error`** is **necessary and sufficient** at **source** level; **`sync.go`** unchanged. Excluding **`sync_linux.go`** drops **enumerator / uevent / `/dev`** from the Android build. **Link-level proof** and **`go.bug.st/serial`** dead-code — **A9** build + **G3-R** (not **G3-D** alone).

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

**G3-D acceptance (design — maps to [G3-D gate](#g3-d--design-gate-blocks-a9-start)):**

- [x] Android file selection documented
- [x] Required **`sync.Start` / `Stop`** + handler callbacks documented
- [x] Protocol **HELLO / START / START_SYNC / LIST / STOP / QUIT** (v2.2.1)
- [x] CLI uses **START_SYNC** + cache for **`board list`** (arduino-cli source, A1)
- [x] **`Stop()`** must invoke **`stopSync` cancel** — Linux proven; Android **design** in A9
- [ ] **G3-D sign-off:** formal closure before **A9** start (evidence above; no **`sync_android.go`** in repo yet)

**G3-R acceptance (build/regression — during A9/A10):**

- [ ] **`sync_android.go`** compiles on **`GOOS=android`** (**A9**)
- [ ] Desktop **linux** regression build after tag change (**A9/A10**)
- [ ] Required protocol tests pass (**A10**)

**G3 status:** **G3-D** design items satisfied at source level; **G3-D sign-off** open; **G3-R OPEN** until **A9/A10** builds.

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

**Order:** **A4 (done) → A4-T (production, NEXT) → A5 → A6 → A7 → A8 → A9 → A10 → A11**. Gates: [G1-D/R](#gate-g1-termux-process-ownership-supervision), [G2](#gate-g2-permission-free-usb-metadata), [G3-D/R](#gate-g3-android-serial-discovery-compatibility).

| Milestone | Focus | Gate / prerequisite |
|-----------|--------|---------------------|
| **A1** | Process tree, bridge, protocol, **G1/G3** evidence | Investigation **COMPLETED** |
| **A2** | IPC v1 contract, state machine, lifecycle (**DESIGN COMPLETED**) | — |
| **A3** | Bridge vendor into `android_usb_serial` | **COMPLETED** |
| **A4** | **SerialUSBManager** permission-free USB enumeration (UI + model) | **COMPLETED** — **G2-A CLOSED** |
| **A4-T** | Production **`serialusb-list`** + RUN_COMMAND transport | **NEXT** — feasibility verified; **G2-B OPEN** |
| **A5** | CDC-ACM candidate classification | **NOT STARTED** — fixture tests anytime; **live runtime after G2-B** |
| **A6** | Manager singleton + supervision | **G1-D** closed; **A5** + production **A4-T** / **G2-B** for live metadata |
| **A7** | Async authorization + provisioning | **A6**; provisional **G1-D**; **G1-R** during validation |
| **A8** | PTY registration + disconnect | **A7**; **G1-R** during validation |
| **A9** | `serial-discovery` Android patch | **G3-D** closed; **A8** IPC behavior available |
| **A8-H** | Termux consolidation **implementation** | **A9** complete; before **A10** — [active plan](versioning_plan_v5_0A.md) |
| **A10** | Build/install + CLI validation | **A8-H** + **A9**; closes **G3-R** items |
| **A11** | Code::Blocks provisioning plan | **A10** |

---

### A1: Source-level bridge, process, and discovery investigation

**Status:** **INVESTIGATION COMPLETED** (2026-12-30). Gates: **G1-D** / **G1-R**; **G3-D** / **G3-R** (see below).

**Objective:** Document process chain, supervision approach, discovery protocol, build-tag surface; pin bridge SHA; preserve PTY-S2.

#### A1 outcomes

| # | Result |
|---|--------|
| 1 | **Bridge full commit:** `2fad53d70a3d0f56397549f5c9b748967c4103bd` @ `$HOME/git/Termux-serial-tty` (tablet) |
| 2 | **Working tree:** dirty **`ptyserial`**, **`bin/libusbuart.so`**, **`examples/ptyserial.o`**; untracked **`pty.log`** — matches **rebuilt** PTY-S2 binary, not pristine tree |
| 3 | **`ptyserial` SHA-256 (tablet):** `c646cecb172d9e81ca02d8ea9f65b43849161b0db86116dd3db03043462e14c8` (AArch64 DYN) |
| 4 | **Launch chain:** [G1 verified chain](#a1-verified-launch-chain-termux-usb--e-ptyserial-usb-path) |
| 5 | **Runtime tree:** **Not captured** — no bridge running; see [minimal manual test](#a1-runtime-observation-tablet-read-only-2026-12-30) |
| 6 | **Supervision:** **provisional IPC registration + liveness** (not **`waitpid(bridge_pid)`** as confirmed); **G1-D** for design; **G1-R** for runtime acceptance |
| 7 | **G3:** CLI **START_SYNC** path confirmed in source; Android tag plan **sufficient at source level**; **two build-tag** change + **`sync_android.go`** required |
| 8 | **PTY-S2 baseline:** not restarted, not disturbed |

**Relevant bridge paths (tablet checkout):** `examples/ptyserial.cpp`, `ptyserial` (built), `bin/libusbuart.so`, `Makefile`.

**Dependencies delivered:** **A2** completed (design); **A3+** may cite IPC v1; **A6** blocked on **G1-D**; **A9** blocked on **G3-D** (not **G3-R**).

**Exclusions honored:** No build, USB, bridge start, CLI run, packages.

---

### A2: IPC, manager lifecycle, authorization state model

**Status:** **DESIGN COMPLETED** (2026-12-30). Planning-only; no files in **`android_usb_serial`**.

**Objective:** Freeze **IPC v1** ([IPC design](#ipc-design-a2-contract-v1)), [device state machine](#manager-device-state-machine-a2), [bridge registration/liveness](#bridge-registration-and-liveness-a2), [manager lifecycle](#lifecycle-and-process-ownership-a2), [async authorization](#asynchronous-authorization-stage-23--a2-contract).

**Preserved A1 findings:** bridge @ **`2fad53d70a3d0f56397549f5c9b748967c4103bd`**; PTY-S2; Termux FD handoff; **`ptyserial`** owns FD/PTY; no **`waitpid(bridge_pid)`**; **G1-D** evidence present; **G1-R** open; **G3-D** design largely complete; **G3-R** open; CLI **START_SYNC** + watchersCache.

**Supervision:** Persistent bridge socket + **REGISTER_BRIDGE** / **BRIDGE_READY** / **GOODBYE** — explicitly **PROVISIONAL** until **G1-R** closes (optional 60 s manager **PING** on bridge socket).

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

**Status:** **COMPLETED** (2026-12-30). Sources vendored; historical **A3** binary **SHA=c646cecb…**; **zombie-corrected** vendor source is the **preferred development baseline** (see [Verified bridge baseline](#verified-bridge-baseline)).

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

**Runtime PTY-S2 (original A3 experiment binary `c646cecb…`):** User-verified on tablet (Hello World, ping→pong) per A3 acceptance row — distinct from post-fix binary below.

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

#### forkpty child zombie fix (2026-12-30)

**Root cause:** For **`argc <= 2`** (Termux **`termux-usb -e ./ptyserial <fd>`**), the **`forkpty`** child exits immediately; parent never **`waitpid()`**’d it; **`SIGCHLD`** handler only set **`terminated`**. One zombie per bridge while running ([G1 live capture](#g1-live-runtime-observation-tablet-read-only-2026-12-30--a3-bridge-active) PID **20100**).

**Code change (`bridge/examples/ptyserial.cpp` only):**

1. After parent **`forkpty`**, if **`argc <= 2`**: **`waitpid(pid, …, 0)`** with **`EINTR`** retry; then **`pid = -1`**.
2. Reap runs **before** **`signal(SIGCHLD, doexit)`** and USB **`attach`** — child exit does not trip USB loop termination; wait ends as soon as the child exits (not part of long-lived loop).
3. Error/shutdown paths: **`kill`/`waitpid`** only when **`pid > 0`** (**`argc > 2`** exec path unchanged).

**Build (isolated):** `~/experiments/android_usb_serial-zombiefix-20261230/bridge`

```sh
cd ~/experiments/android_usb_serial-zombiefix-20261230/bridge
make clean all ptyserial
```

**Result:** success; **ELF64 AArch64**; **`ptyserial`** SHA-256 **`4ac2f671b6f083381083360a123f89322ac24c210436f75a24f5d55fcf3ffcc8`** (differs from pre-fix **`c646cecb…`**).

**Runtime validation (zombie-corrected build):**

| Item | Status |
|------|--------|
| Build | **SUCCESS** — experiment **`~/experiments/android_usb_serial-zombiefix-20261230/bridge`** |
| SHA-256 | **`4ac2f671b6f083381083360a123f89322ac24c210436f75a24f5d55fcf3ffcc8`** |
| User confirmation | **“Yes, works”** — per user report after following zombiefix test instructions |
| User-confirmed behavior | **No persistent zombie child**; bridge operational; **Hello World**; **`ping` + LF → `pong`** |
| Agent-captured evidence | **None** for this run (no new PIDs / `ps` log recorded post-fix) |

**Vendor source:** Fix merged in **`android_usb_serial/bridge/examples/ptyserial.cpp`** (reference **Termux-serial-tty** unchanged). Historical binaries **`c646cecb…`** (A3 experiment + reference checkout) **preserved** as baselines.

**Remaining lifecycle note:** **`argc > 2`** exec path still uses **`SIGCHLD`** + shutdown **`kill`** (unchanged).

#### Verified bridge baseline

| Baseline | Role |
|----------|------|
| **Reference `Termux-serial-tty` @ 2fad53d** + tablet **`c646cecb…`** | Historical PTY-S2 proof; **do not overwrite** |
| **A3 experiment binary `c646cecb…`** | Byte-identical to reference; archived evidence |
| **Zombie-corrected vendor tree + `4ac2f671…`** | **Preferred** for future **`android_usb_serial`** work |

**Preserved contracts:** Termux USB FD argv handoff; **`PTY_SLAVE=`**; dynamic **`/dev/pts/N`**; CPX **0x239a:0x8018**; USB I/O unchanged aside from child reap.

---

### A4: SerialUSBManager USB metadata enumeration

**Status:** **COMPLETED** (2026-12-30). [Implementation](#a4-implementation-serialusbmanager-2026-12-30) + [tablet validation](#a4-tablet-validation-runtime-2026-12-30). **G2-A CLOSED.**

**Objective:** Close **G2-A** — permission-free structured USB metadata for Stage 1 / **A5** classifier fixtures; **Termux:API unchanged**. **Satisfied.**

**Delivered:** Model, UI, JSON copy, USB refresh paths; user-validated CPX descriptors.

**Dependencies:** A2 device-record shape (informational); **not** A4-T, A6.

**Exclusions honored:** No **A4-T**, manager, bridge, Termux:API/`termux-usb` edits.

**Acceptance:** [A4 validation](#a4-validation-acceptance-tests) — CPX + permission-free criteria **pass**.

---



---

## Implementation and validation record (A4-T through A8)

> **Harmonization note (2026-12-31):** Material below was moved verbatim from the former active plan ([document control](#document-control-archive)). Earlier sections in this archive retain **ORIGINAL DESIGN** gate tables (e.g. **G1-D** / **G3-D** **OPEN** at the 2026-12-30 split). Labels **FINAL ACCEPTANCE** / **RUNTIME VALIDATION** / **CORRECTIVE CHANGE** in subsections supersede stale gate rows for **implementation status only** — do not delete the earlier observations.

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

## Implementation and validation record (A9–A10) {#implementation-and-validation-record-a9-a10}

> **Harmonization note (2026-12-31):** Material below was moved verbatim from [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) when **A9**, **A8-H** implementation, and **A10** closed. Earlier gate tables may still show **G3-R OPEN** at design time; **A10** record supersedes for **Android runtime** status (**PARTIAL** overall until desktop **linux** regression).

## A9 — Android serial-discovery adapter (implementation)

**Status:** **IMPLEMENTED** (2026-12-31). **G3-R:** partial (**NATIVE-BUILD-VERIFIED**, **MOCK-TESTED**); **RUNTIME-VERIFIED** deferred to **A10**.

### Implementation record

| Item | Value |
|------|--------|
| Upstream pin | **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** (`v1.5.2`) |
| Dev tree (Mac) | `~/git/serial-discovery` @ pin (detached HEAD) |
| Tablet experiment | `~/experiments/a9-serial-discovery-20261231/serial-discovery` (copy of M1 pin + patch; **M1 tree untouched**) |
| Files changed | `sync/sync_linux.go` (`//go:build linux && !android`); **new** `sync/sync_android.go`, `sync/manager_ipc_android.go`, `sync/sync_android_test.go` |
| Patch | `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` + README in sister repo `patches/README-serial-discovery-v1.5.2-android.md` |
| Deviations from G3-D | None — matches polled **LIST_PORTS**, **3 s** interval, **`processUpdates`** / **`toDiscoveryPort`** reuse |

**Native Termux build (required):**

```bash
cd ~/experiments/a9-serial-discovery-20261231/serial-discovery
go build -o serial-discovery-a9 .
```

| Field | Result |
|-------|--------|
| `go version` | **go1.27.5 android/arm64** |
| `GOOS` / `GOARCH` / `GOHOSTOS` / `GOHOSTARCH` | **android** / **arm64** / **android** / **arm64** |
| Binary | `serial-discovery-a9` |
| SHA-256 | **`1596d83744aa589f62aedf47585b18dc81ab73701bfc615831953f5058b831c8`** |
| `sync` package (android) | `sync.go`, `manager_ipc_android.go`, `sync_android.go` — **no** `sync_linux.go` |

**Mock IPC test (tablet, no real manager / no USB):**

```bash
go test -c -o ../sync.test ./sync
../sync.test -test.v -test.run TestAndroidMockManagerIPC
```

**Result:** **PASS** (9.13s) — `provision=true` then `provision=false` polls; **add** `/dev/pts/7`; **remove**; no duplicate **add**.

**Optional macOS validation:** **NOT TESTED** (`go` not available on host shell used for edit). **Linux build/runtime:** **NOT TESTED** (deferred per policy).

**Restrictions honored:** No install under `~/packages/builtin/tools/serial-discovery/`; no `arduino-cli board list`; no live manager **provision=true**.

### Target

| Item | Value |
|------|--------|
| Upstream | **`github.com/arduino/serial-discovery`** |
| Pin | **`v1.5.2`** → **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** |
| Patch artifact (authoritative) | **`android_usb_serial/patches/serial-discovery-v1.5.2-android.patch`** (create in **A9**) |

**Note:** `codeblocks-macos/.agent-tools/serial-discovery-src/` is **not** the v1.5.2 pin — use tagged source for edits.

### Planned source changes (minimal)

1. **`sync/sync_linux.go`** — add **`//go:build linux && !android`** (after license header).
2. **`sync/sync_android.go`** — **`//go:build android`**, export **`Start(ctx, eventCB, errorCB) error`**.
3. **`sync/sync.go`** — **unchanged** (reuse **`processUpdates`**, **`toDiscoveryPort`**, **`portListHas`**).

Full design: [archive G3-D](#g3-d--design-sign-off-closed-2026-12-31) and [Gate G3](#gate-g3-android-serial-discovery-compatibility).

### Android `sync_android` behavior

- Reuse upstream **pluggable-discovery protocol handler** (**START_SYNC** / **STOP** semantics); **no** new protocol.
- Unix stream client → **`$HOME/.android_usb_serial/run/manager.sock`** (override **`ANDROID_USB_SERIAL_RUN_DIR`**); **IPC v1** client role, NDJSON.
- **Initial** **`LIST_PORTS`**: **`provision: true`** + stable **`provision_batch`** (UUID) per sync session.
- **Poll** (~**3 s**): **`LIST_PORTS`** **`provision: false`**; honor **`ctx`** cancel on **STOP**.
- Map **`pty_path`** → discovery **`Address`** / **`AddressLabel`**; **`vid`/`pid`** properties (**`0x…`** strings per IPC).
- Emit **`add`/`remove`** via shared **`processUpdates`**; handle manager disconnect/restart without event storms.
- **Do not** block on USB authorization; **do not** enumerate **`/dev`** or **`/dev/pts/*`** globally.

### Out of scope (A9)

Arduino CLI; IPC v1 schema; manager; USB→PTY bridge; SerialUSBManager; Termux:API.

### G3-R (closes in A9/A10) — **PARTIAL**

| Criterion | Status |
|-----------|--------|
| **`sync_android.go`** compiles **`GOOS=android`** | **NATIVE-BUILD-VERIFIED** (Termux **arm64**, **A9**) |
| Mock IPC client / events | **MOCK-TESTED** (**A9**) |
| Desktop **`GOOS=linux`** build after tag change | **NOT TESTED** |
| **`arduino-cli board list`** / real manager / CPX | **RUNTIME-VERIFIED** (**A10**, 2026-12-31) |

### A10 handoff

- Apply patch or deploy from `~/experiments/a9-serial-discovery-20261231/` after **A8-H** layout.
- Install to builtin slot per archive; run 20-item checklist + **linux** regression.
- **G3-R** closes fully only after desktop **linux** regression (still **NOT TESTED**).

---

## A8-H — Termux consolidation (implementation 2026-12-31)

**Authoritative plan:** [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md) (plan text unchanged). **Sister-repo scripts:** `android_usb_serial/config/`.

### H2 installation decisions (resolved 2026-12-31)

| §16 topic | Decision |
|----------|----------|
| Executable prefix | **`~/.local/bin`** (+ **`~/.local/lib/android_usb_serial`**, **`~/.local/lib/serialusb`**) |
| Go module cache | **`~/go`** retained (no move) |
| `inventory.yaml` | **Keep both** `$HOME/inventory.yaml` and `~/packages/inventory.yaml`; **no merge** |
| Termux-serial-tty | **KEEP** `~/git/Termux-serial-tty`; production bridge from **`~/git/android_usb_serial/bridge`** |
| A4-T receiver | **Canonical copy** `~/.local/lib/serialusb/serialusb-receiver`; **APK still uses** `~/experiments/serialusb-a4t/serialusb-receiver` until coordinated APK update |
| Manager autostart | **Manual** — no Termux service in A8-H |
| Platform cores | Under **`~/packages/`** per Arduino **`PackagesDir()`** (unchanged) |

### H3 results (tablet)

| Item | Result |
|------|--------|
| Canonical source | **`~/git/android_usb_serial`** full repo (rsync from host + `.git`) |
| Config | **`~/.config/arduino-cli/arduino-cli.yaml`** — `directories.data: /data/data/com.termux/files/home` |
| Env | **`~/.config/android_usb_serial/env.sh`** |
| Production bins | **`~/.local/bin`**: `android_usb_serial_manager`, `ptyserial`, `ptyserial-launch.sh`, `serialusb-list`, `arduino-cli` |
| Manager runtime | **`~/.android_usb_serial/run`** + **`state`** — **PING OK** (H3 smoke) |
| **`make test`** (manager) | **PASS** from **`~/git/android_usb_serial/manager`** (`TMPDIR=$PREFIX/tmp`) |
| Host **`make test`** | **PASS** after shared fixture changes |
| Builtin-tool gate | **PARTIAL** — `config dump` from **`/tmp`** shows correct **data** root; five M1 binaries **on disk**; `arduino-cli version` requires **`--config-file`** from **`$HOME`** (inventory write); full CLI recognition w/o download **→ H5/A10** (`board list` deferred) |
| Patched discovery | **Not** installed to **`~/packages/builtin/tools/`** (A10) |
| Experiment baselines | **Untouched** (`a7`, `a8`, `g1r`, `a9`, `serialusb-a4t`, M1 trees) |

**Install idempotency:** `bash ~/git/android_usb_serial/config/a8h-h3-tablet.sh`

### Test organization (H3)

- **`tests/fixtures/usb_enumeration/`** — canonical five JSON files (manager + Gradle consume; legacy duplicate trees retained)
- **`tests/integration/tablet/`** — A7/A8/G1-R interactive scripts (defaults → **`~/.local/bin/serialusb-list`**)
- **`manager/scripts/`** — same scripts retained (dual path until **H4-B**)

### H4-A

Additive **`~/experiments/ARCHIVE/`** tarballs of baseline experiment trees + config snapshots + A9 patch copy — script **`config/a8h-h4a-archive-tablet.sh`**.

### H5 — regression status {#h5--regression-status}

| Area | Result |
|------|--------|
| Termux / PATH | **`~/.local/bin`** install verified |
| Manager suite | **PASS** (tablet) |
| Arduino CLI config | **PASS** arbitrary cwd **`config dump`** |
| **A8 interactive** (CPX + USB grant) | **USER-VERIFIED PASS** (2026-12-31) — see below |
| **A8 coordinated** (SSH plug cycles) | **USER-VERIFIED PASS** (2026-12-31) — see below |
| **A4-T** (`serialusb-list`) | **USER-VERIFIED PASS** (2026-12-31) — see below |
| **A7** interactive | **Optional** — provision-only smoke; script paths need same fix as A8 pre-**H4-B** |

**A4-T `serialusb-list` (tablet, 2026-12-31, production path):**

```bash
source ~/.config/android_usb_serial/env.sh
~/.local/bin/serialusb-list
```

| Check | Outcome |
|-------|---------|
| Preconditions | **`~/.local/bin/serialusb-list`** + **`~/experiments/serialusb-a4t/serialusb-receiver`** executable; **`termux-usb -l`** → **`/dev/bus/usb/001/002`** |
| CPX connected | **`usb_enumeration` v1** on stdout — **vendor_id 9114**, **product_id 32792** (`0x239A`/`0x8018`); CDC comm **0x02/0x02**, data **0x0A**, bulk endpoints (matches [archive A4-T](#a4-t-metadata-transport)) |
| Unplug (empty bus) | **`{"schema_version":1,"devices":[]}`**; **`exit=0`** |
| Replug stability | Two consecutive calls → **`1 /dev/bus/usb/001/002`** each |
| APK receiver | Still **`~/experiments/serialusb-a4t/serialusb-receiver`** (H3 copy under **`~/.local/lib/serialusb/`** is not used by APK until coordinated update) |

**A8 interactive bridge test (tablet, 2026-12-31T12:12:15Z):**

```bash
source ~/.config/android_usb_serial/env.sh
bash ~/git/android_usb_serial/tests/integration/tablet/a8-interactive-bridge-test.sh
```

| Check | Outcome |
|-------|---------|
| Production paths | Manager **`~/.local/bin/android_usb_serial_manager`**; run/state **`~/.android_usb_serial/{run,state}`**; ptyserial **`~/.local/bin/ptyserial`** |
| Manager lifecycle | Started by script (pid **8645**); **PING** OK; clean shutdown at end |
| Stage 1 CPX | **`/dev/bus/usb/001/002`** — **vid `0x239A`**, **pid `0x8018`** → **`candidate`** |
| **`LIST_PORTS` `provision=false`** | **`ports: []`** (pre-provision) |
| Single **`provision=true`** | Batch **`interactive-20261231T121215Z-8629`**; pending **`bridge_starting`** → **`pty_active`** **`/dev/pts/2`** |
| Registry | **`registration_id`** **`779d31dc-1f54-4853-9365-ec4a9f4c8004`**; **`bridge_pid`** **8867**; **`LIST_PORTS`** lists active port |
| Script verdict | **`=== A8 SUCCESS (pending USER-VERIFIED) ===`** — consolidation layout + IPC path fix validated under production **`env.sh`** |
| Log | **`~/experiments/a8-manager-20261231/a8-interactive-20261231T121215Z.log`** |

**Pre-requisite fix (same day):** integration script no longer uses **`tests/integration/bin/`** — defaults align with H3 (**`MANAGER_BIN`**, **`ptyserial-launch.sh`**, canonical run dir unless **`A8_EXPERIMENT_DIR`** set).

**A8 coordinated multi-cycle test (tablet + SSH, 2026-12-31, ~128s end-to-end):**

Script: **`android_usb_serial/tests/integration/tablet/a8-coordinated-plug-test.sh`** (countdown before each cable action; default **2** plug rounds = **empty → plug → unplug → plug → unplug**). Host driver: **`ssh android-tablet 'bash ~/git/android_usb_serial/tests/integration/tablet/a8-coordinated-plug-test.sh'`**.

```bash
source ~/.config/android_usb_serial/env.sh
bash ~/git/android_usb_serial/tests/integration/tablet/a8-coordinated-plug-test.sh
```

| Check | Outcome |
|-------|---------|
| **PHASE 0** | Start **unplugged** — **`STAY UNPLUGGED`** countdown → **`termux-usb []`** + **GET_STATUS** **`devices:[]`** |
| **Round 1** | **PLUG** → **candidate** → **`provision=true`** → **`pty_active`** **`/dev/pts/2`** (**`registration_id`** **`d634d796-2605-4e48-a11c-4085b77eef69`**, poll **1**) → **UNPLUG** → empty bus |
| **Round 2** | **Replug** → **candidate** → **`pty_active`** **`/dev/pts/2`** (**`65d760ca-9060-4b8f-bbad-ccc76d9aaa55`**, poll **1**) → final **UNPLUG** → empty bus |
| Verdict | **`=== FULL SUCCESS ===`** — manager clean shutdown; validates stale recovery + replug reprovision under production **`~/.local/bin`** layout |
| UX | **15s** countdowns for plug/unplug; **PHASE 0** confirms empty (no false “unplug” at start) |

**Optional A7 (isolated run dir; pre-start production manager — see maintainer notes):**

```bash
# bash ~/git/android_usb_serial/tests/integration/tablet/a7-interactive-provision-test.sh
```

### H4-B

**NOT EXECUTED.** Proposed manifest: `android_usb_serial/config/a8h-h4b-cleanup-manifest.md` — requires **H5** hardware sign-off (**A4-T** + **A8** interactive + **A8 coordinated** **DONE**; **A7** optional) + **explicit user approval**.

---

## A10 — Install and CLI validation

**Status:** **IMPLEMENTED** (2026-12-31). **G3-R:** **PARTIAL** (Android **RUNTIME-VERIFIED**; desktop **linux** **NOT TESTED**).

**Prerequisite:** **A9** build + **A8-H** production layout — satisfied.

### Installation record

| Item | Value |
|------|--------|
| Install path | **`$HOME/packages/builtin/tools/serial-discovery/1.5.2/serial-discovery`** |
| Pre-A10 binary (M1 ARM64) SHA-256 | **`e2892aa0e114f4a35ad3566b6be5d1ba0cb72c29656927eeef061cc9d5f0a682`** |
| Rollback copy | **`…/serial-discovery.m1-pre-a10.bak`** (same SHA as pre-install; `cmp` verified) |
| Installed A9 binary SHA-256 | **`1596d83744aa589f62aedf47585b18dc81ab73701bfc615831953f5058b831c8`** (matches A9 record) |
| Source artifact | **`~/experiments/a9-serial-discovery-20261231/serial-discovery/serial-discovery-a9`** |
| Other builtin tools | **Unchanged** (spot-check **serial-monitor**, **mdns-discovery** SHA unchanged) |

### Arduino CLI configuration

| Item | Value |
|------|--------|
| Config | **`~/.config/arduino-cli/arduino-cli.yaml`** |
| **`directories.data`** | Absolute **`/data/data/com.termux/files/home`** (= **`$HOME`**) |
| Invocation | **`arduino-cli board list --config-file ~/.config/arduino-cli/arduino-cli.yaml`** from **`/tmp`** (cwd-independent) |
| Pre-A10 symptom | **`open /dev: permission denied`** on **`START_SYNC`** (unpatched M1 **serial-discovery**) |
| Post-A10 empty bus | **`{"detected_ports":[]}`**, exit **0**, **no** `/dev` error, **no** download attempts observed |

### H3 builtin-tool gate (runtime, 2026-12-31)

| # | Criterion | A10 result |
|---|-----------|------------|
| 1 | **`config dump`** → **`directories.data`** = absolute **`$HOME`** | **PASS** (from **`/tmp`**) |
| 2–4 | Recognize five builtins; correct paths; no spurious download | **PASS** (inferred — **`board list`** launches patched **serial-discovery** without install/download errors) |
| 5 | Cwd-independent | **PASS** (**`/tmp`**) |
| 6–8 | Exec path / no **`~/git`** dep / manifest docs | **PARTIAL** — not exhaustively re-probed (e.g. rename **`~/git/arduino-cli`**); A11 inherits §12 H3 |

### Manager (A10 session)

| Item | Value |
|------|--------|
| Production socket | **`~/.android_usb_serial/run/manager.sock`** |
| Start policy | Started only when socket absent (**pid 6679**); **PING** / **GET_STATUS** OK |
| Note | Stale **G1-R** experiment manager (**pid 24150**) had **no** production socket — left running per manual policy; production manager coexisted |

### Runtime validation

**Empty bus (CPX unplugged):**

- **`termux-usb -l`** → **`[]`**
- **`GET_STATUS`** → **`devices:[]`**
- **`board list --format json`** → **`detected_ports: []`**

**CPX interactive** — script **`tests/integration/tablet/a10-cpx-discovery-test.sh`** (SSH-driven, 2026-12-31T15:14Z):

| Check | Outcome |
|-------|---------|
| Stage 1 / metadata | **`serialusb-list`** / manager: **0x239A** / **0x8018** |
| **`provision=true`** via discovery poll | USB Allow (user); **`pty_active`** without duplicate bridge on poll **2** |
| **PTY** | **`/dev/pts/1`** (not hardcoded — session-specific) |
| **LIST_PORTS** | Active port with matching **`registration_id`** |
| **Board list JSON** | **`detected_ports[].port.address`** = **`/dev/pts/1`**; **`protocol`** **`serial`**; **`properties.vid`/`pid`** **`0x239A`** / **`0x8018`** |
| **Unplug** | Removal poll **1**: **`detected_ports: []`** — **=== A10 CPX DISCOVERY SUCCESS ===** (~50s) |

### Board identity (archive A vs B)

| ID | Result |
|----|--------|
| **A — port discovery** | **PASS** — PTY + **serial** + **vid/pid** properties |
| **B — board identification** | **NOT SATISFIED** — **`arduino-cli core list`** → **no platforms installed**; **`board list`** still reported **`matching_boards`** with FQBN **`arduino:samd:adafruit_circuitplayground_m0`** (index heuristic, not **`adafruit:samd:…`** with installed SAMD core). **Do not** claim **B** for wizard upload path; **Uno fallback** policy unchanged for **A11**. |

### G3-R matrix (A10)

| Criterion | Status |
|-----------|--------|
| **`sync_android.go`** compiles **`GOOS=android`** | **PASS** (**A9**, unchanged) |
| Mock IPC **LIST_PORTS** / add-remove | **PASS** (**A9**) |
| Real manager IPC + **START_SYNC** | **PASS** (**A10**) |
| **`board list`** integration / no **`/dev`** enum | **PASS** (**A10**) |
| Add/remove on plug/unplug | **PASS** (**A10** JSON) |
| Desktop **linux** regression after tag change | **NOT TESTED** (no Linux VM/host per task) |

### 20-item checklist (proportional scope)

| # | Item | Evidence |
|---|------|----------|
| 1 | No USB | **A10** empty bus **PASS** |
| 2–7 | CPX permission → PTY | **A10** poll **2** (+ prior **H5** A8) |
| 4 | Permission on **`board list`** | **A10** observed |
| 8–9 | Deny / duplicate prompts | **Not re-tested** (prior **H5** + single-session **A10**) |
| 10 | No duplicate bridges | **A10** single **`pty_active`** |
| 11–12 | Disconnect / reconnect | **A10** remove **PASS**; full reconnect cycle covered by **H5 coordinated** |
| 13–16 | Concurrent clients / Hello / ping | **Out of A10 scope** (archive + **G1-R**) |
| 17 | No unrelated PTYs | **A10** only **`/dev/pts/1`** when active |
| 18 | Desktop regression | **NOT TESTED** |
| 19 | Refresh after async grant | **A10** poll **2** (grant during discovery) |
| 20 | **A** vs **B** separate | **A** **PASS**; **B** **blocked** (no SAMD core) |

### Rollback

Restore: **`cp -a …/serial-discovery.m1-pre-a10.bak …/serial-discovery`**; verify SHA **`e2892aa0…`**.

### A11 handoff

- Patched **serial-discovery** path and rollback **`.bak`** documented above.
- **`a10-cpx-discovery-test.sh`** for maintainer re-check (not wizard default install).
- Install **`adafruit:samd`** (or pin in manifest) before claiming **B** / upload UX.
- **G3-R** remains **PARTIAL** until **linux** regression is run somewhere.
- **H4-B** not executed.

**Corrective changes:** None required (install-only + test script).

---

## Document control (archive)

- **Archived from active plan:** 2026-12-30 — through milestone **A4**; **A4-T–A8** and closed gates appended 2026-12-31 from former active plan body.
- **Reorganized:** 2026-12-31 — [versioning_plan_v5_0A.md](versioning_plan_v5_0A.md) reset to forward plan (**A9** → **A8-H** → **A10** → **A11**); implementation records in [A4-T–A8](#implementation-and-validation-record-a4-t-through-a8) and [A9–A10](#implementation-and-validation-record-a9-a10).
- **Reorganized:** 2026-12-31 — **A9**, **A8-H** implementation, and **A10** moved lossless from active plan to this archive; active plan reset to **A11** only.
- **Active plan:** Forward implementation **A11**; **A8-H** planning text in [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md); runtime stack in [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).

