#!/usr/bin/env python3
"""Rebuild the bundled BMP bitmap font from Noto Sans Mono CJK SC 2.004.
Requires Pillow and fonttools. Original font is OFL-1.1; output retains that license.
Usage: python3 tools/build_font.py NotoSansMonoCJKsc-Regular.otf romfs/font.paf
"""
import hashlib
import struct
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont

source, target = map(Path, sys.argv[1:3])
font = ImageFont.truetype(str(source), 14)
cmap = TTFont(source).getBestCmap()
points = sorted(cp for cp in cmap if 32 <= cp <= 0xFFFF and not 0xD800 <= cp <= 0xDFFF)
with target.open("wb") as out:
    out.write(b"PAF1" + struct.pack("<I", len(points)))
    for cp in points:
        image = Image.new("L", (16, 16))
        ImageDraw.Draw(image).text((0, 13), chr(cp), font=font, anchor="ls", fill=255)
        width = 8 if cp < 128 else 16
        rows = [sum((1 << (15-x)) for x in range(width) if image.getpixel((x,y)) >= 96) for y in range(16)]
        out.write(struct.pack("<I16H", cp, *rows))
print(f"{len(points)} glyphs; {target.stat().st_size} bytes")
print("source sha256:", hashlib.sha256(source.read_bytes()).hexdigest())
print("output sha256:", hashlib.sha256(target.read_bytes()).hexdigest())
