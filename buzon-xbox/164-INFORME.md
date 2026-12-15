# 164 — Informe: Nether 26.3 de erluza (8087fd86) en port152-erluza-0612

Árbol `wt-152-ps2`, rama `port152-erluza-0612`. Dos commits, sin push:

- `4833b4aa` NewFeatures: 26.3 Nether blocks from erluza 8087fd86
- `4d6b5db7` Nether: 26.3 biomes and generation behind NewFeatures (from erluza 8087fd86)

Compila: **ps2-release OK** (sin avisos nuevos) y **xbox-release OK** (XBE + ISO). Candado BUILD.lock puesto y quitado.

## Qué hay
Todo va detrás de NewFeatures por mundo ("Bloques 26.3"). Con la opción apagada: un solo bioma Hell, mismos
recuentos de lava/glowstone, `hellRNG` sin tocar, fortalezas sin cofre → mismo Nether con la misma semilla.

1. **Bloques (41 nuevos, ids 876..916)**, añadidos al final de la tabla: nada hasta 875 cambia de id, los mundos
   NewFeatures que ya existan siguen valiendo. Nylium carmesí/distorsionado, hongos, raíces, brotes, enredaderas
   lloronas/retorcidas, bloque de magma, obsidiana llorona, fuego/antorcha/linterna de alma, ancla de reaparición,
   9 pares de losas (ladrillo del Nether, rojo, piedra negra x3, cuarzo, cuarzo liso, carmesí, distorsionada),
   cerca, trampilla, botón y placa carmesí/distorsionada. Salen en nuestro creativo (Decoración / Bloques /
   Redstone, como sus equivalentes 1.5.2), solo en mundos con la opción.
2. **Biomas** 23..27 (Nether Wastes, Soul Sand Valley, Crimson Forest, Warped Forest, Basalt Deltas) con
   `WorldChunkManagerNether` (celdas Voronoi de 192 bloques, ~20 % cada uno). Mismos mobs que el Hell actual.
3. **Generación**: suelos por bioma, menas (cuarzo, oro del Nether, magma), hongos gigantes, plantas,
   enredaderas, columnas de basalto, deltas, fósiles, bastión pequeño, portal en ruinas, cofre en pasillos de
   fortaleza. Niebla por bioma y alguna partícula ambiente.
4. **Texturas**: `tools/make_newfeatures_pak.py` con lo de erluza; `NewFeaturesData.h` regenerado (las 360 filas
   viejas idénticas, las 41 nuevas iguales a las de erluza). 23 texturas nuevas del jar 26.3 en
   `resources/newfeatures/textures/`.

## Ficheros
Nuevos: `NewFeaturePlant`, `NewFeatureSlab`, `NewFeatureSlabItem`, `NewFeatureFence`, `NewFeatureTrapDoor`,
`NewFeatureButton`, `NewFeaturePressurePlate`, `BiomeGenNether`, `WorldChunkManagerNether`, `NetherFeatures`
(.h/.cpp, en `src/net/minecraft/src/`).
Tocados: `NewFeatures.{h,cpp}`, `NewFeaturesData.h`, `Block.{h,cpp}` (28 punteros), `BiomeGenBase.{h,cpp}`,
`WorldProviderHell.cpp`, `ChunkProviderHell.{h,cpp}`, `ComponentNetherBridgeCorridor.cpp`,
`EntityRenderer.{h,cpp}`, `RenderBlocks.cpp` (solo `renderCrossedSquares`), `tools/make_newfeatures_pak.py`,
`docs/NEWFEATURES.md`.

## Qué se adaptó (y por qué)
- **Suelos que nunca salían en erluza**: su `applyNetherSurface` bajaba desde y=127 y paraba en la primera
  bedrock; el techo del Nether es bedrock en y=127 en todas las columnas, así que no pintaba nada. Aquí se pinta
  cada suelo (bloque de terreno con aire encima), en todos los pisos, leyendo el buffer de bytes y escribiendo por
  el chunk; solo sobre netherrack/arena de almas/grava (no toca escombros antiguos, lava, bedrock).
- **Luz**: erluza pasa niveles (magma 3, obsidiana llorona 10, fuego de alma 10) a `setLightValue`, que
  multiplica por 15 → 150. Se convierte a fracción. Los hongos quedan a nivel 1 (no 15).
- **Ventana de populate 1.5.2**: los orígenes de las estructuras son `k+8+nextInt(16)` como todo decorador
  vanilla, en vez de "dentro del chunk con margen". Así ninguna escritura ni aviso a vecinos cae en un chunk sin
  cargar (no se genera nada desde dentro de populate). x/y/z se sacan en orden fijo (en C++ el orden de los
  argumentos no está definido; erluza los sacaba dentro de la llamada).
- **Cuarzo**: se usa la mena vanilla 1.5.2 (153), no el duplicado NewFeatures de erluza (que se suelta a sí mismo).
- **Losa**: hereda de nuestra `BlockHalfSlab` (colisión, caras, opacidad, brillo de vecino); el objeto fusiona
  mitades como nuestro `ItemSlab` y lo demás va por `ItemBlock::onItemUse` (respeta la puerta por mundo).
- **Plantas**: la enredadera retorcida acepta otra enredadera debajo como apoyo (en erluza la punta se rompía con
  el primer aviso y caía en cascada); antorcha/linterna/fuego de alma aceptan cualquier suelo sólido; el fuego de
  alma no suelta objeto. El icono en el inventario es el propio tile del bloque en `/newfeatures2.png` (nuestro
  RenderItem ya ata el atlas del bloque), así que el icono del atlas de objetos que añade erluza no se usa.
- **Bioma**: caché de las 9 celdas por muestra 16x16 (la R5900 no tiene multiplicación de 64 bits; eran ~2300
  multiplicaciones por software por chunk). Mismo resultado que el de erluza.
- Cofre de fortaleza: la comprobación NewFeatures va antes del `nextInt(3)`, así los mundos sin la opción no
  gastan RNG de la estructura.

## Qué quedó fuera
- **Texturas de portal (punto 4)**: `RenderEndPortal`/`EndPortalTexture*` sustituyen el render del portal del
  End en **todos** los mundos (sin puerta), y `BlockPortal`/`ItemNetherPortal` añaden un objeto de portal del
  Nether al creativo y cambian `onNeighborBlockChange`/`shouldSideBeRendered` del portal vanilla. Cambian lo
  vanilla → fuera, como pide el encargo. También fuera el cambio de nombres de portal en `StringTranslate`.
- Sonidos ambiente por bioma (EntityRenderer de erluza): usan nombres de sonido 1.2.5 que el banco `.adp` de PS2
  no trae.
- Creativo 26.3, protocolos, PC/CUDA/OpenCL, Dreamcast/Wii/3DS, skins con género: no se tocan (regla).
- `NoiseGeneratorOctaves`: el Nether no lo necesita.
- Recetas: erluza no trae recetas para losas/cercas/trampillas/botones/placas; hoy solo salen en creativo (o
  generadas). Pendiente si se quieren en supervivencia.
- Respawn anchor y bloque de magma son bloques normales (sin reaparecer ni hacer daño), igual que en erluza.

## Texturas: dónde está el pak
`wt-152-ps2/newfeatures.pak` (192 704 bytes, regenerado) y copia en `buzon-xbox/newfeatures.pak`.
Regenerar: `MC_JAR="…/mc-26.3/minecraft-26.3-client.jar" python tools/make_newfeatures_pak.py` (ver
`docs/NEWFEATURES.md`). `git diff` de `NewFeaturesData.h` sale vacío.
- PS2: junto al ELF en la USB (`<USB>/APPS/OptiCraft152/newfeatures.pak`, `Ps2Assets::installDir()`).
- Xbox: junto al XBE (`D:\newfeatures.pak`; también vale `D:\data\` o `T:\`). El ISO no lo mete solo: copiarlo
  a la carpeta del juego (`F:\Games\OptiCraft\1.5.2\` por FTP) o añadirlo al ISO a mano.
Sin pak los bloques nuevos salen con texturas del atlas normal (no se cuelga).

## Cómo probarlo
1. Copiar ELF/XBE nuevos + `newfeatures.pak` nuevo (el viejo no tiene las texturas del Nether).
2. Crear mundo nuevo con **Más opciones → Bloques 26.3 = SÍ**. Entrar al Nether (portal o creativo).
3. Mirar: suelo de nylium rojo/azul con hongos, raíces y enredaderas; valle de almas (arena/tierra de almas,
   fuego azul, fósiles de hueso); deltas de basalto (basalto, piedra negra, magma). Niebla cambia al cruzar.
   Los biomas son grandes (celdas de ~192 bloques): puede hacer falta andar 100-200 bloques.
4. Creativo en ese mundo: losas, cercas, trampillas, botones, placas y plantas nuevas en sus pestañas; colocar
   losa sobre losa (se hace doble), trampilla/botón/placa funcionan.
5. Control: un mundo **sin** la opción, misma semilla que antes de este cambio → Nether idéntico (sin biomas
   nuevos, sin cofres en pasillos de fortaleza).

## Riesgos de memoria / rendimiento (PS2 32 MB)
- 41 objetos `Block` + ItemBlocks más (pocos KB) y 5 biomas más, cada uno con su `BiomeDecorator` y 4
  generadores de árboles del constructor base (unos KB). Se crean siempre, también con la opción apagada.
- `newfeatures.pak` crece ~13 KB; el atlas 2 ya existía (256x256), no hay textura nueva en VRAM.
- Estructuras acotadas: bastión 9x9x6 (1/900 chunks), portal 5x6 (1/1200), hongo ≤5x5x9. Todo con
  `setBlockWithNotify` dentro de populate: más trabajo de luz en chunks de bosque carmesí/distorsionado; sin
  medir en consola real (riesgo de algún tirón al generar Nether nuevo, no de memoria).
- Pintar suelos: un recorrido de 256x125 bytes por chunk en biomas no-Wastes (barato).
- Sin probar en consola real ni en emulador: solo compilado (ps2-release y xbox-release).
