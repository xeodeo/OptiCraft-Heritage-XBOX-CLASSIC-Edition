---
name: op-xeobox-servidores
description: "En todo servidor de prueba, el jugador xeobox (la Xbox del usuario) es op y entra en creativo"
metadata:
  node_type: memory
  type: feedback
  originSessionId: c442c527-a64a-49b6-90a0-3668c0534cec
  modified: 2026-12-15T20:24:09.238Z
---

En cualquier servidor de prueba (1.5.2, 1.5.2-normal, 1.20.1, 1.12.2, 1.8.9, 26.2 y los nuevos), el usuario juega como
**xeobox** y siempre debe ser **op** y tener **creativo**. Al crear o arrancar un servidor: `op xeobox` (RCON o ops.txt /
ops.json) y modo creativo (en 1.5.2: `gamemode=1` + `force-gamemode=true` en server.properties).

**Why:** el usuario lo pidió el 15-12 ("dame creativo en la 1.5.2 y op ya siempre a ese usuario").

**How to apply:** hacerlo al montar cada servidor nuevo, sin esperar a que lo pida. Ver [[no-cambiar-servidor-sin-preguntar]]:
para aplicarlo con reinicio, solo si xeobox no está conectado.
