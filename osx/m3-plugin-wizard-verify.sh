#!/usr/bin/env bash
# v4.11 M3 — wizard-equivalent project (SDK copy + host verify + build + E1).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK_SRC="${SDK_SRC:-$REPO_ROOT/src/plugins/scriptedwizard/resources/plugins/sdk}"
MACOS_SRC="${MACOS_SRC:-$REPO_ROOT/src/plugins/scriptedwizard/resources/plugins/macos}"
HOST_APP="${HOST_APP:-/Applications/CodeBlocks.app}"
CB_BIN="${CB_BIN:-$HOST_APP/Contents/MacOS/codeblocks}"
TEST_ROOT="${TEST_ROOT:-/tmp/cb-m3-wizard-test}"
USER_DATA="${USER_DATA:-/tmp/cb-m3-wizard-userdata}"
PLUGIN_NAME="M3WizardTest"

[[ -d "$SDK_SRC/codeblocks" ]] || { echo "Missing SDK tree: $SDK_SRC" >&2; exit 1; }
[[ -x "$CB_BIN" ]] || { echo "Missing Code::Blocks: $CB_BIN" >&2; exit 1; }
[[ -f "$MACOS_SRC/verify-plugin-host-sdk.sh" ]] || { echo "Missing macos helper scripts" >&2; exit 1; }

rm -rf "$TEST_ROOT" "$USER_DATA"
mkdir -p "$TEST_ROOT/macos"
rsync -a "$SDK_SRC/" "$TEST_ROOT/sdk/"
install -m 0755 "$MACOS_SRC/verify-plugin-host-sdk.sh" "$TEST_ROOT/macos/"

cat > "$TEST_ROOT/${PLUGIN_NAME}.h" <<'EOF'
#ifndef M3WIZARDTEST_H
#define M3WIZARDTEST_H
#include <cbplugin.h>
class M3WizardTest : public cbToolPlugin
{
public:
    M3WizardTest();
    virtual ~M3WizardTest();
    virtual void OnAttach() {}
    virtual void OnRelease(bool) {}
    virtual int Execute() { return 0; }
};
#endif
EOF

cat > "$TEST_ROOT/${PLUGIN_NAME}.cpp" <<'EOF'
#include <sdk.h>
#include "M3WizardTest.h"
namespace { PluginRegistrant<M3WizardTest> reg(_T("M3WizardTest")); }
M3WizardTest::M3WizardTest() {}
M3WizardTest::~M3WizardTest() {}
EOF

cat > "$TEST_ROOT/manifest.xml" <<'EOF'
<?xml version="1.0" encoding="UTF-8" standalone="yes" ?>
<CodeBlocks_plugin_manifest_file>
    <SdkVersion major="2" minor="26" release="0" />
    <Plugin name="M3WizardTest">
        <Value title="M3 Wizard Test" />
        <Value version="0.0-m3" />
        <Value description="v4.11 M3 wizard build proof" />
        <Value author="Code::Blocks" />
        <Value authorEmail="" />
        <Value authorWebsite="" />
        <Value thanksTo="" />
        <Value license="GPL" />
    </Plugin>
</CodeBlocks_plugin_manifest_file>
EOF

FW="$HOST_APP/Contents/Frameworks"
python3 - "$TEST_ROOT" "$HOST_APP" "$FW" "$PLUGIN_NAME" <<'PY' > "$TEST_ROOT/${PLUGIN_NAME}.cbp"
import json, pathlib, sys, xml.sax.saxutils as x

root, host_app, fw, name = sys.argv[1:5]
meta = json.load(open(pathlib.Path(root) / "sdk/metadata/sdk-metadata.json"))
incs = meta["include_directories_relative_to_sdk"]
defs = meta["compiler_defines"]
wx_mm = ".".join(meta["wx_widgets_version"].split(".")[:2])
wx_base = meta["wx_basename"]
wx_core = f"lib{wx_base}_core-{wx_mm}.dylib"
wx_base_lib = f"libwx_baseu-{wx_mm}.dylib"
sdk_root = f"{root}/sdk"
inc_xml = "\n".join(f'\t\t\t<Add directory="{x.escape(sdk_root + "/" + d)}" />' for d in incs)
def_xml = "\n".join(f'\t\t\t<Add option="-D{x.escape(d)}" />' for d in defs)
verify = f"{root}/macos/verify-plugin-host-sdk.sh"
print(f'''<?xml version="1.0" encoding="UTF-8" standalone="yes" ?>
<CodeBlocks_project_file>
\t<FileVersion major="1" minor="6" />
\t<Project>
\t\t<Option title="{x.escape(name)}" />
\t\t<Option pch_mode="0" />
\t\t<Option compiler="gcc" />
\t\t<Build>
\t\t\t<Target title="default">
\t\t\t\t<Option output="{x.escape(name)}" prefix_auto="0" extension_auto="1" />
\t\t\t\t<Option object_output=".objs/default" />
\t\t\t\t<Option type="3" />
\t\t\t\t<Option compiler="gcc" />
\t\t\t\t<Compiler>
{inc_xml}
\t\t\t\t</Compiler>
\t\t\t\t<Linker>
\t\t\t\t\t<Add directory="{x.escape(fw)}" />
\t\t\t\t\t<Add library="codeblocks.0" />
\t\t\t\t\t<Add library="{x.escape(wx_core[3:-6])}" />
\t\t\t\t\t<Add library="{x.escape(wx_base_lib[3:-6])}" />
\t\t\t\t\t<Add option="-Wl,-install_name,@loader_path/{x.escape(name)}.dylib" />
\t\t\t\t\t<Add option="-Wl,-rpath,@executable_path/../Frameworks" />
\t\t\t\t</Linker>
\t\t\t</Target>
\t\t\t<Environment>
\t\t\t\t<Variable name="cb_host_app" value="{x.escape(host_app)}" />
\t\t\t\t<Variable name="cb_host_frameworks" value="{x.escape(fw)}" />
\t\t\t</Environment>
\t\t</Build>
\t\t<Compiler>
\t\t\t<Add option="-std=c++11" />
\t\t\t<Add option="-fPIC" />
{def_xml}
\t\t</Compiler>
\t\t<ExtraCommands>
\t\t\t<Add before='bash "{x.escape(verify)}" "$(cb_host_app)"' />
\t\t\t<Add after='zip -j9 {x.escape(name)}.zip manifest.xml' />
\t\t\t<Add after='codesign --force --sign - "$(TARGET_OUTPUT_FILE)"' />
\t\t\t<Add after='zip -j9 {x.escape(name)}.cbplugin "$(TARGET_OUTPUT_FILE)" {x.escape(name)}.zip' />
\t\t\t<Mode after="always" />
\t\t</ExtraCommands>
\t\t<Unit filename="{x.escape(name)}.cpp" />
\t\t<Unit filename="{x.escape(name)}.h" />
\t\t<Unit filename="manifest.xml" />
\t\t<Extensions />
\t</Project>
</CodeBlocks_project_file>''')
PY

echo "==> host SDK identity check (expect PASS)"
bash "$TEST_ROOT/macos/verify-plugin-host-sdk.sh" "$HOST_APP"

echo "==> host SDK identity check (expect FAIL on tamper)"
cp "$TEST_ROOT/sdk/metadata/sdk-metadata.json" "$TEST_ROOT/sdk/metadata/sdk-metadata.json.bak"
python3 - <<PY
import json
p = "$TEST_ROOT/sdk/metadata/sdk-metadata.json"
d = json.load(open(p))
d["distribution_build_identity"] = "tampered@0"
json.dump(d, open(p, "w"), indent=2)
PY
if bash "$TEST_ROOT/macos/verify-plugin-host-sdk.sh" "$HOST_APP" 2>/dev/null; then
    echo "FAIL: verify script should reject tampered identity" >&2
    exit 1
fi
mv "$TEST_ROOT/sdk/metadata/sdk-metadata.json.bak" "$TEST_ROOT/sdk/metadata/sdk-metadata.json"

echo "==> Code::Blocks batch build (wizard-equivalent .cbp)"
rm -f "$TEST_ROOT"/*.dylib "$TEST_ROOT"/*.cbplugin "$TEST_ROOT"/*.zip
"$CB_BIN" -ns --no-splash-screen --multiple-instance \
    --user-data-dir="$USER_DATA" \
    --personality=default \
    --build "$TEST_ROOT/${PLUGIN_NAME}.cbp" --target=default

DYLIB="$TEST_ROOT/${PLUGIN_NAME}.dylib"
[[ -f "$DYLIB" ]] || DYLIB="$TEST_ROOT/lib${PLUGIN_NAME}.dylib"
[[ -f "$DYLIB" ]] || { echo "FAIL: plugin dylib not built" >&2; exit 1; }

echo "==> E1 checks"
if otool -L "$DYLIB" | rg -q '_cb_install|/opt/homebrew'; then
    echo "FAIL: forbidden paths in dylib" >&2
    exit 1
fi
[[ -f "$TEST_ROOT/${PLUGIN_NAME}.cbplugin" ]] || { echo "FAIL: .cbplugin missing" >&2; exit 1; }

echo "M3 PASS: SDK copy layout, identity gate, and wizard-equivalent build succeeded."