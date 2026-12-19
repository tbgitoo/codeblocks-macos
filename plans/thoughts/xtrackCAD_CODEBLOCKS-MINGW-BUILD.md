# XTrackCAD 5.4.0: Code::Blocks MinGW GCC build fix

This note describes the Windows build failure that appears when XTrackCAD is
compiled with Code::Blocks MinGW GCC against GTK3 and libzip from MSYS2, and
the CMake change that fixes it.

## Environment

| Item | Value |
| --- | --- |
| Project | XTrackCAD 5.4.0 |
| Platform | Windows |
| Compiler | `D:/Program Files/CodeBlocks/MinGW/bin/gcc.exe` |
| Compiler version | GCC 14.2.0, WinLibs, UCRT, POSIX threads |
| Build directory | `build-codeblocks` |
| Generator | MinGW Makefiles |
| GTK3 | 3.24.51 from `D:/msys64/ucrt64` |
| libzip | 1.11.4 from `D:/msys64/ucrt64` |
| zlib | 1.4, built separately with Code::Blocks GCC |

CMake configuration succeeds. Compilation reaches the link step, then fails.

The supported Windows path in the project documentation is an MSYS2 UCRT64 or
MINGW64 shell, where the compiler and the GTK/libzip headers come from the
same prefix. This Code::Blocks setup mixes two MinGW installations.

## Symptom

The original linker error was:

```text
undefined reference to `stat64i32`
```

A standalone `test_stat.c` that includes `<sys/stat.h>` compiles and links
with Code::Blocks GCC. The same test fails with that exact `stat64i32` error
when MSYS2 headers are added as:

```text
-isystem D:/msys64/ucrt64/include
```

Using:

```text
-idirafter D:/msys64/ucrt64/include
```

lets the standalone test link.

Removing the general MSYS2 include directory entirely is not enough: later
compiles fail on missing third-party headers such as `fontconfig/fontconfig.h`
and `zip.h`.

## Root cause

GCC searches include directories in this order:

1. `-I` directories
2. `-isystem` directories
3. the compiler's own system headers
4. `-idirafter` directories

CMake emits include directories from imported targets as `-isystem`. When
`D:/msys64/ucrt64/include` is on the command line as `-isystem`, GCC finds
MSYS2's `sys/stat.h` before Code::Blocks' `sys/stat.h`.

Those two headers are not interchangeable:

- MSYS2 UCRT64 `sys/stat.h` maps `stat()` to `stat64i32`.
- Code::Blocks GCC 14.2.0 `sys/stat.h` maps `stat()` to `_stat64`.

XTrackCAD sources such as `app/bin/common.h` include `<sys/stat.h>`. Objects
compiled against the MSYS2 header therefore reference `stat64i32`, which this
Code::Blocks toolchain does not provide.

The prefix include directory still has to remain available. `zip.h` lives
there, and some GTK/Pango headers include `fontconfig/fontconfig.h` from the
same directory. The directory must be searched **after** the compiler's own
headers, which is what `-idirafter` does.

## Why filtering only GTK3 and FreeType was not enough

An earlier experiment removed `D:/msys64/ucrt64/include` from
`PkgConfig::GTK3` and `PkgConfig::FREETYPE`, then added that directory back
with `-idirafter`. CMake diagnostics showed that the directory was gone from
both imported targets, and the root `INCLUDE_DIRECTORIES` property was empty.
The generated compiler command still contained:

```text
-isystem D:/msys64/ucrt64/include
```

That remaining entry came from **libzip**, not from GTK3.

`CMake/FindLibzip.cmake` creates `Libzip::Libzip` and sets:

```cmake
target_include_directories(Libzip::Libzip INTERFACE ${LIBZIP_INCLUDE_DIR_ZIP})
```

On this machine, `LIBZIP_INCLUDE_DIR_ZIP` is `D:/msys64/ucrt64/include`,
because `zip.h` is installed in the MSYS2 prefix include directory.
`app/bin/CMakeLists.txt` links `xtrkcad-lib` to `Libzip::Libzip`, so
`xtrkcad-lib` still received:

```text
-isystem D:/msys64/ucrt64/include
```

After the GTK3/FreeType filter:

- `wrapbox`, `xtrkcad-wlib`, and `parts` no longer had the general MSYS2
  `-isystem` directory.
- `xtrkcad-lib` still had it.
- Preprocessing `savefile.c` still selected
  `D:/msys64/ucrt64/include/sys/stat.h`.
- `xtrkcad-lib` objects still contained undefined `stat64i32`.

`-idirafter` was already present, but `-isystem` is searched first, so the
libzip include still won.

## Required fix

The fix is in `CMakeLists.txt` only. No XTrackCAD C sources, installed MSYS2
headers, or compiler settings need to change.

On MinGW, after the dependency targets and `xtrkcad-config` includes are set
up, CMake now:

1. Looks at include directories from `PkgConfig::GTK3`,
   `PkgConfig::FREETYPE`, `Libzip::Libzip`, `ZLIB::ZLIB`, `xtrkcad-config`,
   and MiniXML/CMocka when those targets exist.
2. Treats a directory as a foreign CRT include directory when it contains
   `sys/stat.h` **and** is not already one of this compiler's implicit
   include directories.
3. Removes that directory from the imported targets and from
   `GTK3_INCLUDE_DIRS` / `FREETYPE_INCLUDE_DIRS`.
4. Adds the same directory back with `-idirafter`.

The path is taken from the directories CMake actually found. The committed
change does not hard-code `D:/msys64/ucrt64/include`.

On this Code::Blocks build, configure prints:

```text
-- MinGW: searching D:/msys64/ucrt64/include after this compiler's headers
```

A native MSYS2 GCC build is left unchanged: that compiler already searches
the MSYS2 prefix as one of its own system include directories. Linux, macOS,
and MSVC builds are unchanged because the block is guarded by `if(MINGW)`.

The earlier experimental workarounds and diagnostics were removed:

- hardcoded removal of `D:/msys64/ucrt64/include` from GTK3 and FreeType
- hardcoded `add_compile_options(-idirafter "D:/msys64/ucrt64/include")`
- target include dumps
- the root `INCLUDE_DIRECTORIES` dump

## Resulting include order

For `xtrkcad-lib`, the effective search order after the fix is:

1. Project `-I` directories
2. `-isystem D:/Users/thoma/Documents/git/dependencies/include` (zlib)
3. Code::Blocks GCC system headers
4. `-idirafter D:/msys64/ucrt64/include`

Header selection after the fix:

- `sys/stat.h` comes from
  `D:/Program Files/CodeBlocks/MinGW/x86_64-w64-mingw32/include/sys/stat.h`
- `zip.h` comes from `D:/msys64/ucrt64/include/zip.h`

GTK subdirectory includes remain, for example `gtk-3.0`, `glib-2.0`,
`pango-1.0`, and `cairo`. No generated `includes_C.rsp` still contains a
bare `-isystem D:/msys64/ucrt64/include`.

## How to rebuild

Use the existing Code::Blocks compiler and the existing `build-codeblocks`
directory. Do not switch compilers, and do not rebuild GTK3 or the other
MSYS2 libraries.

```bat
set PATH=D:\Program Files\CodeBlocks\MinGW\bin;D:\msys64\ucrt64\bin;%PATH%
cmake -S . -B build-codeblocks -G "MinGW Makefiles" ^
  -DCMAKE_C_COMPILER="D:/Program Files/CodeBlocks/MinGW/bin/gcc.exe"
cmake --build build-codeblocks --parallel
```

A successful link ends with:

```text
[ 99%] Linking C executable xtrkcad-5.4.0.exe
[100%] Built target xtrkcad-5.4.0
```

After the fix, rebuilt objects reference `_stat64i32`, which the Code::Blocks
runtime provides. The original undefined `stat64i32` references disappear.

## Install and run

`cmake --install build-codeblocks` to the default prefix
`C:/Program Files/XTrkCAD` needs administrative privileges.

A user-writable prefix works:

```bat
cmake --install build-codeblocks --prefix install-codeblocks
```

Run the installed program, not the executable in the build tree. The
installed layout places icons, parameter files, and help in
`share/xtrkcad-5.4.0` next to `bin`.

This MinGW install does not copy GTK or libzip DLLs next to the executable.
Put `D:\msys64\ucrt64\bin` on `PATH` before launching:

```bat
set PATH=D:\msys64\ucrt64\bin;%PATH%
install-codeblocks\bin\xtrkcad-5.4.0.exe
```

The installed program starts and shows the main window
`Unnamed Trackplan - XTrackCAD(5.4.0)`.

## Remaining limitations

These are leftover issues from this mixed-toolchain setup. They are not
`stat64i32` linker failures.

- Compiler warnings:
  - `app/bin/common.h`: `F_OK`, `W_OK`, and `R_OK` redefined against
    Code::Blocks `io.h`
  - `app/bin/macro.c`: `left shift count >= width of type`
- GTK and libzip DLLs must be on `PATH` at run time.
- This configure did not find MiniXML or CMocka, so SVG export and unit
  tests were not built.
- Installing to `C:/Program Files/XTrkCAD` still needs elevation.

## Files changed

- `CMakeLists.txt`: MinGW include-order fix described above.

Do not modify the installed MSYS2 libraries or headers. Do not change
XTrackCAD C sources for this linker error.
