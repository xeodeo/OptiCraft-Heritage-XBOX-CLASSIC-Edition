# 194 — INFORME agy: portar 193 a 1.2.5 + ítems tirados y orbes XP con valor real (1.5.2 y 1.2.5)

## Commits por rama

- **1.5.2 (`wt-agy-escudo`, rama `agy-items-tirados` desde `ccdd6aae`):**
  - `25a63a18` — `ModernJavaAdapter: traduce item real y XP real en SetEntityData (y PlatformMutex)`
- **1.2.5 (`wt-agy-125`, rama `agy-125-paquetes` desde `db53bceb`):**
  - `5d1951e6` — `ModernJavaAdapter: porta 193 (attack/container_click 26.2) e item/XP real en SetEntityData`
  - `91ee0ac9` — `NetworkManager/Minecraft: limpia colas y PlayerControllerMP al desconectar`

Ninguna tabla `.ocproto` de `wt-agy-125` fue modificada.

---

## 1. Parte B — Ítems tirados con ítem real y orbes XP con valor real (1.5.2 y 1.2.5)

### Por qué se retrasa `Packet21`/`Packet26` hasta `SetEntityData` (y no `Packet40`)
- En **1.2.5 (`wt-agy-125/src/net/minecraft/src/EntityItem.cpp`)**, `EntityItem` guarda su `ItemStack` en el campo directo `item` inicializado por `Packet21PickupSpawn` y **no** usa `DataWatcher` (a diferencia de 1.5.2 que usa slot 10).
- En **ambas versiones (1.2.5 y 1.5.2)**, `EntityXPOrb::xpValue` tampoco usa `DataWatcher` y solo se inicializa en `Packet26EntityExpOrb`.
- Retrasar la emisión de `Packet21PickupSpawn` (para `ItemEntity`) y `Packet26EntityExpOrb` (para `ExperienceOrb` en `1.21.5+`) usando `pendingObjects_` hasta recibir `ClientboundSetEntityDataPacket` funciona de forma idéntica y exacta en **1.5.2 y 1.2.5**.

### Detalles de protocolo medidos (`server-26.2.jar` + `26.3/packets.json` + PrismarineJS `minecraft-data` `393..775`)
- `ModernWireTable`: añadidos `cbSetEntityData` (todos los rangos `393..777`: `63, 67, 68, 77, 80, 78, 82, 84, 86, 88, 93, 92, 97, 99` en 26.1/26.2, `101` en 26.3) y `cbAddExpOrb` (`1` en `393..761`, `2` en `762..769`, `-1` en `770+` donde Mojang eliminó el paquete dedicado y pasó a `AddEntity` + `SetEntityData`).
- **`ItemEntity.DATA_ITEM`** (comprobado en `Entity` + `ItemEntity` de `server-26.2.jar`):
  - Índice `8` en `1.17–26.3` (`proto >= 755`), `7` en `1.14–1.16.5` (`477..754`), `6` en `1.13–1.13.2` (`< 477`).
  - Serializador `EntityDataSerializers.ITEM_STACK`: `7` en `1.19.3–26.3` (`proto >= 761`, tras insertar `LONG` en `2`), `6` en `< 761`.
  - Se decodifica con `readWireSlot()` y se traduce con `table_.mapItem(wireItemId)` (con guarda `nativeItemExistsSafe`, fallback `{1, 0}`). Como `readWireSlot` extrae `wireItemId` y `cnt` **antes** de `skipSlotComponents1205()`, incluso ítems tirados con componentes complejos `1.20.5+` (p. ej. espadas encantadas) salen con su ítem nativo real y no como piedra.
- **`ExperienceOrb.DATA_VALUE`**:
  - En `< 770` (`1.13–1.21.4`): `cbAddExpOrb` emite `Packet26EntityExpOrb` con el `i16 xp` real y registra el EID en `entityKinds_` como no atacable.
  - En `>= 770` (`1.21.5–26.3`): `cbAddEntity` encola el orbe en `pendingObjects_` (`nativeObjType = 26`) y `cbSetEntityData` lee `idx == 8`, `ser == 1` (`INT`/`VarInt`) para emitir `Packet26EntityExpOrb` con el `xpValue` real (fallback `1` si se omite por ser valor por defecto).
- `skipEntityMetadataValue()` recorre los serializadores base de `Entity` (`0..7` + `POSE`/`OPT_UINT` en `18/19/20`), con fallback seguro a `Packet21(1:0)`/`Packet26(1)` si aparece un serializador desconocido antes del índice objetivo, y tope de 512 entradas en `pendingObjects_`.
- Además se sustituyó `std::mutex` por `PlatformMutex` (`platform/Mutex.h`) en `ModernJavaAdapter.h/.cpp` (petición de la revisión del 193 para port directo a PS2).

---

## 2. Parte A — Diferencias comprobadas en 1.2.5 (`wt-agy-125`)

- **Formatos nativos comprobados contra `readPacketData`/`writePacketData` de `wt-agy-125`:**
  - `Packet21PickupSpawn`, `Packet23VehicleSpawn`, `Packet26EntityExpOrb`, `Packet102WindowClick`, `Packet103SetSlot`, `Packet::readItemStack`/`writeItemStack`: **idénticos byte a byte** a 1.5.2.
  - `Packet52MultiBlockChange` (`NetClientHandler.cpp:652`): usa `(blockData & 0x0fff) >> 4`, suficiente para 1.2.5 (IDs `< 256`); no se tocó.
- **Diferencias adaptadas al portar:**
  1. `ModernJavaAdapter.cpp` (`buildPlayerLoginUuid`): en 1.2.5 se mantiene `const std::string &hex = MicrosoftAccounts::account().uuid;` (en 1.5.2 devuelve copia por valor).
  2. `NetworkManager.cpp` (`~NetworkManager`): en 1.2.5 los wrappers crypto de `NetworkManager.h:135-138` se llaman `cryptoInputStream_`, `cryptoOutputStream_`, `cryptoInputBuf_`, `cryptoOutputBuf_` (en 1.5.2 se llamaban `adapterCryptoInStream_`, etc.).
  3. `PlayerControllerMP`: comprobado que en `wt-agy-125` solo se instancia en `NetClientHandler.cpp:196` (`handleLogin`) justo antes de `changeWorld1`, igual que en 1.5.2; la limpieza añadida en `Minecraft.cpp:1985` con `theWorld == nullptr && worldsToDelete.empty()` es igual de segura.

---

## 3. Compilación y pruebas

- **4 builds Xbox compiladas y empaquetadas OK (bajo `BUILD.lock` + `Set-DepsCodepage` leyendo `CMakeFiles/rules.ninja`):**
  - `wt-agy-escudo/build/xbox-release` → `OptiCraft.iso` OK
  - `wt-agy-escudo/build/xbox-release-exp` → `OptiCraft.iso` OK
  - `wt-agy-125/build/xbox-release` → `OptiCraft.iso` OK
  - `wt-agy-125/build/xbox-release-exp` → `OptiCraft.iso` OK (1577 ficheros, 88,766,491 bytes)
- **Prueba en vivo contra `servidor-26.2` (puerto 25568, Java 25, cliente TCP protocolo 776 `scratch/test_194_items.py`):**
  Invocados 6 ítems tirados distintos (incluida una espada de diamante encantada con `minecraft:enchantments` `sharpness:3`) + 1 orbe de XP (`Value:17s`), decodificados `AddEntity (1)` + `SetEntityData (99)` y mapeados con las tablas `java_776.ocproto` de **1.5.2** y **1.2.5**:
  - `minecraft:diamond` x3 (`wire=926`) → `1.5.2=264:0` | `1.2.5=264:0`
  - `minecraft:apple` x5 (`wire=921`) → `1.5.2=260:0` | `1.2.5=260:0`
  - `minecraft:oak_planks` x12 (`wire=63`) → `1.5.2=5:0` | `1.2.5=5:0`
  - `minecraft:iron_sword` x1 (`wire=959`) → `1.5.2=267:0` | `1.2.5=267:0`
  - `minecraft:red_wool` x4 (`wire=254`) → `1.5.2=35:14` | `1.2.5=35:14`
  - `minecraft:diamond_sword` encantada x1 (`wire=964`) → `1.5.2=276:0` | `1.2.5=276:0`
  - `minecraft:experience_orb` (`Value=17`) → `Packet26EntityExpOrb` con `xpValue=17`
  - `pendingObjects_` al final = 0, 0 desconexiones.
- `servidor-26.2` detenido limpiamente (`stop`, 0 procesos `java` activos) y `BUILD.lock` liberado.

---

## 4. Paridad PS2 (`wt-152-ps2`)

- `ModernJavaAdapter` ya usa `PlatformMutex` (`platform/Mutex.h`) en ambos commits (`25a63a18` y `5d1951e6`), listo para portar directamente a PS2 sin cambiar `std::mutex`.
- Faltará portar a `wt-152-ps2`: `7e3cff60` + `28900bab` + `25a63a18` + `ccdd6aae` (`java_777.ocproto`).
