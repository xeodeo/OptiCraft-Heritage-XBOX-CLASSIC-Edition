# 202 — INFORME: 1.6.4 fase 1 (EntityLivingBase + atributos)

Worktree `wt-agy-164`, rama `agy-164-atributos` (sale de port164 c8f3e85d). Lo hizo un subagente de Claude
terminando el WIP de agy (f5a7b7d2, que no compilaba). **Compilado, SIN probar en xemu ni en consola.**

## Commits
- 5ecc4646 (agy) sistema de atributos: Attribute/RangedAttribute/AttributeModifier/ModifiableAttributeInstance/
  ServersideAttributeMap/SharedMonsterAttributes (vector, sin std::map; ~5-7 reservas pequeñas por bicho, una vez).
- f5a7b7d2 (agy, WIP) separación EntityLiving -> EntityLivingBase + EntityLiving; EntityPlayer hereda de EntityLivingBase.
- b2586269 terminar la separación (compila y se comporta: caída, escalar, recursión setHealth, casts, fuga,
  chocobo en agua, vida al cargar, lobo 8/20, esqueleto wither, huida x2, encantamientos float).
- 4e1f1c9a red 61: remapeo de metadatos de vida a la disposición 1.6.4.
- f064350e mobs 1.16.5 apuntan a EntityLivingBase (pueden atacar al jugador).

## Compilación (wt-agy-164, data dir `wt-164/build/port164-data`, con BUILD.lock, sin copiar al cargador)
- xbox-release-exp: exit 0, 0 avisos de compilador (solo LNK4229 de siempre); XBE OptiCraft_exp + 720p
- xbox-release: exit 0 (2 avisos C4129 en XboxWritableRoot.cpp, ajenos y previos)

## Qué hace (Java 1.6.4)
- Vida float en DataWatcher 6; absorción del jugador float en 17 (18 = puntos). Daño, armadura, pociones, encantamientos
  (Afilado 1.25/nivel, Golpeo/Perdición 2.5/nivel) y caída en float como 1.6.4. recentlyHit = 100.
- Atributos por bicho con los números de 1.6.4 (applyEntityAttributes): vida, velocidad, daño, alcance de seguimiento,
  resistencia al empuje. Daño de mobs = atributo attackDamage (+ arma en mano por modificadores del objeto, + Fuerza/Debilidad).
- Pociones de velocidad/lentitud/fuerza/debilidad/vida extra/absorción como modificadores de atributo.
- Jugador: velocidad = atributo movementSpeed (esprintar = +30% op 2, como 1.6.4). Golpe = 1 + arma, crítico x1.5.
- Bichos con IA: velocidad 1.5.2 de las tareas x (valor/base) del atributo (híbrido: así Velocidad/Lentitud/bebé zombi
  cuentan sin reescribir todas las tareas de IA con los multiplicadores de 1.6.4).
- NBT: escribe HealF, Health (short, ceil), AbsorptionAmount y Attributes. Lee HealF y, si no está, el Health short
  de 1.5.2. La 1.5.2 sigue abriendo mundos de la 1.6.4 (lee Health e ignora el resto).

## Revisión del WIP de agy (lo que estaba mal y se arregló)
1. No compilaba (29 objetos): BOM a mitad de EntityGiantZombie, ceiling_float_int inexistente, enredaderas inventadas
   (WEEPING_VINES_ID/canClimbTrapdoor) en isOnLadder/isOnNetherVine -> restaurado el original, StepSound, const, etc.
2. `fall` perdía getFallSound y el umbral de Salto -> restaurado (1.6.4: ceil(d - 3 - salto)).
3. EntityPlayerSP::setHealth sobreescribía setHealth y damageEntity lo volvía a llamar -> recursión. Renombrado a
   `setPlayerSPHealth` (nombre de 1.6.4), lo usa handleHealth (Packet8).
4. static_cast<EntityLiving*> sobre jugadores (ahora EntityLivingBase) en NetClientHandler (recoger, lanzar, spawn,
   efectos, Packet5), BlockDispenser, ItemMonsterPlacer, XboxSplitScreen, EntityAISit -> UB; cambiados a
   EntityLivingBase / asLiving según toque.
5. Mobs 1.16.5 (Hoglin/Piglin/Brute/Zoglin/Brain/Behaviors): sus objetivos eran EntityLiving*, así que NO podían atacar
   al jugador -> objetivos EntityLivingBase*; el dueño del Brain sigue EntityLiving*. Vida a applyEntityAttributes
   (Hoglin 40, Piglin 16, Brute 50, Zoglin 40), daño float.
6. canEntityBeSeen perdía el MovingObjectPosition (fuga por llamada) -> se borra. isPotionApplicable y
   renderBrokenItemStack restaurados al original (orden de rand). clearActivePotions no borra en cliente MP.
7. ChocoCraft: el chocobo se desmontaba en el agua (regla 1.6.4) -> `canBeRiddenInWater()` true para el chocobo.
   Su vida máxima (color/edad) se recalcula al cargar.
8. Red 61: los metadatos de vida 1.5.2 (nombre 5/6, color de poción 8, ambiente 9, flechas 10) no coinciden con los
   de 1.6.4 (6 vida, 7, 8, 9, 10, 11) -> tabla de remapeo en NetClientHandler para entidades vivas. Lobos/jefes que
   llegan con int/short en un hueco float se convierten en DataWatcher.
9. Lobo domado: el WIP lo dejaba en 8 de vida máxima al cargar o en MP -> `setTamed` virtual pone 20/8 (como
   EntityWolf.setTamed de 1.6.4), y en cliente MP se deduce de la marca de domado (61 no manda atributos).
10. Vida al cargar: se guarda sin recortar y se recorta en el primer tick, para que subclases que suben la vida máxima
   después (lobo domado, chocobo) no pierdan corazones. (Java 1.6.4 sí los perdía con mundos 1.5.2.)
11. Esqueleto wither: atributo de daño 4 (+ espada) como onSpawnWithEgg de 1.6.4, también para mundos 1.5.2.
12. Bichos sin IA (araña, slime...) ya no huían x2 al ser golpeados -> vuelve getSpeedModifier.
13. Daño de armadura del jugador floor(d) como 1.6.4.

Revisado sin cambios: AI/equipo/nombres/despawn/recoger botín de EntityLiving, cálculo de daño/armadura/pociones,
knockBack con resistencia, NBT (CustomName, Equipment, DropChances, ActiveEffects), regeneración 50>>amp,
curación 4<<amp, números de atributos de todos los mobs (= 1.6.4), Herobrine (40), caballos (ModelHorse/RenderHorse/
drawEntityOnScreen ya con EntityLivingBase*), corazones del HUD (ceil de la vida float).

## Riesgos
- Velocidad híbrida (no idéntica a 1.6.4 tarea a tarea): ojo a bichos demasiado rápidos/lentos.
- Packet8 en 61 es short: en MP la vida del jugador va en enteros. Absorción (hueco 17) de un servidor 1.5.2 se ignora.
- Remapeo de metadatos: si un traductor ya manda la disposición 1.6.4, se desordenaría (hoy todos mandan la de 61).
- Vida sin recortar hasta el primer tick tras cargar (un tick con vida > máxima; inocuo salvo HUD de 1 frame).
- Mundos 1.6.4 abiertos en 1.5.2: Health short = ceil, se pierden medios corazones (como Java).

## Probar en la consola
1. Mundo nuevo: vida jugador/mobs, golpes con espadas (afilado), caída, pociones velocidad/fuerza/curación/regeneración,
   muerte y reaparecer; zombi bebé rápido; esqueleto wither 4+espada.
2. Mundo 1.5.2 (copia) en 1.6.4: vida igual, lobo domado con 20, chocobos con su vida; guardar, reabrir en 1.6.4 y
   volver a abrir en 1.5.2.
3. MP servidor 1.5.2 y 26.2: vida/daño, nombres de mobs, remolinos de poción, flechas clavadas, lobo domado.
4. ChocoCraft montado entrando al agua; Herobrine; Hoglin/Piglin atacando al jugador.
5. freeKB, nan/[X87], watchdog; fps contra los 60 de referencia.

Paridad PS2/1.2.5: no aplica (solo 1.6.4).
