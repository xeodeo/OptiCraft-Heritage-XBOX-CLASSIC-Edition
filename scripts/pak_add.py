#!/usr/bin/env python3
"""Copies an assets.pak adding (or replacing) a few files, leaving every other byte as it was.

Why: a full rebuild of a pak also re-encodes its sounds and depends on the whole data folder;
adding the End portal sounds (28-12) must not change anything else in a pak already tested.

  python -I scripts/pak_add.py <old.pak> <new.pak> <key>=<file> [<key>=<file> ...]
"""
import importlib.util
import os
import struct
import sys

spec = importlib.util.spec_from_file_location("make_pak", os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_pak.py"))
mp = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mp)


def read_table(f):
    f.seek(0)
    magic, version, count, table, names, names_len, _, _ = struct.unpack(">4sIIIIIII", f.read(mp.HEADER_BYTES))
    if magic != mp.MAGIC or version != mp.VERSION:
        raise SystemExit("not an assets.pak")
    f.seek(table)
    rows = [struct.unpack(">IIII", f.read(mp.ENTRY_BYTES)) for _ in range(count)]
    f.seek(names)
    blob = f.read(names_len)
    return {blob[n:blob.index(b"\0", n)].decode("utf-8"): (off, size) for _, n, off, size in rows}


def main():
    old, new = sys.argv[1:3]
    extra = {}
    for arg in sys.argv[3:]:
        key, path = arg.split("=", 1)
        extra[key] = open(path, "rb").read()
    with open(old, "rb") as src, open(new, "wb") as out:
        table = read_table(src)
        lowered = {k.lower() for k in extra}
        entries = [(k, v, None) for k, v in table.items() if k.lower() not in lowered]
        entries += [(k, (0, len(d)), d) for k, d in extra.items()]
        names, records = bytearray(), []
        for key, (offset, size), data in entries:
            records.append([mp.fnv1a32(key.lower()), len(names), 0, size, key, offset, data])
            names += key.encode("utf-8") + b"\0"
        records.sort(key=lambda r: (r[0], r[4]))
        names_offset = mp.HEADER_BYTES + len(records) * mp.ENTRY_BYTES
        cursor = data_offset = mp.align(names_offset + len(names), mp.DATA_ALIGN)
        for r in records:
            r[2] = cursor
            cursor = mp.align(cursor + r[3], mp.DATA_ALIGN)
        out.write(struct.pack(">4sIIIIIII", mp.MAGIC, mp.VERSION, len(records), mp.HEADER_BYTES, names_offset,
                              len(names), mp.DATA_ALIGN, 0))
        for r in records:
            out.write(struct.pack(">IIII", *r[:4]))
        out.write(names)
        for r in records:
            out.write(b"\0" * (r[2] - out.tell()))
            if r[6] is None:
                src.seek(r[5])
                out.write(src.read(r[3]))
            else:
                out.write(r[6])
        out.write(b"\0" * (cursor - out.tell()))
    with open(old, "rb") as a, open(new, "rb") as b:  # every entry read back
        ta, tb = read_table(a), read_table(b)
        for key, (offset, size) in tb.items():
            b.seek(offset)
            got = b.read(size)
            if key in extra:
                want = extra[key]
            else:
                a.seek(ta[key][0])
                want = a.read(ta[key][1])
            if got != want:
                raise SystemExit("bad entry " + key)
        gone = {k.lower() for k in ta} - {k.lower() for k in tb}
        if gone:
            raise SystemExit("lost entries %s" % gone)
    print("%s: %d -> %d entries, %d bytes, checked" % (new, len(ta), len(tb), os.path.getsize(new)))


if __name__ == "__main__":
    main()
