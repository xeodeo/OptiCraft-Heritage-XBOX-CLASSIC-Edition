# ARRANQUE OptiCraft (generado 28-12-2026 10:30 por scripts-claude/contexto_arranque.py)

Contexto vivo para retomar sin preguntar. Primero AHORA; luego carga la skill `opticraft` si vas a tocar código. Al cambiar de tarea o antes de cerrar, ACTUALIZA buzon-xbox/AHORA.md (3-8 líneas).

## AHORA (a mano, 28-12 10:28)
- 28-12 10:25 net-1710 paso 7 (9e19faef) REVISADO y aceptado; hace el 8 (activar el nativo) SOLO en port1710-net, para y avisa. mem-1710: lleva 701e1a66 (cierre doble del contenedor) a port164-mem, igualada-mem y opti30-mem, y aclara el End de la 1.5.2 (8/25 y 1/25 distintos; normal y Nether 0). 1.6.4 1b69a425 sigue esperando a la Xbox (la cola acaba ~11:30; relanzar subir-cola.sh subir164.sh).
- 27-12 15:28 OJO netlog.txt: lineas 809830-813706 (BUILD 1.5.2 27-12, 3d6d2c7c) son de xemu de mem-1710, NO de la consola. Corregido con XBOX_NETLOG_PORT=9998 en igualada-mem 657bef33 y opti30-mem 4442053f; no se borra nada. 1.6.4 1b69a425 en el lanzador y GitHub desde 09:53, cola-164gen.sh espera a la Xbox hasta ~18:00 (relanzar subir-cola.sh subir164.sh si se acaba). mem-1710: 66b4589a (tile entities 1.7.10) sin revisar.
- 27-12 09:49 net-1710 pasos 4, 5 y 6 (hasta 14c1ef87) REVISADOS y aceptados; sigue el 7, para antes del 8 (activarlo). Opcion a 0: el online de la consola no cambia. Pendiente mio: juntar port1710-net en port1710 y pasar 14c1ef87 (chat con numeros) a las demas. Servidores del usuario 25565 y 25569 parados desde no se sabe cuando; NO tocarlos sin preguntar.
- 27-12 09:48 1.6.4 generacion rapida REVISADA (XBE limpio 8035dac1, semilla 12345: 0 distintos) y juntada en port164 1b69a425; cola-164gen.sh compila exp+normal, copia al lanzador, push y espera a la Xbox para subir. mem-1710 sigue con cofres.
- 27-12 00:24 USUARIO: el cofre doble debe quedar bien. mem-1710 punto 2 ampliado (adjacentChest + tile entity del mapa, prueba con objetos en las dos mitades). Fortaleza del Nether (246): falta que el usuario la vea en la 1.6.4 nueva.
- 27-12 00:19 mem-1710: IntCache+World compila exp en igualada-mem f8a77f60 y opti30-mem 2ce624fe (push), SIN huellas ni xemu. Encargo: 1) 1.6.4 XBE limpio 8035dac1 + semilla 12345 + exp/normal, 2) tile entities, 3) gentest y huellas 1.5.2/1.2.5 + normal, 4) memoria en viajes largos.
- 27-12 00:08 mem-1710 generacion 1.6.4 (250): diff entero y huellas REVISADOS por mi (960 normal + 108 Nether, 0 distintos; End solo pinchos). NO juntado: los XBE probados decian 89497a29+ (arbol sin commit, 23:00) y no 8035dac1; falta 1 semilla con el XBE limpio y compilar exp+normal. Zip de prueba 1.7.10 bb4bca65 en el Escritorio para un tester.
- 27-12 RAMAS: borradas 77 de GitHub ya incluidas en las 4 buenas (253-RAMAS-BORRADAS-27-12.md, copia en refs/archivo). respaldo-datos NO se toca (usuario). README de main y RESTAURAR.md al dia.
- 27-12 Respaldo privado: respaldo-privado.sh + subir-respaldo-privado.sh en marcha hacia Desktop/RESPALDO-OPTICRAFT; espera a que el usuario cree el repo PRIVADO xeodeo/OptiCraft-respaldo-privado. Al publico no se sube.
- 27-12 00:14 Script publico scripts/build_base_data.py (base 1.2.5 desde jar+launcher) + resources/base_extras (solo arte nuestro) en las 4 ramas, push hecho (49fb1ef1, 8ce25023, c42b2f70, 76a0958c). Cadena de datos 1.2.5->1.7.10 comparada: igual a la nuestra menos LCE/ctm/sound1165. No probado en consola.
- 27-12 00:14 USUARIO va a FORMATEAR: scripts-claude/respaldo-privado.sh hace los 7z con clave (paks, datos, iconos, XDK, PS2, codigo sin subir). Ensayo en Desktop/RESPALDO-ENSAYO (clave temporal, borrar). Falta: contrasena del usuario y repo PRIVADO; repetirlo justo antes de formatear.
- 26-12 23:59 REPOS.md nuevo: lista unica de todos los repos (Wii U = LCEReborn). OptiJuegos en GitHub responde 451.
- 26-12 23:54 Guia paso a paso de las 4 versiones: docs/GAME_DATA.md en opti30-erluza, xbox-igualada-0612, port164 y port1710 (copia en 252). Solo docs: los XBE de la consola no cambian.
- 26-12 23:58 docs/GAME_DATA_1710.md en port1710 (como se sacan texturas/sonidos/idiomas de los jars), enlazado desde README; solo docs, la Xbox sigue con bb4bca65. Usuario: NO hacer la prueba de clon limpio.
- 26-12 23:35 SUBIDAS a la Xbox a las 23:33, MD5 OK: 1.7.10 bb4bca65, 1.6.4 838eeb35, 1.5.2 f3081ee6, 1.2.5 dd41e8ec (normal+exp). HTML, tabla PLATAFORMAS, skill, memoria y web (a1e6ade8) al dia. Falta que el usuario pruebe: sol, viento, barco, RAM 1.6.4, servidores.
- 26-12 23:29 Usuario: vuelve la cuota. mem-1710 (generacion 1.6.4) y net-1710 (paso 4) relanzados. Subida de las 4 versiones esperando a la Xbox (subir-cola.sh).
- 26-12 23:30 mem-1710 (23:10) y net-1710 (23:13) PARADOS por el limite de 5 h, vuelve 01:00: relanzarlos con SendMessage. Dejan SIN commit: wt-164-mem (NoiseGenerator*, ChunkProviderGenerate) y wt-1710-net (paso 4). Un script de mem-1710 sigue con el candado y xemu. 1.6.4 838eeb35, 1.5.2 f3081ee6, 1.2.5 dd41e8ec (chat) compiladas, push y en el lanzador; subir-cola.sh sube las 4 al responder la Xbox.
- 26-12 22:43 1.7.10 bb4bca65 probada en xemu (barco + servidor, 0 errores) y en el lanzador. subir-cola.sh subir164.sh subir1710.sh espera a la Xbox. cola-chat.sh relanzada (1.6.4, 1.5.2, 1.2.5).
- 26-12 22:38 net-1710 pasos 0-3 (5757ebb2) REVISADOS y aceptados; sigue 4, 5 y 6, para antes de 7 y 8. Arreglo del chat en wt-164 838eeb35, igualada f3081ee6, opti30 dd41e8ec, SIN compilar ni push: cola-chat.sh las compila tras cola-final1710 (bvvh9hflm). En 1.7.10 entra con el proximo merge de port1710-net.
- 26-12 22:25 1.7.10: 8/8 servidores OK (mezcla sin sol/barco). cola-final1710.sh prueba bb4bca65 exacta (barco + servidor 1.7.10, 251-final1710). Si OK: copiar listo-bb4bca65 al lanzador y subir1710.sh xbe. subir164 esperando a la Xbox (bpmd5lmq5).
- 26-12 22:11 1.6.4 641c3dfe (RAM) exp+normal compilada, push, en el lanzador; subir-cola.sh subir164.sh la sube al responder la Xbox. 1.7.10 bb4bca65 espera servidores 1.5.2, 1.6.4 y 1.2.5 (bbw0zg2u9).
- 26-12 22:05 mem-1710 1.6.4 (247) REVISADO y juntado en port164 641c3dfe (sin push), compila cola-164ram.sh. Su encargo nuevo: generacion rapida a 1.6.4 (informe 250), luego IntCache a 1.5.2/1.2.5. Servidores 1.7.10/26.2/1.12.2 OK; 1.6.4 y 1.2.5 se repiten (cola-repite-net.sh, choque de puerto 9998 con mem-1710). 1.7.10 bb4bca65 lista en wt-1710/bin/listo-bb4bca65, sin subir.
- 26-12 21:23 port1710 bb4bca65 (sol difuso, viento, barco, online) compilada exp+normal y push; XBE en wt-1710/bin/listo-bb4bca65. Servidores 1.7.10 y 26.2 OK; faltan 6 (bbfyb6snq). Al acabar: copiar a lanzador 1.7.10 y subir-cola.sh subir1710.sh.
- 26-12 21:18 Sol final (halo difuso, sin estrella) en port1710-shader y juntado en port1710; cola-1710red.sh compila exp+normal. Falta: OK del usuario al video sol.mp4, 7 servidores (bbfyb6snq), push de port1710, lanzador y subir1710.sh xbe.
- 26-12 21:14 Sol sin estrella visto en xemu: bien pero centro quemado; bajado a 0.22/0.15, cola-shader5.sh recompila y graba. 1.7.10 mezcla: servidor 1.7.10 OK, quedan 7.
- 26-12 20:32 cola-1710sol PARADA (llevaba la estrella): tras ver sol.mp4, commit en port1710-shader, merge en port1710 (cd77a075) y cola-1710red.sh.
- 26-12 20:38 USUARIO: CON manchas y viento nuevo OK. La estrella de 6 rayos NO: quiere difuminado como en PC. Cambiado a halo redondo desigual (unevenGlow) SIN commit en wt-1710-shader; cola-shader5.sh lo graba (sol.mp4; el anterior en sol-estrella.mp4).
- 26-12 20:33 net-1710: diseño protocolo 5 (245 §6) APROBADO, pasos 0-3 en marcha, el 4 lo reviso yo. Antes arregla el bucle de chatJsonToLegacy. port1710 cd77a075 = online + sol/viento/barco, compilando (cola-1710red.sh), sin push. Pruebas de 8 servidores en cola (bbfyb6snq). Videos en videos-shader, falta OK del usuario.
- 26-12 20:29 Barco moderno OK en xemu (249-barco1710). cola-1710sol.sh: espera el autotest de cola-mezcla-net, junta port1710-shader (20e6f349) en port1710 y compila exp+normal. Despues: 8 servidores (248-capturas) y subir.
- 26-12 20:27 Sol suave + viento lento + barco: commit en port1710-shader (push), videos abiertos al usuario (sol-con-y-sin, viento-antes-y-ahora), falta su OK. Luego: juntar port1710-shader en port1710 y compilar cuando acabe cola-mezcla-net.
- 26-12 20:23 USUARIO probó 1.7.10 d069e3e7 en consola: generar mundo impresionante (175 ms/chunk vs 318), luz/viento sin lag (59,3 fps mediana, p5 46 explorando). Quiere llevarlo a las demás versiones: tarjeta gen-rapida-otras, 1.6.4 tras mem-1710. Chunk vacío al decorar: 69,28/70,28 con 5 MB libres.
- 26-12 20:25 USUARIO: manchas de la lente SE QUEDAN (graba sin/con: sol-sin-manchas.mp4 y sol.mp4) y falta el BARCO MODERNO de la 1.6.4 en 1.7.10: cherry-pick 9faf7a6d 5fd87e95 69a57317 2a0d79ac en port1710-shader (hasta a9d5b660, sin compilar ni push). Unico otro cambio de 1.6.4 que falta: texturas animadas e43095b5. cola-barco1710.sh lo prueba (249-barco1710).
- 26-12 20:15 USUARIO sobre el sol en consola: muy exagerado al mirarlo, rayos HD pero duros, balanceo demasiado rapido (le gusta). Reescrito SIN commit en wt-1710-shader (SunGlare: brillo en curva, rayos difuminados, calma al mirarlo de frente como BSL/Complementary; viento 0,17 y 0,26 vueltas/s con rachas); cola-shader4.sh lo compila y graba en videos-shader (los *-antes.mp4 son para comparar).
- 26-12 20:09 HTML al día (302 tarjetas, tabla nueva en PLATAFORMAS) y web publicada. port1710 ab73b477 exp+normal compilada 20:06, SIN push ni subir: cola-mezcla-net.sh la prueba en 8 servidores (248-capturas). Si va bien: push, lanzador, subir1710.sh xbe.
- 26-12 20:06 mem-1710 y net-1710 PARADOS por el límite de 5 h de la cuenta (vuelve 21:10); relanzarlos a las 21:12 con SendMessage. mem-1710 dejó a medias SIN commit los ganchos de prueba en wt-164-mem (ChunkProvider, World). net-1710: nada sin commit, le toca el diseño del protocolo 5 (245). bx1710 de la mezcla con online compilando (exp ya, falta normal).
- 26-12 20:05 net-1710 (11 commits, hasta 2cfa0297) REVISADO por mí (diff entero, logs y fotos de 8 servidores) y juntado en port1710 local ab73b477 + ef0006da (cuadro blanco del agua); compilando cola-1710red.sh, SIN push ni subir. Falta: servidores 1.7.10/1.20.1/1.12.2 con la sección OCPROTO en esta mezcla. net-1710: diseño del protocolo 5 nativo en 245, esperar mi revisión. mem-1710: sección cerrada (244), sigue IntCache 1.6.4.
- 26-12 19:45 SUBIDAS a la Xbox y verificadas por MD5: 1.7.10 d069e3e7, 1.6.4 6b08e77f, 1.5.2 07188ba7, 1.2.5 93c35548 (normal+exp, 480+720). Escuchador UDP 9999 abierto (pid 19444, xbox-spike/netlog.txt). Usuario probando. Revisión de net-1710 a medias: visto todo menos PreFlatteningAdapter/Mappings.
- 26-12 19:37 1.7.10 d069e3e7 completa OK en xemu (247-mezcla) y terreno 0/1176 distintos: en el lanzador. subir-cola.sh sube 1.7.10+1.6.4+1.5.2+1.2.5 al responder la Xbox. En wt-1710-shader SIN commit: glintFade (cuadro blanco en agua a mediodia), sin compilar.
- 26-12 19:30 TERRENO 1.7.10 de la mezcla (62e92cd6+optmenu+246): ver 242-datos/merge, cmp contra n3. d069e3e7 (con seccion de red) compilada 19:23 y push; cola-mezcla.sh la arranca en xemu (247-mezcla). Si va bien, copiar al lanzador y subir.

## Chat anterior (28-12 10:26): últimos pedidos del usuario
- hola continuando con lo anterio no leas loos chat viejos buegan, necesito esto y un .rar o .zip con los que ya tengo para subirlos a github con los archivos necesarios de todo loo que se usa para compialr es que voy a fo
- el rar oo zip debe llevar loos .pak de trodsa las cetriosnes que tenemos icones eect
- no la borres prnese que no estaba el rar subido pero si quiero la 123 ootra vezs no la borres y sibe y de paso anlzia que ramas ya no se unas y borralas o algo
- no no a ninguno proivado al normal subelo dale
- solo una rama
- sube los de la 1.7.10
Última respuesta de Claude:
Los archivos de la 1.7.10 son de Mojang, así que tampoco los subo al repo público. Pero quizá no haga falta: compruebo si se pueden rehacer idénticos con lo que ya tienes en GitHub más el jar oficial.

## Encargos recientes (agy)
- 244-INFORME-1710-ram-secciones.md: informe entregado (¿revisado por Claude?)
- 245-INFORME-1710-online.md: informe entregado (¿revisado por Claude?)
- 247-INFORME-164-memoria.md: informe entregado (¿revisado por Claude?)
- 250-INFORME-164-generacion.md: informe entregado (¿revisado por Claude?)

## Tareas abiertas más recientes (146 abiertas; detalle en buzon-xbox/estado/)
- [en_marcha] 1.5.2: 1.5.2 y 1.2.5: liberar memoria de la generación sin cambiar el terreno
- [en_marcha] 1.7.10: 1.7.10: protocolo propio (5), portado del Java
- [en_marcha] todas: Caída si el servidor te echa con un cofre abierto
- [en_marcha] 1.7.10: 1.7.10: protocolo propio (como las otras versiones) y traductores
- [en_marcha] todas: Cofre doble entre dos chunks: que se vea entero y no cierre el juego
- [en_marcha] 1.6.4: 1.6.4: cierre al crear la biblioteca de una fortaleza
- [en_marcha] 1.6.4: Mundo más rápido, como en la 1.7.10, en las demás versiones
- [por_probar] 1.7.10: 1.7.10: rayos y destello del sol (Shaders)
- [en_marcha] 1.7.10: Chat mal formado cuelga la red
- [por_probar] 1.7.10: 1.7.10: barco moderno de la 1.6.4 (dos asientos, remos)
- [falta] 1.7.10: Servidores 1.8 a 1.12.1: cosas que no se muestran
- [fallo] 1.7.10: 1.7.10: decoración distinta a Java en algunos chunks (altura 0)

## Entorno ahora
- BUILD.lock: PUESTO (mem-1710: run 250 10:29)
- USB PS2: no conectada
- Escuchador log UDP 9999: abierto
- Buzón, lo último tocado: BUILD.lock (28-12 10:29), 245-pruebas (28-12 10:28), AHORA.md (28-12 10:28), 245-datos (28-12 10:26), ESTADO-OPTICRAFT.html (28-12 10:26), estado (28-12 10:26)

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
    76a0958c 27-12 00:11 Script to build the 1.2.5 base data from the official jar and launcher sounds
    00be8977 26-12 23:59 Docs: where the 1.2.5 base data comes from, and the reference projects
    4f852c4e 26-12 23:53 Docs: step by step data and build guide for 1.2.5, 1.5.2, 1.6.4 and 1.7.10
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
