# Code::Blocks plugin wizard (Windows)

From **v4.11.1**, **File → New → Project → Code::Blocks plugin** creates a native **`.dll`** that loads into Code::Blocks. You do not point the project at a source checkout: the wizard copies headers and import libraries into your project **`sdk\`** tree and links against **`codeblocks.dll`** and the wxWidgets **3.3** monolithic DLL inside the Code::Blocks **install directory** you select.

## New project

The wizard copies **`sdk\`** (compile-time headers, import libraries, and metadata) and **`win\`** (helper scripts) into the project folder. The **`.cbp`** lists your sources and helpers only — not every SDK header.

The wizard sets **`cb_host_dir`** to your chosen install root (for example `C:\Program Files\CodeBlocks` or a copy under `src\output33_64` from this repository).

## Build

- **Build** compiles your sources and links **`codeblocks`** and **`wxmsw33u`** using libraries from the project **`sdk\`** and the host install directory.
- Pre-build runs **`win\verify-plugin-host-sdk.bat`**, comparing project **`sdk\metadata`** with the wizard SDK bundled inside **`$(cb_host_dir)`**. After upgrading Code::Blocks, recreate the project or refresh **`sdk\`** from a matching install if identities no longer match.
- Post-build: **`manifest.xml`** → **`<name>.zip`**, then **`<name>.cbplugin`** (DLL + zip) for optional distribution. **Info-ZIP** **`zip.exe`** must be on **`PATH`** (see root **[README.windows.md](../../../../../README.windows.md)**).

Outputs in the project directory: **`<name>.dll`**, **`<name>.zip`**, **`<name>.cbplugin`**.

## Run (user-local install)

**Run** does not execute the plugin like a console program. On Windows wizard projects it means:

1. Confirm the install dialog.
2. Copy **`<name>.dll`** and **`<name>.zip`** into your user Code::Blocks data (the install directory is **not** modified).
3. **Quit and restart Code::Blocks** — plugins are not loaded or replaced while the IDE is running.

Install layout (both are required):

```text
%APPDATA%\CodeBlocks\share\codeblocks\plugins\<name>.dll
%APPDATA%\CodeBlocks\share\codeblocks\<name>.zip
```

After restart, tool plugins appear under **Plugins** (and related menus per **`manifest.xml`**).

Typical loop: **Build** → **Run** → **Yes** → restart → use the menu entry → edit → **Build** → **Run** → **Yes** → restart again.

If a previous version existed, files may be kept as **`.cbrollback`** until the new plugin loads successfully after restart.

## Troubleshooting

- **verify-plugin-host-sdk failed** — Host install and project **`sdk\`** came from different builds; select a matching Code::Blocks install or refresh **`sdk\`** via the wizard.
- **Plugin missing after Run** — Confirm both **`.dll`** and **`.zip`** exist in the paths above, then restart fully (close every **codeblocks.exe** instance).
- **Run → No** — Leaves the user profile unchanged.
- **`.cbplugin` install** via **Settings → Plugins** is optional distribution; it is not what **Run** does by default.
- **Debug plugin + Release host** — Use the same build flavour as your installed IDE where possible; mixing debug plugins with a release host is unsupported.

## Maintainers (this repository)

Wizard templates and the generated **`sdk\`** resource ship with **`update.bat`** into **`devel33_64`** / **`output33_64`**. Rebuild the IDE and run **`update.bat`** after changing **`wizard.script`**, **`wiz.cpp`**, or **`generate-plugin-sdk-tree.bat`**. See root **[README.windows.md](../../../../../README.windows.md)** and **`plugins\scriptedwizard\resources\plugins\win\maintainer\`** for verification scripts.