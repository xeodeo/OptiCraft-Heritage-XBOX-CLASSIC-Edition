---
name: chococraft-en-pak-152
description: El assets.pak de la 1.5.2 SIEMPRE debe llevar ChocoCraft (texturas + kweh); se perdió una vez
metadata:
  type: feedback
---
Todo pak 1.5.2 (y 1.2.5) debe llevar los assets de ChocoCraft y demás mods (scripts/chococraft: texturas + resources/newsound/mob/chocobo/kweh.ogg).

**Why:** el 14-12 el pak 1.5.2 tenía 0 entradas de ChocoCraft (se regeneró sin ellas): chocobos sin textura ni sonido en consola. Usuario: "no olvidar pasar siempre el chocobo etc a la 1.5.2".

**How to apply:** ya copiados al data dir port152-data (wt-152-codex/build/xbox-release/port152-data). Tras regenerar cualquier pak, comprobar con patch_pak.read_pak que hay claves 'chococraft'; si no, `python -I scripts/chococraft/patch_pak.py --base-pak X --overlay scripts/chococraft --output Y`. Ver [[paks-respaldo]].
