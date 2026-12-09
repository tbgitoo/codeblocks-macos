# Code::Blocks v4.5 — Windows Program Console Debug

Release-mapping plan. Overview: [versioning_plan.md](versioning_plan.md).

## Release identity

The functionality developed under technical version **v2.0.2** is released under Code::Blocks version **v4.5** to preserve monotonic product versioning.

- **Technical development plan (authoritative):** [versioning_plan_v2_0_2.md](versioning_plan_v2_0_2.md)
- **This file:** release identity, acceptance summary, boundaries — **not** a second implementation plan.

The v2.0.2 plan retains architecture, M0–M7 milestones, GDB/ConPTY feasibility evidence, process ownership, lifecycle decisions, runtime acceptance detail, and known limitations. **Do not duplicate** that material here.

## Included functionality

- Windows **Program Console Debug** when `/console_output_mode` is Program Console.
- Console inferior **stdin/stdout** in the integrated Program Console pane.
- **Project** and **standalone** console debugging.
- Cold-start **Step Into**; breakpoints; stepping; **Continue**.
- **Watches** and **Call Stack** (principal manual verification recorded in v2.0.2 M6).
- Normal inferior completion and explicit debugger **Stop**.
- Repeated Debug sessions; **Run** after Debug / Debug after Run.
- **External-console** Debug fallback when preference is not Program Console.
- Existing Windows Program Console **Run** behavior preserved.

## Acceptance

| Area | Status |
|------|--------|
| Windows principal runtime acceptance | **PASS** — user verified (see v2.0.2 M6) |
| macOS Program Console Debug regression | **PENDING — DEFERRED** |

Evidence is **manual** production-IDE observation, not an automated suite.

## Release status

| Stage | Status |
|-------|--------|
| Development | **COMPLETE** |
| Release version assigned | **v4.5** |
| Publication (Git tag, installer, GitHub release, distribution) | **PENDING** until explicitly performed |

Do not read “release version v4.5” as “already published.”

## Remaining verification limitations

Accepted as residual for principal Windows acceptance (full detail in v2.0.2 M6):

- **Stop during debugger startup** — not individually tested.
- **GDB attach failure recovery** — not individually tested (no deliberate injection).
- **macOS regression** — deferred.

## Release boundary

Out of scope for v4.5 as defined here:

- Arduino Serial Monitor changes (v4.4.1 owns that line).
- New macOS debugger architecture.
- CDB debugger Program Console integration changes.

## Dependency

- **v2.0.1** — Windows Program Console Run (ConPTY, preference routing).
- **v2.1** — standalone Debug entry path shared with projects.