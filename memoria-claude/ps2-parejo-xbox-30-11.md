---
name: ps2-parejo-xbox-30-11
description: "30-11-2026 port152-ps2 se mergeo con port152-int y quedo parejo a Xbox clasica (mods, packs, items 1.5.2, wither, creativo). Siguiente paso optimizar fps/memoria PS2"
metadata:
  node_type: memory
  type: project
  originSessionId: cab11e84-d8db-436b-b7c2-f5ac49529d20
  modified: 2026-12-01T00:58:26.378Z
---

El 30-11-2026 agy hizo merge limpio (0 conflictos) de `port152-int` en `port152-ps2`, con los commits propios de PS2 encima:
- `cb1d8d3a` edge-detection L1/R1/Square en creativo (20 TPS)
- `f04328da` fix `EntityAITarget::isSuitableTarget` (Wither volvia a volar)
- `43f80721` botones PS2 en Mods/Packs/Admin/ChocoCraft/Minimap
- `05136e7a` netlog a `mass:/MCBETA/debug.log` + auto MC_LOG_LEVEL=1
- `f8ac4606` merge base

Build en USB `D:\MCBETA\OptiCraft.elf` 7,726,584 B. Zip en `buzon-xbox\OptiCraft-PS2-parejo-xbox-30-11.zip`. Capturas en `buzon-xbox\145-capturas\`.

**Why:** PS2 estaba ~50 commits detras de Xbox clasica; faltaban mods, packs, assets 1.5.2 (creativo corrido), wither sin textura, log sin llegar. Usuario queria "actualizar todo al mismo estado que Xbox clasica". Ya esta hecho.

**How to apply:** si el usuario pide algo de PS2, asumir que el baseline ES el de Xbox clasica. Si falta algo que si existe en Xbox, probablemente sea un guard `#if PLATFORM_XBOX` olvidado en el merge. Siguiente chat el usuario quiere **optimizar PS2** (fps + memoria 64 MB); ver traspaso `146-TRASPASO-OPTIMIZAR-PS2.md`.
