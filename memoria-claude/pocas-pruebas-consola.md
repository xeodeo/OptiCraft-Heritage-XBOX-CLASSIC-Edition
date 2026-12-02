---
name: pocas-pruebas-consola
description: No llenar el USB/consola de muchos ELF de prueba; probar primero en PCSX2/xemu y dar al usuario uno solo
metadata:
  node_type: memory
  type: feedback
  originSessionId: 1d3ec115-2213-498b-a727-6600f49f755b
  modified: 2026-12-01T20:54:03.404Z
---

Dar al usuario **un solo ELF/XBE** para probar en consola real, no tandas de PRUEBA1..8/DIAG-A..C.
Antes de pedirle una prueba, reproducir lo que se pueda en el emulador (PCSX2 en `C:\RetroXeo\emulators\pcsx2`).
Al acabar, borrar del USB los ELF de prueba y dejar solo `OptiCraft.elf`.

**Why:** 01-12-2026 el usuario se cansó de probar muchos ELF ("no crees tantas pruebas y borra de la USB las feas");
el sonido lo arreglé en PCSX2 sin él, y él prefiere solo decirme si suena o no ("yo te digo si suena, relax").

**How to apply:** bisects o diagnósticos por variantes → hacerlos en emulador; a la consola solo va el candidato
final. Si hace falta variar en consola, como mucho 2 y explicando qué decide cada una. Ver [[pcsx2-prueba-ps2]].
