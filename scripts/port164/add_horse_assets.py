#!/usr/bin/env python3
"""Put the Java 1.6.4 horse assets into a 1.6.4 data root (buzon-xbox 204).

Why: the 1.6.4 build draws horses, donkeys and mules (ModelHorse/RenderHorse),
their inventory screen and the horse armour items, and plays mob.horse.*.
Java 1.6.4 keeps those in assets/minecraft/...; the game reads the 1.5.2 layout
(assets/mob, assets/gui, resources/sound3), so each file goes where the
C++ code asks for it:

  textures/entity/horse/*.png        -> assets/mob/horse/*.png      (RenderHorse)
  textures/entity/horse/armor/*.png  -> assets/mob/horse/armor/*.png
  textures/gui/container/horse.png   -> assets/gui/horse.png        (GuiScreenHorseInventory)
  textures/items/*_horse_armor.png   -> assets/gui/items.png cells 192/193/194
                                        (Item::HORSE_ARMOR_*_ICON, empty in 1.5.2)
  sounds/mob/horse/**.ogg            -> resources/sound3/mob/horse/**.ogg
                                        (SoundPool: mob/horse/donkey/idle2.ogg = "mob.horse.donkey.idle")
  textures/gui/icons.png (parts)     -> assets/gui/icons.png: mount hearts (x 52-105, y 9-17) and
                                        the jump bar (y 84-93), which the 1.5.2 sheet lacks
                                        (GuiIngame::renderPlayerStatusHudGeometry, part B), and
                                        the yellow absorption hearts (x 160-177, y 0-8 and the
                                        hardcore row y 45-53; buzon-xbox 205)

The 1.6.4 jar has no sounds: they come from Mojang's asset index (the local
1.7.10 one, same files as 1.6.4 for horses), copied byte for byte like every
other sound3 .ogg (those are Mojang's originals too).

Usage:
  python -I scripts/port164/add_horse_assets.py --src164 <mcp-diff/src164>
         --assets <.../xeolauncher/assets> [--index 1.7.10] <data root> [<data root> ...]
A data root holds assets/ and resources/ (build/port164-data, or an unpacked
assets.pak). Re-running it gives the same result.
"""
import argparse
import json
import shutil
import sys
from pathlib import Path

from PIL import Image

ICONS = {  # 1.6.4 item texture -> items.png cell (Item.h HORSE_ARMOR_*_ICON)
    "iron_horse_armor.png": 192,
    "gold_horse_armor.png": 193,
    "diamond_horse_armor.png": 194,
}
SOUND_PREFIX = "minecraft/sounds/mob/horse/"


def copy_textures(src164: Path, root: Path) -> int:
    count = 0
    horse = src164 / "assets/minecraft/textures/entity/horse"
    for png in sorted(horse.rglob("*.png")):
        dest = root / "assets/mob/horse" / png.relative_to(horse)
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(png, dest)
        count += 1
    gui = src164 / "assets/minecraft/textures/gui/container/horse.png"
    shutil.copyfile(gui, root / "assets/gui/horse.png")
    return count + 1


def add_icons(src164: Path, root: Path) -> None:
    target = root / "assets/gui/items.png"
    atlas = Image.open(target).convert("RGBA")
    cell = atlas.size[0] // 16
    for name, index in ICONS.items():
        icon = Image.open(src164 / "assets/minecraft/textures/items" / name).convert("RGBA")
        if icon.size != (cell, cell):
            icon = icon.resize((cell, cell), Image.NEAREST)
        x, y = index % 16 * cell, index // 16 * cell
        # Clear first so a re-run does not blend over the previous icon.
        atlas.paste(Image.new("RGBA", (cell, cell)), (x, y))
        atlas.paste(icon, (x, y))
    atlas.save(target, optimize=True)


# Java 1.6.4 icons.png pieces the 1.5.2 sheet does not have, in 256x256 units:
# mount heart container/flash/full/half (u 52, 61, 88, 97 at v 9) and the
# horse jump bar (background v 84, fill v 89, 182 wide). The 1.5.2 sheet has an
# unused purple placeholder / nothing there. Also the absorption hearts, full
# and half (u 160/169 at v 0, hardcore v 45), empty in the 1.5.2 sheet.
HUD_RECTS = [(52, 9, 106, 18), (0, 84, 182, 94), (160, 0, 178, 9), (160, 45, 178, 54)]


def add_hud_icons(src164: Path, root: Path) -> None:
    target = root / "assets/gui/icons.png"
    sheet = Image.open(target).convert("RGBA")
    java = Image.open(src164 / "assets/minecraft/textures/gui/icons.png").convert("RGBA")
    scale = sheet.size[0] / 256.0
    if java.size != sheet.size:
        java = java.resize(sheet.size, Image.NEAREST)
    for x0, y0, x1, y1 in HUD_RECTS:
        box = tuple(int(round(v * scale)) for v in (x0, y0, x1, y1))
        # Clear first so the placeholder does not show through transparent pixels.
        sheet.paste(Image.new("RGBA", (box[2] - box[0], box[3] - box[1])), box[:2])
        sheet.paste(java.crop(box), box[:2])
    sheet.save(target, optimize=True)


def copy_sounds(assets: Path, index_name: str, root: Path) -> int:
    index = json.loads((assets / "indexes" / f"{index_name}.json").read_text(encoding="utf-8"))
    count = 0
    for name, entry in sorted(index["objects"].items()):
        if not name.startswith(SOUND_PREFIX) or not name.endswith(".ogg"):
            continue
        digest = entry["hash"]
        obj = assets / "objects" / digest[:2] / digest
        dest = root / "resources/sound3/mob/horse" / name[len(SOUND_PREFIX):]
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(obj, dest)
        count += 1
    return count


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--src164", required=True, type=Path)
    ap.add_argument("--assets", required=True, type=Path)
    ap.add_argument("--index", default="1.7.10")
    ap.add_argument("roots", nargs="+", type=Path)
    args = ap.parse_args()
    for root in args.roots:
        textures = copy_textures(args.src164, root)
        add_icons(args.src164, root)
        add_hud_icons(args.src164, root)
        sounds = copy_sounds(args.assets, args.index, root)
        print(f"{root}: {textures} textures, 3 icons, HUD icons, {sounds} sounds")
    return 0


if __name__ == "__main__":
    sys.exit(main())
