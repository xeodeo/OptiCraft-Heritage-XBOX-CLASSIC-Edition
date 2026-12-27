# 247 - 1.6.4 Xbox: memoria que no vuelve al salir de un mundo (IntCache y World a medias)

mem-1710, 26-12-2026. Worktree `wt-164-mem`, rama `port164-mem` (sale de port164 6b08e77f, que ya suelta las texturas del mundo). Subida a xbox; no juntada en port164 ni subida a la consola.

## Commits

- `9f55b714` autotest (solo XBOX_AUTOPILOT):
  - `D:\autocycle.txt`: crear mundo y salir, en bucle, con KB libres en el menú y dentro del mundo.
  - `D:\autogen.txt` + `D:\gentest.txt`: el gentest de la 1.7.10 portado y ampliado a las tres dimensiones. Genera y decora regiones de chunks de forma síncrona, en orden fijo, con huella de bloques+metadatos y luz+altura por chunk, más el spawn y la fortaleza (la misma llamada que un ojo de ender).
- `b5142f63` el arreglo, portado de 238dbed4 (1.7.10):
  - IntCache: arrays del tamaño pedido, reutilización del que mejor encaja, el reset libera lo que pase de 2 MB, y `releaseAll()` al volver al menú y en el camino de falta de memoria.
  - El constructor de World libera lo que ya creó si lanza una excepción.
  - El log de falta de memoria dice en qué paso de la carga falló.
  - IntCache.cpp/.h y WorldLoadTrace eran idénticos a los de la 1.7.10 antes del arreglo; World.cpp/.h tenían el mismo constructor y el mismo destructor.

## Revisión de las capas GenLayer (leyendo el código)

Revisé las 14 capas de la 1.6.4 (AddIsland, AddMushroomIsland, AddSnow, Biome, Hills, Island, River, RiverInit, RiverMix, Shore, Smooth, SwampRivers, Zoom, VoronoiZoom):
- Cada una escribe todas las celdas de width×height que devuelve y del padre lee solo dentro del área que le pidió.
- Zoom y VoronoiZoom escriben un subrectángulo de su array intermedio, con el paso de fila del tamaño pedido, y al copiar solo leen dentro de lo escrito.
- GenLayerIsland pone un 1 en (-x,-z) solo cuando cae dentro.
- Ninguna capa cuenta con que el array venga a cero, ni lee más de lo que pidió. Así que pasar de "array más grande, reutilizado y con restos" a "array justo" no cambia ningún valor.
- WorldChunkManager solo usa `.size()` para dimensionar su propio buffer.
- El Nether y el End no pasan por IntCache (WorldChunkManagerHell).
- En Xbox, PLATFORM_FAST_BIOME_SOURCE vale 0, así que siempre se usa GenLayer.

## MEDIDO

### Memoria (xemu 64 MB, autotest exp, mundo creativo nuevo en cada vuelta, 60 s dentro)

| | menú al arrancar | vuelta 1: dentro (30 s) / al salir / menú | vuelta 2 | vuelta 3 |
|---|---|---|---|---|
| antes (9f55b714) | 36124 | 23172 / 20632 / **32728** | 22568 / 19688 / **32716** | 22296 / 21756 / **32152** |
| después (b5142f63) | 36116 | 28052 / 22152 / **33416** | 26688 / 20248 / **33572** | 22200 / — / — (se acabó el tiempo) |

- En el menú, tras cada mundo, la mejora es de **+690 a +850 KB**, y sin arreglo seguía bajando (32716 → 32152).
- Dentro del mundo, a los 30 s, hay +4,9 MB y +4,1 MB en las vueltas 1-2 (los arrays de la búsqueda de spawn y fortaleza ya no se quedan). En la vuelta 3 sale igual; cuánto se ha cargado a los 30 s cambia de una vuelta a otra.
- Logs: scripts-claude/compilar/netlog-247-antes-ciclo.txt y netlog-247-despues-ciclo.txt.
- No se ha medido en la consola real (en la consola, la 1.6.4 bajaba de 28 a 17-20 MB, pero eso fue antes de liberar texturas).

### Qué sigue retenido en el menú después del arreglo (36116 → ~33500, unos 2,6 MB)

Sale de las líneas xbox.mem del propio log:
- **Texturas**: en el menú antes del primer mundo hay 11 (5377 KB); al volver, 18 (6187 KB). Son **7 texturas y ~810 KB** más, aunque 6b08e77f ya suelta las del mundo. No sé cuáles son: el inventario de texturas solo se escribe dentro del mundo.
- **Piscinas de vértices**: al volver queda 1 (de 512 KB), y al arrancar había 0.
- Listas: 22-28, que son unos 5 KB.
- El resto, **~1,3 MB**, es montón de CPU y no puedo repartirlo con este log.

### Huellas de terreno (gentest síncrono, mismas semillas)

Están en 247-datos/ (antes-huellas*.txt, despues-huellas*.txt) y las saca scripts-claude/compilar/huellas247.py.

Regiones por semilla: una de 8×8 centrada en la fortaleza, dos de 8×8 en el mundo normal, una de 6×6 en el Nether y una de 5×5 en el End. Por chunk se calcula una huella de bloque+metadatos y otra de luz cielo/bloque + mapa de alturas.

| semilla | mundo normal (192) | Nether (36) | End (25) | spawn | fortaleza |
|---|---|---|---|---|---|
| 20261008 | **192 iguales** | **36 iguales** | 23 iguales, 2 distintos (ver abajo) | igual (81,63,139) | igual (-24,64,840) |
| 12345 | **192 iguales** | solo después (antes se colgó) | solo después | igual (236,71,252) | igual (552,64,216) |

En total, **420 chunks del mundo normal y del Nether idénticos bit a bit**, más el spawn y la fortaleza de las dos semillas.

**End**: la misma build de antes con la misma semilla ya da chunks distintos de una vez a otra. Las ejecuciones 1 y 3 de antes difieren en 3 de los 25 chunks; las 1 y 2 salen iguales. Después difieren otros 2 (otros chunks). El End no pasa por IntCache (WorldChunkManagerHell). Lo atribuyo a esa variación que ya tenía, no al arreglo, pero **no lo he aislado**: no sé de dónde viene.

## Fallos que salieron (en las dos builds, con el gentest antiguo)

1. El gentest de las primeras pasadas se caía al soltar las regiones (c0000005 en setChunkBlockTileEntity / ~World, y c000001d en TileEntityChest::invalidate → checkForAdjacentChests). La causa estaba en mi código de prueba. Soltaba los chunks de uno en uno con findingSpawnPoint encendido, y al invalidar un cofre se miraba al vecino: o ya estaba liberado o se volvía a generar en mitad de la descarga. Arreglado en 641c3dfe: primero se sacan todos del mapa y después se liberan con findingSpawnPoint apagado. Las huellas se toman antes de soltar nada y cada región va por su cuenta, así que las de antes siguen sirviendo para comparar.
2. **Supuesto, sin probar**: la partida normal podría tener algo parecido. Un TileEntityChest guarda punteros a los cofres de al lado (adjacentChest*). Si un cofre doble cruza un borde de chunk y un chunk se descarga antes que el otro, el que queda se quedaría apuntando a memoria liberada. Merece la pena mirarlo aparte.

## SUPUESTO / NO MEDIDO

- No compilé las presets de release (exp y normal) de la 1.6.4. Solo la autotest, que es la preset exp con XBOX_AUTOPILOT; la normal tiene otros flags y está sin comprobar.
- La consola real.
- El reparto de los ~1,3 MB de CPU que siguen retenidos.
- Cuáles son las 7 texturas.
- Por qué el End varía de una ejecución a otra.

## 1.7.10: los 70-80 KB que el menú pierde por vuelta de servidor (buzon 244, solo leyendo código y logs)

- Las texturas, las listas y las piscinas no cambian entre vueltas (textures=18 (7179 KB), lists=4, vbPools=1 en las vueltas 2-4 de netlog-244-final2), así que **es montón de CPU**.
- Los hilos de cada conexión (lectura, escritura, conexión) son std::thread en Xbox y join cierra el handle, así que no se queda ni la pila ni el objeto del hilo.
- No he encontrado ningún contenedor estático que crezca con cada sesión en NetClientHandler, WorldClient ni NetworkManager (s_mpHorseChest guarda uno solo).
- **Supuesto**: fragmentación del montón de la CRT de Xbox, que no devuelve páginas después de un pico. En el ciclo de un jugador de la 1.7.10 también se perdían 100-300 KB por vuelta, cada vez menos. Sin medir: haría falta un volcado de HeapWalk o un contador de new/delete por vuelta.

## Para 1.5.2 y 1.2.5 (sin tocarlas)

- IntCache.cpp/.h de `xbox-igualada-0612` (1.5.2, wt-xbox-igualada) y de `opti30-erluza` (1.2.5, wt-opti30) son **idénticos** (mismo blob ea267a3c / bfd19f6f) a los de la 1.6.4 y la 1.7.10 de antes del arreglo: esa parte se pasa tal cual.
- Falta en cada una:
  - mirar sus 16 GenLayer, igual que aquí: que escriban todo y no lean de más;
  - poner el try/catch en el constructor de World con releaseOwnedResources, si su constructor y su destructor son como los de aquí;
  - poner `IntCache::releaseAll()` al volver al menú y en freeMemoryForCrash;
  - portar los ganchos de autotest (9f55b714 + 641c3dfe) para sacar huellas antes y después, con el mismo criterio de 0 chunks distintos y mirando el End aparte.


## Caída de la biblioteca de la fortaleza (semilla -4172144997902289642), solo leyendo código

**No está arreglada.** Solo pasó en la build de antes (9f55b714), con el gentest antiguo, en `scripts-claude/compilar/netlog-247-antes-huellas2.txt` línea 2332.

### Pila completa
- Datos del fallo:
  - c0000005, lectura de 0x00000018;
  - eip 003d4211, que en el .map es 007c4211;
  - esi=00000014, edi=00000000, ebp=0.
- Frames, del más interno al más externo:
  1. `StructureComponent::placeBlockAtCurrentPosition+0x51`. Esta dirección **no es una llamada de verdad**: es adonde saltó una vtable con basura (ver abajo).
  2. `Chunk::setChunkBlockTileEntity+0xf1`. Es 004fa201, la vuelta de `call [eax+18h]`, o sea `oldTileEntity->invalidate()` (Chunk.cpp:1347).
  3. `World::setBlockTileEntity+0xe8`
  4. `BlockContainer::onBlockAdded`
  5. `BlockChest::onBlockAdded`
  6. `Chunk::setBlockIDWithMetadata`
  7. `World::setBlockAndMetadata`
  8. `StructureComponent::generateStructureChestContents+0xbf`
  9. `ComponentStrongholdLibrary::addComponentParts+0x832`
  10. `StructureStart::generateStructure`
  11. `MapGenStructure::generateStructuresInChunk`
  12. `ChunkProviderGenerate::populate`
  13. `ChunkProvider::populate`
  14. Los de debajo no los resolví; se espera la cadena del gentest (prepareChunk en autotestGenRegions).

### Quién da el puntero malo
- **No es un puntero nulo, es un TileEntity ya borrado (colgante).**
- `setChunkBlockTileEntity` encuentra en `chunkTileEntityMap` un TE viejo en esa posición:
  - llama a `closeContainersUsing` y a `detachTileEntityForChunkUnload`, que solo comparan el puntero y no lo usan;
  - después llama a `oldTileEntity->invalidate()` por la vtable, y la vtable es basura;
  - el salto cae en mitad de otra función, y ahí lee 0x18.
- La pila deja claro que el fallo está en la llamada virtual sobre el TE viejo (mi deducción: el desensamblado lo dice). Lo que hay dentro de esa memoria no está comprobado.

### De dónde sale el TE colgante (deducido, no comprobado)
- El mundo donde cayó era la **segunda semilla** de la tanda, en la primera región: en ese mundo aún no se había soltado ningún chunk.
- El mundo de antes, la primera semilla con sus 3 dimensiones, sí soltó chunks con el gentest antiguo, que tenía este orden:
  - `unloadChunk` (y con él `onChunkUnload`) **con el chunk todavía en chunkMap** y con findingSpawnPoint encendido;
  - después, el chunk se quitaba del mapa.
- Lo que pasa con ese orden:
  1. `onChunkUnload` de un cofre llama a `invalidate`, que llama a `checkForAdjacentChests`, que llama a `getBlockTileEntity` del vecino.
  2. Si el vecino es un chunk ya descargado pero aún en el mapa, su mapa de TE está vacío, y `Chunk::getChunkBlockTileEntity` **fabrica un TE nuevo**.
  3. `World::setBlockTileEntity` mete ese TE en `loadedTileEntityList`, y el chunk se borra justo después. Ese TE queda colgando o se borra dos veces, y el heap se corrompe.
- Eso explica las otras dos caídas de la build vieja:
  - la vtable basura en `~World+0x2fb`;
  - c000001d en `TileEntityChest::func_94044_a ← checkForAdjacentChests ← invalidate ← onChunkUnload ← autotestGenRegions`.
- La de la biblioteca sería la misma corrupción, que salió más tarde en otro sitio.
- Lo que sí consta:
  - con 641c3dfe, que primero quita del mapa y luego descarga con findingSpawnPoint apagado, no ha vuelto a caer nada en 420 chunks y 2 semillas;
  - **esta semilla no se ha vuelto a probar con 641c3dfe**. Hace falta una tanda con `-Seeds "-4172144997902289642"` para cerrarlo.

### ¿Puede pasar en partida normal?
- **Por el camino del test, no.**
  - La descarga normal (`unload100OldestChunks`) quita el chunk de `chunkMap` **antes** de `unloadChunk`, así que `invalidate` no puede volver a entrar en el chunk que se descarga.
  - `unloadChunk` además anula `lastChunk` antes del `delete`.
- **Hay un hueco que sí podría dejar un TE colgante en el mapa** (no visto en ninguna partida):
  - `World::removeBlockTileEntity` (World.cpp:5430) siempre hace `delete tileEntity`;
  - pero `Chunk::removeChunkBlockTileEntity` vuelve sin quitarlo del mapa si `!isChunkLoaded` (Chunk.cpp:1375);
  - si se rompe un contenedor en un chunk con `isChunkLoaded == false`, el mapa se queda con el puntero borrado. Al poner otro contenedor en esa posición, se repite esta misma caída.
  - En partida normal todo chunk publicado pasa por `onChunkLoad` (ChunkProvider.cpp:575) antes de recibir bloques, y la descarga lo saca del mapa antes. Por eso no veo cómo llegar ahí sin el test, pero no lo descarto: por ejemplo, un chunk tocado durante su propia descarga.
- El arreglo natural (sin hacer) es que `removeBlockTileEntity` quite la entrada del mapa también cuando el chunk no está cargado, o que no borre si el chunk no la soltó.

### 1.7.10
- Mismo código, byte a byte (md5 de la función entera) en:
  - `Chunk::setChunkBlockTileEntity`
  - `Chunk::removeChunkBlockTileEntity`
  - `Chunk::onChunkUnload`
  - `World::removeBlockTileEntity`
- El hueco de `!isChunkLoaded` existe igual.
- El gentest de 1.7.10 (`ChunkProvider::autotestGenRegions`, wt-1710) **tiene el mismo orden malo**: `unloadChunk` antes de `chunkMap.erase`. Hay que pasarle la corrección de 641c3dfe antes de fiarse de más tandas largas. Las huellas ya sacadas (n3, merge) acabaron sin caída, así que valen.

### Confirmado (27-12, buzon 250)
- **Con 641c3dfe no cae** (`scripts-claude/compilar/netlog-250-semilla-despues.txt`). La tanda es la misma de cuando cayó:
  - semilla 20261008 delante y luego -4172144997902289642;
  - regiones `0 S S 8|0 20 -30 8|0 -40 10 8|-1 30 30 6|1 -8 -3 5`;
  - pasa la región de la biblioteca (-23 35) y las tres dimensiones de las dos semillas.
- **Con 9f55b714 sí cae** (`netlog-250-semilla-9f55.txt`), en la misma región (-23 35, la primera de la segunda semilla), justo al soltarla.
  - Pila: `TileEntityChest::func_94044_a+0x10 ← checkForAdjacentChests+0x8c ← TileEntityChest::invalidate+0xf ← Chunk::onChunkUnload+0xe0 ← ChunkProvider::autotestGenRegions+0x4db ← World::autotestGenRegions ← Minecraft::runTick`.
  - Es el soltado de uno en uno del gentest viejo.
  - La caída original de la biblioteca (en el populate) era la misma corrupción, que salió en otro sitio.
- **Causa: el arnés, confirmada.** Pasado también al gentest de la 1.7.10: port1710-mem aad91c8b, sin compilar aún.

### Java 1.6.4 frente a aquí: `removeChunkBlockTileEntity` con `!isChunkLoaded`
- Java hace lo mismo (Chunk.java:580): si `!isChunkLoaded` no quita nada del mapa, y World.removeBlockTileEntity (World.java:1778) tampoco libera nada.
- En Java el TE se queda en el mapa como objeto vivo: invalidado no, pero el recolector no lo borra mientras el mapa lo apunte. El siguiente `setChunkBlockTileEntity` en esa posición llama a `invalidate()` sobre un objeto válido.
- Aquí `World::removeBlockTileEntity` hace `delete` siempre. Si el chunk no soltó la entrada, el mapa queda con un puntero colgante.
- **Propuesta (sin aplicar):** en la rama que no está en `updatingTileEntities`, que `World::removeBlockTileEntity` llame a un `Chunk::detachTileEntityEntry(x, y, z, te)` antes del `delete`. Ese método quitaría la entrada del mapa y de `chunkTileEntityOrder` si apunta a ese TE, **sin mirar `isChunkLoaded`**.
  - El `invalidate()` puede seguir solo cuando el chunk está cargado, como Java.
  - Así ningún camino que borre un TE puede dejarlo apuntado desde el mapa.
  - En partida normal no cambia nada: con el chunk cargado ya se quitaba.
