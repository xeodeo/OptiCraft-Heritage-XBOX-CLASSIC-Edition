# Informe 187 (agy) — Auditoría 1.5.2 frente a Java 1.5.2

- **Árbol auditado:** `wt-agy-escudo`, rama `agy-auditoria-152` (`5b50e659`)
- **Referencia Java:** `mcp-diff\src152\net\minecraft\src` (1464 clases)
- **Estado general del port:** muy alto. Los **157/157 bloques**, **22/22 encantamientos**, **20/20 pociones**, **27/27 logros**, **7/7 gamerules** (todos consultados en juego), redstone analógica 0–15, bloqueo de repetidores, comparadores en sus 10 fuentes, marcador (`Scoreboard`), y pantallas principales de 1.5.2 (yunque, faro, tolva, libro, comercio, superplano, bloque de comandos) están implementados.

## Resumen de hallazgos
- **4 faltas graves (`rompe`)**
- **12 diferencias visibles (`visible`)**
- **5 detalles menores (`menor`)**
- *(No se repiten las faltas ya conocidas: tirones del Wither, opción Legacy Creative, servidor dedicado/Realms/demo/snooper/LAN/cripto ni dimensión única cargada.)*

---

## 1. Bloques

1. **`[rompe]` Tolvas y soltadores solo ven media caja en cofres dobles y chocan con vagonetas vacías**
   - Qué es: `TileEntityHopper::getInventoryAtLocation` devuelve el `TileEntityChest *` simple sin resolver `BlockChest::getInventory()` (`InventoryLargeChest`), así que una tolva o soltador conectado a un cofre doble solo rellena/vacía las 27 ranuras de la mitad que toca. Además, como `EntityMinecart` hereda `IInventory` en todos sus tipos (`EntityMinecart.h:17`), una vagoneta normal/TNT/horno sobre una tolva devuelve un `IInventory` de tamaño 0 y bloquea la recogida de ítems del suelo, sin filtrar `isDead`.
   - Java: `TileEntityHopper.java:353`
   - Nuestro: `src/net/minecraft/src/TileEntityHopper.cpp:416-448` (también afecta a `src/net/minecraft/src/BlockDropper.cpp:124`)

2. **`[visible]` Agua infinita rota sobre agua profunda (regresión 1.2.5)**
   - Qué es: al comprobar si debajo hay una fuente de agua para regenerar un bloque fuente, lee el metadata del bloque actual `(i, j, k)` en vez del inferior `(i, j - 1, k)`. Como el bloque actual está fluyendo (`meta != 0`), la condición nunca se cumple y sacar agua de lagos/océanos deja hoyos con corriente (arreglo clave de Java 1.5).
   - Java: `BlockFlowing.java:57`
   - Nuestro: `src/net/minecraft/src/BlockFlowing.cpp:88`

3. **`[visible]` Mena de redstone y generador de mobs no sueltan XP al romperse**
   - Qué es: faltan `dropBlockAsItemWithChance` con `dropXpOnBlockBreak` en `BlockRedstoneOre` (1–5 XP) y `BlockMobSpawner` (15–43 XP). (`BlockOre.cpp:43-71` sí da XP para carbón, diamante, esmeralda, lapislázuli y cuarzo.)
   - Java: `BlockRedstoneOre.java:74`, `BlockMobSpawner.java:29`
   - Nuestro: `src/net/minecraft/src/BlockRedstoneOre.cpp` (no implementa `dropBlockAsItemWithChance`), `src/net/minecraft/src/BlockMobSpawner.cpp:1-16`

4. **`[visible]` Los portales del Nether en el Overworld nunca generan Zombie Pigmen**
   - Qué es: `BlockPortal` no implementa `updateTick` (en Java 1.5.2 cada tick aleatorio tiene `difficultySetting / 2000` de generar un `PigZombie` con cooldown de portal).
   - Java: `BlockPortal.java:12-28`
   - Nuestro: `src/net/minecraft/src/BlockPortal.cpp` (no existe `updateTick`)

5. **`[visible]` El dispensador solo equipa armadura a jugadores (no a mobs ni calabazas/calaveras)**
   - Qué es: en Java 1.5.2 el dispensador equipa armaduras, calabazas y calaveras sobre cualquier `EntityLiving` elegible (`EntitySelectorArmoredMob`: jugadores, zombis, esqueletos, aldeanos). En nuestro código solo comprueba `ItemArmor` y solo sobre `EntityPlayer`.
   - Java: `BehaviorDispenseArmor.java:14-31`
   - Nuestro: `src/net/minecraft/src/BlockDispenser.cpp:509-553`

6. **`[menor]` El faro aplica efectos sin bandera `ambient = true`**
   - Qué es: `TileEntityBeacon::addEffectsToPlayers` crea `PotionEffect(eff, 180, amp)` sin `ambient = true`, por lo que las partículas del faro son opacas en vez de traslúcidas.
   - Java: `TileEntityBeacon.java:43`
   - Nuestro: `src/net/minecraft/src/TileEntityBeacon.cpp:117-120`

7. **`[menor]` Romper una calavera de jugador no conserva el tag `SkullOwner`**
   - Qué es: `BlockSkull::onBlockRemoval` suelta `new ItemStack(Item::skull, 1, dmg)` sin copiar `extraType` (`SkullOwner`) al NBT del ítem.
   - Java: `BlockSkull.java:103`
   - Nuestro: `src/net/minecraft/src/BlockSkull.cpp:102-104`

---

## 2. Ítems y recetas

8. **`[rompe]` Falta la receta de la Manzana Dorada Encantada (Notch Apple)**
   - Qué es: `ItemAppleGold.cpp:31-45` implementa sus efectos (Regeneración IV, Resistencia, Resistencia al Fuego) y brillo, pero `CraftingManager.cpp` solo registra la manzana dorada normal (8 pepitas de oro) y omite la de 8 bloques de oro + manzana (`Item::appleGold, 1, 1`).
   - Java: `CraftingManager.java:106`
   - Nuestro: `src/net/minecraft/src/CraftingManager.cpp:131` (falta la segunda receta)

9. **`[visible]` Falta el disco musical `"wait"` (`recordWait`) y los creepers solo sueltan 10 discos**
   - Qué es: `Item.cpp` registra `record13`..`record11` (IDs 2000–2010) y omite `recordWait` (ID 2011 / shifted 2267), pese a que `wait.ogg` ya está en los assets. Además, `EntityCreeper` hace `record13 + rand.nextInt(10)` (10 discos: omite `record11` y `recordWait`, frente a los 12 de Java 1.5.2).
   - Java: `Item.java:203`, `EntityCreeper.java:124`
   - Nuestro: `src/net/minecraft/src/Item.cpp:686-696`, `src/net/minecraft/src/EntityCreeper.cpp:134,142`

10. **`[visible]` Recetas de Libro y Cartel ancladas en 1.2.5**
    - Qué es: `Item::book` se craftea con 3 de papel en vertical sin cuero (en 1.5.2 es shapeless `3 papel + 1 cuero`) e `Item::sign` produce **1** cartel en vez de **3**.
    - Java: `CraftingManager.java:29` (libro), `CraftingManager.java:62` (cartel ×3)
    - Nuestro: `src/net/minecraft/src/CraftingManager.cpp:66` (libro), `src/net/minecraft/src/CraftingManager.cpp:94` (cartel ×1)

11. **`[menor]` Caña con zanahoria (`carrotOnAStick`) no copia encantamientos/NBT de la caña**
    - Qué es: está registrada como `addShapelessRecipe` simple; en Java 1.5.2 es shaped con `.func_92100_c()` para conservar encantamientos/nombre de la caña usada.
    - Java: `CraftingManager.java:96`
    - Nuestro: `src/net/minecraft/src/CraftingManager.cpp:160`

*(Horno `FurnaceRecipes.cpp` verificado 19/19 recetas y valores de XP idénticos a Java 1.5.2; `RecipesDyes`, `RecipesIngots`, `RecipesFood`, `RecipesCrafting`, `RecipesArmorDyes`, `RecipeFireworks`, `RecipesMapCloning`, `RecipesMapExtending` presentes y correctos.)*

---

## 3. Mobs y su IA

12. **`[visible]` Sin armadura/equipo aleatorio en mobs ni `CustomName` en `EntityLiving`**
    - Qué es: `EntityLiving` no tiene el array `equipment[5]`, ni `addRandomArmor()`, ni `enchantEquipment()`, ni `dropEquipment()`, ni render de armadura en `RenderBiped`. En consecuencia, zombis, esqueletos y pigmen nunca spawnean con armadura ni arcos/espadas encantados (ni los protegen del sol con casco). `EntityZombie` solo tiene un único `heldItemInstance`. Tampoco existe `CustomName`/`CustomNameVisible` en `EntityLiving` (fuera de `EntityChocobo`), así que renombrar un huevo generador en el yunque no nombra al mob.
    - Java: `EntityLiving.java:1105,1861`, `EntityZombie.java:196`, `EntitySkeleton.java:214`, `ItemMonsterPlacer.java:61`
    - Nuestro: `src/net/minecraft/src/EntityLiving.h`, `src/net/minecraft/src/EntityZombie.cpp:229-255`, `src/net/minecraft/src/EntitySkeleton.cpp:121-150`, `src/net/minecraft/src/ItemMonsterPlacer.cpp:97`

13. **`[menor]` Spawn de brujas en todo el Overworld y peso de slimes en pantano**
    - Qué es: `BiomeGenBase.cpp` incluye `EntityWitch` en el spawn general del Overworld (comportamiento de Java 1.7+; en 1.5.2 solo nacen en cabañas de pantano, que también tenemos en `ComponentScatteredFeatureSwampHut.cpp:84` y `ChunkProviderGenerate.cpp:1203`). Por otro lado, `BiomeGenSwamp.cpp` no añade la entrada extra de `EntitySlime` (peso 1; `BiomeGenBase` ya lleva peso 10 y `EntitySlime.cpp:17` sí aplica la fase lunar).
    - Java: `BiomeGenBase.java`, `BiomeGenSwamp.java:16`
    - Nuestro: `src/net/minecraft/src/BiomeGenBase.cpp`, `src/net/minecraft/src/BiomeGenSwamp.cpp:9-19`

*(Verificados conformes: Wither, Bruja IA/pociones/drops, Murciélago, Aldeanos y comercio incluyendo libros encantados, Zombi aldeano + curación + bebés, Esqueleto Wither + efecto Wither, Spider Jockeys en `SpawnerAnimals.cpp:509`, Gólem de hierro.)*

---

## 4. Generación y estructuras

14. **`[visible]` Libros encantados (`Item::enchantedBook`) ausentes en TODOS los cofres de estructuras y mazmorras**
    - Qué es: las 7 tablas de botín de 1.5.2 (mazmorras, templos de desierto y jungla, minas abandonadas, pasillos/bibliotecas/cruces de fortalezas) no añaden `Item::enchantedBook` (introducido en 1.4.6). En particular las bibliotecas de fortaleza deberían generar 1–5 libros encantados por cofre.
    - Java: `WorldGenDungeons.java:137`, `ComponentScatteredFeatureDesertPyramid.java:243`, `ComponentScatteredFeatureJunglePyramid.java:177`, `ComponentMineshaftCorridor.java:205`, `ComponentStrongholdChestCorridor.java:76`, `ComponentStrongholdLibrary.java:128`, `ComponentStrongholdRoomCrossing.java:134`
    - Nuestro: `src/net/minecraft/src/WorldGenDungeons.cpp:104-119`, `src/net/minecraft/src/ComponentScatteredFeatureDesertPyramid.cpp:19-26,245`, `src/net/minecraft/src/ComponentScatteredFeatureJunglePyramid.cpp:28-35,210,250`, `src/net/minecraft/src/ComponentMineshaftCorridor.cpp:202,205`, `src/net/minecraft/src/ComponentStrongholdChestCorridor.cpp:17-32`, `src/net/minecraft/src/ComponentStrongholdLibrary.cpp:16-21`, `src/net/minecraft/src/ComponentStrongholdRoomCrossing.cpp:17-25`

15. **`[visible]` Minas abandonadas generan cofres normales en vez de vagonetas con cofre**
    - Qué es: en Java 1.5 los cofres de minas abandonadas pasaron a ser `EntityMinecartChest` sobre raíles; nuestro generador sigue colocando bloques de cofre (1.2.5).
    - Java: `ComponentMineshaftCorridor.java:155`
    - Nuestro: `src/net/minecraft/src/ComponentMineshaftCorridor.cpp:202,205`

16. **`[visible]` Los árboles de jungla no generan vainas de cacao silvestres**
    - Qué es: `WorldGenTrees.cpp` no coloca bloques `Block::cocoaPlant` en los troncos de jungla durante la generación (y ningún otro `WorldGen*.cpp` lo hace), por lo que en supervivencia el cacao solo sale en cofres de mazmorra.
    - Java: `WorldGenTrees.java:146`
    - Nuestro: `src/net/minecraft/src/WorldGenTrees.cpp` (sin referencia a `cocoaPlant`)

*(Verificados presentes: templo del desierto, templo de jungla con dispensadores de flechas, cabaña de bruja con bruja/caldero/maceta, cultivos de zanahoria y patata en aldeas, mena de esmeralda y piedra de silverfish en Extreme Hills, pozos del desierto, fortalezas del Nether y del End.)*

---

## 5. Mecánicas

17. **`[rompe]` La poción de Invisibilidad (y agacharse) no reduce el rango de detección de los mobs**
    - Qué es: `World::getClosestVulnerablePlayer` no aplica los factores de sigilo (`×0.8`) ni de invisibilidad (`×0.7 * max(0.1, visibilidadArmadura)`, hasta 1.12 bloques sin armadura), y tampoco comprueba `player->isEntityAlive()`. Beber Invisibilidad oculta visualmente al jugador (`RenderLiving.cpp:293`) pero los mobs lo ven y atacan a 16 bloques igual.
    - Java: `World.java:2513`
    - Nuestro: `src/net/minecraft/src/World.cpp:7196-7214`

18. **`[rompe]` Curva de XP sigue siendo la de 1.2.5 (`EntityPlayer::xpBarCap`)**
    - Qué es: `xpBarCap()` usa `7 + ((level * 7) >> 1)` en vez de la curva de 1.3.1–1.5.2 (`17` hasta nivel 15, `17 + (lvl-15)*3` hasta 30, `62 + (lvl-30)*7` en adelante). Llegar a nivel 30 cuesta ~1 700 XP en lugar de 825 XP (más del doble), desbalanceando mesa de encantamientos (ya a tope 30 en `EnchantmentHelper.cpp:219`) y yunque.
    - Java: `EntityPlayer.java:1314-1320`
    - Nuestro: `src/net/minecraft/src/EntityPlayer.cpp:1756-1759`

19. **`[visible]` Faltan los comandos `/effect` y `/testfor` (y `/debug`)**
    - Qué es: `ServerCommandManager.cpp` registra 20 comandos, pero omitió `CommandEffect` (`/effect`, clave en 1.5 para dar/quitar pociones) y `ServerCommandTestFor` (`/testfor`, esencial para circuitos con bloque de comandos + comparador).
    - Java: `ServerCommandManager.java:17,22,28`
    - Nuestro: `src/net/minecraft/src/commands/ServerCommandManager.cpp:1507-1526`

20. **`[visible]` Polvo de hueso (`bonemeal`) sin el ajuste gradual de 1.5**
    - Qué es: en `ItemDye.cpp:90-95` el brote crece al 100 % en 1 clic (`growTree`), y `BlockCrops::fertilize` / `BlockStem::fertilizeStem` saltan directamente a metadata `7` en vez de avanzar `2..5` etapas y 45 % por clic en brotes.
    - Java: `ItemDye.java:112`, `BlockCrops.java:38`, `BlockStem.java:78`
    - Nuestro: `src/net/minecraft/src/ItemDye.cpp:90-95`, `src/net/minecraft/src/BlockCrops.cpp:39-42`, `src/net/minecraft/src/BlockStem.cpp:70-73`

*(Verificados conformes: todos los encantamientos incluido Espinas/`EnchantmentThorns::func_92096_a`, encantar libros en mesa, yunque con libros/reparación/renombrado, XP al fundir y criar, Visión Nocturna, efecto Wither, redstone analógica 0–15, bloqueo de repetidores, comparador compara/resta, los 7 gamerules y Scoreboard.)*

---

## 6. Interfaz

21. **`[menor]` `GuiDispenser` titula "Dispenser" al Soltador (`Dropper`) y los contenedores no heredan nombre de yunque**
    - Qué es: `GuiDispenser.cpp:18` dibuja la cadena fija `"container.dispenser"` ignorando `TileEntityDropper::getInvName()` (`"container.dropper"`). Igualmente, `GuiFurnace.cpp:19`, `GuiBrewingStand.cpp:20` y `GuiEnchantment.cpp:67` fijan el título por defecto, y ningún bloque contenedor salvo `BlockCommandBlock.cpp:95` copia `ItemStack::hasDisplayName()` en `onBlockPlacedBy` (`BlockChest`, `BlockFurnace`, `BlockDispenser`, `BlockDropper`, `BlockHopper`, `BlockBrewingStand`, `BlockEnchantmentTable`, `BlockBeacon`).
    - Java: `GuiDispenser.java:15`, `BlockHopper.java:55` (y homólogos)
    - Nuestro: `src/net/minecraft/src/GuiDispenser.cpp:18`, `src/net/minecraft/src/GuiFurnace.cpp:19`, `src/net/minecraft/src/GuiBrewingStand.cpp:20`, `src/net/minecraft/src/GuiEnchantment.cpp:67`, `src/net/minecraft/src/BlockHopper.cpp` (sin `onBlockPlacedBy`)

---

## Recomendación: ¿saltar ya a 1.6.4 o qué arreglar antes?

La base 1.5.2 está **muy madura (~90–95 % completa)** y estructuralmente lista para 1.6.4, **pero conviene hacer 1 tanda corta de arreglos antes de abrir la rama 1.6.4** (son cambios pequeños, localizados y de bajo riesgo que evitarán arrastrar deuda a 1.6.4):

1. **Arreglar primero (imprescindibles, 1 encargo rápido — ~1–2 h):**
   - `TileEntityHopper::getInventoryAtLocation` con cofres dobles (`InventoryLargeChest`) y filtro de vagonetas vivas con inventario > 0 (#1).
   - `World::getClosestVulnerablePlayer` con invisibilidad + sigilo + `isEntityAlive()` (#17).
   - `EntityPlayer::xpBarCap()` a la curva 1.5.2 (#18).
   - `BlockFlowing.cpp:88` (`j - 1`) (#2).
   - Recetas de `CraftingManager.cpp`: Manzana Dorada Encantada (#8), cartel ×3 y libro con cuero (#10), más `Item::recordWait` + `EntityCreeper` 12 discos (#9).
   - XP al romper `BlockRedstoneOre` y `BlockMobSpawner` (#3), título `GuiDispenser` para Soltador (#21) y cacao en `WorldGenTrees` (#16).
2. **Recomendable en un segundo paquete rápido (o al inicio de 1.6.4):**
   - Libros encantados en cofres de estructuras (#14) + `EntityMinecartChest` en minas (#15) — en 1.6.4 los cofres de estructuras además suman armaduras de caballo, etiquetas y correas, así que conviene unificar el sistema de botín ya.
   - Comandos `/effect` y `/testfor` (#19) y `BlockPortal::updateTick` (#4).
   - Armadura/equipo en `EntityLiving` + `CustomName` (#12): en **1.6.4** se añaden las **etiquetas de nombre (`Name Tag`)**, que dependen directamente de `EntityLiving::CustomName` y `PersistenceRequired`, por lo que conviene hacerlo justo al entrar en 1.6.4 o justo antes.
