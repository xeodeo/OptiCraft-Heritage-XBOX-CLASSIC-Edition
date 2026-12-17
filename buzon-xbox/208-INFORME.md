# 208 — INFORME: 1.6.4 con red nativa 78 (fase 9)

Commit: `37a13481` en `port164` (wt-164). Sin push, sin FTP.

## Qué se hizo
- Cada conexión elige un "dialecto" de cable (`Packet::wireProtocol()`):
  - 78 para servidores 1.6.4 nativos;
  - 61 para servidores 1.5.2 nativos y para todos los traductores, que no se tocan.
- Los 7 paquetes que cambian de 61 a 78 leen y escriben según el dialecto: 8 (vida en float), 19 (dato extra: salto e inventario del caballo), 39 (correa), 62, 100 (ventana del caballo), 200 y 202.
- Paquetes nuevos:
  - 27 PlayerInput (al ir montado);
  - 44 UpdateAttributes (se aplica al mapa de atributos y se saltan los nombres que no se conocen);
  - 133 (abre el editor de carteles).
- El nudo de correa (Packet23 tipo 77) aparece en la valla. El inventario del caballo se abre desde la ventana que manda el servidor.
- El chat JSON de 1.6.4 se traduce con los .lang del juego. Acepta "using" y los marcadores %d, %f y %.2f.
- El ping de la lista de servidores usa la forma completa de 1.6 (FE 01 FA MC|PingHost). Un 1.6.4 vanilla, si solo le llega FE 01, tarda 3,6 s en contestar, y el límite antiguo era de 3,5 s.
- Si el cliente está quieto, reenvía su posición cada 20 ticks, como Java 1.3+. Sin esto, tras reaparecer, el 1.6.4 ignoraba al jugador (no recogía objetos) hasta que se movía.
- Diagnóstico:
  - `ride=` en el log de posición;
  - líneas de log `net.attach`, `net.ride` y `net.use`.

## Compilación
- xbox-release-exp: exit 0.
- xbox-release: exit 0.
- Solo los avisos LNK4229 de siempre.

## Pruebas en xemu (ISO de prueba con autopiloto, mem 128)
Servidor 1.6.4 oficial en el puerto 25574 (mundo plano), log `connect ready: proto=78 mode=native wire=78`, con cifrado.

Funciona:
- Entrar al servidor.
- Chat traducido al español.
- Montar (Packet39).
- Corcoveo y desmontaje de un caballo sin domar.
- Cabalgar: 15 bloques en 2,5 s con Packet27.
- Salto cargado: el burro salta (Packet19 tipo 6).
- Inventario del burro con Y mientras se monta (Packet19 tipo 7, luego Packet100 tipo 11): se ve la silla.
- Desmontar con LS (sneak).
- Correa al animal, y de ahí a la valla: aparece el nudo y la cuerda va al burro.
- Editor de carteles (Packet133 y 130).
- Cofre.
- Daño en float (14/20).
- Muerte, "¡Estás muerto!" y reaparecer.

Medidas:
- Sin expulsiones ni errores en el log del servidor.
- freeKB entre 29316 y 31328.
- fps 63-67.
- Ninguna línea `[E]`, `nan`, `X87` ni de watchdog.

Regresión:
- 1.5.2 nativo (proto 61, wire 61, cifrado): chat, give y daño por caída con vida en short. Todo bien.
- 1.8.9 por traductor (proto 47, wire 61): entra, chat y give. Todo bien.

Para domar burros en la prueba usé un script que pone Tame=1 en el mundo de prueba.

## Lo que queda / notas
- **Etiqueta con nombre en MP: sin probar.** Necesita un yunque para ponerle nombre. El nombre viaja en los metadatos, que ya tienen el formato de 1.6.4.
- **Fase C (que los traductores hablen 78): no hecha.** Siguen en 61, que va bien.
- Con traductores, las claves sin traducir salen en crudo (`commands.op.success ...`). Ya pasaba antes del cambio. Se arregla pasando `chatPatternFromLang` también a los adaptadores (mirar antes que sea seguro entre hilos).
- `commands.time.set` en es_ES lleva espacios no separables (U+00A0) y la fuente los dibuja sin ancho ("Tiempoajustadoa"). Se arregla en la fuente o cambiando el NBSP por espacio en el chat.
- Sin hacer:
  - la barra de vida del dragón o del wither con el slot float de 1.6.4;
  - el mensaje "mount.onboard".
- Servidor de prueba parado en `servidor-1.6.4-prueba` (puerto 25574). Las copias 1.5.2 y 1.8.9 están borradas, igual que la ISO y la build de prueba.
