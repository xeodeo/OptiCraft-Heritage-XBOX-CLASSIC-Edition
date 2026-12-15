# 197 — ANÁLISIS (Fase 1): protocolo nativo 1.5.2 (61) frente a 1.2.5 (29)

- **Árbol / rama:** `wt-agy-escudo` / `agy-red-nativa-61` (base `f7fec999`).
- **Alcance de esta entrega:** solo análisis y diseño, **sin tocar código**.
- **Fuente de verdad Java 1.5.2 (proto 61):** `mcp-diff\src152\net\minecraft\src\Packet*.java`, `DataWatcher.java`, `NetClientHandler.java`, `TcpConnection.java`.
- **Fuente de verdad motor actual (proto 29):** `wt-agy-escudo\src\net\minecraft\src\Packet*.cpp`, `DataWatcher.cpp`, `NetClientHandler.cpp`, `NetworkManager.cpp`, `protocol\*.cpp`.

---

## 1. Resumen cuantitativo del salto 29 → 61

- **Paquetes en registro:** Java 1.5.2 (`Packet.java:223-305`) registra **79** paquetes; nuestro motor (`Packet.cpp:100-177`) registra **68** (unión = **81** IDs):
  - **Idénticos en wire (45 paquetes):** `0, 6, 7, 8, 9, 10, 11, 12, 13, 14, 17, 18, 19, 22, 25, 26, 28, 30, 31, 32, 33, 34, 35, 38, 39, 41, 42, 43, 52, 70, 71, 101, 105, 106, 108, 130, 200, 201, 255` (más 4 que solo cambian vía `readItemStack`/`DataWatcher`: `40, 103, 104, 107`, y `16` que solo añade dirección S→C y `3`/`250` que amplían límite de cadena).
  - **Modificados en formato wire o dirección (21 paquetes):** `1, 2, 3, 4, 5, 15, 16, 20, 23, 24, 29, 40, 51, 53, 54, 60, 61, 100, 102, 103, 104, 107, 131, 132, 202, 250, 254` (27 incluyendo los que heredan el cambio de `ItemStack` NBT).
  - **Nuevos en 61 (13 paquetes):** `55, 56, 62, 63, 203, 204, 205, 206, 207, 208, 209, 252, 253`.
  - **Eliminados en 61 (2 paquetes):** `21 (Packet21PickupSpawn)` y `50 (Packet50PreChunk)`.
- **Dos cambios globales de serialización que afectan a múltiples paquetes:**
  1. **`Packet::readItemStack` / `writeItemStack`** (`Packet.java:173-200` vs `Packet.cpp:304-335`): en 29 el NBT (`short len` + gzip) solo se lee/escribe si `item->isDamagable() || item->func_46056_k()`. En **61** el `short nbtLen` (`-1` si null, `>0` + bytes gzip si hay NBT) se lee/escribe **siempre** tras `short itemId, byte count, short damage` para **cualquier** ítem `>= 0`. Afecta a `Packet5`, `Packet15`, `Packet102`, `Packet103`, `Packet104`, `Packet107`, `DataWatcher` tipo 5 y `MC|TrList`.
  2. **`DataWatcher` tipo 5 (`ItemStack`)** (`DataWatcher.java:178-181, 217-219` vs `DataWatcher.cpp:223-230, 297-305`): en 29 leía/escribía 5 bytes fijos (`short+byte+short`, sin `-1` ni NBT); en **61** delega en `Packet.readItemStack` / `Packet.writeItemStack`. Imprescindible para `EntityItem` (slot `10`, ya usado en `EntityItem.cpp:65-66, 242-248`) y `EntityItemFrame` (slot `2`).

---

## 2. Tabla completa paquete a paquete: 29 vs 61 (ambos sentidos)

Notación de dirección: `S→C` (servidor→cliente), `C→S` (cliente→servidor), `↔` (ambos).

### 2.1 Paquetes nuevos, eliminados o modificados (con `archivo:línea`)

| ID (Hex) | Dir (61) | Java 1.5.2 (61) | Motor actual (29) | Diferencias exactas de wire y comportamiento |
|---|---|---|---|---|
| **1** (`0x01`) | `↔` (S→C en 61) | `Packet1Login.java:31-62` | `Packet1Login.cpp:13-38` | **Elimina `username`**; `serverMode` pasa de `int` a `byte` (bit 3 = `hardcoreMode`, bits 0..2 = `gameType`); `dimension` pasa de `int` a `byte`. Campo `int clientEntityId` + `str(16) terrainType` + `5×byte` (`mode, dim, diff, height, maxPlayers`). Ya no se envía C→S (sustituido por `Packet205(0)`). |
| **2** (`0x02`) | `C→S` (antes `↔`) | `Packet2ClientProtocol.java:23-35` | `Packet2Handshake.cpp:11-18` | Antes: `str(64)` (`"user;host:port"` C→S y `hash` S→C). En **61**: solo C→S con `byte protocolVersion (61)`, `str(16) username`, `str(255) serverHost`, `int serverPort`. El servidor ya no responde `0x02`, sino `0xFD (Packet253ServerAuthData)`. |
| **3** (`0x03`) | `↔` | `Packet3Chat.java:10,28-34` | `Packet3Chat.cpp:14-21` | `maxChatLength` pasa de `119` a **`32767`** (`Packet3Chat.java:10`) en lectura S→C (mensajes JSON/largos del servidor); en 1.5.2 el cliente sigue limitando escritura a 100 chars. |
| **4** (`0x04`) | `S→C` | `Packet4UpdateTime.java:19-27` | `Packet4UpdateTime.cpp:5-12` | Añade **`long worldAge`** antes de `long time` (16 bytes en lugar de 8). En 61 `time < 0` significa `doDaylightCycle=false` (el cliente usa `abs(time)` para el cielo/sol, `WorldClient.java`). |
| **5** (`0x05`) | `S→C` | `Packet5PlayerInventory.java:21-31` | `Packet5PlayerInventory.cpp:5-18` | Antes: `int entityID, short slot, short itemID, short itemDamage`. En **61**: `int entityID, short slot, ItemStack itemSlot` (`readItemStack` completo con count + NBT → soporta encantamientos/armadura teñida en mobs/jugadores). |
| **9** (`0x09`) | `↔` (S→C en 61) | `Packet9Respawn.java:30-48` | `Packet9Respawn.cpp:20-40` | Wire **idéntico** (`int dim, byte diff, byte gameType, short height, str(16) terrainType`), pero el cliente 61 **nunca envía `Packet9`** para reaparecer: envía **`Packet205ClientCommand(1)`** (`EntityClientPlayerMP.java:127`). |
| **15** (`0x0F`) | `C→S` | `Packet15Place.java:31-51` | `Packet15Place.cpp:21-40` | Añade **3 bytes al final**: `xOffset, yOffset, zOffset` (`(int)(offset * 16.0f)`, `0..16`, necesarios para colocar losas/escaleras boca arriba/abajo). Además usa `ItemStack` de 61 (siempre NBT). |
| **16** (`0x10`) | `↔` (antes `C→S`) | `Packet16BlockItemSwitch.java:17-23` | `Packet16BlockItemSwitch.cpp:10-17` | Wire idéntico (`short id`), pero en **61** es **también S→C** (`NetClientHandler.java:330-334` cambia `inventory.currentItem`). `Packet.cpp:122` hoy tiene `client=false`. |
| **20** (`0x14`) | `S→C` | `Packet20NamedEntitySpawn.java:36-58` | `Packet20NamedEntitySpawn.cpp:23-44` | Añade **`DataWatcher.readWatchableObjects`** al final (`Packet20NamedEntitySpawn.java:45`), aplicado en `NetClientHandler.java:307-310`. |
| **21** (`0x15`) | *(eliminado)* | *(no existe en 61)* | `Packet21PickupSpawn.cpp:24-49` | Eliminado en 1.4.6+: los ítems del suelo llegan por **`Packet23VehicleSpawn(type=2)`** + **`Packet40EntityMetadata(slot=10, type=5, ItemStack)`**. |
| **23** (`0x17`) | `S→C` | `Packet23VehicleSpawn.java:71-100` | `Packet23VehicleSpawn.cpp:5-33` | Añade **`byte pitch, byte yaw`** justo antes de `int throwerEntityId` (`Packet23VehicleSpawn.java:77-78`). Nuevos tipos en `NetClientHandler.java:143-199`: `2=EntityItem`, `10=EntityMinecart` (subtipo en `throwerEntityId`: 0..5 incluye hopper/TNT/spawner; desaparecen 11/12), `66=WitherSkull`, `70=FallingSand(id=data&0xFFFF, meta=data>>16)` (desaparecen 71=grava y 74=huevo), `71=EntityItemFrame(dir=data)`, `76=FireworkRocket`. |
| **24** (`0x18`) | `S→C` | `Packet24MobSpawn.java:69-97` | `Packet24MobSpawn.cpp:43-70` | Añade **3×`short` (`velocityX, velocityY, velocityZ`)** entre `headYaw` y `DataWatcher` (`Packet24MobSpawn.java:78-80`), más `DataWatcher` tipo 5 actualizado. |
| **29** (`0x1D`) | `S→C` | `Packet29DestroyEntity.java:17-30` | `Packet29DestroyEntity.cpp:5-12` | Pasa de un único `int entityId` a **`byte count` + `count × int entityId`** (`NetClientHandler.java:362-366`). |
| **40** (`0x28`) | `S→C` | `Packet40EntityMetadata.java:24-32` | `Packet40EntityMetadata.cpp:20-30` | Cabecera idéntica (`int entityId` + `DataWatcher`), pero cambia el wire de **tipo 5 (`ItemStack`)** en `DataWatcher.java:217-219` (ahora lleva NBT). |
| **50** (`0x32`) | *(eliminado)* | *(no existe en 61)* | `Packet50PreChunk.cpp:13-23` | Eliminado en 1.3+: cargar chunk ocurre implícitamente en `Packet51`/`Packet56`, y **descargar** chunk se señala con **`Packet51MapChunk(includeInitialize=true, yChMin=0)`** (`NetClientHandler.java:429-433`). |
| **51** (`0x33`) | `S→C` | `Packet51MapChunk.java:47-91` | `Packet51MapChunk.cpp:35-136` | **Elimina el `int field_48178_h` (unused 0)** tras `int tempLength` (`Packet51MapChunk.cpp:43,134`). Resto idéntico (`int xCh, int zCh, bool groundUp, short primary, short add, int compLen, bytes[compLen]`), con descarga cuando `groundUp && primary == 0`. |
| **53** (`0x35`) | `S→C` | `Packet53BlockChange.java:27-41` | `Packet53BlockChange.cpp:15-28` | **`type` (blockId) pasa de `byte` a `short` (12 bits)** (`Packet53BlockChange.java:31`). Esto permite actualizar bloques `>=256` (NewFeatures 516..923) directo en `Packet53` sin recurrir a `Packet52` de 1 entrada. |
| **54** (`0x36`) | `S→C` | `Packet54PlayNoteBlock.java:27-43` | `Packet54PlayNoteBlock.cpp:5-18` | Añade **`short blockId` (`& 4095`)** al final (necesario para cofres abriéndose, pistones, bloque musical, end gateway). |
| **55** (`0x37`) | `S→C` | `Packet55BlockDestroy.java:25-39` | **FALTA (nuevo en 61)** | `int entityId, int posX, int posY, int posZ, ubyte destroyedStage` (animación de grietas al picar otros jugadores). |
| **56** (`0x38`) | `S→C` | `Packet56MapChunks.java:66-130` | **FALTA (nuevo en 61)** | **Crítico (bulk chunks):** `short count, int compLen, bool skyLightSent, byte[compLen] zlibData`, seguido de `count` entradas `{int cx, int cz, short primaryMask, short addMask}`. Un solo stream zlib contiene todas las columnas concatenadas. Un servidor 1.5.2 real envía los chunks iniciales casi siempre por `Packet56`. |
| **60** (`0x3C`) | `S→C` | `Packet60Explosion.java:35-80` | `Packet60Explosion.cpp:13-52` | Añade **3×`float` (`playerVelocityX, Y, Z`)** al final para el retroceso de explosiones (`NetClientHandler.java:680-682`). |
| **61** (`0x3D`) | `S→C` | `Packet61DoorChange.java:27-43` | `Packet61DoorChange.cpp:5-20` | Añade **`bool disableRelativeVolume`** al final (para sonidos globales como spawn del Wither/EnderDragon) y `posY` leído como `ubyte`. |
| **62** (`0x3E`) | `S→C` | `Packet62LevelSound.java:34-50` | **FALTA (nuevo en 61)** | `str(32) soundName, int x*8, int y*8, int z*8, float volume, ubyte pitch` (`/63.0f`). Llama a `world->playSoundEffect`. |
| **63** (`0x3F`) | `S→C` | `Packet63WorldParticles.java:18-40` | **FALTA (nuevo en 61)** | `str(64) particleName, 3×float pos, 3×float offset, float speed, int quantity`. Llama a `world->spawnParticle`. |
| **100** (`0x64`) | `S→C` | `Packet100OpenWindow.java:30-44` | `Packet100OpenWindow.cpp:6-19` | Añade **`bool useProvidedWindowTitle`** al final (`Packet100OpenWindow.java:35`). Además `NetClientHandler.cpp:1252-1334` ya soporta tipos `0..9` pero le falta el **tipo `10` (`TileEntityDropper`)** (`NetClientHandler.java:759-766`). |
| **102** (`0x66`) | `C→S` | `Packet102WindowClick.java:32-48` | `Packet102WindowClick.cpp:22-43` | `holdingShift` pasa de `bool (0/1)` a **`byte mode` (`0..6`: click, shift, hotbar, middle, drop, drag, double-click)** + `ItemStack` de 61 (siempre NBT). |
| **103** (`0x67`) | `S→C` | `Packet103SetSlot.java:26-36` | `Packet103SetSlot.cpp:18-31` | Misma cabecera (`byte windowId, short itemSlot`), cambia `readItemStack` (siempre NBT). |
| **104** (`0x68`) | `S→C` | `Packet104WindowItems.java:25-41` | `Packet104WindowItems.cpp:27-46` | Misma cabecera (`byte windowId, short count`), cambia `readItemStack` (siempre NBT). |
| **107** (`0x6B`) | `↔` | `Packet107CreativeSetSlot.java:24-32` | `Packet107CreativeSetSlot.cpp:17-28` | Misma cabecera (`short slot`), cambia `readItemStack`/`writeItemStack` (siempre NBT). |
| **131** (`0x83`) | `S→C` | `Packet131MapData.java:23-35` | `Packet131MapData.cpp:12-30` | Longitud de `itemData` pasa de **`ubyte` (max 255)** a **`ushort` (`readUnsignedShort`)** (`Packet131MapData.java:26`). |
| **132** (`0x84`) | `S→C` | `Packet132TileEntityData.java:27-41` | `Packet132TileEntityData.cpp:10-29` | Sustituye `3×int customParam1..3` por **`NBTTagCompound customParam1`** (`readNBTTagCompound`). `NetClientHandler.java:845-860` aplica `readFromNBT` a `MobSpawner` (1), `CommandBlock` (2), `Beacon` (3) y `Skull` (4). |
| **202** (`0xCA`) | `↔` | `Packet202PlayerAbilities.java:27-58` | `Packet202PlayerAbilities.cpp:16-29` | Antes: `4×bool` (4 bytes). En **61**: **`byte flags`** (bit0=`disableDamage`, bit1=`isFlying`, bit2=`allowFlying`, bit3=`isCreativeMode`) + **`byte flySpeed`** (`*255`) + **`byte walkSpeed`** (`*255`) = **3 bytes** (¡OJO: son **bytes**, NO floats; floats entraron en 1.6.1/73!). |
| **203** (`0xCB`) | `↔` | `Packet203AutoComplete.java:17-23` | **FALTA (nuevo en 61)** | `str(32767) text` (tab-complete en `GuiChat`, respuestas separadas por `\0`). |
| **204** (`0xCC`) | `C→S` | `Packet204ClientInfo.java:27-43` | **FALTA (nuevo en 61)** | `str(7) language, byte renderDistance, byte chatFlags (vis | colors<<3), byte difficulty, bool showCape`. Enviado al entrar (`NetClientHandler.java:134`) y al cambiar opciones. |
| **205** (`0xCD`) | `C→S` | `Packet205ClientCommand.java:17-23` | **FALTA (nuevo en 61)** | `byte forceRespawn`: **`0` = iniciar login** (tras `Packet252SharedKey` S→C), **`1` = reaparecer tras morir** (`EntityClientPlayerMP.java:127`). |
| **206** (`0xCE`) | `S→C` | `Packet206SetObjective.java:21-31` | **FALTA (nuevo en 61)** | `str(16) objectiveName, str(32) displayName, byte change (0=add, 1=remove, 2=update)`. Conecta directo con `World::getScoreboard()` ya portado. |
| **207** (`0xCF`) | `S→C` | `Packet207SetScore.java:30-45` | **FALTA (nuevo en 61)** | `str(16) itemName, byte updateOrRemove (0/1), [si !=1: str(16) scoreName, int value]`. |
| **208** (`0xD0`) | `S→C` | `Packet208SetDisplayObjective.java:23-31` | **FALTA (nuevo en 61)** | `byte scoreboardPosition (0=list, 1=sidebar, 2=belowName), str(16) scoreName`. |
| **209** (`0xD1`) | `S→C` | `Packet209SetPlayerTeam.java:48-82` | **FALTA (nuevo en 61)** | `str(16) teamName, byte mode (0..4)`, si `0|2`: `str(32) display, str(16) prefix, str(16) suffix, byte friendlyFire`; si `0|3|4`: `short count` + `count × str(16) playerName`. |
| **250** (`0xFA`) | `↔` | `Packet250CustomPayload.java:26-40` | `Packet250CustomPayload.cpp:16-46` | Límite de `channel` pasa de **`16` a `20`** (`Packet250CustomPayload.java:27` vs `.cpp:18`). Canales 1.5.2: `MC|Brand`, `MC|TrList`, `MC|TrSel`, `MC|Beacon`, `MC|ItemName`, `MC|AdvCdm`, `MC|BEdit`, `MC|BSign`, `MC|TPack`. |
| **252** (`0xFC`) | `↔` | `Packet252SharedKey.java:24-32` | **FALTA (nuevo en 61)** | `byteArray sharedSecret (short len + bytes), byteArray verifyToken (short len + bytes)`. Activa AES-128-CFB8: salida al enviar `0xFC` (`TcpConnection.java:105-110`), entrada al recibir `0xFC` (`TcpConnection.java:190-195`). |
| **253** (`0xFD`) | `S→C` | `Packet253ServerAuthData.java:22-32` | **FALTA (nuevo en 61)** | `str(20) serverId, byteArray publicKeyDER, byteArray verifyToken`. Si `serverId != "-"`, requiere join de sesión antes de responder `0xFC`. |
| **254** (`0xFE`) | `C→S` | `Packet254ServerPing.java:10-20` | `Packet254ServerPing.cpp` | En 61 el cliente envía `0xFE 0x01` (2 bytes) para recibir respuesta `§1\0proto\0ver\0motd\0on\0max`; `ProtocolAdapterFactory.cpp:250-351` ya implementa `pollPreNettySlp` con ambos formatos. |

### 2.2 Paquetes sin cambios de wire entre 29 y 61 (39 paquetes)

`0` (`KeepAlive`), `6` (`SpawnPosition`), `7` (`UseEntity`), `8` (`UpdateHealth`), `10..13` (`Flying`/`Position`/`Look`/`LookMove`), `14` (`BlockDig`; en 1.5.2 status `3`=drop stack completo además de `4`=drop 1 y `5`=release item), `17` (`Sleep`), `18` (`Animation`), `19` (`EntityAction`), `22` (`Collect`), `25` (`EntityPainting`), `26` (`EntityExpOrb`), `28` (`EntityVelocity`), `30..35` (`Entity`/`RelMove`/`Look`/`MoveLook`/`Teleport`/`HeadRotation`), `38` (`EntityStatus`), `39` (`AttachEntity`), `41` (`EntityEffect`), `42` (`RemoveEntityEffect`), `43` (`Experience`), `52` (`MultiBlockChange` — ya lee 12 bits en `NetClientHandler.cpp:681`), `70` (`GameEvent`/`Bed` — añadir caso `eventType==6` sonido flecha `NetClientHandler.java:961`), `71` (`Weather`), `101` (`CloseWindow`), `105` (`UpdateProgressbar`), `106` (`Transaction`), `108` (`EnchantItem`), `130` (`UpdateSign`), `200` (`Statistic`), `201` (`PlayerInfo`), `255` (`KickDisconnect`).

---

## 3. Auditoría de quién habla "nativo 29" hoy en `wt-agy-escudo`

### 3.1 Núcleo del cliente

| Componente | Fichero:línea | Qué asume hoy (29) y qué hay que cambiar para 61 |
|---|---|---|
| Registro y defaults de protocolo | `ProtocolRegistry.h:13`, `ProtocolRegistry.cpp:21,29,567,611`, `ProtocolVersion.h:20,27,74`, `GuiConnecting.h:15`, `NetClientHandler.h:103`, `NetworkManager.h:49`, `ThreadConnectToServer.h:20` | `kNativeProtocol = 29` y valores por defecto `= 29`. Pasar a `kNativeProtocol = 61` (`"1.5.2 (Native)"`), moviendo `29 ("1.2.5")` a `ProtocolFamily::PreNettyLegacy`. Actualizar `ThreadConnectToServer.cpp:57` (stack 64 KB para PS2 también en 61 por el cifrado mbedTLS). |
| Inicio de conexión | `ThreadConnectToServer.cpp:174` | Envía `new Packet2Handshake(mc->session->username)`. Debe enviar `new Packet2ClientProtocol(61, username, hostName, port)`. |
| Capa de transporte y cifrado | `NetworkManager.cpp:131,153,169-189,316-333,375-497` | Hoy `modeLabel = "native-29"` y el cifrado (`adapterCryptoInBuf_`/`OutBuf_`) solo existe para `protocolAdapter_` y `translatorConn`. Para **nativo 61** hay que soportar cifrado TCP AES-128-CFB8 en `NetworkManager` sin adaptador: activar `output` al enviar `Packet252SharedKey` (`TcpConnection.java:105-110`) y activar `input` al leer `Packet252SharedKey` (`TcpConnection.java:190-195`), reutilizando `EncryptionAdapter_189` + `CryptoIStreamBuf189`/`CryptoOStreamBuf189` (ya compilados en Xbox y PS2). En `NetworkManager.cpp:153` también resolver DNS SRV para 61 (o para todos salvo IP literal). |
| Handlers de red del cliente | `NetClientHandler.cpp` (`handleHandshake:980`, `handleLogin:203`, `handleVehicleSpawn:260`, `handleMobSpawn:1062`, `handleDestroyEntity:574`, `handleMapChunk:699`, `handleExplosion:1235`, `handleOpenWindow:1252`, `handleTileEntityData:1502`, `handlePlayerInventory:1527`, `handleDoorChange:1599`, `handleUpdateTime:1112`, `handlePlayerAbilities:1651`) | Sustituir `handleHandshake` por `handleServerAuthData` (`Packet253` → `EncryptionAdapter_189` + `MicrosoftAccounts::joinServer` si `serverId != "-"` → `Packet252`) y `handleSharedKey` (`Packet252` → `Packet205(0)`). En `handleLogin` enviar `Packet204ClientInfo` + `Packet250CustomPayload("MC|Brand", "vanilla")` y cargar `NewFeatures` solo si viene de traductor (o mantener condición). Añadir handlers: `handleMapChunks` (`56`), `handleBlockDestroy` (`55`), `handleLevelSound` (`62`), `handleWorldParticles` (`63`), `handleAutoComplete` (`203`), `handleSetObjective/Score/DisplayObjective/PlayerTeam` (`206..209`), `handleBlockItemSwitch` (`16`). Actualizar `handleMapChunk` (descarga si `includeInitialize && yChMin == 0`), `handleVehicleSpawn` (tipos 1.5.2: `2`, `10`, `66`, `70`, `71`, `76` + `pitch/yaw`), `handleTileEntityData` (NBT para spawner/cmdblock/beacon/skull), `handleOpenWindow` (tipo `10` dropper + `useProvidedWindowTitle`), `handlePlayerAbilities` (fly/walk speeds). |
| Emisores C→S del juego | `EntityClientPlayerMP.cpp:212`, `PlayerControllerMP.cpp:230,245,298`, `GuiRepair.cpp:146`, `GuiBeacon.cpp:285`, `ContainerMerchant.cpp:39`, `GuiCommandBlock.cpp`, `GuiScreenBook.cpp`, `GuiChat.cpp` | `EntityClientPlayerMP::respawnPlayer` (`:212`) pasa de `Packet9Respawn` a **`Packet205ClientCommand(1)`** (elimina el parche de 59d8a67e/585a73aa en nativo). `PlayerControllerMP::onPlayerRightClick` (`:230,245`) pasa offsets `hitVec` (`xOffset, yOffset, zOffset`) a `Packet15Place`. `PlayerControllerMP::windowClick` (`:298`) pasa `mode` (`0..6`) a `Packet102WindowClick`. `GuiRepair` (`MC|ItemName`), `GuiBeacon` (`MC|Beacon`) y `ContainerMerchant` (`MC|TrSel`) **ya emiten `Packet250CustomPayload` en formato 1.5.2 exacto** (`GuiRepair.cpp:146`, `GuiBeacon.cpp:285`, `ContainerMerchant.cpp:39`); queda opcional cablear `MC|AdvCdm`, `MC|BEdit`/`MC|BSign` y `Packet203AutoComplete`. |
| Un jugador, pantalla dividida, LAN y mundos | `src/client/Minecraft.cpp:3845`, `XboxSplitScreen.cpp`, `Ps2SplitScreen.cpp` | **NO usan `NetworkManager` ni `Packet` ni existe `IntegratedServer` / `NetServerHandler` / `LanServer`.** Un jugador usa `PlayerControllerSP` + `World` directo; pantalla dividida comparte el `World` local entre jugadores locales. Los mundos guardados (Anvil) no dependen de la red. Conectar a un mundo LAN abierto por un PC Java entra por `GuiMultiplayer` → `ThreadConnectToServer` igual que cualquier servidor remoto (en 1.5.2 LAN ya entrará directo `mode=native proto=61`). |

### 3.2 Los 6 traductores/adaptadores existentes (hallazgo clave)

**TODOS los 6 adaptadores actuales se comunican con `NetworkManager` serializando/deserializando bytes en formato 29 a través de `Packet::readPacket` y `Packet::writePacket`:**

1. **`PreNettyLegacyAdapter`** (`protocol/PreNettyLegacyAdapter.cpp`, 1374 líneas): cubre b1.7.3 (14)..1.6.4 (78). Usa `decodeNativePacket` (`Packet::readPacket`) en S→C y `Packet::writePacket` en C→S.
   - *Hallazgos extra medidos en `PreNettyLegacyAdapter.cpp` (bugs actuales contra 1.5.2 real que desaparecerán con 61 nativo):* `:542` lee un `user` inexistente en `Packet1Login` 1.3-1.6.4; `:1341` escribe `2×float` en vez de `2×byte` en `Packet202` para 1.3-1.5.2; `:1368-1371` reenvía `Packet15Place` sin los 3 bytes de cursor y `Packet102`/`107` sin NBT en ítems no dañables.
2. **`ProtocolTranslator189` / `ProtocolTranslator189IO`** (`ProtocolTranslator189.cpp`, `ProtocolTranslator189IO.cpp`, `ProtocolAdapterFactory.cpp`): traduce 1.8.9 (47) ↔ bytes 29 vía `Packet::readPacket` / `Packet::writePacket`.
3. **`ProtocolTranslator340` / `ProtocolTranslator340IO`** (`ProtocolTranslator340*.cpp`): traduce 1.12.2 (340) ↔ bytes 29 vía `Packet::readPacket` / `Packet::writePacket` (con `Packet51MapChunk::setDecoded` directo en chunks).
4. **`PreFlatteningAdapter`** (`protocol/PreFlatteningAdapter.cpp`, ~1950 líneas): traduce 1.7.2..1.12.1 ↔ bytes 29 vía `decodeNativePacket` / `Packet::writePacket`.
5. **`ModernJavaAdapter`** (`protocol/ModernJavaAdapter.cpp`, ~3200 líneas): traduce 1.13..26.3 ↔ bytes 29 vía `decodeNativePacket` / `Packet::writePacket`.
6. **`BedrockAdapter`** (`protocol/BedrockAdapter.cpp`, ~950 líneas): traduce Bedrock UDP ↔ bytes 29 vía `decodeNativePacket` / `Packet::writePacket`.

**Consecuencia arquitectónica crítica:** en cuanto `Packet*::readPacketData` / `writePacketData` pasen a hablar formato **61**, **NINGUNO** de los 6 adaptadores puede llamar directamente a `Packet::readPacket` con bytes 29 ni esperar bytes 29 de `Packet::writePacket` sin una capa puente 29↔61.

---

## 4. Plan por fases (validación y refinamiento de la propuesta de Claude)

La división **A → B → C** de Claude es la correcta porque desacopla el riesgo: primero se consigue un cliente 1.5.2 nativo real funcionando y probado contra `minecraft_server.1.5.2.jar` sin tocar los 6 traductores (miles de líneas), y luego se migran los traductores uno por uno sin regresiones.

### Refinamiento clave para la capa intermedia 29↔61 en Fase A

En lugar de reutilizar `PreNettyLegacyAdapter` (que tiene estado de socket, cifrado y varios desajustes de 1.5.2 medidos arriba), la capa puente de Fase A debe ser un módulo **stateless/ligero puro de conversión de frames** (`src/net/minecraft/src/protocol/Legacy29Bridge.h/.cpp`, ~400–500 LOC) con dos funciones claras:

1. **S→C (`decodeNative29ToPackets61(uint8_t id29, const uint8_t *payload, size_t len, std::deque<std::unique_ptr<Packet>> &out)`):**
   - Convierte cada frame 29 producido por cualquier adaptador en 1 (o 2) frames 61 y los decodifica con `Packet::readPacket` (ya 61):
     - `2 (Handshake "-")` → sintetiza `Packet252SharedKey` vacío o completa transición sin cifrado para que `NetClientHandler` envíe `Packet205(0)` (y la puente traduce `Packet205(0)` C→S en `Packet1Login` 29 hacia el adaptador!).
     - `1 (Login 29)` → `1 (Login 61)` (quita `username`, `mode`/`dim` a `byte`).
     - `4` → añade `worldAge=0`; `5` → `ItemStack` 61; `20` → añade `0x7F`; `21 (PickupSpawn)` → `23 (type=2, EntityItem)` + `40 (slot 10 = ItemStack 61)`; `23` → inserta `pitch=0, yaw=0`; `24` → inserta `vel=0,0,0` + re-codifica DataWatcher tipo 5; `29` → `byte(1) + int`; `40` → re-codifica DataWatcher tipo 5; `50 (PreChunk)` → si `mode==false` emite `51 (groundUp=true, primary=0)`, si `mode==true` lo omite (o pasa a `51`); `51` → quita `field_48178_h`; `53` → `byte→short` blockId; `54` → añade `short blockId=0`; `60` → añade `3×float 0`; `61` → añade `bool false`; `100` → añade `bool false`; `103`/`104`/`107` → re-codifica `ItemStack` 29→61; `131` → `ubyte→ushort` len; `132` → `3×int` → NBT mínimo (`EntityId` si `actionType==1`) o `-1`; `202` → 4 bools → `flags + 2×byte speeds (13, 25)`.
     - Los 39 paquetes idénticos pasan 1:1 sin copia extra.
   - En `Translator340Connection` (que entrega `Packet51MapChunk` por `setDecoded` directo), `setDecoded` ya funciona idéntico en 61 (solo pasa `addMask` sin `field_48178_h`), y `routeNative` pasa por `decodeNative29ToPackets61`.
2. **C→S (`encodePacket61ToWire29(Packet *pkt61, std::vector<uint8_t> &out29)`):**
   - Llamada por los adaptadores en lugar de `Packet::writePacket(packet, oss)` durante Fase A:
     - `2 (ClientProtocol)` → `2 (Handshake "user;host:port")`.
     - `205 (ClientCommand)`: `0` → `1 (Login 29)`, `1` → `9 (Respawn 29)` (y si el adaptador ya entiende `205` —como `ModernJavaAdapter` tras `59d8a67e`— funciona igual!).
     - `15 (Place)` → quita 3 bytes cursor + `ItemStack` 61→29.
     - `102 (WindowClick)` → `byte mode` → `bool(mode==1)` + `ItemStack` 61→29.
     - `107 (CreativeSetSlot)` → `ItemStack` 61→29.
     - `202 (PlayerAbilities)` → `flags` → 4 bools.
     - `204 (ClientInfo)`, `203 (AutoComplete)`, `252 (SharedKey)` → no-op hacia adaptadores 29.
     - Resto de C→S → `Packet::writePacket` directo (idéntico en wire).

**Ventaja decisiva:** en Fase A se tocan **0 líneas** de `ModernJavaAdapter`, `PreFlatteningAdapter`, `ProtocolTranslator189`, `ProtocolTranslator340` (salvo 2 líneas en su IO wrapper) y `BedrockAdapter`. Todo lo que hoy funciona (1.8.9, 1.12.2, 1.20.1, 26.2, Bedrock) sigue pasando sin regresiones desde el primer commit.

### Detalle de fases, tamaño estimado y riesgos

| Fase | Objetivo y entregables | Tamaño estimado | Riesgo | Mitigación / prueba de aceptación |
|---|---|---|---|---|
| **Fase A1** *(Paquetes 61 + Puente 29↔61)* | Actualizar `Packet.cpp` (`readItemStack`/`writeItemStack`, registro 61), `DataWatcher.cpp` (tipo 5), los ~19 `Packet*.cpp/.h` modificados, añadir los 13 `Packet*.cpp/.h` nuevos (`55, 56, 62, 63, 203..209, 252, 253`), y crear `Legacy29Bridge` cableado a `WireCodec`/`Translator189IO`/`Translator340IO`. Actualizar `NetClientHandler`, `EntityClientPlayerMP`, `PlayerControllerMP`. | ~2.200–2.800 LOC (en 2–3 commits atómicos: paquetes+DataWatcher, handlers+cifrado, puente 29↔61). | **Medio-Alto** (desincronización de 1 byte en `ItemStack`/NBT o `Packet56MapChunks` zlib corta la conexión; orden de cifrado `0xFC` send vs recv). | Probar en `xemu` primero que `1.8.9`, `1.12.2` y `26.2` siguen entrando igual vía puente, y luego entrar al nuevo `servidor-1.5.2` (`:25570`) en `mode=native proto=61`. |
| **Fase A2** *(Cifrado nativo 61 + `servidor-1.5.2` + pruebas completas)* | Cifrado AES-128-CFB8 independiente send/recv en `NetworkManager` (reutilizando `EncryptionAdapter_189` + `Crypto*StreamBuf189`), `kNativeProtocol = 61` en `ProtocolRegistry`/`ProtocolVersion`/`ThreadConnectToServer`. Descargar `minecraft_server.1.5.2.jar` (manifest Mojang), crear `servidor-1.5.2` (`:25570`, offline, RCON `25579`, vitrina 195 adaptada a 1.5.2). | ~300–450 LOC. | **Medio** (cuidado con RAM en Xbox/PS2 al descomprimir `Packet56MapChunks` — usar buffer acotado y liberar por columna, respetando `PLATFORM_MP_DEFERRED_CHUNKS` en PS2!). | Checklist completa en `xemu` contra `servidor-1.5.2` con log `mode=native proto=61`: login, chunks (`Packet56`), chat, inventario/NBT, crafteo, cofres, horno, encantar, yunque (`MC|ItemName`), tolva (`type 9`), soltador (`type 10`), mobs, morir y reaparecer (`Packet205(1)`), cama, portal al Nether (`Packet9`), carteles, mapa (`Packet131` `ushort`), marcador (`206..209`). Verificar `KB libres`, 0 `nan`/`[X87]`. |
| **Fase B** *(Migrar los 6 traductores a emitir/leer 61 directo y retirar `Legacy29Bridge`)* | Migrar uno a uno en commits separados: **B1** `ProtocolTranslator340` (1.12.2 — gana `Packet53` 12-bit, `Packet5` con NBT, `Packet23` ítems, `Packet62` sonidos, `Packet132` NBT, `Packet206..209` scoreboard!), **B2** `ProtocolTranslator189` (1.8.9), **B3** `PreFlatteningAdapter` (1.7..1.12.1), **B4** `ModernJavaAdapter` (1.13..26.3 — elimina el workaround de `Packet9` y `Packet21`!), **B5** `BedrockAdapter`, **B6** borrar `Legacy29Bridge`. | ~1.200–1.800 LOC repartidos en 6 commits independientes. | **Bajo-Medio** (cada traductor se migra y prueba por separado antes de borrar el puente). | En cada sub-commit B1..B5, verificar conexión en `xemu` contra su servidor (`1.12.2`, `1.8.9`, `26.2`) y comprobar que desaparecen las conversiones 61→29→61 redundantes (menos CPU y menos RAM). |
| **Fase C** *(Servidores 1.2.5 (29) y legacy pre-Netty sobre base 61)* | Actualizar `PreNettyLegacyAdapter` para hablar **61** hacia el cliente (hoy traduce `14..78 → 29`; pasará a traducir **`14..51` + `29 (1.2.5)` + `78 (1.6.4)` → `61`**, con `61` excluido porque es nativo!). Arreglar de paso los 3 bugs detectados en `PreNettyLegacyAdapter.cpp` (`Packet1`, `Packet202`, `Packet15`/`102`/`107`) para `1.3.2 (39)`, `1.4.7 (51)` y `1.6.4 (78)`. | ~500–700 LOC (1 commit). | **Bajo** (misma familia pre-Netty, sin tocar `wt-opti30`). | Conectar desde 1.5.2 a `servidor-1.2.5` (proto `29`, `adapter=PreNettyLegacyAdapter`) y verificar login, chunks, ítems y chat. |

### Puntos de riesgo específicos que vigilar al implementar

1. **`Packet56MapChunks` y presupuesto de RAM (Xbox 64 MB / PS2 32 MB):** Java 1.5.2 mantiene un array `static byte[196864]` compartido (`Packet56MapChunks.java:32`) e infla todas las columnas de una vez. En Xbox/PS2 conviene descomprimir en un buffer único con cota máxima (p. ej. 2 MB) y entregar columna a columna al `WorldClient` (en PS2 con `PLATFORM_MP_DEFERRED_CHUNKS`, recomprimir/cachear por columna igual que `Packet51` o diferir la descompresión del bulk).
2. **`Packet51MapChunk` descarga de chunks:** en `NetClientHandler.cpp:774` hoy no existe la rama `if (packet->includeInitialize && packet->yChMin == 0) { worldClient->doPreChunk(x, z, false); return; }`. Sin esa rama, un servidor 1.5.2 nunca descargaría chunks al caminar y agotaría la RAM.
3. **`Packet4UpdateTime` negativo (`doDaylightCycle=false`):** en 61 el servidor envía `-6000` cuando el ciclo está parado (`Packet4UpdateTime.java`). `NetClientHandler::handleUpdateTime` debe guardar `worldAge` y respetar el signo negativo (o usar `abs(time)` para la luz del cielo), arreglando de paso el cielo negro observado en 195 cuando el ciclo está detenido.
4. **Cifrado en `Packet253`/`Packet252`:** en servidores `online-mode=true`, `session.minecraft.net/game/joinserver.jsp` ya no existe; usar `MicrosoftAccounts::joinServer(encryption_->sessionHash(), err)` (mismo camino ya probado en `PreNettyLegacyAdapter.cpp:591-599` y `ProtocolTranslator340IO`). En `offline-mode` (`serverId == "-"`), el servidor 1.5.2 **igualmente realiza intercambio RSA + AES-128-CFB8** (`Packet253` con `serverId="-"` → `Packet252` C→S → `Packet252` S→C → AES-128-CFB8 activo!). Es fundamental probar esto contra `minecraft_server.1.5.2.jar` real en Fase A2.
5. **Base para 1.6.4 (78):** pasando a nativo 61, el salto futuro a 1.6.4 (78) se reduce a solo unos pocos deltas (`Packet202` bytes→floats, `Packet44UpdateAttributes`, `Packet27PlayerInput`, `Packet39` byte leash, `Packet100` caballo `int entityId`, `Packet3Chat` JSON, `Packet8` float health).

---

## 5. Paridad

- **Xbox 1.2.5 (`wt-opti30`):** NO se toca (su protocolo nativo es 29 y es correcto).
- **PS2 1.5.2 (`wt-152-ps2`):** todo el código de las Fases A, B y C será C++ portable sin dependencias de Xbox (salvo la guarda `#if PLATFORM_PS2` del stack de 64 KB en `ThreadConnectToServer.cpp:57` y el caché diferido `#if PLATFORM_PS2 && PLATFORM_MP_DEFERRED_CHUNKS` en `NetClientHandler::handleMapChunks`). En cada fase se anotarán los commits exactos listos para cherry-pick a `wt-152-ps2`.
