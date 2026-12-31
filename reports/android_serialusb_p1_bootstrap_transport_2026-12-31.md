# A10.1-P1: Bootstrap transport investigation (2026-12-31)

Bounded PoC for APK-initiated fixed bootstrap → Termux → notify broadcast + **persistent** op record under `~/.android_usb_serial/p1-test/`. Production A10 runtime untouched (no manager restart, no `experiments/` changes for P1).

## Termux `RUN_COMMAND` allowlist (important)

Termux grants `com.termux.permission.RUN_COMMAND` **per calling Android package**, via user/App-info allowlist (not inherited by sibling apps).

| Caller | On reference tablet |
|--------|------------------------|
| `com.tb.serialusbmanager` (SerialUSBManager) | **Granted** (A4-T production path) |
| Separate standalone app (e.g. suffix `.p1` or other package) | **Not granted** unless user adds it in Termux |

**Implication for A10.1 / P1:** APK → Termux must use **`com.tb.serialusbmanager`** (existing RUN_COMMAND grant). P1 probe code now ships **in the main SerialUSBManager app**, triggered by maintainer **`am broadcast`** (no GUI, no new Termux permissions).

| Trigger (Termux SSH) | Receiver |
|----------------------|----------|
| `scripts/p1/p1-apk-maintainer.sh b1\|b2\|query` | `P1MaintainerRequestReceiver` |
| Host install | `scripts/p1/install-serialusbmanager-debug.sh` → `pm install -r` |

Shell-only bootstrap (direct script) still works without APK and does not use RUN_COMMAND.

## Matrix

| ID | Check | Result | Evidence |
|----|--------|--------|----------|
| P1-A | B1 asset via stdin + stage + RUN_COMMAND | **PASS** | Tablet 2026-12-31: `bash -c 'cat > path; exec …'` + synced APK asset (`syncP1Assets`); `PASS b1`. |
| P1-B2-APK | B2 fixed path via APK RUN_COMMAND | **PASS** | Tablet 2026-12-31: `PASS b2` + `state:succeeded`. |
| P1-B | Bootstrap executes in Termux isolated dir | **PASS** | SSH harness → `op.json` + marker under `p1-test/` |
| P1-C | Broadcast received by APK receiver | **PARTIAL** | Termux `am broadcast` sent; logcat from Termux often empty — correlate via APK logcat over adb if needed |
| P1-D | Op record readable without broadcast | **PASS** | `cat ~/.android_usb_serial/p1-test/op.json` after harness |
| P1-E | Query script + notify broadcast | **PARTIAL** | `p1-query-op.sh` runs; APK receiver not installed to observe |
| P1-F | Block duplicate non-terminal op | **PASS** | B1 immediately after B2 while op still `running` → `duplicate_in_flight` in `op.json` (2026-12-31 tablet) |
| P1-G | B2 fixed path bootstrap | **PASS** | Harness installs `~/.local/lib/serialusb/p1-bootstrap-runner.sh` |
| P1-H | A4-T `serialusb-list` still works | **PASS** | `PATH=$HOME/.local/bin serialusb-list` succeeded (2026-12-31) |

## CONFIRMED (source + tablet)

- Termux extras for RUN_COMMAND align with production `TermuxRunCommandTransport` (`COMMAND_PATH`, `ARGUMENTS`, `STDIN`, `BACKGROUND`).
- **B1:** `bash -c` + `EXTRA_STDIN` for asset body, then `exec` fixed path — **not** `bash -s` (deadlocks under Termux). **B2:** fixed `COMMAND_PATH` + argv only.
- Authoritative bootstrap outcome is **`op.json`** on disk; `am broadcast` is notify-only (`SERIALUSB_TERMUX_RESPONSE`).
- SSH alias `android-tablet` is the maintainer path (not `adb`).

## HYPOTHESIS / design notes

- **B1** (APK asset → bash+stdin) is implemented in `P1BootstrapTransport` but not exercised on device in this pass.
- **B2** (fixed installed script) matches A10.1 staged-copy direction once `p1-bootstrap-runner.sh` is deployed to `~/.local/lib/serialusb/`.
- Long-term provisioning must stay inside **SerialUSBManager**; do not rely on a second package for RUN_COMMAND.

## Artifacts (`android_usb_serial`)

| Path | Role |
|------|------|
| `scripts/p1/p1-bootstrap-runner.sh` | Isolated bootstrap + op record + broadcast |
| `scripts/p1/p1-query-op.sh` | Read op + optional notify |
| `scripts/p1/run-p1-harness.sh` | SSH maintainer harness |
| `SerialUSBManager/app/src/main/.../p1/` | `P1BootstrapTransport`, `P1MaintainerRequestReceiver`, assets |
| `scripts/p1/p1-apk-maintainer.sh` | SSH trigger (no GUI) |
| `scripts/p1/install-serialusbmanager-debug.sh` | Host build + scp + `pm install -r` |

## Recommendation (I1 / I2)

1. **SerialUSBManager** owns RUN_COMMAND for bootstrap and runtimectl (no separate package).
2. Prefer **B2 fixed canonical path** after first staged install from APK asset; use **B1 bash+stdin** only where Termux policy requires no missing-script first hop (P1 open question).
3. Maintainer automation via **`P1MaintainerRequestReceiver`** + SSH scripts (no tablet GUI).

## P1 conclusion (tablet 2026-12-31)

- **B2** — prefer for steady-state ops once `~/.local/lib/serialusb/*` is installed (matches A10.1 canonical path).
- **B1** — use for first-hop / versioned delivery from APK; **do not** use `bash -s` with script on RUN_COMMAND stdin; stage with `cat` then `exec`.
- Build **`syncP1Assets`** keeps `scripts/p1/` and APK assets aligned.

## Next steps (post-P1)

- Optional: `p1-apk-maintainer.sh query` + adb logcat for notify receiver.
- Productize bootstrap contract into production transport (non-maintainer receivers).