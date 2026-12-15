# 166 - Nether 1.16.5 original (Mojang): informe

Rama `port152-erluza-0612` en `wt-152-ps2`. Solo se activa con NewFeatures ("Bloques 26.3") en el mundo.

## Commits
- `30ede721` revert de c70ea891: vuelven los 41 bloques del Nether (sin la generación inventada de erluza). Es un `git revert`, así que no lleva la línea Co-Authored-By.
- `2725dab4` fases 1 y 2: biomas, terreno, superficies, bedrock y cuevas, tal como en Mojang 1.16.5. Más el arnés `tools/nether1165`.
- `a3178637` repaso de los bloques contra `Blocks.java` 1.16.5. Hongos sin luz. Enredaderas se rompen al instante. Losas de piedra negra y de cuarzo con dureza 2/6. Texturas de piedra negra, ladrillos y tallos sacadas de 1.16.5 (las de 26.3 son repintadas). Pak y NewFeaturesData.h regenerados.
- `6d6b6f71` aceleraciones exactas para PS2 + comprobación por hash en consola.

## Qué hay (fases 1 y 2)
- MultiNoiseBiomeSource NETHER + FuzzyOffsetBiomeZoomer: 5 biomas con ids 23-27 (wastes, soul sand valley, crimson, warped, basalt deltas), con la niebla y los mobs de Mojang. Los mobs que 1.5.2 no tiene se quitan, no se sustituyen.
- NoiseBasedChunkGenerator con los ajustes del Nether, los 4 surface builders, la bedrock y NetherWorldCarver.
- La capa Y del array 2D de biomas es **y=64** (la mitad de 0..127). Así cada columna de 1.5.2 guarda un bioma de verdad de 1.16.5.
- Mundo sin NewFeatures: el camino de 1.5.2 es el mismo código y gasta el mismo hellRNG (los generadores de 1.5.2 se crean igual). Lo nuevo solo entra si `modernGenerator != nullptr`. No he hecho dump OFF antes/después: es igual por construcción (diff de ChunkProviderHell.cpp).

## Comparación con el jar real (512x512, terreno + superficie + bedrock + cuevas)
| semilla | biomas | bloques |
|---|---|---|
| 12345 | 0 / 262144 | 0 / 33554432 |
| 8675309 | 0 / 262144 | 0 / 33554432 |
| -6142165127437406131 | 0 / 262144 | 0 / 33554432 |

Da lo mismo con el x64 y con el x86 compilado con las opciones de la Xbox (`/arch:SSE /fp:strict`). La PS2 (ELF suelto en PCSX2) da el mismo hash que el PC: `f8385e5d7aec6045` (semilla 12345, chunks -2..1).

## Coste
- PS2 (reloj del EE en PCSX2): **1,4 s por chunk** (antes de acelerar eran 2,9 s). Reparto: ruido 0,6 s, cuevas 0,47 s, superficie 0,25 s. Arrancar el generador cuesta 0,33 s una vez. Es caro porque en el EE los double son por software; las aceleraciones no cambian ni un bit. Probé a cachear las cuevas: ocupaba 2-4 MB y lo quité.
- Xbox: unos 3,4 ms por chunk en este PC con el build x86. Calculo que en la Xbox real serán unos 20-40 ms.
- Memoria: unos 25 KB de ruidos por generador (hay 2: el de biomas y el del proveedor de chunks), 64 KB de tabla de senos compartida, 35 KB de caché de columnas y 4 KB de máscara de cuevas.

## Lo que falta y por qué
- **Fase 3 (features de cada bioma)**: NO hecha. Ahora los mundos nuevos usan la decoración de 1.5.2 encima del terreno 1.16 (glowstone, fuego, lava, setas, cuarzo). La deuda antigua inventada de erluza ya no se genera en el Nether 1.16. Por eso el crimson/warped no tiene hongos gigantes ni enredaderas, y el basalt deltas no tiene columnas ni deltas. Para hacerlo bien faltan: los decorators y unas 20 Features de 1.16.5 (HugeFungus, WeepingVines, TwistingVines, Delta, BasaltColumns, ReplaceBlobs, BasaltPillar, NetherForestVegetation, Spring, Ore, NoSurfaceOre...), los bloques `weeping_vines_plant` y `twisting_vines_plant` (ahora son un solo bloque cada uno), y un arnés Java de decoración (WorldGenRegion de 3x3). No me cabía hacerlo con garantías.
- **Fase 4 (estructuras)**: NO hecha. La fortaleza sigue colocándose como en 1.5.2 (MapGenNetherBridge). Faltan el ruined portal, el bastión con jigsaw y .nbt bajo demanda, y el fósil del soul sand valley (en 1.16 también afecta al ruido del terreno).
- No probado dentro del juego en consola: solo compila (ps2-release y xbox-release) y pasa el arnés.

## Dudas / riesgos
- 1,4 s por chunk en PS2: si allí el chunk se genera en el hilo principal, entrar al Nether tardará mucho.
- En un mundo NewFeatures que ya tenía Nether de 1.5.2, los chunks nuevos saldrán con 1.16 y habrá cortes en el borde.
- El Nether de 1.5.2 en PS2 usa ruido float (PLATFORM_FLOAT_TERRAIN_NOISE) y ya era distinto del de la Xbox; el nuevo usa double y sale igual en las dos.

## Cómo repetir la prueba
`tools/nether1165`: `run_java.sh` (jar real), `build_host.bat [dir] [x86]`, `dump_cpp`, `compare.py`, `build_ps2.sh` + `pcsx2-qt -elf nether_bench.elf` (deja `nether_bench.txt` junto al ELF).

---

# Fase 3: decoración de los biomas (06-12, tarde)

Commits en `port152-erluza-0612`:
- `2144c48a`: las features de cada bioma y los bloques `_plant`.
- `2a4199cd`: herramientas para el dump OFF y para medir el orden.

## Qué hace
- En los mundos NewFeatures, `populate` ya no ejecuta la decoración de 1.5.2. En su lugar va primero la fortaleza (la de 1.5.2) y después la decoración de 1.16.5 del chunk (i, j).
- Los mundos sin NewFeatures no cambian nada: el código de 1.5.2 es el mismo y solo entra un `if (modernGenerator != nullptr)`.
- `Nether1165Features.cpp/.h` está portado línea a línea, con las mismas tiradas de random y en el mismo orden:
  - Features: Spring, RandomPatch (fuego, fuego de almas, setas, raíces), Glowstone, Ore, NoSurfaceOre (ancient debris), BasaltPillar, Delta, ReplaceBlobs (basalto y piedra negra), BasaltColumns, WeepingVines, TwistingVines, HugeFungus y NetherForestVegetation (con el WeightedList y el orden que "recuerda").
  - Decorators: count, square, range, very_biased, chance, depth_average, heightmap_double, fire, glowstone, magma y count_multilayer.
  - El orden y los índices salen de Biome.generate, que reserva índices para las estructuras de cada paso: 2, 13 y 2 en los pasos 3, 4 y 7. Las listas de features de cada bioma las saqué del jar con `NetherDecorDump list`.
- Hay bloques nuevos `weeping_vines_plant` y `twisting_vines_plant` (ids 917 y 918, añadidos al final de la tabla):
  - Están fuera del creativo.
  - Al romperlos sueltan la punta de la enredadera.
  - Cualquier trozo de enredadera sirve de apoyo.
  - Hace falta el `newfeatures.pak` regenerado.
- El manantial pone lava que fluye (en 1.16.5 programa un tick). La de los deltas es lava quieta. La edad de las enredaderas no se guarda porque en 1.5.2 no crecen.

## Comparación con el jar real (arnés: terreno + decoración, sin estructuras, 512x512)
| semilla | biomas presentes | bloques distintos |
|---|---|---|
| 12345 | wastes, crimson, warped, deltas | 0 / 33554432 |
| 8675309 | wastes, crimson, deltas | 0 / 33554432 |
| -6142165127437406131 | los 5 | 0 / 33554432 |

- x86 con las opciones de la Xbox: también 0 diferencias.
- PS2 (ELF en PCSX2): mismo hash que el PC, `b8c956a5d3cda6ec`.
- La decoración cuesta **135 ms por chunk en el EE**, más lo que tarde el acceso al World dentro del juego. El terreno sigue en 1,3-1,4 s por chunk.
- Arnés Java: `NetherDecorDump.java`. Usa un Proxy de WorldGenLevel sobre ProtoChunks, carga los tags del jar y pone luz 0. C++: `dump_cpp decor` / `decorhash`.

## Orden de población (medido)
El arnés decora en orden z y luego x, como el Java, y así sale exacto. Si se decora en otro orden, salen otros bloques en los bordes entre chunks, porque las features escriben en los chunks vecinos.

Medido con la semilla de los 5 biomas, sobre 512x512:

| orden | columnas distintas | bloques distintos |
|---|---|---|
| x y luego z | 7,5 % | 112 mil |
| al revés | 29 % | 678 mil |

Casi todo es basalto/piedra negra/netherrack de los deltas: los blobs solo sustituyen netherrack, así que el primero que pasa gana. También influyen el nether wart block de las enredaderas y la vegetación, porque el WeightedList recuerda su orden de un chunk a otro.

En Minecraft 1.16.5 pasa lo mismo: el orden depende de por dónde se mueve el jugador. Así que en el juego cada chunk sale con la decoración de 1.16.5 bien hecha, pero el bloque exacto en los bordes no se puede igualar a un mundo Java concreto.

## Vecinos sin cargar
La decoración de un chunk lee y escribe hasta unos 12 bloques en sus vecinos. Al poblar (i, j) solo es seguro que estén cargados los vecinos +x/+z:
- Si un vecino no está cargado, se genera su terreno 1.16.5 en una caché de 8 chunks (unos 260 KB), y las escrituras van ahí.
- Cuando ese chunk se genera de verdad, `provideModernChunk` lo saca de la caché, con las escrituras ya puestas, sin volver a generarlo.
- **Coste:** al andar hacia -x/-z se genera antes el terreno del vecino. No es trabajo extra, salvo que salga de la caché sin llegar a usarse.
- **Pérdida:** si el vecino estaba guardado en disco y no cargado, o sale de la caché, se pierden las escrituras en él. En ese borde puede faltar medio sombrero de hongo, por ejemplo.

## Dump OFF antes/después (lo que faltaba)
`tools/nether1165/off_dump.bat` compila el `ChunkProviderHell.cpp` real con stubs: el de HEAD y el de `9a928986`. Saca terreno + replaceHellBlocks + cuevas de 1.5.2, más el estado del hellRNG, en mundos sin NewFeatures.
- Semillas 12345, 8675309 y -6142165127437406131, 16x16 chunks: **ficheros idénticos**.
- El `populate` de 1.5.2 no se puede ejecutar fuera del juego (necesita el World). En el diff contra 9a928986 no se borra ni se cambia ninguna línea: solo se añade el `if` del principio.

## Compila
ps2-release y xbox-release compilan con el candado puesto. **No lo he probado dentro del juego**: solo compila y pasa el arnés.

## Fase 4: medida de memoria hecha, port PARADO (falta contenido, no memoria)
Arnés nuevo `tools/nether1165/NetherStructDump.java` (jar real 1.16.5). Lista los starts y las piezas de BASTION_REMNANT y RUINED_PORTAL_NETHER (plantilla, posición, rotación, caja). Las plantillas se leen del propio jar. Medido en 128x128 chunks:
- 12345: 27 starts, 1623 piezas.
- 8675309: 27 starts, 1528 piezas.
- -6142165127437406131: 30 starts, 1606 piezas.
- Un bastión llega a 180 piezas.

**Plantillas** (bastion 167 + ruined_portal 13):
- En el jar ocupan 1,04 MB gzip; descomprimidas en NBT, 12,6 MB.
- En formato compacto ocupan 2,9 MB: 8 B por bloque (x, y, z y estado) más la paleta y los NBT de cofres y spawners. Habría que precalcularlo en el pak.
- La más grande es hoglin_stable/air_base: 29.938 bloques, 240 KB compacta y 1,08 MB en NBT.

**Pico PS2**, medido sobre las 3 semillas (`structmem.py`):
- Por chunk, con todas las plantillas distintas de las piezas que lo tocan cargadas a la vez: **482 KB** compactas (18 plantillas, bastión -35,-20). En NBT sin convertir serían 2,1 MB.
- Cargando una plantilla cada vez y liberándola, como hace `TemplateStructurePiece.postProcess` pieza a pieza: **240 KB**.
- Piezas en vuelo: 180 piezas por start, a unos 100 B cada una, son unos 18 KB.
- El ensamblado jigsaw solo necesita el tamaño y los bloques jigsaw de cada plantilla: 642 bloques en total, unos 20 KB.
- Con el pak precalculado, **la memoria cabe** (menos de 0,5 MB de pico). Leyendo el NBT gzip directamente no compensa en PS2: unos 2 MB más zlib.

**Lo que NO cabe sin simplificar** (motivo del parón). El port no tiene:
- Bloques de las plantillas: `lantern` (141), `chain` (54), `blackstone_wall` (72) y `stone_brick_wall` (4), este último también en el ruined portal. `jigsaw` no importa: se convierte en su final_state.
- Mobs de las plantillas de bastion/mobs: piglin, piglin_brute y hoglin. Sin ellos el bastión sale vacío.
- Botín de los cofres (loot tables de 1.16.5): crossbow, spectral_arrow, iron_nugget, lodestone, chain, music_disc_pigstep, piglin_banner_pattern, el encantamiento soul_speed y bell (este en el cofre del ruined portal).

Ponerlos como otro bloque, quitarlos o cambiar el botín sería inventar. No sigo hasta que se decida:
- (a) Añadir antes esos bloques, ítems y mobs (lo de los mobs es grande: IA de piglin/hoglin y trueque).
- (b) Aceptar que falten, documentado.

El ruined portal nether es mucho más corto: solo le falta `stone_brick_wall` (4 bloques), más `bell` en el botín. Podría ir primero si se añaden esas dos cosas.

Además: en 1.16 el bastión y la fortaleza comparten regiones (spacing 27, separation 4; es bastión si nextInt(5) >= 2), pero aquí la fortaleza es la de 1.5.2. Pueden solaparse en el mismo sitio. Para evitarlo habría que portar también la elección de la región, lo que quita fortalezas de 1.5.2 (con OFF no cambia nada).

## Riesgos
- `Math.sin`/`cos`/`pow` de Java son intrínsecos de HotSpot y yo uso fdlibm. En 512x512 x 3 semillas no ha salido ninguna diferencia, pero en teoría podría fallar 1 ulp en algún caso raro.
- La luz se toma como 0 en FEATURES, así que las setas pueden salir encima del techo de bedrock. En vanilla también salen.
- El coste en PS2 dentro del juego está sin medir: lectura/escritura por World, iluminación y la caché de vecinos.

## Fase 4, paso 1: bloques de 1.16.5 (opción A del usuario)
Bloques nuevos de NewFeatures (ids 919-923), añadidos al final para que no se mueva ningún id:
- **lantern** y **soul_lantern**: clase `Lantern`. La soul lantern pasa de sprite cruzado (lo de erluza) al modelo de verdad.
  - Modelos `template_lantern` / `template_hanging_lantern`.
  - HANGING en el bit 0.
  - canSurvive con `canSupportCenter`: no se cuelga de una puerta de valla.
  - Colocación por `getNearestLookingDirections`: primero la cara clicada y luego hacia dónde mira el jugador.
  - Se rompe al quitarle el apoyo. Pistón: DESTROY.
  - Luz 15 y 10. Material METAL: necesita pico.
- **chain**: clase `ChainBlock`, con el eje en meta (0 y, 1 x, 2 z) y el modelo `chain.json` girado como el blockstate.
- **blackstone_wall** y **stone_brick_wall**: clase `WallBlock`.
  - El estado se calcula a partir de los vecinos: no cabe en 4 bits de meta (up + 4 lados de 3 valores).
  - Reglas: `connectsTo` (tag WALLS, IronBars, puerta de valla por eje, cara sturdy, excepciones de hojas y calabazas), lados LOW/TALL según la cara de abajo del bloque de encima, y `shouldRaisePost` (incluido el tag WALL_POST_OVERRIDE).
  - Colisión de 24 de alto. Contorno: 16 el poste, 14 los lados bajos.
  - Modelos post/side/side_tall y `wall_inventory`.
  - Los muros 1.5.2 y los paneles/barrotes se unen a ellos (solo afecta a mundos NewFeatures).
- **lodestone**: un cubo cube_column, HEAVY_METAL (= anvil), dureza 3,5.

Texturas de `mcp-diff/src1165/assets` en los dos casos:
- **Bloques**: lantern, soul_lantern, chain, lodestone.
- **Ítems** (item/generated): lantern, soul_lantern, chain.

El stone_brick_wall usa la textura de ladrillo de piedra del port, igual que los ladrillos de las mismas plantillas.

Código: `NewFeature1165Blocks.h/.cpp` (bloques y formas de 1.16.5: caras de VoxelShape, SupportType FULL/CENTER, estado del muro). También se tocaron:
- `RenderBlocks`: tipos 60/61/62 y un emisor de elementos de modelo con el orden de FaceBakery.
- `NewFeatures.cpp`: kinds 15/16/17 y materiales 6/7.
- `make_newfeatures_pak.py`.

Límites, dichos tal cual:
- **No hay waterlogged**: 1.5.2 no tiene estado de fluido dentro de un bloque. Ninguna plantilla del bastión ni del ruined portal lleva agua.
- **Sonidos**: SoundType LANTERN/CHAIN/LODESTONE no tienen fichero en 1.5.2 y he puesto el paso de metal. Los originales están en el índice de assets de Mojang, fuera del jar; habría que bajarlos y, en PS2, pasarlos a .adp.
- **Formas de los bloques 1.5.2 vecinos**: se usa la caja con la que colisiona el port. Por ejemplo, una valla de 1.5.2 es una sola caja, no el poste más los brazos de 1.16. Esto solo cambia que un muro salga LOW o TALL junto a esos bloques raros.
- **Lodestone**: solo el bloque. La brújula de lodestone (NBT LodestonePos y la aguja apuntando) va con los objetos del paso 2.
- **bell NO hecha. Es grande**:
  - BellBlock: 4 attachments x 4 facings, se toca con jugador/proyectil/redstone.
  - BellBlockEntity con animación y tick.
  - BellRenderer con su BellModel (otro tile entity renderer).
  - El sonido block.bell.use, que tampoco está.
  - Solo sale en el botín del cofre del ruined portal. Propongo hacerla aparte, después de los mobs.

**Compila**: ps2-release y xbox-release, con el candado. **Probado en el juego: NO**. El usuario estaba probando el ELF de la fase 3 y no he usado el emulador.


## Fase 4, paso 2 (empezado): sonidos de 1.16.5
`tools/nether1165/sounds_1165.py` baja de `resources.download.minecraft.net`, con el índice 1.16 de 1.16.5.json, solo los sonidos que hacen falta, y comprueba el SHA-1 de cada uno:
- lantern, chain, lodestone, bell y soul_sand;
- crossbow y soulspeed;
- piglin, piglin_brute y hoglin;
- pigstep y `sounds.json`.

Son 178 ficheros y 11 MB, guardados en `mcp-diff/v1165/sounds`. El script los deja así:
- **OGG** en `data/resources/newsound/<ruta 1.16>` (Xbox/PC). Pigstep va en `streaming/pigstep.ogg`.
- **ADP** en `bin/ps2/usb/MCBETA/data/resources/newsound/...` (mono 22050 Hz, adpenc, como `scripts/ogg to adp`). Pigstep va en `streaming/pigstep.pcm` (s16le estéreo 22050, como los demás discos).
- Regenera `resources.manifest` de PS2 (509 ficheros).

Falta la capa de **eventos de sonido de 1.16.5**. En 1.16 un evento no es una carpeta: `block.lantern.step` suena con los break, y cada entrada tiene su propio volumen, pitch y peso (`sounds.json`). Hace falta una tabla generada desde `sounds.json` y una llamada que reproduzca un fichero concreto con ese volumen y pitch. Sin ella, los bloques del paso 1 siguen con el paso de metal.

Bloqueos de piglin_banner_pattern (objeto sin uso: no hay estandartes) y del contorno de spectral_arrow (al final): decididos por el coordinador.

### Paso 2, hecho (06-12, noche)
Commits en `wt-152-ps2`, rama `port152-erluza-0612`:
- `228cbaaa` **Eventos de sonido 1.16.5**. `sounds_1165.py` genera `SoundEvents1165Data.h` desde `sounds.json` (solo los eventos usados) y deja los ficheros 1.16.5 en `resources/sound1165/<ruta 1.16>` (OGG Xbox, ADP PS2), sin mezclarlos con los pools de 1.5.2. Incluye los que un evento toma de carpetas viejas (`dig/stone`, `step/stone`, `random/bowhit`): el `newsound/step/stone1` del port no es el de 1.16.5. Cada plataforma resuelve primero el evento: elección por peso (`WeighedSoundEvents.getSound`), volumen y pitch por entrada, pitch 0,5..2 y alcance `max(vol,1)*attenuation_distance` (`SoundEngine.play`). PS2 sigue sin pitch, como todo su sonido. `StepSound` tiene hit/fall (en 1.5.2 = paso); `ItemBlock` vuelve a usar `getPlaceSound` como 1.5.2. Linterna, cadena, magnetita y tierra de almas usan sus SoundType reales.
- `fa4afe80` **iron_nugget** (ítem 2353) con sus recetas 1.16.5 (lingote<->9 pepitas, fundir herramientas/armadura de hierro y cota de malla, 0,1 xp; no hay armadura de caballo). **soul_speed** (id 80 del port): muy raro, botas, I-III, de tesoro (nunca en la mesa), fuera de la lista 1.5.2 de libros al azar/bibliotecarios. Velocidad ADDITION 0,03*(1+nivel*0,35) al cambiar de bloque y al aterrizar, se suma antes del sprint; 4 % de desgaste de botas; sin frenado de la arena de almas; partícula SOUL (11 fotogramas, capa 7 de efectos) y `particle.soul_escape`.
- `5eb01ade` **music_disc_pigstep** (ítem 2354): comparador 13, «Lena Raine - Pigstep», raro, pestaña Varios; suena `streaming/pigstep`.
- `6344b79b` **spectral_arrow** (ítem 2355, entidad "SpectralArrow" 24): Brillo 200 ticks al dar, estela INSTANT_EFFECT, NBT Duration, se recoge como sí misma; receta 4 polvo de piedra luminosa + flecha -> 2. El arco usa la primera flecha o flecha espectral (Player.getProjectile); Infinidad no la ahorra. Dispensador 1.1/6. Efecto **Brillo** (poción 24) con su icono 18x18 en el atlas NF (0,224) y textura de entidad 1.16.5. **Sin el contorno a través de paredes** (decidido).
- `c6752a44` **crossbow** (ítem 2356, durabilidad 326, receta 1.16.5): carga manteniendo usar (25 ticks, Carga rápida -5 por nivel), se carga al soltar (NBT Charged/ChargedProjectiles), dispara con el siguiente uso a 3.15 con crítico, sonidos de carga/disparo/impacto 1.16.5. Encantamientos ids 81 Carga rápida, 82 Multidisparo (+2 flechas a -10/+10°, solo recogibles en creativo), 83 Perforación (PierceLevel y el bucle de AbstractArrow); Multidisparo y Perforación incompatibles; la mesa da también Irrompibilidad. Iconos de carga/cargada, posturas CROSSBOW_CHARGE/HOLD y transformaciones de mano en 1ª y 3ª persona (ItemInHandRenderer, ItemInHandLayer, crossbow.json). Ganchos nuevos en Item: onUsingItemTick y useOnRelease.

**No hecho, a propósito:** cargar **cohetes** en la ballesta. 1.16.5 solo los toma de las manos (getHeldProjectile, mano secundaria primero) y el port no tiene mano secundaria; del inventario solo carga flechas (ARROW_ONLY). El icono crossbow_firework está en el atlas pero nunca se usa.
Paso 3 (mobs) NO empezado.

Hay que copiar a la consola el `newfeatures.pak` nuevo (raíz de wt-152-ps2) y `data/resources/sound1165` (Xbox) / `bin/ps2/usb/MCBETA/data/resources/sound1165` + `resources.manifest` (PS2). Si el `assets.pak` de PS2 lleva `resources/`, hay que regenerarlo para que entren.

Sin probar en el juego: todo compila (ps2-release y xbox-release), nada se ha oído ni visto en consola/emulador.
Los libros de los encantamientos 1.16.5 y las recetas nuevas solo salen en mundos NewFeatures.

## Paso 3, plan (mobs: piglin, piglin_brute, hoglin, zoglin)

### Fuente
Las clases de entidad e IA de 1.16.5 no estaban descompiladas. Las saco del `mc1165-named.jar` con vineflower a `mcp-diff/src1165c` (965 clases: `world/entity/**`, `client/model`, `client/renderer/entity`, tags, loot).

### Qué hay que portar (1.16.5, líneas Java)
- **Entidades**: Piglin 463, AbstractPiglin 137, PiglinBrute 163, Hoglin 377, HoglinBase 46, Zoglin 325. IA: PiglinAi 808, PiglinBruteAi 158, HoglinAi 252, y 6 behaviors propios de piglin (~200).
- **Brain**: Brain 484, Behavior 102, GateBehavior/RunOne 120, WeightedList 105, ExpirableValue, MemoryModuleType (solo las ~45 memorias que usan estos 4 mobs) y Activity (CORE, IDLE, FIGHT, AVOID, ADMIRE_ITEM, CELEBRATE, RIDE).
- **Sensores** (~400): NearestLivingEntities, NearestPlayers, NearestItems, HurtBy, Adult, PiglinSpecific, PiglinBruteSpecific y HoglinSpecific. Sensor.scanRate (20) y el `RANDOM` estático del desfase inicial.
- **Behaviors genéricos** (34 clases, ~2000 líneas): LookAtTargetSink, MoveToTargetSink, InteractWithDoor, CopyMemoryWithExpiry, StartAttacking, StopAttackingIfTargetInvalid, MeleeAttack, CrossbowAttack, BackUpIfTooClose, SetWalkTargetFromAttackTargetIfTargetOutOfReach, SetWalkTargetAwayFrom, SetEntityLookTarget, SetLookAndInteract, SetWalkTargetFromLookTarget, InteractWith, RandomStroll, DoNothing, RunIf, RunOne, RunSometimes, EraseMemoryIf, GoToWantedItem, GoToCelebrateLocation, StartCelebratingIfTargetDead, StopBeingAngryIfTargetDead, Mount, DismountOrSkipMounting, AnimalMakeLove, BabyFollowAdult, BecomePassiveIfMemoryPresent, StrollToPoi y StrollAroundPoi (brute, memoria HOME). Más BehaviorUtils y RandomPos.
- **Cliente**: PiglinModel (PlayerModel con orejas, 64x64), HoglinModel (128x64, el mismo para zoglin), los renderers, la capa de armadura (HumanoidArmorLayer 0.5/1.02) y los objetos en las dos manos.
- Texturas `entity/piglin/{piglin,piglin_brute}.png`, `entity/hoglin/{hoglin,zoglin}.png` al pak. Sonidos `entity.piglin.*`, `entity.piglin_brute.*`, `entity.hoglin.*` y `entity.zoglin.*` a la capa de sonido (los de zoglin se bajan con el mismo script).

### Cómo va en este motor
La IA 1.5.2 (EntityAITasks) no se toca. Estos mobs devuelven `isAIEnabled() = true` y en `updateAITasks` hacen lo que hace 1.16.5 en `customServerAiStep`: `brain.tick` y después `XxxAi.updateActivity`. El Brain es un port directo, no una traducción a EntityAITasks:
- **Memorias**: un array fijo indexado por el enum (sin HashMap). Cada hueco guarda: registrada, presente, ttl (int64; Long.MAX = no caduca) y el valor. Los valores pueden ser bool/int/long, una posición, la id de una entidad o una lista de ids.
- **Entidades en memoria**: guardo la id y la resuelvo con `World::getEntityByID`. Java guarda la referencia. Si la entidad ya no está en el mundo, se trata como «muerta» (`!isAlive`), que es lo que miran los behaviors.
- **Activities**: un enum. Los behaviors van en una lista ordenada por (prioridad, orden de alta). Así se reproduce el orden de `TreeMap<prioridad>` + `LinkedHashSet` del Java. El core es 0..8 y el resto 10+, así que no se pisan.
- **Behaviors**: clases C++ con la misma máquina de estados (STOPPED/RUNNING, endTimestamp, min/maxDuration, `entity.getRandom()`). Cada mob tiene sus propias instancias, como en Java.
- **Sensores**: igual que en Java (scanRate 20, desfase inicial con un Random estático).
- **Tiempo**: `level.getGameTime()` = `world->getTotalWorldTime()`.

### Lo que el motor no tiene y cómo lo cubro (sin inventar)
- **Mano secundaria**: el piglin lleva un hueco `offhand` propio y un inventario de 8 (SimpleContainer). También tiene 4 huecos de armadura y la mano principal. El motor no da equipamiento a los mobs, así que estos 4 lo llevan dentro y se guarda en NBT (HandItems, ArmorItems, Inventory) como en 1.16.5.
- **Pathfinding**: se usa el `PathNavigate` del port, que es el de 1.2.5/1.5.2. `navigation.createPath(pos, 0)` pasa a `getPathToXYZ`, y `path.canReach()` pasa a «el último nodo es el bloque destino». El nodo evaluador de 1.16 (WalkNodeEvaluator) no se porta, porque cambiaría a todos los mobs del juego.
- **UUID**: el motor no tiene UUID de entidad. ANGRY_AT se guarda en NBT solo si el objetivo es un jugador, por su nombre. Si es otra entidad, la ira se pierde al recargar.
- **Gamerule universalAnger**: 1.5.2 no la tiene. Vale `false`, que es el valor por defecto de 1.16.5.
- **Piglin zombificado**: en 1.16.5 es el zombie pigman renombrado. La conversión del piglin (y la memoria NEAREST_VISIBLE_ZOMBIFIED) usa el `EntityPigZombie` de 1.5.2. Su IA y su modelo siguen siendo los de 1.5.2, y la espada de oro fija no copia el equipo del piglin (Mob.convertTo sí lo copia). Lo dejo dicho como límite.
- **Zoglin**: se porta entero, porque hace falta para zombificar al hoglin.
- **Atributos**: 1.5.2 no los tiene. Pongo los valores base de 1.16.5 (vida, velocidad, daño, knockback, follow range) como constantes de cada clase. La velocidad de 1.16.5 es `modificador × MOVEMENT_SPEED`, y en este motor el speed del navegador es lo mismo (fricción 0,216/f³ = 0,16277/(f·0,91)³). La vida es int en 1.5.2: 16/50/40/40 son enteros. El knockback resistance del hoglin y el brute (0,6/0,6) y el knockback de ataque del hoglin (1,0) se ponen a mano en `knockBack`.
- **Trueque**: la tabla `piglin_bartering` está en código con los mismos pesos y cantidades: libro y botas de hierro con soul_speed (enchant_randomly), pociones y splash de resistencia al fuego, botella de agua, iron_nugget, ender pearl, cuerda, cuarzo, obsidiana, obsidiana llorosa, fire charge, cuero, arena de almas, ladrillo del nether, spectral_arrow, grava y blackstone. Si al implementarlo falta alguno, lo apunto y no lo sustituyo.

### Memoria y código (estimación, a confirmar al compilar)
- **Por piglin**: unos 45 huecos de memoria × 24 B ≈ 1,1 KB, unos 55 objetos behavior (con los hijos de RunOne) × ~40 B ≈ 2,2 KB, 5 sensores, inventario y equipo ≈ 0,3 KB. En total unos 4 KB más que un mob 1.5.2.
- **Hoglin**: ~2 KB. **Zoglin**: ~1,5 KB.
- Con el tope de 70 monstruos del mundo serían unos 280 KB en el peor caso. Cabe en PS2.
- **Código**: unas 7-9 mil líneas C++, que son unos 300-450 KB de .text en PS2. El ELF ocupa ahora 10,0 MB cargado, sobre 32 MB.

### Orden de trabajo (un commit por pieza)
1. Brain + sensores + behaviors genéricos.
2. Hoglin: IA, modelo, render, sonidos, cría con crimson fungus, repelentes, botín y zombificación (necesita el Zoglin).
3. Zoglin.
4. Piglin: IA completa, trueque, oro, ballesta, zombificación, botín y equipo de spawn.
5. Piglin brute.
6. Spawns en BiomeGenNether1165 (crimson: piglin 5 (2-4) y hoglin 9 (3-4); wastes: piglin 15 (4-4); los pesos exactos los saco de VanillaBiomes), huevos (existen en 1.5.2 con EntityEggInfo) y la ira por cofres y bloques de oro.

Todo solo en mundos NewFeatures (spawn, huevos y conversiones). Las ids de entidad nuevas van después de las existentes, sin mover ninguna.

## Paso 3, estado (06-12, subagente Claude)

### Hecho (en wt-152-ps2, rama port152-erluza-0612)
- **Brain de 1.16.5** (`Brain1165.h/.cpp`): memorias en array, Behavior, RunOne/WeightedList, Sensor, activities y helpers (BehaviorUtils, RandomPos, findClosestMatch). Las entidades en memoria se guardan por id con una caché **por World** (`B1165::Refs`). El cliente y el servidor integrado repiten ids, así que la caché no puede ser global. `World::destroyEntity` la limpia (`forget`) y `~World` la borra entera (`clear(this)`).
- **Behaviors genéricos** (`Behaviors1165.h/.cpp`): los 34 de la lista y los sensores NearestLiving, Player, NearestItem, HurtBy y Adult.
- **Comunes** (`Mob1165.h/.cpp`):
  - HoglinBase.hurtAndThrowTarget y throwTarget, con el `yRot` en radianes, como en Mojang;
  - LivingEntity.knockback con KNOCKBACK_RESISTANCE (0,6 del hoglin y el zoglin; 0,1 por pieza de netherita en el jugador);
  - Mob.serverAiStep;
  - las funciones de loot (set_count uniform, looting_enchant, furnace_smelt);
  - Mob.convertTo;
  - el tag hoglin_repellents.
- **Hoglin** (`EntityHoglin`):
  - HoglinAi completa con HoglinSpecificSensor;
  - cría con hongo carmesí (AnimalMakeLove 325 ticks, cría a los 275+0..49, xp 1..7, persistente). Darle hongo a una cría la hace crecer (ageUp + forcedAge);
  - repelentes: hongo distorsionado, portal y respawn anchor. Con uno cerca se vuelve pasivo 200 ticks y se aleja;
  - huye cuando los piglins son más que los hoglins;
  - ataque 6 (bebé 0,5) con lanzamiento;
  - spawn: no aparece sobre nether_wart_block ni en sitios con walk target negativo. Sin regla de luz. 20 % bebé, y 5 % a partir del 2.º del grupo;
  - persistencia (PersistenceRequired);
  - zombificación a los 300 ticks fuera del Nether: zoglin con náusea 200 y sonido converted_to_zombified;
  - botín de la tabla hoglin.json: chuleta 2-4 (asada si arde) + saqueo, y cuero 0-1 + saqueo;
  - xp 5 (bebé 3, que también suelta xp);
  - sonidos según la activity;
  - modelo HoglinModel 128x64 (AgeableListModel 1.9/2/24) y tiembla mientras se convierte.
- **Zoglin** (`EntityZoglin`): IA propia (ataca a cualquier vivo menos zoglin y creeper), no muerto, inmune al fuego, bebé por DataWatcher (tamaño ×0,5), botín de carne podrida 1-3 + saqueo, xp 5 y sus sonidos.
- **Registro**: EntityList 107 Hoglin (huevo 13004373/6251620) y 108 Zoglin (13004373/15132390), con SPAWN_REG y RenderManager. Crimson forest: hoglin 9 (3-4), detrás del pigman como en VanillaBiomes. Los huevos 107..110 solo salen y solo funcionan en mundos NewFeatures (`ItemMonsterPlacer`). Nombres en/es de en_us/es_es 1.16.5.
- **Texturas** hoglin, zoglin, piglin y piglin_brute metidas en `newfeatures.pak` (`assets/entity/*.png`), regenerado. **Sonidos** entity.hoglin.*, zoglin.*, piglin.* y piglin_brute.* en `sounds_1165.py`: 59 eventos, bajados y pasados a .adp.
- **Motor** (sin cambiar el comportamiento de lo que ya había):
  - `EntityLiving::shouldDropExperience()`, virtual, por defecto !isChild;
  - `EntityAnimal::setInLove/getInLove`;
  - `SpawnerAnimals::spawnGroupIndex`, que hace de AgableMobGroupData.groupSize por grupo.

### Diferencias que impone el motor
- **Vida int**: el daño float se redondea al medio corazón más cercano (`damageToInt`). El hoglin bebé hace 0,5 en 1.16.5 y aquí 1.
- **Un solo World en SP**: las partículas de corazones salen con el `rand` del mob (en Java las pinta el cliente con su propio random).
- **FOLLOW_RANGE**: el bonus aleatorio de Mob.finalizeSpawn no se aplica, porque el PathNavigate del port tiene rango fijo de 16.
- **Saqueo**: solo cuenta el del jugador (el port no calcula looting de mobs).

### Pendiente (actualizado 07-12, ver abajo)
- Strider (ver «Paso 3, cierre»).

## Paso 3, cierre (07-12, subagente Claude)

Commits en `port152-erluza-0612` (wt-152-ps2). ps2-release y xbox-release compilan después de cada uno. **Nada probado en juego** (ni xemu ni PCSX2).

- `acda86b3` Brain 1.16.5, hoglin y zoglin. Único arreglo al compilar: en `EntityHoglin.cpp` el helper `setAttackTarget` chocaba con el miembro `EntityLiving::setAttackTarget`, renombrado a `brainSetAttackTarget`.
- `3abad81d` Piglin y piglin bruto.
- `f003e66e` Esqueletos wither solo de la fortaleza en el Nether 1.16.5.

### Piglin y bruto (`3abad81d`)
- `EntityPiglin.h/.cpp`:
  - AbstractPiglin, Piglin y PiglinAi completos. PiglinAi incluye los 6 behaviors propios, PiglinSpecificSensor (`EntityPiglin.cpp:1025`) y makeBrain (`:1159`);
  - trueque con la tabla piglin_bartering, 18 entradas, peso total 459 (`:531`);
  - admirar oro, recoger objetos (`:1508`), inventario de 8 y comer cerdo;
  - cazar hoglins, bailar tras matar uno, crías montadas en hoglins y huida de zombificados y de fuego/antorcha/farol de almas;
  - ira por cofre, cofre de ender o cofre en vagoneta (`BlockChest.cpp:317`, `BlockEnderChest.cpp:60`, `EntityMinecart.cpp:1018`);
  - ira por romper bloques guardados: oro, menas de oro, gilded blackstone y cofres (`PlayerController.cpp:50` → `EntityPiglin.cpp:846`);
  - spawn: 20 % bebé; el adulto lleva ballesta o espada de oro al 50 %, cada pieza de armadura de oro al 10 % y encantamientos con getSpecialMultiplier (`:161`, `:1871`).
- `EntityPiglinBrute.cpp`: PiglinBruteAi y PiglinBruteSpecificSensor, con hacha de oro, HOME, vida 50, daño 7 y xp 20 + equipo.
- `ItemCrossbow.cpp:416-485`: la ballesta para mobs. Carga y suena igual que la del jugador y dispara con los cuaterniones de Mojang (CrossbowAttackMob). CrossbowAttack espera `getChargeDuration` (Quick Charge).
- `ModelPiglin.h/.cpp`: PiglinModel con orejas animadas y el setupAnim de HumanoidModel 1.16.5 en lugar del de ModelBiped 1.5.2. Poses: baile, arma en alto, ballesta (sujetar y cargar) y admirar. La armadura copia la pose (copyPropertiesTo, escalas 0,5/1,02).
- `RenderPiglin.h/.cpp`: textura de newfeatures.pak, capa de armadura, objetos en las dos manos y tiembla al convertirse.
- Registro: EntityList 109 Piglin (huevo 10051392/16380836) y 110 PiglinBrute (5843472/16380836), SPAWN_REG y RenderManager (`EntityList.cpp:268`). Spawns: crimson 5 (3-4) y wastes 15 (4-4) (`BiomeGenNether1165.cpp:54/78`). El bruto solo sale de huevo, porque no hay bastión.

### Esqueletos wither (`f003e66e`)
- `EntitySkeleton.cpp:123`: en el Nether de un mundo NewFeatures se quita el 80 % de esqueleto→wither. En 1.16.5 son tipos distintos, así que ya no salen wither en el valle de almas. El wither de la fortaleza lleva espada de piedra.
- `ChunkProviderHell.cpp:912`: lista FORTRESS_ENEMIES de 1.16.5: blaze 10 (2-3), pigman 5 (4-4), wither 8 (5-5), esqueleto 2 (5-5) y magma 3 (4-4).
  - Se usa sobre ladrillo del Nether dentro de la caja del start de la fortaleza (`MapGenStructure::isInsideStructureStart`, `MapGenStructure.cpp:238`) o dentro de una pieza, como hace NaturalSpawner.
  - El wither es la clave `WitherSkeletonSpawn1165` (`EntitySkeleton.h`), cuya fábrica crea un EntitySkeleton tipo 1.
- Valle de almas: esqueleto 20 (5-5), ghast 50 (4-4) y enderman 1 (4-4), como antes.
- Sin NewFeatures no cambia nada: lista 1.5.2 de MapGenNetherBridge y el 80 %.

### Diferencias que impone el motor (piglins)
- **Equipo**: el EntityLiving del port no tiene equipo. AbstractPiglin lleva 2 manos y 4 de armadura con probabilidad de soltar, y lo guarda como HandItems, ArmorItems y *DropChances.
- **Daño**:
  - se usa el ATTACK_DAMAGE de 1.16.5 (espada 3+tier, hacha 6/7/6/5/6/5+tier...), no el de 1.5.2;
  - los encantamientos de daño se calculan con las fórmulas de 1.16.5;
  - el resultado se redondea a vida entera.
- **ANGRY_AT**:
  - 1.16.5 lo guarda por UUID; aquí se guarda por nombre del jugador y se resuelve cuando el jugador vuelve al mundo;
  - HUNTED_RECENTLY se guarda con su tiempo (`Brain::ttlOf`).
- **Zombificación**: el resultado es el pigman de 1.5.2.
  - El equipo garantizado se suelta en vez de copiarse.
  - Náusea 200 y sonido converted_to_zombified.
- **Simplificaciones**:
  - siempre diestro;
  - sin el bonus de FOLLOW_RANGE;
  - sin sonido de equipar armadura (no está en el set de sonidos);
  - sin campana, armadura de caballo de oro, barril ni shulker en los tags (no existen);
  - getSpecialMultiplier con inhabitedTime 0.
- **Objetos en la mano**: la ballesta usa thirdperson_righthand de crossbow.json. El resto usa las transformaciones de RenderBiped 1.5.2, y la mano izquierda es la derecha en espejo.
- **Swing**: los mobs de 1.5.2 no hacen el gesto de golpear, así que AbstractPiglin lleva el suyo (duración 6) en onLivingUpdate.
- `ItemSword`/`ItemTool`: se añade `getToolMaterial()` (antes era privado).

### Falta / sin hacer
- **Strider**: NO hecho (decisión: fuera). Necesita andar sobre lava (fluido como suelo), silla y control con caña con hongo distorsionado (no existe), frío/calor y su modelo. Es un trabajo aparte. El valle de almas va sin él, como antes.
- **Bastión** (fase 4): sin hacer. El bruto no sale de forma natural.
- **Sin probar en juego.** Conviene mirar:
  - el trueque (tirar oro o dárselo con la mano);
  - la ira al abrir un cofre;
  - la ballesta: carga y disparo;
  - la pose al admirar y las orejas;
  - la armadura de oro;
  - el spawn en crimson y wastes;
  - que no salgan wither en el valle de almas y sí en la fortaleza;
  - la memoria en PS2 con varios piglins: cada uno tiene Brain y unos 10 behaviors.
