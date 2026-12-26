#!/usr/bin/env python3
"""Paste the 1.7.10 item icons that have no 1.6.4 cell into /gui/items.png of the 1.7.10 data dir.

Why: build_data_1710.py only swaps pictures of cells that already exist (1.5.2 names). The new
1.7.10 items of the game side (fish types, command block minecart) need cells of their own;
197-203 were empty in the 1.6.4 atlas and are reserved for them (Item::*_ICON constants in
ItemFishFood.h / EntityMinecartCommandBlock). Run after build_data_1710.py; it only writes those
cells, so running it twice is harmless.

Usage:
  python -I scripts/port1710/add_game_assets_1710.py --data <build/port1710-data>
      --jar-assets <mcp-diff/v1710/jarassets/assets/minecraft>
"""

from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image

# cell -> 1.7.10 jar texture (textures/items/...). Keep in step with TexDlTables.h kItemCells.
CELLS = {
    197: "fish_salmon_raw.png",
    198: "fish_salmon_cooked.png",
    199: "fish_clownfish_raw.png",
    200: "fish_pufferfish_raw.png",
    201: "minecart_command_block.png",
}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", required=True, type=Path)
    parser.add_argument("--jar-assets", required=True, type=Path)
    args = parser.parse_args()

    atlas_path = args.data / "assets" / "gui" / "items.png"
    atlas = Image.open(atlas_path).convert("RGBA")
    cell = atlas.size[0] // 16
    for index, name in CELLS.items():
        with Image.open(args.jar_assets / "textures" / "items" / name) as icon:
            icon = icon.convert("RGBA").resize((cell, cell), Image.NEAREST)
            x, y = (index % 16) * cell, (index // 16) * cell
            atlas.paste((0, 0, 0, 0), (x, y, x + cell, y + cell))
            atlas.paste(icon, (x, y))
        print(f"cell {index}: {name}")
    atlas.save(atlas_path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
