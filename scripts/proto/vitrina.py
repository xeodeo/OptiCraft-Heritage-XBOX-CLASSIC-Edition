#!/usr/bin/env python3
"""Construye una "vitrina" de bloques junto al spawn de un servidor Minecraft por RCON.

Uso:
    python scripts/proto/vitrina.py <version> <host:rconport> <password>
                                    [--origin X Y Z] [--blocks-json PATH]
                                    [--log PATH] [--dry-run]

Versiones soportadas:
    - Pre-flattening: 1.8.9, 1.12.2 (usa setblock x y z minecraft:<nombre> <meta>)
    - Post-flattening (1.13+): 1.20.1, 26.2, etc. (filtra nombres contra blocks.json)

Caracteristicas:
    - Plataforma de piedra en Y=origin_y (por defecto Y=100) con aire despejado arriba.
    - Filas por grupo: Hormigon, Terracota, Vidrio, Prismarina y Mar, Maderas, Piedras,
      Nether y End, Deepslate Cobre Amatista, Decoracion, Redstone, Plantas.
    - Cada bloque sobre un pedestal con aire alrededor (paso X=2, paso Z=4) y un cartel
      al inicio de cada fila con el nombre del grupo. Plantas sobre cesped/tierra.
    - Ajusta /setworldspawn, /gamerule doDaylightCycle false, /time set 6000 y
      /difficulty peaceful.
    - Idempotente: limpia la zona con fill por lotes (<= 32768 bloques) antes de reconstruir.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import socket
import struct
import sys
import time
from typing import Dict, Iterable, List, Optional, Sequence, Set, Tuple

# Colores en orden estandar 0..15 de Minecraft.
COLORS_16: Tuple[str, ...] = (
    "white", "orange", "magenta", "light_blue",
    "yellow", "lime", "pink", "gray",
    "light_gray", "cyan", "purple", "blue",
    "brown", "green", "red", "black",
)

# 1.12.2 usaba "silver" para light_gray en los ids nominales de terracota esmaltada y shulker.
COLORS_112: Tuple[str, ...] = (
    "white", "orange", "magenta", "light_blue",
    "yellow", "lime", "pink", "gray",
    "silver", "cyan", "purple", "blue",
    "brown", "green", "red", "black",
)

# Mensajes de Minecraft que indican "ya estaba puesto igual" (idempotencia, no es error).
BENIGN_RESPONSES: Tuple[str, ...] = (
    "the block couldn't be placed",
    "could not set the block",
    "nothing changed",
    "no blocks were filled",
    "0 blocks filled",
    "no entity was found",
    "entity '@e",
    "that entity cannot be found",
)

ERROR_MARKERS: Tuple[str, ...] = (
    "unknown",
    "invalid",
    "expected",
    "cannot",
    "unable",
    "incorrect",
    "not a valid",
    "there is no such",
    "too many blocks",
    "unrecognized",
    "failed",
    "error",
)


class RconError(RuntimeError):
    pass


class RconClient:
    """Cliente Source RCON minimalista sobre sockets TCP estandar."""

    SERVERDATA_AUTH = 3
    SERVERDATA_AUTH_RESPONSE = 2
    SERVERDATA_EXECCOMMAND = 2
    SERVERDATA_RESPONSE_VALUE = 0

    def __init__(self, host: str, port: int, password: str, timeout: float = 15.0) -> None:
        self.host = host
        self.port = port
        self.password = password
        self.timeout = timeout
        self.sock: Optional[socket.socket] = None
        self._req_id = 0

    def connect(self, retries: int = 10, retry_delay: float = 1.0) -> None:
        last_err: Optional[Exception] = None
        for _ in range(retries):
            try:
                s = socket.create_connection((self.host, self.port), timeout=self.timeout)
                s.settimeout(self.timeout)
                self.sock = s
                self._authenticate()
                return
            except Exception as exc:
                last_err = exc
                self.close()
                time.sleep(retry_delay)
        raise RconError(f"No se pudo conectar a RCON {self.host}:{self.port}: {last_err}")

    def close(self) -> None:
        if self.sock is not None:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None

    def _next_id(self) -> int:
        self._req_id += 1
        return self._req_id

    def _send_packet(self, req_id: int, ptype: int, body: str) -> None:
        assert self.sock is not None
        payload = body.encode("utf-8")
        pkt = struct.pack("<iii", len(payload) + 10, req_id, ptype) + payload + b"\x00\x00"
        self.sock.sendall(pkt)

    def _recv_exact(self, n: int) -> bytes:
        assert self.sock is not None
        buf = bytearray()
        while len(buf) < n:
            chunk = self.sock.recv(n - len(buf))
            if not chunk:
                raise RconError("Conexion RCON cerrada inesperadamente")
            buf.extend(chunk)
        return bytes(buf)

    def _recv_packet(self) -> Tuple[int, int, str]:
        hdr = self._recv_exact(4)
        (length,) = struct.unpack("<i", hdr)
        if length < 10 or length > 1024 * 1024:
            raise RconError(f"Longitud RCON invalida: {length}")
        data = self._recv_exact(length)
        req_id, ptype = struct.unpack("<ii", data[:8])
        body = data[8:-2].decode("utf-8", errors="replace")
        return req_id, ptype, body

    def _authenticate(self) -> None:
        req_id = self._next_id()
        self._send_packet(req_id, self.SERVERDATA_AUTH, self.password)
        # Algunos servidores (Paper/Spigot) envian un RESPONSE_VALUE vacio antes del AUTH_RESPONSE.
        for _ in range(3):
            rid, ptype, _ = self._recv_packet()
            if ptype == self.SERVERDATA_AUTH_RESPONSE:
                if rid == -1:
                    raise RconError("Autenticacion RCON rechazada (password incorrecta)")
                if rid == req_id:
                    return
        raise RconError("No se recibio respuesta de autenticacion RCON")

    def command(self, cmd: str) -> str:
        req_id = self._next_id()
        self._send_packet(req_id, self.SERVERDATA_EXECCOMMAND, cmd)
        rid, _, body = self._recv_packet()
        if rid != req_id:
            # Drena un paquete extra si hubiera desfase menor.
            rid2, _, body2 = self._recv_packet()
            if rid2 == req_id:
                return body2
            raise RconError(f"Desfase req_id RCON: esperado {req_id}, recibido {rid}/{rid2}")
        return body


def parse_version_tuple(version: str) -> Tuple[int, ...]:
    parts: List[int] = []
    for piece in version.strip().split("."):
        digits = "".join(ch for ch in piece if ch.isdigit())
        if digits:
            parts.append(int(digits))
    return tuple(parts)


def is_pre_flattening(version: str) -> bool:
    v = parse_version_tuple(version)
    return len(v) >= 2 and v[0] == 1 and v[1] <= 12


def is_1_21_5_or_newer(version: str) -> bool:
    v = parse_version_tuple(version)
    if not v:
        return False
    if v[0] >= 26:
        return True
    if v[0] == 1 and len(v) >= 2:
        if v[1] > 21:
            return True
        if v[1] == 21 and len(v) >= 3 and v[2] >= 5:
            return True
    return False


def find_blocks_json(version: str, explicit_path: Optional[str]) -> Optional[pathlib.Path]:
    if explicit_path:
        p = pathlib.Path(explicit_path)
        if not p.exists():
            raise FileNotFoundError(f"No existe blocks.json indicado: {p}")
        return p
    # Busca junto al workspace padre (estructura OptiCraft: buzon-xbox/192-datos y 193-datos).
    script_dir = pathlib.Path(__file__).resolve().parent
    roots = [
        script_dir.parent.parent.parent / "buzon-xbox",
        pathlib.Path.cwd().parent / "buzon-xbox",
        pathlib.Path.cwd() / "buzon-xbox",
    ]
    v_parts = parse_version_tuple(version)
    short_ver = ".".join(str(x) for x in v_parts[:2]) if len(v_parts) >= 2 else version
    candidates = [
        f"193-datos/{version}/generated/reports/blocks.json",
        f"192-datos/blocks-{version}-report.json",
        f"192-datos/blocks-{version}.json",
        f"192-datos/blocks-{short_ver}.json",
    ]
    for root in roots:
        for rel in candidates:
            cand = root / rel
            if cand.exists():
                return cand
    return None


def load_block_names(blocks_json: pathlib.Path) -> Set[str]:
    data = json.loads(blocks_json.read_text(encoding="utf-8"))
    names: Set[str] = set()
    if isinstance(data, list):
        for entry in data:
            if isinstance(entry, dict) and "name" in entry:
                names.add(str(entry["name"]).removeprefix("minecraft:"))
    elif isinstance(data, dict):
        for key in data.keys():
            names.add(str(key).removeprefix("minecraft:"))
    return names


# Entrada de muestra: (especificacion_bloque, tipo_pedestal)
# En pre-flattening: ("minecraft:concrete 0", "stone")
# En post-flattening: ("minecraft:white_concrete", "stone")
BlockEntry = Tuple[str, str]
GroupDef = Tuple[str, List[BlockEntry]]


def build_groups_pre_flattening(version: str) -> List[GroupDef]:
    v = parse_version_tuple(version)
    is_112 = len(v) >= 2 and v[0] == 1 and v[1] >= 12
    groups: List[GroupDef] = []

    if is_112:
        hormigon: List[BlockEntry] = []
        for c in range(16):
            hormigon.append((f"minecraft:concrete {c}", "stone"))
        for c in range(16):
            hormigon.append((f"minecraft:concrete_powder {c}", "stone"))
        groups.append(("Hormigon", hormigon))

    terracota: List[BlockEntry] = [("minecraft:hardened_clay 0", "stone")]
    for c in range(16):
        terracota.append((f"minecraft:stained_hardened_clay {c}", "stone"))
    if is_112:
        for cname in COLORS_112:
            terracota.append((f"minecraft:{cname}_glazed_terracotta 0", "stone"))
    groups.append(("Terracota", terracota))

    vidrio: List[BlockEntry] = []
    for c in range(16):
        vidrio.append((f"minecraft:stained_glass {c}", "stone"))
    for c in range(16):
        vidrio.append((f"minecraft:stained_glass_pane {c}", "stone"))
    groups.append(("Vidrio de colores", vidrio))

    prismarina: List[BlockEntry] = [
        ("minecraft:prismarine 0", "stone"),
        ("minecraft:prismarine 1", "stone"),
        ("minecraft:prismarine 2", "stone"),
        ("minecraft:sea_lantern 0", "stone"),
        ("minecraft:sponge 0", "stone"),
        ("minecraft:sponge 1", "stone"),
        ("minecraft:packed_ice 0", "stone"),
        ("minecraft:ice 0", "stone"),
    ]
    groups.append(("Prismarina y Mar", prismarina))

    # Bit 4 en leaves evita decay natural en 1.8.9 / 1.12.2.
    maderas: List[BlockEntry] = [
        ("minecraft:planks 0", "stone"),
        ("minecraft:planks 1", "stone"),
        ("minecraft:planks 2", "stone"),
        ("minecraft:planks 3", "stone"),
        ("minecraft:planks 4", "stone"),
        ("minecraft:planks 5", "stone"),
        ("minecraft:log 0", "stone"),
        ("minecraft:log 1", "stone"),
        ("minecraft:log 2", "stone"),
        ("minecraft:log 3", "stone"),
        ("minecraft:log2 0", "stone"),
        ("minecraft:log2 1", "stone"),
        ("minecraft:leaves 4", "stone"),
        ("minecraft:leaves 5", "stone"),
        ("minecraft:leaves 6", "stone"),
        ("minecraft:leaves 7", "stone"),
        ("minecraft:leaves2 4", "stone"),
        ("minecraft:leaves2 5", "stone"),
        ("minecraft:oak_stairs 2", "stone"),
        ("minecraft:spruce_stairs 2", "stone"),
        ("minecraft:birch_stairs 2", "stone"),
        ("minecraft:jungle_stairs 2", "stone"),
        ("minecraft:acacia_stairs 2", "stone"),
        ("minecraft:dark_oak_stairs 2", "stone"),
        ("minecraft:wooden_slab 0", "stone"),
        ("minecraft:wooden_slab 1", "stone"),
        ("minecraft:wooden_slab 2", "stone"),
        ("minecraft:wooden_slab 3", "stone"),
        ("minecraft:wooden_slab 4", "stone"),
        ("minecraft:wooden_slab 5", "stone"),
        ("minecraft:fence 0", "stone"),
        ("minecraft:spruce_fence 0", "stone"),
        ("minecraft:birch_fence 0", "stone"),
        ("minecraft:jungle_fence 0", "stone"),
        ("minecraft:acacia_fence 0", "stone"),
        ("minecraft:dark_oak_fence 0", "stone"),
    ]
    groups.append(("Maderas", maderas))

    piedras: List[BlockEntry] = [
        ("minecraft:stone 1", "stone"),  # granite
        ("minecraft:stone 2", "stone"),  # polished_granite
        ("minecraft:stone 3", "stone"),  # diorite
        ("minecraft:stone 4", "stone"),  # polished_diorite
        ("minecraft:stone 5", "stone"),  # andesite
        ("minecraft:stone 6", "stone"),  # polished_andesite
        ("minecraft:stonebrick 0", "stone"),
        ("minecraft:stonebrick 1", "stone"),
        ("minecraft:stonebrick 2", "stone"),
        ("minecraft:stonebrick 3", "stone"),
        ("minecraft:red_sandstone 0", "stone"),
        ("minecraft:red_sandstone 1", "stone"),
        ("minecraft:red_sandstone 2", "stone"),
        ("minecraft:red_sandstone_stairs 2", "stone"),
        ("minecraft:stone_slab2 0", "stone"),
        ("minecraft:quartz_block 0", "stone"),
        ("minecraft:quartz_block 1", "stone"),
        ("minecraft:quartz_block 2", "stone"),
        ("minecraft:quartz_stairs 2", "stone"),
        ("minecraft:coal_block 0", "stone"),
    ]
    groups.append(("Piedras", piedras))

    nether: List[BlockEntry] = [
        ("minecraft:netherrack 0", "stone"),
        ("minecraft:nether_brick 0", "stone"),
        ("minecraft:nether_brick_stairs 2", "stone"),
        ("minecraft:quartz_ore 0", "stone"),
        ("minecraft:glowstone 0", "stone"),
        ("minecraft:soul_sand 0", "stone"),
        ("minecraft:end_stone 0", "stone"),
    ]
    if is_112:
        nether.extend([
            ("minecraft:magma 0", "stone"),
            ("minecraft:nether_wart_block 0", "stone"),
            ("minecraft:red_nether_brick 0", "stone"),
            ("minecraft:bone_block 0", "stone"),
            ("minecraft:purpur_block 0", "stone"),
            ("minecraft:purpur_pillar 0", "stone"),
            ("minecraft:purpur_stairs 2", "stone"),
            ("minecraft:purpur_slab 0", "stone"),
            ("minecraft:end_bricks 0", "stone"),
            ("minecraft:end_rod 1", "stone"),
        ])
    groups.append(("Nether y End", nether))

    decoracion: List[BlockEntry] = [
        ("minecraft:hay_block 0", "stone"),
        ("minecraft:slime 0", "stone"),
        ("minecraft:emerald_block 0", "stone"),
        ("minecraft:diamond_block 0", "stone"),
        ("minecraft:gold_block 0", "stone"),
        ("minecraft:lapis_block 0", "stone"),
        ("minecraft:beacon 0", "stone"),
        ("minecraft:anvil 0", "stone"),
        ("minecraft:ender_chest 2", "stone"),
        ("minecraft:bookshelf 0", "stone"),
        ("minecraft:jukebox 0", "stone"),
        ("minecraft:enchanting_table 0", "stone"),
    ]
    if is_112:
        for cname in ("white", "red", "blue", "purple", "lime", "black"):
            decoracion.append((f"minecraft:{cname}_shulker_box 1", "stone"))
    groups.append(("Decoracion", decoracion))

    redstone: List[BlockEntry] = [
        ("minecraft:redstone_block 0", "stone"),
        ("minecraft:hopper 0", "stone"),
        ("minecraft:dropper 2", "stone"),
        ("minecraft:dispenser 2", "stone"),
        ("minecraft:daylight_detector 0", "stone"),
        ("minecraft:piston 1", "stone"),
        ("minecraft:sticky_piston 1", "stone"),
        ("minecraft:redstone_lamp 0", "stone"),
        ("minecraft:noteblock 0", "stone"),
        ("minecraft:iron_trapdoor 0", "stone"),
        ("minecraft:light_weighted_pressure_plate 0", "stone"),
        ("minecraft:heavy_weighted_pressure_plate 0", "stone"),
    ]
    if is_112:
        redstone.append(("minecraft:observer 2", "stone"))
    groups.append(("Redstone", redstone))

    # Plantas sobre tierra/cesped (pedestal = "grass" o "dirt") + suelos especiales.
    plantas: List[BlockEntry] = [
        ("minecraft:dirt 1", "stone"),   # coarse_dirt
        ("minecraft:dirt 2", "stone"),   # podzol
        ("minecraft:sand 1", "stone"),   # red_sand
        ("minecraft:mycelium 0", "stone"),
        ("minecraft:yellow_flower 0", "grass"),
        ("minecraft:red_flower 0", "grass"),
        ("minecraft:red_flower 1", "grass"),
        ("minecraft:red_flower 2", "grass"),
        ("minecraft:red_flower 3", "grass"),
        ("minecraft:red_flower 4", "grass"),
        ("minecraft:red_flower 5", "grass"),
        ("minecraft:red_flower 6", "grass"),
        ("minecraft:red_flower 7", "grass"),
        ("minecraft:red_flower 8", "grass"),
        ("minecraft:sapling 0", "grass"),
        ("minecraft:sapling 1", "grass"),
        ("minecraft:sapling 2", "grass"),
        ("minecraft:sapling 3", "grass"),
        ("minecraft:sapling 4", "grass"),
        ("minecraft:sapling 5", "grass"),
    ]
    groups.append(("Plantas", plantas))
    return groups


def _state_suffix(name: str) -> str:
    if name.endswith("_leaves"):
        return "[persistent=true]"
    if name.endswith("_stairs"):
        return "[facing=north,half=bottom]"
    if name.endswith("_slab"):
        return "[type=bottom]"
    return ""


def build_groups_post_flattening(available: Set[str]) -> List[GroupDef]:
    """Construye los 11 grupos filtrando solo bloques presentes en blocks.json."""

    def pick(names: Iterable[str], pedestal: str = "stone") -> List[BlockEntry]:
        out: List[BlockEntry] = []
        for n in names:
            if n in available:
                out.append((f"minecraft:{n}{_state_suffix(n)}", pedestal))
        return out

    groups: List[GroupDef] = []

    hormigon = pick([f"{c}_concrete" for c in COLORS_16] + [f"{c}_concrete_powder" for c in COLORS_16])
    if hormigon:
        groups.append(("Hormigon", hormigon))

    terracota = pick(
        ["terracotta"]
        + [f"{c}_terracotta" for c in COLORS_16]
        + [f"{c}_glazed_terracotta" for c in COLORS_16]
    )
    if terracota:
        groups.append(("Terracota", terracota))

    vidrio = pick(
        [f"{c}_stained_glass" for c in COLORS_16]
        + [f"{c}_stained_glass_pane" for c in COLORS_16]
        + ["tinted_glass"]
    )
    if vidrio:
        groups.append(("Vidrio de colores", vidrio))

    prismarina = pick([
        "prismarine", "prismarine_bricks", "dark_prismarine", "sea_lantern",
        "prismarine_stairs", "prismarine_brick_stairs", "dark_prismarine_stairs",
        "prismarine_slab", "sponge", "wet_sponge", "packed_ice", "blue_ice",
        "dried_kelp_block", "sea_pickle", "conduit",
    ])
    if prismarina:
        groups.append(("Prismarina y Mar", prismarina))

    wood_types = [
        "oak", "spruce", "birch", "jungle", "acacia", "dark_oak",
        "mangrove", "cherry", "pale_oak",
    ]
    wood_names: List[str] = []
    for w in wood_types:
        wood_names.extend([f"{w}_planks", f"{w}_log", f"{w}_leaves", f"{w}_stairs", f"{w}_slab", f"{w}_fence"])
    # Bambu y maderas del Nether
    wood_names.extend([
        "bamboo_block", "bamboo_planks", "bamboo_mosaic", "bamboo_stairs", "bamboo_slab", "bamboo_fence",
        "crimson_planks", "crimson_stem", "crimson_stairs", "crimson_slab", "crimson_fence",
        "warped_planks", "warped_stem", "warped_stairs", "warped_slab", "warped_fence",
    ])
    maderas = pick(wood_names)
    if maderas:
        groups.append(("Maderas", maderas))

    piedras = pick([
        "granite", "polished_granite", "diorite", "polished_diorite",
        "andesite", "polished_andesite", "smooth_stone",
        "stone_bricks", "mossy_stone_bricks", "cracked_stone_bricks", "chiseled_stone_bricks",
        "red_sandstone", "chiseled_red_sandstone", "cut_red_sandstone", "red_sandstone_stairs", "red_sandstone_slab",
        "quartz_block", "chiseled_quartz_block", "quartz_pillar", "quartz_bricks", "quartz_stairs",
        "coal_block", "calcite", "tuff", "polished_tuff", "tuff_bricks", "chiseled_tuff",
        "packed_mud", "mud_bricks", "mud_brick_stairs", "mud_brick_slab",
        "resin_bricks", "chiseled_resin_bricks",
    ])
    if piedras:
        groups.append(("Piedras", piedras))

    nether = pick([
        "netherrack", "nether_bricks", "cracked_nether_bricks", "chiseled_nether_bricks",
        "red_nether_bricks", "nether_quartz_ore", "nether_gold_ore", "glowstone",
        "soul_sand", "soul_soil", "magma_block", "nether_wart_block", "warped_wart_block",
        "bone_block", "shroomlight", "crimson_nylium", "warped_nylium",
        "blackstone", "polished_blackstone", "polished_blackstone_bricks", "gilded_blackstone",
        "basalt", "polished_basalt", "smooth_basalt",
        "ancient_debris", "netherite_block", "crying_obsidian", "respawn_anchor", "lodestone",
        "soul_lantern", "end_stone", "end_stone_bricks", "purpur_block", "purpur_pillar",
        "purpur_stairs", "purpur_slab", "end_rod",
    ])
    if nether:
        groups.append(("Nether y End", nether))

    deepslate_cobre = pick([
        "deepslate", "cobbled_deepslate", "polished_deepslate", "deepslate_bricks",
        "cracked_deepslate_bricks", "deepslate_tiles", "chiseled_deepslate",
        "deepslate_coal_ore", "deepslate_iron_ore", "deepslate_copper_ore", "deepslate_gold_ore",
        "deepslate_redstone_ore", "deepslate_emerald_ore", "deepslate_lapis_ore", "deepslate_diamond_ore",
        "copper_ore", "raw_copper_block", "raw_iron_block", "raw_gold_block",
        "copper_block", "exposed_copper", "weathered_copper", "oxidized_copper",
        "cut_copper", "exposed_cut_copper", "weathered_cut_copper", "oxidized_cut_copper",
        "chiseled_copper", "copper_grate", "copper_bulb",
        "amethyst_block", "budding_amethyst", "amethyst_cluster",
        "dripstone_block", "sculk", "sculk_catalyst", "reinforced_deepslate",
    ])
    if deepslate_cobre:
        groups.append(("Deepslate Cobre Amatista", deepslate_cobre))

    decoracion = pick([
        "hay_block", "slime_block", "honey_block", "honeycomb_block", "bee_nest",
        "emerald_block", "diamond_block", "beacon", "anvil", "ender_chest",
        "bookshelf", "chiseled_bookshelf", "decorated_pot", "jukebox", "lantern",
        "barrel", "blast_furnace", "smoker", "cartography_table", "fletching_table",
        "smithing_table", "loom", "composter", "campfire", "soul_campfire",
        "white_shulker_box", "red_shulker_box", "blue_shulker_box", "purple_shulker_box",
        "lime_shulker_box", "black_shulker_box", "crafter", "vault", "trial_spawner",
    ])
    if decoracion:
        groups.append(("Decoracion", decoracion))

    redstone = pick([
        "redstone_block", "hopper", "dropper", "dispenser", "observer",
        "daylight_detector", "piston", "sticky_piston", "redstone_lamp", "note_block",
        "iron_trapdoor", "light_weighted_pressure_plate", "heavy_weighted_pressure_plate",
        "target", "lightning_rod", "sculk_sensor", "calibrated_sculk_sensor",
    ])
    if redstone:
        groups.append(("Redstone", redstone))

    plantas: List[BlockEntry] = []
    plantas.extend(pick(["coarse_dirt", "podzol", "red_sand", "rooted_dirt", "moss_block", "pale_moss_block", "mycelium"], "stone"))
    plantas.extend(pick([
        "dandelion", "poppy", "blue_orchid", "allium", "azure_bluet",
        "red_tulip", "orange_tulip", "white_tulip", "pink_tulip", "oxeye_daisy",
        "cornflower", "lily_of_the_valley", "wither_rose", "torchflower", "eyeblossom",
        "closed_eyeblossom", "open_eyeblossom", "pink_petals", "wildflowers",
        "oak_sapling", "spruce_sapling", "birch_sapling", "jungle_sapling",
        "acacia_sapling", "dark_oak_sapling", "mangrove_propagule", "cherry_sapling", "pale_oak_sapling",
        "azalea", "flowering_azalea", "fern", "crimson_fungus", "warped_fungus", "bamboo",
    ], "grass"))
    if plantas:
        groups.append(("Plantas", plantas))

    return groups


def split_long_groups(groups: List[GroupDef], max_per_row: int = 18) -> List[GroupDef]:
    """Divide filas muy largas en sub-filas de hasta max_per_row bloques para que quepan bien."""
    rows: List[GroupDef] = []
    for label, items in groups:
        if len(items) <= max_per_row:
            rows.append((label, items))
        else:
            part = 1
            for i in range(0, len(items), max_per_row):
                rows.append((f"{label} {part}", items[i:i + max_per_row]))
                part += 1
    return rows


def sign_command(version: str, x: int, y: int, z: int, label: str) -> str:
    safe = label.replace('"', "").replace("'", "")[:15]
    if is_pre_flattening(version):
        v = parse_version_tuple(version)
        if len(v) >= 2 and v[1] >= 12:
            # 1.12.2 requiere JSON estricto en los 4 campos de texto.
            return (
                f'setblock {x} {y} {z} minecraft:standing_sign 8 replace '
                f'{{Text1:"{{\\"text\\":\\"{safe}\\"}}",Text2:"{{\\"text\\":\\"\\"}}",'
                f'Text3:"{{\\"text\\":\\"\\"}}",Text4:"{{\\"text\\":\\"\\"}}"}}'
            )
        return (
            f'setblock {x} {y} {z} minecraft:standing_sign 8 replace '
            f'{{Text1:"\\"{safe}\\"",Text2:"\\"\\"",Text3:"\\"\\"",Text4:"\\"\\""}}'
        )
    if is_1_21_5_or_newer(version):
        return (
            f'setblock {x} {y} {z} minecraft:oak_sign[rotation=8]'
            f'{{front_text:{{messages:["{safe}","","",""]}}}} replace'
        )
    return (
        f"setblock {x} {y} {z} minecraft:oak_sign[rotation=8]"
        f"{{front_text:{{messages:['{{\"text\":\"{safe}\"}}','{{\"text\":\"\"}}',"
        f"'{{\"text\":\"\"}}','{{\"text\":\"\"}}']}}}} replace"
    )


def fill_box_commands(
    x0: int, y0: int, z0: int, x1: int, y1: int, z1: int, block_spec: str
) -> List[str]:
    """Genera comandos fill divididos en bloques <= 32768 (limite vanilla)."""
    cmds: List[str] = []
    # Cada capa de Y suele ser <= 50x90 = 4500 bloques -> dividir en tiras de Z de 16 cabe de sobra.
    z_step = 16
    for za in range(z0, z1 + 1, z_step):
        zb = min(z1, za + z_step - 1)
        cmds.append(f"fill {x0} {y0} {za} {x1} {y1} {zb} {block_spec}")
    return cmds


def build_commands(
    version: str,
    rows: List[GroupDef],
    origin: Tuple[int, int, int],
) -> Tuple[List[str], Dict[str, int]]:
    ox, oy, oz = origin
    pre = is_pre_flattening(version)
    max_cols = max((len(items) for _, items in rows), default=1)
    width = 4 + max_cols * 2 + 2
    depth = 6 + len(rows) * 4 + 2

    x0, x1 = ox, ox + width
    z0, z1 = oz, oz + depth
    spawn_x = ox + min(12, width // 2)
    spawn_y = oy + 1
    spawn_z = oz + 2

    cmds: List[str] = []

    # 1. Mantener cargados los chunks en 1.13+ para poder rellenar sin jugadores conectados.
    if not pre:
        cmds.append(f"forceload add {x0} {z0} {x1} {z1}")

    # 2. Reglas de mundo: dia fijo a mediodia, pacifico, spawn frente a la vitrina.
    if pre:
        cmds.append("difficulty 0")
    else:
        cmds.append("difficulty peaceful")
    v = parse_version_tuple(version)
    # 1.21.11+ / 26.x renombro doDaylightCycle a advance_time.
    if v and (v[0] >= 26 or (v[0] == 1 and len(v) >= 3 and v[1] == 21 and v[2] >= 11)):
        cmds.append("gamerule advance_time false")
    else:
        cmds.append("gamerule doDaylightCycle false")
    cmds.append("time set 6000")
    if pre:
        cmds.append("weather clear 1000000")
    else:
        cmds.append("weather clear 100000")
    cmds.append(f"setworldspawn {spawn_x} {spawn_y} {spawn_z}")

    # 3. Limpiar aire (Y+1..Y+6) y poner suelo de piedra (Y) por lotes.
    air_spec = "minecraft:air 0 replace" if pre else "minecraft:air"
    stone_spec = "minecraft:stone 0 replace" if pre else "minecraft:stone"
    cmds.extend(fill_box_commands(x0, oy + 1, z0, x1, oy + 6, z1, air_spec))
    cmds.extend(fill_box_commands(x0, oy, z0, x1, oy, z1, stone_spec))

    # Limpia posibles items caidos de ejecuciones previas.
    if pre:
        cmds.append("kill @e[type=Item]")
    else:
        cmds.append("kill @e[type=minecraft:item]")

    # 4. Filas con cartel, pedestal y bloque con aire alrededor (paso X=2, paso Z=4).
    pedestal_stone = "minecraft:stonebrick 0" if pre else "minecraft:stone_bricks"
    pedestal_grass = "minecraft:grass 0" if pre else "minecraft:grass_block"

    total_blocks = 0
    for row_idx, (label, items) in enumerate(rows):
        rz = oz + 6 + row_idx * 4
        # Cartel al principio de la fila
        cmds.append(sign_command(version, ox + 2, oy + 1, rz, label))
        for col_idx, (block_spec, ped_kind) in enumerate(items):
            bx = ox + 4 + col_idx * 2
            ped = pedestal_grass if ped_kind == "grass" else pedestal_stone
            if pre:
                cmds.append(f"setblock {bx} {oy + 1} {rz} {ped} replace")
                cmds.append(f"setblock {bx} {oy + 2} {rz} {block_spec} replace")
            else:
                cmds.append(f"setblock {bx} {oy + 1} {rz} {ped} replace")
                cmds.append(f"setblock {bx} {oy + 2} {rz} {block_spec} replace")
            total_blocks += 1

    cmds.append("save-all")
    stats = {
        "rows": len(rows),
        "blocks": total_blocks,
        "commands": len(cmds),
        "spawn_x": spawn_x,
        "spawn_y": spawn_y,
        "spawn_z": spawn_z,
        "x0": x0, "x1": x1, "y": oy, "z0": z0, "z1": z1,
    }
    return cmds, stats


def is_error_response(resp: str) -> bool:
    low = resp.strip().lower()
    if not low:
        return False
    for ok in BENIGN_RESPONSES:
        if ok in low:
            return False
    for err in ERROR_MARKERS:
        if err in low:
            return True
    return False


def main(argv: Sequence[str]) -> int:
    ap = argparse.ArgumentParser(description="Construye la vitrina de bloques por RCON.")
    ap.add_argument("version", help="Version del servidor (ej: 1.8.9, 1.12.2, 1.20.1, 26.2)")
    ap.add_argument("target", help="host:rconport (ej: 127.0.0.1:25575)")
    ap.add_argument("password", help="Contrasena RCON")
    ap.add_argument("--origin", nargs=3, type=int, default=[0, 100, 0], metavar=("X", "Y", "Z"),
                    help="Origen de la plataforma (por defecto 0 100 0)")
    ap.add_argument("--blocks-json", default=None, help="Ruta a blocks.json (solo 1.13+)")
    ap.add_argument("--max-per-row", type=int, default=18, help="Bloques maximos por fila")
    ap.add_argument("--log", default=None, help="Guardar log completo de comandos/respuestas")
    ap.add_argument("--dry-run", action="store_true", help="No conecta; solo imprime resumen y comandos")
    args = ap.parse_args(argv)

    if ":" not in args.target:
        ap.error("target debe tener formato host:rconport")
    host, port_s = args.target.rsplit(":", 1)
    port = int(port_s)

    if is_pre_flattening(args.version):
        groups = build_groups_pre_flattening(args.version)
        src_desc = f"pre-flattening ({args.version})"
    else:
        bjson = find_blocks_json(args.version, args.blocks_json)
        if bjson is None:
            raise FileNotFoundError(
                f"No se encontro blocks.json para {args.version}. Pasa --blocks-json."
            )
        available = load_block_names(bjson)
        groups = build_groups_post_flattening(available)
        src_desc = f"{bjson} ({len(available)} bloques)"

    rows = split_long_groups(groups, max_per_row=args.max_per_row)
    cmds, stats = build_commands(args.version, rows, tuple(args.origin))

    print(
        f"[vitrina] version={args.version} fuente={src_desc} "
        f"filas={stats['rows']} bloques={stats['blocks']} cmds={stats['commands']} "
        f"area=({stats['x0']}..{stats['x1']}, Y={stats['y']}, {stats['z0']}..{stats['z1']}) "
        f"spawn=({stats['spawn_x']}, {stats['spawn_y']}, {stats['spawn_z']})"
    )

    if args.dry_run:
        if args.log:
            pathlib.Path(args.log).write_text("\n".join(cmds) + "\n", encoding="utf-8")
        return 0

    t0 = time.monotonic()
    client = RconClient(host, port, args.password)
    client.connect()
    errors: List[Tuple[int, str, str]] = []
    log_lines: List[str] = []
    try:
        for idx, cmd in enumerate(cmds, 1):
            resp = client.command(cmd).strip()
            log_lines.append(f"[{idx}/{len(cmds)}] > {cmd}\n    < {resp}")
            if is_error_response(resp):
                errors.append((idx, cmd, resp))
    finally:
        client.close()

    elapsed = time.monotonic() - t0
    if args.log:
        p = pathlib.Path(args.log)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text("\n".join(log_lines) + "\n", encoding="utf-8")

    print(f"[vitrina] completado en {elapsed:.1f}s | errores={len(errors)}")
    for idx, cmd, resp in errors[:20]:
        print(f"  ERROR #{idx}: {cmd} -> {resp}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
