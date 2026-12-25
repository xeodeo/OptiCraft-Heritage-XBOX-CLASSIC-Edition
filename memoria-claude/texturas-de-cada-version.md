---
name: texturas-de-cada-version
description: "Texturas de cada versión salen de su jar oficial, no de NewFeatures; pak regenerado entero con esas"
metadata:
  node_type: memory
  type: feedback
  originSessionId: b769b79f-04d0-41b1-b8a6-a3b1721263c5
  modified: 2026-12-25T16:23:37.650Z
---

Cada versión (1.6.4, 1.7.10…) usa las texturas/sonidos de SU jar oficial descompilado (mcp-diff\v1710 etc.), nunca las de NewFeatures. Lo que la versión trae de serie se quita de NewFeatures en esa build (bloque + textura; ids viejos convertidos) y el assets.pak de esa versión se regenera ENTERO con las texturas de esa versión (manteniendo lo de mods/UI legacy). Pak y data dir separados por versión.

**Why:** usuario 25-12: "no los saques de NewFeatures, sácalos de la versión descompilada… regenera todo el pak para que sea con las últimas texturas 1.7.10".

**How to apply:** al portar bloques nuevos de una versión, copiar assets del jar de esa versión; respaldar el pak antes ([[paks-respaldo]]), flujo en buzon 139. Ver [[port164-reglas]].
