# Arduino project wizard (macOS)

**File → New → Project → Arduino project** scaffolds a minimal **`arduino-cli`** sketch tree (`.ino`, `sketch.yaml`, custom **Build** target). **Build** compiles; **Run** / **Build and Run** upload via the Arduino plugin when the project is Arduino-managed.

From **v4.10A**, the wizard supports **AVR and SAMD** boards discovered by **`arduino-cli board list`**. The **Arduino core** (`arduino:avr`, `arduino:samd`, …) is chosen from the selected FQBN (`vendor:arch`), not hardcoded to AVR.

## Verified on macOS **(U)** **2026-12-24**

| Board | FQBN | Core |
|-------|------|------|
| **Adafruit Circuit Playground Express** | `arduino:samd:adafruit_circuitplayground_m0` | `arduino:samd` |
| **Arduino Mega / Mega 2560** | `arduino:avr:mega` | `arduino:avr` |

Build uses `arduino-cli compile --build-path build --libraries libraries` with **`default_fqbn` in `sketch.yaml`** (no `--fqbn` on the project build command). Upload and **View → Arduino Serial Monitor** at **9600** baud match the sample sketch. The Serial Monitor resolves **`arduino-cli`** from the **Arduino CLI** compiler profile, auto-detect, or **PATH** — it does not depend on which compiler the active project uses.

When the selected FQBN is **Circuit Playground Express** (`arduino:samd:adafruit_circuitplayground_m0`), the generated `.ino` uses the NeoPixel ring demo plus periodic **`Hello World`** on serial (same **9600** baud smoke test as the default template). Other boards keep the Serial / `LED_BUILTIN` example. On the board-core wizard step, Code::Blocks offers to install the **`Adafruit Circuit Playground`** library when it is missing (same Yes/No pattern as cores).

**Not** the same wizard as **File → New → Project → AVR Project** (`avr-gcc` direct; see [AVR README](../avr/README.macos.md)).

## Prerequisites

1. **`arduino-cli`** in a Code::Blocks **Arduino CLI** compiler profile (`AutoDetectCompiler` or manual install).
2. On macOS, the toolchain page can offer **Homebrew** install of the `arduino-cli` formula (explicit confirmation only).
3. Board cores: the wizard can run `core update-index` and `core install <vendor:arch>` when the FQBN’s core is missing.

No Adafruit extra package index is required for the verified Circuit Playground Express FQBN above (official **`arduino:samd`** core).

## Board selection

- **One connected board** — auto-selected; FQBN written to `sketch.yaml`.
- **Several boards** — pick from the list (first entry is a “select a board” prompt).
- **None connected** — choose **Arduino Uno (offline project)** explicitly → `arduino:avr:uno`.
- **Discovery failure** — shown separately from “zero boards”; fix CLI/USB and try again, or use the labeled offline Uno path.

## macOS USB

If the serial port never appears, check **System Settings → Privacy & Security** (accessory / USB authorization for the board). That is an OS permission issue, not a Code::Blocks defect.

After SAMD upload, macOS may briefly show a **CPLAYBOOT** “disk not ejected” notice when the board resets; that is expected.

## Windows and Linux

The same `wizard.script` runs on all platforms (no Homebrew on Windows/Linux). **CPX / Mega end-to-end validation** has been performed on **macOS only**; other platforms rely on the shared script and compiler profile without separate hardware sign-off.

Detail: [versioning_plan_v4_10A.md](../../../../../plans/versioning_plan_v4_10A.md).