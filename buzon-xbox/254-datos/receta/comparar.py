"""Compares a made .pak with the reference one, entry by entry.

  python -I comparar.py <made .pak> <reference .pak> <sin-origen.txt> <version>
Pictures must have the same pixels; everything else, the same bytes. What the made one lacks must be exactly the list of
files without an official origin."""
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import comun as c  # noqa: E402


def lookup(path, name):
    """Finds a name as the game does (PakArchive): bisects the hash, then reads the name."""
    import struct
    with open(path, "rb") as f:
        _, _, count, table, names, _, _, _ = struct.unpack(">4sIIIIIII", f.read(32))
        low, high, want = 0, count, c.fnv1a32(name)
        while low < high:
            mid = (low + high) // 2
            f.seek(table + mid * 16)
            if struct.unpack(">I", f.read(4))[0] < want:
                low = mid + 1
            else:
                high = mid
        while low < count:
            f.seek(table + low * 16)
            value, at, _, size = struct.unpack(">IIII", f.read(16))
            if value != want:
                return None
            f.seek(names + at)
            if f.read(len(name.encode()) + 1) == name.encode() + b"\0":
                return size
            low += 1
    return None


def main():
    made_path, ref_path, listed, version = sys.argv[1:5]
    made, ref = c.read_pak(made_path), c.read_pak(ref_path)
    without = {line.split("\t")[2].rstrip("\n") for line in open(listed, encoding="utf-8")
               if version in line.split("\t")[1].split(",")}
    count, bad = collections.Counter(), []
    for name, data in ref.items():
        if name not in made:
            count["missing"] += 1
            if name not in without:
                bad.append("missing and not listed: " + name)
            continue
        kind = ("png" if name.endswith(".png") else "text" if name.endswith((".lang", ".txt")) else
                "pcm" if data[:4] == b"MCPC" else "other")
        if made[name] == data:
            count[kind + " same bytes"] += 1
        elif kind == "png" and c.pixels_sha1(c.rgba(made[name])) == c.pixels_sha1(c.rgba(data)):
            count["png same pixels"] += 1
        else:
            bad.append("DIFFERENT: " + name)
        if lookup(made_path, name) != len(made[name]):
            bad.append("the game would not find: " + name)
    bad += ["not in the reference: " + n for n in made if n not in ref]
    bad += ["listed without origin but made: " + n for n in without if n in made]
    print(version, len(ref), "reference entries,", dict(count), "| problems:", len(bad))
    print("\n".join(bad[:20]), end="\n" if bad else "")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
