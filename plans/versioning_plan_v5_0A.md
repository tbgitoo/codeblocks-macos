# Android Arduino Wizard v5.0A (active plan)

Forward implementation plan from **A9** onward. **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md).

**Goal:** Arduino CLI discovers **bridge-owned PTYs** on Termux/Android without `/dev` enumeration, preserving USB→PTY bridge, unchanged CLI, and pluggable-discovery protocol. **`board list` may trigger USB permission** by design (active provisioning).

**Authoritative history (A1–A8, closed gates):** [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) — baseline, **A2 IPC v1**, **G1/G2/G3** investigation, milestones **A4-T–A8**, **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D**.

**Termux consolidation (plan only until executed):** [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (manager, bridge, future discovery patch). Reference: `Termux-serial-tty`. Sister-repo policy: edits allowed; no commits unless requested.

---

## Status (2026-12-31)

| Item | State |
|------|--------|
| **A1–A8** | **COMPLETED** — [archive](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a4-t-through-a8) |
| **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D** | **CLOSED** — [archive](versioning_plan_v5_0A_done.md) |
| **G3-R** | **OPEN** — closes during **A9/A10** |
| **A8-H** | **PLANNING COMPLETE**; **implementation NOT STARTED** (after **A9**) |
| **A9** | **IMPLEMENTED** — native Termux build + mock IPC **PASS**; **G3-R** partial |
| **A10**, **A11** | **PENDING** |

---

## Gates (forward)

| Gate | Blocks | Status |
|------|--------|--------|
| **G3-R** | **A10** discovery acceptance | **OPEN** — Android build + desktop **linux** regression + protocol/runtime tests |
| **A8-H H3** (builtin-tool layout) | **A10** production install confidence | **OPEN** until post-**A9** runtime — [investigation](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md) |

Closed gates (**G1-D**, **G1-R**, **G2-B**, **G3-D**) — full matrices in [archive](versioning_plan_v5_0A_done.md).

---

## Execution order (milestones)

**Do not renumber.** Intended sequence:

```text
A9  →  A8-H  →  A10  →  A11
```

| Milestone | Focus | Prerequisite | Status |
|-----------|--------|--------------|--------|
| **A9** | Android **`serial-discovery@1.5.2`** patch (`sync_android.go`) | **G3-D** closed; manager **A8** IPC | **IMPLEMENTED** (2026-12-31) |
| **A8-H** | Execute Termux consolidation (**H1→…→H4-B**) | **A9** implementation **complete** | **NOT STARTED** |
| **A10** | Install patched discovery; CLI validation; **G3-R** closure | **A8-H** + **A9** artifacts | **PENDING** |
| **A11** | Code::Blocks wizard provisioning ([A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative)) | **A10** | **PENDING** |

**A8-H implementation must not begin before A9 is completed.** Migration steps remain authoritative only in [A8-H doc](versioning_plan_v5_0A_A8H_cleanup.md) (inventory, **H1–H5**, rollback) — not duplicated here.

---

## Completed work (summary through A8)

| Area | Outcome | Archive pointer |
|------|---------|-----------------|
| **A4-T** / **G2-B** | RUN_COMMAND **`serialusb-list`**, CPX **usb_enumeration v1**, transport matrix | [A4-T](versioning_plan_v5_0A_done.md#a4-t-metadata-transport) |
| **A5** | CDC-ACM classifier + fixtures | [A5](versioning_plan_v5_0A_done.md#a5-cdc-acm-classifier) |
| **A6** | Singleton, IPC v1, Stage 1 refresh | [A6-A/B/C](versioning_plan_v5_0A_done.md#a6-a-manager-singleton-startup-shutdown-stale-recovery) |
| **A7** | Async provision; **`-r -e`** fix; interactive CPX | [A7](versioning_plan_v5_0A_done.md#a7-async-stage-2-provisioning-termux-usb-launch) |
| **A8** | Bridge registry, **PTY active** **LIST_PORTS** | [A8](versioning_plan_v5_0A_done.md#a8--bridge-registration-pty-lifecycle-unplug--stale--restart-implementation) |
| **G1-R** | Criteria **4–8** closed | [G1-R](versioning_plan_v5_0A_done.md#g1-r--runtime-lifecycle-validation-closed-2026-12-31) |
| **G3-D** | serial-discovery Android adapter design | [G3-D](versioning_plan_v5_0A_done.md#g3-d--design-sign-off-closed-2026-12-31) |

IPC / state machine: [A2 IPC v1](versioning_plan_v5_0A_done.md#ipc-design-a2-contract-v1). Bridge: **`android_usb_serial/bridge`** @ zombie-fix **`4ac2f671…`**.

---

## A9 — Android serial-discovery adapter (implementation)

**Status:** **IMPLEMENTED** (2026-12-31). **G3-R:** partial (**NATIVE-BUILD-VERIFIED**, **MOCK-TESTED**); **RUNTIME-VERIFIED** deferred to **A10**.

### Implementation record

| Item | Value |
|------|--------|
| Upstream pin | **`fcbd39ac7c612a1dd8a9a300d0534324315e5908`** (`v1.5.2`) |
| Dev tree (Mac) | `~/git/serial-discovery` @ pin (detached HEAD) |
| Tablet experiment | `~/experiments/a9-serial-discovery-20261231/serial-discovery` (copy of M1 pin + patch; **M1 tree untouched**) |
| Files changed | `sync/sync_linux.go` (`//go:build linux && !android`); **new** `sync/sync_android.go`, `sync/manager_ipc_android.go`, `sync/sync_android_test.go` |
| Patch | `android_usb_serial/patches/serial-discovery-v1.5.2-android.patch` + [README](android_usb_serial/patches/README-serial-discovery-v1.5.2-android.md) |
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

Full design: [archive G3-D](versioning_plan_v5_0A_done.md#g3-d--design-sign-off-closed-2026-12-31) and [Gate G3](versioning_plan_v5_0A_done.md#gate-g3-android-serial-discovery-compatibility).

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

### G3-R (closes in A9/A10) — **OPEN**

| Criterion | A9 status |
|-----------|-------------|
| **`sync_android.go`** compiles **`GOOS=android`** | **NATIVE-BUILD-VERIFIED** (Termux **arm64**) |
| Mock IPC client / events | **MOCK-TESTED** (`TestAndroidMockManagerIPC` **PASS**) |
| Desktop **`GOOS=linux`** build after tag change | **NOT TESTED** |
| **`arduino-cli board list`** / real manager / CPX | **RUNTIME-VERIFIED** → **A10** |

### A10 handoff

- Apply patch or deploy from `~/experiments/a9-serial-discovery-20261231/` after **A8-H** layout.
- Install to builtin slot per archive; run 20-item checklist + **linux** regression.
- Close **G3-R** only after **A10** acceptance.

---

## A8-H — Termux consolidation (implementation reference)

| Field | Value |
|-------|--------|
| **Planning** | **COMPLETE** — [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md) |
| **Implementation** | **PENDING** — **after A9**, **before A10** |
| **Sequence** | **H1 → H2 → H3 → H4-A → H5 → H4-B** (authoritative in A8-H doc only) |

**Fixed decisions (do not reopen):** Git source under **`~/git/`**; Arduino **`directories.data`** = target **`$HOME`** (packages under **`~/packages/`**); production binaries outside **`~/experiments/`**; deterministic **`~/.android_usb_serial/run`** + **`state/`**; **H4-B** cleanup only after **H5** and user approval.

**A11 contract:** normative layout in [A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative) — implemented in **A11**, not during **A8-H** paperwork.

---

## A10 — Install and CLI validation

**Prerequisite:** **A9** build + **A8-H** production layout (no experiment-path **`serial-discovery`**).

**Objectives:**

- Install patched **`serial-discovery@1.5.2`** to **`$HOME/packages/builtin/tools/serial-discovery/1.5.2/`** (rollback **`.bak`**).
- **`arduino-cli board list`** — no `/dev` permission error; **PTY** addresses; **vid/pid** on port properties.
- Async USB grant → later **`add`** event; unplug → **`remove`**.
- Desktop **Linux** **`serial-discovery`** regression (tag narrowing only).
- Close **G3-R**.

**Checklist:** 20 items — [archive testing checklist](versioning_plan_v5_0A_done.md#testing-checklist-plan-only--do-not-run-in-v50a). Board identity **A** vs **B**: [archive](versioning_plan_v5_0A_done.md#board-identity-and-matching-separate-acceptance).

---

## A11 — Code::Blocks wizard provisioning

Implement [A8-H installation contract](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative): pinned **`android_usb_serial`** revision, manager autostart, patched discovery install, **`directories.data`** / **`--config-file`**, idempotent provisioning, safe upgrade/rollback, no dependency on experiment trees.

Wizard **Uno fallback** when board identity **B** fails but discovery **A** passes — preserve existing UX policy ([archive](versioning_plan_v5_0A_done.md#board-identity-and-matching-separate-acceptance)).

---

## Critical dependencies

| Dependency | Status |
|------------|--------|
| **Manager + IPC v1 (A8)** | Implemented — [archive](versioning_plan_v5_0A_done.md) |
| **G3-D** | **CLOSED** |
| **G3-R** | **OPEN** |
| **M1 serial-discovery slot** | Installed; replace at **A10** |
| **adafruit:samd** (CPX FQBN **B**) | **TO VERIFY** at **A10** |

---

## Open uncertainties

- **G3-R** compile/link and **`go.bug.st/serial`** dead code on android (**A9/A10**).
- **A8-H H3** builtin-tool path vs cwd-relative **`inventory.yaml`** ([A8-H](versioning_plan_v5_0A_A8H_cleanup.md)).
- **A4-T** residual: transport error tablet matrix item **9** not exhaustive (host tests cover policy).

**Resolved (do not reopen without new evidence):** Termux **`-r -e`** chain; **`usb_enumeration` v1**; RUN_COMMAND path; **`waitpid(bridge_pid)`** not primary supervision.

---

## Document control

- **Role:** Forward plan **from A9**; completed **A1–A8** authoritative in [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md).
- **Active doc split:** 2026-12-30 — archive through **A4**; active from **A4-T** (historical).
- **Reorganized:** 2026-12-31 — **A4-T–A8** + closed gates moved to archive; active reset to **A9 → A8-H → A10 → A11**; **A8-H** implementation scheduled **after A9**.
- **Revised:** 2026-12-31 — **A9 IMPLEMENTED** — Android **`sync_android`** + patch; Termux native build + mock IPC **PASS**; **G3-R** partial.
- **Prior revisions (2026-12-30 – 2026-12-31):** See [archive document control](versioning_plan_v5_0A_done.md#document-control-archive) and former active revision list through **G3-D** closure.
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md)
- **References:** [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md), [arduino CLI discovery investigation](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md)