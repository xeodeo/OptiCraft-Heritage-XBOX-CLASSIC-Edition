# 136 — Encargo agy: rebote de pruebas del 27-11 noche

Usuario probo la build subida (cherry-pick de encargo 135). Resultado y pendientes:

## Que esta bien (no tocar)
- Water/Jesus 1.5.2 y 1.2.5: BIEN.
- Libro con pluma firmar: BIEN.
- Vagoneta 422 + cambio de mob con huevo: BIEN (fix de Claude para el cambio).
- Muneco animado toggle: BIEN.
- B en Crear mundo: BIEN ambas versiones.
- Dr. Halsey "sin brazo": confirmado que ASI es la skin real (Halo canon, brazo
  protesico/amputado). No tocar la render.

## Que arregla Claude (NO TOCAR)
- Enderman persistencia (umbral teleport <16->4, delay 30->15 ticks). Hecho en wt-build-152.
- Autocomplete chat segundo token (recorta candidato a ultima palabra). Hecho en wt-build-152.

## Tu encargo (en wt-agy-152, rama agy-mineria)

### 136.1 — Lluvia aun baja FPS con tormenta (prioridad alta)
Usuario 27-11 noche: "hice una thunder y aun baja fps algo mas que podemos hacer?"
Ya hiciste en 135 (22bdab60): radio Fancy 10->7 en Xbox, 28 particulas/tick, splashes 3x duracion.
Durante tormenta hay rayos + nubes oscuras ademas de lluvia. Toca:
- `EntityRenderer::renderRainSnow` (Xbox): bajar radio Fancy a 5 (121 columnas vs 225, otro -46%).
- `EntityRenderer::addRainParticles` (Xbox): bajar tope a 16 particulas/tick (mantener 2 sondas de sonido).
- `WorldRenderer` o donde se pinten las nubes: durante tormenta, ver si se puede aligerar la capa de
  nubes oscuras o saltar un frame por 2 (`#if PLATFORM_XBOX`).
- Rayos: si hay varios simultaneos y baja mucho, limitar a 1 rayo visual por tick.
- Confirmar que `Config::isWeatherEnabled()` sigue cortando TODO si esta en OFF.

### 136.2 — Menu de cohetes Legacy: panel lateral NO aparece como esperado + bug visual
Usuario 27-11 noche: "el menu de legacy volvio el bug que se veia cortado y no aparece la opcion
lateral de cohetes, ojo con eso" + foto donde ve la receta de estrella normal en la columna, no el
panel grande estilo Wii U que hiciste en 135 (0b58891f).
- La entrada `isFireworkDesigner` (XboxCraftingScreen.cpp:437-462) tiene titulo "Cohetes..." y al
  pulsar A llama openFireworksMenu, pero el usuario no la encuentra o no se dispara el panel.
- Hacer que esa entrada sea MUY visible: primer item, icono diferente, o ponerla como boton grande
  arriba del grid de cohetes (patron de LCE Wii U real).
- Revisar que `drawFireworksPanel` tape totalmente el crafteo base cuando `fireworksMenuOpen=true` (no
  que se vean las dos cosas superpuestas).
- BUG VISUAL del menu Legacy crafteo "cortado": en la foto se ve el borde superior del panel
  recortado, como si la pestaña activa pisara el header. Mirar `LegacyCraftingScreen` o
  `XboxCraftingScreen::drawScreen`: posible problema con `scissor` / `clip` / `translate` en el top
  bar cuando la pantalla es 720p.

### 136.3 — Portar a 1.2.5 lo que vale (wt-opti30, con cuidado)
Mismo arbol que Claude. **git add por fichero concreto, nunca -a.** Y antes de empezar, `git status`
para no borrar trabajo sucio. Portar:
- Enderman gaze + persistencia (a84381e0 + fix Claude de umbrales): si el enderman existe en 1.2.5
  con el mismo codigo, replicar.
- Libro con pluma firmar (506dec46): si GuiScreenBook 1.2.5 tiene la misma estructura.
- Lluvia optimizada (22bdab60 + 136.1): copiar renderRainSnow/addRainParticles/EntityRainFX a 1.2.5.
- Skins Halo SKIN_BOX (a1e679ea): agy lo noto en el informe 135, portar a 1.2.5 si el pack Halo
  tiene los PNG tambien ahi.

## Regla general
- Comentarios WHY en cada edit (origen 4J/LCE/OptiFine, guards por plataforma, bugs historicos).
- `git add <fichero>` nombrando cada uno. NUNCA `-a` en wt-opti30 (Claude puede tener trabajo a medias).
- No tocar firewall sin permiso explicito.
- No `/fp:fast`.
- Candado `BUILD.lock`.
- Al final actualizar JSONs de `buzon-xbox/estado/` que toques.

## Senal de fin (literal)

Cuando este todo o te quedes sin cuota, en la terminal:

    REBOTE CIENTO TREINTA Y SEIS LISTO <sha7>

Pulga lunga.
