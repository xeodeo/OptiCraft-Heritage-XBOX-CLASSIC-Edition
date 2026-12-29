"""Shared pieces of the pak recipe: the .pak reader/writer, the recipe reader and the picture operations.

The recipe is plain text, one record per line, fields split by one space, and the name (which may hold spaces) always
last. Why text and not JSON or a binary table: the Xbox can read it with one 512-byte line buffer, nothing has to be
held in memory except the source tables, and a person can check by eye that it carries no Mojang content.

  OCR 1 <version> <sources> <ranges> <pieces> <objects> <ours> <entries> <name bytes> <longest entry>
  S <id> <size> <sha1> <url>                        a jar (read with HTTP Range)
  R <source> <offset> <length>                      the ranges to ask for: they hold every piece below
  P <id> <source> <offset> <csize> <size> <method> <sha1>   one file inside a jar: where its bytes are, already located,
                                                    so nobody has to download or parse the zip directory
  O <id> <size> <sha1>                              https://resources.download.minecraft.net/<2 hex>/<sha1>
  N <id> <size> <sha1> <name>                       a file of this project, published with the release
Entries, in the order they should be made (all that use the same source together):
  C <ref> <name>                                    COPIA: the file as it is
  A <ref> <size> <sha1> <name>                      SONIDO: ogg -> MCPC, same bytes as tools/pcm_sfx
  H <w> <h> <ops> <sha1 of pixels> <name>           HOJA: transparent w x h RGBA sheet + <ops> B lines
  B <ref> <sx> <sy> <w> <h> <dx> <dy> <mode>
     mode  =            replace     o  alpha over     x<n>  replace, scaled up n times (nearest)
           t<rrggbb>[x<n>]  grey * colour (sign boards)   c<rrggbb>  only the red cloth (beds)
  T <ops> <end> <size> <sha1> <name>                IDIOMA: a text put together from official lines; every line ends in
                                                    \\n (end 1) or \\r\\n (end 2: the merge ran on Windows)
  L <ref> <first line> <count>                      whole lines of a file (0-based)
  S <ref> <line>                                    one line without the spaces around its key and its value
  K <ref> <line>                                    "key=" of that line
  V <ref> <line>                                    what follows "=" in that line, plus the line end
  X <text>                                          one line written by this project
ref = P<id>, O<id> or N<id>.
"""
import hashlib
import io
import struct
import zlib

from PIL import Image

OBJECTS_URL = "https://resources.download.minecraft.net/"
ALIGN = 64


def sha1(data):
    return hashlib.sha1(data).hexdigest()


def read_pak(path):
    """name -> bytes, in the order of the data (which is the table order in our paks)."""
    out = {}
    with open(path, "rb") as f:
        magic, _, count, table, names_at, names_len, _, _ = struct.unpack(">4sIIIIIII", f.read(32))
        assert magic == b"MCPK", path
        f.seek(table)
        rows = [struct.unpack(">IIII", f.read(16)) for _ in range(count)]
        f.seek(names_at)
        names = f.read(names_len)
        for _, name_at, offset, size in rows:
            f.seek(offset)
            out[names[name_at:names.index(b"\0", name_at)].decode()] = f.read(size)
    return out


def fnv1a32(text):
    value = 0x811C9DC5
    for byte in text.lower().encode("utf-8"):
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


class PakWriter:
    """Writes the data first, in any order, and the table last.

    Why: the size of a re-encoded PNG is not known until it is made, so the table cannot go first; but its size and the
    names are known from the recipe, so the room is left at the start and one seek at the end fills it. The game sorts
    nothing: it bisects the hash in the table, and each row carries its own offset."""

    def __init__(self, path, count, name_bytes):
        self.f = open(path, "wb")
        self.count, self.name_bytes = count, name_bytes
        self.rows = []
        self.pos = (32 + count * 16 + name_bytes + ALIGN - 1) // ALIGN * ALIGN
        self.f.write(b"\0" * self.pos)

    def add(self, name, data):
        self.rows.append((fnv1a32(name), name, self.pos, len(data)))
        self.f.write(data)
        pad = -len(data) % ALIGN
        self.f.write(b"\0" * pad)
        self.pos += len(data) + pad

    def close(self):
        assert len(self.rows) == self.count, (len(self.rows), self.count)
        names, table = bytearray(), bytearray()
        for value, name, offset, size in sorted(self.rows):
            table += struct.pack(">IIII", value, len(names), offset, size)
            names += name.encode("utf-8") + b"\0"
        assert len(names) == self.name_bytes
        self.f.seek(0)
        self.f.write(struct.pack(">4sIIIIIII", b"MCPK", 1, self.count, 32, 32 + len(table), len(names), ALIGN, 0))
        self.f.write(table)
        self.f.write(names)
        self.f.close()


def rgba(data):
    return Image.open(io.BytesIO(data)).convert("RGBA")


def pixels_sha1(image):
    return sha1(struct.pack(">II", *image.size) + image.tobytes())


def png(image):
    out = io.BytesIO()
    image.save(out, "PNG")
    return out.getvalue()


def tint_grey(image, color):
    """tint() of make_newfeatures_pak.py, integer only."""
    px = bytearray(image.tobytes())
    for i in range(0, len(px), 4):
        if px[i + 3]:
            grey = (px[i] * 299 + px[i + 1] * 587 + px[i + 2] * 114) // 1000
            px[i:i + 3] = bytes(grey * c // 255 for c in color)
    return Image.frombytes("RGBA", image.size, bytes(px))


def tint_cloth(image, color):
    """tint_bed() of make_newfeatures_pak.py with r > g * 1.5 written as 2r > 3g, so it needs no floats."""
    px = bytearray(image.tobytes())
    for i in range(0, len(px), 4):
        r, g, b, a = px[i:i + 4]
        if a and 2 * r > 3 * g and 2 * r > 3 * b and abs(g - b) <= 24:
            px[i:i + 3] = bytes(min(255, r * c // 183) for c in color)
    return Image.frombytes("RGBA", image.size, bytes(px))


def blit(sheet, source, sx, sy, w, h, dx, dy, mode):
    part = source.crop((sx, sy, sx + w, sy + h))
    if mode[0] in "tc":
        color = tuple(bytes.fromhex(mode[1:7]))
        part = (tint_grey if mode[0] == "t" else tint_cloth)(part, color)
        mode = mode[7:] or "="
    if mode[0] == "x":
        n = int(mode[1:])
        part = part.resize((w * n, h * n), Image.NEAREST)
        mode = "="
    if mode == "=":
        sheet.paste(part, (dx, dy))
    elif mode == "o":
        sheet.alpha_composite(part, (dx, dy))
    else:
        raise ValueError(mode)


def split_lines(data):
    """Lines without their ending. Only \\n and \\r\\n count, unlike str.splitlines."""
    lines = data.split(b"\n")
    if lines and not lines[-1]:
        lines.pop()
    return [line[:-1] if line.endswith(b"\r") else line for line in lines]


def build_text(ops, load, end):
    end = b"\r\n" if end == 2 else b"\n"
    out = []
    for op in ops:
        if op[0] == "X":
            out.append(op[1].encode("utf-8") + end)
            continue
        lines = load(op[1])
        if op[0] == "L":
            for line in lines[op[2]:op[2] + op[3]]:
                out.append(line + end)
        elif op[0] == "S":
            key, value = lines[op[2]].split(b"=", 1)
            out.append(key.strip() + b"=" + value.strip() + end)
        elif op[0] == "K":
            out.append(lines[op[2]].split(b"=", 1)[0] + b"=")
        elif op[0] == "V":
            out.append(lines[op[2]].split(b"=", 1)[1] + end)
        else:
            raise ValueError(op)
    return b"".join(out)


def inflate(raw, method):
    return raw if method == 0 else zlib.decompress(raw, -15)


def read_recipe(path):
    """(header fields, sources, ranges, pieces, objects, ours, generator of entries). Entries are read one at a time."""
    f = open(path, encoding="utf-8", newline="\n")
    head = f.readline().split()
    assert head[:2] == ["OCR", "1"], path
    n_s, n_r, n_p, n_o, n_n, n_e = map(int, head[3:9])
    S, R, P, O, N = [], [], [], [], []
    for _ in range(n_s):
        _, _, size, digest, url = f.readline().split()
        S.append((int(size), digest, url))
    for _ in range(n_r):
        R.append(tuple(map(int, f.readline().split()[1:])))
    for _ in range(n_p):
        _, _, s, off, csize, size, method, digest = f.readline().split()
        P.append((int(s), int(off), int(csize), int(size), int(method), digest))
    for _ in range(n_o):
        _, _, size, digest = f.readline().split()
        O.append((int(size), digest))
    for _ in range(n_n):
        _, _, size, digest, name = f.readline().rstrip("\n").split(" ", 4)
        N.append((int(size), digest, name))

    def entries():
        for _ in range(n_e):
            line = f.readline().rstrip("\n")
            kind = line[0]
            if kind == "C":
                _, ref, name = line.split(" ", 2)
                yield kind, name, (ref,), None
            elif kind == "A":
                _, ref, size, digest, name = line.split(" ", 4)
                yield kind, name, (ref, int(size), digest), None
            elif kind == "H":
                _, w, h, ops, digest, name = line.split(" ", 5)
                rows = []
                for _ in range(int(ops)):
                    b = f.readline().split()
                    rows.append((b[1], *map(int, b[2:8]), b[8]))
                yield kind, name, (int(w), int(h), digest), rows
            elif kind == "T":
                _, ops, end, size, digest, name = line.split(" ", 5)
                rows = []
                for _ in range(int(ops)):
                    text = f.readline().rstrip("\n")
                    if text[0] == "X":
                        rows.append(("X", text[2:]))
                    else:
                        b = text.split()
                        rows.append((b[0], b[1], *map(int, b[2:])))
                yield kind, name, (int(end), digest, int(size)), rows
            else:
                raise ValueError(line)
        assert not f.readline(), "extra lines"

    return head, S, R, P, O, N, entries()
