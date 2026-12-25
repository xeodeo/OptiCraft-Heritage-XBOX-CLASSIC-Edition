#!/usr/bin/env python3
"""Build the 1.7.10 data dir: the 1.6.4 one with every vanilla texture taken from the 1.7.10 jar.

Why (user rule, buzon-xbox 227): the 1.7.10 build draws Java 1.7.10's own art, not NewFeatures
copies and not the 1.5.2/1.6.4 pictures the 1.6.4 data dir carries. Everything that is not vanilla
(ChocoCraft, legacy UI, skins, console GUI sheets, CTM, mod icons) is kept as the 1.6.4 dir has it.
The 1.6.4 data dir is only read.

What it does:
  1. Copies <src data> to <out data> (fresh copy each run).
  2. Loose PNGs: a file whose pixels equal a Java 1.6.4 texture is replaced by the 1.7.10 file of
     the same asset path (1.7.10 renamed only items/fish_raw -> fish_cod_raw). MANUAL_LOOSE covers
     the few files the dir still has in their 1.5.2 form.
  3. /terrain.png and /gui/items.png: every cell named in Texture152Atlas.h gets the 1.7.10 icon of
     that name (1.5.2 name -> 1.6.4 asset by identical pixels -> same 1.7.10 asset path). Animated
     strips (water, lava, fire, portal) keep their cells: the game animates those itself.
  4. /blocks164.png is rebuilt from the 1.7.10 jar with the cell list of Blocks164.h (the 1.6.4
     cells first, unchanged order, then the 1.7.10 blocks).
  5. Writes a JSON report of every change.

Usage:
  python -I scripts/port1710/build_data_1710.py --src-data <wt-164/build/port164-data>
      --out-data <wt-1710/build/port1710-data> --jar <mcp-diff/v1710/jars/minecraft.jar>
      --src164 <mcp-diff/src164> --src152 <mcp-diff/src152> --report <json>
"""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import re
import shutil
import sys
import zipfile
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
JAR_TEX = "assets/minecraft/textures/"

# 1.7.10 renamed this one (and redrew it as the cod).
RENAMED_1710 = {"items/fish_raw.png": "items/fish_cod_raw.png"}

# Header names whose 1.5.2 picture is not any Java 1.6.4 texture: Mojang redrew them in 1.6.
MANUAL_ATLAS = {("blocks", "blockLapis.png"): "blocks/lapis_block.png"}

# Loose files of the data dir still in their 1.5.2 form, with the 1.7.10 asset that replaces them.
# Only same-size pictures with the same layout (the zombie pigman went 64x64 in 1.7: kept).
MANUAL_LOOSE = {
    "textures/blocks/blockLapis.png": "blocks/lapis_block.png",
    "mob/enderdragon/dragon.png": "entity/enderdragon/dragon.png",
}

# Console GUI sheets are redrawn for the Xbox (Legacy UI); never overwrite them.
KEEP_PREFIXES = ("legacy/", "chococraft/", "skins/", "gui/gui.png", "gui/icons.png", "gui/inventory.png")


def pixels_key(image: Image.Image) -> str:
    image = image.convert("RGBA")
    return hashlib.md5(image.tobytes() + repr(image.size).encode()).hexdigest()


def first_frame(image: Image.Image, cell: int) -> Image.Image:
    image = image.convert("RGBA")
    if image.height > image.width:
        image = image.crop((0, 0, image.width, image.width))
    if image.size != (cell, cell):
        image = image.resize((cell, cell), Image.NEAREST)
    return image


class Jar:
    def __init__(self, path: Path):
        self.zip = zipfile.ZipFile(path)
        self.names = {n[len(JAR_TEX):] for n in self.zip.namelist() if n.startswith(JAR_TEX) and n.endswith(".png")}
        self.by_pixels: dict[str, str] = {}
        for rel in sorted(self.names):
            self.by_pixels.setdefault(pixels_key(self.image(rel)), rel)

    def image(self, rel: str) -> Image.Image:
        with self.zip.open(JAR_TEX + rel) as handle:
            return Image.open(io.BytesIO(handle.read())).convert("RGBA")

    def raw(self, rel: str) -> bytes:
        return self.zip.read(JAR_TEX + rel)


def index_164(root: Path, jar: Jar) -> dict[str, str]:
    """pixels key -> 1.6.4 asset path (relative to textures/). Square crop for animated strips.

    Several 1.6.4 textures can share one picture: the oak log top was also the birch, spruce and
    jungle top until 1.7 drew their own. A 1.5.2 tree_top.png must then map to log_oak_top, so the
    candidate whose 1.7.10 picture is still the 1.6.4 one wins over the ones 1.7.10 redrew."""
    groups: dict[str, list[tuple[str, Image.Image]]] = {}
    for path in sorted(root.rglob("*.png")):
        rel = path.relative_to(root).as_posix()
        with Image.open(path) as image:
            image = image.convert("RGBA")
            groups.setdefault(pixels_key(image), []).append((rel, image))
            if image.height > image.width:
                square = image.crop((0, 0, image.width, image.width))
                groups.setdefault(pixels_key(square), []).append((rel, image))
    out: dict[str, str] = {}
    for key, candidates in groups.items():
        best = candidates[0][0]
        for rel, image in candidates:
            if rel in jar.names and pixels_key(jar.image(rel)) == pixels_key(image):
                best = rel
                break
        out[key] = best
    return out


def to_1710(rel164: str, jar: Jar, tex164: Path) -> str | None:
    rel = RENAMED_1710.get(rel164, rel164)
    if rel in jar.names:
        return rel
    # Renamed in 1.7.10 with the same picture (items/fish_cooked -> fish_cod_cooked).
    with Image.open(tex164 / rel164) as image:
        return jar.by_pixels.get(pixels_key(image))


def parse_atlas_header(path: Path, section: str) -> list[tuple[str, int]]:
    text = path.read_text(encoding="utf-8")
    body = text.split(section, 1)[1].split("};", 1)[0]
    return [(name, int(index)) for name, index in re.findall(r'\{"([^"]+)", (\d+)\}', body)]


def parse_blocks164_cells(path: Path) -> list[str]:
    text = path.read_text(encoding="utf-8")
    body = text.split("kCellNames[CELL_COUNT] = {", 1)[1].split("};", 1)[0]
    return re.findall(r'"([^"]+)"', body)


def update_atlas(atlas_path: Path, cells: list[tuple[str, int]], folder: str, src152: Path,
                 idx164: dict[str, str], jar: Jar, tex164: Path, report: list) -> None:
    atlas = Image.open(atlas_path).convert("RGBA")
    cell = atlas.size[0] // 16
    changed = 0
    for name, index in cells:
        target = MANUAL_ATLAS.get((folder, name))
        if target is None:
            source = src152 / "textures" / folder / name
            if not source.is_file():
                report.append({"atlas": atlas_path.name, "cell": index, "name": name, "skip": "no 1.5.2 file"})
                continue
            with Image.open(source) as image:
                rel164 = idx164.get(pixels_key(first_frame(image, image.width)))
            target = to_1710(rel164, jar, tex164) if rel164 else None
        if target is None:
            report.append({"atlas": atlas_path.name, "cell": index, "name": name, "skip": "no 1.7.10 match"})
            continue
        icon = jar.image(target)
        if icon.height > icon.width:
            continue  # animated: the game's own FX owns these cells
        icon = first_frame(icon, cell)
        x, y = index % 16 * cell, index // 16 * cell
        if pixels_key(atlas.crop((x, y, x + cell, y + cell))) == pixels_key(icon):
            continue
        atlas.paste(Image.new("RGBA", (cell, cell)), (x, y))
        atlas.paste(icon, (x, y))
        changed += 1
        report.append({"atlas": atlas_path.name, "cell": index, "name": name, "from1710": target})
    atlas.save(atlas_path, optimize=True)
    print(f"{atlas_path}: {changed} cells from 1.7.10")


def build_blocks164(out: Path, names: list[str], jar: Jar) -> None:
    atlas = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    for index, name in enumerate(names):
        rel = f"blocks/{name}.png"
        if rel not in jar.names:
            raise FileNotFoundError(f"1.7.10 jar has no {rel}")
        atlas.paste(first_frame(jar.image(rel), 16), (index % 16 * 16, index // 16 * 16))
    atlas.save(out, optimize=True)
    print(f"{out}: {len(names)} cells from 1.7.10")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--src-data", type=Path, required=True)
    parser.add_argument("--out-data", type=Path, required=True)
    parser.add_argument("--jar", type=Path, required=True)
    parser.add_argument("--src164", type=Path, required=True)
    parser.add_argument("--src152", type=Path, required=True)
    parser.add_argument("--report", type=Path, required=True)
    args = parser.parse_args()

    if args.out_data.resolve() == args.src_data.resolve():
        raise SystemExit("refusing to write into the source data dir")
    if args.out_data.exists():
        shutil.rmtree(args.out_data)
    shutil.copytree(args.src_data, args.out_data)
    assets = args.out_data / "assets"

    jar = Jar(args.jar)
    tex164 = args.src164 / "assets/minecraft/textures"
    idx164 = index_164(tex164, jar)
    report: list = []

    # 2. Loose files.
    loose = 0
    for path in sorted(assets.rglob("*.png")):
        rel = path.relative_to(assets).as_posix()
        if rel.startswith(KEEP_PREFIXES) or rel in ("terrain.png", "gui/items.png", "blocks164.png"):
            continue
        target = MANUAL_LOOSE.get(rel)
        if target is None:
            with Image.open(path) as image:
                rel164 = idx164.get(pixels_key(image))
            if rel164 is None:
                continue
            target = to_1710(rel164, jar, tex164)
        if target is None:
            continue
        new = jar.image(target)
        with Image.open(path) as image:
            if image.size != new.size:
                report.append({"loose": rel, "skip": f"size {image.size} vs 1.7.10 {new.size}", "target": target})
                continue
            if pixels_key(image) == pixels_key(new):
                continue
        path.write_bytes(jar.raw(target))
        loose += 1
        report.append({"loose": rel, "from1710": target})
    print(f"loose files from 1.7.10: {loose}")

    # 3. Atlases.
    header = REPO / "src/net/minecraft/src/Texture152Atlas.h"
    update_atlas(assets / "terrain.png", parse_atlas_header(header, "kBlockIcons[]"), "blocks",
                 args.src152, idx164, jar, tex164, report)
    update_atlas(assets / "gui/items.png", parse_atlas_header(header, "kItemIcons[]"), "items",
                 args.src152, idx164, jar, tex164, report)

    # 4. Second block sheet.
    build_blocks164(assets / "blocks164.png", parse_blocks164_cells(REPO / "src/net/minecraft/src/Blocks164.h"), jar)

    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"report: {args.report} ({len(report)} entries)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
