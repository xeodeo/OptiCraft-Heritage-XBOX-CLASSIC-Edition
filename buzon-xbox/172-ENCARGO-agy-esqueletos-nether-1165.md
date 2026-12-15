# 172 — Encargo agy: esqueletos del Nether como en 1.16.5 (no wither en el valle de almas)

## Qué pasa (usuario 07-12)
En el valle de almas (soul sand valley, Nether 1.16.5 de «Bloques 26.3») salen **esqueletos wither**. En 1.5.2
`EntitySkeleton` (initCreature) convierte en wither el 80 % de los esqueletos que nacen en el Nether, sea donde sea.
En 1.16.5 no: el valle de almas da esqueletos normales (y ghast, enderman, strider) y el esqueleto wither es una
entidad aparte que solo sale en la fortaleza (lista de spawns de la fortaleza).

## Referencia (no inventar)
- 1.16.5 descompilado: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\mcp-diff\src1165\` y `src1165b\`
  (`BiomeDefaultFeatures`/`NetherBiomes`/`SoulSandValley`, `NetherFortressFeature` spawns, `AbstractSkeleton`,
  `WitherSkeleton`). Si falta una clase, descompílala de `mcp-diff\mc1165-named.jar` con `mcp-diff\tools\vineflower.jar`.
- Nuestro código: `EntitySkeleton.*`, `SpawnerAnimals.*`, biomas `BiomeGenNether1165*`, fortaleza `MapGenNetherBridge`
  / `ChunkProviderHell` (spawns de la fortaleza).

## Tu árbol
`wt-agy-creativo`: commitea/deja limpio lo que haya y crea `git switch -c agy-esqueletos xbox-igualada-0612`.
No toques `wt-152-ps2` (subagente de mobs con trabajo sin commit) ni `wt-xbox-igualada`.

## Qué
PASO 1 (leer y proponer, sin código): explica en `buzon-xbox/172-INFORME.md` cómo nace hoy el esqueleto wither en el
Nether (fichero:línea) y qué dice 1.16.5 para cada bioma del Nether y la fortaleza (pesos/grupos). Propón el cambio
mínimo: con el Nether 1.16.5 activo (mundo NewFeatures), wither SOLO dentro de la fortaleza, normales en el valle de
almas con los pesos de 1.16.5. Mundos sin NewFeatures: TODO igual que 1.5.2. **PARA y PREGUNTA**.
PASO 2: implementar lo aprobado, compilar `xbox-release` y `ps2-release`.

## Reglas / trampas
- Candado `buzon-xbox\BUILD.lock` (si existe, ESPERA; el usuario puede estar en xemu: nunca lo cierres).
- Para compilar xbox en un árbol nuevo: env `XBOX_XDK_ROOT=C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox`
  y `-DXBOX_DATA_DIR=C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-152-codex/build/xbox-release/port152-data`.
- Guardas `#if PLATFORM_X` con valor. Comentario WHY. Nunca /fp:fast. `git add <fichero>` uno a uno. No push/reset/rebase.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca (PREGUNTA y AGY unidas por un guion, y dos puntos) y espera.

## Señal de fin
`ESQUELETOS LISTO <commit>`. Después sigue con el encargo 170 (mesa de herrería) si Claude lo confirma.
