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
