# ARRANQUE OptiCraft (generado 26-12-2026 22:36 por scripts-claude/contexto_arranque.py)

Contexto vivo para retomar sin preguntar. Primero AHORA; luego carga la skill `opticraft` si vas a tocar código. Al cambiar de tarea o antes de cerrar, ACTUALIZA buzon-xbox/AHORA.md (3-8 líneas).

## AHORA (a mano, 26-12 22:34)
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
- 26-12 19:23 mem-1710: nuevo encargo, IntCache de 238dbed4 a 1.6.4 (wt-164-mem / port164-mem, informe 247), huellas de terreno obligatorias.
- 26-12 19:20 mem-1710 juntado en port1710 local (sin push hasta compilar; cola-1710red.sh). XBE de 4fbec955 (shader, sin sección) guardados en wt-1710/bin/listo-4fbec955: subir esos si terreno-merge2 (B00 A04 B05) da 0 distintos. A00 = 0.
- 26-12 18:33 1.2.5 compilada, commit y push, en el lanzador. subir-cola.sh sube 1.6.4+1.5.2+1.2.5 al responder la Xbox. net-1710 tiene el candado (xemu 1.7.10/1.6.4).
- 26-12 18:32 1.5.2 07188ba7 (push) en el lanzador; subir-cola.sh sube 1.6.4+1.5.2 cuando la Xbox responda (8 h). 1.7.10 4fbec955 (push) compilada 17:45, SIN copiar al lanzador hasta que terreno-merge acabe (A00: 0 de 294 distintos; faltan B00 A04 B05). mem-1710 a40d3965 (+388 KB) revisado, NO juntado: espera prueba con servidor real.
- 26-12 17:42 sol.mp4 con 6 rayos abierto al usuario (falta su OK). 1.6.4 6b08e77f (push) con RAM al salir en el lanzador; la Xbox está apagada/en juego (sin red), subir164.sh xbe espera 1 h. bx1710 compilando con todo el shader.
- 26-12 17:38 net-1710 llevaba desde 17:10 sin turno (miraba cada 30 s): le dije bucle de 1 s y turnos partidos; mientras, diseño del protocolo 5 en 245.
- 26-12 17:37 Usuario: el destello tenía muchos rayos -> 6 finos y suaves, commit en port1710-shader y juntado en port1710. cola-shader5.sh regraba sol.mp4; abrírselo.
- 26-12 17:35 Shader (viento+olas+reflejo+destello del sol) commit 4057f835 (push) y juntado en port1710 local a6154d7f, SIN push. Lo compila cola-246 (bx1710). terreno-merge.sh ya compiló, faltan las tandas. Subir 1.7.10 solo si terreno = 0 distintos.
- 26-12 17:36 RAM: sin fuga dentro del mundo (log consola); al salir 1.6.4 perdía 8-11 MB frente al arranque. releaseWorldOnlyTextures pasado a wt-164/igualada/opti30 SIN commit; cola-164ram.sh recompila 1.6.4; 1.5.2/1.2.5 van en cola-246. IntCache sin portar (239).
- 26-12 17:29 1.6.4 427e7687 (push) SUBIDA a la Xbox con fortaleza/rayas/ticks. Destello del sol: 1er video quemado a blanco, corregido, cola-shader5.sh lo regraba (videos-shader/sol.mp4 y sol-off.mp4). Cuando quede bien: abrirselo al usuario (lo pidio).
- 26-12 17:20 mem-1710: sección OCPROTO escrita, sin compilar; le di turno de candado (bucle de 1 s). Mide en su base, juntar lo hago yo.
- 26-12 17:19 terreno-merge.sh: compila autotest de la mezcla port1710 (optgen+optmenu) y compara 4 tandas (1.176 chunks) contra 242-datos/n3. NO subir 1.7.10 si salen bloques distintos. optmenu-1710 cerrado.
- 26-12 17:18 Usuario: balanceo OK en el video (videos-shader/shader-dia-atardecer-noche.mp4, copia en reddit-shader). Pide el destello del sol: SunGlare.cpp/.h en wt-1710-shader SIN commit, cola-shader4.sh lo compila y graba dia/atardecer/noche/sol. Luego commit, juntar en port1710 (ya tiene optgen+optmenu+246, sin push) y subir. cola-246.sh compila las 4 versiones.
- 26-12 17:20 optmenu-1710 ENTREGADO, revisado y juntado en port1710 local (con optgen + 246); lo compila cola-246.sh (bx1710). Sin push. Pausa por portar a las otras versiones (243).
- 26-12 17:15 net-1710: adaptador 1.7 (dialecto 78) commiteado en port1710-net, 10 commits SIN compilar ni revisar; probado en PC contra servidor 1.7.10 oficial :25610. Queda de respaldo; sigue diseño del protocolo 5 nativo.
- 26-12 17:05 CAMBIO DEL USUARIO: 1.7.10 habla su protocolo NATIVO 5 (como 29/61/78 en las otras), portado de src1710; NO el dialecto 78. Traductores intactos y luego adaptarlos uno por uno. net-1710 avisado: diseño en 245 antes del cambio grande.
- 26-12 17:02 246: arreglos (trozos sin dibujar por orden de cercanía, rayas claras por UV, hash de ticks) escritos SIN commit en wt-164/igualada/opti30/1710 (+152-ps2 ticks); cola-246.sh compila. Web pública actualizada (1.6.4, 1.7.10, shader). Usuario: online 1.7.10 lo más parecido posible al protocolo Java 5 y luego adaptar (avisado net-1710).
- 26-12 17:00 optgen-1710 ENTREGADO y juntado en port1710 local 62e92cd6 (sin compilar ni push). Pendiente decisión usuario: redondeo MathHelper (242). nextInt(0): probable blankChunk al decorar en el borde. Portar NextTickListEntrySpreadHash a wt-164/igualada/opti30/152-ps2.
- 26-12 16:55 net-1710 entregó fase 1 (245): 27/65 paquetes perdidos en 1.7.10. DECIDIDO: seguir traduciendo, el adaptador 4/5 pasa al dialecto 78; los demás protocolos deben salir idénticos byte a byte.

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
- 243-INFORME-1710-optmenu.md: informe entregado (¿revisado por Claude?)
- 244-INFORME-1710-ram-secciones.md: informe entregado (¿revisado por Claude?)
- 245-INFORME-1710-online.md: informe entregado (¿revisado por Claude?)
- 247-INFORME-164-memoria.md: informe entregado (¿revisado por Claude?)

## Tareas abiertas más recientes (143 abiertas; detalle en buzon-xbox/estado/)
- [en_marcha] 1.7.10: Chat mal formado cuelga la red
- [en_marcha] 1.7.10: 1.7.10: protocolo propio (5), portado del Java
- [en_marcha] 1.7.10: 1.7.10: protocolo propio (como las otras versiones) y traductores
- [en_marcha] 1.6.4: 1.6.4: cierre al crear la biblioteca de una fortaleza
- [en_marcha] 1.6.4: Mundo más rápido, como en la 1.7.10, en las demás versiones
- [falta] 1.7.10: Servidores 1.8 a 1.12.1: cosas que no se muestran
- [en_marcha] 1.7.10: 1.7.10: rayos y destello del sol (Shaders)
- [en_marcha] 1.7.10: 1.7.10: barco moderno de la 1.6.4 (dos asientos, remos)
- [fallo] 1.7.10: 1.7.10: decoración distinta a Java en algunos chunks (altura 0)
- [falta] 1.7.10: 1.7.10: agua, lava y fuego animados más ligeros (de la 1.6.4)
- [por_probar] 1.7.10: 1.7.10: paneles de cristal tintado transparentes y sin parpadeo
- [por_probar] 1.7.10: 1.7.10: lados de la hierba del color de arriba en mesa, sabana, pantano y taiga

## Entorno ahora
- BUILD.lock: PUESTO (mem-1710: isos 250 22:34)
- USB PS2: no conectada
- Escuchador log UDP 9999: abierto
- Buzón, lo último tocado: AHORA.md (26-12 22:34), ESTADO-OPTICRAFT.html (26-12 22:34), BUILD.lock (26-12 22:34), 245-INFORME-1710-online.md (26-12 22:33), 248-capturas (26-12 22:23), 245-pruebas (26-12 22:16)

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
    dd41e8ec 26-12 22:34 Chat JSON: refuse documents nested more than 64 levels
    f1040d27 26-12 22:34 Net: broken chat JSON no longer hangs the network thread
    93c35548 26-12 18:31 Xbox: mesh turns for first builds, inset terrain UVs, tick hash, free world textures in t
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
