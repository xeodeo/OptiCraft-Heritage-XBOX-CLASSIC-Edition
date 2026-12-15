# 166 — Encargo agy: Nether 1.16.5 ORIGINAL (de Mojang, no inventado) detrás de «Bloques 26.3»

## Por qué
El usuario (06-12) quiere el Nether de 1.16, pero el ORIGINAL. El de erluza (8087fd86) se trajo y se QUITÓ
(revert d6aed1de + c70ea891) porque es inventado: biomas en celdas fijas de 192 bloques al 20 %, terreno 1.5.2
pintado por encima, bastión = sala pequeña, lava/glowstone 4/6. NO copies nada de su generación.
La referencia ÚNICA es el código de Mojang 1.16.5, ya descompilado con los nombres oficiales de Mojang:
- `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\mcp-diff\src1165\net\minecraft\world\level\...`
  (biome/, levelgen/, levelgen/feature/, levelgen/surfacebuilders/, levelgen/structure/, block/)
- `...\mcp-diff\src1165b\net\minecraft\data\worldgen\` (Features.java, SurfaceBuilders.java, Bastion*Pools.java,
  biome/VanillaBiomes.java = qué features lleva cada bioma y en qué orden)
- Recursos originales: `...\mcp-diff\src1165\assets\minecraft\textures\block\` y
  `...\mcp-diff\src1165\data\minecraft\structures\bastion\` (167 .nbt).
- Jar con nombres: `mcp-diff\mc1165-named.jar`; jar original y mapas: `mcp-diff\v1165\`.

## Dónde
- Árbol `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2`, rama **port152-erluza-0612** (NO cambies
  de rama). Eres el único agente en este árbol.
- Los 41 bloques del Nether SÍ se pueden reaprovechar: están en el commit 4833b4aa (revertido en c70ea891).
  `git revert c70ea891` los devuelve; luego compara cada bloque (textura, dureza, luz, sonido, comportamiento)
  con 1.16.5 (`src1165/.../block/` y las texturas de `assets`) y corrige lo que no sea igual.
  Su generación (4d6b5db7, revertido en d6aed1de) NO se trae.

## Qué (por fases, un commit por fase)
Todo SOLO con `NewFeatures::enabledForWorld(world)` («Bloques 26.3»). Con él apagado el Nether tiene que ser
BYTE A BYTE el de ahora (misma semilla = mismo terreno, mismas llamadas a hellRNG en el mismo orden).
1. **Biomas y terreno**: `MultiNoiseBiomeSource` preset NETHER (5 biomas con sus parámetros exactos, octavas y
   semillas de ruido como Mojang; mira si usa Y) y la forma del terreno de `NoiseBasedChunkGenerator` con los
   `NoiseGeneratorSettings` del Nether (altura 128, techo/suelo de bedrock, mar de lava a 32). Ids de bioma
   23-27 como ya tenía la rama. El array de biomas del chunk es 2D: decide la capa Y que se guarda y explícalo.
2. **Superficie**: `NetherSurfaceBuilder`, `SoulSandValleySurfaceBuilder`, `BasaltDeltasSurfaceBuilder`,
   `NetherForestSurfaceBuilder` tal cual.
3. **Features por bioma** en el orden y con las cantidades de `VanillaBiomes`/`BiomeDefaultFeatures`/`Features`:
   HugeFungus, NetherForestVegetation, WeepingVines, TwistingVines, BasaltColumns, Delta, BasaltPillar,
   ReplaceBlobs, NetherrackReplaceBlobs, menas (cuarzo, oro del nether, escombros antiguos), magma, glowstone,
   fuego, manantiales de lava, fósiles del valle de almas (NBT `fossil/` si están en el jar).
4. **Estructuras**: fortaleza ya existe (solo añadir lo que 1.16.5 cambie y no rompa el vanilla 1.5.2).
   Portal en ruinas (NBT) y **Bastión con sus .nbt y el jigsaw de Mojang**. Si en la PS2 (32 MB) no cabe,
   carga las plantillas bajo demanda desde el pak y libéralas; si aun así no cabe, PARA y pregunta antes de
   simplificar nada (el usuario NO quiere versiones inventadas).

## Aceptación (en números)
- Herramienta de comparación: un programa Java que use el jar 1.16.5 real (`v1165\client.jar` + librerías de
  `v1165\1.16.5.json`) y vuelque, para 3 semillas, el bioma y la altura de cada columna del Nether en 512x512
  bloques; y el mismo volcado desde nuestro C++. Objetivo: 0 diferencias en biomas y terreno. Los features:
  mismo bioma = mismos tipos y cantidades; si la posición exacta difiere, explica por qué.
- Sin NewFeatures: volcado del Nether igual al de antes de tus cambios (0 diferencias).
- `ps2-release` y `xbox-release` compilan. Nunca /fp:fast. Que Xbox y PS2 den el MISMO volcado (doble = double
  como en Java; ojo PS2 sin FPU doble, mide ms por chunk en PCSX2 y dilo).
- Informe `buzon-xbox/166-INFORME.md`: fases, commits, volcados, ms/chunk en PS2, memoria, qué falta.

## LO NUESTRO MANDA / trampas
- Comentarios WHY «from Mojang 1.16.5 <Clase>» en lo portado. Sin logs ruidosos. Guardas `#if PLATFORM_X` con valor.
- El creativo NO se toca (los bloques salen en nuestro creativo como los demás de 26.3).
- Candado `buzon-xbox/BUILD.lock` (créalo antes de compilar, bórralo al acabar; si existe, espera).
- Compilar desde PowerShell: `& "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build --preset ps2-release` (y `xbox-release`).
- `git add <fichero>` uno a uno, nunca `-a`; no tocar `xbox-spike/netlog.txt`. No push, no reset, no rebase.
- Muchos ficheros son CRLF: edítalos sin romper finales de línea.
- Texturas: `tools/make_newfeatures_pak.py` (el de 4833b4aa) con las texturas ORIGINALES de 1.16.5.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca (PREGUNTA y AGY unidas por un guion, y dos puntos) y espera.

## Señal de fin
Por fase: `NETHER1165 FASE <n> LISTA <commit>`. Al acabar todo: `NETHER1165 LISTO <commit>`.
