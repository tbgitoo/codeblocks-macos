# Android Code::Blocks + Arduino CLI: Debugging Record

## Objective
Build and eventually upload a program for an **Adafruit Circuit Playground Express** from **Code::Blocks running natively on an Android ARM64 tablet** using Termux, Termux:X11 and XFCE. The immediate blocker is Arduino CLI board-package initialization, not yet compilation or uploading.

## Environment and established baseline
- Android Lenovo tablet, native ARM64 Termux environment, no PRoot/emulation reported.
- Code::Blocks fork runs under Termux:X11/XFCE, display `:1`. A Termux:Widget launcher was configured. C++ editing, compiling and Build and Run had worked previously.
- Adafruit Circuit Playground Express works when connected to a Mac. Android USB storage recognition was inconsistent (`CPLAYEXPRESS`, `0 B free`, USB rejected), so **USB upload from Android is not verified**.
- Go installed in Termux. User reported `go 1.27.5` earlier, but this was not independently captured from terminal output.
- Git responds with `git version 2.98.0` (user-reported).
- Arduino CLI was built locally from the public GitHub repository and runs, reporting version `0.0.0` (a source-build version, not evidence of a release version).

## Chronology: Arduino CLI source build
1. Initially `command -v arduino-cli` produced no output; Code::Blocks Arduino wizard said Arduino CLI unavailable.
2. `pkg search arduino` found no packages; Termux also warned no mirror/group selected.
3. Installed Go using `pkg install golang` (user confirmed installation).
4. Tried `go install github.com/arduino/arduino-cli@latest`; failed with a message about `replace directives` in Go modules.
5. Verified Git availability: `git --version` -> `git version 2.98.0`.
6. Tested GitHub access with `GIT_TERMINAL_PROMPT=0 git ls-remote https://github.com/arduino/arduino-cli.git HEAD`; returned a commit hash. Initial clone attempts had authentication/URL problems, including an omitted `https:`; eventually this succeeded:
   ```sh
   GIT_TERMINAL_PROMPT=0 git clone --depth 1 https://github.com/arduino/arduino-cli.git
   ```
7. Entered checkout with `cd arduino-cli`; user saw `go.mod` and `main.go`.
8. Ran `go build -o arduino-cli` (without the optional trailing `.`); completed with warnings but no reported errors.
9. Ran `./arduino-cli version` -> `0.0.0`.
10. Initial attempts to copy binary to Termux bin failed due to destination-path typing. This command returned silently:
    ```sh
    cp ./arduino-cli "$(command -v git | sed 's|/git$||')/"
    ```
    Then `arduino-cli version` -> `0.0.0` from PATH, confirming executable accessibility.

## Code::Blocks integration
- Closed Code::Blocks processes using `pgrep -a codeblocks` and `kill`; subsequent `pgrep` returned no processes.
- Termux:X11 was briefly disconnected; restarted X11/XFCE and reopened Code::Blocks.
- Arduino Project wizard progressed to a project-title page, indicating progress beyond the original CLI-unavailable message, **but complete integration is not verified**.
- Code::Blocks displayed a security warning for:
  ```sh
  /data/data/com.termux/files/usr/bin/arduino-cli board list --format json
  ```
  The same warning appeared repeatedly; user denied it and wizard stayed open. No reliable board-detection result was obtained.
- Wizard board list appeared to contain only **Arduino Uno**. We advised not to select Uno as a substitute for Circuit Playground Express.

## Adafruit board-support setup and failure
Commands attempted or discussed in Termux:
```sh
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://adafruit.github.io/arduino-board-index/package_adafruit_index.json
arduino-cli core update-index
arduino-cli core search adafruit
arduino-cli core install adafruit:samd
arduino-cli core list
arduino-cli core list --help
arduino-cli config dump
arduino-cli core list --skip-libraries-discovery
```

Observed results:
- `arduino-cli config dump` ultimately ran without error and user confirmed `package_adafruit_index.json` appeared in configuration. **Repository configured**, but this does not prove its index downloaded successfully.
- `arduino-cli core update-index` produced errors referring to `serial-discovery` and `mdns-discovery` as not installed.
- `arduino-cli core search adafruit` returned `no platforms matching your ...` (user paraphrase). No `adafruit:samd` entry was shown.
- `arduino-cli core install adafruit:samd` failed during **initializing instance**, with text involving **downloading builtin** and **no versions available** (partial user transcriptions; exact complete error not captured).
- `arduino-cli core list` also errored; `arduino-cli core list --help` displayed help successfully.
- `arduino-cli core list --skip-libraries-discovery` yielded `unknown flag`; **do not retry this unsupported flag**.
- `arduino-cli config dump` did not show a `daemon` section or `builtin`/`discovery` settings. This alone does not indicate a broken configuration.
- `arduino-cli config dump --verbose` was proposed, **not yet run or reported**.

## Known vs. hypothesis
**Confirmed by user reports:** Arduino CLI binary launches from PATH; Adafruit index URL is in config; core commands fail during initialization; the error mentions built-in discovery tools and no available versions.

**Not yet established:** Whether failure is due specifically to unsupported Android/ARM64 host packages, a stale/missing package index, network/download issues, or an Arduino CLI initialization bug. The complete error text, effective CLI version/commit, config path and index status have not been collected. The board package and toolchain are **not installed/verified**. Upload over Android USB is **not verified**.

## Suggested rational next investigation (read-only first)
1. Capture the **complete unedited stderr/stdout** of the failing command, not just fragments:
   ```sh
   arduino-cli core list 2>&1 | tee ~/arduino-cli-core-list.log
   ```
   This writes a diagnostic log, not a configuration change.
2. Record environment and executable identity:
   ```sh
   command -v arduino-cli
   uname -m
   go version
   arduino-cli version
   ```
3. Inspect CLI configuration and help without guessing flags:
   ```sh
   arduino-cli config dump
   arduino-cli core install --help
   arduino-cli core update-index --help
   ```
4. Inspect the full log to identify **which built-in tool, platform, and index** produced `no versions available`. Distinguish an unsupported host artifact from a failed download before changing configuration or patching code.
5. Only after resolving CLI initialization, check whether `adafruit:samd` is indexed, install it, and attempt a minimal **compile-only** Circuit Playground Express sketch. Treat upload/USB as a separate milestone.

## Target board
- Product: **Adafruit Circuit Playground Express** (SAMD21 family).
- Core: `adafruit:samd`.
- Expected board FQBN for later verification: `adafruit:samd:adafruit_circuitplayground_m0` (verify against the installed package before use).

## Boundaries / preservation
- Do not replace the working Code::Blocks or Arduino CLI binaries, change the Android launcher, install speculative packages, or patch the wizard during diagnosis.
- Preserve the known-good native Code::Blocks build and existing Termux/X11 setup.
- No need to troubleshoot Android file manager or USB uploading until the board toolchain can compile.

## References
- Arduino CLI repository: https://github.com/arduino/arduino-cli
- Adafruit board index: https://adafruit.github.io/arduino-board-index/package_adafruit_index.json

*This record is based on the conversational test reports, not a captured terminal transcript. Errors quoted approximately are explicitly labeled as such.*










## Update: Android USB access through Termux:API (subsequent tests)

### Motivation
USB access was prioritized ahead of compiler installation: successful compilation alone would not establish that Code::Blocks/Arduino tools could upload firmware to the physical Circuit Playground Express.

### Observations, in order
1. `ls /dev/bus/usb` returned **access denied** from Termux. Direct device-node access is restricted; this alone does not rule out Android USB Host API access.
2. `command -v termux-usb` returned `/data/data/com.termux/files/usr/bin/termux-usb`, proving the command-line helper was present.
3. Initially `termux-usb -l` hung until Ctrl+C; `timeout 10 termux-battery-status` also hung and timed out without output. This pointed to the Termux:API bridge rather than specifically USB.
4. The **Termux:API companion Android app was not installed**. After the user installed it, `termux-battery-status` returned JSON successfully.
5. With the board connected, `termux-usb -l` returned `/dev/bus/usb/001/002`.
6. `termux-usb -r /dev/bus/usb/001/002` displayed an Android permission prompt identifying **Adafruit Playground Express**. After Allow, Termux reported **Permission granted**.
7. The help text described `-e command` as executing a command with a USB file descriptor, and `-E` as passing the descriptor through the `TERMUX_USB_FD` environment variable rather than as a command argument.
8. Early attempts to invoke a subprocess failed with **too many arguments** or **No such device**, due in part to incorrectly constructed command syntax. These failures should **not** be treated as proof of a hardware or USB-access problem.
9. The corrected invocation succeeded:
   ```sh
   termux-usb -E -e env /dev/bus/usb/001/002
   ```
   The launched `env` process printed **`TERMUX_USB_FD=7`**. The value `7` is an OS-assigned handle, not a fixed device ID; it can change between invocations.

### Confirmed milestone
Android recognized the Adafruit board, granted USB access, and Termux:API successfully launched a native process with a USB file descriptor passed in its environment. This was achieved **without root**.

### Still unverified
- Whether a native USB-aware program can perform USB control or bulk transfers using that descriptor.
- Whether the board exposes a serial interface in its current firmware mode and whether that interface is usable through Android.
- Whether Arduino `serial-discovery` or an uploader can accept this descriptor directly; an adapter may be necessary.
- Firmware upload from Android and the Adafruit SAMD toolchain remain untested.

### Recommended next investigation
Use a small, read-only USB-aware native test program that accepts `TERMUX_USB_FD` and queries device/interface information using an Android-compatible USB access approach. Do not assume the file descriptor alone makes conventional `/dev/ttyACM*` discovery work. Keep board detection, data communication, and firmware upload as separate acceptance tests.

*These observations were reported interactively by the user; no full terminal transcript or native USB transfer log has yet been captured.*


## 1. Scope decision

**Do not replace, erase, or burn the Circuit Playground Express bootloader.** The immediate goal is to upload an ordinary sketch through the existing bootloader. Bootloader replacement and OpenOCD programming are out of scope.

Preserve the working native Android/Termux Code::Blocks environment, the existing Arduino CLI build, and the board's current firmware until a controlled upload test is explicitly approved.

## 2. Evidence from Adafruit `boards.txt`

The user inspected the Adafruit fork of ArduinoCore-samd and provided the Circuit Playground Express section:

```properties
adafruit_circuitplayground_m0.name=Adafruit Circuit Playground Express
adafruit_circuitplayground_m0.upload.tool=bossac
adafruit_circuitplayground_m0.upload.tool.default=bossac
adafruit_circuitplayground_m0.upload.protocol=sam-ba
adafruit_circuitplayground_m0.upload.use_1200bps_touch=true
adafruit_circuitplayground_m0.upload.wait_for_upload_port=true
adafruit_circuitplayground_m0.upload.native_usb=true
adafruit_circuitplayground_m0.build.mcu=cortex-m0plus
adafruit_circuitplayground_m0.build.f_cpu=48000000L
adafruit_circuitplayground_m0.bootloader.tool=openocd
```

The board's configured USB identifiers include VID `0x239A`, PID `0x8018` and PID `0x0018`; their precise runtime/bootloader mapping must be verified rather than assumed. The board's Arduino FQBN is expected to be `adafruit:samd:adafruit_circuitplayground_m0` once the core is installed.

**Conclusion:** Ordinary sketch upload selects `bossac` and the SAM-BA protocol. `openocd` is configured for bootloader operations, which are explicitly excluded.

## 3. Evidence from Adafruit `platform.txt`

```properties
tools.bossac.path={runtime.tools.bossac-1.7.0-arduino3.path}
tools.bossac.cmd=bossac
tools.bossac.upload.pattern="{path}/{cmd}" {upload.verbose} --port={serial.port.file} -U {upload.native_usb} -i -e -w -v "{build.path}/{build.project_name}.bin" -R
```

**Conclusion:** The selected tool dependency is `bossac-1.7.0-arduino3`, not `bossac18` or `bossacI`. The upload recipe launches an external executable, providing a plausible configuration hook for an Android-specific wrapper. This does **not** yet prove Arduino CLI can initialize or run a custom upload recipe on Android.

The normal upload sequence is expected to include a 1200-baud serial touch, USB re-enumeration into bootloader mode, and a BOSSA upload of the compiled `.bin` file. This sequence has not been demonstrated on the tablet.

## 4. Confirmed Android USB milestones

- Direct `ls /dev/bus/usb` from Termux was denied.
- The Termux:API companion Android app was installed; `termux-battery-status` then returned JSON.
- `termux-usb -l` enumerated `/dev/bus/usb/001/002`.
- Android requested permission to communicate with **Adafruit Playground Express**, and `termux-usb -r /dev/bus/usb/001/002` returned **Permission granted**.
- This command successfully launched `env` with an inherited authorized USB handle:

```sh
termux-usb -E -e env /dev/bus/usb/001/002
```

It printed `TERMUX_USB_FD=7`. The number 7 was incidental; the descriptor number is assigned at runtime and must never be hard-coded. The descriptor is useful only in the process to which it is passed or inherited. No USB control/serial transfer has yet been performed.

## 5. Architecture under investigation, not yet chosen

Preferred first hypothesis: **Arduino CLI upload recipe -> shell wrapper -> `termux-usb -e` -> native Android-compatible BOSSA**.

Possible outcomes:

1. Existing `bossac` can be compiled and adapted to use the inherited USB descriptor, with a wrapper and configuration only.
2. A narrowly modified BOSSA serial transport is required, while Arduino CLI remains unchanged.
3. Arduino CLI requires an additional discovery/configuration adaptation or, only as a fallback, a source change.

A wrapper can manage USB path selection and permission requests. It cannot by itself turn a raw USB device handle into a POSIX serial port; the transport/protocol implementation still needs verification. A device path such as `/dev/bus/usb/001/002` and an inherited FD such as `7` are both valid command-line representations, but opening the path directly is permission-restricted on Android.

## 6. Separate unresolved blockers

- Arduino CLI board-management commands previously failed during initialization, mentioning `serial-discovery`, `mdns-discovery`, `downloading builtin`, and `no versions available`. Full error output has not yet been captured.
- Adafruit's package index exposes Linux AArch64 archives, which are not automatically compatible with Android/Termux's Bionic environment.
- The Adafruit SAMD core, ARM cross-compiler, and uploader are not yet installed and tested on Android.
- USB access has been authorized and passed to a native process, but **actual USB communication and firmware upload remain unverified**.

## 7. Next bounded investigation (read-only)

1. Locate the **exact source and patches** for Arduino's `bossac-1.7.0-arduino3`, not merely a newer upstream BOSSA release.
2. Inspect its serial transport abstraction and the SAMD21 bootloader communication path. Determine whether it can accept an already-open descriptor and what Android USB interface operations are required.
3. Separately establish how Arduino CLI chooses discovery tools, initializes on Android, and selects upload recipes/overrides.
4. Design a harmless, read-only USB communication test before any firmware write or reset sequence.
5. Only after these investigations, decide whether wrapper/configuration alone is sufficient or whether a small BOSSA/Arduino CLI change is justified.

## Acceptance boundaries

- **No bootloader replacement or erase.**
- **No firmware upload yet.**
- **No speculative Arduino CLI fork or broad refactor.**
- Preserve macOS/Windows/Linux behavior and the existing working Android Code::Blocks baseline.
- Distinguish confirmed observations from hypotheses and capture exact logs before implementing changes.

## Source locations

- Adafruit SAMD core: https://github.com/adafruit/ArduinoCore-samd
- BOSSA upstream source: https://github.com/shumatech/BOSSA
- Arduino CLI source: https://github.com/arduino/arduino-cli
- Adafruit board package index: https://adafruit.github.io/arduino-board-index/package_adafruit_index.json

*This addendum records conclusions from the user-provided `boards.txt` and `platform.txt` excerpts and the interactive Termux tests. It does not claim that the proposed integration has been implemented or validated.*


# Investigation: Arduino-compatible BOSSA for Android/Termux USB (Circuit Playground Express)

**Mode:** Investigation only (no implementation, builds, uploads, or environment changes).  
**Related log:** [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](Android_CodeBlocks_ArduinoCLI_Debug_Log.md)  
**Date:** 2026-12-28  

Conclusions are tagged **CONFIRMED**, **SUPPORTED INFERENCE**, **UNVERIFIED**, or **BLOCKED**.

---

## 1. Executive summary

| Finding | Tag |
|--------|-----|
| Packaged tool **`bossac-1.7.0-arduino3`** is distributed by Arduino (`package_index.json`) as prebuilt archives; **no Android/Termux host** is listed. Closest flavor: `aarch64-linux-gnu`. | **CONFIRMED** |
| Authoritative source tree for Arduino’s fork is **`https://github.com/arduino/BOSSA`**. Git tag **`1.7.0`** → commit **`ae08c637814f4fb869747424bef4b87754928c1c`**. There is **no** git tag `1.7.0-arduino3` in that repository. | **CONFIRMED** / **UNVERIFIED** (tag↔binary identity) |
| **`bossac` talks to the SAM-BA bootloader over a POSIX serial abstraction** (`termios`, `read`/`write`, `select`, `TIOCM*` `ioctl`). It does **not** expose “adopt an already-open USB FD” or use **libusb** on the upload path. | **CONFIRMED** |
| **`TERMUX_USB_FD` from Termux:API is a USB device connection, not a TTY.** Feeding it to unmodified `PosixSerialPort::open()` implies **`tcgetattr` failure** and no upload. | **SUPPORTED INFERENCE** (from source + Termux user tests; no BOSSA I/O attempted) |
| **Arduino CLI can run a wrapper via `upload.pattern` / `platform.local.txt` without patching CLI**, but it **still requires** a serial port for 1200 bps touch and port-wait when those board flags are set, and **`runTool` splits the recipe like a normal argv vector** (shell only if the recipe explicitly invokes a shell). | **CONFIRMED** |
| **Current Adafruit SAMD index still depends on `bossac` `1.7.0-arduino3`**, while **`adafruit/ArduinoCore-samd` `main` sets Circuit Playground Express to `upload.tool=bossac18`** (different bossac lineage). Your debug log excerpts match the older **`tools.bossac`** recipe; plan for **both** tool IDs if cores differ by version. | **CONFIRMED** |
| **Board/core install on Android remains BLOCKED** by reported Arduino CLI initialization failures (`serial-discovery`, `mdns-discovery`, builtin downloads), independent of BOSSA. | **BLOCKED** (on tablet; corroborated by debug log, not re-run here) |

**Recommended direction (evidence-based, not approved for implementation):**  
**Approach B** (wrapper + narrow transport change in **`arduino/BOSSA` at the `1.7.0` line**) or **Approach C** (dedicated Android USB/CDC transport class behind `SerialPort`). **Approach A** (wrapper + stock `bossac` only) is **not supported** by the source architecture. **Approach D** (fork Arduino CLI) is **not justified** unless discovery/builtin-tool installation on Android cannot be satisfied by configuration, mocks, or manual tool layout.

**Bootloader safety:** This investigation did not perform uploads. Normal recipes use **chip erase (`-e`) and write (`-w`)** in application space with **`upload.offset`** (e.g. `0x2000` on current CPX `boards.txt`); that is the standard sketch path, **not** bootloader replacement via OpenOCD. Any future experiment must treat **`-e` / flash bounds** as a safety review item before first real write.

---

## 2. Investigation 1 — Exact BOSSA revision (`bossac-1.7.0-arduino3`)

### 2.1 Package metadata

**CONFIRMED** — Arduino official package index entry:

- **Tool name:** `bossac`  
- **Version string:** `1.7.0-arduino3`  
- **Host flavors (excerpt):** `aarch64-linux-gnu`, `arm-linux-gnueabihf`, `i686-pc-linux-gnu`, `x86_64-pc-linux-gnu`, `i686-mingw32`, `x86_64-apple-darwin`  
- **Example URL:** `https://downloads.arduino.cc/tools/bossac-1.7.0-arduino3-linuxaarch64.tar.gz`  
- **SHA-256 (aarch64):** `a098b2cc23e29f0dc468416210d097c4a808752cd5da1a7b9b8b7b931a04180b`  

Source: `https://downloads.arduino.cc/packages/package_index.json` (tool block at lines ~23448–23494 in a Dec 2026 fetch).

Adafruit board index **`package_adafruit_index.json`** lists the same Arduino-packaged tool as a **dependency** for many SAMD platform releases (e.g. **Adafruit SAMD Boards `1.7.17`** still includes `packager: arduino`, `name: bossac`, `version: 1.7.0-arduino3`), plus a separate Adafruit-hosted **`bossac` `1.8.0-48-gb176eee`** tool.

### 2.2 Git repository mapping

| Repository | Role | Tag / commit notes |
|------------|------|-------------------|
| **`arduino/BOSSA`** | **Primary fork used for Arduino IDE/CLI bossac builds** | Tags include `1.6.1-arduino`, **`1.7.0`** → **`ae08c637814f4fb869747424bef4b87754928c1c`**, `1.8`, `1.9.1-arduino7`, etc. **No `1.7.0-arduino3` tag.** |
| **`adafruit/BOSSA`** | Historical Adafruit fork; **diverges** from `arduino/BOSSA` (e.g. `Samba.cpp` differs) | Not the packager of `1.7.0-arduino3` in the index |
| **`shumatech/BOSSA`** | Upstream | Arduino fork branched years ago (`1.3a-arduino` …) |

**CONFIRMED:** `1.7.0` tag commit message: “Removed parallel build from mingw to avoid lockups” (`ae08c63`).

**UNVERIFIED:** Whether the **published** `bossac-1.7.0-arduino3-*.tar.gz` binaries were built **exactly** from `ae08c63` versus another commit on the 1.7.0 maintenance line. The `-arduino3` suffix is a **package-index revision** (third repackage of the 1.7.0 tool line), not a git tag in `arduino/BOSSA`.

**SUPPORTED INFERENCE:** Source for investigation should track **`arduino/BOSSA` @ `1.7.0` (`ae08c63`)**, then diff **adjacent** tags (`1.6.1-arduino` → `1.7.0` → `1.8`) for behavioral changes. **Do not** assume `adafruit/BOSSA` or latest `shumatech/BOSSA` match the packaged `1.7.0-arduino3` binary.

### 2.3 Arduino-specific patches (1.6.1-arduino → 1.7.0 sample)

**CONFIRMED** (git diff `293b738..ae08c63` on `arduino/BOSSA`): notable changes include:

- **`PosixSerialPort::open`:** open `_name` as full path first, then `/dev/` + name (supports `--port=/dev/ttyACM0` style).  
- **`Devices.h`:** SAMD/SAMR device table fixes (bootloader size, chip name typo).  
- **`Flasher.cpp`:** progress divisor guard for small images.  
- **`PortFactory.h`:** FreeBSD alongside OpenBSD.

Arduino maintenance import appears from early **`1.6-arduino`** era (e.g. commit `9935c86`, Cristian Maglie, 2015 — “Upped version to 1.6-arduino”, adds `arduino/make_package.sh`).

### 2.4 Relation to `bossac18` / `1.8.0-48-gb176eee`

**CONFIRMED:** Later SAMD cores use **`bossac18`** with tool version **`1.8.0-48-gb176eee`** (git-describe style tag on `arduino/BOSSA`, commit `b176eee` in history). Upload patterns differ (e.g. `--offset={upload.offset}`).

**CONFIRMED:** Current `adafruit/ArduinoCore-samd` **`boards.txt`** sets `adafruit_circuitplayground_m0.upload.tool=bossac18` (not `bossac`).

Your debug log **`platform.txt`** excerpt for `tools.bossac` + `bossac-1.7.0-arduino3` remains **valid for that tool id**; installed core version determines which **`upload.tool`** the board actually uses.

---

## 3. Investigation 2 — Serial transport architecture

Repository paths below refer to **`arduino/BOSSA`**, directory **`src/`**, tag **`1.7.0`** unless noted.

### 3.1 Layering

| Layer | Files | Responsibility |
|-------|--------|----------------|
| CLI | `bossac.cpp` | Parses `--port`, `-U`/`--usb-port`, optional `-a`/`--arduino-erase` (1200 baud touch **inside bossac**), invokes `Samba::connect` |
| Port factory | `PortFactory.h`, `LinuxPortFactory.cpp` | Selects `PosixSerialPort`; enumerates `/dev/ttyUSB*`, `ttyACM*`, `ttyS*` |
| Transport | `SerialPort.h`, `PosixSerialPort.cpp` | Virtual serial API |
| Protocol | `Samba.cpp`, `Samba.h` | SAM-BA over byte stream (USB path skips RS-232 autobaud) |

**CONFIRMED:** `PortFactory.h` maps `__linux__` → `LinuxPortFactory`; other platforms are Win/OS X/BSD; **`#error "Platform is not supported"`** for anything else. Termux **defines `__linux__`**, so BOSSA **would compile the Linux path** on Android targets, not a dedicated Android port.

### 3.2 How `bossac` selects and opens a port

**CONFIRMED** — `bossac.cpp` (≈365–397):

- `--port=PORT` → `config.portArg` (string).  
- If `--port` omitted → `portFactory.def()` → **`/dev/ttyACM0`** on Linux (`LinuxPortFactory.cpp` ≈105–107).  
- `Samba::connect(portFactory.create(config.portArg[, usbFlag]))`.

**CONFIRMED** — `PosixSerialPort::open` (`PosixSerialPort.cpp` ≈61–79):

1. `open(_name.c_str(), O_RDWR | O_NOCTTY | O_NDELAY)`  
2. On failure, `open("/dev/" + _name, …)`  
3. **`tcgetattr`** — failure closes port and returns false (≈81–84).

**CONFIRMED:** Arduino SAMD upload recipe passes **`--port={serial.port.file}`** (basename like `ttyACM0`), relying on the `/dev/` fallback.

### 3.3 FD ownership

**CONFIRMED:**

- **`PosixSerialPort`** stores **`_devfd`**, opens in **`open()`**, closes in **`close()`** and destructor (`PosixSerialPort.cpp` ≈55–58, 205–210).  
- **No API** to construct from an existing FD or `TERMUX_USB_FD`.  
- **Samba** holds `SerialPort::Ptr _port`; **`disconnect()`** calls **`_port->close()`** (`Samba.cpp` ≈186–189).

### 3.4 Abstraction and Samba OS dependencies

**CONFIRMED** — `SerialPort` interface (`SerialPort.h` ≈36–72): `open`, `close`, `read`, `write`, `get`, `put`, `timeout`, `flush`, `setDTR`, `setRTS`, `isUsb`.

**CONFIRMED** — `Samba::connect` (`Samba.cpp` ≈146–183):

- If `isUsb()` → try **`open(230400)`** then `init()`; USB init **skips** RS-232 autobaud (`Samba::init` ≈84–96).  
- Else serial autobaud path at configurable `bps`.  
- SAMD USB read chunk workaround: **63-byte USB read cap** when version string contains `[Arduino:` (`Samba.cpp` ≈133–137).

**CONFIRMED** — POSIX calls in transport:

| Mechanism | Use |
|-----------|-----|
| `termios` / `tcgetattr` / `tcsetattr` / `cfsetispeed` | Baud and raw mode |
| `read` / `write` | Payload |
| `select` | Read timeouts (`timeout()` sets `_timeout`, used in `read`) |
| `ioctl(TIOCM*)` | DTR/RTS (1200 bps touch path in `bossac` uses `setRTS`/`setDTR`) |
| `fsync` | `flush()` |

### 3.5 `bossac` 1200 bps touch (inside BOSSA, distinct from Arduino CLI)

**CONFIRMED** — `bossac.cpp` ≈368–381: flag **`-a` / `--arduino-erase`** opens port at **1200**, **`setRTS(true)`**, **`setDTR(false)`**, then **closes**.

**CONFIRMED:** Standard Adafruit **`tools.bossac.upload.pattern`** from your log does **not** pass **`-a`**; it passes **`-i`** (info), **`-e`** (erase), **`-w`**, **`-v`**, **`-R`**. So **1200 bps bootloader entry for CPX is expected from Arduino CLI**, not from this bossac invocation.

---

## 4. Investigation 3 — Android USB / Termux compatibility

### 4.1 What Termux has demonstrated (from your log)

**CONFIRMED (user-reported, cited in debug log):**

- Direct `/dev/bus/usb` access from Termux denied.  
- `termux-usb -l` → `/dev/bus/usb/001/002`.  
- Permission grant on Adafruit device.  
- `termux-usb -E -e env …` → child sees **`TERMUX_USB_FD=<n>`**.  
- **No** USB read/write or CDC traffic demonstrated.

### 4.2 Can POSIX serial use the Termux USB FD?

**SUPPORTED INFERENCE → effectively NO** for unmodified BOSSA:

- USB FD is **not** guaranteed to be a **character device supporting `termios`**.  
- `PosixSerialPort::open` always uses **`open(path)` + `tcgetattr`**.

**UNVERIFIED:** Whether any Android build exposes a **`/dev/ttyACM*`** node for CPX when USB is granted (typical phones/tablets **do not** expose kernel CDC-ACM to Termux without root/custom kernel).

### 4.3 libusb / ioctl / CDC

**CONFIRMED:** BOSSA **`bossac` upload path does not use libusb** in the examined tree; it assumes **kernel CDC-ACM → TTY** or RS-232.

**SUPPORTED INFERENCE:** Using `TERMUX_USB_FD` would require **either**:

- Userspace **USB CDC-ACM** (bulk/int endpoints) via **Android USB APIs** (JNI/Java layer in Termux:API ecosystem) or **libusb** with a backend that accepts the **passed FD** (e.g. Linux `libusb_wrap_sys_device` — **UNVERIFIED** on Android/Bionic and not wired in BOSSA today), **or**  
- A **proxy** that turns the FD into a **pseudo-TTY** (not investigated; would be custom infrastructure).

### 4.4 Bootloader USB interface

**SUPPORTED INFERENCE** (board metadata + Arduino practice):

- CPX SAMD21 uses **native USB**; `upload.native_usb=true` → bossac **`-U true`** → USB branch in `Samba::connect`.  
- Bootloader presents **USB CDC-ACM**-style serial SAM-BA (same family as desktop `ttyACM`).  
- **VID/PID:** Application IDs in current `boards.txt` include **`0x239A` / `0x8018`**; bootloader PID **`0x0018`** appears in community docs for SAMD21 Adafruit bootloaders — **UNVERIFIED** on your tablet without a capture after 1200 bps touch.

**CONFIRMED:** Termux enumeration identified **“Adafruit Playground Express”** at the **application** USB identity; **post-bootloader** identity was **not** captured in the log.

---

## 5. Investigation 4 — Bootloader transition sequence

### 5.1 End-to-end upload actors (Circuit Playground Express, `bossac` tool)

| Step | Actor | Mechanism |
|------|--------|-----------|
| 1200 bps touch | **Arduino CLI** | `upload.use_1200bps_touch=true` → `serialutils.Reset` before recipe (`commands/service_upload.go` ≈498–553) |
| USB disconnect / re-enumerate | **Board firmware + OS** | Not Termux-tested |
| Wait for upload port | **Arduino CLI** | `upload.wait_for_upload_port` + **pluggable discovery** (`serial-discovery`) watching ports |
| Port properties in recipe | **Arduino CLI** | Sets `serial.port`, `serial.port.file` from discovered port (≈556–563) |
| SAM-BA session | **`bossac`** | `--port=…`, `-U true`, connect at 230400 USB |
| Erase / write / verify / reset | **`bossac`** | Recipe flags **`-e -w -v -R`** (and **`-i`** display info) |

**CONFIRMED:** Arduino CLI **does not** pass `termux-usb` or `TERMUX_USB_FD` into recipes; only expanded properties and tool path.

### 5.2 Android permission re-acquisition

**SUPPORTED INFERENCE:**

- After 1200 bps touch, USB **disconnect/reconnect** likely yields a **new** device instance.  
- Android may require **new USB permission**; `termux-usb` path/FD from before reset may be **stale**.  
- A single long-lived wrapper must handle **two phases** (application port + bootloader port) — **UNVERIFIED** without experiment.

### 5.3 Linux `/dev/ttyACM` assumptions

**CONFIRMED** in code: `LinuxPortFactory` and recipes assume **serial discovery** provides a **port address** string compatible with `open` + `termios`. **Termux has not shown** `ttyACM` nodes for this board.

---

## 6. Investigation 5 — Arduino CLI integration

### 6.1 Invoking upload tools

**CONFIRMED** — `commands/service_upload.go`:

- Recipe from **`upload.pattern`** (or `program.pattern` / `bootloader.pattern`).  
- **`props.ExpandPropsInString(recipe)`** then **`properties.SplitQuotedString`** → **`paths.NewProcess(toolEnv, cmdArgs...)`** (≈708–737).  
- **Not implicitly `/bin/sh -c`** unless the recipe string invokes a shell.

**SUPPORTED INFERENCE:** A wrapper can be used by setting e.g. `tools.bossac.cmd=bossac-termux-wrapper.sh` and/or overriding **`tools.bossac.upload.pattern`** to call that script, provided the script path is in the expanded recipe.

### 6.2 `platform.local.txt`

**CONFIRMED** — `internal/arduino/cores/packagemanager/loader.go` ≈291–296: **`platform.local.txt`** in the platform folder is merged after **`platform.txt`**. Can override `tools.bossac.*` without editing the core package.

### 6.3 Custom uploader without CLI patch

**CONFIRMED:** `boards.txt` **`upload.tool=<id>`** selects `tools.<id>.*` recipes. New tool id + definitions in `platform.local.txt` is supported by the platform spec model Arduino CLI implements.

### 6.4 Discovery / initialization vs upload

**CONFIRMED** — `loader.go` ≈299–304: platforms without custom pluggable discovery get **`builtin:serial-discovery`** and **`builtin:mdns-discovery`** requirements.

**BLOCKED** (tablet, per debug log): **`core install` / `core list`** fail during instance initialization when builtin discovery tools are missing or unavailable for the host. **Upload integration cannot be end-to-end tested** until cores, cross-compiler, and discovery/tooling issues are resolved — **even if** a custom bossac binary existed.

**SUPPORTED INFERENCE:** On **linux/arm64**, Arduino CLI may select **`bossac-1.7.0-arduino3-linuxaarch64.tar.gz`** (`tools.go` flavor matching). That binary targets **glibc Linux**, not **Android Bionic** — likely **non-runnable** in Termux without a rebuild (**UNVERIFIED** without `file`/`ldd` on device).

### 6.5 Upload port CLI bypass (hypothesis for Android)

**SUPPORTED INFERENCE:** Supplying **`--port`** / upload port flags to Arduino CLI might skip some discovery for the **touch** step if a serial address exists; with **no** `ttyACM`, touch still **fails or is skipped** (`Skipping 1200-bps touch reset: no serial port selected!` — `service_upload.go` ≈510–511). **Bootloader entry would then require an alternate manual reset/double-tap strategy** — **UNVERIFIED** and out of scope for this read-only pass.

---

## 7. Investigation 6 — Approaches A–D

| Approach | Feasibility | Code / config | Android deps | Maintenance | Bootloader safety | Unknowns |
|----------|-------------|---------------|--------------|-------------|-------------------|----------|
| **A. Wrapper + stock bossac** | **Low** | `platform.local.txt` only | termux-usb | Low | Same as desktop recipe risks | FD≠TTY; dual USB permission; no ttyACM |
| **B. Wrapper + modified serial transport** | **Medium** | `arduino/BOSSA` `SerialPort` impl + Termux launch glue | Termux:API, possibly JNI/USB | Medium (track `1.7.0` line) | Same recipe semantics; review `-e`/offset | CDC on SAMD21 via USB FD; touch still in CLI |
| **C. Separate Android USB transport** | **Medium–high** | New class implementing `SerialPort` or parallel path | Android USB stack | Higher | Isolated testing possible | Effort vs B; protocol parity |
| **D. Patch Arduino CLI** | **Low priority** | Go changes for discovery/upload | Built-in tool binaries for Android | High | Unchanged bossac semantics | Only if config cannot supply ports/tools |

**Do not prefer D** without exhausting **`platform.local.txt`**, manual tool install paths, and mocked/custom **`serial-discovery`** for Termux.

---

## 8. Recommended architecture (pending approval)

**SUPPORTED INFERENCE** (smallest evidence-backed stack):

1. **Unblock Arduino CLI** on Android enough to install **`adafruit:samd`** and ARM GCC (builtin discovery / tool binaries / host flavor — separate track from BOSSA).  
2. **Target source:** `arduino/BOSSA` @ **`1.7.0` (`ae08c63`)** for behavior matching **`bossac-1.7.0-arduino3`**, unless binary forensics prove otherwise.  
3. **Upload glue:** `platform.local.txt` → **`tools.bossac.upload.pattern`** invoking a **Termux-aware wrapper** that: requests USB permission, spawns **`bossac-android`** (or patched `bossac`) under **`termux-usb -E`**, passes **`TERMUX_USB_FD`**, handles **re-enumeration** after CLI 1200 bps touch.  
4. **Transport:** **Approach B** — implement **`SerialPort`** backend that speaks **CDC-ACM SAM-BA** over the **`TERMUX_USB_FD`** (Approach C if B proves too entangled with `PosixSerialPort`).  
5. **Keep Arduino CLI unpatched** initially; only revisit **discovery** if serial-monitor/discovery cannot be satisfied on Android without mocks.

**Wrapper alone is insufficient** — **CONFIRMED** from source review.

---

## 9. Unresolved questions

1. **Exact git commit** for official `bossac-1.7.0-arduino3` aarch64 binary (**UNVERIFIED**).  
2. **Will `linuxaarch64` bossac run at all on Termux?** (**UNVERIFIED** on device.)  
3. **Does CPX expose a Termux-visible serial device** after permission, before/after touch? (**UNVERIFIED**.)  
4. **Bootloader USB PID/VID** on your tablet after touch (**UNVERIFIED**).  
5. **Second USB permission** after re-enumeration — user flow (**UNVERIFIED**).  
6. **Which bossac** your installed SAMD core will use (`bossac` vs `bossac18`) for CPX (**depends on core version**).  
7. **Complete Arduino CLI init error** text and whether Android ARM64 is a supported builtin-tool host (**BLOCKED** until logged on tablet).

---

## 10. Proposed next investigation / experimental milestone (requires explicit approval)

**Not authorized in this task.** Suggested **read-only → harmless I/O** sequence for a future approval gate:

1. **Tablet:** Capture full `arduino-cli core list` / `core install` logs; `uname -a`; `file` on any downloaded `bossac`.  
2. **Read-only USB:** Under `termux-usb -E`, small native helper (approved separately) that **only** lists USB descriptors/interfaces for CPX **application** and, after **manual double-tap reset** (no automated 1200 bps), **bootloader** — **no flash writes**.  
3. **Desktop cross-check:** Run unmodified `bossac -i -d` against CPX on Linux/macOS for SAM-BA version string baseline.  
4. **Only after 1–3:** Design **`SerialPort`** FD backend scope against **`1.7.0`** sources.

---

## 11. Source references

| Resource | URL / identifier |
|----------|------------------|
| Arduino BOSSA fork | https://github.com/arduino/BOSSA — tag **`1.7.0`** → **`ae08c637814f4fb869747424bef4b87754928c1c`** |
| Adafruit BOSSA fork | https://github.com/adafruit/BOSSA — not indexed as `1.7.0-arduino3` source |
| Upstream BOSSA | https://github.com/shumatech/BOSSA |
| Adafruit SAMD core | https://github.com/adafruit/ArduinoCore-samd |
| Arduino CLI | https://github.com/arduino/arduino-cli — upload path `commands/service_upload.go` (`runProgramAction`, `runTool`) |
| Arduino package index | https://downloads.arduino.cc/packages/package_index.json — tool `bossac` `1.7.0-arduino3` |
| Adafruit board index | https://adafruit.github.io/arduino-board-index/package_adafruit_index.json |
| Termux / USB user evidence | [Android_CodeBlocks_ArduinoCLI_Debug_Log.md](Android_CodeBlocks_ArduinoCLI_Debug_Log.md) §4–§6 |

### Key source excerpts (line numbers refer to `arduino/BOSSA` @ `1.7.0`, `src/`)

- `PosixSerialPort.cpp` — `open()`/`tcgetattr`/FD lifecycle: lines ≈61–84, 205–210, 213–251  
- `LinuxPortFactory.cpp` — port names, default `/dev/ttyACM0`: ≈48–107  
- `bossac.cpp` — `--port`, `-U`, `-a` touch, `Samba::connect`: ≈365–397, 368–381  
- `Samba.cpp` — USB vs serial `init`, `connect` baud strategy, 63-byte USB read: ≈74–137, 146–183  
- `SerialPort.h` — transport interface: ≈36–72  
- `PortFactory.h` — Linux selection / unsupported platforms: ≈51–66  

Arduino CLI (`arduino/arduino-cli`):

- `commands/service_upload.go` — 1200 bps touch, `serial.port.file`, `runTool`: ≈464–594, 708–762  
- `internal/arduino/cores/packagemanager/loader.go` — `platform.local.txt`, discovery defaults: ≈291–304  
- `internal/arduino/cores/tools.go` — `linux,arm64` → `aarch64-linux-gnu` tool flavor: ≈143–169  

---

*End of investigation report. No implementation authorized.*


## Addendum: USB-A1 native libusb access confirmed (2026-12-28)

### Priority decision
Focus on USB communication in normal application mode first. The Circuit Playground Express can be programmed on a Mac for test firmware. Android BOSSA uploading, bootloader replacement, and Arduino CLI integration are deferred.

### Known-good firmware
The existing Code::Blocks wizard sketch was uploaded on the Mac. Its red LED animation works, and the Mac serial monitor receives "Hello World" about every two seconds. No firmware changes are needed for the next Android test.

### Termux setup and proof
- Termux libusb 1.0.30 for AArch64 installed; `dpkg -s libusb` confirmed installation.
- The installed header declares `libusb_wrap_sys_device`; `nm -D $PREFIX/lib/libusb-1.0.so` confirmed that the library exports it.
- A native C++ program was compiled in Termux using `clang++ main.cpp -o usbtest -lusb-1.0`.
- Important order: enumerate, request permission, then launch the program. Permission is NOT assumed to be automatic during execution.

```sh
termux-usb -l
termux-usb -r /dev/bus/usb/001/002
termux-usb -E -e ./usbtest /dev/bus/usb/001/002
```

The device path is an example from this test and may change on reconnect. Android returned "Permission granted" after the explicit `-r` request. The final command then printed:

```text
Termux USB Test
USB FD: 7
Vendor ID: 0x239a
Product ID: 0x8018
USB configurations: 1
```

### Confirmed conclusions
- `termux-usb` successfully passed an authorized USB device descriptor to a native AArch64 process without root.
- Termux libusb 1.0.30 successfully used `libusb_wrap_sys_device()` on that descriptor and obtained the USB device descriptor.
- VID 0x239a and PID 0x8018 match the expected Adafruit board identity in normal mode.
- FD 7 is a runtime-assigned handle, not a constant. Never hard-code it.

### Not yet proven
- USB interface/endpoint types and CDC-ACM configuration.
- Claiming interfaces, setting line state, or receiving serial data over USB.
- Receiving the sketch's "Hello World" in Termux.
- Android firmware uploading, BOSSA integration, or bootloader-mode communication.

### Next bounded milestone: USB-A2
Extend the native C++ test to enumerate USB interfaces and endpoint descriptors in normal mode, without changing the board firmware. After reviewing the result, implement a minimal read-only receiver for "Hello World" using the existing authorized USB connection. Keep all firmware writes, erases, bootloader replacement, and Arduino CLI changes out of scope.

### Documentation note
This addendum supersedes earlier statements that `libusb_wrap_sys_device` on Android/Termux was unverified. It is now verified for the tested descriptor-read operation, but not yet for USB data transfers.

## Addendum: USB-A2 CDC interface enumeration confirmed (2026-12-28)

### Test context
The Adafruit Circuit Playground Express runs the existing wizard sketch, which prints "Hello World" over USB serial approximately every two seconds. On the Android AArch64 tablet, Termux libusb 1.0.30 uses the authorized USB descriptor passed by termux-usb. The test source and executable are named test_libusb.cpp and test_libusb.

### Reproducible commands
```sh
clang++ test_libusb.cpp -o test_libusb -lusb-1.0
termux-usb -l
termux-usb -r /dev/bus/usb/001/002
termux-usb -E -e ./test_libusb /dev/bus/usb/001/002
```
The USB device path may change. Always use the current path returned by -l. Request permission with -r before execution.

### Observed USB descriptors
```text
Interfaces: 2
Interface 0, class 0x02
  Endpoint 0x81
Interface 1, class 0x0a
  Endpoint 0x02
  Endpoint 0x83
```

Interpretation:
- Interface 0, class 0x02: CDC communications/control interface.
- Interface 1, class 0x0a: CDC data interface.
- Endpoint 0x81: device-to-host, likely CDC notification endpoint.
- Endpoint 0x02: host-to-device, likely CDC data OUT endpoint.
- Endpoint 0x83: device-to-host, likely CDC data IN endpoint.

### Confirmed and pending
CONFIRMED: Native libusb can inspect the board's active USB configuration through termux-usb without root. The descriptors are consistent with CDC-ACM serial communication in normal application mode.

NOT YET VERIFIED: Interface claiming, endpoint transfer types, actual USB reads, DTR/control-line requirements, or receiving "Hello World" in Termux. No firmware changes, uploads, or bootloader operations were performed.

### Next milestone: USB-A3
Extend test_libusb.cpp to claim interface 1 and attempt a bounded bulk IN read from endpoint 0x83. If necessary, inspect endpoint attributes and investigate CDC DTR control before further tests. Preserve the existing sketch and keep all flash/bootloader operations out of scope.

# USB-A3: Successful USB data reception through Termux
-----------------------------------------------------

Test program:
test_USB_com_Adafruit.cpp

Environment:
Android ARM64, Termux, native C++, libusb-1.0

Objective:
Establish USB communication with the Adafruit board
without root access, using Android's USB authorization
mechanism and Termux.

Implementation:
- Obtain an authorized USB file descriptor through
  TERMUX_USB_FD.
- Initialize libusb.
- Wrap the existing file descriptor using
  libusb_wrap_sys_device().
- Read USB device and configuration descriptors.
- Inspect interfaces and endpoint addresses.
- Check kernel driver status for interface 1.
- Enable automatic kernel driver detachment.
- Claim USB interface 1.
- Perform bulk IN transfers on endpoint 0x83.
- Use a 256-byte receive buffer and 3000 ms timeout.
- Attempt up to 10 transfers.
- Release the interface and close the USB handle.


Usage sequence

To get the newest repo version (assuming we are currently at repo root, in termux)
```bash
git pull
```

To compile the test file:
```bash
cd android
clang++ test_USB_com_Adafruit.cpp -o test_libusb -lusb-1.0
```

To list the usb devices currently available
```bash
termux-usb -l
```

To get Android USB permission (assuming the listing gave /dev/bus/usb/001/002)
```bash
termux-usb -r /dev/bus/usb/001/002
```

To run the compiled test program
```bash
termux-usb -E -e ./test_libusb /dev/bus/usb/001/002
```


Observed output:
```text
Termux USB Test
USB FD: 7
Interfaces: 2
Interface 0, class 0x02
  Endpoint 0x81
Interface 1, class 0xa
  Endpoint 0x2
  Endpoint 0x83
Vendor ID: 0x239a
Product ID: 0x8018
USB Configurations: 1

USB-A3: Claiming CDC data interface 1...
Kernel driver status: ACTIVE
Auto-detach setup: LIBUSB_SUCCESS / LIBUSB_TRANSFER_COMPLETED
Interface claimed sucessfully.
Waiting for Hello World...
Zero-length transfer
Hello World
Hello World
Hello World
Hello World
Hello World
```

Result:
SUCCESS - USB data reception demonstrated.

The native Termux application successfully received
repeated Hello World messages from the Adafruit board
through libusb bulk transfers.

An initial zero-length transfer was observed.
Subsequent transfers returned application data.

Conclusions:
- Android-authorized USB access through Termux works.
- libusb_wrap_sys_device() provides a usable handle.
- USB interface 1 can be claimed in this configuration.
- Bulk IN endpoint 0x83 successfully transfers data.
- Root access was not required.
- Direct USB communication from native C++ is feasible.

Limitations:
- Only USB reception has been demonstrated.
- USB transmission has not been tested.
- Long-term stability has not been established.
- Disconnect/reconnect behavior remains untested.
- Integration with arduino-cli remains untested.
- The initial zero-length transfer is not yet explained.

Status:
USB-A3 completed successfully for basic data reception.
Preserve this source as a known-working baseline.


# PTY bridge
https://github.com/skikozou/Termux-serial-tty
forked to
https://github.com/tbgitoo/Termux-serial-tty
pkg install ncurses-utils
pkg install pkg-config
cd ~/git
git clone https://github.com/tbgitoo/Termux-serial-tty
make
make ptyserial


termux-usb -r /dev/bus/usb/001/002
export LD_LIBRARY_PATH="$PWD/bin"
termux-usb -e ./ptyserial /dev/bus/usb/001/002



PTY-S1: USB CDC-ACM to POSIX PTY reception verified
Date: 2026-12-28

Device: Adafruit Circuit Playground Express
VID:PID: 239a:8018
Environment: Android ARM64 / Termux / libusb

Bridge:
Modified Termux-serial-tty CDC-ACM fork (https://github.com/tbgitoo/Termux-serial-tty
,commit 2fad53d)
Changes:
- Added Circuit Playground Express device recognition.
- Selected Adafruit-specific bulk endpoints:
  IN  0x83
  OUT 0x02
- Preserved existing Roomba endpoint configuration.
- Made PTY slave identification explicit.

Observed:
PTY slave: /dev/pts/0
Received repeated "Hello World" messages approximately
once per second through the PTY.

Result:
SUCCESS - End-to-end USB CDC-ACM reception through
a POSIX pseudo-terminal demonstrated without root.

Not yet verified:
- USB bulk OUT / bidirectional communication.
- Baud-rate and DTR/RTS propagation.
- USB disconnect/reconnect handling.
- Arduino CLI serial discovery.
- BOSSA upload compatibility.
- Firmware compilation or uploading.

Preserve this working bridge revision as the PTY-S1 baseline.


## Addendum: PTY-S2 bidirectional USB serial verified (2026-12-29)

### Baseline
- Android ARM64 / Termux, no root.
- Adafruit Circuit Playground Express in normal application mode.
- USB-to-PTY bridge: https://github.com/tbgitoo/Termux-serial-tty
- Previously verified bridge revision: 2fad53d (short SHA).
- PTY slave reported in this test: /dev/pts/0 (dynamic; do not hard-code).

### Board firmware
The current sketch retains nonblocking 200 ms LED animation and periodic
"Hello World" output. It also reads newline-terminated commands and uses:

```cpp
if (strcmp(buffer, "ping") == 0) {
    Serial.println("pong");
}
```

The command is LOWERCASE and case-sensitive. The Mac was used to upload
this test firmware; Android firmware upload was not attempted.

### Test sequence
Terminal 1: keep the existing ptyserial USB bridge running after USB
enumeration and permission authorization.

Terminal 2 (use the PTY path actually reported by the bridge):

```sh
stty -F /dev/pts/0 raw -echo
cat /dev/pts/0 &
printf 'ping\n' > /dev/pts/0
```

The background cat process continues printing "Hello World" and can
visually overwrite the shell prompt. Pressing Enter showed that the prompt
was available; the ampersand was not ignored. No third terminal is needed.

### Observed result
- Periodic "Hello World" continued to arrive through the PTY.
- After sending the lowercase ping command, the terminal showed:

```text
~$ pong
```

CONFIRMED: bidirectional application-level USB CDC-ACM communication through
the native Termux USB-to-PTY bridge. Data traveled Android -> PTY -> USB ->
Circuit Playground Express, and the board's response returned over USB -> PTY
-> Termux. No root access or Arduino CLI/BOSSA modification was required.

### Cautions and remaining work
- An earlier third Termux session reported that /dev/pts/0 was inaccessible;
  the cause was not established. The successful test used Terminal 2.
- This does not establish general PTY accessibility across all sessions.
- Baud-rate and DTR/RTS propagation, reconnect handling, longer-running
  robustness, Arduino CLI discovery, BOSSA compatibility, and Android firmware
  upload remain unverified.
- Preserve the known-good PTY-S1 bridge and this PTY-S2 test before changes.

### Next technical milestone
Test serial-control behavior (baud changes, DTR/RTS) separately, without
resetting or flashing the board unless explicitly approved. Do not confuse
bidirectional payload success with a complete Arduino upload workflow.
