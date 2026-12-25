# 232 — Informe: 1.7.10 completa, todo lo que no es generación (juego-1710, Opus 5.5)

Worktree `wt-1710-juego`, rama `port1710-juego` (sale de port1710 a89411c9). Encargo: `232-ENCARGO-1710-juego-completo.md`.
Fuente: `mcp-diff/src1710` (Java 1.7.10). Sin push ni subida.

## Inventario 1.6.4 (nuestro C++) → 1.7.10, fuera generación

Leyenda: [ ] pendiente · [~] a medias · [x] hecho (commit) · [-] fuera / no se hace (motivo)

### A. Pesca
- [ ] `EntityFishHook` 1.7 (532 l.): fases de espera/estela de burbujas (`func_146035_c`, partículas `wake`/`splash`/`bubble`), tabla de pesca: peces 85 % / basura 10 % / tesoros 5 % ajustados por Suerte marina, Atracción baja la espera (`EntityFishHook.java:~70-90` listas `field_146039_d/41/36`). Hoy `EntityFish.cpp` es la de 1.6.4 (solo pez crudo).
- [ ] `ItemFishFood` con metadatos: bacalao 0, salmón 1, pez payaso 2, pez globo 3 (veneno IV, náusea II, hambre III 15 s); cocinados 0-1. Iconos nuevos en `gui/items.png`, nombres en todos los idiomas, receta de horno (salmón/bacalao).
- [ ] Encantamientos `Luck of the Sea` (61) y `Lure` (62), tipo `fishing_rod` en `EnumEnchantmentType`, caña encantable en mesa.
- [ ] Pez globo → poción de respiración acuática (`PotionHelper` 1.7.10: "+0-1+2-3+13&4-4").
- [ ] Logro cookFish acepta cualquier pez cocinado.

### B. Super Secret Settings (shaders `shaders/post/*.json`)
- [ ] Botón "Super Secret Settings..." en Opciones (Java y Legacy): cambia al azar entre los 22 efectos, sonido aleatorio.
- [ ] Reimplementar en NV2A/D3D8 (no hay GLSL): copia del backbuffer a textura + pasadas con combinadores/ps.1.x o geometría. Lista y viabilidad en la sección "Shaders" (abajo).
- [ ] Apagado = cero coste (ni render-target ni copia).

### C. Comandos 1.7 (hoy en `commands/ServerCommandManager.cpp`)
- [ ] Nuevos: `/setblock`, `/summon` (con NBT JSON), `/tellraw`, `/testforblock`, `/achievement give`, `/setworldspawn`, `/setidletimeout` (en local no hace nada útil, se registra).
- [ ] Cambiados: `/give` con NBT (dataTag JSON), `/testfor` con NBT, `/scoreboard` (1.7: `players operation`? → mirar `CommandScoreboard.java`), `/clear` con datos, `/effect clear`, `/gamerule`, `/tp` relativo `~`. Parser `JsonToNBT` (1.7.10 `nbt/JsonToNBT.java`).
- [-] `/debug`, `/netstat`, `/publish` (sin sentido en consola).
- [ ] `EntityMinecartCommandBlock` (88 l., id 40, `MinecartCommandBlock`): se activa con raíl activador, GUI del bloque de comandos, icono y receta (no tiene; solo creativo/comando).
- [ ] `CommandBlockLogic` común a bloque y vagoneta.

### D. Chat JSON
- [ ] `IChatComponent` / `ChatComponentText` / `ChatComponentTranslation` / `ChatStyle` (color, bold, italic, underlined, strikethrough, obfuscated, clickEvent, hoverEvent, insertion no en 1.7) + serializador JSON.
- [ ] `GuiNewChat` dibuja componentes; clic (en Xbox: cursor del ratón virtual) abre URL (confirmación), `run_command`, `suggest_command`; hover muestra texto/objeto/logro.
- [ ] Desde servidor: el traductor 1.7 hoy aplana el JSON a texto con §; pasar el componente entero.
- [ ] Mensajes locales que en 1.7 son componentes: muertes (`death.attack.*`), logros con hover, `/tellraw`.

### E. Mobs
- [ ] Gallina jinete (`EntityZombie.onSpawnWithEgg` 1.7.10: 5 % de bebés montan gallina cercana o nueva; `EntityChicken.chickenJockey`, no desaparece/no pone huevos).
- [ ] Revisar `EntityZombie/Skeleton/Villager/Wolf/Ocelot/Horse` 1.7.10 (IA/aparición). Apariciones por bioma: lobos en taiga/mega taiga, caballos en sabana (ojo: listas de spawn por bioma → lo hace gen-1710-b en BiomeGen*, le aviso).

### F. Bloques/objetos (preguntar a gen-1710-b antes)
- [ ] `TileEntityFlowerPot` (1.7 guarda objeto+metadato; flores nuevas, helecho, arbusto seco, cactus, brotes nuevos; convertir macetas viejas por metadato).
- [ ] `IGrowable`: harina de hueso en plantas dobles (sueltan copia), hierba alta → hierba doble, helecho → helecho grande, flores no.
- [ ] Sonidos de bloque 1.7.10 (`Block.SoundType`): nombres `step.*`/`dig.*` de 1.7, cristal tintado suena a cristal, etc.
- [ ] Logros nuevos: `diamondsToYou`, `breedCow`, `spawnWither`, `killWither`, `fullBeacon`, `exploreAllBiomes` (lista de biomas visitados en las estadísticas). Posiciones 1.7.10 (`flyPig` 9,-3; `diamonds` con mena).
- [ ] Estadísticas 1.7: muertes por mob (`EntityList.EntityEggInfo` stats), pestaña Mobs en `GuiStats`.
- [ ] Recetas 1.7.10 cambiadas (mirar `CraftingManager`/`RecipesFood`: cocinar salmón, tinte de flores nuevas → lo hizo gen-1710-b en a89411c9; verificar).
- [ ] Nombres: "Rose" → "Poppy" (gen-1710-b ya), "Raw Fish" → "Raw Fish"/"Raw Salmon"...

### G. Lista de servidores
- [ ] Icono del servidor (favicon base64 PNG del status 1.7) en `GuiMultiplayer`, cacheado en `servers.dat` (`icon`).
- [ ] Lista de jugadores al pasar por encima (ya se parsea `players.sample` en `ProtocolTranslator189.cpp:3884`; falta mostrarla en 1.7 y en el ping directo 1.7).

### H. Sonido
- [ ] `SoundCategory` 1.7 (master, music, record, weather, block, hostile, neutral, player, ambient) + `GuiScreenOptionsSounds` (volumen por categoría).
- [ ] Sonidos 1.7.10 del índice (sounds.json): nombres nuevos (p. ej. `game.*`), pesca (`random.splash`), vagoneta.

### I. Opciones / pantallas / F3
- [ ] Opciones 1.7: botones Sonido…, Super Secret Settings…, Snooper (fuera). Vídeo: distancia en trozos (slider), niveles de mipmap/anisotrópico (mirar qué tiene el port).
- [ ] F3 1.7.10 (bioma, luz, `C:`/`E:`/`P:`; ver `GuiIngame.java` debug).
- [ ] Pantalla de idiomas 1.7, chat options (enlaces, aviso de enlaces).
- [-] Twitch (`stream/`), Realms, Amplificado, Snooper, Demo.

## Shaders (Super Secret Settings) — viabilidad NV2A
(se rellena al hacerlo)

## Hecho
(nada aún)

## Pendiente / avisos a otros
- gen-1710-b: listas de spawn por bioma 1.7.10 (lobos taiga, caballos sabana) son de BiomeGen*: no las toco.
