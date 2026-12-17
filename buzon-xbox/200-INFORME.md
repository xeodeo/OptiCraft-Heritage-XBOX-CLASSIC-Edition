# 200 — Informe agy: movimiento, combate, velocidad, animación y equipo de entidades en 1.13–26.3

- **Rama y commit:** `agy-movimiento` @ **`d5d78895`** (creada desde `e6df4bfa` en `wt-agy-escudo`).
- **Trabajo del 199 guardado:** commiteado limpio en la rama `agy-red61-faseB` @ **`917fb302`** (`ModernJavaAdapter` en protocolo 61 directo + helpers en `JavaNettyPipeline`, sin tocar aún el resto de traductores). Listo para rebasar sobre esto al retomar el 199.
- **Compilación:** `xbox-release` y `xbox-release-exp` (`BUILD_BOTH_RC=0`), más `xbox-exp-test` para pruebas en `xemu`.

---

## 1. Cambios implementados

### `src/net/minecraft/src/protocol/ModernJavaAdapter.h` y `ModernJavaAdapter.cpp`
- **Tabla por protocolo `entityMoveIdsForProto(int proto)` (393..777):** IDs exactos extraídos de PrismarineJS `minecraft-data` (`buzon-xbox/200-datos/protocol-pc_*.json`, 393..775) y Mojang `--reports` (`buzon-xbox/193-datos/26.2` y `26.3`, 776..777) cubriendo 19 rangos de protocolo:
  - `move_entity_pos` / `move_entity_pos_rot` / `move_entity_rot` (`i16` en unidades `1/4096` en todo `393..777`) → `Packet31RelEntityMove` / `Packet33RelEntityMoveLook` / `Packet32EntityLook`, con fallback automático a `Packet34EntityTeleport` si el delta en `1/32` no cabe en `[-128, 127]`.
  - `teleport_entity` (y `entity_position_sync` en `proto >= 768`, con `f64` pos + `f64` vel + `f32` yaw/pitch + `i32` flags relativos en `teleport_entity`) → `Packet34EntityTeleport` (+ `Packet28EntityVelocity` si trae velocidad no nula).
  - `rotate_head` → `Packet35EntityHeadRotation`.
  - `set_entity_motion`: `3×i16` (`< 773`) y `LpVec3` decodificado al bit (`>= 773`, verificado con `javap` sobre `net.minecraft.network.LpVec3::read` de `servidor-26.2/server.jar`, también usado al spawnear en `cbAddEntity`) → `Packet28EntityVelocity` (aplica a mobs, ítems, jugadores y al propio jugador local `entityId_`).
  - `entity_event` (`i32 eid, i8 status`) → `Packet38EntityStatus` (status `2` hurt, `3` death, `6/7` taming, `10` eating, etc.).
  - `hurt_animation` y `damage_event` (`proto >= 762`, 1.19.4+) → `Packet38EntityStatus(eid, 2)` con deduplicación por entidad de `100 ms` (`emitEntityHurtDedup`) para evitar doble sonido cuando el servidor emite ambos en el mismo tick.
  - `animate` → `Packet18Animation` remapeado al protocolo nativo (`0/3` swing → `1`, `1` hurt `<762` → `2`, `2` leave bed → `3`, `4` crit → `6`, `5` magic crit → `7`).
  - `set_equipment` (`< 735` VarInt slot único; `>= 735` `topBitSetTerminatedArray` de `i8 slot + Slot`) → `Packet5PlayerInventory` (protocolo 61 con `ItemStack` completo vía `table_.mapItem`; mapea `0→0`, `2..5→1..4`, ignora `1` offhand y `>=6`).
  - `set_passengers` → `Packet39AttachEntity` (montar y desmontar con `-1`, rastreando `vehiclePassengers_`, válido para el jugador local y entidades). `set_entity_link` (`attach`) se consume limpiamente (correas en 1.9+).
- **Tracking de posición sin deriva (`TrackedEntity`, sin mutex en el hilo de lectura):**
  - Guarda coordenadas exactas del servidor en `1/4096` (`x4096/y4096/z4096`) y las últimas emitidas al cliente en `1/32` (`sentX32/Y32/Z32`), evitando pérdida de sub-píxeles en desplazamientos lentos.
  - Entidades `ModernEntityKind::Skip` se marcan `skip=true` y descartan todos sus paquetes.
  - Ítems y orbes XP diferidos en `pendingObjects_` (`spawned=false`) acumulan su posición y velocidad hasta que llega `SetEntityData`, momento en el que spawnean ya en su posición actual y emiten su `Packet28EntityVelocity` inicial.
  - Limpieza en `cbJoinGame`, `cbRespawn` y `cbRemoveEntities`.
- **Construcción directa de `Packet*` (sin `ByteWriter`/`std::istringstream`):**
  - `Packet31/32/33/34/35/28/38/18/39` se instancian directamente con `std::make_unique<Packet...>()`, evitando la sobrecarga de `istringstream` en tráfico de 20 pkt/s por mob.

### `src/net/minecraft/src/EntityOtherPlayerMP.h` y `EntityOtherPlayerMP.cpp`
- **Arreglo detectado en prueba `xemu`:** `NetClientHandler::handlePlayerInventory` (`Packet5`) llama a `EntityLiving::setCurrentItemOrArmor(slot, stack)` cuando `entity->isLiving()` es cierto, pero `EntityOtherPlayerMP` solo sobrescribía `outfitWithItem` y dejaba los ítems de otros jugadores en `EntityLiving::equipment[]` en vez de `inventory->mainInventory`/`armorInventory` (que es lo que dibuja `RenderPlayer`).
- Sobrescrito `EntityOtherPlayerMP::setCurrentItemOrArmor(int_t, ItemStack *)` para escribir en `inventory` (preservando NBT/tinte/encantamientos), y `outfitWithItem` delega en él. Con esto los demás jugadores ya muestran su armadura y espada en mano en 1.5.2, 1.12.2, 1.20.1 y 26.2.

---

## 2. Verificación en `xemu` (1.20.1 copia `:25572` y 26.2 `:25568`)

Nunca se tocaron los servidores del usuario (`:25569`, `:25570`, `:25571`).

| Servidor | `freeKB` (mín / fin) | `nan` / `[X87]` / `main stuck` / kicks | Coste CPU por paquete (`[moveperf]`) | Evidencia visual (`buzon-xbox/200-fotos/`) |
|---|---:|---:|---|---|
| **1.20.1 copia** (`:25572`, proto 763) | `30296 / 30296` | `0 / 0 / 0 / 0` | **`11.18 us/pkt`** (`44.74 ms` en `4000` pkts) | Mobs + `BotLive` con casco oro, pechera hierro y espada diamante andando/haciendo swing (`equipok-1.20.1-01-walk-t0.png` → `02-walk-t3.png`); ítem cayendo (`clean-1.20.1-03-item-air.png` → `04-item-landed.png`); golpe rojo + empujón + muerte (`hit1201-08.png`, `hit1201-10.png`, vaca pasó de `10.0f` a `3.0f` HP por espadazo de diamante). |
| **26.2** (`:25568`, proto 776) | `17024–18856` | `0 / 0 / 0 / 0` | **`5.17–9.73 us/pkt`** (`43.98 ms` en `8500` pkts; `131.34 ms` en `13500` pkts ≈ **< 0.4% CPU** con ~300 pkts/s) | Mobs andando y girando cabeza (`clean-26.2-01-walk-t0.png` → `02-walk-t3.png`); `BotLive` cruzando la arena y haciendo swing (`botok-26.2-01-walk-t0.png` → `05-combat-04.png`); ítem aterrizado (`clean-26.2-04-item-landed.png`); destello rojo + empujón (`LpVec3`) + cerdo/zombi cayendo de lado en animación de muerte (`clean-26.2-05-combat-04.png`, `05-combat-05.png`, `05-combat-07.png`). |

---

## 3. Paridad para otras consolas / versiones

1. **PS2 1.5.2 (`wt-152-ps2`):**
   - Portar los 4 ficheros tal cual (`ModernJavaAdapter.h/.cpp` y `EntityOtherPlayerMP.h/.cpp`): no usa código específico de Xbox, respeta el presupuesto de RAM (`trackedEntities_` acotado a 4096 entradas y `Packet*` directo sin `istringstream`, vital en EE 294 MHz).
   - El arreglo de `EntityOtherPlayerMP::setCurrentItemOrArmor` también arregla armadura/espada de otros jugadores en PS2 1.5.2.
2. **Xbox 1.2.5 (`wt-opti30`, protocolo nativo 29):**
   - Portar `ModernJavaAdapter.h/.cpp` ajustando únicamente 2 detalles al formato 29:
     - `Packet5PlayerInventory` en 29 es `(i32 eid, i16 slot, i16 itemId, i16 damage)` sin `count` ni `nbtLen` (usar `pushNative(5, ...)` con esos 4 campos).
     - En 1.2.5 `EntityOtherPlayerMP` ya recibe `outfitWithItem(slot, itemId, damage)` desde `NetClientHandler::handlePlayerInventory`, así que no hace falta `setCurrentItemOrArmor` en 1.2.5.
     - Comprobar que `Packet31/32/33/34/35/28/38/18/39` tienen los mismos campos en `wt-opti30` (en 1.2.5 y 1.5.2 su layout binario y campos C++ son idénticos).
