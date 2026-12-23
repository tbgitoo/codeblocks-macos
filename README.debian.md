# Code::Blocks for Debian and Ubuntu

The Linux release is one `.tar.xz` archive of `.deb` packages, the same layout [codeblocks.org](https://www.codeblocks.org/downloads/binaries/) publishes. Unpack it and install every package in the directory with apt.

Run the blocks below from the root of the source tree, in order. Paste only the fenced blocks. The `.deb` files and the archive are written in the parent directory. Their version is the first entry in `debian/changelog`.

## 1. Packaging tools and wxWidgets

`./bootstrap` needs `wxwin.m4` before the later `apt build-dep` step. This block selects the wxWidgets package for the running Debian or Ubuntu release.

```bash
sudo apt update
sudo apt install build-essential fakeroot devscripts debhelper cdbs \
    automake autoconf libtool pkg-config xz-utils

. /etc/os-release
case "$VERSION_CODENAME" in
    stretch|buster) wx_pkg=libwxgtk3.0-dev ;;
    bullseye|focal|jammy) wx_pkg=libwxgtk3.0-gtk3-dev ;;
    *) wx_pkg=libwxgtk3.2-dev ;;
esac
sudo apt install "$wx_pkg"
```

stretch and buster use wxGTK 3.0 with GTK 2. bullseye, Ubuntu 20.04, and Ubuntu 22.04 use wxGTK 3.0 with GTK 3. Newer releases use wxGTK 3.2 with GTK 3.

## 2. Generate the build files

`./bootstrap` deletes `debian/control`. Generate it again immediately afterwards.

```bash
./bootstrap
./debian/setup_control.sh detect
```

## 3. Install the remaining build dependencies

This reads `Build-Depends` from the `debian/control` file just generated.

```bash
sudo apt build-dep .
```

## 4. Build the .deb packages

`-b` builds binary packages only. `-us -uc` skips signing. The compile includes every contrib plugin.

```bash
DEB_BUILD_OPTIONS=parallel=$(nproc) dpkg-buildpackage -us -uc -b
```

`dpkg-buildpackage` writes one `.deb` per binary package: the IDE, the contrib plugins, the shared libraries, the architecture-independent data, and the plugin-development packages. It also writes debug-symbol packages. Those are not part of the release archive.

## 5. Pack the release archive

```bash
./debian/make-linux-release.sh
```

The script reads the version from `debian/changelog`, the architecture from `dpkg`, and the codename from `/etc/os-release`. On Ubuntu 22.04 amd64, with changelog version `20.03svn12027`, it prints:

```text
../codeblocks_20.03svn12027_amd64_jammy.tar.xz
```

The archive contains one directory of the same name. Debug-symbol packages are omitted. Upload that `.tar.xz` as the Linux release asset.

## 6. Install from the archive

`make-linux-release.sh` writes the `.tar.xz` in the **parent** of this source tree (same place as the loose `.deb` files). Run the blocks below from the **repository root** — the directory that contains `debian/changelog` and `README.debian.md`.

Set the archive path (paste this block first whenever you install or test a release):

```bash
cd /path/to/codeblocks-macos   # omit if you are already in the repository root

. /etc/os-release
PKG_VERSION="$(sed -n '1s/^codeblocks (\([^)]*\)).*/\1/p' debian/changelog)"
ARCH="$(dpkg --print-architecture)"
ARCHIVE="$(CDPATH= cd -- "$(dirname "$PWD")" && pwd)/codeblocks_${PKG_VERSION}_${ARCH}_${VERSION_CODENAME}.tar.xz"
echo "$ARCHIVE"
test -f "$ARCHIVE"
```

Ubuntu’s `/etc/os-release` defines a shell variable `VERSION` for the **distro** release. Use `PKG_VERSION` for the package version from `debian/changelog`, not `VERSION`.

Install from that file:

```bash
WORKDIR="$(mktemp -d)"
tar -xf "$ARCHIVE" -C "$WORKDIR"
cd "$WORKDIR/codeblocks_${PKG_VERSION}_${ARCH}_${VERSION_CODENAME}"
sudo apt install ./*.deb
```

`apt` resolves dependencies between the packages in that directory. A temporary unpack directory avoids mixing with an old unpacked folder in `~/Downloads` or `~/git`.

## 7. Test the release build

Test the same way an end user would: install **only** from the `.tar.xz`, not from loose `.deb` files next to the source tree.

Use the same `ARCHIVE` / `PKG_VERSION` / `ARCH` variables as in section 6 (repository root, `debian/changelog`, archive in the parent directory).

### Check the archive before install

```bash
tar -tJf "$ARCHIVE" | head -20
```

You should see one top-level directory and fourteen `.deb` files inside it. There must be no `*-dbg_*` or `*-dbgsym_*` packages.

### Install and verify versions

```bash
WORKDIR="$(mktemp -d)"
tar -xf "$ARCHIVE" -C "$WORKDIR"
cd "$WORKDIR/codeblocks_${PKG_VERSION}_${ARCH}_${VERSION_CODENAME}"
sudo apt install ./*.deb
dpkg -l 'codeblocks*' 'libcodeblocks*' 'libwxsmith*' 'wxsmith*' | awk -v v="$PKG_VERSION" '$1=="ii" && $3!=v {bad=1} END{exit bad}
/usr/bin/codeblocks --version 2>&1 | head -1
```

The `awk` line exits with status 0 only if all installed packages match `$PKG_VERSION`. `--version` should mention that version (not an older `20.03svn…` build).

### Smoke test: startup with a clean profile

Use a separate config directory so an old install or broken plugin state does not hide problems:

```bash
TEST_PROFILE="$(mktemp -d /tmp/cb-release-test-XXXXXX)"
codeblocks --user-data-dir="$TEST_PROFILE" &
sleep 8
pgrep -x codeblocks >/dev/null && echo "PASS: Code::Blocks is running" || echo "FAIL: process exited"
ls /tmp/codeblocks_dbgrpt-* 2>/dev/null | tail -1 || true
pkill -x codeblocks 2>/dev/null || true
```

The main window should appear without a crash dialog. If startup fails, open the newest folder under `/tmp/codeblocks_dbgrpt-*` and read `codeblocks.xml`.

### Optional: build and run a small project

In the GUI: **File → New → Project → Console application → C++**, then **Build → Build**, then **Build → Run**.

On Linux the output executable has **no extension** (for `test.cpp` the binary is `test` in the output folder). If a non-executable text file already has that name, **Run** fails with exit code **126** until **Build** replaces it with the linked program. Install a toolchain if the build log shows `g++` missing:

```bash
sudo apt install build-essential g++ gdb
```

**Debug → Step into** on a console program opens an xterm that runs `cb_debug_console_hold` (next to `codeblocks` in `/usr/bin`) so GDB has a TTY. If xterm reports `Can't execvp …/cb_debug_console_hold`, the helper was missing from the package — rebuild/reinstall after packaging includes `usr/bin/cb_debug_console_hold` in `debian/codeblocks.install`. Until you rebuild the `.deb`, build the helper locally and install it:

```bash
g++ -o /tmp/cb_debug_console_hold src/tools/DebugConsoleHold/main.cpp
sudo cp /tmp/cb_debug_console_hold /usr/bin/
```

If the console only shows `warning: GDB: Failed to set controlling terminal: Operation not permitted` and not your program output, install a current build of this fork: **`libdebugger.so`** must use the Linux console path (run/start shell redirects instead of GDB `tty`—stock Ubuntu GDB has no `inferior-tty-claim`), and **`cb_debug_console_hold`** should be current as above:

```bash
make -C src/sdk
make -C src/plugins/debuggergdb
sudo cp src/sdk/.libs/libcodeblocks.so.0.0.1 /lib/libcodeblocks.so.0.0.1
sudo cp src/plugins/debuggergdb/.libs/libdebugger.so /usr/lib/codeblocks/plugins/
```

Close any old Program Console xterms before debugging again (each session uses a fresh holder token).

After a successful test, upload the same `$ARCHIVE` file as the Linux release asset on GitHub.

## Notes

`debian/setup_control.sh` can be given a codename instead of `detect`:

```bash
./debian/setup_control.sh jammy
```

Do that only when the generated `debian/control` should target a release other than the one running the build.

`debian/rules` sets debhelper compatibility level 10. Level 13 rejects installed files that no `debian/*.install` list claims. The `codeblocks-headers` package has no `.install` file, so that one package can be empty. The IDE does not need it.
