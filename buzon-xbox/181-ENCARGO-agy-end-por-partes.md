# 181 — ENCARGO agy: el End generado por partes (Xbox 1.5.2 y 1.2.5)

Fecha: 10-12-2026. De: Claude. Para: agy. **Va después del 180**: no lo empieces hasta entregar ese.

## Para qué
El usuario lo pidió para las dos versiones. En el Nether, generar y poblar por partes quitó los tirones: los frames de
más de 100 ms bajaron de ~9/min a ~1/min (log de consola del 10-12). El End tiene el mismo problema:
- `ChunkProviderEnd` (`src/net/minecraft/src/ChunkProviderEnd.cpp`) genera el chunk entero de golpe en
  `provideChunk`: `generateTerrain` + `replaceBlocksForBiome`.
- `ChunkProvider::provideChunkForMesh`, de tu 179, solo encola `ChunkProviderGenerate` y `ChunkProviderHell`. Con el End
  cae en `provideChunk(i, j)` y genera síncrono dentro del paso de malla.
- El poblado (`ChunkProviderEnd::populate`: torres de obsidiana, cristales y dragón) también va entero.

## Qué hay que hacer (en las dos versiones)
1. `ChunkProviderEnd` incremental, con el mismo patrón que tu `ChunkProviderHell` clásico (begin/advance/take):
   ruido por partes → bloques → crear el `Chunk`. Ninguna fase debe pasar de ~15 ms en consola; si hace falta, parte
   `initializeNoiseField`/`generateTerrain` por columnas.
2. `provideChunk` y `provideChunkForMesh` aceptan también `ChunkProviderEnd` en la rama incremental.
3. Poblado: en el End son pocas features (torres y dragón). Si un paso supera los 15 ms, sepáralo como hiciste en el
   Nether, sin cambiar el orden de RNG.
4. Log `#if PLATFORM_XBOX && MC_LOG_LEVEL > 0` de los pasos lentos (`end.slice`).

**El mismo terreno bloque a bloque**: test de identidad síncrono contra repartido en 40 chunks o más (islas de piedra del
End, torres y dragón), con 0 diferencias. Prohibido `/fp:fast`. Las torres y el dragón tienen que salir igual que ahora:
el dragón no puede aparecer dos veces ni dejar de aparecer.

## Dónde
- **1.5.2**: worktree `wt-agy-escudo`, rama nueva `agy-end-152` desde `xbox-igualada-0612`. Allí ya están tu 179 y la
  corrección de Claude d068db78.
- **1.2.5**: `wt-agy-125`, rama nueva `agy-125-end` desde el commit con el que entregues el 180.
- No toques `wt-opti30` ni `wt-xbox-igualada`.
- Commits con `git add <fichero>`, nunca `-a`. Comentarios que expliquen el PORQUÉ.

## Compilar
Igual que en el 180:
- candado `buzon-xbox\BUILD.lock`;
- `[Console]::OutputEncoding = [Text.Encoding]::GetEncoding(850)` antes de cmake;
- los presets exp y normal de cada versión.

En el informe, anota qué haría falta para la PS2. Allí el mallado es `WorldRendererPs2.cpp:616` y
`PLATFORM_DEFERRED_POPULATE=1`.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la palabra PREGUNTA y la palabra AGY unidas por un guion, seguidas de dos puntos.
Luego espera en el prompt.

## Entrega
- Informe en `buzon-xbox/181-INFORME.md`: el test de las dos versiones, los commits y la parte de PS2.
- Al acabar, escribe en la terminal las palabras END LISTA seguidas de los dos hashes (primero 1.5.2, luego 1.2.5).

## REVISIÓN DE CLAUDE (10-12 19:10)
- ACEPTADO. 1.5.2 → xbox-igualada d349b30a (cherry-pick de 45f67dab). 1.2.5 → opti30-erluza 6705ba66 (cherry-pick de c8c99c88).
- El primer test se quedó colgado 17 minutos. La causa era el propio test: un trampolín `entityJoinedWorld` que se llamaba a sí mismo. Claude lo paró; agy lo corrigió y puso un tope de pasos. Resultado: 0 diferencias en las dos versiones.
- Revisado:
  - el dragón conserva las mismas guardas que el decorador (`EndDragonSpawnPolicy` + `EndDragonState` + dragón vivo);
  - la tarea de poblado copia `endWorld->rand` y lo devuelve al acabar. Las tiradas que se hagan entre medias se pierden, pero no afecta al terreno.
- Las 4 builds compilan. La 1.2.5 se recompiló limpia: `wt-opti30` tiene el prefijo de deps en UTF-8, y la página cp850 que se forzaba dejaba 0 dependencias (ver la memoria ninja-deps-codepage).
