#!/usr/bin/env bash
# v4.11 M2 — E2: build from SDK copy, ad-hoc sign, user-local install, IDE restart, load + Execute.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK_SRC="${SDK_SRC:-$REPO_ROOT/_cb_install/share/codeblocks/templates/wizard/plugins/sdk}"
HOST_APP="${HOST_APP:-/Applications/CodeBlocks.app}"
CB_BIN="${CB_BIN:-$HOST_APP/Contents/MacOS/codeblocks}"
TEST_ROOT="${TEST_ROOT:-/tmp/cb-m2-plugin-sdk-test}"
USER_DATA="${USER_DATA:-/tmp/cb-m2-e2-userdata}"
E2_SCRIPT="${E2_SCRIPT:-$REPO_ROOT/osx/m2-e2-execute.script}"

PLUGIN_NAME="M2ToolTest"
FW="$HOST_APP/Contents/Frameworks"

[[ -d "$SDK_SRC/codeblocks" ]] || { echo "Missing SDK tree: $SDK_SRC (run M1 install)" >&2; exit 1; }
[[ -x "$CB_BIN" ]] || { echo "Missing Code::Blocks binary: $CB_BIN" >&2; exit 1; }
[[ -f "$E2_SCRIPT" ]] || { echo "Missing $E2_SCRIPT" >&2; exit 1; }

app_fingerprint() {
    shasum -a 256 "$HOST_APP/Contents/MacOS/codeblocks" "$HOST_APP/Contents/Info.plist" 2>/dev/null | shasum -a 256 | awk '{print $1}'
}

echo "==> E2 host app fingerprint (must be unchanged after install)"
FP_BEFORE="$(app_fingerprint)"
echo "    $FP_BEFORE"

echo "==> prepare user-data-dir"
rm -rf "$USER_DATA" "$TEST_ROOT"
mkdir -p "$USER_DATA/share/codeblocks/plugins" "$USER_DATA/share/codeblocks/scripts"
install -m 0644 "$E2_SCRIPT" "$USER_DATA/share/codeblocks/scripts/startup.script"
rsync -a "$SDK_SRC/" "$TEST_ROOT/sdk/"

METADATA="$TEST_ROOT/sdk/metadata/sdk-metadata.json"
python3 - "$METADATA" "$TEST_ROOT" <<'PY' > "$TEST_ROOT/flags.inc"
import json, sys
meta = json.load(open(sys.argv[1]))
root = sys.argv[2]
for d in meta["include_directories_relative_to_sdk"]:
    print(f"-I{root}/sdk/{d}")
for d in meta["compiler_defines"]:
    print(f"-D{d}")
PY

cat > "$TEST_ROOT/${PLUGIN_NAME}.h" <<'EOF'
#ifndef M2TOOLTEST_H
#define M2TOOLTEST_H
#include <cbplugin.h>
class M2ToolTest : public cbToolPlugin
{
public:
    M2ToolTest();
    virtual ~M2ToolTest();
    virtual void OnAttach();
    virtual void OnRelease(bool appShutDown);
    virtual int Execute();
};
#endif
EOF

cat > "$TEST_ROOT/${PLUGIN_NAME}.cpp" <<'EOF'
#include <sdk.h>
#include "M2ToolTest.h"
namespace { PluginRegistrant<M2ToolTest> reg(_T("M2ToolTest")); }

M2ToolTest::M2ToolTest() {}
M2ToolTest::~M2ToolTest() {}

void M2ToolTest::OnAttach()
{
    Manager::Get()->GetLogManager()->Log(_T("M2_E2_PLUGIN_ATTACHED"));
}

void M2ToolTest::OnRelease(bool) {}

int M2ToolTest::Execute()
{
    Manager::Get()->GetLogManager()->Log(_T("M2_E2_EXECUTE_OK"));
    return 0;
}
EOF

INCLUDES=$(grep '^\-I' "$TEST_ROOT/flags.inc" | tr '\n' ' ')
DEFINES=$(grep '^\-D' "$TEST_ROOT/flags.inc" | tr '\n' ' ')
CXX="${CXX:-clang++}"

echo "==> compile (SDK headers only)"
"$CXX" -std=c++11 -fPIC -c $INCLUDES $DEFINES \
    "$TEST_ROOT/${PLUGIN_NAME}.cpp" -o "$TEST_ROOT/${PLUGIN_NAME}.o"

LCB="$FW/libcodeblocks.0.dylib"
WX_CORE="$FW/libwx_osx_cocoau_core-3.2.dylib"
WX_BASE="$FW/libwx_baseu-3.2.dylib"
for f in "$LCB" "$WX_CORE" "$WX_BASE"; do
    [[ -f "$f" ]] || { echo "Missing $f" >&2; exit 1; }
done

DYLIB="$TEST_ROOT/${PLUGIN_NAME}.dylib"
echo "==> link (host Frameworks)"
"$CXX" -dynamiclib -o "$DYLIB" "$TEST_ROOT/${PLUGIN_NAME}.o" \
    "$LCB" "$WX_CORE" "$WX_BASE" \
    -Wl,-install_name,@loader_path/${PLUGIN_NAME}.dylib \
    -Wl,-rpath,@executable_path/../Frameworks

echo "==> E1 checks on plugin dylib"
file "$DYLIB"
if otool -L "$DYLIB" | rg -q '_cb_install|/opt/homebrew'; then
    echo "FAIL: forbidden dependency paths" >&2
    exit 1
fi

cat > "$TEST_ROOT/manifest.xml" <<'EOF'
<?xml version="1.0" encoding="UTF-8" standalone="yes" ?>
<CodeBlocks_plugin_manifest_file>
    <SdkVersion major="2" minor="26" release="0" />
    <Plugin name="M2ToolTest">
        <Value title="M2 Tool Test" />
        <Value version="0.0-m2" />
        <Value description="v4.11 M2 runtime proof plugin" />
        <Value author="Code::Blocks" />
        <Value authorEmail="" />
        <Value authorWebsite="" />
        <Value thanksTo="" />
        <Value license="GPL" />
    </Plugin>
</CodeBlocks_plugin_manifest_file>
EOF

( cd "$TEST_ROOT" && zip -q -j "${PLUGIN_NAME}.zip" manifest.xml )

echo "==> ad-hoc sign before install"
codesign --force --sign - "$DYLIB"

echo "==> user-local filesystem install (not InstallPlugin API)"
install -m 0644 "$DYLIB" "$USER_DATA/share/codeblocks/plugins/${PLUGIN_NAME}.dylib"
install -m 0644 "$TEST_ROOT/${PLUGIN_NAME}.zip" "$USER_DATA/share/codeblocks/${PLUGIN_NAME}.zip"

FP_AFTER="$(app_fingerprint)"
if [[ "$FP_BEFORE" != "$FP_AFTER" ]]; then
    echo "FAIL: host app fingerprint changed after install" >&2
    exit 1
fi
echo "==> host app unchanged: OK"

LOG_FILE="$USER_DATA/codeblocks.log"
rm -f "$LOG_FILE"

echo "==> launch IDE (user-data-dir; startup.script runs Execute — not --script, so batch plugin filter is off)"
set +e
(
    cd "$USER_DATA"
    "$CB_BIN" \
        -ns \
        --multiple-instance \
        --user-data-dir="$USER_DATA" \
        --personality=default \
        --log-to-file
) &
CB_PID=$!
set -e

WAIT_SEC="${M2_WAIT_SEC:-45}"
for ((i = 0; i < WAIT_SEC; i++)); do
    if ! kill -0 "$CB_PID" 2>/dev/null; then
        break
    fi
    sleep 1
done
if kill -0 "$CB_PID" 2>/dev/null; then
    kill "$CB_PID" 2>/dev/null || true
    wait "$CB_PID" 2>/dev/null || true
fi

[[ -f "$LOG_FILE" ]] || { echo "FAIL: no log at $LOG_FILE" >&2; exit 1; }

echo "==> log excerpts"
rg 'M2ToolTest|M2_E2|failed plugins|not loaded' "$LOG_FILE" || true

FAIL=0
if rg -q 'M2ToolTest.*not loaded|failed plugins.*M2ToolTest|M2ToolTest\.dylib' "$LOG_FILE"; then
    echo "FAIL: plugin load error in log" >&2
    FAIL=1
fi
if ! rg -q 'M2_E2_PLUGIN_ATTACHED|M2 Tool Test plugin activated' "$LOG_FILE"; then
    echo "FAIL: plugin attach proof missing in log" >&2
    FAIL=1
fi
if ! rg -q 'M2_E2_EXECUTE_OK' "$LOG_FILE"; then
    echo "FAIL: M2_E2_EXECUTE_OK missing (Execute not run)" >&2
    FAIL=1
fi
if ! rg -q 'M2_E2_EXECUTE_RC=0' "$LOG_FILE"; then
    echo "FAIL: ExecuteToolPlugin did not return 0" >&2
    FAIL=1
fi

if [[ $FAIL -ne 0 ]]; then
    echo "--- full log tail ---"
    tail -80 "$LOG_FILE"
    exit 1
fi

echo "M2 E2 PASS: user-local plugin loaded and Execute() ran; host app unchanged."