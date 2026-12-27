# Code::Blocks on Android ARM64 using Termux and Termux:X11

> **Status (27 December 2026):** Successfully built, installed, and launched the [tbgitoo/codeblocks-macos](https://github.com/tbgitoo/codeblocks-macos) Code::Blocks fork on a Lenovo Android tablet (`aarch64`). The native GTK3 GUI runs through Termux:X11/XFCE. **Verified:** the editor can create and save C++ sources with syntax highlighting; a minimal C++ program **builds from within Code::Blocks** to a native `aarch64` executable; that executable runs from a **Termux shell** and exits **0** (`echo $?` immediately after run). **Not verified / known gap:** Code::Blocks **integrated Run** still fails (console-launch path involving `cb_console_runner` reports exit code **-1**; cause not established). **Debugging** and full **Build → Run inside the IDE** are not claimed to work.
>
> This is a **Termux-native Android executable**, **not** a standalone Android APK, Debian container, emulator, or remote desktop session.

## 1. Architecture and verified environment

The successful setup was:

- Lenovo Android tablet; `uname -m` returned `aarch64` (exact model and Android version were not recorded).
- Termux installed from F-Droid.
- Termux:X11 Android companion APK, plus the `termux-x11-nightly` Termux package.
- XFCE desktop displayed through X11 display `:1`.
- Termux `wxwidgets` **3.3.4**, with `wx-config --selected-config` returning `gtk3-unicode-3.3`.
- Clang **21.1.8**, target `aarch64-unknown-linux-android24` (as reported on the device).
- Git, Make, Autoconf, Automake, Libtool, CMake, rsync.
- Source checkout at `~/git/codeblocks-macos`, using the repository's `main` branch and a shallow clone.

The compiler targets Android's Bionic-based userspace, not a conventional glibc Linux distribution. The GUI uses GTK3 and X11 through Termux. No `proot-distro` or Debian installation was required.

## 2. Install Termux and X11

1. Install **Termux** from [F-Droid](https://f-droid.org/packages/com.termux/). Install the main app, not an optional Termux plugin. Android may warn that the app targets an older Android API level; review the source and warning before choosing whether to proceed. Do not disable Play Protect globally.
2. Open Termux and verify the architecture:

   ```sh
   uname -m
   ```

   The tested device returned `aarch64`.
3. Update Termux:

   ```sh
   pkg update && pkg upgrade
   ```

   During the recorded setup, prompts for `openssl.cnf`, `sources.list`, and `bash.bashrc` were answered `N` to retain existing configuration. These choices are not universal requirements; review prompts on your own device.
4. Enable the X11 repository and install the X11 command-side package and XFCE:

   ```sh
   pkg install x11-repo
   pkg install termux-x11-nightly
   pkg install xfce
   ```

   **Observed repository issue:** Initially, `pkg install x11-repo` did not install the package, and `termux-x11-nightly` could not be found. `apt-cache policy x11-repo` showed a candidate but no installed version. The following worked:

   ```sh
   apt install x11-repo
   pkg install termux-x11-nightly
   ```

   Inspect actual package state rather than assuming an unsuccessful `pkg` invocation enabled the repository.
5. Install the separate **Termux:X11 Android APK** from the official [Termux:X11 nightly release](https://github.com/termux/termux-x11/releases/tag/nightly). In the tested release, the asset was named `termux-x11-default-release.apk`. Open the APK with Android's **Package Installer**. Termux:X11 requires both this Android app and the Termux package. Check the release assets for the current filename.

## 3. Start the Linux graphical desktop

In a Termux session:

```sh
termux-x11 :1 -xstartup "dbus-launch --exit-with-session xfce4-session"
```

Open the **Termux:X11** Android app if it does not open automatically. The XFCE desktop, including its mouse-themed wallpaper, appeared on the tested tablet. Some warnings appeared in the terminal without preventing the GUI from starting.

Keep this Termux session running. The `$` prompt will not return while the foreground X11/XFCE command is active.

**Opening another Termux session:** On the tested Lenovo tablet, Android's edge-swipe Back gesture interfered with Termux's session sidebar. Long-pressing the **Termux** icon on the Android home screen and selecting **New session** successfully opened another shell.

**Display usability:** The initial pointer behavior felt offset from touch input, and the desktop text was very small. These settings were deliberately not adjusted during the build experiment. Android's Back gesture was used to dismiss the on-screen keyboard when it obscured the IDE.

## 4. Install the native build tools

In a separate Termux session:

```sh
pkg install wxwidgets
pkg install git cmake autoconf automake libtool
pkg install rsync
```

`make` and `clang++` were already available on the tested device; verify on a fresh installation and install `clang` and `make` if needed:

```sh
pkg install clang make
```

Useful checks:

```sh
wx-config --version
wx-config --selected-config
clang++ --version
command -v git make autoconf automake libtool rsync
```

The verified wxWidgets results were `3.3.4` and `gtk3-unicode-3.3`.

## 5. Clone the Code::Blocks fork

```sh
mkdir -p ~/git
cd ~/git
git clone --depth 1 https://github.com/tbgitoo/codeblocks-macos.git
cd codeblocks-macos
git log -1 --oneline
```

The original checkout was a shallow clone of the latest `main` commit. Record the commit hash when reproducing the build; the exact successful commit hash was not captured in this account. The repository changed during troubleshooting, so an earlier checkout may require the fixes listed below.

## 6. Provide the missing wxWidgets Autotools macro

Termux's installed `wxwidgets` package provided `wx-config` but **did not contain `wxwin.m4`** (`find "$PREFIX" -name wxwin.m4 -print` returned nothing).

The repository's `bootstrap` script explicitly accepts `m4/wxwin.m4`. Download the macro matching wxWidgets 3.3.4 from the **root** of the upstream wxWidgets repository:

```sh
cd ~/git/codeblocks-macos
curl -fL https://raw.githubusercontent.com/wxWidgets/wxWidgets/v3.3.4/wxwin.m4 -o m4/wxwin.m4
```

The exact URL above **succeeded on the tablet**. The file defines the compatibility wrappers:

```m4
AC_DEFUN([AM_OPTIONS_WXCONFIG], [WX_CONFIG_OPTIONS])
AC_DEFUN([AM_PATH_WXCONFIG], [
    WX_CONFIG_CHECK([$1],[$2],[$3],[$4],[$5])
])
```

`m4/wxwin.m4` is a locally obtained external build input. To keep it untracked in this checkout, add `/m4/wxwin.m4` to `.git/info/exclude` or, if appropriate for the project, to the repository's `.gitignore`.

## 7. Bootstrap, configure, and compile

From the repository root:

```sh
./bootstrap
./configure --prefix="$PREFIX"
make -j2
```

Both `./bootstrap` and `./configure --prefix=$PREFIX` completed successfully on the tablet. `make -j2` eventually completed end-to-end after the corrections in section 8. Two jobs were chosen conservatively because available tablet RAM had not been measured.

`--prefix="$PREFIX"` installs under Termux's own `/data/data/com.termux/files/usr` hierarchy, without `sudo`.

**Rebuild rule:** A C++ or shell-script-only change normally requires another `make`; a change to `Makefile.am` or `configure.ac` requires regeneration with `./bootstrap`, `./configure --prefix="$PREFIX"`, then `make`.

## 8. Actual issues encountered and corrections

These are historical failures observed during the successful build. They are not steps to reapply blindly: check whether your checkout already contains each fix.

### 8.1 Clang conditional-expression ambiguity

`src/sdk/cbplugin.cpp` around line 900 failed with an ambiguous conditional expression between `const wxChar*` and `wxString`. The expression was in the Linux console-hold-token code.

Replace the empty-string branch:

```cpp
? wxEmptyString
```

with:

```cpp
? wxString()
```

Both branches then have type `wxString`. This was a one-line source correction, expected to preserve empty-string behavior across platforms. Cross-platform regression tests were not documented here.

### 8.2 Missing GDAL wizard Makefile registration

The recursive build entered `src/plugins/scriptedwizard/resources/gdal` and failed because no generated `Makefile` or `Makefile.in` existed there on the tablet.

The directory had `Makefile.am`, and its parent recursed into `gdal`, but `configure.ac` did not register the generated file. Add to `AC_CONFIG_FILES` in `configure.ac`:

```m4
src/plugins/scriptedwizard/resources/gdal/Makefile
```

Then rerun bootstrap and configure. New wizard directories should have their `Makefile.am`, parent `SUBDIRS`, and `AC_CONFIG_FILES` entries checked together.

### 8.3 Missing `rsync`

The plugin SDK generator initially failed with `rsync: command not found`. Install it with:

```sh
pkg install rsync
```

The message `Note: using source-tree SDK layout (--cb-include-dir missing or not installed yet)` was informational: the generator fell back to headers in the source checkout before Code::Blocks was installed.

### 8.4 Incorrect multi-pair `rsync` invocation

In `src/plugins/scriptedwizard/resources/plugins/generate-plugin-sdk-tree.sh`, the source-tree fallback attempted to pass two source/destination pairs to a single `rsync` command. `rsync` treats the **last** argument as the destination, not as the second destination of two independent pairs.

The correction was to use separate calls:

```sh
rsync -a "$src_include/scripting/" "$dest/scripting/"
rsync -a "$src_include/tinyxml/" "$dest/tinyxml/"
```

The preceding failure involved `rsync` exit code 23 and a missing-path diagnostic. Why this had not surfaced in an earlier Debian build was **not verified**. One plausible explanation is that the Debian build used the installed SDK branch (`CB_INCLUDE`), whereas the fresh Android build used the source-tree fallback. Do not present that explanation as established fact.

### 8.5 Duplicate installation entry for a plugin template

After compilation succeeded, `make install` failed with GNU `install` refusing to overwrite a file it had just created: `templates/plugin_config_demo.cpp`.

In `src/plugins/scriptedwizard/resources/plugins/Makefile.am`, `dist_templates_DATA` contained both `$(srcdir)/templates/*.cpp` and an explicit `$(srcdir)/templates/plugin_config_demo.cpp`. The wildcard already included that file.

Remove the redundant explicit entry, and remove the trailing backslash from the preceding `MIME_PLUGIN_DEMO.txt` line. Regenerate Autotools files and rebuild before installing again. The file remains included through `*.cpp`.

## 9. Install and launch

After a successful build:

```sh
cd ~/git/codeblocks-macos
make install
```

Following the duplicate-template fix, **`make install` completed end-to-end**.

Start (or restart) XFCE/X11 as in section 3. If the display has died, the X11 process may no longer be running; a fresh Termux session can restart it. Then, in a separate Termux session:

```sh
export DISPLAY=:1
codeblocks
```

Switch to the **Termux:X11** Android app. The installed Code::Blocks main window appeared on the tablet. The Android keyboard initially obscured most of the window; dismissing it with Android's Back gesture revealed the IDE.

**Verified result (GUI):** The native Code::Blocks GUI launched and was visible through Termux:X11.

### 9.1 Verified C++ compilation and direct execution (27 December 2026)

These steps were performed on the same Lenovo tablet / Termux setup as sections 1–8 (Clang **21.1.8**, wxWidgets **3.3.4** GTK3). They extend the GUI launch milestone; they do **not** replace the installation or build instructions above.

| # | Result |
|---|--------|
| 1 | Code::Blocks starts through Termux:X11 (section 9). |
| 2 | The editor **creates and saves** C++ source files. |
| 3 | **C++ syntax highlighting** works in the editor. |
| 4 | A **minimal C++ program** (equivalent to `main()` returning `0`, with `#include <iostream>` and `using namespace std;`) **compiled successfully** from within Code::Blocks. |
| 5 | The build produced a **native executable** for the tablet (`aarch64` Termux environment). |
| 6 | That executable was started **directly from a Termux shell** (not through the IDE Run action). |
| 7 | The process completed with **exit status 0**, checked immediately afterward with `echo $?`. |

**Integrated Run (still failing):** Using Code::Blocks' **Run** operation to launch the program did **not** succeed. The failure involves the console-launch mechanism that uses **`cb_console_runner`**; the IDE reported exit code **-1**. The underlying cause has **not** been investigated or confirmed for this document. **Workaround for now:** build in the IDE, then run the produced binary from Termux and verify with `echo $?` as in row 6–7 above.

**Explicitly not verified here:** debugger integration, reliable in-IDE console output, and whether every wizard or plugin behaves correctly under Termux:X11.

## 10. Acceptance test checklist

| # | Item | Status |
|---|------|--------|
| 1 | Native build, install, and GUI launch (sections 7–9) | **Done** |
| 2 | Editor: create, save, C++ syntax highlighting | **Done** |
| 3 | Build a minimal C++ program from the IDE; native executable on disk | **Done** |
| 4 | Run the built program **from Termux**; exit **0** (`echo $?`) | **Done** |
| 5 | Code::Blocks **integrated Run** (Build → Run inside the IDE) | **Not working** — `cb_console_runner` path; reported exit **-1**; cause unknown |
| 6 | Record tablet model, Android version, RAM, package versions, exact Git commit hash | **Open** |
| 7 | Confirm installed `codeblocks` binary and runtime library dependencies (`ldd` or equivalent) | **Open** |
| 8 | Debugger: breakpoint and stop/control under Termux | **Open** |
| 9 | Plugin loading, project wizards, broader IDE features under Termux:X11 | **Open** |
| 10 | Touch-pointer mode, keyboard handling, font DPI, display scaling | **Open** (deferred until core workflow stabilizes) |
| 11 | Re-test section 8 source fixes on Linux/macOS/Windows where relevant | **Open** |

## 11. Scope and caveats

- This procedure is **not** a Play Store app or APK port of Code::Blocks. Termux and Termux:X11 remain runtime dependencies.
- Android can terminate Termux background processes, especially during long builds or when switching apps. A disappeared desktop does not imply that the installed binaries have been lost.
- The exact Android OS version, Lenovo model, Git commit hash, and complete build logs were not captured; this is a faithful reconstruction of the successful interactive session, not a clean-room reproduction on a second device.
- A shallow Git clone may require care when pulling subsequent commits. Preserve local generated files and the downloaded macro.
- The package and nightly APK names may change. Refer to the official [Termux documentation](https://github.com/termux/termux-app), [Termux:X11 instructions](https://github.com/termux/termux-x11), and [wxWidgets 3.3.4 release](https://github.com/wxWidgets/wxWidgets/releases/tag/v3.3.4).

## Outcome

A Code::Blocks fork previously developed for macOS and Windows was **compiled with native Android Clang on an ARM64 Lenovo tablet**, installed into Termux, and launched with its GTK3 GUI through Termux:X11/XFCE. On the same device, a **minimal C++ program was built in the IDE and executed successfully from Termux**; **integrated IDE Run remains broken** (section 9.1). No Debian PRoot environment, CPU emulation, remote desktop, or new Android GUI backend was needed for these verified milestones.
