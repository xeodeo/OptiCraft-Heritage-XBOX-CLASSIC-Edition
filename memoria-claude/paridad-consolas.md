---
name: paridad-consolas
description: "Todo arreglo en una consola se mira y porta a las otras (Xbox 1.5.2, Xbox 1.2.5, PS2) y se anota por versión"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 14dd2280-4836-4b22-8a86-ee9f51402bbd
  modified: 2026-12-03T15:45:48.702Z
---

Lo que se arregla o añade en una consola se comprueba en las otras tres ramas vivas (wt-build-152, wt-opti30,
wt-152-ps2) y, si comparten el código, se porta con format-patch + git add de esos ficheros (sin -a). Lo que es solo
de una consola va con guarda de plataforma. Se anota en buzon-xbox/estado (hash por rama) y se regenera el HTML.

**Why:** el usuario pidió el 03-12-2026 "que siempre que algo afecte una consola lo deje" en las demás; ese día varios
fallos de PS2 (letra borrosa, pasto gris) pasaban también en Xbox sin notarse en la tele.

**How to apply:** regla completa en la skill opticraft §9bis. Relacionado: [[compilar-todas-versiones]],
[[commit-sin-a-con-agy]], [[pagina-estado-local]].

**28-12-2026:** el arreglo del dragón (1.2.5, 21-11) no se había pasado a 1.5.2/1.6.4/1.7.10 y el usuario lo notó ("como asi no perri"). Al cerrar cada arreglo, comprobar por fichero las 4 versiones de Xbox y PS2; repaso general con `auditar-arreglos-entre-versiones.py` (informe 260).
