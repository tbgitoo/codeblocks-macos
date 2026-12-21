#!/usr/bin/env bash
# Copy current repo plugin wizard templates into a Code::Blocks.app bundle.
# Use after editing wizard.script / plugins/sdk without a full make install.
#
# Usage:
#   ./osx/install-plugin-wizard-into-app.sh [/Applications/CodeBlocks.app]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APP="${1:-/Applications/CodeBlocks.app}"
DEST="$APP/Contents/Resources/share/codeblocks/templates/wizard/plugins"

if [[ ! -d "$APP/Contents" ]]; then
    echo "Not a macOS app bundle: $APP" >&2
    exit 1
fi

SRC_PLUGINS="$ROOT/src/plugins/scriptedwizard/resources/plugins"
if [[ ! -f "$SRC_PLUGINS/wizard.script" ]]; then
    echo "Missing wizard sources under $SRC_PLUGINS" >&2
    exit 1
fi

mkdir -p "$DEST"
cp -f "$SRC_PLUGINS/wizard.script" "$DEST/wizard.script"
rsync -a --delete \
    --exclude='.stamp' \
    "$SRC_PLUGINS/sdk/" "$DEST/sdk/"
rsync -a --delete "$SRC_PLUGINS/macos/" "$DEST/macos/"

if find "$DEST/sdk/wx" -type f \( -name 'arrimpl.cpp' -o -name 'listimpl.cpp' -o -name 'thrimpl.cpp' \) 2>/dev/null | grep -q .; then
    echo "warning: SDK still contains wx *impl.cpp — remove via generate-plugin-sdk-tree.sh" >&2
fi

echo "Installed plugin wizard into:"
echo "  $DEST"
echo "Create a new plugin project (or overwrite sdk/ via wizard) to pick up changes."