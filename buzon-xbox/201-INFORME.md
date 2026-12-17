# 201 — INFORME: 1.6.4 fase 2, bloques nuevos (subagente de Claude)

Rama `port164` (worktree `wt-164`), encima de af3c46d6. Commit: **953571a4**.

## Qué hay (ids de Java 1.6.4)
| id | bloque | clase | textura |
|---|---|---|---|
| 159 | arcilla teñida (16 colores, metadata) | `BlockStainedClay` | `/blocks164.png` celdas 0..15 (celda = metadata) |
| 170 | bala de paja (pilar 0/4/8) | `BlockHay` (render 31 como troncos) | celdas 18 (lado) / 19 (tapa) |
| 171 | alfombra (16 colores, 1/16) | `BlockCarpet` | celdas de lana de `terrain.png` (como Java) |
| 172 | arcilla endurecida | `Block164Cube` | celda 16 |
| 173 | bloque de carbón | `Block164Cube` | celda 17 |

Ficheros (todo con comentarios del porqué):
- `src/net/minecraft/src/Block164Cube.h/.cpp` — las 4 clases. Alfombra: caja de colisión de alto 0 y se cae si
  debajo hay aire (`canBlockStay`, `onNeighborBlockChange`), cara de arriba siempre, material nuevo.
  Paja: eje por cara pulsada (igual que `BlockRotatedPillar`), suelta metadata&3. Sin "menos daño de caída" (no existe en 1.6.4).
- `src/net/minecraft/src/Blocks164.h/.cpp` — atlas propio: nombre de fichero, celdas (`kCellNames`), id de textura,
  y nombres en/es de `tile.hayBlock`, `tile.blockCoal`, `tile.clayHardened`, `tile.woolCarpet.<color>`,
  `tile.clayHardenedStained.<color>` (los .lang de la 1.5.2 no los traen).
- `Block.h:407` + `Block.cpp:1229-1244` — registro con dureza/resistencia/sonido/nombre de Java 1.6.4, antes del
  bucle de ItemBlock (ahí corre `BlockFire::initializeBlock`); `ItemCloth` para 159 y 171 (nombre por color).
- `Material.h/.cpp` — `Material::carpet` = MaterialLogic(clothColor)->setBurning() (Java `materialCarpet`).
- `BlockFire.cpp:46` — quemado: carbón 5/5, paja 60/20 (la alfombra nada, como 1.6.4).
- `TileEntityFurnace.cpp:253` — bloque de carbón = 16000 ticks.
- `FurnaceRecipes.cpp:33` — bloque de arcilla -> arcilla endurecida (0.35 xp).
- `RecipesIngots.h/.cpp` — 9 carbón (no vegetal) <-> bloque de carbón, 9 trigo <-> paja.
- `RecipesDyes.cpp:24-27` — 8 endurecida + tinte -> 8 teñida; `:59-62` — 2 lanas -> 3 alfombras del color.
- `CreativeTabs.cpp:432-437` — 159/170/172/173 en Bloques, 171 en Decoración (solo añadir, sin rediseño).
  El menú de crafteo de consola ya tenía 170/171/173 en `LegacyCraftingGroups.h`; 159/172 caen en Decoración
  con columna propia (lo mismo que la LCE TU19, grupo 'D').
- `StringTranslate.cpp:606,738` — usa los nombres de `Blocks164` si la clave no está en el .lang.
- Generación del mundo: **no se toca nada**.

## Texturas: de dónde y cómo llegan
- El `terrain.png` de la 1.5.2 está lleno (256 celdas, 3 libres) y solo la arcilla teñida necesita 16, así que van
  en un atlas aparte **`/blocks164.png`** (256x256, celdas de 16, mismas reglas de UV), como hace NewFeatures:
  - Mundo: `RenderBlocks::resolveFaceTexture` (`RenderBlocks.cpp:4173`) los manda a su grupo de textura del chunk
    (`getSubTessellator`). El id de textura se pide en `Minecraft::setWorld` (`Minecraft.cpp:3163`), en el hilo
    principal, porque los chunks se mallan en hilos de trabajo.
  - Inventario/mano/suelo: ya va solo por `getTextureFile()` (RenderItem/ItemRenderer -> `NewFeatures::textureForBlock`).
  - Partículas al romper: capa nueva 8 en `EffectRenderer` (`kFxLayerCount` 8 -> 9) y `EntityDiggingFX::getFXLayer`.
- PNG sacadas de `mcp-diff/src164/assets/minecraft/textures/blocks/` (hardened_clay_stained_*, hardened_clay,
  coal_block, hay_block_side/top) con el script nuevo `scripts/port164/build_blocks164_atlas.py`.
- Data dir propio de la 1.6.4: **`wt-164/build/port164-data`** = copia de `wt-152-codex/.../port152-data` +
  `assets/blocks164.png`. Los dos presets de wt-164 apuntan ahí (CMakeCache reconfigurado) y `bx164.ps1` también.
  El de la 1.5.2 no se ha tocado. Comprobado: `bin/xbox*/iso/data/assets/blocks164.png` está en el ISO.
- Consola / lanzador: **no regeneré el assets.pak** (154 MB, y rehacerlo desde port164-data podía perder cosas que
  el pak actual tenga). No hace falta: en Xbox `PlatformResources::resolveExisting` busca primero en el pak y, si
  no está, en `data/assets` suelto. Dejé `blocks164.png` suelto en
  `ClassicXboxLoader/.../OptiCraft/1.6.4/data/assets/blocks164.png`. **Para la consola hay que subir ese fichero a
  `F:/Games/OptiCraft/1.6.4/data/assets/blocks164.png`** (no subí nada). Si se rehace el pak de la 1.6.4 más
  adelante, que incluya `blocks164.png`.
- Sin el fichero el juego no se cae: esos bloques salen con la textura de "falta" (tablero).

## Packs de texturas descargados (texdl)
- `TexDlConvert.cpp:961-1004` (`buildBlocks164Atlas`) + paso nuevo tras los atlas: si el pack trae alguna de
  `textures/blocks/{hay_block_side,hay_block_top,hardened_clay,hardened_clay_stained_*,coal_block}.png`
  (nombres 1.6), se monta un `blocks164.png` del pack (a la resolución del pack, máx. 32) en las celdas de
  `Blocks164::kCellNames`, con las del juego para lo que falte, y va dentro del .pak del pack.
- `GuiTexturePackDownload.cpp:1184` lee el `/blocks164.png` del juego; solo la build 1.6.4 lo tiene, así que en
  1.2.5/1.5.2 no cambia nada. Alfombras: usan la lana, igual que el resto del pack.
- Ojo (ya pasaba antes, no es de esta fase): la tabla `TexDlTables.h` busca nombres de la 1.5 (`wood.png`,
  `cloth_0.png`...), así que de un pack 1.6 la mayoría de bloques viejos no se cogen. Habrá que añadir la tabla de
  nombres 1.6 -> 1.5 (fase 10). El conversor del PC (`texturas/convertir_pack.py`) no lo he tocado.

## Compilación
Con candado (`BUILD.lock` "subagente 201 build", ya borrado). Antes reconfiguré las dos cachés con
`-DXBOX_DATA_DIR=.../wt-164/build/port164-data` y cambié esa ruta en `bx164.ps1`.
- `xbox-release-exp`: **exit 0**
- `xbox-release`: **exit 0**
Sin errores ni warnings nuevos (solo los LNK4229 de siempre).

## Pendiente
- **NewFeatures duplicados**: `hay_block` (781), `coal_block` (803), `terracotta` (714) y `*_terracotta`
  (715..730) siguen en sus ids (mundos guardados). Falta mapearlos a 170/173/172/159 (p. ej. convertir al
  cargar o dejar de enseñarlos en el creativo de mundos NewFeatures). En un mundo NewFeatures salen los dos en el
  creativo, y recetas como 9 carbón / 9 trigo / arcilla al horno tienen dos resultados posibles (gana la primera
  receta registrada, la vanilla).
- **Red (fase 9)**: `ProtocolTranslator340.cpp:1006-1029` y `protocol/PreFlatteningMappings.cpp:807-837,949-963`
  siguen convirtiendo 159/170-173 de servidores modernos a lana / nieve / NewFeatures. Con servidores 1.6.4
  nativos ya llegan con su id; los traductores habrá que apuntarlos a estos ids.
- PS2: no compilado ni probado. Su render (`ps2/render/Ps2BlockRenderInfo.cpp`) tiene su propio camino por
  fichero de textura; habrá que mirarlo cuando toque la PS2 1.6.4.
- No probado en xemu ni consola (no tocaba). Probar: colocar/romper los 5 bloques, alfombra sin soporte, paja
  tumbada en los 3 ejes, horno con bloque de carbón, nombres en es/en, partículas, y un pack 1.6 descargado.
