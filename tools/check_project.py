"""Lightweight source/config consistency checks; no local compilation."""
from pathlib import Path
import csv
import re

root = Path(__file__).resolve().parents[1]
config = (root / "sdkconfig.defaults").read_text()
assert "CONFIG_ESPTOOLPY_FLASHSIZE_32MB=y" in config
assert "CONFIG_SPIRAM_MODE_OCT=y" in config
assert "CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL=y" not in config
previous_end = 0
for row in csv.reader((root / "partitions.csv").read_text().splitlines()):
    if not row or row[0].lstrip().startswith("#"):
        continue
    name, kind, subtype, offset, size = [v.strip() for v in row[:5]]
    start, length = int(offset, 0), int(size, 0)
    assert start >= previous_end, name
    assert start + length <= 32 * 1024 * 1024, name
    if kind == "app":
        assert start % 0x10000 == 0
    previous_end = start + length
cmake = (root / "main/CMakeLists.txt").read_text()
for source in re.findall(r'"([^"]+\.(?:cpp|c))"', cmake):
    assert (root / "main" / source).is_file(), source
for doc in ["README.md", "docs/preview.svg", "docs/FLASHING.md", "docs/TEST_PLAN.md", "THIRD_PARTY.md", "THIRD_PARTY_FONTS.md", "licenses/NotoSansCJKsc-OFL.txt"]:
    assert (root / doc).is_file(), doc
assert (root / "main/font_noto_sc_14.c").stat().st_size > 1_000_000
assert (root / "main/font_noto_sc_16.c").stat().st_size > 1_000_000
ui_han = {ord(ch) for path in (root / "main").glob("*.cpp") for ch in path.read_text() if "\u3400" <= ch <= "\u9fff"}
for font in [root / "main/font_noto_sc_14.c", root / "main/font_noto_sc_16.c"]:
    codepoints = {int(value, 16) for value in re.findall(r"/\* U\+([0-9A-Fa-f]+)", font.read_text())}
    assert ui_han <= codepoints, f"Missing built-in Chinese glyphs in {font.name}"
print("Project consistency checks passed")
