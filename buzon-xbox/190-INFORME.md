# Informe 190 (agy) — Traductores multi-versión de erluza en 1.5.2 Xbox

- **Árbol y rama:** `wt-agy-escudo`, rama `agy-152-protocolos` (desde `25a6c39b`)
- **Commits creados (5):**
  1. `9d867770` — `xbox(net): add XNet UDP socket, TCP read timeout and mbedTLS CTR for multi-version protocols`
  2. `ac1a6fbc` — `net(proto): port erluza multi-version protocol layer (b1.7.3-26.3 + Bedrock) to 1.5.2 Xbox`
  3. `749e27b3` — `xbox(mp): wire erluza multi-version protocols, unified auto-detect, Era/Version picker and proto RAM logging in 1.5.2`
  4. `fa838745` — `net(proto): 1.5.2 native block/item passthrough (123..158, <=409, 512..923) and safe registry clamping`
  5. `17fcf639` — `xbox(proto): enable AuthJson on Xbox and add non-PS2 offline MicrosoftAccounts stubs`
- **PS2:** no portado en este encargo (solo se conservan los topes `#if PLATFORM_PS2` en `JavaNettyPipeline.cpp` / `RakNetClient.cpp`, `CryptoStreamBuf.{h,cpp}` intacto para PS2 TLS y stub 1 línea `createUdpSocket() -> nullptr` en `JavaNetwork_ps2.cpp`).

---

## 1. Port de los 3 commits de 1.2.5 y convivencia con 1.5.2

- **Red y cripto (`9d867770`):**
  - [mbedtls_config_console.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/cmake/mbedtls/mbedtls_config_console.h#L37-L40): `MBEDTLS_CIPHER_MODE_CFB` ya estaba activo; añadido `MBEDTLS_CIPHER_MODE_CTR` (Bedrock AES-256-CTR).
  - [XboxNetwork.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/xbox/system/XboxNetwork.h#L44-L52), [XboxNetwork.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/xbox/system/XboxNetwork.cpp#L559-L630), [JavaNetwork.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/java/JavaNetwork.h#L23-L48), [JavaNetworkXbox.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/java/JavaNetworkXbox.cpp#L81-L245): UDP XNet (`XboxUdpSocket`) + `setReadTimeout`, preservando `setThreadConnectCancel` y `ConsoleHttp` de 1.5.2.
- **Capa multi-versión sin colisiones con PS2 TLS (`ac1a6fbc`, `17fcf639`):**
  - En 1.5.2 ya existían `CryptoStreamBuf.{h,cpp}` (acoplados a `EncryptionAdapter340` en PS2), `MicrosoftAccount.{h,cpp}` y `AuthJson.{h,cpp}`.
  - El envoltorio de flujo de `EncryptionAdapter_189` se puso en [CryptoStreamBuf189.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/CryptoStreamBuf189.h) / [CryptoStreamBuf189.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/CryptoStreamBuf189.cpp) para no tocar ni colisionar con PS2 TLS.
  - [AuthJson.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/AuthJson.cpp#L1-L7): quitado `#if PLATFORM_PS2` para que `ProtocolTranslator189` y `ProtocolAdapterFactory` parsen SLP JSON en Xbox.
  - [MicrosoftAccount.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/MicrosoftAccount.cpp#L713-L737): rama `#else` con stubs offline para plataformas no-PS2 (sin tocar la rama `#if PLATFORM_PS2`).
- **Integración MP, AdminModeMod y 1.12.2 (`749e27b3`):**
  - [NetworkManager.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/NetworkManager.cpp#L118-L250): protocolo `29` nativo sin cambios; `340` sigue entrando por `Translator340Connection` (conserva ventana comprimida de chunks en 64 MB, `AdminModeMod` `localOpLevel()` y PS2 TLS); resto de protocolos (`b1.7.3–1.6.4`, `1.7.x`, `1.8.9`, `1.9–1.12.1`, `1.13–26.3`, Bedrock UDP) entran por `protocol::createProtocolAdapter(...)`.
  - [ThreadConnectToServer.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/ThreadConnectToServer.cpp#L110-L165): mantiene `XboxConnectCancelScope` y refresco pre-connect PS2; añade autodetección unificada (`pollServerUnified` + fallback Bedrock UDP 19132).
  - [GuiMultiplayer.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/GuiMultiplayer.cpp#L433-L885): mantiene `GuiMicrosoftLogin` y actualiza `playerNamesRevision` (para `GuiPlayerList`), además de guardar `detectedVersion` y mostrar `[badge]` en el MOTD.
  - [GuiScreenAddServer.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/GuiScreenAddServer.cpp#L45-L240): selector doble `Era` + `Versión` navegable con mando.

---

## 2. Passthrough de IDs 1.5.2 + protección de registro (`fa838745`)

- **Hook global `protocol::g_nativeBlockExists`:** declarado en [PreFlatteningMappings.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/protocol/PreFlatteningMappings.h#L23-L29) e instalado automáticamente al arranque desde [JavaNettyPipeline.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/protocol/JavaNettyPipeline.cpp#L395-L426) y [ProtocolTranslator189IO.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/ProtocolTranslator189IO.cpp#L36-L45) consultando `Block::blocksList[id] != nullptr` (`BLOCK_REGISTRY_SIZE = 1024`).
- **Passthrough activo en los 3 adaptadores (`PreNettyLegacyAdapter` `39/51/61/78`, `PreFlatteningAdapter` y `ProtocolTranslator189`):** todos pasan por `mapPreFlatteningBlock` y `mapPreFlatteningItemToNative` en [PreFlatteningMappings.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/protocol/PreFlatteningMappings.cpp#L725-L865) (y [ProtocolTranslator189.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/ProtocolTranslator189.cpp#L940-L995) ya enruta todos los `srcId`, incluidos `>= 256`, por `mapPreFlatteningBlock`):
  - **Bloques 1.5.2 (`123..158`):** passthrough directo si existen en `Block::blocksList` (con guarda para botón de madera `143` en suelo/techo `(meta & 7) == 0 || 5 -> aire`, igual que `ProtocolTranslator340.cpp:854`).
  - **Bloques `NewFeatures` (`512..923`):** passthrough directo si existen en `Block::blocksList`.
  - **Ítems 1.5.2 (`123..158`, `256..409`, discos `2256..2267`, `NewFeatures 512..923`):** passthrough directo en ambos sentidos (`mapPreFlatteningItemToNative` y `mapNativeItemToPreFlattening`) si existen en `Item::itemsList`.
- **Dos bugs críticos de tablas de erluza prevenidos en 1.5.2:**
  1. `kPreFlatteningBlocks` y los `.ocproto` de erluza (medido en `java_769.ocproto`: `max_id = 2240`, `4.835` estados `> 255`, `915` estados `> 1023`) emiten IDs `NewFeatures` de erluza (`239..254`, `300..343`, `2000..2240`) que están fuera de `Block::blocksList[1024]` o en `nullptr` en 1.5.2 (donde `NewFeatures` está en `512..923`). Tanto `mapPreFlatteningBlock` (con `fallbackUnregisteredBlock` a bloques reales 1.5.2: lana por color para terracota/hormigón, cristal, piedra, etc.) como [OcProtoTable.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/protocol/OcProtoTable.cpp#L329-L380) validan contra `g_nativeBlockExists` para que nunca se emita un ID no registrado.
  2. En `kItemToNative`, erluza remapeaba camas `355:dmg` a `2256..2271`, que en 1.5.2 son los **discos de música** (`2256..2267`). Ahora `355` pasa como `{355, 0}` y se bloquea cualquier remapeo no-disco hacia `2256..2267`.

---

## 3. Dónde van las `.ocproto` y cómo se suben en 1.5.2

- **Qué son:** 27 ficheros (`java_393.ocproto`..`java_777.ocproto` + `bedrock.ocproto`), total **`1.562.988` B (`1,49 MiB`)**, necesarios solo para servidores **Java 1.13–26.3 y Bedrock** (1.2.5–1.12.2 no las usan).
- **En el ISO (ambos modos):** [cmake/xbox.cmake](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/cmake/xbox.cmake#L329-L360) copia `resources/proto/` a `iso/data/resources/proto/` tanto si se compila con `data/` suelto como si `XBOX_ASSETS_PAK` está activo. Verificado: 27 ficheros presentes en `bin/xbox/iso/data/resources/proto/` y `bin/xbox-exp/iso/data/resources/proto/`.
- **Orden de búsqueda en tiempo de ejecución ([OcProtoTable.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/protocol/OcProtoTable.cpp#L115-L300)):**
  1. `D:/proto.pak` y `D:/data/resources/proto/proto.pak`
  2. `D:/assets.pak` bajo clave `resources/proto/<fichero>.ocproto` (vía `PlatformResources::resolveExisting`)
  3. `D:/data/resources/proto/<fichero>.ocproto` (sueltos en disco/carpeta del lanzador)
- **Recomendación para subir a la Xbox:**
  - **Opción recomendada (rápida, 1,49 MB por FTP, sin tocar el `assets.pak` de 154 MB):** subir la carpeta `wt-agy-escudo\resources\proto\` a `data/resources/proto/` dentro de la carpeta del juego en la Xbox (junto a `assets.pak` y los `.xbe`). `OcProtoTable.cpp` los carga automáticamente de `D:/data/resources/proto/`.
  - **Opción alternativa (todo dentro de `assets.pak`):** cuando se regenere `assets.pak` (y tras pasar `scripts/chococraft/patch_pak.py`), pasar también un overlay con `resources/proto/` usando `scripts/chococraft/patch_pak.py --input assets.pak --overlay <carpeta_con_resources/proto> --output assets_new.pak` (el script ya incluye cualquier ruta `resources/...`).

---

## 4. Compilación, tamaño `.xbe`, RAM y pruebas locales

### Compilación (`BUILD.lock`, `Set-DepsCodepage` -> UTF-8 `65001` en este árbol)
| Preset | Estado | Avisos en código nuevo | `default.xbe` antes | `default.xbe` después | Delta `.xbe` | `.ocproto` en ISO |
|---|---|---|---|---|---|---|
| `xbox-release` | **0 errores** | 0 | `7.208.960` B (`7.040 KB`) | `7.589.888` B (`7.412 KB`) | **`+380.928` B (`+372 KB`)** | 27 (`1,49 MiB`) |
| `xbox-release-exp` | **0 errores** | 0 | `7.225.344` B (`7.056 KB`) | `7.606.272` B (`7.428 KB`) | **`+380.928` B (`+372 KB`)** | 27 (`1,49 MiB`) |

### RAM (`free KB`)
- **Estático:** `+372 KB` en `.xbe`.
- **Dinámico acotado en Xbox 64 MB:** pilas de red `96 KB × 2`, tope Netty `2 MiB` frame / `4 MiB` descomprimido, 1.8.9 inflate `4 MiB`, RakNet split `1 MiB`, `.ocproto` bajo demanda `20–82 KB` (Java 1.13–26.3) o `214 KB` (Bedrock), descargada al desconectar. Para `340` (1.12.2) sigue activa la ventana comprimida de `Translator340Connection` (`radius 5 -> 2` si `< 9 MB` libres).
- **Telemetría en consola (`MC_LOG_LEVEL=1` ya activo en 1.5.2):** [NetworkManager.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/NetworkManager.cpp#L132-L212) imprime `MC_LOG_INFO("proto", "connect start: ... freeRamKb=%ld")`, `"connect ready: ... freeRamKb=%ld deltaKb=%ld"` y `"disconnect: ... rxBytes=%u txBytes=%u freeRamKb=%ld"` usando `platformHeapFreeKb()`. Sin consola/xemu en esta sesión, los valores reales de `freeRamKb` antes/después saldrán directamente en `xbox-net.log` al conectar desde la Xbox.

### Pruebas locales con probe (OpenJDK 8 de `servidor-1.2.5\jre8`)
- **`servidor-1.2.5` (`127.0.0.1:25565`):** ping `0xFE` `24 ms` (`OptiCraft Xbox§0§8`); `protocol_probe.py` `rc=0`, login en `136 ms`, `49` PreChunk, `8` MapChunk (`0,04 MiB`), 0 errores.
- **`servidor-1.12.2` (Paper 1.12.2, `127.0.0.1:25566`):** SLP Netty `6 ms` (`protocol=340`, `0/10`); login + compresión `256` + `JoinGame` (`eid=53`, `pos=(61.5, 70.0, 48.5)`) + `169` chunks (`452.772` B), 28 tipos de paquete, 0 errores.
