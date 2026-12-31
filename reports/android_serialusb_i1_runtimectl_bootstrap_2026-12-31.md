# A10.1-I1: Trusted `serialusb-runtimectl` bootstrap (2026-12-31)

Productized P1 transport into a versioned production bootstrap that installs the canonical Termux entry point at `$HOME/.local/lib/serialusb/serialusb-runtimectl`. I1 implements **bootstrap + read-only `probe` / `version` only** (no install/repair/status/verify, no native runtime provisioning).

Production A10 USB bridge, manager, Arduino CLI, `serialusb-list`, and `serialusb-receiver` were **not** modified or restarted during validation.

## Files changed (`android_usb_serial`)

| Path | Role |
|------|------|
| `scripts/serialusb/serialusb-runtimectl` | Canonical ctl (I1 ops: `probe`, `version`) |
| `scripts/i1/i1-bootstrap-runtimectl.template.sh` | Idempotent installer template (Gradle expands base64 ctl + SHA) |
| `scripts/i1/i1-apk-maintainer.sh` | Tablet SSH validation harness |
| `scripts/i1/i1-query-op.sh` | Read `~/.android_usb_serial/i1-bootstrap/op.json` |
| `SerialUSBManager/app/build.gradle` | `syncI1Assets` + `I1AssetIntegrity.java` generation |
| `SerialUSBManager/app/src/main/java/.../bootstrap/*` | Transport, receivers, pending/response handling |
| `SerialUSBManager/app/src/main/AndroidManifest.xml` | I1 receivers (production + maintainer) |
| `SerialUSBManager/app/src/test/java/.../bootstrap/I1TermuxResponseHandlerTest.java` | Unit tests |

## Bootstrap asset identity

| Field | Value |
|-------|--------|
| Bootstrap version | `i1-0.1.0` |
| `serialusb-runtimectl` SHA-256 | `2c87c9b273ccacaeda795c605b89341bd0a28eae636258e967fd81e22f6ca345` |
| Installer asset SHA-256 (generated) | `8d1134265373a56aa4fb457185ebb8851cc9157db1b257fbeef2402ba0ece985` |
| Canonical ctl path | `/data/data/com.termux/files/home/.local/lib/serialusb/serialusb-runtimectl` |
| I1 state dir | `~/.android_usb_serial/i1-bootstrap/op.json` (does not touch `p1-test/`) |
| Staged installer (B2) | `~/.local/lib/serialusb/i1-bootstrap-runtimectl.sh` |

**Note:** Ctl payload is embedded in the installer via **base64** (not a raw heredoc). Termux/bash heredoc staging produced a different digest than the packaged asset; base64 decode matches APK SHA verification.

APK assets are synced at build time from `scripts/serialusb/` + template (`syncI1Assets`, same pattern as `syncP1Assets`).

## RUN_COMMAND invocation (production)

Package: `com.tb.serialusbmanager` (existing RUN_COMMAND grant unchanged).

**B1 (default for `ENSURE_RUNTIMECTL`):**

- `com.termux.RUN_COMMAND_PATH` → `/data/data/com.termux/files/usr/bin/bash`
- `ARGUMENTS` → `["-c", "set -e; … cat > …/i1-bootstrap-runtimectl.sh; chmod; exec …"]`
- `STDIN` → full `i1/i1-bootstrap-runtimectl.sh` asset body (no `bash -s`)
- Java verifies `CTL_ASSET` + installer asset SHA against `I1AssetIntegrity` before dispatch.

**B2 (maintainer `ensure_b2`):** fixed `COMMAND_PATH` = `…/i1-bootstrap-runtimectl.sh`, argv = `request_id`, `operation_id`.

**Production trigger (Termux SSH):**

```bash
am broadcast -n com.tb.serialusbmanager/com.tb.serialusbmanager.bootstrap.I1BootstrapRequestReceiver \
  -a com.tb.serialusbmanager.bootstrap.ENSURE_RUNTIMECTL \
  --es request_id '<UUID-v4>'
```

Maintainer modes: `com.tb.serialusbmanager.bootstrap.I1_MAINTAINER_REQUEST` with `mode` ∈ `ensure_b1|ensure_b2|ctl_probe|ctl_version`.

## Supported `serialusb-runtimectl` operations (I1)

| Op | Behavior |
|----|----------|
| `version` | JSON ok + `runtimectl_version` |
| `probe` | Read-only: ctl path executable, `manager.sock` presence (no start/stop) |
| *(others)* | Rejected `unsupported_operation` (exit 5) |

Malformed `request_id` → `invalid_request_id` (exit 2).

## Idempotence

| Case | Behavior |
|------|----------|
| A — absent | Stage via base64, verify SHA, atomic `mv` to canonical path |
| B — present, SHA matches | `state=succeeded`, `already_installed=true`, **no rewrite** |
| C — present, SHA mismatch | `ctl_sha_mismatch`, **file not overwritten** |
| D — partial `*.staging.*` | Removed before new stage; valid installed ctl untouched |
| E — integrity fail | Staging removed, ctl not activated |
| Non-executable at canonical path | `ctl_exists_not_executable`, no overwrite |

## Validation matrix (reference tablet, 2026-12-31)

| ID | Check | Result | Evidence |
|----|--------|--------|----------|
| I1-A | APK installs ctl when absent | **PASS** | `ENSURE_RUNTIMECTL` → `op.json` `state=succeeded`, `installed=true`; `sha256sum` canonical ctl |
| I1-B | Installed SHA = packaged asset | **PASS** | `2c87c9b2…` on disk matches `I1AssetIntegrity.CTL_SHA256` |
| I1-C | Second bootstrap skips | **PASS** | `already_installed=true`; mtime unchanged across second ensure |
| I1-D | Mismatch preserved + rejected | **PASS** | Corrupt ctl → `failed` / `ctl_sha_mismatch`; `head` still `mismatch-test`; good ctl restored from backup |
| I1-E | Unsupported op rejected | **PASS** | `install` → `unsupported_operation`, exit 5 |
| I1-F | Bad `request_id` rejected | **PASS** | `not-a-uuid` → `invalid_request_id`, exit 2 |
| I1-G | Structured op record | **PASS** | `~/.android_usb_serial/i1-bootstrap/op.json` after each bootstrap |
| I1-H | A4-T metadata transport | **PASS** | `serialusb-list` → `{"schema_version":1,"devices":[]}`; P1 `p1-test/op.json` still present |
| I1-I | No production runtime changes | **PASS** | `serialusb-receiver` mtime unchanged; no manager/bridge edits in this task |

Host: `./gradlew testDebugUnitTest` — **PASS** (includes `I1TermuxResponseHandlerTest`).

APK install: `scripts/p1/install-serialusbmanager-debug.sh` (adb). Maintainers: `scripts/i1/i1-apk-maintainer.sh`.

## Remaining (I2 / I3)

- `install`, `repair`, `status`, `verify` on `serialusb-runtimectl`
- Native runtime provisioning, git acquisition, builds
- Long-running operation state machine (beyond I1 `op.json`)
- Serial monitoring, GUI status (P2 design), APK `serialusb-receiver` path migration (A10.1-V)

## Baseline preservation

Confirmed on tablet: `manager.sock`, `serialusb-receiver`, P1 scripts under `~/.local/lib/serialusb/`, and `serialusb-list` behavior unchanged by I1 scope. No commits performed in this task.