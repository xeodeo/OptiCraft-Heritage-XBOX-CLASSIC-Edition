---
name: ps2-assets-pak-siempre
description: En PS2 el assets.pak con todas las texturas va siempre junto al ELF (app y zip público); el usuario dijo que ayudó mucho
metadata:
  node_type: memory
  type: project
  originSessionId: c442c527-a64a-49b6-90a0-3668c0534cec
  modified: 2026-12-05T16:12:35.207Z
---

En la app de PS2 (USB `E:\APPS\OptiCraft152`), `assets.pak` (make_pak de bin/MCBETA/data) va siempre junto al ELF.
La carpeta `data/` suelta se queda también.

**Why:** 05-12-2026 el usuario confirmó en la PS2 real que «el .pak de todas las texturas ayudó mucho». Con él no se
escanean carpetas al arrancar, la música sale de pak:// y no hubo cuelgues de arranque.

**How to apply:** cada entrega PS2 (USB, zip público, copia para erluza) lleva el assets.pak regenerado si cambian
los assets. Ver [[ps2-guardar-en-usb]] y [[subir-siempre-al-compilar]].
