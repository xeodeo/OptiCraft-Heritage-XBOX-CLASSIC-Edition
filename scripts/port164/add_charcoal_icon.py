#!/usr/bin/env python3
"""Put the Java 1.6.4 charcoal icon into the 1.6.4 build's gui/items.png.

Why: Java 1.6.4 ItemCoal draws charcoal with its own icon ("charcoal"), while
1.2.5 and 1.5.2 reuse the coal one. The game's items atlas is the 1.5.2 one, so
the icon goes in a cell 1.5.2 left empty: ItemCoal::CHARCOAL_ICON (189). That
cell is also in TexDlTables::kNew152Items, so packs without charcoal.png keep
this icon (buzon-xbox 203).

Usage:
  python -I scripts/port164/add_charcoal_icon.py <src164> <items.png> [<items.png> ...]
  <src164> = mcp-diff/src164 (reads assets/minecraft/textures/items/charcoal.png)
Each items.png is rewritten in place (16x16 cells at 256x256, or scaled cells).
"""
import sys
from pathlib import Path

from PIL import Image

CHARCOAL_ICON = 189


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    src = Path(sys.argv[1]) / "assets/minecraft/textures/items/charcoal.png"
    icon = Image.open(src).convert("RGBA")
    for target in sys.argv[2:]:
        atlas = Image.open(target).convert("RGBA")
        cell = atlas.size[0] // 16
        x, y = CHARCOAL_ICON % 16 * cell, CHARCOAL_ICON // 16 * cell
        scaled = icon if icon.size == (cell, cell) else icon.resize((cell, cell), Image.NEAREST)
        # Clear the cell first so a re-run does not blend over an older icon.
        atlas.paste(Image.new("RGBA", (cell, cell)), (x, y))
        atlas.paste(scaled, (x, y))
        atlas.save(target, optimize=True)
        print(f"{target}: charcoal -> cell {CHARCOAL_ICON} ({cell}px)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
