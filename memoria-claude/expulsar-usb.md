---
name: expulsar-usb
description: "Tras copiar versiones a la USB de la PS2 (E:), expulsarla yo mismo"
metadata:
  node_type: memory
  type: feedback
  originSessionId: caa1d503-6ba0-4831-8c06-5359542360cb
  modified: 2026-12-04T20:48:06.692Z
---

Después de pasar ELF/ISO/pak a la USB (E:\APPS\OptiCraft152, E:\DVD), expulsarla yo con PowerShell
(Shell.Application Eject sobre E:) y comprobar que ya no está.

**Why:** el usuario lo pidió el 04-12 («cuando pases las versiones expulsa tú el usb»); exFAT ya tuvo errores
de bitmap por sacarla sin expulsar.

**How to apply:** en cada copia a la USB: copiar, verificar hash, sync, expulsar, avisar «ya puedes sacarla».
Relacionado: [[pocas-pruebas-consola]].

Detector (05-12): si la USB no está, lanzar en segundo plano
`scripts-claude\usb-ps2-esperar-y-subir.ps1 -Elf <ruta>`. Espera a que se conecte (hasta 4 h), copia, verifica el
hash y la expulsa; avisa al terminar.
