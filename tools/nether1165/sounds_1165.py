#!/usr/bin/env python3
"""Mojang 1.16.5 sounds for the NewFeatures Nether content (buzon 166).

Downloads only the sounds the ported 1.16.5 blocks, items and mobs use from
Mojang's public asset server (asset index 1.16 of the 1.16.5 version json),
checks every SHA-1 against the index, and lays them out like the 1.16.5
assets (newsound/<path>):

  data/resources/newsound/...                       OGG (desktop + Xbox ISO)
  bin/ps2/usb/MCBETA/data/resources/newsound/...    ADP (PS2: mono 22050 Hz,
                                                    adpenc, as scripts/ogg to adp)
  records/pigstep -> streaming/pigstep.ogg / .pcm   (PS2 records are raw
                                                    s16le stereo 22050, as
                                                    scripts/ogg to pcm)

Then regenerates the PS2 resources.manifest.

  python tools/nether1165/sounds_1165.py
"""
import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOP = os.path.dirname(ROOT)
V1165 = os.path.join(TOP, "mcp-diff", "v1165")
CACHE = os.path.join(V1165, "sounds")
FFMPEG = os.environ.get("FFMPEG", os.path.join(TOP, "xbox-tools", "ffmpeg", "ffmpeg.exe"))
ADPENC = os.environ.get("ADPENC", os.path.join(TOP, "OptiCraftHeritageEdition", "psdevwindows", "ps2sdk", "bin", "adpenc.exe"))
CMAKE = os.environ.get("CMAKE", os.path.join("C:" + os.sep, "Program Files", "Microsoft Visual Studio", "2022",
                                             "Community", "Common7", "IDE", "CommonExtensions", "Microsoft",
                                             "CMake", "CMake", "bin", "cmake.exe"))
OGG_OUT = os.path.join(ROOT, "data", "resources")
PS2_OUT = os.path.join(ROOT, "bin", "ps2", "usb", "MCBETA", "data", "resources")

WANTED = re.compile(r"minecraft/sounds/(block/(lantern|chain|lodestone|bell|soul_sand)/|item/crossbow/|"
                    r"records/pigstep|mob/piglin/|mob/piglin_brute/|mob/hoglin/|enchant/soulspeed/)")


def index():
    version = json.load(open(os.path.join(V1165, "1.16.5.json")))
    path = os.path.join(V1165, "index-1.16.json")
    if not os.path.exists(path):
        urllib.request.urlretrieve(version["assetIndex"]["url"], path)
    data = open(path, "rb").read()
    if hashlib.sha1(data).hexdigest() != version["assetIndex"]["sha1"]:
        raise SystemExit("asset index sha1 mismatch")
    return json.loads(data)["objects"]


def fetch(objects, key):
    h = objects[key]["hash"]
    if key == "minecraft/sounds.json":
        out = os.path.join(CACHE, "sounds.json")
    else:
        out = os.path.join(CACHE, key[len("minecraft/sounds/"):])
    if not (os.path.exists(out) and hashlib.sha1(open(out, "rb").read()).hexdigest() == h):
        data = urllib.request.urlopen("https://resources.download.minecraft.net/%s/%s" % (h[:2], h)).read()
        if hashlib.sha1(data).hexdigest() != h:
            raise SystemExit("sha1 mismatch: " + key)
        os.makedirs(os.path.dirname(out), exist_ok=True)
        open(out, "wb").write(data)
    return out


def main():
    objects = index()
    fetch(objects, "minecraft/sounds.json")
    keys = sorted(k for k in objects if WANTED.match(k))
    for key in keys:
        src = fetch(objects, key)
        rel = key[len("minecraft/sounds/"):]
        if rel.startswith("records/"):
            name = os.path.basename(rel)[:-4]
            ogg = os.path.join(OGG_OUT, "streaming", name + ".ogg")
            ps2 = os.path.join(PS2_OUT, "streaming", name + ".pcm")
        else:
            ogg = os.path.join(OGG_OUT, "newsound", rel)
            ps2 = os.path.join(PS2_OUT, "newsound", rel[:-4] + ".adp")
        os.makedirs(os.path.dirname(ogg), exist_ok=True)
        open(ogg, "wb").write(open(src, "rb").read())
        os.makedirs(os.path.dirname(ps2), exist_ok=True)
        if rel.startswith("records/"):
            subprocess.check_call([FFMPEG, "-loglevel", "error", "-y", "-i", src, "-ac", "2", "-ar", "22050",
                                   "-c:a", "pcm_s16le", "-f", "s16le", ps2])
        else:
            wav = ps2[:-4] + ".wav"
            subprocess.check_call([FFMPEG, "-loglevel", "error", "-y", "-i", src,
                                   "-ac", "1", "-ar", "22050", "-c:a", "pcm_s16le", wav])
            subprocess.check_call([ADPENC, wav, ps2], stdout=subprocess.DEVNULL)
            os.remove(wav)
    subprocess.check_call([CMAKE, "-DROOT=" + PS2_OUT,
                           "-DOUTPUT=" + os.path.join(os.path.dirname(PS2_OUT), "resources.manifest"),
                           "-P", os.path.join(ROOT, "cmake", "ps2_resource_manifest.cmake")])
    print("sounds:", len(keys))


if __name__ == "__main__":
    sys.exit(main())
