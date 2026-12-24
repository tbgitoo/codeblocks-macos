# Code::Blocks plugin wizard (macOS)

From **v4.11**, **File → New → Project → Code::Blocks plugin** creates a native **`.dylib`** that loads into Code::Blocks. You do not install a separate SDK or Homebrew wxWidgets: the wizard copies headers into your project **`sdk/`** tree and links against libraries inside the selected **`CodeBlocks.app/Contents/Frameworks`**.

## New project

The wizard copies **`sdk/`** (compile-time headers and metadata) and **`macos/`** (helper scripts) into the project folder. The **`.cbp`** lists your sources and helpers only — not every SDK header.

Target environment variables normally point at the host application, for example **`cb_host_app`** = `/Applications/CodeBlocks.app`.

## Build

- **Build** compiles your sources and links **`codeblocks.0`** and wx from the host **Frameworks**.
- Pre-build runs **`macos/verify-plugin-host-sdk.sh`**, comparing project **`sdk/metadata`** with the wizard SDK bundled inside **`$(cb_host_app)`**. After upgrading CodeBlocks, recreate the project or overwrite **`sdk/`** via the wizard if identities no longer match.
- Post-build: **`manifest.xml`** → **`<name>.zip`**, ad-hoc **`codesign`** on the **`.dylib`**, and **`<name>.cbplugin`** for optional distribution.

Outputs in the project directory: **`<name>.dylib`**, **`<name>.zip`**, **`<name>.cbplugin`**.

## Run (user-local install)

**Run** does not execute the plugin like a console program. On macOS wizard projects it means:

1. Confirm the install dialog.
2. Copy **`<name>.dylib`** and **`<name>.zip`** into your user Code::Blocks data (the application bundle is **not** modified).
3. **Quit and restart Code::Blocks** — plugins are not loaded or replaced while the IDE is running.

Install layout (both are required):

```text
~/Library/Application Support/codeblocks/share/codeblocks/plugins/<name>.dylib
~/Library/Application Support/codeblocks/share/codeblocks/<name>.zip
```

After restart, tool plugins appear under **Plugins** (and **Help → Plugins** for metadata).

Typical loop: **Build** → **Run** → **Yes** → restart → use the menu entry → edit → **Build** → **Run** → **Yes** → restart again.

## Which files appear in the project tree

| On disk | In **Management → Projects** tree | Typical editor tab on reopen |
|---------|-----------------------------------|------------------------------|
| **`sdk/`** | No (includes only) | No |
| **`macos/verify-plugin-host-sdk.sh`** | No (pre-build runs it by path) | No |
| **`Name.cpp` / `Name.h`** | Yes | **Yes** — primary sources |
| **`manifest.xml`** | Yes | Only if you had it open last session |

Reopening tabs is **not** required for the build. Code::Blocks restores editors from **`Name.cbp.layout`** when **Settings → Environment → General settings → On project load** is **Open files that were open in last session** (default). Close tabs you do not need once; or set **Do not open any files** if you prefer an empty editor.

Right after **File → New → Project → Code::Blocks plugin**, the wizard opens **`Name.cpp`** only.

## Generated plugin demos

The wizard is meant to produce **small but working** samples for every option you can turn on—not empty stubs. See repository **[versioning_plan_v4_11.md §10](../../../../../../plans/versioning_plan_v4_11.md)** for the full matrix. In short:

| Wizard choice | What to try after restart |
|---------------|---------------------------|
| **Tool** | **Plugins** → your tool → hello message box |
| **Generic** | **Hello demo** on each hook you enabled (main menu, project-tree menu, and/or toolbar; main menu is defaulted if you pick no hooks) |
| **MIME** | Double-click **`sample.cbplugdemo`** in the project tree (see **`MIME_PLUGIN_DEMO.txt`**) |
| **Project wizard** | **File → New** entry from your plugin → creates a hello console **`.cbp`** |
| **Provides configuration dialog** | **Settings → Environment** and **Project → Properties** → plugin tab → **Demo checked** (stored in plugin config; see plan **§10.3**) |

## Troubleshooting

- **verify-plugin-host-sdk failed** — Host app and project **`sdk/`** came from different builds; use a matching **`CodeBlocks.app`** or refresh **`sdk/`**.
- **Plugin missing after Run** — Confirm both **`.dylib`** and **`.zip`** exist in the paths above, then restart fully.
- **Run → No** — Leaves the user profile unchanged.
- **`.cbplugin` install** via **Settings → Plugins** is optional distribution; it is not what **Run** does by default.

## Maintainers (this repository)

Wizard templates and the generated **`sdk/`** resource ship with **`make install`** and **`make_cb_app_bundle.sh`**. Rebuild the app after changing **`wizard.script`**, **`wiz.cpp`**, or **`generate-plugin-sdk-tree.sh`**. See the root **[README.macos.md](../../../../../README.macos.md)** build section.