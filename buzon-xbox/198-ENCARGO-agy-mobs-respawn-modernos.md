# 198 — ENCARGO agy: criaturas por versión + congelón al reaparecer (servidores 1.13–26.x)

Árbol: `wt-agy-escudo`. Crea la rama **agy-mobs-modernos** desde `ef5e4f7f` (xbox-igualada-0612 ya tiene tu 197
fase A integrada + arreglos de Claude). No toques wt-xbox-igualada ni wt-opti30. BUILD.lock para compilar y xemu.
PC justo de memoria: UN servidor Java a la vez, -Xmx1G.
**Servidores del USUARIO abiertos, no los toques:** 1.20.1 (:25569), 1.5.2 (:25570) y 1.5.2-normal (:25571).
Para probar moderno usa 26.2 (:25568) y, si necesitas 1.20.1, una COPIA en otra carpeta/puerto (p. ej. 25572).

## Estado medido (usuario 15-12, Xbox real, servidor 1.20.1)
1. **Criaturas mal**: creepers se ven como cerdos, zombis no se ven. Log: `EntityPig x69 ... EntityZombie x4`.
   Causa: `ModernJavaAdapter.cpp` `modernMobTypeToNative(int32_t kind)` (~línea 712) es UNA tabla fija
   (creeper=12, zombie=44...) y lo desconocido cae a 90 (cerdo). Los ids del registro `minecraft:entity_type`
   cambian en cada versión (1.13 ... 26.3).
2. **Congelón al reaparecer**: tras morir y pulsar Reaparecer el juego se queda parado 25–56 s:
   `[xbox.watchdog] main still stuck 52000ms phase=worldTick subphase=- pending=0`, luego
   `frame=55967ms ticks=55951.2ms {worldTick=55950.0}`. Antes del 61 también tardaba. En 1.5.2 nativo va bien.
3. Ya arreglado por Claude (no lo rehagas): chat/comandos 1.19+ (`ef5e4f7f`), capas de aire (`cee48f6c`).

## Qué hacer
A. **Tabla de criaturas por protocolo**: para cada protocolo de `ModernJavaAdapter` (393..777) saca la lista
   id→nombre de `minecraft:entity_type` (minecraft-data `entities.json` por versión, o el informe
   `registries.json` del jar del servidor con `--reports`, como hiciste con 26.3 en el 193), y mapéala por NOMBRE a
   nuestros ids nativos 1.5.2 (EntityList: creeper 50, skeleton 51, spider 52, giant 53, zombie 54, slime 55, ghast 56,
   pig_zombie/zombified_piglin 57, enderman 58, cave_spider 59, silverfish 60, blaze 61, magma_cube 62, ender_dragon 63,
   wither 64, bat 65, witch 66, pig 90, sheep 91, cow 92, chicken 93, squid 94, wolf 95, mooshroom 96, snow_golem 97,
   ocelot/cat 98, iron_golem 99, villager 120) + los mobs NewFeatures que ya tenemos (hoglin, zoglin, strider, piglin...
   mira `EntityList`/NewFeatures). Lo que no exista: el más parecido (drowned/husk -> zombie, stray -> skeleton,
   wandering_trader -> villager...), NUNCA cerdo por defecto; si no hay nada parecido, no lo spawnees.
   Guarda las tablas de forma compacta (como las .ocproto o un array por protocolo); cuidado con la RAM.
   También objetos (cbAddEntity de no-vivos): flechas, bolas de fuego, TNT, vagonetas, barcas, item frames.
   Y la metadata (`modernMetaIndexMap`/similar): índices por versión para creeper (estado/cargado), zombi (bebé),
   oveja (color), etc., que no rompan.
B. **Congelón al reaparecer**: reprodúcelo en xemu (morir con `/kill` por RCON en 26.2 o en tu copia de 1.20.1),
   mide qué hace worldTick esos segundos (añade marcas al watchdog/subphase si hace falta) y arréglalo. Sospechas:
   descarga/recarga de todas las columnas tras Respawn (Legacy29Bridge 50→51, unload uno a uno), recrear WorldClient,
   o la cola de paquetes. Aceptación: reaparecer en < 2 s y sin `main stuck`.
C. Prueba en xemu (26.2 y copia 1.20.1): creeper, zombi, esqueleto, araña, enderman, aldeano, ahogado, piglin;
   que se vean con su modelo; morir y reaparecer; `/gamemode creative` y chat sin kick. Fotos viejo/nuevo.
   Mide freeKB, sin nan/X87.

## Informe y señal
`buzon-xbox\198-INFORME.md` (commits, tablas generadas, fotos, tiempos de reaparecer antes/después).
Señal al acabar: MOBS198 y LISTO seguidas del commit (palabra, espacio, palabra, espacio, commit).
Paridad: anota qué llevar a PS2 1.5.2 y a 1.2.5 (wt-opti30 tiene su propio ModernJavaAdapter con la misma tabla fija).

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos; espera en el prompt.

## D (añadido) — prueba pendiente del 197
La prueba contra `servidor-1.2.5` del arreglo 1 (PreNettyLegacyAdapter 28/29) quedó a medias cuando te quedaste sin
cuota. Hazla al final: puerta, cofre, TNT y mapa en un servidor 1.2.5, sin desincronizar. Apunta el resultado en el informe.
