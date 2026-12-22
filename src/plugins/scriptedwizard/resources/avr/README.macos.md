# AVR project wizard (macOS)

From **v4.10**, **File → New → Project → AVR Project** on Apple Silicon can detect or install an external AVR toolchain through Homebrew.

## Prerequisites

1. Install [Homebrew](https://brew.sh) yourself; the IDE does not install Homebrew.
2. On the wizard toolchain page, allow the **osx-cross/avr** tap when asked. Homebrew may require you to **trust** third-party formulae (`avr-gcc`, `avr-binutils`) before installation succeeds.
3. With default processor options (**Ext** / fuse files enabled), the build also needs **`srec_cat`** from the Homebrew **`srecord`** formula.

The wizard configures **GNU GCC Compiler for AVR** (`avr-gcc`). A successful build produces the usual firmware artifacts (including **`.hex`**).

## Run and upload

- **Run** does **not** execute an AVR **`.elf`** as a native macOS program. Use **Run** to upload when upload metadata is present, or upload the **`.hex`** with your usual tools.
- For the sample targeting **ATmega2560** on an **Arduino Mega**–class board, **Run** can upload via **arduino-cli**; then open **View → Arduino Serial Monitor** at **9600** baud to match the demo firmware.

Repeat wizard runs reuse the installed toolchain; they do not reinstall or re-trust without your consent.