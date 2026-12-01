# Informe agy — 4 bobaditas PS2 consola real (Encargo 148)

- **Rama / worktree**: `port152-ps2` (`wt-152-ps2/`)
- **Commits realizados** (por fichero, sin tocar los archivos de Claude para Bug 5):
  - `15491ce4` — Bug 1 (audio PS2: `SoundManager_PS2.cpp`, `SoundManager.h`, `ThreadDownloadResources.cpp`)
  - `0e90e32a` — Bug 2 (skip animación inicio: `Ps2Texture.cpp`, `StartupPresentation.cpp`)
  - `f6e169bb` — Bug 3 (parpadeo cabeceras y TooManyItems: `LegacyOptionsPanel.cpp`, `LegacyMenuWidgets.cpp`, `ControlIcon.cpp`, `LegacyPanorama.cpp`, `GuiTexturePacks.cpp`, `GuiCompiledMods.cpp`, `TooManyItems.cpp`)
  - `4085e1e3` — Bug 4 (teclado Add Server: `GuiTextField.h`, `GuiTextField.cpp`, `Minecraft.cpp`, `VirtualKeyboard.cpp`, `GuiScreenAddServer.cpp`)
- **Bug 5**: **NO tocado** (`src/ps2/lwjgl/Display_ps2.cpp` y `src/ps2/render/Ps2TerrainRenderer.cpp` permanecen intactos con los cambios en curso de Claude).
- **Verificación de compilación PS2**: los **15 `.cpp` modificados** pasaron `-fsyntax-only` con `mips64r5900el-ps2-elf-g++` y los flags exactos de `build/ps2-release/build.ninja` (**15/15 OK, 0 errores, 0 warnings nuevos**).
- **Aviso `BUILD.lock`**: al terminar los 4 fixes, `../buzon-xbox/BUILD.lock` **sigue ocupado por Claude (Opus 4.7)** (`Task: PS2 bug 5 test — remove gsKit_vsync_wait to confirm vsync-handler-missing hypothesis`). Por respeto al candado **NO** se ejecutó `ninja` en `build/ps2-release` ni se sobreescribió `D:\MCBETA\OptiCraft.elf` ni `D:\MCBETA\data\resources\`. En cuanto Claude suelte `BUILD.lock`, solo queda compilar `ps2-release` (que ya incluirá nuestros 4 commits + el fix de Bug 5 de Claude) y copiar `OptiCraft.elf` + `data/resources/` + `data/resources.manifest` al USB `D:\MCBETA\`.

---

## Bug 1 — Sin sonido en general (`15491ce4`)

### Causa raíz confirmada
1. **Assets en formato incorrecto en el USB real**: inspeccionando `D:\MCBETA\data\resources\` y `buzon-xbox/OptiCraft-PS2-30-11-2026.zip` se comprobó que el pendrive contiene **297 `.ogg` de PC/Xbox y 0 ficheros `.adp` o `.pcm`**.
   - `SoundManager_PS2` solo acepta `.adp` en `addSound()` y solo aceptaba `.pcm` en `addMusic()` / `addStreaming()` / `playMusicFileNow()`.
   - Por eso en el netlog real `StartupPresentation` encontraba `calm1..3.ogg` pero `playMusicFileNow()` los rechazaba silenciosamente (`No playable calm music found for this platform`) y `ThreadDownloadResources` escaneaba los 297 `.ogg` dejándolos en `sfx=0, music=0, streaming=0`.
2. **Bugs reales de código en `SoundManager_PS2.cpp`**:
   - `ps2GetAdpcmSample()` comprobaba `.adp` con `ps2EndsWith()` (**case-sensitive**), mientras `addSound()` usaba `audioPathHasExtension()` (case-insensitive) → en FAT32/ISO9660 los nombres `.ADP` en mayúsculas se registraban pero se descartaban al reproducir.
   - `addMusic()`, `addStreaming()` y `playMusicFileNow()` solo aceptaban `.pcm`, aunque `Ps2MusicStream.cpp` ya decodifica `.pcm`, `.wav` y `.adp` (`Ps2AdpcmStream`).
   - Toda la telemetría de `audsrv_init`, `audsrv_adpcm_init`, `audsrv ready`, `audsrv_load_adpcm` y `resource scan` estaba en `MC_LOG_DEBUG` (compilada fuera en `MC_LOG_LEVEL=1`).

### Cambios aplicados
- `src/platform/audio/SoundManager_PS2.cpp`:
  - `ps2GetAdpcmSample()` usa `audioPathHasExtension(path, ".adp")` (case-insensitive).
  - Nuevo helper `ps2SupportedStreamExtension()` (`.pcm`, `.wav`, `.adp`) usado en `addStreaming()`, `addMusic()` y `playMusicFileNow()`.
  - Logs `INFO`/`WARN` en `tryToSetLibraryAndCodecs()` (`libsd`, `irx`, `audsrv_init`, `audsrv_adpcm_init`, volúmenes), errores de `audsrv_load_adpcm` / `audsrv_ch_play_adpcm`, primer SFX/stream reproducido, y aviso explícito si el pool de SFX está vacío al llamar a `playSoundFX()`.
- `src/net/minecraft/src/SoundManager.h` + `src/net/minecraft/src/ThreadDownloadResources.cpp`:
  - Getters `getSoundCount()`, `getMusicCount()`, `getStreamingCount()` y log `INFO` tras el escaneo de recursos (`resource scan: N files under ... (sfx=... music=... streaming=...)`) + `WARN` explícito en PS2 si hay ficheros en disco pero 0 sonidos registrados.
- **Audio PS2 preconvertido listo para copiar al USB**:
  - Convertidos **330/331** ficheros desde `data/resources/`, `scripts/port152/extra_sounds/` (1.5.2 `sound3/`) y `scripts/chococraft/resources/` (`kweh.ogg`) a **PS2 ADPCM (`.adp`, 22050 Hz mono SFX / 22050 Hz estéreo música y streaming, excluyendo `newsound/ambient/cave` y `sound/loops`)** con `stb_vorbis` + `psdevwindows/ps2sdk/bin/adpenc.exe`.
  - Salida lista en `wt-152-ps2/bin/ps2/usb/MCBETA/data/resources/` (**56.74 MB**, 330 `.adp`) + `wt-152-ps2/bin/ps2/usb/MCBETA/data/resources.manifest` (330 entradas). *(Único fichero no decodificable: `newmusic/falorito.ogg`, Vorbis corrupto en origen).*

---

## Bug 2 — Cuelgue al saltar animación de inicio (`0e90e32a`)

### Causa raíz y hallazgos
- En `StartupPresentation::playLegacyLogo()`, al detectar skip justo después de `lwjgl::Display::swapBuffers()`, se llamaba inmediatamente a `minecraft->renderEngine->releaseTexture(resourcePath)` (`ps2_texture_delete_names()`).
- En `src/ps2/render/Ps2Texture.cpp`, `ps2_texture_delete_names()` liberaba `cpuMem`, `clut` y VRAM (`ps2_vram_free`) **sin** vaciar el batch 2D pendiente (`ps2_draw_2d_flush_pending()`), **sin** esperar al DMA Path3 en vuelo (`dmaKit_wait_fast()`) y **sin** limpiar `s_boundTex` cuando la textura borrada era la enlazada.
- Además, al saltar en PS2 el botón pulsado (Cross/Start) quedaba latcheado en `Ps2PadState` y podía filtrarse al primer frame de `GuiMainMenu`.

### Cambios aplicados
- `src/ps2/render/Ps2Texture.cpp`: antes de liberar memoria/VRAM de una textura subida o enlazada en `ps2_texture_delete_names()`, vacía el batch 2D (`ps2_draw_2d_flush_pending()`), espera a `dmaKit_wait_fast()` y pone `s_boundTex = 0` si coincidía.
- `src/net/minecraft/src/legacy/startup/StartupPresentation.cpp`: llama a `renderBindTexture(0)` antes de `releaseTexture()`, limpia `ps2PadClearLatchedPressed(-1)` al saltar en PS2 y añade breadcrumbs `INFO` (`logo begin`, `logo skip`, `logo skip cleanup done`, `logo done`).

---

## Bug 3 — Parpadeo de cabeceras (Mods, Texturas, TooManyItems) (`f6e169bb`)

### Causa raíz y hallazgos
- **TooManyItems (`TooManyItems.cpp`)**: `TooManyItems::draw()` se ejecuta al final de `GuiContainer::drawScreen()` (con `RenderHelper::disableStandardItemLighting()` ya aplicado y el z-buffer sucio con los slots y el ítem llevado del inventario), pero activaba/desactivaba `Lighting` y `DepthTest` **por cada slot** (84 veces por frame) sin limpiar `Depth` ni reactivar `enableGUIStandardItemLighting()`/`RescaleNormal`. Al pasar o seleccionar un ítem, los iconos 3D y el tooltip colisionaban con el depth buffer residual y el estado de iluminación.
- **Cabeceras de Mods y Texturas (`GuiCompiledMods`, `GuiTexturePacks`, `LegacyMenuWidgets`, `ControlIcon`, `LegacyPanorama`, `LegacyOptionsPanel`)**:
  - `ControlIcon.cpp` (`drawControlIcon` / `drawControlIcons`) activaba `Blend` en `beginControlIcons()` y nunca lo restauraba — en `GuiCompiledMods`, la pista inline `L1` tiene etiqueta vacía `""`, dejando `Blend` fugado.
  - `LegacyPanorama.cpp` activaba `Blend` y nunca lo desactivaba al salir.
  - `LegacyMenuWidgets::legacyDrawMenuButtonFrame()` dibujaba el atlas `/gui/gui.png` de pestañas y filas sin fijar `DepthTest=OFF`, `Lighting=OFF`, `Texture2D=ON`, `Blend=OFF`, `AlphaTest=ON`.
  - `LegacyOptionsPanel::drawFrame()` (`roundedFill`) dibujaba 4 rectángulos solapados, causando doble blend en `dropShadow` y overdraw extra.
  - `GuiTexturePacks::drawScreen()` llamaba a `mc->texturePackList->updateAvailableTexturePacks()` cada 20 ticks en pleno render (escaneo de USB/HDD cada segundo en consola).

### Cambios aplicados
- `src/mods/toomanyitems/TooManyItems.cpp`: separado en 3 pasadas limpias (1: 2D fondos/hover → 2: `renderClear(Depth)` + `DepthTest` + `enableGUIStandardItemLighting()` + `RescaleNormal` para toda la grilla 3D de una vez → 3: limpieza de estado + 2D tooltip). Corregido también un leak de `ItemStack` si `addItemStackToInventory` devuelve `false`. Log one-shot `INFO` en el primer hover.
- `src/net/minecraft/src/legacy/LegacyOptionsPanel.cpp`: `roundedFill` reescrito en franjas horizontales disjuntas (cero solapamiento).
- `src/net/minecraft/src/legacy/LegacyMenuWidgets.cpp`: estado 2D explícito al inicio de `legacyDrawMenuPanel()` y `legacyDrawMenuButtonFrame()`.
- `src/net/minecraft/src/ControlIcon.cpp` y `src/net/minecraft/src/legacy/LegacyPanorama.cpp`: `renderDisable(RenderCapability::Blend)` al terminar.
- `src/net/minecraft/src/GuiTexturePacks.cpp`: desactivado el re-escaneo cada 20 ticks en consolas (`#if !PLATFORM_PS2 && !PLATFORM_XBOX && !PLATFORM_WII`); log one-shot `INFO` con `headerDraws`.
- `src/mods/GuiCompiledMods.cpp`: estado 2D limpio al entrar en `drawLegacyScreen()` + log one-shot `INFO` con `headerDraws`.

---

## Bug 4 — Cuelgue tecleando campo IP del Add Server (`4085e1e3`)

### Hallazgos
- El log `panel=0,0 init=0` (campo 1) y `panel=75,108 init=0` (campo 2) era **engañoso**: `VirtualKeyboard::render()` imprimía `panelX,panelY` *antes* de calcular la posición centrada `(75,108)`. Ambos campos colocaban el panel exactamente en `(75,108)` (igual que en Xbox con `panel=0,0` y `panel=196,244`), por lo que forzar `(0,0)` solo habría tapado los campos de texto.
- Se encontraron y corrigieron tres problemas reales alrededor de `VirtualKeyboard` y `GuiTextField`:
  1. `Minecraft::displayGuiScreen()` solo llamaba a `VirtualKeyboard::instance().releaseFocus()` bajo `#if PLATFORM_XBOX` (no en PS2/Wii), y `GuiTextField` no tenía destructor para desregistrar `focusedField`, pudiendo dejar un puntero colgante o `textInputExclusive` bloqueado.
  2. `VirtualKeyboard::render()` emitía **91 llamadas individuales a `Gui::drawRect()`** (panel + preview + 44×2 teclas) cada frame con cambios de estado en cada una, generando mucha presión en la cola GS en PS2.
  3. Faltaban logs `INFO` por pulsación de tecla en `VirtualKeyboard` y confirmación en `GuiScreenAddServer` para identificar al instante la tecla/acción exacta si se reproduce en consola real.

### Cambios aplicados
- `src/net/minecraft/src/GuiTextField.h` y `src/net/minecraft/src/GuiTextField.cpp`: añadido `~GuiTextField()` que llama a `VirtualKeyboard::instance().notifyFocus(this, false)`.
- `src/client/Minecraft.cpp`: `VirtualKeyboard::instance().releaseFocus()` ampliado a `#if PLATFORM_HAS_VIRTUAL_KEYBOARD`.
- `src/net/minecraft/src/VirtualKeyboard.cpp`:
  - Agrupados los 91 rectángulos del panel/preview/teclas en **un único `Tessellator` quad batch**.
  - Validación `std::isfinite(panelX/panelY)` antes de hacer clamp.
  - Log `keyboard render` movido tras inicializar `(panelX, panelY)`.
  - Breadcrumbs `INFO` por tecla (hasta 32 por sesión de foco: `type`, `back`, `shift`, `enter`).
- `src/net/minecraft/src/GuiScreenAddServer.cpp`: log `INFO` al confirmar (`AddServer confirm nameLen=... hostLen=... version=...`).

---

## Próximos pasos tras liberar `BUILD.lock`

1. Esperar a que Claude termine la prueba de Bug 5 y suelte `../buzon-xbox/BUILD.lock`.
2. Compilar `ps2-release` (`-DPS2_NETLOG_HOST=192.168.0.18 -DPS2_ENABLE_NETWORK=ON`) y copiar `wt-152-ps2/bin/ps2/usb/MCBETA/OptiCraft.elf` a `D:\MCBETA\OptiCraft.elf`.
3. **Para que suene el audio (Bug 1)**: sustituir `D:\MCBETA\data\resources\` (los 297 `.ogg`) por `wt-152-ps2/bin/ps2/usb/MCBETA/data/resources/` (330 `.adp`, 56.74 MB) y copiar `wt-152-ps2/bin/ps2/usb/MCBETA/data/resources.manifest` a `D:\MCBETA\data\resources.manifest`.

FASE 148 LISTA 4085e1e3
