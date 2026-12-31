# Arduino CLI builtin-tool discovery — Termux investigation

**Date:** 2026-12-31  
**Mode:** Read-only investigation (no config, index, inventory, or CLI init/download commands run beyond `arduino-cli version`).  
**Tablet:** `ssh android-tablet`, Termux aarch64.  
**Arduino CLI source on tablet:** `~/arduino-cli` @ `969ba18d7fe0fa5deb77f8f6859936814e008e78`.  
**Plans referenced (not modified):** `plans/versioning_plan_v5_0.md`, `plans/versioning_plan_v5_0A.md`, `plans/versioning_plan_v5_0A_A8H_cleanup.md`.

---

## 1. Executive conclusion

**Root cause (established):** Builtin tools are installed at the M1 layout  
`$HOME/packages/builtin/tools/<tool>/<version>/<executable>`, which Arduino CLI resolves only when **`directories.data`** (effective data root) is the **parent of the `packages/` directory** — i.e. **`$HOME`**, not `$HOME/packages`.

Setting **`ARDUINO_DIRECTORIES_DATA=$HOME/packages`** (and the same value for **`ARDUINO_DIRECTORIES_USER`** in A8-H probes) makes:

- `PackagesDir()` → `$HOME/packages/packages` (`directories.go` — `DataDir().Join("packages")`)
- Filesystem scan for builtins → `$HOME/packages/packages/builtin/tools` (**empty / missing**)
- Installed ARM64 binaries under `$HOME/packages/builtin/tools` are **never scanned**
- `ToolRelease.IsInstalled()` stays **false** → `builtinToolsToInstall` → download path → **`no versions available for the current OS`** (`GOOS=android` has no matching indexed flavors)

**Earlier “working” behavior** (serial-discovery started, `/dev` permission denied) is consistent with **correct data root** (`$HOME` via default `"."` while **cwd is `$HOME`**) and **no** `ARDUINO_DIRECTORIES_*` override — **not** with explicit `directories.data = ~/packages`.

**Inventory.yaml discrepancy is not the tool-registration mechanism.** It reflects **two different data roots** creating two installation IDs; it does **not** explain missing tools when `directories.data` is correct.

---

## 2. Original working invocation (recoverable)

### 2.1 Documented evidence (not re-run)

| Source | What it establishes |
|--------|---------------------|
| [versioning_plan_v5_0A_done.md](../plans/versioning_plan_v5_0A_done.md) | User-reported `arduino-cli board list --format json` reaches native **serial-discovery** **`START_SYNC`** then **`open /dev: permission denied`** |
| [versioning_plan_v5_0A_A8H_cleanup.md](../plans/versioning_plan_v5_0A_A8H_cleanup.md) §5.3 | Same warning when **`board list`** run **without** explicit `ARDUINO_DIRECTORIES_*` in that probe |
| [versioning_plan_v5_0.md](../plans/versioning_plan_v5_0.md) M1-D…M1-M | Tools installed to **`$HOME/packages/builtin/tools/...`** with **no** `directories.data` in `~/arduino-cli.yaml` and **no** `ARDUINO*` env during M1 installs |
| [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](../plans/thoughts/Android_CodeBlocks_ArduinoCLI_Debug_Log.md) | Wizard ran **`arduino-cli board list --format json`** from PATH (early failures were download-related before M1 native installs) |

### 2.2 Reconstructed working profile (confidence: **high**)

| Field | Value |
|-------|--------|
| **Command** | `arduino-cli board list --format json` (or equivalent init-bearing subcommand) |
| **Executable** | `~/arduino-cli/arduino-cli` and/or `$PREFIX/bin/arduino-cli` (both observed historically) |
| **cwd** | **`$HOME`** (`/data/data/com.termux/files/home`) |
| **Config file** | `~/arduino-cli.yaml` via default search and/or `--config-file $HOME/arduino-cli.yaml` (file contains **only** `board_manager.additional_urls`; **no** `directories:` stanza) |
| **Env overrides** | **None** for `ARDUINO_DIRECTORIES_DATA`, `ARDUINO_DATA_DIR`, `ARDUINO_DIRECTORIES_USER` |
| **Effective `directories.data`** | Default on **`GOOS=android`**: **`"."`** → resolves to **`$HOME`** when cwd is `$HOME` (`configuration.go` `getDefaultArduinoDataDir`) |
| **`PackagesDir()`** | **`$HOME/packages`** |
| **Builtin tool root scanned** | **`$HOME/packages/builtin/tools`** (via `LoadHardware` → `builtin/tools` and/or post-install `loadBuiltinTools`) |
| **Package indexes (typical)** | **`$HOME/package_index.json`**, **`$HOME/library_index.json`**, plus Adafruit index files under **`$HOME/`** |
| **`inventory.yaml`** | **`$HOME/inventory.yaml`** (`inventory.Init(DataDir)`) |

### 2.3 Assumption vs documented

| Item | Status |
|------|--------|
| M1 text “`directories.data` → `$HOME`” | **Inferred** from layout + defaults + cwd; not from a saved `config dump` in M1 (M1 deliberately avoided CLI init) |
| Exact cwd for user-reported `/dev` error | **Not logged**; strongest match is **`$HOME`** interactive Termux session |
| `~/.arduino15` | **Absent** on tablet (A8-H inventory); Android default is **not** Linux `.arduino15` |

---

## 3. Configuration mode comparison

Arduino CLI **`969ba18`**: paths from `internal/cli/configuration/directories.go`, defaults in `configuration.go` / `defaults.go`, init in `commands/instances.go`.

| Mode | Typical invocation | `directories.data` | `PackagesDir()` | Builtin scan path | Indexes / inventory | Builtin recognition |
|------|---------------------|--------------------|-----------------|-------------------|---------------------|---------------------|
| **A — Working (reconstructed)** | `cd $HOME && arduino-cli board list …` | `"."` → **`$HOME`** | **`$HOME/packages`** | **`$HOME/packages/builtin/tools`** | `$HOME/*.json`, `$HOME/inventory.yaml` | **Filesystem** → `IsInstalled()` **true** → discovery runs |
| **B — Default, wrong cwd** | `cd /tmp && arduino-cli config dump` (A8-H) | `"."` → **`/tmp`** | `/tmp/packages` | `/tmp/packages/builtin/tools` | `/tmp/inventory.yaml` (write may fail) | Tools **not** found; download likely |
| **C — `--config-file $HOME/arduino-cli.yaml` only** | `--config-file ~/arduino-cli.yaml` (no env) | Still default **`"."`** (yaml has no `directories`) | **cwd-dependent** | **cwd-dependent** | **cwd-dependent** | Same as A if **cwd=$HOME**; same as B if cwd elsewhere |
| **D — A8-H explicit env (failing probe)** | `ARDUINO_DIRECTORIES_DATA=$HOME/packages` `ARDUINO_DIRECTORIES_USER=$HOME/packages` `--config-file $HOME/arduino-cli.yaml` | **`$HOME/packages`** | **`$HOME/packages/packages`** | **`$HOME/packages/packages/builtin/tools`** (observed empty stub) | `$HOME/packages/package_index.json`, `$HOME/packages/inventory.yaml` (mtime Dec 31) | Binaries under **`$HOME/packages/builtin/tools`** **ignored** → download → **no Android flavor** |

**Env mapping:** `ARDUINO_DIRECTORIES_DATA` → `directories.data` via `go-configmap` (`ARDUINO_` + `DIRECTORIES_DATA`). Alias **`ARDUINO_DATA_DIR`** also maps to `directories.data` (`defaults.go`).

---

## 4. Inventory file comparison (read-only)

| File | Size / mtime | Role | Tool registration? |
|------|----------------|------|---------------------|
| **`~/inventory.yaml`** | 108 B; Dec 28 | `installation.id` + `installation.secret` only (schema) | **No** — analytics/installation identity (`internal/inventory/inventory.go`) |
| **`~/packages/inventory.yaml`** | 108 B; Dec 31 | Same schema, **different** `installation.id` | **No** |

**Selection rule:** `inventory.Init(configPath)` uses **`settings.GetDirectories().GetData()`** → **`{DataDir}/inventory.yaml`** (`internal/cli/cli.go`).

**Conclusion:** Two files mean CLI was initialized with **two different data roots** (`$HOME` vs `$HOME/packages`). That does **not** register or deregister builtin tools. **Does not explain** the regression by itself.

**Secrets:** Not reproduced in this report.

---

## 5. Source-level builtin-tool resolution

### 5.1 Path layout (authoritative)

```text
DataDir()        := directories.data   (configuration/directories.go:75-79)
PackagesDir()    := DataDir().Join("packages")   (directories.go:63-65)
Builtin tools FS := PackagesDir().Join("builtin", "tools")   (instances.go:247)
Per-tool path    := .../builtin/tools/<tool>/<version>/<toolName>   (M1 + tools.go:111-114)
```

M1 installs match **`DataDir=$HOME`** → **`$HOME/packages/builtin/tools/...`**, **not** `DataDir=$HOME/packages`.

### 5.2 Filesystem load → `IsInstalled()`

| Step | Location | Behavior |
|------|----------|----------|
| Load indexes | `instances.go` ~220-243 | Tools from `package_index.json` get metadata; **`InstallDir` unset** until filesystem load |
| `LoadHardware()` | `loader.go` ~38-145 | For each packager under `PackagesDir`, if `packager/tools` exists, **`LoadToolsFromPackageDir`** (includes **`builtin/tools`** when packager is `builtin`) |
| `LoadToolsFromPackageDir` | `loader.go` ~590-637 | Sets **`toolRelease.InstallDir`** to version directory |
| `IsInstalled()` | `tools.go` ~110-114 | For `builtin`: executable **`InstallDir.Join(tool.Name)`** must exist |
| `builtinToolsToInstall` | `instances.go` ~277-291 | Any indexed builtin whose latest release **`!IsInstalled()`** triggers **installTool** (download) |
| Download flavor | `tools.go` ~238-279, `download.go` ~126-130 | **`GetCompatibleFlavour()`** uses **`runtime.GOOS`/`GOARCH`**; **no `android,arm64` case** in `isExactMatchWith` → **nil resource** → **“no versions available for the current OS”** |

**Comment in `instances.go` ~273-276:** Hardware load must precede builtin install check so tools on disk are found without re-downloading.

### 5.3 Why on-disk binaries do not prevent download

Recognition is **not** “file exists somewhere under `$HOME/packages`”. It is **“file exists at `PackagesDir()/builtin/tools/...` after loader attached `InstallDir`”**. Wrong **`directories.data`** breaks **`PackagesDir()`**, so the loader never attaches **`InstallDir`** to the indexed releases → CLI assumes tools are missing → download → Android has no official flavor.

### 5.4 Android default data directory

`getDefaultArduinoDataDir()` (`configuration.go` ~51-78): for **`GOOS=android`**, **`default` branch returns `"."`** (not `~/.arduino15`). Hence **native default is cwd-relative**, not Linux Arduino15 layout.

---

## 6. Smallest proposed correction (not implemented)

**Prefer preserving defaults:**

1. **Remove** provisioning that sets **`ARDUINO_DIRECTORIES_DATA`** / **`ARDUINO_DIRECTORIES_USER`** to **`$HOME/packages`**.
2. **Run** Arduino CLI with **cwd = `$HOME`** (launcher/wizard/script), **or** set **`directories.data: /data/data/com.termux/files/home`** (absolute) in **`arduino-cli.yaml`** — the **parent of `packages/`**, not the `packages` folder itself.
3. **Keep** M1 binary paths **`$HOME/packages/builtin/tools/...`** unchanged.
4. **Optional cwd-independence:** one yaml line for `directories.data` pointing at **`$HOME`** only; still “native” config, not a parallel data-root architecture.

**Do not** use **`directories.data = $HOME/packages`** unless tooling is relocated to **`$HOME/packages/packages/builtin/tools`** (would contradict entire M1 layout).

**Re-validation** (when allowed): from **`/tmp`**, with corrected config, gate criteria in A8-H §12 without env overrides.

---

## 7. Can default configuration be preserved?

| Question | Answer |
|----------|--------|
| Avoid custom `ARDUINO_DIRECTORIES_*`? | **Yes** — use default `"."` + **cwd `$HOME`** |
| Avoid relocating builtin tools? | **Yes** |
| Avoid re-downloading ARM64 binaries? | **Yes** if data root is correct (filesystem recognition) |
| Avoid cwd dependence entirely? | **Not** with pure defaults on Android — **`"."` is cwd-relative**; **smallest** fix is **absolute `directories.data: $HOME`** in existing yaml (still Arduino CLI native config) |
| Rely on `inventory.yaml` merge? | **No** — unrelated to tool paths |

---

## 8. Implications for A8-H / A11 (report only — plans not edited)

### 8.1 Proposed corrections to A8-H assumptions

| A8-H / A11 rule today | Classification | Recommendation |
|-----------------------|----------------|----------------|
| Treat **`~/packages`** as Arduino **data root** / set `ARDUINO_DIRECTORIES_DATA` to **`~/packages`** | **INCORRECT / harmful** | **REQUIRED:** data root = **parent of `packages/`** (`$HOME` for current tablet) |
| **`ARDUINO_DIRECTORIES_DATA` / `USER` env overrides** for “clean layout” | **UNNECESSARY** if yaml + cwd correct | **OPTIONAL** only `ARDUINO_DATA_DIR=$HOME` if env preferred over yaml |
| Absolute **`arduino-cli.yaml`** with **`directories.data: $HOME`** | **OPTIONAL** but **recommended** for cwd-independent gate | Aligns with gate item 6 without inventing new hierarchy |
| Merge **`inventory.yaml`** duplicates as fix for tools | **UNNECESSARY** for builtin discovery | Optional hygiene only |
| H3 gate (8 criteria) | **REQUIRED** in spirit | Reframe criterion 2 paths as **`$HOME/packages/builtin/tools/...`**, not `~/packages` as data root |
| “Root cause: index/inventory/metadata unknown” | **Superseded** for primary failure mode | Primary: **mis-set `directories.data`**; secondary: **download path has no Android flavors** |

### 8.2 A9 independence

**A9** (serial-discovery patch) does **not** depend on fixing **`directories.data`**; patch work can stay isolated. **A11** reproducible provisioning **does** require correct data root before claiming the builtin-tool gate passes.

---

## 9. Evidence summary

| Finding | Evidence |
|---------|----------|
| Wrong data root skips on-disk tools | `PackagesDir = DataDir.Join("packages")`; tools installed at `$HOME/packages/builtin/tools`; probe D uses `DataDir=$HOME/packages` → scan `$HOME/packages/packages/builtin/tools` (tablet: **`NO_DOUBLE`** under `packages/packages`, Dec 31 artifacts) |
| Download error when FS miss | `instances.go` `builtinToolsToInstall`; `download.go` + `tools.go` `GetCompatibleFlavour` / `android` |
| Working discovery implies FS hit | A8-H §5.3 first probe: serial-discovery runs (only possible if **`IsInstalled()`** true for that init) |
| M1 layout assumes `$HOME` data root | `versioning_plan_v5_0.md` M1-D: `${directories.data}/packages/builtin/tools` with **`directories.data = $HOME`** |
| Two inventories ≠ two tool sets | Different `installation.id`; schema has no tool list; `inventory.Init(DataDir)` |

---

## 10. Remaining unknowns

1. **Exact cwd and command line** for the first user `/dev` permission run (not in logs).
2. Whether **`$PREFIX/bin/arduino-cli`** vs **`~/arduino-cli/arduino-cli`** differ in build flags (both `0.0.0-git`; not compared on this pass).
3. **Post-correction** gate rerun from **`/tmp`** with only yaml fix — **not executed** (restrictions).
4. **Platform cores** under `PackagesDir` when only builtins exist — unrelated to builtin-tool gate but still open for full wizard.

---

## 11. Operational note

This investigation **did not** modify tablet state, plans, or git. **Only** this report file was added under `codeblocks-macos/reports/`.