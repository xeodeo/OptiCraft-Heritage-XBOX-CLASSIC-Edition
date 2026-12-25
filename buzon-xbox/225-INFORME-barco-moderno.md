# 225 INFORME — barco moderno (Java 1.9-1.13) en 1.6.4

Rama port164 (wt-164), sin push, sin subir a la Xbox.

## Commits
- 9faf7a6d Entity: ganchos para un vehículo con segundo pasajero (Entity, World). Por defecto todo sigue con un jinete (caballos, vagonetas, cerdos sin tocar).
- 5fd87e95 Barco: física, dirección y dos asientos portados de Java 1.16.5 (EntityBoat, ItemBoat, NetClientHandler, EntityClientPlayerMP).
- 69a57317 Barco: modelo moderno con remos animados + parche de agua (ModelBoat, RenderBoat, RenderGlobal).
- 2a0d79ac Autopilot: mundo de prueba del barco con D:\barco.txt (solo builds XBOX_AUTOPILOT).

## Qué hace
- Adelante/atrás con remos, izquierda/derecha GIRA el barco (10°/tick como Java), fricción de agua/tierra/hielo, flota, cae.
- No se rompe al chocar; se rompe a golpes (suelta el objeto barco) o por caída larga (tablas+palos, como Java).
- 2 asientos: delante el que conduce, detrás P2 de pantalla partida o un mob recogido al chocar (no jugadores, no mobs de agua, regla de anchura de Java). Un jugador quita el asiento delantero al mob.
- Pasajeros más bajos (offsets de Java), animales de lado con 2 a bordo.
- Servidor 1.6.4 nativo y traductores 1.7/1.8: código viejo intacto (el servidor manda, un jinete). Servidor 1.9+ por traductor: el cliente conduce con la física moderna; segundo pasajero si llega el AttachEntity.
- NBT sin cambios: mundos guardados abren igual y en 1.5.2. Sin ids nuevos, sin SSE2, BlockFlowing sin tocar.

## Probado (xemu, autopilot, log en 225-capturas/gamelog-all.txt)
- Cerdo recogido al chocar ✓; jugador sube y el cerdo pasa atrás ✓.
- Adelante (hasta 0,38 b/tick) ✓, girar con remo animado del lado correcto ✓, marcha atrás ✓, contra la pared NO se rompe ✓, bajarse ✓, romper a golpes ✓, sin cuelgues (los 2 cuelgues de antes eran del propio test, arreglados).
- Compilan exp + normal (bx164).
- El cerdo de atrás se hizo daño al empujar el barco contra la pared: es asfixia (isInWall), igual que en Java.

## No probado
- Modelo nuevo visto en pantalla: las capturas de xemu salen negras. Mirarlo en consola.
- Multijugador (1.6.4 nativo ni moderno por traductor), pantalla partida con P2 atrás, hielo.

## Pendiente
- **oak.png**: hay que meter textures/entity/boat/oak.png (128x64, del jar 1.16.5) en el assets.pak de 1.6.4. Ya está copiado en build/port164-data/assets/textures/entity/boat/ (no está en git). Sin ella sale el modelo viejo.
- Servidores modernos: no se envía el estado de los remos (Packet de paddles) ni el segundo pasajero desde nuestro lado; lo demás va.
- Faltan sonidos de remo y tipos de madera.
- Los mobs en el barco pueden despawnear (Java 1.16.5 tampoco lo evita del todo); correa en barcos no existe en Java 1.16.5, no puesta.
- El montado no se guarda en el mundo (el port nunca lo guardó): al cargar el mob aparece de pie en el barco y vuelve a subirse.
