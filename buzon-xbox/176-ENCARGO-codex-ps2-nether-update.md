# 176 — Codex: pasar a PS2 la Nether Update y lo hecho en Xbox del 06 al 09-12-2026

## Para qué
El usuario quiere que la PS2 quede igual que la Xbox clásica. En la rama Xbox (`xbox-igualada-0612`) hay unos 45 commits
nuevos desde que se separó de la de PS2 (merge-base f752cefb). Tu trabajo es pasar a PS2 los que valen para PS2.

## Tu árbol y lo que NO es tuyo
- Árbol: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2`, rama `port152-erluza-0612`. Trabaja SOLO ahí.
- No toques `xbox-spike/netlog.txt` (está modificado; nunca lo commitees).
- No toques los árboles `wt-xbox-igualada` (Claude) ni `wt-agy-escudo` (agy).
- Commits: `git add <fichero>` uno a uno, nunca `-a`. Nada de push, reset ni rebase.
  Mensaje en inglés con la línea `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` al final.
- Comentarios en el código: el PORQUÉ (origen 4J/LCE, guardas por plataforma, bugs). En este repo sí se comentan.

## Lista (orígenes en la rama xbox-igualada-0612)
Comprueba primero con `git cherry -v port152-erluza-0612 xbox-igualada-0612` cuáles ya están (mismo patch-id).
Los mobs de 1.16.5 YA están en PS2 con otro hash: 785e0799=7b745732, 9d38921e=f003e66e, 0035ca5a=3abad81d,
321d1086=acda86b3.

### PASAR (cherry-pick y arreglar conflictos, o rehacer a mano si no casa)
- UI y crafteo:
  - 15e0ab7a, 508a6fae, 489246d6, eccd52fd, c013852a, 3e7fcd6c, 3f9e043d;
  - 20f1a0d8 (logo y fondo en Vídeo). PS2 ya tiene su logo: conserva el de PS2.
- Recetas y bloques:
  - 183f593b: recetas 26.3 generadas;
  - b815d983: columnas LCE para NF y enredaderas trepables;
  - 9e76c2d7: enredaderas del Nether.
- Nether:
  - 1be9ee1f: fuego de almas (necesita `soul_fire_anim.png` en el newfeatures.pak de PS2);
  - 3c8ff3a9: madera del Nether ignífuga y relight;
  - de 191005f0, SOLO la parte de la lava (blockExists), no la rejilla de luz;
  - 98be246e: tope de mobs IMob;
  - 26501fb8: sensor repelente;
  - b33a31f4: la lava no carga el chunk vecino.
- Mano secundaria y escudo:
  - a9099e0a: mano secundaria. En PS2 el botón por defecto de "Cambiar de mano" va en GameSettingsBackend_PS2;
    elige uno libre del mando de PS2 y dilo en el informe.
  - 773ffa87: escudo y dibujo de la secundaria.
  - 1cb86fa1: crafteo con lo que se puede hacer primero. Va en XboxCraftingScreen; si PS2 usa otra pantalla de
    crafteo de consola, haz lo mismo en la que use.
- De b8de2608, solo los sonidos del escudo: los eventos `item.shield.block` y `item.shield.break` en
  `SoundEvents1165Data.h` y `tools/nether1165/sounds_1165.py`.
  - El audio de PS2 SOLO acepta .adp/.wav/.pcm; los .ogg se descartan sin avisar.
  - Convierte los OGG de `item/shield/` con adpenc.exe, como los demás de sound1165 para PS2.
  - Ponlos en `bin/ps2/usb/MCBETA/data/resources/...` siguiendo la ruta de los otros sonidos 1165.
- 4b873c3f: el reintento del logo en LegacyUiAssets sí vale para PS2. La parte de LoadingScreenRenderer está bajo
  XBOX_PLATFORM: déjala así.

### NO PASAR (son solo de Xbox)
- Logs de Xbox: f5a7feb8, c0be29c5, d19da1ff, c561dcd8.
- Sonido de Xbox: d4929c74, b4a18c6e, 7f4e8537, bc02ae16, 9f1b23f1, 6ca3d7fe, aa74addf.
- Luz Xbox: 5ce1bf69 y la rejilla de 191005f0. PS2 es CONSOLE_LOW, con luz diferida.
- Logo Xbox: 12359d9d, c56b5f17, 1cb54b09 (PS2 ya oculta el logo en el mundo).
- Red de Xbox: la parte XboxNetwork/ThreadConnectToServer de b8de2608.

## Trampas de PS2
- Guardas: `#if PLATFORM_PS2` / `defined(PS2_PLATFORM)`. Las macros PLATFORM_X tienen valor 0/1: usa `#if`, no `#ifdef`.
- IOP: un hilo a la vez con el IOP (Ps2IopLock). No añadas lecturas de disco ni de USB fuera de ese candado.
- Memoria: 32 MB. No metas cachés nuevas grandes.
- Descargas siempre a la USB, nunca a la memory card.
- assets.pak: el pak de texturas va junto al ELF. Si añades texturas (escudo, fuego de almas), regenera el pak y el
  newfeatures.pak de PS2 como se hace ya en ese árbol (mira `tools/make_newfeatures_pak.py` y el buzón 139).

## Compilar y probar
- Candado: antes de compilar o de abrir PCSX2, crea `buzon-xbox\BUILD.lock` con tu nombre y bórralo al acabar.
  Si existe, espera.
- PowerShell, en wt-152-ps2 (la unión `psdevwindows` ya existe):
  ```
  & "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build --preset ps2-release
  ```
  Salida: `bin/ps2/usb/MCBETA/OptiCraft.elf`.
- Prueba en PCSX2 (`C:\RetroXeo\emulators\pcsx2`, con `-elf`), nunca en la consola real.
  NO cierres un PCSX2 que tenga abierto el usuario.
- Comprueba:
  - un mundo nuevo con NewFeatures, entrar al Nether;
  - la mano secundaria (cambiar, usar);
  - el escudo (bloquear y que suene);
  - el crafteo con lo que se puede hacer primero.
  Mira que no haya cuelgues ni memoria agotada.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca (PREGUNTA y CODEX unidas por un guion, y dos puntos) y espera.

## Al acabar
- Informe en `buzon-xbox\176-INFORME-codex.md`:
  - qué pasaste y con qué hash;
  - qué dejaste y por qué;
  - qué probaste en PCSX2 y cómo se vio;
  - el botón elegido para cambiar de mano.
- En tu terminal escribe: PS2 NETHER LISTO <hash del último commit>

## AÑADIDO 09-12 (Claude)
- e468643c (xbox-igualada, de agy 5b378455): inventario de supervivencia LCE sin fabricar + hueco de mano secundaria en Java y creativo. Pásalo también a PS2 al final, después de a9099e0a. En GuiContainerCreative hay un bloque `#if PLATFORM_PS2`: respétalo.
