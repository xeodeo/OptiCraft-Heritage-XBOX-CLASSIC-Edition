#!/usr/bin/env python3
"""Add the Java 1.7.10 language keys the game's .lang files lack, in every language.

Why (buzon-xbox 227): the 1.7.10 blocks (acacia, dark oak, podzol, red sand, the new flowers,
double plants, packed ice, stained glass) are named with Java 1.7.10's own keys
(tile.flower2.poppy.name, tile.doublePlant.sunflower.name...), in all languages, never by hand.
Same rules as scripts/port164/merge_lang_164.py, whose helpers this reuses:
  * the key set is Java 1.7.10's en_US.lang, read from the official jar;
  * every other language takes its value from the Mojang asset objects of the 1.7.10 index
    (the jar ships only en_US);
  * only missing keys are appended, so a second run adds nothing and the 1.5.2/1.6.4 values the
    game already has stay as they are.

Usage:
  python -I scripts/port1710/merge_lang_1710.py --jar <mcp-diff/v1710/jars/minecraft.jar>
         --assets <Downloads/xeolauncher/assets> [--index 1.7.10] <lang dir> [<lang dir> ...]
"""
import argparse
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "port164"))
import merge_lang_164 as base  # noqa: E402

base.HEADER = "# Java 1.7.10 keys added by scripts/port1710/merge_lang_1710.py (buzon-xbox 227)"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--jar", required=True, type=Path)
    ap.add_argument("--assets", required=True, type=Path)
    ap.add_argument("--index", default="1.7.10")
    ap.add_argument("dirs", nargs="+", type=Path)
    args = ap.parse_args()

    with zipfile.ZipFile(args.jar) as jar:
        en = base.parse_lang(jar.read("assets/minecraft/lang/en_US.lang").decode("utf-8"))
    keys = list(en.keys())
    mojang = base.load_mojang_langs(args.assets, args.index)
    mojang["en_us"] = en
    print(f"1.7.10 keys: {len(keys)}, Mojang languages: {len(mojang)}")

    total = 0
    for folder in args.dirs:
        for path in sorted(folder.glob("*.lang")):
            values = mojang.get(path.stem.lower())
            if values is None:
                print(f"  {path.name}: no Mojang file, left as is (en_US fallback)")
                continue
            added = base.merge_file(path, keys, {k: values[k] for k in keys if k in values})
            total += added
            print(f"  {path}: +{added}")
    print(f"added {total} lines")
    return 0


if __name__ == "__main__":
    sys.exit(main())
