# 195 — ENCARGO agy: traductores 1.8.9 y 1.12.2 con nuestros bloques + "vitrina" de bloques en los servidores de prueba

Árbol: `wt-agy-escudo`, rama **agy-traductores-viejos** (ya creada desde 25a63a18 = 1.5.2 con 192-194).
NO tocar: wt-opti30 / 1.2.5 (decisión del usuario: la 1.2.5 se queda como está), wt-xbox-igualada (integra Claude).
Candado `buzon-xbox\BUILD.lock` para compilar y para xemu. **PC justo de memoria**: UN servidor Java a la vez, `-Xmx1G`.

## Para qué (usuario 15-12)
Hiciste (192) que los traductores modernos de erluza (1.13..26.3) usen nuestros bloques: 1.5.2 vanilla (1..158) y
los 408 NewFeatures (516..923). Pero los servidores **1.8.9** y **1.12.2** pasan por otros traductores, los antiguos:
`src/net/minecraft/src/ProtocolTranslator189*.cpp` y `ProtocolTranslator340*.cpp`. Esos siguen convirtiendo a lo
que había en 1.2.5. El usuario quiere lo mismo para ellos. Y luego quiere ver el resultado en los servidores de
prueba con una estructura que enseñe todos esos bloques.

## Lo medido (Claude)
- `ProtocolTranslator340.cpp:841` `void mapBlock(uint32_t id, uint32_t meta, uint8_t &outId, uint8_t &outMeta)`:
  **la salida es de 8 bits** → hoy no puede dar ids 516..923. Lo usan `:1087` (ítems/bloques sueltos), `:1356`
  (paleta de sección) y `:1400`. Hay que ensanchar a 12 bits todo el camino hasta el chunk nativo (el nibble
  "add"/msb del Packet51, el Packet53/52; el arreglo del Packet52 de 12 bits ya está en `NetClientHandler.cpp`
  desde 0abee83c). Mira lo mismo en 189.
- `:951` vidrio de colores (95) → otro bloque; `:995` terracota/shulker/hormigón 219..234 → meta; `:1000` panel de
  vidrio de colores → panel normal; `:1005` prismarina → 98:1. Todo eso lo tenemos en NewFeatures:
  hormigón (16 colores), terracota y sus colores, vidrio de colores (16), prismarina/ladrillos/oscura, linterna de
  mar, etc. Busca por `key` en `NewFeaturesData.h` (id real = 516 + índice).
- En 1.8.9 / 1.12.2 los bloques van por id numérico + meta (no por estado), así que aquí no hace falta tabla
  `.ocproto`: es una tabla en C++ (o generada) id:meta 1.12.2 → id:meta nuestro. Escalones de madera
  spruce/birch/jungle/acacia/dark_oak (puertas 193-197, vallas 188-192, puertas de valla 183-187, losas 126),
  piedras granito/diorita/andesita (1:1..6 → NewFeatures si están), arenisca roja, purpur, end rod, bloque de
  magma, verruga del Nether, ladrillo rojo del Nether, hueso, observador, camas de color (1.12: tile entity
  con color), terracota esmaltada, polvo de hormigón… Lo que no tengamos, el sustituto más parecido (nunca piedra).
- Ítems: lo mismo (hormigón, vidrio, terracota como ítem en el inventario/creativo del servidor).
- Ojo con `g_nativeBlockExists(158)` (`:846`): así se distingue el motor 1.5.2 del 1.2.5; mantén esa guarda para que
  el código siga valiendo si un día se lleva a 1.2.5, pero los ids NewFeatures solo si `g_nativeBlockExists(id)`.

## Parte B — servidores con "vitrina"
Servidores ya instalados (offline-mode, ver server.properties): `servidor-1.8.9` (:25567, jre8 de
`servidor-1.2.5`), `servidor-1.12.2` (:25566, Paper, `iniciar.bat`), `servidor-1.20.1` (:25569), `servidor-26.2`
(:25568, Java 25 en `C:/Program Files/Eclipse Adoptium/jdk-25.0.5.8-hotspot`).
1. `scripts/proto/vitrina.py <version> <host:rconport> <password>`: por RCON (activa `enable-rcon`, contraseña
   local, puerto 25575+N, en cada server.properties) construye junto al spawn una **vitrina**: suelo de piedra,
   filas de bloques por grupo (maderas, piedras, Nether, deepslate/cobre/amatista, hormigón, terracota,
   vidrio de colores, prismarina/mar, decoración, redstone, plantas), cada bloque sobre un pedestal con aire
   alrededor, y un cartel al principio de cada fila con el nombre del grupo. Para 1.13+ saca los nombres del
   blocks.json de esa versión (`buzon-xbox\192-datos\` y los que ya bajaste); para 1.8.9/1.12.2 usa id + meta
   (`setblock x y z minecraft:<nombre> <meta>`). Escaleras/losas en sus variantes principales; plantas sobre tierra.
   Pon también `/setworldspawn` y `/gamerule doDaylightCycle false` + mediodía, sin mobs hostiles (`difficulty peaceful`).
2. Que sea idempotente (re-ejecutar no rompe nada) y que no tarde años (fill/setblock por lotes).
3. Construye la vitrina en LOS CUATRO servidores (uno a uno, apagando cada uno al acabar) y saca una foto de cada
   una (desde xemu con la build exp de tu árbol, o al menos lista de comandos + log de RCON sin errores).
4. Deja `buzon-xbox\195-servidores\arrancar-<version>.bat` (uno por servidor, con su Java y -Xmx1G). Al final
   TODOS los servidores APAGADOS.

## Prueba de la Parte A
Con la vitrina de 1.12.2 y 1.8.9 en xemu (build exp de tu árbol): hormigón, terracota, vidrio de colores,
prismarina y maderas deben verse con su bloque propio, no como lana/piedra/roble. Fotos viejo vs nuevo
(PrintWindow, nunca la pantalla entera). Mide `KB libres` y que no haya `nan`/`[X87]` en el log.

## Paridad
1.2.5: NO se toca (usuario). PS2: aún no tiene traductores modernos; anota en el informe qué commits llevar.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos; espera en el prompt.

## Al acabar
Informe `buzon-xbox\195-INFORME.md` (commits, tabla antes→después de 30 bloques de cada versión, fotos, memoria)
y en la terminal: `VIEJOS LISTOS <commit>`.
