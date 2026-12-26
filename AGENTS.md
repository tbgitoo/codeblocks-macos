# Agent notes (Code::Blocks / GDAL stack work)

## Disk space on this machine

`C:` is a **limited** system drive. On this host the layout is asymmetric:

| Path | Policy |
|------|--------|
| **`%LOCALAPPDATA%\codeblocks`** | **OK** — junction/symlink to **`D:\Users\thoma\AppData\Local\codeblocks`**. Use this for WinDep installs, source trees, and builds (same as the IDE). Optional override: **`CB_ROOT`**. The wizard resolves this to the physical path before **`tar.exe`** unpack (bsdtar fails on junction extract paths). |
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

## Local wx3.3 64-bit dev tree (`output33_64`)

The **Scripted wizard** target builds **`src/devel33_64/share/CodeBlocks/plugins/scriptedwizard.dll`** only. **`src/output33_64/`** is refreshed by **`src/update33_64.bat`** (and strips plugin symbols). If you launch **`%REPO%\src\output33_64\codeblocks.exe`**, rebuild the plugin then either run **`update33_64.bat`** or copy **`devel33_64\share\CodeBlocks\plugins\scriptedwizard.dll`** (and GDAL wizard resources under **`share\CodeBlocks\templates\wizard\gdal\`**) into **`output33_64`** before retesting wizards.