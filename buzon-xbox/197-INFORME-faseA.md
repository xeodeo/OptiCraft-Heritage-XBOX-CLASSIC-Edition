# Encargo 197 — Informe Fase A (A1 + A2: red nativa protocolo 61)

Fecha: 15-12-2026  
Árbol: `wt-agy-escudo` · Rama: `agy-red-nativa-61` (base `f7fec999`)

## 1. Commits en `agy-red-nativa-61`

Todos compilan limpiamente en `build\xbox-release` y `build\xbox-release-exp` (`rc=0`).

1. **`b577342a`** — `protocol: upgrade Packet wire formats and DataWatcher to native 1.5.2 (61)`  
   - 14 paquetes nuevos (`2`, `55`, `56`, `62`, `63`, `203`, `204`, `205`, `206`, `207`, `208`, `209`, `252`, `253`). `Packet56MapChunks` mantiene el payload comprimido en la cola de lectura e infla columna a columna mediante un único buffer reutilizable (`forEachColumn`), evitando picos de varios MB en Xbox (64 MB) y PS2 (32 MB).
   - 20 paquetes actualizados al wire 61 (`1`, `3`, `4`, `5`, `15`, `20`, `23`, `24`, `29`, `51`, `53`, `54`, `60`, `61`, `100`, `102`, `131`, `132`, `202`, `250`, `254`).
   - `Packet::readItemStack`/`writeItemStack` públicos siempre con prefijo NBT (`i16` `-1` si ausente), compartido por slots, `DataWatcher` tipo 5 y `MC|TrList`.
2. **`9a0b08d7`** — `protocol: add stateless Legacy29Bridge for all 6 adapters during 61 migration`  
   - Puente temporal sin estado `src/net/minecraft/src/protocol/Legacy29Bridge.{h,cpp}` conectado a los 6 adaptadores (`JavaNettyPipeline`, `PreNettyLegacyAdapter`, `PreFlatteningAdapter`, `ModernJavaAdapter`, `BedrockAdapter`, `ProtocolTranslator189IO`, `ProtocolTranslator340IO`).
   - **Gate obligatorio tras (b):** probado en `xemu` antes de iniciar (c) sobre `1.8.9`, `1.12.2` y `26.2` (vitrina idéntica, chat, inventario, ítem en suelo, muerte sin regresiones).
3. **`becc2dcb`** — `network: implement native Java 1.5.2 (61) handlers, AES-CFB8 encryption and kNativeProtocol=61`  
   - Cifrado nativo asimétrico AES-128-CFB8 en `NetworkManager` (`TcpConnection.java:105,190`): `setNativeEncryption`, cifrado de salida tras flush de `Packet252SharedKey` C→S, cifrado de entrada tras leer `Packet252SharedKey` S→C en claro. Online-mode usa `MicrosoftAccounts::joinServer`.
   - Handlers nativos 61 en `NetClientHandler`: `253`, `252`, `56` (con re-compresión por columna bajo `#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS`), `51` descarga (`includeInitialize && yChMin==0`), `55`, `62`, `63`, `203`, `206..209` (scoreboard), `16`, `23` (tipos `2` `EntityItem`, `10` subtipos minecart, `66` `WitherSkull`, `70` `FallingSand` id/meta, `71` `ItemFrame`, `76` `FireworkRocket`), `24` velocidades, `20` metadata, `29` array de IDs, `5` `ItemStack` con NBT, `60` empuje, `100` tipo 10 `Dropper`, `132` NBT (`Spawner`, `CommandBlock`, `Beacon`, `Skull`), `202` velocidades, `70` evento 6, `1` envío de `Packet204ClientInfo` + `MC|Brand`.
   - `Chunk::func_48494_a` con `bool hasSkylight = true` (necesario para `Packet56` en Nether/End con `skyLightSent=false`).
   - `WorldClient::setWorldTime`/`tick` respetando tiempo negativo (`doDaylightCycle=false`).
   - `EntityClientPlayerMP::respawnPlayer()` envía `Packet205ClientCommand(1)`; `PlayerControllerMP` envía offsets de cursor en `Packet15Place` y modo en `Packet102WindowClick`.
   - `kNativeProtocol = 61` (`"1.5.2 (Native)"`), `29` (`1.2.5`) pasa a `PreNettyLegacyAdapter`; `Legacy29Bridge` traduce `id29=2→252`, `21→23(2)+40(10)`, `50→51(unload)`; eliminadas aliases temporales en `Packet.cpp`.
4. **`d1da8f7a`** — `tools: add 1.5.2 Anvil vitrina builder and native RCON support to vitrina.py`  
   - Servidor real `servidor-1.5.2` (`minecraft_server.1.5.2.jar` oficial de Mojang, 2.36 MB, puerto `25570`, offline-mode, RCON `25579`, `-Xmx1G`, launcher `buzon-xbox\195-servidores\arrancar-1.5.2.bat`).
   - `scripts/proto/vitrina.py`: soporte `1.5.2` (`< 1.7` sin `/setblock`/`/fill`) escribiendo vitrina de 7 filas / 108 bloques + carteles + cofre con espada encantada NBT + cama + portal del Nether encendido directo a Anvil (`--world-dir`), más pasada RCON nativa 1.5.2 con **0 errores** (`buzon-xbox\195-servidores\rcon-1.5.2.log`).
5. **`104e1d68`** — `render: guard null RenderManager::options in doRenderShadowAndFire during startup`  
   - Bug real cazado en pruebas `xemu` con `MC_LOG_LEVEL=1`: si `EntityPickupFX` (`Packet22Collect`) renderizaba en los primeros frames mientras `RenderGlobal::renderEntities` saltaba `cacheActiveRenderInfo` (`renderEntitiesStartupCounter > 0`), `Render::doRenderShadowAndFire` (`Render.cpp:285`) desreferenciaba `renderManager->options == nullptr` (`c0000005` en `+0x30`). Guardado con comprobación de nulos.

## 2. Pruebas en `xemu` (con `MC_LOG_LEVEL=1`, 1 servidor Java a la vez, sin tocar `1.20.1`)

### Métricas medidas en `_g_xboxLogRing`

| Servidor | Proto | Modo en log | Cifrado | `freeKB` en juego | `nan` | `[X87]` | Log |
|---|---|---|---|---:|---:|---:|---|
| **`1.5.2`** (`:25570`) | `61` | **`mode=native`** | `native 61 output/input encryption enabled` | **32,384 KB** (Overworld) / **36,344 KB** (Nether) | `0` | `0` | `buzon-xbox\197-fotos\log2-1.5.2-xbox.log` |
| `1.12.2` (`:25566`) | `340` | `mode=translator340` | — | 16,520 KB | `0` | `0` | `buzon-xbox\197-fotos\log1-1.12.2-xbox.log` |
| `1.8.9` (`:25567`) | `47` | `mode=erluza-adapter` (`Translator189Adapter`) | — | 23,168 KB | `0` | `0` | `buzon-xbox\197-fotos\log1-1.8.9-xbox.log` |
| `26.2` (`:25568`) | `776` | `mode=erluza-adapter` (`ModernJavaAdapter`) | — | 35,280 KB | `0` | `0` | `buzon-xbox\197-fotos\log1-26.2-xbox.log` |

- **`freeKB` 1.5.2 nativo vs 1.12.2:** `+15,864 KB` (+15.5 MB más libre que 1.12.2; sin carga de `newfeatures.pak` ni tabla `.ocproto` ni traductor).
- **Crashes / watchdog tras `104e1d68`:** `0` crashes, `0` watchdog, `0` `nan`, `0` `[X87]`.

### Capturas `PrintWindow` (`buzon-xbox\197-fotos\`)

- **Gate tras Commit (b):** `gateB-1.8.9.png`, `gateB-1.8.9-dead.png`, `gateB-1.12.2.png`, `gateB-1.12.2-item.png`, `gateB-26.2.png`, `gateB-26.2-item.png`.
- **Nativo 61 (`servidor-1.5.2` sin adaptador):**
  - `log2-1.5.2.png` — vitrina 1.5.2 (`Packet56MapChunks`), cama, scoreboard `Puntos61 / Player 42`.
  - `log2-1.5.2-hud.png` — chat `[Rcon] native61-vitrina-ok`, inventario (`15` diamantes + mapa `358`), scoreboard `Puntos61 / Player 42`.
  - `log2-1.5.2-nether.png` — cruce real al **Nether** (`Packet9Respawn(-1)` + `Packet56MapChunks` con `skyLightSent=false`: netherrack, glowstone, lava, nether quartz, partículas de portal).
  - `finalC-1.5.2-dead.png` — muerte tras `effect Player 7 1 10` (`¡Estás muerto!`) + mapa soltado en el suelo renderizado en 3D vía `Packet23(type=2) + Packet40(slot=10)`.
- **Regresión tras Commit (c):** `finalC-1.12.2-item.png` (vitrina 1.12.2 + diamante y espada de diamante en el suelo vía `Legacy29Bridge` -> `Packet23(type=2)+Packet40(slot=10)`), `log1-1.12.2.png`, `log1-1.8.9.png`, `log1-26.2.png`.

### Comprobación de features 1.5.2 nativo

- Verificado en vivo en `xemu` contra `servidor-1.5.2`: login + cifrado RSA/AES-128-CFB8 nativo (`mode=native proto=61`), chunks `Packet56MapChunks` Overworld y Nether (`skyLightSent=false`), chat (`Packet3`), inventario + `ItemStack` NBT (`103`), ítem en suelo (`23(2)+40(10)` + `22`), scoreboard (`206..208`), mapa (`358`), cama y bloques funcionales 1.5.2 en vitrina, muerte (`8` -> `¡Estás muerto!`), tiempo negativo (`WorldClient::setWorldTime`).
- Pendiente solo de prueba interactiva manual con mando (sin autopilot de clicks GUI): abrir/cerrar ventanas de cofre/horno/encantamiento/yunque/hopper/dropper, pulsar botón `Reaparecer` (`Packet205(1)`), dormir en cama y editar cartel con teclado; el wire y handlers 61 de todos ellos están implementados y compilados.

## 3. Notas para cherry-pick a PS2 (`wt-152-ps2`)

- **Sin conflictos estructurales:** todas las guardas de plataforma son por valor (`#if PLATFORM_PS2` / `#if PLATFORM_XBOX`), no se tocó `Ps2IopLock`, `libnetman`, `Ps2NetLog`, ni ningún fichero de `wt-opti30` (1.2.5).
- **RAM 32 MB protegida:**
  - `Packet56MapChunks::forEachColumn` usa un único buffer scratch reutilizable (~30–197 KB) en vez de inflar las N columnas juntas.
  - `NetClientHandler::handleMapChunks` incluye la rama `#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS` que re-comprime cada columna individual para `worldClient->cacheCompressedChunk(...)`.
  - `NetworkManager` y `ThreadConnectToServer` reservan `64 * 1024` de stack en `#if PLATFORM_PS2` para protocolo 61 nativo (mbedTLS RSA/AES/X.509).
- **Orden de cherry-pick recomendado en `wt-152-ps2`:** `b577342a`, `9a0b08d7`, `becc2dcb`, `104e1d68` (y opcionalmente `d1da8f7a`).

## 4. Qué queda para Fase B (siguiente encargo)

- Migrar los 6 adaptadores (`PreNettyLegacy`, `PreFlattening`, `ModernJava`, `Bedrock`, `ProtocolTranslator189`, `ProtocolTranslator340`) para emitir/consumir protocolo 61 directamente (`Packet56`, `Packet23(type=2)+Packet40(slot=10)`, `ItemStack` NBT, `Packet5` con NBT, `Packet206..209` scoreboard, etc.) y eliminar `Legacy29Bridge.{h,cpp}` y los 3 paquetes legacy (`Packet2Handshake`, `Packet21PickupSpawn`, `Packet50PreChunk`).
