# Informe 185 (agy) — Mobs y objetos cruzan el portal del Nether (Xbox 1.5.2)

- **Rama / worktree:** `agy-mobs-portal` en `wt-agy-escudo` (desde `defbbad2`)
- **Commit:** `3fe401ce`

## Causa
- `Entity::setInPortal()` era un método vacío (`Entity.cpp:1711` antes del cambio). Solo `EntityPlayer::setInPortal()` y `EntityPlayerSP::onLivingUpdate()` gestionaban `inPortal` / `timeUntilPortal` y llamaban a `Minecraft::usePortal()`.
- Como el port solo mantiene **una dimensión cargada a la vez** (cliente+servidor integrados por límite de 64 MB / 32 MB), una entidad no puede instanciarse directamente en otro `WorldServer` como en Java 1.5.2 (`Entity.travelToDimension`).
- Además, `EntityMinecart::onUpdate()` no llama a `Entity::onUpdate()` (igual que en Java), `EntityMinecart::setEntityDead()` soltaba el inventario al marcarse muerto, y `EntityThrowable::onUpdate()` detonaba `onImpact()` al golpear `Block::portal` en vez de llamar a `setInPortal()`.

## Diseño
1. **Tiempo y cooldown fieles a Java 1.5.2 (`mcp-diff/src152`):**
   - Verificado en `mcp-diff/src152/net/minecraft/src/Entity.java:306` y `:1286`: para entidades no-jugador `getMaxInPortalTime()` devuelve `0` (cruzan en el primer tick dentro del portal, indispensable para flechas, objetos lanzados, carros en raíles y mobs que pasean) y `getPortalCooldown()` devuelve `900` ticks (45 s) para evitar rebotes al aparecer en el portal destino. Solo `EntityPlayer.java:203` usa 80 ticks (~4 s) en supervivencia y cooldown 10.
   - `timeUntilPortal` e `inPortal` se suben de `EntityPlayer` a `Entity` junto con `timeInPortalTicks` (`field_82153_h`) y `teleportDirection`. `EntityPlayer` conserva su camino existente en `EntityPlayer::setInPortal()` / `EntityPlayerSP::onLivingUpdate()` sin tocarlo (`Entity::onEntityUpdate` salta `tickPortal()` si `isPlayer()`).
   - Monturas/jinetes y jefes multiparte: `BlockPortal::onEntityCollidedWithBlock` sigue exigiendo `ridingEntity == nullptr && riddenByEntity == nullptr`, y `Entity::travelToDimension` también filtra `isPlayer()`, `hasParts()` (`EntityDragon`) y entidades montadas/montando.
   - Carros con cofre/tolva: `EntityMinecart::dropContentsWhenDead` (Java `EntityMinecartContainer.java:127`) evita duplicar el inventario al cruzar; `EntityMinecart::onUpdate()` llama a `tickPortal()` como en `EntityMinecart.java:179`.
   - Proyectiles lanzables (`EntityThrowable.cpp:218`): golpear `Block::portal` llama a `setInPortal()` en vez de `onImpact()`.

2. **Cola persistente por dimensión (`PortalTransferQueue`, código común sin `#if PLATFORM_XBOX`):**
   - Subclase de `MapDataBase` guardada con `MapStorage` en `<mundo>/data/portal_queue.dat` mediante `PlatformStorage` (compatible con Xbox FATX, PS2 Memory Card, PC y `nosave:`).
   - Guarda solo el NBT completo (`Entity::addEntityID` / `writeToNBT`, conservando vida, nombre, color de ovejas, dueño/collar de lobos, inventario/color/silla de chocobos y carga de carros), más coordenadas destino escaladas (`x/8, z/8` hacia `-1`; `x*8, z*8` hacia `0`, acotadas a `[-29999872, 29999872]`), rotación, dirección de entrada y cooldown.
   - Límite de RAM: `kMaxPendingPerDimension = 64` entradas por dimensión destino. Si se llena, no borra la entidad: la deja en el mundo origen con cooldown y avisa con `MC_LOG_WARN("portal", ...)`.
   - Cero sobrecarga en mundos sin traspasos: `portalQueueMissingOnDisk` evita releer disco tras la primera comprobación y `entityPortalTeleporter` solo se crea si hay entradas pendientes para la dimensión activa.

3. **Entrega sin tirones ni generación síncrona de chunks:**
   - Al cruzar el jugador (`Minecraft::usePortal`):
     1. Antes de crear `destinationWorld`, `oldWorld->flushInPortalEntities(targetDimension)` encola cualquier mob/objeto ya en el portal en ese mismo tick.
     2. `World::World(World *world, WorldProvider *)` transfiere en memoria `PortalTransferQueue` de `oldWorld` a `destinationWorld` (`transferPortalQueueTo`), evitando leer datos viejos de disco (porque `oldWorld->saveWorldIndirectly()` ocurre después) y funcionando también en `nosave:`.
     3. Justo tras `portalTeleporter->placeInPortal(theWorld, thePlayer)`, `drainPendingPortalEntities()` saca las entradas de esa dimensión aprovechando la caché del `Teleporter` del jugador.
   - En ticks normales (`World::tick()`, cada 10 ticks y máximo 8 entidades por lote), si la dimensión activa tiene entradas pendientes y el chunk destino está cargado (o un jugador está a <= 128 bloques), se colocan con `Teleporter::placeQueuedEntityInPortal()`.
   - `Teleporter::findNearestPortalInLoadedChunks()` recorre solo chunks ya cargados (`getChunkIfExists`) usando `std::memchr` sobre `ExtendedBlockStorage::func_48692_g()` (cubre Y 0..255 sin cargar ni generar ningún chunk) y verifica que la caché siga siendo `Block::portal`. Solo crea un portal nuevo si los chunks de `±20` bloques ya existen en memoria.
   - `Teleporter::placeEntityAtPortalCoords()` replica `Teleporter.java:100-188` (centrado hacia el lado libre, rotación de `motionX`/`motionZ` y `rotationYaw` vía `Direction`, altura `portalY + yOffset + 0.1` para no asfixiar mobs altos ni encajar carros/items en la obsidiana).
   - Log por red: `MC_LOG_INFO("portal", "queued ...")` al encolar y `MC_LOG_INFO("portal", "spawned ...")` al sacar.

## Ficheros y líneas
- `src/net/minecraft/src/PortalTransferQueue.h:1-54` — estructura `PendingPortalEntity` y `PortalTransferQueue` (`kMaxPendingPerDimension = 64`).
- `src/net/minecraft/src/PortalTransferQueue.cpp:1-125` — cola y serialización NBT (`Pending` list).
- `src/net/minecraft/src/Direction.h:17-25`, `src/net/minecraft/src/Direction.cpp:19-29` — `rotateRight`, `rotateLeft`, `getMovementDirection`.
- `src/net/minecraft/src/Entity.h:190-200,273-274,363-369`, `src/net/minecraft/src/Entity.cpp:319-322,468-473,1722-1794` — estado de portal, `getMaxInPortalTime`, `getPortalCooldown`, `setInPortal`, `tickPortal`, `travelToDimension`.
- `src/net/minecraft/src/EntityPlayer.h:275-278` — eliminados los campos duplicados `timeUntilPortal`/`inPortal` (heredados de `Entity`).
- `src/net/minecraft/src/EntityMinecart.h:42,92-94`, `src/net/minecraft/src/EntityMinecart.cpp:283-346` — `dropContentsWhenDead`, `travelToDimension`, `tickPortal()` en `onUpdate()`.
- `src/net/minecraft/src/EntityThrowable.cpp:218-231` — entrada en `Block::portal` sin `onImpact()`.
- `src/net/minecraft/src/Teleporter.h:30-45`, `src/net/minecraft/src/Teleporter.cpp:136-431` — `findNearestPortalInLoadedChunks`, `placeEntityAtPortalCoords`, `placeQueuedEntityInPortal`.
- `src/net/minecraft/src/World.h:68-69,714-720,769-772`, `src/net/minecraft/src/World.cpp:536,5989-6002,7814-8054` — `getPortalTransferQueue`, `enqueueEntityForPortalTransfer`, `flushInPortalEntities`, `transferPortalQueueTo`, `drainPendingPortalEntities` y drenado periódico en `World::tick()`.
- `src/client/Minecraft.cpp:150,2890-2894,3008-3011` — `flushInPortalEntities` antes de crear `destinationWorld` y `drainPendingPortalEntities` tras `placeInPortal`.

## Pruebas realizadas
- Compilación limpia (`--clean-first`, código de páginas verificado contra `rules.ninja` y bajo `BUILD.lock`) de `xbox-release` y `xbox-release-exp`: ambos completados con exit code `0`, 0 errores y 0 avisos en los ficheros nuevos/modificados; `.ninja_deps` verificados (`459924` B y `716984` B) y `OptiCraft.iso` generado.
- **No probado todavía en consola/xemu:** falta prueba en juego (cerdo/oveja teñida/lobo con collar/chocobo con inventario/objeto/carro con cofre cruzando ida y vuelta + guardar/salir y revisar `MC_LOG_INFO("portal", ...)` en `xbox-net.log`).

## Lo que NO cubre y paridad
- **Portal del End (`BlockEndPortal`):** fuera del alcance del encargo (solo afecta al portal del Nether; `PortalTransferQueue` ya indexa por dimensión si se quiere ampliar después).
- **Multijugador (`multiplayerWorld == true`):** se omite a propósito (el servidor gestiona los cruces).
- **Jinetes montados:** como en Java 1.5.2, un mob con jinete (`riddenByEntity != nullptr`) no cruza mientras esté montado; al desmontar, cruza solo.
- **Paridad:** el cambio es código común sin guardas Xbox, listo para portar tal cual a `wt-build-152`, `wt-152-ps2` (PS2 1.5.2) y, si se desea, `wt-opti30` (Xbox 1.2.5, ajustando `Chunk` si difiere de Anvil). No se ha portado a esos árboles porque el encargo limita el trabajo a `wt-agy-escudo`.
