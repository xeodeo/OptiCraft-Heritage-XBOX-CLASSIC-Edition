# 227 - Informe: generación de mundo de Java 1.7.10 frente a 1.6.4 (25-12-2026)

Solo estudio. No se ha tocado ningún wt-*, ni compilado, ni BUILD.lock, xemu o la Xbox.

## 0. Fuente descompilada (hecho)
- Jar oficial: piston-meta → 1.7.10 → `client.jar` (sha1 e80d9b3bf5085002218d4be59e668bac718abbc6) en `mcp-diff\v1710\jars\minecraft.jar`.
- Mapeos: `mcp-1.7.10-srg.zip` + `mcp_stable-12-1.7.10.zip` (maven.minecraftforge.net, `de/oceanlabs/mcp/...`) en `mcp-diff\v1710\conf\` (descargas tal cual en `v1710\dl\`).
- `python -I tools/srg_named.py v1710/conf` → `joined-named.srg` (22006 líneas) → SpecialSource → `mcp-diff\mc1710-named.jar` → vineflower → `mcp-diff\src1710\` (1803 clases, lista en `mcp-diff\l1710`). Log: `mcp-diff\dec1710.log` (solo 2 avisos en `client/stream/ChatController`, nada de mundo).
- Ojo: en 1.7.10 ya hay paquetes reales: mundo en `src1710\net\minecraft\world\gen\` (`layer\`, `feature\`, `structure\`) y biomas en `world\biome\`. Algunos métodos/campos siguen como `func_1475xx`/`field_1475xx` (MCP no les puso nombre).

## 1. Lo más importante (resumen)
1. **Misma semilla = otro mundo.** Cambian la cadena de GenLayer, los biomas y sus alturas, y el ruido del terreno. No hay forma de conservar el terreno de 1.6.4; en mundos viejos saldrían costuras en los chunks nuevos (igual que en Java).
2. **El terreno pasa de 128 a 256 de alto en la generación** (campo de ruido 5x33x5 en vez de 5x17x5, buffer de 65536 bloques + 65536 de metadata). Es el mayor coste de CPU y RAM para la Xbox.
3. **Choque de IDs de bioma en nuestro port:** los biomas del Nether 1.16.5 usan IDs 23-27 (`Nether1165Generator.h:85`, `BIOME_ID_BASE = 23`). En 1.7.10 esos IDs son Jungle Edge, Deep Ocean, Stone Beach, Cold Beach y Birch Forest. Hay que moverlos antes de nada (p. ej. a los de 1.16.5: 8/170-173) con migración de los chunks del Nether guardados.
4. Bloques nuevos: casi todas las texturas ya están en NewFeatures (acacia/roble oscuro tronco y hojas, podzol, arena roja, tierra gruesa, terracota), pero hay que registrarlos como bloques de verdad con los IDs/metadata de 1.7.10.

## 2. Biomas e IDs (`BiomeGenBase.java:59-229`, mutaciones `:537-557`)
- 0-22 iguales de nombre, pero **cambian las alturas** de casi todos: ahora van por tabla `Height` (`:44-56`), p. ej. Ocean de (-1.0, 0.4) a (-1.0, 0.1). Nuestro port tiene los valores de 1.6.4 en `BiomeGenBase.cpp:377-399`.
- Nuevos: 23 Jungle Edge, 24 Deep Ocean, 25 Stone Beach, 26 Cold Beach, 27 Birch Forest, 28 Birch Forest Hills, 29 Roofed Forest, 30 Cold Taiga, 31 Cold Taiga Hills, 32 Mega Taiga, 33 Mega Taiga Hills, 34 Extreme Hills+, 35 Savanna, 36 Savanna Plateau, 37 Mesa, 38 Mesa Plateau F, 39 Mesa Plateau.
- Variantes M = ID+128 (`BiomeGenMutated`, 81 líneas): Sunflower Plains 129, Desert M 130, Extreme Hills M 131, Flower Forest 132, Taiga M 133, Swamp M 134, Ice Plains Spikes 140, Jungle M 149, Jungle Edge M 151, Birch M 155/156, Roofed M 157, Cold Taiga M 158, Mega Spruce Taiga 160 (161 = copia), Extreme Hills+ M 162, Savanna M 163/164, Mesa Bryce 165, Mesa Plateau F M 166, Mesa Plateau M 167.
- Nuestro registro ya tiene 256 huecos (`BiomeGenBase.h:19`) y el array de biomas del chunk se lee con `& 0xff` (`Chunk.cpp:2022`): los IDs >127 caben.
- Swamp Rivers desaparece como capa (`GenLayerSwampRivers` no existe en 1.7.10).
- Dificultad: media. Coste consola: nulo (datos).

## 3. Cadena de GenLayer (`gen\layer\GenLayer.java:15-80`)
- Capas nuevas: `GenLayerRemoveTooMuchOcean`, `GenLayerEdge` (3 modos: COOL_WARM, HEAT_ICE, SPECIAL), `GenLayerDeepOcean`, `GenLayerBiomeEdge`, `GenLayerRareBiome` (M raros), y `GenLayerHills` ahora recibe el ruido de ríos (decide colinas y variantes M). `GenLayerBiome` reparte por clima (4 grupos + bit "especial" que da Mesa Plateau, Jungle, Mega Taiga).
- `GenLayerZoom`/`selectModeOrRandom` es el mismo algoritmo que en 1.6.4 (solo renombrado); `FuzzyZoom` hereda de Zoom. `GenLayerShore` crece (playas frías, de piedra, bordes de mesa/jungla).
- Large Biomes: igual que ya tenemos (6 zooms en vez de 4).
- Lo tenemos: la cadena 1.6.4 en `GenLayer.cpp` (y la versión rápida en float `WorldChunkManagerFast.cpp`, que en 1.7.10 habría que rehacer o dejar solo para PS2).
- Ojo Java: `selectRandom(new int[]{...})` crea arrays en cada llamada; en C++ usar funciones de 2/4 enteros.
- Dificultad: media (7 clases nuevas, ~500 líneas) pero **tiene que ser exacta bit a bit**. Coste: ~+30-40 % de trabajo de capas, poco en total (la caché de biomas lo absorbe).

## 4. Terreno: `ChunkProviderGenerate` (1.7.10: 404 líneas, 1.6.4: 442)
- Generación (`:76-139`) e índice de bloque `x<<12 | z<<8 | y` con 256 de alto; chunk de `Block[65536]` + `byte[65536]` de metadata (`:159-185`). Nuestro port usa 32768 (`ChunkProviderGenerate.cpp:107-109, 410, 656, 727`).
- Ruido (`func_147423_a`, `:186-276`): 33 niveles en Y, escalas 684.412 / 8.555 / 4.277, ya no usa `noiseGen5`; mezcla con `MathHelper.denormalizeClamp`; alturas de bioma con peso parabólico 5x5 como antes, y el truco de Amplified (`:215`).
- Superficie: se mueve a cada bioma (`BiomeGenBase.genBiomeTerrain`, `:434-494`): bedrock, agua/hielo según **temperatura por altura**, arenisca más gruesa. El ruido de piedra pasa a `NoiseGeneratorPerlin` nuevo (simplex de 4 octavas; el Perlin viejo se llama ahora `NoiseGeneratorImproved`). Consume lo mismo del Random, así que el orden de los demás ruidos se mantiene.
- Cuevas (`MapGenCaves`): hasta y=248 y **menos sistemas** (`nextInt(15)` y 1/7 en vez de `nextInt(40)` y 1/15, `:210`). Barrancos igual pero a 256.
- Coste consola: el campo 3D pasa de 425 a 825 muestras x 40 octavas → **~2x en la parte cara del terreno**. Buffers: +64 KB bloques +64 KB metadata por chunk en generación (x2 si hay hilo de generación con su propio buffer). Además hay más secciones verticales llenas en Extreme Hills/M (hasta ~170-200) → más RAM y más mallas. Dificultad: media-alta (hay que adaptar también las versiones Lite/incremental/decoración local del port).

## 5. Elementos nuevos de generación (`gen\feature\`)
- Árboles: `WorldGenSavannaTree` (acacia, 147 l.), `WorldGenCanopyTree` (roble oscuro 2x2, 156 l.), `WorldGenMegaPineTree` (pino gigante + podzol, 112 l.), `WorldGenMegaJungle` (rehace `WorldGenHugeTrees`), `WorldGenForest` con abedul alto, base `WorldGenAbstractTree` (los biomas devuelven árboles con `func_150567_a`).
- Otros: `WorldGenIceSpike` y `WorldGenIcePath` (hielo compacto), `WorldGenDoublePlant` (flores dobles), `WorldGenBlockBlob` (rocas de musgo en mega taiga), `WorldGenMelon` (jungla), `WorldGenFlowers` con tipo/metadata.
- Biomas con lógica propia: `BiomeGenMesa` (270 l., bandas de terracota de colores, arena roja, picos Bryce con ruido; la más difícil), `BiomeGenSwamp` (charcos con nenúfares por ruido), `BiomeGenForest` (bosque de flores, bosque techado con setas gigantes), `BiomeGenTaiga`, `BiomeGenPlains` (girasoles, tulipanes), `BiomeGenHills` (grava en M, **pez plateado** en piedra), `BiomeGenSnow` (picos de hielo), `BiomeGenSavanna`.
- `BiomeDecorator`: flores por bioma y altura `getHeightValue+32`, hierba/arbustos con `getHeightValue*2`, el segundo `sandPerChunk` ahora pone grava (arreglo de Mojang), árboles con hook después de crecer.
- Dificultad: media en total (~1500 líneas Java), Mesa alta. Coste consola: bajo-medio; los árboles 2x2 y los picos de hielo tocan muchos bloques en `populate` (vigilar el tirón con la decoración local).

## 6. Bloques e IDs que hace falta (1.7.10)
- Necesarios para generar: 161 hojas2 (acacia 0, roble oscuro 1), 162 tronco2, 6:4/5 brotes, 5:4/5 tablones, 12:1 arena roja, 3:1 tierra gruesa, 3:2 podzol, 38:0-8 flores (amapola, orquídea, allium, azure, 4 tulipanes, margarita), 175:0-5 plantas dobles (girasol, lila, hierba alta, helecho grande, rosal, peonía), 174 hielo compacto, 97 piedra infestada (ya existe), 159/172 terracota (**ya en el port**, `Block.cpp:1235-1238`).
- Opcionales (no son de generación): 95/160 cristal tintado (ojo: en 1.6.4 el 95 es el cofre bloqueado), 163/164 escaleras acacia/roble oscuro, losas de madera 126:4/5.
- Los IDs 160-175 están libres en el port (NewFeatures empieza en 512). Las texturas se pueden sacar de NewFeatures; las plantas dobles necesitan render de 2 bloques y las flores un icono por metadata.
- Dificultad: media (sobre todo el render de las dobles y los colores de las hojas nuevas).

## 7. Estructuras
- Aldeas: también en Savanna (`MapGenVillage.java:12`), la versión de desierto igual. Templos/chozas: misma lista. Minas: igual.
- Fortalezas: ahora valen **todos los biomas con altura base > 0** (`MapGenStronghold.java:20-27`), antes una lista fija.
- El resto de piezas (`Structure*Pieces`) solo cambia la API (Block en vez de ID); la lógica es la misma. Dificultad: baja.

## 8. Nether y End
- `ChunkProviderHell` y `ChunkProviderEnd` iguales salvo la API. Nuestro Nether es el de 1.16.5, así que nada que portar; solo el choque de IDs del punto 1.3.

## 9. Tipos de mundo
- Amplified nuevo (id 3): multiplica alturas en el ruido. En Xbox es muy caro (terreno hasta 256 en todas partes: RAM, luz, mallas). Recomiendo no ofrecerlo, o solo con distancia de render mínima.
- Large Biomes ya lo tenemos; Default_1_1 cambia la lista de biomas.

## 10. Cliente (también cambia con la generación)
- Temperatura por altura (`BiomeGenBase.java:401-408`, ruido fijo semilla 1234): nieve en cimas de Extreme Hills, color de hierba/hojas según y. Colores propios de Roofed Forest, Mesa y Swamp (ruido `plantNoise`). Coste: una muestra simplex por columna al pintar; usar caché por chunk.

## 11. Orden de trabajo propuesto
1. Mover los biomas del Nether 1.16.5 fuera de 23-27 + migración (pequeño, imprescindible).
2. Herramienta de referencia en PC: un arnés Java con `mc1710-named.jar` que vuelque mapa de biomas y alturas por semilla, para comparar el C++ bit a bit (igual que hicimos al comprobar semillas; nada de `/fp:fast`).
3. Bloques/IDs del punto 6 (sin generación todavía): se pueden probar en creativo.
4. Registro de biomas con alturas nuevas + cadena GenLayer nueva → comparar mapa de biomas con el arnés.
5. Terreno a 256: buffers 65536, ruido de 33 niveles, Perlin simplex, superficie por bioma, cuevas/barrancos. Medir en consola contra los 60 fps de referencia y el tiempo por chunk.
6. Decorador nuevo + árboles y elementos nuevos.
7. Biomas especiales: Swamp, Forest, Taiga, Plains, Hills, Snow; al final Mesa.
8. Estructuras (aldea en sabana, regla de fortalezas).
9. Cliente: temperatura por altura y colores.
10. Amplified solo si sobra rendimiento.

Riesgos: el ~2x del terreno y las secciones altas en 64 MB; las versiones Lite/rápidas del port (PS2) no valdrán tal cual para 1.7.10; el protocolo de red 1.7 (Netty) es un cambio aparte si se quiere jugar en servidores 1.7.10.

## 12. Tamaño estimado (pedido el 25-12, NO empezado: no existe wt-1710)
Días = días de trabajo de un agente con revisión. Commits = commits pequeños aproximados.
1. Biomas Nether fuera de 23-27 + migración de chunks guardados: 0,5 días, 2-3 commits.
2. Arnés Java de referencia (biomas + alturas por semilla) y comparador: 1 día, 1-2 commits.
3. Bloques/IDs (punto 6) + pasar de NewFeatures a ID vanilla con conversión al cargar: 3-4 días, 8-12 commits. Lo más largo es el render de las plantas dobles y las flores con metadata.
4. Biomas nuevos + cadena GenLayer exacta: 2-3 días, 5-8 commits.
5. Terreno 1.7.10 (ruido nuevo, superficie por bioma, cuevas): 2-3 días, 4-6 commits. Hay que sumar adaptar Lite/incremental/decoración local.
6. Decorador + árboles y elementos nuevos: 3 días, 8-10 commits.
7. Biomas especiales (Mesa al final): 2-3 días, 5-8 commits.
8. Estructuras: 0,5 días, 1-2 commits. 9. Cliente (temperatura por altura, colores): 1 día, 2-3 commits.
Total: unas **15-20 jornadas y 40-55 commits**, más pruebas en consola. Aparte va la carpeta propia (title id nuevo, OptiCraft\1.7.10), como se hizo en 1.6.4.

Riesgo en Xbox:
- Con terreno a 256, generar un chunk cuesta ~2x en la parte del ruido 3D y necesita +128 KB por buffer de generación.
- En montañas salen más secciones llenas: más RAM (~10 KB por sección) y más mallas. Es probable perder fps en Extreme Hills y que los chunks tarden más en aparecer. Hay que medirlo contra los 60 fps de referencia de 1.5.2.
- Amplified: no recomendado.

### ¿Opción "biomas 1.7.10 a 128 de alto"? Sí, casi sin perder la semilla
- El mapa de biomas (GenLayer) no depende de la altura: sale **exacto**.
- El campo de densidad se calcula muestra a muestra (`ChunkProviderGenerate.java:186-276`). Las 33 capas en Y son independientes, así que basta calcular las 17 de abajo (y 0-128) con el mismo índice: dan **los mismos valores** que Java. El coste del ruido queda como en 1.6.4 (425 muestras en vez de 825) y los buffers siguen en 32768.
- Superficie y cuevas: el Random se gasta igual por columna (`nextDouble` + `nextInt(5)` del bedrock en `BiomeGenBase.java:440-447`). Por eso salen **idénticas en toda columna cuyo terreno no pase de y=127**.
- Lo único distinto: donde el terreno de 1.7.10 sube de 127 (sobre todo Extreme Hills, Extreme Hills+ y sus M, algún pico de Mesa Bryce o de Ice Spikes) la montaña quedaría cortada plana en 127. Ahí la decoración de ese chunk también cambia, porque los árboles usan `getHeightValue` y el Random se desplaza.
- Mesetas de sabana y mesa (raíz 1.5) quedan por debajo de 128 en casi todos los casos. Habría que comprobarlo con el arnés del paso 2: medir qué % de columnas pasan de 127 en unas cuantas semillas.
- Ahorro: con esta opción el paso 5 baja a ~1,5 días y desaparece el riesgo de RAM y fps por altura. Las montañas se pueden subir a 256 más adelante sin cambiar nada más (mismo índice, mismas semillas).
Recomendación: empezar por la opción a 128. Pasar a 256 solo si la consola aguanta.

## PROGRESO (implementación, aprobada el 25-12: generación 1.7.10 a 128 de alto)
Rama `port1710` en `wt-1710` (sale de port164 167ac7ab). Sin push ni subida.
- Commit 59dcf3f9: title id propio **0xFFFF4F47** y etiqueta "1.7.10" (`cmake/xbox.cmake`). Carpeta del lanzador propuesta: `OptiCraft\1.7.10` (no creada ni subida).
  Scripts: `buzon-xbox/scripts-claude/compilar/bx1710.ps1` (`-Presets a,b`) y `cadena-1710.sh` (con BUILD.lock, solo compila).
- **Paso 1 hecho** (661eeb9d): biomas del Nether 1.16.5 pasan de 23-27 a **169-173** (soul sand valley..basalt = 170-173 como en 1.16.5). Al cargar un chunk del Nether, los 23-27 viejos se convierten (`AnvilChunkLoader.cpp`). Sin compilar todavía.
- **Paso 2 hecho**: arnés `wt-1710/tools/gen1710/` (`run_java.sh`, `Gen1710Dump.java` modos biomes/terrain/stats; `BiomeTableDump.java` genera `Biome1710Table.inc` con los floats exactos del jar).
  Columnas por encima de y=127 (terreno sin estructuras): 5 semillas x 4096 chunks: 0 % en 4 y 0,157 % en la 999 (máx. y 136). 3 semillas x 16384 chunks: 0,102 %, 0,009 %, 0,108 % (máx. y 152). Siempre Extreme Hills / Extreme Hills+. **Media ~0,05 % de columnas**: la opción a 128 es casi exacta.
- **Mapa de biomas exacto** (684008df): cadena GenLayer 1.7.10 en `GenLayer1710.cpp` + tabla `Biome1710Table.inc` sacada del jar. Gemelo de PC `tools/gen1710/dump_cpp.exe` (build_host.bat; `x86` = flags de la Xbox, dobles en x87): **0 diferencias** en 1:4 y 1:1 con 7 semillas (2048x2048 bloques) y coordenadas lejanas (1e6, -3e7). Ojo Java: las dos capas de zoom que alimentan Hills nunca reciben la semilla (worldGenSeed 0), se respeta.
  Pendiente: el motor aún no registra los biomas 23-39 ni los M en BiomeGenBase (sale océano para esos ids).
- **Terreno exacto** (8b309efb + c6c108b7): `Terrain1710.cpp/.h` (densidad con los 17 niveles de abajo, superficie por bioma con metadatos: Hills, Mega Taiga con podzol, Savanna M, Mesa con bandas y Bryce; cuevas y barrancos 1.7.10). Gemelo contra el jar, modo `terrain` (etapas shape/surface/0): **0 bloques distintos por debajo de y=128** en x64 y con flags de Xbox (x86), 5 semillas x 32x32 chunks + zonas de Mesa, Mega Taiga, Savanna M, Hills M, hielo.
  - Las columnas que Java sube por encima de 127 se cortan a propósito (compare.py las cuenta aparte). Ojo: además de Extreme Hills, en **Savanna M y Extreme Hills M** puede ser bastante local (zona de la semilla 7 en -111,-500: 4 % de columnas). Allí la cima queda plana con su césped a y≤127.
  - x87: en la Xbox una expresión float pasada a double se saltaba el redondeo a float y movía bordes de cueva; arreglado con `rf()` en cada paso float de Java. **Puede que las cuevas del motor 1.6.4 tengan lo mismo en la Xbox** (no comprobado).
  - Rarezas de Java respetadas: el ruido Bryce usa Random(0) (semilla vieja del campo), las bandas de Mesa se muestrean en (x, x), el pantano nunca pone sus charcas, el 161 se guarda como 160 en el chunk, metadatos solo en bloques no aire.
- **Enchufado al motor y compilado** (64b86263 + c81ff96b): biomas 23-39 y M registrados (clases sin portar usan la más parecida: Sabana→Llanura, Mesa→Desierto, Playa de piedra→Playa). ChunkProviderGenerate usa Terrain1710 en los tres caminos (directo, async y por trozos de la Xbox) con metadatos; cuevas+barrancos en un barrido troceable (`carveRange`, exacto también troceado). Compilan `xbox-release-exp` y `xbox-release` (bin/xbox*/OptiCraft.iso). **Sin probar en xemu ni subir.**
  - Mientras no esté el paso 3, en el juego el podzol/tierra gruesa se ven como tierra y la arena roja como arena (el bloque es el vanilla 1.7.10, falta la textura por metadato).
  - Siguiente: paso 3 (bloques 1.7.10: tierra 3:1/3:2, arena 12:1, troncos/hojas 161/162, tablones/brotes 4-5, flores 38:x, plantas dobles 175, hielo compacto 174, cristal tintado 95/160) con conversión de los ids NewFeatures (java164ForKey en NewFeatures.cpp) y celdas nuevas en el atlas blocks164; luego decorador/árboles (acacia, roble oscuro, mega taiga), estructuras (aldeas de sabana, regla de biomas del stronghold) y colores por altura.

### Prueba en xemu (25-12 tarde, gen-1710-b, Opus 5.5)
- Build de prueba `wt-1710/build/xbox-autotest` (AUTOPILOT+ASYNC, log al puerto **9998** con `-DXBOX_NETLOG_PORT=9998`, commit 8427b830; así no se mezcla con la Xbox real que manda al 9999). Escuchar: `python -I listen.py 9998 log.txt` (script de 8 líneas, socket UDP).
- **Arranca, crea mundo, genera y juega sin cuelgues ni crash.** Mapa de biomas y terreno se ven bien (bosque techado con colinas en el spawn -254,282; la semilla sale igual en cada mundo nuevo del xemu).
- fps en xemu (sin vsync): 55-77 quieto mientras malla, 58-62 volando. Parecido a 1.6.4 en el mismo xemu.
- **Problema: generar un chunk es lento.** `xbox.gen` en el hilo async: biomes ~220-450 ms, noise ~115-135, surface ~50, caves ~50 (tiempo de pared del hilo). En 1.6.4 el mismo log da biomes ~90-100, noise ~87-106. O sea, la cadena GenLayer1710 cuesta **~2x** la de 1.6.4 y es la fase más cara. Crear mundo tarda ~2-2,5 min en "Building terrain". Volando en creativo (~7 bloques/s) el terreno no llega: el hilo saca ~3 chunks/s y la cola de mallas sube a ~1100.
- Pendiente de rendimiento (no tocado aún): la multiplicación de 64 bits del LCG de GenLayer (initChunkSeed/nextInt) en x86 de 32 bits va por _allmul; se puede hacer exacta con multiplicaciones de 32 bits. Medir con el gemelo antes/después (0 diferencias).

### Paso 3 hecho (25-12, gen-1710-b, Opus 5.5): bloques 1.7.10 + arte del jar + pak
- Commits 7f070484 (scripts de datos), 2f9bdb4f (bloques), a89411c9 (recetas/fuego/creativo). Compilan autotest, exp y normal. Sin subir.
- Bloques con id vanilla 1.7.10: podzol 3:2, arena roja 12:1, tablones/brotes/losas 4-5, troncos 162, hojas 161, escaleras 163/164, flores 38:1-8, plantas dobles 175 (lógica de Java entera, girasol mirando al este), hielo compacto 174, cristal tintado 95 y paneles 160. El 95 deja de ser el cofre bloqueado.
- Arte nuevo en el atlas blocks164 (celdas 20-97). Regla: cada (bloque, metadato) saca TODAS sus caras de un solo atlas (por eso hay copias de tierra, lado nevado y cortezas de abeto/abedul/jungla). Bloques mixtos marcados con `markMetaBlock` + `usesBlocks164Meta`.
- NewFeatures: las claves que 1.7.10 hace vanilla no se registran; chunks e ItemStack viejos se convierten (java164ForKey con la tabla 1.7.10; escaleras guardan su orientación).
- Datos: `wt-1710/build/port1710-data` = copia del de 1.6.4 + 1.7.10 del jar (`scripts/port1710/build_data_1710.py`, luego `merge_lang_1710.py`; informe en `build/port1710-report.json`). `bx1710.ps1` ya apunta ahí y reconfigura si cambia. No se tocó el data dir de 1.6.4.
- **assets.pak 1.7.10**: `wt-1710/build/port1710-assets.pak` (82 MB, md5 3292d31e901a68ddebc3b79bb03be79c, 2592 ficheros, 139 de chococraft). Fichero nuevo: no pisa ningún pak, así que no hubo respaldo. No está en el lanzador ni en la Xbox.
- xemu (autotest): arranca, carga el mundo y el creativo dibuja los bloques nuevos (tablones, troncos, flores, brotes). El log sale sin errores. Arreglado tras la prueba: los nombres de las flores salían como clave (`tile.rose.*`), ahora los bloques se llaman flower1/flower2 como en Java.
- Falta: maceta solo con amapola; harina de hueso en plantas dobles; los brotes de acacia y roble oscuro no crecen (llega con los árboles); los sonidos siguen siendo los de 1.6.4; los packs de texturas con nombres 1.5 pierden los troncos de abeto, abedul y jungla.

### Paso 4 (árboles y decorador): plan (25-12 13:40, gen-1710-b)
En la Xbox `populate` es el de Java (no hay decoración local: PLATFORM_CHUNK_LOCAL_DECORATION=0), así que se puede comparar exacto.
1. `ChunkProviderGenerate::populate` con los rangos de 1.7.10: lago de agua `nextInt(256)`, de lava `nextInt(nextInt(248)+8)`, mazmorras `nextInt(256)` (Java `ChunkProviderGenerate.java:309-330`). Lo que cae por encima de 127 se pierde, pero se sacan los mismos números.
2. `BiomeDecorator` 1.7.10 (`BiomeDecorator.java:73-238`): menas a 256, un solo bucle de flores con la flor que elige el bioma (`func_150572_a`), alturas `getHeightValue+32` / `*2`, gancho de los árboles después de crecer (`func_150524_b`).
3. Biomas 1.7.10: árbol (`func_150567_a`), hierba (`getRandomWorldGenForGrass`), flor y `decorate` propio de bosque/bosque de flores/techado, llanura/girasoles, taiga/mega taiga (rocas, helechos), sabana, jungla (melones, enredaderas), colinas (esmeralda, pez plateado), nieve (picos de hielo), desierto (pozos), pantano. Mesa al final.
4. Árboles nuevos: acacia, roble oscuro, mega pino, mega jungla, abedul alto. Revisar las diferencias de los que ya hay (Trees, Taiga1/2, Swamp, BigTree, Forest, Shrub).
5. Comprobar: el juego (autotest) apunta en el log el orden de `populate` y un hash de cada chunk cuando ya pasaron sus 4 populates. Un modo `replay` del arnés Java repite ese orden con el jar y saca los mismos hashes. Sale exacto aunque el orden dependa del jugador.

### Paso 4 hecho (25-12, gen-1710-b, Opus 5.5): árboles y decorador iguales a Java
- Commits 51ff16ef (WorldGen1710 + Decorate1710 + populate 1.7.10 + fuentes que fluyen), 08468d1e (Suerte marina y Atracción, libros de mazmorra como el jar), 6614a738 (brotes 1.7.10: acacia, roble oscuro 2x2, mega pino), 5387dbed (trazas del autotest + `tools/gen1710/Replay1710.java`). Compilan autotest, exp y normal. Sin subir ni push.
- Comprobado con el replay (xemu autotest, semilla 20261008, mundo creado solo con `D:\autoworld.txt`): **100 populates, 0 con el RNG desfasado**; 16 chunks volcados enteros: 10 idénticos y el resto solo difiere en agua que sigue fluyendo y grava que cae con el mundo en marcha (en el replay Java no hay ticks). Árboles, plantas, flores, menas, lagos y mazmorras coinciden.
- Fallos encontrados y arreglados: (1) **orden de evaluación de C++**: `x + nextInt(8) - nextInt(8)` MSVC lo sacaba al revés; ahora `nextIntOffset` y pasos separados (28 sitios). (2) Las fuentes de agua/lava no fluían al generarse: 1.7.10 `requiresUpdates()` es true en el líquido que fluye y WorldServer mira 8 bloques. (3) El libro encantado de las mazmorras usa `addRandomEnchantment(30)` con los encantamientos de 1.7.10 (faltaban 61/62) y el orden de HashMap de Java 8 (el motor imitaba el de JDK 6).
- Cómo repetir: `at.ps1` del scratchpad (build autotest) + xemu + escuchador 9998, luego `MAIN=Replay1710 sh run_java.sh out/runN.txt 0` en `tools/gen1710` (`trace cx cz` para comparar bloque a bloque, `D:\gentrace.txt` en el ISO).
- Falta: biomas especiales con su propio decorado (Mesa al final), estructuras, colores de cliente.

### Biomas ~20x más rápidos (25-12, gen-1710-b, commit 05c0f12d)
- Caché de teselas 32x32 del mapa 1:4 (`GenLayer1710::TileCache`, entre RiverMix y Voronoi). Cada celda de Java no depende de la ventana pedida, así que es exacto. Las ventanas grandes (búsqueda de spawn) van directas.
- mixSeed con 3 multiplicaciones de 32 bits en x86 (antes llamaba a _allmul).
- Gemelo x86 (`dump_cpp bench <semilla> <chunkMin> <n>`): 0,32 -> 0,014 ms/chunk con el mismo hash por chunk; mapas completos 2048x2048 siguen con 0 diferencias contra el jar (3 semillas).
- xemu (hilo async): biomes 220-450 ms -> ~10 ms por chunk. Ahora manda noise (~110-160 ms en async, ~29 ms en el hilo principal al crear el mundo). El primer chunk al crear mundo baja de ~100 a ~52 ms. Total por chunk ya por debajo de 1.6.4.

### HANDOFF (25-12, gen-1710 → agente nuevo)
**Estado:** `wt-1710` rama `port1710`, árbol limpio (todo commiteado), sin push ni subida. BUILD.lock libre. Último commit c81ff96b.
Commits: 59dcf3f9 title id · 661eeb9d Nether 169-173 · d47ffd96 arnés · 684008df GenLayer · 8b309efb densidad+superficie · c6c108b7 cuevas/barrancos+rf() · 64b86263 registro biomas · c81ff96b motor.

**Hecho y verificado contra el jar (0 diferencias y<128, x64 y x86 flags Xbox):** mapa de biomas (GenLayer1710), forma, superficie con metadatos, cuevas y barrancos (también troceados).
**Hecho sin probar en juego:** registro de biomas en BiomeGenBase y Terrain1710 en ChunkProviderGenerate (directo, async y por trozos). Compilan las dos builds (`wt-1710/bin/xbox/OptiCraft.iso`, `bin/xbox-exp/OptiCraft.iso`). Nunca arrancado en xemu ni consola.
**A medias:** nada en el árbol. Pendiente de cambio de nombre: `ModManager.cpp:50` OPTICRAFT_GAME_VERSION "1.6.4" y `GuiTexturePackDownload.cpp:67` (siguen en 1.6.4).

**Siguientes pasos (orden):**
1. Probar un mundo en xemu (con BUILD.lock; nunca cerrar el emulador del usuario). Comparar a ojo con Java 1.7.10, misma semilla.
2. Paso 3, bloques 1.7.10: tierra 3:1 tierra gruesa y 3:2 podzol, arena 12:1 roja, troncos 162 y hojas 161 (acacia/roble oscuro), tablones 5:4-5, brotes 6:4-5, escaleras 163/164, flores 38:0-8, plantas dobles 175, hielo compacto 174, cristal tintado 95 y paneles 160.
   - Las entradas NewFeatures que 1.7.10 hace vanilla se QUITAN del build 1.7.10 (bloque/objeto + textura).
   - Sus ids guardados se convierten al id vanilla al cargar. Ampliar `java164ForKey` en `NewFeatures.cpp` (ya convierte terracota → 159/172, mismo mecanismo con `s_java164` y `remapSectionToJava164`). Claves NF: coarse_dirt, red_sand, acacia/dark_oak _log/_leaves/_planks/_stairs, *_stained_glass(+pane). No mover otros ids NF.
3. **TEXTURAS/PAK (orden del usuario vía el líder, IMPORTANTE):**
   - NO sacar texturas de NewFeatures para 1.7.10. Sacarlas del jar oficial 1.7.10 descargado: `mcp-diff/v1710/jars/minecraft.jar` (`assets/minecraft/textures/...`, 954 ficheros; también trae sounds/lang). Bloques nuevos Y TODAS las texturas existentes deben ser las de 1.7.10 (1.7.10 cambió varias vanilla).
   - Regenerar el assets.pak ENTERO de 1.7.10 desde un data dir propio de 1.7.10. No tocar el de 1.6.4: hoy `bx1710.ps1` usa `-DXBOX_DATA_DIR=.../wt-164/build/port164-data`, así que hay que crear uno aparte (p. ej. `wt-1710/build/port1710-data`) y apuntar `bx1710.ps1` ahí.
   - Flujo del pak en `buzon-xbox/139-FLUJO-ASSETS-PAK-Y-LOGOS.md` (`pak_tool_gui.pack_folder`). Respaldar cualquier pak antes de pisarlo en `respaldo-paks/<fecha>` con MD5.
   - Conservar lo que el pak 1.6.4 lleva y no es vanilla: ChocoCraft (texturas + kweh), iconos admin, legacy UI, etc. Comparar contenido del pak 1.6.4 contra vanilla.
   - Atlas: el motor usa `/terrain.png` de 1.5.2 (lleno) + `/blocks164.png` (`Blocks164.h`, script `scripts/port164/build_blocks164_atlas.py`, 236 celdas libres) para las celdas nuevas; adaptar para leer del jar 1.7.10.
4. Decorador/árboles 1.7.10 (acacia, roble oscuro, mega taiga, flores por bioma, Mesa sin árboles salvo F). Biomas sin clase propia hoy: Sabana→Plains, Mesa→Desert, StoneBeach→Beach (`BiomeGenBase::register1710Biomes`). Comparar con el arnés en modo `terrain ... 1` (con features) cuando haya populate.
5. Estructuras: aldeas también en sabana, templos desierto/jungla/pantano, stronghold en biomas con rootHeight>0. Color de hierba/hojas con temperatura por altura (`getFloatTemperature`, ruido simplex semilla 1234) y colores fijos de Mesa/Roofed.
6. Compilar siempre exp+normal (`sh buzon-xbox/scripts-claude/compilar/cadena-1710.sh`, coge BUILD.lock, no sube). Carpeta del lanzador propuesta `OptiCraft\1.7.10`, title id 0xFFFF4F47: proponer, no subir sin permiso.

**Arnés y gemelo (`wt-1710/tools/gen1710/`, ejecutar desde esa carpeta):**
- Java (jar real): `sh run_java.sh biomes <seed> out/jb.bin [min] [size]` · `sh run_java.sh terrain <seed> out/j.bin <cxmin> <count> <0|shape|surface|1> [czmin]` · `sh run_java.sh stats <seed> [min] [count]`.
- Gemelo C++ con los .cpp del port: `cmd //c ".\\build_host.bat out"` (x64) o `cmd //c ".\\build_host.bat out x86"` (flags Xbox). Luego `./out/dump_cpp[_x86].exe terrain <seed> out/c.bin <cxmin> <count> <0|shape|surface> [czmin]`. `DUMP_CARVE_BUDGET=n` trocea las cuevas.
- Comparar: `python -I compare.py out/j.bin out/c.bin`. Salta las columnas que Java sube por encima de 127 y las cuenta aparte.
- Buscar biomas concretos: `dump_cpp biomes 7 out/b.bin -8192 16384` y recorrer el 1:4.

**Trampas:**
- x87: todo paso float de Java pasa por `rf()` (si no, cambian bordes de cueva en la Xbox). Terrain1710/GenLayer1710 compilan con /fp:strict (`cmake/xbox.cmake`). Nunca /fp:fast. El build de PC x86 con `/arch:IA32` no compila: usar `/arch:SSE /fp:strict /D_M_FP_FAST`.
- byte_t es con signo: ids >127 (159, 172) leer con `& 0xFF`, comparar como int.
- Rarezas de Java respetadas:
  - las 2 capas zoom de Hills con worldGenSeed 0;
  - el índice de bioma traspuesto en replaceBlocksForBiome;
  - ruido Bryce con Random(0);
  - bandas Mesa muestreadas en (x,x);
  - el pantano nunca pone charcas;
  - 161 = objeto 160 (se guarda 160; `chunkBiomeId`);
  - el topBlock que usan las cuevas es el último que dejó cada objeto bioma (`instanceTop`);
  - metadatos solo en bloques no aire;
  - el bloque cavado es y+1 (off-by-one vanilla).
- Xbox usa `PLATFORM_INCREMENTAL_CHUNK_GENERATION`=1 (en `src/xbox/XboxTuning.h`); perfiles heightmap/chunk-local dan `#error` a propósito.
- Arnés Java: escribir solo w*h del IntCache (el array puede ser más largo). El World falso necesita `worldAccesses`.
- Hay copias viejas de MapGenCaves/MapGenRavine y del ruido 1.6.4 aún construidas en ChunkProviderGenerate pero sin usar (~160 KB). Se pueden quitar.
- No tocar wt-164 (otro agente). Commits con `git add <fichero>`, Co-Authored-By, sin push.

### Biomas especiales y estructuras (25-12 tarde, gen-1710-b, Opus 5.5)
- Commits (sin push): 075a6522 colores de hierba/hojas por posición (pantano con ruido, mesa, roofed, M = su base) + temperatura por altura (lluvia/nieve, cielo, gólem) + listas de spawn 1.7.10 (lobos en taiga/bosque, caballos en llanura/sabana, ocelotes en jungla, slimes en pantano); 9edefded estructuras (minas `nextDouble() < 0.004` como 1.7.10, fortalezas en biomas con altura > 0, aldeas en sabana, log2 -> arenisca en aldea de desierto); 7c28a355 plantas sin luz (BlockBush 1.7.10: bajo la copa de la jungla el motor tiraba la hierba y luego fallaba el arbusto).
- Replays (semilla 20261008, `autoworld.txt` = `semilla estructuras x z`): mesa, mega taiga, ice spikes, pantano, sabana con estructuras: 0 desfases de RNG; solo difieren agua/grava/lava que siguen moviéndose.
- Árbol grande: Java guarda `heightLimit` en el WorldGenBigTree de cada objeto bioma y no lo borra nunca (WorldGenBigTree.java:346-348): todos los árboles grandes de un bioma salen con la altura del primero. Ahora un generador por bioma (`Gens::bigTreeOf`). Trazas `[genbig]` (consola) / `BIGLOG=1` (replay) para comparar la secuencia.
- Buscar estructuras: `MAIN=FindStructs1710 sh run_java.sh <semilla> <cx> <cz> <radio>` (aldeas y templos/chozas con la regla del jar). Semilla 20261008: aldea sabana 6264,-7912; aldea desierto 6504,-7352; templo jungla 5944,-5352; choza 7992,-8664; templo desierto 7480,-8456.
- Más arreglos (commits 15769e39, 484f8263, 3eae4278): ramas del árbol grande con eje (17:4/17:8); tabla de giro de ganchos/BlockDirectional en StructureComponent (rotaciones 1 y 3 estaban mal, también en 1.6.4); el gancho ya no se empareja en onBlockAdded (Java no lo hace; tiraba del RNG del populate); cañas sobre arena (BlockReed, falta también en 1.6.4). Quitado el terreno viejo 1.6.4 de ChunkProviderGenerate (~160 KB de tablas por proveedor).
- Replays con estructuras, todos 0 desfases: aldea sabana, templo jungla, templo desierto, choza, mina, roofed, flower forest, sunflower plains, extreme hills M, mega spruce, mesa bryce, cold taiga, jungla, pantano, ice spikes, mega taiga, mesa. Lo que difiere es agua/lava/grava/hierba que siguen con ticks en la consola.
- Compilan autotest, exp y normal (25-12 20:08). Sin push ni subida.
- **Generación 1.7.10 terminada** salvo lo que no se ha podido comparar: isla champiñón (no hay a ±8192 de la semilla 20261008) y mundos superplano/amplified.

### TRASPASO 25-12 noche (gen-1710-b, Opus 5.5)
- **Hecho y commiteado** (wt-1710 `port1710`, árbol limpio; el jefe ya mergeó port1710-juego encima, 87f9a7d9): 075a6522 colores/temperatura por altura/spawns (brujas peso 5 en todos los biomas, sin animales en llanuras de hielo, lobos solo en Forest/ForestHills y taiga, sin ocelotes en Jungle Edge, caballos en llanura/sabana); 9edefded reglas de estructuras; 7c28a355 plantas sin luz; 15769e39 árbol grande por bioma + eje de ramas; 484f8263 ganchos templo jungla + cañas en arena; bed5b2dc herramientas; 3eae4278 limpieza del terreno 1.6.4.
- **Verificado:** replays con 0 desfases en 17 zonas (lista arriba); autotest, exp y normal compilan (20:08). Sin push ni subida a la Xbox.
- **A medias:** nada.
- **Siguiente:** (1) probar a ojo en consola/xemu; (2) isla champiñón y superplano/amplified sin comparar (buscar otra semilla con `dump_cpp biomes` + `FindStructs1710`); (3) opcional: exponer la elección de flor por bioma (func_150572_a de Decorate1710) para la harina de hueso de juego-1710 (ItemDye); (4) portar a 1.6.4/1.5.2 los 3 fallos del motor: tabla de giro de ganchos/BlockDirectional (StructureComponent rotaciones 1 y 3), gancho emparejado en onBlockAdded, BlockReed sin arena.
- **Trampas:** la altura del árbol grande depende del orden de populate (estado por bioma que dura toda la sesión, como en Java); la traza `[gentr]` solo para el chunk de `D:\gentrace.txt`; el replay necesita `STRUCTS=1` si el mundo se creó con estructuras; diferencias de agua/lava/grava/hierba/hojas 18:8 son ticks, no generación.
