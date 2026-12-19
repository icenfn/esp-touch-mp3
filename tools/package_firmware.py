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
(out / "SHA256SUMS").write_text("".join(
    f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.relative_to(out)}\n"
    for path in sorted(out.rglob("*")) if path.is_file() and path.name != "SHA256SUMS"
))
args = json.loads((build / "flasher_args.json").read_text())
print("Flash offsets:", args.get("flash_files", {}))
