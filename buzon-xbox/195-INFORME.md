# 195 — INFORME agy: traductores 1.8.9 y 1.12.2 con NewFeatures (12 bits) + vitrina de bloques

- **Árbol / rama:** `wt-agy-escudo` / `agy-traductores-viejos` (desde `25a63a18`)
- **Commits:**
  - `297d025b` — `protocol: 12-bit + NewFeatures blocks/items in 1.8.9 and 1.12.2 translators`
  - `3770675e` — `scripts: add RCON block showcase builder (vitrina.py) for 1.8.9..26.2`
- **Compilación:** `build\xbox-release` y `build\xbox-release-exp` compilados y empaquetados sin errores (`rc1=0 rc2=0`) bajo `BUILD.lock`.
- **Estado final:** `git status` limpio, todos los servidores Java apagados (`0` procesos `java`/`xemu`), `BUILD.lock` libre.

---

## Parte A — Traductores 1.8.9 y 1.12.2 a 12 bits + bloques/ítems 1.5.2 y NewFeatures

### Causas medidas y cambios aplicados (`297d025b`)

1. **`ProtocolTranslator340` (1.12.2) truncaba a 8 bits y no cargaba `newfeatures.pak`:**
   - `ProtocolTranslator340IO.cpp:39` tenía `id < 256` en `nativeBlockExistsImpl`, bloqueando cualquier ID `516..923` → ensanchado a `id < Block::BLOCK_REGISTRY_SIZE` y cableado `protocol::g_nativeBlockExists`.
   - `ProtocolTranslator340.h/.cpp` ensanchado a 12 bits: `mapBlock(..., uint16_t &outId, uint8_t &outMeta)`, `ConvertedChunk.add` (máscara de planos MSB de 4 bits), `convertChunkColumn` (empaqueta planos `add` tras `skyLight` y antes de `biomes`, formato exacto de `Chunk::func_48494_a`), `Packet51MapChunk::setDecoded(..., int_t addMask = 0)`.
   - `ProtocolTranslator340Packets.cpp` + `ProtocolTranslator340IO.h/.cpp`: `Column.add`, `recordChange` a 12 bits, emisión de `Packet52MultiBlockChange` (1 entrada, 12 bits) para cambios puntuales con `bid >= 256` (`emitColumn` y `cBlockChange`), y preservación de 12 bits en `cMultiBlockChange`, `cEffect` 2001 y `routeNative` `0x34`.
   - `NetClientHandler.cpp:225` + `NetworkManager.h:71`: `handleLogin` solo cargaba `NewFeatures::loadAssets(mc->renderEngine)` si `usesProtocolAdapter()`, omitiendo `Translator340Connection` → añadido `usesTranslator340()`.
2. **`PreFlatteningMappings.cpp` (usado por 1.8.9 `ProtocolTranslator189`, `PreFlatteningAdapter` y ahora 1.12.2 `ProtocolTranslator340`):**
   - Añadido `mapPreFlatteningBlock152` bajo guarda `g_nativeBlockExists(158)` (mantiene compatibilidad 1.2.5 intacta) y `nfOr(nfId, ...)` comprobando `g_nativeBlockExists(nfId)` para cada bloque NewFeatures (`516..923`).
   - Ítems bidireccionales (`mapPreFlatteningItemToNative`, `blockToNativeItem152`, `mapNativeItemToPreFlattening`, más `ProtocolTranslator340::mapItem` / `convertSlotFromNative`): los bloques-ítem 1..255 se mapean a sus ítems 1.5.2 / NewFeatures (incluidos ítems de escaleras `512:0` acacia, `512:6` dark_oak, `514:6` purpur, `514:9` red_sandstone) y se revierten al enviarlos al servidor.
   - Sustitutos cercanos sin piedra para los bloques sin contraparte NewFeatures (ej. `observer` → `dropper 158`, `shulker_box` → hormigón del color `698..713`, `slime` → cristal verde lima `590`, `end_rod` → antorcha `50:5`, `iron_trapdoor` → trampilla `96`, `grass_path` → `60:0`).

### Tabla antes → después — 1.8.9 (30 bloques)

| # | Bloque 1.8.9 (`id:meta`) | Antes (`25a63a18`) | Después (`297d025b`) |
|---|---|---|---|
| 1 | `stone:1` (Granito) | `1:0` Piedra | `747:0` `granite` |
| 2 | `stone:2` (Granito pulido) | `1:0` Piedra | `748:0` `polished_granite` |
| 3 | `stone:3` (Diorita) | `1:0` Piedra | `749:0` `diorite` |
| 4 | `stone:4` (Diorita pulida) | `1:0` Piedra | `750:0` `polished_diorite` |
| 5 | `stone:5` (Andesita) | `1:0` Piedra | `751:0` `andesite` |
| 6 | `stone:6` (Andesita pulida) | `1:0` Piedra | `752:0` `polished_andesite` |
| 7 | `dirt:1` (Tierra estéril) | `3:0` Tierra | `771:0` `coarse_dirt` |
| 8 | `dirt:2` (Podsol) | `3:0` Tierra | `772:0` `podzol` |
| 9 | `sand:1` (Arena roja) | `12:0` Arena | `776:0` `red_sand` |
| 10 | `planks:4` (Tablones acacia) | `5:0` Roble | `820:0` `acacia_planks` |
| 11 | `planks:5` (Tablones roble oscuro) | `5:0` Roble | `826:0` `dark_oak_planks` |
| 12 | `log2:0` (Tronco acacia) | `17:0` Tronco roble | `821:0` `acacia_log` |
| 13 | `log2:1` (Tronco roble oscuro) | `17:0` Tronco roble | `827:0` `dark_oak_log` |
| 14 | `leaves2:0` (Hojas acacia) | `18:0` Hojas roble | `825:0` `acacia_leaves` |
| 15 | `leaves2:1` (Hojas roble oscuro) | `18:0` Hojas roble | `831:0` `dark_oak_leaves` |
| 16 | `acacia_stairs` (`163`) | `53` Esc. roble | `642` `acacia_stairs` |
| 17 | `dark_oak_stairs` (`164`) | `53` Esc. roble | `648` `dark_oak_stairs` |
| 18 | `stained_glass:0` (Cristal blanco) | `20:0` Cristal | `585:0` `white_stained_glass` |
| 19 | `stained_glass:14` (Cristal rojo) | `20:0` Cristal | `599:0` `red_stained_glass` |
| 20 | `stained_glass:11` (Cristal azul) | `20:0` Cristal | `596:0` `blue_stained_glass` |
| 21 | `hardened_clay` (`172`) | `82:0` Arcilla | `714:0` `terracotta` |
| 22 | `stained_hardened_clay:1` (Terracota naranja) | `35:1` Lana naranja | `716:0` `orange_terracotta` |
| 23 | `stained_hardened_clay:9` (Terracota cian) | `35:9` Lana cian | `724:0` `cyan_terracotta` |
| 24 | `prismarine:0` (Prismarina) | `98:0` Ladr. piedra | `563:0` `prismarine` |
| 25 | `prismarine:1` (Ladr. prismarina) | `98:0` Ladr. piedra | `564:0` `prismarine_bricks` |
| 26 | `prismarine:2` (Prismarina oscura) | `98:0` Ladr. piedra | `565:0` `dark_prismarine` |
| 27 | `sea_lantern` (`169`) | `89:0` Piedra luminosa | `566:0` `sea_lantern` |
| 28 | `hay_block` (`170`) | `35:4` Lana amarilla | `781:0` `hay_block` |
| 29 | `coal_block` (`173`) | `49:0` Obsidiana | `803:0` `coal_block` |
| 30 | `red_sandstone:0` (`179:0`) | `24:0` Arenisca | `757:0` `red_sandstone` |

### Tabla antes → después — 1.12.2 (30 bloques)

| # | Bloque 1.12.2 (`id:meta`) | Antes (`25a63a18`, 8-bit) | Después (`297d025b`, 12-bit) |
|---|---|---|---|
| 1 | `concrete:0` (Hormigón blanco) | `35:0` Lana blanca | `698:0` `white_concrete` |
| 2 | `concrete:1` (Hormigón naranja) | `35:1` Lana naranja | `699:0` `orange_concrete` |
| 3 | `concrete:11` (Hormigón azul) | `35:11` Lana azul | `709:0` `blue_concrete` |
| 4 | `concrete:14` (Hormigón rojo) | `35:14` Lana roja | `712:0` `red_concrete` |
| 5 | `concrete_powder:4` (Polvo amarillo) | `35:4` Lana amarilla | `702:0` `yellow_concrete` |
| 6 | `hardened_clay` (`172`) | `82:0` Arcilla | `714:0` `terracotta` |
| 7 | `stained_hardened_clay:6` (Terracota rosa) | `35:6` Lana rosa | `721:0` `pink_terracotta` |
| 8 | `stained_hardened_clay:10` (Terracota morada) | `35:10` Lana morada | `725:0` `purple_terracotta` |
| 9 | `white_glazed_terracotta` (`235`) | `35:0` Lana blanca | `731:0` `white_glazed_terracotta` |
| 10 | `magenta_glazed_terracotta` (`237`) | `35:2` Lana magenta | `733:0` `magenta_glazed_terracotta` |
| 11 | `cyan_glazed_terracotta` (`244`) | `35:9` Lana cian | `740:0` `cyan_glazed_terracotta` |
| 12 | `stained_glass:3` (Cristal azul claro) | `20:0` Cristal | `588:0` `light_blue_stained_glass` |
| 13 | `stained_glass:5` (Cristal lima) | `20:0` Cristal | `590:0` `lime_stained_glass` |
| 14 | `prismarine:0` (Prismarina) | `98:1` Ladr. musgosos | `563:0` `prismarine` |
| 15 | `prismarine:1` (Ladr. prismarina) | `98:1` Ladr. musgosos | `564:0` `prismarine_bricks` |
| 16 | `prismarine:2` (Prismarina oscura) | `98:1` Ladr. musgosos | `565:0` `dark_prismarine` |
| 17 | `sea_lantern` (`169`) | `89:0` Piedra luminosa | `566:0` `sea_lantern` |
| 18 | `stone:1` (Granito) | `1:0` Piedra | `747:0` `granite` |
| 19 | `stone:3` (Diorita) | `1:0` Piedra | `749:0` `diorite` |
| 20 | `stone:5` (Andesita) | `1:0` Piedra | `751:0` `andesite` |
| 21 | `planks:4` (Tablones acacia) | `5:0` Roble | `820:0` `acacia_planks` |
| 22 | `planks:5` (Tablones roble oscuro) | `5:1` Abeto | `826:0` `dark_oak_planks` |
| 23 | `acacia_stairs` (`163`) | `53` Esc. roble | `642` `acacia_stairs` |
| 24 | `dark_oak_stairs` (`164`) | `53` Esc. roble | `648` `dark_oak_stairs` |
| 25 | `red_sandstone:0` (`179:0`) | `24:0` Arenisca | `757:0` `red_sandstone` |
| 26 | `red_sandstone_stairs` (`180`) | `53` Esc. roble | `683` `red_sandstone_stairs` |
| 27 | `purpur_block` (`201`) | `35:10` Lana morada | `765:0` `purpur_block` |
| 28 | `purpur_stairs` (`203`) | `109` Esc. piedra | `680` `purpur_stairs` |
| 29 | `magma` (`213`) | `87:0` Netherrack | `885:0` `magma_block` |
| 30 | `red_nether_brick` (`215`) | `112:0` Ladr. Nether | `573:0` `red_nether_bricks` |

*(También mapeados con NewFeatures: `bone_block` → `779`, `nether_wart_block` → `792`, `end_bricks` → `582`, `purpur_pillar` → `766`, `hay_block` → `781`, `coal_block` → `803`, `coarse_dirt` → `771`, `podzol` → `772`, `red_sand` → `776`, `shulker_box` → `698..713`, `observer` → `158`.)*

---

## Parte B — `scripts/proto/vitrina.py` y 4 servidores con vitrina

- **Script:** `scripts/proto/vitrina.py <version> <host:rconport> <password>` (`3770675e`), cliente RCON en stdlib Python (sin dependencias externas).
  - Pre-flattening (`1.8.9`, `1.12.2`): `setblock x y z minecraft:<nombre> <meta>` con hojas `| 4` (sin decay) y carteles `standing_sign` con JSON estricto en 1.12.2.
  - Post-flattening (`1.20.1`, `26.2`): lee y filtra contra `blocks-1.20.json` y `193-datos/26.2/generated/reports/blocks.json`, `forceload`, `oak_sign` adaptado a 1.20.1 y 1.21.5+/26.2, y `gamerule advance_time false` en 26.2 (renombrado desde `doDaylightCycle`).
- **Lanzadores creados** (todos con `-Xms512M -Xmx1G`):
  - `buzon-xbox\195-servidores\arrancar-1.8.9.bat` (`server-port=25567`, `rcon.port=25575`, JRE 8)
  - `buzon-xbox\195-servidores\arrancar-1.12.2.bat` (`server-port=25566`, `rcon.port=25576`, JRE 8)
  - `buzon-xbox\195-servidores\arrancar-1.20.1.bat` (`server-port=25569`, `rcon.port=25577`, JDK 25)
  - `buzon-xbox\195-servidores\arrancar-26.2.bat` (`server-port=25568`, `rcon.port=25578`, JDK 25)

### Resultados de construcción e idempotencia (2 pasadas por servidor, uno a uno)

| Servidor | Origen vitrina (`X, Y, Z`) | Spawn fijado | Filas | Bloques | Comandos | Pasada 1 | Pasada 2 | Errores RCON | Log RCON |
|---|---|---|---|---|---|---|---|---|---|
| `servidor-1.8.9` | `128, 100, 76` | `140, 101, 78` | 13 | 164 | 356 | 1.7s | 0.1s | **0** | `195-servidores\rcon-1.8.9.log` |
| `servidor-1.12.2` | `56, 100, 44` | `68, 101, 46` | 16 | 229 | 491 | 24.6s | 24.6s | **0** | `195-servidores\rcon-1.12.2.log` |
| `servidor-1.20.1` | `208, 100, -464` | `220, 101, -462` | 23 | 359 | 763 | 0.3s | 0.2s | **0** | `195-servidores\rcon-1.20.1.log` |
| `servidor-26.2` | `0, 100, 0` | `12, 101, 2` | 25 | 381 | 809 | 0.3s | 0.2s | **0** | `195-servidores\rcon-26.2.log` |

---

## Verificación en `xemu` (capturas `PrintWindow`, memoria y FPU)

Se probó la build experimental (`XBOX_ASYNC_CHUNK_IO=ON`, con `XBOX_AUTOPILOT=ON` temporalmente para `D:\autoconnect.txt`, luego borrada) contra cada uno de los 4 servidores uno a uno, más la comparativa con `25a63a18` (viejo) en `1.12.2` y `1.8.9`:

| Prueba | Foto (`PrintWindow`) | `D:/newfeatures.pak` | `freeKB` medido (`xbox.fpu`) | `nan` / `[X87]` | Log ring (`gdblog.py`) |
|---|---|---|---|---|---|
| **1.12.2 VIEJO** (`25a63a18`) | `buzon-xbox\195-fotos\vitrina-1.12.2-viejo.png` | No cargado en 1.12.2 | — | — | — |
| **1.12.2 NUEVO** (`297d025b`) | `buzon-xbox\195-fotos\vitrina-1.12.2-nuevo.png` | **OK** (`33 entries`, `atlas=17 atlas2=18`) | **18020 KB** (`frame=1501`) | **0** | `195-fotos\log-1.12.2-nuevo.txt` |
| **1.8.9 VIEJO** (`25a63a18`) | `buzon-xbox\195-fotos\vitrina-1.8.9-viejo.png` | Cargado (pero bloques caían a lana/vidrio/roble) | — | — | — |
| **1.8.9 NUEVO** (`297d025b`) | `buzon-xbox\195-fotos\vitrina-1.8.9-nuevo.png` | **OK** (`33 entries`, `atlas=17 atlas2=18`) | **21072 KB** (`frame=1501`) | **0** | `195-fotos\log-1.8.9-nuevo.txt` |
| **1.20.1** (`java_763.ocproto`) | `buzon-xbox\195-fotos\vitrina-1.20.1.png` | **OK** (`33 entries`, `atlas=17 atlas2=18`) | **9716 KB** (`frame=1501`) | **0** | `195-fotos\log-1.20.1.txt` |
| **26.2** (`java_776.ocproto`) | `buzon-xbox\195-fotos\vitrina-26.2.png` | **OK** (`33 entries`, `atlas=17 atlas2=18`) | **7692 KB** (`frame=1801`) | **0** | `195-fotos\log-26.2.txt` |

### Observaciones útiles de la prueba en `xemu`

1. **Comparativa visual 1.12.2 y 1.8.9:** En `vitrina-1.12.2-viejo.png` y `vitrina-1.8.9-viejo.png` todo el hormigón, terracota y terracota esmaltada se veía como lana (`35`), el vidrio de colores como cristal sin tintar (`20`), la prismarina como ladrillo de piedra (`98`), la linterna marina como glowstone (`89`), acacia/roble oscuro como roble/abeto y granito/diorita/andesita como piedra lisa (incluso en la hotbar del jugador el slot 6 era piedra en viejo y diorita real en nuevo). En `*-nuevo.png` cada bloque se renderiza con su propia textura NewFeatures.
2. **Empaquetado de `newfeatures.pak`:** El primer arranque de `xbox-autotest` avisó `[newfeatures] newfeatures.pak not found` porque `xbox-data` no había copiado `newfeatures.pak` a `bin\xbox-autotest\iso\` (tampoco está en `wt-agy-escudo\bin\xbox-exp\iso\` por defecto; sí en `wt-xbox-igualada\bin\xbox-exp\iso\`). Conviene recordar incluir `newfeatures.pak` en la raíz del ISO al desplegar.
3. **Cielo oscuro con `doDaylightCycle false` en 1.8.9 / 1.20.1 / 26.2:** Los servidores envían `timeOfDay = -6000` (signo negativo = ciclo parado) y los traductores `ProtocolTranslator189` / `PostFlattening` reenvían el valor negativo sin `abs()`, por lo que el cliente 1.5.2 pinta cielo nocturno (aunque con luz de día en los bloques); `ProtocolTranslator340` (1.12.2) sí muestra cielo azul de mediodía. No se tocó por quedar fuera del alcance del 195.

---

## Paridad

- **Xbox 1.2.5 (`wt-opti30`):** No tocado (decisión del usuario). Se preservó la guarda `g_nativeBlockExists(158)` para mantener compatibilidad si algún día se portara.
- **PS2 1.5.2 (`wt-152-ps2`):** Aún no tiene los traductores modernos de erluza ni las tablas 192-194 integradas. Cuando se porten a PS2, llevar:
  - `297d025b` (cambios 100% portables en `ProtocolTranslator340*`, `PreFlatteningMappings.cpp`, `Packet51MapChunk.*`, `NetClientHandler.cpp`, `NetworkManager.h`; sin código específico de plataforma).
  - `3770675e` (`scripts/proto/vitrina.py`, herramienta de servidor en Python, ya válida para todas las consolas).
