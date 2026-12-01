# 138 — Pendiente: Panel lateral de cohetes estilo LCE Wii U real

Usuario 28-11: el designer que hizo agy en commit 0b58891f estaba 're mal'.
Revertido en wt-build-152 commit `fe6398d6`. Vuelta a presets normales de rocket
y estrella. Usuario quiere que se haga **bien** mirando el codigo real de
`lce-wiiu-reborn`, no inventando.

## Fuentes exactas

- `lce-wiiu-reborn/source/game/ui/IUIScene_CraftingMenu.cpp` (abstracta)
- `lce-wiiu-reborn/source/game/ui/UIScene_CraftingMenu.cpp` (la moderna, pestana
  Fireworks entre las sub-pestanas)
- `lce-wiiu-reborn/source/game/ui/UIScene_ClassicCraftingMenu.cpp` (la clasica
  tipo grid; no es la referencia)
- `lce-wiiu-reborn/source/game/ui/FireworksMenu.cpp/.hpp` (solo el CONTAINER:
  3 slots crafteo + 1 resultado, logica de ingredientes). La **UI** se dibuja
  desde `UIScene_CraftingMenu`.

## Diseno que quiere el usuario

Pestana independiente "Cohetes" (icono cohete rojo), con 3 sub-modos (Estrella,
Degradado, Cohete), controles de LCE Wii U:

- LB/RB: alternar entre Estrella / Degradado / Cohete.
- Stick / cruceta: elegir ingredientes (color de tinte, forma, titileo, rastro,
  potencia, estrella del inventario).
- Preview NBT real en vivo (ItemStack con `Explosion` o `Fireworks`).
- A craftea moviendo items reales por `inventorySlots->slots[1..9]` con
  `RecipesFireworks`, sin duplicar, SP y MP.

**NO integrar en XboxCraftingScreen como una entrada mas** (eso fue el error de
0b58891f). Nueva clase separada `LegacyFireworksScreen` que se abre desde el
Legacy main menu o desde una entrada "Cohetes" en el crafteo normal (boton
grande al lado del grid, no mezclado con los presets).

## Pasos

1. Nueva clase `LegacyFireworksScreen : public GuiContainer` en
   `src/net/minecraft/src/legacy/`.
2. Container propio con 3 slots entrada + 1 resultado, siguiendo el estilo de
   `FireworksMenu.cpp` del Wii U.
3. Layout 3 columnas: izquierda sub-pestanas verticales, centro grid + preview,
   derecha inventario.
4. Dibujar con `drawRaised`/`drawDarkCentred`/`drawItem` ya existentes en el
   proyecto.
5. Boton "Cohetes..." en `XboxCraftingScreen` solo cuando la pestana activa
   es Decoration, como ENTRADA ESPECIAL arriba de la columna (no mezclada con
   los presets); abre `LegacyFireworksScreen`.
6. Controles consola: LB/RB = sub-modo, stick/cruceta navega, A craftea, B
   cierra.

## Fuera de alcance de este encargo

- No tocar el inventario normal del jugador (`InventoryPlayer`), solo el
  container propio.
- No rehacer las recetas vanilla de `ItemFirework`/`ItemFireworkCharge`, solo
  usarlas para generar el NBT del preview.
- No tocar el crafteo java (`GuiCrafting`), solo el Legacy.

## Estado al 28-11-2026

Revertido (`fe6398d6`). Pendiente redisenar en `wt-build-152` con esta spec.
Tiempo estimado: varias horas de un turno dedicado. Idealmente Claude lo hace,
no se pasa a agy (el usuario lo pidio explicito).

Ver `buzon-xbox/estado/lce-menu-cohetes.json`.
