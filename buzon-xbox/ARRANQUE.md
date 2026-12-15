# ARRANQUE OptiCraft (generado 15-12-2026 16:59 por scripts-claude/contexto_arranque.py)

Contexto vivo para retomar sin preguntar. Primero AHORA; luego carga la skill `opticraft` si vas a tocar código. Al cambiar de tarea o antes de cerrar, ACTUALIZA buzon-xbox/AHORA.md (3-8 líneas).

## AHORA (a mano, 15-12 16:48)
- 15-12 16:37 SUBIDO 1.5.2 e6df4bfa (gamemode/abilities 1.13+, columnas desde radio 5). servers.dat de la Xbox (E:/TDATA/FFFF4F43/.minecraft, NBT SIN comprimir) con los 7 servidores de prueba + los 2 del usuario: buzon-xbox/servidores-xbox (hacer_servers_dat.py, respaldo). agy con 199.
- 15-12 16:24 SUBIDO 1.5.2 9061cf2c (198 + columnas aparcadas + cofre + 16:9), md5 OK. agy con 199 (red 61 fase B), escuchador armado.
- 15-12 17:10 agy 198 REVISADO e integrado (merge 9061cf2c sobre 5e19ff79): criaturas por protocolo + no preloadWorld al reaparecer en MP. Prueba 1.2.5 del 197 hecha por agy (OK). Compilado, en el lanzador, subiendo cuando la Xbox tenga FTP. agy SIN encargo: siguiente = 197 Fase B.
- 15-12 16:40 5e19ff79 (igualada): columnas lejanas aparcadas comprimidas en servidor (WorldClient parkDistantColumns, log net.park), cofre sin sonido doble, rótulo 16:9 (720p). En el lanzador; subir152.sh esperando a la Xbox (dashboard). PS2: lista única en PLATAFORMAS '15-12 PS2: TODO'. agy con 198.
- 15-12 15:50 Usuario 1.5.2 BIEN: cristal colores, lanzador casillas, reaparecer (lento -> 198), traductores viejos con nuestros bloques (falta crafteo p. ej. kelp, se deja), tablas propias. Estados por versión (estado_152), no globales.
- 15-12 15:35 SUBIDO ef5e4f7f: chat/comandos 1.19+ (kick con /gamemode en 1.20.1). agy con 198 (rama agy-mobs-modernos): criaturas por protocolo (creeper=cerdo, zombi invisible), congelón 25-56 s al reaparecer en 1.20.1 (watchdog worldTick), y prueba pendiente servidor 1.2.5. Escuchador armado.
- 15-12 15:30 xeobox op + creativo en servidores 1.5.2 (vitrina :25570 RCON 25579, normal :25571 RCON 25580 pw opticraft, force-gamemode) y op en 1.20.1. Regla en memoria op-xeobox-servidores. Troncos raros en jungla = vanilla (roble grande 1/10 + arbustos).
- 15-12 15:00 1.20.1 'bad allocation': capas de aire guardadas -> cee48f6c. Cristal de colores opaco -> efa57d56 (pasada 1). Subiendo. Servidores abiertos para el usuario: 1.20.1 :25569, 1.5.2 vitrina :25570, 1.5.2 NORMAL nuevo :25571 (servidor-1.5.2-normal). Ambos arreglos anotados en PLATAFORMAS para PS2/1.2.5.
- 15-12 14:37 SUBIDO 1.5.2 bc4ccc67 (red nativa 61 fase A), md5 OK.
- 15-12 PC sin memoria: Claude Code paró la subida de la 1.5.2 red nativa 61 (bc4ccc67, ya en el lanzador). Relanzar scratchpad/subir152.sh SOLO si el usuario lo pide.
- 15-12 13:10 Red nativa 61 FASE A integrada en igualada (bc4ccc67, ff), compilada, subiendo. agy SIN CUOTA hasta ~15:00; al volver: terminar prueba servidor-1.2.5 (fix 1) y luego Fase B (197-ANALISIS §4). Servidor 1.5.2 de prueba: servidor-1.5.2 :25570 (195-servidores/arrancar-1.5.2.bat). PS2: cherry-pick b577342a 9a0b08d7 becc2dcb 104e1d68 1a88dd43 f73f05ef b4cf756d bc4ccc67.
- 15-12 12:40 agy 197 fase A entregada (104e1d68: nativo 61 + Legacy29Bridge + cifrado + servidor-1.5.2 :25570 RCON 25579). Revisión: 5 fallos (1.2.5 servers desincronizan, Nether sin luz de cielo en Packet51, columnas vacías se descargan, Packet23 tipo 71, spawner) -> devuelto a agy, señal RED61 A2 FIX. NO integrado aún.
- 15-12 PS2 sin exp: NO es que no sirva, nunca se intentó; adaptar con un único hilo de E/S que hable con el IOP. Medir antes tirones de carga/guardado en PS2 (tarjeta ps2-sin-build-exp, falta).
- 15-12 PC sin memoria: Claude Code paró el servidor 1.20.1 del usuario (:25569). Relanzarlo SOLO si el usuario lo pide. agy sigue con 197 fase A (probando en xemu).
- 15-12 11:00 agy 197 análisis ACEPTADO (buzon 197-ANALISIS.md). agy con Fase A (paquetes 61 + puente Legacy29Bridge + cifrado nativo + servidor-1.5.2 :25570), rama agy-red-nativa-61, señal RED61 A LISTA. Escuchador armado.
- 15-12 11:15 agy 195 ACEPTADO e integrado (f7fec999 = merge sobre 585a73aa), compilado, subiendo. agy con 197 fase 1 (análisis red nativa 61) en wt-agy-escudo rama agy-red-nativa-61, escuchador armado. Pendiente: cielo nocturno con ciclo parado (timeOfDay negativo) en 189/PostFlattening.
- 15-12 Usuario: cada versión con su red REAL (1.2.5=29, 1.5.2=61, 1.6.4=78). Encargo 197 escrito (red nativa 61, fase 1 = análisis), mandar a agy al recibir VIEJOS LISTOS (crear rama agy-red-nativa-61 desde igualada tras integrar 195). Servidor 1.20.1 del usuario relanzado (agy lo apagó 10:40; avisado).
- 15-12 Usuario: la 1.5.2 debe tener red NATIVA 1.5.2 (61). Siguiente encargo de agy tras 195 = 197 análisis protocolo 29->61 (luego fases). Tarjeta 152-red-protocolo-nativo-29.
- 15-12 11:00 Reaparecer: también roto en servidores 1.3-1.6.4 (PreNetty) -> 585a73aa, subiendo. Hallazgo: el cliente 1.5.2 habla por dentro el protocolo 29 (1.2.5); todo servidor pasa por traductor. Tarjeta 152-red-protocolo-nativo-29: auditar paquetes cliente->servidor contra el 61 (agy tras 195).
- 15-12 10:50 Servidor 1.20.1 ABIERTO para el usuario (:25569, vitrina de agy). Usuario murió al entrar (caída) y no podía reaparecer: ModernJavaAdapter no traducía Packet9 (nuestro cliente pide respawn con 9) -> 59d8a67e, subiendo. No cambiar el servidor sin preguntar. agy 195 sigue; su rama sale de 25a63a18 (merge, no ff).
- 15-12 10:20 Lanzador con casillas Exp (X) y 720p (BLACK), una entrada por versión: wt-wifi 496f1f1d, compilado, en el cargador, subiendo (viejo en respaldo-paks/default-lanzador-24-11.xbe). PS2: no hay build exp (solo ps2-release).
- 15-12 10:30 SUBIDO 1.5.2 25a63a18 + todas las tablas (10:14). Análisis 1.6.4 hecho: buzon 196-PLAN-1.6.4.md (151 nuevas, 864 cambiadas, 25k líneas; 12 fases) + pestaña 1.6.4 en el HTML. agy con 195. Siguiente tras 195: fase 0/1 de la 1.6.4.
- 15-12 agy con 195 (traductores 1.8.9/1.12.2 con nuestros bloques + vitrina de bloques por RCON en los 4 servidores de prueba), rama agy-traductores-viejos, escuchador armado. Subiendo 1.5.2 25a63a18 + tablas (subir192.sh). Receptor UDP vivo (pid 34860).
- 15-12 agy 194: ítems del suelo reales integrado en 1.5.2 (25a63a18), compilado y en el lanzador, SIN SUBIR (subir192.sh cuando el usuario diga). 1.2.5 se queda como está (port aparcado en agy-125-paquetes). agy SIN encargo: el usuario decide. PLATAFORMAS: resumen traductores por consola (PS2 nada).
- 10-12 1000c23c: lava que fluye miraba chunks sin cargar (150-350 ms) -> se para en ellos; 1 descarga-con-guardado por tick (eran 2 x 13-22 ms); log "slow mesh step" movido al planificador real (PcLegacyMeshScheduler; el de RenderGlobal era código muerto en Xbox). Pendiente: build= 200-340 ms (malla) sin explicar, gen 20-46 ms; 820 ms de entidades una vez. Subiendo bo1xisydq. Portar a PS2 y 1.2.5 si funciona.
- 15-12 PC sin memoria: Claude Code paró la subida subir192.sh (1.5.2 ccdd6aae + 26 tablas 1.5.2 + 6 tablas 1.2.5, todo ya en el lanzador). Relanzar scratchpad/subir192.sh solo si el usuario lo pide.
- 14-12 23:20 agy 193 ACEPTADO (ccdd6aae ff en igualada): 26.2 pegar/cofres sin kick, limpieza memoria al salir, tabla 777. Compilado y en el lanzador; subir192.sh (bgqjff91c) esperando a la Xbox, sube XBE+tablas. agy con 194 = portar 193 a 1.2.5 (wt-agy-125 rama agy-125-paquetes desde db53bceb) + ítems tirados con su ítem real. Ítems tirados salen como piedra en servers 1.13+ (antes cerdos).
- 14-12 22:50 agy 192 ACEPTADO (3fa23eb1, ff en xbox-igualada-0612): tablas propias 1.5.2 (bloques 1.5.2 + NewFeatures), Packet52 12 bits, texturas NewFeatures en MP. Compilado, subiendo XBE + 25 tablas 1.5.2 + 6 tablas 1.2.5 (subir192.sh). agy con 193.
- 14-12 22:15 SUBIDA 1.2.5 d7acc139 (huevo, colores, log texturas). Tablas 770-775 sin arbustos secos (a3098582 en 1.5.2, db53bceb en 1.2.5), copiadas al lanzador, SIN subir por FTP. agy con 192 = tablas de protocolo propias de la 1.5.2 (usar bloques 1.5.2 + los 408 NewFeatures 516..923 en vez de piedra/sustitutos 1.2.5), wt-agy-escudo rama agy-tablas-152, escuchador armado. 1.2.5 se queda con las de erluza.
- 14-12 20:45 1.2.5 d7acc139 (huevo dragón creativo, colores § 2ª línea, log búsqueda texturas) commiteado y en el lanzador, SIN SUBIR: Claude Code paró la subida por falta de memoria. Relanzar scratchpad/subir125.sh solo si el usuario lo pide.
- 14-12 19:50 Usuario: Nether 1.2.5, SMP alfombras, letra borrosa 1.2.5, frase menú BIEN. 1.2.5: huevo de dragón al creativo + colores § en 2ª línea + log tiempo búsqueda texturas -> subiendo. Pedir que abra Descargar texturas y leer "search attempt".
- 14-12 19:35 La 1.2.5 de las 14:45 venía de wt-agy-125 (MC_LOG_LEVEL=0, sin IP de log) -> no mandaba log. Recompilada desde wt-opti30 (05cc83ba = traductores + nubes + arreglos 26.2, log a 192.168.0.18), subiendo. NUNCA subir 1.2.5 desde wt-agy-125.
- 14-12 19:25 Usuario: nubes, auditoría y traductores (entrar a cada versión) BIEN en 1.5.2. Servidores de prueba apagados. Pendiente 26.2: attack invalid entity + container_click; ir mejorando la traducción por versión. Llevar 1d0f719c a 1.2.5.
- 14-12 19:15 1d0f719c (26.2: cuelgue en Auto, golpear, arbustos) compilado, subiendo con java_776. Servidores abiertos: 26.2 :25568 y 1.20.1 :25569. Falta: llevar 1d0f719c a 1.2.5; tablas 770-777 con fix_ocproto_plants.py.
- 14-12 19:10 Wither BIEN. Auditoría: solo falta XP. Nubes negras desde el suelo -> a876ed09 apaga la luz antes de dibujarlas, subiendo. Servidor 26.2 en servidor-26.2 puerto 25568 (Java 25 de Adoptium) para probar traductor moderno.
- 14-12 18:51 SUBIDO 1.5.2 5a1fa524 (Wither menos tirones, agy 191). Probar Wither; si luz rara tras explosiones -> revertir 2c572ba8. Servidor 1.8.9 apagado (relanzar si lo pide).
- 14-12 PC sin memoria: Claude Code paró el servidor 1.8.9 y la subida del Wither (5a1fa524, solo en el lanzador, SIN SUBIR). Relanzar solo si el usuario lo pide: scratchpad/subir152.sh y servidor-1.8.9 (jre8 de servidor-1.2.5).
- 14-12 15:40 1.5.2 5a1fa524 Wither (agy 191, sin informe: agy SIN CUOTA ~2h45) compilado por Claude, subiendo (espera al dashboard). Servidor de prueba 1.8.9 en servidor-1.8.9 puerto 25567 (allow-flight): la Xbox ENTRÓ con el traductor (log del servidor), la echó "Flying is not enabled". Si 2c572ba8 da luz rara tras explosiones, revertirlo.
- 14-12 15:05 SUBIDO 1.5.2 2827de0b: traductores de erluza (17fcf639, agy 190) + ChestFinder marca vagonetas con cofre. agy LIBRE. Siguiente: 1.6.4 (plan) o Wither tirones.

## Chat anterior (15-12 16:36): últimos pedidos del usuario
- eso del mando ya lo teniamos en miencargy creo mria biuen no rcuero bien y en re4
- ya aprendiste entocnes ve daejando como aghecrlo asmrapidoo
- y entonces?
- que paso te quedasteed xd? ya esta esperando no se que pasooo
- pero veo xemu abierto
- This session is being continued from a previous conversation that ran out of context. The summary below covers the earlier portion of the conversation. Summary: 1. Primary Request and Intent: - The user (Spanish, informa
Última respuesta de Claude:
El xemu de las pruebas ya está cerrado. No queda nada mío corriendo.

Aviso: Claude Code ha parado el receptor del log de la consola (el que recoge lo que manda la Xbox) porque el PC se estaba quedando sin memoria. Si vas a jugar en la consola y quieres que lea el log, dime "enciende el log" y lo vuelvo a lanzar.

## Encargos recientes (agy)
- 197-ENCARGO-agy-red-nativa-61.md: informe entregado (¿revisado por Claude?)
- 198-ENCARGO-agy-mobs-respawn-modernos.md: informe entregado (¿revisado por Claude?)
- 199-ENCARGO-agy-red61-faseB.md: SIN INFORME (agy trabajando o parado)
- 200-ENCARGO-agy-movimiento-entidades.md: SIN INFORME (agy trabajando o parado)

## Tareas abiertas más recientes (104 abiertas; detalle en buzon-xbox/estado/)
- [falta] 1.5.2: Opción 16:9 no cambia nada en 720p
- [en_marcha] 1.5.2: Servidores 1.13+: las criaturas no se mueven ni se ve el daño (golpe tarda en notarse)
- [por_probar] 1.5.2: Servidores 1.13+: criaturas mal (creeper como cerdo, zombis invisibles) y congelón 25-56 s al reapar
- [por_probar] ambas: Lanzador: una entrada por versión + casillas Exp (X) y 720p (BLACK) que eligen la XBE
- [por_probar] 1.5.2: Chat y /comandos en servidores 1.19+ echaban (p. ej. /gamemode en 1.20.1)
- [por_probar] 1.5.2: Servidor 1.20.1 echaba con 'bad allocation' y lag
- [falta] PS2: PS2: adaptar la experimental (hilo de E/S de chunks único, respetando el IOP)
- [falta] 1.6.4: Red nativa 1.6.4 (protocolo 78): montar, atributos, carteles, correas
- [falta] 1.6.4: Packs de recursos con estructura 1.6 (assets/minecraft, .mcmeta, animaciones)
- [falta] 1.6.4: Auditoría 1.6.4 contra Java, clase por clase (como la 187 de la 1.5.2)
- [falta] 1.5.2: Después de la 1.5.2: port a 1.6.4 y luego 1.7.10 (techo realista; 1.8+ no cabe)
- [falta] 1.6.4: Zombis con refuerzos y aldeanos zombi en grupo, arañas con efectos, bruja; pociones Absorción y Mejo

## Entorno ahora
- BUILD.lock: PUESTO (﻿claude build 1.6.4 fase 0)
- USB PS2: no conectada
- Escuchador log UDP 9999: abierto
- Buzón, lo último tocado: 200-fotos (15-12 16:58), BUILD.lock (15-12 16:57), ESTADO-OPTICRAFT.html (15-12 16:56), 200-datos (15-12 16:51), PLATAFORMAS-QUE-HACER.md (15-12 16:51), AHORA.md (15-12 16:48)

## Ramas y árboles
- PS2 1.5.2 (port152-ps2) `wt-152-ps2` rama `port152-erluza-0612`
    35bd680f 10-12 16:06 Arrows: resolve the shooter by id, never through the cached pointer
    758a0bb3 09-12 10:57 Chunk save: write pending block ticks packed, not as NBT objects
    5508ae95 09-12 10:37 Offhand slot back to a plain Slot, no drawn shield outline
- Xbox 1.5.2 (port152-int) `wt-build-152` rama `port152-int`, 61 ficheros SIN COMMIT
    3f9e043d 04-12 11:57 Arrows: renderDistanceWeight 10 like Java (they vanished past ~32 blocks)
    3e7fcd6c 04-12 10:31 Server list: store the latency of the old 0xFE ping (signal bars for 1.2.5-1.5.2 servers)
    eccd52fd 03-12 11:51 Create world: don't reopen the name keyboard when coming back from Game Options
- Xbox 1.2.5 (opti30-erluza) `wt-opti30` rama `opti30-erluza`
    db53bceb 14-12 22:04 Protocol tables 1.21.5 to 26.1: real plants instead of dead bushes (from 1.5.2 a3098582)
    d7acc139 14-12 19:46 1.2.5: dragon egg in creative, colour codes carry across wrapped lines, time texture sear
    05cc83ba 14-12 19:26 26.2 servers: no crash on first frame, attack packet, and real plants instead of dead bus
- ELF de prueba USB `wt-ps2-usb` rama `HEAD`, 16 ficheros SIN COMMIT
    87374100 03-12 15:04 ps2: enable Modrinth texture pack downloader and skin HTTPS TLS cleanup
    a76749ad 03-12 14:59 net: share ConsoleHttp across Xbox/PS2 and enable PS2 DNS + HTTPS
    f826ca6e 03-12 13:58 Add shared Mbed TLS 3.6.2 ConsoleTls layer for Xbox and PS2
- Repo principal `OptiCraftHeritageEdition` rama `xbox-unificada`
    5802c267 30-09 11:33 PS2: console crafting menu, and fixes so the branch builds for PS2
    65bd2a8f 29-09 14:50 Xbox docs: feature list, crash log for worker threads, network time limits
    ecb3bfe4 29-09 14:37 Xbox docs: split screen, assets.pak, normal/experimental builds, OptiJuegos merge

## Último traspaso: 160-TRASPASO-03-12-noche.md (03-12 15:58)
# 160 — Traspaso 03-12 noche (PS2 a tope, Xbox pendiente)

## Dónde está todo
- Rama buena PS2+Xbox 1.5.2: `wt-152-ps2` (port152-ps2). Últimos commits: 9b926a53 (login MS de agy, solo PS2),
  764e2b27 (Claude: readUrl/postUrl stub en PS2, 403, teclado USB apagado), 23336aa8 (connect con timeout: refrescar
  Multijugador con server muerto congelaba), 89a3a3cd (socket no falla por errno viejo + logs de por qué se corta HTTPS).
- ELF de prueba (sin login): worktree `wt-ps2-usb` (detached, cambios sin commit = los mismos arreglos) →
  `buzon-xbox\OptiCraft-ps2-157-arreglado.elf`. PENDIENTE copiarlo a la USB `E:\APPS\OptiCraft152\OptiCraft.elf`.
- Irx de teclado/ratón quitados de la USB (colgaban el arranque): en `%TEMP%\irx-usb-quitados`.
- Netlog UDP 9999 escuchando (xbox-spike\escuchar_log.py → xbox-spike\netlog.txt; lo de hoy desde la línea 441124).

## Probado en PS2 real hoy
- Skins: buscar OK (minotar HTTP). Usar: dice guardada pero no se ve ni sale en la lista (se guarda en la MC) → agy 158 p.21: a la USB.
- Modrinth: búsqueda HTTPS OK; descarga se corta a 32 KB (NoConnection) → 89a3a3cd añade SO_ERROR + logs; volver a probar.
- Multijugador: refrescar con server apagado → muy lento (no cuelgue) → 23336aa8.
- Con usbd/ps2kbd/ps2mouse.irx en data/irx NO arranca (log `158-debug-cuelgue-kbd.log`).

## agy
Sin cuota hasta ~17:10. Al volver: lee el final de `158-ENCARGO-agy-login-microsoft.md` (puntos 4-21, orden: 10, 21,
4-9, 11-20). Escuchador: `--hecho "LOGIN LISTO [0-9a-f]{7,}" --informe ...158-INFORME-agy.md`.
Regla: Claude lee TODO el diff de agy antes de aceptarlo (memoria revisar-codigo-agy).

## Documentación
`159-PS2-HILOS-HARDWARE.md` (la escribe un agente: hilos, prioridades, IOP, aprovechamiento VU0/VU1/IOP/SPU2/IPU/scratchpad).

## Xbox pendiente
Sección "XBOX PENDIENTE" de `154-COLA-TRAER-DE-ERLUZA.md`. Tras 89a3a3cd hay que compilar Xbox (ConsoleTls.cpp incluye platform/Log.h).

## Añadido después
- af057077: skins descargadas en PS2 → <USB>/skins (la MC solo se lee).
