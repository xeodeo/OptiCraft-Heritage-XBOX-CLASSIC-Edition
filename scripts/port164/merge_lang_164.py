#!/usr/bin/env python3
"""Add the Java 1.6.4 language keys the game's .lang files lack, in every language.

Why (buzon-xbox 203): the 1.6.4 build reads the 1.5.2 .lang files (data dir and
assets.pak, assets/lang/<code>.lang). They have no names for the 1.6.4 blocks
(carpet, stained clay, hay, coal block...) nor the other strings 1.6.4 added
(commands.playsound.*, horse items, attributes...), which later phases will use.
Hand-written en/es names in the code covered only two languages.

What it does, per <code>.lang in each target folder:
  * the key set is Java 1.6.4's own en_US.lang (mcp-diff/src164, from the jar);
  * en_US gets the 1.6.4 English values;
  * every other language gets its value from the Mojang asset objects of the
    same language (1.6.4 itself ships only en_US in the jar; the others come
    from the asset index, here the local 1.7.10 index, which carries the same
    keys). Keys newer than 1.6.4 are ignored because they are not in the set;
  * a key the file already has is NEVER touched (OptiCraft and mod keys stay);
  * missing keys are appended at the end under one comment line, so running it
    again adds nothing. A language with no Mojang file is left as it is: the
    game falls back to en_US for any key a language does not have.
Files keep their encoding (UTF-8) and line endings.

Usage:
  python -I scripts/port164/merge_lang_164.py --src164 <mcp-diff/src164>
         --assets <.../assets> [--index 1.7.10] <lang dir> [<lang dir> ...]
  <assets> holds indexes/<index>.json and objects/ (a vanilla launcher's).
"""
import argparse
import json
import sys
from pathlib import Path

HEADER = "# Java 1.6.4 keys added by scripts/port164/merge_lang_164.py (buzon-xbox 203)"


def parse_lang(text: str) -> dict:
    out = {}
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        key = key.strip()
        if key and key not in out:
            out[key] = value.strip()
    return out


def load_mojang_langs(assets: Path, index_name: str) -> dict:
    index = json.loads((assets / "indexes" / f"{index_name}.json").read_text(encoding="utf-8"))
    langs = {}
    for name, entry in index["objects"].items():
        if not (name.startswith("minecraft/lang/") or name.startswith("lang/")) or not name.endswith(".lang"):
            continue
        code = name.rsplit("/", 1)[1][:-5]
        digest = entry["hash"]
        obj = assets / "objects" / digest[:2] / digest
        if obj.is_file():
            langs[code.lower()] = parse_lang(obj.read_text(encoding="utf-8", errors="replace"))
    return langs


def merge_file(path: Path, keys: list, values: dict) -> int:
    raw = path.read_bytes()
    text = raw.decode("utf-8", errors="strict")
    have = parse_lang(text)
    missing = [k for k in keys if k not in have and values.get(k)]
    if not missing:
        return 0
    newline = "\r\n" if "\r\n" in text else "\n"
    body = text
    if body and not body.endswith(("\n", "\r")):
        body += newline
    if HEADER not in body:
        body += HEADER + newline
    body += newline.join(f"{k}={values[k]}" for k in missing) + newline
    path.write_bytes(body.encode("utf-8"))
    return len(missing)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--src164", required=True, type=Path)
    ap.add_argument("--assets", required=True, type=Path)
    ap.add_argument("--index", default="1.7.10")
    ap.add_argument("dirs", nargs="+", type=Path)
    args = ap.parse_args()

    en164_text = (args.src164 / "assets/minecraft/lang/en_US.lang").read_text(encoding="utf-8")
    en164 = parse_lang(en164_text)
    keys = list(en164.keys())  # 1.6.4 order, so the appended block reads like the original
    mojang = load_mojang_langs(args.assets, args.index)
    mojang["en_us"] = en164
    print(f"1.6.4 keys: {len(keys)}, Mojang languages: {len(mojang)}")

    total = 0
    for folder in args.dirs:
        for path in sorted(folder.glob("*.lang")):
            code = path.stem.lower()
            values = mojang.get(code)
            if values is None:
                print(f"  {path.name}: no Mojang file, left as is (en_US fallback)")
                continue
            # Only keys 1.6.4 has; a language without a key falls back to en_US in game.
            added = merge_file(path, keys, {k: values[k] for k in keys if k in values})
            total += added
            print(f"  {path}: +{added}")
    print(f"added {total} lines")
    return 0


if __name__ == "__main__":
    sys.exit(main())
