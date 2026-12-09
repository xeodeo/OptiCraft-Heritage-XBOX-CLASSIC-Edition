#!/usr/bin/env python3
"""From erluza 997144c6 (tools/make_newfeatures_pak.py). OptiCraft 1.5.2 port: portable temp dir;
the bed/sign base images are the 1.5.2 ones in resources/newfeatures/ (see docs/NEWFEATURES.md).

Builds the New features block/item tables, atlases and newfeatures.pak.

Blocks come from the Minecraft 26.3 client jar models; beds and signs use the
1.2.5 bed/sign models with per-colour re-tints so they keep the old behaviour.
Only full-cube blocks are in the block list; beds and signs are the explicit
non-cube exceptions requested by the owner.
"""

import io
import json
import os
import tempfile
import re
import subprocess
import sys
import zipfile

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JAR = os.environ.get("MC_JAR", "/home/user/Descargas/minecraft-26.3-client.jar")
TEXTURES = os.path.join(ROOT, "resources", "newfeatures", "textures")
STAGING = os.path.join(ROOT, "resources", "newfeatures", "pak_root")
OUTPUT_PAK = os.path.join(ROOT, "newfeatures.pak")
OUTPUT_LIST = os.path.join(ROOT, "newfeatures_blocks.txt")
OUTPUT_ITEM_LIST = os.path.join(ROOT, "newfeatures_items.txt")
OUTPUT_HEADER = os.path.join(ROOT, "src", "net", "minecraft", "src", "NewFeaturesData.h")
# Nether blocks come from Mojang 1.16.5 (buzon 166): their textures are taken
# from the 1.16.5 assets when present, not from the 26.3 jar, which repainted
# blackstone, the nether bricks and the stem tops after 1.16.
MC1165_BLOCK_TEXTURES = os.environ.get(
    "MC1165_TEXTURES",
    os.path.join(ROOT, "..", "mcp-diff", "src1165", "assets", "minecraft", "textures", "block"))
NETHER_1165_TEXTURES = {
    "blackstone", "blackstone_top", "polished_blackstone", "polished_blackstone_bricks",
    "cracked_polished_blackstone_bricks", "chiseled_polished_blackstone", "gilded_blackstone",
    "nether_bricks", "red_nether_bricks", "cracked_nether_bricks", "chiseled_nether_bricks",
    "crimson_stem", "crimson_stem_top", "warped_stem", "warped_stem_top",
    "stripped_crimson_stem", "stripped_crimson_stem_top", "stripped_warped_stem", "stripped_warped_stem_top",
    "soul_lantern", "lantern", "chain", "lodestone_side", "lodestone_top",
}
MC1165_ITEM_TEXTURES = os.path.join(os.path.dirname(MC1165_BLOCK_TEXTURES), "item")
# respawn_anchor_top and soul_fire_0 differ from 1.16.5 only in alpha (same
# colours), so the 26.3 copies stay: an opaque block must not carry alpha.

EXISTING = [
    ("cinnabar", "Cinnabar", "Cinabrio"),
    ("polished_cinnabar", "Polished Cinnabar", "Cinabrio pulido"),
    ("cinnabar_bricks", "Cinnabar Bricks", "Ladrillos de cinabrio"),
    ("chiseled_cinnabar", "Chiseled Cinnabar", "Cinabrio cincelado"),
    ("sulfur", "Sulfur", "Azufre"),
    ("polished_sulfur", "Polished Sulfur", "Azufre pulido"),
    ("sulfur_bricks", "Sulfur Bricks", "Ladrillos de azufre"),
    ("chiseled_sulfur", "Chiseled Sulfur", "Azufre cincelado"),
    ("resin_block", "Block of Resin", "Bloque de resina"),
    ("resin_bricks", "Resin Bricks", "Ladrillos de resina"),
]

NEW = [
    ("deepslate", "Deepslate", "Pizarra profunda"),
    ("cobbled_deepslate", "Cobbled Deepslate", "Adoquín de pizarra profunda"),
    ("polished_deepslate", "Polished Deepslate", "Pizarra profunda pulida"),
    ("deepslate_bricks", "Deepslate Bricks", "Ladrillos de pizarra profunda"),
    ("deepslate_tiles", "Deepslate Tiles", "Baldosas de pizarra profunda"),
    ("chiseled_deepslate", "Chiseled Deepslate", "Pizarra profunda cincelada"),
    ("tuff", "Tuff", "Toba"),
    ("polished_tuff", "Polished Tuff", "Toba pulida"),
    ("tuff_bricks", "Tuff Bricks", "Ladrillos de toba"),
    ("calcite", "Calcite", "Calcita"),
    ("copper_block", "Copper Block", "Bloque de cobre"),
    ("exposed_copper", "Exposed Copper", "Cobre expuesto"),
    ("weathered_copper", "Weathered Copper", "Cobre erosionado"),
    ("oxidized_copper", "Oxidized Copper", "Cobre oxidado"),
    ("cut_copper", "Cut Copper", "Cobre cortado"),
    ("chiseled_copper", "Chiseled Copper", "Cobre cincelado"),
    ("copper_grate", "Copper Grate", "Rejilla de cobre"),
    ("copper_bulb", "Copper Bulb", "Bombilla de cobre"),
    ("blackstone", "Blackstone", "Piedra negra"),
    ("polished_blackstone", "Polished Blackstone", "Piedra negra pulida"),
    ("polished_blackstone_bricks", "Polished Blackstone Bricks", "Ladrillos de piedra negra pulida"),
    ("chiseled_polished_blackstone", "Chiseled Polished Blackstone", "Piedra negra pulida cincelada"),
    ("gilded_blackstone", "Gilded Blackstone", "Piedra negra dorada"),
    ("ancient_debris", "Ancient Debris", "Escombros antiguos"),
    ("netherite_block", "Block of Netherite", "Bloque de netherita"),
    ("crimson_planks", "Crimson Planks", "Tablones carmesí"),
    ("warped_planks", "Warped Planks", "Tablones distorsionados"),
    ("shroomlight", "Shroomlight", "Luz de hongo"),
    ("mangrove_planks", "Mangrove Planks", "Tablones de mangle"),
    ("mangrove_log", "Mangrove Log", "Tronco de mangle"),
    ("cherry_planks", "Cherry Planks", "Tablones de cerezo"),
    ("cherry_log", "Cherry Log", "Tronco de cerezo"),
    ("bamboo_planks", "Bamboo Planks", "Tablones de bambú"),
    ("bamboo_block", "Block of Bamboo", "Bloque de bambú"),
    ("moss_block", "Moss Block", "Bloque de musgo"),
    ("azalea_leaves", "Azalea Leaves", "Hojas de azalea"),
    ("flowering_azalea_leaves", "Flowering Azalea Leaves", "Hojas de azalea florida"),
    ("prismarine", "Prismarine", "Prismarina"),
    ("prismarine_bricks", "Prismarine Bricks", "Ladrillos de prismarina"),
    ("dark_prismarine", "Dark Prismarine", "Prismarina oscura"),
    ("sea_lantern", "Sea Lantern", "Linterna marina"),
    ("amethyst_block", "Block of Amethyst", "Bloque de amatista"),
    ("dripstone_block", "Dripstone Block", "Bloque de espeleotema"),
    ("sculk", "Sculk", "Sculk"),
    ("sculk_catalyst", "Sculk Catalyst", "Catalizador de sculk"),
    ("chiseled_nether_bricks", "Chiseled Nether Bricks", "Ladrillos del Nether cincelados"),
    ("cracked_nether_bricks", "Cracked Nether Bricks", "Ladrillos del Nether agrietados"),
    ("red_nether_bricks", "Red Nether Bricks", "Ladrillos del Nether rojos"),
    ("chiseled_stone_bricks", "Chiseled Stone Bricks", "Ladrillos de piedra cincelados"),
    ("cracked_stone_bricks", "Cracked Stone Bricks", "Ladrillos de piedra agrietados"),
    ("mossy_stone_bricks", "Mossy Stone Bricks", "Ladrillos de piedra con musgo"),
    ("cracked_deepslate_bricks", "Cracked Deepslate Bricks", "Ladrillos de pizarra profunda agrietados"),
    ("cracked_deepslate_tiles", "Cracked Deepslate Tiles", "Baldosas de pizarra profunda agrietadas"),
    ("chiseled_tuff_bricks", "Chiseled Tuff Bricks", "Ladrillos de toba cincelados"),
    ("mud_bricks", "Mud Bricks", "Ladrillos de barro"),
    ("cracked_polished_blackstone_bricks", "Cracked Polished Blackstone Bricks", "Ladrillos de piedra negra pulida agrietados"),
    ("end_stone_bricks", "End Stone Bricks", "Ladrillos de piedra del End"),
    ("quartz_bricks", "Quartz Bricks", "Ladrillos de cuarzo"),
    ("chiseled_resin_bricks", "Chiseled Resin Bricks", "Ladrillos de resina cincelados"),
    ("white_stained_glass", "White Stained Glass", "Cristal blanco"),
    ("orange_stained_glass", "Orange Stained Glass", "Cristal naranja"),
    ("magenta_stained_glass", "Magenta Stained Glass", "Cristal magenta"),
    ("light_blue_stained_glass", "Light Blue Stained Glass", "Cristal azul claro"),
    ("yellow_stained_glass", "Yellow Stained Glass", "Cristal amarillo"),
    ("lime_stained_glass", "Lime Stained Glass", "Cristal verde lima"),
    ("pink_stained_glass", "Pink Stained Glass", "Cristal rosa"),
    ("gray_stained_glass", "Gray Stained Glass", "Cristal gris"),
    ("light_gray_stained_glass", "Light Gray Stained Glass", "Cristal gris claro"),
    ("cyan_stained_glass", "Cyan Stained Glass", "Cristal cian"),
    ("purple_stained_glass", "Purple Stained Glass", "Cristal morado"),
    ("blue_stained_glass", "Blue Stained Glass", "Cristal azul"),
    ("brown_stained_glass", "Brown Stained Glass", "Cristal marrón"),
    ("green_stained_glass", "Green Stained Glass", "Cristal verde"),
    ("red_stained_glass", "Red Stained Glass", "Cristal rojo"),
    ("black_stained_glass", "Black Stained Glass", "Cristal negro"),
]


# --- Additional decorative cubes (atlas 2) ---------------------------------
# The definitive missing-cube list: colour families, stone/terrain blocks,
# decorative cubes, the remaining wood variants, copper oxidation variants and
# the optional ore/storage cubes. Everything here is a 16x16 full-cube texture
# and goes to a second 256x256 atlas so the original 16x16 tile UVs continue to
# work unchanged. Block IDs 2000+ also provide their own ItemBlock slots above
# the vanilla item namespace.
COLORS = [
    "white", "orange", "magenta", "light_blue", "yellow", "lime", "pink",
    "gray", "light_gray", "cyan", "purple", "blue", "brown", "green", "red",
    "black",
]
COLOR_ES = {
    "white": "blanco", "orange": "naranja", "magenta": "magenta",
    "light_blue": "azul claro", "yellow": "amarillo", "lime": "verde lima",
    "pink": "rosa", "gray": "gris", "light_gray": "gris claro",
    "cyan": "cian", "purple": "morado", "blue": "azul", "brown": "marrón",
    "green": "verde", "red": "rojo", "black": "negro",
}

MORE_FIXED = [
    ("granite", "Granito"), ("polished_granite", "Granito pulido"),
    ("diorite", "Diorita"), ("polished_diorite", "Diorita pulida"),
    ("andesite", "Andesita"), ("polished_andesite", "Andesita pulida"),
    ("smooth_stone", "Piedra lisa"),
    ("cut_sandstone", "Arenisca cortada"),
    ("chiseled_sandstone", "Arenisca cincelada"),
    ("smooth_sandstone", "Arenisca lisa"),
    ("red_sandstone", "Arenisca roja"),
    ("cut_red_sandstone", "Arenisca roja cortada"),
    ("chiseled_red_sandstone", "Arenisca roja cincelada"),
    ("smooth_red_sandstone", "Arenisca roja lisa"),
    ("quartz_block", "Bloque de cuarzo"),
    ("chiseled_quartz_block", "Cuarzo cincelado"),
    ("quartz_pillar", "Pilar de cuarzo"),
    ("smooth_quartz", "Cuarzo liso"),
    ("purpur_block", "Bloque de purpur"),
    ("purpur_pillar", "Pilar de purpur"),
    ("basalt", "Basalto"), ("polished_basalt", "Basalto pulido"),
    ("smooth_basalt", "Basalto liso"),
    ("chiseled_tuff", "Toba cincelada"),
    ("coarse_dirt", "Tierra estéril"), ("podzol", "Podzol"),
    ("rooted_dirt", "Tierra con raíces"), ("mud", "Barro"),
    ("packed_mud", "Barro compactado"), ("red_sand", "Arena roja"),
    ("pale_moss_block", "Bloque de musgo pálido"),
    ("muddy_mangrove_roots", "Raíces de mangle embarradas"),
    ("bone_block", "Bloque de hueso"),
    ("dried_kelp_block", "Bloque de algas secas"),
    ("hay_block", "Bloque de heno"),
    ("honeycomb_block", "Bloque de panal"),
    ("ochre_froglight", "Luz de rana ocre"),
    ("verdant_froglight", "Luz de rana verdosa"),
    ("pearlescent_froglight", "Luz de rana nacarada"),
    ("dead_brain_coral_block", "Bloque de coral muerto (cerebro)"),
    ("dead_bubble_coral_block", "Bloque de coral muerto (burbuja)"),
    ("dead_fire_coral_block", "Bloque de coral muerto (fuego)"),
    ("dead_horn_coral_block", "Bloque de coral muerto (cuerno)"),
    ("dead_tube_coral_block", "Bloque de coral muerto (tubo)"),
    ("soul_soil", "Tierra de almas"),
    ("nether_wart_block", "Bloque de verruga del Nether"),
    ("warped_wart_block", "Bloque de verruga distorsionada"),
    ("exposed_cut_copper", "Cobre cortado expuesto"),
    ("weathered_cut_copper", "Cobre cortado erosionado"),
    ("oxidized_cut_copper", "Cobre cortado oxidado"),
    ("exposed_chiseled_copper", "Cobre cincelado expuesto"),
    ("weathered_chiseled_copper", "Cobre cincelado erosionado"),
    ("oxidized_chiseled_copper", "Cobre cincelado oxidado"),
    ("exposed_copper_grate", "Rejilla de cobre expuesta"),
    ("weathered_copper_grate", "Rejilla de cobre erosionada"),
    ("oxidized_copper_grate", "Rejilla de cobre oxidada"),
    ("coal_block", "Bloque de carbón"),
    ("emerald_block", "Bloque de esmeralda"),
    ("emerald_ore", "Mena de esmeralda"),
    ("raw_iron_block", "Bloque de hierro en bruto"),
    ("raw_copper_block", "Bloque de cobre en bruto"),
    ("raw_gold_block", "Bloque de oro en bruto"),
    ("copper_ore", "Mena de cobre"),
    ("nether_gold_ore", "Mena de oro del Nether"),
    ("nether_quartz_ore", "Mena de cuarzo del Nether"),
    ("deepslate_coal_ore", "Mena de carbón de pizarra profunda"),
    ("deepslate_copper_ore", "Mena de cobre de pizarra profunda"),
    ("deepslate_iron_ore", "Mena de hierro de pizarra profunda"),
    ("deepslate_gold_ore", "Mena de oro de pizarra profunda"),
    ("deepslate_redstone_ore", "Mena de redstone de pizarra profunda"),
    ("deepslate_lapis_ore", "Mena de lapislázuli de pizarra profunda"),
    ("deepslate_diamond_ore", "Mena de diamante de pizarra profunda"),
    ("deepslate_emerald_ore", "Mena de esmeralda de pizarra profunda"),
]

WOOD_ES = {
    "acacia": "acacia", "dark_oak": "roble oscuro", "pale_oak": "roble pálido",
    "poplar": "álamo", "oak": "roble", "spruce": "abeto", "birch": "abedul",
    "jungle": "jungla", "cherry": "cerezo", "mangrove": "mangle",
    "crimson": "carmesí", "warped": "distorsionado", "bamboo": "bambú",
}

def more_blocks():
    out = []
    for c in COLORS:
        out.append((c + "_concrete", "Concreto " + COLOR_ES[c]))
    out.append(("terracotta", "Terracota"))
    for c in COLORS:
        out.append((c + "_terracotta", "Terracota " + COLOR_ES[c]))
    for c in COLORS:
        out.append((c + "_glazed_terracotta", "Terracota esmaltada " + COLOR_ES[c]))
    out += MORE_FIXED
    for w in ("acacia", "dark_oak", "pale_oak"):
        es = WOOD_ES[w]
        out += [
            (w + "_planks", "Tablones de " + es),
            (w + "_log", "Tronco de " + es),
            (w + "_wood", "Madera de " + es),
            ("stripped_" + w + "_log", "Tronco de " + es + " sin corteza"),
            ("stripped_" + w + "_wood", "Madera de " + es + " sin corteza"),
            (w + "_leaves", "Hojas de " + es),
        ]
    es = WOOD_ES["poplar"]
    out += [
        ("poplar_planks", "Tablones de " + es),
        ("poplar_log", "Tronco de " + es),
        ("poplar_wood", "Madera de " + es),
        ("stripped_poplar_log", "Tronco de " + es + " sin corteza"),
        ("stripped_poplar_wood", "Madera de " + es + " sin corteza"),
        ("orange_poplar_leaves", "Hojas de álamo naranjas"),
        ("red_poplar_leaves", "Hojas de álamo rojas"),
        ("yellow_poplar_leaves", "Hojas de álamo amarillas"),
    ]
    for w in ("oak", "spruce", "birch", "jungle"):
        es = WOOD_ES[w]
        out += [
            (w + "_wood", "Madera de " + es),
            ("stripped_" + w + "_log", "Tronco de " + es + " sin corteza"),
            ("stripped_" + w + "_wood", "Madera de " + es + " sin corteza"),
        ]
    for w in ("cherry", "mangrove"):
        es = WOOD_ES[w]
        out += [
            (w + "_wood", "Madera de " + es),
            ("stripped_" + w + "_log", "Tronco de " + es + " sin corteza"),
            ("stripped_" + w + "_wood", "Madera de " + es + " sin corteza"),
            (w + "_leaves", "Hojas de " + es),
        ]
    for w in ("crimson", "warped"):
        es = WOOD_ES[w]
        out += [
            (w + "_stem", "Tallo de " + es),
            (w + "_hyphae", "Hifas de " + es),
            ("stripped_" + w + "_stem", "Tallo de " + es + " sin corteza"),
            ("stripped_" + w + "_hyphae", "Hifas de " + es + " sin corteza"),
        ]
    out += [
        ("bamboo_mosaic", "Mosaico de bambú"),
        ("stripped_bamboo_block", "Bloque de bambú sin corteza"),
    ]
    return out

# --- 26.3 Nether additions (from erluza 8087fd86) ----------------------------
# These live in the second block atlas (textureSet 3) and use a dedicated id
# range above the existing New Features cubes. Full cubes reuse the normal
# block renderer; kind 8 is a crossed plant/vine/fire sprite.
NETHER_BLOCK_FIRST_ID = 2200
NETHER_ICON_FIRST = 60

NETHER_BLOCKS = [
    dict(key="crimson_nylium", english="Crimson Nylium", spanish="Nylium carmesí",
         side="crimson_nylium_side", top="crimson_nylium", bottom="netherrack",
         kind=0, material=0, hardness=0.4, resistance=0.4, light=0.0, variant=0),
    dict(key="warped_nylium", english="Warped Nylium", spanish="Nylium distorsionado",
         side="warped_nylium_side", top="warped_nylium", bottom="netherrack",
         kind=0, material=0, hardness=0.4, resistance=0.4, light=0.0, variant=0),
    dict(key="crimson_fungus", english="Crimson Fungus", spanish="Hongo carmesí",
         side="crimson_fungus", top=None, bottom=None,
         kind=8, material=4, hardness=0.0, resistance=0.0, light=0.0, variant=0,
         icon_texture="crimson_fungus"),
    dict(key="warped_fungus", english="Warped Fungus", spanish="Hongo distorsionado",
         side="warped_fungus", top=None, bottom=None,
         kind=8, material=4, hardness=0.0, resistance=0.0, light=0.0, variant=0,
         icon_texture="warped_fungus"),
    dict(key="crimson_roots", english="Crimson Roots", spanish="Raíces carmesí",
         side="crimson_roots", top=None, bottom=None,
         kind=8, material=4, hardness=0.0, resistance=0.0, light=0.0, variant=0,
         icon_texture="crimson_roots"),
    dict(key="warped_roots", english="Warped Roots", spanish="Raíces distorsionadas",
         side="warped_roots", top=None, bottom=None,
         kind=8, material=4, hardness=0.0, resistance=0.0, light=0.0, variant=0,
         icon_texture="warped_roots"),
    dict(key="nether_sprouts", english="Nether Sprouts", spanish="Brotes del Nether",
         side="nether_sprouts", top=None, bottom=None,
         kind=8, material=4, hardness=0.0, resistance=0.0, light=0.0, variant=0,
         icon_texture="nether_sprouts"),
    # Mojang 1.16.5 splits each vine into a head block (the tip, with its own
    # texture) and a _plant body block; the Nether generation places both.
    dict(key="weeping_vines", english="Weeping Vines", spanish="Enredaderas lloronas",
         side="weeping_vines", top=None, bottom=None,
         kind=8, material=5, hardness=0.0, resistance=0.0, light=0.0, variant=1,
         icon_texture="weeping_vines"),
    dict(key="twisting_vines", english="Twisting Vines", spanish="Enredaderas retorcidas",
         side="twisting_vines", top=None, bottom=None,
         kind=8, material=5, hardness=0.0, resistance=0.0, light=0.0, variant=1,
         icon_texture="twisting_vines"),
    dict(key="magma_block", english="Magma Block", spanish="Bloque de magma",
         side="magma", top=None, bottom=None,
         kind=0, material=0, hardness=0.5, resistance=0.5, light=3.0, variant=0),
    dict(key="crying_obsidian", english="Crying Obsidian", spanish="Obsidiana llorona",
         side="crying_obsidian", top=None, bottom=None,
         kind=0, material=0, hardness=50.0, resistance=1200.0, light=10.0, variant=0),
    dict(key="soul_fire", english="Soul Fire", spanish="Fuego de alma",
         side="soul_fire_0", top=None, bottom=None,
         kind=8, material=5, hardness=0.0, resistance=0.0, light=10.0, variant=2,
         icon_texture="soul_fire_0"),
    dict(key="soul_torch", english="Soul Torch", spanish="Antorcha de alma",
         side="soul_torch", top=None, bottom=None,
         kind=8, material=4, hardness=0.0, resistance=0.0, light=10.0, variant=2,
         icon_texture="soul_torch"),
    # Mojang 1.16.5 Lantern (kind 15): the template_lantern model, Material.METAL,
    # strength 3.5, light 10, and the item/soul_lantern.png sprite as its item.
    dict(key="soul_lantern", english="Soul Lantern", spanish="Linterna de alma",
         side="soul_lantern", top=None, bottom=None,
         kind=15, material=6, hardness=3.5, resistance=3.5, light=10.0, variant=0,
         icon_item="soul_lantern"),
    dict(key="respawn_anchor", english="Respawn Anchor", spanish="Ancla de reaparición",
         side="respawn_anchor_side0", top="respawn_anchor_top", bottom="respawn_anchor_bottom",
         kind=0, material=0, hardness=50.0, resistance=1200.0, light=0.0, variant=0),
    dict(id=2233, key="crimson_fence", english="Crimson Fence", spanish="Cerca carmesí",
         side="crimson_planks", top=None, bottom=None,
         kind=11, material=3, hardness=2.0, resistance=3.0, light=0.0, variant=0),
    dict(id=2234, key="warped_fence", english="Warped Fence", spanish="Cerca distorsionada",
         side="warped_planks", top=None, bottom=None,
         kind=11, material=3, hardness=2.0, resistance=3.0, light=0.0, variant=0),
    dict(id=2235, key="crimson_trapdoor", english="Crimson Trapdoor", spanish="Trampilla carmesí",
         side="crimson_planks", top=None, bottom=None,
         kind=12, material=3, hardness=3.0, resistance=3.0, light=0.0, variant=0),
    dict(id=2236, key="warped_trapdoor", english="Warped Trapdoor", spanish="Trampilla distorsionada",
         side="warped_planks", top=None, bottom=None,
         kind=12, material=3, hardness=3.0, resistance=3.0, light=0.0, variant=0),
    dict(id=2237, key="crimson_button", english="Crimson Button", spanish="Botón carmesí",
         side="crimson_planks", top=None, bottom=None,
         kind=13, material=3, hardness=0.5, resistance=0.5, light=0.0, variant=0),
    dict(id=2238, key="warped_button", english="Warped Button", spanish="Botón distorsionado",
         side="warped_planks", top=None, bottom=None,
         kind=13, material=3, hardness=0.5, resistance=0.5, light=0.0, variant=0),
    dict(id=2239, key="crimson_pressure_plate", english="Crimson Pressure Plate", spanish="Placa de presión carmesí",
         side="crimson_planks", top=None, bottom=None,
         kind=14, material=3, hardness=0.5, resistance=0.5, light=0.0, variant=0),
    dict(id=2240, key="warped_pressure_plate", english="Warped Pressure Plate", spanish="Placa de presión distorsionada",
         side="warped_planks", top=None, bottom=None,
         kind=14, material=3, hardness=0.5, resistance=0.5, light=0.0, variant=0),
]

# 26.3 Nether slab pairs (strengths checked against Mojang 1.16.5 Blocks). kind 9 is the single block, kind 10 the double
# block. The single def's itemId stores the double block id so the item can
# merge two halves without a second table.
NETHER_SLABS = [
    ("nether_brick_slab", "Nether Brick Slab", "Losa de ladrillos del Nether",
     "nether_bricks", "nether_bricks", "nether_bricks", 2215, 2216, 2.0, 6.0, 0),
    ("red_nether_brick_slab", "Red Nether Brick Slab", "Losa de ladrillos del Nether rojos",
     "red_nether_bricks", "red_nether_bricks", "red_nether_bricks", 2217, 2218, 2.0, 6.0, 0),
    ("blackstone_slab", "Blackstone Slab", "Losa de piedra negra",
     "blackstone", "blackstone_top", "blackstone_top", 2219, 2220, 2.0, 6.0, 0),
    ("polished_blackstone_slab", "Polished Blackstone Slab", "Losa de piedra negra pulida",
     "polished_blackstone", "polished_blackstone", "polished_blackstone", 2221, 2222, 2.0, 6.0, 0),
    ("polished_blackstone_brick_slab", "Polished Blackstone Brick Slab", "Losa de ladrillos de piedra negra pulida",
     "polished_blackstone_bricks", "polished_blackstone_bricks", "polished_blackstone_bricks", 2223, 2224, 2.0, 6.0, 0),
    ("quartz_slab", "Quartz Slab", "Losa de cuarzo",
     "quartz_block_side", "quartz_block_top", "quartz_block_top", 2225, 2226, 2.0, 6.0, 0),
    ("smooth_quartz_slab", "Smooth Quartz Slab", "Losa de cuarzo liso",
     "quartz_block_bottom", "quartz_block_bottom", "quartz_block_bottom", 2227, 2228, 2.0, 6.0, 0),
    ("crimson_slab", "Crimson Slab", "Losa carmesí",
     "crimson_planks", "crimson_planks", "crimson_planks", 2229, 2230, 2.0, 3.0, 3),
    ("warped_slab", "Warped Slab", "Losa distorsionada",
     "warped_planks", "warped_planks", "warped_planks", 2231, 2232, 2.0, 3.0, 3),
]

# Body blocks of the vines (Blocks.WEEPING_VINES_PLANT / TWISTING_VINES_PLANT
# in Mojang 1.16.5): no item and not in the creative tabs. They go after
# every other def so the runtime ids of the existing blocks do not move.
NETHER_VINE_PLANTS = [
    dict(id=2241, key="weeping_vines_plant", english="Weeping Vines Plant", spanish="Enredaderas lloronas",
         side="weeping_vines_plant", top=None, bottom=None,
         kind=8, material=5, hardness=0.0, resistance=0.0, light=0.0, variant=1,
         icon_texture="weeping_vines"),
    dict(id=2242, key="twisting_vines_plant", english="Twisting Vines Plant", spanish="Enredaderas retorcidas",
         side="twisting_vines_plant", top=None, bottom=None,
         kind=8, material=5, hardness=0.0, resistance=0.0, light=0.0, variant=1,
         icon_texture="twisting_vines"),
]

# Mojang 1.16.5 blocks of the bastion remnant / ruined portal templates
# (buzon 166 step 1), after every other def so no existing id moves. kind 15
# Lantern, 16 ChainBlock, 17 WallBlock (textured with its base block), 0 cube.
# material 6 = Material.METAL, 7 = HEAVY_METAL. Strengths from Blocks.java.
NETHER_STRUCTURE_BLOCKS = [
    dict(id=2243, key="lantern", english="Lantern", spanish="Farol",
         side="lantern", top=None, bottom=None,
         kind=15, material=6, hardness=3.5, resistance=3.5, light=15.0, variant=0,
         icon=83, icon_item="lantern"),
    dict(id=2244, key="chain", english="Chain", spanish="Cadena",
         side="chain", top=None, bottom=None,
         kind=16, material=6, hardness=5.0, resistance=6.0, light=0.0, variant=0,
         icon=84, icon_item="chain"),
    dict(id=2245, key="blackstone_wall", english="Blackstone Wall", spanish="Muro de piedra negra",
         side="blackstone", top=None, bottom=None,
         kind=17, material=0, hardness=1.5, resistance=6.0, light=0.0, variant=0),
    # The wall draws with Block::stoneBrick (the port's own stone bricks, like
    # the stone bricks of the same templates); "side" only reuses a tile.
    dict(id=2246, key="stone_brick_wall", english="Stone Brick Wall", spanish="Muro de ladrillos de piedra",
         side="blackstone", top=None, bottom=None,
         kind=17, material=0, hardness=1.5, resistance=6.0, light=0.0, variant=0),
    dict(id=2247, key="lodestone", english="Lodestone", spanish="Magnetita",
         side="lodestone_side", top="lodestone_top", bottom="lodestone_top",
         kind=0, material=7, hardness=3.5, resistance=3.5, light=0.0, variant=0),
]

MORE_KEYS = [k for k, _ in more_blocks()]
MORE_LEAVES = {k for k in MORE_KEYS if k.endswith("_leaves")}
MORE_WOOD = set()
for w in WOOD_ES:
    MORE_WOOD.update({
        w + "_planks", w + "_log", w + "_wood", w + "_stem", w + "_hyphae",
        "stripped_" + w + "_log", "stripped_" + w + "_wood",
        "stripped_" + w + "_stem", "stripped_" + w + "_hyphae",
        w + "_leaves", "bamboo_mosaic", "stripped_bamboo_block",
    })
MORE_CUTOUT = set(MORE_LEAVES)
MORE_CUTOUT.update({
    "exposed_copper_grate", "weathered_copper_grate", "oxidized_copper_grate",
})

BEDS = [
    ("white", "White Bed", "Cama blanca", (255, 255, 255)),
    ("orange", "Orange Bed", "Cama naranja", (249, 128, 29)),
    ("magenta", "Magenta Bed", "Cama magenta", (199, 78, 189)),
    ("light_blue", "Light Blue Bed", "Cama azul claro", (58, 179, 218)),
    ("yellow", "Yellow Bed", "Cama amarilla", (254, 216, 61)),
    ("lime", "Lime Bed", "Cama verde lima", (128, 199, 31)),
    ("pink", "Pink Bed", "Cama rosa", (243, 139, 170)),
    ("gray", "Gray Bed", "Cama gris", (71, 79, 82)),
    ("light_gray", "Light Gray Bed", "Cama gris claro", (157, 157, 151)),
    ("cyan", "Cyan Bed", "Cama cian", (22, 156, 156)),
    ("purple", "Purple Bed", "Cama morada", (137, 50, 184)),
    ("blue", "Blue Bed", "Cama azul", (60, 68, 170)),
    ("brown", "Brown Bed", "Cama marrón", (131, 84, 50)),
    ("green", "Green Bed", "Cama verde", (94, 124, 22)),
    ("red", "Red Bed", "Cama roja", (176, 46, 38)),
    ("black", "Black Bed", "Cama negra", (29, 29, 33)),
]

SIGNS = [
    ("acacia", "Acacia Sign", "Cartel de acacia", (186, 99, 55)),
    ("bamboo", "Bamboo Sign", "Cartel de bambú", (198, 164, 74)),
    ("birch", "Birch Sign", "Cartel de abedul", (215, 203, 141)),
    ("cherry", "Cherry Sign", "Cartel de cerezo", (224, 166, 160)),
    ("crimson", "Crimson Sign", "Cartel carmesí", (154, 74, 106)),
    ("dark_oak", "Dark Oak Sign", "Cartel de roble oscuro", (74, 47, 27)),
    ("jungle", "Jungle Sign", "Cartel de jungla", (180, 104, 75)),
    ("mangrove", "Mangrove Sign", "Cartel de mangle", (138, 74, 58)),
    ("pale_oak", "Pale Oak Sign", "Cartel de roble pálido", (216, 199, 168)),
    ("poplar", "Poplar Sign", "Cartel de álamo", (183, 164, 106)),
    ("spruce", "Spruce Sign", "Cartel de abeto", (107, 74, 47)),
    ("warped", "Warped Sign", "Cartel distorsionado", (58, 142, 138)),
]

# Stairs use the same model as 26.3. Existing oak/cobblestone/brick/stone
# brick/nether brick stairs are vanilla blocks and deliberately excluded.
STAIR_BASES = [
    # wood
    ("acacia", "Acacia", "acacia"),
    ("bamboo_mosaic", "Bamboo Mosaic", "mosaico de bambú"),
    ("bamboo", "Bamboo", "bambú"),
    ("birch", "Birch", "abedul"),
    ("cherry", "Cherry", "cerezo"),
    ("crimson", "Crimson", "carmesí"),
    ("dark_oak", "Dark Oak", "roble oscuro"),
    ("jungle", "Jungle", "jungla"),
    ("mangrove", "Mangrove", "mangle"),
    ("pale_oak", "Pale Oak", "roble pálido"),
    ("poplar", "Poplar", "álamo"),
    ("spruce", "Spruce", "abeto"),
    ("warped", "Warped", "distorsionado"),
    # stone / mineral / brick
    ("andesite", "Andesite", "andesita"),
    ("blackstone", "Blackstone", "piedra negra"),
    ("cinnabar_brick", "Cinnabar Brick", "ladrillos de cinabrio"),
    ("cinnabar", "Cinnabar", "cinabrio"),
    ("cobbled_deepslate", "Cobbled Deepslate", "adoquín de pizarra profunda"),
    ("dark_prismarine", "Dark Prismarine", "prismarina oscura"),
    ("deepslate_brick", "Deepslate Brick", "ladrillos de pizarra profunda"),
    ("deepslate_tile", "Deepslate Tile", "baldosas de pizarra profunda"),
    ("diorite", "Diorite", "diorita"),
    ("end_stone_brick", "End Stone Brick", "ladrillos de piedra del End"),
    ("granite", "Granite", "granito"),
    ("mossy_cobblestone", "Mossy Cobblestone", "adoquín con musgo"),
    ("mossy_stone_brick", "Mossy Stone Brick", "ladrillos de piedra con musgo"),
    ("mud_brick", "Mud Brick", "ladrillos de barro"),
    ("polished_andesite", "Polished Andesite", "andesita pulida"),
    ("polished_blackstone_brick", "Polished Blackstone Brick", "ladrillos de piedra negra pulida"),
    ("polished_blackstone", "Polished Blackstone", "piedra negra pulida"),
    ("polished_cinnabar", "Polished Cinnabar", "cinabrio pulido"),
    ("polished_deepslate", "Polished Deepslate", "pizarra profunda pulida"),
    ("polished_diorite", "Polished Diorite", "diorita pulida"),
    ("polished_granite", "Polished Granite", "granito pulido"),
    ("polished_sulfur", "Polished Sulfur", "azufre pulido"),
    ("polished_tuff", "Polished Tuff", "toba pulida"),
    ("prismarine_brick", "Prismarine Brick", "ladrillos de prismarina"),
    ("prismarine", "Prismarine", "prismarina"),
    ("purpur", "Purpur", "purpur"),
    ("quartz", "Quartz", "cuarzo"),
    ("red_nether_brick", "Red Nether Brick", "ladrillos del Nether rojos"),
    ("red_sandstone", "Red Sandstone", "arenisca roja"),
    ("resin_brick", "Resin Brick", "ladrillos de resina"),
    ("sandstone", "Sandstone", "arenisca"),
    ("smooth_quartz", "Smooth Quartz", "cuarzo liso"),
    ("smooth_red_sandstone", "Smooth Red Sandstone", "arenisca roja lisa"),
    ("smooth_sandstone", "Smooth Sandstone", "arenisca lisa"),
    ("stone", "Stone", "piedra"),
    ("sulfur_brick", "Sulfur Brick", "ladrillos de azufre"),
    ("sulfur", "Sulfur", "azufre"),
    ("tuff_brick", "Tuff Brick", "ladrillos de toba"),
    ("tuff", "Tuff", "toba"),
    # copper
    ("cut_copper", "Cut Copper", "cobre cortado"),
    ("exposed_cut_copper", "Exposed Cut Copper", "cobre cortado expuesto"),
    ("oxidized_cut_copper", "Oxidized Cut Copper", "cobre cortado oxidado"),
    ("weathered_cut_copper", "Weathered Cut Copper", "cobre cortado erosionado"),
]

STAIR_WOOD = {
    "acacia", "bamboo_mosaic", "bamboo", "birch", "cherry", "crimson",
    "dark_oak", "jungle", "mangrove", "pale_oak", "poplar", "spruce", "warped",
}
STAIR_COPPER = {
    "cut_copper", "exposed_cut_copper", "oxidized_cut_copper", "weathered_cut_copper",
}
STAIR_STATS = {
    "quartz": (0.8, 0.8), "smooth_quartz": (0.8, 0.8),
    "sandstone": (0.8, 0.8), "smooth_sandstone": (0.8, 0.8),
    "red_sandstone": (0.8, 0.8), "smooth_red_sandstone": (0.8, 0.8),
    "end_stone_brick": (3.0, 9.0),
    "mud_brick": (1.5, 3.0),
    "cobbled_deepslate": (3.5, 6.0), "deepslate_brick": (3.5, 6.0),
    "deepslate_tile": (3.5, 6.0), "polished_deepslate": (3.5, 6.0),
}

# Main non-block copper/netherite items from 26.3. Horse/nautilus armor,
# spawn eggs and the smithing template are intentionally omitted: 1.2.5 has
# no horse, nautilus or smithing-table system to make them functional.
# kind: 0 material, 1 sword, 2 pickaxe, 3 axe, 4 shovel, 5 hoe,
#       6 helmet, 7 chestplate, 8 leggings, 9 boots, 10 spear.
# material: 0 copper, 1 netherite.
CRAFT_ITEMS = [
    ("copper_ingot", "Copper Ingot", "Lingote de cobre", 0, 0),
    ("copper_nugget", "Copper Nugget", "Pepita de cobre", 0, 0),
    ("raw_copper", "Raw Copper", "Cobre en bruto", 0, 0),
    ("copper_sword", "Copper Sword", "Espada de cobre", 1, 0),
    ("copper_pickaxe", "Copper Pickaxe", "Pico de cobre", 2, 0),
    ("copper_axe", "Copper Axe", "Hacha de cobre", 3, 0),
    ("copper_shovel", "Copper Shovel", "Pala de cobre", 4, 0),
    ("copper_hoe", "Copper Hoe", "Azada de cobre", 5, 0),
    ("copper_helmet", "Copper Helmet", "Casco de cobre", 6, 0),
    ("copper_chestplate", "Copper Chestplate", "Pechera de cobre", 7, 0),
    ("copper_leggings", "Copper Leggings", "Grebas de cobre", 8, 0),
    ("copper_boots", "Copper Boots", "Botas de cobre", 9, 0),
    ("copper_spear", "Copper Spear", "Lanza de cobre", 10, 0),
    ("netherite_scrap", "Netherite Scrap", "Fragmento de netherita", 0, 1),
    ("netherite_ingot", "Netherite Ingot", "Lingote de netherita", 0, 1),
    ("netherite_sword", "Netherite Sword", "Espada de netherita", 1, 1),
    ("netherite_pickaxe", "Netherite Pickaxe", "Pico de netherita", 2, 1),
    ("netherite_axe", "Netherite Axe", "Hacha de netherita", 3, 1),
    ("netherite_shovel", "Netherite Shovel", "Pala de netherita", 4, 1),
    ("netherite_hoe", "Netherite Hoe", "Azada de netherita", 5, 1),
    ("netherite_helmet", "Netherite Helmet", "Casco de netherita", 6, 1),
    ("netherite_chestplate", "Netherite Chestplate", "Pechera de netherita", 7, 1),
    ("netherite_leggings", "Netherite Leggings", "Grebas de netherita", 8, 1),
    ("netherite_boots", "Netherite Boots", "Botas de netherita", 9, 1),
    ("netherite_spear", "Netherite Spear", "Lanza de netherita", 10, 1),
    # Mojang 1.16.5 Items.IRON_NUGGET (buzon 166: bastion loot), appended so no
    # item id moves. Its sprite comes from the 1.16.5 assets (CRAFT_ITEMS_1165).
    ("iron_nugget", "Iron Nugget", "Pepita de hierro", 0, 0),
]
CRAFT_ITEMS_1165 = {"iron_nugget"}
SOUL_PARTICLE_FIRST_ICON = 112
GLOWING_ICON_X, GLOWING_ICON_Y = 0, 224
# Mojang 1.16.5 item/generated sprites of the items in NewFeature1165Items
# (icon indices must match Mojang1165Items there).
MOJANG1165_ITEM_ICONS = {
    "music_disc_pigstep": 54,
    "spectral_arrow": 55,
    "crossbow_standby": 56,
    "crossbow_pulling_0": 57,
    "crossbow_pulling_1": 58,
    "crossbow_pulling_2": 59,
    "crossbow_arrow": 85,
    "crossbow_firework": 86,
    "warped_fungus_on_a_stick": 87,
}

GLASS = {key for key, _, _ in NEW if key.endswith("_stained_glass")}
CUTOUT = {"copper_grate", "azalea_leaves", "flowering_azalea_leaves"} | MORE_CUTOUT
LEAVES = {"azalea_leaves", "flowering_azalea_leaves"} | MORE_LEAVES
COPPER = {
    "copper_block", "exposed_copper", "weathered_copper", "oxidized_copper",
    "cut_copper", "chiseled_copper", "copper_grate", "copper_bulb",
    "exposed_cut_copper", "weathered_cut_copper", "oxidized_cut_copper",
    "exposed_chiseled_copper", "weathered_chiseled_copper", "oxidized_chiseled_copper",
    "exposed_copper_grate", "weathered_copper_grate", "oxidized_copper_grate",
}
NEW_BLOCK_FIRST_ID = 2000

# Full block IDs: the first 85 keep 170-254. The 41 additions use the free
# 125-165 range so existing 101.0 worlds keep their block IDs.
TINTED_GLASS_ID = 125
BED_FIRST_ID = 126
SIGN_FIRST_ID = 142
BED_FIRST_ITEM = 2000
SIGN_FIRST_ITEM = 2016
# Real stair blocks live above the legacy 8-bit range. Four display blocks in
# the still-free 166..169 range hold their 3D inventory icons and placement
# items, one per 16 stair variants.
STAIR_FIRST_ID = 300
STAIR_DISPLAY_IDS = (166, 167, 168, 169)
CRAFT_FIRST_ITEM = 2030
CRAFT_FIRST_ICON = 28


def kind(key):
    if key in GLASS:
        return 2
    if key in CUTOUT:
        return 1
    return 0


def material(key):
    if key in GLASS:
        return 2
    if key in LEAVES:
        return 1
    if key in MORE_WOOD:
        return 3
    return 0


def stats(key):
    if key in GLASS:
        return 0.3, 0.1, 0.0
    if key in LEAVES:
        return 0.2, 0.2, 0.0
    if key.endswith("_concrete"):
        return 1.8, 1.8, 0.0
    if key.endswith("_glazed_terracotta"):
        return 1.4, 1.4, 0.0
    if key.endswith("_terracotta") or key == "terracotta":
        return 1.25, 4.2, 0.0
    if key in {
        "granite", "polished_granite", "diorite", "polished_diorite",
        "andesite", "polished_andesite", "chiseled_tuff",
    }:
        return 1.5, 6.0, 0.0
    if key == "smooth_stone":
        return 2.0, 6.0, 0.0
    if key in {
        "cut_sandstone", "chiseled_sandstone", "smooth_sandstone",
        "red_sandstone", "cut_red_sandstone", "chiseled_red_sandstone",
        "smooth_red_sandstone", "quartz_block", "chiseled_quartz_block",
        "quartz_pillar", "smooth_quartz",
    }:
        return 0.8, 0.8, 0.0
    if key in {"purpur_block", "purpur_pillar"}:
        return 1.5, 6.0, 0.0
    if key in {"basalt", "polished_basalt", "smooth_basalt"}:
        return 1.25, 4.2, 0.0
    if key in {
        "coarse_dirt", "podzol", "rooted_dirt", "mud", "red_sand",
        "pale_moss_block", "muddy_mangrove_roots",
    }:
        return 0.5, 0.5, 0.0
    if key == "packed_mud":
        return 1.0, 3.0, 0.0
    if key in {"bone_block"}:
        return 2.0, 2.0, 0.0
    if key in {"dried_kelp_block", "hay_block"}:
        return 0.5, 0.5, 0.0
    if key == "honeycomb_block":
        return 0.6, 0.6, 0.0
    if key in {"ochre_froglight", "verdant_froglight", "pearlescent_froglight"}:
        return 0.3, 0.3, 1.0
    if key.startswith("dead_") and key.endswith("_coral_block"):
        return 1.5, 6.0, 0.0
    if key in {"soul_soil", "nether_wart_block", "warped_wart_block"}:
        return 0.5 if key == "soul_soil" else 1.0, 0.5 if key == "soul_soil" else 1.0, 0.0
    if key in MORE_WOOD:
        return 2.0, 3.0, 0.0
    if key in {"coal_block", "emerald_block", "raw_iron_block", "raw_copper_block", "raw_gold_block"}:
        return 5.0, 6.0, 0.0
    if key.endswith("_ore"):
        return (4.5, 3.0, 0.0) if key.startswith("deepslate_") else (3.0, 3.0, 0.0)
    if key == "netherite_block":
        return 50.0, 1200.0, 0.0
    if key == "ancient_debris":
        return 30.0, 1200.0, 0.0
    if key == "shroomlight":
        return 1.0, 0.3333, 1.0
    if key == "sea_lantern":
        return 0.3, 0.1, 1.0
    if key == "amethyst_block":
        return 1.5, 0.5, 0.0
    if key == "dripstone_block":
        return 1.5, 0.3333, 0.0
    if key in ("sculk", "sculk_catalyst"):
        return 0.6, 0.2, 0.0
    if key == "moss_block":
        return 0.1, 0.0333, 0.0
    if key == "mud_bricks":
        return 1.5, 1.0, 0.0
    if key in COPPER:
        return 3.0, 2.0, 1.0 if key == "copper_bulb" else 0.0
    return 1.5, 2.0, 0.0


def strip_texture(value):
    if value is None:
        return None
    if isinstance(value, dict):
        value = value.get("sprite", "")
    return value.split("/")[-1]


def block_textures(jar, key):
    try:
        data = jar.read("assets/minecraft/models/block/%s.json" % key)
    except KeyError:
        return key, None, None
    model = json.loads(data)
    parent = model.get("parent", "")
    textures = model.get("textures", {})
    if parent.endswith("cube_column"):
        end = strip_texture(textures.get("end", key))
        return strip_texture(textures.get("side", key)), end, end
    if parent.endswith("cube_bottom_top"):
        return (strip_texture(textures.get("side", key)),
                strip_texture(textures.get("top", key)),
                strip_texture(textures.get("bottom", key)))
    if parent.endswith("template_glazed_terracotta"):
        pattern = strip_texture(textures.get("pattern", key))
        return pattern, pattern, pattern
    if parent in ("block/block", "minecraft:block/block"):
        side = strip_texture(textures.get("north") or textures.get("east") or
                             textures.get("south") or textures.get("west") or
                             textures.get("particle") or key)
        return (side,
                strip_texture(textures.get("up") or side),
                strip_texture(textures.get("down") or side))
    return strip_texture(textures.get("all", key)), None, None


def tint(image, color):
    image = image.convert("RGBA")
    px = image.load()
    for y in range(image.height):
        for x in range(image.width):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            gray = (r * 299 + g * 587 + b * 114) // 1000
            px[x, y] = (gray * color[0] // 255, gray * color[1] // 255,
                        gray * color[2] // 255, a)
    return image


def tint_bed(image, color):
    """Recolor the red blanket only; preserve the pillow and wood legs.

    The 1.2.5 bed art is a red blanket with shading in the red channel. Using
    luminance turns white beds grey because red (140, 19, 19) has a low luma.
    Scaling by the red channel keeps the painted highlights at full target
    colour and the dark seams dark, which is what the 26.3 beds look like.
    """
    image = image.convert("RGBA")
    px = image.load()
    for y in range(image.height):
        for x in range(image.width):
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            if r > g * 1.5 and r > b * 1.5 and abs(g - b) <= 24:
                px[x, y] = (min(255, r * color[0] // 183),
                            min(255, r * color[1] // 183),
                            min(255, r * color[2] // 183), a)
    return image


def alloc(tile_of, name, next_tile):
    if name not in tile_of:
        tile_of[name] = next_tile
        next_tile += 1
    return tile_of[name], next_tile


def first_frame(image):
    """Return a 16x16 tile from an animated 16xN (or larger) texture."""
    image = image.convert("RGBA")
    if image.size == (16, 16):
        return image
    if image.width != 16 or image.height != 16:
        image = image.crop((0, 0, min(16, image.width), min(16, image.height)))
    if image.size != (16, 16):
        image = image.resize((16, 16), Image.Resampling.NEAREST)
    return image


def build_merchant_atlas(jar):
    """Builds the 26.3 merchant GUI atlas (512x256) for newfeatures.pak.

    The GUI is the top-left 276x166 of villager.png; the transparent area to
    its right carries the arrow/out-of-stock/scroller sprites used by
    GuiMerchant. The same coordinates are constants in GuiMerchant.cpp.
    """
    gui_path = "assets/minecraft/textures/gui/container/villager.png"
    sprite_dir = "assets/minecraft/textures/gui/sprites/container/villager/"
    atlas = Image.open(io.BytesIO(jar.read(gui_path))).convert("RGBA")

    def paste(name, x, y):
        sprite = Image.open(io.BytesIO(jar.read(sprite_dir + name))).convert("RGBA")
        atlas.alpha_composite(sprite, (x, y))

    paste("trade_arrow.png", 280, 0)
    paste("trade_arrow_out_of_stock.png", 292, 0)
    paste("out_of_stock.png", 304, 0)
    paste("scroller.png", 334, 0)
    paste("scroller_disabled.png", 342, 0)

    out = os.path.join(STAGING, "assets", "gui", "merchant.png")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    atlas.save(out)
    print("merchant atlas: %s (%dx%d)" % (out, atlas.size[0], atlas.size[1]))


def main():
    if not os.path.isfile(JAR):
        raise SystemExit("Minecraft jar not found: %s (set MC_JAR)" % JAR)
    os.makedirs(TEXTURES, exist_ok=True)
    jar = zipfile.ZipFile(JAR)

    specs = []
    texture_names = set()

    # The 85 original cubes.
    for index, (key, english, spanish) in enumerate(EXISTING + NEW):
        side, top, bottom = block_textures(jar, key)
        specs.append({
            "id": 170 + index, "key": key, "english": english, "spanish": spanish,
            "side": side, "top": top, "bottom": bottom,
            "kind": kind(key), "material": material(key), "textureSet": 0,
            "itemId": 0, "variant": -1, "itemIcon": -1,
        })
        texture_names.add(side)
        if top:
            texture_names.add(top)
        if bottom:
            texture_names.add(bottom)

    # Tinted glass.
    side, top, bottom = block_textures(jar, "tinted_glass")
    specs.append({
        "id": TINTED_GLASS_ID, "key": "tinted_glass", "english": "Tinted Glass",
        "spanish": "Cristal tintado", "side": side, "top": top, "bottom": bottom,
        "kind": 3, "material": 2, "textureSet": 0, "itemId": 0, "variant": -1, "itemIcon": -1,
        "hardness": 0.3, "resistance": 0.1, "light": 0.0,
    })
    texture_names.add(side)

    # Beds: block atlas is separate; item icon is the 1.2.5 bed icon tinted.
    for i, (key, english, spanish, color) in enumerate(BEDS):
        specs.append({
            "id": BED_FIRST_ID + i, "key": "bed_" + key, "english": english,
            "spanish": spanish, "side": None, "top": None, "bottom": None,
            "kind": 4, "material": 1, "textureSet": 1, "itemId": BED_FIRST_ITEM + i,
            "variant": i, "itemIcon": i, "hardness": 0.2, "resistance": 0.0667,
            "light": 0.0, "color": color,
        })

    # Signs: 12 woods x post/wall. The block atlas carries each plank tile for
    # break particles; the sign renderer uses a separate 64x32 tinted texture.
    for i, (key, english, spanish, color) in enumerate(SIGNS):
        plank = key + "_planks"
        texture_names.add(plank)
        for wall in (0, 1):
            specs.append({
                "id": SIGN_FIRST_ID + i * 2 + wall,
                "key": "sign_" + key + ("_wall" if wall else ""),
                "english": (english.replace(" Sign", " Wall Sign") if wall else english),
                "spanish": spanish + (" en pared" if wall else ""),
                "side": None, "top": None, "bottom": None,
                "kind": 5 + wall, "material": 0, "textureSet": 2,
                "itemId": SIGN_FIRST_ITEM + i, "variant": i,
                "itemIcon": 16 + i, "hardness": 1.0, "resistance": 0.3333,
                "light": 0.0, "plank": plank, "wood": key, "color": color,
                "wall": wall,
            })

    # Stairs: 56 common 26.3 stairs, excluding the five vanilla stairs.
    for i, (base, english_base, spanish_base) in enumerate(STAIR_BASES):
        key = base + "_stairs"
        model = json.loads(jar.read("assets/minecraft/models/block/%s.json" % key))
        textures = model.get("textures", {})
        side = strip_texture(textures.get("side", base))
        top = strip_texture(textures.get("top", side))
        bottom = strip_texture(textures.get("bottom", side))
        texture_names.update((side, top, bottom))
        if base in STAIR_WOOD:
            stair_material, hardness, resistance = 3, 2.0, 3.0
        elif base in STAIR_COPPER:
            stair_material, hardness, resistance = 4, 3.0, 6.0
        else:
            stair_material = 0
            hardness, resistance = STAIR_STATS.get(base, (1.5, 6.0))
        display_index = i // 16
        specs.append({
            "id": STAIR_FIRST_ID + i, "key": key,
            "english": english_base + " Stairs",
            "spanish": "Escaleras de " + spanish_base,
            "side": side, "top": top, "bottom": bottom,
            "kind": 7, "material": stair_material, "textureSet": 0,
            "itemId": STAIR_DISPLAY_IDS[display_index], "variant": i % 16,
            "itemIcon": -1, "hardness": hardness, "resistance": resistance,
            "light": 0.0,
        })

    # Additional decorative cubes. They live on a second 256x256 atlas so
    # every tile keeps the native 16x16 texels and the existing RenderBlocks
    # UV math (16 tiles per row) stays untouched. IDs 2000+ leave the legacy
    # block/item ranges and the 12-bit chunk storage intact.
    lang = json.loads(jar.read("assets/minecraft/lang/en_us.json"))
    # The block ids above 255 must stay stable: worlds already saved with the
    # previous 101.0 build keep ids 2000..2177, so the ids are read back from
    # the current header and only brand-new keys take fresh ids. Reordering
    # the list then only changes the creative order, not block ids.
    stable_ids = {}
    for line in open(OUTPUT_HEADER):
        match = re.match(r'\s*\{(-?\d+),\s*-?\d+,\s*-?\d+,\s*-?\d+,.*"([a-z0-9_]+)",\s*"[^"]+",\s*"[^"]+"\},?$', line)
        if match:
            stable_ids[match.group(2)] = int(match.group(1))
    used_ids = set(stable_ids.values())

    more_specs_list = more_blocks()
    block_ids = {}
    next_new_id = NEW_BLOCK_FIRST_ID
    for key, _ in more_specs_list:
        if key in stable_ids:
            block_ids[key] = stable_ids[key]
            used_ids.add(stable_ids[key])
    for key, _ in more_specs_list:
        if key not in block_ids:
            while next_new_id in used_ids:
                next_new_id += 1
            block_ids[key] = next_new_id
            used_ids.add(next_new_id)
            next_new_id += 1

    for key, spanish in more_specs_list:
        side, top, bottom = block_textures(jar, key)
        if side is None:
            raise SystemExit("No texture mapping for %s" % key)
        texture_names.add(side)
        if top:
            texture_names.add(top)
        if bottom:
            texture_names.add(bottom)
        english = lang.get("block.minecraft." + key, key.replace("_", " ").title())
        specs.append({
            "id": block_ids[key], "key": key,
            "english": english, "spanish": spanish,
            "side": side, "top": top, "bottom": bottom,
            "kind": kind(key), "material": material(key), "textureSet": 3,
            "itemId": 0, "variant": -1, "itemIcon": -1,
        })

    # 26.3 Nether blocks. IDs are fixed so existing worlds keep their cubes
    # and the new set stays together above the old atlas-2 range.
    for i, spec in enumerate(NETHER_BLOCKS):
        specs.append({
            "id": spec.get("id", NETHER_BLOCK_FIRST_ID + i), "key": spec["key"],
            "english": spec["english"], "spanish": spec["spanish"],
            "side": spec["side"], "top": spec["top"], "bottom": spec["bottom"],
            "kind": spec["kind"], "material": spec["material"], "textureSet": 3,
            "itemId": 0, "variant": spec["variant"],
            "itemIcon": (NETHER_ICON_FIRST + i) if (spec["kind"] == 8 or spec.get("icon_item")) else -1,
            "iconTexture": spec.get("icon_texture"),
            "iconItem": spec.get("icon_item"),
            "hardness": spec["hardness"], "resistance": spec["resistance"],
            "light": spec["light"],
        })
        texture_names.add(spec["side"])
        if spec["top"]:
            texture_names.add(spec["top"])
        if spec["bottom"]:
            texture_names.add(spec["bottom"])
        if spec.get("icon_texture"):
            texture_names.add(spec["icon_texture"])

    for key, english, spanish, side, top, bottom, single_id, double_id, hardness, resistance, slab_material in NETHER_SLABS:
        for block_id, block_kind in ((single_id, 9), (double_id, 10)):
            specs.append({
                "id": block_id, "key": key + ("_double" if block_kind == 10 else ""),
                "english": english, "spanish": spanish,
                "side": side, "top": top, "bottom": bottom,
                "kind": block_kind, "material": slab_material, "textureSet": 3,
                "itemId": double_id if block_kind == 9 else 0,
                "variant": 0 if block_kind == 9 else single_id,
                "itemIcon": -1, "hardness": hardness, "resistance": resistance,
                "light": 0.0,
            })
            texture_names.add(side)
            if top:
                texture_names.add(top)
            if bottom:
                texture_names.add(bottom)

    for spec in NETHER_VINE_PLANTS:
        specs.append({
            "id": spec["id"], "key": spec["key"],
            "english": spec["english"], "spanish": spec["spanish"],
            "side": spec["side"], "top": None, "bottom": None,
            "kind": spec["kind"], "material": spec["material"], "textureSet": 3,
            "itemId": 0, "variant": spec["variant"], "itemIcon": -1,
            "hardness": spec["hardness"], "resistance": spec["resistance"],
            "light": spec["light"],
        })
        texture_names.add(spec["side"])

    for spec in NETHER_STRUCTURE_BLOCKS:
        specs.append({
            "id": spec["id"], "key": spec["key"],
            "english": spec["english"], "spanish": spec["spanish"],
            "side": spec["side"], "top": spec["top"], "bottom": spec["bottom"],
            "kind": spec["kind"], "material": spec["material"], "textureSet": 3,
            "itemId": 0, "variant": spec["variant"], "itemIcon": spec.get("icon", -1),
            "iconItem": spec.get("icon_item"),
            "hardness": spec["hardness"], "resistance": spec["resistance"],
            "light": spec["light"],
        })
        for name in (spec["side"], spec["top"], spec["bottom"]):
            if name:
                texture_names.add(name)

    # Extract every texture referenced by the block atlas (plus the bed wood).
    texture_names.add("oak_planks")
    for name in sorted(texture_names):
        original = os.path.join(MC1165_BLOCK_TEXTURES, name + ".png")
        if name in NETHER_1165_TEXTURES and os.path.exists(original):
            with open(original, "rb") as src:
                data = src.read()
        else:
            try:
                data = jar.read("assets/minecraft/textures/block/%s.png" % name)
            except KeyError:
                raise SystemExit("Missing texture in jar: %s" % name)
        with open(os.path.join(TEXTURES, name + ".png"), "wb") as out:
            out.write(data)

    # Assign block-atlas tiles in specs order. The original 85 use 0-93.
    tile_of = {}
    next_tile = 0
    for spec in specs:
        if spec["textureSet"] != 0:
            continue
        spec["tile"], next_tile = alloc(tile_of, spec["side"], next_tile)
        spec["topTile"], next_tile = alloc(tile_of, spec["top"], next_tile) if spec["top"] else (-1, next_tile)
        spec["bottomTile"], next_tile = alloc(tile_of, spec["bottom"], next_tile) if spec["bottom"] else (-1, next_tile)
    for spec in specs:
        if spec["textureSet"] == 2:
            spec["tile"], next_tile = alloc(tile_of, spec["plank"], next_tile)

    if next_tile > 256:
        raise SystemExit("Block atlas overflow: %d tiles" % next_tile)

    # Second atlas: native 16x16 tiles, same 16-column layout.
    tile_of2 = {}
    next_tile2 = 0
    for spec in specs:
        if spec["textureSet"] != 3:
            continue
        spec["tile"], next_tile2 = alloc(tile_of2, spec["side"], next_tile2)
        spec["topTile"], next_tile2 = (alloc(tile_of2, spec["top"], next_tile2)
                                       if spec["top"] else (-1, next_tile2))
        spec["bottomTile"], next_tile2 = (alloc(tile_of2, spec["bottom"], next_tile2)
                                          if spec["bottom"] else (-1, next_tile2))
    if next_tile2 > 256:
        raise SystemExit("Second block atlas overflow: %d tiles" % next_tile2)

    block_atlas = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    for name, tile in tile_of.items():
        image = first_frame(Image.open(os.path.join(TEXTURES, name + ".png")))
        block_atlas.paste(image, ((tile % 16) * 16, (tile // 16) * 16))

    block_atlas2 = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    for name, tile in tile_of2.items():
        image = first_frame(Image.open(os.path.join(TEXTURES, name + ".png")))
        block_atlas2.paste(image, ((tile % 16) * 16, (tile // 16) * 16))

    # Bed atlas: 16 colours, each a 3x2 tile area (base, +1, +2, +16, +17, +18).
    bed_atlas = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    # BlockBed addresses base, base+1, base-1+16, base+16, base+17, base+18.
    # Place each colour in a 4x2 cell with base at column 1,5,9,13 so the
    # renderer's offsets stay inside its own colour.
    bed_offsets = (0, 1, 15, 16, 17, 18)
    bed_base_tiles = []
    for i, (key, english, spanish, color) in enumerate(BEDS):
        row = (i // 4) * 2
        col = 1 + (i % 4) * 4
        base = row * 16 + col
        bed_base_tiles.append(base)
        for j, off in enumerate(bed_offsets):
            src = Image.open(os.path.join(ROOT, "resources", "newfeatures", "bed_base", "bed_%d.png" % j))
            bed_atlas.paste(tint_bed(src, color), (((base + off) % 16) * 16, ((base + off) // 16) * 16))
    # The bed's underside uses a wood tile; keep it outside the colour cells.
    oak_planks = Image.open(os.path.join(TEXTURES, "oak_planks.png")).convert("RGBA")
    bed_atlas.paste(oak_planks, ((128 % 16) * 16, (128 // 16) * 16))

    for spec in specs:
        if spec["kind"] == 4:
            spec["tile"] = bed_base_tiles[spec["variant"]]

    # Item atlas: 16 bed icons (tinted from the 1.2.5 bed item icon) + 12 sign icons.
    item_atlas = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    bed_icon_base = Image.open(os.path.join(ROOT, "resources", "newfeatures", "bed_item_base.png"))
    for i, (key, english, spanish, color) in enumerate(BEDS):
        item_atlas.paste(tint_bed(bed_icon_base, color), ((i % 16) * 16, (i // 16) * 16))
    for i, (key, english, spanish, color) in enumerate(SIGNS):
        data = jar.read("assets/minecraft/textures/item/%s_sign.png" % key)
        with open(os.path.join(tempfile.gettempdir(), "sign_item_%s.png") % key, "wb") as out:
            out.write(data)
        icon = Image.open(os.path.join(tempfile.gettempdir(), "sign_item_%s.png") % key).convert("RGBA")
        idx = 16 + i
        item_atlas.paste(icon, ((idx % 16) * 16, (idx // 16) * 16))

    # Main copper/netherite item icons, appended after the 28 bed/sign icons.
    items_root = os.path.join(ROOT, "resources", "newfeatures", "items")
    os.makedirs(items_root, exist_ok=True)
    for i, (key, english, spanish, craft_kind, craft_material) in enumerate(CRAFT_ITEMS):
        if key in CRAFT_ITEMS_1165:
            data = open(os.path.join(MC1165_ITEM_TEXTURES, key + ".png"), "rb").read()
        else:
            data = jar.read("assets/minecraft/textures/item/%s.png" % key)
        path = os.path.join(items_root, key + ".png")
        with open(path, "wb") as out:
            out.write(data)
        icon = Image.open(path).convert("RGBA")
        idx = CRAFT_FIRST_ICON + i
        item_atlas.paste(icon, ((idx % 16) * 16, (idx // 16) * 16))

    for key, idx in MOJANG1165_ITEM_ICONS.items():
        path = os.path.join(MC1165_ITEM_TEXTURES, key + ".png")
        item_atlas.paste(Image.open(path).convert("RGBA"), ((idx % 16) * 16, (idx // 16) * 16))

    # Mojang 1.16.5 particle/soul_0..10 (ParticleTypes.SOUL, soul speed): the
    # 11 animation frames at icons 112..122 (EntitySoulFX, layer 7).
    for i in range(11):
        path = os.path.join(os.path.dirname(MC1165_ITEM_TEXTURES), "particle", "soul_%d.png" % i)
        idx = SOUL_PARTICLE_FIRST_ICON + i
        item_atlas.paste(Image.open(path).convert("RGBA"), ((idx % 16) * 16, (idx // 16) * 16))

    # Mojang 1.16.5 block/soul_fire_0.png and soul_fire_1.png (16x512, 32 frames
    # each) side by side: BlockSoulFire1165 animates them (NewFeatures::soulFireFrame).
    soul_strip = Image.new("RGBA", (32, 512), (0, 0, 0, 0))
    for column, name in ((0, "soul_fire_0"), (16, "soul_fire_1")):
        soul_strip.paste(Image.open(os.path.join(MC1165_BLOCK_TEXTURES, name + ".png")).convert("RGBA"), (column, 0))
    os.makedirs(os.path.join(STAGING, "assets"), exist_ok=True)
    soul_strip.save(os.path.join(STAGING, "assets", "soul_fire_anim.png"))

    # Mojang 1.16.5 mob_effect/glowing.png (18x18 status icon, MobEffects.GLOWING)
    # at pixel GLOWING_ICON_X/Y of NewFeature1165Items.h (GuiInventory draws it).
    glowing = Image.open(os.path.join(os.path.dirname(MC1165_ITEM_TEXTURES), "mob_effect", "glowing.png")).convert("RGBA")
    assert item_atlas.crop((GLOWING_ICON_X, GLOWING_ICON_Y, GLOWING_ICON_X + 18, GLOWING_ICON_Y + 18)).getbbox() is None
    item_atlas.paste(glowing, (GLOWING_ICON_X, GLOWING_ICON_Y))

    # Mojang 1.16.5 entity/projectiles/spectral_arrow.png (SpectralArrowRenderer),
    # same 32x32 layout as item/arrows.png. Scaled to 128x128 (whole PSM-T8
    # pages, as the armor and signs); the arrow model's UVs are fractions.
    entity_root = os.path.join(STAGING, "assets", "entity")
    os.makedirs(entity_root, exist_ok=True)
    Image.open(os.path.join(os.path.dirname(MC1165_ITEM_TEXTURES), "entity", "projectiles", "spectral_arrow.png"))         .convert("RGBA").resize((128, 128), Image.NEAREST).save(os.path.join(entity_root, "spectral_arrow.png"))

    # Mojang 1.16.5 hoglin/zoglin (128x64, HoglinModel), piglin/piglin_brute
    # (64x64, PiglinModel) and strider (64x128, StriderModel) skins, kept at
    # their own power-of-two sizes (whole PSM-T8 pages).
    for folder, key in (("hoglin", "hoglin"), ("hoglin", "zoglin"),
                        ("piglin", "piglin"), ("piglin", "piglin_brute"),
                        ("strider", "strider"), ("strider", "strider_cold"), ("strider", "strider_saddle")):
        Image.open(os.path.join(os.path.dirname(MC1165_ITEM_TEXTURES), "entity", folder, key + ".png")) \
            .convert("RGBA").save(os.path.join(entity_root, key + ".png"))

    # Mojang 1.16.5 entity/shield_base_nopattern.png (64x64, ShieldModel), kept at 64x64 (whole PSM-T8 page).
    Image.open(os.path.join(os.path.dirname(MC1165_ITEM_TEXTURES), "entity", "shield_base_nopattern.png")) \
        .convert("RGBA").save(os.path.join(entity_root, "shield_base_nopattern.png"))

    # Nether plant/vine/fire item icons use the same 16x16 texture as the
    # crossed block sprite, pasted into the free item-atlas space.
    for spec in specs:
        icon = spec.get("itemIcon", -1)
        if icon < 0 or not (spec.get("iconTexture") or spec.get("iconItem")):
            continue
        if spec.get("iconItem"):
            # 1.16.5 item/generated sprite (lantern, soul lantern, chain).
            path = os.path.join(MC1165_ITEM_TEXTURES, spec["iconItem"] + ".png")
        else:
            path = os.path.join(TEXTURES, spec["iconTexture"] + ".png")
        item_atlas.paste(first_frame(Image.open(path)), ((icon % 16) * 16, (icon // 16) * 16))

    # Armor overlays. Modern equipment textures are 64x32; scale them to the
    # 128x64 PSM-T8 page so the external uploader never reads page padding.
    # Model UVs stay 0..1 because the whole image is scaled.
    armor_root = os.path.join(STAGING, "assets", "armor")
    os.makedirs(armor_root, exist_ok=True)
    armor_resource_root = os.path.join(ROOT, "resources", "newfeatures", "armor")
    os.makedirs(armor_resource_root, exist_ok=True)
    for key in ("copper", "netherite"):
        for layer, folder in ((1, "humanoid"), (2, "humanoid_leggings")):
            data = jar.read("assets/minecraft/textures/entity/equipment/%s/%s.png" % (folder, key))
            path = os.path.join(armor_resource_root, "%s_%d.png" % (key, layer))
            with open(path, "wb") as out:
                out.write(data)
            image = Image.open(path).convert("RGBA").resize((128, 64), Image.NEAREST)
            image.save(os.path.join(armor_root, "%s_%d.png" % (key, layer)))

    # Tinted sign board textures (64x32).
    sign_root = os.path.join(STAGING, "assets", "signs")
    os.makedirs(sign_root, exist_ok=True)
    sign_base = Image.open(os.path.join(ROOT, "resources", "newfeatures", "sign_base.png"))
    for key, english, spanish, color in SIGNS:
        # 128x64 is a whole PSM-T8 page; a 64x32 board would make the PS2
        # uploader read the page padding past the CPU buffer. Scaling the
        # whole board keeps the model's 0..1 UVs unchanged.
        tint(sign_base, color).resize((128, 64), Image.NEAREST).save(
            os.path.join(sign_root, key + ".png"))

    os.makedirs(STAGING, exist_ok=True)
    assets = os.path.join(STAGING, "assets")
    os.makedirs(assets, exist_ok=True)
    block_atlas.save(os.path.join(assets, "newfeatures.png"))
    block_atlas2.save(os.path.join(assets, "newfeatures2.png"))
    bed_atlas.save(os.path.join(assets, "newfeatures_beds.png"))
    item_atlas.save(os.path.join(assets, "newfeatures_items.png"))

    # Item definitions (beds and signs) and block list.
    item_specs = []
    for i, (key, english, spanish, color) in enumerate(BEDS):
        item_specs.append((BED_FIRST_ITEM + i, BED_FIRST_ID + i, -1, i, 0, "bed_" + key))
    for i, (key, english, spanish, color) in enumerate(SIGNS):
        item_specs.append((SIGN_FIRST_ITEM + i, SIGN_FIRST_ID + i * 2,
                           SIGN_FIRST_ID + i * 2 + 1, 16 + i, 1, "sign_" + key))

    # Block list: 85 original + 41 additions. Sections keep it readable.
    lines = ["# New features blocks / Bloques de New features",
             "# ID | English | Español"]
    for spec in specs:
        if 170 <= spec["id"] < NEW_BLOCK_FIRST_ID and spec["kind"] != 7:
            lines.append("%d | %s | %s" % (spec["id"], spec["english"], spec["spanish"]))
    lines.append("")
    lines.append("# Stairs / Escaleras")
    for spec in specs:
        if spec["kind"] == 7:
            lines.append("%d | %s | %s" % (spec["id"], spec["english"], spec["spanish"]))
    lines.append("")
    lines.append("# 101.0 additions / Agregados de 101.0")
    for spec in specs:
        if spec["id"] < 170:
            lines.append("%d | %s | %s" % (spec["id"], spec["english"], spec["spanish"]))
    lines.append("")
    lines.append("# Atlas 2 - decorative cubes / Cubos decorativos")
    for spec in specs:
        if spec["id"] >= NEW_BLOCK_FIRST_ID:
            lines.append("%d | %s | %s" % (spec["id"], spec["english"], spec["spanish"]))
    list_text = "\n".join(lines) + "\n"
    with open(OUTPUT_LIST, "w", encoding="utf-8") as out:
        out.write(list_text)
    with open(os.path.join(assets, "newfeatures_blocks.txt"), "w", encoding="utf-8") as out:
        out.write(list_text)

    item_lines = ["# New features items / Items de New features",
                  "# Item ID | English | Español"]
    for i, (key, english, spanish, craft_kind, craft_material) in enumerate(CRAFT_ITEMS):
        item_lines.append("%d | %s | %s" % (CRAFT_FIRST_ITEM + i, english, spanish))
    item_list_text = "\n".join(item_lines) + "\n"
    with open(OUTPUT_ITEM_LIST, "w", encoding="utf-8") as out:
        out.write(item_list_text)
    with open(os.path.join(assets, "newfeatures_items.txt"), "w", encoding="utf-8") as out:
        out.write(item_list_text)

    with open(OUTPUT_HEADER, "w", encoding="utf-8") as out:
        out.write("// From erluza 997144c6 + 8087fd86 (Nether): 26.3 NewFeatures catalog (IDs remapped contiguously in NewFeatures.cpp to 512..916 / 2300..2352).\n")
        out.write("// Generated by tools/make_newfeatures_pak.py. Do not edit.\n")
        out.write("#pragma once\n\n")
        out.write("struct NewFeatureDef\n{\n")
        out.write("    int id;\n    int tile;\n    int topTile;\n    int bottomTile;\n")
        out.write("    int kind;      // 0 opaque, 1 cutout, 2 glass, 3 tinted glass, 4 bed, 5 sign post, 6 sign wall, 7 stairs, 8 plant, 9 slab, 10 double slab, 11 fence, 12 trapdoor, 13 button, 14 pressure plate\n")
        out.write("    int material;  // 0 rock, 1 leaves, 2 glass, 3 wood\n")
        out.write("    int textureSet; // 0 block atlas, 1 bed atlas, 2 sign, 3 second block atlas\n")
        out.write("    int itemId;\n    int variant;\n    int itemIcon;\n")
        out.write("    float hardness;\n    float resistance;\n    float light;\n")
        out.write("    const char *key;\n    const char *english;\n    const char *spanish;\n")
        out.write("};\n\n")
        out.write("static const NewFeatureDef kNewFeatureDefs[] = {\n")
        for spec in specs:
            h = spec.get("hardness", stats(spec["key"])[0])
            r = spec.get("resistance", stats(spec["key"])[1])
            l = spec.get("light", stats(spec["key"])[2])
            out.write('    {%d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %.3ff, %.3ff, %.3ff, "%s", "%s", "%s"},\n' % (
                spec["id"], spec.get("tile", -1), spec.get("topTile", -1), spec.get("bottomTile", -1),
                spec["kind"], spec["material"], spec["textureSet"], spec["itemId"],
                spec["variant"], spec["itemIcon"], h, r, l,
                spec["key"], spec["english"], spec["spanish"]))
        out.write("};\n")
        out.write("static const int kNewFeatureDefCount = %d;\n\n" % len(specs))
        atlas2_ids = [spec["id"] for spec in specs if spec["textureSet"] == 3]
        out.write("static const int kNewFeatureAtlas2FirstId = %d;\n" %
                  (min(atlas2_ids) if atlas2_ids else -1))
        out.write("static const int kNewFeatureAtlas2LastId = %d;\n\n" %
                  (max(atlas2_ids) if atlas2_ids else -1))
        out.write("static const int kNewFeatureStairDisplayIds[] = {%s};\n" %
                  ", ".join(str(v) for v in STAIR_DISPLAY_IDS))
        out.write("static const int kNewFeatureStairDisplayCount = %d;\n\n" % len(STAIR_DISPLAY_IDS))
        out.write("struct NewFeatureItemDef\n{\n")
        out.write("    int id;\n    int blockId;\n    int wallBlockId;\n    int icon;\n    int kind; // 0 bed, 1 sign\n    const char *key;\n};\n\n")
        out.write("static const NewFeatureItemDef kNewFeatureItemDefs[] = {\n")
        for item in item_specs:
            out.write('    {%d, %d, %d, %d, %d, "%s"},\n' % item)
        out.write("};\n")
        out.write("static const int kNewFeatureItemDefCount = %d;\n\n" % len(item_specs))
        out.write("struct NewFeatureCraftItemDef\n{\n")
        out.write("    int id;         // internal Item id (shiftedIndex = 256 + id)\n")
        out.write("    int kind;       // 0 material, 1 sword, 2 pickaxe, 3 axe, 4 shovel, 5 hoe, 6 helmet, 7 chestplate, 8 leggings, 9 boots, 10 spear\n")
        out.write("    int material;   // 0 copper, 1 netherite\n")
        out.write("    int icon;       // newfeatures_items.png tile\n")
        out.write("    const char *key;\n    const char *english;\n    const char *spanish;\n")
        out.write("};\n\n")
        out.write("static const NewFeatureCraftItemDef kNewFeatureCraftItemDefs[] = {\n")
        for i, (key, english, spanish, craft_kind, craft_material) in enumerate(CRAFT_ITEMS):
            out.write('    {%d, %d, %d, %d, "%s", "%s", "%s"},\n' % (
                CRAFT_FIRST_ITEM + i, craft_kind, craft_material,
                CRAFT_FIRST_ICON + i, key, english, spanish))
        out.write("};\n")
        out.write("static const int kNewFeatureCraftItemCount = %d;\n" % len(CRAFT_ITEMS))

    build_merchant_atlas(jar)

    packer = os.path.join(ROOT, "scripts", "make_pak.py")
    subprocess.check_call([sys.executable, packer, STAGING, OUTPUT_PAK])

    print("blocks: %d, tiles: %d+%d, items: %d, craft items: %d, pak: %.1f KB" % (
        len(specs), next_tile, next_tile2, len(item_specs), len(CRAFT_ITEMS),
        os.path.getsize(OUTPUT_PAK) / 1024.0))
    print("list: %s" % OUTPUT_LIST)
    print("header: %s" % OUTPUT_HEADER)


if __name__ == "__main__":
    main()
