# Informe 180 — Nether 1.2.5 generado y poblado por partes (Xbox)

- **Worktree y rama**: `wt-agy-125`, rama `agy-125-nether` (desde `a1adf7cb`)
- **Commits**:
  - `5b56a3d4` — `Nether 1.2.5: slice noise octaves, terrain generation, and population`
  - `4c02abd5` — `Xbox 1.2.5: wire incremental Nether streaming and non-blocking mesh deps`
- **Builds verificados**: `xbox-release-exp` (exit `0`) y `xbox-release` (exit `0`, `OptiCraft.iso` generado), 0 warnings de compilador en los 7 ficheros tocados.

---

## 1. Qué se portó y cómo

### A. Ruido por rango de octavas (`NoiseGeneratorOctaves.h/.cpp`)
- Añadidos `generateNoiseOctavesRange(...)` y `generateNoiseOctavesFloatRange(...)` (sin tocar `generateNoiseOctaves` usado por el Overworld): evalúan exactamente `[max(firstOctave, octaveBegin), min(octaves, octaveEnd))` empezando en `skippedOctaveAmplitude(start)`. Como `1/2^k` es exacto en IEEE-754 binario (float y double), partir las 16 octavas en dos bloques de 8 es bit-idéntico.

### B. `ChunkProviderHell` incremental (`ChunkProviderHell.h/.cpp`)
- **Generación (`beginGenerationTask` / `advanceGenerationTask` / `takeGeneratedChunk`)**, bajo `#if PLATFORM_INCREMENTAL_CHUNK_GENERATION`, con búferes de ruido y `Random genRng` propios de la tarea (~52 KB de pico activo, liberados al terminar) para ser 100% reentrante frente a llamadas síncronas `provideChunk()` (`cheb <= 1` / `findingSpawnPoint`):
  1. `NoiseAB_C`: `field_4177_a` (25 pts) + `field_4176_b` (25 pts) + `field_4167_k` (8 octavas, 425 pts).
  2. `NoiseD0` / `NoiseD1`: `field_4169_i` partido en octavas `0..7` y `8..15`.
  3. `NoiseE0` / `NoiseE1`: `field_4168_j` partido en octavas `0..7` y `8..15`.
  4. `TerrainFill`: comparte `finalizeNoiseFieldFromOctaves` + `fillTerrainFromNoiseField` con el camino síncrono; libera los 6 búferes 3D al acabar.
  5. `ReplaceBlocks`: comparte `replaceHellBlocksWith` usando `genRng` (sembrado igual que `provideChunk`); libera los 3 búferes 2D al acabar.
  6. `Caves`: `caveGenerator->generateRange(..., PLATFORM_GENERATION_SOURCE_COLUMNS_PER_STEP)` (16 columnas fuente/slice, bit-idéntico).
  7. `Bridge`: `netherBridgeGenerator->generateRange(..., PLATFORM_STRUCTURE_SOURCE_COLUMNS_PER_STEP)`.
  8. `BuildChunk`: sincroniza `hellRNG = genTask->genRng`, construye `new Chunk`, carga biomas y `resetRelightChecks()`.
- **Población incremental (`beginPopulateTask` / `advancePopulateTask`)**:
  - Copia `hellRNG` en `popTask->rng` al empezar (inmune a `provideChunk` intercalados) y lo devuelve a `hellRNG` al terminar, guardando y restaurando `BlockSand::fallInstantly` en cada slice:
    - `Fortress` (`generateStructuresInChunk`) → `Lava` (4/slice, 2 slices) → `Fire` (4/slice) → `Glowstone1` (3/slice) → `Glowstone2` (3/slice) → `Mushrooms` (marrón y rojo).
  - Mantiene exactamente el mismo orden de draws de RNG dentro de cada chunk que `populate()`.
- **Medición Xbox (`#if PLATFORM_XBOX && MC_LOG_LEVEL > 0`)**:
  - `MC_LOG_WARN("nether.gen", ...)` en `provideChunk` síncrono (`>= 15 ms`, desglose `terrain/replace/caves/bridge/chunk`).
  - `MC_LOG_WARN("nether.pop", ...)` en `populate` síncrono (`>= 15 ms`, desglose `struct/features`).
  - `MC_LOG_WARN("nether.slice", ...)` en `advanceGenerationTask` / `advancePopulateTask` si un slice individual supera `15 ms`.

### C. `ChunkProvider` y mallado no bloqueante (`ChunkProvider.h/.cpp`, `WorldRendererPcLegacy.cpp`)
- `ChunkProvider::provideChunk`: acepta `ChunkProviderHell` bajo `PLATFORM_INCREMENTAL_CHUNK_GENERATION` (fuera de `cheb <= 1` encola y devuelve `blankChunk`; dentro de `cheb <= 1` o con `findingSpawnPoint` sigue siendo síncrono).
- `ChunkProvider::publishPreparedChunk`: para `ChunkProviderHell` (Overworld sin cambios), encola los hasta 4 chunks listos en `netherPopulateQueue` en lugar de poblarlos en línea.
- `ChunkProvider::drainPendingNetherGeneration`: comparte los presupuestos de Xbox (`3000 us`/frame, `4000 us`/tick), priorizando terreno en curso o `cheb <= 2` y alternando con `netherPopulateQueue`.
- `ChunkProvider::unload100OldestChunks`: protege contra evicción el 3×3 de un `popTask` activo; `isChunkPopulationPending` reporta chunks en `netherPopulateQueue` / `popTask`.
- `ChunkProvider::provideChunkForMesh`: usada desde `WorldRenderer::pcLegacyBuildRendererStep` (`WorldRendererPcLegacy.cpp:344` vía `worldObj->getIChunkProvider()`) para que un vecino faltante nunca fuerce generación síncrona dentro de un paso de malla.

---

## 2. Test de identidad bit a bit (48 chunks, MSVC x86 `/O2 /fp:strict`)

Compilado en host enlazando directamente los fuentes reales de `wt-agy-125` (`ChunkProviderHell.cpp`, `NoiseGeneratorOctaves.cpp`, `NoiseGeneratorPerlin.cpp`, `MapGenBase.cpp`, `MapGenCavesHell.cpp`, `MathHelper.cpp`, `Random.cpp`) con `/O2 /fp:strict` (sin `/fp:fast`) y `/DXBOX_PLATFORM=1`:

- **Chunks probados**: **48 chunks** (`cx = -3..4`, `cz = -3..2`, semilla `123456789012345`).
- **Resultados de identidad**:
  - `Gen mismatches`: **0** (comparación byte a byte de `blocks[32768]` y `biomeArray[256]`).
  - `Re-entrant mismatches`: **0** (intercalando `provideChunk(cx+77, cz-53)` en los pasos 2 y 6 de cada tarea).
  - `Populate mismatches`: **0** (verificando secuencia exacta de llamadas, coordenadas y draws de RNG de fortaleza/lava/fuego/glowstone1/glowstone2/setas, intercalando `provideChunk` en mitad del poblado).
- **Tiempos medidos en host (x86 `/O2 /fp:strict`, media de 48 chunks)**:
  - Generación síncrona media: `1,430 ms/chunk`.
  - Generación partida media: `1,389 ms/chunk` en `28,0` pasos/chunk (`NoiseAB_C` `0,209 ms`, `NoiseD0` `0,251 ms`, `NoiseD1` `0,120 ms`, `NoiseE0` `0,248 ms`, `NoiseE1` `0,121 ms`, `TerrainFill` `0,044 ms`, `ReplaceBlocks` `0,235 ms`, `Caves` `0,001–0,010 ms`/slice × 19, `Bridge` `0,003 ms`, `BuildChunk` `0,005 ms`). En Xbox (~20×) cada slice queda en ~1–5 ms, muy por debajo del umbral de 15 ms.
  - Población partida: media de `10,5` pasos/chunk.

- **No tocados**: Overworld (`ChunkProviderGenerate.*`), guardado de chunks, UI, mods, `wt-opti30`.

---

## 3. Paridad PS2 1.2.5 (`wt-125-ps2`)

- Todo el código de `NoiseGeneratorOctaves.*`, `ChunkProviderHell.*` y `ChunkProvider.*` ya soporta `#if PLATFORM_FLOAT_TERRAIN_NOISE` y `#if PLATFORM_INCREMENTAL_CHUNK_GENERATION` sin dependencias de Xbox fuera de los logs `#if PLATFORM_XBOX && MC_LOG_LEVEL > 0`.
- Para portarlo a `wt-125-ps2`:
  1. Hacer cherry-pick de `5b56a3d4` y `4c02abd5` sobre la rama PS2 1.2.5.
  2. Conectar el mallador nativo de PS2 (`WorldRendererPs2.cpp`, equivalente a `WorldRendererPcLegacy.cpp`) a `ChunkProvider::provideChunkForMesh()` en su bucle de dependencias de vecinos para que no fuerce generación síncrona al mallar.
  3. En PS2 `PLATFORM_DEFERRED_POPULATE` suele estar a `1`: comprobar si la cola `populateQueue` existente de PS2 ya llama a `ChunkProviderHell::populate()` entero en un tick o si conviene enrutar `ChunkProviderHell` a `ChunkProviderHell::beginPopulateTask` / `advancePopulateTask` dentro de `populateDeferredStep()` para repartir fortaleza + lava/fuego/glowstone en el EE.
  4. Si en el EE (294 MHz) algún slice de `NoiseD0`/`NoiseE0` (8 octavas) o `ReplaceBlocks` pasara de 6–8 ms, se puede bajar fácilmente a 4 octavas por slice con `generateNoiseOctavesFloatRange` (ya soporta cualquier rango) y partir `replaceHellBlocksWith` en 2 mitades de `k = 0..7` y `8..15`.
