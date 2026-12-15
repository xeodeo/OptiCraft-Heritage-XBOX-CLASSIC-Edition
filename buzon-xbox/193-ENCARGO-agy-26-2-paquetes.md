# 193 — ENCARGO agy: servidor 26.2 — pegar y abrir cofres sin que te eche (y tabla 26.3)

Árbol: `wt-agy-escudo`, rama **agy-26-2-paquetes** (desde 3fa23eb1 = tus tablas 192 ya integradas y subidas).
NO tocar: wt-opti30 (1.2.5), wt-xbox-igualada (integra Claude). Candado BUILD.lock para compilar y para xemu.

## Lo medido (servidor-26.2/logs/latest.log, Xbox 1.5.2 real, 14-12)
- `19:18:57 Player xeobox tried to attack an invalid entity` → `Attempting to attack an invalid entity`. Ya se
  arregló en 1d0f719c el formato (26.2 usa ServerboundAttackPacket id 1 solo con varint eid, ver
  `ModernJavaAdapter.cpp` case 7, `targetProto_ >= 776`). Ahora el paquete llega bien pero el servidor dice que la
  entidad no es atacable: o el eid es de otra cosa (ítem en el suelo, flecha, orbe de XP, el propio jugador, un
  marco), o el id que mandamos no es el que dio el servidor (mapa de eids del adaptador). Averigua cuál y no mandes
  ataques a entidades que el servidor no deja atacar (Java vanilla también los rechaza en el cliente).
- `19:19:50 Failed to decode packet 'serverbound/minecraft:container_click'` → al tocar un inventario/cofre.
  El formato de container_click cambió (1.21.5+ usa HashedStack para el ítem del cursor y los cambios de slot;
  26.x quizá más). Saca el formato exacto del servidor: el jar 26.2 NO está ofuscado
  (`servidor-26.2/` → `META-INF/versions/26.2/server-26.2.jar`, mira con `javap -p -c` la clase
  `ServerboundContainerClickPacket` y su STREAM_CODEC). Compara con 770-775 (minecraft-data `protocol.json`).
- Memoria: al desconectar bajaba a ~6 MB libres. Mira si el adaptador suelta sus buffers/tablas al salir.

## 26.3 (java_777)
La tabla 777 tiene 6953 estados con ids que aquí no existen (salen piedra). Sácale el blocks.json: baja el
servidor 26.3 de Mojang (piston-meta `version_manifest_v2.json`), corre
`java -DbundlerMainClass=net.minecraft.data.Main -jar server.jar --reports` (Java 25 en
`C:/Program Files/Eclipse Adoptium/jdk-25.0.5.8-hotspot`), en una carpeta nueva del scratchpad o en
`buzon-xbox/193-datos/`, y pásale tu `make_ocproto_152.py` (y `fix_ocproto_plants.py`) a java_777.
Si 26.3 no existe en el manifest, dilo y salta este punto.

## Prueba
`servidor-26.2` (puerto 25568, Java 25) + xemu con la build exp: entra, pega a un cerdo, a un ítem tirado y a una
flecha; abre un cofre, mueve ítems, shift-click, tira un ítem. Ninguna desconexión. Apaga el servidor al acabar.
Paridad: anota en el informe qué hay que llevar a 1.2.5 (wt-opti30 también tiene ModernJavaAdapter) y a PS2.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos; espera en el prompt.

## Al acabar
Informe en `buzon-xbox\193-INFORME.md` y en la terminal: `PAQUETES262 LISTOS <commit>`.

## REVISIÓN DE CLAUDE (14-12 23:20)
ACEPTADO. Leído el diff entero. Formatos nativos Packet21/23/26 comprobados contra readPacketData del port. PlayerControllerMP solo se crea en handleLogin justo antes de changeWorld1, así que el borrado nuevo con theWorld==nullptr no pisa un login en curso. Pendiente: ítems tirados salen como piedra (placeholder) hasta traducir el metadata del ItemEntity; std::mutex en PS2 -> PlatformMutex al portar.
