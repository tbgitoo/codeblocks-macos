# A10.1-I3: Reproducible native USB runtime provisioning (2026-12-31)

I3 adds **`probe` / `verify` / `install` / `repair`** to `serialusb-runtimectl`, canonical **`runtime-manifest.json`**, pinned **`~/git/android_usb_serial`** builds, staged install/backup/rollback, and env.sh-free production path defaults in manager code. I1/I2 behavior is preserved.

Production A10 stack on the reference tablet was **not** restarted for this stage; running manager PIDs were left in place during script-only installs.

## Source pin

| Field | Value |
|-------|--------|
| Remote | `https://github.com/tbgitoo/android_usb_serial` |
| **Runtime source revision** | `99c935e43ef1dbe6a8926adfe90c668f5357f9b4` (`99c935e` — I4 backend prerequisites / transport gate; after `bd634c3` broadcast fix) |
| **Pin metadata on `master`** | bump `runtime-source-pin.json` to match (pin-only commit after `99c935e` transport check) |
| `runtimectl_version` | `i3-0.1.0` |
| `build_config_id` | `termux-aarch64-clang` |

**Pin semantics:** The JSON `commit` field names the **checkout revision to build**, not necessarily the commit that contains the file (hashes are fixed at commit time). `master` may be **one commit ahead** with an updated pin file; the tablet source tree stays a **clean shallow detached checkout at `e85e800`**. `install` writes a **canonical embedded pin** with `commit == git HEAD`.

**Post-`e85e800` provisioning fixes (local / tablet overlay):** `runtime_i3_provision.py` — canonical pin, manifest/post-install verify, `git_clean_enough` for `make` outputs; `stage1_refresh.c` list-path fix. **Push to `origin`** so `install`/`deploy_ctl` does not overwrite tablet ctl from stale `e85e800` tree.

## Files changed (`android_usb_serial`)

### Shipped in `e85e800` / `e31d74b` (remote)

| Area | Paths |
|------|--------|
| Provisioning | `scripts/serialusb/runtime_i3_provision.py`, `runtime-source-pin.json`, `serialusb_runtimectl_main.py`, `serialusb-runtimectl` (wrapper) |
| Manager | `manager/src/provision.c`, `manager/src/stage1_refresh.c` (drop experiment fallbacks) |
| APK / bootstrap | `SerialUSBManager/app/build.gradle` (`i3-0.1.0`, `syncI1Assets` bundle), `AndroidManifest.xml`, `runtime/*` (`REQUEST_PROBE/VERIFY/INSTALL/REPAIR`, `dispatchLongCtl`) |
| Assets | `app/src/main/assets/i1/*` (ctl, main, provision, pin template) |

### Working tree (post-I3 validation pass)

| Path | Change |
|------|--------|
| `scripts/serialusb/runtime_i3_provision.py` | Canonical pin from `HEAD`; do not copy stale pin from git tree; `pin_file` manifest SHA exempt; `git_clean_enough` allows `make` outputs; `manifest_commit_mismatch`; `RUNTIMECTL_I3_ROLLBACK_TEST` |
| `manager/src/stage1_refresh.c` | Fix default `serialusb-list` path (`$HOME/.local/bin/…` not overwritten by bare name) |

## Baseline inventory (reference tablet, 2026-12-31)

| Artifact | SHA-256 | Notes |
|----------|---------|--------|
| `android_usb_serial_manager` | `85b52990…` | **Installed**; running PIDs unchanged across I3 SSH ops |
| `ptyserial` | `2f89c651…` | Installed |
| `libusbuart.so` | `3e0e8e44…` | Installed |
| `ptyserial-launch.sh` | `c8ac3db4…` | Canonical; optional `env.sh` source only if file exists |
| `serialusb-list` | `e18b8f95…` | A4-T |
| `serialusb-receiver` | `c56da9ce…` | Unchanged |
| `serialusb-runtimectl` | `6a8a2a7c…` (wrapper) | `i3-0.1.0`; deploy via `~/.local/lib/serialusb/` |
| Git `~/git/android_usb_serial` | `e85e800…` | Clean detached; re-clone policy when dirty |
| `manager.sock` | present | Manager reachable (`PING` OK) |
| Prior `runtime-manifest.json` | stale | Old `commit` (`3393324…`); refreshed by successful `install` (pending final SSH re-run) |

`~/.config/android_usb_serial/env.sh` **exists** on tablet but is **not required** for ctl, `serialusb-list`, or `arduino-cli board list --config-file`.

## Build (Termux)

```bash
cd ~/git/android_usb_serial/manager && make all
cd ~/git/android_usb_serial/bridge && make ptyserial
```

Compiler (tablet): **clang / clang++ 21.1.8**. Install builds **only when `verify` fails** or **`repair`**; **no** `make clean` on normal `install`. With manager socket present, **native binaries are not swapped** (`activation.native_binaries: pending_restart`); scripts + ctl + pin still update.

## Staging / backup / rollback

| Step | Behavior |
|------|----------|
| Staging | `~/.android_usb_serial/staging/i3-<id>/` (build outputs stay in git tree) |
| Backup | `~/.android_usb_serial/backups/<timestamp>/` before replacing selected components |
| Install | `mkstemp` + `rename` per file; restore backup on verify failure |
| Rollback test | `RUNTIMECTL_I3_ROLLBACK_TEST=1` corrupts launcher post-copy → `post_install_verify_failed` → backup restore (**I3-H observed PASS** on 2026-12-31) |

Backups are **not** auto-deleted.

## Manifest schema (sample)

Path: `~/.config/android_usb_serial/runtime-manifest.json`

```json
{
  "schema_version": 1,
  "remote_url": "https://github.com/tbgitoo/android_usb_serial",
  "commit": "e85e8004a27bf0e5113b32463ae1a32e1755ee7d",
  "runtimectl_version": "i3-0.1.0",
  "build_config_id": "termux-aarch64-clang",
  "native_compiler": "clang version 21.1.8",
  "components": [
    { "id": "manager", "path": "…/.local/bin/android_usb_serial_manager", "sha256": "…" }
  ],
  "last_verify": { "at": "…Z", "ok": true },
  "activation": {
    "native_binaries": "unchanged | pending_restart | installed",
    "manager": "running_unchanged"
  }
}
```

**Installed vs running:** Manifest records **on-disk** SHAs. A successful script-only install while the manager is up does **not** imply the **running** `android_usb_serial_manager` binary matches newly built artifacts until a later restart (`pending_restart`).

## env.sh-free behavior

| Component | Behavior |
|-----------|----------|
| `ptyserial-launch.sh` | Defaults `RUN_DIR`, `MANAGER_SOCK`, `LD_LIBRARY_PATH` from `$HOME` / `~/.local/lib/android_usb_serial`; optional `source env.sh` if present |
| `provision.c` | Canonical `~/.local/bin/ptyserial`, `~/.local/lib/android_usb_serial` — no experiment fallbacks |
| `stage1_refresh.c` | Default `~/.local/bin/serialusb-list` (fix applied locally for erroneous overwrite) |
| ctl / provisioning | Paths derived from `HOME`; no `env.sh` |

## Validation matrix

| ID | Result | Evidence |
|----|--------|----------|
| I3-A | **PASS** | Baseline SHAs, paths, manager PIDs, sock recorded (SSH 2026-12-31) |
| I3-B | **PASS** | Detached `HEAD` = `e85e8004a27…`; embedded pin aligned after restore |
| I3-C | **PASS** | `probe` → `ok:true`; `git_head` == `source_pin.commit` == `e85e8004a27…` (SSH 2026-12-31 23:36 UTC) |
| I3-D | **PASS** | `verify` → `ok:true`, `errors:[]` after successful `install` + manifest refresh |
| I3-E | **PASS** | `install` → `ok:true`, `activation: { manager: running_unchanged, native_binaries: pending_restart }` |
| I3-F | **PASS** | Second `install` → `already_satisfied: true`, `note: installed artifacts match verify; no rebuild` |
| I3-G | **PASS** | Tampered pin `0…0` → `pin_checkout_mismatch`, ctl **exit 11** |
| I3-H | **PASS** | `RUNTIMECTL_I3_ROLLBACK_TEST=1` + `repair` → `post_install_verify_failed`, exit 11; launcher/manager on-disk SHAs restored via backup; subsequent `install` → `already_satisfied` |
| I3-I | **PASS** | After operator/maintainer start of `~/.local/bin/android_usb_serial_manager` (no env.sh required): `status` → PING/GET_STATUS/LIST_PORTS `ok:true` (SSH 2026-12-31 post-I3). |
| I3-J | **PASS** | ctl ops without `source env.sh` |
| I3-K | **PASS** | `serialusb-list` → `{"schema_version":1,"devices":[]}` |
| I3-L | **PASS** | `arduino-cli board list --config-file ~/.config/arduino-cli/arduino-cli.yaml` (no boards without CPX — expected) |
| I3-M | **PASS** | Manifest `commit` = `e85e8004a27…`; component SHAs match on-disk artifacts (pin_file hash exempt in `verify`) |
| I3-N | **PASS** | Single canonical prefix (`~/.local/*`, `~/.android_usb_serial/*`); no second persistent runtime under `~/experiments` |
| I3 APK transport | **NOT TESTED** | Requires **Android Studio clean rebuild** + APK install (`i3-0.1.0` bootstrap bundle) for `REQUEST_PROBE/VERIFY/INSTALL/REPAIR` |

## Termux / manager availability (GUI contract)

SerialUSBManager must treat these as **independent** (I3 ctl `probe` → `result.availability`):

| Signal | Meaning | GUI must not |
|--------|---------|----------------|
| `runtime_installation.valid` | Artifacts + manifest (`verify` rules, no IPC) | Mark “corrupt” when only manager/Termux is down |
| `manager_ipc.ping_ok` | **Authoritative** manager availability (IPC PING) | Treat `manager.sock` / `manager.pid` as proof of life |
| `manager_ipc.stale_socket_suspected` | Sock without PING | Assume manager healthy |
| `termux_transport` (APK) | RUN_COMMAND / environment | Report as **transport error**, not install failure |
| USB devices | `status` / GET_STATUS | Conflate with install validity |

**`start_manager` op** (short): starts `~/.local/bin/android_usb_serial_manager` only when `runtime_installation.valid`; **does not** `install`/`repair`. APK action: `REQUEST_START_MANAGER`.

**Recovery:** After Termux returns, run **`probe`** then **`status`**; call **`install`/`repair`** only if `runtime_installation.valid` is false.

### Availability validation (tablet 2026-01-01, no native rebuild)

| Step | Result |
|------|--------|
| Manager running → `probe`: `install_valid:true`, `ping_ok:true` | **PASS** |
| Stop manager only → `probe`: `install_valid:true`, `ping_ok:false`; `verify` still `ok:true` | **PASS** |
| `start_manager` → `started:true`, `ping_ok:true` | **PASS** |
| Direct PING after recovery | **PASS** (`uptime_sec` in user example) |
| `install` after manager recovery | **PASS** — `already_satisfied:true` (no native rebuild; manager stop alone did not invalidate install) |

## Remaining work

| Item | Stage |
|------|--------|
| **Push** `runtime_i3_provision.py` (+ `stage1_refresh.c`) to `origin`; bump pin/metadata if needed | I3 close-out |
| **Clean-rebuild APK** + install; APK transport for `REQUEST_PROBE/VERIFY/INSTALL/REPAIR` | I3 / V |
| I4 GUI; A10.1-V receiver-path migration | Later |

## Baseline preservation

- No manager/bridge process kill; no Arduino CLI or builtin changes; no experiment cleanup.
- A4-T `serialusb-list` / `serialusb-receiver` paths unchanged.
- I1/I2 op record path `~/.android_usb_serial/state/runtimectl-op.json` reused for long `install`/`repair`.

No commits in `codeblocks-macos` (report only). **`android_usb_serial`:** push outstanding provisioning/stage1 fixes when ready.