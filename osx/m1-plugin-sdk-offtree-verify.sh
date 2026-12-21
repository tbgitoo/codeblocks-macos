#!/usr/bin/env bash
# M1: off-tree minimal cbToolPlugin compile + E1 Mach-O check (not loaded at runtime).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK_SRC="${SDK_SRC:-$REPO_ROOT/src/plugins/scriptedwizard/resources/plugins/sdk}"
HOST_APP="${HOST_APP:-/tmp/CodeBlocks-stage/CodeBlocks.app}"
FW="$HOST_APP/Contents/Frameworks"
TEST_ROOT="${TEST_ROOT:-/tmp/cb-m1-plugin-sdk-test}"

[[ -d "$SDK_SRC/codeblocks" ]] || { echo "Missing SDK: $SDK_SRC" >&2; exit 1; }
[[ -d "$FW" ]] || { echo "Missing staging app Frameworks: $FW (run make_cb_app_bundle.sh)" >&2; exit 1; }

rm -rf "$TEST_ROOT"
mkdir -p "$TEST_ROOT"
rsync -a "$SDK_SRC/" "$TEST_ROOT/sdk/"

METADATA="$TEST_ROOT/sdk/metadata/sdk-metadata.json"
python3 - "$METADATA" "$TEST_ROOT" <<'PY' > "$TEST_ROOT/flags.inc"
import json, sys
meta = json.load(open(sys.argv[1]))
root = sys.argv[2]
inc = meta["include_directories_relative_to_sdk"]
defines = meta["compiler_defines"]
for d in inc:
    print(f"-I{root}/sdk/{d}")
for d in defines:
    print(f"-D{d}")
PY

cat > "$TEST_ROOT/M1ToolTest.h" <<'EOF'
#ifndef M1TOOLTEST_H
#define M1TOOLTEST_H
#include <cbplugin.h>
class M1ToolTest : public cbToolPlugin
{
public:
    M1ToolTest();
    virtual ~M1ToolTest();
    virtual void OnAttach() {}
    virtual void OnRelease(bool) {}
    virtual int Execute() { return 0; }
};
#endif
EOF

cat > "$TEST_ROOT/M1ToolTest.cpp" <<'EOF'
#include <sdk.h>
#include "M1ToolTest.h"
namespace { PluginRegistrant<M1ToolTest> reg(_T("M1ToolTest")); }
M1ToolTest::M1ToolTest() {}
M1ToolTest::~M1ToolTest() {}
EOF

INCLUDES=$(grep '^\-I' "$TEST_ROOT/flags.inc" | tr '\n' ' ')
DEFINES=$(grep '^\-D' "$TEST_ROOT/flags.inc" | tr '\n' ' ')

CXX="${CXX:-clang++}"
echo "==> compile"
set -x
"$CXX" -std=c++11 -fPIC -c $INCLUDES $DEFINES \
    "$TEST_ROOT/M1ToolTest.cpp" -o "$TEST_ROOT/M1ToolTest.o"
set +x

LCB="$FW/libcodeblocks.0.dylib"
WX_CORE="$FW/libwx_osx_cocoau_core-3.2.dylib"
WX_BASE="$FW/libwx_baseu-3.2.dylib"
for f in "$LCB" "$WX_CORE" "$WX_BASE"; do
    [[ -f "$f" ]] || { echo "Missing $f" >&2; exit 1; }
done

echo "==> link"
set -x
"$CXX" -dynamiclib -o "$TEST_ROOT/libM1ToolTest.dylib" "$TEST_ROOT/M1ToolTest.o" \
    "$LCB" "$WX_CORE" "$WX_BASE" \
    -Wl,-install_name,@loader_path/libM1ToolTest.dylib \
    -Wl,-rpath,@executable_path/../Frameworks
set +x

DYLIB="$TEST_ROOT/libM1ToolTest.dylib"
echo "==> E1 Mach-O"
file "$DYLIB"
otool -L "$DYLIB"
otool -l "$DYLIB" | rg -A2 'LC_LOAD_DYLIB|LC_ID_DYLIB|LC_RPATH' || true

if otool -L "$DYLIB" | rg -q '_cb_install|/opt/homebrew'; then
    echo "FAIL: forbidden absolute dependency paths in linked dylib" >&2
    exit 1
fi

echo "M1 off-tree compile and static E1 checks passed."