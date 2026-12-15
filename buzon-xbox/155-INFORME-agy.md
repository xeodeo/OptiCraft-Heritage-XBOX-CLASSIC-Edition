# Informe Encargo 155 (agy) — Puntos 1 a 3 de erluza en 1.5.2 (03-12-2026)

Rama: `port152-ps2` en `wt-152-ps2`. Sin `git push`, sin tocar `xbox-spike/netlog.txt` ni otros worktrees.
Se comprobaron las guardas `#if PLATFORM_PS2` / `#if PLATFORM_XBOX` (0 ocurrencias de `defined(PLATFORM_*)` en todo el diff) y que Xbox conserva exactamente sus constantes y comportamiento previos.

---

## Punto 1 — Importar mundos Java desde la USB

- **Commit:** `032214f9` (`PS2: import Java worlds from USB with streaming extraction (from erluza e363820a, 574be913)`)
- **Compilación `ps2-release`:** OK — `text_bytes=6605080`, `file_bytes=8074360` (ELF validado y empaquetado en `bin/ps2/usb/MCBETA/OptiCraft.elf`).
- **Qué se trajo:**
  - `WorldPackReader` (`src/net/minecraft/src/WorldPackReader.h/.cpp`): validación de paquetes `.ochworld`/`.zip` (requiere `level.dat`, soporta formatos 19132/19133, filtra `.mcr` obsoletos en mundos Anvil y basura de SO, extracción en streaming para no agotar RAM).
  - `PlatformStorage::writeStreaming` implementado en todos los backends (`StorageBackend_PS2`, `Ps2SaveFileSystem`, `Ps2MemoryCardFileSystem` respetando `Ps2MemoryCard::port()`, `PosixFileSystem`, `XboxFileSystem`, `StorageBackend_XBOX`, `StorageBackend_PC`, `StorageBackend_WII`).
  - `Ps2MemoryCard::getFreeBytes()` (adaptado a nuestro soporte `mc0:`/`mc1:` usando `Ps2MemoryCard::port()`), `Ps2SaveStorage::rootFor(Target)` y `Minecraft::switchSaveStorage(...)`.
  - `legacy/GuiImportWorldList` y `legacy/GuiConfirmWorldImport` (con aviso de límite de 8 MB / 7 MB útiles en Memory Card y cambio automático o manual de destino a USB `mass:`), más `GuiFileBrowser` y `FileBrowserPaths` + `ClientPlatformPolicy::storageRoots()` para explorar cualquier carpeta de la USB.
  - Botón **Importar mundo / Import World** solo en PS2 (`#if PLATFORM_PS2`) en `legacy/LegacyPlayGameScreen.cpp`, compartiendo la segunda fila con el Tutorial para no perder filas de mundos visibles. Textos en español e inglés siguiendo el patrón de `LegacyCreateWorldScreen.cpp`.
- **Qué se dejó fuera y por qué:**
  - Todo el diálogo de archivos de PC/SDL3 (`SDL_ShowOpenFileDialog`) y ramas de 3DS/PSP/PC en `GuiImportWorldList` y `GuiFileBrowser`: el encargo pidió solo la parte útil en PS2 y nada de SDL/PC.
  - No se tocó la pantalla de mundos en Xbox (`#if PLATFORM_PS2` en `LegacyPlayGameScreen.cpp`).
- **Cómo probar en PS2 real:**
  1. Copia un mundo Java 1.5.2 (o 1.2.5) comprimido en `.zip` o `.ochworld` (con `level.dat` en la raíz o dentro de una subcarpeta) en la USB dentro de `mass:/APPS/OptiCraft152/impworlds/` (o en `mass:/impworlds/` o en cualquier carpeta de la USB).
  2. Entra en **Jugar / Play Game** → selecciona **Importar mundo** (a la derecha de Jugar Tutorial).
  3. Comprueba que aparece el paquete en la lista (o pulsa **Explorar archivos** → `mass:/` para elegirlo).
  4. Al confirmar: si estás guardando en Memory Card (`mc0:`/`mc1:`) y el mundo ocupa >7 MB o supera el espacio libre, comprueba que aparece el aviso y el selector cambia a **Destino: USB (mass:)**; al importar, el juego cambia automáticamente el almacenamiento activo a USB y el mundo aparece listo para jugar al volver a la lista.

---

## Punto 2 — Teclado y ratón USB en PS2

- **Commit:** `cf12bb09` (`PS2: native USB keyboard and mouse support under IOP lock (from erluza 574be913)`)
- **Compilación `ps2-release`:** OK — `text_bytes=6614968`, `file_bytes=8087928`.
- **IRX empaquetados:** `usbd.irx` (26 241 B), `ps2kbd.irx` (14 853 B) y `ps2mouse.irx` (8 453 B) copiados automáticamente por `POST_BUILD` a `wt-152-ps2/bin/ps2/usb/MCBETA/data/irx/`. *(Nota: `E:\APPS\OptiCraft152\data` no estaba montada durante esta sesión, así que recuerda copiar también `data/irx/usbd.irx`, `ps2kbd.irx` y `ps2mouse.irx` a la USB cuando la conectes).*
- **Qué se trajo:**
  - `src/ps2/input/Ps2UsbInput.h/.cpp` y `Ps2Assets::initComplete()` para que el hilo de arranque cargue `ps2kbd.irx`/`ps2mouse.irx` (y `usbd.irx` solo si aún no está residente) sin competir con la resolución de `data/`. La prioridad del hilo se ajustó a `Ps2ThreadPriority::kMain - 2` (94) para que nunca quede hambriento detrás del bucle vsync del hilo principal (96) y salga en cuanto termina.
  - **Candado IOP (`src/ps2/system/Ps2IopLock.cpp` + `cmake/ps2.cmake` `-Wl,--wrap`)**: envueltas todas las funciones usadas de `libkbd` (`PS2KbdInit`, `PS2KbdRead`, `PS2KbdReadRaw`, `PS2KbdSetReadmode`, `PS2KbdSetBlockingMode`, `PS2KbdFlushBuffer`, `PS2KbdClose`), `libmouse` (`PS2MouseInit`, `PS2MouseRead`, `PS2MouseSetReadMode`, `PS2MouseEnum`, `PS2MouseReset`) y `loadfile` (`SifExecModuleBuffer`, `SifLoadStartModule`) para evitar solapamiento de RPCs SIF con `fio`/`audsrv`/`ps2ips`/`libmc` en consola real.
  - Integración completa: enlace `-lkbd -lmouse`, `Ps2Input`, `Ps2InputMapper` (propiedad último-dispositivo en menús + `requestChat()`/`consumeChatRequest()` para abrir chat con `T`), `SavesPromptPS2` (navegar pantalla de guardado con teclado/ratón), `EntityRenderer` (cámara con ratón USB), `GuiScreen` y `LegacyMenuNavigation` (puntero/hover en menús solo cuando el ratón USB toma el control), y `VirtualKeyboard` (oculta el teclado en pantalla mientras se escribe con teclado físico USB).
  - Stubs `return false` en `InputBackend_XBOX`, `InputBackend_PC` y `InputBackend_WII` para no alterar otras plataformas.
- **Qué se dejó fuera y por qué:**
  - No se sustituyó el combo actual del mando PS2 (`SELECT` → F3, `START` → Escape) por el chord `SELECT+START` de erluza para no cambiar los controles ya acordados del mando; solo se añadió `requestChat()`/`consumeChatRequest()` para la tecla `T` del teclado USB.
  - No se tocaron scripts `.bat`/`.sh` legacy ni `create_ps2_iso.py`.
- **Cómo probar en PS2 real:**
  1. Copia el nuevo `OptiCraft.elf` y los 3 IRX (`usbd.irx`, `ps2kbd.irx`, `ps2mouse.irx`) a `data/irx/` en la USB.
  2. Conecta un teclado USB y/o ratón USB a los puertos USB de la PS2 (si ya usas un puerto para el pendrive, puedes probar con uno a la vez o mediante un hub USB).
  3. En la pantalla de elegir guardado: prueba flechas/A/D/Enter/Esc/Tab (teclado) o rueda/clic izquierdo (ratón).
  4. En menús: mueve el ratón para ver aparecer el cursor y hacer clic en botones; pulsa cualquier botón del mando para comprobar que vuelve al modo cruceta.
  5. En un campo de texto (nombre de mundo, IP de servidor o chat con `T`): escribe con el teclado USB y comprueba que el teclado virtual se oculta automáticamente y los caracteres entran directo, con música/sonido activos para verificar que no hay cuelgues de IOP.
  6. En partida: prueba WASD, Espacio, Shift, E, Q, C, T (chat) y mirar/atacar/colocar/rueda con el ratón USB.

---

## Punto 3 — Distancia de visión ajustable en PS2

- **Commit:** `f4556ecb` (`PS2: runtime adjustable view distance ladder via ViewDistancePolicy (from erluza 574be913)`)
- **Compilación `ps2-release`:** OK — `text_bytes=6616000`, `file_bytes=8089208`.
- **Qué se trajo:**
  - `src/platform/world/ViewDistancePolicy.h/.cpp`: escalera de distancia de visión en tiempo de ejecución para PS2 (escalones de 16 bloques: 1..6 chunks = 16..96 bloques; por defecto sigue en **2 chunks / 32 bloques = 5×5**, idéntico al rendimiento base actual; multijugador limitado a máximo **3 chunks** para no exceder los 32 MB con la caché comprimida de red).
  - En Xbox (`PLATFORM_XBOX`) y resto de plataformas, todas las funciones devuelven exactamente las mismas constantes de compilación de hoy (`min=32`, `max=clamp(PLATFORM_VISIBLE_CHUNK_RADIUS*16, 32, 256)`, `visibleRadius=PLATFORM_VISIBLE_CHUNK_RADIUS`, `visibleDiameter=PLATFORM_VISIBLE_CHUNK_DIAMETER`, `cacheRadius=PLATFORM_CHUNK_CACHE_RADIUS`, `unloadRadius=PLATFORM_CHUNK_UNLOAD_RADIUS`, `applyToWorld` es no-op).
  - Consumidores adaptados: `Ps2CoreTuning.h` (`PS2_VIEW_DISTANCE_MIN/DEFAULT/MAX_RADIUS`, `PS2_MP_MAX_VIEW_DISTANCE_RADIUS`, `PS2_CHUNK_MAP_RESERVE=240`), `GameSettingsBackend_PS2.cpp` (preservando nuestros mapeos 1.5.2 de stick/cruceta/crafteo), `ChunkMemoryPolicy.h`, `Config.cpp`, `GameSettings.cpp`, `GameSettingsPersistence.cpp`, `LegacyOptionSlider.cpp`, `RenderGlobal.cpp`, `EntityRenderer.cpp`, `WorldClient.cpp` y `Minecraft.cpp`.
- **Qué se dejó fuera y por qué:**
  - Nada relevante; se mantuvieron intactos todos los mapeos de mando y `xboxStyleCrafting` de nuestra 1.5.2 en `GameSettingsBackend_PS2.cpp`, así como `PocketOptimizations` en `Config.cpp`.
- **Cómo probar en PS2 real:**
  1. Inicia un mundo en un jugador sin tocar opciones: comprueba que arranca igual que antes en **Distancia de renderizado: 2** (5×5 chunks, mismos FPS y niebla).
  2. Abre **Opciones → Video** y mueve el deslizador de **Distancia de renderizado** desde **1** hasta **6** (pasos de 1 en 1 chunk): verifica que el horizonte, la niebla y los chunks cargados cambian en vivo al instante (especialmente notar 1 vs 2 vs 3 vs 4; vigila RAM en 5–6).
  3. Guarda/sal y vuelve a entrar al juego: comprueba que el valor elegido en `options.txt` se mantiene y no vuelve a 2.
  4. Entra a un servidor multijugador con distancia puesta en 5 o 6 en un jugador: verifica que en multijugador se limita automáticamente a 3 chunks para evitar OOM.
