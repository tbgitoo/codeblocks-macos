#!/usr/bin/env bash
# Verify a plugin name is installed for Code::Blocks startup scan (dylib + manifest zip).
# Usage: check-user-plugin-install.sh PLUGIN_BASENAME
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 PLUGIN_BASENAME" >&2
    exit 2
fi

NAME="$1"
BASE="${CODEBLOCKS_USER_DATA:-$HOME/Library/Application Support/codeblocks/share/codeblocks}"
DYLIB="$BASE/plugins/${NAME}.dylib"
ZIP="$BASE/${NAME}.zip"

ok=0
[[ -f "$DYLIB" ]] || { echo "MISSING dylib: $DYLIB"; ok=1; }
[[ -f "$ZIP" ]]   || { echo "MISSING zip (manifest): $ZIP"; ok=1; }

if [[ $ok -eq 0 ]]; then
    echo "OK: $NAME (dylib + ${NAME}.zip for manifest)"
    unzip -l "$ZIP" | grep -q manifest.xml && echo "  manifest.xml present in zip"
fi
exit $ok