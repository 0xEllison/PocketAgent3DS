#!/usr/bin/env python3
"""Combine host framebuffer previews into PNGs. Requires Pillow.
Run tools/test_host.sh first; these are not hardware screenshots.
"""
from pathlib import Path
from PIL import Image, ImageDraw

root = Path(__file__).resolve().parent.parent
for mode, stem in (("", "chat"), ("settings-", "settings")):
    top = Image.open(root / f"docs/preview-{mode}top.ppm")
    bottom = Image.open(root / f"docs/preview-{mode}bottom.ppm")
    canvas = Image.new("RGB", (432, 540), (6, 12, 18))
    ImageDraw.Draw(canvas).text((16, 6), "HOST RENDER / NOT A 3DS SCREENSHOT", fill=(146, 169, 183))
    canvas.paste(top, (16, 28))
    canvas.paste(bottom, (56, 284))
    canvas.resize((864, 1080), Image.Resampling.NEAREST).save(root / f"docs/preview-{stem}.png")
