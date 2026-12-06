# Nether 1.16.5: mobs (buzon 166, paso 3)

Copia del plan de buzon-xbox/166-INFORME.md.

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
