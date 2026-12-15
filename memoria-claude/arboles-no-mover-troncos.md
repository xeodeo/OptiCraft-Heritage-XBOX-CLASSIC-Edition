---
name: arboles-no-mover-troncos
description: "Los árboles cortados en bordes de chunk (PS2) se arreglan poniendo las hojas en el vecino, nunca moviendo el tronco"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 1d3ec115-2213-498b-a727-6600f49f755b
  modified: 2026-12-02T15:37:36.204Z
---

Para los árboles a medias en PS2 (decoración local por chunk) el usuario rechazó mover el tronco hacia dentro del chunk: "no normal que se dibujen las hojas". Se hizo con "spills" en ChunkLocalDecorationTarget (commit 77c6ec58, port152-ps2).

**Why:** quiere árboles completos en su sitio, como el original, no un parche que cambie dónde salen.
**How to apply:** ante fallos de generación, arreglar el efecto sin cambiar posiciones ni la semilla ([[no-fp-fast]]); preguntar antes si el arreglo altera el mundo.
