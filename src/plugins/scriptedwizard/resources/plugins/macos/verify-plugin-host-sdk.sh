#!/usr/bin/env bash
# Compare project sdk/metadata with the selected host app's wizard SDK identity (v4.11 §3.9).
set -euo pipefail

HOST_APP="${1:-}"
if [[ -z "$HOST_APP" || ! -d "$HOST_APP" ]]; then
    echo "verify-plugin-host-sdk: missing or invalid Code::Blocks.app path: ${HOST_APP:-}" >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_META="$PROJECT_DIR/sdk/metadata/sdk-metadata.json"
HOST_META="$HOST_APP/Contents/Resources/share/codeblocks/templates/wizard/plugins/sdk/metadata/sdk-metadata.json"
HOST_FW="$HOST_APP/Contents/Frameworks"

[[ -f "$PROJECT_META" ]] || {
    echo "verify-plugin-host-sdk: project SDK metadata missing at $PROJECT_META" >&2
    exit 1
}

python3 - "$PROJECT_META" "$HOST_META" "$HOST_FW" <<'PY'
import json, sys, pathlib

project_meta_path, host_meta_path, host_fw = sys.argv[1:4]
project_meta = json.load(open(project_meta_path))
expected = project_meta.get("distribution_build_identity")
if not expected:
    print("verify-plugin-host-sdk: project metadata has no distribution_build_identity", file=sys.stderr)
    sys.exit(1)

host_path = pathlib.Path(host_meta_path)
if not host_path.is_file():
    print(
        "verify-plugin-host-sdk: host SDK metadata not found.\n"
        f"  Expected: {host_meta_path}\n"
        "  Install a Code::Blocks build that includes templates/wizard/plugins/sdk/.",
        file=sys.stderr,
    )
    sys.exit(1)

host_meta = json.load(open(host_meta_path))
actual = host_meta.get("distribution_build_identity")
if actual != expected:
    print(
        "verify-plugin-host-sdk: SDK distribution identity mismatch.\n"
        f"  Project SDK (wizard copy): {expected}\n"
        f"  Host app SDK resource:     {actual}\n"
        "  Regenerate the plugin project with this Code::Blocks version, or select the matching app.",
        file=sys.stderr,
    )
    sys.exit(1)

fw = pathlib.Path(host_fw)
for name in ("libcodeblocks.0.dylib",):
    p = fw / name
    if not p.is_file():
        print(f"verify-plugin-host-sdk: missing {p}", file=sys.stderr)
        sys.exit(1)

wx_mm = ".".join(str(project_meta.get("wx_widgets_version", "0.0.0")).split(".")[:2])
wx_base = project_meta.get("wx_basename", "wx_osx_cocoau")
for name in (
    f"lib{wx_base}_core-{wx_mm}.dylib",
    f"libwx_baseu-{wx_mm}.dylib",
):
    p = fw / name
    if not p.is_file():
        print(f"verify-plugin-host-sdk: missing {p}", file=sys.stderr)
        sys.exit(1)

print(f"verify-plugin-host-sdk: OK ({expected})")
PY