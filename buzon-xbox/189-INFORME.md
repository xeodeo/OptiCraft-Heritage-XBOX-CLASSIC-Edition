# Informe 189 (agy) — Traductores multi-versión de erluza (1.2.5 Xbox + análisis 1.5.2)

- **Árbol y rama:** `wt-agy-125` (`agy-125-protocolos`), desde `03f7cec0`
- **Origen auditado:** `erluza/main` commit `8087fd86` (no hubo commits posteriores en la capa de protocolo hasta `5692302d`)
- **Commits creados:**
  1. `439fe5f4` — `xbox(net): add XNet UDP socket, TCP read timeout and mbedTLS CFB/CTR for multi-version protocols`
  2. `56785144` — `net(proto): import erluza multi-version protocol layer (b1.7.3-26.3 + Bedrock) with Xbox guards`
  3. `b24711a2` — `xbox(mp): wire erluza multi-version protocols, unified auto-detect, Era/Version picker and proto RAM logging`
- **1.5.2 (`wt-build-152`, `wt-agy-escudo`, `wt-152-ps2`):** sin tocar (solo lectura para la Fase 3).

---

## Fase 1 — Auditoría de la capa de erluza (`8087fd86`)

### 1.1 Inventario y madurez por familia (39 ficheros C++, 19.287 líneas, 578 KB + 27 tablas `.ocproto`)

| Familia / Adaptador | Ficheros principales | Protocolos | Madurez real en código | Huecos detectados |
|---|---|---|---|---|
| **Nativo 1.2.5** | bypass directo en `NetworkManager` | `29` | **Completa** | Ninguno (sin adaptador) |
| **Pre-Netty Legacy** | `PreNettyLegacyAdapter.cpp` (1.372 L) | `14, 17, 22, 23, 28, 39, 51, 61, 78` (b1.7.3–1.6.4) | **Muy completa** (32 tipos S2C, chunks Pre-Anvil + Anvil + `MapChunkBulk`, ventanas, entidades, chat, dig/place, cifrado `0xFD`/`0xFC`) | En 1.3–1.6 offline (`serverId == "-"`) el cifrado sí funciona; online-mode requiere MSA (no en consola) |
| **Java 1.8.9** | `ProtocolTranslator189.cpp` (3.693 L) + `ProtocolTranslator189IO.cpp` (646 L) | `47` | **Más madura** (chunks, entidades, inventario, carteles, explosiones, partículas, stats, compresión, AES-128-CFB8) | Sin ventana comprimida de chunks en RAM (a diferencia de `ProtocolTranslator340`) |
| **Pre-Flattening Netty** | `PreFlatteningAdapter.cpp` (2.286 L) + `PreFlatteningMappings.cpp` (788 L) | `4, 5` (1.7.x) y `107..340` (1.9–1.12.2) | **Jugable / completa** (`handlePlay17`/`19`, secciones con paleta, teleport confirm, mano secundaria, entidades, ventanas, dig/place) | Sin ventana comprimida de chunks (por eso en Xbox `340` se mantiene con `Translator340Connection`) |
| **Modern Java** | `ModernJavaAdapter.cpp` (2.269 L) + `java_*.ocproto` (26 tablas) | `393..777` (1.13–26.3) | **Parcial / juego básico** (handshake, login offline UUID v3, fase Configuration 1.20.2+, chunks con paleta recortando Y `-64..319` a `0..255`, jugadores/mobs básicos `20/24/29`, ventanas `100..105`, chat, movimiento, dig/place) | Faltan entidades/proyectiles/metadatos avanzados; Data Components 1.20.5+ se saltan en modo best-effort; chat sin firma en 1.19+; requiere tablas `.ocproto` (sin ellas todo bloque cae a piedra `id=1`) |
| **Bedrock Edition** | `BedrockAdapter.cpp` (1.056 L) + `RakNetClient.cpp` (718 L) + `BedrockCrypto.cpp` (405 L) + `bedrock.ocproto` | `100000` (Auto UDP), `102193` (1.26.x) | **Experimental / muy parcial** (RakNet UDP ping + conexión + split reassembly, zlib/Snappy, ECDH P-384 + AES-256-CFB8/CTR, login offline, StartGame, sub-chunks básicos, chat, salud, respawn, `PlayerAuthInput`) | **Sin entidades** (jugadores/mobs/items), **sin inventario/ventanas**, **sin dig/place completo**, **sin Xbox Live auth** (solo servidores offline) |

### 1.2 Dependencias, hilos, red y cifrado
- **Hilos extra:** **0**. Todos los adaptadores corren síncronamente en los 2 hilos ya existentes de `NetworkManager` (`platformReadThread` / `platformWriteThread`).
- **UDP (Bedrock):** requiere `JavaNetwork::UdpSocket` + `createUdpSocket()` (no existía en `wt-agy-125`; añadido sobre XNet `SOCK_DGRAM` en `XboxNetwork.cpp`).
- **Timeout por lectura TCP:** `Socket::setReadTimeout(int timeoutMs)` (usado en `ProtocolAdapterFactory.cpp` para sondeo rápido sin colgar `pollServerUnified`; añadido sobre `XboxNetwork::tcpRecvTimeout`).
- **Compresión:**
  - `zlib`: ya incluido en `cmake/xbox.cmake:120`.
  - `Snappy`: cabecera autocontenida `protocol/SnappyCodec.h` (105 líneas, sin dependencias).
- **Cifrado (`mbedtls`):** ya incluido en `cmake/xbox.cmake:124` con `mbedtls_hardware_poll` en `src/xbox/system/XboxTls.cpp:21`. Faltaban únicamente dos defines en `src/xbox/system/mbedtls_config.h`: `MBEDTLS_CIPHER_MODE_CFB` (AES-128/256-CFB8) y `MBEDTLS_CIPHER_MODE_CTR` (AES-256-CTR Bedrock).
- **DNS SRV:** `protocol/DnsSrv.cpp` de erluza usaba `LoadLibraryA("dnsapi.dll")` bajo `_WIN32` (no existe en Xbox, donde MSVC define `_WIN32`). Delegado bajo `#if PLATFORM_XBOX` a `XboxNetwork::resolveMinecraftSrv` (ya existente en `src/xbox/system/XboxNetwork.cpp:348`).
- **Cuenta Microsoft (`MicrosoftAccount.h`):** no existe en `wt-agy-125`. Los 4 adaptadores solo la consultan para `online-mode` (Mojang `joinServer`). Se añadió stub offline en `src/net/minecraft/src/MicrosoftAccount.h`: servidores offline (incluido cifrado offline 1.3–1.6 y 1.20.5 `shouldAuthenticate=false`) funcionan sin cambios; servidores `online-mode` fallan con mensaje explícito.

### 1.3 Presupuesto de RAM: ¿cabe en 64 MB Xbox / 32 MB PS2?

| Concepto | Medido | Xbox (64 MB) | PS2 (32 MB) |
|---|---|---|---|
| Crecimiento estático `.xbe` (`xbox-release`) | `5.296.128` -> `5.677.056` B (**`+372 KB`**) | Cabe holgado | Código EE crecería ~350–450 KB (vigilar) |
| Crecimiento estático `.xbe` (`xbox-release-exp`) | `5.308.416` -> `5.689.344` B (**`+372 KB`**) | Cabe holgado | — |
| Tablas `.ocproto` en disco/ISO (27 ficheros) | `1.562.988` B (`1,49 MiB`) totales | Solo disco/ISO (`D:\data\resources\proto\`) | Solo disco/USB (`proto.pak`) |
| Tabla `.ocproto` cargada en RAM (1 a la vez, bajo demanda) | Java: `20–82 KB` (`java_393`..`java_777`); Bedrock: `214 KB` | Cabe holgado | Cabe (20–82 KB Java; 214 KB Bedrock apretado) |
| Topes de buffers por paquete (original erluza) | Netty `8/16 MiB`, RakNet split `4 MiB` | **Peligroso** en 64 MB | **Excede** 32 MB |
| Topes aplicados con guardas `#if PLATFORM_XBOX` / `#if PLATFORM_PS2` | Xbox: Netty `2/4 MiB`, RakNet `1 MiB`, 1.8.9 inflate `4 MiB`; PS2: Netty `1/2 MiB`, RakNet `512 KiB` | Seguro en 64 MB | Seguro en 32 MB |
| Pilas de hilos de red (`NetworkManager.cpp`) | `96 KB × 2` (`+128 KB` vs `32 KB × 2`, necesario por mbedTLS + inflate) | Seguro en 64 MB | Mantener `32 KB` en PS2 (sin RSA online) |
| Chunks en servidores `view-distance=10` (medido en `servidor-1.12.2`) | **169 columnas en 3,5 s** (~17 MB si todas viven sin ventana) | `340` mantiene `Translator340Connection` (ventana `radius 5 -> 2` si `< 9 MB` libres). En 1.8.9/modernos vigilar servidores con `view-distance` alto | En PS2 32 MB, servidores con `view-distance >= 8` sin ventana comprimida pueden saturar heap |

- **Medición `freeRamKb` antes/después de conectar:** sin consola física/xemu en este encargo, se dejó instrumentado `NetworkManager.cpp` (`platformHeapFreeKb()` antes y después de conectar y al desconectar) bajo `MC_LOG_INFO("proto", ...)`. Al compilar con `-DMC_LOG_LEVEL=1` y `-DXBOX_NETLOG_HOST=<ip>`, la primera conexión en consola imprimirá `freeRamKb` y `deltaKb` reales.

### 1.4 Pruebas en vivo contra servidores locales (sin consola, OpenJDK 8 de `servidor-1.2.5\jre8`)

1. **`servidor-1.2.5` (`127.0.0.1:25565`, Vanilla 1.2.5, `online-mode=false`, `view-distance=3`):**
   - Ping `0xFE`: respuesta `0xFF`, `OptiCraft Xbox§0§8`, `83 ms`.
   - `scripts/protocol_probe.py 127.0.0.1 25565 --user ProbeAgy --seconds 4`: `rc=0`, login en `68 ms` (`proto=29`), teleport `(-9.50, 95.24, 8.50)`, `49` `PreChunk`, `11` `MapChunk` (`0,05 MiB` comprimidos), 21 tipos de paquete, 0 errores.
2. **`servidor-1.12.2` (`127.0.0.1:25566`, Paper 1.12.2, `online-mode=false`, `view-distance=10`, compresión `256`):**
   - Ping SLP Netty: detectado `Paper 1.12.2`, `protocol=340`, `0/10`, `24 ms`, MOTD `OptiCraft prueba 1.12.2`.
   - Login Netty 1.12.2 (3,5 s): compresión `256`, `LoginSuccess`, `JoinGame` (`eid=53`, `dim=0`, `pos=(61.5, 70.0, 48.5)`), **`169` paquetes Chunk Data (`0x20`)**, `452.710` bytes recibidos, 27 tipos de paquete, 0 errores.

---

## Fase 2 — Port a 1.2.5 Xbox (`wt-agy-125`)

### Cambios principales (`fichero:línea`)
- **Red y cripto Xbox (`439fe5f4`):**
  - [mbedtls_config.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/xbox/system/mbedtls_config.h#L23-L27): habilitados `MBEDTLS_CIPHER_MODE_CFB` y `MBEDTLS_CIPHER_MODE_CTR`.
  - [XboxNetwork.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/xbox/system/XboxNetwork.h#L42-L48) y [XboxNetwork.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/xbox/system/XboxNetwork.cpp#L522-L580): añadidos `udpConnect`, `udpSend`, `udpRecvTimeout`, `udpClose` sobre XNet `SOCK_DGRAM` no bloqueante + `select()`.
  - [JavaNetwork.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/java/JavaNetwork.h#L22-L46) y [JavaNetworkXbox.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/java/JavaNetworkXbox.cpp#L81-L245): `Socket::setReadTimeout` (usa `tcpRecvTimeout`) y `XboxUdpSocket` + `createUdpSocket()`. Stubs `nullptr` añadidos en `JavaNetwork.cpp`, `JavaNetwork_ps2.cpp` y `JavaNetwork_wii.cpp` para no romper otras plataformas.
- **Capa de protocolos de erluza + guardas Xbox (`56785144`):**
  - Importados los 39 ficheros C++ (`ProtocolVersion.h`, `AuthJson.*`, `CryptoStreamBuf.*`, `EncryptionAdapter_189.*`, `ProtocolTranslator189*`, `protocol/*`) y las 27 tablas `resources/proto/*.ocproto`.
  - [DnsSrv.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/protocol/DnsSrv.cpp#L9-L14) y [DnsSrv.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/protocol/DnsSrv.cpp#L256-L270): guarda `#if PLATFORM_XBOX` delegando a `XboxNetwork::resolveMinecraftSrv` (evita `windns.h`/`LoadLibraryA`).
  - [OcProtoTable.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/protocol/OcProtoTable.cpp#L115-L120) y [OcProtoTable.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/protocol/OcProtoTable.cpp#L261-L285): busca `D:/proto.pak`, `D:/data/resources/proto/proto.pak`, `PlatformResources::resolveExisting("resources/proto/...")` y `D:/data/resources/proto/*.ocproto` con `MC_LOG_INFO("proto", ...)`.
  - [JavaNettyPipeline.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/protocol/JavaNettyPipeline.cpp#L18-L28), [RakNetClient.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/protocol/RakNetClient.cpp#L15-L29), [ProtocolTranslator189IO.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/ProtocolTranslator189IO.cpp#L158-L163): topes de RAM para Xbox/PS2.
  - [MicrosoftAccount.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/MicrosoftAccount.h): stub offline para consola.
  - [xbox.cmake](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/cmake/xbox.cmake#L339-L344): copia `resources/proto/*.ocproto` a `iso/data/resources/proto`.
- **Integración MP, UI y logging (`b24711a2`):**
  - [NetworkManager.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/NetworkManager.cpp#L114-L234): nativo `29` sin tocar; `340` conserva `Translator340Connection` (ventana comprimida de chunks en 64 MB + `AdminModeMod`); resto de versiones Java/Bedrock usan `protocol::createProtocolAdapter(...)` + cifrado de flujo `CryptoIStreamBuf`/`CryptoOStreamBuf` + pila de red `96 KB` en Xbox + `MC_LOG_INFO("proto", ...)` con versión, modo, bytes rx/tx, fallos y `freeRamKb`/`deltaKb`.
  - [ThreadConnectToServer.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/ThreadConnectToServer.cpp#L85-L120) y [GuiMultiplayer.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/GuiMultiplayer.cpp#L405-L785): autodetección unificada (`pollServerUnified`, incluyendo fallback UDP 19132 para Bedrock), badge de versión en MOTD y cacheo de `detectedVersion`.
  - [GuiScreenAddServer.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/GuiScreenAddServer.cpp#L45-L240) y [ServerNBTStorage.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-125/src/net/minecraft/src/ServerNBTStorage.cpp#L22-L35): selector doble `Era` + `Versión` (navegable con cruceta en Xbox) y persistencia en `servers.dat` de todos los protocolos habilitados.

### Compilación verificada (con `BUILD.lock` y `chcp 65001` UTF-8)
- `wt-agy-125\build\xbox-release`: **0 errores**, `default.xbe` = `5.677.056` B (`+372 KB`), `OptiCraft.iso` con las 27 tablas `.ocproto` (`1577` ficheros).
- `wt-agy-125\build\xbox-release-exp`: **0 errores**, `default.xbe` = `5.689.344` B (`+372 KB`), `OptiCraft.iso` con las 27 tablas `.ocproto` (`1577` ficheros).
- Único aviso en código nuevo: `OcProtoTable.cpp(312): warning C4551` (código upstream de erluza, inofensivo).

---

## Tabla versión → estado

| Versión / Rango | Protocolo(s) | Adaptador en `wt-agy-125` | Estado | Notas |
|---|---|---|---|---|
| **1.2.5 (Nativo)** | `29` | Directo (bypass) | **probado** | Probado contra `servidor-1.2.5` (`0xFE` + `protocol_probe.py`: login + 11 chunks + 49 prechunks); ruta nativa intacta |
| **1.12.2** | `340` | `Translator340Connection` (conservado) | **probado** | Probado SLP + login + 169 chunks contra `servidor-1.12.2`; mantiene ventana comprimida 64 MB y OP `AdminModeMod` |
| **Beta 1.7.3 – 1.2.3** | `14, 17, 22, 23, 28` | `PreNettyLegacyAdapter` | **compila sin probar** | Sin servidor local; chunks Pre-Anvil implementados en adaptador |
| **1.3.2 – 1.6.4 (incl. 1.5.2)** | `39, 51, 61, 78` | `PreNettyLegacyAdapter` | **compila sin probar** | Sin servidor local; incluye `MapChunkBulk` y cifrado offline `0xFD`/`0xFC` (`serverId == "-"`) |
| **1.7.2 – 1.7.10** | `4, 5` | `PreFlatteningAdapter` | **compila sin probar** | Sin servidor local; ruta Netty `handlePlay17`/`writePlay17` completa |
| **1.8 – 1.8.9** | `47` | `Translator189Adapter` | **compila sin probar** | Sin servidor local; traductor más maduro de erluza (offline en consola) |
| **1.9 – 1.12.1** | `107..338` | `PreFlatteningAdapter` | **compila sin probar** | Sin servidor local; ruta Netty `handlePlay19`/`writePlay19` completa |
| **1.13 – 1.21.11 / 26.1 – 26.3** | `393..777` | `ModernJavaAdapter` + `java_*.ocproto` | **compila sin probar** | 26 tablas `.ocproto` empaquetadas en ISO; juego básico (sin metadatos/entidades avanzadas ni chat firmado 1.19+) |
| **Bedrock Edition (offline)** | `100000`, `102193` | `BedrockAdapter` + `RakNetClient` + `bedrock.ocproto` | **compila sin probar** | UDP XNet + ECDH P-384 + AES-256 + Snappy compilados; experimental (sin entidades, inventario ni dig/place completo) |
| **Servidores `online-mode=true` (Java/Bedrock)** | cualquiera | N/A (`MicrosoftAccount.h` stub) | **no funciona** | Intencionado en consola (sin OAuth Microsoft / Xbox Live); devuelve error claro al conectar |

---

## Fase 3 — Análisis y recomendación para 1.5.2 (sin tocar 1.5.2)

### Hallazgo clave medido en `wt-build-152`
Al inspeccionar `wt-build-152` en solo lectura, comprobamos que **nuestra 1.5.2 NO habla el protocolo 61 internamente: sigue hablando el protocolo 29 exacto de 1.2.5**:
- `wt-build-152/src/net/minecraft/src/NetClientHandler.cpp:978,1003` envía `new Packet1Login(mc->session->username, 29)`.
- `wt-build-152/src/net/minecraft/src/Packet.cpp` y `Packet1Login.cpp` son **idénticos línea a línea** a los de `wt-agy-125` (`69` paquetes registrados).
- `wt-build-152/src/net/minecraft/src/ProtocolTranslator340.h:36` declara `constexpr int kNativeProtocol = 29;`.

*(Nota: si en el futuro se quisiera que 1.5.2 hablara protocolo 61 nativo —handshake `0x02` con proto+host+port, `0xFD`/`0xFC`, `0x38` MapChunkBulk, `0xCF..D1` scoreboard, `0xCC`/`0xCD`— habría que reescribir todos los emisores `pushNative` de los 5 adaptadores de erluza, lo cual sería muy costoso y sin beneficio real.)*

### Única diferencia real en `wt-build-152`
La 1.5.2 tiene **más bloques nativos (IDs `123..158`: cuarzo, tolva, comparador, bloque de redstone, faro, yunque, maceta, muros, etc.), ítems (hasta `409`) y mobs** que 1.2.5 (`Block <= 122`).
- `ProtocolTranslator340.cpp` en `wt-build-152` (`:822,1084`) ya respeta esos bloques/ítems mediante `g_nativeBlockExists(158)` y `g_nativeItemExists(id)`.
- En los adaptadores de erluza (`PreNettyLegacyAdapter`, `ProtocolTranslator189`, `PreFlatteningMappings`, tablas `.ocproto`), los IDs `> 122` se degradan hoy a equivalentes 1.2.5.

### Recomendación concreta para 1.5.2
**Portar la capa de erluza a `wt-build-152` manteniendo `ProtocolTranslator340` para `340` (1.12.2)** — NO hace falta adaptar la salida de protocolo 29 a 61 ni reescribir desde cero sobre `ProtocolTranslator340`:
1. **Coste bajísimo:** al compartir el mismo protocolo interno `29`, los 3 commits de `wt-agy-125` (`439fe5f4`, `56785144`, `b24711a2`) se portan a `wt-build-152` casi tal cual (`+372 KB` de `.xbe`, 0 hilos extra).
2. **Desbloquea servidores 1.5.2 reales (proto 61) al instante:** `PreNettyLegacyAdapter` ya traduce proto `61` -> `29`, además de `b1.7.3–1.6.4`, `1.7.x`, `1.8.9`, `1.9–1.12.1`, `1.13–26.3`, Bedrock y autodetección.
3. **Sin regresión en 1.12.2:** conservar `Translator340Connection` para `340` preserva la ventana comprimida de chunks en 64 MB, `AdminModeMod` y el mapeo nativo de bloques/ítems 1.5.2 (`123..158`).
4. **Mejora opcional posterior (pequeña):** en `PreNettyLegacyAdapter` (para `39/51/61/78`) y `PreFlatteningMappings`/`ProtocolTranslator189`, añadir passthrough condicionado a `Block::blocksList[id] != nullptr` / `Item::itemsList[id] != nullptr` para que los bloques 1.5.2 no se degraden a bloques 1.2.5 al entrar a servidores 1.5.2–1.12.1.
5. **Paridad PS2 (`wt-152-ps2`):** los topes `#if PLATFORM_PS2` ya están puestos en `JavaNettyPipeline.cpp` y `RakNetClient.cpp`, pero no se ha portado a PS2 en este encargo (habría que implementar `createUdpSocket()` sobre `lwip` sin tocar `Ps2IopLock`/`libnetman`/`Ps2NetLog` y medir el `.elf` en 32 MB).
