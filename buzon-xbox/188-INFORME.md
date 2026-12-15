# Informe 188 (agy) — Arreglos auditoría Java 1.5.2

- **Worktree / rama:** `wt-agy-escudo`, rama `agy-arreglos-auditoria` (base `5b50e659`, HEAD `d8383623`).
- **Compilación verificada (bajo `BUILD.lock`, `chcp 65001`):**
  - `xbox-release`: **OK** (0 errores, 0 warnings; `bin/xbox/iso/default.xbe` = 7.208.960 bytes).
  - `xbox-release-exp`: **OK** (0 errores, 0 warnings; `bin/xbox-exp/iso/default.xbe` = 7.225.344 bytes; ISO `OptiCraft.iso` = 101.349.172 bytes).
- **Paridad:** todos los cambios están en código común `src/net/minecraft/src/` (sin `#if PLATFORM_XBOX`), listos para integrarse en Xbox 1.5.2 (`wt-build-152`) y portarse a PS2 1.5.2 (`wt-152-ps2`). No se ha tocado ningún otro worktree.

## Commits

1. `56bbf08a` — `#1`, `#2`, `#17`, `#18` (hoppers/droppers cofre doble y vagonetas sin inventario, agua infinita, invisibilidad/sigilo, curva XP 1.5.2).
2. `563b9465` — `#3`, `#8`, `#9`, `#10`, `#11` (XP mena redstone/spawner, manzana dorada encantada, disco `wait` + 12 discos creeper, libro/cartel x3, caña con zanahoria con copia de NBT).
3. `4284027f` — `#21` (títulos de contenedores incluido Dropper y persistencia `CustomName` del yunque).
4. `ed0100ee` — `#14`, `#15`, `#16` (libros encantados con NBT en las 7 tablas de cofres, vagonetas con cofre en mineshafts, cacao en jungla).
5. `6332519c` — `#4`, `#5`, `#6`, `#7`, `#13`, `#19`, `#20` (pigmen desde portales, dispensador equipa calabaza/calavera a jugadores, faro ambient, `SkullOwner` NBT al romper, spawns brujas/slimes pantano, `/effect` y `/testfor`, polvo de hueso gradual).
6. `dd932c39` — `#12` (parte 1): `EntityLiving::equipment[5]`, `equipmentDropChances[5]`, `canPickUpLoot`, `persistenceRequired`, `CustomName`/`CustomNameVisible` (DataWatcher 5/6), `addRandomArmor`, `enchantEquipment`, `dropEquipment`, pickup en `onLivingUpdate`, NBT y `ItemMonsterPlacer` + `EnchantmentHelper`.
7. `0a5f34e4` — `#12` (parte 2) + `#5` completo: armadura/armas en zombis, esqueletos y hombres-cerdo zombi, casco protege del sol, combate cuerpo a cuerpo con daño/encantamientos del arma en mano, y dispensador equipando mobs elegibles (`canPickUpLoot`).
8. `a77c16b3` — `#12` (parte 3): renderizado de armadura y calabaza/calavera en `RenderBiped` y `RenderZombie`, etiqueta `CustomName` en `RenderLiving`, y fast-paths de RAM/FPS (`!hasAnyArmor()`, `customNameCached`, tablas estáticas de texturas).
9. `d8383623` — `#12` (fix de compilación): forward-declaration `class Item;` en `EntityLiving.h` y `TileEntitySkullRenderer::renderSkull` en `RenderBiped.cpp`.

---

## Detalle por hallazgo

### #1 — Tolvas y soltadores con cofres dobles y vagonetas vacías
- **Commit:** `56bbf08a`
- **Ficheros:**
  - `src/net/minecraft/src/BlockChest.h:31-34`, `src/net/minecraft/src/BlockChest.cpp:301-366` (`BlockChest::getInventory`, usando `InventoryLargeChest` y respetando bloques opacos/ocelotes encima).
  - `src/net/minecraft/src/TileEntityHopper.h:11-52,98-99,106`, `src/net/minecraft/src/TileEntityHopper.cpp:206-251,416-505` (wrapper RAII `HopperInventoryHandle` para liberar `InventoryLargeChest` temporales sin fugas en 64 MB RAM; filtro `ent->isDead` y `inv->getSizeInventory() > 0` para ignorar vagonetas vacías/TNT/horno).
  - `src/net/minecraft/src/BlockDropper.cpp:138-139` (`acquireInventoryAtLocation`).
- **Cómo probar:** colocar un cofre doble y conectar una tolva entrando y otra saliendo; verificar que recorren los 54 slots y que una vagoneta vacía encima de una tolva no bloquea la absorción de ítems. Hacer lo mismo con un soltador apuntando a una mitad del cofre doble.

### #2 — Agua infinita sobre agua profunda (`j - 1`)
- **Commit:** `56bbf08a`
- **Ficheros:** `src/net/minecraft/src/BlockFlowing.cpp:88-90` (`world->getBlockMetadata(i, j - 1, k) == 0`).
- **Cómo probar:** cavar una piscina de 3×3×2 de agua en calma, recoger un cubo de la superficie central y comprobar que el bloque de superficie se regenera como fuente (sin corriente residual).

### #3 — XP de mena de redstone y generador de monstruos
- **Commit:** `563b9465`
- **Ficheros:**
  - `src/net/minecraft/src/BlockRedstoneOre.h:21-22`, `src/net/minecraft/src/BlockRedstoneOre.cpp:68-78` (1–5 XP si no es Toque de Seda).
  - `src/net/minecraft/src/BlockMobSpawner.h:14-15`, `src/net/minecraft/src/BlockMobSpawner.cpp:17-25` (15–43 XP).
- **Cómo probar:** picar mena de redstone con pico de hierro normal (suelta orbes XP) y con Toque de Seda (no suelta XP); romper un mob spawner y comprobar los orbes XP (15–43).

### #4 — Hombres-cerdo zombi desde portales del Nether en el Overworld
- **Commit:** `6332519c`
- **Ficheros:**
  - `src/net/minecraft/src/ItemMonsterPlacer.h:18`, `src/net/minecraft/src/ItemMonsterPlacer.cpp:81-110` (`spawnCreatureEntity` devuelve `Entity *`).
  - `src/net/minecraft/src/BlockPortal.h:11`, `src/net/minecraft/src/BlockPortal.cpp:14-39` (`setTickOnLoad(true)` y `updateTick` con `worldType == 0`, `random.nextInt(2000) < difficultySetting` y `timeUntilPortal = getPortalCooldown()`).
- **Cómo probar:** en dificultad Normal/Difícil, construir un portal del Nether grande (o varios portales) en el Overworld y esperar random ticks: aparecen hombres-cerdo zombi junto a la base del portal sin re-teletransportarse al instante.

### #5 — Dispensador equipa armadura, calabaza y calavera a jugadores y mobs elegibles
- **Commits:** `6332519c` (jugadores) y `0a5f34e4` (mobs elegibles con `#12`).
- **Ficheros:** `src/net/minecraft/src/BlockDispenser.cpp:509-571` (`EntityLiving::getArmorPosition`, `EntitySelectorArmoredMob`: `isEntityAlive()`, slot vacío, `canPickUpLootEnabled() || isPlayer()`, `setEquipmentDropChance(pos, 2.0f)`, `setPersistenceRequired(true)`).
- **Cómo probar:** colocar un jugador o un zombi/esqueleto con `CanPickUpLoot` delante de un dispensador cargado con armadura, calabaza o calavera y activarlo: el objeto se equipa en la ranura correspondiente (visible en el mob) y al morir el mob lo suelta con 100% de probabilidad.

### #6 — Partículas `ambient` del faro
- **Commit:** `6332519c`
- **Ficheros:** `src/net/minecraft/src/TileEntityBeacon.cpp:117-121` (`PotionEffect(..., true)`).
- **Cómo probar:** activar un faro con pirámide y ponerse en su radio: los efectos del faro muestran partículas translúcidas `ambient` en lugar de opacas.

### #7 — Cabeza de jugador conserva `SkullOwner` al romperse
- **Commit:** `6332519c`
- **Ficheros:** `src/net/minecraft/src/BlockSkull.cpp:105-117`.
- **Cómo probar:** colocar una cabeza de jugador (`damage = 3`) con NBT `SkullOwner`, romperla en Supervivencia y comprobar que el ítem soltado conserva el dueño/nombre.

### #8 — Receta de manzana dorada encantada
- **Commit:** `563b9465`
- **Ficheros:** `src/net/minecraft/src/CraftingManager.cpp:133-135` (8 bloques de oro + 1 manzana roja -> `Item::appleGold`, damage `1`).
- **Cómo probar:** en mesa de crafteo rodear una manzana con 8 bloques de oro: produce la manzana dorada encantada (brillo morado, regeneración IV + resistencia + resistencia al fuego).

### #9 — Disco musical `"wait"` (ID 2267) y 12 discos en Creepers
- **Commit:** `563b9465`
- **Ficheros:**
  - `src/net/minecraft/src/Item.h:278-279`, `src/net/minecraft/src/Item.cpp:240,698-699,849-858` (ID interno `2011` -> `shiftedIndex 2267`; comprobado sin colisiones con ChocoCraft ni `NewFeatures.h`; icono `record_wait.png` ya en `Texture152Atlas.h:445`, pestaña Misc ya en `CreativeTabs.cpp:600`, audio `wait.ogg` ya en streaming, señal comparador 12 automática por `BlockJukeBox.cpp:91`).
  - `src/net/minecraft/src/EntityCreeper.cpp:132-150` (`rand.nextInt(12)` usando `recordWait - record13 + 1`).
- **Cómo probar:** `/give @p 2267 1`, insertarlo en un tocadiscos (suena `"C418 - wait"` y el comparador emite señal 12). Hacer que un esqueleto mate varios creepers: también pueden soltar `11` y `wait`.

### #10 — Recetas de libro (3 papel + 1 cuero, shapeless) y cartel (×3)
- **Commit:** `563b9465`
- **Ficheros:** `src/net/minecraft/src/CraftingManager.cpp:66-67,95-96`.
- **Cómo probar:** craftear un libro con 3 papeles + 1 cuero en cualquier orden (3 papeles solos ya no funcionan); craftear un cartel (6 tablones + 1 palo) y comprobar que entrega 3 unidades.

### #11 — Receta de caña con zanahoria con forma 2×2 y copia de NBT
- **Commit:** `563b9465`
- **Ficheros:**
  - `src/net/minecraft/src/ShapedRecipes.h:19-20,36`, `src/net/minecraft/src/ShapedRecipes.cpp:82-111` (`func_92100_c()` y clonación de `NBTTagCompound` del ingrediente).
  - `src/net/minecraft/src/CraftingManager.h:12,57`, `src/net/minecraft/src/CraftingManager.cpp:164-165,178,223-225`.
- **Cómo probar:** renombrar una caña de pescar en el yunque y craftear la caña con zanahoria en diagonal (`# `, ` X`): solo funciona con ese patrón y la caña resultante hereda el nombre personalizado.

### #12 — Armadura y equipo de mobs, pickup, casco contra sol, `CustomName` y `PersistenceRequired`
- **Commits:** `dd932c39`, `0a5f34e4`, `a77c16b3`, `d8383623`.
- **Ficheros:**
  - Núcleo `EntityLiving`: `src/net/minecraft/src/EntityLiving.h:18,234-268,354-360`, `src/net/minecraft/src/EntityLiving.cpp:100-105,171-252,541-552,1211-1242,1347,1557-1645,1826-1907,2137-2142,2433-2642` (`equipment[5]`, `equipmentDropChances[5]`, `canPickUpLoot`, `persistenceRequired`, DataWatcher IDs `5`/`6` libres comprobados en todo el codebase, `addRandomArmor`, `enchantEquipment`, `dropEquipment`, `getTotalArmorValue`, protección de armadura encantada en `applyPotionDamageCalculations`, pickup con comparación de armas/armaduras en `onLivingUpdate`, `despawnEntity` respetando `persistenceRequired`, NBT `Equipment`/`DropChances`/`CanPickUpLoot`/`PersistenceRequired`/`CustomName`/`CustomNameVisible`).
  - Encantamientos y huevos de generar: `src/net/minecraft/src/EnchantmentHelper.h:23-29`, `src/net/minecraft/src/EnchantmentHelper.cpp:147-209` (`getLastActiveItems` devuelve los 5 slots de `EntityLiving`; sobrecargas de daño/empujón/aspecto ígneo para `EntityLiving`), `src/net/minecraft/src/ItemMonsterPlacer.cpp:72-84` (copia nombre del huevo renombrado en yunque al mob spawneado).
  - Mobs y combate:
    - `src/net/minecraft/src/EntityMob.h:23-24`, `src/net/minecraft/src/EntityMob.cpp:70-121` (`getAttackStrength` + Sharpness/Knockback/Fire Aspect de armas en mano).
    - `src/net/minecraft/src/EntityZombie.h:37-54`, `src/net/minecraft/src/EntityZombie.cpp:96-141,233-262,333-341` (`getTotalArmorValue` = armadura + 2 con tope 20, casco protege del sol con desgaste de durabilidad, `addRandomArmor`, `initCreature`, `getAttackStrength`).
    - `src/net/minecraft/src/EntitySkeleton.h:39-59`, `src/net/minecraft/src/EntitySkeleton.cpp:118-242,295-299,365-376` (`addRandomArmor`, `initCreature` con armadura/encantamiento y compatibilidad `WitherSkeletonSpawn1165`, casco protege del sol con desgaste, `setCurrentItemOrArmor(0, ...)` actualiza `setCombatTask()`, fallback para mundos guardados viejos).
    - `src/net/minecraft/src/EntityPigZombie.h:35-38`, `src/net/minecraft/src/EntityPigZombie.cpp:50-70,191-197` (`addRandomArmor` con espada de oro en slot 0, `getAttackStrength`, `enchantEquipment` vía `EntityZombie::initCreature`).
  - Renderizado:
    - `src/net/minecraft/src/ModelZombie.h:10-11`, `src/net/minecraft/src/ModelZombie.cpp:10-14` (`ModelZombie(scale, isArmor)`).
    - `src/net/minecraft/src/RenderBiped.h:13-29`, `src/net/minecraft/src/RenderBiped.cpp:18-227` (`shouldRenderPass`, `renderArmorOverlay`, render de armadura tintada/encantada y de calabaza/calavera en cabeza en `renderEquippedItems`).
    - `src/net/minecraft/src/RenderZombie.h:19,28-32`, `src/net/minecraft/src/RenderZombie.cpp:10-58` (modelos de armadura para zombi y aldeano zombi).
    - `src/net/minecraft/src/RenderLiving.cpp:323-336` (etiqueta flotante `CustomName` cuando `CustomNameVisible` o cuando el jugador apunta al mob a ≤ 64 bloques).
- **RAM y FPS (diseño y medición disponible):**
  - **RAM:** 6 instancias singleton de modelos de armadura compartidas entre `RenderBiped` (2) y `RenderZombie` (4), nunca por mob ni por frame (< 8 KB estáticos en total). Por entidad `EntityLiving`: +48 bytes (`equipment[5]` + `equipmentDropChances[5]` + 3 flags), 0 bytes de `ItemStack` cuando no lleva equipo. Tablas estáticas `kBipedArmorTextures`/`kBipedArmorOverlayTextures`: **0 allocaciones en heap por frame** al renderizar armadura.
  - **FPS:** fast-path `if (!entityLiving->hasAnyArmor()) return -1;` en `RenderBiped::shouldRenderPass` (4 comparaciones de puntero; coste nulo en mobs sin armadura) y flag `customNameCached` en `EntityLiving::hasCustomNameTag()` (evita búsquedas en `DataWatcher` en mobs sin nombre).
  - **Pendiente en consola:** no hay Xbox conectada en esta sesión, por lo que los FPS en hardware real con varios zombis/esqueletos acorazados en pantalla quedan pendientes de medir en consola al integrar.
- **Cómo probar:**
  1. En dificultad Normal/Difícil, generar zombis y esqueletos con huevos de generar: algunos salen con armadura (incluso encantada con brillo morado) y armas encantadas; los zombis/esqueletos con casco no arden al sol de día hasta que se rompe el casco.
  2. Tirar una espada de diamante y armadura cerca de un zombi que recoge objetos (o equiparle con un dispensador): las recoge, se ven renderizadas sobre el mob, no despawnea al alejarse (`PersistenceRequired`), y al matarlo suelta el equipo recogido.
  3. Renombrar un huevo de generar en el yunque, generar el mob, apuntarle con la mira (aparece su nombre encima) y recargar el mundo: conserva nombre, equipo y persistencia.

### #13 — Brujas solo en cabañas de pantano + slimes en pantano
- **Commit:** `6332519c`
- **Ficheros:**
  - `src/net/minecraft/src/BiomeGenBase.cpp:116` (eliminada `EntityWitch` de `spawnableMonsterList` global).
  - `src/net/minecraft/src/BiomeGenSwamp.cpp:21-22` (añadido `EntitySlime` con peso `1`, grupo `1..1`).
- **Cómo probar:** esperar de noche en praderas/bosques (no deben aparecer brujas fuera de Witch Huts) y en pantano en superficie de noche (aparecen slimes además de las brujas en cabañas).

### #14 — Libros encantados con NBT en cofres de mazmorras y estructuras
- **Commit:** `ed0100ee`
- **Ficheros:**
  - `src/net/minecraft/src/WeightedRandomChestContent.h:26-31`, `src/net/minecraft/src/WeightedRandomChestContent.cpp:29-59,108-128` (preservación de `NBTTagCompound` mediante `std::shared_ptr<NBTTagCompound>` + `appendEntry` equivalente a `func_92080_a`).
  - `src/net/minecraft/src/WorldGenDungeons.cpp:107-124` (`nextInt(12)` + `func_92109_a`).
  - `src/net/minecraft/src/ComponentScatteredFeatureDesertPyramid.cpp:246-268` (`func_92114_b`).
  - `src/net/minecraft/src/ComponentScatteredFeatureJunglePyramid.cpp:211-225,264-278` (`func_92114_b` en ambos cofres).
  - `src/net/minecraft/src/ComponentStrongholdChestCorridor.cpp:90-103` (`func_92114_b`).
  - `src/net/minecraft/src/ComponentStrongholdLibrary.cpp:145-173` (`func_92112_a(random, 1, 5, 2)` en ambos cofres).
  - `src/net/minecraft/src/ComponentStrongholdRoomCrossing.cpp:144-159` (`func_92114_b`).
  - `src/net/minecraft/src/ComponentMineshaftCorridor.cpp:233-265` (`func_92114_b`).
- **Nota RNG:** en todos los sitios se evalúa `book->func_92114_b(random)` / `func_92112_a(...)` en una sentencia previa a `rolls = ... + random.nextInt(...)` para mantener el orden exacto de llamadas a `Random` de Java 1.5.2 sin alterar el terreno.
- **Cómo probar:** crear un mundo nuevo con una semilla con templo del desierto/stronghold/mazmorra y abrir sus cofres: aparecen libros encantados con encantamiento válido (`StoredEnchantments`) usable en yunque.

### #15 — Vagonetas con cofre en minas abandonadas
- **Commit:** `ed0100ee`
- **Ficheros:**
  - `src/net/minecraft/src/StructureComponent.h:53` (`virtual generateStructureChestContents`).
  - `src/net/minecraft/src/ComponentMineshaftCorridor.h:29-35`, `src/net/minecraft/src/ComponentMineshaftCorridor.cpp:166-191,233-265` (sobrescribe `generateStructureChestContents` colocando un raíl y spawneando `EntityMinecartChest` relleno con botín de mina + libro encantado).
- **Cómo probar:** explorar un mineshaft recién generado en chunks nuevos: el botín de los pasillos aparece dentro de vagonetas con cofre sobre raíles en lugar de bloques de cofre.

### #16 — Vainas de cacao en árboles de jungla
- **Commit:** `ed0100ee`
- **Ficheros:** `src/net/minecraft/src/WorldGenTrees.cpp:170-192` (solo si `growVines` es true, `random.nextInt(5) == 0 && height > 5`, mismas llamadas a `random` y `Direction::rotateOpposite` que `WorldGenTrees.java:136-152`).
- **Cómo probar:** explorar un bioma de jungla recién generado: los árboles de jungla pequeños (altura > 5) generan vainas de cacao pegadas al tronco.

### #17 — Invisibilidad, sigilo y `isEntityAlive` en detección de mobs
- **Commit:** `56bbf08a`
- **Ficheros:** `src/net/minecraft/src/World.cpp:7202-7229` (`World::getClosestVulnerablePlayer`).
- **Cómo probar:** beber una poción de Invisibilidad sin armadura y acercarse a zombis/esqueletos: solo detectan a ~7% del rango (~1.1 bloques); con armadura completa detectan a 70%; agachado (`sneak`) el rango se reduce al 80%.

### #18 — Curva de experiencia Java 1.5.2
- **Commit:** `56bbf08a`
- **Ficheros:** `src/net/minecraft/src/EntityPlayer.cpp:1758-1765` (`xpBarCap`: 17 hasta nivel 15, `+3` por nivel de 15 a 29, `+7` por nivel desde 30; mundos existentes conservan su `experienceLevel` y `experienceTotal` sin recalcular).
- **Cómo probar:** usar `/xp 17 @p` desde nivel 0 (sube a nivel 1), repetir hasta nivel 15 (sigue pidiendo 17 por nivel), a nivel 16 pide 20 y a nivel 30 pide 62.

### #19 — Comandos `/effect` y `/testfor`
- **Commit:** `6332519c`
- **Ficheros:** `src/net/minecraft/src/commands/ServerCommandManager.cpp:1500-1597,1628-1629` (`CommandEffect` y `ServerCommandTestFor`).
- **Cómo probar:**
  - `/effect @p 1 30 1` aplica Velocidad II 30s; `/effect @p 1 0` lo elimina.
  - En un bloque de comandos con un comparador saliendo de él: poner `/testfor @p[r=5]` y activarlo con redstone; al estar a ≤5 bloques el comparador se enciende, al alejarse se apaga.
- **Qué no se hizo (`/debug`):** `CommandDebug.java` depende del `Profiler` jerárquico del servidor JVM (`Profiler.getProfilingData` + volcado `profile-results-*.txt`), que no existe en este motor de consola; no era trivial ni útil en Xbox/PS2, por lo que se omitió.

### #20 — Polvo de hueso gradual (Java 1.5.2)
- **Commit:** `6332519c`
- **Ficheros:**
  - `src/net/minecraft/src/BlockSapling.h:13-14`, `src/net/minecraft/src/BlockSapling.cpp:22-36` (`markOrGrowMarked`).
  - `src/net/minecraft/src/ItemDye.cpp:92-105` (brotes: 45% a `markOrGrowMarked`; setas: 40% a `fertilizeMushroom`).
  - `src/net/minecraft/src/BlockCrops.cpp:42-46` (`+2..5` etapas, tope 7).
  - `src/net/minecraft/src/BlockStem.cpp:73-77` (`+2..5` etapas, tope 7).
- **Cómo probar:** aplicar polvo de hueso a trigo/zanahorias/patatas/tallos (crecen 2–5 fases por uso, necesitando 2–4 polvos de hueso) y a brotes/setas (consumen polvo de hueso y requieren varios intentos).

### #21 — Títulos de contenedores (Dropper) y nombres del yunque (`CustomName`)
- **Commit:** `4284027f`
- **Ficheros:**
  - `src/net/minecraft/src/IInventory.h:22-23`, `src/net/minecraft/src/InventoryLargeChest.h:15`, `src/net/minecraft/src/InventoryLargeChest.cpp:21-34`.
  - `src/net/minecraft/src/TileEntityChest.{h,cpp}`, `TileEntityFurnace.{h,cpp}`, `TileEntityEnchantmentTable.{h,cpp}`, `TileEntityBeacon.{h,cpp}` + `override` en `TileEntityDispenser.h`, `TileEntityHopper.h`, `TileEntityBrewingStand.h`.
  - `onBlockPlacedBy`: `BlockChest.cpp:100-112`, `BlockFurnace.cpp:153-165`, `BlockDispenser.cpp:604-616`, `BlockDropper.cpp:66-78`, `BlockHopper.{h,cpp}`, `BlockBrewingStand.{h,cpp}`, `BlockEnchantmentTable.{h,cpp}`, `BlockBeacon.{h,cpp}`.
  - GUIs: `GuiDispenser.{h,cpp}`, `GuiFurnace.cpp`, `GuiBrewingStand.cpp`, `GuiChest.cpp`, `GuiHopper.cpp`, `GuiEnchantment.{h,cpp}`.
- **Cómo probar:** abrir un Soltador normal (muestra `"Dropper"`, no `"Dispenser"`); renombrar un cofre, horno, dispensador, soltador, tolva, soporte de pociones o mesa de encantamientos en el yunque, colocarlo, abrirlo y recargar el mundo: el título mantiene el nombre personalizado.
