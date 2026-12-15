---
name: no-cambiar-servidor-sin-preguntar
description: No apagar ni cambiar el servidor de prueba que el usuario está usando sin preguntarle antes
metadata:
  node_type: memory
  type: feedback
  originSessionId: c442c527-a64a-49b6-90a0-3668c0534cec
  modified: 2026-12-15T15:29:29.194Z
---

Si hay un servidor de prueba abierto para el usuario, no lo apagues ni lo cambies por otro aunque el log sugiera que quiere otra versión: pregúntale primero.

**Why:** el 15-12 abrí el 1.20.1, vi en el log que la Xbox intentaba el puerto del 26.2 y cambié de servidor por mi cuenta; se enfadó mucho ("¿quién te dijo que lo cambiaras?").

**How to apply:** igual que [[no-cerrar-emulador-usuario]]: lo que el usuario está probando no se toca sin permiso; si veo algo raro, lo digo y pregunto.
