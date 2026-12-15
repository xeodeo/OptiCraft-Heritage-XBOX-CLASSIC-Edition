# 192 — ENCARGO agy: tablas de protocolo propias para la 1.5.2 (usar NUESTROS bloques)

Árbol: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-escudo`, rama **agy-tablas-152** (ya creada desde a3098582).
NO tocar: wt-opti30 / 1.2.5 (sus tablas se quedan como están), wt-xbox-igualada (lo integra Claude).
Compilar: con candado `buzon-xbox\BUILD.lock` (ver REGLA-BUILD-LOCK.md). No hace falta subir nada a la Xbox.

## Para qué
El usuario, al entrar con la Xbox 1.5.2 a servidores modernos (1.13 … 26.2) con los traductores de erluza
(encargo 190): "en la 1.5.2 que use los bloques nuevos… ¿por qué traducir algo que ya tenemos?".
Las tablas `resources/proto/java_NNN.ocproto` son de erluza y están pensadas para su 1.2.5:
convierten bloques modernos a lo que existe en 1.2.5. Pero nuestra 1.5.2 tiene:
1. **Todos los bloques de la 1.5.2 vanilla** (ids 1..158).
2. **408 bloques modernos propios** (NewFeatures, ids **516..923**): deepslate, tuff, cobre, piedra negra,
   Nether 1.16 (nylium, hongos, basalto, escombros…), hormigón, terracota, vidrio tintado, camas y carteles de
   colores/maderas, 50+ escaleras, losas, vallas, trampillas, botones, placas… Catálogo:
   `src/net/minecraft/src/NewFeaturesData.h` (campo `key` = nombre moderno casi siempre; `kind` = tipo),
   id real = `NewFeatures::DEF_FIRST_BLOCK_ID (516) + índice en kNewFeatureDefs` (`NewFeatures.cpp:115`).

## Lo medido (Claude, 14-12)
- `OcProtoTable::mapBlockState` (`src/net/minecraft/src/protocol/OcProtoTable.cpp:329`): valor u16 = `id<<4 | meta`.
  Si el id no existe en esta build (`g_nativeBlockExists`) devuelve **piedra (1:0)**.
- En java_775 (26.1) hay valores 2000+ (quartz_block→2063, emerald_ore→2107, smooth_sandstone→2058…) y 300+
  (spruce_stairs→311, quartz_stairs→339): ids de erluza que aquí NO existen → salen como **piedra**.
- Otros van a un sustituto 1.2.5 teniendo la 1.5.2 el bloque real, p. ej.:
  cobblestone_wall→valla 85, hopper→caldero 118, anvil→42, beacon→vidrio 20, carrots/potatoes→trigo 59,
  redstone_block→lana 35:14, comparator→94, daylight_detector→losa 44, dropper→dispensador 23,
  ender_chest/trapped_chest→cofre 54, tripwire_hook/tripwire/cocoa/flower_pot/skulls→**aire**,
  command_block→98, placas de peso→70, botones de madera→palanca 69, activator_rail→27, losas de madera→44:2.
- Hay una función `mapErluzaBlockId(int erluzaId)` en NewFeatures.cpp:126 (ids de erluza 170.. → los nuestros):
  mira si los valores de las tablas de erluza usan esa numeración y aprovéchala.
- Ya está aplicado y commiteado `scripts/proto/fix_ocproto_plants.py` (plantas 1.21.5+ que eran arbusto seco):
  tu generador debe dejar ese resultado o mejorarlo, no deshacerlo.

## Datos (ya bajados, en `buzon-xbox\192-datos\`)
- `blocks-26.2-report.json`: informe del servidor 26.2 (formato Mojang: cada estado con `id` y `properties` explícitas). Para java_776.
- `blocks-<ver>.json` de PrismarineJS minecraft-data (lista con `name`, `minStateId`, `maxStateId`, `states`):
  1.21.5→770, 1.21.6→771, 1.21.8→772, 1.21.9→773, 1.21.11→774, 26.1→775.
  Para las demás bájalos tú de `https://raw.githubusercontent.com/PrismarineJS/minecraft-data/master/data/pc/<ver>/blocks.json`:
  393=1.13, 404=1.13.2, 477=1.14, 573=1.15, 735=1.16, 751=1.16.2, 755=1.17, 757=1.18, 759=1.19, 761=1.19.3,
  762=1.19.4, 763=1.20 (o 1.20.1), 764=1.20.2, 765=1.20.3/1.20.4, 766=1.20.5, 767=1.21.1, 768=1.21.3, 769=1.21.4.
  Comprueba SIEMPRE `maxStateId+1 == recuento de estados de la tabla` (offset 10 del .ocproto); si no cuadra, esa tabla no se toca.
- 777 (26.3) no tiene datos: déjala como está y dilo en el informe.
- Formato .ocproto: "OCPR", u16 ver @4, u32 pid @6, u32 bsCount @10, u32 itemCount @14, u32 hashCount @18;
  estados u16 LE desde offset 22; luego items (4 bytes) y hashes (6 bytes).
- Estado → propiedades con minecraft-data: producto cartesiano de `states` en su orden, la última propiedad varía
  más rápido; bool en orden [true, false]; int de min a max; enum en el orden de `values`.
  **Valídalo** contra el informe 26.2 (tiene las propiedades explícitas) antes de fiarte.

## Qué hacer
1. `scripts/proto/make_ocproto_152.py`: lee cada tabla + su blocks.json y reescribe, **solo para los nombres que
   sepamos poner mejor**, el valor con nuestro bloque y su meta. Lo que no sepas mapear se queda con lo de erluza
   (salvo que sea un id inexistente aquí → elige un sustituto razonable en vez de piedra).
2. Vanilla 1.5.2 con su meta (mira cada Block*.cpp de este árbol para la meta exacta):
   - escaleras spruce 134 / birch 135 / jungle 136 / sandstone 128 / quartz 156 (+ las de oak 53, stone_brick 109, brick 108, nether_brick 114, cobblestone 67): meta = dirección | 4 si half=top (copia la convención de oak_stairs que ya usa la tabla).
   - losas de madera 126 (doble 125): meta = tipo (oak 0, spruce 1, birch 2, jungle 3) | 8 si top; quartz_slab = 44:7 (doble 43:7).
   - cobblestone_wall 139:0, mossy 139:1; emerald_ore 129, emerald_block 133; quartz_block 155:0, chiseled 155:1, pillar 155:2/3/4 (eje y/x/z); nether_quartz_ore 153; redstone_block 152; beacon 138; command_block 137.
   - carrots 141 / potatoes 142 (meta = age); cocoa 127 (meta = dir | age<<2, dir: south 0, west 1, north 2, east 3 hacia el tronco; compruébalo en BlockCocoa.cpp).
   - hopper 154 (facing down 0, north 2, south 3, west 4, east 5, |8 si !enabled); anvil 145 (dir | daño<<2); comparator 149/150; daylight_detector 151; dropper 158 (meta como dispensador); ender_chest 130; trapped_chest 146; tripwire_hook 131; tripwire 132; flower_pot 140 (+ potted_X → meta del contenido, BlockFlowerPot.cpp); skulls 144 (meta 1 suelo, 2..5 pared; mira que sin tile entity no reviente); placas 147/148; botón de madera 143 y stone_button 77 con su dirección; activator_rail 157; redstone_lamp 123/124.
3. NewFeatures (516..923): mapea por `key` (ojo nombres distintos: `bed_white`→white_bed, `sign_acacia`→acacia_sign,
   `sign_acacia_wall`→acacia_wall_sign…). Para cada `kind` (stairs 7, slab 9/10, bed 4, sign 5/6, fence 11, trapdoor 12,
   button 13, plate 14, plant 8) saca la meta que espera NUESTRO código (NewFeatures.cpp y los Block* que use) y
   tradúcela desde las propiedades modernas. Si una camada no tiene meta clara, meta 0 y apúntalo.
4. Comprueba que el camino de red soporta ids > 255 al construir los chunks de 1.5.2 (Packet51/56 con el nibble
   "add"/msb) en `ModernJavaAdapter.cpp` (~1493-1680) y en el que use para un solo bloque (Packet53). Si se cortan a
   8 bits, arréglalo (con comentario WHY) — si no, todo lo de 516+ saldría mal.
5. Items (fase 2, si te queda cupo): la parte de items de las tablas igual — items 1.5.2 vanilla (esmeralda 388,
   zanahoria 391, cuarzo 406, comparador 404…) y los nuestros 2300..2353 (`NewFeatures.h`).
6. Aplícalo a todas las tablas con datos (393..776) en `resources/proto/` de TU árbol, y commitea con `git add <fichero>` (nunca -a).

## Aceptación (en números)
- Informe con, por tabla: estados cambiados, estados que siguen yendo a un id inexistente (deben ser 0), y los 30
  nombres con más estados que aún caen en sustituto.
- Muestras verificadas a mano en el informe (nombre → valor antes → valor después) para: quartz_block, quartz_stairs
  (4 orientaciones), spruce_slab top/bottom/double, cobblestone_wall, hopper, carrots age 7, cocoa, crimson_nylium,
  deepslate, white_concrete, white_bed (cabeza/pies), acacia_sign, polished_blackstone_stairs.
- Compila 1.5.2 normal y exp sin errores (bx.ps1 o el preset xbox-release/xbox-exp en tu árbol, con candado).
- Prueba opcional si te da: `servidor-26.2` (Java 25 en `C:/Program Files/Eclipse Adoptium/jdk-25.0.5.8-hotspot`, puerto 25568) + xemu. Apágalo al acabar.

## Trampas
- No /fp:fast. No tocar el firewall. Candado BUILD.lock para compilar y para xemu.
- Las tablas de 1.2.5 (wt-opti30) NO se tocan: allí esos bloques no existen.
- No cambies los ids de NewFeatures (mundos guardados dependen de ellos).
- No borres `fix_ocproto_plants.py`.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos, con la duda, y espera en el prompt.

## Al acabar
Informe en `buzon-xbox\192-INFORME.md` y escribe en la terminal: `TABLAS152 LISTAS <commit>`.

## AÑADIDO 14-12 22:20 (usuario): ORDEN DE TRABAJO, POR ESCALONES
"ve escalando los de 1.16, luego 1.17... también tenemos varias maderas ya, ojo con eso".
1. Primero las tablas **1.16 (735, 751)** completas y commiteadas (commit propio), con las muestras del Nether
   (crimson/warped nylium, stems, planks, stairs, slabs, fences, trapdoors, buttons, plates, signs; basalt,
   blackstone y sus variantes, ancient_debris, netherite, shroomlight, crying_obsidian, magma, chain, lantern…).
2. Luego **1.17 (755)**: deepslate, tuff, calcite, cobre, amethyst, dripstone, moss…
3. Después 1.18 → 1.19 → 1.20 → 1.21 → 26.x, un commit por escalón; y por último 1.13–1.15.
4. **Maderas**: NewFeatures ya tiene planks/log/escaleras/losas/vallas/trampillas/botones/placas/carteles de
   acacia, dark_oak, crimson, warped, mangrove, cherry, bamboo, pale_oak (y las 1.5.2 oak/spruce/birch/jungle
   son vanilla, con meta). Cada pieza de madera de cada versión debe ir a SU bloque, no a roble ni a piedra.
   Lista en el informe las maderas que aún no tengamos y a qué sustituto van.

## REVISIÓN DE CLAUDE (14-12 22:50)
ACEPTADO. Diff de src leído entero (Packet52 `(blockData >> 4) & 0xfff`, loadAssets en handleLogin con adaptador; deferBlockChange guarda int, OK). Comprobado aparte: 0 ids fuera de 1..158/512..923 en las 25 tablas; muestras de 26.2 bien (escaleras abedul, troncos con eje, puertas, warped_fungus 879). Compila normal+exp. Pendiente menor: horno encendido sale apagado (61 en vez de 62), herencia de erluza.
