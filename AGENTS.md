# Agent notes (Code::Blocks / GDAL stack work)

## Disk space on this machine

`C:` is a **limited** system drive. On this host the layout is asymmetric:

| Path | Policy |
|------|--------|
| **`%LOCALAPPDATA%\codeblocks`** | **OK** — junction/symlink to **`D:\Users\thoma\AppData\Local\codeblocks`**. Use this for WinDep installs, source trees, and builds (same as the IDE). Optional override: **`CB_ROOT`**. |
| **`%TEMP%` / `%TMP%`** (default `C:\Users\thoma\AppData\Local\Temp`) | **Do not use** for agent or maintainer scratch — **cannot** be symlinked to `D:` on this machine. |

For **temporary** work (zip staging, small test binaries, extract dirs, inspect clones):

- **Do not** write large or long-lived files under **`C:\Users\thoma\AppData\Local\Temp`**.
- **Do** set **`TEMP`** and **`TMP`** to **`D:\Users\thoma\AppData\Local\Temp`** before running tools (maintainer batch files do this via **`cb-agent-paths.bat`**).

Avoid redundant full clones under `C:\...\Temp\cb-*-inspect` when the pinned tree already lives under **`%LOCALAPPDATA%\codeblocks`**.

## GDAL W1 maintainer harnesses

Under `src/plugins/scriptedwizard/resources/gdal/maintainer/`:

| Script | Stage |
|--------|--------|
| `w1a-sqlite3-verify.bat` | W1A SQLite |
| `w1b-proj-verify.bat` | W1B PROJ |
| `w1c-geos-verify.bat` | W1C GEOS |

Each calls **`cb-agent-paths.bat`**: **`CB_ROOT=%LOCALAPPDATA%\codeblocks`** (symlinked data on `D:`), **`TEMP`/`TMP` on `D:\Users\thoma\AppData\Local\Temp`**.