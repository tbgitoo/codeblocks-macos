"""Rebuild W2ToolTest.zip from shipped openfileslist.zip (wx-friendly layout)."""
import shutil
import sys
import zipfile
from pathlib import Path

PAT = b'Plugin name="OpenFilesList"'
REP = b'Plugin name="W2ToolTest"'


def main() -> int:
    if len(sys.argv) != 2:
        print("Usage: build_w2_tooltest_zip.py STAGED_DISTRIBUTION_ROOT", file=sys.stderr)
        return 2

    dist = Path(sys.argv[1])
    shell = dist / "share" / "codeblocks" / "openfileslist.zip"
    if not shell.is_file():
        shell = dist / "share" / "CodeBlocks" / "openfileslist.zip"
    if not shell.is_file():
        print(f"ERROR: openfileslist.zip not under {dist / 'share'}", file=sys.stderr)
        return 1

    here = Path(__file__).resolve().parent
    w2zip = here / "W2ToolTest.zip"
    manifest_path = here / "manifest.xml"

    with zipfile.ZipFile(shell) as zin:
        raw = zin.read("manifest.xml")
        if PAT not in raw:
            print("ERROR: expected OpenFilesList manifest shell", file=sys.stderr)
            return 1
        new = raw.replace(PAT, REP)
        manifest_path.write_bytes(new)
        with zipfile.ZipFile(w2zip, "w") as zout:
            for item in zin.infolist():
                data = new if item.filename == "manifest.xml" else zin.read(item.filename)
                zout.writestr(item, data)

    print(f"Wrote {w2zip} ({w2zip.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())