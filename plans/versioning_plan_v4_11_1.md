# Code::Blocks v4.11.1 — Plugin project wizard (Windows)

**Status: Planning.** Depends on **v4.11** macOS delivery (**COMPLETE** — [versioning_plan_v4_11.md](versioning_plan_v4_11.md)).

**Scope:** Investigate and improve the **Code::Blocks plugin** scripted wizard on a **downloaded Windows distribution** so it meets the product acceptance principle below. **Do not assume** the current wizard is broken; **do not assume** the macOS design copies unchanged.

**Out of scope for v4.11.1:** Linux (**v4.11.2**); other wizard types; implementation detail in this file until investigation milestones are opened.

---

## Product acceptance principle **(P)**

A user installing a downloaded Code::Blocks distribution should be able to **create, compile, and install a plugin** using the IDE and resources shipped with that distribution, **without** a Code::Blocks source checkout or a separately installed Code::Blocks development SDK. A compatible platform C++ compiler may still be required.

---

## Investigation and acceptance goals **(R)**

| Goal | Notes |
|------|--------|
| **Installed distribution** | Validate against a **released or installer-built** Windows tree, not maintainer `$(#cb)` / `devel*` paths **(S)** existing wizard defaults — see **§11** in v4.11 plan. |
| **Wizard project** | **File → New → Project → Code::Blocks plugin** produces a buildable project. |
| **SDK / headers** | Required compile-time resources available **without** a separate CB SDK install (investigate `pkg-config`, wizard templates, and whether a **resource-tree** model similar to macOS **§3.10** is appropriate — **decision deferred** until investigation). |
| **Build** | Native **`.dll`** (+ manifest **`.zip`** / **`.cbplugin`**) links against the **distribution’s** Code::Blocks and wx layout. |
| **Install / activation** | User-local or documented install path; plugin visible after the platform’s supported load model (may differ from macOS restart-only **§4.4**). |
| **No maintainer paths** | Generated projects must not **require** `_cb_install`, `output_33_64`, or unchecked `$(#cb)` aimed at a source tree. |
| **Platform specifics** | ABI, CRT, DLL locking, and toolchain expectations **investigated on the target distribution** before locking implementation (**§15.2.1 T7** in v4.11 plan deferred here). |

---

## Repository instructions

Update [versioning_plan.md](versioning_plan.md) when v4.11.1 ships or reaches **Complete (Windows)**. Historical macOS plugin-wizard architecture and **§8.2.1** signing/copy records remain in [versioning_plan_v4_11.md](versioning_plan_v4_11.md).