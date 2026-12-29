# ARRANQUE OptiCraft (generado 29-12-2026 09:36 por scripts-claude/contexto_arranque.py)

Contexto vivo para retomar sin preguntar. Primero AHORA; luego carga la skill `opticraft` si vas a tocar código. Al cambiar de tarea o antes de cerrar, ACTUALIZA buzon-xbox/AHORA.md (3-8 líneas).

## AHORA (a mano, 29-12 08:38)
- 28-12 22:55 263 MEDIDO (263-datos c5 nada, c6 arreglos, c4 arreglos+mod; xemu, 3 chunks, lastre 16 MB, UNA pasada). RECTIFICADO: los dos fallos de turnos NO se notan a 3 chunks (c5=c6: ahi llegan todas las columnas vecinas); solo se vio la cola clavada a 6 chunks, donde el anillo de fuera nunca carga. NO frenan la release. El mod si: +27 % de cuadros girando y ~10 % quieto, caminando igual, mallas 3,5 MB en vez de 5,5-6 y quieto/girando sin entrar en 'soft'; capturas sin huecos. port1710-vis 77dac234 limpia, en GitHub y compila (solo la de xemu); sin juntar. Siguiente: compilar 1.7.10 de prueba para la consola cuando el usuario quiera.
- 28-12 21:58 USUARIO: NO hibernar (anula lo de las 21:56). Tampoco subir nada a la Xbox hasta que diga 'sube'.
- 28-12 20:35 'release nueva' REHECHA con 1.7.10 ce2c7748, 1.6.4 d756087e, 1.5.2 de04a31a, 1.2.5 51b4fa8b, paks con sonido y listas de packs. La sube el usuario TRAS probar. Falta subir las de prueba a la Xbox: subir262.sh cuando diga 'sube'.
- 28-12 21:38 Port de ArchaicFix 0.6.2 (mcp-diff/archaicfix-062) en port1710-vis 335d6150 (sin juntar, sin push): no construir ni guardar secciones tapadas. Los mobs NO (ya hay EntityOcclusionCache, lo recordo el usuario). Primer dato xemu: descarta poco (2603 de 2704 visibles). FALLO NUESTRO encontrado: en PcLegacyMeshScheduler las secciones del borde sin chunk vecino gastan los turnos de cada cuadro y las de fuera de camara no se construyen estando quieto (cola clavada en 2550). Arreglo en scripts-claude/compilar/fix263_turnos.py; pruebas 263-datos m5 (viejo), m4 (mod), m6 (mod+turnos). Pasarlo a las otras versiones si sale bien. Release sin tocar: sigue esperando 'sube'.
- 28-12 20:05 1.7.10 ce2c7748, 1.6.4 d756087e, 1.5.2 de04a31a, 1.2.5 51b4fa8b: compiladas con log, en el lanzador y GitHub, SIN subir a la Xbox (scripts-claude/compilar/subir262.sh, sube tambien los 4 assets.pak nuevos). Cambios: packs (la 1.7.10 buscaba 1.6.4; ahora lista del PC .modrinth-<v>.json, 778 packs), niebla y luz del End como la 1.2.5 (solo 1.7.10), sonidos del portal del End en las 4 (dentro del pak), visibilidad (port1710-vis) juntada en 1.7.10. Paks viejos en respaldo-paks/2026-12-28. cola-publicas.sh corriendo; despues REHACER 'release nueva' (XBE, paks, listas, montar_ultima.py). Agente lejos-1710: encargo 262.
- 28-12 19:45 1.7.10 514a4117: salir arreglado (9c9f3a12, xemu: sin arreglo se cae, con arreglo no, tambien tras un mundo; falta tras un servidor) y niebla del End mas lejos (solo 1.7.10; si gusta, a las otras 3). En lanzador y GitHub; publica rehecha y release remontada (189 entradas, 0 fallos). FALTA subirla a la Xbox: `sh subir1710.sh xbe` cuando este en su menu. OCPROTO a otras versiones: llevar SIEMPRE holdForExit.
- 28-12 19:50 FALLO visto por el usuario: la 1.7.10 (8cb2c6df, y ya antes: a40d3965) se cae al SALIR del menu. exit() llama al destructor de g_horseKinds (ProtocolTranslator340Packets), que vive en la seccion OCPROTO ya soltada. Arreglo sin commit en wt-1710: NetCodeSection::holdForExit(); prueba cola-salir1710.sh (261-salir). Solo 1.7.10 (las otras no tienen OCPROTO). NO PUBLICAR la release hasta rehacer la 1.7.10.
- 28-12 19:29 SUBIDAS a la Xbox las 4 de prueba con log (16 XBE OK): 1.7.10 8cb2c6df, 1.2.5 3808cf25, 1.5.2 c169baf4, 1.6.4 8982f593. El usuario prueba; mirar fps del End 1.7.10 en netlog (antes 26-57, dragon 31-64 ms). El lanzador nuevo NO esta en la consola.
- 28-12 18:25 RELEASE MONTADA en Desktop/release nueva: OptiCraft (publicas 1.2.5 3808cf25, 1.5.2 c169baf4, 1.6.4 8982f593, 1.7.10 8cb2c6df + lanzador 1efcb453, paks MD5 = lanzador) y para-github/subir (manifest, etiqueta 'ultima'). La sube EL USUARIO, mejor tras probar. End de mem-1710 comprobado: terreno 0 distintos, los pinchos cambian tambien entre pasadas de la misma build. Las 4 de prueba (con log) en el lanzador y GitHub; subir-cola espera a la Xbox (sin red a las 18:14). La cola anterior la paro Claude Code por poca RAM del PC.
- 28-12 17:20 Sol cortado y cunas oscuras del End REPRODUCIDOS en xemu y arreglados (260-capturas). Commits: 1.7.10 8cb2c6df, 1.6.4 8982f593, 1.5.2 c169baf4, 1.2.5 3808cf25 (dragon, cielo del End; 1.2.5 +5 arreglos de la 1.5.2). cola-260 + cola-final260.sh: compilan con log, copian al lanzador, push, suben a la Xbox (si estan las 4) y rehacen las 4 publicas. Pendiente en 1.2.5: columnas aparcadas en servidores. Sin explicar: mancha oscura de la foto del sol.
- 28-12 17:03 USUARIO: en la 1.7.10 el End baja de fps y tiene niebla rara, y el sol (shader) sale con borde recto. Causa del dragon: el arreglo 96297410 solo estaba en la 1.2.5. Auditoria en 260. Cambios SIN commit en wt-1710, wt-164, wt-xbox-igualada y wt-opti30 (parche 260-fix1710.patch); prueba cola-end1710.sh en xemu. Las 4 publicas ya compiladas hay que REHACERLAS con esto.
- 28-12 16:49 Publicas de las 4 compiladas (FIN 16:49). Usuario vio 'menu songs=0' en el log: es antes de escanear (luego music=12). Portado el salto de falorito.ogg (Opus) a 1.6.4 b418c444, 1.5.2 f742de05, 1.2.5 23406328; cola-publicas3.sh recompila esas 3. Sin push todavia. Menu de la 1.7.10: sin canciones propias (menu=0), solo suena la del arranque.
- 28-12 16:47 SUBIDAS a la Xbox a las 16:42 (12 XBE + 4 de la 1.2.5, OK, con log): 1.2.5 cb17cacc, 1.7.10 1c10137f, 1.6.4 0183c226, 1.5.2 0829da7e; no llevan cofres ni red nativa. Publicas compiladas: 1.7.10 de6db9ed, 1.6.4 90c312ca, 1.5.2 d5941f1e; falta 1.2.5. HTML: tarjetas pasadas a por_probar y 13 con estado mal escrito corregidas (solo valen probado, por_probar, en_marcha, falta, fallo, aparcado).
- 28-12 16:28 RAMAS (pedido del usuario): borradas 56 del PC y 6 de GitHub, todas contenidas en otra; lista y hashes en 259b-RAMAS-BORRADAS-28-12.md, copia en refs/archivo. Al hacer push de las 4 buenas, borrar tambien de GitHub igualada-mem, opti30-mem, port164-mem, port1710-mem y port1710-net. Carpetas wt-*: ninguna borrada (wt-152-codex tiene los datos de la 1.5.2: NO borrar). Compilando publica 1.7.10 desde 16:25.
- 28-12 16:23 RELEASE: cofres (diff revisado) y red nativa juntados EN LOCAL: 1.7.10 de6db9ed, 1.6.4 90c312ca, 1.5.2 d5941f1e, 1.2.5 24a72ae8 (sin push hasta que compilen). cola-publicas.sh compila las 4 sin log en Desktop/release nueva/publicas-sin-log. receta-pak ACABADO: lanzador limpio (MD5 de5e517d) en publicas-sin-log/lanzador. Falta: End de mem-1710; poner XBE y lanzador en release nueva/OptiCraft, MD5 de los pak, montar_ultima.py, LEEME, avisar al usuario.
- 28-12 16:22 USUARIO: NO separar el candado en dos; sigue uno para compilar y xemu. render-oldgen (portal) en pausa hasta la release; receta-pak cierra tras la ronda 'grande'. Ramas mem compiladas exp+normal sin errores y en GitHub (ccd121ed, 89e558fd, 7e53d1cf, af9285e1); merge de mem y net probado sin conflictos. Falta la comprobacion del End de mem-1710 y luego juntar + 4 publicas. Brazo r3 corrio con capturas (256-capturas/r3), sin revisar.
- 28-12 15:53 render-oldgen idea 1 (port1710-vis b3f74153) REVISADA y aceptada (diff + vis1-5, 0 diferencias); juntar y portar DESPUES de la release. Nuevo encargo suyo: portal que congela 12-24 s (Teleporter.cpp:89 genera hasta 289 chunks para buscar), rama port1710-portal, informe 259; no frena la release.
- 28-12 15:45 OJO netlog.txt desde la linea 827111 (BUILD 1.2.5 28-12 15:23 ddf2586a+) es xemu de render-1710, NO la consola (copia en 256-capturas/netlog-r2-recuperado.txt). Cofres: 1.2.5 normal done OK; queda 1.6.4 normal. cola250-final: 1.6.4 y 1.7.10 mem compiladas, sigue con 1.5.2 y 1.2.5. Subida de las 4 a la Xbox sigue esperando al menu.
- 28-12 15:17 Enderman 80 compilado en las 4 (con log), en el lanzador (4 de 4 XBE) y GitHub: 1.2.5 cb17cacc, 1.5.2 0829da7e, 1.6.4 0183c226, 1.7.10 1c10137f (titulo corregido). Subida en cola: 1.2.5 y luego 1.7.10, 1.6.4, 1.5.2, en cuanto la Xbox este en su menu. Candado: mem-1710 (cofre 1.2.5 normal).
- 28-12 15:12 Corte de cupo 14:56-15:10; relanzados render-oldgen (vuelta del Nether + limpiar), render-1710 (brazo, max. 2 rondas) y mem-1710. Cofres: registros leidos, done OK con el commit actual en 1.7.10 exp/normal, 1.5.2 exp/normal, 1.6.4 exp, 1.2.5 exp; faltan 1.2.5 normal y repetir 1.6.4 normal con ccd121ed. Lanzador: 1efcb453 (cluster real del disco).
- 28-12 14:55 receta-pak: lanzador fcd5adc0 (wifi-instalar, en GitHub) REVISADO (diff, 256-pruebas todo/disco/grande) y aceptado; falta el margen por cluster grande de F:. Primera vez hay que copiar el lanzador a mano. Enderman 80: 1.2.5 cb17cacc, 1.5.2 0829da7e y 1.6.4 0183c226 en el lanzador; falta la 1.7.10 (ahora con el titulo corregido). Informe 258 Sodium/Nvidium.
- 28-12 13:42 USUARIO: YA NO hibernar al acabar los agentes. Anula la orden de las 13:31.
- 28-12 13:41 net-1710 ACABADO y REVISADO: paso 8 aceptado (port1710-net 1effc979, en GitHub; 31/31 hasta e82cdd73). SIN juntar en port1710: hacerlo con los cofres y configurar con -DOPTICRAFT_NATIVE17=ON (CMake guarda la opcion). No probado: consola, cuenta real, servidor 1.7.2, Bedrock. Pendiente: 1.2.5 en automatico (fallo anterior). Faltan por acabar: mem-1710, receta-pak, render-oldgen, render-1710 y cola-enderman.
- 28-12 13:31 ANULADO (ver arriba). USUARIO: cuando acaben los agentes (mem-1710, net-1710, receta-pak, render-oldgen, render-1710) y la cola-enderman, HIBERNAR el PC (shutdown /h). Antes: todo con commit y push, HTML, AHORA y contexto al dia, sin xemu ni compilaciones. Vale solo para esta vez.
- 28-12 12:54 End: log de la consola con 40 enderman exactos (tope PLATFORM_MAX_LIVE_MOBS). Subido a 80 solo en el End (1.2.5 cb17cacc, 1.5.2 0829da7e, 1.6.4 0183c226, 1.7.10 e696b2c4); cola-enderman.sh relanzada con las 4, NO sube a la consola. Brazo del selector: intermitente, el usuario lo repitio y salio bien.
- 28-12 12:47 1.2.5: usuario confirma todo bien menos brazo estirado en el selector de skins (render-1710 lo reproduce, wt-125-brazo, informe 256; causa sin confirmar). 1.2.5 ddf2586a (enderman) en el lanzador; subir-cola.sh subir125.sh la sube cuando la Xbox este en el menu.
- 28-12 12:41 USUARIO probo la 1.2.5 (dd41e8ec, log lo confirma): todo bien salvo enderman en la superficie del End. Causa: guard de 3006b777 (EntityMob::isValidLightLevel) sin mirar hasNoSky. Commit en las 4 ramas buenas; cola-enderman.sh compila (con log), copia al lanzador y push; NO sube a la consola. cola-publicas.sh PARADA (ensayo de 1.7.10 y 1.6.4 hecho): se compila todo al juntar cofres. Shader: solo 1.7.10, falta portarlo.
- 28-12 12:23 SUBIDA a la Xbox la 1.6.4 1b69a425 (exp y normal, MD5 OK). Las otras comprobadas por MD5: 1.7.10 bb4bca65, 1.5.2 f3081ee6, 1.2.5 dd41e8ec = lanzador. Todas con log al 9999. El usuario va a probar las 4.
- 28-12 12:20 Sesion caducada a las 12:16 (ya renovada): net-1710 relanzado en el paso 8. mem-1710 parado y relanzado: candado del cofre a std::mutex en las 4 ramas mem y pruebas de cofre ANTES que el End.
- 28-12 12:19 receta-pak PARADO y relanzado (seguia con sinarte, cancelado): ahora solo lanzador desde GitHub en wifi-instalar. 1.7.10 publica sin log compilada (49fb1ef1, sin IP) en release nueva/publicas-sin-log; faltan 1.6.4, 1.5.2, 1.2.5.
- 28-12 11:43 Cofre doble (adc3e60b en 164-mem y sus iguales) REVISADO y DEVUELTO: LiveChestsGuard con yield puede colgar la exp por inversion de prioridad (XboxCrtShim.cpp:212); mem-1710 lo pasa a std::mutex y repite. No juntar antes.
- 28-12 11:36 USUARIO CANCELA armar los .pak desde Mojang y el juego sin arte de consola (port1710-sinarte NO se junta). El lanzador baja cada version completa, con su .pak, SOLO de las releases de GitHub; las releases las sube EL USUARIO a mano. receta-pak hace eso en wifi-instalar.
- 28-12 11:32 OldGenCraft (255) REVISADO: 12x12 de lado, solo maximo opcional (6x6 por defecto en Xbox), solo xemu; no se migra su render. render-oldgen hace la idea 1 (no recalcular secciones visibles cada cuadro, 2,8 ms en consola) en port1710-vis. USUARIO: el splash 'weed' SE QUEDA. Skins/portadas/panoramas de consola: Claude no los sube a la publica.
- 28-12 10:59 receta-pak paso 1 REVISADO y aceptado (rehice 1.7.10 y newfeatures: 0 distintos); hace 1b (juego sin arte de consola, rama port1710-sinarte) y 2 (armador en el lanzador, wifi-instalar). cola-publicas.sh compila las 4 sin log en Desktop/release nueva/publicas-sin-log: son de ensayo, recompilar tras juntar cofres y expulsion. Usuario decide el splash 'I love weed smoke everyday'.
- 28-12 Copia local Desktop/release nueva (lanzador + 4 versiones de PRUEBA con sus .pak completos, 189 archivos, MD5 igual). Cuando esten las publicas sin log, se cambian ahi los .xbe.
- 28-12 USUARIO quiere release de las 4 versiones sin logs y que el lanzador avise y baje versiones nuevas (1.8.9). Plan 254: los .pak se arman en la Xbox desde los servidores de Mojang con una receta; en GitHub solo lo nuestro. Analisis hecho; empieza el paso 1 (agente receta-pak). NO publicar nada sin su OK.
- 28-12 10:35 HTML (312 tarjetas), PLATAFORMAS y skill al dia; contexto subido. RAM en cola de mem-1710: OCPROTO a 1.6.4/1.5.2/1.2.5, chunk vacio de la 1.7.10 (nextInt 0) y estudio PS2. Web publica sin tocar desde el 26-12.
- 28-12 10:25 net-1710 paso 7 (9e19faef) REVISADO y aceptado; hace el 8 (activar el nativo) SOLO en port1710-net, para y avisa. mem-1710: lleva 701e1a66 (cierre doble del contenedor) a port164-mem, igualada-mem y opti30-mem, y aclara el End de la 1.5.2 (8/25 y 1/25 distintos; normal y Nether 0). 1.6.4 1b69a425 sigue esperando a la Xbox (la cola acaba ~11:30; relanzar subir-cola.sh subir164.sh).
- 27-12 15:28 OJO netlog.txt: lineas 809830-813706 (BUILD 1.5.2 27-12, 3d6d2c7c) son de xemu de mem-1710, NO de la consola. Corregido con XBOX_NETLOG_PORT=9998 en igualada-mem 657bef33 y opti30-mem 4442053f; no se borra nada. 1.6.4 1b69a425 en el lanzador y GitHub desde 09:53, cola-164gen.sh espera a la Xbox hasta ~18:00 (relanzar subir-cola.sh subir164.sh si se acaba). mem-1710: 66b4589a (tile entities 1.7.10) sin revisar.

## Chat anterior (29-12 09:27): últimos pedidos del usuario
- hola continuando con lo anterio no leas loos chat viejos buegan, necesito esto y un .rar o .zip con los que ya tengo para subirlos a github con los archivos necesarios de todo loo que se usa para compialr es que voy a fo
- el rar oo zip debe llevar loos .pak de trodsa las cetriosnes que tenemos icones eect
- no la borres prnese que no estaba el rar subido pero si quiero la 123 ootra vezs no la borres y sibe y de paso anlzia que ramas ya no se unas y borralas o algo
- no no a ninguno proivado al normal subelo dale
- solo una rama
- sube los de la 1.7.10
Última respuesta de Claude:
Los archivos de la 1.7.10 son de Mojang, así que tampoco los subo al repo público. Pero quizá no haga falta: compruebo si se pueden rehacer idénticos con lo que ya tienes en GitHub más el jar oficial.

## Encargos recientes (agy)
- 258-INFORME-sodium-nvidium.md: informe entregado (¿revisado por Claude?)
- 259-INFORME-portal-congela.md: informe entregado (¿revisado por Claude?)
- 262-ENCARGO-terreno-lejano.md: informe entregado (¿revisado por Claude?)
- 263-ENCARGO-terreno-lejano-2.md: SIN INFORME (agy trabajando o parado)

## Tareas abiertas más recientes (159 abiertas; detalle en buzon-xbox/estado/)
- [en_marcha] 1.7.10: Ver más lejos: 2 chunks completos y hasta 4 simplificados
- [en_marcha] 1.7.10: No construir lo tapado (ArchaicFix)
- [por_probar] 1.7.10: Niebla del End como la 1.2.5
- [por_probar] 1.7.10: Texture packs: buscaba los de otra versión y tardaba mucho
- [por_probar] ambas: Portal del End: sonido al poner los ojos y al abrirse
- [por_probar] 1.7.10: 1.7.10: se cerraba con error al salir del juego
- [por_probar] 1.7.10: 1.7.10: brillo del sol del shader sin borde recto
- [por_probar] ambas: End: el dragón sin tirones y el cielo sin cuñas oscuras
- [por_probar] 1.2.5: 1.2.5: cinco arreglos que ya tenían las otras
- [falta] 1.2.5: 1.2.5: menos memoria en servidores
- [por_probar] todas: Música: una de cada 13 canciones era silencio
- [por_probar] 1.5.2: Server 1.12.2: abrir tolvas, mesa de encantar, soporte de pociones, faro y yunque (1.5.2)

## Entorno ahora
- BUILD.lock: PUESTO (﻿RE4 nativo en xemu - 12/29/2026 09:34:32)
- USB PS2: no conectada
- Escuchador log UDP 9999: abierto
- Buzón, lo último tocado: BUILD.lock (29-12 09:34), 263-datos (29-12 09:32), REPOS.md (29-12 08:40), ESTADO-OPTICRAFT.html (29-12 08:38), AHORA.md (29-12 08:38), estado (28-12 22:49)

## Ramas y árboles
- PS2 1.5.2 (port152-ps2) `wt-152-ps2` rama `port152-erluza-0612`, 2 ficheros SIN COMMIT
    bbda749e 25-12 11:02 fps with rain/snow and inventories (Xbox 8075d652) + PS2 guards
    cae64202 25-12 11:00 Christmas chests from 24 to 26 December, like Java
    5a733613 25-12 11:00 PS2: skip wrapped renderers in markRenderersInRange (part of Xbox 93c34173)
- Xbox 1.5.2 (port152-int) `wt-build-152` rama `port152-int`, 61 ficheros SIN COMMIT
    3f9e043d 04-12 11:57 Arrows: renderDistanceWeight 10 like Java (they vanished past ~32 blocks)
    3e7fcd6c 04-12 10:31 Server list: store the latency of the old 0xFE ping (signal bars for 1.2.5-1.5.2 servers)
    eccd52fd 03-12 11:51 Create world: don't reopen the name keyboard when coming back from Game Options
- Xbox 1.2.5 (opti30-erluza) `wt-opti30` rama `opti30-erluza`
    51b4fa8b 28-12 19:58 Pack list: use this branch's own pack folder constant
    2d8a48e3 28-12 19:53 End portal sounds and pack list from a PC file (same as port1710 ce2c7748)
    3808cf25 28-12 17:11 Xbox: End sky cube inside the far plane
- ELF de prueba USB `wt-ps2-usb` rama `HEAD`, 16 ficheros SIN COMMIT
    87374100 03-12 15:04 ps2: enable Modrinth texture pack downloader and skin HTTPS TLS cleanup
    a76749ad 03-12 14:59 net: share ConsoleHttp across Xbox/PS2 and enable PS2 DNS + HTTPS
    f826ca6e 03-12 13:58 Add shared Mbed TLS 3.6.2 ConsoleTls layer for Xbox and PS2
- Repo principal `OptiCraftHeritageEdition` rama `xbox-unificada`
    5802c267 30-09 11:33 PS2: console crafting menu, and fixes so the branch builds for PS2
    65bd2a8f 29-09 14:50 Xbox docs: feature list, crash log for worker threads, network time limits
    ecb3bfe4 29-09 14:37 Xbox docs: split screen, assets.pak, normal/experimental builds, OptiJuegos merge

## Último traspaso: 237-TRASPASO-25-12-noche.md (25-12 20:12)
# 237 — Traspaso 25-12 noche (todo parado por el usuario a las 20:12)

## Estado de cada cosa
- **1.7.10 COMPLETA juntada:** `wt-1710`, rama `port1710`, merge 87f9a7d9 (port1710-juego dentro), push hecho.
  - Generación terminada e igual al jar (17 zonas, 0 desfases): informe 227 + "TRASPASO 25-12 noche".
  - Juego completo (pesca, Super Secret Settings, logros 1.7.10, comandos, chat JSON, maceta, harina de hueso, IA mobs, OptiFine CTM cristal, F3, estadísticas): informe 232 + traspaso. IA de mobs SIN ver en juego.
  - Datos: `wt-1710/build/port1710-data` ya con los iconos nuevos (add_game_assets_1710.py hecho). Pak con sonidos PCM: `wt-1710/build/port1710-assets-pcm.pak` (159 827 776 B, hecho 20:09).
  - **Compilación del merge PARADA a medias (20:12)**: falta `bx1710.ps1` (exp+normal), copiar los 4 XBE + el pak a `ClassicXboxLoader\...\OptiCraft\1.7.10\` y version.txt (ver script en scratchpad full1710.sh o este paso a paso). La carpeta del lanzador 1.7.10 tiene hoy la PREVIEW de las 16:01.
  - Subir con `scripts-claude/compilar/subir1710.sh` (carpeta entera la 1.ª vez). La Xbox estuvo apagada toda la tarde.
- **1.6.4 / 1.5.2 CTM al primer mundo:** d807b906 / ab82096f, compilado, en el lanzador, push. **Falta subir** (`subir164.sh xbe`, `subir152.sh`). Tarjeta ctm-primer-mundo.
- **Push buffer:** descartado, port164 f71a67d1/d07f7d1d/6f5cbcf7 (informe 234). Sin probar en consola nada.
- **Revisión exp/normal:** sin fallos (informe 236).
- **Nether/autoguardado/HUD:** rama `port164-opt` = e6a16c65 (HUD 1f44a76d + autosave e6a16c65, verificados en xemu, SIN integrar en port164). Hilo del Nether en `port164-opt-nether-wip` (b65fffd6, 96a4e7aa). Informe 235.

## PRIORIDAD mañana
1. **Posible fallo real de la exp:** bloques del mundo normal dentro del Nether (capturas del usuario 17:00/17:16) con el hilo nuevo APAGADO → planificador async del mundo normal con ~10 chunks en vuelo al cambiar de dimensión. Reproducir con port164 sin tocar + portal real; arreglar etiquetando resultados con el mundo. Mirar 1.5.2/1.2.5. (235 traspaso, 223)
2. Terminar compilación 1.7.10 completa y subir todo a la Xbox (1.7.10, CTM 1.6.4/1.5.2).
3. Portar a 1.6.4/1.5.2/1.2.5 (223): caña sobre arena (BlockReed), giro de ganchos/BlockDirectional en StructureComponent, gancho que se empareja en onBlockAdded; orden de evaluación nextInt (cofre bonus, Nether, murciélago).
4. Pak 1.6.4 regenerar (oak.png del barco + 59 sonidos sin PCM).
5. Integrar HUD + autoguardado de port164-opt en port164 tras probar; decidir el hilo del Nether (decoración de bordes cambia 41 %).

## Agentes
Todos cerrados. Ninguno con BUILD.lock ni xemu. Servidores 1.20.1 :25569 y 1.2.5 :25565 siguen abiertos (no tocar sin preguntar).

## erluza (revisado 25-12 20:20): 17 commits nuevos en erluza/main (5692302d..5653d1a1, 10-12 a 25-12), 246 ficheros
- 10-12 PS2: F3 extendido estilo PC (combo oculto F3+1 / SELECT+TRIÁNGULO para modo), Target FPS exacto en PAL (acumulador, parada 35), pantalla Tuning ordenada.
- 21-12: quita el New Main Menu y vuelve el menú Legacy clásico; New Features APAGADO por defecto; logo PS2 Edition y panorama SD-OptiCraft (opción Original Logo); avisos de faltan assets / memory card estilo Legacy; muñeco (paper doll) Legacy en PS2; HUD estilo Wii, gamma como Wii (pow 1/1.7); PS2 creativo: Triángulo inventario, Cuadrado menú creativo; arreglos de VRAM.
- 22-12: iconos de modo en la lista de mundos, orden por última partida, importar mundos; arreglos de respawn/cama y transición de portal; equipar armadura con clic derecho; repetición al mantener en el crafteo PS2.
- 25-12: modo de salida de vídeo configurable; quita el 2.º jugador en PS2; paper doll apagado por defecto; guardado en memory card/Anvil más robusto; traductores de protocolo y política de servidor por defecto; colisión al agacharse en bordes; tests.
- Interesante traer (memoria aporte-erluza-152: traer lo suyo antes de mandar lo nuestro): respawn/cama + portal, armadura con clic derecho, colisión al agacharse, guardado Anvil, lista de mundos. Revisar choques con lo nuestro (menú, New Features, crafteo PS2).
