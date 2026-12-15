#!/usr/bin/env python3
"""Build /blocks164.png, the atlas of the Java 1.6.4 blocks 1.5.2 lacks.

Why a second atlas: the 1.5.2 terrain.png (scripts/port152/build_textures_152.py)
has 3 free cells and the 16 stained clay colours need 16. The game draws these
blocks from this 256x256 sheet with the same 16x16-cell UV rules as terrain.png
(src/net/minecraft/src/Blocks164.h). The cell order below must match
Blocks164::kCellNames.

Usage:
  python build_blocks164_atlas.py --source <mcp-diff>/src164/assets/minecraft/textures/blocks
                                  --out <data dir>/assets/blocks164.png
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from PIL import Image

CELL = 16
ATLAS_SIZE = 256

# Java 1.6.4 BlockColored: cell m (block metadata) = dyeItemNames[~m & 15].
DYE_ITEM_NAMES = ["black", "red", "green", "brown", "blue", "purple", "cyan", "silver",
                  "gray", "pink", "lime", "yellow", "light_blue", "magenta", "orange", "white"]
CELLS = [f"hardened_clay_stained_{DYE_ITEM_NAMES[~m & 15]}" for m in range(16)] + [
    "hardened_clay",   # 16
    "coal_block",      # 17
    "hay_block_side",  # 18
    "hay_block_top",   # 19
]


def first_frame(image: Image.Image) -> Image.Image:
    # Animated textures are vertical strips; none of these are, but stay safe.
    image = image.convert("RGBA")
    if image.height > image.width:
        image = image.crop((0, 0, image.width, image.width))
    if image.size != (CELL, CELL):
        image = image.resize((CELL, CELL), Image.BOX)
    return image


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--source", type=Path, required=True, help="1.6.4 textures/blocks folder")
    parser.add_argument("--out", type=Path, required=True, help="blocks164.png to write")
    args = parser.parse_args()

    atlas = Image.new("RGBA", (ATLAS_SIZE, ATLAS_SIZE), (0, 0, 0, 0))
    for index, name in enumerate(CELLS):
        path = args.source / f"{name}.png"
        if not path.is_file():
            raise FileNotFoundError(f"missing 1.6.4 texture: {path}")
        with Image.open(path) as image:
            icon = first_frame(image)
        atlas.paste(icon, (index % 16 * CELL, index // 16 * CELL))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(args.out, optimize=True)
    print(f"{args.out}: {len(CELLS)} cells")
    return 0


if __name__ == "__main__":
    sys.exit(main())
