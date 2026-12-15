# Informe 177 — Ruined Portals y Bastion Remnants (1.16.5)

- **Worktree**: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-escudo`
- **Rama**: `agy-bastion` (desde `930b486e`)
- **Commits**:
  - Fase 1 (Ruined Portals + runtime de plantillas + loot tables): `85e6ace4`
  - Fase 2 (Bastion Remnants): `c1135e0a`
- **Build verificada**: `cmake --build --preset xbox-release-exp` — exit `0`, cero warnings de compilación en todos los ficheros tocados, `OptiCraft.exe` y `OptiCraft.iso` generados correctamente (sin subir a consola ni tocar el loader).

---

## Qué se implementó

### Conversor y runtime compartido (sin allocs al colocar bloques)
- `tools/make_structures_1165.py`: lee los `.nbt` reales de `mcp-diff/v1165/client.jar` (13 de `ruined_portal` y 167 de `bastion`) junto con los 60 pools de `Bastion*Pools.java`, hornea el `final_state` de cada `minecraft:jigsaw` directamente en la malla RLE y genera `RuinedPortalData1165.h` y `BastionData1165.h`.
- `src/net/minecraft/src/StructureTemplate1165.h/.cpp`: tipos comunes, caché perezosa de IDs (`Block::*` y `NewFeatures::findBlockByKey`), transformación exacta de `StructureTemplate::transform` (mirror + rotación + pivot), rotación de metadatos (`BlockStairs`, `BlockChest`, `NewFeatureChain`) y streamer RLE `forEachTemplateVoxel` in-place (0 allocs en heap por chunk).
- `src/net/minecraft/src/LootTable1165.h/.cpp`: las 5 tablas de cofres de 1.16.5 (`ruined_portal`, `bastion_bridge`, `bastion_hoglin_stable`, `bastion_other`, `bastion_treasure`) con pools, rolls, pesos, rangos de cantidad, `set_damage` (fracción de durabilidad restante), `enchant_randomly` (excluyendo `isTreasureOnly`) y encantamiento explícito de `Mojang1165Enchantments::soulSpeed` para libros y botas de oro. Baraja los huecos libres del cofre para no pisar drops garantizados (como el `lodestone` de `bastion_bridge`).

### Fase 1 — Ruined Portals (Overworld y Nether, solo mundos `NewFeatures`)
- `src/net/minecraft/src/RuinedPortalData1165.h`: 13 plantillas reales (10 normales `portal_1..10`, 3 gigantes `giant_portal_1..3` con 5% de probabilidad).
- `src/net/minecraft/src/MapGenRuinedPortal.h/.cpp`:
  - Separación 1.16.5 exacta: Overworld `spacing=40, sep=15, salt=34222645`; Nether `spacing=25, sep=10, salt=34222645`.
  - Clasificación por bioma (`DESERT`, `JUNGLE`, `SWAMP`, `MOUNTAIN`, `OCEAN`, `STANDARD`, `NETHER`) y detección `cold` (`temperature < 0.15f`).
  - Altura `placedY` diferida al primer `addComponentParts` midiendo solo columnas ya cargadas (`world->chunkExists`), sin forzar carga de chunks vecinos en `generateChunk`.
  - Procesadores en orden 1.16.5: `BlockIgnore` (`airPocket`), decaimiento de oro (30%), lava→magma/netherrack, netherrack→magma (7% si no es frío), `BlockAgeProcessor(mossiness)` + 15% obsidiana→`crying_obsidian`, `LavaSubmergedBlockProcessor` y `BlackstoneReplaceProcessor` (Nether).
  - Postproceso recortado a `chunkBounds`: columnas de netherrack bajo la base, dispersión de netherrack/magma alrededor, enredaderas (`vines`) y hojas de jungla persistentes (`overgrown`).
- Enganches: `ChunkProviderGenerate.h/.cpp` (subido `MAX_STRUCTURE_GENERATORS` a 5, `populate`, `trimStructureStarts`, `recreateStructures`), `ChunkProviderGenerateDecorateLocal.cpp`, `ChunkProviderGeneratePopulateIncremental.cpp` (`PopulateStage::Structures`) y `ChunkProviderHell.h/.cpp` (`provideModernChunk`, `populateModern`, `recreateStructures`). En mundos sin `NewFeatures`, el generador queda `nullptr` (cero impacto).

### Fase 2 — Bastion Remnants (Nether, solo mundos `NewFeatures`)
- `src/net/minecraft/src/BastionData1165.h`: 167 plantillas reales, 60 pools jigsaw, 637 entradas jigsaw (88 nombres internados), 37 cofres y 5 plantillas de entidades.
- `src/net/minecraft/src/MapGenBastion.h/.cpp`:
  - Emplazamiento 1.16.5 exacto: `spacing=27, sep=4, salt=30084232`, `nextInt(5) >= 2` (60%), filtrado de bioma mediante `Nether1165::Generator::noiseBiome` (excluye `BASALT_DELTAS` sin cargar chunks).
  - Ensamblador Jigsaw acotado (`maxDepth=6`, inicio `Y=33`, radio `±80`, tope `kMaxBastionPieces=256`, buffer temporal único de ~13 KB liberado al terminar `StructureBastionStart`, <512 B de pila). Usa ámbito AABB por padre (`scopeOwner`) equivalente al recorte de `VoxelShape` de `JigsawPlacement.java` sin instanciar `VoxelShape`. Soporta las 4 variantes (`housing_units`, `hoglin_stables`, `treasure_room`, `bridge`).
  - Los 12 `ProcessorLists` de bastión de 1.16.5 (incluyendo `AxisAlignedLinearPosTest` en `HIGH_RAMPART` y `REMOVE/ADD_GILDED_BLACKSTONE`).
  - Spawner de magma cubes (`TileEntityMobSpawner::setMobID("LavaSlime")`), cofres con sus 4 tablas de loot y spawn persistente de `EntityPiglin` (ballesta o espada de oro), `EntityPiglinBrute` (`setLocationAndAngles` antes de `initCreature` para fijar `Mem::HOME`) y `EntityHoglin`.
- Enganches: `ChunkProviderHell.h/.cpp` (`provideModernChunk`, `populateModern` antes de `modernDecorator->decorate`, `recreateStructures`).

---

## Ficheros tocados / añadidos

- `tools/make_structures_1165.py` (nuevo)
- `src/net/minecraft/src/StructureTemplate1165.h` (nuevo)
- `src/net/minecraft/src/StructureTemplate1165.cpp` (nuevo)
- `src/net/minecraft/src/LootTable1165.h` (nuevo)
- `src/net/minecraft/src/LootTable1165.cpp` (nuevo)
- `src/net/minecraft/src/RuinedPortalData1165.h` (nuevo, generado)
- `src/net/minecraft/src/MapGenRuinedPortal.h` (nuevo)
- `src/net/minecraft/src/MapGenRuinedPortal.cpp` (nuevo)
- `src/net/minecraft/src/BastionData1165.h` (nuevo, generado)
- `src/net/minecraft/src/MapGenBastion.h` (nuevo)
- `src/net/minecraft/src/MapGenBastion.cpp` (nuevo)
- `src/net/minecraft/src/ChunkProviderGenerate.h`
- `src/net/minecraft/src/ChunkProviderGenerate.cpp`
- `src/net/minecraft/src/ChunkProviderGenerateDecorateLocal.cpp`
- `src/net/minecraft/src/ChunkProviderGeneratePopulateIncremental.cpp`
- `src/net/minecraft/src/ChunkProviderHell.h`
- `src/net/minecraft/src/ChunkProviderHell.cpp`

---

## Memoria de plantillas (medida con `sizeof` en x86 MSVC `/O2`)

| Conjunto | RLE | Descriptores / Metadatos | Total `.rdata` |
| --- | ---: | ---: | ---: |
| Ruined Portals (13 plantillas) | 5,983 B | 454 B (`tpls` 312 + `pal` 90 + `chests` 52) | **6,437 B (6.29 KB)** |
| Bastion Remnants (167 plantillas, 60 pools, 637 jigsaws) | 107,746 B | 10,818 B (`tpls` 4,008 + `jigsaws` 5,733 + `pools` 768 + `pal` 141 + `chests` 148 + `ents` 20) | **118,564 B (115.79 KB)** |
| **Total combinado** | **113,729 B** | **11,272 B** | **125,001 B (122.07 KB)** |

- RAM dinámica durante ensamblaje de un bastión: un único buffer temporal de ~13 KB (`PlacedPieceNode[256]` + `BfsQueueEntry[256]`) liberado al terminar `StructureBastionStart`, más ~48–178 `ComponentBastionPiece` persistentes (~3–7 KB por bastión en `coordMap`).
- RAM dinámica al colocar bloques en un chunk: **0 bytes** (stream RLE directo).

---

## Tiempos medidos de ensamblaje y colocación de bastión

Medido con el mismo algoritmo C++ compilado con MSVC 2022 x86 `/O2` (media de 20 semillas por variante en host PC; nota: en Xbox 733 MHz el coste de CPU será mayor y el tiempo de colocación en juego sumará las escrituras de `World::setBlockAndMetadata` repartidas entre los ~16–25 chunks que cubre cada bastión; además `MapGenBastion.cpp` registra el tiempo real en consola con `MC_LOG_INFO("bastion", ...)` cuando `MC_LOG_LEVEL >= 1`):

| Variante | Ensamblaje Jigsaw (ms) | Decodificación RLE + transform completo (ms) | Piezas | Vóxeles | Cofres | Mobs | Spawners |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `housing_units` | 0.033 ms | 0.496 ms | 77 | 65,471 | 9 | 26 | 0 |
| `hoglin_stables` | 0.046 ms | 0.614 ms | 97 | 82,799 | 8 | 41 | 0 |
| `treasure_room` | 0.091 ms | 0.874 ms | 173 | 125,957 | 6 | 39 | 1 (`LavaSlime`) |
| `bridge` | 0.010 ms | 0.445 ms | 48 | 60,278 | 5 | 32 | 0 |

---

## Bloques e ítems de 1.16.5 ausentes (no inventados)

### Bloques (solo procedentes de procesadores, ninguno aparece directo en plantillas)
1. `minecraft:polished_blackstone_brick_wall` (en `BlackstoneReplaceProcessor` para portales del Nether): degrada limpiamente a `blackstone_wall`.
2. `minecraft:mossy_stone_brick_slab` (en `BlockAgeProcessor`): conserva `stone_brick_slab` (`Block::stairSingle` meta 5/13).
3. `minecraft:mossy_stone_brick_wall` (en `BlockAgeProcessor`): conserva `stone_brick_wall`.

### Ítems de loot (omitidos de sus pools manteniendo los pesos del resto)
1. `minecraft:golden_horse_armor` (`ruined_portal.json`, peso 5).
2. `minecraft:bell` (`ruined_portal.json`, peso 1).
3. `minecraft:piglin_banner_pattern` (`bastion_other.json`, pool 0, peso 9).

Todos los demás bloques (37+) e ítems (`iron_nugget`, `netherite_ingot`, `netherite_scrap`, `ancient_debris`, `spectral_arrow`, `crossbow`, `music_disc_pigstep`, `lodestone`, `gilded_blackstone`, `crying_obsidian`, `lantern`, `chain`, `blackstone_wall`, `stone_brick_wall`, `soulSpeed`, etc.) estaban ya registrados y se usan tal cual.

---

## Paridad y puntos a revisar para PS2 (`wt-152-ps2`)

- **No se tocó `wt-152-ps2`** (trabajo de Codex). Todo el código nuevo compila de forma portable para Xbox y PS2 sin guardas `#ifdef`/`defined(...)`.
- **Al portar a PS2 revisar**:
  1. **Memoria (32 MB EE)**: los 122.07 KB en `.rdata` caben bien, pero conviene activar `trimStructureStarts` también en `ChunkProviderHell` si PS2 sube `PLATFORM_STRUCTURE_START_RETENTION_BLOCKS > 0` para no acumular `StructureBastionStart` viejos en sesiones largas del Nether.
  2. **Decoración local (`PLATFORM_CHUNK_LOCAL_DECORATION`)**: `ChunkProviderGenerateDecorateLocal.cpp` ya quedó actualizado a `MAX_STRUCTURE_GENERATORS` (5) para que los portales en ruinas reserven su caja y no les crezcan árboles encima.
  3. **Presupuesto de frame en EE**: un bastión de `treasure_room` tiene hasta 173 piezas; en `populateModern` la mayoría se descartan al instante por `boundingBox.intersectsWith(chunkBounds)`, pero en los chunks centrales (hasta ~20–30 piezas intersectando un mismo chunk) conviene medir el pico de `populateModern` en consola PS2 por si hiciera falta repartir piezas entre ticks.
  4. **Paridad de bloques/mobs 1.16.5 en PS2**: verificar que `wt-152-ps2` tenga registrados los mismos bloques/ítems/mobs de buzón 166 (`lantern`, `chain`, `blackstone_wall`, `stone_brick_wall`, `lodestone`, `iron_nugget`, `crossbow`, `spectral_arrow`, `music_disc_pigstep`, `EntityPiglin`, `EntityPiglinBrute`, `EntityHoglin`).
