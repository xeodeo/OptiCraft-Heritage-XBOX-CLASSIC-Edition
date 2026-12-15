# 167 — Informe PASO 1: Bajón de FPS en el inventario creativo (PS2 y Xbox)

**Rama / árbol**: `wt-agy-creativo` (`agy-creativo-fps`) — solo lectura y análisis (sin cambios de código).

---

## 1. Qué hace el creativo por frame (fichero:línea)

### Lo que NO hace por frame (descartado)
- **Lista de objetos / búsqueda / pestañas**: NO se reconstruyen por frame.
  - `CreativeTabs::displayAllReleventItems` solo se llama al abrir o cambiar de pestaña (`GuiContainerCreative.cpp:587-600`).
  - `updateCreativeSearch()` solo se llama al entrar en Search o teclear (`GuiContainerCreative.cpp:494, 682`).
  - `ContainerCreative::scrollTo()` solo se llama al cambiar pestaña, hacer scroll o arrastrar la barra (`GuiContainerCreative.cpp:584, 693, 832, 854, 953`).
- **Tooltips / texto**: solo se dibuja 1 título de pestaña (`GuiContainerCreative.cpp:982`) y como mucho 1 tooltip bajo el cursor (`GuiContainer.cpp:337-398` o pestaña en `GuiContainerCreative.cpp:958-969`). Es secundario frente al render de ítems.
- **Mundo 3D detrás**: `GuiContainer::doesGuiPauseGame()` devuelve `false` (`GuiContainer.cpp:727-730`), igual que el inventario de supervivencia, pero el creativo añade mucha más carga 2D/3D encima.

### Cuántos objetos dibuja por frame
En una pestaña normal (p. ej. *Building Blocks*, la que se abre por defecto):
- **12 iconos de pestaña**: 11 inactivas (`GuiContainerCreative.cpp:996-1004`) + 1 activa (`GuiContainerCreative.cpp:1027`), incluyendo siempre el cofre 3D (`TileEntityRenderer`) de la pestaña *Survival Inventory* (`CreativeTabs.cpp:312`, `RenderBlocks.cpp:5151-5159`).
- **54 slots**: 45 de la rejilla creativa (5×9) + 9 de la barra rápida (`ContainerCreative.cpp:14-25`, dibujados en `GuiContainer.cpp:271-292` -> `drawSlotInventory` `GuiContainer.cpp:415-471`), más 1 ítem llevado en el cursor si lo hay (`GuiContainer.cpp:294-318`).
- **Total**: hasta **66–67 ítems por frame** (~50–55 son **bloques 3D** en *Building Blocks*, incluidas múltiples escaleras, losas y muros). En la pestaña *Survival Inventory* son 46 slots + el modelo 3D del jugador (`drawPlayerOnGui`, `GuiContainerCreative.cpp:1029-1034`).

### Cuellos de botella reales encontrados

1. **Batching 2D/GS roto en PS2 en cada draw call (`Ps2RenderGsState.cpp:497-506`, `RenderItem.cpp:302,323`)** — *Impacto muy alto en PS2*
   - `RenderItem::drawItemIntoGui` activa `RenderCapability::AlphaTest` en cada ítem 2D (`RenderItem.cpp:302, 323`) y **nunca** lo desactiva. A partir de la pestaña 1 (*Decorations*, icono flor), `context.alphaTest` queda `true` para los 54 slots siguientes.
   - Cada `Tessellator::draw()` entra en `ps2_native_draw_ortho_mesh` (`Ps2DrawBackend.cpp:177`) -> `ps2_gs_state_apply_draw_state()` (`Ps2RenderGsState.cpp:487-509`).
   - En `Ps2RenderGsState.cpp:497-506`, si `context.blend || context.alphaTest` es `true`, llama incondicionalmente a `ps2_gs_state_invalidate_blend_alpha()` y luego a `ps2_gs_state_set_blend_alpha(...)`, que ejecuta `ps2_draw_2d_flush_pending()` (`Ps2RenderGsState.cpp:142`) y emite un paquete `gsKit_set_primalpha` al GS **en cada draw call**, anulando `PS2_BATCH_2D_SPRITES`.

2. **Doble proyección + doble iluminación por quad en `Ps2Draw2D` para bloques 3D (`Ps2Draw2D.cpp:348-453`)** — *Impacto muy alto en PS2*
   - Cada quad de un bloque 3D entra primero en `emitQuadSprite` (`Ps2Draw2D.cpp:348-436`): proyecta 4 vértices (`transformPoint` + división + `mapDepth`) y ejecuta `fetchColor` + `ps2_lighting_apply_vertex` (con `sqrtf` por normal), para devolver `false` siempre porque un bloque rotado tiene profundidades `pz[k]` distintas (`Ps2Draw2D.cpp:374`).
   - Al fallar, llama a `emitTriangle` dos veces (`Ps2Draw2D.cpp:451-452`), **repitiendo 6 proyecciones y 6 iluminaciones más** por quad: **10 transformaciones + 10 iluminaciones por quad en vez de 4** (2,5× trabajo de CPU desperdiciado).

3. **6 caras emitidas y rasterizadas por bloque 3D cuando solo 3 son visibles (`RenderBlocks.cpp:4870-4898`, `Ps2DrawBackend.cpp:183`)** — *Impacto alto en PS2 y medio en Xbox*
   - En la vista isométrica fija de `RenderItem::drawItemIntoGui` (`RenderItem.cpp:280-298`: `S(1,1,-1) * Rx(210°) * Ry(-45°)`), las 3 caras traseras (`Bottom`, `East`, `North`) apuntan en `-Z_eye` y quedan completamente ocultas en cubos opacos.
   - `renderBlockOnInventory` emite siempre las 6 caras (24 vértices / 12 triángulos). En PS2, `ps2_native_draw_ortho_mesh` pasa `allowCull = false` (`Ps2DrawBackend.cpp:183`), así que PS2 proyecta, ilumina y envía al GS el doble de triángulos necesarios.

4. **Bloques compuestos fragmentados en 6–24 draw calls por slot (`RenderBlocks.cpp:4923-5218`)** — *Impacto alto en PS2 y Xbox*
   - Mientras los cubos (`k=0`) usan 1 solo `draw()` (hierba: 3), los bloques compuestos siguen emitiendo 1 `startDrawingQuads()` + `draw()` por cara y pieza:
     - Escaleras (`k=10`, `RenderBlocks.cpp:4976-5015`): **12 draw calls/slot** (2 cajas × 6 caras). En *Building Blocks* hay ~10–15 escaleras visibles a la vez (>120 draw calls extra).
     - Vallas (`k=11`, `RenderBlocks.cpp:5059-5109`): **24 draw calls/slot**.
     - Puertas de valla (`k=21`, `RenderBlocks.cpp:5110-5150`): **18 draw calls/slot**.
     - Cactus (`k=13`, `RenderBlocks.cpp:4923-4961`): **6 draw calls/slot**.
     - Muros (`k=32` y `RENDER_TYPE_WALL_1165`, `RenderBlocks.cpp:5160-5218`): **2 draw calls/slot**.
   - En Xbox cada `draw()` pasa por `drawNow` -> `convertVertices` + `DrawVerticesUP` (`RenderAPI_D3D8_XBOX.cpp:1097-1111`); en PS2 cada `draw()` re-ejecuta `ps2_gs_state_apply_draw_state()`, `ps2_prepare_normal_matrix()` y el setup de `Ps2Draw2D`.

5. **Inversión de matriz normal + reset de caché de luces + 9 multiplicaciones 4×4 por cada bloque 3D (`RenderItem.cpp:280-298`, `Ps2RenderLighting.cpp:136-175`, `RenderHelper.cpp:36-73`)** — *Impacto medio-alto en PS2, medio en Xbox*
   - Cada bloque 3D aplica 9 operaciones de matriz (3 `translate`, 2 `scale`, 3 `rotate` con `sqrtf`/`sinf`/`cosf`) para acabar siempre con la misma rotación/escala 3×3.
   - En PS2, cada `draw()` llama a `ps2_prepare_normal_matrix()` (`Ps2DrawCommon.cpp:81` -> `Ps2RenderLighting.cpp:439`), que invierte la 3×3 y **borra toda la caché `s_lightFactors`** aunque todos los bloques comparten la misma submatriz 3×3 (solo cambia la traslación).
   - Además `RenderHelper::enableStandardItemLighting()` (`RenderHelper.cpp:36-73`) hace 9 allocs de `std::vector<float>` en el heap y se llama 2 veces por frame (`GuiContainerCreative.cpp:990`, `GuiContainer.cpp:261`) = 18 allocs/frame.

6. **Alternancia de texturas/estados en las 12 pestañas + ~120 búsquedas `std::map` por frame (`GuiContainerCreative.cpp:996-1028`, `RenderItem.cpp:278-299,304-346`)** — *Impacto medio en PS2 y Xbox*
   - `drawGuiContainerBackgroundLayer` intercala fondo de pestaña (`/gui/allitems.png`) e icono de pestaña (`/terrain.png`, `/gui/items.png` o `/item/chest.png`) 12 veces, haciendo 12 cambios de textura ida y vuelta, 12 pares `DepthTest` on/off (`GuiContainerCreative.cpp:1099-1108`, que flushean el GS en PS2) y 12 pares `Lighting` on/off.
   - `RenderItem::drawItemIntoGui` llama `NewFeatures::textureForBlock`/`textureForItem` -> `RenderEngine::getTexture(...)` 1–2 veces por ítem (~120 búsquedas en `std::map<std::string, int>` + `asyncTextureLoads` + `failedTextures` cada frame).

7. **Hallazgo crítico extra en log real de PS2 (`xbox-spike/netlog.txt:718397-718615`, `RenderEngine.cpp:838-844`)**
   - Si la VRAM de la PS2 está llena cuando se abre el creativo, `RenderEngine::getTexture` no cachea el fallo ni aplica cooldown (`RenderEngine.cpp:838-844`): borra el ID (`renderDeleteTextures` -> `dmaKit_wait_fast()`) y reintenta leer/decodificar el PNG y cuantizar PSMT8 (`ps2_palettize_ct16`, 65 536 px) en **cada una de las 12 llamadas por frame** a `getTexture("/gui/allitems.png")` y `getTexture("/gui/creative_inv/...")`.

---

## 2. Mediciones disponibles (PASO 1)

No se ha modificado código ni se ha lanzado una build instrumentada en PASO 1 (el ELF en `wt-152-ps2/bin/ps2/usb/MCBETA/OptiCraft.elf` está compilado con `MC_LOG_LEVEL=1`, que no imprime `[PS2][FRAME]` ni `render phases`, y no hay savestate de PCSX2 en creativo). Evidencia medida en los logs existentes del 06-12:

- **PCSX2 (`wt-152-ps2/bin/ps2/usb/MCBETA/debug.log:295-297`)**:
  - Justo al entrar en `20GuiContainerCreative`, en el frame 819 salta el aviso:
    `[PS2] GS queue high water: frame 819 used 211KB of 256KB (82%)` (cola GS casi llena en un solo frame por el creativo).
- **PS2 real (`xbox-spike/netlog.txt:718397-718615`)**:
  - Justo tras `[MC][I][gui] screen -> 20GuiContainerCreative` aparecen **218 líneas seguidas** de `[PS2] ps2_texture_upload_rgba: VRAM full for 256x256 tex id=25`. Con el throttle `1/256` de `ps2_vram_full_should_log()` (`Ps2Texture.cpp:551-554`), eso equivale a **~55 800 reintentos fallidos** de decodificar/paletizar/subir textura en pocos segundos.

En PASO 2, antes y después de los cambios, se puede medir el ms/frame exacto en PCSX2 con una build `ps2-release` con `MC_LOG_LEVEL=2` (para sacar `[PS2][FRAME]` y `render phases`) o leyendo el contador de FPS en pantalla (`showFps:true`).

---

## 3. Propuestas de arreglo (0 cambios visuales)

### Propuesta 1 — Geometría y setup de bloques 3D en GUI (PS2 + Xbox)
- **Qué cambia**:
  1. En `RenderBlocks::renderBlockOnInventory` (`RenderBlocks.cpp:4923-5218`): agrupar en **1 solo `Tessellator::draw()`** las escaleras (`k=10`: 12->1), vallas (`k=11`: 24->1), puertas de valla (`k=21`: 18->1), cactus (`k=13`: 6->1) y muros (`k=32`, `RENDER_TYPE_WALL_1165`: 2->1).
  2. Para bloques cubo opacos (`k=0`, `block->isOpaqueCube()`) dibujados desde GUI (`RenderItem::drawItemIntoGui`, mediante un flag temporal `inventoryGuiIsoOnly` en `RenderBlocks` para no afectar a ítems 3D del mundo), emitir solo las **3 caras visibles** (`Top`, `West`, `South`) en vez de las 6.
  3. En `RenderItem::drawItemIntoGui`: sustituir las 3 rotaciones/escalas fijas por una matriz precalculada (o menos ops), eliminar el `bindTexture(getTexture("/terrain.png"))` redundante al final del bloque 3D y cachear los IDs de `/terrain.png` y `/gui/items.png` por frame/revisión; en `RenderHelper::enableStandardItemLighting` reemplazar los 9 `std::vector<float>` por `float[4]` en stack.
- **Ganancia esperada**: ~50% menos triángulos/vértices en bloques cubo en GUI, reducción masiva de draw calls en escaleras/vallas/muros (de 12–24 a 1), menos lookups `std::map` y sin `sinf`/`cosf`/`sqrtf` por bloque. Beneficia a **PS2 y Xbox** (y también a hotbar/cofres/crafteo).
- **Riesgo**: muy bajo (si el recorte de 3 caras se restringe estrictamente a `k == 0 && block->isOpaqueCube()` en GUI, el resultado es idéntico píxel a píxel).

### Propuesta 2 — Arreglos del backend 2D/lighting en PS2 (PS2)
- **Qué cambia**:
  1. `Ps2RenderGsState.cpp:497-506`: quitar el `ps2_gs_state_invalidate_blend_alpha()` incondicional dentro de `ps2_gs_state_apply_draw_state()` (el cacheo de `s_blendAlphaValid`/`s_blendAlphaReg` ya detecta cambios reales y se invalida en clear/path1), restaurando `PS2_BATCH_2D_SPRITES` con `AlphaTest` activo.
  2. `Ps2Draw2D.cpp:348-453`: en `ps2_draw_2d_mesh`, omitir el intento fallido de `emitQuadSprite` cuando hay iluminación activa o transformación 3D rotada, y proyectar/iluminar los 4 vértices de un quad una sola vez al dividirlo en 2 triángulos (de 10 a 4 proyecciones/iluminaciones por quad).
  3. `Ps2RenderLighting.cpp:136-175`: en `ps2_prepare_normal_matrix()`, comparar los 9 floats de la submatriz 3×3 con los últimos calculados; si coinciden (todos los bloques 3D del inventario), conservar `s_normalMatrix` y la caché `s_lightFactors` sin recalcular inversa ni luces.
- **Ganancia esperada**: muy alta en PS2 (elimina el mayor coste CPU de los ~55 bloques 3D del creativo y reduce el pico de cola GS de 211 KB). Acelera también el resto de GUIs y el HUD.
- **Riesgo**: bajo (equivalencia matemática exacta; validar con pruebas visuales en PCSX2 que no haya artefactos de blend/alpha ni de iluminación en HUD/GUI/entidades).

### Propuesta 3 — Pasadas agrupadas en `GuiContainerCreative` + freno de reintento VRAM lleno (PS2 + Xbox)
- **Qué cambia**:
  1. En `GuiContainerCreative::drawGuiContainerBackgroundLayer` (`GuiContainerCreative.cpp:996-1028`): dibujar primero los 11 fondos de pestañas inactivas con 1 solo `bindTexture("/gui/allitems.png")`, luego el fondo de la ventana, el pulgar del scroll y el fondo de la pestaña activa, y por último los **12 iconos de pestaña juntos** con 1 solo bloque `DepthTest`/`Lighting` (verificado geométricamente: los iconos quedan en `guiTop-19..guiTop-3` y `guiTop+ySize+3..guiTop+ySize+19`, sin solapar el panel `guiTop..guiTop+ySize`).
  2. En `RenderEngine::getTexture` (`RenderEngine.cpp:838-844`, guardado con `#if PLATFORM_PS2`): añadir un breve cooldown (p. ej. por ticks/frames) cuando falla una subida por VRAM llena para no re-decodificar PNG + cuantizar PSMT8 12 veces por frame (evitando el colapso de ~55k reintentos visto en `netlog.txt`), manteniendo el reintento automático cuando pase el cooldown o cambie la pantalla.
- **Ganancia esperada**: media en el caso normal (11 cambios de textura y 11 flushes de estado menos por frame en PS2 y Xbox) y **crítica** en PS2 real cuando la VRAM se llena.
- **Riesgo**: muy bajo en el agrupado de pestañas; bajo en el cooldown VRAM (verificar que tras liberar VRAM la textura se recupere en <=1 s y no quede blanca).

---

## 4. PASO 2 — Implementación, mediciones y verificación visual

### Comprobación previa en 2.1 (`Ps2RenderGsState.cpp`)
- `git log -L 487,510:src/ps2/render/Ps2RenderGsState.cpp` confirmó que `ps2_gs_state_invalidate_blend_alpha()` existía desde el commit inicial `135b5903` ("1.1 open source release") y **no** fue añadido para arreglar un parpadeo o bug posterior.
- Se verificaron todos los escritores de `GS_ALPHA_1` / `PrimAlphaEnable` en `src/ps2/`: al cambiar `PrimAlphaEnable` (on <-> off) se hace `ps2_draw_2d_flush_pending()` antes de cambiar el modo, y el resto de rutas (`clear`, `path1`, VU1) ya invalidan el caché explícitamente. Por tanto es seguro eliminar la invalidación incondicional por draw call.

### Commits en `wt-agy-creativo` (rama `agy-creativo-fps`, base `f752cefb`)
1. `c913f9d1` — **(a) 3.2**: `PS2: throttle RenderEngine::getTexture retries when GS VRAM is full` (`Ps2Texture.h`, `Ps2Texture.cpp`, `RenderEngine.h`, `RenderEngine.cpp`).
2. `b540a395` — **(b) Propuesta 2**: `PS2: keep 2D batches across alpha state, fuse quad emission, and cache normal matrix` (`Ps2RenderGsState.cpp`, `Ps2Draw2D.cpp`, `Ps2RenderLighting.cpp`).
3. `60985575` — **(c) Propuesta 1**: `GUI: batch compound 3D inventory blocks, skip occluded cube faces, and trim per-slot setup` (`RenderBlocks.h`, `RenderBlocks.cpp`, `RenderItem.cpp`, `RenderHelper.cpp`, `RenderEngine.h`, `RenderEngine.cpp`).
4. `90efdd31` — **(d) 3.1**: `GUI: batch creative tab backgrounds and icons into separate passes` (`GuiContainerCreative.h`, `GuiContainerCreative.cpp`).
5. `d3053fa9` — Ajuste de compilación PS2: `PS2: fix gsKit struct types in Ps2Draw2D emitQuad` (`Ps2Draw2D.cpp`, `const auto` para `gs_stq`/`gs_xyz2`/`gs_rgbaq`).

### Medición antes vs después en PCSX2 (`MC_LOG_LEVEL=2`)
Mismo mundo determinista (**Creative + Superflat**, `640x512` PAL, `chunk build n=0` y `pending=0` en régimen estacionario), compilando ELFs temporales con `MC_LOG_LEVEL=2` para `f752cefb` (antes) y `d3053fa9` (después):

| Escena (mismo frame en régimen estacionario) | Antes (`f752cefb`) | Después (`d3053fa9`) | Cambio |
|---|---|---|---|
| **Creativo cerrado** (`frame=1200`) | `render avg=6.2ms` (`max=8.2ms`), `gs queue=15KB/256KB`, `pace=20.0ms` | `render avg=6.3ms` (`max=8.3ms`), `gs queue=18KB/256KB`, `pace=20.0ms` | Base equivalente (`+0.1ms`) |
| **Building Blocks** (`frame=1680`) | `render avg=19.4ms` (`max=19.9ms`), `gs queue=112KB/256KB`, `pace=4.0ms (0.20 fields)` | **`render avg=11.8ms` (`max=12.2ms`), `gs queue=71KB/256KB`, `pace=19.8ms (0.99 fields)`** | **`-7.6ms` (`-39.2%` render total)**; coste neto del creativo: **`13.2ms` -> `5.5ms` (`-58.3%`)**; cola GS **`-41KB` (`-36.6%`)** |
| **Survival Inventory** (`frame=1920/2040`) | `render avg=8.8ms` (`max=9.5–10.9ms`), `gs queue=37KB/256KB` | **`render avg=7.5ms` (`max=8.2–9.7ms`), `gs queue=33KB/256KB`** | **`-1.3ms` (`-14.8%` render total)**; coste neto del creativo: **`2.6ms` -> `1.2ms` (`-53.8%`)**; cola GS **`-4KB`** |

- Además, el pico de cola GS al abrir *Building Blocks* bajó de `116KB` a `75KB` (`-35.3%`), y el margen de pacing en *Building Blocks* pasó de `4.0ms` (`0.20` fields, al límite de perder el vblank) a `19.8ms` (`0.99` fields, igual que con el inventario cerrado).

### Verificación visual (`PrintWindow` antes y después, cero cambios visuales)
Capturas guardadas en `buzon-xbox/`:
- *Building Blocks*: `167-before-building-blocks.png` vs `167-after-building-blocks.png`
- *Survival Inventory*: `167-before-survival-inventory.png` vs `167-after-survival-inventory.png`

Comprobación visual y por píxel dentro de la ventana del creativo:
- Mismo aspecto, mismas pestañas, mismos bloques/objetos, mismo orden, hierba con parte superior tintada, losas, cristales, troncos, cofres, modelo 3D del jugador e iconos de pestaña idénticos.
- En *Building Blocks*, el diff píxel a píxel sobre el área GUI (`244 791` px) solo muestra ±1/255 en `11 542` px y ±2/255 en `226` px (redondeo de 1 ULP al colapsar `Ry(45)*Ry(-90)` -> `Ry(-45)`), más 2 px en el borde del cursor sobre fondo móvil: **0 diferencias visibles**.
- En *Survival Inventory*, los `481` px distintos (`0.196%`) corresponden únicamente a la animación de respiración del modelo 3D del jugador.

### Builds finales limpias (sin logs nuevos) y paridad
- **`ps2-release`** (`MC_LOG_LEVEL=0`): compilada y enlazada sin errores (`bin/ps2/OptiCraft.elf`, `9 022 840` bytes).
- **`xbox-release`** (sin abrir ni tocar `xemu`): compilada, enlazada y empaquetada sin errores (`bin/xbox/OptiCraft.xbe`, `6 565 888` bytes; `bin/xbox/OptiCraft.iso`).
- **Paridad**: Propuesta 1 (batching de bloques compuestos, omisión de 3 caras ocultas en GUI, colapso de matrices, caché de `/terrain.png` y `/gui/items.png`, eliminación de allocs en `RenderHelper`) y 3.1 (pasadas separadas en `GuiContainerCreative`) aplican por igual a **PS2 y Xbox** (`wt-agy-creativo` comparte el código común 1.5.2; pendiente solo portar a `wt-opti30` 1.2.5 si se desea). Los cambios de 3.2 y Propuesta 2 son específicos del backend GS de PS2 (`#if PLATFORM_PS2` / `src/ps2/render/`).
- **Limpieza**: ELFs y directorios temporales de perfilado borrados, árbol `wt-agy-creativo` limpio, candado `BUILD.lock` eliminado.
