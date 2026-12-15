# Informe 179 — Generación y población incremental del Nether en Xbox

- **Rama**: `agy-nether-gen` (en `wt-agy-escudo`, desde `xbox-igualada-0612` `214b96dc`)
- **Commits**:
  - `34a05aad` — `Nether 1.16.5: slice terrain generation and biome decoration`
  - `3e61f718` — `Xbox: incremental Nether generation, population, and non-blocking mesh deps`
- **Builds verificados**: `xbox-release-exp` (`--clean-first`, exit `0`) y `xbox-release` (`--clean-first`, exit `0`, `OptiCraft.iso` generado), 0 warnings nuevos en los 9 ficheros tocados.

---

## 1. Diagnóstico y medición (Paso 1)

### Causas raíz medidas
1. **`ChunkProvider::provideChunk` (`ChunkProvider.cpp`)** solo despachaba `ChunkProviderGenerate *` bajo `PLATFORM_INCREMENTAL_CHUNK_GENERATION`; `ChunkProviderHell` caía al camino síncrono (`genChunksThisTick < 1`), generando columnas completas dentro de `WorldRenderer::pcLegacyBuildRendererStep`.
2. **Picos de 500–1016 ms en Basalt Deltas**: al publicar un chunk, `ChunkProvider::publishPreparedChunk` invocaba hasta **4 `populate()` síncronos en el mismo frame** (en Xbox `PLATFORM_DEFERRED_POPULATE = 0`). Cada `populateModern` en `basalt_deltas` costaba **6,5×** más decoración que `nether_wastes` y además disparaba **3,9–5,0 fallos síncronos de `ModernTerrainCache::obtain()`** (generando vecinos completos en cascada dentro de `decorate`).
3. **Dependencias del mesh builder (`WorldRendererPcLegacy.cpp:355`)**: llamaban a `worldObj->getChunkFromChunkCoords(ccx, ccz)`, que incluso con generación incremental forzaba generación síncrona cuando `cheb <= PLATFORM_GENERATE_SYNC_RADIUS` (1).

### Instrumentación añadida para consola (`#if PLATFORM_XBOX && MC_LOG_LEVEL > 0`)
- `ChunkProviderHell::provideModernChunk`: `MC_LOG_WARN("nether.gen", ...)` si `total >= 15 ms`, desglosando `cache`, `biomes`, `noise`, `surf`, `carv`, `struct` (`netherBridge`+`bastion`+`ruinedPortal`) y `chunk` (`new Chunk`+`wideIds`+`high`+`biomes`+`relight`).
- `ChunkProviderHell::populateModern`: `MC_LOG_WARN("nether.pop", ...)` si `total >= 15 ms`, desglosando `struct`, `dec` y `cacheMiss` (`ModernTerrainCache::missCount`).
- `ChunkProviderHell::advanceGenerationTask` / `advancePopulateTask`: `MC_LOG_WARN("nether.slice", ...)` si un slice individual supera `15 ms`.

### Tabla de tiempos medidos (host MSVC x86 `/O2 /fp:strict`, media de 8 chunks/bioma, semilla `123456789012345`)

> Nota: los tiempos de abajo son medidos en host x86 con los mismos flags de FP (`/O2 /fp:strict`, sin `/fp:fast`). En el Celeron 733 MHz de la Xbox clásica escalan ~20–25× (lo que coincide con los ~57,6 ms medianos y ~1016 ms máximos medidos por Claude en consola).

#### A. Generación de terreno (`Nether1165::Generator`, 40 chunks)

| Bioma | Total síncrono (ms) | `biomes` (ms) | `noiseCols` (ms) | `noiseFill` (ms) | `surface+bedrock` (ms) | `carvers` (ms) | `biomeArr` (ms) | Slices | Máx. slice (ms) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `nether_wastes` | 1,474 | 0,058 | 0,750 | 0,021 | 0,391 | 0,191 | 0,063 | 26 | 0,217 |
| `soul_sand_valley` | 1,353 | 0,053 | 0,748 | 0,021 | 0,341 | 0,127 | 0,063 | 26 | 0,117 |
| `crimson_forest` | 1,369 | 0,058 | 0,754 | 0,026 | 0,275 | 0,196 | 0,061 | 26 | 0,287 |
| `warped_forest` | 1,502 | 0,061 | 0,742 | 0,031 | 0,291 | 0,313 | 0,064 | 26 | 0,318 |
| `basalt_deltas` | 1,458 | 0,056 | 0,762 | 0,024 | 0,325 | 0,226 | 0,064 | 26 | 0,274 |

#### B. Decoración (`Nether1165::Decorator`, 40 chunks × vecindad 3×3)

| Bioma | Síncrono 2×2 con misses (ms) | Misses `obtain()` | Síncrono 3×3 precargado (ms) | Slices (media / máx.) | Máx. slice tras partir (ms) | Reducción pico |
|---|---:|---:|---:|---:|---:|---:|
| `nether_wastes` | — | — | 0,173 | 22,1 / 23 | 0,058 | 3,0× |
| `soul_sand_valley` | — | — | 0,169 | 23,0 / 23 | 0,066 | 2,6× |
| `crimson_forest` | — | — | 0,384 | 31,2 / 36 | 0,117 | 3,3× |
| `warped_forest` | — | — | 0,495 | 35,5 / 42 | 0,120 | 4,1× |
| `basalt_deltas` | **4,951** (1,340 dec + 3,585 misses) | **5,0** | 1,690 | 75,0 / 87 | **0,163** | **30,4×** |

---

## 2. Qué se partió y cómo (Pasos 2 y 3)

### A. `Nether1165::Generator::ChunkTask` (`Nether1165Generator.h/.cpp`)
Máquina de estados independiente del motor (mantiene compatibilidad con `tools/nether1165`) con su propio `noiseBiomeCache[6][6]`, `surfaceRng` y `carvingMask` (4 KB) para que una llamada síncrona intercalada (`findingSpawnPoint` / `cheb <= 1`) nunca corrompa una tarea incremental en curso:
- `Stage::Biomes`: 2 slices de 3 filas (`18` llamadas `noiseBiome`/slice).
- `Stage::NoiseCols`: 25 columnas (`5×5`) en slices de 3 columnas (`Impl::columnCache` 16×16 es directo sin autocolisión para un chunk).
- `Stage::NoiseFill`: 4 slices (`1` fila `xc`/slice).
- `Stage::Surface`: 4 slices de 4 filas `lx` + `buildBedrock` al final reutilizando el mismo `surfaceRng`.
- `Stage::Carvers`: 17 filas `sx` en slices de 3 filas (cada `(sx, sz)` siembra su propio `WorldgenRandom`).
- `Stage::BiomeArray`: relleno de `biomes[256]`.

### B. `Nether1165::Decorator::Task` (`Nether1165Features.h/.cpp`)
Reproduce el orden exacto de `s_stages`, `setFeatureSeed` y draws de RNG de `Decorator::decorate`, partiendo 1 feature por slice y sub-partiendo los pesados:
- `countMultiLayer` (especialmente `DELTA` con `count = 40`, que inicialmente era el mayor pico de `0,557 ms` host): partido a **24 escaneos de columna por slice**.
- Lotes por slice: `LARGE_BASALT_COLUMNS` (2), `DELTA` / `SMALL_BASALT_COLUMNS` / `*_FUNGI` / `PATCH_*FIRE` (4), `GLOWSTONE_*` (3), `BASALT_PILLAR` / `*_VINES_F` (5), `ORE_*` / `BASALT_BLOBS` / `BLACKSTONE_BLOBS` / `*_VEGETATION` / `NETHER_SPROUTS_F` (8).

### C. `ChunkProviderHell` incremental (`ChunkProviderHell.h/.cpp`)
Bajo `#if PLATFORM_INCREMENTAL_CHUNK_GENERATION`:
- **Generación (`beginGenerationTask` / `advanceGenerationTask` / `takeGeneratedChunk`)**:
  - Nether 1.16.5: toma de `modernCache` si ya existía; si no, avanza `ChunkTask` slice a slice → `ModernStructures` (paleta→`abyte0`, `netherBridgeGenerator`, `bastionGenerator`, `ruinedPortalGenerator`) → `ModernBuildChunk` (`new Chunk`, `wideIds`, `high`, `biomes`, `resetRelightChecks`).
  - Nether clásico 1.5.2 (mundos sin NewFeatures): partido en 3 fases (`ClassicTerrain` → `ClassicReplaceAndStructures` → `ClassicBuildChunk`).
- **Población incremental (`beginPopulateTask` / `advancePopulateTask`)**:
  - `PrewarmNeighbors`: precalienta de forma incremental en `modernCache` las columnas faltantes del 3×3 `(px-1..px+1, pz-1..pz+1)` (máximo 5, caben sobradamente en `MAX_ENTRIES = 8` sin RAM extra). Elimina las cascadas síncronas de `obtain()`.
  - `Structures`: `generateStructuresInChunk` para fortaleza, bastión y portal en ruinas.
  - `Decorate`: avanza `Decorator::Task` construyendo un `ModernDecorationLevel` fresco en pila por slice (sin punteros colgantes entre frames) y restaurando `BlockSand::fallInstantly` tras cada slice.

### D. `ChunkProvider` y `WorldRendererPcLegacy` (`ChunkProvider.h/.cpp`, `WorldRendererPcLegacy.cpp`)
- `ChunkProvider::provideChunk` acepta `ChunkProviderHell` en `PLATFORM_INCREMENTAL_CHUNK_GENERATION`: fuera de `cheb <= PLATFORM_GENERATE_SYNC_RADIUS` (1) encola y devuelve `blankChunk`; dentro de `cheb <= 1` o con `findingSpawnPoint` sigue siendo síncrono (el jugador nunca cae al vacío al cruzar un portal).
- `ChunkProvider::publishPreparedChunk`: solo para `ChunkProviderHell` moderno (Overworld intacto), encola los hasta 4 vecinos listos en `netherPopulateQueue` en vez de poblarlos en línea.
- `ChunkProvider::drainPendingNetherGeneration`: usa los mismos presupuestos de Xbox (`PLATFORM_GENERATION_FRAME_BUDGET_US = 3000`, `PLATFORM_GENERATION_BUDGET_US = 4000`), priorizando terreno en curso o a `cheb <= 2` y alternando con `netherPopulateQueue`.
- `ChunkProvider::unload100OldestChunks`: protege contra evicción el 3×3 alrededor de un `popTask` activo. `isChunkPopulationPending` reporta chunks en `netherPopulateQueue` / `popTask`.
- `ChunkProvider::provideChunkForMesh`: nueva entrada no bloqueante llamada desde `WorldRenderer::pcLegacyBuildRendererStep` (`WorldRendererPcLegacy.cpp:360`). Nunca dispara generación síncrona durante el meshing (ni siquiera a `cheb <= 1`), devolviendo `blankChunk` para que la sección espere limpiamente.

---

## 3. Verificación de identidad bit a bit y memoria

- **Test standalone (`verify_nether1165.cpp`, MSVC x86 `/O2 /fp:strict`)**:
  - **Generador**: `0` bytes distintos en **40 chunks** (8 por cada uno de los 5 biomas) comparando `generateChunk` vs `ChunkTask` en `blocks[32768]` y `biomes[256]`, más **40 pasadas adicionales con `generateChunk` síncrono intercalado en los pasos 5 y 15** (`0` diferencias).
  - **Decorador**: `0` bytes distintos en **360 chunks** (40 centros × vecindad 3×3) comparando `Decorator::decorate` vs `Decorator::Task` en `blocks[32768]` y `high`.
- **Delta de memoria**:
  - `sizeof(Nether1165::Generator::ChunkTask) = 112 B` (+ 4 KB `carvingMask`), `sizeof(Nether1165::Decorator::Task) = 96 B`.
  - Pico activo simultáneo (`genTask` + `popTask` en `PrewarmNeighbors`): **~104 KB** (buffers liberados al acabar cada tarea; `ModernTerrainCache` mantiene `MAX_ENTRIES = 8`). Muy por debajo del tope de 300 KB.
- **No tocados**: `ChunkProviderGenerate.*`, guardado de chunks, UI, `EntityArrow`, `EntityStrider`, `Entity.h`, `wt-xbox-igualada`, `wt-152-ps2`.

---

## 4. Paridad PS2 (`wt-152-ps2`)

- Los ficheros portables (`Nether1165Generator.*`, `Nether1165Features.*`, `ChunkProviderHell.*`, `ChunkProvider.*`) están ya preparados bajo `#if PLATFORM_INCREMENTAL_CHUNK_GENERATION` sin código específico de Xbox fuera de los logs `#if PLATFORM_XBOX && MC_LOG_LEVEL > 0`.
- Para portarlo a `wt-152-ps2`:
  1. Hacer cherry-pick de `34a05aad` y `3e61f718` sobre la rama PS2 (revisando que `NETHER1165_FLOAT_CORE` en `Nether1165Generator.cpp` compila igual en los nuevos helpers — ya usan `nreal` y `lerpN`).
  2. Comprobar que en PS2 el mesh builder propio (`WorldRendererPs2.cpp`, equivalente a `WorldRendererPcLegacy.cpp`) llame a `ChunkProvider::provideChunkForMesh()` en su búsqueda de vecinos para no forzar generación síncrona.
  3. En PS2 `PLATFORM_DEFERRED_POPULATE` ya puede estar a `1`: verificar si `populateDeferredStep` / `enqueuePopulate` en `ChunkProvider.cpp` ya maneja `ChunkProviderHell` o si conviene activar la rama `netherPopulateQueue` (`PrewarmNeighbors` + `Decorator::Task`) también cuando `PLATFORM_DEFERRED_POPULATE == 1`, porque en el EE los fallos de `ModernTerrainCache::obtain()` son aún más caros (~1,4 s/chunk).
  4. Ajustar si hace falta `COLS_PER_STEP` (3 → 1 o 2) y el lote de `countMultiLayer` (24 → 8–12) en `NETHER1165_FLOAT_CORE` para el EE a 294 MHz.
