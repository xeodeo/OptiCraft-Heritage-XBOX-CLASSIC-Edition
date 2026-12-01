"""Extract raw-deflate members from a Wise installer without running it.

Wise 32-bit installers append a payload made of consecutive raw deflate
streams, each followed by a little-endian CRC32 of the inflated data.
Names live in the install script (one of the members), so files are dumped
as NNNN.<ext> guessed from magic bytes; a listing goes to _index.txt.
"""
import os, struct, sys, zlib

MAGIC = [
    (b"\x7fELF", "elf"), (b"PK\x03\x04", "zip"), (b"\x1f\x8b", "gz"), (b"MZ", "exe"),
    (b"%PDF", "pdf"), (b"\xd0\xcf\x11\xe0", "ole"), (b"MSCF", "cab"), (b"!<arch>", "a"),
]


def guess(data):
    for m, ext in MAGIC:
        if data.startswith(m):
            return ext
    if len(data) > 262 and data[257:262] == b"ustar":
        return "tar"
    return "bin"


def try_inflate(mv, off):
    # Feed 64 KB at a time so garbage offsets fail after a few bytes, and use a
    # memoryview so no slice copies the 260 MB payload.
    d = zlib.decompressobj(-15)
    parts = []
    pos = off
    end = len(mv)
    try:
        while pos < end and not d.eof:
            chunk = mv[pos:min(pos + 65536, end)]
            parts.append(d.decompress(chunk))
            pos += len(chunk)
            if not parts[-1] and pos - off > 65536 and not d.eof and sum(map(len, parts)) == 0:
                return None, 0
    except zlib.error:
        return None, 0
    if not d.eof:
        return None, 0
    used = (pos - off) - len(d.unused_data)
    return b"".join(parts), used


def main(src, dst, start_scan):
    buf = memoryview(open(src, "rb").read())
    os.makedirs(dst, exist_ok=True)
    idx = open(os.path.join(dst, "_index.txt"), "w", encoding="utf-8")
    off = start_scan
    count = 0
    first_found = False
    while off < len(buf) - 8:
        out, used = try_inflate(buf, off)
        ok = out is not None and used > 0
        if ok:
            crc = struct.unpack_from("<I", buf, off + used)[0] if off + used + 4 <= len(buf) else None
            ok = crc == (zlib.crc32(out) & 0xffffffff)
        if not ok:
            if first_found:
                idx.write("cadena rota en %d; buscando siguiente\n" % off)
                first_found = False
            off += 1
            continue
        first_found = True
        ext = guess(out)
        name = "%05d.%s" % (count, ext)
        with open(os.path.join(dst, name), "wb") as f:
            f.write(out)
        idx.write("%s off=%d comp=%d size=%d\n" % (name, off, used, len(out)))
        count += 1
        off += used + 4
    idx.close()
    print("extraidos", count)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 14848)
