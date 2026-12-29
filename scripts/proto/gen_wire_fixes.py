#!/usr/bin/env python3
"""Generate src/net/minecraft/src/protocol/ModernWireFixes.h: client -> server item ids for 1.13+
servers where the reverse of the .ocproto tables gives another item.

Why: those tables fold many wire items into one native item, for what the server sends us. Read
backwards, the first wire item wins: every spawn egg went out as a bat egg, a torch as an end rod, a
chest as a barrel, sugar cane as bamboo (user 29-12, 1.14.4 creative). The right item comes from the
flattening list (minecraft-data common/legacy.json); only the rows that differ are written. The spawn
egg rows are also read the other way, because the tables turn every egg into a pig egg, and so are
the items the tables name by their block.

Usage: python -I scripts/proto/gen_wire_fixes.py --buzon "<...>/buzon-xbox" --game 1.7.10
"""
import argparse
import json
import os
import struct

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(REPO_ROOT, "src", "net", "minecraft", "src", "protocol", "ModernWireFixes.h")
# Lowest protocol of each range -> item registry of that version, as in gen_items164.py.
PROTOS = [(393, "1.13"), (401, "1.13.2"), (477, "1.14.4"), (573, "1.15.2"), (735, "1.16.1"),
          (751, "1.16.2"), (755, "1.17"), (757, "1.18"), (759, "1.19"), (761, "1.19.3"),
          (762, "1.19.4"), (763, "1.20"), (764, "1.20.2"), (765, "1.20.3"), (766, "1.20.5"),
          (767, "1.21.1"), (768, "1.21.3"), (769, "1.21.4"), (770, "1.21.5"), (771, "1.21.6"),
          (773, "1.21.9"), (774, "1.21.11"), (775, "26.1"), (776, "26.2"), (777, "26.3")]
FILES = {"26.2": "193-datos/26.2/generated/reports/registries.json", "26.3": "193-datos/26.3/items-26.3.json"}
EGGS = {50: "creeper", 51: "skeleton", 52: "spider", 54: "zombie", 55: "slime", 56: "ghast",
        57: "zombie_pigman", 58: "enderman", 59: "cave_spider", 60: "silverfish", 61: "blaze",
        62: "magma_cube", 65: "bat", 66: "witch", 90: "pig", 91: "sheep", 92: "cow", 93: "chicken",
        94: "squid", 95: "wolf", 96: "mooshroom", 98: "ocelot", 100: "horse", 107: "hoglin",
        108: "zoglin", 109: "piglin", 110: "piglin_brute", 111: "strider", 120: "villager"}
# Names that changed after the flattening list was made.
RENAMED = {"sign": "oak_sign", "rose_red": "red_dye", "cactus_green": "green_dye",
           "dandelion_yellow": "yellow_dye", "grass_path": "dirt_path", "grass": "short_grass",
           "zombie_pigman_spawn_egg": "zombified_piglin_spawn_egg", "scute": "turtle_scute",
           "chain": "iron_chain"}
SKIP = {373}  # potions carry their type in NBT, an id alone cannot say it


def registry(buzon, ver):
    with open(os.path.join(buzon, FILES.get(ver, "192-datos/items-%s.json" % ver)), encoding="utf-8") as f:
        d = json.load(f)
    if isinstance(d, dict):
        return {k.split(":", 1)[1]: v["protocol_id"] for k, v in d["minecraft:item"]["entries"].items()}
    return {e["name"]: e["id"] for e in d}


def tables_for(folder, proto, end):
    # Every table a protocol of the range [proto, end) can load: the one at or below it and those inside.
    have = sorted(int(f[5:-8]) for f in os.listdir(folder) if f.startswith("java_"))
    out = []
    for n in {max(p for p in have if p <= proto)} | {p for p in have if proto <= p < end}:
        with open(os.path.join(folder, "java_%d.ocproto" % n), "rb") as f:
            b = f.read()
        states, items = struct.unpack_from("<II", b, 10)
        out.append([struct.unpack_from("<hh", b, 22 + states * 2 + 4 * i) for i in range(items)])
    return out


def exists(game, nid, dmg):
    # Only what the game has: ids above these are other things here (423 is our spawner minecart).
    if game == "1.2.5":
        return nid <= 124 or 256 <= nid <= 385
    if nid in (1, 19, 355) and dmg:  # stone and sponge kinds are 1.8, bed colours 1.12
        return False
    return nid <= 164 or 170 <= nid <= 175 or 256 <= nid <= 408 or 417 <= nid <= 422


def find_wire(t, nid, dmg):  # OcProtoTable::findWireItem
    only = zero = -1
    for i, (n, d) in enumerate(t):
        if n != nid:
            continue
        if d == dmg:
            return i
        if d == 0 and zero < 0:
            zero = i
        if only < 0:
            only = i
    return zero if zero >= 0 else only


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--buzon", required=True)
    ap.add_argument("--tables", default=os.path.join(REPO_ROOT, "resources", "proto"))
    ap.add_argument("--game", choices=("1.2.5", "1.7.10"), required=True, help="1.7.10 also serves 1.5.2 and 1.6.4")
    a = ap.parse_args()
    with open(os.path.join(a.buzon, "192-datos/legacy.json"), encoding="utf-8") as f:
        flat = json.load(f)["items"]
    native = {}
    for k, name in flat.items():
        nid, dmg = map(int, k.split(":"))
        if nid not in SKIP and nid != 383 and exists(a.game, nid, dmg):
            native[(nid, dmg)] = name.split(":", 1)[1]
    native[(355, 0)] = "red_bed"  # the list says white, but the only bed we have is red
    for dmg, name in EGGS.items():
        if a.game == "1.2.5" and (dmg in (65, 66, 100) or 107 <= dmg <= 111):
            continue
        native[(383, dmg)] = name + "_spawn_egg"
    body, tables, missing = [], [], {}
    for k, (proto, ver) in enumerate(PROTOS):
        ids = registry(a.buzon, ver)
        ts = tables_for(a.tables, proto, PROTOS[k + 1][0] if k + 1 < len(PROTOS) else 1 << 30)
        rows = []
        for (nid, dmg), name in sorted(native.items()):
            # 1.14 renamed the smooth slab and gave its old name to a new block.
            if proto >= 477 and name == "stone_slab" and nid == 44:
                name = "smooth_stone_slab"
            if name not in ids:
                name = RENAMED.get(name, name)
            if name not in ids:
                missing.setdefault(name, []).append(ver)
                continue
            if nid == 383 or any(find_wire(t, nid, dmg) != ids[name] for t in ts):
                rows.append((nid, dmg, ids[name], name))
        tables.append((proto, len(rows)))
        body.append("const ModernWireFix kFix%d[] = {" % proto)
        body += ["\t{%d, %d, %d}, // %s" % r for r in rows]
        body.append("};")
    out = ["// Generated by scripts/proto/gen_wire_fixes.py - do not edit by hand.",
           "// 1.13+ item ids the reverse of the .ocproto tables gets wrong (see the script).",
           "#pragma once", "#include <cstdint>", "", "namespace protocol", "{", "namespace wirefix", "{",
           "struct ModernWireFix { int16_t nativeId; int16_t damage; uint16_t wireId; };", ""] + body + [
           "struct Table { int proto; const ModernWireFix *rows; int count; };", "const Table kTables[] = {"]
    out += ["\t{%d, kFix%d, %d}," % (p, p, n) for p, n in reversed(tables)]
    out += ["};", "",
            "inline const Table *tableFor(int proto)", "{", "\tfor (const Table &t : kTables)",
            "\t\tif (proto >= t.proto)", "\t\t\treturn &t;", "\treturn nullptr;", "}", "",
            "// Client -> server. -1: the reverse of the .ocproto table is right (or knows no better).",
            "inline int32_t wireFor(int proto, int16_t nativeId, int16_t damage)", "{",
            "\tconst Table *t = tableFor(proto);", "\tint32_t pig = -1;",
            "\tfor (int i = 0; t != nullptr && i < t->count; ++i)", "\t{",
            "\t\tconst ModernWireFix &r = t->rows[i];",
            "\t\t// A worn leather helmet is still a helmet: its damage is wear, not a kind.",
            "\t\tif (r.nativeId == nativeId && (r.damage == damage || nativeId == 298))",
            "\t\t\treturn r.wireId;",
            "\t\tif (r.nativeId == 383 && r.damage == 90)", "\t\t\tpig = r.wireId;", "\t}",
            "\t// An egg the server does not have goes out as the pig egg it comes in as. Donkey and mule",
            "\t// eggs (kind in the high bits) belong to ModernItems164.",
            "\treturn nativeId == 383 && (damage >> 12) == 0 ? pig : -1;", "}", "",
            "// Server -> client: the mob of a spawn egg, and the item where the tables name its block",
            "// (sugar cane came in as block 83, not item 338). nullptr: the table is right.",
            "inline const ModernWireFix *nativeFor(int proto, int32_t wireId, int16_t tableId)", "{",
            "\tconst Table *t = tableFor(proto);",
            "\tfor (int i = 0; t != nullptr && i < t->count; ++i)", "\t{",
            "\t\tconst ModernWireFix &r = t->rows[i];",
            "\t\tif (r.wireId == wireId && (r.nativeId == 383 || (r.nativeId >= 256 && tableId >= 0 && tableId < 256)))",
            "\t\t\treturn &r;", "\t}", "\treturn nullptr;", "}",
            "} // namespace wirefix", "} // namespace protocol", ""]
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    print("wrote", OUT, tables, sum(n for _, n in tables) * 6, "bytes")
    for n, v in sorted(missing.items()):
        print("missing", n, v if len(v) < 4 else [v[0], "...", v[-1]])


if __name__ == "__main__":
    main()
