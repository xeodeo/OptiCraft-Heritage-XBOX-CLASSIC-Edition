# Informe 178 — Strider 1.16.5 y Caña con hongo distorsionado (Xbox 1.5.2, NewFeatures)

- **Worktree**: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-escudo`
- **Rama**: `agy-strider` (sacada de `xbox-igualada-0612` / `171ca47d`)
- **Commit**: `3bac5a57`
- **Build verificada**: `cmake --build --preset xbox-release-exp` — exit `0`, cero warnings de compilación en todos los ficheros añadidos/tocados, `OptiCraft.exe` y `OptiCraft.iso` generados (sin subir a consola ni tocar el loader).

---

## Qué se implementó

### 1. Texturas reales 1.16.5 y sonidos 1.16.5
- `tools/make_newfeatures_pak.py`: añadidas las 3 texturas de entidad reales de 1.16.5 (`strider.png`, `strider_cold.png`, `strider_saddle.png`, todas `64x128` RGBA — potencia de dos / página completa PSM-T8) y el sprite `warped_fungus_on_a_stick.png` en el índice libre `87` del atlas `newfeatures_items.png`. `newfeatures.pak` regenerado (33 entradas, 243,840 bytes = 238.1 KB).
- `tools/nether1165/sounds_1165.py`: añadido `mob/strider/` a `WANTED` y los 9 eventos de sonido 1.16.5 (`entity.strider.ambient`, `death`, `eat`, `happy`, `hurt`, `retreat`, `saddle`, `step`, `step_lava`) a `EVENTS`. Regenerado `src/net/minecraft/src/SoundEvents1165Data.h` (70 eventos, 270 sonidos), los 38 `.ogg` en `data/resources/sound1165/mob/strider/` + `mob/horse/leather.ogg`, y los `.adp` + `resources.manifest` de PS2.
- **Nota de integración**: `newfeatures.pak` y `data/resources/sound1165/` están en `.gitignore`; al integrar en `wt-xbox-igualada` / `wt-152-ps2`, re-ejecutar `make_newfeatures_pak.py` (con `MC_JAR=..\mcp-diff\v263\client.jar`) y `sounds_1165.py` (o copiar el `newfeatures.pak` y los `.ogg`/`.adp` generados en `wt-agy-escudo`).

### 2. Ítem `warped_fungus_on_a_stick` (solo mundos `NewFeatures`)
- `src/net/minecraft/src/ItemWarpedFungusOnAStick.h/.cpp`: `ItemWarpedFungusOnAStick` (ID `2358`, icono `87`, `maxStackSize = 1`, durabilidad `100`, consume `1` por boost al pulsar clic derecho montado en un `EntityStrider`, y al romperse devuelve `Item::fishingRod` conservando el NBT).
- `src/net/minecraft/src/NewFeature1165Items.h/.cpp` y `NewFeatures.h/.cpp`: registro, nombres `en_us`/`es_es` (`Warped Fungus on a Stick` / `Caña con hongo distorsionado`, `Strider` / `Lavagante`), receta 1.16.5 exacta 2×2 (`"# "`, `" X"` con `fishingRod` + `warpedFungus`), pestaña creativa `CreativeTabs::tabTransport` y grupo de crafteo consola `LEGACY_CRAFT_TRANSPORT` (5).

### 3. Entidad `EntityStrider`, IA ligera y spawn natural en lava
- `src/net/minecraft/src/EntityStrider.h/.cpp`:
  - `EntityAnimal` (categoría `CREATURE`, hitbox `0.9 × 1.7` adulto / `0.45 × 0.85` cría, `20 HP`, `immuneToFire = true`, `isBurning() == false`, no despawnea).
  - **Caminar sobre lava y flotación**: `floatStrider()` y `moveOnLavaSurface()` apoyan al Strider en `lavaY + 0.5` (`LiquidBlock.STABLE_SHAPE`) con física de suelo (`slipperiness = 0.546`) y `stepHeight = 1.0f` para subir de la lava a la orilla; si cae sumergido en lava flota suavemente hacia arriba (`motionY = motionY * 0.5 + 0.05`) y no sufre daño de caída en lava.
  - **Frío / tiritar**: fuera de bloques de lava activa el flag de `DataWatcher` (`isCold()`), reduce su velocidad (`0.66×` libre, `0.23×` frente a `0.55×` montado), cambia a `strider_cold.png` y tirita al renderizarse. Las crías montadas en un adulto heredan la temperatura del padre.
  - **Sensibilidad al agua**: daño por agua/lluvia en `onLivingUpdate()` (`isWet()` -> `DamageSource::drown`, 1).
  - **IA barata sin Brain**: goals clásicos (`EntityAIStriderPanic`, `EntityAIMate`, `EntityAITempt` con `warped_fungus` y `warped_fungus_on_a_stick`, `EntityAIStriderGoToLava` con cooldown 40–80 ticks y radio 8×±2, `EntityAIFollowParent`, `EntityAIStriderLavaStroll` O(1) sin A*, `EntityAIWander`, `EntityAIWatchClosest`, `EntityAILookIdle`). **Todas** las lecturas de bloques verifican `worldObj->blockExists(...)` para no cargar chunks vecinos.
  - **Montura, dirección, cría y drops**: clic derecho con `warped_fungus` cría adultos o acelera el crecimiento de bebés (`entity.strider.eat`); clic derecho con `Item::saddle` (y vía `ItemSaddle::useItemOnEntity`) ensilla (`entity.strider.saddle`); dirección `ItemBasedSteering` leyendo `warped_fungus_on_a_stick` en mano principal **o** secundaria + boost de 140..980 ticks; al morir suelta `2..5` de `Item::silk` (+ Looting) y la silla si la llevaba.
  - **Jockeys en `initCreature()`** (reglas 1.16.5): 1/30 `EntityPigZombie` sosteniendo `warped_fungus_on_a_stick` (vía `EntityPigZombie::setHeldItemOverride`) montando un Strider ensillado; si no, 1/10 cría de Strider montada sobre el adulto; si no, 50% cría para miembros secundarios de grupo.
  - **Spawn natural y huevo**: añadido `EntityStrider` (peso `60`, grupo `1..2`) a `spawnableCreatureList` en los 5 biomas de `BiomeGenNether1165.cpp`; `SpawnerAnimals::canCreatureTypeSpawnAtLocation` permite spawn de `CREATURE` sobre lava (`Material::lava` con dos bloques de aire encima) solo en el Nether de mundos `NewFeatures`; registrado en `EntityList.cpp` con ID `111` y huevo colores 1.16.5 (`0x9C3436`, `0x4D494D`), gateado en `ItemMonsterPlacer.cpp` (`107..111`).

### 4. Modelo y renderer 1.16.5
- `src/net/minecraft/src/ModelStrider.h/.cpp`: geometría y animación exacta de `StriderModel.java` (`64×128`, cuerpo, 2 patas, 6 cerdas animadas con `0.001f` de grosor para normales válidas en `TexturedQuad`).
- `src/net/minecraft/src/RenderStrider.h/.cpp` y `RenderManager.cpp`: selecciona `strider.png` / `strider_cold.png`, añade capa de silla `strider_saddle.png` con inflación `0.15f` en `shouldRenderPass`, escala `0.5f` + sombra `0.25f` en crías, y temblor `cos(ticksExisted * 3.25) * PI * 0.4` en `rotateCorpse` cuando tiene frío.

---

## Ficheros añadidos / modificados

- Nuevos:
  - `src/net/minecraft/src/EntityStrider.h` / `.cpp`
  - `src/net/minecraft/src/ModelStrider.h` / `.cpp`
  - `src/net/minecraft/src/RenderStrider.h` / `.cpp`
  - `src/net/minecraft/src/ItemWarpedFungusOnAStick.h` / `.cpp`
- Modificados:
  - `tools/make_newfeatures_pak.py`
  - `tools/nether1165/sounds_1165.py`
  - `src/net/minecraft/src/SoundEvents1165Data.h`
  - `src/net/minecraft/src/NewFeatures.h` / `.cpp`
  - `src/net/minecraft/src/NewFeature1165Items.h` / `.cpp`
  - `src/net/minecraft/src/ItemSaddle.cpp`
  - `src/net/minecraft/src/ItemMonsterPlacer.cpp`
  - `src/net/minecraft/src/EntityPigZombie.h` / `.cpp`
  - `src/net/minecraft/src/RenderManager.cpp`
  - `src/net/minecraft/src/BiomeGenNether1165.cpp`
  - `src/net/minecraft/src/SpawnerAnimals.cpp`
  - `src/net/minecraft/src/EntityList.cpp`

---

## Notas de paridad PS2 (`wt-152-ps2`)

- No se ha tocado `wt-152-ps2`. Todo el código C++ es portable sin guardas `#ifdef`/`defined(...)`.
- Las 3 texturas de entidad (`64×128`) son potencia de dos y encajan en páginas PSM-T8 completas sin reescalado, igual que `hoglin`/`piglin`.
- Los 38 `.adp` de `mob/strider/` + `mob/horse/leather.adp` y `resources.manifest` ya se regeneran automáticamente al correr `tools/nether1165/sounds_1165.py` en el árbol de PS2 (y `make_newfeatures_pak.py` para el `newfeatures.pak` de PS2).
