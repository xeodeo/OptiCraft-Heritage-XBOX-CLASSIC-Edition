# 259 - El portal que congela (1.7.10) - EN PAUSA hasta la release

28-12, render-oldgen. Rama `port1710-portal`, carpeta `wt-1710-portal`, base `1c10137f`.
**Estado: código y prueba escritos. NADA compilado, medido, con commit ni subido.** No usar el candado hasta que avise team-lead.

## Lo que se sabe
Del `netlog.txt` (líneas `portal A->B`, paso `placeInPortal`; no todas las líneas están comprobadas como de la consola):
- Ida al Nether: 5,1 a 7,3 s. Vueltas largas: 27,2 y 30,1 s. Otras vueltas no pasan por ahí y tardan unos 3 s en total.
- En la ida hay además guardado (0,9 a 1,6 s) y `changeWorld` (0,7 a 6,0 s). Este arreglo no los toca.

En xemu (registros vis1-5 del 255, tiempos solo orientativos): ida 7,4 a 9,8 s, vuelta 105 a 114 s.

## Hipótesis, por lectura (falta medir)
- La búsqueda vieja NO genera 289 chunks en Xbox: más allá del radio de carga (5 chunks como mucho) `provideChunk` da el chunk vacío.
- Pero son 8,4 millones de `getBlockId`, y en los de fuera del radio cada uno recorre `loadedEntityList` (`ChunkProvider::canChunkExist` -> `World::isChunkRetainedByEntity`). Encaja con que la vuelta tarde más.
- Los guardados dentro del radio se cargan enteros. Los nunca generados se piden al generador por pasos.
- Tras `createPortal` se busca otra vez entero.

## Lo escrito
- `Teleporter.cpp`: cargados por secciones; después los guardados, del más cercano al más lejano, parando cuando ya no pueden ganar. Mismo desempate (x, z, y descendente) y mismo límite de y < 128. La segunda búsqueda, tras crear el portal, solo mira los cargados.
- `readSavedBlocks` en `IChunkLoader`, `IChunkProvider`, `ChunkProvider` y `AnvilChunkLoader`, con `SavedChunkBlocks.h`: lee los bytes del chunk en el búfer que ya existía, sin crear chunk ni entidades. Si el formato es raro, carga el chunk como hoy.
- El comentario WHY de `searchSavedChunks` da la hipótesis como causa: corregirlo si la medida dice otra cosa.

## Límites y dudas
- Un portal a más de unos 5 chunks no se encuentra hoy y se crea otro; Java busca a 128 bloques. Se deja igual (se pidió el mismo portal). Cambiarlo es otra decisión.
- La búsqueda vieja dejaba cargados los guardados del radio y pedidos los que faltaban. Ahora eso pasa después de llegar: mirar tirones al llegar y si cambia el orden de decoración (huellas).

## Para seguir
1. Preguntar a team-lead si se rebasa sobre la 1.7.10 de la release.
2. `sh scripts-claude/compilar/cadena-portal.sh 1 sel1 1100`: elección del portal, vieja contra nueva (ninguno, cargado, solo en disco, 6 a la misma distancia, 40 al azar con 8 posiciones), reparto del tiempo, `createPortal` y RAM. Buscar `DIFFERENT` en `259-datos/sel1.txt`.
3. `cadena-portal.sh 2 h1 1500` y repetir como `h2`: misma semilla con la vieja y con la nueva; comparar líneas `hash`. Vieja contra vieja da el ruido propio. Falta escribir el comparador.
4. Repetir las huellas con la build normal: `at1710-portal.ps1` acepta `-Preset` y `-Bd`, pero `cadena-portal.sh` aún no los pasa.
5. Quitar la prueba: `XboxAutotest259.cpp` y los añadidos `259` de `Minecraft.cpp`, `GuiMainMenu.cpp` y `Teleporter.cpp`. El estado limpio es `259-datos/limpio.patch` + `259-datos/SavedChunkBlocks.h` sobre `1c10137f`.
6. Exp y normal limpias (`bx1710-portal.ps1`), commit por fichero, push a `xbox` sin juntar. Después, portar a la 1.6.4 y mirar las demás.

`turno-portal.sh` espera a que el candado lleve 12 s libre, para no adelantar a otros.
