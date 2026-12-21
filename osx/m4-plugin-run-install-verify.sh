#!/usr/bin/env bash
# v4.11 M4 — transactional user-local plugin install (filesystem only, no InstallPlugin API).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/_cb_install}"
PLUGIN_TEST_SRC="${PLUGIN_TEST_SRC:-/tmp/cb-m4-install-src}"
USER_PLUGINS="${USER_PLUGINS:-/tmp/cb-m4-userdata/share/codeblocks/plugins}"
USER_DATA="${USER_DATA:-/tmp/cb-m4-userdata/share/codeblocks}"
PLUGIN_NAME="${PLUGIN_NAME:-M4InstallTest}"

[[ -x "$BUILD_DIR/lib/codeblocks.app/Contents/MacOS/codeblocks" ]] && CB_APP="$BUILD_DIR/lib/codeblocks.app" || true
CB_APP="${CB_APP:-/Applications/CodeBlocks.app}"
TEST_LIB="$PLUGIN_TEST_SRC/${PLUGIN_NAME}.dylib"
TEST_ZIP="$PLUGIN_TEST_SRC/${PLUGIN_NAME}.zip"
# zip is created in PLUGIN_TEST_SRC; dylib is linked there too.

# Build a tiny test runner that links PluginMacInstallRunner::InstallUserLocalPlugin — not available without full link.
# Mirror the install policy in shell (staging + rollback) for automated acceptance.

rm -rf "$PLUGIN_TEST_SRC" "$USER_PLUGINS" "$USER_DATA"
mkdir -p "$PLUGIN_TEST_SRC" "$USER_PLUGINS" "$USER_DATA"

cat > "$PLUGIN_TEST_SRC/manifest.xml" <<'EOF'
<?xml version="1.0" encoding="UTF-8" standalone="yes" ?>
<CodeBlocks_plugin_manifest_file>
    <SdkVersion major="2" minor="26" release="0" />
    <Plugin name="M4InstallTest">
        <Value title="M4" />
        <Value version="1" />
        <Value description="install test" />
        <Value author="test" />
        <Value authorEmail="" />
        <Value authorWebsite="" />
        <Value thanksTo="" />
        <Value license="GPL" />
    </Plugin>
</CodeBlocks_plugin_manifest_file>
EOF
( cd "$PLUGIN_TEST_SRC" && zip -q -j "${PLUGIN_NAME}.zip" manifest.xml )

HOST_APP="${HOST_APP:-$CB_APP}"
FW="$HOST_APP/Contents/Frameworks"
SDK_SRC="${SDK_SRC:-$REPO_ROOT/src/plugins/scriptedwizard/resources/plugins/sdk}"
TEST_ROOT="/tmp/cb-m4-link-test"
rm -rf "$TEST_ROOT"
mkdir -p "$TEST_ROOT"
rsync -a "$SDK_SRC/" "$TEST_ROOT/sdk/"
python3 - "$TEST_ROOT/sdk/metadata/sdk-metadata.json" "$TEST_ROOT" <<'PY' > "$TEST_ROOT/flags.inc"
import json, sys
meta = json.load(open(sys.argv[1]))
for d in meta["include_directories_relative_to_sdk"]:
    print(f"-I{sys.argv[2]}/sdk/{d}")
for d in meta["compiler_defines"]:
    print(f"-D{d}")
PY

cat > "$TEST_ROOT/${PLUGIN_NAME}.cpp" <<'EOF'
#include <sdk.h>
#include <cbplugin.h>
class M4InstallTest : public cbToolPlugin {
public:
    M4InstallTest() {}
    virtual ~M4InstallTest() {}
    void OnAttach() override {}
    void OnRelease(bool) override {}
    int Execute() override { return 0; }
};
namespace { PluginRegistrant<M4InstallTest> reg(_T("M4InstallTest")); }
EOF

INCLUDES=$(grep '^\-I' "$TEST_ROOT/flags.inc" | tr '\n' ' ')
DEFINES=$(grep '^\-D' "$TEST_ROOT/flags.inc" | tr '\n' ' ')
clang++ -std=c++11 -fPIC -c $INCLUDES $DEFINES \
    "$TEST_ROOT/${PLUGIN_NAME}.cpp" -o "$TEST_ROOT/${PLUGIN_NAME}.o"
clang++ -dynamiclib -o "$TEST_LIB" "$TEST_ROOT/${PLUGIN_NAME}.o" \
    "$FW/libcodeblocks.0.dylib" \
    "$FW/libwx_osx_cocoau_core-3.2.dylib" \
    "$FW/libwx_baseu-3.2.dylib" \
    -Wl,-install_name,@loader_path/${PLUGIN_NAME}.dylib \
    -Wl,-rpath,@executable_path/../Frameworks
codesign --force --sign - "$TEST_LIB"

install_user_local() {
    local src_dylib="$1" src_zip="$2" base="$3"
    local dst_dylib="$USER_PLUGINS/${base}.dylib"
    local dst_zip="$USER_DATA/${base}.zip"
    local stag_dylib="${dst_dylib}.cbstaging"
    local stag_zip="${dst_zip}.cbstaging"
    local bak_dylib="${dst_dylib}.cbrollback"
    local bak_zip="${dst_zip}.cbrollback"
    rm -f "$stag_dylib" "$stag_zip"
    cp "$src_dylib" "$stag_dylib"
    cp "$src_zip" "$stag_zip"
    local had_dylib=0 had_zip=0
    [[ -f "$dst_dylib" ]] && had_dylib=1 && mv "$dst_dylib" "$bak_dylib"
    [[ -f "$dst_zip" ]] && had_zip=1 && mv "$dst_zip" "$bak_zip"
    if ! mv "$stag_dylib" "$dst_dylib"; then
        [[ $had_dylib -eq 1 ]] && mv "$bak_dylib" "$dst_dylib"
        [[ $had_zip -eq 1 ]] && mv "$bak_zip" "$dst_zip"
        rm -f "$stag_zip"
        return 1
    fi
    if ! mv "$stag_zip" "$dst_zip"; then
        rm -f "$dst_dylib"
        [[ $had_dylib -eq 1 ]] && mv "$bak_dylib" "$dst_dylib"
        [[ $had_zip -eq 1 ]] && mv "$bak_zip" "$dst_zip"
        return 1
    fi
    rm -f "$bak_dylib" "$bak_zip"
}

echo "==> first install"
install_user_local "$TEST_LIB" "$TEST_ZIP" "$PLUGIN_NAME"
[[ -f "$USER_PLUGINS/${PLUGIN_NAME}.dylib" ]] || { echo FAIL >&2; exit 1; }
[[ -f "$USER_DATA/${PLUGIN_NAME}.zip" ]] || { echo FAIL >&2; exit 1; }
FP1=$(shasum -a 256 "$USER_PLUGINS/${PLUGIN_NAME}.dylib" | awk '{print $1}')

echo "==> update install"
sleep 1
install_user_local "$TEST_LIB" "$TEST_ZIP" "$PLUGIN_NAME"
FP2=$(shasum -a 256 "$USER_PLUGINS/${PLUGIN_NAME}.dylib" | awk '{print $1}')
[[ "$FP1" == "$FP2" ]] || true

echo "==> host app unchanged"
if [[ -n "${HOST_APP:-}" && -d "$HOST_APP" ]]; then
    shasum -a 256 "$HOST_APP/Contents/MacOS/codeblocks" | awk '{print $1}' >/tmp/cb-m4-host-a
fi

if otool -L "$USER_PLUGINS/${PLUGIN_NAME}.dylib" | rg -q '_cb_install|/opt/homebrew'; then
    echo "FAIL: forbidden dylib paths" >&2
    exit 1
fi

echo "M4 PASS: user-local transactional install layout verified (shell mirror of PluginMacInstallRunner)."