# 177 — ENCARGO agy: portales en ruinas y bastiones 1.16.5 (Xbox 1.5.2, NewFeatures)

Fecha: 09-12-2026. Lo pide el usuario: "bastiones y portal en ruinas".

## Tu árbol
- Worktree: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-escudo`
- Rama: `agy-bastion` (sale de `xbox-igualada-0612` 930b486e). Solo commiteas ahí, con `git add <fichero>` (nunca -a).
- NO toques `wt-xbox-igualada` (es de Claude) ni `wt-152-ps2` (Codex).

## Qué hay ya
- Nether 1.16.5 entero (biomas, ruido, carver, fortaleza 1.5.2 con lista de spawn 1.16.5, mobs piglin/hoglin/bruto/zoglin con Brain):
  `src/net/minecraft/src/Nether1165Generator.cpp`, `Nether1165Features.cpp`, `BiomeGenNether1165.cpp`, `NewFeatures.cpp`.
- Bloques que usan las plantillas ya existen (NewFeatures.cpp:534 "blocks the bastion and ruined portal templates use"):
  piedra negra y variantes, oro, magnetita, cadena, linterna de almas, etc. Si falta alguno, NO lo inventes: anótalo en el informe.
- Estructuras 1.5.2 como modelo de código: `MapGenStructure.*`, `StructureComponent.*`, `StructureNetherBridgePieces.*` (fortaleza).
- Las plantillas REALES 1.16.5 están en `mcp-diff\v1165\client.jar`: `data/minecraft/structures/ruined_portal/*.nbt` (13) y `data/minecraft/structures/bastion/**/*.nbt` (167). Mappings: `mcp-diff\v1165\mappings.tiny`.
  Usa estas plantillas tal cual (como hicimos con las recetas 26.3: script en `tools/` que las convierte a datos compilados), nada a mano.

## Qué hacer (en este orden; commit al acabar cada fase)
1. **Portales en ruinas** (Overworld y Nether, como 1.16.5 `RuinedPortalFeature`/`RuinedPortalPiece`): las 13 plantillas, colocación,
   piedra mohosa/obsidiana llorosa/llama/lava según el tipo, cofre con su loot table 1.16.5 (`loot_tables/chests/ruined_portal.json`).
   Solo en mundos con NewFeatures (`NewFeatures::enabledForWorld`).
2. **Bastiones** (Nether, 1.16.5 `BastionPieces` + jigsaw): las cuatro variantes (housing units, hoglin stables, treasure, bridge),
   piglins/brutos de las plantillas, cofres con sus loot tables. El jigsaw es grande: haz un ensamblador jigsaw pequeño y acotado
   (profundidad 6 como 1.16.5) sin reservas grandes.

## Trampas (OBLIGATORIO leer)
- **Memoria de la Xbox (64 MB, ~6-10 MB libres en el Nether)**: nada de cargar las 167 plantillas en RAM a la vez. Datos compilados
  compactos (paleta + índices de bloque), o leer cada plantilla del pak al colocarla y soltarla. Mide y apunta los KB.
- **Generación en el hilo de generación y por chunk**: una estructura cruza chunks. Coloca SOLO la parte que cae en el chunk que se
  está poblando (como `StructureComponent::addComponentParts` con la caja del chunk). Nunca cargar chunks vecinos para colocar
  (fue la causa de los tirones de lava de hoy).
- Mismo resultado para la misma semilla (no `/fp:fast`, nada de aleatorios fuera del `Random` del mundo).
- WHY comments en el código (origen 1.16.5, por qué de cada guarda).
- Paridad: el código debe compilar también para PS2 (`#if` por plataforma con valor, no `#ifdef` suelto).

## Compilar
Candado `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock` (espera si existe, créalo, bórralo al acabar).
Xbox: `cmake --build --preset xbox-release-exp` en tu árbol (cmake de VS 2022, `XBOX_XDK_ROOT=...\xdk\5849\sdk\XDK\xbox`).
NO subas nada a la consola ni toques el lanzador: eso lo hace Claude.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca de pregunta (PREGUNTA y AGY unidas por un guion, y dos puntos) y espera en el prompt.

## Entrega
- Informe: `buzon-xbox\177-INFORME.md` (qué hiciste, ficheros, KB de memoria de las plantillas, cuánto tarda colocar un bastión en ms, lo que falta).
- Al acabar escribe en la terminal: la señal `BASTION LISTO` seguida del hash del último commit.
