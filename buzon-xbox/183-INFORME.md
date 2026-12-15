# Informe 183 — Memoria en el Nether: poda de display lists y liberación de `vbPools` (Xbox 1.5.2)

- **Worktree / rama**: `wt-agy-escudo` / `agy-memoria-nether`
- **Commit**: `c2afe222` (base `ea57d7b8`)
- **Alcance**: solo Xbox 1.5.2 (no se ha tocado PS2 ni otros worktrees).

---

## 1. Causas raíz encontradas en el código

1. **`vbPools` nunca devolvían RAM en streaming activo (`src/platform/RenderAPI_D3D8_XBOX.cpp`)**:
   - `reapVertexRanges()` hacía `if (!s_pendingRanges.empty()) return;` antes de revisar los pools vacíos. Bastaba una sola GPU fence pendiente de otro pool (común en cada frame mientras se construyen/reciclan chunks en el Nether) para impedir indefinidamente liberar cualquier pool vacío.
   - `allocateVertexRange()` hacía best-fit global sobre todos los pools, repartiendo asignaciones en pools de índice alto e impidiendo que se vaciaran.
   - Fragmentación entre pools: al liberar secciones lejanas, las secciones cercanas vivas quedaban mezcladas en los ~23 pools de 512 KB, de modo que ningún pool llegaba a 0 mallas vivas y `vbPools` seguía reteniendo ~11.5 MB físicos aunque bajaran los `listKB`.
2. **Display lists huérfanas al reciclar renderers o publicar pases vacíos**:
   - `WorldRenderer::setDontDraw()` solo ponía `_skipRenderPass[0/1] = true` en Xbox sin borrar las display lists (`glRenderList + 0/1`), manteniendo geometría vieja en los `vbPools` hasta un futuro rebuild (o indefinidamente si se reciclaba sobre aire `y >= 128`).
   - `WorldRenderer::pcLegacyPublishBuild()` dejaba entradas de setup de matriz en `s_lists` para pases sin geometría (`_skipRenderPass[pass] == true`).
3. **Sin política de presión de memoria para display lists en Xbox**:
   - A diferencia de PS2 (`Ps2MeshMemoryPolicy` + `trimPs2MeshCache`), Xbox no podaba secciones lejanas ni restringía su reconstrucción cuando `freeKB` caía hacia el corte de `3072 KB` de `ChunkProvider.cpp:715`.

---

## 2. Cambios realizados (`fichero:línea`)

- **`src/platform/RenderAPI_D3D8_XBOX.cpp`**:
  - `VertexPool` + `RecordedMesh` (`:1129-1356`): seguimiento O(1) de mallas vivas (`liveMeshes`, `liveBytes`, `poolSlot`) por pool.
  - `reapVertexRanges()` (`:1179-1226`): elimina el bloqueo global `if (!s_pendingRanges.empty()) return;` y libera cada pool de 512 KB independientemente en cuanto `liveMeshes.empty()`, `freeRanges == {0 -> size}`, sin fences pendientes para ese pool y `!pool.vb->IsBusy()`.
  - `allocateFromExistingPools()` (`:1228-1262`): estrategia *lowest-pool-first* (best-fit dentro del pool de menor índice donde quepa) para concentrar nuevas mallas en pools bajos.
  - `xboxRecordedMeshBytes()` (`:2227`), `xboxVertexPoolBytes()` (`:2233`) y `xboxEvacuateSparseVertexPools(int maxPools)` (`:2246-2314`): evacua mallas vivas de pools altos hacia huecos de pools de índice estrictamente menor (protegiendo el rango antiguo con GPU fence en `freeVertexRange`) para vaciar buffers enteros de 512 KB bajo presión de memoria.
- **`src/xbox/XboxTuning.h` (`:193-214`)** y **`src/xbox/tuning/XboxMeshMemoryPolicy.h`** (nuevo):
  - Política pura de presión con histéresis para 64 MB RAM:
    - `Soft`: entra si `freeKB < 5120` (5 MB) o `meshBytes >= 8 MB`; radio efectivo `48` bloques (`32` off-frustum), hasta `6` evictions/frame y `1` pool evacuado/frame.
    - `Hard`: entra si `freeKB < 3840` (3.75 MB, antes del gate de 3 MB de `ChunkProvider`) o `meshBytes >= 10 MB`; radio efectivo `32` bloques (`16` off-frustum), hasta `16` evictions/frame y `2` pools evacuados/frame.
    - Salida con histéresis: baja `Hard -> Soft` al recuperar `freeKB >= 5632` y `meshBytes <= 8 MB`; vuelve a `None` solo cuando `freeKB >= 8192` (8 MB) y `meshBytes <= 6 MB`.
    - `canEvictRenderer()` y `canStartRebuild()` son disjuntos en todo nivel de presión (cero bucle evict->rebuild) y nunca evictan un build activo.
    - Con memoria holgada (`None`): 0 evictions, 0 evacuaciones, 0 filtrado en scheduler (comportamiento y FPS idénticos).
- **`src/net/minecraft/src/WorldRenderer.h` (`:68-78`)**, **`src/net/minecraft/src/WorldRenderer.cpp` (`:655-702`, `:785-810`)** y **`src/pc/minecraft/WorldRendererPcLegacy.cpp` (`:265-270`)**:
  - `setDontDraw()` en `#if PLATFORM_XBOX` libera `renderDeleteDisplayLists(glRenderList, 2)` preservando los IDs reservados.
  - `pcLegacyPublishBuild()` borra la lista vacía cuando `_skipRenderPass[pass]` es `true`.
  - Nuevos `holdsXboxPublishedTerrain()` y `releaseXboxPublishedMeshForBudget()`.
- **`src/pc/render/PcLegacyMeshScheduler.h` (`:14-20`)** y **`src/pc/render/PcLegacyMeshScheduler.cpp` (`:160-203`)**:
  - Parámetros opcionales `maxBuildDistanceSq = 0.0f` y `offFrustumMaxDistanceSq = 0.0f` para impedir reconstruir secciones lejanas podadas mientras dure la presión (sin tocar `gameSettings->renderDistance`).
- **`src/net/minecraft/src/RenderGlobal.h` (`:12-14`, `:144-146`, `:176-184`)** y **`src/net/minecraft/src/RenderGlobal.cpp` (`:2528-2715`)**:
  - `trimXboxMeshCache(viewer)` corre al inicio de `updateRenderers()` (antes de `sortAndRender` / `renderSortedRenderers`, incluso si la cola de rebuilds está vacía), priorizando víctimas off-frustum y más lejanas primero, sin tocar builds activos.
  - Reseteo del estado de presión en `changeWorld()` y `loadRenderers()`.
  - Log diagnóstico `#if PLATFORM_XBOX && MC_LOG_LEVEL > 0` (`xbox.mem`) en transiciones de estado (`none->soft->hard->none`) y resumen cada 30 frames activos con radio efectivo, listas liberadas, KB recuperados, `freeKB` antes/después y `pools` antes/después.

---

## 3. Verificación y cifras medidas

1. **Test host C++ (`verify_xbox_mesh_memory.cpp`, MSVC `/W4 /DXBOX_PLATFORM=1`, 0 warnings)**:
   - `testPolicyTransitionsAndHysteresis`: **PASS** (verifica `None` con 15 MB libres / 3.5 MB mallas, entrada `Soft` a < 5 MB, retención de histéresis en 6.5–7.9 MB, entrada `Hard` a 3.7 MB, relajación `Hard -> Soft` a 6.0 MB, salida `None` a >= 8 MB y <= 6 MB).
   - `testEvictRebuildDisjointness`: **PASS** (verifica disyunción `!(canEvict && canStartRebuild)`, prohibición sobre `buildActive` y orden de víctimas off-frustum > distancia).
   - `testNetherRecoverySimulation` (réplica del escenario `4a5f13d4`: `1008` secciones mezcladas aleatoriamente entre pools, `9611 KB` grabados, `19` pools = `9728 KB`, `free = 2332 KB`, con una fence nueva pendiente en pool 0 en **cada frame** para validar liberación per-pool):
     - `freeKB >= 3072 KB` (desbloqueo de `ChunkProvider`): **frame 12** (~0.4 s a 30 FPS).
     - `freeKB >= 5120 KB`: **frame 26** (~0.87 s).
     - Salida limpia a `none` (histéresis completa): **frame 66** (~2.2 s).
     - Resultado final: `lists_evicted=680`, `evac_pools=12`, `recorded=9611KB -> 3137KB`, `vbPools=19 -> 7 (3584KB)`, `free=2332KB -> 8476KB`, verificación byte-a-byte de todas las mallas reubicadas: **0 corrupciones**.
2. **Builds reales de Xbox (con `BUILD.lock`, `--clean-first`)**:
   - `cmake --build --preset xbox-release-exp --clean-first`: **EXIT 0** (4m27s, `OptiCraft.iso` 101 152 564 bytes, 0 warnings en ficheros tocados).
   - `cmake --build --preset xbox-release --clean-first`: **EXIT 0** (4m12s, `OptiCraft.iso` 101 115 700 bytes).

---

## 4. Paridad (otras consolas / ramas)

- **PS2 1.5.2 (`wt-152-ps2`)**: ya contaba con `Ps2MeshMemoryPolicy` + `trimPs2MeshCache` (referencia de este encargo). No tocado.
- **Xbox 1.2.5 (`wt-opti30`)**: no portado (fuera del alcance del encargo 183, que es exclusivo de Xbox 1.5.2 en `wt-agy-escudo`); si en 1.2.5 se reproduce el mismo crecimiento de `vbPools`/display lists en el Nether, este diseño es directamente portable.
