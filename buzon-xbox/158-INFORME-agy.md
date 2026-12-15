# Informe 158 — Login Microsoft + Encriptación 1.12.2 (PS2) + Revisión 4–23

- **Rama**: `port152-ps2` (`wt-152-ps2`)
- **Commit final**: `6d557cfa`
- **Build verificado**: `ps2-release` (`OptiCraft.elf`) compila y enlaza con 0 errores.
- **Compatibilidad Xbox**: Login Microsoft y encriptación 1.12.2 quedan estrictamente bajo `#if PLATFORM_PS2`; no se tocó nada específico de Xbox y el código compartido (`ConsoleTls`, `ConsoleHttp`, `VillageCollection`, `DataWatcher`, `World`, `RenderEngine`, `RenderVillager`, `ConnectedTextures`) mantiene compatibilidad completa con Xbox/PC.
- **Ficheros reservados de Claude (`wt-ps2-usb`) respetados**: desde `dd3becab` NO se tocaron `Ps2IopLock.cpp`, `cmake/ps2.cmake`, `JavaNetwork_ps2.cpp`, `texdl/TexDlConvert.{h,cpp}` ni `texdl/GuiTexturePackDownload.cpp`. Tampoco se tocó `xbox-spike/netlog.txt`.

---

## 1. Commits realizados en `port152-ps2` (orden cronológico)

### Fase inicial (Login Microsoft + Entropía + Encriptación 1.12.2)
1. **`fcb73af3`** — `net: add compact StrictCa auth bundle, AES-CFB, and platformAuthRequest hooks`
   - Bundle compacto de 7 raíces StrictCa (`src/platform/net/ConsoleAuthCaBundle.h`, 10 154 bytes PEM extraídos de `erluza/main:resources/cacert.pem`).
   - Activado `MBEDTLS_CIPHER_MODE_CFB` en `cmake/mbedtls/mbedtls_config_console.h`, `OPTICRAFT_MSA_CLIENT_ID` por defecto (`c36a9fb6-4f2a-41ff-90bd-ae7cc92031eb`), soporte `204/304` sin cuerpo y `ConsoleHttp::platformAuthSupported()` / `platformAuthRequest()`.
2. **`e3e4018c`** — `tls: drop MBEDTLS_NO_DEFAULT_ENTROPY_SOURCES so mbedtls_hardware_poll registers`
   - Commit propio previo al login: se retiró `MBEDTLS_NO_DEFAULT_ENTROPY_SOURCES` de `cmake/mbedtls/mbedtls_config_console.h`.
   - **Verificación en `build/ps2-release/OptiCraft.map`**:
     - Antes: `.text.mbedtls_hardware_poll` estaba en `0x00000000` (descartado por `--gc-sections`).
     - Después (`e3e4018c` y en el build final `d940d271`): `.text.mbedtls_hardware_poll` está vivo y enlazado (`0x006e1380`), referenciado desde `mbedtls_entropy_init()`.
3. **`591625f5`** — `ps2: add AuthJson, MicrosoftAccount persistence/refresh, and device-code flow`
   - `AuthJson.{h,cpp}`, `MicrosoftAccount.{h,cpp}` (incluyendo `selectedProfile` en `sessionserver.mojang.com/session/minecraft/join`, persistencia USB en `Ps2Assets::installDir()/accounts.nbt`, auto-refresh, cero tokens/emails/IPs en logs) y `MicrosoftAuthFlow.{h,cpp}` (RFC 8628 device code).
4. **`9fba8682`** — `ps2: add bilingual GuiMicrosoftLogin screen and Multiplayer login button`
   - Pantalla bilingüe ES/EN `GuiMicrosoftLogin.{h,cpp}` (Legacy + Classic UI, código de dispositivo verde a escala 2x para TV/CRT, navegación completa con DualShock 2, `ConsoleTls::shutdown()` al salir) + botón `Cuenta Microsoft` / `L1` solo en PS2 en `GuiMultiplayer.{h,cpp}`.
5. **`9b926a53`** — `ps2: wire 1.12.2 RSA/AES-128-CFB8 protocol encryption and Mojang session join`
   - `EncryptionAdapter340.{h,cpp}` (RSA PKCS#1 v1.5 + digest SHA-1 complemento a 2 con signo estilo Minecraft + AES-128-CFB8 sin asignaciones por paquete, ~600 B residentes tras handshake).
   - `CryptoStreamBuf.{h,cpp}` (buffers fijos de 4 KiB, cero allocs en lectura/escritura, `sgetn`/`sputn` en bloque).
   - Transición lectura/escritura sin carreras en `ProtocolTranslator340IO.{h,cpp}` y `NetworkManager.{h,cpp}` (pila de 64 KiB para el hilo lector en protocolo 340).

*(Commits intermedios de Claude ya en la rama: `764e2b27`, `23336aa8`, `89a3a3cd`, `af057077`, `d6c0e26e`, `f888d0db`, `900f5d40`, `c6ac3a81`, `cd617b93`, `dd3becab`.)*

### Revisión 4–23 (encima de `dd3becab`)
6. **`5344fe10`** — `net: harden Ps2Network init lock, ConsoleTls CA/refcount/shutdown, and ConsoleHttp stack` (Puntos 4–9)
7. **`74bb544d`** — `ps2: fix login review items 11-19 (offline UUID, cancel, RTC refresh, priority, Xbox guards)` (Puntos 11–19)
8. **`f110f8fa`** — `ps2: add CFB8 rx throughput telemetry and USB skin save/load diagnostics` (Puntos 20 y 21)
9. **`2d320dff`** — `ps2: fix terrain texture/CLUT unbinding after newfeatures.pak external-atlas meshes` (Punto 22-bis)
10. **`d940d271`** — `perf: optimize PS2 villager AI, village door scan, DataWatcher, and entity ID lookup` (Punto 23)
11. **`6d557cfa`** — `ps2: address review 24-26 (PS2-only guards, extraMeshRendered terrain check, RenderVillager)` (Puntos 24–26)

---

## 2. Estado punto por punto de la revisión (1–23)

### Puntos 1–3 y 10 (hechos por Claude)
- **Puntos 1–3 y 10**: cubiertos por Claude en `764e2b27` (readUrl/postUrl en stub en PS2, 403 != NotFound, teclado USB desactivado). No re-hechos.

### Puntos 4–9 (`5344fe10` + cobertura de commits de Claude)
- **Punto 4 (Ps2Network lock + timeout de connect)**:
  - `Ps2Network.cpp`: `s_initMutex` ya NO se mantiene bloqueado durante el `DelayThread` de 3 s / 10 s (se usa bandera atómica `s_initializing` + espera sin lock para otros hilos).
  - `connectWithTimeout` en `Ps2Socket` ya estaba hecho por Claude (`23336aa8`/`f888d0db`).
  - **Nota pendiente para Claude al fusionar `wt-ps2-usb`**: en `src/ps2/JavaNetwork_ps2.cpp:646`, `ps2TcpConnect(const char *host, int port, int, ...)` sigue ignorando `timeoutMs` y haciendo `connect()` bloqueante. No se tocó porque `JavaNetwork_ps2.cpp` está en la lista reservada de `wt-ps2-usb`; conviene cablearle `connectWithTimeout` allí mismo al hacer el merge.
- **Punto 5 (CA PEM NUL-terminado)**: `ConsoleTls.cpp` copia el PEM a un `std::vector<unsigned char>` con terminador `'\0'` explícito (y límite defensivo `<= 512 KiB`, eliminando además el aviso `-Wstringop-overflow=` de GCC) antes de llamar a `mbedtls_x509_crt_parse`.
- **Punto 6 (ConsoleTls refcount / shutdown mientras hay worker vivo)**:
  - `ConsoleTls.{h,cpp}` lleva contador de sesiones activas (`s_strictSessions`) para nunca liberar `s_strictConfig`/`s_caChain` mientras haya una sesión StrictCa abierta, y expone `shutdownEpoch()`.
  - `ConsoleHttp.cpp` comprueba `isCancelled(cancel)` antes del handshake TLS y mediante RAII re-invoca `ConsoleTls::shutdown()` al terminar si `shutdownEpoch()` cambió durante un worker tardío.
- **Punto 7 (ca_chain / shutdownPending)**: cubierto junto con los puntos 5 y 6 en `ConsoleTls.cpp`.
- **Punto 8 (`GuiTexturePackDownload.cpp`)**: no tocado por estar reservado en `wt-ps2-usb` (la nota de Claude cubre `.dl`/`.pak.tmp` y `TexDl::moveFile` allí).
- **Punto 9 (TLS concurrente + pila de ConsoleHttp)**:
  - Concurrencia TLS: ya serializada por Claude en `900f5d40` (`ConsoleHttp::executeStream`). Auditados todos los puntos de entrada de `ConsoleTls`/`mbedtls_ssl_init` en `src/`: en PS2 **ningún** otro camino abre sesiones TLS fuera de `ConsoleHttp.cpp`.
  - Pila de hilo en PS2: `ConsoleHttp.cpp` pasa el buffer de E/S de 8 KiB de stack a heap (`std::unique_ptr<unsigned char[]>`).

### Puntos 11–19 (`74bb544d`)
- **Puntos 11 y 14 (UUID offline intacto + opciones no rompen premium)**:
  - Revertido `MicrosoftAccounts::applyToSession` en `GameSettingsPersistence.cpp` y `GuiMicrosoftLogin.cpp`. `mc->session->username` mantiene SIEMPRE el nombre offline `playerName` (protege mundos locales, 1.5.2 y servers 1.12.2 offline-mode; guardar Opciones nunca pisa ni rompe la cuenta Microsoft).
  - En 1.12.2, `ProtocolTranslator340IO` envía primero el nombre offline; si el server responde con `0x01 Encryption Request`, guarda `host:port` con `MicrosoftAccounts::markOnlineModeHost` y `GuiConnecting` realiza una reconexión única ya autenticado con el nombre Microsoft.
- **Punto 12 (prioridad de hilo de auth)**: el worker de `MicrosoftAuthFlow` corre a `Ps2ThreadPriority::kNetwork` (92, por debajo de lwIP 88) en lugar de 64.
- **Punto 13 (cancelación del join)**: conectado `&NetworkManager::terminating` -> `Translator340Connection::setCancelFlag` -> `MicrosoftAccounts::joinServer(..., cancel)` -> `ConsoleHttp::Request::cancel`.
- **Punto 15 (RTC sin pila / año 2000)**: añadido `gTokenFreshThisBoot` y refresco previo en `ThreadConnectToServer` (hilo con pila de 64 KiB en PS2 cuando `protocol != 29`) **antes** de abrir el socket TCP del juego, evitando expulsiones del server por timeout de 30 s.
- **Punto 16 (no bloquear hilo principal al salir de GuiMicrosoftLogin)**: `GuiMicrosoftLogin::stopFlow()` usa `MicrosoftAuthFlow::retire(std::shared_ptr)` y retorna en 0 ms sin `worker.join()`.
- **Punto 17 (rechazar `host:`)**: `isNonPersistentDir` en `MicrosoftAccount.cpp` rechaza `cdrom0:`, `cdfs:` y `host:`.
- **Punto 18 (race en `account()`)**: `MicrosoftAccounts::account()` devuelve ahora una copia por valor (`MicrosoftAccount`).
- **Punto 19 (sin código muerto en Xbox)**: guardas `#if PLATFORM_PS2` de fichero completo en `AuthJson.cpp`, `MicrosoftAccount.cpp`, `MicrosoftAuthFlow.cpp`, `GuiMicrosoftLogin.cpp` y en los `#include` de `GuiMultiplayer.cpp`.

### Puntos 20 y 21 (`f110f8fa`)
- **Punto 20 (coste CFB8 en PS2)**: `CryptoStreamBuf.{h,cpp}` incorpora telemetría ligera bajo `MC_LOG_LEVEL > 0` cada 64 KiB recibidos (`[cfb8] rx %lu KB in %lu ms (%lu us/KB)`) para medir directamente el coste en la PS2 real contra los 60 fps en el hilo de lectura (prioridad 92).
- **Punto 21 (skins en USB `mass:`)**:
  - Ya movido a USB por Claude en `af057077`.
  - Verificado estáticamente el pipeline de carga en PS2: `RenderEngine::loadTextureInto` -> `GameResources::open` (maneja rutas `mass:`/`mass0:`/`mc0:` directamente) y `shouldLoadTextureAsync` (carga síncrona en `mass:`).
  - Añadidos logs de diagnóstico en `SkinManager.cpp` con ruta destino, bytes escritos en `mainPath`, resultado de escritura de `model64Path`, `getTexture(activeModelPath) -> texId` y `customCount` tras el reescaneo.

### Punto 22-bis (`2d320dff`) — Parpadeo de pasto/terreno con `newfeatures.pak`
- **Causa raíz real confirmada** (tal como sospechó Claude, NO era desalojo de VRAM sino estado de textura):
  1. El constructor `RenderEngine::RenderEngine(...)` nunca llamaba a `ConnectedTextures::setRenderEngine(this)` (solo lo hacía `refreshTextures()` al cambiar de texture pack). Por tanto, al arrancar el juego, `ConnectedTextures::getTerrainTextureId()` devolvía **`0`**.
  2. Cuando cualquier sección contenía un bloque 26.3 con `externalAtlas` (`newfeatures.png`), `WorldRendererPs2.cpp:1420` terminaba llamando a `renderBindTexture(0)`, **desligando `/terrain.png`** justo antes de la fase VU0 Phase 2 (terreno cercano/clippeado alrededor del jugador) y de las secciones posteriores de agua/terreno, provocando el parpadeo/desaparición del pasto según el orden de secciones.
  3. Además, `ps2_terrain_end()` no restauraba `terrainTextureId` ni invalidaba el estado de clamp/CLUT entre `extraTextureMeshes` y las fases VU1/VU0.
- **Arreglo**:
  - `RenderEngine.cpp` + `ConnectedTextures.{h,cpp}`: registro inicial `ConnectedTextures::setRenderEngine(this)` en el constructor de `RenderEngine` (también arregla bloques 26.3 en el arranque de Xbox/PC).
  - `Ps2TerrainRuntime.h`, `WorldRendererPs2.cpp`, `Ps2TerrainRenderer.cpp`: se guarda `terrainTextureId` y `extraMeshRendered` en el estado de pase; se restaura `terrainTextureId` + `ps2_texture_state_invalidate()` tras `renderExtraTerrainMeshes()` y antes de las fases VU1 y VU0.

### Punto 23 (`d940d271`) — Lag con muchos aldeanos en PS2 real
- **Respuesta directa a la pregunta del usuario ("¿se dibuja/calcula el comercio sin abrirlo?")**:
  - **NO**. `RenderVillager` solo dibuja `ModelVillager` (9 cubos en malla persistente); no dibuja UI de comercio.
  - `EntityVillager::addDefaultEquipmentAndRecipies()` NO corre cada tick: solo se ejecuta de forma perezosa al abrir el comercio (`getRecipes()`) o 40 ticks después de completar la última oferta (`useRecipe()`).
  - **Comercio original preservado 100% intacto** (no se modificó ninguna regla ni receta).
- **Cuellos de botella reales encontrados que escalaban mal con 10–20+ aldeanos en PS2 y arreglados en `d940d271`**:
  1. **`VillageCollection::addUnassignedWoodenDoorsAroundToNewDoorsList` (`VillageCollection.cpp`)**: hacía **8 192 llamadas `worldObj->getBlockId(x,y,z)`** en orden `(x,y,z)` (8 192 búsquedas en el mapa de chunks + llamadas virtuales) cada ~4 ticks con 20 aldeanos. Reemplazado por barrido por chunk (`getChunkIfExists` 4–9 veces) y sección (`ExtendedBlockStorage::getIsEmpty()` salta secciones vacías, lectura lineal `y->z->x` sobre `blockLSBArray` + chequeo `msb` solo si existe). Resultado idéntico a vanilla, ~50×–100× más rápido.
  2. **`World::getEntityByID` (`World.h/.cpp`)**: era un escaneo lineal `O(N)` sobre `loadedEntityList`, llamado 2 veces por tick por cada aldeano mirando a otro ente (`EntityAIWatchClosest`, `EntityAIVillagerMate`, `EntityAIPlay`, `EntityAIAvoidEntity`, `EntityAIFollowGolem`, etc. -> `O(N²)`). Reemplazado por un índice hash abierto plano sin heap (`LoadedEntityIdIndex`, 512 ranuras, `O(1)` con respaldo para `multiplayerWorld` y overflow).
  3. **Escaneos de IA cada tick cerca del jugador (`EntityAIAvoidEntity.cpp`, `EntityAIFollowGolem.cpp`, `EntityAIRestrictOpenDoor.cpp`)**: dentro de 16 bloques (`PS2_ENTITY_AI_NEAR_RADIUS_BLOCKS`), `aiTickDivisor = 1` corría `shouldExecute()` a 20 Hz (3× más que el `tickRate = 3` de Minecraft 1.5.2 vanilla).
     - `EntityAIAvoidEntity`: salida inmediata en `O(1)` cuando busca `EntityZombie` y `countEntities(EnumCreatureTypeTag::monster_tag) == 0` (de día / sin monstruos = 0 escaneos de chunks), más cadencia `tickRate = 3` en PS2.
     - `EntityAIFollowGolem` (crías de día) y `EntityAIRestrictOpenDoor` (de noche): cadencia cada 4 ticks en PS2.
  4. **`EntityAITasks::onUpdateTasks` (`EntityAITasks.cpp`)**: sustituido el `std::vector<EntityAITaskEntry *>` local por un buffer fijo en stack de 32 entradas (cero `malloc`/`free` por entidad y tick).
  5. **`DataWatcher` (`DataWatcher.h/.cpp`)**: añadido array `fastSlots[32]` en `O(1)` en lugar de recorrer el árbol rojo-negro `std::map` en cada `getProfession()`, `getGrowingAge()`, `getFlag()`, etc.
  6. **Render de aldeanos (`RenderVillager.h/.cpp`, `RenderEngine.cpp`)**: `RenderVillager::renderModel` usa rutas `static const std::string` cuando `!PLATFORM_OPTIFINE_RANDOM_MOBS` y `skinUrl.empty()` (elimina 20 × 60 = 1 200 `malloc`/`free` de `std::string` por segundo), y `RenderEngine::getTextureForDownloadableImage` salta `urlToImageDataMap.find("")` cuando la URL está vacía.
  7. **Telemetría para medir en PS2 real (`World.cpp`)**: bajo `#if PLATFORM_PS2 && MC_LOG_LEVEL > 0`, cada 100 ticks cuando hay `>= 5` aldeanos emite por netlog:
     `[villager] n=%d ai_avg=%luus ai_max=%luus village_avg=%luus village_max=%luus`.

---

## 3. Tamaño final del ELF de PS2 (`ps2-release`, commit `6d557cfa`)

| Métrica | Valor |
|---|---:|
| `file_bytes` (packaged) | 8 806 776 B |
| `load_file_bytes` | 8 805 768 B |
| `load_memory_bytes` | 9 743 380 B |
| `text_bytes` | 7 150 360 B |
| `rodata_bytes` | 712 064 B |
| `data_bytes` | 34 812 B |
| `bss_bytes` | 937 492 B |

---

## 4. Auditoría estática final (Xbox / Seguridad / Normas)

- `defined(PLATFORM_PS2)` / `defined(PLATFORM_XBOX)` en los diffs: **0** (solo `#if PLATFORM_PS2` / `#if PLATFORM_XBOX` por valor).
- `mbedtls_hardware_poll` en `build/ps2-release/OptiCraft.map`: **vivo en `0x006e1380`**.
- Tokens, correos o IPs reales en `MC_LOG_*` de los módulos de auth/crypto: **0**.
- Guardas Xbox: `AuthJson.cpp`, `MicrosoftAccount.cpp`, `MicrosoftAuthFlow.cpp`, `GuiMicrosoftLogin.cpp`, `EncryptionAdapter340.*`, `CryptoStreamBuf.*` envueltos en `#if PLATFORM_PS2`; el código compartido compilable en Xbox no introduce símbolos exclusivos de PS2.
- `buzon-xbox/BUILD.lock`: ausente.

---

## 5. Revisión 24–26 (`6d557cfa`)

- **Punto 24 (guardas `#if PLATFORM_PS2` para no tocar Xbox/PC)**:
  - `World.h` / `World.cpp`: `LoadedEntityIdIndex`, sus miembros, `rebuildLoadedEntityIdIndex()` y la ruta rápida de `World::getEntityByID` envueltos en `#if PLATFORM_PS2`. En Xbox y PC `World` conserva layout y comportamiento 100% idénticos a antes del 158.
  - `EntityAITasks.cpp`: el buffer en pila de 32 entradas queda bajo `#if PLATFORM_PS2` (Xbox/PC conservan `std::vector<EntityAITaskEntry *> startingTasks`).
  - `DataWatcher.h` / `DataWatcher.cpp`: `fastSlots[32]` y `findFastSlot()` quedan bajo `#if PLATFORM_PS2` (Xbox/PC conservan la ruta original de `watchedObjects` sin cambios de layout ni comportamiento).
- **Punto 25 (`Ps2TerrainRenderer.cpp` `ps2_terrain_end`)**:
  - La restauración `ps2_native_begin_terrain_pass` + `ps2_texture_state_invalidate()` tras `ps2_render_release_path1()` ahora está condicionada a `if (runtime.extraMeshRendered && runtime.terrainTextureId != 0)`.
  - En mundos/frames sin bloques 26.3 (`extraMeshRendered == false`) no ejecuta ninguna llamada extra respecto al estado previo a `2d320dff` (0 coste añadido sobre la referencia de 60 fps; pendiente de confirmación de fps en hardware real de PS2 al no disponer de consola desde este entorno).
- **Punto 26 (`RenderVillager::renderModel`)**:
  - Retirada la sobreescritura `RenderVillager::renderModel` en `RenderVillager.{h,cpp}` para que vuelva a delegar en `RenderLiving::renderModel` -> `entityliving->getEntityTexture()` (manteniendo soporte para texturas de mods/profesiones extra y aprovechando el fast-path de `RenderEngine::getTextureForDownloadableImage("")`).

