# 175 — Informe: Inventario LCE de supervivencia + mano secundaria (09-12-2026)

- **Worktree / rama**: `wt-agy-escudo`, rama `agy-inventario` (base `1cb54b09`).
- **Commit**: `5b378455` (`LCE survival inventory + 1.16.5 offhand slot layout in survival and creative`).
- **Compilación**:
  - `cmake --build --preset xbox-release-exp`: exit `0` (0 warnings C / 0 errores).
  - `cmake --build --preset xbox-release`: exit `0` (0 warnings C / 0 errores).
  - `buzon-xbox\BUILD.lock` creado antes de compilar y borrado al terminar. No se subió nada a la consola ni al lanzador.

## Qué se hizo

1. **Supervivencia Legacy (`legacyUI == true`, `GuiInventory`)**:
   - Panel estilo LCE TU19 / Wii U (`176x174`) dibujado con biseles de color (`#000000`, `#FFFFFF`, `#C6C6C6`, `#555555`, huecos hundidos `#373737`/`#FFFFFF`/`#8B8B8B`), sin rejilla 2x2 de fabricación ni rótulo «Fabricación».
   - Referencia de geometría: `lce-wiiu-reborn/source/game/ui/FJ_InventoryMenu.cpp` (`SetClassicCrafting(false)`), `UIScene_InventoryMenu.cpp` (`GetSectionAndSlotInDirection`) y `lce-tu19/.../xuiscene_inventory.xui`.
   - Armadura (1x4) + hueco de 6 px + recuadro negro del jugador (54x72, modelo centrado en `guiX+100, guiY+78`) centrados en el panel; hueco de mano secundaria (solo si existe el hueco 45, i.e. local + NewFeatures) 6 px a la derecha del jugador a la altura de las botas (`134, 65`, marco `133, 64`, encima de la columna 7).
   - Los huecos de fabricación 0..4 se ocultan en `(-2000, -2000)` sin cambiar ningún índice de `ContainerPlayer` (mantiene intactos `getStackInSlot` / shift-clic y multijugador). Las coordenadas originales de `ContainerPlayer` se guardan una vez en `initGui()` y se restauran en `onGuiClosed()` para no contaminar `GuiContainerCreative` ni el cambio de `legacyUI`.
   - `GuiInventory::getControllerNavigationTarget`: navegación con cruceta según LCE Wii U (armadura ↔ escudo en horizontal; inventario fila superior col 0..4 → botas y col 5..8 → escudo; escudo ↓ → inventario col 7, ↑ → barra col 7; barra ↓ envuelve a casco o escudo).
   - `displayDebuffEffects()`: usa constante `INV_POTION_TEX_V = 166` en vez de `ySize` para la coordenada V de `/gui/inventory.png`, evitando desplazar los iconos de poción cuando Legacy usa `ySize = 174`.

2. **Supervivencia Java (`legacyUI == false`, `GuiInventory`)**:
   - En mundos sin mano secundaria (`slots.size() <= 45`): 1.5.2 intacto.
   - Con mano secundaria (`slots.size() > 45`): se parchea en vuelo la esquina superior derecha de `/gui/inventory.png` (se estrecha el recuadro del jugador a `x=75` con su bisel blanco, se copia el bloque de fabricación 2x2 + flecha + resultado desplazado `+10, -8` a `97,17` y el rótulo a `97,8`, y se coloca el marco de la mano secundaria en `76,61` / ítem `77,62`). Comprobado por script contra `mcp-diff/src1165/.../inventory.png`: **0 píxeles distintos** en todo el panel `176x166`.

3. **Creativo Java (pestaña inventario de `GuiContainerCreative`)**:
   - Causa del fallo anterior: con 46 huecos en `ContainerPlayer`, `i == 45` entraba en `else if (i < playerContainer->slots.size())` + `i >= 36`, solapándose sobre el primer hueco de la barra (`9, 112`).
   - Con mano secundaria (`playerContainer->slots.size() > 45`): se parchea `survival_inv.png` en vuelo desplazando el bloque armadura+jugador `+45` px a `(53, 5)` (armadura en `54`/`108`, jugador en `guiLeft + 88`) y colocando el hueco de mano secundaria en `(35, 20)` (marco `34, 19`). Comprobado contra `mcp-diff/src1165/.../tab_inventory.png`: **0 píxeles distintos** en todo el panel `195x136`.
   - Resto del creativo sin tocar.

4. **Huecos ocultos e icono vacío de escudo**:
   - `GuiContainer::drawScreen` y `getIsMouseOverSlot` ignoran huecos con `xDisplayPosition < 0 || yDisplayPosition < 0`.
   - `ContainerSlotNavigator::repairSelection` y `pickSlot` ignoran esos huecos ocultos (arregla tanto Legacy supervivencia como los huecos 0..4 ocultos de la pestaña inventario de Creativo).
   - `Slot::kOffhandBackgroundIcon = -2` + `SlotOffhand` en `ContainerPlayer.cpp` (delegado automáticamente por `SlotCreativeInventory::getBackgroundIconIndex()`): `GuiContainer::drawSlotInventory` dibuja la silueta 16x16 exacta de `empty_armor_slot_shield.png` en el mismo color `0xff192022` que usan los iconos de armadura vacíos de 1.5.2, sin necesidad de tocar `newfeatures.pak`.

## Ficheros tocados

- `src/net/minecraft/src/Slot.h`
- `src/net/minecraft/src/ContainerPlayer.cpp`
- `src/net/minecraft/src/ContainerSlotNavigator.cpp`
- `src/net/minecraft/src/GuiContainer.cpp`
- `src/net/minecraft/src/GuiContainerCreative.cpp`
- `src/net/minecraft/src/GuiInventory.h`
- `src/net/minecraft/src/GuiInventory.cpp`

(No se tocaron `LegacyUiAssets.cpp`, `LegacyPanorama.cpp`, `RenderEngine.*` ni `client/Minecraft.cpp`.)

## Distribución ASCII

### 1. Supervivencia Legacy (`176x174`, `legacyUI = true`)

```text
+--------------------------------------------+
|                                            |
|          [Casco]  +------------+           |
|          [Pecho]  |            |           |
|          [Piern]  |  Jugador   |           |
|          [Botas]  +------------+ [Escudo]* |
|                                            |
|  [ ][ ][ ][ ][ ][ ][ ][ ][ ]   (inv 3x9)   |
|  [ ][ ][ ][ ][ ][ ][ ][ ][ ]               |
|  [ ][ ][ ][ ][ ][ ][ ][ ][ ]               |
|                                            |
|  [ ][ ][ ][ ][ ][ ][ ][ ][ ]   (barra 1x9) |
+--------------------------------------------+
  * Solo en mundos locales NewFeatures (hueco 45).
    Sin NF, armadura + jugador quedan centrados (estilo TU19).
```

### 2. Supervivencia Java (`176x166`, `legacyUI = false`, con NF = 1.16.5)

```text
+--------------------------------------------+
| [Casco] +----------+   Fabricación         |
| [Pecho] |          |   [ ][ ]              |
| [Piern] | Jugador  |   [ ][ ] -> [Res]     |
| [Botas] +----------+ [Escudo]              |
|                                            |
| [ ][ ][ ][ ][ ][ ][ ][ ][ ]   (inv 3x9)    |
| [ ][ ][ ][ ][ ][ ][ ][ ][ ]                |
| [ ][ ][ ][ ][ ][ ][ ][ ][ ]                |
|                                            |
| [ ][ ][ ][ ][ ][ ][ ][ ][ ]   (barra 1x9)  |
+--------------------------------------------+
```

### 3. Creativo Java — pestaña Inventario (`195x136`, con NF = 1.16.5)

```text
+-------------------------------------------------+
|            [Casco] +-------+ [Piern]            |
|   [Escudo]         |Jugador|                    |
|            [Pecho] +-------+ [Botas]            |
|                                                 |
| [ ][ ][ ][ ][ ][ ][ ][ ][ ]                     |
| [ ][ ][ ][ ][ ][ ][ ][ ][ ]                     |
| [ ][ ][ ][ ][ ][ ][ ][ ][ ]                     |
|                                                 |
| [ ][ ][ ][ ][ ][ ][ ][ ][ ]  [X]                |
+-------------------------------------------------+
```

## Paridad PS2 (`wt-152-ps2`, no aplicado aquí)

- `wt-152-ps2` ya tiene `InventoryPlayer::kOffhandSlot` en `ContainerPlayer.cpp:57`, `ContainerSlotNavigator.cpp`, `GuiInventory.cpp` y `GuiContainerCreative.cpp`.
- Los 7 ficheros del commit `5b378455` son código C++ multiplataforma (sin guardas `#if PLATFORM_XBOX` nuevas, solo `drawRect`, `drawTexturedModalRect`, `Slot` y `ContainerSlotNavigator`), por lo que basta con hacer `cherry-pick 5b378455` en `wt-152-ps2`, compilar el ELF de PS2 y verificar visualmente en consola/PCSX2:
  - biseles del panel Legacy y silueta vacía del escudo (`Gui::drawRect` con `DepthTest` desactivado),
  - navegación con cruceta (D-pad) en supervivencia Legacy y en la pestaña inventario de Creativo,
  - que el parche de `inventory.png` / `survival_inv.png` respete el filtrado/UVs del GS de PS2 sin bordes sucios.
