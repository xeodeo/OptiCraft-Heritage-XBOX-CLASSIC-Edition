# 164 — Encargo: backport del Nether de erluza (06-12)

Pedido del usuario 06-12: «mira los últimos commits de erluza e implementa lo necesario en una rama nueva; luego
reviso los importantes para poder subir». Claude ya trajo el Modo Rendimiento PS2 (9a928986). Esto es lo grande
que queda: el Nether 1.16 de erluza (commit `8087fd86`, «Nether biomes, blocks, features and structures backport»).

## Dónde
- Árbol: `wt-152-ps2`, rama **`port152-erluza-0612`** (ya creada y en uso; NO cambies de rama). Eres el único
  agente en este árbol mientras dure el encargo.
- Código de erluza: `git -C OptiCraftHeritageEdition show erluza/main:<ruta>` y el diff
  `git -C OptiCraftHeritageEdition diff 7b484725..erluza/main -- <ruta>`. Base 1.2.5, sin historia común con la
  nuestra (1.5.2): se trae a mano, adaptando a nuestras clases.

## Qué
Solo lo que va detrás de **NewFeatures por mundo** (`NewFeatures::enabledForWorld(world)`, «Bloques 26.3»).
Con NewFeatures apagado el Nether tiene que quedar EXACTAMENTE como ahora (mismas semillas, mismo terreno).
1. Biomas del Nether: `BiomeGenNether.{h,cpp}`, `WorldChunkManagerNether.{h,cpp}`, `BiomeGenBase` (ids 23-27).
2. Bloques nuevos del Nether en `Block.{h,cpp}` y `NewFeature*` (Plant, Slab, SlabItem, Fence, Button,
   PressurePlate, TrapDoor) + `NewFeatures.cpp` / `NewFeaturesData.h`. Mira primero qué tenemos ya de 26.3
   (vino con 997144c6) y no dupliques.
3. Generación: `ChunkProviderHell` (`applyNetherSurface`, `modernNether`), `NetherFeatures.{h,cpp}`
   (hongos gigantes, plantas, enredaderas, basalto, deltas, menas, fósiles, portal en ruinas, bastión),
   `ComponentNetherBridgeCorridor`.
4. Texturas de portal del Nether/End (`NetherPortalTexture`, `EndPortalTexture*`, `RenderEndPortal`,
   `BlockPortal`, `ItemNetherPortal`) SOLO si van detrás de NewFeatures o no cambian lo vanilla. Si cambian el
   portal vanilla, déjalo fuera y explícalo.
5. Texturas: `tools/make_newfeatures_pak.py` + `newfeatures_blocks.txt`. Regenera `newfeatures.pak` con nuestra
   herramienta y di en el informe dónde queda y cómo se copia a la USB (PS2) y al ISO (Xbox).

## Qué NO
- Nada del creativo 26.3 (`GuiContainerCreative26`, `ContainerCreative`, `Creative26TextureData`): regla del
  usuario, el creativo no se toca. Los bloques nuevos que en erluza solo salen en ese creativo, que salgan en
  nuestro creativo como los demás de 26.3.
- Nada de protocolos (ModernJavaAdapter, Bedrock, RakNet…), PC (CUDA/OpenCL), Dreamcast, Wii, 3DS.
- Nada de skins con género / física (`skin/BreastPhysics*`, `FemaleHurt*`, `GuiSkinGenderOptions`).
- `NoiseGeneratorOctaves` solo si el Nether lo necesita (erluza lo tocó para OpenCL del PC).

## LO NUESTRO MANDA
Comentarios WHY «from erluza 8087fd86» en lo traído. Sin logs nuevos ruidosos. Guardas `#if PLATFORM_X` con valor.
Memoria PS2 (32 MB): las estructuras grandes (bastión) acotadas; si algo no cabe, déjalo fuera y dilo.
Nunca /fp:fast. No cambiar el terreno del Overworld ni el Nether sin NewFeatures.

## Trampas
- Candado `buzon-xbox/BUILD.lock` (créalo antes de compilar, bórralo al acabar; si existe, espera).
- Compilar: `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe --build --preset ps2-release` dentro de `wt-152-ps2` (desde PowerShell).
- Debe compilar también Xbox (`xbox-release`) si tocas código común; si no puedes, dilo.
- `git add <fichero>` uno a uno, nunca `-a`; no tocar `xbox-spike/netlog.txt`. No push, no reset, no rebase.
- Usa la herramienta Edit para C++ (los heredocs de Python rompieron cadenas y CRLF antes). Muchos ficheros son CRLF.

## Aceptación
- `ps2-release` compila sin errores; commit(s) en `port152-erluza-0612`.
- Informe en `buzon-xbox/164-INFORME.md`: ficheros, qué se adaptó, qué quedó fuera y por qué, cómo probarlo
  (crear mundo con Bloques 26.3 y entrar al Nether), y riesgos de memoria.
