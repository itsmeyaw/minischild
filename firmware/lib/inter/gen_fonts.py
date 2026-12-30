#!/usr/bin/env python3
"""Regenerate the Inter fonts for LVGL 9.6 (design A sizes), with tabular digits.

Usage (from anywhere):
    python3 gen_fonts.py [--work DIR]

Needs: python3 with fontTools (pip install fonttools), node/npx.
Downloads Inter 4.1 (SIL OFL 1.1) once into --work (default: ./work next to this file),
checks its SHA-256, remaps digits, colon, plus and minus to Inter's tnum glyphs (what the browser
does for font-feature-settings: 'tnum'), converts each size with lv_font_conv, and writes
the .c files plus OFL.txt into this folder.
"""

import argparse
import hashlib
import re
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

from fontTools.ttLib import TTFont

INTER_VERSION = "4.1"
INTER_URL = f"https://github.com/rsms/inter/releases/download/v{INTER_VERSION}/Inter-{INTER_VERSION}.zip"
INTER_SHA256 = "9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e"
LV_FONT_CONV = "lv_font_conv@1.5.3"
# Basic Latin, Latin-1, Latin Extended-A, plus – ’ “ ” „ … → −
RANGE = "0x20-0x7e,0xa0-0x17f,0x2013,0x2019,0x201c,0x201d,0x201e,0x2026,0x2192,0x2212"
# (output name, Inter file, px size). Each row is one size+weight pair used by design A.
FONTS = [
    ("inter_regular_16", "Inter-Regular", 16),  # "min" unit, "space" key
    (
        "inter_regular_20",
        "Inter-Regular",
        20,
    ),  # body, header, delay, notice, canceled, results
    (
        "inter_regular_22",
        "Inter-Regular",
        22,
    ),  # destination, canceled route, keys, search input
    ("inter_semibold_20", "Inter-SemiBold", 20),  # header clock
    ("inter_semibold_22", "Inter-SemiBold", 22),  # route label
    ("inter_semibold_24", "Inter-SemiBold", 24),  # minutes
]
TNUM_CODES = list(range(0x30, 0x3A)) + [0x3A, 0x2B, 0x2212]  # 0-9 : + −


def fetch(work: Path) -> Path:
    zip_path = work / f"Inter-{INTER_VERSION}.zip"
    if (
        not zip_path.exists()
        or hashlib.sha256(zip_path.read_bytes()).hexdigest() != INTER_SHA256
    ):
        work.mkdir(parents=True, exist_ok=True)
        urllib.request.urlretrieve(INTER_URL, zip_path)
    digest = hashlib.sha256(zip_path.read_bytes()).hexdigest()
    if digest != INTER_SHA256:
        sys.exit(f"SHA-256 mismatch for {zip_path}: {digest}")
    with zipfile.ZipFile(zip_path) as z:
        z.extract("LICENSE.txt", work)
        for name in {n for _, n, _ in FONTS}:
            z.extract(f"extras/ttf/{name}.ttf", work)
    return work


def tnum_remap(src: Path, dst: Path) -> None:
    font = TTFont(src)
    gsub = font["GSUB"].table
    mapping = {}
    for fr in gsub.FeatureList.FeatureRecord:
        if fr.FeatureTag != "tnum":
            continue
        for li in fr.Feature.LookupListIndex:
            for st in gsub.LookupList.Lookup[li].SubTable:
                st = getattr(st, "ExtSubTable", st)
                mapping.update(getattr(st, "mapping", {}))
    for table in font["cmap"].tables:
        if not table.isUnicode():
            continue
        for code in TNUM_CODES:
            glyph = table.cmap.get(code)
            if glyph in mapping:
                table.cmap[code] = mapping[glyph]
    font.save(dst)


def main() -> None:
    here = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser()
    parser.add_argument("--work", type=Path, default=here / "work")
    args = parser.parse_args()

    work = fetch(args.work)
    shutil.copy(work / "LICENSE.txt", here / "OFL.txt")
    tnum_dir = work / "tnum"
    tnum_dir.mkdir(exist_ok=True)
    for name in {n for _, n, _ in FONTS}:
        tnum_remap(work / "extras/ttf" / f"{name}.ttf", tnum_dir / f"{name}-tnum.ttf")

    total = 0
    for out_name, font_name, px in FONTS:
        out = here / f"{out_name}.c"
        subprocess.run(
            [
                "npx",
                "--yes",
                LV_FONT_CONV,
                "--font",
                str(tnum_dir / f"{font_name}-tnum.ttf"),
                "--size",
                str(px),
                "--bpp",
                "4",
                "--format",
                "lvgl",
                "--no-compress",
                "--autohint-off",
                "-r",
                RANGE,
                "--lv-font-name",
                out_name,
                "-o",
                str(out),
            ],
            check=True,
        )
        # LVGL strikes through with the font's underline thickness; the design wants 1 px.
        text = out.read_text().replace(".underline_thickness = 2,", ".underline_thickness = 1,")
        # Keep local paths out of the generated header comment.
        text = re.sub(r"--font \S+", f"--font {font_name}.ttf", text, count=1)
        text = re.sub(r" -o \S+", "", text, count=1)
        out.write_text(text)
        total += out.stat().st_size
        print(f"{out.name}: {out.stat().st_size} bytes")
    print(f"total: {total} bytes (uncompressed, with kerning)")


if __name__ == "__main__":
    main()
