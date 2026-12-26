# 236 — Revisión build experimental vs normal (1.6.4, 1.5.2, 1.2.5)

Hecho por: claude-opus-5-5 (25-12-2026). Solo revisión: **no he cambiado código ni hecho commits**. No encontré
ningún fallo claro que hubiera que arreglar ya. Lo que veo como riesgo va abajo con fichero:línea (líneas de wt-164;
en wt-xbox-igualada y wt-opti30 el código es el mismo salvo lo que se indica).

## 1. Qué cambia de verdad entre la exp y la normal

- Los presets solo se diferencian en `XBOX_ASYNC_CHUNK_IO=ON` (+ la carpeta `bin/xbox-exp` y el nombre
  `OptiCraft_exp*.xbe`). Las cachés de CMake de las 6 carpetas de build tienen lo mismo: MC_LOG_LEVEL=1,
  netlog 192.168.0.18, el mismo XBOX_DATA_DIR, title id 0xFFFF4F43, 64 MB, sin autopilot. Las dos builds están
  bien configuradas en las tres versiones.
- Ese interruptor solo toca 12 ficheros, los mismos en las tres versiones:
  - `ChunkGenerationScheduler.cpp`: el hilo de chunks. Hace terreno base, cuevas y barrancos con su **propio**
    ChunkProviderGenerate y su propio WorldChunkManager.
  - `ChunkProvider.cpp`: pide trabajo al hilo, publica lo que vuelve y no descarga un chunk mientras un vecino
    está en cola.
  - `AnvilChunkLoader.cpp:317`: en la exp, el NBT del chunk se comprime en el hilo de IO en vez de en el principal.
  - `Minecraft.cpp:1153-1163`: cede 1 ms por frame si hay trabajo en cola.
  - `IntCache.cpp`: una ranura aparte para el hilo.
  - `PlatformBlockCollisionSweeper.cpp:77`: la colisión pide el chunk si falta.
  - `XboxTuning.h:21`: el hilo va con prioridad 1, es decir BELOW_NORMAL.
  - `PlatformAsyncTuning.h`: cola de 16 y 4 publicaciones por tick y por frame.
- **No cambia nada más.** Todo lo demás (render, texturas, entidades, red, menús, admin) es el mismo código
  en las dos builds.
- **La exp se porta igual que la normal en el Nether, el End, el mundo plano y el multijugador.** El hilo solo se
  crea si el generador es `ChunkProviderGenerate` (`ChunkProvider.cpp:120`), y en MP no hay ChunkProvider. Lo
  confirma el log: las partidas del Nether del 25-12 tienen `adopted=0`.

## 2. Arreglos y novedades recientes: ¿valen en las dos builds?

| Cambio | Dónde actúa | ¿Las dos? |
|---|---|---|
| Chunks tras teleport (b2812e10 / 93c34173 / 9677b244) | RenderGlobal (renderizado, rejilla, presión de malla) | Sí. En la exp los chunks llegan más tarde, pero `notifyChunkPublished` vuelve a marcar la columna |
| Cristal tintado, cofres de Navidad, texturas animadas en la textura swizzleada | Render | Sí |
| Barco moderno, lava 1.6.4, caballos y traductores, admin Wurst | Entidades, bloques, red | Sí (no tocan la carga de chunks) |
| Cielo de superplano en MP, fps con lluvia o inventario | Render y MP | Sí |
| Semillas (5f3acfe7, 54fdeb9f, bef268ec, 0ce8cd6c) | Estructuras y decoración, siempre en el hilo principal | Sí. En la exp, `finishAsyncChunkData` (`ChunkProviderGenerate.cpp:671`) hace estructuras, chunk y luz con el generador principal, igual que `provideChunk`. El terreno del hilo usa la misma semilla y el mismo tipo de mundo (`WorldChunkManager(World*)`, `WorldChunkManager.cpp:158`). La normal usa además el generador por pasos, que hace los mismos pasos (`advanceGenerationTask`, :742). `trimStructureStarts` no está en ese camino, pero en Xbox vale 0 y no hace nada |
| x87 round/lround/llround (5708783a / e7c37ddf / 587d14ba) | Matemáticas CRT | Sí, en las tres versiones |

No he encontrado ninguna función que esté conectada en un solo camino. La normal no hace nada que la exp se salte.

## 3. Por versión

**1.6.4 (wt-164, port164):** todo lo anterior. La guarda «una descarga con guardado por tick» y
`recreateStructures` al cargar desde disco están en las dos builds.

**1.5.2 (wt-xbox-igualada):** el ChunkProvider es igual que el de 1.6.4. La única diferencia es que en el Nether
clásico la decoración va por pasos (igual en las dos builds). El scheduler, la IntCache y el ajuste asíncrono
son idénticos.

**1.2.5 (wt-opti30):**
- Le falta la guarda «una sola descarga con guardado por tick» (`ChunkProvider.cpp:2327` en 1.6.4). Afecta a
  las dos builds: al andar, `chunkUnload` puede pegar tirones algo mayores que en 1.5.2/1.6.4.
- No tiene `recreateStructures` al cargar. Es correcto: Java 1.2.5 tampoco lo tiene.

**Paridad (no depende de la exp):** solo 1.2.5 define `PLATFORM_END_RESIDENT_CHUNK_RADIUS 6`
(`wt-opti30/src/xbox/XboxTuning.h:49`, commit 96297410: deja la isla del End cargada para que el dragón no dé
tirones de más de 100 ms). En 1.5.2 y 1.6.4 vale -1. Conviene portarlo y probarlo en el End.

## 4. Riesgos propios de la exp (ninguno roto hoy)

1. **Huecos en la cola tras un teleport o una reaparición lejana.** Lo que ya está en la cola del hilo no se
   vuelve a comprobar (`ChunkGenerationScheduler.cpp:286-310` coge siempre el más cercano). Si la cola estaba
   llena (16) al teletransportarse, el hilo gasta cada entrada vieja (~0,3-0,5 s en consola) antes de empezar la
   zona nueva. Lo mismo pasa si se vuela muy rápido: las entradas que quedan atrás ocupan hueco y bloquean la
   descarga de sus vecinos (`popN` llega a miles cada 5 s en xemu).
   - En la consola real el 24-12 la cola estaba casi siempre en `pending=0`. En xemu sí se llena (16 con miles
     de `qFull`) porque allí el hilo es unas 4 veces más lento.
   - Arreglo propuesto, sin aplicar: un `prune()` que quite de `pending` y de `worker` lo que
     `acceptAsyncGenerationCoordinate` ya rechazaría. Es el mismo criterio que ya usa `dispatch`, aplicado antes.
   - Solo merece la pena si en la consola se ven chunks tardíos tras teleport o vuelo en SP.
2. **Chunk nuevo encima de uno guardado (muy improbable).** Un resultado de generación se publica si el chunk no
   está en memoria (`ChunkProvider.cpp:500`), sin mirar si entretanto se guardó en disco. Lo evita la guarda que
   no descarga un chunk con un vecino en cola (`:2262-2280`). Si alguien quita esa guarda, se perderían cambios.
   Para blindarlo bastaría añadir `asyncSavedChunkProbe->isChunkSaved()` antes de publicar un `GeneratedData`.
3. **IntCache** (`IntCache.cpp:74-77`): `unbindGenerationThread()` borra la marca sin comprobar qué hilo la
   puso. Si algún día se crea un mundo con hilo antes de borrar otro que también lo tenga, el hilo nuevo usaría
   la ranura del principal y corrompería la memoria. Hoy no pasa: el Nether y el End no tienen hilo, así que los
   portales siempre borran un mundo sin hilo. Si se toca `usePortal`/`changeWorld`, comparar el id antes de
   borrar.
4. **Mundos McRegion antiguos:** si el hilo lee el chunk de disco (solo con `McRegionChunkLoader`), la
   publicación no llama a `recreateStructures` (`ChunkProvider.cpp:508-526`). Con Anvil (todos los mundos
   actuales) no pasa: el hilo solo genera y la carga de disco va por el camino normal.
5. **Memoria:** en la exp, cada guardado en cola guarda el árbol NBT entero (unos 100 KB) en vez de los bytes
   comprimidos. Está acotado: 1 descarga con guardado por tick, lotes de 4 en el guardado completo
   (`ChunkProvider.cpp:2044`) y no guarda con menos de 1,5 MB libres. No veo crecimiento sin límite. En la
   sesión del 24-12 la RAM baja de ~28 MB a ~4-7 MB con presión de malla `soft`/`hard` al final, que es lo
   normal en 1.6.4 con mucha malla.
6. **Sonda `xbox.holes` (solo builds con log, como las tuyas):** `RenderGlobal.cpp:2768` llama a
   `getChunkFromChunkCoords` para cada sección del radio cada 1-5 s, y eso puede pedir chunks (en la normal,
   leerlos de disco). Es lo mismo que pediría el renderizador, así que el efecto es pequeño. Mejor
   `getChunkIfExists`.
7. Menores: `workerState` se queda en `"generating"` aunque el hilo esté parado (nadie lo lee). `Minecraft.cpp:1160`
   duerme 1 ms por frame mientras hay cola (a propósito, para que corra el hilo BELOW_NORMAL).

## 5. Lo que dice el log de la consola (netlog.txt)

- **Sesiones de la consola real con la exp: 17-12 y 24-12.** Lo del 25-12 son casi todo pruebas de agentes en xemu
  (boat.test, genhash, 10.0.2.2), que también escribieron en el 9999.
- **24-12 (exp, SP, 1.6.4):**
  - Sin crash. 60 fps de mediana.
  - Hilo: `workerMs` de 0,1 a 2,5 s cada 5 s, 2-4 chunks/s publicados, `pending` casi siempre 0 → el hilo da
    abasto andando.
  - Coste por chunk en el hilo (tiempo de reloj): biomes 40-67 ms, noise 25-51, surface 11-22, caves 3-21.
  - 102 avisos `slow chunkUnload`, todos de `genPop` (decorar en el hilo principal, hasta ~100 ms). Es lo ya
    conocido e igual en la normal.
- **Crashes:**
  - 17-12 línea 864095: `c000001d` (instrucción ilegal) en un hilo secundario al conectar a 1.20.1. Encaja con
    las round/llround SSE2 de la UCRT, arregladas el mismo día (5708783a y sus ports).
  - 17-12 línea 874686: lectura inválida en el hilo principal con el inventario creativo en MP, antes de
    bc2b0b0b («drop packet ... use after free»).
  - 25-12 línea 1149299: lo provocó la prueba del barco en xemu, no el usuario.
  - **Ninguno es del hilo de chunks.** No aparece `Worker thread threw`.
- Los watchdog del 25-12 con `preload:light`/`frameBegin` son la precarga al entrar al Nether (`nether.gen` sync
  de 25-75 ms por chunk). El Nether no usa el hilo en ninguna build.
- 3 avisos `Skipping misindexed entity` (entidad en la lista de un chunk a 39 chunks de donde está). La guarda
  funciona y no se guarda mal, pero señala una entidad teletransportada que no se quitó de su chunk viejo.
  Afecta a las dos builds.
- `Failed reading NBT level.dat` en 5 mundos (New World1111, asw, Nowy Świat...): esos `level.dat` no
  descomprimen ni el `_old`. Son partidas rotas, no tienen que ver con la exp.
- La normal no sale en el log del 17-12 en adelante (lo esperado: el usuario no la prueba). Las últimas sesiones
  SP con la normal son del 3 al 14-12, sin crashes del hilo.

## 6. Sin prueba en xemu

No arranqué xemu: los XBE normales no crean mundo solos (no son autopilot), y montar un autopilot de la normal
era más de lo que pedía esta revisión. Las pruebas autopilot de la exp que hicieron otros agentes el 25-12
generaron mundo sin errores del hilo.

## 7. Qué probar en la consola

**Experimental (la que juegas):**
1. Mundo nuevo normal: andar 2-3 min en línea recta y volver por el mismo camino. Árboles y animales salen y no
   hay columnas vacías. Lo que construyas sigue ahí al volver.
2. `/tp` o waypoint a más de 500 bloques: cuánto tarda en salir el terreno alrededor (si pasa de ~5 s, avisar:
   sería el punto 4.1).
3. Volar rápido en creativo (o Fly del admin) 1 min: sin crash y sin agujeros que no se rellenen.
4. Morir lejos y reaparecer. Ir al Nether y volver por el portal (cambio de mundo con hilo).
5. Guardar y salir con muchos chunks cambiados: sin cuelgue en «Guardando chunks».

**Normal (hace mucho que no se prueba):**
1. Lo mismo que 1 y 2 de la exp: es aquí donde trabaja el generador por pasos (`PLATFORM_INCREMENTAL_CHUNK_GENERATION`),
   que en la exp casi no se usa.
2. Comparar a ojo con la exp que la misma semilla da el mismo terreno, aldeas y templos en el mismo sitio.
3. Tirones al andar (`slow chunkUnload` en el log): en la normal la generación va en el hilo principal, hasta
   4 ms por tick y 3 ms por frame.

**Solo 1.2.5:** andar con muchos chunks cambiados (la guarda de 1 guardado por tick no está). **1.5.2/1.6.4:**
pelea con el dragón (sin radio residente en el End).
