#!/usr/bin/env bash
# Generate plugin wizard SDK resource tree (v4.11 M1).
# Copies installed-style Code::Blocks SDK headers, wx development headers from
# the configured wx-config, and writes metadata/sdk-metadata.json.
set -euo pipefail

usage() {
    echo "Usage: $0 --output DIR --cb-include-dir DIR --wx-config PATH \\" >&2
    echo "          --cb-version VER --top-srcdir DIR [--target-arch ARCH]" >&2
    exit 2
}

OUTPUT=""
CB_INCLUDE=""
WX_CONFIG=""
CB_VERSION=""
TOP_SRCDIR=""
TARGET_ARCH=""

while [[ $# -gt 0 ]]; do
    case "$1" in
        --output) OUTPUT="$2"; shift 2 ;;
        --cb-include-dir) CB_INCLUDE="$2"; shift 2 ;;
        --wx-config) WX_CONFIG="$2"; shift 2 ;;
        --cb-version) CB_VERSION="$2"; shift 2 ;;
        --top-srcdir) TOP_SRCDIR="$2"; shift 2 ;;
        --target-arch) TARGET_ARCH="$2"; shift 2 ;;
        -h|--help) usage ;;
        *) echo "Unknown option: $1" >&2; usage ;;
    esac
done

[[ -n "$OUTPUT" && -n "$WX_CONFIG" && -n "$CB_VERSION" && -n "$TOP_SRCDIR" ]] || usage
[[ -x "$WX_CONFIG" ]] || { echo "wx-config not executable: $WX_CONFIG" >&2; exit 1; }

if [[ -z "$TARGET_ARCH" ]]; then
    TARGET_ARCH="$(uname -m)"
fi

rm -rf "$OUTPUT"
mkdir -p "$OUTPUT/codeblocks" "$OUTPUT/wx" "$OUTPUT/metadata"

populate_codeblocks_from_source() {
    local src_include="$TOP_SRCDIR/src/include"
    local dest="$OUTPUT/codeblocks"
    shopt -s nullglob
    for h in "$src_include"/*.h; do
        cp -f "$h" "$dest/"
    done
    shopt -u nullglob
    rsync -a \
        "$src_include/scripting/" "$dest/scripting/" \
        "$src_include/tinyxml/" "$dest/tinyxml/"
    mkdir -p "$dest/wxscintilla/include/wx"
    cp -f "$TOP_SRCDIR/src/sdk/wxscintilla/include/wx/wxscintilla.h" \
        "$dest/wxscintilla/include/wx/"
}

if [[ -n "$CB_INCLUDE" && -d "$CB_INCLUDE" ]]; then
    rsync -a --delete "$CB_INCLUDE/" "$OUTPUT/codeblocks/"
elif [[ -d "$TOP_SRCDIR/src/include" ]]; then
    echo "Note: using source-tree SDK layout (--cb-include-dir missing or not installed yet)" >&2
    populate_codeblocks_from_source
else
    echo "No Code::Blocks SDK headers found (expected --cb-include-dir or source tree)" >&2
    exit 1
fi

WX_PREFIX="$("$WX_CONFIG" --prefix)"
WX_VERSION="$("$WX_CONFIG" --version)"
WX_BASENAME="$("$WX_CONFIG" --basename)"
WX_CXXFLAGS="$("$WX_CONFIG" --cxxflags)"

copy_wx_inc_path() {
    local abs="$1"
    [[ -d "$abs" ]] || { echo "wx include path is not a directory: $abs" >&2; exit 1; }
    local rel=""
    if [[ "$abs" == "$WX_PREFIX/"* ]]; then
        rel="${abs#$WX_PREFIX/}"
    else
        rel="external/$(echo "$abs" | sed 's|^/||' | tr '/' '_')"
    fi
    local dest="$OUTPUT/wx/$rel"
    mkdir -p "$dest"
    rsync -a --delete "$abs/" "$dest/"
}

WX_INC_PATHS=()
while IFS= read -r p; do
    [[ -n "$p" ]] && WX_INC_PATHS+=("$p")
done < <(echo "$WX_CXXFLAGS" | tr ' ' '\n' | sed -n 's/^-I//p')
if [[ ${#WX_INC_PATHS[@]} -eq 0 ]]; then
    echo "wx-config --cxxflags produced no -I paths" >&2
    exit 1
fi

for p in "${WX_INC_PATHS[@]}"; do
    copy_wx_inc_path "$p"
done

# These are #include-only wx template sources; plugin projects link WXUSINGDLL and must not compile them.
find "$OUTPUT/wx" -type f \( -name 'arrimpl.cpp' -o -name 'listimpl.cpp' -o -name 'thrimpl.cpp' \) -delete

if ! find "$OUTPUT/wx" -name setup.h -path '*/wx/setup.h' -print -quit 2>/dev/null | grep -q .; then
    echo "Generated wx tree does not contain wx/setup.h" >&2
    exit 1
fi

# Parse -D defines from wx cxxflags (student-facing; no absolute paths).
WX_DEFINES=()
while read -r def; do
    [[ -n "$def" ]] && WX_DEFINES+=("$def")
done < <(echo "$WX_CXXFLAGS" | tr ' ' '\n' | sed -n 's/^-D//p' | sort -u)

CB_DEFINES=(BUILDING_PLUGIN CB_PRECOMP WX_PRECOMP)
if [[ -f "$TOP_SRCDIR/src/include/autorevision.h" ]]; then
    SVN_REV="$(sed -n 's/.*svn_revision = \([0-9]*\);.*/\1/p' "$TOP_SRCDIR/src/include/autorevision.h" | head -1)"
else
    SVN_REV=""
fi

REL_CB_INCLUDES=(
    codeblocks
    codeblocks/tinyxml
    codeblocks/scripting/include
    codeblocks/scripting/bindings
    codeblocks/wxscintilla/include
)
REL_WX_INCLUDES=()
REL_WX_LIB_INCLUDES=()
REL_WX_OTHER_INCLUDES=()
for p in "${WX_INC_PATHS[@]}"; do
    rel=""
    if [[ "$p" == "$WX_PREFIX/"* ]]; then
        rel="wx/${p#$WX_PREFIX/}"
    else
        rel="wx/external/$(echo "$p" | sed 's|^/||' | tr '/' '_')"
    fi
    if [[ "$rel" == *"/lib/wx/include/"* ]]; then
        REL_WX_LIB_INCLUDES+=("$rel")
    else
        REL_WX_OTHER_INCLUDES+=("$rel")
    fi
done
REL_WX_INCLUDES=("${REL_WX_LIB_INCLUDES[@]}" "${REL_WX_OTHER_INCLUDES[@]}")

METADATA="$OUTPUT/metadata/sdk-metadata.json"
{
    echo '{'
    echo '  "format_version": 1,'
    echo "  \"sdk_version_major\": 2,"
    echo "  \"sdk_version_minor\": 26,"
    echo "  \"sdk_version_release\": 0,"
    printf '  "codeblocks_version": %s,\n' "$(printf '%s' "$CB_VERSION" | python3 -c 'import json,sys; print(json.dumps(sys.stdin.read()))')"
    if [[ -n "$SVN_REV" ]]; then
        echo "  \"svn_revision\": $SVN_REV,"
        printf '  \"distribution_build_identity\": %s,\n' "$(printf '%s@%s' "$CB_VERSION" "$SVN_REV" | python3 -c 'import json,sys; print(json.dumps(sys.stdin.read()))')"
    else
        echo '  "svn_revision": null,'
        printf '  \"distribution_build_identity\": %s,\n' "$(printf '%s' "$CB_VERSION" | python3 -c 'import json,sys; print(json.dumps(sys.stdin.read()))')"
    fi
    printf '  "wx_widgets_version": %s,\n' "$(printf '%s' "$WX_VERSION" | python3 -c 'import json,sys; print(json.dumps(sys.stdin.read()))')"
    printf '  "wx_basename": %s,\n' "$(printf '%s' "$WX_BASENAME" | python3 -c 'import json,sys; print(json.dumps(sys.stdin.read()))')"
    printf '  "target_architecture": %s,\n' "$(printf '%s' "$TARGET_ARCH" | python3 -c 'import json,sys; print(json.dumps(sys.stdin.read()))')"
    echo '  "include_directories_relative_to_sdk": ['
    first=1
    for d in "${REL_CB_INCLUDES[@]}" "${REL_WX_INCLUDES[@]}"; do
        [[ $first -eq 1 ]] && first=0 || echo ','
        printf '    %s' "$(printf '%s' "$d" | python3 -c 'import json,sys; print(json.dumps(sys.stdin.read()))')"
    done
    echo ''
    echo '  ],'
    echo '  "compiler_defines": ['
    first=1
    for d in "${CB_DEFINES[@]}" "${WX_DEFINES[@]}"; do
        [[ $first -eq 1 ]] && first=0 || echo ','
        printf '    %s' "$(printf '%s' "$d" | python3 -c 'import json,sys; print(json.dumps(sys.stdin.read()))')"
    done
    echo ''
    echo '  ],'
    echo '  "linker": {'
    echo '    "macos": {'
    echo '      "frameworks_dir_relative_to_host": "Contents/Frameworks",'
    echo '      "load_dylibs": ['
    echo '        "@rpath/libcodeblocks.0.dylib"'
    echo '      ],'
    echo '      "plugin_lc_rpath_hypothesis": "@executable_path/../Frameworks",'
    echo '      "notes": "Link using host CodeBlocks.app Frameworks at build time; install names must stay @rpath (M2 verifies runtime)."'
    echo '    }'
    echo '  }'
    echo '}'
} > "$METADATA"

echo "Generated plugin SDK tree at $OUTPUT"