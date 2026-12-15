# Informe Fase B (Encargo 156) — Bloques opcionales 26.3 de erluza en nuestra 1.5.2 (Xbox clásica + PS2)

Fecha: 03-12-2026
Rama: `port152-ps2` (`C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2`)
Base anterior: `f4556ecb`
Último commit: `d3505a9a`
Origen: `OptiCraftHeritageEdition` (`erluza/main`, ref `997144c6`)

---

## Commits entregados (todos compilados en `ps2-release` sin errores)

1. **`7ce44870`** — *Raise console BLOCK_REGISTRY_SIZE to 1024 and guard BlockFire/StatList*
   - `Block.h/.cpp`: `BLOCK_REGISTRY_SIZE = 1024` en PS2/Wii/Xbox (PC sigue en 4096); bucles de post-init lookup fixup y `Block::cleanup()` ampliados a `BLOCK_REGISTRY_SIZE`; guarda `blockID >= 0 && blockID < 256` en `Block::harvestBlock` antes de indexar `StatList::mineBlockStatArray[256]`.
   - `ExtendedBlockStorage.h/.cpp`: `normalizeStoredBlockId()` y `static_assert` actualizados a `1024` usando el nibble Anvil `"Add"` (`blockMSBArray`, 0 B en mundos sin bloques `>= 256`).
   - `BlockFire.h/.cpp`: `chanceToEncourageFire` y `abilityToCatchFire` ampliados a `Block::BLOCK_REGISTRY_SIZE`, `setBurnRate` expuesto públicamente y guardas de rango en todas las lecturas/escrituras.
   - `ps2-release` OK (`text_bytes=6616912`, `bss_bytes=942068`).

2. **`c1f13f87`** — *Port NewFeatures 26.3 blocks, items, ItemSpear, tools/armor and WorldInfo flag*
   - Nuevos ficheros (recogidos automáticamente por `cmake/SourceSelection.cmake` para **PS2 y Xbox**):
     - `NewFeatures.{h,cpp}`, `NewFeaturesData.h`
     - `ItemSpear.{h,cpp}` (lanza cuerpo a cuerpo sin bloqueo con clic derecho, igual que erluza)
     - `NewFeatureBlock.{h,cpp}` (incl. `NewFeatureCopperOre`), `NewFeatureCutout.{h,cpp}`, `NewFeatureGlass.{h,cpp}`, `NewFeatureTintedGlass.{h,cpp}`, `NewFeatureStairs.{h,cpp}`, `NewFeatureStairDisplay.{h,cpp}`, `NewFeatureStairDisplayItem.{h,cpp}`, `NewFeatureBed.{h,cpp}`, `NewFeatureBedItem.{h,cpp}`, `NewFeatureSign.{h,cpp}`, `NewFeatureSignItem.{h,cpp}`.
   - Mapa contiguo sin colisiones (1.5.2 → 1.6.4–1.12.2 + ChocoCraft intacto en `210..212` / `2156..2177` + discos vanilla `2256..2267`):
     - `512..515`: 4 `NewFeatureStairDisplay` (expanden las 56 escaleras vía `getSubBlocks`).
     - `516..875`: 360 bloques de `kNewFeatureDefs` (búsqueda O(1): `blockId - 516`).
     - `2300..2327` (raw `2044..2071`): 16 camas + 12 carteles de madera.
     - `2328..2352` (raw `2072..2096`): 25 objetos de cobre y netherita (lingotes, pepitas, cobre crudo, herramientas, armaduras, `copper_spear` y `netherite_spear`).
   - `BlockFire::initializeBlock()` registra las maderas/hojas/tablas/escaleras inflamables nuevas (manteniendo ignífugas las del Nether `crimson`/`warped`).
   - `EnumToolMaterial.{h,cpp}`, `EnumArmorMaterial.{h,cpp}`, `ItemPickaxe.cpp`: tiers `COPPER` y `NETHERITE`, cosecha `>= 3` para obsidiana/`ancientDebris`/`netheriteBlock` y `>= 1` para `oreCopper`.
   - `StringTranslate.cpp`: traducciones ES/EN de todos los bloques y objetos (`translateKey` y `translateNamedKey`).
   - `WorldInfo.{h,cpp}`, `WorldSettings.{h,cpp}`: tag NBT `"NewFeatures"` en `level.dat` (defecto `false` para mundos existentes).
   - Cargador de `newfeatures.pak` preparado con degradación segura si falta el pak:
     - PS2 (`#if PLATFORM_PS2`): `Ps2Assets::installDir()/newfeatures.pak` (vía `PakArchive`/`PlatformReadOnlyFile`/`Ps2IopLock`) + dir de guardados.
     - Xbox (`#elif PLATFORM_XBOX`): `D:/newfeatures.pak`, `D:/data/newfeatures.pak`, `T:/newfeatures.pak` + dir de guardados.
     - PC/otros: junto al ejecutable + dir de juego.
   - `ps2-release` OK (`text_bytes=6636248`, `rodata_bytes=627992`, `bss_bytes=943924`).

3. **`2cc497bf`** — *Hook PS2 and Xbox block, item, armor, sign and particle renderers for NewFeatures*
   - `RenderBlocks.cpp`: sub-tessellator para bloques con atlas externo (`resolveFaceTexture`) y camas de colores (`renderBlockBed`).
   - `Ps2GreedyMesh.cpp`: descarta del greedy mesh `/terrain.png` cualquier bloque con `getTextureFile() != "/terrain.png"` para enrutarlo por `extraTextureMeshes` (ya soportado en `WorldRenderer.cpp` y `WorldRendererPs2.cpp`).
   - `RenderItem.cpp`, `ItemRenderer.cpp`: límite 3D ampliado de `< 256` a `< Block::BLOCK_REGISTRY_SIZE`, enlace a `NewFeatures::textureForBlock` / `textureForItem` (con fallback seguro a `/terrain.png` y `/gui/items.png` si falta `newfeatures.pak`, y sin interferir con `getCustomIconTexture()` de ChocoCraft).
   - `RenderPlayer.cpp`: armaduras de cobre (`renderIndex=5`) y netherita (`renderIndex=6`), respetando `getCustomArmorTexture` de ChocoCraft.
   - `BlockSign.h`, `TileEntitySignRenderer.cpp`: `isFreestandingSign()` y textura de cartel por madera.
   - `EffectRenderer.{h,cpp}`, `EntityDiggingFX.cpp`: capas 4/5/6 para partículas de rotura de bloques/camas 26.3 (fallback a capa 1 si falta pak).
   - `ps2-release` OK (`text_bytes=6639648`).

4. **`dc3cb64a`** — *Add copper ore and ancient debris generation gated by NewFeatures flag*
   - `WorldGenMinable.{h,cpp}`: `generateInChunk(...)` escribiendo sobre `Chunk::replaceBlockIDForPopulation` (almacenamiento 16-bit).
   - `ChunkProviderGenerate.{h,cpp}`: `generateCopperOre(chunk, chunkX, chunkZ)` al final de `buildGeneratedChunk`.
   - `ChunkProviderHell.{h,cpp}`: `generateAncientDebris(chunk, chunkX, chunkZ)` tras `new Chunk(...)` sobre el almacenamiento 16-bit (porque `ancient_debris` vive en `>= 512`).
   - **Garantía vanilla**: ambos retornan inmediatamente sin tocar ningún RNG ni bloque cuando `!NewFeatures::enabledForWorld(worldObj)` → con la opción apagada, la misma semilla produce exactamente el mismo mundo.
   - `ps2-release` OK (`text_bytes=6642536`).

5. **`da660aaf`** — *Add NewFeatures toggle to world creation screens and lazy-load newfeatures.pak*
   - `GuiCreateWorld.{h,cpp}` y `LegacyCreateWorldScreen.{h,cpp}`: botón bilingüe ES/EN (`Bloques 26.3: SÍ/NO` / `New Features (26.3): ON/OFF`) en *Más opciones del mundo* (defecto `OFF`, navegable con cruceta y botones en PS2/Xbox).
   - `Minecraft.cpp`: carga perezosa `NewFeatures::loadAssets(renderEngine)` en `changeWorld` únicamente al entrar en un mundo con `NewFeatures = ON` (**0 VRAM extra** en mundos vanilla).
   - `ps2-release` OK (`text_bytes=6648152`).

6. **`d3505a9a`** — *Integrate NewFeatures into 1.5.2 creative tabs, recipes, LCE crafting and X-Ray*
   - **LO NUESTRO MANDA**:
     - `CreativeTabs.cpp`, `GuiContainerCreative.cpp`: los bloques/objetos 26.3 se añaden a nuestras pestañas 1.5.2 (`tabBlock`, `tabDecorations`, `tabTools`, `tabCombat`, `tabMaterials`) y se ocultan por completo cuando `NewFeatures = OFF`.
     - `CraftingManager.cpp`, `FurnaceRecipes.cpp`: recetas de bloques, cobre, netherita, herramientas/armaduras/lanzas y fundición registradas y filtradas en tiempo de uso según el mundo actual.
     - `legacy/XboxCraftingScreen.cpp`: nuestras 7 pestañas LCE intactas; las recetas 26.3 se filtran por mundo y se enrutan a su pestaña correspondiente (`STRUCTURE`, `TOOL`, `ARMOUR`, `MECHANISM`, `DECORATION`).
     - `ItemBlock.cpp`: bloqueo de colocación si `NewFeatures = OFF`.
     - `XRayMode.cpp`: añade `NewFeatures::isXrayBlock(blockID)` (mena de cobre, menas de deepslate, escombros ancestrales) manteniendo intacta nuestra lista 1.5.2.
     - Aldeanos/tradeo 1.5.2: **intactos** (no se trajo `MerchantOffer` ni `GuiMerchant` de erluza).
   - `ps2-release` OK final (`text_bytes=6660344`, `rodata_bytes=628512`, `data_bytes=34588`, `bss_bytes=943924`, `load_memory_bytes=9152308`).

---

## Notas para compilación y pruebas en Xbox clásica (Claude)
- Todos los guards siguen `#if PLATFORM_PS2` / `#elif PLATFORM_XBOX` (cero `defined(PLATFORM_*)`).
- `cmake/SourceSelection.cmake` recoge los 13 `.cpp` nuevos automáticamente también para el target de Xbox.
- Sin `newfeatures.pak` presente, el juego no crashea y usa fallback seguro a `/terrain.png` y `/gui/items.png` (avisa una vez por log: `newfeatures.pak not found; running with safe fallback textures`). En cuanto el usuario copie `newfeatures.pak` a `D:/newfeatures.pak` (o `D:/data/newfeatures.pak` / `T:/newfeatures.pak` en Xbox, o junto al ELF/`assets.pak` en PS2), las texturas reales cargarán automáticamente al entrar en un mundo con *Bloques 26.3: SÍ*.
- Árbol limpio salvo el `xbox-spike/netlog.txt` previo (no tocado) y `BUILD.lock` liberado.
