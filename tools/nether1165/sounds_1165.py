#!/usr/bin/env python3
"""Mojang 1.16.5 sounds for the NewFeatures Nether content (buzon 166).

Downloads from Mojang's public asset server (asset index 1.16 of the 1.16.5
version json, every SHA-1 checked) the sounds the ported 1.16.5 blocks,
items and mobs use, and lays them out under their 1.16.5 path in a folder of
their own, sound1165/, so they never join a 1.5.2 sound pool (1.5.2 pools
group files by name with the trailing digits stripped; 1.16.5 events pick an
exact file with its own weight, volume and pitch):

  data/resources/sound1165/...                      OGG (desktop + Xbox ISO)
  bin/ps2/usb/MCBETA/data/resources/sound1165/...   ADP (PS2: mono 22050 Hz,
                                                    adpenc, as scripts/ogg to adp)
  records/pigstep -> streaming/pigstep.ogg / .pcm   (PS2 records are raw
                                                    s16le stereo 22050, as
                                                    scripts/ogg to pcm)

Files an event takes from an older folder (dig/stone1, step/stone1,
random/bowhit1...) are fetched from the 1.16.5 index too: the port's own
newsound/step/stone1 is not the same file as 1.16.5's step/stone1.

It also writes src/net/minecraft/src/SoundEvents1165Data.h: the events in
EVENTS below, from sounds.json, with every entry's file, volume, pitch,
weight, attenuation_distance and stream flag (SoundEventRegistrationSerializer
defaults: 1, 1, 1, 16, false). Then regenerates the PS2 resources.manifest.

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
HEADER = os.path.join(ROOT, "src", "net", "minecraft", "src", "SoundEvents1165Data.h")
FOLDER = "sound1165"

# Whole folders kept for content still to come (bell, piglin/brute/hoglin).
WANTED = re.compile(r"minecraft/sounds/(block/(lantern|chain|lodestone|bell|soul_sand|soul_soil)/|item/crossbow/|item/shield/|"
                    r"records/pigstep|mob/piglin/|mob/piglin_brute/|mob/hoglin/|mob/zoglin/|mob/strider/|enchant/soulspeed/)")

# 1.16.5 SoundEvents the port plays. Add here, rerun, rebuild.
EVENTS = [
    # SoundType.LANTERN / CHAIN / LODESTONE / SOUL_SOIL
    "block.lantern.break", "block.lantern.step", "block.lantern.place", "block.lantern.hit", "block.lantern.fall",
    "block.chain.break", "block.chain.step", "block.chain.place", "block.chain.hit", "block.chain.fall",
    "block.lodestone.break", "block.lodestone.step", "block.lodestone.place", "block.lodestone.hit",
    "block.lodestone.fall",
    "block.soul_soil.break", "block.soul_soil.step", "block.soul_soil.place", "block.soul_soil.hit",
    "block.soul_soil.fall",
    # LivingEntity soul speed
    "particle.soul_escape",
    # CrossbowItem
    "item.crossbow.quick_charge_1", "item.crossbow.quick_charge_2", "item.crossbow.quick_charge_3",
    "item.crossbow.loading_start", "item.crossbow.loading_middle", "item.crossbow.loading_end",
    "item.crossbow.shoot", "item.crossbow.hit",
    # Hoglin / Zoglin / Piglin / PiglinBrute (+ their AI) (buzon 166 step 3)
    "entity.hoglin.ambient", "entity.hoglin.angry", "entity.hoglin.attack", "entity.hoglin.converted_to_zombified",
    "entity.hoglin.death", "entity.hoglin.hurt", "entity.hoglin.retreat", "entity.hoglin.step",
    "entity.zoglin.ambient", "entity.zoglin.angry", "entity.zoglin.attack", "entity.zoglin.death",
    "entity.zoglin.hurt", "entity.zoglin.step",
    "entity.piglin.admiring_item", "entity.piglin.ambient", "entity.piglin.angry", "entity.piglin.celebrate",
    "entity.piglin.converted_to_zombified", "entity.piglin.death", "entity.piglin.hurt", "entity.piglin.jealous",
    "entity.piglin.retreat", "entity.piglin.step",
    "entity.piglin_brute.ambient", "entity.piglin_brute.angry", "entity.piglin_brute.converted_to_zombified",
    "entity.piglin_brute.death", "entity.piglin_brute.hurt", "entity.piglin_brute.step",
    # ShieldItem (agy 174): Player.blockUsingShield / hurtCurrentlyUsedShield.
    "item.shield.block", "item.shield.break",
    # Strider (agy 178): StriderEntity sounds from Mojang 1.16.5 sounds.json.
    "entity.strider.ambient", "entity.strider.death", "entity.strider.eat",
    "entity.strider.happy", "entity.strider.hurt", "entity.strider.retreat",
    "entity.strider.saddle", "entity.strider.step", "entity.strider.step_lava",
]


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


def entries(sounds, name):
    """Event entries as SoundEventRegistrationSerializer reads them. An entry of
    type "event" counts with the referenced event's total weight and plays that
    event's own pick (WeighedSoundEvents.getWeight/getSound), which is the same
    distribution as listing the referenced entries in its place."""
    out = []
    for s in sounds[name]["sounds"]:
        if isinstance(s, str):
            s = {"name": s}
        if s.get("type", "file") == "event":
            out.extend(entries(sounds, s["name"].replace("minecraft:", "")))
            continue
        out.append((s["name"].replace("minecraft:", ""), float(s.get("volume", 1.0)), float(s.get("pitch", 1.0)),
                    int(s.get("weight", 1)), int(s.get("attenuation_distance", 16)), bool(s.get("stream", False))))
    return out


def write_header(sounds):
    lines = ["#pragma once", "",
             "// Generated by tools/nether1165/sounds_1165.py from Mojang 1.16.5 sounds.json. Do not edit.",
             "// Events sorted by name (SoundEvents1165::find bisects them).", "",
             "#include \"SoundEvents1165.h\"", "", "namespace SoundEvents1165", "{",
             "static const Entry kEntries[] = {"]
    events = []
    n = 0
    for name in sorted(EVENTS):
        es = entries(sounds, name)
        events.append((name, n, len(es)))
        for f, vol, pitch, weight, att, stream in es:
            lines.append("    {\"%s\", %rf, %rf, %d, %d, %s}," % (f, vol, pitch, weight, att,
                                                              "true" if stream else "false"))
        n += len(es)
    lines += ["};", "", "static const Event kEvents[] = {"]
    for name, first, count in events:
        lines.append("    {\"%s\", %d, %d}," % (name, first, count))
    lines += ["};", "", "constexpr int kEventCount = %d;" % len(events), "}", ""]
    open(HEADER, "w", newline="\r\n").write("\n".join(lines))
    return {f for name in EVENTS for f, *_ in entries(sounds, name)}


def main():
    objects = index()
    sounds = json.load(open(fetch(objects, "minecraft/sounds.json")))
    referenced = write_header(sounds)
    keys = sorted({k for k in objects if WANTED.match(k)} |
                  {"minecraft/sounds/%s.ogg" % f for f in referenced})
    for key in keys:
        src = fetch(objects, key)
        rel = key[len("minecraft/sounds/"):]
        if rel.startswith("records/"):
            name = os.path.basename(rel)[:-4]
            ogg = os.path.join(OGG_OUT, "streaming", name + ".ogg")
            ps2 = os.path.join(PS2_OUT, "streaming", name + ".pcm")
        else:
            ogg = os.path.join(OGG_OUT, FOLDER, rel)
            ps2 = os.path.join(PS2_OUT, FOLDER, rel[:-4] + ".adp")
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
    print("sounds:", len(keys), "events:", len(EVENTS))


if __name__ == "__main__":
    sys.exit(main())
