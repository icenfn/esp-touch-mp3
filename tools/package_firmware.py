"""Run inside GitHub Actions after the IDF build, never compiles anything."""
import hashlib
import json
import shutil
from pathlib import Path

root = Path(__file__).resolve().parents[1]
build = root / "build"
out = root / "dist"
out.mkdir(exist_ok=True)
for name in ["esp-touch-mp3-n32r8.bin", "esp-touch-mp3.bin", "bootloader/bootloader.bin", "partition_table/partition-table.bin", "flasher_args.json", "flash_args"]:
    source = build / name
    if source.is_file():
        dest = out / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, dest)
shutil.copyfile(root / "sdkconfig", out / "sdkconfig")
shutil.copyfile(root / "partitions.csv", out / "partitions.csv")
shutil.copyfile(root / "docs" / "FLASHING.md", out / "FLASHING.md")
for filename in ["LICENSE", "THIRD_PARTY.md", "THIRD_PARTY_FONTS.md"]:
    shutil.copyfile(root / filename, out / filename)
font_license = root / "licenses" / "NotoSansCJKsc-OFL.txt"
if font_license.is_file():
    font_dest = out / "licenses" / font_license.name
    font_dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(font_license, font_dest)
for dirname in ["components", "managed_components"]:
    for source in (root / dirname).rglob("*"):
        if source.is_file() and source.name.upper().startswith(("LICENSE", "NOTICE", "COPYING")):
            dest = out / "licenses" / source.relative_to(root)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, dest)
# IDF itself contains bundled third-party software; include its root notices.
import os
idf = Path(os.environ["IDF_PATH"])
for filename in ["LICENSE", "COPYRIGHT"]:
    if (idf / filename).is_file():
        dest = out / "licenses" / "esp-idf" / filename
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(idf / filename, dest)
(out / "SHA256SUMS").write_text("".join(
    f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.relative_to(out)}\n"
    for path in sorted(out.rglob("*")) if path.is_file() and path.name != "SHA256SUMS"
))
args = json.loads((build / "flasher_args.json").read_text())
print("Flash offsets:", args.get("flash_files", {}))
