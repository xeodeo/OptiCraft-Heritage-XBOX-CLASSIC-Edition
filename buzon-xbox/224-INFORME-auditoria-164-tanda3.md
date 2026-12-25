# 224 — Auditoría 1.6.4, tanda 3 (subagente Claude, 24-12)

Árbol `wt-164`, rama `port164`. Sigue al 210 (hallazgos) y al 213 (tandas 2 y 4). Sin push.

## Qué se hizo

### Punto 23 — barca y vagoneta como en 1.6.4 — commit `fb899580`
- **Barca, un solo jugador:** ahora avanza con el `moveForward` del jinete (palanca o W hacia delante; no hay marcha
  atrás), hacia donde mira, con el `speedMultiplier` que sube de 0.07 a 0.35 mientras acelera y el tope de 0.35 de
  velocidad total. Antes sumaba `motion del jinete × 0.2` con tope 0.4 por eje (física Beta, más vieja que la 1.5.2):
  iba más rápida en diagonal y podía ir hacia atrás. Las salpicaduras solo salen por encima de 0.2625, como en Java.
  Java: `EntityBoat.java:187, 236-268`.
- **Barca, en servidor:** antes el cliente solo interpolaba la barca. Java 1.6.4 hace que el cliente **mueva él
  mismo** la barca en la que va su jugador (`field_70279_a`, que pone `NetClientHandler.handleAttachEntity:620-631`)
  y solo hace caso a la posición del servidor si está a más de un bloque (`EntityBoat.java:108-128`). Hecho igual
  (`interpolateFromServer`). Lo que en Java solo hace el servidor (empujar otras barcas, romper nieve) no se hace
  en el cliente (`EntityBoat.java:300-327`, `!isRemote`).
  Esto además arregla la barca en servidores 1.9+ por traductor: esos servidores ya no mueven la barca y esperan la
  posición del cliente (Vehicle Move). `EntityClientPlayerMP` ya la mandaba ("EntityBoat already does"), pero la
  barca no se movía en el cliente, así que mandaba siempre la misma posición.
- **Vagoneta:** pulsar adelante con la vagoneta parada (velocidad² < 0.01) le da un empujón de 0.1 hacia donde mira
  el jinete, y ese tick un raíl propulsor apagado no la frena. Velocidad en el raíl con tope 2.0.
  Java: `EntityMinecart.java:375-392`. En servidor no cambia nada (la vagoneta la mueve el servidor con el Packet27,
  como en Java; el cliente 1.6.4 no predice vagonetas).
- **Mando y pantalla dividida:** el `moveForward` del jinete sale de `MovementInputFromOptions` (jugador 1 y jugador 2
  de la pantalla dividida, los dos `EntityPlayerSP`), el mismo camino que ya usan los caballos. No hay que tocar nada
  del mando.
- **Caballos y lo que ya funcionaba:** no se toca `EntityHorse` ni el envío del Packet27/Vehicle Move. En servidores
  1.6.4 nativos y 1.8 el servidor sigue moviendo la barca; el cliente predice como el Java original.

### Punto 4 (la mitad que faltaba) — `onBlockHarvested` conectado — commit `beeb7a03`
- `PlayerController::sendBlockRemoved` llama a `Block::onBlockHarvested` antes de quitar el bloque, como
  `ItemInWorldManager.removeBlock:158-170`. **Solo en el mundo local** (un jugador): en Java es una llamada del
  servidor; el `PlayerControllerMP` del cliente 1.6.4 no la hace. En servidor lo hace el servidor.
- Nuevo `BlockPistonExtension::onBlockHarvested` (`BlockPistonExtension.java:24-34`): en creativo, romper la cabeza
  quita antes la base, sin soltar nada.
- Revisadas las tres que estaban muertas contra Java 1.6.4 antes de conectarlas:
  - Cama (`BlockBed.java:221-230`): igual. Ojo con los nombres: nuestro `isBlockFootOfBed` y
    `headBlockToFootBlockMap` (nombres MCP de 1.2.5) son el `isBlockHeadOfBed` y `footBlockToHeadBlockMap` de 1.6.4
    (mismo bit 8 y misma tabla). Romper la cabecera en creativo quita los pies y no suelta la cama.
  - Puerta (`BlockDoor.java:300-304`): igual. Romper la mitad de arriba en creativo quita la de abajo.
  - Calavera (`BlockSkull.java:86-93`): igual. En creativo pone el bit 8 y `onBlockRemoval` ya no la suelta.
- Antes, en creativo, romper esas cuatro cosas soltaba el objeto (cama, puerta, calavera, pistón).
- No se añadió el de la cuerda trampa (`BlockTripWire.java:91-97`, desarmar con tijeras): en el port
  `notifyTripWireSources` está vacío, así que no cambiaría nada. Queda anotado.

### Punto 6 — repetidores y comparadores — commit `6517994b` (solo comentario)
- **Era un falso positivo.** 1.6.4 solo **renombró** `isBlockTickScheduled` → `isBlockTickScheduledThisTick`
  (`WorldServer.java:268`); las dos versiones miran la misma lista: los ticks de este tick que aún no han corrido
  (`field_94579_S` en 1.5.2, `pendingTickListEntriesThisTick` en 1.6.4). Nuestro `World::isBlockTickScheduled` ya
  recorre esa lista (`TickUpdates` pone a nulo cada entrada al correrla, como el iterador de Java la quita). El resto
  de `BlockRedstoneLogic.java:112` y `BlockComparator.java:128` es igual que 1.5.2 salvo nombres. Se deja un
  comentario en `World.cpp` para que no se vuelva a marcar. La temporización de la redstone ya es la de 1.6.4.

## Lo que NO se hizo (anotado)
- **Punto 1 (lava ×4 al retirarse):** hay que medir antes en la consola (Nether).
- **Punto 20 (estadísticas de daño ×10 con decimal):** cambia el tipo de estadística y los números de partidas ya
  guardadas.
- Cuerda trampa con tijeras: ver arriba.

## Pasada rápida por lo que entró después de la auditoría (`730bfa20..HEAD`)
Nada que contradiga Java 1.6.4 sin estar ya decidido. Lo que se aparta a propósito:
- `ad64cb1c`: en Xbox los bichos eligen objetivo a 16 bloques (no al `followRange` de 1.6.4) y el camino se corta a
  32. Es una guarda de rendimiento medida (213). Si el usuario la quiere fiel, quitarla.
- `598c3d9b`: en Xbox 720p la lluvia/nieve Fancy usa radio 4 (Java 5) y las nubes se funden con el color del cielo,
  no con la niebla. Visual, a propósito.
- `6a78a197`: vidrio tintado como objeto transparente. El vidrio tintado no existe en Java 1.6.4 (es de 1.7); será de
  NewFeatures/LCE. No cambia nada de 1.6.4.
- `2d4db34c`: soltar con la tecla quita el objeto en el cliente sin esperar al servidor (para 1.17+). Con un servidor
  1.6.4 el servidor manda el hueco de vuelta, así que no se nota.
- Verificados iguales a Java: `3a7d9ade` (cofres de Navidad del 24 al 26 de diciembre, `TileEntityChestRenderer.java:18-54`,
  el cofre trampa no cambia), `162efba7` (en creativo no se rompe con espada).

## Compilación
`bx164.ps1` con el candado: **xbox-release-exp exit 0** y **xbox-release exit 0**, sin `error C` ni `error LNK`
(solo los avisos LNK4229 de siempre). No se subió nada a la consola.

## Qué tiene que probar el usuario en la consola (1.6.4)
1. Barca en un mundo propio: palanca adelante avanza hacia donde miras; empieza despacio y coge velocidad. Palanca
   atrás no hace nada (como en Java). Girar mirando con la palanca derecha.
2. Lo mismo con el jugador 2 en pantalla dividida.
3. Barca en un servidor 1.6.4 y en uno moderno por traductor (1.12 o 1.20): que avance, que no tiemble ni vuelva
   atrás a saltos. Comprobar que los caballos siguen yendo bien.
4. Vagoneta parada en un raíl llano: palanca adelante la pone en marcha.
5. En creativo, mundo propio: romper la cabeza de un pistón extendido (desaparece también la base y no sale ningún
   pistón al suelo), la cabecera de una cama, la mitad de arriba de una puerta y una calavera: no debe salir nada.
6. En supervivencia: romper una cama, una puerta y una calavera sí suelta el objeto, como siempre.
