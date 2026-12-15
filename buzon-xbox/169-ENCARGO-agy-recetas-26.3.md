# 169 — Encargo agy: recetas de «Bloques 26.3» IGUALES a Minecraft 26.3

## Por qué
El usuario (06-12) vio que faltan recetas (ej.: tallo carmesí -> tablones no existe) y que hay recetas raras.
Análisis completo de Claude: `buzon-xbox/168-RECETAS-26.3-FALTAN.md` (236 bloques/objetos sin receta; 5 recetas
inventadas; 47 por revisar). La referencia ÚNICA son las recetas del jar oficial 26.3:
`C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\mcp-diff\v263\recipe\data\minecraft\recipe\*.json`
(también tags: extrae `data/minecraft/tags/item/*.json` de `mcp-diff\v263\client.jar` con unzip).
Script de comparación de Claude: `C:\Users\xeodeo\AppData\Local\Temp\claude\s\931063037882\scratchpad\recetas.py`
(cópialo a `tools/` si lo usas).

## Tu árbol
Cuando termines el encargo 167, sigue en el MISMO árbol `wt-agy-creativo` pero en una rama nueva
`agy-recetas-263` creada desde `port152-erluza-0612` (git switch -c agy-recetas-263 port152-erluza-0612; antes
haz commit de todo lo del 167). Nadie más toca tu árbol. NO toques `wt-152-ps2` (otro agente).

## Qué
1. PASO 1 (leer y proponer, sin cambiar código): mira cómo registra recetas `src/net/minecraft/src/NewFeatures.cpp`
   (`addRecipes`, `findBlockByKey`, objetos `s_craftItems`, losas/escaleras con id+daño) y `CraftingManager`.
   Propón un generador (Python en `tools/`) que lea los JSON 26.3 y escriba un `.h` de datos con las recetas
   shaped/shapeless/smelting de nuestras claves, traduciendo ingredientes: claves nuestras (NewFeatures), objetos
   vanilla 1.5.2 (tabla id 26.3 -> Block/Item 1.5.2 + daño) y tags (`#minecraft:planks`, `#logs`, ...) expandidas.
   Lista qué ingredientes no tienen equivalente en 1.5.2 (esas recetas NO se inventan: se apuntan).
   **PARA y PREGUNTA** con el plan y esas listas.
2. PASO 2: implementar el generador + el registro, quitar las 5 recetas inventadas (cinnabar desde redstone,
   cobre oxidado crafteable, ancient_debris) salvo que Claude diga otra cosa, y corregir las 47 existentes si su
   forma/ingredientes no son los de 26.3. Cortapiedras: 1.5.2 no lo tiene; apúntalas (29 objetos solo salen así).
   Netherite: pregunta antes (26.3 usa mesa de herrería).
3. Todo detrás de NewFeatures (las recetas solo con «Bloques 26.3» activo, como las de ahora).

## Aceptación
- Script de comparación: 0 objetos con receta crafteable en 26.3 sin receta aquí (salvo los apuntados sin
  equivalente), 0 recetas inventadas.
- Prueba en PCSX2: con un mundo «Bloques 26.3», tallo carmesí -> 4 tablones carmesí; tablones -> escaleras/losas.
- `ps2-release` y `xbox-release` compilan. Commits con `git add <fichero>` uno a uno.

## Reglas / trampas
- Candado `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock` (si existe, espera).
- Compilar: cmake de VS2022 `--build --preset ps2-release` / `xbox-release` en tu árbol.
- El creativo NO se toca. Nunca /fp:fast. No push/reset/rebase. No tocar `xbox-spike/netlog.txt`.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca (PREGUNTA y AGY unidas por un guion, y dos puntos) y espera.

## Señal de fin
`RECETAS 263 LISTO <commit>`.
