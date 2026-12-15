# 183 — ENCARGO agy: el Nether se queda sin memoria y deja de cargar chunks (Xbox 1.5.2)

## Para qué
El usuario jugó 25 min en el Nether (consola real, build 4a5f13d4) y de repente "mucho lag": el jugador queda flotando
(`xbox.player pos=1041.979 74.531 -688.419 motionY=0.0008 onGround=0` repetido) y la memoria libre no sube.

## Lo medido (log UDP, sesión BUILD 1.5.2 11-12 17:02)
- Memoria libre (`xbox.fpu ... freeKB=`): 18,7 MB al entrar -> 13 -> 9,5 -> 6,7 -> **2,3 MB** y se queda ahí 20+ min.
- `xbox.mem lists=`: 890 listas (2,9 MB) al principio -> **1008 listas (9,3 MB)**; `vbPools` 7 -> **23** (nunca baja).
  Texturas estables ~5,5 MB.
- `low memory relief: free=2332KB -> 2332KB` cada segundo: no libera nada (solo partículas, caché de texturas y pools).
- Con menos de 3 MB, `ChunkProvider.cpp:~715` (`freeKb < 3072 -> return blankChunk`) deja de generar: por eso el
  jugador queda "en el aire" sin suelo y todo va a tirones.
- Conclusión: la geometría del Nether (todo netherrack, muchas caras) llena la memoria con listas de render, y no hay
  nada que las recorte cuando falta memoria.

## IMPORTANTE: la PS2 YA LO TIENE — pórtalo, no inventes
El usuario lo recuerda bien: en PS2 existe un presupuesto de memoria para las mallas que suelta las de los chunks del
borde cuando falta memoria. Está en:
- `src/ps2/tuning/Ps2MeshMemoryPolicy.h` (niveles None/Soft/Hard por bytes de malla y KB libres; cuántas soltar por
  frame; solo fuera del frustum y más allá de un radio que se conserva).
- `src/ps2/minecraft/RenderGlobalPs2.cpp` ~líneas 60-150 (elige víctima, `releasePs2PublishedMeshForBudget()`, log
  `[PS2] mesh trim pressure=...`), y las constantes `PS2_MESH_RAM_*` / `PS2_MESH_TRIM_*` en `Ps2MeshTuning.h`.
Haz lo mismo para Xbox (política propia en `src/xbox/...`, constantes propias medidas para 64 MB), usando los bytes
de listas/vertex buffers de Xbox (los que cuenta `xbox.mem` en `Display_xbox.cpp`). Lo que no se ve y está lejos se
suelta; se reconstruye solo cuando vuelva a verse y haya memoria.

## Qué hacer (en tu worktree)
Árbol: `wt-agy-escudo`. Crea la rama `agy-memoria-nether` desde `xbox-igualada` (HEAD ea57d7b8 en
`wt-xbox-igualada`; `git fetch` no hace falta, es el mismo repo: `git checkout -b agy-memoria-nether ea57d7b8`).
NO toques `wt-xbox-igualada` ni otras ramas.

1. **Respuesta a presión de memoria en el render (Xbox):** cuando la memoria libre baje de ~5 MB, liberar las listas
   (display lists / vertex buffers) de las secciones más LEJANAS del jugador, más allá de un radio reducido, y no volver a
   construirlas hasta que haya >8 MB (histéresis). Que el radio vuelva solo al recuperar memoria. Sin tocar la distancia
   de visión guardada en opciones. Mira cómo se crean y destruyen las listas en `src/xbox/lwjgl/Display_xbox.cpp`
   (contador de `xbox.mem`) y en el WorldRenderer / RenderGlobal de Xbox.
2. **vbPools que solo crecen (7 -> 23):** averigua si los pools de vértices se devuelven al sistema cuando se vacían. Si
   no, que un pool vacío se libere (o se reutilice) para que la memoria vuelva de verdad.
3. **Log** (solo `MC_LOG_LEVEL > 0`): una línea cuando entra/sale la presión: radio usado, listas liberadas, KB
   recuperados, freeKB antes/después.
4. Comentarios WHY en el código (en este repo se comentan los porqués). Guardas `#if PLATFORM_XBOX` (con valor, no
   `#ifdef`). Nada de `/fp:fast`.

## Aceptación
- Compila `xbox-release` y `xbox-release-exp` (candado `buzon-xbox/BUILD.lock`; mira `REGLA-BUILD-LOCK.md`).
- En xemu (o explicado con números si no puedes reproducir): en el Nether, con memoria baja forzada o real, la memoria
  libre vuelve a >3 MB en pocos segundos y la generación sigue.
- No cambia nada cuando sobra memoria (mismo render, mismas fps en el mundo normal).
- Informe en `buzon-xbox/183-INFORME.md`: qué cambiaste, archivo:línea, números medidos.

## Trampas conocidas
- Una compilación a la vez (BUILD.lock). Ninja: la página de códigos de la consola debe coincidir con `rules.ninja`
  del árbol (ver memoria ninja-deps-codepage); si los .obj no recompilan, `--clean-first`.
- No liberes listas de secciones que se están dibujando este frame; hazlo al principio del frame o en el tick.
- La PS2 tiene su propio render: NO la toques (se portará después).

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca de pregunta de siempre (PREGUNTA y AGY unidas por un guion, y dos puntos)
y espera en el prompt.

## Al acabar
Commit en `agy-memoria-nether` y escribe en la terminal: `MEMORIA NETHER LISTA <commit>`.

## REVISIÓN DE CLAUDE (11-12)
Diff leído entero. ACEPTADO: política con histéresis, poda solo bajo presión, scheduler no reconstruye lo podado,
reap por pool (antes una fence ajena bloqueaba liberar), evacuación de pools altos protegida por fences, borrar lista
en setDontDraw es seguro (los ids son claves de s_lists). Cherry-pick e52e2233 en xbox-igualada. Falta medir en consola.
