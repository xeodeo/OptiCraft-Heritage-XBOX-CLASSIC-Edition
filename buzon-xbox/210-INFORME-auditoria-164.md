# Informe 210 — Auditoría 1.6.4 frente a Java 1.6.4

- **Árbol auditado:** `wt-164`, rama `port164` (`730bfa20`). Solo lectura: sin compilar, sin tocar código.
- **Referencia Java:** `mcp-diff\src164\net\minecraft\src` (1559 clases), comparada con `src152` para sacar
  lo que cambia de 1.5.2 a 1.6.4 (862 clases con diferencias; casi todas son solo cambios de nombre).
- **Método:**
  - lista de clases nuevas de 1.6.4 contra nuestras clases;
  - diff 1.5.2→1.6.4 de cada clase jugable, filtrando los renombres, y mirar nuestro lado;
  - tablas comparadas con script: recetas, ítems, entidades, pociones, claves de idioma y sonidos del pak
    (`OptiCraft\1.6.4\assets.pak` del lanzador, 2591 entradas).
- **Estado general:** muy alto. Lo de los informes 201-209 está y sigue a Java, muchas veces citando la línea:
  atributos, pociones 21-23, absorción, caballos, correas, etiquetas, aldeanos (sonidos yes/no/haggle),
  zombis/arañas/brujas, mazmorras y botín, red 78, yunque 1.6, carteles, HUD, idiomas.

## Resumen de hallazgos
- **0 graves (`rompe`)**
- **9 visibles (`visible`)**
- **14 menores (`menor`)**
- No se repite lo que ya se sabe: lo "a propósito" de la 187, la tarjeta 164-f9c (traductores 1.8-1.21 en 61,
  sin caballos), packs con nuestro lector, huevos de caballo zombi/esqueleto (extra pedido por el usuario).

---

## 1. Bloques

1. **`[menor]` La lava que se retira sigue la regla de 1.5.2**
   - Qué es: en 1.6.4, cuando la lava debería bajar de nivel, se retira igual pero con el tick ×4 (`var9 *= 4`). En
     1.5.2 (y en el port), el 75 % de las veces no se retira nada (`j1 = l; flag = false`). Por eso, al quitar la
     fuente, los ríos de lava tardan más en desaparecer o se quedan a medias.
   - Ojo: el port cuenta estos saltos para medir el rendimiento en la consola (`g_rtLavaSkips`). Hay que medir antes de cambiarlo.
   - Java: `BlockFlowing.java:63-65,77`
   - Nuestro: `src/net/minecraft/src/BlockFlowing.cpp:96-117`

2. **`[menor]` Encender TNT con mechero no lo desgasta**
   - Java: `BlockTNT.java:76` (`damageItem(1, player)`)
   - Nuestro: `src/net/minecraft/src/BlockTNT.cpp:86-91`

3. **`[menor]` El marco del portal del End no da señal al comparador**
   - Qué es: en 1.6.4 da 15 con el ojo puesto y 0 sin él. El caldero sí está hecho.
   - Java: `BlockEndPortalFrame.java:79-86`
   - Nuestro: `src/net/minecraft/src/BlockEndPortalFrame.cpp` (no tiene `hasComparatorInputOverride`)

4. **`[menor]` Cabeza de pistón: en creativo no se lleva la base, y el bloque elegido sale vacío**
   - Qué es: en creativo, romper la cabeza borra también la base. Con el botón central sale el pistón (normal o
     pegajoso), y en el port no sale nada.
   - Java: `BlockPistonExtension.java:24-34,194-197`
   - Nuestro: `src/net/minecraft/src/BlockPistonExtension.cpp` (no tiene `onBlockHarvested` ni `idPicked`)

5. **`[menor]` Al reaparecer junto a la cama solo vale el aire**
   - Qué es: 1.6.4 acepta cualquier bloque no opaco (alfombra, nieve fina, hierba alta) junto a la cama. El port pide
     aire, así que una cama rodeada de alfombras da "cama obstruida".
   - Java: `BlockBed.java:187-189`
   - Nuestro: `src/net/minecraft/src/BlockBed.cpp:165`

6. **`[menor]` Repetidores y comparadores usan `isBlockTickScheduled` en vez de `isBlockTickScheduledThisTick`**
   - Qué es: es un cambio de temporización de la redstone en 1.6. Con pulsos cortos algún circuito se comporta como en 1.5.2.
   - Java: `BlockRedstoneLogic.java:112`, `BlockComparator.java:128`, `WorldServer` (`pendingTickListEntriesThisTick`)
   - Nuestro: `src/net/minecraft/src/BlockRedstoneLogic.cpp:135`, `BlockComparator.cpp:143`, `World.cpp:3971`

*(Verificado sin diferencias: caldero con comparador, tolva que siempre aspira y avisa del cambio, mesa de
encantar y faro con nombre del yunque, bloque de comandos sin drop, bloques 159/170-173, horno con bloque de carbón.)*

---

## 2. Ítems y recetas

7. **`[visible]` La manzana dorada se sigue haciendo con pepitas de oro (en 1.6.4 lleva 8 lingotes)**
   - Qué es: en 1.6.4 la receta pasó a 8 **lingotes** de oro alrededor de la manzana. El port mantiene la de 1.5.2,
     en la tabla de recetas y también en la pantalla de crafteo Legacy, que la tiene escrita a mano.
   - Java: `CraftingManager.java:106`
   - Nuestro: `src/net/minecraft/src/CraftingManager.cpp:135`, `src/net/minecraft/src/legacy/LegacyCraftingScreen.cpp:889-892`

8. **`[visible]` La sandía reluciente sigue con la receta de 1.5.2 (1 pepita sin forma)**
   - Qué es: en 1.6.4 lleva 8 pepitas alrededor de la rodaja (con forma), y la receta sin forma desaparece de `RecipesFood`.
   - Java: `CraftingManager.java:109`; borrada en `RecipesFood.java` (diff con 1.5.2, línea 12)
   - Nuestro: `src/net/minecraft/src/RecipesFood.cpp:29-30`

9. **`[visible]` El tooltip de armas y herramientas no enseña "+N de daño de ataque"**
   - Qué es: en 1.6.4, `ItemStack.getTooltip` añade una línea en blanco y las líneas
     `attribute.modifier.plus/take.N` de `getAttributeModifiers()`: "+7 de daño de ataque" en una espada de diamante,
     y los modificadores NBT. El port ya tiene `getAttributeModifiers()` y las claves están en los .lang, pero el tooltip no
     las usa. La poción sí lo hace ("Al beberla:", informe 205).
   - Java: `ItemStack.java:446-480`
   - Nuestro: `src/net/minecraft/src/ItemStack.cpp:358-390` (`getItemNameandInformation`)

10. **`[menor]` El cubo no rompe (ni suelta) las plantas donde echa el líquido**
    - Qué es: en 1.6.4, al echar agua o lava sobre un bloque no sólido (hierba alta, flor), primero se rompe con su drop
      (`destroyBlock(..., true)`). El port lo pisa sin drop. Además, el "fizz" del Nether suena en la posición del jugador
      (`px+0.5`) y no en la del bloque.
    - Java: `ItemBucket.java:109-137`
    - Nuestro: `src/net/minecraft/src/ItemBucket.cpp:98-117`

11. **`[menor]` Los huevos de generación no sirven sobre el agua**
    - Qué es: 1.6.4 añade `ItemMonsterPlacer.onItemRightClick`, que saca el bicho al apuntar al agua (calamares). El port no lo tiene.
    - Java: `ItemMonsterPlacer.java:75-110`
    - Nuestro: `src/net/minecraft/src/ItemMonsterPlacer.cpp` (no tiene `onItemRightClick`)

*(Verificado: 107 recetas de `CraftingManager` y las de `Recipes*`, una a una. Faltan solo las dos de arriba; están
correa, alfombras ×3, arcilla teñida ×8, paja y bloque de carbón ↔ 9, y manzana encantada. Horno igual (incluida
arcilla → arcilla cocida 0.35). Ítems: los 170 ids de `Item.java` están. Pociones 1-23 con sus modificadores.)*

---

## 3. Mobs

12. **`[visible]` Los mobs eligen objetivo a 16 bloques fijos e ignoran el atributo `followRange`**
    - Qué es: en 1.6.4, `EntityAITarget.getTargetDistance()` lee `followRange`: zombi 40 (+ bonus aleatorio de hasta
      +150 %), resto 16 (+ bonus gaussiano). El port ya aplica `followRange` al alcance del camino (`PathNavigate`) y
      pone los bonus, pero los objetivos usan el `targetDistance` del constructor de 1.5.2 (16 para zombis). Por eso
      los zombis no ven al jugador a 40 bloques y el "Random spawn bonus" no hace nada al elegir objetivo.
    - Java: `EntityAITarget.java:45-48`
    - Nuestro: `src/net/minecraft/src/EntityAITarget.cpp:20,32`, `EntityAINearestAttackableTarget.cpp:62,75`,
      `EntityZombie.cpp:57-58`

13. **`[visible]` El lobo domado ataca a creepers, ghasts, lobos del mismo dueño y caballos domados**
    - Qué es: 1.6.4 añade `EntityTameable.func_142018_a`. El lobo lo sobrescribe para no atacar creepers ni ghasts, ni
      lobos domados del mismo dueño, ni caballos domados, ni jugadores si no hay PvP. Las tareas "dueño herido" /
      "dueño ataca" lo consultan, y además no repiten objetivo con el mismo `getLastAttackerTime`. El port mantiene la
      versión de 1.5.2: el lobo va a por el creeper (que explota) si el dueño le pega.
    - Java: `EntityWolf.java:416-431`, `EntityAIOwnerHurtTarget.java:19-37`, `EntityAIOwnerHurtByTarget.java:~20-30`
    - Nuestro: `src/net/minecraft/src/EntityAIOwnerHurtTarget.cpp:20-31`, `EntityAIOwnerHurtByTarget.cpp:20-31`

14. **`[menor]` En multijugador no salen los corazones al dar de comer a los animales**
    - Qué es: 1.6.4 los manda por el estado de entidad 18 (`setEntityState(this, 18)` y `handleHealthUpdate(18)`). El
      cliente no trata el 18, así que con un servidor 1.6.4 vanilla no se ven. En un solo jugador sí salen.
    - Java: `EntityAnimal.java:266,287`
    - Nuestro: `src/net/minecraft/src/EntityAnimal.cpp` (no tiene `handleHealthUpdate`)

15. **`[menor]` El lepisma ignora `mobGriefing`**
    - Qué es: en 1.6.4, con `mobGriefing=false`, el lepisma que despierta a otros convierte su bloque en piedra,
      adoquín o ladrillo de piedra en vez de romperlo. El port siempre lo rompe.
    - Java: `EntitySilverfish.java:99-113`
    - Nuestro: `src/net/minecraft/src/EntitySilverfish.cpp:127-131`

*(Verificado: aldeanos (comercio idéntico a 1.6.4, sonidos yes/no/haggle), caballo en llanuras 5/2-6, 52 ids de
entidad iguales a `EntityList` 1.6.4 (más los propios del port), atributos por bicho, zombi/araña/esqueleto/bruja/
Wither/dragón de la fase 5.)*

---

## 4. Generación y estructuras
- Sin hallazgos nuevos. `BiomeGenBase` y `ChunkProviderFlat` no cambian de 1.5.2 a 1.6.4 (solo nombres), y el botín
  (silla, armaduras de caballo, etiqueta) está en mazmorras, templos, fortalezas, aldea y mina, como en Java. La
  fase 6 ya lo verificó con semillas.

---

## 5. Mecánicas

16. **`[visible]` Faltan las reglas `naturalRegeneration` y `doDaylightCycle`**
    - Qué es: 1.6.4 añade las dos (las dos `true` por defecto). `naturalRegeneration=false` corta la curación por
      comida (`FoodStats`) y la de Pacífico (`EntityPlayer`). `doDaylightCycle=false` para el reloj del mundo
      (`WorldServer`) y hace que al dormir se salte al día con la hora fija. En el port, `/gamerule doDaylightCycle false`
      contesta "no existe la regla" (`commands.gamerule.norule`). El mundo local avanza la hora sin mirarla: solo el
      cliente MP (`WorldClient`) la respeta. Un mundo de Java 1.6.4 con el día parado vuelve a correr.
    - Java: `GameRules.java:16-17`, `FoodStats.java:35`, `EntityPlayer.java:336`, `WorldServer.java:78,99`
    - Nuestro: `src/net/minecraft/src/GameRules.cpp:34-43`, `FoodStats.cpp:49`, `EntityPlayer.cpp:652`,
      `World.cpp:6114,6178`

17. **`[visible]` La curación natural no cuesta hambre extra**
    - Qué es: en 1.6.4, cada medio corazón curado por comida suma `addExhaustion(3.0F)`, así que curarse vacía la
      barra de hambre mucho antes. El port cura sin ese coste (1.5.2).
    - Java: `FoodStats.java:38-39`
    - Nuestro: `src/net/minecraft/src/FoodStats.cpp:49-56`

18. **`[visible]` Falta `/effect <jugador> clear`**
    - Qué es: 1.6.4 lo añade (`commands.effect.success.removed.all` / `failure.notActive.all`). En el port `clear`
      cae en `parseIntWithMin` y da error de número.
    - Java: `CommandEffect.java:28-33`
    - Nuestro: `src/net/minecraft/src/commands/ServerCommandManager.cpp:1788-1801`

19. **`[menor]` `/kill` como en 1.5.2**
    - Qué es: en 1.6.4 hace `Float.MAX_VALUE` de daño y contesta con la clave `commands.kill.success`, que está en
      los .lang y sale traducida. El port hace 1000 de daño y manda el texto fijo en inglés
      "Ouch. That looks like it hurt.".
    - Java: `CommandKill.java:22-23`
    - Nuestro: `src/net/minecraft/src/commands/ServerCommandManager.cpp:258-261`

20. **`[menor]` Estadísticas de daño: unidades mezcladas y sin formato decimal**
    - Qué es: 1.6.4 cuenta el daño hecho y el recibido ×10 (`Math.round(d*10)`) y lo enseña con `StatTypeFloat`, en
      corazones con decimal. En el port el hecho va ×10, el recibido con `ceil(d)`, y los dos salen como entero sin
      formato. "Daño hecho" se ve 10 veces más grande.
    - Java: `StatList.java:32-33`, `EntityPlayer.java:662,870`, `StatBase.java:17`
    - Nuestro: `src/net/minecraft/src/EntityPlayer.cpp:1087,1382`, `StatList.cpp:72-73`

*(Verificado: Afilado 1.25 y Golpeo/Perdición 2.5 por nivel, crítico ×1.5, Fuerza +130 % y Debilidad −0.5 por
nivel, absorción, Vida extra, saturación, comandos de 1.6.4 (`/playsound`, `/spreadplayers`; los que faltan son de
servidor dedicado), marcador y equipos sin cambios reales, yunque 1.6 (quitar nombre), logros sin cambios.)*

---

## 6. Interfaz (Java y Legacy)
- Sin hallazgos nuevos aparte del tooltip (punto 9) y de la receta Legacy de la manzana (punto 7).
- Inventario del caballo en las dos interfaces, barra de salto, vida de la montura, corazones de absorción,
  idiomas, paquetes de recursos y pestañas del creativo: hechos (informes 204/205/209).

21. **`[menor]` En creativo, el marco y el cuadro sueltan su ítem al romperlos**
    - Qué es: en 1.6.4, `onBroken(Entity)` no suelta nada si quien lo rompe está en creativo (ni el marco, ni su
      contenido, ni el cuadro). El port siempre lo suelta.
    - Java: `EntityItemFrame.java:39-55`, `EntityPainting.java:78-85`
    - Nuestro: `src/net/minecraft/src/EntityItemFrame.cpp:49-62`, `EntityHanging.cpp:106,199,209,218`

---

## 7. Red 78

22. **`[menor]` Los sonidos de aldeano de un servidor 1.6.4 no suenan**
    - Qué es: el servidor 1.6.4 manda `mob.villager.idle/hit/death` (Packet62). El pak 1.6.4 solo tiene los nombres
      de 1.5.2 (`default`, `defaulthurt`, `defaultdeath`). En local el port usa esos nombres y suena bien, pero los que
      llegan por la red no encuentran fichero. Son los **únicos** nombres de sonido de Java 1.6.4 que faltan en el pak
      (aparte de `mob.attack`, que tampoco existe en Java). Se arregla con un alias en el SoundManager o duplicando las
      entradas en el pak.
    - Java: `EntityVillager.java:161-171`
    - Nuestro: pak `resources/sound3/mob/villager/*`; `src/net/minecraft/src/EntityVillager.cpp:717-735`

- Paquetes verificados con el formato 78: 8, 19, 27, 39, 44, 62 (256), 100, 133, 200 (int), 202 (float).
  El 40 lleva el ajuste float→int del hueco 19 de barca y vagoneta. Ver también el punto 14 (estado 18).

---

## 8. Sonidos
- Script: los 208 nombres literales que pide nuestro código y los 231 que hay en el pak (sound, newsound, sound3, legacy).
  **No falta ninguno.** También están los compuestos: `step.*`, `dig.*`, `note.*` (los 7), `fireworks.*`, y los
  `mob.horse.*`, `donkey.*`, `zombie.*` y `skeleton.*`.
- La única diferencia con Java es la del punto 22, que solo afecta a la red.

---

## 9. Vehículos

23. **`[visible]` La barca y la vagoneta no se controlan como en 1.6.4**
    - Qué es: en 1.6.4 la barca solo avanza (`moveForward > 0`), en la dirección a la que mira el jinete, con
      `speedMultiplier*0.05`. La vagoneta parada recibe un empujón al pulsar adelante. En el port, la barca suma
      `rider.motion*0.2` con tope de 0.4 (física aún más antigua que 1.5.2), y la vagoneta no hace caso al jinete.
      Cambia mucho cómo se maneja la barca.
    - Java: `EntityBoat.java:226-235`, `EntityMinecart.java:381-390`
    - Nuestro: `src/net/minecraft/src/EntityBoat.cpp:272-281`, `EntityMinecart.cpp:476-507`

---

## Propuesta de orden (tandas)

**Tanda 1 — cosas pequeñas que se ven (una sesión):**
- Punto 7: manzana dorada con lingotes, en `CraftingManager` y en la receta escrita a mano de `LegacyCraftingScreen`.
- Punto 8: sandía reluciente con 8 pepitas, y quitar la receta sin forma.
- Punto 17: `addExhaustion(3.0f)` al curar.
- Punto 16: reglas `naturalRegeneration` y `doDaylightCycle`, en `GameRules`, `FoodStats`, la curación de Pacífico,
  `World::tick` y el sueño.
- Puntos 18 y 19: `/effect clear` y `/kill` con su clave.

**Tanda 2 — combate e IA:**
- Punto 12: `EntityAITarget::getTargetDistance()` desde `followRange`, con el constructor de 1.6.4 sin distancia.
  Hay que medir los fps con muchos zombis: el radio de búsqueda pasa de 16 a ~40-100.
- Punto 13: `func_142018_a` en el lobo y en las dos tareas de dueño, con `lastAttackerTime`.
- Punto 9: tooltip con los modificadores de atributo (lo comparten las dos interfaces).

**Tanda 3 — vehículos:**
- Punto 23: barca y vagoneta con `moveForward` como en 1.6.4. Probar a fondo en la consola (mando y pantalla dividida).

**Tanda 4 — menores (en lote):**
- Puntos 2, 3, 4, 5, 10, 11, 15, 20 y 21.
- Punto 14 (estado 18) y punto 22 (alias de sonidos de aldeano) en la misma pasada de red.
- Punto 1 (lava) y punto 6 (redstone) al final, midiendo antes el coste de la lava en la consola (Nether).

Paridad: los puntos 7, 8, 16 y 17 son solo de 1.6.4 (en 1.5.2 Java es así), no hay que llevarlos a 1.5.2 ni a la PS2.
Los puntos 21 y 23 sí valen para la 1.5.2: en la barca el port está por detrás incluso de la 1.5.2.
