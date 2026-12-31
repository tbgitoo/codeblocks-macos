# A8-H — Termux environment consolidation and cleanup planning

**Status:** PLANNING ONLY (no migration, no tablet mutations, no commits from this task).  
**Tablet:** `ssh android-tablet`, Termux aarch64, `$HOME=/data/data/com.termux/files/home`.  
**Inspection window:** 2026-12-31 (read-only SSH + local repo reads).

**Document control (2026-12-31):** Final planning corrections — migration sequence **H4-A → H5 → H4-B**; generated test artifact policy (§10A.2). **Arduino CLI data-root regression** — root cause established ([investigation report](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md)): **`directories.data` = parent of `packages/`** (`$HOME`), not `$HOME/packages`; **H3 gate remains OPEN** until runtime validation with corrected absolute config; **no operational changes** in A8-H. Prior entry: H3 gate + test organization (§10A, §12, §15.6–15.7).

**Document control (2026-12-31, H5 hardware):** Tablet **H5** USB stack items **A4-T**, **A8 interactive**, and **A8 coordinated** multi-cycle — **USER-VERIFIED PASS** under production **`~/.local/bin`** + **`~/.android_usb_serial`** (detail §12 **H5 record**; mirror [active plan H5](versioning_plan_v5_0A.md#h5--regression-status)). **H5 sign-off** still **blocked** on **§12 H3** builtin-tool gate (8 criteria) and **H4-B** not started.

**Normative for A11:** Directory conventions, **test organization**, and provisioning rules in [§15 — A11 installation contract](#15-a11-installation-contract-normative) and [§10A — Test organization contract](#10a-test-organization-contract-normative-for-a11) are the **Code::Blocks Arduino wizard provisioning contract** on Android/Termux. A11 implements; A8-H does not.

---

## 1. Executive summary

The tablet hosts a **working but sprawled** Android Arduino stack: verified **A4-T** transport, **A6–A8** manager/bridge milestones in isolated experiment trees, a **native Code::Blocks** build under `~/git/codeblocks-macos`, **Arduino CLI** built from `~/arduino-cli` with **ARM64 builtin tools** under `~/packages/builtin/tools/`, and ~**45 MiB** of milestone experiments plus large **Go** (~585 MiB) and **cache** (~358 MiB) footprints.

**Fixed decisions (already made):**

| Decision | Requirement |
|----------|-------------|
| Git-derived source | Ultimately under **`~/git/`** only |
| Arduino package data | **Installed tree** under **`~/packages/`** (`PackagesDir()` = **`directories.data`/packages`**); **`directories.data` = `$HOME`** (not `$HOME/packages`); **not** merged into `~/git/` |
| Source vs install | Separate trees; no permanent installs from `~/experiments/` |
| Verified baselines | **Preserve** `~/experiments/a7-manager-20261231/`, `~/experiments/a8-manager-20261231/`, A4-T tree |
| Cleanup | **Evidence-based** classification only; no silent deletes |
| **Test organization** | Single fixture tree **`tests/fixtures/usb_enumeration/`**; cross-component tablet tests under **`tests/integration/tablet/`**; **no** committed `*_test` binaries; **no** empty **`bridge/tests/`** — see [§10A](#10a-test-organization-contract-normative-for-a11) |
| **Test migration cutover** | **Preserve** current paths and duplicated fixtures until **H5** passes; destructive hygiene only in **H4-B** after explicit user approval (§10A.4, §12) |
| **Migration sequence** | **H1 → H2 → H3 → H4-A → H5 → H4-B** — **H4-B** does **not** run if **H5** fails |

**Highest-risk migration dependencies:**

1. **Arduino CLI configuration** — On Android, default **`directories.data` = `"."`** is **cwd-relative**; historical success from **`$HOME`** is valid but **wizard provisioning** needs **absolute `directories.data` = target `$HOME`** (§5.5, §15). **`ARDUINO_DIRECTORIES_DATA=$HOME/packages`** mis-set the data root (investigation).
2. **A4-T RUN_COMMAND** — APK/receiver path tied to **`~/experiments/serialusb-a4t/serialusb-receiver`** (fixed; standardize in H3, not during A8-H).
3. **Manager runtime** — Production README default `~/.android_usb_serial/run/` vs A8 verified layout **`~/experiments/a8-manager-20261231/run/`** + **`ptyserial-launch.sh`** env for Termux:API callbacks.
4. **Missing full `android_usb_serial` Git checkout on tablet** — `~/git/android_usb_serial` is **scripts-only**; canonical source lives on host + experiment rsync trees (**H3** must clone/sync full repo to `~/git/android_usb_serial`).
5. **Arduino CLI builtin-tool discovery** — **Regression cause established** (2026-12-31 investigation): probe **`ARDUINO_DIRECTORIES_DATA=$HOME/packages`** shifted lookup to **`$HOME/packages/packages/builtin/tools/`**, so CLI missed installed ARM64 tools and attempted downloads (**`no versions available for the current OS`** is secondary). **Five M1 builtins not shown defective.** **H3 gate OPEN** until **runtime** validation with corrected config (§12); **A9** may proceed in isolation; **A11** must not claim reproducible provisioning until gate **PASS** (§15.7).

**Ready for implementation?** **Yes, for staged migration (H1–H5)** after user resolves remaining open questions in §16 (test organization **closed** 2026-12-31). **No operational work** was performed in A8-H.

---

## 2. Current Termux environment inventory

### 2.1 Top-level `$HOME` (discovered)

**Command:** `ssh android-tablet 'ls -la $HOME; du -sh $HOME $HOME/*'`

| Path | Type | Size (approx.) | mtime (observed) | Purpose / milestone | Active config? | Disposition | Confidence |
|------|------|----------------|------------------|---------------------|----------------|-------------|------------|
| `~/git/` | dir | **417M** | — | Git checkouts (C::B, Termux-serial-tty, partial android_usb_serial) | Yes (build/run) | **KEEP** + complete android_usb_serial | High |
| `~/go/` | dir | **585M** | — | Go toolchain/module cache (arduino-cli build) | Build-time | **REVIEW** (cache policy) | Medium |
| `~/arduino-cli/` | dir | **128M** | — | Arduino CLI **source + built binary** | Yes | **INSTALL** binary later; **migrate source → ~/git/arduino-cli** | High |
| `~/packages/` | dir | **22M** | Dec 31 | **`PackagesDir()`** — builtin tools, optional indexes/inventory under data root | **Yes** | **KEEP** (M1 layout; do **not** set as `directories.data`) | High |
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
| `~/inventory.yaml` | file | 108 B | Dec 28 | **`inventory.yaml`** when **`directories.data` = `$HOME`** | **Yes** | **KEEP**; not builtin-tool registration | High |
| `~/packages/inventory.yaml` | file | 4K | — | Separate install identity when data root was **`$HOME/packages`** (probe) | **Yes** | **KEEP** until migration understands roles; **no merge for discovery** | Medium |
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
| `~/.cache` | 358M | Investigate before cleanup (**H4-B**, after **H5**) |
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
3. **Rollback:** keep experiment trees read-only **ARCHIVE** until **H5** passes; destructive cleanup only in **H4-B**.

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

### 5.3 Configuration discovery (tablet probes — historical)

| Test | Command / condition | Result |
|------|---------------------|--------|
| Cwd-relative default | `cd /tmp && ~/arduino-cli/arduino-cli config dump` | **Error:** `invalid path writing inventory file: inventory.yaml permission denied` — **`directories.data` default `"."`** on Android → `/tmp` |
| Explicit config file | `arduino-cli config dump --config-file $HOME/arduino-cli.yaml` | Dumps **board_manager** only (no `directories:` in yaml) |
| **Mis-set probe (regression)** | `ARDUINO_DIRECTORIES_DATA=$HOME/packages` + dump | `directories.data` → **`$HOME/packages`** → **`PackagesDir()` = `$HOME/packages/packages`** — **incorrect** |
| From `~/git/codeblocks-macos` cwd | Same mis-set env | Same incorrect data root |
| `~/.arduino15` | `test -d` | **Absent** (Android default is **`"."`**, not Linux `.arduino15`) |

**Established semantics (2026-12-31 investigation — not re-proven at runtime in this task):**

Arduino CLI appends **`packages`** to **`directories.data`**. Correct layout preserves M1 installs:

| Field | Correct (M1 + working baseline) | Incorrect (A8-H probe) |
|-------|--------------------------------|------------------------|
| **`directories.data`** | **`$HOME`** | **`$HOME/packages`** |
| **`PackagesDir()`** | **`$HOME/packages`** | **`$HOME/packages/packages`** |
| **Builtin scan path** | **`$HOME/packages/builtin/tools/`** | **`$HOME/packages/packages/builtin/tools/`** (empty) |

**Conclusions for A11 (update prior §5.3 text):**

1. **`--config-file`** (or `ARDUINO_CLI_CONFIG_FILE`) at a stable absolute path (e.g. `~/.config/arduino-cli/arduino-cli.yaml`).
2. Set **`directories.data`** to the **target Termux `$HOME`** (absolute, derived at provision time — **do not** hardcode one device’s full path in the plan).
3. **Do not** set **`directories.data`** or **`ARDUINO_DIRECTORIES_DATA`** to **`$HOME/packages`**.
4. **Do not require** **`ARDUINO_DIRECTORIES_*`** env overrides if yaml provides absolute **`directories.data`**.
5. **`inventory.yaml`** lives at **`{directories.data}/inventory.yaml`**; it records **installation identity**, not builtin-tool registration — see §5.5.
6. Index JSON placement under **`$HOME/`** vs **`$HOME/packages/`** remains **REVIEW** for coherence when **`directories.data = $HOME`** (both are under the data root).

### 5.4 Board list / discovery (read-only probe)

**Regression probe command (mis-set data root — documents failure mode only):**

```bash
ARDUINO_DIRECTORIES_DATA=$HOME/packages ARDUINO_DIRECTORIES_USER=$HOME/packages \
  ~/arduino-cli/arduino-cli board list --config-file $HOME/arduino-cli.yaml
```

**H3 / A11 validation** must use **`directories.data` = target `$HOME`** (§5.5), not the env values above.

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

- **`config dump`** reported **`directories.data` / `user`** → `~/packages` (i.e. **`PackagesDir()` → `~/packages/packages`** — misconfiguration).
- **`board list`** re-downloaded library/package indexes, then attempted **`Downloading missing tool builtin:serial-discovery@1.5.2`** (and **serial-monitor**, **ctags**, …) and failed with **`no versions available for the current OS`** — despite ARM64 binaries already present under **`~/packages/builtin/tools/`** (22M tree).

**Implication of second probe:** Mis-set **`directories.data`** caused **missing-tool** classification and download attempts. **`no versions available for the current OS`** follows because the index has **no `android/arm64` flavors** for official builtins — expected when filesystem recognition fails. **Not** evidence that installed ARM64 binaries are defective.

**Affected builtin tools (unchanged on disk):** **serial-discovery@1.5.2**, **serial-monitor@0.15.0**, **mdns-discovery@1.1.0**, **dfu-discovery@0.1.2**, **ctags@5.8-arduino12** under **`~/packages/builtin/tools/`** (§6).

### 5.5 Historical baseline vs A11 deterministic configuration

| Mode | `directories.data` | cwd | Resolves to | Suitability |
|------|-------------------|-----|-------------|-------------|
| **A — Historical working** | Default **`"."`** on Android | **`$HOME`** | **`PackagesDir()` → `$HOME/packages`** | **Valid** when CLI run from **`$HOME`** (user-reported serial-discovery **START_SYNC**) |
| **B — A11 / wizard target** | **Absolute target `$HOME`** in yaml | **Any** | Same **`$HOME/packages`** tree | **Required** for Code::Blocks (no cwd dependence) |

Mode **A** is **not broken**; it is **insufficient alone** for wizard launches from arbitrary project directories. Mode **B** is an **explicit representation of the same upstream layout**, not a new package hierarchy.

**Preferred yaml fragment (values filled at provision time from target `$HOME`):**

```yaml
directories:
  data: <absolute Termux HOME>
```

**Inventory (investigation):** **`~/inventory.yaml`** and **`~/packages/inventory.yaml`** reflect **different effective data roots** (separate **installation.id**). They **do not** register the five builtin tools. **Do not merge** inventories to fix discovery; **preserve both** until migration/H4-A classifies roles. **Do not** document installation secrets.

**Reference:** [versioning_plan_v5_0A_arduino_cli_discovery_investigation.md](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md).

---

## 6. Arduino package and builtin-tool layout

**Arduino CLI data root (`directories.data`):** **`$HOME`** (parent of the installed package tree). **`PackagesDir()`** = **`$HOME/packages`**.

**Do not** equate **`~/packages/`** with **`directories.data`**.

**Installed package tree (inspected — preserve location):**

```
~/packages/                    # PackagesDir() when directories.data = $HOME
  inventory.yaml               # optional; may also exist at $HOME/inventory.yaml (§5.5)
  package_index.json           # may also exist at $HOME/ (REVIEW)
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

**Do not install/uninstall APKs in A8-H.** Classify in **H4-A** with SerialUSBManager release policy.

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
| Arduino data | **`directories.data` = `$HOME`** → **`~/packages/`** | Mis-set env **`ARDUINO_DIRECTORIES_DATA=$HOME/packages`** caused regression (§5) |
| C::B binary | `~/git/codeblocks-macos/src/src/codeblocks` | `launch-codeblocks.sh` |

**Processes not to start in planning:** `provision=true`, `termux-usb -r -e` with CPX attached.

---

## 9. Duplicate and obsolete artifact candidates

| Candidate | Evidence | Risk if removed | Classification |
|-----------|----------|-----------------|----------------|
| Duplicate `inventory.yaml` (`$HOME` vs `~/packages`) | Separate **installation.id** per data-root history | **Not** builtin-tool registration | **KEEP** both until migration; **REVIEW** consolidation separately from discovery — **no merge prerequisite** for H3 gate |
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
  android_usb_serial/                     # full repo (future); see §10A for test layout
    manager/tests/                        # manager unit + manager-scoped integration (sources only)
    SerialUSBManager/app/src/test/        # Android JVM unit tests (sources; fixtures → shared tree)
    tests/fixtures/usb_enumeration/       # canonical shared usb_enumeration v1 JSON (A5/A6-C + Gradle)
    tests/integration/tablet/             # cross-component interactive tablet tests (post-H3)
    scripts/                              # A4-T operational helpers (not test suites)
    manager/scripts/                      # deployment/launch wrappers only (not tablet integration tests)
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

$HOME/                                      # directories.data (DECISION 2) — NOT ~/packages
  inventory.yaml                            # {directories.data}/inventory.yaml (install identity)
  package_index.json                        # under data root (tablet also has copies — REVIEW)
  library_index.json
  packages/                                 # PackagesDir() — installed cores/tools
    builtin/tools/...                       # M1 ARM64 builtins (unchanged paths)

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

## 10A. Test organization contract (normative for A11)

Reusable **test source** lives **alongside the component it exercises**, except **shared `usb_enumeration` fixtures** (single repo-root tree). **Operational** deploy helpers stay under each component’s **`scripts/`**. **Cross-component** interactive tablet tests live under **`android_usb_serial/tests/integration/tablet/`** (relocation during **H3**; sources still under **`manager/scripts/`** until cutover — §10A.4).

### 10A.1 Canonical locations

| Component | Test sources | Shared / cross-component assets | Operational utilities (not test suites) |
|-----------|--------------|--------------------------------|----------------------------------------|
| **Manager** | `android_usb_serial/manager/tests/` | Consumes **`tests/fixtures/usb_enumeration/`** | `android_usb_serial/manager/scripts/` |
| **Bridge** | *(none today)* — add **`bridge/tests/`** only when bridge-specific regression tests exist | — | `bridge/` Makefile, `examples/` |
| **SerialUSBManager (Android)** | `SerialUSBManager/app/src/test/` (Java sources + harness) | Consumes **`tests/fixtures/usb_enumeration/`** via Gradle test resources (§10A.5) | Gradle/APK build; not fixture JSON under `app/src/test/resources/fixtures/` after cutover |
| **Cross-component** | `android_usb_serial/tests/integration/tablet/` | — | Repo-root `android_usb_serial/scripts/` (**`serialusb-list`**, receiver, A4-T docs) |
| **Shared fixtures** | — | **`android_usb_serial/tests/fixtures/usb_enumeration/*.json`** | — |
| **C::B host smoke** | Out of scope — `codeblocks-macos/android/` when present | — | — |

**Manager-scoped “integration”** tests (e.g. **A6-A** exercising lock + socket without USB) remain in **`manager/tests/`** — they do not use **`tests/integration/`**.

**Do not** create an empty **`bridge/tests/`** directory as a placeholder; introduce the tree with the first maintained bridge regression test.

### 10A.2 Test artifact policy

| Class | Description | In Git? | In source checkout working tree? | In wizard runtime / `~/.local` install? |
|-------|-------------|---------|-----------------------------------|----------------------------------------|
| **A** | Test **sources**, shared fixtures, mock launchers, integration script **sources** | **Yes** | Yes (under **`manager/tests/`**, **`app/src/test/`**, **`tests/fixtures/usb_enumeration/`**, **`tests/integration/tablet/`** after H3 — **relocation planned, not done in A8-H**) | **No** (dev checkout only) |
| **B** | **Generated** test binaries and build products | **No** | **May** exist locally after **`make all`** / **`make test`** (e.g. **`manager/bin/manager_*_test`**, **`manager/build/*.o`**, **`manager/bin/mock_g1r_bridge`**) — prefer ignored paths; **`manager/Makefile` today emits to `bin/`** | **No** — **must not** ship in normal provisioning |
| **C** | Execution **logs** and ephemeral runtime state | **No** | Avoid under **`~/git/`** | **No** |
| **D** | Historical experiment evidence | Archive, not maintained tests | **`~/experiments/ARCHIVE/`** (**H4-A**) | **No** |

**Normative (class B):** Generated test artifacts **may** reside in ignored build directories (or ignored paths under a source checkout). They **must not** be **tracked by Git**, included in **normal wizard runtime installation**, required as **prebuilt** inputs for offline testing, or installed into **production executable directories** (`~/.local/bin`, `$PREFIX/bin`, etc.). Offline Termux regression uses canonical **sources** only: **`export TMPDIR=$PREFIX/tmp`** then **`make clean all test`** (§10A.3).

**Examples (observed):** class **B** — `manager/build/*.o`, **`manager/bin/manager_*_test`** *(some tracked today — untrack in **H4-B** only)*, `SerialUSBManager/app/build/test-results/`; class **C** — `~/experiments/*/a*-interactive-*.log`, `provision_launcher_last.log`; class **D** — `scripts/a4t-runcommand-probe`, `main/.../experiment/A4t*Probe*.java`.

Only **A** belongs in the default Git tree. **B** must be reproducible via **`make test`** / **`gradlew test`** without prebuilt `*_test` in the clone. **C** must not pollute **`~/git/`** or install prefixes. **D** is preserved under **`~/experiments/ARCHIVE/test-evidence/`** in **H4-A** without deleting maintained tests.

### 10A.3 Developer regression commands (reproducible)

| Scope | Command | Host | Tablet |
|-------|---------|------|--------|
| **Manager A6–A8 + G1-R (host)** | `cd android_usb_serial/manager && make clean all test` | **Required** | **Required** after H3 clone (`TMPDIR=$PREFIX/tmp`) |
| **Manager subset** | `make test-a6a` … `make test-g1r` | Same | Same |
| **Android A4-T / A5** | `cd SerialUSBManager && ./gradlew :app:testDebugUnitTest` | **Required** | Optional (slow); host JVM sufficient for classifier/transport |
| **A4-T operational smoke** | `scripts/serialusb-list` (built receiver path per A4-T) | N/A | CPX / empty bus |
| **A7 interactive** | `bash tests/integration/tablet/a7-interactive-provision-test.sh` *(after H3)* | N/A | **CPX + USB permission**; isolated `run-interactive/` |
| **A8 interactive** | `bash tests/integration/tablet/a8-interactive-bridge-test.sh` *(after H3)* | N/A | **CPX**; `A8_PREP_ONLY=1` for non-provision checks |
| **A8 coordinated** | `bash tests/integration/tablet/a8-coordinated-plug-test.sh` *(after H3)* | N/A | **CPX**; SSH-friendly **15s** countdowns per cable action; default **2** plug rounds (**empty → plug → unplug → plug → unplug**); optional **`A8_COORD_COUNTDOWN_SEC`**, **`A8_COORD_PLUG_ROUNDS`** |
| **G1-R interactive** | `bash tests/integration/tablet/g1r-interactive-lifecycle-test.sh <mode>` *(after H3)* | N/A | **CPX**; one `provision=true` per invocation |

**Offline tablet regression:** no prebuilt `*_test` in Git and none required in clone — from **`~/git/android_usb_serial/manager`**, **`export TMPDIR=$PREFIX/tmp`**, then **`make clean all test`** (builds then runs **`bin/manager_*_test`** in the working tree only).

Document commands in **`manager/README.md`** and v5.0A after **H5** cutover. Until then, §10B.4 **current** paths remain valid.

### 10A.4 Migration cutover (preserve until validated)

**A8-H performs no relocation** — paths below are **planned** for **H3** onward only.

Until **H5** completes successfully:

1. **Do not delete** existing tests, scripts, or duplicated fixture trees (`manager/tests/fixtures/`, `app/src/test/resources/fixtures/`).
2. **Implement** canonical layout (**§10A.1**, **§10A.5**) in **H3**; exercise **`make test`** and **`testDebugUnitTest`** during **H3** self-check and fully in **H5**.
3. **Do not remove** duplicates, untrack binaries, or drop superseded script copies until **H4-B** after **H5** pass and **explicit user approval** (§12). **H4-A** archives evidence **without** deleting maintained sources.
4. **Verified A7/A8 experiment baselines** (`~/experiments/a7-manager-20261231/`, `~/experiments/a8-manager-20261231/`) remain preserved through **H4-A** and **H5**; **H4-B** must not remove archived rollback evidence.

### 10A.5 Shared fixture tree — target layout and build changes (implement in H3)

**Canonical path:** `android_usb_serial/tests/fixtures/usb_enumeration/` — the five existing **`usb_enumeration_*_v1.json`** files (move/consolidate from today’s duplicate trees; byte-identical content).

| Consumer | Current fixture path | Planned change |
|----------|---------------------|----------------|
| Manager **A6-C+** C tests | `manager/tests/fixtures/` | **`manager/Makefile`**: define **`REPO_FIXTURES`** `:= $(abspath ../tests/fixtures/usb_enumeration)` (or `$(CURDIR)/../tests/...`); export **`ANDROID_USB_SERIAL_FIXTURE_DIR`** in **`test`** target; update **`a6c_stage1_test.c`**, **`a7_provision_test.c`**, **`a8_bridge_test.c`**, **`g1r_lifecycle_test.c`** to resolve fixtures via env (fallback to legacy `tests/fixtures` until H5); **`mock_serialusb_*.sh`**: **`cat "$FIXTURE_DIR/usb_enumeration_cpx_application_v1.json"`** with **`FIXTURE_DIR`** from env |
| **`mock_serialusb_cpx.sh` / `mock_serialusb_empty.sh`** | `tests/fixtures/` relative | Same **`ANDROID_USB_SERIAL_FIXTURE_DIR`** / repo-relative default |
| Gradle JVM tests | `app/src/test/resources/fixtures/` | **`SerialUSBManager/app/build.gradle`**: add test resource dir pointing at repo root, e.g. **`sourceSets.test.resources.srcDirs += file("${rootDir}/../tests/fixtures/usb_enumeration")`** (adjust relative path from **`app/`** module to **`android_usb_serial/tests/fixtures/usb_enumeration`**); update **`FixtureSupport.java`** to load from classpath root names unchanged; **delete** duplicated JSON under **`app/src/test/resources/fixtures/`** only in **H4-B** (after **H5**) |
| Docs / v5.0A | References to both trees | Point at **`tests/fixtures/usb_enumeration/`** after cutover |

**Verification:** One edit to shared JSON must affect both **`make test`** (manager) and **`./gradlew :app:testDebugUnitTest`** without copying files.

---

## 10B. Existing test inventory (host repo `android_usb_serial`)

**Inspection:** 2026-12-31 — sister repo at host `~/git/android_usb_serial` (not vendored inside `codeblocks-macos`). **No files moved** in A8-H.

### 10B.1 Manager — unit and manager-scoped integration (canonical: `manager/tests/`)

| Artifact | Type | Milestone | Hardware | Notes |
|----------|------|-----------|----------|-------|
| `tests/a6a_integration_test.c` → `bin/manager_a6a_test` | Unit / integration (temp run dir) | **A6-A** | No | Tests **A–L**; `ANDROID_USB_SERIAL_RUN_DIR` override |
| `tests/a6b_ipc_test.c` → `bin/manager_a6b_test` | Unit (IPC client) | **A6-B** | No | Tests **A–Q** with `test_common` |
| `tests/a6c_stage1_test.c` → `bin/manager_a6c_test` | Unit (Stage 1 + classifier) | **A6-C** | No | Fixtures: **`manager/tests/fixtures/`** today → **`tests/fixtures/usb_enumeration/`** (§10A.5); mock `serialusb-list` scripts |
| `tests/a7_provision_test.c` → `bin/manager_a7_test` | Unit (provision + mock launcher) | **A7** | No | `ANDROID_USB_SERIAL_PROVISION_LAUNCHER` → `mock_provision_launcher.sh` |
| `tests/a8_bridge_test.c` → `bin/manager_a8_test` | Unit (+ in-process manager socket) | **A8** | No | Mock serialusb + **REGISTER_BRIDGE** / **BRIDGE_READY** path |
| `tests/g1r_lifecycle_test.c` → `bin/manager_g1r_test` | Unit (lifecycle / shutdown) | **G1-R** | No | Spawns manager + `mock_g1r_bridge`; **SKIP_IDENTITY** on macOS |
| `tests/mock_g1r_bridge.c` → `bin/mock_g1r_bridge` | Mock bridge | **G1-R** | No | Built by `make all` |
| `tests/test_common.c`, `test_common.h` | Shared harness | **A6-B+** | No | |
| `tests/mock_provision_launcher.sh` | Mock launcher | **A7** | No | Replaces `termux-usb` in tests |
| `tests/mock_serialusb_empty.sh`, `mock_serialusb_cpx.sh` | Mock **serialusb-list** | **A6-C+** | No | `ANDROID_USB_SERIAL_SERIALUSB_LIST` |
| `tests/fixtures/usb_enumeration_*.json` (5 files) | Fixtures *(legacy location)* | **A5/A6-C** | No | **Planned migrate** to **`tests/fixtures/usb_enumeration/`** (§10A.5); remove duplicates **H4-B** only |

**Build system:** `manager/Makefile` — targets `TEST_A6A` … `TEST_G1R`, `MOCK_G1R_BRIDGE`; `test` runs all seven binaries.

### 10B.2 SerialUSBManager — JVM unit tests (canonical: `app/src/test/`)

| Artifact | Type | Milestone | Count / role |
|----------|------|-----------|----------------|
| `CdcAcmClassifierTest`, `UsbEnumerationJsonParseTest` | Unit | **A5** | Classifier + parse vs fixtures |
| `UsbEnumerationJsonTest`, `EndpointMapperTest` | Unit | **G2** | Enumeration helpers |
| `SerialUsbResponseEnvelopeTest`, `RequestIdValidatorTest` | Unit | **A4-T** | Transport envelope policy |
| `FixtureSupport.java` | Harness | **A5** | Loads classpath fixtures → **`tests/fixtures/usb_enumeration/`** after Gradle change (§10A.5) |
| `app/src/test/resources/fixtures/usb_enumeration_*.json` (5 files) | Fixtures *(legacy location)* | **A5** | **Remove** in **H4-B** after **H5**; until then duplicate of manager set |
| `app/src/androidTest/.../ExampleInstrumentedTest.java` | Instrumented stub | Template | **Not** regression-critical; device package-name sanity only |

**Build system:** `./gradlew :app:testDebugUnitTest` (**32** JVM tests per v5.0A **A5**; **19** cited at **A4-T** closure — both refer to overlapping Gradle suites).

### 10B.3 Bridge

| Artifact | Type | Notes |
|----------|------|-------|
| *(none)* | — | **No** automated bridge regression suite today. **`examples/manager_ipc.c`** / **`ptyserial`** are production build paths, not tests. **`bridge/tests/`** is **not** created until the first bridge-specific regression test lands (§10A.1). |

### 10B.4 Reusable tests outside intended location (relocation plan only)

| Current path | Proposed path | Component tested | Dependencies | Hardware | Build / doc references to update |
|--------------|---------------|------------------|--------------|----------|----------------------------------|
| `manager/scripts/a7-interactive-provision-test.sh` | `tests/integration/tablet/a7-interactive-provision-test.sh` | **A7** manager + **termux-usb** + **ptyserial** | Built `manager/bin/android_usb_serial_manager`, `python3`, defaults to `~/experiments/serialusb-a4t/serialusb-list` and zombiefix **ptyserial** | **CPX**, USB permission UI | `manager/README.md` (line 70); [v5.0A A7 interactive](versioning_plan_v5_0A.md#a7-interactive-usb-test-tablet-terminal); H1 path grep |
| `manager/scripts/a8-interactive-bridge-test.sh` | `tests/integration/tablet/a8-interactive-bridge-test.sh` | **A8** register + **LIST_PORTS** + unplug | A8 experiment layout or env overrides; **`ptyserial-launch.sh`** wrapper | **CPX**; `A8_PREP_ONLY=1` needs no USB provision | [v5.0A A8](versioning_plan_v5_0A.md); default **`A8_EXPERIMENT_DIR`** |
| `manager/scripts/g1r-interactive-lifecycle-test.sh` | `tests/integration/tablet/g1r-interactive-lifecycle-test.sh` | **G1-R** shutdown / liveness / restart / unplug | Same stack as A8; **`G1R_EXPERIMENT_DIR`** | **CPX** per mode | New script (2026-12-31); G1-R matrix in v5.0A |
| *(new — integration only)* | `tests/integration/tablet/a8-coordinated-plug-test.sh` | **A8** multi-cycle plug/unplug + **`provision=true`** under production layout | **`~/.local/bin/android_usb_serial_manager`**, **`ptyserial-launch.sh`**, **`~/.android_usb_serial/{run,state}`**; host may drive via **`ssh android-tablet 'bash …'`** | **CPX**; USB Allow per plug round | Sister repo only (2026-12-31); **USER-VERIFIED PASS** — §12 H5 record |
| `manager/bin/manager_*_test`, `mock_g1r_bridge` *(tracked today)* | Working-tree **class B** — `manager/bin/` via **`make all`**; **not** production install | **A6–G1-R** | `make clean all test` | No | **H4-B**: `.gitignore` + untrack; until then may exist locally or in Git (legacy) |
| `manager/tests/fixtures/*.json` **and** `app/src/test/resources/fixtures/*.json` | **`tests/fixtures/usb_enumeration/*.json`** *(planned)* | **A5/A6-C** | §10A.5 Makefile + Gradle | No | Remove legacy dirs **H4-B** only |

**Stays in place (operational, not relocation):**

| Path | Role |
|------|------|
| `manager/scripts/a8-tablet-ptyserial-launch.sh` | Deploy **`ptyserial-launch.sh`** to experiment **`bin/`** — Termux:API env for isolated IPC |
| `scripts/serialusb-list`, `serialusb-receiver`, `README-a4t-production.md` | **A4-T** production transport (runtime, not test suite) |

### 10B.5 Interactive tablet validation (hardware-dependent)

| Script | Isolated runtime dirs | Default external binaries | User involvement |
|--------|----------------------|----------------------------|------------------|
| **A7** | `…/run-interactive`, `state-interactive` under parent of `manager/` | `~/experiments/serialusb-a4t/serialusb-list`, zombiefix **ptyserial** | Approve USB dialog; **`provision=true`** once per run |
| **A8** | `~/experiments/a8-manager-20261231/run`, `state` *(interactive script defaults)*; **coordinated script** uses **`~/.android_usb_serial`** | **`ptyserial-launch.sh`**, **`~/.local/bin/ptyserial`** | CPX attach/unplug; poll **GET_STATUS** / **LIST_PORTS** |
| **A8 coordinated** | **`~/.android_usb_serial/run`** + **`state`** (script starts/stops manager) | **`~/.local/bin/`** production install (manager, **ptyserial**, **ptyserial-launch.sh**) | Staged countdowns; **2×** plug→**`pty_active`**→unplug; same **`/dev/pts/2`** pattern per successful round (2026-12-31) |
| **G1-R** | `~/experiments/g1r-validation-20261231/` (override **`G1R_EXPERIMENT_DIR`**) | Same pattern as A8 | Mode-specific (**shutdown**, **liveness**, **restart**, **unplug**) |

These **must never** run from A11 default provisioning (§15.6). Logs are class **C** (§10A.2).

### 10B.6 Historical / experimental (not maintained regression suites)

| Path | Classification | Action |
|------|----------------|--------|
| `scripts/a4t-runcommand-probe` | **D** — A4 transport POC | Archive; not part of `make test` / Gradle |
| `scripts/a4t-runcommand-receiver.sh` | **D** | Superseded by **`serialusb-receiver`** |
| `SerialUSBManager/.../experiment/A4tRunCommandDeliveryProbe.java` | **D** — pre-RUN_COMMAND probe | Keep in source as documentation or copy to **ARCHIVE** in **H4-A** (no delete) |
| `SerialUSBManager/.../experiment/A4tOrderedBroadcastProbeReceiver.java` | **D** | Same |
| Tablet `~/a4t-runcommand-probe`, `~/a4t-runcommand-receiver.sh` | **D** | [§2.1 inventory](#21-top-level-home-discovered) — **ARCHIVE** |
| `~/git/Termux-serial-tty` dirty **`pty.log`** | **C** | Not test source |

### 10B.7 Tablet / experiment copies (mirrors, not alternate canonical tests)

Milestone sandboxes (`~/experiments/a6*-manager-*/`, `a7-manager-20261231/`, `a8-manager-20261231/`) contain **rsync/deploy copies** of the same `manager/tests/` and scripts used for validation. After **H3**, regressions run from **`~/git/android_usb_serial`**; experiment trees become **ARCHIVE** evidence only (§4.3).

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

**Sequence:** **H1 → H2 → H3 → H4-A → H5 → H4-B**. **H4-B** runs only after **H5** passes and **explicit user approval**. If **H5** fails, roll back per §14 and **do not** start **H4-B**.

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
| **Preconditions** | H1 complete; user answers §16 (test layout **fixed** per §10A) |
| **Operations** | Write `arduino-cli.yaml` template; `env.sh` for Android USB serial; choose install prefix (`~/.local` vs `$PREFIX`) |
| **Files** | `~/.config/arduino-cli/arduino-cli.yaml`, `~/.config/android_usb_serial/env.sh` |
| **Verification** | `config dump --config-file` from **`/tmp`** shows **absolute** **`directories.data`** = target **`$HOME`** (→ **`PackagesDir()` = `$HOME/packages`**) |
| **Rollback** | Keep old yaml in `ARCHIVE/` |

### H3 — Controlled installation of working components

| | |
|--|--|
| **Preconditions** | H2; pinned versions manifest; §10A test layout **fixed** |
| **Operations** | Clone missing repos to `~/git/`; build/install manager, bridge, serialusb-list; install `arduino-cli` to bin; **do not** move `~/packages` hierarchy |
| **Test layout (H3)** | **Plan/implement** (sister repo, post–A8-H): create **`tests/fixtures/usb_enumeration/`**; create **`tests/integration/tablet/`**; add relocated interactive scripts (§10B.4) — **retain** originals under **`manager/scripts/`** until **H4-B**; §10A.5 Makefile/Gradle paths — **no** `.gitignore` / untrack in **H3** (**H4-B** only) |
| **Build refs** | Integration scripts resolve **`REPO_ROOT`**, **`$REPO_ROOT/manager`**, **`$REPO_ROOT/tests/fixtures/usb_enumeration`**; **`ANDROID_USB_SERIAL_FIXTURE_DIR`** in **`make test`**; C tests: env with legacy fallback until **H5** / **H4-B** cleanup |
| **Preserve** | Do **not** remove **`manager/tests/fixtures/`**, Gradle copies, or old interactive paths until **H4-B** (§10A.4); verified **A7/A8** experiment trees remain for rollback through **H5** |
| **Verification** | Binaries on PATH; manager in **new** run dir; **`make test`** + **`gradlew :app:testDebugUnitTest`** from **`~/git/android_usb_serial`**; **plus** **Arduino builtin-tool discovery gate** below — **H3 is not accepted** until gate passes |
| **Rollback** | Restore previous binaries from `experiments/a8-*` backups; revert env.sh; restore script paths if symlinked |

#### H3 acceptance gate — Arduino builtin-tool discovery

**Status: OPEN** (2026-12-31). **Root cause established** in source investigation (§5.3–5.5; [report](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md)): **`PackagesDir()` = `directories.data` + `/packages`** — M1 tools require **`directories.data` = `$HOME`**, not **`$HOME/packages`**. The A8-H probe’s **`ARDUINO_DIRECTORIES_DATA=$HOME/packages`** caused lookup under **`$HOME/packages/packages/builtin/tools/`**; download failures were **secondary**. **Runtime PASS with corrected absolute config has not been demonstrated on the tablet.**

**Blocks:** **H3** acceptance and **H5** migration sign-off. **Does not block:** **A9** in an isolated dev environment.

From an **arbitrary working directory**, with **absolute** `directories.data` = **target Termux `$HOME`** in **`--config-file`** (post-**H2** template; **no** cwd-relative **`"."`** data root; **no** `ARDUINO_DIRECTORIES_DATA=$HOME/packages`):

| # | Criterion |
|---|-----------|
| 1 | **`config dump`** shows **`directories.data`** = absolute target **`$HOME`** (parent of **`packages/`**), matching **`PackagesDir()` → `$HOME/packages`**. |
| 2 | CLI **recognizes** all **five** ARM64 builtin tools: **serial-discovery@1.5.2**, **serial-monitor@0.15.0**, **mdns-discovery@1.1.0**, **dfu-discovery@0.1.2**, **ctags@5.8-arduino12**. |
| 3 | CLI **resolves** each tool’s **expected version** and **on-disk path** under **`$HOME/packages/builtin/tools/<tool>/<version>/`**. |
| 4 | CLI **does not** attempt unnecessary downloads for tools **already installed** on disk. |
| 5 | Builtin-tool recognition is **independent** of **cwd** (e.g. run checks from **`/tmp`**). |
| 6 | Recognition is **independent** of **`arduino-cli` executable** location (PATH vs explicit path). |
| 7 | Recognition is **independent** of source checkouts under **`~/git/`** (remove or rename `~/git/arduino-cli` for the check). |
| 8 | **A11** maintainer manifest documents reproducible **absolute** `directories.data` provisioning (derived from target **`$HOME`**); **existing** files under **`~/packages/builtin/tools/`** **preserved** (gate is recognition, not reinstall-from-scratch). |

### H4-A — Archive and preserve

| | |
|--|--|
| **Preconditions** | **H3** accepted (including builtin-tool gate) |
| **Operations** | **`tar`/`mv`** historical experiment trees to **`~/experiments/ARCHIVE/`** per §11 matrix; **preserve** verified **A7/A8** baselines and A4-T archive copies; copy class **D** and superseded interactive **logs** (§10A.2 **C/D**) into **`~/experiments/ARCHIVE/test-evidence/`**; snapshot configs to **`~/experiments/ARCHIVE/config-snapshots/`** (§14); optional index **copy** (not delete) for dedupe analysis |
| **Preserve (explicit)** | **Original** fixture trees (`manager/tests/fixtures/`, Gradle resource copies), **all** interactive script paths (old + planned), **tracked** `*_test` binaries if still present, **rollback** tarballs (**`packages-pre-migration.tgz`**, A8 binary checksums) |
| **Prohibited** | **No delete**, **no untrack**, **no** duplicate-fixture removal, **no** `.gitignore` hygiene, **no** `go clean -modcache` without separate approval |
| **Verification** | ARCHIVE contents catalogued; active regressions still run from **`~/git/`**; **A7/A8** evidence trees intact |
| **Rollback** | N/A (additive archive only) |

### H5 — Full regression validation

| | |
|--|--|
| **Preconditions** | **H4-A** complete |
| **Operations** | Execute matrix §13; run §10A.3 from **`~/git/android_usb_serial`** on host and tablet |
| **Installation** | Validate canonical paths, env snippets, manager/bridge **runtime** install (not test suites) |
| **Arduino CLI** | Re-run **§12 H3 builtin-tool discovery gate** from `/tmp` (or other arbitrary cwd) |
| **Manager / bridge** | **`make clean all test`** (host + tablet, **`TMPDIR=$PREFIX/tmp`**); manager singleton / IPC / Stage 1 suites |
| **Android** | **`./gradlew :app:testDebugUnitTest`**; shared **`tests/fixtures/usb_enumeration/`** consumed by both C and JVM tests |
| **Hardware** | **A7/A8** (and **G1-R** as applicable) via **`tests/integration/tablet/`** if relocated, else legacy **`manager/scripts/`** paths until **H4-B** |
| **Install audit** | Wizard dry-run: **no** install of `manager/tests/`, `tests/fixtures/`, `tests/integration/`, `*_test` binaries, or `app/build/` into production prefixes |
| **Sign-off** | **Blocked** if H3 builtin-tool gate fails |
| **User involvement** | CPX USB tests |
| **Rollback** | §14 — H3 binary restore, config restore, **`packages`** tarball; **do not** proceed to **H4-B** |

#### H5 hardware validation record (executed 2026-12-31 on tablet)

**Authoritative narrative:** [versioning_plan_v5_0A.md — H5](versioning_plan_v5_0A.md#h5--regression-status). **This section** maps results to §13 matrix rows **C** and **F**.

| §13 / script | Status | Notes |
|--------------|--------|-------|
| **C. A4-T** — **`~/.local/bin/serialusb-list`** | **PASS** | CPX **usb_enumeration v1**; unplug **`devices:[]`**; replug stable |
| **F. A8** — **`a8-interactive-bridge-test.sh`** (production paths) | **PASS** | Single **`provision=true`** → **`pty_active`** **`/dev/pts/2`** |
| **F. A8** — **`a8-coordinated-plug-test.sh`** | **PASS** | **~128s**; **empty → plug×2 (provision each) → unplug×2**; countdown UX (**PHASE 0** = stay unplugged, not “pull cable”); rounds registered distinct **`registration_id`** values; **`=== FULL SUCCESS ===`** |
| **E. A7** interactive | **Optional / not required** for H4-B USB sign-off | Script paths still experiment-oriented pre-**H4-B** |
| **G1-R** interactive matrix | **Not closed** via H5 | §13 note unchanged — separate from migration USB smoke |
| **B. Arduino CLI** — §12 H3 gate (8 criteria) | **OPEN** | Partial **`config dump`** from **`/tmp`** only; full gate → **H5/A10** |
| **H4-B** | **NOT EXECUTED** | Awaiting **H5** full sign-off + explicit user approval |

**Sister-repo artifacts (not in this repo until pinned):** `tests/integration/tablet/a8-coordinated-plug-test.sh`; **`ptyserial-launch.sh`** exec target **`ANDROID_USB_SERIAL_PTYSERIAL_BIN`** (avoids wrapper self-exec when **`env.sh`** sets launcher path).

### H4-B — Final cleanup (after successful H5 only)

| | |
|--|--|
| **Preconditions** | **H5** passed; **explicit user approval** |
| **Operations** | Remove **confirmed obsolete** duplicates only; delete duplicate fixture copies once shared tree is sole source; remove **superseded** interactive script copies under **`manager/scripts/`** if **`tests/integration/tablet/`** validated; untrack **`manager/bin/manager_*_test`** and **`mock_g1r_bridge`**; apply **`.gitignore`** hygiene (sister repo); optional **`go clean -modcache`** / **`~/.cache`** review (**separate approval**) |
| **Preserve (mandatory)** | **`~/experiments/ARCHIVE/`** evidence, **A7/A8** archived baselines, rollback tarballs and checksum-stamped binaries |
| **If H5 failed** | **Do not** execute **H4-B** |
| **Verification** | Regressions still green; Git lacks class **B** test binaries; production install unchanged |
| **Rollback** | Restore removed files from Git or ARCHIVE tarballs |

---

## 13. Regression acceptance matrix (post-migration)

| Area | Tests | Unattended? |
|------|-------|-------------|
| **A. Termux** | `echo $PATH`; `command -v` manager, cli, ptyserial; `ldd` key binaries | Yes |
| **B. Arduino CLI** | **§12 H3 builtin-tool discovery gate** (all 8 criteria) from arbitrary cwd; `arduino-cli version`; `config dump --config-file` from `/tmp` | Mostly |
| **C. A4-T** | `serialusb-list`; RUN_COMMAND round-trip; CPX VID/PID; empty bus | CPX / APK |
| **D. A6** | Singleton lock; PING; GET_STATUS; Stage 1 classification | Yes |
| **E. A7** | `provision=true`; USB dialog; `termux-usb -r -e`; bridge launch | **User CPX** |
| **F. A8** | REGISTER_BRIDGE; BRIDGE_READY; `pty_active`; LIST_PORTS `/dev/pts/N`; unplug; liveness; **coordinated** multi-cycle (`a8-coordinated-plug-test.sh`) | **User CPX** — interactive + coordinated **PASS** 2026-12-31 (§12 H5 record); G1-R modes not substituting for this row |
| **G. Preservation** | No IPC v1 schema change; no usb_enumeration v1 change; Termux:API still works | Mixed |
| **H. Test organization** | §10A.3 **`make test`** + **`testDebugUnitTest`**; shared **`tests/fixtures/usb_enumeration/`**; **`tests/integration/tablet/`** (or legacy paths pre-**H4-B**); production install excludes test sources/class **B** binaries | Mixed (install audit yes; CPX for integration) |
| **I. Migration phase** | **H5** sign-off requires **B** + **H**; **H4-B** not started | Yes |

**G1-R** remains **OPEN** for GOOBYE/SHUTDOWN_BRIDGE evidence, restart/adoption, SIGTERM identity — do not close in migration sign-off alone.

---

## 14. Rollback and recovery strategy

1. **Binary rollback:** Keep checksum-stamped copies of last-known-good (`md5` above for A8 manager/ptyserial).
2. **Config rollback:** Versioned `arduino-cli.yaml` and `env.sh` in `~/experiments/ARCHIVE/config-snapshots/` (**H4-A**).
3. **Arduino data:** Copy entire `~/packages` before **H3** / **H4-A** (`tar czf packages-pre-migration.tgz`); required before any index or inventory experiment.
4. **Git / sister repo:** No `git clean` on tablet; test relocation leaves old paths until **H4-B**; if **H5** fails, skip **H4-B** and restore from **H3** backups.
5. **A4-T:** Retain `serialusb-a4t` tree until APK updated and verified.
6. **H5 failure:** Roll back installation + config per items 1–3; **preserved ARCHIVE** from **H4-A** remains available for forensics.

---

## 15. A11 installation contract (normative)

A8-H establishes the **installation contract** that **A11** (Code::Blocks Arduino wizard provisioning) **must implement**. A11 reproduces this layout on a **clean Termux** install. **Do not implement wizard steps during A8-H.**

### 15.1 Layout

| Rule | Requirement |
|------|-------------|
| **Source** | All Git-derived checkouts under **`~/git/`** only |
| **Arduino data** | **`directories.data`** = **target Termux `$HOME`**; **`~/packages/`** is **`PackagesDir()`** (indexes, cores, libraries, **`builtin/tools/`**); **do not** set **`directories.data`** to **`~/packages`** |
| **Executables** | Installed paths **independent** of `~/experiments/`; optional **`~/.local/bin`** or documented `$PREFIX` location |
| **Runtime** | Deterministic **`~/.android_usb_serial/run`** (socket, lock, pid) and **`state/`** unless user overrides via env |
| **Config** | Single absolute **`arduino-cli.yaml`**; shell snippet sourced by wizard/launcher — **no cwd-relative** config or inventory |

### 15.2 Package discovery

Arduino CLI **must** discover installed packages, platforms, libraries, and builtin tools when:

- Invoked from any cwd
- `arduino-cli` executable is on PATH or explicitly called
- Source trees under `~/git/` are absent or moved

**Mechanism (minimum):** Single **`--config-file`** (or **`ARDUINO_CLI_CONFIG_FILE`**) with **absolute** **`directories.data`** = target **`$HOME`**. **`~/packages/`** is the **installed package directory**, not the yaml **`data`** value. **Do not** require **`ARDUINO_DIRECTORIES_*`** overrides when yaml is complete. **No** custom package resolver; preserve upstream **`PackagesDir()`** semantics (§5.5).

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

### 15.6 Test organization and provisioning

| Requirement | Rule |
|-------------|------|
| **Canonical layout in Git** | A11 **must not** flatten or relocate test trees away from §10A.1: **`manager/tests/`**, **`SerialUSBManager/app/src/test/`**, **`tests/fixtures/usb_enumeration/`**, **`tests/integration/tablet/`**; **`bridge/tests/`** only if bridge regression tests exist. |
| **Shared fixtures** | Single canonical **`tests/fixtures/usb_enumeration/`** — manager C tests and Android JVM tests **must** consume the same files (no wizard-installed duplicate fixture trees). |
| **Default wizard install** | Installs **runtime** binaries (manager, bridge, **serialusb-list**, APK, env snippets) — **not** test sources, shared fixtures, integration scripts, mock launchers, or **`manager/bin/*_test`**. |
| **Explicit dev/diagnostic mode** | **`make test`**, **`gradlew :app:testDebugUnitTest`**, and **`tests/integration/tablet/*`** require **opt-in** (e.g. **`CB_ANDROID_USB_DEV=1`**, maintainer docs, or manual clone build) — not default provisioning. |
| **Offline tablet tests** | **No** reliance on version-controlled test executables; manifest **must** document **`make clean all test`** with **`TMPDIR=$PREFIX/tmp`** so `*_test` binaries are built locally. |
| **Hardware-dependent tests** | **`tests/integration/tablet/*`** (**A7**, **A8**, **G1-R**) **must not** run during normal provisioning or silent post-install hooks. |
| **Regression documentation** | Maintainer manifest **must** list §10A.3 commands and pinned commits for reproducible host + Termux regression. |
| **Fixtures & mocks in clone** | Full Git checkout under **`~/git/android_usb_serial`** retains class **A** test source and **`tests/fixtures/`**; wizard **must not** delete them when skipping test **install** to `~/.local`. |
| **Artifacts** | Wizard **must not** **install** class **B/C** into production prefixes; class **B** **may** exist only in dev checkout working trees (§10A.2). |
| **Generated test binaries** | **Must not** be Git-tracked or wizard-installed; **may** be built locally under **`manager/bin/`** via **`make clean all test`**. |

### 15.7 Arduino builtin tools and A9 / A11 coupling

| Rule | Requirement |
|------|-------------|
| **H3 / H5 gate** | A11 **inherits** **§12 H3 — Arduino builtin-tool discovery** (all 8 criteria). Wizard **must not** claim **reproducible** Arduino CLI + builtin-tool provisioning until the gate passes on target Termux. |
| **Established cause / pending validation** | Mis-set **`directories.data`** (§5, investigation report). **H3 gate OPEN** until tablet **runtime** PASS with absolute **`$HOME`** data root. Manifest documents reproducible config **after** gate **PASS**. |
| **A9 independence** | **A9** (**serial-discovery** Android patch) **does not** require completion of **H4-A/H5/H4-B** or full A8-H migration; may proceed in an **isolated** dev environment. |
| **A11 vs A9** | A11 pins **patched serial-discovery** beside other builtins (§15.5) but **A11 provisioning sign-off** still requires the **builtin-tool discovery gate**, not merely A9 source availability. |

---

## 16. Open questions (user decisions)

1. **Install prefix:** `~/.local/bin` vs `$PREFIX/bin` vs hybrid for wizard-managed binaries?
2. **Go module cache:** Is `~/go` (~585M) acceptable on tablet or should A11 set `GOMODCACHE` under `~/.cache`?
3. **Duplicate CLI `inventory.yaml`:** Consolidation policy for **`$HOME/inventory.yaml`** vs **`~/packages/inventory.yaml`** (separate **installation.id** histories — **not** builtin-tool registration; **not** required for discovery — §5.5)?
4. **Termux-serial-tty vs android_usb_serial/bridge:** Archive fork after merge or keep both?
5. **APK update policy:** When to change fixed `serialusb-receiver` path vs keep experiment path permanently?
6. **Manager autostart:** systemd-like Termux service vs manual vs C::B launch only?
7. **Platform cores:** Where to store Adafruit SAMD cores once installed (under `~/packages` — confirm)?

**Resolved (test organization, 2026-12-31 — do not reopen):** shared fixtures **`tests/fixtures/usb_enumeration/`**; interactive tests **`tests/integration/tablet/`**; operational launchers stay in **`manager/scripts/`** / repo **`scripts/`**; **no** Git-tracked `*_test` binaries (offline via **`make clean all test`**); **no** placeholder **`bridge/tests/`**; migration hygiene **H4-B** only after **H5**.

**Resolved (Arduino data root, 2026-12-31 — do not reopen):** **`directories.data` = `$HOME`** → **`PackagesDir()` = `$HOME/packages`**; probe **`ARDUINO_DIRECTORIES_DATA=$HOME/packages`** caused regression; **inventory merge not required** for builtin discovery — [investigation report](../reports/versioning_plan_v5_0A_arduino_cli_discovery_investigation.md). **H3 runtime gate still OPEN** (no operational fix applied in A8-H).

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
| Mis-set data root (regression) | `ARDUINO_DIRECTORIES_DATA=$HOME/packages` → `PackagesDir()` under **`packages/packages`** |
| A11 data root (documented, not validated) | Absolute **`directories.data`** = **`$HOME`** in **`--config-file`** (§5.5, §12 H3) |
| A8 binary checksums | `md5sum` on manager + ptyserial |
| H5 A8 coordinated plug cycle | **`a8-coordinated-plug-test.sh`** over SSH; 2× **pty_active** + final empty bus — 2026-12-31 |
| Git under ~/git | `git status` in each repo |
| Partial android_usb_serial | `ls ~/git/android_usb_serial` → scripts only |
| No manager running | `ps -ef` grep |

---

*End of A8-H planning document.*