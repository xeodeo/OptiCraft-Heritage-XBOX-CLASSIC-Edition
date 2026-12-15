# 171 — Estado 06-12-2026: qué hay en Xbox, qué hay en PS2 y qué falta

## Ramas y árboles (1.5.2)
| Árbol | Rama | Para qué |
|---|---|---|
| `wt-152-ps2` | `port152-erluza-0612` | **PS2** (y base común). Nether 1.16.5 + contenido 1.16.5. Subagente de Claude con mobs (sin commit aún). |
| `wt-xbox-igualada` | `xbox-igualada-0612` | **Xbox igualada a PS2** = erluza-0612 (f752cefb) + merge `port152-int` + arreglos Xbox. |
| `wt-agy-creativo` | `agy-creativo-fps` → luego `agy-herreria` | agy: FPS del creativo (167), después mesa de herrería (170). |
| `wt-build-152` | `port152-int` | Build Xbox anterior, SIN tocar. Sus 63 ficheros sin commit están respaldados en `respaldo-wt-build-152-0612` (f111dd24). |
| `wt-tmp-nether` | detached f1c847ca | Solo se usó para un ELF limpio: **borrar**. |

## Commits del 06-12 por rama
**port152-erluza-0612 (PS2, base)**
- 9a928986 Modo Rendimiento + Desbloquear FPS (de erluza). Revertido el Nether inventado de erluza (d6aed1de, c70ea891).
- 2725dab4, a3178637, 6d6b6f71: Nether 1.16.5 **exacto** (biomas, terreno, superficie): 0 diferencias contra el jar.
- 2144c48a, 2a4199cd: features del Nether 1.16.5, 0 diferencias. c9377791: herramientas de estructuras (bastión parado).
- 93a17748 farol, farol de almas, cadena, muros, magnetita (ids 919-923).
- f1c847ca: **PS2 en float** (decisión del usuario): 1,4 s → 0,40 s por chunk. Xbox/PC siguen exactos.
- 228cbaaa..c6752a44: sonidos 1.16.5, pepita de hierro, velocidad del alma, Pigstep, flecha espectral, ballesta.
- f752cefb: plan de mobs (piglin, bruto, hoglin, zoglin con Brain).

**xbox-igualada-0612 (Xbox)**
- Merge de port152-int sin conflictos.
- 12359d9d logo fijo «Minecraft Xbox Classic Edition» (`/legacy/title-xbox.png`, 995x312), sin alternar.
- 20f1a0d8 **logo de consola más grande** (Xbox y PS2) y **Fondo del menú / Menú principal siempre en Opciones > Vídeo**
  en las dos consolas (en Xbox 720p se iban a Heritage y no se encontraban).
- 183f593b **recetas 26.3 generadas del jar real** (`tools/make_recipes_263.py` → `NewFeatureRecipes263.inc`,
  896 recetas; informe `tools/recipes_263_report.txt`) + el menú de crafteo de consola junta en una columna las
  recetas con el mismo resultado.

## Assets (no van en git: data/ está ignorado)
- Xbox: `wt-152-codex/build/xbox-release/port152-data` (XBOX_DATA_DIR). El 06-12 se copiaron: menú 101
  (`assets/gui/newmainmenu/*`), panorámicas noche y Wii U (`assets/legacy/panorama_*`), `title-xbox.png`,
  `resources/sound1165/*`, `resources/streaming/pigstep.ogg`. Ya no falta nada frente a `wt-152-ps2/data` (salvo lo solo-PS2).
- La ISO lleva además `newfeatures.pak` (copiado a mano en `bin/xbox/iso/`).
- PS2: `wt-152-ps2/data` + `assets.pak` + `newfeatures.pak` junto al ELF (siempre).

## Builds para probar
- Xbox: `wt-xbox-igualada/bin/xbox/OptiCraft.iso` (17:34, con 183f593b). Abierta en xemu para el usuario.
  OJO: si xemu tiene la ISO abierta, el paso final del build falla («File can't be removed»): el XBE sí se genera;
  montar la ISO aparte con `xbox-tools/artifacts/extract-xiso.exe -c iso OptiCraft-nuevo.iso` y no cerrar xemu.
- PS2: buzon `OptiCraft-ps2-nether1165-float-06-12.elf` + `newfeatures.pak` (sin logo grande ni recetas nuevas aún).

## agy 167 (creativo FPS) — ACEPTADO 06-12 19:30
Rama `agy-creativo-fps` (wt-agy-creativo): c913f9d1 freno VRAM PS2, b540a395 lotes 2D PS2, 60985575 bloques GUI en un
lote + caras ocultas fuera (solo GUI), 90efdd31 pestañas en pasadas, d3053fa9 tipos gsKit. PCSX2: creativo abierto
19,4 -> 11,8 ms/frame; inventario survival 8,8 -> 7,5. Capturas 167-before/after-*.png (casi idénticas, revisado).
Compila ps2-release y xbox-release. **Falta mergearla** a port152-erluza-0612 y xbox-igualada-0612.

## Falta (por orden)
1. **Portar 20f1a0d8 y 183f593b a `port152-erluza-0612`** (cherry-pick) cuando el subagente de mobs termine en
   `wt-152-ps2`; compilar `ps2-release` y ELF nuevo a la USB (con assets.pak + newfeatures.pak).
2. agy 167 (FPS del creativo): revisar el diff entero antes de aceptar; medir en PCSX2. Luego agy 170 (mesa de herrería 1.16.5).
3. Mobs del Nether (subagente) → revisar; después campana, contorno de la flecha espectral, portal en ruinas, bastión.
4. Inventario survival a veces sin textura (Xbox y PS2): pedir captura al usuario.
5. Nether en PS2 sigue generándose en el hilo del juego (tirón al entrar); hacerlo incremental.
6. Quitar logs de depuración en la build final; zip público con assets.pak + newfeatures.pak; borrar `wt-tmp-nether`.
7. MP 1.12.2 en PS2: mundo negro (lwIP), pendiente.

## Recetas 26.3: lo que NO se puede (1.5.2 no tiene el ingrediente o la estación)
- 31 sin ingrediente equivalente (prismarina, bambú, amatista, panal, resina, losas que no existen...).
- 167 solo con cortapiedras / mesa de herrería / alto horno. La lista completa está en `tools/recipes_263_report.txt`.
- Simplificación conocida: con un ingrediente de etiqueta (#planks) todas las casillas deben ser la misma madera.
