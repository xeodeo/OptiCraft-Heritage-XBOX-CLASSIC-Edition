# Erluza y bugs PS2 — revisión corregida (01-12-2026 tarde)

La primera versión de este fichero (modelo anterior) estaba mal: comparó contra `opti30-erluza`,
llamó "solo PS2" a commits que tocan código común y prometía que el reproductor de música de erluza
arreglaba el "sin sonar". Esta es la versión revisada.

## Qué hay en erluza/main

- 59 commits que no tenemos en `port152-ps2`. El fetch es superficial: no hay ancestro común,
  cada cherry-pick entra como parche de texto.
- `61e8a3d2` (SIGSEGV caché de chunks) ya lo tenemos.

## ¿Arregla erluza nuestros bugs? No.

- **Cuelgue al saltar la animación:** ningún commit toca el camino del salto. El único cambio en
  `StartupPresentation.cpp` (`997144c6`) es dibujar los logos 4:3 centrados en panorámico.
- **Sin sonido:** `0f1c6ed5` es un reproductor (Select+L2+R2) y mete `playRandomMusicIfReady()` en
  `runTick` dentro del mundo. Nosotros ya movemos la música desde `PlayerControllerSP/MP` como el
  1.2.5 original (regla "música como el original"), así que eso duplicaría la música y además va sin guarda
  de plataforma en `Minecraft.cpp`. No cura el "sin sonar".
- **Cuelgue al entrar al mundo (bug 5):** nada de erluza toca `Display_ps2`/vsync.

## Ojo: "otra rama" no protege la Xbox

`port152-ps2` = `port152-int` + 14 commits, y la idea es que vuelvan a juntarse (PS2 parejo a Xbox).
Todo lo que toque código común en `port152-ps2` acaba llegando a la Xbox. Solo vale lo que va en
ficheros `src/ps2/*` o detrás de `#if PLATFORM_PS2`.

## Lo único aprovechable de erluza (para más adelante, sin prisa)

- `e08da1e5` parte de `Entity.cpp`: quita la barrera horizontal en bordes de chunk; ya viene con
  `#if !PLATFORM_PS2 && !PLATFORM_PSP`. La parte de `EntityRenderer.cpp` (pantalla dividida) es común:
  no meterla sin probar en Xbox.
- `e363820a` importar mundos desde USB: toca `Minecraft.cpp`/`GuiConfirmWorldImport` (común) — revisar a mano.
- Lo demás: PC, PSP, rasterizador por software, arco propio de erluza, menú 101.x, versión de build. Descartado.

`593af291`, `7b484725`, `420740fd`, `cb80b434` NO son solo PS2 (tocan `Minecraft.cpp`, `GuiMainMenu`,
`WorldClient`, `PlayerControllerSP`, `Log.cpp`...). Descartados.

## Lo hecho hoy en `wt-152-ps2`

1. `1a14682f` revert de `0e90e32a` (fix de agy que adelantó el cuelgue del salto).
2. Sin commit (diagnóstico):
   - `src/mods/ModManager.cpp`: migas `[MODS]` solo PS2 (fase de registro, ochpack, estado, y
     `onInit <mod> begin/done` por cada mod).
   - `Display_ps2.cpp` / `Ps2TerrainRenderer.cpp`: lo del bug 5 que ya estaba (vsync_wait comentado + migas).
3. ELF compilado 01-12 12:09 en `wt-152-ps2/bin/ps2/usb/MCBETA/OptiCraft.elf`. **Falta copiarlo al USB**
   (no estaba conectado).

## Prueba que hay que hacer

1. Copiar el ELF a `D:\MCBETA\`, netlog UDP escuchando en 9999.
2. Arrancar y **saltar** la animación. El último `[MODS] ...` dice dónde se queda:
   - se para en `onInit X begin` → ese mod;
   - pasa todos los mods y no sale `ModManager init ready` → otra cosa (hilo de recursos o música);
   - ni sale `registered ...` → se cuelga antes de registrar (constructores de mods).
3. Si no salta, llegar al mundo para ver lo del bug 5 (`gsKit_vsync_wait SKIPPED`).

## Sospecha del salto (sin confirmar)

Saltando, el hilo de música abre su .adp (dos ficheros en estéreo, seek + primer llenado) a la vez que
arranca `ThreadDownloadResources` y `ModManager` lee configs del USB. Sin saltar, la música ya lleva
segundos en marcha. Si el log apunta a una lectura de fichero, probar a arrancar la música del salto
después de `ModManager init`.

## Hallazgo 01-12 tarde: el cuelgue empieza con el hilo de música

netlog de hoy (`xbox-spike/netlog.txt` de la raíz, escuchador PID 24020): en las 2 partidas SIN saltar
el log se corta justo tras `audio stream started ... calm1/calm3.adp`. Saltando llega a `RenderGlobal ready`.
- El hilo de música va a prioridad 32 (por encima de lwIP 88, red 92 y main 96).
- Erluza NUNCA usa música .adp: su `addMusic`/`playMusicFileNow` solo aceptan `.pcm`. El streaming
  .adp (decodificado en la EE) solo se activó con nuestra conversión (15491ce4). "Antes iba bien" =
  antes la música no arrancaba.
- Los .adp de música son mono 22050 Hz y decodifican bien en PC (`adp_check.py` en el scratchpad).
  En .pcm estéreo ocuparían 385 MB.

Prueba A/B en marcha: `D:\MCBETA\options.txt` con `music:0.0` (copia en `options.txt.bak-01-12`).
Si sin música arranca, salta y entra al mundo → culpable confirmado: el streaming de música.
Arreglo entonces: música en .pcm como erluza, o bajar la prioridad/ritmo del hilo .adp.

## Resultado A/B (12:40) y corrección

Con `music:0.0` cuelga igual, saltando y sin saltar; el log se corta tras `startup presentation done`.
- El revert de agy fue un error: su arreglo (liberar la textura del logo sin DMA pendiente) es lo que
  dejaba llegar al menú sin saltar. Restaurado en `9507cb3f` (Reapply).
- Sin música y sin hilos de carga en PS2 (precarga no-op, escaneo de recursos síncrono), el salto no es carrera de hilos.
- El log UDP sale línea a línea; un cuelgue en seco se come las últimas. Nuevo `ps2NetLogSettle()`
  (15 ms tras cada línea de arranque, solo PS2) en `PLATFORM_BOOT_LOG` y `[MODS]`.
- ELF 12:45 en el USB (sin commit: migas + bug 5). Música sigue a 0 en el USB para quitar variables.

## Sospecha principal (12:57): el log por red (PS2_NETLOG_HOST, añadido 30-11)

- Con memory card también cuelga; ahora tras `GameSettings ready` y antes de `TexturePackList begin`,
  donde no hay código: el cuelgue es por TIEMPO, no por sitio.
- PCSX2: dev9/smap no cargan → sin red → arranca y llega al menú (captura del usuario).
- Consola real: red viva, un sendto síncrono por línea → cuelga en sitio distinto cada vez.
- "Antes iba bien" = antes del 30-11, sin netlog.
- ELF 12:57 SIN netlog (`-DPS2_NETLOG_HOST= -DMC_LOG_LEVEL=1`), log solo en `D:\MCBETA\debug.log`.
  Música vuelta a 1.0. Ojo: la caché de cmake quedó sin netlog; para volver a activarlo,
  `-DPS2_NETLOG_HOST=192.168.0.18`.
- Toolchain: ps2sdk libre GCC 15.2 (psdevwindows), el mismo de erluza; no el SDK filtrado.

## 13:15 — el netlog NO era: sin red también cuelga (debug.log del USB, tras TexturePackList ready)

`debug.log` solo se escribe cada 16 líneas: el punto exacto se pierde.
Ahora toca comparar contra la build buena del 30-11 (`cb1d8d3a`, zip parejo-xbox 16:49).
En `D:\MCBETA\`:
- `PRUEBA1-30nov.elf` = ELF del zip del 30-11 (con netlog a 192.168.0.18).
- `PRUEBA2-sinvsync.elf` = HEAD + migas, con `gsKit_vsync_wait()` RESTAURADO (sin el experimento bug 5).
- `OptiCraft.elf` = HEAD + migas + vsync comentado, sin netlog.
Si PRUEBA1 va y PRUEBA2 también → el culpable era el vsync comentado.
Si PRUEBA1 va y PRUEBA2 no → bisect entre los 4 commits de agy (15491ce4, 0e90e32a, f6e169bb, 4085e1e3).
Si PRUEBA1 tampoco va → son los datos del USB (330 .adp + manifest nuevos), no el código.

**Resultado 13:20:** PRUEBA1 (30-11) llega al menú, entra al mundo, se cuelga caminando; no suena
("No playable calm music": ese ELF solo acepta música .pcm). PRUEBA2 no arranca → el cuelgue de
arranque lo trajo un commit de agy de esta mañana. ELFs de bisect (con netlog) en el USB:
- `PRUEBA3-audio.elf` = 15491ce4
- `PRUEBA4-audio-salto.elf` = 0e90e32a
- `PRUEBA5-audio-salto-parpadeo.elf` = f6e169bb
(4085e1e3 + migas = PRUEBA2, no arranca.) Caché de cmake vuelve a tener netlog 192.168.0.18.

**CULPABLE (15:00): `15491ce4` (audio de agy).** PRUEBA3 = 30-11 + ese commit → cuelga justo tras
`audio stream started ... calm2.adp`. El streaming de música .adp nunca lo usó OptiJuegos/erluza
(su música es .pcm 22050 estéreo s16le, `scripts/ogg to pcm/convert.bat`).
Arreglo (sin commit, 15:31): `ps2SupportedStreamExtension` vuelve a solo .pcm/.wav (SFX siguen .adp).
Música/discos convertidos con ffmpeg (`xbox-tools\ffmpeg\ffmpeg.exe`, BtbN) a .pcm (25 pistas, 389 MB),
manifest actualizado, .adp de música borrados (bin y USB). Experimento vsync quitado
(guardado en `151-parche-experimento-bug5-vsync.diff`): PRUEBA1 entró al mundo con vsync normal.
Pendiente aparte: PRUEBA1 se colgó caminando por el mundo; y "no suenan los efectos".

**15:35 — con .pcm también cuelga** tras `audio stream started ... calm1.pcm` (el usuario SIEMPRE saltaba).
No es el formato: es arrancar cualquier stream de música. PRUEBA1 iba porque no encontraba música
reproducible. Con PRUEBA1 tampoco sonaban los efectos → sospecha IOP/audsrv.
`PS2_MUSIC_DIAG` en `Ps2MusicStream.cpp` (0 normal). ELFs en el USB:
- `DIAG-A-usb-sin-audsrv.elf` (1): lee el .pcm del USB al ritmo real, nunca llama a audsrv.
- `DIAG-B-pitido-sin-usb.elf` (2): sin USB, pitido 441 Hz generado → audsrv. Si se oye, audsrv suena.
- `DIAG-C-sin-musica.elf` (3): no arranca música; mirar si llega al menú y si suenan clics.
Logs `[PS2][musicdiag]` desde el hilo de música.

**16:00 — resultado DIAG:** A (USB sin audsrv) y B (pitido sin USB): el hilo de música loguea
`thread start` y se para TODO (ni el `audio stream started` del hilo principal). Se cuelga en la
PRIMERA llamada al IOP del hilo (open en A, audsrv_set_format en B). No es ni audsrv ni USB:
hipótesis de prioridad (hilo a 32, por encima de lwIP 88 / red 92). C (sin música) pasa el logo y
cuelga tras `RenderGlobal ready`, en el escaneo de recursos (segundo problema).
Cambios: `kMusicStream` 32 → 94; migas `[SCAN]` en `ThreadDownloadResources::loadResource`.
ELFs: `PRUEBA6-musica-prio94`, `PRUEBA7-sin-musica-scan` (diag 3), `PRUEBA8-pitido-prio94` (diag 2).
`OptiCraft.elf` = PRUEBA6.

**17:00 — CAUSA REAL del cuelgue con música: `thread.gp_reg = _gp;` en `Ps2MusicStream::start`.**
kernel.h declara `extern void *_gp`; el valor correcto es `&_gp` (como Ps2PadRuntime y Thread.cpp).
Con `_gp` el hilo arrancaba con GP basura → cada global small-data (SIF RPC, fileXio, audsrv)
apuntaba a memoria equivocada → la consola se colgaba en la primera llamada al IOP del hilo
(prio 94 colgó igual; PCSX2 sobrevivía y sonaba). Erluza tiene el mismo bug (línea 547).
Arreglado a `&_gp`; prioridad devuelta a 32. ELF 17:01 en el USB (solo `OptiCraft.elf`).
En PCSX2 la música .pcm suena perfecta (confirmado por el usuario con el ELF anterior).

Scripts del SDK subidos al repo: `scripts/ps2-sony-sdk/` (README + unwise.py + wise_names.py),
commit `db57c6b9` en `port152-ps2`, push a `xbox`.

## SDK oficial de Sony (filtrado) — anotado

ISO: `C:\Users\xeodeo\Downloads\PlayStation 2 July 2005 SDK (version 3.0.3).iso`
URL: https://archive.org/download/PlayStation2July2005SDKversion3.0.3
Sacado SIN instalar en `ps2-sony-sdk-303\sce\` (1,6 GB) con `ps2-sony-sdk-303\herramientas\unwise.py`
+ `wise_names.py` (instaladores Wise; 7z no los abre).
Compilador: GCC 3.2 (`3.2-ee-030926`), binarios Linux x86 (WSL). No compila nuestro C++17 ni usa
gsKit/audsrv/lwIP: pasarse = reescribir la capa PS2. Referencia buena: `Docs&Training/HardwareManuals/`
(VU_Users_Manual.pdf, GS_Users_Manual.pdf), charlas DevCon de VU1, `ee/sample/vu1`, `basic3d/vu1`.

## Sonido

El traspaso 150 vio `audio stream started: music/calm3.adp` en el log, pero el usuario dice que no suena.
Preguntar: ¿no suena nada (ni música del menú ni clics) o solo falta algo concreto?

## 02-12 mañana — `&_gp` NO era; prueba con ps2link en la PS2 real

- ELF 9:13 (`&_gp`) en la consola: mismo cuelgue tras `thread start` del hilo de música. El `_gp` era
  un bug real pero no la causa. PCSX2 con caché EE emulada (intérprete) tampoco lo reproduce.
- ELF 9:29: migas `[PS2][musicstep]` con settle de 15 ms en cada paso del hilo (open, stop/set_format,
  set_volume, read, available, play_audio) y en `Ps2MusicStream::start` (main).
- ELF 9:41: además `src/ps2/system/Ps2UsbDrivers.cpp`: drivers USB/exFAT (iomanX, fileXio, usbd, bdm,
  bdmfs_fatfs, usbmass_bd) metidos en el ELF con `.incbin`; se cargan solo si se arrancó desde mass: y
  mass: no responde. Motivo: OPL (APPS) reinicia el IOP y el juego no tenía driver USB propio
  (dependía de wLaunchELF) → pantalla "data not found" con rutas MASS:/... Sin probar aún en OPL.
- Apps OPL en la USB exFAT de las ISOs (E:): `APPS\OptiCraft152` (build + data, 420 MB) y `APPS\PS2LINK`.

**ps2link (PS2 real, datos por host: desde el PC):** la música ARRANCA y suena, el salto del logo
pasa. → El cuelgue de arranque depende del entorno wLaunchELF + mass: (drivers del launcher), no del
hilo de música en sí. Luego se paró en el escaneo de recursos al listar `newsound/random` (con la
música leyendo a la vez) y salió un error en pantalla (pendiente foto del usuario).

### Red del PC para ps2link (OJO, el usuario teme que se dañe su red)
ps2link lanzado desde OPL no lee su IPCONFIG.DAT → IP por defecto **192.168.1.10** (otra red).
Se le dio al cable "Ethernet" una 2.ª IP 192.168.1.50. Efecto secundario: Windows apagó el DHCP del
cable y se perdió 192.168.0.18 (se volvió a poner fija). `-SkipAsSource $true` impedía conectar.
Scripts (piden admin solos, no tocan firewall) en `buzon-xbox/scripts-claude/ps2link/`:
- `red-PONER-ps2link.bat` — pone .1.50 y .0.18 fijas.
- `lanzar-juego-ps2link.bat` — `ps2client -h 192.168.1.10 execee host:OptiCraft.elf` desde bin\ps2\usb\MCBETA.
- `red-QUITAR-ps2link.bat` — quita las dos IP y vuelve a DHCP. **Ejecutarlo al terminar.**
ps2link/ps2client bajados de github.com/ps2dev (releases "latest") en `ps2-tools\`.

### Error en pantalla con ps2link (ELF 9:41, durante el escaneo, música sonando)
`EE Exception: TLB load/inst fetch` — Cause 70008008, **BadVAddr 0x10, EPC 0x00133A80**, ra 0x00133A74,
gp 0x880B70 (= `_gp`, bien), sp 0x81F00 (pila de interrupción).
Desensamblado (ELF strip + `OptiCraft.map`, LTO): es el manejador de fin de SIF RPC de ps2sdk
(`_request_end`, contexto de interrupción): lee `client->hdr.pkt_addr` (=NULL) y luego `+0x10`.
→ llegó la respuesta de una llamada RPC cuyo cliente ya estaba limpio: típico de DOS llamadas a la vez
sobre el mismo `SifRpcClientData_t` (dos hilos sin candado) o de un cliente re-ligado/borrado.
En ese momento: main listando `newsound/random` (fio dopen/dread) + hilo de música (fio read + audsrv)
+ log por stdout/UDP desde ambos hilos. fio (`_fio_io_sema`) y audsrv (`completion_sema`) tienen candado;
falta mirar el resto de clientes RPC usados desde los dos hilos. Hipótesis: es la misma carrera que en
wLaunchELF+mass: congela en vez de dar excepción.
ELF 9:41 copiado también a `E:\APPS\OptiCraft152`.

## ✅ 02-12 ~10:00 — ARREGLADO en consola real (commit bb674b5f en port152-ps2)
Causa: el hilo de música (fio read + audsrv cada pocos ms) y el hilo principal (fio dopen/dread del
escaneo) hablaban con el IOP a la vez → congelaba (wLaunchELF/OPL) o excepción en `_request_end`
sobre `_fio_cd` (ps2link). `src/ps2/system/Ps2IopLock.cpp`: candado único con `-Wl,--wrap` sobre todo
fio*/audsrv*. Usuario: "esta vez funciona, va lag pero bien", jugó survival desde OPL (E:\APPS\OptiCraft152).
Red del PC restaurada con red-QUITAR (DHCP .0.18, internet OK). red-PONER corregido (gateway+DNS).

### Pendientes que pidió el usuario (02-12)
1. Guardar mundo: detectar si hay DOS memory cards (mc0 y mc1) y dejar elegir.
2. Falta el bot minero (AdminMiner; en wt-build-152 existe src/mods/adminmode/AdminMiner.*).
3. Falta el parche del inventario: la cruceta (cursor) se pinta DETRÁS de los objetos.
4. El chat dice botones de Xbox ("Black"...) en vez de PS2.
5. Bug árboles: a un lado del árbol no salen las hojas (mitad de hojas).
6. Duda: ¿mismas semillas que el original pero con menos árboles?
7. Más FPS. El SDK de Sony (GCC 3.2) no compila nuestro C++17: no sirve para compilar; las VU son las mismas.

## 02-12 mediodía — árboles, muñeco, paridad (commit 77c6ec58, port152-ps2)
- **Árboles cortados**: causa = PS2_CHUNK_LOCAL_DECORATION tiraba todo bloque escrito fuera del chunk.
  Arreglo (NO se mueven troncos; el usuario lo rechazó): ChunkLocalDecorationTarget guarda los
  bloques de árbol (17,18,99,100,106,127) que salen del chunk ("spills", máx 16384) y se ponen en
  el vecino: en su buffer al generarse (World::endChunkLocalDecoration) o en el siguiente populate
  2x2 que lo cubre si ya existía (World::applyChunkLocalDecorationSpills, desde populateStep).
  Solo rellenan aire (o tronco sobre hoja). Se pierden al salir del mundo (árbol cortado como antes).
- **Muñeco de papel**: PS2 lo dibujaba pero no había opción para ocultarlo; añadida (+ coordenadas)
  en LegacyVideoOptions y GuiOtherSettingsOF. Fullbright y tope FPS siguen solo Xbox.
- ELF copiado a D:\MCBETA (E: no conectada). Sin probar en consola.
- Semillas: terreno PS2 = heightmap rápido, no vanilla; misma semilla ≠ mismo mundo. Vanilla posible pero lento (EE sin FPU double).
- SDK Sony 3.0.3: GCC 3.2, no compila C++17; las VU son las mismas → no da FPS.
- **Paridad Xbox→PS2 (commit ea93628d)**: borrar mundo con Cuadrado en "Jugar", stick derecho mueve el mapa de logros,
  mantener X en cofres/inventario repite de uno en uno, HUD oculto con menú abierto, sin viñeta con Legacy Look,
  izq/der entre botones (Sí/Cancelar), nombre del jugador 2 (Heritage) usado en pantalla dividida PS2.
  Solo Xbox a propósito: fullbright, tope FPS, Dolby, descarga de texturas (HTTPS), multijugador, sello de build.
  Gameplay de spawn/creeper/mobs enterrados = parches del async de Xbox, PS2 no lo necesita.
- Probado en PCSX2 solo el arranque (detecta las 2 memory cards). Falta probar en consola real todo lo de hoy.

## 02-12 tarde — inventario blanco en consola y 480p
- Causa real del inventario blanco / iconos del crafteo ausentes (solo consola): VRAM del GS llena
  ("VRAM full for 256x256 tex id=N" miles de veces en el netlog). Las hojas GUI se quedaban para siempre.
- Arreglo (Ps2Texture.cpp): desalojo LRU. Si no cabe una textura, se suelta la textura estática menos usada
  (no atlas, sin espejo en RAM, no dibujada en 2 frames); RenderEngine la recarga por ruta en
  getTexture/bindTexture. Free-list ahora fusiona bloques contiguos. Log "VRAM full" limitado.
- 480p: arranca en 480i (seguro con cualquier cable); si existe `video480p.txt` junto al ELF cambia a 480p.
  Botón "480p (al reiniciar)" en Vídeo (Legacy) y Otros ajustes (Java). Pantalla negra = borrar el fichero.
- initialHeight PS2 = altura real del GS (quitaba franja negra abajo en PAL/480p).
- Fallo propio corregido: el cambio a 480p dejaba los framebuffers de 480i reservados (gsKit_vram_clear no vuelve a 0):
  ~1.8 MB perdidos -> inventario y aviso de logro blancos. Ahora CurrentPointer=0 antes de init_screen (commit 64aa7b3d).
- La recarga de texturas desalojadas se hace en ps2_texture_bind (la fuente y las ayudas atan el id directo).
- OJO: D:\MCBETA tiene video480p.txt de prueba (lo puse yo); borrarlo si se quiere 480i.
