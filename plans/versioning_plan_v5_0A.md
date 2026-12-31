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
| **G3-R** | **PARTIAL** — Android runtime **PASS** (**A10**); desktop **linux** regression **NOT TESTED** |
| **A8-H** | **H3/H4-A done**; **H5** A4-T + A8 + **coordinated lifecycle** **PASS** (**A7** optional) — [A8-H implementation](#a8-h--termux-consolidation-implementation-2026-12-31) |
| **A9** | **IMPLEMENTED** — native Termux build + mock IPC **PASS**; **G3-R** partial |
| **A10** | **IMPLEMENTED** — patched discovery installed; empty bus + CPX **PASS** (2026-12-31); **G3-R** partial (no Linux regression) |
| **A11** | **PENDING** |

---

## Gates (forward)

| Gate | Blocks | Status |
|------|--------|--------|
| **G3-R** | **A10** discovery acceptance | **PARTIAL** — Android build + runtime **PASS**; **linux** regression **NOT TESTED** (no host) |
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
| **A8-H** | Execute Termux consolidation (**H1→…→H4-B**) | **A9** complete | **IN PROGRESS** — H3 accepted; H5 A4-T + A8 + coordinated plug cycle **PASS** (2026-12-31); A7 optional |
| **A10** | Install patched discovery; CLI validation; **G3-R** closure | **A8-H** + **A9** artifacts | **IMPLEMENTED** (2026-12-31) — [A10 record](#a10--install-and-cli-validation) |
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
| CPX connected | **`usb_enumeration` v1** on stdout — **vendor_id 9114**, **product_id 32792** (`0x239A`/`0x8018`); CDC comm **0x02/0x02**, data **0x0A**, bulk endpoints (matches [archive A4-T](versioning_plan_v5_0A_done.md#a4-t-metadata-transport)) |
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

## A11 — Code::Blocks wizard provisioning

Implement [A8-H installation contract](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative): pinned **`android_usb_serial`** revision, manager autostart, patched discovery install, **`directories.data`** / **`--config-file`**, idempotent provisioning, safe upgrade/rollback, no dependency on experiment trees.

Wizard **Uno fallback** when board identity **B** fails but discovery **A** passes — preserve existing UX policy ([archive](versioning_plan_v5_0A_done.md#board-identity-and-matching-separate-acceptance)).

---

## Critical dependencies

| Dependency | Status |
|------------|--------|
| **Manager + IPC v1 (A8)** | Implemented — [archive](versioning_plan_v5_0A_done.md) |
| **G3-D** | **CLOSED** |
| **G3-R** | **PARTIAL** — Android runtime **PASS**; **linux** **NOT TESTED** |
| **M1 serial-discovery slot** | **Replaced** with A9 patch (**`.m1-pre-a10.bak`** rollback) |
| **adafruit:samd** (CPX FQBN **B**) | **BLOCKED** — no platform installed; index-only match observed |

---

## Open uncertainties

- **G3-R** desktop **linux** regression after **`sync_linux.go`** tag change — **NOT TESTED**.
- **A8-H H3** builtin-tool path vs cwd-relative **`inventory.yaml`** ([A8-H](versioning_plan_v5_0A_A8H_cleanup.md)).
- **A4-T** residual: transport error tablet matrix item **9** not exhaustive (host tests cover policy).

**Resolved (do not reopen without new evidence):** Termux **`-r -e`** chain; **`usb_enumeration` v1**; RUN_COMMAND path; **`waitpid(bridge_pid)`** not primary supervision.

---

## Document control

- **Role:** Forward plan **from A9**; completed **A1–A8** authoritative in [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md).
- **Active doc split:** 2026-12-30 — archive through **A4**; active from **A4-T** (historical).
- **Reorganized:** 2026-12-31 — **A4-T–A8** + closed gates moved to archive; active reset to **A9 → A8-H → A10 → A11**; **A8-H** implementation scheduled **after A9**.
- **Revised:** 2026-12-31 — **A9 IMPLEMENTED** — Android **`sync_android`** + patch; Termux native build + mock IPC **PASS**; **G3-R** partial.
- **Revised:** 2026-12-31 — **A8-H H3/H4-A** on tablet — canonical **`~/git/android_usb_serial`**, **`~/.local/bin`**, Arduino **`directories.data=$HOME`**; manager tests **PASS**; **H5** hardware pending; **H4-B** not executed.
- **Revised:** 2026-12-31 — **H5 A8 interactive** **USER-VERIFIED PASS** on tablet (CPX **8018**, production manager/ptyserial, **`provision=true`** → **PTY active**); A4-T/A7 still **USER** pending; **H4-B** not executed.
- **Revised:** 2026-12-31 — **H5 A4-T** **USER-VERIFIED PASS** — **`~/.local/bin/serialusb-list`**: CPX enumeration, unplug **devices:[]** **`exit=0`**, replug stable **`/dev/bus/usb/001/002`** ×2; **H4-B** still not executed (needs explicit approval).
- **Revised:** 2026-12-31 — **H5 A8 coordinated** **USER-VERIFIED PASS** — **`a8-coordinated-plug-test.sh`**: two full **plug → provision → unplug** cycles over SSH (**`/dev/pts/2`** each round); **FULL SUCCESS**; **H4-B** still not executed (needs explicit approval).
- **Revised:** 2026-12-31 — **A10 IMPLEMENTED** — patched **serial-discovery@1.5.2** installed to builtin slot; empty bus + CPX **`board list`** (**`/dev/pts/1`**, **0x239A:0x8018**); add/remove **PASS**; identity **A** **PASS** / **B** blocked (no SAMD core); **G3-R** partial (no Linux).
- **Prior revisions (2026-12-30 – 2026-12-31):** See [archive document control](versioning_plan_v5_0A_done.md#document-control-archive) and former active revision list through **G3-D** closure.
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md)
- **References:** [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md), [arduino CLI discovery investigation](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md)