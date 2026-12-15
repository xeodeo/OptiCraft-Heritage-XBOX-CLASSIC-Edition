# 192 — INFORME agy: tablas de protocolo propias para la 1.5.2

Rama: `agy-tablas-152` en `wt-agy-escudo` (base `a3098582`, HEAD `3fa23eb1`).
NO se tocó `wt-opti30` (1.2.5), ni `wt-xbox-igualada`, ni `resources/proto/java_777.ocproto` (sin datos), ni `scripts/proto/fix_ocproto_plants.py`.

---

## 1. Arreglos críticos del camino de red y render para IDs > 255 (`0abee83c`)

Al revisar el camino de red (`ModernJavaAdapter.cpp`, `PalettedSection.h`, `JavaNettyPipeline.cpp`, `Packet51MapChunk.cpp`, `Chunk.cpp`, `Packet52MultiBlockChange.cpp`, `NetClientHandler.cpp`, `Minecraft.cpp`):

- **`Packet51MapChunk` (chunks completos)**: ya soportaba 12 bits de extremo a extremo (`PalettedSection.h:53-61` rellena `addNibbles`, `ModernJavaAdapter.cpp:1715-1750` emite `nativeAddMask`, `Chunk.cpp:1838-1858` rellena `blockMSBArray`).
- **BUG arreglado en `Packet52MultiBlockChange` (`NetClientHandler.cpp:667`)**: `ModernJavaAdapter.cpp:1503-1509, 1539, 1570` usa `Packet52` con 12 bits (`(bid & 0xFFF) << 4 | meta`) para TODOS los `cbBlockUpdate` con `bid >= 256` (porque `Packet53` es de 8 bits) y TODOS los `cbMultiBlock`. Pero `NetClientHandler.cpp:667` hacía `(blockData & 0x0fff) >> 4`, truncando los 4 bits altos y corrompiendo cualquier bloque `516..923` a `bid & 0xFF`. Corregido a `(blockData >> 4) & 0x0fff` (Java 1.5.2 Anvil).
- **BUG arreglado en texturas MP (`NetworkManager.h:69`, `NetClientHandler.cpp:220-229`)**: `Minecraft.cpp:3151` solo llama a `NewFeatures::loadAssets(renderEngine)` si `NewFeatures::enabledForWorld(world)` es `true`, lo cual es siempre `false` en `WorldClient` (MP). Al conectar por el adaptador multiprotocolo (`netManager->usesProtocolAdapter()`), ahora se carga `newfeatures.pak` automáticamente en `NetClientHandler::handleLogin`, evitando que los bloques `516..923` salgan sin texturas (0 VRAM extra en servidores 1.2.5/1.5.2 nativos).
- **Verificación de `BlockSkull` (ID 144) sin TileEntity**: `BlockSkull::getRenderType()` devuelve `-1` (`BlockSkull.h:13`) y todos los accesos a `TileEntitySkull` en `BlockSkull.cpp` y `TileEntitySkullRenderer.cpp` comprueban `!= nullptr`; no revienta sin TileEntity.

---

## 2. Generador `scripts/proto/make_ocproto_152.py` y validación de datos

- **Validación del producto cartesiano de `minecraft-data`** frente al informe oficial Mojang `blocks-26.2-report.json`: **1,168 bloques compartidos comprobados, 0 discrepancias** (`mismatches = 0`).
- **Verificación de tamaños**: las **25 tablas** (`393..776`) cumplen `maxStateId + 1 == bsCount` exactamente; los **24 `items-*.json`** (`393..775`) cumplen `maxItemId + 1 == itemCount` exactamente.
- **Colisiones de erluza detectadas y corregidas**:
  - En las tablas de erluza 1.2.5, los IDs `125..141` eran `tinted_glass` (125) y las 16 camas (`126..141`), que en 1.5.2 colisionaban con losas de madera (125/126), cacao (127), escaleras (128/134/135/136), esmeralda (129/133), cofre ender (130), gancho/hilo (131/132), bloque comandos (137), faro (138), muro adoquín (139), maceta (140, ¡`red_bed` salía como maceta!) y zanahorias (141).
  - En ítems de erluza, `white_bed` (2256) colisionaba con el disco `13` y `netherite_sword` (2301) con `bed_orange`.
  - Todos los 342 IDs > 158 presentes en `java_776` correspondían exactamente a `kNewFeatureDefs[i].id` (`170..355` y `2000..2246`, sin solapamiento con `516..923`).
- **Preservado `fix_ocproto_plants.py`**: las plantas 1.21.5+ (`bush`, `leaf_litter`, `wildflowers`, `pink_petals`, `small_dripleaf`, `mangrove_propagule`, `firefly_bush`, `short_dry_grass`, `tall_dry_grass`, `cactus_flower`) mantienen su mapeo real sin arbustos secos.
- **Idempotencia comprobada**: una segunda pasada `--dry-run` sobre las 25 tablas reporta `0` cambios en bloques y `0` cambios en ítems.
- **Commits por escalones** (orden pedido):
  - `0abee83c` — Arreglo Packet52 12-bit + carga `newfeatures.pak` en MP con adaptador
  - `a8961343` / `fc6ab17e` — `scripts/proto/make_ocproto_152.py` (base + mejoras de maderas/logs/losas/puertas/vallas + `--protos`)
  - `229ba123` — Escalón **1.16** (`java_735`, `java_751`)
  - `d3f908b3` — Escalón **1.17** (`java_755`)
  - `3133d876` — Escalón **1.18** (`java_757`)
  - `0fb7462c` — Escalón **1.19** (`java_759`, `java_761`, `java_762`)
  - `f9325d8c` — Escalón **1.20** (`java_763..766`)
  - `b854a048` — Escalón **1.21** (`java_767..774`)
  - `59559dc2` — Escalón **26.x** (`java_775`, `java_776`)
  - `3fa23eb1` — Escalón **1.13–1.15** (`java_393`, `java_404`, `java_477`, `java_573`)

---

## 3. Resultados por tabla (`a3098582` → `3fa23eb1`)

| Tabla | Estados | Estados cambiados | ID bloque inválido (antes → después) | Ítems | Ítems cambiados | ID ítem inválido (antes → después) |
|---|---:|---:|---:|---:|---:|---:|
| `java_393` (1.13) | 8582 | 3023 | 1247 → **0** | 785 | 246 | 167 → **0** |
| `java_404` (1.13.2) | 8599 | 3023 | 1247 → **0** | 790 | 246 | 167 → **0** |
| `java_477` (1.14) | 11271 | 5161 | 2411 → **0** | 877 | 283 | 178 → **0** |
| `java_573` (1.15) | 11337 | 5163 | 2413 → **0** | 884 | 285 | 180 → **0** |
| `java_735` (1.16) | 17104 | 10690 | 3220 → **0** | 975 | 364 | 240 → **0** |
| `java_751` (1.16.2) | 17112 | 10698 | 3222 → **0** | 976 | 364 | 240 → **0** |
| `java_755` (1.17) | 20342 | 13125 | 3948 → **0** | 1100 | 431 | 286 → **0** |
| `java_757` (1.18) | 20342 | 13125 | 3948 → **0** | 1101 | 431 | 286 → **0** |
| `java_759` (1.19) | 21448 | 13892 | 4223 → **0** | 1152 | 452 | 303 → **0** |
| `java_761` (1.19.3) | 23232 | 14861 | 4391 → **0** | 1186 | 472 | 310 → **0** |
| `java_762` (1.19.4) | 23725 | 15199 | 4512 → **0** | 1228 | 483 | 318 → **0** |
| `java_763` (1.20) | 24135 | 15202 | 4515 → **0** | 1255 | 484 | 319 → **0** |
| `java_764` (1.20.2) | 24276 | 15342 | 4515 → **0** | 1255 | 484 | 319 → **0** |
| `java_765` (1.20.3/4) | 26644 | 16858 | 4803 → **0** | 1312 | 515 | 338 → **0** |
| `java_766` (1.20.5) | 26684 | 16858 | 4803 → **0** | 1330 | 515 | 338 → **0** |
| `java_767` (1.21.1) | 26684 | 16858 | 4803 → **0** | 1333 | 515 | 338 → **0** |
| `java_768` (1.21.3) | 27318 | 17180 | 4925 → **0** | 1375 | 527 | 347 → **0** |
| `java_769` (1.21.4) | 27866 | 17589 | 5008 → **0** | 1385 | 532 | 351 → **0** |
| `java_770` (1.21.5) | 27914 | 17520 | 5008 → **0** | 1396 | 532 | 351 → **0** |
| `java_771` (1.21.6) | 27946 | 17520 | 5008 → **0** | 1415 | 532 | 351 → **0** |
| `java_772` (1.21.8) | 27946 | 17520 | 5008 → **0** | 1416 | 532 | 351 → **0** |
| `java_773` (1.21.9) | 29671 | 17520 | 5008 → **0** | 1488 | 548 | 367 → **0** |
| `java_774` (1.21.11) | 29671 | 17520 | 5008 → **0** | 1505 | 550 | 368 → **0** |
| `java_775` (26.1) | 29873 | 17521 | 5008 → **0** | 1506 | 550 | 368 → **0** |
| `java_776` (26.2) | 32366 | 19953 | 5496 → **0** | 1537 | 379* | 379 → **0** |
| `java_777` (26.3) | — | sin tocar | (sin datos) | — | sin tocar | (sin datos) |

\* En `java_776` no hay `items-26.2.json`, por lo que se sanearon los 379 ítems con ID inválido de erluza remapeándolos a sus IDs nativos (sin adivinar índices).

---

## 4. Muestras verificadas a mano (antes → después en `java_776.ocproto`)

| Bloque | Propiedades | Antes (`a3098582`) | Después (`3fa23eb1`) | Significado |
|---|---|---:|---:|---|
| `quartz_block` | `{}` | `2063:0` (→ piedra) | `155:0` | Bloque de cuarzo 1.5.2 |
| `quartz_stairs` | `east / west / south / north` (`bottom`) | `339:0 / 1 / 2 / 3` (→ piedra) | `156:0 / 1 / 2 / 3` | Escaleras cuarzo 1.5.2 (bottom) |
| `quartz_stairs` | `east / west / south / north` (`top`) | `339:4 / 5 / 6 / 7` (→ piedra) | `156:4 / 5 / 6 / 7` | Escaleras cuarzo 1.5.2 (top) |
| `spruce_slab` | `bottom / top / double` | `44:2 / 44:2 / 44:2` | `126:1 / 126:9 / 125:1` | Losa de abeto real 1.5.2 |
| `cobblestone_wall` | todas | `85:0` (valla) | `139:0` | Muro de adoquín 1.5.2 |
| `hopper` | `down/north/south/west/east` (`enabled=true/false`) | `118:0` (caldero) | `154:0,2,3,4,5` / `154:8,10..13` | Tolva 1.5.2 con dirección y lock |
| `carrots` | `age=0` / `age=7` | `59:0` / `59:7` (trigo) | `141:0` / `141:7` | Zanahorias 1.5.2 |
| `cocoa` | `age=0, S/W/N/E` / `age=2, S/W/N/E` | `0:0` (aire) | `127:0..3` / `127:8..11` | Cacao 1.5.2 (`BlockCocoa.cpp`) |
| `crimson_nylium` | `{}` | `2200:0` (→ piedra) | `876:0` | NewFeatures `crimson_nylium` |
| `deepslate` | `axis=x/y/z` | `180:0` (→ piedra) | `526:0` | NewFeatures `deepslate` (meta 0) |
| `white_concrete` | `{}` | `2000:0` (→ piedra) | `698:0` | NewFeatures `white_concrete` |
| `white_bed` | `facing=S/W/N/E`, `part=foot` / `head` (`occ=false`) | `126:0` (¡losa!) | `602:0..3` / `602:8..11` | NewFeatures `bed_white` (pies / cabeza `\|8`) |
| `acacia_sign` | `rotation=0,4,8,12` | `63:0,4,8,12` (roble) | `618:0,4,8,12` | NewFeatures `sign_acacia` |
| `acacia_wall_sign` | `facing=N/S/W/E` | `68:2..5` (roble) | `619:2..5` | NewFeatures `sign_acacia_wall` |
| `polished_blackstone_stairs` | `E/W/S/N` (`bottom` / `top`) | `329:0..7` (→ piedra) | `671:0..3` / `671:4..7` | NewFeatures `polished_blackstone_stairs` |

### Muestras Nether 1.16 (`java_751`) y 1.17 (`java_755`)
- **1.16 (`java_751`)**: `warped_nylium` `2201:0→877:0`, `crimson_stem` `2168:0→866:0`, `warped_stem` `2172:0→870:0`, `crimson_planks` `205:0→551:0`, `crimson_stairs` `305:7→647:7`, `crimson_slab` `2229:0→913:0/8` (doble `914:0`), `crimson_fence` `2233:0→891:0`, `crimson_trapdoor` `2235:0→893:0..7`, `crimson_button` `2237:0→895:1..12`, `crimson_pressure_plate` `2239:0→897:0/1`, `crimson_sign` `63:0→626:0..15`, `basalt` `2069:0→767:0`, `blackstone` `198:0→544:0`, `blackstone_slab` `2219:0→903:0/8` (doble `904:0`), `blackstone_wall` `85:0→921:0`, `ancient_debris` `203:0→549:0`, `netherite_block` `204:0→550:0`, `shroomlight` `207:0→553:0`, `crying_obsidian` `2210:0→886:0`, `magma_block` `2209:0→885:0`, `chain` `101:0→920:0/1/2` (y `iron_chain` en 1.21.9+), `lantern` `123:0→919:0/1`, `soul_lantern` `2213:0→889:0/1`.
- **1.17 (`java_755`)**: `deepslate` `180:0→526:0`, `cobbled_deepslate` `181:0→527:0`, `tuff` `186:0→532:0`, `calcite` `189:0→535:0`, `copper_ore` `2111:0→809:0`, `copper_block` `190:0→536:0`, `amethyst_block` `221:0→567:0`, `budding_amethyst` `2068:0→567:0`, `dripstone_block` `222:0→568:0`, `moss_block` `214:0→560:0`.

---

## 5. Auditoría de maderas (propias vs sustitutos)

- **Vanilla 1.5.2 (`oak`, `spruce`, `birch`, `jungle`)**:
  - Propios en 1.5.2: `planks` (`5:0..3`), `log` con eje X/Y/Z (`17:wood | axis`), `leaves` (`18:0..3`), `sapling` (`6:0..3`), `stairs` (`53, 134, 135, 136`), `slab` (`126:0..3 | 8`, doble `125:0..3`), `oak_sign` (`63`), `oak_wall_sign` (`68`), `oak_fence` (`85`), `oak_fence_gate` (`107`), `oak_door` (`64`), `oak_trapdoor` (`96`), `oak_button` (`143`), `oak_pressure_plate` (`72`, corregido desde `70`).
  - Propios en NewFeatures: `*_wood`, `stripped_*_log`, `stripped_*_wood` (`846..857`), carteles `spruce/birch/jungle` (`622..639`).
- **Maderas NewFeatures (`acacia`, `dark_oak`, `crimson`, `warped`, `mangrove`, `cherry`, `bamboo`, `pale_oak`)**:
  - **Propios en NewFeatures**:
    - Todas tienen: `planks`, `log/stem/block`, `stripped_log/stem/block`, `stairs`, `sign`, `wall_sign` (y `hanging_sign` → cartel de SU misma madera).
    - Todas excepto `bamboo` tienen: `wood/hyphae`, `stripped_wood/hyphae`; `bamboo` tiene además `bamboo_mosaic` (`874`) y `bamboo_mosaic_stairs` (`643`).
    - `acacia`, `dark_oak`, `mangrove`, `cherry`, `pale_oak` tienen sus propias `leaves` (`825, 831, 865, 861, 837`).
    - `crimson` y `warped` tienen además sus propias `slab` (`913..916`), `fence` (`891..892`), `trapdoor` (`893..894`), `button` (`895..896`) y `pressure_plate` (`897..898`).
  - **Piezas de madera que aún NO tenemos y su sustituto**:
    - `slab` de `dark_oak` → `126:1 / 126:9 / 125:1` (abeto); `acacia` / `mangrove` → `126:3 / 126:11 / 125:3` (jungla); `cherry` / `pale_oak` / `bamboo` / `bamboo_mosaic` → `126:2 / 126:10 / 125:2` (abedul) — preservando `bottom`/`top`/`double`.
    - `fence` (excepto `oak`, `crimson`, `warped`) → `85:0` (valla de roble).
    - `fence_gate` (todas excepto `oak`) → `107:0..15` (puerta de valla con orientación y apertura).
    - `door` (todas excepto `oak`) → `64:0..11` (puerta de madera con orientación, bisagra y apertura).
    - `trapdoor` (todas excepto `oak`, `crimson`, `warped`) → `96:0..7` (trampilla de roble con orientación y apertura).
    - `button` (todas excepto `oak`, `crimson`, `warped`) → `143:1..12` (botón de madera 1.5.2 con dirección y estado).
    - `pressure_plate` (todas excepto `oak`, `crimson`, `warped`) → `72:0/1` (placa de presión de madera).
    - `sapling` (`acacia`, `dark_oak`, `cherry`, `pale_oak`, `bamboo`, `mangrove_propagule`) → `6:0` (brote de roble).
  - *Nota*: los `kind 0` de `NewFeatureBlock` (`deepslate`, troncos/stems/basalt) usan `meta 0` porque `NewFeatureBlock` no implementa rotación de ejes por metadata.

---

## 6. Top 30 nombres con más estados que aún caen en sustituto (`java_776`)

| # | Bloque | Estados | Sustituto (`id:meta`) |
|---:|---|---:|---:|
| 1 | `calibrated_sculk_sensor` | 384 | `44:0` (losa piedra) |
| 2–29 | 28 variantes `*_wall` sin bloque propio (`andesite_wall`, `brick_wall`, `cinnabar_*_wall`, `cobbled_deepslate_wall`, `deepslate_*_wall`, `diorite_wall`, `end_stone_brick_wall`, `granite_wall`, `mossy_stone_brick_wall`, `mud_brick_wall`, `nether_brick_wall`, `polished_blackstone*_wall`, `polished_deepslate_wall`, `polished_tuff_wall`, `prismarine_wall`, `red_nether_brick_wall`, `red_sandstone_wall`, `resin_brick_wall`, `sandstone_wall`, `sulfur*_wall`, `tuff*_wall`) | 324 c/u | `921:0` (blackstone_wall) / `922:0` (stone_brick_wall) / `139:0` (cobblestone_wall) |
| 30 | `chiseled_bookshelf` | 256 | `47:0` (librería) |

---

## 7. Compilación y paridad

- Compilación bajo `buzon-xbox\BUILD.lock` con `Set-DepsCodepage`:
  - `build\xbox-release`: **OK** (exit 0, 0 errores, 0 warnings C, `OptiCraft.iso` generada).
  - `build\xbox-release-exp`: **OK** (exit 0, 0 errores, 0 warnings C, `OptiCraft.iso` generada).
- **Paridad**:
  - `wt-opti30` (Xbox 1.2.5): NO tocado (esos bloques no existen en 1.2.5; sus tablas se quedan con las de erluza).
  - `wt-152-ps2` (PS2 1.5.2): NO portado en este encargo; cuando se porten los traductores a PS2 1.5.2, el arreglo de `Packet52` (`0abee83c`) y las mismas tablas `.ocproto` de `3fa23eb1` son directamente aplicables.
