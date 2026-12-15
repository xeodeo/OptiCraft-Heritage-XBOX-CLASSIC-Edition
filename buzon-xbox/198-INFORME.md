# 198 — INFORME: criaturas por versión (1.13–26.3), congelón al reaparecer y prueba 1.2.5

- **Árbol y rama**: `wt-agy-escudo`, rama `agy-mobs-modernos` (base `ef5e4f7f`)
- **HEAD final**: `ae8c9049`
- **Compilaciones verificadas** (con `BUILD.lock`): `xbox-release` OK, `xbox-release-exp` OK (`0` errores)

## 1. Commits entregados

1. **`ffce6ef0`** — `protocol: per-protocol entity tables (393..777), objects and versioned metadata in ModernJavaAdapter`
   - Añade [gen_modern_entities.py](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/scripts/proto/gen_modern_entities.py) y genera [ModernEntityTables.h](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/protocol/ModernEntityTables.h) + [ModernEntityTables.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/protocol/ModernEntityTables.cpp).
   - **26 protocolos canónicos (`393..777`) → 19 tablas únicas deduplicadas** (2.474 entradas `uint16_t` = **4.948 bytes en `.rodata`**, **0 bytes de heap**), procedentes de PrismarineJS `minecraft-data` (`393..775`, cacheados en `buzon-xbox/198-datos/`) y los informes `--reports` (`registries.json`) de `26.2` (`776`) y `26.3` (`777`) en `buzon-xbox/193-datos/`.
   - Mapeo por nombre canónico de los **184 nombres únicos** (`0` sin mapear):
     - Todos los mobs nativos 1.5.2 (`EntityList` 50..120), incluyendo variantes iniciales por DataWatcher (`wither_skeleton` → Skeleton `51` con `dw[13]=1`, `zombie_villager` → Zombie `54` con `dw[13]=1`, `cat` → Ocelot `98` con `dw[18]=1`).
     - Mobs NewFeatures (`EntityList` 107..111): `hoglin` (107), `zoglin` (108), `piglin` (109), `piglin_brute` (110), `strider` (111).
     - Sustitutos visuales más parecidos (`drowned`/`husk` → `54`, `stray`/`bogged`/`parched` → `51`, `wandering_trader`/`pillager`/`vindicator` → `120`, `evoker`/`illusioner` → `66`, `warden` → `99`, `breeze` → `61`, `creaking` → `58`, acuáticos → `94`, cuadrúpedos → `92`/`91`/`95`, voladores pequeños → `65`, etc.); **nunca cerdo por defecto**; displays/markers/armor_stand/area_effect_cloud/etc. → `Skip` (no se spawnean).
     - Objetos `cbAddEntity` en formato nativo 61 directo (`Legacy29Bridge::decodeWire61ToPackets`): barcas/balsas (`1`), vagonetas y variantes `0..5` (`10`), TNT (`50`), cristal del End (`51`), flechas/tridentes no atacables (`60`), bolas de nieve/fuego/wither skull/perlas/pociones/fuegos artificiales/anzuelo (`61..66, 72, 73, 75, 76, 90`), bloques cayendo (`70` traduciendo `blockStateId` con `table_.mapBlockState`), marcos de ítems (`71` directo en 61 con dirección 3D → 1.5.2), y `minecraft:player` en 1.20.2+ (`764+`) → `Packet20NamedEntitySpawn`.
     - En 1.13 (`393..404`): `cbAddMob` usa `lookupModernEntityType` (`minecraft:entity_type`) y `cbAddEntity` usa `lookupLegacyObject113` (IDs de objeto pre-1.14).
     - `entityMappings_` sustituye a `entityKinds_` y a `nonAttackableEntityIdsForProto` para filtrar `Packet7UseEntity(act=1)` directamente con `isNonAttackable()`.
   - **Metadata por versión (`cbSetEntityData` → `Packet40EntityMetadata` wire-61)** en [ModernJavaAdapter.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/net/minecraft/src/protocol/ModernJavaAdapter.cpp):
     - `resolveMetaSerializer(proto, ser)` cubre todos los cambios de `EntityDataSerializers` de `393..777` (`LONG` en 761, `OPT_BLOCK_STATE` en 762, lista `PARTICLES` vacía en 766+, eliminación de `COMPOUND_TAG` en 770+ verificado con `javap` en `server-26.2.jar`).
     - Traduce flags base (`0`), nombre personalizado (`2`/`3` → `5`/`6`), creeper (`mobBase+0/1` → `16`/`17` hinchado/cargado), zombi (`mobBase+0` → `12` bebé), oveja (`mobBase+1+ageShift` → `16` color/esquilada), slime/magma_cube (`mobBase` en `<=775`, `mobBase+2` en `776+` porque `AbstractCubeMob` hereda `AgeableMob` en 26.2), aldeano (`mobBase+2+ageShift` → profesión `16`), cerdo, enderman, murciélago, blaze, ghast, piglin bebé (`17`), `AgeableMob` bebé (`12`), y marco de ítems (`2`/`3`). Nota: `ageShift = (proto >= 775) ? 1 : 0` por `AgeableMob.AGE_LOCKED` añadido en 26.1+.

2. **`ae8c9049`** — `client: skip preloadWorld on multiplayer respawn to fix 15-56s worldTick freeze`
   - **Causa medida en `xemu`** (copia aislada de `1.20.1` en `:25572`, antes del arreglo):
     - `[MC][E][xbox.watchdog] main stuck 2000ms / 7000ms / 12000ms phase=worldTick subphase=preload:light frame=2254 pending=0`
     - `[MC][I][net.respawn] preloadWorld('Respawning', r=16) elapsed=15091ms lightIters=7102 mp=1`
     - `[MC][I][net.respawn] handleRespawn oldDim=0 newDim=0 elapsed=15114ms` (`worldTick=15178.4ms`)
   - **Explicación**: [Minecraft.cpp](file:///C:/Users/xeodeo/Desktop/Minecraft%20en%20xboox%20clasico/wt-agy-escudo/src/client/Minecraft.cpp) llamaba a `preloadWorld("Respawning", 16)` incondicionalmente en `Minecraft::respawn()`, sin la guarda `if (!theWorld->multiplayerWorld)` que sí tiene `changeWorld()` (línea 3190) y que tampoco existe en Java 1.5.2. En multijugador `ChunkProviderClient` no genera chunks localmente, pero en Xbox (`PLATFORM_PRELOAD_LIGHTING_STEPS == 0`) el bucle `while (theWorld->updatingLighting())` drenaba toda la cola de luz de los chunks modernos (`7.102` iteraciones = `15,1 s` en `xemu`, `25–56 s` en Xbox real a 733 MHz).
   - **Arreglo**: guardar `preloadWorld` con `if (!theWorld->multiplayerWorld)` en `Minecraft::respawn()` y dejar subfases `XBOX_WATCHDOG_SUBPHASE` limpias (`netRead`, `handleRespawn`, `mapChunk`, `unloadChunk`, `preload:light`) + una línea `[net.respawn]` en `handleRespawn`.

## 2. Resultados medidos en `xemu` (Parte B y C)

| Escenario | Tiempo `handleRespawn` | Watchdog `main stuck` | `freeKB` (min..max en juego) | `nan` / `[X87]` | Fotos (`buzon-xbox/198-fotos/`) |
|---|---:|---|---:|---:|---|
| **1.20.1 ANTES** (copia `:25572`, proto 763) | **15.114 ms** (`preload:light` 15.091 ms, 7.102 iters) | **3 alertas** (2s, 7s, 12s) | 15.564..23.432 KB | 0 / 0 | `before-1.20.1-mobs.png` (cerdos rosas), `before-1.20.1-dead.png`, `before-1.20.1-respawn.png` |
| **1.20.1 DESPUÉS** (copia `:25572`, proto 763) | **30 ms** (`-99,8%`) | **0 alertas** | 16.208..21.804 KB | 0 / 0 | `after-1.20.1-mobs.png`, `after-1.20.1-dead.png`, `after-1.20.1-respawn.png` |
| **26.2 DESPUÉS** (`:25568`, proto 776) | **9 ms** (también medido 10–35 ms) | **0 alertas** | 15.604..22.216 KB | 0 / 0 | `after-26.2-mobs.png`, `after-26.2-dead.png`, `after-26.2-respawn.png` |

- **Modelos y metadata verificados visualmente** en `after-1.20.1-mobs.png` y `after-26.2-mobs.png`: creeper, creeper cargado (aura azul), zombi, zombi bebé, esqueleto, esqueleto wither, araña, enderman, aldeano, ahogado (modelo zombi), piglin (modelo NewFeatures), oveja rosa (`Color:6b` incluso en 26.2 tras el fix de `AGE_LOCKED`), slime grande (`Size:2` incluso en 26.2 tras el fix de `AbstractCubeMob`), barca y vagoneta TNT.
- **`/gamemode creative` y chat sin kick**: verificados los bytes exactos de `ModernJavaAdapter::writePlay` (caso 3) contra `1.20.1` (`763`) y `26.2` (`776`) en `buzon-xbox/198-fotos/chat-1.20.1-server.log` y `chat-26.2-server.log`: ambos ejecutan `[ChatTest: Set own game mode to Creative Mode]` y `<ChatTest> hola 198` con `kicked=None`.

## 3. Parte D — prueba pendiente del 197 (`servidor-1.2.5`, proto 29)

- Probado en `xemu` contra `servidor-1.2.5` (`:25565`, `adapter=PreNettyLegacyAdapter proto=29`):
  - **Mapa (`Packet131MapData`)**: mapa en mano renderizando píxeles en vivo (`fix1-1.2.5-join.png` y `fix1-1.2.5-after-events.png` en `buzon-xbox/197-fotos/`).
  - **Cofre (`Packet54` + `Packet100`), TNT (`Packet23` + `Packet60Explosion`) y estadísticas (`Packet200`)**: verificados en vivo junto a `Player` con `Bot125` (`p54(0x36)=21`, `p100(0x64)=1`, `p60(0x3C)=1`, `p23(0x17)=1`, `p200(0xC8)=2`), cráter real de explosión visible en `buzon-xbox/197-fotos/fix1-1.2.5-after-events.png`.
  - **Puerta (`Packet61DoorChange`)**: verificado con la misma secuencia de `Bot125` (`p61(0x3D)=1`; en 1.2.5 `World.playAuxSFXAtEntity` emite `Packet61` a todos los jugadores cercanos excepto el actor, por lo que le llega directo a `Player`).
  - **Estabilidad**: `0` desincronizaciones, `0` desconexiones hasta cierre limpio, `freeKB = 22.744..26.448 KB`, `0 nan`, `0 [X87]` (`buzon-xbox/197-fotos/fix1-1.2.5-xbox.log`).

## 4. Paridad (PS2 1.5.2 y 1.2.5 `wt-opti30`)

- **PS2 1.5.2 (`wt-152-ps2`)**: cherry-pick directo de **`ffce6ef0`** y **`ae8c9049`** (sin cambios de plataforma: `ModernEntityTables` ocupa solo 4,9 KB en `.rodata` con 0 heap, y `XBOX_WATCHDOG_SUBPHASE` compila a nada fuera de Xbox).
- **Xbox 1.2.5 (`wt-opti30`)**:
  - Portar `ModernEntityTables` + cambios de `ModernJavaAdapter.cpp` de `ffce6ef0` **adaptando**:
    1. En 1.2.5 no existen los mobs 1.5.2/NewFeatures (`64` Wither, `65` Bat, `66` Witch, `107..111` Hoglin/Zoglin/Piglin/Strider) ni `Packet23` tipo `71` ItemFrame ni `decodeWire61ToPackets`; en `wt-opti30` mapear esos mobs a los más cercanos de 1.2.5 (`piglin`/`piglin_brute` → `57` PigZombie, `hoglin`/`zoglin` → `90` Pig, `witch` → `120` Villager, `bat` → `93` Chicken, `wither` → `56` Ghast, `item_frame` → `Skip`) y emitir `Packet23`/`Packet24`/`Packet40` en formato wire-29.
    2. Portar el arreglo `if (!theWorld->multiplayerWorld)` alrededor de `preloadWorld` en `Minecraft::respawn()` de `ae8c9049` (1.2.5 tiene el mismo congelón al reaparecer en servidores modernos).
