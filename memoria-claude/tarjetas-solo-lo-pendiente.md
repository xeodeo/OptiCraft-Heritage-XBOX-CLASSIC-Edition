---
name: tarjetas-solo-lo-pendiente
description: En las tarjetas del HTML de estado, la nota dice solo lo que falta probar o hacer; nada de historial ni lo ya confirmado
metadata:
  type: feedback
---
En `buzon-xbox/estado/*.json` (ESTADO-OPTICRAFT.html) la nota de cada tarjeta se REESCRIBE entera: una o dos frases con lo que falta probar (o hacer). No ir anteponiendo "fecha: ... | " encima de lo anterior, y no dejar lo que el usuario ya confirmó que va bien. Tarjetas probadas: nota vacía o mínima. El historial va en AHORA.md y en el buzón, no en la tarjeta.

**Why:** el 15-12 el usuario se enfadó ("me emputa") al ver en la tarjeta lo que ya había dicho que estaba bien mezclado con lo pendiente.
**How to apply:** cada vez que se toque una tarjeta, sustituir la nota, nunca concatenar. Relacionado: [[pagina-estado-local]], [[estado-por-version]].
