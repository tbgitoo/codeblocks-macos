# GDAL wizard — cross-platform project portability (v4.12.1a)


Generated GDAL projects use **global compiler variables** so the same `.cbp` can move between Windows and macOS without regenerating paths.


## Variables


| Variable | Members used | Purpose |
|----------|----------------|---------|
| `gdal` | `base` (→ `include`, `lib`, `bin`) | GDAL headers and link library |
| `proj` | `base` | PROJ runtime DLL directory (Windows post-build only) |
| `geos` | `base` | GEOS runtime DLL directory (Windows post-build only) |
| `sqlite` | `base` | SQLite runtime DLL directory (Windows post-build only) |


The project references `$(#gdal.include)` and `$(#gdal.lib)` only. Windows copies runtime DLLs using `$if(${PLATFORM} == msw){…}{}` and `$(#gdal.bin)`, `$(#proj.bin)`, `$(#geos.bin)`, `$(#sqlite.bin)`, plus `$(TARGET_COMPILER_DIR)` for MinGW runtimes.


## Wizard maintenance


When you finish the wizard:


1. Missing variables are **initialized** from the stack the wizard already verified (Windows dependency tree or Homebrew `gdal` prefix).
2. Valid custom `base` paths are **left unchanged** (artifact checks, not version or path equality with the default tree).
3. Invalid entries are **repaired** from verified installs; you get a message listing repaired `*.base` members.
4. Repeated runs are **idempotent** when configuration stays valid.


Only these GDAL-related variables are touched; compiler profiles and unrelated globals are not modified.


## Compiler selection


The `.cbp` stores the compiler ID chosen in the wizard (typically MinGW on Windows, LLVM Clang on macOS). After copying a project to another OS, use **Project → Build options → Compiler** (or the target’s compiler settings) to pick the local toolchain if Code::Blocks reports an unknown compiler ID.


This is normal IDE configuration; it does not require editing the `.cbp` by hand.


## Verification status


- **Windows:** build/run tests are performed on the maintainer Windows host when validating releases.
- **macOS:** compatibility is reviewed from source (Homebrew layout, conditional post-build, variable initialization). **Runtime build/run on macOS is not claimed** until tested on a Mac.