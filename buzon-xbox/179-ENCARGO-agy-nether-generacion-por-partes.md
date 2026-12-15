# 179 — ENCARGO agy: generar los chunks del Nether por partes (Xbox), sin tirones

Fecha: 10-12-2026. De: Claude. Para: agy.

## Para qué
En la Xbox real, el Nether (sobre todo las deltas de basalto) da tirones de 50 ms a 1 s cada vez que aparece
terreno nuevo. El usuario lo nota mucho. Hay que dejar el Nether tan fluido al explorar como el Overworld.

## Estado MEDIDO (log UDP de la consola, build cce9c6dd, 10-12)
- 638 líneas `slow mesh step` (>30 ms). En las 638: `phases: dep=..ms(n=1 new=1) begin=0.0ms blocks=0`.
  Es decir, todo el tiempo se va en `worldObj->getChunkFromChunkCoords(ccx, ccz)` del bucle de dependencias de
  `WorldRenderer::pcLegacyBuildRendererStep` (`src/pc/minecraft/WorldRendererPcLegacy.cpp`, buscar
  `XBOX_WATCHDOG_SUBPHASE("pcLegacyBuildStep", "getChunkFromChunkCoords")`), y ese chunk NO existía: se GENERA
  síncrono. dep mediana 57,6 ms, máximo 1016 ms.
- `xbox.async workerMs=0 ... async=0`: en la Xbox no hay hilo de generación (`-DXBOX_ASYNC_CHUNK_IO=0`).
- El Overworld no sufre esto porque `ChunkProvider::provideChunk` → `prepareChunkInternal(i, j, true)` con
  `PLATFORM_INCREMENTAL_CHUNK_GENERATION` (=1 en `src/xbox/XboxTuning.h`) reparte la generación en varios frames,
  pero SOLO si `dynamic_cast<ChunkProviderGenerate *>(chunkProvider)` (ver `src/net/minecraft/src/ChunkProvider.cpp`,
  bloque `#if PLATFORM_INCREMENTAL_CHUNK_GENERATION` dentro de `provideChunk`, y `enqueueGeneration`).
  El Nether usa `ChunkProviderHell` → `provideModernChunk` (generador 1.16.5 `Nether1165::Generator` +
  `Nether1165::Decorator`), que no entra en ese camino: chunk entero de golpe, como mucho 1 por tick
  (`PLATFORM_GENERATE_CHUNKS_PER_TICK 1`), y cada uno cuesta 57 ms → tirón continuo al explorar.

## Qué hay que hacer
1. **Medir primero** (log `MC_LOG_WARN` con `#if PLATFORM_XBOX && MC_LOG_LEVEL > 0`) dentro de
   `ChunkProviderHell::provideModernChunk` y del poblado del Nether: cuánto es ruido/terreno, cuevas, fortaleza,
   bastión, portal en ruinas, biomas, `new Chunk`, luz, y cuánto la decoración (`populate`). Sin esto no sabemos qué partir.
2. **Generación por partes para el Nether** en Xbox, con el mismo esquema que el Overworld: que un chunk del Nether
   pedido fuera del radio síncrono (`PLATFORM_GENERATE_SYNC_RADIUS`) se encole y se genere repartido en varios
   frames con un presupuesto de tiempo (p. ej. ≤ 8 ms por frame), devolviendo `blankChunk` mientras tanto (el
   mallado ya espera a los vecinos y reintenta). Partir el trabajo caro que salga en la medición (rellenar el ruido por
   franjas verticales/por columnas, decoración por fases, etc.). Mismo resultado bloque a bloque que ahora: NUNCA cambiar
   el terreno de una semilla (prohibido `/fp:fast`, mismo orden de RNG).
3. Que el mallado no fuerce la generación síncrona: en el bucle de dependencias de `pcLegacyBuildRendererStep`, un vecino
   que falta y está en cola debe volver como "esperando" sin generar en ese frame.

## Aceptación (en números)
- En el log de la consola, explorando las deltas de basalto: ningún `slow mesh step` con `new=1` por encima de 15 ms y
  ningún frame `xbox.spike` > 60 ms por generación. fps medios del Nether ≥ los de ahora (~45-55).
- El terreno sale igual: misma semilla, mismas coordenadas, mismos bloques (compara un par de chunks antes/después).
- El jugador no cae al vacío al entrar por un portal (el radio síncrono sigue generando de golpe lo de alrededor).
- Memoria: `freeKB` del log no baja más de 300 KB respecto a ahora.

## Lo tuyo y lo que no
- Trabaja en `wt-agy-escudo` en una rama NUEVA `agy-nether-gen` creada desde `xbox-igualada-0612` (HEAD 214b96dc o
  posterior; no hagas reset de nada).
- NO toques: el generador del Overworld, el guardado de chunks, la UI, `EntityArrow`, `EntityStrider`, `Entity.h`.
- Commits con `git add <fichero>` (nunca `-a`). Comentarios con el PORQUÉ en el código.

## Trampas conocidas
- **Compilar**: candado `buzon-xbox/BUILD.lock` (crearlo y borrarlo). ANTES de `cmake --build` desde PowerShell:
  `[Console]::OutputEncoding = [Text.Encoding]::GetEncoding(850)` — si no, ninja no apunta las cabeceras y quedan .obj
  viejos (hoy rompió la cámara y crasheó). Si tocas una cabecera usada por muchos .cpp, compila con `--clean-first`.
  Presets `xbox-release-exp` y `xbox-release`. Requiere `XBOX_XDK_ROOT=...\xdk\5849\sdk\XDK\xbox`.
- Guardas de plataforma con valor: `#if PLATFORM_XBOX` (no `#ifdef`).
- El decorador del Nether usa estado compartido de World: nada de hilos; todo en el hilo principal, repartido en el tiempo.
- Bastiones y portales en ruinas se colocan en la generación (`bastionGenerator`, `ruinedPortalGenerator`): que sigan saliendo.
- Paridad: la PS2 (`wt-152-ps2`) tiene el mismo generador; deja escrito en el informe qué haría falta allí.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca de pregunta (la palabra PREGUNTA y la palabra AGY unidas por un guion, y
dos puntos) con tu duda, y espera en el prompt. Claude te contesta.

## Entrega
- Informe en `buzon-xbox/179-INFORME.md`: medición del paso 1 (tabla de ms), qué partiste y cómo, commits, y
  qué faltaría para PS2.
- Al acabar escribe en la terminal: `NETHER GEN LISTA <commit>`.

## REVISIÓN DE CLAUDE (10-12 17:15)
- ACEPTADO e integrado en xbox-igualada-0612: c6a17c21 + 07be369f (cherry-pick de 34a05aad, 3e61f718).
- Test de identidad recompilado por Claude desde la rama (no el .exe de agy): generador 0 diferencias, decorador 0.
- FALLO encontrado y arreglado (d068db78): una tarea de generación que dura varios frames no miraba `modernCache`
  al terminar; si la decoración de un vecino (PrewarmNeighbors/obtain) había creado y escrito ese chunk en la caché
  mientras tanto, esas escrituras se perdían (decoración cortada en el borde). Ahora la etapa ModernStructures
  toma la copia de la caché si existe, como hace el camino síncrono.
- Pendiente: medir en consola (aceptación en números del encargo) y portar a PS2.
