# Android Arduino Wizard v5.0A (active plan)

Forward implementation plan from **A11** onward. **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md).

**Goal:** Code::Blocks wizard **provisions** the validated Android Arduino runtime (manager, bridge, patched discovery, builtins, APK path) idempotently — see [A8-H §15 installation contract](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative).

**Authoritative history (A1–A10):** [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md) — baseline through **A8**, gates **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D**; **A9** discovery patch; **A8-H** implementation (**H3/H4-A/H5**); **A10** install + CLI validation.

**Authoritative runtime (current system):** [reports/android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).

**Termux consolidation (plan text):** [versioning_plan_v5_0A_A8H_cleanup.md](versioning_plan_v5_0A_A8H_cleanup.md) — **H4-B** cleanup **not executed** (needs explicit approval).

**Repos:** `codeblocks-macos` (this plan), `android_usb_serial` (manager, bridge, patches). Sister-repo edits allowed; no commits unless requested.

---

## Status (2026-12-31)

| Item | State |
|------|--------|
| **A1–A10** | **COMPLETED** — [archive](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a9-a10) ([A4–A8](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a4-t-through-a8)) |
| **G1-D**, **G1-R**, **G2-A**, **G2-B**, **G3-D** | **CLOSED** — [archive](versioning_plan_v5_0A_done.md) |
| **G3-R** | **PARTIAL** — Android runtime **PASS** (**A10**); desktop **linux** regression **NOT TESTED** |
| **A8-H** | **H3/H4-A/H5 done**; **H4-B** **NOT EXECUTED** |
| **A11** | **PENDING** — only forward milestone |

---

## Gates (forward)

| Gate | Blocks | Status |
|------|--------|--------|
| **G3-R** (desktop **linux** `serial-discovery`) | Claiming full regression closure | **OPEN** — no host; Android **PASS** in [A10 record](versioning_plan_v5_0A_done.md#a10--install-and-cli-validation) |
| **adafruit:samd** / board identity **B** | Wizard upload/monitor FQBN UX | **OPEN** — no platform on reference tablet ([A10](versioning_plan_v5_0A_done.md#a10--install-and-cli-validation)) |
| **A8-H H4-B** | Experiment tree cleanup | **OPEN** — not executed; [manifest](versioning_plan_v5_0A_A8H_cleanup.md) |

Closed gates and **A9/A10** matrices — [archive](versioning_plan_v5_0A_done.md).

---

## Execution order

**Do not renumber** historical milestones. Forward work:

```text
A11  (wizard provisioning)
```

| Milestone | Focus | Prerequisite | Status |
|-----------|--------|--------------|--------|
| **A11** | Code::Blocks wizard provisioning ([A8-H §15](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative)) | **A10** + runtime reference | **PENDING** |

---

## Completed work (summary through A10)

| Milestone | Outcome | Archive |
|-----------|---------|---------|
| **A4-T**–**A8** | Manager, IPC, provision, bridge registry | [A4-T–A8](versioning_plan_v5_0A_done.md#implementation-and-validation-record-a4-t-through-a8) |
| **A9** | Patched **serial-discovery**; Termux build; mock IPC **PASS** | [A9](versioning_plan_v5_0A_done.md#a9--android-serial-discovery-adapter-implementation) |
| **A8-H** | **`~/.local/bin`** layout, H3 install script, H5 regression **PASS** | [A8-H](versioning_plan_v5_0A_done.md#a8-h--termux-consolidation-implementation-2026-12-31) |
| **A10** | Patched discovery in builtin slot; **`board list`** CPX **PASS**; identity **A** **PASS** / **B** blocked | [A10](versioning_plan_v5_0A_done.md#a10--install-and-cli-validation) |

Full transcripts, SHA-256, test logs, and rollback steps are **only** in the archive (lossless).

---

## A11 — Code::Blocks wizard provisioning

Implement [A8-H installation contract](versioning_plan_v5_0A_A8H_cleanup.md#15-a11-installation-contract-normative): pinned **`android_usb_serial`** revision, manager autostart policy, patched discovery install (with **`.m1-pre-a10.bak`** rollback), **`directories.data`** / **`--config-file`**, five native builtins + patches per [runtime reference Appendix A–B](../reports/android_arduino_runtime_reference.md), idempotent provisioning, safe upgrade/rollback, no default dependency on experiment trees.

Align with [runtime reference §13 A11 contract](../reports/android_arduino_runtime_reference.md#13-a11-wizard-implementation-contract-extract): **termux-usb** FD path, async **RUN_COMMAND** metadata transport, APK receiver path migration.

Wizard **Uno fallback** when board identity **B** fails but discovery **A** passes — preserve existing UX policy ([archive](versioning_plan_v5_0A_done.md#board-identity-and-matching-separate-acceptance)).

**Out of scope for A11 unless explicitly added:** **adafruit:samd** install, sketch compile/upload acceptance, **H4-B** cleanup, **G3-R** Linux regression host.

---

## Critical dependencies

| Dependency | Status |
|------------|--------|
| **Manager + IPC v1 (A8)** | **DONE** — [archive](versioning_plan_v5_0A_done.md) |
| **Patched serial-discovery (A9/A10)** | **DONE** — rollback **`.bak`** on tablet |
| **G3-R** | **PARTIAL** — Android **PASS**; **linux** **NOT TESTED** |
| **M2 / M4 (v5.0)** | **Satisfied on tablet** for discovery/init — [v5.0 status](versioning_plan_v5_0.md#document-authority-and-status-2026-12-31) |
| **adafruit:samd** (CPX FQBN **B**) | **BLOCKED** — install is separate from A11 default unless scoped |

---

## Open uncertainties

- **G3-R** desktop **linux** regression after **`sync_linux.go`** tag narrowing — **NOT TESTED**.
- **A4-T** APK hardcoded **`~/experiments/serialusb-a4t/serialusb-receiver`** vs **`~/.local/lib/serialusb/`** — migration in A11.
- **Serial-monitor** / **M3** — monitor **invoked**; **PTY I/O NOT TESTED** (FQBN/platform blocker) — runtime reference §11.

**Resolved (do not reopen without new evidence):** Termux **`-r -e`** chain; **`usb_enumeration` v1**; RUN_COMMAND async file response; M1 builtin natives; **A10** empty bus + CPX **`board list`**.

---

## Document control

- **Role:** Forward plan **A11** only; **A1–A10** authoritative in [versioning_plan_v5_0A_done.md](versioning_plan_v5_0A_done.md).
- **Reorganized:** 2026-12-31 — **A9**, **A8-H** implementation, and **A10** moved lossless to archive; this file slimmed to **A11** + gates.
- **Companion:** [versioning_plan_v5_0.md](versioning_plan_v5_0.md), [android_arduino_runtime_reference.md](../reports/android_arduino_runtime_reference.md).
- **Prior revisions (A9–A10 era):** [archive document control](versioning_plan_v5_0A_done.md#document-control-archive).