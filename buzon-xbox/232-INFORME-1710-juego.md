# 232 — Informe: 1.7.10 completa, todo lo que no es generación (juego-1710, Opus 5.5)

Worktree `wt-1710-juego`, rama `port1710-juego` (sale de port1710 a89411c9). Encargo: `232-ENCARGO-1710-juego-completo.md`.
Fuente: `mcp-diff/src1710` (Java 1.7.10). Sin push ni subida.

## Inventario 1.6.4 (nuestro C++) → 1.7.10, fuera generación

Leyenda: [ ] pendiente · [~] a medias · [x] hecho (commit) · [-] fuera / no se hace (motivo)

### A. Pesca
- [x] `EntityFishHook` 1.7 (532 l.): fases de espera/estela de burbujas (`func_146035_c`, partículas `wake`/`splash`/`bubble`), tabla de pesca: peces 85 % / basura 10 % / tesoros 5 % ajustados por Suerte marina, Atracción baja la espera (`EntityFishHook.java:~70-90` listas `field_146039_d/41/36`). Hoy `EntityFish.cpp` es la de 1.6.4 (solo pez crudo).
- [x] `ItemFishFood` con metadatos: bacalao 0, salmón 1, pez payaso 2, pez globo 3 (veneno IV, náusea II, hambre III 15 s); cocinados 0-1. Iconos nuevos en `gui/items.png`, nombres en todos los idiomas, receta de horno (salmón/bacalao).
- [x] Encantamientos `Luck of the Sea` (61) y `Lure` (62), tipo `fishing_rod` en `EnumEnchantmentType`, caña encantable en mesa. (lo hizo gen-1710-b 08468d1e; tomado en el merge)
- [x] Pez globo → poción de respiración acuática (`PotionHelper` 1.7.10: "+0-1+2-3+13&4-4").
- [x] Logro cookFish acepta cualquier pez cocinado.

### B. Super Secret Settings (shaders `shaders/post/*.json`)
- [x] Botón "Super Secret Settings..." en Opciones (Java y Legacy): cambia al azar entre los 22 efectos, sonido aleatorio.
- [x] Reimplementar en NV2A/D3D8 (no hay GLSL): copia del backbuffer a textura + pasadas con combinadores/ps.1.x o geometría. Lista y viabilidad en la sección "Shaders" (abajo).
- [x] Apagado = cero coste (ni render-target ni copia).

### C. Comandos 1.7 (hoy en `commands/ServerCommandManager.cpp`)
- [x] Nuevos: `/setblock`, `/summon` (con NBT JSON), `/tellraw`, `/testforblock`, `/achievement give`, `/setworldspawn`, `/setidletimeout` (en local no hace nada útil, se registra).
- [x] Cambiados: `/give` con NBT (dataTag JSON), `/testfor` con NBT, `/scoreboard` (1.7: `players operation`? → mirar `CommandScoreboard.java`), `/clear` con datos, `/effect clear`, `/gamerule`, `/tp` relativo `~`. Parser `JsonToNBT` (1.7.10 `nbt/JsonToNBT.java`).
- [-] `/debug`, `/netstat`, `/publish` (sin sentido en consola).
- [x] `EntityMinecartCommandBlock` (88 l., id 40, `MinecartCommandBlock`): se activa con raíl activador, GUI del bloque de comandos, icono y receta (no tiene; solo creativo/comando).
- [-] `CommandBlockLogic` común a bloque y vagoneta. (no hace falta: la vagoneta llama a ServerCommandManager igual que el bloque)

### D. Chat JSON
- [x] `IChatComponent` / `ChatComponentText` / `ChatComponentTranslation` / `ChatStyle` (color, bold, italic, underlined, strikethrough, obfuscated, clickEvent, hoverEvent, insertion no en 1.7) + serializador JSON.
- [x] `GuiNewChat` dibuja componentes; clic (en Xbox: cursor del ratón virtual) abre URL (confirmación), `run_command`, `suggest_command`; hover muestra texto/objeto/logro.
- [x] Desde servidor: el traductor 1.7 hoy aplana el JSON a texto con §; pasar el componente entero.
- [x] Mensajes locales que en 1.7 son componentes: muertes (`death.attack.*`), logros con hover, `/tellraw`.

### E. Mobs
- [x] Gallina jinete (`EntityZombie.onSpawnWithEgg` 1.7.10: 5 % de bebés montan gallina cercana o nueva; `EntityChicken.chickenJockey`, no desaparece/no pone huevos).
- [x] 2ff70090 IA de mobs 1.6.4→1.7.10 (comparado clase a clase por un subagente; aldeanos, golem, enderman, esqueleto wither, slimes: sin cambios): zombis rompen puertas solo 10 % x tensión o líderes (NBT CanBreakDoors), bebés 2,5x XP; mobs hostiles bebés sueltan botín; ataque cuerpo a cuerpo cada tick (inmunidad 10 ticks) y menos rutas A*; venganza caduca a 100 ticks; la lluvia apaga el fuego; creeper con mechero (queda cebado, NBT ignited); bruja bebe respiración acuática; aldeanos dentro todo el día en desierto/nieve (bug de 1.7.10, igual); marcas de potro 2/5-2/5-1/5, sonido de armadura y pasos madera/suave; mobGriefing en ovejas y doMobLoot al criar; cerdo→pigman con espada de oro; champiñaca gasta tijeras; Wither no rompe bloques de comandos; se olvida al jugador en creativo. Listas de aparición por bioma (brujas en todos, etc.): de gen-1710-b. Sin hacer (menores): ocelote en hojas2, muñeco de nieve por altura, Bane of Arthropods de mobs, swing de brazo de mobs (el motor no lo tiene).

### F. Bloques/objetos (preguntar a gen-1710-b antes)
- [x] 766b644e (xemu: 20 macetas con todas las plantas se ven bien) `TileEntityFlowerPot`: BlockFlowerPot pasa a BlockContainer; la maceta guarda Item+Data (NBT "FlowerPot"); acepta las flores 38:0-8, brotes 0-5, helecho, arbusto seco, cactus, setas. Macetas viejas (o de servidores <1.7) sin datos: se leen del metadato como Java createNewTileEntity. Render 1.7 (plantas cruzadas a 0.75 con el atlas 1.6.4/1.7).
- [x] 67a21818 (xemu: hierba→175:2, helecho→175:3, girasol suelta copia) Harina de hueso 1.7 en ItemDye (sin tocar Blocks1710/BlockTallGrass): hierba → hierba doble, helecho → helecho grande, girasol/lila/rosal/peonía sueltan copia; bloque de hierba con ritmo 1.7 (7/8 hierba, diente de león 2/3). Flores por bioma (llanura, bosque de flores, pantano) NO: están en Decorate1710 (de gen); haría falta que exponga la elección de flor.
- [ ] Sonidos de bloque 1.7.10 (`Block.SoundType`): nombres `step.*`/`dig.*` de 1.7, cristal tintado suena a cristal, etc.
- [x] Logros nuevos: `diamondsToYou`, `breedCow`, `spawnWither`, `killWither`, `fullBeacon`, `exploreAllBiomes` (lista de biomas visitados en las estadísticas). Posiciones 1.7.10 (`flyPig` 9,-3; `diamonds` con mena).
- [x] Estadísticas 1.7: muertes por mob (`EntityList.EntityEggInfo` stats), pestaña Mobs en `GuiStats`.
- [x] Recetas 1.7.10 cambiadas (mirar `CraftingManager`/`RecipesFood`: cocinar salmón, tinte de flores nuevas → lo hizo gen-1710-b en a89411c9; verificar). (verificado: gen-1710-b)
- [x] Nombres: "Rose" → "Poppy" (gen-1710-b ya), "Raw Fish" → "Raw Fish"/"Raw Salmon"... (gen-1710-b)

### G. Lista de servidores
- [x] Icono del servidor (favicon base64 PNG del status 1.7) en `GuiMultiplayer`, cacheado en `servers.dat` (`icon`).
- [x] Lista de jugadores al pasar por encima (ya se parsea `players.sample` en `ProtocolTranslator189.cpp:3884`; falta mostrarla en 1.7 y en el ping directo 1.7).

### H. Sonido
- [x] `SoundCategory` 1.7 (master, music, record, weather, block, hostile, neutral, player, ambient) + `GuiScreenOptionsSounds` (volumen por categoría).
- [-] Sonidos 1.7.10 del índice (sounds.json; nuestros sonidos van por nombre clásico en el pak y los usados en 1.7.10, p. ej. random.splash, existen): nombres nuevos (p. ej. `game.*`), pesca (`random.splash`), vagoneta.

### I. Opciones / pantallas / F3
- [~] Opciones 1.7: botones Sonido… y Super Secret Settings… HECHOS (Java y Legacy); distancia/mipmap: la Xbox tiene sus propias opciones de vídeo, no se tocan. Original:, Snooper (fuera). Vídeo: distancia en trozos (slider), niveles de mipmap/anisotrópico (mirar qué tiene el port).
- [x] F3 1.7.10 (f con dirección y ángulo, lc/b/bl/sl/rl, ws/fs/g/fl, shader activo) (bioma, luz, `C:`/`E:`/`P:`; ver `GuiIngame.java` debug).
- [-] Pantalla de idiomas 1.7, chat options (abrir enlaces no aplica en Xbox; idiomas ya salen del lang 1.7.10). Original: (enlaces, aviso de enlaces).
- [-] Twitch (`stream/`), Realms, Amplificado, Snooper, Demo.

## Shaders (Super Secret Settings) — viabilidad NV2A
Plan (14:30): el mundo se pinta en una textura lineal del tamaño del backbuffer (mismo depth), luego un quad
(malla 32x24 para deformar UV) al backbuffer con pixel shader Xbox (xps.1.1 compilados en build-time con
`xsasm /h` → D3DPIXELSHADERDEF de 60 DWORD, comprobado que funciona) y 1-4 lecturas. Texturas pequeñas
(1/2, 1/8) para pixelar/difuminar; LUT 32x32 con texreg2ar/texreg2gb para posterizar. GUI encima sin efecto.
Apagado: nada se crea ni se ejecuta. Fichero nuevo `src/platform/XboxPostFx.cpp`.
- Exactos: invert, desaturate, color_convolve, deconverge, flip, wobble (UV por malla; tono con matriz YIQ ≈ HSV).
- Aproximados: notch/bits/green (pixelado por textura chica + LUT), scan_pincushion (malla + textura de
  líneas), blur (bajar a 1/8 y subir bilineal), sobel/outline (cruz de Roberts, 4 lecturas), blobs (4 lecturas),
  ntsc (deconverge + líneas + curvatura, sin codificar NTSC).
- No: fxaa/antialias (necesitan 9+ lecturas y bucles), art/blobs2/pencil (decenas de lecturas por píxel),
  phosphor (otra textura completa del frame anterior: 3,5 MB a 720p), bumpy.
- Antialias sí salió (aproximado: 4 lecturas en diagonal promediadas), FXAA no.

### Medido en xemu (25-12 15:10, build autotest con `D:\postfxcycle.txt`, 15 s por efecto, mundo quieto)
xemu sin vsync; fps relativos (la GPU de xemu no es la NV2A). Apagado: 109 fps, 16,9 MB libres.
Con efecto: antialias 108, blobs 107, blur 107, bits 107, desaturate 107, wobble 107, sobel 105,
green 102, invert 99, outline 98, flip 98, deconverge 94, scan_pincushion 92, ntsc 92 (notch y
color_convolve salieron 56-69 porque el mundo aún se mallaba). Memoria con efecto: ~15,2-16,0 MB libres
(~1 MB de texturas); al apagar se liberan (vuelve a 16,9 MB). Capturas OK de invert, sobel, bits,
scan_pincushion, outline: se ven como en Java; HUD sin efecto, mano con efecto (como Java).
Falta medir en la consola real (no puedo subir).

## Hecho (compilado exp y normal; commits 9690e518..f2e49504 + merge port1710)
- Comandos 1.7: /setblock, /summon NBT, /testforblock, /tellraw, /achievement, /setworldspawn, /give con
  NBT y nombres `minecraft:x` (Registry1710), JsonToNBT.
- Chat JSON: ChatComponent (colores, clickEvent, hoverEvent), clic y tooltip en GuiChat, chat 1.7 de servidor.
- Pesca 1.7: EntityFish con espera/estela/mordida, tablas peces/basura/tesoros, Suerte marina (61) y
  Atracción (62), caña encantable, peces con metadatos (bacalao/salmón/payaso/globo), pez globo en pociones,
  estela `wake`, XP al pescar, stats junkFished/treasureFished/animalsBred.
- Iconos 197-201 de items.png (script `scripts/port1710/add_game_assets_1710.py`) + TexDlTables.
- Logros 1.7: diamondsToYou, breedCow, spawnWither, killWither, fullBeacon, exploreAllBiomes (biomas
  visitados en EntityPlayerSP, NBT BiomesExplored1710), flyPig y diamonds movidos como 1.7.
- Chicken jockey (EntityZombie/EntityChicken) + rango de seguimiento 1.7.
- Vagoneta con bloque de comandos (EntityMinecartCommandBlock, id 40, item 422 icono 201; la vagoneta
  con generador pasa a 423), GuiCommandBlock para ella, render con el bloque dentro.
- Icono del servidor (favicon 64x64 del ping 1.7, guardado en servers.dat "icon") y lista de jugadores
  al pasar por el contador (players.sample).
- Sonidos por categoría (SoundCategory 1.7): pantalla "Música y sonidos..." en Opciones (Java), volúmenes
  en options.txt `soundCategory_*`, categoría sacada del nombre del sonido. Falta en la UI Legacy.
- /testfor: en 1.7.10 sigue siendo solo `<player>` desde bloque de comandos (ya estaba).

## OptiFine 1.7.10 (encargo añadido; fuente mcp-diff/srcOF1710, informe 233)
Medido en xemu (autotest `-Mode perfab`, cambia la opción cada 30 s; xemu no es la NV2A, valen las diferencias):
- **Fast Render** (una sola transformación por sección): sin diferencia medible (opaque 13,0-13,3 ms con y sin).
  Se queda como opción en Rendimiento pero **apagada por defecto** (quita la escala 1.000001 que tapa grietas).
- **Saltar mobs lejanos en SP** (WorldServerOF.canSkipEntityUpdate): con 60 cerdos a 80-100 bloques, entidades
  1,76-1,95 ms con salto frente a 2,12-2,22 ms sin él (~12 % menos). Se queda, activo.
- **EntitySorterFast** (distancia precalculada al ordenar secciones): hecho, sin coste; no se aísla en el log.
- **ChunkCacheOF** (caché de luz por sección, 23 KB): probado A/B reconstruyendo todo el mundo en cada fase,
  7,07 ms/sección con y sin → **descartado** (nuestro ChunkCache ya lee la luz directo del array del chunk).
- **Carga perezosa de chunks** (PlayerManager OF): no aplica; en SP el mundo cliente ya carga por anillos con
  presupuesto (ChunkMemoryPolicy), no hay PlayerManager que limitar.
- **FOV dinámico** y **Viñeta** (Rápida/Elegante/Apagada): opciones en Detalles (Java). Coste 0.
- **CTM cristal tintado y paneles** (mcpatcher/ctm/default/<n>_glass_<color>): las 16 versiones de OptiFine tienen
  el mismo alfa y un color plano, así que va UNA textura blanca 256x256 (256 KB, no 1 MB) teñida por bloque.
  Mismo color + mismo metadata se juntan (como OF 1.7.10). Captura OK (scratchpad shots/ctm3.png).
- Arreglo de paso: `ConnectedTextures::update` solo se ejecutaba al cambiar pack/opción, así que con el pack
  por defecto el CTM (cristal normal, librería, arenisca) nunca salía tras arrancar. Ahora se hace al cargar
  el primer mundo (`ensureUpdated`). OJO: esto existe igual en 1.6.4/1.5.2 (no lo toco ahí).
- **Better Snow** en macetas (OF 1.7.10 renderBlockFlowerpot). Cartel de pie: en OF nunca llega (tipo -1).
- **Custom colors / better grass para 161/162, flores, plantas dobles, podzol**: OF 1.7.10 E7 NO los trata
  (CustomColorizer solo grass/tallgrass/leaves/vine; getSideGrassTexture solo grass/mycelium) → nada que portar.

## Estadísticas y marcador 1.7 (25-12 tarde)
- Pestaña **Criaturas** en Estadísticas (GuiStats$StatsMobsList): "Has matado N X" / "X te ha matado N veces"
  por cada mob con huevo. Stats nuevas por mob (ids 0x1040000/0x1050000 + id de entidad en el fichero de stats);
  suben al matar (EntityPlayer.onKillEntity) y al morir (último atacante, EntityPlayerMP.onDeath).
- **/scoreboard con criterios stat.* y achievement.*** (ObjectiveStat 1.7): `stat.jump`, `stat.mineBlock.1`,
  `stat.killEntity.Zombie`, `achievement.mineWood`... +1 por cada addStat, como Java. Se crean al usarlos (no
  los ~1500 de golpe: ~100 KB), así que el autocompletado solo ofrece los ya usados. `[dataTag]` es de 1.8: no va.

## Pendiente / avisos a otros
- gen-1710-b: listas de spawn por bioma 1.7.10 (lobos taiga, caballos sabana) son de BiomeGen*: no las toco.

## TRASPASO 25-12 noche (juego-1710)

**Hecho y commiteado** en `port1710-juego` (wt-1710-juego), sin push. Compila exp + normal (exit 0). Lo probado en xemu se indica en cada punto:
- 6692cfea CTM cristal tintado/paneles + CTM al primer mundo (portado a 1.6.4/1.5.2 por el jefe).
- aa3a79a5 criterios stat.* del marcador + pestaña Criaturas; 5617d873 F3 1.7; 9e8758c8/a98614f6 autotest SSS/perfab.
- 766b644e maceta 1.7 (`TileEntityFlowerPot`, `BlockFlowerPot`, `RenderBlocks125::renderBlockFlowerpot`, `TileEntity.cpp`): xemu OK, 20 macetas.
- 67a21818 harina de hueso 1.7 (solo `ItemDye.cpp`): xemu OK (hierba→175:2, helecho→175:3, girasol suelta copia).
- 2ff70090 IA de mobs 1.7.10 (EntityZombie, EntityCreeper, EntityLivingBase, EntityMob.h, EntityAIAttackOnCollide, EntityAIEatGrass, EntityAIMate, EntityAIMoveIndoors, EntityAITarget, EntityCreature, EntityHorse, EntityMooshroom, EntityPig, EntityWitch, EntityWither): compila; SIN probar en juego.
- 73d0404b autotest D:\pots.txt (`at1710-juego.ps1 -Mode pots`).

**Escrito sin compilar:** nada (todo está compilado y commiteado).

**Siguiente:**
1. Probar en xemu/consola la IA de mobs: zombis y puertas, creeper con mechero, bruja bajo el agua, aldeanos en desierto.
2. Flores por bioma en la harina de hueso sobre hierba: cuando gen-1710-b exponga la elección de flor de Decorate1710 (lo tiene apuntado en 227), llamarla desde ItemDye.
3. Pendientes del checklist: sonidos de bloque 1.7 (`SoundType`), CommandBlockLogic, sounds.json, opciones de idioma/chat.
4. Menores de IA no hechos: ocelote en hojas2, muñeco de nieve por altura, Bane of Arthropods en mobs.
5. Juntar port1710-juego en port1710 (lo hace el jefe).

**Trampas:**
- Merge con gen-1710-b: no he tocado `Blocks1710.*` ni `BlockTallGrass.*`; la harina va entera en `ItemDye.cpp`. Si gen añade IGrowable en esas clases, quitar el bloque duplicado de ItemDye (hierba/helecho/planta doble) para que no se aplique dos veces.
- `EntityRenderer.cpp` lleva los ganchos del autotest (SSS/perfab/pots); si gen lo toca, conflicto pequeño dentro de `#if XBOX_AUTOPILOT`.
- La maceta pone en el metadato el dato de la planta (como Java). Si una maceta pierde su tile entity, se interpreta con los códigos viejos (p. ej. dato 1 = amapola).
- Paks: si alguien regenera el pak 1.7.10, pasar `make_pcm_pak.py` (buzón 139 §10.5).
