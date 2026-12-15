# 193 — INFORME agy: servidor 26.2 (pegar, cofres, memoria al desconectar) y tabla 26.3

Rama: `agy-26-2-paquetes` en `wt-agy-escudo` (base `3fa23eb1`).
Commits:
- `7e3cff60` — `ModernJavaAdapter: arregla attack invalid entity y container_click 1.21.5-26.3`
- `28900bab` — `NetworkManager/Minecraft: limpia colas y PlayerControllerMP al desconectar`
- `ccdd6aae` — `proto: regenera java_777.ocproto (26.3) para 1.5.2 + NewFeatures`

---

## 1. `Attempting to attack an invalid entity` (causa medida y arreglo)

### Causa raíz (bytecode de `servidor-26.2/versions/26.2/server-26.2.jar`)
`javap -p -c net.minecraft.server.network.ServerGamePacketListenerImpl` (`handleAttack`, offsets 118–168):
- El servidor desconecta inmediatamente con `multiplayer.disconnect.invalid_entity_attacked` si la entidad atacada es:
  - `ItemEntity`
  - `ExperienceOrb`
  - `entity == this.player` (uno mismo)
  - `AbstractArrow` con `!isAttackable()` (`arrow`, `spectral_arrow`, `trident`: `AbstractArrow::isAttackable()` comprueba `EntityTypeTags.REDIRECTABLE_PROJECTILE`, falso para las tres).
- En `ModernJavaAdapter.cpp` (`cbAddEntity`, antes líneas 1775–1797), **todas** las entidades recibidas por `ClientboundAddEntityPacket` (incluidos ítems tirados `minecraft:item`, flechas `minecraft:arrow`, orbes `minecraft:experience_orb`, etc.) se spawneaban como `Packet24MobSpawn` tipo `90` (Cerdo), dándoles hitbox atacable en 1.5.2. Al hacer clic izquierdo cerca de un ítem tirado o flecha, el cliente mandaba `Packet7UseEntity(act=1, eid)` y `ModernJavaAdapter` reenviaba `ServerboundAttackPacket(eid)` sin filtrar.
- Además, en `1.21.9+` (`targetProto_ >= 773`), `ClientboundAddEntityPacket` movió `Vec3.LP_STREAM_CODEC` (`LpVec3`) **antes** de `xRot`/`yRot`/`yHeadRot`/`data` (comprobado en `ClientboundAddEntityPacket::write` y `LpVec3::read`).

### Arreglo (`ModernJavaAdapter.h`, `ModernJavaAdapter.cpp` — commit `7e3cff60`)
- Tabla versionada `nonAttackableEntityIdsForProto(int proto)` (`393..777`) con los IDs exactos de `Registries.ENTITY_TYPE` (`item`, `experience_orb`, `arrow`, `spectral_arrow`, `trident`), medidos de `--reports/registries.json` para 26.2 (`776`: `71, 49, 6, 123, 136`) y 26.3 (`777`: `72, 50, 6, 126, 139`) y de PrismarineJS `minecraft-data` para `393..774` (más IDs de objeto de 1.13 en `< 477`).
- En `cbAddEntity`:
  - Se salta `LpVec3` en `targetProto_ >= 773` antes de leer `pitch`/`yaw`/`headYaw`/`data`.
  - `item` se spawnea como `Packet21PickupSpawn` (no colidable), `arrow`/`spectral_arrow`/`trident` como `Packet23VehicleSpawn(type=60)` (`EntityArrow`, no colidable), y `experience_orb` como `Packet26EntityExpOrb` (no colidable), en lugar de cerdos atacables.
- Defensa en profundidad en `writePlay` `case 7` (`act == 1`, para **todos** los protocolos `393..777`): descarta ataques si `targetEid <= 0`, `targetEid == entityId_` (propio jugador), o `isNonAttackableEntityType(targetProto_, entityKinds_[targetEid])`.
- Se protege el acceso concurrente entre hilo lector y escritor a `entityKinds_`, `openWindows_` y `containerStateIds_` con `stateLock_` (`std::mutex`), y se limpia `entityKinds_` también en `cbRespawn` al cambiar de dimensión.

---

## 2. `Failed to decode packet 'serverbound/minecraft:container_click'` (causa medida y arreglo)

### Causa raíz (bytecode 26.2 + `protocol.json` 766–775)
`javap -p -c` sobre `ServerboundContainerClickPacket`, `HashedStack`, `HashedPatchMap`, `FriendlyByteBuf`, `ClientboundSetCursorItemPacket` y `ClientboundContainerSet{Slot,Content,Data,Close}Packet`:
1. **Desde 1.21.5 (`targetProto_ >= 770`, incluido 26.2/26.3):** `carriedItem` (y los valores de `changedSlots`) cambió de `ItemStack` (`VarInt count` primero) a **`HashedStack`** (`ByteBufCodecs.optional(ActualItem)`: `u8 present`; si `1`: `VarInt itemId`, `VarInt count`, `VarInt addedCount`, `VarInt removedCount`). `ModernJavaAdapter.cpp` (antes línea 2253) seguía llamando a `writeNativeSlotToWire()`, que escribía `[VarInt count, VarInt wireId, 0, 0]` → primer byte > 1 o bytes sobrantes en el frame → fallo inmediato `Failed to decode packet 'serverbound/minecraft:container_click'`.
2. **Desde 1.21.2 (`targetProto_ >= 768`):** `ByteBufCodecs.CONTAINER_ID` (`FriendlyByteBuf::readContainerId/writeContainerId`) pasó de `u8`/`i8` a **`VarInt`** en `OpenScreen`, `CloseScreen`, `SetSlot` (donde `-1` son 5 bytes `FF FF FF FF 0F`), `SetContent`, `SetData`, `sbWindowClose` y `sbWindowClick`.
3. **Desde 1.21.2 (`targetProto_ >= 768`):** el cursor dejó de sincronizarse con `SetSlot(-1, -1)` y pasó a **`ClientboundSetCursorItemPacket`** (`cbSetCursorItem`, id 96 en 26.2 / id 98 en 26.3), que estaba en `ModernWireTable` pero no tenía manejador en `handlePlay`.
4. `stateId` (1.17.1+ / `756+`) se descartaba en `cbSetSlot`/`cbSetContent` y se enviaba siempre `0` en `case 102`.
5. En 1.21+ (`767+`), `minecraft:crafter_3x3` (menu id 7) desplazó +1 los IDs de `brewing_stand` (11), `crafting` (12), `enchantment` (13) y `furnace` (14) en `cbOpenScreen`.

### Arreglo (`ModernJavaAdapter.h`, `ModernJavaAdapter.cpp` — commit `7e3cff60`)
- `case 102` (`sbWindowClick`):
  - `containerId` en `VarInt` para `targetProto_ >= 768` (`u8` si `< 768`).
  - Envía el `stateId` real rastreado en `containerStateIds_[wid]` (`targetProto_ >= 756`).
  - `changedSlots = 0` (`VarInt`).
  - Consume el slot nativo de `Packet102WindowClick` con `skipNativeSlot(c)` y envía **`HashedStack.EMPTY` (`u8(0)`)** para `targetProto_ >= 770` (y `ItemStack.EMPTY` `varint(0)` para `766..769`). Comprobado en `ServerGamePacketListenerImpl::handleContainerClick`: el servidor ejecuta `containerMenu.clicked(...)` y resincroniza el cursor autoritativo con `ClientboundSetCursorItemPacket` sin desconectar jamás ni arriesgar IDs de ítem inválidos en el codec del registro.
- `cbCloseScreen`, `cbWindowData`, `cbSetSlot`, `cbSetContent`, `case 101`: usan `VarInt` para `containerId` en `targetProto_ >= 768`.
- `cbSetSlot` y `cbSetContent` guardan `stateId` en `containerStateIds_`; `cbSetContent` decodifica además el `carriedItem` final (`756+`) y lo emite como `Packet103SetSlot(-1, -1)`.
- Añadido manejador `cbSetCursorItem` → `Packet103SetSlot(-1, -1)` para que mover ítems con cursor en 1.21.2–26.3 actualice el inventario del cliente.
- Corregido el desplazamiento +1 de menús en `cbOpenScreen` para `targetProto_ >= 767`.

---

## 3. Memoria al desconectar (~6 MB libres en log)

### Causa medida
1. `NetworkManager::networkShutdown` (`NetworkManager.cpp:564`) imprimía `freeRamKb` **antes** de `mc->changeWorld1(nullptr)` y antes de la destrucción diferida en el siguiente tick (`WorldClient`, `RenderGlobal`, `PlayerControllerMP`, `NetClientHandler`, `NetworkManager` y `ModernJavaAdapter::table_` / mapas). Por eso el log reflejaba la RAM libre **en partida** (~6 MB), no tras liberar.
2. `NetworkManager::networkShutdown` no vaciaba `dataPackets`/`chunkDataPackets` (`sendQueue`), que ya no se van a transmitir con `running = false`.
3. En `Minecraft.cpp:2099-2114`, `delete playerController` (`PlayerControllerMP` → `NetClientHandler` → `NetworkManager` → `ModernJavaAdapter` con su tabla `.ocproto`, pilas de hilos de 192 KB y buffers) solo se ejecutaba **dentro** de `if (!worldsToDelete.empty())`: si un kick/desconexión ocurría con `theWorld == nullptr` y `worldsToDelete` vacía (p. ej. durante login o descarga de terreno), `PlayerControllerMP` quedaba residente en RAM hasta entrar a otro mundo.
4. `ModernJavaAdapter::cbRespawn` no vaciaba `entityKinds_` al cambiar de dimensión.

### Arreglo (`NetworkManager.cpp`, `Minecraft.cpp` — commit `28900bab`)
- `NetworkManager::networkShutdown` vacía `dataPackets`/`chunkDataPackets` inmediatamente al marcar `running = false`.
- `NetworkManager::~NetworkManager` (tras `join` de hilos) libera explícitamente `readPackets`, `dataPackets`, `chunkDataPackets`, `protocolAdapter_`, `translatorConn`, buffers crypto y socket, y registra `MC_LOG_INFO("proto", "cleanup done: proto=%d freeRamKb=%ld\n", ...)` para medir la RAM recuperada real.
- `Minecraft.cpp:2115` libera `PlayerControllerMP` también cuando `theWorld == nullptr && worldsToDelete.empty()`.

---

## 4. Tabla 26.3 (`resources/proto/java_777.ocproto` — commit `ccdd6aae`)

- Confirmada versión `26.3` (`release`, `2026-09-15`) en Mojang `version_manifest_v2.json`.
- Descargado `server.jar` (62.29 MB) en `buzon-xbox/193-datos/26.3/` y ejecutado `--reports` con Java 25:
  - `maxStateId + 1 = 35723` == `bsCount` de `java_777.ocproto` (coincidencia exacta).
  - `maxItemId + 1 = 1658` == `itemCount` de `java_777.ocproto` (coincidencia exacta).
- Ejecutado `scripts/proto/make_ocproto_152.py` (añadida entrada `777` en `PROTO_DATA_FILES`) con `blocks.json` e `items-26.3.json`:
  - Bloques: `35723` estados, `21711` modificados, **inválidos `6953 -> 0`**.
  - Ítems: `1658` entradas, `598` modificados, **inválidos `404 -> 0`**.
  - Comprobación de idempotencia (`--dry-run`): `chg=0 inv=0->0 ichg=0 iinv=0->0`.
  - Verificado `scripts/proto/fix_ocproto_plants.py` sobre `java_777.ocproto`: 106 estados de plantas comprobados (ya idénticos a lo generado por `make_ocproto_152.py`, 0 bytes de diff).
  - Muestra verificada: `stone -> 1:0`, `grass_block -> 2:0`, `chest -> 54:2`, `spruce_stairs -> 134:7`, `hopper -> 154:0`, `redstone_block -> 152:0`, `deepslate -> 526:0`, `cherry_planks -> 556:0`, `copper_block -> 536:0`, `obsidian -> 49:0`.

---

## 5. Compilación y pruebas

- **Builds Xbox (bajo `BUILD.lock` + `Set-DepsCodepage`):**
  - `build\xbox-release` → OK (`OptiCraft.iso`, 2547 ficheros, 104,054,944 bytes).
  - `build\xbox-release-exp` → OK (`OptiCraft.iso`, 2547 ficheros, 104,091,808 bytes).
- **Prueba en vivo contra `servidor-26.2` (puerto 25568, Java 25):**
  - Nota: se probó mediante cliente TCP protocolo 776 (`scratch/test_26_2.py`) reproduciendo byte a byte los paquetes de `ModernJavaAdapter.cpp` contra `servidor-26.2` real (no con mando interactivo en xemu).
  - Resultados medidos en `servidor-26.2`:
    1. Login + Configuration + Play (compresión 256) OK (`eid=121`).
    2. Entidades invocadas (`pig=212`, `item=213` con `PickupDelay`, `arrow=214`): ataque `ServerboundAttackPacket(id=1, 212)` al cerdo aceptado; ataques a `item`, `arrow` y propio `eid` bloqueados por el filtro → **0 desconexiones**.
    3. Apertura de cofre (`OpenScreen wid=1 menuType=2`, `SetContent wid=1 stateId=1 slots=63`) OK.
    4. Mover ítem al cofre (`container_click` con `HashedStack.EMPTY` + `stateId=1` + `VarInt wid`): recibido `SetCursorItem` (`cursor_updates=1`) y `SetSlot` (`set_slot=6`), **0 errores de decodificación**.
    5. Shift-click (`mode=1 QUICK_MOVE`) en slot 0 del cofre → OK, **0 desconexiones**.
    6. Tirar ítem fuera del cofre (`slot=-999, btn=1, mode=0`) → OK, **0 desconexiones**.
    7. Cerrar cofre (`container_close` `VarInt wid`) y tirar ítem con Q (`player_action` `DROP_ITEM=4`) → OK, **0 desconexiones**.
  - Log del servidor 26.2: **0** `Failed to decode`, **0** `invalid entity`, **0** excepciones.
  - `servidor-26.2` detenido limpiamente (`stop`, sin procesos `java` activos) y `BUILD.lock` liberado.

---

## 6. Paridad (pendiente para otras consolas/ramas, no tocadas aquí)

- **Xbox 1.2.5 (`wt-opti30`)** y **PS2 1.5.2 (`wt-152-ps2`)** — ambas comparten `ModernJavaAdapter` y `NetworkManager`:
  1. Portar commit `7e3cff60` (`ModernJavaAdapter.h/.cpp`):
     - `nonAttackableEntityIdsForProto` + `isNonAttackableEntityType` + spawn nativo `Packet21`/`Packet23(60)`/`Packet26` en `cbAddEntity` + `skipLpVec3` (`773+`) + filtro en `writePlay case 7`.
     - `container_click` `HashedStack.EMPTY` (`770+`), `ItemStack.EMPTY` (`766..769`), `VarInt` `CONTAINER_ID` (`768+`), `containerStateIds_`, `cbSetCursorItem`, `carriedItem` de `cbSetContent`, `cbOpenScreen` shift `767+` y `stateLock_`.
     - Nota para PS2: comprobar si `std::mutex` en `ModernJavaAdapter.h` debe sustituirse por `PlatformMutex` en PS2 (como `NetworkManager.h`).
  2. Portar commit `28900bab` (`NetworkManager.cpp` + `Minecraft.cpp`): vaciado de `sendQueue` en `networkShutdown`, liberación explícita + log `cleanup done` en `~NetworkManager`, y limpieza de `PlayerControllerMP` cuando `theWorld == nullptr && worldsToDelete.empty()`.
  3. **Tablas `.ocproto`:** `java_777.ocproto` (`ccdd6aae`) aplica a **PS2 1.5.2 (`wt-152-ps2`)** (mismo esquema 1.5.2 + NewFeatures). **NO** copiar `java_777.ocproto` a `wt-opti30` (1.2.5 usa su propio mapa de IDs 1.2.5/erluza).
