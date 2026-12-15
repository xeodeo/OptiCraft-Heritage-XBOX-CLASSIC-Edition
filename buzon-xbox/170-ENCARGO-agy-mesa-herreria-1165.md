# 170 — Encargo agy: mesa de herrería de Minecraft 1.16.5 (mejora a netherita)

## Por qué
El usuario (06-12) pidió la mesa de herrería. Ahora la netherita se hace en la mesa de crafteo (pieza de diamante +
lingote de netherita), que es un apaño. Nuestro Nether es el de Mojang **1.16.5**, así que la mesa es la de 1.16.5:
**2 huecos (objeto base + adición) y resultado, SIN plantilla** (la plantilla llegó en 1.20). Igual que el Java 1.16.5.

## Tu árbol
Cuando termines el 167 (commit de todo lo suyo), en el MISMO árbol `wt-agy-creativo`:
`git switch -c agy-herreria xbox-igualada-0612` (esa rama ya tiene las recetas 26.3 generadas, commit 183f593b).
Nadie más toca tu árbol. NO toques `wt-152-ps2` (un subagente de Claude está con los mobs) ni `wt-xbox-igualada`.

## Referencia (descompilado Mojang 1.16.5, no inventar nada)
- `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\mcp-diff\smith1165\src\` : `SmithingMenu`, `ItemCombinerMenu`,
  `UpgradeRecipe`, `SmithingScreen`, `ItemCombinerScreen`, `SmithingTableBlock`.
- Recetas 1.16.5: `mcp-diff\smith1165\data\minecraft\recipes\` (`netherite_*_smithing.json`, `smithing_table.json`).
- Texturas: `mcp-diff\src1165\assets\minecraft\textures\block\smithing_table_{top,bottom,front,side}.png` y la GUI
  `mcp-diff\src1165\assets\minecraft\textures\gui\container\smithing.png`.
- Cómo se añadió un bloque 1.16.5 con sus texturas al pak/atlas: mira el commit `93a17748` (farol, cadena, muros,
  magnetita: `NewFeature1165Blocks.*`, `NewFeaturesData.h`, `NewFeatures.h/.cpp`, `tools/make_newfeatures_pak.py`).
  Para regenerar `newfeatures.pak` el script pide el jar 26.3 en `MC_JAR` (`mcp-diff\v263\client.jar`).
- Contenedor parecido ya portado: el yunque (`ContainerRepair`, `GuiRepair`, `InventoryRepair`, `SlotRepair`).

## Qué
1. Bloque `smithing_table` (id de bloque **924**, el siguiente libre tras la magnetita 923): dureza/sonido/herramienta
   como 1.16.5 (madera, 2.5), texturas reales por cara, en la pestaña Decoración del creativo, solo con «Bloques 26.3».
   Al usarlo abre su contenedor (como el yunque abre el suyo).
2. Receta de la mesa = la de 1.16.5 (`smithing_table.json`: 2 lingotes de hierro sobre 4 tablones de cualquier madera).
   Añádela en `tools/make_recipes_263.py` si encaja (la de 26.3 es igual) o a mano con comentario WHY.
3. Contenedor y GUI Java (pantalla de PC/Java): 1.16.5 `SmithingMenu` + `SmithingScreen` con `smithing.png`.
   Mejora = objeto base de diamante + lingote de netherita -> pieza de netherita conservando daño y encantamientos
   (`UpgradeRecipe.assemble` copia el NBT). Las 9 de 1.16.5: espada, pico, hacha, pala, azada, casco, peto, grebas, botas.
   Al salir de la pantalla los objetos vuelven al jugador (o se tiran) como en 1.16.5.
4. **Consolas (Xbox y PS2)**: la interfaz Legacy (mando). Mira cómo se abren el yunque/horno con mando en la UI Legacy
   y haz que la mesa sea usable con el mando igual (cursor de consola sobre los huecos). Si no hay forma limpia,
   PREGUNTA antes de inventar una pantalla.
5. Quitar de `NewFeatures::addRecipes` las recetas apaño de netherita en la mesa de crafteo (bloque «Netherite gear»).
6. Regenerar `tools/recipes_263_report.txt` si cambias el generador.

## Aceptación
- `xbox-release` y `ps2-release` compilan, sin avisos nuevos de "SSE2 left in".
- Prueba (PCSX2 o xemu con candado): craftear la mesa, ponerla, abrirla con mando, espada de diamante encantada +
  lingote -> espada de netherita con el mismo encantamiento y daño. Capturas viejo/nuevo en el informe.
- Mundo SIN «Bloques 26.3»: ni bloque ni receta.
- Informe `buzon-xbox/170-INFORME.md` con fichero:línea de lo hecho.

## Reglas / trampas
- Candado `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock`: créalo antes de compilar o
  abrir un emulador, bórralo al acabar; si existe, ESPERA (el usuario puede estar probando en xemu: no lo cierres nunca).
- Compilar: cmake de VS2022 `--build --preset xbox-release` / `ps2-release` en tu árbol.
- Guardas `#if PLATFORM_PS2` / `#if PLATFORM_XBOX` (nunca `#ifdef`). Comentarios WHY. Nunca /fp:fast.
- `git add <fichero>` uno a uno, nunca `-a`. No push/reset/rebase. No tocar `xbox-spike/netlog.txt`.
- El creativo NO se toca (solo poner la mesa en su pestaña).

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca (PREGUNTA y AGY unidas por un guion, y dos puntos) y espera.
Al acabar el diseño (antes de escribir la GUI de consola) pregunta SIEMPRE con tu plan.

## Señal de fin
`HERRERIA LISTA <commit>`.
