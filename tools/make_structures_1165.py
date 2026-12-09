#!/usr/bin/env python3
"""Converts Mojang 1.16.5 ruined_portal (13) and bastion (167) NBT structure
templates plus the 60 Bastion jigsaw pools from client.jar / src1165b into
compact RLE-encoded C++ headers for Xbox Classic / PS2 (NewFeatures worlds).

Run from repo root:
    python tools/make_structures_1165.py
"""

import glob
import gzip
import io
import os
import re
import struct
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JAR_PATH = os.environ.get(
    "MC1165_JAR",
    os.path.join(ROOT, "..", "mcp-diff", "v1165", "client.jar"),
)
POOLS_DIR = os.environ.get(
    "MC1165_POOLS_DIR",
    os.path.join(ROOT, "..", "mcp-diff", "src1165b", "net", "minecraft", "data", "worldgen"),
)
OUT_RP = os.path.join(ROOT, "src", "net", "minecraft", "src", "RuinedPortalData1165.h")
OUT_BASTION = os.path.join(ROOT, "src", "net", "minecraft", "src", "BastionData1165.h")


def read_nbt(data: bytes):
    buf = io.BytesIO(gzip.decompress(data))

    def ru8():
        return buf.read(1)[0]

    def ri16():
        return struct.unpack(">h", buf.read(2))[0]

    def ri32():
        return struct.unpack(">i", buf.read(4))[0]

    def ri64():
        return struct.unpack(">q", buf.read(8))[0]

    def rf32():
        return struct.unpack(">f", buf.read(4))[0]

    def rf64():
        return struct.unpack(">d", buf.read(8))[0]

    def rstr():
        n = struct.unpack(">H", buf.read(2))[0]
        return buf.read(n).decode("utf-8")

    def rtag(tid):
        if tid == 1:
            return struct.unpack(">b", buf.read(1))[0]
        if tid == 2:
            return ri16()
        if tid == 3:
            return ri32()
        if tid == 4:
            return ri64()
        if tid == 5:
            return rf32()
        if tid == 6:
            return rf64()
        if tid == 7:
            n = ri32()
            return buf.read(n)
        if tid == 8:
            return rstr()
        if tid == 9:
            et = ru8()
            n = ri32()
            if et == 0 or n <= 0:
                return []
            return [rtag(et) for _ in range(n)]
        if tid == 10:
            d = {}
            while True:
                t = ru8()
                if t == 0:
                    break
                name = rstr()
                d[name] = rtag(t)
            return d
        if tid == 11:
            n = ri32()
            return list(struct.unpack(f">{n}i", buf.read(4 * n)))
        if tid == 12:
            n = ri32()
            return list(struct.unpack(f">{n}q", buf.read(8 * n)))
        raise ValueError(f"Unknown NBT tag {tid}")

    root_type = ru8()
    _ = rstr()
    return rtag(root_type)


# Direction enum shared with C++ (matches 1.5.2 Facing / 1.16.5 Direction):
# 0=DOWN, 1=UP, 2=NORTH(-Z), 3=SOUTH(+Z), 4=WEST(-X), 5=EAST(+X)
DIR_MAP = {
    "down": 0,
    "up": 1,
    "north": 2,
    "south": 3,
    "west": 4,
    "east": 5,
}

# 1.5.2 BlockStairs facing bits (bits 0..1): 0=east, 1=west, 2=south, 3=north; bit 2 = top half.
STAIR_DIR = {"east": 0, "west": 1, "south": 2, "north": 3}
# 1.5.2 BlockChest facing metadata: 2=north, 3=south, 4=west, 5=east.
CHEST_DIR = {"north": 2, "south": 3, "west": 4, "east": 5}
# NewFeatureChain axis metadata: 0=y, 1=x, 2=z.
CHAIN_AXIS = {"y": 0, "x": 1, "z": 2}

LOOT_TABLE_MAP = {
    "minecraft:chests/ruined_portal": "LOOT1165_RUINED_PORTAL",
    "minecraft:chests/bastion_bridge": "LOOT1165_BASTION_BRIDGE",
    "minecraft:chests/bastion_hoglin_stable": "LOOT1165_BASTION_HOGLIN_STABLE",
    "minecraft:chests/bastion_other": "LOOT1165_BASTION_OTHER",
    "minecraft:chests/bastion_treasure": "LOOT1165_BASTION_TREASURE",
}

PROCESSOR_MAP = {
    "EMPTY": "BPROC_NONE",
    "BASTION_GENERIC_DEGRADATION": "BPROC_GENERIC_DEGRADATION",
    "ENTRANCE_REPLACEMENT": "BPROC_ENTRANCE_REPLACEMENT",
    "BRIDGE": "BPROC_BRIDGE",
    "RAMPART_DEGRADATION": "BPROC_RAMPART_DEGRADATION",
    "STABLE_DEGRADATION": "BPROC_STABLE_DEGRADATION",
    "SIDE_WALL_DEGRADATION": "BPROC_SIDE_WALL_DEGRADATION",
    "HOUSING": "BPROC_HOUSING",
    "TREASURE_ROOMS": "BPROC_TREASURE_ROOMS",
    "HIGH_WALL": "BPROC_HIGH_WALL",
    "BOTTOM_RAMPART": "BPROC_BOTTOM_RAMPART",
    "HIGH_RAMPART": "BPROC_HIGH_RAMPART",
    "ROOF": "BPROC_ROOF",
}


def parse_block_string(spec: str):
    """Parses 'minecraft:foo[k=v,k2=v2]' into (name, props_dict)."""
    if "[" in spec:
        name, rest = spec.split("[", 1)
        rest = rest.rstrip("]")
        props = {}
        for part in rest.split(","):
            if "=" in part:
                k, v = part.split("=", 1)
                props[k.strip()] = v.strip()
        return name.strip(), props
    return spec.strip(), {}


def map_state(name: str, props: dict):
    """Maps a 1.16.5 blockstate to (BlockKind1165, meta, RotKind1165)."""
    if name in ("minecraft:structure_void", "__void__"):
        return ("BK_VOID", 0, "ROT1165_NONE")
    if name == "minecraft:air":
        return ("BK_AIR", 0, "ROT1165_NONE")
    if name == "minecraft:netherrack":
        return ("BK_NETHERRACK", 0, "ROT1165_NONE")
    if name == "minecraft:obsidian":
        return ("BK_OBSIDIAN", 0, "ROT1165_NONE")
    if name == "minecraft:crying_obsidian":
        return ("BK_CRYING_OBSIDIAN", 0, "ROT1165_NONE")
    if name == "minecraft:gold_block":
        return ("BK_GOLD_BLOCK", 0, "ROT1165_NONE")
    if name == "minecraft:lava":
        lvl = int(props.get("level", "0"))
        return ("BK_LAVA", lvl, "ROT1165_NONE")
    if name == "minecraft:magma_block":
        return ("BK_MAGMA_BLOCK", 0, "ROT1165_NONE")
    if name == "minecraft:stone":
        return ("BK_STONE", 0, "ROT1165_NONE")
    if name == "minecraft:stone_bricks":
        return ("BK_STONE_BRICKS", 0, "ROT1165_NONE")
    if name == "minecraft:mossy_stone_bricks":
        return ("BK_MOSSY_STONE_BRICKS", 1, "ROT1165_NONE")
    if name == "minecraft:cracked_stone_bricks":
        return ("BK_CRACKED_STONE_BRICKS", 2, "ROT1165_NONE")
    if name == "minecraft:chiseled_stone_bricks":
        return ("BK_CHISELED_STONE_BRICKS", 3, "ROT1165_NONE")
    if name == "minecraft:stone_brick_stairs":
        m = STAIR_DIR[props.get("facing", "north")] | (4 if props.get("half") == "top" else 0)
        return ("BK_STONE_BRICK_STAIRS", m, "ROT1165_STAIR")
    if name == "minecraft:stone_brick_slab":
        t = props.get("type", "bottom")
        if t == "double":
            return ("BK_STONE_BRICK_DOUBLE_SLAB", 5, "ROT1165_NONE")
        return ("BK_STONE_BRICK_SLAB", 5 | (8 if t == "top" else 0), "ROT1165_NONE")
    if name in ("minecraft:stone_slab", "minecraft:smooth_stone_slab"):
        t = props.get("type", "bottom")
        if t == "double":
            return ("BK_STONE_DOUBLE_SLAB", 0, "ROT1165_NONE")
        return ("BK_STONE_SLAB", 0 | (8 if t == "top" else 0), "ROT1165_NONE")
    if name == "minecraft:stone_brick_wall":
        return ("BK_STONE_BRICK_WALL", 0, "ROT1165_NONE")
    if name == "minecraft:iron_bars":
        return ("BK_IRON_BARS", 0, "ROT1165_NONE")
    if name == "minecraft:chest":
        m = CHEST_DIR[props.get("facing", "north")]
        return ("BK_CHEST", m, "ROT1165_CHEST")
    if name == "minecraft:blackstone":
        return ("BK_BLACKSTONE", 0, "ROT1165_NONE")
    if name == "minecraft:polished_blackstone":
        return ("BK_POLISHED_BLACKSTONE", 0, "ROT1165_NONE")
    if name == "minecraft:polished_blackstone_bricks":
        return ("BK_POLISHED_BLACKSTONE_BRICKS", 0, "ROT1165_NONE")
    if name == "minecraft:cracked_polished_blackstone_bricks":
        return ("BK_CRACKED_POLISHED_BLACKSTONE_BRICKS", 0, "ROT1165_NONE")
    if name == "minecraft:chiseled_polished_blackstone":
        return ("BK_CHISELED_POLISHED_BLACKSTONE", 0, "ROT1165_NONE")
    if name == "minecraft:gilded_blackstone":
        return ("BK_GILDED_BLACKSTONE", 0, "ROT1165_NONE")
    if name == "minecraft:blackstone_stairs":
        m = STAIR_DIR[props.get("facing", "north")] | (4 if props.get("half") == "top" else 0)
        return ("BK_BLACKSTONE_STAIRS", m, "ROT1165_STAIR")
    if name == "minecraft:polished_blackstone_brick_stairs":
        m = STAIR_DIR[props.get("facing", "north")] | (4 if props.get("half") == "top" else 0)
        return ("BK_POLISHED_BLACKSTONE_BRICK_STAIRS", m, "ROT1165_STAIR")
    if name == "minecraft:blackstone_slab":
        t = props.get("type", "bottom")
        if t == "double":
            return ("BK_BLACKSTONE_DOUBLE_SLAB", 0, "ROT1165_NONE")
        return ("BK_BLACKSTONE_SLAB", 8 if t == "top" else 0, "ROT1165_NONE")
    if name == "minecraft:blackstone_wall":
        return ("BK_BLACKSTONE_WALL", 0, "ROT1165_NONE")
    if name == "minecraft:basalt":
        return ("BK_BASALT", 0, "ROT1165_NONE")
    if name == "minecraft:polished_basalt":
        return ("BK_POLISHED_BASALT", 0, "ROT1165_NONE")
    if name == "minecraft:quartz_block":
        return ("BK_QUARTZ_BLOCK", 0, "ROT1165_NONE")
    if name == "minecraft:smooth_quartz":
        return ("BK_SMOOTH_QUARTZ", 0, "ROT1165_NONE")
    if name == "minecraft:smooth_quartz_slab":
        t = props.get("type", "bottom")
        if t == "double":
            return ("BK_SMOOTH_QUARTZ_DOUBLE_SLAB", 0, "ROT1165_NONE")
        return ("BK_SMOOTH_QUARTZ_SLAB", 8 if t == "top" else 0, "ROT1165_NONE")
    if name == "minecraft:glowstone":
        return ("BK_GLOWSTONE", 0, "ROT1165_NONE")
    if name == "minecraft:soul_sand":
        return ("BK_SOUL_SAND", 0, "ROT1165_NONE")
    if name == "minecraft:nether_wart":
        return ("BK_NETHER_WART", int(props.get("age", "0")), "ROT1165_NONE")
    if name == "minecraft:fire":
        return ("BK_FIRE", int(props.get("age", "0")), "ROT1165_NONE")
    if name == "minecraft:lantern":
        return ("BK_LANTERN", 1 if props.get("hanging") == "true" else 0, "ROT1165_NONE")
    if name == "minecraft:chain":
        return ("BK_CHAIN", CHAIN_AXIS[props.get("axis", "y")], "ROT1165_CHAIN_AXIS")
    if name == "minecraft:spawner":
        return ("BK_SPAWNER_MAGMA", 0, "ROT1165_NONE")
    raise ValueError(f"Unmapped blockstate: {name} {props}")


def encode_rle(grid):
    out = bytearray()
    i = 0
    n = len(grid)
    while i < n:
        v = grid[i]
        assert 0 <= v < 128, f"Palette overflow: {v}"
        j = i + 1
        while j < n and grid[j] == v and (j - i) < 257:
            j += 1
        run = j - i
        if run == 1:
            out.append(v)
        else:
            out.append(v | 0x80)
            out.append(run - 2)
        i = j
    return out


def format_byte_array(data: bytes, indent="    ", per_line=20):
    lines = []
    for i in range(0, len(data), per_line):
        chunk = data[i : i + per_line]
        lines.append(indent + ", ".join(str(b) for b in chunk) + ",")
    return "\n".join(lines)


def parse_orientation(orient: str):
    front, top = orient.split("_", 1)
    return DIR_MAP[front], DIR_MAP[top]


def parse_bastion_pools():
    """Parses the 6 Bastion*.java pool definitions into ordered pools & template list."""
    pools = []  # list of (pool_name, [(template_rel, proc_enum, weight)])
    pool_order = [
        "BastionPieces.java",
        "BastionHousingUnitsPools.java",
        "BastionHoglinStablePools.java",
        "BastionTreasureRoomPools.java",
        "BastionBridgePools.java",
        "BastionSharedPools.java",
    ]
    for fname in pool_order:
        txt = open(os.path.join(POOLS_DIR, fname), encoding="utf-8").read()
        # Split on new StructureTemplatePool(
        parts = txt.split("new StructureTemplatePool(")[1:]
        for part in parts:
            rl = re.findall(r'new ResourceLocation\("([^"]+)"\)', part)
            assert len(rl) >= 2, f"Bad pool in {fname}"
            pool_name = "minecraft:" + rl[0]
            entries = []
            # Pair.of(StructurePoolElement.single("path"[, ProcessorLists.PROC]), weight)
            for m in re.finditer(
                r'Pair\.of\(\s*StructurePoolElement\.single\("([^"]+)"(?:\s*,\s*ProcessorLists\.([A-Z0-9_]+))?\)\s*,\s*(\d+)\s*\)',
                part,
            ):
                tpl = m.group(1)
                proc = PROCESSOR_MAP[m.group(2) if m.group(2) else "EMPTY"]
                weight = int(m.group(3))
                entries.append((tpl, proc, weight))
            assert entries, f"Empty pool {pool_name} in {fname}"
            pools.append((pool_name, entries))
    return pools


def build_dataset(zf, template_rel_list, pool_name_to_id=None, collect_jigsaws=False):
    palette = [("BK_VOID", 0, "ROT1165_NONE")]
    pal_index = {palette[0]: 0}
    rle_blob = bytearray()
    templates = []
    chests = []
    jigsaws = []
    entities = []
    jigsaw_names = {}

    def intern_jname(s: str):
        if s not in jigsaw_names:
            jigsaw_names[s] = len(jigsaw_names)
        return jigsaw_names[s]

    def get_state_idx(triple):
        if triple not in pal_index:
            pal_index[triple] = len(palette)
            palette.append(triple)
        return pal_index[triple]

    for rel in template_rel_list:
        nbt_path = f"data/minecraft/structures/{rel}.nbt"
        nbt = read_nbt(zf.read(nbt_path))
        sx, sy, sz = nbt["size"]
        pal = nbt["palette"]
        grid = [0] * (sx * sy * sz)
        chest_start = len(chests)
        jigsaw_start = len(jigsaws)
        entity_start = len(entities)

        for b in nbt["blocks"]:
            px, py, pz = b["pos"]
            p = pal[b["state"]]
            bname = p["Name"]
            props = p.get("Properties", {})
            bnbt = b.get("nbt")

            if bname == "minecraft:jigsaw":
                final_str = bnbt.get("final_state", "minecraft:air") if bnbt else "minecraft:air"
                fname, fprops = parse_block_string(final_str)
                triple = map_state(fname, fprops)
                grid[(py * sz + pz) * sx + px] = get_state_idx(triple)
                if collect_jigsaws and bnbt:
                    front_dir, top_dir = parse_orientation(props.get("orientation", "north_up"))
                    joint_str = bnbt.get("joint", "")
                    if joint_str == "rollable":
                        joint_type = 1
                    elif joint_str == "aligned":
                        joint_type = 0
                    else:
                        joint_type = 0 if front_dir >= 2 else 1
                    pool_str = bnbt.get("pool", "minecraft:empty")
                    pool_id = 255 if pool_str == "minecraft:empty" else pool_name_to_id[pool_str]
                    name_id = intern_jname(bnbt.get("name", "minecraft:empty"))
                    target_id = intern_jname(bnbt.get("target", "minecraft:empty"))
                    jigsaws.append((px, py, pz, front_dir, top_dir, joint_type, pool_id, name_id, target_id))
            else:
                triple = map_state(bname, props)
                grid[(py * sz + pz) * sx + px] = get_state_idx(triple)
                if bname == "minecraft:chest" and bnbt and "LootTable" in bnbt:
                    chests.append((px, py, pz, LOOT_TABLE_MAP[bnbt["LootTable"]]))

        for e in nbt.get("entities", []):
            bp = e.get("blockPos", [0, 0, 0])
            enbt = e.get("nbt", {})
            eid = enbt.get("id", "")
            if eid == "minecraft:piglin":
                hand = enbt.get("HandItems", [])
                main_id = hand[0].get("id", "") if hand else ""
                ekind = "ENT1165_PIGLIN_CROSSBOW" if main_id == "minecraft:crossbow" else "ENT1165_PIGLIN_SWORD"
            elif eid == "minecraft:piglin_brute":
                ekind = "ENT1165_PIGLIN_BRUTE"
            elif eid == "minecraft:hoglin":
                ekind = "ENT1165_HOGLIN"
            else:
                raise ValueError(f"Unknown template entity {eid} in {rel}")
            entities.append((bp[0], bp[1], bp[2], ekind))

        rle_offset = len(rle_blob)
        rle = encode_rle(grid)
        rle_blob.extend(rle)
        templates.append(
            dict(
                rel=rel,
                sx=sx,
                sy=sy,
                sz=sz,
                rle_offset=rle_offset,
                rle_len=len(rle),
                chest_start=chest_start,
                chest_count=len(chests) - chest_start,
                jigsaw_start=jigsaw_start,
                jigsaw_count=len(jigsaws) - jigsaw_start,
                entity_start=entity_start,
                entity_count=len(entities) - entity_start,
            )
        )

    return palette, rle_blob, templates, chests, jigsaws, entities, jigsaw_names


def write_ruined_portal_header(palette, rle_blob, templates, chests):
    with open(OUT_RP, "w", encoding="utf-8", newline="\n") as out:
        out.write("// Generated by tools/make_structures_1165.py from Mojang 1.16.5 client.jar.\n")
        out.write("// 13 ruined_portal NBT templates (10 normal + 3 giant), RLE-compressed.\n")
        out.write("#pragma once\n\n")
        out.write('#include "StructureTemplate1165.h"\n\n')
        out.write("namespace Structures1165\n{\n\n")

        out.write(f"static const TemplateState1165 kRuinedPortalPalette[{len(palette)}] = {{\n")
        for bk, meta, rk in palette:
            out.write(f"    {{ {bk}, {meta}, {rk} }},\n")
        out.write("};\n\n")

        out.write(f"static const TemplateChest1165 kRuinedPortalChests[{len(chests)}] = {{\n")
        for x, y, z, lt in chests:
            out.write(f"    {{ {x}, {y}, {z}, {lt} }},\n")
        out.write("};\n\n")

        out.write(f"static const TemplateDesc1165 kRuinedPortalTemplates[{len(templates)}] = {{\n")
        for t in templates:
            out.write(
                f"    {{ {t['sx']}, {t['sy']}, {t['sz']}, {t['rle_offset']}u, {t['rle_len']}u, "
                f"{t['chest_start']}u, {t['chest_count']}u, 0u, 0u, 0u, 0u }}, // {t['rel']}\n"
            )
        out.write("};\n\n")

        out.write(f"static const std::uint8_t kRuinedPortalRle[{len(rle_blob)}] = {{\n")
        out.write(format_byte_array(rle_blob) + "\n")
        out.write("};\n\n")
        out.write("} // namespace Structures1165\n")


def write_bastion_header(palette, rle_blob, templates, chests, jigsaws, entities, pools, tpl_to_id):
    pool_entries = []
    pool_descs = []
    for pname, entries in pools:
        start = len(pool_entries)
        for tpl, proc, weight in entries:
            pool_entries.append((tpl_to_id[tpl], proc, weight))
        pool_descs.append((pname, start, len(entries)))

    with open(OUT_BASTION, "w", encoding="utf-8", newline="\n") as out:
        out.write("// Generated by tools/make_structures_1165.py from Mojang 1.16.5 client.jar\n")
        out.write("// and Bastion*Pools.java. 167 bastion NBT templates + 60 jigsaw pools.\n")
        out.write("#pragma once\n\n")
        out.write('#include "StructureTemplate1165.h"\n\n')
        out.write("namespace Structures1165\n{\n\n")

        out.write(f"static const TemplateState1165 kBastionPalette[{len(palette)}] = {{\n")
        for bk, meta, rk in palette:
            out.write(f"    {{ {bk}, {meta}, {rk} }},\n")
        out.write("};\n\n")

        out.write(f"static const TemplateChest1165 kBastionChests[{len(chests)}] = {{\n")
        for x, y, z, lt in chests:
            out.write(f"    {{ {x}, {y}, {z}, {lt} }},\n")
        out.write("};\n\n")

        out.write(f"static const TemplateJigsaw1165 kBastionJigsaws[{len(jigsaws)}] = {{\n")
        for j in jigsaws:
            out.write(
                f"    {{ {j[0]}, {j[1]}, {j[2]}, {j[3]}, {j[4]}, {j[5]}, {j[6]}, {j[7]}, {j[8]} }},\n"
            )
        out.write("};\n\n")

        out.write(f"static const TemplateEntity1165 kBastionEntities[{len(entities)}] = {{\n")
        for x, y, z, ek in entities:
            out.write(f"    {{ {x}, {y}, {z}, {ek} }},\n")
        out.write("};\n\n")

        out.write(f"static const TemplateDesc1165 kBastionTemplates[{len(templates)}] = {{\n")
        for t in templates:
            out.write(
                f"    {{ {t['sx']}, {t['sy']}, {t['sz']}, {t['rle_offset']}u, {t['rle_len']}u, "
                f"{t['chest_start']}u, {t['chest_count']}u, "
                f"{t['jigsaw_start']}u, {t['jigsaw_count']}u, "
                f"{t['entity_start']}u, {t['entity_count']}u }}, // {t['rel']}\n"
            )
        out.write("};\n\n")

        out.write(f"static const BastionPoolEntry1165 kBastionPoolEntries[{len(pool_entries)}] = {{\n")
        for tid, proc, w in pool_entries:
            out.write(f"    {{ {tid}u, {proc}, {w}u }},\n")
        out.write("};\n\n")

        out.write(f"static const BastionPool1165 kBastionPools[{len(pool_descs)}] = {{\n")
        for pname, start, cnt in pool_descs:
            out.write(f"    {{ {start}u, {cnt}u }}, // {pname}\n")
        out.write("};\n\n")

        out.write(f"static const std::uint8_t kBastionRle[{len(rle_blob)}] = {{\n")
        out.write(format_byte_array(rle_blob) + "\n")
        out.write("};\n\n")
        out.write("} // namespace Structures1165\n")


def main():
    zf = zipfile.ZipFile(JAR_PATH)

    # 1. Ruined portals: 10 normal (0..9) + 3 giant (10..12), exact RuinedPortalFeature order.
    rp_list = [f"ruined_portal/portal_{i}" for i in range(1, 11)] + [
        f"ruined_portal/giant_portal_{i}" for i in range(1, 4)
    ]
    rp_pal, rp_rle, rp_tpls, rp_chests, _, _, _ = build_dataset(zf, rp_list)
    write_ruined_portal_header(rp_pal, rp_rle, rp_tpls, rp_chests)
    rp_total = len(rp_rle) + len(rp_pal) * 3 + len(rp_chests) * 4 + len(rp_tpls) * 20
    print(
        f"Ruined portals: {len(rp_tpls)} templates, {len(rp_pal)} states, {len(rp_chests)} chests, "
        f"RLE={len(rp_rle)/1024:.2f} KB, total~{rp_total/1024:.2f} KB"
    )

    # 2. Bastions: 60 pools, 167 templates.
    pools = parse_bastion_pools()
    pool_name_to_id = {pname: idx for idx, (pname, _) in enumerate(pools)}
    assert pool_name_to_id["minecraft:bastion/starts"] == 0

    bs_set = sorted({tpl for _, entries in pools for tpl, _, _ in entries})
    tpl_to_id = {tpl: idx for idx, tpl in enumerate(bs_set)}
    bs_pal, bs_rle, bs_tpls, bs_chests, bs_jigsaws, bs_ents, jnames = build_dataset(
        zf, bs_set, pool_name_to_id=pool_name_to_id, collect_jigsaws=True
    )
    write_bastion_header(bs_pal, bs_rle, bs_tpls, bs_chests, bs_jigsaws, bs_ents, pools, tpl_to_id)
    bs_total = (
        len(bs_rle)
        + len(bs_pal) * 3
        + len(bs_chests) * 4
        + len(bs_jigsaws) * 9
        + len(bs_ents) * 4
        + len(bs_tpls) * 20
        + sum(len(e) for _, e in pools) * 3
        + len(pools) * 4
    )
    print(
        f"Bastions: {len(bs_tpls)} templates, {len(pools)} pools, {len(bs_pal)} states, "
        f"{len(bs_jigsaws)} jigsaws ({len(jnames)} names), {len(bs_chests)} chests, {len(bs_ents)} entities, "
        f"RLE={len(bs_rle)/1024:.2f} KB, total~{bs_total/1024:.2f} KB"
    )


if __name__ == "__main__":
    main()
