#!/usr/bin/env python3
"""Builds the 1.2.5 base data folder (data/) from files each person already owns.

  python -I scripts/build_base_data.py --jar <1.2.5 minecraft.jar> --assets <launcher assets folder> --out data

* assets/     every non-class file of the official 1.2.5 jar, unchanged.
* resources/  the sounds and music of the launcher's assets folder, by the names in indexes/pre-1.6.json. The records are
              not in that index, so they come from indexes/1.7.10.json. Every file is checked against its SHA-1.
* then resources/base_extras/ (art of this project) on top.

Nothing is downloaded and nothing of Mojang's is stored in the repository. The output folder must not exist: an
existing data/ may hold files that cannot be made again.
"""

import argparse
import hashlib
import json
import shutil
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXTRAS = ROOT / "resources" / "base_extras"

# The 1.2.5 client, as Mojang's version json publishes it.
JAR_SHA1 = "4a2fac7504182a97dcbcd7560c6392d7c8139928"

# sound3/ is the 1.5 set: build_textures_152.py adds it to the 1.5.2 data.
SOUND_FOLDERS = ("sound/", "newsound/", "music/", "newmusic/", "streaming/", "pe/")
# In the index but not in the data our builds were tested with; kept out so the result is the same.
SOUNDS_LEFT_OUT = ("newsound/mob/cat/", "newsound/mob/irongolem/", "newsound/mob/zombie/metal", "newsound/mob/zombie/wood")
RECORDS = "minecraft/sounds/records/"

# What the maintainers' data has and this cannot give, with what the game does without it.
NOT_INCLUDED = (
    "Legacy Console Edition art (skins, panoramas, Xbox button icons, crafting icons, tutorial world, menu sounds)",
    "OptiFine's ctm.png (connected textures)",
    "1.16.5 Nether sounds: python -I tools/nether1165/sounds_1165.py",
)


def load_index(assets: Path, name: str) -> dict:
    path = assets / "indexes" / name
    if not path.is_file():
        raise SystemExit(f"error: {path} not found. Start 1.5.2 and 1.7.10 once in the launcher.")
    return json.loads(path.read_text(encoding="utf-8"))["objects"]


def read_object(assets: Path, sha1: str, name: str) -> bytes:
    path = assets / "objects" / sha1[:2] / sha1
    if not path.is_file():
        raise SystemExit(f"error: {name} is missing from the launcher ({path})")
    data = path.read_bytes()
    if hashlib.sha1(data).hexdigest() != sha1:
        raise SystemExit(f"error: {name} is damaged in the launcher ({path})")
    return data


def write(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--jar", type=Path, required=True, help="official 1.2.5 minecraft.jar")
    parser.add_argument("--assets", type=Path, required=True, help="launcher assets folder (indexes/ and objects/)")
    parser.add_argument("--out", type=Path, default=ROOT / "data")
    args = parser.parse_args()

    if args.out.exists():
        raise SystemExit(f"error: {args.out} already exists. Move it away first; it is never overwritten.")
    jar_sha1 = hashlib.sha1(args.jar.read_bytes()).hexdigest()
    if jar_sha1 != JAR_SHA1:
        raise SystemExit(f"error: {args.jar} is not the official 1.2.5 client (SHA-1 {jar_sha1}, expected {JAR_SHA1})")

    old = load_index(args.assets, "pre-1.6.json")
    new = load_index(args.assets, "1.7.10.json")
    sounds = {name: entry["hash"] for name, entry in old.items()
              if name.startswith(SOUND_FOLDERS) and not name.startswith(SOUNDS_LEFT_OUT)
              and not name.endswith(".mus")}  # old scrambled records; the game plays the .ogg ones
    for name, entry in new.items():
        if name.startswith(RECORDS):
            sounds.setdefault("streaming/" + name[len(RECORDS):], entry["hash"])

    # Everything is read and checked before the first write, so an error does not leave half a folder.
    files = {"resources/" + name: read_object(args.assets, sha1, name) for name, sha1 in sounds.items()}
    textures = 0
    with zipfile.ZipFile(args.jar) as jar:
        for name in jar.namelist():
            if name.endswith(("/", ".class")) or name.startswith("META-INF/"):
                continue
            files["assets/" + name] = jar.read(name)
            textures += 1
    for name, data in files.items():
        write(args.out / name, data)

    extras = [path for path in EXTRAS.rglob("*") if path.is_file() and path.name != "README.md"]
    for path in extras:
        dest = args.out / path.relative_to(EXTRAS)
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, dest)

    print(f"{args.out}: {textures} files from the jar, {len(sounds)} sounds, {len(extras)} of this project")
    print("Not included (the game starts without them or draws a simpler version):")
    for line in NOT_INCLUDED:
        print("  - " + line)
    return 0


if __name__ == "__main__":
    sys.exit(main())
