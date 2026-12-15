# 197 — ENCARGO agy: la 1.5.2 habla de forma NATIVA el protocolo de la 1.5.2 (61)

Árbol: `wt-agy-escudo`, rama **agy-red-nativa-61** (la crea Claude desde xbox-igualada-0612 con tu 195 ya integrado).
NO tocar: wt-opti30 / 1.2.5 (su nativo es el 29 y está bien), wt-xbox-igualada (integra Claude).
Candado `buzon-xbox\BUILD.lock` para compilar y para xemu. PC justo de memoria: UN servidor Java a la vez, `-Xmx1G`.
**El servidor 1.20.1 (puerto 25569) puede estar en uso por el usuario: no lo toques sin que Claude te lo diga.**

## Para qué (usuario 15-12)
"En cada versión poner el online real de esa versión para no usar traductor." Hoy la 1.5.2 es 1.5.2 en todo
MENOS en la red: el cliente habla el protocolo de la **1.2.5 (29)** (`GuiConnecting.h:15`, `NetClientHandler.h:103`,
`NetworkManager.h:49`: `protocolVersion = 29`; base de erluza), y cualquier servidor, incluso un 1.5.2 real, pasa
por un traductor. Consecuencia medida hoy: reaparecer no funcionaba en servidores 1.3-26.x porque el cliente pide
respawn con Packet9 (1.2.5) y no con Packet205 (Java 1.5.2 `EntityClientPlayerMP.java:127`); arreglado a mano en
59d8a67e y 585a73aa, pero puede haber más huecos así. Objetivo: el cliente 1.5.2 habla el **61** de forma nativa,
como Java 1.5.2, y los traductores quedan solo para OTRAS versiones. Esto es también la base de la 1.6.4 (78).

## Fase 1 — ANÁLISIS (entrega aparte, sin tocar código): `buzon-xbox\197-ANALISIS.md`
1. Tabla paquete a paquete 29 vs 61 (ambos sentidos): id, campos, cambios. Fuente de verdad: Java 1.5.2
   `mcp-diff/src152/net/minecraft/src/Packet*.java` (con archivo:línea) contra nuestros `Packet*.cpp`.
   Incluye: login/handshake (Packet2 + 252/253 cifrado, 254/255), 205 ClientCommand, 204 ClientInfo,
   250 CustomPayload, 202 Abilities, 203 tab-complete, 62 sonido, 63 partículas, 206-209 marcador/equipos,
   132 tile entity, 56 MapChunks, 51, 52, 53, 104/103 (ítems con NBT), 40 metadata, 24/23 spawns, 9 respawn...
2. Quién habla con el cliente hoy en "nativo 29" y habría que adaptar: `NetClientHandler`, `PreNettyLegacyAdapter`
   (ya sabe traducir 29<->61: aprovechar su conocimiento), `ProtocolTranslator189*`, `ProtocolTranslator340*`,
   `ModernJavaAdapter`, `BedrockAdapter`, pantalla dividida, LAN, servidor integrado si lo hay (¿cómo juega el
   un jugador? ¿pasa por paquetes?), y lo que dependa de `protocolVersion` 29.
3. Plan por fases con riesgo y tamaño de cada una. Propuesta de Claude, valídala o mejórala:
   - A: el cliente habla 61 (paquetes nuevos/cambiados, login con cifrado como Java 1.5.2) y se conecta a un
     servidor **Java 1.5.2 real sin adaptador** (`mode=native`). Los traductores existentes siguen funcionando
     con una capa intermedia 29->61 (reutilizando PreNettyLegacyAdapter al revés) para no romper nada.
   - B: cada traductor (340, 189, erluza, Bedrock) pasa a emitir 61 directamente y se quita la capa.
   - C: servidores 1.2.5 (29) vía PreNettyLegacyAdapter como un destino más.
4. Para Fase 1 basta con el informe. Señal al acabar la Fase 1: `ANALISIS61 LISTO <commit-del-informe-o-0000000>`
   y espera a que Claude lo revise antes de tocar código.

## Fases siguientes (tras la revisión de Claude)
Implementar A, B, C en commits separados. Servidor de prueba nuevo: `servidor-1.5.2` (bájalo del manifest de
Mojang, `minecraft_server.1.5.2.jar`, Java 8 de `servidor-1.2.5`, puerto 25570, offline, RCON, y tu vitrina 195
con bloques 1.5.2). Aceptación de A: entrar al 1.5.2 real SIN adaptador (log `mode=native proto=61`), y probar en
xemu: login, chunks, chat, inventario, crafteo, cofres, horno, encantar, yunque, tolva, mobs, morir y reaparecer,
cama, portal al Nether, carteles, mapa, marcador. Y que 1.8.9, 1.12.2, 26.2 y la LAN/pantalla dividida sigan entrando.
Mide `KB libres`, sin `nan`/`[X87]`.

## Trampas
- No /fp:fast. No firewall. BUILD.lock. `git add` por fichero, nunca -a. Comentarios WHY (por qué 61 y no 29).
- No rompas la 1.2.5 (wt-opti30 no se toca) ni los mundos guardados.
- PS2 tendrá que seguir esto después: anota en el informe qué commits llevar.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos; espera en el prompt.

---

## REVISIÓN DE CLAUDE (15-12) — Fase 1 ACEPTADA, sigue con la FASE A (A1 + A2)

Comprobado contra `mcp-diff/src152`: Packet202 = 3 bytes (flags + 2 bytes de velocidad), Packet53 `readShort`,
Packet51 sin el int extra, Packet23 con pitch/yaw. El plan del puente `Legacy29Bridge` sin estado es MEJOR que el mío:
adelante con él. Los 3 fallos de PreNettyLegacyAdapter (:542, :1341, :1368) se arreglan en la Fase C, no ahora.

Hazlo así:
1. Commits separados y que compile cada uno: (a) paquetes 61 + ItemStack/DataWatcher; (b) puente 29↔61 cableado a
   los 6 adaptadores; (c) handlers nuevos + cifrado nativo + `kNativeProtocol=61`; (d) servidor-1.5.2 + vitrina.
2. Después del commit (b), y ANTES de seguir, prueba en xemu que 1.8.9, 1.12.2 y 26.2 entran igual que antes (misma
   vitrina, mismos bloques, ítems del suelo, cofres, morir y reaparecer). Si algo empeora, arréglalo antes de (c).
3. Packet56: buffer acotado y entrega columna a columna; mide `freeKB` tras entrar al 1.5.2 real y compáralo con el
   1.12.2 (no puede bajar más de ~1 MB). Rama de descarga de chunks (`includeInitialize && yChMin==0`) obligatoria.
4. Packet4: guarda `worldAge` y usa el valor absoluto para el cielo (arregla el cielo de noche con ciclo parado).
5. La 1.2.5 (wt-opti30) NO se toca. Nada de `#if` que cambie la 1.2.5.
6. Servidor 1.20.1 (:25569): es del USUARIO, no lo arranques ni lo pares. Para probar moderno usa el 26.2 (:25568).
7. Informe: `buzon-xbox\197-INFORME-faseA.md` (commits, pruebas con fotos viejo/nuevo, freeKB, nan/X87, lo que falte).

Señal al acabar la Fase A: escribe RED61 y A LISTA seguidas del commit final (como siempre: palabra, espacio...).

---

## REVISIÓN DE CLAUDE (15-12, Fase A) — buen trabajo, pero 5 fallos antes de integrar

Fotos y log comprobados (proto=61 mode=native, cifrado, vitrina, marcador, 1.12.2 con ítems y muerte). Revisión del
diff contra Java 1.5.2: paquetes, ItemStack/NBT, registro, Packet56 y orden del cifrado están BIEN. Arregla esto:

1. **GRAVE** `PreNettyLegacyAdapter.cpp:1191-1199`: el `default` con `targetProto_ == 28 || 29` hace
   `Packet::readPacket` (ahora formato 61) sobre bytes 1.2.5. Packet61 (+bool), 54 (+short), 60 (+3 floats),
   131 (u8 vs u16), 132 (3 int vs NBT), 107 desincronizan el flujo en un servidor 1.2.5. Pásalos por
   `decodeNative29ToPackets61`. Prueba: entrar a `servidor-1.2.5` (jre8 de ahí; puerto que tenga) y abrir una puerta,
   explotar TNT, abrir un cofre, mirar un mapa.
2. **GRAVE** Packet51 en Nether/End: `NetClientHandler.cpp:873` y `WorldClient.cpp:708/719` llaman `func_48494_a`
   sin `hasSkylight`. Java no manda la luz del cielo si `worldProvider.hasNoSky` (`Packet51MapChunk.java:152`,
   `Chunk.java:790`). Pasa `!worldClient->provider->hasNoSky` (o equivalente) en los tres sitios. OJO: los
   traductores (Packet51 de 29 vía puente y `setDecoded` de 340) ¿mandan 3 planos en el Nether? Que el puente/
   traductores y el cliente coincidan; prueba el Nether en 1.5.2 nativo Y en 1.12.2.
3. `Legacy29Bridge.cpp:371-410`: un Packet51 de 29 con `init=1, primary=0` (columna toda aire: void/skyblock en
   1.9+) ahora DESCARGA el chunk. En el puente, ese caso debe crear el chunk vacío, no descargarlo.
4. `Legacy29Bridge.cpp:295-321`: Packet23 tipo 71 en 29 = grava cayendo; en 61 = marco. Mapéalo a tipo 70 con
   data=13 (grava) — y si thrower>0, las 3 velocidades. Revisa los demás tipos 29 que cambiaron (74 huevo de dragón
   cayendo -> 70 con data=122, 11/12 vagonetas -> 10 con subtipo).
5. `Legacy29Bridge.cpp:508-526`: Packet132 de 29 pierde el mob del spawner; genera NBT `{EntityId:<nombre>}` cuando
   action==1. Y Packet4 (`:209-218`): usa `t` como worldAge, no 0.

Commits separados encima de 104e1d68. Señal al acabar: RED61 y A2 FIX seguidas del commit (misma forma de siempre).
Informe: añade una sección "Arreglos revisión" a 197-INFORME-faseA.md con las pruebas.
