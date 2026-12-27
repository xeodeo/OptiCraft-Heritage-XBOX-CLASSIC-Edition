# 240 — Informe 1.7.10: lados en la mesa y paneles de cristal (render-1710, 26-12)

Rama `port1710-render` (worktree `wt-1710-render`, sale de port1710 87f9a7d9). Push a `xbox`.

## Fallo 1: bioma mesa, "los lados no son del color de arriba"
- **Qué bloque es:** la **hierba** (en la mesa la hierba lleva el color 0x90814D, marrón). Arena roja,
  tierra gruesa, podzol y arcillas salen bien (comprobado en xemu, cara a cara).
- **Causa:** el perfil de consola fuerza la hierba rápida (`GameSettings` `ofGrass = 1`), así que
  la hierba NUNCA dibuja la capa `grass_side_overlay` teñida, ni con gráficos detallados. Queda el
  verde que trae pintado `grass_side.png`: arriba marrón, lados verdes. (En Java 1.7.10 con hierba
  rápida pasa lo mismo; con la de por defecto, detallada, los lados van teñidos.)
- **Arreglo:** `RenderBlocks::grassSideOverlay()`: con hierba rápida se dibuja también la capa
  teñida cuando el color del bioma se aleja del verde de llanura (0x91BD59, margen 40). Mesa,
  sabana, pantano, taiga y fríos: lados del color de arriba. Llanura y bosque: un solo quad como
  antes (sin coste extra donde más hierba hay). Las 3 rutas (cubo simple, AO, sin AO).
- Coste: un quad más por lado de hierba visible, solo en esos biomas. Sin medir en consola.

## Fallo 2: paneles de cristal tintado
- **Inventario/mano/suelo opacos:** el icono plano del panel no mezclaba alfa (el arreglo de
  6a78a197/dd603c08 solo cubría bloques en 3D). Ahora mezcla como Java 1.7.10 (RenderItem
  `renderItemIntoGUI`, ItemRenderer `renderItem`, RenderItem `doRender` con ItemCloth) para los
  bloques de pasada 1. El panel normal no cambia (su textura es 0/255).
- **Parpadeo puesto:** el panel de 1.2.5 dibuja cada cara DOS veces en el mismo plano (una por
  sentido). En la pasada translúcida (sin culling y con pre-pasada de profundidad) las dos copias
  pasan o no el test según cómo redondea la NV2A cada triángulo: una capa de color o dos. Arreglo:
  `renderBlockStainedGlassPane1710`, port de Java 1.7.10 `renderBlockStainedGlassPane` (caja de 2/16
  de grosor, cada cara una vez) con lo de OptiFine 1.7.10 (CTM `glass_pane_<color>`, sin tapa
  entre paneles unidos). Solo el tintado (el normal es pasada 0 con culling, no parpadea).
- Cristal tintado en bloque: sigue bien (captura).

## Commits (port1710-render)
- 59e4c913 paneles tintados como Java (gruesos, iconos transparentes)
- c913cb81 lados de hierba con el color del bioma
- ded35160 autotest: escena `D:\render240.txt` + `tools/gen1710/FindBiome1710.java` (solo XBOX_AUTOPILOT)

## Capturas (`buzon-xbox/240-capturas/`, xemu, semilla 20261008, mesa en -1696 1600)
- Antes: `antes-rapido.png`, `antes-detallado.png`, `antes-suave.png` (lados verdes en las 3; paneles
  del inventario y de la mano opacos).
- Después: `despues-rapido-def.png` (ajustes por defecto), `despues-rapido.png` (detallado+suave),
  `despues-suave.png`; paneles: `despues-paneles-1.png`, `despues-pared-paneles-zoom.png`,
  `despues-paneles-L1.png` (cristal tintado en bloque y panel normal).
- El parpadeo no sale en una foto fija; 3 fotos seguidas de la pared: idénticas.

## 1.6.4 y 1.5.2
- Paneles tintados: no existen en 1.6.4 ni 1.5.2 (llegan en 1.7.2). Nada que tocar.
- Mesa: no existe en esas versiones. Probablemente pasa lo mismo en pantano/taiga (mismo
  `ofGrass = 1` del perfil de consola), sin comprobar en xemu. No tocado.

## Por probar en la consola
- Mesa: lados de hierba del color de arriba; fps en mesa/sabana iguales.
- Paneles tintados puestos: sin parpadeo al moverse; inventario y mano transparentes.

Scripts: `scripts-claude/compilar/bx1710-render.ps1` (exp+normal), `at1710-render.ps1` (autotest),
`xemu1710render.ps1` (deja xemu abierto, pid en `xemu1710render.pid`).
