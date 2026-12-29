"""Reference builder: makes a .pak from a recipe and a cache of official files, the way the console will.

  python -I armar.py <recipe> <cache> <our files> <pcm_sfx.exe> <out .pak>

It knows nothing but the recipe: no jar directory, no asset index, no names. From a jar it only reads the bytes inside the
R ranges, so it also proves that the ranges are enough. Every piece, object and finished entry is checked by SHA-1."""
import functools
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from PIL import Image  # noqa: E402

import comun as c  # noqa: E402


def check(data, digest, what):
    if c.sha1(data) != digest:
        raise SystemExit("wrong SHA-1: " + what)
    return data


def main():
    recipe, cache, ours, exe, out = sys.argv[1:6]
    head, S, R, P, O, N, entries = c.read_recipe(recipe)

    def load(ref):
        i = int(ref[1:])
        if ref[0] == "P":
            jar, offset, csize, size, method, digest = P[i]
            if not any(r[0] == jar and r[1] <= offset and offset + csize <= r[1] + r[2] for r in R):
                raise SystemExit("piece outside the ranges: " + ref)
            with open(os.path.join(cache, S[jar][1]), "rb") as f:
                f.seek(offset)
                data = c.inflate(f.read(csize), method)
        elif ref[0] == "O":
            size, digest = O[i]
            data = open(os.path.join(cache, digest), "rb").read()
        else:
            size, digest, name = N[i]
            data = open(os.path.join(ours, name), "rb").read()
        assert len(data) == size, ref
        return check(data, digest, ref)

    picture = functools.lru_cache(1)(lambda ref: c.rgba(load(ref)))  # One at a time, as the console will.
    text = functools.lru_cache(8)(lambda ref: c.split_lines(load(ref)))
    pak = c.PakWriter(out + ".part", int(head[8]), int(head[9]))
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(out))) as tmp:
        a, b = os.path.join(tmp, "a.ogg"), os.path.join(tmp, "b.pcm")
        for kind, name, args, ops in entries:
            if kind == "C":
                data = load(args[0])
            elif kind == "A":
                open(a, "wb").write(load(args[0]))
                subprocess.run([exe, a, b], check=True)
                data = check(open(b, "rb").read(), args[2], name)
            elif kind == "H":
                sheet = Image.new("RGBA", args[:2])
                for op in ops:
                    c.blit(sheet, picture(op[0]), *op[1:])
                if c.pixels_sha1(sheet) != args[2]:
                    raise SystemExit("wrong pixels: " + name)
                data = c.png(sheet)
            else:
                data = check(c.build_text(ops, text, args[0]), args[1], name)
            pak.add(name, data)
    pak.close()
    os.replace(out + ".part", out)
    print("%s: %d entries, %.2f MB" % (os.path.basename(out), pak.count, os.path.getsize(out) / 1048576))


if __name__ == "__main__":
    main()
