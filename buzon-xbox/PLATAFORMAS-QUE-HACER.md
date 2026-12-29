# Qué hay que rehacer en cada consola (22-11-2026)

Todo el juego es el mismo C++ para todas las plataformas. Lo de jugabilidad (1.5.2, mods, arreglos) sirve en todas;
lo que toca **red, mando, dibujado, memoria y almacenamiento** hay que hacerlo para cada consola.
Página de estado: `ESTADO-OPTICRAFT.html`. Ramas: `ESTADO-ACTUAL.md`.

## 26-12 Qué falta pasar entre versiones
| Cambio | 1.7.10 | 1.6.4 | 1.5.2 | 1.2.5 | PS2 1.5.2 |
|---|---|---|---|---|---|
| Trozos sin dibujar (fortaleza) | en Xbox | en Xbox | en Xbox | en Xbox | usa otro código, mirarlo |
| Rayas claras entre bloques | en Xbox | en Xbox | en Xbox | en Xbox | mirarlo |
| Agua, lava y grava (cola de ticks) | en Xbox | en Xbox | en Xbox | en Xbox | escrito, sin compilar |
| Liberar texturas del mundo al salir | en Xbox | en Xbox | en Xbox | en Xbox | mirarlo |
| Memoria de la generación al salir (IntCache) | en Xbox | en Xbox (247) | en igualada-mem, falta aclarar el End (250) | en opti30-mem, falta comparar el End (250) | mirarlo |
| Pausa, autoguardado y decoración (243) | en Xbox | falta | falta | falta | falta, hay que adaptarlo |
| Código de servidores fuera de memoria (244) | en Xbox | falta | falta | falta | no aplica |
| Shader: luz, viento, olas (241) | en Xbox | falta | falta | falta | por estudiar |
| Sol difuminado sin estrella y viento lento (241) | en Xbox | falta | falta | falta | por estudiar |
| Barco moderno (225) | en Xbox | en Xbox | falta decidir | falta decidir | falta decidir |
| Texturas animadas más ligeras (e43095b5) | falta | en Xbox, por confirmar | mirarlo | mirarlo | no aplica |
| Generación y decoración más rápidas (242) | en Xbox, confirmado | hecho 1b69a425, falta subir | falta | falta | mirarlo |
| Chat mal formado cuelga la red (245) | hecho, entra en la próxima | en Xbox | en Xbox | en Xbox | no tiene ese código |
| Protocolo propio de la 1.7.10 (5) (245) | en marcha, paso 8 de 9 | no aplica (usa 78) | no aplica (usa 61) | no aplica (usa 29) | no aplica |
| Cofre doble y mapa de tile entities (250) | port1710-mem, sin revisar | port164-mem, sin revisar | igualada-mem, sin revisar | opti30-mem, sin revisar | mirarlo |
| Caída si te echan con un cofre abierto (701e1a66) | port1710-net | pasándolo | pasándolo | pasándolo | mirarlo |
| Límite de tiempo al conectar | falta | falta | falta | falta | falta |
| Objetos que tumban la conexión en servidores 1.2.5 o anteriores | en Xbox | falta | mirarlo | no aplica | mirarlo |

## PS2 pendiente de la Xbox (10-12)
- Pasar a PS2: bastiones/portales en ruinas (781e972c 3279d030 171ca47d), strider (a641d724), bajar montura con agachar + cámara strider (4d67d0f9), sonido lento cada 30 s (d9438715, solo si aplica al audio .adp), lava sin vecinos sin cargar + 1 guardado de chunk por tick (1000c23c). ELF 758a0bb3 aún sin copiar a la USB.
- (17-12, buzon 220) `RenderGlobal::markRenderersInRange`: en Xbox ya no marca el renderer que le toca por la vuelta del módulo (columnas lejanas ensuciaban el terreno cercano). La rama PS2/Wii del mismo bucle sigue igual: portar y medir en PCSX2 (1.6.4 b2812e10).

## Xbox clásica (64 MB, 733 MHz, D3D8) — la principal
- **Ramas buenas**: 1.2.5 `opti30-erluza` (`wt-opti30`), 1.5.2 `port152-erluza` (`wt-152-rend`) + integración
  `port152-int` (1.5.2 con los mods). Todo se compila en `wt-build-152` / `wt-build-125` con `build88.ps1`.
- **Hecho y en consola**: 1.5.2 (plan 69 filas 1–9 y casi todo lo demás), mods (catálogo, minimapa Rei+Xaero, X-Ray,
  luces dinámicas, Herobrine de tkelly, ChocoCraft, localizadores, TMI, info de servidores), skins por usuario
  (HTTP plano a minotar + DNS de respaldo 8.8.8.8/1.1.1.1 + HTTPS relajado con mbedTLS, como la Classic Xbox Store), texturas `.zip` y conversor de packs en el PC.
- **En marcha**: superplano/marcador/combate (105), bloques/mobs/inventario/pantalla (108), skins con relieve 3D
  como la 1.8 (107). **Falta**: Nether con cuevas de 1.5.2 (fila 16), portal del End 4 capas por pasada (idea),
  historial de skins (solo con programa en el PC). Después: 1.6.4 (ya descompilada con su OptiFine) y 1.7.10 (techo).

## PS2 (32 MB, EE 294 MHz, GS 4 MB VRAM) — informe completo: `106-INFORME-agy-auditoria-ps2.md`
- **Compila**: las dos versiones enlazan para PS2 con 2 arreglos triviales (ramas `opti30-ps2` `15baefb`,
  `port152-ps2` `59a05b5`). ELF 1.2.5 6,76 MB, 1.5.2 7,54 MB.
- **Viable**: 1.2.5 con margen (~6–8 MB libres jugando); 1.5.2 sí, con recortes (~4,5–6,5 MB libres).
- **Rehacer para PS2** (pasos del informe, en orden):
  1. Arranque limpio 1.2.5: icono de guardado en `data/`, `ps2_draw_2d_flush_pending()` antes del personaje
     animado, `clearEntityReferences` al salir el J2 en `Ps2SplitScreen.cpp`.
  2. Iconos/pistas del DualShock en los menús nuevos (catálogo, minimapa, Herobrine, chocobo) y combos del minimapa.
  3. Minimapa sin el pico de 384 KB (`ps2_palettize_ct16`): sub-imagen / CT16 y refresco cada ≥10 ticks; luces
     dinámicas a 6 fuentes cada 6 ticks.
  4. X-Ray en el mallado PS2 (`Ps2GreedyMesh`, `WorldRendererPs2`).
  5. Texturas `.zip` en USB con tope 16x (256 px), miniaturas pequeñas.
  6. Skins: liberar texturas de la rueda (VRAM, 256 texturas máx.), guardar en USB; red: `httpGetUrl` en
     `JavaNetwork_ps2.cpp` + DNS de respaldo, solo desde el menú principal. HTTPS: mbedTLS ya existe para PS2
     (fork ramide1); traer `XboxTls` como `Ps2Tls` sobre `Ps2Socket` (RAM: ~60 KB por conexión).
  7. 1.5.2: revisar los 27 bloques nuevos en el mallado/VU1 y aplicar recortes de RAM; medir en PCSX2 y PS2 real.
- **No viable en PS2**: 720p, packs 32x o más, autoguardado cada minuto en Memory Card (congela), pantalla partida
  en mundos infinitos, carga de chunks en segundo plano.

## PS3 (256 MB + 256 MB VRAM, Cell) — la lleva otro chat
- SDK 3.70 listo en `Minecraft en xboox clasico\ps3` (memoria `ps3-sdk`, skill `ps3`).
- Por potencia podría ir más allá de la 1.7.10 (1.8–1.12 razonable con el MCP; desde 1.14 Mojang publica sus mapeos).
- **Pendiente**: una auditoría como la de PS2 cuando su port esté al día (red, mando, dibujado RSX, memoria).

## Wii / 3DS / PSP / PC
- Vienen del proyecto original (OptiJuegos/erluza/ramide1); no los tocamos. Lo nuevo compila en PC; en Wii/3DS/PSP
  habría que hacer una auditoría como la de PS2 si algún día se quiere.

## 26-11 noche: primera PS2 de la 1.5.2 actual (wt-build-152, sin probar)
- Compila con `ps2-release` (cmake de VS + junction `wt-build-152\psdevwindows` → psdevwindows común). Arreglos:
  ternario jstring en GuiSearchSkin, `#include "Minecraft.h"` en la rama no-Xbox de GuiTexturePackDownload, stub
  `JavaNetwork::httpGetUrl` en JavaNetwork_ps2.cpp (el de la auditoría 106). ELF 7,67 MB, load_memory 8,55 MB
  (auditoría 1.5.2: 7,54 MB).
- assets.pak = sonidos/música/IRX PS2 del pak viejo (29-09) + `assets/` 1.5.2 de
  `wt-152-codex\build\xbox-release\port152-data` (make_pak.py), 1640 entradas, 216 MB. Sonidos solo-1.5.2 no están
  en ADPCM.
- Copiado a `Desktop\OptiCraft PS2 prueba\OptiCraftHeritage` (copia vieja en `OptiCraftHeritage-viejo-29-09`).
- No hay lanzador de PS2 (solo Xbox). Riesgos: RAM (32 MB) con mods 1.5.2, texturas > 256 px (logos legacy,
  animaciones 16x512/1024).
- 26-11: ARRANCA en PCSX2 (`C:\RetroXeo\emulators\pcsx2\pcsx2-qt.exe -fastboot -elf "<...>\OptiCraft.elf"`, BIOS
  europea ya configurada, HostFs activo → lee assets.pak de la carpeta del ELF). El usuario jugó ~34 min sin cuelgue.
  Log del emulador: `C:\RetroXeo\emulators\pcsx2\logs\emulog.txt`. Teclas: X=K, O=L, []=J, /\=I, Start=Enter,
  Select=Retroceso, L1=Q R1=E L2=1 R2=3, stick izq WASD, stick der TFGH.

## Pasar a PS2 (wt-152-ps2) lo hecho solo en Xbox el 07-12
- 3c8ff3a9 madera Nether ignífuga + relight sin vecinos cargados; 191005f0 solo la parte de lava (blockExists) — la rejilla de luz y 5ce1bf69 NO (PS2 es CONSOLE_LOW, luz diferida).
- 98be246e tope de mobs cuenta IMob; 26501fb8 sensor repelente hoglin/piglin (Brain1165::findClosestBlockId).
- a9099e0a mano secundaria (+ botón por defecto en GameSettingsBackend_PS2) y el escudo de agy 174 cuando se acepte.
- Sonido (9f1b23f1/6ca3d7fe): mirar si el audio PS2 (.adp) tiene el mismo límite antes de portar.
- 1cb86fa1 crafteo consola: primero lo que se puede hacer.
- b8de2608 sonidos del escudo (item.shield.block/break): en PS2 hay que pasarlos a .adp (sounds_1165.py ya genera ADP en wt-xbox-igualada/bin/ps2).
- 09-12: b33a31f4 lava no carga el chunk vecino en checkForHarden (mismo arreglo en 1.2.5); 4b873c3f logo reintenta + pantalla de carga sin arte del menú dentro del mundo (en PS2 mirar si aplica); aa74addf caché de sonido que encoge con poca memoria (en PS2 el audio es distinto: revisar); inventario LCE del encargo 175 cuando se acepte.
- Solo Xbox, NO portar: b8de2608 cancelar conexión (XboxNetwork).

## PS2 1.5.2 — lo que falta tras la tanda Xbox del 10-12-2026 (wt-152-ps2, rama port152-erluza-0612, HEAD 35bd680f)

Comprobado en el código el 10-12. Ya tiene el Nether 1.16.5 (Nether1165*, biomas) y el arreglo de la flecha (35bd680f).

### SÍ aplica: Nether por partes (lo de agy 179)
- Tiene el mismo problema que tenía la Xbox:
  - en el mallado, `WorldRendererPs2.cpp:616` llama a `getChunkFromChunkCoords` para el vecino, que genera el chunk síncrono;
  - la generación incremental solo cubre `ChunkProviderGenerate`, el Overworld.
- Diferencias con la Xbox que hay que tener en cuenta:
  - en PS2 `PLATFORM_DEFERRED_POPULATE = 1`, así que el poblado del Nether va por la cola diferida y no por la rama `#elif PLATFORM_INCREMENTAL_CHUNK_GENERATION` de agy: hay que mirar cuál se usa;
  - `PS2_GENERATE_SYNC_RADIUS = 0`;
  - el mallado es `WorldRendererPs2`, no `WorldRendererPcLegacy`.
- Qué portar:
  - de xbox-igualada-0612: c6a17c21 (Nether1165 por fases + verificador), 07be369f (ChunkProviderHell/ChunkProvider incremental y `provideChunkForMesh`) y d068db78 (arreglo de caché de Claude);
  - en `WorldRendererPs2` hay que usar `provideChunkForMesh`.
- Al portar:
  - pasar el test de identidad (0 diferencias), con el GCC de la PS2 si se puede;
  - respetar `Ps2IopLock`: un solo hilo con el IOP.

### SÍ aplica: lo mismo en el End
`ChunkProviderEnd` genera síncrono, igual que en Xbox. Ver PENDIENTES (10-12). Hacerlo después del Nether.

### NO aplica: sonidos en PCM (837335bd)
La PS2 ya usa sus propios .adp convertidos de antemano (memoria ps2-audio-adp-only), así que no descomprime .ogg en juego.

### Falta portar de la Xbox (contenido y arreglos)
- [ ] Strider (agy 178, a641d724) + bajarse de la montura con agachar (4d67d0f9) + que el strider no gire la cámara del jinete (214b96dc, `turnsRiderView`).
- [ ] Bastiones y portales en ruinas (781e972c, 3279d030, 171ca47d; en consolas, la mitad de mobs de bastión). En el árbol no hay nada todavía.
- [ ] Barra y muñeco de papel sin lightmap (92acb705): mirar si en PS2 también se oscurecen en tercera persona; no está probado allí.
- [ ] Guardado de chunks con ticks pendientes (5cd88cab = 758a0bb3 PS2): ya está.
- [ ] Lava: no busca vecinos sin cargar (b33a31f4 / 1000c23c). El borde de chunk ya estaba (567ab2cc); falta comprobar lo de 1000c23c.
- [ ] Un guardado de chunk por tick (1000c23c).
- [ ] Recompilar con LIMPIEZA (`--clean-first`). Puede haber .obj viejos por el problema de deps de ninja (memoria ninja-deps-codepage), aunque en PS2 se compila con GCC, así que quizá no aplica: comprobarlo con `ninja -t deps`.

### Falta en la USB
- [ ] Pasar a `E:\APPS\OptiCraft152` el ELF actual de `wt-152-ps2/bin/ps2/usb/MCBETA` y su `assets.pak` y `newfeatures.pak`. Lo último que llegó a la USB es de antes del inventario LCE.
- [ ] Probar en PCSX2 antes de la consola real: Nether, escudo, mano secundaria, inventario LCE y crafteo.

### PS2 1.2.5 (wt-125-ps2)
- [ ] Flecha (a1adf7cb en wt-opti30): portarla.
- [ ] Nether por partes: hecho en Xbox 1.2.5 (a289bd74 b03e6860 en opti30-erluza). Para PS2: cherry-pick, conectar WorldRendererPs2 a provideChunkForMesh, y enrutar la cola diferida de PS2 (DEFERRED_POPULATE=1) a beginPopulateTask/advancePopulateTask. Detalle en 180-INFORME.md §3.
- [ ] End por partes: cuando agy entregue el 181 (las dos versiones de Xbox).

### Música aleatoria (10-12, 4660310e en Xbox 1.5.2)
Al arrancar suena un tema de inicio, y eso reiniciaba el temporizador de la música del mundo a 10-20 minutos. Java no tiene tema de inicio: empieza con 0-10 minutos de juego. Por eso parecía que nunca sonaba. El arreglo es no tocar el temporizador en `playMusicFileNow`.
- [x] Xbox 1.2.5: hecho en wt-opti30 (commit de las 18:55).
- [ ] PS2 1.5.2: `wt-152-ps2/src/platform/audio/SoundManager_PS2.cpp:529`, mismo cambio.
- [ ] PS2 1.2.5: `wt-125-ps2`, el mismo fichero.

### 11-12: más cosas a portar (Xbox 1.5.2 -> 1.2.5 Xbox y PS2)
- **Duplicado del crafteo 2x2/3x3 (6133825e, Slot.cpp):** `Slot::takeStack` vaciaba la casilla sin `setInventorySlotContents`, así que el crafteo no recalculaba y el resultado viejo se podía coger otra vez (sacar rápido con Y). Mirar el mismo `Slot::takeStack` en wt-opti30 (1.2.5) y wt-152-ps2.
- **Música aleatoria:** confirmada en consola 1.5.2 (sonó a los ~10 min, siguiente en 10-20 min como Java). 1.2.5 Xbox ya tiene el arreglo (d9047e04); PS2 sigue pendiente.
- **Calabaza:** NO hay nada que portar (el dibujo cuesta 0,03 ms; el lag era de entidades acumuladas). El log "pumpkin overlay" (1c9a7847) se puede quitar cuando moleste.
- **Domesticar ocelotes (4a5f13d4, EntityAITempt.cpp):** la IA de tentar empieza con el ángulo actual del jugador y compara el yaw envuelto. Portar a 1.2.5 no aplica (no hay ocelotes); sí a PS2 1.5.2.
- **Memoria del Nether (e52e2233, Xbox):** PS2 ya tenía el presupuesto de mallas; lo nuevo de Xbox (reap de pools por pool, evacuación) es solo D3D8. 1.2.5 Xbox: HECHO 14-12 (ecac51b5 en opti30-erluza, subido).
- **Chocobo crecido (defbbad2, 14-12):** usar setScaleForAge, nunca setSize(0.5) en la cría (EntityAgeable guarda la primera talla como base). 1.2.5: NO aplica (allí el chocobo usa setSize directo, sin escala por edad; probado). PS2 1.5.2: sí. El pak 1.5.2 no traía ChocoCraft: tras regenerar cualquier pak, pasar scripts/chococraft/patch_pak.py.
- **Mobs por el portal (5b50e659, 14-12):** código común; portar a PS2 1.5.2 y a 1.2.5 (wt-opti30, revisar Chunk/ExtendedBlockStorage).

### 14-12: lo de hoy en Xbox 1.5.2 (xbox-igualada, HEAD a876ed09) -> qué falta en 1.2.5 Xbox y PS2
- **Arreglos de la auditoría 187 (56bbf08a..e36a639c):** tolva+cofre doble, agua infinita (BlockFlowing j-1), curva de XP,
  invisibilidad, recetas (libro con cuero, cartel x3, manzana encantada), disco wait, XP de minerales/spawner, títulos,
  cacao en jungla, libros encantados y vagonetas con cofre en botín, /effect /testfor, hombres-cerdo de portal, polvo de
  hueso por pasos, cabezas en dispensador, SkullOwner. PS2 1.5.2: TODO (código común, cherry-pick). 1.2.5: casi nada aplica
  (son cosas de 1.3-1.5); revisar solo agua infinita y la curva de XP de 1.2.5 contra mcp-diff/src125.
- **Armadura y equipo de mobs (dd932c39..25a6c39b):** PS2 1.5.2 sí (vigilar RAM: equipment[5] por mob). 1.2.5 no (es de 1.4).
- **Mobs por el portal (5b50e659):** PS2 1.5.2 y 1.2.5 Xbox pendientes (ya apuntado arriba).
- **Wither menos tirones (5a1fa524 y 3 anteriores, agy 191):** PS2 1.5.2 sí, sobre todo la luz en lote de explosiones
  (2c572ba8 también acelera TNT y creepers) y menos repath de esqueletos. 1.2.5: solo luz en lote de explosiones + repath (no hay Wither).
- **Nubes negras desde el suelo (a876ed09):** apagar la luz antes de las nubes. Mirar PS2 (GS no usa luz fija: probablemente no aplica) y 1.2.5 Xbox (sí, mismo fallo posible).
- **ChestFinder con vagonetas (2827de0b):** 1.2.5 no tiene vagonetas con cofre en minas (sí vagonetas con cofre colocadas por el jugador): portar es barato. PS2 1.5.2: sí si lleva el menú admin.
- **Traductores de erluza:** Xbox 1.2.5 (a9007656) y 1.5.2 (17fcf639) HECHOS. PS2: pendiente (createUdpSocket sobre lwip, sin tocar Ps2IopLock; medir el ELF en 32 MB; topes PLATFORM_PS2 ya puestos). Probado: 1.8.9 entra en Xbox.
- **ChocoCraft en el pak 1.5.2:** el pak de PS2 1.5.2 también: comprobar claves 'chococraft' y pasar patch_pak.py si faltan.
- **Traductores, arreglos 26.2 (1d0f719c, 1.5.2):** setWorld limpia livingPlayer (cuelgue), paquete attack de 26.2, tabla java_776 con plantas. Llevar a 1.2.5 Xbox (opti30-erluza) y a PS2 cuando tenga traductores; pasar fix_ocproto_plants.py a las tablas 770-777.

- 14-12 22:50 Traductores 1.5.2: tablas propias (agy 192, 3fa23eb1) + arreglo Packet52 12 bits (NetClientHandler::handleMultiBlockChange) + newfeatures.pak en MP. PS2 1.5.2: pendiente (los traductores aún no están en PS2; al portarlos, llevar esto). 1.2.5: no aplica (no tiene esos bloques).
- 14-12 23:20 agy 193 (7e3cff60 adaptador: ataque a entidades no atacables, container_click 1.21.2+/1.21.5+, cursor; 28900bab limpieza al desconectar; ccdd6aae tabla 777 solo 1.5.2): 1.2.5 -> agy 194. PS2: pendiente con los traductores (std::mutex -> PlatformMutex).

### 15-12 Traductores modernos (erluza) — resumen de lo que falta por consola
- Xbox 1.5.2: TODO hecho (192 tablas propias + Packet52 12 bits + texturas NewFeatures en MP; 193 pegar/cofres 26.2 + limpieza al salir + tabla 777; 194 ítems del suelo y XP reales). Commits 0abee83c..3fa23eb1, 7e3cff60, 28900bab, ccdd6aae, 25a63a18.
- Xbox 1.2.5: decisión del usuario 15-12: se queda como está (solo necesita entrar). Port hecho y APARCADO en wt-agy-125 rama agy-125-paquetes (5d1951e6, 91ee0ac9) por si se quiere luego. Sus tablas siguen siendo las de erluza (+ plantas 770-775, db53bceb).
- PS2 1.5.2: NADA de los traductores modernos todavía (ni 190 ni 192-194). Al portarlos: todos los commits de arriba + java_*.ocproto de igualada (ya usan PlatformMutex). Ojo memoria de la PS2.
- Traductores antiguos 1.8.9 (189) y 1.12.2 (340): aún no usan los bloques NewFeatures (hormigón, terracota, prismarina, vidrio de colores...). Pendiente de decidir.
- 15-12 agy 195: traductores viejos 189/340 con bloques NewFeatures en 1.5.2 (en marcha). 1.2.5 no. PS2: pendiente con el resto de traductores.
- 15-12 Red nativa por versión (usuario): 1.5.2 pasa al protocolo 61 (agy 197). PS2 1.5.2 deberá seguirlo después. 1.2.5 se queda en 29.

- **PS2 sin build experimental (15-12, corregido):** PS2 se compila hoy en UNA sola versión (ps2-release), sin experimental. La exp de Xbox = leer/guardar chunks en un hilo aparte (quita tirones de disco). En PS2 NUNCA SE HA INTENTADO, no es que no sirva: habría que ADAPTARLO con un único hilo de E/S que sea el único que habla con el IOP (respeta Ps2IopLock, bb674b5f). Ganancia esperada: menos tirones al caminar/autoguardar (la USB es lenta); los fps medios casi igual (EE de un núcleo). Riesgo: el cuelgue del IOP. Plan: medir en PS2 cuánto tardan carga/guardado de chunks; si hay tirones de >=100 ms, adaptar y probar en PCSX2 y luego una sola prueba en consola. Vale para los DOS destinos de guardado de PS2 (memory card mc0: y USB mass:, elegidos en SavesPromptPS2); en la memory card la ganancia sería mayor (escribe más lento). Medir tirones en ambas.
- **Red nativa 1.5.2 (protocolo 61), 15-12:** Xbox 1.5.2 hecho (fase A). PS2 1.5.2 pendiente: cherry-pick b577342a 9a0b08d7 becc2dcb 104e1d68 1a88dd43 f73f05ef b4cf756d bc4ccc67 (stack 64 KB y caché diferida ya con guardas PS2). 1.2.5 no se toca.
- **15-12 bad allocation en servidores 1.13+ (cee48f6c):** ModernJavaAdapter guardaba las 16 capas de cada chunk aunque fueran solo aire (~10 KB cada una): en un 1.20.1 la RAM libre bajaba de 20 MB a 0. Ahora se saltan las capas de aire. Xbox 1.5.2 hecho. PS2 1.5.2: llevarlo cuando tenga los traductores modernos (con 32 MB es aún más necesario). 1.2.5: el mismo fallo existe en su ModernJavaAdapter (wt-opti30) -> portar.
- **15-12 cristal de colores opaco (efa57d56):** NewFeatureGlass se pintaba en la pasada 0 (recorte), su textura semitransparente salía sólida; ahora pasada 1 (mezcla, como hielo/agua). Xbox 1.5.2 hecho; PS2 1.5.2 llevar (mismo NewFeatureGlass.h). 1.2.5 no tiene NewFeatures.
- **15-12 chat 1.19+ (ef5e4f7f):** Xbox 1.5.2 hecho. 1.2.5 (wt-opti30 ModernJavaAdapter) y PS2: portar.

### 15-12 TODO lo de hoy en Xbox 1.5.2 (rama xbox-igualada-0612) y qué falta en PS2 1.5.2 y Xbox 1.2.5 (lista única, al día 16:55)
| # | Qué | Xbox 1.5.2 | PS2 1.5.2 | Xbox 1.2.5 (wt-opti30) |
|---|---|---|---|---|
| 1 | Red nativa 1.5.2 (protocolo 61), fase A | PROBADO BIEN | cherry-pick b577342a 9a0b08d7 becc2dcb 104e1d68 1a88dd43 f73f05ef b4cf756d bc4ccc67 | no aplica (se queda en 29) |
| 2 | Reaparecer en servidores 1.3–26.x | PROBADO BIEN (59d8a67e, 585a73aa) | portar | portar |
| 3 | Traductores 1.8.9/1.12.2 con nuestros bloques + vitrina; tablas .ocproto propias | PROBADO BIEN (f7fec999, agy 192-194) | PS2 no tiene traductores modernos aún | decidido: se queda como está |
| 4 | Capas de aire en ModernJavaAdapter (bad allocation 1.13+) | hecho (cee48f6c) | portar (aún más necesario con 32 MB) | portar |
| 5 | Chat y /comandos 1.19+ | hecho (ef5e4f7f) | portar | portar |
| 6 | Cristal de colores transparente | PROBADO BIEN (efa57d56) | portar y mirar la pasada translúcida | no tiene ese bloque |
| 7 | Criaturas por versión (tablas 393-777) + reaparecer sin congelón | integrado (merge 9061cf2c, agy 198) | cherry-pick ffce6ef0 ae8c9049 | adaptar (sin mobs 1.5.2/NewFeatures; ver 198-INFORME §4) + arreglo preloadWorld |
| 8 | Columnas lejanas aparcadas comprimidas en servidor | PROBADO BIEN sin agujeros; afinado e6df4bfa (desde radio 5) | NO hace falta (ya tiene PLATFORM_MP_DEFERRED_CHUNKS) | portar (WorldClient/NetClientHandler) |
| 9 | Cofre suena doble en servidor | hecho (5e19ff79) | portar (NetClientHandler::handleLevelSound) | portar |
| 10 | Creativo con /gamemode en 1.13+ (game_event + abilities) + lluvia al revés | PROBADO BIEN (e6df4bfa) | cherry-pick | portar (Packet70/202 formato 29) |
| 11 | Criaturas congeladas en 1.13+ (sin movimiento/daño/muerte) | agy 200 EN MARCHA | llevar cuando se integre | llevar (formato 29) |
| 12 | Red nativa 61 fase B (traductores emiten 61 directo) | agy 199 EN PAUSA (tras el 200) | llevar después | no aplica |
| 13 | Lanzador una entrada por versión + casillas Exp/720p | PROBADO BIEN (wt-wifi 496f1f1d) | no aplica | probar con la 1.2.5 |
| 14 | Opción 16:9 rotulada "16:9 (720p)" | hecho (5e19ff79) | no aplica (en PS2 sí cambia) | portar el rótulo |
| 15 | Lista de servidores de prueba en la consola (servers.dat sin comprimir, E:/TDATA/FFFF4F43/.minecraft) | subida 16:36; herramienta buzon-xbox/servidores-xbox | la PS2 guarda su lista en su carpeta (mirar ruta) | misma lista (mismo TDATA) |
| 16 | PS2 experimental (hilo único de E/S con el IOP; memory card y USB) | — | sin empezar; medir tirones antes | — |

- **15-12 barras negras 4:3 en 720p (pillarbox720):** Xbox 1.5.2 y 1.2.5 escrito. PS2 no aplica (no tiene 720p). 1.6.4 lo hereda al rebasar.
- **15-12 agy 200 bichos que se mueven en 1.13+ (d5d78895, igualada c6f537e2):** PS2 1.5.2 cherry-pick (4 ficheros, 200-INFORME §3). 1.2.5 wt-opti30: portar con Packet5 formato 29. 1.6.4 ya lo tiene (58d92768).
- **15-12 red 61 fase B+C (agy 199, igualada 9c355566):** PS2 1.5.2: cherry-pick de b057e7c0..9c355566 (9 commits) DESPUÉS de la fase A (lista del punto 1). 1.2.5: no aplica (sigue en 29). 1.6.4: ya lo tiene (c8f3e85d).
- **16-12 1.6.4 (solo Xbox, port164):** PS2 y 1.2.5 no tienen 1.6.4: TODO lo de la 1.6.4 queda pendiente para PS2 (fases 0-8: bloques 159/170-173, atributos/EntityLivingBase, caballos, correas/etiquetas, comandos, packs 1.6, idiomas). Si algún día hay PS2 1.6.4: base port164 + Ps2IopLock + pak USB.
- **16-12 aplicable a PS2 1.5.2 / 1.2.5:** huevos de burro/mula NO (no hay caballos). ESP admin: nada (los caballos de servidores ya iban). Arreglo jstring != nullptr: buscar el patrón en PS2 1.5.2 (`jstring x = ...; if (x != nullptr)` llama strlen(NULL)); revisado 16-12: no aparece en PS2 1.5.2, Xbox 1.5.2 ni 1.2.5 (nada que portar).
- **16-12 red 61 B+C (agy 199) PS2 1.5.2:** sigue pendiente el cherry-pick (ver línea del 15-12).
- **16-12 semillas (207, port164 54fdeb9f) [HECHO en 1.5.2 y 1.2.5, PS2 pendiente: ver sección de abajo]:** 3 fallos viejos que también están en 1.5.2 Xbox/PS2 y seguramente 1.2.5 (el terreno nuevo no coincide con Java): WeightedRandomChestContent (falta nextInt(1) con cantidad fija), ComponentNetherBridgePiece (sale del bucle de pesos si la pieza no cabe), StructureStrongholdPieces (giro a la derecha que Java hace a la izquierda). Portar esos 3 ficheros a igualada, wt-152-ps2 y opti30 (solo afecta a chunks nuevos).

## Semillas iguales a Java: cofres, fortaleza del Nether y stronghold (16-12, de 207 / port164 54fdeb9f)

Tres fallos de generación que hacían que una semilla saliera distinta de Java (comprobados contra mcp-diff\src152 y src125):
1. Cofres: Java siempre tira nextInt(max-min+1), también nextInt(1).
2. Fortaleza del Nether: si la pieza no cabe, Java sigue con el siguiente tipo (continue, no break).
3. Stronghold: el peso de giro a la derecha construye un giro a la IZQUIERDA en Java.

- Xbox 1.5.2 (wt-xbox-igualada, xbox-igualada-0612): HECHO los 3, commit 5f3acfe7. exp+normal compilan.
- Xbox 1.2.5 (wt-opti30, opti30-erluza): HECHO 2 y 3, commit 0ce8cd6c. El 1 no aplica (StructureComponent ya tira nextInt sin condición, como Java 1.2.5). exp+normal compilan.
- PS2 1.5.2 (wt-152-ps2): FALTA. `git cherry-pick 5f3acfe7` (aplica limpio, apply --check OK).

## Espacio duro U+00A0 sin ancho en la fuente (16-12, de 209 / port164)

`FontRenderer::getCharIndex` no conoce U+00A0 (ni U+202F, que usa el francés), así que lo dibuja y lo mide con ancho 0:
es_ES `commands.time.set` sale "Tiempoajustadoa". En 1.6.4 se arregla tratándolos como ' ' (commit de 209, mismo
trozo de código en las tres ramas, se copia tal cual).
- Xbox 1.5.2 (wt-xbox-igualada): **pasa**. Mismo código. El pak 1.5.2 trae espacios duros en es_ES (commands.time.set),
  fr_FR (3 claves: selectWorld.gameMode...) y **ro_RO (76 claves, nombres de bloques e ítems)**. Portar.
- Xbox 1.2.5 (wt-opti30): **pasa**. Mismo código. El pak 1.2.5 los trae en fr_FR (3 claves) y ko_KR (1). Portar.
- PS2 1.5.2 (wt-152-ps2): **pasa** (mismo código y mismos .lang que la 1.5.2; ro_RO/fr_FR/es_ES son latinos y salen en
  el selector de la PS2). Portar.

- 16-12 Espacios duros (U+00A0/U+202F) con ancho 0 en la fuente: hecho en 1.6.4 706307b3, 1.5.2 9d8243e8, 1.2.5 48fcf8ce. PS2: cherry-pick 9d8243e8.
- 16-12 Manzana dorada encantada no se gastaba: arreglado en 1.6.4 (730bfa20) y 1.5.2 (171a5f0d). 1.2.5 no tiene manzana encantada. PS2: cherry-pick 171a5f0d.

## fps con lluvia/nieve e inventarios, nubes negras a la sombra (16-12, de 211)

Hecho en Xbox: 1.6.4 598c3d9b (port164), 1.5.2 8075d652 (xbox-igualada-0612), 1.2.5 1b8cb940 (opti30-erluza).
- Contadores nuevos en el informe Xbox (`xbox.frame`, `xbox.gpu`, `screen{bg items fg}` en `xbox.spike`): solo Xbox.
- Detrás de un contenedor abierto no se construyen chunks ni se dibujan partículas ni lluvia (código común, con guarda
  PLATFORM_XBOX). PS2: FALTA. Le iría bien (la PS2 va más justa): quitar la guarda o añadir PLATFORM_PS2.
- Columna de lluvia de la cámara fuera (Java la tiene en NaN y nunca se ve): PS2 tiene el mismo guard anti-NaN que la
  convierte en una lámina; FALTA (cambiar `#if PLATFORM_XBOX` por `PLATFORM_PS2 || PLATFORM_XBOX` en renderRainSnow).
- Radio 4 a 720p: solo Xbox (la PS2 tiene su PS2_RAIN_SNOW_RENDER_RANGE).
- Nubes que se funden con el color de cielo/tiempo y no con la niebla oscurecida por la luz de la cámara: el bloque
  de niebla de nubes es solo Xbox; mirar si la PS2 dibuja nubes a distancia corta con niebla (si sí, mismo arreglo).

## 16-12 noche: resumen PS2 pendiente de hoy (cherry-picks desde xbox-igualada-0612 sobre la rama PS2 1.5.2)
- 5f3acfe7 semillas (cofres, fortaleza Nether, stronghold) — FALTA.
- 9d8243e8 espacios duros en la fuente — FALTA.
- 171a5f0d manzana dorada encantada se gasta — FALTA.
- 8075d652 fps lluvia/inventario + nubes: solo partes con guarda; ver bloque de arriba (cambiar guardas a PS2) — FALTA.
- 1.6.4 en PS2: no existe todavía; todo lo de la 1.6.4 queda pendiente para cuando se empiece.
- 17-12 Traductor PreFlattening (214, a3e6b971 en 1.6.4): arregló fallos que también tiene la 1.5.2 (Xbox y PS2): acción 5 se volvía agacharse; ids de paquete 1.9.4-1.12.1 mal (sacados de minecraft-data); en 1.11+ burros/mulas/caballos zombi/esqueleto nunca aparecían (en 1.5.2 deberían salir como algo); 1.7 echaba al primer clic sobre entidad. FALTA portar a 1.5.2 Xbox y PS2 (separar de lo de caballos 1.6.4).
- 17-12 Xbox: round/lround/llround x87 en XboxP3Math.c (1.6.4 5708783a, 1.5.2 e7c37ddf, 1.2.5 587d14ba): la UCRT usa SSE2 sin mirar la CPU; cuelgue al entrar a servidor 1.20.1 en consola real. PS2 no usa la UCRT (no aplica).
- 17-12 Admin estilo Wurst (1.6.4 baa1da0d, buzon 218): Killaura de un objetivo con ritmo al azar y mirada solo en el paquete, Fly anti-kick, NoFall con aviso aparte, Criticals 4 paquetes, Reach/Speed/SafeWalk/Scaffold/TriggerBot/AutoArmor. FALTA portar a 1.5.2 Xbox, 1.2.5 y PS2 cuando el usuario lo confirme en 1.6.4.
- 17-12 Lluvia/nieve e inventario PROBADO en Xbox (usuario: "perfecta"). Para PS2 mirar si ayuda: 211 (no dibujar el mundo detrás de los menús, lluvia sin columna de cámara y radio menor, nubes al color del cielo) + vsync adaptativo (en Xbox D3DPRESENT_INTERVAL_ONE_OR_IMMEDIATE; en PS2 equivalente = no esperar al siguiente vblank si el frame llega tarde). Commits Xbox: 1.5.2 8075d652 + 43dd2894, 1.2.5 1b8cb940 + 58f02736.
- 17-12 217 soltar objetos/creativo/SetSlot ventana 0 en traductores (1.5.2 b747a138..6e861b67, 1.2.5 a9dd3753..a14b4b92): mirar si PS2 comparte GuiContainerCreative y los traductores -> portar.
- 17-12 Cristales tintados (y hielo) se dibujan transparentes como objeto (inventario, mano, suelo): 1.6.4 6a78a197, 1.5.2 dd603c08. FALTA PS2 (mismo parche, RenderItem/ItemRenderer).
- 24-12 Cofres de Navidad (24-26 dic, como Java): 1.5.2 4f9085ba, 1.6.4 3a7d9ade. PS2 1.5.2: cherry-pick 4f9085ba. 1.2.5 no aplica (Java 1.2.5 no los tiene).
- 24-12 Resumen de todo lo pendiente por consola: buzon 223.
- 28-12 Cofre doble entre chunks (TileEntityChest, adjacentChest) y contenedor borrado dos veces (701e1a66): JUNTADO en las 4 de Xbox, con std::mutex. PS2: MIRAR los dos.
- 28-12 Secciones visibles solo cuando cambian (255, port1710-vis): si sale bien, a 1.6.4, 1.5.2 y 1.2.5. PS2 no aplica.
- 28-12 (260) Dragón sin cargar chunks en su tick (de 1.2.5 96297410): 1.5.2 7a4d79d1, 1.6.4 8d6deb51, 1.7.10 9a544efe. PS2 1.5.2: FALTA el resto (ya tiene PS2_END_RESIDENT_CHUNK_RADIUS 5; faltan EntityDragonPart::onUpdate, el tope de una carga por tick y los bloques por secciones).
- 28-12 (260) Cielo del End dentro del plano lejano (cubo de 60): las 4 de Xbox. PS2: MIRAR su plano lejano.
- 28-12 (260) 1.2.5 recibe 5 arreglos de la 1.5.2 (aeff2169): sonido con poca memoria, lava, ticks compactos, lava sin cargar el chunk vecino, reaparecer en servidor. FALTA en 1.2.5: columnas lejanas comprimidas en servidores (5e19ff79 + 93c34173, chocan).
- 28-12 (260) Solo 1.7.10, portar tras la release: shader, autoguardado repartido 0823b4b2, guardar en pausa 8d915aef, decoración de una en una 53f2d9e1, OCPROTO a40d3965. Solo 1.6.4 y 1.7.10: barco moderno, 806998bf, generación rápida.
- 28-12 (262) Sonidos del portal del End (1503, 1038) y lista de packs del PC: 1.7.10 ce2c7748, 1.6.4 d756087e, 1.5.2 de04a31a, 1.2.5 51b4fa8b. PS2 1.5.2: FALTA (sonidos en .adp). Límite de packs hasta 1.8.9 solo en 1.6.4 y 1.7.10.
- 28-12 (262) port1710-vis juntado en 1.7.10; pasar a las otras si va bien en consola.
- 29-12 (263) Dos fallos del turno de construir mallas (sección de aire del borde bloquea el búfer único; secciones sin columna vecina gastan los turnos): solo se notan a distancias largas (visto a 6 chunks, no a 3). Arreglado en 1.7.10 port1710-vis 9a40679a y 77dac234. FALTA 1.6.4 (fix263_aire.py y fix263_turnos.py aplican tal cual), 1.5.2, 1.2.5 y PS2 (aire tal cual; turnos hay que adaptarlo: la clase es EntityLiving).
- 29-12 (263) No construir lo tapado (ArchaicFix 0.6.2): 1.7.10 port1710-vis 335d6150, por probar en la consola. Si va bien: 1.6.4, 1.5.2 y 1.2.5. PS2: MIRAR.
- 29-12 (262) Terreno lejano simplificado (port1710-lejos): DESCARTADO, no portar.
