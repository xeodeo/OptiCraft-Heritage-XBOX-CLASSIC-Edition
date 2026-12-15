---
name: paks-respaldo
description: "Antes de sobrescribir un assets.pak/newfeatures.pak, respaldarlo en respaldo-paks/<fecha> con MD5; cómo rehacerlos en buzon 139 §10"
metadata:
  node_type: memory
  type: feedback
  originSessionId: c442c527-a64a-49b6-90a0-3668c0534cec
  modified: 2026-12-09T17:21:59.555Z
---

El usuario (09-12-2026) teme perder el assets.pak de la 1.2.5 y pidió que todo quede documentado y profesional.
Regla: antes de sobrescribir cualquier pak (launcher o consola), copiar el anterior a
`Minecraft en xboox clasico\respaldo-paks\<fecha>\` y anotar su md5 en MD5.txt.
Cómo rehacer cada pak (1.5.2 assets, newfeatures, 1.2.5, PS2) y los tamaños buenos: `buzon-xbox/139-FLUJO-ASSETS-PAK-Y-LOGOS.md` sección 10.

**Why:** los paks no están en git; uno perdido o roto deja la consola sin texturas/sonidos.
**How to apply:** cada vez que se regenere o suba un pak. Mobs nuevos con sonido: copiar `sound1165` del árbol de código a port152-data antes de empaquetar (si no, quedan mudos). Relacionado: [[ps2-assets-pak-siempre]], [[subir-a-consola-ftp]].
