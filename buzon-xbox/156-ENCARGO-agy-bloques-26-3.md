# Encargo 156 para agy — bloques opcionales 26.3 de erluza en nuestra 1.5.2 (03-12-2026)

## Para qué
Punto 6 de `buzon-xbox\154-COLA-TRAER-DE-ERLUZA.md` (léelo entero, sobre todo "LO NUESTRO MANDA"). El usuario quiere
los bloques nuevos de erluza (sacados de la 26.3: cobre, netherita, deepslate, tuff, cerezo, vidrios teñidos...)
con su generación (mena de cobre, escombros ancestrales) como OPCIÓN POR MUNDO (se elige al crear el mundo, como en
erluza), casi igual que erluza pero combinado con lo nuestro, y en **Xbox clásica Y PS2 a la vez**.
Después de esto vendrá la 1.6.4, así que no inventes nada que choque con ir subiendo versiones reales.

## Tu árbol
Igual que en el encargo 155: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2` (rama `port152-ps2`),
solo `git add <tus ficheros>`, nunca -a, nunca push, nunca reset. Claude no toca este árbol mientras trabajas.
Revisión de Claude a tu entrega anterior: puntos 1-3 bien hechos. Gracias.

## Código de erluza
Repo `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\OptiCraftHeritageEdition`, ref `erluza/main`:
- `src/net/minecraft/src/NewFeatures.{h,cpp}`, `NewFeaturesData.h` (360 definiciones de bloque, 28 objetos,
  25 objetos de crafteo), `NewFeatureBlock/Cutout/Glass/TintedGlass/Stairs/StairDisplay*/Bed*/Sign*`.
- Generación: `ChunkProviderGenerate.cpp` (`generateCopperOre`), `ChunkProviderHell.cpp` (`scatterAncientDebris`).
- Bandera del mundo: `WorldInfo`, `WorldSettings`, `GuiCreateWorld`, `legacy/LegacyCreateWorldScreen` (NewFeatures en level.dat).
- Herramientas/armaduras de cobre y netherita: `EnumToolMaterial`, `EnumArmorMaterial`, `ItemPickaxe`.
- Render: `RenderBlocks`, `RenderItem`, `ItemRenderer`, `WorldRenderer`, `ps2/minecraft/WorldRendererPs2.cpp`,
  `ps2/render/Ps2GreedyMesh.cpp`, `EffectRenderer`, `EntityDiggingFX`, `TileEntitySignRenderer`, `RenderPlayer`.
- Assets: `resources/newfeatures/`, `tools/make_newfeatures_pak.py` (genera `newfeatures.pak`; necesita el jar
  26.3: si no lo tenemos, busca el pak ya generado o pregunta).

## EL PROBLEMA GORDO: números de bloque
- En consola (`Block.h`): `BLOCK_REGISTRY_SIZE = 256` en PS2/Wii/Xbox (4096 solo en PC). La 1.5.2 vanilla usa
  hasta el 158; ChocoCraft usa 210-212 (`mods/chococraft/ChocoCraftItems.h`, se pueden mover: el usuario lo permite).
  Libres: 159-255 = ~94. Erluza usa 360 ids desde el 170 (y objetos en 2030+) con almacenamiento de 16 bits.
- La 1.5.2 ya trae soporte para ids > 255: el nibble "Add" (`blockMSBArray`) de `ExtendedBlockStorage` en Anvil,
  que solo se reserva en las secciones que lo usan.

## FASE A — PLAN (sin tocar código) y PREGUNTA
Escribe `buzon-xbox\156-PLAN-agy.md` con:
1. Cómo encajar los 360 bloques: subir `BLOCK_REGISTRY_SIZE` en consola (¿a 512? ¿1024? ¿4096?) usando el nibble
   Add de 1.5.2, o empaquetar variantes con metadatos (16 vidrios = 1 id con meta, como la lana), o ambas.
   Coste de RAM en PS2 (32 MB) y Xbox (64 MB): tablas `Block::*[BLOCK_REGISTRY_SIZE]`, `Ps2BlockRenderInfo`,
   mesher/greedy mesh de PS2 (¿asumen byte?), guardado, red 1.12.2 (ProtocolTranslator340 traduce ids).
2. Ids nuevos de ChocoCraft si hay que moverlos, y compatibilidad con mundos ya guardados (ChocoCraft 210-212).
3. Lista de ficheros nuestros a tocar y qué se añade en el creativo, recetas, crafteo LCE y X-Ray (lo nuestro manda).
4. Riesgos.
Luego escribe en pantalla la línea de duda (PREGUNTA y AGY unidas por guion, dos puntos) diciendo que el plan está
listo, y ESPERA. Claude lo revisa y te dice cómo seguir.

## FASE B — implementar (solo cuando Claude lo diga)
Commits pequeños por partes (ids/almacenamiento, bloques, objetos/herramientas, generación, bandera del mundo,
creativo/recetas/crafteo LCE, assets). Cada uno compila PS2. La Xbox la compila Claude.

## Reglas técnicas
- `#if PLATFORM_PS2` / `#if PLATFORM_XBOX` (con valor), nunca `defined(...)`. Esto es contenido del juego: va para
  las DOS consolas.
- No cambiar la generación vanilla: con la opción apagada, la misma semilla tiene que dar EXACTAMENTE el mismo mundo
  que hoy. El cobre va con su propio RNG (como erluza) y solo con la opción encendida.
- Nada de /fp:fast. Rendimiento PS2: no bajar fps ni la distancia por defecto.
- IOP: todo por Ps2IopLock.
- Textos es/en. Comentarios "From erluza <hash>: ...".
- Compilar con BUILD.lock como en el 155.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Igual que en el 155: una línea que empiece por PREGUNTA y AGY unidas por un guion y dos puntos, y esperar.

## Fin
Fase A: la línea de duda de arriba. Fase B: informe `buzon-xbox\156-INFORME-agy.md` y en pantalla
la palabra BLOQUES, luego LISTO y el hash del último commit.

## REVISIÓN DE CLAUDE (fase A, 03-12)
Plan aprobado (156-PLAN-agy.md). Decisiones: BLOCK_REGISTRY_SIZE = 1024 en consola; bloques NewFeatures en 512..875,
objetos en 2300..2352; ChocoCraft se queda en 210..212; ItemSpear mínimo ya (2 lanzas); sin newfeatures.pak en el
equipo: degradación segura, el usuario lo pide a erluza; BlockFire con tablas de BLOCK_REGISTRY_SIZE; guarda en StatList.

## REVISIÓN DE CLAUDE (fase B, 03-12)
Revisado: generación con la opción apagada no toca nada (bien), integración mínima en creativo/recetas/crafteo LCE
(bien), Xbox compila. Corregido por Claude (commit siguiente a d3505a9a): Ps2GreedyMesh hacía getTextureFile()+strcmp
por bloque en cada reconstrucción de sección; ahora es un bool en Ps2BlockRenderInfo (externalAtlas). Para la próxima:
nada de llamadas virtuales ni strcmp dentro de bucles por bloque en el mesher de PS2.
