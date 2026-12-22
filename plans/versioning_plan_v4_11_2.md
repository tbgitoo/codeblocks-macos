# Code::Blocks v4.11.2 — Plugin project wizard (Linux)

**Status: Planning.** Depends on **v4.11** macOS delivery (**COMPLETE** — [versioning_plan_v4_11.md](versioning_plan_v4_11.md)). **v4.11.1** (Windows) may inform investigation but is not a prerequisite for opening Linux work.

**Scope:** Investigate and improve the **Code::Blocks plugin** scripted wizard on a **downloaded Linux distribution** (packaged install or documented user install) per the product acceptance principle below. **Do not assume** the current wizard is broken; **do not assume** the macOS design copies unchanged.

**Out of scope for v4.11.2:** Windows (**v4.11.1**); other wizard types; implementation detail in this file until investigation milestones are opened.

---

## Product acceptance principle **(P)**

A user installing a downloaded Code::Blocks distribution should be able to **create, compile, and install a plugin** using the IDE and resources shipped with that distribution, **without** a Code::Blocks source checkout or a separately installed Code::Blocks development SDK. A compatible platform C++ compiler may still be required.

---

## Investigation and acceptance goals **(R)**

| Goal | Notes |
|------|--------|
| **Installed distribution** | Validate against an **installed prefix** (e.g. `/usr` or distro package layout), not maintainer source-tree `$(#cb)` / `devel*` paths **(S)** — see **§11.4** in v4.11 plan. |
| **Wizard project** | **File → New → Project → Code::Blocks plugin** produces a buildable project. |
| **SDK / headers** | Required compile-time resources available **without** a separate CB SDK install (investigate **`pkg-config`** / `codeblocks.pc`, system `-dev` packages, and whether a **resource-tree** model similar to macOS **§3.10** is appropriate — **decision deferred** until investigation). |
| **Build** | Native **`.so`** (+ manifest **`.zip`** / **`.cbplugin`**) links against the **distribution’s** Code::Blocks and wx. |
| **Install / activation** | User-local paths per **§3.7** / **§6** in v4.11 plan; plugin load behaviour verified on target distro. |
| **No maintainer paths** | Generated projects must not **require** unchecked `$(#cb)` or in-tree `devel*` link lines for end users. |
| **Platform specifics** | ABI, `RPATH`, distro wx/Code::Blocks packaging, and toolchain expectations **investigated on the target distribution** before locking implementation. |

---

## Repository instructions

Update [versioning_plan.md](versioning_plan.md) when v4.11.2 ships or reaches **Complete (Linux)**. Historical macOS plugin-wizard architecture and **§8.2.1** signing/copy records remain in [versioning_plan_v4_11.md](versioning_plan_v4_11.md).