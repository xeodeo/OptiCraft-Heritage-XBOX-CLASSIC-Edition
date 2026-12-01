# Bugs PS2 en consola real — 30-11-2026 noche

Sesión de prueba con la build `cb1d8d3a` del USB (`D:\MCBETA\OptiCraft.elf`, 30-11 19:55) en **PS2 real con cable componente**. Netlog UDP a 192.168.0.18:9999 llegó bien (DEV9/SMAP funcionando, no PCSX2). Fallback `mass:MCBETA/debug.log` también escribe.

Para el siguiente chat / encargo a agy. Ver también `146-TRASPASO-OPTIMIZAR-PS2.md`.

---

## 1. Sin sonido en general — **DIAGNOSTICADO Y ARREGLADO (agy, `15491ce4`)**

- `audsrv.irx` **carga bien**: `result=42, mod_res=0`.
- **Causa raíz confirmada en el USB real (`D:\MCBETA\data\resources\`) y en `OptiCraft-PS2-30-11-2026.zip`**: el pendrive tenía los **297 `.ogg` de PC/Xbox y 0 ficheros `.adp`/`.pcm`**. `SoundManager_PS2` solo registra `.adp` (SFX) y `.pcm` (música/streaming), así que `ThreadDownloadResources` descartaba los 297 ficheros (`sfx=0, music=0, streaming=0`) y `StartupPresentation` encontraba `calm1..3.ogg` y los rechazaba todos (`No playable calm music found for this platform`).
- **Bugs de código arreglados (`15491ce4`)**:
  - `ps2GetAdpcmSample()` hacía comprobación **case-sensitive** (`ps2EndsWith(".adp")`) mientras `addSound()` era case-insensitive → en FAT32/ISO9660 los `.ADP` en mayúsculas se registraban y luego se silenciaban al reproducir. Corregido a `audioPathHasExtension(path, ".adp")`.
  - `addMusic()`, `addStreaming()` y `playMusicFileNow()` solo aceptaban `.pcm` aunque `Ps2MusicStream` ya soporta `.pcm`, `.wav` y `.adp` (`Ps2AdpcmStream`). Ahora acepta los tres.
  - Subidos a `INFO`/`WARN` los logs de `audsrv_init`, `audsrv_adpcm_init`, `audsrv ready`, `resource scan` (con conteo `sfx/music/streaming`), aviso explícito si el pool queda vacío y primer SFX/stream reproducido.
- **Assets convertidos listos**: generados **330 `.adp`** (56.74 MB: SFX mono 22050 Hz + música/streaming estéreo 22050 Hz + sonidos 1.5.2 + ChocoCraft `kweh.adp`, excluyendo `ambient/cave` y `sound/loops`) + `resources.manifest` en `wt-152-ps2/bin/ps2/usb/MCBETA/data/resources/` listos para copiar a `D:\MCBETA\data\`.

## 2. Animación de inicio — cuelgue al saltar — **REGRESIONADO tras fix agy (`0e90e32a`)**

### Observado en PS2 real 01-12-2026 mañana tras el merge
- Antes del fix: salto → `startup presentation done` → `RenderGlobal ready` → `ModManager init begin` → cuelgue.
- Después del fix: salto → `logo skip cleanup done` → `startup presentation done` → `RenderGlobal ready` → **NADA** (ni siquiera `ModManager init begin`). Cuelga ANTES que antes.
- Dejando la animación correr sin saltar SÍ llega al menú → el flujo normal no está afectado.
- Hipótesis: el `dmaKit_wait_fast()` o el `ps2_draw_2d_flush_pending()` nuevos dentro de `ps2_texture_delete_names` esperan un Path3 que nunca completa, o corrompen el estado GS por hacer flush con el batch a medias.
- Próximo paso: breadcrumbs INFO dentro de `ps2_texture_delete_names` (entrada, tras flush 2D, tras wait DMA, tras unbind, salida). Alternativa: cleanup condicional, solo flush/wait si hay pending real.

### Detalle original del fix agy

- Al **saltar la animación** del boot/presentación inicial (`startup presentation`) se queda colgado.
- **Causa y fix (`0e90e32a`)**:
  - `StartupPresentation::playLegacyLogo` llamaba a `renderEngine->releaseTexture(resourcePath)` inmediatamente tras `lwjgl::Display::swapBuffers()`, y `ps2_texture_delete_names()` liberaba `cpuMem`/`clut`/VRAM **sin** vaciar la cola 2D pendiente (`ps2_draw_2d_flush_pending()`), **sin** esperar a que acabara el DMA Path3 (`dmaKit_wait_fast()`), y **sin** limpiar `s_boundTex` si la textura borrada seguía enlazada.
  - Corregido en `Ps2Texture.cpp` (barrera 2D + `dmaKit_wait_fast()` + reset `s_boundTex`) y `StartupPresentation.cpp` (`renderBindTexture(0)` antes de `releaseTexture()`, `ps2PadClearLatchedPressed(-1)` al saltar para que Cross/Start no se filtre a `GuiMainMenu`, y breadcrumbs `INFO` de inicio/skip/cleanup).

## 3. Parpadeo de cabeceras y TooManyItems — **ARREGLADO + DIAGNÓSTICO (agy, `f6e169bb`)**

- **Header de los menús de Mods y Texturas** parpadea mucho (solo en algunas filas al moverse) y **TooManyItems** parpadea al seleccionar un item (mismo síntoma en xemu y PS2).
- **Causas y fixes (`f6e169bb`)**:
  - `TooManyItems::draw()` alternaba `Lighting`/`DepthTest` 84 veces dentro del bucle de ítems **sin** limpiar el z-buffer heredado del inventario (`GuiContainer`) ni activar `RenderHelper::enableGUIStandardItemLighting()` / `RescaleNormal`. Refactorizado en 3 pasadas aisladas (2D fondos/hover → `renderClear(Depth)` + 3D ítems con iluminación GUI estándar → 2D tooltip) + corregido leak de `ItemStack` cuando el inventario está lleno.
  - Fugas de estado 2D en `LegacyMenuWidgets.cpp` (`legacyDrawMenuButtonFrame` / `legacyDrawMenuPanel`), `ControlIcon.cpp` (`drawControlIcon` / `drawControlIcons` dejaban `Blend` activado al dibujar iconos con etiqueta vacía como `L1` en `GuiCompiledMods`), `LegacyPanorama.cpp` (dejaba `Blend` activado) y `LegacyOptionsPanel.cpp` (`roundedFill` dibujaba 4 rectángulos solapados con doble blend en `dropShadow` → reescrito en franjas disjuntas).
  - `GuiTexturePacks::drawScreen()` re-escaneaba la carpeta `texturepacks/` en USB/HDD cada 20 ticks desde el bucle de render → desactivado en consolas (`initGui()` ya escanea).
  - Añadido log one-shot `INFO` de cabecera (`headerDraws`) en `GuiCompiledMods`, `GuiTexturePacks` y hover de `TooManyItems`.

## 4. Cuelgue escribiendo en teclado del campo IP (Add Server) — **ARREGLADO + BREADCRUMBS (agy, `4085e1e3`)**

- **Hallazgo sobre `panel=0,0` vs `panel=75,108`**: el log de `VirtualKeyboard::render` imprimía `panelX,panelY` **antes** de inicializar la posición centrada `(75,108)` — ambos campos centraban el panel exactamente en `(75,108)` (no había recolocación real; en Xbox también salía `panel=0,0` luego `panel=196,244`).
- **Fixes y diagnósticos (`4085e1e3`)**:
  - `~GuiTextField()` ahora llama a `VirtualKeyboard::instance().notifyFocus(this, false)` y `Minecraft::displayGuiScreen()` ejecuta `VirtualKeyboard::instance().releaseFocus()` en `PLATFORM_HAS_VIRTUAL_KEYBOARD` (antes era solo `#if PLATFORM_XBOX`), evitando punteros `focusedField` colgantes y bloqueos de `textInputExclusive` en PS2.
  - `VirtualKeyboard::render()` ahora agrupa los **91 rectángulos** del panel + 44×2 teclas en **un único batch `Tessellator`** en lugar de 91 llamadas separadas a `Gui::drawRect()` por frame (menos presión sobre la cola GS), valida `std::isfinite(panelX/panelY)` antes de hacer clamp, y registra la posición ya inicializada.
  - Añadidos breadcrumbs `INFO` por tecla (acotados a 32 por sesión de foco) en `VirtualKeyboard::tick()` y en `GuiScreenAddServer::actionPerformed()` para localizar al instante cualquier tecla/acción si reaparece en hardware real.

## 5. Cuelgue del cliente al entrar a CUALQUIER mundo (MP y singleplayer tutorial)

**Confirmado en dos escenarios distintos — NO es del translator ni de la red.**

### 5a. Multijugador (Paper 1.12.2)

- Conexión TCP: **OK**. `TCP connected to 192.168.0.18:25566`.
- Translator: `auto version: server protocol 340 -> using 340`.
- Login: `login start as Player`.
- `join game eid=35 mode=0 dim=0` ← recibido.
- `server teleport flags=0 from 0.000 0.000 0.000 to 606.500 57.000 616.415 (dy=57.000)` ← última línea.
- **Nada después.** Log `sync=1`, no es pérdida de log.
- Server sí registró al jugador (Paper vio `Player[/192.168.0.42:52434] logged in with entity id 35 at ([world]606, 57, 616)`), handshake completo pasó.

### 5b. Singleplayer — TU1 Tutorial World

- Lanzado desde `LegacyPlayGameScreen` → `direct world='mass:MCBETA/data/assets/legacy/tutorial'`.
- Warmup **capped**: `built 48/75 sections in 2500ms` → no terminó warmup, se cortó por time budget.
- `screen -> (none)` dos veces (HUD solamente).
- `camera warmup: dropping stale mouse deltas`.
- `direct VU1 terrain: ready`.
- `first opaque submit: 14 sections, VU1 submitted 11584 vertices` ← última línea.
- **Nada después.** Mismo patrón que MP — muere en el primer / segundo frame de render.

### Diagnóstico actualizado

El cuelgue **no es** del ProtocolTranslator ni del chunk load por red. Es del **primer render real del mundo**, tanto si los chunks vienen por red como si vienen del disco local.

Candidatos reordenados:
1. **VU1 terrain direct**: el `first opaque submit` entra, pero el **segundo** o un draw posterior cuelga.
2. **Warmup capped a mitad**: 48/75 sections dejan estado parcial (índices, buffers) que revienta al iterar.
3. **Transparencia / water**: el opaco submitó, lo siguiente es el pass transparente o entities — ahí muere.
4. **GS queue stall** en el primer kick después del submit opaco.
5. **IngameGUI HUD** primer frame.

A hacer primero:
- Meter breadcrumbs entre pass opaco → transparente → entities → HUD → swap.
- Mirar `Ps2GsQueue.cpp` y si hay un flush/DMA tag sin cerrar después del primer submit.
- Probar a subir el warmup time budget (que no se corte a 48/75).
- Probar a desactivar transparencia / HUD / VU1 directo uno por uno.

### Datos clave

- VU1 submit = 14 sections, 11584 vertices → promedio 827 verts/sección, razonable.
- Warmup corto = 48 sections construidas en 2500ms → ~52ms/sección. Agresivo para 64 MB PS2.
- Mundo del server: Paper 1.12.2 portable, seed `1633770022`, spawn test `(606, 57, 616)`.
- Mundo tutorial: `mass:MCBETA/data/assets/legacy/tutorial`, saveVersion 19133.

## Lo que SÍ funciona en consola

- Boot completo normal.
- Menú principal, Multiplayer, pantallas de Mods/Texturas (con parpadeo).
- Network UDP netlog y TCP a server.
- ProtocolTranslator340 llega hasta el teleport.
- Pad calibrado, static IP, `ps2ipInit`, `ps2ip_setconfig`.

## Rutas clave

- ELF: `D:\MCBETA\OptiCraft.elf` (7,726,584 B, build `cb1d8d3a`).
- Log del fallo: `D:\MCBETA\debug.log` (al cortar la sesión queda con la última línea del teleport).
- Netlog UDP del PC: `xbox-spike\netlog.txt` (mismo contenido).
- Server test: Paper 1.12.2 portable en `servidor-1.12.2\paper-1.12.2-1620.jar`, puerto `25566`, IP server `192.168.0.18`, IP PS2 `192.168.0.42`.

## Nota de depuración — debug.log USB pierde líneas antes de un cuelgue

Observado 30-11 tras el cuelgue en tutorial:

- Header del log dice `sync=1 commit=16` (flush del FAT32 cada 16 líneas).
- Al colgarse duro, las últimas ~50 líneas se quedan en buffer y **no llegan al USB** (FAT no se comitea).
- UDP sí las ve.
- Para depurar **sin PC** en la mesa (solo USB) habría que bajar `commit=1` o forzar `fsync` tras cada línea de nivel W/E. Perdería rendimiento pero aseguraría el `debug.log` completo al colgarse.

## ISO vs USB — veredicto

- Existe `wt-152-ps2/scripts/create_ps2_iso.py` que empaqueta `SLUS_420.69` + IRX + `assets.pak` desde `bin/ps2/usb/MCBETA`.
- USB actual carga **loose files** (log: `[pak] no mass:MCBETA/assets.pak; reading loose files`). ISO leería `assets.pak` empaquetado.
- Para el bug 5 (cuelgue del render) **el ISO no ayuda** — el crash ocurre después de la carga de assets, en VU1/GS del primer frame. Los chunks y texturas ya habían llegado al warmup.
- Para rendimiento: ISO + pak quita abrir cientos de ficheros FAT32 (más rápido en boot y streaming), pero PS2 real desde DVD-R es más lento que mass USB en seeks — se compensan.
- **Decisión**: seguir con USB mientras depuramos. ISO solo cuando esté estable para release público. La diferencia no es dramática.

## Reparto

- **Bug 5 (render) → Claude.** Es el gordo, el que bloquea el resto.
- **Bugs 1, 2, 3, 4 → agy.** En paralelo con Claude.

Orden sugerido para agy: 1 (sonido) → 4 (teclado IP) → 3 (parpadeo header) → 2 (animación salta).
