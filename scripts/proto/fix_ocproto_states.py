#!/usr/bin/env python3
"""Puts back the facing/power/level of vanilla blocks in the .ocproto state tables.

Why: the tables kept one metadata for every state of many blocks, so on 1.13+ servers a lever, a
rail or a ladder looked the same whatever way it was placed (user 29-12, 1.14.4). The metadata comes
from the official flattening list (PrismarineJS legacy.json: "id:meta" -> modern state).
Only rows that ALREADY point at the block are touched, so NewFeatures ids and stand-ins stay.

  python -I scripts/proto/fix_ocproto_states.py --buzon <buzon-xbox> --game 1.7.10|1.6.4|1.5.2|1.2.5 [--dry] <resources/proto>
"""
import argparse, itertools, json, os, re, struct

VERS = {393: "1.13", 404: "1.13.2", 477: "1.14.4", 573: "1.15.2", 735: "1.16.1", 751: "1.16.2", 755: "1.17",
        757: "1.18", 759: "1.19", 761: "1.19.3", 762: "1.19.4", 763: "1.20", 764: "1.20.2", 765: "1.20.3",
        766: "1.20.5", 767: "1.21.1", 768: "1.21.3", 769: "1.21.4", 770: "1.21.5", 771: "1.21.6",
        772: "1.21.8", 773: "1.21.9", 774: "1.21.11", 775: "26.1"}
D6 = {"down": 0, "up": 1, "north": 2, "south": 3, "west": 4, "east": 5}
WALL = {"east": 1, "west": 2, "south": 3, "north": 4}
HOR = {"south": 0, "west": 1, "north": 2, "east": 3}
DOOR = {"east": 0, "south": 1, "west": 2, "north": 3}
RAIL = ["north_south", "east_west", "ascending_east", "ascending_west", "ascending_north", "ascending_south",
        "south_east", "south_west", "north_west", "north_east"]


def meta_for(bid, name, p, game):
    """(id, meta) this state had before 1.13, or None to leave the row alone."""
    on = lambda k: p.get(k) == "true"
    f = p.get("facing")
    old = game == "1.2.5"
    if bid == 69 and name == "lever":
        ns = f in ("north", "south")
        face = p["face"]
        if face == "wall":
            m = WALL[f]
        elif face == "floor":
            m = 6 if ns else 5
        else:  # 1.2.5 has no ceiling lever: the closest it can draw is the floor one
            m = (6 if ns else 5) if old else (0 if ns else 7)
        return 69, m | (8 if on("powered") else 0)
    if bid in (77, 143) and name.endswith("_button") and p.get("face") == "wall":
        return bid, WALL[f] | (8 if on("powered") else 0)
    if bid == 66 and name == "rail":
        return 66, RAIL.index(p["shape"])
    if bid in (27, 28) and name in ("powered_rail", "detector_rail"):
        return bid, RAIL.index(p["shape"]) | (8 if on("powered") else 0)
    if bid == 65 and name == "ladder" or bid == 54 and name == "chest" or bid == 68 and name.endswith("_wall_sign") \
            or bid == 68 and name == "wall_sign":
        return bid, D6[f]
    if bid in (61, 62) and name == "furnace":
        return (62 if on("lit") else 61), D6[f]
    if bid == 23 and name == "dispenser":
        if old:
            return (23, D6[f]) if D6[f] >= 2 else None
        return 23, D6[f] | (8 if on("triggered") else 0)
    if bid in (29, 33) and name in ("piston", "sticky_piston"):
        return bid, D6[f] | (8 if on("extended") else 0)
    if bid == 34 and name == "piston_head":
        return 34, D6[f] | (8 if p["type"] == "sticky" else 0)
    if bid == 55 and name == "redstone_wire":
        return 55, int(p["power"])
    if bid == 59 and name == "wheat":
        return 59, int(p["age"])
    if bid == 60 and name == "farmland":
        return 60, int(p["moisture"])
    if bid == 63 and name.endswith("sign") and "rotation" in p:
        return 63, int(p["rotation"])
    if bid in (64, 71) and name.endswith("_door"):
        if p["half"] == "upper":
            return bid, 8 | (1 if p["hinge"] == "right" else 0)
        return bid, DOOR[f] | (4 if on("open") else 0)
    if bid == 26 and name.endswith("_bed"):
        return 26, HOR[f] | (8 if p["part"] == "head" else 0) | (4 if on("occupied") else 0)
    if bid in (70, 72) and name.endswith("_pressure_plate") and "powered" in p:
        return bid, int(on("powered"))
    if bid in (75, 76) and name == "redstone_torch":
        return (76 if on("lit") else 75), 5
    if bid in (75, 76) and name == "redstone_wall_torch":
        return (76 if on("lit") else 75), WALL[f]
    if bid in (86, 91) and name in ("carved_pumpkin", "jack_o_lantern"):
        return bid, HOR[f]
    if bid in (93, 94) and name == "repeater":
        return (94 if on("powered") else 93), HOR[f] | (int(p["delay"]) - 1) << 2
    if bid == 96 and name.endswith("_trapdoor"):  # our BlockTrapDoor has no top half in any version
        return 96, {"north": 0, "south": 1, "west": 2, "east": 3}[f] | (4 if on("open") else 0)
    if bid == 106 and name == "vine":
        return 106, on("south") * 1 | on("west") * 2 | on("north") * 4 | on("east") * 8
    if bid == 107 and name.endswith("_fence_gate"):
        return 107, HOR[f] | (4 if on("open") else 0)
    if bid == 117 and name == "brewing_stand":
        return 117, on("has_bottle_0") * 1 | on("has_bottle_1") * 2 | on("has_bottle_2") * 4
    if bid == 118 and name in ("cauldron", "water_cauldron"):
        return 118, int(p.get("level", 0))
    if bid == 120 and name == "end_portal_frame":
        return 120, HOR[f] | (4 if on("eye") else 0)
    if bid == 98:
        m = {"stone_bricks": 0, "mossy_stone_bricks": 1, "cracked_stone_bricks": 2, "chiseled_stone_bricks": 3}.get(name)
        return None if m is None else (98, m)
    if bid == 24:
        m = {"sandstone": 0, "chiseled_sandstone": 1, "cut_sandstone": 2}.get(name)
        return None if m is None else (24, m)
    return None


def props_of(e):
    axes = []
    for p in e.get("states", []):
        v = p.get("values") or (["true", "false"] if p["type"] == "bool" else [str(i) for i in range(p["num_values"])])
        axes.append([(p["name"], str(x)) for x in v])
    return [dict(c) for c in itertools.product(*axes)]


def check(legacy):
    """meta_for against the official list, so a typo above cannot reach a table."""
    n = 0
    for key, state in legacy.items():
        i, m = map(int, key.split(":"))
        g = re.match(r"minecraft:(\w+)(?:\[(.*)\])?$", state)
        p = dict(x.split("=") for x in g[2].split(",")) if g[2] else {}
        if g[1] in ("stone_button", "oak_button", "oak_fence_gate", "oak_trapdoor") and m >= 8 and i != 77 and i != 143:
            continue
        if i in (64, 71) and m >= 8:
            m &= 9  # the powered bit of the upper half came later
        try:
            r = meta_for(i, g[1], p, "1.7.10")
        except KeyError:
            continue  # the list leaves out default properties of a few states
        if r is not None:
            n += 1
            assert r == (i, m) or (i in (43, 44)), (key, state, r)
    return n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--buzon", required=True); ap.add_argument("--game", required=True)
    ap.add_argument("--dry", action="store_true"); ap.add_argument("dir")
    a = ap.parse_args()
    data = os.path.join(a.buzon, "192-datos")
    print("checked against the official list:", check(json.load(open(os.path.join(data, "legacy.json"), encoding="utf-8"))["blocks"]))
    for proto, ver in VERS.items():
        path = os.path.join(a.dir, "java_%d.ocproto" % proto)
        raw = bytearray(open(path, "rb").read())
        n = struct.unpack_from("<I", raw, 10)[0]
        blocks = json.load(open(os.path.join(data, "blocks-%s.json" % ver), encoding="utf-8"))
        if max(b["maxStateId"] for b in blocks) + 1 != n:
            print(proto, ver, "SKIPPED: the state count does not match"); continue
        names = {}
        for b in blocks:
            combos = props_of(b)
            assert len(combos) == b["maxStateId"] - b["minStateId"] + 1, b["name"]
            for i, p in enumerate(combos):
                off = 22 + 2 * (b["minStateId"] + i)
                cur = struct.unpack_from("<H", raw, off)[0]
                r = meta_for(cur >> 4, b["name"], p, a.game)
                if r is not None and (r[0] << 4 | r[1]) != cur:
                    struct.pack_into("<H", raw, off, r[0] << 4 | r[1])
                    names[b["name"]] = names.get(b["name"], 0) + 1
        print(proto, ver, sum(names.values()), "states;", len(names), "blocks", ",".join(names) if proto == 477 else "")
        if not a.dry:
            open(path, "wb").write(raw)


if __name__ == "__main__":
    main()
