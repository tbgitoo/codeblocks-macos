# A10.1-I6 — Arduino toolchain provisioning (implementation report)

**Date:** 2027-01-02  
**Status:** **IMPLEMENTED (local)** — **NOT YET VALIDATED** on Termux tablet  

**App-only deps:** `arduino_install` / `arduino_repair` run sequential Termux **`pkg install -y`** (one package per progress step) for `golang`, `autoconf`, `automake`, and any missing I4-overlap tools — **no** manual Termux `pkg` for the user.  
**Runtime pin / build tree (2027-01-02):**

| Role | Short | Full |
|------|-------|------|
| **I6 initial** | **`e20622b`** | `e20622b632af551e3fc066ec79eb1b7e2cc060a7` — *Arduino provisioning, initial implementation* |
| **Provisioning fix** | **`9afd7a0`** | `9afd7a058cce6451bf34899d9c6580a7bcb3ab7c` — *provisioning bug* (bootstrap stages I6; lazy import) |
| **Runtime pin `commit` (Termux git)** | **`a12c001`** | `a12c001317bb20c38f30d83ed3231169065881e4` — `runtime_source_pin.json` (*try arduino-cli button*) |
| **APK build tree** | **`8dceac6`** | `8dceac661343b39c95c83d2b82ab5f55c2fabd63` — *pinned* (*pin registry*; embeds pin → **`a12c001`**) |
**Stage V:** not started · **I6 matrix §14.H:** not executed  

## Summary

Optional native Arduino toolchain provisioning is implemented by **extending `serialusb-runtimectl`** with fixed operations `arduino_probe`, `arduino_verify`, `arduino_install`, and `arduino_repair`. USB runtime (I3/I5) is unchanged. A separate **Arduino manifest** and **`arduino-runtimectl-op.json`** operation record are used.

## Controller architecture

| Decision | Choice |
|----------|--------|
| Entry point | **Extend** `serialusb-runtimectl` / `serialusb_runtimectl_main.py` (no sibling controller) |
| Provisioning module | `runtime_i6_arduino_provision.py` |
| USB op record | Unchanged `runtimectl-op.json` |
| Arduino op record | `~/.android_usb_serial/state/arduino-runtimectl-op.json` |
| Manifest | `~/.config/android_usb_serial/arduino-runtime-manifest.json` |

## Pins and layout

Authority: `scripts/serialusb/arduino_component_pin.json` (six components per plan §13 I6).

| Component | Git dir under `$HOME/git/` | Install path |
|-----------|---------------------------|--------------|
| arduino-cli | `arduino-cli` | `~/.local/bin/arduino-cli` |
| serial-monitor 0.15.0 | `serial-monitor` | `~/packages/builtin/tools/serial-monitor/0.15.0/serial-monitor` |
| serial-discovery 1.5.2 (patched) | `serial-discovery` | `.../serial-discovery/1.5.2/serial-discovery` |
| mdns-discovery 1.1.0 | `mdns-discovery` | `.../mdns-discovery/1.1.0/mdns-discovery` |
| dfu-discovery 0.1.2 | `dfu-discovery` | `.../dfu-discovery/0.1.2/dfu-discovery` |
| ctags 5.8-arduino12 | `ctags` | `.../ctags/5.8-arduino12/ctags` |

**Patches (authoritative under `android_usb_serial/patches/`):**

| Patch | SHA-256 |
|-------|---------|
| `serial-discovery-v1.5.2-android.patch` | `7d80f71525af55ede18162e2c7befcae1876bb12df72fbe8c00495b67c3a65eb` |
| `ctags-5.8-arduino12-android.patch` | `548c721ad2f3cc67ab097e22afa90c5439d28bd50033f4bfcb4fd4d76c6afcb8` |

Patches are deployed to `~/.local/lib/serialusb/patches/` during USB `deploy_ctl_scripts` (I3 install/repair).

## Build procedures (implemented, not executed here)

Derived from [android_arduino_runtime_reference.md](android_arduino_runtime_reference.md) and M1-J:

- **arduino-cli:** `go build -o <staging>` (Termux default `GOOS=android`)
- **Go builtins:** `GOOS=android GOARCH=arm64 go build -o <staging> .`
- **serial-discovery:** patch if needed, then Go build as above
- **dfu-discovery:** manual `dfu-util` 0.11 source prep (curl + tar + cp per M1-J), then CGO build with `clang`, `libusb-1.0`
- **ctags:** patch → `autoheader && autoconf` → out-of-tree `configure` in `.i6-build` → `make ctags`

**Prerequisites (user consent / Termux packages, not auto-installed):** git, go, clang, make, patch, curl, autoconf, automake, pkg-config, libusb.

## `arduino-cli.yaml`

- Path: `~/.config/arduino-cli/arduino-cli.yaml`
- **Invariant:** `directories.data` = absolute Termux `$HOME` (not `$HOME/packages`)
- Create baseline when missing; repair `directories.data` only with backup; preserve other keys where possible
- Refuse unsafe edits with structured `yaml_unsafe` conflict

## APK integration

- **UI:** optional **ARDUINO TOOLING** section in `activity_main.xml`
- **Coordinator:** `ArduinoUiCoordinator` — install / repair (consent), probe for status, **`requestInfo()`** for dialog (not silent probe only)
- **Policy:** `ArduinoControlPolicy` — no APK **Verify** button; **Update / repair** after failure or partial; **Install** only when nothing installed; **Arduino info** when any component exists, partial, failed install, or healthy CLI
- **Info dialog:** `ArduinoInfoFormatter` — six components installed / not installed / not executable; overall health; yaml + manifest; verify `errors[]` (see plan §13 **APK Arduino panel**)
- **Progress:** poll `arduino-runtimectl-op.json`; `ArduinoInstallProgressFormatter` + duration hints
- **Isolation:** `RuntimeUiCoordinator` ignores Arduino op records for USB RUNTIME summary / `longOpInFlight`
- **Transport:** `RuntimeTransport.dispatchArduinoShort|Long` + allowlist ops
- USB connect/I5 UI unchanged

**A11 consumer contract (documented, not exported):** same ctl ops via RUN_COMMAND after consent; no new exported service in this change.

**Plan authority:** [versioning_plan_v5_0A10.1.md](../plans/versioning_plan_v5_0A10.1.md) §13 I6 **APK Arduino panel**; matrix **I6-11…I6-14**.

**Try arduino-cli (2027-01-02, local):** `ArduinoTryCliFormatter`, `ArduinoControlPolicy.showTryArduinoCli`, `MainActivity.showTryArduinoCliDialog`, `ExternalAppLaunch.launchTermux`; unit tests **PASS**; **`assembleDebug`** **SUCCESS**; tablet §14.H **I6-15…I6-26** **not run**.

## Files changed (`android_usb_serial`)

| Path | Role |
|------|------|
| `scripts/serialusb/runtime_i6_arduino_provision.py` | Probe, verify, staged install/repair, YAML, manifest |
| `scripts/serialusb/arduino_component_pin.json` | Pins, paths, patch SHA-256 |
| `scripts/serialusb/serialusb_runtimectl_main.py` | Arduino ops + separate op record |
| `scripts/serialusb/runtime_i3_provision.py` | Deploy I6 module, pin, patches with ctl |
| `patches/ctags-5.8-arduino12-android.patch` | Authoritative ctags patch (from Code::Blocks copy) |
| `SerialUSBManager/.../RuntimeTransport.java` | Allowlist + dispatch helpers |
| `SerialUSBManager/.../ArduinoUiCoordinator.java` | Minimal Arduino UI |
| `SerialUSBManager/.../RuntimeUiCoordinator.java` | Forward snapshots to Arduino delegate |
| `SerialUSBManager/.../MainActivity.java` | Bind Arduino section |
| `SerialUSBManager/app/src/main/res/layout/activity_main.xml` | Arduino section |
| `SerialUSBManager/app/src/main/res/values/strings.xml` | Arduino strings |
| `SerialUSBManager/app/build.gradle` | `syncI1Assets` copies I6 py + pin into APK assets |
| `tests/python/test_runtime_i6_arduino.py` | Focused local tests |
| `SerialUSBManager/app/src/test/.../RuntimeTransportTest.java` | Op allowlist tests |

(`patches/serial-discovery-v1.5.2-android.patch` — unchanged, pre-existing.)

## Local validation

| Check | Result |
|-------|--------|
| `python3 tests/python/test_runtime_i6_arduino.py` | **PASS** (7 tests) |
| Android Gradle `assembleDebug` / unit tests | **NOT RUN** — no JRE on implementation host |
| Native Termux builds | **NOT RUN** (by design) |
| `arduino-cli board list` | **NOT RUN** |

### Items not tested

- Full `arduino_install` native compile on Termux
- dfu-discovery CGO on device
- ctags autotools on device
- I6-6 … I6-10 tablet matrix
- ~~Bootstrap I3-only~~ **Fixed (post-tablet hang):** B1 bootstrap now stages **I6** `runtime_i6_arduino_provision.py` + `arduino_component_pin.json`; ctl **lazy-imports** I6 so USB `install`/`repair` work if I6 file absent.

## Tablet hang (2027-01-02) — root cause + recovery

**Symptom:** “Setting up USB backend” / install stuck; logcat `RUN_COMMAND ctl pending=…` every ~4s (`operation_record` poll); no Termux completion broadcast.

**Cause:** I6 added `import runtime_i6_arduino_provision` to `serialusb_runtimectl_main.py`, but **B1 bootstrap only staged I3 Python**. After Update/Repair, `main.py` was refreshed without `runtime_i6_arduino_provision.py` on disk → **ImportError** → ctl exited before `am broadcast` → UI waited forever.

**Recovery on tablet (Termux)** — before or without new APK:

```bash
# If checkout exists at pin 9afd7a0 (or from git after repair):
cp ~/git/android_usb_serial/scripts/serialusb/runtime_i6_arduino_provision.py \
   ~/git/android_usb_serial/scripts/serialusb/arduino_component_pin.json \
   ~/.local/lib/serialusb/
chmod 755 ~/.local/lib/serialusb/runtime_i6_arduino_provision.py
rm -f ~/.android_usb_serial/state/runtimectl-op.json
```

Force-stop SerialUSBManager, relaunch, run **Update/repair** again (or pull fixed ctl from git after host pushes lazy-import + bootstrap fix).

## Blockers / risks

| Item | Severity |
|------|----------|
| **ctags** `configure` path in fresh clone | **LOW** — requires `autoconf`/`autoheader` on tablet; failure surfaces as structured install error |
| **dfu-discovery** network fetch for dfu-util tarball | **MEDIUM** — install needs network once per clean source tree |
| Wrong-revision / dirty `~/git/*` tree | **EXPECTED** — installer **rejects**; user must fix or remove tree (no `git reset --hard`) |
| Gradle not verified on Mac agent | **ENV** — verify APK build on your usual Android build machine |

## Tablet validation checklist (I6-1 … I6-9)

Prerequisites: I5 CLOSED; USB runtime valid; Termux packages: `golang`, `clang`, `make`, `git`, `curl`, `autoconf`, `automake`, `pkg-config`, `libusb`.

1. **I6-1** — APK rebuilt after pin **`a12c001`** (or **Update / repair** with embedded pin) → `serialusb-runtimectl <uuid> arduino_probe` → six components + pins in JSON  
2. **I6-2** — GUI **Install Arduino tooling** (consent) → wait for completion → binaries under table paths  
3. **I6-3** — **Verify Arduino** / `arduino_verify` → manifest SHA-256, patch SHA, builtin paths  
4. **I6-4** — `arduino_repair` again → idempotent / `already_satisfied` or clean rebuild  
5. **I6-5** — `arduino-cli config dump --config-file ~/.config/arduino-cli/arduino-cli.yaml` → `directories.data` = absolute `$HOME`  
6. **I6-6** — CPX connected (I5 PTY) → `arduino-cli --config-file … board list --format json`  
7. **I6-7** — Patched serial-discovery (log/strace if needed) → manager `LIST_PORTS` path (no `/dev` scan)  
8. **I6-8** — Uninstall/move `arduino-cli` only → USB connect/list still works  
9. **I6-9** — Start second `arduino_install` while first running → `duplicate_in_flight`  

Record results in a new `android_serialusb_i6_tablet_*.md` report; do **not** mark I6 COMPLETED until §14.H passes.

## Working tree

All changes in `android_usb_serial` remain **uncommitted** (per task). This report in `codeblocks-macos` is documentation only.