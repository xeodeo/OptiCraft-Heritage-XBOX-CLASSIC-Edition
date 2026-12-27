# 239 — 1.7.10: sin memoria al crear un segundo mundo + música (mem-1710, 26-12)

Rama `port1710-mem` (worktree `wt-1710-mem`, sale de port1710 87f9a7d9). Push a `xbox`.

## Commits
- `238dbed4` 1.7.10 Xbox: fix out of memory creating a second world
- `5a34d21c` 1.7.10 Xbox: music like the Java 1.7.10 MusicTicker

## Fallo 1: "out of memory" al crear mundo

### Causa (medida en xemu a 64 MB, build autotest con MC_LOG_LEVEL=2)
- Las etapas de carga (WorldLoadTrace) dicen dónde: en el PRIMER chunk de un mundo nuevo, la etapa
  `structures` se comía **-12 424 KB en 66 ms** (2.º mundo: -9 196 KB).
- Sonda por generador: es el **stronghold** (`MapGenStronghold::ensureStructureCoords`, 3 × findBiomePosition).
  Con estadísticas del IntCache: **217 arrays grandes × 17 956 ints (70 KB) = 15 MB**.
- Motivo: `IntCache` (igual que Java) hace TODOS los arrays grandes del tamaño de la petición más grande vista
  (`intCacheSize`). La búsqueda del spawn (radio 256) lo sube a 17 956 ints; después la cadena GenLayer de
  1.7.10 (mucho más profunda y con ramas que la de 1.6.4) pide ~217 arrays por consulta, casi todos de unos
  pocos miles de ints, pero cada uno se crea de 70 KB. Y el pool es estático: no se liberaba nunca (reset solo
  quita 1 array por llamada), ni al salir al menú.
- En la consola: tras una sesión larga el menú tenía 13 656 KB libres (texturas 10,7 MB) → crear mundo pedía
  esos ~12 MB de golpe → bad_alloc.
- Encima, el bad_alloc salía del **constructor de World** (initialSpawn): un constructor que lanza no ejecuta
  su destructor, así que chunk provider, chunks generados, WorldInfo, MapStorage y save handler quedaban
  perdidos → se quedaba en ~200 KB libres y todo intento siguiente fallaba igual.
- 1.6.4 (wt-164) tiene el MISMO IntCache (código idéntico), pero su cadena de capas es mucho más corta, por eso
  el pool sobredimensionado no llegaba a romper. No medido en xemu.

### Arreglo
- `IntCache`: arrays del tamaño pedido, reutilización best-fit, y el reset libera lo que pase de 2 MB.
  `IntCache::releaseAll()` al volver al menú y en la ruta de OOM. Los valores que escriben las capas son los
  mismos: no cambia ninguna semilla (generación por chunk sin cambio de tiempo: provideChunk 19,6 → 17,9 ms).
- `World` (ctor con settings): try/catch que libera lo ya creado (`releaseOwnedResources`, el cuerpo del
  destructor) y relanza. Punteros del World inicializados a nullptr.
- Log de OOM: ahora dice la etapa (`out of memory in stage '...'`) y la memoria tras limpiar.
- Autotest: `D:\autocycle.txt` ("rondas segundos") crea mundo, sale al menú y repite
  (scripts `buzon-xbox/scripts-claude/compilar/at1710-mem.ps1` + `xemu1710mem.ps1`, xemu con copia de
  xemu.toml a 64 MB; el del usuario no se toca).

### Números (xemu 64 MB, freeKB en el menú antes de cada mundo)
| ronda | antes | después |
|---|---|---|
| 0 (arranque) | 35 020 | 35 016 |
| 1 | 24 848 | 32 304 |
| 2 | 24 072 | 31 528 |
| 3 | — | 30 876 |
| 4 | — | 30 556 |
| 5 | — | 30 444 |

Pico al crear mundo (etapa structures): antes -12 424 / -9 196 KB; después -712 / -1 088 / -420 / -360 / -284 / -232 KB.
La bajada que queda tras el 1.er mundo (~2,7 MB) es casi toda texturas del mundo que siguen cargadas en el menú
(12 → 21 texturas, +1,3 MB) y se estabiliza (-0,1 MB en la ronda 5).

### Pendiente / ideas
- En la consola real el menú tenía 80 texturas (10,7 MB) tras una sesión larga: soltar al volver al menú las
  texturas que solo usa el mundo daría varios MB más. No hecho: algunos renderers guardan el id numérico.
- Probar en la consola: crear mundo, salir, crear otro (y mirar `[memory]` en el log).

## Fallo 2: la música no sonaba

### Causa
- La música al azar solo contaba dentro de `PlayerControllerSP/MP::updateController`. En creativo el controlador
  es `PlayerControllerCreative`, que hereda de `PlayerController` (vacío) → **en creativo nunca sonaba nada**.
  (Por eso en el log de la consola solo salió 1 línea "music timer" en 15 min.)
- `newmusic/falorito.ogg` es **Opus** dentro de un .ogg; stb_vorbis no lo abre ("stream open failed (34)") y
  cuando salía (1 de 13) el temporizador se reiniciaba a 10-20 min.
- **También pasa en 1.6.4 y 1.5.2** (y 1.2.5): mismo `PlayerControllerCreative`, y falorito falla en sus logs.
  No tocados.

### Arreglo (como Java 1.7.10 MusicTicker)
- `Minecraft::runTick` llama `updateMusicTicker(tipo)` si el juego no está en pausa (también en el menú), con el
  tipo de `getAmbientMusicType`: menú 20-600, juego 12000-24000, creativo 1200-3600 (canciones creative + todas
  las de juego), Nether 1200-3600, End 6000-24000, jefe del End 0; primera a los 100 ticks; si cambia el tipo se
  para la canción (el tema de inicio para al entrar al mundo, como en Java).
- Canciones por evento desde `resources/music/<menu|creative|nether|end|boss>/` si existen; si no, ese tipo
  calla (menú, Nether y End callan hoy: no están en el pak ni en el jar).
- falorito se salta (mira el códec, no la extensión).

### Resultado en xemu
Mundo creativo: `random music ... started (type 2)` en cada ronda (hal1, calm3, hal1, calm2, calm1, hal1),
en el primer minuto. Menú: tema de inicio calm1 al arrancar.

### Opción: canciones que faltan de 1.7.10
`lce-tu19/Minecraft.Client/music/music/` tiene las mismas canciones de C418 que Java 1.7.10 (los hal/nuance/piano
son byte a byte del mismo tamaño que los nuestros): creative1-6, menu1-4, nether1-4, the_end_end,
the_end_dragon_alive (~45 MB). Bastaría copiarlas a `port1710-data/resources/music/{creative,menu,nether,end,boss}/`.
No lo hice (data dir compartido y la orden decía menú solo si estaban en el pak/jar).

## Builds
`bx1710-mem.ps1` (copia de bx1710 en wt-1710-mem, mismo data dir): xbox-release-exp y xbox-release.
No subido a la Xbox.

## 26-12 17:35 — RAM en consola, medida con el log de red (xbox-spike/netlog.txt)
- DENTRO del mundo no se ve fuga: quieto, la memoria libre queda clavada decenas de miles de frames (1.6.4 f29k-50k: 6.164 KB)
  y con el mismo número de chunks sube y baja sin tendencia. Baja al explorar por chunks, mallas y texturas de mobs (3,2 -> 4,8 MB).
- AL SALIR al menú, 1.6.4 (6f5cbcf7) no suelta: arranque 28,1 MB libres; tras el 1.er mundo 20,4; más tarde 17,0-17,5. Texturas 5,4 -> 8,9 MB.
- Portado a 1.6.4, 1.5.2 y 1.2.5 `releaseWorldOnlyTextures` (90087057). Sin portar: IntCache a medida y liberar un World a medio crear
  (238dbed4): toca la generación, primero comparar huellas de terreno en cada versión.
