# 207 — INFORME: 1.6.4 fase 6, mundo (subagente de Claude, 16-12)

Árbol `wt-164`, rama `port164`. Commits **54fdeb9f** y **bef268ec**. Sin push. No se ha tocado wt-agy-164 ni zombis, arañas,
bruja (entidad), pociones ni HUD.

## Qué cambia en el terreno (para que la semilla dé lo mismo que Java 1.6.4)
Comparé clase a clase `src152` contra `src164` (ChunkProvider*, BiomeGen*, WorldGen*, MapGen*, Component*,
Structure*). Lo que cambia bloques o el orden del Random:

1. **Cofres (todas las estructuras y mazmorras)**: `WeightedRandomChestContent` se saltaba `nextInt(1)` cuando la
   cantidad era fija (sillas, discos, armaduras...). Java siempre tira. Por eso, después de cada cofre, el resto
   del chunk (más mazmorras, menas, árboles) salía distinto. Afectaba también a la 1.5.2.
2. **Lagos**: en 1.6.4 no hay lagos de agua en desierto ni colinas del desierto, y en esos biomas no se tira el
   `nextInt(4)`. En `populate` normal y en el incremental.
3. **Fortaleza del Nether**:
   - los pasillos laterales (`Corridor`, `Corridor2`) tiran `nextInt(3)` al crearse (cofre 1 de cada 3). Esa tirada
     es nueva en 1.6 y cambia la forma de todas las fortalezas;
   - cofre con la tabla de 1.6.4 (diamantes, oro, verrugas, silla, armaduras de caballo), tirada
     `2 + nextInt(4)` antes de llenarlo, como Java.
   - Fallo viejo arreglado: si una pieza no cabía, el port salía del bucle. Java sigue probando el siguiente tipo
     en el mismo sitio. Afectaba también a la 1.5.2.
4. **Fortaleza (stronghold)**: fallo viejo arreglado. En Java el peso «giro a la derecha» llama a un método que
   `RightTurn` no tiene, y acaba creando un **giro a la izquierda**. El port creaba giros a la derecha y la
   fortaleza salía distinta en todas las semillas. Afectaba también a la 1.5.2 (y seguramente a la 1.2.5).
5. **Aldea del desierto**: el pozo central es de **piedra** en 1.6.4 (la pieza inicial se crea con inicio nulo y
   no hereda «desierto»). El resto de la aldea sigue de arenisca.
6. Mazmorras, templos, minas, aldea (herrero) y pasillo de la fortaleza: el botín de 1.6.4 ya estaba (fase 3 y
   etiqueta de la 206). Comprobado que el orden y los pesos son los de Java.

Lo ya generado de un mundo 1.5.2 no cambia (solo se tocan chunks nuevos). En el borde entre lo viejo y lo nuevo
puede verse un corte en fortalezas: pasa igual en Java al pasar de 1.5 a 1.6.

## Spawns
- **Bruja**: sale dentro de la cabaña (primera pieza = cabaña), como `func_143030_a`. Ya no en cualquier templo
  que caiga en un pantano.
- **Fortaleza del Nether**: lista de la fortaleza dentro de una pieza (como antes) y también sobre ladrillo del
  Nether en cualquier punto de la caja entera de la fortaleza (`func_142038_b`). Java solo mira la primera
  fortaleza de su HashMap; aquí cuentan todas.
- **Ojo de ender**: Java 1.6.4 arregló la distancia (`dx²+dy²+dz²`); el port tenía la fórmula rota de 1.5.2.

## Guardado de estructuras (data/*.dat como Java)
Nuevos `MapGenStructureIO` y `MapGenStructureData`.
- Se guardan `Mineshaft.dat`, `Village.dat`, `Fortress.dat`, `Stronghold.dat` y `Temple.dat` en la carpeta
  `data` del mundo, con el formato exacto de Java: `{data:{Features:{"[x,z]":inicio}}}`, ids de pieza de Java
  (`MSCorridor`, `ViBH`, `TeSH`...) y todos los campos (`HPos`, `Chest`, `Witch`, `EntryDoor`, `Entrances`...).
- **Memoria acotada**: Java tiene en RAM todas las estructuras del mundo. Aquí no:
  - en RAM solo van las claves ya guardadas (8 bytes cada una) y las estructuras tocadas desde el último
    guardado, ya serializadas en bytes;
  - al guardar se fusiona con el fichero copiando byte a byte lo que ya había, sin crear árbol NBT;
  - el port sigue reconstruyendo las estructuras desde la semilla y soltando las lejanas (como antes). Al
    reconstruir una que estaba guardada, le pone encima el estado guardado (cofres puestos, altura del suelo de
    cada casa de la aldea, bruja, spawners). Si no cuadra pieza a pieza (p. ej. fortaleza de un mundo 1.5.2), se
    queda la reconstruida y lo apunta en el log.
  - Tope: fichero de más de 2 MB sin comprimir → no se lee ni se pisa (se avisa en el log `struct`).
- Cuándo se escribe: en el guardado completo (salir, menú) y en el autoguardado solo si hay más de 256 KB
  pendientes. Las estructuras propias del port (bastión, portal en ruinas) no se guardan: Java no las conoce.
- La 1.5.2 y la 1.2.5 ignoran estos ficheros, así que las partidas compartidas siguen abriendo.

## Cómo comprobé la paridad de la semilla (en el PC, herramientas de usar y tirar ya borradas)
- **Estructuras**: compilé en el PC (MSVC) los `.cpp` reales del port (piezas de fortaleza del Nether, mina y
  stronghold) y un programa Java con `mc164-named.jar` que hace lo mismo. Mismo Random, misma posición:
  - 900 inicios (300 de cada), 121 089 piezas: **idénticos** (tipo, caja, orientación, profundidad y el estado
    del Random al terminar).
  - Antes de los arreglos: fortalezas iguales 10 de 40, strongholds 0 de 40. Las minas ya cuadraban.
  - Java 1.6.4 lee el NBT que escribe el port con su `MapGenStructureIO` y, al volver a guardarlo, sale **igual
    byte a byte en contenido** (900 de 900).
- **Cofres**: `generateChestContents` real del port contra el de Java con la tabla de mazmorras: 2000 cofres
  **idénticos** (ranura, cantidad y Random al terminar). Con el código anterior solo coincidían 4 de 2000.
- Lagos, pozo de piedra y spawns: por lectura del código Java (no hice volcado de terreno completo; necesitaría
  un mundo Java entero en el PC).
- Aldeas y templos no los comparé en el PC (necesitan biomas del mundo).

## Compilación
Con `BUILD.lock` y `bx164.ps1`: `xbox-release-exp` **exit 0**, `xbox-release` **exit 0**, sin avisos de
compilador (solo los LNK4229 de siempre). No copiado a la consola (sin FTP).

## Probar en la consola (mundo NUEVO 1.6.4)
1. Desierto: sin lagos de agua (lava sí). Aldea del desierto: pozo central de piedra, casas de arenisca.
2. Mazmorras: cofres con silla, armaduras de caballo, etiqueta... Que no se cuelgue al generar.
3. Nether: fortaleza con cofres en algunos pasillos laterales. Blazes y esqueletos wither también en los puentes
   de ladrillo entre piezas.
4. Cabaña de bruja: aparece la bruja y vuelven a salir brujas dentro de la cabaña de noche.
5. Ojo de ender: lleva al stronghold más cercano. Dentro: giros, biblioteca y sala del portal normales.
6. Guardar y salir, volver a entrar: en la carpeta del mundo deben aparecer `data/Village.dat`, `Temple.dat`,
   `Mineshaft.dat`... (y `Fortress.dat` tras ir al Nether). Una aldea a medio generar debe seguir a la misma
   altura al volver. Log `struct`: «saved starts» al cargar, sin «cannot merge».
7. Abrir ese mundo en la 1.5.2: debe cargar igual (ignora los .dat).

## Paridad con otras consolas / versiones
Los arreglos 1 (cofres), 3 (bucle de la fortaleza del Nether) y 4 (giro del stronghold) son fallos que también
tiene la **1.5.2** (Xbox y PS2) y probablemente la **1.2.5**: allí cambian el terreno nuevo respecto a Java. Se
pueden portar tal cual (ficheros `WeightedRandomChestContent.cpp`, `ComponentNetherBridgePiece.cpp`,
`StructureStrongholdPieces.cpp`); no lo he hecho por estar fuera de wt-164.

## Pendiente
- `initCreature` de la bruja de la cabaña → `onSpawnWithEgg(null)` en 1.6.4: es de la fase 5 (agy).
- Volcado de terreno completo Java 1.6.4 contra el port (alturas/bloques por chunk), si se quiere ir más allá.

## Commits
- **54fdeb9f** «1.6.4 world gen: structures and chest loot match Java seeds» (cofres, fortaleza del Nether,
  stronghold, pozo del desierto).
- **bef268ec** «1.6.4 world: desert lakes, hut and fortress spawns, structure data files» (lagos, spawns,
  distancia del ojo de ender, data/*.dat).
