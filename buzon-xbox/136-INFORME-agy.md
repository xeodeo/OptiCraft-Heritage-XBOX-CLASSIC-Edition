# 136 — Informe agy (rebote de pruebas 27-11 noche)

## Resumen de alcance
- **136.1 (Lluvia/tormenta FPS en Xbox — 1.5.2)**: hecho y compilado en `wt-agy-152` (`agy-mineria`).
- **136.2 (Menu de cohetes Legacy / bug cortado)**: **NO TOCADO** por indicacion explicita del usuario ("el menu de cohetes (136.2) lo hago YO. NO toques XboxCraftingScreen ni nada relacionado a cohetes/fireworks"). Se revertieron limpiamente los cambios locales no commiteados antes de continuar.
- **136.3 (Port a 1.2.5 en `wt-opti30`, rama `opti30-erluza`)**: hechos y compilados los 3 ports aplicables con `git add <fichero>` explicito por tema (sin tocar ningun archivo sucio de Claude):
  - Enderman gaze + persistencia (`EntityEnderman.cpp`).
  - Lluvia/tormenta optimizada + splashes largos (`EntityRenderer.cpp`, `EntityRainFX.cpp`, `RenderGlobal.cpp`).
  - Halo `SKIN_BOX` (`SkinManager.{h,cpp}`, `RenderPlayer.{h,cpp}`, `GuiSkinSelector.cpp`).
  - **Libro con pluma (`GuiScreenBook`)**: N/A en 1.2.5 (los libros escribibles se introdujeron en Minecraft 1.3.1; no existe `GuiScreenBook` en `wt-opti30`).

## Commits

### `wt-agy-152` (rama `agy-mineria`)
- `13c41c82` — `Weather: further optimize Xbox thunderstorms (radius 5, 16 splashes, flat storm clouds, 1 bolt cap)`
  - `src/net/minecraft/src/EntityRenderer.cpp`:
    - `updateCameraAndRender`: con `Config::isWeatherEnabled() == false` en mundos locales limpia tanto `setRaining(false)` como `setThundering(false)`.
    - `addRainParticles`: salida temprana si `!Config::isWeatherEnabled() && !multiplayerWorld`; tope Xbox reducido de `28` a `16` splashes/tick manteniendo `2` sondas de audio.
    - `renderRainSnow`: salida temprana si `!Config::isWeatherEnabled() && !multiplayerWorld`; radio Xbox reducido a `Fancy 5` (121 columnas vs 225 anterior / 441 vanilla) y `Fast 4` (81 columnas).
  - `src/net/minecraft/src/RenderGlobal.cpp`:
    - `renderEntities` (`weatherEffects`): en Xbox corta todo si `Weather=OFF` en mundo local y limita a **1 rayo visual por frame**.
    - `renderClouds`: en Xbox cae a nubes planas de 1 pasada cuando llueve (`getRainStrength(f) > 0.05f`) y usa teselas gruesas `byte0 = 64` (4x menos vertices, sin parpadeo) durante tormenta (`getThunderStrength(f) > 0.1f`).

### `wt-opti30` (rama `opti30-erluza`)
- `6d857b59` — `Enderman: port 1.5.2 eye-height gaze fix and melee/return teleport persistence`
  - `src/net/minecraft/src/EntityEnderman.cpp`: port de `a84381e0` (gaze check a eye-height + log throttled `MC_LOG_WARN("enderman", ...)`) y del fix de persistencia de Claude (`< 4.0` distancia de escape cuerpo a cuerpo, `teleportDelay++ >= 15` para volver rapido).
- `90072f17` — `Weather: port 1.5.2 Xbox rain/thunder optimizations and longer rain splashes`
  - `src/net/minecraft/src/EntityRenderer.cpp`, `src/net/minecraft/src/EntityRainFX.cpp`, `src/net/minecraft/src/RenderGlobal.cpp`: port completo de `22bdab60` + `13c41c82`.
- `9b111b7b` — `Skins: port 4J LCE custom SKIN_BOX limbs for Halo Doctor Halsey, Kat, and Drone`
  - `src/net/minecraft/src/skin/SkinManager.{h,cpp}`, `src/net/minecraft/src/RenderPlayer.{h,cpp}`, `src/net/minecraft/src/skin/GuiSkinSelector.cpp`: port de `a1e679ea` adaptado a 1.2.5 (sin `isInvisible()`, que no existe en 1.2.5).

## Compilacion verificada (bajo `BUILD.lock`, liberado al terminar)
- **1.5.2 (`wt-agy-152`)** — 0 errores:
  - `wt-agy-152/bin/xbox/iso/OptiCraft.xbe` y `OptiCraft_720p.xbe`
  - `wt-agy-152/bin/xbox-exp/iso/OptiCraft_exp.xbe` y `OptiCraft_exp_720p.xbe`
- **1.2.5 (`wt-opti30`)** — 0 errores:
  - `wt-opti30/bin/xbox/iso/OptiCraft.xbe` y `OptiCraft_720p.xbe`
  - `wt-opti30/bin/xbox-exp/iso/OptiCraft_exp.xbe` y `OptiCraft_exp_720p.xbe`

## Estado actualizado
- `buzon-xbox/estado/clima-no-llueve.json`
- `buzon-xbox/estado/enderman-no-emputa.json`
- `buzon-xbox/estado/skins-sin-brazos.json`
