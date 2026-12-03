#!/usr/bin/env python3
"""Build /legacy/panorama_night.png for the "Menu Background" option.

Legacy Console Edition (TU19) ships the title panorama twice: day
(Panorama_Background_S.png) and night (Panorama_Background_N.png), both
820x144. Our /legacy/panorama.png is the day strip at 1230x216, so the night
one is upscaled to that exact size (Lanczos) so the menu code can treat both
the same way (same aspect ratio, same UV maths, same PS2 downsizing at upload).
User 03-12-2026 allowed LCE assets.

Usage: python scripts/make_night_panorama.py [path/to/Panorama_Background_N.png] [out1.png ...]
With no outputs it writes data/assets/legacy/panorama_night.png and
bin/ps2/usb/MCBETA/data/assets/legacy/panorama_night.png.
"""
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_SRC = os.path.join(os.path.dirname(ROOT), "lce-tu19", "Minecraft.Client", "Common",
                           "Media", "Graphics", "Panorama_Background_N.png")
DEFAULT_OUT = [
    os.path.join(ROOT, "data", "assets", "legacy", "panorama_night.png"),
    os.path.join(ROOT, "bin", "ps2", "usb", "MCBETA", "data", "assets", "legacy", "panorama_night.png"),
]
TARGET_SIZE = (1230, 216)  # same as data/assets/legacy/panorama.png


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_SRC
    outs = sys.argv[2:] or DEFAULT_OUT
    img = Image.open(src).convert("RGB")
    img = img.resize(TARGET_SIZE, Image.LANCZOS)
    for out in outs:
        os.makedirs(os.path.dirname(out), exist_ok=True)
        img.save(out, optimize=True)
        print("wrote", out, img.size)


if __name__ == "__main__":
    main()
