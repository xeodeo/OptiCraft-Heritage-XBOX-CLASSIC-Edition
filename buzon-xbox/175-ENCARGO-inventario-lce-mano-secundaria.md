# 175 — Inventario LCE de supervivencia + hueco de la mano secundaria (09-12-2026)

Árbol de agy: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-escudo`, rama NUEVA `agy-inventario`
(desde xbox-igualada-0612 1cb54b09), Xbox 1.5.2. Trabaja SOLO ahí; Claude lo integra después en wt-xbox-igualada.
NO toques: `legacy/LegacyUiAssets.cpp`, `legacy/LegacyPanorama.cpp`, `RenderEngine.*`, `client/Minecraft.cpp`.

SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR. Escribe una línea que empiece por la marca (PREGUNTA y AGY unidas por un
guion, y dos puntos) y espera en el prompt.
Al acabar escribe en tu terminal: INVENTARIO LISTO <hash>

## Lo que pidió el usuario (literal, resumido)
"El inventario en creativo y en supervivencia tienen mal la ubicación y el diseño de la segunda mano en supervivencia.
Quita la fabricación: implementa la ventana de LCE de supervivencia en el modo legacy; si legacy se desactiva, vuelve
la de Java. En creativo, la de Java con la mano secundaria ubicada, ya que no la tiene."

## Estado actual
- Mano secundaria (a9099e0a): `InventoryPlayer::kOffhandSlot = 40`, NBT Slot 150.
  - `ContainerPlayer.cpp`: el hueco es `Slot(inventoryplayer, kOffhandSlot, 77, 62)` en el índice 45. Solo se añade con
    `isSinglePlayer && NewFeatures::enabledForWorld(world)`.
  - `GuiInventory.cpp:94`: dibuja el marco con `drawTexturedModalRect(guiX + 76, guiY + 61, 7, 83, 18, 18)`.
    En Java 1.9+ el hueco va en (77,62), al lado del jugador, debajo de la rejilla 2x2.
- `GuiInventory` sirve hoy para Java y Legacy (los dos usan `/gui/inventory.png`, con la rejilla 2x2 de fabricar).
  - Legacy se elige con `mc->gameSettings->legacyUI`.
  - En Xbox/PS2 la fabricación va aparte (XboxCraftingScreen/LegacyCraftingScreen, botón X/cuadrado).
- `GuiContainerCreative`: sin hueco de mano secundaria.

## Qué hacer
1. **Legacy activado + supervivencia**: ventana estilo LCE TU19, SIN rejilla 2x2 de fabricación.
   - Distribución de LCE: armadura en columna a la izquierda, jugador en el centro, inventario 3x9 y barra de 9 abajo.
     El hueco de la mano secundaria va bajo o junto a la armadura; mira cómo lo pone LCE/Bedrock y elige lo más limpio.
   - Referencias en `..\lce-tu19\Minecraft.Client\Common\UI\IUIScene_InventoryMenu*` (o el nombre que tenga) y en los
     PNG de `..\lce-tu19\Minecraft.Client\Common\Media\Graphics\` (Armour_Slot_*.png, PanelsAndTabs).
     Pueden usarse (memoria legacy-lce-permitido). Mira cómo dibujan los paneles legacy las pantallas que ya existen:
     `legacy/LegacyGuiSprites.*`, `XboxCraftingScreen`.
   - Los huecos de fabricar del contenedor (0-4) NO deben verse ni poder recibir el cursor.
     El cursor de mando (`LegacySlotCursor`, GuiContainer) tiene que saltarlos.
   - Opción preferida: posiciones distintas en el contenedor según legacyUI, o huecos de fabricar fuera de pantalla.
     Que no se rompa transferStackInSlot (shift/clic rápido) ni el multijugador (no cambiar los índices de hueco).
2. **Legacy desactivado**: la de Java tal cual, con el hueco de la mano secundaria bien colocado y dibujado.
   - Java 1.16.5: (77,62), con su marco y el icono del escudo en gris cuando está vacío.
   - Ahora "está mal": revisa el dibujo contra inventory.png de 1.16.5 si lo hay en `mcp-diff`, o usa el marco de hueco normal.
3. **Creativo (Java)**: en la pestaña de inventario de supervivencia de `GuiContainerCreative`, añade el hueco de la mano
   secundaria donde lo pone 1.16.5 (a la derecha de la armadura/jugador). Dibuja su marco.
   - Solo en mundos NewFeatures, igual que ContainerPlayer.
   - El creativo no se toca en lo demás (memoria del usuario: "el creativo NO se toca").
4. Paridad: anota en tu informe qué haría falta en PS2 (wt-152-ps2). No lo hagas.

## Compilar
- Candado: crea `buzon-xbox\BUILD.lock` con tu nombre antes de compilar y bórralo al acabar.
  Si existe, espera: es de Claude.
- En wt-agy-escudo (ya configurado, como cuando hiciste el escudo): env
  `XBOX_XDK_ROOT=C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox`, luego
  `cmake --build --preset xbox-release-exp` y `cmake --build --preset xbox-release`. Las dos con exit 0.
- NO subir a la consola ni copiar al lanzador: eso lo hace Claude.

## Commit
- `git add <fichero>` uno a uno (nunca -a, Claude tiene cambios en el árbol).
- Mensaje en inglés, con comentarios WHY en el código.
- Termina el mensaje con la línea `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Nada de push, reset ni rebase.

## Informe
- Escribe `buzon-xbox\175-INFORME.md`: qué hiciste, ficheros, hashes de commit, cómo se ve (dibujo ASCII de la
  distribución) y qué falta para PS2.

## ANÁLISIS DE CLAUDE (09-12, LÉELO ANTES DE EMPEZAR: manda sobre lo de arriba)
Referencia principal: LCE Wii U Reborn (`..\lce-wiiu-reborn\source\game\ui\UIScene_InventoryMenu.cpp` e `InventoryMenu.cpp`).
Es la LCE que YA tiene el hueco de escudo (mano secundaria) y la opción de fabricación clásica. TU19 no tiene
mano secundaria.

### Distribución LCE (de su navegación con la cruceta, GetSectionAndSlotInDirection)
Secciones:
- Armadura: columna 1x4 a la izquierda.
- Escudo (mano secundaria): 1x1.
- Inventario 3x9 y barra 1x9 debajo.
- Fabricación 2x2 + resultado, SOLO si "Classic Crafting" está activado (`m_classicCrafting`). Por defecto está
  desactivada: es lo que pide el usuario.

Sin fabricación clásica (nuestro caso), la fila de arriba es:
```
 [casco]   ┌───────────────┐
 [pecho]   │   jugador     │
 [piern]   │   (modelo)    │
 [botas]   └───────────────┘  [escudo]
 [ 9 x 3 inventario                         ]
 [ 9 barra                                  ]
```
- Desde el inventario, ARRIBA va a la armadura si la columna x<5, y al escudo si x>=5 (`target = *x < 5 ? armor : shield`).
- Desde el escudo:
  - IZQUIERDA o DERECHA va a la armadura, fila 3 (botas);
  - ABAJO va al inventario con xOffset -8, es decir, a la última columna.
  Por tanto el escudo está a la ALTURA DE LAS BOTAS, a la derecha del jugador, encima de la columna 9 del inventario.

### Cómo hacerlo aquí
- `GuiContainer` ya tiene el navegador con mando (`ContainerSlotNavigator`), que elige el hueco más cercano en la
  dirección pulsada, usando xDisplayPosition/yDisplayPosition. Hay un gancho virtual
  `getControllerNavigationTarget(selected, dirX, dirY)` para forzar los saltos de arriba si la geometría no basta.
- **El navegador recorre TODOS los huecos (`pickSlot`) y NO salta los que están fuera de pantalla.**
  En legacy, los huecos 0-4 (fabricar) tienen que quedar inalcanzables:
  - o haz que pickSlot ignore los huecos con posición negativa o marcados como ocultos (un flag en Slot),
  - o sobreescribe getControllerNavigationTarget.
  Que el ratón o el puntero tampoco los pille (getSlotAtPosition).
- Posiciones: no cambies los índices de hueco del contenedor. Cambia solo xDisplayPosition/yDisplayPosition en
  GuiInventory::initGui según legacyUI, guardando y restaurando, o en ContainerPlayer con un parámetro.
  Ojo: ContainerPlayer es compartido (inventoryContainer del jugador) y lo usa también el creativo.
  Lo más seguro es fijar las posiciones al abrir GuiInventory y restaurarlas en onGuiClosed.
- Fondo legacy: un panel LCE dibujado con los sprites/estilo que ya usan nuestras pantallas legacy
  (mira cómo pinta XboxCraftingScreen su panel y sus huecos).
  - Huecos de armadura vacíos: usa los iconos de armadura de 1.5.2 (los que ya pinta Slot::getBackgroundIconIndex).
  - Escudo vacío: el icono de escudo en gris si lo tenemos en newfeatures.pak (agy lo metió en 773ffa87); si no, solo el marco.
  - Modelo del jugador: igual que GuiInventory (drawPlayerModel o como se llame aquí), centrado en su recuadro.
  - Efectos de poción: los mismos que ya pinta GuiInventory.
- Java (legacyUI=false): como Java 1.9+:
  - escudo en (77,62), justo debajo del recuadro del jugador, a la derecha de las botas;
  - marco de hueco normal, y el icono gris si lo hay.
  - El usuario dice que ahora se ve mal: compara con una captura de 1.16.5 si hay alguna en el repo; si no, basta con
    que el marco quede alineado píxel a píxel con los demás huecos.
- Creativo Java (pestaña inventario de GuiContainerCreative): en 1.16.5 el hueco de mano secundaria está en
  x=35, y=20 de esa pestaña, a la derecha de la columna de armadura. Mira cómo coloca la armadura nuestro
  GuiContainerCreative y ponlo al lado.
  Solo con NewFeatures (mismo criterio que ContainerPlayer).
