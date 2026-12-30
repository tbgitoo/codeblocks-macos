# Android Arduino Wizard v5.0A (active plan)

Companion to [versioning_plan_v5_0.md](versioning_plan_v5_0.md). **Goal:** Arduino CLI discovers **bridge-owned PTYs** on Termux/Android without `/dev` enumeration, preserving USB→PTY bridge, unchanged CLI, and pluggable-discovery protocol. **`board list` may trigger USB permission** by design (active provisioning).

**Archive:** Completed work through **A4** (**G2-A** closed) — full text in [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) (baseline, Stages 1–3 model, **G2**/SerialUSBManager, **G1**/G3 investigation, **A2 IPC v1** design, milestones **A1–A4**).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (SerialUSBManager, future manager/bridge/patch). Reference: `Termux-serial-tty`. Sister-repo policy: edits allowed; no commits unless requested.

---

## Status (2026-12-30)

| Item | State |
|------|--------|
| **A1–A4** | **COMPLETED** — see [archive](versioning_plan_v5_0A_done.md) |
| **A4-T** | **NEXT** — RUN_COMMAND feasibility verified; **production not implemented** |
| **G2-A** | **CLOSED** |
| **G2-B** | **OPEN** until **`serialusb-list`** returns live **`usb_enumeration` v1** |
| **G1-D / G1-R** | Design partial (sign-off open) / runtime **OPEN** |
| **G3-D / G3-R** | Design partial (sign-off open) / build regression **OPEN** |

---

## Gates (summary)

| Gate | Blocks | Status |
|------|--------|--------|
| **G1-D** | **A6** start | **OPEN** — A1/A2 evidence; checklist in [archive G1](versioning_plan_v5_0A_done.md#gate-g1-termux-process-ownership-supervision) |
| **G1-R** | Lifecycle-complete **A7–A8** claims | **OPEN** — criteria 4–8 during **A6–A8** |
| **G2-B** | **A5** live runtime, **A6+** Stage 1 poll | **OPEN** — [A4-T](#a4-t-metadata-transport) |
| **G3-D** | **A9** start | **PARTIAL** — sign-off open; [archive G3](versioning_plan_v5_0A_done.md#gate-g3-android-serial-discovery-compatibility) |
| **G3-R** | **A10** discovery acceptance | **OPEN** — after **A9** build |

**Dependency fix:** **A6** after **G1-D** (not full G1). **A9** after **G3-D** + **A8** (not G3-R). **G3-R** closes in **A9/A10**.

---

## Milestone roadmap

| Milestone | Focus | Prerequisite / status |
|-----------|--------|------------------------|
| **A4-T** | **`serialusb-list`** + RUN_COMMAND transport | **NEXT**; **G2-B OPEN** |
| **A5** | CDC-ACM classifier | Fixtures anytime; live after **G2-B** |
| **A6** | Manager singleton + IPC | **G1-D**; **A5**; **A4-T** for live metadata |
| **A7** | Async authorization + bridge | **A6**; advances **G1-R** |
| **A8** | PTY registration, unplug, stale | **A7**; **G1-R** |
| **A9** | `serial-discovery` Android patch | **G3-D**; **A8** |
| **A10** | Install + CLI validation | **A9**; **G3-R** |
| **A11** | Code::Blocks provisioning plan | **A10** |

IPC/state machine: authoritative in [archive A2 / IPC v1](versioning_plan_v5_0A_done.md#ipc-design-a2-contract-v1). Bridge: **`android_usb_serial/bridge`** @ zombie-fix **`4ac2f671…`**.

---

## A4-T: metadata transport

**Status:** Hello **`RUN_COMMAND`** round-trip **user-verified** (Lenovo TB336FU / Android 16; Termux uid **10258** ↔ SerialUSBManager **10325**). Payload `{"test":"hello"}`. **G2-B** still **OPEN**.

**Production command:** **`serialusb-list`** (not POC **`a4t-runcommand-probe`**). Stdout: **`usb_enumeration` `schema_version` 1** only. No `/dev`, USB permission, `openDevice()`, bridge, manager, or GUI.

**Flow:** UUID v4 `request_id` → broadcast → validate → **`UsbMetadataCollector`** → **`RUN_COMMAND`** (fixed path, JSON **STDIN**, id argv, background) → Termux receiver writes **`$HOME/.android_usb_serial/responses/`** (0700/0600, atomic, 256 KiB max) → wait ≤**10 s** → validate id + schema → stdout only metadata JSON → cleanup. No Activity; no persistent transport service; no cross-UID writes from Android.

**Errors (planned exit codes):** **0** success (devices or empty bus); **10** broadcast; **11** RUN_COMMAND perm/config; **12** Android enum; **13** receiver; **14** timeout; **15** malformed JSON; **16** bad schema_version; **17** oversized; **18** id mismatch. Stderr diagnostics only; no partial stdout JSON.

**Concurrency:** ≥2 simultaneous callers, independent ids/files. **Security:** **`RUN_COMMAND`** + **`allow-external-apps=true`**; one fixed receiver; descriptors untrusted.

**POC retained:** `A4tOrderedBroadcastProbeReceiver`, `A4tRunCommandDeliveryProbe`, `scripts/a4t-runcommand-probe`, `scripts/a4t-runcommand-receiver.sh`.

| Mechanism (TB336FU) | Result |
|---------------------|--------|
| ContentProvider | adb OK; Termux blocked (attribution) |
| Ordered broadcast results | No result extras API > 33 |
| Unix socket cross-UID | Permission denied |
| Binder / `app_process` | Not AMS-registered |
| TCP 127.0.0.1 | App connect timeout |
| **RUN_COMMAND** | **Verified** hello round-trip |

### G2-B acceptance (all required)

1. `serialusb-list` from ordinary Termux. 2. **usb_enumeration v1** on stdout. 3. CPX **0x239A:0x8018**. 4. Descriptors match [archive CPX table](versioning_plan_v5_0A_done.md#cpx-application-mode-descriptors-user-observed). 5. No USB permission dialog. 6. **MainActivity** may stay closed. 7. Unplug/replug updates snapshot. 8. Empty bus → valid empty JSON. 9. Transport errors → nonzero exit + stderr. 10. Two concurrent requests independent. 11. Termux:API still works. 12. No USB-to-PTY bridge regression.

Hello JSON alone does **not** close **G2-B**.

**Blocks:** **A5** manager runtime; **A6** live Stage 1 source.

---

## Downstream milestones (summary)

- **A5:** Classify CDC-ACM from **`usb_enumeration` v1** (fixtures from **G2-A**); no USB open.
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
| **A4-T / G2-B** | Feasibility **OK**; production **PENDING** |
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
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md)
- **References:** [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md)