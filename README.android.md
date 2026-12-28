# Code::Blocks for Android ARM64

Run the Code::Blocks IDE natively on an ARM64 Android tablet using **Termux**, **Termux:X11**, and **XFCE**. This is an unofficial Termux-native build; it was tested on a Lenovo Idea Tab, TB33FU, Android 17, Lenovo ZUI 18.5.10.035 Stable Version.

The final setup supports editing, compiling, and **Build and Run** with an `xterm` console, plus one-tap startup from an Android home-screen widget. Debugging has not been verified.

## 1. Install the Android apps

1. Install [Termux from F-Droid](https://f-droid.org/packages/com.termux/). Open it once and let it finish initializing.
2. Install the separate **Termux:X11 Android APK** from the [official nightly releases](https://github.com/termux/termux-x11/releases/tag/nightly). The tested APK was named `termux-x11-default-release.apk` (downloaded on 26.12.2026); check the current release assets. This APK is **in addition to** the Termux-side X11 package installed below.
3. For the optional home-screen launcher, install **Termux:Widget** from [F-Droid](https://f-droid.org/packages/com.termux.widget/), from the same app source as Termux.

In Termux, confirm that the device is ARM64:

```sh
uname -m
```

Expected: `aarch64`. The instructions below were tested only on this architecture.

## 2. Install Termux packages

In Termux:

```sh
pkg update && pkg upgrade
pkg install x11-repo
pkg install termux-x11-nightly xfce
pkg install clang make git cmake autoconf automake libtool rsync wxwidgets xterm curl
```

If `termux-x11-nightly` cannot be found, verify that the X11 repository was enabled. On the tested device, `apt install x11-repo` succeeded when `pkg install x11-repo` had not completed successfully; then rerun the package installation.

Check the installed wxWidgets configuration:

```sh
wx-config --version
wx-config --selected-config
```

For refernce, the tested installation reported `3.3.4` and `gtk3-unicode-3.3`. Clang was `21.1.8`.

## 3. Get and build Code::Blocks

```sh
mkdir -p ~/git
cd ~/git
git clone --depth 1 https://github.com/tbgitoo/codeblocks-macos.git
cd codeblocks-macos
```

The tested Termux wxWidgets package lacked the Autotools macro `wxwin.m4`. Obtain the matching upstream macro in the wxWidgets repository's existing `m4` directory:

```sh
curl -fL https://raw.githubusercontent.com/wxWidgets/wxWidgets/v3.3.4/wxwin.m4 -o m4/wxwin.m4
```

If using a different wxWidgets version, use its matching macro and verify compatibility rather than assuming the 3.3.4 file is appropriate.

Build and install into Termux's own prefix:

```sh
./bootstrap
./configure --prefix="$PREFIX"
make
make install
```

Do not use `sudo`. The build can take time on a tablet. `make -j2` is a conservative starting point for parallel building, but was not further explored.

**If the build fails:** There had been issues with `rsync`, make sure `rsync` is installed. If `./bootstrap` reports missing `AM_OPTIONS_WXCONFIG`, check `m4/wxwin.m4`.

## 4. First launch: verify the GUI

Open a Termux session and start the X11/XFCE server:

```sh
termux-x11 :1 -xstartup "dbus-launch --exit-with-session xfce4-session"
```

Keep this session running. Open the **Termux:X11** Android app to see XFCE. The command runs in the foreground, so the Termux prompt will not return until it exits.

Open a **second Termux session** (on the tested tablet, long-press the Termux Android icon and select **New session**), then run:

```sh
export DISPLAY=:1
codeblocks
```

Switch to Termux:X11. Code::Blocks should appear. The Android keyboard may cover the IDE; use Android's Back gesture to dismiss the keyboard without closing the app.

## 5. Build and run a C++ program

In Code::Blocks, create a console project or a suitable C++ source file, for example:

```cpp
#include <iostream>
int main() {
    std::cout << "Hello from Code::Blocks on Android!\n";
    return 0;
}
```

Use **Build and Run**. The tested tablet successfully opens the program's **black `xterm` console window** (`xterm` is mandatory for this step).

If the program builds but the console does not open, first check:

```sh
command -v xterm
```

If nothing is returned, install it with `pkg install xterm`. Debugger integration has not been verified on Android.

## 6. Optional: one-tap Android home-screen launcher

The repository carries an example launcher at:

```text
android/launch-codeblocks.sh
```

The `android/launch-codeblocks.sh` file tested on the Lenovo tablet contained:

```bash
#!/data/data/com.termux/files/usr/bin/bash

export DISPLAY=:1

if ! pgrep -f 'termux-x11 :1' >/dev/null; then
    termux-x11 :1 \
        -xstartup "dbus-launch --exit-with-session xfce4-session" \
        >/dev/null 2>&1 &
    sleep 5
fi

am start -n com.termux.x11/.MainActivity
exec codeblocks
```

It starts X11/XFCE if not already running, waits briefly, opens the **Termux:X11 Android app**, and launches Code::Blocks. The five-second delay is a tested first approximation, not a readiness probe. The launcher assumes Termux:X11 is installed and that its Android activity is `com.termux.x11/.MainActivity`.

After committing this script to the repository and pulling it onto the tablet, install it as a Termux:Widget script:

```sh
cd ~/git/codeblocks-macos
git pull
mkdir -p ~/.shortcuts
cp android/launch-codeblocks.sh ~/.shortcuts/CodeBlocks
chmod +x ~/.shortcuts/CodeBlocks
```

On the **Android** home screen, long-press an empty area, choose **Widgets**, find **Termux:Widget**, and add its script-list widget. Tap **CodeBlocks** in that widget. The widget reads executable files directly from `~/.shortcuts/`. If it was already present, use its refresh control.

**Important:** The **Create shortcuts** button inside the Termux:Widget app is a *different* feature. It reads `~/.termux/widget/dynamic_shortcuts/` and publishes shortcuts shown when long-pressing the Termux:Widget app icon. You do **not** need it for the script-list widget.

For a custom PNG icon for a pinned shortcut, Termux:Widget uses a matching filename in `~/.shortcuts/icons/`, e.g. `~/.shortcuts/icons/CodeBlocks.png`. A normal script-list widget may display the script name rather than that icon. See [Termux:Widget documentation](https://github.com/termux/termux-widget/blob/master/README.md).

## 7. Use and troubleshooting

- **One-tap launch:** Tap `CodeBlocks` in the Android widget. Termux:X11 should come to the foreground and show the IDE. No manual X11 startup is needed when the launcher works.
- **GTK error: “Unable to initialize GTK+, is DISPLAY set properly?”** This usually means the GUI cannot connect to X11. Use the complete launcher above, not a three-line script that merely sets `DISPLAY=:1`. If needed, test the manual X11 startup in Step 4.
- **Termux:X11 shows a desktop but no IDE:** In another Termux session, run `DISPLAY=:1 codeblocks` to isolate IDE startup from the Android shortcut.
- **Black console missing:** Check `command -v xterm`, then the Code::Blocks Run error.
- **“No shortcut files found” in the app's Create shortcuts screen:** That screen looks for *dynamic* shortcuts, not the `~/.shortcuts/` widget scripts. Use the home-screen **Widgets** interface for the latter.
- **Duplicate IDE/X11 sessions:** Avoid tapping the launcher repeatedly during startup. The `pgrep` guard checks for a process matching `termux-x11 :1`; it is not a full health check.
- **Small desktop text or awkward touch input:** Termux:X11/XFCE scaling and pointer settings may need adjustment for your tablet. They were not standardized in this tested setup.
- **Android kills background processes:** Relaunch using the widget. The installed IDE and source files remain on disk.

## Updating or rebuilding

For a source update:

```sh
cd ~/git/codeblocks-macos
git pull
```

Rebuild with `make -j2 && make install` when only compiled sources change. If Autotools inputs (`Makefile.am`, `configure.ac`) change, rerun `./bootstrap` and `./configure --prefix="$PREFIX"` first. Preserve the locally downloaded `m4/wxwin.m4` when updating the checkout.

## Disclamer

This is an **unofficial Android ARM64 / Termux installation** of the [Code::Blocks fork](https://github.com/tbgitoo/codeblocks-macos). It depends on Termux and the separate Termux:X11 Android app; it is not a self-contained Android APK. The tested setup supports editing, compiling, and integrated console **Build and Run**. Debugging, other architectures, and broad plugin/wizard coverage remain unverified. While this guide is provided with the hope of it being helpful, no guarantees whatsoever are made; basically, use it at your own risk.

### References

- [Code::Blocks fork](https://github.com/tbgitoo/codeblocks-macos)
- [Termux on F-Droid](https://f-droid.org/packages/com.termux/)
- [Termux:X11 nightly releases](https://github.com/termux/termux-x11/releases/tag/nightly)
- [Termux:X11 project](https://github.com/termux/termux-x11)
- [Termux:Widget documentation](https://github.com/termux/termux-widget/blob/master/README.md)
- [wxWidgets 3.3.4](https://github.com/wxWidgets/wxWidgets/releases/tag/v3.3.4)
