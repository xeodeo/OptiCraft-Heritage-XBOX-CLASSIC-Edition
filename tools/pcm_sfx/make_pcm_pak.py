"""Builds the 1.5.2 Xbox assets.pak with sound effects stored as raw PCM.

Decoding an .ogg effect on the Xbox costs 40-80 ms on the main thread, one hitch
per new sound (10-12 Nether log). This copies the pak source to a staging folder,
turns every effect .ogg into an "MCPC" file (same name, see VorbisAssetOpen.h)
with pcm_sfx.exe (the game's own stb_vorbis and shrink, x87 float), and packs it.
Music and records stay Ogg: they are streamed in halves and never hitched.

  python -I tools/pcm_sfx/make_pcm_pak.py <pak source dir> <staging dir> <out assets.pak>
"""
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
STREAMED = {"music", "newmusic", "streaming"}  # resources/<dir> kept as .ogg


def main():
    src, stage, out = sys.argv[1:4]
    tool = os.path.join(HERE, "pcm_sfx.exe")
    if os.path.exists(stage):
        shutil.rmtree(stage)
    shutil.copytree(src, stage)
    jobs = []
    res = os.path.join(stage, "resources")
    for top in sorted(os.listdir(res)):
        if top in STREAMED:
            continue
        for root, _, files in os.walk(os.path.join(res, top)):
            jobs += [os.path.join(root, f) for f in files if f.lower().endswith(".ogg")]

    def conv(path):
        tmp = path + ".pcm"
        rc = subprocess.run([tool, path, tmp]).returncode
        if rc == 0:
            os.replace(tmp, path)
            return 1
        return 0

    with ThreadPoolExecutor(8) as ex:
        done = sum(ex.map(conv, jobs))
    print(f"PCM: {done} de {len(jobs)} efectos (el resto sigue en .ogg)")
    sys.path.insert(0, os.path.join(HERE, "..", "..", "scripts"))
    import pak_tool_gui as p
    p.pack_folder(stage, out, log_cb=lambda *a: None)
    print("pak:", out, os.path.getsize(out))


if __name__ == "__main__":
    main()
