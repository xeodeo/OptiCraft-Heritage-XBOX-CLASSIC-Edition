# Bloques 26.3 (NewFeatures) — cómo se hace `newfeatures.pak`

Los bloques nuevos de erluza (cobre, netherita, deepslate, tuff, cerezo, vidrios teñidos, camas y carteles de
colores, herramientas y armaduras de cobre/netherita) están compilados en el juego (ids 512..875, objetos
2300..2352, tabla `src/net/minecraft/src/NewFeaturesData.h`). Los 41 del Nether de erluza 8087fd86 (nylium,
hongos, raíces, enredaderas, magma, obsidiana llorona, cosas de alma, losas, cercas, trampillas, botones y placas
carmesí/distorsionadas) van detrás, en 876..916. Sus **texturas** van aparte, en `newfeatures.pak`.
Sin ese pak los bloques existen pero salen con texturas mezcladas (las del atlas normal).

Es opcional por mundo: interruptor "Bloques 26.3" al crear el mundo (`NewFeatures` en level.dat, por defecto OFF;
con OFF la misma semilla da el mismo mundo de siempre).

## Generar el pak
1. Bajar el jar cliente oficial 26.3 (público en Mojang):
   `https://piston-meta.mojang.com/mc/game/version_manifest_v2.json` → versión `26.3` → `downloads.client.url`.
2. Desde la raíz del repo (necesita Python 3 con Pillow):
   ```
   MC_JAR=/ruta/minecraft-26.3-client.jar python tools/make_newfeatures_pak.py
   ```
   Escribe `newfeatures.pak` (~188 KB con el Nether), `newfeatures_blocks.txt`, `newfeatures_items.txt` y
   regenera `NewFeaturesData.h`. **`git diff` de NewFeaturesData.h tiene que salir vacío**: si cambia, el orden de
   bloques ya no casa con los ids del juego (no commitear el cambio sin revisar `NewFeatures.cpp`). Solo se puede
   **añadir al final** (así entraron los 41 del Nether); `NewFeatures::BLOCK_COUNT` tiene un `static_assert`.
3. Entradas del script:
   - `resources/newfeatures/textures/` — texturas sacadas del 26.3 por erluza (en el repo).
   - `resources/newfeatures/bed_base/bed_0..5.png` — cama roja de la 1.5.2 (`bed_feet_top, bed_head_top,
     bed_feet_end, bed_feet_side, bed_head_side, bed_head_end`), que el script tiñe en 16 colores.
   - `resources/newfeatures/bed_item_base.png` (= `textures/items/bed.png` 1.5.2) y `sign_base.png`
     (= `item/sign.png` 1.5.2). Erluza no los subió a su repo; estos son los de la 1.5.2.
   - El resto (iconos de objetos, armaduras, carteles) sale del jar 26.3.
   El empaquetado lo hace `scripts/make_pak.py` (el mismo formato que `assets.pak`).

## Dónde va
- PS2: junto al ELF, `<USB>/APPS/OptiCraft152/newfeatures.pak` (se busca en `Ps2Assets::installDir()`).
- Xbox: junto al XBE (`D:\newfeatures.pak`), también vale `D:\data\` o `T:\`.
Se carga solo al entrar en un mundo con la opción encendida (`Minecraft.cpp`, `NewFeatures.cpp` ~228).

Origen: erluza `tools/make_newfeatures_pak.py` (997144c6), adaptado (directorio temporal portable, cabecera con
el comentario de los ids remapeados, imágenes base de la 1.5.2).
