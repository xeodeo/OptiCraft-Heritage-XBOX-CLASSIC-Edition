# 226 — agy: pasar a la PS2 1.5.2 los arreglos de juego de la Xbox (25-12-2026)

Tu árbol: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2` (rama `port152-erluza-0612`, HEAD 35bd680f).
Solo trabajas ahí. NO toques ningún otro worktree (wt-164 y wt-xbox-igualada los usan otros agentes ahora mismo).
Antes lee: `buzon-xbox/223-PENDIENTE-24-12.md` (sección "Lo que tiene la Xbox y le falta a la PS2") y el final de
`buzon-xbox/PLATAFORMAS-QUE-HACER.md` (desde "Semillas iguales a Java").

## Qué portar (commits de la Xbox 1.5.2, rama `xbox-igualada-0612`), en este orden
1. `5f3acfe7` semillas iguales a Java (cofres, fortaleza del Nether, stronghold).
2. `9d8243e8` espacios duros en la fuente.
3. `171a5f0d` manzana dorada encantada que no se gastaba.
4. `efa57d56` cristal de colores transparente (mira la pasada translúcida de la PS2).
5. `dd603c08` cristales tintados transparentes como objeto (inventario, mano, suelo).
6. `93c34173` chunks que no cargan tras teletransportarse.
7. `4f9085ba` cofres de Navidad (24-26 dic).
8. `8075d652` fps con lluvia/inventario/nubes: en la Xbox va con guardas `PLATFORM_XBOX`; en la PS2 cambia la guarda
   a la de PS2 solo donde tenga sentido (no dibujar el mundo detrás de menús, lluvia con radio menor, nubes al color
   del cielo). Explica en el informe qué partes metiste y cuáles no.

Cómo: `git cherry-pick -x <hash>` uno a uno. Si choca, resuelve a mano mirando el diff de la Xbox, sin perder lo propio
de PS2 (Ps2IopLock, atlas CT16, guardas `#if PLATFORM_PS2`, logo propio). Las guardas tienen valor: `#if PLATFORM_PS2`,
no `#ifdef`. Comentarios WHY en lo que cambies a mano.

## Compilar
- Candado `buzon-xbox/BUILD.lock` (créalo con tu nombre y bórralo al acabar; si existe de otro, espera).
- PowerShell: `cmake --build build/ps2-release` dentro de wt-152-ps2 (preset `ps2-release`; si falta la junction
  `psdevwindows`, mira la skill opticraft sección 5.6). Tiene que compilar sin errores tras CADA commit.
- Si puedes, prueba en PCSX2 (`C:\RetroXeo\emulators\pcsx2`, lanzar con -elf). NUNCA cierres un PCSX2 o xemu que no
  hayas abierto tú. No copies nada a la USB ni hagas push: eso lo hago yo.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca de pregunta (las palabras PREGUNTA y AGY unidas por un guion, y dos
puntos) y espera en el prompt.

## Entrega
Informe corto en español en `buzon-xbox/226-INFORME-agy-ps2.md`: hash nuevo de cada cherry-pick, conflictos y cómo
los resolviste, si compila, qué probaste. Al acabar escribe en la terminal: `PS2 226 LISTO <hash del último commit>`.
