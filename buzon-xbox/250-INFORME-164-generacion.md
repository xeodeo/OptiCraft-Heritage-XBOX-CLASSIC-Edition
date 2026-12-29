# 250 - Generación rápida de la 1.7.10 pasada a la 1.6.4 (mem-1710, 26/27-12)

La rama `port164-mem` (worktree `wt-164-mem`) sale de port164 y ya tiene juntado 838eeb35, el arreglo del chat. Hay push a `xbox`, salvo lo que se diga abajo.

**No se ha probado en la consola real ni se ha subido a ella.** Tampoco se ha juntado en port164.

## Commits (uno por cambio)

| Commit | Qué |
|---|---|
| 99ee3848 | Autotest: ms por fase en el gentest. Generar: terreno, cuevas, estructuras, construir, luz. Populate: estructuras, lagos, mazmorras, decorar, animales, nieve. Decorar: menas, arena, árboles, plantas, manantiales. También biomas por región y populates con pueblo. |
| ea4029cb | Autotest: huella del terreno del End antes de poblar, intentos de pinchos del End y memoria tras cada región. |
| eab63e1d | Autotest: región `V V n` alrededor del pueblo más cercano al spawn. |
| 89497a29 | Random: `skipNext`/`skipNextInt5` (avanzar sin calcular); `nextFloat`/`nextDouble` multiplicando por 2^-24 y 2^-53, que da el mismo valor que dividir. |
| 0febe67e | Populate: los 4 chunks que decora responden sus propias búsquedas, y los árboles recuerdan la prueba de "3x3 chunks cargados" (de 806998bf). |
| 25e0ba52 | Menas: se salta la veta entera por encima de la sección más alta y se hace una división por paso en vez de ~18 (de 806998bf). |
| b928aa7a | Densidad del terreno: el ruido solo se calcula donde puede decidir un bloque (de la idea de ea8fab35/Terrain1710, adaptada a la 1.6.4). |
| 01fc2c41 | Superficie: los `nextInt(5)` de la roca madre por encima de y=4 se hacen juntos, sin dividir. |
| 8035dac1 | Juntado port164 (838eeb35). |

El hash repartido de los ticks pendientes (punto 4 de 242) ya estaba en la 1.6.4.

### Qué NO se trajo
- **El redondeo de MathHelper::sin/cos:** espera la decisión del usuario.
- **Lo propio de la 1.7.10:** biomas nuevos, su cadena GenLayer, la caché de baldosas de biomas y los multiplicados de 32 bits del LCG de sus capas.
- **La caja por túnel de las cuevas y la división por fila de los barrancos** (ea8fab35/51714bf8): en la 1.7.10 viven en Terrain1710 y aquí habría que reescribir MapGenCaves. Allí bajaron solo un 10 % (3,5 a 3,2 ms). Queda para después.
- **"Decorar los chunks del hilo de fondo uno por cuadro"** (53f2d9e1, build exp): cambia cuándo se decora, no cuánto cuesta. No es de este encargo.

## Comprobación de que no cambia ni un bloque (MEDIDO, xemu 64 MB)

Se compara una build vieja (eab63e1d, solo ganchos de prueba) con una nueva (01fc2c41, el árbol compilado era idéntico): mismas semillas, mismas regiones, mismo orden. Cada chunk lleva dos huellas: bloque+metadato, y luz cielo/bloque+alturas.

| Semilla | Regiones del mundo normal | Normal | Nether | End: terreno sin poblar | End poblado |
|---|---|---|---|---|---|
| 20261008 | fortaleza, pueblo (-139,213), -13 9, 20 -30, -40 10, 100 100 | 320 / 0 distintos | 36 / 0 | 50 / 0 | 1 de 25 distinto (pinchos) |
| 12345 | fortaleza, pueblo (549,869), 20 -30, -40 10, 100 100 | 320 / 0 | 36 / 0 | 50 / 0 | 3 de 25 distintos (pinchos) |
| -4172144997902289642 | fortaleza (biblioteca), pueblo (-1451,1269), 20 -30, -40 10, 100 100 | 320 / 0 | 36 / 0 | 50 / 0 | 3 de 25 distintos (pinchos) |

- Además, el terreno antes de cuevas y estructuras (genhash): 366, 355 y 371 chunks, todos iguales.
- **Total: 960 chunks del mundo normal y 108 del Nether, 0 distintos.**
- Spawn, fortaleza y pueblo salen iguales en las dos builds.
- Biomas recorridos: llanura (1), desierto (2), extremas (3), bosque (4), **pantano (6)**, río (7), playa (16), colinas del bosque (18), colinas de la taiga (20), **jungla (21) y colinas de la jungla (22)**, y océano (0).
- **Pueblos:** se poblaron 59 chunks con pueblo, en tres pueblos.
- Logs en `scripts-claude/compilar/netlog-250-{antes,despues}-{20261008,12345,m417}.txt`. Comparador: `python cmp250.py antes despues` (copia en `250-datos/`).

### El End: por qué varía solo con la misma build
- **No es un fallo nuestro: es como Java 1.6.4.**
  - El terreno del End sale de la semilla y da igual en todas las pasadas: 100 de 100 chunks sin poblar idénticos.
  - Lo que cambia es el populate: `ChunkProviderEnd::populate` pasa `endWorld->rand`, el Random compartido del World, a `BiomeEndDecorator`. Java hace lo mismo (`biome.decorate(this.endWorld, this.endWorld.rand, ...)`).
- Ese Random lo gastan también los ticks, las entidades y la búsqueda de estructuras. Por eso los pinchos de obsidiana (`end spike try x y z`) salen en sitios distintos cada vez: 8 intentos frente a 6, y 5 frente a 6.
- Los chunks del End distintos son exactamente los que tienen pinchos distintos.
- Para probar terreno, el End solo vale con la huella sin poblar (`genhash end`).

## Tiempos (MEDIDO en xemu, con reservas)

Media de las 5 regiones del mundo normal de cada semilla, en el hilo principal y sin otro hilo de por medio (gentest). xemu no es la consola: vale la proporción.

| ms | 20261008 antes | después | 12345 antes | después |
|---|---|---|---|---|
| Terreno (biomas + densidad + superficie) | 15,82 | 9,47 | 16,67 | 10,25 |
| Cuevas y barrancos | 4,10 | 4,23 | 4,46 | 4,69 |
| Estructuras + construir + luz | 3,79 | 3,84 | 6,30 | 6,36 |
| **Generar un chunk** | **23,7** | **17,5 (-26 %)** | **27,4** | **21,3 (-22 %)** |
| Menas | 16,54 | 12,67 | 17,67 | 14,83 |
| Árboles | 3,73 | 2,66 | 3,48 | 2,79 |
| **Decorar (hilo principal)** | **24,5** | **18,9 (-23 %)** | **24,3** | **20,5 (-16 %)** |
| Estructuras del populate | 9,1 | 8,5 | 27,0 | 27,3 |
| **Populate entero** | **34,9** | **28,3 (-19 %)** | **52,9** | **48,9 (-8 %)** |

- Semilla -4172144997902289642: generar 22,5 → 15,9 ms (-29 %), decorar 18,5 → 14,2 (-23 %), populate 32,2 → 27,5 (-15 %).

- El reparto fino del terreno sale del contador `xbox.gen`. Está mezclado con el hilo de fondo del spawn, así que solo sirve como orientación: ruido de densidad de ~9 a ~3 ms y superficie de 1,5 a 0,8 ms.
- Ganan menos que en la 1.7.10 (-48 % al generar) por tres razones:
  - las capas de biomas de la 1.6.4 pesan más (~5-6 ms y sin tocar);
  - la 1.6.4 no tenía la cadena de biomas de 20x;
  - las cuevas siguen igual.
- **Las estructuras del populate** (pueblo, minas, fortaleza) son lo que más pesa en la semilla 12345 y no se tocaron. Es lo siguiente que miraría.

## SUPUESTO / SIN PROBAR
- En la consola real los ms serán otros. Que las divisiones ahorradas ayuden más en el Pentium III es una suposición.
- Las builds release exp/normal no están compiladas por mí (solo la de prueba). El populate rápido no está jugado a mano.
- PS2 y la ruta float no cambian: la densidad nueva solo existe con ruido double (`!PLATFORM_FLOAT_TERRAIN_NOISE`).

## Arnés: memoria que no vuelve dentro de un mundo (MEDIDO, sin investigar)
- Cada región de 8x8 lejana deja ~4-5 MB menos libres aunque sus chunks se suelten (el número de chunks cargados se queda en 35).
- Con 8 regiones se acabó la memoria (`netlog-250-antes.txt`); con 5, de 36 a 9 MB.
- Al cambiar de dimensión vuelve todo.
- Sospecho de la caché de biomas (WorldChunkManager) o de los inicios de estructuras, porque el gentest no hace ticks. No está comprobado. **En partida normal podría pasar algo parecido al viajar lejos sin parar**: vale la pena medirlo con autopilot andando.

## Cofre doble (adjacentChest) al descargar el chunk vecino, solo leyendo código
- **Java no limpia el puntero.** `TileEntityChest.invalidate()` solo hace `updateContainingBlockInfo()` + `checkForAdjacentChests()`. Al encontrar al vecino, le pone `adjacentChestChecked = false` para que vuelva a buscar, pero el campo sigue apuntando al cofre viejo hasta esa nueva búsqueda. En Java eso no importa: el objeto sigue vivo.
- **Aquí:** si B (en el chunk que se descarga) encuentra a A, A vuelve a buscar antes de usar sus punteros. Tanto `updateEntity` como el renderizador llaman primero a `checkForAdjacentChests()`.
- **Hueco:** si A está en un chunk que sigue en el mapa pero fuera del radio de carga, `provideChunk` devuelve el chunk vacío. Entonces B no encuentra a A, no le quita la marca, y A se queda con el puntero a B ya borrado.
- **¿Lee memoria liberada? Hoy no.** Los punteros colgantes solo se comparan con `nullptr`:
  - en `updateEntity`, para el sonido;
  - en el renderizador, que sale si hay vecino negativo. Las líneas que leen `adjacentChestZNeg->lidAngle` (TileEntityChestRenderer.cpp:105-117) no se alcanzan porque antes hay un `return false`.
- **Efecto visible posible:** el cofre A se puede quedar sin dibujar (cree que lo dibuja la otra mitad) hasta que algo cambie un bloque vecino o vuelva a cargarse B.
- **Riesgo:** cualquier código futuro que desreferencie esos punteros sin volver a buscar leería memoria libre. Arreglo natural, sin hacer: que el destructor de TileEntityChest, o su `invalidate`, avise a los vecinos que lo apuntan aunque no los encuentre por el mundo, o que los punteros se vuelvan a buscar siempre.


## Revisión del jefe (27-12): XBE limpio, tile entities y memoria al andar

### 1. Huella con el árbol limpio de 8035dac1 (MEDIDO)
- **Huella:** el gentest de la semilla 12345 lleva `BUILD 1.6.4 27-12 00:19 8035dac1`, sin "+". Contra `netlog-250-antes-12345`:
  - mundo normal: 320 chunks, 0 distintos;
  - Nether: 36 chunks, 0 distintos;
  - genhash: 353 iguales;
  - terreno del End sin poblar: 50/50 iguales;
  - spawn, fortaleza y pueblo iguales;
  - log: `netlog-250-limpio8035-12345.txt`.
- **Release exp y normal de 8035dac1:** 0 errores.
- **Entrar a un mundo:** la release no se puede manejar sin mando, así que usé la prueba automática que crea y cierra mundos, compilada con cada preset sobre el mismo árbol.
  - Normal: 36,1 MB libres en el menú, 21,8 MB dentro, 33,5 MB al volver.
  - Exp: 2 mundos, 36,1 → 25,6 → 33,5 y 29,3 → 33,5 MB.
  - Sin caídas. Logs: `netlog-250-ciclo8035-{normal,exp}.txt`.

### 2. Tile entities: quitar siempre la entrada del mapa antes del delete
- **1.6.4** 65a76034:
  - `Chunk::detachTileEntityEntry` quita la entrada del mapa y de `chunkTileEntityOrder` si sigue apuntando a ese objeto, mire o no `isChunkLoaded`;
  - la llaman antes del delete las dos rutas de World que borran: `removeBlockTileEntity` y la pasada de inválidos de `updateEntities`;
  - en partida normal el chunk está cargado y la entrada ya se había quitado, así que no cambia nada.
- **Semilla de la caída con el arreglo:** 20261008 y luego -4172144997902289642, regiones del 247. Pasa la región de la biblioteca (-23 35) y el Nether de la segunda semilla sin caer. El End de la segunda no llegó a terminar en 285 s porque xemu fue más lento esta vez (avisos del vigilante, sin caída). Lo que se generó sale igual que antes. Log: `netlog-250-caida-te164.txt`.
- **Prueba nueva: cofre doble a caballo entre dos chunks** (5ce6339e, `D:\autochest.txt`).
  - Pone un cofre doble en x=783/784 (chunks 48/49), lejos del spawn residente.
  - Se aleja chunk a chunk hasta que el chunk del este se descarga con el del oeste aún en el mapa, y vuelve.
  - **Resultado:** al descargarse el este, el oeste queda con `adjacentChestXPos` a nulo (el invalidate del este lo encontró y lo reseteó), sin puntero colgante.
  - Al volver: las dos mitades enlazadas con la nueva mitad del este y los objetos intactos (7 y 9). `done OK`. Log: `netlog-250-cofre-164b.txt`.
  - El hueco descrito arriba (vecino fuera del radio de carga pero dentro del de descarga) no salió aquí.
- **Llevado a las otras versiones:** 1.7.10 66b4589a (port1710-mem), 1.5.2 3d6d2c7c (igualada-mem), 1.2.5 77405232 (opti30-mem). Entró sin conflictos en el mismo sitio.

### 4. ¿Baja la memoria al andar lejos en partida normal? (MEDIDO, xemu)
- **Prueba nueva** (9a2bad20, `D:\autowalk.txt`): el jugador va en línea recta hacia el este a y=120 desde los 15 s. Se anotan posición, chunks cargados y memoria libre cada 10 s.
- **A paso de andar (4,3 m/s), 870 bloques:**
  - la memoria sigue a los chunks cargados;
  - de 80 a 125 chunks bajó de 29,4 a 15,5 MB, cuando la generación alcanzó el radio entero;
  - luego se queda en 15,4-16,7 MB durante los últimos 350 bloques, con 124-128 chunks.
  - Log: `netlog-250-andar-164.txt`.
- **A 8,6 m/s, 1680 bloques:**
  - la generación va por detrás (55-62 chunks) y la memoria se queda en 27,7-28,5 MB durante 1000 bloques;
  - solo baja cuando vuelven a subir los chunks.
  - Log: `netlog-250-andar2-164.txt`.
- **Conclusión:** en partida no se pierde memoria por distancia; depende solo de cuántos chunks hay cargados (~300 KB por chunk con su malla). Lo de 4-5 MB por región es cosa del gentest: genera regiones enteras sin un solo tick entre ellas, y con los ticks se vacían las listas de entidades descargadas, las cachés y las colas. No busqué más porque en partida no pasa.

## IntCache + World en la 1.5.2 y la 1.2.5 (27-12 / 28-12)

**Ramas** (todas con push a `xbox`; no juntadas en las principales):
- 1.5.2: `igualada-mem` (wt-152-mem, sale de xbox-igualada-0612):
  - f8a77f60 IntCache+World;
  - 1fb98f32 gentest (9f55b714 + 641c3dfe adaptados);
  - 3d6d2c7c tile entities;
  - 657bef33 puerto de log opcional (f71a67d1).
- 1.2.5: `opti30-mem` (wt-125-mem, sale de opti30-erluza): 2ce624fe, 9db17774, 77405232, 4442053f (lo mismo). La 1.2.5 no tiene marcador en el constructor de World, así que el try/catch se puso a mano.
- 1.7.10: `port1710-mem`: aad91c8b (gentest) y 66b4589a (tile entities). Compila exp con 0 errores.

**Huellas antes/después de IntCache (MEDIDO, xemu 64 MB):**
- Cómo se hizo: el "después" es el HEAD de la rama. El "antes" es el mismo árbol con el commit de IntCache revertido (separado de la rama, sin commit).
- Regiones: fortaleza, 20 -30 y -40 10 (8x8), Nether 30 30 (6x6) y End -8 -3 (5x5).

| Versión / semilla | Mundo normal | Nether | genhash | End poblado |
|---|---|---|---|---|
| 1.5.2 / 12345 | 192 / 0 distintos | 36 / 0 | 220 / 0 | 8 de 25 distintos |
| 1.5.2 / 20261008 | 192 / 0 | 36 / 0 | 232 / 0 | 1 de 25 |
| 1.2.5 / 12345 | 192 / 0 | 36 / 0 | 220 / 0 | 2 de 25 |
| 1.2.5 / 20261008 | 192 / 0 | 36 / 0 | 229 / 0 | 3 de 25 |

- Spawn y fortaleza iguales antes y después en las cuatro.
- **El End:** estas ramas no tienen la huella del terreno sin poblar. Que lo distinto sean los pinchos, que salen del Random compartido del World igual que en la 1.6.4, es una **suposición**: los chunks distintos están en la zona de los pinchos y el código del End es el mismo.
  - Una segunda pasada de la misma build de la 1.5.2, que lo habría probado, no llegó al End en 240 s.
- Logs en `scripts-claude/compilar/`: `netlog-250-h{152,125}-{antes,despues}-{12345,20261008}.txt`. Para el "después" de la 1.2.5 con 12345 vale el `...-12345b.txt`; la primera pasada se cortó porque el PC se suspendió.
- **Error mío:** las ramas 1.5.2 y 1.2.5 no tenían `XBOX_NETLOG_PORT`, así que las tres primeras pasadas de la 1.5.2 mandaron el log al 9999, al escuchador del usuario: `xbox-spike/netlog.txt`, líneas 809830 a 813706, sin tocar.
  - Los dos "antes" de la 1.5.2 se sacaron de esas líneas.
  - El puerto ya está llevado a las dos ramas y el resto salió por el 9998.
- **Compilado:** release exp de 1.5.2 y 1.2.5 con 0 errores, push hecho. **Sin probar en partida:** no he entrado a un mundo con ellas ni las he probado en la consola.

## Siguiente
IntCache + World a la 1.5.2 y la 1.2.5, en ramas y worktrees propios (ver 247 §1.5.2/1.2.5). Lo pendiente de verdad: las cuevas, las estructuras del populate y la memoria del arnés.
