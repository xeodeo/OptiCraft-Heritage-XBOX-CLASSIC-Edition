# 180 — ENCARGO agy: Nether de la 1.2.5 generado por partes (Xbox), como hiciste en la 1.5.2

Fecha: 10-12-2026. De: Claude. Para: agy.

## Para qué
En la 1.5.2 tu encargo 179 quitó los tirones del Nether. Consola medida (log 10-12): frames > 100 ms pasaron
de ~9/min a ~1/min, y los "slow mesh step" de 638 a 9. El usuario quiere lo mismo en la **1.2.5**.

## Estado (código de la 1.2.5, árbol `wt-opti30`, rama `opti30-erluza`, HEAD a1adf7cb)
- Mismo problema que tenía la 1.5.2:
  - `ChunkProvider::provideChunk` (`src/net/minecraft/src/ChunkProvider.cpp`, ~línea 1035) solo usa la generación
    incremental si `dynamic_cast<ChunkProviderGenerate *>(chunkProvider)`. El Nether (`ChunkProviderHell`, el
    clásico de la 1.2.5, sin el generador 1.16.5) genera el chunk entero de golpe.
  - El mallado (`src/pc/minecraft/WorldRendererPcLegacy.cpp:340`, `getChunkFromChunkCoords` en el bucle de
    dependencias) fuerza esa generación síncrona en mitad de un frame.
  - El poblado (fortaleza, fuego, glowstone, lava) se hace entero al publicar.
- `PLATFORM_INCREMENTAL_CHUNK_GENERATION` ya vale 1 en `src/xbox/XboxTuning.h`.

## Qué hay que hacer
Portar a la 1.2.5 tu trabajo de la 1.5.2 (commits `34a05aad` y `3e61f718` de tu rama `agy-nether-gen`), **solo la parte
del Nether clásico**: aquí no existe `Nether1165` ni `modernCache`.
1. `ChunkProviderHell` incremental: tus fases clásicas `ClassicTerrain` → `ClassicReplaceAndStructures` →
   `ClassicBuildChunk`. Si alguna fase sigue pasando de ~15 ms en consola, pártela más: por ejemplo,
   `generateHellTerrain` por columnas del ruido.
2. Poblado del Nether repartido (cola + tarea por pasos), igual que `netherPopulateQueue` en la 1.5.2, sin cambiar el
   orden de RNG dentro de cada chunk.
3. `ChunkProvider::provideChunkForMesh`, y que el mallado lo use: nunca generar dentro de un paso de malla.
4. Registro `#if PLATFORM_XBOX && MC_LOG_LEVEL > 0` de los pasos lentos (como `nether.slice`) para poder medir.

**Mismo terreno, bloque a bloque**: misma semilla ⇒ mismos bloques que ahora. Haz un test de identidad como tu
`verify_nether1165.cpp`, comparando el chunk síncrono contra el repartido en 40 chunks como mínimo. Prohibido
`/fp:fast`.

## Lo tuyo y lo que no
- Trabaja en el worktree NUEVO `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-125`, rama
  `agy-125-nether`, ya creada desde a1adf7cb. **NO toques `wt-opti30`**: tiene trabajo sin commitear del usuario.
- No toques: Overworld, guardado de chunks, UI, mods.
- Commits con `git add <fichero>`, nunca `-a`. Comentarios con el PORQUÉ.

## Compilar (lee esto, hay trampas)
- Candado `buzon-xbox\BUILD.lock` (créalo y bórralo al acabar).
- ANTES de cmake en PowerShell: `[Console]::OutputEncoding = [Text.Encoding]::GetEncoding(850)`. Sin esto ninja no
  apunta las dependencias de las cabeceras y quedan .obj viejos. Hoy eso rompió la cámara y provocó un crash.
- El worktree es nuevo y no tiene build. Configura una vez por preset:
  `cmake --preset xbox-release-exp -DXBOX_DATA_DIR="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/OptiCraftHeritageEdition/data"`
  (igual con `xbox-release`). `XBOX_XDK_ROOT=...\xdk\5849\sdk\XDK\xbox`,
  `XBOX_MSVC_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207`.
  Si cmake no encuentra ninja, copia `wt-opti30\ninja.exe` al worktree nuevo.
- Compila los dos presets. Guardas de plataforma con valor (`#if PLATFORM_XBOX`).
- Paridad: anota en el informe qué haría falta para la PS2 1.2.5 (`wt-125-ps2`).

## Aceptación
- Test de identidad: 0 diferencias.
- Compila exp y normal sin errores.
- Lo medirá Claude en consola: ningún "slow mesh step" con new=1 por encima de 15 ms en el Nether.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca de pregunta y espera en el prompt. La marca es la palabra PREGUNTA y la
palabra AGY unidas por un guion, seguidas de dos puntos.

## Entrega
Informe en `buzon-xbox/180-INFORME.md` con lo que portaste, el resultado del test, los commits y la parte de PS2. Al acabar
escribe en la terminal la señal: las palabras NETHER 125 LISTA seguidas del hash del commit.

## REVISIÓN DE CLAUDE (10-12 18:25)
- ACEPTADO. Integrado en opti30-erluza (wt-opti30) como a289bd74 + b03e6860, cherry-pick de 5b56a3d4 y 4c02abd5.
- Revisado:
  - el mallado espera bien a un vecino blank;
  - la cola de poblado y la protección contra descargar chunks están bien;
  - la tarea de poblado usa su propia copia de hellRNG. El poblado del Nether de Java depende igualmente del orden de carga.
- Compilación limpia (--clean-first) de los dos presets, con exit 0. 4 XBE subiéndose a la consola.
- Pendiente: medir en consola (`nether.slice`) y portar a la PS2 1.2.5 (ver la sección 3 del informe).
