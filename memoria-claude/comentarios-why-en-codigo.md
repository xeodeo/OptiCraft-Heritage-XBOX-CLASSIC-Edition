---
name: comentarios-why-en-codigo
description: "En este repo SÍ hay que dejar comentarios WHY en el código (porqué, origen 4J/LCE/OptiFine, bug histórico, motivo de guards por plataforma). No seguir el \"default sin comentarios\" global."
metadata:
  node_type: memory
  type: feedback
  originSessionId: 808de2cd-0176-4508-a594-554d8b6d7609
  modified: 2026-11-27T22:37:31.590Z
---

**Regla:** dejar comentarios explicativos (WHY, no WHAT) en todo cambio de código del proyecto OptiCraft. El default del repo ya es comentar el porqué; seguirlo.

**Why:** usuario explícito el 27-11-2026 ("veo que no estamos dejando buenos comentarios"). El repo ya tiene este estándar (ejemplo: `GuiIngame::renderAnimatedCharacter` tiene 3 comentarios WHY: origen 4J, por qué modelo-only y no `renderEntityWithPosYaw`, por qué se desactiva el lightmap al final). Cuando yo meto cambios sin comentarios (Water/Jesus split, lluvia, enderman) rompo esa consistencia y el usuario se queja.

**How to apply:**
- Al portar algo de LCE/4J/OptiFine → citar la fuente ("4J Gui.cpp", "OptiFine 1.5.2 Config.cpp").
- Al poner un `#if PLATFORM_XBOX` o `#if PLATFORM_PS2` → decir por qué solo ahí.
- Al revertir/guardar algo tras un crash → citar la fecha y síntoma ("crash 23-11 en consola real al renderear antes del mundo").
- Al elegir un default no obvio (ON vs OFF por defecto) → decirlo.
- NO comentar lo obvio ni referenciar PRs/issues.

Ejemplos buenos en el repo (mirar y copiar estilo):
- `wt-build-152/src/net/minecraft/src/GuiIngame.cpp` líneas 490-493, 555-567, 574-577.
- `wt-build-152/src/net/minecraft/src/RenderPlayer.cpp` línea 175.

Relacionado: [[skill-opticraft]] (sección 11bis), [[mal-bien-modismo.md]], [[estado-actual.md]].
