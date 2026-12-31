# A8-H — Termux environment consolidation and cleanup planning

**Status:** PLANNING ONLY (no migration, no tablet mutations, no commits from this task).  
**Tablet:** `ssh android-tablet`, Termux aarch64, `$HOME=/data/data/com.termux/files/home`.  
**Inspection window:** 2026-12-31 (read-only SSH + local repo reads).

**Normative for A11:** Directory conventions and provisioning rules in [§15 — A11 installation contract](#15-a11-installation-contract-normative) are the **Code::Blocks Arduino wizard provisioning contract** on Android/Termux. A11 implements; A8-H does not.

---

## 1. Executive summary

The tablet hosts a **working but sprawled** Android Arduino stack: verified **A4-T** transport, **A6–A8** manager/bridge milestones in isolated experiment trees, a **native Code::Blocks** build under `~/git/codeblocks-macos`, **Arduino CLI** built from `~/arduino-cli` with **ARM64 builtin tools** under `~/packages/builtin/tools/`, and ~**45 MiB** of milestone experiments plus large **Go** (~585 MiB) and **cache** (~358 MiB) footprints.

**Fixed decisions (already made):**

| Decision | Requirement |
|----------|-------------|
| Git-derived source | Ultimately under **`~/git/`** only |
| Arduino package data | **CLI-compatible hierarchy** (observed root: **`~/packages/`**); **not** merged into `~/git/` |
| Source vs install | Separate trees; no permanent installs from `~/experiments/` |
| Verified baselines | **Preserve** `~/experiments/a7-manager-20261231/`, `~/experiments/a8-manager-20261231/`, A4-T tree |
| Cleanup | **Evidence-based** classification only; no silent deletes |

**Highest-risk migration dependencies:**

1. **Arduino CLI configuration** — `directories.data` / `user` and **inventory file** behavior depend on **explicit config + env**; cwd-relative defaults are unsafe (see §6).
2. **A4-T RUN_COMMAND** — APK/receiver path tied to **`~/experiments/serialusb-a4t/serialusb-receiver`** (fixed; standardize in H3, not during A8-H).
3. **Manager runtime** — Production README default `~/.android_usb_serial/run/` vs A8 verified layout **`~/experiments/a8-manager-20261231/run/`** + **`ptyserial-launch.sh`** env for Termux:API callbacks.
4. **Missing full `android_usb_serial` Git checkout on tablet** — `~/git/android_usb_serial` is **scripts-only**; canonical source lives on host + experiment rsync trees (**H3** must clone/sync full repo to `~/git/android_usb_serial`).

**Ready for implementation?** **Yes, for staged migration (H1–H5)** after user resolves open questions in §16. **No operational work** was performed in A8-H.

---

## 2. Current Termux environment inventory

### 2.1 Top-level `$HOME` (discovered)

**Command:** `ssh android-tablet 'ls -la $HOME; du -sh $HOME $HOME/*'`

| Path | Type | Size (approx.) | mtime (observed) | Purpose / milestone | Active config? | Disposition | Confidence |
|------|------|----------------|------------------|---------------------|----------------|-------------|------------|
| `~/git/` | dir | **417M** | — | Git checkouts (C::B, Termux-serial-tty, partial android_usb_serial) | Yes (build/run) | **KEEP** + complete android_usb_serial | High |
| `~/go/` | dir | **585M** | — | Go toolchain/module cache (arduino-cli build) | Build-time | **REVIEW** (cache policy) | Medium |
| `~/arduino-cli/` | dir | **128M** | — | Arduino CLI **source + built binary** | Yes | **INSTALL** binary later; **migrate source → ~/git/arduino-cli** | High |
| `~/packages/` | dir | **22M** | Dec 31 | Arduino CLI **data root**; builtin tools only | **Yes** (when env set) | **KEEP** (canonical package data) | High |
| `~/experiments/` | dir | **45M** | Dec 31 | Milestone sandboxes A4–A8, M1 builds | Yes (scripts default paths) | **ARCHIVE** baselines; demote non-baseline over time | High |
| `~/staging/` | dir | **347K** | — | Empty `packages/` stub | No | **REVIEW** | Low |
| `~/usbuart-termux/` | dir | ~751K | Dec 29 | Object files (USB UART experiment) | No | **ARCHIVE** / **REVIEW** | Medium |
| `~/shortcuts/` | dir | empty | — | Termux shortcuts | — | **KEEP** | High |
| `~/mathis/` | dir | **91K** | — | Personal (not inspected) | — | **KEEP** (user) | — |
| `~/Desktop/` | dir | small | — | XFCE desktop | — | **KEEP** | High |
| `~/.android_usb_serial/` | dir | small | Dec 31 | Runtime responses (`responses/`) | Partial | **KEEP** → canonical runtime later | Medium |
| `~/.cache/` | dir | **358M** | — | Generic cache | — | **REVIEW** (Termux/pkg/ccache) | Medium |
| `~/.config/` | dir | — | — | Thunar, **codeblocks**, gtk, xfce4 | C::B yes | **KEEP** | High |
| `~/.local/` | dir | — | — | XDG local | — | **KEEP** | Medium |
| `~/.termux/` | dir | — | — | termux.properties | — | **KEEP** | High |
| `~/arduino-cli.yaml` | file | 121 B | Dec 28 | Board manager URLs | **Yes** | **KEEP** → `~/.config/arduino-cli/` or explicit path | High |
| `~/inventory.yaml` | file | 108 B | Dec 28 | CLI installation id/secret (root) | **Yes** (cwd inventory) | **INSTALL** under package data dir | High |
| `~/packages/inventory.yaml` | file | 4K | — | Second installation record | Duplicate? | **REVIEW** merge strategy | Medium |
| `~/library_index.json` | file | **~60 MiB** | Dec 28 | Library index cache | If CLI uses `$HOME` cwd | **REVIEW** → under `~/packages` | Medium |
| `~/package_index.json` | file | ~1.7 MiB | Dec 28 | Core index | Same | **REVIEW** | Medium |
| `~/package_adafruit_index.json` | file | ~305 KiB | Dec 28 | Adafruit index | Same | **REVIEW** | Medium |
| `*.sig` | files | small | — | Index signatures | Paired with indexes | **REVIEW** with indexes | Medium |
| `~/sbp.apk` | file | ~882 KiB | Dec 30 | APK artifact | Unknown | **REVIEW** | Low |
| `~/serialusb-query.apk` | file | ~878 KiB | Dec 30 | SerialUSB query APK | Duplicate of git scripts tree | **REVIEW** | Medium |
| `~/a4t-runcommand-probe` | file | 866 B | Dec 30 | A4-T probe | Dev | **ARCHIVE** | Medium |
| `~/a4t-runcommand-receiver.sh` | file | 471 B | Dec 30 | A4-T helper | Dev | **ARCHIVE** | Medium |
| `conc*.json/err`, `err.txt`, `out.json`, `listener_*.txt`, `loop-meta.txt` | files | tiny | Dec 30 | One-off test output | No | **REVIEW** (likely disposable) | Low |

**Total `$HOME`:** **~1.6G** (`du -sh $HOME`).

### 2.2 Dotfiles / runtime state

| Path | Notes |
|------|--------|
| `~/.android_usb_serial/responses/` | Populated during A8 runs; not a full manager `run/` tree during idle inspect |
| `~/.config/codeblocks/default.conf` | **31651** bytes — active C::B config |
| `~/.bashrc` / `~/.profile` | **No** `ARDUINO_*` or `experiments` matches found (`grep` 2026-12-31) |

---

## 3. Disk usage overview

| Aggregate | Size | Notes |
|-----------|------|--------|
| `$HOME` | 1.6G | |
| `~/git/codeblocks-macos/src` | 337M | Dominates `~/git` |
| `~/go` | 585M | Go cache; not Arduino runtime |
| `~/.cache` | 358M | Investigate before cleanup (H4) |
| `~/library_index.json` + indexes in `$HOME` | ~62M | Outside `~/packages` today |
| `~/experiments` | 45M | Includes all M1 + manager sandboxes |
| `~/packages` | 22M | Builtin tools only (no platform cores in tree) |

---

## 4. Git repository inventory and relocation plan

**Method:** `git -C <path> remote -v`, `branch --show-current`, `rev-parse --short HEAD`, `status -sb` (read-only).

### 4.1 Under `~/git/` (target canonical root)

| Path | Remote | Branch | HEAD | Status | Action |
|------|--------|--------|------|--------|--------|
| `~/git/codeblocks-macos` | `https://github.com/tbgitoo/codeblocks-macos.git` | `main` | `00b73b8` | Untracked: `android/test_USB_*`, `inventory.yaml` | **KEEP**; commit policy separate |
| `~/git/Termux-serial-tty` | `https://github.com/tbgitoo/Termux-serial-tty` | `master` | `2fad53d` | **Dirty:** `ptyserial`, `libusbuart.so`, `pty.log` | **KEEP**; reconcile with `android_usb_serial/bridge` lineage in H3 |
| `~/git/android_usb_serial` | — | — | — | **Not a Git repo** — only `scripts/` (`serialusb-list`, APK copy, probe) | **H3:** full clone from host remote; preserve `scripts/` until merged |

### 4.2 Outside `~/git/` (relocate source only)

| Path | Remote | Branch/HEAD | Notes | Proposed `~/git/` target |
|------|--------|-------------|-------|---------------------------|
| `~/arduino-cli` | `arduino/arduino-cli` | `master` / `969ba18` | Built binary `~/arduino-cli/arduino-cli` (**42 872 344** bytes) | `~/git/arduino-cli` |
| `experiments/arduino-serial-discovery-m1f/serial-discovery` | `arduino/serial-discovery` | `fcbd39a` | Build experiment | `~/git/arduino-serial-discovery` (pin tag matching **1.5.2**) |
| `experiments/arduino-serial-monitor-m1b` | `arduino/serial-monitor` | `13b8e80` | | `~/git/arduino-serial-monitor` |
| `experiments/arduino-mdns-discovery-m1h/mdns-discovery` | `arduino/mdns-discovery` | `435f044` | | `~/git/arduino-mdns-discovery` |
| `experiments/arduino-dfu-discovery-m1j/dfu-discovery` | `arduino/dfu-discovery` | `d8474a7` | | `~/git/arduino-dfu-discovery` |
| `experiments/arduino-ctags-m1m/ctags` | `arduino/ctags` | `740e75e` | **Installed `ctags` binary matches m1m** (`cmp` → identical to `~/packages/.../ctags`) | `~/git/arduino-ctags` (+ patch artifact) |
| `experiments/arduino-ctags-m1l/ctags` | same | `740e75e` | Smaller unpatched-ish binary vs installed | **ARCHIVE** experiment tree after patch doc pinned |

### 4.3 Not Git-derived (do not treat as repos)

| Location | Content |
|----------|---------|
| `~/experiments/a*-manager-*` | Rsync/deploy trees with full `manager/` + `bridge/` sources but **no `.git`** at experiment root |
| `~/experiments/serialusb-a4t/` | Built **serialusb-list** / **serialusb-receiver** only |
| `~/packages/builtin/tools/*` | **Installed** release binaries |
| `~/usbuart-termux/*.o` | Object files only |

### 4.4 Relocation rules (future H3)

1. **Copy/move Git metadata** with `git clone` + fetch of pinned commits or `git remote` preservation; **never** blind `mv` if build scripts embed paths.
2. **Record path updates** for any script still pointing at `~/arduino-cli` or `experiments/arduino-*-m1*`.
3. **Rollback:** keep experiment trees read-only **ARCHIVE** until H5 regression passes.

---

## 5. Arduino CLI installation and configuration findings

### 5.1 Executable

| Item | Path | Evidence |
|------|------|----------|
| Built CLI | `~/arduino-cli/arduino-cli` | `ls -la`; **41 MiB**; mtime Dec 28 |
| Version string | `arduino-cli  Version: 0.0.0-git` | `arduino-cli version` (no release tag on local build) |
| `which arduino-cli` | *(empty)* | Not on default `PATH`; invocations use explicit path |

### 5.2 Configuration file (`~/arduino-cli.yaml`)

**Content (inspected):**

```yaml
board_manager:
    additional_urls:
        - https://adafruit.github.io/arduino-board-index/package_adafruit_index.json
```

No `directories:` stanza in file.

### 5.3 Configuration discovery (critical for A11)

| Test | Command / condition | Result |
|------|---------------------|--------|
| Cwd-relative config | `cd /tmp && ~/arduino-cli/arduino-cli config dump` | **Error:** `invalid path writing inventory file: inventory.yaml permission denied` — implies **inventory path is cwd-relative** |
| Explicit config file | `arduino-cli config dump --config-file $HOME/arduino-cli.yaml` | Dumps **board_manager** only (no directories unless env set) |
| Directories via env | `ARDUINO_DIRECTORIES_DATA=$HOME/packages ARDUINO_DIRECTORIES_USER=$HOME/packages` + dump | `directories.data` / `user` → **`/data/data/com.termux/files/home/packages`** |
| From `~/git/codeblocks-macos` cwd | Same env, dump | Confirms **data** path; still no automatic load of `$HOME/arduino-cli.yaml` without `--config-file` |
| `~/.arduino15` | `test -d` | **Absent** |

**Conclusions:**

1. **A11 must not rely on cwd.** Provision **`--config-file`** (or `ARDUINO_CLI_CONFIG_FILE`) pointing at a **single absolute path** (proposed: `~/.config/arduino-cli/arduino-cli.yaml`).
2. **A11 must set `directories.data` and `directories.user`** in that file (absolute paths under `~/packages`) **or** set `ARDUINO_DIRECTORIES_DATA` / `ARDUINO_DIRECTORIES_USER` in a sourced env snippet installed by wizard.
3. **Inventory file** must live **inside writable data directory** (e.g. `~/packages/inventory.yaml`), not cwd `$HOME/inventory.yaml`.
4. **Package indexes** at `$HOME/*.json` should migrate under data root in H3 so updates are coherent.

### 5.4 Board list / discovery (read-only probe)

**Command:**

```bash
ARDUINO_DIRECTORIES_DATA=$HOME/packages ARDUINO_DIRECTORIES_USER=$HOME/packages \
  ~/arduino-cli/arduino-cli board list --config-file $HOME/arduino-cli.yaml
```

**Observation (2026-12-31, `arduino-cli board list --format json` without explicit env in probe):**

```json
{
  "detected_ports": [],
  "warnings": [
    "Error starting discovery: starting discovery builtin:serial-discovery: command failed: Cannot START_SYNC: Error while enumerating serial ports: open /dev: permission denied"
  ]
}
```

Builtin **serial-discovery** runs but hits **`/dev` permission denied** — expected on Termux/Android until **A9** IPC-based discovery and manager **LIST_PORTS** path are in place. Treat full **board list** with CPX/PTY as **H5 / A10** regression, not A8-H closure.

**Second probe (with `ARDUINO_DIRECTORIES_DATA` / `USER` = `~/packages` and `--config-file $HOME/arduino-cli.yaml`, ~2026-12-31):**

- **`config dump`** correctly reports **`directories.data` / `user`** → `~/packages`.
- **`board list`** re-downloaded library/package indexes, then attempted **`Downloading missing tool builtin:serial-discovery@1.5.2`** (and **serial-monitor**, **ctags**, …) and failed with **`no versions available for the current OS`** — despite ARM64 binaries already present under **`~/packages/builtin/tools/`** (22M tree).

**Implication:** Filesystem-placed builtin tools alone are **not sufficient** for CLI init in this run; CLI still treated tools as missing (install metadata / inventory / package index alignment **REVIEW** before H3). A11 manifest must document whatever pairing of **`inventory.yaml`**, package index entries, and **`arduino-cli`** version makes local builtins discoverable — do not assume env + directory layout alone passes **`board list`** without validation.

---

## 6. Arduino package and builtin-tool layout

**Data root (effective):** `~/packages/` when `ARDUINO_DIRECTORIES_*` set.

**Tree (inspected):**

```
~/packages/
  inventory.yaml
  builtin/tools/
    serial-discovery/1.5.2/serial-discovery
    serial-monitor/0.15.0/serial-monitor
    mdns-discovery/1.1.0/mdns-discovery
    dfu-discovery/0.1.2/dfu-discovery
    ctags/5.8-arduino12/ctags
```

| Tool | Version dir | Binary size | MD5 | Source experiment |
|------|-------------|-------------|-----|-------------------|
| serial-discovery | 1.5.2 | 4 889 924 | `388b3d1f1e0dfa0af65aa46789b07969` | `experiments/arduino-serial-discovery-m1f` @ `fcbd39a` |
| serial-monitor | 0.15.0 | 5 519 232 | `d625422bf34ee5ea64713e8f0e20a5ba` | `experiments/arduino-serial-monitor-m1b` @ `13b8e80` |
| mdns-discovery | 1.1.0 | 7 236 488 | `d1e1b6c7c6bee97b7dacde306b2958de` | `experiments/arduino-mdns-discovery-m1h` |
| dfu-discovery | 0.1.2 | 4 547 440 | `60ce557b4f309e64147b211186ef5425` | `experiments/arduino-dfu-discovery-m1j` |
| ctags | 5.8-arduino12 | 315 144 | `b0d9bb19135b8c105adda8bff418774d` | **`arduino-ctags-m1m`** matches installed (`cmp`) |

**Patches:** **ctags regex-support patch** (M1-M) — preserved in installed binary; pin **commit `740e75e` + patch file** in A11 manifest (reference [versioning_plan_v5_0.md](versioning_plan_v5_0.md) M1-M).

**Do not:** move builtin tools to `$PREFIX/bin` for tidiness; **do not** merge `~/packages` into `~/git/`.

---

## 7. Android USB serial component inventory

### 7.1 Binaries (paths found)

| Component | Path | MD5 (if taken) | Milestone |
|-----------|------|----------------|-----------|
| **android_usb_serial_manager** (A8) | `~/experiments/a8-manager-20261231/manager/bin/android_usb_serial_manager` | `5759586569e7c37145fcb8fb23fe9a72` | **A8 VERIFIED BASELINE** |
| **ptyserial** (A8 + manager_ipc) | `~/experiments/a8-manager-20261231/bridge/ptyserial` | `c89a693e3ab43bb344b47d78796c6adf` | **A8** |
| **ptyserial-launch.sh** | `~/experiments/a8-manager-20261231/bin/ptyserial-launch.sh` | — | **A8** (sets `ANDROID_USB_SERIAL_RUN_DIR`, `MANAGER_SOCK`) |
| Manager (A7 baseline) | `~/experiments/a7-manager-20261231/manager/bin/...` | — | **ARCHIVE** |
| Managers A6a/b/c | `~/experiments/a6*-manager-20261230/...` | — | **ARCHIVE** |
| **serialusb-list** | `~/experiments/serialusb-a4t/serialusb-list` (4191 B) | — | **A4-T** (also copy in `~/git/android_usb_serial/scripts/`) |
| **serialusb-receiver** | `~/experiments/serialusb-a4t/serialusb-receiver` | — | **A4-T** fixed APK receiver path |
| **ptyserial** (zombie-fix) | `~/experiments/android_usb_serial-zombiefix-20261230/bridge/ptyserial` | — | **ARCHIVE** (historical) |
| **ptyserial** (Termux-serial-tty) | `~/git/Termux-serial-tty/ptyserial` | — | **REVIEW** (dirty; parallel lineage) |

### 7.2 APK artifacts

| File | Size | Location |
|------|------|----------|
| `serialusb-query.apk` | ~878 KiB | `$HOME` and `~/git/android_usb_serial/scripts/` |
| `sbp.apk` | ~882 KiB | `$HOME` |

**Do not install/uninstall APKs in A8-H.** Classify in H4 with SerialUSBManager release policy.

### 7.3 Runtime / IPC

| Item | Current A8 verified | Production target (A11) |
|------|---------------------|-------------------------|
| Manager socket | `~/experiments/a8-manager-20261231/run/manager.sock` | **`~/.android_usb_serial/run/manager.sock`** or wizard-pinned path |
| State | `~/experiments/a8-manager-20261231/state/` | **`~/.android_usb_serial/state/`** |
| Lock / pid | Under experiment `run/` | Same canonical root |

**Host reference:** `android_usb_serial/manager/README.md` documents env vars and default paths.

---

## 8. Active runtime dependency map

**Inspection:** `ps -ef` (2026-12-31) — **no** `android_usb_serial_manager` or `ptyserial` during audit; SSH/bash/termux-api/gpg-agent only.

| Dependency | Hardcoded / default reference | Found in |
|------------|------------------------------|----------|
| `serialusb-list` | `~/experiments/serialusb-a4t/serialusb-list` | `a8-interactive-bridge-test.sh`, manager README default |
| A4-T receiver | `~/experiments/serialusb-a4t/serialusb-receiver` | A4-T / APK contract (archive) |
| A8 experiment tree | `~/experiments/a8-manager-20261231` | A8 scripts, `ptyserial-launch.sh` |
| Zombiefix (legacy script default) | `~/experiments/android_usb_serial-zombiefix-20261230` | `a7-interactive-provision-test.sh` fallbacks on host |
| Arduino data | `~/packages` | Requires **`ARDUINO_DIRECTORIES_*`** at runtime today |
| C::B binary | `~/git/codeblocks-macos/src/src/codeblocks` | `launch-codeblocks.sh` |

**Processes not to start in planning:** `provision=true`, `termux-usb -r -e` with CPX attached.

---

## 9. Duplicate and obsolete artifact candidates

| Candidate | Evidence | Risk if removed | Classification |
|-----------|----------|-----------------|----------------|
| Duplicate `inventory.yaml` (`$HOME` vs `~/packages`) | Both contain installation ids | CLI may bind wrong installation | **REVIEW** — merge in H3 with backup |
| Index JSON in `$HOME` vs under `~/packages` | Large `library_index.json` in `$HOME` | Re-download cost | **REVIEW** |
| `arduino-ctags-m1l` vs **m1m** | m1m matches production; m1l binary smaller | Lose M1-L baseline | **ARCHIVE** m1l |
| Multiple manager sandboxes (A6a/b/c) | Superseded by A7/A8 | Lose stepwise history | **ARCHIVE** |
| `~/git/android_usb_serial` vs experiment copies vs host repo | Partial duplicate scripts | A4-T path confusion | **REVIEW** — unify at `~/git/` in H3 |
| `serialusb-query.apk` (two copies) | Same size class | Low | **REVIEW** |
| `usbuart-termux/*.o` | No linked `.so` in listing | Rebuild from source | **REVIEW** |
| Loose `conc*.json`, `listener_*.txt` | Zero-byte / tiny Dec 30 | Low | **REVIEW** (likely redundant) |
| `~/go` cache | 585M | Re-download modules | **REVIEW** (user policy) |
| `~/.cache` 358M | Standard Termux | Unknown active use | **REVIEW** |

**No DELETE recommendations** — only **ARCHIVE** / **REVIEW** with user gate.

---

## 10. Proposed canonical directory structure

```
~/git/                                    # ALL Git-derived source (DECISION 1)
  codeblocks-macos/
  android_usb_serial/                     # full repo (future)
  arduino-cli/
  arduino-serial-discovery/                 # pinned for A9 patch
  arduino-serial-monitor/
  arduino-mdns-discovery/
  arduino-dfu-discovery/
  arduino-ctags/                          # + patches/
  Termux-serial-tty/                      # historical upstream fork; optional after merge

~/.local/bin/   OR   $PREFIX/local/bin/   # Optional managed prefix for wizard-installed bins (A11)
  arduino-cli                               # symlink or copy from pinned build
  android_usb_serial_manager
  serialusb-list
  ptyserial                                 # with rpath / wrapper script

~/.config/
  arduino-cli/arduino-cli.yaml              # absolute paths; board_manager URLs
  android_usb_serial/env.sh                 # ARDUINO_*, ANDROID_USB_SERIAL_*, LD_LIBRARY_PATH

~/packages/                                 # Arduino CLI data + indexes + inventory (DECISION 2)
  inventory.yaml
  package_index.json
  library_index.json
  builtin/tools/...                         # unchanged hierarchy

~/.android_usb_serial/                      # Manager runtime (README default)
  run/manager.sock, manager.lock, manager.pid
  state/devices.json, provision_launcher_last.log

~/.local/share/codeblocks/                  # optional future data split
~/.config/codeblocks/                       # existing default.conf

~/experiments/                              # Sandboxes only
  ARCHIVE/                                  # a7, a8, a4t, zombiefix, M1 trees (read-only)

/opt is NOT used (Termux).
```

**A4-T standardization (post-H3):** Install `serialusb-receiver` to **`~/.local/lib/serialusb/serialusb-receiver`** (or similar) and update APK intent only in a controlled step with rollback — **not in A8-H**.

**A8 Termux:API chain:** Keep **`ptyserial-launch.sh`** pattern exporting **`ANDROID_USB_SERIAL_RUN_DIR`** and **`ANDROID_USB_SERIAL_MANAGER_SOCK`** with **absolute paths** under canonical runtime dir.

---

## 11. KEEP / INSTALL / ARCHIVE / REVIEW matrix

| Artifact | KEEP | INSTALL | ARCHIVE | REVIEW |
|----------|------|---------|---------|--------|
| `~/experiments/a8-manager-20261231` | ✓ | | ✓ (baseline) | |
| `~/experiments/a7-manager-20261231` | | | ✓ | |
| `~/experiments/serialusb-a4t` | ✓ (until H3) | → `~/.local` | ✓ | |
| `~/packages/builtin/tools/*` | ✓ | | | |
| `~/git/codeblocks-macos` | ✓ | → optional `$PREFIX` package later | | |
| `~/arduino-cli` source | | | | ✓ (relocate to ~/git) |
| `~/arduino-cli/arduino-cli` binary | | ✓ | | |
| M1 experiment trees | | | ✓ | |
| `Termux-serial-tty` dirty tree | ✓ | | | ✓ reconcile |
| `$HOME/*.json` indexes | | ✓ → packages | | ✓ |
| `~/go`, `~/.cache` | | | | ✓ |
| APKs in `$HOME` | | | | ✓ |
| `mathis/` | ✓ (user) | | | |

---

## 12. H1–H5 migration plan (do not execute in A8-H)

### H1 — Inventory and dependency mapping

| | |
|--|--|
| **Preconditions** | A8-H plan approved |
| **Operations** | Export this inventory; `grep -r` scripts on tablet + host for `experiments`, `arduino-cli`, `packages`; document APK receiver path |
| **Verification** | Dependency graph covers A4-T, A6–A8, Arduino CLI, C::B |
| **Rollback** | N/A (read-only) |
| **Risks** | Missed path in APK hardcoding |

### H2 — Canonical layout and configuration decisions

| | |
|--|--|
| **Preconditions** | H1 complete; user answers §16 |
| **Operations** | Write `arduino-cli.yaml` template; `env.sh` for Android USB serial; choose install prefix (`~/.local` vs `$PREFIX`) |
| **Files** | `~/.config/arduino-cli/arduino-cli.yaml`, `~/.config/android_usb_serial/env.sh` |
| **Verification** | `config dump --config-file` shows all directories from any cwd |
| **Rollback** | Keep old yaml in `ARCHIVE/` |

### H3 — Controlled installation of working components

| | |
|--|--|
| **Preconditions** | H2; pinned versions manifest |
| **Operations** | Clone missing repos to `~/git/`; build/install manager, bridge, serialusb-list; install `arduino-cli` to bin; **do not** move `~/packages` hierarchy |
| **Preserve** | A8 experiment tree untouched until H5 pass |
| **Verification** | Binaries on PATH; manager starts in **new** run dir; Arduino finds builtin tools |
| **Rollback** | Restore previous binaries from `experiments/a8-*` backups; revert env.sh |

### H4 — Archival and cleanup of experiments

| | |
|--|--|
| **Preconditions** | H3 + partial H5 |
| **Operations** | `tar` or `mv` to `~/experiments/ARCHIVE/`; dedupe indexes; optional `go clean -modcache` (**user approval**) |
| **Verification** | No active script references archived paths |
| **Rollback** | Restore from ARCHIVE tarballs |

### H5 — Full regression validation

| | |
|--|--|
| **Preconditions** | H3–H4 |
| **Operations** | Execute matrix §13 |
| **User involvement** | CPX USB tests |
| **Rollback** | H3 binary restore + H2 config restore |

---

## 13. Regression acceptance matrix (post-migration)

| Area | Tests | Unattended? |
|------|-------|-------------|
| **A. Termux** | `echo $PATH`; `command -v` manager, cli, ptyserial; `ldd` key binaries | Yes |
| **B. Arduino CLI** | `arduino-cli version`; `config dump --config-file` from `/tmp`; builtin tool paths under `~/packages`; core list / compile (when cores installed) | Mostly |
| **C. A4-T** | `serialusb-list`; RUN_COMMAND round-trip; CPX VID/PID; empty bus | CPX / APK |
| **D. A6** | Singleton lock; PING; GET_STATUS; Stage 1 classification | Yes |
| **E. A7** | `provision=true`; USB dialog; `termux-usb -r -e`; bridge launch | **User CPX** |
| **F. A8** | REGISTER_BRIDGE; BRIDGE_READY; `pty_active`; LIST_PORTS `/dev/pts/N`; unplug; liveness | **User CPX** |
| **G. Preservation** | No IPC v1 schema change; no usb_enumeration v1 change; Termux:API still works | Mixed |

**G1-R** remains **OPEN** for GOOBYE/SHUTDOWN_BRIDGE evidence, restart/adoption, SIGTERM identity — do not close in migration sign-off alone.

---

## 14. Rollback and recovery strategy

1. **Binary rollback:** Keep checksum-stamped copies of last-known-good (`md5` above for A8 manager/ptyserial).
2. **Config rollback:** Versioned `arduino-cli.yaml` and `env.sh` in `~/experiments/ARCHIVE/config-snapshots/`.
3. **Arduino data:** Copy entire `~/packages` before H3/H4 (`tar czf packages-pre-migration.tgz`).
4. **Git:** No `git clean` on tablet; relocation uses new clone leaving old path until H5.
5. **A4-T:** Retain `serialusb-a4t` tree until APK updated and verified.

---

## 15. A11 installation contract (normative)

A8-H establishes the **installation contract** that **A11** (Code::Blocks Arduino wizard provisioning) **must implement**. A11 reproduces this layout on a **clean Termux** install. **Do not implement wizard steps during A8-H.**

### 15.1 Layout

| Rule | Requirement |
|------|-------------|
| **Source** | All Git-derived checkouts under **`~/git/`** only |
| **Arduino data** | Package indexes, cores, libraries, **`inventory.yaml`**, and **`builtin/tools/`** under a single Arduino CLI data root (**`~/packages`** today); hierarchy unchanged |
| **Executables** | Installed paths **independent** of `~/experiments/`; optional **`~/.local/bin`** or documented `$PREFIX` location |
| **Runtime** | Deterministic **`~/.android_usb_serial/run`** (socket, lock, pid) and **`state/`** unless user overrides via env |
| **Config** | Single absolute **`arduino-cli.yaml`**; shell snippet sourced by wizard/launcher — **no cwd-relative** config or inventory |

### 15.2 Package discovery

Arduino CLI **must** discover installed packages, platforms, libraries, and builtin tools when:

- Invoked from any cwd
- `arduino-cli` executable is on PATH or explicitly called
- Source trees under `~/git/` are absent or moved

**Mechanism (minimum):** `directories.data` and `directories.user` set in config file **or** `ARDUINO_DIRECTORIES_DATA` / `ARDUINO_DIRECTORIES_USER`; plus `--config-file` or `ARDUINO_CLI_CONFIG_FILE`.

### 15.3 Dependencies and patches

| Component | Manager |
|-----------|---------|
| Termux `.deb` packages | `pkg install` (clang, make, python, git, …) |
| Arduino CLI | Build from pinned `~/git/arduino-cli` commit |
| Builtin tools | Build from pinned `~/git/arduino-*` commits; **install** into `~/packages/builtin/tools/<tool>/<version>/` |
| **serial-discovery@1.5.2** | **A9** Android patch before A11 pins discovery |
| **ctags@5.8-arduino12** | **Regex patch** (M1-M) pinned in manifest |
| android_usb_serial | Build from pinned `~/git/android_usb_serial` commit |

### 15.4 Provisioning behavior (A11)

| Property | Requirement |
|----------|-------------|
| **Repeatable** | Same manifest → same paths and versions |
| **Idempotent** | Re-run detects existing installs; skips or upgrades per policy |
| **Detect & preserve** | Existing `~/packages`, config, and binaries retained unless **explicit upgrade** flag |
| **Order** | Documented: Termux deps → dirs → Arduino data dirs → builtin tools → CLI binary → USB stack → C::B paths |
| **Rollback** | Failed step restores previous binaries/config/`packages` tarball per §14 |
| **Wizard integration** | Sets env, paths, and optional autostart for manager; does **not** embed experiment paths |

### 15.5 Integration points for A9

- Patched **serial-discovery** installs beside other builtins under `~/packages/builtin/tools/serial-discovery/1.5.2/`
- Discovery uses **stable manager socket** (`ANDROID_USB_SERIAL_MANAGER_SOCK` or default under `~/.android_usb_serial/run/`)
- No dependency on `~/experiments/*` for production discovery

---

## 16. Open questions (user decisions)

1. **Install prefix:** `~/.local/bin` vs `$PREFIX/bin` vs hybrid for wizard-managed binaries?
2. **Go module cache:** Is `~/go` (~585M) acceptable on tablet or should A11 set `GOMODCACHE` under `~/.cache`?
3. **Duplicate CLI `inventory.yaml`:** Which installation id is authoritative — root `$HOME` or `~/packages`?
4. **Termux-serial-tty vs android_usb_serial/bridge:** Archive fork after merge or keep both?
5. **APK update policy:** When to change fixed `serialusb-receiver` path vs keep experiment path permanently?
6. **Manager autostart:** systemd-like Termux service vs manual vs C::B launch only?
7. **Platform cores:** Where to store Adafruit SAMD cores once installed (under `~/packages` — confirm)?

---

## 17. Actions NOT performed (A8-H)

- No delete, move, rename, chmod, or symlink changes on tablet
- No `pkg install` / `pkg upgrade` / uninstall
- No `git clone`, `fetch`, `pull`, `commit`
- No Arduino CLI config or index mutation
- No builds, tests, or `provision=true`
- No process start/stop; no USB authorization triggered
- No APK install/uninstall
- No migration scripts executed
- **No git commit** in `codeblocks-macos`

---

## Evidence log (selected)

| Conclusion | Method |
|------------|--------|
| `$HOME` 1.6G | `du -sh $HOME` |
| Builtin tool versions/paths | `ls ~/packages/builtin/tools/*/*` |
| Config cwd hazard | `cd /tmp && arduino-cli config dump` → inventory permission error |
| Directories need env | `ARDUINO_DIRECTORIES_DATA=$HOME/packages arduino-cli config dump` |
| A8 binary checksums | `md5sum` on manager + ptyserial |
| Git under ~/git | `git status` in each repo |
| Partial android_usb_serial | `ls ~/git/android_usb_serial` → scripts only |
| No manager running | `ps -ef` grep |

---

*End of A8-H planning document.*