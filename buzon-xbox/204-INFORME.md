# 204 — INFORME: 1.6.4 fase 3, caballos PARTE A (subagente de Claude)

Árbol `wt-164`, rama `port164`. Commit: **3c2cb6e9** ("1.6.4 horses part A: model, renderer, inventory screens,
armour, assets"). Sin push. No se ha tocado wt-agy-*, wt-xbox-igualada ni la 1.5.2.

## Idea: interfaz `IHorse` (para que la parte B solo haga la entidad)
`src/net/minecraft/src/IHorse.h/.cpp`: lo que el modelo, el render y las pantallas leen de un caballo. Usa los
nombres de Java 1.6.4: `getHorseType`, `getHorseVariant`, `isAdultHorse`, `isTame`, `isHorseSaddled`, `isChested`,
`func_110241_cb` (armadura 0-3), `getHorseSize`, `getGrassEatingAmount(f)`, `getRearingAmount(f)`,
`func_110201_q(f)` (boca) e `isTailWagging()` (= `field_110278_bp != 0`). Además trae helpers ya hechos:
`func_110259_cr`, `func_110229_cs`, `func_110239_cn`, `func_110211_v(itemId)`, `getHorseArmorIndex(itemId)` y
`armorValue(i)` ({0,5,7,11}).
`IHorse::from(Entity*)` hace un dynamic_cast. Hoy ninguna clase lo implementa, así que devuelve null y no se
dibuja ni se abre nada. No toca Entity.h, para no chocar con la refactorización de agy.

## Qué hay
- **ModelHorse** (`ModelHorse.h/.cpp`): portado línea a línea de Java 1.6.4, con todas las piezas (silla, brida,
  riendas solo al montarlo, cofres del burro, orejas largas de burro/mula), el potro escalado en 3 bloques como Java,
  y la animación de cola, cabeza y patas, encabritarse y comer.
- **RenderHorse** (`RenderHorse.h/.cpp`): escala 0.87 el burro y 0.92 la mula. Las texturas van en capas como
  `LayeredTexture`: pelaje + marcas + armadura, mezcladas por alfa en memoria.
  - **Caché por combinación, nunca por caballo**: la clave es la de Java (`horse/hwhwo_dio`).
  - Tope de 12 entradas y 1,5 MB. Cada entrada cuesta el RGBA dos veces: la textura y la copia que
    `allocateAndSetupTexture` guarda para volver a subirla. Sale la usada hace más tiempo.
  - Si todas se han usado hace menos de 2 s, el caballo nuevo se pinta solo con su pelaje (sin marcas ni
    armadura), para no crear y borrar texturas en cada frame.
  - La caché se vacía al cambiar de pack de texturas.
  - Burro, mula, zombi y esqueleto sin armadura usan un PNG normal, como en Java.
  - Funciones estáticas `horseTextureKey` / `horseTextureLayers` / `plainTexture`: son `setHorseTexturePaths` de
    Java con rutas `/mob/horse/...`.
- **Inventario**: `AnimalChest.h/.cpp` (nombre literal, `func_110133_a`) y `ContainerHorseInventory.h/.cpp`.
  - Ranuras de silla y de armadura con las reglas de Java, y cofre 5x3 si `isChested`.
  - El shift-clic va como `transferStackInSlot` de Java.
  - La ranura de armadura se esconde fuera de pantalla en lo que no es caballo, lo mismo que hace
    `func_111238_b`. GuiContainer y la navegación con mando ya se saltan las ranuras con coordenadas negativas.
- **GuiScreenHorseInventory** (`.h/.cpp`), en las DOS interfaces:
  - **Java**: `/gui/horse.png` como en 1.6.4 (cofre desde (0,166) y armadura desde (0,220)), con el caballo
    girando hacia el cursor. Es `GuiInventory.func_110423_a`, que aquí se llama `drawEntityOnScreen` (estática).
  - **Legacy** (`legacyUI`): mismas ranuras que el menú LCE TU19 (`IUIScene_HorseInventoryMenu` /
    `UIControl_MinecraftHorse`), con el panel y las ranuras hundidas de `GuiInventory` y la caja negra del caballo.
    La silueta de silla/armadura en las ranuras vacías se saca del propio `horse.png`, así no hay que añadir imágenes.
  - `EntityPlayer::displayGUIHorse(Entity*, IInventory*)` (virtual) y `EntityPlayerSP::displayGUIHorse` abren la
    pantalla, también con pantalla partida. El inventario sigue siendo del caballo.
- **Ítems**: `Item::horseArmorIron/Gold/Diamond` (ids 417/418/419, internos 161-163, pila de 1).
  - Nombres `horsearmormetal/gold/diamond`: las claves ya estaban en los .lang de todos los idiomas (merge del 203).
  - Pestaña Varios del creativo (`CreativeTabs.cpp`): solo se añaden los ítems.
  - Iconos en las celdas **192/193/194** de `gui/items.png`, que estaban vacías en la 1.5.2.
  - `TexDlTables.h`: `iron/gold/diamond_horse_armor.png` → esas celdas, y las celdas están en `kNew152Items`, así
    que los packs que no las traen conservan las del juego.
  - No se craftean (igual que en 1.6.4).
- **Sonidos** `mob.horse.*`: 57 .ogg originales de Mojang (índice local 1.7.10; para caballos son los mismos que en
  1.6.4). Van en `resources/sound3/mob/horse/...`, igual que los demás de sound3: SoundPool convierte
  `mob/horse/donkey/idle2.ogg` en `mob.horse.donkey.idle`.
- **Script** `scripts/port164/add_horse_assets.py`: texturas de `entity/horse` → `assets/mob/horse/` (+ `armor/`),
  `gui/container/horse.png` → `assets/gui/horse.png`, los 3 iconos y los sonidos. Se puede volver a ejecutar sin
  cambiar el resultado. Aplicado al data dir `build/port164-data` (por eso ya está en el ISO) y al pak.
- **Ganchos TODO** (comentarios, sin código que falle):
  - `RenderManager.cpp`, junto al cerdo: registro del render.
  - `EntityList.cpp`, junto al golem: `addMapping<EntityHorse>("EntityHorse", 100, 12623485, 15656192)`. Con eso
    sale el huevo de caballo (monsterPlacer, daño 100).

## Pak de la 1.6.4 rehecho (lanzador)
- Respaldo: `buzon-xbox/respaldo-paks/20261215-164-204/assets-164-antes-204.pak`, md5
  `1eb633c605a3194494b7544c607fcc5c` (está en `MD5.txt`).
- Cómo se ha hecho: desempaquetar con `pak_tool_gui.unpack_pak`, pasar `add_horse_assets.py` y volver a
  empaquetar con `pack_folder`.
- Nuevo `OptiCraft/1.6.4/assets.pak`: md5 **`03c471704df3c3fd113bc8f7bd4b0a44`**, 155 096 768 B.
- Comprobación:
  - 2590 entradas: las 2514 de antes, sin que falte ninguna, más 76 nuevas;
  - **ChocoCraft: 139 entradas**, igual que antes;
  - **`assets/blocks164.png` sigue dentro**.

## Compilación
Con candado (`BUILD.lock` "subagente 204", ya borrado), `bx164.ps1`.
- La primera vez falló por `RenderEngine::texturePack`, que es privado. Ahora el pack se lee de
  `Minecraft::texturePackList`.
- Segunda vez:
  - 1.6.4 `xbox-release-exp`: **exit 0**
  - 1.6.4 `xbox-release`: **exit 0**
- Sin warnings en los ficheros nuevos; solo los LNK4229 de siempre.
- Los 4 XBE están copiados en `ClassicXboxLoader/.../OptiCraft/1.6.4/`.

## Qué subir a la Xbox (`F:\Games\OptiCraft\1.6.4\`)
1. `OptiCraft.xbe`, `OptiCraft_720p.xbe`, `OptiCraft_exp.xbe` y `OptiCraft_exp_720p.xbe`.
2. `assets.pak` (md5 `03c47170…`).

Ahora mismo en el juego solo se ven las 3 armaduras de caballo en el creativo (Varios). Lo demás no se ve hasta la
parte B.

## Parte B (pendiente, tras la fase 1 de agy)
- `EntityHorse : EntityAnimal, IInvBasic, IHorse`, completo como Java 1.6.4 (tipos, variantes, domar, montar,
  salto con carga, atributos, cría/mulas, comer, NBT…).
  - Para las texturas puede usar `RenderHorse::horseTextureKey/Layers` como `getHorseTexture` /
    `getVariantTexturePaths`.
  - Inventario con `AnimalChest` (2 ranuras, o 17 con cofre), `onInventoryChanged` y sonidos `mob.horse.armor` /
    `leather`.
  - `openGUI` → `player->displayGUIHorse(this, horseChest)` tras `horseChest->func_110133_a(getEntityName())`.
- Registrar:
  - `RenderHorse(new ModelHorse(), 0.75f)`, con `PARENT_OF`/`RESOLVE_BASE` en `RenderManager.cpp`;
  - `addMapping` con id 100 y huevo en `EntityList.cpp`.
- Si la fase 1 cambia las firmas de `ModelBase::setLivingAnimations` / `RenderLiving` a `EntityLivingBase*`, hay que
  adaptar `ModelHorse::setLivingAnimations`, `RenderHorse::preRenderCallback/renderModel` y `drawEntityOnScreen`.
  Solo cambia el tipo del parámetro.
- Red (fase 9):
  - `NetClientHandler::handleOpenWindow` tipo 11 (con el id de entidad del protocolo 78) →
    `displayGUIHorse(entidad, new AnimalChest(título, localizado, slots))`;
  - los traductores (189/340/PreFlattening) que hoy convierten caballos y armaduras a vaca o a nada.
- Mundo (fase 6): armaduras y sillas en los cofres de mazmorras y templos (1.6.4), y caballos en las llanuras.
- HUD (fase 7): barra de salto y vida de la montura.
- NewFeatures: no tiene caballos ni armaduras de caballo (solo una nota en `NewFeatures.cpp`, la de la receta de
  pepitas). No hay nada que sacar.
- PC: `texturas/convertir_pack.py` no conoce las celdas 192-194 (no lo he tocado). PS2: sin compilar.
- Nada probado en xemu ni en consola.

---

# PARTE B — EntityHorse (subagente de Claude, 16-12)

Árbol `wt-164`, rama `port164`, encima de la fase 1 ya integrada. Commit **2fa54385** ("1.6.4 horses part B:
EntityHorse, riding, charged jump, HUD, spawning, loot"). Sin push.

## Qué hay
- **`EntityHorse : EntityAnimal, IInvBasic, IHorse`** (`EntityHorse.h/.cpp`), portado línea a línea de Java 1.6.4:
  - tipos 0-4, pelaje y marcas, domar montándolo (carácter/temper, `EntityAIRunAroundLikeCrazy` nuevo), comida
    (trigo, azúcar, pan, heno, manzana, zanahoria dorada y manzana de oro con celo);
  - silla, armadura y cofre de burro/mula con `AnimalChest`, sonidos `mob.horse.armor`/`leather`;
  - encabritarse, pastar, boca y cola, sonidos de paso/galope, la mitad del daño de caída (también al jinete);
  - NBT con las claves de Java (`Type`, `Variant`, `Temper`, `Tame`, `OwnerName`, `Items`, `ArmorItem`,
    `SaddleItem`, `Bred`, `ChestedHorse`, `EatingHaystack`...), así que los mundos van y vienen con Java;
  - atributos: vida, velocidad y `horse.jumpStrength`; la cría hace la media de los padres más una tirada; caballo +
    burro = mula; mulas y caballos no muertos no crían.
- **IA con multiplicadores de Java** (1.2 / 1.0 / 0.7): `EntityHorse::setAIMoveSpeed` los multiplica por la base del
  atributo de velocidad. Así cada caballo usa su velocidad heredada, aunque el `EntityMoveHelper` del port siga la
  convención 1.5.2. Montado usa el atributo directamente, como Java.
- **Manadas**: comparten tipo y pelaje, como `EntityHorseGroupData`. `SpawnerAnimals::currentPack` numera cada
  manada, tanto en la generación como en el spawn natural; no hizo falta pasar `EntityLivingData` por todos los mobs.
- **Registro**:
  - `EntityList` con id 100 y huevo, nombre NBT "EntityHorse";
  - `RenderHorse(new ModelHorse(), 0.75f)` en `RenderManager`;
  - llanuras: (5, 2-6), en la generación y en SpawnerAnimals.
- **Botín 1.6.4**:
  - silla y armaduras en templos del desierto y de la selva, pasillo de la fortaleza, herrero de la aldea y minas
    (silla + armadura de hierro);
  - mazmorra con la tabla ponderada de 1.6.4. Falta la etiqueta de nombre, que es de su fase (TODO en el código).
  - La fortaleza del Nether no tiene cofres en este árbol (no es de caballos).
- **Mando**: se mantiene A para cargar y se suelta para saltar (contador de `EntityPlayerSP` como Java). La barra se
  bloquea 10 ticks después de cada salto. Agacharse baja del caballo.
  - La tecla de inventario (Y) montado abre el inventario del caballo, si está domado; si no, no abre nada (como
    Java). También para el jugador 2 en pantalla partida.
- **HUD**, en las dos interfaces (`renderPlayerStatusHudGeometry` es compartida, Legacy solo cambia el margen):
  - barra de salto en lugar de la de XP, y sin número de nivel mientras está;
  - corazones de la montura en lugar de la comida, en filas de 10 y hasta 30;
  - montado en cualquier cosa se oculta la comida, como 1.6.4.
  - La caché de HUD de PC/PS2 no se usa mientras se va montado.
- **Puntería**: el animal que montas solo se apunta si no hay otra cosa, como `getMouseOver` de 1.6.4. Así la cabeza
  del caballo no tapa bloques ni mobs (vale también para cerdo, barca y vagoneta: en 1.6.4 se baja agachándose).
- **Iconos del HUD**: `add_horse_assets.py` copia del `icons.png` de 1.6.4 los corazones de montura (x 52-105, y 9-17)
  y la barra de salto (y 84-93). En el `icons.png` 1.5.2 ahí había un hueco morado o nada.
  - Aplicado al data dir `build/port164-data` y al pak.
  - Los packs 1.5.2 descargados no traen esas celdas, así que con ellos la barra y los corazones no se verían
    (los packs 1.6/1.7 sí las traen).

## Pak 1.6.4 rehecho
- Respaldo: `respaldo-paks/20261215-164-204B/assets-164-antes-204B.pak`, md5 `03c471704df3c3fd113bc8f7bd4b0a44`.
- Nuevo `OptiCraft/1.6.4/assets.pak`: md5 **`e1d65e19a92974074c5f69a55d597583`**, 155 099 264 B.
- Comprobación: 2590 entradas, como antes; ChocoCraft 139; `assets/blocks164.png` sigue dentro.

## Compilación
Con `BUILD.lock`, `bx164.ps1`.
- La primera vez faltaba `#include "BlockGrass.h"`.
- Después:
  - `xbox-release-exp`: **exit 0**
  - `xbox-release`: **exit 0**
- 0 avisos de compilador; solo los LNK4229 de siempre.
- Los 4 XBE y el pak están copiados en `ClassicXboxLoader/.../OptiCraft/1.6.4/`.

## Probar en la consola (mundo nuevo, llanuras)
1. Que salgan manadas de caballos (alguna de burros) con pelajes y marcas variados, y potros que crecen poco a poco.
   Huevo de caballo en el creativo.
2. Domar: montar con la mano vacía, que encabrite, que te tire (humo), y al final corazones. Con comida doma antes.
3. Agachado + usar, o Y montado, abre el inventario: poner silla y armadura (sonidos); con la armadura se ve en el
   modelo. Burro + cofre: inventario 5x3, guardar, salir y volver a entrar (NBT).
4. Montado con silla:
   - que siga a la cámara, ande, retroceda despacio y suba bloques de 1;
   - mantener A, ver cómo se llena la barra, soltar y que salte; que el salto con barra llena sea mayor.
5. HUD en Java y en Legacy:
   - barra de salto y corazones del caballo (53 al principio, luego 15-30);
   - en barca o vagoneta no se ve la comida.
6. Criar dos caballos domados con zanahoria o manzana de oro (corazones). Caballo + burro = mula, sin cofre de
   armadura.
7. Matar: deja cuero, la silla, la armadura y el cofre con su contenido.
8. Mazmorras y templos nuevos: sillas y armaduras en los cofres.
9. Pantalla partida (jugador 2 montando); freeKB, fps y watchdog con varios caballos a la vista (caché de texturas
   de la parte A).

## Red: qué debe añadir la fase 9
- **Packet19EntityAction de 1.6.4 (protocolo 78)**: entero `auxData`.
  - Acción 6 = salto con `(int)(potencia*100)`; acción 7 = abrir el inventario del caballo.
  - Hoy, en multijugador, `EntityPlayerSP::func_110318_g` no envía nada y la tecla Y abre el inventario normal.
- **Packet27PlayerInput** (strafe, forward, salto, agacharse) mientras se va montado. En 1.6.4 el servidor mueve al
  caballo, y en el cliente `moveEntityWithHeading` solo anima.
- **Packet100OpenWindow tipo 11** con el id de entidad → `displayGUIHorse(entidad, new AnimalChest(título, localizado,
  slots))`.
- **Packet44UpdateAttributes**: velocidad, salto y vida del caballo. Los metadatos 16/19/20/21/22 tienen que llegar
  sin pasar por el remapeo de la fase 1.
- **Los traductores (189/340/PreFlattening)** que hoy convierten caballos y armaduras en vaca o nada: ya existe la
  entidad con id 100, así que pueden pasarla tal cual.
- No se ha tocado ningún traductor.
