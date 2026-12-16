#!/usr/bin/env python3
"""Add the Java 1.6.4 lead / name tag textures to a 1.6.4 data dir or unpacked pak.

Why (buzon-xbox 206, phase 4): the lead knot model (RenderLeashKnot) binds
/item/lead_knot.png, and the two new items draw from gui/items.png cells the
1.5.2 atlas left empty: Item::LEASH_ICON (195) and Item::NAME_TAG_ICON (196).
Both cells are in TexDlTables::kNew152Items, so packs without lead.png /
name_tag.png keep these icons.

  textures/entity/lead_knot.png -> assets/item/lead_knot.png
  textures/items/lead.png        -> assets/gui/items.png cell 195
  textures/items/name_tag.png    -> assets/gui/items.png cell 196

Usage:
  python -I scripts/port164/add_leash_assets.py --src164 <mcp-diff/src164> <root> [<root> ...]
  <root> holds assets/ (build/port164-data or an unpacked assets.pak).
Re-running gives the same result (cells are cleared before pasting).
"""
import argparse
import shutil
import sys
from pathlib import Path

from PIL import Image

ICONS = {"lead.png": 195, "name_tag.png": 196}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--src164", required=True, type=Path)
    ap.add_argument("roots", nargs="+", type=Path)
    args = ap.parse_args()
    tex = args.src164 / "assets/minecraft/textures"
    for root in args.roots:
        knot = root / "assets/item/lead_knot.png"
        knot.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(tex / "entity/lead_knot.png", knot)

        target = root / "assets/gui/items.png"
        atlas = Image.open(target).convert("RGBA")
        cell = atlas.size[0] // 16
        for name, index in ICONS.items():
            icon = Image.open(tex / "items" / name).convert("RGBA")
            if icon.size != (cell, cell):
                icon = icon.resize((cell, cell), Image.NEAREST)
            x, y = index % 16 * cell, index // 16 * cell
            atlas.paste(Image.new("RGBA", (cell, cell)), (x, y))
            atlas.paste(icon, (x, y))
        atlas.save(target, optimize=True)
        print(f"{root}: lead_knot.png + icons {sorted(ICONS.values())} ({cell}px)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
