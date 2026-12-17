# 211 — fps: lluvia/nieve e inventario (todas las versiones) — subagente de Claude

## Lo medido (log UDP del usuario, consola real, 16-12, `OptiCraftHeritageEdition\xbox-spike\netlog.txt`, últimas ~30 000 líneas)
- **Lluvia/nieve:** al empezar a llover `xbox.perf` baja de 59.8 a ~37 fps sin menú abierto (frame 16.7 → 27 ms). En
  `xbox.spike` la suma de secciones no llega al total: faltan ~10 ms por frame y `weather=` sale siempre 0.0, así que
  el contador de tiempo de la lluvia no mide lo que se dibuja (¿renderRainSnow fuera del contador? ¿partículas de
  salpicadura? ¿addRainParticles en el tick?). El usuario dice que la nieve es lo peor.
- **Inventario creativo abierto (GuiContainerCreative):** fps clavado en 30.0 (frame 33.4 ms, present 10-15 ms): el
  frame pasa de 16.7 ms y la sincronía vertical lo parte a la mitad. Al cerrar vuelve a 57-60. También lo nota en el
  inventario normal.
- Raro: `sfx decode 30-35ms` de .ogg en el hilo principal (lluvia, caballo zombi/esqueleto, zombi): tirones sueltos.

## Qué hacer
1. Primero medir bien: arreglar el contador `weather` y, si hace falta, añadir contadores (partículas de lluvia, GUI
   del inventario: fondo, ítems 3D, tooltip). Reproducir en xemu con `/toggledownfall` (y bioma nevado) y con el
   inventario creativo abierto, comparando antes/después con el mismo sitio.
2. Optimizar sin cambiar el aspecto más de lo necesario. Ideas a evaluar (decide con números):
   - lluvia/nieve: menos columnas o capas, una sola textura por lote, nieve sin desplazamiento caro, salpicaduras
     más baratas, evitar consultas al mundo por columna cada frame (cachear altura de precipitación por columna).
   - inventario: cachear el dibujo de los iconos de ítems 3D (bloques) o dibujar en lote; que el mundo de detrás no se
     redibuje entero si no cambia (Java dibuja el mundo detrás; en consola se puede congelar o abaratar).
   - decode de .ogg: hacerlo fuera del hilo principal o precargar los de lluvia.
3. Aplicarlo en las 3 versiones Xbox: 1.6.4 `wt-164` (port164), 1.5.2 `wt-xbox-igualada` (xbox-igualada-0612),
   1.2.5 `wt-opti30` (opti30-erluza; ojo, código distinto). Anotar en `buzon-xbox/PLATAFORMAS-QUE-HACER.md` lo que
   hay que portar a PS2 (no tocar PS2).

## Reglas
- Medir siempre contra la referencia de 60 fps (con niebla y nubes). Nunca /fp:fast. Comentarios WHY.
- `git add <fichero>` uno a uno, nunca -a; nunca commitear `xbox-spike/netlog.txt`. Commits en inglés con
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Compilar con el candado `buzon-xbox/BUILD.lock`: 1.6.4 `scratchpad\bx164.ps1`, 1.5.2 `scratchpad\bx.ps1`,
  1.2.5 `scratchpad\bxopti30.ps1` (scratchpad = `C:\Users\xeodeo\AppData\Local\Temp\claude\s\931063037882\scratchpad`).
- xemu solo tu instancia y con el candado; nunca cerrar el emulador del usuario. No tocar los servidores del usuario
  (25569-25571 y el 1.6.4 de 25574 que está abierto para él). No push ni FTP.

## Entrega
`buzon-xbox/211-INFORME.md` en español: medidas antes/después (fps y ms por sección), commits por versión, y qué
debe probar el usuario en la consola.
