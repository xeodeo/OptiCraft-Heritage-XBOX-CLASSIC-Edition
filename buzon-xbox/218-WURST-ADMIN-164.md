# 218 — Modo admin 1.6.4 estilo Wurst 7.58 (17-12)

Pedido del usuario: el anticheat del servidor de 3DS (servidor PROPIO del usuario) detecta el ForceField. Mejorarlo copiando lo que hace Wurst.
Wurst descompilado: `mcp-diff\wurst-758\src` (jar `Downloads\Wurst-Client-v7.58-MC26.4.1.jar`, 689 ficheros).

## Por qué se detecta nuestro ForceField (Nodus)
1. Pega a TODOS en el mismo tick (4 bloques). Wurst Killaura: un solo objetivo, el más cercano al centro de la mira.
2. Ritmo fijo cada 5 ticks. Wurst `AttackSpeedSliderSetting`: espera = 1000/cps ms + gaussiano al azar en cada golpe.
3. Giro de cámara en seco. Wurst `RotationFaker`: la mirada al objetivo va SOLO en el paquete de movimiento
   (PreMotion la pone, PostMotion la devuelve), y el golpe va DESPUÉS de ese paquete (HandleInput).
4. Pega con menús abiertos. Wurst para si hay pantalla abierta.
5. Criticals: el nuestro 2 paquetes (+0.1, 0). Wurst 4: +0.0625, 0, +0.000011, 0 (todos onGround=false).

## Fly / NoFall de Wurst
- FlightHack no toca las habilidades (flying=true delata). Anti-kick: cada ~70 ticks baja 0.035 y luego sube
  (el vanilla echa a los 4 s de "volar" si no ve caer). Velocidad horizontal/vertical ajustable.
- NoFall: paquete aparte solo con onGround=true (Packet10Flying) cuando fallDistance > 2, no mentir en el de movimiento.
  Se pausa si eres invulnerable.

## Módulos nuevos (útiles para probar el servidor)
Reach, Speed/BunnyHop, SafeWalk, Scaffold(Walk), TriggerBot, AutoArmor, MultiAura (= ForceField viejo).
Otros de Wurst no hechos: Blink, NoWeb, FastLadder, AutoEat, AutoTotem (no hay en 1.6.4), TpAura.

## Estado del código
- Worktree `wt-164-admin`, rama `port164-admin` (sale de port164 5708783a). NO en wt-164 (allí trabaja el subagente 217).
- Módulos añadidos al FINAL del enum (las claves de config viejas no se mueven). "forcefield" se llama ahora Killaura.
- Enganches en motor: EntityClientPlayerMP (mirada falsa, postMotion, NoFall aparte), PlayerControllerMP (Criticals 4
  paquetes, reach, punto de colocación de Scaffold), SafeWalk en Entity::moveEntity (como sneak).
- Después: compilar las 4 builds 1.6.4, subir, probar en el servidor 3DS; luego portar a 1.5.2 y 1.2.5.

## Avance 17-12 (por si se corta)
- Commit WIP en port164-admin: tabla de módulos, enganches de motor HECHOS (EntityClientPlayerMP mirada falsa +
  NoFall aparte + postMotion, Criticals 4 paquetes, Reach en PlayerControllerMP/EntityRenderer, SafeWalk en Entity,
  punto de colocación Scaffold). NO compila aún.
- FALTA en AdminModeMod.cpp: cuerpos de tickKillaura, tickTriggerBot, tickFly, tickSpeed, tickScaffold, tickAutoArmor,
  resetAuraTimer, lookAt, auraRange, fakeRotation, postMotion, noFallStatusPacket, reachDistance.
  Diseño: timer 1000/7 ms + gauss*100 ms; objetivo = menor ángulo a la mira con línea de visión; mirada en m_fakeRot;
  golpe por id en postMotion. Fly Wurst: motion propio 0.6 horiz / 0.4 vert + anti-kick 70 ticks 0.035.
  Speed = SpeedHack (x1.8 +0.1 en suelo, tope 0.66). AutoArmor: clics en ventana 0 (armadura 5-8, inv 9-44).

## 17-12 tarde: código TERMINADO
- port164-admin: 4d2834e0 (enganches) + commit siguiente (módulos). Compilan los ficheros tocados (comprobación en
  wt-164-admin/build/xbox-release-exp, solo .obj). Falta: mergear en port164 cuando el subagente 217 suelte wt-164
  y el BUILD.lock, compilar las 4 builds 1.6.4, subir y probar contra el servidor 3DS.
- Pestañas: Combate +TriggerBot/MultiAura/Reach, Mover +Speed/SafeWalk, Mundo +Scaffold, Objetos +AutoArmor.
- Fly opción 0 Creativo (como antes) / 1 Wurst (sin habilidad, A sube, agachar baja). Anti-kick en las dos en servidor.
- 17-12 usuario: Killaura pasa el anticheat del 3DS. Fly Wurst (0.6) detectado como Speed -> opción 'Wurst seguro' 0.26 horiz / 0.2 vert (bdd868d1).
- 17-12 Fly 0.26 aún echado por Speed -> velocidades 0.6/0.26/0.2/0.15/0.1 (0d6c9717, defecto 0.2).
- 17-12 Meteor 26.1.2 descompilado en mcp-diff\meteor-2612. Speed "Strafe (Meteor NCP)" portado (opción por defecto del
  Speed). Pendiente de Meteor: anti-kick "Packet" del Fly (baja 0.0313 SOLO en el paquete cada 20 ticks, sin mover al
  jugador) y el truco de mover 1 grado la cabeza si estás quieto en el aire. Ojo: ningún Fly pasa un anticheat de
  verdad tipo NoCheatPlus (comprueba que en el aire se cae); solo se puede bajar el riesgo.
- Sin compilar: esperando el BUILD.lock del subagente 220.
- 17-12 AntiKick (módulo, pestaña Mover) con TODOS los de Wurst+Meteor: Meteor paquete (defecto), Meteor normal, Wurst, Wurst creativo + empujón de 1 grado al estar quieto en el aire (Meteor). Sin compilar (BUILD.lock del 220).
