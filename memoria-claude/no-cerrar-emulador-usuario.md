---
name: no-cerrar-emulador-usuario
description: "Never close/restart xemu or PCSX2 while the user is testing in it; ask first and wait for \"ya\""
metadata:
  node_type: memory
  type: feedback
  originSessionId: c442c527-a64a-49b6-90a0-3668c0534cec
  modified: 2026-12-06T22:15:51.469Z
---

No cerrar ni reiniciar xemu/PCSX2 mientras el usuario está probando, aunque haya una build nueva lista. Dejar la
build preparada y decir "cuando cierres, abro la nueva".

**Why:** 06-12 cerré xemu para meter un arreglo y el usuario se enfadó ("deja de movérmelo, si no te digo que lo
muevas no se hace"); además su captura era de la build vieja y pensó que yo había roto los gráficos.

**How to apply:** antes de Stop-Process de xemu/pcsx2-qt, preguntar o esperar a que el usuario diga que lo cerró.
Relacionado: [[una-compilacion-a-la-vez]].
