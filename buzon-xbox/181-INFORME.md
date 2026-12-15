# Informe 181 — El End generado y poblado por partes (Xbox 1.5.2 y 1.2.5)

- **1.5.2**: `wt-agy-escudo`, rama `agy-end-152` (desde `xbox-igualada-0612` `837335bd`), commit **`45f67dab`**
- **1.2.5**: `wt-agy-125`, rama `agy-125-end` (desde `agy-125-nether` `4c02abd5`), commit **`c8c99c88`**
- **Builds verificados**: los 4 presets Xbox (`xbox-release-exp` y `xbox-release` en 1.5.2 y en 1.2.5) compilados con `--clean-first`, `cp850` y `BUILD.lock`, todos con exit `0` y `0` warnings de compilador en los ficheros tocados.

---

## 1. Qué se implementó (en 1.5.2 y 1.2.5)

### A. Ruido por rango de octavas (`NoiseGeneratorOctaves.h/.cpp`)
- En 1.5.2 se añadieron `generateNoiseOctavesRange` / `generateNoiseOctavesFloatRange` (ya presentes en 1.2.5 desde el encargo 180) para partir las 16 octavas de `noiseGen1` y `noiseGen2` en dos bloques de 8 octavas bit-idénticos sin tocar `generateNoiseOctaves` del Overworld.

### B. `ChunkProviderEnd` incremental (`ChunkProviderEnd.h/.cpp` y `BiomeEndDecorator.h/.cpp`)
- **Generación por partes (`beginGenerationTask` / `advanceGenerationTask` / `takeGeneratedChunk`)**, bajo `#if PLATFORM_INCREMENTAL_CHUNK_GENERATION`, con búferes propios por tarea (~42 KB de pico activo, liberados al terminar) para ser 100% reentrante frente a `provideChunk` síncronos (`cheb <= 1` / `findingSpawnPoint`):
  1. `Noise45_1`: `noiseGen4` (9 pts) + `noiseGen5` (9 pts) + `noiseGen3` (8 octavas, `3×33×3 = 297` pts).
  2. `Noise2_0` / `Noise2_1`: `noiseGen1` en octavas `0..7` y `8..15`.
  3. `Noise3_0` / `Noise3_1`: `noiseGen2` en octavas `0..7` y `8..15`.
  4. `TerrainAndSurface`: comparte `finalizeNoiseFieldFromOctaves` + `fillTerrainFromDensities` con el camino síncrono, ejecuta `replaceBlocksForBiome` y libera los 6 búferes de ruido.
  5. `BuildChunk`: siembra `endRNG`, carga biomas, crea `new Chunk`, ejecuta `generateSkylightMap()` y libera el búfer temporal.
- **Población por partes (`beginPopulateTask` / `advancePopulateTask`)**:
  - `BiomeEndDecorator::runEndOres(...)`: ejecuta solo `generateOres()` sin tocar `BiomeDecorator.*` ni dejar `currentWorld` activo entre frames.
  - Copia `endWorld->rand` al iniciar la tarea y lo devuelve al finalizar; guarda y restaura `BlockSand::fallInstantly` en cada slice:
    1. `Ores`: `runEndOres` (o `biome->decorate` como fallback).
    2. `SpikeCheck`: misma comprobación `nextInt(5) == 0`, posición `(sx, sy, sz)`, altura/radio y base de `whiteStone` que `BiomeEndDecorator` + `WorldGenSpikes`.
    3. `SpikeLayers`: coloca **4 capas Y de obsidiana por slice** (~200 `setBlockWithNotify` máx. frente a ~1900 de golpe en un pilar de radio 4 y altura 37); al rematar crea `EntityEnderCrystal` y coloca `bedrock`.
    4. `Dragon`: misma guarda `EndDragonSpawnPolicy::isCentralChunk` + `EndDragonState::get(endWorld)->isDefeated()` + `EndDragonSpawnPolicy::shouldSpawnDragon(..., hasLivingEnderDragonInWorld)` → el dragón sale exactamente una vez y nunca se duplica ni se pierde.
- **Logs Xbox (`#if PLATFORM_XBOX && MC_LOG_LEVEL > 0`)**:
  - `MC_LOG_WARN("end.gen", ...)` y `MC_LOG_WARN("end.pop", ...)` en el camino síncrono (`>= 15 ms`), y `MC_LOG_WARN("end.slice", ...)` si un slice individual supera `15 ms`.

### C. Integración en `ChunkProvider` (`ChunkProvider.h/.cpp`)
- `provideChunk` y `provideChunkForMesh` aceptan `ChunkProviderEnd` (el mallado de `WorldRendererPcLegacy` nunca vuelve a generar síncrono en el End; el radio `cheb <= 1` y `findingSpawnPoint` mantienen generación síncrona para el jugador).
- `publishPreparedChunk` encola chunks del End listos en `netherPopulateQueue` (compartida por instancia, ya que un `ChunkProvider` solo tiene un proveedor subyacente) fuera de `findingSpawnPoint`.
- `drainPendingEndGeneration` usa los mismos presupuestos (`3000 us`/frame, `4000 us`/tick), priorizando terreno en curso o `cheb <= 2` y alternando con la población.
- `populate`, `isChunkPopulationPending`, `cancelQueuedGeneration`, `~ChunkProvider` y `unload100OldestChunks` (protección 3×3 del `popTask` activo) cubren `ChunkProviderEnd` igual que `ChunkProviderHell`.

---

## 2. Tests de identidad bit a bit (1.5.2 y 1.2.5)

Compilado y ejecutado en host contra los fuentes reales de cada árbol (`ChunkProviderEnd.cpp`, `BiomeEndDecorator.cpp`, `WorldGenSpikes.cpp`, `NoiseGeneratorOctaves.cpp`, `NoiseGeneratorPerlin.cpp`, `MathHelper.cpp`, `Random.cpp`) con MSVC x86 `/O2 /fp:strict` (sin `/fp:fast`), `/DXBOX_PLATFORM=1` y tope de seguridad de 64 pasos por tarea en todos los bucles (`verify_end.cpp`):

- **Cobertura**: **56 chunks de generación** (toda la isla central `-3..3 × -3..3` + 7 chunks exteriores), **56 pasadas reentrantes** con `provideChunk` síncrono intercalado en pasos 2 y 4, **49 chunks de población** (`-3..3 × -3..3`) y repetición explícita de `(0, 0)` para comprobar que el dragón no se duplica.

| Versión | Gen síncrono (ms/chunk) | Gen partido (ms/chunk, 7 pasos) | Máx. slice gen (ms) | Pop (pasos/chunk) | Torres / Cristales / Dragones (tras repetir 0,0) | Escrituras exactas | Diferencias (gen / reentrante / pop) |
|---|---:|---:|---:|---:|---|---:|---|
| **1.5.2** (`45f67dab`) | 0,701 | 0,696 (`0,004–0,189` media/paso) | 0,343 | 3,7 | 6 / 6 / 1 (1) | 3748 / 3748 | **0 / 0 / 0** |
| **1.2.5** (`c8c99c88`) | 0,715 | 0,711 (`0,004–0,191` media/paso) | 0,342 | 3,7 | 6 / 6 / 1 (1) | 3748 / 3748 | **0 / 0 / 0** |

> En Xbox (~20× sobre host x86), cada slice de generación queda en ~0,1–4 ms (muy por debajo de 15 ms).
> Nota del test: una primera corrida colgó por una recursión en el trampolín mock `entityJoined` del propio test (llamada virtual a sí mismo en vez de cualificada `World::entityJoinedWorld`); corregido y protegidos todos los bucles con límite de 64 pasos + fallo explícito (exit `2`).

---

## 3. Paridad PS2 (`wt-152-ps2` y `wt-125-ps2`)

- Los ficheros portables (`NoiseGeneratorOctaves.*`, `BiomeEndDecorator.*`, `ChunkProviderEnd.*`, `ChunkProvider.*`) soportan ya `#if PLATFORM_FLOAT_TERRAIN_NOISE` y `#if PLATFORM_INCREMENTAL_CHUNK_GENERATION`, sin código exclusivo de Xbox fuera de los logs `#if PLATFORM_XBOX && MC_LOG_LEVEL > 0`.
- Qué haría falta en PS2:
  1. Cherry-pick de `45f67dab` en `wt-152-ps2` (después de portar el 179) y de `c8c99c88` en `wt-125-ps2` (después de portar el 180).
  2. En el mallador nativo de PS2 (`WorldRendererPs2.cpp:616`), sustituir la llamada síncrona a `getChunkFromChunkCoords` por `ChunkProvider::provideChunkForMesh(ccx, ccz)` para que ni el Nether ni el End generen síncrono durante el mallado.
  3. Como PS2 tiene `PLATFORM_DEFERRED_POPULATE=1`, la rama `#elif PLATFORM_INCREMENTAL_CHUNK_GENERATION` de `publishPreparedChunk` queda inactiva allí y el End pasa por `populateQueue` / `populateDeferredStep`: conviene añadir una rama en `populateDeferredStep` que detecte `ChunkProviderEnd` y avance `beginPopulateTask` / `advancePopulateTask` paso a paso, así los pilares de obsidiana de hasta 1900 bloques también se reparten en slices de 4 capas en el EE (294 MHz) y el dragón conserva exactamente la misma guarda única.
  4. Si en el EE un slice de 8 octavas (`Noise2_0` / `Noise3_0`) superase el presupuesto de tick, basta bajar el paso a 4 octavas en `ChunkProviderEnd.cpp` (`generateNoiseOctavesFloatRange` ya admite cualquier rango).
