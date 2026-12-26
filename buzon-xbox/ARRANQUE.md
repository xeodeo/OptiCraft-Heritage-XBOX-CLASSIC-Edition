# ARRANQUE OptiCraft (generado 25-12-2026 17:34 por scripts-claude/contexto_arranque.py)

Contexto vivo para retomar sin preguntar. Primero AHORA; luego carga la skill `opticraft` si vas a tocar código. Al cambiar de tarea o antes de cerrar, ACTUALIZA buzon-xbox/AHORA.md (3-8 líneas).

## AHORA (a mano, 25-12 17:10)
- 25-12 16:10 LÍMITE 5H de los agentes (vuelve 18:40). Parados a medias, sin commit: gen-1710-b (wt-1710, biomas especiales/colores, 18 ficheros), juego-1710 (wt-1710-juego, CTM/colores OptiFine bloques 1.7, 9 ficheros), opt-nether (wt-164-opt, 3 commits harness + 9 sin commit), opt-xbox-2-3 (push buffer; XADPCM cancelado, ya hay PCM MCPC). Revisión exp/normal HECHA (236, sin fallos). 1.7.10 preview compilada (con biomas a medias) y subiendo a Xbox OptiCraft\1.7.10 (subir1710.sh). Cerré el xemu y BUILD.lock del gen-1710-b muerto. A las 18:41 reanudar los 4 agentes.
- 25-12 14:10 ORDEN DEL USUARIO: cuando acaben los agentes (gen-1710-b, juego-1710, optifine-1710) o si se quedan sin crédito: revisar, push, actualizar contexto, y HIBERNAR el PC (shutdown /h). Si el usuario dice 'hiberna' (>90 % de la ventana 5 h), guardar y hibernar ya.
- 25-12 gen-1710-b: biomas 1.7.10 ~20x más rápidos, exactos (wt-1710 05c0f12d; xemu biomes 220-450 -> ~10 ms/chunk). Sigue: biomas especiales.
- 25-12 gen-1710-b: paso 4 de 1.7.10 HECHO (wt-1710 51ff16ef..5387dbed): árboles y decorador iguales al jar (replay 100 populates sin desfase). Sin push ni subida. Sigue: biomas especiales. Detalle en 227.
- 25-12 14:05 En marcha: gen-1710-b (wt-1710, árboles/decorador paso 4; pendiente acelerar GenLayer), juego-1710 (wt-1710-juego, comandos+pesca, luego shaders; informe 232), optifine-1710 (descarga+descompila OF 1.7.10, informe 233). Texturas animadas 3 versiones compiladas/push, subida a Xbox esperando FTP (bvvap293c). Todo pusheado (port1710, port1710-juego nuevas). Commits a nombre de xeodeo desde ahora.
- 25-12 13:20 gen-1710-b: paso 3 de 1.7.10 hecho (wt-1710 a89411c9; bloques 1.7.10, arte del jar, pak en wt-1710/build/port1710-assets.pak, sin subir). Sigue: árboles y decorador 1.7.10. Detalle en 227.
- 25-12 12:40 1.7.10 (gen-1710-b, wt-1710): prueba en xemu OK (arranca, genera, sin crash, fps como 1.6.4); generar chunk ~2x más lento (biomas GenLayer1710). Siguiente: paso 3 bloques/texturas 1.7.10 + pak propio. Progreso en 227.
- 25-12 16:10 Usuario se fue. 1.7.10 APROBADA: generación 1.7 completa a 128 de alto (agente gen-1710 en wt-1710/port1710, progreso en 227). Barco 225 y agy PS2 226 en marcha. Resumen del día: 228-RESUMEN-24-25-12.html. HTML estado con pestaña 1.7.10.
- 25-12 11:00 Lava como Java 1.6.4 (port164 167ac7ab, sin compilar aún; la lava del Nether 3x más rápida de 1.6.4 NO puesta, medir antes). En marcha: subagente barco moderno 1.9-1.13 en wt-164 (encargo 225), subagente 1.7.10 descompilar + estudio generación (informe 227, solo mcp-diff), agy (Opus en agy) PS2 cherry-picks de juego en wt-152-ps2 (encargo 226, señal 'PS2 226 LISTO'). Escuchador UDP abierto.
- 24-12 12:00 Estado completo en buzon 223 (qué falta 1.6.4, Xbox vs PS2, 1.2.5). Revertido hilo chunks baja prioridad (bc99275e, peor). Cofres de Navidad 1.5.2 4f9085ba / 1.6.4 3a7d9ade (compilando/subiendo). Subagente: auditoría 1.6.4 tanda 3 (barca/vagoneta, pistón creativo, redstone) -> informe 224. Servidores abiertos 1.20.1 :25569 (caballos) y 1.2.5 :25565.
- 24-12 10:45 HTML de estado al día: cristales tintados (por probar 1.6.4+1.5.2), chunks tras tp (por probar las 3), admin Wurst (Killaura probado, resto por probar). TikTok v4 (OptiCraft-tiktok-animado4.mp4, humanos PS2 + voces Gemini) esperando opinión. Falcon (itarqos5) ofrecido como referencia del protocolo 26.3, sin clonar.
- 19-12 14:10 TikTok v4 (humanos 3D PS2 + voz Gemini): animado/escena4.html + lib4/ (gente.js Quaternius UBC+UAL CC0, casa.js muebles Kenney CC0, ropa.js, post.js). Voz: tts_gemini.py guion4.json (clave en video-tiktok/clave-gemini.txt, NO subir) -> alinear_gemini.py (faster-whisper) -> linea_tiempo4.json. Render frames4 + SUF=4 final.py -> video-tiktok/OptiCraft-tiktok-animado4.mp4.
- 19-12 14:20 TikTok v3 (historia: Vale hace oficio, encuentra la Xbox, la conectan, descargan el port): video-tiktok/OptiCraft-tiktok-animado3.mp4. animado/escena3.html + guion3.json + voces.py guion3.json 3 + SUF=3 final.py (mete clips/vuelo-jungla.mp4 real de xemu). Clips xemu 222 listos. Pendiente: mejores voces (Gemini TTS con clave de AI Studio o Fish Audio).
- 19-12 12:40 TikTok ANIMADO hecho: video-tiktok/OptiCraft-tiktok-animado.mp4 (51 s). animado/: guion.json -> voces.py (edge-tts es-CO Gonzalo/Salome) -> render.mjs escena2.html frames -> final.py (musica chiptune propia, efectos, subtitulos ASS). Esperando opinion del usuario.
- 19-12 11:55 TikTok OptiCraft: carpeta video-tiktok/ (montar.py + tramos.json + voz Kokoro em_alex). v2 hecho con el video del movil (OptiCraft-tiktok-v2-em_alex.mp4). Subagente grabando clips xemu (nota 222). Siguiente: video ANIMADO completo (voxel 3D + shader PS2), lo pidió el usuario.
- 17-12 19:00 Cristales tintados opacos en inventario/mano/suelo -> blend en pass 1 (1.6.4 6a78a197, 1.5.2 dd603c08; 1.2.5 no tiene; PS2 pendiente). Compilado, push, subido. POR PROBAR.
- 17-12 18:25 220 chunks tras tp ACEPTADO (1.6.4 b2812e10, 1.5.2 93c34173, 1.2.5 9677b244; PS2 pendiente en PLATAFORMAS). 1.6.4 con admin: Fly velocidades 0d6c9717, Speed Strafe Meteor 8817d25f, AntiKick 7b9f8075. Push hecho, SUBIDO las 3 18:35 (md5 OK). POR PROBAR en consola.
- 17-12 Tomo el relevo del chat que murió (traspaso 219). Scripts de compilar/subir rescatados en scripts-claude/compilar (LEEME.md). Subagente con 220 chunks tras tp (wt-164, BUILD.lock). Fly "Wurst seguro" bdd868d1 subido, POR PROBAR.
- 17-12 Admin Wurst 1.6.4: Killaura PROBADO (pasa el anticheat 3DS). Fly Wurst 0.6 detectado como Speed -> modo "Wurst seguro" 0.26 (bdd868d1), subido, POR PROBAR. Notas 218.
- 17-12 17:25 217 ACEPTADO (soltar/creativo/espada, 3 árboles), push, SUBIDO 17:20 las 3 (1.6.4 incluye Wurst baa1da0d). Lluvia/inventario PROBADO; anotado para PS2 en PLATAFORMAS. Tarjeta 164-admin-wurst.
- 17-12 Admin 1.6.4 Wurst en port164 baa1da0d (push), compilado, en el lanzador, subiendo XBE. POR PROBAR contra el servidor 3DS (Killaura, Fly Wurst, NoFall, Criticals, Reach, Speed, SafeWalk, Scaffold, TriggerBot, AutoArmor). Luego portar a 1.5.2 y 1.2.5. Notas 218.
- 17-12 16:55 Usuario: 164-f8 comandos PROBADO. 1.20.1 creativo: soltar no va y crash al soltar desde creativo (ItemStack colgante tras SetSlot) -> subagente 217 (datos en 217-datos).
- 17-12 16:35 Cuelgue 1.20.1 en consola = llround UCRT con SSE2 -> x87 en las 3 (5708783a/e7c37ddf/587d14ba), + vsync adaptativo; compilado, push, subiendo. Servidor 1.6.4 reiniciado con enable-command-block=true. Confirmado por usuario: 164 f6/f7/f9 probados.
- 17-12 16:00 216 OK sin cambios: 1.6.4 entra y juega en servidor 1.2.5 (proto 29) y 1.5.2 (61) en xemu. Tarjeta 164-entra-125-152.
- 17-12 15:50 Servidores del usuario 1.6.4 :25574 y 1.20.1 :25569 REABIERTOS (tp/objetos al entrar b7xyj0dmv). Log: lluvia clavaba 30.0 fps (frame 17-18 ms con vsync ONE). Vsync ONE_OR_IMMEDIATE en las 3 (a5d78465/43dd2894/58f02736); compila+sube tras el BUILD.lock del 216 (bqj2na9j6).
- 17-12 15:33 SUBIDO a la Xbox: 1.6.4 c138fce2, 1.5.2 df9f9ad8, 1.2.5 3d328ef7 (cielo negro superplano + sin sonda GPU). Falta de memoria mató los servidores del usuario 25574 y 25569 (apagados; preguntar antes de encender). Subagente 216 (1.6.4 contra servidor 1.2.5/1.5.2) en curso.
- 17-12 14:00 215 cielo negro en servidores superplanos ACEPTADO (c138fce2 / df9f9ad8 / 3d328ef7, WorldClient re-registra el provider), push, en el lanzador; subir XBE tras bjq5ld0fj. Nubes negras en mundo normal no reproducidas.
- 17-12 13:35 Sonda GPU apagada en las 3 (fdd8d34d/4dbb4e29/1fcf6af1), compilado, push, subiendo XBE. Servidor 1.20.1 :25569 abierto en creativo con 6 caballos junto al spawn. 1.6.4 :25574: zona de bloques de comandos en r.-1.1 (-128..-113, 544..559), tp al entrar (bwdsmh4iy). Subagente 215 cielo/nubes negras en servidor.
- 17-12 12:36 SUBIDO TODO a la Xbox (md5 OK): 1.6.4 port164 a3e6b971 (traductores caballos, auditoría tandas 1-2, tope zombis, fps lluvia), 1.5.2 8075d652, 1.2.5 1b8cb940, servers.dat con "1.6.4 pruebas".
- 17-12 13:00 214 caballos en traductores 1.8.9/1.7/1.9-1.12.1 ACEPTADO (0a8e6493, a3e6b971), push, compilado, en el lanzador. Subidas a la Xbox se rinden (sin FTP 1 h): relanzar cuando diga "sube". Pendiente portar a 1.5.2 los arreglos del PreFlattening (PLATAFORMAS 17-12).
- 17-12 12:40 213 auditoría tanda 2 ACEPTADA (35143806..b58b425f) + tope Xbox objetivo 16/camino 32 (ad64cb1c, xemu 40 zombis bajaba a 32-39 fps). port164 push, en el lanzador; subida 3 versiones (b82tciarj) + 1.6.4 (b534hj7yb) esperando FTP.
- 17-12 11:50 212 traductores ACEPTADO (ac352852 1.12.2, 8a9e1e5f 1.13+; falta 1.8.9/1.9-1.12.1). Aldeanos 1.6.4 6f6028d4. Auditoría tanda 1 6487a0e8. port164 push, compilado, en el lanzador; subida 1.6.4 en cola tras b82tciarj. Borrables: servidor-212-1.12.2, servidor-212-1.20.1. Siguiente: auditoría tanda 2 (followRange, lobo, tooltip).
- 17-12 11:05 Al hibernar se cortó todo: NADA de anoche subió a la Xbox. Relanzada subida 3 versiones + servers.dat (b82tciarj, espera FTP). 212 a medias: ac352852 (1.12.2 caballos) commiteado, 1.13+ sin commit; subagente reanudado. Servidor 1.6.4 :25574 y escuchador UDP relanzados. BUILD.lock viejo del 212 borrado.
- 16-12 21:45 HIBERNA el usuario. Estado: TODO compilado y en el lanzador: 1.6.4 port164 598c3d9b (recetas 9510dac7 + fps lluvia/inventario/nubes 211), 1.5.2 8075d652, 1.2.5 1b8cb940, push hecho. Subida a la Xbox de las 3 (bzdox900b) y servers.dat (b902qh1pt) en curso/esperando FTP: si se cortan, relanzar SOLO si el usuario dice "sube". Servidor 1.6.4 del usuario ABIERTO :25574 (servidor-1.6.4-prueba, mundo-usuario, semilla 314). Subagente con 212 traductores con caballos en wt-164 (si muere al hibernar: SendMessage al mismo o relanzar con 212-ENCARGO). Cola: auditoría 210 tanda 1 (reglas naturalRegeneration/doDaylightCycle, hambre al curar, /effect clear, /kill) -> tanda 2 IA. Tarjetas nuevas: cola de chunks, superplano MP cielo negro. agy sin cuota hasta ~22-12. PS2: resumen al final de PLATAFORMAS.
- 16-12 21:05 Servidor 1.6.4 ABIERTO para el usuario: servidor-1.6.4-prueba :25574 (mundo-usuario, semilla 314, difícil, creativo, RCON 25584 pw opticraft; props viejas en server.properties.208); servers.dat con "1.6.4 pruebas" subiendo cuando haya FTP. Auditoría 210 hecha (0/9/14). Subagente con 211 fps lluvia/inventario (3 versiones). Cola: tanda 1 auditoría, traductores caballos.
- 16-12 20:45 SUBIDO todo a la Xbox (md5 OK): 1.6.4 carpeta entera (port164 730bfa20 + pak 82f52162), 1.5.2 171a5f0d, 1.2.5 48fcf8ce. Subagente con 210 auditoría 1.6.4 (solo lectura); después traductores con caballos (164-f9c).
- 16-12 19:30 1.6.4 fases 7 (209) y 5 (205) ACEPTADAS, port164 730bfa20 push, recompilando limpio (b7gngiuqn) -> lanzador; pak 82f52162 ya en lanzador. 1.5.2 manzana encantada 171a5f0d (compila bybrvkxo7) + espacios duros 9d8243e8; 1.2.5 48fcf8ce. Nada subido a la Xbox (sin FTP). Siguiente: traductores con caballos (164-f9c). Claude: límite semanal casi agotado (vuelve 20:00).
- 16-12 16:20 agy SIN CUOTA semanal (Claude 161 h, Gemini 1%): 205 pasa a subagente de Claude. Cola subagente (1 a la vez, límite vuelve 17:10): 209 fase 7 (SendMessage al mismo agente) -> 205 mobs/pociones/absorción -> traductores con caballos (tarjeta 164-f9c). Huevos caballo zombi/esqueleto c793fd53 en el lanzador, sin subir.
- 16-12 15:00 208 red nativa 78 ACEPTADO (port164 37a13481, push), compilado, en el lanzador, subiendo XBE 1.6.4 (espera FTP). Subagente con 209 fase 7 HUD/interfaz en wt-164. agy: temporizador bz9mmkq29 (~16:15) -> merge port164 y seguir 205.

## Chat anterior (22-12 18:05): últimos pedidos del usuario
- This session is being continued from a previous conversation that ran out of context. The summary below covers the earlier portion of the conversation. Summary: 1. Primary Request and Intent: - The user (Spanish, informa
- nada mas para ganar fps aun no voy a proabr en consola
- sube
- antes sientoq ue esta como mas lag como ves el log?
- el segudno mapa iba perfecto y 3 bien osea es algo ams ojo con eso
- como vamos veo que me estas dañando el dico tenemos como 40 iso borra las mas viejas htascias deja todo anotado etc gracias
Última respuesta de Claude:
Ya hay sitio: el disco pasó de **123 GB libres a 208 GB**.

**Qué borré:**
- Las 32 ISOs más viejas de BT3, todas de compilaciones de octubre.
- Su carpeta `iso` desempaquetada, que era otra copia de 2,8 GB cada una.

Si alguna vez hace falta, cualquiera se rehace compilando su commit. La lista con el árbol y el commit de cada una está en `buzon\ISOS-BORRADAS-22-12.md`.

**Qué dejé:**
- La de ahora (wt-p74).
- Las 7 del 13-12, entre ellas las dos que se congelan en Namek, por si hay que reproducirlo.
- El ISO original del juego en Descargas.

No toqué las ISOs de Minecraft ni las de RE4.

**Cómo vamos:**
- En la Xbox está la **prueba94** y todavía no se ha jugado. Lleva:
  - la memoria liberada del escenario;
  - el marcador y los efectos más rápidos;
  - la medición de qué parte le pesa a la gráfica.
- El lag solo pasa en Dying Namek; los otros mapas iban perfectos.
- Lo siguiente es una pelea en Dying Namek de más de un minuto, para ver qué parte del dibujo pesa ahí y recortarla.
- El receptor del log ahora está apagado. Antes de jugar dime "enciende el log".

Todo esto está apuntado en `buzon\75-ESTADO-13-12.md`, en la sección "CÓMO VAMOS (22-12)", y en mi memoria. También dejé apuntado que hay que borrar las ISOs de los árboles viejos al terminar cada prueba, para que no se vuelvan a acumular.

## Encargos recientes (agy)
- 232-ENCARGO-1710-juego-completo.md: informe entregado (¿revisado por Claude?)
- 233-INFORME-optifine-1710.md: informe entregado (¿revisado por Claude?)
- 234-INFORME-pushbuffer-xadpcm.md: informe entregado (¿revisado por Claude?)
- 236-INFORME-revision-exp-normal.md: informe entregado (¿revisado por Claude?)

## Tareas abiertas más recientes (107 abiertas; detalle en buzon-xbox/estado/)
- [en_marcha] 1.7.10: 1.7.10 completa: pesca, Super Secret Settings, comandos, chat JSON, gallina jinete, maceta, sonidos,
- [por_probar] todas: Texturas animadas escritas directo en la textura de la gráfica (−520 KB)
- [en_marcha] 1.7.10: 1.7.10: generación de mundo de Java 1.7.10 (biomas, árboles, terreno) a 128 de alto
- [falta] todas: Idea: online con amigos (System Link en LAN + XLink Kai, o amigos e invitaciones propios)
- [por_probar] 1.6.4: Lava que se retira como Java 1.6.4
- [por_probar] PS2: PS2: arreglos de juego de la Xbox (semillas, cristales, chunks tras tp, manzana, Navidad, fps lluvia
- [falta] 1.7.10: 1.7.10: carpeta propia, partidas propias y entrada en el lanzador
- [por_probar] 1.6.4: Auditoría 1.6.4 contra Java: tanda 3 (barca, vagoneta, pistón en creativo)
- [por_probar] todas: Cofres de Navidad (regalo) del 24 al 26 de diciembre
- [por_probar] 1.6.4: Auditoría tanda 2: zombis te ven de lejos, lobo domado, tooltip con daño de ataque
- [por_probar] 1.5.2: Manzana dorada encantada se gasta y alimenta
- [por_probar] 1.6.4: Zombis con refuerzos y aldeanos zombi en grupo, arañas con efectos, bruja; pociones Absorción y Mejo

## Entorno ahora
- BUILD.lock: PUESTO (claude CTM fix build 1.6.4+1.5.2 17:33)
- USB PS2: no conectada
- Escuchador log UDP 9999: abierto
- Buzón, lo último tocado: BUILD.lock (25-12 17:33), ARRANQUE.md (25-12 17:28), 223-PENDIENTE-24-12.md (25-12 17:26), AHORA.md (25-12 17:10), 234-INFORME-pushbuffer-xadpcm.md (25-12 17:08), 232-INFORME-1710-juego.md (25-12 16:56)

## Ramas y árboles
- PS2 1.5.2 (port152-ps2) `wt-152-ps2` rama `port152-erluza-0612`
    bbda749e 25-12 11:02 fps with rain/snow and inventories (Xbox 8075d652) + PS2 guards
    cae64202 25-12 11:00 Christmas chests from 24 to 26 December, like Java
    5a733613 25-12 11:00 PS2: skip wrapped renderers in markRenderersInRange (part of Xbox 93c34173)
- Xbox 1.5.2 (port152-int) `wt-build-152` rama `port152-int`, 61 ficheros SIN COMMIT
    3f9e043d 04-12 11:57 Arrows: renderDistanceWeight 10 like Java (they vanished past ~32 blocks)
    3e7fcd6c 04-12 10:31 Server list: store the latency of the old 0xFE ping (signal bars for 1.2.5-1.5.2 servers)
    eccd52fd 03-12 11:51 Create world: don't reopen the name keyboard when coming back from Game Options
- Xbox 1.2.5 (opti30-erluza) `wt-opti30` rama `opti30-erluza`
    adfee829 25-12 12:14 Xbox: write animated tiles straight into the swizzled texture
    9677b244 17-12 18:07 Xbox: chunks missing after a teleport, build queue that never drained (port of 1.6.4 b281
    a14b4b92 17-12 17:07 Translators: creative drop, real item ids out, server's held slot in
- ELF de prueba USB `wt-ps2-usb` rama `HEAD`, 16 ficheros SIN COMMIT
    87374100 03-12 15:04 ps2: enable Modrinth texture pack downloader and skin HTTPS TLS cleanup
    a76749ad 03-12 14:59 net: share ConsoleHttp across Xbox/PS2 and enable PS2 DNS + HTTPS
    f826ca6e 03-12 13:58 Add shared Mbed TLS 3.6.2 ConsoleTls layer for Xbox and PS2
- Repo principal `OptiCraftHeritageEdition` rama `xbox-unificada`
    5802c267 30-09 11:33 PS2: console crafting menu, and fixes so the branch builds for PS2
    65bd2a8f 29-09 14:50 Xbox docs: feature list, crash log for worker threads, network time limits
    ecb3bfe4 29-09 14:37 Xbox docs: split screen, assets.pak, normal/experimental builds, OptiJuegos merge

## Último traspaso: 219-TRASPASO-17-12.md (17-12 17:25)
# 219 — Traspaso 17-12 tarde (fin de chat)

## Estado de las ramas (todo con push a `xbox`, todo SUBIDO a la Xbox 17:20, md5/tamaño OK)
- 1.6.4 `port164` (wt-164) = baa1da0d (incluye Wurst del otro chat, buzon 218, y 217).
- 1.5.2 `xbox-igualada-0612` (wt-xbox-igualada) = 6e861b67.
- 1.2.5 `opti30-erluza` (wt-opti30) = a14b4b92.

## Hecho hoy (informes en buzon)
- 212/214 caballos en TODOS los traductores (1.7-26.3). 213 auditoría tanda 2 + tope Xbox objetivo 16/camino 32 (ad64cb1c).
- 215 cielo negro en servidores superplanos (WorldClient re-registra el provider) en las 3.
- 216 la 1.6.4 entra a servidores 1.2.5 (proto 29) y 1.5.2 (61): OK en xemu, sin cambios.
- 217 soltar objetos/creativo (uso tras liberar, SetSlot ventana 0, traductores ranura -1, ids reales) en las 3 + espada en creativo no rompe (solo 1.6.4).
- Consola real: round/lround/llround de la UCRT usan SSE2 -> versiones x87 en src/xbox/runtime/XboxP3Math.c (cuelgue al entrar a 1.20.1).
- fps: sonda GPU apagada (daba tirón cada 10 s) + vsync D3DPRESENT_INTERVAL_ONE_OR_IMMEDIATE (lluvia se clavaba en 30.0). Usuario: lluvia/inventario PERFECTO.
- Usuario confirmó 1.6.4: generación (f6), HUD (f7), comandos/chat (f8), red 78 (f9).

## Pendiente (orden sugerido)
1. Que el usuario pruebe: modo Wurst en su servidor 3DS (tarjeta 164-admin-wurst; luego portar a 1.5.2/1.2.5), 1.20.1 soltar+caballos, superplano, 1.6.4 en servidores 1.2.5/1.5.2.
2. Chunks que no cargan tras teletransportarse (tarjeta todas-chunks-cola) — ¿cola de mallas o el servidor no los manda?
3. Auditoría 1.6.4 tanda 3: barca/vagoneta; lava y redstone (medir antes en consola); estadística de daño; cabeza de pistón en creativo.
4. Traductores: claves de chat sin traducir (commands.summon.success); sin probar 1.9.x/1.12/1.12.1; PreFlattening ignora "Set Held Item"; arenisca cincelada blanca en la tabla del pak; herramientas dañadas desde creativo sin NBT a 1.13+.
5. Nubes negras en mundo normal en servidor: no reproducidas; si vuelve, foto + posición.
6. PS2: ver final de PLATAFORMAS-QUE-HACER.md (lluvia/vsync, 217, PreFlattening, cherry-picks).

## Servidores del usuario abiertos (NO apagar sin preguntar)
- 1.6.4 `servidor-1.6.4-prueba` :25574 (RCON 25584 pw opticraft), enable-command-block=true; zona de bloques de comandos en -122,66,545 (región r.-1.1 creada a mano).
- 1.20.1 `servidor-1.20.1` :25569 (RCON 25577) en creativo; caballos junto al spawn 216,101,-462.
- El PC va justo de RAM: Claude Code ya mató una vez servidores y escuchador. Escuchador UDP: `python -I escuchar_log.py 9999` en OptiCraftHeritageEdition/xbox-spike.

## Trucos aprendidos hoy
