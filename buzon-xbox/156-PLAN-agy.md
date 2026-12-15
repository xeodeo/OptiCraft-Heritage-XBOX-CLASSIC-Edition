# Plan Fase A (Encargo 156) — Bloques opcionales 26.3 de erluza en nuestra 1.5.2 (Xbox clásica + PS2)

Fecha: 03-12-2026
Rama destino: `port152-ps2` (`wt-152-ps2`, HEAD `f4556ecb`)
Referencia origen: `OptiCraftHeritageEdition` (`erluza/main`, últimos commits `7dfa6be1`, `997144c6`)
Alcance Fase A: **solo diseño/auditoría, cero cambios de código**.

---

## 1. Encaje de los 360+ bloques y presupuesto de RAM (PS2 32 MB / Xbox 64 MB)

### 1.1 Inventario real de `erluza/main` (`NewFeaturesData.h`)
- **`kNewFeatureDefs`**: **360 definiciones de bloque**:
  - `kind 0` (opacos): 233
  - `kind 1` (cutout / hojas / brotes): 14
  - `kind 2` (vidrio teñido): 16
  - `kind 3` (tinted glass): 1
  - `kind 4` (camas de colores): 16
  - `kind 5` (carteles de pie): 12
  - `kind 6` (carteles de pared): 12
  - `kind 7` (escaleras): 56
  - Distribución por atlas (`textureSet`): 142 en `/newfeatures.png` (`0`), 16 camas (`1`), 24 carteles (`2`), 178 en `/newfeatures2.png` (`3`).
- **`NewFeatureStairDisplay`**: **4 bloques auxiliares** para mostrar las 56 escaleras en creativo con daño `0..15` (4 × 16 = 64 slots).
  - **Total IDs de bloque**: **364**.
- **Objetos (no bloque)**:
  - `kNewFeatureItemDefs`: **28** (16 camas + 12 carteles).
  - `kNewFeatureCraftItemDefs`: **25** (lingotes/pepitas/cobre crudo, herramientas y armaduras de cobre y netherita, y **2 lanzas**: `copper_spear`, `netherite_spear`).
  - **Total IDs de objeto nuevos**: **53**.

### 1.2 Por qué NO se pueden copiar tal cual los IDs de erluza
Erluza usa:
- Bloques en `125–169` (41), `170–255` (85), `300–355` (56 escaleras), `2000–2177` (178 bloques del atlas 2) + 4 `StairDisplay` en `166–169`.
- Objetos en raw `2000–2027` (`shiftedIndex = 2256–2283`) y `2030–2054` (`shiftedIndex = 2286–2310`).

En nuestra **1.5.2** (y pensando en **1.6.4 → 1.7.10 → 1.12.2**), copiar esos IDs provocaría **5 colisiones directas**:
1. **Vanilla 1.5.2 (`0–158`)** choca con `125–158` de erluza (tinted glass, camas, carteles).
2. **Vanilla 1.6.4 (`159, 170–173`) y 1.7–1.12.2 (`159–255`)** chocan con `159–255` de erluza.
3. **ChocoCraft bloques (`210–212`)** chocan con `170–255` de erluza.
4. **ChocoCraft objetos (`ITEM_FIRST_RAW = 1900..1921` → `shiftedIndex = 2156..2177`)** chocan con los `ItemBlock` del atlas 2 de erluza (`2000–2177`).
5. **Discos vanilla 1.5.2 (`record13..record11`, raw `2000..2010` → `shiftedIndex = 2256..2266`)** chocan con `NewFeatureBedItem(2000..2015)` (`shiftedIndex = 2256..2271`).

### 1.3 Comparativa de estrategias para encajar los 364 bloques

| Opción | Descripción | Encaje 1.6.4–1.12.2 | Coste RAM tablas estáticas (PS2 / Xbox) | Valoración |
|---|---|---|---|---|
| **A (Recomendada): `BLOCK_REGISTRY_SIZE = 1024` + nibble `Add` Anvil** | Subir `BLOCK_REGISTRY_SIZE` de `256` a `1024` en consola (`Item::ITEM_LIST_SIZE` ya es `4096`). Reservar `0..255` íntegro para vanilla 1.5.2–1.12.2. Colocar los **364 bloques NewFeatures contiguos en `512..875`** y los **53 objetos en raw `2044..2096` (`shiftedIndex 2300..2352`)**. | **100 % limpio**: `0..255` libre para 1.6.4..1.12.2; `256..511` libre para objetos vanilla (hasta ~453 en 1.12.2); quedan 148 IDs de bloque libres (`876..1023`) para mods futuros. | **PS2: ~45 KB** (+34 KB sobre 256)<br>**Xbox: ~27 KB** (+20 KB sobre 256) | **Mejor equilibrio** entre RAM en PS2 (32 MB), compatibilidad 1:1 con `NewFeaturesData.h` y camino limpio hacia 1.6.4–1.12.2. |
| **B: `BLOCK_REGISTRY_SIZE = 4096` + nibble `Add` Anvil** | Igual que A, pero igualando `BLOCK_REGISTRY_SIZE = 4096` en todas las plataformas (como PC y erluza). Bloques NewFeatures igualmente en `512..875` (sin tocar `0..255` ni `2156..2267`). | **100 % limpio** y sin límite de 1024 jamás. | **PS2: ~180 KB** (+169 KB sobre 256)<br>**Xbox: ~106 KB** (+100 KB sobre 256) | Viable en Xbox, pero regala ~135 KB de RAM estática innecesaria en PS2 (que va justa en 32 MB). |
| **C: Empaquetar variantes en metadatos para caber en `< 256`** | Agrupar 16 vidrios, 16 hormigones, 16 terracotas, etc. en metadata `0..15`. | Mala: aún compactando familias de 16 colores se ahorran ~65–75 IDs, pero **camas usan los 4 bits de meta** (orientación + cabecera + ocupada) y **56 escaleras usan 3 bits** (orientación + invertida), dejando **> 280 IDs irreductibles** frente a solo ~94 huecos libres bajo 256. | 0 KB de tablas, pero **no cabe en 256** sin mutilar contenido y además rompe la paridad 1:1 con erluza/`make_newfeatures_pak.py`. | **Descartada** como solución única (ni siquiera cabe). |

**Recomendación**: **Opción A (`BLOCK_REGISTRY_SIZE = 1024`)**, con un mapa limpio de IDs:
- `0..255`: bloques vanilla 1.5.2..1.12.2 (y ChocoCraft `210..212` temporalmente, ver §2).
- `256..511`: objetos vanilla 1.5.2..1.12.2 (en 1.12.2 llegan aprox. a 453).
- **`512..875`**: los **364 bloques `NewFeatures`** (360 de `kNewFeatureDefs` + 4 `StairDisplay`; sus `ItemBlock` viven en el mismo índice `512..875` de `Item::itemsList`, totalmente libre).
- `876..1023`: reserva para futuros bloques de mods (148 huecos).
- `2156..2177`: ChocoCraft items (sin cambios, raw `1900..1921`).
- `2256..2267`: discos vanilla 1.5.2 (raw `2000..2011`).
- **`2300..2352`** (raw `2044..2096`): los **53 objetos `NewFeatures`** (28 camas/carteles + 25 herramientas/armaduras/materiales).

> Nota técnica: en `NewFeaturesData.h` mantendremos la estructura generada por `make_newfeatures_pak.py`, añadiendo un remapeo determinista en tiempo de carga (o tabla de IDs renumerada contiguamente a partir de `512`) para no depender de editar 360 filas a mano cada vez que cambie el pak.

### 1.4 Desglose exacto de RAM en PS2 (32 MB) y Xbox (64 MB)

#### A) Tablas estáticas proporcionales a `BLOCK_REGISTRY_SIZE`
| Tabla | Bytes / entrada | @256 (actual) | @1024 (Opción A) | @4096 (Opción B) |
|---|---:|---:|---:|---:|
| `Block::blocksList` (`Block*`) + `lightOpacity` (`int`) + `lightValue` (`int`) + 11 arrays `bool` (`opaqueCubeLookup`, `canBlockGrass`, `useNeighborBrightness`, etc.) | 23 B | 5,8 KB | 23,0 KB | 92,0 KB |
| `Ps2BlockRenderInfo` (`int8 + uint8 + 3 bool + pad + int16[6]`, **solo PS2**) | 18 B | 4,5 KB | 18,0 KB | 72,0 KB |
| `PlatformBlockCollisionInfo` (`bool + uint8`) | 2 B | 0,5 KB | 2,0 KB | 8,0 KB |
| `NewFeatures::s_xrayBlock` (`bool`) | 1 B | 0,25 KB | 1,0 KB | 4,0 KB |
| `StatList::mineBlockStatArray` (si se sube a `BLOCK_REGISTRY_SIZE`, ver §1.5) | 4 B | 1,0 KB | 4,0 KB | 16,0 KB |
| **Total estático PS2** | **48 B** | **12,0 KB** | **48,0 KB (+36 KB)** | **192,0 KB (+180 KB)** |
| **Total estático Xbox** | **30 B** | **7,5 KB** | **30,0 KB (+22,5 KB)** | **120,0 KB (+112,5 KB)** |

#### B) Instancias `Block` / `Item` en heap
- 364 objetos `NewFeature*` + 364 `ItemBlock` + 53 objetos `Item*` ≈ **~90–110 KB** en heap (fijo una sola vez al arrancar, igual que el resto de bloques/ítems).

#### C) RAM dinámica de chunks — nibble `Add` (`blockMSBArray`) en Anvil
- Nuestra 1.5.2 **ya tiene `ExtendedBlockStorage::blockMSBArray`** (`NibbleArray(4096, 4)` = **2 KB por sección 16×16×16**, creado bajo demanda cuando se escribe un ID `>= 256`) y **ya guarda/carga el tag `"Add"`** en `AnvilChunkLoader.cpp`.
- **Con `NewFeatures = OFF`**: **0 bytes extra** en chunks.
- **Con `NewFeatures = ON`**:
  - En Overworld, `generateCopperOre` coloca mena de cobre (ID ≥ 512) en ~3–5 secciones por chunk → en PS2 con distancia por defecto `5×5` (25 chunks) supone **~150–250 KB**; en Xbox con `9×9` (81 chunks) **~500–800 KB**.
  - En Nether, `generateAncientDebris` toca 1–2 secciones por chunk → **~50–100 KB** en PS2.

#### D) Texturas (`newfeatures.pak`) — impacto en VRAM / RAM
- El pak contiene 4 atlas 256×256 (`newfeatures.png`, `newfeatures2.png`, `newfeatures_beds.png`, `newfeatures_items.png`) + 12 texturas de cartel (64×32) + 4 capas de armadura (64×32). (No cargamos `assets/gui/merchant.png` porque **LO NUESTRO MANDA** y conservamos nuestro trading/GUI 1.5.2).
- En **PS2** (GS VRAM 4 MB + paletas PSMT8), cada atlas 256×256 paletizado ocupa ~65 KB (~280–350 KB totales + buffers de descarga en RAM). En **Xbox** (64 MB UMA, RGBA8888), ~1,1 MB.
- **Optimización clave propuesta**: **carga perezosa (`ensureAssetsLoaded`) al entrar en un mundo con `NewFeatures = ON`** (y descarga o no carga en mundos vanilla `OFF`), de modo que los mundos vanilla tengan **0 KB de VRAM y RAM de texturas extra**.

### 1.5 Auditoría de subsistemas del motor (trampas de `256` encontradas)

1. **`ExtendedBlockStorage.h/.cpp` (REQUIERE CAMBIO)**:
   - `normalizeStoredBlockId()` (línea 101 de `.h`) actualmente recorta `>= 256` a `0` en consolas, y `.cpp:17` tiene `static_assert(Block::BLOCK_REGISTRY_SIZE == 256)`. Hay que cambiarlos para respetar `Block::BLOCK_REGISTRY_SIZE` (y seguir usando `blockMSBArray` cuando `id >= 256`, ya implementado en `setExtBlockID` / `getExtBlockID`).
2. **`BlockFire.h/.cpp` (TRAMPA OOB CRÍTICA — REQUIERE CAMBIO)**:
   - `chanceToEncourageFire[256]` y `abilityToCatchFire[256]` se indexan **sin comprobación de rango** en `canBlockCatchFire`, `tryToCatchBlockOnFire` y `getChanceToEncourageFire`. Si hay fuego junto a un bloque con ID `>= 256`, **leería fuera de límites y crashearía**.
   - **Solución**: añadir guarda `id < 0 || id >= 256` (o dimensionar los arrays a `BLOCK_REGISTRY_SIZE` si algún bloque de madera nueva debe ser inflamable — p. ej. tablas/troncos de cerezo/bambú/etc., coste solo +1,5 KB en `@1024`).
3. **`StatList.h/.cpp` y `Block.cpp:859` (TRAMPA OOB CRÍTICA — REQUIERE CAMBIO)**:
   - `StatList::mineBlockStatArray[256]` se indexa directamente por `blockID` en `Block::harvestBlock`. Picar cualquier bloque `>= 256` **crashearía por OOB**.
   - **Solución**: añadir guarda `blockID >= 0 && blockID < 256` en `Block::harvestBlock` (y opcionalmente subir `mineBlockStatArray` o dejarlo en 256 con guarda, ya que las estadísticas locales no requieren stats por cada bloque 26.3 y así se ahorran 364 objetos `StatCrafting` en heap).
4. **`ChunkCache.h/.cpp` (YA SEGURO)**:
   - `PLATFORM_FAST_CHUNK_BLOCK_READS` llama a `ExtendedBlockStorage::getExtBlockID()`, que ya combina LSB + `blockMSBArray`.
5. **`Ps2GreedyMesh.cpp` y `Ps2BlockRenderInfo.h/.cpp` (CASI LISTO)**:
   - `Ps2GreedyMesh` **ya usa `std::uint16_t` en `sectionCache.blockIds`** y ya comprueba `section->getBlockMSBArray() == nullptr` antes del fast-path de 8 bits.
   - Solo falta añadir en `Ps2GreedyMesh` el descarte para bloques cuya textura no sea `/terrain.png` (`strcmp(block->getTextureFile(), "/terrain.png") != 0 -> return false`, igual que en erluza), para que esos bloques pasen por `RenderBlocks` y sus sub-tessellators.
   - `Ps2BlockRenderInfo`: ya dimensionado con `Block::BLOCK_REGISTRY_SIZE`.
6. **Multi-atlas de terreno en `WorldRenderer` (Xbox) y `WorldRendererPs2` (PS2) (YA SOPORTADO)**:
   - Nuestro motor **ya dispone** de `Tessellator::getSubTessellator`, `captureTextureGroups`, `extraTextureMeshes` y `renderDrawCaptured` tanto en `WorldRenderer.cpp` (Xbox D3D8) como en `WorldRendererPs2.cpp` (PS2 GS). Solo hay que replicar el hook de `NewFeatures::isCustomBlock` / `textureIdForBlock` para rutear `/newfeatures.png`, `/newfeatures2.png` y `/newfeatures_beds.png`.
7. **`ChunkProviderHell.cpp` (AJUSTE RESPECTO A ERLUZA)**:
   - Erluza escribía `ancient_debris` (su ID 203) en el array temporal `byte_t blocks[]` de 8 bits antes de construir `Chunk`. Como en nuestro esquema `ancient_debris` tiene ID `>= 512`, ejecutaremos `generateAncientDebris(Chunk*, chunkX, chunkZ)` **después** de `new Chunk(...)` sobre `ExtendedBlockStorage` (exactamente igual que `generateCopperOre` en Overworld), con su propio RNG determinista derivado de la semilla para no tocar ni un bit de la generación vanilla del Nether.
8. **Guardado Anvil (`AnvilChunkLoader.cpp`) (YA SEGURO)**:
   - Ya serializa y deserializa `"Add"` (`blockMSBArray`) en el formato Anvil estándar.
   - Mundos sin `NewFeatures` no escriben `"Add"` (100 % idénticos en disco).
9. **Red 1.12.2 (`ProtocolTranslator340.cpp` / `ProtocolTranslator340IO.cpp`) (100 % SEGURO)**:
   - Las comprobaciones `id < 256` siguen intactas porque todos los bloques de servidores 1.12.2 están en `0..255` y los bloques `NewFeatures` viven en `512..875`. Cero conflicto con multijugador 1.12.2.
10. **`World.cpp:1864`**: `s_xboxDirtyIds[256]` ya aplica `& 255` (seguro, solo debug).

---

## 2. ChocoCraft y compatibilidad con mundos ya guardados

- **Estado actual de ChocoCraft** (`src/mods/chococraft/ChocoCraftItems.h`):
  - Bloques: `210` (`gysahl_green`), `211` (`straw`), `212` (`chocobo_nest`).
  - Objetos: raw `1900..1921` (`shiftedIndex = 2156..2177`).
- **Con nuestro esquema (`NewFeatures` bloques en `512..875`, objetos en `2300..2352`)**:
  - **ChocoCraft NO colisiona con nada** ni en 1.5.2, ni en 1.6.4 (`159, 170–173`), ni en 1.7.10 (`159–175`), ni en 1.8 (`165–197`). Vanilla no ocupa `210–212` hasta Minecraft **1.9** (bloques de comandos de cadena/repetición y hielo escarchado).
- **Dos opciones para ChocoCraft**:
  - **Opción 1 (Recomendada ahora)**: **dejar ChocoCraft en `210..212` y `2156..2177` sin moverlo**. Ventaja: **100 % compatible** con todos los mundos guardados actuales con ChocoCraft, cero riesgo de corrupción y cero trabajo innecesario hasta llegar a 1.9.
  - **Opción 2 (Si preferís dejar `0..255` libre desde hoy)**: mover ChocoCraft bloques a `900..902` (dejando sus items en `2156..2177`, que tampoco chocan) y añadir un pequeño remapeo retrocompatible al cargar chunks antiguos en `AnvilChunkLoader.cpp` (si el mundo tiene ChocoCraft activo y versión antigua, mapear `210→900`, `211→901`, `212→902` al vuelo y en inventarios).

---

## 3. Lista de ficheros a crear/modificar y regla "LO NUESTRO MANDA"

### 3.1 Ficheros NUEVOS a crear (en `src/net/minecraft/src/`)
*(Recogidos automáticamente por `cmake/SourceSelection.cmake` para **PS2 y Xbox** mediante `GLOB_RECURSE`)*:
- `NewFeatures.h`, `NewFeatures.cpp`, `NewFeaturesData.h`
- `NewFeatureBlock.h/.cpp`
- `NewFeatureCutout.h/.cpp`
- `NewFeatureGlass.h/.cpp`
- `NewFeatureTintedGlass.h/.cpp`
- `NewFeatureStairs.h/.cpp`
- `NewFeatureStairDisplay.h/.cpp`, `NewFeatureStairDisplayItem.h/.cpp`
- `NewFeatureBed.h/.cpp`, `NewFeatureBedItem.h/.cpp`
- `NewFeatureSign.h/.cpp`, `NewFeatureSignItem.h/.cpp`

> **Excluidos deliberadamente ("LO NUESTRO MANDA")**: NO traemos `MerchantOffer`, `MerchantTradeTables`, `GuiMerchant` ni cambios en `EntityVillager` (mantenemos nuestros aldeanos y tradeo 1.5.2 intactos). Tampoco traemos el creativo plano de erluza ni quitamos pestañas.

### 3.2 Ficheros EXISTENTES a modificar (ordenados por commits de Fase B)

1. **Commit 1 — IDs, almacenamiento y guardas `>= 256`**:
   - `src/net/minecraft/src/Block.h`, `src/net/minecraft/src/Block.cpp` (`BLOCK_REGISTRY_SIZE = 1024`, llamada a `NewFeatures::registerBlocks()`, guarda en `harvestBlock` para `StatList::mineBlockStatArray`).
   - `src/net/minecraft/src/ExtendedBlockStorage.h`, `src/net/minecraft/src/ExtendedBlockStorage.cpp` (usar `Block::BLOCK_REGISTRY_SIZE` en `normalizeStoredBlockId` y `static_assert`).
   - `src/net/minecraft/src/BlockFire.cpp` (y `.h` si se amplia tabla a `BLOCK_REGISTRY_SIZE` para maderas nuevas inflamables; mínimo guarda `< 256` contra OOB).
   - `src/net/minecraft/src/StatList.h/.cpp` (guarda o verificación de límites en `mineBlockStatArray`).
2. **Commit 2 — Bloques, renderizado común y PS2/Xbox**:
   - Nuevos ficheros `NewFeatures*` (bloques + registro + localización ES/EN en `StringTranslate.cpp`).
   - `src/net/minecraft/src/RenderBlocks.cpp` (renderizado de bloques custom, escaleras, camas, vidrio/tinted glass).
   - `src/net/minecraft/src/WorldRenderer.cpp` (Xbox/PC: sub-tessellators por textura para atlas `NewFeatures`).
   - `src/ps2/minecraft/WorldRendererPs2.cpp` (PS2: sub-tessellators por textura para atlas `NewFeatures`).
   - `src/ps2/render/Ps2GreedyMesh.cpp` (saltar greedy mesh en bloques con `textureFile != "/terrain.png"`).
   - `src/net/minecraft/src/TileEntitySignRenderer.cpp` (textura por madera de cartel nuevo).
   - `src/net/minecraft/src/EffectRenderer.cpp`, `src/net/minecraft/src/EntityDiggingFX.cpp` (partículas de rotura usando atlas `NewFeatures`).
3. **Commit 3 — Objetos, herramientas y armaduras de cobre y netherita**:
   - `src/net/minecraft/src/EnumToolMaterial.h/.cpp` (añadir `COPPER`, `NETHERITE`).
   - `src/net/minecraft/src/EnumArmorMaterial.h/.cpp` (añadir `COPPER`, `NETHERITE`).
   - `src/net/minecraft/src/ItemPickaxe.cpp` (soportar bloques de cobre/deepslate/escombros ancestrales con niveles de pico correctos).
   - `src/net/minecraft/src/RenderItem.cpp`, `src/net/minecraft/src/ItemRenderer.cpp` (iconos desde `/newfeatures_items.png` y bloque 3D desde atlas `NewFeatures`).
   - `src/net/minecraft/src/RenderPlayer.cpp` (capas de armadura de cobre y netherita desde `NewFeatures`).
4. **Commit 4 — Generación de mundo (solo si `NewFeatures == true`, RNG propio)**:
   - `src/net/minecraft/src/ChunkProviderGenerate.cpp` (`generateCopperOre`, RNG propio; 0 cambios si apagado).
   - `src/net/minecraft/src/ChunkProviderHell.cpp` (`generateAncientDebris` sobre `ExtendedBlockStorage`, RNG propio; 0 cambios si apagado).
5. **Commit 5 — Bandera por mundo (`NewFeatures` en `level.dat`) y pantallas de creación**:
   - `src/net/minecraft/src/WorldInfo.h/.cpp` (leer/escribir tag NBT `"NewFeatures"` byte, defecto `false` para mundos existentes).
   - `src/net/minecraft/src/WorldSettings.h/.cpp` (campo `newFeaturesEnabled`).
   - `src/net/minecraft/src/GuiCreateWorld.h/.cpp` (botón bilingüe ES/EN "Nuevas funciones (26.3): SÍ/NO" / "New Features (26.3): ON/OFF").
   - `src/net/minecraft/src/legacy/LegacyCreateWorldScreen.h/.cpp` (toggle LCE bilingüe ES/EN en Xbox y PS2, siguiendo exactamente el estilo de opciones ya existente).
   - `src/client/Minecraft.cpp` (activar/desactivar estado `NewFeatures::setWorldEnabled(...)` y disparar carga perezosa de `newfeatures.pak` al cargar mundo con `NewFeatures = ON`).
6. **Commit 6 — Integración "LO NUESTRO MANDA" (Creativo, Recetas, Crafteo LCE y X-Ray)**:
   - **Creativo (`CreativeTabs.cpp`, `GuiContainerCreative.cpp`)**:
     - NO creamos pestaña separada ni reemplazamos nuestro creativo 1.5.2.
     - Cada bloque/objeto `NewFeatures` se asigna a la pestaña 1.5.2 que le corresponde (`tabBlock` para construcción/escaleras/deepslate/tuff/cobre/terracota/hormigón, `tabDecorations` para camas/carteles/vidrios/hojas, `tabTools` para picos/hachas/palas/azadas, `tabCombat` para espadas/armaduras, `tabMaterials` para lingotes/pepitas/cobre crudo/fragmento de netherita).
     - Se filtran automáticamente junto a `ModManager::isItemAllowed(i)` con `NewFeatures::isItemAllowedInCurrentWorld(i)`: con `NewFeatures = OFF`, **no aparece ni un solo bloque/objeto nuevo** en el creativo ni en búsqueda.
   - **Recetas (`CraftingManager.cpp`, `FurnaceRecipes.cpp`)**:
     - Añadimos las recetas de `NewFeatures` (bloques, escaleras, vidrios, camas, carteles, cobre, netherita, herramientas/armaduras, fundición de cobre crudo y escombros ancestrales).
     - En `CraftingManager::findMatchingRecipe` y `FurnaceRecipes::getSmeltingResult` se filtran si `NewFeatures` está apagado en el mundo actual (mismo patrón que `ModManager::isRecipeAllowed`).
   - **Crafteo LCE (`src/net/minecraft/src/legacy/XboxCraftingScreen.cpp`)**:
     - Conservamos intactas las 7 pestañas LCE y `LegacyCraftingGroups.h`.
     - Las recetas de `NewFeatures` pasan por el filtro de mundo activo (`!NewFeatures::isRecipeAllowed(...) -> continue`) y se enrutan por categoría en `groupEntryFor(...)`:
       - Bloques estructurales / escaleras → `LEGACY_CRAFT_STRUCTURE`
       - Herramientas de cobre / netherita → `LEGACY_CRAFT_TOOL`
       - Armaduras y espadas de cobre / netherita → `LEGACY_CRAFT_ARMOUR`
       - Camas, carteles, vidrios teñidos, tintes/decoración, lingotes/bloques → `LEGACY_CRAFT_DECORATION`
   - **X-Ray (`src/net/minecraft/src/XRayMode.cpp`)**:
     - Añadimos `NewFeatures::isXRayBlock(blockId)` en `XRayMode::isVisibleBlock(...)` (mena de cobre, escombros ancestrales, bloque de cobre/netherita, etc., activo cuando el bloque existe en el mundo).
7. **Commit 7 — Carga de `newfeatures.pak` (PS2 + Xbox) y script/empaquetado**:
   - Búsqueda multiplataforma de `newfeatures.pak`:
     - `#if PLATFORM_PS2`: `Ps2Assets::installDir()/newfeatures.pak` (junto al ELF / `assets.pak`, vía `Ps2IopLock`) y fallback en directorio de guardado.
     - `#if PLATFORM_XBOX`: `D:/newfeatures.pak`, `D:/data/newfeatures.pak` y `T:/newfeatures.pak` (con barra explícita tras `D:` / `T:`, nunca relativo).
     - PC/otros: `GameResources::getExeDir()/newfeatures.pak` y directorio de juego.
   - Si falta `newfeatures.pak`, aviso en log y degradación segura (no crashea, no bloquea mundos vanilla).
   - Traer `tools/make_newfeatures_pak.py` (si interesa mantener la herramienta en el repo).

---

## 4. Riesgos y decisiones abiertas para revisar antes de Fase B

1. **FALTA `newfeatures.pak` y el jar 26.3 en el entorno local** *(riesgo bloqueante para probar texturas)*:
   - Busqué `*newfeatures*` y `*26.3*` en todo `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\` y **no existe `newfeatures.pak` ni `minecraft-26.3-client.jar`**.
   - El código compilará y funcionará con degradación segura sin el pak, pero para ver las texturas reales en PS2 y Xbox necesitaremos el `newfeatures.pak` ya generado (o el `minecraft-26.3-client.jar` para generarlo con `make_newfeatures_pak.py`).
2. **Lanzas (`copper_spear`, `netherite_spear`) y `ItemSpear`**:
   - `kNewFeatureCraftItemDefs` de erluza incluye 2 lanzas que instancian `ItemSpear`, clase que **todavía no existe** en nuestra rama (está en el punto 7 de `154-COLA-TRAER-DE-ERLUZA.md`).
   - Propuesta: **omitir esas 2 entradas de momento** (quedan las otras 23 herramientas/armaduras/materiales 100 % funcionales) y activarlas cuando se haga el punto 7 (`ItemSpear`), o bien traer un `ItemSpear` mínimo ahora. ¿Qué preferís?
3. **Tamaño de `BLOCK_REGISTRY_SIZE`: `1024` vs `4096`**:
   - Propongo **`1024`** (+36 KB estáticos en PS2, +22,5 KB en Xbox, 148 huecos libres tras los 364 bloques 26.3 y `0..255` reservado íntegro para vanilla hasta 1.12.2). Confirmad si preferís `1024` o `4096` (+180 KB en PS2).
4. **ChocoCraft (`210..212`)**:
   - Propongo **mantenerlo en `210..212`** ahora mismo (cero rotura con mundos guardados, cero colisión hasta Minecraft 1.9). Confirmad si lo dejamos así o preferís moverlo ya a `900..902` con remapeo en `AnvilChunkLoader`.
5. **Carga perezosa de `newfeatures.pak` y VRAM en PS2/Xbox**:
   - En PS2 con 4 MB de GS VRAM, cargar 4 atlas 256×256 + 16 texturas pequeñas en arranque penalizaría incluso mundos vanilla. Con carga perezosa al entrar en un mundo con `NewFeatures = ON`, el impacto en mundos vanilla es **0 KB**, y en mundos `ON` el mesher sigue usando `Ps2GreedyMesh` para todo el terreno vanilla (`/terrain.png`), así que los FPS en PS2 apenas se ven afectados salvo en zonas densas de bloques 26.3.
6. **Verificación de `WorldRenderer.cpp` en Xbox D3D8**:
   - Aunque `extraTextureMeshes` ya existe en `WorldRenderer.cpp`, yo solo compilo PS2 (`ps2-release`); cuando Claude compile Xbox en Fase B convendrá probar un mundo `NewFeatures = ON` en xemu para confirmar que el bind de texturas `newfeatures.png` / `newfeatures2.png` en `RenderAPI_D3D8_XBOX` rinde sin glitches de alfa/Z-buffer (especialmente `NewFeatureGlass` y `NewFeatureTintedGlass`).
7. **Estabilidad de `BlockFire` y `StatList`**:
   - Sin los parches de límites en `BlockFire` y `StatList::mineBlockStatArray`, cualquier bloque `>= 256` provocaría OOB al quemarse o picarse. Quedan cubiertos explícitamente en el Commit 1.
