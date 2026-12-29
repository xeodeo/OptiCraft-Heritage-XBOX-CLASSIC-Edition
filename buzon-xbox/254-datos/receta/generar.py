"""Writes one recipe per .pak from the reference paks and the official files.

  python -I generar.py <cache> <folder of the reference paks> <repo worktree> <pcm_sfx.exe> <out folder>

It does not repeat the port scripts: it looks at each entry of the finished .pak and finds which official bytes, pixels or
lines give exactly that. So a recipe is right by construction for what it covers, and what no official file can give shows
up on its own in sin-origen.txt instead of slipping in. Only the pictures that were scaled, tinted or drawn over (beds,
signs, armour, merchant, HUD icons) need to be told how they were made: rules().
Reads the paks and the worktree, never writes in them."""
import collections
import json
import os
import re
import subprocess
import sys
import tempfile
import zipfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from PIL import Image  # noqa: E402

import comun as c  # noqa: E402
from fuentes import INDEXES, JARS, jar_url  # noqa: E402

RANGE_GAP = 16384  # Jar pieces closer than this go in one HTTP Range: a new request costs more than 16 KB.

# Jars in the order they are preferred when several hold the same file. The version's own first; then the one its data was
# built on, so few jars are opened.
PREFER = {
    "1.2.5": ["1.2.5"],
    "1.5.2": ["1.5.2", "1.2.5"],
    "1.6.4": ["1.5.2", "1.2.5", "1.6.4"],
    "1.7.10": ["1.7.10", "1.2.5", "1.5.2", "1.6.4"],
    "newfeatures": ["26.3", "1.16.5", "1.5.2"],
}
for _order in PREFER.values():  # The rest only as a last resort: a jar nothing needs is not even listed.
    _order += [j for j in ("choco", "1.2.5", "1.5.2", "1.6.4", "1.7.10", "1.16.5", "26.3") if j not in _order]


class Sources:
    def __init__(self, cache):
        self.cache = cache
        self.jar_file = {}       # (jar, name) -> (offset, csize, size, method, sha1)
        self.data = {}           # ref -> bytes (jar files and small objects)
        self.by_sha = collections.defaultdict(list)     # sha1 -> refs
        self.by_pixels = collections.defaultdict(list)  # sha1 of pixels -> refs
        self.tiles = collections.defaultdict(list)      # 16x16 RGBA -> (ref, x, y)
        self.images = {}
        for jar, (digest, _, _) in JARS.items():
            self.read_jar(jar, os.path.join(cache, digest))
        self.objects = {}        # sha1 -> size
        self.named = collections.defaultdict(list)      # sha1 -> names in the indexes
        for index, digest in INDEXES.items():
            for name, e in json.load(open(os.path.join(cache, digest), encoding="utf-8"))["objects"].items():
                self.objects[e["hash"]] = e["size"]
                self.named[e["hash"]].append(name)
        for digest in self.objects:
            self.by_sha[digest].append(("O", digest))

    def read_jar(self, jar, path):
        raw = open(path, "rb")
        with zipfile.ZipFile(path) as z:
            for info in z.infolist():
                name = info.filename
                if name.endswith(("/", ".class")) or name.startswith("META-INF/"):
                    continue
                if jar in ("1.16.5", "26.3") and not name.startswith("assets/minecraft/textures/"):
                    continue
                raw.seek(info.header_offset + 26)
                n, x = int.from_bytes(raw.read(2), "little"), int.from_bytes(raw.read(2), "little")
                data = z.read(info)
                digest = c.sha1(data)
                ref = ("J", jar, name)
                self.jar_file[ref] = (info.header_offset + 30 + n + x, info.compress_size, info.file_size,
                                      info.compress_type, digest)
                self.data[ref] = data
                self.by_sha[digest].append(ref)
                if name.endswith(".png"):
                    try:
                        image = c.rgba(data)
                    except OSError:
                        continue
                    self.images[ref] = image
                    self.by_pixels[c.pixels_sha1(image)].append(ref)
                    w, h = image.size
                    if w <= 512 and h <= 1024:
                        for y in range(0, h - 15, 16):
                            for x in range(0, w - 15, 16):
                                self.tiles[image.crop((x, y, x + 16, y + 16)).tobytes()].append((ref, x, y))

    def load(self, ref):
        if ref not in self.data:
            self.data[ref] = open(os.path.join(self.cache, ref[1]), "rb").read()
        return self.data[ref]


def decode_all(src, exe):
    """sha1 of the MCPC -> ref of its .ogg, for every official sound short enough to be an effect. Kept in the cache."""
    saved = os.path.join(src.cache, "mcpc.json")
    table = json.load(open(saved)) if os.path.exists(saved) else {}
    todo = {}
    for digest in src.objects:
        path = os.path.join(src.cache, digest)
        if digest not in table and os.path.exists(path):
            with open(path, "rb") as f:
                if f.read(4) == b"OggS":
                    todo[digest] = src.load(("O", digest))
    for ref, data in src.data.items():
        if ref[0] == "J" and ref[2].endswith(".ogg") and c.sha1(data) not in table:
            todo[c.sha1(data)] = data
    with tempfile.TemporaryDirectory(dir=src.cache) as tmp:
        def run(item):
            digest, data = item
            a, b = os.path.join(tmp, digest + ".ogg"), os.path.join(tmp, digest + ".pcm")
            open(a, "wb").write(data)
            ok = subprocess.run([exe, a, b]).returncode == 0
            table[digest] = c.sha1(open(b, "rb").read()) if ok else ""
            os.remove(a)
            if ok:
                os.remove(b)
        with ThreadPoolExecutor(4) as pool:
            list(pool.map(run, todo.items()))
    json.dump(table, open(saved, "w"))
    out = collections.defaultdict(list)
    for digest, pcm in table.items():
        if pcm:
            out[pcm].extend(src.by_sha[digest])
    return out


def rules(pak, name, repo):
    """Pictures made with more than whole cells: the blits, in order. Refs are (jar, file)."""
    def j(jar, path):
        return ("J", jar, path)
    if pak == "newfeatures":
        sys.path.insert(0, os.path.join(repo, "tools"))
        import make_newfeatures_pak as nf
        beds = [bytes(b[3]).hex() for b in nf.BEDS]
        signs = {s[0]: bytes(s[3]).hex() for s in nf.SIGNS}
        tex = "assets/minecraft/textures/"
        base = os.path.basename(name)[:-4]
        if name == "assets/newfeatures_beds.png":
            files = ["bed_feet_top", "bed_head_top", "bed_feet_end", "bed_feet_side", "bed_head_side", "bed_head_end"]
            out = []
            # By file and not by colour: the console then opens each picture once.
            for file, offset in zip(files, (0, 1, 15, 16, 17, 18)):
                for i, color in enumerate(beds):
                    cell = (i // 4) * 32 + 1 + (i % 4) * 4 + offset
                    out.append((j("1.5.2", "textures/blocks/%s.png" % file), 0, 0, 16, 16, cell % 16 * 16, cell // 16 * 16,
                                "c" + color))
            return out
        if name == "assets/newfeatures_items.png":
            return [(j("1.5.2", "textures/items/bed.png"), 0, 0, 16, 16, i * 16, 0, "c" + color)
                    for i, color in enumerate(beds)] + \
                   [(j("1.16.5", tex + "mob_effect/glowing.png"), 0, 0, 18, 18, nf.GLOWING_ICON_X, nf.GLOWING_ICON_Y, "=")]
        if name.startswith("assets/signs/"):
            return [(j("1.5.2", "item/sign.png"), 0, 0, 64, 32, 0, 0, "t" + signs[base] + "x2")]
        if name.startswith("assets/armor/"):
            key, layer = base.rsplit("_", 1)
            folder = {"1": "humanoid", "2": "humanoid_leggings"}[layer]
            return [(j("26.3", "%sentity/equipment/%s/%s.png" % (tex, folder, key)), 0, 0, 64, 32, 0, 0, "x2")]
        if name == "assets/entity/spectral_arrow.png":
            return [(j("1.16.5", tex + "entity/projectiles/spectral_arrow.png"), 0, 0, 32, 32, 0, 0, "x4")]
        if name == "assets/gui/merchant.png":
            sprites = "gui/sprites/container/villager/"
            return [(j("26.3", tex + "gui/container/villager.png"), 0, 0, 512, 256, 0, 0, "=")] + [
                (j("26.3", tex + sprites + n + ".png"), 0, 0, None, None, x, 0, "o") for n, x in
                (("trade_arrow", 280), ("trade_arrow_out_of_stock", 292), ("out_of_stock", 304), ("scroller", 334),
                 ("scroller_disabled", 342))]
        return []
    if name == "assets/gui/icons.png":
        out = [(j("1.2.5", "gui/icons.png"), 0, 0, 256, 256, 0, 0, "=")]
        out += [(j("1.5.2", "gui/icons.png"), 117, y, 45, 9, 117, y, "=") for y in (0, 45)]  # wither hearts
        if pak in ("1.6.4", "1.7.10"):  # add_horse_assets.py HUD_RECTS
            for x0, y0, x1, y1 in ((52, 9, 106, 18), (0, 84, 182, 94), (160, 0, 178, 9), (160, 45, 178, 54)):
                out.append((j("1.6.4", "assets/minecraft/textures/gui/icons.png"), x0, y0, x1 - x0, y1 - y0, x0, y0, "="))
        return out
    return []


def merge_cells(cells):
    """16x16 cells -> bigger rectangles where neighbours come from neighbours of the same picture (strips, sheets)."""
    rows, used = [], set()
    for (dx, dy), (ref, sx, sy) in sorted(cells.items(), key=lambda i: (i[0][1], i[0][0])):
        if (dx, dy) in used:
            continue
        w = h = 16
        while cells.get((dx + w, dy)) == (ref, sx + w, sy) and (dx + w, dy) not in used:
            w += 16
        while all(cells.get((dx + i, dy + h)) == (ref, sx + i, sy + h) for i in range(0, w, 16)):
            h += 16
        used.update((dx + i, dy + k) for i in range(0, w, 16) for k in range(0, h, 16))
        rows.append((ref, sx, sy, w, h, dx, dy, "="))
    return rows


def solve_sheet(src, target, first, rank):
    """The blits that give the target exactly, or None."""
    sheet = Image.new("RGBA", target.size)
    ops = []
    for ref, sx, sy, w, h, dx, dy, mode in first:
        image = src.images[ref]
        op = (ref, sx, sy, w or image.width, h or image.height, dx, dy, mode)
        c.blit(sheet, image, *op[1:])
        ops.append(op)
    if sheet.tobytes() == target.tobytes():
        return ops
    if target.width % 16 or target.height % 16:
        return None
    cells = {}
    for y in range(0, target.height, 16):
        for x in range(0, target.width, 16):
            want = target.crop((x, y, x + 16, y + 16)).tobytes()
            if sheet.crop((x, y, x + 16, y + 16)).tobytes() == want:
                continue
            found = [t for t in src.tiles.get(want, ()) if rank(t[0]) is not None]
            if not found:
                return None
            # A left/upper neighbour of the same picture makes one bigger rectangle instead of two.
            near = [t for t in found for dx, dy in ((16, 0), (0, 16))
                    if cells.get((x - dx, y - dy)) == (t[0], t[1] - dx, t[2] - dy)]
            cells[x, y] = near[0] if near else min(found, key=lambda t: (rank(t[0]), t[1:], t[0]))
    rows = merge_cells(cells)
    rows.sort(key=lambda r: (rank(r[0]), r[0]))
    return ops + rows


def solve_text(data, options, ours):
    """Text -> L/S/K/V/X lines. options: [(ref, bytes)], best first. X only for lines in ours."""
    where, keys, values, trimmed = {}, {}, {}, {}
    files = {ref: c.split_lines(raw) for ref, raw in options}
    for ref, lines in files.items():
        for i, line in enumerate(lines):
            where.setdefault(line, []).append((ref, i))
            if b"=" in line:
                k, v = line.split(b"=", 1)
                keys.setdefault(k, (ref, i))
                values.setdefault(v, (ref, i))
                trimmed.setdefault(k.strip() + b"=" + v.strip(), (ref, i))
    want = c.split_lines(data)
    ops, i, bad = [], 0, []
    while i < len(want):
        best = None
        for ref, at in where.get(want[i], ()):
            n = 1
            lines = files[ref]
            while i + n < len(want) and at + n < len(lines) and lines[at + n] == want[i + n]:
                n += 1
            if best is None or n > best[2]:
                best = (ref, at, n)
        if best:
            ops.append(("L", *best))
            i += best[2]
            continue
        line = want[i]
        text = line.decode("utf-8", "replace")
        k, _, v = line.partition(b"=")
        if ours(text):
            ops.append(("X", text))
        elif line in trimmed:  # The merge scripts drop the spaces around a value.
            ops.append(("S", *trimmed[line]))
        elif k in keys and v in values:
            ops += [("K", *keys[k]), ("V", *values[v])]
        else:
            bad.append(text)
        i += 1
    return ops, bad


def ours_line(text):
    # Comments of the merge scripts, the empty line before one, and the one splash this project added.
    return not text or text.startswith(("# Java 1.", "# Minecraft 1.")) or text == "I love weed smoke everyday"


def make(pak, entries, src, pcm, extras, repo, out_path):
    order = PREFER[pak]

    def rank(ref):
        if ref[0] == "J":
            return order.index(ref[1]) if ref[1] in order else None
        return 50

    def pick(refs, name):
        refs = [r for r in refs if rank(r) is not None]
        # Among equals, the file with the same name: easier to follow by eye.
        return min(refs, key=lambda r: (rank(r), os.path.basename(r[-1]) != os.path.basename(name), r)) if refs else None

    done, missing = [], []
    for name, data in entries.items():
        digest = c.sha1(data)
        ref = pick(src.by_sha.get(digest, ()), name)
        if ref:
            done.append(("C", name, ref, None))
            continue
        if digest in extras:
            done.append(("C", name, ("N", digest, len(data), extras[digest]), None))
            continue
        if data[:4] == b"MCPC":
            ref = pick(pcm.get(digest, ()), name)
            if ref:
                done.append(("A", name, ref, (len(data), digest)))
                continue
        elif name.endswith(".png"):
            image = c.rgba(data)
            key = c.pixels_sha1(image)
            ref = pick(src.by_pixels.get(key, ()), name)
            if ref:  # Same picture, compressed again by a tool of ours: the official file serves.
                done.append(("C", name, ref, None))
                continue
            first = rules(pak, name, repo)
            if name == "assets/skins/LegacySteve_Front.png":
                first = steve_front(pick(src.by_pixels.get(c.pixels_sha1(c.rgba(entries["assets/skins/LegacySteve.png"])),
                                                           ()), "steve.png"))
            ops = solve_sheet(src, image, first, rank)
            if ops:
                done.append(("H", name, ops, (*image.size, key)))
                continue
        elif name.endswith(".lang") or os.path.basename(name) in ("languages.txt", "splashes.txt"):
            base = os.path.basename(name)
            options = [(r, d) for r, d in src.data.items() if r[0] == "J" and rank(r) is not None
                       and os.path.basename(r[2]).lower() == base.lower()]
            for digest2, names in src.named.items():
                if not os.path.exists(os.path.join(src.cache, digest2)):
                    continue  # Newer languages, not used by any version.
                if base.endswith(".lang") and any(n.lower() == "minecraft/lang/" + base.lower() for n in names):
                    options.append((("O", digest2), src.load(("O", digest2))))
            options.sort(key=lambda o: (rank(o[0]), o[0]))
            ops, bad = solve_text(data, options, ours_line)
            end = 2 if b"\r\n" in data else 1
            if not bad:
                if c.build_text(ops, lambda ref: c.split_lines(src.load(ref)), end) != data:
                    raise SystemExit("mixed line ends: " + name)
                done.append(("T", name, ops, (end, len(data), digest)))
                continue
            print("  text not solved:", name, len(bad), ascii(bad[:3]))
        missing.append((name, len(data)))
    write(pak, done, src, out_path)
    return done, missing


def steve_front(ref):
    """The 16x32 front view of a skin: head, body, arms and legs, plain copies."""
    if ref is None:
        return []
    return [(ref, sx, sy, w, h, dx, dy, "=") for sx, sy, w, h, dx, dy in (
        (8, 8, 8, 8, 4, 0), (20, 20, 8, 12, 4, 8), (44, 20, 4, 12, 0, 8), (36, 52, 4, 12, 12, 8),
        (4, 20, 4, 12, 4, 20), (20, 52, 4, 12, 8, 20))]


def refs_of(entry):
    kind, _, body, _ = entry
    if kind in "CA":
        return [body]
    return [op[0] if kind == "H" else op[1] for op in body if op[0] != "X"]


def write(pak, done, src, path):
    # The order things are made: ours, then what needs only jars (already on disk by then), then the objects in one
    # pass, small first, so that a cut early on loses little.
    def key(entry):
        refs = refs_of(entry)
        has_object = any(r[0] == "O" for r in refs)
        size = src.objects.get(refs[0][1], 0) if has_object else 0
        kind = "NJO".index("O" if has_object else refs[0][0])
        first = src.jar_file[refs[0]][0] if refs[0][0] == "J" else 0
        return kind, entry[0], size if kind == 2 else 0, PREFER[pak].index(refs[0][1]) if kind == 1 else 0, first, entry[1]
    done.sort(key=key)
    pieces, objects, ours = [], [], []
    for entry in done:
        for ref in refs_of(entry):
            box = {"J": pieces, "O": objects, "N": ours}[ref[0]]
            if ref not in box:
                box.append(ref)
    jars = [j for j in PREFER[pak] if any(p[1] == j for p in pieces)]
    pieces.sort(key=lambda p: (jars.index(p[1]), src.jar_file[p][0]))
    ranges = []
    for p in pieces:
        start, size = src.jar_file[p][:2]
        jar = jars.index(p[1])
        if ranges and ranges[-1][0] == jar and start - ranges[-1][2] <= RANGE_GAP:
            ranges[-1][2] = max(ranges[-1][2], start + size)
        else:
            ranges.append([jar, start, start + size])
    ids = {ref: "%s%d" % (letter, i) for letter, box in (("P", pieces), ("O", objects), ("N", ours))
           for i, ref in enumerate(box)}
    lines = []
    for i, jar in enumerate(jars):
        lines.append("S %d %d %s %s" % (i, os.path.getsize(os.path.join(src.cache, JARS[jar][0])), JARS[jar][0], jar_url(jar)))
    for jar, start, end in ranges:
        lines.append("R %d %d %d" % (jar, start, end - start))
    for i, p in enumerate(pieces):
        lines.append("P %d %d %d %d %d %d %s" % (i, jars.index(p[1]), *src.jar_file[p]))
    for i, o in enumerate(objects):
        lines.append("O %d %d %s" % (i, src.objects[o[1]], o[1]))
    for i, n in enumerate(ours):
        lines.append("N %d %d %s %s" % (i, n[2], n[1], n[3]))
    for kind, name, body, extra in done:
        if kind == "C":
            lines.append("C %s %s" % (ids[body], name))
        elif kind == "A":
            lines.append("A %s %d %s %s" % (ids[body], *extra, name))
        elif kind == "H":
            lines.append("H %d %d %d %s %s" % (extra[0], extra[1], len(body), extra[2], name))
            lines += ["B %s %d %d %d %d %d %d %s" % (ids[op[0]], *op[1:]) for op in body]
        else:
            lines.append("T %d %d %d %s %s" % (len(body), *extra, name))
            for op in body:
                lines.append("X " + op[1] if op[0] == "X" else " ".join([op[0], ids[op[1]], *map(str, op[2:])]))
    names = sum(len(e[1].encode()) + 1 for e in done)
    head = "OCR 1 %s %d %d %d %d %d %d %d %d" % (pak, len(jars), len(ranges), len(pieces), len(objects), len(ours), len(done), names,
                                             max(map(len, lines)))
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join([head] + lines) + "\n")


def keep(folder, name, data):
    path = os.path.join(folder, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "wb").write(data)


def main():
    cache, paks, repo, exe, out = sys.argv[1:6]
    os.makedirs(out, exist_ok=True)
    src = Sources(cache)
    pcm = decode_all(src, exe)
    extras = {}
    extra_root = os.path.join(repo, "resources", "base_extras")
    for folder, _, files in os.walk(extra_root):
        for f in files:
            path = os.path.join(folder, f)
            extras[c.sha1(open(path, "rb").read())] = os.path.relpath(path, extra_root).replace(os.sep, "/")
    ours = os.path.join(out, "nuestros")
    without = {}
    for pak in ("1.2.5", "1.5.2", "1.6.4", "1.7.10", "newfeatures"):
        path = os.path.join(paks, pak, "assets.pak") if pak != "newfeatures" else os.path.join(paks, "1.7.10", "newfeatures.pak")
        entries = c.read_pak(path)
        if pak == "newfeatures":
            # Lists written by make_newfeatures_pak.py with its own names: this project's.
            for n, d in entries.items():
                if n.endswith(".txt"):
                    extras[c.sha1(d)] = n
                    keep(ours, n, d)
        done, missing = make(pak, entries, src, pcm, extras, repo, os.path.join(out, pak + ".receta"))
        for kind, n, ref, _ in done:
            if kind == "C" and ref[0] == "N":
                keep(ours, ref[3], entries[n])
        count = collections.Counter(d[0] for d in done)
        print(pak, len(entries), "entries:", dict(count), "| without origin:", len(missing),
              "%.2f MB" % (sum(s for _, s in missing) / 1048576),
              "| recipe %.0f KB" % (os.path.getsize(os.path.join(out, pak + ".receta")) / 1024))
        for n, s in missing:
            without.setdefault(n, [s, []])[1].append(pak)
    with open(os.path.join(out, "sin-origen.txt"), "w", encoding="utf-8", newline="\n") as f:
        for n, (s, versions) in sorted(without.items()):
            f.write("%d\t%s\t%s\n" % (s, ",".join(versions), n))


if __name__ == "__main__":
    main()
