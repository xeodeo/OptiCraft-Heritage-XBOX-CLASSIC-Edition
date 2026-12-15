#!/usr/bin/env python3
"""Rebuild OptiCraft 1.5.2 .ocproto tables to use native 1.5.2 blocks (1..158),
NewFeatures blocks (516..923), and native 1.5.2 / NewFeatures items.

Erluza's upstream .ocproto tables target 1.2.5 (blocks 1..124 + erluza custom IDs
125..355 and 2000..2246). In OptiCraft 1.5.2:
  - IDs 1..158 are real vanilla 1.5.2 blocks (so erluza's 125..141 beds/tinted glass
    collided with 1.5.2 wood slabs, cocoa, stairs, walls, flower pots, carrots...).
  - IDs 516..923 are our 408 NewFeatures blocks (remapped contiguously from erluza's
    kNewFeatureDefs in NewFeaturesData.h).
  - Any ID outside native blocks fell back to stone (1:0) in OcProtoTable::mapBlockState.

This script rewrites block state mappings (and item mappings when items.json is given)
only for block/item names we can map cleanly onto 1.5.2 vanilla or NewFeatures with
exact metadata, preserves erluza's existing mapping when it is already a valid 1.2.5
block we don't improve, and remaps any remaining erluza custom ID or invalid ID so
0 states ever point to a non-existent block ID.

Usage:
  python -I scripts/proto/make_ocproto_152.py --all --data-dir "<buzon>/192-datos"
  python -I scripts/proto/make_ocproto_152.py --table resources/proto/java_776.ocproto \\
      --blocks "<buzon>/192-datos/blocks-26.2-report.json" [--items ...] [--dry-run]
"""

import argparse
import json
import os
import re
import struct
import sys
from collections import Counter, defaultdict

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
NF_HEADER_DEFAULT = os.path.join(REPO_ROOT, "src", "net", "minecraft", "src", "NewFeaturesData.h")
PROTO_DIR_DEFAULT = os.path.join(REPO_ROOT, "resources", "proto")

# Protocol ID -> (blocks filename in data_dir, optional items filename in data_dir)
PROTO_DATA_FILES = {
    393: ("blocks-1.13.json", "items-1.13.json"),
    404: ("blocks-1.13.2.json", "items-1.13.2.json"),
    477: ("blocks-1.14.4.json", "items-1.14.4.json"),
    573: ("blocks-1.15.2.json", "items-1.15.2.json"),
    735: ("blocks-1.16.1.json", "items-1.16.1.json"),
    751: ("blocks-1.16.2.json", "items-1.16.2.json"),
    755: ("blocks-1.17.json", "items-1.17.json"),
    757: ("blocks-1.18.json", "items-1.18.json"),
    759: ("blocks-1.19.json", "items-1.19.json"),
    761: ("blocks-1.19.3.json", "items-1.19.3.json"),
    762: ("blocks-1.19.4.json", "items-1.19.4.json"),
    763: ("blocks-1.20.json", "items-1.20.json"),
    764: ("blocks-1.20.2.json", "items-1.20.2.json"),
    765: ("blocks-1.20.3.json", "items-1.20.3.json"),
    766: ("blocks-1.20.5.json", "items-1.20.5.json"),
    767: ("blocks-1.21.1.json", "items-1.21.1.json"),
    768: ("blocks-1.21.3.json", "items-1.21.3.json"),
    769: ("blocks-1.21.4.json", "items-1.21.4.json"),
    770: ("blocks-1.21.5.json", "items-1.21.5.json"),
    771: ("blocks-1.21.6.json", "items-1.21.6.json"),
    772: ("blocks-1.21.8.json", "items-1.21.8.json"),
    773: ("blocks-1.21.9.json", "items-1.21.9.json"),
    774: ("blocks-1.21.11.json", "items-1.21.11.json"),
    775: ("blocks-26.1.json", "items-26.1.json"),
    776: ("blocks-26.2-report.json", None),
    777: ("blocks-26.3-report.json", "items-26.3.json"),
}

# Direction tables verified against wt-agy-escudo Block*.cpp
STAIRS_FACING = {"east": 0, "west": 1, "south": 2, "north": 3}
BED_FACING = {"south": 0, "west": 1, "north": 2, "east": 3}
COCOA_FACING = {"south": 0, "west": 1, "north": 2, "east": 3}
ANVIL_FACING = {"south": 0, "west": 1, "north": 2, "east": 3}
LOGIC_FACING = {"south": 0, "west": 1, "north": 2, "east": 3}
HOOK_FACING = {"south": 0, "west": 1, "north": 2, "east": 3}
WALL_SIGN_FACING = {"north": 2, "south": 3, "west": 4, "east": 5}
CHEST_FACING = {"north": 2, "south": 3, "west": 4, "east": 5}
WALL_SKULL_FACING = {"north": 2, "south": 3, "west": 4, "east": 5}
HOPPER_FACING = {"down": 0, "north": 2, "south": 3, "west": 4, "east": 5}
DISPENSER_FACING = {"down": 0, "up": 1, "north": 2, "south": 3, "west": 4, "east": 5}
TRAPDOOR_FACING = {"north": 0, "south": 1, "west": 2, "east": 3}
DOOR_FACING = {"east": 0, "south": 1, "west": 2, "north": 3}
FENCE_GATE_FACING = {"south": 0, "west": 1, "north": 2, "east": 3}
LOG_AXIS = {"y": 0, "x": 4, "z": 8}
BUTTON_WALL_FACING = {"east": 1, "west": 2, "south": 3, "north": 4}
RAIL_SHAPE = {
    "north_south": 0,
    "east_west": 1,
    "ascending_east": 2,
    "ascending_west": 3,
    "ascending_north": 4,
    "ascending_south": 5,
}
QUARTZ_PILLAR_AXIS = {"y": 2, "x": 3, "z": 4}
CHAIN_AXIS = {"y": 0, "x": 1, "z": 2}

# Vanilla 1.5.2 stairs (IDs 1..158)
VANILLA_STAIRS = {
    "oak_stairs": 53,
    "cobblestone_stairs": 67,
    "brick_stairs": 108,
    "stone_brick_stairs": 109,
    "nether_brick_stairs": 114,
    "sandstone_stairs": 128,
    "spruce_stairs": 134,
    "birch_stairs": 135,
    "jungle_stairs": 136,
    "quartz_stairs": 156,
}

# Vanilla 1.5.2 wooden slabs (single 126, double 125)
VANILLA_WOOD_SLABS = {
    "oak_slab": 0,
    "spruce_slab": 1,
    "birch_slab": 2,
    "jungle_slab": 3,
}

# Vanilla 1.5.2 logs with axis orientation (BlockLog.cpp:58-71: y=0, x=4, z=8)
VANILLA_WOOD_LOGS = {
    "oak_log": 0,
    "spruce_log": 1,
    "birch_log": 2,
    "jungle_log": 3,
}

# Modern wooden slabs without a dedicated NewFeatures slab block -> closest-tone 1.5.2 wood slab
# (preserves bottom / top | 8 / double 125 instead of erluza's static petrified 44:2).
FALLBACK_WOOD_SLABS = {
    "dark_oak_slab": 1,        # spruce (dark)
    "acacia_slab": 3,          # jungle (warm/orange)
    "mangrove_slab": 3,        # jungle (warm/reddish)
    "cherry_slab": 2,          # birch (light)
    "pale_oak_slab": 2,        # birch (pale)
    "bamboo_slab": 2,          # birch (light/yellowish)
    "bamboo_mosaic_slab": 2,   # birch (light/yellowish)
}

# Vanilla 1.5.2 stone/quartz slabs (single 44, double 43)
VANILLA_STONE_SLABS = {
    "smooth_stone_slab": 0,
    "stone_slab": 0,
    "sandstone_slab": 1,
    "petrified_oak_slab": 2,
    "cobblestone_slab": 3,
    "brick_slab": 4,
    "stone_brick_slab": 5,
    "nether_brick_slab": 6,
    "quartz_slab": 7,
}

# Vanilla 1.5.2 simple static blocks (name -> (id, meta))
VANILLA_STATIC_BLOCKS = {
    "cobblestone_wall": (139, 0),
    "mossy_cobblestone_wall": (139, 1),
    "emerald_ore": (129, 0),
    "emerald_block": (133, 0),
    "quartz_block": (155, 0),
    "chiseled_quartz_block": (155, 1),
    "nether_quartz_ore": (153, 0),
    "redstone_block": (152, 0),
    "beacon": (138, 0),
    "command_block": (137, 0),
    "repeating_command_block": (137, 0),
    "chain_command_block": (137, 0),
    "flower_pot": (140, 0),
    "stone_bricks": (98, 0),
    "mossy_stone_bricks": (98, 1),
    "cracked_stone_bricks": (98, 2),
    "chiseled_stone_bricks": (98, 3),
    "sandstone": (24, 0),
    "chiseled_sandstone": (24, 1),
    "cut_sandstone": (24, 2),
    "smooth_sandstone": (24, 2),
    # Preserve & extend scripts/proto/fix_ocproto_plants.py (1.21.5+ ground plants)
    "bush": (31, 1),
    "leaf_litter": (0, 0),
    "wildflowers": (37, 0),
    "pink_petals": (38, 0),
    "small_dripleaf": (31, 2),
    "mangrove_propagule": (6, 0),
    "firefly_bush": (31, 1),
    "short_dry_grass": (31, 1),
    "tall_dry_grass": (31, 1),
    "cactus_flower": (38, 0),
    "big_dripleaf": (31, 2),
    "big_dripleaf_stem": (31, 2),
}

# BlockFlowerPot.cpp:118-132 potted plant metadata
POTTED_META = {
    "potted_poppy": 1,
    "potted_dandelion": 2,
    "potted_oak_sapling": 3,
    "potted_spruce_sapling": 4,
    "potted_birch_sapling": 5,
    "potted_jungle_sapling": 6,
    "potted_red_mushroom": 7,
    "potted_brown_mushroom": 8,
    "potted_cactus": 9,
    "potted_dead_bush": 10,
    "potted_fern": 11,
}

FLOOR_SKULLS = {
    "skeleton_skull", "wither_skeleton_skull", "zombie_head",
    "player_head", "creeper_head", "dragon_head", "piglin_head",
}
WALL_SKULLS = {
    "skeleton_wall_skull", "wither_skeleton_wall_skull", "zombie_wall_head",
    "player_wall_head", "creeper_wall_head", "dragon_wall_head", "piglin_wall_head",
}

# Vanilla 1.5.2 explicit item mappings (modern item name -> (nativeId, damage))
VANILLA_152_ITEMS = {
    "writable_book": (386, 0),
    "written_book": (387, 0),
    "emerald": (388, 0),
    "item_frame": (389, 0),
    "glow_item_frame": (389, 0),
    "flower_pot": (390, 0),
    "carrot": (391, 0),
    "potato": (392, 0),
    "baked_potato": (393, 0),
    "poisonous_potato": (394, 0),
    "map": (395, 0),
    "filled_map": (358, 0),
    "golden_carrot": (396, 0),
    "skeleton_skull": (397, 0),
    "wither_skeleton_skull": (397, 1),
    "zombie_head": (397, 2),
    "player_head": (397, 3),
    "creeper_head": (397, 4),
    "dragon_head": (397, 0),
    "piglin_head": (397, 0),
    "carrot_on_a_stick": (398, 0),
    "nether_star": (399, 0),
    "pumpkin_pie": (400, 0),
    "firework_rocket": (401, 0),
    "firework_star": (402, 0),
    "enchanted_book": (403, 0),
    "comparator": (404, 0),
    "nether_brick": (405, 0),
    "quartz": (406, 0),
    "tnt_minecart": (407, 0),
    "hopper_minecart": (408, 0),
    "music_disc_wait": (2267, 0),
    # 1.5.2 block items
    "oak_slab": (126, 0),
    "spruce_slab": (126, 1),
    "birch_slab": (126, 2),
    "jungle_slab": (126, 3),
    "nether_brick_slab": (44, 6),
    "quartz_slab": (44, 7),
    "sandstone_stairs": (128, 0),
    "emerald_ore": (129, 0),
    "ender_chest": (130, 0),
    "tripwire_hook": (131, 0),
    "emerald_block": (133, 0),
    "spruce_stairs": (134, 0),
    "birch_stairs": (135, 0),
    "jungle_stairs": (136, 0),
    "command_block": (137, 0),
    "repeating_command_block": (137, 0),
    "chain_command_block": (137, 0),
    "beacon": (138, 0),
    "cobblestone_wall": (139, 0),
    "mossy_cobblestone_wall": (139, 1),
    "oak_button": (143, 0),
    "anvil": (145, 0),
    "chipped_anvil": (145, 1),
    "damaged_anvil": (145, 2),
    "trapped_chest": (146, 0),
    "light_weighted_pressure_plate": (147, 0),
    "heavy_weighted_pressure_plate": (148, 0),
    "daylight_detector": (151, 0),
    "redstone_block": (152, 0),
    "nether_quartz_ore": (153, 0),
    "hopper": (154, 0),
    "quartz_block": (155, 0),
    "chiseled_quartz_block": (155, 1),
    "quartz_pillar": (155, 2),
    "quartz_stairs": (156, 0),
    "activator_rail": (157, 0),
    "dropper": (158, 0),
    "red_bed": (355, 0),
    "oak_sign": (323, 0),
    "stone_bricks": (98, 0),
    "mossy_stone_bricks": (98, 1),
    "cracked_stone_bricks": (98, 2),
    "chiseled_stone_bricks": (98, 3),
    "cut_sandstone": (24, 2),
    "smooth_sandstone": (24, 2),
    # Mojang 1.16.5 items (NewFeature1165Items.h:26-34)
    "music_disc_pigstep": (2354, 0),
    "spectral_arrow": (2355, 0),
    "crossbow": (2356, 0),
    "shield": (2357, 0),
    "warped_fungus_on_a_stick": (2358, 0),
}


class NewFeaturesCatalog:
    def __init__(self, header_path):
        txt = open(header_path, encoding="utf-8").read()
        m = re.search(r"kNewFeatureDefs\[\]\s*=\s*\{(.*?)\};", txt, re.S)
        if not m:
            raise RuntimeError("Could not parse kNewFeatureDefs from " + header_path)

        self.defs = []
        self.by_key = {}
        self.by_erluza_id = {}
        self.by_bid = {}
        for line in m.group(1).splitlines():
            line = line.strip()
            if not line.startswith("{"):
                continue
            rm = re.match(
                r"\{\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,"
                r"\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,"
                r"\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*[^,]+,\s*[^,]+,\s*[^,]+,\s*\"([^\"]+)\"",
                line,
            )
            if not rm:
                continue
            idx = len(self.defs)
            d = {
                "idx": idx,
                "bid": 516 + idx,
                "erluza_id": int(rm.group(1)),
                "kind": int(rm.group(5)),
                "material": int(rm.group(6)),
                "itemId": int(rm.group(8)),
                "variant": int(rm.group(9)),
                "key": rm.group(11),
            }
            self.defs.append(d)
            self.by_key[d["key"]] = d
            self.by_erluza_id[d["erluza_id"]] = d
            self.by_bid[d["bid"]] = d

        # StairDisplay mapping (erluza 166..169 -> native 512..515)
        self.erluza_stair_display = {166: 512, 167: 513, 168: 514, 169: 515}

        # Double slabs: single_key -> double_def
        self.double_slabs = {}
        for d in self.defs:
            if d["kind"] == 10 and d["key"].endswith("_double"):
                self.double_slabs[d["key"][:-len("_double")]] = d

        # Bed & Sign items (2300..2327, raw 2044..2071)
        m_items = re.search(r"kNewFeatureItemDefs\[\]\s*=\s*\{(.*?)\};", txt, re.S)
        self.bed_sign_items = {}          # key -> native shifted id (2300..2327)
        self.erluza_bed_sign_raw = {}     # erluza raw id (2000..2027) -> native shifted id
        if m_items:
            idx = 0
            for line in m_items.group(1).splitlines():
                rm = re.match(r"\s*\{\s*(\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*\"([^\"]+)\"", line)
                if not rm:
                    continue
                erluza_raw = int(rm.group(1))
                key = rm.group(6)
                native_id = 2300 + idx
                self.bed_sign_items[key] = native_id
                self.erluza_bed_sign_raw[erluza_raw] = native_id
                idx += 1

        # Craft/tool/armor/spear items (2328..2353)
        m_craft = re.search(r"kNewFeatureCraftItemDefs\[\]\s*=\s*\{(.*?)\};", txt, re.S)
        self.craft_items = {}             # key -> native shifted id (2328..2353)
        self.erluza_craft_raw = {}        # erluza raw id (2030..2055) -> native shifted id
        if m_craft:
            idx = 0
            for line in m_craft.group(1).splitlines():
                rm = re.match(r"\s*\{\s*(\d+)\s*,\s*\d+\s*,\s*\d+\s*,\s*\d+\s*,\s*\"([^\"]+)\"", line)
                if not rm:
                    continue
                erluza_raw = int(rm.group(1))
                key = rm.group(2)
                native_id = 2328 + idx
                self.craft_items[key] = native_id
                self.erluza_craft_raw[erluza_raw] = native_id
                idx += 1

        # Build modern block name -> NF def lookup (including aliases)
        self.modern_block_to_nf = {}
        for d in self.defs:
            k = d["key"]
            if d["kind"] == 4 and k.startswith("bed_"):
                color = k[4:]
                self.modern_block_to_nf[f"{color}_bed"] = d
            elif d["kind"] == 5 and k.startswith("sign_"):
                wood = k[5:]
                self.modern_block_to_nf[f"{wood}_sign"] = d
            elif d["kind"] == 6 and k.startswith("sign_") and k.endswith("_wall"):
                wood = k[5:-5]
                self.modern_block_to_nf[f"{wood}_wall_sign"] = d
            elif d["kind"] == 10:
                continue  # handled through single slab (kind 9)
            else:
                self.modern_block_to_nf[k] = d

        # Explicit modern aliases for NewFeatures blocks
        if "chain" in self.by_key:
            self.modern_block_to_nf["iron_chain"] = self.by_key["chain"]  # 1.21.9+ rename
        if "soul_torch" in self.by_key:
            self.modern_block_to_nf["soul_wall_torch"] = self.by_key["soul_torch"]
        if "deepslate" in self.by_key:
            self.modern_block_to_nf["infested_deepslate"] = self.by_key["deepslate"]
        if "amethyst_block" in self.by_key:
            self.modern_block_to_nf["budding_amethyst"] = self.by_key["amethyst_block"]
        if "yellow_stained_glass" in self.by_key:
            self.modern_block_to_nf["honey_block"] = self.by_key["yellow_stained_glass"]
        if "quartz_block" in self.by_key:
            pass  # quartz_block stays vanilla 155:0
        if "smooth_quartz" in self.by_key:
            self.modern_block_to_nf["smooth_quartz"] = self.by_key["smooth_quartz"]
        if "magma_block" in self.by_key:
            self.modern_block_to_nf["magma_block"] = self.by_key["magma_block"]
        if "nether_wart_block" in self.by_key:
            self.modern_block_to_nf["nether_wart_block"] = self.by_key["nether_wart_block"]

        # Valid native item IDs
        self.valid_item_ids = set(range(1, 159)) | set(range(256, 409)) | {422}
        self.valid_item_ids |= set(range(512, 516))
        for d in self.defs:
            if d["kind"] <= 3 or d["kind"] == 8 or d["kind"] == 9 or (11 <= d["kind"] <= 17):
                self.valid_item_ids.add(d["bid"])
        self.valid_item_ids |= set(range(2256, 2268))
        self.valid_item_ids |= set(range(2300, 2359))

    def valid_block_id(self, bid):
        return (0 <= bid <= 158) or (516 <= bid <= 516 + len(self.defs) - 1)

    def lookup_nf_block(self, name):
        if name in self.modern_block_to_nf:
            return self.modern_block_to_nf[name]
        # Waxed copper variants -> unwaxed NewFeatures copper block/stairs/grate/bulb
        if name.startswith("waxed_"):
            unwaxed = name[6:]
            if unwaxed in self.modern_block_to_nf:
                return self.modern_block_to_nf[unwaxed]
        # Hanging signs of a known wood -> wall/standing sign of that wood
        if name.endswith("_wall_hanging_sign"):
            wood = name[:-len("_wall_hanging_sign")]
            if f"{wood}_wall_sign" in self.modern_block_to_nf:
                return self.modern_block_to_nf[f"{wood}_wall_sign"]
        if name.endswith("_hanging_sign"):
            wood = name[:-len("_hanging_sign")]
            if f"{wood}_sign" in self.modern_block_to_nf:
                return self.modern_block_to_nf[f"{wood}_sign"]
        return None


def button_meta(props):
    face = props.get("face", "wall")
    facing = props.get("facing", "east")
    powered = props.get("powered") == "true"
    side = BUTTON_WALL_FACING.get(facing, 1) if face == "wall" else 1
    return side | (8 if powered else 0)


def map_vanilla_152_block(name, props):
    """Returns (bid, meta) if block maps cleanly to a native 1.5.2 block, else None."""
    if name in VANILLA_STAIRS:
        bid = VANILLA_STAIRS[name]
        meta = STAIRS_FACING.get(props.get("facing", "east"), 0)
        if props.get("half") == "top":
            meta |= 4
        return (bid, meta)

    if name in VANILLA_WOOD_SLABS:
        wood = VANILLA_WOOD_SLABS[name]
        st = props.get("type", "bottom")
        if st == "double":
            return (125, wood)
        return (126, wood | (8 if st == "top" else 0))

    if name in VANILLA_WOOD_LOGS:
        wood = VANILLA_WOOD_LOGS[name]
        return (17, wood | LOG_AXIS.get(props.get("axis", "y"), 0))

    if name in VANILLA_STONE_SLABS:
        sub = VANILLA_STONE_SLABS[name]
        st = props.get("type", "bottom")
        if st == "double":
            return (43, sub)
        return (44, sub | (8 if st == "top" else 0))

    if name in VANILLA_STATIC_BLOCKS:
        return VANILLA_STATIC_BLOCKS[name]

    if name == "quartz_pillar":
        return (155, QUARTZ_PILLAR_AXIS.get(props.get("axis", "y"), 2))

    if name == "carrots":
        age = int(props.get("age", "0"))
        return (141, max(0, min(7, age)))

    if name == "potatoes":
        age = int(props.get("age", "0"))
        return (142, max(0, min(7, age)))

    if name == "cocoa":
        d = COCOA_FACING.get(props.get("facing", "south"), 0)
        age = max(0, min(2, int(props.get("age", "0"))))
        return (127, d | (age << 2))

    if name == "hopper":
        d = HOPPER_FACING.get(props.get("facing", "down"), 0)
        disabled = props.get("enabled") == "false"
        return (154, d | (8 if disabled else 0))

    if name in ("anvil", "chipped_anvil", "damaged_anvil"):
        dmg = 0 if name == "anvil" else (1 if name == "chipped_anvil" else 2)
        d = ANVIL_FACING.get(props.get("facing", "south"), 0)
        return (145, d | (dmg << 2))

    if name == "comparator":
        d = LOGIC_FACING.get(props.get("facing", "south"), 0)
        sub = props.get("mode") == "subtract"
        pw = props.get("powered") == "true"
        bid = 150 if pw else 149
        return (bid, d | (4 if sub else 0) | (8 if pw else 0))

    if name == "repeater":
        d = LOGIC_FACING.get(props.get("facing", "south"), 0)
        delay = max(1, min(4, int(props.get("delay", "1"))))
        pw = props.get("powered") == "true"
        return (94 if pw else 93, d | ((delay - 1) << 2))

    if name == "daylight_detector":
        pw = max(0, min(15, int(props.get("power", "0"))))
        return (151, pw)

    if name == "dropper":
        d = DISPENSER_FACING.get(props.get("facing", "north"), 2)
        trig = props.get("triggered") == "true"
        return (158, d | (8 if trig else 0))

    if name == "dispenser":
        d = DISPENSER_FACING.get(props.get("facing", "north"), 2)
        trig = props.get("triggered") == "true"
        return (23, d | (8 if trig else 0))

    if name == "ender_chest":
        return (130, CHEST_FACING.get(props.get("facing", "north"), 2))

    if name == "trapped_chest":
        return (146, CHEST_FACING.get(props.get("facing", "north"), 2))

    if name == "chest":
        return (54, CHEST_FACING.get(props.get("facing", "north"), 2))

    if name == "tripwire_hook":
        d = HOOK_FACING.get(props.get("facing", "south"), 0)
        att = props.get("attached") == "true"
        pw = props.get("powered") == "true"
        return (131, d | (4 if att else 0) | (8 if pw else 0))

    if name == "tripwire":
        pw = 1 if props.get("powered") == "true" else 0
        att = 4 if props.get("attached") == "true" else 0
        dis = 8 if props.get("disarmed") == "true" else 0
        return (132, pw | att | dis)

    if name.startswith("potted_"):
        if name in POTTED_META:
            return (140, POTTED_META[name])
        if "sapling" in name or "propagule" in name or "bamboo" in name:
            return (140, 3)
        if "fungus" in name or "mushroom" in name:
            return (140, 7 if "crimson" in name or "red" in name else 8)
        if "fern" in name or "azalea" in name or "roots" in name:
            return (140, 11)
        return (140, 1)

    if name in FLOOR_SKULLS:
        return (144, 1)

    if name in WALL_SKULLS:
        return (144, WALL_SKULL_FACING.get(props.get("facing", "north"), 2))

    if name == "light_weighted_pressure_plate":
        return (147, max(0, min(15, int(props.get("power", "0")))))

    if name == "heavy_weighted_pressure_plate":
        return (148, max(0, min(15, int(props.get("power", "0")))))

    if name == "stone_button" or name == "polished_blackstone_button":
        return (77, button_meta(props))

    if name == "oak_button":
        return (143, button_meta(props))

    if name == "activator_rail":
        sh = RAIL_SHAPE.get(props.get("shape", "north_south"), 0)
        pw = 8 if props.get("powered") == "true" else 0
        return (157, sh | pw)

    if name == "powered_rail":
        sh = RAIL_SHAPE.get(props.get("shape", "north_south"), 0)
        pw = 8 if props.get("powered") == "true" else 0
        return (27, sh | pw)

    if name == "detector_rail":
        sh = RAIL_SHAPE.get(props.get("shape", "north_south"), 0)
        pw = 8 if props.get("powered") == "true" else 0
        return (28, sh | pw)

    if name == "redstone_lamp":
        return (124 if props.get("lit") == "true" else 123, 0)

    if name == "red_bed":
        d = BED_FACING.get(props.get("facing", "south"), 0)
        head = 8 if props.get("part") == "head" else 0
        occ = 4 if props.get("occupied") == "true" else 0
        return (26, d | head | occ)

    if name in ("oak_sign", "sign"):
        rot = max(0, min(15, int(props.get("rotation", "0"))))
        return (63, rot)

    if name in ("oak_wall_sign", "wall_sign"):
        return (68, WALL_SIGN_FACING.get(props.get("facing", "north"), 2))

    if name == "oak_trapdoor":
        d = TRAPDOOR_FACING.get(props.get("facing", "north"), 0)
        op = 4 if props.get("open") == "true" else 0
        return (96, d | op)

    if name == "oak_pressure_plate":
        return (72, 1 if props.get("powered") == "true" else 0)

    if name == "stone_pressure_plate":
        return (70, 1 if props.get("powered") == "true" else 0)

    if name == "oak_fence_gate":
        d = FENCE_GATE_FACING.get(props.get("facing", "south"), 0)
        op = 4 if props.get("open") == "true" else 0
        return (107, d | op)

    if name in ("oak_door", "iron_door"):
        bid = 71 if name == "iron_door" else 64
        if props.get("half") == "upper":
            meta = 8 | (1 if props.get("hinge") == "right" else 0) | (2 if props.get("powered") == "true" else 0)
        else:
            meta = DOOR_FACING.get(props.get("facing", "east"), 0) | (4 if props.get("open") == "true" else 0)
        return (bid, meta)

    return None


def map_nf_block_with_meta(nf_def, name, props, catalog):
    """Maps a matched NewFeatureDef + modern properties -> (native_bid, meta)."""
    kind = nf_def["kind"]
    bid = nf_def["bid"]

    if kind == 7:  # NewFeatureStairs -> BlockStairs
        meta = STAIRS_FACING.get(props.get("facing", "east"), 0)
        if props.get("half") == "top":
            meta |= 4
        return (bid, meta)

    if kind == 9:  # NewFeatureSlab (single) + matching kind 10 double
        st = props.get("type", "bottom")
        if st == "double":
            dbl = catalog.double_slabs.get(nf_def["key"])
            if dbl is not None:
                return (dbl["bid"], 0)
            return (bid, 0)
        return (bid, 8 if st == "top" else 0)

    if kind == 4:  # NewFeatureBed -> BlockBed
        d = BED_FACING.get(props.get("facing", "south"), 0)
        head = 8 if props.get("part") == "head" else 0
        occ = 4 if props.get("occupied") == "true" else 0
        return (bid, d | head | occ)

    if kind == 5:  # NewFeatureSign (freestanding)
        rot = max(0, min(15, int(props.get("rotation", "0"))))
        return (bid, rot)

    if kind == 6:  # NewFeatureSign (wall)
        return (bid, WALL_SIGN_FACING.get(props.get("facing", "north"), 2))

    if kind == 12:  # NewFeatureTrapDoor -> BlockTrapDoor
        d = TRAPDOOR_FACING.get(props.get("facing", "north"), 0)
        op = 4 if props.get("open") == "true" else 0
        return (bid, d | op)

    if kind == 13:  # NewFeatureButton -> BlockButton
        return (bid, button_meta(props))

    if kind == 14:  # NewFeaturePressurePlate
        return (bid, 1 if props.get("powered") == "true" else 0)

    if kind == 15:  # NewFeatureLantern (meta & 1 = hanging)
        return (bid, 1 if props.get("hanging") == "true" else 0)

    if kind == 16:  # NewFeatureChain (0=y, 1=x, 2=z)
        return (bid, CHAIN_AXIS.get(props.get("axis", "y"), 0))

    # kind 0 opaque, 1 cutout, 2 glass, 3 tinted glass, 8 plant, 11 fence, 17 wall -> meta 0
    return (bid, 0)


def fallback_for_unmapped(name, props, catalog):
    """Reasonable 1.5.2/NewFeatures substitute for blocks with non-native erluza IDs or better 1.5.2 fit."""
    # Modern wooden slabs without a NewFeatures block -> closest-tone 1.5.2 wood slab with real top/bottom/double
    if name in FALLBACK_WOOD_SLABS:
        wood = FALLBACK_WOOD_SLABS[name]
        st = props.get("type", "bottom")
        if st == "double":
            return (125, wood)
        return (126, wood | (8 if st == "top" else 0))
    # Modern wood buttons not in NewFeatures -> vanilla wooden button (143)
    if name.endswith("_button"):
        return (143, button_meta(props))
    # Modern hanging oak signs -> vanilla oak sign
    if name == "oak_hanging_sign":
        return (63, max(0, min(15, int(props.get("rotation", "0")))))
    if name == "oak_wall_hanging_sign":
        return (68, WALL_SIGN_FACING.get(props.get("facing", "north"), 2))
    # Modern copper/stone walls -> closest wall (139 or blackstone/stone_brick wall)
    if name.endswith("_wall"):
        if "blackstone" in name and "blackstone_wall" in catalog.by_key:
            return (catalog.by_key["blackstone_wall"]["bid"], 0)
        if ("stone_brick" in name or "deepslate" in name or "tuff" in name) and "stone_brick_wall" in catalog.by_key:
            return (catalog.by_key["stone_brick_wall"]["bid"], 0)
        return (139, 0)
    # Modern trapdoors -> oak trapdoor with real orientation/open state
    if name.endswith("_trapdoor"):
        d = TRAPDOOR_FACING.get(props.get("facing", "north"), 0)
        op = 4 if props.get("open") == "true" else 0
        return (96, d | op)
    # Modern pressure plates
    if name.endswith("_pressure_plate"):
        pw = 1 if props.get("powered") == "true" else 0
        return (72 if any(w in name for w in ("spruce", "birch", "jungle", "acacia", "dark_oak", "mangrove", "cherry", "bamboo", "pale_oak")) else 70, pw)
    return None


def safe_substitute_for_invalid_id(name, props, catalog):
    """Used ONLY when erluza's old ID does not exist in 1.5.2 and isn't in erluza_to_nf."""
    if name.endswith("_stairs"):
        meta = STAIRS_FACING.get(props.get("facing", "east"), 0) | (4 if props.get("half") == "top" else 0)
        if any(w in name for w in ("planks", "wood", "oak", "spruce", "birch", "jungle", "acacia", "mangrove", "cherry", "bamboo", "crimson", "warped")):
            return (53, meta)
        return (67, meta)
    if name.endswith("_slab"):
        st = props.get("type", "bottom")
        if any(w in name for w in ("oak", "spruce", "birch", "jungle", "acacia", "mangrove", "cherry", "bamboo", "crimson", "warped")):
            return (125, 0) if st == "double" else (126, 8 if st == "top" else 0)
        return (43, 0) if st == "double" else (44, 8 if st == "top" else 0)
    if name.endswith("_leaves"):
        return (18, 0)
    if name.endswith("_log") or name.endswith("_wood") or name.endswith("_stem") or name.endswith("_hyphae"):
        return (17, 0)
    if name.endswith("_planks"):
        return (5, 0)
    if name.endswith("_fence"):
        return (85, 0)
    if name.endswith("_fence_gate"):
        return (107, 0)
    if name.endswith("_door"):
        return (64, 0)
    if name.endswith("_wall"):
        return (139, 0)
    if name.endswith("_glass") or name.endswith("_glass_pane"):
        return (102 if name.endswith("_pane") else 20, 0)
    if name.endswith("_carpet"):
        return (0, 0)
    if name.endswith("_wool"):
        return (35, 0)
    return (1, 0)


def expand_mcdata_states(entry):
    """Expand PrismarineJS minecraft-data block entry into [(state_id, props_dict), ...]."""
    states_def = entry.get("states", [])
    min_id = entry["minStateId"]
    max_id = entry["maxStateId"]
    if not states_def:
        return [(min_id, {})]
    prop_lists = []
    for st in states_def:
        sname = st["name"]
        stype = st["type"]
        if stype == "bool":
            vals = ["true", "false"]
        elif "values" in st:
            vals = [str(v) for v in st["values"]]
        else:
            vals = [str(v) for v in range(st["num_values"])]
        prop_lists.append((sname, vals))

    combos = [{}]
    for sname, vals in prop_lists:
        nxt = []
        for c in combos:
            for v in vals:
                nc = dict(c)
                nc[sname] = v
                nxt.append(nc)
        combos = nxt

    if len(combos) != (max_id - min_id + 1):
        raise ValueError(f"State count mismatch for {entry['name']}: {len(combos)} vs {max_id - min_id + 1}")
    return [(min_id + i, combos[i]) for i in range(len(combos))]


def load_block_states(blocks_path):
    """Returns (max_state_id, list of (name_no_ns, state_id, props_dict))."""
    data = json.load(open(blocks_path, encoding="utf-8"))
    out = []
    max_sid = -1
    if isinstance(data, list):
        # PrismarineJS minecraft-data format
        for entry in data:
            name = entry["name"]
            if entry["maxStateId"] > max_sid:
                max_sid = entry["maxStateId"]
            for sid, props in expand_mcdata_states(entry):
                out.append((name, sid, props))
    elif isinstance(data, dict):
        # Mojang --reports blocks.json format
        for full_name, info in data.items():
            name = full_name[10:] if full_name.startswith("minecraft:") else full_name
            for st in info.get("states", []):
                sid = st["id"]
                if sid > max_sid:
                    max_sid = sid
                out.append((name, sid, st.get("properties", {})))
    else:
        raise ValueError("Unknown blocks json root type")
    return max_sid, out


def map_item_by_name(name, catalog):
    """Maps a modern item name to (native_id, damage), or None to keep/remap old value."""
    if name in VANILLA_152_ITEMS:
        return VANILLA_152_ITEMS[name]

    # NewFeatures craft/tool/armor/spear items (2328..2353)
    if name in catalog.craft_items:
        return (catalog.craft_items[name], 0)

    # NewFeatures beds (2300..2315)
    if name.endswith("_bed"):
        color = name[:-4]
        nf_key = f"bed_{color}"
        if nf_key in catalog.bed_sign_items:
            return (catalog.bed_sign_items[nf_key], 0)

    # NewFeatures signs (2316..2327)
    if name.endswith("_sign") and not name.endswith("_hanging_sign"):
        wood = name[:-5]
        nf_key = f"sign_{wood}"
        if nf_key in catalog.bed_sign_items:
            return (catalog.bed_sign_items[nf_key], 0)
    if name.endswith("_hanging_sign"):
        wood = name[:-len("_hanging_sign")]
        if wood == "oak":
            return (323, 0)
        nf_key = f"sign_{wood}"
        if nf_key in catalog.bed_sign_items:
            return (catalog.bed_sign_items[nf_key], 0)

    # NewFeatures blocks that have items
    nf_def = catalog.lookup_nf_block(name)
    if nf_def is not None:
        kind = nf_def["kind"]
        if kind == 7:  # StairDisplay (512..515, damage = variant)
            disp = catalog.erluza_stair_display.get(nf_def["itemId"])
            if disp is not None:
                return (disp, max(0, nf_def["variant"]))
            return (53, 0)
        if kind <= 3 or kind == 8 or kind == 9 or (11 <= kind <= 17):
            return (nf_def["bid"], 0)

    # Modern wood buttons not in NF -> oak_button (143)
    if name in FALLBACK_WOOD_SLABS:
        return (126, FALLBACK_WOOD_SLABS[name])
    if name.endswith("_button"):
        return (77 if "blackstone" in name or "stone" in name else 143, 0)
    if name.endswith("_wall"):
        return (139, 0)
    return None


def remap_erluza_item_id(old_id, old_dmg, catalog):
    """Fix any residual erluza custom item ID (when items.json isn't available or name unmapped)."""
    if old_id < 0 or old_id in catalog.valid_item_ids:
        return (old_id, old_dmg)
    # Erluza StairDisplay 166..169 -> 512..515
    if old_id in catalog.erluza_stair_display:
        return (catalog.erluza_stair_display[old_id], old_dmg)
    # Erluza block ID -> native block ID (or StairDisplay / bed / sign)
    if old_id in catalog.by_erluza_id:
        d = catalog.by_erluza_id[old_id]
        if d["kind"] == 7:
            disp = catalog.erluza_stair_display.get(d["itemId"], 53)
            return (disp, max(0, d["variant"]))
        if d["kind"] == 4 and d["key"] in catalog.bed_sign_items:
            return (catalog.bed_sign_items[d["key"]], 0)
        if d["kind"] in (5, 6):
            base = d["key"][:-5] if d["key"].endswith("_wall") else d["key"]
            if base in catalog.bed_sign_items:
                return (catalog.bed_sign_items[base], 0)
        if d["kind"] == 10:
            single = catalog.by_erluza_id.get(d["variant"])
            return (single["bid"] if single else 44, 0)
        return (d["bid"], 0)
    # Erluza shifted bed/sign/craft item IDs (raw + 256) or raw IDs
    raw_guess = old_id - 256
    if raw_guess in catalog.erluza_bed_sign_raw:
        return (catalog.erluza_bed_sign_raw[raw_guess], 0)
    if raw_guess in catalog.erluza_craft_raw:
        return (catalog.erluza_craft_raw[raw_guess], 0)
    if old_id in catalog.erluza_bed_sign_raw:
        return (catalog.erluza_bed_sign_raw[old_id], 0)
    if old_id in catalog.erluza_craft_raw:
        return (catalog.erluza_craft_raw[old_id], 0)
    # Safe stone fallback if truly invalid
    return (1, 0)


def process_table(table_path, blocks_path, items_path, catalog, dry_run=False):
    raw = bytearray(open(table_path, "rb").read())
    if len(raw) < 22 or raw[:4] != b"OCPR":
        raise ValueError("Invalid OCPR header: " + table_path)
    magic, ver, pid, bs_count, item_count, hash_count = struct.unpack_from("<4sHIIII", raw, 0)

    max_sid, state_entries = load_block_states(blocks_path)
    if max_sid + 1 != bs_count:
        raise ValueError(
            f"{table_path}: maxStateId+1 ({max_sid + 1}) != bsCount ({bs_count}); refusing to touch table"
        )

    old_states = list(struct.unpack_from(f"<{bs_count}H", raw, 22))
    new_states = list(old_states)

    changed_blocks = 0
    invalid_before = sum(1 for v in old_states if not catalog.valid_block_id(v >> 4))
    source_counts = Counter()
    fallback_names = Counter()
    samples = {}

    for name, sid, props in state_entries:
        old_val = old_states[sid]
        old_bid, old_meta = old_val >> 4, old_val & 0xF

        mapped = map_vanilla_152_block(name, props)
        if mapped is not None:
            new_bid, new_meta = mapped
            source_counts["vanilla152"] += 1
        else:
            nf_def = catalog.lookup_nf_block(name)
            if nf_def is not None:
                new_bid, new_meta = map_nf_block_with_meta(nf_def, name, props, catalog)
                source_counts["newfeatures"] += 1
            else:
                fb = fallback_for_unmapped(name, props, catalog)
                if fb is not None:
                    new_bid, new_meta = fb
                    source_counts["fallback_152"] += 1
                    fallback_names[name] += 1
                elif old_bid in catalog.by_erluza_id and not (125 <= old_bid <= 158):
                    # Remap erluza custom ID (>=170 or 2000+) to our native NewFeatures ID
                    nf_remapped = catalog.by_erluza_id[old_bid]
                    new_bid, new_meta = map_nf_block_with_meta(nf_remapped, name, props, catalog)
                    source_counts["erluza_remap"] += 1
                    fallback_names[name] += 1
                elif not catalog.valid_block_id(old_bid):
                    new_bid, new_meta = safe_substitute_for_invalid_id(name, props, catalog)
                    source_counts["invalid_sub"] += 1
                    fallback_names[name] += 1
                else:
                    # Keep erluza's valid 1.2.5 mapping
                    new_bid, new_meta = old_bid, old_meta
                    source_counts["kept_erluza"] += 1
                    # Track substitutes: modern blocks kept on a non-matching legacy block
                    if old_bid != 0 and name not in (
                        "air", "cave_air", "void_air", "stone", "grass_block", "dirt",
                        "cobblestone", "oak_planks", "spruce_planks", "birch_planks", "jungle_planks",
                        "oak_sapling", "spruce_sapling", "birch_sapling", "jungle_sapling",
                        "bedrock", "water", "lava", "sand", "gravel", "gold_ore", "iron_ore",
                        "coal_ore", "oak_log", "spruce_log", "birch_log", "jungle_log",
                        "oak_leaves", "spruce_leaves", "birch_leaves", "jungle_leaves",
                        "sponge", "glass", "lapis_ore", "lapis_block", "note_block",
                        "sticky_piston", "piston", "piston_head", "moving_piston", "cobweb",
                        "grass", "short_grass", "fern", "dead_bush", "dandelion", "poppy",
                        "brown_mushroom", "red_mushroom", "gold_block", "iron_block",
                        "bricks", "tnt", "bookshelf", "mossy_cobblestone", "obsidian",
                        "torch", "wall_torch", "fire", "spawner", "redstone_wire",
                        "diamond_ore", "diamond_block", "crafting_table", "wheat", "farmland",
                        "furnace", "ladder", "rail", "lever", "stone_pressure_plate",
                        "oak_pressure_plate", "iron_door", "oak_door", "redstone_ore",
                        "redstone_torch", "redstone_wall_torch", "snow", "ice", "snow_block",
                        "cactus", "clay", "sugar_cane", "jukebox", "oak_fence", "pumpkin",
                        "carved_pumpkin", "jack_o_lantern", "netherrack", "soul_sand",
                        "glowstone", "nether_portal", "cake", "infested_stone",
                        "infested_cobblestone", "infested_stone_bricks",
                        "brown_mushroom_block", "red_mushroom_block", "mushroom_stem",
                        "iron_bars", "glass_pane", "melon", "pumpkin_stem", "attached_pumpkin_stem",
                        "melon_stem", "attached_melon_stem", "vine", "oak_fence_gate",
                        "mycelium", "lily_pad", "nether_bricks", "nether_brick_fence",
                        "nether_wart", "enchanting_table", "brewing_stand", "cauldron",
                        "end_portal", "end_portal_frame", "end_stone", "dragon_egg",
                    ) and not name.endswith("_wool"):
                        fallback_names[name] += 1

        new_val = ((new_bid & 0xFFF) << 4) | (new_meta & 0xF)
        new_states[sid] = new_val
        if new_val != old_val:
            changed_blocks += 1

        if name not in samples:
            samples[name] = []
        if len(samples[name]) < 16:
            samples[name].append((props, old_val, new_val))

    invalid_after = sum(1 for v in new_states if not catalog.valid_block_id(v >> 4))

    # Items phase
    item_off = 22 + bs_count * 2
    old_items = [struct.unpack_from("<hh", raw, item_off + i * 4) for i in range(item_count)]
    new_items = list(old_items)
    changed_items = 0
    invalid_items_before = sum(1 for iid, _ in old_items if iid >= 0 and iid not in catalog.valid_item_ids)

    items_by_id = {}
    if items_path and os.path.exists(items_path):
        items_data = json.load(open(items_path, encoding="utf-8"))
        max_iid = max(x["id"] for x in items_data)
        if max_iid + 1 == item_count:
            for x in items_data:
                items_by_id[x["id"]] = x["name"]

    for i in range(item_count):
        old_id, old_dmg = old_items[i]
        iname = items_by_id.get(i)
        mapped_item = map_item_by_name(iname, catalog) if iname else None
        if mapped_item is not None:
            nid, ndmg = mapped_item
        else:
            nid, ndmg = remap_erluza_item_id(old_id, old_dmg, catalog)
        new_items[i] = (nid, ndmg)
        if (nid, ndmg) != (old_id, old_dmg):
            changed_items += 1

    invalid_items_after = sum(1 for iid, _ in new_items if iid >= 0 and iid not in catalog.valid_item_ids)

    if not dry_run:
        struct.pack_into(f"<{bs_count}H", raw, 22, *new_states)
        for i, (nid, ndmg) in enumerate(new_items):
            struct.pack_into("<hh", raw, item_off + i * 4, nid, ndmg)
        with open(table_path, "wb") as f:
            f.write(raw)

    return {
        "pid": pid,
        "table": os.path.basename(table_path),
        "bs_count": bs_count,
        "changed_blocks": changed_blocks,
        "invalid_before": invalid_before,
        "invalid_after": invalid_after,
        "item_count": item_count,
        "changed_items": changed_items,
        "invalid_items_before": invalid_items_before,
        "invalid_items_after": invalid_items_after,
        "source_counts": dict(source_counts),
        "top_fallbacks": fallback_names.most_common(30),
        "samples": samples,
    }


def main():
    ap = argparse.ArgumentParser(description="Generate 1.5.2-native .ocproto tables")
    ap.add_argument("--all", action="store_true", help="Process all tables 393..776")
    ap.add_argument("--protos", help="Comma-separated protocol IDs to process (e.g. 735,751)")
    ap.add_argument("--table", help="Single .ocproto path")
    ap.add_argument("--blocks", help="Single blocks json path")
    ap.add_argument("--items", help="Optional items json path")
    ap.add_argument("--data-dir", required=False, help="Directory containing blocks-*.json / items-*.json")
    ap.add_argument("--proto-dir", default=PROTO_DIR_DEFAULT)
    ap.add_argument("--nf-header", default=NF_HEADER_DEFAULT)
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--report-json", help="Optional path to save full JSON summary")
    args = ap.parse_args()

    catalog = NewFeaturesCatalog(args.nf_header)
    print(f"Loaded NewFeatures catalog: {len(catalog.defs)} blocks (516..{516+len(catalog.defs)-1}), "
          f"{len(catalog.bed_sign_items)} bed/sign items, {len(catalog.craft_items)} craft items")

    results = []
    if args.all or args.protos:
        if not args.data_dir:
            ap.error("--all / --protos requires --data-dir")
        if args.protos:
            target_pids = [int(x.strip()) for x in args.protos.split(",") if x.strip()]
        else:
            target_pids = sorted(PROTO_DATA_FILES.keys())
        for pid in target_pids:
            if pid not in PROTO_DATA_FILES:
                print(f"SKIP java_{pid}: unknown protocol")
                continue
            bf, itf = PROTO_DATA_FILES[pid]
            tpath = os.path.join(args.proto_dir, f"java_{pid}.ocproto")
            bpath = os.path.join(args.data_dir, bf)
            ipath = os.path.join(args.data_dir, itf) if itf else None
            if not os.path.exists(tpath) or not os.path.exists(bpath):
                print(f"SKIP java_{pid}: missing {tpath} or {bpath}")
                continue
            res = process_table(tpath, bpath, ipath, catalog, dry_run=args.dry_run)
            results.append(res)
            print(f"{res['table']:18s} bs={res['bs_count']:5d} chg={res['changed_blocks']:5d} "
                  f"inv={res['invalid_before']:4d}->{res['invalid_after']:d} | "
                  f"items={res['item_count']:4d} ichg={res['changed_items']:4d} "
                  f"iinv={res['invalid_items_before']:3d}->{res['invalid_items_after']:d}")
    else:
        if not args.table or not args.blocks:
            ap.error("Specify --all --data-dir DIR, or --table FILE --blocks FILE")
        res = process_table(args.table, args.blocks, args.items, catalog, dry_run=args.dry_run)
        results.append(res)
        print(f"{res['table']} bs={res['bs_count']} chg={res['changed_blocks']} "
              f"inv={res['invalid_before']}->{res['invalid_after']} "
              f"ichg={res['changed_items']} iinv={res['invalid_items_before']}->{res['invalid_items_after']}")

    if args.report_json:
        # Strip huge samples except key blocks when dumping json
        slim = []
        for r in results:
            c = dict(r)
            c.pop("samples", None)
            slim.append(c)
        with open(args.report_json, "w", encoding="utf-8") as f:
            json.dump(slim, f, indent=2)


if __name__ == "__main__":
    main()
