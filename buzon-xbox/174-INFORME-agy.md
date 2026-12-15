# 174 — INFORME agy: escudo 1.16.5 + mano secundaria (07-12-2026)

- **Worktree / rama**: `wt-agy-escudo` / `agy-escudo`
- **Commit**: `773ffa87` (`NewFeatures: 1.16.5 shield item/model and offhand rendering (1st/3rd/GUI)`)

## 1. Qué se ha hecho

### Mano secundaria (1.ª persona, 3.ª persona e inventario)
- **1.ª persona** (`src/net/minecraft/src/ItemRenderer.h`, `src/net/minecraft/src/ItemRenderer.cpp`):
  - Seguimiento de `offhandItemToRender` y progreso de equipado independiente (`offhandEquippedProgress` / `prevOffhandEquippedProgress`, `resetOffhandEquippedProgress()`). Con `offhandInventory == nullptr` se sale en el primer `if` (coste cero).
  - `renderHandItemInFirstPerson(..., bool leftHand)` dibuja el objeto de la secundaria en espejo respecto a la principal (bloques 3D, ítems 2D con espejo en YZ y `rotateY(180)` preservando el culling, comer/beber, arco, ballesta 1.16.5 y escudo 3D 1.16.5).
  - Reglas de visibilidad 1.16.5 (`ItemInHandRenderer.renderHandsWithItems`): oculta la mano inactiva al tensar arco/ballesta o llevar ballesta cargada.
  - Corrige `isHeldByInventory` (incluye `offhandInventory`) y evita que usar un objeto en la secundaria anime la mano principal (y viceversa).
- **3.ª persona y muñeco del inventario** (`src/net/minecraft/src/ModelBiped.h/.cpp`, `src/net/minecraft/src/RenderPlayer.h/.cpp`):
  - `RenderPlayer::renderPlayer` calcula `heldItemLeft`, `aimedBowLeft` y `crossbowLeft` (con la pose `ArmPose.BLOCK` de 1.16.5 para el escudo: `xRot = xRot * 0.5 - 0.9424779`, `yRot = ±PI/6`). Con la secundaria vacía no añade trabajo.
  - `RenderPlayer::renderHeldItem(..., bool leftHand)` renderiza el objeto en `bipedLeftArm` (también se refleja automáticamente en `GuiInventory` y el muñeco animado del HUD).

### Escudo 1.16.5 (`ShieldItem` / `ShieldModel`)
- **Ítem y modelo 3D** (`src/net/minecraft/src/ItemShield.h`, `src/net/minecraft/src/ItemShield.cpp`, `src/net/minecraft/src/NewFeature1165Items.h/.cpp`):
  - ID `2357` (`Mojang1165Items::SHIELD_ID`), `maxStackSize = 1`, durabilidad `336`, acción `EnumAction::block`, duración `72000`, pestaña `CreativeTabs::tabCombat`, nombre `"Shield"` / `"Escudo"`.
  - Receta `W#W / WWW /  W ` registrada para `Block::planks` (roble/abeto/abedul/jungla) y los 9 tablones de NewFeatures (`crimson_planks`, `warped_planks`, `mangrove_planks`, `cherry_planks`, `bamboo_planks`, `acacia_planks`, `dark_oak_planks`, `pale_oak_planks`, `poplar_planks`), compatible con la mesa 3x3 y el menú de crafteo consola.
  - Reparable en yunque con cualquier tablón (`ItemShield::getIsRepairable` -> `ContainerRepair`).
  - `ModelShield` (2 cajas: placa 12×22×1 + mango 2×6×6, textura 64×64 `shield_base_nopattern.png`) con las transformaciones exactas de `shield.json` y `shield_blocking.json` en 1.ª persona, 3.ª persona, inventario/hotbar (`RenderItem::drawItemIntoGui`) y tirado en el suelo / marco (`RenderItem::doRenderItem`).
  - Indicador visual de cooldown (velo blanco descendente 100 ticks) en `RenderItem::renderItemOverlayIntoGUI`.
- **Bloqueo, rebote de flechas, durabilidad y desactivación por hacha** (`src/net/minecraft/src/DamageSource.h/.cpp`, `src/net/minecraft/src/EntityPlayer.h/.cpp`, `src/net/minecraft/src/EntityArrow.cpp`, `src/net/minecraft/src/EntityMob.cpp`, `src/net/minecraft/src/EntityPiglin.cpp`):
  - Bloquea daño frontal no imbloqueable ni perforante (`PierceLevel > 0`) tras 5 ticks de uso (`LivingEntity.isBlocking` + `isDamageSourceBlocked`). `DamageSource::getSourcePosition` guarda también el origen de explosiones (`Explosion`).
  - Al bloquear: resta `1 + damage` de durabilidad si `damage >= 3` (rompe el slot que lo sostenía y limpia `itemInUse`), empuja al atacante cuerpo a cuerpo (`0.5`), y devuelve `false` para que las flechas reboten (`EntityArrow::onArrowHit` restaura además `fire` si la flecha ardía).
  - Hacha (`ItemAxe`) de jugador o mob (incl. `EntityPiglinBrute` con su hacha de oro): `blockUsingShield` llama `disableShield(true)` (100 % al bloquear -> 100 ticks de cooldown, baja el escudo y suena `random.break`); golpes no bloqueados mientras se levanta el escudo tienen 25 % (`Mob.maybeDisableShield` en `EntityAbstractPiglin::doHurtTarget` y `EntityMob::attackEntityAsMob`).
  - Movimiento lento al bloquear ya cubierto por `EntityPlayerSP` (`isUsingItem()` aplica `0.2f` y bloquea sprint).
- **Prioridad espada + escudo en secundaria** (`src/client/Minecraft.cpp`):
  - En `Minecraft::clickMouse(1)`, si en mundo local NewFeatures el jugador lleva espada (`ItemSword`) en principal y escudo (`ItemShield`) en secundaria, se omite el bloqueo 1.5.2 de la espada para que LT levante el escudo de la secundaria. Con la espada sola (o sin escudo en secundaria) el bloqueo de espada 1.5.2 sigue funcionando igual; interactuar con cofres/puertas/mesas sigue teniendo prioridad antes.
  - Al colocar bloques o usar ítems desde la secundaria se resetea `offhandEquippedProgress` en lugar del progreso de la mano principal.
- **Asset en `newfeatures.pak`** (`src/net/minecraft/src/NewFeatures.h/.cpp`, `tools/make_newfeatures_pak.py`):
  - Añadido `NewFeatures::ENTITY_SHIELD` (`assets/entity/shield_base_nopattern.png` copiado desde `mcp-diff/src1165/assets/minecraft/textures/entity/shield_base_nopattern.png`). Probado `tools/make_newfeatures_pak.py` con `mcp-diff/v263/client.jar`: genera `newfeatures.pak` (30 entradas, 238.080 bytes) sin tocar `NewFeaturesData.h`.

## 2. Compilación verificada
- `xbox-release-exp`: **0 errores**, 0 avisos en ficheros tocados, 0 avisos nuevos de `"SSE2 left in"` (ISO creada: `bin/xbox-exp/OptiCraft.iso`, 2475 ficheros).
- `xbox-release` (normal): **0 errores**, 0 avisos en ficheros tocados, 0 avisos nuevos de `"SSE2 left in"` (ISO creada: `bin/xbox/OptiCraft.iso`, 2475 ficheros).
- Candado `buzon-xbox\BUILD.lock` creado antes de compilar y borrado al terminar.

## 3. Qué falta / avisos
- **Sonidos `item.shield.block` / `item.shield.break`**:
  - `item.shield.block` **NO existe** en `port152-data/resources/sound1165` ni en `SoundEvents1165Data.h`. El código llama a `"item.shield.block"` (silencioso de forma segura mientras falte) — cuando se añadan `item/shield/block1..5.ogg` al pak/datos y la entrada en `SoundEvents1165Data.h` sonará automáticamente.
  - Para la rotura y desactivación del escudo se usa el sonido vanilla 1.5.2 `"random.break"` (en Mojang 1.16.5 `item.shield.break` apunta precisamente a `random/break.ogg`), por lo que ya suena.
- **Despliegue de `newfeatures.pak`**: hay que copiar el `newfeatures.pak` regenerado (con `assets/entity/shield_base_nopattern.png`) a la consola/launcher/ISO para que el escudo muestre su textura 1.16.5 (sin él hace fallback seguro a `/terrain.png`).
- **Estandartes en escudo** (`shield_decoration`): fuera del alcance del encargo (sin banners en el port); se usa `shield_base_nopattern.png`.
- **Paridad**: implementado solo en `wt-agy-escudo` (Xbox 1.5.2, rama `agy-escudo`). **No portado** a PS2 1.5.2 (`wt-152-ps2`) ni a Xbox 1.2.5 (`wt-opti30`).

## 4. Qué no se pudo probar
- Ejecución interactiva en Xbox real / xemu (comprobar visualmente el encuadre del escudo en 1.ª/3.ª persona/GUI, crafteo en partida, rebote de flechas de esqueleto, bloqueo de zombi y desactivación de 5 s con piglin bruto).
