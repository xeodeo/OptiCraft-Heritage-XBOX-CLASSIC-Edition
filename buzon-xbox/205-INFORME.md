# 205 INFORME: 1.6.4 fase 5 (mobs, pociones, corazones) + corazones del HUD de la fase 7

Hecho por un subagente de Claude en `wt-164`, rama `port164`. Sin push ni FTP.

## Commits (port164)
- `15dfa30d` Base:
  - `onSpawnWithEgg(EntityLivingData&)` como en Java (`EntityLivingData.h` es un struct de valor, sin heap). Le pasan los datos de grupo el spawner natural (por manada), la generación del mundo, el huevo, el spawner de bloque, el asedio y la cabaña de bruja.
  - "Random spawn bonus" de followRange.
  - Calabaza de Halloween (31-10).
  - Tensión regional: `World::getLocationTensionFactor` con fase lunar y `Chunk::inhabitedTime`, guardado en NBT "InhabitedTime" y sumado cada 200 ticks en un solo jugador.
  - Fuera los extras duplicados de `SpawnerAnimals::creatureSpecificInit` (jinete, oveja, ocelote).
- `73f3991d` Zombis y arañas:
  - Atributo `zombie.spawnReinforcements`, refuerzos en Difícil, bebés y aldeanos por grupo, recoger botín según la tensión, zombi líder (vida y refuerzos extra) y `canDespawn` mientras se cura.
  - Zombi porquero sin refuerzos.
  - Araña: jinete esqueleto 1/100 y efectos de grupo en Difícil (velocidad, fuerza, regeneración, invisibilidad). La araña de cueva no los tiene.
- `de757eca` Resto de mobs:
  - Esqueleto: botín según la tensión, calabaza, `updateRidden`.
  - Bruja: modificador "Drinking speed penalty" en lugar del `getSpeedModifier`.
  - Wither: vida float, también contra un servidor 61.
  - Dragón: ahora es `IMob`.
  - Aldeano: sonidos yes/no/haggle al comerciar.
- `730bfa20` Pociones y HUD:
  - La manzana dorada da Absorción 2400 y la normal Regeneración II.
  - Arreglado el fallo viejo de que la manzana encantada no se gastaba.
  - Tooltip "Al beberla:" con los atributos de la poción.
  - Corazones del HUD como `GuiIngame.func_110327_a` de Java 1.6.4: vida máxima por atributo, varias filas, armadura encima, salto de regeneración, corazones amarillos de absorción. Vale para las dos interfaces (Java y Legacy) porque la geometría es compartida.
  - Caché del HUD de PC/PS2 desactivada con corazones extra.
  - Script del pak: celdas de corazón amarillo.

Ya estaba bien y no se tocó: las pociones 21/22 y la absorción en el daño, sus claves de idioma (faltan en ky_KG, mi_NZ, nb_NO y qya_AA, que caen al inglés), el icono y el NewFeatures (no hay duplicados, solo glowing id 24).

## Compilación
- `bx164.ps1`: xbox-release y xbox-release-exp, exit 0 a la primera. Sin avisos C, solo LNK4229.
- Pak 1.6.4 regenerado con los corazones de absorción:
  - md5 `82f5216225d1526187babba8941743af`, 155100928 B, 2591 entradas, ChocoCraft 139.
  - Respaldo del anterior en `respaldo-paks/20261216-164-205/` (md5 `4191d397…`).
  - Copiado a la carpeta 1.6.4 del lanzador.

## Prueba en xemu (build de prueba con arnés temporal, NO commiteado y ya revertido)
Mundo nuevo en un solo jugador, Difícil, de noche:
- **Corazones:**
  - Health Boost I + Absorción II: max 28, abs 8, 2 filas, separación 10, armadura en y-10. Son 18 corazones, 4 amarillos.
  - Health Boost V + Absorción III: max 40, abs 12, 3 filas, separación 9, armadura en 135. Son 26 corazones, 6 amarillos.
  - El salto de regeneración se mueve (10, 30…). Todo igual que la fórmula de Java.
- **Daño:** al recibir daño se gasta primero la absorción (8 → 3,5 → 0) y luego la vida.
- **Manzana encantada:** se gasta (3 → 2) y da Absorción 4, Regeneración V, resistencia y resistencia al fuego. La normal también se gasta.
- **Zombis:** reforzamiento 0,01-0,10 y salió un líder (vida 75, refuerzos 0,81). Al pegarles en bucle pasaron de 12 a 16 cerca: llegan refuerzos.
- **Arañas:** con tensión 0,25 no salió ningún efecto ni jinete. Es normal: hay un 2,5 % por manada y un 1 % de jinete.
- **Rendimiento:** 55-70 fps en el mundo y 81-84 en el menú. Memoria libre 35480 KB en el menú y unos 18-21 MB en el mundo con unas 30 criaturas a la vez.
- **Log:** 0 nan y 0 [X87]. Solo los [E] de siempre (servidor 25574 apagado, partidas viejas rotas del disco de xemu).
- **Sin verificar:** no hay capturas, porque xemu sale en negro con PrintWindow. Los corazones están comprobados por los números del log, no a ojo.

## Para probar en la consola
- Poción de Health Boost y de Absorción (o `/effect` en un servidor): ver las filas de corazones y los amarillos en las dos interfaces.
- Comer una manzana encantada: que se gaste y den los corazones amarillos.
- Mundo en Difícil de noche: zombis bebé o aldeano en grupo, refuerzos al pegar, arañas con efectos (raro).
- Comerciar con un aldeano: que suenen los sonidos.

## Pendiente
- **Paridad (anotar en PLATAFORMAS):** el fallo de la manzana encantada que no se gasta seguramente existe también en 1.5.2 Xbox/PS2 y en 1.2.5.
- **No portado:**
  - las constantes de velocidad de la IA del aldeano (siguen híbridas);
  - el `getYOffset` del esqueleto jinete;
  - los tooltips "En la mano" de las armas.
- **Idiomas:** las claves de poción en los 4 idiomas que faltan.
- **Packs:** los packs 1.5.2 descargados no traen las celdas de corazón amarillo, así que se ve lo que tenga el pack en esa celda.
