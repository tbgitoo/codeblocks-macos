#!/usr/bin/env bash
# Mark bundled wx *impl.cpp SDK files as non-compiling and fix wx include order in a .cbp.
# Usage: fix-macos-plugin-project.sh /path/to/plugin.cbp
set -euo pipefail

if [[ $# -ne 1 || ! -f "$1" ]]; then
    echo "Usage: $0 /path/to/plugin.cbp" >&2
    exit 2
fi

CBP="$1"
PROJ_DIR="$(cd "$(dirname "$CBP")" && pwd)"
SETUP="$PROJ_DIR/sdk/wx/lib/wx/include/osx_cocoa-unicode-3.2/wx/setup.h"

if [[ ! -f "$SETUP" ]]; then
    echo "Missing SDK setup.h (expected under project sdk/ tree): $SETUP" >&2
    exit 1
fi

python3 - "$CBP" "$SETUP" <<'PY'
import re
import sys

cbp_path, setup_hdr = sys.argv[1:3]
text = open(cbp_path, encoding="utf-8").read()

for name in ("arrimpl.cpp", "listimpl.cpp", "thrimpl.cpp"):
    pat = rf'(\s*<Unit filename="sdk/wx/include/wx-3\.2/wx/{re.escape(name)}" />\s*)'
    repl = rf'\n\t\t<Unit filename="sdk/wx/include/wx-3.2/wx/{name}">\n\t\t\t<Option compile="0" />\n\t\t</Unit>\n'
    text, n = re.subn(pat, repl, text, count=1)
    if n == 0:
        # already wrapped or path differs — try generic sdk/wx ... name
        pat2 = rf'<Unit filename="([^"]*sdk/wx[^"]*/{re.escape(name)})" />'
        text, n2 = re.subn(
            pat2,
            r'<Unit filename="\1">\n\t\t\t<Option compile="0" />\n\t\t</Unit>',
            text,
            count=1,
        )

# Put lib/wx/include before wx/include/wx-* when they appear back-to-back in <Compiler>.
text = re.sub(
    r'(<Add directory="[^"]*/sdk/wx/include/wx-[^"]+" />\s*)'
    r'(<Add directory="[^"]*/sdk/wx/lib/wx/include/[^"]+" />)',
    r"\2\n\t\t\t\1",
    text,
    count=1,
)

include_opt = f'<Add option="-include {setup_hdr}" />'
if include_opt not in text and "-include" not in text:
    text = text.replace(
        '<Add option="-fPIC" />',
        '<Add option="-fPIC" />\n\t\t\t' + include_opt,
        1,
    )

text = text.replace(
    '<Add option="-Wl,--no-undefined" />',
    '<Add option="-Wl,-undefined,error" />',
)

# Post-build: TARGET_OUTPUT_FILE omits extension_auto .dylib
text = text.replace(
    'codesign --force --sign - &quot;$(TARGET_OUTPUT_FILE)&quot;',
    'codesign --force --sign - &quot;$(TARGET_OUTPUT_DIR)$(TARGET_OUTPUT_BASENAME).dylib&quot;',
)
text = re.sub(
    r'zip -j9 ([^&]+)\.cbplugin \$\(TARGET_OUTPUT_FILE\) ',
    r'zip -j9 \1.cbplugin $(TARGET_OUTPUT_DIR)$(TARGET_OUTPUT_BASENAME).dylib ',
    text,
)

open(cbp_path, "w", encoding="utf-8").write(text)
print(f"Updated {cbp_path}")
PY