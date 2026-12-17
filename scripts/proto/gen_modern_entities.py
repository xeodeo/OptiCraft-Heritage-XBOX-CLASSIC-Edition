#!/usr/bin/env python3
"""Generate compact per-protocol entity type tables for ModernJavaAdapter (393..777).

Reads cached PrismarineJS minecraft-data entities.json (393..775) and Mojang --reports
registries.json (776=26.2, 777=26.3) and emits:
  - src/net/minecraft/src/protocol/ModernEntityTables.h
  - src/net/minecraft/src/protocol/ModernEntityTables.cpp

Every entity is mapped BY CANONICAL NAME to either:
  - Exact native 1.5.2 living mob (EntityList 50..120) or NewFeatures mob (107..111),
  - Closest visual native mob (e.g. drowned/husk -> zombie 54, stray/bogged -> skeleton 51,
    wandering_trader -> villager 120), NEVER falling back to Pig (90) for unrelated mobs,
  - Exact native 1.5.2 non-living object (Packet23VehicleSpawn direct wire-61: boat, minecart
    variants, TNT, arrow, fireball, item_frame, falling_block, etc.),
  - Special kinds (Item -> deferred Packet21, ExpOrb -> deferred Packet26, Player -> Packet20),
  - Skip (0) for entities with no visual counterpart (displays, markers, area_effect_cloud...).

Usage:
  python -I scripts/proto/gen_modern_entities.py --data-dir "<root>/buzon-xbox/198-datos"
"""
import argparse
import json
import os
import sys

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DEFAULT_DATA_DIR = os.path.abspath(os.path.join(REPO_ROOT, "..", "buzon-xbox", "198-datos"))
DEFAULT_REPORTS_DIR = os.path.abspath(os.path.join(REPO_ROOT, "..", "buzon-xbox", "193-datos"))

OUT_H = os.path.join(REPO_ROOT, "src", "net", "minecraft", "src", "protocol", "ModernEntityTables.h")
OUT_CPP = os.path.join(REPO_ROOT, "src", "net", "minecraft", "src", "protocol", "ModernEntityTables.cpp")

# Packed uint16_t format:
#   bits 15..12 : ModernEntityKind (0..15)
#   bits 11..8  : subtype / variant (0..15)
#   bits  7..0  : nativeId (EntityList ID for Mob, Packet23 type for Object)
KIND_SKIP = 0
KIND_MOB = 1
KIND_OBJECT = 2
KIND_ITEM = 3
KIND_EXPORB = 4
KIND_PLAYER = 5
KIND_NON_ATTACKABLE_ARROW = 6
KIND_FALLING_BLOCK = 7
KIND_ITEM_FRAME = 8


def pack(kind, native_id=0, variant=0):
    assert 0 <= kind <= 15
    assert 0 <= variant <= 15
    assert 0 <= native_id <= 255
    return (kind << 12) | (variant << 8) | native_id


def mob(native_id, variant=0):
    return pack(KIND_MOB, native_id, variant)


def obj(native_id, subtype=0):
    return pack(KIND_OBJECT, native_id, subtype)


# Canonical entity name -> packed uint16_t
# Every single entity name across 1.13 (393) .. 26.3 (777) must appear here explicitly.
ENTITY_MAP = {
    # --- Exact 1.5.2 living mobs (EntityList.cpp) ---
    "creeper": mob(50),
    "skeleton": mob(51),
    "wither_skeleton": mob(51, 1),  # variant 1 -> EntitySkeleton dw[13]=1 (Wither Skeleton)
    "spider": mob(52),
    "giant": mob(53),
    "zombie": mob(54),
    "zombie_villager": mob(54, 1),  # variant 1 -> EntityZombie dw[13]=1 (Villager Zombie)
    "slime": mob(55),
    "ghast": mob(56),
    "zombie_pigman": mob(57),
    "zombified_piglin": mob(57),
    "enderman": mob(58),
    "cave_spider": mob(59),
    "silverfish": mob(60),
    "blaze": mob(61),
    "magma_cube": mob(62),
    "ender_dragon": mob(63),
    "wither": mob(64),
    "bat": mob(65),
    "witch": mob(66),
    "pig": mob(90),
    "sheep": mob(91),
    "cow": mob(92),
    "chicken": mob(93),
    "squid": mob(94),
    "wolf": mob(95),
    "mooshroom": mob(96),
    "snow_golem": mob(97),
    "ocelot": mob(98),
    "cat": mob(98, 1),              # variant 1 -> EntityOcelot cat skin dw[18]=1
    "iron_golem": mob(99),
    "iron_golem}": mob(99),         # 1.13 minecraft-data typo
    "villager": mob(120),

    # --- Exact NewFeatures mobs (EntityList.cpp 107..111) ---
    "hoglin": mob(107),
    "zoglin": mob(108),
    "piglin": mob(109),
    "piglin_brute": mob(110),
    "strider": mob(111),

    # --- Closest visual native mob fallbacks (NEVER Pig for unrelated mobs) ---
    # Undead / humanoid hostiles
    "drowned": mob(54),             # Zombie
    "husk": mob(54),                # Zombie
    "stray": mob(51),               # Skeleton
    "bogged": mob(51),              # Skeleton
    "parched": mob(51),             # Skeleton (1.21.11+ desert skeleton)
    "breeze": mob(61),              # Blaze (floating elemental)
    "warden": mob(99),              # Iron Golem (large broad boss)
    "creaking": mob(58),            # Enderman (tall thin dark mob)
    "creaking_transient": mob(58),  # Enderman
    # Villagers / Illagers
    "wandering_trader": mob(120),   # Villager
    "pillager": mob(120),           # Villager
    "vindicator": mob(120),         # Villager
    "evoker": mob(66),              # Witch (spellcasting illager)
    "illusioner": mob(66),          # Witch (spellcasting illager)
    "mannequin": mob(120),          # Villager
    # Arthropods / small cubes / flying
    "endermite": mob(60),           # Silverfish
    "shulker": mob(55),             # Slime (cubic mob)
    "sulfur_cube": mob(62),         # Magma Cube (26.3 cube mob)
    "happy_ghast": mob(56),         # Ghast
    "allay": mob(65),               # Bat (small flying)
    "vex": mob(65),                 # Bat (small flying)
    "phantom": mob(65),             # Bat (flying hostile)
    "bee": mob(65),                 # Bat (small flying)
    "parrot": mob(65),              # Bat (small flying)
    # Aquatic
    "glow_squid": mob(94),          # Squid
    "dolphin": mob(94),             # Squid
    "guardian": mob(94),            # Squid
    "elder_guardian": mob(94),      # Squid
    "cod": mob(94),                 # Squid
    "salmon": mob(94),              # Squid
    "pufferfish": mob(94),          # Squid
    "tropical_fish": mob(94),       # Squid
    "axolotl": mob(94),             # Squid
    "tadpole": mob(94),             # Squid
    "turtle": mob(94),              # Squid
    "nautilus": mob(94),            # Squid
    "zombie_nautilus": mob(94),     # Squid
    # Quadrupeds / small animals / golems
    # 1.6.4 engine: EntityHorse (100), variant = Java 1.6.4 horse type (metadata 19).
    "horse": mob(100, 0),
    "donkey": mob(100, 1),
    "mule": mob(100, 2),
    "zombie_horse": mob(100, 3),
    "skeleton_horse": mob(100, 4),
    "llama": mob(100, 2),           # Mule (no llama in 1.6.4; chested like a mule)
    "trader_llama": mob(100, 2),    # Mule
    "camel": mob(92),               # Cow
    "camel_husk": mob(92),          # Cow
    "polar_bear": mob(92),          # Cow
    "panda": mob(92),               # Cow
    "ravager": mob(92),             # Cow
    "sniffer": mob(92),             # Cow
    "goat": mob(91),                # Sheep
    "fox": mob(95),                 # Wolf
    "rabbit": mob(93),              # Chicken (small ground animal)
    "frog": mob(93),                # Chicken
    "armadillo": mob(93),           # Chicken
    "copper_golem": mob(97),        # Snow Golem (small golem)

    # --- Special entity kinds ---
    "item": pack(KIND_ITEM),
    "item_stack": pack(KIND_ITEM),
    "experience_orb": pack(KIND_EXPORB),
    "player": pack(KIND_PLAYER),

    # --- Non-living objects (direct native protocol-61 Packet23VehicleSpawn) ---
    # Boats & rafts -> EntityBoat (type 1)
    "boat": obj(1),
    "chest_boat": obj(1),
    "oak_boat": obj(1),
    "oak_chest_boat": obj(1),
    "spruce_boat": obj(1),
    "spruce_chest_boat": obj(1),
    "birch_boat": obj(1),
    "birch_chest_boat": obj(1),
    "jungle_boat": obj(1),
    "jungle_chest_boat": obj(1),
    "acacia_boat": obj(1),
    "acacia_chest_boat": obj(1),
    "dark_oak_boat": obj(1),
    "dark_oak_chest_boat": obj(1),
    "mangrove_boat": obj(1),
    "mangrove_chest_boat": obj(1),
    "cherry_boat": obj(1),
    "cherry_chest_boat": obj(1),
    "pale_oak_boat": obj(1),
    "pale_oak_chest_boat": obj(1),
    "poplar_boat": obj(1),
    "poplar_chest_boat": obj(1),
    "bamboo_raft": obj(1),
    "bamboo_chest_raft": obj(1),

    # Minecarts -> type 10 with 1.5.2 subtype in variant (0..5)
    "minecart": obj(10, 0),
    "chest_minecart": obj(10, 1),
    "furnace_minecart": obj(10, 2),
    "tnt_minecart": obj(10, 3),
    "spawner_minecart": obj(10, 4),
    "hopper_minecart": obj(10, 5),
    "command_block_minecart": obj(10, 0),
    "commandblock_minecart": obj(10, 0),

    # Explosives / crystals / falling / hanging
    "tnt": obj(50),
    "activated_tnt": obj(50),
    "end_crystal": obj(51),
    "endercrystal": obj(51),
    "falling_block": pack(KIND_FALLING_BLOCK, 70),
    "falling_objects": pack(KIND_FALLING_BLOCK, 70),
    "item_frame": pack(KIND_ITEM_FRAME, 71),
    "glow_item_frame": pack(KIND_ITEM_FRAME, 71),
    "item_frames": pack(KIND_ITEM_FRAME, 71),

    # Projectiles (non-attackable arrows use KIND_NON_ATTACKABLE_ARROW -> Packet23 type 60)
    "arrow": pack(KIND_NON_ATTACKABLE_ARROW, 60),
    "tipped_arrow": pack(KIND_NON_ATTACKABLE_ARROW, 60),
    "spectral_arrow": pack(KIND_NON_ATTACKABLE_ARROW, 60),
    "trident": pack(KIND_NON_ATTACKABLE_ARROW, 60),
    "snowball": obj(61),
    "llama_spit": obj(61),
    "wind_charge": obj(61),
    "breeze_wind_charge": obj(61),
    "egg": obj(62),
    "fireball": obj(63),
    "firecharge": obj(63),
    "dragon_fireball": obj(63),
    "small_fireball": obj(64),
    "ender_pearl": obj(65),
    "thrown_enderpearl": obj(65),
    "wither_skull": obj(66),
    "eye_of_ender": obj(72),
    "eye_of ender": obj(72),
    "potion": obj(73),
    "splash_potion": obj(73),
    "lingering_potion": obj(73),
    "thrown_potion": obj(73),
    "experience_bottle": obj(75),
    "thrown_exp bottle": obj(75),
    "firework_rocket": obj(76),
    "fireworks_rocket": obj(76),
    "fishing_bobber": obj(90),
    "fishing_hook": obj(90),

    # --- Skip: no native 1.5.2 visual counterpart (never spawn as Pig!) ---
    "area_effect_cloud": pack(KIND_SKIP),
    "area_effect cloud": pack(KIND_SKIP),
    "armor_stand": pack(KIND_SKIP),
    "armorstand": pack(KIND_SKIP),
    "block_display": pack(KIND_SKIP),
    "item_display": pack(KIND_SKIP),
    "text_display": pack(KIND_SKIP),
    "interaction": pack(KIND_SKIP),
    "marker": pack(KIND_SKIP),
    "leash_knot": obj(77),          # 1.6.4 EntityLeashKnot (Packet23 type 77)
    "evoker_fangs": pack(KIND_SKIP),
    "evocation_fangs": pack(KIND_SKIP),
    "shulker_bullet": pack(KIND_SKIP),
    "ominous_item_spawner": pack(KIND_SKIP),
    "lightning_bolt": pack(KIND_SKIP),
    "painting": pack(KIND_SKIP),
    "cushion": pack(KIND_SKIP),
}

PROTO_SOURCES = [
    (393, "mdata", "entities-393-1.13.json"),
    (404, "mdata", "entities-404-1.13.2.json"),
    (477, "mdata", "entities-477-1.14.4.json"),
    (573, "mdata", "entities-573-1.15.2.json"),
    (735, "mdata", "entities-735-1.16.1.json"),
    (751, "mdata", "entities-751-1.16.2.json"),
    (755, "mdata", "entities-755-1.17.json"),
    (757, "mdata", "entities-757-1.18.json"),
    (759, "mdata", "entities-759-1.19.json"),
    (761, "mdata", "entities-761-1.19.3.json"),
    (762, "mdata", "entities-762-1.19.4.json"),
    (763, "mdata", "entities-763-1.20.json"),
    (764, "mdata", "entities-764-1.20.2.json"),
    (765, "mdata", "entities-765-1.20.3.json"),
    (766, "mdata", "entities-766-1.20.5.json"),
    (767, "mdata", "entities-767-1.21.1.json"),
    (768, "mdata", "entities-768-1.21.3.json"),
    (769, "mdata", "entities-769-1.21.4.json"),
    (770, "mdata", "entities-770-1.21.5.json"),
    (771, "mdata", "entities-771-1.21.6.json"),
    (772, "mdata", "entities-772-1.21.8.json"),
    (773, "mdata", "entities-773-1.21.9.json"),
    (774, "mdata", "entities-774-1.21.11.json"),
    (775, "mdata", "entities-775-26.1.json"),
    (776, "report", os.path.join("26.2", "generated", "reports", "registries.json")),
    (777, "report", os.path.join("26.3", "generated", "reports", "registries.json")),
]


def load_table(proto, kind, rel, data_dir, reports_dir):
    if kind == "mdata":
        ents = json.load(open(os.path.join(data_dir, rel), encoding="utf-8"))
        raw = {}
        for e in ents:
            # In 1.13 (<477), cbAddMob uses the minecraft:entity_type registry (type != 'object');
            # cbAddEntity uses separate pre-1.14 object IDs handled directly in ModernJavaAdapter.
            if proto < 477 and e.get("type") == "object":
                continue
            eid = int(e["id"])
            name = e["name"]
            raw[eid] = name
    else:
        reg = json.load(open(os.path.join(reports_dir, rel), encoding="utf-8"))
        entries = reg["minecraft:entity_type"]["entries"]
        raw = {}
        for k, v in entries.items():
            name = k.split(":", 1)[1] if ":" in k else k
            raw[int(v["protocol_id"])] = name

    max_id = max(raw.keys())
    arr = [0] * (max_id + 1)
    unmapped = []
    for eid, name in sorted(raw.items()):
        if name not in ENTITY_MAP:
            unmapped.append((eid, name))
        else:
            arr[eid] = ENTITY_MAP[name]
    if unmapped:
        raise RuntimeError(f"Unmapped entities in proto {proto}: {unmapped}")
    return tuple(arr)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data-dir", default=DEFAULT_DATA_DIR)
    ap.add_argument("--reports-dir", default=DEFAULT_REPORTS_DIR)
    args = ap.parse_args()

    # Load all 26 tables and deduplicate identical arrays
    unique_tables = []  # list of (rep_proto, tuple_of_u16, [protos])
    proto_to_table_idx = {}
    for proto, kind, rel in PROTO_SOURCES:
        arr = load_table(proto, kind, rel, args.data_dir, args.reports_dir)
        found = None
        for idx, (rep, existing, protos) in enumerate(unique_tables):
            if existing == arr:
                protos.append(proto)
                found = idx
                break
        if found is None:
            found = len(unique_tables)
            unique_tables.append((proto, arr, [proto]))
        proto_to_table_idx[proto] = found

    total_entries = sum(len(t[1]) for t in unique_tables)
    print(f"Loaded {len(PROTO_SOURCES)} protocols -> {len(unique_tables)} unique tables, {total_entries} entries ({total_entries * 2} bytes .rodata)")
    for rep, arr, protos in unique_tables:
        print(f"  table_{rep}: len={len(arr):3d} shared by {protos}")

    # Emit header
    hdr = """#pragma once

// Auto-generated by scripts/proto/gen_modern_entities.py from PrismarineJS minecraft-data
// (protocols 393..775) and Mojang --reports registries.json (26.2=776, 26.3=777).
// Compact read-only tables (~%d bytes in .rodata, 0 heap allocation) mapping modern
// minecraft:entity_type protocol IDs to native 1.5.2 mobs, NewFeatures mobs (107..111),
// direct protocol-61 Packet23 objects, or Skip (never Pig fallback for unknown entities).

#include <cstdint>

namespace protocol
{

enum class ModernEntityKind : uint8_t
{
\tSkip = 0,
\tMob = 1,                // Packet24MobSpawn: nativeId = EntityList ID (50..120)
\tObject = 2,             // Packet23VehicleSpawn (direct wire-61): nativeId = type, variant = subtype
\tItem = 3,               // Deferred Packet21PickupSpawn (non-attackable)
\tExpOrb = 4,             // Deferred Packet26EntityExpOrb on 770+ (non-attackable)
\tPlayer = 5,             // Packet20NamedEntitySpawn (1.20.2+ cbAddEntity player)
\tNonAttackableArrow = 6, // Packet23VehicleSpawn type 60 (non-attackable: arrow/spectral/trident)
\tFallingBlock = 7,       // Packet23VehicleSpawn type 70 (maps modern blockStateId -> native block/meta)
\tItemFrame = 8,          // Packet23VehicleSpawn type 71 (direct wire-61, maps 3D direction)
};

struct ModernEntityMapping
{
\tModernEntityKind kind = ModernEntityKind::Skip;
\tuint8_t nativeId = 0;
\tuint8_t variant = 0;

\tbool isNonAttackable() const
\t{
\t\treturn kind == ModernEntityKind::Item ||
\t\t       kind == ModernEntityKind::ExpOrb ||
\t\t       kind == ModernEntityKind::NonAttackableArrow;
\t}
};

// Look up a modern minecraft:entity_type registry ID for protocol 393..777.
// Note: for 1.13 (proto < 477), this maps cbAddMob IDs; cbAddEntity uses lookupLegacyObject113().
ModernEntityMapping lookupModernEntityType(int proto, int32_t wireTypeId);

// Look up a 1.13 (393..404) cbAddEntity (Spawn Object) pre-1.14 object type ID.
ModernEntityMapping lookupLegacyObject113(int32_t legacyObjTypeId);

} // namespace protocol
""" % (total_entries * 2)

    # Emit source
    cpp_lines = [
        '#include "protocol/ModernEntityTables.h"',
        '#include "protocol/ProtocolRegistry.h"',
        '',
        '#include <cstddef>',
        '',
        'namespace protocol',
        '{',
        'namespace',
        '{',
        '',
    ]

    for rep, arr, protos in unique_tables:
        cpp_lines.append(f'// Shared by canonical protocols: {", ".join(str(p) for p in protos)} ({len(arr)} entries)')
        cpp_lines.append(f'constexpr uint16_t kEntities_{rep}[{len(arr)}] = {{')
        for i in range(0, len(arr), 12):
            chunk = ", ".join(f"0x{v:04X}u" for v in arr[i:i + 12])
            cpp_lines.append(f'\t{chunk},')
        cpp_lines.append('};')
        cpp_lines.append('')

    cpp_lines.append('inline ModernEntityMapping unpackEntry(uint16_t packed)')
    cpp_lines.append('{')
    cpp_lines.append('\tModernEntityMapping m;')
    cpp_lines.append('\tm.kind = static_cast<ModernEntityKind>((packed >> 12) & 0xFu);')
    cpp_lines.append('\tm.variant = static_cast<uint8_t>((packed >> 8) & 0xFu);')
    cpp_lines.append('\tm.nativeId = static_cast<uint8_t>(packed & 0xFFu);')
    cpp_lines.append('\treturn m;')
    cpp_lines.append('}')
    cpp_lines.append('')
    cpp_lines.append('} // namespace')
    cpp_lines.append('')
    cpp_lines.append('ModernEntityMapping lookupModernEntityType(int proto, int32_t wireTypeId)')
    cpp_lines.append('{')
    cpp_lines.append('\tif (wireTypeId < 0)')
    cpp_lines.append('\t\treturn {};')
    cpp_lines.append('\tconst int canon = canonicalOcProtoId(proto);')
    cpp_lines.append('\tconst uint16_t *table = nullptr;')
    cpp_lines.append('\tstd::size_t count = 0;')
    cpp_lines.append('\tswitch (canon)')
    cpp_lines.append('\t{')
    for rep, arr, protos in unique_tables:
        for p in protos:
            cpp_lines.append(f'\tcase {p}:')
        cpp_lines.append(f'\t\ttable = kEntities_{rep}; count = sizeof(kEntities_{rep}) / sizeof(kEntities_{rep}[0]); break;')
    cpp_lines.append('\tdefault:')
    last_rep = unique_tables[-1][0]
    cpp_lines.append(f'\t\ttable = kEntities_{last_rep}; count = sizeof(kEntities_{last_rep}) / sizeof(kEntities_{last_rep}[0]); break;')
    cpp_lines.append('\t}')
    cpp_lines.append('\tif (static_cast<std::size_t>(wireTypeId) >= count)')
    cpp_lines.append('\t\treturn {};')
    cpp_lines.append('\treturn unpackEntry(table[static_cast<std::size_t>(wireTypeId)]);')
    cpp_lines.append('}')
    cpp_lines.append('')
    cpp_lines.append('ModernEntityMapping lookupLegacyObject113(int32_t legacyObjTypeId)')
    cpp_lines.append('{')
    cpp_lines.append('\t// 1.13 - 1.13.2 (393..404) cbAddEntity still uses pre-1.14 Spawn Object numeric IDs.')
    cpp_lines.append('\tswitch (legacyObjTypeId)')
    cpp_lines.append('\t{')
    cpp_lines.append('\tcase 1:  return {ModernEntityKind::Object, 1, 0};              // Boat')
    cpp_lines.append('\tcase 2:  return {ModernEntityKind::Item, 0, 0};                // ItemStack')
    cpp_lines.append('\tcase 10: return {ModernEntityKind::Object, 10, 0};             // Minecart (data=subtype)')
    cpp_lines.append('\tcase 50: return {ModernEntityKind::Object, 50, 0};             // PrimedTnt')
    cpp_lines.append('\tcase 51: return {ModernEntityKind::Object, 51, 0};             // EnderCrystal')
    cpp_lines.append('\tcase 60: return {ModernEntityKind::NonAttackableArrow, 60, 0}; // Arrow')
    cpp_lines.append('\tcase 61: return {ModernEntityKind::Object, 61, 0};             // Snowball')
    cpp_lines.append('\tcase 62: return {ModernEntityKind::Object, 62, 0};             // Egg')
    cpp_lines.append('\tcase 63: return {ModernEntityKind::Object, 63, 0};             // Fireball')
    cpp_lines.append('\tcase 64: return {ModernEntityKind::Object, 64, 0};             // SmallFireball')
    cpp_lines.append('\tcase 65: return {ModernEntityKind::Object, 65, 0};             // EnderPearl')
    cpp_lines.append('\tcase 66: return {ModernEntityKind::Object, 66, 0};             // WitherSkull')
    cpp_lines.append('\tcase 68: return {ModernEntityKind::Object, 61, 0};             // LlamaSpit -> Snowball')
    cpp_lines.append('\tcase 70: return {ModernEntityKind::FallingBlock, 70, 0};       // FallingBlock')
    cpp_lines.append('\tcase 71: return {ModernEntityKind::ItemFrame, 71, 0};          // ItemFrame')
    cpp_lines.append('\tcase 72: return {ModernEntityKind::Object, 72, 0};             // EyeOfEnder')
    cpp_lines.append('\tcase 73: return {ModernEntityKind::Object, 73, 0};             // ThrownPotion')
    cpp_lines.append('\tcase 75: return {ModernEntityKind::Object, 75, 0};             // ExpBottle')
    cpp_lines.append('\tcase 76: return {ModernEntityKind::Object, 76, 0};             // FireworkRocket')
    cpp_lines.append('\tcase 77: return {ModernEntityKind::Object, 77, 0};             // LeashKnot')
    cpp_lines.append('\tcase 90: return {ModernEntityKind::Object, 90, 0};             // FishingBobber')
    cpp_lines.append('\tcase 91: return {ModernEntityKind::NonAttackableArrow, 60, 0}; // SpectralArrow')
    cpp_lines.append('\tcase 93: return {ModernEntityKind::Object, 63, 0};             // DragonFireball')
    cpp_lines.append('\tcase 94: return {ModernEntityKind::NonAttackableArrow, 60, 0}; // Trident')
    cpp_lines.append('\tdefault: return {};')
    cpp_lines.append('\t}')
    cpp_lines.append('}')
    cpp_lines.append('')
    cpp_lines.append('} // namespace protocol')
    cpp_lines.append('')

    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write(hdr)
    with open(OUT_CPP, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(cpp_lines))
    print(f"Wrote {OUT_H} and {OUT_CPP}")


if __name__ == "__main__":
    main()
