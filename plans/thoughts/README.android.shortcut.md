# Code::Blocks home-screen shortcut on Android

This guide uses the **existing native Code::Blocks installation** in Termux and **Termux:X11**. It creates a home-screen shortcut, **not a standalone APK**.

## Prerequisites

- Code::Blocks is already installed and starts with `DISPLAY=:1 codeblocks`.
- Termux and Termux:X11 are installed; the X11 desktop can be started on display `:1`.
- **Termux:Widget** is installed from the same source as Termux (in this setup, F-Droid).

## 1. Create the launcher script

Open a fresh Termux session (long-press the Termux app icon and choose **New session** if another command is occupying the terminal). At the `$` prompt, enter:

```sh
mkdir -p ~/.shortcuts
nano ~/.shortcuts/CodeBlocks
```

Enter these three lines in Nano:

```sh
#!/data/data/com.termux/files/usr/bin/bash
export DISPLAY=:1
codeblocks
```

Save with **Ctrl+O**, **Enter**, then exit with **Ctrl+X**. Termux's extra-key row may provide **CTRL** on a touchscreen.

Make the script executable:

```sh
chmod +x ~/.shortcuts/CodeBlocks
```

Test it while Termux:X11 is running:

```sh
bash ~/.shortcuts/CodeBlocks
```

Switch to the **Termux:X11** app. Code::Blocks should appear. If the command remains in the foreground and the `$` prompt disappears, that is normal.

## 2. Give the shortcut its display name

For the name **Code::Blocks**, rename the script:

```sh
mv ~/.shortcuts/CodeBlocks ~/.shortcuts/Code::Blocks
```

The `::` characters are allowed in a Linux filename. Verify:

```sh
ls ~/.shortcuts
```

Expected: `Code::Blocks`.

## 3. Add the colorful Code::Blocks icon

Termux:Widget uses a PNG named **exactly** after the script, with `.png` appended. For this launcher, the icon must be:

`~/.shortcuts/icons/Code::Blocks.png`

Create the icon directory:

```sh
mkdir -p ~/.shortcuts/icons
```

The existing Code::Blocks installation was found to contain a `codeblocks.png` under Termux's shared files. Locate and copy the first matching file:

```sh
find "$PREFIX/share" -name codeblocks.png -print
```

Use the full path printed by that command in the following copy command (replace `FULL_PATH_FROM_FIND`):

```sh
cp "FULL_PATH_FROM_FIND" ~/.shortcuts/icons/Code::Blocks.png
```

Check the icon file:

```sh
ls -l ~/.shortcuts/icons/Code::Blocks.png
```

If there are several PNGs, prefer a reasonably large, square one. The installed icon may be small, but it is sufficient to test the shortcut.

## 4. Add or recreate the Android shortcut

1. On the Android home screen, long-press an empty area and open **Widgets**.
2. Find **Termux:Widget**, then choose **Create shortcut** (the exact wording depends on the launcher).
3. Select **Code::Blocks** from the script list and confirm adding it to the home screen.
4. If an older **CodeBlocks** shortcut already exists, remove that home-screen shortcut (choose **Remove**, not **Uninstall**) and create a fresh one so the new name and icon are picked up.
5. Tap the new shortcut. If Termux:X11 is already running on `:1`, Code::Blocks should open there. Switch to the **Termux:X11** app to see it.

## Troubleshooting

- **No `$` prompt:** Another foreground program may be running. Open a new Termux session; do not type the `$` character yourself.
- **`No such file or directory`:** Check `ls ~/.shortcuts` for the actual filename and `echo "$HOME"` for the Termux home path (`/data/data/com.termux/files/home`).
- **Shortcut launches Termux but no IDE appears:** First confirm that Termux:X11 is running on display `:1`; then test `bash ~/.shortcuts/Code::Blocks` from Termux and inspect any error printed. The current launcher does **not** automatically start the X11 desktop.
- **"Another program is already running":** Check whether Code::Blocks is already open or hidden on the XFCE panel before launching another instance.
- **Icon does not change:** Ensure the PNG filename matches the script **exactly**, then remove and recreate the pinned shortcut.
- **Permission prompt:** Follow the specific Android message. On the tested Lenovo tablet, Termux needed **Display over other apps** access. Do not enable unrelated permissions indiscriminately.

## References

- [Official Termux:Widget documentation](https://github.com/termux/termux-widget/blob/master/README.md)
- [Official Termux:X11 documentation](https://github.com/termux/termux-x11)

**Verified in the session:** A launcher script with `DISPLAY=:1` and `codeblocks` started the installed IDE when invoked manually. Home-screen icon setup was still in progress; do not mark the custom-icon shortcut as tested until it launches successfully from Android's home screen.
